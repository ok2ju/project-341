#include <doctest/doctest.h>

#include "signature.h"

#include "audio/audio.h"

#include "acceptance/T16-sound/cues.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace cues;

// Criterion R16 (night choice 7), and the worries "a hit sound plays once per pellet" and "the
// limit of one hit sound also stops the fire or the death sound or the next tick". `started` counts
// the sounds. The null device needs no hardware.
TEST_CASE("sound: the pellets of a tick start one hit sound and every other sound still plays "
          "(table: 6 ticks in a row)") {
    const int pellets = signature::scatterGun().pelletCount;
    REQUIRE(pellets > 1);
    const GameEvent fire = eventOf(EventType::WeaponFire, kSlot0, kNone, kBaseWeapon);
    const GameEvent hit = eventOf(EventType::Damage, kSlot5, kSlot0);
    const GameEvent otherHit = eventOf(EventType::Damage, kSlot0, kSlot5); // not of the view slot
    const GameEvent death = eventOf(EventType::Death, kSlot5, kSlot0);

    std::vector<GameEvent> hits;
    for (int pellet = 0; pellet < pellets; ++pellet) {
        hits.push_back(hit);
    }
    std::vector<GameEvent> shot{fire};
    shot.insert(shot.end(), hits.begin(), hits.end());
    shot.push_back(death);
    // The death stands between two hits, as when a pellet kills and the next one hits another
    // enemy.
    const std::vector<GameEvent> killFirst{fire, hit, death, hit, hit, death, fire};

    struct Row {
        std::string name;
        std::vector<GameEvent> events;
        std::int64_t sounds;
    };
    const std::vector<Row> rows = {
        {"every pellet hits", hits, 1},
        {"the next tick", hits, 1},
        {"a shot with a kill", shot, 3},
        {"hits after a death", killFirst, 5},
        {"hits of another player", {otherHit, otherHit}, 0},
        {"one hit after those", {otherHit, hit}, 1},
    };
    std::int64_t total = 0;
    for (const Row &row : rows) {
        total += row.sounds;
    }
    REQUIRE(total <= kMaxVoices); // no sound is dropped for a missing voice

    Audio audio;
    const AudioStart start = audio.init(P341_ASSET_DIR, AudioDevice::Null);
    CAPTURE(start.message);
    REQUIRE(start.ok);
    REQUIRE(audio.deviceOpen());
    const WorldState state = placedState();
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const std::int64_t before = audio.started();
        audio.tick(row.events, state, kView);
        CHECK(audio.started() - before == row.sounds);
    }
}
