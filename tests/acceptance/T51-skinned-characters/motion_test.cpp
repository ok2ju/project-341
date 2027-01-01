#include "bodies.h"

#include "render/models.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

using namespace p341;

namespace {

constexpr int kSlot = 0;

// Clip rates between 1 and the two limits.
constexpr float kFastRate = (1.0f + kMaxClipRate) * 0.5f;
constexpr float kSlowRate = (1.0f + kMinClipRate) * 0.5f;

// One part of a run of ticks. The speed goes evenly from `fromSpeed` to `toSpeed`.
struct Leg {
    int ticks;
    BodyState state;
    float fromSpeed;
    float toSpeed;
};

const bodies::StateRow &rowOf(BodyState state) {
    return bodies::kStates.at(static_cast<std::size_t>(state));
}

// The states of a run of ticks, one after each tick, for the player of kSlot. All others stand.
std::vector<WorldState> runOf(const std::vector<Leg> &legs) {
    std::vector<WorldState> states;
    for (const Leg &leg : legs) {
        const bodies::StateRow &row = rowOf(leg.state);
        for (int tick = 0; tick < leg.ticks; ++tick) {
            WorldState state = bodies::tenPlayers();
            state.tick = states.size() + 1;
            PlayerState &player = scene::playerOf(state, kSlot);
            player.yaw = 130.0f;
            player.pitch = 20.0f;
            player.crouched = row.isCrouched;
            player.grounded = leg.state != BodyState::Air;
            const float share = static_cast<float>(tick) / static_cast<float>(leg.ticks);
            player.velocity = bodies::velocityOf(player.yaw, row.direction,
                                                 glm::mix(leg.fromSpeed, leg.toSpeed, share));
            states.push_back(state);
        }
    }
    return states;
}

// Every state, with changes in the middle of a blend, a growing speed and a run of several clips.
std::vector<WorldState> longRun() {
    return runOf({{10, BodyState::Idle, 0, 0},
                  {40, BodyState::RunForward, kIdleSpeed, 320},
                  {5, BodyState::RunLeft, 320, 320},
                  {4, BodyState::RunBack, 320, 320},
                  {3, BodyState::RunRight, 320, 320},
                  {20, BodyState::Air, 320, 300},
                  {20, BodyState::CrouchMove, 80, 80},
                  {7, BodyState::CrouchIdle, 0, 0},
                  {20, BodyState::Idle, 0, 0},
                  {300, BodyState::RunForward, 320, 200}});
}

const PlayerMotion &motionOf(const BodyMotions &motions, int slot) {
    return motions.players.at(static_cast<std::size_t>(slot));
}

// The ticks after which a blend is over, also for alpha 0, which shows the tick before.
int blendTicks() { return static_cast<int>(std::ceil(kBlendSeconds / kTickSeconds)) + 1; }

// What a blend starts from has a part in the bones of the player of kSlot.
bool dependsOnFrom(const Body &body, const BodyMotions &motions, const WorldState &state,
                   float alpha) {
    BodyMotions other = motions;
    Pose &from = other.players[static_cast<std::size_t>(kSlot)].from;
    for (std::size_t bone = 0; bone < body.model.bones.size(); ++bone) {
        from.bones[bone] = {.pos = {0.0f, 50.0f, 0.0f}, .turn = {0.0f, 1.0f, 0.0f, 0.0f}};
    }
    return !bodies::isSame(body.model, playerBones(body, motions, state, kSlot, alpha),
                           playerBones(body, other, state, kSlot, alpha));
}

} // namespace

// Criterion A3 (PLAN 10, "States"), and the worry "feet that run in another direction".
TEST_CASE("body state: the angle to the view picks the direction of a run (table: 16 directions "
          "with 3 yaws and 2 speeds)") {
    struct Row {
        float direction; // degrees to the left of the view
        BodyState state;
    };
    const Row rows[] = {
        {0.0f, BodyState::RunForward},   {44.0f, BodyState::RunForward},
        {-44.0f, BodyState::RunForward}, {46.0f, BodyState::RunLeft},
        {90.0f, BodyState::RunLeft},     {134.0f, BodyState::RunLeft},
        {136.0f, BodyState::RunBack},    {180.0f, BodyState::RunBack},
        {-136.0f, BodyState::RunBack},   {-46.0f, BodyState::RunRight},
        {-90.0f, BodyState::RunRight},   {-134.0f, BodyState::RunRight},
        {45.0f, BodyState::RunForward},  {-45.0f, BodyState::RunForward}, // exact diagonals
        {135.0f, BodyState::RunBack},    {-135.0f, BodyState::RunBack},
    };
    for (const float yaw : {0.0f, 130.0f, -170.0f}) {
        CAPTURE(yaw);
        for (const float speed : {kIdleSpeed + 0.1f, 320.0f}) {
            CAPTURE(speed);
            for (const Row &row : rows) {
                CAPTURE(row.direction);
                PlayerState player;
                player.grounded = true;
                player.yaw = yaw;
                player.velocity = bodies::velocityOf(yaw, row.direction, speed);
                CHECK(bodies::nameOf(bodyState(player, MatchPhase::Playing)) ==
                      bodies::nameOf(row.state));
                player.crouched = true;
                CHECK(bodies::nameOf(bodyState(player, MatchPhase::Playing)) ==
                      bodies::nameOf(BodyState::CrouchMove));
            }
        }
    }
}

// Criteria A3 and R5.
TEST_CASE("body state: the speed limit and the ground and the crouch and the end of the match "
          "decide (table: 7 velocities with 4 stances)") {
    struct Row {
        glm::vec3 velocity;
        bool moves;
    };
    const Row rows[] = {
        {{0.0f, 0.0f, 0.0f}, false},
        {{kIdleSpeed - 0.1f, 0.0f, 0.0f}, false},
        {{kIdleSpeed, 0.0f, 0.0f}, true},
        {{kIdleSpeed + 0.1f, 0.0f, 0.0f}, true},
        {{320.0f, 0.0f, 0.0f}, true},
        {{0.0f, 0.0f, 300.0f}, false},               // the vertical speed does not count
        {{kIdleSpeed - 0.1f, 0.0f, -300.0f}, false}, // on a ramp
    };
    for (const Row &row : rows) {
        CAPTURE(scene::text(row.velocity));
        PlayerState player;
        player.velocity = row.velocity;
        const auto shown = [&player](bool grounded, bool crouched, MatchPhase phase) {
            player.grounded = grounded;
            player.crouched = crouched;
            return bodies::nameOf(bodyState(player, phase));
        };
        for (const MatchPhase phase :
             {MatchPhase::Freeze, MatchPhase::Playing, MatchPhase::RoundEnd}) {
            CAPTURE(static_cast<int>(phase));
            CHECK(shown(true, false, phase) == (row.moves ? "RunForward" : "Idle"));
            CHECK(shown(true, true, phase) == (row.moves ? "CrouchMove" : "CrouchIdle"));
            CHECK(shown(false, false, phase) == "Air");
            CHECK(shown(false, true, phase) == "Air");
        }
        // The players stand still there, but they keep their velocity.
        CHECK(shown(true, false, MatchPhase::MatchEnd) == "Idle");
        CHECK(shown(true, true, MatchPhase::MatchEnd) == "CrouchIdle");
    }
}

// Criterion A4 (PLAN 10, "Time").
TEST_CASE("clip rate: it is the speed divided by the speed of the clip and stays between its "
          "limits (table: 8 speeds)") {
    const ClipRow moving{.clip = "moving", .speed = 100.0f};
    struct Row {
        float speed;
        float rate;
    };
    const Row rows[] = {
        {100.0f, 1.0f},
        {100.0f * kFastRate, kFastRate},
        {100.0f * kSlowRate, kSlowRate},
        {100.0f * kMinClipRate, kMinClipRate},
        {100.0f * kMaxClipRate, kMaxClipRate},
        {100.0f * kMinClipRate - 10.0f, kMinClipRate},
        {0.0f, kMinClipRate},
        {100.0f * kMaxClipRate + 10.0f, kMaxClipRate},
    };
    const ClipRow still{.clip = "still", .speed = 0.0f};
    for (const Row &row : rows) {
        CAPTURE(row.speed);
        CHECK_NEAR(clipRate(moving, row.speed), row.rate);
        CHECK(clipRate(still, row.speed) == 1.0f);
    }
    for (const bodies::StateRow &row : bodies::kStates) {
        CAPTURE(row.name);
        const ClipRow &clip = clipRow(row.state);
        const bool moves = row.state != BodyState::Idle && row.state != BodyState::Air &&
                           row.state != BodyState::CrouchIdle;
        CHECK((clip.speed > 0.0f) == moves);
        CHECK_NEAR(clipRate(clip, clip.speed), 1.0f);
    }
}

// Criterion A5 (PLAN 10, "Time").
TEST_CASE("blend: the share of the new pose grows evenly and turns go the shorter way (table: 6 "
          "times)") {
    struct Row {
        float seconds;
        float share;
    };
    for (const Row row :
         {Row{0.0f, 0.0f}, Row{kBlendSeconds * 0.25f, 0.25f}, Row{kBlendSeconds * 0.5f, 0.5f},
          Row{kBlendSeconds, 1.0f}, Row{kBlendSeconds * 1.5f, 1.0f}, Row{60.0f, 1.0f}}) {
        CAPTURE(row.seconds);
        CHECK_NEAR(blendShare(row.seconds), row.share);
    }

    const glm::vec3 axis{1.0f, 2.0f, -2.0f};
    Pose from;
    Pose to;
    from.bones[1] = {{2, 4, 6}, rig::turned(10.0f, axis), {1, 1, 1}};
    to.bones[1] = {{4, 0, 10}, -rig::turned(50.0f, axis), {3, 1, 2}}; // the same turn, negative
    const auto check = [&](float share, glm::vec3 pos, float degrees, glm::vec3 scale) {
        CAPTURE(share);
        const BonePlace place = blendPoses(from, to, share).bones[1];
        CHECK_NEAR(place.pos, pos);
        CHECK_NEAR(place.scale, scale);
        CHECK_NEAR(glm::length(place.turn), 1.0f);
        CHECK(rig::angleBetween(place.turn, rig::turned(degrees, axis)) <= 0.05f);
    };
    check(0.0f, {2, 4, 6}, 10.0f, {1, 1, 1});
    check(0.5f, {3, 2, 8}, 30.0f, {2, 1, 1.5f});
    check(1.0f, {4, 0, 10}, 50.0f, {3, 1, 2});
}

// Criterion A6 (PLAN 10: one seed and one tick give one picture).
TEST_CASE("motion: the same ticks and the same alpha give the same bones twice (a run with 8 "
          "states)") {
    const Body &body = bodies::all().front();
    const std::vector<WorldState> states = longRun();
    const auto play = [&] {
        BodyMotions motions;
        std::vector<BoneMatrices> shown;
        for (const WorldState &state : states) {
            tickBodies(motions, body, state);
            for (const float alpha : {0.0f, 0.3f, 1.0f}) {
                shown.push_back(playerBones(body, motions, state, kSlot, alpha));
            }
        }
        return shown;
    };
    const std::vector<BoneMatrices> first = play();
    const std::vector<BoneMatrices> second = play();
    REQUIRE(first.size() == states.size() * 3);
    REQUIRE(second.size() == first.size());
    int different = 0;
    for (std::size_t frame = 0; frame < first.size(); ++frame) {
        different += first[frame].bones == second[frame].bones ? 0 : 1;
    }
    CHECK(different == 0);
}

// Criterion R4, and the worry "a pose that jumps when the state changes or at the end of a clip".
TEST_CASE("motion: each tick starts with the pose that the last one ended with and no bone jumps "
          "within a tick (a run with 8 states)") {
    for (const Body &body : bodies::all()) {
        const std::vector<WorldState> states = longRun();
        // Room for a blend over 30 units and for a foot that moves at 250 units per second at the
        // clip rate 1. A bone that jumps to its new pose at once goes further.
        const float farthest = kTickSeconds * ((30.0f / kBlendSeconds) + (250.0f * kMaxClipRate));
        BodyMotions motions;
        BoneMatrices last;
        std::vector<std::string_view> seen;
        for (std::size_t tick = 0; tick < states.size(); ++tick) {
            CAPTURE(tick);
            const WorldState &state = states[tick];
            tickBodies(motions, body, state);
            const BodyState now = motionOf(motions, kSlot).state;
            CAPTURE(bodies::nameOf(now));
            REQUIRE(bodies::nameOf(now) ==
                    bodies::nameOf(bodyState(scene::playerOf(state, kSlot), state.phase)));
            if (seen.empty() || seen.back() != bodies::nameOf(now)) {
                seen.push_back(bodies::nameOf(now));
            }
            const BoneMatrices start = playerBones(body, motions, state, kSlot, 0.0f);
            const BoneMatrices end = playerBones(body, motions, state, kSlot, 1.0f);
            if (tick > 0) {
                const bodies::Difference jump = bodies::differenceOf(body.model, last, start);
                CHECK(jump.units <= bodies::kUnits);
                CHECK(jump.degrees <= bodies::kDegrees);
            }
            CHECK(bodies::differenceOf(body.model, start, end).units <= farthest);
            last = end;
        }
        CHECK(seen.size() == 10U);
    }
}

// Criteria A5 and R4. The hold pose and the pitch do not move the feet, so their place is that of
// the blended clips alone.
TEST_CASE("motion: a change of state blends evenly and after kBlendSeconds the old pose has no "
          "part any more (table: a change and a second change in its middle)") {
    for (const Body &body : bodies::all()) {
        const int whole = blendTicks();
        for (const int between : {whole + 5, 4}) {
            CAPTURE(between);
            BodyMotions motions;
            const std::vector<WorldState> states =
                runOf({{20, BodyState::CrouchIdle, 0, 0},
                       {between, BodyState::RunForward, 200, 200},
                       {whole + 5, BodyState::RunLeft, 200, 200}});
            for (std::size_t tick = 0; tick < states.size(); ++tick) {
                tickBodies(motions, body, states[tick]);
                const int since = static_cast<int>(tick) + 1 - 20 - between; // ticks
                if (since < 1) {
                    continue;
                }
                CAPTURE(since);
                const PlayerMotion &motion = motionOf(motions, kSlot);
                const ModelClip &clip = rig::clipOf(body.model, clipRow(BodyState::RunLeft).clip);
                const Pose now = clipPose(body.model, clip, motion.phase * clip.seconds);
                const float share =
                    blendShare(static_cast<float>(since) * kTickSeconds); // on this tick
                const BoneMatrices expected =
                    bonesToModel(body.model, blendPoses(motion.from, now, share));
                const BoneMatrices bones = playerBones(body, motions, states[tick], kSlot, 1.0f);
                for (const std::string_view foot : {"ball_l", "ball_r"}) {
                    CAPTURE(foot);
                    CHECK(glm::distance(bodies::placeOf(body.model, bones, foot),
                                        bodies::placeOf(body.model, expected, foot)) <=
                          bodies::kUnits);
                }
                if (since == 1 || since == whole / 2) {
                    CHECK(dependsOnFrom(body, motions, states[tick], 1.0f));
                }
                if (since >= whole) {
                    CHECK_FALSE(dependsOnFrom(body, motions, states[tick], 0.0f));
                    CHECK_FALSE(dependsOnFrom(body, motions, states[tick], 1.0f));
                }
            }
        }
    }
}

// Criterion R5.
TEST_CASE("motion: a player that is new or alive again starts in its state with no blend and the "
          "end of the match stops a run (every body model)") {
    for (const Body &body : bodies::all()) {
        BodyMotions motions;
        WorldState running = runOf({{1, BodyState::RunForward, 320, 320}}).front();
        const WorldState crouching = runOf({{1, BodyState::CrouchIdle, 0, 0}}).front();

        tickBodies(motions, body, running);
        CHECK(motionOf(motions, kSlot).isLiving);
        CHECK(bodies::nameOf(motionOf(motions, kSlot).state) == "RunForward");
        for (const float alpha : {0.0f, 0.5f, 1.0f}) {
            CHECK_FALSE(dependsOnFrom(body, motions, running, alpha));
        }

        for (int tick = 0; tick < 5; ++tick) {
            tickBodies(motions, body, running);
        }
        // It dies in the middle of a blend. The new life is in another state.
        tickBodies(motions, body, crouching);
        REQUIRE(dependsOnFrom(body, motions, crouching, 1.0f));
        WorldState dead = crouching;
        scene::playerOf(dead, kSlot).alive = false;
        tickBodies(motions, body, dead);
        CHECK_FALSE(motionOf(motions, kSlot).isLiving);
        tickBodies(motions, body, running);
        CHECK(motionOf(motions, kSlot).isLiving);
        CHECK(bodies::nameOf(motionOf(motions, kSlot).state) == "RunForward");
        for (const float alpha : {0.0f, 0.5f, 1.0f}) {
            CHECK_FALSE(dependsOnFrom(body, motions, running, alpha));
        }

        running.phase = MatchPhase::MatchEnd;
        tickBodies(motions, body, running);
        CHECK(bodies::nameOf(motionOf(motions, kSlot).state) == "Idle");
        scene::playerOf(running, kSlot).crouched = true;
        tickBodies(motions, body, running);
        CHECK(bodies::nameOf(motionOf(motions, kSlot).state) == "CrouchIdle");
    }
}

// Criterion R6 (PLAN 10, "Time", and decision 288).
TEST_CASE("motion: a clip plays as fast as the player runs and no two players of a team march in "
          "step (table: 5 states and speeds)") {
    struct Row {
        BodyState state;
        float speed;
        float rate;
    };
    const float run = clipRow(BodyState::RunForward).speed;
    const float crouch = clipRow(BodyState::CrouchMove).speed;
    const Row rows[] = {
        {BodyState::RunForward, run, 1.0f},
        {BodyState::RunForward, run * kFastRate, kFastRate},
        {BodyState::CrouchMove, crouch * (kMaxClipRate + 1.0f), kMaxClipRate},
        {BodyState::Idle, 0.0f, 1.0f},
        {BodyState::Air, 300.0f, 1.0f}, // the speed does not count for a clip that does not move
    };
    for (const Body &body : bodies::all()) {
        for (const Row &row : rows) {
            CAPTURE(bodies::nameOf(row.state));
            CAPTURE(row.rate);
            const float seconds = rig::clipOf(body.model, clipRow(row.state).clip).seconds;
            const WorldState state = runOf({{1, row.state, row.speed, row.speed}}).front();
            BodyMotions motions;
            tickBodies(motions, body, state);
            constexpr int kTicks = 200;
            float grown = 0.0f;
            for (int tick = 0; tick < kTicks; ++tick) {
                const float before = motionOf(motions, kSlot).phase;
                tickBodies(motions, body, state);
                const float step = motionOf(motions, kSlot).phase - before;
                grown += step - std::floor(step); // the phase starts again at 1
            }
            CHECK(bodies::nameOf(motionOf(motions, kSlot).state) == bodies::nameOf(row.state));
            CHECK(std::abs(grown - (static_cast<float>(kTicks) * kTickSeconds * row.rate /
                                    seconds)) <= 0.005f);
        }

        BodyMotions motions;
        WorldState state = bodies::tenPlayers();
        for (PlayerState &player : state.players) {
            bodies::setState(player, rowOf(BodyState::RunForward));
        }
        for (int tick = 0; tick < 10; ++tick) {
            tickBodies(motions, body, state);
        }
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            for (int other = slot + 1; other < kMaxPlayers; ++other) {
                if (teamOf(slot) == teamOf(other)) {
                    CAPTURE(slot);
                    CAPTURE(other);
                    CHECK(std::abs(motionOf(motions, slot).phase - motionOf(motions, other).phase) >
                          0.01f);
                }
            }
        }
    }
}

// Criterion R7 (decision 675), and the worries "feet that run in another direction than the
// player" and "a model that faces backwards". A foot on the floor stays where it is while the
// player moves over it, so in the axes of the player it moves against the velocity. Here the
// player does not move, and the whole way from the velocity to the world is tested.
TEST_CASE("motion: a foot on the floor moves against the velocity and as fast as it (every body "
          "model with 4 directions)") {
    constexpr int kViewer = 5;
    for (const Body &body : bodies::all()) {
        for (const BodyState run :
             {BodyState::RunForward, BodyState::RunBack, BodyState::RunLeft, BodyState::RunRight}) {
            CAPTURE(bodies::nameOf(run));
            const float clipSpeed = clipRow(run).speed;
            const WorldState state = runOf({{1, run, clipSpeed, clipSpeed}}).front();
            const glm::vec3 velocity = scene::playerOf(state, kSlot).velocity;
            const PlayerModels shown = playerModels(state, state, 1.0f, kViewer);
            REQUIRE(shown.count > 0);
            REQUIRE(int{shown.models[0].slot} == kSlot);

            BodyMotions motions;
            tickBodies(motions, body, state);
            struct Step {
                glm::vec3 place;
                glm::vec3 velocity;
            };
            std::vector<Step> steps;
            float floor = 1e9f;
            const auto ticks =
                static_cast<int>(rig::clipOf(body.model, clipRow(run).clip).seconds / kTickSeconds);
            for (int tick = 0; tick < ticks; ++tick) {
                tickBodies(motions, body, state);
                const BoneMatrices start = playerBones(body, motions, state, kSlot, 0.0f);
                const BoneMatrices end = playerBones(body, motions, state, kSlot, 1.0f);
                for (const std::string_view foot : {"ball_l", "ball_r"}) {
                    const glm::vec3 from = rig::moved(shown.models[0].transform,
                                                      bodies::placeOf(body.model, start, foot));
                    const glm::vec3 to = rig::moved(shown.models[0].transform,
                                                    bodies::placeOf(body.model, end, foot));
                    steps.push_back({to, (to - from) / kTickSeconds});
                    floor = std::min(floor, to.z);
                }
            }
            glm::vec3 sum{0.0f};
            int count = 0;
            float farthest = 0.0f; // of one tick from the speed of the floor
            for (const Step &step : steps) {
                if (step.place.z <= floor + 0.6f) {
                    sum += step.velocity;
                    farthest = std::max(
                        farthest, glm::distance(glm::vec2(step.velocity), -glm::vec2(velocity)));
                    ++count;
                }
            }
            REQUIRE(count >= 10);
            const glm::vec2 foot = glm::vec2(sum) / static_cast<float>(count);
            CAPTURE(foot.x);
            CAPTURE(foot.y);
            CAPTURE(scene::text(velocity));
            CHECK(glm::distance(foot, -glm::vec2(velocity)) <= 0.1f * clipSpeed);
            CHECK(farthest <= 0.2f * clipSpeed); // no foot slides for a part of its step
        }
    }
}
