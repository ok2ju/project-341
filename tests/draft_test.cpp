#include <doctest/doctest.h>

#include "sim/character.h"
#include "sim/draft.h"
#include "sim/limits.h"

using namespace p341;

// The rule of `autoDraft` that no acceptance test of T26 covers. `Match::start` calls it before
// `World::load` refuses a wrong team size, so it must not write past the picks.
TEST_CASE("auto-draft: a team size outside the range fills no more than the picks of each team") {
    // Two rows and 3 bans per team keep every call on the small-roster rule of PLAN 15.
    const auto roster = characterTable().first(2);
    constexpr int kBans = 3;

    const DraftState full = autoDraft(1, kMaxTeamSize, kBans, roster);
    CHECK(full.picks[1].back() != kNone);
    CHECK(autoDraft(1, kMaxTeamSize + 1, kBans, roster) == full);

    const DraftState none = autoDraft(1, 0, kBans, roster);
    CHECK(none.picks[0].front() == kNone);
    CHECK(autoDraft(1, -1, kBans, roster) == none);
}
