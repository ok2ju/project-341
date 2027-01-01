#include "guns.h"

#include "render/color.h"
#include "render/effects.h"
#include "render/models.h"
#include "sim/game_event.h"
#include "sim/limits.h"
#include "sim/skill.h"
#include "sim/world_state.h"

#include "acceptance/T26-characters-and-loadout/loadout.h"
#include "acceptance/T29-skill-and-character-visuals/looks.h"

#include <glm/glm.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace p341;
using looks::kEnemy;
using looks::kViewer;

// Criterion R3, and the worry "a muzzle that is not where the tracer starts".
TEST_CASE("weapon view: the tracer of a shot starts at the muzzle point of the camera (table: 4 "
          "views)") {
    struct View {
        float yaw;
        float pitch;
    };
    for (const View view :
         {View{0.0f, 0.0f}, View{135.0f, 0.0f}, View{-60.0f, 35.0f}, View{200.0f, -70.0f}}) {
        CAPTURE(view.yaw);
        CAPTURE(view.pitch);
        const Camera camera{.eye = {120.0f, -80.0f, 60.0f}, .yaw = view.yaw, .pitch = view.pitch};
        const std::array<GameEvent, 1> events{{{
            .type = EventType::Impact,
            .player = 0,
            .other = kNone,
            .param = kBaseWeapon,
            .pos = camera.eye,
            .pos2 = camera.eye + (scene::forwardOf(view.yaw, view.pitch) * 500.0f),
        }}};
        const auto effects = std::make_unique<Effects>();

        tickEffects(*effects, events, looks::tenPlayers());

        const std::vector<Particle> tracers =
            visuals::ofKind(effects->pool.particles(), ParticleKind::Tracer);
        REQUIRE(tracers.size() == 1U);
        CHECK_NEAR(guns::moved(viewMatrix(camera), tracers[0].pos), kMuzzlePoint);
    }
}

// Criterion R4, and the worry "a weapon ID that shows the gun of another weapon".
TEST_CASE("weapon in view: it is the weapon in hand and during a switch the old one and none for a "
          "dead or inactive player (table: each character with 2 weapon slots)") {
    for (const std::uint8_t character : looks::characterIds()) {
        for (const std::uint8_t hand : loadout::kHands) {
            CAPTURE(looks::nameOfCharacter(character));
            CAPTURE(int{hand});
            const int weapon = loadout::weaponOf(character, hand);
            const int otherWeapon = loadout::weaponOf(character, loadout::otherSlot(hand));
            WorldState state = looks::tenPlayers();
            PlayerState &viewer = scene::playerOf(state, kViewer);
            viewer.character = character;
            viewer.weaponSlot = hand;
            PlayerState &enemy = scene::playerOf(state, kEnemy);
            enemy.character = character;
            enemy.weaponSlot = loadout::otherSlot(hand);
            CHECK(int{weaponInView(state, kViewer)} == weapon);
            CHECK(int{weaponInView(state, kEnemy)} == otherWeapon);

            viewer.pendingSlot = loadout::otherSlot(hand);
            viewer.switchTimer = 1;
            CHECK(int{weaponInView(state, kViewer)} == weapon);

            viewer.alive = false;
            CHECK(int{weaponInView(state, kViewer)} == int{kNone});
            CHECK(int{weaponInView(state, kEnemy)} == otherWeapon);

            viewer.alive = true;
            viewer.active = false;
            CHECK(int{weaponInView(state, kViewer)} == int{kNone});
        }
    }

    const WorldState noCharacter = looks::tenPlayers();
    REQUIRE(scene::playerOf(noCharacter, kViewer).character == kNone);
    CHECK(int{weaponInView(noCharacter, kViewer)} == int{kBaseWeapon});
}

// Criterion R5, and the worry "a tint that is lost or changes the colours with no effect running".
TEST_CASE("weapon colour: a running tint mixes into it in sRGB and nothing else changes it (table: "
          "each skill in each of 7 effects)") {
    // The orange and the black of the guns, as linear colours.
    const std::array<glm::vec3, 2> baseColors{{{0.62f, 0.21f, 0.03f}, {0.01f, 0.01f, 0.01f}}};
    struct Field {
        std::string name;
        TimedEffect PlayerState::*effect;
        bool isTrigger = false; // the slow of a trigger tints with a skill of any kind
    };
    // In the order of PLAN 10: the first one that runs counts.
    const std::vector<Field> fields = {
        {"gravity", &PlayerState::gravityEffect}, {"shield", &PlayerState::shieldEffect},
        {"heal", &PlayerState::healEffect},       {"reduction", &PlayerState::reductionEffect},
        {"speed", &PlayerState::speedEffect},     {"air", &PlayerState::airEffect},
        {"slow", &PlayerState::slowEffect, true},
    };
    const auto tinted = [](glm::vec3 base, std::uint8_t skill) {
        const glm::vec3 shown(linearToSrgb(base.r), linearToSrgb(base.g), linearToSrgb(base.b));
        return srgbToLinear(glm::mix(shown, skills::skillRow(skill).colour, kTintShare));
    };
    std::vector<std::uint8_t> tints;
    for (const std::uint8_t skill : looks::skillIds()) {
        if (skills::skillRow(skill).effectKind == EffectKind::Tint) {
            tints.push_back(skill);
        }
    }
    REQUIRE(tints.size() >= 2U);

    for (const glm::vec3 base : baseColors) {
        CAPTURE(scene::text(base));
        CHECK_NEAR(weaponColor(base, PlayerState{}), base);

        for (std::size_t index = 0; index < fields.size(); ++index) {
            const Field &field = fields[index];
            CAPTURE(field.name);
            for (const std::uint8_t skill : looks::skillIds()) {
                CAPTURE(int{skill});
                const bool isTint =
                    field.isTrigger || skills::skillRow(skill).effectKind == EffectKind::Tint;
                PlayerState player;
                player.*field.effect = looks::effectOf(skill, 1);
                CHECK_NEAR(weaponColor(base, player), isTint ? tinted(base, skill) : base);

                player.*field.effect = looks::effectOf(skill, 0); // it is over
                CHECK_NEAR(weaponColor(base, player), base);
            }
            if (index > 0) {
                PlayerState both;
                both.*fields[index - 1].effect = looks::effectOf(tints[0], 1);
                both.*field.effect = looks::effectOf(tints[1], 1);
                CHECK_NEAR(weaponColor(base, both), tinted(base, tints[0]));
            }
        }
    }
}
