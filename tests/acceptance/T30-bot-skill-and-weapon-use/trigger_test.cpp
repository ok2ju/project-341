#include "botskills.h"

#include <doctest/doctest.h>

#include "bots/perception.h"
#include "bots/skill_use.h"
#include "sim/skill.h"
#include "sim/world.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace botskills;

namespace {

constexpr float kPointError = 0.1f; // units, also for a point on the floor

// The room of T28: X and Y -1024 to 1024, floor at Z 0. The user stands far to the west. The
// enemies of the state stand where `skills::stage` puts them, and never where the bot believes
// them to be: a trigger reads the beliefs.
constexpr glm::vec3 kUser{-900.0f, 0.0f, 24.0f};
constexpr float kEye = kEyeHeight;

glm::vec3 east(float distance, float y = 0.0f) { return kUser + glm::vec3(distance, y, 0.0f); }

struct Scene {
    skills::SkillWorld skillWorld;
    std::vector<Belief> beliefs;
    std::optional<glm::vec3> newFight;

    explicit Scene(std::uint8_t character, MapData map = skills::arena())
        : skillWorld(skills::skillConfig(character), std::move(map)) {
        players::placeOnGround(world(), kBot, kUser);
        // The teammates stand in reach with full health.
        players::placeOnGround(world(), kMate, east(100.0f, 200.0f));
        players::placeOnGround(world(), kMate2, east(100.0f, -200.0f));
    }

    World &world() { return skillWorld.world; }

    void believe(int slot, glm::vec3 position, BeliefSource source = BeliefSource::Seen,
                 int age = 0) {
        REQUIRE(playerOf(world(), slot).origin != position);
        beliefs.push_back({.slot = static_cast<std::uint8_t>(slot),
                           .source = source,
                           .age = age,
                           .position = position});
    }

    std::optional<SkillAim> aim(const SkillRow &row) {
        return skillAim(world(), kBot, row, {.beliefs = beliefs, .newFight = newFight});
    }
};

std::string text(const std::optional<SkillAim> &aim) {
    if (!aim) {
        return "no use";
    }
    return aim->point ? "aim at " + movement::vec(*aim->point) : "use with no aim";
}

void checkNoUse(Scene &scene, const SkillRow &row) { CHECK(text(scene.aim(row)) == "no use"); }

void checkPoint(Scene &scene, const SkillRow &row, glm::vec3 wanted) {
    const std::optional<SkillAim> aim = scene.aim(row);
    const std::string actual = text(aim);
    const std::string expected = movement::vec(wanted);
    CAPTURE(actual);
    CAPTURE(expected);
    REQUIRE(aim.has_value());
    REQUIRE(aim->point.has_value());
    CHECK(glm::distance(*aim->point, wanted) <= kPointError);
}

void checkNoAimUse(Scene &scene, const SkillRow &row) {
    CHECK(text(scene.aim(row)) == "use with no aim");
}

// What a belief is about: only a visible enemy is `Seen` with the age 0.
struct Sense {
    std::string name;
    BeliefSource source;
    int age;
};
const std::vector<Sense> kNotVisible{{"seen one call ago", BeliefSource::Seen, 1},
                                     {"heard now", BeliefSource::Heard, 0}};

} // namespace

// Criterion A4 (PLAN 9: "A skill that no trigger describes does not ship").
TEST_CASE("trigger: every skill row has a trigger and a threshold") {
    REQUIRE_FALSE(skillTable().empty());
    for (std::size_t id = 0; id < skillTable().size(); ++id) {
        CAPTURE(id);
        const SkillRow &row = skillTable()[id];
        const bool hasTrigger = row.botTrigger != BotTrigger::None;
        CHECK(hasTrigger);
        CHECK(row.t1 > 0.0f);
        CHECK(row.t2 >= 0.0f);
    }
}

// Criterion A1, Engage: Dash and Float.
TEST_CASE("trigger: engage needs a visible enemy from t1 to t2 units away (table: 2 skills)") {
    for (const Skill &skill : {skills::dash(), skills::floatSkill()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        REQUIRE(row.botTrigger == BotTrigger::Engage);
        REQUIRE(row.t1 > 1.0f);
        REQUIRE(row.t2 > row.t1 + 2.0f);
        const float middle = std::floor((row.t1 + row.t2) * 0.5f);
        struct Distance {
            std::string name;
            float units;
            bool isUse;
        };
        for (const Distance &distance :
             {Distance{"under t1", row.t1 - 1.0f, false}, Distance{"t1", row.t1, true},
              Distance{"between", middle, true}, Distance{"t2", row.t2, true},
              Distance{"above t2", row.t2 + 1.0f, false}}) {
            CAPTURE(distance.name);
            Scene scene(skill.character);
            scene.believe(kEnemy, east(distance.units));
            CHECK(scene.aim(row).has_value() == distance.isUse);
        }
        for (const Sense &sense : kNotVisible) {
            CAPTURE(sense.name);
            Scene scene(skill.character);
            scene.believe(kEnemy, east(middle), sense.source, sense.age);
            checkNoUse(scene, row);
        }
        Scene empty(skill.character);
        checkNoUse(empty, row);
    }
}

// Criterion A1, "The nearest one counts" and "On a tie the lowest slot counts".
TEST_CASE("trigger: engage aims at the believed origin of the nearest visible enemy") {
    const SkillRow row = skills::dash().row();
    const float nearUnits = row.t1 + 50.0f;
    const float farUnits = row.t1 + 150.0f;
    REQUIRE(farUnits <= row.t2);
    {
        Scene scene(skills::bolt());
        scene.believe(kEnemy, east(farUnits));
        scene.believe(kEnemy2, east(nearUnits));
        checkPoint(scene, row, east(nearUnits));
    }
    {
        Scene scene(skills::bolt());
        scene.believe(kEnemy, east(nearUnits));
        scene.believe(kEnemy2, east(farUnits));
        checkPoint(scene, row, east(nearUnits));
    }
    {
        // A nearer enemy that is only remembered does not count.
        Scene scene(skills::bolt());
        scene.believe(kEnemy, east(nearUnits), BeliefSource::Seen, 1);
        scene.believe(kEnemy2, east(farUnits));
        checkPoint(scene, row, east(farUnits));
    }
    {
        Scene scene(skills::bolt());
        scene.believe(kEnemy, east(nearUnits, 100.0f));
        scene.believe(kEnemy2, east(nearUnits, -100.0f));
        checkPoint(scene, row, east(nearUnits, 100.0f));
    }
}

// Criterion A1, EnemyGroup: Slow field. Every belief counts, also a heard or a remembered one
// (night choice 2). The enemies stand on a line along Y with its middle in front of the user.
TEST_CASE("trigger: enemy_group needs t1 beliefs within t2 units of one of them") {
    const Skill skill = skills::slowField();
    const SkillRow row = skill.row();
    REQUIRE(row.botTrigger == BotTrigger::EnemyGroup);
    const int least = static_cast<int>(row.t1);
    REQUIRE(least >= 2);
    REQUIRE(least <= kTeamSize);
    constexpr float kAhead = 400.0f;

    // `count` beliefs: the first on one end, all others on the other end, `gap` units away.
    const auto group = [&](Scene &scene, int count, float gap, const Sense &sense) {
        for (int i = 0; i < count; ++i) {
            const float y = i == 0 ? gap * 0.5f : -gap * 0.5f;
            scene.believe(kEnemy + i, east(kAhead, y), sense.source, sense.age);
        }
    };
    const Sense visible{"visible", BeliefSource::Seen, 0};
    {
        Scene scene(skill.character);
        group(scene, least, row.t2, visible);
        CHECK(scene.aim(row).has_value());
    }
    for (const Sense &sense : kNotVisible) {
        CAPTURE(sense.name);
        Scene scene(skill.character);
        group(scene, least, row.t2, sense);
        CHECK(scene.aim(row).has_value());
    }
    {
        INFO("one belief too few");
        Scene scene(skill.character);
        group(scene, least - 1, 10.0f, visible);
        checkNoUse(scene, row);
    }
    {
        INFO("the gap is above t2");
        Scene scene(skill.character);
        group(scene, least, row.t2 + 1.0f, visible);
        checkNoUse(scene, row);
    }
}

// Criterion A1, "the mean of that group. The largest group counts". The row is a copy with the
// smallest group of two.
TEST_CASE("trigger: enemy_group aims at the middle of the largest group") {
    SkillRow row = skills::slowField().row();
    row.t1 = 2.0f;
    constexpr int kEnemy3 = 7;
    constexpr int kEnemy4 = 8;
    constexpr int kEnemy5 = 9;
    const float gap = std::floor(row.t2 * 0.5f);
    const float floorZ = kPlayerMins.z; // relative to an origin on the floor
    const auto onFloor = [floorZ](glm::vec3 origin) {
        return origin + glm::vec3(0.0f, 0.0f, floorZ);
    };
    {
        INFO("the enemy in the middle has both others in reach and the outer ones do not");
        Scene scene(skills::bolt());
        scene.believe(kEnemy, east(400.0f, -row.t2));
        scene.believe(kEnemy2, east(400.0f, 0.0f));
        scene.believe(kEnemy3, east(430.0f, row.t2));
        // The third one is farther than t2 from the middle one.
        checkPoint(scene, row, onFloor(east(400.0f, -row.t2 * 0.5f)));
        scene.beliefs.back().position = east(400.0f, row.t2);
        checkPoint(scene, row, onFloor(east(400.0f, 0.0f)));
    }
    {
        INFO("a pair with the lower slots and a group of three");
        Scene scene(skills::bolt());
        scene.believe(kEnemy, east(300.0f, -600.0f));
        scene.believe(kEnemy2, east(300.0f, -600.0f - gap));
        scene.believe(kEnemy3, east(300.0f, 300.0f));
        scene.believe(kEnemy4, east(300.0f, 300.0f + gap));
        scene.believe(kEnemy5, east(330.0f, 300.0f));
        checkPoint(scene, row, onFloor(east(310.0f, 300.0f + (gap / 3.0f))));
    }
    {
        INFO("two pairs");
        Scene scene(skills::bolt());
        scene.believe(kEnemy, east(300.0f, 400.0f));
        scene.believe(kEnemy2, east(300.0f, 400.0f + gap));
        scene.believe(kEnemy3, east(300.0f, -400.0f));
        scene.believe(kEnemy4, east(300.0f, -400.0f - gap));
        checkPoint(scene, row, onFloor(east(300.0f, 400.0f + (gap * 0.5f))));
    }
}

// Criterion A1, CoverRetreat: Shove. Criterion R1: a cone goes halfway to the enemy.
TEST_CASE("trigger: cover_retreat needs health under t1 and a visible enemy within t2 units") {
    const Skill skill = skills::shove();
    const SkillRow row = skill.row();
    REQUIRE(row.botTrigger == BotTrigger::CoverRetreat);
    struct Row {
        std::string name;
        float health;
        float distance;
        bool isUse;
    };
    for (const Row &test :
         {Row{"at both limits", row.t1 - 1.0f, row.t2, true}, Row{"close", 1.0f, 64.0f, true},
          Row{"health at t1", row.t1, row.t2, false},
          Row{"above t2", row.t1 - 1.0f, row.t2 + 1.0f, false}}) {
        CAPTURE(test.name);
        Scene scene(skill.character);
        setHealth(scene.world(), kBot, test.health);
        scene.believe(kEnemy, east(test.distance));
        if (test.isUse) {
            checkPoint(scene, row, east(test.distance * 0.5f));
        } else {
            checkNoUse(scene, row);
        }
    }
    for (const Sense &sense : kNotVisible) {
        CAPTURE(sense.name);
        Scene scene(skill.character);
        setHealth(scene.world(), kBot, row.t1 - 1.0f);
        scene.believe(kEnemy, east(100.0f), sense.source, sense.age);
        checkNoUse(scene, row);
    }
    {
        INFO("the nearest of two");
        Scene scene(skill.character);
        setHealth(scene.world(), kBot, row.t1 - 1.0f);
        scene.believe(kEnemy, east(200.0f, 100.0f));
        scene.believe(kEnemy2, east(100.0f, -50.0f));
        checkPoint(scene, row, east(50.0f, -25.0f));
    }
}

// Criterion A1, AllyLow: Mend. Criterion R1: `aim_ally` goes to the teammate of the trigger.
TEST_CASE("trigger: ally_low needs a hurt living teammate in reach and in sight") {
    const Skill skill = skills::mend();
    const SkillRow row = skill.row();
    REQUIRE(row.botTrigger == BotTrigger::AllyLow);
    const float hurt = row.t1 - 1.0f;
    // The distance runs from the eye, which is `kEye` above the origins.
    const float reach = std::sqrt((row.t2 * row.t2) - (kEye * kEye));
    {
        INFO("in reach");
        Scene scene(skill.character);
        players::placeOnGround(scene.world(), kMate, east(reach - 0.1f));
        setHealth(scene.world(), kMate, hurt);
        checkPoint(scene, row, playerOf(scene.world(), kMate).origin);
    }
    {
        INFO("out of reach of the eye and in reach of the origin");
        Scene scene(skill.character);
        players::placeOnGround(scene.world(), kMate, east(reach + 0.1f));
        REQUIRE(senses::distanceBetween(scene.world(), kBot, kMate) < row.t2);
        setHealth(scene.world(), kMate, hurt);
        SkillRow noRange = row;
        noRange.range = 0.0f; // `t2` alone decides
        checkNoUse(scene, noRange);
    }
    {
        INFO("behind the user");
        Scene scene(skill.character);
        senses::look(scene.world(), kBot, decide::kWest);
        setHealth(scene.world(), kMate, hurt);
        checkPoint(scene, row, playerOf(scene.world(), kMate).origin);
    }
    {
        INFO("health at t1");
        Scene scene(skill.character);
        setHealth(scene.world(), kMate, row.t1);
        setHealth(scene.world(), kMate2, row.t1);
        checkNoUse(scene, row);
    }
    {
        INFO("dead");
        Scene scene(skill.character);
        setHealth(scene.world(), kMate, hurt);
        players::kill(scene.world(), kMate);
        checkNoUse(scene, row);
    }
    {
        INFO("the user and an enemy are hurt");
        Scene scene(skill.character);
        setHealth(scene.world(), kBot, hurt);
        players::placeOnGround(scene.world(), kEnemy, east(150.0f));
        setHealth(scene.world(), kEnemy, hurt);
        checkNoUse(scene, row);
    }
    {
        INFO("a user of team B, with a hurt teammate and a player of team A that is hurt more");
        Scene scene(skill.character);
        players::placeOnGround(scene.world(), kEnemy, east(0.0f, 300.0f));
        players::placeOnGround(scene.world(), kEnemy2, east(150.0f, 300.0f));
        setHealth(scene.world(), kEnemy2, hurt);
        setHealth(scene.world(), kMate, hurt - 1.0f);
        const std::optional<SkillAim> aim =
            skillAim(scene.world(), kEnemy, row, {.beliefs = {}, .newFight = std::nullopt});
        CHECK(text(aim) == "aim at " + movement::vec(playerOf(scene.world(), kEnemy2).origin));
    }
}

// Criterion A1, "in line of sight": the ray goes from the eye of the user to the origin of the
// teammate. A low wall stops the ray only when it stands near the teammate.
TEST_CASE("trigger: ally_low needs a clear ray from the eye to the origin (table: 3 rows)") {
    struct Row {
        std::string name;
        MapData map;
        bool isUse;
    };
    const SkillRow row = skills::mend().row();
    const std::vector<Row> rows{
        {"a high wall", skills::wallArena(), false},
        {"a low wall near the user", skills::lowWallArena(skills::kLowWallNearUser), true},
        {"a low wall near the teammate", skills::lowWallArena(skills::kLowWallNearTarget), false},
    };
    for (const Row &test : rows) {
        CAPTURE(test.name);
        Scene scene(skills::mast(), test.map);
        players::placeOnGround(scene.world(), kBot, skills::kUserSpot);
        players::placeOnGround(scene.world(), kMate, skills::kTeammateSpot);
        setHealth(scene.world(), kMate, row.t1 - 1.0f);
        CHECK(scene.aim(row).has_value() == test.isUse);
    }
}

// Criterion A1, night choice 6, and the tie.
TEST_CASE("trigger: ally_low takes the teammate with the lowest health (table: 3 rows)") {
    const SkillRow row = skills::mend().row();
    REQUIRE(row.t1 > 3.0f);
    struct Row {
        std::string name;
        float health;  // of kMate, 224 units away
        float health2; // of kMate2, 361 units away
        int wanted;
    };
    for (const Row &test : {Row{"the farther one is lower", row.t1 - 1.0f, row.t1 - 2.0f, kMate2},
                            Row{"the nearer one is lower", row.t1 - 2.0f, row.t1 - 1.0f, kMate},
                            Row{"equal", row.t1 - 1.0f, row.t1 - 1.0f, kMate}}) {
        CAPTURE(test.name);
        Scene scene(skills::mast());
        players::placeOnGround(scene.world(), kMate2, east(300.0f, -200.0f));
        setHealth(scene.world(), kMate, test.health);
        setHealth(scene.world(), kMate2, test.health2);
        checkPoint(scene, row, playerOf(scene.world(), test.wanted).origin);
    }
}

// Criterion A1, FightStart: Guard. It reads `newFight` and no belief.
TEST_CASE("trigger: fight_start needs a new fight within t1 units") {
    const Skill skill = skills::guard();
    const SkillRow row = skill.row();
    REQUIRE(row.botTrigger == BotTrigger::FightStart);
    Scene scene(skill.character);
    scene.newFight = east(row.t1);
    checkNoAimUse(scene, row);
    scene.newFight = east(row.t1 + 1.0f);
    checkNoUse(scene, row);
    scene.newFight.reset();
    scene.believe(kEnemy, east(row.t1 * 0.5f));
    checkNoUse(scene, row);
}

// The situation makes every trigger true. A row with no trigger gives nothing, and a row with the
// delivery `Self` needs no aim, whatever its trigger is (criterion R1).
TEST_CASE("trigger: None gives no use and the delivery self gives no aim point") {
    for (const Skill &skill : skills::allSkills()) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        Scene scene(skill.character);
        const float distance = skill.name == "Dash" || skill.name == "Float" ? row.t1 : 100.0f;
        scene.believe(kEnemy, east(distance));
        scene.believe(kEnemy2, east(distance, 20.0f));
        scene.believe(kEnemy2 + 1, east(distance, 40.0f));
        scene.newFight = east(distance);
        setHealth(scene.world(), kBot, 1.0f);
        setHealth(scene.world(), kMate, 1.0f);
        const std::optional<SkillAim> aim = scene.aim(row);
        REQUIRE(aim.has_value());
        CHECK(aim->point.has_value() == (row.delivery != SkillDelivery::Self));

        SkillRow onSelf = row;
        onSelf.delivery = SkillDelivery::Self;
        checkNoAimUse(scene, onSelf);

        SkillRow without = row;
        without.botTrigger = BotTrigger::None;
        checkNoUse(scene, without);
    }
}

// Criterion R1, decision 135: the point of `aim_point` lies on the floor under the group.
TEST_CASE("aim: aim_point goes to the floor under the group (table: 4 rows)") {
    constexpr float kBlockTop = 64.0f;
    constexpr glm::vec3 kBlockMins{-500.0f, -200.0f, 0.0f};
    constexpr glm::vec3 kBlockMaxs{-300.0f, 200.0f, kBlockTop};
    const SkillRow row = skills::slowField().row();
    REQUIRE(row.t2 >= 200.0f);
    struct Row {
        std::string name;
        float z1, z2;  // the origins of the two enemies
        bool hasBlock; // under the middle of the group
        float floorZ;  // under the middle of the group
    };
    const float rest = decide::kFloorOriginZ;
    for (const Row &test :
         {Row{"on the floor", rest, rest, false, 0.0f},
          Row{"one in the air", rest, rest + 120.0f, false, 0.0f},
          Row{"both in the air", rest + 90.0f, rest + 120.0f, false, 0.0f},
          Row{"on a block", kBlockTop + rest, kBlockTop + rest, true, kBlockTop}}) {
        CAPTURE(test.name);
        Scene scene(skills::bolt(),
                    skills::arena(test.hasBlock ? movement::box(kBlockMins, kBlockMaxs) : ""));
        for (int i = 0; i < static_cast<int>(row.t1); ++i) {
            const bool isFirst = i == 0;
            scene.believe(kEnemy + i,
                          {-400.0f, isFirst ? 80.0f : -80.0f, isFirst ? test.z1 : test.z2});
        }
        const std::optional<SkillAim> aim = scene.aim(row);
        const std::string actual = text(aim);
        CAPTURE(actual);
        REQUIRE(aim.has_value());
        REQUIRE(aim->point.has_value());
        CHECK(std::abs(aim->point->x + 400.0f) <= kPointError);
        CHECK(std::abs(aim->point->z - test.floorZ) <= kPointError);
    }
}

// Criterion R1: "When `range` is above 0 and the distance from the eye to `point` is above `range`,
// the result is empty". Each row is a copy with another range, one unit around the distance. The
// range counts from the eye, so a test from the origin of the user fails too.
TEST_CASE("aim: a point beyond the range of the row gives no use (table: 4 skills)") {
    for (const Skill &skill :
         {skills::dash(), skills::slowField(), skills::shove(), skills::mend()}) {
        CAPTURE(skill.name);
        SkillRow row = skill.row();
        row.range = 0.0f; // no limit
        Scene scene(skill.character);
        // Near, so that the height of the eye counts for more than one unit.
        const float distance = skill.name == "Dash" ? row.t1 : 100.0f;
        for (int i = 0; i < kTeamSize; ++i) {
            scene.believe(kEnemy + i, east(distance, static_cast<float>(i)));
        }
        setHealth(scene.world(), kBot, 1.0f);
        players::placeOnGround(scene.world(), kMate, east(100.0f));
        setHealth(scene.world(), kMate, 1.0f);
        const std::optional<SkillAim> aim = scene.aim(row);
        REQUIRE(aim.has_value());
        REQUIRE(aim->point.has_value());
        const float length = glm::distance(shots::eyeOf(scene.world(), kBot), *aim->point);
        REQUIRE(length > glm::distance(kUser, *aim->point) + 1.0f);

        row.range = length + 1.0f;
        CHECK(scene.aim(row).has_value());
        row.range = length - 1.0f;
        checkNoUse(scene, row);
    }
}
