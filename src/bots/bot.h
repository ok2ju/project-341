#pragma once

#include "bots/bot_team.h"
#include "bots/nav_graph.h"
#include "bots/perception.h"
#include "core/pcg32.h"
#include "sim/user_cmd.h"
#include "sim/world.h"

#include <cstdint>
#include <span>

namespace p341 {

// One bot (ADR 6.8, ADR 9). T20 holds its perception. T21 adds the decisions and T22 the aim.
class Bot {
  public:
    // Forgets every belief and seeds the generator of the bot from `seed` and `newSlot`. A slot
    // outside 0 to 9 has no player: such a bot holds no beliefs.
    void reset(int newSlot, uint64_t seed);

    // Reads the state and the events of the last tick. Call it once per tick, before World::tick.
    // In T20 the command keeps the view of the player and does nothing else.
    UserCmd think(const World &world, const NavGraph &graph, BotTeam &team);

    // The enemies that the bot saw or heard. Valid until the next `think` or `reset`. Empty before
    // `reset`.
    std::span<const Belief> beliefs() const { return perception.beliefs(); }

  private:
    Perception perception;
    Pcg32 rng;
    int slot = -1; // -1: no `reset` yet
};

} // namespace p341
