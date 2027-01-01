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

namespace {

constexpr glm::vec3 kSpot{96.0f, 40.0f, 24.0f};

// Ten players, with slot 5 at `origin` with `character`.
WorldState posed(std::uint8_t character, glm::vec3 origin, bool isCrouched, float yaw,
                 bool isRunning) {
    WorldState state = tenPlayers();
    PlayerState &player = scene::playerOf(state, kEnemy);
    player.character = character;
    player.origin = origin;
    player.crouched = isCrouched;
    player.yaw = yaw;
    player.grounded = true;
    player.velocity =
        isRunning ? scene::forwardOf(yaw, 0.0f) * MoveTuning{}.maxSpeed : glm::vec3(0.0f);
    return state;
}

PlayerModel modelIn(const WorldState &state, int slot = kEnemy) {
    return visuals::modelOf(playerModels(state, state, 1.0f, slot == kViewer ? kEnemy : kViewer),
                            slot);
}

glm::vec3 tinted(int slot, std::uint8_t skill) {
    return glm::mix(teamColor(teamOf(slot)), skills::skillRow(skill).colour, kTintShare);
}

} // namespace

// Criterion R2: a character changes the look of a player only. T51 tests the size and the head of
// the model, and T52 the looks.
TEST_CASE("model: a character changes neither the place nor the colour of the model (table: each "
          "character in 2 stances at rest and running)") {
    for (const bool isCrouched : {false, true}) {
        for (const bool isRunning : {false, true}) {
            CAPTURE(isCrouched);
            CAPTURE(isRunning);
            const PlayerModel plain = modelIn(posed(kNone, kSpot, isCrouched, 45.0f, isRunning));
            for (const std::uint8_t character : characterIds()) {
                CAPTURE(nameOfCharacter(character));
                const PlayerModel model =
                    modelIn(posed(character, kSpot, isCrouched, 45.0f, isRunning));
                CHECK((model.transform == plain.transform));
                CHECK((model.color == plain.color));
            }
        }
    }
}

// Criterion R3 (PLAN 10: "the team colour dominates").
TEST_CASE("colour: with no effect a character has the exact colour of its team (table: each "
          "character and no character in both teams)") {
    CHECK(kTintShare > 0.0f);
    CHECK(kTintShare < 0.5f); // the larger share is the team colour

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
            CHECK((modelIn(state, slot).color == color));
        }
    }
}

// Criterion R3, and the worry "a skill has the wrong colour". Each skill is put into each of the
// three effect fields.
TEST_CASE("colour: a running effect of the kind Tint mixes the colour of its skill into the model "
          "and no other kind does (table: each skill in 3 fields in both teams)") {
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
                CHECK_NEAR(modelIn(state, slot).color, expected);
                // No other player gets the tint.
                CHECK_NEAR(modelIn(state, slot + 1).color, plain);

                player.*field = effectOf(skill, 0); // over
                CHECK_NEAR(playerColor(slot, player), plain);
                CHECK_NEAR(modelIn(state, slot).color, plain);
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
