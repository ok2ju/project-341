#include "looks.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;
using looks::kEnemy;
using looks::kViewer;
using teamview::Frame;

namespace {

// The largest values of the rule "On screen" of T15.
constexpr std::int32_t kLargestCount = 999;
constexpr std::int32_t kLargestScore = 99;
constexpr int kLastSlot = kMaxTeamSize - 1; // of team A
constexpr glm::vec3 kSpot{-512.0f, 0.0f, 24.0f};

struct Row {
    std::string name;
    Frame frame;
    std::string shown; // the elements that must be shown, and no other
    int tags = kMaxTeamSize;
};

// Every player has `character`, the largest values, the full shield and full cooldowns. The
// teammates and the five enemies are in sight, the feed is full and the hit marker is on.
Frame fullFrame(std::uint8_t character, int viewSlot) {
    Frame frame = looks::skillFrame(character);
    const CharacterRow row = skills::characterRow(character);
    for (PlayerState &player : frame.state.players) {
        player.magazine.fill(kLargestCount);
        player.reserve.fill(kLargestCount);
        player.kills = kLargestCount;
        player.deaths = kLargestCount;
        player.shield = kShieldCap;
        for (const SkillCategory category : skills::kCategories) {
            player.cooldowns[static_cast<std::size_t>(category)] =
                skills::skillRow(skills::columnOf(row, category)).cooldownTicks;
        }
    }
    frame.state.roundsWon = {kLargestScore, kLargestScore};
    frame.viewSlot = viewSlot;
    scene::playerOf(frame.state, viewSlot).origin = kSpot;
    frame.camera = teamview::cameraAt(kSpot);
    teamview::lineUpTeam(frame.state, viewSlot, frame.camera);
    for (int slot = kEnemy; slot < kMaxPlayers; ++slot) {
        scene::playerOf(frame.state, slot).origin =
            kSpot + glm::vec3(500.0f, 100.0f * static_cast<float>(slot - 7), 0.0f);
    }
    for (KillFeedRow &feedRow : frame.hud.feed) {
        feedRow = {.killer = kMaxPlayers - 1,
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

std::vector<Row> rows(std::uint8_t character) {
    const std::string old =
        "Crosshair HitMarker Health Ammo RoundTimer RoundScore AliveCount Zone KillFeed ";
    std::vector<Row> table;
    table.push_back({"full cooldowns and the full shield", fullFrame(character, kViewer),
                     old + "TeammateMarkers TeamHealth Shield Skills NameTags"});

    Frame ready = fullFrame(character, kViewer);
    scene::playerOf(ready.state, kViewer).cooldowns = {};
    scene::playerOf(ready.state, kViewer).shield = 0;
    table.push_back(
        {"ready skills and no shield", ready, old + "TeammateMarkers TeamHealth Skills NameTags"});

    // The widest crosshair, with the signature weapon.
    Frame flying = fullFrame(character, kViewer);
    PlayerState &flyer = scene::playerOf(flying.state, kViewer);
    flyer.weaponSlot = kSignatureSlot;
    flyer.grounded = false;
    flyer.velocity = {kSpreadSpeedMax, 0.0f, 0.0f};
    table.push_back({"in the air with the signature weapon", flying,
                     old + "TeammateMarkers TeamHealth Shield Skills NameTags"});

    Frame watching = fullFrame(character, kLastSlot);
    teamview::setDead(watching.state, kViewer);
    table.push_back({"a dead human who watches a teammate", watching,
                     old + "TeammateMarkers TeamHealth SpectatorLine Shield Skills NameTags"});

    Frame roundEnd = watching;
    roundEnd.state.phase = MatchPhase::RoundEnd;
    roundEnd.state.lastResult = RoundResult::TeamA;
    table.push_back(
        {"the banner over a dead human who watches a teammate", roundEnd,
         old + "RoundBanner TeammateMarkers TeamHealth SpectatorLine Shield Skills NameTags"});

    Frame tab = fullFrame(character, kViewer);
    tab.scoreboardOn = true;
    table.push_back({"the scoreboard", tab, "Scoreboard", 0});
    return table;
}

bool overlaps(const Rect &a, const Rect &b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

// The elements that overlap Shield or Skills, as text. The markers and the name tags stand on the
// world and may be anywhere.
std::string overlapErrors(const HudLayout &layout) {
    std::string errors;
    for (const HudElement element : {HudElement::Shield, HudElement::Skills}) {
        for (const HudElement other : kElements) {
            if (other != element && other != HudElement::TeammateMarkers &&
                other != HudElement::NameTags && isShown(layout, element) &&
                isShown(layout, other) &&
                overlaps(itemsOf(layout, element).bounds, itemsOf(layout, other).bounds)) {
                errors +=
                    std::string(huds::name(element)) + " overlaps " + huds::name(other) + ". ";
            }
        }
    }
    return errors;
}

} // namespace

// Criterion A3 (PLAN 10 and 11, decision 298), and the worry "a new HUD element leaves the screen
// or covers another one".
TEST_CASE("skill layout: every element stays on screen at the four sizes and the shield and the "
          "icons cover nothing (table: 6 states of each character)") {
    const MapData map = skills::arena();
    for (const std::uint8_t character : looks::characterIds()) {
        for (const Row &row : rows(character)) {
            for (const Size size : kSizes) {
                CAPTURE(looks::nameOfCharacter(character));
                CAPTURE(row.name);
                CAPTURE(huds::text(size));
                const HudLayout layout = looks::layoutOf(row.frame, &map, size);
                CHECK(shownElements(layout) == row.shown);
                REQUIRE(rangeErrors(layout) == "");
                CHECK(itemsOf(layout, HudElement::NameTags).textCount == row.tags);
                CHECK(offScreen(layout, size) == "");
                CHECK(boundsErrors(layout) == "");
                CHECK(overlapErrors(layout) == "");
            }
        }
    }
}
