#include "sim/trace.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>

namespace p341 {

namespace {

// Added to the box on every side when it looks for grid cells. It covers the stop distance, and the
// rounding of a position up to a million units from the origin.
constexpr float kCellMargin = 1.0f;

struct Move {
    glm::vec3 from{0.0f};
    glm::vec3 to{0.0f};
    glm::vec3 mins{0.0f};
    glm::vec3 maxs{0.0f};
};

// The distance of the plane after the box size has pushed it out, so that the origin of the box
// stands for the whole box.
float pushedDistance(const Plane &plane, glm::vec3 mins, glm::vec3 maxs) {
    // The corner of the box that is furthest behind the plane.
    const glm::vec3 corner = glm::mix(mins, maxs, glm::lessThan(plane.normal, glm::vec3(0.0f)));
    return plane.dist - glm::dot(plane.normal, corner);
}

// Tests the move against one brush and keeps the result in `best` when it is better: a start inside
// a brush, then the smaller fraction, then the lower index. So the order of the calls, and a second
// call for one brush, do not change the result. Sets every field but `end`.
void clipToBrush(const Brush &brush, int index, const Move &move, Trace &best) {
    bool startsInside = true;
    // The fraction at which the box is at the stop distance from the last plane that it passes.
    float enter = std::numeric_limits<float>::lowest();
    float leave = 1.0f;
    glm::vec3 normal(0.0f);
    for (const Plane &plane : brush.planes) {
        const float dist = pushedDistance(plane, move.mins, move.maxs);
        const float fromDistance = glm::dot(plane.normal, move.from) - dist;
        const float toDistance = glm::dot(plane.normal, move.to) - dist;
        if (fromDistance >= 0.0f) {
            if (toDistance >= 0.0f) {
                return; // in front of this plane all the way
            }
            startsInside = false;
            const float fraction =
                (fromDistance - kTraceStopDistance) / (fromDistance - toDistance);
            if (fraction > enter) {
                enter = fraction;
                normal = plane.normal;
            }
        } else if (toDistance >= 0.0f) {
            leave = std::min(leave, fromDistance / (fromDistance - toDistance));
        }
    }
    if (startsInside) {
        if (!best.startSolid || index < best.brush) {
            best = {.fraction = 0.0f, .brush = index, .startSolid = true};
        }
        return;
    }
    enter = std::max(enter, 0.0f); // the box can start nearer than the stop distance
    if (best.startSolid || enter >= leave) {
        return;
    }
    if (enter < best.fraction || (enter == best.fraction && index < best.brush)) {
        best = {.fraction = enter, .normal = normal, .brush = index};
    }
}

// Sets `end`, the last field.
Trace finished(Trace trace, const Move &move) {
    trace.end = trace.brush < 0 ? move.to : move.from + trace.fraction * (move.to - move.from);
    return trace;
}

// Tests the brushes of every cell that the bounds `low` to `high` overlap. The bounds are relative
// to the origin of the grid.
void clipToCells(const MapData &map, glm::vec3 low, glm::vec3 high, const Move &move, Trace &best) {
    const CollisionGrid &grid = map.grid;
    const glm::ivec3 last = grid.size - 1;
    const glm::ivec3 begin =
        glm::clamp(glm::ivec3(glm::floor(low / grid.cellSize)), glm::ivec3(0), last);
    const glm::ivec3 end =
        glm::clamp(glm::ivec3(glm::floor(high / grid.cellSize)), glm::ivec3(0), last);
    for (int z = begin.z; z <= end.z; ++z) {
        for (int y = begin.y; y <= end.y; ++y) {
            for (int x = begin.x; x <= end.x; ++x) {
                const std::size_t cell = grid.cellIndex({x, y, z});
                for (uint32_t i = grid.cellStart[cell]; i < grid.cellStart[cell + 1]; ++i) {
                    const int index = grid.brushIndices[i];
                    clipToBrush(map.brushes[static_cast<std::size_t>(index)], index, move, best);
                }
            }
        }
    }
}

} // namespace

// Walks the move in steps of at most one cell and stops after the step that holds the best
// fraction, because a brush of a later step can only give a larger one.
Trace traceBox(const MapData &map, glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs) {
    const Move move{.from = from, .to = to, .mins = mins, .maxs = maxs};
    const CollisionGrid &grid = map.grid;
    Trace best;
    if (map.brushes.empty()) {
        return finished(best, move);
    }

    // The box at the start, relative to the grid.
    const glm::vec3 low = from + mins - kCellMargin - grid.origin;
    const glm::vec3 high = from + maxs + kCellMargin - grid.origin;
    const glm::vec3 delta = to - from;
    const glm::vec3 extent = glm::vec3(grid.size) * grid.cellSize;

    // The part of the move in which the box overlaps the grid. It bounds the number of steps.
    float enter = 0.0f;
    float leave = 1.0f;
    for (int axis = 0; axis < 3; ++axis) {
        if (delta[axis] == 0.0f) {
            if (high[axis] < 0.0f || low[axis] > extent[axis]) {
                return finished(best, move);
            }
            continue;
        }
        const float a = -high[axis] / delta[axis];
        const float b = (extent[axis] - low[axis]) / delta[axis];
        enter = std::max(enter, std::min(a, b));
        leave = std::min(leave, std::max(a, b));
    }
    if (enter > leave) {
        return finished(best, move);
    }

    const glm::vec3 path = glm::abs(delta) * (leave - enter);
    const float longest = std::max({path.x, path.y, path.z});
    const int steps = std::max(1, static_cast<int>(std::ceil(longest / grid.cellSize)));
    float begin = enter;
    for (int step = 1; step <= steps; ++step) {
        const float end =
            glm::mix(enter, leave, static_cast<float>(step) / static_cast<float>(steps));
        const glm::vec3 there = delta * begin;
        const glm::vec3 here = delta * end;
        clipToCells(map, low + glm::min(there, here), high + glm::max(there, here), move, best);
        if (best.brush >= 0 && best.fraction <= end) {
            break;
        }
        begin = end;
    }
    return finished(best, move);
}

Trace traceBoxBruteForce(const MapData &map, glm::vec3 from, glm::vec3 to, glm::vec3 mins,
                         glm::vec3 maxs) {
    const Move move{.from = from, .to = to, .mins = mins, .maxs = maxs};
    Trace best;
    for (std::size_t i = 0; i < map.brushes.size(); ++i) {
        clipToBrush(map.brushes[i], static_cast<int>(i), move, best);
    }
    return finished(best, move);
}

bool boxOverlapsBrush(const Brush &brush, glm::vec3 origin, glm::vec3 mins, glm::vec3 maxs) {
    return std::ranges::all_of(brush.planes, [&](const Plane &plane) {
        return glm::dot(plane.normal, origin) < pushedDistance(plane, mins, maxs);
    });
}

} // namespace p341
