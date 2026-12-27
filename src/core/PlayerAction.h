#ifndef MMODERN_CORE_PLAYER_ACTION_H
#define MMODERN_CORE_PLAYER_ACTION_H

#include "core/NavigationAction.h"

#include <cstdint>
#include <optional>
#include <variant>
#include <cstddef>
#include <string>

namespace mmodern {

struct SaveGameAction {};
struct ControlPanelAction {};
struct QuickReferenceAction {};
struct QuickFightAction {};
struct QuickFightOptionsAction {};
struct InfoAction {};
struct MapAction {};
struct QuestsAction {};
struct ToggleAutomapAction {};
struct WaitAction {};
struct AttackAction {};
struct ShootAction {};
struct CastSpellAction {};
struct BlockAction {};
struct BashAction {};
struct RestAction {};
struct RunAction {};
struct SelectCombatTargetAction { unsigned row; };
struct BeginEncounterAction {};
struct RevisitCompletedAction {};
struct InspectInventoryAction {};
struct SelectInventorySlotAction { std::size_t slot; };
struct TransferInventoryAction {};
struct EquipmentInventoryAction {};
struct UseItemAction {};
struct InteractionAction { bool wait = true; bool openPanel = false; };
struct AcknowledgeAction {};
struct YesAction {};
struct NoAction {};
struct DismissAction {};
struct SelectMemberAction { std::size_t partyIndex; };
struct CancelInteractionAction {};
// UI-only refusal; the label is a static main-screen feature name.
struct UnsupportedMainScreenAction { const char *label; };
// Dialog intent on the existing action path; no rules live in SDL.
struct DialogKeyAction { unsigned key; };
// An exploration key with a DOS code but no mapped command. No game rules.
struct ExplorationKeyAction { unsigned key; };
struct TextInputAction { std::string text; };
// M124 Enhanced: a gesture over an item row (core/ItemGesture.h). A drop names
// the portrait it ended on, by position.
struct ItemGestureAction {
	enum class Kind { Drop, DoubleClick } kind;
	std::uint64_t item;
	std::optional<unsigned> portrait;
};

// M124 Enhanced: the ready spell again, by the member and the spell the button
// showed; and a list's first row, from its scroll box or the mouse wheel.
struct RepeatSpellAction { std::uint64_t spell; };
struct ListScrollAction { std::uint64_t list; std::size_t first; };

using PlayerAction = std::variant<NavigationAction, InteractionAction,
	AcknowledgeAction, YesAction, NoAction, SelectMemberAction, CancelInteractionAction, SaveGameAction, InspectInventoryAction,
	SelectInventorySlotAction, TransferInventoryAction, EquipmentInventoryAction, UseItemAction, WaitAction,
	AttackAction, ShootAction, CastSpellAction, BlockAction, RunAction, SelectCombatTargetAction, BeginEncounterAction, RevisitCompletedAction, UnsupportedMainScreenAction, DialogKeyAction, BashAction, RestAction, TextInputAction, ControlPanelAction, QuickReferenceAction, InfoAction, QuickFightAction, QuickFightOptionsAction, MapAction, ToggleAutomapAction, QuestsAction, ExplorationKeyAction, DismissAction, ItemGestureAction, RepeatSpellAction, ListScrollAction>;

} // namespace mmodern

#endif
