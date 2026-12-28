#include "platform/sdl/SdlTurn.h"

#define SDL_MAIN_HANDLED
#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <iostream>
#include <utility>

namespace mmodern {
namespace {

using View = SceneView;
constexpr int frameWidth = 320, frameHeight = 200;
// The view's center and half its width, the distance of each side of the room.
constexpr double centerX = View::left + View::width / 2.0, centerY = View::top + View::height / 2.0;
constexpr double distance = View::width / 2.0;
// Halfway through, the picture is a little taller than the view: rows mirrored
// above and below it fill what is missing.
constexpr int mirrored = 24, faceHeight = View::height + 2 * mirrored;
// How early or late a turn can come and still continue the previous one.
constexpr std::uint64_t earliest = 40000000, latest = 30000000;

std::uint32_t color(const IndexedFrame &frame, std::uint8_t index) {
    const auto *rgb = &frame.palette[std::size_t(index) * 3];
    return 0xff000000u | std::uint32_t(rgb[0]) << 16 | std::uint32_t(rgb[1]) << 8 | rgb[2];
}

bool usable(const IndexedFrame &frame) {
    constexpr auto size = std::size_t(View::width) * View::height;
    return frame.isValid() && frame.width == frameWidth && frame.height == frameHeight && frame.scene &&
        frame.scene->pixels.size() == size && frame.scene->covered.size() == size;
}

void destroy(SDL_Texture *&texture) {
    if (texture) SDL_DestroyTexture(texture);
    texture = nullptr;
}

bool update(SDL_Renderer *renderer, SDL_Texture *&texture, const std::vector<std::uint32_t> &pixels, int width, int height,
        SDL_BlendMode blend) {
    if (!texture) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, width, height);
        if (!texture) return false;
        SDL_SetTextureScaleMode(texture, SDL_ScaleModeNearest);
        SDL_SetTextureBlendMode(texture, blend);
    }
    return SDL_UpdateTexture(texture, nullptr, pixels.data(), width * 4) == 0;
}

} // namespace

void SdlTurn::Face::set(const IndexedFrame &frame) {
    scene = frame.scene;
    pixels.resize(std::size_t(View::width) * faceHeight);
    for (int row = 0; row < faceHeight; ++row) {
        int y = row - mirrored;
        // The last row and the last column are often outside the scene, hidden by
        // the border: the mirror starts above the row, the column repeats the one before.
        if (y < 0) y = -1 - y;
        else if (y >= View::height - 1) y = 2 * (View::height - 1) - 1 - y;
        for (int x = 0; x < View::width; ++x)
            pixels[std::size_t(row) * View::width + x] = color(frame, scene->pixels[std::size_t(y) * View::width + std::min(x, View::width - 2)]);
    }
    changed = true;
}

void SdlTurn::release(Turn &turn) {
    destroy(turn.from.texture);
    destroy(turn.to.texture);
}

void SdlTurn::finish(Turn &turn) {
    _ended = turn.start + duration;
    _endedSide = turn.side;
    release(turn);
}

void SdlTurn::end() {
    if (_turn) release(*_turn);
    if (_next) release(*_next);
    _turn.reset();
    _next.reset();
    _endedSide = 0;
    destroy(_coverTexture);
    destroy(_fine);
    destroy(_flat);
}

bool SdlTurn::active(std::uint64_t now) {
    while (_turn && now >= _turn->start + duration) {
        finish(*_turn);
        _turn = std::move(_next);
        _next.reset();
    }
    return _turn.has_value();
}

void SdlTurn::show(const IndexedFrame &shown, const IndexedFrame &next, std::uint64_t now) {
    if (!usable(next)) return end();
    const auto &view = *next.scene;
    if (!usable(shown) || shown.scene->place != view.place) return end();
    const unsigned turned = (view.direction - shown.scene->direction) & 3;
    if (turned == 2) return end();
    active(now);
    if (!turned) {
        if (_turn) (_next ? _next : _turn)->to.set(next);
        return;
    }
    Turn turn;
    turn.side = turned == 1 ? 1 : -1;
    turn.start = now;
    turn.from.set(shown);
    turn.to.set(next);
    if (_next) { // Already behind: the older of the two gives way.
        finish(*_turn);
        _turn = std::move(_next);
        _next.reset();
        _turn->start = std::min(_turn->start, now);
    }
    if (_turn) {
        const auto finished = _turn->start + duration;
        if (_turn->side == turn.side && finished - now <= earliest) {
            turn.start = finished;
            _next = std::move(turn);
            return;
        }
        release(*_turn);
    } else if (_endedSide == turn.side && now - _ended <= latest) turn.start = _ended;
    _turn = std::move(turn);
}

void SdlTurn::cover(const IndexedFrame &frame, const std::vector<std::uint32_t> &pixels) {
    if (!_turn || !usable(frame) || pixels.size() != frame.pixels.size()) return;
    _cover.resize(std::size_t(View::width) * View::height);
    for (int y = 0; y < View::height; ++y) for (int x = 0; x < View::width; ++x) {
        const auto at = std::size_t(y) * View::width + x, screen = std::size_t(View::top + y) * frameWidth + View::left + x;
        const bool covered = frame.scene->covered[at] || frame.pixels[screen] != frame.scene->pixels[at] ||
            pixels[screen] != color(frame, frame.pixels[screen]);
        _cover[at] = covered ? pixels[screen] : 0;
    }
    _coverChanged = true;
}

bool SdlTurn::failed() {
    std::cerr << "Smooth turning ended: " << SDL_GetError() << '\n';
    end();
    return false;
}

bool SdlTurn::draw(SDL_Renderer *renderer, const SDL_Rect &rect, int scale, std::uint64_t now) {
    if (!_turn || scale < 1) return true;
    auto &turn = *_turn;
    for (Face *face : {&turn.from, &turn.to}) if (face->changed) {
        if (!update(renderer, face->texture, face->pixels, View::width, faceHeight, SDL_BLENDMODE_NONE)) return failed();
        face->changed = false;
    }
    if (_coverChanged) {
        if (!update(renderer, _coverTexture, _cover, View::width, View::height, SDL_BLENDMODE_BLEND)) return failed();
        _coverChanged = false;
    }
    constexpr double quarter = 1.57079632679489662;
    const double passed = now > turn.start ? std::min(1.0, double(now - turn.start) / duration) : 0;
    const double angle = turn.side * passed * quarter, c = std::cos(angle), s = std::sin(angle);
    // The size of the approved trial: the corner stays as tall as the view.
    const double zoom = std::sqrt(0.5) + (1 - std::sqrt(0.5)) * std::abs(std::cos(2 * angle));
    const float pixelX = float(rect.w) / frameWidth, pixelY = float(rect.h) / frameHeight;
    const SDL_Rect area{rect.x + View::left * rect.w / frameWidth, rect.y + View::top * rect.h / frameHeight,
        View::width * rect.w / frameWidth, View::height * rect.h / frameHeight};
    if (SDL_RenderSetClipRect(renderer, &area) != 0) return failed();
    bool drawn = true;
    for (int i = 0; drawn && i < View::width * scale; ++i) {
        const double at = View::left + (i + 0.5) / scale - centerX;
        double x = at * c + distance * s, depth = distance * c - at * s;
        const bool old = depth > 0 && std::abs(x) <= depth;
        if (!old) {
            const double turnedX = turn.side > 0 ? -depth : depth;
            depth = turn.side > 0 ? x : -x;
            x = turnedX;
        }
        const double rows = depth / (distance * zoom); // Screen rows for one row of the picture.
        const SDL_Rect column{std::clamp(int(distance + x / depth * distance), 0, View::width - 1), 0, 1, faceHeight};
        const SDL_FRect place{rect.x + float(View::left * scale + i) * pixelX / scale,
            rect.y + float(centerY - faceHeight / 2.0 * rows) * pixelY, pixelX / scale, float(faceHeight * rows) * pixelY};
        drawn = SDL_RenderCopyF(renderer, (old ? turn.from : turn.to).texture, &column, &place) == 0;
    }
    if (SDL_RenderSetClipRect(renderer, nullptr) != 0 || !drawn) return failed();
    return SDL_RenderCopy(renderer, _coverTexture, nullptr, &area) == 0 || failed();
}

SDL_Texture *SdlTurn::flatten(SDL_Renderer *renderer, SDL_Texture *frame, std::uint64_t now) {
    if (!_turn) return nullptr;
    // Twice the size, then the average of each four pixels.
    constexpr int scale = 2;
    const auto target = [&](SDL_Texture *&texture, int size, SDL_ScaleMode mode) {
        if (!texture) {
            texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, frameWidth * size, frameHeight * size);
            if (!texture) return false;
            SDL_SetTextureScaleMode(texture, mode);
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
        }
        return SDL_SetRenderTarget(renderer, texture) == 0;
    };
    const bool drawn = target(_fine, scale, SDL_ScaleModeLinear) && SDL_RenderCopy(renderer, frame, nullptr, nullptr) == 0 &&
        draw(renderer, {0, 0, frameWidth * scale, frameHeight * scale}, scale, now) && _turn &&
        target(_flat, 1, SDL_ScaleModeNearest) && SDL_RenderCopy(renderer, _fine, nullptr, nullptr) == 0;
    const bool restored = SDL_SetRenderTarget(renderer, nullptr) == 0;
    if (drawn && restored) return _flat;
    if (_turn) failed();
    return nullptr;
}

} // namespace mmodern
