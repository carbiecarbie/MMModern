#include "app/XeenEventFlow.h"
#include "app/XeenEnhancedControls.h"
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
    auto screen=Screen::None;unsigned detail=0;double light=1;
    if(context.hideCursor) {}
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
    if(state.screen==screen && state.detail==detail && state.behind==behind && state.palette==shown.palette)return state.controls;
    const XeenControlArt art{dosText(),_inventoryFont,shown,drawDialogSprite};
    XeenControls controls;
    switch(screen) {
    case Screen::Strip:controls=xeenStripControls(art,detail&2,detail&1,light);break;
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
    case Screen::None:break;
    }
    if(behind) {
        auto strip=xeenStripControls(art,state.stoneDetail&2,false,light);
        if(controls)strip->pictures.insert(strip->pictures.end(),controls->pictures.begin(),controls->pictures.end());
        else controls=std::make_shared<EnhancedControls>();
        controls->pictures=std::move(strip->pictures);
    }
    state.screen=screen;state.detail=detail;state.behind=behind;state.palette=shown.palette;state.controls=std::move(controls);
    return state.controls;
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
