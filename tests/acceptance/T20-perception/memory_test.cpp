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

using namespace p341;
using namespace senses;

namespace {

// Two spots west of the wall of `shots::wallMap`, 256 units apart, with a clear ray between them.
// The spawn points of that map are on the two sides of the wall, so a player on one of them does
// not see a player on the other one.
constexpr glm::vec3 kBotSpot{-384.0f, 0.0f, 24.0f};
constexpr glm::vec3 kEnemySpot{-128.0f, 0.0f, 24.0f};

// The commands of a call in which the bot looks west, away from the enemy.
players::Commands lookAwayCmds(const World &world) {
    players::Commands cmds = holdStill(world);
    cmdOf(cmds, kBot).yaw = 180.0f;
    return cmds;
}

} // namespace

// Criterion A4, memory (decision 129). The last perception is call 0. After it the bot looks away
// and the enemy walks off for 1 s, which makes no sound. So the belief keeps the last seen
// position and not the origin of the state.
TEST_CASE("memory: a belief shows the ages 0 to kMemoryTicks - 1 and is gone at kMemoryTicks") {
    const MapData map = shots::arena();
    World world;
    shots::startPlaying(world, map, neutralMatchConfig());
    shots::placeDuel(world);
    look(world, kBot, 0.0f);

    // While the bot sees the enemy, the age stays 0.
    Mind mind;
    players::BrokenTicks unseen;
    for (int call = 1; call <= 10; ++call) {
        loop(world, mind);
        unseen.add(call, !seesNow(world, mind.bot, kEnemy));
    }
    REQUIRE(unseen.count == 0);
    const glm::vec3 lastSeen = players::playerOf(world, kEnemy).origin;

    players::BrokenTicks wrong;
    int perceivableCalls = 0;       // calls in which the bot could see or hear the enemy
    std::optional<Belief> lastKept; // of call kMemoryTicks - 1
    bool isGoneAtEnd = false;       // in call kMemoryTicks
    for (int call = 1; call <= kMemoryTicks + 10; ++call) {
        players::Commands cmds = lookAwayCmds(world);
        if (call <= kTickRate) {
            cmdOf(cmds, kEnemy) = players::forwardCmd(90.0f, kButtonWalk);
        }
        loop(world, cmds, mind);
        const bool isInView = viewAngle(world, kBot, kEnemy) <= kViewHalfAngle;
        perceivableCalls += isInView || soundCount(world, kEnemy) > 0 ? 1 : 0;
        const std::optional<Belief> belief = beliefAbout(mind.bot, kEnemy);
        if (call < kMemoryTicks) {
            wrong.add(call, !belief || belief->age != call ||
                                belief->source != BeliefSource::Seen ||
                                belief->position != lastSeen || mind.bot.beliefs().size() != 1U);
        } else {
            wrong.add(call, !mind.bot.beliefs().empty());
        }
        if (call == kMemoryTicks - 1) {
            lastKept = belief;
        }
        if (call == kMemoryTicks) {
            isGoneAtEnd = mind.bot.beliefs().empty();
        }
    }
    // The bot had no new perception. The enemy left the last seen position, and the round went on.
    REQUIRE(perceivableCalls == 0);
    REQUIRE(glm::distance(players::playerOf(world, kEnemy).origin, lastSeen) >= kFootstepDistance);
    REQUIRE(world.state().phase == MatchPhase::Playing);
    REQUIRE(players::playerOf(world, kEnemy).alive);
    CAPTURE(wrong.firstTick);
    CHECK(wrong.count == 0);
    REQUIRE(lastKept.has_value());
    CHECK(lastKept->age == kMemoryTicks - 1);
    CHECK(isGoneAtEnd);
}

// Criterion A4, round start (decision 129, ADR 9 rule 8). In each row the bot sees the enemy for 3
// calls and then looks away, so the belief is a remembered one. It stays through every call before
// the round start, also through the call of the RoundEnd event. The round start puts the two
// players on the two sides of the wall, alive, so only the clear of the beliefs explains an empty
// list.
TEST_CASE("memory: a round start clears the beliefs") {
    const MapData map = shots::wallMap();
    for (const RoundStartRow &row : roundStartRows()) {
        CAPTURE(row.name);
        const MatchConfig config = roundStartConfig(row);
        World world;
        shots::startPlaying(world, map, config);
        placeLooking(world, kBot, kBotSpot, 0.0f);
        players::placeOnGround(world, kEnemy, kEnemySpot);

        Mind mind;
        players::BrokenTicks lost;
        bool hadBelief = false;
        bool sawRoundEnd = false;
        bool isStarted = false;
        for (int call = 1; call <= kMostRoundCalls && !isStarted; ++call) {
            if (row.isLoad && call == kLoadCall) {
                players::loadWorld(world, map, config);
            }
            loop(world, call <= 3 ? holdStill(world) : lookAwayCmds(world), mind);
            isStarted = hasRoundStart(world);
            if (!isStarted) {
                hadBelief = beliefAbout(mind.bot, kEnemy).has_value();
                lost.add(call, !hadBelief);
                sawRoundEnd = sawRoundEnd || rounds::phaseEvents(world) == "RoundEnd";
            }
        }
        const std::string beliefs = text(mind.bot);
        CAPTURE(beliefs);
        CAPTURE(lost.firstTick);
        REQUIRE(isStarted);
        REQUIRE(hadBelief);
        REQUIRE(sawRoundEnd == !row.isLoad);
        REQUIRE(players::playerOf(world, kEnemy).alive);
        REQUIRE(players::playerOf(world, kBot).alive);
        REQUIRE_FALSE(hasClearRay(world, kBot, kEnemy));
        REQUIRE(soundCount(world, kEnemy) == 0);
        CHECK(lost.count == 0);
        CHECK(mind.bot.beliefs().empty());
    }
}

// Criterion A4, the contrast row: the MatchPhase event of Freeze to Playing is no round start.
// The bot sees the enemy in the freeze and then looks away, so the belief at the event is a
// remembered one. A clear at the event would leave no belief.
TEST_CASE("memory: the MatchPhase event from Freeze to Playing keeps the beliefs") {
    const MapData map = shots::wallMap();
    MatchConfig config = neutralMatchConfig();
    config.freezeTicks = kFreezeTicks;
    World world;
    players::loadWorld(world, map, config);

    Mind mind;
    loop(world, mind);
    REQUIRE(rounds::phaseEvents(world) == "Freeze");
    REQUIRE(mind.bot.beliefs().empty());

    // Perception runs in every phase.
    placeLooking(world, kBot, kBotSpot, 0.0f);
    players::placeOnGround(world, kEnemy, kEnemySpot);
    loop(world, mind);
    REQUIRE(world.state().phase == MatchPhase::Freeze);
    REQUIRE(seesNow(world, mind.bot, kEnemy));

    int lostCalls = 0;
    bool isPlaying = false;
    while (lostCalls <= kFreezeTicks && !isPlaying) {
        loop(world, lookAwayCmds(world), mind);
        REQUIRE(viewAngle(world, kBot, kEnemy) > kViewHalfAngle); // the view turns in the freeze
        ++lostCalls;
        isPlaying = rounds::phaseEvents(world) == "Playing";
    }
    REQUIRE(isPlaying);
    REQUIRE(lostCalls > 1);
    const std::string beliefs = text(mind.bot);
    CAPTURE(beliefs);
    const std::optional<Belief> belief = beliefAbout(mind.bot, kEnemy);
    REQUIRE(belief.has_value());
    CHECK(belief->source == BeliefSource::Seen);
    CHECK(belief->age == lostCalls);
}
