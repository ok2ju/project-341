#include <doctest/doctest.h>

#include "team_view.h"

#include "app/loop.h"
#include "sim/user_cmd.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;

namespace {

constexpr uint16_t kNoButton = 0;
constexpr int kNoEscort = -1;

using Slots = std::vector<int>;

// One tick. `living` holds the living slots of the team of the human. The other team lives.
struct Step {
    Slots living;
    uint16_t buttons;
    int viewSlot; // after the tick
    int speed = 1;
    MatchPhase phase = MatchPhase::Playing;
};

struct Row {
    std::string name;
    int escortSlot;
    std::vector<Step> steps;
    int teamSize = kMaxTeamSize;
    int humanSlot = teamview::kHuman;
};

WorldState stateOf(const WorldState &loaded, const Row &row, const Step &step) {
    WorldState state = loaded;
    state.phase = step.phase;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        if (teamOf(slot) == teamOf(row.humanSlot)) {
            scene::playerOf(state, slot).alive = false;
        }
    }
    for (const int slot : step.living) {
        REQUIRE(scene::playerOf(state, slot).active);
        REQUIRE(teamOf(slot) == teamOf(row.humanSlot));
        scene::playerOf(state, slot).alive = true;
    }
    return state;
}

void run(const std::vector<Row> &rows) {
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = row.teamSize;
        const WorldState loaded = huds::loadedState(config);
        Spectator spectator(row.humanSlot);
        CHECK(spectator.viewSlot() == row.humanSlot);
        CHECK(spectator.speed() == 1);
        for (std::size_t tick = 0; tick < row.steps.size(); ++tick) {
            CAPTURE(tick);
            const Step &step = row.steps[tick];
            spectator.tick(stateOf(loaded, row, step), row.escortSlot, step.buttons);
            CHECK(spectator.viewSlot() == step.viewSlot);
            CHECK(spectator.speed() == step.speed);
        }
    }
}

constexpr uint16_t kFire = kButtonFire;
constexpr uint16_t kJump = kButtonJump;
constexpr int kFast = kFastForwardSpeed;
constexpr MatchPhase kPlaying = MatchPhase::Playing;
constexpr MatchPhase kRoundEnd = MatchPhase::RoundEnd;

const Slots kAll = {0, 1, 2, 3, 4};
const Slots kMates = {1, 2, 3, 4};

} // namespace

// Criterion A1 (PLAN 10, ADR 7, decision 138). The escort is slot 3 in most rows, so the rules
// "the escort" and "the lowest living slot" give different slots. Each row starts with a tick of a
// living human. The view slot is exact, so no row can land on an enemy, on the dead human, on a
// dead teammate or on an inactive slot.
TEST_CASE("spectator: the view goes to the escort or the next living teammate after it and then "
          "from teammate to teammate in slot order (table: 19 rows)") {
    const std::vector<Row> rows = {
        {"the escort lives", 3, {{kAll, kNoButton, 0}, {kMates, kNoButton, 3}}},
        {"the escort died before the human",
         3,
         {{{0, 1, 2, 4}, kNoButton, 0}, {{1, 2, 4}, kNoButton, 4}}},
        {"the escort dies in the tick of the human",
         3,
         {{kAll, kNoButton, 0}, {{1, 2, 4}, kNoButton, 4}}},
        {"the escort and the next one are dead, so the order goes on at slot 1",
         3,
         {{{0, 1, 2}, kNoButton, 0}, {{1, 2}, kNoButton, 1}}},
        {"no escort", kNoEscort, {{kAll, kNoButton, 0}, {kMates, kNoButton, 1}}},
        {"no escort and slot 1 is dead",
         kNoEscort,
         {{{0, 2, 3, 4}, kNoButton, 0}, {{2, 3, 4}, kNoButton, 2}}},
        {"the fire key goes round from slot 1",
         1,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 1},
          {kMates, kFire, 2},
          {kMates, kNoButton, 2},
          {kMates, kFire, 3},
          {kMates, kNoButton, 3},
          {kMates, kFire, 4},
          {kMates, kNoButton, 4},
          {kMates, kFire, 1},
          {kMates, kNoButton, 1},
          {kMates, kFire, 2}}},
        {"the fire key skips a dead teammate in the middle and at the end",
         1,
         {{{0, 1, 3}, kNoButton, 0},
          {{1, 3}, kNoButton, 1},
          {{1, 3}, kFire, 3},
          {{1, 3}, kNoButton, 3},
          {{1, 3}, kFire, 1}}},
        {"the only living teammate stays",
         3,
         {{{0, 3}, kNoButton, 0}, {{3}, kNoButton, 3}, {{3}, kFire, 3}}},
        {"the watched player dies and the view moves in the same tick",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {{1, 2, 4}, kNoButton, 4},
          {{1, 2}, kNoButton, 1}}},
        {"the watched player dies in the tick of a fire press and the view moves one step",
         1,
         {{kAll, kNoButton, 0}, {kMates, kNoButton, 1}, {{2, 3, 4}, kFire, 2}}},
        {"another teammate dies and the view stays",
         3,
         {{kAll, kNoButton, 0}, {kMates, kNoButton, 3}, {{2, 3}, kNoButton, 3}}},
        {"the last teammate dies and the view stays, also after a fire press",
         3,
         {{{0, 3}, kNoButton, 0},
          {{3}, kNoButton, 3},
          {{}, kNoButton, 3, 1, kRoundEnd},
          {{}, kFire, 3, 1, kRoundEnd}}},
        {"no teammate lives when the human dies",
         3,
         {{{0}, kNoButton, 0}, {{}, kNoButton, 0, 1, kRoundEnd}}},
        {"three players per team",
         2,
         {{{0, 1, 2}, kNoButton, 0},
          {{1, 2}, kNoButton, 2},
          {{1, 2}, kFire, 1},
          {{1, 2}, kNoButton, 1},
          {{1, 2}, kFire, 2}},
         3},
        {"a human in the middle of team B is skipped",
         8,
         {{{5, 6, 7, 8, 9}, kNoButton, 6},
          {{5, 7, 8, 9}, kNoButton, 8},
          {{5, 7, 8, 9}, kFire, 9},
          {{5, 7, 8, 9}, kNoButton, 9},
          {{5, 7, 8, 9}, kFire, 5},
          {{5, 7, 8, 9}, kNoButton, 5},
          {{5, 7, 8, 9}, kFire, 7}},
         kMaxTeamSize,
         6},
        {"no escort and a human in the middle of its team, so the order starts after the human",
         kNoEscort,
         {{{5, 6, 7, 8, 9}, kNoButton, 6}, {{5, 7, 8, 9}, kNoButton, 7}},
         kMaxTeamSize,
         6},
        {"the fire key works at the round end too",
         3,
         {{kAll, kNoButton, 0}, {kMates, kNoButton, 3}, {kMates, kFire, 4, 1, kRoundEnd}}},
        {"the next round starts at the human and its next death at the escort",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kFire, 4},
          {kMates, kNoButton, 4, 1, kRoundEnd},
          {kAll, kNoButton, 0, 1, MatchPhase::Freeze},
          {kAll, kNoButton, 0},
          {kMates, kNoButton, 3}}},
    };
    REQUIRE(rows.size() == 19U);
    run(rows);
}

// Criterion R1 and the switch of criterion A2 (PLAN 4, ADR 7).
TEST_CASE("spectator: only a new press after the death counts and the fast-forward is on in "
          "Playing with a dead human only (table: 14 rows)") {
    const std::vector<Row> rows = {
        {"fire held through the death",
         3,
         {{kAll, kFire, 0},
          {kMates, kFire, 3},
          {kMates, kFire, 3},
          {kMates, kNoButton, 3},
          {kMates, kFire, 4},
          {kMates, kFire, 4},
          {kMates, kFire, 4}}},
        {"fire pressed in the tick of the death",
         3,
         {{kAll, kNoButton, 0}, {kMates, kFire, 3}, {kMates, kFire, 3}}},
        {"jump held through the death",
         3,
         {{kAll, kJump, 0},
          {kMates, kJump, 3},
          {kMates, kJump, 3},
          {kMates, kNoButton, 3},
          {kMates, kJump, 3, kFast}}},
        {"jump pressed in the tick of the death",
         3,
         {{kAll, kNoButton, 0}, {kMates, kJump, 3}, {kMates, kJump, 3}, {kMates, kNoButton, 3}}},
        {"a jump of the living human does nothing later",
         3,
         {{kAll, kNoButton, 0},
          {kAll, kJump, 0},
          {kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kNoButton, 3}}},
        {"fire of the living human does nothing",
         3,
         {{kAll, kFire, 0}, {kAll, kNoButton, 0}, {kAll, kFire, 0}, {kAll, kNoButton, 0}}},
        {"a jump press switches it on, a held key changes nothing, a second press switches it off",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kJump, 3, kFast},
          {kMates, kJump, 3, kFast},
          {kMates, kNoButton, 3, kFast},
          {kMates, kJump, 3},
          {kMates, kNoButton, 3}}},
        {"another button does nothing",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kButtonCrouch | kButtonWalk | kButtonReload | kButtonZoom, 3}}},
        {"fire while the fast-forward is on, then the death of the watched player",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kJump, 3, kFast},
          {kMates, kFire, 4, kFast},
          {{1, 2, 3}, kNoButton, 1, kFast}}},
        {"a press while the other key is held",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kFire, 4},
          {kMates, kFire | kJump, 4, kFast},
          {kMates, kJump, 4, kFast},
          {kMates, kFire | kJump, 1, kFast}}},
        {"the round end switches it off, and it stays off in the next round",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kJump, 3, kFast},
          {kMates, kNoButton, 3, 1, kRoundEnd},
          {kMates, kNoButton, 3, 1, kRoundEnd},
          {kAll, kNoButton, 0, 1, kPlaying}, // a round with no freeze
          {kMates, kNoButton, 3},
          {kMates, kNoButton, 3}}},
        {"a press at the round end does nothing, also after it",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kJump, 3, 1, kRoundEnd}, // the first tick of the phase
          {kMates, kNoButton, 3, 1, kRoundEnd},
          {kMates, kJump, 3, 1, kRoundEnd},
          {kAll, kNoButton, 0, 1, MatchPhase::Freeze},
          {kAll, kNoButton, 0},
          {kMates, kNoButton, 3}}},
        {"a press at the match end does nothing",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kNoButton, 3, 1, kRoundEnd},
          {kMates, kNoButton, 3, 1, MatchPhase::MatchEnd},
          {kMates, kJump, 3, 1, MatchPhase::MatchEnd},
          {kMates, kNoButton, 3, 1, MatchPhase::MatchEnd}}},
        {"a new round with a living human switches it off",
         3,
         {{kAll, kNoButton, 0},
          {kMates, kNoButton, 3},
          {kMates, kJump, 3, kFast},
          {kAll, kNoButton, 0},
          {kMates, kNoButton, 3}}},
    };
    REQUIRE(rows.size() == 14U);
    run(rows);
}
