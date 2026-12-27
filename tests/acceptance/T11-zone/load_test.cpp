#include <doctest/doctest.h>

#include "app/match.h"
#include "app/options.h"

#include "zone.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace zone;

namespace {

const std::uint64_t kSeed = 341;

MatchConfig soloOf(MatchConfig config) {
    config.solo = true;
    return config;
}

MatchConfig defaultsWithTeamSize(int teamSize) {
    MatchConfig config;
    config.teamSize = teamSize;
    return config;
}

bool namesZone(const std::string &message) { return message.find("zone") != std::string::npos; }

} // namespace

// Criterion A5 (PLAN 7, decision 157) and the worry "load accepts a map with no zone while the
// zone is on". The refusal, and the three cases next to it that must still load.
TEST_CASE("load: a map with no zone is an error only when the zone is on") {
    struct Row {
        std::string name;
        bool hasZone;
        MatchConfig config;
        bool ok;
    };
    const std::vector<Row> rows = {
        {"no zone and zoneWinTicks 4", false, zoneConfig(kShortWin), false},
        {"no zone and the default config with teamSize 1", false, defaultsWithTeamSize(1), false},
        {"no zone and zoneWinTicks 0", false, zoneConfig(0), true},
        {"no zone and zoneWinTicks 4 with solo", false, soloOf(zoneConfig(kShortWin)), true},
        {"a zone and zoneWinTicks 4", true, zoneConfig(kShortWin), true},
    };
    const MapData flat = flatMap();
    const MapData zoned = zoneMap(1);
    REQUIRE_FALSE(flat.zone.has_value());
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        const LoadResult result = world.load(row.hasZone ? zoned : flat, row.config, kSeed);
        CAPTURE(result.message);
        CHECK(result.ok == row.ok);
        if (row.ok) {
            CHECK(result.message.empty());
        } else {
            CHECK(namesZone(result.message));
        }
    }
}

// Criterion A5, "Also" (`world.h`: after an error the world is unchanged).
TEST_CASE("load: a world keeps its map and its state after the zone error") {
    const int ticksBefore = 5;
    const MapData flat = flatMap();
    const MapData zoned = zoneMap(1);
    World world;
    loadWorld(world, zoned, zoneConfig(kShortWin), kSeed);
    idle(world, ticksBefore);
    const std::uint64_t before = world.hash();

    const LoadResult result = world.load(flat, zoneConfig(kShortWin), kSeed + 1);
    CAPTURE(result.message);
    CHECK_FALSE(result.ok);
    CHECK(namesZone(result.message));
    CHECK(world.hash() == before);
    const bool hasKeptMap = &world.map() == &zoned;
    CHECK(hasKeptMap);
}

// Criterion A5, "Also" (choice 1): `boost01` has no zone, so only a solo match starts on it.
TEST_CASE("load: Match::start on boost01 is an error without solo") {
    Options options;
    options.map = "boost01";
    options.teamSize = 2;

    SUBCASE("teamSize 2: the zone error") {
        Match match;
        const MatchStart start = match.start(options, P341_ASSET_DIR, kSeed);
        CAPTURE(start.message);
        CHECK_FALSE(start.ok);
        CHECK(namesZone(start.message));
    }

    SUBCASE("solo: ok") {
        options.solo = true;
        Match match;
        const MatchStart start = match.start(options, P341_ASSET_DIR, kSeed);
        CAPTURE(start.message);
        CHECK(start.ok);
        CHECK(start.message.empty());
    }
}
