#pragma once

// Seeded random commands for slots 0 and 5. The random-input test and the restore test use the
// same stream.

#include "sim/limits.h"
#include "sim/user_cmd.h"

#include "movement.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>

namespace movement {

inline constexpr std::uint32_t kInputSeed = 1;
inline constexpr std::array<std::size_t, 2> kActiveSlots = {0, 5}; // teamSize 1
inline constexpr std::uint32_t kMaxHoldTicks = 125;

// Each slot holds one random command for 1 to 125 ticks, then draws the next one.
class RandomInput {
  public:
    explicit RandomInput(std::uint32_t seed) : generator(seed) {}

    // The commands of the next tick.
    Commands next() {
        Commands cmds{};
        for (std::size_t i = 0; i < kActiveSlots.size(); ++i) {
            if (ticksLeft[i] == 0) {
                held[i] = randomCmd();
                ticksLeft[i] = 1 + raw() % kMaxHoldTicks;
            }
            --ticksLeft[i];
            cmds[kActiveSlots[i]] = held[i];
        }
        return cmds;
    }

  private:
    // std::uniform_real_distribution gives other numbers on another platform. The raw output of
    // std::mt19937 does not.
    std::uint32_t raw() { return static_cast<std::uint32_t>(generator()); }

    // 0 <= unit < 1
    float unit() { return static_cast<float>(static_cast<double>(raw()) / 4294967296.0); }

    // -1, 0 or 1
    float axis() { return static_cast<float>(raw() % 3) - 1.0f; }

    std::uint16_t button(std::uint16_t bit) { return raw() % 2 == 1 ? bit : std::uint16_t{0}; }

    // One draw per statement, so the order of the draws is the same with every compiler.
    p341::UserCmd randomCmd() {
        p341::UserCmd cmd{};
        cmd.yaw = unit() * 360.0f - 180.0f;
        cmd.pitch = unit() * 178.0f - 89.0f;
        cmd.forward = axis();
        cmd.right = axis();
        const std::uint16_t jump = button(p341::kButtonJump);
        const std::uint16_t crouch = button(p341::kButtonCrouch);
        const std::uint16_t walk = button(p341::kButtonWalk);
        cmd.buttons = static_cast<std::uint16_t>(jump | crouch | walk);
        return cmd;
    }

    std::mt19937 generator;
    std::array<p341::UserCmd, 2> held{};
    std::array<std::uint32_t, 2> ticksLeft{};
};

} // namespace movement
