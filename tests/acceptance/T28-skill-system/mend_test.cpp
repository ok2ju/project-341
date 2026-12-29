#include "skills.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace skills;
using shots::editPlayer;

// Mend is `AimAlly` and `HealOverTime`. "Tick T" is the tick of a use.

namespace {

constexpr glm::vec3 kUserAir{-600.0f, 0.0f, 200.0f};
constexpr int kNobody = -1;

std::int32_t healAmount() { return static_cast<std::int32_t>(mend().row().amount); }
std::int32_t healTicks() { return mend().row().durationTicks; }

// The points that a heal has given k ticks after its use.
std::int32_t healedAfter(std::int32_t k) {
    return std::min(k, healTicks()) * healAmount() / healTicks();
}

// A health from which a whole heal stays below 100.
std::int32_t lowHealth() { return kFullHealth - healAmount() - 10; }

void setHealth(World &world, int slot, std::int32_t health) {
    editPlayer(world, slot, [health](PlayerState &player) { player.health = health; });
}

// The slots with a running heal, as text.
std::string healed(const World &world) {
    std::string text;
    for (const int slot : kActiveSlots) {
        if (playerOf(world, slot).healEffect.ticksLeft > 0) {
            text += (text.empty() ? "" : " ") + std::to_string(slot);
        }
    }
    return text;
}

} // namespace

// Criteria A2f and A4, and the worries "Mend takes the nearest teammate and not the one with the
// smallest angle", "Mend picks a teammate behind a wall and gives up" and "Mend heals an enemy".
// The view is level along +X. An enemy stands exactly in the view in every row.
TEST_CASE("mend: it finds the living teammate with the smallest angle to the view (table: 11 "
          "places)") {
    const float range = mend().row().range;
    const float angle = mend().row().angle;
    const float narrow = 0.2f * angle; // two angles inside the limit
    const float wide = 0.6f * angle;
    struct Place {
        float yaw; // from the eye of the user
        float pitch;
        float distance;
        bool alive = true;
    };
    struct Row {
        std::string name;
        Place teammate;
        std::optional<Place> second;
        int target;
    };
    const std::vector<Row> rows = {
        {"the smaller angle is further away",
         {wide, 0.0f, 100.0f},
         Place{narrow, 0.0f, 400.0f},
         kSecondTeammate},
        {"the smaller angle is nearer",
         {narrow, 0.0f, 100.0f},
         Place{wide, 0.0f, 400.0f},
         kTeammate},
        {"equal angles", {wide, 0.0f, 300.0f}, Place{-wide, 0.0f, 300.0f}, kTeammate},
        {"the smaller angle is dead",
         {narrow, 0.0f, 200.0f, false},
         Place{wide, 0.0f, 200.0f},
         kSecondTeammate},
        {"the smaller angle is beyond the range",
         {narrow, 0.0f, range + 1.0f},
         Place{wide, 0.0f, 200.0f},
         kSecondTeammate},
        {"inside the angle", {angle - 1.0f, 0.0f, 100.0f}, {}, kTeammate},
        {"outside the angle", {angle + 1.0f, 0.0f, 100.0f}, {}, kNobody},
        {"outside the angle below", {0.0f, -1.0f - angle, 100.0f}, {}, kNobody},
        {"inside the range", {0.0f, 0.4f * angle, range - 1.0f}, {}, kTeammate},
        {"beyond the range", {0.0f, -0.4f * angle, range + 1.0f}, {}, kNobody},
        {"dead", {0.0f, 0.0f, 200.0f, false}, {}, kNobody},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        SkillWorld round(mend());
        World &world = round.world;
        placeInAir(world, kUser, kUserAir);
        const glm::vec3 eye = shots::eyeOf(world, kUser);
        placeInAir(world, kEnemy, along(eye, 0.0f, 0.0f, 50.0f));
        const auto put = [&world, eye](int slot, const Place &place) {
            placeInAir(world, slot, along(eye, place.yaw, place.pitch, place.distance));
            editPlayer(world, slot, [&place](PlayerState &player) { player.alive = place.alive; });
        };
        put(kTeammate, row.teammate);
        if (row.second) {
            put(kSecondTeammate, *row.second);
        }
        if (row.target == kNobody) {
            checkNoUse(world, mend());
            CHECK(healed(world) == "");
            continue;
        }
        useSkill(world, mend());
        CHECK(healed(world) == std::to_string(row.target));
        CHECK(running(playerOf(world, row.target).healEffect) == Running{healTicks(), mend().id()});
        CHECK(cooldownOf(world, mend()) == mend().row().cooldownTicks);
    }
}

// Criterion A2f, and the worry "Mend picks a teammate behind a wall and gives up".
TEST_CASE("mend: a teammate behind a wall is no target and the next one is (table: alone and with "
          "another one)") {
    for (const bool hasSecond : {false, true}) {
        CAPTURE(hasSecond);
        SkillWorld round(skillConfig(mast()), wallArena());
        World &world = round.world;
        const glm::vec3 eye = shots::eyeOf(world, kUser);
        placeInAir(world, kTeammate, along(eye, 0.0f, 0.0f, 250.0f)); // the wall is 128 away
        placeOnGround(world, kEnemy, {300.0f, 300.0f, 24.0f});
        if (hasSecond) {
            placeInAir(world, kSecondTeammate, along(eye, 0.6f * mend().row().angle, 0.0f, 90.0f));
            useSkill(world, mend());
            CHECK(healed(world) == std::to_string(kSecondTeammate));
        } else {
            checkNoUse(world, mend());
        }
    }
}

// Criterion A2f: the line of sight runs from the eye of the user to the origin of the teammate. The
// staged enemy stands in the way and does not block it.
TEST_CASE("mend: the line of sight runs from the eye to the origin of the teammate (table: 2 low "
          "walls)") {
    for (const float wall : {kLowWallNearUser, kLowWallNearTarget}) {
        CAPTURE(wall);
        SkillWorld round(skillConfig(mast()), lowWallArena(wall));
        if (wall == kLowWallNearUser) {
            useSkill(round.world, mend());
            CHECK(healed(round.world) == std::to_string(kTeammate));
        } else {
            checkNoUse(round.world, mend());
        }
    }
}

// Criterion A2f ("Never the user" in the Interface of plan.md), and the worry "Mend heals the
// user". The view straight down points at the origin of the user, and no teammate is near it.
TEST_CASE("mend: a user that looks down at itself finds nobody") {
    SkillWorld round(mend());
    World &world = round.world;
    checkNoUse(world, mend(), viewCmd(0.0f, -kMaxPitch));
    CHECK(healed(world) == "");
    advance(world); // the button goes up
    useSkill(world, mend());
    CHECK(healed(world) == std::to_string(kTeammate));
}

// Criteria A2f, A4 and R8, and the worries "the heal gives one point too few or too many", "Mend
// heals the user", "Mend heals an enemy" and "a heal on a higher slot runs one tick ahead". The
// user looks at the target from 200 units away.
TEST_CASE(
    "mend: the target gains 1 health every durationTicks / amount ticks and nobody else gains "
    "any (table: 4 pairs of slots)") {
    struct Row {
        int user;
        int target;
    };
    const std::vector<Row> rows = {
        {kUser, kTeammate},
        {kTeammate, kUser},
        {kSecondTeammate, kTeammate},
        {kEnemy, kThirdEnemy},
    };
    REQUIRE(lowHealth() > 0);
    REQUIRE(healedAfter(healTicks()) == healAmount());
    for (const Row &row : rows) {
        CAPTURE(row.user);
        CAPTURE(row.target);
        SkillWorld round(skillConfig(mast(), mast()));
        World &world = round.world;
        placeOnGround(world, row.user, {300.0f, -500.0f, 24.0f});
        placeOnGround(world, row.target, {500.0f, -500.0f, 24.0f});
        for (const int slot : kActiveSlots) {
            setHealth(world, slot, lowHealth());
        }
        BrokenTicks wrong;
        BrokenTicks othersChanged;
        for (int k = 0; k <= healTicks() + 20; ++k) { // tick T + k
            if (k == 0) {
                useSkill(world, mend(), {}, row.user);
            } else {
                advance(world);
            }
            for (const int slot : kActiveSlots) {
                const std::int32_t health = playerOf(world, slot).health;
                if (slot == row.target) {
                    wrong.add(k, health != lowHealth() + healedAfter(k));
                } else {
                    othersChanged.add(k, health != lowHealth());
                }
            }
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
        CAPTURE(othersChanged.firstTick);
        CHECK(othersChanged.count == 0);
        CHECK(running(playerOf(world, row.target).healEffect) == kNotRunning);
    }
}

// Criterion R7 and night choice 10, and the worry "the heal goes over 100". The target loses health
// in the middle of the heal: the points that it lost at 100 do not come later.
TEST_CASE("mend: health stops at 100 and a point at 100 is lost") {
    constexpr std::int32_t kMissing = 3;
    const std::int32_t half = healTicks() / 2;
    REQUIRE(healedAfter(half) > kMissing);
    SkillWorld round(mend());
    World &world = round.world;
    setHealth(world, kTeammate, kFullHealth - kMissing);
    const std::int32_t wounded = lowHealth();
    BrokenTicks wrong;
    for (int k = 0; k <= healTicks() + 20; ++k) { // tick T + k
        if (k == 0) {
            useSkill(world, mend());
        } else {
            advance(world);
        }
        const std::int32_t expected =
            k <= half ? std::min(kFullHealth - kMissing + healedAfter(k), kFullHealth)
                      : wounded + healedAfter(k) - healedAfter(half);
        wrong.add(k, playerOf(world, kTeammate).health != expected);
        if (k == half) {
            setHealth(world, kTeammate, wounded);
        }
    }
    CAPTURE(wrong.firstTick);
    CHECK(wrong.count == 0);
}

// Criterion R7, and the worry "two heals add up". The second use comes in the middle of the first
// heal and in the middle of a step of it, from the same user and from another one.
TEST_CASE("mend: a new heal replaces the running one (table: the same user and another one)") {
    const std::int32_t step = healTicks() / healAmount();
    const std::int32_t second = healTicks() / 2 + step / 2; // the tick of the second use
    for (const int user : {kUser, kSecondTeammate}) {
        CAPTURE(user);
        SkillWorld round(mend());
        World &world = round.world;
        placeOnGround(world, kSecondTeammate, kUserSpot + glm::vec3(0.0f, 40.0f, 0.0f));
        setHealth(world, kTeammate, 1);
        useSkill(world, mend());
        for (int k = 1; k < second; ++k) {
            advance(world);
        }
        editPlayer(world, kUser, [](PlayerState &player) { player.cooldowns = {}; });
        BrokenTicks wrong;
        for (int k = 0; k <= healTicks() + 20; ++k) { // ticks from the second use on
            if (k == 0) {
                const glm::vec3 eye = shots::eyeOf(world, user);
                useSkill(world, mend(), viewAt(eye, playerOf(world, kTeammate).origin), user);
            } else {
                advance(world);
            }
            wrong.add(k, playerOf(world, kTeammate).health !=
                             std::min(1 + healedAfter(second) + healedAfter(k), kFullHealth));
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}

// Criterion R7, and the worry "the heal revives a dead player".
TEST_CASE("mend: a target that dies stays dead with no health") {
    SkillWorld round(mend());
    World &world = round.world;
    setHealth(world, kTeammate, 1);
    useSkill(world, mend());
    weapons::readyShot(world, kEnemy);
    shots::shootAt(world, kEnemy, shots::targetPoint(world, kTeammate, HitZone::Body));
    REQUIRE_FALSE(playerOf(world, kTeammate).alive);
    BrokenTicks revived;
    for (int k = 1; k <= healTicks(); ++k) {
        advance(world);
        revived.add(k, playerOf(world, kTeammate).alive || playerOf(world, kTeammate).health != 0);
    }
    CAPTURE(revived.firstTick);
    CHECK(revived.count == 0);
}

// Criterion R7 and night choice 12, and the worry "the heal goes on in RoundEnd". The restored heal
// gives its next point on the next tick, and the first row shows that it does in Playing.
TEST_CASE(
    "mend: the heal ends in RoundEnd and gives no point there (table: Playing and RoundEnd)") {
    const std::int32_t step = healTicks() / healAmount();
    for (const bool isRoundEnd : {false, true}) {
        CAPTURE(isRoundEnd);
        SkillWorld round(mend());
        World &world = round.world;
        if (isRoundEnd) {
            rounds::winRound(world, rounds::kTeamA);
            REQUIRE(world.state().phase == MatchPhase::RoundEnd);
        }
        editPlayer(world, kTeammate, [step](PlayerState &player) {
            player.health = lowHealth();
            player.healEffect = effectOf(mend(), healTicks() - step + 1);
        });
        advance(world);
        CHECK(playerOf(world, kTeammate).health == lowHealth() + (isRoundEnd ? 0 : 1));
        CHECK((running(playerOf(world, kTeammate).healEffect) == kNotRunning) == isRoundEnd);
        rounds::idle(world, 2 * step);
        CHECK(playerOf(world, kTeammate).health == lowHealth() + (isRoundEnd ? 0 : 3));
    }
}
