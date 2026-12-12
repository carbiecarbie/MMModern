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
#include "XeenJourneyDriver.h"

namespace {
constexpr std::uint32_t seed = 1;
constexpr char name[] = "Campaign";
const XeenMapIdentity castleview{XeenSide::Darkside, 29};
const XeenCamera pyramid{23, 8, 10, Direction::North};
const XeenCamera jethro{castleview, 22, 24, Direction::West};

struct Trip : Journey {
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
        Trip trip{{{handler, idle, first, camera}, *flow, *party, *world, *flags, services, *target}};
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
