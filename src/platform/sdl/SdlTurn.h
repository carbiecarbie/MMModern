#ifndef MMODERN_PLATFORM_SDL_TURN_H
#define MMODERN_PLATFORM_SDL_TURN_H

#include "core/IndexedFrame.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

struct SDL_Rect;
struct SDL_Renderer;
struct SDL_Texture;

namespace mmodern {

// M127 smooth turning: the pictures between two frames of a party that turned one
// side. Both views rotate together like the corner of a room; the border, messages
// and the rest of the screen are the new frame's. Only presentation: the frames
// and their time are the game's. Destroy or end() it before its renderer.
class SdlTurn {
public:
    // A held turn arrives every two BIOS ticks (109.85 ms).
    static constexpr std::uint64_t duration = 109000000;

    SdlTurn() = default;
    SdlTurn(const SdlTurn &) = delete;
    SdlTurn &operator=(const SdlTurn &) = delete;
    ~SdlTurn() { end(); }

    // The frame that replaces the shown one: a turn starts, keeps going with a
    // new picture of the same view, or ends.
    void show(const IndexedFrame &shown, const IndexedFrame &next, std::uint64_t now);
    // The pixels uploaded for that frame, with everything drawn over it.
    void cover(const IndexedFrame &frame, const std::vector<std::uint32_t> &pixels);
    bool active(std::uint64_t now);
    void end();

    // Draws the view over a frame already drawn in rect, whose game pixels are
    // scale output pixels wide. A failure ends the turn and returns false.
    bool draw(SDL_Renderer *renderer, const SDL_Rect &rect, int scale, std::uint64_t now);
    // The whole picture at the game's own size, for the picture filters, or null.
    SDL_Texture *flatten(SDL_Renderer *renderer, SDL_Texture *frame, std::uint64_t now);

private:
    struct Face {
        std::shared_ptr<const SceneView> scene;
        std::vector<std::uint32_t> pixels;
        SDL_Texture *texture = nullptr;
        bool changed = true;
        void set(const IndexedFrame &frame);
    };
    struct Turn {
        Face from, to;
        int side = 1; // 1 to the right, -1 to the left.
        std::uint64_t start = 0;
    };
    static void release(Turn &turn);
    void finish(Turn &turn);
    bool failed();

    // A turn that arrives just before the current one ends waits for it.
    std::optional<Turn> _turn, _next;
    std::uint64_t _ended = 0;
    int _endedSide = 0;
    std::vector<std::uint32_t> _cover;
    bool _coverChanged = false;
    SDL_Texture *_coverTexture = nullptr, *_fine = nullptr, *_flat = nullptr;
};

} // namespace mmodern

#endif
