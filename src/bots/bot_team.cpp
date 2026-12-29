#include "bots/bot_team.h"

#include "sim/game_event.h"
#include "sim/match_config.h"
#include "sim/world_state.h"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <vector>

namespace p341 {

namespace {

// The round plan of PLAN 9 [tune].
constexpr std::array<LaneRow, 3> kRowsFor1{{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
constexpr std::array<LaneRow, 3> kRowsFor2{{{1, 0, 1}, {1, 1, 0}, {0, 1, 1}}};
constexpr std::array<LaneRow, 3> kRowsFor3{{{1, 1, 1}, {2, 0, 1}, {1, 0, 2}}};
constexpr std::array<LaneRow, 4> kRowsFor4{{{2, 1, 1}, {1, 1, 2}, {1, 2, 1}, {2, 0, 2}}};
constexpr std::array<LaneRow, 6> kRowsFor5{
    {{2, 1, 2}, {2, 2, 1}, {1, 2, 2}, {3, 1, 1}, {1, 1, 3}, {1, 3, 1}},
};
constexpr std::array<std::span<const LaneRow>, kMaxTeamSize + 1> kRows{
    {{}, kRowsFor1, kRowsFor2, kRowsFor3, kRowsFor4, kRowsFor5},
};

// `World` draws from stream 0 and the bots from the streams 1 to 10.
constexpr uint64_t kFirstTeamStream = 1 + kMaxPlayers;

std::size_t indexOf(int slot) { return static_cast<std::size_t>(slot % kMaxTeamSize); }

glm::vec3 originOf(const NavGraph &graph, int node) {
    return graph.nodes[static_cast<std::size_t>(node)].origin;
}

// The first spawn point of `side` in the order of the map file. Empty: the side has none.
std::optional<glm::vec3> firstSpawn(const MapData &map, int side) {
    const auto spawn = std::ranges::find(map.spawns, side, &SpawnPoint::side);
    return spawn == map.spawns.end() ? std::nullopt : std::optional(spawn->origin);
}

// The lane targets of PLAN 7: the first lane entity, the zone and the second lane entity.
std::optional<glm::vec3> targetOfLane(const MapData &map, int lane) {
    if (lane == 1) {
        return zoneCentre(map);
    }
    const std::size_t index = lane == 0 ? 0 : 1;
    return index < map.lanePoints.size() ? std::optional(map.lanePoints[index]) : std::nullopt;
}

// The point at `fraction` of the length of `path`, on the line through its nodes. Empty: no path.
std::optional<glm::vec3> pointOnPath(const NavGraph &graph, const NavPath &path, float fraction) {
    if (path.nodes.empty()) {
        return std::nullopt;
    }
    float left = fraction * path.length;
    for (std::size_t i = 1; i < path.nodes.size(); ++i) {
        const glm::vec3 from = originOf(graph, path.nodes[i - 1]);
        const glm::vec3 to = originOf(graph, path.nodes[i]);
        const float length = glm::distance(from, to);
        if (left < length) {
            return from + ((to - from) * (left / length));
        }
        left -= length;
    }
    return originOf(graph, path.nodes.back());
}

} // namespace

std::span<const LaneRow> roundPlanRows(int botsToPlace) {
    if (botsToPlace < 1 || botsToPlace > kMaxTeamSize) {
        return {};
    }
    return kRows[static_cast<std::size_t>(botsToPlace)];
}

std::optional<glm::vec3> zoneCentre(const MapData &map) {
    if (!map.zone) {
        return std::nullopt;
    }
    const glm::vec3 middle = (map.zone->mins + map.zone->maxs) * 0.5f;
    return glm::vec3(middle.x, middle.y, map.zone->mins.z);
}

bool isRoundStartTick(const World &world) {
    // A config with no freeze goes from Freeze to Playing inside the tick of the round start, so
    // that tick names Playing. With a freeze, a Playing event is the end of the freeze.
    const bool hasFreeze = !world.config().solo && world.config().freezeTicks != 0;
    const auto start = static_cast<uint8_t>(hasFreeze ? MatchPhase::Freeze : MatchPhase::Playing);
    return std::ranges::any_of(world.events(), [start](const GameEvent &event) {
        return event.type == EventType::MatchPhase && event.param == start;
    });
}

void BotTeam::reset(int newTeam, int newDifficulty, uint64_t seed, int newHumanSlot) {
    *this = BotTeam{};
    team = newTeam;
    teamDifficulty = newDifficulty;
    human = hasSlot(newHumanSlot) ? newHumanSlot : -1;
    rng = pcg32Seed(seed, kFirstTeamStream + static_cast<uint64_t>(newTeam));
    lanes.fill(-1);
    claims.fill(-1);
}

void BotTeam::update(const World &world, const NavGraph &graph) {
    // A fight of kFightTicks covers exactly that many calls, the call of the Damage event
    // included (ADR 8 rule 4): the count goes down before the events of this call are read.
    for (int &timer : fightTimers) {
        timer = std::max(timer - 1, 0);
    }
    if (isRoundStartTick(world)) {
        fightTimers.fill(0);
        claims.fill(-1);
        drawPlan(world, graph);
    }
    for (const GameEvent &event : world.events()) {
        if (event.type != EventType::Damage) {
            continue;
        }
        for (const int slot : {int{event.player}, int{event.other}}) { // the victim, the attacker
            if (hasSlot(slot)) {
                fightTimers[indexOf(slot)] = kFightTicks;
            }
        }
    }
}

bool BotTeam::inFight(int slot) const { return hasSlot(slot) && fightTimers[indexOf(slot)] > 0; }

// Finds the escort and the bots to place, draws one row and gives the lanes in slot order. The
// posts are new in each round, because the teams swap sides.
void BotTeam::drawPlan(const World &world, const NavGraph &graph) {
    lanes.fill(-1);
    posts.fill(std::nullopt);
    escort = -1;
    std::vector<int> bots; // to place, in slot order
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        // The slot test comes first, so the plan reads no enemy (ADR 9 rule 1).
        if (!hasSlot(slot) || slot == human ||
            !world.state().players[static_cast<std::size_t>(slot)].active) {
            continue;
        }
        if (human != -1 && escort == -1) {
            escort = slot;
        } else {
            bots.push_back(slot);
        }
    }
    if (bots.empty()) {
        return;
    }

    const std::span<const LaneRow> rows = roundPlanRows(static_cast<int>(bots.size()));
    const LaneRow &row =
        rows[static_cast<std::size_t>(pcg32Unit(rng) * static_cast<float>(rows.size()))];
    std::size_t placed = 0;
    for (std::size_t lane = 0; lane < row.size(); ++lane) {
        const int count = row[lane];
        for (int i = 0; i < count; ++i) {
            lanes[indexOf(bots[placed])] = static_cast<int>(lane);
            ++placed;
        }
    }

    const int sideOfTeamA = world.state().sideOfTeamA;
    const auto spawn = firstSpawn(world.map(), team == 0 ? sideOfTeamA : 1 - sideOfTeamA);
    if (!spawn) {
        return;
    }
    const int start = nearestNavNode(graph, *spawn);
    for (int lane = 0; lane < kLaneCount; ++lane) {
        if (const auto target = targetOfLane(world.map(), lane)) {
            const NavPath path = findNavPath(graph, start, nearestNavNode(graph, *target));
            posts[static_cast<std::size_t>(lane)] = pointOnPath(graph, path, kPostFraction);
        }
    }
}

int BotTeam::lane(int slot) const { return hasSlot(slot) ? lanes[indexOf(slot)] : -1; }

std::optional<glm::vec3> BotTeam::post(int slot) const {
    const int ownLane = lane(slot);
    return ownLane == -1 ? std::nullopt : posts[static_cast<std::size_t>(ownLane)];
}

std::optional<glm::vec3> BotTeam::laneTarget(const MapData &map, int slot) const {
    const int ownLane = lane(slot);
    return ownLane == -1 ? std::nullopt : targetOfLane(map, ownLane);
}

int BotTeam::claim(int slot) const { return hasSlot(slot) ? claims[indexOf(slot)] : -1; }

int BotTeam::claimNear(int slot, glm::vec3 target, const NavGraph &graph,
                       std::span<const float> times) {
    if (!hasSlot(slot)) {
        return -1;
    }
    release(slot);
    const auto isFree = [&](glm::vec3 origin) {
        return std::ranges::none_of(claims, [&](int claimed) {
            return claimed != -1 && glm::distance(originOf(graph, claimed), origin) < kClaimSpacing;
        });
    };
    int nearest = -1;
    float smallest = std::numeric_limits<float>::infinity();
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const glm::vec3 origin = graph.nodes[i].origin;
        const glm::vec3 offset = origin - target;
        const float squared = glm::dot(offset, offset);
        const bool isReachable = times.empty() || times[i] != kNavUnreachable;
        if (squared < smallest && isReachable && isFree(origin)) {
            smallest = squared;
            nearest = static_cast<int>(i);
        }
    }
    claims[indexOf(slot)] = nearest;
    return nearest;
}

void BotTeam::release(int slot) {
    if (hasSlot(slot)) {
        claims[indexOf(slot)] = -1;
    }
}

} // namespace p341
