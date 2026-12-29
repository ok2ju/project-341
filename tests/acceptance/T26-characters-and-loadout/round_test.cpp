#include <doctest/doctest.h>

#include "loadout.h"

#include <array>
#include <cstddef>
#include <cstdint>

using namespace p341;
using namespace players;
using namespace rounds;
using namespace shots;
using namespace weapons;
using namespace loadout;

// Criterion R7 (PLAN 8 "Round start" and "Sides", PLAN 11, decision 157), and the worries "slot 2
// or a running switch survives the round start", "the character is lost at the round start or at
// the side swap" and "the character follows the side and not the slot". With three rounds to win,
// the sides swap after two points, so round 2 starts without a swap and round 3 with one.
TEST_CASE("round start: slot 1 is in hand with full counts and the character stays with its slot "
          "(two round starts and the second one after the side swap)") {
    const MapData map = arena();
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    config.roundsToWin = 3;
    config.roundEndTicks = kRoundEnd;
    config.characters[0] = mast();
    config.characters[1] = bolt();
    config.characters[5] = bolt();
    config.characters[6] = kNone;
    World world;
    startPlaying(world, map, config);

    const std::array<int, 2> winners{kTeamA, kTeamB};
    for (std::size_t round = 0; round < winners.size(); ++round) {
        CAPTURE(round);
        playRound(world, winners[round]);

        // The last RoundEnd tick is over. Every player leaves the round with slot 2 in hand, a
        // switch that runs and used ammunition. The player with no character has slot 1 in hand.
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            if (!isActiveSlot(config, slot)) {
                continue;
            }
            const bool isBare = config.characters[slot] == kNone;
            setCounts(world, {{3, kInfiniteReserve}, {isBare ? 0 : 1, isBare ? 0 : 2}}, slot);
            editPlayer(world, slot, [isBare](PlayerState &player) {
                player.weaponSlot = isBare ? kBaseSlot : kSignatureSlot;
                player.pendingSlot = isBare ? std::uint8_t{0} : kBaseSlot;
                player.switchTimer = isBare ? 0 : kSwitchTicks / 2;
            });
        }
        idle(world, 1); // the first tick of the next round
        REQUIRE(world.state().phase == MatchPhase::Playing);
        REQUIRE(world.state().roundTimer == 1);
        REQUIRE(int{world.state().sideOfTeamA} == static_cast<int>(round));

        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            CAPTURE(slot);
            const PlayerState &player = playerOf(world, slot);
            if (!isActiveSlot(config, slot)) {
                CHECK(int{player.character} == int{kNone});
                continue;
            }
            CHECK(int{player.character} == int{config.characters[slot]});
            CHECK(handsOf(world, slot) == Hands{0, 0, kBaseSlot});
            CHECK(countsOf(world, slot) == fullCounts(config.characters[slot]));
            CHECK(switchCount(world, slot) == 0);
        }
    }
}
