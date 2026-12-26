#pragma once

#include <cstdint>

namespace p341 {

// The input of one player for one tick (ADR 6.3). The only way any player or bot acts.
struct UserCmd {
    float yaw, pitch;     // degrees, absolute view angles
    float forward, right; // -1..1
    uint16_t buttons;     // the kButton bits below. A bit is a level: 1 while held
    uint8_t weapon;       // requested weapon slot: 1 base, 2 signature, 0 = no change
};

inline constexpr uint16_t kButtonFire = 1U << 0U;
inline constexpr uint16_t kButtonJump = 1U << 1U;
inline constexpr uint16_t kButtonCrouch = 1U << 2U;
inline constexpr uint16_t kButtonWalk = 1U << 3U;
inline constexpr uint16_t kButtonReload = 1U << 4U;
inline constexpr uint16_t kButtonZoom = 1U << 5U;
inline constexpr uint16_t kButtonSkillMovement = 1U << 6U;
inline constexpr uint16_t kButtonSkillControl = 1U << 7U;
inline constexpr uint16_t kButtonSkillProtect = 1U << 8U;

} // namespace p341
