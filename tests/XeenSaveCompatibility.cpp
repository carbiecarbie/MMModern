// Private original-data audit. One process per title Load. No save fixtures
// travel with this executable. See tools/save_compatibility.py for transport.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "XeenJourneyDriver.h"
#include "XeenTestInstallation.h"
#include "XeenCheckpointSupport.h"
#include "platform/XeenWonStore.h"
#include "games/xeen/XeenDialogView.h"
#include "tools/XeenTestSave.h"
#include <set>

namespace {
using File = XeenSaveFile;
using Format = XeenSaveFormat;
using Bytes = std::vector<std::uint8_t>;
using child_test::require;
const XeenMapIdentity castleview{XeenSide::Darkside,29};
const XeenMapIdentity tower{XeenSide::Darkside,113};
const XeenMapIdentity ellinger{XeenSide::Darkside,56};
std::string scenario, phase;
fs::path slots;
unsigned selected = 0;
const char *copyName = "Continue";
std::ofstream observations;
std::optional<GameInstallation> game;
bool titleRejected=false;
unsigned attempts=0;
Bytes frozen;
bool producing() {return phase=="produce" || phase=="forced-retry";}

Bytes bytes(const fs::path &file) {
    std::ifstream in(file, std::ios::binary);
    if(!in) throw std::runtime_error("cannot read " + file.u8string());
    return {std::istreambuf_iterator<char>(in), {}};
}
fs::path path(unsigned slot) { return File::slotPath(slots,slot); }

void rawRestore(const XeenSaveSnapshot &s, const XeenGameplayServices &services) {
    XeenWorld world(services.maps,services.objects);
    XeenProgramState program{XeenWallClock::fixed(0)};
    XeenPartyState party;
    XeenCamera camera;
    XeenGameFlags flags;
    unsigned calls=0;
    auto resources=services.resources;
    resources.loadRegionalText=services.texts;
    XeenSaveState::restoreBeforeGameplay(s,resources,party,camera,flags,world,
        [&](auto &w,const auto &p,const auto &c,const auto &) {
            ++calls;
            require(!XeenSaveState::canCapture(p,c,w),"capture admitted during preflight");
        });
    // Restore resets wake state, then activates the arrival view even before
    // the first presentation. A visible Vertigo slime is already awake.
    const auto &actors=world.sessionState().regionalActors(camera.mapId);
    const auto view=world.sessionState().mapState(camera.mapId)->outdoors
        ? XeenActorApproach::classify(actors,camera)
        : XeenIndoorScene().classifyActors(world,camera,actors);
    for(const auto &actor:actors) {
        if(actor.lifecycle==XeenActorLifecycle::Present)
            if(actor.activated!=view.activation.at(actor.id.recordIndex) || !actor.statistics || actor.hp!=actor.statistics->baseHp())
                throw std::runtime_error("actor "+std::to_string(actor.id.recordIndex)+" awake="+
                    std::to_string(actor.activated)+" hp="+std::to_string(actor.hp)+" expected="+
                    std::to_string(actor.statistics?actor.statistics->baseHp():0));
    }
    require(!world.treasureStaging().value().pending(),"treasure carried across Load");
    XeenEncounterFlow owner(program,world,party,camera,flags,[]{return 0;},XeenJourneyRestoreTag{});
    require(calls==1 && owner.prepareJourneyFrame(owner.ticket(),[]{}) && owner.presentJourney(owner.ticket()),
        "raw publication failed");
    auto actual=XeenSaveState::capture(services.resources.signature,party,camera,flags,world);
    actual.name=s.name;
    if(Format::encode(actual)!=bytes(path(selected))) throw std::runtime_error("raw: "+difference(s,actual));
    observations<<"raw "<<test_hash::sha256(Format::encode(actual))<<'\n';
}

bool win() { return scenario=="clouds" || scenario=="darkside" || scenario=="world"; }
const XeenCamera door{28,18,4,Direction::West};
const XeenCamera alamarExit{castleview,25,21,Direction::North};
const XeenCamera towerEntry{tower,7,4,Direction::North};

XeenSaveSnapshot prepare(const GameInstallation &installation,const fs::path &prior) {
    training_test::Inputs in(installation);
    auto preset=[&](const char *label) {
        const auto file=run.base/"preset.mmsave";
        developer::generateTestSave(installation,label,file);
        auto s=File::read(file);
        s.soundOptions.efx=s.soundOptions.music=false;
        return s;
    };
    XeenSaveSnapshot s;
    if(scenario=="inn") {
        s=checkpoint::source(in,28);
        // Supply a lodged, inactive third face. Delete it through the menu.
        s.characters[2]=s.characters[6];s.characters[2].rosterId=2;s.characters[2].savedMaze=28;
        s.journey->supplements[2].inputs=s.journey->supplements[6].inputs;
    } else if(scenario=="ellinger") {
        s=checkpoint::at(in,preset("m101-castleview"),{ellinger,4,8,Direction::West});
        s.questItems[84]=12;
    } else if(scenario=="mixed") {
        // Park monsters on both sides. Keep original geometry and entrance scripts.
        s=checkpoint::at(in,preset("m101-castleview"),towerEntry);
        const auto script=in.events.load(7);
        const auto gate=std::find_if(script.records.begin(),script.records.end(),[](const auto &e) {
            return e.opcode==17 && e.line==0 && e.parameters==Bytes{8};
        });
        require(gate!=script.records.end(),"missing Clouds tower entrance");
        s=checkpoint::at(in,s,{7,gate->x,gate->y,gate->direction<4?Direction(gate->direction):Direction::North});
        s.questItems[46]=1;
        s.journey->context->lightAndResistances[0]=200;
    } else if(scenario=="clouds") {
        s=preset("m92-sixth-mirror");s.journey->playTimeSeconds=62545;
    } else {
        require(win(),"unknown checkpoint");
        const bool world=scenario=="world";
        s=File::read(prior);
        require(s.journey->cloudsCompleted && s.journey->darksideCompleted==world &&
            !s.journey->worldCompleted && s.questItems[8]==1 && s.questItems[53]==unsigned(world),"missing prior win");
        checkpoint::travelToWin(s,preset(world?"m106-world":"m106-alamar"),world);
    }
    s.name=scenario;
    return s;
}
struct Restart : Journey {
    void observe(const char *step) {
        const auto s=snapshot();
        File::write(run.base/(std::string(step)+".mmsave"),s);
        observations<<step<<" "<<run.tick<<" "<<location(s.camera)<<" "<<s.journey->playTimeSeconds
            <<" "<<s.journey->context->minutes<<" "<<s.journey->random->count<<" "
            <<test_hash::sha256(Format::encode(s))<<" "<<test_hash::sha256(visible.pixels)<<'\n';
    }
    void saveAs() {
        auto expected=snapshot();
        send("Tab",ControlPanelAction{});
        key('a');key('2');key(InputKey::Enter);
        check(context().dialog && context().dialog->textEntry,"no Save As name prompt");
        send("Name",TextInputAction{copyName});
        expected.name=copyName;
        expected.journey->playTimeSeconds=services.program.playTime(party.playTimeSeconds);
        key(InputKey::Enter);
        same(expected,File::read(path(1)));
        key(InputKey::Enter);
        key(InputKey::Escape); // Leave the Save As chooser, then the panel.
        key(InputKey::Escape);
        ordinary();
        fs::copy_file(path(1),run.base/"saved.mmsave");
    }

    void settle(bool yes=false) {
        for(unsigned n=0;n<40;++n) {
            ready();
            if(!context().dialog){ordinary();return;}
            const auto dialog=context().dialog;
            if(dialog->anyKey)key(InputKey::Enter);
            else if(yes && dialog->key('y'))key('y');
            else check(false,"unexpected question");
        }
        check(false,"too many dialogue pages");
    }
    void pay(unsigned remaining) {
        send("Ellinger",InteractionAction{});
        settle(true);
        const auto s=snapshot();
        const XeenGameFlags bank(s.gameFlags);
        check(s.questItems[84]==remaining && bank.isSet(XeenSide::Darkside,114) &&
            bank.isSet(XeenSide::Darkside,168)==(remaining<=7) &&
            bank.isSet(XeenSide::Darkside,153)==(remaining==2) && !bank.isSet(XeenSide::Darkside,154) &&
            party.questFlags.isSet(XeenSide::Darkside,23),"wrong Energy Disk payment");
    }
    void exitTower() {
        turn(NavigationAction::TurnRight);turn(NavigationAction::TurnRight);
        send("Exit",InteractionAction{});settle(true);
        at({7,11,0,Direction::South});
        check(party.questItems.at(46)==1,"lost tower key");
    }
    void winEvent() {
        if(scenario=="darkside") {
            turn(NavigationAction::TurnLeft);
            send("Face Alamar",NavigationAction::TurnLeft);
        } else if(scenario=="world") {
            send("Altar",NavigationAction::MoveForward);ordinary();
            send("Invoke altar",InteractionAction{});
        }
        else send("Mirror",InteractionAction{});
        for(unsigned n=0;n<3000 && !handler.finished();++n) {
            ++run.tick;
            handler.beginCycle(++cycle);
            if(auto next=idle()) {visible=*next;if(!handler.finished())present();}
            if(handler.finished())break;
            const auto input=context();
            if(!input.readyForAction)continue;
            if(input.dialog && input.dialog->anyKey)key(InputKey::Enter);
        }
        check(handler.finished() && flow.endingScore(),"winning Event did not finish");
    }
    void waitKey(unsigned code) {
        for(unsigned n=0;n<900;++n) {
            if(context().readyForAction && context().dialog && context().dialog->key(code) && !context().dialog->anyKey)return;
            ++run.tick;
            handler.beginCycle(++cycle);
            if(auto next=idle()){visible=*next;present();}
        }
        check(false,"no menu key "+std::to_string(code));
    }
    void produce(const XeenSaveSnapshot &before) {
        present();ready();
        if(scenario=="inn") {
            if(!context().dialog) {send("Tavern",InteractionAction{});ready();}
            waitKey('s');key('s');waitKey('d');
            const auto signedIn=File::read(slot);
            check(flow.innOpen() && signedIn.insideInn && !signedIn.activeRosterIds.empty() &&
                signedIn.journey->context->day==before.journey->context->day+1,"Sign In did not save exactly one day");
            key('d');key('3');key('y');waitKey('x');
            const auto after=File::read(slot);
            check(after.insideInn && after.activeRosterIds==before.activeRosterIds &&
                !signedIn.characters[2].name.empty() && after.characters[2].name.empty() &&
                signedIn.journey->context==after.journey->context && signedIn.journey->random==after.journey->random &&
                signedIn.journey->purse==after.journey->purse,"Delete changed more than the lodged face");
        } else {
            ordinary();
            if(win())winEvent();
            else {
                if(scenario=="ellinger"){pay(12);pay(7);}
                else {
                    send("Keyed entrance",InteractionAction{});settle();at(towerEntry);
                    check(party.questItems.at(46)==1,"key consumed");
                }
                auto expected=snapshot();
                expected.journey->playTimeSeconds=services.program.playTime(party.playTimeSeconds);
                send("Tab",ControlPanelAction{});key('s');
                same(expected,File::read(slot));
                key(InputKey::Enter);key(InputKey::Escape);ordinary();
            }
        }
        const auto saved=File::read(slot);
        check(saved.name==before.name && bytes(slot)!=Format::encode(before),"missing named checkpoint");
        if(win()) {
            const bool dark=scenario=="darkside",worldWin=scenario=="world";
            check(saved.journey->cloudsCompleted && saved.journey->darksideCompleted==(dark || worldWin) &&
                saved.journey->worldCompleted==worldWin && saved.questItems[8]==1 &&
                saved.questItems[53]==unsigned(dark || worldWin) && !saved.questItems[78],"lost completion or item");
            rewards(before,saved,dark);
        }
        fs::copy_file(slot,run.base/"checkpoint.mmsave");
        if(scenario=="ellinger" || scenario=="mixed") {
            if(scenario=="ellinger")pay(2);else exitTower();
            observe("continuous");
        }
        run.finished=true;
    }
    void rewards(const XeenSaveSnapshot &a,const XeenSaveSnapshot &b,bool alamar=false) {
        check(a.activeRosterIds==b.activeRosterIds,"party order changed");
        for(unsigned id=0;id<a.characters.size();++id) {
            const bool earned=alamar && std::find(a.activeRosterIds.begin(),a.activeRosterIds.end(),id)!=a.activeRosterIds.end();
            auto awards=a.characters[id].awards;
            if(earned)awards[75]=1;
            check(b.characters[id].awards==awards && b.journey->supplements[id].inputs.experience==
                a.journey->supplements[id].inputs.experience+(earned?5000000u:0u),"wrong XP or award");
        }
    }
    void recover() {
        present();ordinary();
        const auto before=snapshot();
        const auto bad=bytes(path(2));
        send("Tab",ControlPanelAction{});
        key('l');key('3');key(InputKey::Enter);
        const auto notice=[&](const std::string &message) {
            check(context().dialog && context().dialog->anyKey &&
                drawXeenErrorScroll(visible,services.font,message).pixels==visible.pixels,
                "wrong refusal: "+message);
            key(InputKey::Enter);
        };
        notice("Cannot load save. See the log.");
        key(InputKey::Escape);key(InputKey::Escape);ordinary();
        same(before,snapshot());
        turn(NavigationAction::TurnRight);
        const auto after=snapshot();
        send("Tab",ControlPanelAction{});
        key('s');notice(std::string(flow.dosText().scalar("SAVE_AS_SPACE")));
        same(before,File::read(slot));
        key('s');notice("Publish save file: injected failure");
        same(after,File::read(slot));
        key('s');key(InputKey::Enter);key(InputKey::Escape);ordinary();
        check(attempts==3 && titleRejected && bytes(path(2))==bad,"bad candidate published or retry missing");
        same(after,snapshot());same(after,File::read(slot));

        // The chooser opened successfully, but the directory disappears
        // before both the write and the subsequent refresh of all ten slots.
        const auto choose=[&] {
            key('a');key('2');key(InputKey::Enter);
            send("Name",TextInputAction{copyName});
        };
        send("Tab",ControlPanelAction{});choose();
        const auto parked=run.base/"offline";
        fs::rename(slots,parked);
        key(InputKey::Enter);
        check(context().dialog && context().dialog->anyKey && !fs::exists(slots),"missing Save As failure");
        fs::rename(parked,slots);
        check(!fs::exists(path(1)) && bytes(path(2))==bad,"failed Save As wrote a slot");
        key(InputKey::Enter);key(InputKey::Escape);
        choose();key(InputKey::Enter);
        auto retry=after;retry.name=copyName;
        same(retry,File::read(path(1)));
        key(InputKey::Enter);key(InputKey::Escape);key(InputKey::Escape);ordinary();
        same(after,File::read(slot));
        run.finished=true;
    }
    void restart() {
        present();
        const auto saved=File::read(slot);
        check(!services.program.cloudsWon && !services.program.darksideWon && !services.program.worldWon,
            "party wins leaked into title settings");
        if(saved.insideInn) {
            check(scenario=="inn" && phase=="read" && flow.innOpen(),"expected Inn menu");
            waitKey('x');
            check(context().dialog && context().dialog->key('x') && party.insideInn &&
                *party.encounterContext==*saved.journey->context && party.purse==saved.journey->purse &&
                world.sessionState().journeyRandom()==saved.journey->random && party.roster.at(2).name.empty(),
                "Inn Load repeated Sign In or restored the deleted face");
            observations<<"menu "<<run.tick<<" "<<test_hash::sha256(visible.pixels)<<'\n';
            key('x');settle();at(door);
            const auto exit=File::read(slot);
            check(!exit.insideInn && xeen_state::sameCamera(exit.camera,door) &&
                exit.journey->context==saved.journey->context && exit.journey->random==saved.journey->random &&
                exit.journey->purse==saved.journey->purse && !exit.activeRosterIds.empty(),"Inn Exit cost or door");
            auto expected=saved;
            expected.insideInn=false;
            expected.journey->playTimeSeconds=party.playTimeSeconds;
            same(expected,exit);
            fs::copy_file(slot,run.base/"exit.mmsave");
            check(!flow.innOpen() && !party.insideInn && !party.party.activeRosterIds().empty(),"no Inn return pass");
            observe("action");
            saveAs();run.finished=true;return;
        }
        observe("frame");
        auto expected=saved;
        if(phase=="read" && (scenario=="clouds" || scenario=="darkside")) {
            XeenWorld geometry(services.maps,services.objects);
            const auto physical=geometry.sampleCell(camera->mapId,camera->x,camera->y);
            check(bool(physical),"arrival cell");
            auto &bits=expected.map(physical->mapId).explored;
            if(!bits)bits.emplace();
            unsigned index=physical->y*16+physical->x;
            bits->at(index/8)|=1u<<(index%8);
        }
        same(expected,snapshot());
        settle();
        observe("entry");
        if(phase=="read" && scenario=="darkside") {
            at(alamarExit);
            ++expected.questItems[52];
            auto &table=expected.map(castleview).monsters;
            const auto actors=XeenActorApproach::actorsFromResources(services.objects(castleview),
                services.resources.monsterStatistics(xeenMapResources(castleview).monsterTable));
            table=XeenSaveMonsterTable{std::uint16_t(actors.size()),{}};
            for(const auto &a:actors)table->slots.push_back({a.x,a.y,a.lifecycle,a.status,false,-1});
            XeenCombatRandom rng(*expected.journey->random);
            // Two voiced frames before the scripted acknowledgements.
            for(unsigned i=0;i<2;++i)require(rng.draw(0,3).has_value(),"NPC animation draw");
            expected.journey->random=rng.continuation();
            for(unsigned n=932;n<=935;++n)expected.map(castleview).events.push_back({std::uint16_t(n),0});
        }
        same(expected,snapshot());
        if(phase=="resume") {
            turn(NavigationAction::TurnLeft);
        } else if(scenario=="ellinger") {
            at({ellinger,4,8,Direction::West});
            check(party.questItems.at(84)==7 && flags.isSet(XeenSide::Darkside,168) &&
                !flags.isSet(XeenSide::Darkside,153),"lost first payment");
            pay(2);
        } else if(scenario=="mixed") {
            at(towerEntry);
            exitTower();
        } else if(win()) {
            send("Forward",NavigationAction::MoveForward);settle();
            at(scenario=="clouds"?XeenCamera{28,17,4,Direction::West}:scenario=="world"?
                XeenCamera{8,11,15,Direction::North}:XeenCamera{castleview,25,22,Direction::North});
        } else {
            at({28,17,4,Direction::West});
            turn(NavigationAction::TurnRight);
            at({28,17,4,Direction::North});
        }
        observe("action");
        const auto after=snapshot();
        if(win()) {
            rewards(saved,after);
            check(after.questItems==expected.questItems && after.journey->cloudsCompleted &&
                after.journey->darksideCompleted==saved.journey->darksideCompleted &&
                after.journey->worldCompleted==saved.journey->worldCompleted,"lost ending progress");
        }
        if(phase!="resume")saveAs();
        run.finished=true;
    }
};
}

extern "C" bool title(const SdlWindow *, const IndexedFrame &first, const std::string &, const Handler &handler,
        const std::function<bool()> &, const Idle &idle, const std::function<std::string()> &) {
    Driver d{handler,idle,first};
    d.present();d.ready();
    if(phase=="panel" && titleRejected) {
        d.check(d.context().dialog && d.context().dialog->anyKey,"no title refusal");
        d.key(InputKey::Enter);
    } else {
        d.key(InputKey::Escape);d.key('l');
        if(phase=="panel") {
            d.key('3');d.key(InputKey::Enter);
            d.check(handler.finished(),"invalid title candidate was not tried");
            return true;
        }
    }
    d.key('1'+selected);d.key(InputKey::Enter);
    d.check(handler.finished(),"title Load failed");
    return true;
}

extern "C" int campaign(const Application *app, const XeenGameplayServices &original, XeenCamera start,
        const std::optional<fs::path> &target, bool resume, XeenEncounterEntry entry, std::optional<std::uint32_t> seed) {
    if(phase=="panel" && !titleRejected) {
        require(resume && original.initialSlot==2 && original.restoreSnapshot,"bad title test selection");
        auto invalid=original;
        bool published=false;
        invalid.observeGameplay=[&](auto &...){published=true;};
        const auto result=play(app,invalid,start,target,resume,entry,seed);
        require(!published && result==3,"invalid title candidate published");
        titleRejected=true;
        return result;
    }
    require(resume && target && *target==path(selected) && original.initialSlot==selected &&
        original.restoreSnapshot && original.saveName==original.restoreSnapshot->name,"wrong title entry");
    rawRestore(*original.restoreSnapshot,original);
    auto services=original;
    const XeenCamera *camera=nullptr;
    const XeenPartyState *party=nullptr;
    const XeenGameFlags *flags=nullptr;
    const XeenWorld *world=nullptr;
    const XeenEventFlow *flow=nullptr;
    // Monster animation starts at a random phase, independent of the saved
    // Journey RNG. Control only that cosmetic cursor before the first draw of
    // the scratch and live worlds. Preserve lighting, object flips and frames.
    std::set<const XeenWorld *> seeded;
    const auto compose=[&](const auto &draw,XeenWorld &scene,const auto &...args) {
        if(seeded.insert(&scene).second)
            scene.scenePresentation().copySpawnRandom(XeenScenePresentation(1));
        return draw(scene,args...);
    };
    services.compose=[&](auto &w,const auto &...args){return compose(original.compose,w,args...);};
    services.composeEncounter=[&](auto &w,const auto &...args){return compose(original.composeEncounter,w,args...);};
    services.configureFlow=[&](auto &live,const auto &position) {
        original.configureFlow(live,position);
        flow=&live;
    };
    services.observeGameplay=[&](const auto &w,auto &,const auto &p,const auto &c,const auto &f) {
        world=&w;party=&p;camera=&c;flags=&f;
    };
    if(phase=="panel" || phase=="forced-retry") {
        services.writeManaged=[&](unsigned index,const auto &s,const auto &check) {
            if(index==1 && phase=="panel") {
                original.writeManaged(index,s,check);
                return;
            }
            ++attempts;
            require(index==0 && attempts<=3,"unexpected retry destination");
            if(attempts==1)frozen=Format::encode(s);
            require(Format::encode(s)==frozen,"retry changed time, draws or rewards");
            if(attempts==3) {
                original.writeManaged(index,s,check);
                return;
            }
            const auto old=bytes(path(0));
            bool injected=false;
            try {
                File::writeSlot(slots,index,s,*game,fs::path(__FILE__).parent_path().parent_path(),[&](File::Operation op) {
                    if(attempts==1 && op==File::Operation::Flush) {
                        injected=true;
#ifdef _WIN32
                        throw std::runtime_error("Flush save file failed (Windows error 112)");
#else
                        throw std::runtime_error("Flush save file failed (POSIX error 28)");
#endif
                    }
                    if(attempts==2 && op==File::Operation::Publish)injected=true;
                    return injected && op==File::Operation::Publish;
                },check);
            } catch(...) {
                require(injected && bytes(path(0))==(attempts==1?old:frozen),"wrong failure boundary");
                throw;
            }
            throw std::runtime_error("write fault not exercised");
        };
    }
    services.show=[&](const IndexedFrame &first,const Handler &handler,const auto &,const Idle &idle,const auto &) {
        require(camera && party && flags && world && flow,"missing gameplay owners");
        Restart trip{{{handler,idle,first,camera},*flow,*party,*world,*flags,services,*target}};
        if(producing())trip.produce(*original.restoreSnapshot);
        else if(phase=="panel")trip.recover();
        else trip.restart();
        if(!handler.finished())handler.closed();
        return true;
    };
    const auto result=play(app,services,start,target,resume,entry,seed);
    // End the test after the game's successful forced write, before the movie.
    if(producing() && win() && !result) {
        using Kind=XeenSessionOutcome::Kind;
        require(services.outcome && services.outcome->kind==(scenario=="clouds"?Kind::CloudsEnding:
            scenario=="darkside"?Kind::DarksideEnding:Kind::WorldEnding),"unexpected movie");
        services.outcome->kind=Kind::Exit;
    }
    return result;
}

// Also run the local half without any imported files, from original data.
void localCheck(char **argv) {
    const auto root=child_test::freshDirectory(fs::temp_directory_path()/"mmodern-compat");
#ifndef _WIN32
    fs::permissions(root,fs::perms::owner_all);
#endif
    const auto exe=fs::absolute(argv[0]);
    const auto invoke=[&](std::string label,std::string step,const fs::path &source) {
        const auto dest=root/(label+"-"+step);
        auto log=dest;log+=".log";
        const auto result=child_test::launch(exe,{argv[2],argv[3],label,step,source.u8string(),dest.u8string()},
            log,false,false,300000,false,false);
        if(result.exit!=0)throw std::runtime_error(log.u8string()+": "+result.output.substr(
            result.output.size()>1200?result.output.size()-1200:0));
        return dest;
    };
    fs::path previous="-";
    for(const std::string label:{"ellinger","mixed","inn","clouds","darkside","world"}) {
        const auto made=invoke(label,"produce",previous);
        const auto loaded=invoke(label,"read",made/"checkpoint.mmsave");
        invoke(label,"resume",loaded/"saved.mmsave");
        if(label=="ellinger" || label=="mixed")
            require(bytes(made/"continuous.mmsave")==bytes(loaded/"action.mmsave"),"different continuation");
        if(label=="ellinger")invoke(label,"panel",made/"checkpoint.mmsave");
        if(label=="clouds")invoke(label,"forced-retry","-");
        previous=loaded/"action.mmsave";
    }
    child_test::removePassedRun(root);
}

int main(int argc,char **argv) try {
    if(argc==4 && std::string(argv[1])=="--self-test"){localCheck(argv);return 0;}
    require(argc==7,"usage: save-compatibility GAME DUMP CASE PHASE INPUT NEW_DIRECTORY");
    run.dump=fs::absolute(argv[2]);
    scenario=argv[3];phase=argv[4];
    require((win() || scenario=="history" || scenario=="inn" || scenario=="mixed" || scenario=="ellinger") &&
        (phase=="read" || phase=="resume" || (phase=="produce" && scenario!="history") ||
         (phase=="forced-retry" && scenario=="clouds") || (phase=="panel" && scenario=="ellinger")),"unknown case or phase");
    auto input=fs::absolute(argv[5]);
    run.base=fs::absolute(argv[6]);
    require(fs::create_directory(run.base),"expected a new private directory");
#ifndef _WIN32
    fs::permissions(run.base,fs::perms::owner_all);
    require(portable_test::environment("XDG_DATA_HOME",run.base),"XDG isolation failed");
#endif
    const auto player=run.base/"MMModern";
    require(portable_test::environment("MMODERN_PLAYER_DIR",player) &&
        portable_test::environment("MMODERN_LOG_FILE",player/"mmodern.log") &&
        portable_test::environment("MMODERN_SETTINGS_FILE",player/"settings.ini"),"player isolation failed");
    game=xeenTestInstallationDetector().detect(argv[1]);
    const auto &installation=game;
    require(bool(installation),"missing original installation");
    slots=directory(*installation,fs::path(__FILE__).parent_path().parent_path(),run.base);
    const auto signature=File::fingerprint(*installation);
    selected=phase=="resume"?1:0;
    if(producing()) {
        auto s=prepare(*installation,input);
        File::writeSlot(slots,0,s,*installation,fs::path(__FILE__).parent_path().parent_path());
        input=run.base/"before.mmsave";
        fs::copy_file(path(0),input);
    } else fs::copy_file(input,path(selected));
    const auto prior=bytes(input);
    auto info=File::inspectSlot(path(selected),signature);
    require(info.state==File::Slot::State::Available && info.snapshot && info.snapshot->journey &&
        info.snapshot->journey->schema==9 && info.snapshot->journey->content==14 &&
        Format::encode(*info.snapshot)==prior,"invalid or noncanonical input");
    auto unrelated=*info.snapshot;
    unrelated.name="Other party";
    unrelated.food=unrelated.food?unrelated.food-1:1;
    File::writeSlot(slots,9,unrelated,*game,fs::path(__FILE__).parent_path().parent_path());
    if(phase=="panel") {
        auto bad=*info.snapshot;
        require(bool(bad.darksideSong),"expected a Darkside song");
        bad.name="Wrong row";
        bad.darksideSong=(*bad.darksideSong+7)%42;
        File::writeSlot(slots,2,bad,*game,fs::path(__FILE__).parent_path().parent_path());
        require(File::inspectSlot(path(2),signature).state==File::Slot::State::Available,"must pass decode");
    }
    observations.open(run.base/"actions.txt");
    run.actions=&observations;
    observations<<File::dataId(signature)<<" "<<scenario<<" "<<phase<<" "<<test_hash::sha256(prior)<<'\n';
    observations<<"scene seed 1\n";
    XeenProgramState program{XeenWallClock([]{return std::uint32_t(clockNanos()/1000000000);})};
    if(phase=="panel")program.wallClock=XeenWallClock::fixed(0);
    Application app(program,MMODERN_TEST_UI_DATA,xeenSettingsFile());
    require(app.runTitleForTest(argv[1])==0 && run.finished,"incomplete title session");
    if(phase=="forced-retry")require(attempts==3 && bytes(path(0))==frozen,"incomplete forced retry");
    require(bytes(path(9))==Format::encode(unrelated) && bytes(input)==prior,"source or adjacent slot changed");
    if(!producing() && phase!="panel" && !info.snapshot->insideInn)
        require(bytes(path(selected))==prior,"unexpected overwrite");
    observations.close();
    require(bool(observations),"lost observations");
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
