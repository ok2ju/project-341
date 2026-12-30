#pragma once

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world_state.h"

#include <cstdint>
#include <span>
#include <string>

namespace p341 {

struct LoadResult {
    bool ok = false;
    std::string message; // empty when ok
};

// The simulation (ADR 6.5). It holds two inputs that a tick never changes (the map and the config),
// the state and the events of the last tick. Nothing else, so a restored state goes on exactly as
// the run that it came from.
class World {
  public:
    // Resets everything, seeds the generator and places each active player on its spawn point, with
    // team A on side 0. The phase is then `Freeze` with a timer of 0, also when the config has no
    // freeze: the first tick starts the first round. The map must outlive the world. It is an error
    // when a side has too few spawn points, when the zone is on and the map has no zone, or when an
    // active slot has a character ID with no row. After an error the world is unchanged.
    LoadResult load(const MapData &newMap, const MatchConfig &newConfig, uint64_t seed);

    // One step of kTickSeconds. `cmds` holds one command per slot, kMaxPlayers in total. The
    // command of an inactive slot or a dead player is ignored. A living player fires in `Playing`
    // only, on every tick that holds fire with a refire timer of 0, a shot in the magazine of the
    // weapon in hand, no reload and no switch (PLAN 8). The kind `Projectile` also needs a free
    // place for the projectile. A switch starts by request in `Playing` and `RoundEnd`. A reload
    // starts by key in the same two phases, and by itself in `Playing` when fire is held with an
    // empty magazine. A skill is used in `Playing` only, on the tick on which its button goes down
    // (PLAN 14). In `Freeze` a command turns the view only, and in `MatchEnd` it does nothing.
    // Needs a `load` that returned ok. Allocates no memory.
    void tick(std::span<const UserCmd> cmds);

    // Changes the movement constants from the next tick on. Only the debug tuning panel calls it,
    // between ticks.
    void setMoveTuning(const MoveTuning &tuning);

    // Copies the state and empties the event list. Only tests and tools call it.
    void restoreState(const WorldState &newState);

    const WorldState &state() const { return worldState; }
    std::span<const GameEvent> events() const { return eventList.events(); } // of the last tick
    const MapData &map() const { return *mapData; }
    const MatchConfig &config() const { return matchConfig; }
    uint64_t hash() const; // FNV-1a 64 over the bytes of the state

  private:
    const MapData *mapData = nullptr;
    MatchConfig matchConfig;
    WorldState worldState;
    EventList eventList;
};

// The spawn point of `slot` in the current round (PLAN 7). nullptr: the map has too few on that
// side. The state cannot give its angle: a tick writes the yaw of the command over it.
const SpawnPoint *playerSpawn(const MapData &map, const WorldState &state, int slot);

// False when an active player has a float that is not a finite number, stands inside a brush or is
// outside the map (PLAN 11).
bool isValid(const World &world);

} // namespace p341
