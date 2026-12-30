#include "sim/weapon.h"

#include "sim/character.h"
#include "sim/limits.h"
#include "sim/projectile.h"
#include "sim/skill.h"
#include "sim/trace.h"
#include "sim/view.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <utility>

namespace p341 {

namespace {

// The weapon views [tune].

// The body, the barrel and the grip of the base weapon.
constexpr auto kBaseView = std::to_array<ModelBox>({
    {.mins = {3.0f, -4.6f, -12.0f}, .maxs = {4.6f, -2.6f, -5.0f}},
    {.mins = {3.4f, -3.6f, -20.0f}, .maxs = {4.2f, -2.8f, -12.0f}},
    {.mins = {3.3f, -5.8f, -10.0f}, .maxs = {4.3f, -4.6f, -8.0f}},
});

// The body, the wide muzzle, the thick barrel and the grip of the scatter gun.
constexpr auto kScatterGunView = std::to_array<ModelBox>({
    {.mins = {2.7f, -5.0f, -13.0f}, .maxs = {4.9f, -2.5f, -8.0f}},
    {.mins = {2.3f, -4.6f, -20.0f}, .maxs = {5.3f, -2.2f, -17.5f}},
    {.mins = {2.9f, -4.2f, -17.5f}, .maxs = {4.7f, -2.6f, -13.0f}},
    {.mins = {3.3f, -6.2f, -11.5f}, .maxs = {4.3f, -5.0f, -9.5f}},
});

// The body, the thin barrel, the scope and the grip of the long rifle.
constexpr auto kLongRifleView = std::to_array<ModelBox>({
    {.mins = {3.3f, -4.2f, -12.0f}, .maxs = {4.3f, -2.9f, -4.5f}},
    {.mins = {3.6f, -3.6f, -20.0f}, .maxs = {4.0f, -3.2f, -12.0f}},
    {.mins = {3.5f, -2.7f, -11.0f}, .maxs = {4.1f, -2.1f, -6.5f}},
    {.mins = {3.4f, -5.4f, -9.5f}, .maxs = {4.2f, -4.2f, -8.0f}},
});

// The body, the two rails and the grip of the rail.
constexpr auto kRailView = std::to_array<ModelBox>({
    {.mins = {3.2f, -4.4f, -12.0f}, .maxs = {4.4f, -2.6f, -4.5f}},
    {.mins = {3.3f, -4.0f, -20.0f}, .maxs = {4.3f, -3.6f, -12.0f}},
    {.mins = {3.3f, -3.2f, -20.0f}, .maxs = {4.3f, -2.8f, -12.0f}},
    {.mins = {3.4f, -5.6f, -9.5f}, .maxs = {4.2f, -4.4f, -8.0f}},
});

// The wide tube, the stock and the grip of the launcher.
constexpr auto kLauncherView = std::to_array<ModelBox>({
    {.mins = {2.6f, -4.8f, -20.0f}, .maxs = {5.0f, -2.4f, -9.0f}},
    {.mins = {3.0f, -4.4f, -9.0f}, .maxs = {4.6f, -2.8f, -4.5f}},
    {.mins = {3.4f, -6.2f, -13.0f}, .maxs = {4.2f, -4.8f, -11.0f}},
});

// The drum, the barrel, the stock and the grip of the lobber.
constexpr auto kLobberView = std::to_array<ModelBox>({
    {.mins = {2.6f, -5.2f, -12.0f}, .maxs = {5.0f, -2.6f, -8.0f}},
    {.mins = {3.0f, -4.4f, -20.0f}, .maxs = {4.6f, -2.8f, -12.0f}},
    {.mins = {3.3f, -4.4f, -8.0f}, .maxs = {4.3f, -3.2f, -4.5f}},
    {.mins = {3.4f, -6.4f, -11.0f}, .maxs = {4.2f, -5.2f, -9.0f}},
});

// The body, the two prongs and the grip of the lance.
constexpr auto kLanceView = std::to_array<ModelBox>({
    {.mins = {3.0f, -4.8f, -13.0f}, .maxs = {4.6f, -2.8f, -5.0f}},
    {.mins = {2.6f, -4.0f, -20.0f}, .maxs = {3.1f, -3.4f, -13.0f}},
    {.mins = {4.5f, -4.0f, -20.0f}, .maxs = {5.0f, -3.4f, -13.0f}},
    {.mins = {3.4f, -6.0f, -10.0f}, .maxs = {4.2f, -4.8f, -8.5f}},
});

// The body, the thin barrel and the two coils of the coil gun.
constexpr auto kCoilGunView = std::to_array<ModelBox>({
    {.mins = {3.1f, -4.6f, -12.0f}, .maxs = {4.5f, -2.8f, -4.5f}},
    {.mins = {3.5f, -3.9f, -20.0f}, .maxs = {4.1f, -3.3f, -12.0f}},
    {.mins = {3.0f, -4.4f, -15.0f}, .maxs = {4.6f, -2.8f, -13.5f}},
    {.mins = {3.0f, -4.4f, -18.5f}, .maxs = {4.6f, -2.8f, -17.0f}},
});

// The body, the short barrel, the long magazine and the grip of the stinger.
constexpr auto kStingerView = std::to_array<ModelBox>({
    {.mins = {3.0f, -4.4f, -14.0f}, .maxs = {4.6f, -2.8f, -7.0f}},
    {.mins = {3.5f, -3.8f, -20.0f}, .maxs = {4.1f, -3.2f, -14.0f}},
    {.mins = {3.4f, -7.0f, -11.5f}, .maxs = {4.2f, -4.4f, -10.0f}},
    {.mins = {3.3f, -5.6f, -8.5f}, .maxs = {4.3f, -4.4f, -7.0f}},
});

// The slide, the thick barrel and the grip of the hand cannon.
constexpr auto kHandCannonView = std::to_array<ModelBox>({
    {.mins = {3.1f, -4.4f, -13.0f}, .maxs = {4.5f, -2.6f, -8.5f}},
    {.mins = {3.3f, -3.8f, -20.0f}, .maxs = {4.3f, -2.7f, -13.0f}},
    {.mins = {3.3f, -6.4f, -10.0f}, .maxs = {4.3f, -4.4f, -8.0f}},
});

// The body, the thin barrel, the dart box on top and the grip of the dart gun.
constexpr auto kDartGunView = std::to_array<ModelBox>({
    {.mins = {3.2f, -4.2f, -14.0f}, .maxs = {4.4f, -3.0f, -5.0f}},
    {.mins = {3.6f, -3.8f, -20.0f}, .maxs = {4.0f, -3.4f, -14.0f}},
    {.mins = {3.3f, -3.0f, -13.0f}, .maxs = {4.3f, -2.0f, -8.0f}},
    {.mins = {3.4f, -5.6f, -9.0f}, .maxs = {4.2f, -4.2f, -7.5f}},
});

// The body, the two barrels and the grip of the choke gun.
constexpr auto kChokeGunView = std::to_array<ModelBox>({
    {.mins = {2.9f, -4.6f, -13.0f}, .maxs = {4.7f, -2.6f, -6.0f}},
    {.mins = {2.9f, -3.6f, -20.0f}, .maxs = {3.7f, -2.8f, -13.0f}},
    {.mins = {3.9f, -3.6f, -20.0f}, .maxs = {4.7f, -2.8f, -13.0f}},
    {.mins = {3.3f, -5.8f, -10.0f}, .maxs = {4.3f, -4.6f, -8.0f}},
});

// The wide drum in front, the stock and the grip of the thumper.
constexpr auto kThumperView = std::to_array<ModelBox>({
    {.mins = {2.4f, -5.0f, -20.0f}, .maxs = {5.2f, -2.2f, -14.0f}},
    {.mins = {3.1f, -4.4f, -14.0f}, .maxs = {4.5f, -2.8f, -4.5f}},
    {.mins = {3.4f, -6.0f, -12.0f}, .maxs = {4.2f, -4.4f, -10.0f}},
});

// NOLINTBEGIN(readability-magic-numbers): each value has a name, the column that it fills

// The weapon table of PLAN 8 and PLAN 14. Every value is [tune].
constexpr std::array kWeapons{
    WeaponRow{
        .kind = WeaponKind::Hitscan,
        .damage = 20,
        .fireInterval = 12,
        .falloffStart = 1024.0f,
        .falloffEnd = 2048.0f,
        .falloffMin = 0.6f,
        .headMultiplier = 2.0f,
        .legMultiplier = 0.85f,
        .magazine = 30,
        .reloadTicks = 250,
        .reserve = kInfiniteReserve,
        .spreadStill = 0.003f,
        .spreadMove = 0.045f,
        .spreadAir = 0.06f,
        .recoilPitch = 0.9f,
        .recoilYaw = 0.3f,
        .recoilMax = 5.0f,
        .recoilRecover = 5.0f,
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,
        .gravity = false,
        .splashRadius = 0.0f,
        .knockback = 0.0f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 0.0f,
        .botRangeMax = 0.0f,
        .viewBoxes = kBaseView,
    },
    WeaponRow{
        // The scatter gun of Bolt.
        .kind = WeaponKind::Hitscan,
        .damage = 13,
        .fireInterval = 100,
        .falloffStart = 256.0f,
        .falloffEnd = 768.0f,
        .falloffMin = 0.25f,
        .headMultiplier = 1.5f,
        .legMultiplier = 0.85f,
        .magazine = 5,
        .reloadTicks = 300,
        .reserve = 10,
        .spreadStill = 0.05f,
        .spreadMove = 0.01f,
        .spreadAir = 0.02f,
        .recoilPitch = 3.0f,
        .recoilYaw = 0.5f,
        .recoilMax = 6.0f,
        .recoilRecover = 8.0f,
        .pelletCount = 8,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,
        .gravity = false,
        .splashRadius = 0.0f,
        .knockback = 0.0f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 0.0f,
        .botRangeMax = 400.0f,
        .viewBoxes = kScatterGunView,
    },
    WeaponRow{
        // The long rifle of Mast.
        .kind = WeaponKind::Hitscan,
        .damage = 80,
        .fireInterval = 150,
        .falloffStart = 8192.0f,
        .falloffEnd = 8192.0f,
        .falloffMin = 1.0f,
        .headMultiplier = 2.0f,
        .legMultiplier = 0.85f,
        .magazine = 5,
        .reloadTicks = 375,
        .reserve = 10,
        .spreadStill = 0.02f,
        .spreadMove = 0.08f,
        .spreadAir = 0.12f,
        .recoilPitch = 4.0f,
        .recoilYaw = 1.0f,
        .recoilMax = 8.0f,
        .recoilRecover = 10.0f,
        .pelletCount = 1,
        .zoomFov = 30.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,
        .gravity = false,
        .splashRadius = 0.0f,
        .knockback = 0.0f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 900.0f,
        .botRangeMax = 8192.0f,
        .viewBoxes = kLongRifleView,
    },
    WeaponRow{
        // The rail of Kite.
        .kind = WeaponKind::Penetrating,
        .damage = 55,
        .fireInterval = 60,
        .falloffStart = 8192.0f,
        .falloffEnd = 8192.0f,
        .falloffMin = 1.0f,
        .headMultiplier = 1.5f,
        .legMultiplier = 0.85f,
        .magazine = 6,
        .reloadTicks = 300,
        .reserve = 12,
        .spreadStill = 0.0f,
        .spreadMove = 0.04f,
        .spreadAir = 0.08f,
        .recoilPitch = 3.0f,
        .recoilYaw = 0.5f,
        .recoilMax = 6.0f,
        .recoilRecover = 8.0f,
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,
        .gravity = false,
        .splashRadius = 0.0f,
        .knockback = 0.0f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 1000.0f,
        .botRangeMax = 8192.0f,
        .viewBoxes = kRailView,
    },
    WeaponRow{
        // The launcher of Wren.
        .kind = WeaponKind::Projectile,
        .damage = 60,
        .fireInterval = 45,
        .falloffStart = 8192.0f,
        .falloffEnd = 8192.0f,
        .falloffMin = 1.0f,
        .headMultiplier = 1.0f,
        .legMultiplier = 1.0f,
        .magazine = 5,
        .reloadTicks = 300,
        .reserve = 10,
        .spreadStill = 0.0f,
        .spreadMove = 0.01f,
        .spreadAir = 0.02f,
        .recoilPitch = 2.0f,
        .recoilYaw = 0.5f,
        .recoilMax = 5.0f,
        .recoilRecover = 8.0f,
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 1100.0f,
        .gravity = false,
        .splashRadius = 140.0f,
        .knockback = 2.5f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 250.0f,
        .botRangeMax = 1000.0f,
        .viewBoxes = kLauncherView,
    },
    WeaponRow{
        // The lobber of Flint.
        .kind = WeaponKind::Projectile,
        .damage = 80,
        .fireInterval = 90,
        .falloffStart = 8192.0f,
        .falloffEnd = 8192.0f,
        .falloffMin = 1.0f,
        .headMultiplier = 1.0f,
        .legMultiplier = 1.0f,
        .magazine = 4,
        .reloadTicks = 300,
        .reserve = 8,
        .spreadStill = 0.0f,
        .spreadMove = 0.01f,
        .spreadAir = 0.02f,
        .recoilPitch = 3.0f,
        .recoilYaw = 0.5f,
        .recoilMax = 6.0f,
        .recoilRecover = 8.0f,
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 950.0f,
        .gravity = true,
        .splashRadius = 180.0f,
        .knockback = 2.5f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 300.0f,
        .botRangeMax = 800.0f,
        .viewBoxes = kLobberView,
    },
    WeaponRow{
        // The lance of Moss.
        .kind = WeaponKind::Beam, .damage = 3,           .fireInterval = 1,
        .falloffStart = 8192.0f,  .falloffEnd = 8192.0f, .falloffMin = 1.0f,
        .headMultiplier = 1.0f,   .legMultiplier = 1.0f, .magazine = 100,
        .reloadTicks = 300,       .reserve = 300,        .spreadStill = 0.0f,
        .spreadMove = 0.0f,       .spreadAir = 0.0f,     .recoilPitch = 0.0f,
        .recoilYaw = 0.0f,        .recoilMax = 0.0f,     .recoilRecover = 0.0f,
        .pelletCount = 1,         .zoomFov = 0.0f,       .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,  .gravity = false,      .splashRadius = 0.0f,
        .knockback = 0.0f,        .beamRange = 320.0f,   .chargeTicks = 0,
        .botRangeMin = 0.0f,      .botRangeMax = 300.0f, .viewBoxes = kLanceView,
    },
    WeaponRow{
        // The coil gun of Pike.
        .kind = WeaponKind::Charge, .damage = 90,           .fireInterval = 15,
        .falloffStart = 8192.0f,    .falloffEnd = 8192.0f,  .falloffMin = 1.0f,
        .headMultiplier = 1.0f,     .legMultiplier = 1.0f,  .magazine = 4,
        .reloadTicks = 375,         .reserve = 8,           .spreadStill = 0.04f,
        .spreadMove = 0.06f,        .spreadAir = 0.1f,      .recoilPitch = 4.0f,
        .recoilYaw = 0.5f,          .recoilMax = 8.0f,      .recoilRecover = 10.0f,
        .pelletCount = 1,           .zoomFov = 0.0f,        .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,    .gravity = false,       .splashRadius = 0.0f,
        .knockback = 0.0f,          .beamRange = 0.0f,      .chargeTicks = 60,
        .botRangeMin = 1000.0f,     .botRangeMax = 8192.0f, .viewBoxes = kCoilGunView,
    },
    WeaponRow{
        // The stinger of Dune.
        .kind = WeaponKind::Hitscan,
        .damage = 10,
        .fireInterval = 4,
        .falloffStart = 512.0f,
        .falloffEnd = 1024.0f,
        .falloffMin = 0.4f,
        .headMultiplier = 1.5f,
        .legMultiplier = 0.85f,
        .magazine = 50,
        .reloadTicks = 275,
        .reserve = 100,
        .spreadStill = 0.01f,
        .spreadMove = 0.015f,
        .spreadAir = 0.03f,
        .recoilPitch = 0.25f,
        .recoilYaw = 0.25f,
        .recoilMax = 4.0f,
        .recoilRecover = 6.0f,
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,
        .gravity = false,
        .splashRadius = 0.0f,
        .knockback = 0.0f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 0.0f,
        .botRangeMax = 550.0f,
        .viewBoxes = kStingerView,
    },
    WeaponRow{
        // The hand cannon of Rook.
        .kind = WeaponKind::Hitscan,
        .damage = 40,
        .fireInterval = 40,
        .falloffStart = 900.0f,
        .falloffEnd = 1800.0f,
        .falloffMin = 0.5f,
        .headMultiplier = 2.5f,
        .legMultiplier = 0.85f,
        .magazine = 6,
        .reloadTicks = 300,
        .reserve = 12,
        .spreadStill = 0.002f,
        .spreadMove = 0.05f,
        .spreadAir = 0.08f,
        .recoilPitch = 3.5f,
        .recoilYaw = 0.6f,
        .recoilMax = 7.0f,
        .recoilRecover = 9.0f,
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,
        .gravity = false,
        .splashRadius = 0.0f,
        .knockback = 0.0f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 350.0f,
        .botRangeMax = 900.0f,
        .viewBoxes = kHandCannonView,
    },
    WeaponRow{
        // The dart gun of Vale.
        .kind = WeaponKind::Projectile,
        .damage = 35,
        .fireInterval = 20,
        .falloffStart = 8192.0f,
        .falloffEnd = 8192.0f,
        .falloffMin = 1.0f,
        .headMultiplier = 1.5f,
        .legMultiplier = 0.85f,
        .magazine = 15,
        .reloadTicks = 275,
        .reserve = 30,
        .spreadStill = 0.0f,
        .spreadMove = 0.01f,
        .spreadAir = 0.02f,
        .recoilPitch = 1.0f,
        .recoilYaw = 0.3f,
        .recoilMax = 4.0f,
        .recoilRecover = 8.0f,
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 2200.0f,
        .gravity = false,
        .splashRadius = 0.0f,
        .knockback = 0.0f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 250.0f,
        .botRangeMax = 1000.0f,
        .viewBoxes = kDartGunView,
    },
    WeaponRow{
        // The choke gun of Ember.
        .kind = WeaponKind::Hitscan,
        .damage = 10,
        .fireInterval = 40,
        .falloffStart = 800.0f,
        .falloffEnd = 1600.0f,
        .falloffMin = 0.5f,
        .headMultiplier = 1.5f,
        .legMultiplier = 0.85f,
        .magazine = 6,
        .reloadTicks = 300,
        .reserve = 12,
        .spreadStill = 0.015f,
        .spreadMove = 0.01f,
        .spreadAir = 0.02f,
        .recoilPitch = 2.5f,
        .recoilYaw = 0.4f,
        .recoilMax = 5.0f,
        .recoilRecover = 8.0f,
        .pelletCount = 6,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 0.0f,
        .gravity = false,
        .splashRadius = 0.0f,
        .knockback = 0.0f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 0.0f,
        .botRangeMax = 900.0f,
        .viewBoxes = kChokeGunView,
    },
    WeaponRow{
        // The thumper of Quill.
        .kind = WeaponKind::Projectile,
        .damage = 50,
        .fireInterval = 100,
        .falloffStart = 8192.0f,
        .falloffEnd = 8192.0f,
        .falloffMin = 1.0f,
        .headMultiplier = 1.0f,
        .legMultiplier = 1.0f,
        .magazine = 5,
        .reloadTicks = 300,
        .reserve = 10,
        .spreadStill = 0.0f,
        .spreadMove = 0.01f,
        .spreadAir = 0.02f,
        .recoilPitch = 2.0f,
        .recoilYaw = 0.5f,
        .recoilMax = 5.0f,
        .recoilRecover = 8.0f,
        .pelletCount = 1,
        .zoomFov = 0.0f,
        .spreadZoomed = 0.0f,
        .projectileSpeed = 1000.0f,
        .gravity = false,
        .splashRadius = 220.0f,
        .knockback = 4.8f,
        .beamRange = 0.0f,
        .chargeTicks = 0,
        .botRangeMin = 300.0f,
        .botRangeMax = 600.0f,
        .viewBoxes = kThumperView,
    },
};

// NOLINTEND(readability-magic-numbers): the end of the table

// The ID of the weapon in hand. Never kNone: only a switch changes `weaponSlot`, and it brings only
// a weapon that the player carries.
uint8_t weaponInHand(const PlayerState &player) { return weaponInSlot(player, player.weaponSlot); }

const WeaponRow &rowInHand(const PlayerState &player) { return kWeapons[weaponInHand(player)]; }

// The index of the weapon in hand in `magazine` and `reserve`.
std::size_t indexInHand(const PlayerState &player) {
    return static_cast<std::size_t>(player.weaponSlot - kBaseSlot);
}

// 1 up to `falloffStart`, then a straight line down to `falloffMin` at `falloffEnd`. A row whose
// end is not greater than its start has no falloff.
float falloffFactor(const WeaponRow &row, float distance) {
    if (distance <= row.falloffStart || row.falloffEnd <= row.falloffStart) {
        return 1.0f;
    }
    if (distance >= row.falloffEnd) {
        return row.falloffMin;
    }
    return 1.0f + ((row.falloffMin - 1.0f) * (distance - row.falloffStart) /
                   (row.falloffEnd - row.falloffStart));
}

float zoneMultiplier(const WeaponRow &row, HitZone zone) {
    switch (zone) {
    case HitZone::Head:
        return row.headMultiplier;
    case HitZone::Legs:
        return row.legMultiplier;
    case HitZone::Body:
    case HitZone::None:
        break;
    }
    return 1.0f;
}

// Ends the zoom, and a zoom-in loses its progress.
void stopZoom(PlayerState &player) {
    player.zoomTimer = 0;
    player.zoomed = false;
}

// The end of a reload: the shots left in the magazine return to the reserve, and the magazine fills
// from the reserve as far as it can.
void finishReload(PlayerState &player) {
    int32_t &magazine = player.magazine[indexInHand(player)];
    int32_t &reserve = player.reserve[indexInHand(player)];
    const int32_t full = rowInHand(player).magazine;
    if (reserve == kInfiniteReserve) {
        magazine = full;
        return;
    }
    const int32_t pool = reserve + magazine;
    magazine = std::min(full, pool);
    reserve = pool - magazine;
}

// The recoil of one shot. Draws one number.
void addRecoil(const WeaponRow &row, Pcg32 &rng, RecoilOffset &recoil) {
    recoil.pitch = std::min(recoil.pitch + row.recoilPitch, row.recoilMax);
    const float side = (2.0f * pcg32Unit(rng)) - 1.0f; // -1 to 1
    recoil.yaw = std::clamp(recoil.yaw + (row.recoilYaw * side), -row.recoilMax, row.recoilMax);
}

float towardZero(float value, float step) {
    return value > 0.0f ? std::max(value - step, 0.0f) : std::min(value + step, 0.0f);
}

// A request for `wanted`, the slot of `UserCmd::weapon`. It starts a switch when the player carries
// a weapon there that is not in hand and not on its way. A request for the slot in hand during a
// switch is the way back, and it takes the full time too. A reload loses its progress.
void requestSwitch(int slot, uint8_t wanted, PlayerState &player, EventList &events) {
    const uint8_t current = player.switchTimer > 0 ? player.pendingSlot : player.weaponSlot;
    const uint8_t weapon = weaponInSlot(player, wanted);
    if (wanted == current || weapon == kNone) {
        return;
    }
    player.pendingSlot = wanted;
    player.switchTimer = kSwitchTicks;
    player.reloadTimer = 0;
    player.recoilOffset = {};
    events.push({
        .type = EventType::WeaponSwitch,
        .player = static_cast<uint8_t>(slot),
        .param = weapon,
        .pos = player.origin,
    });
}

// The zoom step of a player with no switch running. The zoom-in starts on the first tick on which
// every condition holds, and `advanceWeaponTimers` ends it.
void updateZoom(const UserCmd &cmd, PlayerState &player) {
    const bool canZoom = rowInHand(player).zoomFov > 0.0f && (cmd.buttons & kButtonZoom) != 0 &&
                         player.reloadTimer == 0 && player.refireTimer == 0;
    if (!canZoom) {
        stopZoom(player);
    } else if (!player.zoomed && player.zoomTimer == 0) {
        player.zoomTimer = kZoomInTicks;
    }
}

// The charge of a weapon of the kind `Charge` on one tick: held fire makes it grow, and a tick on
// which the player cannot shoot or a release too early ends it. Returns true on the release of a
// full charge, which `fireShot` then uses.
bool advanceCharge(const WeaponRow &row, bool canShoot, bool isFiring, PlayerState &player) {
    if (canShoot && isFiring) {
        player.chargeTimer = std::min(player.chargeTimer + 1, row.chargeTicks);
        return false;
    }
    if (canShoot && player.chargeTimer == row.chargeTicks) {
        return true;
    }
    player.chargeTimer = 0;
    return false;
}

// The line of one trace of a shot.
struct ShotLine {
    int slot;
    uint8_t weapon;
    glm::vec3 eye;
    glm::vec3 end;
};

void emitImpact(const ShotLine &line, uint8_t player, glm::vec3 end, EventList &events) {
    events.push({
        .type = EventType::Impact,
        .player = static_cast<uint8_t>(line.slot),
        .other = player,
        .param = line.weapon,
        .pos = line.eye,
        .pos2 = end,
    });
}

// The damage of a trace that hit an enemy.
void hitPlayer(const ShotLine &line, const ShotTrace &shot, WorldState &state, EventList &events) {
    const float distance = glm::distance(line.eye, shot.trace.end);
    damagePlayer(
        {
            .attacker = static_cast<uint8_t>(line.slot),
            .victim = shot.player,
            .weapon = line.weapon,
            .zone = shot.zone,
            .damage = traceDamage(kWeapons[line.weapon], distance, shot.zone),
            .pos = shot.trace.end,
            .direction = glm::normalize(line.end - line.eye),
        },
        state, events);
}

// `Hitscan`, `Beam` and `Charge`: the first enemy or the map.
void shootFirst(const MapData &map, const ShotLine &line, WorldState &state, EventList &events) {
    const ShotTrace shot = traceShot(map, state, line.slot, line.eye, line.end);
    emitImpact(line, shot.player, shot.trace.end, events);
    if (shot.player != kNone) {
        hitPlayer(line, shot, state, events);
    }
}

// `Penetrating`: every enemy in front of the map hit, in slot order, each with the full damage.
void shootThrough(const MapData &map, const ShotLine &line, WorldState &state, EventList &events) {
    const glm::vec3 end = traceBox(map, line.eye, line.end, glm::vec3(0.0f), glm::vec3(0.0f)).end;
    emitImpact(line, kNone, end, events);
    for (int other = 0; other < kMaxPlayers; ++other) {
        const ShotTrace shot = traceEnemy(state, line.slot, other, line.eye, end);
        if (shot.player != kNone) {
            hitPlayer(line, shot, state, events);
        }
    }
}

// One shot of the weapon in hand. `Hitscan` has `pelletCount` traces and every other kind has one.
// The pellets apply in order, so one after a death passes through the dead player. Draws two
// numbers for the spread of each trace, then one for the recoil. The shot uses the zoom and the
// charge and ends both. `beamShots` are the shots of the running beam before this one: a beam has a
// WeaponFire only every `kBeamEventTicks`, so that its sound, the hearing and the bursts of bots
// count it like the base weapon.
void fireShot(const MapData &map, const UserCmd &cmd, int slot, int32_t beamShots,
              WorldState &state, EventList &events) {
    PlayerState &shooter = state.players[static_cast<std::size_t>(slot)];
    const uint8_t weapon = weaponInHand(shooter);
    const WeaponRow &row = kWeapons[weapon];
    const bool isBeam = row.kind == WeaponKind::Beam;
    --shooter.magazine[indexInHand(shooter)];
    shooter.refireTimer = row.fireInterval;
    shooter.beamShots = isBeam ? beamShots + 1 : 0;

    const glm::vec3 eye = shooter.origin + glm::vec3(0.0f, 0.0f, eyeHeight(shooter.crouched));
    const ViewAngles aim = recoiledView({.yaw = cmd.yaw, .pitch = cmd.pitch}, shooter.recoilOffset);
    const glm::vec3 forward = viewForward(aim.yaw, aim.pitch);
    const glm::vec3 right = viewRight(aim.yaw);
    const glm::vec3 up = glm::cross(right, forward);
    const float range = isBeam ? row.beamRange : kShotRange;
    const float radius = currentSpread(state, slot) * range;
    if (!isBeam || beamShots % kBeamEventTicks == 0) {
        events.push({
            .type = EventType::WeaponFire,
            .player = static_cast<uint8_t>(slot),
            .param = weapon,
            .pos = eye,
        });
    }
    for (int32_t pellet = 0; pellet < row.pelletCount; ++pellet) {
        const glm::vec2 offset = spreadOffset(state.rng, radius);
        const glm::vec3 end = eye + (forward * range) + (right * offset.x) + (up * offset.y);
        const ShotLine line{.slot = slot, .weapon = weapon, .eye = eye, .end = end};
        switch (row.kind) {
        case WeaponKind::Hitscan:
        case WeaponKind::Beam:
        case WeaponKind::Charge:
            shootFirst(map, line, state, events);
            break;
        case WeaponKind::Penetrating:
            shootThrough(map, line, state, events);
            break;
        case WeaponKind::Projectile:
            launchProjectile(map, slot, weapon, eye, glm::normalize(end - eye), state, events);
            break;
        }
    }
    addRecoil(row, state.rng, shooter.recoilOffset);
    stopZoom(shooter);
    shooter.chargeTimer = 0;
}

} // namespace

std::span<const WeaponRow> weaponTable() { return kWeapons; }

uint8_t weaponInSlot(const PlayerState &player, int weaponSlot) {
    const std::span<const CharacterRow> characters = characterTable();
    switch (weaponSlot) {
    case kBaseSlot:
        return kBaseWeapon;
    case kSignatureSlot:
        return player.character < characters.size() ? characters[player.character].signatureWeapon
                                                    : kNone;
    default:
        return kNone;
    }
}

int32_t traceDamage(const WeaponRow &row, float distance, HitZone zone) {
    return static_cast<int32_t>(std::floor(
        static_cast<float>(row.damage) * falloffFactor(row, distance) * zoneMultiplier(row, zone)));
}

int32_t splashDamage(const WeaponRow &row, float distance) {
    if (distance >= row.splashRadius) { // also for a row with no splash
        return 0;
    }
    return static_cast<int32_t>(
        std::floor(static_cast<float>(row.damage) * (1.0f - (distance / row.splashRadius))));
}

void damagePlayer(const WeaponHit &hit, WorldState &state, EventList &events) {
    PlayerState &victim = state.players[hit.victim];
    const bool isOwn = hit.attacker == hit.victim;
    victim.velocity +=
        hit.direction * (kWeapons[hit.weapon].knockback * static_cast<float>(hit.damage));
    const int32_t damage = reducedDamage(victim, isOwn ? hit.damage / 2 : hit.damage);
    if (damage == 0) {
        return;
    }
    const int32_t absorbed = std::min(victim.shield, damage);
    victim.shield -= absorbed;
    victim.health = std::max(victim.health - (damage - absorbed), 0);
    events.push({
        .type = EventType::Damage,
        .player = hit.victim,
        .other = hit.attacker,
        .zone = hit.zone,
        .amount = static_cast<float>(damage),
        .pos = hit.pos,
    });
    if (victim.health > 0) {
        return;
    }
    victim.alive = false;
    stopZoom(victim); // the camera can stay on a dead player
    victim.beamShots = 0;
    victim.chargeTimer = 0;
    endEffects(victim);
    ++victim.deaths;
    if (!isOwn) {
        ++state.players[hit.attacker].kills;
    }
    events.push({
        .type = EventType::Death,
        .player = hit.victim,
        .other = hit.attacker,
        .param = hit.weapon,
        .zone = hit.zone,
    });
}

float currentSpread(const WorldState &state, int slot) {
    const PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    const WeaponRow &row = rowInHand(player);
    const float speed = glm::length(glm::vec2(player.velocity));
    const float penalty =
        std::clamp((speed - kSpreadSpeedMin) / (kSpreadSpeedMax - kSpreadSpeedMin), 0.0f, 1.0f);
    float still = player.zoomed ? row.spreadZoomed : row.spreadStill;
    if (row.kind == WeaponKind::Charge) {
        still *=
            1.0f - (static_cast<float>(player.chargeTimer) / static_cast<float>(row.chargeTicks));
    }
    const float spread = still + (row.spreadMove * penalty);
    if (!player.grounded) {
        return spread + row.spreadAir;
    }
    return player.crouched ? spread * kCrouchSpreadFactor : spread;
}

glm::vec2 spreadOffset(Pcg32 &rng, float radius) {
    // The square root makes the points uniform over the area. Without it they crowd at the centre.
    const float distance = radius * std::sqrt(pcg32Unit(rng));
    const float angle = 2.0f * std::numbers::pi_v<float> * pcg32Unit(rng);
    return {distance * std::cos(angle), distance * std::sin(angle)};
}

void refillWeapons(PlayerState &player) {
    for (int weaponSlot = kBaseSlot; weaponSlot <= kWeaponSlots; ++weaponSlot) {
        const uint8_t weapon = weaponInSlot(player, weaponSlot);
        const bool hasWeapon = weapon != kNone;
        const auto index = static_cast<std::size_t>(weaponSlot - 1);
        player.magazine[index] = hasWeapon ? kWeapons[weapon].magazine : 0;
        player.reserve[index] = hasWeapon ? kWeapons[weapon].reserve : 0;
    }
}

void advanceWeaponTimers(PlayerState &player) {
    player.refireTimer = std::max(player.refireTimer - 1, 0);
    // A switch and a reload never run together.
    if (player.switchTimer > 0) {
        --player.switchTimer;
        if (player.switchTimer == 0) {
            player.weaponSlot = player.pendingSlot;
            player.pendingSlot = 0;
        }
    }
    if (player.reloadTimer > 0) {
        --player.reloadTimer;
        if (player.reloadTimer == 0) {
            finishReload(player);
        }
    }
    if (player.zoomTimer > 0) {
        --player.zoomTimer;
        player.zoomed = player.zoomTimer == 0;
    }
}

bool updateWeapon(const MapData &map, const UserCmd &cmd, int slot, WorldState &state,
                  EventList &events) {
    PlayerState &player = state.players[static_cast<std::size_t>(slot)];
    const int32_t beamShots = std::exchange(player.beamShots, 0); // a shot of a beam counts on
    requestSwitch(slot, cmd.weapon, player, events);
    if (player.switchTimer > 0) {
        stopZoom(player);
        player.chargeTimer = 0;
        return false;
    }
    const WeaponRow &row = rowInHand(player);
    const bool isFiring = state.phase == MatchPhase::Playing && (cmd.buttons & kButtonFire) != 0;
    const int32_t shots = player.magazine[indexInHand(player)];
    const bool wantsReload = (cmd.buttons & kButtonReload) != 0 || (isFiring && shots == 0);
    if (wantsReload && player.reloadTimer == 0 && shots < row.magazine &&
        player.reserve[indexInHand(player)] != 0) {
        player.reloadTimer = row.reloadTicks;
    }
    updateZoom(cmd, player);
    const bool canShoot = state.phase == MatchPhase::Playing && player.reloadTimer == 0 &&
                          player.refireTimer == 0 && shots > 0;
    const bool shoots =
        row.kind == WeaponKind::Charge ? advanceCharge(row, canShoot, isFiring, player) : isFiring;
    if (!canShoot || !shoots) {
        return false;
    }
    if (row.kind == WeaponKind::Projectile && !hasFreeProjectile(state)) {
        return false;
    }
    fireShot(map, cmd, slot, beamShots, state, events);
    return true;
}

void recoverRecoil(PlayerState &player) {
    const float step = rowInHand(player).recoilRecover * kTickSeconds;
    player.recoilOffset.pitch = towardZero(player.recoilOffset.pitch, step);
    player.recoilOffset.yaw = towardZero(player.recoilOffset.yaw, step);
}

} // namespace p341
