// The frozen save collection (AGENTS.md, "Save compatibility"). The files are
// written once and never regenerated: a build that cannot read one of them, or
// reads another value from it, would refuse or damage a player's save.
#include "XeenCheckpointSupport.h"
#include "XeenSha256.h"
#include "XeenTestInstallation.h"
#include "XeenTrainingTestSupport.h"
#include "games/xeen/CloudsMapComposer.h"
#include "platform/XeenSaveFile.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>

using namespace mmodern;
using save_test::Bytes;
using save_test::check;
namespace fs=std::filesystem;

namespace {
struct Entry {std::string hash,name;};

Bytes read(const fs::path &path) {
    std::ifstream in(path,std::ios::binary);
    if(!in)throw std::runtime_error("missing from the collection: "+path.filename().u8string());
    return {std::istreambuf_iterator<char>(in),{}};
}

// One "<sha256>  <file name>" per line; # starts a comment. The folder must hold
// exactly these saves, so a dropped, changed or unlisted file is noticed.
std::vector<Entry> manifest(const fs::path &list,const fs::path &folder) {
    std::ifstream in(list);if(!in)throw std::runtime_error("Cannot open the collection list");
    std::vector<Entry> entries;std::set<std::string> names;std::string line;
    while(std::getline(in,line)) {
        if(!line.empty() && line.back()=='\r')line.pop_back();
        if(line.empty() || line[0]=='#')continue;
        std::istringstream fields(line);Entry e;std::string rest;
        if(!(fields>>e.hash>>e.name) || (fields>>rest) || e.hash.size()!=64 || !names.insert(e.name).second)
            throw std::runtime_error("Malformed collection list: "+line);
        entries.push_back(e);
    }
    check(!entries.empty(),"The collection list is empty");
    if(!fs::is_directory(folder))throw std::runtime_error("The save collection folder does not exist (docs/development.md, Save collection)");
    for(const auto &file:fs::directory_iterator(folder))
        if(file.path().extension()==".mmsave" && !names.count(file.path().filename().u8string()))
            throw std::runtime_error("save not in the collection list: "+file.path().filename().u8string());
    return entries;
}

// Format 26 as 0.16.0 wrote it, kept apart from the production encoder. What any
// later reader takes from a v26 file must give that file back here, so a value
// dropped, swapped or converted wrongly is noticed in genuine saves too. Never
// change this layout; a new format gets its own function.
Bytes v26(const XeenSaveSnapshot &s) {
    Bytes out(20,0);
    const auto put=[&](std::uint64_t value,unsigned width){for(unsigned i=0;i<width;++i)out.push_back(std::uint8_t(value>>(8*i)));};
    const auto u8=[&](auto v){put(std::uint8_t(v),1);};const auto u16=[&](auto v){put(std::uint16_t(v),2);};
    const auto u32=[&](auto v){put(std::uint32_t(v),4);};
    const auto map=[&](XeenMapIdentity id){u8(id.side);u16(id.number);};
    const auto item=[&](const XeenItem &v){u8(v.material);u8(v.id);u8(v.state);u8(v.frame);};
    const auto dark=s.resources.darkside.value_or(XeenArchiveFingerprint{});
    put(s.resources.clouds.size,8);u32(s.resources.clouds.crc32);u8(bool(s.resources.darkside));put(dark.size,8);u32(dark.crc32);
    u8(s.insideInn);map(s.camera.mapId);u8(s.camera.x);u8(s.camera.y);u8(s.camera.direction);
    u8(s.activeRosterIds.size());for(auto id:s.activeRosterIds)u8(id);
    u8(30);
    for(const auto &c:s.characters) {
        u8(c.rosterId);const std::string name=c.name;u8(name.size());for(char byte:name)u8(byte);
        u8(XeenSex(c.sex));u8(XeenRace(c.race));u8(XeenCharacterClass(c.characterClass));
        for(const auto &a:{c.intellect,c.personality,c.endurance}){u32(int(a.permanent));u32(int(a.temporary));}
        u32(int(c.permanentLevel));u32(int(c.temporaryLevel));u32(int(c.temporaryAge));
        for(const auto v:c.skills)u8(v);
        u8(c.hasSpells);
        for(const auto *items:{&c.weapons,&c.armor,&c.accessories,&c.miscellaneous})for(const auto &v:*items)item(v);
        u16(c.currentHp);u16(c.currentSp);for(const auto v:c.conditions)u8(v);
        u16(c.birthYear);u8(c.quickOption);u8(c.currentSpell);u8(c.lloydMap);u8(c.lloydX);u8(c.lloydY);u8(c.lloydSide);
        u8(c.birthDay);u8(c.xeenSide);u8(c.townUnknown);u16(c.savedMaze);u8(c.adventuringSpell);u8(c.combatSpell);
    }
    for(auto v:s.questItems)u32(v);
    for(bool v:s.questFlags)u8(v);
    for(bool v:s.gameFlags)u8(v);
    u8(s.soundOptions.efx);u8(s.soundOptions.music);u8(s.soundOptions.text);u8(s.soundOptions.speech);
    for(const auto &c:s.characters)for(bool v:c.characterFlags)u8(v);
    u8(s.darksideSong?*s.darksideSong+1:0);
    const auto &j=s.journey.value();const auto &t=j.context.value();
    u8(3);u16(9);u16(14);u8(1); // Journey, schema 9, content 14.
    u8(0);u8(t.difficulty==XeenDifficulty::Adventurer?0:1);u16(t.ctr24);u16(t.day);u16(t.year);u16(t.minutes);
    for(const auto v:t.effects)u8(v);
    for(const auto v:t.lightAndResistances)u16(v);
    u8(t.rested);u8(t.newDay);u16(s.food);
    u8(30);
    for(const auto &r:j.supplements) {
        const auto &v=r.inputs;u8(r.owner);
        for(int n:{int(v.might.permanent),int(v.might.temporary),int(v.speed.permanent),int(v.speed.temporary),
            int(v.accuracy.permanent),int(v.accuracy.temporary),int(v.temporaryAc)})u32(n);
        u32(v.experience);u32(int(v.luck->permanent));u32(int(v.luck->temporary));
    }
    u8(j.random->algorithm);u32(j.random->state);put(j.random->count,8);
    u8(30);
    for(const auto &r:j.supplements) {
        const auto &v=*r.inputs.resistances;u8(r.owner);
        u8(v.coldPermanent);u8(v.coldTemporary);u8(v.electricalPermanent);u8(v.electricalTemporary);u8(v.firePermanent);
        u8(v.fireTemporary);u8(v.energyPermanent);u8(v.energyTemporary);u8(v.magicPermanent);u8(v.magicTemporary);
    }
    u32(j.purse->gold);u32(j.purse->gems);u32(j.playTimeSeconds);u8(j.cloudsCompleted);u8(j.darksideCompleted);u8(j.worldCompleted);
    for(bool v:j.worldFlags->values)u8(v);
    u8(30);
    for(unsigned n=0;n<30;++n){u8(n);for(const auto v:*s.characters[n].learnedSpells)u8(v);}
    u8(30);
    for(unsigned n=0;n<30;++n){const auto &v=*j.supplements[n].inputs.poisonResistance;u8(n);u8(int(v.permanent));u8(int(v.temporary));}
    u8(2);u8(4);u8(4);u8(9);
    for(const auto &side:j.serviceEconomy->wares.records)for(const auto &shop:side)for(const auto &category:shop)for(const auto &v:category)item(v);
    u32(j.serviceEconomy->bank.gold);u32(j.serviceEconomy->bank.gems);
    u8(30);
    for(unsigned n=0;n<30;++n){u8(n);for(const auto v:s.characters[n].awards)u8(v);}
    u16(s.maps.size());
    for(const auto &m:s.maps) {
        map(m.id);u8(bool(m.monsters));
        if(m.monsters) {
            u16(m.monsters->originalCount);u16(m.monsters->slots.size());
            for(const auto &a:m.monsters->slots) {
                u8(a.x);u8(a.y);u8(a.lifecycle);u8(a.status==XeenActorStatus::Physical?0:1);u8(a.accounted);u16(a.spawnedType);
            }
        }
        u16(m.objects.size());for(const auto &v:m.objects){u16(v.record);u8(v.x);u8(v.y);u8(v.flipped);u8(v.tableIndex);}
        u16(m.wallItems.size());for(const auto &v:m.wallItems){u16(v.record);u8(v.x);u8(v.y);}
        u16(m.cells.size());for(const auto &v:m.cells){u8(v.cell);u16(v.word);u8(v.attributes);u16(v.originalWord);u8(v.originalAttributes);}
        u16(m.events.size());for(const auto &v:m.events){u16(v.record);u8(v.opcode);}
        u8(bool(m.explored));if(m.explored)for(auto v:*m.explored)u8(v);
        u8(bool(m.tavernTips));if(m.tavernTips)u8(*m.tavernTips);
    }
    u8(bool(s.headCache));
    if(s.headCache) {
        map(s.headCache->mapId);unsigned count=0;for(const auto &v:s.headCache->overrides)count+=v.has_value();
        u16(count);for(unsigned i=0;i<256;++i)if(const auto &v=s.headCache->overrides[i]){u8(i);u8(v->left);u8(v->right);}
    }
    u8(s.name?s.name->size():0);if(s.name)for(char byte:*s.name)u8(byte);
    const Bytes magic{'M','M','M','S','A','V','E',0,26,0,std::uint8_t(s.camera.mapId.side),0};
    std::copy(magic.begin(),magic.end(),out.begin());save_test::fixIndependentEnvelope(out);
    return out;
}

// Every value read from the file, then what the title screen offers for it. An
// unnamed file is a developer save, which no slot shows.
XeenSaveSnapshot opened(const fs::path &path,const Bytes &bytes) {
    const auto saved=XeenSaveFormat::decode(bytes);
    check(bytes.at(8)==26 && bytes.at(9)==0,"no frozen layout for this format");
    check(v26(saved)==bytes,"a value was read differently from what the file holds");
    const auto slot=XeenSaveFile::inspectSlot(fs::absolute(path),saved.resources);
    check((slot.state==XeenSaveFile::Slot::State::Available)==bool(saved.name),"the title screen does not offer this save");
    if(slot.snapshot)save_test::sameSnapshot(saved,*slot.snapshot);
    return saved;
}

template<class Function> void each(const std::vector<Entry> &entries,const fs::path &folder,Function function) {
    unsigned failed=0;
    for(const auto &e:entries) {
        try {
            const auto bytes=read(folder/fs::u8path(e.name));
            if(test_hash::sha256(bytes)!=e.hash)throw std::runtime_error("the frozen file changed");
            function(e.name,opened(folder/fs::u8path(e.name),bytes),bytes);
        } catch(const std::exception &error) {++failed;std::cerr<<e.name<<": "<<error.what()<<'\n';}
    }
    if(failed)throw std::runtime_error(std::to_string(failed)+" of "+std::to_string(entries.size())+" saves of the collection failed");
    std::cout<<entries.size()<<" saves of the collection passed\n";
}

// Synthetic saves: no byte comes from the original game. Each function gives
// the values its file must still produce. A field added by a later format takes
// the value an older save must load with. If a shared helper changes, keep the
// old values here; never rewrite the file.
XeenSaveSnapshot minimal() {return save_test::currentWireSnapshot();}

// Clouds, with every optional part present and values at their limits.
XeenSaveSnapshot full() {
    auto s=save_test::sample();
    s.name="\x88\xa3\xe0\xa0 \xf1\xa6 1"; // Russian (cp866).
    s.food=65535;s.soundOptions.efx=false;s.soundOptions.speech=false;
    s.headCache=XeenHeadCache{s.camera.mapId,{}};
    for(unsigned i=0;i<256;i+=5)s.headCache->overrides[i]=XeenHeadIndicators{std::uint8_t(i),std::uint8_t(255-i)};
    for(unsigned n=0;n<30;++n) {
        auto &c=s.characters[n];
        for(unsigned award=0;award<128;++award)c.awards[award]=std::uint8_t(award==9?200+n:(award+n)%16);
        for(unsigned flag=0;flag<c.characterFlags.size();++flag)c.characterFlags[flag]=(flag+n)%7==3;
        for(unsigned spell=0;spell<c.learnedSpells->size();++spell)(*c.learnedSpells)[spell]=(spell+n)%4==1;
        c.lloydMap=std::uint8_t(n?n:23);c.lloydX=n;c.lloydY=31-n;c.lloydSide=n%2;
        c.birthDay=std::uint8_t(3*n);c.xeenSide=n%2;c.townUnknown=std::uint8_t(170+n);
        c.savedMaze=std::uint16_t(0xab00+n);c.adventuringSpell=std::uint8_t(n);c.combatSpell=std::uint8_t(200+n);
        auto &v=s.journey->supplements[n].inputs;
        v.might={int(n),255};v.speed={255-int(n),1};v.accuracy={7,int(n)};v.temporaryAc=int(100+n);v.experience=0xfffffff0u+n%16;
        v.luck={int(n),200};v.poisonResistance={int(n),201};
        auto &r=*v.resistances;r.coldPermanent=1+int(n);r.coldTemporary=2;r.electricalPermanent=3;r.electricalTemporary=4;
        r.firePermanent=5;r.fireTemporary=6;r.energyPermanent=7;r.energyTemporary=8;r.magicPermanent=9;r.magicTemporary=10+int(n);
    }
    auto &j=*s.journey;
    j.context->difficulty=XeenDifficulty::Warrior;j.context->day=99;j.context->year=65535;j.context->minutes=1439;
    j.random->state=0xdeadbeefu;j.random->count=0xfffffffffffffffeULL;
    j.purse->gold=0xfedcba98u;j.purse->gems=0xffffffffu;j.playTimeSeconds=0xfffffffeu;
    j.cloudsCompleted=true;
    for(unsigned i=0;i<XeenWorldFlags::kCount;++i)j.worldFlags->values[i]=i%6==1;
    j.context->ctr24=23;j.context->rested=true;
    for(unsigned i=0;i<9;++i)j.context->effects[i]=std::uint8_t(i==XeenPartyEffect::AutomapOn?1:11+i);
    for(unsigned i=0;i<6;++i)j.context->lightAndResistances[i]=std::uint16_t(0x101*(21+i));
    auto &map=s.map(23);
    map.monsters->originalCount=16; // The rest are spawned.
    for(unsigned i=0;i<map.monsters->slots.size();++i) {
        auto &a=map.monsters->slots[i];a.x=int(i);a.y=int(31-i);
        if(i>15){a.spawnedType=std::int16_t(40+i);a.status=XeenActorStatus::Unsupported;}
    }
    map.monsters->slots[2]={-128,-128,XeenActorLifecycle::Defeated,map.monsters->slots[2].status,true,-1};
    map.objects={{3,-128,-128,true,15},{7,-4,127,false,2}};map.wallItems={{0,-128,5},{9,12,-1}};
    map.cells={{0,0x1999,0x80,0x9999,0},{255,1,7,2,5}};map.events={{4,0},{65535,59}};
    map.explored.emplace();(*map.explored)[0]=1;(*map.explored)[31]=128;map.tavernTips=14;
    return s;
}

// Darkside map and song, one member, state on many maps of both sides.
XeenSaveSnapshot darkside() {
    auto s=save_test::sample();s.name="Name of twenty chars";
    s.camera={{XeenSide::Darkside,29},14,4,XeenDirection::South};s.darksideSong=41;s.activeRosterIds={23};
    s.soundOptions.music=false;s.journey->context->newDay=true;
    for(const auto side:{XeenSide::Clouds,XeenSide::Darkside})for(std::uint16_t n=1;n<=(side==XeenSide::Clouds?85:130);++n) {
        auto &map=s.map(XeenMapIdentity{side,n});map.explored.emplace();
        for(unsigned i=0;i<32;++i)(*map.explored)[i]=std::uint8_t(n*7+i*13);
        if(n%11==0)map.tavernTips=std::uint8_t(n);
        if(n%17==0)map.monsters=save_test::monsterTable(n%30);
    }
    s.journey->darksideCompleted=true;
    return s;
}

// Saved inside the Inn with nobody in the party.
XeenSaveSnapshot inn() {
    auto s=save_test::currentWireSnapshot();s.name="Inn";
    s.camera={28,18,4,XeenDirection::West};s.insideInn=true;s.activeRosterIds.clear();
    s.soundOptions.text=true;s.journey->worldCompleted=true;
    return s;
}

const std::map<std::string,XeenSaveSnapshot (*)()> synthetic{
    {"v26-minimal.mmsave",minimal},{"v26-full.mmsave",full},{"v26-darkside.mmsave",darkside},{"v26-inn.mmsave",inn}};

void frozen(const fs::path &folder) {
    const auto entries=manifest(folder/"synthetic.txt",folder);
    check(entries.size()==synthetic.size(),"The collection list and the expected values differ");
    each(entries,folder,[](const std::string &name,const XeenSaveSnapshot &saved,const Bytes &) {
        const auto expected=synthetic.find(name);
        if(expected==synthetic.end())throw std::runtime_error("no expected values");
        save_test::sameSnapshot(expected->second(),saved);
        // Saving it again, in the current format, keeps everything.
        save_test::sameSnapshot(saved,XeenSaveFormat::decode(XeenSaveFormat::encode(saved)));
    });
}

// Genuine saves of the original data: the whole startup restore, the first
// picture and a new save. They hold original data, so they stay outside Git.
void restored(const fs::path &data,const fs::path &folder,const fs::path &list) {
    const auto installation=xeenTestInstallationDetector().detect(data);
    check(bool(installation),"Original-data installation not found");
    training_test::Inputs in(*installation);
    each(manifest(list,folder),folder,[&](const std::string &,const XeenSaveSnapshot &saved,const Bytes &bytes) {
        XeenPartyState party;XeenCamera camera;XeenGameFlags flags;XeenWorld world(in.mapLoader(),in.objectLoader());
        XeenSaveState::restoreBeforeGameplay(saved,in.resources(),party,camera,flags,world,
            [&](auto &w,const auto &p,const auto &c,const auto &) {
                in.assets.loadPalette("mm4.pal",xeenMapResources(c.mapId).ambient);
                in.assets.loadRawFramebuffer("back.raw",xeenMapResources(c.mapId).ambient);
                bool animated=false;
                check(CloudsMapComposer().compose(in.assets,w,p,c,{p.encounterContext->year},nullptr,0,&animated,XeenMonsterAppearance{0}).isValid(),
                    "invalid first picture");
            });
        XeenEncounterFlow session(in.programState,world,party,camera,flags,[]{return 0;},XeenJourneyRestoreTag{});
        check(session.prepareJourneyFrame(session.ticket(),[]{}) && session.presentJourney(session.ticket()),"no first picture");
        auto again=XeenSaveState::capture(in.signature,party,camera,flags,world);
        again.name=saved.name; // Kept by the save slot, not by the game state.
        check(v26(again)==bytes,"the loaded game holds another value");
        save_test::sameSnapshot(saved,XeenSaveFormat::decode(XeenSaveFormat::encode(again)));
    });
}

// Writes the missing synthetic saves of the format this build writes. It cannot
// stand in for a lost file of an older format: restore that one from Git.
void write(const fs::path &folder) {
    const auto current="v"+std::to_string(XeenSaveFormat::kJourneyVersion)+"-";
    for(const auto &[name,make]:synthetic) {
        if(name.rfind(current,0)!=0)continue;
        const auto path=folder/name;if(fs::exists(path))continue;
        const auto bytes=XeenSaveFormat::encode(make());
        std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char *>(bytes.data()),std::streamsize(bytes.size()));
        if(!out.flush())throw std::runtime_error("Cannot write "+name);
        std::cout<<test_hash::sha256(bytes)<<"  "<<name<<'\n';
    }
}
}

int main(int argc,char **argv) {
    try {
        const std::vector<std::string> args(argv+1,argv+argc);
        if(args.size()==2 && args[0]=="--synthetic")frozen(fs::u8path(args[1]));
        else if(args.size()==4 && args[0]=="--original")restored(fs::u8path(args[1]),fs::u8path(args[2]),fs::u8path(args[3]));
        else if(args.size()==2 && args[0]=="--write")write(fs::u8path(args[1]));
        else throw std::runtime_error("usage: mmodern_save_collection_tests --synthetic FOLDER | --original GAME FOLDER LIST | --write FOLDER");
        return 0;
    } catch(const std::exception &error) {std::cerr<<error.what()<<'\n';return 1;}
}
