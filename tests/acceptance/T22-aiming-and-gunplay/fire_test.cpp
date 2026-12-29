#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/gunner.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/weapon.h"
#include "sim/world_state.h"

#include "gunfight.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace gunfight;

namespace {

constexpr int kDifficulty = decide::kDifficulty;

enum class Sight : std::uint8_t { None, Visible, Remembered };

} // namespace

// Criterion A3. The bot has half health and the enemy stands in the unlocked zone, so the goal
// stays Zone. With the goal Fight the bot would stop inside its reaction and stand when it gets its
// target. Here it still walks at full speed then. The speed of a shot is the one after the tick of
// the shot: a player moves before it shoots.
TEST_CASE("fire: a bot with the base weapon stops and fires only at kSpreadSpeedMin or under") {
    constexpr glm::vec3 kStartSpot{-640.0f, 0.0f, decide::kFloorOriginZ};
    constexpr glm::vec3 kInZone{0.0f, 96.0f, decide::kFloorOriginZ};
    constexpr float kSpeedError = 1.0f;
    constexpr int kMostWalkCalls = 2 * kTickRate;
    constexpr int kFightCalls = 5 * kTickRate;
    constexpr int kFewestShots = 3; // plan.md
    REQUIRE(shots::baseRow().spreadMove > kStopSpreadMove);

    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        Duel duel(zoneField(), decide::zoneConfig(1, decide::kUnlockSoon), difficulty);
        duel.putBot(kStartSpot, {.yaw = decide::kEast, .pitch = 0.0f});
        shots::editPlayer(duel.world, kBot,
                          [](PlayerState &player) { player.health = kFullHealth / 2; });
        for (int call = 0;
             call < kMostWalkCalls && speedOf(duel.player()) < MoveTuning{}.maxSpeed - kSpeedError;
             ++call) {
            duel.loop();
        }
        REQUIRE(speedOf(duel.player()) >= MoveTuning{}.maxSpeed - kSpeedError);

        duel.show(kEnemy, kInZone);
        duel.loop();
        REQUIRE(duel.sees(kEnemy));
        for (int call = 0; call < difficultyRow(difficulty).reactionTicks; ++call) {
            duel.loop();
        }
        REQUIRE(duel.gunner().target() == kEnemy);
        REQUIRE(duel.bot.goal().kind == GoalKind::Zone);
        REQUIRE(speedOf(duel.player()) >= MoveTuning{}.maxSpeed - kSpeedError);

        int shotCount = 0;
        int movesBeforeShot = 0;
        float topShotSpeed = 0.0f;
        for (int call = 0; call < kFightCalls; ++call) {
            movesBeforeShot += shotCount == 0 && follow::moves(duel.cmd) ? 1 : 0;
            duel.loop();
            if (hasFired(duel.world, kBot)) {
                ++shotCount;
                topShotSpeed = std::max(topShotSpeed, speedOf(duel.player()));
            }
        }
        CHECK(shotCount >= kFewestShots);
        CHECK(topShotSpeed <= kSpreadSpeedMin);
        CHECK(movesBeforeShot == 0);
    }
}

// Criterion A4, the table. The commands are dropped, so the magazine keeps the value of the row on
// every call, and the enemy is in view, or out of it, on every call.
TEST_CASE("reload: a bot reloads an empty magazine or one under half with no visible enemy") {
    const int full = shots::baseRow().magazine;
    const int half = (full + 1) / 2; // the smallest count that is not under half
    REQUIRE(2 * half == full);       // the row "exactly half" is what its name says
    const int running = shots::baseRow().reloadTicks;
    REQUIRE(running > kDecisionTicks);
    struct Row {
        const char *name;
        int magazine;
        int reloadTimer;
        Sight sight;
        bool isReload;
    };
    const std::vector<Row> rows{
        {"empty with a visible enemy", 0, 0, Sight::Visible, true},
        {"empty with no enemy", 0, 0, Sight::None, true},
        {"under half with no enemy", half - 1, 0, Sight::None, true},
        {"under half with a remembered enemy", half - 1, 0, Sight::Remembered, true},
        {"exactly half with no enemy", half, 0, Sight::None, false},
        {"exactly half with a remembered enemy", half, 0, Sight::Remembered, false},
        {"under half with a visible enemy", half - 1, 0, Sight::Visible, false},
        {"one shot with a visible enemy", 1, 0, Sight::Visible, false},
        {"full with no enemy", full, 0, Sight::None, false},
        {"empty in a reload with a visible enemy", 0, running, Sight::Visible, false},
        {"under half in a reload with no enemy", half - 1, running, Sight::None, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Duel duel(openField(), decide::plainConfig(1), kDifficulty);
        if (row.sight == Sight::None) {
            duel.putBot(kBotSpot, {.yaw = 0.0f, .pitch = 0.0f});
        } else {
            meetAndReact(duel, kDifficulty);
        }
        if (row.sight == Sight::Remembered) {
            duel.hide(kEnemy);
        }
        shots::editPlayer(duel.world, kBot, [&row](PlayerState &player) {
            player.magazine[0] = row.magazine;
            player.reloadTimer = row.reloadTimer;
        });
        int wrongKeys = 0;
        int wrongFire = 0;
        for (int call = 0; call < kDecisionTicks; ++call) {
            duel.loopStill();
            REQUIRE(duel.sees(kEnemy) == (row.sight == Sight::Visible));
            REQUIRE(duel.bot.beliefs().empty() == (row.sight == Sight::None));
            REQUIRE(duel.player().magazine[0] == row.magazine);
            REQUIRE((duel.player().reloadTimer > 0) == (row.reloadTimer > 0));
            wrongKeys += holds(duel.cmd, kButtonReload) != row.isReload ? 1 : 0;
            const bool canFire = !row.isReload && row.reloadTimer == 0;
            wrongFire += !canFire && holds(duel.cmd, kButtonFire) ? 1 : 0;
        }
        CHECK(wrongKeys == 0);
        CHECK(wrongFire == 0);
    }
}

// Criterion A4, a whole reload in a fight: the last shot, the key, the reload, the next shot.
TEST_CASE("reload: a bot holds no fire and no reload key while its reload runs") {
    constexpr int kRunCalls = 5 * kTickRate;
    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    meetAndReact(duel, kDifficulty);
    shots::editPlayer(duel.world, kBot, [](PlayerState &player) { player.magazine[0] = 1; });
    int shotsBefore = 0;
    int shotsAfter = 0;
    int reloadCalls = 0;
    int keyCalls = 0;
    int brokenCalls = 0;
    for (int call = 0; call < kRunCalls; ++call) {
        duel.loop();
        REQUIRE(duel.sees(kEnemy));
        if (hasFired(duel.world, kBot)) {
            (reloadCalls == 0 ? shotsBefore : shotsAfter) += 1;
        }
        const bool isReloading = duel.player().reloadTimer > 0;
        const bool hasKey = holds(duel.cmd, kButtonReload);
        const bool hasFire = holds(duel.cmd, kButtonFire);
        reloadCalls += isReloading ? 1 : 0;
        keyCalls += hasKey ? 1 : 0;
        brokenCalls += (isReloading && (hasKey || hasFire)) || (hasKey && hasFire) ? 1 : 0;
    }
    CHECK(shotsBefore == 1);
    CHECK(keyCalls == 1);
    CHECK(reloadCalls == shots::baseRow().reloadTicks);
    CHECK(shotsAfter > 1);
    CHECK(brokenCalls == 0);
}

// Criterion R6, owner answer 3. The magazine is full before every tick, so no reload looks like a
// pause.
TEST_CASE("burst: each burst has the shots of the difficulty and a pause of kBurstPauseTicks") {
    constexpr int kRunCalls = 8 * kTickRate;
    constexpr std::size_t kFewestBursts = 3; // two whole ones and the one that the run cuts
    const int interval = shots::baseRow().fireInterval;

    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        const int burstShots = difficultyRow(difficulty).burstShots;
        Duel duel(openField(), decide::plainConfig(1), difficulty);
        meetAndReact(duel, difficulty);
        duel.hasRefill = true;
        const std::uint64_t firstTick = duel.world.state().tick + 1;
        std::vector<bool> isFireHeld; // of the command of each tick from `firstTick` on
        std::vector<std::uint64_t> shotTicks;
        for (int call = 0; call < kRunCalls; ++call) {
            isFireHeld.push_back(holds(duel.cmd, kButtonFire));
            duel.loop();
            REQUIRE(duel.sees(kEnemy));
            REQUIRE(duel.player().reloadTimer == 0);
            if (hasFired(duel.world, kBot)) {
                shotTicks.push_back(duel.world.state().tick);
            }
        }

        const auto bursts = burstsOf(shotTicks, interval);
        REQUIRE(bursts.size() >= kFewestBursts);
        nav::Faults faults;
        for (std::size_t i = 0; i + 1 < bursts.size(); ++i) {
            const std::string where = "burst " + std::to_string(i) + ": ";
            if (bursts[i].size() != static_cast<std::size_t>(burstShots)) {
                faults.add(where + std::to_string(bursts[i].size()) + " shots");
            }
            for (std::size_t shot = 1; shot < bursts[i].size(); ++shot) {
                const auto gap = static_cast<int>(bursts[i][shot] - bursts[i][shot - 1]);
                if (gap != interval) {
                    faults.add(where + std::to_string(gap) + " ticks between two shots");
                }
            }
            // The pause is not longer than the rule and the turn to a new aim point need.
            const std::uint64_t last = bursts[i].back();
            const auto pause = static_cast<int>(bursts[i + 1].front() - last);
            if (pause < kBurstPauseTicks || pause > kBurstPauseTicks + interval) {
                faults.add(where + "a pause of " + std::to_string(pause) + " ticks");
            }
            for (int tick = 1; tick < std::min(pause, kBurstPauseTicks); ++tick) {
                if (isFireHeld[static_cast<std::size_t>(last - firstTick) +
                               static_cast<std::size_t>(tick)]) {
                    faults.add(where + "fire held " + std::to_string(tick) + " ticks after it");
                }
            }
        }
        CHECK_MESSAGE(faults.count == 0, faults.report());
    }
}

// The end of a burst with shots left (plan.md, Bursts, night choice 8). The gap is too short for a
// new reaction.
TEST_CASE("burst: a gap of kBurstPauseTicks without a shot ends a burst") {
    constexpr int kFirstShots = 2;
    constexpr int kMostCalls = 3 * kTickRate;
    const int interval = shots::baseRow().fireInterval;
    const int hiddenCalls = kBurstPauseTicks + interval;
    const int burstShots = difficultyRow(kDifficulty).burstShots;
    REQUIRE(hiddenCalls < kSightGapTicks);
    REQUIRE(burstShots > kFirstShots + 1); // the shot of the last command comes too

    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    meetAndReact(duel, kDifficulty);
    duel.hasRefill = true;
    std::vector<std::uint64_t> shotTicks;
    const auto loop = [&] {
        duel.loop();
        if (hasFired(duel.world, kBot)) {
            shotTicks.push_back(duel.world.state().tick);
        }
    };
    for (int call = 0; call < kMostCalls && shotTicks.size() < kFirstShots; ++call) {
        loop();
    }
    REQUIRE(shotTicks.size() == kFirstShots);
    duel.hide(kEnemy);
    for (int call = 0; call < hiddenCalls; ++call) {
        loop();
        REQUIRE_FALSE(duel.sees(kEnemy));
    }
    duel.show(kEnemy, kEnemySpot);
    for (int call = 0; call < kMostCalls; ++call) {
        loop();
        REQUIRE(duel.sees(kEnemy));
    }
    const auto bursts = burstsOf(shotTicks, interval);
    REQUIRE(bursts.size() > 2);
    CHECK(bursts[0].size() < static_cast<std::size_t>(burstShots));
    CHECK(bursts[1].size() == static_cast<std::size_t>(burstShots));
}

// "A change of the target does not end a burst" (plan.md, Bursts, night choice 8). The second enemy
// stands so near to the first that the turn to it ends before the next shot.
TEST_CASE("burst: a change of the target does not end a burst") {
    constexpr std::size_t kFirstShots = 2;
    constexpr int kMostCalls = 3 * kTickRate;
    constexpr glm::vec3 kBeside = kEnemySpot + glm::vec3(0.0f, 34.0f, 0.0f);
    const int interval = shots::baseRow().fireInterval;
    const int burstShots = difficultyRow(kDifficulty).burstShots;
    REQUIRE(static_cast<std::size_t>(burstShots) > kFirstShots);

    Duel duel(openField(), decide::plainConfig(2), kDifficulty);
    duel.show(kEnemy2, kBeside);
    meetAndReact(duel, kDifficulty);
    duel.hasRefill = true;
    std::vector<std::uint64_t> shotTicks;
    int otherTargets = 0; // calls with the second enemy as the target, before and after the change
    for (int call = 0; call < kMostCalls; ++call) {
        duel.loop();
        if (hasFired(duel.world, kBot)) {
            shotTicks.push_back(duel.world.state().tick);
        }
        if (shotTicks.size() < kFirstShots) {
            REQUIRE(duel.gunner().target() == kEnemy);
        } else if (duel.sees(kEnemy)) {
            duel.hide(kEnemy);
        } else {
            REQUIRE(duel.gunner().target() == kEnemy2);
            ++otherTargets;
        }
    }
    REQUIRE(otherTargets > 0);
    const auto bursts = burstsOf(shotTicks, interval);
    REQUIRE(bursts.size() > 1);
    CHECK(bursts[0].size() == static_cast<std::size_t>(burstShots));
}

// Criterion R7, owner answer 4. The bot stands with a full magazine, so up to its first shot the
// angle alone decides.
TEST_CASE("fire: the bot holds fire only within kFireAngle of its aim point") {
    constexpr ViewAngles kEdge{.yaw = 55.0f, .pitch = 0.0f}; // inside the view of 60 degrees
    constexpr int kRunCalls = 3 * kTickRate;
    constexpr float kEdgeOfAngle = 0.001f; // degrees, the float error of the comparison
    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        Duel duel(openField(), decide::plainConfig(1), difficulty);
        meetAndReact(duel, difficulty, kEdge);
        bool hasHeldFire = false;
        int turningCalls = 0; // with a target and a larger turn
        int earlyFire = 0;
        int lateFire = 0; // before the first fire: no fire inside the angle
        for (int call = 0; call < kRunCalls; ++call) {
            REQUIRE(duel.gunner().target() == kEnemy);
            const float left = turnSize(viewOf(duel.cmd), duel.gunner().wantedView());
            const bool hasFire = holds(duel.cmd, kButtonFire);
            turningCalls += left > kFireAngle + kEdgeOfAngle ? 1 : 0;
            earlyFire += hasFire && left > kFireAngle + kEdgeOfAngle ? 1 : 0;
            lateFire += !hasHeldFire && !hasFire && left < kFireAngle - kEdgeOfAngle ? 1 : 0;
            hasHeldFire = hasHeldFire || hasFire;
            duel.loop();
        }
        CHECK(turningCalls > 1);
        CHECK(earlyFire == 0);
        CHECK(lateFire == 0);
        CHECK(hasHeldFire);
    }
}
