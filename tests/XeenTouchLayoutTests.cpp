// M129: the touch panels on every kind of phone screen. Pure: no SDL and no window.
#include "platform/sdl/XeenTouchLayout.h"
#include <iostream>
#include <stdexcept>
using namespace mmodern;
namespace {
void check(bool value, const std::string &message) { if (!value) throw std::runtime_error(message); }
TouchContext exploration() { TouchContext c; c.input.screen = MainScreen::Exploration; return c; }
TouchContext combat(unsigned foes) {
    TouchContext c; c.input.screen = MainScreen::Combat; for (unsigned i = 0; i < foes; ++i) c.foes[i] = "Barbarian"; if (foes) c.target = foes - 1; return c;
}
TouchContext dialog(std::vector<unsigned> keys, bool anyKey = false) {
    InputContext input; auto d = std::make_shared<DialogInput>(); d->keys = std::move(keys); d->anyKey = anyKey; input.dialog = d;
    return xeenTouchContext(input, nullptr);
}
bool overlap(const PictureRect &a, const PictureRect &b) {
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}
std::vector<unsigned> keys(const TouchLayout &layout) {
    std::vector<unsigned> result; for (const auto &button : layout.buttons) result.push_back(button.key);
    std::sort(result.begin(), result.end()); return result;
}
void screens() {
    const std::vector<std::pair<std::string, TouchContext>> contexts{{"exploration", exploration()}, {"combat", combat(3)}, {"one foe", combat(1)},
        {"list", dialog({InputKey::Up, InputKey::Down, InputKey::PageUp, InputKey::PageDown, InputKey::Enter, InputKey::Escape})},
        {"yes or no", dialog({'y', 'n'})}, {"arrows", dialog({InputKey::Up, InputKey::Down, InputKey::Left, InputKey::Right, InputKey::Escape})}};
    for (const auto &[wide, high] : std::vector<std::pair<double, double>>{{16, 9}, {18, 9}, {19.5, 9}, {20, 9}, {21, 9}, {4, 3}})
        for (const int cutout : {0, 1, 2}) {
            TouchScreen screen; screen.height = 1080; screen.width = int(1080 * wide / high);
            screen.millimeter = std::hypot(screen.width, screen.height) / (6.1 * 25.4);
            if (cutout) (cutout == 1 ? screen.left : screen.right) = 90;
            for (const auto &[name, context] : contexts) for (const bool more : {false, true}) {
                const auto where = name + " at " + std::to_string(wide) + ":" + std::to_string(high);
                const auto layout = xeenTouchLayout(screen, context, more);
                const auto &picture = layout.picture;
                check(std::abs(picture.width * 3 - picture.height * 4) <= 4, "picture shape, " + where);
                check(picture.y >= 0 && picture.y + picture.height <= screen.height && layout.panelWidth >= TouchLayout::kMinimumWidth, "picture place, " + where);
                check(!layout.buttons.empty(), "no buttons, " + where);
                for (const auto &button : layout.buttons) {
                    const auto place = layout.rect(button);
                    check(place.x >= screen.left && place.x + place.width <= screen.width - screen.right && place.y >= 0 &&
                        place.y + place.height <= screen.height, "a button off the free screen, " + where);
                    check(!overlap(place, picture), "a button over the picture, " + where);
                    check(std::min(place.width, place.height) >= 6.95 * screen.millimeter, "a button under 7 mm: " + button.label + " " + std::to_string(place.width) + "x" + std::to_string(place.height) + ", " + where);
                    for (const auto &other : layout.buttons) check(&other == &button || !overlap(place, layout.rect(other)), "buttons overlap, " + where);
                    check(layout.at(place.x + place.width / 2, place.y + place.height / 2) == &button, "a touch in the middle, " + where);
                    check(layout.at(place.x, place.y) == &button && layout.at(place.x + place.width - 1, place.y + place.height - 1) == &button, "a touch in a corner, " + where);
                }
                check(!layout.at(picture.x + picture.width / 2, picture.y + picture.height / 2), "a button in the picture, " + where);
            }
        }
    // The phone of the technical proof: the picture keeps the whole height.
    TouchScreen phone; phone.width = 3120; phone.height = 1440; phone.left = 110; phone.millimeter = 500 / 25.4;
    check(xeenTouchPlace(phone).picture.height == 1440, "the picture shrank on a wide phone");
}
void contents() {
    TouchScreen screen; screen.width = 2340; screen.height = 1080;
    const auto sorted = [](std::vector<unsigned> list) { std::sort(list.begin(), list.end()); return list; };
    using K = std::vector<unsigned>;
    check(keys(xeenTouchLayout(screen, exploration())) == sorted(K{0, ControllerKey::Tab, 'r', 'v', 'm', InputKey::Space, 'c', 's', InputKey::Left, InputKey::Right,
        InputKey::Up, InputKey::Down, ControllerKey::StrafeLeft, ControllerKey::StrafeRight}), "exploration commands");
    check(keys(xeenTouchLayout(screen, combat(2))) == sorted(K{0, 'r', 'u', '1', '2', 'b', 'a', 'f', 'c'}), "combat commands");
    for (const unsigned code : {unsigned('m'), unsigned('='), unsigned(InputKey::Left)}) {
        const auto more = keys(xeenTouchLayout(screen, combat(2), true));
        check(std::count(more.begin(), more.end(), code) == 1, "a combat command without a touch route");
    }
    const auto waiting = keys(xeenTouchLayout(screen, exploration(), true));
    check(std::count(waiting.begin(), waiting.end(), unsigned('w')) == 1, "waiting without a touch route");
    // A dialog shows what it takes, and nothing it refuses.
    check(keys(xeenTouchLayout(screen, dialog({'y', 'n'}))) == K{'n', 'y'}, "yes or no");
    check(keys(xeenTouchLayout(screen, dialog({'b', 's', InputKey::Escape}))) == K{InputKey::Escape}, "a shop");
    check(keys(xeenTouchLayout(screen, dialog({}, true))) == sorted(K{InputKey::Enter, InputKey::Escape}), "any key continues");
    check(xeenTouchLayout(screen, std::nullopt).buttons.empty(), "buttons without a context");
    auto entry = dialog({InputKey::Enter}); entry.input.textEntry = true;
    check(keys(xeenTouchLayout(screen, entry)) == K{InputKey::Enter}, "a text entry cannot be confirmed");
    for (const auto &button : xeenTouchLayout(screen, combat(3)).buttons)
        if (button.kind == TouchButton::Kind::Plaque) check(button.on == (button.key == '3') && button.label == "Barbarian", "targets");
}
}
int main() {
    try { screens(); contents(); std::cout << "Touch layout passed\n"; return 0; }
    catch (const std::exception &error) { std::cerr << "FAILED: " << error.what() << '\n'; return 1; }
}
