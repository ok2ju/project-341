#include <doctest/doctest.h>

#include "team_view.h"

#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"

#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;
using teamview::Frame;
using teamview::kHuman;

namespace {

// The largest values of the rule "On screen" of T15.
constexpr int32_t kLargestCount = 999;
constexpr int32_t kLargestScore = 99;
constexpr int kLastSlot = kMaxTeamSize - 1; // of team A, "Player 5"

struct Row {
    std::string name;
    Frame frame;
    std::string shown; // the elements that must be shown, and no other
    int markers = 0;
};

// The first Playing tick with the largest values, four teammates in view, a full kill feed of the
// longest line and the hit marker on.
Frame fullFrame(int viewSlot) {
    Frame frame = teamview::playingFrame();
    for (PlayerState &player : frame.state.players) {
        player.magazine[0] = kLargestCount;
        player.reserve[0] = kLargestCount;
        player.kills = kLargestCount;
        player.deaths = kLargestCount;
    }
    frame.state.roundsWon = {kLargestScore, kLargestScore};
    frame.viewSlot = viewSlot;
    frame.camera = teamview::cameraAt(scene::playerOf(frame.state, viewSlot).origin);
    teamview::lineUpTeam(frame.state, viewSlot, frame.camera);
    for (KillFeedRow &row : frame.hud.feed) {
        row = {.killer = kMaxPlayers - 1,
               .victim = kLastSlot,
               .zone = HitZone::Head,
               .ticksLeft = kKillFeedTicks};
    }
    frame.hud.feedCount = kMaxKillFeedRows;
    frame.hud.hitMarkerTicks = kHitMarkerTicks;
    frame.hud.hitMarkerZone = HitZone::Head;
    frame.hud.viewSlot = viewSlot;
    return frame;
}

Frame watchingFrame() {
    Frame frame = fullFrame(kLastSlot);
    teamview::setDead(frame.state, kHuman);
    return frame;
}

std::vector<Row> rows() {
    const std::string full =
        "Crosshair HitMarker Health Ammo RoundTimer RoundScore AliveCount Zone KillFeed";
    std::vector<Row> table;
    table.push_back({"a living human with four teammates in view", fullFrame(kHuman),
                     full + " TeammateMarkers TeamHealth", kMaxTeamSize - 1});
    table.push_back({"a dead human who watches slot 4", watchingFrame(),
                     full + " TeammateMarkers TeamHealth SpectatorLine", kMaxTeamSize - 2});

    Frame roundEnd = watchingFrame();
    roundEnd.state.phase = MatchPhase::RoundEnd;
    roundEnd.state.lastResult = RoundResult::TeamA;
    table.push_back({"the banner over a dead human who watches slot 4", roundEnd,
                     full + " RoundBanner TeammateMarkers TeamHealth SpectatorLine",
                     kMaxTeamSize - 2});

    Frame lost = roundEnd;
    lost.state.lastResult = RoundResult::TeamB;
    lost.hud = {};
    for (int slot = 0; slot < kMaxTeamSize; ++slot) {
        teamview::setDead(lost.state, slot);
    }
    table.push_back({"a dead team at the round end", lost,
                     "Health RoundTimer RoundScore AliveCount Zone RoundBanner TeamHealth"});

    for (const MatchPhase phase :
         {MatchPhase::Freeze, MatchPhase::Playing, MatchPhase::RoundEnd, MatchPhase::MatchEnd}) {
        Frame tab = watchingFrame();
        tab.state.phase = phase;
        tab.state.lastResult = RoundResult::TeamA;
        tab.state.roundsWon = {kLargestScore, kLargestScore - 1};
        tab.scoreboardOn = phase != MatchPhase::MatchEnd;
        table.push_back(
            {std::string("the scoreboard in ") + rounds::name(phase), tab, "Scoreboard"});
    }

    // `app` gives the team view in a solo match too. There is no teammate to show.
    Frame solo = teamview::playingFrame();
    solo.config.solo = true;
    solo.state = loadedState(solo.config);
    solo.state.phase = MatchPhase::Playing;
    solo.state.phaseTimer = 1;
    solo.camera = teamview::cameraAt(scene::playerOf(solo.state, kHuman).origin);
    table.push_back({"solo", solo, "Crosshair Health Ammo"});
    return table;
}

bool overlaps(const Rect &a, const Rect &b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

// The elements that overlap TeamHealth or SpectatorLine, as text. The markers stand on the world
// and may be anywhere.
std::string overlapErrors(const HudLayout &layout) {
    std::string errors;
    for (const HudElement element : {HudElement::TeamHealth, HudElement::SpectatorLine}) {
        for (const HudElement other : kElements) {
            if (other != element && other != HudElement::TeammateMarkers &&
                isShown(layout, element) && isShown(layout, other) &&
                overlaps(itemsOf(layout, element).bounds, itemsOf(layout, other).bounds)) {
                errors += std::string(name(element)) + " overlaps " + name(other) + ". ";
            }
        }
    }
    return errors;
}

} // namespace

// Criterion A3 (PLAN 10 and 11). The marker of a teammate at an edge of the view has a test of its
// own in markers_test.cpp.
TEST_CASE("team layout: every element stays on screen at the four sizes and each state shows its "
          "elements and no other (table: 9 states and 4 sizes)") {
    const std::vector<Row> table = rows();
    REQUIRE(table.size() == 9U);

    for (const Row &row : table) {
        for (const Size size : kSizes) {
            CAPTURE(row.name);
            const std::string window = text(size);
            CAPTURE(window);

            const HudLayout layout = teamview::layoutOf(row.frame, size);

            CHECK(shownElements(layout) == row.shown);
            REQUIRE(rangeErrors(layout) == "");
            CHECK(itemsOf(layout, HudElement::TeammateMarkers).textCount == row.markers);
            CHECK(offScreen(layout, size) == "");
            CHECK(boundsErrors(layout) == "");
            CHECK(overlapErrors(layout) == "");
        }
    }
}

// Criterion A3 and the worry "an old T15 layout changes with the team view empty". The tests of T15
// check the old elements without the team view. This one checks that the team view adds its three
// elements and moves nothing.
TEST_CASE("team layout: the elements of T15 are the same with and without the team view") {
    for (const Row &row : rows()) {
        CAPTURE(row.name);
        const HudLayout with = teamview::layoutOf(row.frame, kDesignSize);
        const HudLayout without = teamview::layoutWithoutTeam(row.frame, kDesignSize);
        for (const HudElement element : kElements) {
            CAPTURE(name(element));
            const bool isNew = element == HudElement::TeammateMarkers ||
                               element == HudElement::TeamHealth ||
                               element == HudElement::SpectatorLine;
            if (isNew) {
                CHECK_FALSE(isShown(without, element));
            } else {
                CHECK(teamview::itemsAsText(with, element) ==
                      teamview::itemsAsText(without, element));
            }
        }
    }
}
