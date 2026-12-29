#include <doctest/doctest.h>

#include "app/zoom.h"
#include "map/map.h"
#include "sim/character.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

using namespace p341;

// Decision 479: the players do not tick at `MatchEnd`, so a zoom held until then stays in the
// state.
TEST_CASE("zoom: the view and the mouse are not zoomed at MatchEnd") {
    constexpr std::size_t kViewer = 0;
    constexpr float kFov = 100.0f;
    constexpr float kSensitivity = 0.5f;
    const MapResult map = loadMap(std::string(P341_SUPPORT_MAP_DIR) + "/flat.map");
    REQUIRE_MESSAGE(map.ok, map.message);
    const MatchConfig config = neutralMatchConfig();
    World world;
    REQUIRE(world.load(map.map, config, 1).ok);

    // The last tick of the last round, with a zoomed rifle in hand.
    WorldState state = world.state();
    state.phase = MatchPhase::RoundEnd;
    state.phaseTimer = config.roundEndTicks;
    state.roundsWon[0] = config.roundsToWin;
    PlayerState &viewer = state.players[kViewer];
    viewer.weaponSlot = kSignatureSlot;
    viewer.zoomed = true;
    for (std::size_t id = 0; id < characterTable().size(); ++id) {
        viewer.character = static_cast<uint8_t>(id);
        if (weaponTable()[weaponInSlot(viewer, kSignatureSlot)].zoomFov > 0.0f) {
            break;
        }
    }
    REQUIRE(zoomedFov(state, kViewer, kFov) < kFov);
    REQUIRE(zoomedSensitivity(state, kViewer, kSensitivity, kFov) < kSensitivity);
    world.restoreState(state);

    const std::array<UserCmd, kMaxPlayers> released{};
    world.tick(released);

    REQUIRE(world.state().phase == MatchPhase::MatchEnd);
    CHECK(zoomedFov(world.state(), kViewer, kFov) == kFov);
    CHECK(zoomedSensitivity(world.state(), kViewer, kSensitivity, kFov) == kSensitivity);
}
