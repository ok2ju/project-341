#include "bots/path_follower.h"

#include "sim/match_config.h"
#include "sim/trace.h"
#include "sim/view.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace p341 {

namespace {

// A human that is slower stands still and has no strip.
constexpr float kMinHumanSpeed = 1.0f;

bool isSlot(int slot) { return slot >= 0 && slot < kMaxPlayers; }

const PlayerState &playerOf(const WorldState &state, int slot) {
    return state.players[static_cast<std::size_t>(slot)];
}

// False when World::tick would ignore the movement of the player.
bool canMove(const WorldState &state, int slot) {
    return isSlot(slot) && playerOf(state, slot).active && playerOf(state, slot).alive &&
           state.phase != MatchPhase::Freeze && state.phase != MatchPhase::MatchEnd;
}

float horizontalDistance(glm::vec3 from, glm::vec3 to) {
    return glm::distance(glm::vec2(from), glm::vec2(to));
}

bool isAtHeightOf(glm::vec3 origin, glm::vec3 waypoint) {
    return std::abs(origin.z - waypoint.z) <= MoveTuning{}.stepHeight;
}

bool hasReached(glm::vec3 origin, glm::vec3 waypoint) {
    return isAtHeightOf(origin, waypoint) &&
           horizontalDistance(origin, waypoint) <= kPathArriveDistance;
}

// True when the player is nearer to the waypoint `after` than `waypoint` is, so a way back to
// `waypoint` would be a detour.
bool hasPassed(glm::vec3 origin, glm::vec3 waypoint, glm::vec3 after) {
    return isAtHeightOf(origin, waypoint) &&
           horizontalDistance(origin, after) < horizontalDistance(waypoint, after);
}

// True when no wall is between the two positions. The box starts at the step height, so a floor
// that rises by a step is no wall.
bool isFreeWay(const MapData &map, glm::vec3 from, glm::vec3 to) {
    const glm::vec3 lift(0.0f, 0.0f, MoveTuning{}.stepHeight);
    return traceBox(map, from + lift, to + lift, kPlayerMins, kPlayerMaxs).fraction == 1.0f;
}

// The direction with the length 1, or zero for a zero vector.
glm::vec2 unit(glm::vec2 v) {
    const float length = glm::length(v);
    return length > 0.0f ? v / length : glm::vec2(0.0f);
}

// --- Avoidance (PLAN 9) --------------------------------------------------------------------------

bool isLivingTeammate(const WorldState &state, int slot, int other) {
    return isSlot(other) && other != slot && teamOf(other) == teamOf(slot) &&
           playerOf(state, other).active && playerOf(state, other).alive;
}

// The horizontal direction 90 degrees to the right of `direction`.
glm::vec2 rightOf(glm::vec2 direction) { return {direction.y, -direction.x}; }

// How far the player box reaches from its origin along the horizontal direction `u`.
float boxReach(glm::vec2 u) { return kPlayerMaxs.x * (std::abs(u.x) + std::abs(u.y)); }

// How far `player` can move along the horizontal direction `direction` until its box meets the box
// of `other`. Infinite when the boxes do not meet. Boxes that only touch side by side do not meet.
float distanceToBox(const PlayerState &player, const PlayerState &other, glm::vec2 direction) {
    constexpr float kNever = std::numeric_limits<float>::infinity();
    const glm::vec3 offset = other.origin - player.origin;
    if (offset.z + playerMaxs(other.crouched).z <= kPlayerMins.z ||
        offset.z + kPlayerMins.z >= playerMaxs(player.crouched).z) {
        return kNever; // one player is above the other
    }
    const float reach = kPlayerMaxs.x - kPlayerMins.x; // two half boxes
    float enter = -kNever;
    float leave = kNever;
    for (int axis = 0; axis < 2; ++axis) {
        if (direction[axis] == 0.0f) {
            if (std::abs(offset[axis]) >= reach) {
                return kNever;
            }
            continue;
        }
        const float a = (offset[axis] - reach) / direction[axis];
        const float b = (offset[axis] + reach) / direction[axis];
        enter = std::max(enter, std::min(a, b));
        leave = std::min(leave, std::max(a, b));
    }
    return enter < leave && leave > 0.0f ? std::max(enter, 0.0f) : kNever;
}

// True when `other` makes way for `slot`. Without this, two players that walk side by side to one
// door sidestep each other, and both stand still in front of it.
bool makesWay(const WorldState &state, int slot, int other) {
    return other > slot &&
           glm::length(glm::vec2(playerOf(state, other).velocity)) > kRightOfWaySpeed;
}

// The nearest teammate that the box of the player meets within `length` and that does not make way,
// or null.
const PlayerState *teammateAhead(const WorldState &state, int slot, glm::vec2 direction,
                                 float length) {
    const PlayerState &player = playerOf(state, slot);
    float nearest = length;
    const PlayerState *ahead = nullptr;
    for (int other = 0; other < kMaxPlayers; ++other) {
        if (!isLivingTeammate(state, slot, other) || makesWay(state, slot, other)) {
            continue;
        }
        const float distance = distanceToBox(player, playerOf(state, other), direction);
        if (distance < nearest) {
            nearest = distance;
            ahead = &playerOf(state, other);
        }
    }
    return ahead;
}

// The way out of the strip in front of the human, or zero when the player box is not in it.
glm::vec2 yieldDirection(const WorldState &state, int slot, int humanSlot) {
    if (!isLivingTeammate(state, slot, humanSlot)) {
        return glm::vec2(0.0f);
    }
    const PlayerState &human = playerOf(state, humanSlot);
    const glm::vec2 velocity(human.velocity);
    if (glm::length(velocity) < kMinHumanSpeed) {
        return glm::vec2(0.0f);
    }
    const glm::vec2 ahead = unit(velocity);
    const glm::vec2 right = rightOf(ahead);
    const glm::vec3 offset = playerOf(state, slot).origin - human.origin;
    const float along = glm::dot(glm::vec2(offset), ahead);
    const float across = glm::dot(glm::vec2(offset), right);
    const bool isInStrip = std::abs(across) < (kYieldStripWidth * 0.5f) + boxReach(right) &&
                           along > -boxReach(ahead) &&
                           along < kYieldStripLength + boxReach(ahead) &&
                           std::abs(offset.z) < kPlayerMaxs.z - kPlayerMins.z;
    if (!isInStrip) {
        return glm::vec2(0.0f);
    }
    return across < 0.0f ? -right : right;
}

} // namespace

UserCmd moveCommand(glm::vec2 direction, float yaw) {
    UserCmd cmd{};
    cmd.yaw = yaw;
    const float forward = glm::dot(direction, glm::vec2(viewForward(yaw, 0.0f)));
    const float right = glm::dot(direction, glm::vec2(viewRight(yaw)));
    const float size = std::max(std::abs(forward), std::abs(right));
    if (size > 0.0f) {
        cmd.forward = forward / size;
        cmd.right = right / size;
    }
    return cmd;
}

void PathFollower::reset(int newSlot, int newHumanSlot) {
    *this = PathFollower{};
    ownSlot = newSlot;
    humanSlot = newHumanSlot;
}

UserCmd PathFollower::step(const World &world, const NavGraph &graph, glm::vec3 destination,
                           float yaw) {
    const bool hadJump = std::exchange(hasJumped, false);
    const WorldState &state = world.state();
    if (!canMove(state, ownSlot)) {
        windowCalls = 0;
        return {};
    }
    const PlayerState &player = playerOf(state, ownSlot);
    isAirborne = isAirborne || !player.grounded;
    if (isInPadFlight(graph, player)) {
        windowCalls = 0;
        return {};
    }
    const glm::vec2 wayOut = yieldDirection(state, ownSlot, humanSlot);
    const bool yields = wayOut != glm::vec2(0.0f);
    followPath(graph, player, destination);
    if (!path().empty() && isStuck(player.origin)) {
        ++stuckCount;
        side = 0;
        searchAround(graph, player.origin, destination);
    }
    if (path().empty()) {
        windowCalls = 0;
    }
    if (yields) {
        return moveCommand(wayOut, yaw);
    }
    if (path().empty()) {
        return {};
    }
    if (mustSlowDown(graph, player)) {
        return {};
    }
    const auto directionToWaypoint = [&] {
        return unit(glm::vec2(path().front() - player.origin));
    };
    glm::vec2 direction = directionToWaypoint();
    // A teammate behind the goal is not in the way.
    const auto findTeammate = [&] {
        const bool isGoalNext = next + 1 == waypoints.size();
        const float length = isGoalNext
                                 ? std::min(kSidestepTraceLength,
                                            horizontalDistance(player.origin, waypoints.back()))
                                 : kSidestepTraceLength;
        return teammateAhead(state, ownSlot, direction, length);
    };
    if (const PlayerState *teammate = findTeammate()) {
        skipBehind(world.map(), graph, player.origin, teammate->origin);
        direction = directionToWaypoint();
        teammate = findTeammate();
        if (teammate != nullptr) {
            direction = sidestep(player, teammate->origin, direction);
        }
    }
    UserCmd cmd = moveCommand(direction, yaw);
    // World::tick wants a new press for each jump, so the follower never holds the button. A player
    // that is already high enough walks on.
    hasJumped = player.grounded && !hadJump && endsLink(graph, next, NavLinkKind::Jump) &&
                path().front().z - player.origin.z > MoveTuning{}.stepHeight;
    if (hasJumped) {
        cmd.buttons = kButtonJump;
    }
    return cmd;
}

UserCmd PathFollower::stand(const World &world, const NavGraph &graph, float yaw) {
    hasJumped = false;
    windowCalls = 0;
    const WorldState &state = world.state();
    if (!canMove(state, ownSlot)) {
        return {};
    }
    const PlayerState &player = playerOf(state, ownSlot);
    isAirborne = isAirborne || !player.grounded;
    if (isInPadFlight(graph, player)) {
        return {};
    }
    countCall();
    return moveCommand(yieldDirection(state, ownSlot, humanSlot), yaw);
}

std::span<const glm::vec3> PathFollower::path() const { return std::span(waypoints).subspan(next); }

// Searches when the destination is new, when the player was moved away from its goal, when it lands
// and when it was moved since the last call: a bot strafes and slides between two calls. Then
// removes the waypoints behind the player. A search that found nothing is not repeated before the
// next landing or move.
//
// A player can land far from its path: it slid from a ramp, dropped at full speed or touched a jump
// pad on its way. The straight line back to the old waypoint can then end under it or cross the pad
// again.
void PathFollower::followPath(const NavGraph &graph, const PlayerState &player,
                              glm::vec3 destination) {
    const glm::vec3 origin = player.origin;
    if (hasFoundPath && hasReached(origin, waypoints.back())) {
        windowCalls = 0; // the travel ends here, also when a new one starts on this call
        blocked.clear();
    }
    countCall();
    const bool hasLanded = player.grounded && std::exchange(isAirborne, false);
    const bool isNew = !hasSearched || destination != lastDestination;
    const bool hasLeftGoal =
        hasFoundPath && path().empty() && !hasReached(origin, waypoints.back());
    const bool wasMoved =
        player.grounded && horizontalDistance(origin, lastOrigin) > kPathArriveDistance;
    lastOrigin = origin;
    if (isNew || hasLeftGoal || hasLanded || wasMoved) {
        if (isNew) {
            blocked.clear();
        }
        searchPath(graph, origin, destination);
    }
    removeReached(graph, origin);
}

// Counts this call. The blocked nodes are free again kBlockedNodesTicks calls after the last stuck
// event, and the side of the sidestep kSideHoldTicks calls after the last sidestep.
void PathFollower::countCall() {
    ++callsSinceStuck;
    if (callsSinceStuck > kBlockedNodesTicks) {
        blocked.clear();
    }
    ++callsSinceSidestep;
    if (callsSinceSidestep > kSideHoldTicks) {
        side = 0;
    }
}

// The direction at right angles to `direction`. The first sidestep goes to the side away from the
// teammate, or to the right when the teammate stands exactly on the line. The next ones keep that
// side: a new choice on each call flips beside a teammate that stands, and the player stays where
// it is.
glm::vec2 PathFollower::sidestep(const PlayerState &player, glm::vec3 teammate,
                                 glm::vec2 direction) {
    const glm::vec2 right = rightOf(direction);
    if (side == 0) {
        side = glm::dot(glm::vec2(teammate - player.origin), right) > 0.0f ? -1 : 1;
        slowSidesteps = 0;
    }
    const bool isInRow = callsSinceSidestep == 1;
    const bool isSlow = glm::length(glm::vec2(player.velocity)) < kSideWallSpeed;
    if (!isSlow || !isInRow) {
        slowSidesteps = 0;
    }
    if (isSlow) {
        ++slowSidesteps;
    }
    if (slowSidesteps > kSideWallTicks) {
        side = -side;
        slowSidesteps = 1;
    }
    callsSinceSidestep = 0;
    return side > 0 ? right : -right;
}

// Searches a way around the first waypoint, which the player cannot reach. The node stays blocked
// for a while, so neither a landing nor the next stuck event leads back to it.
//
// A search cannot go around its goal. When the goal is the first waypoint, the node nearest to the
// player is blocked too, so the next path comes to the goal from another side.
void PathFollower::searchAround(const NavGraph &graph, glm::vec3 origin, glm::vec3 destination) {
    blocked.push_back(nodes[next]);
    if (next + 1 == nodes.size()) {
        blocked.push_back(nearestNavNode(graph, origin, blocked));
    }
    callsSinceStuck = 0;
    searchPath(graph, origin, destination);
    removeReached(graph, origin);
}

// The path starts on the nearest node that is not blocked. When no way is left around the blocked
// nodes, the follower forgets them.
void PathFollower::searchPath(const NavGraph &graph, glm::vec3 origin, glm::vec3 destination) {
    const int goal = nearestNavNode(graph, destination);
    nodes = findNavPath(graph, nearestNavNode(graph, origin, blocked), goal, blocked).nodes;
    if (nodes.empty() && !blocked.empty()) {
        blocked.clear();
        nodes = findNavPath(graph, nearestNavNode(graph, origin), goal).nodes;
    }
    waypoints.clear();
    for (const int node : nodes) {
        waypoints.push_back(graph.nodes[static_cast<std::size_t>(node)].origin);
    }
    next = 0;
    hasSearched = true;
    hasFoundPath = !nodes.empty();
    lastDestination = destination;
}

// Removes each first waypoint that the player has reached or passed. A node on a jump pad stays
// until the player touches the pad: without the touch, the way goes on under the target.
void PathFollower::removeReached(const NavGraph &graph, glm::vec3 origin) {
    if (hasFoundPath && hasReached(origin, waypoints.back())) {
        next = waypoints.size();
    }
    while (next < waypoints.size() && !endsLink(graph, next + 1, NavLinkKind::JumpPad) &&
           (hasReached(origin, waypoints[next]) ||
            (next + 1 < waypoints.size() &&
             hasPassed(origin, waypoints[next], waypoints[next + 1])))) {
        ++next;
    }
}

// Removes the first waypoints that are not beyond the teammate in the way. Two followers that meet
// would otherwise circle around a waypoint between them. The goal always stays, and so does a
// waypoint at a corner, where the straight way to the next one hits a wall.
void PathFollower::skipBehind(const MapData &map, const NavGraph &graph, glm::vec3 origin,
                              glm::vec3 teammate) {
    const float clear = horizontalDistance(origin, teammate) + kPlayerMaxs.x - kPlayerMins.x;
    while (next + 1 < waypoints.size() && !endsLink(graph, next + 1, NavLinkKind::JumpPad) &&
           isAtHeightOf(origin, waypoints[next]) &&
           horizontalDistance(origin, waypoints[next]) < clear &&
           isFreeWay(map, origin, waypoints[next + 1])) {
        ++next;
    }
}

// Counts this call of travel. True when a window has ended in which the player got nowhere. A
// player that left the start of the window and is back there because its destination moved was not
// blocked. Only the way along the floor counts for that: a jump in place is higher than
// kStuckDistance.
bool PathFollower::isStuck(glm::vec3 origin) {
    bool isStuck = false;
    if (windowCalls > 0) {
        hasLeftStart = hasLeftStart || horizontalDistance(windowStart, origin) >= kStuckDistance;
        hasGoalMoved =
            hasGoalMoved || glm::distance(windowDestination, lastDestination) >= kStuckDistance;
    }
    if (windowCalls == kStuckWindowTicks) {
        isStuck =
            glm::distance(windowStart, origin) < kStuckDistance && !(hasLeftStart && hasGoalMoved);
        windowCalls = 0;
    }
    if (windowCalls == 0) {
        windowStart = origin;
        windowDestination = lastDestination;
        hasLeftStart = false;
        hasGoalMoved = false;
    }
    ++windowCalls;
    return isStuck;
}

// True when the player is too fast for one of the next two waypoints: the path drops there, or it
// turns or ends beside a drop. At full speed a player slides about 40 units past such a turn and
// falls, and it lands far from the end of a long drop. Without a command, friction slows it down.
bool PathFollower::mustSlowDown(const NavGraph &graph, const PlayerState &player) const {
    const float limit = MoveTuning{}.maxSpeed * MoveTuning{}.walkSpeedFactor;
    if (!player.grounded || glm::length(glm::vec2(player.velocity)) <= limit) {
        return false;
    }
    const auto turnsAt = [&](std::size_t index) {
        if (index == 0 || index + 1 == waypoints.size()) {
            return true;
        }
        const glm::vec2 before(waypoints[index] - waypoints[index - 1]);
        const glm::vec2 after(waypoints[index + 1] - waypoints[index]);
        return before != after;
    };
    const auto isBesideDrop = [&](std::size_t index) {
        return std::ranges::any_of(navLinks(graph, nodes[index]), [](const NavLink &link) {
            return link.kind == NavLinkKind::Drop;
        });
    };
    const std::size_t end = std::min(next + 2, waypoints.size());
    for (std::size_t index = next; index < end; ++index) {
        if (endsLink(graph, index, NavLinkKind::Drop) || (turnsAt(index) && isBesideDrop(index))) {
            return true;
        }
    }
    return false;
}

bool PathFollower::endsLink(const NavGraph &graph, std::size_t index, NavLinkKind kind) const {
    return index > 0 && index < nodes.size() &&
           std::ranges::any_of(
               navLinks(graph, nodes[index - 1]),
               [&](const NavLink &link) { return link.to == nodes[index] && link.kind == kind; });
}

// The pad throws the player onto its target with no input (PLAN 7), so the follower waits for the
// landing. The path then goes on from the node after the pad.
bool PathFollower::isInPadFlight(const NavGraph &graph, const PlayerState &player) {
    if (player.onJumpPad) {
        hasTouchedPad = true;
        for (std::size_t index = next; index < nodes.size(); ++index) {
            if (endsLink(graph, index, NavLinkKind::JumpPad)) {
                next = index;
                break;
            }
        }
    } else if (player.grounded) {
        hasTouchedPad = false;
    }
    return hasTouchedPad;
}

} // namespace p341
