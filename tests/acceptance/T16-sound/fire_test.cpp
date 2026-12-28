#include <doctest/doctest.h>

#include "cues.h"

#include <cstddef>
#include <initializer_list>
#include <set>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace shots;
using namespace cues;

// Criterion R2 (PLAN 10 "One sound per weapon kind", choice 2 of plan.md), and the worry "two
// weapon kinds share one fire sound".
TEST_CASE("fire: each weapon kind has a fire sound of its own (table: the 5 kinds)") {
    struct Row {
        std::string name;
        WeaponKind kind;
        SoundId sound;
    };
    const std::vector<Row> rows = {
        {"Hitscan", WeaponKind::Hitscan, SoundId::FireHitscan},
        {"Penetrating", WeaponKind::Penetrating, SoundId::FirePenetrating},
        {"Projectile", WeaponKind::Projectile, SoundId::FireProjectile},
        {"Beam", WeaponKind::Beam, SoundId::FireBeam},
        {"Charge", WeaponKind::Charge, SoundId::FireCharge},
    };
    std::set<SoundId> distinct;
    for (const Row &row : rows) {
        CAPTURE(row.name);
        CHECK(fireSound(row.kind) == row.sound);
        distinct.insert(fireSound(row.kind));
    }
    CHECK(distinct.size() == rows.size());
}

// Criterion R2, and the worry "a weapon param outside the table reads past the table". The debug
// build runs with ASan, which reports a read past the table.
TEST_CASE("fire: a WeaponFire plays the sound of the kind of its weapon row, and a param "
          "outside the table plays nothing") {
    const WorldState state = placedState();
    const std::span<const WeaponRow> table = weaponTable();
    REQUIRE(table.size() > static_cast<std::size_t>(kBaseWeapon));
    REQUIRE(table.size() < 254U); // the rows below are outside the table

    for (std::size_t id = 0; id < table.size(); ++id) {
        CAPTURE(id);
        const SoundId sound = fireSound(table[id].kind);
        const int param = static_cast<int>(id);
        checkCue(soundCue(eventOf(EventType::WeaponFire, kSlot5, kNone, param), state, kView),
                 at(sound, kPos));
        checkCue(soundCue(eventOf(EventType::WeaponFire, kSlot0, kNone, param), state, kView),
                 plain(sound));
    }

    // The first ID after the table, and the two highest values of a param. 255 is `kNone`.
    for (const std::size_t id : {table.size(), std::size_t{254}, std::size_t{255}}) {
        CAPTURE(id);
        const int param = static_cast<int>(id);
        checkCue(soundCue(eventOf(EventType::WeaponFire, kSlot5, kNone, param), state, kView),
                 std::nullopt);
        checkCue(soundCue(eventOf(EventType::WeaponFire, kSlot0, kNone, param), state, kView),
                 std::nullopt);
    }
}

// Criterion R2, the real path: the events of one shot of the world, as `app` hands them to
// `audio`. Slot 0 shoots slot 5 in the body from about 256 units. The shot does not kill.
TEST_CASE("fire: one shot of the world gives one fire cue at the eye of the shooter") {
    weapons::PlayingWorld round;
    World &world = round.world;
    placeDuel(world);
    shootAt(world, kShooter, targetPoint(world, kTarget, HitZone::Body));
    REQUIRE(eventTypes(world) == "WeaponFire Impact Damage");
    REQUIRE(playerOf(world, kTarget).alive);
    const SoundId fire = fireSound(baseRow().kind);

    // The view of the target: the shot of the other slot is at the eye of the shooter. The Impact
    // and the damage that the view slot takes have no sound.
    const std::vector<SoundCue> heard = cuesOf(world.events(), world.state(), kTarget);
    REQUIRE(heard.size() == 1U);
    const std::string cue = text(heard.front());
    const std::string eye = movement::vec(eyeOf(world, kShooter));
    CAPTURE(cue);
    CAPTURE(eye);
    CHECK(heard.front().sound == fire);
    CHECK(heard.front().positional);
    CHECK(isNearPoint(heard.front().pos, eyeOf(world, kShooter)));

    // The view of the shooter: its own shot and the hit sound, in the order of the events. Neither
    // is positional.
    const std::vector<SoundCue> own = cuesOf(world.events(), world.state(), kShooter);
    REQUIRE(own.size() == 2U);
    checkCue(own[0], plain(fire));
    checkCue(own[1], plain(SoundId::Hit));
}
