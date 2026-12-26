#pragma once

// Seeded random traces. The grid test, the allocation test, the clearance test and the timing case
// use the same generator.

#include "map/map.h"

#include "collision_maps.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <random>
#include <vector>

namespace collision {

struct TraceInput {
    glm::vec3 from{0.0f};
    glm::vec3 to{0.0f};
    glm::vec3 mins{0.0f};
    glm::vec3 maxs{0.0f};
};

inline constexpr std::uint32_t kTraceSeed = 341;
inline constexpr int kGridTraceCount = 100'000;

// `count` traces with both end points in the bounds of the map grown by 256 units.
// - Half are rays and half use the player box.
// - Half are shorter than 64 units. The others go from any point to any point.
// - In one quarter of them the low corner of the box starts and ends on multiples of 16. The
//   brushes of arena01 and the grid cells also stand on such multiples, so these traces touch
//   faces, run along them and meet two brushes at one fraction.
inline std::vector<TraceInput> randomTraces(const p341::MapData &map, int count) {
    // std::uniform_real_distribution gives other numbers on another platform. The raw output of
    // std::mt19937 does not.
    std::mt19937 generator(kTraceSeed);
    const auto between = [&generator](float low, float high) {
        const double unit = static_cast<double>(generator()) / 4294967296.0; // 0 <= unit < 1
        return static_cast<float>(static_cast<double>(low) +
                                  (static_cast<double>(high) - static_cast<double>(low)) * unit);
    };
    const auto pointIn = [&between](glm::vec3 low, glm::vec3 high) {
        glm::vec3 point(0.0f);
        for (int axis = 0; axis < 3; ++axis) {
            point[axis] = between(low[axis], high[axis]);
        }
        return point;
    };

    const glm::vec3 low = map.mins - 256.0f;
    const glm::vec3 high = map.maxs + 256.0f;
    const glm::vec3 shortMove(36.0f); // its length is 62.4

    std::vector<TraceInput> traces;
    traces.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        TraceInput trace;
        if (i % 2 == 1) {
            trace.mins = kPlayerMins;
            trace.maxs = kPlayerMaxs;
        }
        const bool isShort = i / 2 % 2 == 1;
        const bool isAligned = i / 4 % 4 == 3;

        trace.from = pointIn(low, high);
        glm::vec3 move = isShort ? pointIn(-shortMove, shortMove) : pointIn(low, high) - trace.from;
        if (isAligned) {
            trace.from = glm::floor(trace.from / 16.0f) * 16.0f - trace.mins;
            move = glm::trunc(move / 16.0f) * 16.0f;
        }
        trace.from = glm::clamp(trace.from, low, high);
        trace.to = glm::clamp(trace.from + move, low, high);
        traces.push_back(trace);
    }
    return traces;
}

} // namespace collision
