#include "roster.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;

namespace {

// The damage of one shot at a player `distance` units away that aims at `zone`, in a world of its
// own. The slot in hand is `weaponSlot` of `gun`.
std::int32_t damageOf(const Gun &gun, std::uint8_t weaponSlot, float distance, HitZone zone) {
    const MapData map = shots::rangeMap(distance + 512.0f);
    World world;
    shots::startPlaying(world, map, loadout::configOf(gun.character));
    placeOnGround(world, shots::kShooter, {distance * -0.5f, 0.0f, 24.0f});
    placeOnGround(world, shots::kTarget, {distance * 0.5f, 0.0f, 24.0f});
    loadout::takeInHand(world, weaponSlot);
    signature::setHealth(world, shots::kTarget, kToughHealth);
    shots::shootAt(world, shots::kShooter, shots::targetPoint(world, shots::kTarget, zone));
    constexpr int kMostFlightTicks = 200;
    for (int n = 0; n < kMostFlightTicks && shots::eventsOf(world, EventType::Damage).empty();
         ++n) {
        advance(world);
    }
    const GameEvent damage = shots::theEvent(world, EventType::Damage);
    REQUIRE(int{damage.player} == shots::kTarget);
    return static_cast<std::int32_t>(damage.amount);
}

// The ticks from the first to the last hit that takes the full health.
std::int32_t ticksToKill(std::int32_t damage, const WeaponRow &row) {
    REQUIRE(damage > 0);
    const std::int32_t hits = (kFullHealth + damage - 1) / damage;
    return (hits - 1) * row.fireInterval;
}

} // namespace

// Criterion R1. The state hash holds the IDs, so this case alone names them.
TEST_CASE("tables: the names and the IDs of the characters 0 to 5 and the columns of a kind") {
    REQUIRE(characterTable().size() >= kNames.size());
    for (std::size_t id = 0; id < kNames.size(); ++id) {
        CAPTURE(id);
        const CharacterRow row = characterTable()[id];
        CHECK(std::string(row.codeName) == std::string(kNames[id]));
        CHECK(std::size_t{row.signatureWeapon} == id + 1);
        CHECK(std::size_t{row.movementSkill} == 3 * id);
        CHECK(std::size_t{row.controlSkill} == 3 * id + 1);
        CHECK(std::size_t{row.protectSkill} == 3 * id + 2);
        CHECK(row.draftWeight == 1.0f);
        CHECK_FALSE(row.model.empty());
    }
    int triggers = 0;
    for (std::size_t id = 0; id < skillTable().size(); ++id) {
        CAPTURE(id);
        const bool isTrigger = skillTable()[id].effect == SkillEffect::SlowTrigger;
        CHECK((skillTable()[id].triggerTicks > 0) == isTrigger);
        triggers += isTrigger ? 1 : 0;
    }
    CHECK(triggers >= 1);
    for (std::size_t id = 0; id < weaponTable().size(); ++id) {
        CAPTURE(id);
        const WeaponRow row = weaponTable()[id];
        CHECK((row.projectileSpeed > 0.0f) == (row.kind == WeaponKind::Projectile));
        CHECK((row.beamRange > 0.0f) == (row.kind == WeaponKind::Beam));
    }
    CHECK(rail().row().kind == WeaponKind::Penetrating);
    CHECK(launcher().row().kind == WeaponKind::Projectile);
    CHECK_FALSE(launcher().row().gravity);
    CHECK(lobber().row().kind == WeaponKind::Projectile);
    CHECK(lobber().row().gravity);
    CHECK(lance().row().kind == WeaponKind::Beam);
}

// Criterion R2 (PLAN 8, the targets for time to kill): body hits only.
TEST_CASE("time to kill: each fast signature weapon beats the base weapon at its own distance "
          "(table)") {
    struct Row {
        Gun gun;
        std::vector<float> distances;
    };
    const auto rangeOf = [](const Gun &gun) {
        const WeaponRow row = gun.row();
        constexpr float kNearest = 48.0f; // two boxes with a gap between them
        return std::vector<float>{std::max(row.botRangeMin, kNearest),
                                  (row.botRangeMin + row.botRangeMax) * 0.5f, row.botRangeMax};
    };
    const std::vector<Row> rows = {
        {rail(), {1600.0f}},
        {launcher(), rangeOf(launcher())},
        {lance(), rangeOf(lance())},
    };
    for (const Row &row : rows) {
        CAPTURE(row.gun.name);
        for (const float distance : row.distances) {
            CAPTURE(distance);
            const std::int32_t own = ticksToKill(
                damageOf(row.gun, kSignatureSlot, distance, HitZone::Body), row.gun.row());
            const std::int32_t base = ticksToKill(
                damageOf(row.gun, kBaseSlot, distance, HitZone::Body), shots::baseRow());
            CHECK(own < base);
        }
    }
    CHECK(damageOf(rail(), kSignatureSlot, 1600.0f, HitZone::Head) < kFullHealth);
    CHECK(damageOf(rail(), kSignatureSlot, 1600.0f, HitZone::Body) * 2 >= kFullHealth);
}
