#include "looks.h"

#include "audio/sounds.h"

#include "acceptance/T16-sound/cues.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>

using namespace p341;
using namespace looks;

namespace {

constexpr std::array<EffectKind, 4> kKinds{EffectKind::AreaVolume, EffectKind::Burst,
                                           EffectKind::Beam, EffectKind::Tint};

} // namespace

// Criterion A2 (decision 488), and the worry "a skill has no effect or no sound or the wrong
// colour".
TEST_CASE("skill rows: every skill has an effect kind and a colour of its own and a sound (table: "
          "each skill)") {
    std::set<std::string> colours;
    for (const std::uint8_t skill : skillIds()) {
        CAPTURE(int{skill});
        const SkillRow row = skills::skillRow(skill);
        CHECK(std::count(kKinds.begin(), kKinds.end(), row.effectKind) == 1);
        CAPTURE(movement::vec(row.colour));
        CHECK(glm::all(glm::greaterThanEqual(row.colour, glm::vec3(0.0f))));
        CHECK(glm::all(glm::lessThanEqual(row.colour, glm::vec3(1.0f))));
        CHECK(row.colour != glm::vec3(0.0f));
        CHECK(colours.insert(movement::vec(row.colour)).second);

        const auto sound = static_cast<std::size_t>(effectSound(row.effectKind));
        REQUIRE(sound < soundTable().size());
        const std::string file(soundTable()[sound].file);
        CAPTURE(file);
        CHECK(cues::fileBytes(cues::assetPath(file)).has_value());
    }
}

// Criteria A2 and R12: one sound per effect kind (PLAN 10). The rules for the format are those of
// T16.
TEST_CASE("effect sounds: the four kinds have four sounds of their own (table: 4 kinds)") {
    CHECK(effectSound(EffectKind::AreaVolume) == SoundId::EffectArea);
    CHECK(effectSound(EffectKind::Burst) == SoundId::EffectBurst);
    CHECK(effectSound(EffectKind::Beam) == SoundId::EffectBeam);
    CHECK(effectSound(EffectKind::Tint) == SoundId::EffectTint);

    const std::size_t bytesPerSample = 2;
    const std::size_t twoSeconds = 2U * 48000U * bytesPerSample;
    for (const EffectKind kind : kKinds) {
        CAPTURE(looks::name(kind));
        const auto index = static_cast<std::size_t>(effectSound(kind));
        REQUIRE(index < soundTable().size());
        const SoundRow row = soundTable()[index];
        CHECK(row.id == effectSound(kind));
        const std::optional<std::string> bytes = cues::fileBytes(cues::assetPath(row.file));
        REQUIRE(bytes.has_value());
        const cues::WavInfo wav = cues::wavInfo(*bytes);
        CHECK(wav.isRiffWave);
        CHECK(wav.format == 1);
        CHECK(wav.channels == 1);
        CHECK(wav.sampleRate == 48000);
        CHECK(wav.bits == 16);
        CHECK(wav.dataBytes >= bytesPerSample);
        CHECK(wav.dataBytes <= twoSeconds);
        // No other sound has the same bytes.
        for (const SoundRow &other : soundTable()) {
            if (other.id != row.id) {
                CAPTURE(std::string(other.file));
                CHECK(cues::fileBytes(cues::assetPath(other.file)) != bytes);
            }
        }
    }
}

// Criterion R12 (decision 490).
TEST_CASE("cue: a skill plays the sound of its kind plain for its user and at the user for anyone "
          "else (table: each skill with 2 users and 2 view slots)") {
    const WorldState state = cues::placedState();
    for (const std::uint8_t skill : skillIds()) {
        const SoundId sound = effectSound(skills::skillRow(skill).effectKind);
        for (const int user : {cues::kSlot0, cues::kSlot5}) {
            for (const int viewSlot : {cues::kSlot0, cues::kSlot5}) {
                CAPTURE(int{skill});
                CAPTURE(user);
                CAPTURE(viewSlot);
                const GameEvent event = skillUse(skill, cues::kPos, cues::kPos2, user);
                cues::checkCue(soundCue(event, state, viewSlot),
                               user == viewSlot ? cues::plain(sound) : cues::at(sound, cues::kPos));
            }
        }
    }
    for (const std::uint8_t skill : unknownSkills()) {
        CAPTURE(int{skill});
        cues::checkCue(soundCue(skillUse(skill, cues::kPos, cues::kPos2), state, cues::kSlot5),
                       std::nullopt);
    }
    for (const EventSoundRow &row : eventSoundTable()) {
        if (row.type == EventType::SkillUse) {
            CHECK(row.reason == "");
        }
    }
}
