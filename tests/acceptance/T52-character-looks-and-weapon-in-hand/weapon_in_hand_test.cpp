#include "attachments.h"

#include "render/file.h"
#include "sim/weapon.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

// The place of the node `name` of a weapon model.
glm::vec3 nodeOf(const Model &model, std::string_view name) {
    CAPTURE(name);
    const ModelNode *node = findNode(model, name);
    REQUIRE(node != nullptr);
    return glm::vec3(node->transform[3]);
}

// The weapon keeps its size and is not mirrored.
void checkRigid(const glm::mat4 &transform) {
    const glm::mat3 axes(transform);
    for (int axis = 0; axis < 3; ++axis) {
        CAPTURE(axis);
        CHECK_NEAR(glm::length(axes[axis]), 1.0f);
    }
    CHECK_NEAR(glm::determinant(axes), 1.0f);
}

} // namespace

// Criterion A4. The clip `wave` of T51 turns the bone `tip` around +Y of the world: by 0 degrees at
// 0 seconds, by 90 at 0.5 and back to 45 at 1.25. A positive turn around +Y lowers what points
// along +X. From 0.5 seconds on, the bone has the scale 2.
TEST_CASE("weapon in hand: the grip lies on the bone of the hand and the weapon turns with it "
          "(table: 2 poses of the fixture skeleton and 2 with no turn)") {
    const Model model = gltf::goodModel(gltf::write("t52_a4.gltf", rig::textOf(rig::wave())));
    const auto boneAt = [&](float seconds) {
        const Pose pose = clipPose(model, rig::clipOf(model, "wave"), seconds);
        return bonesToModel(model, pose).bones[rig::boneOf(model, "tip")];
    };
    const float half = std::sqrt(0.5f);
    const glm::vec3 grip{3.0f, -1.0f, 2.0f};
    struct Row {
        std::string_view name;
        float heldSeconds;
        float seconds;
        glm::vec3 place;  // of the bone
        glm::vec3 barrel; // +X of the weapon
        glm::vec3 top;    // +Z of the weapon
    };
    const Row rows[] = {
        {"45 degrees down", 0.0f, 0.25f, {2, 0, 15}, {half, 0, -half}, {half, 0, half}},
        {"45 degrees up", 0.5f, 1.25f, {2, 0, 15}, {half, 0, half}, {-half, 0, half}},
        {"the hold pose", 0.0f, 0.0f, {0, 0, 15}, {1, 0, 0}, {0, 0, 1}},
        {"the hold pose with a scale", 0.5f, 0.5f, {4, 0, 15}, {1, 0, 0}, {0, 0, 1}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const glm::mat4 hand = boneAt(row.seconds);
        REQUIRE(scene::isNear(glm::vec3(hand[3]), row.place));
        const glm::mat4 weapon = weaponInHand(hand, boneAt(row.heldSeconds), grip);
        CHECK_NEAR(rig::moved(weapon, grip), row.place);
        CHECK_NEAR(glm::vec3(weapon[0]), row.barrel);
        CHECK_NEAR(glm::vec3(weapon[1]), glm::vec3(0.0f, 1.0f, 0.0f));
        CHECK_NEAR(glm::vec3(weapon[2]), row.top);
        checkRigid(weapon);
    }
}

// Criterion R4 (PLAN 10, "Hold" and "Weapon in hand"), and the worries "a gun that points
// backwards, upside down or away from the view" and "a grip that is not on the hand in some state".
TEST_CASE("weapon in hand: every gun is in the right hand and points where the player looks with "
          "its top up (every weapon with 8 states and 3 pitches)") {
    constexpr int kSlot = 3;
    const WeaponModels weapons = loadWeaponModels(attachments::kFolder);
    REQUIRE(weapons.ok);
    REQUIRE(weapons.models.size() == weaponTable().size());
    for (const Body &body : bodies::all()) {
        CHECK(body.hand == findBone(body.model, "hand_r"));
        for (const bodies::StateRow &row : bodies::kStates) {
            CAPTURE(row.name);
            for (const float pitch : {-60.0f, 0.0f, 60.0f}) {
                CAPTURE(pitch);
                WorldState state = bodies::tenPlayers();
                PlayerState &player = scene::playerOf(state, kSlot);
                player.yaw = -40.0f; // the yaw turns the whole model and not its bones
                player.pitch = pitch;
                bodies::setState(player, row);
                BodyMotions motions;
                for (int tick = 0; tick < 40; ++tick) { // the chest turns in the meantime
                    tickBodies(motions, body, state);
                }
                const BoneMatrices bones = playerBones(body, motions, state, kSlot, 1.0f);
                const glm::vec3 hand = bodies::placeOf(body.model, bones, "hand_r");
                const glm::vec3 view = scene::forwardOf(0.0f, pitch);
                for (std::size_t weapon = 0; weapon < weapons.models.size(); ++weapon) {
                    CAPTURE(weapon);
                    const glm::vec3 grip = nodeOf(weapons.models[weapon], "grip");
                    const glm::vec3 muzzle = nodeOf(weapons.models[weapon], "muzzle");
                    const glm::mat4 place = weaponInHand(
                        bones.bones[static_cast<std::size_t>(body.hand)], body.heldHand, grip);
                    CHECK(glm::distance(rig::moved(place, grip), hand) <= bodies::kUnits);
                    CHECK(rig::angleBetween(glm::mat3(place), bodies::raised(pitch)) <=
                          bodies::kDegrees);
                    CHECK(glm::dot(rig::moved(place, muzzle) - hand, view) > 0.0f);
                    checkRigid(place);
                }
            }
        }
    }
}

// Criterion R7, and the worry "a missing bone that crashes the start".
TEST_CASE("loadBody: a body with no right hand is refused with the name of the bone and the path") {
    const std::optional<std::string> good = readFile(bodies::pathOf(bodyFiles().front()));
    REQUIRE(good.has_value());
    // A new name of the same length keeps the sizes in the .glb file right.
    const std::string path =
        gltf::write("t52_r7.glb",
                    gltf::replaced(good.value_or(""), R"("name":"hand_r")", R"("name":"hand_#")"));
    REQUIRE(loadModel(path).ok);
    const BodyResult result = loadBody(path);
    CHECK_FALSE(result.ok);
    CAPTURE(result.message);
    CHECK(result.message.find("hand_r") != std::string::npos);
    CHECK(result.message.find(path) != std::string::npos);
}
