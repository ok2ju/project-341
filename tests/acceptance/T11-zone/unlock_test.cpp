#include <doctest/doctest.h>

#include "zone.h"

#include <algorithm>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace zone;

// Criterion R1 (PLAN 8, ADR 6.7, decision 129), the Interface rule "after load" and the worry "a
// counter gains on the unlock tick or one tick late". Slot 0 is in the zone from the first tick.
// `T` is `roundTimer` after the tick.
TEST_CASE("unlock: the zone unlocks on the tick that brings roundTimer to zoneUnlockTicks") {
    const int ticksAfterUnlock = 10; // below kLongWin, so the round goes on
    const MapData map = zoneMap(1);
    for (const int freezeTicks : {0, kFreeze}) {
        CAPTURE(freezeTicks);
        MatchConfig config = zoneConfig();
        config.freezeTicks = freezeTicks;
        World world;
        loadWorld(world, map, config);
        CHECK(world.state().zoneCounter == Score{0, 0});
        CHECK_FALSE(world.state().zoneUnlocked);
        CHECK(holderOf(world) == kNobody);
        putIn(world, kMover);

        for (int tick = 1; tick <= freezeTicks; ++tick) {
            CAPTURE(tick);
            idle(world, 1);
            REQUIRE(world.state().phase == MatchPhase::Freeze);
            CHECK(unlockEvents(world).empty());
            CHECK_FALSE(world.state().zoneUnlocked);
            CHECK(world.state().zoneCounter == Score{0, 0});
        }

        for (int timer = 1; timer <= kUnlock + ticksAfterUnlock; ++timer) {
            CAPTURE(timer);
            idle(world, 1);
            REQUIRE(world.state().phase == MatchPhase::Playing);
            REQUIRE(world.state().roundTimer == timer);
            // False after T 1 and 2, true from T 3 on.
            CHECK(world.state().zoneUnlocked == (timer >= kUnlock));
            // Exactly one event with default fields on T 3, none on any other tick.
            CHECK(unlockEvents(world) == (timer == kUnlock ? "ZoneUnlock" : ""));
            // {0, 0} up to T 3, {1, 0} after T 4, then 1 more per tick.
            const int gained = std::max(timer - kUnlock, 0);
            CHECK(world.state().zoneCounter == Score{gained, 0});
            CHECK(holderOf(world) == (gained > 0 ? kTeamA : kNobody));
        }
    }
}

// Criterion R5 (PLAN 8, decision 157, ADR 8, choice 5) and the worry "a zone field keeps its value
// over a round start". Team A wins round 1 by the zone. With a freeze the first tick of round 2 is
// a Freeze tick, on which only the round start can reset `zoneHolder`.
TEST_CASE("unlock: RoundEnd keeps the zone fields and the round start resets them") {
    const MapData map = zoneMap(1);
    for (const int freezeTicks : {0, kFreeze}) {
        CAPTURE(freezeTicks);
        MatchConfig config = zoneConfig(kShortWin);
        config.freezeTicks = freezeTicks;
        config.roundEndTicks = kRoundEnd;
        World world;
        loadWorld(world, map, config);
        putIn(world, kMover);
        enterPlaying(world);
        idle(world, kUnlock + kShortWin - 1); // up to the tick with T `U + W`
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        REQUIRE(world.state().lastResult == RoundResult::TeamA);

        // Slot 0 is still in the zone.
        for (int tick = 1; tick <= kRoundEnd; ++tick) {
            CAPTURE(tick);
            idle(world, 1);
            REQUIRE(world.state().phase == MatchPhase::RoundEnd);
            CHECK(world.state().zoneCounter == Score{kShortWin, 0});
            CHECK(world.state().zoneUnlocked);
            CHECK(holderOf(world) == kTeamA);
            CHECK(unlockEvents(world).empty());
        }

        idle(world, 1); // the first tick of round 2
        REQUIRE(world.state().phase ==
                (freezeTicks > 0 ? MatchPhase::Freeze : MatchPhase::Playing));
        CHECK(world.state().zoneCounter == Score{0, 0});
        CHECK_FALSE(world.state().zoneUnlocked);
        CHECK(holderOf(world) == kNobody);
        CHECK(unlockEvents(world).empty());

        // Round 2 unlocks again on its tick with T `U`: the rest of the freeze, then `U` Playing
        // ticks, less the tick above.
        const int ticksToUnlock = freezeTicks + kUnlock - 1;
        for (int tick = 1; tick <= ticksToUnlock; ++tick) {
            CAPTURE(tick);
            idle(world, 1);
            const bool isUnlockTick = tick == ticksToUnlock;
            CHECK(unlockEvents(world) == (isUnlockTick ? "ZoneUnlock" : ""));
            CHECK(world.state().zoneUnlocked == isUnlockTick);
        }
        CHECK(world.state().roundTimer == kUnlock);
        CHECK(world.state().roundsWon == Score{1, 0});
    }
}

// Criterion A4 and the worry "zoneWinTicks 0 or solo still unlocks or wins". Slot 0 is in the zone
// on every tick.
TEST_CASE("off: with zoneWinTicks 0 or with solo the zone never unlocks or gains or wins") {
    struct Row {
        std::string name;
        int zoneWinTicks;
        bool solo;
    };
    const std::vector<Row> rows = {
        {"zoneWinTicks 0", 0, false},
        {"solo with zoneWinTicks 4", kShortWin, true},
    };
    const int quietTicks = kUnlock + 50;
    const int restoredTicks = 10;
    const MapData map = zoneMap(1);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = zoneConfig(row.zoneWinTicks);
        config.solo = row.solo;
        World world;
        loadWorld(world, map, config);
        putIn(world, kMover);
        // True when the last tick left the zone fields at these values and decided nothing.
        const auto isQuiet = [&world](Score zoneCounter, bool zoneUnlocked) {
            const WorldState &state = world.state();
            return state.zoneCounter == zoneCounter && state.zoneUnlocked == zoneUnlocked &&
                   holderOf(world) == kNobody && unlockEvents(world).empty() &&
                   state.phase == MatchPhase::Playing && state.lastResult == RoundResult::None &&
                   state.roundsWon == Score{0, 0};
        };

        BrokenTicks changed;
        for (int tick = 1; tick <= quietTicks; ++tick) {
            idle(world, 1);
            changed.add(tick, !isQuiet({0, 0}, false));
        }
        CAPTURE(changed.firstTick);
        CHECK(changed.count == 0);
        CHECK(world.state().zoneCounter == Score{0, 0});
        CHECK_FALSE(world.state().zoneUnlocked);
        CHECK(world.state().phase == MatchPhase::Playing);

        // A state on which a zone that is on gains and then wins: unlocked, team A alone in the
        // zone, one tick below `W`. With the zone off a tick changes no zone field. With solo
        // `roundTimer` stands still, so only this state can show a zone that ignores solo.
        const Score restored{kShortWin - 1, 0};
        restoreZone(world, kUnlock + 1, restored);
        BrokenTicks acted;
        for (int tick = 1; tick <= restoredTicks; ++tick) {
            idle(world, 1);
            acted.add(tick, !isQuiet(restored, true));
        }
        CAPTURE(acted.firstTick);
        CHECK(acted.count == 0);
        CHECK(world.state().zoneCounter == restored);
        CHECK(world.state().lastResult == RoundResult::None);
    }
}
