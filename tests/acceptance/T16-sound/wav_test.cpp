#include <doctest/doctest.h>

#include "cues.h"

#include <cstddef>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>

using namespace p341;
using namespace cues;

// Criterion R3, the rules of `soundTable` in plan.md, and the worry "two rows share a file".
TEST_CASE("wav: the sound table has one row per sound, in the order of the enum, and no file "
          "twice") {
    // RoundEnd is the last value of the enum.
    REQUIRE(kSoundCount == static_cast<int>(SoundId::RoundEnd) + 1);
    const std::span<const SoundRow> table = soundTable();
    REQUIRE(table.size() == static_cast<std::size_t>(kSoundCount));

    std::set<std::string_view> files;
    for (std::size_t index = 0; index < table.size(); ++index) {
        const std::string file(table[index].file);
        CAPTURE(index);
        CAPTURE(file);
        CHECK(static_cast<std::size_t>(table[index].id) == index);
        CHECK(table[index].file.starts_with("sounds/"));
        CHECK(table[index].file.ends_with(".wav"));
        files.insert(table[index].file);
    }
    CHECK(files.size() == table.size());
}

// Criterion R3 (PLAN 10 "16-bit 48 kHz WAV", committed), and the worry "a WAV file is stereo or
// 44100 Hz or 8 bit or empty". The numbers are the requirement. The test reads the committed files
// of the asset folder and runs no generator.
TEST_CASE("wav: every sound file is mono 16-bit 48 kHz PCM and holds 1 sample to 2 seconds") {
    const std::size_t bytesPerSample = 2;
    const std::size_t twoSeconds = 2U * 48000U * bytesPerSample;
    const std::span<const SoundRow> table = soundTable();
    REQUIRE(table.size() == static_cast<std::size_t>(kSoundCount));

    for (const SoundRow &row : table) {
        const std::string file(row.file);
        CAPTURE(file);
        const std::optional<std::string> bytes = fileBytes(assetPath(row.file));
        CHECK(bytes.has_value());
        if (!bytes) {
            continue;
        }
        const WavInfo wav = wavInfo(*bytes);
        CHECK(wav.isRiffWave);
        CHECK(wav.hasFormat);
        CHECK(wav.format == 1);
        CHECK(wav.channels == 1);
        CHECK(wav.sampleRate == 48000);
        CHECK(wav.bits == 16);
        CHECK(wav.hasData);
        CHECK(wav.dataBytes >= bytesPerSample);
        CHECK(wav.dataBytes <= twoSeconds);
        CHECK(wav.dataBytes % bytesPerSample == 0U);
    }
}
