#include "platform/sdl/SdlTouchPanel.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>

namespace mmodern {
namespace {

using Color = std::uint32_t; // ARGB.
constexpr Color solid(Color rgb) { return 0xff000000u | rgb; }
constexpr Color kOutline = solid(0x050405);

// The jewels, plaques and stone of the page the maintainer approved on the phone
// (2026-12-29). Drawn here, in the game's pixels; only the frame, the swords, the
// icons and the letters come from the original art.
class Canvas {
public:
    Canvas(int width, int height) { image.width = width; image.height = height; image.pixels.assign(std::size_t(width) * height, kOutline); }
    void dot(int x, int y, Color color) {
        if (x < 0 || y < 0 || x >= image.width || y >= image.height) return;
        auto &pixel = image.pixels[std::size_t(y) * image.width + x];
        const unsigned alpha = color >> 24;
        if (alpha == 255) { pixel = color; return; }
        Color mixed = 0xff000000u;
        for (int shift = 0; shift <= 16; shift += 8)
            mixed |= ((((color >> shift) & 255) * alpha + ((pixel >> shift) & 255) * (255 - alpha)) / 255) << shift;
        pixel = mixed;
    }
    void fill(int x, int y, int width, int height, Color color) {
        for (int j = y; j < y + height; ++j) for (int i = x; i < x + width; ++i) dot(i, j, color);
    }
    void copy(const IndexedFrame &from, int fromX, int fromY, int width, int height, int x, int y) {
        for (int j = 0; j < height; ++j) for (int i = 0; i < width; ++i) {
            const auto *rgb = &from.palette[std::size_t(from.pixels[std::size_t(fromY + j) * from.width + fromX + i]) * 3];
            dot(x + i, y + j, solid(Color(rgb[0]) << 16 | Color(rgb[1]) << 8 | rgb[2]));
        }
    }
    OverlayImage image;
};

// ---------- letters
using Ink = std::array<Color, 3>; // The font's three tones.
constexpr Ink kCream{solid(0xdccb8c), solid(0xfbf3cf), solid(0xf3e6b4)}, kBrown{solid(0x7a5038), solid(0x33241c), solid(0x5a3a2a)},
    kGreen{solid(0x2c8a24), solid(0x1c6a18), solid(0x2c8a24)}, kFaded{solid(0xa08868), solid(0xdcc8a0), solid(0xb09878)};

int textWidth(const TouchArt &art, const std::string &text) {
    int width = 0;
    for (const unsigned char c : text) width += c == ' ' ? 4 : art.font.advance(c, XeenFontSize::Normal);
    return width;
}
void write(Canvas &canvas, const TouchArt &art, const std::string &text, int left, int y, const Ink &ink, Color shadow = 0) {
    for (const bool under : {true, false}) {
        if (under && !shadow) continue;
        int x = left;
        for (const unsigned char c : text) {
            if (c == ' ') { x += 4; continue; }
            const auto glyph = art.font.glyph(c, XeenFontSize::Normal);
            for (int j = 0; j < 8; ++j) for (int i = 0; i < 8; ++i)
                if (const auto tone = glyph.pixels[std::size_t(j) * 8 + i]; tone && tone <= 3)
                    canvas.dot(x + i + under, y + j + under, under ? shadow : ink[tone - 1]);
            x += glyph.advance;
        }
    }
}

// ---------- icons
struct Mask {
    int width = 0, height = 0;
    std::vector<bool> on;
    bool at(int x, int y) const { return x >= 0 && y >= 0 && x < width && y < height && on[std::size_t(y) * width + x]; }
};
Mask drawn(std::initializer_list<const char *> rows) {
    Mask mask;
    for (const auto *row : rows) mask.width = std::max(mask.width, int(std::char_traits<char>::length(row)));
    mask.height = int(rows.size());
    for (const std::string row : rows) for (int x = 0; x < mask.width; ++x) mask.on.push_back(x < int(row.size()) && row[x] == '#');
    return mask;
}
// The dark lines of an original button, by its column and row.
Mask cut(const IndexedFrame &from, int column, int row) {
    constexpr int columns[]{236, 261, 287}, rows[]{76, 97, 118};
    constexpr int width = 21, height = 16;
    const auto ink = [&](int x, int y) {
        return from.palette[std::size_t(from.pixels[std::size_t(rows[row] + y) * from.width + columns[column] + x]) * 3] < 0x24;
    };
    int left = width, top = height, right = -1, bottom = -1;
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) if (ink(x, y)) {
        left = std::min(left, x); right = std::max(right, x); top = std::min(top, y); bottom = std::max(bottom, y);
    }
    Mask mask;
    if (right < 0) return mask;
    mask.width = right - left + 1; mask.height = bottom - top + 1;
    for (int y = top; y <= bottom; ++y) for (int x = left; x <= right; ++x) mask.on.push_back(ink(x, y));
    return mask;
}
// EPX: doubles pixel art without fat square steps.
Mask twice(const Mask &m) {
    Mask out;
    out.width = m.width * 2; out.height = m.height * 2;
    out.on.resize(std::size_t(out.width) * out.height);
    for (int y = 0; y < m.height; ++y) for (int x = 0; x < m.width; ++x) {
        const bool p = m.at(x, y), a = m.at(x, y - 1), b = m.at(x + 1, y), c = m.at(x - 1, y), d = m.at(x, y + 1);
        const auto q = std::size_t(y * 2) * out.width + x * 2;
        out.on[q] = c == a && c != d && a != b ? a : p;
        out.on[q + 1] = a == b && a != c && b != d ? b : p;
        out.on[q + out.width] = d == c && d != b && c != a ? c : p;
        out.on[q + out.width + 1] = b == d && b != a && d != c ? d : p;
    }
    return out;
}
struct Corner { double x, y; };
Mask arrow(TouchIcon icon, int width, int height) {
    constexpr Corner straight[]{{.5, 0}, {1, .52}, {.7, .52}, {.7, 1}, {.3, 1}, {.3, .52}, {0, .52}};
    constexpr Corner turn[]{{0, .34}, {.44, 0}, {.44, .19}, {.62, .19}, {.8, .24}, {.94, .36}, {1, .54}, {1, 1}, {.69, 1},
        {.69, .62}, {.66, .53}, {.58, .49}, {.44, .49}, {.44, .68}};
    std::vector<Corner> shape;
    if (icon == TouchIcon::TurnLeft || icon == TouchIcon::TurnRight)
        for (const auto &p : turn) shape.push_back({icon == TouchIcon::TurnLeft ? p.x : 1 - p.x, p.y});
    else for (const auto &p : straight)
        shape.push_back(icon == TouchIcon::Forward ? p : icon == TouchIcon::Back ? Corner{p.x, 1 - p.y} :
            icon == TouchIcon::StrafeLeft ? Corner{p.y, p.x} : Corner{1 - p.y, p.x});
    Mask mask;
    mask.width = width; mask.height = height;
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        const double px = (x + .5) / width, py = (y + .5) / height;
        bool inside = false;
        for (std::size_t i = 0, j = shape.size() - 1; i < shape.size(); j = i++) {
            const auto &a = shape[i], &b = shape[j];
            if ((a.y > py) != (b.y > py) && px < (b.x - a.x) * (py - a.y) / (b.y - a.y) + a.x) inside = !inside;
        }
        mask.on.push_back(inside);
    }
    return mask;
}
bool isArrow(TouchIcon icon) { return icon >= TouchIcon::Forward && icon <= TouchIcon::StrafeRight; }
Mask iconMask(const TouchArt &art, TouchIcon icon) {
    switch (icon) {
    case TouchIcon::Shoot: return cut(art.main, 0, 0);
    case TouchIcon::Cast: return cut(art.main, 1, 0);
    case TouchIcon::Rest: return cut(art.main, 2, 0);
    case TouchIcon::Quests: return cut(art.main, 2, 1);
    case TouchIcon::Map: return cut(art.main, 0, 2);
    case TouchIcon::Quick: return cut(art.combat, 0, 0);
    case TouchIcon::Attack: return cut(art.combat, 2, 0);
    case TouchIcon::Use: return cut(art.combat, 0, 1);
    case TouchIcon::Run: return cut(art.combat, 1, 1);
    case TouchIcon::Block: return cut(art.combat, 2, 1);
    // The original has no button for these.
    case TouchIcon::Act: return drawn({".....##......", "....####....", "....####....", "....####....", "....#######...", "....#########.",
        ".##.##########", "#############.", "##############", ".#############", "..############", "..############", "...##########.",
        "....########..", "....########.."});
    case TouchIcon::Panel: return drawn({"..#.......#....", ".###......#....", ".###.....###...", "..#......###...", "..#.......#....",
        "..#..#....#....", "..#.###...#..#.", "..#.###...#.###", "..#..#....#.###", "..#..#....#..#.", "..#..#....#..#."});
    case TouchIcon::Exit: return drawn({"##.......##", "###.....###", ".###...###.", "..###.###..", "...#####...", "....###....",
        "...#####...", "..###.###..", ".###...###.", "###.....###", "##.......##"});
    default: return {};
    }
}
void drawIcon(Canvas &canvas, const Mask &icon, int x, int y) {
    for (int j = 0; j < icon.height; ++j) for (int i = 0; i < icon.width; ++i)
        if (icon.at(i, j)) canvas.fill(x + i - 1, y + j - 1, 3, 3, 0x88000000u);
    for (int j = 0; j < icon.height; ++j) for (int i = 0; i < icon.width; ++i) if (icon.at(i, j)) {
        const bool lit = !icon.at(i, j - 1) || !icon.at(i - 1, j), dark = !icon.at(i, j + 1) || !icon.at(i + 1, j);
        canvas.dot(x + i, y + j, solid(lit ? 0xfffbdc : dark ? 0xa87818 : j * 2 < icon.height ? 0xf6e07c : 0xe2b83c));
    }
}

// ---------- buttons
constexpr Color kHues[][6]{
    {0x08191d, 0x103036, 0x1a4a50, 0x28686c, 0x4c9ca0, 0xa4e4e4}, {0x300000, 0x580000, 0x800000, 0xa40404, 0xd03434, 0xf49484},
    {0x1c0030, 0x360054, 0x54007c, 0x7414a8, 0xa24cdc, 0xdcaafc}, {0x001a06, 0x04340e, 0x0a5018, 0x187028, 0x3ca046, 0x9ce894},
    {0x000626, 0x040e50, 0x0c207c, 0x1c3ca8, 0x4874dc, 0xa4c4fc}, {0x2a1400, 0x4c2a00, 0x744600, 0xa06a08, 0xd29c28, 0xfae48c}};

void drawJewel(Canvas &canvas, const TouchArt &art, const TouchButton &b, bool down) {
    constexpr int bayer[]{0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    const int x = b.x, y = b.y, w = b.width, h = b.height;
    const auto &hue = kHues[unsigned(b.hue)];
    const auto r = [&](int left, int top, int width, int height, Color color) { canvas.fill(left, top, width, height, solid(color)); };
    r(x - 1, y - 1, w + 2, h + 3, kOutline);
    r(x, y, w, h, 0x9c9400); r(x, y, w, 1, 0xf8fcc0); r(x, y, 1, h, 0xe8e070); r(x + w - 1, y, 1, h, 0x706800); r(x, y + h - 1, w, 1, 0x4c4000);
    r(x + 1, y + 1, w - 2, 1, 0xd8d020); r(x + 1, y + h - 2, w - 2, 1, 0x706800);
    r(x + 2, y + 2, w - 4, h - 4, 0x582c00); r(x + 3, y + 3, w - 6, h - 6, 0x8c5830); r(x + 3, y + 3, w - 6, 1, 0x4c3018);
    for (const auto [dx, dy] : {std::pair{2, 2}, {w - 4, 2}, {2, h - 4}, {w - 4, h - 4}}) {
        r(x + dx, y + dy, 2, 2, 0xf8fcc0); r(x + dx + 1, y + dy + 1, 1, 1, 0x706800);
    }
    const int left = x + 4, top = y + 4, width = w - 8, height = h - 8, bevel = std::min(5, height >> 2);
    for (int j = 0; j < height; ++j) for (int i = 0; i < width; ++i) {
        const int right = width - 1 - i, bottom = height - 1 - j, edge = std::min({i, j, right, bottom});
        if (i + j < 2 || right + j < 2 || i + bottom < 2 || right + bottom < 2) { r(left + i, top + j, 1, 1, 0x1c0c04); continue; }
        double v;
        if (edge < bevel) {
            const bool lit = edge == j || edge == i;
            v = edge == j ? 3.6 : edge == i ? 3.0 : edge == bottom ? .7 : 1.1;
            if (edge == bevel - 1) v = lit ? 4.1 : .4;
            if (!edge) v -= .5;
        } else {
            v = 2.55 - 1.5 * j / height - .35 * i / width;
            const double shine = i + j * 1.5 - width * .22;
            if (shine > 4 && shine < 9) v += .8;
            if (shine > 11 && shine < 13) v += .45;
        }
        v += (bayer[(j & 3) * 4 + (i & 3)] / 16.0 - .5) * .55 + down * .9;
        r(left + i, top + j, 1, 1, hue[std::clamp(int(std::floor(v + .5)), 0, 5)]);
    }
    r(left + 3, top + 1, std::min(7, width >> 3), 1, 0xffffff); r(left + 2, top + 2, 2, 1, 0xffffff);
    const bool named = !b.label.empty();
    if (!named) r(left + width - 5, top + height - 3, 2, 1, hue[5]);
    const int letters = named ? 9 : 0;
    Mask icon;
    if (isArrow(b.icon)) {
        const int size = std::max(3, std::min({width - 3, int((height - letters - 10) * 1.2), 40})) | 1;
        icon = arrow(b.icon, size, int(std::lround(size * .84)));
    } else {
        icon = iconMask(art, b.icon);
        if (icon.width && width >= 50 && icon.width * 2 <= width - 8 && icon.height * 2 + letters <= height - 3) icon = twice(icon);
    }
    const int content = icon.height + (named ? (icon.height ? letters + 2 : 7) : 0), at = top + ((height - content) >> 1) + down;
    if (icon.height) drawIcon(canvas, icon, left + ((width - icon.width) >> 1) + down, at);
    if (named) write(canvas, art, b.label, left + ((width - textWidth(art, b.label) + 1) >> 1) + down,
        at + (icon.height ? icon.height + 3 : 0), kCream, solid(0x0c0408));
    if (down) canvas.fill(x, y, w, h, 0x33ffffffu);
}

// A name goes beside its number, in one or two lines. On a narrow plaque the number
// gets slim, then goes on top; then a long word is broken, and at last the number
// stands alone.
enum class Fit { Beside, Slim, Under, Broken, Alone };
std::vector<std::string> split(const TouchArt &art, const std::string &name, int room, bool breaks) {
    if (textWidth(art, name) <= room) return {name};
    std::vector<std::string> best;
    int least = room + 1;
    for (std::size_t i = 1; i < name.size(); ++i) {
        const bool space = name[i] == ' ';
        if (!space && name[i - 1] != '-') continue;
        const std::vector<std::string> lines{name.substr(0, i), name.substr(space ? i + 1 : i)};
        const int width = std::max(textWidth(art, lines[0]), textWidth(art, lines[1]));
        if (width < least) { least = width; best = lines; }
    }
    // Before a consonant that begins a syllable: Enchan-tress.
    if (best.empty() && breaks) for (std::size_t i = 3; i + 3 <= name.size(); ++i) {
        if (std::string_view("aeiouy ").find(name[i]) != std::string_view::npos ||
            std::string_view("aeiouyhlr").find(name[i + 1]) == std::string_view::npos) continue;
        const std::vector<std::string> lines{name.substr(0, i) + "-", name.substr(i)};
        const int width = std::max(textWidth(art, lines[0]), textWidth(art, lines[1]));
        if (width < least) { least = width; best = lines; }
    }
    return best;
}
std::vector<std::string> fitted(const TouchArt &art, const std::string &name, int width, Fit fit) {
    if (fit == Fit::Under) return textWidth(art, name) <= width - 4 ? std::vector<std::string>{name} : std::vector<std::string>{};
    return split(art, name, width - (fit == Fit::Beside ? 20 : 12), fit == Fit::Broken);
}
Fit fitFor(const TouchArt &art, const std::string &name, int width) {
    for (const auto fit : {Fit::Beside, Fit::Slim, Fit::Under, Fit::Broken}) if (!fitted(art, name, width, fit).empty()) return fit;
    return Fit::Alone;
}

void drawPlaque(Canvas &canvas, const TouchArt &art, const TouchButton &b, Fit fit, bool down) {
    const int x = b.x, y = b.y, w = b.width, h = b.height;
    const auto r = [&](int left, int top, int width, int height, Color color) { canvas.fill(left, top, width, height, solid(color)); };
    r(x - 1, y - 1, w + 2, h + 3, kOutline); r(x, y, w, h, b.on ? 0xd8d020 : 0x5c3a1c);
    r(x, y, w, 1, b.on ? 0xf8fcc0 : 0x8c5830); r(x, y + h - 1, w, 1, b.on ? 0x706800 : 0x2c1808);
    r(x + 2, y + 2, w - 4, h - 4, 0x6c4424);
    const int left = x + 3, top = y + 3, width = w - 6, height = h - 6;
    for (int j = 0; j < height; ++j) for (int i = 0; i < width; ++i) {
        const double n = ((((unsigned(i) * 73856093u) ^ (unsigned(j) * 19349663u)) * 83492791u) >> 24) / 255.0;
        const int edge = std::min({i, j, width - 1 - i, height - 1 - j});
        r(left + i, top + j, 1, 1, edge < 1 && n < .6 ? 0x8c5830 : edge < 2 && n < .4 ? 0xb07c5c :
            b.on ? (n < .12 ? 0xe0ac88 : 0xeabc98) : (n < .15 ? 0xbc866a : 0xc48e70));
    }
    const std::string number(1, char(b.key));
    const auto badge = [&](int bx, int by, int bw, int bh) {
        r(bx, by, bw, bh, kOutline); r(bx + 1, by + 1, bw - 2, bh - 2, b.on ? 0xa40404 : 0x582c00);
        write(canvas, art, number, bx + ((bw - textWidth(art, number) + 1) >> 1), by + ((bh - 7) >> 1), kCream);
    };
    const auto lines = fit == Fit::Alone ? std::vector<std::string>{} : fitted(art, b.label, width, fit);
    const auto names = [&](int from, int room, int at) {
        for (std::size_t i = 0; i < lines.size(); ++i)
            write(canvas, art, lines[i], from + std::max(0, (room - textWidth(art, lines[i]) + 1) >> 1) + down, at + int(i) * 9, b.on ? kGreen : kBrown);
    };
    const int middle = top + ((height - (lines.size() > 1 ? 17 : 7)) >> 1) + down;
    if (fit == Fit::Beside) { badge(left + 3, top + ((height - 13) >> 1), 13, 13); names(left + 18, width - 20, middle); }
    else if (fit == Fit::Slim || fit == Fit::Broken) { badge(left, top, 10, height); names(left + 11, width - 12, middle); }
    else if (fit == Fit::Under) { badge(left + ((width - 13) >> 1), top, 13, 11); names(left + 2, width - 4, top + 12 + down); }
    else badge(left + ((width - 15) >> 1), top + ((height - 15) >> 1), 15, 15);
    if (down) canvas.fill(x, y, w, h, 0x44ffffffu);
}

void drawTag(Canvas &canvas, const TouchArt &art, const TouchButton &b, bool down) {
    canvas.fill(b.x - 1, b.y - 1, b.width + 2, b.height + 2, kOutline);
    canvas.fill(b.x, b.y, b.width, b.height, solid(down ? 0x8a6a50 : 0x4a3428));
    canvas.fill(b.x, b.y, b.width, 1, solid(0x7a5a44)); canvas.fill(b.x, b.y + b.height - 1, b.width, 1, solid(0x241610));
    write(canvas, art, b.label, b.x + ((b.width - textWidth(art, b.label) + 1) >> 1), b.y + ((b.height - 7) >> 1), kFaded, 0x88000000u);
}

// ---------- the stone behind them
void drawWall(Canvas &canvas, const TouchArt &art, bool right) {
    const int w = canvas.image.width, h = canvas.image.height;
    std::uint32_t seed = 7; // Its own sequence: the game's random numbers are never touched.
    const auto random = [&] { seed = (seed ^ (seed >> 15)) * 0x2c1b3c6du + 0x9e3779b9u; return seed / 4294967296.0; };
    int row = 0;
    for (int y = 9; y < h - 8; y += 17, ++row) for (int x = -(row & 1) * 13 - 4; x < w;) {
        const int width = 21 + int(random() * 12);
        const double base = 26 + random() * 13;
        for (int j = 0; j < 16; ++j) for (int i = 0; i < width - 1; ++i) {
            if (x + i < 0 || x + i >= w) continue;
            double v = base + random() * 9 - 4;
            if (!j || !i) v += 15;
            if (j == 15 || i == width - 2) v -= 13;
            if ((j < 2 && i < 2) || (j > 14 && i > width - 4)) v = 9;
            const auto tone = [&](double scale) { return Color(std::clamp(int(v * scale), 0, 255)); };
            canvas.dot(x + i, y + j, solid(tone(.95) << 16 | tone(.95) << 8 | tone(1.13)));
        }
        x += width;
    }
    for (int x = 0; x < w; x += 74) {
        const int width = std::min(74, w - x);
        canvas.copy(art.main, 236, 0, width, 9, x, 0); canvas.copy(art.main, 236, 190, width, 10, x, h - 10);
    }
    for (int j = 0; j < 15; ++j) canvas.fill(0, 9 + j, w, 1, Color(0xaa * (15 - j) / 15) << 24);
    const int corner = right ? w - 9 : 0;
    canvas.copy(art.main, 311, 1, 9, 9, corner, 0); canvas.copy(art.main, 311, 1, 9, 9, corner, h - 9);
}
// The original divider: two swords and the jewel of the control panel.
void drawSwords(Canvas &canvas, const TouchArt &art, int y) {
    constexpr int hilt = 32;
    const int w = canvas.image.width, middle = w >> 1, half = std::min(middle - 8, 82), blade = std::max(0, half - hilt);
    canvas.fill(0, y - 1, w, 11, kOutline);
    for (int x = 0; x < w; x += 74) canvas.copy(art.main, 236, 139, std::min(74, w - x), 9, x, y);
    const int left = middle - 8 - blade - hilt;
    canvas.copy(art.main, 25, 139, blade, 9, left, y); canvas.copy(art.main, 75, 139, hilt, 9, left + blade, y);
    canvas.copy(art.main, 123, 139, hilt, 9, middle + 8, y); canvas.copy(art.main, 205 - blade, 139, blade, 9, middle + 8 + hilt, y);
    canvas.copy(art.main, 107, 135, 16, 14, middle - 8, y - 2);
}
} // namespace

bool xeenTouchNameFits(const TouchArt &art, const std::string &name, int width) { return fitFor(art, name, width - 6) != Fit::Alone; }

OverlayImage xeenTouchPanel(const TouchArt &art, const SdlTouch::View &view, bool right) {
    const auto &layout = view.layout;
    Canvas canvas(layout.panelWidth, layout.panelHeight);
    drawWall(canvas, art, right);
    drawSwords(canvas, art, 88 * layout.panelHeight / TouchLayout::kHeight);
    // The names of one combat share a place for the number, when they can.
    std::optional<Fit> shared;
    for (const auto fit : {Fit::Beside, Fit::Slim, Fit::Under, Fit::Broken})
        if (!shared && std::all_of(layout.buttons.begin(), layout.buttons.end(), [&](const TouchButton &button) {
            return button.kind != TouchButton::Kind::Plaque || !fitted(art, button.label, button.width - 6, fit).empty();
        })) shared = fit;
    for (std::size_t i = 0; i < layout.buttons.size(); ++i) {
        const auto &button = layout.buttons[i];
        if (button.right != right) continue;
        const bool down = view.down[i];
        if (button.kind == TouchButton::Kind::Tag) drawTag(canvas, art, button, down);
        else if (button.kind == TouchButton::Kind::Plaque)
            drawPlaque(canvas, art, button, shared ? *shared : fitFor(art, button.label, button.width - 6), down);
        else drawJewel(canvas, art, button, down);
    }
    return std::move(canvas.image);
}

void SdlTouchPanel::release() {
    for (auto &side : sides_) {
        if (side.texture) SDL_DestroyTexture(side.texture);
        side = {};
    }
}

void SdlTouchPanel::draw(SDL_Renderer *renderer, const TouchArt &art, const SdlTouch::View &view) {
    const auto &layout = view.layout;
    for (const bool right : {false, true}) {
        const auto &rect = right ? layout.right : layout.left;
        if (rect.width <= 0 || rect.height <= 0) continue;
        auto &side = sides_[right];
        // Whole multiples first, then smoothed to the screen's size, as the picture.
        const int scale = std::clamp((rect.height + layout.panelHeight - 1) / layout.panelHeight, 1, 8);
        std::vector<TouchButton> buttons;
        std::vector<bool> down;
        for (std::size_t i = 0; i < layout.buttons.size(); ++i) if (layout.buttons[i].right == right) {
            buttons.push_back(layout.buttons[i]); down.push_back(view.down[i]);
        }
        if (!side.texture || side.width != layout.panelWidth || side.height != layout.panelHeight || side.scale != scale ||
            !(side.buttons == buttons) || side.down != down) {
            const auto image = xeenTouchPanel(art, view, right);
            const int width = image.width * scale, height = image.height * scale;
            if (side.texture && (side.width != image.width || side.height != image.height || side.scale != scale)) {
                SDL_DestroyTexture(side.texture);
                side.texture = nullptr;
            }
            if (!side.texture) {
                side.texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, width, height);
                if (!side.texture) throw std::runtime_error(std::string("Cannot create touch panel: ") + SDL_GetError());
                SDL_SetTextureScaleMode(side.texture, SDL_ScaleModeLinear);
                SDL_SetTextureBlendMode(side.texture, SDL_BLENDMODE_NONE);
            }
            std::vector<std::uint32_t> pixels(std::size_t(width) * height);
            for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x)
                pixels[std::size_t(y) * width + x] = image.pixels[std::size_t(y / scale) * image.width + x / scale];
            if (SDL_UpdateTexture(side.texture, nullptr, pixels.data(), width * 4) != 0)
                throw std::runtime_error(std::string("Cannot draw touch panel: ") + SDL_GetError());
            side.width = image.width; side.height = image.height; side.scale = scale;
            side.buttons = std::move(buttons); side.down = std::move(down);
        }
        const SDL_Rect dest{rect.x, rect.y, rect.width, rect.height};
        if (SDL_RenderCopy(renderer, side.texture, nullptr, &dest) != 0) throw std::runtime_error("Cannot draw touch panel");
    }
}

} // namespace mmodern
