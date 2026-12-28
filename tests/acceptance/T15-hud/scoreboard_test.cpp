#include <doctest/doctest.h>

#include "huds.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;

namespace {

constexpr int kViewSlot = 0;
constexpr std::size_t kTextsBeforeRows = 6; // the title, the score and the four headings
constexpr std::size_t kTextsPerRow = 4;

// A state in `phase` after a match: slot `s` has 10 + s kills and 20 + s deaths, and the even
// slots are alive. The inactive slots get these values too, and no row may show them.
WorldState endState(const MatchConfig &config, MatchPhase phase, rounds::Score score) {
    WorldState state = loadedState(config);
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        PlayerState &player = scene::playerOf(state, slot);
        player.kills = 10 + slot;
        player.deaths = 20 + slot;
        player.alive = slot % 2 == 0;
    }
    state.phase = phase;
    state.phaseTimer = 1;
    state.roundsWon = score;
    state.lastResult = RoundResult::TeamA;
    return state;
}

// A feed row and the hit marker: MatchEnd shows neither.
HudState busyHud() {
    HudState hud;
    hud.feed[0] = {0, 5, HitZone::Head, kKillFeedTicks};
    hud.feedCount = 1;
    hud.hitMarkerTicks = kHitMarkerTicks;
    hud.hitMarkerZone = HitZone::Head;
    return hud;
}

} // namespace

// Criterion R5 (PLAN 10, decisions 132 and 144), and the worry "the scoreboard lists an inactive
// slot or mixes the teams or shows outside MatchEnd". The rows are in slot order, so team A stands
// above team B: the four texts of a slot share one `pos.y`, and it grows with the slot.
TEST_CASE("scoreboard: MatchEnd shows the title and the score and the headings and one row per "
          "active slot in slot order (table: 1v1 and 5v5 at 4 sizes)") {
    struct Row {
        int teamSize;
        rounds::Score score;
        std::vector<std::string> lines; // one line of the scoreboard each, its texts joined
    };
    const std::vector<Row> rows = {
        {1,
         {7, 4},
         {
             "TEAM A WINS | 7 : 4",
             "PLAYER | KILLS | DEATHS | STATE",
             "Player 1 | 10 | 20 | ALIVE",
             "Player 6 | 15 | 25 | DEAD",
         }},
        {5,
         {2, 7},
         {
             "TEAM B WINS | 2 : 7",
             "PLAYER | KILLS | DEATHS | STATE",
             "Player 1 | 10 | 20 | ALIVE",
             "Player 2 | 11 | 21 | DEAD",
             "Player 3 | 12 | 22 | ALIVE",
             "Player 4 | 13 | 23 | DEAD",
             "Player 5 | 14 | 24 | ALIVE",
             "Player 6 | 15 | 25 | DEAD",
             "Player 7 | 16 | 26 | ALIVE",
             "Player 8 | 17 | 27 | DEAD",
             "Player 9 | 18 | 28 | ALIVE",
             "Player 10 | 19 | 29 | DEAD",
         }},
    };

    for (const Row &row : rows) {
        MatchConfig config = neutralMatchConfig();
        config.teamSize = row.teamSize;
        const WorldState state = endState(config, MatchPhase::MatchEnd, row.score);
        const std::size_t activeSlots = scene::activeSlots(state).size();
        REQUIRE(activeSlots == static_cast<std::size_t>(2 * row.teamSize));

        for (const Size size : kSizes) {
            CAPTURE(row.teamSize);
            const std::string window = text(size);
            CAPTURE(window);

            const HudLayout layout = layoutOf(state, config, kViewSlot, size, busyHud());

            CHECK(shownElements(layout) == "Scoreboard");
            const std::vector<Text2d> texts = textItems(layout, HudElement::Scoreboard);
            CHECK(textsOf(layout, HudElement::Scoreboard) == joined(row.lines));
            REQUIRE(texts.size() == kTextsBeforeRows + kTextsPerRow * activeSlots);

            int splitRows = 0;
            int rowsOutOfOrder = 0;
            for (std::size_t first = kTextsBeforeRows; first < texts.size();
                 first += kTextsPerRow) {
                for (std::size_t i = 1; i < kTextsPerRow; ++i) {
                    splitRows += texts[first + i].pos.y == texts[first].pos.y ? 0 : 1;
                }
                if (first > kTextsBeforeRows) {
                    rowsOutOfOrder +=
                        texts[first].pos.y > texts[first - kTextsPerRow].pos.y ? 0 : 1;
                }
            }
            CHECK(splitRows == 0);
            CHECK(rowsOutOfOrder == 0);
        }
    }
}

// Criterion R5, the phases: the same state shows no scoreboard before MatchEnd.
TEST_CASE("scoreboard: Freeze and Playing and RoundEnd show no scoreboard") {
    MatchConfig config = neutralMatchConfig();
    config.teamSize = kMaxTeamSize;

    for (const MatchPhase phase : {MatchPhase::Freeze, MatchPhase::Playing, MatchPhase::RoundEnd}) {
        CAPTURE(phase);
        const WorldState state = endState(config, phase, {7, 4});

        const HudLayout layout = layoutOf(state, config, kViewSlot, kDesignSize, busyHud());

        CHECK_FALSE(isShown(layout, HudElement::Scoreboard));
        CHECK(textsOf(layout, HudElement::Scoreboard) == "");
        // The HUD is there instead.
        CHECK(isShown(layout, HudElement::Health));
    }
}

// Criterion R5, the names (decision 132).
TEST_CASE("scoreboard: playerName is Player 1 to Player 10 for slots 0 to 9") {
    const std::array<std::string, kMaxPlayers> names = {
        "Player 1", "Player 2", "Player 3", "Player 4", "Player 5",
        "Player 6", "Player 7", "Player 8", "Player 9", "Player 10",
    };

    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        CAPTURE(slot);
        CHECK(playerName(slot) == names[static_cast<std::size_t>(slot)]);
    }
}
