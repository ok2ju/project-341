#pragma once

#include "sim/limits.h"

#include <cstdint>

namespace p341 {

// NOLINTBEGIN(readability-magic-numbers): each value has a name, the field that it initializes

// The constants of the movement table in PLAN 6. The defaults are the values of that table.
struct MoveTuning {
    float gravity = 800.0f;
    float maxSpeed = 320.0f;
    float crouchSpeedFactor = 0.25f;
    float walkSpeedFactor = 0.5f; // [tune]
    float groundAccel = 10.0f;
    float airAccel = 1.0f;
    float friction = 6.0f;
    float stopSpeed = 100.0f;
    float jumpVelocity = 270.0f;
    float stepHeight = 18.0f;
    float minWalkNormalZ = 0.7f;
    float overclip = 1.001f;
    float airControl = 0.0f; // [tune], pm_aircontrol. 150 is strong
    bool autoHop = false;    // [tune], pm_autohop
};

// The rules of one match (ADR 6.4). A ticket adds the fields that it reads.
struct MatchConfig {
    int teamSize = 5;            // players per team, 1 to 5
    int roundsToWin = 7;         // rounds that a team needs to win the match
    int bansPerTeam = 1;         // used by the draft only
    int freezeTicks = 375;       // [tune]. 0: no freeze phase
    int zoneUnlockTicks = 3750;  // [tune]
    int zoneWinTicks = 1250;     // [tune]. 0: the zone is off
    int roundLimitTicks = 11250; // [tune]. 0: no limit
    int roundEndTicks = 375;     // [tune]
    bool solo = false;           // true: only slot 0 is active, and there are no rounds
    bool skillsOn = true;        // false: every skill button is ignored
    MoveTuning move;
    // The character ID of each slot, kNone = no character. The value of an inactive slot is
    // ignored.
    uint8_t characters[kMaxPlayers] = {
        kNone, kNone, kNone, kNone, kNone, kNone, kNone, kNone, kNone, kNone,
    };
};

// NOLINTEND(readability-magic-numbers): the end of the default values

} // namespace p341
