// M129: fingers in the production SDL loop, driven by pushed SDL_FINGER* events
// whose place comes from the published layout. No touch screen is needed.
#include "SdlScriptedTestWait.h"
#include "platform/sdl/SdlTouch.h"
#include "platform/sdl/SdlTouchPanel.h"
#include "platform/sdl/SdlWindow.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace mmodern;

static unsigned cursors = 0; // Copies of the 2x2 test cursor.
extern "C" int __real_SDL_RenderCopy(SDL_Renderer *, SDL_Texture *, const SDL_Rect *, const SDL_Rect *);
extern "C" int __wrap_SDL_RenderCopy(SDL_Renderer *renderer, SDL_Texture *texture, const SDL_Rect *source, const SDL_Rect *target) {
    int width = 0, height = 0;
    if (SDL_QueryTexture(texture, nullptr, nullptr, &width, &height) == 0 && width == 2 && height == 2) ++cursors;
    return __real_SDL_RenderCopy(renderer, texture, source, target);
}
extern "C" int __real_SDL_WaitEventTimeout(SDL_Event *, int);
extern "C" int __wrap_SDL_WaitEventTimeout(SDL_Event *event, int timeout) {
    return __real_SDL_WaitEventTimeout(event, sdl_test::scriptedWaitTimeout(timeout));
}

namespace {
void check(bool value, const std::string &message) { if (!value) throw std::runtime_error(message); }
using Names = std::vector<std::string>;
namespace K = InputKey;

void push(SDL_Event event) { check(SDL_PushEvent(&event) == 1, "SDL_PushEvent failed"); }
void quit() { SDL_Event e{}; e.type = SDL_QUIT; push(e); }
void mouse(Uint32 type, Uint8 button, std::pair<int, int> at) {
    SDL_Event e{}; e.type = type; e.button.button = button; e.button.state = type == SDL_MOUSEBUTTONDOWN ? SDL_PRESSED : SDL_RELEASED;
    e.button.x = at.first; e.button.y = at.second; push(e);
}
void focusLost() { SDL_Event e{}; e.type = SDL_WINDOWEVENT; e.window.event = SDL_WINDOWEVENT_FOCUS_LOST; push(e); }
void pad(SDL_GameControllerButton b, bool down) {
    SDL_Event e{}; e.type = down ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
    e.cbutton.which = 7; e.cbutton.button = Uint8(b); e.cbutton.state = down ? SDL_PRESSED : SDL_RELEASED; push(e);
}

// At a place of the window, in its pixels: the dummy driver's output has the same.
constexpr int kWidth = 960, kHeight = 440;
void finger(Uint32 type, int id, std::pair<int, int> at) {
    SDL_Event e{}; e.type = type; e.tfinger.fingerId = id; e.tfinger.pressure = 1;
    e.tfinger.x = (at.first + .5f) / kWidth; e.tfinger.y = (at.second + .5f) / kHeight; push(e);
}
std::pair<int, int> place(unsigned key) {
    const auto view = SdlTouch::instance().view();
    for (const auto &button : view.layout.buttons) if (button.key == key) {
        const auto rect = view.layout.rect(button);
        return {rect.x + rect.width / 2, rect.y + rect.height / 2};
    }
    throw std::runtime_error("no button for key " + std::to_string(key));
}
bool shown(unsigned key) {
    const auto view = SdlTouch::instance().view();
    return std::any_of(view.layout.buttons.begin(), view.layout.buttons.end(), [&](const auto &button) { return button.key == key; });
}
std::pair<int, int> picture(double x, double y) {
    const auto rect = SdlTouch::instance().view().layout.picture;
    return {rect.x + int((x + .5) * rect.width / 320), rect.y + int((y + .5) * rect.height / 200)};
}
void press(int id, unsigned key) { finger(SDL_FINGERDOWN, id, place(key)); }
void lift(int id) { finger(SDL_FINGERUP, id, {0, 0}); }
void tap(int id, unsigned key) { press(id, key); lift(id); }
void tapPicture(int id, double x, double y) { finger(SDL_FINGERDOWN, id, picture(x, y)); finger(SDL_FINGERUP, id, picture(x, y)); }

std::string label(const PlayerAction &action) {
    if (const auto *nav = std::get_if<NavigationAction>(&action)) {
        constexpr const char *names[]{"fwd", "back", "left", "right", "sl", "sr"};
        constexpr NavigationAction all[]{NavigationAction::MoveForward, NavigationAction::MoveBackward, NavigationAction::TurnLeft,
            NavigationAction::TurnRight, NavigationAction::StrafeLeft, NavigationAction::StrafeRight};
        for (unsigned i = 0; i < 6; ++i) if (*nav == all[i]) return names[i];
    }
    if (std::holds_alternative<InteractionAction>(action)) return "space";
    if (std::holds_alternative<AttackAction>(action)) return "attack";
    if (std::holds_alternative<CastSpellAction>(action)) return "cast";
    if (std::holds_alternative<ShootAction>(action)) return "shoot";
    if (std::holds_alternative<RestAction>(action)) return "rest";
    if (std::holds_alternative<WaitAction>(action)) return "wait";
    if (std::holds_alternative<MapAction>(action)) return "map";
    if (std::holds_alternative<QuickFightAction>(action)) return "quick";
    if (std::holds_alternative<CancelInteractionAction>(action)) return "esc";
    if (std::holds_alternative<AcknowledgeAction>(action)) return "ack";
    if (std::holds_alternative<YesAction>(action)) return "yes";
    if (std::holds_alternative<NoAction>(action)) return "no";
    if (const auto *slot = std::get_if<SelectInventorySlotAction>(&action)) return "slot:" + std::to_string(slot->slot);
    if (const auto *member = std::get_if<SelectMemberAction>(&action)) return "member:" + std::to_string(member->partyIndex);
    if (const auto *k = std::get_if<DialogKeyAction>(&action)) return "key:" + std::to_string(k->key);
    return "?" + std::to_string(action.index());
}
std::shared_ptr<const DialogInput> dialogOf(std::vector<unsigned> keys, std::vector<DialogHit> hits = {}, bool anyClick = false) {
    auto dialog = std::make_shared<DialogInput>();
    dialog->keys = std::move(keys); dialog->hits = std::move(hits); dialog->anyClick = dialog->anyKey = anyClick;
    return dialog;
}

// Fake readiness and clock, the real event queue, loop and window.
struct Loop {
    MainScreen screen = MainScreen::Exploration;
    std::shared_ptr<const DialogInput> dialog;
    bool queueable = true, ready = true;
    std::array<std::string, 3> foes;
    std::uint64_t context = 1, epoch = 1, presented = 0, clock = 0;
    unsigned stage = 0;
    Names delivered;
    std::vector<std::uint64_t> deliveredAt;
    std::function<void(const PlayerAction &)> observe;
    void expect(bool value, const std::string &message) const {
        std::string list; for (const auto &name : delivered) list += " " + name;
        check(value, message + ", stage " + std::to_string(stage) + ", delivered:" + list);
    }
    void run(const char *name, const std::function<void(Loop &)> &script) {
        IndexedFrame frame; frame.width = 320; frame.height = 200; frame.pixels.resize(64000);
        SdlWindow::FrameUpdateHandler handler = [](const auto &) -> std::optional<IndexedFrame> { throw std::runtime_error("unversioned action"); };
        handler.protectAllKeys = true;
        handler.displayedInput = [&] { return std::optional<std::uint64_t>{epoch}; };
        handler.presentationClock = [&] { return clock; };
        handler.cursorImage = [] { IndexedFrame image(2, 2, {1, 1, 1, 1}); image.palette[3] = 255; return image; };
        handler.inputContext = [&](const auto &) {
            InputContext c; c.contextId = context; c.acceptsQueuedInput = queueable; c.readyForAction = ready && presented == epoch;
            c.mainScreen = screen; c.dialog = dialog; c.foes = foes; return c;
        };
        handler.framePresented = [&](const auto &) { presented = epoch; };
        handler.withPresentedInput = [&](const PlayerAction &action, auto token, const auto &) -> std::optional<IndexedFrame> {
            if (token != epoch) return {};
            delivered.push_back(label(action)); deliveredAt.push_back(clock);
            if (observe) observe(action);
            ++epoch; return frame;
        };
        // Every turn of the loop, also while a click waits for its release. The first
        // ones take the events of the window before this one, its lost focus included.
        unsigned opening = 3;
        std::exception_ptr failure;
        handler.beginCycle = [&](auto) {
            if (opening && opening--) return;
            try { expect(stage < 80, "test timeout"); script(*this); ++stage; }
            catch (...) { failure = std::current_exception(); throw; }
        };
        const sdl_test::ScriptedWait wait;
        const bool ok = SdlWindow().showInteractive(frame, name, handler, [] { return true; }, []() -> std::optional<IndexedFrame> { return std::nullopt; });
        if (failure) std::rethrow_exception(failure);
        expect(ok, "loop failed");
        std::cout << name << " passed\n";
    }
};

void setting(const std::filesystem::path &file, bool touch) {
    std::ofstream(file) << "touch=" << (touch ? "on" : "off") << "\nwidth=" << kWidth << "\nheight=" << kHeight << "\naspect=4:3\ncontroller=on\n";
    SdlWindow::rememberPlacement(file, false);
    check(SdlWindow::touchSetting() == touch, "the touch setting was not read");
}

void optionOff() {
    Loop loop;
    loop.run("touch-off", [](Loop &l) {
        if (l.stage == 0) {
            l.expect(!SdlTouch::instance().enabled() && !SDL_GetHint(SDL_HINT_TOUCH_MOUSE_EVENTS) && !SDL_GetHint(SDL_HINT_MOUSE_TOUCH_EVENTS), "SDL's settings");
            for (int x = 20; x < kWidth; x += 40) { finger(SDL_FINGERDOWN, x, {x, 300}); finger(SDL_FINGERUP, x, {x, 300}); }
        } else if (l.stage == 4) { l.expect(l.delivered.empty(), "a finger acted with the option off"); quit(); }
    });
}

// A held button walks the steps of the held key, also when the finger slides away,
// and none after the finger leaves.
void heldButton() {
    std::vector<std::vector<std::uint64_t>> times; std::vector<Names> actions;
    for (const bool touch : {false, true}) {
        Loop loop;
        loop.run(touch ? "held-button-walk" : "held-key-walk", [&](Loop &l) {
            const auto key = [&](bool down) {
                if (touch) { if (down) press(1, K::Up); else lift(1); return; }
                SDL_Event e{}; e.type = down ? SDL_KEYDOWN : SDL_KEYUP; e.key.keysym.sym = SDLK_UP; e.key.keysym.scancode = SDL_SCANCODE_UP; push(e);
            };
            if (l.stage == 0) key(true);
            else if (l.stage == 2) { l.clock = 499999999; if (touch) finger(SDL_FINGERMOTION, 1, place(K::Down)); }
            else if (l.stage == 4) l.clock = 500000000;
            else if (l.stage == 6 || l.stage == 8) l.clock += 100000000;
            else if (l.stage == 10) { key(false); l.clock += 2000000000; }
            else if (l.stage == 14) { times.push_back(l.deliveredAt); actions.push_back(l.delivered); quit(); }
        });
    }
    std::string seen;
    for (unsigned i = 0; i < 2; ++i) for (std::size_t n = 0; n < actions[i].size(); ++n)
        seen += (n ? " " : i ? ", button: " : "key: ") + actions[i][n] + "@" + std::to_string(times[i][n]);
    check(actions[0] == actions[1] && times[0] == times[1] && actions[0].size() >= 3, "a held button differs from its held key: " + seen);
}

void twoFingers() {
    Loop loop;
    loop.run("walking-and-acting", [](Loop &l) {
        if (l.stage == 0) press(1, K::Up);
        else if (l.stage == 2) {
            const auto view = SdlTouch::instance().view();
            for (std::size_t i = 0; i < view.down.size(); ++i) l.expect(view.down[i] == (view.layout.buttons[i].key == K::Up), "the drawn press");
            tap(2, K::Space);
        }
        else if (l.stage == 5) l.clock = 600000000;
        else if (l.stage == 7) { lift(1); l.clock += 2000000000; }
        else if (l.stage == 10) { l.expect(l.delivered == Names{"fwd", "space", "fwd"}, "walk, act and walk on"); quit(); }
    });
}

// One count for fingers and controller: letting one go never ends the other's hold.
std::vector<std::pair<Uint32, SDL_Scancode>> keysSeen;
int recordKeys(void *, SDL_Event *event) {
    if (event->type == SDL_KEYDOWN || event->type == SDL_KEYUP) keysSeen.push_back({event->type, event->key.keysym.scancode});
    return 1;
}
void sharedWithController() {
    for (const bool fingerFirst : {false, true}) {
        keysSeen.clear();
        Loop loop;
        loop.run("finger-and-controller", [&](Loop &l) {
            const auto touch = [](bool down) { if (down) press(1, K::Up); else lift(1); };
            const auto controller = [](bool down) { pad(SDL_CONTROLLER_BUTTON_DPAD_UP, down); };
            if (l.stage == 0) { SDL_AddEventWatch(&recordKeys, nullptr); if (fingerFirst) touch(true); else controller(true); }
            else if (l.stage == 2) { if (fingerFirst) controller(true); else touch(true); }
            else if (l.stage == 4) { if (fingerFirst) touch(false); else controller(false); }
            else if (l.stage == 6) { l.expect(keysSeen.size() == 1, "one release ended the other's hold: " + std::to_string(keysSeen.size())); l.clock = 600000000; }
            else if (l.stage == 9) { if (fingerFirst) controller(false); else touch(false); l.clock += 2000000000; }
            else if (l.stage == 12) {
                SDL_DelEventWatch(&recordKeys, nullptr);
                l.expect(keysSeen == std::vector<std::pair<Uint32, SDL_Scancode>>{{SDL_KEYDOWN, SDL_SCANCODE_UP}, {SDL_KEYUP, SDL_SCANCODE_UP}}, "one make and one break");
                l.expect(l.delivered == Names{"fwd", "fwd"}, "the steps of one held key");
                quit();
            }
        });
    }
    keysSeen.clear();
    Loop loop; // Ctrl too: both strafes hold it.
    loop.run("shared-ctrl", [&](Loop &l) {
        if (l.stage == 0) { SDL_AddEventWatch(&recordKeys, nullptr); press(1, ControllerKey::StrafeLeft); }
        else if (l.stage == 2) pad(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, true);
        else if (l.stage == 4) lift(1);
        else if (l.stage == 6) {
            l.expect(std::count(keysSeen.begin(), keysSeen.end(), std::make_pair(Uint32(SDL_KEYUP), SDL_SCANCODE_LCTRL)) == 0, "the finger released the controller's Ctrl");
            pad(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, false);
        } else if (l.stage == 8) {
            SDL_DelEventWatch(&recordKeys, nullptr);
            l.expect(std::count(keysSeen.begin(), keysSeen.end(), std::make_pair(Uint32(SDL_KEYUP), SDL_SCANCODE_LCTRL)) == 1, "Ctrl stayed down");
            l.expect(l.delivered == Names{"sl", "sr"}, "both strafes"); quit();
        }
    });
}

// A tap of the picture is a click there, or on the small button beside it.
void pictureTaps() {
    Loop loop; loop.screen = MainScreen::None; loop.queueable = false;
    loop.dialog = dialogOf({'a', 'b', K::Escape}, {{100, 100, 110, 108, 'a'}, {100, 114, 110, 122, 'b'}});
    loop.run("picture-taps", [](Loop &l) {
        if (l.stage == 0) tapPicture(1, 105, 104);
        else if (l.stage == 3) tapPicture(1, 105, 97); // Three rows above.
        else if (l.stage == 6) tapPicture(1, 105, 112); // Between both, nearer to the second.
        else if (l.stage == 9) tapPicture(1, 105, 80);
        else if (l.stage == 12) { // The first finger owns the click.
            finger(SDL_FINGERDOWN, 1, picture(105, 104)); finger(SDL_FINGERDOWN, 2, picture(105, 118));
            finger(SDL_FINGERUP, 2, picture(105, 118));
        } else if (l.stage == 14) { l.expect(l.delivered.size() == 3, "a second finger ended the click"); finger(SDL_FINGERUP, 1, picture(105, 104)); }
        else if (l.stage == 17) { l.expect(l.delivered == Names{"key:97", "key:97", "key:98", "key:97"}, "the clicks"); quit(); }
    });
}

// A finger the system takes away acts on nothing that still waits for its release.
void cancellation() {
    {   Loop loop; loop.screen = MainScreen::None; loop.queueable = false;
        loop.dialog = dialogOf({'y', K::Escape}, {{100, 100, 120, 120, 'y'}});
        loop.run("canceled-confirmation", [](Loop &l) {
            if (l.stage == 0) finger(SDL_FINGERDOWN, 1, picture(110, 110));
            else if (l.stage == 2) { SdlTouch::instance().cancel(1); finger(SDL_FINGERUP, 1, picture(110, 110)); }
            else if (l.stage == 5) { l.expect(l.delivered.empty(), "a canceled click acted"); tapPicture(1, 110, 110); }
            else if (l.stage == 8) { l.expect(l.delivered == Names{"key:121"}, "the next click"); quit(); }
        });
    }
    {   Loop loop; // The main screen queues its clicks.
        loop.run("canceled-queued-click", [](Loop &l) {
            if (l.stage == 0) finger(SDL_FINGERDOWN, 1, picture(247, 84)); // Shoot.
            else if (l.stage == 2) { SdlTouch::instance().cancel(1); finger(SDL_FINGERUP, 1, picture(247, 84)); }
            else if (l.stage == 5) { l.expect(l.delivered.empty(), "a canceled queued click acted"); tapPicture(1, 247, 84); }
            else if (l.stage == 8) { l.expect(l.delivered == Names{"shoot"}, "the next queued click"); quit(); }
        });
    }
    {   Loop loop;
        loop.run("canceled-button", [](Loop &l) {
            if (l.stage == 0) { press(1, K::Up); press(2, K::Right); }
            else if (l.stage == 3) { SdlTouch::instance().cancel(1); finger(SDL_FINGERUP, 1, place(K::Up)); l.clock = 600000000; }
            else if (l.stage == 6) {
                l.expect(l.delivered == Names{"fwd", "right", "right"}, "the canceled key repeated, or the other finger's stopped");
                quit();
            }
        });
    }
}

// It drops its own press and no other.
void cancellationOwner() {
    {   Loop loop;
        loop.run("canceled-before-another-press", [](Loop &l) {
            if (l.stage == 0) finger(SDL_FINGERDOWN, 1, picture(247, 84)); // Shoot.
            else if (l.stage == 2) mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_RIGHT, picture(100, 60));
            else if (l.stage == 4) { SdlTouch::instance().cancel(1); finger(SDL_FINGERUP, 1, picture(247, 84)); }
            else if (l.stage == 6) mouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_RIGHT, picture(100, 60));
            else if (l.stage == 9) { l.expect(l.delivered == Names{"space"}, "only the other button acts"); quit(); }
        });
    }
    {   Loop loop; loop.screen = MainScreen::None; loop.queueable = false;
        loop.dialog = dialogOf({'y', K::Escape}, {{100, 100, 120, 120, 'y'}});
        loop.run("a-mouse-button-under-a-finger", [](Loop &l) {
            if (l.stage == 0) finger(SDL_FINGERDOWN, 1, picture(110, 110));
            else if (l.stage == 2) { mouse(SDL_MOUSEBUTTONDOWN, SDL_BUTTON_LEFT, picture(200, 60)); mouse(SDL_MOUSEBUTTONUP, SDL_BUTTON_LEFT, picture(200, 60)); }
            else if (l.stage == 5) { l.expect(l.delivered.empty(), "the mouse let the finger's click go"); finger(SDL_FINGERUP, 1, picture(110, 110)); }
            else if (l.stage == 8) { l.expect(l.delivered == Names{"key:121"}, "the finger's own release"); quit(); }
        });
    }
    {   Loop loop; loop.screen = MainScreen::None; loop.queueable = false;
        loop.dialog = dialogOf({'y', 'n', K::Escape}, {{100, 100, 120, 120, 'y'}, {150, 100, 170, 120, 'n'}});
        loop.run("canceled-after-a-whole-press", [](Loop &l) {
            if (l.stage == 0) {
                tapPicture(1, 110, 110); finger(SDL_FINGERDOWN, 1, picture(160, 110));
                SdlTouch::instance().cancel(1); finger(SDL_FINGERUP, 1, picture(160, 110));
            } else if (l.stage == 4) { l.expect(l.delivered == Names{"key:121"}, "the press before the canceled one"); quit(); }
        });
    }
    {   Loop loop; loop.screen = MainScreen::None; loop.queueable = false;
        loop.dialog = dialogOf({'y', K::Escape}, {{100, 100, 120, 120, 'y'}});
        loop.run("canceled-outside-a-window", [](Loop &l) { // SDL never reports this release.
            if (l.stage == 0) { SdlTouch::instance().cancel(1); tapPicture(1, 110, 110); }
            else if (l.stage == 4) { l.expect(l.delivered == Names{"key:121"}, "an old cancellation reached a new touch"); quit(); }
        });
    }
}

// A held button belongs to the screen where it was pressed.
void changedContext() {
    Loop loop;
    loop.observe = [&](const PlayerAction &) {
        if (loop.dialog) return;
        ++loop.context; loop.screen = MainScreen::None; loop.queueable = false; loop.dialog = dialogOf({'y', 'n'});
    };
    loop.run("walking-into-a-question", [](Loop &l) {
        if (l.stage == 0) press(1, K::Up);
        else if (l.stage == 3) { l.expect(!shown(K::Up) && shown('y') && shown('n'), "the buttons of the question"); l.clock = 600000000; }
        else if (l.stage == 6) {
            const auto down = SdlTouch::instance().view().down;
            l.expect(l.delivered == Names{"fwd"} && std::count(down.begin(), down.end(), true) == 0, "the held button crossed to the question");
            tap(2, 'y');
        } else if (l.stage == 9) {
            l.expect(l.delivered == Names{"fwd", "yes"} || l.delivered == Names{"fwd", "key:121"}, "answering while the first finger stays down");
            lift(1); quit();
        }
    });
}

// Combat keeps the context of exploration, and its buttons are others.
void combatButtons() {
    Loop loop;
    loop.run("combat-buttons", [](Loop &l) {
        if (l.stage == 0) press(1, K::Up);
        else if (l.stage == 2) { l.screen = MainScreen::Combat; l.foes = {"Orc", "", "Ogre"}; }
        else if (l.stage == 4) {
            l.expect(!shown(K::Up) && shown('a') && shown('1') && !shown('2') && shown('3'), "the buttons of combat");
            l.clock = 600000000;
        } else if (l.stage == 6) { l.expect(l.delivered == Names{"fwd"}, "walking went on in combat"); tap(2, 'a'); }
        else if (l.stage == 9) tap(2, '3');
        else if (l.stage == 12) { l.expect(l.delivered == Names{"fwd", "attack", "slot:2"}, "attack and target"); tap(2, 0); }
        else if (l.stage == 14) { l.expect(shown('m') && shown(K::Left) && !shown('b'), "the other page"); tap(2, 'm'); }
        else if (l.stage == 17) { l.expect(l.delivered.size() == 4 && l.delivered.back() == "map", "a command of the other page"); l.screen = MainScreen::Exploration; }
        else if (l.stage == 19) { l.expect(shown(K::Up) && !shown('w'), "the first page comes back with the screen"); quit(); }
    });
}

// Rest and Run are the same key.
void combatSameKey() {
    Loop loop;
    loop.run("rest-held-into-combat", [](Loop &l) {
        if (l.stage == 0) press(1, 'r');
        else if (l.stage == 3) { l.expect(l.delivered == Names{"rest"}, "resting"); l.screen = MainScreen::Combat; l.foes = {"Orc", "", ""}; }
        else if (l.stage == 5) {
            const auto down = SdlTouch::instance().view().down;
            l.expect(shown('r') && std::count(down.begin(), down.end(), true) == 0, "Rest became Run under the finger");
            l.clock = 600000000;
        } else if (l.stage == 8) { l.expect(l.delivered == Names{"rest"}, "the held key acted in combat"); lift(1); quit(); }
    });
}

// The picture changes under a finger that still touches it: Rest gives its place to Attack.
void combatUnderFinger() {
    Loop loop;
    loop.run("picture-held-into-combat", [](Loop &l) {
        if (l.stage == 0) { finger(SDL_FINGERDOWN, 1, picture(297, 84)); l.screen = MainScreen::Combat; l.foes = {"Orc", "", ""}; }
        else if (l.stage == 3) finger(SDL_FINGERUP, 1, picture(297, 84));
        else if (l.stage == 6) { l.expect(l.delivered.empty(), "a touch of exploration acted in combat"); tapPicture(1, 297, 84); }
        else if (l.stage == 9) { l.expect(l.delivered == Names{"attack"}, "the next touch"); quit(); }
    });
}

// A step hides the buttons for a moment; the held one goes on.
void hiddenButtons() {
    Loop loop;
    loop.run("buttons-hidden-by-a-step", [](Loop &l) {
        if (l.stage == 0) press(1, K::Up);
        else if (l.stage == 2) l.screen = MainScreen::None;
        else if (l.stage == 4) { l.expect(!shown(K::Up), "buttons without a screen"); l.screen = MainScreen::Exploration; }
        else if (l.stage == 6) l.clock = 600000000;
        else if (l.stage == 9) { l.expect(l.delivered == Names{"fwd", "fwd"}, "the held step stopped"); lift(1); quit(); }
    });
}

// The controller's lost hold does not swallow a finger's press of the same key.
void focusReturnsWithController() {
    Loop loop;
    loop.run("finger-after-controller-lost-focus", [](Loop &l) {
        if (l.stage == 0) pad(SDL_CONTROLLER_BUTTON_DPAD_UP, true);
        else if (l.stage == 3) {
            l.expect(l.delivered == Names{"fwd"}, "the controller's step");
            focusLost(); SDL_Event e{}; e.type = SDL_WINDOWEVENT; e.window.event = SDL_WINDOWEVENT_FOCUS_GAINED; push(e); press(1, K::Up);
        } else if (l.stage == 6) { l.expect(l.delivered == Names{"fwd", "fwd"}, "the finger's step"); l.clock = 600000000; }
        else if (l.stage == 9) { l.expect(l.delivered == Names{"fwd", "fwd", "fwd"}, "the finger's held step"); lift(1); pad(SDL_CONTROLLER_BUTTON_DPAD_UP, false); quit(); }
    });
}

// A touch that begins after the focus came back is not part of what was lost.
void focusReturns() {
    Loop loop; loop.screen = MainScreen::None; loop.queueable = false;
    loop.dialog = dialogOf({'y', K::Escape}, {{100, 100, 120, 120, 'y'}});
    loop.run("touch-after-focus-returned", [](Loop &l) {
        if (l.stage == 0) {
            finger(SDL_FINGERDOWN, 1, picture(110, 110)); focusLost();
            SDL_Event e{}; e.type = SDL_WINDOWEVENT; e.window.event = SDL_WINDOWEVENT_FOCUS_GAINED; push(e);
            finger(SDL_FINGERDOWN, 2, picture(110, 110));
        } else if (l.stage == 2) { l.expect(l.delivered.empty(), "a click before its release"); lift(1); }
        else if (l.stage == 4) { l.expect(l.delivered.empty(), "the lost touch acted"); finger(SDL_FINGERUP, 2, picture(110, 110)); }
        else if (l.stage == 7) { l.expect(l.delivered == Names{"key:121"}, "the touch after the focus returned"); tapPicture(1, 110, 110); }
        else if (l.stage == 10) { l.expect(l.delivered.size() == 2, "the button stayed pressed"); quit(); }
    });
}

void focusLoss() {
    Loop loop;
    loop.run("focus-loss", [](Loop &l) {
        if (l.stage == 0) press(1, K::Up);
        else if (l.stage == 2) focusLost();
        else if (l.stage == 4) l.clock = 600000000;
        else if (l.stage == 6) { l.expect(l.delivered == Names{"fwd"}, "the step repeated after the focus left"); lift(1); tap(1, K::Up); }
        else if (l.stage == 9) { l.expect(l.delivered == Names{"fwd", "fwd"}, "the next press"); quit(); }
    });
}

void nestedWindow() {
    Loop outer; bool nested = false;
    outer.observe = [&](const PlayerAction &) {
        if (nested) return;
        nested = true;
        Loop inner; inner.screen = MainScreen::None; inner.queueable = false; inner.dialog = dialogOf({K::Enter});
        inner.run("nested-window", [](Loop &l) {
            if (l.stage == 1) l.expect(shown(K::Enter) && !shown(K::Up), "the buttons of the nested window");
            else if (l.stage == 2) tap(3, K::Enter);
            else if (l.stage == 5) { l.expect(l.delivered.size() == 1, "the button of the nested window"); quit(); }
        });
        check(shown(K::Up), "the first window did not get its buttons back");
    };
    outer.run("nested-window-caller", [&](Loop &l) {
        if (l.stage == 0) press(1, K::Up);
        else if (l.stage == 3) l.clock = 600000000;
        else if (l.stage == 6) { l.expect(nested && l.delivered == Names{"fwd"}, "a finger held across a nested window walked on"); lift(1); tap(1, K::Up); }
        else if (l.stage == 9) { l.expect(l.delivered == Names{"fwd", "fwd"}, "walking after the nested window"); quit(); }
    });
    check(!SdlTouch::instance().published(), "the last window did not withdraw its context");
}

// A finger that touches the picture as a window opens over it holds nothing there.
void nestedPicture() {
    Loop outer; bool nested = false;
    outer.observe = [&](const PlayerAction &) {
        if (nested) return;
        nested = true;
        finger(SDL_FINGERDOWN, 2, picture(247, 84));
        Loop inner; inner.screen = MainScreen::None; inner.queueable = false;
        inner.dialog = dialogOf({'y', K::Escape}, {{100, 100, 120, 120, 'y'}});
        inner.run("nested-under-a-finger", [](Loop &l) {
            if (l.stage == 1) tapPicture(3, 110, 110);
            else if (l.stage == 4) { l.expect(l.delivered == Names{"key:121"}, "the finger of the other window kept the picture"); quit(); }
        });
    };
    outer.run("nested-picture-caller", [&](Loop &l) {
        if (l.stage == 0) tap(1, K::Space);
        else if (l.stage == 4) { l.expect(nested && l.delivered == Names{"space"}, "the opening action"); finger(SDL_FINGERUP, 2, picture(247, 84)); }
        else if (l.stage == 7) { l.expect(l.delivered == Names{"space"}, "a finger acted across windows"); tapPicture(2, 247, 84); }
        else if (l.stage == 10) { l.expect(l.delivered == Names{"space", "shoot"}, "the picture after the nested window"); quit(); }
    });
}

// Presses arrive on another thread while the loop lets go: the queue keeps makes
// and breaks of the key in turn.
std::atomic<bool> keyDown{false}, keyDisorder{false};
std::atomic<unsigned> keyMakes{0}, loopBreaks{0};
std::thread::id loopThread;
int followKey(void *, SDL_Event *event) {
    if ((event->type == SDL_KEYDOWN || event->type == SDL_KEYUP) && event->key.keysym.scancode == SDL_SCANCODE_UP) {
        const bool down = event->type == SDL_KEYDOWN;
        if (keyDown.exchange(down) == down) keyDisorder = true;
        if (down) ++keyMakes; else if (std::this_thread::get_id() == loopThread) ++loopBreaks;
    }
    return 1;
}
void threads() {
    check(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) == 0, "SDL_Init failed");
    auto &touch = SdlTouch::instance();
    touch.configure(true);
    touch.measure({1, kWidth, kHeight, 320, 200}, kWidth, kHeight, 0);
    loopThread = std::this_thread::get_id();
    SDL_AddEventWatch(&followKey, nullptr);
    TouchContext context; context.input.screen = MainScreen::Exploration; context.input.contextId = 1;
    touch.publish(context);
    const auto at = place(K::Up);
    std::atomic<bool> done{false};
    std::thread fingers([&] {
        while (!done) for (const Uint32 type : {SDL_FINGERDOWN, SDL_FINGERUP}) {
            SDL_Event e{}; e.type = type; e.tfinger.fingerId = 1;
            e.tfinger.x = (at.first + .5f) / kWidth; e.tfinger.y = (at.second + .5f) / kHeight; SDL_PushEvent(&e);
            std::this_thread::sleep_for(std::chrono::microseconds(type == SDL_FINGERDOWN ? 50 : 0));
        }
    });
    const auto start = SDL_GetTicks();
    while (loopBreaks < 30 && SDL_GetTicks() - start < 8000) {
        ++context.input.contextId; touch.publish(context);
        if (context.input.contextId % 16 == 0) SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    }
    done = true; fingers.join();
    touch.publish(std::nullopt);
    SDL_DelEventWatch(&followKey, nullptr);
    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    touch.configure(false);
    SDL_Quit();
    check(!keyDisorder && !keyDown, "makes and breaks of two threads out of turn");
    check(loopBreaks >= 30, "the threads never met: " + std::to_string(keyMakes) + ", " + std::to_string(loopBreaks));
    std::cout << "two-threads passed\n";
}

void pointerHidden() {
    Loop loop;
    loop.run("hidden-pointer", [](Loop &l) {
        const auto mouse = [](int x) { SDL_WarpMouseInWindow(SDL_GetMouseFocus(), x, 200); };
        if (l.stage == 0) mouse(400);
        else if (l.stage == 2) cursors = 0;
        else if (l.stage == 4) { l.expect(cursors, "no pointer for the mouse"); tapPicture(1, 100, 60); }
        else if (l.stage == 6) cursors = 0;
        else if (l.stage == 8) { l.expect(!cursors, "a pointer under a finger"); mouse(420); }
        else if (l.stage == 10) cursors = 0;
        else if (l.stage == 12) { l.expect(cursors, "the mouse did not bring its pointer back"); quit(); }
    });
}

// Before the game's files are known there is nothing to draw the buttons from.
void withoutArt() {
    Loop loop; loop.screen = MainScreen::None; loop.queueable = false;
    loop.dialog = dialogOf({'a', K::Escape}, {{100, 100, 120, 120, 'a'}});
    loop.run("without-art", [](Loop &l) {
        if (l.stage == 0) {
            l.expect(SdlTouch::instance().view().layout.buttons.empty(), "buttons that nobody sees");
            finger(SDL_FINGERDOWN, 1, {kWidth - 20, 120}); finger(SDL_FINGERUP, 1, {kWidth - 20, 120}); tapPicture(2, 110, 110);
        } else if (l.stage == 4) { l.expect(l.delivered == Names{"key:97"}, "touches of the picture alone"); quit(); }
    });
}
}

int main() {
    const auto file = std::filesystem::temp_directory_path() / ("mmodern-touch-" + std::to_string(SDL_GetPerformanceCounter()) + ".ini");
    int result = 0;
    try {
        setting(file, false);
        optionOff();
        setting(file, true);
        withoutArt();
        IndexedFrame art; art.width = 320; art.height = 200; art.pixels.resize(64000);
        SdlWindow::useTouchArt(std::make_shared<const TouchArt>(TouchArt{art, art, XeenFontFormat(std::vector<std::uint8_t>(XeenFontFormat::kMinimumSize, 0x11))}));
        heldButton();
        twoFingers();
        sharedWithController();
        pictureTaps();
        cancellation();
        cancellationOwner();
        changedContext();
        combatButtons();
        combatSameKey();
        combatUnderFinger();
        hiddenButtons();
        focusLoss();
        focusReturns();
        focusReturnsWithController();
        nestedWindow();
        nestedPicture();
        threads();
        pointerHidden();
        SdlWindow::useTouchArt({});
        setting(file, false);
        optionOff();
        std::cout << "SDL touch tests passed\n";
    } catch (const std::exception &error) { std::cerr << "FAILED: " << error.what() << '\n'; result = 1; }
    std::error_code ignored; std::filesystem::remove(file, ignored);
    return result;
}
