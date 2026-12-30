#include "bots/gunner.h"

#include "bots/path_follower.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/world_state.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numbers>

namespace p341 {

namespace {

// NOLINTBEGIN(readability-magic-numbers): each value has a name, the column that it fills

// The difficulty table of PLAN 9. Every value is [tune].
constexpr std::array<DifficultyRow, kMaxDifficulty> kDifficultyRows{
    {
        {
            .reactionTicks = 75, // 600 ms
            .turnSpeed = 180.0f,
            .aimError = 8.0f,
            .headAim = 0.05f,
            .recoilCompensation = 0.0f,
            .burstShots = 12,
            .skillUse = 0.3f,
        },
        {
            .reactionTicks = 57, // 450 ms
            .turnSpeed = 270.0f,
            .aimError = 5.0f,
            .headAim = 0.15f,
            .recoilCompensation = 0.25f,
            .burstShots = 9,
            .skillUse = 0.5f,
        },
        {
            .reactionTicks = 40, // 320 ms
            .turnSpeed = 400.0f,
            .aimError = 3.0f,
            .headAim = 0.3f,
            .recoilCompensation = 0.5f,
            .burstShots = 7,
            .skillUse = 0.7f,
        },
        {
            .reactionTicks = 29, // 230 ms
            .turnSpeed = 600.0f,
            .aimError = 1.8f,
            .headAim = 0.45f,
            .recoilCompensation = 0.75f,
            .burstShots = 5,
            .skillUse = 0.85f,
        },
        {
            .reactionTicks = 20, // 160 ms
            .turnSpeed = 900.0f,
            .aimError = 1.0f,
            .headAim = 0.6f,
            .recoilCompensation = 0.9f,
            .burstShots = 4,
            .skillUse = 1.0f,
        },
    },
};

// NOLINTEND(readability-magic-numbers): the end of the table

constexpr float kFullTurn = 360.0f;
constexpr int kDropSamples = 4; // of the drop test, up to kStrafeLookAhead
constexpr float kDropSampleStep = kStrafeLookAhead / kDropSamples; // units

ViewAngles viewOf(const PlayerState &player) { return {.yaw = player.yaw, .pitch = player.pitch}; }

float speedOf(const PlayerState &player) { return glm::length(glm::vec2(player.velocity)); }

std::size_t indexOf(int slot) { return static_cast<std::size_t>(slot % kMaxTeamSize); }

// The view after a turn from `from` toward `to` by at most `limit` degrees.
ViewAngles turnToward(ViewAngles from, ViewAngles to, float limit) {
    glm::vec2 turn = turnBetween(from, to);
    const float size = glm::length(turn);
    if (size == 0.0f) {
        return from;
    }
    turn *= std::min(limit / size, 1.0f);
    return {
        .yaw = std::remainder(from.yaw + turn.x, kFullTurn),
        .pitch = std::clamp(from.pitch + turn.y, -kMaxPitch, kMaxPitch),
    };
}

// The centre of the head box or of the body box of the believed enemy.
glm::vec3 aimPoint(const Belief &belief, bool isHead) {
    const HitVolumes volumes = hitVolumes(belief.crouched);
    const glm::vec3 centre = isHead ? (volumes.headMins + volumes.headMaxs) * 0.5f
                                    : (volumes.bodyMins + volumes.bodyMaxs) * 0.5f;
    return belief.position + centre;
}

// The pitch in degrees from `eye` to `point` for a projectile of `row`: straight, or with gravity
// the lower of the two arcs. Nothing when no arc reaches the point.
std::optional<float> projectilePitch(const WeaponRow &row, glm::vec3 eye, glm::vec3 point) {
    const float far = glm::distance(glm::vec2(eye), glm::vec2(point));
    const float up = point.z - eye.z;
    if (!row.gravity || far < kMinViewDistance) {
        return glm::degrees(std::atan2(up, far));
    }
    const float square = row.projectileSpeed * row.projectileSpeed;
    const float fall = kProjectileGravity * far;
    const float root =
        (square * square) - (kProjectileGravity * ((fall * far) + (2.0f * up * square)));
    if (root < 0.0f) {
        return std::nullopt;
    }
    return glm::degrees(std::atan((square - std::sqrt(root)) / fall));
}

bool hasFullCharge(const PlayerState &player, const WeaponRow &row) {
    return row.kind == WeaponKind::Charge && player.chargeTimer == row.chargeTicks;
}

// True when the splash of a projectile at `aim` reaches the bot itself. Without gravity the map can
// stop the projectile before.
bool isSplashOnSelf(const World &world, const PlayerState &player, const WeaponRow &row,
                    glm::vec3 aim) {
    glm::vec3 impact = aim;
    if (!row.gravity) {
        const glm::vec3 eye = player.origin + glm::vec3(0.0f, 0.0f, eyeHeight(player.crouched));
        impact = traceBox(world.map(), eye, aim, glm::vec3(0.0f), glm::vec3(0.0f)).end;
    }
    const glm::vec3 nearest = glm::clamp(impact, player.origin + kPlayerMins,
                                         player.origin + playerMaxs(player.crouched));
    return row.splashRadius > 0.0f && glm::distance(impact, nearest) <= row.splashRadius;
}

// True when the floor falls by more than a step within kStrafeLookAhead units along the horizontal
// direction `direction`. The player box walks there in samples and climbs steps. A wall ends it.
bool hasDrop(const World &world, const PlayerState &player, glm::vec3 direction) {
    const MapData &map = world.map();
    const float step = world.config().move.stepHeight;
    const glm::vec3 maxs = playerMaxs(player.crouched);
    glm::vec3 origin = player.origin;
    for (int sample = 0; sample < kDropSamples; ++sample) {
        const glm::vec3 raised =
            traceBox(map, origin, origin + glm::vec3(0.0f, 0.0f, step), kPlayerMins, maxs).end;
        const Trace move =
            traceBox(map, raised, raised + (direction * kDropSampleStep), kPlayerMins, maxs);
        // A floor that is exactly one step lower is no drop.
        const float lowest = origin.z - step - (2.0f * kTraceStopDistance);
        const Trace fall =
            traceBox(map, move.end, {move.end.x, move.end.y, lowest}, kPlayerMins, maxs);
        if (fall.fraction == 1.0f) {
            return true;
        }
        if (move.fraction < 1.0f) {
            return false;
        }
        origin = fall.end;
    }
    return false;
}

} // namespace

const DifficultyRow &difficultyRow(int difficulty) {
    return kDifficultyRows[static_cast<std::size_t>(
        std::clamp(difficulty, kMinDifficulty, kMaxDifficulty) - kMinDifficulty)];
}

int burstShots(const WeaponRow &row, const DifficultyRow &difficulty) {
    if (row.kind == WeaponKind::Beam) { // its WeaponFire events already count like the base weapon
        return difficulty.burstShots;
    }
    const int factor = weaponTable()[kBaseWeapon].fireInterval / row.fireInterval;
    return difficulty.burstShots * std::max(factor, 1);
}

// The Box-Muller transform: a random direction with a length of the right distribution.
glm::vec2 drawAimError(Pcg32 &rng, float deviation) {
    const float length = deviation * std::sqrt(-2.0f * std::log(1.0f - pcg32Unit(rng)));
    const float angle = 2.0f * std::numbers::pi_v<float> * pcg32Unit(rng);
    return {length * std::cos(angle), length * std::sin(angle)};
}

bool drawHeadAim(Pcg32 &rng, float share) { return pcg32Unit(rng) < share; }

ViewAngles viewToPoint(const PlayerState &player, glm::vec3 point) {
    const glm::vec3 eye = player.origin + glm::vec3(0.0f, 0.0f, eyeHeight(player.crouched));
    const glm::vec3 way = point - eye;
    const float distance = glm::length(glm::vec2(way));
    if (distance < kMinViewDistance) {
        return viewOf(player);
    }
    return {
        .yaw = glm::degrees(std::atan2(way.y, way.x)),
        .pitch = glm::degrees(std::atan2(way.z, distance)),
    };
}

glm::vec2 turnBetween(ViewAngles from, ViewAngles to) {
    return {std::remainder(to.yaw - from.yaw, kFullTurn), to.pitch - from.pitch};
}

std::optional<ProjectileAim> projectileAim(const PlayerState &player, const WeaponRow &row,
                                           const Belief &target, bool isHead) {
    const bool hasSplash = row.splashRadius > 0.0f;
    glm::vec3 first = aimPoint(target, isHead && !hasSplash);
    if (hasSplash && target.grounded) {
        first.z = target.position.z + hitVolumes(target.crouched).bodyMins.z;
    }
    const glm::vec3 eye = player.origin + glm::vec3(0.0f, 0.0f, eyeHeight(player.crouched));
    const glm::vec3 velocity(target.velocity.x, target.velocity.y, 0.0f);
    const glm::vec3 led = first + (velocity * (glm::distance(eye, first) / row.projectileSpeed));
    const std::optional<float> ledPitch = projectilePitch(row, eye, led);
    if (!ledPitch) {
        return std::nullopt;
    }
    float way = glm::distance(eye, led);
    if (row.gravity) { // the speed along the ground is constant
        way = glm::distance(glm::vec2(eye), glm::vec2(led)) / std::cos(glm::radians(*ledPitch));
    }
    const glm::vec3 point = first + (velocity * (way / row.projectileSpeed));
    const std::optional<float> pitch = projectilePitch(row, eye, point);
    if (!pitch) {
        return std::nullopt;
    }
    return ProjectileAim{
        .point = point,
        .view = {.yaw = viewToPoint(player, point).yaw, .pitch = *pitch},
    };
}

uint8_t chooseWeaponSlot(const PlayerState &player, float distance) {
    const uint8_t weapon = weaponInSlot(player, kSignatureSlot);
    if (weapon == kNone) {
        return kBaseSlot;
    }
    const WeaponRow &row = weaponTable()[weapon];
    constexpr std::size_t kIndex = kSignatureSlot - kBaseSlot;
    const bool hasAmmo = player.magazine[kIndex] > 0 || player.reserve[kIndex] != 0;
    const bool isInRange = distance >= row.botRangeMin && distance <= row.botRangeMax;
    return hasAmmo && isInRange ? kSignatureSlot : kBaseSlot;
}

uint8_t weaponSlotInUse(const PlayerState &player) {
    return player.switchTimer > 0 ? player.pendingSlot : player.weaponSlot;
}

void Gunner::reset(int newSlot) {
    *this = Gunner{};
    slot = newSlot;
}

Footwork Gunner::plan(const World &world, const WeaponRow &row, const DifficultyRow &difficulty,
                      std::span<const Belief> beliefs, int fightSlot, Pcg32 &rng) {
    const PlayerState &player = world.state().players[static_cast<std::size_t>(slot)];
    updateSights(beliefs);
    countShots(world);
    reactionTicks = difficulty.reactionTicks;
    const Belief *target = chooseTarget(player, beliefs, fightSlot);
    targetSlot = target == nullptr ? -1 : target->slot;
    turnLimit = difficulty.turnSpeed * kTickSeconds;

    const uint8_t slotInUse = weaponSlotInUse(player);
    const float distance =
        target == nullptr ? 0.0f : glm::distance(player.origin, target->position);
    request = 0;
    if (target != nullptr && player.switchTimer == 0) {
        const uint8_t best = chooseWeaponSlot(player, distance);
        request = best == slotInUse ? uint8_t{0} : best;
    }
    const bool isSwitching = player.switchTimer > 0 || request != 0;

    const auto index = static_cast<std::size_t>(slotInUse - kBaseSlot);
    const int32_t shots = player.magazine[index];
    const bool isReloading = player.reloadTimer > 0;
    const bool seesEnemy = std::ranges::any_of(beliefs, isVisible);
    wantsReload = !isReloading && !isSwitching && player.reserve[index] != 0 &&
                  (shots == 0 || (!seesEnemy && 2 * shots < row.magazine));
    mustStop = row.spreadMove > kStopSpreadMove;
    const bool hasReload = isReloading || wantsReload;
    isCharging = row.kind == WeaponKind::Charge;
    isCharged = hasFullCharge(player, row);
    keepsCharge = !hasReload && !isSwitching;
    canFire = false;
    canZoom = false;
    strafe = 0.0f;
    if (target == nullptr) {
        return Footwork::Goal;
    }

    if (!hasBurst) {
        hasBurst = true;
        shotsOfBurst = 0;
        isHeadBurst = drawHeadAim(rng, difficulty.headAim);
    }
    moveError(difficulty.aimError, rng);
    ViewAngles aim = viewToPoint(player, aimPoint(*target, isHeadBurst));
    bool isBlocked = false;
    if (row.kind == WeaponKind::Projectile) {
        const std::optional<ProjectileAim> lead = projectileAim(player, row, *target, isHeadBurst);
        aim = lead ? lead->view : aim;
        isBlocked = !lead || isSplashOnSelf(world, player, row, lead->point);
    }
    const RecoilOffset recoil = player.recoilOffset;
    wanted = {
        .yaw = aim.yaw + error.x - (difficulty.recoilCompensation * recoil.yaw),
        .pitch = std::clamp(aim.pitch + error.y - (difficulty.recoilCompensation * recoil.pitch),
                            -kMaxPitch, kMaxPitch),
    };
    canFire = world.state().phase == MatchPhase::Playing && !hasReload && !isSwitching &&
              !isBlocked && shotsOfBurst < burstShots(row, difficulty);
    canZoom = row.zoomFov > 0.0f && distance > kZoomDistance && !hasReload && !isSwitching;

    if (fightSlot != -1 && player.grounded && (hasReload || !mustStop)) {
        planStrafe(world, player, rng);
        return Footwork::Strafe;
    }
    return mustStop && !hasReload ? Footwork::Stand : Footwork::Goal;
}

UserCmd Gunner::act(const World &world, const UserCmd &movement, ViewAngles idleView,
                    std::optional<ViewAngles> skillView) {
    const PlayerState &player = world.state().players[static_cast<std::size_t>(slot)];
    if (targetSlot == -1) {
        wanted = idleView;
    }
    const ViewAngles weaponView = turnToward(viewOf(player), wanted, turnLimit);
    const ViewAngles view =
        skillView ? turnToward(viewOf(player), *skillView, turnLimit) : weaponView;

    const bool isMoving = movement.forward != 0.0f || movement.right != 0.0f;
    glm::vec2 direction = (glm::vec2(viewForward(player.yaw, 0.0f)) * movement.forward) +
                          (glm::vec2(viewRight(player.yaw)) * movement.right);
    if (!isMoving && skillView) {
        // `planStrafe` looked for a drop across the view of the weapon, so the strafe stays there.
        direction = glm::vec2(viewRight(weaponView.yaw)) * strafe;
    }
    UserCmd cmd = moveCommand(direction, view.yaw);
    cmd.pitch = view.pitch;
    cmd.buttons = movement.buttons;
    cmd.weapon = request;
    if (!isMoving && !skillView) {
        cmd.right = strafe;
    }

    if (wantsReload) {
        cmd.buttons |= kButtonReload;
    }
    // A player moves before it shoots in one tick, so a movement would speed the shot up.
    const bool isStill =
        cmd.forward == 0.0f && cmd.right == 0.0f && speedOf(player) <= kSpreadSpeedMin;
    const bool isZooming = canZoom && isStill;
    if (isZooming) {
        cmd.buttons |= kButtonZoom;
    }
    // A shot ends the zoom, so the bot waits for it again before the next shot.
    const bool shoots = canFire && (isStill || !mustStop) && (!isZooming || player.zoomed) &&
                        glm::length(turnBetween(view, wanted)) <= kFireAngle;
    bool holdsFire = shoots;
    if (isCharged) {
        holdsFire = keepsCharge && !shoots; // the release is the shot
    } else if (isCharging) {
        holdsFire = canFire;
    }
    if (holdsFire) {
        cmd.buttons |= kButtonFire;
    }
    return cmd;
}

// Counts this call for the reaction to each enemy.
void Gunner::updateSights(std::span<const Belief> beliefs) {
    std::array<bool, kMaxTeamSize> isSeen{};
    for (const Belief &belief : beliefs) {
        isSeen[indexOf(belief.slot)] = isVisible(belief);
    }
    for (std::size_t i = 0; i < sights.size(); ++i) {
        Sight &sight = sights[i];
        const bool isNew = sight.reactionAge == -1 || sight.hiddenCalls >= kSightGapTicks;
        if (isSeen[i]) {
            sight.reactionAge = isNew ? 0 : sight.reactionAge + 1;
            sight.hiddenCalls = 0;
        } else if (!isNew) {
            ++sight.reactionAge;
            ++sight.hiddenCalls;
        }
    }
}

bool Gunner::hasReacted(int enemySlot) const {
    return sights[indexOf(enemySlot)].reactionAge >= reactionTicks;
}

const Belief *Gunner::chooseTarget(const PlayerState &player, std::span<const Belief> beliefs,
                                   int fightSlot) const {
    const Belief *nearest = nullptr;
    float smallest = std::numeric_limits<float>::infinity();
    for (const Belief &belief : beliefs) { // in slot order, so the lowest slot wins on a tie
        if (!isVisible(belief) || !hasReacted(belief.slot)) {
            continue;
        }
        if (int{belief.slot} == fightSlot) {
            return &belief;
        }
        const float distance = glm::distance(player.origin, belief.position);
        if (distance < smallest) {
            smallest = distance;
            nearest = &belief;
        }
    }
    return nearest;
}

void Gunner::moveError(float deviation, Pcg32 &rng) {
    if (errorCalls == -1) {
        errorTo = drawAimError(rng, deviation);
        errorCalls = kAimErrorTicks - 1; // the line to the second draw starts below
    }
    ++errorCalls;
    if (errorCalls == kAimErrorTicks) {
        errorFrom = errorTo;
        errorTo = drawAimError(rng, deviation);
        errorCalls = 0;
    }
    const float share = static_cast<float>(errorCalls) / static_cast<float>(kAimErrorTicks);
    error = errorFrom + ((errorTo - errorFrom) * share);
}

// Counts the shots of the bot. A burst ends when the next tick is kBurstPauseTicks after its last
// shot, also when it has shots left. Until then a burst with all its shots is the pause.
void Gunner::countShots(const World &world) {
    const uint64_t tick = world.state().tick;
    for (const GameEvent &event : world.events()) {
        if (event.type == EventType::WeaponFire && int{event.player} == slot) {
            ++shotsOfBurst;
            lastShotTick = tick;
        }
    }
    if (shotsOfBurst > 0 && tick + 1 >= lastShotTick + uint64_t{kBurstPauseTicks}) {
        hasBurst = false;
    }
}

// Takes the side of the strafe for the view of this command. A drop turns it at once.
void Gunner::planStrafe(const World &world, const PlayerState &player, Pcg32 &rng) {
    const auto startSide = [&](float side) {
        constexpr int kCounts = kStrafeMaxTicks - kStrafeMinTicks + 1;
        strafeSide = side;
        strafeCalls =
            kStrafeMinTicks + static_cast<int>(pcg32Unit(rng) * static_cast<float>(kCounts));
    };
    if (strafeSide == 0.0f) {
        constexpr float kHalf = 0.5f;
        startSide(pcg32Unit(rng) < kHalf ? 1.0f : -1.0f);
    } else if (strafeCalls == 0) {
        startSide(-strafeSide);
    }
    const glm::vec3 right = viewRight(turnToward(viewOf(player), wanted, turnLimit).yaw);
    if (hasDrop(world, player, right * strafeSide)) {
        if (hasDrop(world, player, right * -strafeSide)) {
            return;
        }
        startSide(-strafeSide);
    }
    --strafeCalls;
    strafe = strafeSide;
}

} // namespace p341
