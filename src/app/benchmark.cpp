#include "app/benchmark.h"

#include "app/headless.h"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <vector>

namespace p341 {

namespace {

constexpr int64_t kNanosecondsPerMillisecond = 1'000'000;

// The percentiles of the report.
constexpr int kMedianPercent = 50;
constexpr int kSlowPercent = 99;
constexpr int kAllPercent = 100; // gives the largest value

// Milliseconds with 6 decimals from whole numbers, so no digit of the nanoseconds is rounded.
std::string exactMilliseconds(int64_t ns) {
    return std::format("{}.{:06}", ns / kNanosecondsPerMillisecond,
                       ns % kNanosecondsPerMillisecond);
}

double toMilliseconds(int64_t ns) {
    return static_cast<double>(ns) / static_cast<double>(kNanosecondsPerMillisecond);
}

} // namespace

Settings benchmarkSettings() {
    Settings settings;
    settings.vsync = false;
    settings.frameLimit = 0;
    settings.fullscreen = false;
    settings.resolution = kBenchmarkSize;
    return settings;
}

std::string benchmarkCsv(std::span<const FrameSample> samples) {
    std::string csv = "frame,ticks,frame_ms,tick_ms,ui_ms,world_ms,hud_ms,swap_ms\n";
    for (std::size_t frame = 0; frame < samples.size(); ++frame) {
        const FrameSample &sample = samples[frame];
        std::format_to(std::back_inserter(csv), "{},{},{},{},{},{},{},{}\n", frame, sample.ticks,
                       exactMilliseconds(sample.frameNs), exactMilliseconds(sample.tickNs),
                       exactMilliseconds(sample.uiNs), exactMilliseconds(sample.worldNs),
                       exactMilliseconds(sample.hudNs), exactMilliseconds(sample.swapNs));
    }
    return csv;
}

std::string benchmarkReport(const BenchmarkRun &run, std::span<const FrameSample> samples) {
    std::vector<int64_t> frameNs;
    frameNs.reserve(samples.size());
    for (const FrameSample &sample : samples) {
        frameNs.push_back(sample.frameNs);
    }
    std::ranges::sort(frameNs);
    return std::format("seed={}\nticks={}\nframes={}\nsize={}x{}\nquality={}\nhash={:016x}\n"
                       "frame_ms_p50={:.3f}\nframe_ms_p99={:.3f}\nframe_ms_max={:.3f}\n",
                       run.seed, run.ticks, samples.size(), run.size.width, run.size.height,
                       run.quality == Quality::Low ? "low" : "high", run.hash,
                       toMilliseconds(percentile(frameNs, kMedianPercent)),
                       toMilliseconds(percentile(frameNs, kSlowPercent)),
                       toMilliseconds(percentile(frameNs, kAllPercent)));
}

} // namespace p341
