#include <doctest/doctest.h>

#include "huds.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;

namespace {

// The largest values of the rule "On screen" of plan.md.
constexpr int32_t kLargestCount = 999; // magazine, reserve, kills and deaths
constexpr int32_t kLargestScore = 99;  // roundsWon

constexpr int kViewSlot = 0;

// "Those seven" of plan.md, in the order of `HudElement`.
constexpr const char *kSeven = "Crosshair Health Ammo RoundTimer RoundScore AliveCount Zone";

struct Row {
    std::string name;
    MatchConfig config;
    WorldState state;
    HudState hud;
    std::string shown; // the elements that must be shown, and no other
};

// Playing on its first tick, which gives the longest clock texts, with the largest values in every
// player and in the score.
WorldState playingState(const MatchConfig &config) {
    WorldState state = loadedState(config);
    for (PlayerState &player : state.players) {
        player.health = kFullHealth;
        player.magazine[0] = kLargestCount;
        player.reserve[0] = kLargestCount;
        player.kills = kLargestCount;
        player.deaths = kLargestCount;
    }
    state.roundsWon = {kLargestScore, kLargestScore};
    state.phase = MatchPhase::Playing;
    state.phaseTimer = 1;
    state.roundTimer = 1;
    return state;
}

// A full kill feed of the longest line, "Player 10 > Player 5 (head)", and the hit marker on.
HudState fullHud() {
    HudState hud;
    for (KillFeedRow &row : hud.feed) {
        row.killer = static_cast<uint8_t>(kMaxPlayers - 1);
        row.victim = static_cast<uint8_t>(kMaxTeamSize - 1);
        row.zone = HitZone::Head;
        row.ticksLeft = kKillFeedTicks;
    }
    hud.feedCount = kMaxKillFeedRows;
    hud.hitMarkerTicks = kHitMarkerTicks;
    hud.hitMarkerZone = HitZone::Head;
    return hud;
}

// The states of criterion A1.
std::vector<Row> rows() {
    const MatchConfig config = matchConfig();
    std::vector<Row> table;

    const WorldState loaded = loadedState(config);
    REQUIRE(scene::activeSlots(loaded).size() == static_cast<std::size_t>(kMaxPlayers));
    REQUIRE(scene::playerOf(loaded, kViewSlot).alive);
    REQUIRE(loaded.phase == MatchPhase::Freeze);
    table.push_back({"Freeze after load", config, loaded, {}, kSeven});

    // The view slot in the air at the speed of the full spread: the widest crosshair.
    WorldState largest = playingState(config);
    PlayerState &viewer = scene::playerOf(largest, kViewSlot);
    viewer.grounded = false;
    viewer.velocity = {kSpreadSpeedMax, 0.0f, 0.0f};
    viewer.origin.z += 64.0f;
    table.push_back(
        {"Playing with the zone locked and the largest values and a full feed and the marker",
         config, largest, fullHud(),
         "Crosshair HitMarker Health Ammo RoundTimer RoundScore AliveCount Zone KillFeed"});

    for (const int holder : {rounds::kTeamA, rounds::kTeamB, zone::kNobody}) {
        WorldState unlocked = playingState(config);
        unlocked.phaseTimer = config.zoneUnlockTicks;
        unlocked.roundTimer = config.zoneUnlockTicks;
        unlocked.zoneUnlocked = true;
        unlocked.zoneCounter = {config.zoneWinTicks, config.zoneWinTicks};
        unlocked.zoneHolder = static_cast<uint8_t>(holder);
        table.push_back({"Playing with the zone unlocked and full counters and the holder " +
                             std::to_string(holder),
                         config,
                         unlocked,
                         {},
                         kSeven});
    }

    WorldState dead = playingState(config);
    scene::playerOf(dead, kViewSlot).alive = false;
    scene::playerOf(dead, kViewSlot).health = 0;
    table.push_back({"Playing with a dead view slot",
                     config,
                     dead,
                     {},
                     "Health RoundTimer RoundScore AliveCount Zone"});

    for (const RoundResult result : {RoundResult::TeamA, RoundResult::TeamB, RoundResult::Draw}) {
        WorldState ended = playingState(config);
        ended.phase = MatchPhase::RoundEnd;
        ended.lastResult = result;
        table.push_back({std::string("RoundEnd with the result ") + rounds::name(result),
                         config,
                         ended,
                         {},
                         std::string(kSeven) + " RoundBanner"});
    }

    // The feed and the marker are on, and MatchEnd still shows the scoreboard only.
    WorldState matchEnd = playingState(config);
    matchEnd.phase = MatchPhase::MatchEnd;
    matchEnd.lastResult = RoundResult::TeamA;
    matchEnd.roundsWon = {kLargestScore, kLargestScore - 1};
    table.push_back({"MatchEnd with 10 players and the largest values", config, matchEnd, fullHud(),
                     "Scoreboard"});

    // The zone and the round limit stay on in the config: `solo` alone hides the round elements.
    MatchConfig soloConfig = config;
    soloConfig.solo = true;
    WorldState solo = loadedState(soloConfig);
    REQUIRE(scene::activeSlots(solo).size() == 1U);
    solo.phase = MatchPhase::Playing;
    solo.phaseTimer = 1;
    table.push_back({"solo", soloConfig, solo, {}, "Crosshair Health Ammo"});

    return table;
}

} // namespace

// Criterion A1 (PLAN 11, ADR 13), and the worries "an element leaves the screen at 3440x1440 or at
// 1280x720 with the largest numbers", "a long kill feed line or a 10-row scoreboard runs off an
// edge", "an element is missing and the test still passes on an empty list" and "the bounds of an
// element do not cover its items".
TEST_CASE("layout: every element stays on screen at the four sizes and each state shows its "
          "elements and no other (table: 11 states and 4 sizes)") {
    const std::vector<Row> table = rows();
    REQUIRE(table.size() == 11U);

    for (const Row &row : table) {
        for (const Size size : kSizes) {
            CAPTURE(row.name);
            const std::string window = text(size);
            CAPTURE(window);

            const HudLayout layout = layoutOf(row.state, row.config, kViewSlot, size, row.hud);

            CHECK(shownElements(layout) == row.shown);
            REQUIRE(rangeErrors(layout) == "");
            CHECK(offScreen(layout, size) == "");
            CHECK(boundsErrors(layout) == "");
        }
    }
}
