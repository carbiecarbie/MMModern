#pragma once
#include "XeenTrainingTestSupport.h"

// Prepared prerequisites shared with the original-data travel, Inn and
// ending tests. No win, payment or change to the roster is simulated here.
namespace checkpoint {
using namespace training_test;
inline XeenSaveSnapshot quiet(Inputs &in,XeenSaveSnapshot s) {
 const auto id=s.camera.mapId;const auto mon=XeenMonsterFormat::parse(*in.assets.readMonsterStatistics(xeenMapResources(id).monsterTable));
 const auto actors=XeenActorApproach::actorsFromResources(in.maps.loadObjects(in.assets,id),mon);
 auto &table=s.map(id).monsters;table=XeenSaveMonsterTable{std::uint16_t(actors.size()),{}};
 for(const auto &a:actors) {if(a.lifecycle==XeenActorLifecycle::Present)table->slots.push_back({-128,-128,XeenActorLifecycle::Defeated,XeenActorStatus::Physical,true,-1});else table->slots.push_back({a.x,a.y,a.lifecycle,a.status,false,-1});}
 s.headCache.reset();s.soundOptions={false,false,true,false};return s;
}
inline XeenSaveSnapshot at(Inputs &in,XeenSaveSnapshot s,const XeenCamera &camera) {
 s.camera=camera;s.darksideSong.reset();
 if(xeenMapResources(camera.mapId).music==XeenMapMusic::DarksideRandom)s.darksideSong=static_cast<std::uint8_t>(7*xeenMapMusicRow(in.maps.loadGeometryMap(in.assets,camera.mapId).geometry));
 return quiet(in,std::move(s));
}
inline XeenSaveSnapshot source(Inputs &in,unsigned town,unsigned day=8,unsigned minutes=600) {
    auto s=in.service(day);s.camera={town,town==49?14:24,town==28?5:town==30?16:13,XeenDirection::North};
    const auto actors=XeenActorApproach::actorsFromResources(in.maps.loadObjects(in.assets,town),in.statistics);
    auto &table=s.map(town).monsters;table.emplace(XeenSaveMonsterTable{std::uint16_t(actors.size()),{}});
    for(const auto &a:actors)table->slots.push_back({a.x,a.y,a.lifecycle,a.status,false,-1});
    s.journey->context->minutes=minutes;return s;
}
inline void travelToWin(XeenSaveSnapshot &party,const XeenSaveSnapshot &site,bool world) {
  party.camera=site.camera;
  if(const auto *map=site.find(site.camera.mapId))party.map(site.camera.mapId)=*map;
  party.headCache.reset();party.darksideSong=site.darksideSong;
  party.journey->context->effects[XeenPartyEffect::Levitate]=1;
  if(world) {
   for(unsigned award=61;award<=64;++award)party.characters[party.activeRosterIds.front()].awards[award]=1;
  } else party.questItems[78]=1;
}
}
