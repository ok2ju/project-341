#include <doctest/doctest.h>

#include "team_view.h"

#include "render/models.h"
#include "sim/trace.h"

#include "acceptance/T12-base-weapon-and-damage/shots.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using namespace p341;
using namespace huds;
using teamview::Frame;
using teamview::kHuman;
using teamview::Offset;

namespace {

constexpr int kMate = 1;
constexpr float kPlaceTolerance = 0.05f; // pixels. The test and the code round differently
constexpr glm::vec3 kSpot{-200.0f, 100.0f, 24.0f};

// The pixel that a marker names: the middle of the bottom side of its quad.
glm::vec2 anchorPixel(const Quad2d &quad) {
    return {quad.rect.x + quad.rect.w / 2.0f, quad.rect.y + quad.rect.h};
}

std::string text(glm::vec2 pixel) {
    return "(" + movement::num(pixel.x) + ", " + movement::num(pixel.y) + ")";
}

bool isNear(glm::vec2 a, glm::vec2 b) {
    return std::abs(a.x - b.x) <= kPlaceTolerance && std::abs(a.y - b.y) <= kPlaceTolerance;
}

// A frame with one teammate, and the camera at kSpot.
Frame pairFrame(float yaw, float pitch = 0.0f) {
    Frame frame = teamview::playingFrame(2);
    frame.camera = teamview::cameraAt(kSpot, yaw, pitch);
    return frame;
}

} // namespace

// Criterion R5, the place and the look (PLAN 10, owner answer 3). The expected pixel comes from
// `pixelOf`, which uses no function of `render`.
TEST_CASE("markers: the quad stands kMarkerRise over the head of the blended player box and the "
          "name over it (table: 12 rows at 4 sizes)") {
    struct Row {
        std::string name;
        Frame frame;
        glm::vec3 origin; // where the box of the teammate is drawn
        bool isCrouched = false;
        int slot = kMate;
    };
    std::vector<Row> rows;
    const auto add = [&rows](const std::string &name, Frame frame, glm::vec3 origin,
                             bool isCrouched = false) {
        PlayerState &mate = scene::playerOf(frame.state, kMate);
        mate.origin = origin;
        mate.crouched = isCrouched;
        rows.push_back({name, frame, origin, isCrouched});
    };
    const glm::vec3 ahead = kSpot + glm::vec3(400.0f, 0.0f, 0.0f);
    add("in the middle", pairFrame(0.0f), ahead);
    add("on the left", pairFrame(0.0f), ahead + glm::vec3(0.0f, 200.0f, 0.0f));
    add("on the right and lower", pairFrame(0.0f), ahead + glm::vec3(0.0f, -150.0f, -120.0f));
    add("crouched", pairFrame(0.0f), ahead, true);
    add("far away", pairFrame(0.0f), kSpot + glm::vec3(3000.0f, 500.0f, 0.0f));
    add("a camera that is turned and looks up", pairFrame(130.0f, 25.0f),
        teamview::pointAt(teamview::cameraAt(kSpot, 130.0f, 25.0f),
                          {.depth = 350.0f, .right = 90.0f, .up = -60.0f}));

    Frame zoomed = pairFrame(0.0f);
    zoomed.horizontalFov = 40.0f;
    add("a small field of view", zoomed, ahead + glm::vec3(0.0f, 60.0f, 0.0f));

    // The teammate moved by (64, 40, 0) in the last tick.
    Frame moving = pairFrame(0.0f);
    moving.previous = moving.state;
    scene::playerOf(*moving.previous, kMate).origin = ahead;
    scene::playerOf(moving.state, kMate).origin = ahead + glm::vec3(64.0f, 40.0f, 0.0f);
    moving.alpha = 0.5f;
    rows.push_back({"half way between two states", moving, ahead + glm::vec3(32.0f, 20.0f, 0.0f)});
    moving.alpha = 0.25f;
    rows.push_back({"a quarter of the way", moving, ahead + glm::vec3(16.0f, 10.0f, 0.0f)});

    // The box has the height of the current state, and only its place is blended (`playerBoxes`).
    Frame ducking = pairFrame(0.0f);
    scene::playerOf(ducking.state, kMate).origin = ahead;
    ducking.previous = ducking.state;
    scene::playerOf(ducking.state, kMate).crouched = true;
    ducking.alpha = 0.5f;
    rows.push_back({"crouched in the last tick", ducking, ahead, true});

    // A round start: a player that was dead stands at its spawn point at once.
    Frame respawned = moving;
    respawned.alpha = 0.5f;
    teamview::setDead(*respawned.previous, kMate);
    rows.push_back({"dead in the state before", respawned, ahead + glm::vec3(64.0f, 40.0f, 0.0f)});

    Frame teamB = pairFrame(0.0f);
    teamB.humanSlot = kMaxTeamSize;
    teamB.viewSlot = kMaxTeamSize;
    scene::playerOf(teamB.state, kMaxTeamSize + 1).origin = ahead;
    rows.push_back({"a human of team B", teamB, ahead, false, kMaxTeamSize + 1});
    REQUIRE(rows.size() == 12U);

    for (const Row &row : rows) {
        for (const Size size : kSizes) {
            CAPTURE(row.name);
            const std::string window = huds::text(size);
            CAPTURE(window);

            const HudLayout layout = teamview::layoutOf(row.frame, size);

            const std::vector<Quad2d> quads = quadItems(layout, HudElement::TeammateMarkers);
            const std::vector<Text2d> texts = textItems(layout, HudElement::TeammateMarkers);
            REQUIRE(quads.size() == 1U);
            REQUIRE(texts.size() == 1U);
            const glm::vec2 expected =
                teamview::pixelOf(row.frame.camera, teamview::anchorOf(row.origin, row.isCrouched),
                                  size, row.frame.horizontalFov);
            CHECK_MESSAGE(isNear(anchorPixel(quads[0]), expected),
                          text(anchorPixel(quads[0])) << " is not " << text(expected));
            CHECK(quads[0].rect.w > 0.0f);
            CHECK(std::abs(quads[0].rect.w - quads[0].rect.h) <= kPixelTolerance);

            CHECK(texts[0].text == nameOf(row.slot));
            const Rect line = textRect(font(), texts[0]);
            CHECK(std::abs(line.x + line.w / 2.0f - expected.x) <= kPlaceTolerance);
            CHECK(line.y + line.h <= quads[0].rect.y + kPlaceTolerance);

            CHECK_NEAR(glm::vec3(quads[0].color), teamColor(teamOf(row.slot)));
            CHECK_NEAR(glm::vec3(texts[0].color), teamColor(teamOf(row.slot)));
        }
    }
}

// Criterion R5, who has a marker. In each row all ten players stand in front of the camera until
// the row changes one. The names are in slot order.
TEST_CASE("markers: only the living teammates in view that nobody watches have one (table: 13 "
          "rows)") {
    struct Row {
        std::string name;
        Frame frame;
        std::string names;
    };
    const Frame all = [] {
        Frame frame = teamview::playingFrame();
        frame.camera = teamview::cameraAt(kSpot);
        teamview::lineUpTeam(frame.state, kHuman, frame.camera);
        for (int slot = kMaxTeamSize; slot < kMaxPlayers; ++slot) {
            const float right = 100.0f * static_cast<float>(slot - kMaxTeamSize - 2);
            teamview::putUnder(frame.state, slot,
                               teamview::pointAt(frame.camera, {.depth = 500.0f, .right = right}));
        }
        return frame;
    }();
    const std::string withoutSlot2 = "Player 2 | Player 4 | Player 5";
    std::vector<Row> rows;
    rows.push_back({"all in view", all, "Player 2 | Player 3 | Player 4 | Player 5"});

    const auto addMoved = [&](const std::string &name, Offset offset, const std::string &names) {
        Frame frame = all;
        teamview::putUnder(frame.state, 2, teamview::pointAt(frame.camera, offset));
        rows.push_back({name, frame, names});
    };
    addMoved("one is behind the camera", {.depth = -600.0f}, withoutSlot2);
    addMoved("one is behind the camera and to its side", {.depth = -600.0f, .right = 90.0f},
             withoutSlot2);
    addMoved("one is in the plane of the camera", {.depth = 0.0f, .up = 100.0f}, withoutSlot2);
    addMoved("one is nearer than the near plane", {.depth = kNearPlane - 0.5f}, withoutSlot2);
    addMoved("one is just past the near plane", {.depth = kNearPlane + 0.5f},
             "Player 2 | Player 3 | Player 4 | Player 5");
    addMoved("one is far to the right", {.depth = 300.0f, .right = 900.0f}, withoutSlot2);
    addMoved("one is far to the left", {.depth = 300.0f, .right = -900.0f}, withoutSlot2);
    addMoved("one is far above", {.depth = 300.0f, .up = 500.0f}, withoutSlot2);
    addMoved("one is far under", {.depth = 300.0f, .up = -500.0f}, withoutSlot2);

    Frame oneDead = all;
    teamview::setDead(oneDead.state, 2);
    rows.push_back({"one is dead", oneDead, withoutSlot2});

    // The human is dead and slot 3 is watched. The dead human lies in view, and so does the eye of
    // the watched player.
    Frame watching = all;
    watching.viewSlot = 3;
    teamview::putUnder(watching.state, kHuman,
                       teamview::pointAt(watching.camera, {.depth = 400.0f, .up = -40.0f}));
    teamview::setDead(watching.state, kHuman);
    rows.push_back({"slot 3 is watched", watching, "Player 2 | Player 3 | Player 5"});

    Frame three = teamview::playingFrame(3);
    three.camera = all.camera;
    for (const int slot : {1, 2, 3, 4}) {
        scene::playerOf(three.state, slot).origin = scene::playerOf(all.state, slot).origin;
    }
    rows.push_back({"three players per team", three, "Player 2 | Player 3"});
    REQUIRE(rows.size() == 13U);

    for (const Row &row : rows) {
        for (const Size size : kSizes) {
            CAPTURE(row.name);
            const std::string window = huds::text(size);
            CAPTURE(window);

            const HudLayout layout = teamview::layoutOf(row.frame, size);

            CHECK(textsOf(layout, HudElement::TeammateMarkers) == row.names);
            const HudItems &items = itemsOf(layout, HudElement::TeammateMarkers);
            CHECK(items.quadCount == items.textCount);
            // The markers are the first items, so every panel is drawn over their quads.
            CHECK(items.firstQuad == 0);
            CHECK(items.firstText == 0);
        }
    }
}

// Criterion R5, "through walls".
TEST_CASE("markers: a teammate behind a wall has one") {
    const MapData map = shots::wallMap();
    Frame frame = teamview::playingFrame(2);
    scene::playerOf(frame.state, kHuman).origin = shots::kShooterSpot;
    scene::playerOf(frame.state, kMate).origin = shots::kTargetSpot;
    frame.camera = teamview::cameraAt(shots::kShooterSpot);
    const Trace sight =
        traceBox(map, frame.camera.eye, teamview::anchorOf(shots::kTargetSpot, false),
                 glm::vec3(0.0f), glm::vec3(0.0f));
    REQUIRE(sight.fraction < 1.0f);

    const HudLayout layout = teamview::layoutOf(frame, kDesignSize);

    CHECK(textsOf(layout, HudElement::TeammateMarkers) == nameOf(kMate));
}

// Criteria A3 and R5, the edges. The marker in the middle of the view gives the room that a marker
// needs around its anchor. Near each edge the marker is there exactly when that room is in the
// view.
TEST_CASE("markers: a marker at an edge of the view is whole or not there") {
    constexpr float kDepth = 400.0f;
    constexpr int kReach = 120; // pixels to each side of the edge. A marker is smaller at each size
    constexpr float kUnclear = 0.1f; // pixels. Nearer to the limit, both answers are right

    for (const Size size : kSizes) {
        const std::string window = huds::text(size);
        CAPTURE(window);
        const glm::vec2 centre = centreOf(size);
        const glm::vec2 perPixel =
            teamview::halfView(size, kDefaultHorizontalFov) * kDepth / centre;

        const auto layoutAt = [&](glm::vec2 pixel) {
            Frame frame = pairFrame(0.0f);
            const glm::vec2 way = (pixel - centre) * perPixel;
            teamview::putUnder(
                frame.state, kMate,
                teamview::pointAt(frame.camera, {.depth = kDepth, .right = way.x, .up = -way.y}));
            return teamview::layoutOf(frame, size);
        };
        const HudLayout middle = layoutAt(centre);
        REQUIRE(isShown(middle, HudElement::TeammateMarkers));
        const Rect whole = itemsOf(middle, HudElement::TeammateMarkers).bounds;
        const glm::vec2 before = centre - glm::vec2(whole.x, whole.y);
        const glm::vec2 after = glm::vec2(whole.x + whole.w, whole.y + whole.h) - centre;
        const glm::vec2 full = centre * 2.0f;
        REQUIRE(before.x < static_cast<float>(kReach));
        REQUIRE(before.y < static_cast<float>(kReach));
        REQUIRE(after.x < static_cast<float>(kReach));

        struct Edge {
            const char *name;
            glm::vec2 start; // on the edge
            glm::vec2 step;  // one pixel out of the view
        };
        const Edge edges[] = {
            {"left", {0.0f, centre.y}, {-1.0f, 0.0f}},
            {"right", {full.x, centre.y}, {1.0f, 0.0f}},
            {"top", {centre.x, 0.0f}, {0.0f, -1.0f}},
            {"bottom", {centre.x, full.y}, {0.0f, 1.0f}},
        };
        for (const Edge &edge : edges) {
            CAPTURE(edge.name);
            int shown = 0;
            int hidden = 0;
            for (int offset = -kReach; offset <= kReach; offset += 5) {
                CAPTURE(offset);
                const glm::vec2 pixel =
                    edge.start + edge.step * (static_cast<float>(offset) + 0.5f);
                const glm::vec2 low = pixel - before;
                const glm::vec2 high = full - pixel - after;
                const float room = std::min(std::min(low.x, low.y), std::min(high.x, high.y));
                if (std::abs(room) < kUnclear) {
                    continue;
                }
                const HudLayout layout = layoutAt(pixel);
                CHECK(isShown(layout, HudElement::TeammateMarkers) == (room > 0.0f));
                CHECK(offScreen(layout, size) == "");
                (room > 0.0f ? shown : hidden) += 1;
            }
            CHECK(shown > 0);
            CHECK(hidden > 0);
        }
    }
}
