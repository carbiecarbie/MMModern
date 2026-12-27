#ifndef MMODERN_TRAINING_TEST_SUPPORT_H
#define MMODERN_TRAINING_TEST_SUPPORT_H
#include "app/XeenEventFlow.h"
#include "formats/xeen/XeenAssetSource.h"
#include "formats/xeen/XeenCharacterFormat.h"
#include "formats/xeen/XeenGameplayContextFormat.h"
#include "formats/xeen/XeenQuestFlagFormat.h"
#include "games/xeen/XeenInstallationDetector.h"
#include "games/xeen/XeenMapLoader.h"
#include "games/xeen/XeenEventLoader.h"
#include "games/xeen/XeenEventTextLoader.h"
#include "games/xeen/XeenPartyLoader.h"
#include "games/xeen/XeenIndoorScene.h"
#include "games/xeen/XeenSaveState.h"
#include "platform/XeenSaveFile.h"
#include "XeenSaveTestSupport.h"
namespace mmodern {
// Synthetic authority-limit controls; never used by an earned/process witness.
struct XeenTrainingTestAccess {
    static void woundTravel(XeenEventFlow &flow,unsigned index=7) {
        auto &e=*flow._encounter;auto &a=e._world._sessionState.mutableMonsters(23).at(index);
        a.hp=1;a.status=XeenActorStatus::Sleep;e.retainJourney();flow._encounterFrame=e.ticket();
    }
    static unsigned woundBeforeFall(XeenEventFlow &flow) {
        auto &encounter=*flow._encounter;
        auto &actors=encounter._world._sessionState.mutableMonsters(23);
        for(unsigned n=0;n<actors.size();++n) {
            auto &a=actors[n];
            if(a.lifecycle!=XeenActorLifecycle::Present || !a.statistics ||
                std::abs(a.x-12)+std::abs(a.y-10)<=6)continue;
            a.hp=1;a.activated=true;encounter.retainJourney();flow._encounterFrame=encounter.ticket();return n;
        }
        throw std::runtime_error("No distant original actor available for fall reload fixture");
    }
    static bool templeLobby(const XeenEventFlow &flow) {
        return flow._smithUi && flow._smithUi->mode==XeenEventFlow::SmithUi::Mode::Heal &&
            flow._smithUi->phase==XeenEventFlow::SmithUi::Phase::Lobby;
    }
    static bool templePending(const XeenEventFlow &flow) {
        return flow._encounter->_smith && flow._encounter->_smith->healPending &&
            flow._encounter->_smith->templeUpgrade;
    }
    static bool templeOneDayReserved(const XeenEventFlow &flow) {
        return flow._encounter->_smith && flow._encounter->_smith->departure &&
            flow._encounter->_smith->departure->reservationReady() && !flow._encounter->_smith->paid;
    }
    static std::string templeText(const XeenEventFlow &flow) {return flow.smithText();}
    static std::uint64_t templeRevision(const XeenEventFlow &flow) {return flow._smithUi->revision;}
    static void templeRevision(XeenEventFlow &flow,std::uint64_t value) {
        flow._smithUi->revision=value;flow._smithRenderedRevision=value;
    }
    static std::string text(const XeenEventFlow &flow) {return flow.trainingText();}
    static bool quote(const XeenEventFlow &flow) {return flow._trainingUi && flow._encounter->_training && flow._encounter->_training->quoted;}
    static bool menu(const XeenEventFlow &flow) {return flow._trainingUi && flow._trainingUi->phase==XeenEventFlow::TrainingUi::Phase::Menu;}
    static std::size_t selected(const XeenEventFlow &flow) {return flow._trainingUi->member;}
    static void limit(XeenEventFlow &flow,unsigned counter,std::uint64_t value) {
        auto &encounter=*flow._encounter;
        switch(counter){case 0:encounter._generation=value;break;
        case 1:encounter._world._sessionState._journeyGeneration=value;break;
        case 2:flow._inputGeneration=value;if(encounter._training)encounter._training->input=value;
            if(encounter._smith)encounter._smith->input=value;break;
        case 3:encounter._boundary.epoch=value;break;
        case 4:encounter._training->operation=value;break;}
        encounter._journeyPreimage->adoptJourneyCoordination();flow._encounterFrame=encounter.ticket();
    }
    static bool room(XeenEventFlow &flow,unsigned steps,unsigned boundary) {return flow._encounter->smithCapacity(steps,boundary);}
    static void consume(XeenEventFlow &flow) {
        if(!flow._encounter->consumeTrainingFrame(flow._inputGeneration,flow._frame.presentation()))throw std::logic_error("Synthetic Training authority absent");
    }
    static void directQuote(XeenEventFlow &flow,std::size_t member) {flow._encounter->quoteTraining(member);}
    static void confirm(XeenEventFlow &flow) {flow._encounter->confirmTraining();}
    static void publishServiceRandom(XeenEventFlow &flow,const XeenJourneyRandomState &before,const XeenJourneyRandomState &after) {
        flow._encounter->publishServiceAnimationRandom(before,after);
    }
    static bool level(XeenEventFlow &flow) {return flow._encounter->serviceTrainingLevel();}
    static bool depart(XeenEventFlow &flow) {return flow._encounter->departTraining();}
    static void genericServiceResume(XeenEventFlow &flow) {
        if(!flow._pending)throw std::logic_error("Synthetic service pending state is absent");
        flow.resumePending(flow._pending->generation,XeenPresentationResponse::Acknowledged);
    }
    static void repeatServiceResume(XeenEventFlow &flow) {flow.resumeOwnedServiceEvent(flow._serviceEventOwner);}
    static void wrongServiceOwner(XeenEventFlow &flow,const void *owner) {flow.resumeOwnedServiceEvent(owner);}
    static void repeatServiceSettlement(XeenEventFlow &flow,bool training) {
        if(training)flow.settleTrainingEvent();else flow.settleSmithEvent();
    }
    static bool serviceContinuationRetained(const XeenEventFlow &flow) {return flow._serviceEventContinuation.has_value();}
    static void checkPendingService(const XeenEventFlow &flow,const XeenEventContinuation &before) {
        if(!flow._pending)throw std::logic_error("Service pending state was discarded");
        before.check(flow._pending->state);
    }
    static XeenEventExecutionState serviceState(const XeenEventFlow &flow) {return flow._pending->state;}
};
}
namespace training_test {
using namespace mmodern;
using save_test::check;
struct Inputs {
    mmodern::XeenProgramState programState{mmodern::XeenWallClock::fixed(0)};
    XeenAssetSource assets;XeenMapLoader maps;XeenEventLoader events;XeenEventTextLoader texts;
    std::vector<std::uint8_t> chr,pty;std::vector<XeenMonsterRecord> statistics;
    XeenEventFile mainland,city;XeenLearnedSpellNames names;unsigned failNames=0;XeenFontFormat font;XeenSaveResourceSignature signature;
    explicit Inputs(const GameInstallation &installation):assets(installation,320,200),
        events([&](const std::string &n,XeenSide side)->std::optional<std::vector<std::uint8_t>>{if(!assets.hasInitialResource(n,side))return {};return assets.readInitialResource(n,side);}),
        texts([&](const std::string &n,XeenSide side)->std::optional<std::vector<std::uint8_t>>{const auto ar=side==XeenSide::Clouds?XeenSceneArchive::Clouds:XeenSceneArchive::DarksideOnly;if(!assets.hasSceneResource(n,ar))return {};return assets.readArchiveResource(n,ar);},[&](const std::string &n)->std::optional<std::vector<std::uint8_t>> {return assets.readArchiveResource(n,XeenSceneArchive::DarksideOnly);}),
        font(assets.readArchiveResource("fnt")) {
        chr=assets.readInitialResource("maze.chr");pty=assets.readInitialResource("maze.pty");
        statistics=XeenMonsterFormat::parse(*assets.readMonsterStatistics());
        mainland=events.load(23);city=events.load(28);names=XeenLearnedSpellNames::parse(*assets.readLearnedSpellNamesFromDarkArchive());
        signature=XeenSaveFile::fingerprint(installation);
    }
    auto mapLoader(){return [this](auto id){return maps.loadGeometryMap(assets,id);};}
    auto objectLoader(){return [this](auto id){return maps.loadObjects(assets,id);};}
    auto reader(){return [this](const std::string &n){return n.rfind("maze",0)==0?assets.readInitialResource(n):assets.readArchiveResource(n);};}
    XeenRegionalManifest regional(){return [this](const auto &m,const auto &o,const auto &e,const auto &s){
        xeenValidateRegionalManifest(m,o,e,s,assets.readInitialResource("maze0023.dat"),assets.readInitialResource("maze0023.mob"),assets.readInitialResource("maze0023.evt"));};}
    XeenJourneySetup setup(){
        XeenJourneySetup value{chr,XeenGameplayContextFormat::parse(pty),statistics,mainland,7,regional()};
        value.purse=XeenCharacterFormat::parseMonsterPurse(pty);value.worldFlags=XeenQuestFlagFormat::parseWorldFlags(pty);
        value.regionalText=texts.load(23);value.learnedNames=names;value.learnedNamesProvider=[this]{return names;};

        value.bank=XeenCharacterFormat::parseBankBalances(pty);
        value.cityEventsProvider=[this]{return city;};return value;
    }
    XeenSaveState::Resources resources(){
        XeenSaveState::Resources r;r.signature=signature;r.loadInitialCharacters=[this]{return chr;};
        r.loadInitialParty=[this]{return XeenPartyLoader().loadFromResources(chr,pty);};
        r.loadEvents=[this](auto id){return events.load(id);};
        r.loadMonsterStatisticsForSide=[this](XeenSide side){return side==XeenSide::Clouds?statistics:XeenMonsterFormat::parse(*assets.readMonsterStatistics(side));};r.loadMonsterStatistics=[this]{return statistics;};
        r.regionalManifest=regional();r.loadRegionalText=[this](auto id){return texts.load(id);};
        r.loadLearnedSpellNames=[this]{if(failNames && !--failNames)throw std::runtime_error("synthetic names failure");return names;};return r;
    }
    XeenSaveSnapshot base(){
        auto p=XeenPartyLoader().loadInitialParty(assets);auto c=xeenJourneyContent().entry;XeenGameFlags f;
        XeenWorld w(mapLoader(),objectLoader());auto value=setup();XeenEncounterFlow flow(programState,w,p,c,f,[]{return 0;},value);
        check(flow.prepareJourneyFrame(flow.ticket(),[]{}) && flow.presentJourney(flow.ticket()),"synthetic base frame");
        return XeenSaveState::capture(signature,p,c,f,w);
    }
    XeenSaveSnapshot service(unsigned day=8,unsigned xp=9000){
        auto s=base();s.camera={28,10,11,XeenDirection::North};s.journey->context->day=day;
        const auto actors=XeenActorApproach::actorsFromResources(maps.loadObjects(assets,28),statistics);
        s.map(28).monsters.emplace(XeenSaveMonsterTable{std::uint16_t(actors.size()),{}});
        for(const auto &a:actors)s.map(28).monsters->slots.push_back({a.x,a.y,a.lifecycle,a.status,false,-1});
        auto &a=s.map(28).monsters->slots.at(35);a.x=a.y=-128;a.lifecycle=XeenActorLifecycle::Defeated;a.accounted=true;
        s.journey->supplements[18].inputs.experience=xp;s.journey->supplements[1].inputs.experience=xp;
        return s;
    }
};
inline IndexedFrame frame(){IndexedFrame f;f.width=320;f.height=200;f.pixels.resize(64000);return f;}
// Clearly synthetic owner/date/XP fixtures restored through the canonical codec.
// They are independent of the earned original-resource/process witness.
struct Fixture {
    mmodern::XeenProgramState programState{mmodern::XeenWallClock::fixed(0)};
    Inputs &in;XeenWorld w;XeenPartyState p;XeenCamera c;XeenGameFlags f;XeenEventSystem events;
    std::unique_ptr<XeenEventFlow> flow;std::uint64_t cycle=0,now=0;
    std::bitset<30> trained;
    Fixture(Inputs &in,const XeenSaveSnapshot &source,bool animated=false,const XeenEventFile *city=nullptr,XeenWorld::MapLoader mapFixture={},XeenRegionalManifest manifestFixture={},XeenEventPresenter::NpcDraw npcDraw={},const XeenItemCatalog *catalog=nullptr,XeenWorld::ObjectLoader objectFixture={}):in(in),w(mapFixture?mapFixture:in.mapLoader(),objectFixture?objectFixture:in.objectLoader()),
        events([&in,city](auto id){return XeenEventScript(city && id==XeenMapIdentity(28)?*city:in.events.load(id));},[&in](auto id){return in.texts.load(id);}) {
        auto resources=in.resources();
        if(manifestFixture)resources.regionalManifest=std::move(manifestFixture);
        if(city)resources.loadEvents=[&in,city](auto id){return id==XeenMapIdentity(28)?*city:in.events.load(id);};
        XeenSaveState::restoreBeforeGameplay(XeenSaveFormat::decode(XeenSaveFormat::encode(source)),resources,p,c,f,w,[](auto &,const auto &,const auto &,const auto &){});
        flow=std::make_unique<XeenEventFlow>(programState,w,events,p,c,f,in.font,[](auto){return XeenEventFlow::Composition{frame(),false};},
            std::move(npcDraw),[this]{return now;},XeenEventPresenter::RandomFrame{},catalog,
            [animated](auto,auto){return XeenEventFlow::Composition{frame(),animated};},nullptr,
            [animated](auto &,const auto &,const auto &,auto,auto){return XeenEventFlow::Composition{frame(),animated};});
        flow->drawDialogSprite=[&in](auto &frame,const char *resource,unsigned id,int x,int y){in.assets.drawDialogSprite(frame,resource,id,x,y);};
        flow->dialogText=&in.assets.uiText();
        flow->loadSpellDescriptions=[&in]{return in.assets.readArchiveResource("spldesc.bin");};
        flow->drawTrainingArt=[&in](auto &frame){in.assets.drawTraining(frame);};
        present(flow->frame());check(flow->canSave(),"synthetic restored service checkpoint not Quiet");
    }
    void present(const IndexedFrame &value){if(value.presentation())flow->framePresented(value.presentation());}
    void act(PlayerAction action){flow->beginCycle(++cycle);auto frame=flow->handle(action,flow->displayedInput(),flow->frame().presentation());present(frame);}
    void prepare(){for(unsigned n=0;n<1000;++n){flow->beginCycle(++cycle);const auto next=flow->updatePresentation();if(next){present(*next);return;}}throw std::runtime_error("Training bounded preparation never finished");}
    void finishDeparture(){
        for(unsigned n=0;n<1000 && !flow->canSave();++n){flow->beginCycle(++cycle);if(auto next=flow->updatePresentation())present(*next);}
        check(flow->canSave(),"Retained service departure did not finish");
    }
    void enter(){trained.reset();act(InteractionAction{});prepare();check(w.sessionState().journeyActivity()==XeenJourneyActivity::Service,"Training service not admitted");}
    void train(unsigned member){
        const auto owner=p.party.activeRosterIds()[member];const int before=p.roster.at(owner).permanentLevel;
        const auto quote=xeenQuoteTraining(p.roster.at(owner),*p.roster.combatInputs(owner),p.purse->gold,*p.encounterContext,c.mapId);
        const bool eligible=quote.outcome==XeenTrainingOutcome::Quoted;
        act(SelectMemberAction{member});act(DialogKeyAction{'t'});
        if(eligible && p.roster.at(owner).permanentLevel==before) {
            // A pre-publication fault may retain the quote; retry T without
            // issuing another operation, or finish private candidate slices.
            if(XeenTrainingTestAccess::quote(*flow)) act(DialogKeyAction{'t'});
            if(!XeenTrainingTestAccess::menu(*flow)) prepare();
        }
        if(p.roster.at(owner).permanentLevel>before) trained.set(owner);
        if(flow->inputContext(flow->frame().presentation()).dialog->anyKey) act(AcknowledgeAction{});

    }
    XeenSaveSnapshot snapshot(){return XeenSaveState::capture(in.signature,p,c,f,w);}
};
}
#endif
