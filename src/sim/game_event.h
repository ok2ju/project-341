#pragma once

#include "sim/limits.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace p341 {

// What happened in a tick (ADR 6.7). Events are one-way notices: the simulation never reads them.

enum class EventType : uint8_t {
    Jump,
    Land,
    Footstep,
    JumpPad,
    WeaponSwitch, // it starts. `param` is the new weapon
    WeaponFire,
    Impact,
    Damage,
    Death,
    SkillUse, // `param` is the skill
    ZoneUnlock,
    MatchPhase,
};

enum class HitZone : uint8_t { None, Head, Body, Legs }; // None: splash, or no player hit

struct GameEvent {
    EventType type = EventType::Jump;
    uint8_t player = kNone;       // slot that the event is about
    uint8_t other = kNone;        // second slot
    uint8_t param = 0;            // weapon ID, skill ID or match phase
    HitZone zone = HitZone::None; // Damage and Death only
    float amount = 0.0f;          // damage
    glm::vec3 pos{0.0f};          // where it happened
    glm::vec3 pos2{0.0f};         // end point of a shot, target point of a skill
};

// The events of one tick, in a fixed array, so `push` allocates no memory.
class EventList {
  public:
    void clear() {
        count = 0;
        droppedCount = 0;
    }

    // Drops and counts the event when the list already holds kMaxEvents.
    void push(const GameEvent &event) {
        if (count == list.size()) {
            ++droppedCount;
            return;
        }
        list[count] = event;
        ++count;
    }

    std::span<const GameEvent> events() const { return {list.data(), count}; }

    // The number of dropped events since the last clear.
    int dropped() const { return droppedCount; }

  private:
    std::array<GameEvent, kMaxEvents> list{};
    std::size_t count = 0;
    int droppedCount = 0;
};

} // namespace p341
