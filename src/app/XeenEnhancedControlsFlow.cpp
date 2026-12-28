#include "app/XeenEventFlow.h"
#include "app/XeenEnhancedControls.h"
#include "games/xeen/XeenEnhancedText.h"
#include <algorithm>
namespace mmodern {
// M124 Enhanced buttons, number pads and Info (dev-enhanced; see
// docs/scummvm-differences.md). This only reads the game; what it keeps is the
// pictures of the last answer and the stone the main screen last showed.
std::shared_ptr<const EnhancedControls> XeenEventFlow::enhancedControls(const IndexedFrame &shown,const InputContext &context) {
    using Screen=EnhancedState::Screen;
    if(!dialogText || shown.width!=320 || shown.height!=200)return {};
    auto &state=_enhanced;
    const auto *dialog=context.dialog.get();
    const auto is=[&](const char *set) {return dialog->keySet && std::string_view(dialog->keySet)==set;};
    const auto *combat=_encounter?_encounter->combat():nullptr;
    auto screen=Screen::None;std::uint64_t detail=0;double light=1;
    // The star, on the stone that is or was the main screen's.
    std::optional<XeenStripSpell> star;
    const auto readyStar=[&] {
        const auto ready=readySpell();
        // Between two turns it stays as the last one left it.
        if(!ready && combat && combat->participant()<0 && state.star)star.emplace();
        if(!ready)return;
        star=XeenStripSpell{ready->id,_encounter->journeySavePreimage().learnedNames->names[ready->spell],{}};
        if(!combat)star->caster=ready->member->name;
    };
    // A refusal over the list of spells leaves the window as it was.
    auto spells=dialog && enhanced()?shownSpells(true):std::nullopt;
    // The Guild's description of a spell, asked for or before buying it.
    std::optional<std::uint8_t> guildSpell;
    if(dialog && enhanced() && is("YESNO") && _smithUi && _smithUi->mode==SmithUi::Mode::Guild && _smithUi->phase==SmithUi::Phase::Confirm && _smithUi->feedback.empty())
        guildSpell=XeenLearnedSpellRules::spellForSlot(*XeenLearnedSpellRules::categoryForClass(_party.party.member(_party.roster,_smithUi->member).characterClass),_smithUi->slot);
    if(context.hideCursor) {}
    else if(spells)screen=Screen::Spells;
    else if(guildSpell)screen=Screen::GuildSpell;
    else if(dialog && _summary && *_summary==SummaryDialog::Info && dialog->anyClick)screen=Screen::Info;
    else if(dialog && !dialog->anyClick && dialog->waits()) {
        const bool escapes=std::find(dialog->keys.begin(),dialog->keys.end(),unsigned(InputKey::Escape))!=dialog->keys.end();
        const bool whoWill=(_pending && _pending->state.pendingPresentation &&
            _pending->state.pendingPresentation->request.kind==XeenPresentationKind::CharacterSelection) ||
            (_barrier && _barrier->rule && _barrier->rule->selection);
        const bool portraits=escapes && !dialog->hits.empty() && std::all_of(dialog->hits.begin(),dialog->hits.end(),
            [](const auto &hit){return hit.key>=InputKey::F1 && hit.key<InputKey::F1+6;});
        if(_travelUi)screen=_travelUi->spell==XeenLearnedSpell::LloydsBeacon?Screen::Beacon:
            _travelUi->spell==XeenLearnedSpell::TownPortal?Screen::TownPortal:Screen::Teleport;
        else if(is("SPELL_PANEL") && dialog->list) {screen=Screen::Spells;detail=0;}
        else if(dialog->list) {screen=Screen::Guild;detail=dialog->list->id*128+dialog->list->first;}
        else if(is("ELEMENT"))screen=Screen::Element;
        else if(portraits && whoWill) {screen=Screen::WhoWill;detail=unsigned(dialog->hits.size());}
        else if(portraits && (_castingUi || (combat && combat->cast()) ||
            (inventoryOpen() && _inventory.mode==XeenInventoryMode::UseTarget)))screen=Screen::OnWhom;
        else if(_smithUi && _smithUi->phase==SmithUi::Phase::Amount)screen=Screen::Bank;
        else if(dialog->textEntry && _pending && _pending->state.pendingPresentation &&
            _pending->state.pendingPresentation->request.kind==XeenPresentationKind::ArenaNumber)screen=Screen::Arena;
        // Notices that only the keyboard leaves. The Temple's upgrade ends by
        // itself at the next pass, too soon to read a button.
        else if((_smithUi || _trainingUi) && dialog->hits.empty() && !dialog->textEntry && escapes)
            {screen=Screen::Notice;detail=dialog->keys.size()>1?InputKey::Enter:InputKey::Escape;}
    } else if(!dialog && context.mainScreen!=MainScreen::None) {
        screen=Screen::Strip;detail=context.mainScreen==MainScreen::Combat?3:1;
    }
    constexpr auto strip=kXeenStrip;
    std::vector<std::uint8_t> stone;
    unsigned brightness=0;
    bool behind=false;
    {
        for(int y=strip.top;y<strip.bottom;++y)for(int x=strip.left;x<strip.right;++x) {
            const unsigned index=shown.pixels[std::size_t(y)*320+x];
            stone.push_back(std::uint8_t(index));brightness+=shown.palette[index*3+1];
        }
        if(screen==Screen::Strip) {
            if(stone!=state.stone){state.stone=stone;state.brightness=brightness;}
            else state.brightness=std::max(state.brightness,brightness);
            state.stoneDetail=detail&2;
        } else if(!_innUi && !_ending && !state.stone.empty() && stone==state.stone) {
            // A window or an animation over the same screen: they stay in
            // sight, so that they do not blink, and take no click. The Inn and
            // the endings are other screens, even where they keep the stone.
            if(screen==Screen::None) {screen=Screen::Strip;detail=state.stoneDetail;}
            else behind=true;
        }
        if(state.brightness)light=double(brightness)/state.brightness;
    }
    if(screen==Screen::None) {state.controls.reset();state.screen=screen;return {};}
    if(screen==Screen::Info)detail=_infoDraws;
    if(screen==Screen::GuildSpell) {
        const auto &c=_party.party.member(_party.roster,_smithUi->member);
        detail=std::uint64_t(c.currentLevel())<<16|std::uint64_t(unsigned(c.characterClass))<<9|std::uint64_t(_smithUi->spellInfo)<<8|*guildSpell;
    }
    // Everything the panel shows, and the box.
    if(screen==Screen::Spells && !spells)spells=shownSpells();
    if(spells)detail=std::uint64_t(spells->marked().value_or(39))|std::uint64_t(spells->top)<<8|std::uint64_t(spells->rows.size())<<16|
        std::uint64_t(spells->owner)<<24|std::uint64_t(std::uint16_t(spells->member->currentSp))<<32;
    if(screen==Screen::Strip || behind) {readyStar();if(screen==Screen::Strip)detail|=(star?std::max<std::uint64_t>(star->id,1):0)<<2;state.star=star.has_value();}
    if(state.screen==screen && state.detail==detail && state.behind==behind && state.palette==shown.palette)return state.controls;
    const XeenControlArt art{dosText(),_inventoryFont,shown,drawDialogSprite};
    XeenControls controls;
    switch(screen) {
    case Screen::Strip:controls=xeenStripControls(art,detail&2,detail&1,light,star);break;
    case Screen::OnWhom:controls=xeenOnWhomControls(art);break;
    case Screen::Element:controls=xeenElementControls(art);break;
    case Screen::WhoWill:controls=xeenWhoWillControls(art,detail);break;
    case Screen::Beacon:controls=xeenBeaconControls(art);break;
    case Screen::TownPortal:controls=xeenTravelPadControls(art,true);break;
    case Screen::Teleport:controls=xeenTravelPadControls(art,false);break;
    case Screen::Bank:controls=xeenBankPadControls(art);break;
    case Screen::Arena:controls=xeenArenaPadControls(art);break;
    case Screen::Notice:controls=xeenClickControls(detail);break;
    case Screen::Info:
        if(_party.encounterContext && _infoUnderlay.isValid())controls=xeenInfoControls(art,_infoUnderlay,*_party.encounterContext,wizardEyeName());
        break;
    case Screen::Spells:
        if(spells) {
            // The Cast panel of a member whose ready spell is the marked one.
            auto shownMember=*spells->member;if(const auto slot=spells->marked())shownMember.currentSpell=std::uint8_t(*slot);
            const auto &label=xeenEnhancedText(dosText().language(),XeenEnhancedText::SpellInfo);
            const auto panel=drawXeenCast(dosText(),shown,_inventoryFont,shownMember,0,*_encounter->journeySavePreimage().learnedNames,drawDialogSprite,
                "\f37"+label.substr(0,1)+"\fd"+label.substr(1));
            controls=xeenSpellControls(art,&panel,xeenSpellScroll(spells->id(),spells->top,spells->rows.size()));
        }
        break;
    case Screen::GuildSpell: {
        const auto &c=_party.party.member(_party.roster,_smithUi->member);
        controls=xeenGuildSpellControls(art,spellFacts(*guildSpell,c,_smithUi->descriptions),XeenLearnedSpellRules::purchasePrice(*guildSpell,c.characterClass),_smithUi->spellInfo);
        break;
    }
    case Screen::Guild:controls=xeenSpellControls(art,nullptr,*dialog->list);break;
    case Screen::None:break;
    }
    if(behind) {
        auto strip=xeenStripControls(art,state.stoneDetail&2,false,light,star);
        if(controls)strip->pictures.insert(strip->pictures.end(),controls->pictures.begin(),controls->pictures.end());
        else controls=std::make_shared<EnhancedControls>();
        controls->pictures=std::move(strip->pictures);
    }
    state.screen=screen;state.detail=detail;state.behind=behind;state.palette=shown.palette;state.controls=std::move(controls);
    return state.controls;
}
std::optional<EnhancedPicture> XeenEventFlow::listPicture(std::uint64_t id,std::size_t first,const IndexedFrame &shown) const {
    const auto list=shownSpells();
    if(!list || list->id()!=id)return {};
    const auto scroll=xeenSpellScroll(id,list->top,list->rows.size());
    if(!scroll.scrolls())return {};
    if(first!=list->top)first=std::min(first,scroll.last());
    const auto frame=drawXeenSpellList(dosText(),shown,_inventoryFont,*list->member,*_encounter->journeySavePreimage().learnedNames,
        {first,list->selection},_party.purse->gold,list->guild,list->info,drawDialogSprite,_party.encounterContext->year,_camera.mapId);
    return xeenListPicture({dosText(),_inventoryFont,shown,drawDialogSprite},frame,scroll,first);
}
std::string XeenEventFlow::wizardEyeName() const {
    const auto names=_encounter && journey()?_encounter->journeySavePreimage().learnedNames:std::nullopt;
    return names?names->names[unsigned(XeenLearnedSpell::WizardEye)]:"Wizard Eye";
}
std::optional<MouseHint> XeenEventFlow::mouseHint(int x,int y,const IndexedFrame &shown,const InputContext &context) {
    if(!dialogText)return {};
    return xeenMouseHint(dosText().language(),_inventoryFont,dosText().keyboard().get(),enhancedControls(shown,context).get(),context,x,y);
}
}
