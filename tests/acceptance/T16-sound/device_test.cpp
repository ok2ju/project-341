#include <doctest/doctest.h>

#include "cues.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace cues;

namespace {

// The number of cues of `events` for the view slot 0, as `started()` counts them.
std::int64_t cueCount(const std::vector<GameEvent> &events, const WorldState &state) {
    return static_cast<std::int64_t>(cuesOf(events, state, kView).size());
}

bool contains(const std::string &message, const std::string &part) {
    return message.find(part) != std::string::npos;
}

} // namespace

// Criterion A2 (decision 121): the device that fails to open is `AudioDevice::Fail`. With the
// worries "the Fail device still counts a started sound or init reports a failed start" and "the
// Fail test passes only because the events give no cue". The first row is an `Audio` before
// `init`, which has no open device either.
TEST_CASE("device: with no open device the audio takes events and starts no sound (table: "
          "before init and Fail)") {
    const WorldState state = placedState();
    const std::vector<GameEvent> events = oneEventPerType();
    // The events are not silent by themselves: every one but the Impact and the SkillUse
    // gives a cue.
    REQUIRE(cueCount(events, state) == static_cast<std::int64_t>(events.size()) - 2);

    struct Row {
        std::string name;
        bool isStarted; // `init` with `AudioDevice::Fail`
    };
    const std::vector<Row> rows = {{"before init", false}, {"Fail", true}};
    for (const Row &row : rows) {
        CAPTURE(row.name);
        Audio audio;
        if (row.isStarted) {
            const AudioStart start = audio.init(P341_ASSET_DIR, AudioDevice::Fail);
            CAPTURE(start.message);
            CHECK(start.ok);
            CHECK(start.message.empty());
        }
        CHECK_FALSE(audio.deviceOpen());
        CHECK(audio.started() == 0);

        audio.setListener(kSlot0Origin, glm::vec3(1.0f, 0.0f, 0.0f));
        audio.setMasterVolume(50);
        audio.tick(events, state, kView);
        audio.tick(events, state, kSlot5);
        audio.tick(std::span<const GameEvent>(), state, kView);

        CHECK(audio.started() == 0);
        CHECK_FALSE(audio.deviceOpen());
        CHECK(audio.masterVolume() == 50);
    }
}

// Criterion A2, the contrast, and the worry "the Null contrast starts fewer sounds than cues". The
// null backend of miniaudio needs no hardware. The same events as above start one sound per cue.
TEST_CASE("device: with the null device the audio starts one sound per cue") {
    const WorldState state = placedState();
    const std::vector<GameEvent> events = oneEventPerType();
    const std::int64_t cues = cueCount(events, state);
    REQUIRE(cues == static_cast<std::int64_t>(events.size()) - 2);
    REQUIRE(cues <= kMaxVoices); // a test stays inside the voice pool (plan.md, Interface)

    Audio audio;
    const AudioStart start = audio.init(P341_ASSET_DIR, AudioDevice::Null);
    CAPTURE(start.message);
    REQUIRE(start.ok);
    CHECK(start.message.empty());
    REQUIRE(audio.deviceOpen());
    CHECK(audio.started() == 0);

    audio.setListener(kSlot0Origin, glm::vec3(1.0f, 0.0f, 0.0f));
    audio.tick(events, state, kView);
    CHECK(audio.started() == cues);

    // An event with no cue and a tick with no event start nothing.
    const GameEvent impact = sampleEvents(EventType::Impact).front();
    audio.tick(std::span<const GameEvent>(&impact, 1), state, kView);
    audio.tick(std::span<const GameEvent>(), state, kView);
    CHECK(audio.started() == cues);
}

// Criterion R5 (choice 8 of plan.md), and the worries "a missing sound file passes with an open
// device" and "a missing file fails the start with no device". The folder is new and empty. Each
// `Audio` gets one `init`.
TEST_CASE("device: a sound file that does not load fails the start but only with an open "
          "device") {
    REQUIRE_FALSE(soundTable().empty());
    const std::string firstFile(soundTable().front().file);
    const std::filesystem::path folder =
        std::filesystem::temp_directory_path() / "p341_T16_no_sounds";
    std::filesystem::remove_all(folder);
    REQUIRE(std::filesystem::create_directories(folder));
    const std::string assetDir = utf8(folder);

    {
        // No `sounds` folder: the first row is the first file that is missing.
        Audio audio;
        const AudioStart start = audio.init(assetDir, AudioDevice::Null);
        CAPTURE(start.message);
        CHECK_FALSE(start.ok);
        CHECK(contains(start.message, firstFile));
        CHECK_FALSE(audio.deviceOpen());
    }
    {
        // The same folder with no device: no file is read, so the start is good.
        Audio audio;
        const AudioStart start = audio.init(assetDir, AudioDevice::Fail);
        CAPTURE(start.message);
        CHECK(start.ok);
        CHECK(start.message.empty());
        CHECK_FALSE(audio.deviceOpen());
    }
    {
        // The file of the first row exists and holds text, not a WAV file.
        const std::filesystem::path file = folder / std::filesystem::path(firstFile);
        std::filesystem::create_directories(file.parent_path());
        std::ofstream(file) << "this is not a sound\n";
        REQUIRE(std::filesystem::is_regular_file(file));

        Audio audio;
        const AudioStart start = audio.init(assetDir, AudioDevice::Null);
        CAPTURE(start.message);
        CHECK_FALSE(start.ok);
        CHECK(contains(start.message, firstFile));
        CHECK_FALSE(audio.deviceOpen());
    }
    std::filesystem::remove_all(folder);
}
