#include "app/headless.h"

#include "app/match.h"
#include "core/log.h"
#include "sim/game_event.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <format>
#include <memory>
#include <ostream>
#include <utility>
#include <vector>

namespace p341 {

namespace {

constexpr double kNanosecondsPerMillisecond = 1e6;

// The percentiles of the report (PLAN 11).
constexpr int kMedianPercent = 50;
constexpr int kSlowPercent = 99;
constexpr int kAllPercent = 100; // gives the largest value

double toMilliseconds(int64_t ns) { return static_cast<double>(ns) / kNanosecondsPerMillisecond; }

bool hasEnded(const Match &match) { return match.world().state().phase == MatchPhase::MatchEnd; }

// True when the last tick decided a round with a draw.
bool hasDrawn(const World &world) {
    return world.state().lastResult == RoundResult::Draw &&
           std::ranges::any_of(world.events(), [](const GameEvent &event) {
               return event.type == EventType::MatchPhase &&
                      event.param == static_cast<uint8_t>(MatchPhase::RoundEnd);
           });
}

// Adds the counts that `match` holds itself. Call it once for each match, after its last tick.
void addMatch(HeadlessReport &report, const Match &match) {
    const WorldState &state = match.world().state();
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        report.kills[static_cast<std::size_t>(teamOf(slot))] +=
            state.players[static_cast<std::size_t>(slot)].kills;
        report.stuck += match.bot(slot).stuckEvents();
    }
    for (std::size_t team = 0; team < report.rounds.size(); ++team) {
        report.rounds[team] += state.roundsWon[team];
    }
    if (hasEnded(match)) {
        report.winners += state.roundsWon[0] > state.roundsWon[1] ? 'a' : 'b';
    }
}

} // namespace

HeadlessRun runHeadless(const Options &options, std::string_view assetDir, uint64_t seed) {
    HeadlessRun run;
    HeadlessReport &report = run.report;
    // A match cannot move, because its world points to its map.
    auto match = std::make_unique<Match>();
    MatchStart start = match->start(options, assetDir, seed, false);
    // ponytail: 8 bytes for each tick, so 1,000,000,000 ticks need 8 GB. A histogram is the
    // upgrade.
    std::vector<int64_t> tickNs;
    const int64_t tickLimit = options.ticks.value_or(0);
    while (start.ok && report.ticks < tickLimit && report.invalid == 0) {
        if (hasEnded(*match)) {
            addMatch(report, *match);
            ++seed;
            match = std::make_unique<Match>();
            start = match->start(options, assetDir, seed, false);
            continue;
        }
        const auto before = std::chrono::steady_clock::now();
        match->tick(UserCmd{});
        const auto time = std::chrono::steady_clock::now() - before;
        tickNs.push_back(std::chrono::duration_cast<std::chrono::nanoseconds>(time).count());
        ++report.ticks;
        report.draws += hasDrawn(match->world()) ? 1 : 0;
        report.invalid = isValid(match->world()) ? 0 : 1;
    }
    if (!start.ok) {
        return {.ok = false, .message = std::move(start.message), .report = {}};
    }
    addMatch(report, *match);
    report.hash = match->world().hash();

    std::ranges::sort(tickNs);
    report.tickMsP50 = toMilliseconds(percentile(tickNs, kMedianPercent));
    report.tickMsP99 = toMilliseconds(percentile(tickNs, kSlowPercent));
    report.tickMsMax = toMilliseconds(percentile(tickNs, kAllPercent));
    run.ok = true;
    return run;
}

std::string formatReport(const HeadlessReport &report) {
    return std::format("ticks={}\nhash={:016x}\nmatches={}\nwinners={}\nrounds_a={}\nrounds_b={}\n"
                       "draws={}\nkills_a={}\nkills_b={}\nstuck={}\ninvalid={}\n"
                       "tick_ms_p50={:.2f}\ntick_ms_p99={:.2f}\ntick_ms_max={:.2f}\n",
                       report.ticks, report.hash, report.winners.size(), report.winners,
                       report.rounds[0], report.rounds[1], report.draws, report.kills[0],
                       report.kills[1], report.stuck, report.invalid, report.tickMsP50,
                       report.tickMsP99, report.tickMsMax);
}

int headlessMain(const Options &options, std::string_view assetDir, uint64_t seed,
                 std::ostream &out) {
    const HeadlessRun run = runHeadless(options, assetDir, seed);
    if (!run.ok) {
        logError(run.message);
        return 1;
    }
    out << formatReport(run.report);
    if (!out.flush()) {
        logError("the report cannot be written");
        return 1;
    }
    return run.report.invalid == 0 ? 0 : 1;
}

int64_t percentile(std::span<const int64_t> sorted, int percent) {
    if (sorted.empty()) {
        return 0;
    }
    const std::size_t scaled = static_cast<std::size_t>(percent) * sorted.size();
    const std::size_t place = (scaled + kAllPercent - 1) / kAllPercent; // rounded up
    return sorted[place - 1];
}

} // namespace p341
