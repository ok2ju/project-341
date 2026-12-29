#include <doctest/doctest.h>

#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "core/pcg32.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "decide.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace decide;

namespace {

constexpr int kFive = kMaxTeamSize;
constexpr int kRounds = 20; // plan.md: the round starts of A6 and R6

// True when the two teams show the same lane and the same post for every slot, also -1 and 10, and
// the same escort.
bool hasSamePlan(const BotTeam &first, const BotTeam &second) {
    if (first.escortSlot() != second.escortSlot()) {
        return false;
    }
    for (int slot = -1; slot <= kMaxPlayers; ++slot) {
        if (first.lane(slot) != second.lane(slot) || first.post(slot) != second.post(slot)) {
            return false;
        }
    }
    return true;
}

// The lanes of the five slots of team `teamIndex`, by their index in the team.
std::array<int, kFive> teamLanes(const BotTeam &team, int teamIndex) {
    std::array<int, kFive> lanes{};
    for (int index = 0; index < kFive; ++index) {
        lanes[static_cast<std::size_t>(index)] = team.lane((teamIndex * kMaxTeamSize) + index);
    }
    return lanes;
}

// The stream of the team generator is 11 + team (plan.md, Interface, owner answer 10).
constexpr std::uint64_t kTeamStream = 11;

// The lanes of the five slots of a team with a human of index 0 and an escort of index 1, when
// the three other bots get the lanes of `row` in slot order.
std::array<int, kFive> lanesOfRow(const LaneRow &row) {
    std::array<int, kFive> lanes{-1, -1, 2, 2, 2};
    for (std::size_t index = 2; index < lanes.size(); ++index) {
        const int placed = static_cast<int>(index) - 2;
        if (placed < row[0]) {
            lanes[index] = 0;
        } else if (placed < row[0] + row[1]) {
            lanes[index] = 1;
        }
    }
    return lanes;
}

struct StartRow {
    const char *name;
    int freezeTicks;
    bool isLoad; // each round start is the first tick after a `World::load`
};

} // namespace

// Criterion A3 (PLAN 9, decision 134). No human, so the bots to place are the active slots of the
// team. The rows come from `roundPlanRows`: a [tune] of the rows keeps the test.
TEST_CASE("plan: every row of the round plan places exactly the bots that it names") {
    // PLAN 9: the number of rows for 1 to 5 bots to place.
    constexpr std::array<std::size_t, kFive> kRowCounts{3, 3, 3, 4, 6};
    constexpr std::array<std::uint64_t, 4> kSeeds{1, 2, 341, 99991};
    constexpr int kRoundsOfSeed = 55;
    constexpr int kLeastStarts = 200; // plan.md

    for (int bots = 1; bots <= kFive; ++bots) {
        CAPTURE(bots);
        const std::span<const LaneRow> rows = roundPlanRows(bots);
        REQUIRE(rows.size() == kRowCounts[static_cast<std::size_t>(bots - 1)]);
        for (const LaneRow &row : rows) {
            CHECK(row[0] + row[1] + row[2] == bots);
        }

        Ground ground({.spawns = bots}, plainConfig(bots));
        std::vector<int> draws(rows.size(), 0);
        nav::Faults faults;
        int starts = 0;
        for (const std::uint64_t seed : kSeeds) {
            BotTeam team;
            team.reset(rounds::kTeamA, kDifficulty, seed, kNoHuman);
            for (int round = 0; round < kRoundsOfSeed; ++round) {
                REQUIRE(
                    nextRoundStart(ground.world, [&] { team.update(ground.world, ground.graph); }));
                ++starts;
                const std::string lanes = text(lanesOf(team));
                const std::string where =
                    "seed " + std::to_string(seed) + ", round " + std::to_string(round) + ": ";
                const int index = rowIndex(rows, laneCounts(team, rounds::kTeamA));
                if (index < 0) {
                    faults.add(where + "the lanes " + lanes + " are no row");
                } else {
                    ++draws[static_cast<std::size_t>(index)];
                }
                if (!lanesRiseWithSlot(team, rounds::kTeamA)) {
                    faults.add(where + "the lanes " + lanes + " do not rise with the slot");
                }
                if (!placesOnly(team, rounds::kTeamA, bots)) {
                    faults.add(where + "the lanes " + lanes + " place another slot, or not " +
                               std::to_string(bots) + " bots");
                }
            }
        }
        CHECK(starts >= kLeastStarts);
        CHECK_MESSAGE(faults.count == 0, faults.report());
        for (std::size_t index = 0; index < rows.size(); ++index) {
            CAPTURE(index);
            CHECK(draws[index] > 0);
        }
    }
}

// Criterion A6 (PLAN 9, owner answer 10). Four BotTeam objects read the same 20 round starts. Each
// has a human, so each has an escort and three bots to place. The test also draws the rows itself,
// by the generator rule of plan.md: one draw of `pcg32Seed(seed, 11 + team)` for each round start.
TEST_CASE("plan: equal seeds give equal plans and another seed or another team gives another") {
    constexpr int kHumanA = 0;
    constexpr int kHumanB = kMaxTeamSize;
    Ground ground({.spawns = kFive, .hasZone = true, .hasLanes = true},
                  zoneConfig(kFive, kNeverTicks));
    BotTeam first;
    BotTeam second;
    BotTeam otherSeed;
    BotTeam otherTeam;
    first.reset(rounds::kTeamA, kDifficulty, kSeed, kHumanA);
    second.reset(rounds::kTeamA, kDifficulty, kSeed, kHumanA);
    otherSeed.reset(rounds::kTeamA, kDifficulty, kSeed + 1, kHumanA);
    otherTeam.reset(rounds::kTeamB, kDifficulty, kSeed, kHumanB);

    Pcg32 rng = pcg32Seed(kSeed, kTeamStream + static_cast<std::uint64_t>(rounds::kTeamA));
    const std::span<const LaneRow> rows = roundPlanRows(3);
    REQUIRE_FALSE(rows.empty());

    int unequalRounds = 0;
    int unruledRounds = 0;   // rounds in which the lanes are not those of the generator rule
    int otherSeedRounds = 0; // rounds in which the other seed gives other lanes
    int otherTeamRounds = 0; // rounds in which team B gives other lanes than team A
    for (int round = 0; round < kRounds; ++round) {
        CAPTURE(round);
        REQUIRE(nextRoundStart(ground.world, [&] {
            for (BotTeam *team : {&first, &second, &otherSeed, &otherTeam}) {
                team->update(ground.world, ground.graph);
            }
        }));
        // The plan of the round is a real one: an escort, a row for three bots, a post.
        REQUIRE(first.escortSlot() == kHumanA + 1);
        REQUIRE(otherTeam.escortSlot() == kHumanB + 1);
        REQUIRE(rowIndex(roundPlanRows(3), laneCounts(first, rounds::kTeamA)) >= 0);
        REQUIRE(rowIndex(roundPlanRows(3), laneCounts(otherSeed, rounds::kTeamA)) >= 0);
        REQUIRE(rowIndex(roundPlanRows(3), laneCounts(otherTeam, rounds::kTeamB)) >= 0);
        REQUIRE(first.post(kHumanA + 2).has_value());

        const auto draw =
            static_cast<std::size_t>(pcg32Unit(rng) * static_cast<float>(rows.size()));
        REQUIRE(draw < rows.size());
        unruledRounds += teamLanes(first, rounds::kTeamA) == lanesOfRow(rows[draw]) ? 0 : 1;
        unequalRounds += hasSamePlan(first, second) ? 0 : 1;
        otherSeedRounds += lanesOf(first) != lanesOf(otherSeed) ? 1 : 0;
        otherTeamRounds +=
            teamLanes(first, rounds::kTeamA) != teamLanes(otherTeam, rounds::kTeamB) ? 1 : 0;
    }
    CHECK(unequalRounds == 0);
    CHECK(unruledRounds == 0);
    CHECK(otherSeedRounds > 0);
    CHECK(otherTeamRounds > 0);
}

// Criterion R3 (PLAN 7, PLAN 8, PLAN 9, decision 112). The test computes each post itself, from
// `findNavPath` of T18 and the lane targets of the fixture. Team A wins round 1, and that point
// makes the teams swap sides: in round 2 team A starts from side 1.
TEST_CASE("post: the post of a lane lies at kPostFraction of the path from spawn index 0") {
    MatchConfig config = zoneConfig(kFive, kNeverTicks);
    config.roundsToWin = 2; // the teams swap sides after the first point (PLAN 8)
    config.roundEndTicks = rounds::kRoundEnd;
    Ground ground({.spawns = kFive, .hasZone = true, .hasLanes = true}, config);
    BotTeam teamA;
    BotTeam teamB;
    teamA.reset(rounds::kTeamA, kDifficulty, kSeed, kNoHuman);
    teamB.reset(rounds::kTeamB, kDifficulty, kSeed, kNoHuman);
    const auto update = [&] {
        teamA.update(ground.world, ground.graph);
        teamB.update(ground.world, ground.graph);
    };

    // The fixture: the posts of the two sides are different points, for every lane.
    for (int lane = 0; lane < kLaneCount; ++lane) {
        const std::optional<glm::vec3> west =
            postOnPath(ground.graph, spawnSpot(0, 0), laneTarget(lane));
        const std::optional<glm::vec3> east =
            postOnPath(ground.graph, spawnSpot(1, 0), laneTarget(lane));
        REQUIRE(west.has_value());
        REQUIRE(east.has_value());
        REQUIRE(glm::distance(*west, *east) > kNavCellSize);
    }

    for (int round = 0; round < 2; ++round) {
        CAPTURE(round);
        if (round == 1) {
            REQUIRE(ground.world.state().phase == MatchPhase::Playing);
            rounds::killTeam(ground.world, rounds::kTeamB);
        }
        REQUIRE(runToRoundStart(ground.world, config.roundEndTicks + 4, update));
        const int sideOfTeamA = ground.world.state().sideOfTeamA;
        REQUIRE(sideOfTeamA == round);

        std::array<bool, kLaneCount> hasLane{}; // of team A
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            const bool isTeamA = teamOf(slot) == rounds::kTeamA;
            const BotTeam &team = isTeamA ? teamA : teamB;
            const int side = isTeamA ? sideOfTeamA : 1 - sideOfTeamA;
            const int lane = team.lane(slot);
            CAPTURE(slot);
            CAPTURE(lane);
            REQUIRE(lane >= 0);
            REQUIRE(lane < kLaneCount);
            hasLane[static_cast<std::size_t>(lane)] |= isTeamA;

            const std::optional<glm::vec3> post = team.post(slot);
            const std::optional<glm::vec3> wanted =
                postOnPath(ground.graph, spawnSpot(side, 0), laneTarget(lane));
            REQUIRE(post.has_value());
            REQUIRE(wanted.has_value());
            const std::string points = nav::text(*post) + ", wanted " + nav::text(*wanted);
            CAPTURE(points);
            CHECK(glm::distance(*post, *wanted) <= kPostTolerance);
        }
        // Every row for five bots holds each lane, so each of the three targets was used.
        const bool hasEveryLane = hasLane[0] && hasLane[1] && hasLane[2];
        CHECK(hasEveryLane);
    }
}

// Criterion R6 (ADR 9 rule 8, decision 129). The first tick after the load gives the first plan.
// Then come 20 round starts in the way of the row. Each call of `update` is checked: the lanes
// change in a call of a round start only, so not in the call of the Freeze to Playing event.
TEST_CASE("plan: a round start draws the plan and no other call changes it") {
    const std::vector<StartRow> rows{
        {"the first tick after load", 0, true},
        {"a new round with a freeze", senses::kFreezeTicks, false},
        {"a new round with no freeze", 0, false},
    };
    for (const StartRow &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = plainConfig(kFive);
        config.freezeTicks = row.freezeTicks;
        config.roundEndTicks = rounds::kRoundEnd;
        Ground ground({.spawns = kFive}, config);
        BotTeam team;
        team.reset(rounds::kTeamA, kDifficulty, kSeed, kNoHuman);

        // Before the first round start no slot has a lane.
        Lanes last = lanesOf(team);
        CHECK(placesOnly(team, rounds::kTeamA, 0));

        int changes = 0;
        int changesElsewhere = 0; // in a call with no round start
        int freezeEnds = 0;       // calls of the Freeze to Playing event
        const auto afterTick = [&] {
            team.update(ground.world, ground.graph);
            const Lanes lanes = lanesOf(team);
            const bool isStart = senses::hasRoundStart(ground.world);
            if (lanes != last) {
                ++changes;
                changesElsewhere += isStart ? 0 : 1;
            }
            if (!isStart && rounds::phaseEvents(ground.world) == "Playing") {
                ++freezeEnds;
            }
            last = lanes;
        };

        int startsWithNoRow = 0;
        for (int round = 0; round <= kRounds; ++round) {
            if (row.isLoad && round > 0) {
                players::loadWorld(ground.world, ground.map, config,
                                   kSeed + static_cast<std::uint64_t>(round));
            }
            REQUIRE(nextRoundStart(ground.world, afterTick));
            const bool isRow =
                rowIndex(roundPlanRows(kFive), laneCounts(team, rounds::kTeamA)) >= 0;
            startsWithNoRow += isRow && placesOnly(team, rounds::kTeamA, kFive) ? 0 : 1;
        }
        REQUIRE((freezeEnds > 0) == (row.freezeTicks > 0));
        CHECK(startsWithNoRow == 0);
        // The first change is the first plan. A later one shows that a round start draws again.
        CHECK(changes >= 2);
        CHECK(changesElsewhere == 0);
    }
}
