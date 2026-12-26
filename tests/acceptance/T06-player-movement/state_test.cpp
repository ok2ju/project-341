#include <doctest/doctest.h>

#include "core/pcg32.h"

#include "movement.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <vector>

using namespace p341;
using namespace movement;

namespace {

constexpr float kNan = std::numeric_limits<float>::quiet_NaN();

// FNV-1a 64 over the bytes of the state (ADR 6.5).
std::uint64_t fnv1a(const WorldState &state) {
    std::array<unsigned char, sizeof(WorldState)> bytes{};
    std::memcpy(bytes.data(), &state, sizeof(WorldState));
    std::uint64_t hash = 14695981039346656037ULL;
    for (const unsigned char byte : bytes) {
        hash ^= byte;
        hash *= 1099511628211ULL;
    }
    return hash;
}

} // namespace

// Criterion R6: the first six numbers of the reference PCG32 for seed 42 and stream 54.
TEST_CASE("state: pcg32 gives the numbers of the reference generator") {
    Pcg32 rng = pcg32Seed(42, 54);
    const std::array<std::uint32_t, 6> expected = {0xa15c02b7, 0x7b47f409, 0xba1d3330,
                                                   0x83d2f293, 0xbfa4784b, 0xcbed606e};
    for (const std::uint32_t value : expected) {
        CHECK(pcg32Next(rng) == value);
    }
}

// Criterion R7.
TEST_CASE("state: the hash is FNV-1a 64 over the bytes of the state") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    const std::uint64_t atLoad = world.hash();
    CHECK(atLoad == fnv1a(world.state()));

    for (int tick = 1; tick <= 100; ++tick) {
        advance(world, forwardCmd());
    }
    const std::uint64_t afterMove = world.hash();
    CHECK(afterMove == fnv1a(world.state()));
    CHECK(afterMove != atLoad);
}

// Criterion R8.
TEST_CASE("state: restoreState copies every byte and empties the event list") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    advance(world, buttonCmd(kButtonJump));
    REQUIRE_FALSE(world.events().empty()); // the Jump of the last tick

    WorldState given = world.state();
    given.tick = 77;
    given.players[0].origin = {100.0f, 200.0f, 300.0f};
    given.players[0].velocity = {1.0f, 2.0f, 3.0f};
    given.players[0].grounded = false;
    world.restoreState(given);

    CHECK(std::memcmp(&world.state(), &given, sizeof(WorldState)) == 0);
    CHECK(world.state().tick == 77);
    CHECK(world.events().empty());
}

// Criterion R9: with teamSize 1, slot 3 is inactive and slot 5 is active.
TEST_CASE("state: the command of an inactive slot changes nothing") {
    const MapData map = flatMap();

    // The hash after 100 ticks. Slot 0 holds forward and `slot` holds `cmd`.
    const auto hashAfter = [&map](std::size_t slot, const UserCmd &cmd) {
        World world;
        loadWorld(world, map, neutralMatchConfig());
        for (int tick = 1; tick <= 100; ++tick) {
            Commands cmds{};
            cmds[0] = forwardCmd();
            cmds[slot] = cmd;
            world.tick(cmds);
        }
        return world.hash();
    };
    const UserCmd busy = moveCmd(90.0f, 1.0f, 1.0f, kButtonJump);

    CHECK(hashAfter(3, busy) == hashAfter(3, idleCmd()));
    // The same two commands on an active slot do change the hash.
    CHECK(hashAfter(5, busy) != hashAfter(5, idleCmd()));
}

// Criterion R10 and PLAN 11: invalid means NaN, a player inside a solid, or a player outside the
// map. The east wall of flat.map starts at X 1024 and the map ends at X 1040.
TEST_CASE("state: isValid is false for NaN and a player in a wall and a player outside the map") {
    const MapData map = flatMap();
    World world;
    loadWorld(world, map, neutralMatchConfig());
    CHECK(isValid(world));
    const WorldState atLoad = world.state();

    struct Row {
        const char *name;
        std::size_t slot;
        void (*edit)(PlayerState &);
        bool isValid;
    };
    const std::vector<Row> rows = {
        {"NaN in origin", 0, [](PlayerState &state) { state.origin.x = kNan; }, false},
        {"NaN in velocity", 0, [](PlayerState &state) { state.velocity.z = kNan; }, false},
        {"box in the east wall", 0,
         [](PlayerState &state) { state.origin = {1020.0f, 0.0f, 100.0f}; }, false},
        {"origin outside the map", 0,
         [](PlayerState &state) { state.origin = {5000.0f, 0.0f, 100.0f}; }, false},
        {"NaN in an inactive slot", 3, [](PlayerState &state) { state.origin.x = kNan; }, true},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        WorldState state = atLoad;
        row.edit(state.players[row.slot]);
        world.restoreState(state);
        CHECK(isValid(world) == row.isValid);
    }
}
