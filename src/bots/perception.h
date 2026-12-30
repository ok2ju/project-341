#pragma once

#include "core/pcg32.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/world.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace p341 {

inline constexpr float kViewHalfAngle = 60.0f; // degrees, PLAN 9: the view is 120 degrees
inline constexpr float kHearingError = 64.0f;  // units, PLAN 9
// A cloud does not hide an enemy whose origin is this near, in units [tune]. It is a little more
// than the distance of two player boxes that touch at their corners.
inline constexpr float kTouchDistance = 48.0f;
inline constexpr int kMemoryTicks = 5 * kTickRate; // PLAN 9: 5 s

// How far a bot hears each sound, PLAN 9 [tune].
inline constexpr float kWeaponFireRadius = 800.0f;
inline constexpr float kFootstepRadius = 400.0f;
inline constexpr float kLandRadius = 400.0f;
inline constexpr float kJumpRadius = 400.0f;
inline constexpr float kJumpPadRadius = 600.0f;
inline constexpr float kSkillUseRadius = 600.0f;

// The hearing radius of an event. 0: a bot does not hear this event.
constexpr float hearingRadius(EventType type) {
    switch (type) {
    case EventType::WeaponFire:
        return kWeaponFireRadius;
    case EventType::Footstep:
        return kFootstepRadius;
    case EventType::Land:
        return kLandRadius;
    case EventType::Jump:
        return kJumpRadius;
    case EventType::JumpPad:
        return kJumpPadRadius;
    case EventType::SkillUse:
        return kSkillUseRadius;
    default:
        return 0.0f;
    }
}

enum class BeliefSource : uint8_t { Seen, Heard };

// What a bot believes about one enemy (ADR 6.8). Tests read it.
struct Belief {
    uint8_t slot;             // the enemy
    BeliefSource source;      // of the last perception
    int age;                  // think calls since the last perception
    glm::vec3 position;       // the believed origin
    bool crouched = false;    // when the bot last saw it. A sound gives false
    glm::vec3 velocity{0.0f}; // when the bot last saw it. A sound gives zero
    bool grounded = true;     // when the bot last saw it. A sound gives true
};

// True when the bot sees the enemy now.
constexpr bool isVisible(const Belief &belief) {
    return belief.source == BeliefSource::Seen && belief.age == 0;
}

// The first stage of a bot (ADR 9): the only code of `bots` that reads an enemy from WorldState.
// It applies the rules of PLAN 9:
// - Sight: the angle between the view direction and the line from the eye to the enemy origin is
//   at most kViewHalfAngle, in 3D, and that line meets no brush and no cloud. Players do not stop
//   it. A cloud does not hide an enemy within kTouchDistance.
// - Hearing: the enemy is the player of a sound event and its origin is at most the radius of the
//   event from the origin of the bot. Walls and the view do not count. The believed position is
//   the enemy origin plus a horizontal offset shorter than kHearingError.
// - Memory: a belief with no new perception for kMemoryTicks calls is removed.
// - A round start clears the beliefs. A dead or inactive bot holds none, and no bot holds one
//   about a dead or inactive enemy.
class Perception {
  public:
    void clear() { count = 0; }

    // Reads the state and the events of the last tick for the bot of `slot`. Call it once per
    // tick. `rng` is the generator of the bot: each heard sound draws two numbers from it.
    void update(const World &world, int slot, Pcg32 &rng);

    // At most one belief for each enemy, in rising slot order. Valid until the next `update` or
    // `clear`.
    std::span<const Belief> beliefs() const { return {list.data(), count}; }

  private:
    void age();
    void hear(const World &world, int slot, Pcg32 &rng);
    void see(const World &world, int slot);
    void removeDead(const World &world);
    void set(const Belief &belief);

    std::array<Belief, kMaxTeamSize> list{};
    std::size_t count = 0;
};

} // namespace p341
