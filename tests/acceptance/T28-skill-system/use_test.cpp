#include "skills.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

using namespace p341;
using namespace players;
using namespace skills;
using shots::editPlayer;

// The rules of PLAN 14 "Skill mechanism". "Tick T" is the tick of a use.

namespace {

constexpr UserCmd kNoCmd{};

UserCmd buttons(std::uint16_t held) { return viewCmd(0.0f, 0.0f, held); }

// Every field of the weapons of a player as text.
std::string weaponText(const PlayerState &player) {
    std::string text = "reload " + std::to_string(player.reloadTimer) + ", switch " +
                       std::to_string(player.switchTimer) + " to " +
                       std::to_string(player.pendingSlot) + ", refire " +
                       std::to_string(player.refireTimer) + ", zoom-in " +
                       std::to_string(player.zoomTimer) + (player.zoomed ? ", zoomed" : "") +
                       ", hand " + std::to_string(player.weaponSlot) + ", rounds";
    for (const std::int32_t rounds : player.magazine) {
        text += " " + std::to_string(rounds);
    }
    for (const std::int32_t rounds : player.reserve) {
        text += " " + std::to_string(rounds);
    }
    return text;
}

} // namespace

// Criterion R2, and the worry "a button uses the skill of another category".
TEST_CASE("tables: each character has one skill of each category and skillOf finds it") {
    for (std::size_t id = 0; id < characterTable().size(); ++id) {
        CAPTURE(id);
        PlayerState player;
        player.character = static_cast<std::uint8_t>(id);
        for (const SkillCategory category : kCategories) {
            const std::uint8_t skill = columnOf(characterTable()[id], category);
            REQUIRE(static_cast<std::size_t>(skill) < skillTable().size());
            CHECK(skillTable()[skill].category == category);
            CHECK(skillOf(player, category) == skill);
        }
    }
    for (const SkillCategory category : kCategories) {
        CHECK(skillOf(PlayerState{}, category) == kNone);
    }
}

// Criterion R2.
TEST_CASE("tables: every skill row has a cooldown and a timed effect has a duration") {
    REQUIRE_FALSE(skillTable().empty());
    for (std::size_t id = 0; id < skillTable().size(); ++id) {
        CAPTURE(id);
        const SkillRow &row = skillTable()[id];
        CHECK(row.cooldownTicks > 0);
        const bool isAtOnce =
            row.effect == SkillEffect::Impulse || row.effect == SkillEffect::Knockback ||
            row.effect == SkillEffect::Pull || row.effect == SkillEffect::Teleport;
        CHECK((isAtOnce ? row.durationTicks >= 0 : row.durationTicks > 0));
    }
}

// Criterion R3 (decision 116).
TEST_CASE("config: skillsOn is true by default and false in the neutral config") {
    CHECK(MatchConfig{}.skillsOn);
    CHECK_FALSE(neutralMatchConfig().skillsOn);
}

// Criterion A1a and night choice 5, and the worries "two buttons share one cooldown" and "a button
// uses the skill of another category".
TEST_CASE("buttons: each one uses its own skill and sets its own cooldown (table: 2 characters and "
          "each button alone and all at once)") {
    for (const std::uint8_t character : {bolt(), mast()}) {
        CAPTURE(character);
        for (const std::uint16_t held :
             {kButtonSkillMovement, kButtonSkillControl, kButtonSkillProtect, kAllSkillButtons}) {
            CAPTURE(held);
            SkillWorld round(skillConfig(character));
            advance(round.world, kUser, buttons(held));
            std::string expected;
            for (const SkillCategory category : kCategories) {
                const Skill skill{"", character, category};
                const bool isUsed = (held & skill.button()) != 0;
                if (isUsed) {
                    expected += (expected.empty() ? "" : " ") + useOf(skill);
                }
                CHECK(cooldownOf(round.world, skill) == (isUsed ? skill.row().cooldownTicks : 0));
            }
            CHECK(uses(round.world) == expected);
        }
    }
}

// Criterion A1b, and the worries "a held button uses the skill again when the cooldown ends" and
// "the cooldown ends one tick early or late". The players return to their places before each tick,
// so a second use would find its target.
TEST_CASE("press: a held button uses the skill once and the cooldown counts down to 0 (table: 6 "
          "skills)") {
    for (const Skill &skill : allSkills()) {
        CAPTURE(skill.name);
        const int cooldown = skill.row().cooldownTicks;
        SkillWorld round(skill);
        World &world = round.world;
        useSkill(world, skill); // tick T
        CHECK(cooldownOf(world, skill) == cooldown);
        BrokenTicks wrongCooldown;
        BrokenTicks usedAgain;
        for (int n = 1; n <= cooldown + 3; ++n) { // tick T + n
            stage(world);
            advance(world, kUser, buttons(skill.button()));
            wrongCooldown.add(n, cooldownOf(world, skill) != std::max(cooldown - n, 0));
            usedAgain.add(n, uses(world) != "");
        }
        CAPTURE(wrongCooldown.firstTick);
        CHECK(wrongCooldown.count == 0);
        CAPTURE(usedAgain.firstTick);
        CHECK(usedAgain.count == 0);
        // The button goes up for one tick.
        advance(world);
        stage(world);
        useSkill(world, skill);
    }
}

// Criterion A1b, and the worries "the cooldown ends one tick early or late" and "a press during the
// cooldown is remembered and fires later". A cooldown of 2 is the state after tick T +
// `cooldownTicks` - 2, as the case above shows.
TEST_CASE("press: a new press works when the cooldown is over and not one tick earlier (table: 3 "
          "presses of 6 skills)") {
    struct Row {
        std::string name;
        int from; // the button is held from tick T + cooldownTicks + `from` to `to`
        int to;
        int use; // the tick of the use, in the same count
    };
    constexpr int kNever = 100;
    const std::vector<Row> rows = {
        {"one tick early", -1, -1, kNever},
        {"one tick early and held", -1, 4, kNever},
        {"at the end of the cooldown", 0, 0, 0},
    };
    for (const Skill &skill : allSkills()) {
        CAPTURE(skill.name);
        for (const Row &row : rows) {
            CAPTURE(row.name);
            SkillWorld round(skill);
            World &world = round.world;
            editPlayer(world, kUser,
                       [&skill](PlayerState &player) { player.cooldowns[skill.index()] = 2; });
            for (int n = -1; n <= 4; ++n) {
                CAPTURE(n);
                stage(world);
                const bool isHeld = n >= row.from && n <= row.to;
                advance(world, kUser, isHeld ? buttons(skill.button()) : kNoCmd);
                CHECK(uses(world) == (n == row.use ? useOf(skill) : ""));
            }
        }
    }
}

// Criterion A1c, and the worries "a dead player uses a skill", "a skill works in Freeze or
// RoundEnd", "skillsOn false still sets a cooldown" and "a player with no character reads past the
// table". Each row but the first breaks one condition. A second world gets the same state and no
// button.
TEST_CASE("conditions: each one alone blocks all three buttons and nothing changes (table: 8 rows "
          "of 2 characters)") {
    struct Row {
        std::string name;
        void (*change)(WorldState &);
        bool skillsOn = true;
        bool isUsed = false;
    };
    const std::vector<Row> rows = {
        {"every condition holds", [](WorldState &) {}, true, true},
        {"a dead player", [](WorldState &state) { state.players[kUser].alive = false; }},
        {"Freeze", [](WorldState &state) { state.phase = MatchPhase::Freeze; }},
        {"RoundEnd", [](WorldState &state) { state.phase = MatchPhase::RoundEnd; }},
        {"MatchEnd", [](WorldState &state) { state.phase = MatchPhase::MatchEnd; }},
        {"skillsOn is false", [](WorldState &) {}, false},
        {"the cooldowns are not over",
         [](WorldState &state) { state.players[kUser].cooldowns.fill(2); }},
        {"no character", [](WorldState &state) { state.players[kUser].character = kNone; }},
    };
    for (const std::uint8_t character : {bolt(), mast()}) {
        CAPTURE(character);
        for (const Row &row : rows) {
            CAPTURE(row.name);
            MatchConfig config = skillConfig(character);
            config.skillsOn = row.skillsOn;
            config.freezeTicks = 10; // a restored Freeze and a restored RoundEnd last for one tick
            REQUIRE(config.roundEndTicks > 10);
            SkillWorld round(config);
            World &pressed = round.world;
            editState(pressed, row.change);
            const MatchPhase phase = pressed.state().phase;
            World idle = pressed;
            advance(pressed, kUser, buttons(kAllSkillButtons));
            advance(idle, kUser, kNoCmd);
            REQUIRE(pressed.state().phase == phase);
            CHECK((uses(pressed) != "") == row.isUsed);
            CHECK(sameButButtons(pressed.state(), idle.state()) == !row.isUsed);
        }
    }
}

// Criterion A1d, and the worries "a use with no target starts the cooldown" and "a use with no
// target emits SkillUse".
TEST_CASE("no target: the press does nothing and a later press with a target works (table: Shove "
          "and Mend)") {
    for (const Skill &skill : {shove(), mend()}) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        checkNoUse(world, skill, viewCmd(kAwayYaw, 0.0f));
        advance(world); // the button goes up
        useSkill(world, skill);
        CHECK(cooldownOf(world, skill) == skill.row().cooldownTicks);
    }
}

// Criterion A1e, and the worry "the aim uses the recoil". The view is level along +X. With the
// recoil it would miss the enemy and the teammate.
TEST_CASE("aim: a large recoil changes nothing of a use (table: 2 characters)") {
    for (const std::uint8_t character : {bolt(), mast()}) {
        CAPTURE(character);
        SkillWorld plain(skillConfig(character));
        SkillWorld kicked(skillConfig(character));
        editPlayer(kicked.world, kUser, [](PlayerState &player) {
            player.recoilOffset = {.pitch = 40.0f, .yaw = 60.0f};
        });
        advance(plain.world, kUser, buttons(kAllSkillButtons));
        advance(kicked.world, kUser, buttons(kAllSkillButtons));
        REQUIRE(shots::eventsOf(plain.world, EventType::SkillUse).size() == kCategories.size());
        CHECK(uses(kicked.world) == uses(plain.world));
        CHECK(playerOf(kicked.world, kUser).recoilOffset.yaw > 0.0f);
        editPlayer(kicked.world, kUser, [](PlayerState &player) { player.recoilOffset = {}; });
        CHECK(rounds::sameBytes(kicked.world.state(), plain.world.state()));
    }
}

// Criterion A1f, and the worries "a reload or a switch blocks the skill" and "a skill cancels the
// reload or the switch or the zoom". A second world gets the same state and no skill button.
TEST_CASE("weapon: a reload and a switch and a refire wait and a zoom neither block a skill nor "
          "change by it (table: 5 rows of 2 characters)") {
    struct Row {
        std::string name;
        void (*change)(PlayerState &);
        std::uint16_t held = 0;
        bool needsZoom = false;
    };
    const std::vector<Row> rows = {
        {"a reload",
         [](PlayerState &player) {
             player.magazine[1] = 1;
             player.reloadTimer = 20;
         }},
        {"a switch",
         [](PlayerState &player) {
             player.pendingSlot = kBaseSlot;
             player.switchTimer = 20;
         }},
        {"a refire wait", [](PlayerState &player) { player.refireTimer = 20; }},
        {"a zoom", [](PlayerState &player) { player.zoomed = true; }, kButtonZoom, true},
        {"a zoom-in", [](PlayerState &player) { player.zoomTimer = 10; }, kButtonZoom, true},
    };
    for (const std::uint8_t character : {bolt(), mast()}) {
        CAPTURE(character);
        for (const Row &row : rows) {
            if (row.needsZoom && character != mast()) {
                continue; // the scatter gun has no zoom
            }
            CAPTURE(row.name);
            SkillWorld round(skillConfig(character));
            World &pressed = round.world;
            loadout::takeInHand(pressed, kSignatureSlot, kUser);
            editPlayer(pressed, kUser, row.change);
            World idle = pressed;
            for (int n = 0; n <= 40; ++n) { // tick T + n
                CAPTURE(n);
                const std::uint16_t skillButtons = n == 0 ? kAllSkillButtons : std::uint16_t{0};
                advance(pressed, kUser,
                        buttons(static_cast<std::uint16_t>(row.held | skillButtons)));
                advance(idle, kUser, buttons(row.held));
                if (n == 0) {
                    CHECK(shots::eventsOf(pressed, EventType::SkillUse).size() ==
                          kCategories.size());
                }
                REQUIRE(weaponText(playerOf(pressed, kUser)) == weaponText(playerOf(idle, kUser)));
            }
        }
    }
}

// Criteria A1h and R10, night choice 4, and the worry "a skill works in Freeze or RoundEnd".
TEST_CASE("freeze: a button held through it uses the skill once on the first Playing tick (table: "
          "2 characters)") {
    for (const std::uint8_t character : {bolt(), mast()}) {
        CAPTURE(character);
        MatchConfig config = skillConfig(character);
        config.freezeTicks = rounds::kFreeze;
        const MapData map = arena();
        World world;
        loadWorld(world, map, config);
        stage(world);
        for (int n = 1; n <= rounds::kFreeze; ++n) {
            CAPTURE(n);
            advance(world, kUser, buttons(kAllSkillButtons));
            REQUIRE(world.state().phase == MatchPhase::Freeze);
            CHECK(uses(world) == "");
        }
        advance(world, kUser, buttons(kAllSkillButtons));
        REQUIRE(world.state().phase == MatchPhase::Playing);
        for (const SkillCategory category : kCategories) {
            const Skill skill{"", character, category};
            CHECK(cooldownOf(world, skill) == skill.row().cooldownTicks);
        }
        CHECK(shots::eventsOf(world, EventType::SkillUse).size() == kCategories.size());
        stage(world);
        advance(world, kUser, buttons(kAllSkillButtons));
        CHECK(uses(world) == "");
    }
}

// Criterion R1. The user moves, so a `pos` from after the move is wrong.
TEST_CASE("event: SkillUse has the user and the skill and the two points of its delivery (table: 6 "
          "skills)") {
    constexpr float kYaw = 3.0f;
    constexpr float kPitch = -5.0f;
    for (const Skill &skill : allSkills()) {
        CAPTURE(skill.name);
        SkillWorld round(skill);
        World &world = round.world;
        editPlayer(world, kUser, [](PlayerState &player) { player.velocity.y = 200.0f; });
        const glm::vec3 origin = playerOf(world, kUser).origin;
        const glm::vec3 eye = shots::eyeOf(world, kUser);
        const glm::vec3 end = along(eye, kYaw, kPitch, skill.row().range);
        glm::vec3 pos2 = origin; // Self and View
        if (skill.row().delivery == SkillDelivery::AimPoint) {
            pos2 = traceBox(round.map, eye, end, {}, {}).end;
        } else if (skill.row().delivery == SkillDelivery::AimAlly) {
            pos2 = playerOf(world, kTeammate).origin;
        } else if (skill.row().delivery == SkillDelivery::Cone) {
            pos2 = end;
        }
        useSkill(world, skill, viewCmd(kYaw, kPitch));
        REQUIRE(glm::distance(playerOf(world, kUser).origin, origin) > 1.0f);
        shots::checkEvent(shots::theEvent(world, EventType::SkillUse), {.type = EventType::SkillUse,
                                                                        .player = kUser,
                                                                        .param = skill.id(),
                                                                        .pos = origin,
                                                                        .pos2 = pos2});
    }
}

// Criterion R14.
TEST_CASE("solo: a skill that needs another player finds nobody and every other skill works "
          "(table: 6 skills)") {
    for (const Skill &skill : allSkills()) {
        CAPTURE(skill.name);
        MatchConfig config = skillConfig(skill.character);
        config.solo = true;
        const MapData map = arena();
        World world;
        shots::startPlaying(world, map, config);
        const SkillDelivery delivery = skill.row().delivery;
        if (delivery == SkillDelivery::Cone || delivery == SkillDelivery::AimAlly) {
            checkNoUse(world, skill);
        } else {
            useSkill(world, skill);
            CHECK(cooldownOf(world, skill) == skill.row().cooldownTicks);
        }
    }
}
