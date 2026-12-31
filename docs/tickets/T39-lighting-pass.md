# T39 Lighting pass

Status: done
Depends on: T37
Read: PLAN sections 7, 10

## Do

the light list for the owner, shadow map, ambient light, point lights, quality levels low and high.

## Test scenarios

Folder: tests/acceptance/T39-lighting-pass/
Run: `ctest --preset debug -L T39-lighting-pass`, and `ctest --preset release -L T39-lighting-pass`

Today the program does not compile. The first and only error of each of the 3 source files is the missing header `render/lighting.h` (line 5 of each file), which `plan.md` names. Two debug builds and one release build gave the same error.

The column "Today" gives the first check that fails with the interface declared and empty bodies (plan step 1). It comes from a trial outside the source tree: `.scratch/T39-lighting-pass/trial/` holds a trial `render/lighting.h`, `empty.cpp` and the scripts, and the programs are in `build/<preset>/t39-trial/`. Two debug runs and one release run gave the same result: 9 tests fail and 1 guard passes. The column "Green at" comes from reading `plan.md`.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| quality: low has no shadow pass and high has one | A1 | does not compile. Then `CHECK( renderPasses(Quality::High).shadow )` | step 2 |
| quality: the flag wins over the setting and the setting counts with no flag (table: 3 command lines and 2 settings) | R6, with the defaults of `Options` and `Settings` | does not compile. Then `activeQuality(parsed.options, settings) == row.expected`, 0 == 1 | step 2 |
| shadow map: it holds every vertex of the map and fits the bounds tightly (table: arena01 and a small map) | R1, with `kShadowMapSize == 2048` | does not compile. Then `outside == 0`, 1488 == 0 | step 2 |
| shadow map: a point nearer to the sun keeps its place and has the smaller depth (3 points of arena01) | R2, with `kSunDirection.z > 0` | does not compile. Then `std::abs(raised.x - base.x) <= kClipTolerance`, nan | step 2 |
| shadow map: a map with no brush gives a finite matrix | R2 | does not compile. Then `isInClip(clip(matrix, map.mins))` | step 2 |
| casters: a sky brush above a floor adds no vertex to the mesh | R3 | does not compile. Then guard: passes, fails with 72 == 36 when `materialOf` gives a material for `sky` (`src/render/material.cpp:36`) | always, from step 1 |
| casters: the zone casts no shadow and every other material casts one | R3 | does not compile. Then `CHECK( castsShadow(Material::Floor) )` | step 2 |
| lights: each one arrives in file order with its own origin and radius and its colour from 0 to 1 (table: maps of 0 and 1 and 3 and kMaxLights lights) | R4 | does not compile. Then `uniforms.count == static_cast<int>(count)`, 0 == 1 | step 2 |
| lights: one light more than kMaxLights is left out and the others stay as they are | R4 | does not compile. Then `uniforms.count`, 0 == 16 | step 2 |
| arena01: each light is in open space inside the map and has its twin under a half turn | R5 | does not compile. Then `REQUIRE_FALSE( map.lights.empty() )`: `arena01.map` has no light | step 3 |

Not tested: R7 — the older tests, run by the command of `plan.md`. M1, M2, M3 — `[manual]`.

Every test takes under 1 s in debug.

What the trial showed beyond "Today" (`trial/build.py`, `trial/run.py`, `trial/mutants.py`):

- With one body that follows "Exact rules" of `plan.md` (`trial/real.cpp`), 9 tests pass in debug and in release. Only the arena01 test fails, on the missing lights.
- The arena01 test passes for a copy of `arena01.map` with the 14 lights of `plan.md` appended. It fails for a pair of lights inside the west and east wall (`startSolid`), a pair outside the bounds, a light with no twin, a twin with another colour, a twin with another radius, and a light that stands twice on one side with one twin on the other (added by the test review). It passes when both lights of a pair stand twice.
- 14 wrong bodies, one for each worry, each fail a test: the shadow pass at low, none at high, the flag ignored, the setting ignored, the view from below the map, a cut corner, bounds 40 margins too wide, no margin, a zone that casts, the radius of light 0 for all, the colours in reverse order, a colour times 255, 17 lights written (the sanitizer stops the run), and an unused slot that is not zero.
- A zero-length `traceBox` at the centre of each of the 41 brushes of `arena01` gives `startSolid`. So the check of a light inside a wall can fail.
- The sky guard was broken once in `src/render/material.cpp:36` and restored. `git status --short` shows only the new test folder.

What the test review added (`trial/review.py`, programs in `build/<preset>/t39-review/`, debug and release with equal results):

- The trial header of the writer includes `app/settings.h` and declares `activeQuality`. `plan.md` does not. The review built the 3 test files against headers in the exact form of `plan.md`: `Quality` in `render/lighting.h`, `app/options.h` includes it, `activeQuality` in `app/settings.h`. They compile with no warning. With empty bodies 9 tests fail on the checks of the table above and the sky guard passes. With the bodies of `trial/real.cpp` 9 pass and the arena01 test fails on the missing lights.
- 16 more wrong bodies each fail a test: a depth from 0 to 1, a view straight down with a tight fit, a depth range twice too deep, the bounds of arena01 for every map, half the margin, no margin below the floor, each of the four opaque materials without a shadow, the origin of light 0 for all, a count equal to the size of the span, a count that is always `kMaxLights`, always high, always low, and a flag that counts only when it is low.
- The sky guard fails with 72 == 36 when a copy of `src/render/material.cpp` that gives `sky` the material `Wall` is linked before the library. No file under `src/` changed.

What the tests require beyond the words of `plan.md`:

- The shadow matrix of a map with no brush puts the origin inside the clip box, beside the 16 finite values. A matrix of zeros is finite and useless, and it would pass the check of the values alone.
- The first unused slot check is exact: `positionRadius == vec4(0)` and `color == vec3(0)`.
- The 3 points of R2 are `mins`, the centre and `maxs` of `arena01`. The depth of the point nearer to the sun is smaller by more than the tolerance 0.001.
- The floor box of the sky test gives exactly 36 vertices (6 faces of 2 triangles).
- arena01 has as many twins of a light as copies of it (`lights_test.cpp:127-138`). R5 asks only that a twin exists. A light that stands twice on one side with one twin would pass that and give its side more light, which is a worry of the plan.

The tests include `acceptance/T04-map-loading/map_text.h` for the map texts, as T37 includes a header of T24. They change no file of that folder.

## Acceptance checks

Command of the `[test]` check: `ctest --preset debug -L T39-lighting-pass`, then `ctest --preset release -L T39-lighting-pass`. Pass: `100% tests passed`.

- [x] [test] low quality switches the shadow pass off.
- [ ] [manual] `project341 --seed 1 --ticks 1250` in a debug build, once with `--quality low` and once with `--quality high`, exits with code 0 and logs no `GL error` line. Run by `tools/night.py`: it writes the result of its run at the end of the ticket below. The command has `--seed 1` by decisions 612 and 624.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low`, then the same with `--quality high`.
  - Pass: both runs: exit code 0, and no log line contains `GL error`.

OWNER: approve the light list (positions, colours and radii) before the lights are built. It then goes into section 7 and into the values of T43.

## Night design (owner review pending)

The owner approved this list on 2026-12-31 at the gate T43 (decision 663), and PLAN 7 now holds it. The OWNER line above is closed. The night run of 2026-12-30 drafted it, because the OWNER line above asks for a list before the lights are built and the night cannot wait. `tools/gen_arena01.py` holds it as the table `LIGHTS`. Every value is **[tune]**. Z 0 is the floor.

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

Reason for the places: the sun stands at (0.4, 0.25, 0.88), so a wall 640 high shades 291 units to the west and 182 units to the south. That covers most of both lobbies, the four connectors, most of the zone room and a part of each spawn room. The lanes and the court stay in the sun. The list maps onto itself under a half turn, so both sides get the same light. The colours are near white, so the team colours still dominate (PLAN 10). Two of the 16 lights stay free for the T43 gate.

## Results

All commands ran on 2026-12-30 on the final code, after the temporary picture code left `src/app/app.cpp`, with both presets built from it. The one exception is the picture run of plan step 8, which needed that code.

- `ctest --preset debug -L T39-lighting-pass` and `ctest --preset release -L T39-lighting-pass`: `100% tests passed out of 11`, the 10 tests of the table and the build test.
- Rule R7 of the plan, the older tests: `ctest --preset release -L "T02-window-input-and-main-loop|T04-map-loading|T08-world-rendering-and-camera|T15-hud|T18-navigation|T37-settings|T38-menus-and-draft-screen"` gave `100% tests passed out of 145`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 1026`, `ctest --preset release` gave `100% tests passed out of 1045`. Both builds have no compiler warning. `format-check` and the `lint` build are clean.
- `git diff 9aeae08 -- tests/acceptance/T39-lighting-pass/` printed nothing, and `git status --porcelain` of that folder printed nothing. No file under `tests/` changed, so no locked test of an older ticket changed.
- M2 of the plan, the map is the output of its tool: `python3 tools/gen_arena01.py "$TMPDIR/t39" && diff "$TMPDIR/t39/arena01.map" assets/maps/arena01.map && diff "$TMPDIR/t39/arena01.rules.toml" assets/maps/arena01.rules.toml && grep -c '"classname" "light"' assets/maps/arena01.map` printed only `14`, with exit code 0. `assets/maps/arena01.rules.toml` did not change.
- The light list is the section "Night design (owner review pending)" above. The owner had not approved it when this ticket was filled. Closed on 2026-12-31 at the gate T43: the owner approved the list (decision 663).
- The pictures of plan step 8. Temporary code in `runScreenshot` of `app.cpp` set the camera to fixed spots, and `tools/night.py` drew the pictures at 1280 by 720 from `--seed 1 --ticks 1250` on the debug program: the whole map from above and the north lane at high and low quality, the zone room and the west lobby at high quality, a bot in the sun at high and low quality. Each run had exit code 0 and no `GL error` line. Logs: `.scratch/T39-lighting-pass/window/`.
    - Found: no shadow acne, no black place, no light under the foot of a wall. No pixel is at or above 250: the brightest is (217, 204, 182).
    - At high quality the walls cast shadows to the west and the south, and the bot in the sun casts one on the floor on its west-south side. At low quality the same views have no shadow.
    - No constant changed after a picture.
    - Each shadow edge has steps of one texel of the shadow map, 2.4 units on `arena01`. `docs/BACKLOG.md` has the item "softer shadow edges".
    - The temporary code is removed: `grep -rn TEMP-T39 src` prints nothing. The checks above ran after that.
- Where the code differs from the plan:
    - The depth bias is `glPolygonOffset(kShadowSlopeBias, kShadowDepthBias)` in the shadow pass, not a constant in the shader, because it grows with the slope of the face. The offset along the normal is `kShadowNormalOffset` in `world.frag` (decision 626).
    - `loadLevel` uploads the shadow matrix to the world program only. `drawShadowMap` uploads it to the shadow program in each frame.
    - `drawBatches` did not change. `drawShadowMap` has its own loop over the batches with `castsShadow`.
    - `check_lights` of `tools/gen_arena01.py` also checks the radius and the colour range of each light.
    - The pictures came from 3 window requests, each one run for all spots, not from one run for each spot. The second and third asked for the bot in the sun: the first search of the temporary code found none, because its ray hit the `sky` ceiling. One more request was a window run at high quality, to see a `GL error` of the window loop early.
- No test covers the shaders, `Renderer::drawShadowMap` and the use of the quality in `app.cpp`: they need a window. The pictures and the window runs show the shaders, the shadow pass and the quality that a run starts with. Nothing ran a change of the setting `quality` in the menu during a run: each of the three window runs logged one `quality=` line, and no run can press a menu row. The step in `drawFrame` of `src/app/app.cpp` that applies such a change is read, not run. To see it: start a match with no `--quality`, change Settings > Quality, and the picture changes and the log gets a second `quality=` line. The log line gives the quality that the run chose and the passes that `renderPasses` gives for it. It is not a report of what the renderer drew: only the pictures show that. "The light reaches zero at its radius" (PLAN 7) is a formula in `world.frag` and has no check without a GPU.
- Decisions 617 to 622 and 624 to 628 in `docs/DECISIONS.md` were night choices. The owner accepted them on 2026-12-31 (decision 665). The owner approved 616 and 623, the light list, on 2026-12-31 (decision 663). The proposed text for PLAN 7, 10, 11 and 12 and for ADR 10 and 13 stands at the end of that section.
- `docs/BUILDING.md` describes `--quality`, the setting, the log line and the table `LIGHTS`. `docs/BACKLOG.md` has three new items: a shadow map of the static level that is drawn once, shadows of the point lights, softer shadow edges.
- The `[manual]` check and M3 of the plan, as window runs of `tools/night.py` on the final debug program, built after the temporary code was removed:
    - `build/debug/project341 --seed 1 --ticks 1250 --quality low`: exit code 0, no `GL error` line, log line `quality=low shadow=off`. Log: `.scratch/T39-lighting-pass/window/132840-1.log`.
    - `build/debug/project341 --seed 1 --ticks 1250 --quality high`: exit code 0, no `GL error` line, log line `quality=high shadow=on`. Log: `.scratch/T39-lighting-pass/window/132859-2.log`.
    - The box of the `[manual]` check stays empty for the run of `tools/night.py` at the end of the ticket.
- Windows not verified. The parts to watch there: the shadow framebuffer with no colour buffer, the depth texture with compare mode and the polygon offset.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250 --quality low` gave exit code 0 and no `GL error` line.
- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250 --quality high` gave exit code 0 and no `GL error` line.
