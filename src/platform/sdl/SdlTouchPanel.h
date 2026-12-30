#ifndef MMODERN_PLATFORM_SDL_TOUCH_PANEL_H
#define MMODERN_PLATFORM_SDL_TOUCH_PANEL_H

#include "core/IndexedFrame.h"
#include "core/ItemGesture.h"
#include "formats/xeen/XeenFontFormat.h"
#include "platform/sdl/SdlTouch.h"

#include <array>
#include <vector>

struct SDL_Renderer;
struct SDL_Texture;

namespace mmodern {

// What the panels are cut from: the player's own game files, read at run time. The
// original screen without a party, with the buttons of exploration and of combat.
struct TouchArt {
    IndexedFrame main, combat;
    XeenFontFormat font;
};

// One panel in the picture's own pixels. Pure.
OverlayImage xeenTouchPanel(const TouchArt &art, const SdlTouch::View &view, bool right);
// Whether a monster's name fits on a plaque this wide, whole and beside its number.
bool xeenTouchNameFits(const TouchArt &art, const std::string &name, int width);

// M129: draws both panels beside the picture, keeping each until it changes.
class SdlTouchPanel {
public:
    SdlTouchPanel() = default;
    SdlTouchPanel(const SdlTouchPanel &) = delete;
    SdlTouchPanel &operator=(const SdlTouchPanel &) = delete;
    ~SdlTouchPanel() { release(); }
    void draw(SDL_Renderer *renderer, const TouchArt &art, const SdlTouch::View &view);
    // Without its textures until the next draw; before the renderer goes.
    void release();
private:
    struct Side {
        SDL_Texture *texture = nullptr;
        int width = 0, height = 0, scale = 0;
        std::vector<TouchButton> buttons;
        std::vector<bool> down;
    };
    std::array<Side, 2> sides_;
};

} // namespace mmodern

#endif
