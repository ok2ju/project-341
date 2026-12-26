#include <doctest/doctest.h>

#include "app/input.h"
#include "app/loop.h"
#include "sim/limits.h"
#include "sim/user_cmd.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

using namespace p341;

namespace {

const ViewAngles kLevelView{0.0f, 0.0f};
const int kNoTickLimit = std::numeric_limits<int>::max();
const int64_t kSecondNs = 1'000'000'000;

// The fake clock of the ticket: frame `frame` is at round(frame × 1e9 / fps) ns.
int64_t frameTimeNs(int frame, int fps) {
    return std::llround(static_cast<double>(frame) * 1e9 / static_cast<double>(fps));
}

// Runs the frame at `nowNs` and returns the number of onTick calls. The commands of the calls are
// added to `cmds` when it is given.
int runFrame(TickClock &clock, InputState &input, int64_t nowNs, int maxTicks = kNoTickLimit,
             std::vector<UserCmd> *cmds = nullptr) {
    int calls = 0;
    const int returned =
        runFrameTicks(clock, input, kLevelView, nowNs, maxTicks, [&](const UserCmd &cmd) {
            ++calls;
            if (cmds != nullptr) {
                cmds->push_back(cmd);
            }
        });
    CHECK(returned == calls);
    return calls;
}

} // namespace

// Criterion 1, and the worry "the tick count per second depends on the frame rate".
TEST_CASE("loop: one second runs kTickRate ticks at 30 and 60 and 1000 FPS") {
    for (const int fps : {30, 60, 1000}) {
        CAPTURE(fps);
        TickClock clock(frameTimeNs(0, fps));
        InputState input;

        int ticks = 0;
        for (int frame = 1; frame <= fps; ++frame) {
            ticks += runFrame(clock, input, frameTimeNs(frame, fps));
        }

        CHECK(ticks == kTickRate);
    }
}

// Criterion 2. The clock does not start at 0: timestamps are absolute.
TEST_CASE("loop: a one second stall runs kMaxTicksPerFrame ticks and drops the rest") {
    const int64_t start = 5 * kSecondNs;
    TickClock clock(start);
    InputState input;

    CHECK(runFrame(clock, input, start + kSecondNs) == kMaxTicksPerFrame);
    CHECK(runFrame(clock, input, start + kSecondNs + kTickNanoseconds) == 1);
}

// Criterion 3, and the worry "a press shorter than one tick disappears".
TEST_CASE("loop: a press and release between two ticks gives the fire bit in the next command") {
    const int fps = 1000;
    const int framesPerTick = fps / kTickRate;
    TickClock clock(frameTimeNs(0, fps));
    InputState input;
    std::vector<UserCmd> cmds;
    const auto frame = [&](int index) {
        runFrame(clock, input, frameTimeNs(index, fps), kNoTickLimit, &cmds);
    };

    input.press(Action::Fire);
    frame(1);
    input.release(Action::Fire);
    frame(2);
    CHECK(cmds.empty()); // no tick is due yet
    for (int index = 3; index <= 3 * framesPerTick; ++index) {
        frame(index);
    }

    REQUIRE(cmds.size() == 3U);
    CHECK(cmds[0].buttons == kButtonFire);
    CHECK(cmds[1].buttons == 0);
    CHECK(cmds[2].buttons == 0);
}

// Criterion 15.
TEST_CASE("loop: a frame runs no more ticks than maxTicks") {
    TickClock clock(0);
    InputState input;

    CHECK(runFrame(clock, input, 5 * kTickNanoseconds, 3) == 3);
}

// Criterion 14. A limit of 250 frames per second gives a frame 4 ms.
TEST_CASE("loop: the frame limit waits for the rest of the frame") {
    CHECK(frameLimitWaitNs(1'000'000, 250) == 3'000'000);
    CHECK(frameLimitWaitNs(5'000'000, 250) == 0);
    CHECK(frameLimitWaitNs(1'000'000, 0) == 0);
}
