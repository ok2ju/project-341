#include "newcomers.h"

#include <cstddef>
#include <cstdint>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using shots::editPlayer;
using skills::effectOf;
using skills::kNotRunning;
using skills::running;
using skills::setAreas;
using skills::viewCmd;

// How the state of T34 ends: at a death, in RoundEnd, at a round start, and with a full array.

namespace {

constexpr std::int32_t kLong = 100; // ticks that do not end in a case
constexpr glm::vec3 kFar{0.0f, -500.0f, 0.0f};

// An air factor and a charge. The coil gun is in hand.
void setNewState(World &world, int slot) {
    loadout::takeInHand(world, kSignatureSlot, slot);
    editPlayer(world, slot, [](PlayerState &player) {
        player.airEffect = effectOf(drift(), kLong);
        player.chargeTimer = coilGun().row().chargeTicks / 2;
    });
}

// A strip along +X and a trigger, both of `owner`. The strip starts at `kFar`.
std::vector<Area> newAreas(int owner, std::int32_t ticks) {
    return {stripOf(tar(), kFar, {200.0f, 0.0f, 0.0f}, owner, ticks),
            roster::areaOf(kicker(), kFar, owner, ticks)};
}

} // namespace

// Criterion R19, and the worry "an effect or a charge survives a death". A lower slot acts first,
// so the victim dies before its own move and after it.
TEST_CASE("death: it ends the air factor and the charge of the victim and its areas go on (both "
          "slots as the victim)") {
    for (const int victim : {kUser, kEnemy}) {
        CAPTURE(victim);
        const int attacker = victim == kUser ? kEnemy : kUser;
        SkillWorld round(skills::skillConfig(coilGun().character, coilGun().character));
        World &world = round.world;
        sendAwayAllBut(world, {kUser, kEnemy});
        setNewState(world, victim);
        signature::setHealth(world, victim, 1);
        setAreas(world, newAreas(victim, kLong));
        // The victim holds fire, so only its death can end the charge.
        const glm::vec3 target = shots::targetPoint(world, victim, HitZone::Body);
        Commands commands{};
        commands[static_cast<std::size_t>(attacker)] = shots::shotCmd(world, attacker, target);
        commands[static_cast<std::size_t>(victim)].buttons = kButtonFire;
        world.tick(commands);
        const PlayerState &dead = playerOf(world, victim);
        REQUIRE_FALSE(dead.alive);
        CHECK(running(dead.airEffect) == kNotRunning);
        CHECK(dead.chargeTimer == 0);
        advance(world, victim, shots::fireAlong(0.0f));
        CHECK(playerOf(world, victim).chargeTimer == 0);

        CHECK(world.state().areas[0].ticksLeft == kLong - 2);
        CHECK(world.state().areas[1].ticksLeft == kLong - 2);
        // The strip still slows and the trigger still fires.
        placeOnGround(world, attacker, kFar + glm::vec3(20.0f, 0.0f, 24.0f));
        World without = world;
        setAreas(without, {});
        World stripOnly = world;
        setAreas(stripOnly, {world.state().areas[0]});
        CHECK(isNear(firstGain(stripOnly, attacker),
                     firstGain(without, attacker) * tar().row().amount, 0.01f));
        advance(world);
        CHECK(glm::length(playerOf(world, attacker).velocity) > 100.0f);
        CHECK(skills::activeAreas(world) == 1);
    }
}

// Criterion R19. R16 has the trigger that fires in RoundEnd.
TEST_CASE("round end: the air factor and the strip and the trigger go on") {
    SkillWorld round(drift());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    REQUIRE(world.config().roundEndTicks > 10);
    rounds::winRound(world, rounds::kTeamA);
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
    placeInAir(world, kUser, {0.0f, 0.0f, 300.0f});
    const World plain = world;
    editPlayer(world, kUser, [](PlayerState &player) { player.airEffect = effectOf(drift(), 3); });
    CHECK(isNear(firstGain(world, kUser), firstGain(plain, kUser) * drift().row().amount, 0.01f));
    setAreas(world, newAreas(kEnemy, kLong));
    for (const std::int32_t left : {2, 1, 0}) {
        advance(world);
        CHECK(playerOf(world, kUser).airEffect.ticksLeft == left);
        CHECK(world.state().areas[0].ticksLeft == kLong - 3 + left);
        CHECK(world.state().areas[1].ticksLeft == kLong - 3 + left);
    }
    setAreas(world, {world.state().areas[0]});
    placeOnGround(world, kUser, kFar + glm::vec3(20.0f, 0.0f, 24.0f));
    World without = world;
    setAreas(without, {});
    CHECK(isNear(firstGain(world, kUser), firstGain(without, kUser) * tar().row().amount, 0.01f));
    REQUIRE(world.state().phase == MatchPhase::RoundEnd);
}

// Criterion R19, and the worry "an effect or a charge survives a round start". A second world plays
// the same rounds with nothing at all.
TEST_CASE("round start: no effect and no charge and no area is left and play goes on as without "
          "them") {
    MatchConfig config = skills::skillConfig(coilGun().character, coilGun().character);
    config.freezeTicks = rounds::kFreeze;
    config.roundEndTicks = rounds::kRoundEnd;
    const MapData map = skills::arena();
    World plain;
    World used;
    for (World *world : {&plain, &used}) {
        loadWorld(*world, map, config);
        rounds::playRound(*world, rounds::kTeamA);
    }
    skills::editState(used, [&map](WorldState &state) {
        for (const int slot : {kUser, kTeammate, kEnemy, kSecondEnemy}) {
            PlayerState &player = state.players[static_cast<std::size_t>(slot)];
            player.airEffect = effectOf(drift(), kLong);
            player.chargeTimer = coilGun().row().chargeTicks;
        }
        for (std::size_t i = 0; i < state.areas.size(); ++i) {
            const glm::vec3 spot = map.spawns[(i / 4) % map.spawns.size()].origin;
            const int owner = i % 4 < 2 ? kUser : kEnemy;
            state.areas[i] = i % 2 == 0 ? stripOf(tar(), spot, {100.0f, 0.0f, 0.0f}, owner, 2000)
                                        : roster::areaOf(kicker(), spot, owner, 2000);
        }
    });

    rounds::idle(plain, 1);
    rounds::idle(used, 1);
    REQUIRE(used.state().phase == MatchPhase::Freeze);
    for (const int slot : skills::kActiveSlots) {
        CAPTURE(slot);
        CHECK(running(playerOf(used, slot).airEffect) == kNotRunning);
        CHECK(playerOf(used, slot).chargeTimer == 0);
    }
    CHECK(skills::activeAreas(used) == 0);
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

// Criterion R19: no free place in the array of the areas.
TEST_CASE("full area array: a skill that needs a place is not used and starts no cooldown (table: "
          "4 skills)") {
    for (const Skill &skill : {tar(), mire(), shroud(), kicker()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        const auto fill = [&world](std::size_t count) {
            setAreas(world,
                     std::vector<Area>(count, skills::areaOf({0.0f, -900.0f, 0.0f}, kUser, kLong)));
        };
        const UserCmd cmd = viewCmd(0.0f, -30.0f);
        fill(world.state().areas.size());
        skills::checkNoUse(world, skill, cmd);
        advance(world, kUser, cmd);
        fill(world.state().areas.size() - 1);
        skills::useSkill(world, skill, cmd);
        CHECK(world.state().areas.back().skill == skill.id());
        CHECK(world.state().areas.back().ticksLeft == skill.row().durationTicks);
    }
}
