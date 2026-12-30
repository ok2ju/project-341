#pragma once

// Helpers for the tests of T16: the name of a sound, a cue as text and its check, events with every
// field filled, the sample events of each event type, a state with two placed players, the path of
// an asset, and the fields of a WAV file. The maps, the player helpers, the shot helpers and the
// weapon helpers come from the locked folders of T06, T07, T12 and T13 (plan.md, Interface).

#include <doctest/doctest.h>

#include "audio/audio.h"
#include "audio/sounds.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T06-player-movement/fixture_maps.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"
#include "acceptance/T13-spread-recoil-and-reload/weapons.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <ostream>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace cues {

// The slots of the tests. Slot 0 and slot 1 are team A, slot 5 is team B. `kView` is the view slot
// of every row that names no other.
inline constexpr int kSlot0 = 0;
inline constexpr int kSlot1 = 1;
inline constexpr int kSlot5 = 5;
inline constexpr int kView = kSlot0;

// `pos` and `pos2` of every event of `eventOf`, and the origins of slot 0 and slot 5 in
// `placedState`. The four points differ, so a cue at the wrong one shows.
inline constexpr glm::vec3 kPos{300.0f, -200.0f, 40.0f};
inline constexpr glm::vec3 kPos2{-1024.0f, 37.0f, 80.0f};
inline constexpr glm::vec3 kSlot0Origin{-96.0f, 64.0f, 24.0f};
inline constexpr glm::vec3 kSlot5Origin{96.0f, -64.0f, 24.0f};

// The 12 values of `EventType` in the order of the enum (ADR 6.7).
inline constexpr std::array<p341::EventType, 12> kEventTypes{
    p341::EventType::Jump,     p341::EventType::Land,         p341::EventType::Footstep,
    p341::EventType::JumpPad,  p341::EventType::WeaponSwitch, p341::EventType::WeaponFire,
    p341::EventType::Impact,   p341::EventType::Damage,       p341::EventType::Death,
    p341::EventType::SkillUse, p341::EventType::ZoneUnlock,   p341::EventType::MatchPhase,
};

inline const char *name(p341::SoundId sound) {
    switch (sound) {
    case p341::SoundId::Jump:
        return "Jump";
    case p341::SoundId::Land:
        return "Land";
    case p341::SoundId::Footstep:
        return "Footstep";
    case p341::SoundId::JumpPad:
        return "JumpPad";
    case p341::SoundId::WeaponSwitch:
        return "WeaponSwitch";
    case p341::SoundId::FireHitscan:
        return "FireHitscan";
    case p341::SoundId::FirePenetrating:
        return "FirePenetrating";
    case p341::SoundId::FireProjectile:
        return "FireProjectile";
    case p341::SoundId::FireBeam:
        return "FireBeam";
    case p341::SoundId::FireCharge:
        return "FireCharge";
    case p341::SoundId::EffectArea:
        return "EffectArea";
    case p341::SoundId::EffectBurst:
        return "EffectBurst";
    case p341::SoundId::EffectBeam:
        return "EffectBeam";
    case p341::SoundId::EffectTint:
        return "EffectTint";
    case p341::SoundId::Hit:
        return "Hit";
    case p341::SoundId::Death:
        return "Death";
    case p341::SoundId::Explosion:
        return "Explosion";
    case p341::SoundId::ZoneUnlock:
        return "ZoneUnlock";
    case p341::SoundId::RoundStart:
        return "RoundStart";
    case p341::SoundId::RoundEnd:
        return "RoundEnd";
    }
    return "?";
}

} // namespace cues

// doctest prints a sound by name in a failed check.
namespace p341 {

inline std::ostream &operator<<(std::ostream &out, SoundId sound) {
    return out << cues::name(sound);
}

} // namespace p341

namespace cues {

// --- Cues ----------------------------------------------------------------------------------------

// A positional cue of `sound` at `pos`.
inline p341::SoundCue at(p341::SoundId sound, glm::vec3 pos) {
    return {.sound = sound, .positional = true, .pos = pos};
}

// A cue of `sound` that is not positional. Its `pos` is zero (plan.md, Interface).
inline p341::SoundCue plain(p341::SoundId sound) {
    return {.sound = sound, .positional = false, .pos = glm::vec3(0.0f)};
}

// "Hit plain at 0 0 0", "Jump positional at 300 -200 40" or "no cue".
inline std::string text(const std::optional<p341::SoundCue> &cue) {
    if (!cue) {
        return "no cue";
    }
    return std::string(name(cue->sound)) + (cue->positional ? " positional at " : " plain at ") +
           movement::vec(cue->pos);
}

// `actual` is `expected`: both empty, or the same sound, the same flag and the same point. The
// points are compared exactly: a cue copies its point from the event or from the state.
inline void checkCue(const std::optional<p341::SoundCue> &actual,
                     const std::optional<p341::SoundCue> &expected) {
    const std::string got = text(actual);
    const std::string wanted = text(expected);
    CAPTURE(got);
    CAPTURE(wanted);
    CHECK(actual.has_value() == expected.has_value());
    if (!actual || !expected) {
        return;
    }
    CHECK(actual->sound == expected->sound);
    CHECK(actual->positional == expected->positional);
    const bool isSamePoint = actual->pos == expected->pos;
    CHECK(isSamePoint);
}

// The cues that `soundCue` gives for `events`, in their order.
inline std::vector<p341::SoundCue> cuesOf(std::span<const p341::GameEvent> events,
                                          const p341::WorldState &state, int viewSlot) {
    std::vector<p341::SoundCue> found;
    for (const p341::GameEvent &event : events) {
        if (const std::optional<p341::SoundCue> cue = p341::soundCue(event, state, viewSlot)) {
            found.push_back(*cue);
        }
    }
    return found;
}

// --- Events and the state ------------------------------------------------------------------------

// An event of `type` about the slot `player`. Every other field is filled too: `pos` is `kPos`
// and `pos2` is `kPos2`, also for a type that carries no point in `sim` (ADR 6.7). So a cue that
// reads a field outside its rule shows.
inline p341::GameEvent eventOf(p341::EventType type, int player, int other = p341::kNone,
                               int param = 0) {
    return {.type = type,
            .player = static_cast<std::uint8_t>(player),
            .other = static_cast<std::uint8_t>(other),
            .param = static_cast<std::uint8_t>(param),
            .zone = p341::HitZone::Body,
            .amount = 20.0f,
            .pos = kPos,
            .pos2 = kPos2};
}

// The MatchPhase event of `phase`, as `sim` emits it: no slot, the phase in `param`.
inline p341::GameEvent phaseEvent(p341::MatchPhase phase) {
    return eventOf(p341::EventType::MatchPhase, p341::kNone, p341::kNone, static_cast<int>(phase));
}

// A default state with slot 0 at `kSlot0Origin` and slot 5 at `kSlot5Origin`.
inline p341::WorldState placedState() {
    p341::WorldState state{};
    p341::PlayerState &slot0 = state.players[static_cast<std::size_t>(kSlot0)];
    p341::PlayerState &slot5 = state.players[static_cast<std::size_t>(kSlot5)];
    slot0.active = true;
    slot0.origin = kSlot0Origin;
    slot5.active = true;
    slot5.origin = kSlot5Origin;
    return state;
}

// The sample events of `type` for the view slot 0. For `Impact` the table gives no cue to any of
// them. For every other type it gives a cue to each of them. In a Damage and a Death, `player` is
// the victim and `other` is the attacker. The `param` 0 of a SkillUse is a valid skill.
inline std::vector<p341::GameEvent> sampleEvents(p341::EventType type) {
    switch (type) {
    case p341::EventType::Jump:
    case p341::EventType::Land:
    case p341::EventType::Footstep:
    case p341::EventType::JumpPad:
    case p341::EventType::WeaponSwitch:
        return {eventOf(type, kSlot5), eventOf(type, kSlot0)};
    case p341::EventType::WeaponFire:
        return {eventOf(type, kSlot5, p341::kNone, p341::kBaseWeapon),
                eventOf(type, kSlot0, p341::kNone, p341::kBaseWeapon)};
    case p341::EventType::Impact:
        return {eventOf(type, kSlot5), eventOf(type, kSlot5, kSlot0), eventOf(type, kSlot0),
                eventOf(type, kSlot0, kSlot5)};
    case p341::EventType::Damage:
        return {eventOf(type, kSlot5, kSlot0)};
    case p341::EventType::Death:
        return {eventOf(type, kSlot5, kSlot0), eventOf(type, kSlot0, kSlot5)};
    case p341::EventType::SkillUse:
        return {eventOf(type, kSlot5), eventOf(type, kSlot0)};
    case p341::EventType::ZoneUnlock:
        return {eventOf(type, p341::kNone)};
    case p341::EventType::MatchPhase:
        return {phaseEvent(p341::MatchPhase::Playing), phaseEvent(p341::MatchPhase::RoundEnd)};
    }
    return {};
}

// The first sample event of every event type: 12 events. Every one but the Impact gives a cue.
inline std::vector<p341::GameEvent> oneEventPerType() {
    std::vector<p341::GameEvent> events;
    for (const p341::EventType type : kEventTypes) {
        events.push_back(sampleEvents(type).front());
    }
    return events;
}

// --- Files ---------------------------------------------------------------------------------------

// The path of `file` of a table row under the asset folder.
inline std::filesystem::path assetPath(std::string_view file) {
    return std::filesystem::path(P341_ASSET_DIR) / std::filesystem::path(file);
}

// A path as UTF-8 text, as `Audio::init` takes it.
inline std::string utf8(const std::filesystem::path &path) {
    const std::u8string text = path.u8string();
    return {text.begin(), text.end()};
}

// The bytes of a file. Empty when the file does not open.
inline std::optional<std::string> fileBytes(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// What the header of a WAV file says. A missing part keeps its zero.
struct WavInfo {
    bool isRiffWave = false; // "RIFF", a size, "WAVE"
    bool hasFormat = false;  // a "fmt " chunk of 16 bytes or more
    int format = 0;          // 1 = PCM
    int channels = 0;
    int sampleRate = 0;
    int bits = 0;              // per sample
    bool hasData = false;      // a "data" chunk
    std::size_t dataBytes = 0; // of the data chunk, at most what the file holds after its header
};

// Reads the chunks of `bytes`. Numbers are little-endian.
inline WavInfo wavInfo(const std::string &bytes) {
    const auto isTag = [&bytes](std::size_t offset, std::string_view tag) {
        return offset + tag.size() <= bytes.size() &&
               std::string_view(bytes).substr(offset, tag.size()) == tag;
    };
    const auto number = [&bytes](std::size_t offset, std::size_t size) {
        std::uint32_t value = 0;
        for (std::size_t index = 0; index < size && offset + index < bytes.size(); ++index) {
            const auto byte = static_cast<unsigned char>(bytes[offset + index]);
            value |= static_cast<std::uint32_t>(byte) << (8U * index);
        }
        return value;
    };

    WavInfo info;
    info.isRiffWave = isTag(0, "RIFF") && isTag(8, "WAVE");
    if (!info.isRiffWave) {
        return info;
    }
    std::size_t offset = 12;
    while (offset + 8 <= bytes.size()) {
        const std::size_t size = number(offset + 4, 4);
        const std::size_t body = offset + 8;
        if (isTag(offset, "fmt ") && size >= 16 && body + 16 <= bytes.size()) {
            info.hasFormat = true;
            info.format = static_cast<int>(number(body, 2));
            info.channels = static_cast<int>(number(body + 2, 2));
            info.sampleRate = static_cast<int>(number(body + 4, 4));
            info.bits = static_cast<int>(number(body + 14, 2));
        } else if (isTag(offset, "data")) {
            info.hasData = true;
            info.dataBytes = std::min(size, bytes.size() - body);
        }
        offset = body + size + size % 2; // a chunk of odd size has one pad byte
    }
    return info;
}

} // namespace cues
