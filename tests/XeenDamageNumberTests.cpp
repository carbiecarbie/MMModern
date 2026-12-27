// M124 Part B: the damage numbers of the Enhanced interface. Without data, the
// list and what each kind of attack shows; with the original game, that every
// lost hit point of a fight, shot, spell, trap or arrival, and every one that a
// spell gives back, is shown once.
#include "XeenTestInstallation.h"
#include "XeenMonsterTestAccess.h"
#include "XeenTrainingTestSupport.h"
#include "formats/xeen/XeenVoc.h"
#include "games/xeen/CloudsUiComposer.h"
#include "games/xeen/XeenBarrierRules.h"
#include "games/xeen/XeenJourneyRules.h"
#include "games/xeen/XeenRegionalRules.h"
#include <iostream>
#include <map>
#include <set>
#include <sstream>
using namespace training_test;
namespace {
using S=XeenLearnedSpell;
using Draw=XeenCombatRandom::Draw;
const XeenMonsterIdentity orc{23,8};
template<class C> void complete(C &candidate,XeenCombatRandom &random) {
    for(unsigned n=0;n<1000;++n){XeenConsequenceDraw draw{random};if(candidate.service(draw))return;}
    throw std::runtime_error("Candidate did not complete");
}
XeenConsequenceCharacters characters() {
    XeenConsequenceCharacters result;
    for(unsigned i=0;i<6;++i){auto &c=result[i];c.rosterId=std::uint8_t(10+i);c.permanentLevel=3;c.birthYear=592;c.currentHp=30000;c.intellect=c.personality=c.endurance={15,0};}
    return result;
}
XeenConsequenceInputs inputs() {
    XeenConsequenceInputs result;
    for(auto &i:result){i.might=i.speed=i.accuracy={15,0};i.luck=XeenAttributeValue{15,0};i.resistances=XeenCombatResistances{};}
    return result;
}
XeenMonsterRecord monster() {XeenMonsterRecord m;m.raw[20]=25;m.raw[22]=5;m.raw[24]=1;m.raw[25]=1;m.raw[26]=1;m.raw[28]=10;m.raw[31]=5;m.raw[32]=1;return m;}

void list() {
    XeenScenePresentation scene;auto &numbers=scene.damageNumbers();
    std::uint64_t held=0;const auto first=numbers.operation(held);
    check(first && numbers.operation(held)==first && numbers.operation()!=first,"an operation keeps its number");
    numbers.member(first,0,3,0,5);numbers.member(first,0,3,0,5);          // Published again.
    auto taken=numbers.take();
    check(taken.size()==1 && taken[0].amount==5 && taken[0].owner==3 && !taken[0].monster && numbers.take().empty(),"an injury counts once");
    numbers.member(first,0,3,1,7);taken=numbers.take();
    check(taken.size()==1 && taken[0].amount==12,"the second injury of an attack adds up");
    numbers.member(first,1,3,0,2);numbers.member(first,0,4,0,0);taken=numbers.take();
    check(taken.size()==2 && taken[0].amount==2 && taken[1].owner==4 && taken[1].amount==0,"another attack or victim is another number");
    // The place is the one the monster had when hit.
    const XeenDrawnMonster place{4,2,XeenMonsterSpriteKind::Attack,60,40,{}};
    numbers.beginScene();numbers.drawn(orc,place);
    const auto killed=numbers.operation();numbers.monster(killed,orc,18);
    numbers.beginScene();
    numbers.monster(numbers.operation(),{XeenMapIdentity(23),9},1);taken=numbers.take();
    check(taken.size()==2 && taken[0].monster==orc && taken[0].drawn && taken[0].drawn->x==60 && taken[0].drawn->image==4 && !taken[1].drawn,
        "a dead monster keeps its place and an undrawn one has none");
    // One list for the running game, a new one for another World.
    auto copy=scene;copy.damageNumbers().member(numbers.operation(),0,1,0,1);
    check(numbers.take().size()==1,"candidate worlds note in the same list");
    const auto moved=std::move(copy);
    check(&moved.damageNumbers()==&numbers && &copy.damageNumbers()==&numbers && &XeenScenePresentation().damageNumbers()!=&numbers,"moving a presentation keeps its list");
    for(unsigned n=0;n<60;++n)numbers.member(numbers.operation(),0,1,0,int(n));
    taken=numbers.take();
    check(taken.size()==48 && taken.front().amount==12 && taken.back().amount==59,"a full list loses the oldest");
    numbers.member(numbers.operation(),0,1,0,9);numbers.forget();check(numbers.take().empty(),"a refused operation shows nothing");
    numbers.member(numbers.operation(),0,1,32,9);check(numbers.take().empty(),"injury index out of range");
    // A critical colors the whole number of its attack; healing is what came back.
    const auto struck=numbers.operation();numbers.member(struck,0,3,0,5,true);numbers.member(struck,0,3,1,7);numbers.member(struck,1,3,0,2);
    taken=numbers.take();check(taken.size()==2 && taken[0].critical && taken[0].amount==12 && !taken[1].critical,"the mark of a critical");
    numbers.healed(3,20,25);numbers.healed(3,-4,11);numbers.healed(4,30,30);numbers.healed(4,30,12);
    taken=numbers.take();
    check(taken.size()==2 && taken[0].healing && taken[0].amount==5 && taken[1].amount==15 && taken[1].owner==3 && !taken[0].critical,"healing shows the points recovered");
}
void attacks() {
    // Members: a hit, a miss, and a target immune to weapons.
    auto c=characters();const auto in=inputs();c[0].weapons[0]={0,30,0,4};
    const auto shoot=[&](const XeenMonsterRecord &m,std::vector<Draw> tape,unsigned resource=6) {
        XeenCombatRandom random(std::move(tape));XeenPhysicalPlayerCandidate shot(c[0],in[0],m,resource,610,true);complete(shot,random);return shot;
    };
    auto target=monster();const std::vector<Draw> strong{{1,2,1},{1,2,1},{1,2,1},{1,20,19},{1,56,56}};
    const auto hit=shoot(target,strong);
    check(hit.damage>0 && hit.shownDamage()==hit.damage,"a hit shows its damage");
    check(!shoot(target,{{1,2,1},{1,2,1},{1,2,1},{1,20,1}}).shownDamage(),"a miss shows nothing");
    target.raw[40]=100;
    const auto immune=shoot(target,strong);
    check(immune.damage==0 && immune.shownDamage()==0,"a target immune to weapons shows 0");
    // Spells. The magic gate comes first and only its victims show 0.
    struct Case {S spell;unsigned species;bool gate;std::optional<int> shown;const char *what;};
    for(const auto &test:std::vector<Case>{
        {S::MagicArrow,1,false,8,"arrow"},{S::MagicArrow,1,true,0,"resisted arrow"},
        {S::Sleep,1,true,{},"resisted Sleep"},{S::Sleep,1,false,{},"Sleep"},{S::Hypnotize,1,true,{},"resisted Hypnotize"},
        {S::InsectSpray,1,true,{},"Insect Spray on another species"},{S::InsectSpray,2,true,0,"resisted Insect Spray"},
        {S::TurnUndead,1,true,{},"Turn Undead on the living"},{S::TurnUndead,4,true,0,"resisted Turn Undead"},
        {S::GolemStopper,1,true,{},"Golem Stopper on another species"},{S::GolemStopper,5,true,0,"resisted Golem Stopper"},
        {S::HolyWord,4,true,0,"resisted Holy Word"},{S::FingerOfDeath,2,true,{},"Finger of Death on another species"},
        {S::FingerOfDeath,1,true,0,"resisted Finger of Death"},{S::MassDistortion,2,true,0,"resisted Mass Distortion"}}) {
        std::vector<Draw> tape{{1,103,test.gate?1u:100u}};
        if(!test.gate)tape.push_back({1,56,56});
        XeenCombatRandom random(tape);
        XeenSpellDamagePreparation prepared(test.spell,3);
        XeenCombatRandom dice(7);complete(prepared,dice);
        XeenSpellDamageCandidate candidate(3,0,50,6,test.spell,0,XeenActorStatus::Physical,test.species,&prepared,25);
        complete(candidate,random);
        check(candidate.resisted==test.gate && candidate.shownDamage()==test.shown,test.what);
    }
    // Finger of Death has a save of its own that stops everything.
    XeenCombatRandom saved({{1,107,50},{1,56,6}}),dice(7);
    XeenSpellDamagePreparation finger(S::FingerOfDeath,7);complete(finger,dice);
    XeenSpellDamageCandidate spared(7,0,50,6,S::FingerOfDeath,0,XeenActorStatus::Physical,1,&finger,25);complete(spared,saved);
    check(!spared.resisted && !spared.damage && spared.shownDamage()==0,"Finger of Death stopped by its own save");
}
void injuries() {
    // Twelve shooters, each with a natural 20 that hurts the same member twice.
    XeenMap map;map.geometry.id=23;map.geometry.flags2=0x8000;map.geometry.surfaceTypes[2]=1;
    for(auto &cell:map.geometry.cells)cell.geometry=XeenOutdoorLayers{2,0,0,0};
    const XeenCamera camera{23,8,8,XeenDirection::North};
    std::vector<XeenActor> actors;
    const std::array<std::pair<int,int>,4> origins{{{8,9},{9,8},{8,7},{7,8}}};
    for(unsigned n=0;n<12;++n) {
        XeenActor a;a.id={23,n};a.original.resourceId=6;a.x=origins[n/3].first;a.y=origins[n/3].second;a.original.x=a.x;a.original.y=a.y;
        a.hp=25;a.activated=true;a.lifecycle=XeenActorLifecycle::Present;a.statistics=monster();actors.push_back(a);
    }
    auto c=characters();c[0].conditions[12]=1;c[0].currentHp=0;const auto in=inputs();
    std::vector<Draw> tape;
    for(unsigned n=0;n<12;++n)tape.insert(tape.end(),{{1,6,1},{0,4,0},{0,4,0},{1,20,20},{1,10,1},{1,5,5},{1,10,1}});
    XeenRegionalOpportunityCandidate shots(map,actors,camera,c,in,610,63);
    XeenCombatRandom random(tape);complete(shots,random);
    XeenDamageNumbers numbers;const auto operation=numbers.operation();
    for(unsigned pass=0;pass<2;++pass)for(unsigned i=0;i<shots.shotCount;++i)xeenNoteInjuries(numbers,operation,shots.shots[i].attack,i);
    auto taken=numbers.take();std::set<unsigned> sources;
    for(const auto &n:taken){check(n.owner==11 && n.amount==2 && n.critical,"a critical adds up in its own number");sources.insert(n.attack);}
    check(taken.size()==12 && sources.size()==12,"every shooter has its own number");
    // The same shots published one injury at a time.
    XeenRegionalOpportunityCandidate staged(map,actors,camera,c,in,610,63);staged.staged=true;
    XeenCombatRandom again(tape);int total=0;unsigned served=0;
    for(;;++served) {
        check(served<1000,"staged shots did not finish");
        staged.travelPresented=true;if(staged.impactOwner)staged.impactPresented=true;
        XeenConsequenceDraw draw{again};const bool done=staged.service(draw);
        staged.noteInjuries(numbers);staged.noteInjuries(numbers);
        if(done)break;
    }
    std::map<unsigned,int> last;
    for(const auto &n:numbers.take()){check(n.owner==11 && n.critical,"staged victim");last[n.attack]=n.amount;}
    for(const auto &entry:last)total+=entry.second;
    check(last.size()==12 && total==24 && staged.characters[1].currentHp==30000-24,"staged shots show every injury once");
    // Melee: only a natural 20 is critical, for the member it was rolled on.
    const auto strike=[&](std::vector<Draw> strikes,bool all,int armor=0) {
        auto stats=in;for(auto &member:stats)member.temporaryAc=armor;
        auto record=monster();if(all)record.raw[25]=15;
        XeenCombatRandom dice(std::move(strikes));XeenEnemyAttackCandidate attack(characters(),stats,record,610,63);complete(attack,dice);
        xeenNoteInjuries(numbers,numbers.operation(),attack.result);return numbers.take();
    };
    taken=strike({{1,6,1},{0,4,0},{1,20,20},{1,10,4},{1,5,5},{1,10,3}},false);
    check(taken.size()==1 && taken[0].critical && taken[0].amount==7,"both injuries of a natural 20 are one critical number");
    taken=strike({{1,6,1},{0,4,0},{1,20,20},{1,10,4},{1,5,1}},false,60);
    check(taken.size()==1 && taken[0].critical && taken[0].amount==4,"a natural 20 whose own blow misses");
    taken=strike({{1,6,1},{0,4,0},{1,20,19},{1,5,5},{1,10,3}},false);
    check(taken.size()==1 && !taken[0].critical && taken[0].amount==3,"an ordinary hit is not critical");
    std::vector<Draw> party{{1,20,19},{1,5,5},{1,10,3},{1,20,20},{1,10,4},{1,5,5},{1,10,2},{1,20,19},{1,5,5},{1,10,1}};
    for(unsigned n=0;n<3;++n)party.push_back({1,20,1});
    taken=strike(party,true);
    check(taken.size()==3 && !taken[0].critical && taken[1].critical && taken[1].amount==6 && !taken[2].critical,"only the member who took the 20");
    // Traps: one member at a time, or all at once.
    XeenCombatRandom none(std::vector<Draw>{});
    XeenTypedDamageCandidate trap(c,in,11,XeenDamageType::Physical,610,6,{});trap.deferInjury=true;
    std::vector<int> amounts;
    for(unsigned n=0;;++n) {
        check(n<100,"trap did not finish");
        if(trap.injuryReady)trap.injuryAcknowledged=true;
        XeenConsequenceDraw draw{none};const bool done=trap.service(draw);
        if(trap.injuryApplied){xeenNoteInjuries(numbers,trap);for(const auto &entry:numbers.take())amounts.push_back(entry.amount);}
        else {xeenNoteInjuries(numbers,trap);check(numbers.take().empty(),"a trap noted an injury before it happened");}
        if(done)break;
    }
    check(amounts==std::vector<int>{11,11},"a trap shows each member's damage with that member");
    XeenTypedDamageCandidate whole(c,in,11,XeenDamageType::Physical,610,6,{});complete(whole,none);
    xeenNoteInjuries(numbers,whole);check(numbers.take().size()==2,"an undivided injury shows every member");
    // Darkside has falls without damage. Damage that a shield stops is a 0.
    for(const int base:{0,5}) {
        XeenDamageProtection shield;shield.powerShield=9;
        XeenTypedDamageCandidate fall(c,in,base,XeenDamageType::Physical,610,2,shield);complete(fall,none);xeenNoteInjuries(numbers,fall);
        const auto shown=numbers.take();check(base?shown.size()==1 && !shown[0].amount:shown.empty(),"only resisted damage shows 0");
    }
}

// Everything the game notes, against the hit points it takes.
struct Watch {
    using Victim=std::pair<bool,std::uint64_t>; // Monster, record or owner.
    Fixture &f;const XeenMapIdentity map;
    std::map<std::tuple<std::uint64_t,unsigned,Victim>,int> numbers;
    std::map<Victim,int> before;
    int healed=0;
    explicit Watch(Fixture &fixture):f(fixture),map(fixture.c.mapId) {before=hp();static_cast<void>(f.w.scenePresentation().damageNumbers().take());}
    std::map<Victim,int> hp() const {
        std::map<Victim,int> result;
        for(auto owner:f.p.party.activeRosterIds())result[{false,owner}]=f.p.roster.at(owner).currentHp;
        const auto actors=f.w.sessionState().regionalActors(map);
        for(unsigned n=0;n<actors.size();++n)result[{true,n}]=actors[n].hp;
        return result;
    }
    void take() {
        for(const auto &n:f.w.scenePresentation().damageNumbers().take()) {
            check(n.amount>=0 && (!n.healing || n.amount),"a number below zero");
            if(n.healing){check(!n.monster && numbers.insert({{n.operation,n.attack,{false,n.owner}},-n.amount}).second,"healing was published again");healed+=n.amount;continue;}
            const auto [entry,added]=numbers.insert({{n.operation,n.attack,n.monster?Victim{true,n.monster->recordIndex}:Victim{false,n.owner}},n.amount});
            check(added || n.amount>entry->second,"a number was published again");entry->second=n.amount;
        }
    }
    std::map<Victim,int> total() const {std::map<Victim,int> result;for(const auto &[key,amount]:numbers)result[std::get<2>(key)]+=amount;return result;}
    // `monsters`: how many different ones must have a number.
    void settled(const std::string &what,unsigned members,unsigned monsters) {
        take();const auto now=hp();auto shown=total();unsigned hurt[2]{};
        for(const auto &[victim,start]:before) {
            const int lost=start-now.at(victim),seen=shown.count(victim)?shown.at(victim):0;
            if(shown.count(victim))++hurt[victim.first];
            // Only the killing blow may show more than the monster had left.
            int last=0;for(const auto &[key,amount]:numbers)if(std::get<2>(key)==victim)last=amount;
            if(victim.first && !now.at(victim)?seen<lost || (seen && seen-last>=lost):seen!=lost)
                throw std::runtime_error(what+": "+(victim.first?"monster ":"member ")+std::to_string(victim.second)+" lost "+std::to_string(lost)+" and shows "+std::to_string(seen));
        }
        if(hurt[0]<members || hurt[1]<monsters)
            throw std::runtime_error(what+": only "+std::to_string(hurt[0])+" members and "+std::to_string(hurt[1])+" monsters have a number");
    }
};
// A run with the numbers read as the window does, or never.
struct Play {
    Fixture f;std::optional<Watch> watch;
    Play(Inputs &in,const XeenSaveSnapshot &save,bool watched=true,XeenWorld::MapLoader maps={},XeenRegionalManifest manifest={}):f(in,save,false,nullptr,std::move(maps),std::move(manifest)) {
        f.flow->loadRestDream=[&in]{return in.assets.restDreamImage();};
        f.flow->loadSampleDuration=[&in](const char *name,XeenSceneArchive archive){return xeenVocDurationNanoseconds(in.assets.readArchiveResource(name,archive));};
        if(watched)watch.emplace(f);
    }
    void take(){if(watch)watch->take();else check(f.flow->damageNumberViews(false).added.empty(),"numbers in the Original interface");}
    void act(PlayerAction action){f.act(std::move(action));take();}
    void pulse(){f.now+=125;f.flow->beginCycle(++f.cycle);if(auto frame=f.flow->updatePresentation())f.present(*frame);take();}
    const XeenCombat *combat(){return f.flow->encounter()->combat();}
    void quiet() {
        for(unsigned n=0;n<4000 && !f.flow->canSave();++n) {
            const auto input=f.flow->inputContext(f.flow->frame().presentation());
            if(input.dialog && input.dialog->key('y'))act(DialogKeyAction{'y'});
            else if((input.dialog && input.dialog->anyKey) || f.w.sessionState().journeyActivity()==XeenJourneyActivity::Reward)act(AcknowledgeAction{});
            pulse();
        }
        check(f.flow->canSave(),("play did not settle: "+f.flow->encounter()->notice()).c_str());
    }
    void ready() {
        for(unsigned n=0;n<2000;++n){if(combat() && combat()->phase()==XeenCombatPhase::PlayerReady && !combat()->cast())return;pulse();}
        throw std::runtime_error("No turn in combat");
    }
    // The first member's current spell; what came before is no longer watched.
    void castInCombat() {
        watch->settled("before the cast",0,0);watch.emplace(f);act(CastSpellAction{});act(DialogKeyAction{'c'});
        for(unsigned n=0;n<1000 && !(combat()->cast() && combat()->cast()->phase==XeenCombatCastPhase::Result);++n)pulse();
        check(combat()->cast() && combat()->cast()->phase==XeenCombatCastPhase::Result,"cast did not finish");
    }
    void engage(){act(NavigationAction::MoveForward);quiet();act(ShootAction{});quiet();act(NavigationAction::MoveForward);ready();}
};
XeenSaveSnapshot fighters(Inputs &in) {
    auto s=in.base();for(auto owner:s.activeRosterIds)s.journey->supplements[owner].inputs.speed={30,0};return s;
}
void fights(Inputs &in) {
    bool several=false;unsigned both=0,treasures=0;
    for(unsigned seed=1;seed<=6;++seed) {
        auto s=fighters(in);s.journey->random=XeenCombatRandom(seed).continuation();
        // Bare hands and no armor, for a long fight.
        for(auto owner:s.activeRosterIds){auto &c=s.characters[owner];c.weapons={};c.armor={};c.accessories={};c.currentHp=1000;}
        const auto run=[&](bool watched) {
            Play play(in,s,watched);play.engage();
            for(unsigned n=0;n<4000 && play.combat();++n)
                if(play.combat()->phase()==XeenCombatPhase::PlayerReady)play.act(seed%2?PlayerAction{AttackAction{}}:PlayerAction{QuickFightAction{}});else play.pulse();
            for(unsigned n=0;n<200 && play.f.w.sessionState().journeyActivity()!=XeenJourneyActivity::Reward && !play.f.flow->canSave();++n)play.pulse();
            // The treasure window opens over the killing blow, beside the scene.
            if(play.f.w.sessionState().journeyActivity()==XeenJourneyActivity::Reward) {
                play.pulse();const auto dialog=play.f.flow->inputContext(play.f.flow->frame().presentation()).dialog;
                const auto views=play.f.flow->damageNumberViews(true);++treasures;
                check(dialog && dialog->waits() && views.sceneClear && views.portraitsClear,"the treasure window hides the last blow");
            }
            play.quiet();
            if(watched) {
                play.watch->settled("fight "+std::to_string(seed),0,1);
                const auto total=play.watch->total();bool member=false;for(const auto &[victim,amount]:total)member=member||!victim.first;both+=member;
                several=several||play.watch->numbers.size()>=4;
            }
            return XeenSaveFormat::encode(play.f.snapshot());
        };
        check(run(true)==run(false),"reading the numbers changed the game");
    }
    check(several && both && treasures,"no fight hurt a member or left treasure");
}
unsigned slot(XeenCharacterClass cls,S spell) {
    const auto found=XeenLearnedSpellRules::slotForSpell(*XeenLearnedSpellRules::categoryForClass(cls),unsigned(spell));
    check(bool(found),"caster without the spell");return unsigned(*found);
}
XeenSaveSnapshot caster(Inputs &in,S spell,XeenSaveSnapshot s) {
    const auto id=unsigned(spell);
    const auto cls=XeenLearnedSpellRules::slotForSpell(XeenSpellCategory::Wizardry,id)?XeenCharacterClass::Sorcerer:
        XeenLearnedSpellRules::slotForSpell(XeenSpellCategory::Clerical,id)?XeenCharacterClass::Cleric:XeenCharacterClass::Druid;
    auto &c=s.characters[s.activeRosterIds[0]];
    c.characterClass=cls;c.weapons={};c.armor={};c.accessories={};c.hasSpells=true;c.learnedSpells.emplace();c.learnedSpells->fill(1);
    c.currentSp=300;c.currentSpell=std::uint8_t(slot(cls,spell));s.journey->purse->gems=1000;static_cast<void>(in);return s;
}
void combatSpells(Inputs &in) {
    for(const auto &[spell,targets]:std::vector<std::pair<S,unsigned>>{{S::MagicArrow,1},{S::Fireball,1},{S::LightningBolt,1},{S::EnergyBlast,1},{S::DeadlySwarm,1},
        {S::Sleep,0},{S::InsectSpray,0},{S::TurnUndead,0},{S::Bless,0}}) {
        const std::string name="spell "+std::to_string(unsigned(spell));
        Play play(in,caster(in,spell,fighters(in)));play.engage();play.castInCombat();
        play.watch->settled(name,0,targets);check(targets || play.watch->total().empty(),(name+" shows a number").c_str());
    }
}
XeenSaveSnapshot alone(XeenSaveSnapshot s) {
    for(auto &m:s.maps)if(m.monsters)for(auto &a:m.monsters->slots){a.x=a.y=-128;a.lifecycle=XeenActorLifecycle::Defeated;a.accounted=true;}
    return s;
}
void exploration(Inputs &in) {
    // A Magic Arrow that the Orc survives, and the arrow it shoots back.
    auto s=caster(in,S::MagicArrow,alone(in.service()));s.camera={23,9,11,XeenDirection::East};s.journey->random=XeenCombatRandom(226).continuation();
    auto &orc=s.map(23).monsters->slots.at(8);orc.x=12;orc.y=11;orc.lifecycle=XeenActorLifecycle::Present;orc.accounted=false;
    save_test::clearExplored(s);
    const auto run=[&](bool watched) {
        Play play(in,s,watched);play.act(CastSpellAction{});play.act(SelectMemberAction{0});play.act(DialogKeyAction{'c'});play.quiet();
        if(watched) {
            play.watch->settled("Arrow and answer",0,1);
            check((play.watch->total().at({true,8}))==8,"Magic Arrow shows 8");
        }
        return XeenSaveFormat::encode(play.f.snapshot());
    };
    check(run(true)==run(false),"reading the numbers changed a spell");
    // Party shots and the answers, until a member is hurt.
    bool hurt=false,missed=false;
    for(unsigned seed=1;seed<60 && !(hurt && missed);++seed) {
        s.journey->random=XeenCombatRandom(seed).continuation();Play play(in,s);
        play.act(ShootAction{});play.quiet();play.watch->settled("shots",0,0);
        const auto total=play.watch->total();
        for(const auto &[victim,amount]:total)hurt=hurt||(!victim.first && amount);
        missed=missed||!total.count({true,8});
    }
    check(hurt && missed,"no shot hurt a member, or none missed");
}
// Cast or used from an item, in a fight or not, on a party in every state.
void healing(Inputs &in) {
    struct Case {S spell;unsigned power;bool target;};
    for(const auto &test:std::vector<Case>{{S::CureWounds,9,true},{S::FirstAid,4,true},{S::PowerCure,26,true},{S::NaturesCure,0,true},{S::MoonRay,60,false},
        {S::DivineIntervention,73,false},{S::RaiseDead,57,true},{S::Awaken,2,false}})
    for(const bool fight:{false,true})for(const bool item:{false,true})for(const unsigned member:{1u,2u,3u,4u}) {
        if((item && !test.power) || (!test.target && member>1))continue;
        const std::string name=std::string(fight?"fight, ":"exploration, ")+(item?"item ":"spell ")+std::to_string(unsigned(test.spell))+", member "+std::to_string(member);
        auto s=caster(in,test.spell,fight?fighters(in):alone(in.service()));
        for(unsigned n=0;n<s.activeRosterIds.size();++n)s.characters[s.activeRosterIds[n]].conditions.fill(0);
        // Nearly whole, below zero, whole and dead.
        const std::uint32_t year=s.journey->context->year;
        const auto full=[&](unsigned n){return XeenCharacterRules::maxHp(s.characters[s.activeRosterIds[n]],XeenCharacterRulesContext{year});};
        s.characters[s.activeRosterIds[0]].currentHp=std::int16_t(full(0));
        s.characters[s.activeRosterIds[1]].currentHp=std::int16_t(full(1)-3);
        s.characters[s.activeRosterIds[2]].currentHp=-4;s.characters[s.activeRosterIds[2]].conditions[12]=1;
        s.characters[s.activeRosterIds[3]].currentHp=std::int16_t(full(3));
        s.characters[s.activeRosterIds[4]].currentHp=0;s.characters[s.activeRosterIds[4]].conditions[13]=1;
        if(item){auto &misc=s.characters[s.activeRosterIds[0]].miscellaneous;misc={};misc[0]={1,std::uint8_t(test.power),3,0};}
        Play play(in,s);
        if(fight) {
            play.engage();check(play.combat()->participant()==0,(name+": the caster is not first").c_str());
            play.watch->settled(name+" before",0,0);play.watch.emplace(play.f);
        }
        if(!item) {play.act(CastSpellAction{});if(!fight)play.act(SelectMemberAction{0});play.act(DialogKeyAction{'c'});}
        else {
            if(fight)play.act(UseItemAction{});else {play.act(SelectMemberAction{0});play.act(DialogKeyAction{'i'});play.act(DialogKeyAction{'m'});}
            play.act(DialogKeyAction{'1'});play.act(DialogKeyAction{'u'});
        }
        if(test.target) {
            unsigned portrait=member;
            if(fight) {portrait=0;for(unsigned n=0;n<member;++n)portrait+=bool(play.combat()->participants()&(1u<<n));if(!(play.combat()->participants()&(1u<<member)))continue;}
            play.act(DialogKeyAction{InputKey::F1+portrait});
        }
        const auto owner=[&](unsigned n){return play.f.p.party.activeRosterIds()[n];};
        for(unsigned n=0;n<400;++n){play.pulse();if(fight?!play.combat() || !play.combat()->cast() || play.combat()->cast()->phase==XeenCombatCastPhase::Result:play.f.flow->canSave())break;}
        play.watch->settled(name,0,0);
        const int gained=play.watch->healed;
        if(test.spell==S::DivineIntervention || test.spell==S::MoonRay)check(gained>3,(name+" heals the party").c_str());
        else if(test.spell==S::Awaken || member==3)check(!gained,(name+" recovers nothing").c_str());
        else if(member==1)check(gained==(test.spell==S::RaiseDead?0:3),(name+" shows only the points that were missing").c_str());
        else if(member==4)check(play.f.p.roster.at(owner(4)).conditions[13]?!gained:gained==play.f.p.roster.at(owner(4)).currentHp,(name+" on the dead").c_str());
        else if(test.spell!=S::RaiseDead)check(gained>=6,(name+" counts from below zero").c_str());
    }
}
XeenSaveSnapshot at(Inputs &in,unsigned map,int x,int y,XeenDirection direction) {
    auto s=alone(in.base());s.camera={map,x,y,direction};
    const auto actors=XeenActorApproach::actorsFromResources(in.maps.loadObjects(in.assets,map),in.statistics);
    s.map(map).monsters.emplace(XeenSaveMonsterTable{std::uint16_t(actors.size()),{}});
    for(std::size_t n=0;n<actors.size();++n)s.map(map).monsters->slots.push_back({-128,-128,XeenActorLifecycle::Defeated,XeenActorStatus::Physical,true,-1});
    for(auto owner:s.activeRosterIds){s.characters[owner].currentHp=1000;s.characters[owner].conditions.fill(0);}
    return s;
}
void resistance(Inputs &in) {
    // An original monster that stops one spell in five, met alone in its map.
    for(const bool fight:{false,true})for(auto spell:{S::MagicArrow,S::Sleep}) {
        const std::string name=std::string(fight?"fight, ":"exploration, ")+"spell "+std::to_string(unsigned(spell));
        std::set<int> shown;
        for(unsigned seed=1;seed<=24 && shown.size()<2;++seed) {
            auto s=caster(in,spell,at(in,3,fight?13:12,7,XeenDirection::East));s.journey->random=XeenCombatRandom(seed).continuation();
            for(auto owner:s.activeRosterIds)s.journey->supplements[owner].inputs.speed={owner==s.activeRosterIds[0]?100:60,0};
            auto &monster=s.map(3).monsters->slots.at(13);monster={14,7,XeenActorLifecycle::Present,XeenActorStatus::Physical,false,-1};
            Play play(in,s);check(play.f.w.sessionState().regionalActors(3)[13].statistics->magicResistance()==20,"the original resistance changed");
            if(fight) {
                for(unsigned n=0;n<10 && !play.combat();++n){play.act(WaitAction{});for(unsigned k=0;k<50 && !play.combat() && !play.f.flow->canSave();++k)play.pulse();}
                play.ready();check(play.combat()->participant()==0,"the caster is not first");play.castInCombat();
            } else {play.act(CastSpellAction{});play.act(SelectMemberAction{0});play.act(DialogKeyAction{'c'});for(unsigned k=0;k<200 && !play.combat() && !play.f.flow->canSave();++k)play.pulse();}
            play.watch->settled(name,0,0);
            const auto total=play.watch->total();const auto found=total.find({true,13});if(found!=total.end())shown.insert(found->second);
        }
        check(shown==(spell==S::Sleep?std::set<int>{}:std::set<int>{0,8}),(name+": wrong numbers").c_str());
    }
}
void arrivals(Inputs &in) {
    // Synthetic lava under the original mainland; the rest is original.
    const XeenRegionalManifest manifest=[&](const auto &m,const auto &o,const auto &e,const auto &s) {
        auto original=m;original.geometry.surfaceTypes=in.maps.loadGeometryMap(in.assets,23).geometry.surfaceTypes;
        xeenValidateRegionalManifest(original,o,e,s,in.assets.readInitialResource("maze0023.dat"),in.assets.readInitialResource("maze0023.mob"),in.assets.readInitialResource("maze0023.evt"));
    };
    const auto lava=[&](auto id){auto map=in.maps.loadGeometryMap(in.assets,id);if(id==XeenMapIdentity(23))map.geometry.surfaceTypes.fill(5);return map;};
    const auto start=[&](S spell) {
        auto s=caster(in,spell,alone(in.base()));
        for(unsigned n=0;n<s.activeRosterIds.size();++n) {
            auto &c=s.characters[s.activeRosterIds[n]];c.currentHp=1000;c.permanentLevel=100;c.conditions.fill(0);
        }
        s.food=100;return s;
    };
    const auto differs=[](const Watch &watch) {
        std::set<int> amounts;for(const auto &[victim,amount]:watch.total())amounts.insert(amount);return amounts.size()>1;
    };
    struct Step {const char *name;S spell;std::function<void(Play &)> act;};
    for(const auto &step:std::vector<Step>{
        {"walking on lava",S::Light,[](Play &p){p.act(NavigationAction::MoveForward);}},
        {"waiting on lava",S::Light,[](Play &p){p.act(WaitAction{});}},
        {"shooting on lava",S::Light,[](Play &p){p.act(ShootAction{});}},
        {"casting on lava",S::Light,[](Play &p){p.act(CastSpellAction{});p.act(SelectMemberAction{0});p.act(DialogKeyAction{'c'});}},
        {"jumping on lava",S::Jump,[](Play &p){p.act(CastSpellAction{});p.act(SelectMemberAction{0});p.act(DialogKeyAction{'c'});}}}) {
        Play play(in,start(step.spell),true,lava,manifest);
        const auto before=play.watch->hp();step.act(play);play.quiet();
        play.watch->settled(step.name,0,0);
        check(play.watch->hp()!=before && play.watch->total().size()==6 && differs(*play.watch),(std::string(step.name)+" hurts every member, each by its own amount").c_str());
    }
    // Falling: one hundred each, once, on the other side of the transition.
    Play fall(in,start(S::Light),true,[&](auto id){auto map=in.maps.loadGeometryMap(in.assets,id);if(id==XeenMapIdentity(23))map.geometry.surfaceTypes.fill(10);return map;},manifest);
    fall.act(NavigationAction::MoveForward);fall.quiet();fall.watch->settled("falling",6,0);
    for(const auto &[victim,amount]:fall.watch->total())check(amount==100,"a fall takes one hundred");
    // Rest refills first, then the lava.
    Play rest(in,start(S::Light),true,lava,manifest);rest.act(RestAction{});rest.quiet();rest.take();
    const auto total=rest.watch->total();
    for(auto owner:rest.f.p.party.activeRosterIds()) {
        const auto &c=rest.f.p.roster.at(owner);
        check(total.count({false,owner}) && total.at({false,owner})==XeenCharacterRules::maxHp(c,{rest.f.p.encounterContext->year})-c.currentHp,"resting on lava");
    }
}
void traps(Inputs &in) {
    // Original Event damage to the party, on entering map 26.
    const auto hall=at(in,26,8,3,XeenDirection::North);
    Play event(in,hall);event.act(WaitAction{});event.quiet();event.watch->settled("Event damage",1,0);
    // A wall that hurts the two who bash it.
    auto city=alone(in.service());city.camera={28,8,4,XeenDirection::West};
    Play bash(in,city);bash.act(BashAction{});bash.quiet();bash.watch->settled("Bash",2,0);
    for(const auto &[victim,amount]:bash.watch->total())check(amount==XeenBarrierCandidate::bashInjury,"Bash takes two");
    // The original grate's trap, sprung by one member and then by another.
    XeenWorld world(in.mapLoader());std::optional<XeenCamera> grate;
    for(int y=1;y<31 && !grate;++y)for(int x=1;x<31 && !grate;++x)for(unsigned d=0;d<4 && !grate;++d) {
        const XeenCamera camera{28,x,y,XeenDirection(d)};const auto cell=world.sampleCell(28,x,y);
        if(cell && !(cell->cell->rawAttributes&0x80) && wallAt(*cell->cell,camera.direction)==9)grate=camera;
    }
    check(bool(grate),"no grate in the original city");city.camera=*grate;
    unsigned seed=1;for(;;++seed){XeenCombatRandom rng(seed);if(rng.draw(1,4)==1 && rng.draw(0,6)==0)break;}
    city.journey->random=XeenCombatRandom(seed).continuation();
    for(unsigned member:{0u,1u}) {
        Play trap(in,city);trap.act(InteractionAction{});trap.act(SelectMemberAction{member});trap.quiet();
        trap.watch->settled("grate trap",1,0);
        const auto total=trap.watch->total();
        check(total.size()==1 && total.count({false,city.activeRosterIds[member]}),"a trap's number goes with the member who sprang it");
    }
}
void pictures(Inputs &in) {
    // The box of a monster is what the game draws of it.
    unsigned exact=0,drawn=0;
    for(unsigned image:{0u,1u,4u,6u,10u,12u})for(unsigned scale:{0u,3u,7u,12u})for(auto kind:{XeenMonsterSpriteKind::Normal,XeenMonsterSpriteKind::Attack}) {
        XeenSpriteDrawOptions options;options.scaleIndex=scale;options.sceneClipped=options.bottomClipped=true;
        const int x=30+int(scale)*4,y=20+int(scale)*3;
        in.assets.loadRawFramebuffer("back.raw");const auto before=in.assets.snapshot();
        in.assets.drawMonster(std::uint8_t(image),{kind,0},x,y,options);const auto after=in.assets.snapshot();
        std::array<int,4> box{320,200,0,0};
        for(int row=0;row<200;++row)for(int column=0;column<320;++column)if(before.pixels[row*320+column]!=after.pixels[row*320+column])
            box={std::min(box[0],column),std::min(box[1],row),std::max(box[2],column+1),std::max(box[3],row+1)};
        const auto bounds=in.assets.monsterBounds(std::uint8_t(image),{kind,0},x,y,options);
        check(in.assets.snapshot().pixels==after.pixels,"measuring a monster drew it");
        if(!box[2])continue;
        ++drawn;check(bounds && (*bounds)[0]<=box[0] && (*bounds)[1]<=box[1] && (*bounds)[2]>=box[2] && (*bounds)[3]>=box[3],"box smaller than the monster");
        exact+=*bounds==box;
    }
    check(drawn>=40 && exact>=drawn*3/4,"monster boxes");
    // Where the numbers go.
    Fixture f(in,in.base());auto &numbers=f.w.scenePresentation().damageNumbers();
    f.flow->monsterBounds=[&](const XeenDrawnMonster &m){return in.assets.monsterBounds(m.image,{m.kind,m.frame},m.x,m.y,m.options);};
    XeenDrawnMonster place;place.image=6;place.x=60;place.y=40;place.options.sceneClipped=place.options.bottomClipped=true;
    const auto bounds=*f.flow->monsterBounds(place);
    numbers.beginScene();numbers.drawn(orc,place);
    numbers.monster(numbers.operation(),orc,18);
    numbers.monster(numbers.operation(),{XeenMapIdentity(23),9},0);
    const auto owner=f.p.party.activeRosterIds()[2];numbers.member(numbers.operation(),0,owner,0,107);
    numbers.member(numbers.operation(),0,29,0,1); // Not in the party.
    numbers.member(numbers.operation(),0,owner,0,9,true);numbers.healed(owner,1,10);
    const auto shown=f.flow->damageNumberViews(true);
    check(shown.added.size()==6 && !shown.sceneClear && !shown.portraitsClear,"one picture for each number");
    check(shown.portraits.size()==f.p.party.size() && shown.portraits[2].victim==owner,"the members on screen");
    const auto &over=shown.added[0],&unseen=shown.added[1],&member=shown.added[2];
    const auto white=[](const OverlayImage &image){return std::count(image.pixels.begin(),image.pixels.end(),0xffffffffu);};
    check(!over.portrait && white(over.image)>0 && std::abs(over.x+over.image.width/2-(bounds[0]+bounds[2])/2)<=1 && over.y==std::max(8,bounds[1]-over.image.height),"number over its monster");
    check(!unseen.portrait && unseen.x>=8 && unseen.x+unseen.image.width<=224 && unseen.y>=8 && unseen.y+unseen.image.height<=140 && unseen.victim!=over.victim,"number of a monster out of sight");
    const auto portrait=CloudsUiComposer::portraitPosition(2);
    check(member.portrait && !white(member.image) && member.victim==owner && member.image.width<=32 && shown.portraits[2].middle==portrait.first+16 &&
        shown.portraits[2].top>portrait.second && shown.portraits[2].top+member.image.height<portrait.second+16 && member.image.width>unseen.image.width,"number over its portrait");
    const auto color=[](const OverlayImage &image,std::uint32_t value) {return std::count(image.pixels.begin(),image.pixels.end(),value)>0;};
    check(color(member.image,0xffff3c3c) && shown.added[4].portrait && color(shown.added[4].image,0xffff961e) && !color(shown.added[4].image,0xffff3c3c) &&
        shown.added[5].portrait && color(shown.added[5].image,0xff50f050) && shown.added[5].victim==owner,"damage is red, a critical orange and healing green");
    check(shown.added[3].victim==29 && std::none_of(shown.portraits.begin(),shown.portraits.end(),[](const auto &p){return p.victim==29;}),"a member who is not here has no portrait");
    check(f.flow->damageNumberViews(true).added.empty(),"a number is delivered once");
    numbers.member(numbers.operation(),0,owner,0,5);
    check(f.flow->damageNumberViews(false).added.empty() && f.flow->damageNumberViews(true).added.empty(),"the Original interface forgets the numbers");
    const auto place0=f.flow->damageNumberViews(true).place;f.act(NavigationAction::TurnLeft);
    check(f.flow->damageNumberViews(true).place!=place0,"turning is another view");
}
}
int main(int argc,char **argv) {
    try {
        list();attacks();injuries();std::cout<<"Damage number sources and identity passed\n";
        if(argc<2)return 0;
        const auto installation=xeenTestInstallationDetector().detect(argv[1]);check(bool(installation),"Installation unavailable");
        Inputs in(*installation);
        std::ostringstream captured;auto *out=std::cout.rdbuf(captured.rdbuf());std::string failure;
        for(const auto &[name,run]:std::vector<std::pair<const char *,void(*)(Inputs &)>>{{"pictures",pictures},{"fights",fights},{"combat spells",combatSpells},
            {"exploration",exploration},{"healing",healing},{"arrivals",arrivals},{"traps",traps},{"resistance",resistance}}) {
            const std::string only=argc>2?argv[2]:"";if(!only.empty() && only!=name)continue;
            try {run(in);} catch(const std::exception &e) {failure+=std::string(name)+": "+e.what()+'\n';}
        }
        std::cout.rdbuf(out);if(!failure.empty())throw std::runtime_error(failure);
        std::cout<<"Damage numbers over the original game passed\n";return 0;
    } catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
}
