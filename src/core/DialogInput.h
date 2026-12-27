#ifndef MMODERN_CORE_DIALOG_INPUT_H
#define MMODERN_CORE_DIALOG_INPUT_H
#include "core/ItemGesture.h"
#include "core/PlayerAction.h"
#include <optional>
#include <vector>
namespace mmodern {
// Portable key symbols used by the presentation hit/key tables. ASCII letters
// and digits retain their values; SDL only translates platform key symbols.
namespace InputKey {
inline constexpr unsigned Escape=27, Enter=13, Space=32;
inline constexpr unsigned F1=256, Up=272, Down=273, Left=274, Right=275;
inline constexpr unsigned PageUp=276, PageDown=277, Home=278, End=279;
}
// DOS keyboard feedback has no tick dwell; mouse feedback waits for release.
// DAT 0x0e1ca..0x0e2b1 and 0x0e41e..0x0e430.
struct InputButton {
    const char *resource;
    unsigned frame;
    int x,y;
    unsigned pressedFrame() const noexcept { return frame | 1u; }
};
struct DialogHit {
    int left,top,right,bottom;
    unsigned key;
    std::optional<InputButton> button;
};
struct DialogInput {
    std::vector<DialogHit> hits;
    std::vector<unsigned> keys;
    bool anyKey=false, anyClick=false;
    bool retainKey=false; // Event continuations dispatch the actual acknowledged key.
    bool textEntry=false;
    // The shared getString entry (save name, character name, Event word),
    // as opposed to numeric entry. Russian getString accepts 0x20-0xff and
    // deletes on Left (M110 Part C).
    bool stringEntry=false;
    // Free text without a character set, such as the setup screen's path
    // line: a game controller (M115) has no characters to cycle there.
    bool freeText=false;
    // The Russian program key set of this dialog (XeenKeyboard); English
    // ignores it.
    const char *keySet=nullptr;
    // Original Events::isKeyMousePressed waits accept either mouse button
    // and ignore modifier-only keys. Opt in for dialogs using that wait.
    bool keyMouseWait=false;
    // Preserve the order of fresh clicks and key presses across redraws of this list.
    bool queuePresses=false;
    // A click outside every hit delivers this key, for DOS dialogs whose key
    // switch also receives the button lookup's zero (control panel).
    std::optional<unsigned> missKey;
    // The item rows on screen (M124). Only the Enhanced interface reads them.
    std::vector<ItemRow> items;
    // The key and button that explain one of those rows, where there is one; the
    // window opens it itself, like the right button on the row.
    struct Details {unsigned key;std::uint64_t item;};
    std::optional<Details> details;
    std::optional<ScrollList> list;
    // It waits for the player, unlike the empty input of an animation.
    bool waits() const {return anyKey || anyClick || textEntry || !keys.empty() || !hits.empty();}
    const ItemRow *itemAt(int x,int y) const {
        for(const auto &row:items) if(x>=row.left && x<row.right && y>=row.top && y<row.bottom) return &row;
        return nullptr;
    }
    const ItemRow *item(std::uint64_t identity) const {
        for(const auto &row:items) if(row.item==identity) return &row;
        return nullptr;
    }
    // The party portrait at a point, by position, where the dialog has them.
    const DialogHit *portraitAt(int x,int y) const {
        for(const auto &hit:hits) if(hit.key>=InputKey::F1 && hit.key<InputKey::F1+6 &&
            x>=hit.left && x<hit.right && y>=hit.top && y<hit.bottom) return &hit;
        return nullptr;
    }
    std::optional<InputButton> button(unsigned key) const {
        for(const auto &hit:hits) if(hit.key==key) return hit.button;
        return {};
    }
    std::optional<PlayerAction> key(unsigned key) const {
        for(auto allowed:keys) if(key==allowed) return DialogKeyAction{key};
        if(anyKey) return retainKey?PlayerAction{DialogKeyAction{key}}:PlayerAction{AcknowledgeAction{}};
        return {};
    }
    std::optional<PlayerAction> click(int x,int y) const {
        if(x<0 || y<0 || x>=320 || y>=200) return {};
        if(anyClick) return AcknowledgeAction{};
        for(const auto &hit:hits) if(x>=hit.left && x<hit.right && y>=hit.top && y<hit.bottom)
            return DialogKeyAction{hit.key};
        if(missKey) return DialogKeyAction{*missKey};
        return {};
    }
};
}
#endif
