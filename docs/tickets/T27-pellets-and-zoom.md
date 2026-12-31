# T27 Pellets and zoom

Status: done
Depends on: T26
Read: PLAN sections 8, 10, 14

## Do

several traces per shot, the zoom state, the zoomed field of view and mouse sensitivity in `app`.

## Test scenarios

Folder: tests/acceptance/T27-pellets-and-zoom/
Run: `ctest --preset debug -L T27-pellets-and-zoom`

Tests commit: `ed00c9d`. The column "Today" is the result before the code.

Today the program does not compile. The first compiler error in each of its 6 source files names a missing part of the Interface: `app/zoom.h`, `kZoomInTicks`, `pelletCount`, `zoomFov`, `spreadZoomed`, `zoomTimer` or `zoomed`. Every later error does too, except two in `memory_test.cpp` ("field 'early' is uninitialized" and "field 'away' is uninitialized"). They follow from the missing `kZoomInTicks` in the same initializer and go away with the interface. The column "Today" gives the first failed line with the interface declared and empty bodies (plan step 1): 21 cases fail and 4 pass there.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| pellets: each pellet has its own offset and its own hit zone (table: the neck and the leg split with 40 shots each) | A1 | fails: `CHECK( mixedShots >= 10 )` | step 2 |
| pellets: one shot is one round and one refire wait and one step of recoil (table: 3 weapons) | R1 | passes with one pellet, fails with a round or a recoil per pellet | always |
| pellets: each pellet has its own damage and falloff and rounding (near and shield and far and two distances) | R2 | fails: `REQUIRE( shield < total )` one pellet | step 2 |
| pellets: a victim dies once and the later pellets pass through it (table: death at pellet 1 and at pellet 3) | R3 | fails: `REQUIRE( gun.pelletCount > 3 )` | step 2 |
| pellets: they fill the disc of currentSpread (table: at rest and moving and airborne with 40 shots each) | R4 | fails: `CHECK( high[axis] > radius * 0.8f )` too few points | step 2 |
| pellets: a tick in which ten scatter guns hit with every pellet keeps all events | R5 | passes with one pellet, fails when events above 150 are dropped | always |
| tables: pelletCount and zoomFov and spreadZoomed are valid in every weapon row | R15 | fails: `CHECK( scatterGun().pelletCount > 1 )` | step 2 |
| long rifle: one head hit kills also through a shield of 50 and only the second body hit does (table: near and near with zoom and long range with zoom) | A3 | fails: the shot at long range misses | step 3 |
| zoom: it needs every condition (table: 9 rows) | A2 | fails: `CHECK( zoomOf(world) == row.zoom )` | step 3 |
| zoom: zoomTimer counts from kZoomInTicks to 0 and then the zoom is active and stays | A2 | fails: `CHECK( wrongZoom.count == 0 )` | step 3 |
| zoom: a shot ends it and it returns after the fire interval plus the zoom-in time (table: 4 ways to hold the button) | A2, R8 | fails: `CHECK( zoomOf(world) == kNoZoom )` | step 3 |
| zoom: a shot is a zoomed shot from tick F + kZoomInTicks on while the button is held (table: 5 shots) | R8 | fails: the end point is that of `spreadStill` | step 3 |
| zoom: with fire and zoom held every shot is unzoomed and the zoom never starts | R8 | passes with no zoom, fails when the zoom ignores the refire wait or stays after a shot | always |
| zoom: spreadZoomed replaces spreadStill only (table: 6 stances) | R9 | fails: `currentSpread` has `spreadStill` | step 3 |
| zoom: zoomed shots stay in the disc of spreadZoomed and unzoomed shots leave it (table: 3 rows) | R9 | fails: `CHECK( largest <= row.spread + 0.0005f )` | step 3 |
| zoom: a release and a reload and a switch end it at once and it starts from zero (table: 4 ways from 2 states) | R6 | fails: `CHECK( zoomOf(world) == kNoZoom )` | step 3 |
| zoom: what starts no reload and no switch does not end it (table: 7 ways from 2 states) | R7 | fails: the timer does not count down | step 3 |
| zoom: it does not slow movement (200 ticks with and without the button) | R10 | fails: `CHECK( zoomedTicks == 200 - kZoomInTicks )` | step 3 |
| zoom: Freeze ignores the button and RoundEnd accepts it | R11 | fails: `CHECK( zoomOf(world) == zoomAfter(n, 0) )` | step 3 |
| zoom: a death ends it in the tick of the death (both slots as the victim and from 2 states) | R11 | fails: `CHECK( zoomOf(world, victim) == kNoZoom )` | step 3 |
| round start: the zoom and its timer are reset (both slots from 2 states) | R12 | passes, because `startRound` builds a new `PlayerState`. Fails when it keeps either field | always |
| memory: pellets and zooms and zoomed shots allocate nothing and keep nothing outside the state (two runs and 6 copy points) | R17 | fails: `CHECK( zoomStarts == 4 )` | step 3 |
| view: the field of view is zoomFov while the view slot is zoomed (table: 6 rows and 2 fields of view) | R13 | fails: `zoomedFov` returns the given value | step 4 |
| view: the sensitivity is scaled by zoomFov / fov while the human is zoomed (table: 6 rows and 2 fields of view and 2 sensitivities) | R14 | fails: `zoomedSensitivity` returns the given value | step 4 |
| sound: the pellets of a tick start one hit sound and every other sound still plays (table: 6 ticks in a row) | R16 | fails: `REQUIRE( pellets > 1 )` | step 5 |

Not tested:

- R18: the other test programs, at plan step 9. See "Older tests".
- M1, M2 and M3: commands in `plan.md`. No test here compares the columns with the numbers of PLAN 14, except that the damage of the long rifle fulfils A3.
- "The zoom-in time is a literal and not kZoomInTicks": the tests read the constant, so they cannot see a second literal 25 in the code. The review of the diff checks it.
- The lines in `app.cpp` that pass the field of view and the sensitivity on, the size of the weapon view, and how the sounds are heard. The plan lists them under "Risks".
- Windows.

### Proof that the tests can pass and can fail

A reference implementation of the Interface was written outside the repo only for this proof. All 25 cases pass with it, two runs in debug with the sanitizers and two in release. The program takes about 1 s in debug.

69 broken variants, the empty bodies included, were compiled and run in debug. Each one fails a case. The first pass had 68 of them, and one passed: a zoom step after the shot of its tick. The case "a shot is a zoomed shot from tick F + kZoomInTicks on while the button is held" now has a row in which the button goes up in the tick of the shot, and that variant fails. The variants cover the worry line.

The tests read the [tune] values: all 25 cases also pass with 6 pellets, a zoomed field of view of 40, a `spreadZoomed` of 0.0005 and a fire interval of 120, and in a second build with `kZoomInTicks` 31.

### Changes of the night review

- R7 has two new rows: fire and the reload key with an empty magazine and an empty reserve. No older row catches a zoom that ends on either key in that state.
- R2 used a shield of 50, a [tune] value, and a smaller total damage would have broken the case. The shield is now one less than the damage of the whole shot.
- 18 broken variants of a second reference implementation, written without a look at the first one, each fail a case with the changed tests. The 69 variants above did not run again.

### Older tests

All older cases that the `debug` preset runs pass with the reference implementation and no change of a locked test. So "Invalidates: none" of `plan.md` holds in debug. The night review ran them again with its own reference implementation: all pass in debug, and in release with the `slow` cases. R18 runs both with the real code.

### What the tests fix beyond the words of plan.md

1. A shot in the tick in which the button goes up is unzoomed. It follows from night choice 2.
2. The offset of a pellet is `right × x + up × y` of `spreadOffset`, with the axes that the base weapon uses today. A shot with the same draws and another choice of axes would fail.
3. The hit sound of the tick may be any of the `Damage` events. The test counts the sounds only.

## Acceptance checks

- [x] [test] each pellet has its own offset and its own hit zone.
  - Command: `ctest --preset debug -L T27-pellets-and-zoom`, the cases `pellets:`.
- [x] [test] The four conditions for zoom; `spreadZoomed` replaces `spreadStill`; zoom drops after a shot and returns after the fire interval plus the zoom-in time.
  - Command: the same command, the cases `zoom:`.
- [x] [test] Long rifle: one head hit kills, also through a shield of 50; one body hit does not; two body hits kill.
  - Command: the same command, the case `long rifle:`.

`plan.md` adds three `[manual]` checks:

- [x] M1: the three new columns of the three rows equal PLAN 8 and 14.
  - Command: `grep -n 'pelletCount\|zoomFov' docs/PLAN.md` beside `git diff main -- src/sim/weapon.cpp`.
- [x] M2: the bots play as before.
  - Command: `build/release/project341 --headless --ticks 75000 --seed 1`.
- [x] M3: the zoomed picture. A trial build in `build/release` forces the zoom, because a screenshot run presses no button.
  - Command: `build/debug/project341 --screenshot build/plain.png --size 1920x1080 --seed 1 --ticks 1000`, and `build/release/project341 --screenshot build/zoomed.png --size 1920x1080 --seed 1 --ticks 1000`.

## Results

Run on the development Mac on 2026-12-29, in a night run, before the commit of the code. Windows not verified.

- The tests of the ticket: `ctest --preset debug -L T27-pellets-and-zoom` runs 25 cases and the build check, and all pass. They pass in release too.
- All tests: `ctest --preset debug` gave `100% tests passed out of 600`, `ctest --preset release` gave `100% tests passed out of 609`. Both ran with `-j 6`, side by side, after the fix of the code review. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- M1: no value differs. Base weapon 1, 0 and a dash, scatter gun 8, 0 and a dash, long rifle 1, 30 and 0. A dash is 0 in the code (decision 486).
- M2: `matches=1 winners=b rounds_a=3 rounds_b=9 draws=0 kills_a=38 kills_b=51 stuck=5 invalid=0`, as before the change. The hash is now `70ff385854711942`, because the state has new fields. `docs/BUILDING.md` has the new value.
- M3: `tools/night.py` ran both commands. Both gave exit code 0 and no GL error. One square of the far wall grows from about 89.5 to 398 pixels, a factor of 4.45, which is tan 50° / tan 15°. The weapon view has the same place and size in both pictures, and the crosshair is at the centre. The release build with the forced zoom was then replaced by the real code. After that, M2 gave the same hash, and all tests passed again in debug and release.
- The code review found that a zoom held into `MatchEnd` never ended, because the players no longer tick there. `zoomedFov` now ignores the zoom at `MatchEnd` (decision 479), and `tests/zoom_test.cpp` covers it. The builds, all tests, `format-check`, `lint` and M2 ran again after the fix. M3 did not: its pictures are from before the fix, and it draws tick 1000, which is not `MatchEnd`.
- `git diff ed00c9d -- tests/acceptance/T27-pellets-and-zoom/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- No locked test of an older ticket changed.
- **Not verified:** the mouse in a zoomed window, and the sound of the scatter gun. The night session has no display and no sound. T31 judges them.
- The bots keep the base weapon in hand and never zoom until T30.
- Decisions 476 to 487 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665).
- The code: `src/app/zoom.h` and `zoom.cpp` are new. Changed: `weapon` and `world_state.h` in `src/sim`, `app.cpp` in `src/app`, `renderer` in `src/render`, and `audio` in `src/audio`.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
