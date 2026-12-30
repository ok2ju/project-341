#include "app/match.h"

#include "core/log.h"
#include "sim/character.h"
#include "sim/draft.h"
#include "sim/limits.h"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace p341 {

namespace {

// The number of active players.
int playerCount(const WorldState &state) {
    return static_cast<int>(std::ranges::count_if(
        state.players, [](const PlayerState &player) { return player.active; }));
}

// Gives each active slot its character: the list of its team in the options, or else its part of
// the auto-draft, which runs for both teams in every match (PLAN 15).
void fillCharacters(const Options &options, uint64_t seed, MatchConfig &config) {
    const auto drafted = draftCharacters(
        autoDraft(seed, config.teamSize, config.bansPerTeam, characterTable()), kNone);
    const int activeSlots = config.solo ? 1 : kMaxPlayers;
    for (int slot = 0; slot < activeSlots; ++slot) {
        const auto team = static_cast<std::size_t>(teamOf(slot));
        const auto index = static_cast<std::size_t>(slot % kMaxTeamSize);
        const std::vector<uint8_t> &list = team == 0 ? options.charactersA : options.charactersB;
        if (list.empty()) {
            config.characters[slot] = drafted[static_cast<std::size_t>(slot)];
        } else if (index < list.size()) {
            config.characters[slot] = list[index];
        }
    }
}

} // namespace

MatchStart Match::start(const Options &options, std::string_view assetDir, uint64_t seed,
                        bool hasHuman) {
    MapResult loaded = loadMap(std::string(assetDir) + "/maps/" + options.map + ".map");
    if (!loaded.ok) {
        return {.ok = false, .message = std::move(loaded.message)};
    }
    map = std::move(loaded.map);
    if (const int columns = navColumnCount(map); columns > kMaxNavColumns) {
        return {
            .ok = false,
            .message = "the map is too large for the navigation graph: " + std::to_string(columns) +
                       " grid columns, the limit is " + std::to_string(kMaxNavColumns),
        };
    }

    MatchConfig config;
    config.teamSize = options.teamSize;
    config.solo = options.solo;
    config.roundsToWin = options.roundsToWin;
    fillCharacters(options, seed, config);
    LoadResult result = matchWorld.load(map, config, seed);
    if (!result.ok) {
        return {.ok = false, .message = std::move(result.message)};
    }
    nav = buildNavGraph(map);
    logInfo("nav: " + std::to_string(nav.nodes.size()) + " nodes, " +
            std::to_string(nav.links.size()) + " links");
    logInfo("match: map=" + options.map + " players=" +
            std::to_string(playerCount(matchWorld.state())) + " seed=" + std::to_string(seed));
    previousState = matchWorld.state();
    teams[0].reset(0, options.difficultyA, seed, hasHuman ? 0 : -1);
    teams[1].reset(1, options.difficultyB, seed, -1);
    for (std::size_t slot = 0; slot < bots.size(); ++slot) {
        bots[slot].reset(static_cast<int>(slot), seed);
    }
    firstBot = 0;
    if (options.solo) {
        firstBot = bots.size();
    } else if (hasHuman) {
        firstBot = 1;
    }
    return {.ok = true, .message = {}};
}

void Match::tick(const UserCmd &human) {
    std::array<UserCmd, kMaxPlayers> cmds{};
    if (firstBot > 0) {
        cmds[0] = human;
    }
    for (BotTeam &team : teams) {
        team.update(matchWorld, nav);
    }
    for (std::size_t slot = firstBot; slot < bots.size(); ++slot) {
        if (matchWorld.state().players[slot].active) {
            BotTeam &team = teams[static_cast<std::size_t>(teamOf(static_cast<int>(slot)))];
            cmds[slot] = bots[slot].think(matchWorld, nav, team);
        }
    }
    previousState = matchWorld.state();
    matchWorld.tick(cmds);
}

HeadlessResult runHeadlessMatch(Match &match, int64_t maxTicks) {
    HeadlessResult result;
    const WorldState &state = match.world().state();
    while (result.valid && result.ticks < maxTicks && state.phase != MatchPhase::MatchEnd) {
        match.tick(UserCmd{});
        ++result.ticks;
        result.valid = isValid(match.world());
    }
    if (state.phase == MatchPhase::MatchEnd) {
        result.winner = state.roundsWon[0] > state.roundsWon[1] ? 0 : 1;
    }
    return result;
}

} // namespace p341
