#include "app/XeenEventFlow.h"
#include "games/xeen/XeenDialogView.h"
#include "games/xeen/XeenEnhancedItems.h"
#include "games/xeen/XeenItemServiceRules.h"
#include "games/xeen/XeenItemTransfer.h"
#include "games/xeen/XeenPartyLoader.h"
namespace mmodern {
// M124 Enhanced item gestures (dev-enhanced; see docs/scummvm-differences.md).
// They reuse the list's own certificate and the functions behind E, R and
// F1-F6, and are admitted exactly where those keys are.
std::uint64_t XeenEventFlow::ItemList::token(std::size_t slot) const {
    const auto &item=(*items)[slot];
    return std::uint64_t{1}<<57|std::uint64_t(ware)<<56|std::uint64_t(owner)<<48|std::uint64_t(category)<<40|
        std::uint64_t(slot)<<32|std::uint32_t(item.material)<<24|std::uint32_t(item.id)<<16|std::uint32_t(item.state)<<8|item.frame;
}
bool XeenEventFlow::ItemList::occupied(std::size_t slot) const {
    const auto &item=(*items)[slot];
    return category==XeenInventoryCategory::Miscellaneous?item.material!=0:item.id!=0;
}
std::optional<std::size_t> XeenEventFlow::ItemList::find(std::uint64_t wanted) const {
    for(std::size_t slot=0;slot<items->size();++slot)if(occupied(slot) && token(slot)==wanted)return slot;
    return {};
}
std::optional<XeenEventFlow::ItemList> XeenEventFlow::shownItems() const {
    if(_smithUi) {
        const auto &ui=*_smithUi;
        using Mode=SmithUi::Mode;
        if(ui.phase!=SmithUi::Phase::Browse || ui.goodbye || !ui.feedback.empty() || ui.member>=_party.party.size() ||
            (ui.mode!=Mode::Buy && ui.mode!=Mode::Sell && ui.mode!=Mode::Identify && ui.mode!=Mode::Repair))return {};
        if(ui.mode==Mode::Buy)return ItemList{true,false,ui.member,0xff,ui.category,
            &_party.serviceEconomy->wares[static_cast<unsigned>(_camera.mapId.side)][xeenIronworksShop(_camera.mapId)][static_cast<unsigned>(ui.category)]};
        const auto owner=_party.party.activeRosterIds()[ui.member];
        return ItemList{false,false,ui.member,owner,ui.category,xeenInventoryItems(_party.roster.at(owner),ui.category)};
    }
    if(!inventoryOpen() || _inventory.mode!=XeenInventoryMode::Browse || _trainingUi || _summary || _spellItemsUi || _exchange ||
        _statPopup || _dialogError || _discardConfirm || _itemOption || (_sheet && !_itemsVisible) || !validInventorySource(false))return {};
    const auto owner=*_inventory.sourceOwner;
    return ItemList{false,true,_inventory.source,owner,_inventory.category,xeenInventoryItems(_party.roster.at(owner),_inventory.category)};
}
void XeenEventFlow::declareItemRows(DialogInput &input) const {
    const auto list=shownItems();if(!list)return;
    for(const auto &hit:input.hits)if(hit.key>='1' && hit.key<='9' && list->occupied(hit.key-'1'))
        input.items.push_back({hit.left,hit.top,hit.right,hit.bottom,hit.key,list->token(hit.key-'1'),list->draggable,34,hit.top-1,312});
}
std::optional<ItemDragView> XeenEventFlow::itemDragView(std::uint64_t wanted,std::optional<unsigned> portrait) const {
    const auto list=shownItems();const auto slot=list?list->find(wanted):std::nullopt;
    if(!slot || !list->draggable)return {};
    const auto &item=(*list->items)[*slot];
    std::optional<XeenEnhancedText> label;
    if(const auto member=portrait?dialogMember(*portrait):std::nullopt) {
        using T=XeenEnhancedText;
        const auto year=_party.encounterContext?std::uint32_t(_party.encounterContext->year):kCloudsInitialYear;
        if(*member==list->member)label=list->category==XeenInventoryCategory::Miscellaneous?T::NotWearable:item.frame?T::AlreadyWorn:
            xeenEquipReason(xeenPrepareEquipmentSwap(_party.roster.at(list->owner),year,list->category,*slot).result.status);
        else if(_combatItems || xeenDosMapZero(_party,_camera))label=T::NotNow;
        else if(item.state&0x40)label=T::Cursed;
        else label=xeenItemHasTailCapacity(*xeenInventoryItems(_party.party.member(_party.roster,*member),list->category))?T::Give:T::PackFull;
    }
    return xeenItemDragView({dosText(),_inventoryFont,_catalog,_frame.palette},list->category,item,label);
}
std::optional<ItemDetailsView> XeenEventFlow::itemDetailsView(std::uint64_t wanted,std::optional<unsigned> portrait) const {
    if(_castingUi || (_encounter && _encounter->combat() && _encounter->combat()->cast()))
        return portrait?std::nullopt:spellDetailsView(wanted); // No member to compare: a portrait closes it.
    const auto list=shownItems();const auto slot=list?list->find(wanted):std::nullopt;
    if(!slot)return {};
    const auto member=portrait?dialogMember(*portrait):std::optional<std::size_t>{list->member};
    if(!member)return {};
    const auto &item=(*list->items)[*slot];
    const auto &character=_party.party.member(_party.roster,*member);
    const auto year=_party.encounterContext?std::uint32_t(_party.encounterContext->year):kCloudsInitialYear;
    const bool own=!list->ware && *member==list->member;
    static const XeenLearnedSpellNames kNoNames;
    const auto *names=journey() && _encounter->_journeyPreimage && _encounter->_journeyPreimage->learnedNames?
        &*_encounter->_journeyPreimage->learnedNames:&kNoNames;
    const auto &inputs=_party.roster.combatInputs(character.rosterId);
    auto view=xeenItemDetailsView({dosText(),_inventoryFont,_catalog,_frame.palette},*names,character,list->category,item,
        xeenCompareItem(character,year,list->category,item,own?slot:std::nullopt,inputs?&*inputs:nullptr));
    for(unsigned index=0;index<_party.party.size() && !view.portrait;++index)if(dialogMember(index)==member)view.portrait=index;
    return view;
}
void XeenEventFlow::handleItemGesture(const ItemGestureAction &gesture) {
    const auto list=shownItems();const auto slot=list?list->find(gesture.item):std::nullopt;
    if(!slot || !list->draggable)return;
    const bool drop=gesture.kind==ItemGestureAction::Kind::Drop;
    const auto member=!drop?std::optional<std::size_t>{list->member}:gesture.portrait?dialogMember(*gesture.portrait):std::nullopt;
    if(!member)return;
    const XeenItem item=(*list->items)[*slot];
    const bool own=*member==list->member;
    if(own?list->category==XeenInventoryCategory::Miscellaneous || (drop && item.frame):_combatItems || xeenDosMapZero(_party,_camera))return;
    advanceInventoryEpoch(/*selectionOnly=*/true);
    _inventory.slot=*slot;_inventory.record=item;armEquipmentSelection();
    if(!own)transferInventory(*member);
    else handleEquipment(item.frame?XeenEquipmentOperation::Remove:XeenEquipmentOperation::Equip,/*swap=*/true);
}
}
