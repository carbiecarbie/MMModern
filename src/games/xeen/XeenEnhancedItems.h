#ifndef MMODERN_XEEN_ENHANCED_ITEMS_H
#define MMODERN_XEEN_ENHANCED_ITEMS_H
#include "core/IndexedFrame.h"
#include "core/ItemGesture.h"
#include "formats/xeen/XeenDosText.h"
#include "formats/xeen/XeenFontFormat.h"
#include "games/xeen/XeenDamageNumbers.h"
#include "games/xeen/XeenEnhancedText.h"
#include "games/xeen/XeenEquipment.h"
#include "games/xeen/XeenItemCatalog.h"
#include "games/xeen/XeenLearnedSpellRules.h"
#include <array>
#include <optional>
#include <utility>
#include <vector>
namespace mmodern {
// M124 Enhanced (dev-enhanced): what an item would do for a member, and the
// pictures the window draws while it is dragged or examined. Nothing here
// changes the game.

// What a member's worn equipment adds, by the character and combat rules, so
// broken and cursed items count as they do in play. The weapon values are of
// the melee weapon or of the missile weapon, before Heroism and Holy Bonus.
struct XeenEquipmentEffect {
    int toHit=0,damageMin=0,damageMax=0,armorClass=0;
    std::array<int,6> elemental{},resistance{}; // In ELEMENTAL_NAMES order.
    std::array<int,11> attributes{};            // equipmentBonus categories; 9 (AC) is above.
};
XeenEquipmentEffect xeenEquipmentEffect(const XeenCharacter &,bool missile);
struct XeenItemComparison {
    using Worn=std::pair<XeenInventoryCategory,XeenItem>;
    struct Choice {
        std::vector<Worn> worn;                    // What the item is measured against.
        XeenEquipmentStatus status;
        std::optional<XeenEquipmentEffect> change; // Only when it can be equipped.
    };
    // One, except with two rings or medals worn: then one for each of them.
    std::vector<Choice> choices;
};
// The item as this member would use it. `slot` is its place in the member's own
// pack; without it the item belongs to someone else or to a shop. With the
// member's live values, the change also counts what Accuracy, Might and Speed
// add to a blow and to Armor Class.
XeenItemComparison xeenCompareItem(const XeenCharacter &member,std::uint32_t year,
    XeenInventoryCategory,const XeenItem &,std::optional<std::size_t> slot,const XeenCombatInputs * =nullptr);
XeenEnhancedText xeenEquipReason(XeenEquipmentStatus);

struct XeenItemPictures {
    const XeenDosText &text;
    const XeenFontFormat &font;
    const XeenItemCatalog &catalog;
    const std::array<std::uint8_t,IndexedFrame::kPaletteSize> &palette;
};
// A damage number as it appears over a member's portrait or over a monster.
OverlayImage xeenDamageNumberImage(const XeenFontFormat &,const XeenDamageNumber &);
ItemDragView xeenItemDragView(const XeenItemPictures &,XeenInventoryCategory,const XeenItem &,
    std::optional<XeenEnhancedText> label);
ItemDetailsView xeenItemDetailsView(const XeenItemPictures &,const XeenLearnedSpellNames &,
    const XeenCharacter &member,XeenInventoryCategory,const XeenItem &,const XeenItemComparison &);
// What the Guild says of a spell, and its cost to this caster.
ItemDetailsView xeenSpellDetailsView(const XeenItemPictures &,const std::string &name,const std::string &description,XeenSpellCost);
}
#endif
