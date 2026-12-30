#include "audio/sounds.h"

#include "sim/limits.h"
#include "sim/weapon.h"

#include <algorithm>
#include <array>
#include <cstddef>

namespace p341 {

namespace {

constexpr std::array<SoundRow, kSoundCount> kSoundTable{
    {
        {.id = SoundId::Jump, .file = "sounds/jump.wav"},
        {.id = SoundId::Land, .file = "sounds/land.wav"},
        {.id = SoundId::Footstep, .file = "sounds/footstep.wav"},
        {.id = SoundId::JumpPad, .file = "sounds/jump_pad.wav"},
        {.id = SoundId::WeaponSwitch, .file = "sounds/weapon_switch.wav"},
        {.id = SoundId::FireHitscan, .file = "sounds/fire_hitscan.wav"},
        {.id = SoundId::FirePenetrating, .file = "sounds/fire_penetrating.wav"},
        {.id = SoundId::FireProjectile, .file = "sounds/fire_projectile.wav"},
        {.id = SoundId::FireBeam, .file = "sounds/fire_beam.wav"},
        {.id = SoundId::FireCharge, .file = "sounds/fire_charge.wav"},
        {.id = SoundId::EffectArea, .file = "sounds/effect_area.wav"},
        {.id = SoundId::EffectBurst, .file = "sounds/effect_burst.wav"},
        {.id = SoundId::EffectBeam, .file = "sounds/effect_beam.wav"},
        {.id = SoundId::EffectTint, .file = "sounds/effect_tint.wav"},
        {.id = SoundId::Hit, .file = "sounds/hit.wav"},
        {.id = SoundId::Death, .file = "sounds/death.wav"},
        {.id = SoundId::Explosion, .file = "sounds/explosion.wav"},
        {.id = SoundId::ZoneUnlock, .file = "sounds/zone_unlock.wav"},
        {.id = SoundId::RoundStart, .file = "sounds/round_start.wav"},
        {.id = SoundId::RoundEnd, .file = "sounds/round_end.wav"},
    },
};

constexpr std::array<EventSoundRow, 12> kEventSoundTable{
    {
        {.type = EventType::Jump, .reason = ""},
        {.type = EventType::Land, .reason = ""},
        {.type = EventType::Footstep, .reason = ""},
        {.type = EventType::JumpPad, .reason = ""},
        {.type = EventType::WeaponSwitch, .reason = ""},
        {.type = EventType::WeaponFire, .reason = ""},
        {
            .type = EventType::Impact,
            .reason = "only a weapon with splash makes a sound where it hits",
        },
        {.type = EventType::Damage, .reason = ""},
        {.type = EventType::Death, .reason = ""},
        {.type = EventType::SkillUse, .reason = ""},
        {.type = EventType::ZoneUnlock, .reason = ""},
        {.type = EventType::MatchPhase, .reason = ""},
    },
};

SoundCue plainCue(SoundId sound) { return {.sound = sound}; }

// A sound that the player of `slot` makes at `pos`.
SoundCue playerCue(SoundId sound, int slot, glm::vec3 pos, int viewSlot) {
    if (slot == viewSlot) {
        return plainCue(sound);
    }
    return {.sound = sound, .positional = true, .pos = pos};
}

std::optional<SoundCue> fireCue(const GameEvent &event, int viewSlot) {
    const std::span<const WeaponRow> weapons = weaponTable();
    if (event.param >= weapons.size()) {
        return std::nullopt;
    }
    return playerCue(fireSound(weapons[event.param].kind), event.player, event.pos, viewSlot);
}

std::optional<SoundCue> skillCue(const GameEvent &event, int viewSlot) {
    const std::span<const SkillRow> skills = skillTable();
    if (event.param >= skills.size()) {
        return std::nullopt;
    }
    return playerCue(effectSound(skills[event.param].effectKind), event.player, event.pos,
                     viewSlot);
}

// The event has no position, so the sound is where the victim is.
std::optional<SoundCue> deathCue(const GameEvent &event, const WorldState &state, int viewSlot) {
    if (event.player >= kMaxPlayers) {
        return std::nullopt;
    }
    const glm::vec3 origin = state.players[static_cast<std::size_t>(event.player)].origin;
    return playerCue(SoundId::Death, event.player, origin, viewSlot);
}

// The explosion of a weapon with splash. The shooter hears it from its place too, not at the ear.
std::optional<SoundCue> impactCue(const GameEvent &event) {
    const std::span<const WeaponRow> weapons = weaponTable();
    if (event.param >= weapons.size() || weapons[event.param].splashRadius <= 0.0f) {
        return std::nullopt;
    }
    return SoundCue{.sound = SoundId::Explosion, .positional = true, .pos = event.pos2};
}

// The attacker alone hears a hit, as it alone sees the hit marker. A beam hits on every tick, so
// its hits sound only on the ticks of its WeaponFire.
std::optional<SoundCue> hitCue(const GameEvent &event, const WorldState &state, int viewSlot) {
    const int victim = event.player;
    const int attacker = event.other;
    if (attacker != viewSlot || victim == viewSlot) {
        return std::nullopt;
    }
    const int32_t beamShots = state.players[static_cast<std::size_t>(attacker)].beamShots;
    if (beamShots > 0 && (beamShots - 1) % kBeamEventTicks != 0) {
        return std::nullopt;
    }
    return plainCue(SoundId::Hit);
}

std::optional<SoundCue> phaseCue(uint8_t phase) {
    if (phase == static_cast<uint8_t>(MatchPhase::Playing)) {
        return plainCue(SoundId::RoundStart);
    }
    if (phase == static_cast<uint8_t>(MatchPhase::RoundEnd)) {
        return plainCue(SoundId::RoundEnd);
    }
    return std::nullopt;
}

} // namespace

std::span<const SoundRow> soundTable() { return kSoundTable; }

std::span<const EventSoundRow> eventSoundTable() { return kEventSoundTable; }

SoundId fireSound(WeaponKind kind) {
    switch (kind) {
    case WeaponKind::Hitscan:
        return SoundId::FireHitscan;
    case WeaponKind::Penetrating:
        return SoundId::FirePenetrating;
    case WeaponKind::Projectile:
        return SoundId::FireProjectile;
    case WeaponKind::Beam:
        return SoundId::FireBeam;
    case WeaponKind::Charge:
        return SoundId::FireCharge;
    }
    return SoundId::FireHitscan; // no other value exists
}

SoundId effectSound(EffectKind kind) {
    switch (kind) {
    case EffectKind::AreaVolume:
        return SoundId::EffectArea;
    case EffectKind::Burst:
        return SoundId::EffectBurst;
    case EffectKind::Beam:
        return SoundId::EffectBeam;
    case EffectKind::Tint:
        return SoundId::EffectTint;
    }
    return SoundId::EffectArea; // no other value exists
}

std::optional<SoundCue> soundCue(const GameEvent &event, const WorldState &state, int viewSlot) {
    // No `default`, so that a new event type without a case does not build on macOS.
    switch (event.type) {
    case EventType::Jump:
        return playerCue(SoundId::Jump, event.player, event.pos, viewSlot);
    case EventType::Land:
        return playerCue(SoundId::Land, event.player, event.pos, viewSlot);
    case EventType::Footstep:
        return playerCue(SoundId::Footstep, event.player, event.pos, viewSlot);
    case EventType::JumpPad:
        return playerCue(SoundId::JumpPad, event.player, event.pos, viewSlot);
    case EventType::WeaponSwitch:
        return playerCue(SoundId::WeaponSwitch, event.player, event.pos, viewSlot);
    case EventType::WeaponFire:
        return fireCue(event, viewSlot);
    case EventType::SkillUse:
        return skillCue(event, viewSlot);
    case EventType::Impact:
        return impactCue(event);
    case EventType::Damage:
        return hitCue(event, state, viewSlot);
    case EventType::Death:
        return deathCue(event, state, viewSlot);
    case EventType::ZoneUnlock:
        return plainCue(SoundId::ZoneUnlock);
    case EventType::MatchPhase:
        return phaseCue(event.param);
    }
    return std::nullopt;
}

float masterGain(int percent) {
    return static_cast<float>(std::clamp(percent, 0, kMaxMasterVolume)) /
           static_cast<float>(kMaxMasterVolume);
}

} // namespace p341
