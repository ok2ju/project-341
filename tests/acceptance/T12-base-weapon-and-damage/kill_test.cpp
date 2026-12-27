#include <doctest/doctest.h>

#include "shots.h"

#include <cstddef>
#include <string>
#include <vector>

using namespace p341;
using namespace movement;
using namespace players;
using namespace rounds;
using namespace shots;

namespace {

const int kRoundEndTicks = 2; // test input: `roundEndTicks`

RoundResult winOf(int slot) {
    return teamOf(slot) == kTeamA ? RoundResult::TeamA : RoundResult::TeamB;
}

Score scoreOf(int slot) { return teamOf(slot) == kTeamA ? Score{1, 0} : Score{0, 1}; }

// One shot of `shooter` at the body of `victim`.
void shootBody(World &world, int shooter, int victim) {
    shootAt(world, shooter, targetPoint(world, victim, HitZone::Body));
}

} // namespace

// Criterion A7 (PLAN 8 Rounds, ADR 8 steps 3 and 6): the kill of the last enemy ends the round in
// the same tick. With a second enemy alive the round goes on.
TEST_CASE("kill: the kill of the last enemy ends the round in the same tick") {
    struct Row {
        std::string name;
        int shooter, victim;
        int teamSize;
        bool endsRound;
    };
    const std::vector<Row> rows = {
        {"slot 0 kills slot 5", kShooter, kTarget, 1, true},
        {"slot 5 kills slot 0", kTarget, kShooter, 1, true},
        {"slot 0 kills slot 5 and slot 6 lives", kShooter, kTarget, 2, false},
    };
    const MapData map = arena();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        MatchConfig config = neutralMatchConfig();
        config.teamSize = row.teamSize;
        World world;
        startPlaying(world, map, config);
        placeDuel(world);
        editPlayer(world, row.victim, [](PlayerState &player) { player.health = 1; });

        shootBody(world, row.shooter, row.victim);

        const WorldState &state = world.state();
        CHECK_FALSE(playerOf(world, row.victim).alive);
        CHECK(playerOf(world, row.victim).health == 0);
        if (row.endsRound) {
            CHECK(state.phase == MatchPhase::RoundEnd);
            CHECK(state.lastResult == winOf(row.shooter));
            CHECK(state.roundsWon == scoreOf(row.shooter));
            CHECK(eventTypes(world) == "WeaponFire Impact Damage Death MatchPhase");
        } else {
            CHECK(state.phase == MatchPhase::Playing);
            CHECK(state.lastResult == RoundResult::None);
            CHECK(state.roundsWon == Score{0, 0});
            CHECK(eventTypes(world) == "WeaponFire Impact Damage Death");
        }
    }
}

// Criterion A8 (decision 157, choice 3 of plan.md): a kill adds 1 to `kills` of the shooter and to
// `deaths` of the victim, and to no other count. The counts last over a round start. `load`
// clears them.
TEST_CASE("kill: the counts go to the shooter and the victim and last for the match") {
    struct Row {
        std::string name;
        int shooter, victim;
    };
    const std::vector<Row> rows = {
        {"slot 0 kills slot 5", kShooter, kTarget},
        {"slot 5 kills slot 0", kTarget, kShooter},
    };
    const MapData map = arena();
    MatchConfig config = neutralMatchConfig();
    config.roundEndTicks = kRoundEndTicks;
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        startPlaying(world, map, config);
        placeDuel(world);

        // A hit that does not kill changes no count.
        shootBody(world, row.shooter, row.victim);
        REQUIRE(playerOf(world, row.victim).alive);
        CHECK(counts(world) == countsOf(kNone, 0, kNone, 0));

        editPlayer(world, row.shooter, [](PlayerState &player) { player.refireTimer = 0; });
        editPlayer(world, row.victim, [](PlayerState &player) { player.health = 1; });
        shootBody(world, row.shooter, row.victim);
        REQUIRE_FALSE(playerOf(world, row.victim).alive);
        const std::string afterKill = countsOf(row.shooter, 1, row.victim, 1);
        CHECK(counts(world) == afterKill);

        // The rest of RoundEnd, then the first tick of the next round.
        idle(world, kRoundEndTicks + 1);
        REQUIRE(world.state().phase == MatchPhase::Playing);
        REQUIRE(world.state().roundTimer == 1);
        REQUIRE(playerOf(world, row.victim).alive);
        CHECK(counts(world) == afterKill);

        loadWorld(world, map, config);
        CHECK(counts(world) == countsOf(kNone, 0, kNone, 0));
    }
}

// Criterion R5 (PLAN 8 step 6 and the last paragraph of Rounds): health stops at 0, the victim
// changes in no other field, and a dead player does not act: not later in the tick of its death,
// and not on a later tick. Slot 0 acts first, so in a trade on one tick slot 5 dies before its
// turn. With teamSize 2 the round goes on.
TEST_CASE("kill: a dead player stops at health 0 and does not act") {
    const int32_t interval = baseRow().fireInterval;
    const MapData map = arena();
    MatchConfig config = neutralMatchConfig();
    config.teamSize = 2;
    World world;
    startPlaying(world, map, config);
    placeDuel(world);
    editPlayer(world, kShooter, [](PlayerState &player) { player.health = 1; });
    editPlayer(world, kTarget, [](PlayerState &player) { player.health = 5; });
    const PlayerState victimBefore = playerOf(world, kTarget);

    // Both hold fire at the body of the other. Slot 5 also walks toward slot 0.
    Commands cmds{};
    cmds[static_cast<std::size_t>(kShooter)] =
        shotCmd(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
    UserCmd walkAndFire = shotCmd(world, kTarget, targetPoint(world, kShooter, HitZone::Body));
    walkAndFire.forward = 1.0f;
    cmds[static_cast<std::size_t>(kTarget)] = walkAndFire;
    world.tick(cmds);

    // The victim: health 0 and not less, dead, one death, and every other byte as before.
    const GameEvent damage = theEvent(world, EventType::Damage);
    REQUIRE(damage.amount > 5.0f);
    PlayerState victimExpected = victimBefore;
    victimExpected.health = 0;
    victimExpected.alive = false;
    victimExpected.deaths = 1;
    const PlayerState victimAfter = playerOf(world, kTarget);
    CHECK(victimAfter.health == 0);
    CHECK_FALSE(victimAfter.alive);
    CHECK(sameBytes(victimAfter, victimExpected));

    // The trade: slot 5 did not shoot, and slot 0 lives with its health.
    CHECK(eventCount(world, EventType::WeaponFire, kShooter) == 1);
    CHECK(eventCount(world, EventType::WeaponFire, kTarget) == 0);
    CHECK(playerOf(world, kShooter).alive);
    CHECK(playerOf(world, kShooter).health == 1);
    REQUIRE(world.state().phase == MatchPhase::Playing);

    // Later ticks: the dead player ignores its command. Nobody else holds a button.
    cmds[static_cast<std::size_t>(kShooter)] = UserCmd{};
    BrokenTicks acting;
    for (int tick = 1; tick <= 2 * interval; ++tick) {
        world.tick(cmds);
        acting.add(tick, !sameBytes(playerOf(world, kTarget), victimAfter) ||
                             !world.events().empty() || playerOf(world, kShooter).health != 1);
    }
    CAPTURE(acting.firstTick);
    CHECK(acting.count == 0);
}

// Criterion R6 (decision 157, PLAN 11): a round start sets `shield` and `refireTimer` to 0 and
// keeps `kills` and `deaths`. A dead player lives again with full health. `load` clears all four
// fields.
TEST_CASE("kill: a round start clears shield and refire timer and keeps the counts") {
    const MapData map = arena();
    MatchConfig config = neutralMatchConfig();
    config.roundEndTicks = kRoundEndTicks;
    World world;
    startPlaying(world, map, config);
    editPlayer(world, kShooter, [](PlayerState &player) {
        player.shield = 30;
        player.refireTimer = 7;
        player.kills = 2;
        player.deaths = 1;
    });
    editPlayer(world, kTarget, [](PlayerState &player) {
        player.shield = 9;
        player.deaths = 3;
    });

    // Team A wins. After the last RoundEnd tick the timer still runs: only the round start can
    // bring it to 0 on the next tick.
    winRound(world, kTeamA);
    idle(world, kRoundEndTicks);
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
    REQUIRE(playerOf(world, kShooter).refireTimer > 0);
    REQUIRE_FALSE(playerOf(world, kTarget).alive);

    idle(world, 1); // the first tick of round 2
    REQUIRE(world.state().phase == MatchPhase::Playing);
    REQUIRE(world.state().roundTimer == 1);
    const PlayerState &shooter = playerOf(world, kShooter);
    const PlayerState &target = playerOf(world, kTarget);
    CHECK(shooter.shield == 0);
    CHECK(shooter.refireTimer == 0);
    CHECK(shooter.kills == 2);
    CHECK(shooter.deaths == 1);
    CHECK(target.alive);
    CHECK(target.health == kFullHealth);
    CHECK(target.shield == 0);
    CHECK(target.kills == 0);
    CHECK(target.deaths == 3);

    loadWorld(world, map, config);
    for (const PlayerState &player : world.state().players) {
        CHECK(player.shield == 0);
        CHECK(player.refireTimer == 0);
        CHECK(player.kills == 0);
        CHECK(player.deaths == 0);
    }
}
