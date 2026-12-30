#ifndef MMODERN_PLATFORM_XEEN_TOUCH_LAYOUT_H
#define MMODERN_PLATFORM_XEEN_TOUCH_LAYOUT_H

#include "core/EnhancedControls.h"
#include "platform/sdl/SdlWindowPlacement.h"
#include "platform/sdl/XeenControllerInput.h"
#include "platform/sdl/XeenMainScreenInput.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace mmodern {

// M129 (approved deviation dev-touch): the original has no touch input, so every
// touch button is a key the original accepts. This header is the layout only: the
// place of the picture, the buttons of each context and what a point touches. It
// reads no device and no SDL state.

// What the panels need of the context of the frame on screen, published with it.
struct TouchContext {
    ControllerContext input; // Turns keys into key events, as for a controller.
    std::shared_ptr<const DialogInput> dialog;
    std::shared_ptr<const EnhancedControls> controls; // The Enhanced buttons in the picture.
    std::array<std::string, 3> foes; // The combat rows on screen, empty where there is none.
    std::optional<unsigned> target;
    bool buttons = true; // Off in a scene, which a touch of the picture answers.
    bool accepts(unsigned key) const {
        return dialog && std::find(dialog->keys.begin(), dialog->keys.end(), key) != dialog->keys.end();
    }
};

inline TouchContext xeenTouchContext(const InputContext &context, std::shared_ptr<const XeenKeyboard> keyboard) {
    TouchContext result;
    result.input = xeenControllerContext(context, std::move(keyboard));
    result.dialog = context.dialog;
    result.foes = context.foes;
    result.target = context.target;
    result.buttons = !context.hideCursor;
    return result;
}

// Where a touch of the picture clicks: there, when something there takes the click,
// or at the nearest place that does within the margin, in rows of the picture.
inline bool xeenTouchable(int x, int y, const TouchContext &context) {
    if (context.controls && context.controls->at(x, y)) return true;
    if (!context.dialog) return bool(xeenMainScreenClick(x, y, context.input.screen, context.input.keyboard.get()));
    if (x < 0 || y < 0 || x >= 320 || y >= 200) return false;
    if (context.dialog->anyClick || context.dialog->itemAt(x, y)) return true;
    const auto &hits = context.dialog->hits;
    return std::any_of(hits.begin(), hits.end(), [&](const DialogHit &hit) {
        return x >= hit.left && x < hit.right && y >= hit.top && y < hit.bottom;
    });
}
inline std::pair<int, int> xeenTouchPoint(std::pair<int, int> point, const TouchContext &context, double margin) {
    if (xeenTouchable(point.first, point.second, context)) return point;
    auto nearest = point;
    double best = margin;
    const int reach = int(std::ceil(margin * 1.2));
    for (int dy = -reach; dy <= reach; ++dy) for (int dx = -reach; dx <= reach; ++dx) {
        const double distance = std::hypot(dx / 1.2, dy); // A picture pixel is 1.2 times as high as wide.
        if (distance > best || (distance == best && nearest != point)) continue;
        if (!xeenTouchable(point.first + dx, point.second + dy, context)) continue;
        best = distance; nearest = {point.first + dx, point.second + dy};
    }
    return nearest;
}

enum class TouchIcon { None, Forward, Back, TurnLeft, TurnRight, StrafeLeft, StrafeRight,
    Panel, Rest, Quests, Map, Act, Cast, Shoot, Run, Use, Block, Attack, Quick, Exit };
enum class TouchHue { Teal, Ruby, Violet, Green, Blue, Amber };

struct TouchButton {
    enum class Kind { Jewel, Plaque, Tag } kind = Kind::Jewel;
    unsigned key = 0; // Internal key; 0 turns to the other page of commands.
    TouchIcon icon = TouchIcon::None;
    TouchHue hue = TouchHue::Teal;
    std::string label;
    bool on = false; // The selected target.
    // In the panel's own pixels, which are the picture's.
    bool right = false;
    int x = 0, y = 0, width = 0, height = 0;
    bool operator==(const TouchButton &o) const {
        return kind == o.kind && key == o.key && icon == o.icon && hue == o.hue && label == o.label && on == o.on &&
            right == o.right && x == o.x && y == o.y && width == o.width && height == o.height;
    }
};

// The screen in pixels, what the camera and rounded corners take of it, and how
// many pixels make a millimeter (0 when unknown).
struct TouchScreen {
    int width = 0, height = 0;
    int left = 0, top = 0, right = 0, bottom = 0;
    double millimeter = 0;
    bool operator==(const TouchScreen &o) const {
        return width == o.width && height == o.height && left == o.left && top == o.top && right == o.right &&
            bottom == o.bottom && millimeter == o.millimeter;
    }
};

struct TouchLayout {
    static constexpr int kHeight = 200, kMinimumWidth = 60, kGap = 3;
    static constexpr double kFinger = 7; // Millimeters, the least side of a button.
    PictureRect picture{};
    PictureRect left{}, right{}; // The panels, as high as the free screen.
    int panelWidth = 0, panelHeight = kHeight; // Of each, in the picture's pixels.
    std::vector<TouchButton> buttons;
    PictureRect rect(const TouchButton &button) const {
        const auto &panel = button.right ? right : left;
        const auto across = [&](int x) { return panel.x + x * panel.width / panelWidth; };
        const auto down = [&](int y) { return panel.y + y * panel.height / panelHeight; };
        return {across(button.x), down(button.y), across(button.x + button.width) - across(button.x),
            down(button.y + button.height) - down(button.y)};
    }
    // The button at a point of the screen, or the nearest within a small margin:
    // nothing else is there to be touched. Never one across the picture.
    const TouchButton *at(int x, int y) const {
        const TouchButton *nearest = nullptr;
        double best = 9.0 * picture.height / kHeight;
        for (const auto &button : buttons) {
            const auto &panel = button.right ? right : left;
            if (button.right ? x < panel.x : x >= panel.x + panel.width) continue;
            const auto place = rect(button);
            const double distance = std::hypot(std::max({place.x - x, 0, x - (place.x + place.width - 1)}),
                std::max({place.y - y, 0, y - (place.y + place.height - 1)}));
            if (distance < best) { best = distance; nearest = &button; }
        }
        return nearest;
    }
};

namespace xeen_touch_layout {
struct Cell { TouchButton button; double span = 1; };
struct Row { std::vector<Cell> cells; double height = 1; };

inline Cell key(unsigned code, TouchHue hue, TouchIcon icon, std::string label = {}, double span = 1) {
    TouchButton button;
    button.key = code; button.hue = hue; button.icon = icon; button.label = std::move(label);
    return {std::move(button), span};
}
// Rows of buttons that fill a box, leaving a gap between them.
inline void grid(std::vector<TouchButton> &out, bool right, const std::vector<Row> &rows, int x, int y, int width, int height) {
    const int gap = TouchLayout::kGap;
    double total = 0; for (const auto &row : rows) total += row.height;
    for (std::size_t r = 0; r < rows.size(); ++r) {
        const auto &cells = rows[r].cells;
        const int rowHeight = r + 1 == rows.size() ? height :
            int(std::lround((height - gap * double(rows.size() - 1 - r)) * rows[r].height / total));
        double span = 0; for (const auto &cell : cells) span += cell.span;
        int cellX = x, rest = width;
        for (std::size_t c = 0; c < cells.size(); ++c) {
            const int cellWidth = c + 1 == cells.size() ? rest :
                int(std::lround((rest - gap * double(cells.size() - 1 - c)) * cells[c].span / span));
            auto button = cells[c].button;
            button.right = right; button.x = cellX; button.y = y; button.width = cellWidth; button.height = rowHeight;
            out.push_back(std::move(button));
            cellX += cellWidth + gap; rest -= cellWidth + gap; span -= cells[c].span;
        }
        y += rowHeight + gap; height -= rowHeight + gap; total -= rows[r].height;
    }
}

struct Panels { std::vector<Row> leftTop, leftBottom, rightTop, rightBottom; bool more = false; };

inline Panels exploration(bool more) {
    using H = TouchHue; using I = TouchIcon;
    Panels panels; panels.more = true;
    panels.leftTop = {{{key(ControllerKey::Tab, H::Teal, I::Panel, "Panel"), key('r', H::Blue, I::Rest, "Rest")}}};
    panels.leftBottom = {
        {{key(InputKey::Left, H::Teal, I::TurnLeft), key(InputKey::Up, H::Teal, I::Forward), key(InputKey::Right, H::Teal, I::TurnRight)}},
        {{key(ControllerKey::StrafeLeft, H::Teal, I::StrafeLeft), key(InputKey::Down, H::Teal, I::Back), key(ControllerKey::StrafeRight, H::Teal, I::StrafeRight)}}};
    if (more) panels.rightTop = {{{key('w', H::Blue, I::Rest, "Wait"), key('=', H::Green, I::Map, "Auto")}}};
    else panels.rightTop = {{{key('v', H::Green, I::Quests, "Quest"), key('m', H::Green, I::Map, "Map")}}};
    panels.rightBottom = {{{key(InputKey::Space, H::Amber, I::Act, "Act")}, 1.5},
        {{key('c', H::Violet, I::Cast, "Cast"), key('s', H::Ruby, I::Shoot, "Shoot")}}};
    return panels;
}

inline Panels combat(const TouchContext &context, bool more) {
    using H = TouchHue; using I = TouchIcon;
    Panels panels; panels.more = true;
    if (more) panels.leftTop = {{{key(InputKey::Left, H::Teal, I::TurnLeft), key(InputKey::Right, H::Teal, I::TurnRight)}}};
    else panels.leftTop = {{{key('r', H::Green, I::Run, "Run"), key('u', H::Amber, I::Use, "Use")}}};
    for (unsigned i = 0; i < 3; ++i) {
        if (context.foes[i].empty()) continue;
        auto foe = key('1' + i, H::Teal, I::None, context.foes[i]);
        foe.button.kind = TouchButton::Kind::Plaque;
        foe.button.on = context.target == i;
        panels.leftBottom.push_back({{std::move(foe)}});
    }
    if (more) panels.rightTop = {{{key('m', H::Green, I::Map, "Map"), key('=', H::Green, I::Map, "Auto")}}};
    else panels.rightTop = {{{key('b', H::Blue, I::Block, "Block")}}};
    panels.rightBottom = {{{key('a', H::Ruby, I::Attack, "Attack")}, 1.5},
        {{key('f', H::Teal, I::Quick, "Quick"), key('c', H::Violet, I::Cast, "Cast")}}};
    return panels;
}

// Only the keys the dialog takes. Its other commands are on the picture.
inline Panels dialog(const TouchContext &context) {
    using H = TouchHue; using I = TouchIcon;
    Panels panels;
    const auto add = [&](std::vector<Row> &rows, std::vector<Cell> cells) {
        cells.erase(std::remove_if(cells.begin(), cells.end(), [&](const Cell &cell) { return !context.accepts(cell.button.key); }), cells.end());
        if (!cells.empty()) rows.push_back({std::move(cells)});
    };
    add(panels.leftTop, {key(InputKey::PageUp, H::Teal, I::Forward, "Page"), key(InputKey::PageDown, H::Teal, I::Back, "Page")});
    add(panels.leftBottom, {key(InputKey::Up, H::Teal, I::Forward)});
    add(panels.leftBottom, {key(InputKey::Left, H::Teal, I::StrafeLeft), key(InputKey::Right, H::Teal, I::StrafeRight)});
    add(panels.leftBottom, {key(InputKey::Down, H::Teal, I::Back)});
    if (context.input.acceptsEscape) panels.rightTop = {{{key(InputKey::Escape, H::Ruby, I::Exit, "Exit")}}};
    if (context.input.yesNo) {
        panels.rightTop.clear();
        panels.rightBottom = {{{key('y', H::Green, I::None, "Yes")}}, {{key('n', H::Ruby, I::None, "No")}}};
    } else if (context.input.acceptsEnter) panels.rightBottom = {{{key(InputKey::Enter, H::Amber, I::Act, "OK")}}};
    return panels;
}
} // namespace xeen_touch_layout

// The picture at 4:3 in the middle of what the camera leaves free, as high as the
// screen unless the bars would be too narrow for three fingers side by side.
inline TouchLayout xeenTouchPlace(const TouchScreen &screen) {
    TouchLayout layout;
    const int width = std::max(1, screen.width - screen.left - screen.right);
    const int height = std::max(1, screen.height - screen.top - screen.bottom);
    double picture = std::min(double(width), height * 4.0 / 3);
    // Each bar holds three fingers, the four gaps around them and a pixel for each
    // button to be rounded to, or the least width.
    const double side = width - 3 * TouchLayout::kFinger * screen.millimeter * 2;
    picture = std::min(picture, side / (1 + 2 * (4.0 * TouchLayout::kGap + 3) / 320));
    picture = std::min(picture, width / (1 + 2.0 * TouchLayout::kMinimumWidth / 320));
    const int pictureWidth = std::max(4, int(picture)), pictureHeight = std::max(3, int(picture * 3 / 4));
    const int bar = (width - pictureWidth) / 2, y = screen.top + (height - pictureHeight) / 2;
    layout.picture = {screen.left + bar, y, pictureWidth, pictureHeight};
    layout.left = {screen.left, screen.top, bar, height};
    layout.right = {layout.picture.x + pictureWidth, screen.top, screen.left + width - layout.picture.x - pictureWidth, height};
    layout.panelHeight = int(std::lround(height * double(TouchLayout::kHeight) / pictureHeight));
    layout.panelWidth = std::max(1, int(std::lround(bar * 320.0 / pictureWidth)));
    return layout;
}

inline TouchLayout xeenTouchLayout(const TouchScreen &screen, const std::optional<TouchContext> &context, bool more = false) {
    using namespace xeen_touch_layout;
    auto layout = xeenTouchPlace(screen);
    if (!context || !context->buttons || (!context->dialog && context->input.screen == MainScreen::None)) return layout;
    const auto &input = context->input;
    const auto panels = input.dialog ? dialog(*context) :
        input.screen == MainScreen::Combat ? combat(*context, more) : exploration(more);
    const int gap = TouchLayout::kGap, width = layout.panelWidth - 2 * gap;
    // The rows of the approved page: the tag, the upper box, the swords, the lower box.
    // A taller panel, beside a picture that had to shrink, spreads them.
    const auto row = [&](int y) { return y * layout.panelHeight / TouchLayout::kHeight; };
    const int tag = row(3), tagEnd = row(27), top = row(30), topEnd = row(84), bottom = row(101), end = row(188);
    if (panels.more) {
        auto turn = key(0, TouchHue::Teal, TouchIcon::None, more ? "Back" : "More");
        turn.button.kind = TouchButton::Kind::Tag;
        grid(layout.buttons, true, {{{std::move(turn)}}}, gap, tag, width, tagEnd - tag);
    }
    grid(layout.buttons, false, panels.leftTop, gap, top, width, topEnd - top);
    grid(layout.buttons, false, panels.leftBottom, gap, bottom, width, end - bottom);
    grid(layout.buttons, true, panels.rightTop, gap, top, width, topEnd - top);
    grid(layout.buttons, true, panels.rightBottom, gap, bottom, width, end - bottom);
    return layout;
}

} // namespace mmodern

#endif
