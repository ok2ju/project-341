#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

using namespace p341;

// The shot rules that no acceptance test of T12 covers. Slot 0 shoots and slot 5 is the enemy.

namespace {

MapData flatRoom() {
    MapResult result = loadMap(std::string(P341_SUPPORT_MAP_DIR) + "/flat.map");
    REQUIRE_MESSAGE(result.ok, result.message);
    return result.map;
}

// Loads the world and runs the first tick, which is a Playing tick in the neutral config.
void startPlaying(World &world, const MapData &map) {
    REQUIRE(world.load(map, neutralMatchConfig(), 1).ok);
    world.tick(std::array<UserCmd, kMaxPlayers>{});
    REQUIRE(world.state().phase == MatchPhase::Playing);
}

// One tick in which slot 0 gets `cmd` and every other slot an empty command.
void tickShooter(World &world, const UserCmd &cmd) {
    std::array<UserCmd, kMaxPlayers> cmds{};
    cmds[0] = cmd;
    world.tick(cmds);
}

glm::vec3 eyeOf(const PlayerState &player) {
    return player.origin + glm::vec3(0.0f, 0.0f, eyeHeight(player.crouched));
}

// The first event of `type` of the last tick.
GameEvent eventOf(const World &world, EventType type) {
    const auto events = world.events();
    const auto found = std::ranges::find(events, type, &GameEvent::type);
    REQUIRE(found != events.end());
    return *found;
}

} // namespace

// ADR 8, step 3: a player moves and then fires.
TEST_CASE("weapon: a shot starts at the eye after the move of the tick") {
    struct Row {
        std::string name;
        glm::vec3 origin;
        glm::vec3 velocity;
        bool grounded;
        std::uint16_t moreButtons;
    };
    const std::array<Row, 3> rows{{
        {"running", {-512.0f, 0.0f, 24.0f}, {320.0f, 0.0f, 0.0f}, true, 0},
        {"falling", {-512.0f, 0.0f, 200.0f}, {0.0f, 0.0f, -400.0f}, false, 0},
        {"starting to crouch", {-512.0f, 0.0f, 24.0f}, {0.0f, 0.0f, 0.0f}, true, kButtonCrouch},
    }};
    const MapData map = flatRoom();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startPlaying(world, map);
        WorldState state = world.state();
        PlayerState &shooter = state.players[0];
        shooter.origin = row.origin;
        shooter.velocity = row.velocity;
        shooter.grounded = row.grounded;
        world.restoreState(state);
        const glm::vec3 eyeBefore = eyeOf(shooter);

        UserCmd cmd{};
        cmd.buttons = static_cast<std::uint16_t>(kButtonFire | row.moreButtons);
        tickShooter(world, cmd);
        const glm::vec3 eyeAfter = eyeOf(world.state().players[0]);
        REQUIRE(glm::distance(eyeBefore, eyeAfter) > 1.0f);
        CHECK(glm::distance(eventOf(world, EventType::WeaponFire).pos, eyeAfter) < 0.001f);
        CHECK(glm::distance(eventOf(world, EventType::Impact).pos, eyeAfter) < 0.001f);
    }
}

// PLAN 5: the pitch is clamped to -89 to 89 degrees.
TEST_CASE("weapon: a pitch past the limit shoots like the limit on both sides") {
    const MapData map = flatRoom();
    const auto endOfShot = [&map](float pitch) {
        World world;
        startPlaying(world, map);
        UserCmd cmd{};
        cmd.pitch = pitch;
        cmd.buttons = kButtonFire;
        tickShooter(world, cmd);
        return eventOf(world, EventType::Impact).pos2;
    };
    CHECK(endOfShot(-120.0f) == endOfShot(-89.0f));
    CHECK(endOfShot(120.0f) == endOfShot(89.0f));
}

// Decision 261. Every coordinate here is exact in a float, so the fractions are equal to the bit.
TEST_CASE(
    "weapon: at one fraction the map comes before a player and a lower slot before a higher") {
    const MapData map = flatRoom();
    World world;
    startPlaying(world, map);
    const glm::vec3 from(0.0f, 0.0f, 50.0f);
    const glm::vec3 to(2048.0f, 0.0f, 50.0f); // through the wall at X 1024

    SUBCASE("two enemies at one place") {
        WorldState state = world.state();
        state.players[5].origin = {512.0f, 0.0f, 24.0f};
        state.players[6] = state.players[5];
        CHECK(int{traceShot(map, state, 0, from, to).player} == 5);
        state.players[5].alive = false;
        CHECK(int{traceShot(map, state, 0, from, to).player} == 6);
    }
    SUBCASE("an enemy whose head box starts where the trace stops at the wall") {
        const Trace wall = traceBox(map, from, to, glm::vec3(0.0f), glm::vec3(0.0f));
        const float stopX = 1024.0f - kTraceStopDistance;
        REQUIRE(wall.fraction == stopX / to.x);
        WorldState state = world.state();
        state.players[5].origin = {stopX - kHeadMins.x, 0.0f, 24.0f};
        const ShotTrace tie = traceShot(map, state, 0, from, to);
        CHECK(int{tie.player} == int{kNone});
        CHECK(tie.trace.brush == wall.brush);
        state.players[5].origin.x -= 1.0f;
        CHECK(int{traceShot(map, state, 0, from, to).player} == 5);
    }
}

// Decision 262.
TEST_CASE("weapon: the refire timer counts down in RoundEnd and no shot follows") {
    const MapData map = flatRoom();
    World world;
    startPlaying(world, map);
    WorldState state = world.state();
    state.phase = MatchPhase::RoundEnd;
    state.phaseTimer = 0;
    state.players[0].refireTimer = 2;
    world.restoreState(state);

    UserCmd cmd{};
    cmd.buttons = kButtonFire;
    for (const std::int32_t expected : {1, 0, 0}) {
        tickShooter(world, cmd);
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        CHECK(world.state().players[0].refireTimer == expected);
        CHECK(world.events().empty());
    }
}
