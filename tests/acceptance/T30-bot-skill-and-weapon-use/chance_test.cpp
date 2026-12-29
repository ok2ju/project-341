#include "botskills.h"

#include <doctest/doctest.h>

#include "bots/gunner.h"
#include "bots/skill_use.h"
#include "core/pcg32.h"
#include "sim/skill.h"

#include <cmath>
#include <cstdint>

using namespace p341;
using namespace botskills;

// Criterion A2.
TEST_CASE("chance: 10000 draws give the chance of each difficulty within 2 points") {
    constexpr int kDraws = 10000;       // PLAN 12, T30
    constexpr float kTolerance = 0.02f; // PLAN 12, T30
    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        const float chance = difficultyRow(difficulty).skillUse;
        CAPTURE(chance);
        REQUIRE(chance > 0.0f);
        REQUIRE(chance <= 1.0f);
        const Pcg32 start = pcg32Seed(decide::kSeed, static_cast<std::uint64_t>(difficulty));
        Pcg32 rng = start;
        int uses = 0;
        for (int draw = 0; draw < kDraws; ++draw) {
            uses += drawSkillUse(rng, chance) ? 1 : 0;
        }
        const float share = static_cast<float>(uses) / static_cast<float>(kDraws);
        CAPTURE(share);
        CHECK(std::abs(share - chance) <= kTolerance);
        // "Draws one number" of plan.md.
        CHECK(weapons::sameRng(rng, weapons::afterDraws(start, kDraws)));
    }
}

// Criterion R6, PLAN 9: "the bot draws against the skill-use chance of its difficulty". The trigger
// of Float stays true and the skill is ready on every call. Float has the delivery `Self`, so the
// call of a press is the call of its draw.
TEST_CASE("chance: a bot draws on decision calls only and with the chance of its difficulty "
          "(table: 5 levels)") {
    constexpr int kDecisions = 120;
    constexpr float kTolerance = 0.15f; // three standard deviations of 120 draws at the chance 0.5
    const Skill skill = skills::floatSkill();
    const SkillRow row = skill.row();
    REQUIRE(row.delivery == SkillDelivery::Self);
    REQUIRE(difficultyRow(kMinDifficulty).skillUse < 1.0f);
    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        const float chance = difficultyRow(difficulty).skillUse;
        CAPTURE(chance);
        Duel duel(field(), skillConfig(skill.character), difficulty);
        setUp(duel);
        duel.show(kEnemy, ahead((row.t1 + row.t2) * 0.5f));
        duel.loopStill(difficultyRow(difficulty).reactionTicks + 1);
        REQUIRE(duel.gunner().target() == kEnemy);

        int uses = 0;
        int decisions = 0;
        int usesBetween = 0;
        int blindCalls = 0;
        while (decisions < kDecisions) {
            keepOnly(duel, skill);
            duel.loopStill();
            blindCalls += duel.sees(kEnemy) ? 0 : 1;
            const bool isDecision = isDecisionCall(duel);
            decisions += isDecision ? 1 : 0;
            uses += presses(duel, skill) ? 1 : 0;
            usesBetween += presses(duel, skill) && !isDecision ? 1 : 0;
        }
        REQUIRE(blindCalls == 0);
        const float share = static_cast<float>(uses) / static_cast<float>(kDecisions);
        CAPTURE(share);
        CHECK(usesBetween == 0);
        CHECK(std::abs(share - chance) <= kTolerance);
    }
}
