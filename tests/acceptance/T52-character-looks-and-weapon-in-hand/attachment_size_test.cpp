#include "attachments.h"

#include "sim/trace.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <vector>

using namespace p341;

namespace {

constexpr int kSteps = 24; // the places in a clip that a test looks at

// The two states in which PLAN 10 measures a body.
bool isAtRest(const bodies::StateRow &row) {
    return row.state == BodyState::Idle || row.state == BodyState::CrouchIdle;
}

// The bones in the clip of `state` alone, with no hold pose and no pitch.
BoneMatrices bonesIn(const Model &body, BodyState state, int step) {
    const ModelClip &clip = rig::clipOf(body, clipRow(state).clip);
    const float share = static_cast<float>(step) / static_cast<float>(kSteps);
    return bonesToModel(body, clipPose(body, clip, share * clip.seconds));
}

// True when a part of the triangle is inside the box. It cuts off what is outside each of the six
// sides, so it also finds a large triangle whose corners are all outside.
bool isCrossing(const std::array<glm::vec3, 3> &corners, glm::vec3 mins, glm::vec3 maxs) {
    std::vector<glm::vec3> shape(corners.begin(), corners.end());
    for (int axis = 0; axis < 3; ++axis) {
        for (const bool isLow : {true, false}) {
            const auto depth = [&](glm::vec3 point) {
                return isLow ? point[axis] - mins[axis] : maxs[axis] - point[axis];
            };
            std::vector<glm::vec3> rest;
            for (std::size_t index = 0; index < shape.size(); ++index) {
                const glm::vec3 from = shape[index];
                const glm::vec3 to = shape[(index + 1) % shape.size()];
                if (depth(from) > 0.0f) {
                    rest.push_back(from);
                }
                if ((depth(from) > 0.0f) != (depth(to) > 0.0f)) {
                    rest.push_back(glm::mix(from, to, depth(from) / (depth(from) - depth(to))));
                }
            }
            shape = rest;
        }
    }
    return !shape.empty();
}

// How many triangles of `model` are in the box. `points` are its placed vertices.
int trianglesIn(const Model &model, const std::vector<glm::vec3> &points, glm::vec3 mins,
                glm::vec3 maxs) {
    const bodies::Bounds bounds = attachments::boundsOf(points);
    if (glm::any(glm::greaterThan(bounds.mins, maxs)) ||
        glm::any(glm::lessThan(bounds.maxs, mins))) {
        return 0;
    }
    int count = 0;
    std::size_t first = 0;
    for (const ModelMesh &mesh : model.meshes) {
        for (std::size_t corner = 0; corner < mesh.indices.size(); corner += 3) {
            const std::array<glm::vec3, 3> corners{points[first + mesh.indices[corner]],
                                                   points[first + mesh.indices[corner + 1]],
                                                   points[first + mesh.indices[corner + 2]]};
            count += isCrossing(corners, mins, maxs) ? 1 : 0;
        }
        first += mesh.vertices.size();
    }
    return count;
}

} // namespace

// Criterion A3 (PLAN 10, "Size"), and the worry "one that covers the head box so that a head shot
// hits a part".
TEST_CASE("attachment size: every attachment is inside the grown hit boxes and outside the head "
          "box in the clips at rest (table: every character standing and crouched)") {
    const glm::vec3 margin(kBodyMargin);
    for (const attachments::Look &look : attachments::all()) {
        CAPTURE(look.name);
        const Model &body = bodies::models()[attachments::bodyOf(look.row)];
        for (const bodies::StateRow &row : bodies::kStates) {
            if (!isAtRest(row)) {
                continue;
            }
            CAPTURE(row.name);
            const HitVolumes boxes = hitVolumes(row.isCrouched);
            for (int step = 0; step < kSteps; ++step) {
                CAPTURE(step);
                const BoneMatrices bones = bonesIn(body, row.state, step);
                for (const Attachment &item : attachmentsOf(look.row)) {
                    CAPTURE(item.modelFile);
                    CAPTURE(item.bone);
                    const std::vector<glm::vec3> points = attachments::placed(item, body, bones);
                    const bodies::Bounds bounds = attachments::boundsOf(points);
                    CAPTURE(scene::text(bounds.mins));
                    CAPTURE(scene::text(bounds.maxs));
                    int outside = 0;
                    for (const glm::vec3 point : points) {
                        const bool inBody = bodies::isInside(point, boxes.bodyMins - margin,
                                                             boxes.bodyMaxs + margin);
                        const bool inHead = bodies::isInside(point, boxes.headMins - margin,
                                                             boxes.headMaxs + margin);
                        outside += inBody || inHead ? 0 : 1;
                    }
                    CHECK(outside == 0);
                    CHECK(trianglesIn(attachments::modelOf(item.modelFile), points, boxes.headMins,
                                      boxes.headMaxs) == 0);
                }
            }
        }
    }
}

// Criterion R5 (night choice 4). In the game the arms hold a gun, and that moves the shoulders.
TEST_CASE("attachment size: with the arms of the hold pose no attachment is inside the head box "
          "(table: every character standing and crouched)") {
    constexpr int kSlot = 3;
    for (const attachments::Look &look : attachments::all()) {
        CAPTURE(look.name);
        const Body &body = bodies::all()[attachments::bodyOf(look.row)];
        for (const bodies::StateRow &row : bodies::kStates) {
            if (!isAtRest(row)) {
                continue;
            }
            CAPTURE(row.name);
            const HitVolumes boxes = hitVolumes(row.isCrouched);
            WorldState state = bodies::tenPlayers();
            bodies::setState(scene::playerOf(state, kSlot), row);
            BodyMotions motions;
            const auto ticks = static_cast<int>(
                rig::clipOf(body.model, clipRow(row.state).clip).seconds / kTickSeconds);
            REQUIRE(ticks > 0);
            for (int tick = 0; tick <= ticks; ++tick) {
                tickBodies(motions, body, state);
                if (tick % 10 != 0) {
                    continue;
                }
                CAPTURE(tick);
                const BoneMatrices bones = playerBones(body, motions, state, kSlot, 1.0f);
                for (const Attachment &item : attachmentsOf(look.row)) {
                    CAPTURE(item.modelFile);
                    CAPTURE(item.bone);
                    CHECK(trianglesIn(attachments::modelOf(item.modelFile),
                                      attachments::placed(item, body.model, bones), boxes.headMins,
                                      boxes.headMaxs) == 0);
                }
            }
        }
    }
}

// The worry "an attachment on the wrong bone". On a wrong bone a part leaves the body when the
// player crouches. The arms hold a gun, so a hand beside a leg does not count as the body. The
// limit is not in PLAN: no part of the trial is more than 2.1 units away.
TEST_CASE("attachment size: every attachment stays close to the body (table: every character "
          "standing and crouched)") {
    constexpr float kGap = 3.0f;
    constexpr int kSlot = 3;
    for (const bodies::StateRow &row : bodies::kStates) {
        if (!isAtRest(row)) {
            continue;
        }
        CAPTURE(row.name);
        WorldState state = bodies::tenPlayers();
        bodies::setState(scene::playerOf(state, kSlot), row);
        for (const attachments::Look &look : attachments::all()) {
            CAPTURE(look.name);
            const Body &body = bodies::all()[attachments::bodyOf(look.row)];
            BodyMotions motions;
            tickBodies(motions, body, state);
            const BoneMatrices bones = playerBones(body, motions, state, kSlot, 1.0f);
            const std::vector<glm::vec3> skin = rig::skinnedPoints(body.model, bones);
            for (const Attachment &item : attachmentsOf(look.row)) {
                CAPTURE(item.modelFile);
                CAPTURE(item.bone);
                const std::vector<glm::vec3> points = attachments::placed(item, body.model, bones);
                const bodies::Bounds bounds = attachments::boundsOf(points);
                std::vector<glm::vec3> close; // the only ones that can be close enough
                for (const glm::vec3 other : skin) {
                    if (bodies::isInside(other, bounds.mins - kGap, bounds.maxs + kGap)) {
                        close.push_back(other);
                    }
                }
                const bool touches = std::ranges::any_of(points, [&](glm::vec3 point) {
                    return std::ranges::any_of(close, [&](glm::vec3 other) {
                        return glm::distance(point, other) <= kGap;
                    });
                });
                CHECK(touches);
            }
        }
    }
}
