#include <doctest/doctest.h>

#include "visuals.h"

#include <glm/glm.hpp>

#include <cstddef>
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

bool sameModels(const PlayerModels &a, const PlayerModels &b) {
    if (a.count != b.count) {
        return false;
    }
    for (std::size_t i = 0; i < static_cast<std::size_t>(a.count); ++i) {
        if (a.models[i].slot != b.models[i].slot ||
            a.models[i].transform != b.models[i].transform ||
            a.models[i].color != b.models[i].color) {
            return false;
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
            int wrongModels = 0;
            std::string firstWrong;
            for (int i = 0; i < models.count; ++i) {
                const PlayerModel &model = models.models[static_cast<std::size_t>(i)];
                const glm::vec3 expected = model.slot < kMaxTeamSize ? blue : orange;
                if (model.color != expected) {
                    firstWrong = wrongModels == 0 ? "slot " + std::to_string(int{model.slot}) +
                                                        " has " + visuals::text(model.color)
                                                  : firstWrong;
                    ++wrongModels;
                }
            }
            CAPTURE(firstWrong);
            CHECK(wrongModels == 0);
        }
    }
}

// Criterion R3 (PLAN 10), and the worry "the model is in the wrong place when crouched or between
// two ticks or with a turned yaw". `O` of plan.md is the blend of the two origins of slot 5, and
// the yaw comes from the current state. T51 tests the size and the head of the model.
TEST_CASE("models: the model stands on the blended origin and turns with the yaw "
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
                checkPlace(model, origin, yaw);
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
        checkPlace(model, to, 0.0f);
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

// The models depend on the two states only. Slot 5 runs.
TEST_CASE("models: two calls with equal states give equal models") {
    TwoPlayers two;
    World &world = two.world;
    const WorldState spawned = world.state();
    const float yaw = 30.0f;
    const WorldState running = scene::stateWith(world, spawned, [&](WorldState &state) {
        PlayerState &player = scene::playerOf(state, kTarget);
        player.origin = {96.0f, 40.0f, 24.0f};
        player.yaw = yaw;
        player.velocity = viewForward(yaw, 0.0f) * MoveTuning{}.maxSpeed;
        player.grounded = true;
    });
    const PlayerModels models = playerModels(running, running, 1.0f, kShooter);
    REQUIRE(models.count == 1);
    CHECK(sameModels(playerModels(running, running, 1.0f, kShooter), models));
}
