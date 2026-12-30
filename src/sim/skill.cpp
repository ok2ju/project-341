#include "sim/skill.h"

#include "sim/character.h"
#include "sim/limits.h"
#include "sim/move.h"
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
        .triggerTicks = 0,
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
        .triggerTicks = 0,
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
        .triggerTicks = 0,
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
        .triggerTicks = 0,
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
        .triggerTicks = 0,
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
        .triggerTicks = 0,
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
    SkillRow{
        // Tether of Kite.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::Tether,
        .cooldownTicks = 1000,
        .durationTicks = 125,
        .triggerTicks = 0,
        .range = 800.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 700.0f,
        .botTrigger = BotTrigger::Traverse,
        .t1 = 800.0f,
        .t2 = 300.0f,
        .effectKind = EffectKind::Beam,
        .colour = {0.25f, 0.9f, 0.75f},
    },
    SkillRow{
        // Smoke of Kite.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::VisionCloud,
        .cooldownTicks = 3125,
        .durationTicks = 750,
        .triggerTicks = 0,
        .range = 1024.0f,
        .radius = 160.0f,
        .angle = 0.0f,
        .amount = 0.0f,
        .botTrigger = BotTrigger::CoverRetreat,
        .t1 = 60.0f,
        .t2 = 900.0f,
        .effectKind = EffectKind::AreaVolume,
        .colour = {0.4f, 0.42f, 0.46f},
    },
    SkillRow{
        // Brace of Kite.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::Self,
        .effect = SkillEffect::DamageReduction,
        .cooldownTicks = 3125,
        .durationTicks = 625,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 0.25f,
        .botTrigger = BotTrigger::FightStart,
        .t1 = 1200.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.8f, 0.8f, 0.85f},
    },
    SkillRow{
        // Lift of Wren.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::Up,
        .effect = SkillEffect::Impulse,
        .cooldownTicks = 875,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 450.0f,
        .botTrigger = BotTrigger::Traverse,
        .t1 = 800.0f,
        .t2 = 400.0f,
        .effectKind = EffectKind::Burst,
        .colour = {0.75f, 1.0f, 0.95f},
    },
    SkillRow{
        // Blast of Wren.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AroundSelf,
        .effect = SkillEffect::Knockback,
        .cooldownTicks = 2500,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 256.0f,
        .angle = 0.0f,
        .amount = 500.0f,
        .botTrigger = BotTrigger::CoverRetreat,
        .t1 = 60.0f,
        .t2 = 240.0f,
        .effectKind = EffectKind::Burst,
        .colour = {1.0f, 0.45f, 0.6f},
    },
    SkillRow{
        // Cover of Wren.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AimAlly,
        .effect = SkillEffect::Shield,
        .cooldownTicks = 2500,
        .durationTicks = 750,
        .triggerTicks = 0,
        .range = 768.0f,
        .radius = 0.0f,
        .angle = 15.0f,
        .amount = 30.0f,
        .botTrigger = BotTrigger::AllyInFight,
        .t1 = 768.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Beam,
        .colour = {1.0f, 0.95f, 0.55f},
    },
    SkillRow{
        // Sprint of Flint.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::Self,
        .effect = SkillEffect::SpeedFactor,
        .cooldownTicks = 1000,
        .durationTicks = 375,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 1.4f,
        .botTrigger = BotTrigger::Traverse,
        .t1 = 800.0f,
        .t2 = 400.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.95f, 1.0f, 0.3f},
    },
    SkillRow{
        // Drag of Flint.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::Pull,
        .cooldownTicks = 3125,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 1024.0f,
        .radius = 240.0f,
        .angle = 0.0f,
        .amount = 600.0f,
        .botTrigger = BotTrigger::EnemyGroup,
        .t1 = 2.0f,
        .t2 = 240.0f,
        .effectKind = EffectKind::Beam,
        .colour = {0.8f, 0.2f, 0.75f},
    },
    SkillRow{
        // Rally of Flint.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AroundSelf,
        .effect = SkillEffect::HealOverTime,
        .cooldownTicks = 3750,
        .durationTicks = 360,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 320.0f,
        .angle = 0.0f,
        .amount = 30.0f,
        .botTrigger = BotTrigger::AllyLow,
        .t1 = 60.0f,
        .t2 = 290.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.5f, 1.0f, 0.65f},
    },
    SkillRow{
        // Hop of Moss.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::Back,
        .effect = SkillEffect::Impulse,
        .cooldownTicks = 750,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 500.0f,
        .botTrigger = BotTrigger::Escape,
        .t1 = 50.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Burst,
        .colour = {0.6f, 0.9f, 0.4f},
    },
    SkillRow{
        // Snare of Moss.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::SlowTrigger,
        .cooldownTicks = 3125,
        .durationTicks = 2500,
        .triggerTicks = 250,
        .range = 768.0f,
        .radius = 128.0f,
        .angle = 0.0f,
        .amount = 0.5f,
        .botTrigger = BotTrigger::ZoneDeny,
        .t1 = 768.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::AreaVolume,
        .colour = {0.45f, 0.55f, 0.2f},
    },
    SkillRow{
        // Canopy of Moss.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::Shield,
        .cooldownTicks = 3125,
        .durationTicks = 750,
        .triggerTicks = 0,
        .range = 768.0f,
        .radius = 200.0f,
        .angle = 0.0f,
        .amount = 25.0f,
        .botTrigger = BotTrigger::AllyInFight,
        .t1 = 700.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.95f, 0.9f, 0.75f},
    },
    SkillRow{
        // Blink of Pike.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::Teleport,
        .cooldownTicks = 1000,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 384.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 0.0f,
        .botTrigger = BotTrigger::Escape,
        .t1 = 50.0f,
        .t2 = 320.0f,
        .effectKind = EffectKind::Beam,
        .colour = {0.3f, 0.5f, 1.0f},
    },
    SkillRow{
        // Tar of Pike.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::Line,
        .effect = SkillEffect::SlowArea,
        .cooldownTicks = 3125,
        .durationTicks = 625,
        .triggerTicks = 0,
        .range = 640.0f,
        .radius = 96.0f,
        .angle = 0.0f,
        .amount = 0.6f,
        .botTrigger = BotTrigger::ZoneDeny,
        .t1 = 600.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::AreaVolume,
        .colour = {0.7f, 0.5f, 0.15f},
    },
    SkillRow{
        // Patch of Pike.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::Self,
        .effect = SkillEffect::HealOverTime,
        .cooldownTicks = 3125,
        .durationTicks = 480,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 40.0f,
        .botTrigger = BotTrigger::SelfLow,
        .t1 = 60.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.55f, 0.95f, 0.2f},
    },
    SkillRow{
        // Slip of Dune.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::Move,
        .effect = SkillEffect::Impulse,
        .cooldownTicks = 750,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 500.0f,
        .botTrigger = BotTrigger::Engage,
        .t1 = 200.0f,
        .t2 = 700.0f,
        .effectKind = EffectKind::Burst,
        .colour = {1.0f, 0.7f, 0.35f},
    },
    SkillRow{
        // Shroud of Dune.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AroundSelf,
        .effect = SkillEffect::VisionCloud,
        .cooldownTicks = 3125,
        .durationTicks = 500,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 160.0f,
        .angle = 0.0f,
        .amount = 0.0f,
        .botTrigger = BotTrigger::CoverRetreat,
        .t1 = 60.0f,
        .t2 = 900.0f,
        .effectKind = EffectKind::AreaVolume,
        .colour = {0.5f, 0.42f, 0.33f},
    },
    SkillRow{
        // Plate of Dune.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AimAlly,
        .effect = SkillEffect::DamageReduction,
        .cooldownTicks = 2500,
        .durationTicks = 500,
        .triggerTicks = 0,
        .range = 768.0f,
        .radius = 0.0f,
        .angle = 15.0f,
        .amount = 0.25f,
        .botTrigger = BotTrigger::AllyInFight,
        .t1 = 768.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Beam,
        .colour = {0.45f, 0.6f, 0.85f},
    },
    SkillRow{
        // Drift of Rook.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::Self,
        .effect = SkillEffect::AirFactor,
        .cooldownTicks = 1000,
        .durationTicks = 250,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 3.0f,
        .botTrigger = BotTrigger::Traverse,
        .t1 = 800.0f,
        .t2 = 400.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.6f, 0.85f, 1.0f},
    },
    SkillRow{
        // Reel of Rook.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::Cone,
        .effect = SkillEffect::Pull,
        .cooldownTicks = 3125,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 512.0f,
        .radius = 0.0f,
        .angle = 30.0f,
        .amount = 600.0f,
        .botTrigger = BotTrigger::EnemyGroup,
        .t1 = 2.0f,
        .t2 = 200.0f,
        .effectKind = EffectKind::Burst,
        .colour = {0.75f, 0.1f, 0.3f},
    },
    SkillRow{
        // Bulwark of Rook.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AroundSelf,
        .effect = SkillEffect::DamageReduction,
        .cooldownTicks = 3125,
        .durationTicks = 625,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 320.0f,
        .angle = 0.0f,
        .amount = 0.125f,
        .botTrigger = BotTrigger::FightStart,
        .t1 = 900.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.85f, 0.7f, 0.55f},
    },
    SkillRow{
        // Cord of Vale.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::AimAlly,
        .effect = SkillEffect::Tether,
        .cooldownTicks = 1000,
        .durationTicks = 150,
        .triggerTicks = 0,
        .range = 768.0f,
        .radius = 0.0f,
        .angle = 15.0f,
        .amount = 700.0f,
        .botTrigger = BotTrigger::Escape,
        .t1 = 50.0f,
        .t2 = 200.0f,
        .effectKind = EffectKind::Beam,
        .colour = {0.3f, 0.85f, 0.55f},
    },
    SkillRow{
        // Surge of Vale.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::Knockback,
        .cooldownTicks = 2500,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 768.0f,
        .radius = 200.0f,
        .angle = 0.0f,
        .amount = 500.0f,
        .botTrigger = BotTrigger::ZoneDeny,
        .t1 = 700.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Beam,
        .colour = {1.0f, 0.4f, 0.25f},
    },
    SkillRow{
        // Spring of Vale.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::HealOverTime,
        .cooldownTicks = 3125,
        .durationTicks = 360,
        .triggerTicks = 0,
        .range = 768.0f,
        .radius = 160.0f,
        .angle = 0.0f,
        .amount = 30.0f,
        .botTrigger = BotTrigger::AllyLow,
        .t1 = 60.0f,
        .t2 = 700.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.4f, 1.0f, 0.8f},
    },
    SkillRow{
        // Flicker of Ember.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::Back,
        .effect = SkillEffect::Teleport,
        .cooldownTicks = 875,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 320.0f,
        .radius = 0.0f,
        .angle = 0.0f,
        .amount = 0.0f,
        .botTrigger = BotTrigger::Escape,
        .t1 = 50.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Beam,
        .colour = {1.0f, 0.6f, 0.2f},
    },
    SkillRow{
        // Kicker of Ember.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::KnockbackTrigger,
        .cooldownTicks = 3125,
        .durationTicks = 2500,
        .triggerTicks = 0,
        .range = 768.0f,
        .radius = 128.0f,
        .angle = 0.0f,
        .amount = 500.0f,
        .botTrigger = BotTrigger::ZoneDeny,
        .t1 = 768.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::AreaVolume,
        .colour = {0.9f, 0.35f, 0.1f},
    },
    SkillRow{
        // Screen of Ember.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AimPoint,
        .effect = SkillEffect::DamageReduction,
        .cooldownTicks = 3125,
        .durationTicks = 375,
        .triggerTicks = 0,
        .range = 768.0f,
        .radius = 160.0f,
        .angle = 0.0f,
        .amount = 0.25f,
        .botTrigger = BotTrigger::AllyInFight,
        .t1 = 700.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Tint,
        .colour = {0.75f, 0.8f, 0.7f},
    },
    SkillRow{
        // Relay of Quill.
        .category = SkillCategory::Movement,
        .delivery = SkillDelivery::AimAlly,
        .effect = SkillEffect::Teleport,
        .cooldownTicks = 1000,
        .durationTicks = 0,
        .triggerTicks = 0,
        .range = 1024.0f,
        .radius = 0.0f,
        .angle = 15.0f,
        .amount = 0.0f,
        .botTrigger = BotTrigger::Traverse,
        .t1 = 800.0f,
        .t2 = 300.0f,
        .effectKind = EffectKind::Beam,
        .colour = {0.75f, 0.45f, 1.0f},
    },
    SkillRow{
        // Mire of Quill.
        .category = SkillCategory::Control,
        .delivery = SkillDelivery::AroundSelf,
        .effect = SkillEffect::SlowArea,
        .cooldownTicks = 3125,
        .durationTicks = 500,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 224.0f,
        .angle = 0.0f,
        .amount = 0.5f,
        .botTrigger = BotTrigger::CoverRetreat,
        .t1 = 60.0f,
        .t2 = 220.0f,
        .effectKind = EffectKind::AreaVolume,
        .colour = {0.35f, 0.3f, 0.7f},
    },
    SkillRow{
        // Ward of Quill.
        .category = SkillCategory::Protect,
        .delivery = SkillDelivery::AroundSelf,
        .effect = SkillEffect::Shield,
        .cooldownTicks = 3125,
        .durationTicks = 750,
        .triggerTicks = 0,
        .range = 0.0f,
        .radius = 320.0f,
        .angle = 0.0f,
        .amount = 25.0f,
        .botTrigger = BotTrigger::FightStart,
        .t1 = 900.0f,
        .t2 = 0.0f,
        .effectKind = EffectKind::Tint,
        .colour = {1.0f, 0.9f, 0.4f},
    },
};

// NOLINTEND(readability-magic-numbers): the end of the table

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

// The eye of the user, and the view and the keys of its command, without the recoil.
struct Aim {
    glm::vec3 eye{0.0f};
    glm::vec3 forward{0.0f};
    glm::vec3 flatForward{0.0f}; // of the yaw alone
    glm::vec3 wish{0.0f};        // of the movement keys, or `flatForward` with no key
};

// What a delivery found.
struct SkillTarget {
    // `pos2` of the event but for a teleport, the centre of a sphere and the far end of a strip.
    glm::vec3 point{0.0f};
    glm::vec3 direction{0.0f};               // of an impulse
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
bool isInReach(const MapData &map, const SkillRow &row, const Aim &aim, const PlayerState &player,
               const WorldState &state) {
    return player.active && player.alive && glm::distance(aim.eye, player.origin) <= row.range &&
           angleTo(aim, player.origin) <= row.angle &&
           traceRay(map, aim.eye, player.origin).fraction == 1.0f &&
           !isCloudBetween(state, aim.eye, player.origin);
}

// The user alone, with the point and the direction of its effect.
SkillTarget userTarget(int slot, glm::vec3 point, glm::vec3 direction = glm::vec3(0.0f)) {
    SkillTarget target{.point = point, .direction = direction};
    target.players[static_cast<std::size_t>(slot)] = true;
    return target;
}

// The teammate nearest to the view. For a Movement skill it is only the point where the user goes.
std::optional<SkillTarget> findAlly(const MapData &map, const SkillRow &row, const Aim &aim,
                                    int slot, const WorldState &state) {
    int found = -1;
    float smallest = 0.0f;
    for (int other = 0; other < kMaxPlayers; ++other) {
        const PlayerState &player = state.players[static_cast<std::size_t>(other)];
        if (other == slot || teamOf(other) != teamOf(slot) ||
            !isInReach(map, row, aim, player, state)) {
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
    if (row.category == SkillCategory::Movement) {
        return userTarget(slot, state.players[index].origin);
    }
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
        if (teamOf(other) != teamOf(slot) &&
            isInReach(map, row, aim, state.players[index], state)) {
            target.players[index] = true;
            isFound = true;
        }
    }
    return isFound ? std::optional(target) : std::nullopt;
}

// A trigger waits for the first enemy inside, acts on every enemy inside and ends.
bool isTrigger(SkillEffect effect) {
    return effect == SkillEffect::SlowTrigger || effect == SkillEffect::KnockbackTrigger;
}

// The area effects lie in `WorldState::areas` and find their players there on each tick.
bool isLastingArea(SkillEffect effect) {
    return effect == SkillEffect::SlowArea || effect == SkillEffect::VisionCloud ||
           isTrigger(effect);
}

// True when `point` is in the area. The delivery of the row says whether it is a strip.
bool isInside(const Area &area, glm::vec3 point) {
    const SkillRow &row = kSkills[area.skill];
    if (row.delivery != SkillDelivery::Line) {
        return glm::distance(area.origin, point) <= row.radius;
    }
    const float length = glm::length(area.way);
    if (length == 0.0f) {
        return false;
    }
    const glm::vec3 forward = area.way / length;
    const glm::vec3 offset = point - area.origin;
    const float along = glm::dot(offset, forward);
    const float side = (offset.x * forward.y) - (offset.y * forward.x);
    return along >= 0.0f && along <= length && std::abs(side) <= row.radius &&
           std::abs(offset.z) <= row.radius;
}

// The players that a sphere around `point` reaches at once: the living enemies for a Control skill,
// else the living players of the own team, the user included. Walls do not matter.
std::optional<SkillTarget> findInSphere(const SkillRow &row, glm::vec3 point, int slot,
                                        const WorldState &state) {
    SkillTarget target{.point = point};
    const bool wantsEnemies = row.category == SkillCategory::Control;
    bool isFound = false;
    for (int other = 0; other < kMaxPlayers; ++other) {
        const auto index = static_cast<std::size_t>(other);
        const PlayerState &player = state.players[index];
        if (player.active && player.alive && (teamOf(other) != teamOf(slot)) == wantsEnemies &&
            glm::distance(player.origin, point) <= row.radius) {
            target.players[index] = true;
            isFound = true;
        }
    }
    return isFound ? std::optional(target) : std::nullopt;
}

// A sphere, or the user of a Movement skill, which goes to the point itself. A lasting area reaches
// nobody at once.
std::optional<SkillTarget> findAtPoint(const SkillRow &row, glm::vec3 point, int slot,
                                       const WorldState &state) {
    if (isLastingArea(row.effect)) {
        return SkillTarget{.point = point};
    }
    if (row.category == SkillCategory::Movement) {
        return userTarget(slot, point);
    }
    return findInSphere(row, point, slot, state);
}

// Where the skill goes, or nothing when its delivery finds no target (PLAN 14).
std::optional<SkillTarget> findTarget(const MapData &map, const SkillRow &row, const Aim &aim,
                                      int slot, const WorldState &state) {
    const glm::vec3 origin = state.players[static_cast<std::size_t>(slot)].origin;
    switch (row.delivery) {
    case SkillDelivery::Self:
    case SkillDelivery::View:
        return userTarget(slot, origin, aim.forward);
    case SkillDelivery::Up:
        return userTarget(slot, origin, kUp);
    case SkillDelivery::Move:
        return userTarget(slot, origin, aim.wish);
    case SkillDelivery::Back: // an impulse has no range, so its point is the origin
        return userTarget(slot, origin - (aim.flatForward * row.range), -aim.flatForward);
    case SkillDelivery::AimPoint:
        return findAtPoint(row, traceRay(map, aim.eye, aim.eye + (aim.forward * row.range)).end,
                           slot, state);
    case SkillDelivery::AroundSelf:
        return findAtPoint(row, origin, slot, state);
    case SkillDelivery::Line:
        return findAtPoint(row, traceRay(map, origin, origin + (aim.flatForward * row.range)).end,
                           slot, state);
    case SkillDelivery::AimAlly:
        return findAlly(map, row, aim, slot, state);
    case SkillDelivery::Cone:
        return findEnemies(map, row, aim, slot, state);
    }
    return std::nullopt; // no other value exists
}

// --- Effects -------------------------------------------------------------------------------------

// Pushes the player away from `from`, and straight up when no direction is left.
void knockBack(const SkillRow &row, glm::vec3 from, PlayerState &player) {
    const glm::vec3 way = player.origin + (kUp * kPushHeight) - from;
    const float length = glm::length(way);
    player.velocity += (length > 0.0f ? way / length : kUp) * row.amount;
}

// Pulls the player toward `to`. Nothing happens when no direction is left.
void pull(const SkillRow &row, glm::vec3 to, PlayerState &player) {
    const glm::vec3 way = to - (player.origin + (kUp * kPushHeight));
    const float length = glm::length(way);
    if (length > 0.0f) {
        player.velocity += (way / length) * row.amount;
    }
}

// While a reduction runs, a weaker one changes nothing, and neither does an equal one that would
// end before it.
void startReduction(uint8_t skill, PlayerState &player) {
    TimedEffect &running = player.reductionEffect;
    const SkillRow &row = kSkills[skill];
    if (running.ticksLeft > 0) {
        const float amount = kSkills[running.skill].amount;
        if (amount > row.amount ||
            (amount == row.amount && running.ticksLeft > row.durationTicks)) {
            return;
        }
    }
    running = {.ticksLeft = row.durationTicks, .skill = skill};
}

// Moves the player of `slot` to `goal`, or as far as the map and the other players let its box go:
// up by a step, straight to the goal, and down by as much as it went up. The step takes it over a
// ramp and over the rounding of a flat floor. The velocity stays.
void teleport(const MapData &map, float stepHeight, glm::vec3 goal, int slot, WorldState &state) {
    PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    const auto move = [&](glm::vec3 from, glm::vec3 to) {
        return traceMove(map, state, slot, from, to, kPlayerMins, playerMaxs(player.crouched))
            .trace.end;
    };
    const glm::vec3 raised = move(player.origin, player.origin + (kUp * stepHeight));
    const glm::vec3 rise = raised - player.origin;
    const glm::vec3 end = move(raised, goal + rise);
    player.origin = move(end, end - rise);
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

// Applies the effect of `skill` to one player that the delivery found. A push or a pull runs from
// or to `centre`.
void applyToPlayer(uint8_t skill, const SkillTarget &target, glm::vec3 centre,
                   PlayerState &player) {
    const SkillRow &row = kSkills[skill];
    switch (row.effect) {
    case SkillEffect::Impulse:
        player.velocity += target.direction * row.amount;
        break;
    case SkillEffect::Knockback:
        knockBack(row, centre, player);
        break;
    case SkillEffect::Pull:
        pull(row, centre, player);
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
    case SkillEffect::Tether:
        player.tetherEffect = {.ticksLeft = row.durationTicks, .skill = skill};
        player.tetherPoint = target.point;
        break;
    case SkillEffect::SpeedFactor:
        player.speedEffect = {.ticksLeft = row.durationTicks, .skill = skill};
        break;
    case SkillEffect::DamageReduction:
        startReduction(skill, player);
        break;
    case SkillEffect::AirFactor:
        player.airEffect = {.ticksLeft = row.durationTicks, .skill = skill};
        break;
    case SkillEffect::SlowArea: // the area acts, and it finds its players itself
    case SkillEffect::VisionCloud:
    case SkillEffect::SlowTrigger:
    case SkillEffect::KnockbackTrigger:
    case SkillEffect::Teleport: // `useSkill` moves the user, because this needs the map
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

// Every living enemy of the owner inside a waiting trigger gets its slow or its push, and the
// trigger ends.
void fireTrigger(Area &area, WorldState &state) {
    const SkillRow &row = kSkills[area.skill];
    bool hasFired = false;
    for (int slot = 0; slot < kMaxPlayers; ++slot) {
        PlayerState &player = state.players[static_cast<std::size_t>(slot)];
        if (player.active && player.alive && teamOf(slot) != teamOf(area.owner) &&
            isInside(area, player.origin)) {
            if (row.effect == SkillEffect::KnockbackTrigger) {
                knockBack(row, area.origin, player);
            } else {
                player.slowEffect = {.ticksLeft = row.triggerTicks, .skill = area.skill};
            }
            hasFired = true;
        }
    }
    if (hasFired) {
        area = {};
    }
}

// --- Use -----------------------------------------------------------------------------------------

// Uses the skill of the player of `slot`. Without a target, or without a free place for its area,
// it does nothing.
void useSkill(const MapData &map, const MatchConfig &config, uint8_t skill, const Aim &aim,
              int slot, WorldState &state, EventList &events) {
    const SkillRow &row = kSkills[skill];
    const std::optional<SkillTarget> target = findTarget(map, row, aim, slot, state);
    if (!target) {
        return;
    }
    PlayerState &user = state.players[static_cast<std::size_t>(slot)];
    const glm::vec3 origin = user.origin; // a teleport changes it
    const bool isStrip = row.delivery == SkillDelivery::Line;
    const Area area{
        .origin = isStrip ? origin : target->point,
        .ticksLeft = row.durationTicks,
        .owner = static_cast<uint8_t>(slot),
        .skill = skill,
        .way = isStrip ? target->point - origin : glm::vec3(0.0f),
    };
    if (isLastingArea(row.effect) && !placeArea(area, state)) {
        return;
    }
    // The point of a cone is the far end of the view, so a push starts at the user.
    const glm::vec3 centre = row.delivery == SkillDelivery::Cone ? origin : target->point;
    for (std::size_t other = 0; other < state.players.size(); ++other) {
        if (target->players[other]) {
            applyToPlayer(skill, *target, centre, state.players[other]);
        }
    }
    glm::vec3 end = target->point;
    if (row.effect == SkillEffect::Teleport) {
        const bool isPoint = row.delivery == SkillDelivery::AimPoint;
        teleport(map, config.move.stepHeight,
                 end + (isPoint ? kUp * kTeleportRise : glm::vec3(0.0f)), slot, state);
        end = user.origin;
    }
    user.cooldowns[static_cast<std::size_t>(row.category)] = row.cooldownTicks;
    events.push({
        .type = EventType::SkillUse,
        .player = static_cast<uint8_t>(slot),
        .param = skill,
        .pos = origin,
        .pos2 = end,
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

float speedFactor(const PlayerState &player) {
    return player.speedEffect.ticksLeft > 0 ? kSkills[player.speedEffect.skill].amount : 1.0f;
}

float airFactor(const PlayerState &player) {
    return player.airEffect.ticksLeft > 0 ? kSkills[player.airEffect.skill].amount : 1.0f;
}

bool isCloudBetween(const WorldState &state, glm::vec3 from, glm::vec3 to) {
    const glm::vec3 way = to - from;
    const float squared = glm::dot(way, way);
    return std::ranges::any_of(state.areas, [&](const Area &area) {
        if (area.ticksLeft == 0 || kSkills[area.skill].effect != SkillEffect::VisionCloud) {
            return false;
        }
        // The share of the way at which the line is nearest to the centre.
        const float share =
            squared > 0.0f ? std::clamp(glm::dot(area.origin - from, way) / squared, 0.0f, 1.0f)
                           : 0.0f;
        return glm::distance(area.origin, from + (way * share)) <= kSkills[area.skill].radius;
    });
}

float slowFactor(const WorldState &state, int slot) {
    const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    float factor = player.slowEffect.ticksLeft > 0 ? kSkills[player.slowEffect.skill].amount : 1.0f;
    for (const Area &area : state.areas) {
        if (area.ticksLeft > 0 && kSkills[area.skill].effect == SkillEffect::SlowArea &&
            teamOf(area.owner) != teamOf(slot) && isInside(area, player.origin)) {
            factor = std::min(factor, kSkills[area.skill].amount);
        }
    }
    return factor;
}

void endEffects(PlayerState &player) {
    player.gravityEffect = {};
    player.shieldEffect = {};
    player.healEffect = {};
    player.tetherEffect = {};
    player.speedEffect = {};
    player.reductionEffect = {};
    player.slowEffect = {};
    player.airEffect = {};
}

void pullTether(PlayerState &player) {
    if (player.tetherEffect.ticksLeft == 0) {
        return;
    }
    const glm::vec3 way = player.tetherPoint - player.origin;
    const float distance = glm::length(way);
    if (distance <= kTetherArriveDistance) {
        player.tetherEffect = {};
        return;
    }
    player.velocity = (way / distance) * kSkills[player.tetherEffect.skill].amount;
}

int32_t reducedDamage(const PlayerState &player, int32_t damage) {
    if (player.reductionEffect.ticksLeft == 0) {
        return damage;
    }
    const float rest = 1.0f - kSkills[player.reductionEffect.skill].amount;
    return static_cast<int32_t>(std::floor(static_cast<float>(damage) * rest));
}

void advanceSkills(WorldState &state) {
    for (PlayerState &player : state.players) {
        if (!player.active || !player.alive) {
            continue;
        }
        for (int32_t &cooldown : player.cooldowns) {
            cooldown = std::max(cooldown - 1, 0);
        }
        for (TimedEffect *effect : {
                 &player.gravityEffect,
                 &player.tetherEffect,
                 &player.speedEffect,
                 &player.reductionEffect,
                 &player.slowEffect,
                 &player.airEffect,
             }) {
            countDown(*effect);
        }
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
        } else if (isTrigger(kSkills[area.skill].effect)) {
            fireTrigger(area, state);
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
    const glm::vec3 flatForward = viewForward(cmd.yaw, 0.0f);
    const glm::vec3 keys = wishDirection(cmd);
    for (const auto &[button, category] : kSkillButtons) {
        const uint8_t skill = skillOf(user, category);
        if ((fresh & button) != 0 && skill != kNone &&
            user.cooldowns[static_cast<std::size_t>(category)] == 0) {
            // The skill before can have moved the user.
            const Aim aim{
                .eye = user.origin + glm::vec3(0.0f, 0.0f, eyeHeight(user.crouched)),
                .forward = viewForward(cmd.yaw, cmd.pitch),
                .flatForward = flatForward,
                .wish = keys == glm::vec3(0.0f) ? flatForward : keys,
            };
            useSkill(map, config, skill, aim, slot, state, events);
        }
    }
}

} // namespace p341
