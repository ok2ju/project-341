#include <doctest/doctest.h>

#include "bots/gunner.h"
#include "core/pcg32.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/weapon.h"
#include "sim/world_state.h"

#include "gunfight.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

using namespace p341;
using namespace gunfight;

namespace {

constexpr int kDifficulty = decide::kDifficulty;
constexpr int kDraws = 10'000; // plan.md
constexpr std::uint64_t kSeedCount = 5;
constexpr float kFormulaTolerance = 0.02f; // degrees, for a sum of three angles

HitZone aimZone(const Gunner &gunner) {
    return gunner.aimsAtHead() ? HitZone::Head : HitZone::Body;
}

// The view from the eye of the bot to the point of the enemy that it aims at, plus the aim error.
// Without the recoil part, this is the wanted view of plan.md.
ViewAngles aimWithError(const Duel &duel) {
    const ViewAngles view =
        viewTo(duel.player(), shots::targetPoint(duel.world, kEnemy, aimZone(duel.gunner())));
    const glm::vec2 error = duel.gunner().aimError();
    return {.yaw = view.yaw + error.x, .pitch = view.pitch + error.y};
}

} // namespace

// The table of PLAN 9 is [tune], so the test asserts the order of its rows and no value.
TEST_CASE("difficulty: each row is harder than the row before it") {
    for (int difficulty = kMinDifficulty + 1; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        const DifficultyRow &before = difficultyRow(difficulty - 1);
        const DifficultyRow &row = difficultyRow(difficulty);
        CHECK(row.reactionTicks < before.reactionTicks);
        CHECK(row.reactionTicks > 0);
        CHECK(row.turnSpeed > before.turnSpeed);
        CHECK(row.aimError < before.aimError);
        CHECK(row.aimError > 0.0f);
        CHECK(row.headAim > before.headAim);
        CHECK(row.headAim < 1.0f);
        CHECK(row.recoilCompensation > before.recoilCompensation);
        CHECK(row.recoilCompensation < 1.0f);
        CHECK(row.burstShots < before.burstShots);
        CHECK(row.burstShots > 0);
    }
}

// Criterion R3, the draws. The limits are 4 to 5 standard errors of 10,000 draws. The share inside
// one deviation tells a normal draw (0.683) from a uniform one (0.577).
TEST_CASE("aim error: the draws are normal on each axis with the deviation of the difficulty") {
    constexpr double kDeviationLimit = 0.03; // plan.md, times the deviation
    constexpr double kMeanLimit = 0.05;      // plan.md, times the deviation
    constexpr double kCorrelationLimit = 0.05;
    constexpr double kNormalShare = 0.6827;
    constexpr double kShareLimit = 0.025;
    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        const float deviation = difficultyRow(difficulty).aimError;
        REQUIRE(deviation > 0.0f);
        for (std::uint64_t seed = 1; seed <= kSeedCount; ++seed) {
            CAPTURE(difficulty);
            CAPTURE(seed);
            Pcg32 rng = pcg32Seed(seed, 1);
            Pcg32 reference = rng;
            glm::dvec2 sum{0.0};
            glm::dvec2 squares{0.0};
            double product = 0.0;
            glm::ivec2 inside{0};
            for (int i = 0; i < kDraws; ++i) {
                const glm::vec2 error = drawAimError(rng, deviation);
                const glm::dvec2 value(error / deviation);
                sum += value;
                squares += value * value;
                product += value.x * value.y;
                inside.x += std::abs(error.x) <= deviation ? 1 : 0;
                inside.y += std::abs(error.y) <= deviation ? 1 : 0;
                pcg32Next(reference);
                pcg32Next(reference);
            }
            CHECK(rng.state == reference.state); // two draws of the generator for each error
            const double count = kDraws;
            const glm::dvec2 mean = sum / count;
            const glm::dvec2 spread = glm::sqrt((squares / count) - (mean * mean));
            for (int axis = 0; axis < 2; ++axis) {
                CAPTURE(axis);
                CHECK(std::abs(mean[axis]) <= kMeanLimit);
                CHECK(std::abs(spread[axis] - 1.0) <= kDeviationLimit);
                CHECK(std::abs((inside[axis] / count) - kNormalShare) <= kShareLimit);
            }
            CHECK(std::abs(product / count) <= kCorrelationLimit);
        }
    }
}

// Criterion R3, the movement of the error. `errors` holds the calls with a target only, so a call
// without one must not move the error.
TEST_CASE("aim error: it moves in equal steps for kAimErrorTicks calls and then to a new draw") {
    constexpr int kPeriods = 5;
    constexpr int kHiddenCalls = 10;
    constexpr int kHideCall = (2 * kAimErrorTicks) + (kAimErrorTicks / 2); // inside a period
    constexpr float kStepError = 0.0001f;                                  // degrees
    static_assert(kHiddenCalls < kSightGapTicks);

    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    meetAndReact(duel, kDifficulty);
    std::vector<glm::vec2> errors{duel.gunner().aimError()};
    int movedCalls = 0; // with no target
    for (int call = 1; call <= (kPeriods * kAimErrorTicks) + 1; ++call) {
        if (call == kHideCall) {
            duel.hide(kEnemy);
            for (int hidden = 0; hidden < kHiddenCalls; ++hidden) {
                duel.loopStill();
                REQUIRE(duel.gunner().target() == kNoTarget);
                movedCalls += duel.gunner().aimError() != errors.back() ? 1 : 0;
            }
            duel.show(kEnemy, kEnemySpot);
        }
        duel.loopStill();
        REQUIRE(duel.gunner().target() == kEnemy);
        errors.push_back(duel.gunner().aimError());
    }
    CHECK(movedCalls == 0);

    std::vector<int> changes; // the calls whose step differs from the step before
    int restCalls = 0;
    for (std::size_t i = 1; i < errors.size(); ++i) {
        const glm::vec2 step = errors[i] - errors[i - 1];
        restCalls += step.x == 0.0f || step.y == 0.0f ? 1 : 0;
        if (i > 1 && glm::distance(step, errors[i - 1] - errors[i - 2]) > kStepError) {
            changes.push_back(static_cast<int>(i));
        }
    }
    CHECK(restCalls == 0); // both axes move
    REQUIRE(changes.size() == static_cast<std::size_t>(kPeriods));
    // The error of the first call is the first draw, or the first step from it.
    CHECK(changes.front() >= kAimErrorTicks);
    CHECK(changes.front() <= kAimErrorTicks + 1);
    int wrongPeriods = 0;
    for (std::size_t i = 1; i < changes.size(); ++i) {
        wrongPeriods += changes[i] - changes[i - 1] != kAimErrorTicks ? 1 : 0;
    }
    CHECK(wrongPeriods == 0);
}

// Criterion R4, the draws.
TEST_CASE("head aim: the share of the draws is the share of the difficulty") {
    constexpr float kShareLimit = 0.02f; // plan.md: 2 percentage points
    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        const float share = difficultyRow(difficulty).headAim;
        for (std::uint64_t seed = 1; seed <= kSeedCount; ++seed) {
            CAPTURE(difficulty);
            CAPTURE(seed);
            Pcg32 rng = pcg32Seed(seed, 1);
            Pcg32 reference = rng;
            int heads = 0;
            for (int i = 0; i < kDraws; ++i) {
                heads += drawHeadAim(rng, share) ? 1 : 0;
                pcg32Next(reference);
            }
            CHECK(rng.state == reference.state); // one draw of the generator for each burst
            CHECK(std::abs((static_cast<float>(heads) / static_cast<float>(kDraws)) - share) <=
                  kShareLimit);
        }
    }
}

// Criterion R4, the aim point, on every call of a fight with recoil and with an aim error.
TEST_CASE("aim: the wanted view is the head or the body plus the error minus the recoil part") {
    constexpr int kRunCalls = 8 * kTickRate;
    for (const bool isCrouched : {false, true}) {
        CAPTURE(isCrouched);
        int headCalls = 0;
        int bodyCalls = 0;
        for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
            CAPTURE(difficulty);
            const DifficultyRow &level = difficultyRow(difficulty);
            Duel duel(openField(), decide::plainConfig(1), difficulty);
            meetAndReact(duel, difficulty, {.yaw = 0.0f, .pitch = 0.0f}, kEnemySpot, isCrouched);
            duel.hasRefill = true;

            int wrongViews = 0;
            int wrongBeliefs = 0;
            int changesInBurst = 0;
            int shotsOfBurst = 0;
            bool isHeadBurst = false; // at the command of the first shot of the burst
            float topPitch = 0.0f;
            float topYaw = 0.0f;
            for (int call = 0; call < kRunCalls; ++call) {
                const PlayerState &player = duel.player();
                const Gunner &gunner = duel.gunner();
                REQUIRE(gunner.target() == kEnemy);
                REQUIRE(playerOf(duel.world, kEnemy).crouched == isCrouched);
                const std::optional<Belief> belief = senses::beliefAbout(duel.bot, kEnemy);
                wrongBeliefs += belief && belief->crouched == isCrouched ? 0 : 1;

                const ViewAngles aim = aimWithError(duel);
                const ViewAngles wanted{
                    .yaw = aim.yaw - (level.recoilCompensation * player.recoilOffset.yaw),
                    .pitch = aim.pitch - (level.recoilCompensation * player.recoilOffset.pitch),
                };
                wrongViews += turnSize(gunner.wantedView(), wanted) > kFormulaTolerance ? 1 : 0;
                topPitch = std::max(topPitch, std::abs(player.recoilOffset.pitch));
                topYaw = std::max(topYaw, std::abs(player.recoilOffset.yaw));
                (gunner.aimsAtHead() ? headCalls : bodyCalls) += 1;

                const bool isHead = gunner.aimsAtHead();
                duel.loop();
                if (hasFired(duel.world, kBot)) {
                    isHeadBurst = shotsOfBurst == 0 ? isHead : isHeadBurst;
                    ++shotsOfBurst;
                }
                if (shotsOfBurst == level.burstShots) {
                    shotsOfBurst = 0;
                }
                changesInBurst +=
                    shotsOfBurst > 0 && duel.gunner().aimsAtHead() != isHeadBurst ? 1 : 0;
            }
            CHECK(wrongViews == 0);
            CHECK(wrongBeliefs == 0);
            CHECK(changesInBurst == 0);
            // The run had recoil on both axes.
            CHECK(topPitch > shots::baseRow().recoilPitch);
            CHECK(topYaw > 0.0f);
        }
        CHECK(headCalls > 0);
        CHECK(bodyCalls > 0);
    }
}

// The new field of Belief (plan.md, Interface). `aim: the wanted view` checks the sight.
TEST_CASE("belief: a sound of a crouched enemy gives no crouch") {
    Duel duel(openField(), decide::plainConfig(1), kDifficulty);
    duel.putBot(kBotSpot, {.yaw = decide::kWest, .pitch = 0.0f});
    duel.show(kEnemy, kEnemySpot, true);
    duel.loopWith(senses::holdStillBut(duel.world, kEnemy,
                                       shots::fireAlong(decide::kEast, 0.0f, kButtonCrouch)));
    REQUIRE(playerOf(duel.world, kEnemy).crouched);
    REQUIRE(senses::hearsNow(duel.world, duel.bot, kEnemy));
    CHECK_FALSE(senses::beliefAbout(duel.bot, kEnemy)->crouched);
}

// Criterion R5. The share of the recoil that the wanted view leaves out, on each axis.
TEST_CASE("recoil: the wanted view leaves out the share of the difficulty on both axes") {
    constexpr RecoilOffset kRecoil{.pitch = 3.0f, .yaw = -2.0f};
    constexpr float kShareTolerance = 0.01f;
    for (int difficulty = kMinDifficulty; difficulty <= kMaxDifficulty; ++difficulty) {
        CAPTURE(difficulty);
        const float share = difficultyRow(difficulty).recoilCompensation;
        Duel duel(openField(), decide::plainConfig(1), difficulty);
        meetAndReact(duel, difficulty);
        shots::editPlayer(duel.world, kBot,
                          [&](PlayerState &player) { player.recoilOffset = kRecoil; });
        duel.loopStill();
        REQUIRE(duel.gunner().target() == kEnemy);
        const RecoilOffset recoil = duel.player().recoilOffset;
        REQUIRE(recoil.pitch > 1.0f);
        REQUIRE(recoil.yaw < -1.0f);
        const ViewAngles aim = aimWithError(duel);
        const ViewAngles wanted = duel.gunner().wantedView();
        CHECK(std::abs(((aim.pitch - wanted.pitch) / recoil.pitch) - share) <= kShareTolerance);
        CHECK(std::abs((wrapped(aim.yaw - wanted.yaw) / recoil.yaw) - share) <= kShareTolerance);
    }
}
