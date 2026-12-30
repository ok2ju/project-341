#pragma once

#include "core/pcg32.h"
#include "sim/limits.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <type_traits>

namespace p341 {

// The player box, relative to the origin (PLAN 5).
inline constexpr glm::vec3 kPlayerMins{-15.0f, -15.0f, -24.0f};
inline constexpr glm::vec3 kPlayerMaxs{15.0f, 15.0f, 32.0f};
inline constexpr float kPlayerCrouchMaxZ = 16.0f;

// The top corner of the player box, relative to the origin.
constexpr glm::vec3 playerMaxs(bool crouched) {
    return {kPlayerMaxs.x, kPlayerMaxs.y, crouched ? kPlayerCrouchMaxZ : kPlayerMaxs.z};
}

// The head box and the height that splits the legs from the body, for a standing player, relative
// to the origin (PLAN 5) [tune]. `hitVolumes` gives them for a crouched player too.
inline constexpr glm::vec3 kHeadMins{-7.0f, -7.0f, 18.0f};
inline constexpr glm::vec3 kHeadMaxs{7.0f, 7.0f, kPlayerMaxs.z};
inline constexpr float kLegSplitZ = -2.0f;

inline constexpr int kWeaponSlots = 2; // PLAN 8, the weapons that every character carries
// The values of `UserCmd::weapon` and `PlayerState::weaponSlot`. Slot n has the index n - 1 in
// `magazine` and `reserve`.
inline constexpr uint8_t kBaseSlot = 1;
inline constexpr uint8_t kSignatureSlot = 2;
inline constexpr int kSkillsPerCharacter = 3;     // PLAN 14, one per `SkillCategory`
inline constexpr int kFullHealth = 100;           // PLAN 8, the health of every character
inline constexpr float kFootstepDistance = 96.0f; // [tune], ground travel per Footstep event

enum class MatchPhase : uint8_t { Freeze, Playing, RoundEnd, MatchEnd };

enum class RoundResult : uint8_t { None, TeamA, TeamB, Draw }; // None: no round has ended yet

// The snapshot of the simulation (ADR 6.6). World::hash reads its raw bytes, so a padding byte is
// an error here. When a new field leaves a gap, resize `reserved`.
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(error : 4820)
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic error "-Wpadded"
#endif

// Degrees that recoil adds to the view angles of a shot (PLAN 8).
struct RecoilOffset {
    float pitch = 0.0f;
    float yaw = 0.0f;
};

// A timed effect of a skill on one player (PLAN 14). {} = none runs.
struct TimedEffect {
    int32_t ticksLeft = 0;
    uint8_t skill = kNone;             // the skill ID
    std::array<uint8_t, 3> reserved{}; // always zero
};

// An area of a skill (PLAN 14), a sphere with the radius of the row. With the delivery `Line` it is
// a strip: a box around the line from `origin` to `origin` + `way`, as far as the radius to each
// side, up and down. {} = a free place.
struct Area {
    glm::vec3 origin{0.0f};            // the centre of a sphere, the start of a strip
    int32_t ticksLeft = 0;             // above 0 = active
    uint8_t owner = kNone;             // the slot of the user
    uint8_t skill = kNone;             // the skill ID
    std::array<uint8_t, 2> reserved{}; // always zero
    glm::vec3 way{0.0f};               // of a strip, level, to its far end. Zero for a sphere
};

// A shot of the kind `Projectile` in flight (PLAN 8). {} = a free place.
struct Projectile {
    glm::vec3 origin{0.0f};
    glm::vec3 velocity{0.0f};
    int32_t ticksLeft = 0;             // moves left, above 0 = active
    uint8_t owner = kNone;             // the slot of the shooter
    uint8_t weapon = kNone;            // the weapon ID
    std::array<uint8_t, 2> reserved{}; // always zero
};

struct PlayerState {
    glm::vec3 origin{0.0f};
    glm::vec3 velocity{0.0f};
    float yaw = 0.0f;              // degrees, from the last command
    float pitch = 0.0f;            // degrees, from the last command
    float footstepDistance = 0.0f; // ground travel since the last Footstep event
    int32_t health = 0;
    int32_t shield = 0;      // absorbs damage before health
    int32_t refireTimer = 0; // ticks until the next shot is allowed
    int32_t reloadTimer = 0; // ticks until the reload ends, 0 = no reload runs
    int32_t switchTimer = 0; // ticks until the switch ends, 0 = no switch runs
    int32_t zoomTimer = 0;   // ticks until the zoom is active, 0 = no zoom-in runs
    std::array<int32_t, kWeaponSlots> magazine{}; // shots in it. Index 0 is weapon slot 1
    std::array<int32_t, kWeaponSlots> reserve{};  // spare shots, kInfiniteReserve = infinite
    RecoilOffset recoilOffset;
    // Ticks until each skill is ready. The index is the `SkillCategory`.
    std::array<int32_t, kSkillsPerCharacter> cooldowns{};
    TimedEffect gravityEffect;
    TimedEffect shieldEffect; // its end takes the shield. A shield without it does not expire
    TimedEffect healEffect;
    TimedEffect tetherEffect;
    TimedEffect speedEffect;
    TimedEffect reductionEffect;
    TimedEffect slowEffect; // of a trigger. A slow area has no field here
    TimedEffect airEffect;
    glm::vec3 tetherPoint{0.0f}; // where a running tether pulls to
    int32_t beamShots = 0;    // of the running beam. A tick without a shot of a beam sets it to 0
    int32_t chargeTimer = 0;  // of the weapon in hand, 0 to `chargeTicks`. Charge only
    int32_t kills = 0;        // of the match, a round start keeps them
    int32_t deaths = 0;       // of the match, a round start keeps them
    uint16_t lastButtons = 0; // the buttons of the last command
    bool active = false;
    bool grounded = false;
    bool crouched = false;
    bool onJumpPad = false;            // the player box overlapped a jump pad after the last tick
    bool alive = false;                // a dead player does not move and blocks nobody
    uint8_t character = kNone;         // the ID, kNone = no character
    uint8_t weaponSlot = kBaseSlot;    // in hand. It changes when a switch ends
    uint8_t pendingSlot = 0;           // the slot that the running switch brings, 0 = none runs
    bool zoomed = false;               // the zoom is active
    std::array<uint8_t, 1> reserved{}; // always zero. Fills the struct up to 4-byte alignment
};

struct WorldState {
    uint64_t tick = 0; // 0 after load, +1 per tick
    Pcg32 rng;
    // Ticks that the current phase has run. `Freeze` with 0 is the state before the first tick of
    // a round, in every config.
    int32_t phaseTimer = 0;
    int32_t roundTimer = 0;                        // Playing ticks of this round
    std::array<int32_t, kTeamCount> roundsWon{};   // the score
    std::array<int32_t, kTeamCount> zoneCounter{}; // ticks that each team held the zone
    MatchPhase phase = MatchPhase::Freeze;
    RoundResult lastResult = RoundResult::None; // of the last round that ended
    uint8_t sideOfTeamA = 0;                    // 0 or 1. Team B is on the other side
    bool zoneUnlocked = false;                  // the zone has unlocked in this round
    uint8_t zoneHolder = kNone; // the team whose counter gained on the last Playing tick, or kNone
    // Always zero. With the five bytes above it fills 8 bytes, the alignment of the struct.
    std::array<uint8_t, 3> reserved{};
    std::array<PlayerState, kMaxPlayers> players{};
    std::array<Area, kMaxAreas> areas{};
    std::array<Projectile, kMaxProjectiles> projectiles{};
};

#ifdef _MSC_VER
#pragma warning(pop)
#else
#pragma GCC diagnostic pop
#endif

static_assert(std::is_trivially_copyable_v<WorldState>);

} // namespace p341
