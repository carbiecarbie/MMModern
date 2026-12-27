#include "XeenRegionalCombatTestSupport.h"
#include "core/PresentationClock.h"
#include "XeenMonsterTestAccess.h"
#include <iostream>
using namespace regional_combat_test;
using regional_combat_test::RegionalCombatFixture;
void mixed() {
	RegionalCombatFixture f{XeenCombatRandom(mixedTape())};const auto before=f.p.roster.characters();f.enter();
	const auto old=f.combat->approachState();check(!XeenActorApproach::authoritative(f.w,f.p,f.camera,old),"old approach remains stale");
	check(f.p.encounterContext->minutes==490&&f.p.encounterContext->ctr24==1,"entry time");
	check(f.action(Command::Attack).damage==7,"literal first attack7");f.action(Command::Block);
	check(f.action(Command::Attack).damage==4,"literal ranger attack4");check(f.action(Command::Attack).damage==0,"literal miss");
	f.action(Command::Block);f.action(Command::Block);check(f.combat->pending()==Work::Enemy,"enemy cannot disappear");
	const auto enemy=f.combat->ticket();check(f.combat->command(enemy,Command::Attack).status==Status::Refused,"automatic phase refuses player");
	check(f.service().injuryCount==0,"blocked cleric miss");check(f.combat->service(enemy).status==Status::Stale,"enemy replay");
	f.service();check(f.p.encounterContext->minutes==491,"round minute");
	const auto lethal=f.action(Command::Attack);check(lethal.damage==13&&lethal.xpCount==6,"lethal13 and six receipts");
	check(f.combat->phase()==Phase::VictoryAwaitingEnd,"lethal is not Victory");
	for(auto id:kXeenCombatOwners)check(f.p.roster.combatInputs(id)->experience==82,"XP divide before multiply");
	const auto &a=f.w.sessionState().monsters(23)[5];check(a.hp==0&&a.x==-128&&a.y==-128&&a.lifecycle==XeenActorLifecycle::Defeated,"identity-preserving removal");
	check(f.service().status==Status::Victory&&f.p.encounterContext->minutes==492,"separate victory end minute");
	XeenGameFlags flags;rejects([&]{XeenSaveState::capture(save_test::sample().resources,f.p,f.camera,f.flags,f.w);},"encounter");
	f.combat->fail(f.combat->ticket());check(f.combat->phase()==Phase::Victory,"terminal observation failure preserves Victory");
	f.w.discardMapCache();f.w.map(23);f.w.objectFile(23);check(a.hp==0&&f.p.roster.combatInputs(0)->experience==82,"cache does not heal or reward");
	for(unsigned i=0;i<30;++i)remove_test::checkSameCharacter(before[i],f.p.roster.at(i));
}
void defeat() {
	RegionalCombatFixture f{XeenCombatRandom(defeatTape())};f.enter();
	const int targets[]{1,0,18,14,11,6},finalHp[]{-17,0,-8,-12,-14,-19};
	for(unsigned round=0;round<6;++round){f.blockRound();const auto r=f.service();
		check(r.injuryCount==(round==1?1u:2u),"critical applications");
		check(f.p.roster.at(targets[round]).currentHp==finalHp[round],"critical HP trace");
		if(round==0)check(r.injuries[0].afterHp==-5&&r.injuries[0].conditions[12]==1&&r.injuries[1].conditions[12]==1&&r.injuries[1].conditions[13]==1,"simultaneous injury conditions");
		if(round==5)check(r.injuries[0].afterAc==1&&r.injuries[1].beforeAc==1,"critical uses broken armor AC");
		if(round<5){check(f.combat->pending()==Work::Round,"pending round");f.service();}
	}
	check(f.combat->phase()==Phase::Defeat&&f.p.encounterContext->minutes==495,"real all-Block defeat without final minute");
	XeenGameFlags flags;rejects([&]{XeenSaveState::capture(save_test::sample().resources,f.p,f.camera,f.flags,f.w);},"encounter");
	check(f.w.sessionState().monsters(23)[5].hp==20,"defeat preserves enemy HP");for(auto id:kXeenCombatOwners)check(f.p.roster.combatInputs(id)->experience==0,"no defeat XP");
}
void seeds() {
	RegionalCombatFixture f;f.enter();f.blockRound();f.service();f.service();unsigned actions=0;
	while(f.combat->phase()!=Phase::Victory&&actions++<100){if(f.combat->phase()==Phase::PlayerReady)f.action(Command::Attack);else f.service();}
	check(f.combat->phase()==Phase::Victory&&f.p.encounterContext->minutes==493,"seed1 victory493");
	check(f.p.roster.at(1).currentHp==-4&&f.p.roster.at(1).conditions[12]==1,"seed1 unconscious XP recipient");
	RegionalCombatFixture loss{XeenCombatRandom(19)};
	for(unsigned i=0;i<6;++i)for(unsigned slot=0;slot<9;++slot)if(loss.p.roster.at(kXeenCombatOwners[i]).armor[slot].id)
		check(loss.equipment(i,XeenInventoryCategory::Armor,slot,XeenEquipmentOperation::Remove).status==XeenEquipmentStatus::Success,"real armor removal");
	loss.enter();unsigned blocks=0,enemies=0;
	while(loss.combat->phase()!=Phase::Defeat&&blocks<100){if(loss.combat->phase()==Phase::PlayerReady){loss.action(Command::Block);++blocks;}else{if(loss.combat->pending()==Work::Enemy)++enemies;loss.service();}}
	check(blocks==41 && enemies==14 && loss.p.encounterContext->minutes==503,"seed19 DOS target-draw defeat503");
 const int hp[]{-5,-5,-13,-3,-3,-3};for(unsigned i=0;i<6;++i)check(loss.p.roster.at(kXeenCombatOwners[i]).currentHp==hp[i],"seed19 HP after DOS target draws");
}
void injuryAndBare() {
	std::vector<Draw> tape{{1,20,20},{1,6,6},{1,6,6},{1,4,4},{1,6,6},{1,6,6},
		{1,3,1},{1,3,1},{1,20,1},{1,6,1},{0,4,1},{1,20,18},{1,4,2},{1,6,2},{1,6,2},
		{1,6,1},{0,4,1},{1,20,20},{1,6,6},{1,6,6},{1,4,4},{1,6,5},{1,6,5}};
	RegionalCombatFixture f{XeenCombatRandom(tape)};f.enter();f.blockRound();f.service();f.service();
	f.action(Command::Block);f.action(Command::Attack);while(f.combat->phase()==Phase::PlayerReady)f.action(Command::Block);
	f.service();check(f.p.roster.at(18).currentHp==12,"unblocked Tyro HP12");f.service();f.blockRound();auto r=f.service();
	check(r.injuries[0].afterHp==0&&r.injuries[1].afterHp==-10&&r.injuries[1].conditions[12]==1&&r.injuries[1].conditions[13]==0,"unconscious at -10 with armor break");
	check(r.armorCount==4,"all four equipped Tyro armor slots break");
	for(unsigned i=0;i<r.armorCount;++i)check(r.armor[i].after.state==(r.armor[i].before.state|0x80)&&
		r.armor[i].after.id==r.armor[i].before.id&&r.armor[i].after.material==r.armor[i].before.material&&r.armor[i].after.frame==r.armor[i].before.frame,"raw armor bytes preserved");
	RegionalCombatFixture bare{XeenCombatRandom(std::vector<Draw>{{1,20,10}})};
	bare.equipment(4,XeenInventoryCategory::Weapons,0,XeenEquipmentOperation::Remove);bare.enter();
	for(unsigned i=0;i<4;++i)bare.action(Command::Block);check(bare.action(Command::Attack).damage==0&&bare.combat->random().position()==1,"bare cleric legitimate zero after resistance");
	RegionalCombatFixture bow{XeenCombatRandom(std::vector<Draw>{{1,20,10}})};
	bow.equipment(2,XeenInventoryCategory::Weapons,0,XeenEquipmentOperation::Remove);bow.enter();
	bow.action(Command::Block);bow.action(Command::Block);check(bow.action(Command::Attack).damage==1&&bow.combat->random().position()==1,"bow-only uses bare melee with no weapon dice");
}
void fixedObservations() {
	using Operation=XeenCombatOperation;using Outcome=XeenCombatAttackOutcome;
	// Each returned value outlives every coordinator, owner and RNG used to create it.
	const auto bare=[](unsigned roll) {
		RegionalCombatFixture f{XeenCombatRandom(std::vector<Draw>{{1,20,roll}})};
		f.equipment(4,XeenInventoryCategory::Weapons,0,XeenEquipmentOperation::Remove);f.enter();
		for(unsigned i=0;i<4;++i)f.action(Command::Block);
		const XeenCombatResult result=f.action(Command::Attack);return result;
	};
	const XeenCombatResult miss=bare(1),zero=bare(10);
	for(const auto &r:{miss,zero})check(r.operation==Operation::PlayerAttack&&r.actingOwner==1&&r.participant==4&&
		r.targetMonster==XeenMonsterIdentity{23,5}&&!r.actingMonster&&!r.targetOwner&&r.damage==0&&
		r.status==Status::Advanced&&r.phase==Phase::PlayerReady&&r.revision==r.oldRevision+1&&r.generation>0,
		"copied Rebecca attack identity and publication facts");
	check(miss.attackOutcome==Outcome::Miss&&zero.attackOutcome==Outcome::Miss,"a hit too weak to add damage ends as a miss");
	const XeenCombatResult positive=[] {
		RegionalCombatFixture f{XeenCombatRandom(mixedTape())};f.enter();return f.action(Command::Attack);
	}();
	check(positive.operation==Operation::PlayerAttack&&positive.actingOwner==0&&positive.participant==0&&
		positive.targetMonster==XeenMonsterIdentity{23,5}&&positive.attackOutcome==Outcome::HitPositiveDamage&&positive.damage==7,
		"copied positive player hit");
	const XeenCombatResult block=[] {RegionalCombatFixture f;f.enter();return f.action(Command::Block);}();
	check(block.operation==Operation::Block&&block.actingOwner==0&&block.participant==0&&
		block.attackOutcome==Outcome::NotApplicable&&!block.targetOwner&&!block.targetMonster&&!block.critical,
		"Block is not a zero-damage attack");
	const XeenCombatResult ordinary=[] {
		RegionalCombatFixture f{XeenCombatRandom(std::vector<Draw>{{1,20,19},{1,4,4},{1,6,2},{1,6,3}})};
		f.enter();f.blockRound();return f.service();
	}();
	check(ordinary.operation==Operation::EnemyAttack&&ordinary.participant==6&&!ordinary.actingOwner&&
		ordinary.actingMonster==XeenMonsterIdentity{23,5}&&ordinary.targetOwner==1&&!ordinary.targetMonster&&
		ordinary.attackOutcome==Outcome::HitPositiveDamage&&!ordinary.critical&&ordinary.damage==5&&ordinary.injuryCount==1&&
		ordinary.injuries[0].owner==1&&ordinary.injuries[0].beforeHp==7&&ordinary.injuries[0].afterHp==2,
		"copied ordinary enemy hit and selected target");
	for(unsigned selection:{0u,1u}) {
		const auto observations=[&] {
			std::vector<Draw> tape{{1,20,20},{1,6,6},{1,6,6},{1,4,4},{1,6,6},{1,6,6},{1,6,1},{0,4,selection},{1,20,1}};
			RegionalCombatFixture f{XeenCombatRandom(tape)};f.enter();f.blockRound();const auto critical=f.service();
			f.service();f.blockRound();const auto miss=f.service();return std::array<XeenCombatResult,2>{critical,miss};
		}();
		const auto critical=observations[0],enemyMiss=observations[1];
		check(critical.operation==Operation::EnemyAttack&&critical.actingMonster==XeenMonsterIdentity{23,5}&&critical.targetOwner==1&&
			critical.critical&&critical.attackOutcome==Outcome::HitPositiveDamage&&critical.damage==24&&critical.injuryCount==2&&
			critical.injuries[0].owner==1&&critical.injuries[1].owner==1&&critical.injuries[0].beforeHp==7&&
			critical.injuries[0].afterHp==-5&&critical.injuries[1].beforeHp==-5&&critical.injuries[1].afterHp==-17,
			"copied critical preserves same target and both ordered applications");
		check(enemyMiss.operation==Operation::EnemyAttack&&enemyMiss.actingMonster==XeenMonsterIdentity{23,5}&&
			enemyMiss.targetOwner==(selection==0?0:18)&&enemyMiss.participant==6&&!enemyMiss.actingOwner&&
			enemyMiss.attackOutcome==Outcome::Miss&&!enemyMiss.critical&&enemyMiss.damage==0&&enemyMiss.injuryCount==0,
			"copied enemy natural-one miss retains selected owner0 or owner18");
	}
}
void acquiredAttackOrder() {
 using Stage=XeenCombatAttackStage;
 for(bool lethal:{false,true}) {
  RegionalCombatFixture f{XeenCombatRandom(mixedTape())};f.enter();
  if(lethal) {
   f.action(Command::Attack);f.action(Command::Block);f.action(Command::Attack);
   f.action(Command::Attack);f.action(Command::Block);f.action(Command::Block);f.service();f.service();
  }
  auto &combat=*f.combat;const auto hp=f.w.sessionState().monsters(23)[5].hp;
  combat.command(combat.ticket(),Command::Attack);
  const auto pre=combat.servicePresented(combat.ticket(),0);
  check(pre.attackStage==Stage::PreHp && pre.damage>0 && f.w.sessionState().monsters(23)[5].hp==hp,
   "Physical pre-HP draw must precede injury");
  const auto rng=combat.random().position();const auto revision=pre.revision;
  check(combat.servicePresented(combat.ticket(),1000).status==Status::Refused &&
   combat.random().position()==rng && f.w.sessionState().monsters(23)[5].hp==hp,
   "Unacquired impact or late wake advanced damage/RNG");
  check(combat.service(combat.ticket()).status==Status::Refused,"Rule service bypassed acquired attack fence");
  combat.attackPresented(combat.ticket(),0);combat.attackPresented(combat.ticket(),500);
  const auto deadline=PresentationClock::afterMilliseconds(0,2);
  check(combat.servicePresented(combat.ticket(),deadline-1).status==Status::Refused,"Impact omitted two-tick draw floor");
  const auto old=combat.ticket();const auto post=combat.servicePresented(old,deadline);
  check(post.attackStage==Stage::PostHp && post.revision==revision+1 &&
   f.w.sessionState().monsters(23)[5].hp==std::max(hp-pre.damage,0) &&
   f.w.sessionState().monsters(23)[5].lifecycle==XeenActorLifecycle::Present &&
   combat.attackImpactSnapshot()->hp==hp,"Post-HP victim removed before its draw");
  check(combat.servicePresented(old,1000).status==Status::Stale,"Stale impact frame republished injury");
  check(combat.servicePresented(combat.ticket(),1000).status==Status::Refused,"Post-HP draw omitted acquisition");
  combat.attackPresented(combat.ticket(),deadline);
  const auto done=combat.servicePresented(combat.ticket(),PresentationClock::afterMilliseconds(deadline,2));
  check(done.status==Status::Advanced && !combat.attackImpactSnapshot(),"Physical impact did not retire exactly once");
  check(f.w.sessionState().monsters(23)[5].lifecycle==(lethal?XeenActorLifecycle::Defeated:XeenActorLifecycle::Present),
   "Lethal removal/survivor boundary");
  check(done.xpCount==(lethal?6u:0u),"Lethal reward publication boundary");
 }
 RegionalCombatFixture f{XeenCombatRandom(defeatTape())};f.enter();f.blockRound();
 auto &combat=*f.combat;const auto rng=combat.random().position();const auto before=f.p.roster.characters();
 const auto first=combat.servicePresented(combat.ticket(),0);
 check(first.attackStage==Stage::MonsterPose1 && combat.random().position()==rng,"Enemy RNG preceded first attack pose");
 check(combat.servicePresented(combat.ticket(),1000).status==Status::Refused,"Unacquired enemy pose advanced");
 combat.attackPresented(combat.ticket(),0);const auto secondTime=PresentationClock::afterMilliseconds(0,2);
 const auto second=combat.servicePresented(combat.ticket(),secondTime);
 check(second.attackStage==Stage::MonsterPose2 && combat.random().position()==rng,"Enemy RNG preceded second attack pose");
 for(unsigned i=0;i<30;++i)check(f.p.roster.at(i).currentHp==before[i].currentHp,"Enemy injury preceded second pose draw");
 combat.attackPresented(combat.ticket(),secondTime);
 auto now=PresentationClock::afterMilliseconds(secondTime,2);
 auto damage=combat.servicePresented(combat.ticket(),now);
 for(unsigned recipient=0;recipient<2;++recipient) {
  check(damage.attackStage==Stage::MonsterDamageOverlay && damage.injuryCount==recipient && combat.random().position()>rng,
   "Monster recipient injury preceded its charpow draw");
  const auto owner=*damage.targetOwner;const auto hp=f.p.roster.at(owner).currentHp;
  const auto cursor=combat.random().position();
  check(combat.servicePresented(combat.ticket(),now+1000).status==Status::Refused && combat.random().position()==cursor && f.p.roster.at(owner).currentHp==hp,
   "Unacquired monster portrait advanced injury or random requests");
  combat.attackPresented(combat.ticket(),now);
  damage=combat.servicePresented(combat.ticket(),now);
  check(damage.attackStage==Stage::MonsterDamageHold && damage.injuryCount==recipient+1 && f.p.roster.at(owner).currentHp<hp,
   "Monster recipient injury was not published before its hold");
  combat.attackPresented(combat.ticket(),now);
  // Native Flow owns the two-tick hold; mechanics cannot bypass acquisition.
  now=PresentationClock::afterMilliseconds(now,2);
  damage=combat.servicePresented(combat.ticket(),now);
 }
 check(damage.attackStage==Stage::None && damage.injuryCount==2,"Monster final hold omitted attack completion");
}
void controlledContact() {
 for(auto status:{XeenActorStatus::Sleep,XeenActorStatus::BeastMaster,XeenActorStatus::Hypnotize,XeenActorStatus::DragonSleep}) {
  RegionalCombatFixture f{XeenCombatRandom(status==XeenActorStatus::DragonSleep ? std::vector<Draw>{} : std::vector<Draw>(10,{1,58,58}))};
  XeenMonsterTestAccess::status(*f.flow,f.w,23,5,status);
  tape=&f.rng;
  // The party approaches the disabled monster, which cannot approach us.
  f.actionBefore(XeenEncounterAction::Forward);
  if(f.flow->state().phase()!=XeenEncounterPhase::Engaged)f.actionBefore(XeenEncounterAction::Wait);
  check(f.flow->state().phase()==XeenEncounterPhase::Engaged,"Controlled front monster must engage");
  check(f.flow->attachJourney(f.flow->ticket(),[]{}),"Controlled contact attachment");
  f.combat=f.flow->combat();check(f.combat,"Controlled contact must create a combat owner");
  for(unsigned n=0;n<20 && f.combat->pending()==Work::Round;++n)f.service();
  check(f.combat->phase()==Phase::PlayerReady,"Controlled contact must pass combat validation");
  const auto before=f.rng.position();
  while(f.combat->phase()==Phase::PlayerReady)f.action(Command::Block);
  check(f.combat->pending()==Work::Enemy,"Controlled monster must retain scheduler turn");
  const auto skipped=f.service();
  check(!skipped.targetedMembers && !skipped.injuryCount && f.rng.position()==before,"Skipped controlled turn must consume no draws");
  check(f.combat->phase()!=Phase::VictoryAwaitingEnd,"Controlled contact must keep combat engaged");
 }
}
void controlledPreHp() {
 for(auto status:{XeenActorStatus::Sleep,XeenActorStatus::BeastMaster,XeenActorStatus::Hypnotize,XeenActorStatus::DragonSleep}) {
  RegionalCombatFixture f{XeenCombatRandom(status==XeenActorStatus::DragonSleep ? std::vector<Draw>{} : std::vector<Draw>(10,{1,58,58}))};
  XeenMonsterTestAccess::status(*f.flow,f.w,23,5,status);tape=&f.rng;
  f.actionBefore(XeenEncounterAction::Forward);
  if(f.flow->state().phase()!=XeenEncounterPhase::Engaged)f.actionBefore(XeenEncounterAction::Wait);
  check(f.flow->attachJourney(f.flow->ticket(),[]{}),"Controlled pose attachment");
  f.combat=f.flow->combat();
  for(unsigned n=0;n<20 && f.combat->pending()==Work::Round;++n)f.service();
  check(f.combat->phase()==Phase::PlayerReady,"Controlled pose must settle the owed entry opportunity");
  f.rng=XeenCombatRandom(mixedTape());
  const auto hp=f.w.sessionState().monsters(23)[5].hp;
  f.combat->command(f.combat->ticket(),Command::Attack);
  const auto pre=f.combat->servicePresented(f.combat->ticket(),0);
  if(pre.attackStage!=XeenCombatAttackStage::PreHp || pre.damage<=0 ||
   f.w.sessionState().monsters(23)[5].hp!=hp ||
   f.w.sessionState().monsters(23)[5].status!=xeenActorStatusAfterDamage(status,true))
   std::cerr<<"Controlled pre-HP: status "<<int(status)<<" result "<<int(pre.status)<<" stage "<<int(pre.attackStage)
    <<" damage "<<pre.damage<<" hp "<<f.w.sessionState().monsters(23)[5].hp<<'/'<<hp
    <<" live status "<<int(XeenActorStatus(f.w.sessionState().monsters(23)[5].status))<<'\n';
  check(pre.attackStage==XeenCombatAttackStage::PreHp && pre.damage>0 &&
   f.w.sessionState().monsters(23)[5].hp==hp &&
   f.w.sessionState().monsters(23)[5].status==xeenActorStatusAfterDamage(status,true),
   "Waking must publish before the pre-HP pose while controls that survive hits stay frozen");
 }
}
// DOS fills the order down to Speed 0 inclusive (0x2e575..0x2e5a8): a member whose
// Speed a condition has taken away still acts, after everyone else.
void speedZeroActsLast() {
 const auto slow=kXeenCombatOwners[0];
 auto start=combatSnapshot(XeenCombatRandom(1));
 start.characters[slow].conditions[unsigned(XeenCondition::Weak)]=200;
 RegionalCombatFixture f{std::move(start),XeenCombatRandom(1)};
 f.enter();
 check(XeenCharacterRules::effectivePhysical(f.p.roster.at(slow),*f.p.roster.combatInputs(slow),XeenCharacterRules::PhysicalAttribute::Speed,{610})==0,"Weakness must bring Speed to 0");
 for(unsigned round=0;round<2;++round) {
  for(unsigned n=0;n<20 && f.combat->phase()!=Phase::PlayerReady;++n)f.service();
  unsigned turns=0;int last=-1;
  for(unsigned n=0;n<20 && !turns;++n) {
   if(f.combat->phase()==Phase::PlayerReady) {last=f.combat->participant();if(last==0){++turns;break;}f.action(Command::Block);}
   else f.service();
  }
  check(turns==1 && last==0,"A Speed 0 member must receive a turn every round");
  if(!round)check(f.action(Command::Block).status!=Status::Refused,"A Speed 0 member may Block");
  else check(f.action(Command::Run).status!=Status::Refused,"A Speed 0 member may Run");
 }
}
int main(){try{speedZeroActsLast();controlledPreHp();controlledContact();mixed();defeat();seeds();injuryAndBare();fixedObservations();acquiredAttackOrder();std::cout<<"Combat literal mixed victory, all-Block defeat, seeds, injury and acquired attack order passed\n";return 0;}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}}
