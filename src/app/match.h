#pragma once

#include "app/options.h"
#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace p341 {

struct MatchStart {
    bool ok = false;
    std::string message; // empty when ok
};

// The map, the world, the navigation graph and the bots of one match, and the state before the last
// tick. The human is slot 0, and a bot has each other active slot. It needs no window, so a test
// can drive it.
class Match {
  public:
    Match() = default;
    // The world holds a pointer to the map of its match.
    Match(const Match &) = delete;
    Match &operator=(const Match &) = delete;
    Match(Match &&) = delete;
    Match &operator=(Match &&) = delete;
    ~Match() = default;

    // Loads the map of `options` from the folder `assetDir` (UTF-8), places the players and builds
    // the navigation graph. Call it once. Every other function needs a start that returned ok. With
    // `hasHuman` false slot 0 is a bot too. A solo match has no bot.
    MatchStart start(const Options &options, std::string_view assetDir, uint64_t seed,
                     bool hasHuman = true);

    // One tick (ADR 7, step 3): the bots think, then the world ticks. A match with no human does
    // not read `human`.
    void tick(const UserCmd &human);

    void setMoveTuning(const MoveTuning &tuning) { matchWorld.setMoveTuning(tuning); }

    const World &world() const { return matchWorld; }
    const WorldState &previous() const { return previousState; }
    const NavGraph &navGraph() const { return nav; }
    const BotTeam &botTeam(int team) const { return teams[static_cast<std::size_t>(team)]; } // 0, 1
    const Bot &bot(int slot) const { return bots[static_cast<std::size_t>(slot)]; } // 0 to 9

  private:
    MapData map;
    World matchWorld;
    NavGraph nav; // of `map`
    WorldState previousState;
    std::array<BotTeam, kTeamCount> teams;
    std::array<Bot, kMaxPlayers> bots;
    std::size_t firstBot = 0; // the slot
};

struct HeadlessResult {
    int64_t ticks = 0; // that the call ran
    int winner = -1;   // the team, 0 or 1. -1: the match did not end
    bool valid = true; // false: `isValid` failed, and the loop stopped
};

// Runs a match that started with no human until it ends, its state is invalid or `maxTicks` ticks
// are over. A second call goes on with the match.
HeadlessResult runHeadlessMatch(Match &match, int64_t maxTicks);

} // namespace p341
