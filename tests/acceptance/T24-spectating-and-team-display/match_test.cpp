#include <doctest/doctest.h>

#include "team_view.h"

#include "app/input.h"
#include "app/loop.h"
#include "app/match.h"
#include "app/options.h"
#include "bots/bot_team.h"
#include "sim/character.h"
#include "sim/draft.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"

#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"

#include <cstdint>
#include <string>

using namespace p341;
using teamview::kHuman;

namespace {

// The map of the T22 tests: five spawn points per side, a zone and two lanes.
constexpr const char *kFieldDir = P341_SUPPORT_MAP_DIR "/../../acceptance/T22-aiming-and-gunplay";
constexpr std::uint64_t kSeed = 341;
constexpr int kFps = 60;
constexpr int kWallTicks = 200; // Playing ticks along the spawn wall, `notes.md`

bool isLivingMate(const WorldState &state, int slot) {
    return slot != kHuman && teamOf(slot) == teamOf(kHuman) &&
           scene::playerOf(state, slot).active && scene::playerOf(state, slot).alive;
}

bool hasLivingMate(const WorldState &state) {
    for (int slot = 0; slot < kMaxTeamSize; ++slot) {
        if (isLivingMate(state, slot)) {
            return true;
        }
    }
    return false;
}

} // namespace

// Criterion R2 (decisions 138 and 294): `app` without a window. The human walks along its spawn
// wall and then toward the enemy side, where it dies. A test that sees no death fails.
TEST_CASE("match: a dead human watches living teammates up to the round end and is back at the "
          "round start") {
    Options options;
    options.map = "field";
    options.roundsToWin = 2; // so a second round follows the first
    // The picks from Bolt and Mast only, so a new character does not change this match.
    const DraftState draft =
        autoDraft(kSeed, kMaxTeamSize, MatchConfig{}.bansPerTeam, characterTable().first(2));
    options.charactersA.assign(draft.picks[0].begin(), draft.picks[0].end());
    options.charactersB.assign(draft.picks[1].begin(), draft.picks[1].end());
    Match match;
    const MatchStart start = match.start(options, kFieldDir, kSeed);
    INFO(start.message);
    REQUIRE(start.ok);
    const World &world = match.world();
    const WorldState &state = world.state();

    Spectator spectator(kHuman);
    TickClock clock(0);
    InputState input;
    ViewAngles view{};
    input.press(Action::MoveForward);

    int playingTicks = 0;
    int roundStarts = 0;
    int deadTicks = 0; // with a living teammate
    int fastTicks = 0;
    int firstView = -1;
    int livingEscort = -1; // at the death of the human, or -1
    bool wasAlive = true;
    int wrongViews = 0;
    int wrongSpeeds = 0;
    int awayFromHuman = 0; // ticks with a living human who is not the view slot
    bool hasPressed = false;

    const auto onTick = [&](const UserCmd &cmd) {
        if (roundStarts == 2) {
            return; // the rest of the last frame
        }
        match.tick(cmd);
        spectator.tick(state, match.botTeam(rounds::kTeamA).escortSlot(), cmd.buttons);
        if (isRoundStartTick(world)) {
            ++roundStarts;
            playingTicks = 0;
        }
        playingTicks += state.phase == MatchPhase::Playing ? 1 : 0;
        const float toEnemies = state.sideOfTeamA == 0 ? 0.0f : 180.0f;
        view.yaw = playingTicks < kWallTicks ? toEnemies + 90.0f : toEnemies;

        const bool isAlive = scene::playerOf(state, kHuman).alive;
        if (wasAlive && !isAlive && firstView == -1) {
            firstView = spectator.viewSlot();
            const int escort = match.botTeam(rounds::kTeamA).escortSlot();
            livingEscort = escort >= 0 && isLivingMate(state, escort) ? escort : -1;
        }
        wasAlive = isAlive;
        if (isAlive) {
            awayFromHuman += spectator.viewSlot() == kHuman ? 0 : 1;
        } else if (hasLivingMate(state)) {
            ++deadTicks;
            wrongViews += isLivingMate(state, spectator.viewSlot()) ? 0 : 1;
        }
        const bool isFast = spectator.speed() != 1;
        fastTicks += isFast ? 1 : 0;
        // The press is in the past: the fast-forward is on up to the round end, and off after it.
        const bool mayBeFast = !isAlive && state.phase == MatchPhase::Playing;
        wrongSpeeds += isFast && !mayBeFast ? 1 : 0;
        wrongSpeeds += !isFast && fastTicks > 0 && mayBeFast && roundStarts == 1 ? 1 : 0;
    };

    const MatchConfig &config = world.config();
    const int mostTicks = config.freezeTicks + config.roundLimitTicks + config.roundEndTicks + 1;
    const int mostFrames = mostTicks * kFps / kTickRate + 1;
    for (int frame = 1; frame <= mostFrames && roundStarts < 2; ++frame) {
        if (!hasPressed && !wasAlive && state.phase == MatchPhase::Playing) {
            input.press(Action::Jump);
            input.release(Action::Jump);
            hasPressed = true;
        }
        runFrameTicks(clock, input, view, teamview::frameTimeNs(frame, kFps), kMaxTicksPerFrame,
                      onTick, spectator.speed());
    }

    MESSAGE("first view slot " << firstView << ", ticks with a dead human " << deadTicks
                               << ", fast ticks " << fastTicks);
    REQUIRE_MESSAGE(firstView != -1, "no bot killed the human in round 1, so take another seed");
    REQUIRE_MESSAGE(livingEscort != -1, "the escort died before the human, so take another seed");
    REQUIRE(hasPressed);
    REQUIRE(deadTicks > kTickRate);
    CHECK(firstView == livingEscort);
    CHECK(wrongViews == 0);
    CHECK(awayFromHuman == 0);
    CHECK(fastTicks > 0);
    CHECK(wrongSpeeds == 0);
    // The next round.
    CHECK(roundStarts == 2);
    CHECK(scene::playerOf(state, kHuman).alive);
    CHECK(spectator.viewSlot() == kHuman);
    CHECK(spectator.speed() == 1);
}
