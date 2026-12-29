#pragma once

#include "sim/match_config.h"

namespace p341 {

// The neutral MatchConfig of PLAN 11. Every test starts from it and changes fields by name. A
// ticket that adds a MatchConfig field adds its neutral value here.
inline MatchConfig neutralMatchConfig() {
    MatchConfig config;
    config.teamSize = 1; // slots 0 and 5 are active
    config.freezeTicks = 0;
    config.zoneWinTicks = 0;
    config.roundLimitTicks = 0;
    config.skillsOn = false;
    return config;
}

} // namespace p341
