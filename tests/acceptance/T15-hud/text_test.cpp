#include <doctest/doctest.h>

#include "huds.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;

namespace {

// Test inputs for the limits of the config. Whole seconds, so that a timer one tick off a second
// shows whether the clock rounds up.
constexpr int kFreeze = 3 * kTickRate;
constexpr int kUnlock = 30 * kTickRate;
constexpr int kZoneWin = 10 * kTickRate;
constexpr int kRoundLimit = 90 * kTickRate;

// 3v3: slots 0 to 2 and 5 to 7 are active.
MatchConfig textConfig() {
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 3;
    config.freezeTicks = kFreeze;
    config.zoneUnlockTicks = kUnlock;
    config.zoneWinTicks = kZoneWin;
    config.roundLimitTicks = kRoundLimit;
    return config;
}

void inFreeze(WorldState &state, int32_t phaseTimer) {
    state.phase = MatchPhase::Freeze;
    state.phaseTimer = phaseTimer;
    state.roundTimer = 0;
}

void inPlaying(WorldState &state, int32_t roundTimer) {
    state.phase = MatchPhase::Playing;
    state.phaseTimer = roundTimer;
    state.roundTimer = roundTimer;
}

// Playing after the unlock. The counters are 24.96 % and 99.92 % of kZoneWin.
void unlockZone(WorldState &state, uint8_t holder) {
    inPlaying(state, kUnlock + kTickRate);
    state.zoneUnlocked = true;
    state.zoneHolder = holder;
    state.zoneCounter = {312, 1249};
}

void keepConfig(MatchConfig & /*config*/) {}

struct Row {
    std::string name;
    std::function<void(MatchConfig &)> setConfig; // applied to `textConfig()`
    std::function<void(WorldState &)> setState;   // applied to the state after `load`, in Playing
    int viewSlot;
    HudElement element;
    std::string texts; // the texts of the element, joined with " | ". Empty: not shown
};

} // namespace

// Criterion R1 (PLAN 10 "HUD", ADR 10 rules 2 and 4), and the worries "the HUD shows slot 0 when
// the view slot is another one", "the timer rounds down or counts the wrong phase", "the alive
// count includes dead or inactive players" and "the zone text ignores the holder". Index 1 of
// `magazine` and `reserve` holds other numbers than index 0: the HUD reads index 0.
TEST_CASE("texts: each element shows the values of the state for the view slot (table: 21 rows)") {
    const std::vector<Row> rows = {
        {"the health of the view slot", keepConfig,
         [](WorldState &state) {
             scene::playerOf(state, 0).health = 73;
             scene::playerOf(state, 5).health = 41;
         },
         0, HudElement::Health, "73"},
        {"the health of view slot 5", keepConfig,
         [](WorldState &state) {
             scene::playerOf(state, 0).health = 73;
             scene::playerOf(state, 5).health = 41;
         },
         5, HudElement::Health, "41"},
        {"the health of a dead view slot", keepConfig,
         [](WorldState &state) {
             scene::playerOf(state, 0).alive = false;
             scene::playerOf(state, 0).health = 0;
         },
         0, HudElement::Health, "0"},
        {"the ammunition with an infinite reserve", keepConfig,
         [](WorldState &state) {
             scene::playerOf(state, 0).magazine = {17, 99};
             scene::playerOf(state, 0).reserve = {kInfiniteReserve, 88};
         },
         0, HudElement::Ammo, "17"},
        {"the ammunition with a finite reserve", keepConfig,
         [](WorldState &state) {
             scene::playerOf(state, 0).magazine = {5, 99};
             scene::playerOf(state, 0).reserve = {90, 88};
         },
         0, HudElement::Ammo, "5 / 90"},
        {"the ammunition with nothing left", keepConfig,
         [](WorldState &state) {
             scene::playerOf(state, 0).magazine = {0, 99};
             scene::playerOf(state, 0).reserve = {0, 88};
         },
         0, HudElement::Ammo, "0 / 0"},
        {"the ammunition of view slot 5", keepConfig,
         [](WorldState &state) {
             scene::playerOf(state, 0).magazine = {17, 99};
             scene::playerOf(state, 0).reserve = {kInfiniteReserve, 88};
             scene::playerOf(state, 5).magazine = {7, 99};
             scene::playerOf(state, 5).reserve = {21, 88};
         },
         5, HudElement::Ammo, "7 / 21"},
        // 126 ticks of the freeze are left: 1.008 seconds.
        {"the timer in Freeze", keepConfig,
         [](WorldState &state) { inFreeze(state, kFreeze - kTickRate - 1); }, 0,
         HudElement::RoundTimer, "0:02"},
        // 10001 ticks of the round are left: 80.008 seconds.
        {"the timer in Playing with a round limit", keepConfig,
         [](WorldState &state) { inPlaying(state, (10 * kTickRate) - 1); }, 0,
         HudElement::RoundTimer, "1:21"},
        {"the timer in RoundEnd", keepConfig,
         [](WorldState &state) {
             inPlaying(state, (10 * kTickRate) - 1);
             state.phase = MatchPhase::RoundEnd;
             state.phaseTimer = 5;
         },
         0, HudElement::RoundTimer, "1:21"},
        // 1001 ticks of the round have run: 8.008 seconds.
        {"the timer in Playing with no round limit",
         [](MatchConfig &config) { config.roundLimitTicks = 0; },
         [](WorldState &state) { inPlaying(state, (8 * kTickRate) + 1); }, 0,
         HudElement::RoundTimer, "0:09"},
        {"the score", keepConfig, [](WorldState &state) { state.roundsWon = {3, 12}; }, 0,
         HudElement::RoundScore, "3 | 12"},
        // Slots 3 and 8 are inactive, and `alive` is set for them.
        {"the alive count without dead and inactive players", keepConfig,
         [](WorldState &state) {
             for (const int slot : {1, 6, 7}) {
                 REQUIRE(scene::playerOf(state, slot).active);
                 scene::playerOf(state, slot).alive = false;
             }
             for (const int slot : {3, 8}) {
                 REQUIRE_FALSE(scene::playerOf(state, slot).active);
                 scene::playerOf(state, slot).alive = true;
             }
         },
         0, HudElement::AliveCount, "2 | 1"},
        {"the alive count of full teams", keepConfig, [](WorldState &) {}, 0,
         HudElement::AliveCount, "3 | 3"},
        // 2501 ticks to the unlock are left: 20.008 seconds.
        {"the zone locked in Playing", keepConfig,
         [](WorldState &state) { inPlaying(state, (10 * kTickRate) - 1); }, 0, HudElement::Zone,
         "LOCKED 0:21 | 0% | 0%"},
        {"the zone locked in Freeze", keepConfig,
         [](WorldState &state) { inFreeze(state, kTickRate); }, 0, HudElement::Zone,
         "LOCKED 0:30 | 0% | 0%"},
        {"the zone open", keepConfig, [](WorldState &state) { unlockZone(state, kNone); }, 0,
         HudElement::Zone, "OPEN | 24% | 99%"},
        {"the zone held by team A", keepConfig, [](WorldState &state) { unlockZone(state, 0); }, 0,
         HudElement::Zone, "TEAM A | 24% | 99%"},
        {"the zone held by team B", keepConfig, [](WorldState &state) { unlockZone(state, 1); }, 0,
         HudElement::Zone, "TEAM B | 24% | 99%"},
        {"the zone with a full counter", keepConfig,
         [](WorldState &state) {
             unlockZone(state, 1);
             state.zoneCounter = {0, kZoneWin};
         },
         0, HudElement::Zone, "TEAM B | 0% | 100%"},
        {"the zone off", [](MatchConfig &config) { config.zoneWinTicks = 0; }, [](WorldState &) {},
         0, HudElement::Zone, ""},
    };
    REQUIRE(rows.size() == 21U);

    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = textConfig();
        row.setConfig(config);
        WorldState state = loadedState(config);
        inPlaying(state, kTickRate);
        row.setState(state);

        const HudLayout layout = layoutOf(state, config, row.viewSlot, kDesignSize);

        CHECK(textsOf(layout, row.element) == row.texts);
    }
}

// Criterion R1, `clockText`, and the worry "the timer rounds down".
TEST_CASE("texts: clockText rounds the seconds up and shows them as m:ss (table: 11 values)") {
    struct Clock {
        int32_t ticks;
        std::string text;
    };
    const std::vector<Clock> clocks = {
        {0, "0:00"},
        {1, "0:01"},
        {kTickRate, "0:01"},
        {kTickRate + 1, "0:02"},
        {59 * kTickRate, "0:59"},
        {(59 * kTickRate) + 1, "1:00"},
        {60 * kTickRate, "1:00"},
        {90 * kTickRate, "1:30"},
        {600 * kTickRate, "10:00"},
        {-1, "0:00"},
        {-kTickRate, "0:00"},
    };

    for (const Clock &clock : clocks) {
        CAPTURE(clock.ticks);
        CHECK(clockText(clock.ticks) == clock.text);
    }
}
