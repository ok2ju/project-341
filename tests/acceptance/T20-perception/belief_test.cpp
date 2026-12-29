#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/perception.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"
#include "support/neutral_config.h"

#include "senses.h"

#include <glm/glm.hpp>

#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace senses;

namespace {

// Two spots east of the bot of `placeDuel`, both in its view when it looks east.
constexpr glm::vec3 kSouthSpot{128.0f, -64.0f, 24.0f};
constexpr glm::vec3 kNorthSpot{128.0f, 64.0f, 24.0f};

// The bot at the shooter spot of T12 with the view to the east.
void placeBot(World &world) { placeLooking(world, kBot, shots::kShooterSpot, 0.0f); }

// One loop in which the bot looks west, away from every spot above.
void loopLookingAway(World &world, Mind &mind) {
    UserCmd away = holdStill(world, kBot);
    away.yaw = 180.0f;
    loop(world, holdStillBut(world, kBot, away), mind);
}

} // namespace

// Criterion R4 (ADR 6.8), in three test cases, so a fatal check in one does not hide the others.

TEST_CASE("belief: a seen enemy that runs has age 0 and its own origin on every call") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    placeBot(world);
    players::placeOnGround(world, kEnemy, {256.0f, -256.0f, 24.0f});

    Mind mind;
    players::BrokenTicks wrong;
    int footsteps = 0;
    int hiddenCalls = 0;
    for (int call = 1; call <= kTickRate; ++call) {
        loop(world, holdStillBut(world, kEnemy, players::forwardCmd(90.0f)), mind);
        footsteps += players::eventCount(world, EventType::Footstep, kEnemy);
        const bool isInSight =
            viewAngle(world, kBot, kEnemy) <= kViewHalfAngle && hasClearRay(world, kBot, kEnemy);
        hiddenCalls += isInSight ? 0 : 1;
        wrong.add(call, !seesNow(world, mind.bot, kEnemy) || mind.bot.beliefs().size() != 1U);
    }
    const std::string beliefs = text(mind.bot);
    CAPTURE(beliefs);
    CAPTURE(wrong.firstTick);
    // The enemy was in sight in every call. It was also heard in some calls: seen and heard in
    // one call gives `Seen`.
    REQUIRE(hiddenCalls == 0);
    REQUIRE(footsteps > 0);
    CHECK(wrong.count == 0);
}

TEST_CASE("belief: two enemies give two beliefs in rising slot order") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, twoPerTeam());
    placeBot(world);
    // Slot 6 is perceived first: the order is not the order of the first perception.
    players::placeOnGround(world, kEnemy2, kNorthSpot);
    players::placeOnGround(world, kEnemy, {-384.0f, 0.0f, 24.0f}); // behind the bot
    REQUIRE(viewAngle(world, kBot, kEnemy) > kViewHalfAngle);

    Mind mind;
    loop(world, mind);
    const std::string first = text(mind.bot);
    CAPTURE(first);
    REQUIRE(mind.bot.beliefs().size() == 1U);
    REQUIRE(seesNow(world, mind.bot, kEnemy2));

    players::placeOnGround(world, kEnemy, kSouthSpot);
    loop(world, mind);
    const std::string beliefs = text(mind.bot);
    CAPTURE(beliefs);
    REQUIRE(mind.bot.beliefs().size() == 2U);
    CHECK(int{mind.bot.beliefs()[0].slot} == kEnemy);
    CHECK(int{mind.bot.beliefs()[1].slot} == kEnemy2);
    CHECK(seesNow(world, mind.bot, kEnemy));
    CHECK(seesNow(world, mind.bot, kEnemy2));
}

TEST_CASE("belief: the last perception decides the source and replaces the belief") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    shots::placeDuel(world);
    look(world, kBot, 0.0f);
    Mind mind;
    // The shot of the enemy goes north, away from the bot.
    const UserCmd fire = shots::fireAlong(90.0f);

    // Seen and heard in one call: `Seen`, at the origin.
    loop(world, holdStillBut(world, kEnemy, fire), mind);
    REQUIRE(hasEvent(world, EventType::WeaponFire, kEnemy));
    CHECK(seesNow(world, mind.bot, kEnemy));

    // An old `Seen` belief: the bot looks away until the enemy can fire again.
    const int lostCalls = 2 * shots::baseRow().fireInterval;
    for (int call = 1; call <= lostCalls; ++call) {
        loopLookingAway(world, mind);
    }
    const std::optional<Belief> old = beliefAbout(mind.bot, kEnemy);
    REQUIRE(old.has_value());
    REQUIRE(old->source == BeliefSource::Seen);
    REQUIRE(old->age == lostCalls);

    // A sound of that enemy: `Heard`, age 0.
    players::Commands cmds = holdStill(world);
    cmdOf(cmds, kBot).yaw = 180.0f;
    cmdOf(cmds, kEnemy) = fire;
    loop(world, cmds, mind);
    REQUIRE(hasEvent(world, EventType::WeaponFire, kEnemy));
    REQUIRE(viewAngle(world, kBot, kEnemy) > kViewHalfAngle);
    const std::string heard = text(mind.bot);
    CAPTURE(heard);
    CHECK(hearsNow(world, mind.bot, kEnemy));
    CHECK(mind.bot.beliefs().size() == 1U);

    // The bot looks at the enemy again: `Seen`, at the origin.
    loop(world, holdStillBut(world, kBot, UserCmd{}), mind);
    REQUIRE(viewAngle(world, kBot, kEnemy) <= kViewHalfAngle);
    const std::string seen = text(mind.bot);
    CAPTURE(seen);
    CHECK(seesNow(world, mind.bot, kEnemy));
    CHECK(mind.bot.beliefs().size() == 1U);
}

// Criterion R5 (owner answer 3), in four test cases.

TEST_CASE("belief: the think after the death of a remembered enemy shows no belief about it") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, twoPerTeam());
    placeBot(world);
    players::placeOnGround(world, kEnemy, kSouthSpot);
    players::placeOnGround(world, kEnemy2, kNorthSpot);
    Mind mind;
    loop(world, mind);
    REQUIRE(seesNow(world, mind.bot, kEnemy));
    REQUIRE(seesNow(world, mind.bot, kEnemy2));
    loopLookingAway(world, mind);
    REQUIRE(mind.bot.beliefs().size() == 2U);

    players::kill(world, kEnemy);
    loopLookingAway(world, mind);
    // The round goes on, so no round start cleared the beliefs. The belief about the living enemy
    // is the contrast: it is 2 calls old.
    REQUIRE(rounds::phaseEvents(world).empty());
    const std::string beliefs = text(mind.bot);
    CAPTURE(beliefs);
    CHECK_FALSE(beliefAbout(mind.bot, kEnemy).has_value());
    const std::optional<Belief> other = beliefAbout(mind.bot, kEnemy2);
    REQUIRE(other.has_value());
    CHECK(other->age == 2);
}

TEST_CASE("belief: a dead bot shows no beliefs") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, twoPerTeam());
    placeBot(world);
    players::placeOnGround(world, kEnemy, kSouthSpot);
    players::placeOnGround(world, kEnemy2, kNorthSpot);
    Mind mind;
    loop(world, mind);
    REQUIRE(mind.bot.beliefs().size() == 2U);

    // The two enemies stay in the view of the dead bot, and the round goes on.
    players::kill(world, kBot);
    for (int call = 1; call <= 2; ++call) {
        loop(world, mind);
        REQUIRE(rounds::phaseEvents(world).empty());
        const std::string beliefs = text(mind.bot);
        CAPTURE(beliefs);
        CHECK(mind.bot.beliefs().empty());
    }
}

TEST_CASE("belief: an inactive slot in clear view gives no belief") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    placeBot(world);
    players::placeOnGround(world, kEnemy, kSouthSpot);
    // Slot 6 is not in the match. It gets a living body in the view of the bot.
    shots::editPlayer(world, kEnemy2, [](PlayerState &player) {
        player.origin = kNorthSpot;
        player.alive = true;
        player.health = kFullHealth;
    });
    REQUIRE_FALSE(players::playerOf(world, kEnemy2).active);
    REQUIRE(viewAngle(world, kBot, kEnemy2) <= kViewHalfAngle);
    REQUIRE(hasClearRay(world, kBot, kEnemy2));

    // The active enemy is the contrast: the bot holds the belief about it and no other one.
    Mind mind;
    players::BrokenTicks wrong;
    for (int call = 1; call <= 10; ++call) {
        loop(world, mind);
        wrong.add(call, !seesNow(world, mind.bot, kEnemy) || mind.bot.beliefs().size() != 1U);
    }
    const std::string beliefs = text(mind.bot);
    CAPTURE(beliefs);
    CAPTURE(wrong.firstTick);
    CHECK(wrong.count == 0);
}

// The world gives no event for an inactive slot, so "a sound of an inactive slot" of plan.md is a
// sound of a player that the tick of the sound kills. The bot is slot 5 here. Slot 0 fires first,
// then slot 6 hits it. The row with full health is the contrast.
TEST_CASE("belief: a sound of a player that dies in the same tick gives no belief") {
    struct Row {
        const char *name;
        int health;
        bool isHeard;
    };
    const std::vector<Row> rows = {
        {"the player lives", kFullHealth, true},
        {"the player dies", 1, false},
    };
    const int bot = kEnemy;
    const int mate = kEnemy2;
    const int shooter = kBot;
    const MapData map = shots::arena();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        World world;
        shots::startPlaying(world, map, twoPerTeam());
        placeLooking(world, shooter, {0.0f, 0.0f, 24.0f}, 90.0f);
        placeLooking(world, bot, {256.0f, 0.0f, 24.0f}, 0.0f);
        players::placeOnGround(world, mate, {0.0f, -256.0f, 24.0f});
        shots::editPlayer(world, shooter,
                          [&row](PlayerState &player) { player.health = row.health; });
        REQUIRE(viewAngle(world, bot, shooter) > kViewHalfAngle);

        Mind mind(bot);
        players::Commands cmds = hitCmds(world, mate, shooter);
        cmdOf(cmds, shooter) = shots::fireAlong(90.0f); // to the north
        loop(world, cmds, mind);

        const std::string events = shots::eventTypes(world);
        CAPTURE(events);
        REQUIRE(hasEvent(world, EventType::WeaponFire, shooter));
        REQUIRE(hasDamage(world, shooter, mate));
        REQUIRE(players::playerOf(world, shooter).alive == row.isHeard);
        REQUIRE(rounds::phaseEvents(world).empty());
        const std::string beliefs = text(mind.bot);
        CAPTURE(beliefs);
        CHECK(hearsNow(world, mind.bot, shooter) == row.isHeard);
        CHECK(mind.bot.beliefs().empty() == !row.isHeard);
    }
}

// Criterion R7 (PLAN 9, ADR 9 rule 3). The heard positions come from the generator of the bot, so
// they show whether two bots repeat each other.
TEST_CASE("belief: two bots with equal slot and seed hold equal beliefs on every call") {
    const int soundsWanted = 20;
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    placeShooterBehind(world);

    Mind first(kBot, kSeed);
    Mind second(kBot, kSeed);
    Mind other(kBot, kSeed + 1);
    players::BrokenTicks unequal;
    int sounds = 0;
    int otherPositions = 0;
    for (int call = 1; call <= 20 * kTickRate && sounds < soundsWanted; ++call) {
        world.tick(shooterBehindCmds(world));
        sense(world, first);
        sense(world, second);
        sense(world, other);
        unequal.add(call, !sameBeliefs(first.bot, second.bot));
        if (!hasEvent(world, EventType::WeaponFire, kEnemy)) {
            continue;
        }
        ++sounds;
        const std::optional<Belief> heard = beliefAbout(first.bot, kEnemy);
        const std::optional<Belief> heardByOther = beliefAbout(other.bot, kEnemy);
        REQUIRE(heard.has_value());
        REQUIRE(heardByOther.has_value());
        otherPositions += heard->position == heardByOther->position ? 0 : 1;
    }
    REQUIRE(sounds == soundsWanted);
    const std::string beliefs = text(first.bot) + " and " + text(second.bot);
    CAPTURE(beliefs);
    CAPTURE(unequal.firstTick);
    CHECK(unequal.count == 0);
    // With another seed, one heard position of the 20 or more differs.
    CHECK(otherPositions > 0);
}
