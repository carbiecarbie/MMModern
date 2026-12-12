#pragma once
// Shared player path for the campaign and compatibility tests. Each executable
// supplies its title choices and gameplay observations, with one run per process.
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
// Each process owns one Application and one title selection. Only the slot and
// the uninterrupted run's observations survive the process boundary.
struct Run {
    fs::path base, dump;
    std::ostream *actions = nullptr;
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
        if (run.actions) *run.actions << "input " << run.tick << ' ' << label << '\n';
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
            if (!handler.finished()) present();
        }
    }
    void key(unsigned code) {
        const auto dialog = context().dialog;
        const auto action = dialog ? dialog->key(code) : std::nullopt;
        check(bool(action), "dialog did not offer key " + std::to_string(code));
        send("key " + std::to_string(code), *action);
    }
};

struct Journey : Driver {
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
};
}

extern "C" std::optional<fs::path> placement() { return run.base / "MMModern" / "window.ini"; }

extern "C" std::uint64_t clockNanos() { return PresentationClock::boundary(run.tick); }

extern "C" fs::path isolated(const GameInstallation &installation, const fs::path &repo, const std::optional<fs::path> &) {
    return directory(installation, repo, run.base);
}
