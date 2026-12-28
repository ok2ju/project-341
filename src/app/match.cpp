#include "app/match.h"

#include "core/log.h"
#include "sim/limits.h"

#include <array>
#include <string>
#include <utility>

namespace p341 {

MatchStart Match::start(const Options &options, std::string_view assetDir, uint64_t seed) {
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
    LoadResult result = matchWorld.load(map, config, seed);
    if (!result.ok) {
        return {.ok = false, .message = std::move(result.message)};
    }
    nav = buildNavGraph(map);
    logInfo("nav: " + std::to_string(nav.nodes.size()) + " nodes, " +
            std::to_string(nav.links.size()) + " links");
    previousState = matchWorld.state();
    return {.ok = true, .message = {}};
}

void Match::tick(const UserCmd &human) {
    std::array<UserCmd, kMaxPlayers> cmds{};
    cmds[0] = human;
    previousState = matchWorld.state();
    matchWorld.tick(cmds);
}

} // namespace p341
