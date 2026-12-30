#pragma once

#include "app/options.h"
#include "app/settings.h"

#include <cstdint>
#include <span>
#include <string>

namespace p341 {

// The benchmark of PLAN 11: the game loop with a bot in every slot, fixed settings and one sample
// for each frame. `--seed` and `--ticks` change the two values for one run.

inline constexpr uint64_t kBenchmarkSeed = 1;
inline constexpr int64_t kBenchmarkTicks = 7500;                           // 60 s
inline constexpr ScreenSize kBenchmarkSize{.width = 1920, .height = 1080}; // PLAN 1

// One frame of a benchmark. The times are nanoseconds of the frame clock.
struct FrameSample {
    int64_t frameNs = 0; // from the start of the frame to its end, after the swap
    int64_t tickNs = 0;  // the ticks of the frame: bots, world, the events to render, ui, audio
    int64_t uiNs = 0;    // Dear ImGui: from the new frame to ImGui::Render
    int64_t worldNs = 0; // Renderer::draw
    int64_t hudNs = 0;   // hudLayout, drawHud and the ImGui draw data
    int64_t swapNs = 0;  // SDL_GL_SwapWindow
    int ticks = 0;       // that ran in the frame
};

// What a benchmark ran with. `size` is the drawable size of the last frame in pixels.
struct BenchmarkRun {
    uint64_t seed = 0;
    int64_t ticks = 0; // that ran
    uint64_t hash = 0; // of the world after the last tick
    ScreenSize size;
    Quality quality = Quality::High;
};

// The defaults with vsync off, frame limit 0, fullscreen off and the resolution kBenchmarkSize.
Settings benchmarkSettings();

// The header line, then one line for each frame: its number from 0, its ticks, and the six times
// in milliseconds with 6 decimals, which is the full nanosecond value. Each line ends with '\n'.
std::string benchmarkCsv(std::span<const FrameSample> samples);

// One `key=value` line for each of seed, ticks, frames, size, quality, hash, frame_ms_p50,
// frame_ms_p99 and frame_ms_max, in this order. A percentile is the nearest rank of `frameNs` over
// every sample. Each time has 3 decimals. Each line ends with '\n'.
std::string benchmarkReport(const BenchmarkRun &run, std::span<const FrameSample> samples);

} // namespace p341
