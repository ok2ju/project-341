#include "botskills.h"

#include <doctest/doctest.h>

#include "bots/perception.h"
#include "sim/game_event.h"
#include "sim/match_config.h"
#include "sim/world.h"
#include "support/neutral_config.h"

#include "acceptance/T20-perception/senses.h"

#include <glm/glm.hpp>

#include <cmath>
#include <string>

using namespace p341;

// Criterion A5, decision 137, as the table of T20 for the other sounds. The bot stands east of the
// enemy and looks east, so it sees nothing. Guard moves nobody and makes no other sound.
TEST_CASE("hearing: a skill use is heard inside kSkillUseRadius and not outside") {
    constexpr float kMargin = 16.0f; // plan.md
    constexpr glm::vec3 kUserSpot{-448.0f, 0.0f, 24.0f};
    const skills::Skill skill = skills::guard();
    CHECK(hearingRadius(EventType::SkillUse) == kSkillUseRadius);
    REQUIRE(kSkillUseRadius > 2.0f * kMargin);

    MatchConfig config = neutralMatchConfig();
    config.skillsOn = true;
    config.characters[senses::kEnemy] = skill.character;
    const MapData map = shots::arena();
    for (const bool isInside : {true, false}) {
        CAPTURE(isInside);
        World world;
        shots::startPlaying(world, map, config);
        players::placeOnGround(world, senses::kEnemy, kUserSpot);
        const float distance = kSkillUseRadius + (isInside ? -kMargin : kMargin);
        senses::placeLooking(world, senses::kBot, kUserSpot + glm::vec3(distance, 0.0f, 0.0f),
                             0.0f);
        senses::Mind mind;
        senses::loop(
            world, senses::holdStillBut(world, senses::kEnemy, players::buttonCmd(skill.button())),
            mind);
        REQUIRE(skills::uses(world) == skills::useOf(skill, senses::kEnemy));
        REQUIRE(std::abs(senses::distanceBetween(world, senses::kBot, senses::kEnemy) - distance) <
                1.0f);
        REQUIRE(senses::viewAngle(world, senses::kBot, senses::kEnemy) > kViewHalfAngle);

        const std::string beliefs = senses::text(mind.bot);
        CAPTURE(beliefs);
        if (isInside) {
            CHECK(mind.bot.beliefs().size() == 1U);
            CHECK(senses::hearsNow(world, mind.bot, senses::kEnemy));
        } else {
            CHECK(mind.bot.beliefs().empty());
        }
    }
}
