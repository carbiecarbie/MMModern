#pragma once
#include "core/GameInstallation.h"
#include <memory>
namespace mmodern {
struct TouchArt;
std::shared_ptr<const TouchArt> xeenComposeTouchArt(const GameInstallation &);
// M129: with the touch option on, composes what the touch buttons are drawn from,
// out of the player's own game files, and gives it to the window. A failure leaves
// the game without the buttons, not without the game.
void xeenLoadTouchArt(const GameInstallation &);
}
