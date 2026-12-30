#include "bots/bot.h"

#include "sim/limits.h"
#include "sim/skill.h"
#include "sim/weapon.h"
#include "sim/world_state.h"

#include <algorithm>
#include <array>
#include <cmath>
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

// The teammate with the shortest way from the bot, or -1 when no path reaches one in `mostSeconds`.
// `times` are the travel times from the bot.
int nearestTeammate(const World &world, const NavGraph &graph, std::span<const int> teammates,
                    std::span<const float> times, float mostSeconds) {
    int nearest = -1;
    if (graph.nodes.empty()) {
        return nearest;
    }
    float smallest = kNavUnreachable;
    for (const int teammate : teammates) {
        const int node = nearestNavNode(graph, playerOf(world, teammate).origin);
        const float seconds = times[static_cast<std::size_t>(node)];
        if (seconds <= mostSeconds && seconds < smallest) {
            smallest = seconds;
            nearest = teammate;
        }
    }
    return nearest;
}

// True when `player` has a Protect skill that can reach a teammate.
bool canProtectOthers(const PlayerState &player) {
    const uint8_t skill = skillOf(player, SkillCategory::Protect);
    return skill != kNone && skillTable()[skill].delivery != SkillDelivery::Self;
}

std::optional<ScoredGoal> retreatGoal(const World &world, const NavGraph &graph,
                                      const PlayerState &player, std::vector<int> teammates,
                                      std::span<const float> times) {
    if (player.health >= kRetreatHealth) {
        return std::nullopt;
    }
    std::erase_if(teammates, [&](int other) { return !canProtectOthers(playerOf(world, other)); });
    const int nearest = nearestTeammate(world, graph, teammates, times, kNavUnreachable);
    if (nearest == -1) {
        return std::nullopt;
    }
    return ScoredGoal{
        .goal =
            {
                .kind = GoalKind::Retreat,
                .target = playerOf(world, nearest).origin,
                .slot = nearest,
            },
        .score = kRetreatScore,
    };
}

std::optional<ScoredGoal> helpGoal(const World &world, const NavGraph &graph, const BotTeam &team,
                                   std::vector<int> teammates, std::span<const float> times) {
    std::erase_if(teammates, [&](int other) { return !team.inFight(other); });
    const int nearest = nearestTeammate(world, graph, teammates, times, kHelpSeconds);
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

std::optional<ScoredGoal> lanePostGoal(const World &world, const BotTeam &team, int slot,
                                       bool hadContact) {
    const std::optional<glm::vec3> post = team.post(slot);
    if (!post || hadContact || world.state().zoneUnlocked) {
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
    if (isAlive(world, slot)) {
        const auto isInFight = [&](int other) { return team.inFight(other); };
        hadContact = hadContact || !beliefs().empty() || team.inFight(slot) ||
                     std::ranges::any_of(livingTeammates(world, slot), isInFight);
        const bool isDecision =
            (world.state().tick + static_cast<uint64_t>(slot)) % kDecisionTicks == 0;
        const bool wasInFight = currentGoal.kind == GoalKind::Fight;
        if (isDecision) {
            decide(world, graph, team);
        }
        const bool isInOwnFight = currentGoal.kind == GoalKind::Fight;
        const DifficultyRow &difficulty = difficultyRow(team.difficulty());
        // Never kNone: only a weapon that the player carries comes into its hand.
        const WeaponRow &weapon = weaponTable()[weaponInSlot(player, weaponSlotInUse(player))];
        const Footwork footwork = gunnerStage.plan(world, weapon, difficulty, beliefs(),
                                                   isInOwnFight ? currentGoal.slot : -1, rng);
        const std::optional<glm::vec3> newFight =
            isInOwnFight && !wasInFight ? std::optional(currentGoal.target) : std::nullopt;
        const SkillCommand skills = useSkills(world, team, difficulty, newFight, isDecision);
        const UserCmd movement = move(world, graph, footwork);
        UserCmd cmd =
            gunnerStage.act(world, movement, idleView(world, team, movement), skills.view);
        cmd.buttons |= skills.buttons;
        return cmd;
    }
    currentGoal = holdGoal(player);
    gunnerStage.reset(slot);
    skillUser.reset();
    team.release(slot);
    // An empty command has yaw 0 and would turn the player.
    UserCmd cmd{};
    cmd.yaw = player.yaw;
    cmd.pitch = player.pitch;
    return cmd;
}

// The follower forgets its path: the player stands on a spawn point now, and the way to an equal
// destination is another one.
void Bot::startRound(int humanSlot) {
    stuckBefore = stuckEvents();
    follower.reset(slot, humanSlot);
    gunnerStage.reset(slot);
    skillUser.reset();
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
        retreatGoal(world, graph, player, livingTeammates(world, slot), times),
        zoneGoal(world, slot),
        helpGoal(world, graph, team, livingTeammates(world, slot), times),
        lanePostGoal(world, team, slot, hadContact),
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

// The skill stage. The bot may act on every enemy that it knows, but on one that it sees only after
// the reaction. `newFight` has no such limit (PLAN 9: the trigger is the change of the goal). The
// path is the one of the last command, because the movement comes later. A bot that knows an enemy
// passes none, also before its reaction.
SkillCommand Bot::useSkills(const World &world, const BotTeam &team,
                            const DifficultyRow &difficulty, std::optional<glm::vec3> newFight,
                            bool isDecision) {
    std::array<Belief, kMaxTeamSize> known{};
    std::size_t count = 0;
    for (const Belief &belief : beliefs()) {
        if (!isVisible(belief) || gunnerStage.hasReacted(belief.slot)) {
            known[count] = belief;
            ++count;
        }
    }
    SkillSituation situation{.beliefs = {known.data(), count}, .newFight = newFight};
    if (isTravelling && beliefs().empty()) {
        situation.path = follower.path();
    }
    for (int index = 0; index < kMaxTeamSize; ++index) {
        situation.matesInFight[static_cast<std::size_t>(index)] =
            team.inFight((teamOf(slot) * kMaxTeamSize) + index);
    }
    return skillUser.update(world, slot, difficulty, situation, isDecision, rng);
}

// The movement to the goal. A bot that shoots or strafes only yields to the human, but a bot that
// retreats walks on.
UserCmd Bot::move(const World &world, const NavGraph &graph, Footwork footwork) {
    isTravelling = false;
    if (graph.nodes.empty()) {
        return {};
    }
    const PlayerState &player = playerOf(world, slot);
    const bool isNearHuman =
        currentGoal.kind == GoalKind::Follow &&
        glm::distance(player.origin, playerOf(world, currentGoal.slot).origin) <= kEscortDistance;
    const bool isRetreating = currentGoal.kind == GoalKind::Retreat;
    if ((footwork != Footwork::Goal && !isRetreating) || currentGoal.kind == GoalKind::Fight ||
        currentGoal.kind == GoalKind::Hold || isNearHuman) {
        return follower.stand(world, graph, player.yaw);
    }
    const UserCmd cmd = follower.step(world, graph, destination, player.yaw);
    isTravelling = !follower.path().empty();
    return cmd;
}

// Where a bot with no target looks. The first line that is true wins.
ViewAngles Bot::idleView(const World &world, const BotTeam &team, const UserCmd &movement) const {
    const PlayerState &player = playerOf(world, slot);
    const ViewAngles view{.yaw = player.yaw, .pitch = player.pitch};
    if (std::ranges::any_of(beliefs(), isVisible)) {
        return view; // the bot has not reacted yet
    }
    // The newest belief, the lowest slot on a tie.
    const auto newest = std::ranges::min_element(beliefs(), {}, &Belief::age);
    if (newest != beliefs().end()) {
        return viewToPoint(player, newest->position + glm::vec3(0.0f, 0.0f, kEyeHeight));
    }
    if (isTravelling) {
        const glm::vec3 direction = (viewForward(player.yaw, 0.0f) * movement.forward) +
                                    (viewRight(player.yaw) * movement.right);
        if (direction == glm::vec3(0.0f)) {
            return view;
        }
        return {.yaw = glm::degrees(std::atan2(direction.y, direction.x)), .pitch = 0.0f};
    }
    if (slot == team.escortSlot() && isAlive(world, team.humanSlot())) {
        const PlayerState &human = playerOf(world, team.humanSlot());
        return {.yaw = human.yaw, .pitch = human.pitch};
    }
    if (const auto target = team.laneTarget(world.map(), slot)) {
        // The target lies on the floor.
        return viewToPoint(player, *target + glm::vec3(0.0f, 0.0f, kEyeHeight - kPlayerMins.z));
    }
    return view;
}

} // namespace p341
