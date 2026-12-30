#include "roster.h"

#include "render/effects.h"
#include "render/models.h"

#include "acceptance/T14-combat-visuals/visuals.h"
#include "acceptance/T15-hud/huds.h"
#include "acceptance/T24-spectating-and-team-display/team_view.h"
#include "acceptance/T29-skill-and-character-visuals/looks.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace roster;

// Criterion R30, and the lines of R9 about the name tag and the marker.

namespace {

constexpr glm::vec3 kEye{40.0f, -20.0f, 60.0f};
constexpr glm::vec3 kEnd{400.0f, 100.0f, 20.0f};

GameEvent impactOf(std::uint8_t weapon, std::uint8_t other) {
    GameEvent event;
    event.type = EventType::Impact;
    event.player = kUser;
    event.other = other;
    event.param = weapon;
    event.pos = kEye;
    event.pos2 = kEnd;
    return event;
}

// The effects one tick after an impact of `weapon`.
std::unique_ptr<Effects> effectsOf(std::uint8_t weapon, std::uint8_t other) {
    auto effects = std::make_unique<Effects>();
    const std::vector<GameEvent> events = {impactOf(weapon, other)};
    tickEffects(*effects, events, looks::tenPlayers());
    return effects;
}

int countOf(const Effects &effects, ParticleKind kind) {
    return static_cast<int>(visuals::ofKind(effects.pool.particles(), kind).size());
}

// The shapes as text: "[place / end of the trail]" for each.
std::string text(const ProjectileShapes &shapes) {
    REQUIRE(shapes.count >= 0);
    REQUIRE(shapes.count <= kMaxProjectiles);
    std::string line;
    for (int i = 0; i < shapes.count; ++i) {
        const ProjectileShape &shape = shapes.shapes[static_cast<std::size_t>(i)];
        line += "[" + movement::vec(shape.pos) + " / " + movement::vec(shape.trailEnd) + "]";
    }
    return line;
}

} // namespace

TEST_CASE("looks: an impact with splash is an explosion as wide as the splash (table: 2 weapons on "
          "the map and on a player)") {
    for (const Gun &gun : splashGuns()) {
        for (const std::uint8_t other : {kNone, static_cast<std::uint8_t>(kEnemy)}) {
            CAPTURE(gun.name);
            CAPTURE(int{other});
            const std::unique_ptr<Effects> effects = effectsOf(gun.id(), other);
            CHECK(countOf(*effects, ParticleKind::Explosion) == kExplosionParticles);
            CHECK(countOf(*effects, ParticleKind::Spark) == 0);
            const auto started =
                visuals::ofKind(effects->pool.particles(), ParticleKind::Explosion);
            for (const glm::vec3 way :
                 {glm::vec3(1, 0, 0), glm::vec3(-1, 0, 0), glm::vec3(0, 1, 0), glm::vec3(0, -1, 0),
                  glm::vec3(0, 0, 1), glm::vec3(0, 0, -1)}) {
                CAPTURE(movement::vec(way));
                CHECK(std::ranges::any_of(started, [way](const Particle &particle) {
                    return glm::dot(particle.velocity, way) > 0.0f;
                }));
            }
            // They live kExplosionTicks, and the last place of each is the reach of the splash.
            float nearest = 0.0f;
            float farthest = 0.0f;
            int ticks = 0;
            while (countOf(*effects, ParticleKind::Explosion) > 0 && ticks <= kExplosionTicks) {
                nearest = 1e9f;
                farthest = 0.0f;
                for (const Particle &particle : effects->pool.particles()) {
                    if (particle.kind == ParticleKind::Explosion) {
                        const float way = glm::distance(particle.pos, kEnd);
                        nearest = std::min(nearest, way);
                        farthest = std::max(farthest, way);
                    }
                }
                tickEffects(*effects, {}, looks::tenPlayers());
                ++ticks;
            }
            CHECK(ticks == kExplosionTicks);
            CHECK(std::abs(nearest - gun.row().splashRadius) <= 1.0f);
            CHECK(std::abs(farthest - gun.row().splashRadius) <= 1.0f);
        }
    }
}

// The contrast is the rail: a hit of a weapon with no splash and no beam keeps its sparks.
TEST_CASE("looks: a beam gives its tracer and no sparks (table: lance and rail)") {
    for (const Gun &gun : {lance(), rail()}) {
        CAPTURE(gun.name);
        const std::unique_ptr<Effects> effects = effectsOf(gun.id(), kNone);
        CHECK(countOf(*effects, ParticleKind::Tracer) == 1);
        CHECK(countOf(*effects, ParticleKind::Spark) ==
              (gun.name == "lance" ? 0 : kSparksPerImpact));
        CHECK(countOf(*effects, ParticleKind::Explosion) == 0);
    }
}

TEST_CASE("looks: the first running effect in the fixed order gives the tint (table: 6 effects and "
          "each pair)") {
    struct Row {
        std::string name;
        std::uint8_t skill;
        TimedEffect PlayerState::*effect;
    };
    const std::vector<Row> rows = {
        {"gravity", skills::floatSkill().id(), &PlayerState::gravityEffect},
        {"shield", canopy().id(), &PlayerState::shieldEffect},
        {"heal", rally().id(), &PlayerState::healEffect},
        {"reduction", brace().id(), &PlayerState::reductionEffect},
        {"speed", sprint().id(), &PlayerState::speedEffect},
        {"slow of a trigger", snare().id(), &PlayerState::slowEffect},
    };
    REQUIRE(snare().row().effectKind == EffectKind::AreaVolume); // and still a tint for its victim
    const WorldState state = looks::tenPlayers();
    const PlayerState &plain = scene::playerOf(state, kEnemy);
    const auto colourOf = [&](const Row &row) {
        PlayerState player = plain;
        player.shield = 10;
        player.*row.effect = looks::effectOf(row.skill, 9);
        return playerColor(kEnemy, player);
    };
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CAPTURE(rows[i].name);
        CHECK(colourOf(rows[i]) != teamColor(teamOf(kEnemy)));
        for (std::size_t j = i + 1; j < rows.size(); ++j) {
            CAPTURE(rows[j].name);
            PlayerState player = plain;
            player.shield = 10;
            player.*rows[i].effect = looks::effectOf(rows[i].skill, 1);
            player.*rows[j].effect = looks::effectOf(rows[j].skill, 9);
            CHECK(colourOf(rows[i]) != colourOf(rows[j]));
            CHECK(playerColor(kEnemy, player) == colourOf(rows[i]));
        }
    }
}

TEST_CASE("looks: only a cloud is opaque and it fills the view from inside (table: 3 places)") {
    WorldState state = looks::tenPlayers();
    const glm::vec3 origin{200.0f, 50.0f, 0.0f};
    CHECK_FALSE(cloudColorAt(state, origin).has_value());
    state.areas[0] = areaOf(skills::slowField(), origin, kUser, 9);
    state.areas[1] = areaOf(snare(), origin, kEnemy, 9);
    CHECK_FALSE(cloudColorAt(state, origin).has_value());
    state.areas[2] = areaOf(smoke(), origin, kUser, 9);

    const AreaVolumes volumes = areaVolumes(state);
    REQUIRE(volumes.count == 3); // both teams see a trigger
    CHECK_FALSE(volumes.volumes[0].isOpaque);
    CHECK_FALSE(volumes.volumes[1].isOpaque);
    CHECK(volumes.volumes[2].isOpaque);

    const float radius = smoke().row().radius;
    for (const float distance : {0.0f, radius, radius + 0.5f}) {
        CAPTURE(distance);
        const std::optional<glm::vec3> colour =
            cloudColorAt(state, origin + glm::vec3(distance, 0.0f, 0.0f));
        CHECK(colour.has_value() == (distance <= radius));
        if (colour) {
            CHECK(*colour == smoke().row().colour);
        }
    }
    state.areas[2].ticksLeft = 0;
    CHECK_FALSE(cloudColorAt(state, origin).has_value());
}

// The worry "a new projectile is drawn from the origin of the map". The two last rows are a place
// that was free and a place that held another projectile one tick before.
TEST_CASE("looks: a projectile is blended with itself only and its trail is behind it (table: 5 "
          "places)") {
    const glm::vec3 from{100.0f, 200.0f, 60.0f};
    const glm::vec3 to{108.0f, 200.0f, 60.0f};
    const glm::vec3 east{1000.0f, 0.0f, 0.0f};
    const Projectile now = projectileOf(launcher(), kUser, to, east, 50);
    Projectile old = projectileOf(launcher(), kUser, from, east, 51);
    const auto shapesOf = [](const Projectile &before, const Projectile &after, float alpha) {
        WorldState previous = looks::tenPlayers();
        WorldState current = previous;
        previous.projectiles[3] = before;
        current.projectiles[3] = after;
        return text(projectileShapes(previous, current, alpha));
    };
    const auto at = [](glm::vec3 pos) {
        return "[" + movement::vec(pos) + " / " +
               movement::vec(pos - glm::vec3(kProjectileTrail, 0.0f, 0.0f)) + "]";
    };
    CHECK(shapesOf(old, now, 0.0f) == at(from));
    CHECK(shapesOf(old, now, 0.25f) == at(from + (to - from) * 0.25f));
    CHECK(shapesOf(old, now, 1.0f) == at(to));
    CHECK(shapesOf(Projectile{}, now, 0.25f) == at(to)); // new
    for (const std::int32_t ticks : {1, 50, 52}) {       // reused
        old.ticksLeft = ticks;
        CHECK(shapesOf(old, now, 0.25f) == at(to));
    }
    old.ticksLeft = 1;
    CHECK(shapesOf(old, Projectile{}, 0.25f) == ""); // over

    // A full array, in its order.
    WorldState state = looks::tenPlayers();
    std::string all;
    for (std::size_t i = 0; i < state.projectiles.size(); ++i) {
        const glm::vec3 place(static_cast<float>(i), 5.0f, 5.0f);
        state.projectiles[i] = projectileOf(launcher(), kUser, place, east, 9);
        all += at(place);
    }
    CHECK(text(projectileShapes(state, state, 0.5f)) == all);
}

// Criterion R9: the cloud stands between the viewer and both players, or it is not there.
TEST_CASE("looks: a cloud hides the name tag of an enemy and not the marker of a teammate (table: "
          "with and without)") {
    const MapData map = skills::arena();
    for (const bool hasCloud : {false, true}) {
        CAPTURE(hasCloud);
        teamview::Frame frame = looks::skillFrame(loadout::bolt(), 2);
        const glm::vec3 viewer = skills::kUserSpot;
        frame.camera = teamview::cameraAt(viewer);
        scene::playerOf(frame.state, kUser).origin = viewer;
        scene::playerOf(frame.state, kTeammate).origin = viewer + glm::vec3(700.0f, 60.0f, 0.0f);
        scene::playerOf(frame.state, kEnemy).origin = viewer + glm::vec3(700.0f, -60.0f, 0.0f);
        scene::playerOf(frame.state, kEnemy + 1).origin = viewer - glm::vec3(300.0f, 0.0f, 0.0f);
        if (hasCloud) {
            const glm::vec3 middle = viewer + glm::vec3(350.0f, 0.0f, -viewer.z);
            frame.state.areas[0] = areaOf(smoke(), middle, kUser, 9);
        }
        const HudLayout layout = looks::layoutOf(frame, &map, huds::kDesignSize);
        CHECK(huds::textsOf(layout, HudElement::NameTags) == (hasCloud ? "" : "Bolt"));
        CHECK(huds::quadItems(layout, HudElement::TeammateMarkers).size() >= 1U);
        CHECK_FALSE(huds::textItems(layout, HudElement::TeammateMarkers).empty());
    }
}
