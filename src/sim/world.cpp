#include "sim/world.h"

#include "core/log.h"
#include "sim/character.h"
#include "sim/move.h"
#include "sim/projectile.h"
#include "sim/skill.h"
#include "sim/trace.h"
#include "sim/weapon.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdio>
#include <utility>

namespace p341 {

namespace {

// The spawn point `index` of `side`, counted in file order (PLAN 7), or nullptr.
const SpawnPoint *findSpawn(const MapData &map, int side, int index) {
    for (const SpawnPoint &spawn : map.spawns) {
        if (spawn.side == side && index-- == 0) {
            return &spawn;
        }
    }
    return nullptr;
}

// The number of active players of `team`. They are the first slots of the team.
int activePlayers(const MatchConfig &config, int team) {
    if (config.solo) {
        return team == 0 ? 1 : 0;
    }
    return config.teamSize;
}

bool isZoneOn(const MatchConfig &config) { return config.zoneWinTicks > 0 && !config.solo; }

bool isActiveSlot(const MatchConfig &config, int slot) {
    return slot % kMaxTeamSize < activePlayers(config, teamOf(slot));
}

// Returns why the match cannot start on this map, or an empty text.
std::string loadError(const MapData &map, const MatchConfig &config) {
    if (!config.solo && (config.teamSize < 1 || config.teamSize > kMaxTeamSize)) {
        return "teamSize is " + std::to_string(config.teamSize) + ", but it must be 1 to " +
               std::to_string(kMaxTeamSize);
    }
    for (int side = 0; side < kTeamCount; ++side) {
        const int needed = activePlayers(config, side); // team A is on side 0
        if (needed > 0 && findSpawn(map, side, needed - 1) == nullptr) {
            return "side " + std::to_string(side) + " of the map has fewer than " +
                   std::to_string(needed) + " spawn points";
        }
    }
    if (isZoneOn(config) && !map.zone) {
        return "the map has no zone, but zoneWinTicks is " + std::to_string(config.zoneWinTicks);
    }
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const uint8_t character = config.characters[slot];
        if (isActiveSlot(config, slot) && character != kNone &&
            character >= characterTable().size()) {
            return "slot " + std::to_string(slot) + " has the character " +
                   std::to_string(character) + ", which is not in the roster";
        }
    }
    return {};
}

bool isFinite(glm::vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool isPlayerValid(const MapData &map, const PlayerState &player) {
    if (!isFinite(player.origin) || !isFinite(player.velocity) || !std::isfinite(player.yaw) ||
        !std::isfinite(player.pitch) || !std::isfinite(player.footstepDistance) ||
        !std::isfinite(player.recoilOffset.pitch) || !std::isfinite(player.recoilOffset.yaw)) {
        return false;
    }
    if (glm::any(glm::lessThan(player.origin, map.mins)) ||
        glm::any(glm::greaterThan(player.origin, map.maxs))) {
        return false;
    }
    return !traceBox(map, player.origin, player.origin, kPlayerMins, playerMaxs(player.crouched))
                .startSolid;
}

// Resets everything that PLAN 8 lists under "Round start" and leaves the state in front of the
// first tick of the round. The teams swap sides here, after the point that makes the sum of the
// scores `roundsToWin` - 1. A draw brings no point, so it never swaps.
void startRound(const MapData &map, const MatchConfig &config, WorldState &state) {
    const bool gavePoint =
        state.lastResult == RoundResult::TeamA || state.lastResult == RoundResult::TeamB;
    if (gavePoint && state.roundsWon[0] + state.roundsWon[1] == config.roundsToWin - 1) {
        state.sideOfTeamA = 1;
    }
    state.phase = MatchPhase::Freeze;
    state.phaseTimer = 0;
    state.roundTimer = 0;
    state.zoneCounter = {};
    state.zoneUnlocked = false;
    state.zoneHolder = kNone;
    state.areas = {};
    state.projectiles = {};
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        if (!player.active) {
            continue;
        }
        // loadError checked the number of spawn points
        const SpawnPoint *spawn = playerSpawn(map, state, slot);
        const PlayerState before = player;
        player = PlayerState{};
        player.kills = before.kills; // the counts hold for the match
        player.deaths = before.deaths;
        player.active = true;
        player.alive = true;
        player.health = kFullHealth;
        player.origin = spawn->origin;
        player.yaw = spawn->angle;
        player.character = config.characters[slot];
        refillWeapons(player);
        updateGrounded(map, config.move, player); // so the first tick emits no Land
    }
}

void emitPhase(EventList &events, MatchPhase phase) {
    events.push({.type = EventType::MatchPhase, .param = static_cast<uint8_t>(phase)});
}

// Step 1 of the tick (ADR 8): changes the phase when its time is over and advances the timers.
void advancePhase(const MapData &map, const MatchConfig &config, WorldState &state,
                  EventList &events) {
    const MatchPhase before = state.phase;
    if (state.phase == MatchPhase::RoundEnd && state.phaseTimer >= config.roundEndTicks) {
        if (std::ranges::max(state.roundsWon) >= config.roundsToWin) {
            state.phase = MatchPhase::MatchEnd;
            state.phaseTimer = 0;
        } else {
            startRound(map, config, state);
        }
    }
    const bool isRoundStart = state.phase == MatchPhase::Freeze && state.phaseTimer == 0;
    if (state.phase == MatchPhase::Freeze &&
        (config.solo || state.phaseTimer >= config.freezeTicks)) {
        state.phase = MatchPhase::Playing;
        state.phaseTimer = 0;
    }
    ++state.phaseTimer;
    if (state.phase == MatchPhase::Playing && !config.solo) {
        ++state.roundTimer;
    }
    if (isRoundStart || state.phase != before) {
        emitPhase(events, state.phase);
    }
}

// True when a living player of `team` has its box in the zone. A box that only touches the volume
// is not in it.
bool isTeamInZone(const Brush &zone, const WorldState &state, int team) {
    for (int slot = team * kMaxTeamSize; slot < (team + 1) * kMaxTeamSize; ++slot) {
        const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        if (player.active && player.alive &&
            boxOverlapsBrush(zone, player.origin, kPlayerMins, playerMaxs(player.crouched))) {
            return true;
        }
    }
    return false;
}

// Step 5 of the tick (ADR 8): unlocks the zone and counts for the team that holds it alone. The
// first gain comes one tick after the unlock time, so the earliest win is at a round timer of
// `zoneUnlockTicks` + `zoneWinTicks`.
void updateZone(const MapData &map, const MatchConfig &config, WorldState &state,
                EventList &events) {
    // loadError made sure that a map has a zone when the zone is on
    if (state.phase != MatchPhase::Playing || !isZoneOn(config) || !map.zone) {
        return;
    }
    if (!state.zoneUnlocked && state.roundTimer >= config.zoneUnlockTicks) {
        state.zoneUnlocked = true;
        events.push({.type = EventType::ZoneUnlock});
    }
    state.zoneHolder = kNone;
    if (state.roundTimer <= config.zoneUnlockTicks) {
        return;
    }
    const bool isTeamAIn = isTeamInZone(*map.zone, state, 0);
    const bool isTeamBIn = isTeamInZone(*map.zone, state, 1);
    if (isTeamAIn != isTeamBIn) {
        state.zoneHolder = isTeamAIn ? 0 : 1;
        ++state.zoneCounter[state.zoneHolder];
    }
}

// What the round limit compares, in this order (PLAN 8).
struct Standing {
    int32_t living = 0;
    int32_t health = 0; // of the living players
    int32_t zoneCounter = 0;

    auto operator<=>(const Standing &) const = default;
};

Standing standingOf(const WorldState &state, int team) {
    Standing standing;
    standing.zoneCounter = state.zoneCounter[static_cast<std::size_t>(team)];
    for (int slot = team * kMaxTeamSize; slot < (team + 1) * kMaxTeamSize; ++slot) {
        const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        if (player.active && player.alive) {
            ++standing.living;
            standing.health += player.health;
        }
    }
    return standing;
}

// The result at the end of a `Playing` tick, or None when the round goes on.
RoundResult roundResult(const MatchConfig &config, const WorldState &state) {
    const Standing teamA = standingOf(state, 0);
    const Standing teamB = standingOf(state, 1);
    if (teamA.living == 0 && teamB.living == 0) {
        return RoundResult::Draw;
    }
    if (teamA.living > 0 && teamB.living > 0) {
        // One counter at most gains per tick, so the two teams never get there together.
        if (isZoneOn(config) && teamA.zoneCounter >= config.zoneWinTicks) {
            return RoundResult::TeamA;
        }
        if (isZoneOn(config) && teamB.zoneCounter >= config.zoneWinTicks) {
            return RoundResult::TeamB;
        }
        if (config.roundLimitTicks <= 0 || state.roundTimer < config.roundLimitTicks) {
            return RoundResult::None;
        }
    }
    // A team with no living player loses to any other team, so one order serves the dead team and
    // the round limit.
    if (teamA == teamB) {
        return RoundResult::Draw;
    }
    return teamA > teamB ? RoundResult::TeamA : RoundResult::TeamB;
}

// Step 6 of the tick (ADR 8).
void decideRound(const MatchConfig &config, WorldState &state, EventList &events) {
    if (state.phase != MatchPhase::Playing || config.solo) {
        return;
    }
    const RoundResult result = roundResult(config, state);
    if (result == RoundResult::None) {
        return;
    }
    if (result != RoundResult::Draw) {
        ++state.roundsWon[result == RoundResult::TeamA ? 0 : 1];
    }
    state.lastResult = result;
    state.phase = MatchPhase::RoundEnd;
    state.phaseTimer = 0;
    emitPhase(events, state.phase);
}

} // namespace

LoadResult World::load(const MapData &newMap, const MatchConfig &newConfig, uint64_t seed) {
    if (std::string error = loadError(newMap, newConfig); !error.empty()) {
        return {.ok = false, .message = std::move(error)};
    }
    mapData = &newMap;
    matchConfig = newConfig;
    worldState = WorldState{};
    worldState.rng = pcg32Seed(seed, 0);
    eventList.clear();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        worldState.players[static_cast<std::size_t>(slot)].active = isActiveSlot(matchConfig, slot);
    }
    startRound(newMap, matchConfig, worldState);
    return {.ok = true, .message = {}};
}

void World::tick(std::span<const UserCmd> cmds) {
    assert(cmds.size() == worldState.players.size());
    eventList.clear();
    ++worldState.tick;
    advancePhase(*mapData, matchConfig, worldState, eventList);
    if (worldState.phase == MatchPhase::MatchEnd) {
        return;
    }
    advanceSkills(worldState); // before every player, because a skill can act on another one
    for (std::size_t slot = 0; slot < worldState.players.size(); ++slot) {
        PlayerState &player = worldState.players[slot];
        if (!player.active || !player.alive) {
            continue;
        }
        const UserCmd &cmd = cmds[slot];
        player.yaw = cmd.yaw;
        player.pitch = cmd.pitch;
        advanceWeaponTimers(player); // in every phase that ticks, like the recovery of the recoil
        if (worldState.phase == MatchPhase::Freeze) {
            recoverRecoil(player);
            continue;
        }
        useSkills(*mapData, matchConfig, cmd, static_cast<int>(slot), worldState, eventList);
        movePlayer(*mapData, matchConfig.move, cmd, static_cast<int>(slot), worldState, eventList);
        if (!updateWeapon(*mapData, cmd, static_cast<int>(slot), worldState, eventList)) {
            recoverRecoil(player);
        }
        player.lastButtons = cmd.buttons;
    }
    advanceProjectiles(*mapData, worldState, eventList);
    updateZone(*mapData, matchConfig, worldState, eventList);
    decideRound(matchConfig, worldState, eventList);
    if (eventList.dropped() > 0) {
        constexpr std::size_t kMaxLine = 64;
        std::array<char, kMaxLine> line{}; // a std::string could allocate
        std::snprintf(line.data(), line.size(), "tick dropped %d events", eventList.dropped());
        logWarn(line.data());
    }
}

void World::setMoveTuning(const MoveTuning &tuning) { matchConfig.move = tuning; }

void World::restoreState(const WorldState &newState) {
    worldState = newState;
    eventList.clear();
}

uint64_t World::hash() const {
    constexpr uint64_t kOffset = 14695981039346656037ULL;
    constexpr uint64_t kPrime = 1099511628211ULL;
    uint64_t result = kOffset;
    for (const std::byte byte : std::as_bytes(std::span(&worldState, 1))) {
        result ^= std::to_integer<uint64_t>(byte);
        result *= kPrime;
    }
    return result;
}

const SpawnPoint *playerSpawn(const MapData &map, const WorldState &state, int slot) {
    const int side = teamOf(slot) == 0 ? state.sideOfTeamA : 1 - state.sideOfTeamA;
    return findSpawn(map, side, slot % kMaxTeamSize);
}

bool isValid(const World &world) {
    return std::ranges::all_of(world.state().players, [&world](const PlayerState &player) {
        return !player.active || isPlayerValid(world.map(), player);
    });
}

} // namespace p341
