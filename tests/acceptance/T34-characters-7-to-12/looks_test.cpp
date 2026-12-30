#include "newcomers.h"

#include "render/effects.h"
#include "render/models.h"

#include "acceptance/T14-combat-visuals/visuals.h"
#include "acceptance/T29-skill-and-character-visuals/looks.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

using namespace p341;
using namespace newcomers;

// Criterion R30: the strip, the clouds and the triggers, the tint of the air factor and the beams.

namespace {

// The box of a strip from `start` along `way`, by the design: as long as the way, and `radius` to
// each side, up and down.
visuals::Corners stripCorners(glm::vec3 start, glm::vec3 way, float radius) {
    const glm::vec3 side = glm::normalize(glm::cross(way, kUpward)) * radius; // the way is level
    visuals::Corners corners{};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        corners[i] = start + ((i & 1U) != 0U ? way : glm::vec3(0.0f)) +
                     ((i & 2U) != 0U ? side : -side) +
                     kUpward * ((i & 4U) != 0U ? radius : -radius);
    }
    return corners;
}

} // namespace

TEST_CASE("looks: a strip has its start and way and a sphere has no way (table: 5 areas)") {
    WorldState state = looks::tenPlayers();
    const glm::vec3 origin{200.0f, 50.0f, 24.0f};
    const glm::vec3 way{0.0f, 300.0f, 0.0f};
    state.areas[0] = stripOf(tar(), origin, way, kEnemy, 9);
    const std::vector<Skill> spheres = {skills::slowField(), shroud(), kicker(), mire()};
    for (std::size_t i = 0; i < spheres.size(); ++i) {
        state.areas[i + 1] = roster::areaOf(spheres[i], origin, kUser, 9);
    }
    const AreaVolumes volumes = areaVolumes(state);
    REQUIRE(volumes.count == static_cast<int>(spheres.size()) + 1);
    const AreaVolume &strip = volumes.volumes[0];
    CHECK(strip.center == origin);
    CHECK(strip.way == way);
    CHECK(strip.radius == tar().row().radius);
    CHECK(strip.color == tar().row().colour);
    CHECK_FALSE(strip.isOpaque);
    for (std::size_t i = 0; i < spheres.size(); ++i) {
        CAPTURE(spheres[i].name);
        const AreaVolume &sphere = volumes.volumes[i + 1];
        CHECK(sphere.center == origin);
        CHECK(sphere.way == glm::vec3(0.0f));
        CHECK(sphere.radius == spheres[i].row().radius);
        CHECK(sphere.color == spheres[i].row().colour);
        CHECK(sphere.isOpaque == (spheres[i].name == "Shroud"));
    }
}

TEST_CASE("looks: the box of a strip is the volume that slows (table: 4 yaws and 3 lengths)") {
    const float radius = tar().row().radius;
    const glm::vec3 start{120.0f, -80.0f, 60.0f};
    for (const float yaw : {0.0f, 30.0f, 90.0f, -135.0f}) {
        for (const float length : {tar().row().range, 100.0f, 5.0f}) {
            CAPTURE(yaw);
            CAPTURE(length);
            AreaVolume volume;
            volume.center = start;
            volume.radius = radius;
            volume.way = viewForward(yaw, 0.0f) * length;
            const glm::mat4 transform = stripTransform(volume);
            visuals::Corners corners = visuals::boxCorners(glm::vec3(0.0f), glm::vec3(1.0f));
            for (glm::vec3 &corner : corners) {
                corner = glm::vec3(transform * glm::vec4(corner, 1.0f));
            }
            CHECK(visuals::samePoints(corners, stripCorners(start, volume.way, radius)));
            // The faces of the box point outward, as those of each other box.
            CHECK(glm::determinant(glm::mat3(transform)) > 0.0f);
        }
    }
}

TEST_CASE("looks: the air factor tints after the speed factor and before the slow of a trigger "
          "(table: 6 other effects)") {
    struct Row {
        std::string name;
        std::uint8_t skill;
        TimedEffect PlayerState::*effect;
        bool isBeforeAir;
    };
    const std::vector<Row> rows = {
        {"gravity", skills::floatSkill().id(), &PlayerState::gravityEffect, true},
        {"shield", ward().id(), &PlayerState::shieldEffect, true},
        {"heal", patch().id(), &PlayerState::healEffect, true},
        {"reduction", bulwark().id(), &PlayerState::reductionEffect, true},
        {"speed", roster::sprint().id(), &PlayerState::speedEffect, true},
        {"slow of a trigger", roster::snare().id(), &PlayerState::slowEffect, false},
    };
    const WorldState state = looks::tenPlayers();
    PlayerState air = scene::playerOf(state, kEnemy);
    air.shield = 10;
    const PlayerState plain = air;
    air.airEffect = looks::effectOf(drift().id(), 5);
    const glm::vec3 airColour = playerColor(kEnemy, air);
    CHECK(airColour != playerColor(kEnemy, plain));
    for (const Row &row : rows) {
        CAPTURE(row.name);
        PlayerState other = plain;
        other.*row.effect = looks::effectOf(row.skill, 5);
        PlayerState both = air;
        both.*row.effect = looks::effectOf(row.skill, 5);
        const glm::vec3 otherColour = playerColor(kEnemy, other);
        CHECK(otherColour != airColour);
        CHECK(playerColor(kEnemy, both) == (row.isBeforeAir ? otherColour : airColour));
    }
}

// The worry "its event shows only one end": the event of a real use, so the beam runs from the
// place that the user left to the place where it arrived.
TEST_CASE("looks: Blink and Flicker and Relay show a beam between the two places of the user "
          "(table)") {
    for (const Skill &skill : {blink(), flicker(), relay()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        sendAwayAllBut(world, {kUser});
        players::placeOnGround(world, kUser, {0.0f, 0.0f, 24.0f});
        players::placeOnGround(world, kTeammate, {300.0f, 0.0f, 24.0f}); // for Relay
        const glm::vec3 from = players::playerOf(world, kUser).origin;
        const glm::vec3 aim = skill.name == "Relay" ? players::playerOf(world, kTeammate).origin
                                                    : glm::vec3(0.0f, 250.0f, 0.0f);
        skills::useSkill(world, skill, skills::viewAt(shots::eyeOf(world, kUser), aim));
        const glm::vec3 to = players::playerOf(world, kUser).origin; // at rest, so no move after it
        REQUIRE(glm::distance(from, to) > 200.0f);
        const auto effects = std::make_unique<Effects>();
        tickEffects(*effects, world.events(), world.state());
        const auto particles = effects->pool.particles();
        CHECK(static_cast<int>(particles.size()) == kSkillBeamParticles);
        for (const glm::vec3 end : {from, to, (from + to) * 0.5f}) {
            CAPTURE(movement::vec(end));
            CHECK(std::ranges::any_of(particles, [end](const Particle &particle) {
                return glm::distance(particle.pos, end) < 10.0f;
            }));
        }
        CHECK(std::ranges::all_of(particles, [&skill](const Particle &particle) {
            return particle.color == skill.row().colour;
        }));
    }
}
