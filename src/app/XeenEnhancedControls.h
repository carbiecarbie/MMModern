#ifndef MMODERN_XEEN_ENHANCED_CONTROLS_H
#define MMODERN_XEEN_ENHANCED_CONTROLS_H
#include "core/EnhancedControls.h"
#include "core/IndexedFrame.h"
#include "core/InputContext.h"
#include "core/XeenKeyboard.h"
#include "formats/xeen/XeenDosText.h"
#include "formats/xeen/XeenFontFormat.h"
#include "games/xeen/XeenDialogView.h"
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
XeenControls xeenStripControls(const XeenControlArt &,bool combat,bool armed,double light);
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
