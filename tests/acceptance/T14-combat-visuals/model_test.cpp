#include <doctest/doctest.h>

#include "visuals.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace shots;
using namespace weapons;
using namespace visuals;

namespace {

// A world with five players per team on their spawn points, before the first tick.
struct FullTeams {
    MapData map = movement::spawnCountMap(kMaxTeamSize, kMaxTeamSize);
    World world;

    FullTeams() {
        MatchConfig config = neutralMatchConfig();
        config.teamSize = kMaxTeamSize;
        loadWorld(world, map, config);
    }

    // The world points at `map`.
    FullTeams(const FullTeams &) = delete;
    FullTeams &operator=(const FullTeams &) = delete;
};

// A world on `shots::arena()` with slots 0 and 5, before the first tick.
struct TwoPlayers {
    MapData map = arena();
    World world;

    TwoPlayers() { loadWorld(world, map, neutralMatchConfig()); }

    TwoPlayers(const TwoPlayers &) = delete;
    TwoPlayers &operator=(const TwoPlayers &) = delete;
};

// The move of each corner of a part from its rest pose.
Corners movesOf(const BoxPart &part, const BoxPart &rest) {
    Corners moves = cornersOf(part);
    const Corners from = cornersOf(rest);
    for (std::size_t i = 0; i < moves.size(); ++i) {
        moves[i] -= from[i];
    }
    return moves;
}

float longest(const Corners &moves) {
    float length = 0.0f;
    for (const glm::vec3 move : moves) {
        length = std::max(length, glm::length(move));
    }
    return length;
}

bool sameModels(const PlayerModels &a, const PlayerModels &b) {
    if (a.count != b.count) {
        return false;
    }
    for (std::size_t i = 0; i < static_cast<std::size_t>(a.count); ++i) {
        if (a.models[i].slot != b.models[i].slot) {
            return false;
        }
        for (std::size_t part = 0; part < a.models[i].parts.size(); ++part) {
            if (a.models[i].parts[part].transform != b.models[i].parts[part].transform ||
                a.models[i].parts[part].color != b.models[i].parts[part].color) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

// Criterion R2 (PLAN 10, decision 223), and the worry "a team has the wrong colour or the colour
// follows the side". The two colours are the numbers of PLAN 10.
TEST_CASE("models: each team has its colour of PLAN 10 and a side swap changes no colour") {
    const glm::vec3 blue{0.25f, 0.55f, 1.0f};
    const glm::vec3 orange{1.0f, 0.45f, 0.15f};
    CHECK((kTeamColorA == blue));
    CHECK((kTeamColorB == orange));
    CHECK((teamColor(0) == blue));
    CHECK((teamColor(1) == orange));

    FullTeams teams;
    World &world = teams.world;
    const WorldState spawned = world.state();
    REQUIRE(spawned.sideOfTeamA == 0);
    const WorldState swapped =
        scene::stateWith(world, spawned, [](WorldState &state) { state.sideOfTeamA = 1; });

    // Two view slots, so that every slot has a model in one of the lists.
    for (const WorldState *state : {&spawned, &swapped}) {
        for (const int viewSlot : {0, 5}) {
            CAPTURE(int{state->sideOfTeamA});
            CAPTURE(viewSlot);
            const PlayerModels models = playerModels(*state, *state, 1.0f, viewSlot);
            REQUIRE(models.count == kMaxPlayers - 1);
            int wrongParts = 0;
            std::string firstWrong;
            for (int i = 0; i < models.count; ++i) {
                const PlayerModel &model = models.models[static_cast<std::size_t>(i)];
                const glm::vec3 expected = model.slot < kMaxTeamSize ? blue : orange;
                for (const BoxPart &part : model.parts) {
                    if (part.color != expected) {
                        firstWrong = wrongParts == 0 ? "slot " + std::to_string(int{model.slot}) +
                                                           " has " + visuals::text(part.color)
                                                     : firstWrong;
                        ++wrongParts;
                    }
                }
            }
            CAPTURE(firstWrong);
            CHECK(wrongParts == 0);
        }
    }
}

// Criterion R3 (PLAN 5, PLAN 10, ADR 10 rule 3), and the worries "the head part leaves the head
// box when crouched or between two ticks or with a turned yaw" and "a part of the rest pose leaves
// the body box". The player of slot 5 is at rest, so `legSwing` is 0. `O` of plan.md is the blend
// of its two origins, and the stance and the yaw come from the current state.
TEST_CASE("models: the head part is the head box and the rest pose stays inside the body box "
          "(table: 24 rows and 2 rows for a new slot)") {
    TwoPlayers two;
    World &world = two.world;
    const WorldState spawned = world.state();
    const glm::vec3 from{96.0f, 40.0f, 24.0f};
    const glm::vec3 to{108.0f, 31.0f, 40.0f}; // differs on every axis
    const auto posed = [&](glm::vec3 origin, bool crouched, float yaw, bool active, bool alive) {
        return scene::stateWith(world, spawned, [&](WorldState &state) {
            PlayerState &player = scene::playerOf(state, kTarget);
            player.origin = origin;
            player.velocity = glm::vec3(0.0f);
            player.grounded = true;
            player.crouched = crouched;
            player.yaw = yaw;
            player.active = active;
            player.alive = alive;
        });
    };

    for (const bool crouched : {false, true}) {
        for (const float alpha : {0.0f, 0.25f, 1.0f}) {
            for (const float yaw : {0.0f, 45.0f, 90.0f, 200.0f}) {
                CAPTURE(crouched);
                CAPTURE(alpha);
                CAPTURE(yaw);
                // The previous state has the other stance and another yaw.
                const WorldState previous = posed(from, !crouched, yaw + 77.0f, true, true);
                const WorldState current = posed(to, crouched, yaw, true, true);
                const PlayerModel model =
                    modelOf(playerModels(previous, current, alpha, kShooter), kTarget);
                const glm::vec3 origin = from + (to - from) * alpha;
                checkHead(model, origin, crouched);
                checkRestPose(model, origin, crouched, yaw);
            }
        }
    }

    // A slot that is new in `current` did not move there from its old origin.
    struct NewSlot {
        std::string name;
        bool active;
        bool alive;
    };
    const std::vector<NewSlot> newSlots = {
        {"dead in previous", true, false},
        {"not active in previous", false, false},
    };
    for (const NewSlot &row : newSlots) {
        CAPTURE(row.name);
        const WorldState previous = posed(from, false, 0.0f, row.active, row.alive);
        const WorldState current = posed(to, false, 0.0f, true, true);
        const PlayerModel model =
            modelOf(playerModels(previous, current, 0.25f, kShooter), kTarget);
        checkHead(model, to, false);
        checkRestPose(model, to, false, 0.0f);
    }
}

// Criterion R4 (PLAN 10, decision 132), and the worry "a dead player or the view slot still has a
// model".
TEST_CASE("models: a dead player and an inactive slot and the view slot have no model") {
    {
        FullTeams teams;
        World &world = teams.world;
        const WorldState spawned = world.state();
        const WorldState current = scene::stateWith(world, spawned, [](WorldState &state) {
            scene::playerOf(state, 3).alive = false;
            scene::playerOf(state, 7).alive = false;
            scene::playerOf(state, 9).active = false;
        });
        // Slots 3, 7 and 9 were alive in the previous state: only the current state counts.
        CHECK(slotText(playerModels(spawned, current, 0.5f, 0)) == "1 2 4 5 6 8");
        CHECK(slotText(playerModels(spawned, current, 0.5f, 6)) == "0 1 2 4 5 8");
        CHECK(slotText(playerModels(current, current, 1.0f, 0)) == "1 2 4 5 6 8");
        // A player that is alive again has a model again.
        CHECK(slotText(playerModels(current, spawned, 0.5f, 0)) == "1 2 3 4 5 6 7 8 9");
    }

    // A player that a shot kills has a model before the tick and none after it.
    PlayingWorld round;
    World &world = round.world;
    placeDuel(world);
    editPlayer(world, kTarget, [](PlayerState &player) { player.health = 1; });
    const WorldState before = world.state();
    CHECK(slotText(playerModels(before, before, 1.0f, kShooter)) == std::to_string(kTarget));

    shootAt(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
    REQUIRE_FALSE(playerOf(world, kTarget).alive);
    const WorldState after = world.state();
    for (const float alpha : {0.0f, 0.5f, 1.0f}) {
        CAPTURE(alpha);
        CHECK(slotText(playerModels(before, after, alpha, kShooter)) == "");
    }
    // The view of the dead player still shows the living one.
    CHECK(slotText(playerModels(before, after, 1.0f, kTarget)) == std::to_string(kShooter));
}

// Criterion R5 (PLAN 10, decision 132), the rules of `legSwing` in plan.md, and the worry "legs
// swing at rest or in the air". Each row runs over `kStrideTicks` values of `state.tick` in a row,
// from two start ticks and for a slot of each team.
TEST_CASE("models: legSwing follows the ground speed and the tick (table: 6 rows)") {
    REQUIRE(kLegSwingMax > 0.0f);
    REQUIRE(kLegSwingMax <= 45.0f);
    REQUIRE(kStrideTicks > 0);
    REQUIRE(kStrideFullSpeed > 0.0f);
    const float full = kStrideFullSpeed;

    TwoPlayers two;
    World &world = two.world;
    const WorldState spawned = world.state();

    struct Row {
        std::string name;
        bool grounded;
        glm::vec3 velocity;
        float limit;    // the largest size of the swing
        bool fullSwing; // the swing goes over half of kLegSwingMax to both sides
    };
    const std::vector<Row> rows = {
        {"at rest", true, {0.0f, 0.0f, 0.0f}, 0.0f, false},
        {"airborne at speed", false, {full, 0.0f, 100.0f}, 0.0f, false},
        {"grounded at half speed", true, {0.0f, -full * 0.5f, 0.0f}, kLegSwingMax * 0.5f, false},
        {"grounded at kStrideFullSpeed", true, {full, 0.0f, 0.0f}, kLegSwingMax, true},
        {"grounded at twice kStrideFullSpeed",
         true,
         {0.0f, full * 2.0f, 0.0f},
         kLegSwingMax,
         false},
        {"grounded with vertical velocity only", true, {0.0f, 0.0f, 270.0f}, 0.0f, false},
    };
    for (const Row &row : rows) {
        for (const int slot : {kShooter, kTarget}) {
            for (const std::uint64_t startTick : {std::uint64_t{0}, std::uint64_t{1000}}) {
                CAPTURE(row.name);
                CAPTURE(slot);
                CAPTURE(startTick);
                float low = 0.0f;
                float high = 0.0f;
                int ticksOverLimit = 0;
                int ticksThatReadMore = 0;
                for (std::int32_t i = 0; i < kStrideTicks; ++i) {
                    const WorldState state =
                        scene::stateWith(world, spawned, [&](WorldState &edited) {
                            edited.tick = startTick + static_cast<std::uint64_t>(i);
                            PlayerState &player = scene::playerOf(edited, slot);
                            player.velocity = row.velocity;
                            player.grounded = row.grounded;
                        });
                    const float swing = legSwing(state, slot);
                    low = std::min(low, swing);
                    high = std::max(high, swing);
                    ticksOverLimit += std::abs(swing) > row.limit + kDegreeTolerance ? 1 : 0;

                    // The function reads the tick, and the velocity and `grounded` of the slot.
                    // Nothing else changes its result.
                    const WorldState other =
                        scene::stateWith(world, state, [&](WorldState &edited) {
                            edited.sideOfTeamA = 1;
                            PlayerState &player = scene::playerOf(edited, slot);
                            player.origin += glm::vec3(100.0f, 50.0f, 0.0f);
                            player.yaw = 123.0f;
                            player.crouched = true;
                            player.health = 1;
                            PlayerState &second =
                                scene::playerOf(edited, slot == kShooter ? kTarget : kShooter);
                            second.velocity = {-full, full, 0.0f};
                            second.grounded = !row.grounded;
                        });
                    ticksThatReadMore += legSwing(other, slot) == swing ? 0 : 1;
                }
                CAPTURE(low);
                CAPTURE(high);
                CHECK(ticksOverLimit == 0);
                CHECK(ticksThatReadMore == 0);
                if (row.fullSwing) {
                    CHECK(high > kLegSwingMax * 0.5f);
                    CHECK(low < -kLegSwingMax * 0.5f);
                }
            }
        }
    }
}

// Criterion R5 in `playerModels`, and the worry "legs swing at rest or in the air or both the same
// way". The three states differ only in the velocity and `grounded` of slot 5, on the tick of the
// largest swing of one walk cycle.
TEST_CASE("models: a running player swings its legs against each other and twists its torso") {
    REQUIRE(kLegSwingMax > 0.0f);
    REQUIRE(kStrideTicks > 0);
    TwoPlayers two;
    World &world = two.world;
    const WorldState spawned = world.state();
    const glm::vec3 spot{96.0f, 40.0f, 24.0f};
    const float yaw = 30.0f;
    const glm::vec3 run = viewForward(yaw, 0.0f) * kStrideFullSpeed;
    const auto posed = [&](std::uint64_t tick, glm::vec3 velocity, bool grounded) {
        return scene::stateWith(world, spawned, [&](WorldState &state) {
            state.tick = tick;
            PlayerState &player = scene::playerOf(state, kTarget);
            player.origin = spot;
            player.yaw = yaw;
            player.velocity = velocity;
            player.grounded = grounded;
        });
    };

    std::uint64_t tick = 0;
    float swing = 0.0f;
    for (std::int32_t i = 0; i < kStrideTicks; ++i) {
        const auto candidate = static_cast<std::uint64_t>(i);
        const float value = legSwing(posed(candidate, run, true), kTarget);
        if (std::abs(value) > std::abs(swing)) {
            swing = value;
            tick = candidate;
        }
    }
    CAPTURE(tick);
    CAPTURE(swing);
    REQUIRE(std::abs(swing) > kLegSwingMax * 0.5f);

    const WorldState running = posed(tick, run, true);
    const WorldState resting = posed(tick, glm::vec3(0.0f), true);
    const WorldState flying = posed(tick, run, false);
    REQUIRE(std::abs(legSwing(resting, kTarget)) <= kDegreeTolerance);
    REQUIRE(std::abs(legSwing(flying, kTarget)) <= kDegreeTolerance);
    const PlayerModels runningModels = playerModels(running, running, 1.0f, kShooter);
    const PlayerModel moved = modelOf(runningModels, kTarget);
    const PlayerModel rest = modelOf(playerModels(resting, resting, 1.0f, kShooter), kTarget);
    const PlayerModel air = modelOf(playerModels(flying, flying, 1.0f, kShooter), kTarget);

    // At rest and in the air the model is in the rest pose.
    {
        INFO("the player at rest");
        checkHead(rest, spot, false);
        checkRestPose(rest, spot, false, yaw);
    }
    {
        INFO("the player in the air at speed");
        checkHead(air, spot, false);
        checkRestPose(air, spot, false, yaw);
    }

    // On the ground at speed each leg leaves its rest pose, and the two legs do not move the same
    // way: one has the angle of `legSwing` and the other the negative.
    const Corners leftMoves = movesOf(partOf(moved, kPartLeftLeg), partOf(rest, kPartLeftLeg));
    const Corners rightMoves = movesOf(partOf(moved, kPartRightLeg), partOf(rest, kPartRightLeg));
    Corners difference = leftMoves;
    for (std::size_t i = 0; i < difference.size(); ++i) {
        difference[i] -= rightMoves[i];
    }
    CHECK(longest(leftMoves) > kPlaceTolerance);
    CHECK(longest(rightMoves) > kPlaceTolerance);
    CHECK(longest(difference) > kPlaceTolerance);
    CHECK((partOf(moved, kPartLeftLeg).transform != partOf(moved, kPartRightLeg).transform));
    CHECK((partOf(moved, kPartTorso).transform != partOf(rest, kPartTorso).transform));
    {
        INFO("the player on the ground at speed");
        checkHead(moved, spot, false); // the head part keeps its box
    }

    // Two calls with equal states give equal models.
    CHECK(sameModels(playerModels(running, running, 1.0f, kShooter), runningModels));
}
