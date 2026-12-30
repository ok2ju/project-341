#include "roster.h"

#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "bots/perception.h"
#include "bots/skill_use.h"

#include "acceptance/T18-navigation/nav.h"
#include "acceptance/T21-decisions-and-round-plan/decide.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;

// The four new triggers, through `skillAim` (PLAN 9 "Skill use" and the design).

namespace {

constexpr float kPointError = 0.1f;
constexpr glm::vec3 kWestSpot{-900.0f, 0.0f, 24.0f};

glm::vec3 east(float distance, float y = 0.0f) { return kWestSpot + glm::vec3(distance, y, 0.0f); }

// A bot at `kWestSpot` that knows nothing and does not travel.
struct Scene {
    SkillWorld round;
    std::vector<Belief> beliefs;
    std::vector<glm::vec3> path;
    std::array<bool, kMaxTeamSize> matesInFight{};

    explicit Scene(const Skill &skill, MapData map = arena())
        : round(skillConfig(skill.character), std::move(map)) {
        sendAwayAllBut(world(), {});
        placeOnGround(world(), kUser, kWestSpot);
    }

    World &world() { return round.world; }

    void believe(int slot, glm::vec3 position, int age = 0,
                 BeliefSource source = BeliefSource::Seen) {
        beliefs.push_back({.slot = static_cast<std::uint8_t>(slot),
                           .source = source,
                           .age = age,
                           .position = position});
    }

    std::optional<SkillAim> aim(const SkillRow &row) {
        SkillSituation situation{};
        situation.beliefs = beliefs;
        situation.path = path;
        situation.matesInFight = matesInFight;
        return skillAim(round.world, kUser, row, situation);
    }
};

glm::vec3 floorUnder(glm::vec3 point) { return {point.x, point.y, 0.0f}; }

std::string wallAt(float x, float height) {
    const float left = kWestSpot.x + x;
    return movement::box({left, -200.0f, 0.0f}, {left + 16.0f, 200.0f, height}, "wall");
}

} // namespace

// Criterion R24, and the worry "a bot tethers into the next corner". Only the tether has an aim:
// the floor under the last free waypoint in its range.
TEST_CASE("traverse: a long free way in the path of a bot that knows no enemy (table: 3 skills and "
          "10 paths)") {
    for (const Skill &skill : {tether(), lift(), sprint()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        REQUIRE(row.botTrigger == BotTrigger::Traverse);
        const float t1 = row.t1;
        const float t2 = row.t2;
        // Two walls along the first part of the way. A point north of them is not free.
        const auto corridor = [](float length) {
            const float last = kWestSpot.x + length;
            return movement::box({-1000.0f, 40.0f, 0.0f}, {last, 56.0f, 200.0f}, "wall") +
                   movement::box({-1000.0f, -56.0f, 0.0f}, {last, -40.0f, 200.0f}, "wall");
        };
        struct Row {
            std::string name;
            std::string brushes;
            std::vector<glm::vec3> path;
            bool isTrue;
            glm::vec3 tetherEnd;
        };
        const float middle = (t2 + 700.0f) * 0.5f; // more than `t2` and in the range of Tether
        const std::vector<Row> rows = {
            {"no path", "", {}, false, {}},
            {"around a corner of nothing",
             "",
             {east(300.0f), east(700.0f), east(700.0f, 400.0f)},
             true,
             east(700.0f)},
            {"as long as t1", "", {east(middle), east(t1)}, false, {}},
            {"longer than t1", "", {east(middle), east(t1 + 1.0f)}, true, east(middle)},
            {"the first corner at t2",
             corridor(t2 + 60.0f),
             {east(t2 * 0.5f), east(t2), east(t2 + 100.0f, 600.0f)},
             true,
             east(t2)},
            {"the first corner before t2",
             corridor(t2 + 59.0f),
             {east(t2 * 0.5f), east(t2 - 1.0f), east(t2 + 99.0f, 600.0f)},
             false,
             {}},
            {"a wall across the way",
             wallAt(200.0f, 128.0f),
             {east(100.0f), east(850.0f)},
             false,
             {}},
            {"a step across the way",
             wallAt(200.0f, 16.0f),
             {east(middle), east(middle, 700.0f)},
             true,
             east(middle)},
            {"a loop that ends far enough", "", {east(700.0f), east(middle)}, true, east(middle)},
            {"a loop that ends too near", "", {east(700.0f), east(t2 - 100.0f)}, false, {}},
        };
        for (const Row &place : rows) {
            CAPTURE(place.name);
            Scene scene(skill, arena(place.brushes));
            scene.path = place.path;
            const std::optional<SkillAim> aim = scene.aim(row);
            CHECK(aim.has_value() == place.isTrue);
            const bool hasAim = row.delivery == SkillDelivery::AimPoint;
            if (aim) {
                REQUIRE(aim->point.has_value() == hasAim);
            }
            if (aim && hasAim) {
                CHECK(isNearVector(*aim->point, floorUnder(place.tetherEnd), kPointError));
            }
            // Any belief ends it, also one about an enemy that the bot only heard.
            scene.believe(kEnemy, east(1500.0f), 40, BeliefSource::Heard);
            CHECK_FALSE(scene.aim(row).has_value());
        }
    }
}

// Criterion R24: a waypoint whose floor is out of the range is not free for a skill with a range.
TEST_CASE("traverse: a tether goes to the last waypoint with its floor in the range") {
    const SkillRow row = tether().row();
    const float flat = std::sqrt(row.range * row.range - 50.0f * 50.0f); // the eye is 50 high
    for (const float beyond : {-1.0f, 1.0f}) {
        CAPTURE(beyond);
        Scene scene(tether());
        scene.path = {east(400.0f), east(flat + beyond), east(1200.0f)};
        const std::optional<SkillAim> aim = scene.aim(row);
        REQUIRE(aim.has_value());
        REQUIRE(aim->point.has_value());
        CHECK(isNearVector(*aim->point,
                           floorUnder(beyond < 0.0f ? east(flat + beyond) : east(400.0f)),
                           kPointError));
    }
}

// Criterion R24: the ray of the tether may stop up to `kTetherArriveDistance` before the floor
// under the waypoint. A low ledge stops it, and the bot walks over the ledge.
TEST_CASE(
    "traverse: a ledge near the end of the ray does not stop a tether and one far from it does "
    "(table: 2 ledges)") {
    struct Row {
        float before; // from the ledge to the waypoint
        float height;
    };
    constexpr float kDistance = 500.0f;
    for (const Row &row :
         {Row{kTetherArriveDistance - 15.0f, 5.0f}, Row{kTetherArriveDistance + 15.0f, 9.0f}}) {
        CAPTURE(row.before);
        const float left = kWestSpot.x + kDistance - row.before;
        Scene scene(tether(), arena(movement::box({left, -200.0f, 0.0f},
                                                  {left + 4.0f, 200.0f, row.height}, "wall")));
        scene.path = {east(kDistance), east(kDistance, 700.0f)};
        const std::optional<SkillAim> aim = scene.aim(tether().row());
        const bool isTrue = row.before < kTetherArriveDistance;
        CHECK(aim.has_value() == isTrue);
        if (aim) {
            REQUIRE(aim->point.has_value());
            CHECK(isNearVector(*aim->point, floorUnder(east(kDistance)), kPointError));
        }
    }
}

// Criterion R24.
TEST_CASE("escape: low health and a visible enemy (table: 6 rows)") {
    const SkillRow row = hop().row();
    REQUIRE(row.botTrigger == BotTrigger::Escape);
    struct Row {
        std::string name;
        float health;
        std::vector<Belief> beliefs;
        std::optional<glm::vec3> point;
    };
    const auto belief = [](int slot, float distance, int age, BeliefSource source) {
        return Belief{.slot = static_cast<std::uint8_t>(slot),
                      .source = source,
                      .age = age,
                      .position = east(distance)};
    };
    const Belief seen = belief(kEnemy, 500.0f, 0, BeliefSource::Seen);
    const Belief nearer = belief(kSecondEnemy, 200.0f, 0, BeliefSource::Seen);
    const Belief remembered = belief(kEnemy, 100.0f, 1, BeliefSource::Seen);
    const Belief heard = belief(kEnemy, 100.0f, 0, BeliefSource::Heard);
    const std::vector<Row> rows = {
        {"hurt with an enemy in view", row.t1 - 1.0f, {seen}, east(500.0f)},
        {"the nearest of two", row.t1 - 1.0f, {seen, nearer}, east(200.0f)},
        {"the visible one and not a nearer memory",
         row.t1 - 1.0f,
         {remembered, nearer},
         east(200.0f)},
        {"health at t1", row.t1, {seen}, std::nullopt},
        {"nobody in view", row.t1 - 1.0f, {remembered}, std::nullopt},
        {"a sound only", row.t1 - 1.0f, {heard}, std::nullopt},
    };
    for (const Row &place : rows) {
        CAPTURE(place.name);
        Scene scene(hop());
        scene.beliefs = place.beliefs;
        signature::setHealth(scene.world(), kUser, static_cast<std::int32_t>(place.health));
        const std::optional<SkillAim> aim = scene.aim(row);
        CHECK(aim.has_value() == place.point.has_value());
        if (aim && place.point) {
            REQUIRE(aim->point.has_value());
            CHECK(isNearVector(*aim->point, *place.point, kPointError));
        }
    }
}

// Criterion R24. The row with a longer range is a copy: the eye is higher than the origin, so the
// range of the skill would end the trigger before `t1`.
TEST_CASE("zone deny: the enemy team holds the zone and its centre is near (table: 6 rows)") {
    const SkillRow row = snare().row();
    REQUIRE(row.botTrigger == BotTrigger::ZoneDeny);
    SkillRow farRow = row;
    farRow.range = 2.0f * row.range;
    const auto spotAt = [](float distance) { // from the centre of the zone of the field
        constexpr float kX = -735.0f;
        return glm::vec3(kX, std::sqrt(distance * distance - kX * kX - 24.0f * 24.0f), 24.0f);
    };
    struct Row {
        std::string name;
        SkillRow skill;
        glm::vec3 spot;
        int holder;
        bool isTrue;
    };
    const glm::vec3 near{-400.0f, 0.0f, 24.0f};
    const std::vector<Row> rows = {
        {"the enemy holds it", row, near, rounds::kTeamB, true},
        {"the own team holds it", row, near, rounds::kTeamA, false},
        {"nobody holds it", row, near, kNone, false},
        {"just inside t1", farRow, spotAt(row.t1 - 0.5f), rounds::kTeamB, true},
        {"just outside t1", farRow, spotAt(row.t1 + 0.5f), rounds::kTeamB, false},
        {"out of the range of the skill", row, spotAt(row.t1 - 0.5f), rounds::kTeamB, false},
    };
    for (const Row &place : rows) {
        CAPTURE(place.name);
        Scene scene(snare(), decide::fieldMap({.spawns = kTeamSize, .hasZone = true}));
        placeOnGround(scene.world(), kUser, place.spot);
        editState(scene.world(), [&place](WorldState &state) {
            state.zoneHolder = static_cast<std::uint8_t>(place.holder);
        });
        const std::optional<SkillAim> aim = scene.aim(place.skill);
        CHECK(aim.has_value() == place.isTrue);
        if (aim) {
            REQUIRE(aim->point.has_value());
            CHECK(isNearVector(*aim->point, decide::kZoneCentre, kPointError));
        }
    }
}

// Criterion R24: the centre of the zone of arena01 is inside the cover, and it stays where it is.
// The bot stands on the nodes of the graph around the zone.
TEST_CASE("zone deny: on arena01 the aim is the centre of the zone from most places near it") {
    const SkillRow row = snare().row();
    Scene scene(snare(), nav::arena());
    const std::optional<glm::vec3> centre = zoneCentre(scene.world().map());
    REQUIRE(centre.has_value());
    editState(scene.world(), [](WorldState &state) { state.zoneHolder = rounds::kTeamB; });
    int places = 0;
    int uses = 0;
    int wrong = 0;
    for (const NavNode &node : nav::arenaGraph().nodes) {
        const float distance = glm::distance(node.origin, *centre);
        const bool isLevel = std::abs(node.origin.z - 24.0f - centre->z) < 1.0f;
        if (distance > 400.0f || !isLevel) {
            continue;
        }
        placeOnGround(scene.world(), kUser, node.origin);
        const std::optional<SkillAim> aim = scene.aim(row);
        ++places;
        uses += aim ? 1 : 0;
        wrong += aim && (!aim->point || !isNearVector(*aim->point, *centre, kPointError)) ? 1 : 0;
    }
    MESSAGE(uses << " of " << places << " places");
    CHECK(places > 20);
    CHECK(uses * 2 > places);
    CHECK(wrong == 0);
}

// Criterion R24.
TEST_CASE("ally in fight: the weakest teammate that fights in view (table: 2 skills and 9 rows)") {
    struct Row {
        std::string name;
        float first; // how far each teammate is, to the east
        float second;
        std::int32_t firstHealth, secondHealth;
        bool isFirstInFight, isSecondInFight;
        std::string brushes;
        int wanted; // -1: nobody
    };
    for (const Skill &skill : {cover(), canopy()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        REQUIRE(row.botTrigger == BotTrigger::AllyInFight);
        constexpr float kEyeRise = kEyeHeight; // from the origin of the teammate
        const float limit = std::sqrt(row.t1 * row.t1 - kEyeRise * kEyeRise);
        const std::vector<Row> rows = {
            {"one fights", 300.0f, 400.0f, 100, 50, true, false, "", kTeammate},
            {"the other fights", 300.0f, 400.0f, 50, 100, false, true, "", kSecondTeammate},
            {"both and the first is weaker", 400.0f, 300.0f, 40, 60, true, true, "", kTeammate},
            {"both and the second is weaker", 300.0f, 400.0f, 60, 40, true, true, "",
             kSecondTeammate},
            {"both and as weak", 300.0f, 400.0f, 60, 60, true, true, "", kTeammate},
            {"nobody fights", 300.0f, 400.0f, 10, 10, false, false, "", -1},
            {"just inside t1", limit - 0.5f, 300.0f, 100, 100, true, false, "", kTeammate},
            {"just outside t1", limit + 0.5f, 300.0f, 100, 100, true, false, "", -1},
            {"behind a wall", 300.0f, 100.0f, 100, 100, true, false, wallAt(200.0f, 200.0f), -1},
        };
        for (const Row &place : rows) {
            CAPTURE(place.name);
            Scene scene(skill, arena(place.brushes));
            // Side by side, so neither stands in the ray to the other.
            placeOnGround(scene.world(), kTeammate, east(place.first));
            placeOnGround(scene.world(), kSecondTeammate, east(place.second, -60.0f));
            signature::setHealth(scene.world(), kTeammate, place.firstHealth);
            signature::setHealth(scene.world(), kSecondTeammate, place.secondHealth);
            scene.matesInFight[kTeammate] = place.isFirstInFight;
            scene.matesInFight[kSecondTeammate] = place.isSecondInFight;
            const std::optional<SkillAim> aim = scene.aim(row);
            CHECK(aim.has_value() == (place.wanted >= 0));
            if (aim && place.wanted >= 0) {
                REQUIRE(aim->point.has_value());
                const glm::vec3 mate = playerOf(scene.world(), place.wanted).origin;
                const bool isOnFloor = row.delivery == SkillDelivery::AimPoint;
                CHECK(isNearVector(*aim->point, isOnFloor ? floorUnder(mate) : mate, kPointError));
            }
            // A dead teammate needs no shield.
            kill(scene.world(), kTeammate);
            kill(scene.world(), kSecondTeammate);
            CHECK_FALSE(scene.aim(row).has_value());
        }
    }
}
