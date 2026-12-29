#include "bots/bot_team.h"

#include "sim/game_event.h"
#include "sim/match_config.h"
#include "sim/world_state.h"

#include <algorithm>
#include <cstddef>

namespace p341 {

bool isRoundStartTick(const World &world) {
    // A config with no freeze goes from Freeze to Playing inside the tick of the round start, so
    // that tick names Playing. With a freeze, a Playing event is the end of the freeze.
    const bool hasFreeze = !world.config().solo && world.config().freezeTicks != 0;
    const auto start = static_cast<uint8_t>(hasFreeze ? MatchPhase::Freeze : MatchPhase::Playing);
    return std::ranges::any_of(world.events(), [start](const GameEvent &event) {
        return event.type == EventType::MatchPhase && event.param == start;
    });
}

void BotTeam::reset(int newTeam, int /*difficulty*/, uint64_t /*seed*/, int /*humanSlot*/) {
    team = newTeam;
    fightTimers.fill(0);
}

void BotTeam::update(const World &world, const NavGraph & /*graph*/) {
    // A fight of kFightTicks covers exactly that many calls, the call of the Damage event
    // included (ADR 8 rule 4): the count goes down before the events of this call are read.
    for (int &timer : fightTimers) {
        timer = std::max(timer - 1, 0);
    }
    if (isRoundStartTick(world)) {
        fightTimers.fill(0);
    }
    for (const GameEvent &event : world.events()) {
        if (event.type != EventType::Damage) {
            continue;
        }
        for (const int slot : {int{event.player}, int{event.other}}) { // the victim, the attacker
            if (slot < kMaxPlayers && teamOf(slot) == team) {
                fightTimers[static_cast<std::size_t>(slot % kMaxTeamSize)] = kFightTicks;
            }
        }
    }
}

bool BotTeam::inFight(int slot) const {
    return slot >= 0 && slot < kMaxPlayers && teamOf(slot) == team &&
           fightTimers[static_cast<std::size_t>(slot % kMaxTeamSize)] > 0;
}

} // namespace p341
