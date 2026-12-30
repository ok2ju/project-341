#include "roster.h"

#include "audio/sounds.h"

#include "acceptance/T16-sound/cues.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;

// Criterion R31: the explosion and the hits of a beam.

TEST_CASE("sound: an impact with splash is an explosion at its place for every player (table: each "
          "weapon and 3 listeners)") {
    const WorldState state = cues::placedState();
    std::vector<std::uint8_t> weapons = {kNone};
    for (std::size_t id = 0; id <= weaponTable().size(); ++id) { // the last one has no row
        weapons.push_back(static_cast<std::uint8_t>(id));
    }
    int withSplash = 0;
    for (const std::uint8_t weapon : weapons) {
        const bool hasSplash =
            weapon < weaponTable().size() && weaponTable()[weapon].splashRadius > 0.0f;
        withSplash += hasSplash ? 1 : 0;
        for (const int listener : {cues::kSlot0, cues::kSlot1, cues::kSlot5}) { // slot 0 shoots
            for (const int other : {int{kNone}, cues::kSlot5}) {
                CAPTURE(int{weapon});
                CAPTURE(listener);
                CAPTURE(other);
                const GameEvent event =
                    cues::eventOf(EventType::Impact, cues::kSlot0, other, weapon);
                cues::checkCue(soundCue(event, state, listener),
                               hasSplash ? std::optional(cues::at(SoundId::Explosion, cues::kPos2))
                                         : std::nullopt);
            }
        }
    }
    CHECK(withSplash >= 2); // the launcher and the lobber
}

// The worry "a beam floods the sounds". `beamShots` counts from 1, and 0 is every other weapon.
TEST_CASE("sound: the hit of a beam is heard once for each WeaponFire (table: 8 counts and 1 s of "
          "beam)") {
    for (const std::int32_t shots :
         {0, 1, 2, kBeamEventTicks, kBeamEventTicks + 1, kBeamEventTicks + 2, 2 * kBeamEventTicks,
          2 * kBeamEventTicks + 1}) {
        CAPTURE(shots);
        WorldState state = cues::placedState();
        state.players[cues::kSlot0].beamShots = shots;
        state.players[cues::kSlot5].beamShots = 2; // the victim does not count
        const GameEvent event =
            cues::eventOf(EventType::Damage, cues::kSlot5, cues::kSlot0, lance().id());
        const bool isHeard = shots == 0 || (shots - 1) % kBeamEventTicks == 0;
        cues::checkCue(soundCue(event, state, cues::kSlot0),
                       isHeard ? std::optional(cues::plain(SoundId::Hit)) : std::nullopt);
    }

    GunWorld round(lance());
    sendAwayAllBut(round.world, {kUser, kEnemy});
    placeOnGround(round.world, kEnemy, playerOf(round.world, kUser).origin + glm::vec3(150, 0, 0));
    int hits = 0;
    int damages = 0;
    int fires = 0;
    for (int tick = 0; tick < kTickRate; ++tick) {
        const glm::vec3 enemy = playerOf(round.world, kEnemy).origin;
        advance(round.world, kUser, shots::fireAt(shots::eyeOf(round.world, kUser), enemy));
        for (const SoundCue &cue : cues::cuesOf(round.world.events(), round.world.state(), kUser)) {
            hits += cue.sound == SoundId::Hit ? 1 : 0;
        }
        damages += eventCount(round.world, EventType::Damage, kEnemy);
        fires += eventCount(round.world, EventType::WeaponFire, kUser);
    }
    CHECK(hits == fires);
    CHECK(fires > 1);
    CHECK(damages > 5 * fires);
}

TEST_CASE("sound: the explosion has its own file in the format of the others") {
    const SoundRow &row = soundTable()[static_cast<std::size_t>(SoundId::Explosion)];
    CHECK(row.id == SoundId::Explosion);
    for (const SoundRow &other : soundTable()) {
        CHECK((other.id == row.id || other.file != row.file));
    }
    const std::optional<std::string> bytes = cues::fileBytes(cues::assetPath(row.file));
    REQUIRE(bytes.has_value());
    const cues::WavInfo wav = cues::wavInfo(*bytes);
    CHECK(wav.format == 1);
    CHECK(wav.channels == 1);
    CHECK(wav.sampleRate == 48000);
    CHECK(wav.bits == 16);
    CHECK(wav.dataBytes > 0U);
}
