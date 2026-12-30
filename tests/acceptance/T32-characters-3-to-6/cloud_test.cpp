#include "roster.h"

#include "bots/skill_use.h"

#include "acceptance/T20-perception/senses.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace roster;
using namespace skills;

// What a vision cloud blocks and what it does not. `looks_test.cpp` has the name tag and the
// marker of a teammate.

namespace {

constexpr std::int32_t kLong = 1000; // ticks that no case reaches

Area cloudAt(glm::vec3 origin, int owner = kEnemy) {
    return roster::areaOf(smoke(), origin, owner, kLong);
}

// Between the user, the enemy and the teammate of `skills::stage`.
constexpr glm::vec3 kBetween{-64.0f, 0.0f, 24.0f};

} // namespace

// Criterion R8, and the worry "a cloud blocks a line behind it".
TEST_CASE("cloud: it blocks a line that comes within its radius between both ends (table)") {
    constexpr glm::vec3 kCentre{0.0f, 0.0f, 100.0f};
    const float r = smoke().row().radius;
    struct Row {
        std::string name;
        glm::vec3 from, to; // from the centre
        bool isBlocked;
    };
    const std::vector<Row> rows = {
        {"through the centre", {-600.0f, 0.0f, 0.0f}, {600.0f, 0.0f, 0.0f}, true},
        {"at the radius", {-600.0f, r, 0.0f}, {600.0f, r, 0.0f}, true},
        {"just inside", {-600.0f, 0.0f, r - 0.5f}, {600.0f, 0.0f, r - 0.5f}, true},
        {"just outside", {-600.0f, r + 0.5f, 0.0f}, {600.0f, r + 0.5f, 0.0f}, false},
        {"the start inside", {20.0f, 0.0f, 0.0f}, {600.0f, 0.0f, 0.0f}, true},
        {"the end inside", {-600.0f, 0.0f, 0.0f}, {-20.0f, 0.0f, 0.0f}, true},
        {"both ends inside", {20.0f, 0.0f, 0.0f}, {40.0f, 10.0f, 0.0f}, true},
        {"the end at the radius", {-600.0f, 0.0f, 0.0f}, {-r, 0.0f, 0.0f}, true},
        {"the cloud behind the end", {-600.0f, 0.0f, 0.0f}, {-r - 0.5f, 0.0f, 0.0f}, false},
        {"the cloud behind the start", {r + 0.5f, 0.0f, 0.0f}, {600.0f, 0.0f, 0.0f}, false},
    };
    WorldState state;
    state.areas[1] = cloudAt(kCentre); // not the first place
    WorldState expired = state;
    expired.areas[1].ticksLeft = 0;
    WorldState other = state;
    other.areas[1] = skills::areaOf(kCentre, kEnemy, kLong);
    WorldState trap = state;
    trap.areas[1] = roster::areaOf(snare(), kCentre, kEnemy, kLong);
    for (const Row &row : rows) {
        CAPTURE(row.name);
        const glm::vec3 from = kCentre + row.from;
        const glm::vec3 to = kCentre + row.to;
        CHECK(isCloudBetween(state, from, to) == row.isBlocked);
        CHECK(isCloudBetween(state, to, from) == row.isBlocked);
        CHECK_FALSE(isCloudBetween(expired, from, to));
        CHECK_FALSE(isCloudBetween(other, from, to));
        CHECK_FALSE(isCloudBetween(trap, from, to));
    }
}

// Criterion R9, and the worry "a cloud does not block the sight of bots". The bot of each team
// looks through the cloud, which belongs to one of the teams.
TEST_CASE("cloud: a bot sees no enemy through it but still hears it (table: both teams)") {
    struct Row {
        std::string name;
        std::optional<glm::vec3> cloud;
        bool isSeen;
    };
    const float r = smoke().row().radius;
    const glm::vec3 west{-400.0f, 0.0f, 24.0f};
    const glm::vec3 east{400.0f, 0.0f, 24.0f};
    const std::vector<Row> rows = {
        {"no cloud", std::nullopt, true},
        {"between them", glm::vec3(0.0f, 0.0f, 0.0f), false},
        {"on the west player", west, false},
        {"beside the line", glm::vec3(0.0f, r + 30.0f, 24.0f), true},
        {"behind the west player", west - glm::vec3(r + 30.0f, 0.0f, 0.0f), true},
        {"behind the east player", east + glm::vec3(r + 30.0f, 0.0f, 0.0f), true},
    };
    const MapData map = shots::arena();
    for (const int bot : {kUser, kEnemy}) {
        const int enemy = bot == kUser ? kEnemy : kUser;
        CAPTURE(bot);
        for (const Row &row : rows) {
            CAPTURE(row.name);
            World world;
            shots::startPlaying(world, map, neutralMatchConfig());
            senses::placeLooking(world, kUser, west, 0.0f);
            senses::placeLooking(world, kEnemy, east, 180.0f);
            if (row.cloud) {
                setAreas(world, {cloudAt(*row.cloud, kUser)});
            }
            senses::Mind mind(bot);
            senses::loop(world, mind);
            CHECK(senses::seesNow(world, mind.bot, enemy) == row.isSeen);
            // A shot into the floor is a sound.
            senses::loop(world, senses::holdStillBut(world, enemy, shots::fireAlong(90.0f, -60.0f)),
                         mind);
            REQUIRE(senses::soundCount(world, enemy) > 0);
            CHECK(senses::beliefAbout(mind.bot, enemy).has_value());
            if (!row.isSeen) {
                CHECK(senses::hearsNow(world, mind.bot, enemy));
            }
        }
    }
}

// Criterion R9: the deliveries that ask for line of sight, for each owner of the cloud.
TEST_CASE("cloud: a cone and an aim at an ally find nobody through it (table: 3 skills)") {
    for (const Skill &skill : {shove(), mend(), cover()}) {
        CAPTURE(skill.name);
        const SkillDelivery delivery = skill.row().delivery;
        REQUIRE((delivery == SkillDelivery::Cone || delivery == SkillDelivery::AimAlly));
        for (const int owner : {kUser, kEnemy}) {
            CAPTURE(owner);
            SkillWorld round(skill);
            World &world = round.world;
            setAreas(world, {cloudAt(kBetween, owner)});
            checkNoUse(world, skill);
            setAreas(world, {});
            advance(world);
            useSkill(world, skill);
        }
    }
}

// Criterion R9: the triggers whose skill needs the same sight. Rally and Canopy need no sight for
// their delivery, so for them the trigger itself must see the cloud.
TEST_CASE("cloud: a bot aims no help at a teammate behind it (table: 4 skills with 2 triggers)") {
    for (const Skill &skill : {mend(), rally(), cover(), canopy()}) {
        CAPTURE(skill.name);
        const BotTrigger trigger = skill.row().botTrigger;
        REQUIRE((trigger == BotTrigger::AllyLow || trigger == BotTrigger::AllyInFight));
        SkillWorld round(skill);
        World &world = round.world;
        signature::setHealth(world, kTeammate, 1);
        SkillSituation situation{};
        situation.matesInFight[kTeammate] = true;
        CHECK(skillAim(world, kUser, skill.row(), situation).has_value());
        setAreas(world, {cloudAt(kBetween)});
        CHECK_FALSE(skillAim(world, kUser, skill.row(), situation).has_value());
    }
}

// Criterion R9: the cloud is not solid. Each result is the one of the world without the cloud.
TEST_CASE("cloud: a shot and a projectile and splash and the ray of an aim point pass it (table)") {
    // The enemy is in the cloud of its own team.
    const auto isSame = [](World &clouded, World &clear) {
        CHECK(shots::eventTypes(clouded) == shots::eventTypes(clear));
        CHECK_FALSE(isTouched(clouded, clear, kEnemy));
        CHECK(activeProjectiles(clouded) == activeProjectiles(clear));
    };
    for (const bool isLauncher : {false, true}) {
        CAPTURE(isLauncher);
        GunWorld round(launcher());
        World &clear = round.world;
        loadout::takeInHand(clear, isLauncher ? kSignatureSlot : kBaseSlot, kUser);
        World clouded = clear;
        setAreas(clouded, {cloudAt(kEnemySpot)});
        const UserCmd cmd =
            shots::shotCmd(clear, kUser, shots::targetPoint(clear, kEnemy, HitZone::Body));
        std::int32_t damage = 0;
        for (int n = 0; n < 30; ++n) {
            const UserCmd now = n == 0 ? cmd : UserCmd{};
            advance(clear, kUser, now);
            advance(clouded, kUser, now);
            isSame(clouded, clear);
            damage += signature::damageTo(clouded, kEnemy);
        }
        CHECK(damage > 0);
    }
    {
        GunWorld round(launcher());
        World &clear = round.world;
        World clouded = clear;
        setAreas(clouded, {cloudAt(kEnemySpot)});
        const glm::vec3 point = kEnemySpot + glm::vec3(-70.0f, 0.0f, 0.0f);
        explodeAt(clear, launcher(), kUser, point);
        explodeAt(clouded, launcher(), kUser, point);
        isSame(clouded, clear);
        CHECK(signature::damageTo(clouded, kEnemy) > 0);
    }
    SkillWorld round(drag());
    World &world = round.world;
    const UserCmd cmd = viewAt(shots::eyeOf(world, kUser), {40.0f, 0.0f, 0.0f});
    const glm::vec3 point = aimedPoint(world, drag(), cmd);
    setAreas(world, {cloudAt(kEnemySpot)});
    useSkill(world, drag(), cmd);
    CHECK(shots::theEvent(world, EventType::SkillUse).pos2 == point);
}
