#pragma once

#include "bots/perception.h"
#include "core/pcg32.h"
#include "sim/limits.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/weapon.h"
#include "sim/world.h"

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

namespace p341 {

inline constexpr int kMinDifficulty = 1;
inline constexpr int kMaxDifficulty = 5;
inline constexpr int kSightGapTicks = kTickRate; // [tune], 1 s without sight: a new reaction
inline constexpr int kBurstPauseTicks = 38;      // [tune], 0.3 s, rounded up
inline constexpr float kFireAngle = 2.0f;        // [tune], degrees from the wanted view
inline constexpr int kAimErrorTicks = 38;        // PLAN 9: 0.3 s, rounded up
inline constexpr float kStopSpreadMove = 0.02f;  // PLAN 9 [tune]: above it, the bot stops to shoot
inline constexpr float kZoomDistance = 900.0f;   // PLAN 9 [tune]: the bot zooms beyond it
inline constexpr int kStrafeMinTicks = 50;       // PLAN 9: 0.4 s
inline constexpr int kStrafeMaxTicks = 150;      // PLAN 9: 1.2 s
inline constexpr float kStrafeLookAhead = 64.0f; // units, how far a strafe looks for a drop

// One row of the difficulty table (PLAN 9) [tune].
struct DifficultyRow {
    int reactionTicks;        // from the first sight of an enemy, rounded up
    float turnSpeed;          // degrees per second
    float aimError;           // degrees, the standard deviation of each axis
    float headAim;            // the share of the bursts at the head box, 0 to 1
    float recoilCompensation; // the share of the recoil that the bot takes from its aim, 0 to 1
    int burstShots;
    float skillUse; // the chance that a bot uses a skill whose trigger is true, 0 to 1
};

// A `difficulty` outside 1 to 5 gives the nearest row.
const DifficultyRow &difficultyRow(int difficulty);

// The shots of one burst with the weapon `row`. A weapon that is faster than the base weapon and
// not a `Beam` gets the burst of the table times the whole factor between the two intervals.
int burstShots(const WeaponRow &row, const DifficultyRow &difficulty);

// Two independent normal numbers with the mean 0: x yaw, y pitch, in degrees. Draws two numbers.
glm::vec2 drawAimError(Pcg32 &rng, float deviation);

// True with the probability `share`. Draws one number.
bool drawHeadAim(Pcg32 &rng, float share);

inline constexpr float kMinViewDistance = 1.0f; // units, a nearer point gives no direction

// The view of `player` to `point`, from its eye. A point less than `kMinViewDistance` away
// horizontally keeps the view of the player.
ViewAngles viewToPoint(const PlayerState &player, glm::vec3 point);

// The turn from one view to another: x yaw, the short way, and y pitch, in degrees.
glm::vec2 turnBetween(ViewAngles from, ViewAngles to);

struct ProjectileAim {
    glm::vec3 point; // where the projectile meets the enemy
    ViewAngles view; // to get there, without error and recoil
};

// The aim of a `Projectile` row at `target`, with the lead of two steps and the lower arc (PLAN 9
// "Gunplay"). With splash it is the feet of a grounded enemy. `isHead` counts only for a row with
// no splash. Nothing when no angle reaches the point.
std::optional<ProjectileAim> projectileAim(const PlayerState &player, const WeaponRow &row,
                                           const Belief &target, bool isHead);

// The slot of the weapon that a bot uses for a target at `distance` units (PLAN 9 "Weapon choice"):
// kSignatureSlot when the player has such a weapon with ammunition and the distance is in its
// range, else kBaseSlot.
uint8_t chooseWeaponSlot(const PlayerState &player, float distance);

// The slot of the weapon in use: the one in hand, or during a switch the new one.
uint8_t weaponSlotInUse(const PlayerState &player);

// Who moves the bot.
enum class Footwork : uint8_t {
    Goal,   // the bot moves as its goal says
    Stand,  // no movement but the yield command
    Strafe, // left and right across the view
};

// The aiming stage of a bot (ADR 9, PLAN 9 "Gunplay"): the reaction, the target, the view, the
// bursts, the reload, the weapon, the zoom and the strafe. It knows enemies only by the beliefs.
class Gunner {
  public:
    // Forgets everything. `Bot` also calls it at each round start.
    void reset(int newSlot);

    // Reads the state and the events of the last tick. Call it once per tick for a living player,
    // before `act`. `fightSlot` is the enemy of the goal Fight, or -1.
    //
    // The target is that enemy when the bot sees it, else the nearest visible one. An enemy is a
    // target only after its reaction: `reactionTicks` calls from its first sight, and again after
    // kSightGapTicks calls without sight. `row` is the row of the weapon in use.
    Footwork plan(const World &world, const WeaponRow &row, const DifficultyRow &difficulty,
                  std::span<const Belief> beliefs, int fightSlot, Pcg32 &rng);

    // The command of the next tick. `movement` is the command of the PathFollower for the current
    // yaw of the player. Its direction in the world stays the same while the view turns, and it
    // wins over the strafe. `idleView` is the view to turn to with no target. `skillView` is the
    // view of a skill and wins over both: the bot then fires only when its weapon aims well too.
    //
    // With the kind `Charge` it holds fire until the charge is full, and the shot is the release.
    // It keeps a full charge until it can shoot, also with no target.
    UserCmd act(const World &world, const UserCmd &movement, ViewAngles idleView,
                std::optional<ViewAngles> skillView = std::nullopt);

    // True when the bot may act on the visible enemy of `enemySlot`: its reaction is over. Valid
    // after `plan`.
    bool hasReacted(int enemySlot) const;

    int target() const { return targetSlot; }        // the enemy that the bot aims at, -1: none
    bool aimsAtHead() const { return isHeadBurst; }  // of the current burst
    glm::vec2 aimError() const { return error; }     // degrees: x yaw, y pitch
    ViewAngles wantedView() const { return wanted; } // of the last `act`, without a skill

  private:
    // What the bot knows of the sight of one enemy, in calls of `plan`.
    struct Sight {
        int reactionAge = -1; // since the start of the reaction, -1: not seen in this round
        int hiddenCalls = 0;  // in a row without sight
    };

    void updateSights(std::span<const Belief> beliefs);
    const Belief *chooseTarget(const PlayerState &player, std::span<const Belief> beliefs,
                               int fightSlot) const;
    void moveError(float deviation, Pcg32 &rng);
    void countShots(const World &world);
    void planStrafe(const World &world, const PlayerState &player, Pcg32 &rng);

    int slot = -1;
    std::array<Sight, kMaxTeamSize> sights{}; // by enemy slot % kMaxTeamSize
    int reactionTicks = 0;                    // of the difficulty of the last `plan`

    // The aim. `error` goes in a straight line from `errorFrom` to `errorTo`.
    int targetSlot = -1;
    ViewAngles wanted{.yaw = 0.0f, .pitch = 0.0f};
    float turnLimit = 0.0f; // degrees per tick
    glm::vec2 error{0.0f};
    glm::vec2 errorFrom{0.0f};
    glm::vec2 errorTo{0.0f};
    int errorCalls = -1; // since `errorFrom`, -1: no draw yet

    // The burst.
    bool hasBurst = false;
    bool isHeadBurst = false;
    int shotsOfBurst = 0;
    uint64_t lastShotTick = 0; // valid with shotsOfBurst above 0

    // The decisions of the last `plan`.
    bool canFire = false;     // but for the view and the speed
    bool isCharging = false;  // the weapon has the kind `Charge`
    bool isCharged = false;   // and its charge is full
    bool keepsCharge = false; // no switch and no reload ends it
    bool wantsReload = false;
    bool mustStop = false; // to shoot
    bool canZoom = false;  // but for the movement and the speed
    uint8_t request = 0;   // the `weapon` of the command
    float strafe = 0.0f;   // the `right` of the command: 1, -1 or 0 for none

    float strafeSide = 0.0f; // 1 or -1, 0: no strafe yet
    int strafeCalls = 0;     // left on this side
};

} // namespace p341
