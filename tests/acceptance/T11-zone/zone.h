#pragma once

// Helpers for the tests of T11: the zone map, the spots in and clear of the zone volume, the ticks
// up to the unlock and the ZoneUnlock events. The map text, the player helpers and the round
// helpers come from the locked folders of T06, T07 and T10 (choice 7 of plan.md).

#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <string>

namespace zone {

// Test inputs for `zoneUnlockTicks` and `zoneWinTicks` (`U` and `W` of plan.md). With kLongWin no
// test reaches a zone win by accident.
inline constexpr int kUnlock = 3;
inline constexpr int kLongWin = 50;
inline constexpr int kShortWin = 4;

// `zoneHolder` as an int when no team gained.
inline constexpr int kNobody = p341::kNone;

// The zone volume of the zone map. It stands on the floor in the middle of the room.
inline constexpr glm::vec3 kZoneMins{-128.0f, -128.0f, 0.0f};
inline constexpr glm::vec3 kZoneMaxs{128.0f, 128.0f, 128.0f};

// The origin Z of a player that stands on the floor of the room (top at Z 0).
inline constexpr float kFloorOriginZ = -p341::kPlayerMins.z;

// --- The map and the config ----------------------------------------------------------------------

// The room of flat.map with `teamSize` spawn points per side and the zone volume. The spawn points
// are 384 units clear of the volume.
inline p341::MapData zoneMap(int teamSize) {
    const float spawnX = 512.0f;
    const float spawnGap = 64.0f;
    std::string spawns;
    for (int i = 0; i < teamSize; ++i) {
        const float y = spawnGap * static_cast<float>(i);
        spawns += movement::spawn({-spawnX, y, kFloorOriginZ}, 0.0f, 0);
        spawns += movement::spawn({spawnX, y, kFloorOriginZ}, 180.0f, 1);
    }
    p341::MapData map =
        movement::parsed(movement::entity("worldspawn", "", movement::roomBrushes()) + spawns +
                         movement::entity("zone", "", movement::box(kZoneMins, kZoneMaxs, "zone")));
    REQUIRE(map.zone.has_value());
    return map;
}

// The neutral config with the zone on: `U` is kUnlock and `W` is `zoneWinTicks`.
inline p341::MatchConfig zoneConfig(int zoneWinTicks = kLongWin) {
    p341::MatchConfig config = p341::neutralMatchConfig();
    config.zoneUnlockTicks = kUnlock;
    config.zoneWinTicks = zoneWinTicks;
    return config;
}

// --- Players -------------------------------------------------------------------------------------

// Where `slot` stands "in": on the floor, with its whole box at least 49 units inside each side
// face of the volume. The spots of two slots are 64 units or more apart.
inline glm::vec3 inSpot(int slot) {
    const float step = 64.0f;
    const float x = p341::teamOf(slot) == rounds::kTeamA ? -step : step;
    return {x, step * static_cast<float>(slot % p341::kMaxTeamSize) - step, kFloorOriginZ};
}

// "In" of plan.md.
inline void putIn(p341::World &world, int slot) {
    players::placeOnGround(world, slot, inSpot(slot));
}

// "Out" of plan.md: back on the spawn point of the slot.
inline void putOut(p341::World &world, int slot) {
    players::placeOnGround(world, slot,
                           rounds::spawnOrigin(world.map(), slot, world.state().sideOfTeamA));
}

// --- Ticks and state -----------------------------------------------------------------------------

// Runs empty ticks up to the unlock tick: the Playing tick with `roundTimer` `zoneUnlockTicks`.
// The next tick is the first one on which a counter can gain.
inline void enterUnlockTick(p341::World &world) {
    rounds::enterPlaying(world);
    const int unlock = world.config().zoneUnlockTicks;
    REQUIRE(world.state().roundTimer <= unlock);
    rounds::idle(world, unlock - world.state().roundTimer);
    REQUIRE(world.state().phase == p341::MatchPhase::Playing);
    REQUIRE(world.state().roundTimer == unlock);
}

// Sets `roundTimer` and the counters. A timer of `zoneUnlockTicks` or more comes with an unlocked
// zone (plan.md, the rule for restored states).
inline void restoreZone(p341::World &world, int roundTimer, rounds::Score zoneCounter) {
    p341::WorldState state = world.state();
    state.roundTimer = roundTimer;
    state.zoneUnlocked = roundTimer >= world.config().zoneUnlockTicks;
    state.zoneCounter = zoneCounter;
    world.restoreState(state);
}

// `zoneHolder` as an int: kTeamA, kTeamB or kNobody.
inline int holderOf(const p341::World &world) { return world.state().zoneHolder; }

// `value` for `team` and 0 for the other team. kNobody gives {0, 0}.
inline rounds::Score scoreOf(int team, int value) {
    rounds::Score score{0, 0};
    if (team != kNobody) {
        score[static_cast<std::size_t>(team)] = value;
    }
    return score;
}

// --- Events --------------------------------------------------------------------------------------

// The ZoneUnlock events of the last tick as text: "" for none, "ZoneUnlock" for one. An event with
// a field that is not the default gets a "!" after its name.
inline std::string unlockEvents(const p341::World &world) {
    std::string text;
    for (const p341::GameEvent &event : world.events()) {
        if (event.type != p341::EventType::ZoneUnlock) {
            continue;
        }
        const bool isClean = event.player == p341::kNone && event.other == p341::kNone &&
                             event.param == 0 && event.zone == p341::HitZone::None &&
                             event.amount == 0.0f && event.pos == glm::vec3(0.0f) &&
                             event.pos2 == glm::vec3(0.0f);
        text += text.empty() ? "" : " ";
        text += "ZoneUnlock";
        text += isClean ? "" : "!";
    }
    return text;
}

} // namespace zone
