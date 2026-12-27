#ifndef MMODERN_CORE_ENHANCED_CONTROLS_H
#define MMODERN_CORE_ENHANCED_CONTROLS_H
#include "core/ItemGesture.h"
#include "core/PlayerAction.h"
#include <optional>
#include <string>
#include <vector>
namespace mmodern {
// M124 Enhanced interface (approved deviation dev-enhanced): what it adds to
// the shown screen. The screen's owner answers with it; the window draws it
// over its copy of the finished frame and sends a click on it as the action
// its key would send. The game's frame and its dialogs stay as they are.
struct EnhancedPicture {
    OverlayImage image; // Pixels are opaque, or zero where the frame shows.
    int x=0,y=0;
};
struct EnhancedButton {
    int left,top,right,bottom;
    PlayerAction action;
    EnhancedPicture pressed; // While the mouse button is held.
    // For the hint, in the program's characters: the name and the English key.
    // Empty for a button that already says what it does.
    std::string name,key;
    std::string note; // Instead of the key, after the name.
    bool contains(int x,int y) const {return x>=left && x<right && y>=top && y<bottom;}
};
struct EnhancedControls {
    std::vector<EnhancedPicture> pictures;
    std::vector<EnhancedButton> buttons;
    // What a click that the screen itself ignores sends.
    std::optional<PlayerAction> elsewhere;
    const EnhancedButton *at(int x,int y) const {
        for(const auto &button:buttons)if(button.contains(x,y))return &button;
        return nullptr;
    }
};
// The name of the button under a resting pointer.
struct MouseHint {
    int left,top,right,bottom; // The button that it names.
    EnhancedPicture picture;
};
}
#endif
