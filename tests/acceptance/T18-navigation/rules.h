#pragma once

// Reads assets/maps/arena01.rules.toml (decision 193): what the measured rules of PLAN 7 need and
// MapData does not hold. tools/gen_arena01.py writes the file.

#include <doctest/doctest.h>

#include <glm/glm.hpp>
#include <toml++/toml.hpp>

#include <optional>
#include <string>
#include <vector>

namespace nav {

struct SpawnRoom {
    int side = 0;
    glm::vec3 mins{0.0f};
    glm::vec3 maxs{0.0f};
};

// One segment on the floor from wall to wall, across a main route.
struct Route {
    std::string name;
    glm::vec3 a{0.0f};
    glm::vec3 b{0.0f};
    float gap = 0.0f;
};

struct ArenaRules {
    std::vector<SpawnRoom> rooms;
    std::vector<glm::vec3> doors; // the zone door points, on the floor
    std::vector<Route> routes;
};

inline float numberOf(toml::node_view<const toml::node> view) {
    const std::optional<float> value = view.value<float>();
    REQUIRE(value.has_value());
    return *value;
}

inline glm::vec3 pointOf(toml::node_view<const toml::node> view) {
    REQUIRE(view.is_array());
    REQUIRE(view.as_array()->size() == 3);
    return {numberOf(view[0]), numberOf(view[1]), numberOf(view[2])};
}

// The tables of one array of tables. A missing key gives none.
inline std::vector<const toml::table *> tablesOf(const toml::table &file, const char *key) {
    std::vector<const toml::table *> result;
    const toml::array *items = file[key].as_array();
    if (items == nullptr) {
        return result;
    }
    for (const toml::node &item : *items) {
        REQUIRE(item.is_table());
        result.push_back(item.as_table());
    }
    return result;
}

// A file that does not parse throws, and doctest fails the case with the message.
inline ArenaRules arenaRules() {
    const toml::table file = toml::parse_file(P341_ASSET_DIR "/maps/arena01.rules.toml");
    ArenaRules rules;
    for (const toml::table *room : tablesOf(file, "spawn_room")) {
        const std::optional<int> side = (*room)["side"].value<int>();
        REQUIRE(side.has_value());
        rules.rooms.push_back({*side, pointOf((*room)["min"]), pointOf((*room)["max"])});
    }
    for (const toml::table *door : tablesOf(file, "zone_door")) {
        rules.doors.push_back(pointOf((*door)["point"]));
    }
    for (const toml::table *route : tablesOf(file, "route")) {
        const std::optional<std::string> name = (*route)["name"].value<std::string>();
        REQUIRE(name.has_value());
        rules.routes.push_back(
            {*name, pointOf((*route)["a"]), pointOf((*route)["b"]), numberOf((*route)["gap"])});
    }
    return rules;
}

} // namespace nav
