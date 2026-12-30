#include "roster.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;
using shots::editPlayer;

// How the new storage ends: at a death, in RoundEnd, at a round start, and with a full array.

namespace {

constexpr std::int32_t kLong = 100; // ticks that do not end in a case

void setEffects(PlayerState &player, std::int32_t ticks) {
    player.tetherEffect = effectOf(tether(), ticks);
    player.tetherPoint = player.origin + glm::vec3(0.0f, 600.0f, 0.0f);
    player.speedEffect = effectOf(sprint(), ticks);
    player.reductionEffect = effectOf(brace(), ticks);
    player.slowEffect = effectOf(snare(), ticks);
    player.beamShots = 5;
}

struct Named {
    const char *name;
    Running value;
};

std::vector<Named> effectsOf(const PlayerState &player) {
    return {{"tether", running(player.tetherEffect)},
            {"speed", running(player.speedEffect)},
            {"reduction", running(player.reductionEffect)},
            {"slow", running(player.slowEffect)}};
}

} // namespace

// Criterion R13 (decision 498), and the worry "an effect survives a death". A lower slot acts
// first, so the victim dies before its own move and after it.
TEST_CASE("death: it ends the new effects of the victim and its cloud and its trigger go on (both "
          "slots as the victim)") {
    for (const int victim : {kUser, kEnemy}) {
        CAPTURE(victim);
        const int attacker = victim == kUser ? kEnemy : kUser;
        SkillWorld round(skillConfig(snare().character, snare().character));
        World &world = round.world;
        sendAwayAllBut(world, {kUser, kEnemy});
        editPlayer(world, victim, [](PlayerState &player) {
            player.health = 1;
            setEffects(player, kLong);
            player.tetherPoint = player.origin; // it has arrived, so the victim keeps its place
        });
        const glm::vec3 trap{0.0f, -500.0f, 0.0f};
        setAreas(world, {roster::areaOf(smoke(), trap, victim, kLong),
                         roster::areaOf(snare(), trap, victim, kLong)});
        shots::shootAt(world, attacker, shots::targetPoint(world, victim, HitZone::Body));
        const PlayerState &dead = playerOf(world, victim);
        REQUIRE_FALSE(dead.alive);
        for (const Named &effect : effectsOf(dead)) {
            CAPTURE(effect.name);
            CHECK(effect.value == kNotRunning);
        }
        CHECK(dead.beamShots == 0);

        CHECK(world.state().areas[0].ticksLeft == kLong - 1);
        CHECK(world.state().areas[1].ticksLeft == kLong - 1);
        placeOnGround(world, attacker, trap + glm::vec3(0.0f, 0.0f, 24.0f));
        advance(world);
        CHECK(world.state().areas[0].ticksLeft == kLong - 2);
        CHECK(playerOf(world, attacker).slowEffect.ticksLeft == snare().row().triggerTicks);
    }
}

// Criterion R13 (decision 499).
TEST_CASE("round end: the new effects and the cloud and the trigger go on") {
    SkillWorld round(skillConfig(snare().character));
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    REQUIRE(world.config().roundEndTicks > 10);
    rounds::winRound(world, rounds::kTeamA);
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
    placeOnGround(world, kUser, {0.0f, 0.0f, 24.0f});
    editPlayer(world, kUser, [](PlayerState &player) { setEffects(player, 3); });
    const glm::vec3 trap{0.0f, -500.0f, 0.0f};
    setAreas(world, {roster::areaOf(smoke(), trap, kEnemy, kLong),
                     roster::areaOf(snare(), trap, kEnemy, kLong)});
    for (const std::int32_t left : {2, 1, 0}) {
        CAPTURE(left);
        const float y = playerOf(world, kUser).origin.y;
        advance(world);
        for (const Named &effect : effectsOf(playerOf(world, kUser))) {
            CAPTURE(effect.name);
            CHECK(effect.value.ticks == left);
        }
        if (left > 0) { // the tether still pulls
            CHECK(playerOf(world, kUser).origin.y > y + 1.0f);
        }
    }
    CHECK(world.state().areas[0].ticksLeft == kLong - 3);
    placeOnGround(world, kUser, trap + glm::vec3(0.0f, 0.0f, 24.0f));
    advance(world);
    CHECK(playerOf(world, kUser).slowEffect.ticksLeft == snare().row().triggerTicks);
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
}

// Criterion R13 (decision 157), and the worry "an effect survives a round start". A second world
// plays the same rounds with nothing at all.
TEST_CASE("round start: no new effect and no projectile is left and play goes on as without them") {
    MatchConfig config = skillConfig(tether().character, snare().character);
    config.freezeTicks = rounds::kFreeze;
    config.roundEndTicks = rounds::kRoundEnd;
    const MapData map = arena();
    World plain;
    World used;
    for (World *world : {&plain, &used}) {
        loadWorld(*world, map, config);
        rounds::playRound(*world, rounds::kTeamA);
    }
    editState(used, [&map](WorldState &state) {
        for (const int slot : kActiveSlots) {
            setEffects(state.players[static_cast<std::size_t>(slot)], kLong);
        }
        for (std::size_t i = 0; i < state.areas.size(); ++i) {
            const glm::vec3 spot = map.spawns[(i / 4) % map.spawns.size()].origin;
            state.areas[i] = roster::areaOf(i % 2 == 0 ? smoke() : snare(), spot,
                                            i % 4 < 2 ? kUser : kEnemy, 2000);
        }
        for (std::size_t i = 0; i < state.projectiles.size(); ++i) {
            const Gun gun = i % 2 == 0 ? launcher() : lobber();
            state.projectiles[i] = projectileOf(gun, i % 4 < 2 ? kUser : kEnemy,
                                                {0.0f, 0.0f, 300.0f}, {50.0f, 0.0f, 0.0f});
        }
    });

    rounds::idle(plain, 1);
    rounds::idle(used, 1);
    REQUIRE(used.state().phase == MatchPhase::Freeze);
    for (const int slot : kActiveSlots) {
        CAPTURE(slot);
        for (const Named &effect : effectsOf(playerOf(used, slot))) {
            CAPTURE(effect.name);
            CHECK(effect.value == kNotRunning);
        }
        CHECK(playerOf(used, slot).beamShots == 0);
    }
    CHECK(activeAreas(used) == 0);
    CHECK(activeProjectiles(used) == 0);
    BrokenTicks differing;
    for (int n = 1; n <= 200; ++n) {
        const UserCmd cmd =
            forwardCmd(static_cast<float>(n), n % 50 == 0 ? kButtonJump : std::uint16_t{0});
        rounds::advanceAll(plain, cmd);
        rounds::advanceAll(used, cmd);
        differing.add(n, used.hash() != plain.hash());
    }
    CAPTURE(differing.firstTick);
    CHECK(differing.count == 0);
}

// Criterion R13: no free place in the array of the areas.
TEST_CASE("full area array: a cloud and a trigger are not used and start no cooldown") {
    for (const Skill &skill : {smoke(), snare()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        const auto fill = [&world](std::size_t count) {
            const glm::vec3 far{0.0f, -900.0f, 0.0f};
            setAreas(world, std::vector<Area>(count, skills::areaOf(far, kUser, kLong)));
        };
        const UserCmd cmd = viewCmd(0.0f, -30.0f);
        fill(world.state().areas.size());
        checkNoUse(world, skill, cmd);
        advance(world, kUser, cmd);
        fill(world.state().areas.size() - 1);
        useSkill(world, skill, cmd);
        CHECK(world.state().areas.back().skill == skill.id());
        CHECK(world.state().areas.back().ticksLeft == skill.row().durationTicks);
    }
}
