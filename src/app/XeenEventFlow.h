#ifndef MMODERN_APP_XEEN_EVENT_FLOW_H
#define MMODERN_APP_XEEN_EVENT_FLOW_H
#include "games/xeen/XeenProgramState.h"

#include "app/XeenNavigationFlow.h"
#include "formats/xeen/XeenSpriteDrawOptions.h"
#include "games/xeen/XeenEventPresenter.h"
#include "games/xeen/XeenEventContinuation.h"
#include "games/xeen/XeenWorld.h"
#include "games/xeen/XeenGameFlags.h"
#include "games/xeen/XeenRegionalRules.h"
#include "games/xeen/XeenBarrierRules.h"
#include "games/xeen/XeenInventoryState.h"
#include "games/xeen/XeenDialogView.h"
#include "games/xeen/XeenServiceAnimation.h"
#include "games/xeen/XeenEntranceScene.h"
#include "games/xeen/XeenEquipment.h"
#include "app/XeenEncounterFlow.h"
#include <memory>
#include "core/DamageNumbers.h"
#include "core/EnhancedControls.h"
#include "core/InputContext.h"
#include "games/xeen/XeenTextInput.h"
#include "games/xeen/XeenCharacterCreation.h"
#include "core/PresentationClock.h"
#include "formats/xeen/XeenSpriteDrawOptions.h"

namespace mmodern {

// Presentation/composition boundary shared by Application and integration tests.
// All gameplay state remains owned by the caller's existing session graph.
// The caller's mutable party must outlive this flow and pending presentations.
struct XeenSpellFacts;
class XeenEventFlow {
public:
	struct Composition {
		IndexedFrame frame;
		bool containsOrdinaryAnimation = false;
	};
	using Compose = std::function<Composition(std::uint64_t ordinaryPhase)>;
	using EncounterCompose = std::function<Composition(std::uint64_t ordinaryPhase, XeenMonsterAppearance actorFrame)>;
	using TransitionCompose = std::function<Composition(XeenWorld &, const XeenPartyState &,
		const XeenCamera &, std::uint64_t, XeenMonsterAppearance)>;
	XeenEventFlow(XeenProgramState &program, XeenWorld &world, XeenEventSystem &events,
		XeenPartyState &party, XeenCamera &camera, XeenGameFlags &flags,
		const XeenFontFormat &font, Compose compose,
		XeenEventPresenter::NpcDraw npcDraw = {}, XeenEventPresenter::Clock clock = {},
		XeenEventPresenter::RandomFrame randomFrame = {}, const XeenItemCatalog *catalog = nullptr,
		EncounterCompose encounterCompose = {},
		const XeenJourneySetup *journey = nullptr, TransitionCompose transitionCompose = {},
        const XeenDosText *text = nullptr, PresentationClock::Source presentationClock = {});
	~XeenEventFlow();
	XeenEventFlow(const XeenEventFlow &) = delete;
	XeenEventFlow &operator=(const XeenEventFlow &) = delete;
	IndexedFrame initial();
	// Publication callers capture first, then complete their exploration input.
	IndexedFrame completeExplorationInput();
	IndexedFrame handle(const PlayerAction &action, std::optional<std::uint64_t> displayedInput = {},
		const IndexedFrame::Presentation &inputFrame = {});
	std::optional<std::uint64_t> displayedInput() const noexcept { return _encounter && (journey() || _encounter->combat()) ? std::optional<std::uint64_t>{_inputGeneration} : std::nullopt; }
	// Copies retain the exact immutable published snapshot, including across Flow destruction.
	bool acceptsFrame(const IndexedFrame::Presentation &frame) const noexcept {
		return encounterFrameCurrent() && frame == _frame.presentation() && (!_encounter || frame);
	}
	// Upload candidates and acquired input origins are distinct during cosmetics.
	bool acceptsInputFrame(const IndexedFrame::Presentation &frame) const noexcept {
		return !_fatal && !_handoffPending && encounterFrameCurrent() &&
			frame == _actionableFrame && (!_encounter || frame);
	}
	InputContext inputContext(const IndexedFrame::Presentation &);
    std::uint64_t presentationNow();
    std::optional<std::uint64_t> nextPresentationDeadline();
    std::optional<unsigned> audioLocation() const;
    std::function<IndexedFrame(const XeenPartyState &)> loadInnScreen;
    std::function<IndexedFrame()> loadCreateScreen;
    // The session supplies the panel Save transaction and current selected slot.
    std::function<void()> saveInn;
    std::function<void(std::optional<XeenSaveSnapshot> *)> saveForced;
    std::function<bool(XeenEndingRequest)> writeWon;
    std::optional<XeenEndingRequest> endingRequest() const noexcept {return _ending;}
    std::optional<std::uint32_t> endingScore() const noexcept {return _endingScore;}
    IndexedFrame openInn(bool closing=false);
    bool innOpen() const noexcept { return bool(_innUi); }
	bool journeyInputCurrent(std::optional<std::uint64_t>) const noexcept;
	std::function<void()> prepareJourneySprites;
	std::function<void(IndexedFrame &)> drawSmithArt;
	std::function<void(XeenSmithBoundary)> smithBoundary;
	std::function<void(IndexedFrame &)> drawTrainingArt;
	std::function<void(IndexedFrame &)> drawTempleArt;
	std::function<void(IndexedFrame &)> drawTavernArt,drawBankArt,drawGuildArt;
    std::function<std::vector<std::uint8_t>()> loadSpellDescriptions;
    std::function<std::vector<std::uint8_t>(bool awards)> loadJournalText;
	std::function<std::string(unsigned)> tavernFoodOffer;
    std::function<std::string(std::size_t)> tavernString;
	std::function<void(IndexedFrame &)> drawCombatButtons;
	XeenDialogSpriteDraw drawDialogSprite;
    std::function<void(IndexedFrame &,const char *,unsigned,int,int,int)> drawEntranceSprite;
    std::function<void(std::uint8_t)> loadArenaSprites;
	std::function<std::string(XeenMapIdentity)> mapName;
 // Borrowed from the existing asset owner, before any dialog is presented.
 const XeenDosText *dialogText = nullptr;
 const XeenDosText &dosText() const {
  if(!dialogText)throw std::logic_error("DOS dialog text provider is missing");
  return *dialogText;
 }
	std::function<IndexedFrame()> loadRestDream;
    std::function<std::uint64_t(const char*,XeenSceneArchive)> loadSampleDuration;
    std::function<std::string(unsigned,bool)> loadEntranceCaption;
    std::function<void(IndexedFrame &,const std::string &)> drawEntranceCaption;
	std::function<void(XeenTrainingBoundary)> trainingBoundary;
	// Test-only observation/counterfactual seam; production applies every DOS clear.
    std::function<bool(unsigned)> eventInputClearForAudit;
    std::function<void(unsigned,const std::optional<PlayerAction> &)> observeEventInputClear;
    std::function<void(const PlayerAction &)> observeManualResponse;
    std::function<std::optional<IndexedFrame>(const PlayerAction &)> continueExplorationPanel;
    bool canSave() const noexcept;
	bool serviceSaveBlocked() const noexcept { return _innUi.has_value() || _smithUi.has_value() || _trainingUi.has_value() || _dispatching || _handoffPending || _saving || _fatal; }
	class SaveBoundary {
		friend class XeenEventFlow;
		const XeenEventFlow *owner = nullptr;
		std::uint64_t generation = 0, inventory = 0, input = 0;
		std::uint64_t operation = 0;
		std::optional<XeenEncounterFlow::Ticket> journey;
	};
	SaveBoundary beginSave();
	bool saveCurrent(const SaveBoundary &) const noexcept;
	void endSave();
	void endSave(const SaveBoundary &);
    void commitSavedPlayTime(const SaveBoundary &,std::uint32_t);
    void commitInitialPlayTime(std::uint32_t);
	bool journey() const noexcept { return _encounter && _encounter->journey(); }
	void framePresented(const IndexedFrame::Presentation &, bool deferCosmeticInput = false);
	void completeInputHandoff(const IndexedFrame::Presentation &);
	void closeGameplay() noexcept;
	IndexedFrame refresh(bool reconstruct = false);
	IndexedFrame acceptManual(XeenManualEventResult result);
	IndexedFrame acceptAutomatic(XeenAutomaticEventResult result);
	// Control panel Mr Wizard; empty when it is refused with nothing published.
	std::optional<IndexedFrame> mrWizard();
 bool configureSound(XeenSoundOptions);
	const IndexedFrame &frame() const { return _frame; }
	bool blocksGameplay() const { return _innUi || _innReturnPassPending || _explorationPass || (_encounter && (!journey() || !_encounter->journeyQuiet())) ||
		_pending.has_value() || _dispatching || _saving || _handoffPending || inventoryOpen() || _summary || _fatal; }
	const XeenEncounterFlow *encounter() const noexcept { return _encounter.get(); }
	void beginCycle(std::uint64_t cycle);
	bool encounterFrameCurrent() const noexcept;
	void failEncounterHandoff(const XeenEncounterFlow::Ticket &) noexcept;
	// Fault/observer seam immediately before the actual fallible frame copy.
	std::function<void()> beforeEncounterFrameCopy;
	// Fault seam after an admitted reward producer is validated, before staging.
	std::function<void()> beforeRewardStaging;
	std::function<void()> rebuildEncounterPresentation;
	bool inventoryOpen() const { return _inventory.mode != XeenInventoryMode::Closed; }
	const XeenInventorySelection &inventorySelection() const { return _inventory; }
	const XeenTransferResult &transferResult() const { return _transferResult; }
	const XeenMutableOptional<XeenEquipmentResult> &equipmentResult() const { return _equipmentResult; }
	// M124 Enhanced: what a gesture over a row of the current item list shows.
	// Both only read; empty when the row no longer has that item.
	std::optional<ItemDragView> itemDragView(std::uint64_t item, std::optional<unsigned> portrait) const;
	std::optional<ItemDetailsView> itemDetailsView(std::uint64_t item, std::optional<unsigned> portrait) const;
	// M124 Enhanced: the damage noted since the last call, as pictures.
	DamageNumberViews damageNumberViews(bool wanted) const;
	// M124 Enhanced: the buttons and windows it adds to the shown frame, the
	// same object while they are the same, and the name of the one at a point.
	// Whether the player has it on, asked at each action and dialog; without it
	// the game is the Original. Only the casting window depends on it.
	std::function<bool()> enhancedInterface;
	// The shown list of spells as its scroll box would leave it.
	std::optional<EnhancedPicture> listPicture(std::uint64_t list, std::size_t first, const IndexedFrame &shown) const;
	std::shared_ptr<const EnhancedControls> enhancedControls(const IndexedFrame &shown, const InputContext &context);
	std::optional<MouseHint> mouseHint(int x, int y, const IndexedFrame &shown, const InputContext &context);
	std::function<std::optional<std::array<int,4>>(const XeenDrawnMonster &)> monsterBounds;
	// Explicit single-writer notification, including byte-identical owner replacement.
	void invalidateInventory();
	IndexedFrame refuseInventorySave();
	bool canCancelInteraction() const;
	bool handlesEscape() const;
    bool partyDeathComplete() const noexcept;
	std::optional<IndexedFrame> updatePresentation();
	void abandonPresentation();
	const XeenEventPresenter &presenter() const { return _presenter; }
	std::optional<std::uint64_t> presentationGeneration() const;
	// Returns false for an obsolete/already consumed presentation. No resume occurs.
	bool respond(std::uint64_t generation, XeenPresentationResponse response);
	std::function<void(const XeenManualEventResult &)> reportManual;
	std::function<void(const XeenAutomaticEventResult &)> reportAutomatic;
	std::function<void(const std::string &)> reportText;
	// Per-input developer status: the encounter notice through reportText and
	// the Journey inspection on stdout. Sessions started from the original
	// title clear it, so the player log keeps diagnostics, notices and support
	// stops instead of the whole state after every input.
	bool reportJourneyState = true;
	std::function<void(const XeenTransferResult &)> reportInventory;
	std::function<void(const XeenEquipmentResult &)> reportEquipment;
	std::function<void(XeenMovementResult)> reportMovement;
private:
    struct InnUi {
        enum class Phase { Closing, Palette, Opening, Menu, Closed,
            FadeToCreate, FadeInCreate, Create, CreateSave, FadeFromCreate, FadeInInn };
        Phase phase=Phase::Palette;
        unsigned scroll=1;
        std::size_t top=0;
        enum class Edit { None, DeleteSelect, DeleteConfirm, SavePending };
        Edit edit=Edit::None;
        std::optional<std::uint8_t> selected;
        bool townOnly=false;
        bool remove=false,acquired=false;
        std::uint64_t deadline=0;
        std::string feedback;
        IndexedFrame closing,opening;
        unsigned fade=128;
        struct CreateUi {
            std::vector<std::uint8_t> slots;
            std::size_t slot=0;
            XeenCreateAttributes attributes{};
            std::optional<unsigned> arrow,committed,exchange;
            XeenCreateDice dice=xeenInitialCreateDice();
            bool naming=false;
            XeenTextInput name;
            IndexedFrame background,details;
        };
        std::optional<CreateUi> create;
    };
    std::optional<InnUi> _innUi;
    bool _forcedSave=false,_signInSaveDone=false,_innReturnPassPending=false;
    void forcedInnSave();
    std::string innSaveError(const std::exception &) const;
    void forcedJourneySave(bool ending);
    void startEnding(XeenEndingRequest);
    IndexedFrame finishEnding();
    std::optional<XeenEndingRequest> _ending;
    std::optional<XeenSaveSnapshot> _endingSnapshot;
    std::optional<std::uint32_t> _endingScore, _endingFrozenScore;
    IndexedFrame _endingBase;
    bool _endingTailApplied=false, _endingWonNotice=false;
    std::string _endingError;
    IndexedFrame renderInn(bool cosmetic=false);
    IndexedFrame handleInn(const PlayerAction &);
    std::optional<IndexedFrame> updateInn();
    IndexedFrame finishSignIn();
    std::shared_ptr<const DialogInput> innInput() const;
    IndexedFrame beginCreate();
    bool restartCreate();
    void rollCreate();
    void refreshCreateDetails();
    void saveCreateReturn();
    IndexedFrame renderCreate(bool cosmetic=false);
    IndexedFrame handleCreate(const PlayerAction &);
    std::optional<IndexedFrame> updateCreate();
    std::shared_ptr<const DialogInput> createInput() const;
    IndexedFrame handleExplorationAction(const PlayerAction &, std::optional<std::uint64_t>, const IndexedFrame::Presentation &);
    struct EntranceUi {
        XeenEntranceAnimation animation;
        std::string caption;
        IndexedFrame saved,zoom,art;
        explicit EntranceUi(XeenEntranceAnimation value,const IndexedFrame &frame):animation(std::move(value)),saved(frame),art(frame) {}
    };
    std::optional<EntranceUi> _entranceUi;
    void prepareEntrance();
    bool advanceEntrance();
    std::optional<IndexedFrame> updateEntrance();
	friend struct XeenRestTestAccess;
    friend struct XeenEventDispatchTestAccess;
	friend struct XeenPartyInterfaceTestAccess;
	IndexedFrame drawRest(const IndexedFrame &);
	// DOS location wait 0x1c520 polls input before each independent three-tick reset.
	struct ServiceArtState {
		XeenServiceArt kind = XeenServiceArt::Smith;
		unsigned index = 0;
		unsigned selector = 0;
		bool initialized = false;
		std::uint64_t deadline = 0;
        XeenSilentSampleInterval sample;
        std::optional<unsigned> pendingIndex,pendingSpeaking;
		std::optional<XeenServiceAnimation::DarksideFrame> pendingDarkside;
        std::optional<XeenJourneyRandomState> randomBefore,randomAfter;
        bool awaitingFrame=false,randomPublished=false,resetAfterFrame=false;
	};
    std::string serviceNotEnoughGold();
	bool pulseServiceArt(ServiceArtState &, IndexedFrame &art);
    void startServiceSample(ServiceArtState &,const char *,bool resetIndex=false);
	void serviceVoice(ServiceArtState &,XeenServiceVoice,bool resetIndex=false);
	void initializeServiceArt(ServiceArtState &,IndexedFrame &);
    bool serviceSampleBusy(const ServiceArtState &);
    void serviceInputPolled(ServiceArtState &);
	struct TrainingUi {
		enum class Phase { Preparation, Menu, Candidate, Departure };
		ServiceArtState animation;
		Phase phase=Phase::Preparation;
		std::size_t member=0;
		std::uint64_t revision=0;
		std::string feedback;
		bool goldRefusalVoicePending=false;
		IndexedFrame art;
	};
	std::optional<TrainingUi> _trainingUi;
	std::optional<std::uint64_t> _trainingRenderedRevision;
	bool _trainingSettlement=false,_trainingReported=false;
	std::optional<XeenManualEventResult> _trainingTerminalResult;
	void prepareTraining();
	IndexedFrame drawTraining(const IndexedFrame &) const;
	std::string trainingText() const;
	IndexedFrame handleTraining(const PlayerAction &,std::uint64_t,const IndexedFrame::Presentation &);
	IndexedFrame settleTrainingEvent();
	std::optional<IndexedFrame> updateTraining();
	struct SmithUi {
		XeenItemCatalog catalog;
		enum class Mode { Repair, Buy, Heal, Food, Bank, Guild, Sell, Identify };
		Mode mode=Mode::Repair;
		XeenItemService itemAction() const noexcept {
			return mode==Mode::Buy?XeenItemService::Buy:mode==Mode::Sell?XeenItemService::Sell:
				mode==Mode::Identify?XeenItemService::Identify:XeenItemService::Fix;
		}
		enum class Phase { Preparation, Lobby, Browse, Confirm, Upgrade, Departure, Currency, Amount, Detail };
		Phase phase=Phase::Lobby;
		std::size_t member=0, slot=0;
		XeenInventoryCategory category=XeenInventoryCategory::Weapons;
		bool selected=false;
		std::uint64_t revision=0;
		std::string feedback;
		std::string itemDetails;
		std::string foodOffer,amount;
        std::string tavernStatus,tavernPopup;
		XeenTextInput amountCursor;
		bool withdrawal=false,gems=false,bankRefreshed=false;
        bool goodbye=false,signIn=false;
        XeenTempleSurcharges templePrices;
        std::uint64_t templePriceRevision=0;
        bool spellInfo=false;
        ServiceArtState animation;
        XeenSpellListUi spells;
        std::vector<std::string> descriptions;
		IndexedFrame art;
	};
	std::optional<SmithUi> _smithUi;
	std::optional<std::uint64_t> _smithRenderedRevision;
	bool _smithSettlement=false, _smithReported=false;
	std::optional<XeenManualEventResult> _smithTerminalResult;
	void prepareSmith();
	IndexedFrame settleSmithEvent();
	IndexedFrame drawSmith(const IndexedFrame &) const;
	std::string smithText() const;
	IndexedFrame handleSmith(const PlayerAction &,std::uint64_t,const IndexedFrame::Presentation &);
	IndexedFrame handleTemple(const PlayerAction &,std::uint64_t,const IndexedFrame::Presentation &);
	IndexedFrame handleFoodBank(const PlayerAction &,std::uint64_t,const IndexedFrame::Presentation &);
	std::shared_ptr<const DialogInput> serviceDialogInput() const;
	const XeenEventPublication *_eventPublication = nullptr;
	bool _monsterReceiptPresented=false;
	struct TreasureWait {
		std::uint64_t generation=0,deadline=0;
		unsigned ticks=0;
		bool monster=false,acquired=false;
		std::size_t monsterCursor=0;
		XeenRewardPhase monsterPhase=XeenRewardPhase::Receipt;
	};
	std::optional<TreasureWait> _treasureWait;
	void prepareTreasureWait(std::uint64_t,unsigned,bool monster=false);
	std::optional<IndexedFrame> advanceTreasureWait();
	void publishEventSequencePrefix(const XeenEventExecutionState &);
	bool _journeyEventLayers = false;
    bool _passEvent=false;
	// One obligation across the outer input's dialogs and asynchronous work.
	bool _explorationPass = false;
	struct ManualInput {
        std::optional<PlayerAction> action;
    };
    std::optional<ManualInput> _manualInput;
    bool _continuingManual=false;
    std::uint64_t _keyboardClear=0, _mouseClear=0, _mapLoadInputGeneration=0;
    unsigned _eventInputClears=0;
    void clearManualInput(unsigned site);
    void replaceManualInput(const PlayerAction &);
    XeenPresentationUpdate handleEventResponse(const PlayerAction &);
    void clearManualPresentationInput();
    std::optional<IndexedFrame> continueManualInput();
    bool explorationInputPending() const;
    std::optional<std::pair<std::uint64_t,std::size_t>> _manualPageClear;
	void armExplorationPass();
	bool explorationEffectComplete() const;
	bool prepareExplorationPass();
	struct TransitionCandidate {
        bool eventFlags=false, skippedBase=false, doorTextBase=false;
        bool skipped=false, doorText=false, slot0=false;
        std::optional<bool> textInputDoorText;
		XeenRegionalInteraction kind = XeenRegionalInteraction::None;
		std::unique_ptr<XeenWorld> world;
		XeenPartyState party;
		XeenCamera camera;
		XeenGameFlags flags;
		XeenCamera initialCamera;
		XeenGameFlags initialFlags;
		XeenEventFile destinationEvents;
		std::unique_ptr<XeenRestoreGuard> guard;
		std::optional<XeenEventContinuation> continuation;
		std::optional<XeenManualEventCompleted> completion;
		bool refused = false;
		bool cancelled = false;
		bool presentationRetry = false;
		bool automatic=false, terrainDone=false, manualStepDone=false, entrance=false;
        bool falling=false,fallPresented=false;
        std::optional<IndexedFrame> fallTop;
        std::vector<unsigned> fallEffects;
        XeenTerrainInjuries terrainInjuries;
		std::optional<XeenTerrainArrivalCandidate> terrain;
		std::optional<XeenRegionalActionCandidate> manualStep;

	};
	std::unique_ptr<TransitionCandidate> _transition;
	void prepareTerrainTransition();
	bool serviceManualStep();
	std::optional<XeenEventContinuation> _serviceEventContinuation;
	const void *_serviceEventOwner=nullptr;
	bool _candidateResultRefused=false;
	TransitionCompose _transitionCompose;
	bool _arrivalPending = false;
	struct BarrierWork {
        bool fmOpened=false;
		std::unique_ptr<XeenWorld> world;
		XeenPartyState party;
		XeenCamera camera;
		XeenGameFlags flags;
		std::unique_ptr<XeenRestoreGuard> guard;
		std::optional<XeenBarrierCandidate> rule;
		std::optional<XeenConditionTimeCandidate> time;
		XeenConsequenceCharacters characters;
		XeenConsequenceInputs inputs;
		XeenGameplayContext context;
		XeenCombatRandom random;
		bool bash=false, secondCharge=false, published=false, portraitWaiting=false, portraitPresented=false;
		bool trapWaiting=false, trapPresented=false, dailyReset=false, needsRest=false;
		std::optional<XeenServiceEconomy> economy;
		std::uint64_t deadline=0;
	};
	std::unique_ptr<BarrierWork> _barrier;
	bool beginBarrier(bool bash);
	bool serviceBarrier();
	IndexedFrame handleBarrier(const PlayerAction &);
	void checkTransitionCandidate();
	XeenPresentationUpdate presentPendingEvent();
    struct PortraitSequence {
        XeenEventPortraitEffect effect;
        unsigned frame=0,countdown=0;
        std::uint64_t generation=0,deadline=0;
        bool event=false,acquired=false,window11=false,ranged=false;
    };
    std::optional<PortraitSequence> _portraitSequence;
    void preparePortraitSequence(const XeenEventPortraitEffect &,std::uint64_t generation=0);
    void prepareStandalonePortrait();
    std::optional<IndexedFrame> advancePortraitSequence();
    bool portraitSequenceActive() const noexcept {return _portraitSequence.has_value();}
    struct FallSequence {
        IndexedFrame top,bottom,art,first; // first: image 0 behind "Oops..."
        unsigned image=0,oops=0;
        std::uint64_t deadline=0;
        bool acquired=false;
        std::uint64_t eventGeneration=0;
    };
    std::optional<FallSequence> _fallSequence;
    void beginFall(const IndexedFrame &,const IndexedFrame &,std::uint64_t eventGeneration=0);
    void drawFallImage(FallSequence &);
    void startFallCry();
    std::optional<IndexedFrame> advanceFall();

    struct NpcSequence {
        XeenEventPresenter::NpcTiming timing;
        std::uint64_t speechEnd=0, deadline=0, generation=0;
        std::optional<unsigned> choice;
        bool acquired=false, composed=false;
        bool bodyHidden=false,textOffLoop=false;
        std::string speechNotice;
        std::size_t page=0;
    };
    std::optional<NpcSequence> _npcSequence;
    XeenEventPresenter::RandomFrame _npcRandomFrame;
    bool advanceNpcSequence(std::optional<std::uint64_t> sampledNow = {});
    struct NpcResponse {PlayerAction action;std::uint64_t generation;};
    std::optional<NpcResponse> _npcResponse;
    IndexedFrame consumeNpcResponse();
 bool drawPendingHeads(IndexedFrame &);
	XeenManualEventResult beginDetachedEvent(XeenRegionalInteraction, bool automatic=false);
	XeenEventSystem detachedEventResources();
	XeenManualEventResult resumeDetachedEvent(XeenEventExecutionState, XeenPresentationResponse);
	void prepareDetachedResult(const XeenManualEventResult &);
	void claimServiceContinuation(const void *owner);
	void requireServiceSettlementOwner(const void *owner) const;
	void requireServiceSettlementEntry(const void *owner) const;
	XeenManualEventResult resumeOwnedServiceEvent(const void *owner);
	void validateRegionalEvents();
	IndexedFrame journeyEventWork(const std::function<void()> &, bool automatic = false);
	std::uint64_t _saveOperation = 0;
	std::optional<SaveBoundary> _saveBoundary;
	friend class Application;
    friend struct XeenInnTestAccess;
	friend struct XeenTemplePriceStateTestAccess;
	friend struct XeenTrainingTestAccess;
    friend struct XeenEntranceTestAccess;
    friend struct XeenArenaTestAccess;
	friend struct XeenMonsterTestAccess;
	friend struct XeenCityEventTestAccess;
	friend struct XeenPurchaseTestAccess;
	void requireCurrentOwners() const;
	friend struct XeenRewardTestAccess;
	friend struct XeenInventoryTestAccess;
	// Synchronous dispatch also covers callbacks before a suspension is installed.
	bool _dispatching = false;
	bool _fatal = false;
	bool _saving = false, _handoffPending = false;
	bool _cosmeticPending = false;
	IndexedFrame::Presentation _actionableFrame, _acquiredCosmeticFrame;
	const IndexedFrame::Presentation &responseFrame() const noexcept {
		return _actionableFrame ? _actionableFrame : _frame.presentation();
	}
	void authorizeInputFrame(const IndexedFrame::Presentation &);
	std::unique_ptr<XeenEncounterFlow> _encounter;
	EncounterCompose _encounterCompose;
	std::optional<XeenEncounterFlow::Ticket> _encounterFrame;
	std::optional<std::uint64_t> _cycle;
	std::uint64_t _inputGeneration = 0;
    // Separate from the per-step input generation. Busy frames stay in context.
    struct QueueContext {
        XeenMapIdentity map;
        unsigned panel = 0;
        std::uint64_t dialog = 0;
        bool operator==(const QueueContext &b) const {
            return map == b.map && panel == b.panel && dialog == b.dialog;
        }
    };
    std::optional<QueueContext> _queueContext;
    std::uint64_t _queueContextId = 0;

	std::optional<XeenCombat::Ticket> _displayedCombat;
	void prepareJourneyTransition();
	std::uint64_t _inventoryLease = 0, _certificateLease = 0;
	void syncCombatInventory();
	IndexedFrame renderEncounter(bool report = false, bool cosmeticInput = false, bool reconstruct = false);
	struct DeathContinuation {
        enum class Phase { Fire, Final, Laugh, Restore, Scroll, Closed, FadeOut, Done };
        Phase phase=Phase::Fire;
        unsigned fire=0,laugh=0,restarts=0,scroll=22,fadeLevel=128;
        bool acquired=false;
        std::uint64_t deadline=0,laughEnd=0,laughDuration=0;
        IndexedFrame gameplay,final;
    };
    std::optional<DeathContinuation> _death;
    std::optional<std::uint64_t> _fmPresentationGeneration;
    bool partyDeathRequired() const noexcept;
    void beginDeath(const IndexedFrame &);
    IndexedFrame drawDeath(const IndexedFrame &);
    bool advanceDeath();
    void deathPresented();
    IndexedFrame frameCopy();
	void sealFrame(IndexedFrame &returned);
	const XeenFontFormat &_inventoryFont;
	const XeenItemCatalog &_catalog;
	XeenInventorySelection _inventory;
	struct CharacterSheetUi {
		unsigned cursor=0;
		bool blink=false;
		std::uint64_t deadline=0;
	};
	std::optional<CharacterSheetUi> _sheet;
	enum class SummaryDialog { QuickReference, Info, Map, Quests, Awards };
	std::optional<SummaryDialog> _summary;
	std::uint64_t _mapPhase=0,_mapDeadline=0;
	std::string _mapName;
	bool _exchange=false;
	std::optional<std::size_t> _quickFightMember;
	std::size_t _quickFightHighlight=0;
	IndexedFrame drawQuickFightOptions(const IndexedFrame &) const;
	IndexedFrame handleQuickFightOptions(const PlayerAction &);
	IndexedFrame _summaryUnderlay;
	// What Info covers, for the wider Enhanced one (M124), and its draws so far.
	mutable IndexedFrame _infoUnderlay;
	mutable unsigned _infoDraws=0;
	struct EnhancedState {
		enum class Screen { None, Strip, OnWhom, Element, WhoWill, Beacon, TownPortal, Teleport, Bank,Arena, Notice, Info, Spells, Guild, GuildSpell } screen=Screen::None;
		std::uint64_t detail=0;
		bool behind=false; // The strip still shows beside a window.
		std::array<std::uint8_t,768> palette{};
		std::shared_ptr<const EnhancedControls> controls;
		// The stone under the strip as the main screen last showed it, its
		// brightness there, and whether combat's buttons stood on it.
		std::vector<std::uint8_t> stone;
		unsigned brightness=0,stoneDetail=0;
		bool star=false; // Whether the star was lit.
	} _enhanced;
	std::string wizardEyeName() const;
	XeenJournalUi _journalUi;
	std::vector<std::string> _journalStrings;
	void openJournal(bool awards);
	std::vector<std::string> journalLines() const;
	IndexedFrame drawSummary(const IndexedFrame &) const;
	bool _itemsVisible=false, _combatItems=false;
	std::optional<XeenDialogPopup> _statPopup;
	std::optional<std::string> _dialogError;
	std::optional<unsigned> _itemOption;
	bool _discardConfirm=false;
	std::string _discardPrompt;
	IndexedFrame drawCharacterDialog(const IndexedFrame &) const;
	IndexedFrame handleCharacterDialog(const PlayerAction &);
	std::shared_ptr<const DialogInput> characterDialogInput() const;
	std::optional<std::size_t> dialogMember(std::size_t) const;
	void dialogError(std::string);
	void performItemOption(unsigned);
	IndexedFrame _inventoryUnderlay;
	const char *_inventoryFeedback = "";
	XeenTransferResult _transferResult;
	XeenMutableOptional<XeenEquipmentResult> _equipmentResult;
	std::uint64_t _inventoryEpoch = 0;
	struct EquipmentSelection {
		std::uint64_t epoch;
		std::array<std::uint8_t, XeenParty::kMaximumVisibleMembers> membership{};
		std::size_t membershipSize = 0;
		std::size_t sourceActiveIndex = 0;
		std::uint8_t resolvedOwner = 0;
		XeenInventoryCategory category = XeenInventoryCategory::Weapons;
		std::size_t physicalSlot = 0;
		XeenItem selectedRecord{};
	};
	std::optional<EquipmentSelection> _equipmentSelection;
	std::optional<std::uint64_t> _itemUseGeneration;
    struct SpellItemsUi {
        XeenLearnedSpell spell;
        XeenInventorySelection selection;
        bool choosing=false,waiting=false;
        unsigned prompt=0; // ITEM_ACTIONS index of the row prompt while choosing.
        std::string error;
    };
    std::optional<SpellItemsUi> _spellItemsUi;
    void openSpellItems(XeenLearnedSpell,std::size_t);
    void syncSpellItems();
    IndexedFrame handleSpellItems(const PlayerAction &,std::uint64_t);
    IndexedFrame drawSpellItems(const IndexedFrame &) const;
    std::shared_ptr<const DialogInput> spellItemsInput() const;
    struct CastingUi {
        enum class Phase { Cast, New, ChooseTarget, ChooseElement, Settling, Items };
        Phase phase=Phase::Cast;
        std::size_t caster=0;
        XeenSpellListUi list;
        std::string refusal;
    };
    std::optional<CastingUi> _castingUi;
    struct TravelUi {bool item=false;XeenLearnedSpell spell=XeenLearnedSpell::Teleport;std::uint8_t owner=0;
        XeenTextInput digits;std::string refusal;std::array<std::string,5> names;};
    bool beginTravelDialog(XeenLearnedSpell,std::uint8_t,bool);
    std::optional<TravelUi> _travelUi;
    std::optional<unsigned> _travelChoice;
    IndexedFrame drawTravelDialog(const IndexedFrame &) const;
    IndexedFrame handleTravelDialog(const PlayerAction &,std::uint64_t);
    std::optional<std::size_t> rememberedCaster() const;
    void initializeCaster();
    std::shared_ptr<const DialogInput> castingDialogInput() const;
    IndexedFrame drawCasting(const IndexedFrame &) const;
    IndexedFrame handleCombatCasting(const PlayerAction &,std::uint64_t);
    IndexedFrame handleCasting(const PlayerAction &,std::uint64_t);
    // One key of the casting window; whether it needs a new frame.
    bool castingStep(unsigned key,std::uint64_t input);
    // M124 Enhanced: the window stays on its list. One action runs the steps
    // above in order, and stops where one does not end as expected.
    bool enhancedCasting(const PlayerAction &,std::uint64_t input);
    bool enhanced() const {return enhancedInterface && enhancedInterface();}
    struct SpellList {
        const XeenCharacter *member;
        std::uint8_t owner;
        std::vector<std::size_t> rows; // Spell slots.
        std::size_t top;
        std::optional<std::size_t> selection;
        bool guild,info;
        std::uint64_t id() const {return std::uint64_t{1}<<59|std::uint64_t(guild)<<17|std::uint64_t(info)<<16|std::uint64_t(rows.size())<<8|owner;}
        // The row's spell, or the ready one when nothing is marked.
        std::optional<std::size_t> marked() const;
        std::optional<std::size_t> find(std::uint64_t spell,bool visible) const;
    };
    static std::uint64_t spellId(std::uint8_t owner,std::size_t slot) {return std::uint64_t{1}<<58|std::uint64_t(owner)<<8|slot;}
    // The list that takes input or, `refused`, the one under a refusal.
    std::optional<SpellList> shownSpells(bool refused=false) const;
    void declareSpells(DialogInput &) const;
    std::optional<ItemDetailsView> spellDetailsView(std::uint64_t spell) const;
    XeenSpellFacts spellFacts(std::uint8_t spell,const XeenCharacter &caster,const std::vector<std::string> &descriptions) const;
    // The spell that the star casts again: the acting member's in combat, the
    // last caster's while exploring.
    struct ReadySpell {const XeenCharacter *member;std::uint64_t id;std::uint8_t spell;};
    std::optional<ReadySpell> readySpell() const;
	void advanceInventoryEpoch(bool selectionOnly = false) noexcept;
	void armEquipmentSelection();
	bool validEquipmentSelection(const EquipmentSelection &) const;
	void handleEquipment(XeenEquipmentOperation, bool swap = false);
	// The list of items on screen, a member's or the smith's wares (M124).
	struct ItemList {
		bool ware, draggable;
		std::size_t member; // The one the list belongs to or buys.
		std::uint8_t owner;
		XeenInventoryCategory category;
		const XeenItemCategory *items;
		bool occupied(std::size_t slot) const;
		std::uint64_t token(std::size_t slot) const;
		std::optional<std::size_t> find(std::uint64_t token) const;
	};
	std::optional<ItemList> shownItems() const;
	void declareItemRows(DialogInput &) const;
	void handleItemGesture(const ItemGestureAction &);
	bool validInventorySource(bool record) const;
	void invalidateInventorySelection();
	void closeInventory() noexcept;
	void drawInventory();
	void recoverInventory();
	IndexedFrame handleInventory(const PlayerAction &);
	void transferInventory(std::size_t);
	XeenRewardReceipt cleanup(XeenRewardDiscard reason) noexcept;
	bool resumePending(std::uint64_t generation, XeenPresentationResponse response);
	enum class OrdinaryCause { None, Action, Idle };
	bool updateOrdinaryPhase(OrdinaryCause cause, bool reset, std::uint64_t now);
	// The notice that waits for a key over the living scene, by kind and page.
	std::optional<std::pair<unsigned,std::size_t>> waitingNotice() const;
	bool advanceEncounterOrdinary(OrdinaryCause cause = OrdinaryCause::Idle);
	bool refreshScene(bool reconstruct, OrdinaryCause cause, bool committedTransition = false);
	Composition composeJourneyScene(bool reconstruct);
	// DOS 0x8c52 (Direction Sense): a word, amount or travel-digit prompt is open.
	bool textPromptOpen() const;
    void syncDoorTextInput(bool active);
    std::optional<bool> _textInputDoorText;
	template<class Result> IndexedFrame drive(Result result, bool automatic, bool reconstruct = false,
		OrdinaryCause cause = OrdinaryCause::None, bool committedTransition = false);
	IndexedFrame presentationFailed(const std::exception &exception);
	bool abandonDetachedPresentation(const std::exception &);
	bool pendingNpc() const;
	struct Pending { XeenEventExecutionState state; bool automatic; std::uint64_t generation; };
	std::uint64_t _generation = 0;
	XeenProgramState &_program;
	XeenWorld &_world;
	std::unique_ptr<XeenWorld::GameplayBorrow> _gameplayBorrow;
	XeenEventSystem &_events;
	XeenPartyState &_party;
	XeenCamera &_camera;
	XeenGameFlags &_flags;
	XeenNavigationFlow _navigation;
	XeenEventPresenter::Clock _clock;
    PresentationClock::Source _presentationClock;
    bool _sceneAdvancePending=false;
    void finishOrdinaryDraw();
	XeenEventPresenter _presenter;
	struct OrdinaryAnimationState {
		std::uint64_t phase = 0;
		std::uint64_t deadline = 0;
		XeenMapIdentity mapId;
		XeenDirection direction;
		bool containsOrdinaryAnimation = false;
	};
	OrdinaryAnimationState _ordinary;
	Compose _compose;
	std::optional<Pending> _pending;
	// Interpreter-dispatched resource identities retained independently of callback state.
	std::vector<XeenEventDispatchRecord> _regionalExecutedRecords;
	std::optional<XeenEventContinuation> _regionalEventContinuation;
	IndexedFrame _frame;
	std::string _mainScreenNotice;
    std::string _whoWillRefusal;
    bool _dismissOpen=false;
    std::string _dismissRefusal;
	IndexedFrame drawMainScreenNotice(const IndexedFrame &, const std::string &) const;
    IndexedFrame drawTerminalEncounterNotice(const IndexedFrame &, const std::string &) const;
 void drawPartyPresentation(IndexedFrame &) const;
	XeenCamera _renderedCamera;
	std::size_t _disabledObjects = 0;
};
}
#endif
