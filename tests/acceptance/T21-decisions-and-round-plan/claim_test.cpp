#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "bots/path_follower.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "decide.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace decide;

namespace {

constexpr int kFive = kMaxTeamSize;

// The claims above -1 of the five slots of team A.
std::vector<int> claimsOf(const BotTeam &team) {
    std::vector<int> claims;
    for (int slot = 0; slot < kFive; ++slot) {
        if (team.claim(slot) != -1) {
            claims.push_back(team.claim(slot));
        }
    }
    return claims;
}

} // namespace

// Criterion A4 (PLAN 9, owner answer 7). The zone is unlocked and no lane has a post, so every
// bot takes Zone. The bots start around the zone and walk: each loop puts the commands of the
// thinks into the next tick. The claims are checked in every loop.
//
// The end of the run reads "no two bots are nearer than kClaimSpacing" in plan.md. A bot that has
// reached its node stands up to kPathArriveDistance from it (T19), so two bots on two nodes that
// are kClaimSpacing apart can stand 2 x kPathArriveDistance nearer. The test asserts that bound.
// It is wider than a player box, so no two bots stand on one spot.
TEST_CASE("claim: five bots with goal Zone claim five nodes that are kClaimSpacing apart") {
    constexpr int kMostLoops = 30 * kTickRate;
    constexpr int kRestLoops = 2 * kDecisionTicks; // every bot decides twice while all stand still
    constexpr float kLeastBotGap = kClaimSpacing - (2.0f * kPathArriveDistance);
    REQUIRE(kLeastBotGap > kPlayerMaxs.x - kPlayerMins.x);

    // Slot 4 decides first and slot 0 last (plan.md, Interface). Each bot has a straight way to
    // the node that the claim rule gives it then: the centre, and the nodes west, south, north and
    // east of it.
    const std::array<glm::vec3, kFive> starts{{{192.0f, 0.0f, kFloorOriginZ},
                                               {-192.0f, 64.0f, kFloorOriginZ},
                                               {-192.0f, -64.0f, kFloorOriginZ},
                                               {-256.0f, 0.0f, kFloorOriginZ},
                                               {-192.0f, 0.0f, kFloorOriginZ}}};
    Stage stage({.spawns = kFive, .hasZone = true, .hasClosedSpawn = true},
                zoneConfig(kFive, kUnlockSoon));
    for (int slot = 0; slot < kFive; ++slot) {
        // Every bot looks at the zone. The enemies stand behind their screen.
        const glm::vec3 start = starts[static_cast<std::size_t>(slot)];
        senses::placeLooking(stage.world, slot, start, start.x < 0.0f ? kEast : kWest);
    }

    players::Commands cmds = senses::holdStill(stage.world);
    nav::Faults faults;
    int loopsWithTwoClaims = 0;
    int movingLoops = 0;
    int restLoops = 0;
    int loops = 0;
    for (; loops < kMostLoops && restLoops < kRestLoops; ++loops) {
        cmds = loop(stage, cmds);

        const std::vector<int> claims = claimsOf(stage.squad.team);
        loopsWithTwoClaims += claims.size() >= 2U ? 1 : 0;
        for (std::size_t first = 0; first < claims.size(); ++first) {
            REQUIRE(nav::isNode(stage.graph, claims[first]));
            for (std::size_t second = first + 1; second < claims.size(); ++second) {
                const float gap = glm::distance(nav::originOf(stage.graph, claims[first]),
                                                nav::originOf(stage.graph, claims[second]));
                if (claims[first] == claims[second] || gap < kClaimSpacing) {
                    faults.add("loop " + std::to_string(loops) + ": the claims " +
                               std::to_string(claims[first]) + " and " +
                               std::to_string(claims[second]) + " are " + movement::num(gap) +
                               " units apart");
                }
            }
        }

        bool isEveryBotStill = true;
        for (int slot = 0; slot < kFive; ++slot) {
            const bool isBotStill =
                isStill(senses::cmdOf(cmds, slot)) && isAtRest(playerOf(stage.world, slot));
            isEveryBotStill = isEveryBotStill && isBotStill;
        }
        movingLoops += isEveryBotStill ? 0 : 1;
        restLoops = isEveryBotStill ? restLoops + 1 : 0;
    }
    CAPTURE(loops);
    // "Until every bot stands still."
    REQUIRE(restLoops >= kRestLoops);
    CHECK(movingLoops > 0);
    CHECK(loopsWithTwoClaims > 0);
    CHECK_MESSAGE(faults.count == 0, faults.report());

    // At the end: five claims, five Zone goals, and no two bots on one spot.
    int beliefs = 0;
    CHECK(claimsOf(stage.squad.team).size() == static_cast<std::size_t>(kFive));
    for (int slot = 0; slot < kFive; ++slot) {
        CAPTURE(slot);
        checkGoal(stage.squad.bot(slot).goal(), {GoalKind::Zone, kZoneCentre, -1});
        beliefs += static_cast<int>(stage.squad.bot(slot).beliefs().size());
        for (int other = slot + 1; other < kFive; ++other) {
            CAPTURE(other);
            CHECK(senses::distanceBetween(stage.world, slot, other) >= kLeastBotGap);
        }
    }
    REQUIRE(beliefs == 0);
}

// Criterion R4 (PLAN 9, owner answers 1 and 7, choice 11). Direct calls of `claimNear`, after the
// first round start. The targets are off the grid, so no two nodes are equally near to one. The
// wanted node of each call comes from the rule as the test computes it (`freeNodeNear`).
TEST_CASE("claim: claimNear gives the nearest free node and a round start clears the claims") {
    Ground ground({.spawns = kFive}, plainConfig(kFive));
    const NavGraph &graph = ground.graph;
    BotTeam team;
    team.reset(rounds::kTeamA, kDifficulty, kSeed, kNoHuman);
    const auto update = [&] { team.update(ground.world, graph); };
    REQUIRE(nextRoundStart(ground.world, update));

    const glm::vec3 target{5.0f, 3.0f, kFloorOriginZ};
    const glm::vec3 farTarget{-507.0f, 99.0f, kFloorOriginZ};
    const std::span<const float> noTimes;

    // The first claim is the node nearest to the target.
    const int nearest = nearestNavNode(graph, target);
    REQUIRE(nav::isNode(graph, nearest));
    CHECK(team.claimNear(0, target, graph, noTimes) == nearest);
    CHECK(team.claim(0) == nearest);

    // A second and a third slot with the same target get the nearest node that is at least
    // kClaimSpacing from every claim.
    const std::vector<int> oneClaim{nearest};
    const int second = freeNodeNear(graph, target, oneClaim, noTimes);
    REQUIRE(nav::isNode(graph, second));
    REQUIRE(glm::distance(nav::originOf(graph, second), nav::originOf(graph, nearest)) >=
            kClaimSpacing);
    CHECK(team.claimNear(1, target, graph, noTimes) == second);
    CHECK(team.claim(1) == second);

    const std::vector<int> twoClaims{nearest, second};
    const int third = freeNodeNear(graph, target, twoClaims, noTimes);
    REQUIRE(nav::isNode(graph, third));
    REQUIRE(third != second);
    CHECK(team.claimNear(2, target, graph, noTimes) == third);
    CHECK(team.claim(2) == third);
    CHECK(team.claim(0) == nearest);
    CHECK(team.claim(1) == second);

    // A new call of the first slot releases its old claim: its own node does not block it.
    CHECK(team.claimNear(0, target, graph, noTimes) == nearest);
    // With another target the claim moves, and the old node is free for the next slot.
    const int farNode = nearestNavNode(graph, farTarget);
    REQUIRE(glm::distance(nav::originOf(graph, farNode), nav::originOf(graph, nearest)) >
            kClaimSpacing);
    CHECK(team.claimNear(0, farTarget, graph, noTimes) == farNode);
    CHECK(team.claim(0) == farNode);
    CHECK(team.claimNear(3, target, graph, noTimes) == nearest);

    // `release` frees a node too.
    team.release(3);
    CHECK(team.claim(3) == -1);
    CHECK(team.claimNear(4, target, graph, noTimes) == nearest);
    team.release(4);

    // A node with kNavUnreachable in `times` is not claimed. With no times the same call claims
    // it.
    std::vector<float> times(graph.nodes.size(), 0.0f);
    times[static_cast<std::size_t>(nearest)] = kNavUnreachable;
    const std::vector<int> otherClaims{farNode, second, third};
    const int reachable = freeNodeNear(graph, target, otherClaims, times);
    REQUIRE(nav::isNode(graph, reachable));
    REQUIRE(reachable != nearest);
    CHECK(team.claimNear(4, target, graph, times) == reachable);
    CHECK(team.claim(4) == reachable);
    CHECK(team.claimNear(4, target, graph, noTimes) == nearest);

    // A round start sets every claim to -1, and every node is free again.
    REQUIRE(claimsOf(team).size() == 4U);
    REQUIRE(nextRoundStart(ground.world, update));
    CHECK(claimsOf(team).empty());
    CHECK(team.claimNear(1, target, graph, noTimes) == nearest);
}
