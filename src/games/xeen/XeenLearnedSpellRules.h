#ifndef MMODERN_XEEN_LEARNED_SPELL_RULES_H
#define MMODERN_XEEN_LEARNED_SPELL_RULES_H

#include "games/xeen/XeenParty.h"
#include "games/xeen/XeenActor.h"
#include "games/xeen/XeenNavigation.h"
#include "games/xeen/XeenItemGeneration.h"
#include "games/xeen/XeenItemCatalog.h"
#include <optional>
#include <string>
#include <vector>

namespace mmodern {

enum class XeenSpellCategory : std::uint8_t { Clerical, Wizardry, Druidic };
enum class XeenLearnedSpell : std::uint8_t {
    EnchantItem=19, ItemToGold=39, RechargeItem=57,
    Clairvoyance=4, DetectMonster=15, IdentifyMonster=34, Levitate=41, Light=42, WalkOnWater=74,
    Bless=3, DayOfProtection=12, DayOfSorcery=13, Heroism=30, HolyBonus=31,
    PowerShield=53, ProtectionFromElements=55,
    FingerOfDeath=24, GolemStopper=29, HolyWord=32, MassDistortion=46,
    AcidSpray=0, ColdRay=5, DancingSword=11, DeadlySwarm=14, ElementalStorm=18,
    FantasticFreeze=22, FieryFlail=23, Fireball=25, Frostbite=28, Implosion=35,
    Incinerate=36, Inferno=37, LightningBolt=43, MegaVolts=47, MoonRay=48,
    PrismaticLight=54, StarBurst=63, SunRay=65,
    CreateFood=6, CureDisease=7, CureParalysis=8, CurePoison=9, NaturesCure=49,
    PowerCure=52, StoneToFlesh=64, SuppressDisease=67, SuppressPoison=68,
    DivineIntervention=16, RaiseDead=56, Resurrection=58,
    Awaken=1, BeastMaster=2, CureWounds=10, DragonSleep=17, EnergyBlast=20,
    FirstAid=26, FlyingFist=27, Hypnotize=33, InsectSpray=38, Jump=40,
    MagicArrow=45, Pain=50, PoisonVolley=51, Revitalize=59, Shrapmetal=60, Sleep=61, Sparks=62,
    ToxicCloud=72, TurnUndead=73, WizardEye=75,
    Etherealize=21, SuperShelter=66, Teleport=69, TimeDistortion=70, LloydsBeacon=44, TownPortal=71
};

struct XeenSpellEffect {
	std::uint8_t owner = 0;
	std::int16_t hp = 0;
	std::array<std::uint8_t, XeenCharacter::kConditionCount> conditions{};
	std::optional<int> permanentEndurance, temporaryAge;
	bool healing = false;
	void apply(XeenCharacter &) const;
};

struct XeenSpellPreparation {
	bool failed = false;
	std::vector<XeenSpellEffect> effects;
	std::optional<std::uint16_t> food;
    bool stepped=false; // Light marks stepped only outside complete blackness.
};

// Disposable spell-screen data, captured before the ordinary monster response.
struct XeenSpellInformation {
    bool detection=false, failed=false;
    XeenSide side=XeenSide::Clouds;
    XeenDirection facing=XeenDirection::North;
    std::array<unsigned,49> grid{}; // row zero is north; counts, not species.
    struct Monster {std::string name; int hp=0; unsigned ac=0,attacks=0,special=0;};
    std::array<std::optional<Monster>,3> monsters{};
};

struct XeenConsequenceDraw;
class XeenWorld;
// Disposable handler result. Admission checks precede payment; existing owners
// publish the camera or run Rest after the spell has been paid.
struct XeenSpellTravel {
    bool failed=false, unsupported=false, shelter=false, reload=false;
    std::optional<XeenSide> pendingSide; // Accepted Portal/Beacon Return, including same-map Return.
    std::optional<std::array<std::uint8_t,4>> beacon;
    void applyBeacon(XeenCharacter &caster) const {
        if(!beacon)return;
        caster.lloydMap=(*beacon)[0];caster.lloydX=(*beacon)[1];caster.lloydY=(*beacon)[2];caster.lloydSide=(*beacon)[3];
    }
    std::optional<XeenCamera> destination;
};

struct XeenLearnedSpellNames {
	std::vector<std::uint8_t> raw;
	std::array<std::string, 77> names{};
	static XeenLearnedSpellNames parse(std::vector<std::uint8_t>);
	bool operator==(const XeenLearnedSpellNames &other) const noexcept {
		return raw==other.raw && names==other.names;
	}
};

enum class XeenQuickSpellCheck { Supported, NoSpell, InsufficientSp, InsufficientGems, CombatForbidden, Unsupported };
enum class XeenSpellTarget { Party, Member, Element, Contact, Relocation, Unsupported, Item };
enum class XeenSpellRange { Single, Group, All };
struct XeenSpellCost { unsigned sp=0, gems=0; };
// Bounds of one amount: equal when nothing is drawn.
struct XeenSpellAmount { unsigned low=0, high=0; };
// Disposable handler work; existing owners publish the item and currency delta.
struct XeenItemSpellPreparation {
    XeenItemSpellPreparation(XeenLearnedSpell,unsigned casterLevel,XeenInventoryCategory,XeenItem);
    bool service(XeenConsequenceDraw &);
    bool complete=false,failed=false;
    XeenItem item;
    std::uint32_t gold=0;
private:
    XeenLearnedSpell spell;
    unsigned level;
    XeenInventoryCategory category;
    std::optional<XeenItemCandidate> generated;
};
struct XeenSpellItemSelection {
    XeenInventoryCategory category=XeenInventoryCategory::Weapons;
    std::size_t slot=0;
    XeenItem record;
};
class XeenLearnedSpellRules {
public:
    static XeenMapIdentity townPortalMap(XeenSide, unsigned town);
    // Input: Teleport distance; Beacon 0 cancel/default, 1 Set, 2 Return;
    // Town Portal 0 cancel, 1..5 town. All guards precede any returned write.
    static XeenSpellTravel travel(XeenWorld &,const XeenCamera &,XeenLearnedSpell,unsigned distance, const XeenCharacter *caster,bool cloudsCompleted);
    static std::optional<XeenSpellInformation> information(XeenLearnedSpell,const XeenCamera &,
        const std::vector<XeenActor> &,const std::array<std::optional<XeenMonsterIdentity>,3> &);
	static std::optional<XeenSpellCategory> categoryForClass(XeenCharacterClass) noexcept;
	static std::optional<std::uint8_t> spellForSlot(XeenSpellCategory, std::size_t) noexcept;
	static std::optional<XeenLearnedSpell> supported(std::uint8_t) noexcept;
	static std::optional<XeenLearnedSpell> supportedIn(std::uint8_t, bool combat) noexcept;
	static unsigned cost(XeenLearnedSpell) noexcept;
	static XeenSpellCost cost(std::uint8_t id, unsigned level) noexcept;
	static std::optional<std::size_t> slotForSpell(XeenSpellCategory,std::uint8_t) noexcept;
	static std::uint32_t purchasePrice(std::uint8_t,XeenCharacterClass) noexcept;
	static std::vector<std::size_t> rows(const XeenCharacter &,bool guild,bool info,XeenMapIdentity map);
	// The rows of the casting window: none for a member without Spell Points.
	static std::vector<std::size_t> castRows(const XeenCharacter &,std::uint32_t year,XeenMapIdentity map);
	// M124 Enhanced: where that window opens or returns to, with the ready spell
	// marked and in sight, moving no further than that from `top`.
	struct ListPlace {std::size_t top=0;std::optional<std::size_t> selection;};
	static ListPlace listPlace(const std::vector<std::size_t> &rows,std::size_t slot,std::size_t top) noexcept;
	static XeenQuickSpellCheck check(const XeenCharacter &,std::size_t slot,std::uint32_t gems,bool combat) noexcept;
	static XeenSpellRange range(std::uint8_t) noexcept;
	static XeenSpellTarget target(std::uint8_t) noexcept;
	static XeenQuickSpellCheck quickSpellCheck(const XeenCharacter &,std::uint32_t gems) noexcept;
	static bool known(const XeenCharacter &, std::size_t) noexcept;
	static bool eligible(const XeenPartyState &, std::size_t activeIndex, std::size_t slot, bool combat=false) noexcept;
	// Points a spell heals before the member's maximum; Power Cure's are per level.
	static std::optional<XeenSpellAmount> healing(XeenLearnedSpell) noexcept;
	static XeenSpellPreparation prepareFirstAid(const XeenPartyState &, std::size_t targetIndex,
		std::uint32_t currentYear, unsigned healing = 6);
	static XeenSpellPreparation prepareRevitalize(const XeenPartyState &, std::size_t targetIndex,
		std::uint32_t currentYear);
	static XeenSpellPreparation prepareAwaken(const XeenPartyState &);
	static std::optional<XeenSpellPreparation> preparePowerCure(const XeenPartyState &,
		std::size_t targetIndex,std::uint32_t currentYear,unsigned casterLevel,XeenConsequenceDraw &,bool *fmRequested=nullptr);
	static XeenSpellPreparation prepareEffect(XeenLearnedSpell,const XeenPartyState &,
		std::optional<std::size_t> targetIndex,std::uint32_t currentYear,
		std::optional<std::uint8_t> casterOwner = {},bool viewBlack=false);
	static void applyPartyEffect(XeenLearnedSpell,XeenGameplayContext &, unsigned level=1,
        std::optional<unsigned> element = {});
};

} // namespace mmodern
#endif
