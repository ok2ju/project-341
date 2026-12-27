#pragma once

// Helpers for the tests of T13: the magazine, the reserve, the reload timer and the recoil of a
// player, read from state() and set through restoreState, and the commands of the weapon step. The
// maps, the player helpers, the round helpers and the shot helpers come from the locked folders of
// T06, T07, T10 and T12 (choice 13 of plan.md).

#include <doctest/doctest.h>

#include "core/pcg32.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"

#include <cstddef>
#include <cstdint>
#include <ostream>

namespace weapons {

// The tolerances of plan.md: for a value of `currentSpread`, and for a part of `recoilOffset` in
// degrees.
inline constexpr float kSpreadTolerance = 1e-6f;
inline constexpr float kAngleTolerance = 1e-3f;

// The view of slot 0 on its spawn point of `shots::arena()`, (-512, 0, 24), toward the west wall
// at X -1024. The wall is 512 units away, at right angles, and no player stands there.
inline constexpr float kWallYaw = 180.0f;

// `step` of plan.md: what a part of `recoilOffset` recovers in one tick.
inline float recoverStep(const p341::WeaponRow &row) {
    return row.recoilRecover * p341::kTickSeconds;
}

inline bool isNearAngle(float value, float expected) {
    return players::isNear(value, expected, kAngleTolerance);
}

// --- State ---------------------------------------------------------------------------------------

// `mag` and `res` of plan.md: index 0 of `magazine` and of `reserve`.
struct Ammo {
    std::int32_t mag = 0;
    std::int32_t res = 0;

    bool operator==(const Ammo &) const = default;
};

// doctest prints an Ammo as "mag 30, res -1" in a failed check.
inline std::ostream &operator<<(std::ostream &out, const Ammo &ammo) {
    return out << "mag " << ammo.mag << ", res " << ammo.res;
}

inline Ammo ammoOf(const p341::World &world, int slot = shots::kShooter) {
    const p341::PlayerState &player = players::playerOf(world, slot);
    return {player.magazine[0], player.reserve[0]};
}

inline std::int32_t magOf(const p341::World &world, int slot = shots::kShooter) {
    return ammoOf(world, slot).mag;
}

inline std::int32_t reloadTimerOf(const p341::World &world, int slot = shots::kShooter) {
    return players::playerOf(world, slot).reloadTimer;
}

inline p341::RecoilOffset recoilOf(const p341::World &world, int slot = shots::kShooter) {
    return players::playerOf(world, slot).recoilOffset;
}

// Restores `mag` and `res` of `slot`.
inline void setAmmo(p341::World &world, int slot, std::int32_t mag, std::int32_t res) {
    shots::editPlayer(world, slot, [mag, res](p341::PlayerState &player) {
        player.magazine[0] = mag;
        player.reserve[0] = res;
    });
}

inline void setRecoil(p341::World &world, int slot, p341::RecoilOffset recoil) {
    shots::editPlayer(world, slot,
                      [recoil](p341::PlayerState &player) { player.recoilOffset = recoil; });
}

// Restores a state from which `slot` fires on the next Playing tick that holds fire: a full
// magazine, no reload and no refire wait. Its recoil is `recoil`. The generator goes on.
inline void readyShot(p341::World &world, int slot, p341::RecoilOffset recoil = {}) {
    const std::int32_t full = shots::baseRow().magazine;
    shots::editPlayer(world, slot, [full, recoil](p341::PlayerState &player) {
        player.magazine[0] = full;
        player.reloadTimer = 0;
        player.refireTimer = 0;
        player.recoilOffset = recoil;
    });
}

// A world on `shots::arena()` after the first tick of its first round, which is a Playing tick with
// the neutral config. Slot 0 stands on its spawn point (-512, 0, 24) and slot 5 on (512, 0, 24).
struct PlayingWorld {
    p341::MapData map = shots::arena();
    p341::World world;

    explicit PlayingWorld(const p341::MatchConfig &config = p341::neutralMatchConfig()) {
        shots::startPlaying(world, map, config);
    }

    // The world points at `map`.
    PlayingWorld(const PlayingWorld &) = delete;
    PlayingWorld &operator=(const PlayingWorld &) = delete;
};

// --- Commands ------------------------------------------------------------------------------------

// Fire held with the level view toward the west wall.
inline p341::UserCmd wallFire(std::uint16_t moreButtons = 0) {
    return shots::fireAlong(kWallYaw, 0.0f, moreButtons);
}

// The reload key and nothing else.
inline p341::UserCmd reloadCmd() { return players::buttonCmd(p341::kButtonReload); }

// --- Results -------------------------------------------------------------------------------------

// The WeaponFire events of `slot` in the last tick: 1 on a shot tick, 0 if not.
inline int shotCount(const p341::World &world, int slot = shots::kShooter) {
    return players::eventCount(world, p341::EventType::WeaponFire, slot);
}

inline bool sameRng(const p341::Pcg32 &a, const p341::Pcg32 &b) {
    return a.state == b.state && a.inc == b.inc;
}

// `rng` after `draws` more draws.
inline p341::Pcg32 afterDraws(p341::Pcg32 rng, int draws) {
    for (int i = 0; i < draws; ++i) {
        p341::pcg32Next(rng);
    }
    return rng;
}

} // namespace weapons
