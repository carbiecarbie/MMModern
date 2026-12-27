#include "app/XeenEventFlow.h"
#include "games/xeen/CloudsUiComposer.h"
#include "games/xeen/XeenEnhancedItems.h"
#include <algorithm>
namespace mmodern {
// M124 Enhanced damage numbers (dev-enhanced; see docs/scummvm-differences.md).
// This only reads. What is not wanted is forgotten, so that a switch to the
// Enhanced interface shows nothing that happened before it.
DamageNumberViews XeenEventFlow::damageNumberViews(bool wanted) const {
    const auto numbers=_world.scenePresentation().damageNumbers().take();
    DamageNumberViews views;
    if(!wanted)return views;
    views.place=std::uint64_t(_camera.mapId.number)<<32|std::uint64_t(XeenSide(_camera.mapId.side))<<31|
        std::uint64_t(std::uint8_t(_camera.x))<<16|std::uint64_t(std::uint8_t(_camera.y))<<8|std::uint64_t(_camera.direction);
    if((_pending || (_encounter && _encounter->monsterReward())) && !inventoryOpen() && !_summary) {
        const auto covered=_presenter.covered();
        views.sceneClear=!covered.scene;views.portraitsClear=!covered.portraits;
    }
    for(unsigned index=0;index<_party.party.size();++index)if(const auto member=dialogMember(index)) {
        const auto [x,y]=CloudsUiComposer::portraitPosition(index);
        views.portraits.push_back({_party.party.activeRosterIds()[*member],x+16,y+1});
    }
    for(const auto &number:numbers) {
        DamageNumberView view;view.portrait=!number.monster;
        view.image=xeenDamageNumberImage(_inventoryFont,number.amount,view.portrait);
        if(number.monster) {
            const auto &id=*number.monster;
            view.victim=std::uint64_t{1}<<63|std::uint64_t(XeenSide(id.mapId.side))<<62|std::uint64_t(id.mapId.number)<<32|std::uint64_t(id.recordIndex);
            // Just above what the scene shows of the monster, or the middle of
            // the scene for one it did not draw.
            const auto bounds=number.drawn && monsterBounds?monsterBounds(*number.drawn):std::nullopt;
            const int middle=bounds?((*bounds)[0]+(*bounds)[2])/2:116,top=bounds?(*bounds)[1]:74;
            view.x=std::clamp(middle-view.image.width/2,8,224-view.image.width);
            view.y=std::clamp(top-view.image.height,8,140-view.image.height);
        } else {
            view.victim=number.owner; // The window puts it over its portrait.
        }
        views.added.push_back(std::move(view));
    }
    return views;
}
}
