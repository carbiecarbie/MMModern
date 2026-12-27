#ifndef MMODERN_CORE_ITEM_GESTURE_H
#define MMODERN_CORE_ITEM_GESTURE_H
#include <cstdint>
#include <optional>
#include <vector>
namespace mmodern {
// M124 Enhanced interface (approved deviation dev-enhanced). A dialog declares
// the rows that show an item; the window recognizes the gestures over them and
// asks the dialog's owner for what it draws. No rules live here.
struct ItemRow {
    int left,top,right,bottom;
    unsigned key;       // What an ordinary click on the row sends.
    // Identity of the shown item: its place and its record. A gesture names
    // it, and does nothing when it is no longer the one on that row.
    std::uint64_t item;
    bool draggable;
    // The item's text on the row, after its mark and number, down to bottom:
    // tall letters and long names leave the part that takes the click.
    int nameLeft=0,nameTop=0,nameRight=0;
    // A second click on the row is a gesture of its own (a spell to cast).
    bool doubleClick=false;
};
// A list of ten rows with the scroll box Enhanced puts between its arrows.
struct ScrollList {
    std::uint64_t id;            // Whose list it is; a scroll names it.
    int left,top,right,bottom;   // Where the box moves.
    std::size_t first,count;
    static constexpr std::size_t kRows=10;
    bool scrolls() const {return count>kRows;}
    std::size_t last() const {return scrolls()?count-kRows:0;}
    int boxHeight() const {
        const int height=int(std::size_t(bottom-top)*kRows/count);
        return height<12?12:height;
    }
    int boxTop(std::size_t row) const {
        const int room=bottom-top-boxHeight();
        return top+(row>=last()?room:int((row*std::size_t(room)+last()/2)/last()));
    }
    std::size_t rowAt(int y) const {
        const int room=bottom-top-boxHeight(),at=y-top;
        if(at<=0 || room<=0)return 0;
        return at>=room?last():(std::size_t(at)*last()+std::size_t(room)/2)/std::size_t(room);
    }
};
// An ARGB8888 picture at frame-pixel size, drawn over the finished frame.
struct OverlayImage {
    int width=0,height=0;
    std::vector<std::uint32_t> pixels;
};
// What the window shows while an item is dragged.
struct ItemDragView {
    OverlayImage name;      // Beside the pointer.
    OverlayImage label;     // Above the portrait: what the drop would do.
    std::uint32_t mark=0;   // Color of the outline around the portrait.
    std::uint32_t dim=0;    // Drawn over the row the item came from.
};
struct ItemDetailsView {
    OverlayImage window;
    int x=0,y=0;
    std::uint32_t mark=0;
    std::optional<unsigned> portrait; // The compared member's portrait, for an item.
};
}
#endif
