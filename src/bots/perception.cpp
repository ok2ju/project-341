#include "bots/perception.h"

#include "bots/bot_team.h"
#include "map/map.h"
#include "sim/skill.h"
#include "sim/trace.h"
#include "sim/view.h"
#include "sim/world_state.h"

#include <cmath>
#include <numbers>

namespace p341 {

namespace {

bool hasPlayer(int slot) { return slot >= 0 && slot < kMaxPlayers; }

const PlayerState &playerOf(const World &world, int slot) {
    return world.state().players[static_cast<std::size_t>(slot)];
}

// An enemy of the bot of `slot`: a living player of the other team.
bool isEnemy(const World &world, int slot, int other) {
    if (!hasPlayer(other) || teamOf(other) == teamOf(slot)) {
        return false;
    }
    const PlayerState &player = playerOf(world, other);
    return player.active && player.alive;
}

// The sight rule of PLAN 9 for the point `point`.
bool isInSight(const World &world, const PlayerState &bot, glm::vec3 point) {
    const glm::vec3 eye = bot.origin + glm::vec3(0.0f, 0.0f, eyeHeight(bot.crouched));
    const glm::vec3 way = point - eye;
    // The angle is at most kViewHalfAngle when its cosine is at least the cosine of the limit.
    // Both sides are times the length of `way`, so a point on the eye needs no division.
    const float limit = std::cos(glm::radians(kViewHalfAngle)) * glm::length(way);
    if (glm::dot(viewForward(bot.yaw, bot.pitch), way) < limit) {
        return false;
    }
    // Two bots that touch inside a cloud would block each other's way until it ends.
    const bool isHidden = glm::distance(bot.origin, point) > kTouchDistance &&
                          isCloudBetween(world.state(), eye, point);
    // A box of size zero is a ray against the map only.
    return !isHidden &&
           traceBox(world.map(), eye, point, glm::vec3(0.0f), glm::vec3(0.0f)).fraction == 1.0f;
}

} // namespace

void Perception::update(const World &world, int slot, Pcg32 &rng) {
    if (isRoundStartTick(world)) {
        clear();
    }
    age();
    // A bot with no living player holds no beliefs.
    if (!hasPlayer(slot) || !playerOf(world, slot).active || !playerOf(world, slot).alive) {
        clear();
        return;
    }
    // Sight comes after hearing, so an enemy that the bot sees and hears in one call is `Seen`.
    hear(world, slot, rng);
    see(world, slot);
    removeDead(world);
}

// Each belief is one call older. A belief whose age reaches kMemoryTicks is removed, so a belief
// shows the ages 0 to kMemoryTicks - 1 (ADR 8 rule 4).
void Perception::age() {
    std::size_t kept = 0;
    for (std::size_t i = 0; i < count; ++i) {
        Belief belief = list[i];
        ++belief.age;
        if (belief.age < kMemoryTicks) {
            list[kept] = belief;
            ++kept;
        }
    }
    count = kept;
}

// The radius test uses the two origins of the state. The `pos` of an event is not used: for a
// shot it is the eye of the shooter.
void Perception::hear(const World &world, int slot, Pcg32 &rng) {
    const glm::vec3 ear = playerOf(world, slot).origin;
    for (const GameEvent &event : world.events()) {
        const float radius = hearingRadius(event.type);
        if (radius <= 0.0f || !isEnemy(world, slot, event.player)) {
            continue;
        }
        const glm::vec3 origin = playerOf(world, event.player).origin;
        if (glm::distance(ear, origin) > radius) {
            continue;
        }
        // A horizontal offset shorter than kHearingError, in a random direction.
        const float length = kHearingError * pcg32Unit(rng);
        const float angle = 2.0f * std::numbers::pi_v<float> * pcg32Unit(rng);
        const glm::vec3 offset(length * std::cos(angle), length * std::sin(angle), 0.0f);
        set({
            .slot = event.player,
            .source = BeliefSource::Heard,
            .age = 0,
            .position = origin + offset,
        });
    }
}

void Perception::see(const World &world, int slot) {
    const PlayerState &bot = playerOf(world, slot);
    for (int other = 0; other < kMaxPlayers; ++other) {
        if (!isEnemy(world, slot, other)) {
            continue;
        }
        const PlayerState &enemy = playerOf(world, other);
        if (isInSight(world, bot, enemy.origin)) {
            set({
                .slot = static_cast<uint8_t>(other),
                .source = BeliefSource::Seen,
                .age = 0,
                .position = enemy.origin,
                .crouched = enemy.crouched,
                .velocity = enemy.velocity,
                .grounded = enemy.grounded,
            });
        }
    }
}

// A bot holds no belief about a dead or inactive enemy: the kill feed tells every player.
void Perception::removeDead(const World &world) {
    std::size_t kept = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const PlayerState &enemy = playerOf(world, list[i].slot);
        if (enemy.active && enemy.alive) {
            list[kept] = list[i];
            ++kept;
        }
    }
    count = kept;
}

// Replaces the belief about the enemy of `belief`, or adds it in slot order.
void Perception::set(const Belief &belief) {
    std::size_t at = 0;
    while (at < count && list[at].slot < belief.slot) {
        ++at;
    }
    if (at == count || list[at].slot != belief.slot) {
        if (count == list.size()) {
            return; // never: a team has kMaxTeamSize enemies, and each has one belief
        }
        for (std::size_t i = count; i > at; --i) {
            list[i] = list[i - 1];
        }
        ++count;
    }
    list[at] = belief;
}

} // namespace p341
