#pragma once

#include "core/pcg32.h"
#include "sim/limits.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <type_traits>

namespace p341 {

// The player box, relative to the origin (PLAN 5).
inline constexpr glm::vec3 kPlayerMins{-15.0f, -15.0f, -24.0f};
inline constexpr glm::vec3 kPlayerMaxs{15.0f, 15.0f, 32.0f};
inline constexpr float kPlayerCrouchMaxZ = 16.0f;

// The top corner of the player box, relative to the origin.
constexpr glm::vec3 playerMaxs(bool crouched) {
    return {kPlayerMaxs.x, kPlayerMaxs.y, crouched ? kPlayerCrouchMaxZ : kPlayerMaxs.z};
}

inline constexpr float kFootstepDistance = 96.0f; // [tune], ground travel per Footstep event

// The snapshot of the simulation (ADR 6.6). World::hash reads its raw bytes, so a padding byte is
// an error here. When a new field leaves a gap, resize `reserved`.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(error : 4820)
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

struct PlayerState {
    glm::vec3 origin{0.0f};
    glm::vec3 velocity{0.0f};
    float yaw = 0.0f;              // degrees, from the last command
    float pitch = 0.0f;            // degrees, from the last command
    float footstepDistance = 0.0f; // ground travel since the last Footstep event
    uint16_t lastButtons = 0;      // the buttons of the last command
    bool active = false;
    bool grounded = false;
    bool crouched = false;
    bool onJumpPad = false;            // the player box overlapped a jump pad after the last tick
    bool alive = false;                // a dead player does not move and blocks nobody
    std::array<uint8_t, 1> reserved{}; // always zero. Fills the struct up to 4-byte alignment
};

struct WorldState {
    uint64_t tick = 0; // 0 after load, +1 per tick
    Pcg32 rng;
    std::array<PlayerState, kMaxPlayers> players{};
};

#ifdef _MSC_VER
#pragma warning(pop)
#else
#pragma GCC diagnostic pop
#endif

static_assert(std::is_trivially_copyable_v<WorldState>);

} // namespace p341
