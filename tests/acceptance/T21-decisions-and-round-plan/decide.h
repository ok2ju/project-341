#pragma once

// Helpers for the tests of T21: the field map, a team with its bots, one loop of plan.md, the
// decision call of a slot, the goal as text, the ways to a round start, and the post and the claim
// rule as a test computes them. The map text, the player helpers, the round helpers, the graph
// helpers and the belief helpers come from the folders of T06, T07, T10, T19 and T20 (plan.md,
// Interface, "Helpers"). `nav::` comes with the header of T19.
//
// The command of a bot turns its player (T22). `loopStill` drops the commands of the bots, so there
// a test turns a player only through `restoreState`. Every player that is not a bot gets
// `senses::holdStill`, because an empty command has yaw 0 and turns the player.

#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "bots/perception.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"
#include "acceptance/T19-bot-movement/follow.h"
#include "acceptance/T20-perception/senses.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <vector>

namespace decide {

using players::playerOf;

inline constexpr std::uint64_t kSeed = 341;
inline constexpr int kDifficulty = 3; // the default of PLAN 9. T21 does not read it
inline constexpr int kNoHuman = -1;

// "Within 0.01" of plan.md, for a post.
inline constexpr float kPostTolerance = 0.01f;

// A player under this speed, in units per second, stands still.
inline constexpr float kRestSpeed = 1.0f;

inline constexpr float kEast = 0.0f; // yaw, degrees
inline constexpr float kWest = 180.0f;

inline const char *name(p341::GoalKind kind) {
    switch (kind) {
    case p341::GoalKind::Fight:
        return "Fight";
    case p341::GoalKind::Retreat:
        return "Retreat";
    case p341::GoalKind::Zone:
        return "Zone";
    case p341::GoalKind::Help:
        return "Help";
    case p341::GoalKind::LanePost:
        return "LanePost";
    case p341::GoalKind::Follow:
        return "Follow";
    case p341::GoalKind::Chase:
        return "Chase";
    case p341::GoalKind::Hold:
        return "Hold";
    }
    return "?";
}

} // namespace decide

// doctest prints a goal kind by name in a failed check. This stands before the first check of
// this header, so that every check sees it.
namespace p341 {

inline std::ostream &operator<<(std::ostream &out, GoalKind kind) {
    return out << decide::name(kind);
}

} // namespace p341

namespace decide {

// --- The field -----------------------------------------------------------------------------------

// The field is one room: X -1040 to 1040, Y -272 to 272, floor at Z 0. The spawn points of side 0
// stand at X -896 and those of side 1 at X 896. A screen stands in front of each side: a wall at
// X -768 and at X 768 from Y -208 to 208, with a way around it at both ends. So no player west of
// X 660 sees a player on a spawn point of side 1, whatever its view is, and the same holds for the
// other side. The zone lies in the middle, and the two lane points north and south of it.
inline constexpr glm::vec3 kFieldMins{-1040.0f, -272.0f, 0.0f};
inline constexpr glm::vec3 kFieldMaxs{1040.0f, 272.0f, 256.0f};
inline constexpr float kFloorOriginZ = -p341::kPlayerMins.z; // of a player on the floor
inline constexpr float kSpawnX = 896.0f;
inline constexpr float kSpawnGap = 64.0f;
inline constexpr float kScreenX = 768.0f;
inline constexpr float kScreenHalfWidth = 8.0f;
inline constexpr float kScreenHalfLength = 208.0f;
inline constexpr glm::vec3 kZoneMins{-128.0f, -128.0f, 0.0f};
inline constexpr glm::vec3 kZoneMaxs{128.0f, 128.0f, 128.0f};
// The zone centre of plan.md: the middle of the zone bounds in X and Y, at `mins.z`.
inline constexpr glm::vec3 kZoneCentre{0.0f, 0.0f, 0.0f};
inline constexpr glm::vec3 kLanePoint0{0.0f, 224.0f, 0.0f};  // the first `lane` entity: lane 0
inline constexpr glm::vec3 kLanePoint2{0.0f, -224.0f, 0.0f}; // the second `lane` entity: lane 2

// What a field holds. A test names only what it needs.
struct Field {
    int spawns = 1; // for each side
    bool hasZone = false;
    bool hasLanes = false;
    // True: the spawn point 0 of each side stands in a closed cell. No path leaves the cell, so no
    // lane has a post (plan.md: "the path is empty"), and no bot scores LanePost. A test of the
    // zone scores needs that: with a zone, lane 1 has a target.
    bool hasClosedSpawn = false;
};

// The spawn point `index` of `side`. Index 0 stands on the row Y 0, the next ones at Y 64, -64,
// 128 and -128.
inline glm::vec3 spawnSpot(int side, int index) {
    const float step = static_cast<float>((index + 1) / 2);
    const float y = index % 2 == 1 ? kSpawnGap * step : -kSpawnGap * step;
    return {side == 0 ? -kSpawnX : kSpawnX, y, kFloorOriginZ};
}

// The target of a lane on a field with a zone and lane entities (plan.md, Interface).
inline glm::vec3 laneTarget(int lane) {
    if (lane == 1) {
        return kZoneCentre;
    }
    return lane == 0 ? kLanePoint0 : kLanePoint2;
}

inline p341::MapData fieldMap(const Field &field) {
    const auto screen = [](float x) {
        return movement::box({x - kScreenHalfWidth, -kScreenHalfLength, kFieldMins.z},
                             {x + kScreenHalfWidth, kScreenHalfLength, kFieldMaxs.z}, "wall");
    };
    // Four walls around a spawn point. The player box has 9 units of room on each side.
    const auto cell = [](glm::vec3 centre) {
        const float inner = 24.0f;
        const float outer = 32.0f;
        const float top = kFieldMaxs.z;
        const glm::vec3 c{centre.x, centre.y, kFieldMins.z};
        return movement::box(c + glm::vec3(-outer, -outer, 0.0f), c + glm::vec3(-inner, outer, top),
                             "wall") +
               movement::box(c + glm::vec3(inner, -outer, 0.0f), c + glm::vec3(outer, outer, top),
                             "wall") +
               movement::box(c + glm::vec3(-inner, -outer, 0.0f), c + glm::vec3(inner, -inner, top),
                             "wall") +
               movement::box(c + glm::vec3(-inner, inner, 0.0f), c + glm::vec3(inner, outer, top),
                             "wall");
    };
    const auto lane = [](glm::vec3 origin) {
        return movement::entity("lane", "\"origin\" \"" + movement::vec(origin) + "\"\n");
    };
    std::string entities;
    for (int index = 0; index < field.spawns; ++index) {
        entities += movement::spawn(spawnSpot(0, index), kEast, 0);
        entities += movement::spawn(spawnSpot(1, index), kWest, 1);
    }
    if (field.hasZone) {
        entities += movement::entity("zone", "", movement::box(kZoneMins, kZoneMaxs, "zone"));
    }
    if (field.hasLanes) {
        entities += lane(kLanePoint0) + lane(kLanePoint2);
    }
    std::string brushes = screen(-kScreenX) + screen(kScreenX);
    if (field.hasClosedSpawn) {
        brushes += cell(spawnSpot(0, 0)) + cell(spawnSpot(1, 0));
    }
    p341::MapData map = nav::roomMap(kFieldMins, kFieldMaxs, brushes, entities);
    REQUIRE(map.zone.has_value() == field.hasZone);
    REQUIRE(map.lanePoints.size() == (field.hasLanes ? 2U : 0U));
    REQUIRE(rounds::spawnOf(map, 0, 0).origin == spawnSpot(0, 0));
    REQUIRE(rounds::spawnOf(map, 1, 0).origin == spawnSpot(1, 0));
    return map;
}

// --- The config ----------------------------------------------------------------------------------

// A time in ticks that no test reaches.
inline constexpr int kNeverTicks = 1'000'000;
// A zone that is unlocked long before the first decision of a bot.
inline constexpr int kUnlockSoon = 5;
static_assert(kUnlockSoon < p341::kDecisionTicks - p341::kMaxPlayers);

// The neutral config: no freeze, the zone off, no round limit.
inline p341::MatchConfig plainConfig(int teamSize) {
    p341::MatchConfig config = p341::neutralMatchConfig();
    config.teamSize = teamSize;
    return config;
}

// The neutral config with the zone on. It unlocks at `unlockTicks`, and no team wins by it.
inline p341::MatchConfig zoneConfig(int teamSize, int unlockTicks) {
    p341::MatchConfig config = plainConfig(teamSize);
    config.zoneUnlockTicks = unlockTicks;
    config.zoneWinTicks = kNeverTicks;
    return config;
}

// --- The world -----------------------------------------------------------------------------------

// The post rule of plan.md as a test computes it. It stands under "The round plan".
inline std::optional<glm::vec3> postOnPath(const p341::NavGraph &graph, glm::vec3 spawn,
                                           glm::vec3 target);

// A field, its graph and a loaded world. The next tick is the round start. `hasGraph` false gives
// the empty graph of the refusal tests.
struct Ground {
    p341::MapData map;
    p341::NavGraph graph;
    p341::World world;

    Ground(const Field &field, const p341::MatchConfig &config, std::uint64_t seed = kSeed,
           bool hasGraph = true)
        : map(fieldMap(field)) {
        if (hasGraph) {
            graph = p341::buildNavGraph(map);
            REQUIRE_FALSE(graph.nodes.empty());
            // The fixture: a closed spawn point has no path to the middle of the field.
            for (int side = 0; side < p341::kTeamCount; ++side) {
                const bool hasPath = postOnPath(graph, spawnSpot(side, 0), kZoneCentre).has_value();
                REQUIRE(hasPath == !field.hasClosedSpawn);
            }
        }
        players::loadWorld(world, map, config, seed);
    }

    // The world holds a pointer to `map`.
    Ground(const Ground &) = delete;
    Ground &operator=(const Ground &) = delete;
};

// The BotTeam of one team and a bot for each of its active slots but the human.
struct Squad {
    p341::BotTeam team;
    std::array<p341::Bot, p341::kMaxTeamSize> bots; // by slot % kMaxTeamSize
    int teamIndex;
    int teamSize;
    int humanSlot;

    Squad(int newTeam, int newTeamSize, std::uint64_t seed, int newHumanSlot)
        : teamIndex(newTeam), teamSize(newTeamSize), humanSlot(newHumanSlot) {
        team.reset(teamIndex, kDifficulty, seed, humanSlot);
        for (const int slot : botSlots()) {
            bot(slot).reset(slot, seed);
        }
    }

    // In rising order.
    std::vector<int> botSlots() const {
        std::vector<int> slots;
        for (int index = 0; index < teamSize; ++index) {
            const int slot = (teamIndex * p341::kMaxTeamSize) + index;
            if (slot != humanSlot) {
                slots.push_back(slot);
            }
        }
        return slots;
    }

    p341::Bot &bot(int slot) { return bots[static_cast<std::size_t>(slot % p341::kMaxTeamSize)]; }
};

// A ground with the squad of team A, after the loop of the round start: the team has drawn its
// plan, every bot has the goal of a round start, and every player stands on its spawn point.
struct Stage : Ground {
    Squad squad;

    Stage(const Field &field, const p341::MatchConfig &config, int humanSlot = kNoHuman,
          std::uint64_t seed = kSeed, bool hasGraph = true);
};

// --- The loop ------------------------------------------------------------------------------------

// The second half of one loop of plan.md: the update of the team, then the think of each bot in
// rising slot order. It gives the commands of the next tick: each bot gets the command of its
// think, and every other player holds still.
inline players::Commands think(Stage &stage) {
    stage.squad.team.update(stage.world, stage.graph);
    players::Commands cmds = senses::holdStill(stage.world);
    for (const int slot : stage.squad.botSlots()) {
        senses::cmdOf(cmds, slot) =
            stage.squad.bot(slot).think(stage.world, stage.graph, stage.squad.team);
    }
    return cmds;
}

// One loop of plan.md: the tick with `cmds`, the update, the thinks.
inline players::Commands loop(Stage &stage, const players::Commands &cmds) {
    stage.world.tick(cmds);
    return think(stage);
}

// One loop in which every player holds still: the commands of the bots are dropped. A test of a
// goal uses it, so that every player stays where the test put it.
inline void loopStill(Stage &stage, int loops = 1) {
    for (int i = 0; i < loops; ++i) {
        static_cast<void>(loop(stage, senses::holdStill(stage.world)));
    }
}

inline Stage::Stage(const Field &field, const p341::MatchConfig &config, int humanSlot,
                    std::uint64_t seed, bool hasGraph)
    : Ground(field, config, seed, hasGraph),
      squad(rounds::kTeamA, config.teamSize, seed, humanSlot) {
    loopStill(*this);
    REQUIRE(senses::hasRoundStart(world));
}

// The decision rule of plan.md: the state after the tick of this loop has this `tick`.
inline bool isDecisionCall(const p341::World &world, int slot) {
    const auto ticks = static_cast<std::uint64_t>(p341::kDecisionTicks);
    return (world.state().tick + static_cast<std::uint64_t>(slot)) % ticks == 0;
}

// The tick of the first decision call of `slot` after a load. The round start is tick 1.
inline std::uint64_t firstDecisionTick(int slot) {
    return static_cast<std::uint64_t>(p341::kDecisionTicks - slot);
}

// Loops, with every player still, up to and with the next decision call of `slot`.
inline void loopToDecision(Stage &stage, int slot) {
    do {
        loopStill(stage);
    } while (!isDecisionCall(stage.world, slot));
}

// Loops, with every player still, up to and with the first decision call of `slot` in the match.
// Until that call the goal of the bot is the `Hold` of the round start, so no score has the factor
// of the current goal but the one of `Hold`.
inline void loopToFirstDecision(Stage &stage, int slot) {
    REQUIRE(stage.world.state().tick < firstDecisionTick(slot));
    do {
        REQUIRE(stage.squad.bot(slot).goal().kind == p341::GoalKind::Hold);
        loopStill(stage);
    } while (!isDecisionCall(stage.world, slot));
    REQUIRE(stage.world.state().tick == firstDecisionTick(slot));
}

// One loop in which `attacker` fires at `victim` and hits it. Every other player holds still.
inline void hit(Stage &stage, int attacker, int victim) {
    static_cast<void>(loop(stage, senses::hitCmds(stage.world, attacker, victim)));
    REQUIRE(senses::hasDamage(stage.world, victim, attacker));
}

// "No movement and no jump" of plan.md.
inline bool isStill(const p341::UserCmd &cmd) {
    return !follow::moves(cmd) && (cmd.buttons & p341::kButtonJump) == 0;
}

inline bool isAtRest(const p341::PlayerState &player) {
    return glm::length(player.velocity) < kRestSpeed;
}

// --- Round starts --------------------------------------------------------------------------------

// Ticks in which every player holds still, each followed by `afterTick`, up to and with the tick
// of the next round start. False when none comes in `mostTicks` ticks.
template <typename AfterTick>
bool runToRoundStart(p341::World &world, int mostTicks, AfterTick afterTick) {
    for (int i = 0; i < mostTicks; ++i) {
        world.tick(senses::holdStill(world));
        afterTick();
        if (senses::hasRoundStart(world)) {
            return true;
        }
    }
    return false;
}

// The same, but a round that runs ends first as a draw: no player is alive. A draw brings no
// point, so a match has as many rounds as a test needs. After a load the next tick is the round
// start.
template <typename AfterTick> bool nextRoundStart(p341::World &world, AfterTick afterTick) {
    const int mostTicks = world.config().freezeTicks + world.config().roundEndTicks + 6;
    bool isEnded = false;
    for (int i = 0; i < mostTicks; ++i) {
        if (!isEnded && world.state().phase == p341::MatchPhase::Playing) {
            rounds::killTeam(world, rounds::kTeamA);
            rounds::killTeam(world, rounds::kTeamB);
            isEnded = true;
        }
        world.tick(senses::holdStill(world));
        afterTick();
        if (senses::hasRoundStart(world)) {
            return true;
        }
    }
    return false;
}

// Loops, with every player still, up to and with the loop of the next round start.
inline bool loopToRoundStart(Stage &stage, int mostLoops) {
    for (int i = 0; i < mostLoops; ++i) {
        loopStill(stage);
        if (senses::hasRoundStart(stage.world)) {
            return true;
        }
    }
    return false;
}

// --- Goals ---------------------------------------------------------------------------------------

// "Zone at 0 0 0, slot -1".
inline std::string text(const p341::BotGoal &goal) {
    return std::string(name(goal.kind)) + " at " + movement::vec(goal.target) + ", slot " +
           std::to_string(goal.slot);
}

inline bool isSame(const p341::BotGoal &a, const p341::BotGoal &b) {
    return a.kind == b.kind && a.target == b.target && a.slot == b.slot;
}

// Every field of `goal` has the value of `wanted`.
inline void checkGoal(const p341::BotGoal &goal, const p341::BotGoal &wanted) {
    const std::string goalText = text(goal);
    const std::string wantedText = text(wanted);
    CAPTURE(goalText);
    CAPTURE(wantedText);
    CHECK(goal.kind == wanted.kind);
    CHECK(goal.slot == wanted.slot);
    const bool hasWantedTarget = goal.target == wanted.target;
    CHECK(hasWantedTarget);
}

// The travel time of plan.md, in seconds, between the nodes nearest to two positions.
inline float travelSeconds(const p341::NavGraph &graph, glm::vec3 from, glm::vec3 to) {
    const std::vector<float> times = p341::navTravelTimes(graph, p341::nearestNavNode(graph, from));
    const int node = p341::nearestNavNode(graph, to);
    REQUIRE(nav::isNode(graph, node));
    return times[static_cast<std::size_t>(node)];
}

// --- The round plan ------------------------------------------------------------------------------

// The lane of every slot, 0 to 9.
using Lanes = std::array<int, p341::kMaxPlayers>;

inline Lanes lanesOf(const p341::BotTeam &team) {
    Lanes lanes{};
    for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
        lanes[static_cast<std::size_t>(slot)] = team.lane(slot);
    }
    return lanes;
}

// "2 2 1 . . | . . . . .": the lane of each slot, a dot for -1.
inline std::string text(const Lanes &lanes) {
    std::string result;
    for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
        const int lane = lanes[static_cast<std::size_t>(slot)];
        result += slot == p341::kMaxTeamSize ? " | " : (slot == 0 ? "" : " ");
        result += lane == -1 ? "." : std::to_string(lane);
    }
    return result;
}

// The bots of lane 0, lane 1 and lane 2 among the slots of team `teamIndex`.
inline p341::LaneRow laneCounts(const p341::BotTeam &team, int teamIndex) {
    p341::LaneRow counts{};
    for (int index = 0; index < p341::kMaxTeamSize; ++index) {
        const int lane = team.lane((teamIndex * p341::kMaxTeamSize) + index);
        if (lane >= 0 && lane < p341::kLaneCount) {
            ++counts[static_cast<std::size_t>(lane)];
        }
    }
    return counts;
}

// The index of the row of `rows` that equals `counts`, or -1.
inline int rowIndex(std::span<const p341::LaneRow> rows, const p341::LaneRow &counts) {
    for (std::size_t index = 0; index < rows.size(); ++index) {
        if (rows[index] == counts) {
            return static_cast<int>(index);
        }
    }
    return -1;
}

// "Bots take lanes in slot order": among the slots of team `teamIndex` that have a lane, no lane
// is under the lane of a lower slot.
inline bool lanesRiseWithSlot(const p341::BotTeam &team, int teamIndex) {
    int last = 0;
    for (int index = 0; index < p341::kMaxTeamSize; ++index) {
        const int lane = team.lane((teamIndex * p341::kMaxTeamSize) + index);
        if (lane == -1) {
            continue;
        }
        if (lane < last) {
            return false;
        }
        last = lane;
    }
    return true;
}

// True when the first `bots` slots of team `teamIndex` have a lane from 0 to 2 and every other
// slot, also -1 and 10, has the lane -1.
inline bool placesOnly(const p341::BotTeam &team, int teamIndex, int bots) {
    for (int slot = -1; slot <= p341::kMaxPlayers; ++slot) {
        const bool isSlot = slot >= 0 && slot < p341::kMaxPlayers;
        const bool isPlaced =
            isSlot && p341::teamOf(slot) == teamIndex && slot % p341::kMaxTeamSize < bots;
        const int lane = team.lane(slot);
        if (isPlaced ? (lane < 0 || lane >= p341::kLaneCount) : lane != -1) {
            return false;
        }
    }
    return true;
}

// The post rule of plan.md as a test computes it: the point at kPostFraction of the length of the
// path, on the line through the node origins of `findNavPath` from the node nearest to `spawn` to
// the node nearest to `target`. Empty: no path.
inline std::optional<glm::vec3> postOnPath(const p341::NavGraph &graph, glm::vec3 spawn,
                                           glm::vec3 target) {
    const p341::NavPath path = p341::findNavPath(graph, p341::nearestNavNode(graph, spawn),
                                                 p341::nearestNavNode(graph, target));
    if (path.nodes.empty()) {
        return std::nullopt;
    }
    float left = p341::kPostFraction * path.length;
    for (std::size_t step = 1; step < path.nodes.size(); ++step) {
        const glm::vec3 from = nav::originOf(graph, path.nodes[step - 1]);
        const glm::vec3 to = nav::originOf(graph, path.nodes[step]);
        const float length = glm::distance(from, to);
        if (left <= length) {
            return from + ((to - from) * (left / length));
        }
        left -= length;
    }
    return nav::originOf(graph, path.nodes.back());
}

// The claim rule of plan.md as a test computes it: the node nearest to `target`, the lowest index
// on a tie, among the nodes that are at least kClaimSpacing from every node of `claimed` and have
// a time in `times`. An empty `times` tests no time. -1: no such node.
inline int freeNodeNear(const p341::NavGraph &graph, glm::vec3 target, std::span<const int> claimed,
                        std::span<const float> times) {
    int best = -1;
    float bestDistance = 0.0f;
    for (int node = 0; node < nav::nodeCount(graph); ++node) {
        const glm::vec3 origin = nav::originOf(graph, node);
        bool isFree =
            times.empty() || times[static_cast<std::size_t>(node)] != p341::kNavUnreachable;
        for (const int other : claimed) {
            isFree =
                isFree && glm::distance(origin, nav::originOf(graph, other)) >= p341::kClaimSpacing;
        }
        const float distance = glm::distance(origin, target);
        if (isFree && (best == -1 || distance < bestDistance)) {
            best = node;
            bestDistance = distance;
        }
    }
    return best;
}

} // namespace decide
