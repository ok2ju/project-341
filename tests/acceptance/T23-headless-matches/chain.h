#pragma once

// Helpers for the tests of T23: the asset folders, the options, and `Chain`, the test's own loop
// over several matches. `Chain` never calls the code of app/headless.h. It counts from the state,
// the events and the bots of each match, so it is a second run and not a copy of the report.

#include <doctest/doctest.h>

#include "app/headless.h"
#include "app/match.h"
#include "app/options.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

namespace runs {

// `Match::start` loads `<asset folder>/maps/<map>.map`. The first folder has `apart` and `buried`,
// the second one has `field`, with a zone, two lanes and five spawn points per side.
inline constexpr const char *kOwnDir =
    P341_SUPPORT_MAP_DIR "/../../acceptance/T23-headless-matches";
inline constexpr const char *kFieldDir =
    P341_SUPPORT_MAP_DIR "/../../acceptance/T22-aiming-and-gunplay";

inline constexpr std::uint64_t kSeed = 341;

inline p341::Options optionsOf(std::string map, int teamSize, std::int64_t ticks) {
    p341::Options options;
    options.map = std::move(map);
    options.teamSize = teamSize;
    options.ticks = ticks;
    return options;
}

// Two players per team, and the first point ends the match. Difficulty 5 against 1 keeps a match
// at about 1 s in debug.
inline p341::Options shortMatches(std::int64_t ticks) {
    p341::Options options = optionsOf("field", 2, ticks);
    options.roundsToWin = 1;
    options.difficultyA = 5;
    options.difficultyB = 1;
    return options;
}

class Chain {
  public:
    // Starts the first match.
    Chain(p341::Options newOptions, const char *newAssetDir, std::uint64_t firstSeed)
        : options(std::move(newOptions)), assetDir(newAssetDir), seed(firstSeed) {
        begin();
    }

    // One tick. When the last tick brought `MatchEnd`, this is tick 1 of the next match.
    void tick() {
        if (hasEnded()) {
            finished = report();
            ++seed;
            begin();
        }
        current->tick(p341::UserCmd{});
        ++finished.ticks;
        const p341::World &world = current->world();
        for (const p341::GameEvent &event : world.events()) {
            if (event.type == p341::EventType::MatchPhase &&
                event.param == static_cast<std::uint8_t>(p341::MatchPhase::RoundEnd) &&
                world.state().lastResult == p341::RoundResult::Draw) {
                ++finished.draws;
            }
        }
        finished.invalid = p341::isValid(world) ? 0 : 1;
    }

    const p341::Match &match() const { return *current; }

    bool hasEnded() const { return current->world().state().phase == p341::MatchPhase::MatchEnd; }

    // Kills of both teams in the match that runs now.
    int killsOfMatch() const {
        int kills = 0;
        for (const p341::PlayerState &player : current->world().state().players) {
            kills += player.kills;
        }
        return kills;
    }

    // What the report has to hold after the ticks so far. The three times stay 0.
    p341::HeadlessReport report() const {
        p341::HeadlessReport result = finished;
        const p341::WorldState &state = current->world().state();
        result.hash = current->world().hash();
        for (int slot = 0; slot < p341::kMaxPlayers; ++slot) {
            const auto team = static_cast<std::size_t>(p341::teamOf(slot));
            result.kills[team] += state.players[static_cast<std::size_t>(slot)].kills;
            result.stuck += current->bot(slot).stuckEvents();
        }
        for (std::size_t team = 0; team < result.rounds.size(); ++team) {
            result.rounds[team] += state.roundsWon[team];
        }
        if (hasEnded()) {
            result.winners += state.roundsWon[0] > state.roundsWon[1] ? 'a' : 'b';
        }
        return result;
    }

  private:
    void begin() {
        current = std::make_unique<p341::Match>();
        const p341::MatchStart start = current->start(options, assetDir, seed, false);
        INFO(start.message);
        REQUIRE(start.ok);
    }

    p341::Options options;
    const char *assetDir;
    std::uint64_t seed;
    std::unique_ptr<p341::Match> current;
    // The counts of the matches before `current`. `ticks`, `draws` and `invalid` hold `current`
    // too.
    p341::HeadlessReport finished;
};

// Compares everything but the three times.
inline void checkCounts(const p341::HeadlessReport &actual, const p341::HeadlessReport &expected) {
    CHECK(actual.ticks == expected.ticks);
    CHECK(actual.hash == expected.hash);
    CHECK(actual.winners == expected.winners);
    CHECK(actual.rounds[0] == expected.rounds[0]);
    CHECK(actual.rounds[1] == expected.rounds[1]);
    CHECK(actual.draws == expected.draws);
    CHECK(actual.kills[0] == expected.kills[0]);
    CHECK(actual.kills[1] == expected.kills[1]);
    CHECK(actual.stuck == expected.stuck);
    CHECK(actual.invalid == expected.invalid);
}

// Criterion R5: every run checks the order of its times. In one run a list that is not sorted can
// give the right order by chance.
inline p341::HeadlessReport run(const p341::Options &options, const char *assetDir,
                                std::uint64_t seed) {
    const p341::HeadlessRun result = p341::runHeadless(options, assetDir, seed);
    INFO(result.message);
    REQUIRE(result.ok);
    CHECK(result.message == "");
    CHECK(result.report.tickMsP50 <= result.report.tickMsP99);
    CHECK(result.report.tickMsP99 <= result.report.tickMsMax);
    return result.report;
}

} // namespace runs
