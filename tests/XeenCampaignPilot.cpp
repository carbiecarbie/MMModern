// One real title slot from New to Castleview. Load replays the return trip in
// another process. Only input delivery, clocks, seed sampling and paths are
// controlled here. All gameplay owners are observed through const references.
// The entry checks also run the player's argument handling before New.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define main playerMain
#include "../src/main.cpp"
#undef main
#include "XeenInitialResourceOracle.h"
#include "XeenPortableTestSupport.h"
#include "XeenQuietCliOutput.h"
#include "XeenSha256.h"
#include "XeenWrapSymbols.h"
#include "app/Application.h"
#include "app/XeenGameplayServices.h"
#include "core/PresentationClock.h"
#include "formats/xeen/XeenSaveFormat.h"
#include "games/xeen/XeenStateEquality.h"
#include "platform/XeenSaveFile.h"
#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace mmodern;
namespace fs = std::filesystem;
using Direction = XeenDirection;
using Handler = SdlWindow::FrameUpdateHandler;
using Idle = SdlWindow::IdleFrameHandler;

extern "C" int play(const Application *, const XeenGameplayServices &, XeenCamera,
    const std::optional<fs::path> &, bool, XeenEncounterEntry, std::optional<std::uint32_t>)
    asm("__real_" XEEN_WRAP_PLAY_GAMEPLAY);
extern "C" int campaign(const Application *, const XeenGameplayServices &, XeenCamera,
    const std::optional<fs::path> &, bool, XeenEncounterEntry, std::optional<std::uint32_t>)
    asm("__wrap_" XEEN_WRAP_PLAY_GAMEPLAY);
extern "C" bool title(const SdlWindow *, const IndexedFrame &, const std::string &, const Handler &,
    const std::function<bool()> &, const Idle &, const std::function<std::string()> &)
    asm("__wrap_" XEEN_WRAP_SHOW_INTERACTIVE);
extern "C" fs::path directory(const GameInstallation &, const fs::path &, const std::optional<fs::path> &)
    asm("__real_" XEEN_WRAP_SLOT_DIRECTORY);
extern "C" fs::path isolated(const GameInstallation &, const fs::path &, const std::optional<fs::path> &)
    asm("__wrap_" XEEN_WRAP_SLOT_DIRECTORY);
extern "C" std::optional<fs::path> placement() asm("__wrap_" XEEN_WRAP_WINDOW_PLACEMENT);
extern "C" std::uint64_t clockNanos() asm("__wrap_" XEEN_WRAP_PRESENTATION_CLOCK);

namespace {
constexpr std::uint32_t seed = 1;
constexpr char name[] = "Campaign";
const XeenMapIdentity castleview{XeenSide::Darkside, 29};
const XeenCamera pyramid{23, 8, 10, Direction::North};
const XeenCamera jethro{castleview, 22, 24, Direction::West};

// Each process owns one Application and one title selection. Only the slot and
// the uninterrupted run's observations survive the process boundary.
struct Run {
    fs::path base, dump;
    bool loading = false, finished = false, startup = false, setup = false, played = false;
    unsigned samples = 0, inputs = 0;
    std::uint64_t tick = 0;
} run;

std::string location(const XeenCamera &c) {
    std::ostringstream out;
    out << c.mapId << " (" << c.x << ',' << c.y << ") " << "NESW"[unsigned(Direction(c.direction))];
    return out.str();
}

// Invoke the existing field visitor only on failure. Skip the envelope CRC,
// which differs for every payload change and would hide the actual field.
std::string difference(const XeenSaveSnapshot &expected, const XeenSaveSnapshot &actual) {
    const auto fields = [](const char *label, const XeenSaveSnapshot &value) {
        const auto file = run.base / (std::string(label) + ".mmsave");
        XeenSaveFile::write(file, value);
        const auto result = child_test::launch(run.dump, {file.u8string()}, run.base / (std::string(label) + ".log"));
        child_test::require(result.exit == 0, "cannot decode campaign observations");
        return std::istringstream(result.output);
    };
    auto left = fields("expected", expected), right = fields("actual", actual);
    std::string a, b;
    while (std::getline(left, a) && std::getline(right, b)) {
        if (a != b && a.rfind("envelope.", 0) != 0) return "expected " + a + ", got " + b;
    }
    return "canonical save bytes differ";
}

struct Driver {
    const Handler &handler;
    const Idle &idle;
    IndexedFrame visible;
    const XeenCamera *camera = nullptr;
    std::uint64_t cycle = 0;
    std::string last = "initial frame";
    std::fstream trace;
    std::uint64_t origin = 0;
    unsigned branchInputs = 0;

    void check(bool ok, const std::string &detail) const {
        if (!ok) throw std::runtime_error("input " + std::to_string(run.inputs) + " (" + last + ") at " +
            (camera ? location(*camera) : "title") + ": " + detail);
    }
    void present() {
        const auto frame = visible.presentation();
        check(visible.isValid() && handler.acceptsFrame(frame), "stale frame");
        handler.framePresented(frame);
        handler.completeInputHandoff(frame);
    }
    InputContext context() const { return handler.inputContext(visible.presentation()); }

    // A newly due input gets its opportunity before the next idle redraw
    // rearms the ordinary two-tick wait, just as in the SDL input loop.
    void ready() {
        const auto actionable = [&] {
            const auto c = context();
            return c.readyForAction && (c.dialog || c.mainScreen != MainScreen::None);
        };
        for (unsigned i = 0; !actionable(); ++i) {
            check(i < 600 && !handler.finished(), "did not regain input");
            ++run.tick;
            handler.beginCycle(++cycle);
            if (actionable()) return;
            if (auto next = idle()) {
                visible = *next;
                present();
            }
        }
    }
    void send(const std::string &label, const PlayerAction &action) {
        last = label;
        ++run.inputs;
        handler.beginCycle(++cycle);
        const auto ticket = handler.displayedInput();
        check(ticket && handler.acceptsInputFrame(visible.presentation()) && context().readyForAction, "blocked");
        if (trace.is_open()) {
            ++branchInputs;
            const auto line = std::to_string(run.tick - origin) + " " + location(*camera) + " " + label;
            if (run.loading) {
                std::string expected;
                check(bool(std::getline(trace, expected)), "extra return input " + line);
                check(expected == line, "expected " + expected + ", got " + line);
            } else {
                trace << line << '\n';
                check(bool(trace), "cannot record return input");
            }
        }
        if (auto next = handler.withPresentedInput(action, *ticket, visible.presentation())) {
            visible = *next;
            present();
        }
    }
    void key(unsigned code) {
        const auto dialog = context().dialog;
        const auto action = dialog ? dialog->key(code) : std::nullopt;
        check(bool(action), "dialog did not offer key " + std::to_string(code));
        send("key " + std::to_string(code), *action);
    }
};

struct Trip : Driver {
    const XeenEventFlow &flow;
    const XeenPartyState &party;
    const XeenWorld &world;
    const XeenGameFlags &flags;
    const XeenGameplayServices &services;
    const fs::path &slot;

    void at(const XeenCamera &goal) const {
        check(xeen_state::sameCamera(*camera, goal), "expected " + location(goal));
    }
    XeenSaveSnapshot snapshot() const {
        auto value = XeenSaveState::capture(services.resources.signature, party, *camera, flags, world);
        value.name = services.saveName; // The title owns the name, not the party.
        check(value.journey && value.journey->context && value.journey->random, "missing Journey state");
        return value;
    }
    void same(const XeenSaveSnapshot &expected, const XeenSaveSnapshot &actual) const {
        if (XeenSaveFormat::encode(expected) != XeenSaveFormat::encode(actual))
            check(false, difference(expected, actual));
    }
    void ordinary() {
        ready();
        const auto input = context();
        check(input.mainScreen == MainScreen::Exploration && !input.dialog && flow.canSave(),
            "expected ordinary exploration");
        if (trace.is_open()) {
            // Private comparison data only. Neither title nor gameplay can see
            // these observations in the managed player directory.
            const auto path = run.base / ("step-" + std::to_string(branchInputs) + ".bin");
            if (run.loading) same(XeenSaveFile::read(path), snapshot());
            else XeenSaveFile::write(path, snapshot());
        }
    }
    void turn(NavigationAction action) {
        const bool right = action == NavigationAction::TurnRight;
        const auto direction = Direction((unsigned(Direction(camera->direction)) + (right ? 1 : 3)) % 4);
        const XeenCamera goal{camera->mapId, camera->x, camera->y, direction};
        send(right ? "Right" : "Left", action);
        ordinary();
        at(goal);
    }
    void walk(Direction direction, unsigned steps) {
        const auto d = unsigned(direction);
        const auto turns = (d + 4 - unsigned(Direction(camera->direction))) % 4;
        if (turns == 3) turn(NavigationAction::TurnLeft);
        else for (unsigned i = 0; i < turns; ++i) turn(NavigationAction::TurnRight);
        constexpr int dx[]{0, 1, 0, -1}, dy[]{1, 0, -1, 0};
        for (unsigned i = 0; i < steps; ++i) {
            const XeenCamera goal{camera->mapId, camera->x + dx[d], camera->y + dy[d], direction};
            send("Forward", NavigationAction::MoveForward);
            ready();
            for (unsigned n = 0; context().mainScreen == MainScreen::Combat; ++n) {
                check(n < 60 && !context().dialog, "combat did not resolve");
                send("Attack", AttackAction{});
                ready();
            }
            ordinary();
            at(goal);
        }
    }
    void quest(bool accepted) const {
        check(party.questFlags.isSet(XeenSide::Darkside, 16) == accepted, "wrong Darkside quest flag 16");
        const auto &banks = party.questFlags.values();
        check(std::none_of(banks.begin(), banks.begin() + XeenQuestFlags::kCount, [](bool flag) { return flag; }),
            "Clouds quest bank changed");
    }

    void outbound() {
        at({28, 18, 4, Direction::West});
        initial_oracle::roster(party, services.resources.loadInitialCharacters(), true);
        for (auto id : party.party.activeRosterIds())
            check(party.roster.at(id).permanentLevel == 1, "wrong starting level");
        check(party.encounterContext && party.encounterContext->difficulty == XeenDifficulty::Adventurer,
            "wrong difficulty");
        quest(false);
        ordinary();

        walk(Direction::West, 1);
        walk(Direction::South, 1);
        walk(Direction::West, 1);
        walk(Direction::South, 2);
        walk(Direction::West, 1);
        walk(Direction::South, 1);
        at({28, 15, 0, Direction::South});
        send("Leave Vertigo", InteractionAction{});
        ready();
        key('y');
        ordinary();
        at({23, 10, 12, Direction::South});

        walk(Direction::South, 2);
        walk(Direction::West, 2);
        turn(NavigationAction::TurnRight);
        at(pyramid);
        send("Clouds Pyramid", InteractionAction{});
        ordinary();
        at({castleview, 25, 21, Direction::North});
        walk(Direction::North, 3);
        walk(Direction::West, 3);
        at(jethro);
        quest(false);
        send("Jethro", InteractionAction{});
        ready();
        quest(false);
        // Jethro uses the single acknowledgment page (NPC mode 1).
        check(context().dialog && context().dialog->anyKey, "missing Jethro dialogue");
        key(InputKey::Enter);
        ordinary();
        at(jethro);
        quest(true);

        // Save to the current named slot through the player's control panel.
        auto expected = snapshot();
        expected.journey->playTimeSeconds = services.program.playTime(party.playTimeSeconds);
        send("Tab", ControlPanelAction{});
        key('s');
        same(expected, XeenSaveFile::read(slot));
        key(InputKey::Enter);
        key(InputKey::Escape);
        ordinary();
    }

    void journal() {
        // The only quest on this route is Darkside 16. Check the journal as
        // shown in Clouds against its original heading and one-based notes.
        const auto &text = flow.dosText();
        const auto notes = xeenJournalStrings(flow.loadJournalText(false), false);
        const std::vector<std::string> rows{std::string(text.scalar("DARKSIDE_OF_XEEN_LINE")),
            notes.at(XeenQuestFlags::kCount + 16 - 1)};
        const auto expected = drawXeenJournal(text, visible, services.font,
            {XeenJournalPage::Quests}, rows, flow.drawDialogSprite);
        send("View quests", QuestsAction{});
        key('q');
        check(visible.pixels == expected.pixels, "restored quest missing from the Clouds journal");
        key(InputKey::Escape);
        ordinary();
    }

    void travel() {
        present();
        check(run.samples == (run.loading ? 0u : 1u), "unexpected seed sampling");
        same(XeenSaveFile::read(slot), snapshot()); // Before the first input or idle pass.
        if (run.loading) ordinary();
        else outbound();
        at(jethro);
        quest(true);
        const auto saved = XeenSaveFile::read(slot);
        same(saved, snapshot());

        // HP and wake state are transient. The adjacent goblin is awake on
        // foot, asleep on Load. Its saved position still leads to the same fight.
        constexpr unsigned goblinRecord = 42;
        const auto actors = world.sessionState().regionalActors(castleview);
        check(actors.size() > goblinRecord, "missing Castleview goblin");
        const auto &goblin = actors[goblinRecord];
        check(goblin.x == 23 && goblin.y == 24 && goblin.activated == !run.loading, "goblin wake state");
        if (run.loading) {
            for (const auto &actor : actors) {
                if (actor.lifecycle != XeenActorLifecycle::Present) continue;
                check(!actor.activated && actor.statistics && actor.hp == actor.statistics->baseHp(),
                    "monster not reset on Load at record " + std::to_string(actor.id.recordIndex));
            }
        }

        origin = run.tick;
        trace.open(run.base / "return.txt", run.loading ? std::ios::in : std::ios::out);
        check(trace.is_open(), "cannot open return trace");
        walk(Direction::East, 4);
        turn(NavigationAction::TurnLeft);
        at({castleview, 26, 24, Direction::North});
        send("Castleview Pyramid", InteractionAction{});
        ordinary();
        at(pyramid);
        quest(true);
        const auto result = snapshot();
        const auto &monsters = result.map(castleview).monsters;
        check(monsters && monsters->slots.size() > goblinRecord &&
            monsters->slots[goblinRecord].lifecycle == XeenActorLifecycle::Defeated,
            "Castleview did not retain the defeated goblin");
        check(result.activeRosterIds == saved.activeRosterIds && result.questFlags == saved.questFlags,
            "party or quest banks changed on return");
        for (auto id : result.activeRosterIds)
            check(result.journey->supplements[id].inputs.experience > saved.journey->supplements[id].inputs.experience,
                "missing combat experience for member " + std::to_string(id));
        check(result.journey->random->count > saved.journey->random->count, "return never advanced the RNG");
        check(result.journey->context->minutes > saved.journey->context->minutes, "return never advanced game time");
        journal();
        if (run.loading) check(trace.peek() == std::char_traits<char>::eof() && trace.eof(), "missing return input");
        trace.close();
        check(!trace.fail(), "incomplete return trace");
        same(result, snapshot());
        same(saved, XeenSaveFile::read(slot));
        std::cerr << (run.loading ? "Load" : "New") << " inputs=" << run.inputs << " return=" << branchInputs
            << " ticks=" << run.tick - origin << " minutes=" << result.journey->context->minutes
            << " draws=" << saved.journey->random->count << "->" << result.journey->random->count
            << " state=" << result.journey->random->state << " xp=" << result.journey->supplements[0].inputs.experience
            << " at " << location(*camera) << '\n';
        std::cerr << "checkpoint=" << test_hash::sha256(XeenSaveFormat::encode(saved))
            << " final=" << test_hash::sha256(XeenSaveFormat::encode(result)) << '\n';
        run.finished = true;
    }
};
}

extern "C" std::optional<fs::path> placement() { return run.base / "MMModern" / "window.ini"; }

extern "C" std::uint64_t clockNanos() { return PresentationClock::boundary(run.tick); }

extern "C" fs::path isolated(const GameInstallation &installation, const fs::path &repo, const std::optional<fs::path> &) {
    return directory(installation, repo, run.base);
}

extern "C" bool title(const SdlWindow *, const IndexedFrame &first, const std::string &label, const Handler &handler,
        const std::function<bool()> &, const Idle &idle, const std::function<std::string()> &) {
    Driver d{handler, idle, first};
    if (label == "MMModern setup") {
        d.check(run.setup && !run.played && first.isValid(), "unexpected setup screen");
        const auto dialog = d.context().dialog;
        const auto enter = dialog ? dialog->key(InputKey::Enter) : std::nullopt;
        d.check(bool(enter), "setup has no Play key");
        handler(*enter);
        d.check(handler.finished(), "Play did not leave setup");
        run.played = true;
        return true;
    }
    d.present();
    if (handler.cutsceneControlQuit) {
        // The isolated player has already seen the story. Run the startup logos.
        for (unsigned n = 0; !handler.finished(); ++n) {
            d.check(run.startup && n < 2000, "startup did not reach the title");
            ++run.tick;
            handler.beginCycle(++d.cycle);
            if (auto next = idle()) {
                d.visible = *next;
                d.present();
            }
        }
        return true;
    }
    d.ready();
    d.key(InputKey::Escape);
    d.key(run.loading ? 'l' : 's');
    d.key('1');
    d.key(InputKey::Enter);
    if (!run.loading) {
        d.check(d.context().dialog && d.context().dialog->textEntry, "no name prompt");
        d.send("Name", TextInputAction{name});
        d.key(InputKey::Enter);
        d.key('a');
    }
    d.check(handler.finished(), "title did not start a game");
    return true;
}

extern "C" int campaign(const Application *app, const XeenGameplayServices &original, XeenCamera start,
        const std::optional<fs::path> &target, bool resume, XeenEncounterEntry entry, std::optional<std::uint32_t> overrideSeed) {
    child_test::require(resume == run.loading && target && !overrideSeed && original.initialSlot == 0 &&
        original.saveName == name && bool(original.restoreSnapshot) == resume, "wrong title entry or slot");
    auto services = original;
    const XeenCamera *camera = nullptr;
    const XeenPartyState *party = nullptr;
    const XeenGameFlags *flags = nullptr;
    const XeenWorld *world = nullptr;
    const XeenEventFlow *flow = nullptr;
    services.configureFlow = [&](auto &live, const auto &position) {
        original.configureFlow(live, position);
        flow = &live;
    };
    services.sampleJourneySeed = [] { ++run.samples; return seed; };
    services.observeGameplay = [&](const auto &w, auto &, const auto &p, const auto &c, const auto &f) {
        world = &w;
        party = &p;
        camera = &c;
        flags = &f;
    };
    services.show = [&](const IndexedFrame &first, const Handler &handler, const auto &, const Idle &idle, const auto &) {
        child_test::require(camera && party && flags && world && flow, "missing gameplay owners");
        Trip trip{{handler, idle, first, camera}, *flow, *party, *world, *flags, services, *target};
        if (run.startup) {
            trip.present();
            trip.ordinary();
            trip.at({28, 18, 4, Direction::West});
            trip.check(XeenSaveFile::read(*target).name == name, "New did not publish its slot");
            trip.walk(Direction::West, 1);
            run.finished = true;
        } else trip.travel();
        handler.closed();
        return true;
    };
    return play(app, services, start, target, resume, entry, overrideSeed);
}

int main(int argc, char **argv) {
    try {
        run.loading = argc == 5 && std::string(argv[1]) == "--load";
        run.setup = argc == 3 && std::string(argv[1]) == "--setup";
        run.startup = run.setup || argc == 2;
        child_test::require(argc == 3 || run.loading || run.startup, "usage: campaign [--load DIRECTORY] GAME SAVE_DUMP | [--setup] GAME");
        if (!run.startup) run.dump = fs::absolute(argv[argc - 1]);
        run.base = run.loading ? fs::path(argv[2]) : child_test::freshDirectory(fs::temp_directory_path() / "mmodern-campaign");
#ifndef _WIN32
        if (!run.loading) fs::permissions(run.base, fs::perms::owner_all);
#endif
        const auto player = run.base / "MMModern";
        child_test::require(portable_test::environment("MMODERN_PLAYER_DIR", player) &&
            portable_test::environment("MMODERN_SETTINGS_FILE", player / "settings.ini"), "cannot isolate player files");
        if (run.startup) {
            fs::create_directories(player);
            child_test::require(portable_test::environment("MMODERN_LOG_FILE", player / "mmodern.log") &&
                xeenWriteSeen(player / "settings.ini", true), "cannot isolate startup");
            if (run.setup) {
                std::ofstream folder(player / "game-folder.txt");
                folder << argv[2] << '\n';
                folder.close();
                child_test::require(bool(folder), "cannot remember installation");
            }
            // Windows uses the actual command line supplied by Get-MMGameArguments.
            {
                QuietCliOutput quiet;
                const int result = run.setup ? runWithArguments({argv[0]}) : playerMain(argc, argv);
                child_test::require(result == 0 && run.finished && run.played == run.setup, "player entry did not reach exploration");
            }
            std::cout << "Player entry reached Vertigo (17,4) West\n";
            child_test::removePassedRun(run.base);
            return 0;
        }
        {
            QuietCliOutput quiet;
            XeenProgramState program{XeenWallClock([] { return std::uint32_t(clockNanos() / 1000000000); })};
            Application app(program, MMODERN_TEST_UI_DATA, xeenSettingsFile());
            child_test::require(app.runTitleForTest(argv[argc - 2]) == 0 && run.finished, "campaign did not finish");
        }
        if (!run.loading) {
            const auto result = child_test::launch(fs::absolute(argv[0]),
                {"--load", run.base.u8string(), argv[1], argv[2]}, run.base / "load.log");
            std::cerr << result.output;
            child_test::require(result.exit == 0, "fresh title Load failed");
            std::cout << "Campaign passed with seed " << seed << '\n';
            child_test::removePassedRun(run.base);
        }
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << " (evidence: " << run.base << ")\n";
        return 1;
    }
}
