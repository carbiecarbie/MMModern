#include "XeenTestInstallation.h"
#include "XeenTrainingTestSupport.h"
#include "games/xeen/XeenEventTrigger.h"
#include <iostream>
using namespace training_test;
namespace mmodern {
struct XeenCityEventTestAccess {
	static void composer(XeenEventFlow &flow,XeenEventFlow::TransitionCompose compose) {flow._transitionCompose=std::move(compose);}
	static bool trapWaiting(const XeenEventFlow &f) {return f._barrier && f._barrier->trapWaiting;}
	static bool published(const XeenEventFlow &f) {return f._barrier && f._barrier->published;}
	static std::uint64_t deadline(const XeenEventFlow &f) {return f._barrier->trapWaiting?PresentationClock::ceilMilliseconds(f._barrier->deadline):f._barrier->deadline;}
	static auto cursor(const XeenEventFlow &f) {return f._barrier->random.continuation();}
};
}
namespace {
void settle(Fixture &);
unsigned component(XeenWorld &world) {
	std::bitset<1024> seen;std::vector<std::pair<int,int>> queue{{15,0}};seen.set(15);
	for(unsigned cursor=0;cursor<queue.size();++cursor)for(unsigned d=0;d<4;++d) {
		const auto [x,y]=queue[cursor];XeenCamera camera{28,x,y,XeenDirection(d)};
		if(XeenMovement().apply(world,camera,NavigationAction::MoveForward)!=XeenMovementResult::Moved)continue;
		const auto cell=int(camera.y)*32+camera.x;if(!seen[cell]) {seen.set(cell);queue.emplace_back(camera.x,camera.y);}
	}
	return unsigned(seen.count());
}
void coverage(Inputs &in) {
	XeenWorld base(in.mapLoader());base.markEncounterSession(XeenEncounterEntry::Journey);
	auto world=base.transitionCandidate();check(component(*world)==424,"Original closed-grate geometry component changed");
	auto party=XeenPartyLoader().loadInitialParty(in.assets);
	XeenConsequenceCharacters chars;XeenConsequenceInputs inputs;
	for(unsigned n=0;n<6;++n) {chars[n]=party.roster.at(kXeenCombatOwners[n]);chars[n].permanentLevel=3;
		inputs[n]=XeenCharacterFormat::parseCombatInputs(in.chr,kXeenCombatOwners[n],true,true,true);}
	unsigned thief=0;for(unsigned n=1;n<6;++n)if(XeenCharacterRules::thievery(chars[n])>XeenCharacterRules::thievery(chars[thief]))thief=n;
	const auto context=*in.base().journey->context;
	for(unsigned id:{28u,109u,110u,111u}) {
		const auto &g=world->map(id).geometry;
		std::cout<<"METADATA "<<id<<" difficulties";for(auto value:g.difficulties)std::cout<<' '<<value;
		std::cout<<" trap "<<unsigned(g.trapDamage)<<" wallKind "<<unsigned(g.wallKind)<<'\n';
		check(g.difficulties[0]==7 && g.wallKind==0,"Metadata audit changed movement or terrain values: stop for M44 evidence");
	}
	// Run threshold census: DOS reads byte 7 unsigned; every installed map
	// stays within 0..100, so the pin's signed read is not observable here.
	{unsigned maps=0;int top=0;
	 for(unsigned id=1;id<256;++id) {
		std::optional<XeenMap> m;try{m=in.maps.loadGeometryMap(in.assets,XeenMapIdentity(id));}catch(const std::exception &){continue;}
		++maps;top=std::max(top,int(m->geometry.difficulties[7]));
	 }
	 std::cout<<"Run thresholds: maps="<<maps<<" max="<<top<<'\n';
	 check(maps==128 && top==100,"Run threshold census changed");}
	const XeenCamera seam{28,20,1,XeenDirection::East};
	check(world->sampleCell(28,20,1)->mapId==109,"Original seam fixture must use physical tile 109");
	unsigned novice=0;for(unsigned n=1;n<6;++n)if(XeenCharacterRules::thievery(chars[n])<XeenCharacterRules::thievery(chars[novice]))novice=n;
	for(bool success:{false,true}) {
		XeenBarrierCandidate rule(*world,seam,chars,inputs,{1,77,0},context,false);
		check(rule.selection && rule.threshold==10 && rule.trapDamage==10,"Original seam grate must retain primary difficulty/trap base 10");rule.choose(novice);
		XeenCombatRandom tape(std::vector<XeenCombatRandom::Draw>{{1,4,4},{1,20,success?20u:1u}});
		XeenConsequenceDraw draw{tape};check(rule.service(draw) && rule.opened==success &&
			rule.inputs[novice].experience==inputs[novice].experience+(success?10*chars[novice].currentLevel():0),
			"Original seam unlock must allow failure and grant 10 x level XP only on success");
	}
	XeenBarrierCandidate trapped(*world,seam,chars,inputs,{1,77,0},context,false);trapped.choose(novice);
	XeenCombatRandom trap(std::vector<XeenCombatRandom::Draw>{{1,4,1},{0,6,0},{1,20,20}});
	XeenConsequenceDraw trapDraw{trap};check(trapped.service(trapDraw) && trapped.characters[novice].currentHp==chars[novice].currentHp-10,
		"Original seam trap must apply primary-map base damage 10 before unlock");
	for(int y=0;y<32;++y)for(int x=0;x<32;++x)for(unsigned d=0;d<4;++d) {
		const XeenCamera camera{28,x,y,XeenDirection(d)};const auto sample=world->sampleCell(28,x,y);
		if(wallAt(*sample->cell,camera.direction)!=9)continue;
		XeenBarrierCandidate rule(*world,camera,chars,inputs,{1,77,0},context,false);
		if(rule.selection)rule.choose(thief);
		XeenCombatRandom tape(std::vector<XeenCombatRandom::Draw>{{1,4,4},{1,20,20}});
		for(unsigned n=0;n<10;++n){XeenConsequenceDraw draw{tape,1,{}};if(rule.service(draw))break;}
		check(rule.done && rule.opened,"Lawful reference Thievery did not open a grate for geometry coverage");
		check(xeenPlayerRayRows(*world,camera)==1,"Original closed grate did not block indoor Shoot");
		world->setBarrier(camera,rule.targetWall,true);
		check(xeenPlayerRayRows(*world,camera)>=2,"Lawfully unlocked grate still blocked indoor Shoot");
	}
	check(component(*world)==622,"Lawfully opened-grate geometry component changed");
	std::cout<<"Original geometry components: 424 closed, 622 after lawful grate unlocking\n";
}
void automaticBash(Inputs &in,const XeenSaveSnapshot &base) {
	auto start=base;start.camera={28,20,19,XeenDirection::North};
	XeenEventRecord label;label.x=20;label.y=20;label.direction=4;label.opcode=0x27;label.parameters={0};label.lengthField=6;
	XeenEventRecord exit=label;exit.line=1;exit.opcode=0x12;exit.parameters.clear();exit.lengthField=5;exit.fileOffset=7;
	XeenEventFile events{28,"maze0028.evt",true,{label,exit}};
	const auto geometry=[&](auto id){auto map=in.maps.loadGeometryMap(in.assets,id);
		if(!map.geometry.isOutdoors())for(auto &cell:map.geometry.cells){cell.rawWord=0;cell.geometry=XeenIndoorWalls{};cell.surfaceIndex=1;cell.rawAttributes=1;cell.flags=0;}
		if(id==XeenMapIdentity(111))map.geometry.cells[4*16+4].rawAttributes|=kXeenAutomaticEventFlag;
		return map;};
	Fixture f(in,start,false,&events,geometry);unsigned completed=0;
	f.flow->reportManual=[&](const auto &result){if(std::holds_alternative<XeenManualEventCompleted>(result))++completed;};
	f.act(BashAction{});settle(f);
	check(f.c.x==20 && f.c.y==20 && completed==1,"Bash movement must dispatch the destination automatic Event exactly once");
}
void settle(Fixture &f) {
	for(unsigned n=0;n<1000 && !f.flow->canSave();++n) {
		f.now+=125;f.flow->beginCycle(++f.cycle);
		if(const auto frame=f.flow->updatePresentation())f.present(*frame);
		if(f.flow->encounter()->combat())throw std::runtime_error("Barrier test entered unexpected combat");
	}
	if(!f.flow->canSave())throw std::runtime_error("Barrier did not return to quiet input: activity="+
		std::to_string(unsigned(f.w.sessionState().journeyActivity()))+" selector="+std::to_string(f.flow->canCancelInteraction())+" "+f.flow->encounter()->notice());
}
void pulse(Fixture &f,unsigned elapsed=0) {
	f.now+=elapsed;f.flow->beginCycle(++f.cycle);if(const auto frame=f.flow->updatePresentation())f.present(*frame);
}
void torchWallBash(Inputs &in,const XeenSaveSnapshot &base) {
	auto start=base;start.camera={28,8,4,XeenDirection::West};
	Fixture f(in,start,true);
	const auto cell=f.w.sampleCell(28,8,4),front=f.w.sampleCell(28,7,4);
	check(wallAt(*cell->cell,XeenDirection::West)==12 && front->cell->rawWord==0x8888 &&
		f.w.map(28).geometry.difficulties[6]==30,"Original torch-wall Bash calibration changed");
	const auto camera=f.c;const auto before=*f.p.encounterContext;
	const auto rng=f.w.sessionState().journeyRandom();
	std::array<int,6> hp{};for(unsigned n=0;n<6;++n)hp[n]=f.p.roster.at(kXeenCombatOwners[n]).currentHp;
	f.act(BashAction{});
	for(unsigned n=0;n<20 && !XeenCityEventTestAccess::published(*f.flow);++n)pulse(f);
	check(XeenCityEventTestAccess::published(*f.flow) && !f.flow->canSave() &&
		XeenCityEventTestAccess::deadline(*f.flow)==PresentationClock::afterMilliseconds(f.now,2),
		"Ordinary wall Bash must publish its injuries and retain the two-tick pause");
	check(f.w.sessionState().journeyRandom()==rng && f.w.sessionState().barriers().empty() &&
		f.c.mapId==camera.mapId && f.c.x==camera.x && f.c.y==camera.y && f.c.direction==camera.direction &&
		f.p.encounterContext->minutes==before.minutes+1 && f.p.encounterContext->ctr24==before.ctr24,
		"Forward 0x8888 refuses without roll, wall mutation or movement and costs one minute");
	for(unsigned n=0;n<6;++n)check(f.p.roster.at(kXeenCombatOwners[n]).currentHp==hp[n]-(n<2?2:0),
		"Ordinary wall Bash damages only the first two eligible members by two HP");
	const auto deadline=XeenCityEventTestAccess::deadline(*f.flow);
	pulse(f,unsigned(deadline-f.now-1));
	check(!f.flow->canSave() && f.w.sessionState().journeyRandom()==rng,"Refused Bash must hold until the original deadline without replaying draws");
	pulse(f,1);settle(f);
	check(f.w.sessionState().barriers().empty() && wallAt(*f.w.sampleCell(28,8,4)->cell,XeenDirection::West)==12,
		"Original Vertigo torch wall must remain intact after Bash settlement");
}
// The whole party is asleep, which the game accepts outside combat.
void bashNobodyAble(Inputs &in,const XeenSaveSnapshot &base) {
	auto start=base;start.camera={28,8,4,XeenDirection::West};
	for(auto owner:start.activeRosterIds)start.characters[owner].conditions[8]=1;
	Fixture f(in,start,true);const auto camera=f.c;const auto before=*f.p.encounterContext;
	std::array<int,6> hp{};for(unsigned n=0;n<6;++n)hp[n]=f.p.roster.at(kXeenCombatOwners[n]).currentHp;
	f.act(BashAction{});
	for(unsigned n=0;n<20 && !XeenCityEventTestAccess::published(*f.flow);++n)pulse(f);
	check(XeenCityEventTestAccess::published(*f.flow) && !f.flow->canSave() &&
		XeenCityEventTestAccess::deadline(*f.flow)==PresentationClock::afterMilliseconds(f.now,2),
		"Bash with nobody able to act must keep the original two-tick pause");
	pulse(f,unsigned(XeenCityEventTestAccess::deadline(*f.flow)-f.now));settle(f);
	check(f.c.x==camera.x && f.c.y==camera.y && f.p.encounterContext->minutes==before.minutes+1 && f.w.sessionState().barriers().empty(),
		"Bash with nobody able to act must cost one minute without moving or opening the wall");
	for(unsigned n=0;n<6;++n)check(f.p.roster.at(kXeenCombatOwners[n]).currentHp==hp[n],"Bash with nobody able to act injured a member");
}
void bashMapEdge(Inputs &in,const XeenSaveSnapshot &base) {
	// Census of the original indoor maps the party can stand on (those with an
	// Event file): faces with no cell beyond them. None is a door or grate.
	unsigned maps=0,passable=0,doors=0;bool dragonClouds=false;
	constexpr int dx[]{0,1,0,-1},dy[]{1,0,-1,0};
	for(const auto side:{XeenSide::Clouds,XeenSide::Darkside})for(unsigned id=1;id<256;++id) {
		const XeenMapIdentity map(side,std::uint16_t(id));XeenWorld world(in.mapLoader());
		try {if(world.map(map).geometry.isOutdoors() || !in.events.load(map).resourcePresent)continue;} catch(const std::exception &) {continue;}
		const auto pass=unsigned(world.map(map).geometry.difficulties[0]);++maps;
		for(int y=0;y<32;++y)for(int x=0;x<32;++x)if(const auto cell=world.sampleCell(map,x,y))for(unsigned d=0;d<4;++d) {
			const int nx=x+dx[d],ny=y+dy[d];
			if(nx>=0 && nx<32 && ny>=0 && ny<32 && world.sampleCell(map,nx,ny))continue;
			const auto wall=wallAt(*cell->cell,XeenDirection(d));
			if(wall<pass) {++passable;dragonClouds=dragonClouds || (map==XeenMapIdentity(XeenSide::Darkside,128) && x==8 && y==0 && d==2);}
			if(wall==1 || wall==6 || wall==9 || wall==13)++doors;
		}
	}
	std::cout<<"Edge faces: maps="<<maps<<" passable="<<passable<<" doors="<<doors<<'\n';
	check(dragonClouds && !doors,"Original map edge calibration changed");
	auto start=base;start.camera={28,20,0,XeenDirection::South};
	const auto geometry=[&](auto id){auto map=in.maps.loadGeometryMap(in.assets,id);
		if(!map.geometry.isOutdoors())for(auto &cell:map.geometry.cells){cell.rawWord=0;cell.geometry=XeenIndoorWalls{};cell.surfaceIndex=1;cell.rawAttributes=1;cell.flags=0;}
		return map;};
	Fixture f(in,start,false,nullptr,geometry);const auto before=XeenSaveFormat::encode(f.snapshot());
	f.act(BashAction{});settle(f);
	check(XeenSaveFormat::encode(f.snapshot())==before,"Bash at the map edge must be refused without time, RNG or movement");
	f.act(NavigationAction::TurnLeft);settle(f);
	check(f.c.direction==XeenDirection::East,"The refused edge Bash must leave the session playable");
}
void pauses(Inputs &in,const XeenSaveSnapshot &initial) {
	auto start=initial;
	// Select a real cursor whose first two draws take the physical trap branch.
	unsigned seed=1;for(;seed<10000;++seed) {XeenCombatRandom rng(seed);if(rng.draw(1,4)==1 && rng.draw(0,6)==0)break;}
	check(seed<10000,"No deterministic trap seed");start.journey->random=XeenCombatRandom(seed).continuation();
	Fixture trap(in,start,true);const auto liveRng=trap.w.sessionState().journeyRandom();
	const auto hp=trap.p.roster.at(kXeenCombatOwners[0]).currentHp;
	trap.act(InteractionAction{});trap.act(SelectMemberAction{0});
	for(unsigned n=0;n<20 && !XeenCityEventTestAccess::trapWaiting(*trap.flow);++n)pulse(trap);
	check(XeenCityEventTestAccess::trapWaiting(*trap.flow),"Trap continuation did not enter animated pause");
	const auto cursor=XeenCityEventTestAccess::cursor(*trap.flow);const auto deadline=XeenCityEventTestAccess::deadline(*trap.flow);
	check(deadline==PresentationClock::afterMilliseconds(trap.now,2),"DOS trap final hold must be two BIOS ticks");
 check(trap.p.roster.at(kXeenCombatOwners[0]).currentHp==hp-10 && trap.w.sessionState().journeyRandom()==cursor,"Trap injury/RNG prefix must publish before final hold");
	const auto animation=trap.w.scenePresentation().overallFrame;
	for(unsigned elapsed:{1u,unsigned(deadline-trap.now-2)}) {
		pulse(trap,elapsed);
		check(XeenCityEventTestAccess::trapWaiting(*trap.flow) && XeenCityEventTestAccess::cursor(*trap.flow)==cursor &&
			trap.w.sessionState().journeyRandom()==cursor && trap.w.sessionState().barriers().empty() &&
			trap.p.roster.at(kXeenCombatOwners[0]).currentHp==hp-10 && !trap.flow->canSave() && !trap.flow->canCancelInteraction(),
			"Sub-deadline trap advances must not unlock, publish or release input");
	}
	// The two-tick floor may leave no intermediate draw before this deadline.
	pulse(trap,1);settle(trap);const auto settled=XeenSaveFormat::encode(trap.snapshot());
	pulse(trap);check(XeenSaveFormat::encode(trap.snapshot())==settled,"Trap settlement published twice");
 auto unrecorded=initial;save_test::clearExplored(unrecorded);
 Fixture bash(in,unrecorded,true);bash.act(BashAction{});
	for(unsigned n=0;n<20 && !XeenCityEventTestAccess::published(*bash.flow);++n)pulse(bash);
	check(XeenCityEventTestAccess::published(*bash.flow) && XeenCityEventTestAccess::deadline(*bash.flow)==PresentationClock::afterMilliseconds(bash.now,2),
		"Bash pause must be two phase-dependent BIOS ticks");
	const auto bashRng=bash.w.sessionState().journeyRandom();const auto bashHp=bash.p.roster.at(kXeenCombatOwners[0]).currentHp;
	const auto bashDeadline=XeenCityEventTestAccess::deadline(*bash.flow);
	for(unsigned elapsed:{1u,unsigned(bashDeadline-bash.now-2)}) {pulse(bash,elapsed);check(XeenCityEventTestAccess::published(*bash.flow) && !bash.flow->canSave() &&
		bash.w.sessionState().journeyRandom()==bashRng && bash.p.roster.at(kXeenCombatOwners[0]).currentHp==bashHp,
		"Sub-deadline Bash advances must retain input without replaying publication");}
	pulse(bash,1);check(!XeenCityEventTestAccess::published(*bash.flow),"Bash must release pause at its deadline");settle(bash);
 check(bash.w.sessionState().exploredTiles().empty(),"Stationary bash does not set the reference stepped boundary");
}
XeenSaveSnapshot source(Inputs &in) {
	auto s=in.service();XeenWorld world(in.mapLoader());
	auto actors=XeenActorApproach::actorsFromResources(in.maps.loadObjects(in.assets,28),in.statistics);
	for(unsigned n=0;n<actors.size();++n) {
		const auto &a=s.map(28).monsters->slots.at(n);actors[n].x=a.x;actors[n].y=a.y;
		actors[n].lifecycle=a.lifecycle; // Saved monsters load at MON HP, asleep (decision 8).
		if(a.lifecycle==XeenActorLifecycle::Defeated)actors[n].hp=0;
	}
	for(int y=1;y<31;++y)for(int x=1;x<31;++x)for(unsigned d=0;d<4;++d) {
		const XeenCamera camera{28,x,y,XeenDirection(d)};const auto cell=world.sampleCell(28,x,y);
		if(!cell || wallAt(*cell->cell,camera.direction)!=9 || (cell->cell->rawAttributes&0x80))continue;
		if(std::any_of(actors.begin(),actors.end(),[&](const auto &a){return a.lifecycle==XeenActorLifecycle::Present && a.x==x && a.y==y;}))continue;
		const auto view=XeenIndoorScene().classifyActors(world,camera,actors);if(view.engaged())continue;
		// Avoid immediately meeting an actor after this one opening. This is a
		// fixture selection only, never content admission in gameplay.
		const unsigned opposite=d^2;constexpr int dx[]{0,1,0,-1},dy[]{1,0,-1,0};
		if(std::any_of(actors.begin(),actors.end(),[&](const auto &a){return a.lifecycle==XeenActorLifecycle::Present &&
			std::abs(int(a.x)-(x+dx[d]))+std::abs(int(a.y)-(y+dy[d]))<5;}))continue;
		(void)opposite;s.camera=camera;
		return s;
	}
	throw std::runtime_error("No original quiet closed grate fixture");
}
}
int main(int argc,char **argv) {
	try {
		check(argc==2,"usage: barrier-original <installation>");const auto installation=xeenTestInstallationDetector().detect(argv[1]);check(bool(installation),"Installation unavailable");
		Inputs in(*installation);const auto initial=source(in);Fixture f(in,initial);
		coverage(in);
		torchWallBash(in,initial);
		bashNobodyAble(in,initial);
		bashMapEdge(in,initial);
		pauses(in,initial);
		automaticBash(in,initial);
		Fixture outdoors(in,in.base());const auto outdoorContext=*outdoors.p.encounterContext;
		const auto outdoorHp=outdoors.p.roster.at(kXeenCombatOwners[0]).currentHp;
		outdoors.act(BashAction{});
		check(outdoors.p.encounterContext->minutes==outdoorContext.minutes+10 && outdoors.p.encounterContext->ctr24==outdoorContext.ctr24 &&
			outdoors.p.roster.at(kXeenCombatOwners[0]).currentHp==outdoorHp && outdoors.w.sessionState().barriers().empty(),
			"Outdoor Bash must charge ten minutes without HP, ctr24 or wall changes");
		const auto before=XeenSaveFormat::encode(f.snapshot());const auto rng=f.w.sessionState().journeyRandom();
		f.act(InteractionAction{});check(f.flow->canCancelInteraction() && !f.flow->canSave(),"Original grate did not acquire WhoWill/busy save boundary");
		const auto input=f.flow->inputContext(f.flow->frame().presentation());
		check(input.dialog && input.dialog->hits.size()==6 && !input.acceptsQueuedInput,"WhoWill needs strict keyboard and portrait mouse input");
        XeenTextRenderOptions selectorOptions;selectorOptions.originalControls=true;selectorOptions.drawWindow=true;
        selectorOptions.stopAtBottom=true;selectorOptions.windowBounds={225,93,319,173};
        selectorOptions.bounds={233,101,311,165};selectorOptions.x=233;selectorOptions.y=101;
        const auto selectorText=xeenDialogFormat(in.assets.uiText().scalar("WHO_WILL"),{
            in.assets.uiText().table("WHO_WILL_ACTIONS")[0],in.assets.uiText().table("WHO_ACTIONS")[13],"6"});
        const auto selectorExpected=XeenTextRenderer(in.font).render(f.flow->frame(),selectorText,selectorOptions).pages.front();
        for(int y=93;y<173;++y)for(int x=225;x<319;++x)
            check(selectorExpected.pixels[y*320+x]==f.flow->frame().pixels[y*320+x],"Grate WhoWill must use the full original DAT template");
		const auto selectorFrame=f.flow->frame().presentation();const auto selectorInput=f.flow->displayedInput();
		f.act(CancelInteractionAction{});check(f.flow->canSave() && XeenSaveFormat::encode(f.snapshot())==before,"Cancelled real grate changed HP/XP/RNG/walls/time");
		f.flow->handle(SelectMemberAction{0},selectorInput,selectorFrame);
		check(XeenSaveFormat::encode(f.snapshot())==before,"Retired selector input published an unlock");
		auto asleep=initial;asleep.characters[kXeenCombatOwners[0]].conditions[8]=1;Fixture refused(in,asleep);
		const auto asleepBytes=XeenSaveFormat::encode(refused.snapshot());refused.act(InteractionAction{});
		refused.act(DialogKeyAction{InputKey::F1});check(refused.flow->canCancelInteraction() && refused.w.sessionState().journeyRandom()==rng,"Ineligible unlock member must remain at WhoWill without RNG/injury");
		check(refused.flow->inputContext(refused.flow->frame().presentation()).dialog->anyKey,"DOS incapacitation refusal must wait for acknowledgment");
        refused.act(DialogKeyAction{InputKey::Escape});
        check(refused.flow->canCancelInteraction() && !refused.flow->canSave() && refused.w.sessionState().journeyRandom()==rng,
            "Refusal acknowledgment must return to WhoWill without an action or RNG");
        refused.act(DialogKeyAction{InputKey::Escape});check(XeenSaveFormat::encode(refused.snapshot())==asleepBytes,"Dialog mouse/key cancellation changed durable state");
		unsigned chosen=0;
		for(unsigned n=0;n<5 && f.w.sessionState().barriers().empty();++n) {
			f.act(InteractionAction{});
			unsigned best=0;int score=-1;
			for(unsigned member=0;member<6;++member)if(f.p.party.member(f.p.roster,member).canAct()) {
				const auto value=XeenCharacterRules::thievery(f.p.party.member(f.p.roster,member));if(value>score){score=value;best=member;}
			}
			f.act(SelectMemberAction{best});settle(f);
			chosen=best;
		}
		check(f.w.sessionState().barriers().size()==2 && !(f.w.sessionState().journeyRandom()==rng),"Original grate did not unlock with both durable faces and live RNG");
		const auto saved=f.snapshot();Fixture restored(in,saved);
        for(unsigned surface:{5u,10u,13u,15u}) {
            auto hazardous=saved;hazardous.journey->context->minutes=299;hazardous.journey->context->newDay=true;hazardous.journey->context->effects[XeenPartyEffect::Levitate]=1;
            const auto loader=[&](auto id){auto m=in.maps.loadGeometryMap(in.assets,id);if(id==XeenMapIdentity(28))m.geometry.surfaceTypes.fill(surface);return m;};
            Fixture toggle(in,hazardous,false,nullptr,loader);const auto beforeToggle=toggle.snapshot();
            const auto actors=toggle.w.sessionState().regionalActors(28);std::vector<std::pair<int,int>> positions;
            for(const auto &a:actors)positions.emplace_back(a.x,a.y);
            toggle.act(InteractionAction{});settle(toggle);const auto afterToggle=toggle.snapshot();
            check(afterToggle.journey->context==beforeToggle.journey->context && afterToggle.journey->random==beforeToggle.journey->random &&
                afterToggle.journey->serviceEconomy==beforeToggle.journey->serviceEconomy &&
                afterToggle.camera.mapId==beforeToggle.camera.mapId && afterToggle.camera.x==beforeToggle.camera.x && afterToggle.camera.y==beforeToggle.camera.y,
                "Handled Space grate must preserve dawn context/Levitate, HP and RNG without terrain arrival");
            for(unsigned owner=0;owner<30;++owner)remove_test::checkSameCharacter(afterToggle.characters[owner],beforeToggle.characters[owner]);
            const auto afterActors=toggle.w.sessionState().regionalActors(28);
            for(unsigned n=0;n<afterActors.size();++n)check(positions[n]==std::make_pair(int(afterActors[n].x),int(afterActors[n].y)),"Handled Space grate moved monsters");
            check(toggle.w.sessionState().barriers()!=f.w.sessionState().barriers(),"Hazardous grate did not toggle its original wall");
        }
		Fixture retry(in,initial);bool failed=false;
		XeenCityEventTestAccess::composer(*retry.flow,[&](auto &,const auto &,const auto &,auto,auto) {
			if(!failed) {failed=true;throw std::runtime_error("Injected barrier composition failure");}
			return XeenEventFlow::Composition{frame(),false};
		});
		retry.act(InteractionAction{});
		try {retry.act(SelectMemberAction{chosen});}catch(const std::runtime_error &) {}
		for(unsigned n=0;n<100 && !failed;++n) {
			retry.now+=125;retry.flow->beginCycle(++retry.cycle);
			try {if(const auto next=retry.flow->updatePresentation())retry.present(*next);}catch(const std::runtime_error &) {}
		}
		check(failed && retry.w.sessionState().barriers().empty(),"Composition failure published deferred barrier walls");
        const auto injuryPrefix=retry.p.roster.at(kXeenCombatOwners[chosen]).currentHp;
        check(injuryPrefix<=initial.characters[kXeenCombatOwners[chosen]].currentHp,"Trap retry healed a published injury prefix");
		settle(retry);check(XeenSaveFormat::encode(retry.snapshot())==XeenSaveFormat::encode(saved),"Retry replayed trap rolls, injuries or unlock XP");
		check(XeenSaveFormat::encode(restored.snapshot())==XeenSaveFormat::encode(saved),"Injuries/unlock XP/walls did not restore byte-exactly");
		f.act(InteractionAction{});restored.act(InteractionAction{});settle(f);settle(restored);
		check(XeenSaveFormat::encode(f.snapshot())==XeenSaveFormat::encode(restored.snapshot()),"Next toggle after restore changed state or gameplay RNG");
		f.act(InteractionAction{});settle(f);
		const auto movementTime=f.p.encounterContext->minutes;const auto movementHp=f.p.roster.at(kXeenCombatOwners[0]).currentHp;
		f.act(BashAction{});settle(f);
		check(f.p.encounterContext->minutes==movementTime+2 && f.p.roster.at(kXeenCombatOwners[0]).currentHp==movementHp &&
			(f.c.x!=initial.camera.x || f.c.y!=initial.camera.y),"Passable-wall Bash must move, charge twice and avoid HP costs");
		Fixture bash(in,initial);const auto start=*bash.p.encounterContext;
		const auto hp=bash.p.roster.at(kXeenCombatOwners[0]).currentHp;bash.act(BashAction{});settle(bash);
		check(bash.p.encounterContext->minutes==start.minutes+1 && bash.p.roster.at(kXeenCombatOwners[0]).currentHp==hp-2,"Original Bash did not charge one minute/two HP");
		check(wallAt(*bash.w.sampleCell(bash.c.mapId,bash.c.x,bash.c.y)->cell,bash.c.direction)==3 &&
			bash.w.sessionState().barriers().size()==2,"Original grate Bash must still open both wall faces");
		std::cout<<"Original grate cancel/unlock/toggle, v5 round-trip/next action and Bash passed at "<<initial.camera.x<<','<<initial.camera.y<<'\n';return 0;
	} catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
}
