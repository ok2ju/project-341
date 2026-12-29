#include "app/spectator.h"

#include "app/loop.h"
#include "bots/bot_team.h"
#include "sim/limits.h"
#include "sim/user_cmd.h"

#include <cstddef>

namespace p341 {

namespace {

bool isLiving(const WorldState &state, int slot) {
    const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    return player.active && player.alive;
}

// The first living player of the team of `slot`, in slot order from `slot` on. The order goes from
// the last slot of the team to its first one. -1: nobody lives.
int firstLiving(const WorldState &state, int slot) {
    const int teamStart = teamOf(slot) * kMaxTeamSize;
    for (int step = 0; step < kMaxTeamSize; ++step) {
        const int candidate = teamStart + ((slot - teamStart + step) % kMaxTeamSize);
        if (isLiving(state, candidate)) {
            return candidate;
        }
    }
    return -1;
}

// The one after `slot`, which is `slot` itself when nobody else lives.
int nextLiving(const WorldState &state, int slot) {
    const bool isLast = slot % kMaxTeamSize == kMaxTeamSize - 1;
    return firstLiving(state, isLast ? slot - (kMaxTeamSize - 1) : slot + 1);
}

} // namespace

Spectator::Spectator(int newHumanSlot) : humanSlot(newHumanSlot), watchedSlot(newHumanSlot) {}

void Spectator::tick(const WorldState &state, int escortSlot, uint16_t buttons) {
    const uint32_t pressed = buttons & ~uint32_t{lastButtons};
    lastButtons = buttons;
    if (isLiving(state, humanSlot)) {
        watchedSlot = humanSlot;
        wasDead = false;
        isFast = false;
        return;
    }

    int next = watchedSlot;
    if (!wasDead) {
        next = escortSlot >= 0 ? firstLiving(state, escortSlot) : nextLiving(state, humanSlot);
    } else if ((pressed & kButtonFire) != 0 || !isLiving(state, watchedSlot)) {
        next = nextLiving(state, watchedSlot);
    }
    if (next >= 0) {
        watchedSlot = next;
    }

    if (state.phase != MatchPhase::Playing) {
        isFast = false;
    } else if (wasDead && (pressed & kButtonJump) != 0) {
        isFast = !isFast;
    }
    wasDead = true;
}

int Spectator::speed() const { return isFast ? kFastForwardSpeed : 1; }

std::optional<ViewAngles> roundStartView(const World &world, int slot) {
    if (!isRoundStartTick(world)) {
        return std::nullopt;
    }
    const SpawnPoint *spawn = playerSpawn(world.map(), world.state(), slot);
    if (spawn == nullptr) {
        return std::nullopt;
    }
    return ViewAngles{.yaw = spawn->angle, .pitch = 0.0f};
}

} // namespace p341
