#include <doctest/doctest.h>

#include "huds.h"

#include <cstddef>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;

namespace {

constexpr int kViewSlot = 0;

// A Playing state for the layout of a feed. The slots of a row need not be active.
struct PlayingState {
    MatchConfig config = neutralMatchConfig();
    WorldState state = loadedState(config);

    PlayingState() {
        state.phase = MatchPhase::Playing;
        state.phaseTimer = 1;
        state.roundTimer = 1;
    }
};

std::string feedTexts(const PlayingState &playing, const HudState &hud) {
    return textsOf(layoutOf(playing.state, playing.config, kViewSlot, kDesignSize, hud),
                   HudElement::KillFeed);
}

} // namespace

// Criterion R2, one event (PLAN 10, ADR 6.7), and the worry "the kill feed swaps killer and victim
// or drops the hit zone". `player` of a Death event is the victim and `other` is the killer.
TEST_CASE("kill feed: a Death event gives one row and one text with the killer and the victim "
          "and the zone (table: 6 events)") {
    struct Row {
        int victim;
        int killer;
        HitZone zone;
        std::string text;
    };
    const std::vector<Row> rows = {
        {5, 0, HitZone::Body, "Player 1 > Player 6 (body)"},
        {0, 5, HitZone::Head, "Player 6 > Player 1 (head)"},
        {9, 4, HitZone::Legs, "Player 5 > Player 10 (legs)"},
        {5, 0, HitZone::None, "Player 1 > Player 6"},
        {5, 5, HitZone::None, "Player 6 died"},     // a death by own splash
        {5, kNone, HitZone::None, "Player 6 died"}, // a death with no killer
    };
    const PlayingState playing;

    for (const Row &row : rows) {
        CAPTURE(row.text);
        HudState hud;

        tick(hud, kViewSlot, {deathOf(row.victim, row.killer, row.zone)});

        CHECK(text(hud) == "feed " + feedRow(row.killer, row.victim, row.zone, kKillFeedTicks) +
                               ", marker 0 None");
        CHECK(feedTexts(playing, hud) == row.text);
    }
}

// Criterion R2, a full feed. One call gets two events more than the feed holds. The killers are
// slots 0 to 4 and the victims slots 5 to 9, so every event is another pair.
TEST_CASE("kill feed: the rows keep the order of the events and the oldest row leaves a full "
          "feed") {
    const int eventCount = kMaxKillFeedRows + 2;
    REQUIRE(eventCount <= kMaxTeamSize * kMaxTeamSize);
    const auto killerOf = [](int i) { return i % kMaxTeamSize; };
    const auto victimOf = [](int i) { return kMaxTeamSize + (i / kMaxTeamSize); };
    std::vector<GameEvent> events;
    std::string rows;
    std::vector<std::string> lines;
    for (int i = 0; i < eventCount; ++i) {
        events.push_back(deathOf(victimOf(i), killerOf(i), HitZone::Body));
        if (i >= 2) {
            rows += " " + feedRow(killerOf(i), victimOf(i), HitZone::Body, kKillFeedTicks);
            lines.push_back(nameOf(killerOf(i)) + " > " + nameOf(victimOf(i)) + " (body)");
        }
    }
    const PlayingState playing;
    HudState hud;

    tick(hud, kViewSlot, events);

    CHECK(hud.feedCount == kMaxKillFeedRows);
    CHECK(text(hud) == "feed" + rows + ", marker 0 None");
    CHECK(feedTexts(playing, hud) == joined(lines));
}

// Criterion R2, the time of a row, and the worry "the kill feed never loses a row". A row shows
// for `kKillFeedTicks` calls: the call that adds it and the next `kKillFeedTicks` - 1.
TEST_CASE("kill feed: a row leaves after kKillFeedTicks calls of tickHud") {
    const PlayingState playing;
    HudState hud;

    tick(hud, kViewSlot, {deathOf(5, 0, HitZone::Body)});
    idle(hud, kViewSlot, kKillFeedTicks - 1);
    CHECK(text(hud) == "feed " + feedRow(0, 5, HitZone::Body, 1) + ", marker 0 None");
    CHECK(feedTexts(playing, hud) == "Player 1 > Player 6 (body)");

    // The first row leaves before the event of the same call adds the next one.
    tick(hud, kViewSlot, {deathOf(1, 6, HitZone::Head)});
    CHECK(text(hud) == "feed " + feedRow(6, 1, HitZone::Head, kKillFeedTicks) + ", marker 0 None");
    CHECK(feedTexts(playing, hud) == "Player 7 > Player 2 (head)");

    idle(hud, kViewSlot, kKillFeedTicks - 1);
    CHECK(text(hud) == "feed " + feedRow(6, 1, HitZone::Head, 1) + ", marker 0 None");

    idle(hud, kViewSlot, 1);
    CHECK(text(hud) == kEmptyHud);
    const HudLayout layout = layoutOf(playing.state, playing.config, kViewSlot, kDesignSize, hud);
    CHECK_FALSE(isShown(layout, HudElement::KillFeed));
}

// Criterion R3, the events (ADR 6.7), and the worry "the hit marker shows for a hit by another
// player". `player` of a Damage event is the victim and `other` is the attacker.
TEST_CASE("hit marker: only a Damage event with the view slot as attacker of another player "
          "starts it (table: 18 event lists)") {
    const std::string marked = ", marker " + std::to_string(kHitMarkerTicks) + " ";
    struct Row {
        std::string name;
        int viewSlot;
        std::vector<GameEvent> events;
        std::string hud; // `text` of the HudState after one call
    };
    std::vector<Row> rows = {
        {"a body hit by the view slot",
         0,
         {damageOf(5, 0, HitZone::Body)},
         "feed" + marked + "Body"},
        {"a head hit by the view slot",
         0,
         {damageOf(5, 0, HitZone::Head)},
         "feed" + marked + "Head"},
        {"a hit by view slot 5", 5, {damageOf(0, 5, HitZone::Legs)}, "feed" + marked + "Legs"},
        {"a hit on a teammate by the view slot",
         0,
         {damageOf(1, 0, HitZone::Body)},
         "feed" + marked + "Body"},
        {"the zone of the last hit",
         0,
         {damageOf(5, 0, HitZone::Body), damageOf(6, 0, HitZone::Head)},
         "feed" + marked + "Head"},
        {"a hit by another player", 0, {damageOf(5, 1, HitZone::Head)}, kEmptyHud},
        {"a hit on the view slot", 0, {damageOf(0, 5, HitZone::Head)}, kEmptyHud},
        {"a hit of the view slot on itself", 0, {damageOf(0, 0, HitZone::None)}, kEmptyHud},
        {"a hit with no attacker", 0, {damageOf(5, kNone, HitZone::None)}, kEmptyHud},
        {"a kill by the view slot with no Damage event",
         0,
         {deathOf(5, 0, HitZone::Head)},
         "feed " + feedRow(0, 5, HitZone::Head, kKillFeedTicks) + ", marker 0 None"},
    };
    // Every other event type, with the view slot in both slots: no field changes.
    for (const EventType type :
         {EventType::Jump, EventType::Land, EventType::Footstep, EventType::JumpPad,
          EventType::WeaponFire, EventType::Impact, EventType::ZoneUnlock, EventType::MatchPhase}) {
        rows.push_back({std::string("the event ") + shots::name(type),
                        0,
                        {eventOf(type, 5, 0, HitZone::Head), eventOf(type, 0, 5, HitZone::Head)},
                        kEmptyHud});
    }
    REQUIRE(rows.size() == 18U);

    for (const Row &row : rows) {
        CAPTURE(row.name);
        HudState hud;

        tick(hud, row.viewSlot, row.events);

        CHECK(text(hud) == row.hud);
    }
}

// Criterion R3, the time and the place of the marker. It shows for `kHitMarkerTicks` calls: the
// call of the hit and the next `kHitMarkerTicks` - 1.
TEST_CASE("hit marker: it shows around the centre as quads for kHitMarkerTicks calls of tickHud") {
    const PlayingState playing;
    HudState hud;

    tick(hud, kViewSlot, {damageOf(5, kViewSlot, HitZone::Head)});
    idle(hud, kViewSlot, kHitMarkerTicks - 1);
    CHECK(text(hud) == "feed, marker 1 Head");
    for (const Size size : kSizes) {
        const std::string window = text(size);
        CAPTURE(window);
        const HudLayout layout = layoutOf(playing.state, playing.config, kViewSlot, size, hud);
        const HudItems &marker = itemsOf(layout, HudElement::HitMarker);
        CHECK(marker.quadCount >= 1);
        CHECK(marker.textCount == 0);
        CHECK_MESSAGE(contains(marker.bounds, centreOf(size)),
                      "the centre is outside the bounds " << text(marker.bounds));
    }

    idle(hud, kViewSlot, 1);
    CHECK(hud.hitMarkerTicks == 0);
    const HudLayout layout = layoutOf(playing.state, playing.config, kViewSlot, kDesignSize, hud);
    CHECK_FALSE(isShown(layout, HudElement::HitMarker));
}

// Criteria R2 and R3, the real path: the events of `world.events()` after a kill on a fixture map.
// The target has 1 health, so the one shot kills it. The shooter gets the feed line and the hit
// marker. The target gets the feed line and no marker.
TEST_CASE("kill feed: a kill on a map gives the line of the shot to both players and the hit "
          "marker to the shooter (2 zones)") {
    struct Row {
        HitZone zone;
        std::string text;
    };
    const std::vector<Row> rows = {
        {HitZone::Head, "Player 1 > Player 6 (head)"},
        {HitZone::Body, "Player 1 > Player 6 (body)"},
    };

    for (const Row &row : rows) {
        CAPTURE(row.text);
        weapons::PlayingWorld round;
        World &world = round.world;
        shots::placeDuel(world);
        shots::editPlayer(world, shots::kTarget, [](PlayerState &player) { player.health = 1; });
        HudState shooterHud;
        HudState targetHud;

        shots::shootAt(world, shots::kShooter, shots::targetPoint(world, shots::kTarget, row.zone));
        const GameEvent death = shots::theEvent(world, EventType::Death);
        REQUIRE(int{death.player} == shots::kTarget);
        REQUIRE(int{death.other} == shots::kShooter);
        REQUIRE(death.zone == row.zone);
        REQUIRE(world.state().phase != MatchPhase::MatchEnd);
        tickHud(shooterHud, world.events(), shots::kShooter);
        tickHud(targetHud, world.events(), shots::kTarget);

        const std::string feed =
            "feed " + feedRow(shots::kShooter, shots::kTarget, row.zone, kKillFeedTicks);
        CHECK(text(shooterHud) ==
              feed + ", marker " + std::to_string(kHitMarkerTicks) + " " + shots::name(row.zone));
        CHECK(text(targetHud) == feed + ", marker 0 None");

        const HudLayout shooterLayout =
            layoutOf(world.state(), world.config(), shots::kShooter, kDesignSize, shooterHud);
        CHECK(textsOf(shooterLayout, HudElement::KillFeed) == row.text);
        CHECK(isShown(shooterLayout, HudElement::HitMarker));
        const HudLayout targetLayout =
            layoutOf(world.state(), world.config(), shots::kTarget, kDesignSize, targetHud);
        CHECK(textsOf(targetLayout, HudElement::KillFeed) == row.text);
        CHECK_FALSE(isShown(targetLayout, HudElement::HitMarker));
    }
}
