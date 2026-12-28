#include <doctest/doctest.h>

#include "huds.h"

#include <string>
#include <vector>

using namespace p341;
using namespace huds;

namespace {

std::string bannerOf(const WorldState &state, const MatchConfig &config) {
    return textsOf(layoutOf(state, config, shots::kShooter, kDesignSize), HudElement::RoundBanner);
}

} // namespace

// Criterion R4, the rule (PLAN 10, ADR 6.7), and the worry "the banner shows outside RoundEnd or
// names the wrong team". Each row runs with two scores: the banner comes from `lastResult`, and
// the score names the other team in one of them.
TEST_CASE("banner: RoundEnd shows the result of the last round and no other phase shows a banner "
          "(table: 8 rows and 2 scores)") {
    struct Row {
        MatchPhase phase;
        RoundResult result;
        std::string text; // empty: no banner
    };
    const std::vector<Row> rows = {
        {MatchPhase::RoundEnd, RoundResult::TeamA, "TEAM A WINS THE ROUND"},
        {MatchPhase::RoundEnd, RoundResult::TeamB, "TEAM B WINS THE ROUND"},
        {MatchPhase::RoundEnd, RoundResult::Draw, "DRAW"},
        {MatchPhase::RoundEnd, RoundResult::None, ""},
        {MatchPhase::Freeze, RoundResult::TeamA, ""},
        {MatchPhase::Freeze, RoundResult::Draw, ""},
        {MatchPhase::Playing, RoundResult::TeamB, ""},
        {MatchPhase::MatchEnd, RoundResult::TeamA, ""},
    };
    const MatchConfig config = neutralMatchConfig();
    const WorldState loaded = loadedState(config);

    for (const Row &row : rows) {
        for (const rounds::Score score : {rounds::Score{1, 5}, rounds::Score{5, 1}}) {
            CAPTURE(row.phase);
            CAPTURE(row.result);
            CAPTURE(score);
            WorldState state = loaded;
            state.phase = row.phase;
            state.phaseTimer = 1;
            state.lastResult = row.result;
            state.roundsWon = score;

            const HudLayout layout = layoutOf(state, config, shots::kShooter, kDesignSize);

            CHECK(textsOf(layout, HudElement::RoundBanner) == row.text);
            CHECK(isShown(layout, HudElement::RoundBanner) == !row.text.empty());
        }
    }
}

// Criterion R4, the real path. The victim has 1 health, so the one shot kills it and ends the
// round. The banner shows on every RoundEnd tick and leaves when the next round starts, while
// `lastResult` keeps the result.
TEST_CASE("banner: a round that a kill ends shows the banner of the winner until the next round "
          "starts (2 winners)") {
    struct Row {
        int killer;
        int victim;
        RoundResult result;
        std::string text;
    };
    const std::vector<Row> rows = {
        {shots::kShooter, shots::kTarget, RoundResult::TeamA, "TEAM A WINS THE ROUND"},
        {shots::kTarget, shots::kShooter, RoundResult::TeamB, "TEAM B WINS THE ROUND"},
    };

    for (const Row &row : rows) {
        CAPTURE(row.text);
        MatchConfig config = neutralMatchConfig();
        config.roundEndTicks = rounds::kRoundEnd;
        weapons::PlayingWorld round(config);
        World &world = round.world;
        shots::placeDuel(world);
        shots::editPlayer(world, row.victim, [](PlayerState &player) { player.health = 1; });
        CHECK(bannerOf(world.state(), config) == "");

        shots::shootAt(world, row.killer, shots::targetPoint(world, row.victim, HitZone::Body));
        REQUIRE_FALSE(players::playerOf(world, row.victim).alive);
        rounds::idle(world, 1);
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        REQUIRE(world.state().lastResult == row.result);

        int roundEndTicks = 0;
        while (world.state().phase == MatchPhase::RoundEnd && roundEndTicks <= rounds::kRoundEnd) {
            CAPTURE(roundEndTicks);
            CHECK(bannerOf(world.state(), config) == row.text);
            rounds::idle(world, 1);
            ++roundEndTicks;
        }
        REQUIRE(world.state().phase != MatchPhase::RoundEnd);
        REQUIRE(world.state().phase != MatchPhase::MatchEnd);
        REQUIRE(world.state().lastResult == row.result);
        CHECK(bannerOf(world.state(), config) == "");
    }
}
