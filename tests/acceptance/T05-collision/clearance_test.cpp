#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/trace.h"

#include "collision_maps.h"
#include "random_traces.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <vector>

using namespace p341;
using namespace collision;

namespace {

constexpr float kStop = kTraceStopDistance;

// --- The gap between a box and a brush, from the vertices of the brush
// -----------------------------

// A box and a convex brush are apart when one direction separates them: a world axis, a face
// normal, or the cross product of a brush edge and a world axis (separating axis theorem). The
// tests compute these from the faces in double precision and never read `Brush::planes`.
struct Slab {
    glm::dvec3 normal;
    double dist; // the furthest vertex of the brush along the normal
};
using Hull = std::vector<Slab>;

Hull hullOf(const Brush &brush) {
    std::vector<glm::dvec3> vertices;
    std::vector<glm::dvec3> directions;
    const glm::dvec3 axes[] = {{1.0, 0.0, 0.0}, {0.0, 1.0, 0.0}, {0.0, 0.0, 1.0}};
    for (const glm::dvec3 &axis : axes) {
        directions.push_back(axis);
    }
    for (const Face &face : brush.faces) {
        const std::size_t count = face.vertices.size();
        const glm::dvec3 first(face.vertices[0]);
        directions.push_back(
            glm::cross(glm::dvec3(face.vertices[1]) - first, glm::dvec3(face.vertices[2]) - first));
        for (std::size_t i = 0; i < count; ++i) {
            const glm::dvec3 vertex(face.vertices[i]);
            vertices.push_back(vertex);
            const glm::dvec3 edge =
                glm::normalize(glm::dvec3(face.vertices[(i + 1) % count]) - vertex);
            for (const glm::dvec3 &axis : axes) {
                directions.push_back(glm::cross(edge, axis));
            }
        }
    }

    Hull hull;
    for (const glm::dvec3 &direction : directions) {
        if (glm::length(direction) < 1.0e-4) {
            continue; // the edge runs along the axis
        }
        for (const double sign : {-1.0, 1.0}) {
            const glm::dvec3 normal = glm::normalize(direction) * sign;
            const bool isKnown = std::ranges::any_of(hull, [&normal](const Slab &slab) {
                return glm::distance(slab.normal, normal) < 1.0e-6;
            });
            if (isKnown) {
                continue;
            }
            double dist = -std::numeric_limits<double>::max();
            for (const glm::dvec3 &vertex : vertices) {
                dist = std::max(dist, glm::dot(normal, vertex));
            }
            hull.push_back({normal, dist});
        }
    }
    return hull;
}

std::vector<Hull> hullsOf(const MapData &map) {
    std::vector<Hull> hulls;
    for (const Brush &brush : map.brushes) {
        hulls.push_back(hullOf(brush));
    }
    return hulls;
}

// The distance along the best separating direction. Below 0 the box is in the brush. The search
// stops at the first distance of `enough` or more.
double gap(const Hull &hull, glm::dvec3 origin, glm::vec3 mins, glm::vec3 maxs, double enough) {
    double best = -std::numeric_limits<double>::max();
    for (const Slab &slab : hull) {
        double nearest = -slab.dist;
        for (int axis = 0; axis < 3; ++axis) {
            const double n = slab.normal[axis];
            nearest += n * (origin[axis] + static_cast<double>(n < 0.0 ? maxs[axis] : mins[axis]));
        }
        best = std::max(best, nearest);
        if (best >= enough) {
            break;
        }
    }
    return best;
}

double wholeGap(const Hull &hull, glm::dvec3 origin, glm::vec3 mins, glm::vec3 maxs) {
    return gap(hull, origin, mins, maxs, std::numeric_limits<double>::max());
}

// --- A walk of the player box
// ----------------------------------------------------------------------

// Checks that the player box moves from `from` to `to` and back with no hit.
void checkFree(const MapData &map, glm::vec3 from, glm::vec3 to) {
    const Trace there = traceBox(map, from, to, kPlayerMins, kPlayerMaxs);
    const Trace back = traceBox(map, to, from, kPlayerMins, kPlayerMaxs);
    INFO("from ", vec(from), " to ", vec(to), ": ", text(there));
    INFO("and back: ", text(back));
    CHECK(isSame(there, {.fraction = 1.0f, .end = to}));
    CHECK(isSame(back, {.fraction = 1.0f, .end = from}));
}

// Checks that the player box falls from Z 300 at `rest` and comes to rest at `rest`.
void checkRest(const MapData &map, glm::vec3 rest) {
    const Trace trace = traceBox(map, {rest.x, rest.y, 300.0f}, {rest.x, rest.y, -100.0f},
                                 kPlayerMins, kPlayerMaxs);
    INFO("expected end ", vec(rest), ", got: ", text(trace));
    CHECK(glm::distance(trace.end, rest) <= 0.001f);
    CHECK(trace.brush >= 0);
    CHECK_FALSE(trace.startSolid);
}

// The rest height of the player origin on ramp.map, with the box over the ramp in Y.
float restOnRamp(float x) {
    const float front = x + 15.0f; // the side of the box that is higher on the ramp
    const float back = x - 15.0f;
    float height = kStop; // of the low side of the box, on the floor
    if (front > 0.0f && back < 256.0f) {
        const float slopeZ = 2.0f / std::sqrt(5.0f);
        height = std::max(height, std::min(front * 0.5f + kStop / slopeZ, 128.0f + kStop));
    }
    return height + 24.0f;
}

} // namespace

// The first and the second worry, for any trace: the box never enters a brush, and it stops only
// where a brush is.
TEST_CASE("clearance: a box never enters a brush and never stops away from one") {
    struct Row {
        const char *name;
        MapData map;
        int count;
        int minHits; // the traces are useful only when many of them meet a brush
    };
    const std::vector<Row> rows = {{"ramp", rampMap(), 10'000, 1'000},
                                   {"pillar", pillarMap(), 10'000, 200},
                                   {"tetrahedron", tetrahedronMap(), 10'000, 200},
                                   {"arena01", arenaMap(), 5'000, 500}};
    constexpr double kTolerance = 0.005; // float rounding at 2000 units from the origin
    constexpr int kSamples = 8;

    for (const Row &row : rows) {
        CAPTURE(row.name);
        const std::vector<Hull> hulls = hullsOf(row.map);
        const std::vector<TraceInput> traces = randomTraces(row.map, row.count);
        int hits = 0;
        int failures = 0;
        for (std::size_t i = 0; i < traces.size() && failures < 5; ++i) {
            const TraceInput &in = traces[i];
            const Trace trace = traceBox(row.map, in.from, in.to, in.mins, in.maxs);
            const glm::dvec3 from(in.from);
            const glm::dvec3 end(trace.end);

            const char *fault = nullptr;
            if (trace.brush >= static_cast<int>(hulls.size())) {
                fault = "the brush index is out of range";
            } else if (trace.startSolid) {
                if (trace.brush < 0 || wholeGap(hulls[static_cast<std::size_t>(trace.brush)], from,
                                                in.mins, in.maxs) > kTolerance) {
                    fault = "the box does not start in the brush";
                }
            } else {
                for (int s = 0; s <= kSamples && fault == nullptr; ++s) {
                    const glm::dvec3 at = glm::mix(from, end, static_cast<double>(s) / kSamples);
                    for (const Hull &hull : hulls) {
                        if (gap(hull, at, in.mins, in.maxs, 0.0) < -kTolerance) {
                            fault = "the box is in a brush on its way";
                        }
                    }
                }
                if (trace.brush < 0) {
                    if (trace.end != in.to) {
                        fault = "no hit, but the box does not reach the end";
                    }
                } else {
                    ++hits;
                    const double distance = wholeGap(hulls[static_cast<std::size_t>(trace.brush)],
                                                     end, in.mins, in.maxs);
                    const auto stop = static_cast<double>(kStop);
                    if (distance > stop + kTolerance) {
                        fault = "the box stops away from the brush";
                    } else if (trace.fraction > 0.0f && distance < stop - kTolerance) {
                        fault = "the box stops nearer than the stop distance";
                    }
                }
            }
            if (fault != nullptr) {
                ++failures;
                MESSAGE(fault, ": trace ", i, " from ", vec(in.from), " to ", vec(in.to), " mins ",
                        vec(in.mins), "\n  ", text(trace));
            }
        }
        CHECK(failures == 0);
        CHECK(hits >= row.minHits);
    }
}

// The first and the second worry, for the steps of a player. Each step is 1 unit long.
TEST_CASE("clearance: a player walks over a ramp and a floor seam and past a pillar corner") {
    SUBCASE("over the ramp and its top edge") {
        const MapData map = rampMap();
        // In the middle, and with 1 unit of the box over each side of the ramp.
        for (const float y : {0.0f, 142.0f, -142.0f}) {
            for (float x = -64.0f; x < 270.0f; x += 1.0f) {
                const glm::vec3 here(x, y, restOnRamp(x));
                checkRest(map, here);
                checkFree(map, here, {x + 1.0f, y, restOnRamp(x + 1.0f)});
            }
            // Over the high end, then down behind it.
            const float top = restOnRamp(270.0f);
            for (float x = 270.0f; x < 300.0f; x += 1.0f) {
                checkFree(map, {x, y, top}, {x + 1.0f, y, top});
            }
            checkRest(map, {271.0f, y, 24.0f + kStop});
        }
    }
    SUBCASE("along the side of the ramp") {
        const MapData map = rampMap();
        for (const float y : {143.0f, -143.0f}) { // the box touches the side
            for (float x = -64.0f; x < 320.0f; x += 1.0f) {
                const glm::vec3 here(x, y, 24.0f + kStop);
                checkRest(map, here);
                checkFree(map, here, {x + 1.0f, y, 24.0f + kStop});
            }
        }
    }
    SUBCASE("over the seam of two floor brushes") {
        const MapData map =
            parsed(world(box({-256.0f, -256.0f, -16.0f}, {0.0f, 256.0f, 0.0f}, "floor") +
                         box({0.0f, -256.0f, -16.0f}, {256.0f, 256.0f, 0.0f}, "floor")));
        for (float x = -64.0f; x < 64.0f; x += 1.0f) {
            const glm::vec3 here(x, 0.0f, 24.0f + kStop);
            checkRest(map, here);
            checkFree(map, here, {x + 1.0f, 0.0f, 24.0f + kStop});
        }
    }
    SUBCASE("past the pillar corner") {
        const MapData map = pillarMap();
        for (float y = -200.0f; y < 200.0f; y += 1.0f) { // 1 unit from the corner
            checkFree(map, {80.0f, y, 64.0f}, {80.0f, y + 1.0f, 64.0f});
        }
    }
}
