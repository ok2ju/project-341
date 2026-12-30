#include <doctest/doctest.h>

#include "bots/gunner.h"
#include "bots/perception.h"
#include "bots/skill_use.h"
#include "core/pcg32.h"
#include "sim/skill.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/world.h"

#include "acceptance/T30-bot-skill-and-weapon-use/botskills.h"
#include "acceptance/T32-characters-3-to-6/roster.h"
#include "acceptance/T34-characters-7-to-12/newcomers.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace botskills;

// The rules of `skillAim` and `SkillUser` that no acceptance test of T30, T32 and T34 covers.

namespace {

constexpr glm::vec3 kUser{-900.0f, 0.0f, 24.0f}; // far to the west in the room of T28
constexpr float kAway = 180.0f;                  // the view away from everything in the east

glm::vec3 east(float distance, float y = 0.0f) { return kUser + glm::vec3(distance, y, 0.0f); }

// Every player of team A has the character.
struct Scene : skills::SkillWorld {
    explicit Scene(MapData newMap = skills::arena(), std::uint8_t character = skills::bolt())
        : SkillWorld(skills::skillConfig(character), std::move(newMap)) {
        players::placeOnGround(world, kBot, kUser);
        senses::look(world, kBot, kAway, 0.0f);
    }
};

Belief beliefAt(int slot, glm::vec3 position, BeliefSource source) {
    return {
        .slot = static_cast<std::uint8_t>(slot), .source = source, .age = 0, .position = position};
}

// Two enemies, 160 units apart, with `middle` between them.
std::vector<Belief> pairAround(glm::vec3 middle, BeliefSource source) {
    constexpr glm::vec3 kSide{0.0f, 80.0f, 0.0f};
    return {beliefAt(kEnemy, middle + kSide, source), beliefAt(kEnemy2, middle - kSide, source)};
}

DifficultyRow sureRow(float turnSpeed) {
    DifficultyRow row = difficultyRow(kMaxDifficulty);
    row.skillUse = 1.0f;
    row.turnSpeed = turnSpeed;
    return row;
}

constexpr float kNoTurn = 0.0f;
constexpr float kAnyTurn = 1'000'000.0f; // degrees per second, every view is one call away

} // namespace

// Decision 547. The ray of the skill stops at the first wall. An area that starts further than its
// radius from the group misses it.
TEST_CASE("skill use: aim_point needs a way to the floor under the group (table: 3 rows)") {
    constexpr float kDistance = 700.0f;
    constexpr float kMargin = 40.0f;
    const SkillRow row = skills::slowField().row();
    struct Row {
        std::string name;
        std::optional<float> wallToGroup; // units from the near face of the wall to the group
        bool isUse;
    };
    for (const Row &test : {Row{"no wall", std::nullopt, true},
                            Row{"a wall near the group", row.radius - kMargin, true},
                            Row{"a wall far from the group", row.radius + kMargin, false}}) {
        CAPTURE(test.name);
        std::string wall;
        if (test.wallToGroup) {
            const float x = east(kDistance).x - *test.wallToGroup;
            wall = movement::box({x, -64.0f, 0.0f}, {x + 16.0f, 64.0f, 128.0f});
        }
        const Scene scene(skills::arena(wall));
        const std::vector<Belief> beliefs = pairAround(east(kDistance), BeliefSource::Heard);
        const auto aim = skillAim(scene.world, kBot, row, {.beliefs = beliefs, .newFight = {}});
        CHECK(aim.has_value() == test.isUse);
    }
}

// Decision 532.
TEST_CASE("skill use: engage takes the enemy in its range beside a nearer one") {
    constexpr float kMargin = 50.0f;
    const SkillRow row = skills::dash().row();
    REQUIRE(row.t1 + kMargin <= row.t2);
    const Scene scene;
    const glm::vec3 wanted = east(row.t1 + kMargin);
    const std::vector<Belief> beliefs{
        beliefAt(kEnemy, east(row.t1 - kMargin), BeliefSource::Seen),
        beliefAt(kEnemy2, wanted, BeliefSource::Seen),
    };
    const auto aim = skillAim(scene.world, kBot, row, {.beliefs = beliefs, .newFight = {}});
    REQUIRE(aim.has_value());
    REQUIRE(aim->point.has_value());
    CHECK(*aim->point == wanted);
}

// Decision 546. Dash has the view, and the time of Slow field runs too.
TEST_CASE("skill use: the time of a second waiting skill runs while the first has the view") {
    const Scene scene;
    const SkillRow dash = skills::dash().row();
    const std::vector<Belief> beliefs =
        pairAround(east((dash.t1 + dash.t2) * 0.5f), BeliefSource::Seen);
    const SkillSituation situation{.beliefs = beliefs, .newFight = {}};
    Pcg32 rng{};
    const auto call = [&](SkillUser &user, float turnSpeed, bool isDecision) {
        return user.update(scene.world, kBot, sureRow(turnSpeed), situation, isDecision, rng)
            .buttons;
    };
    SkillUser user;
    REQUIRE(call(user, kNoTurn, true) == 0);
    SkillUser quick = user; // both skills wait: with a fast turn they come one after the other
    CHECK(call(quick, kAnyTurn, false) == kButtonSkillMovement);
    CHECK((call(quick, kAnyTurn, false) & kButtonSkillControl) != 0);

    for (int calls = 1; calls < kSkillAimTicks; ++calls) {
        REQUIRE(call(user, kNoTurn, false) == 0);
    }
    CHECK(call(user, kAnyTurn, false) == 0);
}

// `viewToPoint` keeps the view for a point this near. The skill would go along that view.
TEST_CASE("skill use: a bot in the middle of a group aims at the floor under itself") {
    const Scene scene;
    const std::vector<Belief> beliefs = pairAround(kUser, BeliefSource::Heard);
    Pcg32 rng{};
    SkillUser user;
    const SkillCommand command = user.update(scene.world, kBot, sureRow(kAnyTurn),
                                             {.beliefs = beliefs, .newFight = {}}, true, rng);
    CHECK(command.buttons == kButtonSkillControl);
    REQUIRE(command.view.has_value());
    CHECK(command.view->pitch == -kMaxPitch);
}

TEST_CASE("skill use: a bot aims straight up at a hurt teammate right above it") {
    constexpr float kHeight = 100.0f; // units between the origins, more than the eye
    const SkillRow mend = skills::mend().row();
    REQUIRE(kHeight <= mend.t2);
    Scene scene(skills::arena(), skills::mast());
    shots::editPlayer(scene.world, kMate, [](PlayerState &player) {
        player.origin = kUser + glm::vec3(0.0f, 0.0f, kHeight);
    });
    setHealth(scene.world, kMate, mend.t1 - 1.0f);
    Pcg32 rng{};
    SkillUser user;
    const SkillCommand command = user.update(scene.world, kBot, sureRow(kAnyTurn), {}, true, rng);
    CHECK(command.buttons == kButtonSkillProtect);
    REQUIRE(command.view.has_value());
    CHECK(command.view->pitch == kMaxPitch);
}

// T32, "Bots": a skill around the bot needs no aim, so the bot does not turn to its target first.
TEST_CASE("skill use: a skill around the bot has no aim point (table: 2 skills)") {
    constexpr float kNear = 100.0f; // units
    for (const Skill &skill : {roster::rally(), roster::blast()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        REQUIRE(row.delivery == SkillDelivery::AroundSelf);
        Scene scene(skills::arena(), skill.character);
        const bool isForMate = row.botTrigger == BotTrigger::AllyLow;
        const int hurt = isForMate ? kMate : kBot;
        players::placeOnGround(scene.world, kMate, east(kNear));
        setHealth(scene.world, hurt, row.t1 - 1.0f);
        const std::vector<Belief> beliefs{beliefAt(kEnemy, east(kNear), BeliefSource::Seen)};
        const auto aim = skillAim(scene.world, kBot, row, {.beliefs = beliefs, .newFight = {}});
        REQUIRE(aim.has_value());
        CHECK_FALSE(aim->point.has_value());
    }
}

// T34, "Bots": the same for a skill along the movement. The bot looks away from its target.
TEST_CASE("skill use: a skill along the movement has no aim point") {
    const SkillRow row = newcomers::slip().row();
    REQUIRE(row.delivery == SkillDelivery::Move);
    REQUIRE(row.botTrigger == BotTrigger::Engage);
    const Scene scene(skills::arena(), newcomers::slip().character);
    const std::vector<Belief> beliefs{
        beliefAt(kEnemy, east((row.t1 + row.t2) * 0.5f), BeliefSource::Seen)};
    const auto aim = skillAim(scene.world, kBot, row, {.beliefs = beliefs, .newFight = {}});
    REQUIRE(aim.has_value());
    CHECK_FALSE(aim->point.has_value());
}

// Decision 564, change 1. The wait counts each known enemy, but only a visible one starts it. The
// acceptance test sets `isWaiting` itself, so it does not see when `SkillUser` sets it.
TEST_CASE("skill use: only a visible enemy starts an escape that turns away (table: 2 skills)") {
    constexpr float kMargin = 50.0f;
    for (const Skill &skill : {newcomers::blink(), newcomers::cord()}) {
        CAPTURE(skill.name);
        const SkillRow row = skill.row();
        REQUIRE(row.botTrigger == BotTrigger::Escape);
        Scene scene(skills::arena(), skill.character);
        players::placeOnGround(scene.world, kMate, east(row.t2 + kMargin));
        setHealth(scene.world, kBot, row.t1 - 1.0f);
        const Belief seen = beliefAt(kEnemy, east(-kMargin), BeliefSource::Seen);
        Belief remembered = seen;
        remembered.age = 1;
        struct Row {
            std::string name;
            Belief belief;
            bool isUse;
        };
        for (const Row &test :
             {Row{"seen", seen, true}, Row{"remembered", remembered, false},
              Row{"heard", beliefAt(kEnemy, east(-kMargin), BeliefSource::Heard), false}}) {
            CAPTURE(test.name);
            const std::vector<Belief> beliefs{test.belief};
            Pcg32 rng{};
            SkillUser user;
            const SkillCommand command =
                user.update(scene.world, kBot, sureRow(kAnyTurn),
                            {.beliefs = beliefs, .newFight = {}}, true, rng);
            CHECK(((command.buttons & kButtonSkillMovement) != 0) == test.isUse);
            CHECK(command.view.has_value() == test.isUse);
        }
    }
}
