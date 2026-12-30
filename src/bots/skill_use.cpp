#include "bots/skill_use.h"

#include "bots/bot_team.h"
#include "map/map.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"

#include <algorithm>
#include <cstddef>
#include <limits>

namespace p341 {

namespace {

constexpr float kFloorDepth = 8192.0f; // units, how far down a skill looks for the floor

struct SkillButton {
    uint16_t button;
    SkillCategory category;
};

// In the order of PLAN 14. The first waiting skill has the view.
constexpr std::array kSkillButtons{
    SkillButton{.button = kButtonSkillMovement, .category = SkillCategory::Movement},
    SkillButton{.button = kButtonSkillControl, .category = SkillCategory::Control},
    SkillButton{.button = kButtonSkillProtect, .category = SkillCategory::Protect},
};

const PlayerState &playerOf(const World &world, int slot) {
    return world.state().players[static_cast<std::size_t>(slot)];
}

glm::vec3 eyeOf(const PlayerState &player) {
    return player.origin + glm::vec3(0.0f, 0.0f, eyeHeight(player.crouched));
}

// A box of size zero is a ray against the map only.
Trace traceRay(const World &world, glm::vec3 from, glm::vec3 to) {
    return traceBox(world.map(), from, to, glm::vec3(0.0f), glm::vec3(0.0f));
}

// Each function below gives the aim point of one trigger, or nothing when the trigger is false. The
// beliefs and the teammates come in slot order, so the lowest slot wins on a tie.

constexpr float kAnyDistance = std::numeric_limits<float>::infinity();

// The nearest enemy from `least` to `most` units away: a visible one, or with `countsHidden` any
// that the bot knows.
std::optional<glm::vec3> nearestEnemy(const PlayerState &player, std::span<const Belief> beliefs,
                                      float least, float most, bool countsHidden = false) {
    std::optional<glm::vec3> nearest;
    float smallest = std::numeric_limits<float>::infinity();
    for (const Belief &belief : beliefs) {
        const float distance = glm::distance(player.origin, belief.position);
        if ((countsHidden || isVisible(belief)) && distance >= least && distance <= most &&
            distance < smallest) {
            smallest = distance;
            nearest = belief.position;
        }
    }
    return nearest;
}

// The middle of the largest group: the enemies that count within `radius` units of one of them.
// With `onlyVisible` an enemy that the bot does not see does not count.
std::optional<glm::vec3> largestGroup(std::span<const Belief> beliefs, float least, float radius,
                                      bool onlyVisible) {
    const auto counts = [onlyVisible](const Belief &belief) {
        return !onlyVisible || isVisible(belief);
    };
    std::optional<glm::vec3> middle;
    float largest = 0.0f;
    for (const Belief &centre : beliefs) {
        if (!counts(centre)) {
            continue;
        }
        glm::vec3 sum(0.0f);
        float count = 0.0f;
        for (const Belief &belief : beliefs) {
            if (counts(belief) && glm::distance(centre.position, belief.position) <= radius) {
                sum += belief.position;
                count += 1.0f;
            }
        }
        if (count >= least && count > largest) {
            largest = count;
            middle = sum / count;
        }
    }
    return middle;
}

// The living teammate with the lowest `rankOf` among those that `isWanted` accepts, in sight within
// `range` units of the eye. Both get the slot of a teammate.
template <typename Wanted, typename Rank>
std::optional<glm::vec3> lowestTeammate(const World &world, int slot, float range,
                                        const Wanted &isWanted, const Rank &rankOf) {
    const glm::vec3 eye = eyeOf(playerOf(world, slot));
    const int first = teamOf(slot) * kMaxTeamSize;
    const PlayerState *lowest = nullptr;
    float smallest = std::numeric_limits<float>::infinity();
    for (int other = first; other < first + kMaxTeamSize; ++other) {
        const PlayerState &player = playerOf(world, other);
        if (other != slot && player.active && player.alive && isWanted(other) &&
            rankOf(other) < smallest && glm::distance(eye, player.origin) <= range &&
            !isCloudBetween(world.state(), eye, player.origin) &&
            traceRay(world, eye, player.origin).fraction == 1.0f) {
            lowest = &player;
            smallest = rankOf(other);
        }
    }
    return lowest == nullptr ? std::nullopt : std::optional(lowest->origin);
}

template <typename Wanted>
std::optional<glm::vec3> weakestTeammate(const World &world, int slot, float range,
                                         const Wanted &isWanted) {
    return lowestTeammate(world, slot, range, isWanted, [&](int other) {
        return static_cast<float>(playerOf(world, other).health);
    });
}

// `isWanted` gets the origin of a teammate. The distance runs between the two origins.
template <typename Wanted>
std::optional<glm::vec3> nearestTeammate(const World &world, int slot, float range,
                                         const Wanted &isWanted) {
    const glm::vec3 origin = playerOf(world, slot).origin;
    return lowestTeammate(
        world, slot, range, [&](int other) { return isWanted(playerOf(world, other).origin); },
        [&](int other) { return glm::distance(origin, playerOf(world, other).origin); });
}

glm::vec3 floorUnder(const World &world, glm::vec3 point) {
    return traceRay(world, point, point - glm::vec3(0.0f, 0.0f, kFloorDepth)).end;
}

// True when the box of `player`, raised by a step, gets to `to` in a straight line through the map.
bool isWayFree(const World &world, const PlayerState &player, glm::vec3 to) {
    const glm::vec3 step(0.0f, 0.0f, world.config().move.stepHeight);
    return traceBox(world.map(), player.origin + step, to + step, kPlayerMins,
                    playerMaxs(player.crouched))
               .fraction == 1.0f;
}

// The length of the way from `from` through all waypoints of `path`.
float lengthOf(glm::vec3 from, std::span<const glm::vec3> path) {
    float length = 0.0f;
    for (const glm::vec3 waypoint : path) {
        length += glm::distance(from, waypoint);
        from = waypoint;
    }
    return length;
}

// The last waypoint of `path` with a free way. For a skill with a range the floor under it is in
// that range too. Nothing when it is nearer than `row.t2`.
std::optional<glm::vec3> freeWaypoint(const World &world, const PlayerState &player,
                                      const SkillRow &row, std::span<const glm::vec3> path) {
    const auto isFree = [&](glm::vec3 waypoint) {
        return (row.range <= 0.0f ||
                glm::distance(eyeOf(player), floorUnder(world, waypoint)) <= row.range) &&
               isWayFree(world, player, waypoint);
    };
    const auto last = std::ranges::find_if(path.rbegin(), path.rend(), isFree);
    if (last == path.rend() || glm::distance(player.origin, *last) < row.t2) {
        return std::nullopt;
    }
    return *last;
}

// `Traverse`: where the skill takes the bot on its way through `path`.
std::optional<glm::vec3> traversePoint(const World &world, int slot, const SkillRow &row,
                                       std::span<const glm::vec3> path) {
    const PlayerState &player = playerOf(world, slot);
    if (path.empty() || lengthOf(player.origin, path) <= row.t1) {
        return std::nullopt;
    }
    if (row.delivery != SkillDelivery::AimAlly) {
        return freeWaypoint(world, player, row, path);
    }
    const float most = glm::distance(player.origin, path.back()) - row.t2;
    return nearestTeammate(world, slot, row.range, [&](glm::vec3 mate) {
        return glm::distance(mate, path.back()) <= most;
    });
}

// `Escape` from the enemy at `enemy`: the end of a free way straight away from it, a teammate that
// is not nearer to it, or for another delivery the enemy itself.
std::optional<glm::vec3> escapePoint(const World &world, int slot, const SkillRow &row,
                                     glm::vec3 enemy) {
    const PlayerState &player = playerOf(world, slot);
    if (row.delivery == SkillDelivery::AimAlly) {
        return nearestTeammate(world, slot, row.range, [&](glm::vec3 mate) {
            return glm::distance(player.origin, mate) >= row.t2 &&
                   glm::distance(enemy, mate) >= glm::distance(enemy, player.origin);
        });
    }
    if (row.delivery != SkillDelivery::AimPoint) {
        return enemy;
    }
    const glm::vec3 away(glm::vec2(player.origin - enemy), 0.0f);
    if (glm::length(away) < kMinViewDistance) { // an enemy right above or below gives no direction
        return std::nullopt;
    }
    const glm::vec3 end = player.origin + (glm::normalize(away) * row.t2);
    return isWayFree(world, player, end) ? std::optional(end) : std::nullopt;
}

// `ZoneDeny`: the centre of the zone. A strip must also get near to it at the height of the bot.
std::optional<glm::vec3> zonePoint(const World &world, int slot, const SkillRow &row) {
    const glm::vec3 origin = playerOf(world, slot).origin;
    const std::optional<glm::vec3> centre = zoneCentre(world.map());
    const bool isHeld = int{world.state().zoneHolder} == 1 - teamOf(slot);
    if (!isHeld || !centre || glm::distance(origin, *centre) > row.t1) {
        return std::nullopt;
    }
    if (row.delivery == SkillDelivery::Line) {
        const glm::vec3 level(centre->x, centre->y, origin.z);
        if (glm::distance(traceRay(world, origin, level).end, level) > row.radius) {
            return std::nullopt;
        }
    }
    return centre;
}

// The view of `player` to an aim point. `viewToPoint` gives no direction for a point right above or
// below the player.
ViewAngles viewToAim(const PlayerState &player, glm::vec3 point) {
    if (glm::distance(glm::vec2(player.origin), glm::vec2(point)) < kMinViewDistance) {
        return {.yaw = player.yaw, .pitch = point.z < eyeOf(player).z ? -kMaxPitch : kMaxPitch};
    }
    return viewToPoint(player, point);
}

std::optional<glm::vec3> triggerPoint(const World &world, int slot, const SkillRow &row,
                                      const SkillSituation &situation) {
    const PlayerState &player = playerOf(world, slot);
    switch (row.botTrigger) {
    case BotTrigger::None:
        return std::nullopt;
    case BotTrigger::Engage:
        return nearestEnemy(player, situation.beliefs, row.t1, row.t2);
    case BotTrigger::EnemyGroup:
        // A cone needs a line of sight.
        return largestGroup(situation.beliefs, row.t1, row.t2, row.delivery == SkillDelivery::Cone);
    case BotTrigger::CoverRetreat: {
        const std::optional<glm::vec3> enemy =
            nearestEnemy(player, situation.beliefs, 0.0f, row.t2);
        if (!enemy || static_cast<float>(player.health) >= row.t1) {
            return std::nullopt;
        }
        constexpr float kHalf = 0.5f;
        return (player.origin + *enemy) * kHalf;
    }
    case BotTrigger::AllyLow:
        return weakestTeammate(world, slot, row.t2, [&](int other) {
            return static_cast<float>(playerOf(world, other).health) < row.t1;
        });
    case BotTrigger::FightStart:
        if (!situation.newFight || glm::distance(player.origin, *situation.newFight) > row.t1) {
            return std::nullopt;
        }
        return situation.newFight;
    case BotTrigger::Traverse:
        return situation.beliefs.empty() ? traversePoint(world, slot, row, situation.path)
                                         : std::nullopt;
    case BotTrigger::Escape: {
        if (static_cast<float>(player.health) >= row.t1) {
            return std::nullopt;
        }
        // The aim of these two turns the bot away from the enemy, so it loses sight of it.
        const bool turnsAway =
            row.delivery == SkillDelivery::AimPoint || row.delivery == SkillDelivery::AimAlly;
        const std::optional<glm::vec3> enemy = nearestEnemy(
            player, situation.beliefs, 0.0f, kAnyDistance, turnsAway && situation.isWaiting);
        return enemy ? escapePoint(world, slot, row, *enemy) : std::nullopt;
    }
    case BotTrigger::ZoneDeny:
        return zonePoint(world, slot, row);
    case BotTrigger::AllyInFight:
        return weakestTeammate(world, slot, row.t1, [&](int other) {
            return situation.matesInFight[static_cast<std::size_t>(other % kMaxTeamSize)];
        });
    case BotTrigger::SelfLow: // the user is its own aim
        return static_cast<float>(player.health) < row.t1 ? std::optional(player.origin)
                                                          : std::nullopt;
    }
    return std::nullopt; // no other value exists
}

} // namespace

bool drawSkillUse(Pcg32 &rng, float chance) { return pcg32Unit(rng) < chance; }

std::optional<SkillAim> skillAim(const World &world, int slot, const SkillRow &row,
                                 const SkillSituation &situation) {
    std::optional<glm::vec3> point = triggerPoint(world, slot, row, situation);
    if (!point) {
        return std::nullopt;
    }
    if (row.delivery == SkillDelivery::Self || row.delivery == SkillDelivery::Up ||
        row.delivery == SkillDelivery::Move || row.delivery == SkillDelivery::AroundSelf) {
        return SkillAim{};
    }
    if (row.delivery == SkillDelivery::AimPoint) {
        // A ray at the enemies themselves would pass them and stop on the wall behind (PLAN 9).
        point = floorUnder(world, *point);
        // The ray of the skill stops at the first wall. An area there can still reach the point,
        // and a tether ends that near to its point anyway.
        const glm::vec3 end = traceRay(world, eyeOf(playerOf(world, slot)), *point).end;
        if (glm::distance(end, *point) > (row.radius > 0.0f ? row.radius : kTetherArriveDistance)) {
            return std::nullopt;
        }
    }
    // The aim point of `Back` is the enemy, and its range is the length of the way.
    if (row.range > 0.0f && row.delivery != SkillDelivery::Back &&
        glm::distance(eyeOf(playerOf(world, slot)), *point) > row.range) {
        return std::nullopt;
    }
    return SkillAim{.point = point};
}

SkillCommand SkillUser::update(const World &world, int slot, const DifficultyRow &difficulty,
                               const SkillSituation &situation, bool isDecision, Pcg32 &rng) {
    if (world.state().phase != MatchPhase::Playing || !world.config().skillsOn) {
        reset();
        return {};
    }
    const PlayerState &player = playerOf(world, slot);
    SkillCommand command;
    for (const auto &[button, category] : kSkillButtons) {
        const auto index = static_cast<std::size_t>(category);
        int &wait = waitCalls[index];
        const uint8_t skill = skillOf(player, category);
        if (skill == kNone || player.cooldowns[index] > 0) {
            wait = 0;
            continue;
        }
        if (wait == 0 && !isDecision) {
            continue;
        }
        SkillSituation own = situation;
        own.isWaiting = wait > 0;
        const std::optional<SkillAim> aim = skillAim(world, slot, skillTable()[skill], own);
        if (!aim) {
            wait = 0;
            continue;
        }
        if (wait == 0) {
            if (!drawSkillUse(rng, difficulty.skillUse)) {
                continue;
            }
            wait = kSkillAimTicks;
        }
        --wait;
        if (!aim->point) {
            command.buttons |= button;
            wait = 0;
        } else if (!command.view) {
            const ViewAngles view{.yaw = player.yaw, .pitch = player.pitch};
            command.view = viewToAim(player, *aim->point);
            if (glm::length(turnBetween(view, *command.view)) <=
                difficulty.turnSpeed * kTickSeconds) {
                command.buttons |= button;
                wait = 0;
            }
        }
    }
    return command;
}

} // namespace p341
