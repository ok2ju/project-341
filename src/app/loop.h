#pragma once

#include "app/input.h"
#include "sim/limits.h"
#include "sim/user_cmd.h"

#include <cstdint>
#include <functional>

namespace p341 {

inline constexpr int64_t kNanosecondsPerSecond = 1'000'000'000;
inline constexpr int64_t kTickNanoseconds = kNanosecondsPerSecond / kTickRate;
inline constexpr int kMaxTicksPerFrame = 10;
inline constexpr int kFastForwardSpeed = 4;    // PLAN 4
inline constexpr int kDefaultFrameLimit = 250; // frames per second

// Turns frame timestamps into due ticks. It reads no clock: the caller passes absolute times in
// nanoseconds, so a test can drive it.
class TickClock {
  public:
    explicit TickClock(int64_t startNs); // the timestamp of frame 0

    // Adds `speed` times the elapsed time. Returns the due ticks of the frame at `nowNs`, at most
    // kMaxTicksPerFrame. Time beyond that limit is dropped.
    int advance(int64_t nowNs, int speed = 1);

    // The part of a tick that is left after the last `advance`, 0 up to 1: how far the frame is
    // between the last two states.
    float alpha() const;

  private:
    int64_t previousNs;
    int64_t accumulatorNs = 0;
};

// Runs the due ticks of the frame at `nowNs`, at most `maxTicks`. Each one is a call of `onTick`
// with its own command. Each command reads `view` when it is built, so `onTick` can turn the view
// for the later commands. Returns the number of calls.
int runFrameTicks(TickClock &clock, InputState &input, const ViewAngles &view, int64_t nowNs,
                  int maxTicks, const std::function<void(const UserCmd &)> &onTick, int speed = 1);

// The time to wait at the end of a frame that took `frameElapsedNs`. A `frameLimit` of 0 is no
// limit.
int64_t frameLimitWaitNs(int64_t frameElapsedNs, int frameLimit);

} // namespace p341
