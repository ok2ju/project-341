#include "bodies.h"

#include "render/file.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

// The bones of `model` in its clip `name`, with no hold pose and no pitch.
BoneMatrices bonesIn(const Model &model, std::string_view name, float share) {
    const ModelClip &clip = rig::clipOf(model, name);
    return bonesToModel(model, clipPose(model, clip, share * clip.seconds));
}

constexpr int kSteps = 24; // the places in a clip that a test looks at

float stepShare(int step) { return static_cast<float>(step) / static_cast<float>(kSteps); }

std::size_t vertexCount(const Model &model) {
    std::size_t count = 0;
    for (const ModelMesh &mesh : model.meshes) {
        count += mesh.vertices.size();
    }
    return count;
}

} // namespace

// Criterion A7.
TEST_CASE("body file: it has at most kMaxBones bones and the weights of each vertex add up to 1 on "
          "bones that exist (every body model)") {
    for (const Model &model : bodies::models()) {
        CHECK(!model.bones.empty());
        CHECK(model.bones.size() <= static_cast<std::size_t>(kMaxBones));
        int bad = 0;
        for (const ModelMesh &mesh : model.meshes) {
            for (const ModelVertex &vertex : mesh.vertices) {
                const glm::vec4 weights = vertex.weights;
                bool isGood = scene::isNear(weights.x + weights.y + weights.z + weights.w, 1.0f);
                for (int part = 0; part < 4; ++part) {
                    isGood =
                        isGood && weights[part] >= 0.0f && vertex.bones[part] < model.bones.size();
                }
                bad += isGood ? 0 : 1;
            }
        }
        CHECK(bad == 0);
        CHECK(vertexCount(model) > 0U);
    }
}

// Criterion A8 (PLAN 10, "Characters").
TEST_CASE("body file: the team material covers its share of the surface (every body model)") {
    for (const Model &model : bodies::models()) {
        float team = 0.0f;
        float whole = 0.0f;
        for (const ModelMesh &mesh : model.meshes) {
            const std::string &material =
                model.materials.at(static_cast<std::size_t>(mesh.material)).name;
            for (std::size_t corner = 0; corner < mesh.indices.size(); corner += 3) {
                const glm::vec3 a = mesh.vertices[mesh.indices[corner]].position;
                const glm::vec3 b = mesh.vertices[mesh.indices[corner + 1]].position;
                const glm::vec3 c = mesh.vertices[mesh.indices[corner + 2]].position;
                const float area = glm::length(glm::cross(b - a, c - a)) * 0.5f;
                whole += area;
                team += material == kTeamMaterial ? area : 0.0f;
            }
        }
        REQUIRE(whole > 0.0f);
        CHECK(team / whole >= kTeamShare);
    }
}

// Criterion A9 (PLAN 10, "Size"), and the worries "a head that is not where the head box is" and
// "a model that lies on its side".
TEST_CASE("body file: the body is inside the hit boxes with their margin and its head is on the "
          "head box (every body model standing and crouched)") {
    struct Row {
        BodyState state;
        bool isCrouched;
    };
    for (const Model &model : bodies::models()) {
        const std::vector<ModelVertex> head = bodies::verticesOf(model, kHeadBone);
        for (const Row row : {Row{BodyState::Idle, false}, Row{BodyState::CrouchIdle, true}}) {
            CAPTURE(bodies::nameOf(row.state));
            const HitVolumes boxes = hitVolumes(row.isCrouched);
            const glm::vec3 margin(kBodyMargin);
            const glm::vec3 headCentre = (boxes.headMins + boxes.headMaxs) * 0.5f;
            for (int step = 0; step < kSteps; ++step) {
                CAPTURE(step);
                const BoneMatrices bones = bonesIn(model, clipRow(row.state).clip, stepShare(step));
                int outside = 0;
                bodies::Bounds whole;
                for (const glm::vec3 point : rig::skinnedPoints(model, bones)) {
                    whole.add(point);
                    const bool inBody =
                        bodies::isInside(point, boxes.bodyMins - margin, boxes.bodyMaxs + margin);
                    const bool inHead =
                        bodies::isInside(point, boxes.headMins - margin, boxes.headMaxs + margin);
                    outside += inBody || inHead ? 0 : 1;
                }
                CAPTURE(scene::text(whole.mins));
                CAPTURE(scene::text(whole.maxs));
                CHECK(outside == 0);

                const bodies::Bounds bounds = bodies::boundsOf(head, skinMatrices(model, bones));
                CAPTURE(scene::text(bounds.centre()));
                CHECK(bodies::isInside(headCentre, bounds.mins, bounds.maxs));
                CHECK(glm::distance(bounds.centre(), headCentre) <= kHeadMargin);
            }
        }
    }
}

// Criterion A10.
TEST_CASE("body file: every state and the hold pose have a clip of their own (every body model "
          "with 8 states)") {
    for (const Model &model : bodies::models()) {
        std::vector<std::string_view> names{kHoldClip};
        CHECK(!rig::clipOf(model, kHoldClip).tracks.empty());
        for (const bodies::StateRow &row : bodies::kStates) {
            CAPTURE(row.name);
            const std::string_view name = clipRow(row.state).clip;
            CAPTURE(name);
            CHECK(rig::clipOf(model, name).seconds > 0.0f);
            CHECK(!rig::clipOf(model, name).tracks.empty());
            CHECK(std::ranges::find(names, name) == names.end());
            names.push_back(name);
        }
    }
}

// Criterion R8 (decision 675).
TEST_CASE("body file: the clip of a run to the back is that of a run to the front in reverse "
          "(every body model)") {
    const std::string_view front = clipRow(BodyState::RunForward).clip;
    const std::string_view back = clipRow(BodyState::RunBack).clip;
    for (const Model &model : bodies::models()) {
        REQUIRE(scene::isNear(rig::clipOf(model, front).seconds, rig::clipOf(model, back).seconds));
        for (int step = 1; step < kSteps; ++step) {
            CAPTURE(step);
            const bodies::Difference difference =
                bodies::differenceOf(model, bonesIn(model, back, stepShare(step)),
                                     bonesIn(model, front, 1.0f - stepShare(step)));
            CHECK(difference.units <= bodies::kUnits);
            CHECK(difference.degrees <= bodies::kDegrees);
        }
    }
}

// The worry "a pose that jumps at the end of a clip". The clips of the library close with a gap of
// up to 0.2 units and 0.8 degrees, which nobody sees.
TEST_CASE("body file: the end of each clip meets its start (every body model with 8 states)") {
    for (const Model &model : bodies::models()) {
        for (const bodies::StateRow &row : bodies::kStates) {
            CAPTURE(row.name);
            const std::string_view name = clipRow(row.state).clip;
            const bodies::Difference difference = bodies::differenceOf(
                model, bonesIn(model, name, 0.0f), bonesIn(model, name, 0.99999f));
            CHECK(difference.units <= 0.5f);
            CHECK(difference.degrees <= 2.0f);
        }
    }
}

// The worry "a model that lies on its side or faces backwards or is mirrored or has limbs pulled
// to the origin".
TEST_CASE("body file: the body stands upright and looks along +X and is not mirrored and no limb "
          "is torn off (every body model with 8 states)") {
    for (const Model &model : bodies::models()) {
        // The front side of a triangle is the side that its normals look to.
        int triangles = 0;
        int turned = 0;
        for (const ModelMesh &mesh : model.meshes) {
            for (std::size_t corner = 0; corner < mesh.indices.size(); corner += 3) {
                const ModelVertex &a = mesh.vertices[mesh.indices[corner]];
                const ModelVertex &b = mesh.vertices[mesh.indices[corner + 1]];
                const ModelVertex &c = mesh.vertices[mesh.indices[corner + 2]];
                const glm::vec3 front =
                    glm::cross(b.position - a.position, c.position - a.position);
                ++triangles;
                turned += glm::dot(front, a.normal + b.normal + c.normal) < 0.0f ? 1 : 0;
            }
        }
        CHECK(turned * 100 <= triangles);

        const std::vector<ModelVertex> leftToes = bodies::verticesOf(model, "ball_l");
        const std::vector<ModelVertex> rightToes = bodies::verticesOf(model, "ball_r");
        const std::vector<ModelVertex> leftHand = bodies::verticesOf(model, "hand_l");
        const std::vector<ModelVertex> rightHand = bodies::verticesOf(model, "hand_r");
        for (const bodies::StateRow &row : bodies::kStates) {
            CAPTURE(row.name);
            for (int step = 0; step < kSteps; step += 6) {
                CAPTURE(step);
                const BoneMatrices bones = bonesIn(model, clipRow(row.state).clip, stepShare(step));
                const BoneMatrices skin = skinMatrices(model, bones);
                const glm::vec3 head = bodies::placeOf(model, bones, kHeadBone);
                CHECK(head.z > bodies::placeOf(model, bones, "spine_03").z);
                CHECK(bodies::placeOf(model, bones, "spine_03").z >
                      bodies::placeOf(model, bones, "ball_l").z);
                CHECK(bodies::placeOf(model, bones, "upperarm_l").y >
                      bodies::placeOf(model, bones, "upperarm_r").y);
                // The vertices of a hand are at its bone.
                CHECK(glm::distance(bodies::boundsOf(leftHand, skin).centre(),
                                    bodies::placeOf(model, bones, "hand_l")) <= 4.0f);
                CHECK(glm::distance(bodies::boundsOf(rightHand, skin).centre(),
                                    bodies::placeOf(model, bones, "hand_r")) <= 4.0f);
                if (row.state == BodyState::Idle) {
                    const glm::vec3 left = bodies::placeOf(model, bones, "ball_l");
                    const glm::vec3 right = bodies::placeOf(model, bones, "ball_r");
                    CHECK(left.y > right.y);
                    CHECK(bodies::boundsOf(leftToes, skin).centre().x > left.x);
                    CHECK(bodies::boundsOf(rightToes, skin).centre().x > right.x);
                }

                // No edge of a triangle gets much longer than in the bind pose.
                const std::vector<glm::vec3> points = rig::skinnedPoints(model, bones);
                float stretch = 0.0f;
                std::size_t first = 0;
                for (const ModelMesh &mesh : model.meshes) {
                    for (std::size_t corner = 0; corner < mesh.indices.size(); ++corner) {
                        const std::size_t next = corner % 3 == 2 ? corner - 2 : corner + 1;
                        const std::size_t a = mesh.indices[corner];
                        const std::size_t b = mesh.indices[next];
                        stretch =
                            std::max(stretch, glm::distance(points[first + a], points[first + b]) -
                                                  glm::distance(mesh.vertices[a].position,
                                                                mesh.vertices[b].position));
                    }
                    first += mesh.vertices.size();
                }
                CHECK(stretch <= 3.0f);
            }
        }
    }
}

// Criterion R3.
TEST_CASE("loadBody: every body model of the game loads and a file with no skeleton or with one "
          "clip or bone missing is refused with the path (table: 12 missing names)") {
    REQUIRE(!bodyFiles().empty());
    for (const std::string_view file : bodyFiles()) {
        CAPTURE(file);
        const Body body = bodies::goodBody(file);
        REQUIRE(body.model.bones.size() == bodies::models().front().bones.size());
        for (const bodies::StateRow &row : bodies::kStates) {
            CAPTURE(row.name);
            CHECK(body.clips[static_cast<std::size_t>(row.state)] ==
                  findClip(body.model, clipRow(row.state).clip));
        }
        const BoneMatrices hold = bonesIn(body.model, kHoldClip, 0.0f);
        CHECK(bodies::isSame(body.model, bonesToModel(body.model, body.hold), hold));
    }

    const auto checkRefused = [](const std::string &path) {
        const BodyResult result = loadBody(path);
        CHECK_FALSE(result.ok);
        CAPTURE(result.message);
        CHECK(result.message.find(path) != std::string::npos);
    };
    const std::string missing = gltf::pathOf("t51_r3_missing.glb");
    REQUIRE_FALSE(std::filesystem::exists(missing));
    checkRefused(missing);

    const std::string gun = bodies::pathOf("weapon_base.glb");
    REQUIRE(loadModel(gun).ok); // a good model with no skeleton
    checkRefused(gun);

    // The body of the game with one wrong name. A new name of the same length keeps the sizes in
    // the .glb file right.
    std::vector<std::string> names{std::string(kHoldClip), "spine_03", "upperarm_l", "upperarm_r"};
    for (const bodies::StateRow &row : bodies::kStates) {
        names.emplace_back(clipRow(row.state).clip);
    }
    const std::optional<std::string> good = readFile(bodies::pathOf(bodyFiles().front()));
    REQUIRE(good.has_value());
    for (const std::string &name : names) {
        CAPTURE(name);
        std::string other = name;
        other.back() = '#';
        const std::string path = gltf::write(
            "t51_r3_row.glb", gltf::replaced(good.value_or(""), std::format(R"("name":"{}")", name),
                                             std::format(R"("name":"{}")", other)));
        REQUIRE(loadModel(path).ok);
        checkRefused(path);
    }
}
