#ifndef MMODERN_XEEN_EQUIPMENT_H
#define MMODERN_XEEN_EQUIPMENT_H

#include "games/xeen/XeenItemCatalog.h"
#include "games/xeen/XeenParty.h"
#include <optional>
#include <type_traits>
#include <vector>

namespace mmodern {

enum class XeenEquipmentOperation { Equip, Remove };
enum class XeenEquipmentStatus {
	Success, NoChange, EmptyParty, InvalidParticipant, InvalidOwner,
	InvalidOperation, InvalidCategory, InvalidSlot, EmptySource,
	UnsupportedItem, NotProficient, Conflict, RingLimit, MedalLimit,
	Cursed, UnsafeRules
};

struct XeenEquipmentPosition {
	XeenInventoryCategory category;
	std::size_t physicalSlot;
};
struct XeenEquipmentValues {
	int intellect, personality, endurance, maxHp, maxSp;
};
struct XeenEquipmentChange {
	XeenEquipmentValues before, after;
};
// Fixed facts only. Optionals distinguish unavailable facts from valid zeroes.
struct XeenEquipmentResult {
	XeenEquipmentStatus status = XeenEquipmentStatus::InvalidOperation;
	std::optional<XeenEquipmentOperation> operation;
	std::optional<std::uint8_t> owner;
	std::optional<XeenEquipmentPosition> selection;
	XeenMutableOptional<XeenItem> beforeItem, afterItem;
	std::optional<XeenEquipmentPosition> conflict;
	std::optional<std::size_t> matchingFrameCount;
	std::optional<XeenEquipmentChange> modeled;
};
static_assert(std::is_nothrow_copy_constructible_v<XeenEquipmentResult>);
static_assert(std::is_nothrow_move_constructible_v<XeenEquipmentResult>);
static_assert(std::is_nothrow_copy_assignable_v<XeenEquipmentResult>);
static_assert(std::is_nothrow_move_assignable_v<XeenEquipmentResult>);

// Resolves current membership synchronously; no selection token or presentation.
// Allocation failures can propagate during preparation, before the sole live store.
XeenEquipmentResult xeenSetEquipment(XeenPartyState &, std::size_t activeIndex,
	XeenInventoryCategory, std::size_t physicalSlot, XeenEquipmentOperation);

// M124 Enhanced (dev-enhanced): Equip that first removes what is in the way,
// when the game can tell which item that is. It repeats xeenSetEquipment's own
// steps on a private copy and stops at the first refusal, so a cursed shield
// leaves a two-handed weapon's old weapon worn. Rings and medals keep their
// limits: with two worn there is no single choice.
struct XeenEquipmentSwap {
	XeenEquipmentResult result;  // The last step: the equip, or what refused.
	std::vector<XeenEquipmentPosition> removed;
	XeenCharacter character;     // Prepared; meaningful only on Success.
};
XeenEquipmentSwap xeenPrepareEquipmentSwap(const XeenCharacter &, std::uint32_t year,
	XeenInventoryCategory, std::size_t physicalSlot);
// The same, published once and only when complete.
XeenEquipmentResult xeenEquipWithSwap(XeenPartyState &, std::size_t activeIndex,
	XeenInventoryCategory, std::size_t physicalSlot);
// The worn items that share the place of this one, itself included when worn:
// both rings or medals, or the weapon and shield a two-handed weapon displaces.
std::vector<XeenEquipmentPosition> xeenEquipmentInPlace(const XeenCharacter &,
	XeenInventoryCategory, unsigned id);

// Read-only completed-domain admission; performs no equipment operation.
void xeenValidateCompletedEquipment(const XeenCharacter &);
bool xeenItemProficient(const XeenCharacter &,XeenInventoryCategory,unsigned id);

} // namespace mmodern
#endif
