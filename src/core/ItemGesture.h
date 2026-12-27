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
    // Where the item's name starts, after the row's mark and number.
    int nameLeft;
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
    std::optional<unsigned> portrait; // The compared member's portrait.
};
}
#endif
