#include "looks.h"

#include "acceptance/T08-world-rendering-and-camera/scene.h"

#include <glm/glm.hpp>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace p341;
using namespace looks;
using visuals::Corners;

namespace {

constexpr glm::vec3 kSpot{96.0f, 40.0f, 24.0f};
// The origin of slot 5 in the state before, and where its model is drawn at `kAlpha`.
constexpr glm::vec3 kSpotBefore = kSpot - glm::vec3(12.0f, -9.0f, 16.0f);
constexpr float kAlpha = 0.25f;
constexpr glm::vec3 kBlended = kSpotBefore + (kSpot - kSpotBefore) * kAlpha;
constexpr float kYaws[] = {0.0f, 45.0f, 90.0f, 200.0f};

// Ten players, with slot 5 at `origin` with `character`. A runner is on the tick of its largest
// swing.
WorldState posed(std::uint8_t character, glm::vec3 origin, bool isCrouched, float yaw,
                 bool isRunning) {
    WorldState state = tenPlayers();
    PlayerState &player = scene::playerOf(state, kEnemy);
    player.character = character;
    player.origin = origin;
    player.crouched = isCrouched;
    player.yaw = yaw;
    player.grounded = true;
    player.velocity = isRunning ? scene::forwardOf(yaw, 0.0f) * kStrideFullSpeed : glm::vec3(0.0f);
    if (isRunning) {
        state.tick = swingTick(state, kEnemy);
    }
    return state;
}

PlayerModel modelIn(const WorldState &state, int slot = kEnemy) {
    return visuals::modelOf(playerModels(state, state, 1.0f, slot == kViewer ? kEnemy : kViewer),
                            slot);
}

// The model of slot 5 at `kAlpha`, on its way from `kSpotBefore` to its place in `current`.
PlayerModel movingModel(const WorldState &current) {
    WorldState previous = current;
    scene::playerOf(previous, kEnemy).origin = kSpotBefore;
    return visuals::modelOf(playerModels(previous, current, kAlpha, kViewer), kEnemy);
}

// Where the corners of a box of a model row are for a player at rest: turned by the yaw, and lower
// by the way of the leg split when crouched.
Corners cornersAtRest(const ModelBox &box, glm::vec3 origin, bool isCrouched, float yaw) {
    const float down = hitVolumes(false).legSplitZ - hitVolumes(isCrouched).legSplitZ;
    Corners corners = visuals::boxCorners(box.mins, box.maxs);
    for (glm::vec3 &corner : corners) {
        corner = origin + scene::forwardOf(yaw, 0.0f) * corner.x - scene::rightOf(yaw) * corner.y +
                 glm::vec3(0.0f, 0.0f, corner.z - down);
    }
    return corners;
}

// "" when every part has `color` and every detail has `color` x kDetailShade.
std::string colorErrors(const PlayerModel &model, glm::vec3 color) {
    for (const BoxPart &part : model.parts) {
        if (!scene::isNear(part.color, color)) {
            return "a part has " + scene::text(part.color) + " and not " + scene::text(color);
        }
    }
    for (int i = 0; i < model.detailCount; ++i) {
        const glm::vec3 detail = model.details[static_cast<std::size_t>(i)].color;
        if (!scene::isNear(detail, color * kDetailShade)) {
            return "a detail has " + scene::text(detail) + " and not " +
                   scene::text(color * kDetailShade);
        }
    }
    return "";
}

glm::vec3 tinted(int slot, std::uint8_t skill) {
    return glm::mix(teamColor(teamOf(slot)), skills::skillRow(skill).colour, kTintShare);
}

} // namespace

// Criterion A1 (PLAN 10, ADR 10 rule 3), and the worry "a head part away from its hit volumes".
TEST_CASE("model: the head part of every character is the head box (table: each character in 2 "
          "stances with 4 yaws at rest and running)") {
    for (const std::uint8_t character : characterIds()) {
        for (const bool isCrouched : {false, true}) {
            for (const float yaw : kYaws) {
                for (const bool isRunning : {false, true}) {
                    CAPTURE(nameOfCharacter(character));
                    CAPTURE(isCrouched);
                    CAPTURE(yaw);
                    CAPTURE(isRunning);
                    const PlayerModel model =
                        movingModel(posed(character, kSpot, isCrouched, yaw, isRunning));
                    visuals::checkHead(model, kBlended, isCrouched);
                }
            }
        }
    }
}

// Criterion R1: the four rules for a `model` row, so that a silhouette gives no advantage. The
// limits come from the hit volumes: 15 is half the width of the player box, and 9.9 is the way from
// the middle of the head box to its corner.
TEST_CASE("silhouette: the boxes of every character stay inside the body box and outside the head "
          "box at every yaw and no two characters look the same") {
    const HitVolumes volumes = hitVolumes(false);
    const float reach = volumes.bodyMaxs.x;
    const float headCorner = glm::length(glm::vec2(volumes.headMaxs));
    for (const std::uint8_t character : characterIds()) {
        CAPTURE(nameOfCharacter(character));
        const CharacterRow row = skills::characterRow(character);
        CHECK(row.model.size() >= 1U);
        CHECK(row.model.size() <= static_cast<std::size_t>(kMaxModelBoxes));
        for (const ModelBox &box : row.model) {
            CAPTURE(looks::text(box));
            CHECK(isBox(box));
            CHECK(box.mins.z >= volumes.legSplitZ);
            CHECK(box.maxs.z <= volumes.bodyMaxs.z);
            // The corner of the box that is furthest from the Z axis, and its nearest point.
            const glm::vec2 furthest =
                glm::max(glm::abs(glm::vec2(box.mins)), glm::abs(glm::vec2(box.maxs)));
            const glm::vec2 nearest =
                glm::clamp(glm::vec2(0.0f), glm::vec2(box.mins), glm::vec2(box.maxs));
            CHECK(glm::length(furthest) <= reach);
            if (box.maxs.z > volumes.headMins.z) {
                CHECK(glm::length(nearest) >= headCorner);
            }
        }
        for (const std::uint8_t other : characterIds()) {
            if (other != character) {
                CAPTURE(nameOfCharacter(other));
                CHECK_FALSE(sameBoxes(row.model, skills::characterRow(other).model));
            }
        }
    }
}

// Criterion R2, and the worry "a detail away from its hit volumes". The model is between two
// states, so a detail that does not follow the blended place of the other parts shows.
TEST_CASE("details: they are the boxes of the row and turn with the yaw and stay inside the body "
          "box (table: each character in 2 stances with 4 yaws)") {
    for (const std::uint8_t character : characterIds()) {
        for (const bool isCrouched : {false, true}) {
            for (const float yaw : kYaws) {
                CAPTURE(nameOfCharacter(character));
                CAPTURE(isCrouched);
                CAPTURE(yaw);
                const PlayerModel model =
                    movingModel(posed(character, kSpot, isCrouched, yaw, false));
                REQUIRE(model.detailCount >= 1);
                REQUIRE(model.detailCount <= kMaxModelBoxes);

                std::vector<Corners> expected;
                for (const ModelBox &box : skills::characterRow(character).model) {
                    expected.push_back(cornersAtRest(box, kBlended, isCrouched, yaw));
                }
                CHECK(boxErrors(model.details, model.detailCount, expected) == "");

                const HitVolumes volumes = hitVolumes(isCrouched);
                int cornersOutside = 0;
                for (int i = 0; i < model.detailCount; ++i) {
                    for (const glm::vec3 corner :
                         visuals::cornersOf(model.details[static_cast<std::size_t>(i)])) {
                        const bool isInside = visuals::isInside(corner, kBlended + volumes.bodyMins,
                                                                kBlended + volumes.bodyMaxs);
                        cornersOutside += isInside ? 0 : 1;
                    }
                }
                CHECK(cornersOutside == 0);
            }
        }
    }
}

// Criterion R2: the move of the torso from its rest pose, applied to a detail, gives the detail of
// the runner.
TEST_CASE("details: they turn with the torso of a running player (table: each character in 2 "
          "stances)") {
    const float yaw = 30.0f;
    for (const std::uint8_t character : characterIds()) {
        for (const bool isCrouched : {false, true}) {
            CAPTURE(nameOfCharacter(character));
            CAPTURE(isCrouched);
            const PlayerModel rest = modelIn(posed(character, kSpot, isCrouched, yaw, false));
            const PlayerModel runner = modelIn(posed(character, kSpot, isCrouched, yaw, true));
            const glm::mat4 torsoAtRest = visuals::partOf(rest, kPartTorso).transform;
            const glm::mat4 torso = visuals::partOf(runner, kPartTorso).transform;
            REQUIRE((torso != torsoAtRest));
            REQUIRE(rest.detailCount >= 1);
            REQUIRE(rest.detailCount <= kMaxModelBoxes);

            const glm::mat4 twist = torso * glm::inverse(torsoAtRest);
            std::vector<Corners> expected;
            for (int i = 0; i < rest.detailCount; ++i) {
                Corners corners = visuals::cornersOf(rest.details[static_cast<std::size_t>(i)]);
                for (glm::vec3 &corner : corners) {
                    corner = glm::vec3(twist * glm::vec4(corner, 1.0f));
                }
                expected.push_back(corners);
            }
            CHECK(boxErrors(runner.details, runner.detailCount, expected) == "");
        }
    }
}

// Criterion R2: the head, the torso and the legs are the same for all.
TEST_CASE("details: a player with no character has none and a character changes none of the four "
          "parts (table: each character in 2 stances at rest and running)") {
    for (const bool isCrouched : {false, true}) {
        for (const bool isRunning : {false, true}) {
            CAPTURE(isCrouched);
            CAPTURE(isRunning);
            const PlayerModel plain = modelIn(posed(kNone, kSpot, isCrouched, 45.0f, isRunning));
            CHECK(plain.detailCount == 0);
            for (const std::uint8_t character : characterIds()) {
                CAPTURE(nameOfCharacter(character));
                const PlayerModel model =
                    modelIn(posed(character, kSpot, isCrouched, 45.0f, isRunning));
                for (int part = 0; part < kPlayerPartCount; ++part) {
                    CAPTURE(part);
                    CHECK((visuals::partOf(model, part).transform ==
                           visuals::partOf(plain, part).transform));
                }
            }
        }
    }
}

// Criterion R3 (PLAN 10: "the team colour dominates").
TEST_CASE("colour: with no effect a character has the exact colour of its team (table: each "
          "character and no character in both teams)") {
    CHECK(kTintShare > 0.0f);
    CHECK(kTintShare < 0.5f); // the larger share is the team colour
    CHECK(kDetailShade > 0.0f);

    std::vector<std::uint8_t> characters = characterIds();
    characters.push_back(kNone);
    for (const std::uint8_t character : characters) {
        for (const int slot : {kViewer, kEnemy}) {
            CAPTURE(nameOfCharacter(character));
            CAPTURE(slot);
            WorldState state = tenPlayers();
            scene::playerOf(state, slot).character = character;
            const glm::vec3 color = teamColor(teamOf(slot));
            CHECK((playerColor(slot, scene::playerOf(state, slot)) == color));
            const PlayerModel model = modelIn(state, slot);
            for (const BoxPart &part : model.parts) {
                CHECK((part.color == color));
            }
            CHECK(colorErrors(model, color) == "");
        }
    }
}

// Criterion R3, and the worry "a skill has the wrong colour". Each skill is put into each of the
// three effect fields.
TEST_CASE("colour: a running effect of the kind Tint mixes the colour of its skill into every part "
          "and detail and no other kind does (table: each skill in 3 fields in both teams)") {
    using Field = TimedEffect PlayerState::*;
    const std::vector<std::pair<const char *, Field>> fields = {
        {"gravityEffect", &PlayerState::gravityEffect},
        {"shieldEffect", &PlayerState::shieldEffect},
        {"healEffect", &PlayerState::healEffect},
    };
    REQUIRE(skills::guard().row().effectKind == EffectKind::Tint);
    REQUIRE(skills::floatSkill().row().effectKind == EffectKind::Tint);
    REQUIRE(skills::mend().row().effectKind != EffectKind::Tint);

    for (const std::uint8_t skill : skillIds()) {
        for (const auto &[fieldName, field] : fields) {
            for (const int slot : {kViewer, kEnemy}) {
                CAPTURE(int{skill});
                CAPTURE(fieldName);
                CAPTURE(slot);
                WorldState state = tenPlayers();
                PlayerState &player = scene::playerOf(state, slot);
                player.character = skills::bolt();
                const glm::vec3 plain = teamColor(teamOf(slot));
                const bool isTint = skills::skillRow(skill).effectKind == EffectKind::Tint;
                const glm::vec3 expected = isTint ? tinted(slot, skill) : plain;

                player.*field = effectOf(skill, 1); // its last tick
                CHECK_NEAR(playerColor(slot, player), expected);
                const PlayerModel model = modelIn(state, slot);
                CHECK(model.detailCount >= 1);
                CHECK(colorErrors(model, expected) == "");
                // No other player gets the tint.
                CHECK(colorErrors(modelIn(state, slot + 1), plain) == "");

                player.*field = effectOf(skill, 0); // over
                CHECK_NEAR(playerColor(slot, player), plain);
                CHECK(colorErrors(modelIn(state, slot), plain) == "");
            }
        }
    }
}

// Criterion R3, the order gravity, shield, heal. A skill ID with no row gives no tint.
TEST_CASE("colour: with several effects the first running tint counts (table: 8 rows)") {
    const std::uint8_t guard = skills::guard().id();
    const std::uint8_t floating = skills::floatSkill().id();
    const std::uint8_t mend = skills::mend().id();
    struct Row {
        const char *name;
        TimedEffect gravity;
        TimedEffect shield;
        TimedEffect heal;
        std::uint8_t shown; // the skill of the tint, or kNone
    };
    const std::vector<Row> rows = {
        {"gravity and shield", effectOf(floating, 1), effectOf(guard, 9), {}, floating},
        {"gravity and shield with the other skills",
         effectOf(guard, 9),
         effectOf(floating, 1),
         {},
         guard},
        {"gravity and heal", effectOf(floating, 1), {}, effectOf(guard, 9), floating},
        {"shield and heal", {}, effectOf(guard, 1), effectOf(floating, 9), guard},
        {"a gravity effect that is over", effectOf(floating, 0), effectOf(guard, 1), {}, guard},
        {"a gravity effect with no tint", effectOf(mend, 9), effectOf(guard, 1), {}, guard},
        {"a gravity effect with no row",
         effectOf(unknownSkills()[0], 9),
         effectOf(guard, 1),
         {},
         guard},
        {"three effects with no row", effectOf(unknownSkills()[0], 9), effectOf(kNone, 9),
         effectOf(kNone, 9), kNone},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        PlayerState player = scene::playerOf(tenPlayers(), kEnemy);
        player.gravityEffect = row.gravity;
        player.shieldEffect = row.shield;
        player.healEffect = row.heal;
        CHECK_NEAR(playerColor(kEnemy, player),
                   row.shown == kNone ? teamColor(teamOf(kEnemy)) : tinted(kEnemy, row.shown));
    }
}
