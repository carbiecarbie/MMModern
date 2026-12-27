#include "app/XeenEncounterFlow.h"
#include "formats/xeen/XeenSpriteDrawOptions.h"
#include "core/DialogInput.h"
#include <limits>
#include <algorithm>
#include <stdexcept>
#include <type_traits>
#include "games/xeen/XeenCharacterRules.h"
#include "games/xeen/XeenIndoorScene.h"

namespace mmodern {
namespace {
struct Busy {
	bool &value;
	explicit Busy(bool &v) : value(v) { value = true; }
	~Busy() { value = false; }
};
std::optional<XeenEncounterAction> mapped(const PlayerAction &input) {
	if (std::holds_alternative<WaitAction>(input)) return XeenEncounterAction::Wait;
	if (const auto *n = std::get_if<NavigationAction>(&input)) switch (*n) {
	case NavigationAction::MoveForward: return XeenEncounterAction::Forward;
	case NavigationAction::MoveBackward: return XeenEncounterAction::Backward;
	case NavigationAction::TurnLeft: return XeenEncounterAction::Left;
	case NavigationAction::TurnRight: return XeenEncounterAction::Right;
	case NavigationAction::StrafeLeft: return XeenEncounterAction::StrafeLeft;
	case NavigationAction::StrafeRight: return XeenEncounterAction::StrafeRight;
	}
	return {};
}
}

bool XeenEncounterFlow::current(const Ticket &t) const noexcept {

	if (_failure || !_journeyPreimage) return false;
	if (!_journeyPreimage->ownersAlive()) { const_cast<XeenEncounterFlow *>(this)->closeJourney(); return false; }
	if (t.generation != _generation || t.boundaryGeneration != _boundary.generation() ||
		_world._sessionState._journeyOwner != this || _world._sessionState._journeyActivity == XeenJourneyActivity::Failed) return false;
	if (_combat) {
		const bool valid=t.combat && _combat->current(*t.combat);
		if (!valid && _combat->phase()==XeenCombatPhase::Failed &&
			_combat->result().failure==XeenCombatFailure::Integrity)
			const_cast<XeenEncounterFlow *>(this)->closeJourney();
		return valid;
	}
	if (!_journeyPreimage->current()) { const_cast<XeenEncounterFlow *>(this)->closeJourney(); return false; }
	return !t.combat && t.state.revision() == _state.revision() && t.state.pending() == _state.pending() &&
		t.state.phase() == _state.phase() && t.state.reason() == _state.reason() &&
		XeenActorApproach::authoritative(_world,_party,_camera,t.state);

}

bool XeenEncounterFlow::adopt(const XeenEncounterResult &r, std::uint64_t generation) noexcept {
	static_assert(std::is_nothrow_copy_assignable<XeenEncounterResult>::value);
	if (generation != _generation || r.revision != _state.revision() ||
		!XeenActorApproach::authoritative(_world, _party, _camera, _state) ||
		r.outcome == XeenEncounterOutcome::Stale || r.outcome == XeenEncounterOutcome::Terminal ||
		r.outcome == XeenEncounterOutcome::Refused) return false;
	_result = r;
	if (_generation != std::numeric_limits<std::uint64_t>::max()) ++_generation;
	if (_state.phase() != XeenEncounterPhase::Exploring) _deadline.reset();
	return true;
}

bool XeenEncounterFlow::fail(const Ticket &entry, XeenEncounterStop) noexcept {
	if (!current(entry)) return false;
	closeJourney();
	return true;
}

void XeenEncounterFlow::guardCallback(const Ticket &entry, const std::function<void()> &callback) {
	if (!current(entry)) throw std::logic_error("Stale encounter callback preimage");
    const auto retained=_journeyPreimage;
    std::optional<XeenRestoreGuard::LightingObservation> lighting;
    if(retained && !_combat)lighting.emplace(*retained);
	try {
		if (_combat) _combat->guardCallback(*entry.combat,callback);
		else callback();
		if (!current(entry)) throw std::logic_error("Encounter callback changed owner preimage");
	} catch (...) {
		// Exceptional callbacks must prove the same retained history as returns.
		if (!current(entry)) throw std::logic_error("Encounter callback changed owner preimage");
		throw;
	}
}

bool XeenEncounterFlow::prepareTime(const Ticket &entry, std::uint64_t &now) {
	if (!current(entry)) return false;
    std::uint64_t sample=0;
	try { guardCallback(entry,[&] { sample=_nanosecondClock?(*_nanosecondClock)():PresentationClock::fromMilliseconds(_clock());now=sample/1000000; }); }
	catch (...) { if (!fail(entry, XeenEncounterStop::Preparation)) throw; return false; }
	if (!current(entry)) return false;
	if (now < _lastTime || sample<_lastNanoseconds) return false;
	if (now > std::numeric_limits<std::uint64_t>::max()/1000000 - 110 ||
		_generation > std::numeric_limits<std::uint64_t>::max() - 8) {
		fail(entry, XeenEncounterStop::Overflow); return false;
	}
    _lastNanoseconds=sample;
	return true;
}

void XeenEncounterFlow::schedule(std::uint64_t now) noexcept {
	_deadline = _state.phase() == XeenEncounterPhase::Exploring && (_state.pending() || _regionalWork) ?
		std::optional<std::uint64_t>{counterDeadline(now,2)} : std::nullopt;
}

bool XeenEncounterFlow::handle(const PlayerAction &input, std::optional<std::uint64_t> cycle, std::optional<XeenCombat::Ticket> displayed) {
	if(_rest)return false;
	if (projectilesPending() || (_shootIntent && !_combat) || _castingSettlement) return false;
	if (_journey && !_combat && std::holds_alternative<ShootAction>(input)) { const bool accepted=beginShoot();schedule(_lastTime);return accepted; }
	if (_combat) return displayed && _combat->current(*displayed) && handleCombat(input, cycle);
	const auto action = mapped(input);
	if (_busy || !action || _state.phase() != XeenEncounterPhase::Exploring) return false;

	std::uint64_t now;
	if (!prepareTime(ticket(),now)) return false;
	_lastTime = now;
	const auto r = journeyAction(ticket(),*action);
	_actionResult = r; _actionPending = _state.pending(); _inputCycle = cycle;
	if (r.outcome == XeenEncounterOutcome::Refused) {
		if (r.reason == XeenEncounterStop::Envelope) _journeyRefusal = "Four-cell boundary: x=13..14, y=1..2";
		return true;
	}
	if (!_terrainFall && _state.phase() == XeenEncounterPhase::Exploring &&
		(r.outcome == XeenEncounterOutcome::Accepted || r.outcome == XeenEncounterOutcome::Blocked)) {
		if (!prepareTime(ticket(),now)) return true;
		journeyPulse(ticket());
	}
	if (r.outcome==XeenEncounterOutcome::Blocked) _journeyRefusal.clear();
	schedule(now); return true;

}

bool XeenEncounterFlow::idle(std::optional<std::uint64_t> cycle) {
	if(_shoot && !monsterReward()) {
        std::uint64_t now;if(!prepareTime(ticket(),now))return false;_lastTime=now;
        const bool changed=serviceShoot();schedule(now);return changed;
    }
	if(projectilesPending()) return animateProjectiles();
	if (_combat) return idleCombat(cycle);
	if (_rest) return serviceRest();
	if (_casting && (_casting->effectDone || (_casting->itemSpell && _casting->itemSpell->selected))) { const bool changed=serviceCasting();schedule(_lastTime);return changed; }
	if (_busy || _state.phase() != XeenEncounterPhase::Exploring) return false;

	if (itemUseReady() || (_itemUse && _itemUse->itemSpell && _itemUse->itemSpell->selected)) return serviceItemUse();
	if (_world.sessionState().journeyActivity() == XeenJourneyActivity::Presentation || !_boundary.quiet()) return false;
	std::uint64_t now;
	if (!prepareTime(ticket(),now)) return false;
	const bool due = (_state.pending() || _regionalWork) && _deadline && now >= *_deadline && !(cycle && _inputCycle == cycle);
	const bool cosmetic = now >= _cosmeticDeadline;
	_lastTime = now;
	if (due) {
        const auto completed=journeyPulse(ticket());
        // A yielded chargeStep still owes the ordinary draw's pulse/contact
        // check once its prior actor work and stepTime finish. Do not expose
        // navigation between that suffix and the check (DAT 0x0d1c3..0x0d1c9).
        if(!_terrainFall && _state.phase()==XeenEncounterPhase::Exploring && !_regionalWork &&
            (completed.outcome==XeenEncounterOutcome::Accepted || completed.outcome==XeenEncounterOutcome::Blocked)) {
            if(!prepareTime(ticket(),now))return true;
            journeyPulse(ticket());
        }
        schedule(now);_inputCycle=cycle;
    }
	if (cosmetic && _state.phase() == XeenEncounterPhase::Exploring) {
		_frame = (_frame + 1) % 8; _cosmeticDeadline = counterDeadline(now,2);
	}
	return due || cosmetic;

}

std::string XeenEncounterFlow::notice() const {
	if(_journey) return consequenceNotice();
	return {};
}

std::string XeenEncounterFlow::playerNotice() const {
    if(_failure)return "The game could not continue. Restart your last save.";
    if(_combat) {
        if(_combat->phase()==XeenCombatPhase::Failed)return "Combat could not continue. Restart your last save.";
        if(_combat->phase()==XeenCombatPhase::SupportStopped)return "This combat action is not supported yet.";
        return _combatCastRefusal;
    }
    if(_state.phase()==XeenEncounterPhase::SupportStopped && _state.reason()!=XeenEncounterStop::Defeat)return "This action is not supported yet.";
    return _journeyRefusal;
}

bool XeenEncounterFlow::terminal() const noexcept {
	if (_journey && _failure) return true;
	if (!_combat) return _state.phase() != XeenEncounterPhase::Exploring;
	const auto p = _combat->phase();
	return _failure || p == XeenCombatPhase::Disengaged || p == XeenCombatPhase::Victory || p == XeenCombatPhase::Defeat ||
		p == XeenCombatPhase::SupportStopped || p == XeenCombatPhase::Failed;
}

void XeenEncounterFlow::authorizeCombatCastFrame(const Ticket &t,std::uint64_t input,
        const IndexedFrame::Presentation &frame) {
    if(!_combat || !current(t) || !frame || !input)throw std::logic_error("Combat cast frame unavailable");
    _castFrameTicket=t;_castFrame=frame;_castInput=input;
}
bool XeenEncounterFlow::respondCombatCast(const PlayerAction &action,std::uint64_t input,
        const IndexedFrame::Presentation &frame,const std::function<XeenLearnedSpellNames()> &prepare,const EnhancedCast &enhanced) {
    if(_busy || !_combat || !_castFrameTicket || !_castFrame || _castFrame!=frame ||
        _castInput!=input || !current(*_castFrameTicket))return false;
    using CI=XeenCombatCastInput;
    const bool quick=std::holds_alternative<QuickFightAction>(action) && !_combat->cast();
    const auto *repeat=std::get_if<RepeatSpellAction>(&action);
    // The star names what it showed; another member or spell is not its turn.
    if(repeat && (!enhanced.on || _combat->cast() || _combat->phase()!=XeenCombatPhase::PlayerReady || repeat->spell!=enhanced.ready))return false;
    const bool begin=(std::holds_alternative<CastSpellAction>(action) || quick || repeat) && !_combat->cast();
    std::optional<CI> response;unsigned index=0;
    if(_combat->cast()) {
        const auto phase=_combat->cast()->phase;
        if(!_combat->cast()->refusal.empty())response=CI::Enter;
        if(const auto *key=std::get_if<DialogKeyAction>(&action)) {
            if(key->key==27)response=CI::Escape;
            if(phase==XeenCombatCastPhase::Items && key->key>=2000 && key->key<2036) {response=CI::Item;index=key->key-2000;}
            if(phase==XeenCombatCastPhase::Element)if(const auto element=xeenElementSelection(key->key)) {response=CI::Element;index=*element;}
            if(key->key=='n')response=CI::New;
            if(key->key=='c' && phase==XeenCombatCastPhase::Confirm)response=CI::Enter;
            if((key->key=='s' || key->key==13) && phase==XeenCombatCastPhase::Learned)response=CI::Select;
            if(key->key==InputKey::Up)response=CI::Up;
            if(key->key==InputKey::Down)response=CI::Down;
            if(key->key==InputKey::PageUp)response=CI::PageUp;
            if(key->key==InputKey::PageDown)response=CI::PageDown;
            if(key->key>='0' && key->key<='9' && phase==XeenCombatCastPhase::Learned){response=CI::SelectRow;index=key->key=='0'?9:key->key-'1';}
            if(key->key>=InputKey::F1 && key->key<InputKey::F1+6 && phase==XeenCombatCastPhase::PartyTarget) {
                unsigned slot=key->key-InputKey::F1;const auto mask=_combat->participants();
                for(unsigned i=0;i<6;++i)if(mask&(1u<<i)){if(!slot){response=CI::PartyTarget;index=i;break;}--slot;}
            }
        }
        if((std::holds_alternative<AcknowledgeAction>(action) && phase==XeenCombatCastPhase::Result) ||
            (phase==XeenCombatCastPhase::Result && std::holds_alternative<InteractionAction>(action)))response=CI::Enter;
        if(std::holds_alternative<CancelInteractionAction>(action))response=CI::Escape;
        if(const auto *nav=std::get_if<NavigationAction>(&action)) {
            if(*nav==NavigationAction::MoveForward)response=CI::Up;
            if(*nav==NavigationAction::MoveBackward)response=CI::Down;
        }
        if(phase==XeenCombatCastPhase::PartyTarget)if(const auto *member=std::get_if<SelectMemberAction>(&action)) {
            unsigned slot=unsigned(member->partyIndex);const auto mask=_combat->participants();
            for(unsigned i=0;i<6;++i)if(mask&(1u<<i)) {if(!slot) {response=CI::PartyTarget;index=i;break;}--slot;}
        }
        if(phase==XeenCombatCastPhase::Enemy) {
            if(const auto *row=std::get_if<SelectInventorySlotAction>(&action)){response=CI::EnemyTarget;index=unsigned(row->slot);}
            if(const auto *row=std::get_if<SelectCombatTargetAction>(&action)){response=CI::EnemyTarget;index=row->row;}
        }
        if(phase==XeenCombatCastPhase::Result && (_combat->cast()->result.failed || _combat->cast()->information))response=CI::Enter;
    }
    // M124 Enhanced: what follows the first step, on the condition it needs.
    struct Step {CI input;unsigned index=0;};
    std::vector<Step> next;
    std::optional<unsigned> wanted; // The spell slot to be made ready on the way.
    if(repeat)next={{CI::Enter}};
    if(const auto cast=_combat->cast();cast && enhanced.on && !cast->quick && cast->phase==XeenCombatCastPhase::Learned && cast->refusal.empty()) {
        const auto rows=XeenLearnedSpellRules::castRows(_party.roster.at(cast->owner),_party.encounterContext->year,_camera.mapId);
        const auto *key=std::get_if<DialogKeyAction>(&action);
        if(const auto *twice=std::get_if<ItemGestureAction>(&action)) {
            const auto row=twice->kind==ItemGestureAction::Kind::DoubleClick?enhanced.row(twice->item):std::nullopt;
            if(!row)return false;
            response=CI::SelectRow;index=unsigned(*row-cast->top);wanted=unsigned(rows.at(*row));
            next={{CI::Select},{CI::Enter}};
        } else if(const auto *scroll=std::get_if<ListScrollAction>(&action)) {
            if(scroll->list!=enhanced.list)return false;
            response=CI::ScrollTo;index=unsigned(std::min(scroll->first,rows.size()));
        } else if(key && key->key=='c') {
            if(cast->selection && *cast->selection<rows.size()) {response=CI::Select;wanted=unsigned(rows[*cast->selection]);}
            else response=CI::Escape;
            next={{CI::Enter}};
        } else if(response==CI::Escape)next={{CI::Escape}};
        else if(response==CI::New) {response=CI::Escape;next={{CI::New}};}
    }
    // A window that the Original left on its Cast panel finds the list again.
    if(const auto cast=_combat->cast();cast && enhanced.on && !cast->quick && cast->phase==XeenCombatCastPhase::Confirm && !response)response=CI::List;
    if(!begin && !response)return false;
    Busy busy(_busy);
    auto source=*_castFrameTicket->combat;
    _castFrame.reset();_castFrameTicket.reset();_castInput=0; // Consume before any provider.
    XeenCombat::CastResponse authorization(source);
    if(quick) {
        const auto &c=_party.party.member(_party.roster,_combat->participant());
        const auto check=XeenLearnedSpellRules::quickSpellCheck(c,_party.purse->gems);
        using Q=XeenQuickSpellCheck;
        if(check!=Q::Supported) {
            if(check==Q::Unsupported) {_combatCastRefusal="Quick Fight Cast: spell not supported yet";return true;}
            auto skipped=_combat->command(source,XeenCombatCommand::Skip);
            if(!acceptCombatResult(skipped))return false;
            if(check==Q::InsufficientSp || check==Q::InsufficientGems || check==Q::CombatForbidden)fmEffect(21);
            _combatCastRefusal=check==Q::InsufficientSp?"Quick Fight Cast: not enough Spell Points":check==Q::InsufficientGems?"Quick Fight Cast: not enough gems":check==Q::CombatForbidden?"Quick Fight Cast: cannot cast while engaged":"";
            scheduleCombat(_lastTime);return true;
        }
    }
    auto result=begin ? (quick?_combat->beginCast(authorization,prepare,true):_combat->beginCast(authorization,prepare)) :
        _combat->respondCast(authorization,*response,index,prepare);
    if(quick && _combat->cast() && result.status!=XeenCombatStatus::Refused) {
        XeenCombat::CastResponse confirm(_combat->ticket());
        result=_combat->respondCast(confirm,CI::Enter,0,prepare);
    }
    // Each step has a fresh ticket and runs only from the state it expects.
    for(const auto &step:next) {
        const auto cast=_combat->cast();
        if(result.status!=XeenCombatStatus::Advanced || !cast || !cast->refusal.empty() ||
            cast->phase!=(step.input==CI::Select?XeenCombatCastPhase::Learned:XeenCombatCastPhase::Confirm) ||
            (step.input==CI::Enter && wanted && cast->slot!=*wanted))break;
        XeenCombat::CastResponse follow(_combat->ticket());
        result=_combat->respondCast(follow,step.input,step.index,prepare);
    }
    if(const auto cast=_combat->cast();cast && enhanced.on && !cast->quick && cast->phase==XeenCombatCastPhase::Confirm &&
        result.status==XeenCombatStatus::Advanced) {
        XeenCombat::CastResponse list(_combat->ticket());
        result=_combat->respondCast(list,CI::List,0,prepare);
    }
    if(result.status==XeenCombatStatus::Refused) {
        _combatCastRefusal=result.failure==XeenCombatFailure::Preparation ? "Unable to prepare the spell. Press C to retry." : "This spell is not supported yet here.";
        return true;
    }
    _combatCastRefusal.clear();
    if(!acceptCombatResult(result))return false;
    if(_combat->cast() && _combat->cast()->quick && _combat->cast()->phase==XeenCombatCastPhase::Result && !_combat->cast()->result.failed && !_combat->cast()->information) {
        observeCombat();if(!acceptCombatResult(_combat->finishCast(_combat->ticket())))return false;
    }
    if(begin || !_combat->cast()) {_castProjectile.reset();_castProjectileDeadline.reset();}
    if(_combat->cast() && (_combat->cast()->phase==XeenCombatCastPhase::Projectile ||
        _combat->cast()->phase==XeenCombatCastPhase::Result))observeCombat();
    scheduleCombat(_lastTime);return true;
}

std::optional<std::pair<unsigned,bool>> XeenEncounterFlow::rangedPortrait() const {
 if(_combat)return _combat->rangedPortrait();
 return _regionalWork && _regionalWork->opportunity?_regionalWork->opportunity->portrait():std::nullopt;
}

void XeenEncounterFlow::scheduleCombat(std::uint64_t now) {
	_scheduleAfterFrame = true;
	_deadline.reset();
	if (!terminal() && _combat->pending() != XeenCombatWork::None) {
        const auto stage=_combat->result().attackStage;
        _deadline=(stage==XeenCombatAttackStage::MonsterDamageOverlay || stage==XeenCombatAttackStage::MonsterDamageHold)?now:counterDeadline(now,2);
    }
}
void XeenEncounterFlow::presented(const Ticket &entry) {
	if (!_combat || !_scheduleAfterFrame || terminal()) return;
	std::uint64_t now;
	if (!prepareTime(entry,now)) {
		if (current(entry)) fail(entry,XeenEncounterStop::Preparation);
		throw std::runtime_error("Combat frame scheduling failed");
	}
	_lastTime=now;
	projectilesPresented();
	_combat->attackPresented(*entry.combat,now);
	_combat->castPresented(*entry.combat,now);
	castProjectilePresented();
	scheduleCombat(now);
	if (_appearanceAfterFrame) {
		_cosmeticDeadline = counterDeadline(now,2);
		_appearanceAfterFrame = false;
	}
	_scheduleAfterFrame=false;
}
bool XeenEncounterFlow::acceptCombatResult(const XeenCombatResult &result) {
	if (result.status == XeenCombatStatus::Stale) {
		_combatOperationStale = true;
		return false;
	}
	if (result.status == XeenCombatStatus::Refused) return false;
	const auto &adopted = _combat->result();
	if (result.status != adopted.status || result.phase != adopted.phase || result.work != adopted.work ||
		result.revision != adopted.revision || result.generation != adopted.generation)
		throw std::logic_error("Combat operation result was not adopted");
	if(result.needsRest)_needsRestNotice=true;
	if(result.ranged) observeRanged(result.ranged);
	return true;
}
bool XeenEncounterFlow::handoffCombat() {
	if (_combat->phase() == XeenCombatPhase::Engaged) {
		if (!acceptCombatResult(_combat->beginCombat(_combat->ticket()))) return false;
        // Result generations belong to one Combat instance. A new episode
        // must not inherit a previous episode's duplicate-feedback binding.
        _feedbackGeneration.reset();_castProjectile.reset();_castProjectileDeadline.reset();
        _world.scenePresentation().splats={};
		_deadline.reset();
	}
	return true;
}
bool XeenEncounterFlow::observeCombat() {
	const auto &r = _combat->result();
	if (r.xpCount) _combatAward = r;
	if (r.operation == XeenCombatOperation::PlayerAttack || r.operation == XeenCombatOperation::Cast || r.operation == XeenCombatOperation::Block ||
		r.operation == XeenCombatOperation::PlayerRun || r.operation == XeenCombatOperation::FinishDisengagement ||
		r.operation == XeenCombatOperation::EnemyAttack) _combatObservation = r;
	// Only a published attack starts an effect. Pending RNG prefixes, retained
	// feedback, round work and redraws cannot restart it.
	if(r.attackStage==XeenCombatAttackStage::MonsterPose1 || r.attackStage==XeenCombatAttackStage::MonsterPose2) {
        if(r.attackStage==XeenCombatAttackStage::MonsterPose1 && _fmAttackGeneration!=r.generation && r.actingMonster) {
            _fmAttackGeneration=r.generation;
            const auto &actor=_world.sessionState().regionalActors(r.actingMonster->mapId).at(r.actingMonster->recordIndex);
            fmEffect(actor.statistics->raw[0x32]);
            const auto &record=*actor.statistics;
            const auto end=std::find(record.raw.begin()+0x33,record.raw.end(),0);
            const std::string voice(record.raw.begin()+0x33,end);
            digitalStop();
            digitalSample(voice+".voc",xeenMapResources(r.actingMonster->mapId).voices);
        }
		_appearanceIdentity=r.actingMonster;
		_frame=r.attackStage==XeenCombatAttackStage::MonsterPose1?8:9;
		_appearanceStep=r.attackStage==XeenCombatAttackStage::MonsterPose1?0:1;
		_appearanceAfterFrame=true;return true;
	}
    if(r.attackStage==XeenCombatAttackStage::MonsterDamageOverlay || r.attackStage==XeenCombatAttackStage::MonsterDamageHold) {
        if(r.attackStage==XeenCombatAttackStage::MonsterDamageOverlay) {
            auto &presentation=_world.scenePresentation();presentation.clearDamage();
            const auto &actor=_world.sessionState().regionalActors(r.actingMonster->mapId).at(r.actingMonster->recordIndex);
            presentation.portraitDamage(*r.targetOwner,xeenPortraitDamageFrame(actor.statistics->raw[29]));
        }
        return true;
    }
	if (r.attackOutcome == XeenCombatAttackOutcome::Pending) return false;
    if(!_feedbackGeneration || *_feedbackGeneration!=r.generation) {
        _feedbackGeneration=r.generation;
        auto &presentation=_world.scenePresentation();
        if(r.operation==XeenCombatOperation::EnemyAttack && r.actingMonster && !r.portraitDamageSequence) {
            const auto &actor=_world.sessionState().regionalActors(r.actingMonster->mapId).at(r.actingMonster->recordIndex);
            const auto frame=xeenPortraitDamageFrame(actor.statistics->raw[29]);
            for(unsigned i=0;i<r.injuryCount;++i)presentation.portraitDamage(r.injury(i).owner,frame,_lastTime);
        }
        if(r.operation==XeenCombatOperation::PlayerAttack && r.damage-r.elementalDamage>0 && r.attackStage==XeenCombatAttackStage::PreHp)
            presentation.hitSplat(_hitRow,r.damage,0,_hitAlternatePosition,_lastTime,r.elementalFrame,r.elementalDamage);
        if(r.operation==XeenCombatOperation::PlayerAttack && r.damage>0 && !r.actorHpAfter &&
            r.attackStage==XeenCombatAttackStage::None)presentation.splats[_hitRow]={};
        if(r.operation==XeenCombatOperation::Cast && _combat->cast()) {
            const auto cast=_combat->cast()->result; // cast() returns a copy.
            if((XeenLearnedSpellRules::target(cast.spell)==XeenSpellTarget::Contact) && _combat->cast()->phase==XeenCombatCastPhase::Projectile) {
                _castProjectile=XeenProjectileAppearance{false,_combat->cast()->projectileRow,0,3,{},_combat->cast()->projectile};
                _castProjectile->active=_combat->cast()->projectileRow<=3;
                _castProjectileDeadline.reset();
                _castProjectile->target=r.targetMonster;
            }
            if(!cast.failed && !cast.refunded && cast.spell!=unsigned(XeenLearnedSpell::MoonRay))
                for(unsigned i=0;i<cast.count;++i) {
                    const auto &e=cast.effects[i];
                    if(e.healing)presentation.spellEffect(e.owner,_lastTime,true);
                }
        }
    }
	if (r.operation==XeenCombatOperation::Cast && _combat->cast()) {
        const auto phase=_combat->cast()->phase;
        if(phase==XeenCombatCastPhase::Projectile || phase==XeenCombatCastPhase::Preparing)return false;
        if(phase==XeenCombatCastPhase::Impact || phase==XeenCombatCastPhase::PostImpact) {
            _appearanceIdentity=r.targetMonster;_frame=r.damage?11:0;
            _appearanceStep=0;_appearanceAfterFrame=true;return true;
        }
    }
	if (r.operation == XeenCombatOperation::PlayerAttack && r.damage > 0 && r.attackStage==XeenCombatAttackStage::PreHp) {
		_appearanceIdentity = r.targetMonster;
		_frame = 11;
		_appearanceStep = 0; _appearanceAfterFrame = true; return true;
	}
	return false;
}
void XeenEncounterFlow::advanceAppearance() noexcept {
	// Pinned animate3d: enemy 8,9,10,10,10,0; physical hit 11
	// for five advances, then 0. One step per observed 100 ms, no backlog.
	if (_frame == 11) {
		if (++_appearanceStep == 5) _frame = 0;
	} else if (_frame >= 8) {
		constexpr std::uint8_t sequence[]{9,10,10,10,0};
		_frame = sequence[_appearanceStep++];
	} else _frame = (_frame + 1) % 8;
}
bool XeenEncounterFlow::handleCombat(const PlayerAction &physical, std::optional<std::uint64_t> cycle) {
    PlayerAction input=physical;
    if(std::holds_alternative<QuickFightAction>(input)) {
        if(!_combat || _combat->phase()!=XeenCombatPhase::PlayerReady || _combat->participant()<0)return false;
        const auto option=_party.party.member(_party.roster,_combat->participant()).quickOption;
        if(option==1)return false;
        input=option==0?PlayerAction{AttackAction{}}:option==2?PlayerAction{BlockAction{}}:PlayerAction{RunAction{}};
    }
    if(std::holds_alternative<RunAction>(input) && _combat && _combat->phase()==XeenCombatPhase::PlayerReady &&
        !_busy && !terminal() && !_combat->cast() && !_combat->runAvailable()) {
        _combatCastRefusal="Run: escape destination not supported yet";return true;
    }
	using P = XeenCombatPhase;
	_combatOperationStale = false;
	if (_busy || terminal()) return false;
	const auto phase = _combat->phase();
	if(_combat->cast())return false;
	const bool command = phase == P::PlayerReady &&
		(std::holds_alternative<AttackAction>(input) || std::holds_alternative<BlockAction>(input) || std::holds_alternative<RunAction>(input));
	const auto *target = phase == P::PlayerReady ? std::get_if<SelectCombatTargetAction>(&input) : nullptr;
    const auto *rotation=phase==P::PlayerReady ? std::get_if<NavigationAction>(&input) : nullptr;
    if(rotation && *rotation!=NavigationAction::TurnLeft && *rotation!=NavigationAction::TurnRight)rotation=nullptr;
	if (!command && !target && !rotation) return false;
	Busy busy(_busy);
	const auto entry = ticket();
	std::uint64_t now;
	if (!prepareTime(entry,now)) {
		if (!current(entry) && !terminal()) _combatOperationStale = true;
		return !current(entry);
	}
	_lastTime = now;
	if(rotation) {
        if(!acceptCombatResult(_combat->rotate(*entry.combat,*rotation)))return false;
        if(_regionalAutomaticAddress)_regionalAutomaticAddress->direction=_camera.direction;
    } else if (target) {
		if (!acceptCombatResult(_combat->selectTarget(*entry.combat,target->row))) return false;
	} else if (command) {
        if(std::holds_alternative<AttackAction>(input)) {
            const auto rows=_combat->contacts();_hitAlternatePosition=xeenSplatAlternatePosition(rows);
            for(unsigned i=0;i<3;++i)if(rows[i]==_combat->selectedTarget())_hitRow=i;
        }
		if (!acceptCombatResult(_combat->command(*entry.combat,
			std::holds_alternative<AttackAction>(input) ? XeenCombatCommand::Attack : std::holds_alternative<RunAction>(input) ? XeenCombatCommand::Run : XeenCombatCommand::Block))) return false;
	}
	retireCastingFeedback();
	if (!handoffCombat()) return true;
	if (observeCombat()) _cosmeticDeadline = counterDeadline(now,2);
	_inputCycle = cycle;
	_lastTime = now;
	scheduleCombat(now);
	return true;
}
bool XeenEncounterFlow::idleCombat(std::optional<std::uint64_t> cycle) {
	_combatOperationStale = false;
	if (_busy || terminal()) return false;
	Busy busy(_busy);
	const auto entry = ticket();
	std::uint64_t now;
	if (!prepareTime(entry,now)) {
		if (!current(entry) && !terminal()) _combatOperationStale = true;
		return !current(entry);
	}
	const bool due = _deadline && now >= *_deadline && !(cycle && _inputCycle == cycle);
	const bool cosmetic = now >= _cosmeticDeadline;
	bool startedAppearance = false;
	_lastTime = now;
    if(cosmetic && !(cycle && _inputCycle==cycle) && _combat->movementCountdown() && _combat->phase()==XeenCombatPhase::PlayerReady) {
        const auto result=_combat->drawBeat(*entry.combat,now);
        if(result.status!=XeenCombatStatus::Refused) {
            if(!acceptCombatResult(result))return false;
            _cosmeticDeadline=counterDeadline(now,2);scheduleCombat(now);return true;
        }
    }
	if (_combat->cast()) {
        const auto phase=_combat->cast()->phase;
        if(_scheduleAfterFrame)return false;
        if(phase==XeenCombatCastPhase::Result) {
            if(_combat->cast()->result.failed || _combat->cast()->information)return false;
            if(!acceptCombatResult(_combat->finishCast(_combat->ticket())))return false;
            _castProjectile.reset();_castProjectileDeadline.reset();scheduleCombat(now);return true;
        }
        if(phase!=XeenCombatCastPhase::Preparing &&
            (!_castProjectileDeadline || now<*_castProjectileDeadline))return false;
        if(phase!=XeenCombatCastPhase::Preparing && phase!=XeenCombatCastPhase::Projectile &&
            phase!=XeenCombatCastPhase::Impact && phase!=XeenCombatCastPhase::PostImpact) {
            _castProjectile->advance();_castProjectileDeadline.reset();return true;
        }
        const auto result=_combat->serviceCast(*entry.combat,now);
        if(!acceptCombatResult(result))return false;
        // Pinned rangedAttack/attack2 draw row 0, pre-HP row 1, post-HP
        // row 2, and lethal removal row 3. RT_SINGLE then ends the lane.
        // Advance only after its acquired stage successfully publishes.
        if(phase!=XeenCombatCastPhase::Preparing && _castProjectile) {
            if(_combat->cast()->phase==XeenCombatCastPhase::Preparing ||
                (_combat->cast()->phase==XeenCombatCastPhase::Result && (!result.damage || result.actorHpAfter>0)))_castProjectile.reset();
            else {_castProjectile->row=_combat->cast()->projectileRow;_castProjectile->active=(_castProjectile->row<=3);}
            _castProjectileDeadline.reset();
        }
        if(observeCombat())_cosmeticDeadline=counterDeadline(now,2);
        if(_combat->cast() && _combat->cast()->quick && _combat->cast()->phase==XeenCombatCastPhase::Result && !_combat->cast()->result.failed && !_combat->cast()->information) {
            if(!acceptCombatResult(_combat->finishCast(_combat->ticket())))return false;
            _castProjectile.reset();_castProjectileDeadline.reset();
        }
        scheduleCombat(now);return true;
    }
	if (due) {
		if(!_combat->prepareAttackDraw(*entry.combat,now))return false;
		const auto result = _combat->service(*entry.combat);
		if (!acceptCombatResult(result)) return false;
		if (!handoffCombat()) return false;
		_inputCycle = cycle;
		startedAppearance = observeCombat();
		if (startedAppearance) _cosmeticDeadline = counterDeadline(now,2);
		scheduleCombat(now);
	}
	if (cosmetic && !startedAppearance && !terminal()) {
		advanceAppearance();
		_cosmeticDeadline = counterDeadline(now,2);
		// Appearance has its own concrete presentation identity. Retain the
		// gameplay ticket so the acquired frame stays usable during its redraw.
	}
	return due || cosmetic;
}
std::string XeenEncounterFlow::combatNotice() const {
	using P = XeenCombatPhase;
	const auto phase = _combat->phase();
	const auto &r = _combatObservation;
	std::string text = (_combatCastRefusal.empty() ? "T=" : _combatCastRefusal+"\nT=") + std::to_string(_combat->result().minutes) + " | Unsaveable | Esc exits\n";
	auto name = [&](unsigned owner) { return xeenLiteralText(_party.roster.at(owner).name); };
	if (phase == P::Victory) text += "VICTORY\n";
	else if (phase == P::Defeat) text += "DEFEAT - no healing or XP\n";
	else if (phase == P::Failed) text += "FAILED - encounter cannot continue\n";
	else if (phase == P::SupportStopped) text += "SUPPORT STOP - encounter cannot continue\n";
	else if (phase == P::PlayerReady) {
		const auto slot = _combat->participant();
		text += "F" + std::to_string(slot+1) + " " + name(_party.party.activeRosterIds()[slot]) + ": Space Attack / B Block / C Cast\n";
	} else if (phase == P::PendingEnemy) text += "Enemy attack pending (automatic)\n";
	else if (phase == P::PendingRound) text += "Next round pending (automatic)\n";
	else if (phase == P::VictoryAwaitingEnd) text += "Enemy defeated; victory end pending\n";
	else text += "Attack preparation pending (automatic)\n";
	const auto actors = _world.sessionState().monsters(xeenJourneyContent().entry.mapId);
	if (actors.size() > 5) text += actors[5].statistics->name() + " HP " + std::to_string(actors[5].hp) + "\n";
	if (r.operation == XeenCombatOperation::Block && r.actingOwner) text += name(*r.actingOwner) + " blocks.\n";
	if (r.attackOutcome != XeenCombatAttackOutcome::NotApplicable) {
		text += r.actingOwner ? name(*r.actingOwner) : "Enemy";
		if (r.targetOwner) text += " -> " + name(*r.targetOwner);
		if (r.attackOutcome == XeenCombatAttackOutcome::Pending) text += " attack pending\n";
		else if (r.attackOutcome == XeenCombatAttackOutcome::Miss) text += " misses\n";
		else text += " hits: " + std::to_string(r.damage) + " damage\n";
	}
	if (r.critical) text += "Critical: ";
	for (unsigned i=0;i<r.injuryCount;++i) {
		const auto &d=r.injury(i);
		if (i) text += "; ";
		text += "-" + std::to_string(d.amount) + " HP " + std::to_string(d.afterHp);
	}
	if (r.injuryCount || r.critical) text += "\n";
	if (r.armorCount) text += "Changed items: " + std::to_string(r.armorCount) + " slots\n";
	text += "\n"; // Separate retained feedback from the live roster panel.
	for (auto owner:_party.party.activeRosterIds()) {
		const auto &c=_party.roster.at(owner);
		text += name(owner) + " HP " + std::to_string(c.currentHp) + "\n";
		bool condition = false;
		for (unsigned i=0;i<c.conditions.size();++i) if(c.conditions[i]) {
			if (condition) text += " + ";
			// Both flags can survive a critical hit. Keep them visible on the
			// bounded roster row rather than hiding the earlier unconscious flag.
			if (static_cast<XeenCondition>(i) == XeenCondition::Unconscious &&
				c.conditions[static_cast<unsigned>(XeenCondition::Dead)]) text += "Uncon.";
			else text += xeenConditionName(static_cast<XeenCondition>(i));
			condition = true;
		}
		if (!condition) text += "Good";
		if (_combatAward.xpCount) {
			std::uint32_t delta=0;
			for (unsigned i=0;i<_combatAward.xpCount;++i) if (_combatAward.xp[i].owner==owner)
				delta=_combatAward.xp[i].after-_combatAward.xp[i].before;
			text += "\nXP +" + std::to_string(delta);
		}
		text += _combatAward.xpCount ? "\n" : "\n\n";
	}
	if (!text.empty() && text.back() == '\n') text.pop_back();
	return text;
}
}
