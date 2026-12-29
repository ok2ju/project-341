#pragma once

#include "sim/view.h"
#include "sim/world.h"
#include "sim/world_state.h"

#include <cstdint>
#include <optional>

namespace p341 {

// Whom the human watches, and how fast (ADR 7). It needs no window, so a test can drive it.
class Spectator {
  public:
    explicit Spectator(int newHumanSlot);

    // Call it once after each tick. `state` is the state after the tick, `escortSlot` is that of
    // the team of the human (-1: none), and `buttons` are those of the command of the human in that
    // tick. The view goes to the escort when the human dies, to the next living teammate on a press
    // of the fire button or when the watched player dies, and back when the human lives. A press of
    // the jump button switches the fast-forward. A button that is held through the death of the
    // human does nothing.
    void tick(const WorldState &state, int escortSlot, uint16_t buttons);

    // The human, or a living teammate. With no living teammate it stays where it is.
    int viewSlot() const { return watchedSlot; }

    int speed() const; // kFastForwardSpeed while the fast-forward is on, else 1

  private:
    int humanSlot;
    int watchedSlot;
    uint16_t lastButtons = 0;
    bool wasDead = false; // the human, in the last tick
    bool isFast = false;
};

// The view of the spawn point of `slot` when the last tick started a round: its angle and pitch 0.
// Empty after any other tick.
std::optional<ViewAngles> roundStartView(const World &world, int slot);

} // namespace p341
