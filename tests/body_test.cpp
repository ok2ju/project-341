#include "render/body.h"

#include "acceptance/T51-skinned-characters/bodies.h"

#include <doctest/doctest.h>

using namespace p341;

// The rule for the motion of a body that the acceptance tests of T51 do not reach.

// The first frame of a match can come before its first tick.
TEST_CASE("body: a frame before the first tick shows the pose that the first tick starts from") {
    const Body &body = bodies::all().front();
    for (const bodies::StateRow &row : bodies::kStates) {
        CAPTURE(row.name);
        WorldState state = bodies::tenPlayers();
        for (PlayerState &player : state.players) {
            bodies::setState(player, row);
        }
        BodyMotions motions;
        tickBodies(motions, body, state);
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            const BoneMatrices start = playerBones(body, motions, state, slot, 0.0f);
            for (const float alpha : {0.0f, 0.5f, 1.0f}) {
                CAPTURE(alpha);
                const BoneMatrices early = playerBones(body, BodyMotions{}, state, slot, alpha);
                CHECK(bodies::isSame(body.model, early, start));
            }
        }
    }
}
