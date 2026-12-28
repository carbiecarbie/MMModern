#ifndef MMODERN_XEEN_ENHANCED_TEXT_H
#define MMODERN_XEEN_ENHANCED_TEXT_H
#include "formats/xeen/XeenDosText.h"
#include <string>
namespace mmodern {
// Words of the Enhanced interface (M124, dev-enhanced). The original programs
// do not have them: both languages are the project's own. Item, class, element
// and attribute names still come from the program.
enum class XeenEnhancedText {
    Interface, Enhanced, Original, Sound, Stereo, Mono, Speaker, Silent, Turning, Smooth,
    Equip, Give, WrongClass, Cursed, TwoRings, TwoMedals, PackFull, NotNow, NotWearable, AlreadyWorn,
    ThisOne, Equipped, Change, ToHit, Damage, Elemental, Resistance, ArmorClass, Attributes, Special,
    Classes, EquippedNow,
    Wait, Map, Auto, Automap, Repeat, SpellInfo, SpellCost, SpellPoints, Gems, Heals, UpTo,
    Shoot, Cast, Rest, Bash, Dismiss, Quests, Info, QuickReference, ControlPanel,
    QuickFight, Attack, Use, Run, Block, QuickFightOptions,
    TurnLeft, Forward, TurnRight, StepLeft, Back, StepRight, Left, Up, Right, Down,
    Light, Levitate, WalkOnWater, Clairvoyance, Bless, Heroism, HolyBonus, PowerShield,
    FireResistance, ElectricityResistance, ColdResistance, PoisonResistance, SpellsLast
};
// In the program's own character set: ASCII or cp866.
const std::string &xeenEnhancedText(XeenLanguage,XeenEnhancedText);
// An original spell description that names a wrong amount or kind of damage, with
// those words replaced by what the game does; any other text comes back as it is.
std::string xeenCorrectedSpellText(XeenLanguage,unsigned spell,std::string);
}
#endif
