# Project 341: implementation plan

This file is `docs/PLAN.md`. It holds scope, values, formulas and tickets. The structure of the code (modules, contracts, data flow) is in `docs/adr/0001-architecture.md`, called "the ADR" below. Both are binding. MUST and MUST NOT are strict requirements. Values marked **[tune]** are starting values that only the owner may change after playtesting. Text marked **[draft Dn]** is Claude's answer to a question the owner has not answered yet. It becomes binding when the owner approves it; the mark is then removed and the answer becomes a numbered decision in `docs/DECISIONS.md`. No draft is left: the owner approved the last one, D15, the layout of `arena01` (section 7), at the T09 gate (decision 232).

## 1. Goal and scope

A fast first-person team shooter with Quake-style movement. Move like Quake to reach a position; shoot like Valorant once there. One player and four bots fight five bots in rounds on one map.

**In scope for v1:** 5v5 round elimination with the zone, 12 characters, the base weapon, a draft with 1 ban per team, 1 human plus 9 bots, one map, HUD, menu, settings, sound, Windows and macOS builds.

**Out of scope for v1:** networking, hosting, accounts, respawn modes, pickups, minimap, commander bot logic, bot skill-only routes, recoil patterns, wall penetration, armor, scope art, more maps, replays, crouch-sliding, water, fall damage, baked lighting, a level editor, controller support, mod support.

**Targets**

| Item                 | Requirement                                                                                                                          |
| -------------------- | ------------------------------------------------------------------------------------------------------------------------------------ |
| Main platform        | Windows 10/11, x64                                                                                                                   |
| Development platform | macOS on Apple Silicon                                                                                                               |
| Frame time           | 99% of frames at or under 4.17 ms (240 FPS), 1920×1080, 10 players (benchmark: 10 bots, camera on slot 0), on the owner's Windows PC |
| Simulation           | 99% of ticks at or under 1.0 ms with 10 players                                                                                      |
| Memory               | No heap allocation in `World::tick` after map load                                                                                   |
| Cost                 | Free tools and assets only                                                                                                           |

For the simulation target, a tick means the thinking of all bots plus one `World::tick`.

**Players and teams**

- There are 10 player slots, `kMaxPlayers = 10`. Team A is slots 0–4 and team B is slots 5–9. With a smaller `teamSize`, the first `teamSize` slots of each team are active.
- In the game, slot 0 is the human and bots fill the other active slots. A headless run has no human, so every active slot is a bot.
- A team is not a map side. The map has side 0 and side 1 (section 7); section 8 says which team starts on which side.

**Terms**

| Term       | Meaning                                                                                  |
| ---------- | ---------------------------------------------------------------------------------------- |
| Skill      | A character ability (section 14). Never the level of a bot                               |
| Difficulty | The level of a bot, 1–5 (section 9). The command line options keep the name `--skill`    |
| Round      | One game round, from freeze to round end. A round ends when its result is decided and the phase becomes `RoundEnd`. Ammunition is counted in shots, not in rounds  |
| Character  | 3 skills plus 1 signature weapon (section 14)                                            |
| Draft      | The ban and pick phase before a match (section 15). Not the same as a **[draft Dn]** mark   |

**Name:** the code name is `project-341`. It is temporary.

| Use                                 | Value                                |
| ----------------------------------- | ------------------------------------ |
| Repository and CMake project        | `project-341`                        |
| Executable                          | `project341`                         |
| Window title                        | `Project 341` and the version        |
| Version                             | `0.1.0`                              |
| C++ namespace                       | `p341`                               |
| Settings folder (`SDL_GetPrefPath`) | org `project-341`, app `project-341` |

The display name, executable name, settings folder and version MUST be defined once in CMake and passed to the code through a generated header. MUST NOT hard-code them anywhere else. The namespace stays `p341` even if the game is renamed.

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
| Fonts, images | stb_truetype, stb_image_write, stb_image                                           |
| Models        | cgltf, `.glb` files (glTF 2.0 binary)                                              |
| Config        | toml++                                                                             |
| Tests         | doctest                                                                            |
| CI            | GitHub Actions, private repository for now                                         |

Dependencies MUST come from CMake `FetchContent`, pinned to an exact release tag or commit. T01 picks the newest stable release of each and records it in `docs/DECISIONS.md`. Nothing newer than OpenGL 4.1 is allowed, because macOS stops there.

- glad is the one exception to `FetchContent`: its generated files are committed, and T01 records the generator settings.
- Third-party code is built as static libraries with warnings off, so the game is one executable with no DLLs.
- OpenGL 4.1 has no debug callback. Debug builds call `glGetError` after every OpenGL call (glad's debug build does this). They log each error as a line that contains `GL error`.
- MUST NOT enable fast-math (`-ffast-math`, `/fp:fast`): it breaks the determinism rule.
- `stb_image` reads the images of the textures and of the sky, and the images inside a model file. `stb_image_write` saves screenshots. The grid textures are still generated in code.
- cgltf reads the model files. T49 adds it and records the pin.
- Blender is a tool, not a dependency. The scripts under `tools/blender/` build the model files and the sky images from the downloaded packs. They run on the development Mac only, and their results are committed. CI never runs Blender. T46 records the Blender version.
- clang-format and clang-tidy are tools, not dependencies. Both come from one LLVM major version, installed with Homebrew as `llvm@N`. T01 picks N and records it, and CI installs the same N, so the Mac and CI run the same tools.

## 3. Architecture

`docs/adr/0001-architecture.md` is the full design: folder layout, module table, core types, the main loop and the rules. Every ticket reads it. In short:

- Eight modules, each a static library: `core`, `map`, `sim`, `bots`, `render`, `audio`, `ui`, `app`. Dependencies point one way, and a forbidden include fails the build or the tests.
- `sim` is a deterministic simulation. The world changes only through `World::tick`, which takes one `UserCmd` per player slot.
- Humans and bots act only through `UserCmd`. Bots get no other power over the world.
- `render`, `audio` and `ui` read the `WorldState` and react to `GameEvent`. The simulation never calls them.
- Characters, skills and weapons are data tables in `sim` (sections 8 and 14). The draft (section 15) is a set of pure functions outside `World`.
- Tests set up state through `World::restoreState` (section 11). Only tests and tools may call it.

## 4. Main loop

- Simulation runs at 125 Hz, `dt = 0.008` seconds. Rendering is independent. Keep the time accumulator in integer nanoseconds, so that 1 s is exactly 125 ticks.
- Each frame: read input, update view angles, run due ticks, draw, swap. After each tick, pass its events to render, audio and ui before the next tick runs. The ADR, section 7, gives every step.
- Run at most 10 ticks per frame and drop any remaining time.
- Draw positions interpolated between the last two states. The local player's view angles MUST use the newest mouse input with no interpolation or smoothing.
- A button pressed and released between two ticks MUST still count as pressed for one tick.
- Mouse: SDL relative mode, no acceleration. Degrees turned = counts × sensitivity × 0.022. Moving the mouse right lowers yaw; moving it up raises pitch.
- The mouse is released while the debug overlay is open, while the window has no focus, and in a menu or pause.
- Defaults: vsync off, frame limit 250, sensitivity 3.0, horizontal FOV 100 at 16:9. Other aspect ratios keep the vertical FOV that this gives.
- Default keys: W, A, S and D move, Space jumps, Left Ctrl crouches, the left mouse button fires, Tab shows the scoreboard, Esc pauses, Alt+Enter toggles fullscreen, F1 toggles the debug overlay and its panels.
- Default keys for the new inputs: Left Shift walks, R reloads, the right mouse button zooms, 1 selects the base weapon and 2 the signature weapon, Q uses the Movement skill, E the Control skill and F the Protect skill.
- While the human is dead, the fire key cycles the spectated teammate and the jump key fast-forwards. These two are not actions of their own, so they have no key binding.
- `UserCmd` buttons: fire, jump, crouch, walk, reload, zoom and the three skills. Crouch wins over walk when both are held.
- Fast-forward: while it is on, each frame adds four times the elapsed time to the accumulator. The limit of 10 ticks per frame stays. It ends by itself when the round ends.

## 5. Coordinates

- 1 unit is about 1 inch. Z is up. Yaw 0 faces +X and increases counter-clockwise. Positive pitch looks up, clamped to ±89°.
- `forward = (cos p·cos y, cos p·sin y, sin p)`, `right = (sin y, −cos y, 0)`.
- Player box relative to origin: min (−15, −15, −24), max (15, 15, 32). Crouched max Z is 16.
- Eye height above origin: 26 standing, 12 crouched. A player standing on floor height `h` has origin Z = `h + 24`.

**Hit volumes**

Movement collision uses the player box only. Shots use two volumes, both relative to the origin:

| Volume   | Standing                       | Crouched                      |
| -------- | ------------------------------ | ----------------------------- |
| Body box | the player box                 | the crouched player box       |
| Head box | min (−7, −7, 18), max (7, 7, 32) **[tune]** | min (−7, −7, 2), max (7, 7, 16) |
| Leg split | Z = −2 **[tune]**             | Z = −18                       |

- The head box is a separate, narrower box inside the top of the body box. Section 8 says which one a shot hits.
- The legs are the part of the body box below the leg split.
- Crouch lowers the head box and the leg split by 16, together with the top of the body box.

## 6. Movement

| Constant                          | Value                       |
| --------------------------------- | --------------------------- |
| Gravity                           | 800                         |
| Max speed                         | 320                         |
| Crouch speed factor               | 0.25                        |
| Walk speed factor                 | 0.5 **[tune]**              |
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

These values live in one `MoveTuning` struct, so the T08 tuning panel can change them between ticks. The panel exists in every build and opens with the debug overlay key. Its values are never saved: the owner writes final values into this table. `pm_autohop` and `pm_aircontrol` are decided at the movement gate, T09.

`MoveTuning` stays one global struct. A Movement skill never edits it: section 14 lists the per-player factors that such a skill puts on gravity, air acceleration and max speed. With no active skill every factor is 1.

**Order inside one movement tick**

1. Update crouch. Standing up requires free space, clear of the map and of other players (section 7).
2. Ground check: trace 0.25 units down. Grounded if it hits a normal with Z ≥ 0.7. Not grounded if velocity Z > 0 and `dot(velocity, normal) > 10`.
3. If grounded and jump is pressed: velocity Z = 270, become airborne. Without autohop, jump must be released before it works again.
4. If still grounded: apply friction, then ground acceleration, then slide along the ground plane keeping speed.
5. If airborne: no friction. Apply air acceleration, then optional air control.
6. Move with step-and-slide. When airborne, the move uses the gravity formula. Repeat the ground check.

Jumping comes before friction, so a jump on the landing tick keeps full speed. This is required for strafe-jumping.

A fall can end above the ground but within the 0.25 units of the ground check, so that step 6 does not hit it. When the ground check makes an airborne player grounded, it moves the player down to the end of its trace. If the velocity points into the ground plane, it also applies the clip formula. Without this, step 4 would turn the fall speed into horizontal speed. In step 4, a player whose horizontal velocity is zero after the acceleration gets zero velocity.

**Formulas**

```
friction:   speed = length(v); if speed < 1: v.xy = 0
            else v *= max(speed - max(speed, 100) * 6 * dt, 0) / speed

wish:       wishvel = forward_flat * cmd.forward + right * cmd.right
            wishdir = normalize(wishvel), or zero if wishvel is zero
            wishspeed = 320 * max(|cmd.forward|, |cmd.right|)
            if crouched and grounded: wishspeed *= 0.25
            else if walk held and grounded: wishspeed *= 0.5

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

**Walk and footsteps**

- Walk is one `UserCmd` button. Crouch wins if both are held. Walk changes the wish speed on the ground only, like crouch.
- A `Footstep` event is emitted for every 96 units **[tune]** that a player travels on the ground at a horizontal speed above 160, the walk speed. The code compares with the walk speed plus 0.01, so the rounding of a player that holds the walk speed makes no footstep. Travel while walk is held or while the player is crouched does not count, at any speed, so walking and crouching are silent.
- In the freeze phase, movement and jump are ignored; view angles still apply (section 8).

**Required test results on flat ground**

| Test                                                | Expected                 |
| --------------------------------------------------- | ------------------------ |
| Rest to 320                                         | 19 ticks, ±1             |
| 320 to rest                                         | 45 ticks, ±1             |
| Jump height                                         | 45.56 units, ±0.1        |
| Jump duration                                       | 85 ticks, ±1             |
| 60 airborne ticks at the best strafe angle from 320 | speed 447.6, ±1%         |
| Landing and jumping on the same tick                | no horizontal speed lost |
| Holding forward and walk                            | steady speed 160, ±1     |

For the strafe test, each tick set the angle between velocity and wishdir to `acos(317.44 / speed)`. Speed is horizontal speed. 317.44 is `320 − 1 × 0.008 × 320`: at this angle the full air acceleration is still added, which gives the fastest gain.

## 7. Maps and collision

- Maps are TrenchBroom `.map` files in Valve 220 format, loaded directly at startup. Each face line gives three points; the plane normal is `normalize(cross(p3 − p1, p2 − p1))` and points out of the brush. The face's texture name is its material.
- A brush is a convex solid made of planes. Build its faces by clipping large polygons against the other planes.
- Collision is a swept axis-aligned box against brushes, by pushing each plane out by the box size. Add bevel planes: the six axis planes of each brush's bounds, plus planes from brush edge × world axis. Without these, players catch on ramps.
- Stop traces 0.03125 units before the surface.
- A box that is behind a plane of a brush by at most 0.01 units touches the brush there and is not inside it. A move further into that plane stops at fraction 0 with the normal of the plane, and a move away from it is free. Without this, rounding can put a player just inside a ramp, and it never moves again. The rule is for brushes only, not for player boxes.
- Use a uniform grid with 128-unit cells to find nearby brushes. Exception: when a map needs more than 2^20 cells, or more than 2^22 brush entries in all cells together, the cell size doubles until the grid fits.
- A zero-size box is a ray. Line-of-sight checks and instant-hit shots use it.
- `traceBox` tests the map only. Movement also tests the boxes of the other living players (below). Shots also test the hit volumes of living enemies (section 8).

```cpp
struct Trace { float fraction; glm::vec3 end, normal; int brush; bool startSolid; };
Trace traceBox(const MapData&, glm::vec3 from, glm::vec3 to, glm::vec3 mins, glm::vec3 maxs);
```

**Trace results**

| Case                 | `fraction` | `end`                                            | `normal`         | `brush`         | `startSolid` |
| -------------------- | ---------- | ------------------------------------------------ | ---------------- | --------------- | ------------ |
| No hit               | 1          | `to`                                             | zero             | −1              | false        |
| Hit                  | 0 ≤ f < 1  | the stop point, 0.03125 units before the surface | the plane normal | the brush index | false        |
| Start inside a brush | 0          | `from`                                           | zero             | that brush      | true         |
| `from` equals `to`   | 1          | `from`                                           | zero             | −1              | false        |

"Inside a brush" means more than 0.01 units behind every plane of it. A zero-length trace that starts inside a brush gives the "start inside a brush" row.

**Player collision**

- Every living player blocks the movement of every other living player, teammates included. A blocking player box behaves like map geometry: a player slides along its sides and can stand on top of it. Nobody is pushed.
- Standing on a teammate's head (boosting) is legal. A player on top of another player is grounded. The upper player is not carried: when the lower player moves away, the upper player falls.
- Players move in slot order, each against the current positions of the others.
- Overlap is never created. Teleports, standing up from a crouch and jump-pad landings trace against player boxes. A blocked teleport stops short; a blocked stand-up stays crouched.
- If two players overlap anyway, they do not block each other until they are fully apart.
- Dead players block nothing. Knockback and pull use the same traces.

**Entities**

| Class             | Keys                                                 | Allowed in one map |
| ----------------- | ---------------------------------------------------- | ------------------ |
| `worldspawn`      | none                                                 | 1                  |
| `spawn`           | `origin`, `angle`, `side` (0 or 1)                   | 0 to 5 per side    |
| `zone`            | brush volume                                         | 0 or 1             |
| `lane`            | `origin` (floor position, midpoint of an outer lane) | 0 or 2             |
| `trigger_push`    | brush volume, `target`                               | any                |
| `target_position` | `origin`, `targetname`                               | any                |
| `light`           | `origin`, `color`, `radius`                          | 0 to 16            |
| `detail`          | brush volume                                         | any                |
| `prop`            | `origin`, `angle`, `model`                           | 0 to 256           |

- `side` names a map side, not a team. The spawn index of a spawn point is its position among the spawn points of its side, in file order, starting at 0.
- The `zone` brush is not solid. It is drawn with its material, so the zone is visible. A player is in the zone when the player box overlaps the volume.
- The map has three lanes. Lane 0 and lane 2 are the outer lanes: their midpoints are the first and the second `lane` entity in the file. Lane 1 is the middle lane, and its target is the zone. Bots and the balance test use these points; the simulation does not.
- `light`: `color` is three integers 0–255 (red, green, blue) separated by spaces. `radius` is in units; the light reaches zero at that distance. Inside the radius the light falls with `(1 − d / radius)²`. A point light casts no shadow.
- Materials are `floor`, `wall`, `trim`, `panel`, `plate`, `hazard`, `dark`, `pad`, `zone`, `sky` and `clip`. An unknown name draws as `wall` with a log message.
- A `sky` face blocks movement but is not drawn and casts no shadow. Without it, the ceiling would shade the whole map from the sun.
- A `clip` face is as a `sky` face: it blocks movement, is not drawn and casts no shadow. A prop stands where it is.
- A `detail` brush is not solid. It is drawn with its material and casts a shadow, as a solid brush does.
- `prop`: `model` names the file `assets/models/props/<model>.glb`. `angle` is the yaw in degrees and a multiple of 90. A prop is drawn and is not solid: `sim` and `bots` do not read it. The limit of 256 is **[tune]**.
- A `trigger_push` brush is not solid. It is drawn with its material, so the pad is visible.
- There are no pickups in v1.

**Map errors**

A map may hold fewer entities than a match needs, so that test maps stay small. `loadMap` MUST return an error for:

- no `worldspawn`, or more than one;
- a `spawn` whose `side` is not 0 or 1, or more than 5 spawn points on one side;
- two spawn points whose boxes are too close: the gap `max(|dx|, |dy|) − 30` is under 16 units **[tune]**;
- more than one `zone`, or a `lane` count other than 0 or 2;
- more than 16 `light` entities;
- more than 256 `prop` entities, a `prop` with no `model`, or a `prop` whose `angle` is not a multiple of 90;
- a `trigger_push` whose `target` names no `target_position`;
- a jump pad that breaks the target rule below.

An entity of an unknown class is not an error: it is skipped with a log message.

`World::load` MUST return an error when a side has fewer spawn points than `teamSize`, or when the zone is on (section 8) and the map has no `zone`. With `solo`, it needs one spawn point on side 0 only and ignores `teamSize`.

**Jump pad:** player origin at touch is `p`, target is `t`. `time = sqrt((t.z − p.z) / 400)`, vertical velocity = `800 × time`, horizontal velocity = horizontal offset / time. This replaces the player's velocity, so the target is the top of the arc. A player touches the pad when the player box overlaps the volume. While that lasts, recompute every tick; emit the jump pad event on the first tick only. With a gravity factor, 800 and 400 are multiplied by it. `loadMap` MUST return an error unless the target Z is greater than the volume's maximum Z + 24, so that `t.z − p.z` is always positive.

### The map: `arena01`

`tools/gen_arena01.py` writes `assets/maps/arena01.map` from these tables, and `arena01.rules.toml` beside it for the measured rules below. The layout is **[tune]**: Claude drafted it, and the owner approved it at the T09 gate (decision 232).

The interior is 4096 × 3072 × 640: X from −2048 to 2048, Y from −1536 to 1536. Side 0 is west (−X) and side 1 is east.

- **Spawn rooms** at the west and east ends, 448 × 768 each. Each has one door, 320 wide, into a lobby: a corridor 192 wide that runs north–south and opens into both outer lanes.
- **Outer lanes:** the north lane and the south lane, each 640 wide, run the full length between the lobbies. Two staggered baffles in each lane break the long sight line.
- **Middle lane:** the court, 1536 × 896, around the zone room. It is closed toward the spawn rooms: a door there would put the zone about 1700 units from a spawn, under the 2400 minimum. Players reach it through four cross-connectors, 192 wide, at one third and two thirds of the length.
- **Zone room:** 512 × 512 inside, with four doors of 128 at the corners and plus-shaped cover in the middle. The zone volume is 256 × 256 × 128 at the centre.
- **Upper level** at height 192: one catwalk with a ramp in each outer lane.
- **Ledge classes:** four crates 40 high in the outer lanes (a jump), two blocks 96 high in the court (only with a teammate boost), the south shelf 192 high (only with a Movement skill), the north shelf 320 high (only with the jump pad or a Movement skill).
- The full-height walls, the catwalks, the boost blocks and the crates map onto themselves under a half turn about the centre, so both sides walk equal distances. The two shelves and the jump pad differ between north and south, so the map is balanced but not symmetric.

Materials of the layout: ceiling `sky`, floor `floor`, jump pad `pad`, zone `zone`. Each ramp is one wedge brush. Every other solid brush takes its material from the dressing.

**Dressing** (decisions 778 and 783). The dressing changes what the map looks like and never where a player can stand, move or shoot: every solid brush keeps its planes. It is **[tune]**, and its tables are in `tools/gen_arena01.py`, not in this document: the material of each solid brush (`wall`, `trim`, `panel`, `plate`, `hazard`, `dark` or `clip`), the `detail` brushes and the props. The generator checks these rules:

- A solid brush with the material `clip` has exactly one prop. The bounds of that prop lie within 4 units **[tune]** of the bounds of the brush on every side. The four crates of the outer lanes are `clip` brushes.
- Every other prop and every `detail` brush is decoration: every corner of its bounds lies at most 12 units **[tune]** from a solid brush that is not `sky`. The box of a player reaches 15 units from its centre, so a decoration never reaches the eye of a player.
- The dressing maps onto itself under a half turn about the centre, as the layout does.

The lights are **[tune]**. Z 0 is the floor. The list maps onto itself under a half turn of the map, so both sides get the same light.

| # | Place | Origin | Colour | Radius |
| --- | --- | --- | --- | --- |
| 1 | West spawn room | -1824, 0, 256 | 255 232 200 | 768 |
| 2 | East spawn room | 1824, 0, 256 | 255 232 200 | 768 |
| 3 | West lobby, north | -1440, 448, 224 | 255 232 200 | 640 |
| 4 | West lobby, south | -1440, -448, 224 | 255 232 200 | 640 |
| 5 | East lobby, north | 1440, 448, 224 | 255 232 200 | 640 |
| 6 | East lobby, south | 1440, -448, 224 | 255 232 200 | 640 |
| 7 | Connector, north-west | -672, 672, 224 | 255 244 232 | 512 |
| 8 | Connector, north-east | 672, 672, 224 | 255 244 232 | 512 |
| 9 | Connector, south-west | -672, -672, 224 | 255 244 232 | 512 |
| 10 | Connector, south-east | 672, -672, 224 | 255 244 232 | 512 |
| 11 | Zone room, north-east | 160, 160, 192 | 216 232 255 | 448 |
| 12 | Zone room, north-west | -160, 160, 192 | 216 232 255 | 448 |
| 13 | Zone room, south-west | -160, -160, 192 | 216 232 255 | 448 |
| 14 | Zone room, south-east | 160, -160, 192 | 216 232 255 | 448 |

| Shell      | Min               | Max              |
| ---------- | ----------------- | ---------------- |
| Floor      | −2064, −1552, −16 | 2064, 1552, 0    |
| Ceiling    | −2064, −1552, 640 | 2064, 1552, 656  |
| West wall  | −2064, −1552, 0   | −2048, 1552, 640 |
| East wall  | 2048, −1552, 0    | 2064, 1552, 640  |
| South wall | −2048, −1552, 0   | 2048, −1536, 640 |
| North wall | −2048, 1536, 0    | 2048, 1552, 640  |

| Full-height part (Z 0 to 640) | X              | Y              |
| ----------------------------- | -------------- | -------------- |
| West end wall, north          | −2048 to −1536 | 384 to 1536    |
| West end wall, south          | −2048 to −1536 | −1536 to −384  |
| West door wall, north         | −1600 to −1536 | 160 to 384     |
| West door wall, south         | −1600 to −1536 | −384 to −160   |
| West block                    | −1344 to −768  | −896 to 896    |
| East end wall, north          | 1536 to 2048   | 384 to 1536    |
| East end wall, south          | 1536 to 2048   | −1536 to −384  |
| East door wall, north         | 1536 to 1600   | 160 to 384     |
| East door wall, south         | 1536 to 1600   | −384 to −160   |
| East block                    | 768 to 1344    | −896 to 896    |
| North mid block               | −576 to 576    | 448 to 896     |
| South mid block               | −576 to 576    | −896 to −448   |
| North baffle A                | −320 to −192   | 896 to 1280    |
| North baffle B                | 192 to 320     | 1152 to 1536   |
| South baffle A                | 192 to 320     | −1280 to −896  |
| South baffle B                | −320 to −192   | −1536 to −1152 |
| Zone wall, north              | −288 to 128    | 256 to 288     |
| Zone wall, east               | 256 to 288     | −128 to 288    |
| Zone wall, south              | −128 to 288    | −288 to −256   |
| Zone wall, west               | −288 to −256   | −288 to 128    |
| Zone cover, east–west arm     | −128 to 128    | −32 to 32      |
| Zone cover, north arm         | −32 to 32      | 32 to 128      |
| Zone cover, south arm         | −32 to 32      | −128 to −32    |

| Lower part            | X             | Y              | Z          |
| --------------------- | ------------- | -------------- | ---------- |
| North catwalk         | −1152 to −320 | 1408 to 1536   | 176 to 192 |
| South catwalk         | 320 to 1152   | −1536 to −1408 | 176 to 192 |
| North shelf           | −192 to 192   | 896 to 1280    | 304 to 320 |
| South shelf           | −192 to 192   | −1088 to −896  | 176 to 192 |
| West boost block      | −768 to −640  | −96 to 96      | 0 to 96    |
| East boost block      | 640 to 768    | −96 to 96      | 0 to 96    |
| Crate, north lane west | −960 to −896 | 1088 to 1216   | 0 to 40    |
| Crate, north lane east | 896 to 960   | 1216 to 1344   | 0 to 40    |
| Crate, south lane west | −960 to −896 | −1344 to −1216 | 0 to 40    |
| Crate, south lane east | 896 to 960   | −1216 to −1088 | 0 to 40    |

- North ramp: X −1536 to −1152, Y 1408 to 1536, height 0 at X −1536 rising to 192 at X −1152.
- South ramp: X 1152 to 1536, Y −1536 to −1408, height 0 at X 1536 rising to 192 at X 1152.
- Jump pad: volume (−64, 1408, 0) to (64, 1536, 8), target (0, 1248, 392). The player MUST land on the north shelf and come to rest on it with no input, from the west, south and east sides of the pad. The north side of the pad is the wall.
- Zone: volume (−128, −128, 0) to (128, 128, 128).
- Lane points: (0, 1216, 0) for lane 0 and (0, −1216, 0) for lane 2.
- The shelves float by design: only the wall behind them supports them.
- No crate stands in the court: a fast jump from a crate 40 high would reach a boost block.

| Side | Spawn index 0 to 4: origin               | Angle |
| ---- | ---------------------------------------- | ----- |
| 0    | X −1920; Y 0, 64, −64, 128, −128; Z 24   | 0     |
| 1    | X 1920; Y 0, −64, 64, −128, 128; Z 24    | 180   |

**Measured rules.** These MUST hold for `arena01`; T18 checks them with navigation data. A path length is the length of the navigation path of section 9; that is the binding number. `MapData` does not hold the spawn rooms, the zone doors or the main routes, so `gen_arena01.py` writes them to `arena01.rules.toml`: the boxes of the two spawn rooms, the four zone door points and the gap of every main route. Only the T18 test reads that file.

| Rule                                                                                                              | Value                |
| ----------------------------------------------------------------------------------------------------------------- | -------------------- |
| Shortest path from spawn index 0 to the zone                                                                      | 2400 to 3200 units **[tune]** |
| Difference between the two sides, for the shortest path from spawn index 0 to the zone and to each lane point     | at most 5 % **[tune]** |
| Line of sight between the two spawn rooms, and from a spawn room into the zone volume                             | none                 |
| Zone doors visible from any one standing position                                                                 | at most 3 of 4       |
| Width of every main route (lobbies, lanes, connectors, baffle gaps, doors)                                        | at least 128         |

A 2D check of this table with a 30-unit player gives 2861 units to the zone from both sides, 2605 and 2653 units to the lane points (1.9 % apart), no sight line and at most 3 doors. These numbers are a note, not the binding ones: a path on the navigation grid reads up to 8 % longer.

### The test map: `boost01`

`assets/maps/boost01.map` is a box room with 2 spawn points per side and one block 96 high beside the side-0 spawn points. T04 writes it by hand and commits it. It is a test map, not a second map of the game.

- T07 tests the boost on it.
- The owner tries the boost on it at the T09 gate, with `--map boost01 --team-size 2`. Until T22 the other players stand idle on their spawn points, and the boost blocks of `arena01` are far from them.

## 8. Combat

The simulation counts every duration in ticks. A time given in seconds is converted to ticks, rounding up. Weapon and skill rows give ticks directly. A duration of N ticks covers exactly N calls of `tick`. A timer set to N in tick T allows the action again in tick T + N.

**Health**

- Every character has 100 health, an integer. There is no armor and no regeneration.
- Protect skills add shield points: a separate pool, absorbed before health, at most 50 per player **[tune]**. Shield points expire with the skill that gave them. Heals restore health up to 100.
- There is no friendly fire. Shots and projectiles pass through teammates. Splash gives teammates no damage and no knockback.

**Loadout**

- Every character carries exactly 2 weapons: the shared base weapon in slot 1 and its signature weapon in slot 2. `UserCmd.weapon` asks for a slot; 0 means no change.
- A round starts with slot 1 in hand.
- Switching takes 50 ticks **[tune]**, the same for all weapons. The weapon cannot fire during the switch. The simulation never switches weapons by itself.
- The new weapon is in hand when the switch ends. The reload and the recoil of the old weapon end when it starts. A request for the old weapon during a switch starts a new switch. No reload starts during a switch.
- There is one fire button and no alternate fire. Zoom is the one exception.

**Weapon row**

One data row per weapon. No weapon has code of its own beyond its kind. v1 has 13 rows: the base weapon and 12 signature weapons (section 14).

| Column                                                   | Meaning                                                                                 | Base weapon **[tune]** |
| -------------------------------------------------------- | --------------------------------------------------------------------------------------- | ---------------------- |
| `kind`                                                   | `Hitscan`, `Penetrating`, `Projectile`, `Beam` or `Charge`                              | `Hitscan`              |
| `damage`                                                 | damage of one hit, before falloff and the zone multiplier                               | 20                     |
| `fireInterval`                                           | ticks between two shots                                                                 | 12                     |
| `chargeTicks` | ticks of held fire for a full charge, for `Charge` only | – |
| `falloffStart`, `falloffEnd`, `falloffMin`               | distance where damage starts to drop, distance where it stops, and the factor from there on | 1024, 2048, 0.6 |
| `pelletCount`                                            | traces per shot                                                                         | 1                      |
| `projectileSpeed`                                        | units per second, `Projectile` only                                                     | –                      |
| `gravity`                                                | the projectile falls with gravity 800                                                   | –                      |
| `splashRadius`                                           | 0 means no splash                                                                       | 0                      |
| `knockback`                                              | speed added per point of damage                                                         | 0                      |
| `beamRange` | units, for `Beam` only. For a beam, `WeaponFire` comes on each 12th shot. | – |
| `magazine`                                               | shots in a full magazine                                                                | 30                     |
| `reloadTicks`                                            | ticks for one reload                                                                    | 250                    |
| `reserve`                                                | spare shots at round start; −1 means infinite                               | −1                     |
| `headMultiplier`                                         | 1.0 switches headshots off                                                              | 2.0                    |
| `legMultiplier`                                          |                                                                                         | 0.85                   |
| `spreadStill`, `spreadMove`, `spreadAir`                 | see "Spread"                                                                            | 0.003, 0.045, 0.06     |
| `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover` | degrees per shot, degrees per shot, degrees, degrees per second                         | 0.9, 0.3, 5, 5         |
| `zoomFov`, `spreadZoomed`                                | horizontal field of view while zoomed (0 means no zoom), and the spread that replaces `spreadStill` | 0, –       |
| `botRangeMin`, `botRangeMax`                             | distance range in which a bot uses this weapon (section 9)                              | –                      |

The look of a weapon is a look row of `render` (section 10), not a column.

A signature weapon is stronger than the base weapon inside one niche and weaker outside it. Its reserve is finite: about 2–3 magazines **[tune]**.

Time-to-kill targets, with perfect aim on a standing target **[tune]**:

- Base weapon: 5 body hits or 3 head hits. No one-headshot kill.
- Sniper: one head hit kills; one body hit does not; two body hits kill.
- Other signature weapons: faster than the base weapon inside their niche.

**Signature weapons of Kite, Wren, Flint and Moss [tune]**

| Column | Kite: rail | Wren: launcher | Flint: lobber | Moss: lance |
| --- | --- | --- | --- | --- |
| `kind` | `Penetrating` | `Projectile` | `Projectile` | `Beam` |
| `damage` | 55 | 60 | 80 | 3 |
| `fireInterval` | 60 | 45 | 90 | 1 |
| `falloffStart`, `falloffEnd`, `falloffMin` | 8192, 8192, 1 | 8192, 8192, 1 | 8192, 8192, 1 | 8192, 8192, 1 |
| `pelletCount` | 1 | 1 | 1 | 1 |
| `projectileSpeed` | – | 1100 | 950 | – |
| `gravity` | no | no | yes | no |
| `splashRadius`, `knockback` | 0, 0 | 140, 2.5 | 180, 2.5 | 0, 0 |
| `beamRange` | – | – | – | 320 |
| `magazine`, `reloadTicks`, `reserve` | 6, 300, 12 | 5, 300, 10 | 4, 300, 8 | 100, 300, 300 |
| `headMultiplier`, `legMultiplier` | 1.5, 0.85 | 1, 1 | 1, 1 | 1, 1 |
| `spreadStill`, `spreadMove`, `spreadAir` | 0, 0.04, 0.08 | 0, 0.01, 0.02 | 0, 0.01, 0.02 | 0, 0, 0 |
| `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover` | 3, 0.5, 6, 8 | 2, 0.5, 5, 8 | 3, 0.5, 6, 8 | 0, 0, 0, 0 |
| `zoomFov`, `spreadZoomed` | 0, – | 0, – | 0, – | 0, – |
| `botRangeMin`, `botRangeMax` | 1000, 8192 | 250, 1000 | 300, 800 | 0, 300 |

**Signature weapons of Pike, Dune, Rook, Vale, Ember and Quill [tune]**

| Column | Pike: coil gun | Dune: stinger | Rook: hand cannon | Vale: dart gun | Ember: choke gun | Quill: thumper |
| --- | --- | --- | --- | --- | --- | --- |
| `kind` | `Charge` | `Hitscan` | `Hitscan` | `Projectile` | `Hitscan` | `Projectile` |
| `damage` | 90 | 10 | 40 | 35 | 10 | 50 |
| `fireInterval` | 15 | 4 | 40 | 20 | 40 | 100 |
| `chargeTicks` | 60 | – | – | – | – | – |
| `falloffStart`, `falloffEnd`, `falloffMin` | 8192, 8192, 1 | 512, 1024, 0.4 | 900, 1800, 0.5 | 8192, 8192, 1 | 800, 1600, 0.5 | 8192, 8192, 1 |
| `pelletCount` | 1 | 1 | 1 | 1 | 6 | 1 |
| `projectileSpeed` | – | – | – | 2200 | – | 1000 |
| `gravity` | no | no | no | no | no | no |
| `splashRadius`, `knockback` | 0, 0 | 0, 0 | 0, 0 | 0, 0 | 0, 0 | 220, 4.8 |
| `beamRange` | – | – | – | – | – | – |
| `magazine`, `reloadTicks`, `reserve` | 4, 375, 8 | 50, 275, 100 | 6, 300, 12 | 15, 275, 30 | 6, 300, 12 | 5, 300, 10 |
| `headMultiplier`, `legMultiplier` | 1, 1 | 1.5, 0.85 | 2.5, 0.85 | 1.5, 0.85 | 1.5, 0.85 | 1, 1 |
| `spreadStill`, `spreadMove`, `spreadAir` | 0.04, 0.06, 0.1 | 0.01, 0.015, 0.03 | 0.002, 0.05, 0.08 | 0, 0.01, 0.02 | 0.015, 0.01, 0.02 | 0, 0.01, 0.02 |
| `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover` | 4, 0.5, 8, 10 | 0.25, 0.25, 4, 6 | 3.5, 0.6, 7, 9 | 1, 0.3, 4, 8 | 2.5, 0.4, 5, 8 | 2, 0.5, 5, 8 |
| `zoomFov`, `spreadZoomed` | 0, – | 0, – | 0, – | 0, – | 0, – | 0, – |
| `botRangeMin`, `botRangeMax` | 1000, 8192 | 0, 550 | 350, 900 | 250, 1000 | 0, 900 | 300, 600 |

**Firing**

- A weapon fires on every tick in which all of these hold: fire is held, the player is alive, the phase is `Playing`, no switch and no reload is running, the refire timer is 0, and the magazine is not empty. Every weapon repeats while fire is held.
- A shot takes 1 from the magazine and sets the refire timer to `fireInterval`. There is one refire timer per player, and a weapon switch does not reset it.
- Shots start at the eye. Range is 8192.
- Shot direction = view angles from `UserCmd` + `recoilOffset`, with the pitch clamped to ±89°, then the spread offset.

**Kinds**

| Kind          | Rule                                                                                                                              |
| ------------- | --------------------------------------------------------------------------------------------------------------------------------- |
| `Hitscan`     | `pelletCount` traces. Each trace has its own spread offset and hits the first enemy or the map. `damage` is the damage of one trace |
| `Penetrating` | One trace. It hits every enemy on the line up to the map hit, each at full damage                                                 |
| `Projectile`  | Launches one projectile (below). It is straight, or arcing when `gravity` is set. It has splash on impact when `splashRadius` > 0 |
| `Beam`        | A short-range trace on every tick while fire is held.       |
| `Charge`      | Fire is held to charge and released to shoot.             |

The pellets of one shot apply in order. A pellet after a death passes through the dead player.

Not allowed in v1: homing or lock-on, deployables, bouncing projectiles, anything that needs its own entity logic, status effects from weapons.

**`Penetrating`**

- One trace against the map gives the end. Each living enemy whose hit volumes the line meets before that end is hit, with its own zone and its own distance. The shot loses no damage when it passes through a player.
- The hits apply in slot order. Reason: they do not depend on each other.
- One `WeaponFire`, one `Impact` at the end on the map with `other` = `kNone`, one `Damage` for each enemy (ADR 6.7).

**`Projectile`**

- The shot takes its direction, its spread and its recoil like a trace. The launch is in step 3 of the tick, and the projectile makes its first move in step 4 of the same tick.
- The projectile starts 14 units along the shot direction from the eye. When a trace over these 14 units hits an enemy or the map, no projectile starts and the impact is there, at once in step 3. The shot still counts: it has a `WeaponFire`, uses ammunition and sets the refire timer.
- With no free place the shot does not happen, also when the first 14 units are blocked: no `WeaponFire`, no ammunition, no refire time, no random number.
- One tick of a projectile: with `gravity`, the vertical speed changes by 800 × dt as in the gravity formula of PLAN 6, and the move uses the mean of the old and the new value. Then `traceShot` for the owner runs over the way of the tick.
- Projectiles move in array order. A new one takes the first free place. `ticksLeft` starts at 1875 (15 s), and 0 is a free place. Step 4 moves a projectile and then takes 1 from `ticksLeft`, so it makes at most 1875 moves. A projectile whose time ends has an impact where it is, with splash. Reason: ADR 6.7 wants an `Impact` when a projectile ends, and one path for every end is simplest.
- An impact emits one `Impact` with `pos` = `pos2` and `other` = the player that was hit directly. Then come the direct hit and the splash.
- Splash reaches each living enemy but the one hit directly, and the owner when it lives. They are handled in slot order. The distance and the line of sight are those of PLAN 8: the line of sight tests the map only, so neither players nor clouds stop splash.
- The projectiles of a dead owner fly on and count kills for it. A round start removes all projectiles.
- In `RoundEnd` projectiles fly and have impacts, but they give no damage and no knockback.

**`Beam`**

- It follows the rules of `Hitscan`, with one trace of `beamRange` in place of 8192. `fireInterval` 1 gives a trace on every tick while fire is held, and each tick takes 1 from the magazine. No other rule of firing, reload or switch changes.
- The state counts the shots of the running beam in `beamShots`. A tick without a shot of a beam sets it to 0.
- `WeaponFire` comes with shot 1, 13, 25 and so on of a beam: every 12 ticks (`kBeamEventTicks`), the fire interval of the base weapon. Reason: the fire sound, the hearing of bots and the bursts of bots then work as they are.
- `Impact` and `Damage` come on every tick.

**Damage steps that T32 builds first**

- Step 2, knockback: `direction × knockback × d` with the `d` of step 1. Splash with no direction pushes straight up, as decision 505 does for a skill.
- Step 3, own splash: half damage, and the full knockback of step 2.
- Step 4, damage reduction: `d = floor(d × (1 − amount))`. It also holds for own splash.
- `Damage.amount` is `d` after step 4: what the shield and the health take together. When this is 0, there is no `Damage` event, but the push of step 2 stays.
- For splash, `Damage.zone` and `Death.zone` are `None`, and `Damage.pos` is the point of the player box nearest to the impact.
- A death by own splash has `other` = the victim. It counts one death and no kill.

**`Charge`**

- The state counts the charge of the weapon in hand in `chargeTimer`, from 0 to `chargeTicks`.
- On a tick on which fire is held and all other conditions of firing hold (alive, `Playing`, no switch, no reload, refire timer 0, a shot in the magazine), `chargeTimer` grows by 1 up to `chargeTicks`. There is no shot on such a tick.
- On the first tick without fire, a full charge gives one shot and `chargeTimer` becomes 0. Any smaller charge is lost: no shot, no ammunition, no refire time, no event. The shot needs the same other conditions.
- A full charge stays as long as fire is held. The weapon never shoots by itself.
- A switch, a reload, a death, the end of `Playing` and a round start set `chargeTimer` to 0. No shot leaves. A reload key with a full magazine does not end the charge. Moving, jumping and skills do not change it.
- The shot is one trace like `Hitscan`: view of the command of the release tick, recoil, spread, 1 from the magazine, `fireInterval` as refire timer, one `WeaponFire`, one `Impact`, and one `Damage` when it hits. Charging emits no event, so bots hear only the shot.
- `currentSpread` uses `spreadStill × (1 − chargeTimer / chargeTicks)` in place of `spreadStill` for this kind. The shot computes its spread before `chargeTimer` becomes 0. So a shot at rest has no spread.

**Hit zones**

- A trace tests the map and the hit volumes of living enemies. It ignores teammates, dead players and the shooter.
- For each enemy, the trace tests the head box first, then the body box (section 5). A hit on the head box is a head hit. Otherwise a hit on the body box is a leg hit when the point where the trace enters the box is below the leg split, and a body hit when not.
- Damage is multiplied by `headMultiplier` for the head and by `legMultiplier` for the legs.
- Splash never counts as a head hit. A direct projectile hit can. Pellets and penetrating shots judge each hit separately.
- The `Damage` event carries the zone.

**Spread**

```
spread = spreadStill + spreadMove × clamp((speed − 80) / (320 − 80), 0, 1) + (airborne ? spreadAir : 0)
```

- `speed` is horizontal speed. The penalty does not grow above 320.
- Crouched and grounded: the total spread is multiplied by 0.8 **[tune]**.
- While zoomed, `spreadZoomed` replaces `spreadStill`. `spreadMove` and `spreadAir` still add.
- The trace runs to full range. Its end point moves by a random offset, uniform over a disc of radius `spread × 8192`. The disc lies in the plane at right angles to the shot direction. The offset uses the world generator: `r = radius × sqrt(u1)`, `angle = 2π × u2`.
- The crosshair gap shows the current spread: `gap = spread × (width / 2) / tan(fov / 2)` pixels. `spread` is `currentSpread` (the ADR, section 6.5), `width` is the width of the view in pixels, and `fov` is the horizontal field of view in use.

**Recoil**

Recoil is parametric. There are no pattern tables. Each player has `recoilOffset` (pitch, yaw) in `WorldState`.

- After each shot: `recoilOffset.pitch = min(recoilOffset.pitch + recoilPitch, recoilMax)` and `recoilOffset.yaw = clamp(recoilOffset.yaw + recoilYaw × u, −recoilMax, recoilMax)`, where `u` is uniform in −1 to 1 from the world generator.
- On every tick in which the player fires no shot, each component moves toward 0 by `recoilRecover × dt`.
- The offset resets on weapon switch and at round start.
- The simulation never writes view angles. The camera draws at view angles + `recoilOffset`.

**Projectiles**

- A projectile starts 14 units forward of the eye. It is a point, traced each tick against the map and the hit volumes of living enemies. It never hits its owner or a teammate directly. It expires after 15 s.
- If the first 14 units are blocked, it impacts there. If all 128 projectile slots are in use, the shot is not fired and no ammunition is used.
- A direct hit deals `damage` with the zone multiplier and no falloff.
- Splash damage = `damage × (1 − distance / splashRadius)`, with distance measured to the nearest point of the player box. It requires line of sight from the impact point to the player's origin or any box corner. A player hit directly takes no splash.
- Own splash hurts and pushes the owner: half damage, full knockback.

**Damage steps**

For each player hit, in this order. Every fraction rounds down.

1. `d = floor(damage × falloff × zone multiplier)` for a trace, `floor(damage × zone multiplier)` for a direct projectile hit, `floor(damage × (1 − distance / splashRadius))` for splash. `falloff` is 1 up to `falloffStart`, drops in a straight line to `falloffMin` at `falloffEnd`, and stays there. The distance runs from the eye to the hit point. When `falloffEnd` is not greater than `falloffStart`, the factor is 1.
2. Knockback: the player's velocity gains `direction × knockback × d`. For splash, the direction runs from the impact point to the player's origin raised by 24. For a direct hit, it is the travel direction of the shot or projectile.
3. Own splash: `d = floor(d / 2)`.
4. Damage reduction from a Protect skill: `d = floor(d × (1 − reduction))`.
5. The shield absorbs `min(shield, d)`.
6. Health takes the rest. At 0 the player dies and stays dead until the next round starts.

**Ammo and reload**

- Each weapon has a magazine size, a reload time and a reserve. The start of a round refills everything. Nothing refills inside a round.
- The base weapon has a finite magazine and an infinite reserve. A signature weapon has a finite reserve.
- A reload starts by key, or by itself when the magazine is empty and fire is held. It starts only when the magazine is not full and the reserve is not empty.
- When the reload ends, the shots left in the magazine return to the reserve, and the magazine fills from the reserve as far as it can.
- A reload never restricts movement or skills. Firing cannot interrupt a reload. Switching weapon cancels it and loses the progress. A holstered weapon does not reload.
- Firing with an empty magazine and an empty reserve does nothing.

**Zoom**

- One `UserCmd` bit means "zoom held". Hold or toggle is an input setting in `app`.
- The simulation owns the zoom state. Zoom is active when the weapon has `zoomFov`, the bit is set, no reload and no switch is running, and the zoom-in time of 25 ticks **[tune]** has passed.
- There is one zoom level. Zoom drops after each shot. With the bit still held, it returns after the fire interval plus the zoom-in time.
- Zoom does not slow movement. `app` changes the field of view and scales the mouse sensitivity with it. There is no scope art.
- The zoom-in time starts when the refire timer is 0. A stopped zoom-in loses its progress. A death ends the zoom. `MatchEnd` shows no zoom.

**Match values**

All of these are `MatchConfig` fields. The ADR gives the struct.

| Field              | Default | Meaning                                                                    |
| ------------------ | ------- | -------------------------------------------------------------------------- |
| `teamSize`         | 5       | players per team, 1–5                                                      |
| `roundsToWin`      | 7       | rounds a team needs to win the match                                       |
| `bansPerTeam`      | 1       | used by the draft only (section 15)                                        |
| `freezeTicks`      | 375     | 3 s **[tune]**; 0 means no freeze phase                                    |
| `zoneUnlockTicks`  | 3750    | 30 s **[tune]**                                                            |
| `zoneWinTicks`     | 1250    | 10 s **[tune]**; 0 switches the zone off                       |
| `roundLimitTicks`  | 11250   | 90 s **[tune]**; 0 means no limit                              |
| `roundEndTicks`    | 375     | 3 s **[tune]**                                                 |
| `characters[10]`   | –       | one character ID per slot. The simulation accepts duplicates               |
| `skillsOn`         | true    | false ignores every skill button                               |
| `solo`             | false   | true: only slot 0 is active; no rounds, no timer, no win check |
| `move`             | –       | the `MoveTuning` values of section 6                                       |

The difficulty of each team is not in `MatchConfig`: the simulation does not use it. `app` passes it to the bots.

**Rounds**

The match has four phases: `Freeze`, `Playing`, `RoundEnd`, `MatchEnd`.

- **Sides.** Team A starts on side 0 and team B on side 1. The map is balanced but not symmetric, so the teams swap sides once: after `roundsToWin − 1` rounds that gave a point. A replayed round does not count.
- **Round start.** Everything resets: health, shield, ammunition, weapon in hand, cooldowns, skill effects, projectiles, positions, velocity, recoil, zone counters. Bots clear their beliefs. Nothing carries over, and there is no economy. Each active player stands on the spawn point of its team's side whose spawn index equals the player's index inside its team, so slot 0 gets the same point every round on a side. The first tick of every round, the first tick after `load` included, emits a `MatchPhase` event with the first phase of the round: `Freeze`, or `Playing` when `freezeTicks` is 0. Bots act on that event (section 9).
- **Freeze** lasts `freezeTicks`. View angles apply. Movement, jump, fire and skills are ignored.
- **Playing.** The round timer counts the ticks of this phase: it is 1 on the first `Playing` tick. All skills are ready when it starts.
- **Zone.** The zone unlocks when the round timer reaches `zoneUnlockTicks`. Each team has its own counter. On each tick after the unlock tick, a team's counter gains 1 when at least one living player of that team is in the zone and no living enemy is. So the earliest zone win is at round timer `zoneUnlockTicks + zoneWinTicks`. A counter never resets inside a round. The first team to reach `zoneWinTicks` wins the round.
- **Round result.** At the end of each `Playing` tick, in this order:
  1. Both teams have no living player: draw.
  2. One team has no living player: the other team wins.
  3. A zone counter has reached `zoneWinTicks`: that team wins.
  4. The round timer has reached `roundLimitTicks`: the team with more living players wins; then the team with more total health of its living players, shields not counted; then the team with the higher zone counter. Still equal: draw.
- A draw gives no point, and the round is replayed.
- **Round end** lasts `roundEndTicks`. Players still move. Fire and skills are ignored, nobody takes damage, and heal over time has stopped. Then the next round starts, or the match ends.
- **Match end.** The first team to win `roundsToWin` rounds wins the match. With the default 7, a match has at most 13 rounds that give a point. In `MatchEnd` the simulation is frozen.
- Dead players watch until the next round starts. A dead player's command is ignored.
- **Counts.** `WorldState` holds the rounds won per team, and kills and deaths per player. A kill counts for the attacker. A death by own splash counts as a death only.
- **Solo.** With `solo`, the phase stays `Playing` from the first tick, the zone is off, and nothing ends the round.

If two players would kill each other in the same tick, the lower slot fires first and survives. Team A holds the lower slots, so slot order favours team A: it wins every such trade and every contested spot. This is accepted for v1. T25 measures it over 20 headless matches at equal difficulty, with seeds 1 to 20. If team A wins 15 or more, which a fair game does in about 2 % of the cases, a new ticket changes the tick order so that team B goes first on odd ticks. Projectiles and splash can still kill both teams in one tick, which gives the draw of rule 1.

## 9. Bots

Bots are individuals with team-aware goals. There is no commander logic. Bots count ticks and never read the clock. Each bot's generator is seeded from the match seed and its slot, and each team's generator from the match seed and the team, so a headless match repeats exactly.

**Navigation:** at map load, sample the floor every 32 units and keep every standing position, including stacked floors. Each position has 8 neighbours. Link neighbours by walk (up to 18 up), jump (up to 45 up), drop (up to 400 down) or jump pad. Validate walk, jump and drop links with `traceBox`; simulate the jump pad. Search with A\*, cost in seconds. One search with no heuristic from the bot's node gives the travel time to every target at once. Bots do not use skill-only routes or teammate boosts, and navigation ignores other players.

**Perception**

- A bot knows an enemy's position only if the enemy is within a 120° view (60° to each side of the bot's view direction) and has clear line of sight, or made a sound inside the hearing radius of that sound. Line of sight is a ray from the bot's eye to the enemy's origin.
- A cloud between a bot and an enemy hides the enemy, but not one within 48 units.
- A sound is a `GameEvent` caused by that enemy. Hearing ignores walls. A sound gives an approximate position, ±64 units.

| Sound                         | Hearing radius **[tune]** |
| ----------------------------- | ------------------------- |
| Weapon fire                   | 800                       |
| Footstep, landing             | 400                       |
| Jump              | 400                       |
| Jump pad, skill use | 600                     |

- Walking and crouching make no footsteps (section 6), so they are silent.
- Memory lasts 5 s. Beliefs clear at round start.
- Every bot knows the position, health and "in a fight" state of its living teammates, through walls. A player is in a fight for 2 s **[tune]** after it deals or takes damage. Enemy information is not shared between bots. There is no minimap.
- Bots MUST NOT read hidden enemy positions: only the perception code may read other players from `WorldState`.

**Decisions:** every 31 ticks (four times per second), offset by slot so that bots decide on different ticks, choose the goal with the highest score. The score of the current goal is multiplied by 1.15.

| Goal           | Score **[tune]**                                              | Target                                    |
| -------------------------- | ------------------------------------------------------------- | ----------------------------------------- |
| Fight a visible enemy      | `0.6 + 0.4 × health / 100`                                    | the nearest visible enemy                 |
| Retreat to teammates       | 0.75 when health is under 35 and a living teammate has a Protect skill that works on allies | the nearest such teammate |
| Go to the zone             | 0.15 before the unlock, 0.5 after it, 0.9 while the enemy counter runs | a free position inside the zone  |
| Help a teammate in a fight | 0.55 when the travel time is at most 4 s                      | the nearest teammate in a fight           |
| Take a lane post           | 0.5 from round start until first contact or the zone unlock   | the bot's post                            |
| Chase a remembered enemy   | 0.45                                                          | the last known position                   |
| Hold                       | 0.1                                                           | stay, facing the last known enemy or the lane |

- First contact for a bot: it perceives an enemy, or it or a teammate is in a fight.
- If a bot moves less than 32 units in 1 s while trying to travel, it MUST pick a new path. That is one stuck event. This rule does not apply when, inside that second, the bot was at least 32 units away along the floor and its destination moved by at least 32 units. The bot only turned round then: it picks no new path for it and counts no event.
- The nearest teammate is the one with the shortest travel time. Every Protect delivery but `self` counts as a skill that works on allies.
- A bot that retreats does not stop to shoot.

**Round plan**

- At the start of each round, on the `MatchPhase` event of section 8, each team draws one row from the table below with its team generator. The row gives the number of bots per lane, in the order lane 0, lane 1, lane 2. Bots take lanes in slot order.

| Bots to place | Rows **[tune]**                          |
| ------------- | ---------------------------------------- |
| 5             | 2-1-2, 2-2-1, 1-2-2, 3-1-1, 1-1-3, 1-3-1 |
| 4             | 2-1-1, 1-1-2, 1-2-1, 2-0-2               |
| 3             | 1-1-1, 2-0-1, 1-0-2                      |
| 2             | 1-0-1, 1-1-0, 0-1-1                      |
| 1             | 1-0-0, 0-1-0, 0-0-1                      |

- The post of a lane is the point at 70 % **[tune]** of the team's shortest path from its spawn index 0 to the lane's target (section 7).
- A team table holds the claimed positions. A bot claims the free navigation node nearest to its target that is at least 64 units from every claimed node, so two bots never hold the same spot.
- On the human's team, the bot in the lowest slot is the escort. It gets no lane. Its lane-post goal is replaced by "follow the human" with the same score, for the whole round: it moves until it is within 256 units **[tune]** of the human, then holds. The other bots of that team are placed by the row for the bots that are left. When the human is dead, the escort acts like any other bot.

**Avoidance**

- A bot sidesteps a teammate found by a trace of 48 units along its movement direction. When the goal is the next waypoint, the trace ends at the goal. A bot does not sidestep a teammate that has a higher slot and moves faster than 80 units per second. It keeps the side of a sidestep until 31 ticks pass without one, and takes the other side after 16 sidesteps in a row under 20 units per second. A stuck event frees the side.
- A bot yields when it stands inside the human's movement path: a strip 30 units wide that reaches 96 units ahead of the human along its horizontal velocity. A yielding bot steps out of the strip at right angles, toward the nearer edge. A human that stands still has no strip.
- The claimed positions keep two bots off the same spot.
- The stuck rule above is the last resort.

**Skill use**

Skill use is data. Each skill row (section 14) names one bot trigger and at most two thresholds, `t1` and `t2`. On every decision tick, for each skill: if the skill is ready and its trigger is true, the bot draws from its generator against the skill-use chance of its difficulty; on success it aims at the trigger's aim point and presses the key. When the row has a `range`, the aim point must be inside it. When `range` is above 0, a trigger is false for an aim point further than `range` from the eye. A skill that no trigger describes does not ship in v1. The rule of `range` does not count for `back`: its aim point is the enemy, and its `range` is the length of the way.

While an `escape` skill with `aim_point` or `aim_ally` waits for its aim, each enemy that the bot knows counts. To start the wait, an enemy must be visible. For `escape` and `traverse` with `aim_point` or `aim_ally`, `t2` is the smallest gain. `escape` also leaves out a teammate that is nearer to the enemy than the bot. With `cone`, `enemy_group` counts visible enemies only.

| Category | Trigger | True when                                                                         | Aim point                         |
| -------- | ------------------- | --------------------------------------------------------------------------------- | --------------------------------- |
| Movement | `traverse` | the way through all waypoints is longer than `t1`, and the last free waypoint is at least `t2` units away. The bot knows no enemy. | the last free waypoint |
| Movement | `traverse` with `aim_ally` | The bot knows no enemy, and its way through all waypoints is longer than `t1`, as in T32. A teammate for the rule below is at least `t2` units nearer to the last waypoint than the bot, in a straight line. No free waypoint is needed | the nearest such teammate |
| Movement | `engage`            | a visible enemy is between `t1` and `t2` units away. The nearest visible enemy in that range counts.                               | the enemy                         |
| Movement | `escape`            | health is under `t1` and an enemy is visible                                      | away from the enemy               |
| Movement | `escape` with `aim_point` | Health is under `t1`, an enemy is visible, and the bot has a free way of `t2` units straight away from the nearest visible enemy. The way is horizontal. It is free when the player box, raised by 18, moves along it and hits no map | the floor under the end of that way |
| Movement | `escape` with `aim_ally` | Health is under `t1`, an enemy is visible, and a teammate for the rule below is at least `t2` units from the bot. That teammate is not nearer to the nearest visible enemy than the bot is | the nearest such teammate |
| Control  | `enemy_group`       | at least `t1` perceived enemies are within `t2` units of one of them. A heard or a remembered enemy counts too, and the enemy in the middle counts itself.              | the middle of that group          |
| Control | `enemy_group` with `cone` | The rule of T30, but only enemies that the bot sees count | the middle of the group |
| Control  | `zone_deny`         | the enemy zone counter runs and the zone is within `t1` units                     | the centre of the zone            |
| Control | `zone_deny` with `line` | The rule of T32. In addition, a ray at the height of the bot's origin toward the centre of the zone may stop at most `radius` units before the centre, measured horizontally | the centre of the zone |
| Control  | `cover_retreat`     | health is under `t1` and a visible enemy is within `t2` units                     | halfway between bot and enemy     |
| Protect | `self_low` | The health of the bot is under `t1`. No enemy is needed | none |
| Protect  | `ally_low`          | a teammate in line of sight within `t2` units has health under `t1`. With several such teammates the one with the lowest health counts.               | that teammate                     |
| Protect  | `fight_start`       | the bot's goal changes to "fight a visible enemy" and the enemy is within `t1` units | none                           |
| Protect  | `ally_in_fight`     | a teammate in line of sight within `t1` units is in a fight                       | that teammate                     |

A visible enemy counts for each trigger but `fight_start` only after the reaction. The bot turns to the aim point for at most 1 s and presses when its view arrives. The skill has no aim error.

Several skills can wait for their aim. The view goes to Movement, then Control, then Protect, and to the weapon last. The time of each skill runs also while another one has the view.

The delivery of the skill (section 14) sets how the bot aims:

- `aim_point`: when the aim point is a position, the bot aims at the floor under it. A ray aimed at the enemies themselves would pass them and stop on the wall behind. The trigger is false when a wall stops the ray more than `radius` units before that point.
- `back`: the bot faces the enemy, because the skill moves against the view direction.
- `aim_ally`: the bot aims at a teammate: the one that the trigger names, otherwise the nearest living teammate inside `range` with line of sight. With no such teammate the trigger is false.

**Gunplay**

- Weapon choice: when the target's distance is inside `botRangeMin`–`botRangeMax` of the signature weapon and that weapon has ammunition, the bot uses it; otherwise the base weapon. Ammunition is the magazine plus the reserve.
- When the weapon's `spreadMove` is above 0.02 **[tune]**, the bot stops before firing: it releases the movement keys and fires only while its horizontal speed is at most 80, the speed with no penalty. Otherwise it fires while it strafes, changing direction every 0.4–1.2 s. A bot never presses the walk button in v1.
- The bot fires in bursts. Burst length and recoil compensation depend on the difficulty. Recoil compensation is the share of `recoilOffset` that the bot subtracts from its aim. Head aim is the share of bursts aimed at the head box instead of the body box. A weapon that is not a `Beam` gets the burst of the difficulty table times the `fireInterval` of the base weapon divided by its own. This factor is rounded down and is at least 1.
- The reaction time starts when the bot first sees an enemy. It starts again when that enemy comes back into sight after it was not visible for 1 s **[tune]** (`kSightGapTicks`). A sound alone does not start it.
- With no visible enemy, the bot looks at the last known position of an enemy. With no belief it looks in its walking direction. When it stands with no belief, it looks at the target of its lane. The escort that stands looks where the human looks.
- The pause between bursts is 0.3 s **[tune]** at every difficulty (`kBurstPauseTicks`, 38 ticks). A gap of `kBurstPauseTicks` without a shot ends a burst. A change of the target does not.
- The bot fires only while its view is within 2 degrees **[tune]** of its aim point (`kFireAngle`). The aim point includes the aim error.
- With a weapon above the `spreadMove` limit the bot stands while it shoots, also in the pause between bursts. It strafes while it reloads, but only with the goal `Fight`. With another goal it walks on while it reloads. It never strafes toward a drop.
- The bot aims, stands and shoots with every goal, not only with `Fight`. Exception: a bot that retreats does not stop to shoot.
- The enemy of the goal `Fight` stays the target for as long as it is visible and ready. With no such enemy the target is the nearest visible enemy that is ready.
- While only reactions run, the view does not turn.
- The bot looks at eye height above a remembered position and above the target of its lane. A point less than 1 unit away horizontally keeps the view.
- While a skill has the view, the strafe stays across the view of the weapon. In the command that requests a switch the bot holds no fire, reload or zoom, and in the command that starts a reload it holds no zoom.
- With no target the bot keeps its weapon. A bot that zooms fires only when the zoom is active.
- A bot charges while it may fire, and releases a full charge when its view and its speed are right. It keeps a full charge until it can shoot, reloads or switches.
- The bot reloads when the magazine is empty, or when no enemy is visible and the magazine is under half.
- The bot zooms when the target is beyond 900 units **[tune]** and the bot stands still.
- Lead, for `Projectile`: `t` = distance to the enemy / `projectileSpeed`. The aim is the believed position plus the horizontal velocity × `t`. One repeat with the distance to that aim gives the final `t` and the final aim. Every distance runs from the eye, and the 14 units of the start do not count. Reason: two steps are enough at these speeds.
- A belief gets the velocity of the enemy and whether it is grounded, both from sight. A sound gives zero and grounded.
- With splash, the aim is the middle of the bottom of the body box when the enemy is grounded, and the centre of the body box when not. The head aim share does not count.
- With `gravity`, the pitch is the lower of the two angles that reach the aim. With `v` = `projectileSpeed`, `g` = 800, the horizontal distance `h` and the height `z` of the aim above the eye: `tan(pitch) = (v² − sqrt(v⁴ − g × (g × h² + 2 × z × v²))) / (g × h)`. In the repeat `t` is `h / (v × cos(pitch))`, and the pitch is computed again for the final aim. With no such angle the bot does not fire.
- The predicted impact is the end of a ray to the aim, or the aim itself with `gravity`. The bot does not fire when that point is at most `splashRadius` from the nearest point of its own box.

**Difficulty [tune]**

| Difficulty | Reaction | Turn speed | Aim error | Head aim | Recoil compensation | Burst    | Skill use |
| ---------- | -------- | ---------- | --------- | -------- | ------------------- | -------- | --------- |
| 1          | 600 ms   | 180°/s     | 8°        | 5 %      | 0 %                 | 12 shots | 30 %      |
| 2          | 450 ms   | 270°/s     | 5°        | 15 %     | 25 %                | 9 shots  | 50 %      |
| 3          | 320 ms   | 400°/s     | 3°        | 30 %     | 50 %                | 7 shots  | 70 %      |
| 4          | 230 ms   | 600°/s     | 1.8°      | 45 %     | 75 %                | 5 shots  | 85 %      |
| 5          | 160 ms   | 900°/s     | 1°        | 60 %     | 90 %                | 4 shots  | 100 %     |

Reaction is the delay between first seeing an enemy and starting to aim and fire at it. Aim error is the standard deviation of a random offset that moves smoothly to a new value every 0.3 s. The default difficulty is 3. Each team has its own difficulty: the menu shows one "difficulty" 1–5 that sets both, and the command line can set them apart (section 11).

**What tests can observe**

- `Bot` exposes its beliefs (per enemy: slot, position, age, seen or heard) and its current goal (kind and target). Tests read them. "Does not react" means: no belief about that enemy.
- `BotTeam` exposes the lane of each bot, its claimed node, the escort slot and the "in a fight" state of each member.
- The path follower is a unit of its own: it takes a destination and returns the movement part of a `UserCmd`. It exposes its current path, so a test can see that a new one was picked. Tests of bot movement drive it directly.
- The stuck check allows under 1 stuck event per bot per 5 minutes. T19 runs 10 path followers, with destinations from a seeded list, for 37,500 ticks (5 minutes) on 3 seeds: each run MUST count fewer than 10 stuck events. T23 runs 10 bots at difficulty 3 in its match test of 75,000 ticks: each run MUST count fewer than 20.
- The search limit is 0.4 ms **[tune]**. It measures one A\* search between the two spawn points with index 0 on `arena01`, in release on the development Mac. About a third of all ticks hold a search, and the tick target of section 1 includes it. If the limit fails, T18 stops with the measured number. The first remedy is to compute the travel times to the fixed targets (the zone, the lane points, the posts) once at map load.

## 10. Presentation

- **World:** brushes with textured materials, chosen by material name. `render` holds one material row for each material name of section 7: its texture set, or none, and its repeat size. A texture set is a folder `assets/textures/<set>/` with the images `albedo`, `normal` and `roughness`, each 1024 × 1024. `floor`, `wall`, `trim`, `panel`, `plate`, `hazard` and `dark` have a texture set. `pad` and `zone` have none and keep the grid texture generated in code. `sky` and `clip` are not drawn. The texture coordinates are the world-axis projection of T08 with the repeat size of the row, 128 units **[tune]**. A normal image is in tangent space in the OpenGL form (green is up), and the two projection axes of a face are its tangent and its bitangent. Textures have mipmaps, trilinear filtering and 8× anisotropic filtering where the driver offers it. A `detail` brush is drawn as a solid brush is. A prop of the map is a model of `assets/models/props/`, drawn with no skeleton at the place and the yaw of its entity. It casts a shadow at high quality.
- **Light:** light is computed in linear space. An albedo image is an sRGB texture. Every colour constant and every colour of a `light` entity is an sRGB value and is converted to linear before use. The world shader and the model shader convert their result to sRGB at the end. The 2D drawing and the effects do not change. The sun and each point light add a specular term to a textured surface and to a model: `0.04 × (n + 2) / 8 × max(dot(N, H), 0)ⁿ` times the light that reaches the surface, with `n = 2 / a² − 2` and `a = max(roughness², 0.01)`. `H` is the half vector between the light direction and the view direction. The ambient light has no specular term. A surface with the grid texture has the roughness 1 and the flat normal. One sun with a 2048 shadow map, sky and ground ambient light, up to 16 point lights. Each point light takes its colour and radius from its `light` entity. The sun direction, the sun colour and the two ambient colours are constants in `render`, set in T39. Low quality draws no shadow pass, and the sun then lights every face that looks at it. The point lights and the ambient light are equal at both levels. The level and the players cast shadows. The zone, the skill areas, the projectiles and the weapon in hand cast none.
- **Sky:** a cube map of six images, each 1024 × 1024, in `assets/sky/`. It is drawn behind the world, wherever no face is drawn, at both quality levels. It comes from one sky image of Poly Haven and is converted once by a script of `tools/blender/`. It does not light the scene: the sun and the ambient colours stay constants in `render`. The sun of the sky lies in the sun direction of `render`, within 10 degrees **[tune]**.
- **Models:** `.glb` files in `assets/models/`, read at startup. A file that is missing or broken is a startup failure, as for a shader. One unit of a model is one unit of the world. glTF is Y-up: the loader turns the axes into the Z-up axes of the world once, at load. A model has at most 20,000 triangles **[tune]** and at most `kMaxBones` bones, and a vertex has at most 4 bone weights, which add up to 1. A material of a model has a name, a base colour, a roughness and an optional base colour image; a model has no normal image and no emissive image. The image is inside the file. For a prop it may be one image file beside the model that several props name, and it is loaded once. Three names have a meaning. A material named `team` is drawn in the team colour times the brightness of its own colour. A material named `accent` is drawn in the accent colour of the look row. A node named `muzzle` or `grip` marks a point of a weapon. `render` holds the look rows: one for each character row and one for each weapon row, by ID. A look row names the model files and holds what this section lists, and it is data only. No model, clip or look has code of its own.
- **Characters:** a skinned model with skeletal animation, out of the look row of the character: one body model, an accent colour and up to 4 attachments. An attachment is a model that is fixed to one bone, and it identifies the character together with the accent colour and the name tag. No two look rows are equal. A body model file holds the mesh, the skeleton and the clips. Its `team` material covers at least 60 % **[tune]** of its surface.
  - Size: in the idle clip, every vertex of the body and of the attachments lies inside the body box and the head box, each grown by 4 units **[tune]** on every side. The centre of the head box lies inside the bounds of the vertices that the head bone moves most, and the centre of those bounds is at most 3 units **[tune]** from it. An attachment stays outside the head box. The same rules hold for a crouched player with the crouch clip and the crouched boxes.
  - States: `idle` on the ground below 20 units per second **[tune]** of horizontal speed. `run` on the ground above it, with one clip for each of the directions forward, back, left and right; the angle between the velocity and the view yaw picks the nearest. `air` off the ground. `crouch idle` and `crouch move` for a crouched player on the ground, with the same speed limit. The clip table of `render` names the clip of each state and, for a moving clip, the speed that it was made for.
  - Time: a moving clip plays at `speed / clip speed`, kept between 0.5 and 2.0 **[tune]**. A change of state blends from the old pose to the new one in 0.1 seconds **[tune]**, linearly. The clip time comes from the tick number and `alpha`, never from the clock, so one seed and one tick give one picture.
  - Hold: the arms hold the weapon in every state. One hold pose of the animation library replaces the pose of the arm bones. The spine follows the view pitch, as the torso of T14 did. A weapon model that a second hand holds has a node `support`. A two-bone solve then turns the left upper arm and the left forearm so that the bone of the left hand lies on that node, or points at it with a straight arm when it is out of reach. A weapon with no such node leaves the left arm as the hold pose has it.
  - Weapon in hand: the weapon model of the active weapon, with its `grip` node on the bone of the right hand. It casts no shadow.
  - The team colour dominates: team A is blue (0.25, 0.55, 1.0) and team B is orange (1.0, 0.45, 0.15). Silhouette detail and a name tag identify the character. A player's name is the code name of its character; a player with no character is named `Player 1` to `Player 10`, by slot + 1. A dead player's model is not drawn: one burst of particles marks the spot where it died. An enemy has a name tag only in line of sight.
- **Weapon view:** the weapon model of the active weapon, out of its look row, at the lower right of the first-person view. Its size does not change with the field of view. Each weapon has its own model, with its own colours. Every model is placed so that its `muzzle` node is at the one point in front where all weapons end (decision 511), so the tracers start where they started before. No vertex of the model is left of the screen centre or above it. Arms: the model `arms.glb` is drawn with the weapon. The export script cuts it out of the first body model: the faces that follow the arm bones of both sides, those bones, and a flat face on each cut end. The arms take the hold pose, the right hand holds the `grip` node, and the left hand follows the `support` node, as in the world. The arms have the team colour of the player in view and take the tint. No vertex of the arms is above the screen centre, and the cut end of each arm is outside the screen at 16:9 and at 4:3. Its motion stays as T14 and T29 built it.
- **Effects:** tracers, bullet sparks, hit flash, projectile trails, explosions. Skill effects come from a small set of effect kinds chosen by the skill row: area volume, burst, beam, tint, with one colour per skill. Pooled, at most 4096 particles. Effects come only from `GameEvent`, except what lasts: projectile trails are drawn from `projectiles`, area volumes from the active skill effects in `WorldState`, and the tint of a timed effect from the effect fields of the player. A tint also colours the weapon view of the player in view. An impact with splash is an explosion as wide as the splash. A beam gives no sparks. A projectile is a small box with a line behind it. A strip is a translucent box of the volume that slows. The order of the tints is gravity, shield, heal, damage reduction, speed, air, slow of a trigger.
- **HUD:** health, shield, magazine and reserve, three cooldown icons, dynamic crosshair, hit marker, round timer, round score, living players per team, zone state with both counters, kill feed with the hit zone, teammate markers through walls, a team health list, optional speed meter and FPS. The icons beside a number are generated from simple glyphs. Skill images: `assets/icons/skills.png` holds one image for each skill row, in a grid of 6 × 6 cells of 256 × 256 pixels; the cell of a skill is its index in the skill table, row by row. A cell is a shape in white on a clear ground, so it is drawn in any colour. `tools/gen_skill_images.py` draws every cell from a row of shapes with the Python standard library alone, and the image is committed, as the sounds are. No two cells are equal. A teammate outside the view has no marker. The shield shows only above 0. A cooldown icon shows the image of the skill in the colour of the skill, and the seconds that are left. The three icons keep their order: Movement, Control, Protect. With `skillsOn` false the icons are hidden.
- **Round and match screens:** a round-end banner, a match-end scoreboard, and a scoreboard on Tab: one row per player with character, kills, deaths and alive state, grouped by team. T15 builds the content of the match-end scoreboard; T38 builds the app state around it, the match result screen. The scoreboard hides the rest of the HUD.
- **Menus:** main menu (start, settings, quit), match setup (team size and difficulty), the draft screen, pause (resume, settings, leave the match), the match result screen (back to the main menu) and the settings screens, which return to the screen they were opened from. Esc goes one screen back. The menu state model is a function with no window: the current screen and one input (up, down, accept, back, or a click on an item) give the next screen. Every screen works with the keyboard only and with the mouse only. Two more inputs exist: a captured key on the key screen, and the end of the match. A number has a screen with two steps up and two steps down. The key bindings have a screen that captures the next key or mouse button. Esc is fixed in a menu. In a match the pause action opens pause. Over a match a menu hides the HUD, except the scoreboard of the match result. The draft screen shows the three skill images of each character in its row, each in the colour of its skill.
- **Spectating:** a dead human watches a living teammate in first person. The first one is the escort bot, or the next living teammate in slot order when the escort is dead. The fire key cycles through the living teammates in slot order. When the watched player dies, the view moves to the next one in the same order. The jump key fast-forwards the simulation at 4× until the round ends (section 4).
- **Zoom:** `app` changes the field of view to `zoomFov` and scales the mouse sensitivity by `zoomFov / fov`. There is no scope art. The view changes in one frame.
- **Sound:** generated by `tools/gen_sounds.py` as 16-bit 48 kHz WAV. One sound per weapon kind and per effect kind, varied by pitch or filter. Positional for the world, plus a non-positional hit sound. At most one hit sound per tick. An impact with splash has a sound at its place. The hits of a beam sound as often as its fire. The WAV files are committed.
- **Font:** one OFL-licensed font, with its licence committed. T15 picks it and records it in `docs/DECISIONS.md`.
- **Files:** assets load from the `assets` folder in the folder that `SDL_GetBasePath` returns: next to the executable, or `Contents/Resources` in the macOS app. The build copies `assets/` next to the executable.
- **Art sources:** every file under `assets/textures/`, `assets/models/` and `assets/sky/` comes from quaternius.com (models and animations), ambientcg.com or polyhaven.com (surfaces and the sky), or is our own work made from such files. Every source file is CC0 and its download needs no account and no payment (decision 672). `assets/sources.toml` has one row for each of these files: the path, the source pack with its address, the file inside the pack, the licence and the day of the download. `tools/check_assets.py` fails when a file has no row, a row has no file, a licence is not `CC0-1.0` or a source is not in this list. `THIRD_PARTY.md` names the sources. The downloaded packs live in `art/`, which is not committed. The folder `assets/` holds at most 96 MB **[tune]**.

**Settings**

A TOML file in the folder returned by `SDL_GetPrefPath`. A value outside its range falls back to the default with a log message. The settings code takes the file path and the list of display modes as arguments, so a test needs no settings folder and no display.

| Setting             | Range                               | Default       |
| ------------------- | ----------------------------------- | ------------- |
| Mouse sensitivity   | 0.1 to 20                           | 3.0           |
| Horizontal FOV      | 80 to 130                           | 100           |
| Zoom mode | hold, toggle. A toggled zoom ends with a second press, a weapon key, the release of the mouse, a change of the zoom mode and a round start. | hold |
| Frame limit         | 30 to 1000, or 0 for none           | 250           |
| Vsync               | off, on                             | off           |
| Fullscreen          | off, on                             | on            |
| Resolution | one of the display's modes. `desktop` in the file stands for the desktop mode | desktop mode |
| Quality             | low, high                           | high          |
| Master volume       | 0 to 100                            | 80            |
| Speed meter, FPS    | off, on                             | off           |
| Key bindings | one SDL scancode name or mouse button per action of section 4, except Alt+Enter, which is fixed. A key that another action has is refused, and the two keys are not swapped. A key has the name that SDL gives it on that system | section 4 |
| Team size           | 1 to 5                              | 5             |
| Difficulty          | 1 to 5                              | 3             |

Two actions with one key in the file: each of them that is not on its default goes back to its default. With fullscreen off the resolution is the window size, and the desktop mode gives 1280 x 720. Screenshots and headless runs ignore the file. The file is `settings.toml` in the settings folder. When there is no file, the game writes one with the defaults. It never changes a broken file by itself. Alt+Enter and the speed meter switch of the debug overlay change the current run only and not the file.

## 11. Testing

- Unit tests run without a window or audio device.
- Invalid state means NaN, a player inside a solid, or a player outside the map.
- The allocation check: the test program replaces global `operator new` with a counting version. The count MUST NOT change across ticks.
- `tools/check_includes.py` runs as a test. It fails on any `#include` that the module table in the ADR forbids, and on any call of `World::restoreState` under `src/`.
- Debug builds use AddressSanitizer and UBSan on macOS. Windows CI uses AddressSanitizer only.
- Warnings are errors for project code: `-Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wdouble-promotion` and MSVC `/W4`.
- Until T41 is done, CI covers Windows only: `.github/workflows/windows.yml` builds and tests debug and release on every pull request and on `main`. Every other check runs on the development Mac. A ticket's results MUST name the green Windows run, or say that Windows was not verified.

**Check tags**

Every acceptance check carries one tag.

| Tag        | Meaning                                                                                       |
| ---------- | --------------------------------------------------------------------------------------------- |
| `[test]`   | Deterministic and headless. Run by `ctest`. Written before the code                           |
| `[manual]` | An objective result from a command. Claude runs it and records the result in the ticket       |
| `[owner]`  | Human judgement. This is the OWNER CHECK, and it appears only on gate tickets                 |

- A `[manual]` check MUST name a measurable pass condition. Without one it is `[owner]`.
- Logic that can run headless is split out and tagged `[test]`.
- The scenario skill receives the `[test]` checks only. A ticket with no `[test]` check skips the scenario step.
- Timing checks are always `[manual]`. They live in test programs labelled `timing`. The `debug` and `release` presets exclude that label; the `timing` preset runs it in release on the development Mac. CI never runs it.
- Tests that run whole matches carry the label `slow`, set per test case, except a match of one round that takes about 1 s in debug. The `debug` preset skips them; the `release` preset runs them.

**Tests first**

- Each ticket's `[test]` checks are written before its code (`CLAUDE.md` gives the steps). They live in `tests/acceptance/<ticket>/`, where `<ticket>` is the ticket's file name without `.md`. Each folder builds its own test program, so a test for code that does not exist yet breaks only that program.
- `.scratch/<ticket>/plan.md` names every public header, type and signature the tests may use. A red test is valid only if the first compiler error in its program is a missing header or symbol that `plan.md` names. Any other compiler error is a broken test, fixed before the tests are committed and locked.
- The first step of the code work declares that interface with empty bodies. From then on the program compiles and each test fails on its assertion.
- A locked test folder changes only by the unlock steps in `CLAUDE.md`, and each unlock is recorded in `docs/DECISIONS.md`.
- `ctest --preset debug -L <ticket>` runs the tests of one ticket: every test case of an acceptance program carries the label `<ticket>`.
- Logic of `app`, `render`, `audio` and `ui` that a `[test]` check names is a function with no window, GPU or audio device. `plan.md` names it. The ADR, section 13, lists these functions.
- A test reads a **[tune]** value from its table row, from the default `MatchConfig` or from a named constant, so a gate can change the value without touching a locked test. A literal number is allowed only where the number itself is the requirement: 5 body hits, 3 head hits, the rows of the section 6 test table that are not **[tune]**.

**Setting up state**

- `World::restoreState(const WorldState&)` copies the state and clears the event list. Only tests and tools call it. A test loads a map, reads `state()`, edits a copy, restores it, then ticks.
- `tests/support/` holds one helper that returns a neutral `MatchConfig`: `freezeTicks` 0, `zoneWinTicks` 0, `roundLimitTicks` 0, `skillsOn` false, `teamSize` 1. All other fields keep their defaults. Every ticket that adds a `MatchConfig` field adds its neutral value there. A change to `tests/support/` is shown in review as an item of its own.
- Every ticket that adds a `WorldState` field resets it at round start and tests that.
- Tests use fixture maps with only the entities they need, place players through `restoreState`, and read values from `state()`. A fixture map holds at least one spawn point per side, because `teamSize` 1 makes slots 0 and 5 active.
- The fixture maps of a ticket sit in its `tests/acceptance/<ticket>/` folder and are locked with the tests. Maps that several tickets share sit in `tests/support/maps/`.
- A damage test fires one shot from a restored state: the shooter stands still with `recoilOffset` zero and aims at the centre of the hit volume. The test derives the hits to kill from the damage of that shot, so spread and recoil cannot change the result.
- One smoke test per milestone runs the real map and the default config. T07, T13, T23, T30, T32, T34 and T38 each name it in an Accept line. Milestone 1 has no simulation, so it has none.

**Headless runs**

`project341 --headless --ticks N --seed S` runs bot matches with no human and stops after N ticks. When a match ends before that, the next one starts at once with the same options and the seed raised by 1. The run prints one `key=value` line per item and MUST exit with a non-zero code on an invalid state.

```
ticks=75000
hash=0123456789abcdef
matches=1
winners=a
rounds_a=7
rounds_b=5
draws=0
kills_a=41
kills_b=38
stuck=0
invalid=0
tick_ms_p50=0.21
tick_ms_p99=0.48
tick_ms_max=0.90
```

`matches` counts finished matches. `winners` holds one letter per finished match, in order: `a` or `b`. `rounds_a` and `rounds_b` add up over all matches of the run. `hash` is the state hash after the last tick.

An invalid state stops the run, and the report still comes. The counts include the last match, also when it did not end. The percentiles are nearest ranks of the time of one tick, bots included. A match that does not start and a report that cannot be written also give exit code 1.

**Command line**

| Flag                               | Meaning                                                                                                              |
| ---------------------------------- | -------------------------------------------------------------------------------------------------------------------- |
| `--map NAME`                       | Map to load. Default `arena01`                                                                                       |
| `--team-size N`                    | Players per team, 1–5. Default 5                                                                                     |
| `--bots 0`                         | Solo: the human alone on the map, no rounds, no timer, no win check. Any other value is an error                     |
| `--skill K`                        | Difficulty 1–5 for both teams. Default 3                                                                             |
| `--skill-a K`, `--skill-b K`       | Difficulty for one team. Each wins over `--skill`, in any order                                                      |
| `--chars-a LIST`, `--chars-b LIST` | Characters of one team: `teamSize` code names separated by commas, in slot order. Duplicates are allowed. The case of the letters must match. With `--bots 0`, `--chars-a` takes one name and `--chars-b` is an error. |
| `--rounds N`                       | `roundsToWin`: the rounds a team needs to win the match, 1 or more. Default 7                                        |
| `--seed S`                         | Match seed. Default: taken from the clock when the match starts                                                      |
| `--ticks N` | Run N ticks, then exit with code 0. Works with and without `--headless`. On a menu screen the ticks count as time and the world stands still. |
| `--quality LEVEL` | Quality `low` or `high` for this run. It overrides the setting and is not saved. It holds for the whole run, also after a change of the setting in the menu. |
| `--headless`                       | No window or sound. Needs `--ticks N`. Prints the report, exits. `--headless` does not go with `--bots 0`, `--screenshot` or `--size`.                                                      |
| `--benchmark FILE` | T40: replay a seeded bot match, write frame times to a CSV file, print `frame_ms_p99`. `--benchmark` does not go with `--headless`, `--screenshot`, `--size` or `--bots 0`. |
| `--screenshot FILE --size WxH`     | T15: draw one frame off-screen at that size, save a PNG, exit                                                        |
| `--version`                        | T42: print the name and the version, exit with code 0. No window, no log file                                        |

- When `--chars-a` or `--chars-b` is absent, the seeded auto-draft (section 15) fills that team.
- The match flags are `--map`, `--team-size`, `--bots`, `--skill`, `--skill-a`, `--skill-b`, `--chars-a`, `--chars-b`, `--rounds` and `--seed`. Any of them starts straight into the match; with none of them the menu opens. Until T38 adds the menu, the game always starts straight into a match.
- The match flags count for the first match only. `--headless` and `--screenshot` never open the menu.
- `--benchmark` is no match flag, and it never opens the menu: it starts straight into a match (decision 635). No key and no mouse button reaches the game in a benchmark. A benchmark that ends before its tick count gives exit code 1 and no report (decision 645).
- Until T26, every player has the base weapon only and no skills. Until T36, the auto-draft uses the small-roster rule of section 15 for every roster.
- Without `--headless`, `--ticks N` runs the game in its window for N ticks. A debug build logs every OpenGL error as a line that contains `GL error`, so such a run shows whether the drawing is clean.
- The benchmark uses seed 1 and 7500 ticks **[tune]**, with vsync off and the frame limit off, in a window of 1920×1080. It does not read the settings file. It writes one CSV row for each frame and prints `frame_ms_p99`, the 99 % frame time in milliseconds, as a nearest rank. `--seed` and `--ticks` change the run.

**Code style and static checks**

Each check gives the same result for the same commit on any machine. Once T41 is done, CI runs all of them and fails on any finding.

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
| Type, enum value                              | `CamelCase`                                               | `WorldState`, `EventType::Death` |
| Function, method, variable, parameter, member | `camelBack`                                               | `traceBox`, `playerCount`        |
| Constant                                      | `k` + `CamelCase`                                         | `kMaxPlayers`                    |
| Namespace                                     | `lower_case`                                              | `p341`                           |
| Macro                                         | `UPPER_CASE`, prefix `P341_`                              | `P341_ASSET_DIR`                 |
| File                                          | `lower_case`, `.h` and `.cpp`; headers use `#pragma once` | `world_state.h`                  |

`pm_aircontrol` and `pm_autohop` are the names shown in the tuning panel. The struct fields are `airControl` and `autoHop`.

## 12. Tickets

Create the ticket files (section 13) before T01 starts. Do the tickets in order unless dependencies allow otherwise. A dependency is met only when its status is `done`.

- Every ticket also reads the ADR and `docs/DECISIONS.md`.
- Each milestone ends with a gate ticket, and every ticket of the next milestone depends on it, directly or through another ticket. Milestone 6 has a second gate, T33, after the first four characters. Only a gate ticket has an **OWNER CHECK**: a person must play and approve. Judgement inside a milestone is collected and judged at the gate in one play session.
- An **OWNER** line is an action for the owner; it does not block `done`. No gate asks the owner to build and test on Windows by hand: CI does it (section 11).
- Each check has a tag: `[test]`, `[manual]` or `[owner]` (section 11). A ticket with no `[test]` check skips the scenario step.
- The Accept lines name the checks that must exist. `/core:plan` adds one criterion for every other rule in the ticket's Read sections that its Do covers. A rule that belongs to another ticket is context only. It also adds one for each decision from 111 on that names the ticket, and for each older decision that decision 119 gives to the ticket.

### Milestone 1: Foundation

**T01 Project setup**

- Depends on: none. Read: 1, 2, 3, 11, 13.
- Do: folders, CMake presets `debug`, `release` and `timing`, pinned dependencies, module libraries, the generated name header from section 1, `core` logging, one sample test, a test program for each folder under `tests/acceptance/` whose test cases all carry the label `<ticket>`, the `slow` and `timing` labels set per test case, an empty `tests/support/` library, the build step that copies `assets/` next to the executable, the compile definition that gives tests the asset folder, `tools/check_includes.py`, `docs/BACKLOG.md` with the debug overlay for bot beliefs and goals as its first item, `docs/BUILDING.md` (prerequisites and the configure, build, test and run commands for macOS and Windows), `.gitattributes`, `.editorconfig`, `.clang-format`, `.clang-tidy`, the `format` and `format-check` targets, the `lint` preset. Extend `.gitignore` and `docs/DECISIONS.md`.
- Do not: overwrite a file that already exists.
- Accept: `[manual]` a clean checkout configures, builds and passes tests using only the commands in `CLAUDE.md`. `[manual]` Adding an SDL include to `src/sim` fails the build. `[manual]` Adding a `render` include to `src/sim` fails `ctest`. `[manual]` `#include <chrono>` in `src/sim` fails `ctest`. `[manual]` A badly formatted file fails `format-check`. `[manual]` A variable named `Bad_Name` fails the `lint` build. `[manual]` Changing the display name in CMake changes it everywhere after a rebuild. `[manual]` A test program under `tests/acceptance/` that does not compile fails `ctest`, and every other test still builds and passes. `[manual]` A test case labelled `slow` runs in `release` and not in `debug`; one labelled `timing` runs only in the `timing` preset.

**T02 Window, input and main loop**

- Depends on: T01. Read: 1, 4, 5, 11.
- Do: SDL3 window, OpenGL 4.1 context, fixed-step loop, raw mouse, the mouse release rule of section 4, `UserCmd` creation with every button of section 4, fullscreen toggle, ImGui overlay with frame and tick times, a message box for a fatal error at startup, parsing of the flags `--map`, `--team-size`, `--bots`, `--skill`, `--skill-a`, `--skill-b`, `--seed`, `--rounds`, `--ticks` and `--quality`, the exit after `--ticks N` in a run with a window.
- Accept: `[test]` loop logic with a fake clock that returns absolute timestamps, with frame `i` at `round(i × 1e9 / fps)` ns: 1 s gives 125 ticks at 30, 60 and 1000 FPS; a 1 s stall runs 10 ticks; a short button press is not lost. `[test]` Every flag parses to its value, and a value outside its range is an error; `--skill-a` and `--skill-b` win over `--skill` in any order. `[test]` Held keys and latched presses give the right `UserCmd` buttons. `[manual]` `project341 --ticks 1250` in a debug build opens the window, exits with code 0 and logs no `GL error` line.

**T03 Gate: foundation**

- Depends on: T01, T02. Read: 2, 4, 11.
- Checklist: on macOS: the window opens; the mouse is captured and released; fullscreen toggles.
- Accept: `[manual]` debug and release build with zero warnings and pass all tests; `format-check` and the `lint` build are clean. `[manual]` The Windows CI jobs `windows-debug` and `windows-release` are green. `[owner]` OWNER CHECK: the checklist holds on macOS.

### Milestone 2: Movement

**T04 Map loading**

- Depends on: T03. Read: 5, 7, 11.
- Do: Valve 220 parser, brush faces, the entities and the `loadMap` errors of section 7, `tools/gen_arena01.py`, the committed `arena01.map` and `arena01.rules.toml`, the committed `boost01.map`, the shared fixture maps in `tests/support/maps/`.
- Accept: `[test]` a box gives 6 faces and 8 vertices; a ramp gives correct normals; broken files return an error with a line number and do not crash. `[test]` Every `loadMap` error of section 7; an entity of an unknown class is skipped. `[test]` `arena01` has 5 spawn points per side, 1 zone, 2 lane points and 1 jump pad. `[manual]` Running `gen_arena01.py` gives the two committed files byte for byte.

**T05 Collision**

- Depends on: T04. Read: 5, 7.
- Do: `traceBox`, bevel planes, grid.
- Accept: `[test]` traces against a floor, wall, ramp, edge and corner. `[test]` Every row of the trace results table. `[test]` Grid and brute force give the same result for 100,000 seeded random traces. `[manual]` Average trace under 5 µs in the `timing` preset.

**T06 Player movement**

- Depends on: T05. Read: 3, 5, 6, 7, 8, 11.
- Do: `World`, `MatchConfig` with the fields this ticket needs, `WorldState` with the PCG32 generator, `restoreState`, `World::load` with its spawn-count error, placing each active player on its spawn point at load with team A on side 0, the movement tick, crouch, walk, the `Jump`, `Land`, `Footstep` and `JumpPad` events, the event list and its cap, jump pads, the state hash, the validity check, the neutral `MatchConfig` helper in `tests/support/`.
- Accept: `[test]` every row in the section 6 test table. `[test]` An 18-unit step is climbed and a 19-unit step is not, on the ground. `[test]` A player holding forward walks up the north ramp and the south ramp onto the catwalks. `[test]` The jump pad rule in section 7 holds from the west, south and east sides of the pad. `[test]` Footsteps: one per 96 units above speed 160, none while walk is held or the player is crouched, at any speed. `[test]` `World::load` returns an error when a side has fewer spawn points than `teamSize`. `[test]` Events above `kMaxEvents` in one tick are dropped and counted. `[test]` 100,000 ticks of seeded random input cause no invalid state; two equal runs give equal hashes; no allocation in `tick`. `[test]` `restoreState` then `tick` gives the same hash as the run the state came from. `[manual]` A call of `restoreState` added under `src/` fails `ctest`.

**T07 Player collision**

- Depends on: T06. Read: 5, 6, 7.
- Do: movement against player boxes, standing on players, the rules that never create overlap, the rule for players that overlap anyway.
- Accept: `[test]` one test for each rule under "Player collision", except teleports, knockback and pull. `[test]` On `boost01`, a player on a standing teammate's head reaches the top of the 96-high block with a jump; from the floor it does not. `[test]` The smoke test of milestone 2: 100,000 ticks of seeded random input for 10 players on `arena01` with the default config cause no invalid state and no new overlap; two equal runs give equal hashes.

**T08 World rendering and camera**

- Depends on: T03, T07. Read: 4, 5, 6, 7, 10, 11.
- Do: brush renderer, grid textures, basic light, first-person camera, interpolation, the map and `World` wired into the app loop, a plain box for every other player, debug line drawing, `setMoveTuning` and the live tuning panel for movement, speed meter.
- Accept: `[test]` blended positions for `alpha` 0, 0.5 and 1; the camera angles of the human are not blended. `[test]` The brushes of `arena01` are drawn in at most 20 batches. `[manual]` `project341 --ticks 1250` in a debug build draws `arena01`, exits with code 0 and logs no `GL error` line.

**T44 Ramp freeze**

- Depends on: T07. Read: 5, 6, 7, 11.
- Do: the rule of section 7 for a box that is behind a plane of a brush by at most 0.01 units, in `traceBox` and `traceBoxBruteForce`. The rules for player boxes do not change.
- Accept: `[test]` a player whose box is 0.005 units behind the plane of a ramp moves up, down and along the ramp and can jump off it, and the state stays valid. `[test]` A trace from a start behind a plane by less than 0.01 units stops at fraction 0 into the brush and is free away from it; a deeper start gives the "start inside a brush" row. `[test]` `slow`: seeded random input for players on a ramp, with a post and with other players as the second surface, causes no invalid state; the same input fails without the rule. `[test]` The locked tests of T05, T06 and T07 pass. `[manual]` Average trace under 5 µs in the `timing` preset.

**T09 Gate: movement**

- Depends on: T04, T05, T06, T07, T08, T44. Read: 4, 6, 7.
- Checklist: mouse feel; on Windows: the window opens, the mouse is captured and released, fullscreen toggles; walking, strafe-jumping, both ramps and the jump pad; walk; running into idle players; a boost from a teammate's head onto the block of `boost01`, started with `--map boost01 --team-size 2`; an attempt to reach the south shelf from the south catwalk; the layout of `arena01` in TrenchBroom and in the game, which closes draft D15.
- Values to try: `pm_autohop`, `pm_aircontrol`, the walk speed factor, the layout of `arena01`, the 5 % limit of the measured rules.
- Accept: `[owner]` OWNER CHECK: the mouse feels direct on macOS and Windows, and everything on the checklist feels right.

### Milestone 3: Round game

**T10 Teams, spawns and rounds**

- Depends on: T09. Read: 1, 7, 8, 11.
- Do: the remaining `MatchConfig` fields of section 8 except `characters` and `skillsOn`, the two zone counter fields, teams and sides, the four phases, the freeze, the round result rules except the zone, draws, the score, the side swap and the placement at round start, the match end, the full reset, solo mode, the match events with the `MatchPhase` event on the first tick of every round.
- Accept: `[test]` one test for each rule under "Rounds" except the zone and the counts. `[test]` The round-limit order as one table: living players, total health, zone counter, draw. `[test]` After a round start every player field that exists so far has its round-start value. `[test]` The first tick of every round emits `MatchPhase`, also the first tick after `load` and with `freezeTicks` 0. `[test]` A draw gives no point and does not count toward the side swap. `[test]` Solo mode never leaves `Playing`.

**T11 Zone**

- Depends on: T10. Read: 7, 8.
- Do: zone unlock, the two counters, the zone win, the `World::load` error for a map with no zone.
- Accept: `[test]` a counter does not run before the unlock, with an enemy in the zone, or with nobody in the zone. `[test]` A counter keeps its value when the team leaves. `[test]` The first team to `zoneWinTicks` wins the round. `[test]` `zoneWinTicks` 0 switches the zone off. `[test]` `World::load` returns an error when the zone is on and the map has no zone.

**T12 Base weapon and damage**

- Depends on: T10. Read: 5, 8.
- Do: the weapon table with the base weapon row, firing, traces against hit volumes, hit zones, falloff, damage steps 1, 5 and 6 with the `shield` field, death, the kill and death counts, the `WeaponFire`, `Impact`, `Damage` and `Death` events. Damage steps 2 to 4 come with the first weapon or effect that uses them.
- Accept: `[test]` hits to kill as one table: body, head and legs at close range, at `falloffStart`, halfway and at `falloffEnd`, each derived from one shot. `[test]` The head box is tested first; the leg split; crouched volumes. `[test]` A shield set through `restoreState` absorbs damage before health. `[test]` A shot passes through a teammate and hits the enemy behind. `[test]` Dead players are not hit. `[test]` Fire is ignored in `Freeze` and `RoundEnd`. `[test]` Killing the last enemy ends the round. `[test]` A kill counts for the attacker, and a death for the victim.

**T13 Spread, recoil and reload**

- Depends on: T12. Read: 8.
- Do: spread, recoil, magazine, reserve, reload.
- Accept: `[test]` the spread formula as one table: speeds 0, 80, 200, 320 and 500, airborne, crouched. `[test]` 10,000 seeded offsets lie inside the disc, and their mean radius is two thirds of the disc radius, ±2 %. `[test]` Recoil adds, stops at `recoilMax`, recovers and resets. `[test]` The simulation never writes view angles. `[test]` Every rule under "Ammo and reload" that needs one weapon. `[test]` The smoke test of milestone 3: one scripted round on `arena01` with the default config runs from the freeze to a round result. `[test]` Two equal runs give equal hashes.

**T14 Combat visuals**

- Depends on: T08, T13. Read: 5, 10.
- Do: box-built players in team colours with code-driven leg and torso motion, weapon view, tracers, sparks, hit flash, the death burst and the hidden model of a dead player, the particle pool, the camera drawn with `recoilOffset`.
- Accept: `[test]` 4096 particles cause no allocation, and the particle limit is never exceeded. `[test]` Every effect of this ticket starts from a `GameEvent`. `[manual]` `project341 --ticks 1250` in a debug build exits with code 0 and logs no `GL error` line.

**T15 HUD**

- Depends on: T11, T14. Read: 8, 10, 11.
- Do: 2D quads and text in `render`, the font, the HUD items that exist so far, the round-end banner, the content of the match-end scoreboard, `--screenshot`.
- Accept: `[test]` every HUD element stays on screen at 1280×720, 1920×1080, 2560×1440 and 3440×1440. `[test]` The crosshair gap follows the formula of section 8. `[manual]` Screenshots at those sizes are committed under `docs/tickets/T15-hud/`.

**T16 Sound**

- Depends on: T02, T13. Read: 10.
- Do: sound generator, playback, positional audio, volume control.
- Accept: `[test]` every event type has a sound or a listed reason for none. `[test]` When the audio device fails to open, which the test injects, `audio` still takes events and plays nothing.

**T17 Gate: round game**

- Depends on: T10, T11, T12, T13, T14, T15, T16. Read: 5, 8, 10.
- Checklist: shooting idle players at rest, while moving and in the air; recoil; reload; head, body and leg hits are easy to read; tracers, the hit flash, the weapon view and the crosshair; freeze, round end and the zone display are clear; no sound is irritating.
- Values to try: the base weapon row, the crouch spread factor, the freeze and round-end times, the head box and the leg split.
- Accept: `[owner]` OWNER CHECK: the base weapon feels right, and a round is easy to follow.

### Milestone 4: Bots

**T18 Navigation**

- Depends on: T17. Read: 5, 6, 7, 9.
- Do: graph generation with 8 neighbours, link checks, A\*, debug drawing.
- Accept: `[test]` a path exists from every spawn point to the zone, to both lane points and to every other spawn point. `[test]` No link passes through a solid. `[test]` Every measured rule of `arena01` in section 7, with the data of `arena01.rules.toml`. `[test]` No navigation node on a boost block or on the south shelf can be reached from a spawn point, and the nodes on the north shelf only through the jump pad. `[manual]` Generation takes under 2 s and the search of section 9 under 0.4 ms, in the `timing` preset.

**T19 Bot movement**

- Depends on: T18. Read: 5, 6, 7, 9.
- Do: the path follower through `UserCmd` with its readable path, jumps, drops, the jump pad, the stuck rule, avoidance.
- Accept: `[test]` the path follower reaches the zone, both lane points and both catwalks from every spawn point within 30 s each. `[test]` A path follower sidesteps a teammate inside its 48-unit trace, and steps out of the human's path strip at right angles. `[test]` A blocked path follower counts one stuck event, and its path changes. `[test]` `slow`: the stuck check of section 9 for 10 path followers.

**T20 Perception**

- Depends on: T18. Read: 5, 9.
- Do: sight, hearing, memory, team knowledge, the "in a fight" state, the beliefs that tests can read.
- Accept: `[test]` a bot has no belief about a silent enemy behind it or behind a wall. `[test]` Each sound except skill use, which T30 tests, is heard inside its radius and not outside; a walking or crouching enemy is not heard. `[test]` A heard position is within 64 units of the real one. `[test]` Memory expires at 5 s, and beliefs clear at round start. `[test]` A bot knows its teammates through walls; an enemy seen by one bot is not known to another. `[test]` A player is in a fight for 2 s after it deals or takes damage, and not after that.

**T21 Decisions and round plan**

- Depends on: T19, T20. Read: 7, 8, 9.
- Do: goal scoring, the round plan, lane posts, claimed positions, the escort, the goal and the team data that tests can read.
- Accept: `[test]` one test for each goal row except "Retreat to teammates", which T30 tests. `[test]` The 1.15 factor keeps the current goal against a score up to 15 % higher. `[test]` Every row of the round plan places exactly the bots it names. `[test]` No two bots claim one position. `[test]` The escort follows the human and holds within 256 units. `[test]` Equal seeds give equal plans.

**T22 Aiming and gunplay**

- Depends on: T13, T21. Read: 5, 8, 9, 11.
- Do: turn limits, aim error, reaction time, head aim, recoil compensation, bursts, stopping to shoot, the reload rule, strafing, the bots wired into the game with the difficulty of each team passed to its `BotTeam`, the headless loop for one match that its match test uses.
- Accept: `[test]` the turn speed never exceeds the limit of the difficulty. `[test]` A bot does not fire before its reaction time. `[test]` A bot with the base weapon fires only at speed 80 or under. `[test]` The reload rule. `[test]` `slow`: in 20 headless matches with seeds 1 to 20, `roundsToWin` 4, difficulty 5 for team A and difficulty 1 for team B, team A wins at least 18.

**T23 Headless matches**

- Depends on: T22. Read: 8, 9, 11.
- Do: the headless command with the run over several matches, its report, a `slow` match test with 10 bots for 75,000 ticks on 3 seeds.
- Accept: `[test]` `slow`, the smoke test of milestone 4: no invalid state; at least 20 kills in total and at least 5 rounds that gave a point per run; the stuck check of section 9 for 10 bots; equal seeds give equal hashes on the same build. `[test]` The report has every key of section 11. `[manual]` 99% of ticks at or under 1.0 ms in the `timing` preset.

**T24 Spectating and team display**

- Depends on: T15, T22. Read: 4, 9, 10.
- Do: spectating, the fast-forward key, teammate markers through walls, the team health list, the scoreboard on Tab.
- Accept: `[test]` the first spectated player is the escort, or the next living teammate in slot order when the escort is dead; the fire key cycles through living teammates only, in slot order; when the watched player dies, the view moves to the next one. `[test]` At 60 FPS or more, fast-forward runs four times the ticks and stops when the round ends. `[test]` The new HUD elements stay on screen at the four sizes of T15.

**T25 Gate: bots**

- Depends on: T18, T19, T20, T21, T22, T23, T24. Read: 8, 9.
- Checklist: one full match of 5v5 at difficulty 3; about three rounds each at difficulty 1 and 5, with `--rounds 2`; the escort; teammates that block the way; spectating after death; sound direction is clear; the Windows result of the T22 match test, as the number of matches that team A won.
- Values to try: the goal scores, the difficulty table, the round plan rows, the zone times, the round limit, the hearing radii, the footstep distance, the "in a fight" time, the lane post share, the escort radius, the bot thresholds 0.02 and 900.
- Accept: `[manual]` The slot-order measurement of section 8 is in the ticket: in 20 headless matches at equal difficulty with seeds 1 to 20, team A wins 14 or fewer, or a new ticket for the tick order exists. `[owner]` OWNER CHECK: 5v5 with the base weapon only is fun, and difficulty 3 is a fair and believable opponent.

### Milestone 5: Skills and the first two characters

**T26 Characters and loadout**

- Depends on: T25. Read: 8, 11, 14, 15.
- Do: the character table with Bolt and Mast, their weapon rows, `MatchConfig.characters`, `--chars-a` and `--chars-b`, `autoDraft` with the small-roster rule, the signature weapon slot, weapon switch.
- Accept: `[test]` each character spawns with the base weapon and its signature weapon. `[test]` A switch takes 50 ticks, and the weapon cannot fire during it. `[test]` A switch cancels a reload and loses the progress; a holstered weapon does not reload; recoil resets on a switch. `[test]` Duplicate characters are accepted; an unknown code name is an error. `[test]` The small-roster rule: the auto-draft gives every slot a weighted random character, and equal seeds give equal results.

**T27 Pellets and zoom**

- Depends on: T26. Read: 8, 10, 14.
- Do: several traces per shot, the zoom state, the zoomed field of view and mouse sensitivity in `app`.
- Accept: `[test]` each pellet has its own offset and its own hit zone. `[test]` The four conditions for zoom; `spreadZoomed` replaces `spreadStill`; zoom drops after a shot and returns after the fire interval plus the zoom-in time. `[test]` Long rifle: one head hit kills, also through a shield of 50; one body hit does not; two body hits kill.

**T28 Skill system**

- Depends on: T26. Read: 6, 7, 8, 14.
- Do: the three skill buttons, skill rows, cooldowns, `MatchConfig.skillsOn`, the deliveries and effects that Bolt and Mast use, effect storage, the `SkillUse` event, the reset at round start.
- Do not: build a delivery or an effect that no built character uses.
- Accept: `[test]` one test for each rule under "Skill mechanism". `[test]` One test for each delivery and each effect of the six skills, with the values of their rows. `[test]` Knockback from a skill stops at a player box. `[test]` Control skills do not affect teammates; Protect skills do not affect enemies. `[test]` A full area array blocks the skill and starts no cooldown. `[test]` No effect is left after a round start. `[test]` No allocation in `tick`; two equal runs give equal hashes.

**T29 Skill and character visuals**

- Depends on: T15, T28. Read: 10, 14.
- Do: character models from the data table, name tags, the four effect kinds, cooldown icons, the shield on the HUD, sounds per effect kind and weapon kind, the weapon view of the signature weapons.
- Accept: `[test]` the head part of every character model equals the head box. `[test]` Every skill row maps to an effect kind, a colour and a sound. `[test]` The new HUD elements stay on screen at the four sizes of T15. `[manual]` `project341 --ticks 1250` in a debug build exits with code 0 and logs no `GL error` line.

**T30 Bot skill and weapon use**

- Depends on: T22, T27, T28. Read: 8, 9, 14.
- Do: the trigger routine, the aim rules per delivery, the skill-use chance, weapon choice by range, zoom use.
- Accept: `[test]` each trigger that Bolt and Mast use, once true and once false. `[test]` The skill-use chance of each difficulty over 10,000 seeded draws, ±2 percentage points. `[test]` The signature weapon inside its range, the base weapon outside it or without ammunition. `[test]` A skill row without a trigger fails a test. `[test]` A skill use is heard inside 600 units and not outside. `[test]` A bot at low health retreats to a living Mast on its team, and not with Bolt only. `[test]` `slow`, the smoke test of milestone 5: the match test of T23 with Bolt and Mast on both teams, in which a bot uses every skill of Bolt and Mast at least once.

**T31 Gate: skills**

- Depends on: T26, T27, T28, T29, T30. Read: 8, 14.
- Checklist: matches with Bolt and with Mast; every skill used by the owner; a look at how the bots use the skills; both signature weapons.
- Values to try: the skill rows and the signature weapon rows of Bolt and Mast, the shield cap, the zoom-in time, the switch time.
- Accept: `[owner]` OWNER CHECK: both characters are fun, their skills are easy to read, and the bots use them sensibly.

### Milestone 6: Roster

**T32 Characters 3 to 6**

- Depends on: T31. Read: 5, 6, 7, 8, 9, 10, 11, 14.
- Starts as `blocked`: the owner first approves the full rows of four more characters, the exact rules of the effects and weapon kinds they need, who a Protect area reaches with the `aim_point` and `around_self` deliveries, and whether a vision cloud blocks bot sight and the `cone` and `aim_ally` deliveries. All of it goes into section 14 and section 8. The unblock step copies the approved rows into T33 and gives both `--chars` lists of the match test.
- Do: the four rows, the new deliveries, effects and weapon kinds, the damage steps where they are the first to use them, their visuals, sounds and bot triggers, bot use of the new weapon kinds.
- Accept: `[test]` one test for each new rule. `[test]` These table tests pass for all 6 characters: the target rule of T28 (Control skills do not affect teammates; Protect skills do not affect enemies), the head part and the skill row mapping of T29, and the trigger check of T30. `[test]` `slow`, the smoke test of milestone 6: the match test of T23 with all 6 characters.

**T33 Gate: roster of 6**

- Depends on: T32. Read: 8, 14.
- Checklist: three rounds with each new character; every new skill and weapon.
- Values to try: the rows of the four new characters.
- Accept: `[owner]` OWNER CHECK: the 6 characters are distinct, fair and fun.

**T34 Characters 7 to 12**

- Depends on: T33. Read: 5, 6, 7, 8, 9, 10, 11, 14.
- Starts as `blocked`, like T32, for the last six characters. The unblock step copies the approved rows into T35 and gives both `--chars` lists of the match test.
- Do: the six rows, the new deliveries, effects and weapon kinds, the damage steps where they are the first to use them, their visuals, sounds and bot triggers, bot use of the new weapon kinds.
- Accept: `[test]` one test for each new rule. `[test]` These table tests pass for all 12 characters: the target rule of T28 (Control skills do not affect teammates; Protect skills do not affect enemies), the head part and the skill row mapping of T29, and the trigger check of T30. `[test]` `slow`: the match test of T23 with all 12 characters.

**T35 Gate: roster of 12**

- Depends on: T34. Read: 8, 14.
- Checklist: three rounds with each new character; every new skill and weapon.
- Values to try: the rows of the six new characters.
- Accept: `[owner]` OWNER CHECK: the 12 characters are distinct, fair and fun.

### Milestone 7: Release

**T36 Draft**

- Depends on: T35. Read: 11, 14, 15.
- Do: the draft functions `draftStart`, `draftTurn`, `draftBotChoice`, `draftApply` and `draftCharacters`, the bot captain, the full draft inside `autoDraft`.
- Accept: `[test]` the order of turns for `teamSize` 1 to 5. `[test]` A banned or taken character is an error. `[test]` Over 10,000 seeded bot choices, each character's share follows its weight, ±2 percentage points. `[test]` Equal seeds give equal drafts. `[test]` A finished draft gives the character of each slot in the order of section 15, with the human's chosen character in slot 0. `[test]` With the full roster, the auto-draft bans and never gives one character twice.

**T37 Settings**

- Depends on: T35. Read: 4, 10.
- Do: the TOML settings file, every setting of section 10, key bindings.
- Accept: `[test]` settings written and read back are equal. `[test]` Each value outside its range falls back to its default with a log message; a corrupt file loads the defaults. `[test]` Every action of section 4 can be bound, and one key cannot hold two actions.

**T38 Menus and draft screen**

- Depends on: T36, T37. Read: 4, 10, 11, 15.
- Do: the menu state model of section 10, main menu, team size and difficulty, the draft screen, pause, the app state of the match result screen, the settings screens, the start into the menu when no match flag is given.
- Accept: `[test]` every screen can be reached and left with the keyboard only and with the mouse only, shown on the menu state model. `[test]` The draft screen offers only characters that are not banned or taken. `[test]` A setting changed through the menu state model is read back by a fresh load of the settings file. `[test]` Any match flag starts straight into the match; with no match flag the menu opens. `[test]` The smoke test of milestone 7: the result of the auto-draft starts a match on `arena01` with the default config.

**T39 Lighting pass**

- Depends on: T37. Read: 7, 10.
- Do: the light list for the owner, shadow map, ambient light, point lights, quality levels low and high.
- Accept: `[test]` low quality switches the shadow pass off. `[manual]` `project341 --seed 1 --ticks 1250` in a debug build, once with `--quality low` and once with `--quality high`, exits with code 0 and logs no `GL error` line.

**T40 Performance pass**

- Depends on: T38, T39. Read: 1, 4, 11.
- Do: benchmark mode that replays a seeded bot match, writes frame times to CSV and prints `frame_ms_p99`; fix the largest measured costs only.
- Accept: `[manual]` benchmark numbers before and after are in the ticket, with the machine named, and the 99 % frame time after is not above the one before. `[manual]` No gameplay test changes.

**T41 Continuous integration**

- Depends on: T40. Read: 2, 11.
- Do: GitHub Actions for macOS and Windows, debug and release. `.github/workflows/windows.yml` already builds and tests on Windows (decision 187): extend it. Upload a Windows release zip with the `.exe` and `assets/`. Link the MSVC runtime statically. Cache the dependency builds: macOS runner minutes are billed at about ten times the Linux rate. One macOS job also runs `format-check` and the `lint` build. The release jobs run the `slow` tests.
- Accept: `[manual]` all jobs are green. `[manual]` The zip contains no debug DLL dependency.
- OWNER: make the CI checks required on `main`, if the GitHub plan allows it.

**T42 Release build**

- Depends on: T40, T41. Read: 1, 2, 10.
- Starts as `blocked`: the owner first agrees the crash log design, the version scheme, the macOS architecture and the place where the zips are published.
- Do: version number, icon written by `tools/gen_icon.py` (standard library only), crash log, `THIRD_PARTY.md`, player `README.md`, tagged Windows zip and macOS app zip from CI. Code signing costs money, so the macOS app is ad-hoc signed and not notarized, and the Windows exe is unsigned; the player `README.md` explains how to open them.
- Accept: `[manual]` tagging a commit produces both zips. `[manual]` Every dependency and font licence is listed.

**T43 Gate: release**

- Depends on: T36, T37, T38, T39, T40, T41, T42. Read: 1, 10, 15.
- Checklist: the Windows zip on a PC with no developer tools; the macOS app zip on the development Mac; a full match from the menu through the draft; every settings screen; the benchmark on the owner's Windows PC.
- Values to try: the light list of section 7, the sun and ambient constants of `render/lighting.h`, the quality levels, the draft weights.
- Accept: `[owner]` OWNER CHECK: both zips run, the benchmark prints a `frame_ms_p99` at or under 4.17 on the owner's Windows PC, players stay easy to see everywhere, and the draft and menus are clear.

**T45 Windows console window**

- Depends on: T42. Read: 1, 2, 11.
- Do: a release build on Windows opens no console window of its own. A start from a terminal, or with the output in a pipe or a file, still prints the line of `--version`, the reports of `--headless` and `--benchmark`, the `[error]` line of a wrong command line and the `[crash]` block. The exit codes stay. macOS does not change.
- Do not: add a dependency; change what the program prints, or the debug build.
- Accept: `[manual]` the Windows exe of a release build is a program of the GUI subsystem. `[manual]` The tests that read the output of the game still pass on Windows.
- OWNER: start the exe of the new zip by double click on the Windows PC, and run `--version` and `--benchmark` in a Command Prompt.

### Milestone 8: Art

Decisions 669 to 673 hold the choices of this milestone, and decisions 778 to 792 those of its second pass, T55 to T60. Blender runs on the development Mac only, so every check that needs Blender is `[manual]`.

**T46 Art sources and export tools**

- Depends on: T43. Read: 1, 2, 10.
- Do: download the four packs of Quaternius that decision 672 names into `art/`, with no account. `art/` goes into `.gitignore`. `assets/sources.toml` and `tools/check_assets.py` with a `--self-test`; the macOS CI job that runs `format-check` also runs the check. The art sources in `THIRD_PARTY.md`. `tools/blender/export_glb.py`, which builds one `.glb` from one row of data: the source file, the scale, the nodes and the material names. The audit of the free parts, written into the ticket: the clip of each state and of the hold pose of section 10, the bone names and the bone count of the rig, the model for each of the 13 weapons, and the body and the attachments for each of the 12 characters. `docs/BUILDING.md` names Blender, its version and the commands.
- Do not: use an account, pay, or take a file from another source or under another licence. Stop and ask the owner when a pack needs an account, or when the free part has no clip for a state or for the hold pose.
- Accept: `[manual]` `python3 tools/check_assets.py` reports no problem, and `--self-test` finds each of the four faults of section 10. `[manual]` the export script writes the `.glb` of one gun in the background mode of Blender, and Blender reads it back with the nodes `muzzle` and `grip`. `[manual]` the ticket holds the audit, and every state of section 10 and the hold pose have a clip.
- OWNER: read the audit and name the changes before T50 to T52 start.

**T47 World textures**

- Depends on: T46. Read: 2, 7, 10, 11.
- Do: `stb_image` in `stb_impl.c` and the image loader of `render`. The material rows. The texture sets of `floor`, `wall` and `trim` from ambientCG or Poly Haven, with their rows in `assets/sources.toml`. Tangent and bitangent of a face. The normal image, the specular term and the linear light of section 10 in the world shader. Mipmaps and filtering. First values of the sun and ambient constants for linear light.
- Do not: change the `.map` files, the map parser or the material names.
- Accept: `[test]` the image loader reads a PNG and a JPEG fixture into RGBA8 with the right size and the right corner pixels; a missing file and a broken file each give an error with a message. `[test]` Every material name of section 7 has a material row; `floor`, `wall` and `trim` have a texture set whose three images exist and are 1024 × 1024. `[test]` For a face of each of the six axis directions and for one sloped face, tangent, bitangent and normal are unit vectors at right angles, and the tangent and the bitangent point where u and v grow. `[test]` The conversion from sRGB to linear and back, as a table of values. `[manual]` `project341 --seed 1 --ticks 1250` in a debug build, once with `--quality low` and once with `--quality high`, exits with code 0 and logs no `GL error` line. `[manual]` A screenshot of `arena01` shows the three texture sets. `[manual]` `python3 tools/check_assets.py` reports no problem.

**T48 Sky**

- Depends on: T47. Read: 7, 10.
- Do: one sky image of Poly Haven with its rows in `assets/sources.toml`, the script of `tools/blender/` that writes the six faces, the cube map, the sky drawn behind the world.
- Accept: `[test]` the six images exist and are 1024 × 1024. `[test]` The brightest part of the cube map lies within 10 degrees of the sun direction of `render`. `[manual]` The run of T47 with both quality levels logs no `GL error` line. `[manual]` A screenshot of `arena01` shows the sky above the walls.

**T49 Model loading**

- Depends on: T46. Read: 2, 5, 10, 11.
- Do: cgltf by `FetchContent`, pinned, and in `THIRD_PARTY.md`. `loadModel` in `render`, with no OpenGL call: meshes with positions, normals, texture coordinates and indices, the materials, the named nodes, the change to Z-up, the triangle limit and the errors of section 10. A test fixture may be a `.gltf` text file with its data inside.
- Do not: read a skeleton or a clip (T51), or draw a model (T50).
- Accept: `[test]` a fixture with one mesh gives its positions, normals, texture coordinates and indices as written, turned to Z-up. `[test]` A fixture with two materials gives each name, base colour and roughness, and the pixels of the image inside the file. `[test]` A fixture with the nodes `muzzle` and `grip` gives both with their transforms in Z-up. `[test]` Each of these is an error with a message: a missing file, a file that is no glTF, a file with no mesh, a mesh with no normals, a model over the triangle limit. `[test]` Every file under `assets/models/` loads. `[manual]` `THIRD_PARTY.md` lists cgltf with its licence, and `docs/DECISIONS.md` holds the pin.

**T50 Weapon view models**

- Depends on: T49. Read: 8, 10, 11.
- Do: the model shader with a normal matrix, the draw of a model with no skeleton, the look row of each of the 13 weapons, the weapon models built by the export script with the nodes `muzzle` and `grip`, the placement by the muzzle point, the tint of section 10 on the model. `viewBoxes` leaves `WeaponRow`, and the box code of the weapon view leaves `render`. The locked tests that read `viewBoxes` change by the unlock steps.
- Do not: change the muzzle point, the motion of the weapon view or the tracers. No arms and no hands.
- Accept: `[test]` every weapon row has a look row, its model loads and has the nodes `muzzle` and `grip`, and no two weapons share a model. `[test]` For every weapon the view transform puts `muzzle` on the muzzle point. `[test]` For every weapon, at 16:9 and at 4:3, no vertex is left of the screen centre or above it, and every vertex is in front of the near plane. `[test]` The normal matrix, as a table: a turn, a uniform scale and a scale that differs by axis. `[manual]` The run of T47 with both quality levels logs no `GL error` line. `[manual]` A screenshot for the base weapon and for one weapon of each other weapon kind shows the model at the lower right.

**T51 Skinned characters**

- Depends on: T46, T49. Read: 6, 8, 10, 11, 14.
- Do: the skeleton and the clips in `loadModel`. The pose function. The clip table, the states, the clip rate and the blend of section 10. `kMaxBones`, set from the rig that T46 measured. Skinning in the colour pass and in the shadow pass. The body models built by the export script, with the clips, the `team` material and the size of section 10. The hold pose and the spine. Every player has the first body model. `model` leaves `CharacterRow`, and the box code of the characters leaves `render`. The locked tests that read the box table change by the unlock steps.
- Do not: write code for one character, one clip or one body. A dead player has no clip: it is not drawn.
- Accept: `[test]` a fixture with two bones and one clip gives the pose at five times, also between two keys and after the end of the clip, which loops. `[test]` The skinned positions of the vertices of the fixture in that pose. `[test]` The state, as a table of speed, direction, ground and crouch, with the values on both sides of each limit. `[test]` The clip rate at the clip speed, below 0.5 and above 2.0. `[test]` The blend weights at 0, 0.05 and 0.1 seconds after a change of state. `[test]` The same run of ticks and the same `alpha` give the same pose twice. `[test]` Every body model has at most `kMaxBones` bones and at most 4 weights for a vertex, which add up to 1, and obeys the `team` share and the size rules, standing and crouched. `[test]` Every state and the hold pose have a clip in every body model. `[manual]` The run of T47 with both quality levels logs no `GL error` line. `[manual]` A screenshot shows players of both teams as models, with their shadows at high quality.

**T52 Character looks and the weapon in hand**

- Depends on: T50, T51. Read: 10, 14.
- Do: the look row of each of the 12 characters: body, accent colour and attachments. The attachment models, from the packs or made in Blender from their parts. The `accent` material. The weapon in hand.
- Accept: `[test]` every character row has a look row; its body and its attachments load, and every bone that it names is in the body. `[test]` No two look rows are equal. `[test]` In the idle clip and in the crouch clip, every attachment of every character obeys the size rules of section 10. `[test]` For the fixture skeleton in two poses, the `grip` node of the weapon in hand lies on the bone of the right hand. `[test]` A player with no character has the first body and no attachment. `[manual]` The run of T47 with both quality levels logs no `GL error` line. `[manual]` Screenshots that together show all 12 characters show 12 looks.

The tickets T55 to T60 are the second art pass. They come before T53, so here the numbers are not the order.

**T55 Map materials and detail brushes**

- Depends on: T52. Read: 2, 7, 10, 11.
- Do: the material names `clip`, `panel`, `plate`, `hazard` and `dark` of section 7 and their material rows. The texture sets of `panel`, `plate`, `hazard` and `dark` from ambientCG, with their rows in `assets/sources.toml`. The `detail` entity: the map parser, `MapData` and the world mesh. The dressing tables of `tools/gen_arena01.py` for the materials of the solid brushes and for the `detail` brushes, with the checks of the dressing rules of section 7. `tests/support/arena01_layout.map`, a copy of `arena01.map` as T52 left it. The locked test of T04 that lists the six material names changes by the unlock steps.
- Do not: change a plane of a solid brush, an entity of the layout or `arena01.rules.toml`. No texture set in a team colour. No `clip` brush and no prop (T56). No texture coordinates from the `.map` file (backlog).
- Accept: `[test]` every material name of section 7 has a material row; the seven names with a texture set have three images of 1024 × 1024; `clip` and `sky` are not drawn. `[test]` A fixture map with a `detail` brush: it is not among the solid brushes, a trace passes through it, and the world mesh holds its faces with its material. `[test]` The solid brushes of `arena01` have the planes of `arena01_layout.map`, and the other entities of the layout are equal. `[test]` Every `detail` brush of `arena01` obeys the decoration rule, and the dressing maps onto itself under a half turn. `[test]` Each of the seven materials with a texture set is on a drawn face of `arena01`. `[manual]` The run of T47 with both quality levels logs no `GL error` line. `[manual]` Screenshots of a lane, the court and the zone room show the new materials. `[manual]` `python3 tools/check_assets.py` reports no problem. `[manual]` `ctest --preset release` passes, and under `tests/acceptance/` only the unlocked test of T04 changed.

**T56 Map props**

- Depends on: T55. Read: 2, 7, 10, 11.
- Do: download the pack "Modular Sci-Fi MegaKit" of Quaternius into `art/`, with no account. The audit, written into the ticket: the models taken, with their size, their triangles and their image. The prop models, built by the export script into `assets/models/props/`, with one shared image file for a trim sheet. The `prop` entity: the map parser with its errors, and `MapData`. The draw of the props with the model shader, and their shadow at high quality. The material `clip` in the dressing table: the four crates of the outer lanes, and each other brush that gets a prop. The props of the dressing table, with the checks of the dressing rules.
- Do not: give a prop a collision, or read a prop in `sim` or `bots`. No emissive image and no normal image. No pack of another source. Stop and ask the owner when the pack needs an account.
- Accept: `[test]` a fixture map with two `prop` entities gives their origin, angle and model in file order; each of these is an error with a message: more than 256 props, an angle that is no multiple of 90, a prop with no `model`. `[test]` The model matrix of a prop, as a table of the four angles. `[test]` A `clip` face blocks a trace and is not in the world mesh. `[test]` Every prop of `arena01` names a model that loads, and two props that name one image file load it once. `[test]` Every `clip` brush of `arena01` has exactly one prop, within 4 units on every side; every other prop obeys the decoration rule; the dressing maps onto itself under a half turn. `[test]` The four crates of the outer lanes are `clip` brushes. `[test]` The solid brushes of `arena01` have the planes of `arena01_layout.map`. `[manual]` The run of T47 with both quality levels logs no `GL error` line. `[manual]` Screenshots of a lane, the court and the zone room show the props, with their shadows at high quality. `[manual]` `python3 tools/check_assets.py` reports no problem. `[manual]` `ctest --preset release` passes, and no test of an older ticket changed.

**T57 Arms in the weapon view and the left hand**

- Depends on: T52. Read: 8, 10, 11.
- Do: `arms.glb`, built by the export script from the first body model. The node `support` in the export row of each weapon that a second hand holds. The two-bone solve of the left arm in the pose function, for the body in the world and for the arms in the view. The arms in the weapon view: the hold pose, the right hand on `grip`, the team colour and the tint.
- Do not: change the muzzle point, the place or the motion of the weapon model, or the tracers. No pose and no code for one weapon.
- Accept: `[test]` the two-bone solve, as a table: a target in reach puts the hand on it within 0.01 units, a target out of reach gives a straight arm that points at it, and both bones keep their length. `[test]` For every weapon with a `support` node, in the hold pose of the body, the bone of the left hand lies within 1 unit **[tune]** of the node; a weapon with no such node leaves the left arm as the hold pose has it. `[test]` `arms.glb` loads, and each of its bones is a bone of the first body model. `[test]` For every weapon, at 16:9 and at 4:3, no vertex of the arms is above the screen centre, and the cut end of each arm is outside the screen. `[test]` The same tick and the same `alpha` give the same pose of the arms twice. `[manual]` The run of T47 with both quality levels logs no `GL error` line. `[manual]` A screenshot for the base weapon and for one weapon of each other weapon kind shows both arms, with the right hand on the grip. `[manual]` A screenshot of a character with a short gun, seen by another player, shows the left hand on the gun.

**T58 Audit of the character bodies**

- Depends on: T52. Read: 1, 10, 14.
- `blocked` until the owner has put the packs "Ultimate Modular Men" and "Ultimate Modular Women" of Quaternius into `art/`. Their files are on Google Drive, which refuses the download of a script (decision 782).
- Do: the audit, written into the ticket. The licence file of each pack, quoted. For each of the 21 characters: triangles, materials, images, height and bind pose. The rig: the bone names and the bone count. The clips of the packs against the states and the hold pose of section 10. Route A: the rig and the clips of the packs. Route B: the export script skins a mesh of the packs to the rig of `body.glb`, so that every clip, the hold pose, the arms and the attachments stay; a trial with one body, with pictures standing, running, crouched and with a weapon. For each body, the share that a `team` material can reach. A table: the body for each of the 12 characters.
- Do not: put a file of the packs into `assets/`, or change `src/`.
- Accept: `[manual]` the ticket holds the audit, both routes with what each one costs, and the pictures of the trial. `[manual]` The licence of each pack is CC0, and the ticket names the file that says so.
- OWNER: choose the route, and accept or change the table of bodies.

**T59 Character bodies**

- Depends on: T58. Read: 10, 14.
- `blocked` until the owner has answered T58. Its Do and its Accept follow that answer. It gives each of the 12 characters a body of the table of T58 and replaces decision 772, by which the renderer draws one body. The size rules, the states and the `team` rules of section 10 stay.

**T60 Skill images**

- Depends on: T52. Read: 10, 11, 14.
- Do: `tools/gen_skill_images.py` with one row of shapes for each of the 36 skills, and `assets/icons/skills.png`, committed. The cooldown icons of the HUD and the rows of the draft screen draw the cell of each skill. The glyphs of the three categories leave `ui`. A locked test that reads those glyphs changes by the unlock steps.
- Do not: take a picture from another source. No code for one skill. No change of the menu state model. No Python package.
- Accept: `[test]` the image is 1536 × 1536 and loads. `[test]` Every skill row has a cell; its shape covers between 8 % and 60 % **[tune]** of the cell and leaves 12 pixels **[tune]** free on every side. `[test]` Any two cells differ in at least 5 % **[tune]** of their pixels. `[test]` The HUD draws the cell of each of the three skills of the player in view, in the colour of the skill. `[test]` On the draft screen, at 16:9 and at 4:3, the three images of each character lie inside its row and cover no text. `[manual]` `python3 tools/gen_skill_images.py --check` reports that the committed image equals its output. `[manual]` Screenshots of the HUD and of the draft screen show the images. `[manual]` The run of T47 with both quality levels logs no `GL error` line.

**T53 Art performance and size pass**

- Depends on: T48, T52, T55, T56, T57, T59, T60. Read: 1, 4, 10, 11.
- Do: the benchmark of T40 on the last commit before T47 and on the current one; fix the largest measured costs only; the size of `assets/` and of the Windows zip.
- Accept: `[manual]` benchmark numbers before and after are in the ticket, with the machine named, and the 99 % frame time after is at or under 4.17 ms on the development Mac. `[manual]` `assets/` holds at most 96 MB, and the size of the Windows zip of the CI run is in the ticket. `[manual]` No gameplay test changes.
- OWNER: run the benchmark on the Windows PC before the gate.

**T54 Gate: art**

- Depends on: T53. Read: 1, 10.
- Checklist: a full match from the menu on the Windows PC and on the development Mac; every weapon in the view; all 12 characters in both team colours; players in light and in shadow, near and far; the sky; both quality levels; the dressing of the map in every lane and room; the arms in the view with every weapon; the 36 skill images in the HUD and on the draft screen; the benchmark on the owner's Windows PC.
- Values to try: the repeat size of each material, the sun and ambient constants of `render/lighting.h`, the `team` share, the speed limit of `idle`, the clip rates and the blend time, the accent colours, the size margins of the models, the materials and the two limits of the dressing.
- Accept: `[owner]` OWNER CHECK: the benchmark prints a `frame_ms_p99` at or under 4.17 on the owner's Windows PC, players stay easy to see everywhere and the team of a player is clear at once, each of the 12 characters can be told from the others, no weapon hides the target, the world, the characters and the weapons look like one game, the map reads as a place and not as bare boxes, and each skill of a character can be told by its image.

## 13. Ticket file format

One file per ticket: `docs/tickets/T01-project-setup.md`.

```
# T01 Project setup
Status: todo | in-progress | blocked | needs-owner-check | done
Depends on:
Read: PLAN sections
## Do
## Do not
## Test scenarios
Folder: tests/acceptance/<ticket>/
Run: ctest --preset debug -L <ticket>
the test table from `/core:write-test-scenarios`
## Acceptance checks
- [ ] [test] check
- [ ] [manual] check
  - Command: the exact command that proves it
  - Pass: its pass condition
- [ ] [owner] OWNER CHECK: what the owner must approve
OWNER: an action for the owner
## Results
commands run, output summary, commit
```

- `blocked` means the ticket waits for an owner answer.
- `Do not` appears only where section 12 gives content for it.
- `Test scenarios` holds the block that `/core:write-test-scenarios` records. A ticket with no `[test]` check writes `none` there.
- `Run` is `ctest --preset debug -L <ticket>`: every test case of an acceptance program carries the label `<ticket>`. A ticket with `slow` test cases adds `ctest --preset release -L <ticket>`.
- A `[manual]` check has a `Command` line and a `Pass` line. The ticket files hold the commands that are known before the work starts. `plan.md` confirms or corrects each one, and the last step of ship writes the final command into the ticket.
- An `OWNER CHECK` is the last checkbox under Acceptance checks, and only a gate ticket has one. An `OWNER` line is plain text below it; it is an action for the owner and does not block `done`.
- A table of cases in a check becomes one table-driven test, however many rows it has.

A gate ticket adds three parts under `## Do`:

```
### Checklist
what the owner tries in one play session
### Values to try
the [tune] values in question, with their current numbers
### Final values
filled in after the session
```

The values of a gate are compiled in, except the `MoveTuning` values of the tuning panel. So a gate runs this loop: the owner names the variants to try, Claude changes the numbers and rebuilds, and the owner plays. The final values go under "Final values" and into this plan after `ctest --preset release` passes with them. `--rounds N` shortens a match for the session.

When a `blocked` roster ticket is unblocked (T32, T34), the approved rows go into section 14 and into "Values to try" of its gate (T33, T35). The light list that the owner approves in T39 goes into section 7 and into "Values to try" of T43.

After a failed OWNER CHECK, **[tune]** changes happen inside the gate ticket and are recorded in `docs/DECISIONS.md`. A change of behaviour needs a new ticket and a change of this plan by owner answer.

When splitting this plan, copy requirements word for word. Do not add, merge, drop or reinterpret them.

## 14. Characters and skills

**Characters**

- A character is 3 skills, one per category, plus 1 signature weapon. Health, hit volumes and base movement are the same for every character. Characters are fixed for the whole match.
- The v1 roster has 12 characters. Names are code names in the data table. There is no role system.
- One data row per character: `id`, `codeName`, `signatureWeapon`, `movementSkill`, `controlSkill`, `protectSkill`, `draftWeight` (default 1.0). The look of a character is a look row of `render` (section 10), not a column.

**Skill categories**

| Category | What it does                                 | Affects                                                            |
| -------- | -------------------------------------------- | ------------------------------------------------------------------ |
| Movement | changes how the own character moves          | the user                                                           |
| Control  | shapes space or enemy movement               | enemies only. Exception: a vision cloud blocks sight for everyone  |
| Protect  | keeps the character or its allies alive      | the user and its allies only                                       |

Skills deal no direct damage. Kills come from weapons.

**Skill mechanism**

- One mechanism serves all skills: one key per category (three button bits in `UserCmd`), aimed along the view direction, with one cooldown per skill stored in ticks. There are no charges, no energy and no passives. Skills are not bought, and there are no ultimate skills.
- Cooldowns at the start **[tune]**: Movement 4–8 s, Control 20–30 s, Protect 20–30 s. All skills are ready when the freeze phase ends.
- A skill is used on the tick its button goes from released to held, when all of these hold: the player is alive, the phase is `Playing`, `skillsOn` is set, the cooldown is 0, and the delivery finds its target. The effect applies at once and the cooldown is set to `cooldownTicks`. A use that finds no target does nothing and starts no cooldown.
- A button that is held through the freeze uses its skill on the first `Playing` tick. Several skills on one tick apply in the order Movement, Control, Protect, and each one starts from the place where the user is then.
- Skills aim with the view angles from `UserCmd`, without `recoilOffset`. A reload or a weapon switch does not block a skill.
- Movement skills never edit `MoveTuning`. Each is a per-player effect on top of the global base values.

**Limits for v1**

1. No solid geometry: no walls, platforms or doors.
2. No autonomous entities: no turrets, drones or clones.
3. No loss of control: no stun, root, silence or forced aim. Slow, knockback, pull and vision block are allowed.
4. No revive.
5. No direct damage.
6. No effect outlives the round.
7. Fixed storage: every active effect lives in fixed-size arrays in `WorldState`.
8. No invisibility and no seeing through walls.

Storage: each player holds its 3 cooldowns and one fixed field per timed effect. Areas and placed triggers live in one array of `kMaxAreas = 32`. When the array is full, an area skill is not used and starts no cooldown. A death ends the timed effects of a player. Its areas stay.

A sphere reaches each player whose origin is at most `radius` from its point, once and through walls. A Control skill reaches enemies, and a Protect skill reaches the team with the user. When it reaches nobody, the skill is not used.

**Skill row**

| Column                  | Meaning                                                          |
| ----------------------- | ---------------------------------------------------------------- |
| `category`              | Movement, Control or Protect                                     |
| `delivery`              | where the skill goes (table below)                               |
| `effect`                | what it does (table below)                                       |
| `cooldownTicks`         |                                                                  |
| `durationTicks`         | 0 for an effect that happens at once                             |
| `range`                 | units, for a delivery that reaches out                           |
| `radius`, `angle`       | units for an area, degrees to each side for a cone or an ally    |
| `amount`                | strength; its meaning depends on the effect                      |
| `triggerTicks` | how long the slow of a trigger lasts after it fires. 0 for every other effect |
| `botTrigger`, `t1`, `t2` | section 9                                                       |
| `effectKind`, `colour`  | area volume, burst, beam or tint, and its colour (section 10)    |

**Deliveries**

| Delivery      | Rule                                                                                                                                             |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------ |
| `self`        | the user                                                                                                                                         |
| `view`        | the direction of the view                                                                                                                        |
| `up`          | straight up                                                                                                                                      |
| `back`        | the opposite of the view direction, with Z removed                                                                                               |
| `back` with teleport | The point is `range` units from the user's origin along `back`. `pos2` of `SkillUse`: see "Teleport" |
| `move` | The direction is `wishdir` of PLAN 6, flat and with length 1, from the yaw, `forward` and `right` of the same command. When both are 0 it is the flat forward vector of the yaw. `pos2` of `SkillUse`: the user's origin |
| `aim_point`   | a ray from the eye along the view direction, up to `range`. The point is where the ray stops: at the map, or at full range                       |
| `aim_ally`    | the living teammate nearest to the view direction, within `range` and `angle`, with line of sight. With no such teammate the skill is not used. The range and the angle are measured from the eye. The line of sight runs from the eye to the teammate's origin. At equal angles the lower slot counts. A teammate at full health is a target too.   |
| `aim_ally` with a Movement skill | The teammate is only the target point: its origin on the tick of the use. The effect applies to the user, and nothing happens to the teammate. With no teammate in reach the skill is not used. `pos2` of `SkillUse`: the point. For a teleport see "Teleport" |
| `cone`        | every living enemy within `range` of the user's eye and within `angle` of the view direction, with line of sight from the eye to its origin      |
| `around_self` | the user's origin, as the centre of an area of `radius`                                                                                          |
| `line` | A strip. It starts at the user's origin and runs along the flat forward vector of the yaw. It ends where a ray against the map stops, at most `range` units away. Players do not stop it. The pitch does not count. `pos2` of `SkillUse`: the far end of the strip |

**Strip:** A player is inside when its origin is from 0 to the length along the strip, at most `radius` to each side, and at most `radius` above or below its line. A wall ends the strip.

**Effects**

| Effect                | Category | Rule                                                                                                                                                                 |
| --------------------- | -------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Impulse               | Movement | The user's velocity gains `direction × amount`                                                                                                                       |
| Gravity factor        | Movement | For `durationTicks`, the user's gravity in section 6 is `800 × amount`                                                                                               |
| Slow area             | Control  | A sphere of `radius` for `durationTicks`. A living enemy whose origin is inside has its wish speed multiplied by `amount`. With several slows, the smallest factor applies. The speed from which a player makes footsteps (section 6) does not change. A crouched player in a slow area moves at about 3 units per second. That is accepted, because the player chooses to crouch. |
| Slow area as a strip | Control | The rule of the slow area, with "inside a strip" in place of the sphere |
| Knockback             | Control  | Each enemy found gains velocity `direction × amount`. The direction runs from the user's origin, or from the aim point, to the enemy's origin raised by 24. With no direction it goes straight up.          |
| Knockback with `aim_point` | Control | The direction runs from the aim point to the enemy's origin raised by 24. With no direction it goes straight up |
| Shield                | Protect  | `shield = min(shield + amount, 50)`. All shield points of a player expire `durationTicks` after the last shield skill that reached it                                |
| Heal over time        | Protect  | The target gains 1 health every `durationTicks / amount` ticks, until `amount` health is given, the target dies or the round ends. Health stops at 100. A new heal replaces a running one. A point at full health is lost. |
| Speed factor | Movement | For `durationTicks`, the max speed of the user is `320 × amount`, on the ground and in the air. Walk and crouch keep their share of it. The speed limit for footsteps grows with it, so walking stays silent. A slow multiplies on top |
| Air factor | Movement | For `durationTicks`, the air acceleration of the user is `airAccel` of `MoveTuning` × `amount`, so 1 × `amount` with the default. `pm_aircontrol`, the ground acceleration and the max speed do not change |
| Teleport | Movement | The box of the user, crouched or standing, moves up by the step height of 18, then in a straight line to its goal, then down by as much as it went up. Each part is `traceMove`: the map and the boxes of all other living players stop it, and it ends there. The goal is raised by the same height as the user. The goal is the point raised by 24 for `aim_point`, the point itself for `back`, and the origin of the teammate for `aim_ally`. The velocity does not change. `pos` and `pos2` of `SkillUse` are the origins before and after it |
| Tether | Movement | The state keeps the target point. Before step 1 of each move of the user (PLAN 6) while the effect runs: when the origin is at most 48 units (`kTetherArriveDistance`) from the point, the effect ends. Otherwise the velocity becomes `direction × amount`, with the direction from the origin to the point. Then the move goes on as usual, with friction, gravity and collision. The velocity stays when the effect ends |
| Vision cloud | Control | An area of `radius` for `durationTicks`. It blocks a line of sight when the shortest distance from the centre to the segment between the two ends of the line is at most `radius`. A cloud behind either end blocks nothing. So a player inside sees nobody and is seen by nobody. Section 9 has one exception for bots: an enemy that touches the bot. It holds for both teams and for the user |
| Pull | Control | Each enemy reached gains velocity `direction × amount`. The direction runs from the enemy's origin raised by 24 to the point. With no direction nothing happens |
| Pull with `cone` | Control | Each enemy found gains velocity `direction × amount`. The direction runs from the enemy's origin raised by 24 to the origin of the user. With no direction nothing happens |
| Slow trigger | Control | A placed area of `radius` that waits for `durationTicks`. When the origin of a living enemy is inside, each living enemy inside gets a slow of factor `amount` for `triggerTicks`, and the area ends |
| Knockback trigger | Control | A placed sphere of `radius` that waits for `durationTicks`. When the origin of a living enemy is inside, each living enemy inside gains velocity `direction × amount`, and the area ends. The direction runs from the centre of the sphere to the enemy's origin raised by 24, and straight up with no direction |
| Damage reduction | Protect | For `durationTicks`, damage step 4 of section 8 uses `reduction = amount`. With several, the largest applies. A player has one field for it. While one runs, a new one with a smaller `amount` changes nothing; any other replaces it. When the running one has the same `amount` and more ticks left, it stays |

**Vision cloud.** It blocks a line when the distance from its centre to the segment is at most `radius`: the sight of bots, `cone`, `aim_ally`, the triggers for teammates and the name tag of an enemy. It does not block hearing, shots, projectiles, splash or the `aim_point` ray. The eye inside a cloud sees only its colour.

Cleanse is not used in v1: no bot trigger describes it.

**Roster [tune]**

Archetype lines for all 12 characters: delivery and effect per skill, the bot trigger in brackets, and the kind and niche of the signature weapon. They carry no numbers. Inside one category no two characters share the same delivery-and-effect pair, and no two signature weapons share both kind and niche.

| Code name | Movement                                | Control                                         | Protect                                          | Signature weapon                                                    |
| --------- | --------------------------------------- | ----------------------------------------------- | ------------------------------------------------ | ------------------------------------------------------------------- |
| Bolt      | `view` impulse [`engage`]               | `aim_point` slow area [`enemy_group`]           | `self` shield [`fight_start`]                    | `Hitscan`, 8 wide pellets: close range                              |
| Mast      | `self` gravity factor [`engage`]        | `cone` knockback [`cover_retreat`]              | `aim_ally` heal over time [`ally_low`]           | `Hitscan` with zoom: long range, the sniper                         |
| Kite      | `aim_point` tether [`traverse`]         | `aim_point` vision cloud [`cover_retreat`]      | `self` damage reduction [`fight_start`]          | `Penetrating`, slow fire: long lanes, enemies in a line             |
| Wren      | `up` impulse [`traverse`]               | `around_self` knockback [`cover_retreat`]       | `aim_ally` shield [`ally_in_fight`]              | `Projectile`, straight with splash: mid range, corners              |
| Flint     | `self` speed factor [`traverse`]        | `aim_point` pull [`enemy_group`]                | `around_self` heal over time [`ally_low`]        | `Projectile`, arcing with splash: over cover                        |
| Moss      | `back` impulse [`escape`]               | `aim_point` slow trigger [`zone_deny`]          | `aim_point` shield [`ally_in_fight`]             | `Beam`: very close range, steady damage                             |
| Pike      | `aim_point` teleport [`escape`]         | `line` slow area [`zone_deny`]                  | `self` heal over time [`self_low`]               | `Charge`: long range, one heavy shot                                |
| Dune      | `move` impulse [`engage`]               | `around_self` vision cloud [`cover_retreat`]    | `aim_ally` damage reduction [`ally_in_fight`]    | `Hitscan`, very fast fire, low damage: close to mid range           |
| Rook      | `self` air factor [`traverse`]          | `cone` pull [`enemy_group`]                     | `around_self` damage reduction [`fight_start`]   | `Hitscan`, slow fire, high head multiplier: mid range               |
| Vale      | `aim_ally` tether [`escape`]            | `aim_point` knockback [`zone_deny`]             | `aim_point` heal over time [`ally_low`]          | `Projectile`, straight and fast, no splash: mid range, direct hits  |
| Ember     | `back` teleport [`escape`]              | `aim_point` knockback trigger [`zone_deny`]     | `aim_point` damage reduction [`ally_in_fight`]   | `Hitscan`, 6 tight pellets: mid range                               |
| Quill     | `aim_ally` teleport [`traverse`]        | `around_self` slow area [`cover_retreat`]       | `around_self` shield [`fight_start`]             | `Projectile`, wide splash, low damage, strong knockback: clears the zone |

Full rows exist for all 12 characters.

**Bolt [tune]**

| Skill      | Delivery    | Effect    | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`)  | Effect kind |
| ---------- | ----------- | --------- | -------- | -------- | ----- | ------ | ------ | ------------------------- | ----------- |
| Dash       | `view`      | impulse   | 750      | 0        | –     | –      | 500    | `engage` (200, 700)       | burst       |
| Slow field | `aim_point` | slow area | 3125     | 625      | 1024  | 160    | 0.5    | `enemy_group` (2, 300)    | area volume |
| Guard      | `self`      | shield    | 3125     | 750      | –     | –      | 35     | `fight_start` (600)       | tint        |

**Mast [tune]**

| Skill | Delivery   | Effect         | Cooldown | Duration | Range | Angle | Amount | Bot trigger (`t1`, `t2`)   | Effect kind |
| ----- | ---------- | -------------- | -------- | -------- | ----- | ----- | ------ | -------------------------- | ----------- |
| Float | `self`     | gravity factor | 1000     | 375      | –     | –     | 0.4    | `engage` (300, 1200)       | tint        |
| Shove | `cone`     | knockback      | 2500     | 0        | 384   | 30    | 500    | `cover_retreat` (60, 350)  | burst       |
| Mend  | `aim_ally` | heal over time | 3125     | 480      | 768   | 15    | 40     | `ally_low` (60, 768)       | beam        |

**Kite [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Tether | `aim_point` | tether | 1000 | 125 | 800 | – | 700 | `traverse` (800, 300) | beam | 0.25, 0.9, 0.75 |
| Smoke | `aim_point` | vision cloud | 3125 | 750 | 1024 | 160 | – | `cover_retreat` (60, 900) | area volume | 0.4, 0.42, 0.46 |
| Brace | `self` | damage reduction | 3125 | 625 | – | – | 0.25 | `fight_start` (1200) | tint | 0.8, 0.8, 0.85 |

**Wren [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Lift | `up` | impulse | 875 | 0 | – | – | – | 450 | `traverse` (800, 400) | burst | 0.75, 1.0, 0.95 |
| Blast | `around_self` | knockback | 2500 | 0 | – | 256 | – | 500 | `cover_retreat` (60, 240) | burst | 1.0, 0.45, 0.6 |
| Cover | `aim_ally` | shield | 2500 | 750 | 768 | – | 15 | 30 | `ally_in_fight` (768) | beam | 1.0, 0.95, 0.55 |

**Flint [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Sprint | `self` | speed factor | 1000 | 375 | – | – | 1.4 | `traverse` (800, 400) | tint | 0.95, 1.0, 0.3 |
| Drag | `aim_point` | pull | 3125 | 0 | 1024 | 240 | 600 | `enemy_group` (2, 240) | beam | 0.8, 0.2, 0.75 |
| Rally | `around_self` | heal over time | 3750 | 360 | – | 320 | 30 | `ally_low` (60, 290) | tint | 0.5, 1.0, 0.65 |

**Moss [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | `triggerTicks` | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Hop | `back` | impulse | 750 | 0 | – | – | 500 | – | `escape` (50) | burst | 0.6, 0.9, 0.4 |
| Snare | `aim_point` | slow trigger | 3125 | 2500 | 768 | 128 | 0.5 | 250 | `zone_deny` (768) | area volume | 0.45, 0.55, 0.2 |
| Canopy | `aim_point` | shield | 3125 | 750 | 768 | 200 | 25 | – | `ally_in_fight` (700) | tint | 0.95, 0.9, 0.75 |

**Pike [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Blink | `aim_point` | teleport | 1000 | 0 | 384 | – | – | `escape` (50, 320) | beam | 0.3, 0.5, 1.0 |
| Tar | `line` | slow area | 3125 | 625 | 640 | 96 | 0.6 | `zone_deny` (600) | area volume | 0.7, 0.5, 0.15 |
| Patch | `self` | heal over time | 3125 | 480 | – | – | 40 | `self_low` (60) | tint | 0.55, 0.95, 0.2 |

**Dune [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Slip | `move` | impulse | 750 | 0 | – | – | – | 500 | `engage` (200, 700) | burst | 1.0, 0.7, 0.35 |
| Shroud | `around_self` | vision cloud | 3125 | 500 | – | 160 | – | – | `cover_retreat` (60, 900) | area volume | 0.5, 0.42, 0.33 |
| Plate | `aim_ally` | damage reduction | 2500 | 500 | 768 | – | 15 | 0.25 | `ally_in_fight` (768) | beam | 0.45, 0.6, 0.85 |

**Rook [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Drift | `self` | air factor | 1000 | 250 | – | – | – | 3 | `traverse` (800, 400) | tint | 0.6, 0.85, 1.0 |
| Reel | `cone` | pull | 3125 | 0 | 512 | – | 30 | 600 | `enemy_group` (2, 200) | burst | 0.75, 0.1, 0.3 |
| Bulwark | `around_self` | damage reduction | 3125 | 625 | – | 320 | – | 0.125 | `fight_start` (900) | tint | 0.85, 0.7, 0.55 |

**Vale [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Cord | `aim_ally` | tether | 1000 | 150 | 768 | – | 15 | 700 | `escape` (50, 200) | beam | 0.3, 0.85, 0.55 |
| Surge | `aim_point` | knockback | 2500 | 0 | 768 | 200 | – | 500 | `zone_deny` (700) | beam | 1.0, 0.4, 0.25 |
| Spring | `aim_point` | heal over time | 3125 | 360 | 768 | 160 | – | 30 | `ally_low` (60, 700) | tint | 0.4, 1.0, 0.8 |

**Ember [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Flicker | `back` | teleport | 875 | 0 | 320 | – | – | `escape` (50) | beam | 1.0, 0.6, 0.2 |
| Kicker | `aim_point` | knockback trigger | 3125 | 2500 | 768 | 128 | 500 | `zone_deny` (768) | area volume | 0.9, 0.35, 0.1 |
| Screen | `aim_point` | damage reduction | 3125 | 375 | 768 | 160 | 0.25 | `ally_in_fight` (700) | tint | 0.75, 0.8, 0.7 |

**Quill [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Relay | `aim_ally` | teleport | 1000 | 0 | 1024 | – | 15 | – | `traverse` (800, 300) | beam | 0.75, 0.45, 1.0 |
| Mire | `around_self` | slow area | 3125 | 500 | – | 224 | – | 0.5 | `cover_retreat` (60, 220) | area volume | 0.35, 0.3, 0.7 |
| Ward | `around_self` | shield | 3125 | 750 | – | 320 | – | 25 | `fight_start` (900) | tint | 1.0, 0.9, 0.4 |

**Signature weapons of Bolt and Mast [tune]**

| Column                                                   | Bolt: scatter gun | Mast: long rifle |
| -------------------------------------------------------- | ----------------- | ---------------- |
| `kind`                                                   | `Hitscan`         | `Hitscan`        |
| `damage`                                                 | 13                | 80               |
| `fireInterval`                                           | 100               | 150              |
| `falloffStart`, `falloffEnd`, `falloffMin`               | 256, 768, 0.25    | 8192, 8192, 1    |
| `pelletCount`                                            | 8                 | 1                |
| `splashRadius`, `knockback`                              | 0, 0              | 0, 0             |
| `magazine`, `reloadTicks`, `reserve`                     | 5, 300, 10        | 5, 375, 10       |
| `headMultiplier`, `legMultiplier`                        | 1.5, 0.85         | 2.0, 0.85        |
| `spreadStill`, `spreadMove`, `spreadAir`                 | 0.05, 0.01, 0.02  | 0.02, 0.08, 0.12 |
| `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover` | 3, 0.5, 6, 8      | 4, 1, 8, 10      |
| `zoomFov`, `spreadZoomed`                                | 0, –              | 30, 0            |
| `botRangeMin`, `botRangeMax`                             | 0, 400            | 900, 8192        |

- Scatter gun: all 8 pellets on the body at close range deal 104, one shot. Beyond 768 units each pellet deals 3.
- Long rifle: 160 to the head, 80 to the body, 68 to the legs. One head hit kills, also through a full shield of 50; one body hit does not; two body hits kill.

## 15. Draft

A pick and ban phase comes before the match. The draft result is the 10 character IDs in `MatchConfig.characters`.

**Rules**

- A character appears at most once per match, on either team. This is a rule of the draft, not of the simulation: the simulation accepts any character IDs that have a row, so full teams can play with duplicates from the command line while the roster is small.
- Each team bans `bansPerTeam` characters, default 1. A banned character cannot be picked. With more than one ban per team, the teams alternate. A team bans at most 5 characters.
- A seeded coin flip decides which team goes first. "First" and "second" below are draft turns; team A and team B stay the slot blocks of section 1.
- Order: the first team bans, the second team bans. Then the picks: first 1, second 2, first 2, second 2, first 2, second 1. With a smaller `teamSize` the same pattern is cut short, when each team has `teamSize` picks.
- There is no draft timer.

**Captains**

- The human is the captain of team A: the human bans and picks every character of the team, then chooses which picked character to play. That character goes to slot 0. Bots take the rest in slot order, in the order of the picks.
- The captain of team B is a bot. Its ban and picks are a seeded weighted random choice over the characters still available. The weight is `draftWeight` in the character row, default 1.0. There is no composition logic. Its picks fill slots 5–9 in pick order. When every available character has the weight 0, each has the same chance.
- In a headless run, both captains are bots.

**Functions**

The draft is a set of pure functions: seed, roster, weights and choices in; bans, picks and the character of each slot out. It reads no clock and no global random function. The screen in `app` only displays the state and collects the human's choices.

| Step        | Does                                                                                                   |
| ----------- | ------------------------------------------------------------------------------------------------------ |
| Start       | From the seed, `teamSize` and `bansPerTeam`: flips the coin and builds the list of turns               |
| Turn        | Tells whose turn it is and whether it is a ban or a pick, or that the draft is done                    |
| Bot choice  | Gives the weighted random character for the current turn                                               |
| Apply       | Takes one character for the current turn and returns the next state. A banned or taken character is an error |
| Auto-draft  | Runs every turn with the bot choice for both teams                                                     |
| Result      | From a finished draft and the human's chosen character: the character of each slot for `MatchConfig.characters`, in the order under "Captains" |

The ADR gives the types and the module.

**Auto-draft**

- When `--chars-a` or `--chars-b` is absent, the auto-draft fills that team. It is seeded from the match seed.
- With only one of the two flags, the auto-draft runs as if both were absent, and only the picks of the missing team are used. It does not avoid the given characters.
- When the roster holds fewer than `2 × teamSize + 2 × bansPerTeam` characters, a full draft is not possible. The auto-draft then skips the bans and the uniqueness rule: each slot gets a weighted random character.
- T26 builds the auto-draft with this small-roster rule. Until T36 adds the turns, it uses the rule for every roster.
