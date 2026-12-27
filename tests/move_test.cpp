#include <doctest/doctest.h>

#include "map/map.h"
#include "sim/trace.h"
#include "sim/world.h"
#include "support/neutral_config.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

using namespace p341;

// The movement rules and the parts of the World contract that no acceptance test of T06 or T07
// covers. The tests move slot 0.

namespace {

constexpr float kSine60 = 0.8660254f;

// --- Maps ----------------------------------------------------------------------------------------

std::string vec(glm::vec3 v) {
    std::array<char, 96> text{};
    std::snprintf(text.data(), text.size(), "%.9g %.9g %.9g", static_cast<double>(v.x),
                  static_cast<double>(v.y), static_cast<double>(v.z));
    return text.data();
}

// A brush is the space behind all its planes. A normal points out of the brush.
std::string brush(const std::vector<Plane> &planes) {
    std::string text = "{\n";
    for (const Plane &plane : planes) {
        const glm::vec3 n = plane.normal;
        const glm::vec3 other = std::abs(n.z) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1);
        const glm::vec3 u = glm::normalize(glm::cross(other, n)) * 64.0f;
        const glm::vec3 v = glm::cross(n, u);
        const glm::vec3 p = n * plane.dist;
        // PLAN 7: the normal is cross(p3 - p1, p2 - p1), and cross(u, v) points along n.
        text += "( " + vec(p) + " ) ( " + vec(p + v) + " ) ( " + vec(p + u) +
                " ) wall [ 1 0 0 0 ] [ 0 -1 0 0 ] 0 1 1\n";
    }
    return text + "}\n";
}

std::vector<Plane> boxPlanes(glm::vec3 mins, glm::vec3 maxs) {
    return {{{1, 0, 0}, maxs.x},   {{0, 1, 0}, maxs.y},   {{0, 0, 1}, maxs.z},
            {{-1, 0, 0}, -mins.x}, {{0, -1, 0}, -mins.y}, {{0, 0, -1}, -mins.z}};
}

std::string box(glm::vec3 mins, glm::vec3 maxs) { return brush(boxPlanes(mins, maxs)); }

// The part of the box that lies behind the plane.
std::string cutBox(glm::vec3 mins, glm::vec3 maxs, const Plane &plane) {
    std::vector<Plane> planes = boxPlanes(mins, maxs);
    planes.push_back(plane);
    return brush(planes);
}

std::string spawn(const std::string &origin, int side) {
    return "{\n\"classname\" \"spawn\"\n\"origin\" \"" + origin +
           "\"\n\"angle\" \"0\"\n\"side\" \"" + std::to_string(side) + "\"\n}\n";
}

std::string jumpPad(glm::vec3 mins, glm::vec3 maxs, glm::vec3 target) {
    return "{\n\"classname\" \"trigger_push\"\n\"target\" \"pad\"\n" + box(mins, maxs) +
           "}\n{\n\"classname\" \"target_position\"\n\"targetname\" \"pad\"\n\"origin\" \"" +
           vec(target) + "\"\n}\n";
}

// A floor with its top at Z 0, `brushes`, a ceiling at Z 1000 that closes the bounds of the map,
// and one spawn point per side, away from the tests.
MapData testMap(const std::string &brushes, const std::string &entities = "") {
    MapResult result =
        parseMap("{\n\"classname\" \"worldspawn\"\n" + box({-2000, -2000, -16}, {2000, 2000, 0}) +
                 box({-2000, -2000, 1000}, {2000, 2000, 1016}) + brushes + "}\n" +
                 spawn("-1900 -1900 24", 0) + spawn("1900 1900 24", 1) + entities);
    INFO(result.message);
    REQUIRE(result.ok);
    return result.map;
}

// --- The world -----------------------------------------------------------------------------------

void loadWorld(World &world, const MapData &map, const MatchConfig &config = neutralMatchConfig()) {
    const LoadResult result = world.load(map, config, 1);
    INFO(result.message);
    REQUIRE(result.ok);
}

const PlayerState &player(const World &world) { return world.state().players[0]; }

void place(World &world, glm::vec3 origin, glm::vec3 velocity, bool grounded) {
    WorldState state = world.state();
    PlayerState &slot0 = state.players[0];
    slot0 = PlayerState{};
    slot0.active = true;
    slot0.alive = true;
    slot0.origin = origin;
    slot0.velocity = velocity;
    slot0.grounded = grounded;
    world.restoreState(state);
}

void advance(World &world, const UserCmd &cmd) {
    std::array<UserCmd, kMaxPlayers> cmds{};
    cmds[0] = cmd;
    world.tick(cmds);
}

UserCmd command(float yaw, float forward, float right, std::uint16_t buttons = 0) {
    UserCmd cmd{};
    cmd.yaw = yaw;
    cmd.forward = forward;
    cmd.right = right;
    cmd.buttons = buttons;
    return cmd;
}

int eventCount(const World &world, EventType type) {
    int count = 0;
    for (const GameEvent &event : world.events()) {
        count += event.type == type && event.player == 0 ? 1 : 0;
    }
    return count;
}

} // namespace

// --- Landing (PLAN 6, decision 211) --------------------------------------------------------------

// A fall can end above the floor but inside the distance of the ground check, so that no trace
// stops it. The heights below reach that case and the case of a hit. In both, the fall must not
// turn into horizontal speed, lift the player again or leave it above the floor.
TEST_CASE("move: a landing from any height ends on the floor with the same horizontal speed") {
    const MapData map = testMap("");
    World world;
    loadWorld(world, map);

    int landings = 0;
    int fasterTicks = 0;
    int bounces = 0;
    int hovers = 0;
    for (int i = 0; i < 400; ++i) {
        const float startSpeed = i % 2 == 0 ? 0.0f : 200.0f;
        place(world, {0.0f, 0.0f, 40.0f + static_cast<float>(i)}, {startSpeed, 0.0f, 0.0f}, false);
        bool hasLanded = false;
        for (int tick = 0; tick < 200; ++tick) {
            advance(world, UserCmd{});
            const PlayerState &now = player(world);
            bounces += hasLanded && !now.grounded ? 1 : 0;
            landings += now.grounded && !hasLanded ? 1 : 0;
            hasLanded = hasLanded || now.grounded;
            hovers += now.grounded && now.origin.z > 24.1f ? 1 : 0;
            fasterTicks += std::abs(now.velocity.x) > startSpeed + 0.01f ? 1 : 0;
        }
    }
    CHECK(landings == 400);
    CHECK(fasterTicks == 0);
    CHECK(bounces == 0);
    CHECK(hovers == 0);
}

// --- Input ---------------------------------------------------------------------------------------

TEST_CASE("move: each movement key moves the player its own way at the max speed") {
    const MapData map = testMap("");
    World world;
    loadWorld(world, map);
    const float maxSpeed = world.config().move.maxSpeed;

    struct Row {
        float yaw;
        float forward;
        float right;
        glm::vec3 direction;
    };
    // PLAN 5: yaw 0 faces +X, and right is (sin y, -cos y, 0).
    const std::vector<Row> rows = {
        {0.0f, 1.0f, 0.0f, {1, 0, 0}},  {0.0f, -1.0f, 0.0f, {-1, 0, 0}},
        {0.0f, 0.0f, 1.0f, {0, -1, 0}}, {0.0f, 0.0f, -1.0f, {0, 1, 0}},
        {90.0f, 1.0f, 0.0f, {0, 1, 0}}, {90.0f, 0.0f, 1.0f, {1, 0, 0}},
    };
    for (const Row &row : rows) {
        CAPTURE(row.yaw);
        CAPTURE(row.forward);
        CAPTURE(row.right);
        place(world, {0.0f, 0.0f, 24.0f}, {}, true);
        for (int tick = 0; tick < 60; ++tick) {
            advance(world, command(row.yaw, row.forward, row.right));
        }
        CHECK(glm::distance(player(world).velocity, row.direction * maxSpeed) <= 0.1f);
    }
}

TEST_CASE("move: a tick stores the view angles and crouches an airborne player at once") {
    const MapData map = testMap("");
    World world;
    loadWorld(world, map);
    place(world, {0.0f, 0.0f, 300.0f}, {}, false);
    UserCmd cmd = command(35.0f, 0.0f, 0.0f, kButtonCrouch);
    cmd.pitch = -20.0f;
    advance(world, cmd);
    CHECK(player(world).yaw == 35.0f);
    CHECK(player(world).pitch == -20.0f);
    CHECK(player(world).crouched);
    CHECK_FALSE(player(world).grounded);
}

// --- Footsteps (decision 126) --------------------------------------------------------------------

TEST_CASE("move: walk and crouch are silent above the walk speed too") {
    const MapData map = testMap("");
    World world;
    loadWorld(world, map);

    struct Row {
        std::uint16_t buttons;
        int footsteps;
    };
    for (const Row &row : {Row{0, 1}, Row{kButtonWalk, 0}, Row{kButtonCrouch, 0}}) {
        CAPTURE(row.buttons);
        place(world, {0.0f, 0.0f, 24.0f}, {320.0f, 0.0f, 0.0f}, true);
        WorldState state = world.state();
        state.players[0].footstepDistance = kFootstepDistance - 1.0f; // one tick is 2.5 units
        world.restoreState(state);
        advance(world, command(0.0f, 1.0f, 0.0f, row.buttons));
        CHECK(eventCount(world, EventType::Footstep) == row.footsteps);
        if (row.footsteps == 1) { // the travel above the footstep distance counts for the next one
            const float travel = player(world).origin.x;
            CHECK(std::abs(player(world).footstepDistance - (travel - 1.0f)) <= 0.001f);
        }
    }
}

TEST_CASE("move: a player just above the walk speed makes footsteps") {
    const MapData map = testMap("");
    World world;
    loadWorld(world, map);
    const float forward = world.config().move.walkSpeedFactor * 1.01f;
    place(world, {0.0f, 0.0f, 24.0f}, {world.config().move.maxSpeed * forward, 0.0f, 0.0f}, true);
    WorldState state = world.state();
    state.players[0].footstepDistance = kFootstepDistance - 1.0f; // one tick is 1.3 units
    world.restoreState(state);
    advance(world, command(0.0f, forward, 0.0f));
    CHECK(eventCount(world, EventType::Footstep) == 1);
}

TEST_CASE("move: a player that holds exactly the walk speed is silent at every yaw") {
    const MapData map = testMap("");
    World world;
    loadWorld(world, map);
    const float factor = world.config().move.walkSpeedFactor;
    const float walkSpeed = world.config().move.maxSpeed * factor;
    int footsteps = 0;
    for (int yaw = 0; yaw < 360; ++yaw) {
        const float angle = glm::radians(static_cast<float>(yaw));
        place(world, {0.0f, 0.0f, 24.0f},
              glm::vec3(std::cos(angle), std::sin(angle), 0.0f) * walkSpeed, true);
        WorldState state = world.state();
        state.players[0].footstepDistance = kFootstepDistance - 1.0f; // one tick is 1.3 units
        world.restoreState(state);
        for (int tick = 0; tick < 20; ++tick) {
            advance(world, command(static_cast<float>(yaw), factor, 0.0f));
            footsteps += eventCount(world, EventType::Footstep);
        }
    }
    CHECK(footsteps == 0);
}

// --- Slide move (PLAN 6, step-and-slide) ---------------------------------------------------------

TEST_CASE("move: a slide along a wall uses only the time that is left in the tick") {
    const MapData map = testMap(box({100, -500, 0}, {116, 500, 500}));
    World world;
    loadWorld(world, map);
    // The box is 1 unit in front of the wall. A tick moves it 3.2 units along each axis.
    place(world, {84.0f, 0.0f, 300.0f}, {400.0f, 400.0f, 0.0f}, false);
    advance(world, UserCmd{});
    CHECK(std::abs(player(world).origin.y - 3.2f) <= 0.01f);
    CHECK(player(world).origin.x <= 85.0f);
}

// Two walls meet at 60 degrees. The clip against one wall points into the other, so only their
// crease is left, and it is vertical.
TEST_CASE("move: a player in an acute corner keeps only the speed along the crease") {
    const glm::vec3 mins(-200, -300, 0);
    const glm::vec3 maxs(300, 300, 500);
    const MapData map = testMap(cutBox(mins, maxs, {{-0.5f, -kSine60, 0.0f}, 0.0f}) +
                                cutBox(mins, maxs, {{-0.5f, kSine60, 0.0f}, 0.0f}));
    World world;
    loadWorld(world, map);
    place(world, {-60.0f, 1.0f, 300.0f}, {400.0f, 0.0f, 0.0f}, false);
    bool hasStopped = false;
    int ticks = 0;
    for (; ticks < 20 && !hasStopped; ++ticks) {
        advance(world, UserCmd{});
        hasStopped = player(world).velocity.x < 200.0f; // it has met both walls
    }
    REQUIRE(hasStopped);
    INFO("velocity ", vec(player(world).velocity));
    CHECK(glm::length(glm::vec2(player(world).velocity)) <= 0.01f);
    // The crease is vertical, so the player keeps the full gravity of every tick.
    const float fall = world.config().move.gravity * kTickSeconds * static_cast<float>(ticks);
    CHECK(std::abs(player(world).velocity.z + fall) <= 0.01f);
}

// A pit with three steep sides. A fall to its bottom follows the crease of two sides until the
// third side blocks it.
TEST_CASE("move: a player at the bottom of a pit with three steep sides stops") {
    const glm::vec3 mins(-250, -250, 0);
    const glm::vec3 maxs(250, 250, 300);
    std::string sides;
    for (const float azimuth : {10.0f, 130.0f, 250.0f}) {
        const float a = glm::radians(azimuth);
        const glm::vec3 normal(kSine60 * std::cos(a), kSine60 * std::sin(a), 0.5f);
        sides += cutBox(mins, maxs, {normal, 20.0f});
    }
    const MapData map = testMap(sides);
    World world;
    loadWorld(world, map);
    place(world, {5.0f, 3.0f, 250.0f}, {}, false);
    for (int tick = 0; tick < 500; ++tick) {
        advance(world, UserCmd{});
    }
    const glm::vec3 bottom = player(world).origin;
    INFO("origin ", vec(bottom), ", velocity ", vec(player(world).velocity));
    CHECK(bottom.z > 24.5f); // not on the floor
    CHECK_FALSE(player(world).grounded);
    CHECK(player(world).velocity == glm::vec3(0.0f));
    advance(world, UserCmd{});
    CHECK(player(world).velocity == glm::vec3(0.0f));
    CHECK(glm::distance(player(world).origin, bottom) <= 0.01f);
    CHECK(isValid(world));
}

TEST_CASE("move: a player inside a brush does not move and gathers no speed") {
    const MapData map = testMap(box({-100, -100, 0}, {100, 100, 200}));
    World world;
    loadWorld(world, map);
    const glm::vec3 inside(0.0f, 0.0f, 100.0f);
    place(world, inside, {100.0f, 0.0f, 0.0f}, false);
    advance(world, UserCmd{});
    CHECK(player(world).origin == inside);
    CHECK(player(world).velocity == glm::vec3(0.0f));
}

// --- Step move -----------------------------------------------------------------------------------

TEST_CASE("move: an airborne player steps onto an edge and keeps its speed") {
    const MapData map = testMap(box({0, -200, 0}, {400, 200, 18}));
    World world;
    loadWorld(world, map);
    // The feet are 10 above the floor and 8 under the top of the box, 1 unit in front of it.
    place(world, {-16.0f, 0.0f, 34.0f}, {320.0f, 0.0f, 0.0f}, false);
    advance(world, UserCmd{});
    CHECK(player(world).grounded);
    CHECK(player(world).origin.z >= 42.0f);
    CHECK(player(world).origin.z <= 42.1f);
    CHECK(std::abs(player(world).velocity.x - 320.0f) <= 0.01f);
    CHECK(eventCount(world, EventType::Land) == 1);
}

// The player runs from the floor onto a ramp of 40 degrees and jumps on the tick after it. The
// start positions put the end of the first ramp tick at different places.
TEST_CASE("move: a jump on the tick after the step onto a ramp leaves the ground") {
    const float angle = glm::radians(40.0f);
    const MapData map = testMap(
        cutBox({0, -200, 0}, {400, 200, 400}, {{-std::sin(angle), 0.0f, std::cos(angle)}, 0.0f}));
    World world;
    loadWorld(world, map);
    int lostJumps = 0;
    for (int i = 0; i < 100; ++i) {
        place(world, {-60.0f - (0.025f * static_cast<float>(i)), 0.0f, 24.03125f},
              {320.0f, 0.0f, 0.0f}, true);
        for (int tick = 0; tick < 50 && player(world).origin.z < 24.1f; ++tick) {
            advance(world, command(0.0f, 1.0f, 0.0f));
        }
        REQUIRE(player(world).origin.z >= 24.1f);
        REQUIRE(player(world).grounded);
        advance(world, command(0.0f, 1.0f, 0.0f, kButtonJump));
        CHECK(eventCount(world, EventType::Jump) == 1);
        lostJumps += player(world).grounded ? 1 : 0;
    }
    CHECK(lostJumps == 0);
}

// The slope rises 60 degrees. A step that could end on it would carry the player up to its top.
TEST_CASE("move: a player does not climb a steep slope by steps") {
    const MapData map =
        testMap(cutBox({0, -200, 0}, {200, 200, 200}, {{-kSine60, 0.0f, 0.5f}, 0.0f}));
    World world;
    loadWorld(world, map);
    place(world, {-50.0f, 0.0f, 24.0f}, {}, true);
    float top = 0.0f;
    for (int tick = 0; tick < 500; ++tick) {
        advance(world, command(0.0f, 1.0f, 0.0f));
        top = std::max(top, player(world).origin.z);
    }
    CHECK(top < 100.0f);
}

// The player slides along a curb and under a beam that is just above its head. The second try of
// the step move gets onto the curb, but it starts higher and hits the beam. It gets less far, so it
// must not count.
TEST_CASE("move: a step try that gets less far than the slide does not count") {
    const MapData map = testMap(box({0, -500, 0}, {200, 500, 10}) +   // the curb
                                box({-300, 50, 58}, {200, 100, 90})); // the beam
    World world;
    loadWorld(world, map);
    // One tick into the curb, 1 unit in front of the beam. The slide moves it 2.5 units along Y.
    place(world, {-15.1f, 34.0f, 24.03125f}, {100.0f, 330.0f, 0.0f}, true);
    advance(world, UserCmd{});
    CHECK(player(world).velocity.x <= 0.0f); // it has hit the curb
    CHECK(player(world).origin.y > 36.0f);
    CHECK(player(world).origin.z <= 24.1f);
}

// --- Jump pad (PLAN 7, decision 210) -------------------------------------------------------------

TEST_CASE("move: a fall onto a pad emits JumpPad and no Land and the arc follows the gravity") {
    const glm::vec3 target(200.0f, 50.0f, 300.0f);
    const MapData map = testMap("", jumpPad({-64, -64, 0}, {64, 64, 1}, target));
    for (const float gravity : {800.0f, 400.0f}) {
        CAPTURE(gravity);
        MatchConfig config = neutralMatchConfig();
        config.move.gravity = gravity;
        World world;
        loadWorld(world, map, config);
        // The tick ends on the floor, inside the pad.
        place(world, {0.0f, 0.0f, 26.0f}, {0.0f, 0.0f, -400.0f}, false);
        advance(world, UserCmd{});
        CHECK(eventCount(world, EventType::JumpPad) == 1);
        CHECK(eventCount(world, EventType::Land) == 0);
        CHECK_FALSE(player(world).grounded);

        float top = 0.0f;
        for (int tick = 0; tick < 300; ++tick) {
            advance(world, UserCmd{});
            top = std::max(top, player(world).origin.z);
        }
        CHECK(std::abs(top - target.z) <= 0.5f);
    }
}

// --- World ---------------------------------------------------------------------------------------

TEST_CASE("world: a load that fails leaves the world as it was") {
    const MapData map = testMap("");
    const MapData otherMap = testMap("");
    World world;
    loadWorld(world, map);
    advance(world, command(20.0f, 1.0f, 0.0f, kButtonJump));
    const std::uint64_t hash = world.hash();
    REQUIRE_FALSE(world.events().empty());

    MatchConfig tooMany = neutralMatchConfig();
    tooMany.teamSize = 2;
    CHECK_FALSE(world.load(otherMap, tooMany, 2).ok);
    CHECK(world.hash() == hash);
    CHECK(world.config().teamSize == 1);
    CHECK(&world.map() == &map);
    CHECK_FALSE(world.events().empty());
}

TEST_CASE("world: isValid reads every float of a player and uses the crouched box") {
    const MapData map = testMap(box({-100, -100, 44}, {100, 100, 76}));
    World world;
    loadWorld(world, map);

    place(world, {0.0f, 0.0f, 24.0f}, {}, true);
    CHECK_FALSE(isValid(world)); // the standing box is 56 high and the gap is 44
    WorldState state = world.state();
    state.players[0].crouched = true;
    world.restoreState(state);
    CHECK(isValid(world));

    for (float PlayerState::*field :
         {&PlayerState::yaw, &PlayerState::pitch, &PlayerState::footstepDistance}) {
        WorldState broken = state;
        broken.players[0].*field = std::numeric_limits<float>::quiet_NaN();
        world.restoreState(broken);
        CHECK_FALSE(isValid(world));
    }
    for (float RecoilOffset::*field : {&RecoilOffset::pitch, &RecoilOffset::yaw}) {
        WorldState broken = state;
        broken.players[0].recoilOffset.*field = std::numeric_limits<float>::quiet_NaN();
        world.restoreState(broken);
        CHECK_FALSE(isValid(world));
    }
}

TEST_CASE(
    "move: at one fraction the map stops a trace before a player and a low slot before a high") {
    // The west faces of the brush and of both players are at X 100.
    const MapData map = testMap(box({100, 0, 0}, {200, 100, 100}));
    WorldState state{};
    for (const int slot : {3, 7}) {
        PlayerState &blocker = state.players[static_cast<std::size_t>(slot)];
        blocker.active = true;
        blocker.alive = true;
        blocker.origin = glm::vec3(115.0f, slot == 3 ? -20.0f : -60.0f, 24.0f);
    }
    const auto traceEast = [&](float y) {
        return traceMove(map, state, 0, {0.0f, y, 40.0f}, {200.0f, y, 40.0f}, kPlayerMins,
                         kPlayerMaxs);
    };

    const MoveTrace players = traceEast(-40.0f);
    CHECK(players.player == 3);
    CHECK(players.trace.brush == -1);

    const MoveTrace brushAndPlayer = traceEast(-5.0f);
    CHECK(brushAndPlayer.player == kNone);
    CHECK(brushAndPlayer.trace.brush >= 0);
    CHECK(brushAndPlayer.trace.fraction == players.trace.fraction);
}

TEST_CASE("move: a player that overlaps the crouched box does not keep a player from standing up") {
    const MapData map = testMap("");
    World world;
    loadWorld(world, map);
    place(world, {0.0f, 0.0f, 24.0f}, glm::vec3(0.0f), true);
    WorldState state = world.state();
    state.players[0].crouched = true;
    state.players[5].origin = glm::vec3(10.0f, 0.0f, 24.0f);
    world.restoreState(state);

    advance(world, UserCmd{});
    CHECK_FALSE(player(world).crouched);
}

TEST_CASE("move: a trace that passes diagonally beside the corner of a player does not hit it") {
    const MapData map = testMap("");
    WorldState state{};
    state.players[5].active = true;
    state.players[5].alive = true;
    state.players[5].origin = glm::vec3(0.0f, 0.0f, 24.0f);
    const auto traceTo = [&](glm::vec3 to) {
        return traceMove(map, state, 0, {-60.0f, 10.0f, 40.0f}, to, kPlayerMins, kPlayerMaxs);
    };

    // The box is beside the player in Y before it is level with it in X.
    const MoveTrace miss = traceTo({10.0f, 80.0f, 40.0f});
    CHECK(miss.player == kNone);
    CHECK(miss.trace.fraction == 1.0f);

    // Control: a flatter path from the same start hits the west face.
    const MoveTrace hit = traceTo({10.0f, 20.0f, 40.0f});
    CHECK(hit.player == 5);
    CHECK(hit.trace.normal == glm::vec3(-1.0f, 0.0f, 0.0f));
}

TEST_CASE("move: a running jump at a standing player steps onto its head") {
    const MapData map = testMap("");
    const MatchConfig config = neutralMatchConfig();
    World world;
    loadWorld(world, map, config);
    place(world, {-80.0f, 0.0f, 24.0f}, {config.move.maxSpeed, 0.0f, 0.0f}, true);
    WorldState state = world.state();
    state.players[5].origin = glm::vec3(0.0f, 0.0f, 24.0f);
    world.restoreState(state);

    const float headZ = 24.0f + kPlayerMaxs.z - kPlayerMins.z;
    int ticksOnHead = 0;
    for (int tick = 0; tick < 125; ++tick) {
        advance(world, command(0.0f, 1.0f, 0.0f, tick == 0 ? kButtonJump : std::uint16_t{0}));
        const PlayerState &mover = player(world);
        ticksOnHead += mover.grounded && std::abs(mover.origin.z - headZ) <= 0.1f ? 1 : 0;
    }
    CHECK(ticksOnHead > 0);
}

TEST_CASE("move: only a living player on the head keeps a crouched player from standing up") {
    const MapData map = testMap("");
    for (const bool isAlive : {true, false}) {
        CAPTURE(isAlive);
        World world;
        loadWorld(world, map);
        place(world, {0.0f, 0.0f, 24.0f}, glm::vec3(0.0f), true);
        WorldState state = world.state();
        state.players[0].crouched = true;
        state.players[5].alive = isAlive;
        // At rest on the top of the crouched box.
        state.players[5].origin =
            glm::vec3(0.0f, 0.0f, 24.0f + kPlayerCrouchMaxZ - kPlayerMins.z + kTraceStopDistance);
        world.restoreState(state);

        advance(world, UserCmd{});
        CHECK(player(world).crouched == isAlive);
    }
}
