#ifndef MMODERN_XEEN_ENHANCED_CONTROLS_H
#define MMODERN_XEEN_ENHANCED_CONTROLS_H
#include "core/EnhancedControls.h"
#include "core/IndexedFrame.h"
#include "core/InputContext.h"
#include "core/XeenKeyboard.h"
#include "formats/xeen/XeenDosText.h"
#include "formats/xeen/XeenFontFormat.h"
#include "games/xeen/XeenDialogView.h"
#include "games/xeen/XeenEnhancedItems.h"
#include "games/xeen/XeenGameplayContext.h"
#include <memory>
namespace mmodern {
// The buttons and windows the Enhanced interface adds (M124, dev-enhanced;
// docs/scummvm-differences.md). A window that grows keeps the original one in
// view through a hole, so its text, cursor and pressed buttons stay the game's.
struct XeenControlArt {
    const XeenDosText &text;
    const XeenFontFormat &font;
    const IndexedFrame &shown; // Its palette colors what is added.
    XeenDialogSpriteDraw draw; // The program's own ESC button; may be empty.
    bool startupColors=false;  // At the title.
};
using XeenControls=std::shared_ptr<EnhancedControls>;
// Wait, or Map and Auto in combat, on the stone above the arrows. `light` is
// the brightness of the shown stone, 0 to 1. Unarmed, they are only drawn.
constexpr XeenTextRect kXeenStrip{234,138,311,148};
// The star at its end casts the ready spell again: dim without one, and only
// drawn without an id.
struct XeenStripSpell {std::uint64_t id=0;std::string name,caster;};
XeenControls xeenStripControls(const XeenControlArt &,bool combat,bool armed,double light,const std::optional<XeenStripSpell> & = {});
// The casting window: its Cast panel as `panel` has it, with the marked spell
// and Info in place of New, and the list's scroll box. The Guild has the box.
XeenControls xeenSpellControls(const XeenControlArt &,const IndexedFrame *panel,const ScrollList &);
// The rows and the box of a list that is being scrolled, from `frame`.
EnhancedPicture xeenListPicture(const XeenControlArt &,const IndexedFrame &frame,ScrollList,std::size_t first);
// The Guild's description window, corrected and with the amounts and cost for the
// member, over the original one. It grows upwards when they need more room.
XeenControls xeenGuildSpellControls(const XeenControlArt &,const XeenSpellFacts &,std::uint32_t price,bool info);
XeenControls xeenOnWhomControls(const XeenControlArt &);
XeenControls xeenElementControls(const XeenControlArt &);
XeenControls xeenWhoWillControls(const XeenControlArt &,std::size_t members);
XeenControls xeenBeaconControls(const XeenControlArt &);
XeenControls xeenTravelPadControls(const XeenControlArt &,bool townPortal);
// The Battle Master's level and number of monsters, beside the question.
XeenControls xeenArenaPadControls(const XeenControlArt &);
XeenControls xeenBankPadControls(const XeenControlArt &);
XeenControls xeenOtherOptionsControls(const XeenControlArt &,unsigned endings);
XeenControls xeenDifficultyControls(const XeenControlArt &);
XeenControls xeenSaveFailureControls(const XeenControlArt &);
// Info in two columns with every party spell in force; empty when there is
// none, and the original window says it all. `under` is the frame below it.
XeenControls xeenInfoControls(const XeenControlArt &,const IndexedFrame &under,const XeenGameplayContext &,const std::string &wizardEye);
// A click that the screen ignores, sent as this key.
XeenControls xeenClickControls(unsigned key);
// The hint of an added button or of a button of the main screen at a point.
std::optional<MouseHint> xeenMouseHint(XeenLanguage,const XeenFontFormat &,const XeenKeyboard *,const EnhancedControls *,
    const InputContext &,int x,int y);
}
#endif
