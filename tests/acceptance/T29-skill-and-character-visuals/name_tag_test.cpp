#include "looks.h"

#include <glm/glm.hpp>

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;
using looks::kEnemy;
using looks::kViewer;
using teamview::Frame;

namespace {

constexpr float kPlaceTolerance = 0.05f; // pixels. The test and the code round differently

// The viewer at X -128 looks along +X at the enemy at X 128. A wall of `skills::wallArena` stands
// between them.
constexpr glm::vec3 kEye = skills::kUserSpot;
constexpr glm::vec3 kAhead = skills::kTeammateSpot;
constexpr glm::vec3 kBeside{128.0f, 200.0f, 24.0f}; // past the end of that wall
constexpr glm::vec3 kBehindViewer{-600.0f, 0.0f, 24.0f};

// Two players per team. The enemy is a Mast at `origin`. The other two stand behind the camera.
Frame duel(glm::vec3 origin, bool isCrouched = false) {
    Frame frame = looks::skillFrame(skills::bolt(), 2);
    frame.camera = teamview::cameraAt(kEye);
    scene::playerOf(frame.state, kViewer).origin = kEye;
    scene::playerOf(frame.state, kViewer + 1).origin = kBehindViewer;
    scene::playerOf(frame.state, kEnemy + 1).origin = kBehindViewer + glm::vec3(0.0f, 99.0f, 0.0f);
    PlayerState &enemy = scene::playerOf(frame.state, kEnemy);
    enemy.character = skills::mast();
    enemy.origin = origin;
    enemy.crouched = isCrouched;
    return frame;
}

glm::vec3 headCentre(glm::vec3 origin, bool isCrouched) {
    const HitVolumes volumes = hitVolumes(isCrouched);
    return origin + (volumes.headMins + volumes.headMaxs) * 0.5f;
}

// True when no brush is between the eye of a player at `from` and `point`.
bool isClear(const MapData &map, glm::vec3 point, glm::vec3 from = kEye) {
    return traceBox(map, teamview::cameraAt(from).eye, point, glm::vec3(0.0f), glm::vec3(0.0f))
               .fraction == 1.0f;
}

std::string tags(const Frame &frame, const MapData *map, Size size = kDesignSize) {
    return textsOf(looks::layoutOf(frame, map, size), HudElement::NameTags);
}

// A wall in front of the enemy at `kAhead`, from Z `low` to Z `high`.
MapData wallAt(float low, float high) {
    return skills::arena(movement::box({skills::kLowWallNearTarget, -64.0f, low},
                                       {skills::kLowWallNearTarget + 10.0f, 64.0f, high}, "wall"));
}

} // namespace

// Criterion R9, the place and the look. The expected pixel comes from `teamview::pixelOf`, which
// uses no function of `render`.
TEST_CASE("name tag: an enemy in the open has its name over its head in the colour of its team "
          "(table: 8 rows at 4 sizes)") {
    const MapData map = skills::arena();
    struct Row {
        const char *name;
        Frame frame;
        glm::vec3 origin; // where the box of the enemy is drawn
        bool isCrouched = false;
        int slot = kEnemy;
    };
    std::vector<Row> rows;
    rows.push_back({"ahead", duel(kAhead), kAhead});
    rows.push_back({"beside", duel(kBeside), kBeside});
    rows.push_back({"crouched", duel(kAhead, true), kAhead, true});
    const glm::vec3 distant{1000.0f, -300.0f, 24.0f};
    rows.push_back({"far away", duel(distant), distant});
    Frame zoomed = duel(kAhead);
    zoomed.horizontalFov = 40.0f;
    rows.push_back({"zoomed", zoomed, kAhead});

    Frame moving = duel(kBeside);
    moving.previous = moving.state;
    scene::playerOf(*moving.previous, kEnemy).origin = kAhead;
    moving.alpha = 0.25f;
    rows.push_back({"between two states", moving, kAhead + (kBeside - kAhead) * 0.25f});
    Frame respawned = moving;
    teamview::setDead(*respawned.previous, kEnemy);
    rows.push_back({"dead in the state before", respawned, kBeside});

    // The viewer is slot 5 and sees slot 0 of team A.
    Frame teamB = duel(kBehindViewer);
    teamB.viewSlot = kEnemy;
    teamB.humanSlot = kEnemy;
    scene::playerOf(teamB.state, kViewer).origin = kAhead;
    rows.push_back({"a viewer of team B", teamB, kAhead, false, kViewer});

    for (const Row &row : rows) {
        for (const Size size : kSizes) {
            CAPTURE(row.name);
            CAPTURE(huds::text(size));
            const HudLayout layout = looks::layoutOf(row.frame, &map, size);
            const std::vector<Quad2d> quads = quadItems(layout, HudElement::NameTags);
            const std::vector<Text2d> texts = textItems(layout, HudElement::NameTags);
            REQUIRE(quads.size() == 1U);
            REQUIRE(texts.size() == 1U);
            CHECK(texts[0].text == (row.slot == kEnemy ? "Mast" : "Bolt"));

            const glm::vec2 expected =
                teamview::pixelOf(row.frame.camera, teamview::anchorOf(row.origin, row.isCrouched),
                                  size, row.frame.horizontalFov);
            CAPTURE(expected.x);
            CAPTURE(expected.y);
            const Rect &square = quads[0].rect;
            CAPTURE(huds::text(square));
            CHECK(square.w > 0.0f);
            CHECK(std::abs(square.w - square.h) <= kPixelTolerance);
            CHECK(std::abs(square.x + square.w / 2.0f - expected.x) <= kPlaceTolerance);
            CHECK(std::abs(square.y + square.h - expected.y) <= kPlaceTolerance);
            const Rect line = textRect(font(), texts[0]);
            CHECK(std::abs(line.x + line.w / 2.0f - expected.x) <= kPlaceTolerance);
            CHECK(line.y + line.h <= square.y + kPlaceTolerance);

            CHECK_NEAR(glm::vec3(quads[0].color), teamColor(teamOf(row.slot)));
            CHECK_NEAR(glm::vec3(texts[0].color), teamColor(teamOf(row.slot)));
        }
    }
}

// Criterion R9 and PLAN 14, limit 8, and the worry "a name tag shows an enemy through a wall". The
// ray goes to the middle of the head box, so the rows hide or show it apart from the body and from
// the place of the tag.
TEST_CASE("name tag: a wall hides it exactly when it hides the middle of the head box (table: 9 "
          "rows)") {
    const MapData open = skills::arena();
    const MapData wall = skills::wallArena();
    const MapData low = skills::lowWallArena(skills::kLowWallNearTarget);
    const float headZ = headCentre(kAhead, false).z;
    const MapData upToHead = wallAt(0.0f, headZ + 7.0f);
    const MapData overHead = wallAt(headZ + 7.0f, 128.0f);

    // The rays that make the rows below mean what they say.
    const glm::vec3 anchor = teamview::anchorOf(kAhead, false);
    REQUIRE_FALSE(isClear(low, kAhead));
    REQUIRE(isClear(low, headCentre(kAhead, false)));
    REQUIRE_FALSE(isClear(low, headCentre(kAhead, true)));
    REQUIRE(isClear(upToHead, anchor));
    REQUIRE_FALSE(isClear(overHead, anchor));

    // The camera stays behind the wall, and its player stands where it sees past the wall.
    const glm::vec3 openSpot{kEye.x, 300.0f, kEye.z};
    REQUIRE(isClear(wall, headCentre(kAhead, false), openSpot));
    Frame apart = duel(kAhead);
    scene::playerOf(apart.state, kViewer).origin = openSpot;

    struct Row {
        const char *name;
        Frame frame;
        const MapData *map;
        bool hasTag;
    };
    Frame leaving = duel(kAhead); // it goes behind the wall in this tick
    leaving.previous = leaving.state;
    scene::playerOf(*leaving.previous, kEnemy).origin = kBeside;
    Frame stillSeen = leaving;
    stillSeen.alpha = 0.0f;
    const std::vector<Row> rows = {
        {"no wall", duel(kAhead), &open, true},
        {"behind a wall", duel(kAhead), &wall, false},
        {"a wall that hides the body only", duel(kAhead), &low, true},
        {"crouched behind that wall", duel(kAhead, true), &low, false},
        {"a wall that hides the head and not the place of the tag", duel(kAhead), &upToHead, false},
        {"a beam that hides the place of the tag and not the head", duel(kAhead), &overHead, true},
        {"drawn beside the wall at alpha 0", stillSeen, &wall, true},
        {"drawn behind the wall at alpha 1", leaving, &wall, false},
        {"seen by the player and not from the camera", apart, &wall, false},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        CHECK(tags(row.frame, row.map) == (row.hasTag ? "Mast" : ""));
    }
}

TEST_CASE("name tag: only living enemies in the view have one and only with a map and a team view "
          "(table: 7 rows)") {
    const MapData map = skills::arena();
    const Frame seen = duel(kAhead);
    REQUIRE(tags(seen, &map) == "Mast");

    CHECK(tags(seen, nullptr) == "");
    CHECK_FALSE(isShown(teamview::layoutWithoutTeam(seen, kDesignSize), HudElement::NameTags));

    struct Row {
        const char *name;
        Frame frame;
    };
    std::vector<Row> rows;
    Frame dead = seen;
    teamview::setDead(dead.state, kEnemy);
    rows.push_back({"dead", dead});
    Frame inactive = seen;
    scene::playerOf(inactive.state, kEnemy).active = false;
    rows.push_back({"inactive", inactive});
    rows.push_back({"behind the camera", duel(kBehindViewer)});
    Frame tab = seen;
    tab.scoreboardOn = true;
    rows.push_back({"under the scoreboard", tab});
    Frame teammate = duel(kBehindViewer);
    scene::playerOf(teammate.state, kViewer + 1).origin = kAhead;
    rows.push_back({"a teammate and no enemy", teammate});
    for (const Row &row : rows) {
        CAPTURE(row.name);
        CHECK(tags(row.frame, &map) == "");
    }
}

// Criterion R9: a tag is whole or not there. The place of the tag goes from well inside the view to
// its edge. The square and the name stand on that place, so at the bottom edge the tag is whole up
// to the last pixel.
TEST_CASE("name tag: at an edge of the view it is whole or not there (table: 4 edges at 4 sizes)") {
    constexpr float kDepth = 300.0f;
    constexpr float kMiddleZ = 256.0f; // of the arena, so both edges are between floor and ceiling
    const MapData map = skills::arena();
    struct Edge {
        const char *name;
        glm::vec2 way;      // from the middle of the view: right and up
        float shownInside;  // pixels from the edge, where the tag is whole
        float hiddenInside; // below 0: outside the view
    };
    const std::vector<Edge> edges = {
        {"left", {-1.0f, 0.0f}, 200.0f, 1.0f},
        {"right", {1.0f, 0.0f}, 200.0f, 1.0f},
        {"top", {0.0f, 1.0f}, 200.0f, 1.0f},
        {"bottom", {0.0f, -1.0f}, 1.0f, -1.0f},
    };
    for (const Size size : kSizes) {
        const glm::vec2 half = teamview::halfView(size, kDefaultHorizontalFov) * kDepth; // units
        const glm::vec2 unitsPerPixel = half / centreOf(size);
        for (const Edge &edge : edges) {
            CAPTURE(huds::text(size));
            CAPTURE(edge.name);
            const auto tagAt = [&](float pixelsInside) {
                const glm::vec2 offset = edge.way * (half - pixelsInside * unitsPerPixel);
                Frame frame = duel(kAhead);
                frame.camera.eye.z = kMiddleZ;
                teamview::putUnder(
                    frame.state, kEnemy,
                    teamview::pointAt(frame.camera,
                                      {.depth = kDepth, .right = offset.x, .up = offset.y}));
                const HudLayout layout = looks::layoutOf(frame, &map, size);
                CHECK(offScreen(layout, size) == "");
                return textsOf(layout, HudElement::NameTags);
            };
            CHECK(tagAt(edge.shownInside) == "Mast");
            CHECK(tagAt(edge.hiddenInside) == "");
        }
    }
}

// Criterion R9 and the order of the list: the panels are drawn over the markers and the tags.
TEST_CASE("name tag: five enemies have five tags in slot order after the markers of the "
          "teammates") {
    const MapData map = skills::arena();
    Frame frame = looks::skillFrame(skills::bolt());
    frame.camera = teamview::cameraAt(kEye);
    scene::playerOf(frame.state, kViewer).origin = kEye;
    teamview::lineUpTeam(frame.state, kViewer, frame.camera);
    for (int slot = kEnemy; slot < kMaxPlayers; ++slot) {
        PlayerState &enemy = scene::playerOf(frame.state, slot);
        enemy.origin = kAhead + glm::vec3(300.0f, 120.0f * static_cast<float>(slot - 7), 0.0f);
        enemy.character = slot % 2 == 0 ? skills::mast() : kNone;
    }

    const HudLayout layout = looks::layoutOf(frame, &map, kDesignSize);

    CHECK(textsOf(layout, HudElement::NameTags) == "Player 6 | Mast | Player 8 | Mast | Player 10");
    CHECK(textsOf(layout, HudElement::TeammateMarkers) == "Bolt | Bolt | Bolt | Bolt");
    const HudItems &markers = itemsOf(layout, HudElement::TeammateMarkers);
    const HudItems &items = itemsOf(layout, HudElement::NameTags);
    CHECK(markers.firstQuad == 0);
    CHECK(markers.firstText == 0);
    CHECK(items.firstQuad == markers.quadCount);
    CHECK(items.firstText == markers.textCount);
}
