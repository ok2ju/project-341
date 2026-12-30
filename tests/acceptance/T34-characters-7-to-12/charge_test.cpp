#include "newcomers.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;
using loadout::asking;
using loadout::countsOf;
using shots::editPlayer;
using shots::fireAlong;

// The weapon kind `Charge`. The coil gun is its one row.

namespace {

constexpr float kWest = 180.0f; // toward the wall, away from every player

std::int32_t fullCharge() { return coilGun().row().chargeTicks; }

UserCmd releaseAlong(float yaw, float pitch = 0.0f) { return skills::viewCmd(yaw, pitch); }

// The view of `shots::shotCmd` without the button.
UserCmd releaseAt(const World &world, glm::vec3 point) {
    UserCmd cmd = shots::shotCmd(world, kUser, point);
    cmd.buttons = static_cast<std::uint16_t>(cmd.buttons & ~kButtonFire);
    return cmd;
}

// `ticks` ticks of held fire toward the west wall.
void hold(World &world, std::int32_t ticks) {
    for (std::int32_t n = 0; n < ticks; ++n) {
        advance(world, kUser, fireAlong(kWest));
    }
}

int magazine(const World &world) { return countsOf(world).signature.mag; }

} // namespace

// Criterion R20, and the worries "a full charge is lost while fire is held or shoots by itself" and
// "a small charge costs ammunition".
TEST_CASE("charge: it grows by one each tick up to its end and stays there without a shot") {
    GunWorld round(coilGun());
    World &world = round.world;
    const auto counts = countsOf(world);
    const Pcg32 rng = world.state().rng;
    for (std::int32_t n = 1; n <= 3 * fullCharge(); ++n) {
        CAPTURE(n);
        advance(world, kUser, fireAlong(kWest));
        CHECK(chargeOf(world) == std::min(n, fullCharge()));
        CHECK(shots::eventTypes(world) == "");
        CHECK(playerOf(world, kUser).refireTimer == 0);
    }
    CHECK(countsOf(world) == counts);
    CHECK(world.state().rng.state == rng.state);
    advance(world, kUser, releaseAlong(kWest));
    CHECK(shots::eventTypes(world) == "WeaponFire Impact");
    CHECK(chargeOf(world) == 0);
}

// Criterion R20, and the worry "a small charge shoots or costs ammunition". The two rows are the
// two sides of the boundary.
TEST_CASE("charge: a release one tick early gives nothing and a release of a full charge shoots") {
    GunWorld round(coilGun());
    const World start = round.world;
    for (const std::int32_t ticks : {std::int32_t{1}, fullCharge() - 1, fullCharge()}) {
        CAPTURE(ticks);
        World world = start;
        hold(world, ticks);
        REQUIRE(chargeOf(world) == ticks);
        const WorldState before = world.state();
        advance(world, kUser, releaseAlong(kWest));
        const PlayerState &user = playerOf(world, kUser);
        const bool isShot = ticks == fullCharge();
        CHECK(shots::eventTypes(world) == (isShot ? "WeaponFire Impact" : ""));
        CHECK(magazine(world) == coilGun().row().magazine - (isShot ? 1 : 0));
        CHECK(user.refireTimer == (isShot ? coilGun().row().fireInterval : 0));
        CHECK((world.state().rng.state != before.rng.state) == isShot);
        CHECK((user.recoilOffset.pitch != 0.0f) == isShot);
        CHECK(chargeOf(world) == 0);
        // Nothing comes later either.
        advance(world, kUser, releaseAlong(kWest));
        CHECK(shots::eventTypes(world) == "");
    }
}

// Criterion R21: the whole shot, and one that kills.
TEST_CASE("charge shot: a trace with the damage of its row on each zone (table: 3 zones)") {
    for (const HitZone zone : {HitZone::Head, HitZone::Body, HitZone::Legs}) {
        CAPTURE(zone);
        GunWorld round(coilGun());
        World &world = round.world;
        sendAwayAllBut(world, {kUser, kEnemy});
        setCharge(world, fullCharge());
        const World before = world;
        const glm::vec3 point = shots::targetPoint(world, kEnemy, zone);
        const UserCmd cmd = releaseAt(world, point);
        advance(world, kUser, cmd);
        // A full charge at rest has no spread (R23).
        signature::checkEvents(
            world, signature::expectedShot(before.map(), before.state(), kUser, cmd, 0.0f));
        const GameEvent damage = shots::theEvent(world, EventType::Damage);
        CHECK(damage.zone == zone);
        CHECK(damage.amount == static_cast<float>(coilGun().row().damage));

        World deadly = before;
        signature::setHealth(deadly, kEnemy, coilGun().row().damage);
        advance(deadly, kUser, cmd);
        const GameEvent death = shots::theEvent(deadly, EventType::Death);
        CHECK(int{death.param} == int{coilGun().id()});
        CHECK(playerOf(deadly, kUser).kills == 1);
    }
}

// Criterion R21. The view turns with the release, so a shot along the view of the last held tick
// goes to the wrong wall.
TEST_CASE("charge shot: it follows the view of the release plus the recoil and adds its recoil") {
    constexpr RecoilOffset kRecoil{1.5f, -1.0f};
    GunWorld round(coilGun());
    World &world = round.world;
    sendAwayAllBut(world, {kUser});
    setCharge(world, fullCharge() - 1);
    weapons::setRecoil(world, kUser, kRecoil);
    advance(world, kUser, fireAlong(kWest));
    REQUIRE(chargeOf(world) == fullCharge());
    weapons::setRecoil(world, kUser, kRecoil);
    const UserCmd cmd = releaseAlong(15.0f, 4.0f);
    advance(world, kUser, cmd);
    const GameEvent impact = shots::theEvent(world, EventType::Impact);
    const ViewAngles aim = recoiledView({.yaw = cmd.yaw, .pitch = cmd.pitch}, kRecoil);
    CHECK(isNearVector(glm::normalize(impact.pos2 - impact.pos), viewForward(aim.yaw, aim.pitch),
                       0.001f));
    const WeaponRow row = coilGun().row();
    const RecoilOffset after = weapons::recoilOf(world);
    CHECK(weapons::isNearAngle(after.pitch,
                               std::min(kRecoil.pitch + row.recoilPitch, row.recoilMax)));
    CHECK(std::abs(after.yaw - kRecoil.yaw) <= row.recoilYaw + weapons::kAngleTolerance);
}

// Criterion R21: the pace, with fire held in every tick but the one of the release.
TEST_CASE("charge shot: the next charge starts when the refire time is over") {
    GunWorld round(coilGun());
    World &world = round.world;
    setCharge(world, fullCharge());
    advance(world, kUser, releaseAlong(kWest)); // the shot in tick S
    REQUIRE(magazine(world) == coilGun().row().magazine - 1);
    const std::int32_t interval = coilGun().row().fireInterval;
    for (std::int32_t n = 1; n < interval + fullCharge(); ++n) {
        CAPTURE(n);
        advance(world, kUser, fireAlong(kWest));
        CHECK(chargeOf(world) == std::max(n - interval + 1, 0));
    }
    REQUIRE(chargeOf(world) == fullCharge());
    advance(world, kUser, releaseAlong(kWest)); // S + interval + chargeTicks
    CHECK(magazine(world) == coilGun().row().magazine - 2);
}

// Criterion R21.
TEST_CASE("charge: an empty magazine with fire held reloads and then charges") {
    GunWorld round(coilGun());
    World &world = round.world;
    const auto full = loadout::fullCounts(coilGun().character);
    loadout::setCounts(world, {full.base, {0, full.signature.res}});
    const std::int32_t reload = coilGun().row().reloadTicks;
    for (std::int32_t n = 0; n < reload; ++n) {
        CAPTURE(n);
        advance(world, kUser, fireAlong(kWest));
        CHECK(playerOf(world, kUser).reloadTimer == reload - n);
        CHECK(chargeOf(world) == 0);
    }
    advance(world, kUser, fireAlong(kWest));
    CHECK(magazine(world) == coilGun().row().magazine);
    CHECK(chargeOf(world) == 1);

    // With no reserve nothing happens at all.
    loadout::setCounts(world, {full.base, {0, 0}});
    setCharge(world, 0);
    hold(world, 5);
    CHECK(chargeOf(world) == 0);
    CHECK(playerOf(world, kUser).reloadTimer == 0);
}

// Criterion R22, and the worry "a charge goes on through a switch or a reload". Fire is held in the
// tick that ends the charge, and released after it.
TEST_CASE("charge: what ends it without a shot (table)") {
    struct Row {
        std::string name;
        UserCmd cmd;
        std::int32_t magazine;
        bool isEnded;
    };
    const std::int32_t full = coilGun().row().magazine;
    UserCmd walk = forwardCmd(kWest, kButtonFire);
    walk.right = 1.0f;
    const std::vector<Row> rows = {
        {"a switch", asking(kBaseSlot, fireAlong(kWest)), full, true},
        {"a reload that starts", fireAlong(kWest, 0.0f, kButtonReload), full - 1, true},
        {"the reload key with a full magazine", fireAlong(kWest, 0.0f, kButtonReload), full, false},
        {"a request for the weapon in hand", asking(kSignatureSlot, fireAlong(kWest)), full, false},
        {"a move", walk, full, false},
        {"a jump", fireAlong(kWest, 0.0f, kButtonJump), full, false},
        {"a crouch", fireAlong(kWest, 0.0f, kButtonCrouch), full, false},
        {"the three skills", fireAlong(kWest, 0.0f, skills::kAllSkillButtons), full, false},
    };
    for (const Row &row : rows) {
        for (const std::int32_t charge : {fullCharge() / 2, fullCharge()}) {
            CAPTURE(row.name);
            CAPTURE(charge);
            GunWorld round(coilGun());
            World &world = round.world;
            sendAwayAllBut(world, {kUser});
            signature::setHealth(world, kUser, 50); // so that Patch works
            const auto counts = loadout::fullCounts(coilGun().character);
            loadout::setCounts(world, {counts.base, {row.magazine, counts.signature.res}});
            setCharge(world, charge);
            advance(world, kUser, row.cmd);
            CHECK(shots::shotEventCount(world) == 0U);
            CHECK(chargeOf(world) == (row.isEnded ? 0 : std::min(charge + 1, fullCharge())));
            const bool isShot = !row.isEnded && charge == fullCharge();
            advance(world, kUser, releaseAlong(kWest));
            CHECK((shots::shotEventCount(world) > 0U) == isShot);
            CHECK(magazine(world) == row.magazine - (isShot ? 1 : 0));
        }
    }
}

// Criterion R22. A release in the tick of the switch or of the reload gives no shot either.
TEST_CASE("charge: a release with a switch or a reload in the same command gives no shot") {
    GunWorld round(coilGun());
    World &world = round.world;
    const auto counts = loadout::fullCounts(coilGun().character);
    loadout::setCounts(world, {counts.base, {coilGun().row().magazine - 1, counts.signature.res}});
    setCharge(world, fullCharge());
    UserCmd reload = releaseAlong(kWest);
    reload.buttons = kButtonReload;
    for (const UserCmd &cmd : {asking(kBaseSlot, releaseAlong(kWest)), reload}) {
        World ended = world;
        advance(ended, kUser, cmd);
        CHECK(shots::shotEventCount(ended) == 0U);
        CHECK(chargeOf(ended) == 0);
        CHECK(magazine(ended) == coilGun().row().magazine - 1);
    }
}

// Criterion R22: the end of `Playing`. The result comes in tick T, and the user holds fire through
// it and releases one tick or two ticks later.
TEST_CASE("charge: the end of the round ends it and no shot leaves (table: 3 releases)") {
    for (const int heldTicks : {0, 1, 2}) {
        CAPTURE(heldTicks);
        GunWorld round(coilGun());
        World &world = round.world;
        REQUIRE(world.config().roundEndTicks > 10);
        setCharge(world, fullCharge());
        rounds::killTeam(world, rounds::kTeamB);
        advance(world, kUser, fireAlong(kWest));
        REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        std::size_t shotEvents = shots::shotEventCount(world);
        for (int n = 0; n < 5; ++n) {
            advance(world, kUser, n < heldTicks ? fireAlong(kWest) : releaseAlong(kWest));
            CHECK(chargeOf(world) == 0);
            shotEvents += shots::shotEventCount(world);
        }
        CHECK(shotEvents == 0U);
        CHECK(magazine(world) == coilGun().row().magazine);
    }
}

// Criterion R23, and the worry "the spread does not close with the charge".
TEST_CASE("spread: it falls in a straight line with the charge and the penalties still count") {
    GunWorld round(coilGun());
    World &world = round.world;
    const WeaponRow row = coilGun().row();
    const auto spreadWith = [&world](std::int32_t charge,
                                     const std::function<void(PlayerState &)> &change) {
        World copy = world;
        setCharge(copy, charge);
        editPlayer(copy, kUser, change);
        return currentSpread(copy.state(), kUser);
    };
    for (const std::int32_t charge :
         {std::int32_t{0}, std::int32_t{1}, fullCharge() / 2, fullCharge() - 1, fullCharge()}) {
        CAPTURE(charge);
        const float still = row.spreadStill * (1.0f - static_cast<float>(charge) /
                                                          static_cast<float>(row.chargeTicks));
        CHECK(isNear(spreadWith(charge, [](PlayerState &) {}), still, 1e-6f));
        CHECK(isNear(spreadWith(charge, [](PlayerState &user) { user.crouched = true; }),
                     still * kCrouchSpreadFactor, 1e-6f));
        CHECK(isNear(
            spreadWith(charge,
                       [](PlayerState &user) { user.velocity = {kSpreadSpeedMax, 0.0f, 0.0f}; }),
            still + row.spreadMove, 1e-6f));
        CHECK(isNear(spreadWith(charge, [](PlayerState &user) { user.grounded = false; }),
                     still + row.spreadAir, 1e-6f));
    }
    CHECK(spreadWith(fullCharge(), [](PlayerState &) {}) == 0.0f);

    // Another weapon of any kind does not read the field.
    for (const Gun &gun : {stinger(), dartGun(), roster::rail()}) {
        CAPTURE(gun.name);
        GunWorld other(gun);
        const float spread = currentSpread(other.world.state(), kUser);
        setCharge(other.world, fullCharge());
        CHECK(currentSpread(other.world.state(), kUser) == spread);
    }
    loadout::takeInHand(world, kBaseSlot, kUser);
    setCharge(world, fullCharge());
    CHECK(currentSpread(world.state(), kUser) == shots::baseRow().spreadStill);
}

// Criterion R23: the shot itself, with other random numbers in each row.
TEST_CASE("spread: a full charge at rest hits exactly along the view and one in motion does not") {
    GunWorld round(coilGun());
    World &start = round.world;
    sendAwayAllBut(start, {kUser});
    setCharge(start, fullCharge());
    float widest = 0.0f;
    for (int draws = 0; draws < 40; draws += 2) {
        CAPTURE(draws);
        for (const bool isMoving : {false, true}) {
            World world = start;
            skills::editState(world, [&](WorldState &state) {
                state.rng = weapons::afterDraws(state.rng, draws);
                state.players[kUser].velocity.y = isMoving ? 320.0f : 0.0f;
            });
            advance(world, kUser, releaseAlong(kWest));
            const GameEvent impact = shots::theEvent(world, EventType::Impact);
            const float off =
                glm::distance(glm::normalize(impact.pos2 - impact.pos), {-1.0f, 0.0f, 0.0f});
            if (isMoving) {
                widest = std::max(widest, off);
            } else {
                CHECK(off < 1e-4f);
            }
        }
    }
    CHECK(widest > 0.3f * coilGun().row().spreadMove);
}
