#include "roster.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;
using signature::checkEvents;

// The start of a shot of each new kind, and the whole shot of the kinds `Penetrating` and `Beam`.

namespace {

// Puts `slot` in the air where the level line of the eye of slot 0 goes through the middle of its
// `zone`. Slot 0 shoots before a higher slot moves, so the target is there at the shot.
void hang(World &world, int slot, float x, HitZone zone) {
    const float eyeZ = shots::eyeOf(world, kUser).z;
    placeInAir(world, slot, {x, 0.0f, eyeZ - shots::aimPoint(zone, false).z});
}

// The events of one shot of a rail along +X: the Impact on the wall at `endX`, then one Damage for
// each slot of `victims`.
std::vector<GameEvent> expectedRail(const World &before, float endX,
                                    const std::vector<std::pair<int, HitZone>> &victims) {
    const Gun gun = rail();
    const glm::vec3 eye = shots::eyeOf(before, kUser);
    std::vector<GameEvent> events = {
        {.type = EventType::WeaponFire, .player = kUser, .param = gun.id(), .pos = eye},
        {.type = EventType::Impact,
         .player = kUser,
         .param = gun.id(),
         .pos = eye,
         .pos2 = {endX, eye.y, eye.z}},
    };
    for (const auto &[slot, zone] : victims) {
        const auto entry = shots::entryPoint(eye, {1.0f, 0.0f, 0.0f}, playerOf(before, slot), zone);
        REQUIRE(entry.has_value());
        const std::int32_t damage = traceDamage(gun.row(), glm::distance(eye, *entry), zone);
        events.push_back({.type = EventType::Damage,
                          .player = static_cast<std::uint8_t>(slot),
                          .other = kUser,
                          .zone = zone,
                          .amount = static_cast<float>(damage),
                          .pos = *entry});
    }
    return events;
}

// How far `direction` is from the axis of `view`, as a share of the distance along the axis.
float offAxis(glm::vec3 direction, ViewAngles view) {
    const glm::vec3 axis = viewForward(view.yaw, view.pitch);
    const float along = glm::dot(direction, axis);
    REQUIRE(along > 0.0f);
    return glm::length(direction - axis * along) / along;
}

// The direction of the last shot of slot 0: of its Impact, or of its new projectile.
glm::vec3 shotDirection(const World &world, const Gun &gun) {
    if (gun.row().kind == WeaponKind::Projectile) {
        glm::vec3 velocity = world.state().projectiles[0].velocity;
        if (gun.row().gravity) { // the first move has taken its part
            velocity.z += kProjectileGravity * kTickSeconds;
        }
        return glm::normalize(velocity);
    }
    const GameEvent impact = shots::theEvent(world, EventType::Impact);
    return glm::normalize(impact.pos2 - impact.pos);
}

} // namespace

// Criterion R14, and the worry "a rail hits only one enemy". The nearest enemy has the middle slot,
// so the events are in slot order and not in the order of the distance.
TEST_CASE("rail: three enemies in a line get their own zone and the full damage in slot order") {
    GunWorld round(rail());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    hang(world, kSecondEnemy, 0.0f, HitZone::Legs);
    hang(world, kThirdEnemy, 200.0f, HitZone::Head);
    hang(world, kEnemy, 400.0f, HitZone::Body);
    const World before = world;
    advance(world, kUser, shots::fireAlong(0.0f));
    checkEvents(world, expectedRail(before, 1024.0f,
                                    {{kEnemy, HitZone::Body},
                                     {kSecondEnemy, HitZone::Legs},
                                     {kThirdEnemy, HitZone::Head}}));
    CHECK(loadout::countsOf(world).signature.mag == rail().row().magazine - 1);

    // Two enemies die by one shot.
    World deadly = before;
    signature::setHealth(deadly, kEnemy, 1);
    signature::setHealth(deadly, kThirdEnemy, 1);
    advance(deadly, kUser, shots::fireAlong(0.0f));
    CHECK(playerOf(deadly, kUser).kills == 2);
    CHECK_FALSE(playerOf(deadly, kEnemy).alive);
    CHECK_FALSE(playerOf(deadly, kThirdEnemy).alive);
}

// Criterion R14, and the worry "a rail hits one behind a wall".
TEST_CASE("rail: an enemy behind the wall and a teammate and a dead player get nothing") {
    GunWorld round(rail(), wallArena());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    placeOnGround(world, kUser, {-400.0f, 0.0f, 24.0f});
    hang(world, kTeammate, -300.0f, HitZone::Body);
    hang(world, kSecondEnemy, -200.0f, HitZone::Body);
    kill(world, kSecondEnemy);
    hang(world, kThirdEnemy, -100.0f, HitZone::Body);
    hang(world, kEnemy, 100.0f, HitZone::Body); // behind the wall
    const World before = world;
    advance(world, kUser, shots::fireAlong(0.0f));
    checkEvents(world, expectedRail(before, 0.0f, {{kThirdEnemy, HitZone::Body}}));
}

// Criteria R14 and R15: the direction, and the recoil that the shot adds.
TEST_CASE("shot: it follows the view plus the recoil and stays in the spread and adds its recoil "
          "(table: rail and launcher and lobber)") {
    constexpr RecoilOffset kRecoil{1.5f, -1.0f};
    for (const Gun &gun : {rail(), launcher(), lobber()}) {
        CAPTURE(gun.name);
        const WeaponRow row = gun.row();
        GunWorld round(gun);
        World &start = round.world;
        sendAwayAllBut(start, {kUser});
        weapons::setRecoil(start, kUser, kRecoil);
        const UserCmd cmd = shots::fireAlong(15.0f, 4.0f);
        const ViewAngles aim = recoiledView({.yaw = cmd.yaw, .pitch = cmd.pitch}, kRecoil);

        World still = start;
        advance(still, kUser, cmd);
        REQUIRE(currentSpread(still.state(), kUser) == 0.0f);
        CHECK(offAxis(shotDirection(still, gun), aim) < 0.001f);
        const RecoilOffset after = weapons::recoilOf(still);
        CHECK(weapons::isNearAngle(after.pitch,
                                   std::min(kRecoil.pitch + row.recoilPitch, row.recoilMax)));
        CHECK(std::abs(after.yaw - kRecoil.yaw) <= row.recoilYaw + weapons::kAngleTolerance);

        // In motion, with other random numbers in each row.
        float widest = 0.0f;
        for (int draws = 0; draws < 40; draws += 2) {
            CAPTURE(draws);
            World moving = start;
            editState(moving, [draws](WorldState &state) {
                state.rng = weapons::afterDraws(state.rng, draws);
                state.players[kUser].velocity = glm::vec3(0.0f, 320.0f, 0.0f);
            });
            advance(moving, kUser, cmd);
            const float spread = currentSpread(moving.state(), kUser);
            REQUIRE(spread > 0.0f);
            const float off = offAxis(shotDirection(moving, gun), aim);
            CHECK(off <= spread + 0.001f);
            widest = std::max(widest, off / spread);
        }
        CHECK(widest > 0.3f); // the spread is there
    }
}

// Criterion R22, and the worry "a beam floods the events". More than 24 ticks of fire at an enemy.
TEST_CASE("beam: a trace and a Damage on every tick and a WeaponFire on every 12th") {
    const Gun gun = lance();
    GunWorld round(gun);
    World &world = round.world;
    const auto isStart = [](int shot) { return (shot - 1) % kBeamEventTicks == 0; };
    sendAwayAllBut(world, {kUser, kEnemy});
    const UserCmd cmd =
        shots::shotCmd(world, kUser, shots::targetPoint(world, kEnemy, HitZone::Body));
    for (int shot = 1; shot <= 2 * kBeamEventTicks + 2; ++shot) {
        CAPTURE(shot);
        advance(world, kUser, cmd);
        const std::string expected =
            std::string(isStart(shot) ? "WeaponFire " : "") + "Impact Damage";
        CHECK(shots::eventTypes(world) == expected);
        CHECK(shots::theEvent(world, EventType::Damage).amount ==
              static_cast<float>(gun.row().damage));
        CHECK(loadout::countsOf(world).signature.mag == gun.row().magazine - shot);
        CHECK(playerOf(world, kUser).beamShots == shot);
    }
    // One tick without a shot ends the beam, so the next one starts with a WeaponFire.
    advance(world);
    CHECK(playerOf(world, kUser).beamShots == 0);
    advance(world, kUser, cmd);
    CHECK(shots::eventTypes(world) == "WeaponFire Impact Damage");
    CHECK(playerOf(world, kUser).beamShots == 1);
}

// Criterion R22: a tick with no shot is also one with an empty magazine.
TEST_CASE("beam: it ends with the magazine") {
    GunWorld round(lance());
    World &world = round.world;
    loadout::setCounts(world, {loadout::fullCounts(lance().character).base, {2, 0}});
    const UserCmd cmd = shots::fireAlong(180.0f);
    for (const std::int32_t shot : {1, 2, 0, 0}) {
        advance(world, kUser, cmd);
        CHECK(playerOf(world, kUser).beamShots == shot);
        CHECK(shots::eventsOf(world, EventType::Impact).size() == (shot > 0 ? 1U : 0U));
    }
}

// Criterion R22, and the worry "a beam reaches too far".
TEST_CASE("beam: it hits at its range and not beyond") {
    const float range = lance().row().beamRange;
    for (const float beyond : {-0.5f, 0.5f}) {
        CAPTURE(beyond);
        GunWorld round(lance());
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        const glm::vec3 eye = shots::eyeOf(world, kUser);
        // The west face of the box is `range + beyond` in front of the eye.
        hang(world, kEnemy, eye.x + range + beyond - kPlayerMins.x, HitZone::Body);
        advance(world, kUser, shots::fireAlong(0.0f));
        const bool isHit = beyond < 0.0f;
        CHECK(shots::eventsOf(world, EventType::Damage).size() == (isHit ? 1U : 0U));
        const GameEvent impact = shots::theEvent(world, EventType::Impact);
        CHECK(int{impact.other} == (isHit ? kEnemy : int{kNone}));
        CHECK(isNear(glm::distance(impact.pos, impact.pos2), isHit ? range + beyond : range, 0.1f));
    }
}
