#include "bodies.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstddef>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

constexpr int kSlot = 3;

// A player in one state, after its first tick and with no blend.
struct Posed {
    WorldState state = bodies::tenPlayers();
    BodyMotions motions;

    Posed(const Body &body, const bodies::StateRow &row, float pitch) {
        PlayerState &player = scene::playerOf(state, kSlot);
        player.yaw = -40.0f; // the yaw turns the whole model and not its bones
        player.pitch = pitch;
        bodies::setState(player, row);
        tick(body);
    }
    void tick(const Body &body) { tickBodies(motions, body, state); }
    BoneMatrices bones(const Body &body) const {
        return playerBones(body, motions, state, kSlot, 1.0f);
    }
};

const bodies::StateRow &kIdle = bodies::kStates[0];

} // namespace

// Criterion R9 (decision 676), and the worry "a model that is mirrored or faces backwards".
TEST_CASE("hold: a standing player holds a gun in front of the chest with the left hand in front "
          "of the right (every body model)") {
    for (const Body &body : bodies::all()) {
        const BoneMatrices bones = Posed(body, kIdle, 0.0f).bones(body);
        const glm::vec3 chest = bodies::placeOf(body.model, bones, "spine_03");
        const glm::vec3 left = bodies::placeOf(body.model, bones, "hand_l");
        const glm::vec3 right = bodies::placeOf(body.model, bones, "hand_r");
        CAPTURE(scene::text(chest));
        CAPTURE(scene::text(left));
        CAPTURE(scene::text(right));
        CHECK(left.x > chest.x);
        CHECK(right.x > chest.x);
        CHECK(left.x >= right.x + 4.0f);
        CHECK(std::abs(left.z - right.z) <= 3.0f);
        CHECK(left.y > right.y);
    }
}

// Criterion R10 (PLAN 10, "Hold"), and the worry "a gun arm that does not point where the player
// looks". At pitch 0 the hands have the turn of the hold pose.
TEST_CASE("hold: both hands follow the pitch of the view in every state (every body model with 8 "
          "states and 4 pitches)") {
    for (const Body &body : bodies::all()) {
        const BoneMatrices hold = bonesToModel(body.model, body.hold);
        for (const bodies::StateRow &row : bodies::kStates) {
            CAPTURE(row.name);
            float lastHeight = -1e9f;
            for (const float pitch : {-60.0f, 0.0f, 30.0f, 60.0f}) { // from low to high
                CAPTURE(pitch);
                Posed player(body, row, pitch);
                for (int tick = 0; tick < 40; ++tick) { // the chest turns in the meantime
                    player.tick(body);
                }
                REQUIRE(player.motions.players[kSlot].state == row.state);
                const BoneMatrices bones = player.bones(body);
                for (const std::string_view hand : {"hand_l", "hand_r"}) {
                    CAPTURE(hand);
                    const glm::mat3 expected =
                        bodies::raised(pitch) * bodies::turnOf(body.model, hold, hand);
                    CHECK(rig::angleBetween(bodies::turnOf(body.model, bones, hand), expected) <=
                          bodies::kDegrees);
                }
                const float height = bodies::placeOf(body.model, bones, "hand_r").z;
                CHECK(height > lastHeight);
                lastHeight = height;
            }
        }
    }
}

// Criterion R11 (PLAN 10, "Hold").
TEST_CASE("hold: the spine turns by kSpineShare of the pitch and the legs stay (every body model "
          "with 3 pitches)") {
    for (const Body &body : bodies::all()) {
        const BoneMatrices level = Posed(body, kIdle, 0.0f).bones(body);
        for (const float pitch : {-60.0f, 30.0f, 60.0f}) {
            CAPTURE(pitch);
            const BoneMatrices bones = Posed(body, kIdle, pitch).bones(body);
            const glm::mat3 expected =
                bodies::raised(kSpineShare * pitch) * bodies::turnOf(body.model, level, "spine_03");
            CHECK(rig::angleBetween(bodies::turnOf(body.model, bones, "spine_03"), expected) <=
                  bodies::kDegrees);
            for (const std::string_view foot : {"ball_l", "ball_r"}) {
                CAPTURE(foot);
                CHECK(glm::distance(bodies::placeOf(body.model, bones, foot),
                                    bodies::placeOf(body.model, level, foot)) <= bodies::kUnits);
                CHECK(rig::angleBetween(bodies::turnOf(body.model, bones, foot),
                                        bodies::turnOf(body.model, level, foot)) <=
                      bodies::kDegrees);
            }
        }
    }
}

// Criterion R12 (the note of the ticket on hitVolumes), and the worry "a head that is not where
// the head box is".
TEST_CASE("hold: the centre of the head stays inside the head box in every state over its whole "
          "clip (every body model with 8 states and 3 pitches)") {
    for (const Body &body : bodies::all()) {
        const std::vector<ModelVertex> head = bodies::verticesOf(body.model, kHeadBone);
        for (const bodies::StateRow &row : bodies::kStates) {
            CAPTURE(row.name);
            const HitVolumes boxes = hitVolumes(row.isCrouched);
            const auto ticks = static_cast<int>(
                rig::clipOf(body.model, clipRow(row.state).clip).seconds / kTickSeconds);
            for (const float pitch : {-30.0f, 0.0f, 30.0f}) {
                CAPTURE(pitch);
                Posed player(body, row, pitch);
                for (int tick = 0; tick <= ticks; ++tick) {
                    player.tick(body);
                    if (tick % 5 != 0) {
                        continue;
                    }
                    CAPTURE(tick);
                    const glm::vec3 centre =
                        bodies::boundsOf(head, skinMatrices(body.model, player.bones(body)))
                            .centre();
                    CAPTURE(scene::text(centre));
                    CHECK(bodies::isInside(centre, boxes.headMins, boxes.headMaxs));
                }
            }
        }
    }
}
