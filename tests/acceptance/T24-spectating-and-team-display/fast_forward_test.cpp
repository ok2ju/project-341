#include <doctest/doctest.h>

#include "team_view.h"

#include "app/input.h"
#include "app/loop.h"
#include "sim/user_cmd.h"
#include "sim/world.h"

#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"

#include <algorithm>
#include <cstdint>
#include <functional>
#include <vector>

using namespace p341;
using teamview::frameTimeNs;

namespace {

constexpr int kSpeedOfPlan = 4; // PLAN 4: "four times the elapsed time"
constexpr ViewAngles kLevelView{.yaw = 0.0f, .pitch = 0.0f};
constexpr int kEscort = 1;

const std::function<void(const UserCmd &)> kIgnore = [](const UserCmd &) {};

// The ticks of one second of frames, and the most ticks of one of them.
struct Second {
    int ticks = 0;
    int mostPerFrame = 0;
};

Second runSecond(int fps, int speed) {
    TickClock clock(frameTimeNs(0, fps));
    InputState input;
    Second second;
    for (int frame = 1; frame <= fps; ++frame) {
        const int ticks = runFrameTicks(clock, input, kLevelView, frameTimeNs(frame, fps),
                                        kMaxTicksPerFrame, kIgnore, speed);
        second.ticks += ticks;
        second.mostPerFrame = std::max(second.mostPerFrame, ticks);
    }
    return second;
}

// A world with a human, its escort and two enemies, and the frame loop of `app` at 60 FPS: the
// speed is read once per frame, and the Spectator ticks after each tick of the world.
struct Game {
    static constexpr int kFps = 60;
    static constexpr int kTeamSize = 2;

    MapData map = movement::spawnCountMap(kTeamSize, kTeamSize);
    World world;
    Spectator spectator{teamview::kHuman};
    TickClock clock{frameTimeNs(0, kFps)};
    InputState input;
    int frame = 0;

    Game() {
        MatchConfig config = neutralMatchConfig();
        config.teamSize = kTeamSize;
        REQUIRE(config.roundEndTicks > kTickRate + kMaxTicksPerFrame); // one second fits in it
        players::loadWorld(world, map, config);
    }

    // The world holds a pointer to `map`.
    Game(const Game &) = delete;
    Game &operator=(const Game &) = delete;

    int runFrame() {
        ++frame;
        return runFrameTicks(
            clock, input, kLevelView, frameTimeNs(frame, kFps), kMaxTicksPerFrame,
            [this](const UserCmd &cmd) {
                players::advance(world, teamview::kHuman, cmd);
                spectator.tick(world.state(), kEscort, cmd.buttons);
            },
            spectator.speed());
    }

    int runSecond() {
        int ticks = 0;
        for (int i = 0; i < kFps; ++i) {
            ticks += runFrame();
        }
        return ticks;
    }

    void tapJump() {
        input.press(Action::Jump);
        input.release(Action::Jump);
        runFrame();
    }

    void killHuman() {
        players::kill(world, teamview::kHuman);
        runFrame();
        REQUIRE(world.state().phase == MatchPhase::Playing);
        REQUIRE(spectator.viewSlot() == kEscort);
    }
};

} // namespace

// Criterion A2 (PLAN 4, decision 129). At these rates four times the time of a frame is under the
// limit of 10 ticks, and the test makes sure of it.
TEST_CASE("fast-forward: one second runs four times kTickRate ticks at 60 and 250 and 1000 FPS") {
    CHECK(kFastForwardSpeed == kSpeedOfPlan);
    for (const int fps : {60, 250, 1000}) {
        CAPTURE(fps);
        const Second fast = runSecond(fps, kFastForwardSpeed);
        CHECK(fast.ticks == kSpeedOfPlan * kTickRate);
        CHECK(fast.mostPerFrame < kMaxTicksPerFrame);
        CHECK(runSecond(fps, 1).ticks == kTickRate);
    }
}

// Criterion A2, the limit: at 30 FPS more than 10 ticks are due in each frame.
TEST_CASE("fast-forward: at 30 FPS each frame runs kMaxTicksPerFrame ticks") {
    constexpr int kFps = 30;
    REQUIRE(kSpeedOfPlan * kTickRate > kFps * (kMaxTicksPerFrame + 1));
    const Second fast = runSecond(kFps, kFastForwardSpeed);
    CHECK(fast.ticks == kFps * kMaxTicksPerFrame);
    CHECK(fast.mostPerFrame == kMaxTicksPerFrame);
}

// Criterion A2: the elapsed time is multiplied, and not the number of ticks. 3 ms are 12 ms, which
// is one tick and a half.
TEST_CASE("fast-forward: the clock adds four times the elapsed time and keeps the rest") {
    constexpr int64_t kThreeMs = 3 * kTickNanoseconds / 8;
    TickClock clock(0);
    CHECK(clock.advance(kThreeMs, kFastForwardSpeed) == 1);
    CHECK(clock.alpha() == 0.5f);
    // The rest of the fast time counts at the normal speed too: 4 ms and 3 ms, then 3 ms more.
    CHECK(clock.advance(2 * kThreeMs, 1) == 0);
    CHECK(clock.advance(3 * kThreeMs, 1) == 1);
    CHECK(clock.alpha() == 0.25f);
}

// Criterion A2, the switch: on by one press, off by the next.
TEST_CASE("fast-forward: a jump press of a dead human starts it and a second press ends it") {
    Game game;
    game.runFrame();
    REQUIRE(game.world.state().phase == MatchPhase::Playing);
    CHECK(game.runSecond() == kTickRate);
    game.killHuman();
    CHECK(game.runSecond() == kTickRate);

    game.tapJump();
    CHECK(game.spectator.speed() == kFastForwardSpeed);
    CHECK(game.runSecond() == kSpeedOfPlan * kTickRate);

    game.tapJump();
    CHECK(game.spectator.speed() == 1);
    CHECK(game.runSecond() == kTickRate);
    REQUIRE(game.world.state().phase == MatchPhase::Playing);
}

// Criterion A2, the round end (decision 129). The frame of the round end still runs its due ticks
// (ADR 7, step 2), and the next frame has the normal speed.
TEST_CASE("fast-forward: it ends with the round and does not come back in the next one") {
    Game game;
    game.runFrame();
    game.killHuman();
    game.tapJump();
    REQUIRE(game.spectator.speed() == kFastForwardSpeed);

    rounds::killTeam(game.world, rounds::kTeamB);
    const int ticks = game.runFrame();
    REQUIRE(game.world.state().phase == MatchPhase::RoundEnd);
    CHECK(ticks > kTickRate / Game::kFps + 1); // more than a frame at the normal speed can run
    CHECK(game.spectator.speed() == 1);
    CHECK(game.runSecond() == kTickRate);
    REQUIRE(game.world.state().phase == MatchPhase::RoundEnd);

    for (int i = 0; i < 3 * Game::kFps && game.world.state().phase != MatchPhase::Playing; ++i) {
        game.runFrame();
    }
    REQUIRE(game.world.state().phase == MatchPhase::Playing);
    CHECK(game.spectator.viewSlot() == teamview::kHuman);
    game.killHuman();
    CHECK(game.spectator.speed() == 1);
    CHECK(game.runSecond() == kTickRate);
}
