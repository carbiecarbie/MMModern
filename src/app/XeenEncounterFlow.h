#ifndef MMODERN_APP_XEEN_ENCOUNTER_FLOW_H
#define MMODERN_APP_XEEN_ENCOUNTER_FLOW_H
#include "games/xeen/XeenProgramState.h"
#include "core/PresentationClock.h"

#include "core/PlayerAction.h"
#include "formats/xeen/XeenMonsterAppearance.h"
#include "games/xeen/XeenActorApproach.h"
#include "games/xeen/XeenCombat.h"
#include "games/xeen/XeenEventPresenter.h"
#include "games/xeen/XeenRestoreGuard.h"
#include "games/xeen/XeenRegionalRules.h"
#include "games/xeen/XeenAntidoteUse.h"
#include "games/xeen/XeenLearnedSpellRules.h"
#include "games/xeen/XeenCombatRules.h"
#include "games/xeen/XeenArmorRepair.h"
#include "games/xeen/XeenServiceDay.h"
#include "games/xeen/XeenTraining.h"
#include "games/xeen/XeenTempleHeal.h"
#include "games/xeen/XeenFoodBank.h"
#include "games/xeen/XeenEquipmentPurchase.h"
#include "games/xeen/XeenRestRules.h"

namespace mmodern {
enum class XeenSceneArchive;
struct XeenBarrierCandidate;
class XeenItemCatalog;

// Borrowed original values for one fresh Journey initialization, never restoration.
struct XeenJourneySetup {
	const std::vector<std::uint8_t> &characters;
	XeenGameplayContext context;
	const std::vector<XeenMonsterRecord> &statistics;
	const XeenEventFile &events;
	std::uint32_t seed;
	XeenRegionalManifest regionalManifest;
	std::optional<XeenPurse> purse;
	std::optional<XeenWorldFlags> worldFlags;
	std::optional<XeenEventTextFile> regionalText;
	std::optional<XeenLearnedSpellNames> learnedNames;
	std::function<XeenLearnedSpellNames()> learnedNamesProvider;
	std::optional<XeenBankBalances> bank;
	std::function<XeenEventFile()> cityEventsProvider;
	// Transient construction choice; never saved. Default retains prepared Journey.
	bool prepared = true;
	std::function<XeenEventFile()> mainlandEventsProvider;
	std::function<XeenEventFile(XeenMapIdentity)> eventsProvider;
	// Developer monster fixture only: a prepared-Journey start other than the
	// entry, inside the mainland component. Never saved as a setting.
	std::optional<XeenCamera> start;
	// Isolated, unsaveable Event developer session. Only map admission changes;
	// resource binding, party rules, RNG and publication checks remain ordinary.
	std::optional<XeenCamera> eventFixture;
    // Immutable resource bank for a first cross-side arrival; never serialized.
    std::vector<XeenMonsterRecord> darksideStatistics;
};
struct XeenJourneyRestoreTag {};

// Binds the session world to the running program's pending treasure.
XeenProgramState &xeenBorrowProgram(XeenProgramState &, XeenWorld &);
// Bounded coordinator. World/party/camera and the normalized clock remain borrowed.
class XeenEncounterFlow {
public:
	struct Ticket { XeenEncounterState state; std::uint64_t generation; std::optional<XeenCombat::Ticket> combat;
		std::uint64_t boundaryGeneration = 0; };
	XeenEncounterFlow(XeenProgramState &, XeenWorld &, XeenPartyState &, XeenCamera &, XeenGameFlags &,
		const XeenEventPresenter::Clock &, const XeenJourneySetup &, const PresentationClock::Source * = nullptr);
	XeenEncounterFlow(XeenProgramState &, XeenWorld &, XeenPartyState &, XeenCamera &, XeenGameFlags &,
		const XeenEventPresenter::Clock &, XeenJourneyRestoreTag, const PresentationClock::Source * = nullptr);
	~XeenEncounterFlow();
	bool journeyQuiet() const noexcept;
	bool journeyMutable() const noexcept;
    bool journeyNavigationReady() const noexcept;
	std::uint64_t holdJourneyWork(XeenCombatBoundary::Work);
	void releaseJourneyWork(XeenCombatBoundary::Work, std::uint64_t);
	void holdJourneyFrame();
	void journeyRead(const std::function<void()> &);
	std::string journeyInspection() const;
	bool journey() const noexcept { return _journey; }
	Ticket beginJourneySave(bool inn=false);
	bool journeySaveCurrent(const Ticket &) const noexcept;
	bool endJourneySave(const Ticket &) noexcept;
	XeenRestoreGuard &journeySavePreimage() { return *_journeyPreimage; }
	std::shared_ptr<XeenRestoreGuard> retainSavePreimage() const { return _journeyPreimage; }
	const std::string &journeyRefusal() const noexcept { return _journeyRefusal; }
	XeenEncounterResult journeyAction(const Ticket &, XeenEncounterAction);
	XeenEncounterResult journeyPulse(const Ticket &);
	XeenEquipmentResult journeyEquipment(const Ticket &, std::size_t, XeenInventoryCategory, std::size_t, XeenEquipmentOperation, bool swap=false);
	bool journeyExchange(const Ticket &,std::size_t,std::size_t,std::uint64_t inventoryLease);
    bool journeyDismiss(const Ticket &,std::size_t);
    bool signIn();
    bool innMembership(const Ticket &,std::vector<std::uint8_t>);
    // Publish both halves of one roster record and membership as one successor.
    bool innRecord(const Ticket &,XeenCharacter,XeenCombatInputs,std::vector<std::uint8_t>);
    std::optional<std::array<int,7>> innRoll(const Ticket &);
    void innLeaving();
    void innReturn();
	bool rememberSpell(const Ticket &,std::size_t,unsigned);
	bool configureQuickFight(const Ticket &,std::size_t);
	bool toggleAutomap(const Ticket &);
 bool configureSound(const Ticket &,XeenSoundOptions);
	// Control panel Mr Wizard outside combat; false refuses with nothing published.
	bool mrWizard(const Ticket &);
	// In combat it only ends the fight; the town load follows caller 4.
	bool combatMrWizard(const Ticket &);
	XeenTransferResult journeyTransfer(const Ticket &, std::size_t, std::size_t, XeenInventoryCategory, std::size_t);
	bool journeyDiscard(const Ticket &,std::size_t,XeenInventoryCategory,std::size_t,const XeenItem &);
	struct ItemUseSelection {
		std::uint64_t epoch=0;
		std::array<std::uint8_t,XeenParty::kMaximumVisibleMembers> membership{};
		std::size_t membershipSize=0,sourceIndex=0,slot=0;
		std::uint8_t sourceOwner=0;
		XeenInventoryCategory category=XeenInventoryCategory::Weapons;
		XeenItem record{};
	};
	std::optional<std::uint64_t> beginItemUse(const Ticket &, const ItemUseSelection &, std::uint64_t inventoryLease, std::uint64_t certificateLease,unsigned distance=0);
    bool prepareCombatItem(const ItemUseSelection &,unsigned);
    bool useCombatItem(const Ticket &,const ItemUseSelection &,unsigned);
    void itemTravelRead(const std::function<void()> &);
	bool finishItemUse(const Ticket &, std::uint64_t generation, std::uint64_t inventoryEpoch,
		std::optional<std::size_t> targetIndex, std::uint64_t displayedInput,
		const IndexedFrame::Presentation &selectorFrame);
	bool itemUseActive() const noexcept { return bool(_itemUse); }
	bool castingActive() const noexcept { return bool(_casting); }
	bool castingSettlement() const noexcept { return _castingSettlement; }
	bool castingCommitted() const noexcept { return _casting && _casting->committed; }
	const std::string &castingResult() const noexcept { return _castingResult; }
	bool itemUseReady() const noexcept;
	bool itemUseNeedsTarget() const noexcept;
    bool itemUseNeedsElement() const noexcept;
	bool itemUseFailed() const noexcept { return _itemUse && _itemUse->failed; }
	const std::optional<XeenAntidoteResult> &itemUseResult() const noexcept { return _itemUseResult; }
	bool attachJourney(const Ticket &, const std::function<void()> &prepareSprites);
	bool retireJourney(const Ticket &);
	bool prepareJourneyFrame(const Ticket &, const std::function<void()> &compose, bool cosmetic = false, bool sceneCheck = true);
	bool presentJourney(const Ticket &);
	XeenEncounterFlow(const XeenEncounterFlow &) = delete;
	XeenEncounterFlow &operator=(const XeenEncounterFlow &) = delete;
	Ticket ticket() const noexcept { return {state(), _generation, _combat ? std::optional<XeenCombat::Ticket>{_combat->ticket()} : std::nullopt, _boundary.generation()}; }
	bool canSave() const noexcept { return !_world.developerEventMap() && journeyQuiet(); }
	XeenCombat *combat() noexcept { return _combat.get(); }
	const XeenCombat *combat() const noexcept { return _combat.get(); }
	// Fixed observations for downstream presentation, never continuation authority.
	const XeenCombatResult &combatObservation() const noexcept { return _combatObservation; }
	const XeenCombatResult &combatAward() const noexcept { return _combatAward; }
	XeenCombatResult combatResult() const noexcept { return _combat ? _combat->result() : _retiredCombatResult; }
	XeenCombatBoundary &boundary() noexcept { return _boundary; }
	bool terminal() const noexcept;
	bool combatOperationStale() const noexcept { return _combatOperationStale; }
	void presented(const Ticket &);
	bool current(const Ticket &) const noexcept;
	bool handle(const PlayerAction &, std::optional<std::uint64_t> cycle = {}, std::optional<XeenCombat::Ticket> displayed = {});
	bool idle(std::optional<std::uint64_t> cycle = {});
	bool fail(const Ticket &, XeenEncounterStop = XeenEncounterStop::Reporting) noexcept;
	const XeenEncounterState &state() const noexcept { return _combat ? _combat->approachState() : _state; }
	const XeenEncounterResult &result() const noexcept { return _result; }
	const XeenEncounterResult &actionResult() const noexcept { return _actionResult; }
	unsigned actionPending() const noexcept { return _actionPending; }
	std::uint8_t frame() const noexcept { return _frame; }
	XeenMonsterAppearance appearance() const {
		auto result = _frame < 8 ? XeenMonsterAppearance{_frame} :
			XeenMonsterAppearance{XeenMonsterSpriteKind::Attack, static_cast<std::uint8_t>(_frame - 8)};
		if (_frame >= 8) result.identity = _appearanceIdentity;
        if(_combat && _combat->cast() && _castProjectile && _castProjectile->active) {
            const auto cast=*_combat->cast();
            if(cast.result.spell==unsigned(XeenLearnedSpell::PoisonVolley)) {
                for(unsigned i=0;i<_party.party.size();++i)if(cast.volleyShots&(1u<<i)) {
                    auto projectile=*_castProjectile;projectile.lane=i;result.projectiles.push_back(projectile);
                }
            } else result.projectiles.push_back(*_castProjectile);
        }
        for(const auto &p:_projectiles) if(p.active) result.projectiles.push_back(p);
        if(_combat) {
            result.impactSnapshot=_combat->attackImpactSnapshot();
            if(!result.impactSnapshot)result.impactSnapshot=_combat->castImpactSnapshot();
        }
        if(_shoot && _shoot->stage==XeenShootCandidate::Stage::PostImpact)result.impactSnapshot=_shoot->bound;
        if(!result.projectiles.empty()) result.projectile=result.projectiles.front();
		return result;
	}
	std::optional<std::uint64_t> deadline() const noexcept { return _deadline; }
	std::uint64_t cosmeticDeadline() const noexcept { return _cosmeticDeadline; }
	std::string notice() const;
	std::string playerNotice() const;
private:
    void fmEffect(unsigned) noexcept;
    void fmEffectAfterFrame(unsigned id) noexcept {_fmAfterFrame=id;}
    std::optional<unsigned> _fmAfterFrame;
    void fmStepEffect() noexcept {_program.steppingFx^=1;fmEffect(7+_program.steppingFx);}
    void fmWeaponEffect();
    void digitalSample(const std::string &,XeenSceneArchive,std::optional<std::uint64_t> now={});
    void mixer(unsigned level,std::uint64_t now);
    void digitalStop();
    void digitalMiss();
    void eventVoice(unsigned);
    void fmSelectWeapon(unsigned id) noexcept {_program.attackWeapon=id;}
    unsigned weaponSelector() const noexcept {return _program.attackWeapon;}
	void recordJourneyStep();
	friend class XeenEventFlow;
    friend struct XeenInnTestAccess;
	friend struct XeenRestTestAccess;
	friend struct XeenPartyInterfaceTestAccess;
	friend struct XeenTemplePriceStateTestAccess;
	friend struct XeenTrainingTestAccess;
    friend struct XeenEntranceTestAccess;
    friend struct XeenDigitalSitesTestAccess;
	friend struct XeenMonsterTestAccess;
	friend struct XeenPurchaseTestAccess;
	friend struct XeenCombatPresentationTestAccess;
	friend struct XeenMonsterAbilityTestAccess;
    friend struct XeenEventDispatchTestAccess;
	bool _trainingEventSettlement=false;
	bool _smithEventSettlement=false;
    std::optional<Ticket> _castFrameTicket;
    IndexedFrame::Presentation _castFrame;
    std::uint64_t _castInput=0;
    std::string _combatCastRefusal;
	bool _needsRestNotice=false, _manualStepPendingReset=false;
	struct RestContinuation {
	 XeenPartyOrder owners{};
	 enum class Phase { Confirm, Refused, Charges, Remainder, Dream, Recovery, Complete };
	 Phase phase=Phase::Charges;
	 unsigned charges=0, consumed=0;
     enum class Dream { FadeOutGameplay, FadeInDream, BeforeDreams, Dreams, Laff, AfterLaff, FadeOutDream, FadeInGameplay };
     Dream dreamPhase=Dream::FadeOutGameplay;
     unsigned fadeStep=0;
     std::array<std::uint64_t,2> sampleDurations{};
     std::uint64_t dreamDeadline=0;
     bool dreamFade() const noexcept {
      return dreamPhase==Dream::FadeOutGameplay || dreamPhase==Dream::FadeInDream ||
       dreamPhase==Dream::FadeOutDream || dreamPhase==Dream::FadeInGameplay;
     }
     bool dreamScene() const noexcept {return dreamPhase!=Dream::FadeOutGameplay && dreamPhase!=Dream::FadeInGameplay;}
     unsigned dreamScale() const noexcept {
      if(!dreamFade())return 128;
      return dreamPhase==Dream::FadeOutGameplay || dreamPhase==Dream::FadeOutDream?128-4*fadeStep:4*fadeStep;
     }
	 std::optional<XeenTerrainArrivalCandidate> terrain;
	 std::string refusal;
	 bool starving=false, presented=false, shelter=false;
	 std::uint64_t deadline=0;
	 XeenCombatRandom random;
	 std::optional<XeenConditionTimeCandidate> time;
	 std::optional<XeenRestRecovery> recovery;
	 IndexedFrame dream, background;
	};
	std::unique_ptr<RestContinuation> _rest;
	std::optional<XeenTerrainArrival> _terrainFall;
	bool _terrainDead=false;
	void beginTerrainTransition();
	void settleManualStep(bool needsRest) noexcept;
	bool beginRest(const std::function<IndexedFrame()> &,const std::function<std::array<std::uint64_t,2>()> &,bool shelter=false);
	bool respondRest(const PlayerAction &);
	bool serviceRest();
	void restPublication();
    void authorizeCombatCastFrame(const Ticket &,std::uint64_t,const IndexedFrame::Presentation &);
    // `ready` is the acting member's spell as the star names it; with M124
    // Enhanced the window stays on its list and one action takes several steps.
    struct EnhancedCast {
        bool on=false;
        std::uint64_t ready=0,list=0; // The star's spell and the shown list.
        std::function<std::optional<std::size_t>(std::uint64_t spell)> row; // Its shown row, if any.
    };
    bool respondCombatCast(const PlayerAction &,std::uint64_t,const IndexedFrame::Presentation &,
        const std::function<XeenLearnedSpellNames()> &,const EnhancedCast &);

	// Exact immutable value binding of the complete prepared obligation. This
	// never generates stock and cannot adopt later provider-mutated candidates.
	struct SmithDepartureBinding {
		XeenGameplayContext beforeContext,endingContext;
		XeenServiceEconomy beforeEconomy,endingEconomy;
		XeenJourneyRandomState beforeRandom,endingRandom;
		bool triggered;
		explicit SmithDepartureBinding(const XeenServiceDayCandidate &day):
			beforeContext(day.beforeContext()),endingContext(day.context()),beforeEconomy(day.beforeEconomy()),
			endingEconomy(day.economy()),beforeRandom(day.beforeRandom()),endingRandom(day.continuation()),triggered(day.triggered()) {}
		bool matches(const XeenServiceDayCandidate &day) const {
			return day.reservationReady() && beforeContext==day.beforeContext() && endingContext==day.context() &&
				beforeEconomy==day.beforeEconomy() && endingEconomy==day.economy() &&
				beforeRandom==day.beforeRandom() && endingRandom==day.continuation() && triggered==day.triggered();
		}
	};
	struct SmithContinuation {
		std::uint64_t lease=0, input=0, operation=0, reservation=0;
		IndexedFrame::Presentation frame;
		std::uint8_t owner=0, slot=0;
		XeenInventoryCategory category=XeenInventoryCategory::Armor;
		XeenItemService itemAction=XeenItemService::Fix;
		bool quoted=false, departed=false, published=false, buy=false,temple=false,paid=false,mapReloaded=false;
		std::uint8_t serviceAction=1,donationCounter=0;
        bool boughtDrink=false,templeBlessed=false,burpPending=false;
        XeenTempleSurcharges templePrices;
        std::uint64_t templePriceRevision=0;
		XeenArmorRepairCandidate result;
		XeenTempleHealResult healResult;
		std::unique_ptr<XeenTempleHealCandidate> healPending;
		std::unique_ptr<XeenServiceDayCandidate> templeUpgrade;
		std::unique_ptr<XeenEquipmentPurchaseCandidate> purchase;
		std::uint64_t quoteOperation=0, quoteReservation=0;
		std::unique_ptr<XeenServiceDayCandidate> departure;
		std::optional<SmithDepartureBinding> binding;
	};
	std::unique_ptr<SmithContinuation> _smith;
	std::unique_ptr<SmithContinuation> _smithPreparation;
	struct TrainingContinuation {
		std::uint64_t lease=0,input=0,operation=0;
		IndexedFrame::Presentation frame;
		std::uint8_t owner=0;
		std::bitset<30> trained;
		bool quoted=false,departed=false,published=false,mapReloaded=false;
		XeenTrainingResult result;
		std::unique_ptr<XeenServiceDayCandidate> departure,nextDeparture;
		std::unique_ptr<XeenTrainingCandidate> pending;
	};
	std::unique_ptr<TrainingContinuation> _training,_trainingPreparation;
	std::function<void(XeenTrainingBoundary)> _trainingBoundary;
	void checkTrainingBoundary(XeenTrainingBoundary);
	bool beginTraining(const std::function<void()> &);
	bool serviceTrainingPreparation();
	void authorizeTrainingFrame(std::uint64_t,const IndexedFrame::Presentation &);
	bool consumeTrainingFrame(std::uint64_t,const IndexedFrame::Presentation &);
	void quoteTraining(std::size_t);
	void confirmTraining();
	bool serviceTrainingLevel();
	bool departTraining();
	void advanceTraining() noexcept;
	std::function<void(XeenSmithBoundary)> _smithBoundary;
	void checkSmithBoundary(XeenSmithBoundary);
	bool beginSmith(const std::function<void()> &,std::uint8_t action=1);
	void buyFood();
    XeenSimpleServiceOutcome simpleService(std::size_t member,char action);
    bool buySpell(std::size_t member,std::size_t slot);
	void transferBank(bool withdrawal,bool gems,std::uint64_t amount);
	bool serviceSmithPreparation(std::uint64_t &uiTempleRevision);
    const XeenTempleSurcharges &templePrices(const XeenTempleSurcharges *settledRow=nullptr,
        std::uint64_t settledRevision=0) const;
	void authorizeSmithFrame(std::uint64_t,const IndexedFrame::Presentation &);
	bool consumeSmithFrame(std::uint64_t,const IndexedFrame::Presentation &);
	void quoteSmith(std::size_t,std::size_t,XeenInventoryCategory=XeenInventoryCategory::Armor,XeenItemService=XeenItemService::Fix);
	void quoteSmithBuy(std::size_t,XeenInventoryCategory,std::size_t);
	void confirmSmith();
	void confirmSmithBuy();
	void quoteTempleHeal(std::size_t);
	bool confirmTempleHeal();
	bool serviceTempleHeal();
	void cancelTempleHeal();
	void advanceSmith() noexcept;
	void checkSmithReservation();
	bool departSmith();
	void publishServiceAnimationRandom(const XeenJourneyRandomState &,const XeenJourneyRandomState &);
	void reloadServiceMap();
	bool beginCasting(const Ticket &);
	void authorizeCastingFrame(const Ticket &, std::uint64_t, const IndexedFrame::Presentation &);
	bool castingFrameCurrent(std::uint64_t, const IndexedFrame::Presentation &) const noexcept;
	bool cancelCasting(const Ticket &, std::uint64_t, const IndexedFrame::Presentation &);
	bool confirmCasting(const Ticket &, std::size_t casterIndex, std::size_t slot,
		std::uint64_t, const IndexedFrame::Presentation &,unsigned distance=0);
	bool respondCastingTarget(const Ticket &, std::optional<std::size_t> targetIndex,
		std::uint64_t, const IndexedFrame::Presentation &);
	bool publishAwaken(const Ticket &);
	void adoptJourneyFlowBorrow();
	void beginJourneyEvent(bool barrier=false);
	std::optional<std::pair<unsigned,bool>> rangedPortrait() const;
	void publishBarrierInjury(const Ticket &, const XeenTypedDamageCandidate &, const XeenJourneyRandomState &);
	void publishBarrier(const Ticket &, XeenWorld &, const XeenRestoreGuard &, const XeenBarrierCandidate &, const XeenGameplayContext &, std::uint64_t now, bool dailyReset);
	void endJourneyEvent();
	void publishArrival(const XeenActorView &) noexcept;
	XeenJourneyActivity _saveActivity=XeenJourneyActivity::Quiet;
	bool journeyEvent() const noexcept { return _journey && _world.sessionState().journeyActivity() == XeenJourneyActivity::Event; }
	std::uint64_t _eventLease = 0;
	bool _journey = false;
	bool _journeyFramePrepared = false, _journeyFrameRetry = false;
	std::string _journeyRefusal;
	std::unique_ptr<XeenRegionalActionCandidate> _regionalWork;
 bool _doorAcquired=false;
 std::uint64_t _doorDeadline=0;
    struct ItemSpellWork {
        std::size_t member=0;
        bool selected=false;
        std::optional<XeenSpellItemSelection> selection;
        std::optional<XeenItemSpellPreparation> preparation;
    };
    bool respondSpellItem(const Ticket &,std::optional<XeenSpellItemSelection>,std::uint64_t,const IndexedFrame::Presentation &);
    bool serviceSpellItem();
	struct ItemUseContinuation {
		std::uint64_t generation=0,lease=0,epoch=0;
		std::uint64_t selectorInput=0;
		std::optional<Ticket> selectorTicket;
		IndexedFrame::Presentation selectorFrame;
		std::uint8_t sourceOwner=0,spentCharge=0;
		std::size_t slot=0;
		bool exhausted=false,ready=false;
		bool effectDone=false,failed=false,automaticArrival=false;
        bool fmRequested=false;
        bool shelterPending=false;
        bool targetPending=false;
        std::optional<std::size_t> targetIndex;
		std::optional<XeenLearnedSpell> spell;
		std::optional<XeenCamera> jumpDestination;
        std::optional<XeenSpellInformation> information;
        std::optional<ItemSpellWork> itemSpell;
		std::unique_ptr<XeenShootCandidate> projectile;
		std::vector<XeenProjectileAppearance> appearances;
		std::unique_ptr<XeenRegionalActionCandidate> opportunity;
	};
	std::unique_ptr<ItemUseContinuation> _itemUse;
	struct CastingContinuation {
		XeenPartyOrder owners{};
		std::uint64_t lease=0, generation=0, displayedInput=0;
		IndexedFrame::Presentation displayedFrame;
		std::uint8_t casterOwner=0, slot=0;
		XeenLearnedSpell spell=XeenLearnedSpell::Awaken;
		std::int16_t originalSp=0;
		bool committed=false,effectDone=false,failed=false;
        bool fmRequested=false;
        bool shelterPending=false;
        bool targetPending=false;
        std::optional<std::size_t> targetIndex;
		std::optional<XeenCamera> jumpDestination;
        std::optional<XeenSpellInformation> information;
        std::optional<ItemSpellWork> itemSpell;
		XeenCombatRandom random;
		std::optional<XeenConditionTimeCandidate> time;
		std::optional<XeenTerrainArrivalCandidate> terrain;
	};
	std::unique_ptr<CastingContinuation> _casting;
	// Input protection outlives spell selection and the time publication.
	// Approach, projectiles and successor presentation retain their existing owners.
	bool _castingSettlement=false;
	void retireCastingFeedback() noexcept { if (!_casting && !_castingSettlement) _castingResult.clear(); }
	std::string _castingResult;
	std::uint64_t _castingGeneration=0;
	bool serviceCasting();
    bool publishCastingTarget();
	std::unique_ptr<XeenShootCandidate> prepareSpellProjectile(XeenLearnedSpell,std::uint8_t,unsigned);
	std::optional<XeenAntidoteResult> _itemUseResult;
	std::uint64_t _itemUseGeneration=0;
	bool authorizeItemUseTarget(const Ticket &, std::uint64_t generation, std::uint64_t inventoryEpoch,
		std::uint64_t displayedInput, const IndexedFrame::Presentation &selectorFrame);
	bool abandonItemUse(const Ticket &, std::uint64_t generation, std::uint64_t inventoryEpoch);
	bool settleItemUse(const Ticket &, std::uint64_t generation, std::uint64_t inventoryEpoch,
		std::optional<std::size_t> targetIndex);
	std::unique_ptr<XeenShootCandidate> _shoot;
	std::vector<XeenProjectileAppearance> _projectiles;
 std::optional<XeenProjectileAppearance> _castProjectile;
 std::optional<std::uint64_t> _castProjectileDeadline;
 void castProjectilePresented() noexcept {
  if(_combat && _combat->cast() && _castProjectile && !_castProjectileDeadline)
   _castProjectileDeadline=_lastTime+100;
 }
	std::uint64_t _projectileDeadline=0;
	std::shared_ptr<const XeenRegionalObservation> _rangedObservation;
	void observeRanged(std::shared_ptr<const XeenRegionalObservation>,const XeenWorld *environment=nullptr,const XeenCamera *position=nullptr);
    void projectilesPresented();
	bool animateProjectiles();
	bool projectilesPending() const noexcept { for(const auto &p:_projectiles)if(p.active)return true;return false; }
	std::optional<XeenTreasureDelivery> _monsterReceipt;
	std::uint64_t _monsterReceiptBase=0;
	std::uint64_t _rewardLease=0;
	bool beginShoot();
	bool serviceShoot();
	bool beginMonsterReward();
	void acknowledgeMonsterReward();
	void advanceMonsterReward();
	bool monsterReward() const noexcept { return _monsterReceipt.has_value(); }
	bool _regionalAutomatic = false;
    enum class EventCallKind { Pass, Caller4, Caller3 };
    EventCallKind _regionalAutomaticKind=EventCallKind::Pass;
    bool _doorTextUp=false; // DS:3066; gameplay entry initializes it, never saved.
    bool _drawnSlot0=false; // Last draw's contact, not the latest monster movement.
    bool _combatDoorText=false, _combatDrawCaller=false;
    bool _postCombatCalls=false;
    bool _combatMrWizard=false; // DOS di=1 (0x2e993): town load owed after caller 4; never saved.
    bool publishMrWizard(bool zeroGems);
    bool mrWizardAfterCombat(const Ticket &);
	std::optional<XeenCombatLocation> _regionalAutomaticAddress;
	bool _shootIntent = false;
    bool _shootDirectCombat = false; // DOS Shoot 0xd5aa, distinct from its preliminary draw.
	std::shared_ptr<XeenRestoreGuard> _journeyPreimage;
	std::shared_ptr<XeenJourneyCapture> _journeyCapture;
	XeenEventFile _journeyEvents;
	std::vector<XeenMonsterRecord> _journeyStatistics;
	std::function<XeenLearnedSpellNames()> _learnedNamesProvider;
	struct SpellMapWork {std::unique_ptr<XeenWorld> world; XeenEventFile events; XeenGameFlags flags;};
    SpellMapWork prepareSpellMap(const XeenSpellTravel &);
    bool initializeBeacon(std::uint8_t owner);
    std::function<XeenEventFile(XeenMapIdentity)> _travelEventsProvider;
    void retainJourney();
	bool journeyCapacity() noexcept;
	bool smithCapacity(unsigned journeySteps,unsigned boundarySteps) const noexcept;
	void closeJourney() noexcept;
	XeenEncounterResult advanceJourney(const Ticket &, std::optional<XeenEncounterAction>);
	bool serviceItemUse();
	bool handleCombat(const PlayerAction &, std::optional<std::uint64_t>);
	bool idleCombat(std::optional<std::uint64_t>);
	bool acceptCombatResult(const XeenCombatResult &);
	void scheduleCombat(std::uint64_t);
	bool handoffCombat();
	std::string combatNotice() const;
	std::string consequenceNotice() const;
	bool observeCombat();
 unsigned _hitRow=0;
 bool _hitAlternatePosition=false;
 std::optional<std::uint64_t> _feedbackGeneration, _fmAttackGeneration;
	void advanceAppearance() noexcept;
	XeenCombatResult _combatObservation, _combatAward, _retiredCombatResult;
	// Presentation-only binding for the already published finish. Never retirement authority.
	std::optional<std::uint64_t> _disengagementNoticeRevision;
	std::optional<XeenCombat::Ticket> _disengagementNoticeCombat;
	bool _scheduleAfterFrame = false, _combatOperationStale = false;
	bool adopt(const XeenEncounterResult &, std::uint64_t generation) noexcept;
	bool prepareTime(const Ticket &, std::uint64_t &now);
	void guardCallback(const Ticket &, const std::function<void()> &);
	void schedule(std::uint64_t now) noexcept;
	XeenProgramState &_program;
	XeenWorld &_world;
	XeenPartyState &_party;
	XeenCamera &_camera;
	XeenGameFlags &_flags;
	const XeenEventPresenter::Clock &_clock;
    const PresentationClock::Source *_nanosecondClock=nullptr;
    std::uint64_t _lastNanoseconds=0;
    std::uint64_t counterDeadline(std::uint64_t milliseconds,unsigned ticks) const {
        const auto sample=_lastNanoseconds/1000000==milliseconds?_lastNanoseconds:PresentationClock::fromMilliseconds(milliseconds);
        return PresentationClock::ceilMilliseconds(PresentationClock::after(sample,ticks));
    }
	const XeenEventFile &_events;
	XeenCombatBoundary _boundary;
	std::unique_ptr<XeenCombat> _combat;
	XeenEncounterState _state;
	XeenEncounterResult _result, _actionResult;
	unsigned _actionPending = 0;
	std::uint64_t _generation = 0, _lastTime = 0, _cosmeticDeadline = 0;
	std::optional<std::uint64_t> _deadline, _inputCycle;
	std::uint8_t _frame = 0;
	std::uint8_t _appearanceStep = 0;
	std::optional<XeenMonsterIdentity> _appearanceIdentity;
	bool _appearanceAfterFrame = false;
	bool _busy = false, _failure = false;
	std::optional<std::pair<int, int>> _attempted;
};
}
#endif
