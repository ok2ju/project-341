#pragma once

// Helpers for the tests of T22: the places, a duel of one bot with enemies that stand still, a
// Gunner with a weapon row of its own, the turn of a view, and the bursts of a run. The field map,
// the player helpers, the belief helpers and the shot helpers come from the folders of T06, T07,
// T12, T20 and T21.
//
// The enemies of a duel hold still, never fire and get full health before every tick, so a fight
// goes on for as long as a test needs. `loop` puts the command of the bot into the next tick.
// `loopStill` drops it, so the bot stays where the test put it and keeps its view.

#include <doctest/doctest.h>

#include "bots/bot.h"
#include "bots/bot_team.h"
#include "bots/gunner.h"
#include "bots/nav_graph.h"
#include "bots/perception.h"
#include "core/pcg32.h"
#include "map/map.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/match_config.h"
#include "sim/user_cmd.h"
#include "sim/view.h"
#include "sim/weapon.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include "acceptance/T07-player-collision/players.h"
#include "acceptance/T12-base-weapon-and-damage/shots.h"
#include "acceptance/T19-bot-movement/follow.h"
#include "acceptance/T20-perception/senses.h"
#include "acceptance/T21-decisions-and-round-plan/decide.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

// doctest prints a footwork by name in a failed check.
namespace p341 {

inline std::ostream &operator<<(std::ostream &out, Footwork footwork) {
    switch (footwork) {
    case Footwork::Goal:
        return out << "Goal";
    case Footwork::Stand:
        return out << "Stand";
    case Footwork::Strafe:
        return out << "Strafe";
    }
    return out << "?";
}

} // namespace p341

namespace gunfight {

using players::playerOf;

inline constexpr int kBot = 0;
inline constexpr int kEnemy = 5;
inline constexpr int kEnemy2 = 6;
inline constexpr int kNoTarget = -1;
inline constexpr int kNoFight = -1; // `fightSlot` with no goal Fight

inline constexpr float kAngleTolerance = 0.01f; // degrees, plan.md: "plus 0.01"

// Two spots in the middle of the field, 256 units apart, with free floor on every side.
inline constexpr glm::vec3 kBotSpot{-128.0f, 0.0f, decide::kFloorOriginZ};
inline constexpr glm::vec3 kEnemySpot{128.0f, 0.0f, decide::kFloorOriginZ};

// --- Places --------------------------------------------------------------------------------------

struct Place {
    p341::MapData map;
    p341::NavGraph graph;

    explicit Place(p341::MapData newMap) : map(std::move(newMap)), graph(buildNavGraph(map)) {
        REQUIRE_FALSE(graph.nodes.empty());
    }
};

// The field with no zone and no lane: a bot with no belief holds.
inline const Place &openField() {
    static const Place kPlace(decide::fieldMap({.spawns = 2}));
    return kPlace;
}

// The field with a zone and no lane post: a bot with no belief walks to the zone.
inline const Place &zoneField() {
    static const Place kPlace(
        decide::fieldMap({.spawns = 1, .hasZone = true, .hasClosedSpawn = true}));
    return kPlace;
}

// The field with a zone and the lanes.
inline const Place &laneField() {
    static const Place kPlace(decide::fieldMap({.spawns = 2, .hasZone = true, .hasLanes = true}));
    return kPlace;
}

// --- Views ---------------------------------------------------------------------------------------

// The same angle from -180 to 180.
inline float wrapped(float degrees) { return std::remainder(degrees, 360.0f); }

// The size of a turn (plan.md, Terms): the yaw takes the short way.
inline float turnSize(p341::ViewAngles from, p341::ViewAngles to) {
    return std::hypot(wrapped(to.yaw - from.yaw), to.pitch - from.pitch);
}

inline p341::ViewAngles viewOf(const p341::PlayerState &player) {
    return {.yaw = player.yaw, .pitch = player.pitch};
}

inline p341::ViewAngles viewOf(const p341::UserCmd &cmd) {
    return {.yaw = cmd.yaw, .pitch = cmd.pitch};
}

// The view from the eye of `player` to `point`.
inline p341::ViewAngles viewTo(const p341::PlayerState &player, glm::vec3 point) {
    return viewOf(shots::fireAt(shots::eyeOf(player), point));
}

inline std::string text(p341::ViewAngles view) {
    return "yaw " + movement::num(view.yaw) + ", pitch " + movement::num(view.pitch);
}

// --- Commands ------------------------------------------------------------------------------------

inline bool holds(const p341::UserCmd &cmd, std::uint16_t button) {
    return (cmd.buttons & button) != 0;
}

// "A strafe is `right` 1 or -1 with `forward` 0" (plan.md, Footwork).
inline bool isStrafe(const p341::UserCmd &cmd) {
    return cmd.forward == 0.0f && std::abs(cmd.right) == 1.0f;
}

inline float speedOf(const p341::PlayerState &player) {
    return glm::length(glm::vec2(player.velocity));
}

inline bool hasFired(const p341::World &world, int slot) {
    return senses::hasEvent(world, p341::EventType::WeaponFire, slot);
}

// Every player but the one of `slot` gets full health.
inline void healOthers(p341::World &world, int slot) {
    p341::WorldState state = world.state();
    for (int other = 0; other < p341::kMaxPlayers; ++other) {
        p341::PlayerState &player = state.players[static_cast<std::size_t>(other)];
        if (other != slot && player.active && player.alive) {
            player.health = p341::kFullHealth;
        }
    }
    world.restoreState(state);
}

// --- A duel --------------------------------------------------------------------------------------

// One bot with its team in a started world. After the constructor the tick of the round start and
// the first call of `think` are over, and every player stands on its spawn point. No spawn point
// of one side sees one of the other side.
struct Duel {
    const Place &place;
    p341::World world;
    p341::BotTeam team;
    p341::Bot bot;
    int slot;
    p341::UserCmd cmd{};    // of the last call of `think`, or `holdStill` after `putBot`
    bool hasRefill = false; // `loop` fills the magazine of the bot before each tick
    bool hasReload = false; // `loop` starts the reload of the bot again before each tick

    Duel(const Place &newPlace, const p341::MatchConfig &config, int difficulty, int newSlot = kBot,
         int humanSlot = decide::kNoHuman)
        : place(newPlace), slot(newSlot) {
        players::loadWorld(world, place.map, config, decide::kSeed);
        team.reset(p341::teamOf(slot), difficulty, decide::kSeed, humanSlot);
        bot.reset(slot, decide::kSeed);
        loopStill();
        REQUIRE(senses::hasRoundStart(world));
    }

    const p341::PlayerState &player() const { return playerOf(world, slot); }
    const p341::Gunner &gunner() const { return bot.gunner(); }

    // One loop of plan.md: the tick, the update of the team, the call of `think`.
    void loopWith(const players::Commands &cmds) {
        world.tick(cmds);
        team.update(world, place.graph);
        cmd = bot.think(world, place.graph, team);
    }

    // The commands of a loop in which `botCmd` moves the bot and every other player holds still.
    players::Commands cmdsWith(const p341::UserCmd &botCmd) const {
        return senses::holdStillBut(world, slot, botCmd);
    }

    // The changes that `loop` makes before its tick.
    void prepare() {
        healOthers(world, slot);
        shots::editPlayer(world, slot, [this](p341::PlayerState &state) {
            if (hasRefill) {
                state.magazine[0] = shots::baseRow().magazine;
            }
            if (hasReload) {
                state.reloadTimer = shots::baseRow().reloadTicks;
            }
        });
    }

    void loop() {
        prepare();
        loopWith(cmdsWith(cmd));
    }

    void loopStill(int loops = 1) {
        for (int i = 0; i < loops; ++i) {
            loopWith(senses::holdStill(world));
        }
    }

    // The bot turns by its command, and does not move or press a button.
    void loopTurning(int loops) {
        for (int i = 0; i < loops; ++i) {
            p341::UserCmd turn{};
            turn.yaw = cmd.yaw;
            turn.pitch = cmd.pitch;
            loopWith(cmdsWith(turn));
        }
    }

    void putBot(glm::vec3 origin, p341::ViewAngles view) {
        senses::placeLooking(world, slot, origin, view.yaw, view.pitch);
        cmd = senses::holdStill(world, slot);
    }

    void show(int enemy, glm::vec3 origin, bool isCrouched = false) {
        players::placeOnGround(world, enemy, origin, isCrouched);
        senses::look(world, enemy, decide::kWest);
    }

    // The enemy goes behind its screen, out of the view of every spot west of it.
    void hide(int enemy) { show(enemy, decide::spawnSpot(1, enemy % p341::kMaxTeamSize)); }

    bool sees(int enemy) const { return senses::seesNow(world, bot, enemy); }
};

// The bot stands on kBotSpot with `view` and sees the enemy on `spot` for the first time, in the
// last call. That call is the call 0 of its reaction.
inline void meet(Duel &duel, p341::ViewAngles view = {.yaw = 0.0f, .pitch = 0.0f},
                 glm::vec3 spot = kEnemySpot, bool isCrouched = false) {
    duel.putBot(kBotSpot, view);
    duel.show(kEnemy, spot, isCrouched);
    duel.loopStill();
    REQUIRE(duel.sees(kEnemy));
}

// `meet`, and then the calls of the reaction, with the bot still. The bot has its target.
inline void meetAndReact(Duel &duel, int difficulty,
                         p341::ViewAngles view = {.yaw = 0.0f, .pitch = 0.0f},
                         glm::vec3 spot = kEnemySpot, bool isCrouched = false) {
    meet(duel, view, spot, isCrouched);
    duel.loopStill(p341::difficultyRow(difficulty).reactionTicks);
    REQUIRE(duel.gunner().target() == kEnemy);
}

// --- Bursts --------------------------------------------------------------------------------------

// The ticks of the shots of each burst. A gap longer than the fire interval starts a new one.
inline std::vector<std::vector<std::uint64_t>> burstsOf(const std::vector<std::uint64_t> &shotTicks,
                                                        int fireInterval) {
    std::vector<std::vector<std::uint64_t>> bursts;
    for (const std::uint64_t tick : shotTicks) {
        if (bursts.empty() ||
            tick - bursts.back().back() > static_cast<std::uint64_t>(fireInterval)) {
            bursts.emplace_back();
        }
        bursts.back().push_back(tick);
    }
    return bursts;
}

// --- Strafe runs ---------------------------------------------------------------------------------

// The number of calls that each direction of a strafe lasted, in their order.
struct StrafeRuns {
    std::vector<int> lengths;
    float side = 0.0f;

    void add(float right) {
        if (lengths.empty() || right != side) {
            lengths.push_back(0);
            side = right;
        }
        ++lengths.back();
    }
};

// Every direction but the first and the last lasts kStrafeMinTicks to kStrafeMaxTicks calls, and
// they do not all last equally long. The first can go on from an earlier strafe, and the end of
// the run cuts the last.
inline void checkRuns(const StrafeRuns &runs) {
    constexpr std::size_t kFewestWholeRuns = 5;
    REQUIRE(runs.lengths.size() >= kFewestWholeRuns + 2);
    int shortest = runs.lengths[1];
    int longest = runs.lengths[1];
    for (std::size_t i = 1; i + 1 < runs.lengths.size(); ++i) {
        shortest = std::min(shortest, runs.lengths[i]);
        longest = std::max(longest, runs.lengths[i]);
    }
    CHECK(shortest >= p341::kStrafeMinTicks);
    CHECK(longest <= p341::kStrafeMaxTicks);
    CHECK(shortest < longest);
}

// --- A Gunner alone ------------------------------------------------------------------------------

// A Gunner of slot 0 with a weapon row and a level of its own, on the open field. It gets a belief
// of each enemy that `seen` and `remembered` name. The world keeps its base weapon.
struct Rig {
    p341::World world;
    p341::Gunner gunner;
    p341::Pcg32 rng = p341::pcg32Seed(decide::kSeed, 1);
    p341::WeaponRow row = shots::baseRow();
    p341::DifficultyRow level = p341::difficultyRow(decide::kDifficulty);
    std::vector<int> seen;
    std::vector<int> remembered;
    p341::Footwork footwork = p341::Footwork::Goal;
    p341::UserCmd cmd{};

    explicit Rig(int teamSize) {
        players::loadWorld(world, openField().map, decide::plainConfig(teamSize), decide::kSeed);
        world.tick(senses::holdStill(world));
        gunner.reset(kBot);
        senses::placeLooking(world, kBot, kBotSpot, decide::kEast);
        senses::placeLooking(world, kEnemy, kEnemySpot, decide::kWest);
        cmd = senses::holdStill(world, kBot);
    }

    // In slot order, as Perception gives them.
    std::vector<p341::Belief> beliefs() const {
        std::vector<p341::Belief> result;
        for (int enemy = kEnemy; enemy < p341::kMaxPlayers; ++enemy) {
            const bool isSeen = std::ranges::find(seen, enemy) != seen.end();
            const bool isRemembered = std::ranges::find(remembered, enemy) != remembered.end();
            if (isSeen || isRemembered) {
                const p341::PlayerState &player = playerOf(world, enemy);
                result.push_back({.slot = static_cast<std::uint8_t>(enemy),
                                  .source = p341::BeliefSource::Seen,
                                  .age = isSeen ? 0 : 1,
                                  .position = player.origin,
                                  .crouched = player.crouched});
            }
        }
        return result;
    }

    // One tick with `botCmd`, then `plan` and `act` with no movement and the view of the player.
    void loopWith(const p341::UserCmd &botCmd, int fightSlot) {
        world.tick(senses::holdStillBut(world, kBot, botCmd));
        footwork = gunner.plan(world, row, level, beliefs(), fightSlot, rng);
        const p341::PlayerState &player = playerOf(world, kBot);
        p341::UserCmd noMovement{};
        noMovement.yaw = player.yaw;
        cmd = gunner.act(world, noMovement, viewOf(player));
    }

    void loop(int fightSlot) {
        healOthers(world, kBot);
        shots::editPlayer(world, kBot, [](p341::PlayerState &player) {
            player.magazine[0] = shots::baseRow().magazine;
        });
        loopWith(cmd, fightSlot);
    }

    void loopStill(int fightSlot, int loops = 1) {
        for (int i = 0; i < loops; ++i) {
            loopWith(senses::holdStill(world, kBot), fightSlot);
        }
    }
};

} // namespace gunfight
