#include "sim/move.h"

#include "sim/limits.h"
#include "sim/skill.h"
#include "sim/trace.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace p341 {

namespace {

constexpr float kGroundCheckDistance = 0.25f;
constexpr float kLeaveGroundSpeed = 10.0f; // away from the ground plane
constexpr float kMinSpeed = 1.0f;          // friction stops a slower player
constexpr float kHalf = 0.5f;
// Above the walk speed by this much, a player makes footsteps. It covers the rounding of a speed
// that holds the walk speed.
constexpr float kFootstepSpeedMargin = 0.01f;
constexpr float kAirControlFactor = 32.0f;
constexpr std::size_t kMaxClips = 4; // per slide move
// The squared sine of the angle under which two planes count as parallel and have no crease.
constexpr float kParallelPlanes = 1e-6f;

// What the player of `slot` collides with: the map and the other players, with the box of the
// player. Without a `state` it is the map only.
struct Collider {
    const MapData &map;
    const WorldState *state = nullptr;
    int slot = 0;
    glm::vec3 maxs{0.0f};

    Trace trace(glm::vec3 from, glm::vec3 to) const {
        if (state == nullptr) {
            return traceBox(map, from, to, kPlayerMins, maxs);
        }
        return traceMove(map, *state, slot, from, to, kPlayerMins, maxs).trace;
    }
};

// True when a brush or a player stopped the trace. A hit always has a fraction below 1.
bool isHit(const Trace &trace) { return trace.fraction < 1.0f; }

struct Wish {
    glm::vec3 direction{0.0f}; // length 1, or zero with no movement key
    float speed = 0.0f;
};

// A move in progress. In the air the two velocities differ: the player moves with the mean velocity
// of the tick and leaves it with the full gravity of the tick. Every clip changes both.
struct Motion {
    glm::vec3 origin{0.0f};
    glm::vec3 velocity{0.0f};
    glm::vec3 endVelocity{0.0f};
};

void emit(EventList &events, EventType type, int slot, glm::vec3 pos) {
    events.push({.type = type, .player = static_cast<uint8_t>(slot), .pos = pos});
}

// The clip formula. It takes a little more than the part that points into the plane, so the next
// trace does not hit the same plane.
glm::vec3 clip(glm::vec3 velocity, glm::vec3 normal, float overclip) {
    const float into = glm::dot(velocity, normal);
    return velocity - (normal * (into < 0.0f ? into * overclip : into / overclip));
}

// --- Ground --------------------------------------------------------------------------------------

// The trace that ends on the walkable plane that the player stands on.
std::optional<Trace> findGround(const Collider &collider, const MoveTuning &tuning,
                                const PlayerState &player) {
    const glm::vec3 below = player.origin - glm::vec3(0.0f, 0.0f, kGroundCheckDistance);
    const Trace trace = collider.trace(player.origin, below);
    if (!isHit(trace) || trace.startSolid || trace.normal.z < tuning.minWalkNormalZ) {
        return std::nullopt;
    }
    if (player.velocity.z > 0.0f && glm::dot(player.velocity, trace.normal) > kLeaveGroundSpeed) {
        return std::nullopt;
    }
    return trace;
}

// The ground check. It returns the normal of the ground. A fall can end above the floor but inside
// the check distance, where no trace has stopped it. So a landing puts the player down on the floor
// and clips the fall: otherwise the player would hover, and the ground move, which keeps the speed,
// would turn the fall into horizontal speed.
std::optional<glm::vec3> checkGround(const Collider &collider, const MoveTuning &tuning,
                                     PlayerState &player) {
    const std::optional<Trace> ground = findGround(collider, tuning, player);
    if (!ground) {
        player.grounded = false;
        return std::nullopt;
    }
    if (!player.grounded) {
        player.origin = ground->end;
        if (glm::dot(player.velocity, ground->normal) < 0.0f) {
            player.velocity = clip(player.velocity, ground->normal, tuning.overclip);
        }
    }
    player.grounded = true;
    return ground->normal;
}

// --- Velocity ------------------------------------------------------------------------------------

Wish wishOf(const UserCmd &cmd, const MoveTuning &tuning) {
    const glm::vec3 direction = wishDirection(cmd);
    if (direction == glm::vec3(0.0f)) {
        return {};
    }
    return {
        .direction = direction,
        .speed = tuning.maxSpeed * std::max(std::abs(cmd.forward), std::abs(cmd.right)),
    };
}

void applyFriction(glm::vec3 &velocity, const MoveTuning &tuning) {
    const float speed = glm::length(velocity);
    if (speed < kMinSpeed) {
        velocity.x = 0.0f;
        velocity.y = 0.0f;
        return;
    }
    const float loss = std::max(speed, tuning.stopSpeed) * tuning.friction * kTickSeconds;
    velocity *= std::max(speed - loss, 0.0f) / speed;
}

void accelerate(glm::vec3 &velocity, const Wish &wish, float accel) {
    const float missing = wish.speed - glm::dot(velocity, wish.direction);
    if (missing > 0.0f) {
        velocity += wish.direction * std::min(accel * kTickSeconds * wish.speed, missing);
    }
}

// Turns the velocity along the ground plane and keeps the speed.
void followGround(glm::vec3 &velocity, glm::vec3 ground, const MoveTuning &tuning) {
    if (velocity.x == 0.0f && velocity.y == 0.0f) {
        velocity.z = 0.0f; // the rest of a landing clip must not lift a player at rest
        return;
    }
    const float speed = glm::length(velocity);
    velocity = clip(velocity, ground, tuning.overclip);
    const float clipped = glm::length(velocity);
    if (clipped > 0.0f) {
        velocity *= speed / clipped;
    }
}

void groundVelocity(PlayerState &player, Wish wish, glm::vec3 ground, const MoveTuning &tuning) {
    applyFriction(player.velocity, tuning);
    if (wish.speed > 0.0f) {
        wish.direction =
            glm::normalize(wish.direction - (ground * glm::dot(wish.direction, ground)));
        accelerate(player.velocity, wish, tuning.groundAccel);
    }
    followGround(player.velocity, ground, tuning);
}

// The optional air control: turns the horizontal velocity toward the wish and keeps its length.
void applyAirControl(glm::vec3 &velocity, const UserCmd &cmd, const Wish &wish,
                     const MoveTuning &tuning) {
    const glm::vec3 flat(velocity.x, velocity.y, 0.0f);
    const float speed = glm::length(flat);
    if (tuning.airControl <= 0.0f || cmd.forward == 0.0f || cmd.right != 0.0f ||
        speed < kMinSpeed) {
        return;
    }
    glm::vec3 direction = flat / speed;
    const float k = glm::dot(direction, wish.direction);
    if (k > 0.0f) {
        const float turn = kAirControlFactor * tuning.airControl * k * k * kTickSeconds;
        direction = glm::normalize((direction * speed) + (wish.direction * turn));
    }
    velocity = glm::vec3(direction.x * speed, direction.y * speed, velocity.z);
}

// --- Slide move ----------------------------------------------------------------------------------

// Turns the motion along the last plane of `normals`, the planes that this move has hit so far.
// When that points into an earlier plane, the motion follows the crease of the two. When a third
// plane blocks the crease, it stops.
void deflect(Motion &motion, std::span<const glm::vec3> normals, float overclip) {
    const glm::vec3 hit = normals.back();
    const glm::vec3 clipped = clip(motion.velocity, hit, overclip);
    for (const glm::vec3 &earlier : normals.first(normals.size() - 1)) {
        const glm::vec3 cross = glm::cross(hit, earlier);
        if (glm::dot(clipped, earlier) >= 0.0f || glm::dot(cross, cross) < kParallelPlanes) {
            continue;
        }
        const glm::vec3 crease = glm::normalize(cross);
        const glm::vec3 along = crease * glm::dot(motion.velocity, crease);
        const bool isBlocked = std::ranges::any_of(normals, [&](glm::vec3 other) {
            return other != hit && other != earlier && glm::dot(along, other) < 0.0f;
        });
        motion.velocity = isBlocked ? glm::vec3(0.0f) : along;
        motion.endVelocity =
            isBlocked ? glm::vec3(0.0f) : crease * glm::dot(motion.endVelocity, crease);
        return;
    }
    motion.velocity = clipped;
    motion.endVelocity = clip(motion.endVelocity, hit, overclip);
}

// Moves for one tick and slides along what it hits. Returns false when it hits nothing.
bool slideMove(const Collider &collider, Motion &motion, float overclip) {
    std::array<glm::vec3, kMaxClips> normals{};
    std::size_t hits = 0;
    float time = kTickSeconds;
    while (hits < normals.size()) {
        const Trace trace = collider.trace(motion.origin, motion.origin + (motion.velocity * time));
        if (trace.startSolid) { // only a restored state can start inside a brush
            motion.velocity = glm::vec3(0.0f);
            motion.endVelocity = glm::vec3(0.0f);
            return true;
        }
        motion.origin = trace.end;
        if (!isHit(trace)) {
            break;
        }
        time *= 1.0f - trace.fraction;
        normals[hits] = trace.normal;
        ++hits;
        deflect(motion, std::span(normals).first(hits), overclip);
    }
    return hits > 0;
}

float horizontalDistance(glm::vec3 from, glm::vec3 to) {
    return glm::distance(glm::vec2(from), glm::vec2(to));
}

// The slide move with steps. A blocked move is tried again from the step height above the start,
// and then dropped by the height that it rose. The second try counts only when it ends on walkable
// ground and gets further.
void stepMove(const Collider &collider, Motion &motion, const MoveTuning &tuning) {
    const Motion start = motion;
    if (!slideMove(collider, motion, tuning.overclip)) {
        return;
    }
    Motion stepped = start;
    const glm::vec3 above = start.origin + glm::vec3(0.0f, 0.0f, tuning.stepHeight);
    stepped.origin = collider.trace(start.origin, above).end;
    const glm::vec3 rise = stepped.origin - start.origin;
    slideMove(collider, stepped, tuning.overclip);

    const Trace drop = collider.trace(stepped.origin, stepped.origin - rise);
    if (!isHit(drop) || drop.startSolid || drop.normal.z < tuning.minWalkNormalZ ||
        horizontalDistance(start.origin, drop.end) <=
            horizontalDistance(start.origin, motion.origin)) {
        return;
    }
    stepped.origin = drop.end;
    // The new ground can be a ramp. A velocity that still points into it would take away a jump on
    // the next tick, because a jump comes before the ground move that turns the velocity.
    if (glm::dot(stepped.endVelocity, drop.normal) < 0.0f) {
        stepped.endVelocity = clip(stepped.endVelocity, drop.normal, tuning.overclip);
    }
    motion = stepped;
}

// --- Crouch --------------------------------------------------------------------------------------

// True when the two players share volume, with `player` in a box up to `maxs`. Boxes that only
// touch do not overlap.
bool overlaps(const PlayerState &player, glm::vec3 maxs, const PlayerState &other) {
    return glm::all(glm::lessThan(player.origin + kPlayerMins,
                                  other.origin + playerMaxs(other.crouched))) &&
           glm::all(glm::lessThan(other.origin + kPlayerMins, player.origin + maxs));
}

// True when the crouched player of `slot` has no room to stand up. A player that already overlaps
// the crouched box does not count, because players that overlap do not block each other (PLAN 7).
// `traceMove` ignores every player that overlaps the box at the start, so it cannot decide this.
bool isStandUpBlocked(const MapData &map, const WorldState &state, int slot) {
    const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    const glm::vec3 standing = playerMaxs(false);
    if (traceBox(map, player.origin, player.origin, kPlayerMins, standing).startSolid) {
        return true;
    }
    return std::ranges::any_of(state.players, [&](const PlayerState &other) {
        return &other != &player && other.active && other.alive &&
               overlaps(player, standing, other) && !overlaps(player, playerMaxs(true), other);
    });
}

// The player crouches at once. It stands up when the standing box has room.
void updateCrouch(const MapData &map, const UserCmd &cmd, int slot, WorldState &state) {
    PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    if ((cmd.buttons & kButtonCrouch) != 0) {
        player.crouched = true;
    } else if (player.crouched) {
        player.crouched = isStandUpBlocked(map, state, slot);
    }
}

// --- After the move ------------------------------------------------------------------------------

// Counts the ground travel of a tick and emits a Footstep for every kFootstepDistance.
void addFootstepTravel(PlayerState &player, float distance, int slot, EventList &events) {
    player.footstepDistance += distance;
    if (player.footstepDistance >= kFootstepDistance) {
        player.footstepDistance -= kFootstepDistance;
        emit(events, EventType::Footstep, slot, player.origin);
    }
}

// The jump pad rule (PLAN 7). While the player touches a pad, its velocity makes the target the top
// of the arc. The first tick of the touch emits the event.
void touchJumpPads(const Collider &collider, const MoveTuning &tuning, int slot,
                   PlayerState &player, EventList &events) {
    const std::vector<PushTrigger> &pads = collider.map.pushTriggers;
    const auto pad = std::ranges::find_if(pads, [&](const PushTrigger &trigger) {
        return boxOverlapsBrush(trigger.volume, player.origin, kPlayerMins, collider.maxs);
    });
    const bool wasOnJumpPad = player.onJumpPad;
    player.onJumpPad = pad != pads.end();
    if (!player.onJumpPad) {
        return;
    }
    // parseMap makes sure that the target is above every player that touches the pad.
    const glm::vec3 offset = pad->target - player.origin;
    const float time = std::sqrt(offset.z / (tuning.gravity * kHalf));
    player.velocity = glm::vec3(offset.x / time, offset.y / time, tuning.gravity * time);
    player.grounded = false; // the pad throws the player up, so this tick is no landing
    if (!wasOnJumpPad) {
        emit(events, EventType::JumpPad, slot, player.origin);
    }
}

} // namespace

glm::vec3 wishDirection(const UserCmd &cmd) {
    const float yaw = glm::radians(cmd.yaw);
    const glm::vec3 forward(std::cos(yaw), std::sin(yaw), 0.0f);
    const glm::vec3 right(forward.y, -forward.x, 0.0f);
    const glm::vec3 wish = (forward * cmd.forward) + (right * cmd.right);
    return wish == glm::vec3(0.0f) ? wish : glm::normalize(wish);
}

void updateGrounded(const MapData &map, const MoveTuning &tuning, PlayerState &player) {
    checkGround({.map = map, .maxs = playerMaxs(player.crouched)}, tuning, player);
}

void movePlayer(const MapData &map, const MoveTuning &base, const UserCmd &cmd, int slot,
                WorldState &state, EventList &events) {
    PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    MoveTuning tuning = base;
    tuning.gravity *= gravityFactor(player);
    tuning.maxSpeed *= speedFactor(player); // so the speed limit of the footsteps follows it
    tuning.airAccel *= airFactor(player);
    const float slow = slowFactor(state, slot); // where the move starts
    const bool startsGrounded = player.grounded;
    pullTether(player);
    updateCrouch(map, cmd, slot, state);
    const Collider collider{
        .map = map,
        .state = &state,
        .slot = slot,
        .maxs = playerMaxs(player.crouched),
    };
    std::optional<glm::vec3> ground = checkGround(collider, tuning, player);

    const auto pressed = static_cast<unsigned>(cmd.buttons);
    const unsigned fresh = pressed & ~static_cast<unsigned>(player.lastButtons);
    if (ground && ((tuning.autoHop ? pressed : fresh) & kButtonJump) != 0) {
        player.velocity.z = tuning.jumpVelocity;
        player.grounded = false;
        ground.reset();
        emit(events, EventType::Jump, slot, player.origin);
    }

    Wish wish = wishOf(cmd, tuning);
    wish.speed *= slow; // not `maxSpeed`, which also sets the speed limit of the footsteps
    bool makesFootsteps = false;
    if (ground) {
        const bool isWalking = (cmd.buttons & kButtonWalk) != 0;
        if (player.crouched) { // crouch wins over walk
            wish.speed *= tuning.crouchSpeedFactor;
        } else if (isWalking) {
            wish.speed *= tuning.walkSpeedFactor;
        }
        groundVelocity(player, wish, *ground, tuning);
        makesFootsteps = !isWalking && !player.crouched &&
                         glm::length(glm::vec2(player.velocity)) >
                             (tuning.maxSpeed * tuning.walkSpeedFactor) + kFootstepSpeedMargin;
    } else {
        accelerate(player.velocity, wish, tuning.airAccel);
        applyAirControl(player.velocity, cmd, wish, tuning);
    }

    Motion motion{
        .origin = player.origin,
        .velocity = player.velocity,
        .endVelocity = player.velocity,
    };
    if (!ground) {
        motion.endVelocity.z -= tuning.gravity * kTickSeconds;
        motion.velocity.z = (motion.velocity.z + motion.endVelocity.z) * kHalf;
    }
    stepMove(collider, motion, tuning);
    const float travel = horizontalDistance(player.origin, motion.origin);
    player.origin = motion.origin;
    player.velocity = motion.endVelocity;
    checkGround(collider, tuning, player);
    if (makesFootsteps) {
        addFootstepTravel(player, travel, slot, events);
    }
    touchJumpPads(collider, tuning, slot, player, events);

    if (!startsGrounded && player.grounded) {
        emit(events, EventType::Land, slot, player.origin);
    }
}

} // namespace p341
