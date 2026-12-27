#include "sim/world.h"

#include "core/log.h"
#include "sim/move.h"
#include "sim/trace.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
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
    return {};
}

bool isFinite(glm::vec3 v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

bool isPlayerValid(const MapData &map, const PlayerState &player) {
    if (!isFinite(player.origin) || !isFinite(player.velocity) || !std::isfinite(player.yaw) ||
        !std::isfinite(player.pitch) || !std::isfinite(player.footstepDistance)) {
        return false;
    }
    if (glm::any(glm::lessThan(player.origin, map.mins)) ||
        glm::any(glm::greaterThan(player.origin, map.maxs))) {
        return false;
    }
    return !traceBox(map, player.origin, player.origin, kPlayerMins, playerMaxs(player.crouched))
                .startSolid;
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
        const int team = teamOf(slot);
        const int index = slot % kMaxTeamSize;
        if (index >= activePlayers(matchConfig, team)) {
            continue;
        }
        const SpawnPoint *spawn = findSpawn(newMap, team, index); // loadError checked the count
        PlayerState &player = worldState.players[static_cast<std::size_t>(slot)];
        player.active = true;
        player.alive = true;
        player.origin = spawn->origin;
        player.yaw = spawn->angle;
        updateGrounded(newMap, matchConfig.move, player); // so the first tick emits no Land
    }
    return {.ok = true, .message = {}};
}

void World::tick(std::span<const UserCmd> cmds) {
    assert(cmds.size() == worldState.players.size());
    eventList.clear();
    ++worldState.tick;
    for (std::size_t slot = 0; slot < worldState.players.size(); ++slot) {
        PlayerState &player = worldState.players[slot];
        if (!player.active || !player.alive) {
            continue;
        }
        const UserCmd &cmd = cmds[slot];
        player.yaw = cmd.yaw;
        player.pitch = cmd.pitch;
        movePlayer(*mapData, matchConfig.move, cmd, static_cast<int>(slot), worldState, eventList);
        player.lastButtons = cmd.buttons;
    }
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

bool isValid(const World &world) {
    return std::ranges::all_of(world.state().players, [&world](const PlayerState &player) {
        return !player.active || isPlayerValid(world.map(), player);
    });
}

} // namespace p341
