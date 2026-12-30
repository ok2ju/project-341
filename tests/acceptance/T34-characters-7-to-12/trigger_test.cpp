#include "newcomers.h"

#include "bots/bot_team.h"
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
using namespace newcomers;

// The new pairs of a trigger and a delivery, through `skillAim` (PLAN 9 "Skill use" and the
// design).

namespace {

constexpr float kPointError = 0.1f;
constexpr glm::vec3 kMiddle{0.0f, 0.0f, 24.0f};
constexpr glm::vec3 kWestSpot{-900.0f, 0.0f, 24.0f};

glm::vec3 floorUnder(glm::vec3 point, float floorZ = 0.0f) { return {point.x, point.y, floorZ}; }

Belief beliefOf(int slot, glm::vec3 position, int age = 0,
                BeliefSource source = BeliefSource::Seen) {
    return {.slot = static_cast<std::uint8_t>(slot),
            .source = source,
            .age = age,
            .position = position};
}
Belief seen(int slot, glm::vec3 position) { return beliefOf(slot, position); }
Belief remembered(int slot, glm::vec3 position) { return beliefOf(slot, position, 1); }
Belief heard(int slot, glm::vec3 position) {
    return beliefOf(slot, position, 0, BeliefSource::Heard);
}

// A bot at `spot` that knows nothing and does not travel. Everybody else is far away and out of the
// reach of each skill.
struct Scene {
    Skill skill;
    SkillWorld round;
    std::vector<Belief> beliefs;
    std::vector<glm::vec3> path;
    bool isWaiting = false;

    Scene(Skill newSkill, glm::vec3 spot, MapData map = skills::arena())
        : skill(std::move(newSkill)), round(skills::skillConfig(skill.character), std::move(map)) {
        for (const int slot : {kTeammate, kSecondTeammate}) {
            kill(world(), slot);
        }
        placeOnGround(world(), kUser, spot);
    }

    World &world() { return round.world; }

    void putMate(int slot, glm::vec3 origin) {
        shots::editPlayer(world(), slot, [](PlayerState &player) {
            player.alive = true;
            player.health = kFullHealth;
        });
        placeOnGround(world(), slot, origin);
    }

    // The health right under the threshold of the row, or at it.
    void hurt(bool isUnder = true) {
        signature::setHealth(world(), kUser,
                             static_cast<std::int32_t>(skill.row().t1) - (isUnder ? 1 : 0));
    }

    std::optional<SkillAim> aim() {
        SkillSituation situation{};
        situation.beliefs = beliefs;
        situation.path = path;
        situation.isWaiting = isWaiting;
        return skillAim(round.world, kUser, skill.row(), situation);
    }

    // The aim is true with `expected` as its point, or false.
    void check(std::optional<glm::vec3> expected) {
        const std::optional<SkillAim> result = aim();
        CHECK(result.has_value() == expected.has_value());
        if (result && expected) {
            REQUIRE(result->point.has_value());
            CAPTURE(movement::vec(*result->point));
            CAPTURE(movement::vec(*expected));
            CHECK(isNearVector(*result->point, *expected, kPointError));
        }
    }
};

void requirePair(const Skill &skill, BotTrigger trigger, SkillDelivery delivery) {
    REQUIRE(skill.row().botTrigger == trigger);
    REQUIRE(skill.row().delivery == delivery);
}

// A wall across Y 0 from X `left` to `left` + 16.
std::string wallAt(float left, float height = 200.0f) {
    return movement::box({left, -200.0f, 0.0f}, {left + 16.0f, 200.0f, height}, "wall");
}

} // namespace

// Criterion R26.
TEST_CASE("self low: low health alone and no enemy is needed (both sides of the threshold)") {
    requirePair(patch(), BotTrigger::SelfLow, SkillDelivery::Self);
    for (const bool isUnder : {true, false}) {
        for (const bool hasEnemy : {false, true}) {
            CAPTURE(isUnder);
            CAPTURE(hasEnemy);
            Scene scene(patch(), kMiddle);
            scene.hurt(isUnder);
            if (hasEnemy) {
                scene.beliefs = {seen(kEnemy, {300.0f, 0.0f, 24.0f})};
            }
            const std::optional<SkillAim> aim = scene.aim();
            CHECK(aim.has_value() == isUnder);
            CHECK_FALSE((aim && aim->point)); // no aim, so it presses at once
        }
    }
}

// Criterion R26: the way of Blink. The enemy is in the east, so the way goes to the west.
TEST_CASE("escape with a point: the floor at the end of a free way away from the enemy (table: 8 "
          "maps)") {
    requirePair(blink(), BotTrigger::Escape, SkillDelivery::AimPoint);
    const float way = blink().row().t2;
    const float half = kPlayerMaxs.x;
    struct Row {
        std::string name;
        std::string brushes;
        float floorZ; // under the bot
        std::optional<glm::vec3> point;
    };
    const glm::vec3 end{-way, 0.0f, 0.0f};
    const auto platform = [](float height) {
        return movement::box({-20.0f, -200.0f, 0.0f}, {400.0f, 200.0f, height}, "trim");
    };
    const std::vector<Row> rows = {
        {"open", "", 0.0f, end},
        // The end of the way is `way` + `half` from the bot. The far face of a wall does not count.
        {"a wall just behind the end", wallAt(-way - half - 1.0f - 16.0f), 0.0f, end},
        {"a wall just before the end", wallAt(-way - half + 1.0f - 16.0f), 0.0f, std::nullopt},
        {"a wall in the middle", wallAt(-150.0f), 0.0f, std::nullopt},
        {"a ledge under the step height", wallAt(-150.0f, 17.0f), 0.0f, end},
        {"a ledge over the step height", wallAt(-150.0f, 20.0f), 0.0f, std::nullopt},
        {"a lower floor in the range", platform(64.0f), 64.0f, end},
        {"a lower floor out of the range", platform(200.0f), 200.0f, std::nullopt},
    };
    REQUIRE(std::hypot(way, 64.0f + 50.0f) < blink().row().range);
    REQUIRE(std::hypot(way, 200.0f + 50.0f) > blink().row().range);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const glm::vec3 spot = kMiddle + kUpward * row.floorZ;
        Scene scene(blink(), spot, skills::arena(row.brushes));
        scene.hurt();
        scene.beliefs = {seen(kEnemy, spot + glm::vec3(300.0f, 0.0f, 0.0f))};
        scene.check(row.point);
        scene.hurt(false);
        scene.check(std::nullopt);
    }
}

// Criterion R26: the direction, for an enemy that is not on an axis and not on the same height.
TEST_CASE("escape with a point: the way is level and leads away from the nearest visible enemy") {
    const float way = blink().row().t2;
    Scene scene(blink(), kMiddle);
    scene.hurt();
    scene.beliefs = {seen(kEnemy, {300.0f, 400.0f, 224.0f}),
                     seen(kSecondEnemy, {900.0f, 0.0f, 24.0f})};
    scene.check(glm::vec3(-0.6f * way, -0.8f * way, 0.0f));
    scene.beliefs = {seen(kEnemy, {900.0f, 0.0f, 24.0f}),
                     seen(kSecondEnemy, {0.0f, -200.0f, 24.0f})};
    scene.check(glm::vec3(0.0f, way, 0.0f));
}

// Criterion R26, and the worry "a bot turns away and never uses Blink or Cord". Before the wait an
// enemy must be visible. In the wait each belief counts, and the nearest one gives the direction.
TEST_CASE("escape: in the wait each known enemy counts and before it a visible one only (table: 2 "
          "skills and 5 sets of beliefs)") {
    requirePair(cord(), BotTrigger::Escape, SkillDelivery::AimAlly);
    const glm::vec3 east{400.0f, 0.0f, 24.0f};
    const glm::vec3 north{0.0f, 300.0f, 24.0f}; // nearer
    enum class Away { None, East, North };
    struct Row {
        std::string name;
        std::vector<Belief> beliefs;
        Away before; // from whom the bot goes away before the wait
        Away inWait;
    };
    const std::vector<Row> rows = {
        {"nobody", {}, Away::None, Away::None},
        {"a seen one", {seen(kEnemy, east)}, Away::East, Away::East},
        {"a heard one", {heard(kEnemy, east)}, Away::None, Away::East},
        {"a remembered one", {remembered(kEnemy, east)}, Away::None, Away::East},
        {"a seen one and a nearer remembered one",
         {seen(kEnemy, east), remembered(kSecondEnemy, north)},
         Away::East,
         Away::North},
    };
    // For Cord: from the enemy in the east it goes to the nearer teammate in the north west. That
    // one is nearer to the enemy in the north than the bot, so from there it goes to the south.
    const glm::vec3 northMate{-200.0f, 200.0f, 24.0f};
    const glm::vec3 southMate{-100.0f, -400.0f, 24.0f};
    for (const Row &row : rows) {
        for (const bool isWaiting : {false, true}) {
            CAPTURE(row.name);
            CAPTURE(isWaiting);
            const Away away = isWaiting ? row.inWait : row.before;
            Scene blinks(blink(), kMiddle);
            Scene cords(cord(), kMiddle);
            cords.putMate(kTeammate, northMate);
            cords.putMate(kSecondTeammate, southMate);
            for (Scene *scene : {&blinks, &cords}) {
                scene->hurt();
                scene->beliefs = row.beliefs;
                scene->isWaiting = isWaiting;
            }
            const float way = blink().row().t2;
            if (away == Away::None) {
                blinks.check(std::nullopt);
                cords.check(std::nullopt);
            } else {
                blinks.check(away == Away::East ? glm::vec3(-way, 0.0f, 0.0f)
                                                : glm::vec3(0.0f, -way, 0.0f));
                cords.check(away == Away::East ? northMate : southMate);
            }
            // The health still counts in the wait.
            blinks.hurt(false);
            cords.hurt(false);
            blinks.check(std::nullopt);
            cords.check(std::nullopt);
        }
    }
}

// Criterion R26, and the worry "a bot travels to a teammate beside the enemy". The enemy is 500
// units in the east.
TEST_CASE("escape with a teammate: the nearest one that is far enough and not nearer to the enemy "
          "(table)") {
    const SkillRow row = cord().row();
    const glm::vec3 enemy{500.0f, 0.0f, 24.0f};
    // On the circle around the enemy through the bot, 300 units from the bot.
    const glm::vec3 asFar{90.0f, std::sqrt(300.0f * 300.0f - 90.0f * 90.0f), 24.0f};
    const float reach = std::sqrt(row.range * row.range - kEyeHeight * kEyeHeight);
    const auto west = [](float distance, float y = 0.0f) { return glm::vec3(-distance, y, 24.0f); };
    struct Row {
        std::string name;
        std::vector<glm::vec3> mates;
        std::string brushes;
        int wanted; // the index in `mates`, or -1
    };
    const std::vector<Row> rows = {
        {"nobody", {}, "", -1},
        {"one far enough", {west(300.0f)}, "", 0},
        {"one just far enough", {west(row.t2 + 0.5f)}, "", 0},
        {"one too near", {west(row.t2 - 0.5f)}, "", -1},
        {"one beside the enemy", {{450.0f, 60.0f, 24.0f}}, "", -1},
        {"one just nearer to the enemy", {asFar + glm::vec3(1.0f, 0.0f, 0.0f)}, "", -1},
        {"one just not nearer to the enemy", {asFar - glm::vec3(1.0f, 0.0f, 0.0f)}, "", 0},
        {"one at the end of the range", {west(reach - 0.5f)}, "", 0},
        {"one out of the range", {west(reach + 0.5f)}, "", -1},
        {"one behind a wall", {west(400.0f)}, wallAt(-200.0f), -1},
        {"the nearer of two", {west(400.0f), west(300.0f, 60.0f)}, "", 1},
        {"the lower slot of two as near", {west(300.0f, 60.0f), west(300.0f, -60.0f)}, "", 0},
        {"the farther one when the nearer is too near",
         {west(row.t2 - 50.0f, 60.0f), west(400.0f)},
         "",
         1},
        {"the farther one when the nearer is beside the enemy",
         {{200.0f, 100.0f, 24.0f}, west(400.0f)},
         "",
         1},
    };
    for (const Row &place : rows) {
        CAPTURE(place.name);
        Scene scene(cord(), kMiddle, skills::arena(place.brushes));
        scene.hurt();
        scene.beliefs = {seen(kEnemy, enemy)};
        const std::array<int, 2> slots{kTeammate, kSecondTeammate};
        for (std::size_t i = 0; i < place.mates.size(); ++i) {
            scene.putMate(slots[i], place.mates[i]);
        }
        const auto wanted =
            place.wanted < 0 ? std::nullopt
                             : std::optional(place.mates[static_cast<std::size_t>(place.wanted)]);
        scene.check(wanted);
        if (wanted) {
            Scene clouded(cord(), kMiddle);
            clouded.hurt();
            clouded.beliefs = scene.beliefs;
            clouded.putMate(kTeammate, *wanted);
            const glm::vec3 half = (kMiddle + *wanted) * 0.5f;
            skills::setAreas(clouded.world(), {roster::areaOf(shroud(), half, kSecondEnemy, 100)});
            clouded.check(std::nullopt);
            skills::setAreas(clouded.world(), {});
            clouded.check(wanted);
            kill(clouded.world(), kTeammate);
            clouded.check(std::nullopt);
        }
    }
}

// Criterion R26: Relay on the way. The bot is in the west and its last waypoint in the east.
TEST_CASE("traverse with a teammate: the nearest one that is far enough on a long way (table)") {
    requirePair(relay(), BotTrigger::Traverse, SkillDelivery::AimAlly);
    const SkillRow row = relay().row();
    const auto east = [](float distance, float y = 0.0f) {
        return kWestSpot + glm::vec3(distance, y, 0.0f);
    };
    const float far = row.t1 + 100.0f;
    // Its straight distance to the last waypoint is that of the bot less `gain`.
    const auto aside = [&](float gain) {
        const float left = far - gain;
        return east(far - left * 0.6f, left * 0.8f);
    };
    struct Row {
        std::string name;
        std::vector<glm::vec3> path;
        std::vector<glm::vec3> mates;
        std::string brushes;
        int wanted;
    };
    const float reach = std::sqrt(row.range * row.range - kEyeHeight * kEyeHeight);
    const std::vector<Row> rows = {
        {"no path", {}, {east(500.0f)}, "", -1},
        {"no teammate", {east(far)}, {}, "", -1},
        {"one on the way", {east(far)}, {east(500.0f)}, "", 0},
        {"a way as long as the threshold", {east(row.t1)}, {east(500.0f)}, "", -1},
        {"a way just over the threshold", {east(row.t1 + 1.0f)}, {east(500.0f)}, "", 0},
        {"a long way with a corner", {east(100.0f, 500.0f), east(500.0f)}, {east(400.0f)}, "", 0},
        {"one that gains just enough", {east(far)}, {aside(row.t2 + 0.5f)}, "", 0},
        {"one that gains too little", {east(far)}, {aside(row.t2 - 0.5f)}, "", -1},
        {"one behind the last waypoint", {east(far)}, {east(far + 100.0f)}, "", 0},
        {"one at the end of the range", {east(1300.0f)}, {east(reach - 0.5f)}, "", 0},
        {"one out of the range", {east(1300.0f)}, {east(reach + 0.5f)}, "", -1},
        {"one behind a wall", {east(far)}, {east(500.0f)}, wallAt(kWestSpot.x + 200.0f), -1},
        {"the nearer of two", {east(far)}, {east(600.0f), east(450.0f, 60.0f)}, "", 1},
        {"the farther one when the nearer gains too little",
         {east(far)},
         {east(100.0f), east(600.0f, 60.0f)},
         "",
         1},
        // Walls beside the bot stop its box at once, and the ray to the teammate passes.
        {"no free waypoint",
         {east(0.0f, 400.0f), east(far, 400.0f)},
         {east(500.0f)},
         movement::box({-1000.0f, 40.0f, 0.0f}, {-300.0f, 56.0f, 200.0f}, "wall"),
         0},
    };
    for (const Row &place : rows) {
        CAPTURE(place.name);
        Scene scene(relay(), kWestSpot, skills::arena(place.brushes));
        scene.path = place.path;
        const std::array<int, 2> slots{kTeammate, kSecondTeammate};
        for (std::size_t i = 0; i < place.mates.size(); ++i) {
            scene.putMate(slots[i], place.mates[i]);
        }
        const auto wanted =
            place.wanted < 0 ? std::nullopt
                             : std::optional(place.mates[static_cast<std::size_t>(place.wanted)]);
        scene.check(wanted);
        // Any belief ends it, also in the wait.
        for (const bool isWaiting : {false, true}) {
            scene.isWaiting = isWaiting;
            scene.beliefs = {heard(kEnemy, {900.0f, 0.0f, 24.0f})};
            scene.check(std::nullopt);
        }
    }
}

// Criterion R26: the rule of the teammate for Relay is the one of Cord, so a cloud and a death
// count.
TEST_CASE("traverse with a teammate: a cloud between and a dead teammate stop it") {
    Scene scene(relay(), kWestSpot);
    scene.path = {kWestSpot + glm::vec3(relay().row().t1 + 100.0f, 0.0f, 0.0f)};
    const glm::vec3 mate = kWestSpot + glm::vec3(500.0f, 0.0f, 0.0f);
    scene.putMate(kTeammate, mate);
    scene.check(mate);
    skills::setAreas(scene.world(),
                     {roster::areaOf(shroud(), (kWestSpot + mate) * 0.5f, kSecondEnemy, 100)});
    scene.check(std::nullopt);
    skills::setAreas(scene.world(), {});
    scene.check(mate);
    kill(scene.world(), kTeammate);
    scene.check(std::nullopt);
}

// Criterion R26: Drift has the same trigger with no aim.
TEST_CASE("traverse with no aim: Drift needs a free way and gives no point") {
    requirePair(drift(), BotTrigger::Traverse, SkillDelivery::Self);
    for (const bool isLong : {true, false}) {
        CAPTURE(isLong);
        Scene scene(drift(), kWestSpot);
        const float length = drift().row().t1 + (isLong ? 1.0f : 0.0f);
        scene.path = {kWestSpot + glm::vec3(length, 0.0f, 0.0f)};
        const std::optional<SkillAim> aim = scene.aim();
        CHECK(aim.has_value() == isLong);
        CHECK_FALSE((aim && aim->point));
    }
}

// Criterion R26: Tar. The bot is west of the zone, whose centre is the origin of the map.
TEST_CASE("zone deny with a strip: the centre of the zone and a wall may stop the way near it only "
          "(table)") {
    requirePair(tar(), BotTrigger::ZoneDeny, SkillDelivery::Line);
    const SkillRow row = tar().row();
    // The near face of a wall `before` units west of the centre.
    const auto wall = [](float before, float height = 200.0f) {
        return movement::box({-before, -60.0f, 0.0f}, {-before + 8.0f, 60.0f, height}, "wall");
    };
    struct Row {
        std::string name;
        float distance; // of the bot
        int holder;
        std::string brushes;
        bool isTrue;
    };
    const float limit = std::sqrt(row.t1 * row.t1 - 24.0f * 24.0f);
    const std::vector<Row> rows = {
        {"the enemy holds it", 400.0f, rounds::kTeamB, "", true},
        {"the own team holds it", 400.0f, rounds::kTeamA, "", false},
        {"nobody holds it", 400.0f, kNone, "", false},
        {"just inside the threshold", limit - 0.5f, rounds::kTeamB, "", true},
        {"just outside the threshold", limit + 0.5f, rounds::kTeamB, "", false},
        {"a wall far from the centre", 400.0f, rounds::kTeamB, wall(300.0f), false},
        {"a wall just too far from the centre", 400.0f, rounds::kTeamB, wall(row.radius + 1.0f),
         false},
        {"a wall near enough to the centre", 400.0f, rounds::kTeamB, wall(row.radius - 1.0f), true},
        // The ray is at the height of the origin, where the strip is, and not at the eye.
        {"a low wall that the eye looks over", 400.0f, rounds::kTeamB, wall(300.0f, 30.0f), false},
        {"a ledge under the origin", 400.0f, rounds::kTeamB, wall(300.0f, 16.0f), true},
    };
    for (const Row &place : rows) {
        CAPTURE(place.name);
        const std::string spawns = movement::spawn({-1000.0f, 200.0f, 24.0f}, 0.0f, 0) +
                                   movement::spawn({-1000.0f, 100.0f, 24.0f}, 0.0f, 0) +
                                   movement::spawn({-1000.0f, -100.0f, 24.0f}, 0.0f, 0) +
                                   movement::spawn({1000.0f, 200.0f, 24.0f}, 180.0f, 1) +
                                   movement::spawn({1000.0f, 100.0f, 24.0f}, 180.0f, 1) +
                                   movement::spawn({1000.0f, -100.0f, 24.0f}, 180.0f, 1);
        Scene scene(
            tar(), {-place.distance, 0.0f, 24.0f},
            nav::roomMap(decide::kFieldMins, decide::kFieldMaxs, place.brushes,
                         spawns + movement::entity("zone", "",
                                                   movement::box(decide::kZoneMins,
                                                                 decide::kZoneMaxs, "zone"))));
        skills::editState(scene.world(), [&place](WorldState &state) {
            state.zoneHolder = static_cast<std::uint8_t>(place.holder);
        });
        scene.check(place.isTrue ? std::optional(decide::kZoneCentre) : std::nullopt);
    }
}

// Criterion R26. Drag has another delivery and counts each enemy that the bot knows, as before.
TEST_CASE("enemy group with a cone: only enemies in view count (table: 6 groups)") {
    requirePair(reel(), BotTrigger::EnemyGroup, SkillDelivery::Cone);
    REQUIRE(roster::drag().row().botTrigger == BotTrigger::EnemyGroup);
    REQUIRE(reel().row().t1 == 2.0f);
    const float gap = reel().row().t2;
    const glm::vec3 one{300.0f, 0.0f, 24.0f};
    const glm::vec3 near{300.0f, gap - 0.5f, 24.0f};
    const glm::vec3 off{300.0f, gap + 0.5f, 24.0f};
    struct Row {
        std::string name;
        std::vector<Belief> beliefs;
        bool isForReel;
        bool isForDrag;
    };
    const std::vector<Row> rows = {
        {"one", {seen(kEnemy, one)}, false, false},
        {"two in view", {seen(kEnemy, one), seen(kSecondEnemy, near)}, true, true},
        {"two in view too far apart", {seen(kEnemy, one), seen(kSecondEnemy, off)}, false, false},
        {"two heard", {heard(kEnemy, one), heard(kSecondEnemy, near)}, false, true},
        {"two remembered", {remembered(kEnemy, one), remembered(kSecondEnemy, near)}, false, true},
        {"one in view and one heard", {seen(kEnemy, one), heard(kSecondEnemy, near)}, false, true},
    };
    REQUIRE(roster::drag().row().t1 == reel().row().t1);
    REQUIRE(roster::drag().row().t2 >= gap);
    for (const Row &place : rows) {
        CAPTURE(place.name);
        const glm::vec3 middle = (one + near) * 0.5f;
        Scene reels(reel(), kMiddle);
        reels.beliefs = place.beliefs;
        reels.check(place.isForReel ? std::optional(middle) : std::nullopt);
        if (place.name != "two in view too far apart") { // the radius of Drag is its own
            Scene drags(roster::drag(), kMiddle);
            drags.beliefs = place.beliefs;
            drags.check(place.isForDrag ? std::optional(floorUnder(middle)) : std::nullopt);
        }
    }
    // A heard enemy does not move the middle of the group in view.
    Scene scene(reel(), kMiddle);
    scene.beliefs = {seen(kEnemy, one), seen(kSecondEnemy, near),
                     heard(kThirdEnemy, one + glm::vec3(50.0f, 50.0f, 0.0f))};
    scene.check((one + near) * 0.5f);
}

// Criterion R26 (change 4 of the design).
TEST_CASE("escape with back: an enemy beyond the range counts and the wait changes nothing (table: "
          "5 rows)") {
    requirePair(flicker(), BotTrigger::Escape, SkillDelivery::Back);
    const float range = flicker().row().range;
    const glm::vec3 far = kWestSpot + glm::vec3(range + 500.0f, 0.0f, 0.0f);
    const glm::vec3 near = kWestSpot + glm::vec3(range - 100.0f, 0.0f, 0.0f);
    for (const bool isWaiting : {false, true}) {
        CAPTURE(isWaiting);
        Scene scene(flicker(), kWestSpot);
        scene.isWaiting = isWaiting;
        scene.hurt();
        scene.beliefs = {seen(kEnemy, far)};
        scene.check(far); // the bot faces the enemy
        scene.beliefs = {seen(kEnemy, near)};
        scene.check(near);
        scene.beliefs = {heard(kEnemy, near)};
        scene.check(std::nullopt);
        scene.beliefs = {remembered(kEnemy, near), seen(kSecondEnemy, far)};
        scene.check(far);
        scene.hurt(false);
        scene.check(std::nullopt);
    }
}
