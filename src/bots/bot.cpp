#include "bots/bot.h"

#include "sim/limits.h"
#include "sim/world_state.h"

#include <cstddef>

namespace p341 {

void Bot::reset(int newSlot, uint64_t seed) {
    slot = newSlot;
    // `World` draws from stream 0, so the bot of slot 0 has stream 1.
    rng = pcg32Seed(seed, uint64_t{1} + static_cast<uint64_t>(newSlot));
    perception.clear();
}

UserCmd Bot::think(const World &world, const NavGraph & /*graph*/, BotTeam & /*team*/) {
    perception.update(world, slot, rng);
    UserCmd cmd{};
    if (slot >= 0 && slot < kMaxPlayers) {
        // An empty command has yaw 0 and would turn the player.
        const PlayerState &player = world.state().players[static_cast<std::size_t>(slot)];
        cmd.yaw = player.yaw;
        cmd.pitch = player.pitch;
    }
    return cmd;
}

} // namespace p341
