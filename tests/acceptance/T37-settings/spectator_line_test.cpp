#include <doctest/doctest.h>

#include "acceptance/T24-spectating-and-team-display/team_view.h"

#include <string>

using namespace p341;
using teamview::Frame;
using teamview::kHuman;

// Criterion R8, and the worry "the spectator line still names the default keys" (decisions 138 and
// 456).
TEST_CASE("spectator line: it shows the key names of the view and the text of T24 without them") {
    constexpr int kWatched = 3;
    Frame frame = teamview::playingFrame();
    frame.viewSlot = kWatched;
    frame.camera = teamview::cameraAt(scene::playerOf(frame.state, kWatched).origin);
    teamview::setDead(frame.state, kHuman);
    const auto lineOf = [&frame](const HudTeamView &team) {
        const HudView view{
            .state = frame.state,
            .config = frame.config,
            .viewSlot = frame.viewSlot,
            .width = huds::kDesignSize.width,
            .height = huds::kDesignSize.height,
            .horizontalFov = frame.horizontalFov,
            .team = team,
        };
        return huds::textsOf(hudLayout(view, frame.hud, huds::font()), HudElement::SpectatorLine);
    };

    HudTeamView team{
        .humanSlot = kHuman, .previous = frame.state, .alpha = 1.0f, .camera = frame.camera};
    CHECK(lineOf(team) == "Player 4   Left mouse: next player   Space: fast-forward");

    team.nextPlayerKey = "G";
    team.fastForwardKey = "Mouse 4";
    CHECK(lineOf(team) == "Player 4   G: next player   Mouse 4: fast-forward");
}
