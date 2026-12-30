#include <doctest/doctest.h>

#include "app/match.h"
#include "app/options.h"
#include "bots/bot_team.h"
#include "bots/gunner.h"
#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "gunfight.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

using namespace p341;
using gunfight::playerOf;

namespace {

// `Match::start` loads `<assetDir>/maps/<map>.map`. This folder holds the field of the T21 tests
// with a zone, two lanes and five spawn points per side.
constexpr const char *kFieldDir = P341_SUPPORT_MAP_DIR "/../../acceptance/T22-aiming-and-gunplay";
constexpr const char *kField = "field";

constexpr std::uint64_t kSeed = 341;
constexpr int kHuman = 0;
constexpr float kLeaveDistance = 64.0f; // units from the spawn point: the player has walked away

Options optionsOf(std::string map, int teamSize, int roundsToWin, int difficultyA,
                  int difficultyB) {
    Options options;
    options.map = std::move(map);
    options.teamSize = teamSize;
    options.roundsToWin = roundsToWin;
    options.difficultyA = difficultyA;
    options.difficultyB = difficultyB;
    return options;
}

Options fieldOptions() {
    return optionsOf(kField, kMaxTeamSize, kDefaultRoundsToWin, kMaxDifficulty, kMinDifficulty);
}

void begin(Match &match, const Options &options, const char *assetDir, std::uint64_t seed,
           bool hasHuman) {
    const MatchStart start = match.start(options, assetDir, seed, hasHuman);
    INFO(start.message);
    REQUIRE(start.ok);
}

// The command that keeps the view of the human and does nothing else.
UserCmd stillCmd(const Match &match) { return senses::holdStill(match.world(), kHuman); }

// The largest horizontal distance of each slot from where it stood at the start.
class Trips {
  public:
    explicit Trips(const World &world) : start(world.state()) {}

    void add(const World &world) {
        for (std::size_t slot = 0; slot < farthest.size(); ++slot) {
            const glm::vec3 way = world.state().players[slot].origin - start.players[slot].origin;
            farthest[slot] = std::max(farthest[slot], glm::length(glm::vec2(way)));
        }
    }

    float of(int slot) const { return farthest[static_cast<std::size_t>(slot)]; }

  private:
    WorldState start;
    std::array<float, kMaxPlayers> farthest{};
};

// The most ticks that `rounds` rounds of a match take.
std::int64_t ticksOf(const World &world, int rounds) {
    const MatchConfig &config = world.config();
    return static_cast<std::int64_t>(rounds) *
           (config.freezeTicks + config.roundLimitTicks + config.roundEndTicks + 1);
}

} // namespace

// Criterion R14. The human stands still first, and then walks to the zone, so that its escort has
// to follow it.
TEST_CASE("match: with a human the bots walk and slot 0 moves by its command only") {
    constexpr int kStandTicks = 3 * kTickRate;
    constexpr int kWalkTicks = 6 * kTickRate;
    Match match;
    begin(match, fieldOptions(), kFieldDir, kSeed, true);
    const World &world = match.world();
    const WorldState before = world.state();
    Trips trips(world);
    for (int tick = 0; tick < world.config().freezeTicks; ++tick) {
        match.tick(stillCmd(match));
        trips.add(world);
    }
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(trips.of(slot) == 0.0f);
    }
    // The teams and their difficulties. The difficulties of the two teams differ.
    CHECK(match.botTeam(rounds::kTeamA).difficulty() == kMaxDifficulty);
    CHECK(match.botTeam(rounds::kTeamB).difficulty() == kMinDifficulty);
    CHECK(match.botTeam(rounds::kTeamA).humanSlot() == kHuman);
    CHECK(match.botTeam(rounds::kTeamA).escortSlot() == 1);
    CHECK(match.botTeam(rounds::kTeamB).escortSlot() == -1);

    for (int tick = 0; tick < kStandTicks; ++tick) {
        match.tick(stillCmd(match));
        trips.add(world);
    }
    CHECK(trips.of(kHuman) == 0.0f);
    CHECK(playerOf(world, kHuman).yaw == before.players[kHuman].yaw);
    for (int slot = 2; slot < kMaxPlayers; ++slot) { // slot 1 is the escort
        CAPTURE(slot);
        CHECK(trips.of(slot) > kLeaveDistance);
    }

    PathFollower human;
    human.reset(kHuman, -1);
    const std::optional<glm::vec3> zone = zoneCentre(world.map());
    REQUIRE(zone.has_value());
    for (int tick = 0; tick < kWalkTicks; ++tick) {
        match.tick(human.step(world, match.navGraph(), *zone, playerOf(world, kHuman).yaw));
        trips.add(world);
    }
    CHECK(trips.of(kHuman) > kLeaveDistance);
    CHECK(trips.of(1) > kLeaveDistance);
}

// Criterion R14. The command of a human is not read: the two matches differ in it only.
TEST_CASE("match: with no human slot 0 is a bot and the command is not read") {
    constexpr int kWalkTicks = 3 * kTickRate;
    Match match;
    Match other;
    begin(match, fieldOptions(), kFieldDir, kSeed, false);
    begin(other, fieldOptions(), kFieldDir, kSeed, false);
    const UserCmd noise = players::forwardCmd(77.0f, kButtonFire | kButtonCrouch);
    Trips trips(match.world());
    for (int tick = 0; tick < match.world().config().freezeTicks + kWalkTicks; ++tick) {
        match.tick(UserCmd{});
        other.tick(noise);
        trips.add(match.world());
    }
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(trips.of(slot) > kLeaveDistance);
    }
    CHECK(match.world().hash() == other.world().hash());
    for (const int team : {rounds::kTeamA, rounds::kTeamB}) {
        CAPTURE(team);
        CHECK(match.botTeam(team).humanSlot() == -1);
        CHECK(match.botTeam(team).escortSlot() == -1);
    }
    CHECK(match.botTeam(rounds::kTeamA).difficulty() == kMaxDifficulty);
    CHECK(match.botTeam(rounds::kTeamB).difficulty() == kMinDifficulty);
}

// Criterion R14, decision 118.
TEST_CASE("match: a solo match has no bot") {
    Options options = fieldOptions();
    options.solo = true;
    Match match;
    begin(match, options, kFieldDir, kSeed, true);
    const WorldState before = match.world().state();
    const UserCmd forward = players::forwardCmd(before.players[kHuman].yaw);
    Trips trips(match.world());
    for (int tick = 0; tick < kTickRate; ++tick) {
        match.tick(forward);
        trips.add(match.world());
    }
    CHECK(trips.of(kHuman) > kLeaveDistance);
    for (int slot = 1; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(rounds::sameBytes(playerOf(match.world(), slot),
                                before.players[static_cast<std::size_t>(slot)]));
    }
}

// Criterion R15.
TEST_CASE("headless: runHeadlessMatch stops after maxTicks and repeats with one seed") {
    constexpr std::int64_t kFewTicks = 40;
    constexpr int kPlayTicks = 20 * kTickRate; // plan.md: 20 s
    Match first;
    Match second;
    Match otherSeed;
    begin(first, fieldOptions(), kFieldDir, kSeed, false);
    begin(second, fieldOptions(), kFieldDir, kSeed, false);
    begin(otherSeed, fieldOptions(), kFieldDir, kSeed + 1, false);

    const HeadlessResult few = runHeadlessMatch(first, kFewTicks);
    CHECK(few.ticks == kFewTicks);
    CHECK(few.winner == -1);
    CHECK(few.valid);
    CHECK(first.world().state().tick == static_cast<std::uint64_t>(kFewTicks));

    // The next call goes on with the match and counts its own ticks. One run in two parts gives
    // the state of one run in one part.
    const std::int64_t all = first.world().config().freezeTicks + kPlayTicks;
    CHECK(runHeadlessMatch(first, all - kFewTicks).ticks == all - kFewTicks);
    const HeadlessResult whole = runHeadlessMatch(second, all);
    CHECK(whole.ticks == all);
    CHECK(whole.winner == -1);
    CHECK(whole.valid);
    static_cast<void>(runHeadlessMatch(otherSeed, all));
    CHECK(second.world().state().tick == static_cast<std::uint64_t>(all));
    CHECK(first.world().hash() == second.world().hash());
    CHECK(otherSeed.world().hash() != second.world().hash());
}

// Criterion R15, the end of a match.
TEST_CASE("headless: runHeadlessMatch stops at the end of the match and names the winner") {
    constexpr int kTeamSize = 2;
    constexpr int kMostRounds = 5; // one point ends the match. The other rounds can be draws
    Match match;
    begin(match, optionsOf(kField, kTeamSize, 1, kMaxDifficulty, kMinDifficulty), kFieldDir, kSeed,
          false);
    const HeadlessResult result = runHeadlessMatch(match, ticksOf(match.world(), kMostRounds));
    const WorldState &state = match.world().state();
    CHECK(result.valid);
    CHECK(state.phase == MatchPhase::MatchEnd);
    CHECK(result.ticks == static_cast<std::int64_t>(state.tick));
    CHECK(result.ticks > 0);
    REQUIRE(result.winner >= rounds::kTeamA);
    REQUIRE(result.winner <= rounds::kTeamB);
    CHECK(state.roundsWon[static_cast<std::size_t>(result.winner)] == 1);
    CHECK(state.roundsWon[static_cast<std::size_t>(1 - result.winner)] == 0);
}

// Criterion R13. The real map and the default config.
TEST_CASE("match: ten bots on arena01 never press walk or crouch") {
    constexpr int kRunTicks = 60 * kTickRate; // plan.md: 60 s
    // PLAN 9: bots zoom and use skills from T30 on.
    constexpr unsigned kAllowed = kButtonFire | kButtonJump | kButtonReload | kButtonZoom |
                                  kButtonSkillMovement | kButtonSkillControl | kButtonSkillProtect;
    Options options;
    Match match;
    begin(match, options, P341_ASSET_DIR, kSeed, false);
    const World &world = match.world();
    unsigned pressed = 0;
    int crouchedTicks = 0;
    int invalidTicks = 0;
    for (int tick = 0; tick < kRunTicks; ++tick) {
        match.tick(UserCmd{});
        invalidTicks += isValid(world) ? 0 : 1;
        for (const PlayerState &player : world.state().players) {
            pressed |= player.lastButtons;
            crouchedTicks += player.crouched ? 1 : 0;
        }
    }
    CHECK((pressed & ~kAllowed) == 0);
    CHECK(crouchedTicks == 0);
    CHECK(invalidTicks == 0);
    // The run had a fight.
    CHECK((pressed & kButtonFire) != 0);
}

// Criterion A5. The `debug` preset leaves the suite `slow` out. `ticksOf` ends a match that no team
// wins, and the test then fails for its seed.
TEST_CASE("match: difficulty 5 wins at least 18 of 20 matches against difficulty 1" *
          doctest::test_suite("slow")) {
    constexpr int kMatches = 20;                  // PLAN 12, T22: the seeds 1 to 20
    constexpr int kFewestWins = 18;               // PLAN 12, T22
    constexpr int kRoundsToWin = 4;               // PLAN 12, T22
    constexpr int kMostRounds = 5 * kRoundsToWin; // two teams need at most 7, the rest are draws
    int wins = 0;
    for (int seed = 1; seed <= kMatches; ++seed) {
        CAPTURE(seed);
        Match match;
        begin(match,
              optionsOf(Options{}.map, kDefaultTeamSize, kRoundsToWin, kMaxDifficulty,
                        kMinDifficulty),
              P341_ASSET_DIR, static_cast<std::uint64_t>(seed), false);
        REQUIRE(match.botTeam(rounds::kTeamA).humanSlot() == -1);
        const HeadlessResult result = runHeadlessMatch(match, ticksOf(match.world(), kMostRounds));
        CHECK(result.valid);
        CHECK(result.winner != -1);
        CHECK(match.world().state().phase == MatchPhase::MatchEnd);
        wins += result.winner == rounds::kTeamA ? 1 : 0;
    }
    MESSAGE("team A won " << wins << " of " << kMatches << " matches");
    CHECK(wins >= kFewestWins);
}
