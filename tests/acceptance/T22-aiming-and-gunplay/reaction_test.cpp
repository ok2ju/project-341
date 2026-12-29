#include <doctest/doctest.h>

#include "bots/gunner.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"

#include "gunfight.h"

#include <vector>

using namespace p341;
using namespace gunfight;

namespace {

constexpr int kDifficulty = decide::kDifficulty;

// The spot in front of a bot that stands on kBotSpot and looks west.
constexpr glm::vec3 kWestSpot{-384.0f, 0.0f, decide::kFloorOriginZ};

int reactionTicks() { return difficultyRow(kDifficulty).reactionTicks; }

// The calls from the last one to the first one with the target `enemy`, with every player still.
// 0: the last call has it. -1: no call of twice the reaction has it.
int callsToTarget(Duel &duel, int enemy) {
    for (int calls = 0; calls <= 2 * reactionTicks(); ++calls) {
        if (duel.gunner().target() == enemy) {
            return calls;
        }
        duel.loopStill();
    }
    return -1;
}

} // namespace

// Criterion A2. The target does not depend on the goal, so the tick of the decision for Fight
// changes nothing here.
TEST_CASE("reaction: a bot does not turn or fire before its reaction ends and fires after it") {
    constexpr int kQuietCalls = 5;
    constexpr int kFirstShotTicks = 3 * kTickRate; // plan.md: 3 s
    constexpr ViewAngles kView{.yaw = 8.0f, .pitch = 0.0f};

    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        const int reaction = difficultyRow(difficulty).reactionTicks;
        REQUIRE(reaction > 0);
        Duel duel(openField(), decide::plainConfig(1), difficulty);
        duel.putBot(kBotSpot, kView);
        for (int i = 0; i < kQuietCalls; ++i) {
            duel.loop();
        }
        REQUIRE(duel.bot.beliefs().empty());

        // Call 0 is the first sight. The body of the enemy is lower than the eye and off the yaw
        // of the bot, so an early turn shows.
        duel.show(kEnemy, kEnemySpot);
        duel.loop();
        REQUIRE(duel.sees(kEnemy));
        int turnedCalls = 0;
        int fireCalls = 0;
        int targetCalls = 0;
        for (int call = 0; call < reaction; ++call) {
            turnedCalls +=
                turnSize(viewOf(duel.player()), viewOf(duel.cmd)) > kAngleTolerance ? 1 : 0;
            fireCalls += holds(duel.cmd, kButtonFire) || hasFired(duel.world, kBot) ? 1 : 0;
            targetCalls += duel.gunner().target() != kNoTarget ? 1 : 0;
            duel.loop();
        }
        CHECK(turnedCalls == 0);
        CHECK(fireCalls == 0);
        CHECK(targetCalls == 0);

        // The call `reaction`: the enemy is ready. This tick had no shot yet.
        CHECK(duel.gunner().target() == kEnemy);
        CHECK_FALSE(hasFired(duel.world, kBot));
        int ticks = 0;
        while (!hasFired(duel.world, kBot) && ticks < kFirstShotTicks) {
            duel.loop();
            ++ticks;
        }
        CHECK(hasFired(duel.world, kBot));
    }
}

// Criterion R1, owner answer 1. Every player holds still, so each sight starts and ends in the
// call that the test names.
TEST_CASE("reaction: it starts at the first sight and again after kSightGapTicks without sight") {
    SUBCASE("a gap of kSightGapTicks starts it again and one call less does not") {
        struct Row {
            const char *name;
            int hiddenCalls;
            bool isFull; // the whole reaction runs again
        };
        const std::vector<Row> rows{
            {"the full gap", kSightGapTicks, true},
            {"one call less", kSightGapTicks - 1, false},
        };
        for (const Row &row : rows) {
            CAPTURE(row.name);
            Duel duel(openField(), decide::plainConfig(1), kDifficulty);
            meetAndReact(duel, kDifficulty);
            duel.hide(kEnemy);
            int wrongCalls = 0;
            for (int call = 0; call < row.hiddenCalls; ++call) {
                duel.loopStill();
                REQUIRE_FALSE(duel.sees(kEnemy));
                wrongCalls += duel.gunner().target() != kNoTarget ? 1 : 0;
            }
            CHECK(wrongCalls == 0);
            duel.show(kEnemy, kEnemySpot);
            duel.loopStill();
            REQUIRE(duel.sees(kEnemy));
            CHECK(callsToTarget(duel, kEnemy) == (row.isFull ? reactionTicks() : 0));
        }
    }

    SUBCASE("a short gap inside the reaction does not stop it") {
        const int hiddenCalls = reactionTicks() / 2;
        REQUIRE(hiddenCalls > 0);
        REQUIRE(hiddenCalls < kSightGapTicks);
        Duel duel(openField(), decide::plainConfig(1), kDifficulty);
        meet(duel);
        duel.hide(kEnemy);
        duel.loopStill(hiddenCalls);
        REQUIRE_FALSE(duel.sees(kEnemy));
        duel.show(kEnemy, kEnemySpot);
        duel.loopStill();
        REQUIRE(duel.sees(kEnemy));
        CHECK(callsToTarget(duel, kEnemy) == reactionTicks() - hiddenCalls - 1);
    }

    SUBCASE("a sound does not start it") {
        Duel duel(openField(), decide::plainConfig(1), kDifficulty);
        senses::placeShooterBehind(duel.world);
        int heardCalls = 0;
        int targetCalls = 0;
        for (int call = 0; call < 2 * reactionTicks(); ++call) {
            duel.loopWith(senses::shooterBehindCmds(duel.world));
            REQUIRE_FALSE(duel.sees(kEnemy));
            heardCalls += senses::hearsNow(duel.world, duel.bot, kEnemy) ? 1 : 0;
            targetCalls += duel.gunner().target() != kNoTarget ? 1 : 0;
        }
        REQUIRE(heardCalls > 1);
        CHECK(targetCalls == 0);
        duel.show(kEnemy, kWestSpot);
        duel.loopStill();
        REQUIRE(duel.sees(kEnemy));
        CHECK(callsToTarget(duel, kEnemy) == reactionTicks());
    }

    SUBCASE("a second enemy has its own") {
        const int firstPart = reactionTicks() / 2;
        const glm::vec3 secondSpot = kEnemySpot + glm::vec3(0.0f, 96.0f, 0.0f);
        Duel duel(openField(), decide::plainConfig(2), kDifficulty);
        meetAndReact(duel, kDifficulty);
        duel.show(kEnemy2, secondSpot);
        duel.loopStill();
        REQUIRE(duel.sees(kEnemy2)); // call 0 of the second enemy
        CHECK(duel.gunner().target() == kEnemy);
        duel.loopStill(firstPart);
        CHECK(duel.gunner().target() == kEnemy);
        duel.hide(kEnemy);
        duel.loopStill();
        REQUIRE(duel.sees(kEnemy2));
        CHECK(callsToTarget(duel, kEnemy2) == reactionTicks() - firstPart - 1);
    }

    SUBCASE("a round start clears it") {
        MatchConfig config = decide::plainConfig(1);
        config.roundLimitTicks = 2 * reactionTicks() + kDecisionTicks;
        config.roundEndTicks = rounds::kRoundEnd;
        Duel duel(openField(), config, kDifficulty);
        meetAndReact(duel, kDifficulty);
        int calls = 0;
        do {
            // Both players live, and the bot sees its enemy up to the last call of the round.
            REQUIRE(duel.gunner().target() == kEnemy);
            duel.loopStill();
            ++calls;
        } while (!senses::hasRoundStart(duel.world) &&
                 calls < config.roundLimitTicks + config.roundEndTicks + 1);
        REQUIRE(senses::hasRoundStart(duel.world));
        CHECK(duel.gunner().target() == kNoTarget);
        meet(duel);
        CHECK(callsToTarget(duel, kEnemy) == reactionTicks());
    }
}
