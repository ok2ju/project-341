#include <doctest/doctest.h>

#include "team_view.h"

#include "app/input.h"
#include "app/loop.h"
#include "sim/user_cmd.h"
#include "sim/world.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

using namespace p341;

namespace {

constexpr int kTeamSize = 2;

// The room with two spawn points per side. Each one has an angle of its own.
MapData angleMap() {
    std::string spawns;
    for (int index = 0; index < kTeamSize; ++index) {
        const float y = 64.0f * static_cast<float>(index);
        const float turn = 30.0f * static_cast<float>(index);
        spawns += movement::spawn({-512.0f, y, 24.0f}, 20.0f + turn, 0);
        spawns += movement::spawn({512.0f, y, 24.0f}, 200.0f + turn, 1);
    }
    return movement::parsed(movement::entity("worldspawn", "", movement::roomBrushes()) + spawns);
}

std::string text(const std::optional<ViewAngles> &view) {
    return view ? movement::num(view->yaw) + " " + movement::num(view->pitch) : "empty";
}

} // namespace

// Criterion R4 (owner answer 5). A match to 3 points swaps the sides after the second point
// (PLAN 8), so its rounds 1 and 2 and its rounds 3 and 4 have different spawn points. Every command
// has another view than the spawn points, and the state holds the view of the command.
TEST_CASE("round start view: the first tick of each round gives the angle of the spawn point and "
          "every other tick gives nothing (table: with and without a freeze)") {
    constexpr int kRoundsToWin = 3;
    const std::vector<int> winners = {rounds::kTeamA, rounds::kTeamB, rounds::kTeamA,
                                      rounds::kTeamA};
    UserCmd cmd{};
    cmd.yaw = 77.0f;
    cmd.pitch = -20.0f;
    const MapData map = angleMap();

    for (const int freezeTicks : {0, rounds::kFreeze}) {
        CAPTURE(freezeTicks);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = kTeamSize;
        config.roundsToWin = kRoundsToWin;
        config.freezeTicks = freezeTicks;
        config.roundEndTicks = rounds::kRoundEnd;
        World world;
        players::loadWorld(world, map, config);

        std::size_t started = 0;
        const int most = static_cast<int>(winners.size()) * (freezeTicks + rounds::kRoundEnd + 4);
        for (int tick = 1; tick <= most; ++tick) {
            CAPTURE(tick);
            const WorldState &state = world.state();
            if (state.phase == MatchPhase::Playing && state.phaseTimer == 2) {
                REQUIRE(started >= 1U);
                rounds::killTeam(world, 1 - winners[started - 1]);
            }
            rounds::advanceAll(world, cmd);

            // The end of a freeze is the first Playing tick of a round with a freeze.
            const MatchPhase first = freezeTicks > 0 ? MatchPhase::Freeze : MatchPhase::Playing;
            const bool isStart = state.phase == first && state.phaseTimer == 1;
            if (isStart) {
                ++started;
                REQUIRE(started <= winners.size());
                REQUIRE(state.sideOfTeamA == (started > 2U ? 1 : 0));
                REQUIRE(state.players[0].yaw == cmd.yaw);
            }
            for (int slot = 0; slot < kMaxPlayers; ++slot) {
                if (!rounds::isActiveSlot(config, slot)) {
                    continue;
                }
                CAPTURE(slot);
                const bool isOnSide0 = (teamOf(slot) == rounds::kTeamA) == (started <= 2U);
                const float angle =
                    rounds::spawnOf(map, isOnSide0 ? 0 : 1, slot % kMaxTeamSize).angle;
                CHECK(text(roundStartView(world, slot)) ==
                      (isStart ? movement::num(angle) + " 0" : "empty"));
            }
        }
        CHECK(started == winners.size());
        CHECK(world.state().phase == MatchPhase::MatchEnd);
    }
}

// Criterion R4: a frame can run more ticks after the one that starts a round.
TEST_CASE("round start view: a view that onTick changes is in the next command of the same frame") {
    constexpr int kTicks = 4;
    constexpr int kTurnTick = 2; // the call that changes the view
    TickClock clock(0);
    InputState input;
    ViewAngles view{.yaw = 10.0f, .pitch = 5.0f};
    std::vector<std::string> views;

    const int ticks = runFrameTicks(
        clock, input, view, kTicks * kTickNanoseconds, kMaxTicksPerFrame, [&](const UserCmd &cmd) {
            views.push_back(movement::num(cmd.yaw) + " " + movement::num(cmd.pitch));
            if (static_cast<int>(views.size()) == kTurnTick) {
                view = {.yaw = 200.0f, .pitch = 0.0f};
            }
        });

    CHECK(ticks == kTicks);
    CHECK(huds::joined(views) == "10 5 | 10 5 | 200 0 | 200 0");
}
