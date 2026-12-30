#include "sim/skill.h"

#include "sim/character.h"
#include "sim/limits.h"
#include "sim/trace.h"
#include "sim/view.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace p341 {

namespace {

// NOLINTBEGIN(readability-magic-numbers): each value has a name, the column that it fills

// The skill table of PLAN 14. Every value is [tune].
constexpr std::array kSkills{
    SkillRow{
        // Dash of Bolt.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::View,
        .effect = SkillEffect::Impulse,
        .cooldownTicks = 750,
        .durationTicks = 0,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 500.0f,
        .botTrigger = BotTrigger::Engage,
        .t1 = 200.0f,
        .t2 = 700.0f,
        .effectKind = EffectKind::Burst,
        .colour = {0.45f, 0.95f, 1.0f},
    },
    SkillRow{
        // Slow field of Bolt.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::SlowArea,
        .cooldownTicks = 3125,
        .durationTicks = 625,
        .range = 1024.0f,
        .radius = 160.0f,
        .angle = 0.0f,
        .amount = 0.5f,
        .botTrigger = BotTrigger::EnemyGroup,
        .t1 = 2.0f,
        .t2 = 300.0f,
        .effectKind = EffectKind::AreaVolume,
        .colour = {0.6f, 0.35f, 0.95f},
    },
    SkillRow{
        // Guard of Bolt.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::Self,
        .effect = SkillEffect::Shield,
        .cooldownTicks = 3125,
        .durationTicks = 750,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 35.0f,
        .botTrigger = BotTrigger::FightStart,
        .t1 = 600.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Tint,
        .colour = {1.0f, 0.85f, 0.25f},
    },
    SkillRow{
        // Float of Mast.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::Self,
        .effect = SkillEffect::GravityFactor,
        .cooldownTicks = 1000,
        .durationTicks = 375,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 0.4f,
        .botTrigger = BotTrigger::Engage,
        .t1 = 300.0f,
        .t2 = 1200.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.95f, 0.55f, 1.0f},
    },
    SkillRow{
        // Shove of Mast.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::Cone,
        .effect = SkillEffect::Knockback,
        .cooldownTicks = 2500,
        .durationTicks = 0,
        .range = 384.0f,
        .radius = 0.0f,
        .angle = 30.0f,
        .amount = 500.0f,
        .botTrigger = BotTrigger::CoverRetreat,
        .t1 = 60.0f,
        .t2 = 350.0f,
        .effectKind = EffectKind::Burst,
        .colour = {1.0f, 0.3f, 0.4f},
    },
    SkillRow{
        // Mend of Mast.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AimAlly,
        .effect = SkillEffect::HealOverTime,
        .cooldownTicks = 3125,
        .durationTicks = 480,
        .range = 768.0f,
        .radius = 0.0f,
        .angle = 15.0f,
        .amount = 40.0f,
        .botTrigger = BotTrigger::AllyLow,
        .t1 = 60.0f,
        .t2 = 768.0f,
        .effectKind = EffectKind::Beam,
        .colour = {0.35f, 1.0f, 0.4f},
    },
};

// NOLINTEND(readability-magic-numbers): the end of the table

// Knockback pushes toward the origin of the enemy raised by this much (PLAN 14).
constexpr glm::vec3 kKnockbackRaise{0.0f, 0.0f, 24.0f};

constexpr glm::vec3 kUp{0.0f, 0.0f, 1.0f};

struct SkillButton {
    uint16_t button;
    SkillCategory category;
};

// In the order in which several skills of one tick apply.
constexpr std::array kSkillButtons{
    SkillButton{.button = kButtonSkillMovement, .category = SkillCategory::Movement},
    SkillButton{.button = kButtonSkillControl, .category = SkillCategory::Control},
    SkillButton{.button = kButtonSkillProtect, .category = SkillCategory::Protect},
};

// --- Deliveries ----------------------------------------------------------------------------------

// The eye of the user and the view of its command, without the recoil.
struct Aim {
    glm::vec3 eye{0.0f};
    glm::vec3 forward{0.0f};
};

// What a delivery found.
struct SkillTarget {
    glm::vec3 point{0.0f};                   // `pos2` of the event, and the centre of an area
    std::array<bool, kMaxPlayers> players{}; // the players that the effect applies to
};

// A box of size zero is a ray against the map only.
Trace traceRay(const MapData &map, glm::vec3 from, glm::vec3 to) {
    return traceBox(map, from, to, glm::vec3(0.0f), glm::vec3(0.0f));
}

// Degrees between the view and the way to `point`. 0 for a point on the eye.
float angleTo(const Aim &aim, glm::vec3 point) {
    const glm::vec3 way = point - aim.eye;
    return glm::degrees(
        std::atan2(glm::length(glm::cross(aim.forward, way)), glm::dot(aim.forward, way)));
}

// True when `player` lives within the range and the angle of the row and the user sees its origin.
bool isInReach(const MapData &map, const SkillRow &row, const Aim &aim, const PlayerState &player) {
    return player.active && player.alive && glm::distance(aim.eye, player.origin) <= row.range &&
           angleTo(aim, player.origin) <= row.angle &&
           traceRay(map, aim.eye, player.origin).fraction == 1.0f;
}

std::optional<SkillTarget> findAlly(const MapData &map, const SkillRow &row, const Aim &aim,
                                    int slot, const WorldState &state) {
    int found = -1;
    float smallest = 0.0f;
    for (int other = 0; other < kMaxPlayers; ++other) {
        const PlayerState &player = state.players[static_cast<std::size_t>(other)];
        if (other == slot || teamOf(other) != teamOf(slot) || !isInReach(map, row, aim, player)) {
            continue;
        }
        const float angle = angleTo(aim, player.origin);
        if (found < 0 || angle < smallest) { // at equal angles the lower slot stays
            found = other;
            smallest = angle;
        }
    }
    if (found < 0) {
        return std::nullopt;
    }
    const auto index = static_cast<std::size_t>(found);
    SkillTarget target{.point = state.players[index].origin};
    target.players[index] = true;
    return target;
}

std::optional<SkillTarget> findEnemies(const MapData &map, const SkillRow &row, const Aim &aim,
                                       int slot, const WorldState &state) {
    SkillTarget target{.point = aim.eye + (aim.forward * row.range)};
    bool isFound = false;
    for (int other = 0; other < kMaxPlayers; ++other) {
        const auto index = static_cast<std::size_t>(other);
        if (teamOf(other) != teamOf(slot) && isInReach(map, row, aim, state.players[index])) {
            target.players[index] = true;
            isFound = true;
        }
    }
    return isFound ? std::optional(target) : std::nullopt;
}

// Where the skill goes, or nothing when its delivery finds no target (PLAN 14).
std::optional<SkillTarget> findTarget(const MapData &map, const SkillRow &row, const Aim &aim,
                                      int slot, const WorldState &state) {
    const auto index = static_cast<std::size_t>(slot);
    switch (row.delivery) {
    case SkillDelivery::Self:
    case SkillDelivery::View: {
        SkillTarget target{.point = state.players[index].origin};
        target.players[index] = true;
        return target;
    }
    case SkillDelivery::AimPoint:
        return SkillTarget{
            .point = traceRay(map, aim.eye, aim.eye + (aim.forward * row.range)).end,
        };
    case SkillDelivery::AimAlly:
        return findAlly(map, row, aim, slot, state);
    case SkillDelivery::Cone:
        return findEnemies(map, row, aim, slot, state);
    }
    return std::nullopt; // no other value exists
}

// --- Effects -------------------------------------------------------------------------------------

void knockBack(const SkillRow &row, glm::vec3 from, PlayerState &player) {
    const glm::vec3 way = player.origin + kKnockbackRaise - from;
    const float length = glm::length(way);
    player.velocity += (length > 0.0f ? way / length : kUp) * row.amount;
}

// Puts an area into the first free place. Returns false when every place is in use.
bool placeArea(const Area &area, WorldState &state) {
    for (Area &place : state.areas) {
        if (place.ticksLeft == 0) {
            place = area;
            return true;
        }
    }
    return false;
}

// Applies the effect of `skill` to one player that the delivery found.
void applyToPlayer(uint8_t skill, const Aim &aim, glm::vec3 userOrigin, PlayerState &player) {
    const SkillRow &row = kSkills[skill];
    switch (row.effect) {
    case SkillEffect::Impulse:
        player.velocity += aim.forward * row.amount;
        break;
    case SkillEffect::Knockback:
        knockBack(row, userOrigin, player);
        break;
    case SkillEffect::GravityFactor:
        player.gravityEffect = {.ticksLeft = row.durationTicks, .skill = skill};
        break;
    case SkillEffect::Shield:
        player.shield = std::min(player.shield + static_cast<int32_t>(row.amount), kShieldCap);
        player.shieldEffect = {.ticksLeft = row.durationTicks, .skill = skill};
        break;
    case SkillEffect::HealOverTime:
        player.healEffect = {.ticksLeft = row.durationTicks, .skill = skill};
        break;
    case SkillEffect::SlowArea: // it acts on the players through `slowFactor`
        break;
    }
}

// --- Timers --------------------------------------------------------------------------------------

// Counts a running effect down by one tick. Returns true on the tick on which it ends.
bool countDown(TimedEffect &effect) {
    if (effect.ticksLeft == 0) {
        return false;
    }
    --effect.ticksLeft;
    if (effect.ticksLeft > 0) {
        return false;
    }
    effect = {};
    return true;
}

// One tick of a running heal. After k ticks it has given k x `amount` / `durationTicks` points,
// rounded down. A point at full health is lost.
void advanceHeal(PlayerState &player) {
    if (player.healEffect.ticksLeft == 0) {
        return;
    }
    const SkillRow &row = kSkills[player.healEffect.skill];
    const auto points = static_cast<int32_t>(row.amount);
    const int32_t before = row.durationTicks - player.healEffect.ticksLeft;
    const int32_t gain =
        ((before + 1) * points / row.durationTicks) - (before * points / row.durationTicks);
    player.health = std::min(player.health + gain, kFullHealth);
    countDown(player.healEffect);
}

// --- Use -----------------------------------------------------------------------------------------

// Uses the skill of the player of `slot`. Without a target, or without a free place for its area,
// it does nothing.
void useSkill(const MapData &map, uint8_t skill, const Aim &aim, int slot, WorldState &state,
              EventList &events) {
    const SkillRow &row = kSkills[skill];
    const std::optional<SkillTarget> target = findTarget(map, row, aim, slot, state);
    if (!target) {
        return;
    }
    const Area area{
        .origin = target->point,
        .ticksLeft = row.durationTicks,
        .owner = static_cast<uint8_t>(slot),
        .skill = skill,
    };
    if (row.effect == SkillEffect::SlowArea && !placeArea(area, state)) {
        return;
    }
    PlayerState &user = state.players[static_cast<std::size_t>(slot)];
    for (std::size_t other = 0; other < state.players.size(); ++other) {
        if (target->players[other]) {
            applyToPlayer(skill, aim, user.origin, state.players[other]);
        }
    }
    user.cooldowns[static_cast<std::size_t>(row.category)] = row.cooldownTicks;
    events.push({
        .type = EventType::SkillUse,
        .player = static_cast<uint8_t>(slot),
        .param = skill,
        .pos = user.origin,
        .pos2 = target->point,
    });
}

} // namespace

std::span<const SkillRow> skillTable() { return kSkills; }

uint8_t skillOf(const PlayerState &player, SkillCategory category) {
    const std::span<const CharacterRow> characters = characterTable();
    if (player.character >= characters.size()) {
        return kNone;
    }
    const CharacterRow &row = characters[player.character];
    switch (category) {
    case SkillCategory::Movement:
        return row.movementSkill;
    case SkillCategory::Control:
        return row.controlSkill;
    case SkillCategory::Protect:
        return row.protectSkill;
    }
    return kNone; // no other value exists
}

float gravityFactor(const PlayerState &player) {
    return player.gravityEffect.ticksLeft > 0 ? kSkills[player.gravityEffect.skill].amount : 1.0f;
}

float slowFactor(const WorldState &state, int slot) {
    const glm::vec3 origin = state.players[static_cast<std::size_t>(slot)].origin;
    float factor = 1.0f;
    for (const Area &area : state.areas) {
        if (area.ticksLeft > 0 && teamOf(area.owner) != teamOf(slot) &&
            glm::distance(area.origin, origin) <= kSkills[area.skill].radius) {
            factor = std::min(factor, kSkills[area.skill].amount);
        }
    }
    return factor;
}

void endEffects(PlayerState &player) {
    player.gravityEffect = {};
    player.shieldEffect = {};
    player.healEffect = {};
}

void advanceSkills(WorldState &state) {
    for (PlayerState &player : state.players) {
        if (!player.active || !player.alive) {
            continue;
        }
        for (int32_t &cooldown : player.cooldowns) {
            cooldown = std::max(cooldown - 1, 0);
        }
        countDown(player.gravityEffect);
        if (countDown(player.shieldEffect)) {
            player.shield = 0;
        }
        if (state.phase == MatchPhase::RoundEnd) {
            player.healEffect = {};
        }
        advanceHeal(player);
    }
    for (Area &area : state.areas) {
        if (area.ticksLeft > 0) {
            --area.ticksLeft;
        }
        if (area.ticksLeft == 0) {
            area = {};
        }
    }
}

void useSkills(const MapData &map, const MatchConfig &config, const UserCmd &cmd, int slot,
               WorldState &state, EventList &events) {
    const PlayerState &user = state.players[static_cast<std::size_t>(slot)];
    const unsigned fresh =
        static_cast<unsigned>(cmd.buttons) & ~static_cast<unsigned>(user.lastButtons);
    if (state.phase != MatchPhase::Playing || !config.skillsOn) {
        return;
    }
    const Aim aim{
        .eye = user.origin + glm::vec3(0.0f, 0.0f, eyeHeight(user.crouched)),
        .forward = viewForward(cmd.yaw, cmd.pitch),
    };
    for (const auto &[button, category] : kSkillButtons) {
        const uint8_t skill = skillOf(user, category);
        if ((fresh & button) != 0 && skill != kNone &&
            user.cooldowns[static_cast<std::size_t>(category)] == 0) {
            useSkill(map, skill, aim, slot, state, events);
        }
    }
}

} // namespace p341
