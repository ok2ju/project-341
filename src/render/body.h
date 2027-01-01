#pragma once

#include "render/model_file.h"
#include "render/pose.h"
#include "sim/limits.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace p341 {

// The body model of the players and its motion (PLAN 10, "Characters"). Nothing here needs a window
// or reads a clock: one seed, one tick and one `alpha` give one pose. render/models.h has the place
// and the colour of a player.

enum class BodyState : uint8_t {
    Idle,
    RunForward,
    RunBack,
    RunLeft,
    RunRight,
    Air,
    CrouchIdle,
    CrouchMove,
};
inline constexpr int kBodyStateCount = 8;

inline constexpr float kIdleSpeed = 20.0f;   // units per second [tune]: a player runs from here
inline constexpr float kMinClipRate = 0.5f;  // [tune]
inline constexpr float kMaxClipRate = 2.0f;  // [tune]
inline constexpr float kBlendSeconds = 0.1f; // [tune]
inline constexpr float kSpineShare = 0.3f;   // [tune], of the view pitch

// The rules for a body model file. The tests of T51 check them.
inline constexpr float kTeamShare = 0.6f;  // [tune], the least share of the surface
inline constexpr float kBodyMargin = 4.0f; // [tune], units around the hit boxes
inline constexpr float kHeadMargin = 3.0f; // [tune], units between the two head centres

inline constexpr std::string_view kTeamMaterial = "team";
inline constexpr std::string_view kAccentMaterial = "accent"; // the look row has its colour
inline constexpr std::string_view kHeadBone = "Head";
inline constexpr std::string_view kHandBone = "hand_r"; // it holds the weapon
inline constexpr std::string_view kHoldClip = "hold";

struct ClipRow {
    std::string_view clip;
    float speed = 0.0f; // units per second that the clip was made for. 0: the clip does not move
};
const ClipRow &clipRow(BodyState state);

// In MatchEnd a player stands still but keeps its velocity, so its speed counts as 0 there. An
// exact diagonal run is forward or back.
BodyState bodyState(const PlayerState &player, MatchPhase phase);

float clipRate(const ClipRow &row, float speed); // 1 for a clip that does not move
float blendShare(float seconds);                 // of the new pose, this long after a change

// In assets/models/. The first is that of every player.
std::span<const std::string_view> bodyFiles();

struct Body {
    Model model;
    std::array<int, kBodyStateCount> clips{}; // by BodyState: an index into model.clips
    Pose hold;
    // What playerBones and weaponInHand need, found once by name. Indices into model.bones.
    std::array<int, 3> spine{};
    std::array<int, 2> upperArms{};
    std::array<glm::mat4, 2> upperArmHolds{}; // from each of them to the model in the hold pose
    std::array<bool, kMaxBones> isArm{};      // by bone: a clavicle or a bone below it
    int hand = 0;                             // kHandBone
    glm::mat4 heldHand{1.0f};                 // from it to the model in the hold pose
};

struct BodyResult {
    bool ok = false;
    std::string message; // empty when ok
    Body body;
};

// Reads a body model. A file that does not load, or has no clip of a state, no hold clip or no bone
// that the pose or the weapon in hand needs, is an error. The message names its path, which is
// UTF-8.
BodyResult loadBody(std::string_view path);

struct PlayerMotion {
    bool isLiving = false; // in the last tick
    BodyState state = BodyState::Idle;
    float phase = 0.0f;                 // 0 to 1, of the clip
    float phaseStep = 0.0f;             // of the last tick
    float blendSeconds = kBlendSeconds; // since the last change of state
    Pose from;                          // what the blend starts from
};

struct BodyMotions {
    std::array<PlayerMotion, kMaxPlayers> players{}; // by slot
};

// Call it once after each tick, with the state after it.
void tickBodies(BodyMotions &motions, const Body &body, const WorldState &state);

// The bones of the model of `slot`, from each bone to the model, with the hold pose and the pitch
// of the view. `alpha` goes from the tick before (0) to the last tick (1). Before the first tick of
// a life the pose is that of its start.
BoneMatrices playerBones(const Body &body, const BodyMotions &motions, const WorldState &current,
                         int slot, float alpha);

} // namespace p341
