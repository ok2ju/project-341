#pragma once

#include <bit>
#include <cstdint>

namespace p341 {

// The PCG32 random generator (ADR 4): a 64-bit linear congruential step with the output function
// XSH-RR. It is plain data, so a state struct can hold it and a copy goes on with the same numbers.
struct Pcg32 {
    uint64_t state = 0;
    uint64_t inc = 1; // the stream, always odd
};

// Returns the next number and advances the generator.
inline uint32_t pcg32Next(Pcg32 &rng) {
    constexpr uint64_t kMultiplier = 6364136223846793005ULL;
    constexpr unsigned kXorShift = 18;
    constexpr unsigned kOutputShift = 27;
    constexpr unsigned kRotationShift = 59; // the top 5 bits choose the rotation
    const uint64_t old = rng.state;
    rng.state = (old * kMultiplier) + rng.inc;
    const auto mixed = static_cast<uint32_t>(((old >> kXorShift) ^ old) >> kOutputShift);
    return std::rotr(mixed, static_cast<int>(old >> kRotationShift));
}

// One draw as a float, uniform in [0, 1): the top 24 bits, which a float holds exactly.
inline float pcg32Unit(Pcg32 &rng) {
    constexpr unsigned kDroppedBits = 8;
    constexpr float kScale = 0x1p-24f;
    return static_cast<float>(pcg32Next(rng) >> kDroppedBits) * kScale;
}

// The reference seeding. Two streams give two different sequences for one seed.
inline Pcg32 pcg32Seed(uint64_t seed, uint64_t stream) {
    Pcg32 rng{.state = 0, .inc = (stream << 1U) | 1U};
    pcg32Next(rng);
    rng.state += seed;
    pcg32Next(rng);
    return rng;
}

} // namespace p341
