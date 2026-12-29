#include "bots/bot.h"

#include "sim/limits.h"
#include "sim/world_state.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

namespace p341 {

namespace {

// A goal that scores in this decision.
struct ScoredGoal {
    BotGoal goal;
    float score;
};

const PlayerState &playerOf(const World &world, int slot) {
    return world.state().players[static_cast<std::size_t>(slot)];
}

bool isAlive(const World &world, int slot) {
    return playerOf(world, slot).active && playerOf(world, slot).alive;
}

// The living teammates of the bot of `slot`, the human included, in slot order. The decision reads
// no enemy from the state (ADR 9 rule 1): it knows enemies only by the beliefs.
std::vector<int> livingTeammates(const World &world, int slot) {
    std::vector<int> teammates;
    const int first = teamOf(slot) * kMaxTeamSize;
    for (int other = first; other < first + kMaxTeamSize; ++other) {
        if (other != slot && isAlive(world, other)) {
            teammates.push_back(other);
        }
    }
    return teammates;
}

// The node nearest to `target` that `times` reaches, the lowest index on a tie. -1: no such node.
int nearestReachable(const NavGraph &graph, glm::vec3 target, std::span<const float> times) {
    int nearest = -1;
    float smallest = std::numeric_limits<float>::infinity();
    for (std::size_t i = 0; i < graph.nodes.size(); ++i) {
        const float distance = glm::distance(graph.nodes[i].origin, target);
        if (times[i] != kNavUnreachable && distance < smallest) {
            smallest = distance;
            nearest = static_cast<int>(i);
        }
    }
    return nearest;
}

bool isVisible(const Belief &belief) {
    return belief.source == BeliefSource::Seen && belief.age == 0;
}

// Each function below gives the goal of one row of the table in PLAN 9, or nothing when its
// condition is false. The beliefs and the teammates come in slot order, so the lowest slot wins on
// a tie.

std::optional<ScoredGoal> fightGoal(std::span<const Belief> beliefs, const PlayerState &player) {
    const Belief *nearest = nullptr;
    float smallest = std::numeric_limits<float>::infinity();
    for (const Belief &belief : beliefs) {
        const float distance = glm::distance(player.origin, belief.position);
        if (isVisible(belief) && distance < smallest) {
            smallest = distance;
            nearest = &belief;
        }
    }
    if (nearest == nullptr) {
        return std::nullopt;
    }
    const float health = static_cast<float>(player.health) / static_cast<float>(kFullHealth);
    return ScoredGoal{
        .goal = {.kind = GoalKind::Fight, .target = nearest->position, .slot = nearest->slot},
        .score = kFightScoreBase + (kFightScoreHealth * health),
    };
}

std::optional<ScoredGoal> zoneGoal(const World &world, int slot) {
    const std::optional<glm::vec3> centre = zoneCentre(world.map());
    if (!centre) {
        return std::nullopt;
    }
    const int holder = world.state().zoneHolder;
    float score = world.state().zoneUnlocked ? kZoneScoreUnlocked : kZoneScoreLocked;
    if (holder == 1 - teamOf(slot)) { // the enemy counter runs
        score = kZoneScoreContested;
    }
    return ScoredGoal{
        .goal = {.kind = GoalKind::Zone, .target = *centre, .slot = -1},
        .score = score,
    };
}

// `times` are the travel times from the bot.
std::optional<ScoredGoal> helpGoal(const World &world, const NavGraph &graph, const BotTeam &team,
                                   std::span<const int> teammates, std::span<const float> times) {
    if (graph.nodes.empty()) {
        return std::nullopt;
    }
    int nearest = -1;
    float smallest = std::numeric_limits<float>::infinity();
    for (const int teammate : teammates) {
        if (!team.inFight(teammate)) {
            continue;
        }
        const int node = nearestNavNode(graph, playerOf(world, teammate).origin);
        const float seconds = times[static_cast<std::size_t>(node)];
        if (seconds <= kHelpSeconds && seconds < smallest) {
            smallest = seconds;
            nearest = teammate;
        }
    }
    if (nearest == -1) {
        return std::nullopt;
    }
    return ScoredGoal{
        .goal =
            {
                .kind = GoalKind::Help,
                .target = playerOf(world, nearest).origin,
                .slot = nearest,
            },
        .score = kHelpScore,
    };
}

std::optional<ScoredGoal> lanePostGoal(const BotTeam &team, int slot, bool hadContact) {
    const std::optional<glm::vec3> post = team.post(slot);
    if (!post || hadContact) {
        return std::nullopt;
    }
    return ScoredGoal{
        .goal = {.kind = GoalKind::LanePost, .target = *post, .slot = -1},
        .score = kLanePostScore,
    };
}

std::optional<ScoredGoal> followGoal(const World &world, const BotTeam &team, int slot) {
    if (slot != team.escortSlot() || !isAlive(world, team.humanSlot())) {
        return std::nullopt;
    }
    return ScoredGoal{
        .goal =
            {
                .kind = GoalKind::Follow,
                .target = playerOf(world, team.humanSlot()).origin,
                .slot = team.humanSlot(),
            },
        .score = kLanePostScore,
    };
}

std::optional<ScoredGoal> chaseGoal(std::span<const Belief> beliefs) {
    const Belief *newest = nullptr;
    for (const Belief &belief : beliefs) {
        if (!isVisible(belief) && (newest == nullptr || belief.age < newest->age)) {
            newest = &belief;
        }
    }
    if (newest == nullptr) {
        return std::nullopt;
    }
    return ScoredGoal{
        .goal = {.kind = GoalKind::Chase, .target = newest->position, .slot = newest->slot},
        .score = kChaseScore,
    };
}

BotGoal holdGoal(const PlayerState &player) {
    return {.kind = GoalKind::Hold, .target = player.origin, .slot = -1};
}

} // namespace

void Bot::reset(int newSlot, uint64_t seed) {
    *this = Bot{};
    slot = newSlot;
    // `World` draws from stream 0, so the bot of slot 0 has stream 1.
    rng = pcg32Seed(seed, uint64_t{1} + static_cast<uint64_t>(newSlot));
}

UserCmd Bot::think(const World &world, const NavGraph &graph, BotTeam &team) {
    perception.update(world, slot, rng);
    if (slot < 0 || slot >= kMaxPlayers) {
        return {};
    }
    const PlayerState &player = playerOf(world, slot);
    if (!hasStarted || isRoundStartTick(world)) {
        startRound(team.humanSlot());
        currentGoal = holdGoal(player);
    }
    UserCmd cmd{};
    if (isAlive(world, slot)) {
        const auto isInFight = [&](int other) { return team.inFight(other); };
        hadContact = hadContact || !beliefs().empty() || team.inFight(slot) ||
                     std::ranges::any_of(livingTeammates(world, slot), isInFight);
        if ((world.state().tick + static_cast<uint64_t>(slot)) % kDecisionTicks == 0) {
            decide(world, graph, team);
        }
        cmd = move(world, graph);
    } else {
        currentGoal = holdGoal(player);
        team.release(slot);
    }
    // An empty command has yaw 0 and would turn the player.
    cmd.yaw = player.yaw;
    cmd.pitch = player.pitch;
    return cmd;
}

// The follower forgets its path: the player stands on a spawn point now, and the way to an equal
// destination is another one.
void Bot::startRound(int humanSlot) {
    stuckBefore = stuckEvents();
    follower.reset(slot, humanSlot);
    hasStarted = true;
    hadContact = false;
}

// Takes the goal with the highest score (PLAN 9) and claims the node where the bot will stand.
void Bot::decide(const World &world, const NavGraph &graph, BotTeam &team) {
    const PlayerState &player = playerOf(world, slot);
    const std::vector<float> times = navTravelTimes(graph, nearestNavNode(graph, player.origin));
    // In the order of GoalKind.
    const auto candidates = std::to_array<std::optional<ScoredGoal>>({
        fightGoal(beliefs(), player),
        zoneGoal(world, slot),
        helpGoal(world, graph, team, livingTeammates(world, slot), times),
        lanePostGoal(team, slot, hadContact),
        followGoal(world, team, slot),
        chaseGoal(beliefs()),
        ScoredGoal{.goal = holdGoal(player), .score = kHoldScore},
    });
    const GoalKind lastKind = currentGoal.kind;
    float highest = 0.0f;
    for (const std::optional<ScoredGoal> &candidate : candidates) {
        if (!candidate) {
            continue;
        }
        const bool isCurrent = candidate->goal.kind == lastKind;
        const float score = candidate->score * (isCurrent ? kKeepGoalFactor : 1.0f);
        if (score > highest || (isCurrent && score == highest)) {
            highest = score;
            currentGoal = candidate->goal;
        }
    }

    int node = -1; // where the bot goes
    if (currentGoal.kind == GoalKind::Fight || currentGoal.kind == GoalKind::Follow) {
        team.release(slot);
        node = nearestReachable(graph, currentGoal.target, times);
    } else {
        node = team.claimNear(slot, currentGoal.target, graph, times);
    }
    destination =
        node == -1 ? currentGoal.target : graph.nodes[static_cast<std::size_t>(node)].origin;
}

// The movement to the goal. T22 defines how a bot moves in a fight.
UserCmd Bot::move(const World &world, const NavGraph &graph) {
    if (graph.nodes.empty()) {
        return {};
    }
    const PlayerState &player = playerOf(world, slot);
    const bool isNearHuman =
        currentGoal.kind == GoalKind::Follow &&
        glm::distance(player.origin, playerOf(world, currentGoal.slot).origin) <= kEscortDistance;
    if (currentGoal.kind == GoalKind::Fight || currentGoal.kind == GoalKind::Hold || isNearHuman) {
        return follower.stand(world, graph, player.yaw);
    }
    return follower.step(world, graph, destination, player.yaw);
}

} // namespace p341
