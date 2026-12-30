#include "newcomers.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using namespace p341;
using namespace players;
using namespace newcomers;

namespace {

// The damage of one shot at the `zone` of a player `distance` units away, in a world of its own.
// The coil gun gets a full charge and releases it.
std::int32_t damageOf(const Gun &gun, std::uint8_t weaponSlot, float distance, HitZone zone) {
    const MapData map = shots::rangeMap(distance + 512.0f);
    World world;
    shots::startPlaying(world, map, loadout::configOf(gun.character));
    placeOnGround(world, shots::kShooter, {distance * -0.5f, 0.0f, 24.0f});
    placeOnGround(world, shots::kTarget, {distance * 0.5f, 0.0f, 24.0f});
    loadout::takeInHand(world, weaponSlot);
    signature::setHealth(world, shots::kTarget, signature::kToughHealth);
    UserCmd cmd =
        shots::shotCmd(world, shots::kShooter, shots::targetPoint(world, shots::kTarget, zone));
    if (weaponSlot == kSignatureSlot && gun.row().kind == WeaponKind::Charge) {
        setCharge(world, gun.row().chargeTicks);
        cmd.buttons = 0;
    }
    advance(world, shots::kShooter, cmd);
    constexpr int kMostFlightTicks = 200;
    for (int n = 0; n < kMostFlightTicks && shots::eventsOf(world, EventType::Damage).empty();
         ++n) {
        advance(world);
    }
    return signature::damageTo(world, shots::kTarget); // the sum of the pellets
}

// The ticks from the first to the last hit that takes the full health.
std::int32_t ticksToKill(std::int32_t damage, const WeaponRow &row) {
    REQUIRE(damage > 0);
    const std::int32_t hits = (kFullHealth + damage - 1) / damage;
    return (hits - 1) * (row.fireInterval + row.chargeTicks);
}

} // namespace

// Criterion R1. The state hash holds the IDs, so this case alone names them.
TEST_CASE("tables: the names and the IDs of the characters 6 to 11 and the columns of a kind") {
    constexpr std::size_t kFirst = 6;
    REQUIRE(characterTable().size() >= kFirst + kNames.size());
    for (std::size_t index = 0; index < kNames.size(); ++index) {
        const std::size_t id = kFirst + index;
        CAPTURE(id);
        const CharacterRow row = characterTable()[id];
        CHECK(std::string(row.codeName) == std::string(kNames[index]));
        CHECK(std::size_t{row.signatureWeapon} == id + 1);
        CHECK(std::size_t{row.movementSkill} == 3 * id);
        CHECK(std::size_t{row.controlSkill} == 3 * id + 1);
        CHECK(std::size_t{row.protectSkill} == 3 * id + 2);
        CHECK(row.draftWeight == 1.0f);
        CHECK_FALSE(row.model.empty());
    }
    for (std::size_t id = 0; id < weaponTable().size(); ++id) {
        CAPTURE(id);
        CHECK((weaponTable()[id].chargeTicks > 0) ==
              (weaponTable()[id].kind == WeaponKind::Charge));
    }
    CHECK(coilGun().row().kind == WeaponKind::Charge);
    CHECK(stinger().row().kind == WeaponKind::Hitscan);
    CHECK(handCannon().row().kind == WeaponKind::Hitscan);
    CHECK(dartGun().row().kind == WeaponKind::Projectile);
    CHECK(chokeGun().row().kind == WeaponKind::Hitscan);
    CHECK(thumper().row().kind == WeaponKind::Projectile);
    CHECK(chokeGun().row().pelletCount > 1);
    CHECK(dartGun().row().splashRadius == 0.0f);
    CHECK(thumper().row().splashRadius > 0.0f);
}

// Criterion R1 (PLAN 14).
TEST_CASE("tables: no two characters share a delivery and effect pair in one category") {
    std::set<std::tuple<int, int, int>> pairs;
    for (const SkillRow &row : skillTable()) {
        pairs.insert({static_cast<int>(row.category), static_cast<int>(row.delivery),
                      static_cast<int>(row.effect)});
    }
    CHECK(pairs.size() == skillTable().size());
    CHECK(skillTable().size() == characterTable().size() * std::size_t{kSkillsPerCharacter});
}

// Criterion R2 (PLAN 8, the targets for time to kill): body hits, from the first hit to the kill.
TEST_CASE("time to kill: each fast signature weapon beats the base weapon at its own distance "
          "(table: 4 weapons)") {
    struct Row {
        Gun gun;
        float distance;
    };
    const auto middleOf = [](const Gun &gun) {
        return (gun.row().botRangeMin + gun.row().botRangeMax) * 0.5f;
    };
    const std::vector<Row> rows = {
        {coilGun(), 1700.0f},
        {stinger(), stinger().row().botRangeMax * 0.5f},
        {dartGun(), middleOf(dartGun())},
        {chokeGun(), middleOf(chokeGun())},
    };
    for (const Row &row : rows) {
        CAPTURE(row.gun.name);
        const std::int32_t own = ticksToKill(
            damageOf(row.gun, kSignatureSlot, row.distance, HitZone::Body), row.gun.row());
        const std::int32_t base = ticksToKill(
            damageOf(row.gun, kBaseSlot, row.distance, HitZone::Body), shots::baseRow());
        CHECK(own < base);
    }
}

// Criterion R2: how many hits the three heavy weapons need.
TEST_CASE("hits to kill: the coil gun and the thumper need two and the hand cannon one at the "
          "head") {
    for (const HitZone zone : {HitZone::Head, HitZone::Body, HitZone::Legs}) {
        CAPTURE(zone);
        const std::int32_t damage = damageOf(coilGun(), kSignatureSlot, 1700.0f, zone);
        CHECK(damage < kFullHealth);
        CHECK(2 * damage >= kFullHealth);
    }
    // The eye is `falloffStart` or a little less from the head box in front of it.
    const float distance = handCannon().row().falloffStart;
    const std::int32_t head = damageOf(handCannon(), kSignatureSlot, distance, HitZone::Head);
    CHECK(head == kFullHealth); // it kills, and one shield point more saves the victim
    CHECK(damageOf(handCannon(), kSignatureSlot, distance, HitZone::Body) < kFullHealth);

    const std::int32_t direct = damageOf(thumper(), kSignatureSlot, 450.0f, HitZone::Body);
    CHECK(direct < kFullHealth);
    CHECK(2 * direct >= kFullHealth);
}
