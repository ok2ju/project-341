#pragma once

#include "app/options.h"
#include "map/map.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include <cstdint>
#include <string>
#include <string_view>

namespace p341 {

struct MatchStart {
    bool ok = false;
    std::string message; // empty when ok
};

// The map and the world of one match, and the state before the last tick. The human is slot 0. It
// needs no window, so a test can drive it.
class Match {
  public:
    Match() = default;
    // The world holds a pointer to the map of its match.
    Match(const Match &) = delete;
    Match &operator=(const Match &) = delete;
    Match(Match &&) = delete;
    Match &operator=(Match &&) = delete;
    ~Match() = default;

    // Loads the map of `options` from the folder `assetDir` (UTF-8) and places the players. Call it
    // once. Every other function needs a start that returned ok.
    MatchStart start(const Options &options, std::string_view assetDir, uint64_t seed);

    // One tick (ADR 7, step 3). Every slot but the human sends an empty command until T22.
    void tick(const UserCmd &human);

    void setMoveTuning(const MoveTuning &tuning) { matchWorld.setMoveTuning(tuning); }

    const World &world() const { return matchWorld; }
    const WorldState &previous() const { return previousState; }

  private:
    MapData map;
    World matchWorld;
    WorldState previousState;
};

} // namespace p341
