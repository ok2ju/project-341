#pragma once

#include "bots/nav_graph.h"
#include "map/map.h"
#include "sim/limits.h"
#include "sim/user_cmd.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <span>
#include <vector>

namespace p341 {

inline constexpr float kSidestepTraceLength = 48.0f; // PLAN 9
inline constexpr float kYieldStripWidth = 30.0f;     // PLAN 9
inline constexpr float kYieldStripLength = 96.0f;    // PLAN 9, ahead of the human
inline constexpr float kStuckDistance = 32.0f;       // PLAN 9
inline constexpr int kStuckWindowTicks = kTickRate;  // PLAN 9: 1 s
// A follower does not sidestep a teammate with a higher slot that is faster than this: that one
// makes way.
inline constexpr float kRightOfWaySpeed = 80.0f; // units per second
// A follower keeps the side of its sidestep until this many calls pass without one: 0.25 s. Calls
// in a jump pad flight do not count.
inline constexpr int kSideHoldTicks = 31;
// After this many sidesteps in a row under this speed, something blocks the side. The follower then
// takes the other one.
inline constexpr int kSideWallTicks = 16;
inline constexpr float kSideWallSpeed = 20.0f; // units per second
// A stuck follower goes around the blocked nodes for this time after its last stuck event: 10 s.
inline constexpr int kBlockedNodesTicks = 10 * kTickRate;
// A player this near to a node, horizontally, has reached it. Half the width of the player box, so
// the box then covers the node.
inline constexpr float kPathArriveDistance = 15.0f;

// The command that moves along the horizontal direction `direction` at full size, for a player that
// looks along `yaw`. A zero vector gives no movement.
UserCmd moveCommand(glm::vec2 direction, float yaw);

// Walks one player to a destination over the navigation graph (ADR 6.8, PLAN 9). It gives only the
// movement part of a command: `forward`, `right` and jump. It never sets walk or crouch.
//
// The follower goes to the node nearest to the destination. It sidesteps teammates, yields to the
// human of its team and searches a new path when it is stuck. It reads no enemy, so an enemy that
// blocks the way is a case for the stuck rule.
class PathFollower {
  public:
    // Forgets the path and the stuck events. `newHumanSlot` is the slot of the human, or -1. A
    // follower yields only to a human of its own team.
    void reset(int newSlot, int newHumanSlot);

    // The command of the next tick, for a player that looks along `yaw`. Call `step` or `stand`
    // once per tick, before World::tick, with the same graph until the next `reset`. The command is
    // empty when the player cannot move, flies from a jump pad, has reached its goal or has no
    // path. Each new `destination`, each landing and a move of the player between two calls of
    // `step` cost a search.
    UserCmd step(const World &world, const NavGraph &graph, glm::vec3 destination, float yaw);

    // The same for a player that does not travel: the command only yields to the human. The path
    // stays for the next `step`, which searches a new one when the player has left the ground or
    // is more than kPathArriveDistance away from its place in the last `step`.
    UserCmd stand(const World &world, const NavGraph &graph, float yaw);

    // The waypoints still ahead, the goal last. Valid until the next `step` or `reset`.
    std::span<const glm::vec3> path() const;

    // Since the last `reset`. One event is kStuckWindowTicks calls of travel in a row that moved
    // the player less than kStuckDistance. It does not count when the player was kStuckDistance
    // away in between and its destination moved by kStuckDistance: then it only turned round.
    int stuckEvents() const { return stuckCount; }

  private:
    void followPath(const NavGraph &graph, const PlayerState &player, glm::vec3 destination);
    void countCall();
    glm::vec2 sidestep(const PlayerState &player, glm::vec3 teammate, glm::vec2 direction);
    void searchAround(const NavGraph &graph, glm::vec3 origin, glm::vec3 destination);
    void searchPath(const NavGraph &graph, glm::vec3 origin, glm::vec3 destination);
    void removeReached(const NavGraph &graph, glm::vec3 origin);
    void skipBehind(const MapData &map, const NavGraph &graph, glm::vec3 origin,
                    glm::vec3 teammate);
    bool isStuck(glm::vec3 origin);
    bool isInPadFlight(const NavGraph &graph, const PlayerState &player);
    bool mustSlowDown(const NavGraph &graph, const PlayerState &player) const;
    // True when the link that ends on waypoint `index` of the path has the kind `kind`.
    bool endsLink(const NavGraph &graph, std::size_t index, NavLinkKind kind) const;

    int ownSlot = -1;
    int humanSlot = -1;
    int stuckCount = 0;
    int windowCalls = 0;         // calls of travel in this stuck window
    glm::vec3 windowStart{0.0f}; // the player origin at its first call
    glm::vec3 windowDestination{0.0f};
    bool hasLeftStart = false;  // the player was kStuckDistance away from windowStart
    bool hasGoalMoved = false;  // the destination was kStuckDistance away from windowDestination
    bool hasJumped = false;     // in the last call
    bool isAirborne = false;    // in a call since the last landing
    bool hasTouchedPad = false; // and has not landed since

    // The last search. `nodes` and `waypoints` hold its whole path, and `next` is the index of the
    // first waypoint still ahead.
    bool hasSearched = false;
    bool hasFoundPath = false;
    glm::vec3 lastDestination{0.0f};
    glm::vec3 lastOrigin{0.0f}; // of the player in the last call of `followPath`
    std::vector<int> nodes;
    std::vector<glm::vec3> waypoints;
    std::size_t next = 0;
    // The nodes that every search goes around: the first waypoint of each stuck event. The list
    // ends with an arrival, a new destination or kBlockedNodesTicks calls without a stuck event.
    std::vector<int> blocked;
    int callsSinceStuck = 0; // the age of `blocked`

    int side = 0;               // of the last sidestep: 1 right, -1 left, 0 free to choose
    int callsSinceSidestep = 0; // the age of `side`
    int slowSidesteps = 0;      // in a row, under kSideWallSpeed
};

} // namespace p341
