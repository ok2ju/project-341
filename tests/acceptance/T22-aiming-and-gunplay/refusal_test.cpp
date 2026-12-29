#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/gunner.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "gunfight.h"

#include <glm/glm.hpp>

#include <vector>

using namespace p341;
using namespace gunfight;

namespace {

constexpr int kDifficulty = decide::kDifficulty;
constexpr int kMate = 1;

bool isEqual(const DifficultyRow &a, const DifficultyRow &b) {
    return a.reactionTicks == b.reactionTicks && a.turnSpeed == b.turnSpeed &&
           a.aimError == b.aimError && a.headAim == b.headAim &&
           a.recoilCompensation == b.recoilCompensation && a.burstShots == b.burstShots;
}

} // namespace

// Criterion R16. An enemy stands in view of the contrast, the bot of slot 0, and of the player of
// the last row. That player dies after its bot has held fire.
TEST_CASE("refusal: a bot with no living player gives no movement and no button") {
    struct Row {
        const char *name;
        bool hasReset;
        int slot;
        bool hasPlayer; // the slot has a player, and the command keeps its view
        bool isKilled;
    };
    const std::vector<Row> rows{
        {"no reset", false, -1, false, false}, // the slot is not read: the bot has none
        {"slot -1", true, -1, false, false},
        {"slot 10", true, kMaxPlayers, false, false},
        {"an inactive slot", true, kMaxTeamSize - 1, true, false},
        {"a dead player", true, kMate, true, true},
    };
    constexpr ViewAngles kView{.yaw = 12.0f, .pitch = -7.0f};
    constexpr glm::vec3 kMateSpot = kBotSpot + glm::vec3(0.0f, 96.0f, 0.0f);
    constexpr int kRunCalls = 2 * kTickRate;
    constexpr int kKillCall = kTickRate;

    for (const Row &row : rows) {
        CAPTURE(row.name);
        Duel contrast(openField(), decide::plainConfig(2), kDifficulty);
        Bot bot;
        if (row.hasReset) {
            bot.reset(row.slot, decide::kSeed);
        }
        meet(contrast);
        if (row.hasPlayer) {
            shots::editPlayer(contrast.world, row.slot, [&](PlayerState &player) {
                player.origin = kMateSpot;
                player.yaw = kView.yaw;
                player.pitch = kView.pitch;
            });
        }
        UserCmd cmd = senses::holdStill(contrast.world, kMate);
        int contrastFire = 0;
        int rowFire = 0; // of the last row, before its player dies
        int wrongCalls = 0;
        for (int call = 0; call < kRunCalls; ++call) {
            if (row.isKilled && call == kKillCall) {
                REQUIRE(rowFire > 0);
                players::kill(contrast.world, row.slot);
            }
            contrast.prepare();
            players::Commands cmds = contrast.cmdsWith(contrast.cmd);
            if (row.isKilled) {
                senses::cmdOf(cmds, row.slot) = cmd; // the living bot turns to the enemy
            }
            contrast.loopWith(cmds);
            contrastFire += holds(contrast.cmd, kButtonFire) ? 1 : 0;
            cmd = bot.think(contrast.world, contrast.place.graph, contrast.team);
            if (row.isKilled && call < kKillCall) {
                rowFire += holds(cmd, kButtonFire) ? 1 : 0;
                continue;
            }
            const bool isEmpty = !follow::moves(cmd) && cmd.buttons == 0 && cmd.weapon == 0;
            bool isRight = isEmpty;
            if (row.hasPlayer) {
                const ViewAngles view = viewOf(playerOf(contrast.world, row.slot));
                REQUIRE(turnSize(view, viewOf(UserCmd{})) > 1.0f); // not the view of no command
                isRight = isEmpty && turnSize(viewOf(cmd), view) <= kAngleTolerance;
            }
            wrongCalls += isRight ? 0 : 1;
        }
        CHECK(wrongCalls == 0);
        CHECK(contrastFire > 0);
    }
}

// Criterion R16.
TEST_CASE("refusal: a difficulty outside 1 to 5 gives the nearest row") {
    CHECK(isEqual(difficultyRow(kMinDifficulty - 1), difficultyRow(kMinDifficulty)));
    CHECK(isEqual(difficultyRow(-kMaxDifficulty), difficultyRow(kMinDifficulty)));
    CHECK(isEqual(difficultyRow(kMaxDifficulty + 1), difficultyRow(kMaxDifficulty)));
    CHECK_FALSE(isEqual(difficultyRow(kMinDifficulty), difficultyRow(kMaxDifficulty)));
}

// Criterion R16. The last call is the contrast: the enemy is visible and ready.
TEST_CASE("refusal: plan with no belief gives Goal and no target and act gives no fire") {
    Rig rig(1);
    int wrongCalls = 0;
    for (int call = 0; call < kTickRate; ++call) {
        rig.loop(kNoFight);
        const bool isRight = rig.footwork == Footwork::Goal && rig.gunner.target() == kNoTarget &&
                             !holds(rig.cmd, kButtonFire);
        wrongCalls += isRight ? 0 : 1;
    }
    CHECK(wrongCalls == 0);
    rig.seen = {kEnemy};
    rig.loopStill(kEnemy, rig.level.reactionTicks + 1);
    CHECK(rig.footwork == Footwork::Stand);
    CHECK(rig.gunner.target() == kEnemy);
}

// Criterion R16. The bot has its target in all three phases.
TEST_CASE("refusal: a bot holds no fire in Freeze and in RoundEnd") {
    const int phaseTicks = 2 * difficultyRow(kDifficulty).reactionTicks;
    REQUIRE(phaseTicks > 0);
    MatchConfig config = decide::plainConfig(1);
    config.freezeTicks = phaseTicks;
    config.roundLimitTicks = 2 * kTickRate;
    config.roundEndTicks = phaseTicks;
    Duel duel(openField(), config, kDifficulty);
    meet(duel);
    REQUIRE(duel.world.state().phase == MatchPhase::Freeze);

    int freezeTargets = 0;
    int playingFire = 0;
    int endTargets = 0;
    int wrongCalls = 0;
    const int runCalls = config.freezeTicks + config.roundLimitTicks + config.roundEndTicks;
    for (int call = 0; call < runCalls; ++call) {
        duel.loop();
        if (senses::hasRoundStart(duel.world)) {
            break;
        }
        const bool hasTarget = duel.gunner().target() == kEnemy;
        const bool hasFire = holds(duel.cmd, kButtonFire);
        const MatchPhase phase = duel.world.state().phase;
        freezeTargets += phase == MatchPhase::Freeze && hasTarget ? 1 : 0;
        endTargets += phase == MatchPhase::RoundEnd && hasTarget ? 1 : 0;
        playingFire += phase == MatchPhase::Playing && hasFire ? 1 : 0;
        wrongCalls += phase != MatchPhase::Playing && hasFire ? 1 : 0;
    }
    CHECK(freezeTargets > 0);
    CHECK(playingFire > 0);
    CHECK(endTargets > 0);
    CHECK(wrongCalls == 0);
}
