#ifndef MMODERN_CORE_SCENE_VIEW_H
#define MMODERN_CORE_SCENE_VIEW_H

#include <cstdint>
#include <vector>

namespace mmodern {

// M127 smooth turning (dev-smooth-turning): the 3D view of a composed frame as it
// is behind the interface, in the frame's palette.
struct SceneView {
    static constexpr int left = 8, top = 8, width = 216, height = 132;
    std::uint64_t place = 0; // Map and cell.
    unsigned direction = 0;  // 0..3, clockwise.
    std::vector<std::uint8_t> pixels;
    std::vector<std::uint8_t> covered; // Nonzero where the interface is drawn.
};

} // namespace mmodern

#endif
