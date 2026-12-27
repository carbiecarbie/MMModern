#include "app/XeenEventFlow.h"
#include "games/xeen/CloudsUiComposer.h"
#include "games/xeen/XeenMapView.h"
#include "games/xeen/XeenItemServiceRules.h"
#include <algorithm>
namespace mmodern {
IndexedFrame XeenEventFlow::drawQuickFightOptions(const IndexedFrame &base) const {
    return drawXeenQuickFight(dosText(),base,_inventoryFont,_party.party.member(_party.roster,*_quickFightMember),_quickFightHighlight,drawDialogSprite);
}
IndexedFrame XeenEventFlow::handleQuickFightOptions(const PlayerAction &action) {
    unsigned key=0;if(const auto *k=std::get_if<DialogKeyAction>(&action))key=k->key;
    if(std::holds_alternative<CancelInteractionAction>(action))key=InputKey::Escape;
    if(std::holds_alternative<AcknowledgeAction>(action))key=InputKey::Enter;
    if(const auto *member=std::get_if<SelectMemberAction>(&action))key=InputKey::F1+member->partyIndex;
    if(key==InputKey::Enter || key==InputKey::Escape)_quickFightMember.reset();
    else if(key=='n')_encounter->configureQuickFight(_encounter->ticket(),*_quickFightMember);
    else if(key>=InputKey::F1 && key<InputKey::F1+6) {
        unsigned count=0;for(unsigned n=0;n<_party.party.size();++n)if(_encounter->combat()->participants()&(1u<<n))++count;
        // DOS-confirmed Options-after-Run quirk: bound by combat count, then
        // index the uncompressed active party, rather than the visible faces.
        if(key-InputKey::F1<count) {
            _quickFightMember=key-InputKey::F1;
            _quickFightHighlight=key-InputKey::F1;
        }
    }
    return renderEncounter();
}
void XeenEventFlow::openJournal(bool awards) {
    if(!loadJournalText)throw std::logic_error("Journal text provider is missing");
    std::vector<std::string> strings;
    const auto load=[&]{strings=xeenJournalStrings(loadJournalText(awards),awards,_inventoryFont.language());};
    if(_encounter)_encounter->guardCallback(_encounter->ticket(),load);else load();
    _journalStrings=std::move(strings);
    _journalUi={awards?XeenJournalPage::Awards:XeenJournalPage::Items,0};
    _summaryUnderlay=_frame;_summary=awards?SummaryDialog::Awards:SummaryDialog::Quests;
}
std::vector<std::string> XeenEventFlow::journalLines() const {
    if(_journalUi.page==XeenJournalPage::Awards)
        return xeenAwardLines(dosText(),_party.party.member(_party.roster,_inventory.source),_journalStrings);
    return xeenQuestLines(dosText(),xeenQuestDisplay(_party),_journalUi.page,_journalStrings);
}
IndexedFrame XeenEventFlow::drawSummary(const IndexedFrame &base) const {
    if(!_summary)return base;
    if(*_summary==SummaryDialog::Quests || *_summary==SummaryDialog::Awards)
        return drawXeenJournal(dosText(),_summaryUnderlay,_inventoryFont,_journalUi,journalLines(),drawDialogSprite,
            *_summary==SummaryDialog::Awards?&_party.party.member(_party.roster,_inventory.source):nullptr);
    if(*_summary==SummaryDialog::Map)
        return drawXeenMap(_world,_camera,_summaryUnderlay,_inventoryFont,dosText(),drawDialogSprite,_mapPhase,_mapName);
    if(*_summary==SummaryDialog::Info) {
        if(!_party.encounterContext)throw std::logic_error("Info requires gameplay context");
        _infoUnderlay=base;++_infoDraws;
        return drawXeenPopup(base,_inventoryFont,xeenInfoPopup(dosText(),*_party.encounterContext));
    }
    std::vector<std::size_t> members;
    for(unsigned slot=0;slot<_party.party.size();++slot) {
        const auto member=dialogMember(slot);if(member)members.push_back(*member);
    }
    return drawXeenQuickReference(dosText(),_summaryUnderlay,_inventoryFont,_party,members);
}
std::optional<std::size_t> XeenEventFlow::dialogMember(std::size_t index) const {
    const auto *combat=_encounter?_encounter->combat():nullptr;
    if(!combat) return index<_party.party.size()?std::optional<std::size_t>{index}:std::nullopt;
    return CloudsUiComposer::partyMemberAtSlot(_party,combat->participants(),index);
}
void XeenEventFlow::dialogError(std::string message) {
    _dialogError=std::move(message);
    if(reportText) reportText(*_dialogError);
}
std::shared_ptr<const DialogInput> XeenEventFlow::characterDialogInput() const {
    if(_spellItemsUi)return spellItemsInput();
    if(!inventoryOpen()) return {};
    DialogInput input;
    if(_exchange) input=xeenExchangeInput();
    else if(_statPopup || _dialogError) {input.anyKey=input.anyClick=input.keyMouseWait=true;}
    else if(_discardConfirm)input=xeenConfirmInput();
    else if(_inventory.mode==XeenInventoryMode::UseTarget && _encounter->_itemUse->information) {input.anyKey=input.anyClick=input.keyMouseWait=true;}
    else if(_inventory.mode==XeenInventoryMode::UseTarget && _encounter->itemUseNeedsElement())input=xeenElementInput();
    else if(_inventory.mode==XeenInventoryMode::UseTarget) {
        constexpr int x[]{10,45,81,117,153,189};
        for(unsigned i=0;i<_party.party.size();++i) {input.hits.push_back({x[i],150,x[i]+32,182,InputKey::F1+i});input.keys.push_back(InputKey::F1+i);}
        input.keys.push_back(InputKey::Escape);
    } else if(_sheet && !_itemsVisible) input=xeenSheetInput();
    else {
        input=xeenItemsInput(_inventory.category==XeenInventoryCategory::Miscellaneous,_itemOption.has_value());
        input.queuePresses=_sheet && !_itemOption && !_combatItems && !xeenDosMapZero(_party,_camera);
        declareItemRows(input);
    }
    return std::make_shared<const DialogInput>(std::move(input));
}
IndexedFrame XeenEventFlow::drawCharacterDialog(const IndexedFrame &base) const {
    if(_spellItemsUi)return drawSpellItems(base);
	if(_inventory.mode==XeenInventoryMode::UseTarget && _dialogError) return drawXeenErrorScroll(base,_inventoryFont,*_dialogError);
    if(_inventory.mode==XeenInventoryMode::UseTarget && _encounter->_itemUse->information)return drawXeenSpellInformation(dosText(),base,_inventoryFont,*_encounter->_itemUse->information,drawDialogSprite);
    if(_inventory.mode==XeenInventoryMode::UseTarget && _encounter->itemUseNeedsElement())return drawXeenElement(dosText(),base,_inventoryFont,drawDialogSprite);
    if(_inventory.mode==XeenInventoryMode::UseTarget) return drawXeenItemTarget(dosText(),base,_inventoryFont);
    auto frame=_sheet && !_itemsVisible?
        drawXeenSheet(dosText(),base,_inventoryFont,_party,_inventory.source,_sheet->cursor,_sheet->blink,drawDialogSprite):
        drawXeenItems(dosText(),base,_inventoryFont,_catalog,_party,_inventory,drawDialogSprite);
    if(_exchange)frame=drawXeenExchange(dosText(),frame,_inventoryFont,drawDialogSprite);
    if(_statPopup) frame=drawXeenPopup(frame,_inventoryFont,*_statPopup);
    if(_itemOption) frame=drawXeenItemSelection(dosText(),frame,_inventoryFont,*_itemOption,drawDialogSprite);
    if(_discardConfirm)frame=drawXeenConfirm(frame,_inventoryFont,_discardPrompt,false,drawDialogSprite);
    if(_dialogError) frame=drawXeenErrorScroll(frame,_inventoryFont,*_dialogError);
    return frame;
}
IndexedFrame XeenEventFlow::handleCharacterDialog(const PlayerAction &action) {
    if(_dialogError || _statPopup) {
        if(_dialogError && _encounter && _encounter->itemUseReady()) {closeInventory();return _frame;}
        _dialogError.reset();_statPopup.reset();
        drawInventory();return _frame;
    }
    unsigned key=0;
    if(const auto *dialog=std::get_if<DialogKeyAction>(&action)) key=dialog->key;
    else if(const auto *member=std::get_if<SelectMemberAction>(&action)) key=InputKey::F1+member->partyIndex;
    else if(std::holds_alternative<CancelInteractionAction>(action)) key=InputKey::Escape;
    else if(std::holds_alternative<AcknowledgeAction>(action)) key=InputKey::Enter;
    if(_exchange) {
        if(key==InputKey::Escape)_exchange=false;
        else if(key>=InputKey::F1 && key<InputKey::F1+6 && key-InputKey::F1<_party.party.size() && key-InputKey::F1!=_inventory.source) {
            const auto to=key-InputKey::F1;advanceInventoryEpoch();
            if(journey() && _encounter->journeyExchange(_encounter->ticket(),_inventory.source,to,_inventoryLease)) {
                _inventory.source=to;_inventory.sourceOwner=_party.party.activeRosterIds()[to];
                _inventory.slot.reset();_inventory.record={};_exchange=false;
            }
        }
        drawInventory();return _frame;
    }
    if(!_sheet || _itemsVisible) return handleInventory(key?PlayerAction{DialogKeyAction{key}}:action);
    if(key>=InputKey::F1 && key<InputKey::F1+6) {
        if(const auto member=dialogMember(key-InputKey::F1)) {
            advanceInventoryEpoch();_inventory.source=*member;_inventory.sourceOwner=_party.party.activeRosterIds()[*member];
            _inventory.slot.reset();_inventory.record={};
        }
    } else if(key==InputKey::Escape) {closeInventory();_frame=_inventoryUnderlay;return _frame;}
    else if(key==InputKey::Up && _sheet->cursor>0) --_sheet->cursor;
    else if(key==InputKey::Down && _sheet->cursor<20) ++_sheet->cursor;
    else if(key==InputKey::Left && _sheet->cursor>=5) _sheet->cursor-=5;
    else if(key==InputKey::Right && _sheet->cursor<=15) _sheet->cursor+=5;
    else if(key==InputKey::Enter || (key>=1001 && key<=1020)) {
        if(key>=1001) _sheet->cursor=key-1001;
        // The original permits the cursor to move to cell 20, which has no
        // glyph. Avoid its expandStat assertion while retaining navigation.
        if(_sheet->cursor<20) {
            if(_sheet->cursor==14) openJournal(true);
            else _statPopup=xeenSheetPopup(dosText(),_party,_inventory.source,_sheet->cursor);
        }
    } else if(key=='i') {
        _itemsVisible=true;advanceInventoryEpoch();_inventory.category=XeenInventoryCategory::Weapons;
        _inventory.slot.reset();_inventory.record={};
    } else if(key=='q') {_summaryUnderlay=_frame;_summary=SummaryDialog::QuickReference;}
    else if(key=='e') {
        if(_encounter && _encounter->combat())dialogError(std::string(xeenDialogText(dosText(),XeenDialogText::ExchangingInCombat)));
        else if(journey()) {advanceInventoryEpoch();_exchange=true;}
        else dialogError("Exchange requires an active Journey");
    }
    drawInventory();return _frame;
}
void XeenEventFlow::performItemOption(unsigned option) {
    if(!validInventorySource(true) || !_inventory.slot) return;
    if(option<2 && _inventory.category!=XeenInventoryCategory::Miscellaneous) {
        handleEquipment(option==0?XeenEquipmentOperation::Equip:XeenEquipmentOperation::Remove);return;
    }
    // The original redraws the whole Items dialog after every action that keeps
    // it open, which clears the selected row (DOS 0x311ae returns 0; pin
    // dialogs_items.cpp REDRAW_FULL after doItemOptions). A refused Use or
    // Discard therefore leaves no row armed for an F1-F6 transfer.
    const auto refuse=[this](std::string message) {
        invalidateInventorySelection();_inventory.slot.reset();_inventory.record={};dialogError(std::move(message));
    };
    if(option==1) {
        // Remove does nothing to a Misc item, cursed or not (DOS 0x31119).
        // See docs/original-quirks.md (sv-remove-misc). Only the highlight
        // changes, so input already queued for this list keeps its meaning.
        advanceInventoryEpoch(/*selectionOnly=*/true);_equipmentResult.reset();
        _inventory.slot.reset();_inventory.record={};return;
    }
    if(option==3) {
        if(_inventory.record.state&0x40) {refuse(std::string(dosText().scalar("CANNOT_DISCARD_CURSED_ITEM")));return;}
        if(_inventory.category==XeenInventoryCategory::Weapons && _inventory.record.id==34) {
            refuse(std::string(dosText().scalar("CANNOT_DISCARD_XEEN_SLAYER")));return;
        }
        if(!journey()) {refuse("Discard requires an active Journey");return;}
        if(!_equipmentSelection || !validEquipmentSelection(*_equipmentSelection)) {invalidateInventorySelection();return;}
        _discardPrompt=xeenDialogFormat(dosText().scalar("PERMANENTLY_DISCARD"),{_catalog.describe(_inventory.category,_inventory.record).coloredName(4)});
        _discardConfirm=true;return;
    }
    if(option!=2) return;
    const auto &c=_party.roster.at(*_inventory.sourceOwner);
    const auto admission=xeenItemUseAdmission(_inventory.category,_inventory.record,!xeenDosMapZero(_party,_camera),c.canAct());
    if(admission==XeenItemUseAdmission::InvalidCategory)return;
    if(admission==XeenItemUseAdmission::NoWorld) {refuse(std::string(xeenDialogText(dosText(),XeenDialogText::Hurry)));return;}
    if(admission==XeenItemUseAdmission::CannotAct) {refuse(xeenDialogFormat(xeenDialogText(dosText(),XeenDialogText::InNoCondition),{xeenLiteralText(c.name)}));return;}
    if(_encounter && _encounter->combat() && !_combatItems) {
        refuse(std::string(xeenDialogText(dosText(),XeenDialogText::UseInCombat)));return;
    }
    if(admission==XeenItemUseAdmission::NoAbility) {
        refuse(xeenDialogFormat(xeenDialogText(dosText(),XeenDialogText::NoSpecialAbilities),{_catalog.describe(_inventory.category,_inventory.record).coloredName(15)}));return;
    }
    if(!journey() || !xeenItemUseSupported(_inventory.record)) {refuse("Item effect: not supported yet");return;}
    if(!_combatItems) if(const auto spell=xeenItemUseSpell(_inventory.record.id);spell && XeenLearnedSpellRules::target(static_cast<std::uint8_t>(*spell))==XeenSpellTarget::Contact) {
        XeenRestoreGuard::Providers providers(_encounter->journeySavePreimage(),_world);
        for(unsigned type=2;type<=(*spell==XeenLearnedSpell::ElementalStorm?5u:2u);++type) {
            XeenMonsterAppearance appearance;appearance.projectile=XeenProjectileAppearance{false,0,0,3,{},xeenSpellProjectile(*spell,type,_inventory.record.id)};
            if(!_encounterCompose(_ordinary.phase,appearance).frame.isValid())throw std::runtime_error("Invalid item projectile preflight");
        }
        _encounter->journeySavePreimage().check();
    }
    const auto certificate=_equipmentSelection;
    if(!certificate || !validEquipmentSelection(*certificate)) {invalidateInventorySelection();return;}
    if(((!_combatItems && (_inventory.record.id==28 || _inventory.record.id==42)) || _inventory.record.id==55) && !_travelChoice &&
        beginTravelDialog(*xeenItemUseSpell(_inventory.record.id),certificate->resolvedOwner,true))return;
    XeenEncounterFlow::ItemUseSelection selection;
    selection.epoch=certificate->epoch;selection.membership=certificate->membership;
    selection.membershipSize=certificate->membershipSize;selection.sourceIndex=certificate->sourceActiveIndex;
    selection.sourceOwner=certificate->resolvedOwner;selection.category=certificate->category;
    selection.slot=certificate->physicalSlot;selection.record=certificate->selectedRecord;
    if(_combatItems) {
        // Keep the concrete selection through the callback-free modal handoff.
        const auto choice=_travelChoice.value_or(0);
        if(!_encounter->prepareCombatItem(selection,choice)) {refuse("Item effect: not supported yet");return;}
        closeInventory();
        if(!_encounter->useCombatItem(_encounter->ticket(),selection,choice))
            throw std::runtime_error("Combat item handoff failed");
        return;
    }
    const auto generation=_encounter->beginItemUse(_encounter->ticket(),selection,_inventoryLease,_certificateLease,_travelChoice.value_or(0));
    if(!generation) {refuse("Item use: not supported yet");return;}
    advanceInventoryEpoch();_itemUseGeneration=*generation;_inventory.mode=XeenInventoryMode::UseTarget;
    _sheet.reset();_itemsVisible=true;
    if(!_encounter->itemUseNeedsTarget()) {
        if(!_encounter->abandonItemUse(_encounter->ticket(),*generation,_inventoryEpoch)) {closeGameplay();return;}
        if(_encounter->itemUseFailed())dialogError(std::string(dosText().scalar("SPELL_FAILED")));
        else closeInventory();
    }
}
}
