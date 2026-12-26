#include <doctest/doctest.h>

#include "map/map.h"

#include "map_text.h"

#include <string>
#include <vector>

using namespace p341;
using namespace map_text;

namespace {

struct Case {
    std::string name;
    std::string text;
    MapErrorKind kind; // None: the map loads
    int line;          // the line of the "{" of the entity that breaks the rule
};

// Width of the player box (PLAN 5). The gap of two spawn points is max(|dx|, |dy|) minus this.
constexpr float kBoxWidth = 30.0f;

std::string light(int index) {
    return entity("light", {{"origin", vec({static_cast<float>(index) * 64.0f, 0.0f, 200.0f})},
                            {"color", "255 255 255"},
                            {"radius", "300"}});
}

std::string lane(float y) { return entity("lane", {{"origin", vec({0.0f, y, 0.0f})}}); }

std::string zone(float x) {
    return entity("zone", {},
                  boxBrush({x, 0.0f, 0.0f}, {x + 128.0f, 128.0f, 128.0f}, allSides("zone")));
}

// A jump pad volume from (0, 0, 0) to (64, 64, 8).
constexpr float kPadTop = 8.0f;

std::string pad(std::string_view target) {
    return entity("trigger_push", {{"target", std::string(target)}},
                  boxBrush({0.0f, 0.0f, 0.0f}, {64.0f, 64.0f, kPadTop}, allSides("pad")));
}

std::string target(std::string_view name, float z) {
    return entity("target_position",
                  {{"origin", vec({32.0f, 32.0f, z})}, {"targetname", std::string(name)}});
}

std::vector<Case> worldspawnCases() {
    std::vector<Case> cases;
    {
        MapText map;
        map.add(spawn({0.0f, 0.0f, 24.0f}, 0.0f, 0));
        cases.push_back({"no worldspawn", map.text, MapErrorKind::WorldspawnCount, 0});
    }
    {
        MapText map;
        map.add(entity("worldspawn"));
        cases.push_back({"one worldspawn", map.text, MapErrorKind::None, 0});
    }
    {
        MapText map;
        map.add(entity("worldspawn"));
        map.add(spawn({0.0f, 0.0f, 24.0f}, 0.0f, 0));
        const int second = map.add(entity("worldspawn"));
        cases.push_back({"two worldspawn", map.text, MapErrorKind::WorldspawnCount, second});
    }
    return cases;
}

std::vector<Case> spawnCases() {
    std::vector<Case> cases;

    // A side that is not 0 or 1, in the second spawn point.
    for (const char *side : {"2", "-1", "x", "0.5"}) {
        MapText map;
        map.add(entity("worldspawn"));
        map.add(spawn({0.0f, 0.0f, 24.0f}, 0.0f, 0));
        const int bad =
            map.add(entity("spawn", {{"origin", "200 0 24"}, {"angle", "0"}, {"side", side}}));
        cases.push_back({std::string("side ") + side, map.text, MapErrorKind::SpawnSide, bad});
    }
    {
        MapText map;
        map.add(entity("worldspawn"));
        const int bad = map.add(entity("spawn", {{"origin", "200 0 24"}, {"angle", "0"}}));
        cases.push_back({"no side", map.text, MapErrorKind::SpawnSide, bad});
    }

    // The limit of one side, and one spawn point above it. The points are 64 units apart.
    for (const int side : {0, 1}) {
        for (const int count : {kMaxSpawnsPerSide, kMaxSpawnsPerSide + 1}) {
            MapText map;
            map.add(entity("worldspawn"));
            int last = 0;
            for (int i = 0; i < count; ++i) {
                last = map.add(spawn(
                    {static_cast<float>(side) * 1000.0f, static_cast<float>(i) * 64.0f, 24.0f},
                    0.0f, side));
            }
            const bool tooMany = count > kMaxSpawnsPerSide;
            cases.push_back(
                {std::to_string(count) + " spawn points on side " + std::to_string(side), map.text,
                 tooMany ? MapErrorKind::SpawnCount : MapErrorKind::None, tooMany ? last : 0});
        }
    }
    {
        MapText map;
        map.add(entity("worldspawn"));
        for (int i = 0; i < kMaxSpawnsPerSide; ++i) {
            map.add(spawn({0.0f, static_cast<float>(i) * 64.0f, 24.0f}, 0.0f, 0));
            map.add(spawn({1000.0f, static_cast<float>(i) * 64.0f, 24.0f}, 180.0f, 1));
        }
        cases.push_back({"both sides full", map.text, MapErrorKind::None, 0});
    }

    // The gap of two spawn points: max(|dx|, |dy|) - 30 against kMinSpawnGap. Z has no part.
    struct Gap {
        const char *name;
        glm::vec3 second;
        int side;
        bool tooClose;
    };
    const float clear = kBoxWidth + kMinSpawnGap;
    const std::vector<Gap> gaps = {
        {"gap equal to the minimum in X", {clear, 0.0f, 24.0f}, 0, false},
        {"gap equal to the minimum in Y", {0.0f, -clear, 24.0f}, 0, false},
        {"gap under the minimum in X", {clear - 1.0f, 0.0f, 24.0f}, 0, true},
        {"gap under the minimum in Y", {0.0f, clear - 1.0f, 24.0f}, 0, true},
        {"gap under the minimum to the other side", {-(clear - 1.0f), 0.0f, 24.0f}, 1, true},
        {"gap under the minimum in X and equal in Y", {clear - 1.0f, clear, 24.0f}, 0, false},
        {"one above the other", {0.0f, 0.0f, 1024.0f}, 0, true},
    };
    for (const Gap &gap : gaps) {
        MapText map;
        map.add(entity("worldspawn"));
        map.add(spawn({0.0f, 0.0f, 24.0f}, 0.0f, 0));
        const int second = map.add(spawn(gap.second, 0.0f, gap.side));
        cases.push_back({gap.name, map.text,
                         gap.tooClose ? MapErrorKind::SpawnGap : MapErrorKind::None,
                         gap.tooClose ? second : 0});
    }
    return cases;
}

std::vector<Case> countCases() {
    std::vector<Case> cases;
    {
        MapText map;
        map.add(entity("worldspawn"));
        map.add(zone(0.0f));
        const int second = map.add(zone(500.0f));
        cases.push_back({"two zones", map.text, MapErrorKind::ZoneCount, second});
    }
    for (const int count : {1, 2, 3}) {
        MapText map;
        map.add(entity("worldspawn"));
        int last = 0;
        for (int i = 0; i < count; ++i) {
            last = map.add(lane(static_cast<float>(i) * 100.0f));
        }
        const bool valid = count == 2;
        cases.push_back({std::to_string(count) + " lane points", map.text,
                         valid ? MapErrorKind::None : MapErrorKind::LaneCount, valid ? 0 : last});
    }
    for (const int count : {kMaxLights, kMaxLights + 1}) {
        MapText map;
        map.add(entity("worldspawn"));
        int last = 0;
        for (int i = 0; i < count; ++i) {
            last = map.add(light(i));
        }
        const bool tooMany = count > kMaxLights;
        cases.push_back({std::to_string(count) + " lights", map.text,
                         tooMany ? MapErrorKind::LightCount : MapErrorKind::None,
                         tooMany ? last : 0});
    }
    return cases;
}

std::vector<Case> padCases() {
    std::vector<Case> cases;
    const float limit = kPadTop + kPushTargetClearance;
    {
        MapText map;
        map.add(entity("worldspawn"));
        const int bad = map.add(pad("up"));
        cases.push_back({"no target_position", map.text, MapErrorKind::PushTarget, bad});
    }
    {
        MapText map;
        map.add(entity("worldspawn"));
        map.add(target("other", limit + 100.0f));
        const int bad = map.add(pad("up"));
        cases.push_back(
            {"target_position with another name", map.text, MapErrorKind::PushTarget, bad});
    }
    {
        MapText map;
        map.add(entity("worldspawn"));
        const int bad = map.add(pad("up"));
        map.add(target("up", limit));
        cases.push_back({"target at the limit", map.text, MapErrorKind::PushTargetHeight, bad});
    }
    {
        MapText map;
        map.add(entity("worldspawn"));
        map.add(pad("up"));
        map.add(target("up", limit + 1.0f));
        cases.push_back({"target above the limit", map.text, MapErrorKind::None, 0});
    }
    {
        MapText map;
        map.add(entity("worldspawn"));
        map.add(target("up", limit + 1.0f));
        map.add(pad("up"));
        cases.push_back({"target_position before trigger_push", map.text, MapErrorKind::None, 0});
    }
    return cases;
}

} // namespace

// Criterion A6. Each text holds one fault, or none.
TEST_CASE("map error: every map error of PLAN 7 with its passing neighbour") {
    std::vector<Case> cases = worldspawnCases();
    for (const std::vector<Case> &more : {spawnCases(), countCases(), padCases()}) {
        cases.insert(cases.end(), more.begin(), more.end());
    }
    for (const Case &row : cases) {
        CAPTURE(row.name);
        checkResult(parseMap(row.text), row.kind, row.line);
    }
}
