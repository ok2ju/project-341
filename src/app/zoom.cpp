#include "app/zoom.h"

#include "sim/weapon.h"

#include <cstddef>

namespace p341 {

float zoomedFov(const WorldState &state, int viewSlot, float horizontalFov) {
    const PlayerState &viewer = state.players[static_cast<std::size_t>(viewSlot)];
    // `World::tick` stops the players at `MatchEnd`, so a zoom held until then would never end.
    if (!viewer.zoomed || state.phase == MatchPhase::MatchEnd) {
        return horizontalFov;
    }
    return weaponTable()[weaponInSlot(viewer, viewer.weaponSlot)].zoomFov;
}

float zoomedSensitivity(const WorldState &state, int humanSlot, float sensitivity,
                        float horizontalFov) {
    // The quotient is exactly 1 with no zoom.
    return sensitivity * (zoomedFov(state, humanSlot, horizontalFov) / horizontalFov);
}

} // namespace p341
