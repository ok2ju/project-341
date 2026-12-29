#include "skills.h"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace skills;
using shots::editPlayer;

// Guard is `Self` and `Shield`. "Tick T" is the tick of a use.

namespace {

std::int32_t guardAmount() { return static_cast<std::int32_t>(guard().row().amount); }

void setShield(World &world, std::int32_t shield, const TimedEffect &effect) {
    editPlayer(world, kUser, [shield, &effect](PlayerState &player) {
        player.shield = shield;
        player.shieldEffect = effect;
    });
}

} // namespace

// Criterion A2c, and the worry "the shield test passes because the shot missed". The enemy shoots
// until the shield is gone and health is lost. The amounts come from the Damage events.
TEST_CASE("guard: the shield absorbs damage before health") {
    SkillWorld round(guard());
    World &world = round.world;
    useSkill(world, guard());
    CHECK(playerOf(world, kUser).shield == guardAmount());
    CHECK(playerOf(world, kUser).health == kFullHealth);
    int hits = 0;
    while (playerOf(world, kUser).health == kFullHealth) {
        REQUIRE(hits < 20);
        const std::int32_t shield = playerOf(world, kUser).shield;
        weapons::readyShot(world, kEnemy);
        shots::shootAt(world, kEnemy, shots::targetPoint(world, kUser, HitZone::Body));
        const GameEvent damage = shots::theEvent(world, EventType::Damage);
        REQUIRE(damage.player == kUser);
        const auto amount = static_cast<std::int32_t>(damage.amount);
        REQUIRE(amount > 0);
        const std::int32_t absorbed = std::min(shield, amount);
        CHECK(playerOf(world, kUser).shield == shield - absorbed);
        CHECK(playerOf(world, kUser).health == kFullHealth - (amount - absorbed));
        ++hits;
    }
    CHECK(playerOf(world, kUser).shield == 0);
}

// Criteria A2c and R6, and the worries "the shield expires one tick early or late", "a second Guard
// keeps the old time" and "the end of the shield also takes health".
TEST_CASE("guard: all points expire durationTicks after the last use (table: first and second "
          "use)") {
    const SkillRow row = guard().row();
    constexpr std::int32_t kHealth = 40;
    for (const std::int32_t oldShield : {0, 10}) {
        CAPTURE(oldShield);
        SkillWorld round(guard());
        World &world = round.world;
        if (oldShield > 0) {
            setShield(world, oldShield, effectOf(guard(), 5));
        }
        editPlayer(world, kUser, [](PlayerState &player) { player.health = kHealth; });
        const std::int32_t shield = std::min(oldShield + guardAmount(), kShieldCap);
        BrokenTicks wrong;
        for (int n = 0; n <= row.durationTicks + 3; ++n) { // tick T + n
            if (n == 0) {
                useSkill(world, guard());
            } else {
                advance(world);
            }
            const bool isOn = n < row.durationTicks;
            const PlayerState &player = playerOf(world, kUser);
            const Running expected =
                isOn ? Running{row.durationTicks - n, guard().id()} : kNotRunning;
            wrong.add(n, player.shield != (isOn ? shield : 0) || player.health != kHealth ||
                             running(player.shieldEffect) != expected);
        }
        CAPTURE(wrong.firstTick);
        CHECK(wrong.count == 0);
    }
}

// Criterion R6, and the worry "Guard goes over the cap".
TEST_CASE("guard: the shield stops at kShieldCap (table: 5 shields before the use)") {
    REQUIRE(guardAmount() < kShieldCap);
    for (const std::int32_t before : {std::int32_t{0}, kShieldCap - guardAmount(),
                                      kShieldCap - guardAmount() + 1, kShieldCap - 1, kShieldCap}) {
        CAPTURE(before);
        SkillWorld round(guard());
        setShield(round.world, before, effectOf(guard(), 5));
        useSkill(round.world, guard());
        CHECK(playerOf(round.world, kUser).shield == std::min(before + guardAmount(), kShieldCap));
    }
}

// Criterion R6, and the worry "a restored shield with no effect is wiped". The first row also shows
// that the end takes only the points that are left.
TEST_CASE("guard: the end of the time takes the shield and no other end does (table: 3 states)") {
    constexpr std::int32_t kShield = 7;
    constexpr std::int32_t kHealth = 40;
    struct Row {
        std::string name;
        TimedEffect shieldEffect;
        TimedEffect gravityEffect;
        std::int32_t shield; // after three ticks
    };
    const std::vector<Row> rows = {
        {"the shield effect ends", effectOf(guard(), 1), {}, 0},
        {"no effect", {}, {}, kShield},
        {"another effect ends", {}, effectOf(floatSkill(), 1), kShield},
    };
    for (const Row &row : rows) {
        CAPTURE(row.name);
        SkillWorld round(guard());
        World &world = round.world;
        editPlayer(world, kUser, [&row](PlayerState &player) {
            player.health = kHealth;
            player.shield = kShield;
            player.shieldEffect = row.shieldEffect;
            player.gravityEffect = row.gravityEffect;
        });
        rounds::idle(world, 3);
        CHECK(playerOf(world, kUser).shield == row.shield);
        CHECK(playerOf(world, kUser).health == kHealth);
    }
}

// Criterion A4: Guard is for the user only.
TEST_CASE("guard: no other player changes") {
    SkillWorld round(guard());
    World &world = round.world;
    World idle = world;
    useSkill(world, guard());
    advance(idle);
    for (const int slot : kActiveSlots) {
        CAPTURE(slot);
        CHECK(rounds::sameBytes(playerOf(world, slot), playerOf(idle, slot)) == (slot != kUser));
    }
}
