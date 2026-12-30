#pragma once

#include "sim/game_event.h"
#include "sim/skill.h"
#include "sim/weapon.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace p341 {

// Which sound an event plays (PLAN 10, ADR 10). Nothing here needs an audio device.

// The value of a sound is its row in `soundTable`.
enum class SoundId : uint8_t {
    Jump,
    Land,
    Footstep,
    JumpPad,
    WeaponSwitch,
    FireHitscan,
    FirePenetrating,
    FireProjectile,
    FireBeam,
    FireCharge,
    EffectArea,
    EffectBurst,
    EffectBeam,
    EffectTint,
    Hit,
    Death,
    Explosion,
    ZoneUnlock,
    RoundStart,
    RoundEnd,
};
inline constexpr int kSoundCount = 20;

struct SoundRow {
    SoundId id;
    std::string_view file; // "sounds/<name>.wav", under the asset folder
};

// One row per sound, in the order of the enum. `tools/gen_sounds.py` writes the files.
std::span<const SoundRow> soundTable();

struct EventSoundRow {
    EventType type;
    // Why the type has no sound, or why most weapons give it none. Empty for every other type, also
    // when `soundCue` skips some of its events.
    std::string_view reason;
};

// One row per event type, in the order of the enum. `soundCue` holds the sounds themselves.
std::span<const EventSoundRow> eventSoundTable();

// The sound of a shot depends on the kind of the weapon, never on the weapon.
SoundId fireSound(WeaponKind kind);

// The sound of a skill depends on its effect kind, never on the skill.
SoundId effectSound(EffectKind kind);

struct SoundCue {
    SoundId sound = SoundId::Jump;
    bool positional = false;
    glm::vec3 pos{0.0f}; // zero when not positional
};

// The sound that `event` plays for the player of `viewSlot`, or none. `state` is the state after
// the tick of the event. The own sounds of the view slot are not positional: the listener is the
// blended eye and the event is at the tick position, so they would pan while the player strafes.
std::optional<SoundCue> soundCue(const GameEvent &event, const WorldState &state, int viewSlot);

// Percent (PLAN 10 "Settings").
inline constexpr int kMaxMasterVolume = 100;
inline constexpr int kDefaultMasterVolume = 80;

// The gain of a master volume in percent, which is limited to 0 to 100.
float masterGain(int percent);

} // namespace p341
