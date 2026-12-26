#pragma once

#include <cstdint>

namespace p341 {

// The limits of ADR 6.1. Team A is slots 0-4 and team B is slots 5-9.

inline constexpr int kTeamCount = 2;
inline constexpr int kMaxTeamSize = 5;
inline constexpr int kMaxPlayers = 10; // kTeamCount × kMaxTeamSize
inline constexpr int kMaxProjectiles = 128;
inline constexpr int kMaxAreas = 32;   // skill areas and placed triggers
inline constexpr int kMaxEvents = 256; // per tick
inline constexpr int kTickRate = 125;  // ticks per second
inline constexpr float kTickSeconds = 0.008f;
inline constexpr uint8_t kNone = 255; // no slot, no character, no skill, no weapon

constexpr int teamOf(int slot) { return slot / kMaxTeamSize; } // 0 = team A, 1 = team B

} // namespace p341
