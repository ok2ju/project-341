#include <doctest/doctest.h>

#include "team_view.h"

#include "render/models.h"
#include "sim/weapon.h"

#include "acceptance/T10-teams-spawns-and-rounds/rounds.h"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace huds;
using teamview::Frame;
using teamview::kHuman;

namespace {

constexpr int kWatched = 3;

bool isGrey(glm::vec4 color) {
    return color.r == color.g && color.g == color.b && color.r < 1.0f && color.r > 0.0f;
}

// A dead human who watches slot 3.
Frame watchingFrame() {
    Frame frame = teamview::playingFrame();
    frame.viewSlot = kWatched;
    frame.camera = teamview::cameraAt(scene::playerOf(frame.state, kWatched).origin);
    teamview::setDead(frame.state, kHuman);
    return frame;
}

} // namespace

// Criterion R6, the list (PLAN 10, owner answer 4). Each teammate has a health of its own.
TEST_CASE("team health: one row per teammate of the human in slot order and a dead one is grey "
          "(table: 6 rows at 4 sizes)") {
    struct Row {
        std::string name;
        Frame frame;
        std::vector<std::pair<int, int>> list; // slot and health, from the top
    };
    const auto withHealth = [](Frame frame) {
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            PlayerState &player = scene::playerOf(frame.state, slot);
            player.health = player.active && player.alive ? 90 - slot : 0;
        }
        return frame;
    };
    std::vector<Row> rows;
    rows.push_back(
        {"all live", withHealth(teamview::playingFrame()), {{1, 89}, {2, 88}, {3, 87}, {4, 86}}});
    Frame oneDead = teamview::playingFrame();
    teamview::setDead(oneDead.state, 2);
    rows.push_back({"slot 2 is dead", withHealth(oneDead), {{1, 89}, {2, 0}, {3, 87}, {4, 86}}});
    rows.push_back({"the human is dead and slot 3 is watched",
                    withHealth(watchingFrame()),
                    {{1, 89}, {2, 88}, {3, 87}, {4, 86}}});
    rows.push_back(
        {"three players per team", withHealth(teamview::playingFrame(3)), {{1, 89}, {2, 88}}});
    rows.push_back({"one player per team", withHealth(teamview::playingFrame(1)), {}});
    Frame teamB = teamview::playingFrame();
    teamB.humanSlot = 7;
    teamB.viewSlot = 7;
    rows.push_back(
        {"the human is slot 7", withHealth(teamB), {{5, 85}, {6, 84}, {8, 82}, {9, 81}}});
    REQUIRE(rows.size() == 6U);

    for (const Row &row : rows) {
        for (const Size size : kSizes) {
            CAPTURE(row.name);
            const std::string window = text(size);
            CAPTURE(window);

            const HudLayout layout = teamview::layoutOf(row.frame, size);

            std::vector<std::string> expected;
            for (const auto &[slot, health] : row.list) {
                expected.push_back(nameOf(slot));
                expected.push_back(std::to_string(health));
            }
            CHECK(textsOf(layout, HudElement::TeamHealth) == joined(expected));
            const std::vector<Quad2d> panels = quadItems(layout, HudElement::TeamHealth);
            const std::vector<Text2d> texts = textItems(layout, HudElement::TeamHealth);
            CHECK(panels.size() == row.list.size());
            REQUIRE(texts.size() == 2U * row.list.size());
            for (std::size_t i = 0; i < row.list.size(); ++i) {
                const auto [slot, health] = row.list[i];
                CAPTURE(slot);
                const Text2d &player = texts[2 * i];
                const Text2d &value = texts[2 * i + 1];
                CHECK(player.pos.y == value.pos.y);
                CHECK((i == 0 || player.pos.y > texts[2 * i - 1].pos.y));
                CHECK(isGrey(player.color) == (health == 0));
                CHECK(isGrey(value.color) == (health == 0));
                if (health > 0) {
                    CHECK_NEAR(glm::vec3(player.color), teamColor(teamOf(slot)));
                    CHECK_NEAR(glm::vec3(value.color), teamColor(teamOf(slot)));
                }
            }
            if (!row.list.empty()) {
                const Rect &bounds = itemsOf(layout, HudElement::TeamHealth).bounds;
                CHECK(bounds.x + bounds.w < centreOf(size).x);
            }
        }
    }
}

// Criterion R6, the line (owner answer 2).
TEST_CASE("spectator line: it names the watched player and the two keys and shows only while a "
          "living teammate is watched") {
    const std::string keys = "   Left mouse: next player   Space: fast-forward";
    const auto lineOf = [](const Frame &frame) {
        return textsOf(teamview::layoutOf(frame, kDesignSize), HudElement::SpectatorLine);
    };
    Frame frame = watchingFrame();
    CHECK(lineOf(frame) == "Player 4" + keys);
    frame.viewSlot = 1;
    CHECK(lineOf(frame) == "Player 2" + keys);

    // The watched player dies, and no other teammate lives.
    Frame lost = watchingFrame();
    for (int slot = 0; slot < kMaxTeamSize; ++slot) {
        teamview::setDead(lost.state, slot);
    }
    CHECK_FALSE(isShown(teamview::layoutOf(lost, kDesignSize), HudElement::SpectatorLine));

    const Frame living = teamview::playingFrame();
    CHECK_FALSE(isShown(teamview::layoutOf(living, kDesignSize), HudElement::SpectatorLine));

    // A dead human that watches nobody: every teammate was dead before.
    Frame alone = lost;
    alone.viewSlot = kHuman;
    CHECK_FALSE(isShown(teamview::layoutOf(alone, kDesignSize), HudElement::SpectatorLine));
}

// Criterion R7, the values (owner answer 2). The two players differ in every value.
TEST_CASE("watched player: the health and the ammunition and the crosshair are those of the "
          "watched player") {
    Frame frame = watchingFrame();
    PlayerState &watched = scene::playerOf(frame.state, kWatched);
    watched.health = 42;
    watched.magazine[0] = 7;
    watched.grounded = false;
    watched.velocity = {kSpreadSpeedMax, 0.0f, 0.0f};
    scene::playerOf(frame.state, kHuman).magazine[0] = 19;
    const float spread = currentSpread(frame.state, kWatched);
    REQUIRE(spread > currentSpread(frame.state, kHuman));

    const HudLayout layout = teamview::layoutOf(frame, kDesignSize);

    CHECK(textsOf(layout, HudElement::Health) == "42");
    CHECK(textsOf(layout, HudElement::Ammo) == "7");
    const auto gaps = crosshairGaps(layout, kDesignSize);
    const float gap =
        crosshairGap(spread, kDefaultHorizontalFov, kDesignSize.width, kDesignSize.height);
    CHECK_MESSAGE(hasGap(gaps, gap), text(gaps) << " is not " << gap);
}

// Criterion R7, the change of the view slot (ADR 10, rule 4).
TEST_CASE("watched player: a new view slot ends the old hit marker and keeps the feed and sees its "
          "own hit in the same tick") {
    const auto markedHud = [] {
        HudState hud;
        tick(hud, kHuman, {deathOf(6, 1, HitZone::Body), damageOf(5, kHuman, HitZone::Body)});
        REQUIRE(hud.hitMarkerTicks == kHitMarkerTicks);
        REQUIRE(hud.feedCount == 1);
        return hud;
    };

    HudState same = markedHud();
    tick(same, kHuman, {});
    CHECK(same.hitMarkerTicks == kHitMarkerTicks - 1);
    CHECK(same.viewSlot == kHuman);

    HudState changed = markedHud();
    tick(changed, kWatched, {});
    CHECK(changed.hitMarkerTicks == 0);
    CHECK(changed.viewSlot == kWatched);
    REQUIRE(changed.feedCount == 1);
    CHECK(changed.feed[0].killer == 1);
    CHECK(changed.feed[0].victim == 6);
    CHECK(changed.feed[0].ticksLeft == kKillFeedTicks - 1);
    tick(changed, kHuman, {}); // the old marker does not come back
    CHECK(changed.hitMarkerTicks == 0);

    HudState newHit = markedHud();
    tick(newHit, kWatched, {damageOf(5, kWatched, HitZone::Head)});
    CHECK(newHit.hitMarkerTicks == kHitMarkerTicks);
    CHECK(newHit.hitMarkerZone == HitZone::Head);
    tick(newHit, kWatched, {});
    CHECK(newHit.hitMarkerTicks == kHitMarkerTicks - 1);

    HudState oldHit = markedHud();
    tick(oldHit, kWatched, {damageOf(5, kHuman, HitZone::Head)});
    CHECK(oldHit.hitMarkerTicks == 0);
}

// Criterion R8 (PLAN 10, decisions 305 and 144). The rows, the headings and the score are those of
// the match end, which the tests of T15 check.
TEST_CASE("scoreboard: Tab shows it in every phase with a title that names no winner (table: 1v1 "
          "and 5v5 in 3 phases)") {
    for (const int teamSize : {1, kMaxTeamSize}) {
        CAPTURE(teamSize);
        Frame frame = teamview::playingFrame(teamSize);
        for (int slot = 0; slot < kMaxPlayers; ++slot) {
            PlayerState &player = scene::playerOf(frame.state, slot);
            player.kills = 10 + slot;
            player.deaths = 20 + slot;
        }
        teamview::setDead(frame.state, kMaxTeamSize);
        frame.state.roundsWon = {2, 5};
        frame.state.lastResult = RoundResult::TeamB;

        Frame ended = frame;
        ended.state.phase = MatchPhase::MatchEnd;
        ended.scoreboardOn = true;
        const HudLayout end = teamview::layoutOf(ended, kDesignSize);
        const std::vector<Text2d> endTexts = textItems(end, HudElement::Scoreboard);
        const std::size_t textCount = 6U + 4U * 2U * static_cast<std::size_t>(teamSize);
        REQUIRE(endTexts.size() == textCount);
        CHECK(endTexts[0].text == "TEAM B WINS");
        CHECK(endTexts[1].text == "2 : 5");

        for (const MatchPhase phase :
             {MatchPhase::Freeze, MatchPhase::Playing, MatchPhase::RoundEnd}) {
            CAPTURE(phase);
            frame.state.phase = phase;

            frame.scoreboardOn = true;
            const HudLayout layout = teamview::layoutOf(frame, kDesignSize);
            CHECK(shownElements(layout) == "Scoreboard");
            const std::vector<Text2d> texts = textItems(layout, HudElement::Scoreboard);
            REQUIRE(texts.size() == textCount);
            CHECK(texts[0].text == "SCOREBOARD");
            CHECK_NEAR(glm::vec3(texts[0].color), glm::vec3(1.0f));
            for (std::size_t i = 1; i < texts.size(); ++i) {
                CHECK(teamview::text(texts[i]) == teamview::text(endTexts[i]));
            }
            CHECK(itemsOf(layout, HudElement::Scoreboard).quadCount ==
                  itemsOf(end, HudElement::Scoreboard).quadCount);
            CHECK(shownElements(teamview::layoutWithoutTeam(frame, kDesignSize)) == "Scoreboard");

            frame.scoreboardOn = false;
            CHECK_FALSE(isShown(teamview::layoutOf(frame, kDesignSize), HudElement::Scoreboard));
        }
    }
}
