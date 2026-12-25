# Project 341: implementation plan

This file is `docs/PLAN.md`. It holds scope, values, formulas and tickets. The structure of the code (modules, contracts, data flow) is in `docs/adr/0001-architecture.md`, called "the ADR" below. Both are binding. MUST and MUST NOT are strict requirements. Values marked **[tune]** are starting values that only the owner may change after playtesting.

## 1. Goal and scope

A fast first-person arena shooter with Quake-style movement. One player fights bots in one arena.

**In scope for v1:** free-for-all deathmatch, three weapons, pickups, 0–7 bots, one map, HUD, menu, settings, sound, Windows and macOS builds.

**Out of scope for v1:** networking, hosting, accounts, team modes, crouch-sliding, water, fall damage, skeletal animation, baked lighting, a level editor, controller support, mod support.

**Targets**

| Item                 | Requirement                                                                                                                        |
| -------------------- | ---------------------------------------------------------------------------------------------------------------------------------- |
| Main platform        | Windows 10/11, x64                                                                                                                 |
| Development platform | macOS on Apple Silicon                                                                                                             |
| Frame time           | 99% of frames at or under 4.17 ms (240 FPS), 1920×1080, 8 players (benchmark: 8 bots, camera on slot 0), on the owner's Windows PC |
| Simulation           | 99% of ticks at or under 1.0 ms with 8 players                                                                                     |
| Memory               | No heap allocation in `World::tick` after map load                                                                                 |
| Cost                 | Free tools and assets only                                                                                                         |

There are 8 player slots. In the game, slot 0 is the human and bots fill up to 7 more. A headless run has no human, so it may use 8 bots. For the simulation target, a tick means the thinking of all bots plus one `World::tick`.

**Name:** the code name is `project-341`. It is temporary.

| Use                                 | Value                                |
| ----------------------------------- | ------------------------------------ |
| Repository and CMake project        | `project-341`                        |
| Executable                          | `project341`                         |
| Window title                        | `Project 341`                        |
| C++ namespace                       | `p341`                               |
| Settings folder (`SDL_GetPrefPath`) | org `project-341`, app `project-341` |

The display name, executable name and settings folder MUST be defined once in CMake and passed to the code through a generated header. MUST NOT hard-code them anywhere else. The namespace stays `p341` even if the game is renamed.

## 2. Technology

| Purpose       | Choice                                                                             |
| ------------- | ---------------------------------------------------------------------------------- |
| Language      | C++20, no exceptions thrown from `sim` or `bots`                                   |
| Build         | CMake presets, Ninja; Apple Clang (macOS), MSVC (Windows)                          |
| Window, input | SDL3                                                                               |
| Graphics      | OpenGL 4.1 core, GLSL `#version 410 core`, glad loader (generated files committed) |
| Audio         | miniaudio                                                                          |
| Maths         | glm                                                                                |
| Debug UI      | Dear ImGui                                                                         |
| Fonts, images | stb_truetype, stb_image_write                                                      |
| Config        | toml++                                                                             |
| Tests         | doctest                                                                            |
| CI            | GitHub Actions, private repository for now                                         |

Dependencies MUST come from CMake `FetchContent`, pinned to an exact release tag or commit. T01 picks the newest stable release of each and records it in `docs/DECISIONS.md`. Nothing newer than OpenGL 4.1 is allowed, because macOS stops there.

- glad is the one exception to `FetchContent`: its generated files are committed, and T01 records the generator settings.
- Third-party code is built as static libraries with warnings off, so the game is one executable with no DLLs.
- OpenGL 4.1 has no debug callback. Debug builds call `glGetError` after every OpenGL call (glad's debug build does this).
- MUST NOT enable fast-math (`-ffast-math`, `/fp:fast`): it breaks the determinism rule.
- All textures are generated in code, so there is no image loader. `stb_image_write` saves screenshots.
- clang-format and clang-tidy are tools, not dependencies. Both come from one LLVM major version, installed with Homebrew as `llvm@N`. T01 picks N and records it, and CI installs the same N, so the Mac and CI run the same tools.

## 3. Architecture

`docs/adr/0001-architecture.md` is the full design: folder layout, module table, core types, the main loop and the rules. Every ticket reads it. In short:

- Eight modules, each a static library: `core`, `map`, `sim`, `bots`, `render`, `audio`, `ui`, `app`. Dependencies point one way, and a forbidden include fails the build or the tests.
- `sim` is a deterministic simulation. The world changes only through `World::tick`, which takes one `UserCmd` per player slot.
- Humans and bots act only through `UserCmd`. Bots get no other power over the world.
- `render`, `audio` and `ui` read the `WorldState` and react to `GameEvent`. The simulation never calls them.

## 4. Main loop

- Simulation runs at 125 Hz, `dt = 0.008` seconds. Rendering is independent. Keep the time accumulator in integer nanoseconds, so that 1 s is exactly 125 ticks.
- Each frame: read input, update view angles, run due ticks, draw, swap. After each tick, pass its events to render, audio and ui before the next tick runs. The ADR, section 7, gives every step.
- Run at most 10 ticks per frame and drop any remaining time.
- Draw positions interpolated between the last two states. The local player's view angles MUST use the newest mouse input with no interpolation or smoothing.
- A button pressed and released between two ticks MUST still count as pressed for one tick.
- Mouse: SDL relative mode, no acceleration. Degrees turned = counts × sensitivity × 0.022. Moving the mouse right lowers yaw; moving it up raises pitch.
- Defaults: vsync off, frame limit 250, sensitivity 3.0, horizontal FOV 100 at 16:9. Other aspect ratios keep the vertical FOV that this gives.
- Default keys: W, A, S and D move, Space jumps, Left Ctrl crouches, the left mouse button fires, 1, 2 and 3 select the weapon with that ID, Tab shows the scoreboard, Esc pauses, Alt+Enter toggles fullscreen, F1 toggles the debug overlay and its panels.

## 5. Coordinates

- 1 unit is about 1 inch. Z is up. Yaw 0 faces +X and increases counter-clockwise. Positive pitch looks up, clamped to ±89°.
- `forward = (cos p·cos y, cos p·sin y, sin p)`, `right = (sin y, −cos y, 0)`.
- Player box relative to origin: min (−15, −15, −24), max (15, 15, 32). Crouched max Z is 16.
- Eye height above origin: 26 standing, 12 crouched. A player standing on floor height `h` has origin Z = `h + 24`.

## 6. Movement

| Constant                          | Value                       |
| --------------------------------- | --------------------------- |
| Gravity                           | 800                         |
| Max speed                         | 320                         |
| Crouch speed factor               | 0.25                        |
| Ground acceleration               | 10                          |
| Air acceleration                  | 1                           |
| Friction                          | 6                           |
| Stop speed                        | 100                         |
| Jump velocity                     | 270                         |
| Step height                       | 18                          |
| Minimum walkable normal Z         | 0.7                         |
| Overclip                          | 1.001                       |
| Extra air control `pm_aircontrol` | 0 **[tune]**, 150 is strong |
| Hold to keep jumping `pm_autohop` | false **[tune]**            |

These values live in one `MoveTuning` struct, so the T06 tuning panel can change them between ticks. The panel exists in every build and opens with the debug overlay key. Its values are never saved: the owner writes final values into this table.

**Order inside one movement tick**

1. Update crouch. Standing up requires free space.
2. Ground check: trace 0.25 units down. Grounded if it hits a normal with Z ≥ 0.7. Not grounded if velocity Z > 0 and `dot(velocity, normal) > 10`.
3. If grounded and jump is pressed: velocity Z = 270, become airborne. Without autohop, jump must be released before it works again.
4. If still grounded: apply friction, then ground acceleration, then slide along the ground plane keeping speed.
5. If airborne: no friction. Apply air acceleration, then optional air control.
6. Move with step-and-slide. When airborne, the move uses the gravity formula. Repeat the ground check.

Jumping comes before friction, so a jump on the landing tick keeps full speed. This is required for strafe-jumping.

**Formulas**

```
friction:   speed = length(v); if speed < 1: v.xy = 0
            else v *= max(speed - max(speed, 100) * 6 * dt, 0) / speed

wish:       wishvel = forward_flat * cmd.forward + right * cmd.right
            wishdir = normalize(wishvel), or zero if wishvel is zero
            wishspeed = 320 * max(|cmd.forward|, |cmd.right|)
            if crouched and grounded: wishspeed *= 0.25

accelerate: add = wishspeed - dot(v, wishdir); if add <= 0: return
            v += wishdir * min(accel * dt * wishspeed, add)

clip:       b = dot(v, n); b = b < 0 ? b * 1.001 : b / 1.001; v -= n * b

gravity:    airborne only. endv = v; endv.z -= 800 * dt; v.z = (v.z + endv.z) / 2
            move; apply every clip to both v and endv; then v = endv

aircontrol: only if pm_aircontrol > 0, forward != 0, right == 0 and horizontal speed >= 1
            z = v.z; v.z = 0; speed = length(v); d = normalize(v)
            k = dot(d, wishdir)
            if k > 0: d = normalize(d * speed + wishdir * 32 * pm_aircontrol * k * k * dt)
            v = d * speed; v.z = z
```

`forward_flat` is the forward vector with Z removed and normalized. On the ground, project wishdir onto the ground plane and normalize it. MUST NOT cap air speed: exceeding 320 through strafing is the core mechanic.

**Step-and-slide:** up to 4 clip iterations. If the clipped velocity points into a plane hit earlier in the same move, slide along the crease of the two planes; if a third plane blocks, stop. If blocked, retry from 18 units higher, move, then drop back down. Keep the stepped result only if it ends on walkable ground and travels further horizontally.

**Required test results on flat ground**

| Test                                                | Expected                 |
| --------------------------------------------------- | ------------------------ |
| Rest to 320                                         | 19 ticks, ±1             |
| 320 to rest                                         | 45 ticks, ±1             |
| Jump height                                         | 45.56 units, ±0.1        |
| Jump duration                                       | 85 ticks, ±1             |
| 60 airborne ticks at the best strafe angle from 320 | speed 447.6, ±1%         |
| Landing and jumping on the same tick                | no horizontal speed lost |

For the strafe test, each tick set the angle between velocity and wishdir to `acos(317.44 / speed)`. Speed is horizontal speed. 317.44 is `320 − 1 × 0.008 × 320`: at this angle the full air acceleration is still added, which gives the fastest gain.

## 7. Maps and collision

- Maps are TrenchBroom `.map` files in Valve 220 format, loaded directly at startup. Each face line gives three points; the plane normal is `normalize(cross(p3 − p1, p2 − p1))` and points out of the brush. The face's texture name is its material.
- A brush is a convex solid made of planes. Build its faces by clipping large polygons against the other planes.
- Collision is a swept axis-aligned box against brushes, by pushing each plane out by the box size. Add bevel planes: the six axis planes of each brush's bounds, plus planes from brush edge × world axis. Without these, players catch on ramps.
- Stop traces 0.03125 units before the surface.
- Use a uniform grid with 128-unit cells to find nearby brushes.
- A zero-size box is a ray. Line-of-sight checks and instant-hit shots use it.
- Players do not block each other's movement in v1: movement traces test the map only. Shots and rockets also test player boxes.

```cpp
struct Trace { float fraction; glm::vec3 end, normal; int brush; bool startSolid; };
Trace traceBox(const MapData&, glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs);
```

**Entities**

| Class             | Keys                              |
| ----------------- | --------------------------------- |
| `worldspawn`      | none                              |
| `spawn`           | `origin`, `angle`                 |
| `item`            | `origin` (floor position), `type` |
| `trigger_push`    | brush volume, `target`            |
| `target_position` | `origin`, `targetname`            |
| `light`           | `origin`, `color`, `radius`       |

- `item` `type` is one of `weapon_rocket`, `weapon_rail`, `health`, `health_mega`, `armor_yellow`, `armor_red`, `ammo_bullets`, `ammo_rockets`, `ammo_slugs`.
- Materials are `floor`, `wall`, `trim`, `pad` and `sky`. An unknown name draws as `wall` with a log message.
- A `sky` face blocks movement but is not drawn and casts no shadow. Without it, the ceiling would shade the whole arena from the sun.
- A `trigger_push` brush is not solid. It is drawn with its material, so the pad is visible.

**Jump pad:** player origin at touch is `p`, target is `t`. `time = sqrt((t.z − p.z) / 400)`, vertical velocity = `800 × time`, horizontal velocity = horizontal offset / time. This replaces the player's velocity, so the target is the top of the arc. A player touches the pad when the player box overlaps the volume. While that lasts, recompute every tick; emit the jump pad event on the first tick only. `loadMap` MUST return an error unless the target Z is greater than the volume's maximum Z + 24, so that `t.z − p.z` is always positive.

### First map: `arena01`

`tools/gen_arena01.py` writes the file from these boxes. Interior is 2048 × 2048 × 640. Materials: ceiling `sky`, floor `floor`, jump pad `pad`, walkways, ramps, centre step and high platform `trim`, the rest `wall`. Each ramp is one wedge brush. Light entities are added in T18: the ticket first lists their positions, colours and radii, the owner approves the list, and it is then added to this section.

| Part          | Min               | Max              |
| ------------- | ----------------- | ---------------- |
| Floor         | −1040, −1040, −16 | 1040, 1040, 0    |
| Ceiling       | −1040, −1040, 640 | 1040, 1040, 656  |
| West wall     | −1040, −1040, 0   | −1024, 1040, 640 |
| East wall     | 1024, −1040, 0    | 1040, 1040, 640  |
| South wall    | −1024, −1040, 0   | 1024, −1024, 640 |
| North wall    | −1024, 1024, 0    | 1024, 1040, 640  |
| North walkway | −1024, 768, 176   | 1024, 1024, 192  |
| South walkway | −1024, −1024, 176 | 1024, −768, 192  |
| West walkway  | −1024, −768, 176  | −832, 768, 192   |
| Centre step   | −128, −128, 0     | 128, 128, 16     |
| High platform | −192, −192, 304   | 192, 192, 320    |
| Four pillars  | ±384, ±384, 0     | ±512, ±512, 640  |

- Ramp A: X 832–1024, height 0 at Y 384 rising to 192 at Y 768.
- Ramp B: X 832–1024, height 0 at Y −384 rising to 192 at Y −768.
- Jump pad: volume (−640, −64, 0) to (−512, 64, 8), target (−160, 0, 392). The player MUST land on the high platform and come to rest on it with no input, from every side of the pad.
- The high platform floats by design: nothing supports it.

| Item            | Floor position        |
| --------------- | --------------------- |
| Rocket launcher | 0, 0, 16              |
| Railgun         | 0, 0, 320             |
| Mega health     | 928, 0, 0             |
| Red armor       | −928, 0, 192          |
| Yellow armor    | 0, −896, 192          |
| Health 25       | four at ±640, ±640, 0 |
| Rockets         | 0, 896, 192           |
| Slugs           | 0, 896, 0             |
| Bullets         | 0, −896, 0            |

| Spawn origin    | Angle |
| --------------- | ----- |
| −896, 896, 216  | 315   |
| 896, 896, 216   | 225   |
| −896, −896, 216 | 45    |
| 896, −896, 216  | 135   |
| −896, −400, 24  | 0     |
| 640, 0, 24      | 180   |
| 0, 640, 24      | 270   |
| 0, −640, 24     | 90    |

## 8. Combat

**Weapons [tune]**

|                  | Machine gun             | Rocket launcher        | Railgun                             |
| ---------------- | ----------------------- | ---------------------- | ----------------------------------- |
| ID               | 1                       | 2                      | 3                                   |
| Type             | instant hit             | projectile             | instant hit, passes through players |
| Damage           | 7                       | 100 direct             | 80                                  |
| Refire           | 100 ms                  | 800 ms                 | 1500 ms                             |
| Splash           | none                    | 100 damage, 120 radius | none                                |
| Speed            | –                       | 900                    | –                                   |
| Spread           | up to 0.0244 × distance | none                   | none                                |
| Start ammo       | 100                     | 0                      | 0                                   |
| Ammo with weapon | –                       | 10                     | 10                                  |
| Ammo box         | 50                      | 5                      | 10                                  |
| Max ammo         | 200                     | 50                     | 50                                  |

- The simulation counts every duration in ticks. Convert each time to ticks, rounding up. Switching weapons takes 400 ms, and the weapon cannot fire during the switch.
- Firing with no ammo does nothing. The simulation never switches weapons by itself.
- Machine gun spread: the trace runs to full range, and its end point moves by a random offset, uniform over a disc of radius `0.0244 × 8192`, using the world generator.
- Shots start at the eye. Range is 8192. Rockets start 14 units forward, ignore gravity and expire after 15 s. A rocket is a point, traced each tick against the map and the player boxes. It never hits its owner directly. If the first 14 units are blocked, it explodes there. If all 128 projectile slots are in use, the shot is not fired.
- Splash damage = `100 × (1 − distance / 120)`, rounded down to an integer, with distance measured to the nearest point of the player box. It requires line of sight from the explosion to the player's origin or any box corner. A player hit directly takes no splash.
- Knockback speed = `5 × damage`, using the rounded damage before armor and self-damage reduction, capped at 200 damage. For splash, the direction runs from the explosion to the player's origin raised by 24. For a direct hit, the direction is the travel direction of the shot or rocket.
- Self-damage is halved after knockback is computed. This makes rocket jumps work.
- Armor absorbs `ceil(damage × 0.66)`, limited by the armor left.

**Health and items [tune]**

| Item         | Effect           | Respawn |
| ------------ | ---------------- | ------- |
| Health       | +25, max 100     | 35 s    |
| Mega health  | +100, max 200    | 35 s    |
| Yellow armor | +50, max 200     | 25 s    |
| Red armor    | +100, max 200    | 25 s    |
| Weapon       | weapon and ammo  | 5 s     |
| Ammo         | see weapon table | 40 s    |

- Players spawn with 125 health, no armor and a machine gun. Health and armor are integers. Health and armor above 100 drop by 1 per second.
- An item is not picked up if it would have no effect. The pickup box reaches 36 units from the item in each direction in X and Y, and from 0 to 56 above its floor position. A living player picks the item up when the player box overlaps the pickup box.

**Match rules**

- A kill gives +1. Suicide gives −1.
- The match ends when a player's score reaches 20, or after 10 minutes of the playing phase. Score is kills minus suicides. A tie at the time limit continues until someone leads.
- Respawn is allowed 1.7 s after death by pressing fire, and is automatic after 5 s.
- Spawn choice: remove the blocked spawns, sort the rest by distance, keep the furthest half (rounded up) and choose one at random. A spawn's distance is the distance to its nearest living enemy. A spawn is blocked when a living player's box overlaps the box of a player standing there. If every spawn is blocked, use the furthest one. At match start, players spawn in slot order: slot 0 chooses at random from all spawns, and players already spawned count as living enemies for the later slots.
- States: warmup 5 s, playing, results. In warmup, players move but cannot fire or pick up items. In results, the simulation is frozen.

## 9. Bots

**Navigation:** at map load, sample the floor every 32 units and keep every standing position, including stacked floors. Link neighbours by walk (up to 18 up), jump (up to 45 up), drop (up to 400 down) or jump pad. Validate walk, jump and drop links with `traceBox`; simulate the jump pad. Search with A\*, cost in seconds. For item scores, run one search with no heuristic from the bot's node: it gives the travel time to every item at once.

**Perception:** a bot knows an enemy's position only if the enemy is within a 120° view (60° to each side of the bot's view direction) and has clear line of sight, or made a sound within 800 units. Sounds give an approximate position, ±64 units. Line of sight is a ray from the bot's eye to the enemy's origin. A sound is a fire, jump, land, pickup or jump pad `GameEvent` caused by that enemy. Memory lasts 5 s. Bots MUST NOT read hidden enemy positions: only the perception code may read other players from `WorldState`.

**Decisions:** every 31 ticks (four times per second), offset by slot so that bots decide on different ticks, choose the goal with the highest score. The score of the current goal is multiplied by 1.15.

| Goal                                       | Score                                               |
| ------------------------------------------ | --------------------------------------------------- |
| Fight visible enemy                        | `0.6 + 0.4 × (health + armor) / 200`, capped at 1.0 |
| Get health                                 | `(100 − health) / 100`, minimum 0                   |
| Get armor                                  | `0.5 × (100 − armor) / 100`, minimum 0              |
| Get rocket launcher or railgun not owned   | 0.7                                                 |
| Get ammo for an owned weapon under 5 shots | 0.5                                                 |
| Chase remembered enemy                     | 0.45                                                |
| Roam                                       | 0.1                                                 |

Divide item scores by `1 + travel seconds / 10`. Skip items that are visibly absent: the bot has line of sight to the item's position inside its view, and the item is not present. Roam travels to a random item position. If a bot moves less than 32 units in 1 s while trying to travel, it MUST pick a new path.

**Fighting:** strafe, changing direction every 0.4–1.2 s. Use rockets from 120 to 700 units, railgun beyond 700, otherwise the machine gun. Fall back to any weapon with ammo. Lead rockets using enemy velocity, and aim at the feet if the enemy is grounded. Do not fire rockets if the predicted impact is within 120 units of the bot.

**Skill [tune]**

| Skill | Reaction | Turn speed | Aim error |
| ----- | -------- | ---------- | --------- |
| 1     | 600 ms   | 180°/s     | 8°        |
| 2     | 450 ms   | 270°/s     | 5°        |
| 3     | 320 ms   | 400°/s     | 3°        |
| 4     | 230 ms   | 600°/s     | 1.8°      |
| 5     | 160 ms   | 900°/s     | 1°        |

Reaction is the delay between first perceiving an enemy and starting to aim and fire at it. Aim error is the standard deviation of a random offset that moves smoothly to a new value every 0.3 s. Default skill is 3.

Bots count ticks and never read the clock. Each bot's generator is seeded from the match seed and its slot, so a headless match repeats exactly.

## 10. Presentation

- **World:** flat-shaded brushes with grid textures generated in code, chosen by material name. One sun with a 2048 shadow map, sky and ground ambient light, up to 16 point lights. Each point light takes its colour and radius from its `light` entity. The sun direction, the sun colour and the two ambient colours are constants in `render`, set in T18.
- **Players:** a robot built from boxes, one colour per player. Code-driven leg and torso motion. No model files.
- **Weapon view:** the current weapon, built from boxes, at the lower right of the first-person view.
- **Items:** one box-built shape and one colour per item type.
- **Effects:** rocket trail, explosion, rail beam, tracers, bullet sparks, hit flash. Pooled, at most 4096 particles.
- **HUD:** health, armor, ammo, crosshair, frag count, time, kill feed, optional speed meter and FPS.
- **Scoreboard:** one row per player, sorted by score, with the player's colour, name and score.
- **Sound:** generated by `tools/gen_sounds.py` as 16-bit 48 kHz WAV. Positional for the world, plus a non-positional hit sound. The WAV files are committed.
- **Font:** one OFL-licensed font, with its licence committed. T11 picks it and records it in `docs/DECISIONS.md`.
- **Settings:** TOML file in the folder returned by `SDL_GetPrefPath`. Invalid values fall back to defaults with a log message.
- **Files:** assets load from the `assets` folder next to the executable (`SDL_GetBasePath`). The build copies `assets/` there.

## 11. Testing

- Unit tests run without a window or audio device.
- `project341 --headless --map arena01 --bots 8 --ticks N --seed S` runs a bot match and prints the hash, kills, stuck events and tick times. A headless match has no frag limit and stops after N ticks. It MUST exit with a non-zero code on an invalid state.
- Invalid state means NaN, a player inside a solid, or a player outside the map.
- The allocation check: the test program replaces global `operator new` with a counting version. The count MUST NOT change across ticks.
- `tools/check_includes.py` runs as a test. It fails on any `#include` that the module table in the ADR forbids.
- Tests that run whole matches (T15, T16) carry the label `slow`. The debug preset skips them; the release preset runs them.
- Timing checks (T04, T12, T16) run in release on the development Mac, and the result is recorded in the ticket. CI does not assert times.
- From T02 on, each ticket's acceptance tests are written before its code (`CLAUDE.md` gives the steps). They live in `tests/acceptance/<ticket>/`, where `<ticket>` is the ticket's file name without `.md`. Each folder builds its own test program, so a test for code that does not exist yet breaks only that program. T01 and T20 have no acceptance tests: T01 creates the test runner, and T20's checks are CI results.
- Debug builds use AddressSanitizer and UBSan on macOS. Windows CI uses AddressSanitizer only.
- Warnings are errors for project code: `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wdouble-promotion` and MSVC `/W4`.
- Until T20 is done there is no CI. Every check runs on the development Mac. The owner builds on Windows by hand with `docs/BUILDING.md`, at least before each OWNER CHECK that names Windows. A ticket's results MUST say that Windows was not verified.

**Command line**

| Flag                           | Meaning                                                         |
| ------------------------------ | --------------------------------------------------------------- |
| `--map NAME`                   | Map to load. Default `arena01`                                  |
| `--bots N`                     | Number of bots: 0–7 in the game, 1–8 headless. Default 3        |
| `--skill K`                    | Bot skill 1–5. Default 3                                        |
| `--seed S`                     | Match seed. Default: taken from the clock when the match starts |
| `--headless`                   | No window or sound. Needs `--ticks N`. Prints the report, exits |
| `--benchmark FILE`             | T19: replay a seeded bot match, write frame times to a CSV file |
| `--screenshot FILE --size WxH` | T11: draw one frame off-screen at that size, save a PNG, exit   |

Until T17 adds the menu, the game starts straight into a match set by these flags. Until T15, bot slots hold idle players that send empty commands.

**Code style and static checks**

Each check gives the same result for the same commit on any machine. Once T20 is done, CI runs all of them and fails on any finding.

| Check                             | Tool                                       | Rule                                                                                                                                                     |
| --------------------------------- | ------------------------------------------ | -------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Formatting                        | clang-format                               | `.clang-format`: LLVM base style, 4-space indent, 100 columns. The `format-check` target fails on any difference; the `format` target rewrites the files |
| Lint                              | clang-tidy                                 | `.clang-tidy`, with every warning an error. Runs in the `lint` preset, on macOS only                                                                     |
| Naming                            | clang-tidy `readability-identifier-naming` | The naming table below                                                                                                                                   |
| Module borders and banned headers | `tools/check_includes.py`                  | The ADR module table. Also no `<chrono>`, `<ctime>`, `<random>` or `<thread>` in `src/sim` and `src/bots`                                                |
| Line endings                      | `.gitattributes`                           | `* text=auto eol=lf`, so a Windows checkout has the same bytes                                                                                           |

clang-tidy check groups: `clang-analyzer-*`, `bugprone-*`, `performance-*`, `modernize-*`, `readability-*`, `cppcoreguidelines-init-variables` and `cppcoreguidelines-pro-type-member-init`. T01 may switch off single checks that fight this plan, and MUST record each one with a reason in `docs/DECISIONS.md`. Only headers under `src/` are checked.

A `NOLINT` comment or a `clang-format off` block MUST name the check and give a reason on the same line.

| Thing                                         | Style                                                     | Example                          |
| --------------------------------------------- | --------------------------------------------------------- | -------------------------------- |
| Type, enum value                              | `CamelCase`                                               | `WorldState`, `EventType::Spawn` |
| Function, method, variable, parameter, member | `camelBack`                                               | `traceBox`, `playerCount`        |
| Constant                                      | `k` + `CamelCase`                                         | `kMaxPlayers`                    |
| Namespace                                     | `lower_case`                                              | `p341`                           |
| Macro                                         | `UPPER_CASE`, prefix `P341_`                              | `P341_ASSET_DIR`                 |
| File                                          | `lower_case`, `.h` and `.cpp`; headers use `#pragma once` | `world_state.h`                  |

`pm_aircontrol` and `pm_autohop` are the names shown in the tuning panel. The struct fields are `airControl` and `autoHop`.

## 12. Tickets

Create the ticket files (section 13) before T01 starts. `docs/DECISIONS.md` already exists then; T01 keeps it. Do the tickets in order unless dependencies allow otherwise. A dependency is met only when its status is `done`. Every ticket also reads the ADR. **OWNER CHECK** means a person must play and approve. An **OWNER** line is an action for the owner; it does not block `done`.

### Milestone 1: Foundation

**T01 Project setup**

- Depends on: none. Read: 1, 2, 3, 11.
- Do: folders, CMake presets `debug` and `release`, pinned dependencies, module libraries, the generated name header from section 1, one sample test, a test program for each folder under `tests/acceptance/`, `tools/check_includes.py`, `docs/DECISIONS.md`, `docs/BACKLOG.md`, `docs/BUILDING.md` (prerequisites and the configure, build, test and run commands for macOS and Windows), `.gitignore`, `.gitattributes`, `.editorconfig`, `.clang-format`, `.clang-tidy`, the `format` and `format-check` targets, the `lint` preset.
- Accept: a clean checkout configures, builds and passes tests using only the commands in `CLAUDE.md`. Adding an SDL include to `src/sim` fails the build. Adding a `render` include to `src/sim` fails `ctest`. A badly formatted file fails `format-check`. A variable named `Bad_Name` fails the `lint` build. `#include <chrono>` in `src/sim` fails `ctest`. Changing the display name in CMake changes it everywhere after a rebuild. With the commands in `CLAUDE.md`, a test program under `tests/acceptance/` that does not compile fails `ctest`, and every other test still builds and passes.
- OWNER: build and run the tests on the Windows PC with `docs/BUILDING.md`, and report the result.

**T02 Window, input and main loop**

- Depends on: T01. Read: 1, 4, 5, 11.
- Do: SDL3 window, OpenGL 4.1 context, fixed-step loop, raw mouse, `UserCmd` creation, fullscreen toggle, ImGui overlay with frame and tick times, parsing of the `--map`, `--bots`, `--skill` and `--seed` flags.
- Accept: loop logic is unit tested with a fake clock that returns absolute timestamps, with frame `i` at `round(i × 1e9 / fps)` ns: 1 s gives 125 ticks at 30, 60 and 1000 FPS; a 1 s stall runs 10 ticks; a short button press is not lost.

### Milestone 2: Movement

**T03 Map loading**

- Depends on: T01. Read: 5, 7.
- Do: Valve 220 parser, brush faces, entities, `gen_arena01.py`, committed `arena01.map`.
- Accept: a box gives 6 faces and 8 vertices; a ramp gives correct normals; broken files return an error with a line number and do not crash; arena01 has 8 spawns and 12 items.

**T04 Collision**

- Depends on: T03. Read: 7.
- Do: `traceBox`, bevel planes, grid.
- Accept: tests for floor, wall, ramp, edge, corner, zero-length and start-in-solid traces. Grid and brute force give the same result for 100,000 seeded random traces. Average trace under 5 µs in release.

**T05 Player movement**

- Depends on: T04. Read: 3, 5, 6, 7, 11.
- Do: `World`, movement tick, crouch, jump pads, state hash.
- Accept: every row in the section 6 test table; an 18-unit step is climbed and a 19-unit step is not when walking; a player holding forward walks up ramps A and B onto the walkways; the jump pad requirement in section 7 holds from all four sides of the pad; 100,000 ticks of random input cause no invalid state; two equal runs give equal hashes; no allocation in `tick`.

**T06 World rendering and camera**

- Depends on: T02, T05. Read: 4, 5, 6, 7, 10.
- Do: brush renderer, grid textures, basic light, first-person camera, interpolation, live tuning panel for movement, speed meter.
- Accept: arena01 renders with no OpenGL errors in a debug run; brushes are drawn in at most 20 draw calls.
- OWNER CHECK: the mouse feels direct on macOS and Windows; walking, strafe-jumping, ramps and the jump pad feel right. **Do not start Milestone 3 until this is approved.**

### Milestone 3: Combat

**T07 Weapons and damage**

- Depends on: T05. Read: 7, 8.
- Do: three weapons, switching, projectiles, splash, knockback, armor, death.
- Accept: a test for every rule in the section 8 combat list; a rocket fired at the feet while jumping gives more height than a jump alone; walls block splash; the railgun hits two players in line.

**T08 Items and match rules**

- Depends on: T07. Read: 7, 8.
- Do: pickups, respawns, spawn selection, scoring, match states.
- Accept: a test for each item, limit and timer; no spawn overlaps a player; ties continue past the time limit.

**T09 Combat visuals**

- Depends on: T06, T08. Read: 10.
- Do: robots, weapon view, item shapes, all effects in section 10.
- Accept: effects come only from `GameEvent`, except the rocket trail, which is drawn from `projectiles`; 4096 particles cause no allocation; the particle limit is never exceeded.
- OWNER CHECK: hits and explosions are easy to read.

**T10 Sound**

- Depends on: T02, T08. Read: 10.
- Do: sound generator, playback, positional audio, volume control.
- Accept: every event type has a sound or a listed reason for none; the game still runs with no audio device.
- OWNER CHECK: direction is clear and nothing is irritating.

**T11 HUD**

- Depends on: T08, T06. Read: 10, 11.
- Do: all HUD items, the scoreboard on Tab, and `--screenshot`.
- Accept: a unit test proves that every HUD element stays on screen at 1280×720, 1920×1080, 2560×1440 and 3440×1440; screenshots at those sizes are committed under `docs/tickets/T11/`.

### Milestone 4: Bots

**T12 Navigation**

- Depends on: T05, T06. Read: 7, 9.
- Do: graph generation, link checks, A\*, debug drawing.
- Accept: a path exists from every spawn to every item; no link passes through a solid; generation takes under 2 s in release; a path search takes under 1 ms.

**T13 Bot movement**

- Depends on: T12. Read: 9.
- Do: path following through `UserCmd`, jumps, drops, jump pad, stuck recovery.
- Accept: one bot reaches every item from every spawn within 30 s each; fewer than 1 stuck event per bot per 5 minutes.

**T14 Perception and decisions**

- Depends on: T08, T13. Read: 9.
- Do: sight, hearing, memory, goal scoring.
- Accept: a bot does not react to a silent enemy behind it or behind a wall; memory expires at 5 s; a test covers each goal.

**T15 Aiming and fighting**

- Depends on: T07, T14. Read: 9, 11.
- Do: turn limits, aim error, reaction time, weapon choice, strafing, rocket leading, the headless match loop that its match test uses.
- Accept: turn speed never exceeds the skill limit; in 20 seeded 1v1 headless matches of 75,000 ticks each, skill 5 has the higher score at least 18 times, and a tie does not count.
- OWNER CHECK: skill 3 is a fair and believable opponent.

**T16 Headless matches**

- Depends on: T15. Read: 11.
- Do: headless command, a `slow` match test with 8 bots for 75,000 ticks on 3 seeds that checks invalid state, kills and hashes.
- Accept: no invalid state; at least 20 kills in total per match; equal seeds give equal hashes on the same build; 99% of ticks at or under 1.0 ms in release on the development Mac.

### Milestone 5: Release

**T17 Menus and settings**

- Depends on: T09, T10, T11, T15. Read: 4, 9, 10, 11.
- Do: main menu, pause, results, bot count and skill, key binding, mouse, FOV, volume, video settings, saved file.
- Accept: settings survive a restart; a corrupt file loads defaults; the whole menu works with keyboard and with mouse.

**T18 Lighting pass**

- Depends on: T09, T17. Read: 7, 10.
- Do: shadow map, ambient light, point lights, quality levels low and high, the quality entry in the video settings menu.
- Accept: low quality turns shadows off; no OpenGL errors.
- OWNER CHECK: players stay easy to see everywhere.

**T19 Performance pass**

- Depends on: T16, T17, T18. Read: 1, 4, 11.
- Do: benchmark mode that replays a seeded bot match and writes frame times to CSV; fix the largest measured costs only.
- Accept: benchmark numbers before and after are in the ticket; no gameplay test changes.
- OWNER CHECK: the frame target in section 1 is met on the owner's Windows PC.

**T20 Continuous integration**

- Depends on: T19. Read: 2, 11.
- Do: GitHub Actions for macOS and Windows, debug and release. Upload a Windows release zip with the `.exe` and `assets/`. Link the MSVC runtime statically. Cache the dependency builds: macOS runner minutes are billed at about ten times the Linux rate. One macOS job also runs `format-check` and the `lint` build. The release jobs run the T16 match test.
- Accept: all jobs green. The zip contains no debug DLL dependency.
- OWNER: make the CI checks required on `main`, if the GitHub plan allows it.

**T21 Release build**

- Depends on: T19, T20. Read: 1, 2.
- Do: version number, icon written by `tools/gen_icon.py` (standard library only), crash log (its design is agreed with the owner when the ticket starts), `THIRD_PARTY.md`, player `README.md`, tagged Windows zip and macOS app zip from CI. Code signing costs money, so the macOS app is ad-hoc signed and not notarized, and the Windows exe is unsigned; the player `README.md` explains how to open them.
- Accept: tagging a commit produces both zips; every dependency and font licence is listed.
- OWNER CHECK: the zip runs on a Windows PC with no developer tools.

## 13. Ticket file format

One file per ticket: `docs/tickets/T01-project-setup.md`.

```
# T01 Project setup
Status: todo | in-progress | blocked | needs-owner-check | done
Depends on:
Read: PLAN sections
## Do
## Do not
## Files expected to change
## Test scenarios
Folder: tests/acceptance/<ticket>/
Run: the command that runs them
the test table from `/core:write-test-scenarios`
## Acceptance checks
- [ ] check, with the exact command that proves it
- [ ] OWNER CHECK: what the owner must approve
OWNER: an action for the owner
## Results
commands run, output summary, commit
```

`blocked` means the ticket waits for an owner answer. An `OWNER CHECK` is the last checkbox under Acceptance checks, and an `OWNER` line is plain text below it. `Test scenarios` holds the block that `/core:write-test-scenarios` records; T01 and T20 write `none` there.

When splitting this plan, copy requirements word for word. Do not add, merge, drop or reinterpret them.
