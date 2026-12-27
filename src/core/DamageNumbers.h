#ifndef MMODERN_CORE_DAMAGE_NUMBERS_H
#define MMODERN_CORE_DAMAGE_NUMBERS_H
#include "core/ItemGesture.h"
#include <cstdint>
#include <vector>
namespace mmodern {
// M124 Enhanced damage numbers (approved deviation dev-enhanced). The window
// draws them over the finished frame for a moment and nothing waits for them.
struct DamageNumberView {
    std::uint64_t victim=0; // A new number replaces the one of the same victim.
    bool portrait=false;    // Over a party portrait; else over a monster.
    OverlayImage image;
    int x=0,y=0; // Over a monster only.
};
// Where a member's number goes now: the portraits change places with the party.
struct DamagePortrait {std::uint64_t victim=0;int middle=0,top=0;};
struct DamageNumberViews {
    std::vector<DamageNumberView> added; // Since the last question, oldest first.
    std::vector<DamagePortrait> portraits; // The members on screen.
    std::uint64_t place=0;               // The party's view; a monster's number ends with it.
    // What an open window that waits for the player leaves in sight.
    bool sceneClear=false,portraitsClear=false;
};
}
#endif
