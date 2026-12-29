#include "app/loop.h"

#include <algorithm>

namespace p341 {

TickClock::TickClock(int64_t startNs) : previousNs(startNs) {}

int TickClock::advance(int64_t nowNs, int speed) {
    accumulatorNs += (nowNs - previousNs) * speed;
    previousNs = nowNs;

    const int64_t due = accumulatorNs / kTickNanoseconds;
    if (due > kMaxTicksPerFrame) {
        accumulatorNs = 0;
        return kMaxTicksPerFrame;
    }
    accumulatorNs -= due * kTickNanoseconds;
    return static_cast<int>(due);
}

float TickClock::alpha() const {
    return static_cast<float>(accumulatorNs) / static_cast<float>(kTickNanoseconds);
}

int runFrameTicks(TickClock &clock, InputState &input, const ViewAngles &view, int64_t nowNs,
                  int maxTicks, const std::function<void(const UserCmd &)> &onTick, int speed) {
    const int ticks = std::min(clock.advance(nowNs, speed), maxTicks);
    for (int tick = 0; tick < ticks; ++tick) {
        onTick(input.buildCmd(view));
    }
    return ticks;
}

int64_t frameLimitWaitNs(int64_t frameElapsedNs, int frameLimit) {
    if (frameLimit == 0) {
        return 0;
    }
    return std::max<int64_t>(0, (kNanosecondsPerSecond / frameLimit) - frameElapsedNs);
}

} // namespace p341
