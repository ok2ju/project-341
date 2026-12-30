#include "roster.h"

#include "bots/bot.h"
#include "bots/gunner.h"
#include "bots/perception.h"

#include "acceptance/T20-perception/senses.h"

#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;

// What a bot knows of a moving enemy, and where it aims a projectile (PLAN 9 and the design).

namespace {

constexpr float kFlightMargin = 24.0f; // plan.md, R28: more than the 14 units of the start
constexpr float kAimTolerance = 0.5f;  // units, for a point

// A standing bot on the floor at the origin of the map.
PlayerState botPlayer() {
    PlayerState player;
    player.active = true;
    player.alive = true;
    player.grounded = true;
    player.origin = {0.0f, 0.0f, 24.0f};
    return player;
}

Belief beliefOf(glm::vec3 position, glm::vec3 velocity, bool isGrounded) {
    return {.slot = kEnemy,
            .source = BeliefSource::Seen,
            .age = 0,
            .position = position,
            .crouched = false,
            .velocity = velocity,
            .grounded = isGrounded};
}

// The lower pitch in degrees of a shot of `row` that reaches `point`. Empty: no angle does.
std::optional<float> pitchTo(const WeaponRow &row, glm::vec3 eye, glm::vec3 point) {
    const float h = std::hypot(point.x - eye.x, point.y - eye.y);
    const float z = point.z - eye.z;
    if (!row.gravity) {
        return glm::degrees(std::atan2(z, h));
    }
    const float v2 = row.projectileSpeed * row.projectileSpeed;
    const float g = kProjectileGravity;
    const float under = v2 * v2 - g * (g * h * h + 2.0f * z * v2);
    if (under < 0.0f) {
        return std::nullopt;
    }
    return glm::degrees(std::atan((v2 - std::sqrt(under)) / (g * h)));
}

// The two steps under "Interface" of plan.md.
std::optional<glm::vec3> expectedPoint(const WeaponRow &row, glm::vec3 eye, const Belief &target) {
    const HitVolumes volumes = hitVolumes(target.crouched);
    glm::vec3 first = target.position + (volumes.bodyMins + volumes.bodyMaxs) * 0.5f;
    if (row.splashRadius > 0.0f && target.grounded) {
        first.z = target.position.z + volumes.bodyMins.z;
    }
    const glm::vec3 flat{target.velocity.x, target.velocity.y, 0.0f};
    const glm::vec3 led = first + flat * (glm::distance(eye, first) / row.projectileSpeed);
    float time = glm::distance(eye, led) / row.projectileSpeed;
    if (row.gravity) {
        const std::optional<float> pitch = pitchTo(row, eye, led);
        if (!pitch) {
            return std::nullopt;
        }
        time = std::hypot(led.x - eye.x, led.y - eye.y) /
               (row.projectileSpeed * std::cos(glm::radians(*pitch)));
    }
    const glm::vec3 point = first + flat * time;
    return pitchTo(row, eye, point) ? std::optional(point) : std::nullopt;
}

// A flight along `view` in steps of a tenth of a tick, until 2 s are over.
struct Pass {
    float point = std::numeric_limits<float>::max(); // the nearest distance to the aim point
    float enemy = std::numeric_limits<float>::max(); // and to the box of the moving enemy
};

Pass fly(const WeaponRow &row, glm::vec3 eye, ViewAngles view, glm::vec3 point,
         const Belief &target) {
    const glm::vec3 direction = viewForward(view.yaw, view.pitch);
    const glm::vec3 start = eye + direction * kProjectileStartDistance;
    const glm::vec3 half = kUpward * (row.gravity ? 0.5f * kProjectileGravity : 0.0f);
    const glm::vec3 flat{target.velocity.x, target.velocity.y, 0.0f};
    Pass pass;
    for (int step = 0; step <= 20 * kTickRate; ++step) {
        const float time = static_cast<float>(step) * kTickSeconds * 0.1f;
        const glm::vec3 pos =
            start + direction * (row.projectileSpeed * time) - half * (time * time);
        const glm::vec3 origin = target.position + flat * time;
        const glm::vec3 nearest =
            glm::clamp(pos, origin + kPlayerMins, origin + playerMaxs(target.crouched));
        pass.point = std::min(pass.point, glm::distance(pos, point));
        pass.enemy = std::min(pass.enemy, glm::distance(pos, nearest));
    }
    return pass;
}

} // namespace

// Criterion R27.
TEST_CASE("belief: a seen enemy has its velocity and its footing and a heard one is at rest on the "
          "floor") {
    const MapData map = shots::arena();
    for (const bool isGrounded : {true, false}) {
        CAPTURE(isGrounded);
        World world;
        shots::startPlaying(world, map, neutralMatchConfig());
        senses::placeLooking(world, kUser, {-300.0f, 0.0f, 24.0f}, 0.0f);
        place(world, kEnemy, {200.0f, 0.0f, isGrounded ? 24.0f : 120.0f}, isGrounded);
        shots::editPlayer(world, kEnemy, [](PlayerState &player) {
            player.velocity = glm::vec3(120.0f, -200.0f, 0.0f);
        });
        senses::Mind mind;
        senses::loop(world, mind);
        std::optional<Belief> belief = senses::beliefAbout(mind.bot, kEnemy);
        REQUIRE(belief.has_value());
        REQUIRE(isVisible(*belief));
        CHECK(belief->velocity == playerOf(world, kEnemy).velocity);
        CHECK(glm::length(belief->velocity) > 100.0f);
        CHECK(belief->grounded == playerOf(world, kEnemy).grounded);
        CHECK(belief->grounded == isGrounded);

        // The bot turns away and hears a shot. The last sight does not stay in the belief.
        senses::look(world, kUser, 180.0f);
        senses::loop(world, senses::holdStillBut(world, kEnemy, shots::fireAlong(0.0f)), mind);
        belief = senses::beliefAbout(mind.bot, kEnemy);
        REQUIRE(belief.has_value());
        REQUIRE(belief->source == BeliefSource::Heard);
        CHECK(belief->velocity == glm::vec3(0.0f));
        CHECK(belief->grounded);
    }
}

// Criterion R28, and the worry "a bot misses each moving enemy".
TEST_CASE("projectile aim: two steps of lead and a flight that arrives (table: 2 weapons and 10 "
          "targets)") {
    struct Row {
        std::string name;
        float side; // the target is this many degrees off the X axis
        float rise; // of the target over the floor of the bot
        glm::vec3 velocity;
        bool isGrounded;
        bool isHit; // the splash reaches the moving enemy
    };
    const float run = MoveTuning{}.maxSpeed;
    const std::vector<Row> rows = {
        {"at rest", 0.0f, 0.0f, {}, true, true},
        {"at rest beside", 70.0f, 0.0f, {}, true, true},
        {"across", 0.0f, 0.0f, {0.0f, run, 0.0f}, true, true},
        {"across the other way", 30.0f, 0.0f, {run * 0.5f, -run * 0.866f, 0.0f}, true, true},
        {"toward", 0.0f, 0.0f, {-run, 0.0f, 0.0f}, true, false},
        {"away", 0.0f, 0.0f, {run, 0.0f, 0.0f}, true, false},
        {"in the air", 0.0f, 60.0f, {0.0f, 0.0f, 0.0f}, false, true},
        {"in a jump across", 0.0f, 40.0f, {0.0f, run, 250.0f}, false, false},
        {"higher", 0.0f, 120.0f, {0.0f, run, 0.0f}, true, true},
        {"lower", 0.0f, -100.0f, {0.0f, run, 0.0f}, true, true},
    };
    const PlayerState bot = botPlayer();
    const glm::vec3 eye = shots::eyeOf(bot);
    for (const Gun &gun : splashGuns()) {
        const WeaponRow row = gun.row();
        const float distance = (row.botRangeMin + row.botRangeMax) * 0.5f;
        for (const Row &place : rows) {
            CAPTURE(gun.name);
            CAPTURE(place.name);
            const glm::vec3 position =
                bot.origin + viewForward(place.side, 0.0f) * distance + kUpward * place.rise;
            const Belief target = beliefOf(position, place.velocity, place.isGrounded);
            const std::optional<ProjectileAim> aim = projectileAim(bot, row, target, false);
            const std::optional<glm::vec3> expected = expectedPoint(row, eye, target);
            REQUIRE(expected.has_value());
            REQUIRE(aim.has_value());
            CHECK(isNearVector(aim->point, *expected, kAimTolerance));
            const float pitch = pitchTo(row, eye, *expected).value_or(0.0f);
            CHECK(isNear(aim->view.pitch, pitch, 0.1f)); // the lower of two angles
            const Pass pass = fly(row, eye, aim->view, aim->point, target);
            CHECK(pass.point <= kFlightMargin);
            if (place.isHit) {
                CHECK(pass.enemy <= row.splashRadius);
            }
            // The head counts for a row with no splash only.
            const std::optional<ProjectileAim> head = projectileAim(bot, row, target, true);
            REQUIRE(head.has_value());
            CHECK(head->point == aim->point);
        }
    }
}

// Criterion R28: a row with no splash aims at the centre of the body box or of the head box. The
// row is a copy, because both weapons have splash.
TEST_CASE("projectile aim: without splash it is the middle of the body or of the head") {
    const PlayerState bot = botPlayer();
    WeaponRow row = launcher().row();
    row.splashRadius = 0.0f;
    const Belief target = beliefOf({500.0f, 0.0f, 24.0f}, glm::vec3(0.0f), true);
    for (const bool isHead : {false, true}) {
        CAPTURE(isHead);
        const std::optional<ProjectileAim> aim = projectileAim(bot, row, target, isHead);
        REQUIRE(aim.has_value());
        const glm::vec3 box = shots::aimPoint(isHead ? HitZone::Head : HitZone::Body, false);
        CHECK(isNearVector(aim->point, target.position + box, kAimTolerance));
    }
}

// Criterion R28: no angle reaches the target. The reach on flat ground is about v² / g.
TEST_CASE("projectile aim: the lobber has none beyond its reach also when only the led point is "
          "beyond (table)") {
    const PlayerState bot = botPlayer();
    const WeaponRow row = lobber().row();
    const float reach = row.projectileSpeed * row.projectileSpeed / kProjectileGravity;
    struct Row {
        std::string name;
        float distance;
        float speed; // away from the bot
        bool isReached;
    };
    const std::vector<Row> rows = {
        {"inside the reach", reach - 20.0f, 0.0f, true},
        {"beyond the reach", reach + 100.0f, 0.0f, false},
        {"the led point beyond the reach", reach - 20.0f, 320.0f, false},
        {"a far target that comes near", reach - 20.0f, -320.0f, true},
    };
    for (const Row &place : rows) {
        CAPTURE(place.name);
        const Belief target =
            beliefOf({place.distance, 0.0f, 24.0f}, {place.speed, 0.0f, 0.0f}, true);
        CHECK(projectileAim(bot, row, target, false).has_value() == place.isReached);
        CHECK(projectileAim(bot, launcher().row(), target, false).has_value());
    }
}
