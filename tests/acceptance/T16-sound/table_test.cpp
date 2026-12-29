#include <doctest/doctest.h>

#include "cues.h"

#include <cstddef>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

using namespace p341;
using namespace cues;

// Criterion A1, and the worries "an event type has no row and the test still passes on a short
// table", "a row has both a sound and a reason or neither", "the table says sound and soundCue
// gives none" and "a cue names a sound with no file". The loop runs over the 12 types of the test,
// not over the rows of the table.
TEST_CASE("table: every event type has a sound or a listed reason for none (table: the 12 "
          "event types)") {
    // MatchPhase is the last value of the enum, so `kEventTypes` holds every type.
    REQUIRE(kEventTypes.size() == static_cast<std::size_t>(EventType::MatchPhase) + 1U);
    const std::span<const EventSoundRow> table = eventSoundTable();
    REQUIRE(table.size() == kEventTypes.size());
    const std::span<const SoundRow> sounds = soundTable();
    const WorldState state = placedState();

    for (std::size_t index = 0; index < kEventTypes.size(); ++index) {
        const EventType type = kEventTypes[index];
        const std::string typeName = shots::name(type);
        CAPTURE(typeName);
        const EventSoundRow &row = table[index];
        CHECK(std::string(shots::name(row.type)) == typeName);

        // Only Impact and SkillUse have a reason: Impact by choice 1 of the plan of T16, SkillUse
        // until T29 adds its sounds.
        const bool hasReason = !row.reason.empty();
        CHECK(hasReason == (type == EventType::Impact || type == EventType::SkillUse));

        // A row with a reason gives no cue for any sample event of its type. A row with no reason
        // gives a cue for each of them.
        const std::vector<GameEvent> samples = sampleEvents(type);
        REQUIRE_FALSE(samples.empty());
        for (std::size_t sample = 0; sample < samples.size(); ++sample) {
            CAPTURE(sample);
            const std::optional<SoundCue> cue = soundCue(samples[sample], state, kView);
            const std::string got = text(cue);
            CAPTURE(got);
            CHECK(cue.has_value() != hasReason);
            if (!cue) {
                continue;
            }
            // The sound of the cue has a row in `soundTable()`, and the row has a file.
            const auto id = static_cast<std::size_t>(cue->sound);
            const bool hasSoundRow = id < sounds.size();
            CHECK(hasSoundRow);
            if (hasSoundRow) {
                CHECK(sounds[id].id == cue->sound);
                CHECK(std::filesystem::is_regular_file(assetPath(sounds[id].file)));
            }
        }
    }
}
