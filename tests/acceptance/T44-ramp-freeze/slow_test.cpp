#include <doctest/doctest.h>

#include "ramps.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <random>
#include <string>

using namespace p341;
using namespace movement;
using namespace players;
using namespace ramps;

// Criterion A3 and the worry "the slow cases pass on the code without the rule". Ten players get
// seeded random input on ramps. A slide on a ramp that a second surface stops can end just behind
// the slope plane (the ticket). Every seed below gives an invalid tick on cf9713e, the code
// without the rule. The test table of the ticket holds the tick of each.

namespace {

constexpr std::uint32_t kMaxHoldTicks = 125;

// Seeded random commands for all 10 slots, as the smoke test of T07: each slot holds one random
// command for 1 to 125 ticks, then draws the next one.
class RandomInput {
  public:
    explicit RandomInput(std::uint32_t seed) : generator(seed) {}

    // The commands of the next tick.
    Commands next() {
        Commands cmds{};
        for (std::size_t slot = 0; slot < cmds.size(); ++slot) {
            if (ticksLeft[slot] == 0) {
                held[slot] = randomCmd();
                ticksLeft[slot] = 1 + raw() % kMaxHoldTicks;
            }
            --ticksLeft[slot];
            cmds[slot] = held[slot];
        }
        return cmds;
    }

  private:
    // std::uniform_real_distribution gives other numbers on another platform. The raw output of
    // std::mt19937 does not.
    std::uint32_t raw() { return static_cast<std::uint32_t>(generator()); }

    // 0 <= unit < 1
    float unit() { return static_cast<float>(static_cast<double>(raw()) / 4294967296.0); }

    // -1, 0 or 1
    float axis() { return static_cast<float>(raw() % 3) - 1.0f; }

    std::uint16_t button(std::uint16_t bit) { return raw() % 2 == 1 ? bit : std::uint16_t{0}; }

    // One draw per statement, so the order of the draws is the same with every compiler.
    UserCmd randomCmd() {
        UserCmd cmd{};
        cmd.yaw = unit() * 360.0f - 180.0f;
        cmd.pitch = unit() * 178.0f - 89.0f;
        cmd.forward = axis();
        cmd.right = axis();
        const std::uint16_t jump = button(kButtonJump);
        const std::uint16_t crouch = button(kButtonCrouch);
        const std::uint16_t walk = button(kButtonWalk);
        cmd.buttons = static_cast<std::uint16_t>(jump | crouch | walk);
        return cmd;
    }

    std::mt19937 generator;
    Commands held{};
    std::array<std::uint32_t, kMaxPlayers> ticksLeft{};
};

// --- The maps ------------------------------------------------------------------------------------

constexpr float kRampSize = 320.0f; // a ramp is a square on the floor and rises toward +X
constexpr float kRampPitch = 400.0f;
constexpr int kRampColumns = 5;

// A post is a square column from the floor to above every ramp.
constexpr float kPostHalfWidth = 8.0f;
constexpr float kPostTop = 500.0f;
constexpr float kFirstPost = 64.0f; // from the low corner of the ramp, on X and Y
constexpr float kPostPitch = 96.0f;
constexpr int kPostsPerRow = 3;

// Every ticks of this number, each player goes back to its start, at rest. So the players stay on
// the ramps and near the second surface.
constexpr int kEpisodeTicks = 500;

struct Field {
    MapData map;
    std::array<glm::vec3, kMaxPlayers> starts{}; // by slot
};

// A wedge with its low corner at `low`. Its slope has `degrees` and its high end is a wall.
std::string rampBrush(glm::vec2 low, float degrees) {
    const float height = kRampSize * std::tan(glm::radians(degrees));
    const glm::vec3 lowSouth(low.x, low.y, 0.0f);
    const glm::vec3 lowNorth(low.x, low.y + kRampSize, 0.0f);
    const glm::vec3 highSouth(low.x + kRampSize, low.y, 0.0f);
    const glm::vec3 highNorth(low.x + kRampSize, low.y + kRampSize, 0.0f);
    const glm::vec3 up(0.0f, 0.0f, height);
    return brush({{lowSouth, highSouth, lowNorth},
                  {highSouth, highSouth + up, highNorth},
                  {lowSouth, highSouth + up, highSouth},
                  {lowNorth, highNorth, highNorth + up},
                  {lowSouth, lowNorth, highSouth + up}},
                 glm::vec3(low.x + kRampSize * 0.75f, low.y + kRampSize * 0.5f, height * 0.25f));
}

std::string post(glm::vec2 at) {
    return box({at.x - kPostHalfWidth, at.y - kPostHalfWidth, 0.0f},
               {at.x + kPostHalfWidth, at.y + kPostHalfWidth, kPostTop});
}

// The room of flat.map with `brushes` and five spawn points per side, south and north of the
// ramps. The player of each slot starts at rest on the surface below `at[slot]`.
Field fieldOf(const std::string &brushes, const std::array<glm::vec2, kMaxPlayers> &at) {
    std::string spawns;
    for (int i = 0; i < kMaxTeamSize; ++i) {
        const float x = kRampPitch * static_cast<float>(i - kMaxTeamSize / 2);
        spawns += spawn({x, -700.0f, 24.0f}, 90.0f, 0) + spawn({x, 700.0f, 24.0f}, 270.0f, 1);
    }
    Field field{.map = parsed(entity("worldspawn", "", roomBrushes() + brushes) + spawns)};
    for (std::size_t slot = 0; slot < at.size(); ++slot) {
        const Contact below =
            touchBelow(field.map, at[slot].x, at[slot].y, kPlayerMins, kPlayerMaxs);
        field.starts[slot] = below.origin + (below.normal * kTraceStopDistance);
    }
    return field;
}

// Ten ramps of 15 to 43 degrees in two rows, each with nine posts and one player. The ramps are 80
// units apart, so a player meets no other player in most episodes.
Field postField() {
    constexpr float kLowDegrees = 15.0f;
    constexpr float kHighDegrees = 43.0f;
    constexpr float kNorthRowY = 80.0f;
    constexpr float kSouthRowY = -400.0f;

    std::string brushes;
    std::array<glm::vec2, kMaxPlayers> at{};
    for (int ramp = 0; ramp < kMaxPlayers; ++ramp) {
        const float degrees = kLowDegrees + (kHighDegrees - kLowDegrees) *
                                                static_cast<float>(ramp) /
                                                static_cast<float>(kMaxPlayers - 1);
        const int column = ramp % kRampColumns;
        const glm::vec2 low(kRampPitch * static_cast<float>(column - kRampColumns / 2) -
                                kRampSize * 0.5f,
                            ramp < kRampColumns ? kNorthRowY : kSouthRowY);
        brushes += rampBrush(low, degrees);
        for (int i = 0; i < kPostsPerRow * kPostsPerRow; ++i) {
            brushes +=
                post(low + kFirstPost + kPostPitch * glm::vec2(i % kPostsPerRow, i / kPostsPerRow));
        }
        // In the middle of four posts.
        at[static_cast<std::size_t>(ramp)] = low + kFirstPost + kPostPitch * 0.5f;
    }
    return fieldOf(brushes, at);
}

// One ramp of 30 degrees with no post. The ten players start on it in two rows, 10 units apart.
Field crowdField() {
    constexpr float kDegrees = 30.0f;
    constexpr float kSpacing = 40.0f;
    constexpr float kFirstRowX = 140.0f; // from the low corner of the ramp

    const glm::vec2 low(-kRampSize * 0.5f);
    std::array<glm::vec2, kMaxPlayers> at{};
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        const float row = static_cast<float>(slot / kMaxTeamSize);
        const float column = static_cast<float>(slot % kMaxTeamSize - kMaxTeamSize / 2);
        at[static_cast<std::size_t>(slot)] =
            low + glm::vec2(kFirstRowX + kSpacing * row, kRampSize * 0.5f + kSpacing * column);
    }
    return fieldOf(rampBrush(low, kDegrees), at);
}

// --- The run -------------------------------------------------------------------------------------

void placeAtStarts(World &world, const Field &field) {
    WorldState state = world.state();
    for (std::size_t slot = 0; slot < field.starts.size(); ++slot) {
        PlayerState &player = state.players[slot];
        player.origin = field.starts[slot];
        player.velocity = glm::vec3(0.0f);
        player.grounded = true;
        player.crouched = false;
    }
    world.restoreState(state);
}

// `ticks` ticks of the random input of `seed` for ten players. Returns the first tick after which
// the world is not valid, or 0.
int firstInvalidTick(const Field &field, std::uint32_t seed, int ticks) {
    MatchConfig config = neutralMatchConfig();
    config.teamSize = kMaxTeamSize;
    World world;
    loadWorld(world, field.map, config);
    placeAtStarts(world, field);
    REQUIRE(isValid(world));

    RandomInput input(seed);
    for (int tick = 1; tick <= ticks; ++tick) {
        if (tick % kEpisodeTicks == 0) {
            placeAtStarts(world, field);
        }
        world.tick(input.next());
        if (!isValid(world)) {
            return tick;
        }
    }
    return 0;
}

} // namespace

// 200,000 ticks for each seed. On cf9713e every seed freezes one player before the last tick.
constexpr int kTicks = 200'000;

// Case 1: a post is the second surface. On cf9713e the frozen player of each seed stands at the
// stop distance from a post, and no other player is nearer than 250 units.
TEST_CASE("freeze: random input for one player per ramp between posts causes no invalid tick" *
          doctest::test_suite("slow")) {
    const Field field = postField();
    for (const std::uint32_t seed : {2U, 9U, 22U, 26U, 29U, 34U, 37U, 55U}) {
        CAPTURE(seed);
        CHECK(firstInvalidTick(field, seed, kTicks) == 0);
    }
}

// Case 2: another player is the second surface. On cf9713e the frozen player of each seed stands
// at the stop distance from the box of another player or nearer.
TEST_CASE("freeze: random input for ten players on one ramp with no post causes no invalid tick" *
          doctest::test_suite("slow")) {
    const Field field = crowdField();
    for (const std::uint32_t seed : {9U, 14U, 21U, 23U, 24U, 27U, 37U, 46U}) {
        CAPTURE(seed);
        CHECK(firstInvalidTick(field, seed, kTicks) == 0);
    }
}
