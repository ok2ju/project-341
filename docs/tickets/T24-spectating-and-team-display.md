# T24 Spectating and team display

Status: done
Depends on: T15, T22
Read: PLAN sections 4, 9, 10

## Do

spectating, the fast-forward key, teammate markers through walls, the team health list, the scoreboard on Tab.

## Test scenarios

Folder: tests/acceptance/T24-spectating-and-team-display/
Run: `ctest --preset debug -L T24-spectating-and-team-display`

Tests commit: `7075c15`. The column "Today" is the result before the code. The column "Green at" is the step that the plan names. The plan, the notes and `night-test-review.md` are in `.scratch/T24-spectating-and-team-display/`.

Status on 2026-12-29: the folder has the helper `team_view.h` and seven test files with 22 cases. They are committed as `7075c15` and locked. The night review changed them on the same day (`night-test-review.md`). `CLAUDE.md` step 3 declines a cut to ten. No fixture map is new: R2 loads `field.map` of the T22 folder.

Today, `cmake --build --preset debug --target T24-spectating-and-team-display` and then the run command, twice with the same result: `T24-spectating-and-team-display.build` fails, 1 failed out of 1. The only compiler error is `team_view.h:12:10: fatal error: 'app/spectator.h' file not found`, and `plan.md` names that header. `format-check` is clean. No file under `src/` changed.

The tests use `huds.h` of T15 with the three new elements of "Invalidates". The unlock step must make that change before ship compiles this folder: without it `rangeErrors` and `shownElements` read a wrong list.

The "Today" column comes from a copy of the repo outside the repo, with the Interface of `plan.md`, empty bodies and the change of `huds.h`. It was built in debug with AddressSanitizer, UBSan and `-Werror`. Two runs gave the same output: 19 of 22 cases fail, 3 guards pass, no sanitizer report.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| spectator: the view goes to the escort or the next living teammate after it and then in slot order (table: 19 rows) | A1 | fails: `spectator_test.cpp:68` the view slot stays 0 | step 2 |
| spectator: only a new press after the death counts and the fast-forward is on in Playing with a dead human only (table: 14 rows) | R1, A2 | fails: `spectator_test.cpp:68` the view slot stays 0 | step 2 |
| fast-forward: one second runs four times kTickRate ticks at 60, 250 and 1000 FPS | A2 | fails: `fast_forward_test.cpp:114` | step 2 |
| fast-forward: at 30 FPS each frame runs kMaxTicksPerFrame ticks | A2 | fails: `fast_forward_test.cpp:125` | step 2 |
| fast-forward: the clock adds four times the elapsed time and keeps the rest | A2 | fails: `fast_forward_test.cpp:134` | step 2 |
| fast-forward: a jump press of a dead human starts it and a second press ends it | A2 | fails: `fast_forward_test.cpp:101` the view slot is not the escort | step 2 |
| fast-forward: it ends with the round and does not come back in the next one | A2 | fails: `fast_forward_test.cpp:101` the view slot is not the escort | step 2 |
| match: a dead human watches living teammates up to the round end and is back at the round start | R2 | fails: `CHECK( firstView == livingEscort )` | step 2 |
| round start view: the first tick of each round gives the angle of the spawn point (table: with and without a freeze) | R4 | fails: `round_start_test.cpp:95` empty | step 2 |
| round start view: a view that onTick changes is in the next command of the same frame | R4 | guard once step 1 changes the signature: passes, fails when `runFrameTicks` copies `view` | step 1 |
| spectator camera: the eye and the angles with their recoil are blended (table: 12 rows at 3 alphas) | R3 | fails: `camera_test.cpp:149` the eye | step 3 |
| watched player: a new view slot ends the old hit marker, keeps the feed and sees its own hit | R7 | fails: `team_test.cpp:178` `viewSlot` is -1 | step 4 |
| scoreboard: Tab shows it in every phase with a title that names no winner (table: 1v1 and 5v5 in 3 phases) | R8 | fails: `team_test.cpp:236` the HUD is shown | step 4 |
| team layout: every element stays on screen and each state shows its elements and no other (table: 9 states and 4 sizes) | A3 | fails: `layout_test.cpp:147` the new elements are missing | step 5 |
| markers: the quad stands kMarkerRise over the head of the blended player box and the name over it (table: 12 rows at 4 sizes) | R5 | fails: `markers_test.cpp:124` no quad | step 5 |
| markers: only the living teammates in view that nobody watches have one (table: 13 rows) | R5 | fails: `markers_test.cpp:215` no text | step 5 |
| markers: a teammate behind a wall has one | R5 | fails: `markers_test.cpp:239` no text | step 5 |
| markers: a marker at an edge of the view is whole or not there | A3, R5 | fails: `markers_test.cpp:266` no marker in the middle | step 5 |
| team health: one row per teammate in slot order and a dead one is grey (table: 6 rows at 4 sizes) | R6 | fails: `team_test.cpp:86` no text | step 5 |
| spectator line: it names the watched player and the two keys | R6 | fails: `team_test.cpp:121` no text | step 5 |
| team layout: the elements of T15 are the same with and without the team view | guard, R9 | passes, fails when the health panel moves with `team` set | always |
| watched player: the health, the ammunition and the crosshair are those of the watched player | guard, R7 | passes, fails when `hud.cpp` reads slot 0 for one of the three | always |

Not tested:

- R9: the other test programs, at plan step 10.
- The glue in `app.cpp`: the Tab key, the calls in `onTick`, the choice of the camera, the listener and the sounds of the view slot. The plan lists it under "Risks". The review of the diff checks it.
- The look of the elements, and Windows.

### Proof that the tests can pass and can fail

A reference implementation of the Interface was written outside the repo only for this proof. All 22 cases pass with it in debug with the sanitizers and in release, and so do all cases of T02 and T15. 45 broken variants of it each fail a case. They cover the worry line, for example: the lowest slot first, no wrap at slot 4, two steps in one tick, a held button, the fast-forward after the round, the long way of the yaw, recoil at one end, a mirrored marker, an edge marker partly outside, the list without the watched player, and the lost hit in the tick of the change. The broken variants did not run the match case. Ship writes its own code from `plan.md`.

In debug the match case takes about 10 s and the edge case about 3 s. Each other case takes less than 0.1 s.

The night review repeated the proof after its changes, with a second reference implementation that it wrote from `plan.md` in a copy outside the repo. All 22 cases of this folder pass with it through `ctest` in debug with the sanitizers and in release, and so do all cases of T02 and T15. With empty bodies 19 of 22 fail and 3 guards pass, as in the table. 19 broken variants each fail a case. The match case ran with two of them and failed for both.

### What the tests fix beyond the words of plan.md

1. The name of a marker is centred on the anchor and stands above the quad. `plan.md` says "centred over the quad".
2. In `TeamHealth` the name comes before the health in the list of texts, and both have the same `pos.y`.
3. The fire key moves the view in `RoundEnd` too. `plan.md` limits only the jump key to `Playing`.
4. The edge case measures the room of a marker in the middle of the view, and expects the same room at the edge for the same depth.
5. With the team view in a solo match, none of the three new elements is shown.
6. The box of a marker has the height of the current state, and a teammate that was dead in the state before has its marker at its current place. Both are the rules of `playerBoxes`, which `plan.md` names.
7. The match case stops with a clear message when no bot kills the human in round 1, or when the escort dies first. On this Mac, seed 341 gives neither. Another compiler can need another seed.

## Acceptance checks

- [x] [test] the first spectated player is the escort, or the next living teammate in slot order when the escort is dead; the fire key cycles through living teammates only, in slot order; when the watched player dies, the view moves to the next one.
  - Command: `ctest --preset debug -L T24-spectating-and-team-display`, the cases `spectator:` and `match:`.
- [x] [test] At 60 FPS or more, fast-forward runs four times the ticks and stops when the round ends.
  - Command: the same command, the cases `fast-forward:` and `match:`.
- [x] [test] The new HUD elements stay on screen at the four sizes of T15.
  - Command: the same command, the cases `team layout:` and `markers: a marker at an edge of the view is whole or not there`.

## Results

Run on the development Mac on 2026-12-29, in a night run, before the commit of the code. Windows not verified. Every number is from the final code.

- The tests of the ticket: `ctest --preset debug -L T24-spectating-and-team-display` runs 22 cases and the build check, and all pass. They pass in release too.
- The match case: the first view slot is 1, the escort. The human is dead for 2084 ticks, and 2082 of them run in the fast-forward.
- All tests: `ctest --preset debug` gave `100% tests passed out of 539`, `ctest --preset release` gave `100% tests passed out of 548`. Both ran with `-j 6`, side by side. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- The simulation did not change: `./build/release/project341 --headless --ticks 75000 --seed 1` still gives the hash of T23, `e662484adc96ab52`.
- `git diff 7075c15 -- tests/acceptance/T24-spectating-and-team-display/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- **The look was not verified.** `./build/debug/project341 --screenshot <file> --size 1920x1080 --seed 1 --ticks 1000` stopped with `SDL does not start: The video driver did not add any displays`. The sandbox of the night run has no display. For the owner: run this command and look for the health list, the markers and a `GL error`. An idle human never dies, so that picture never shows spectating. T25 judges it.
- **The glue in `app.cpp` has no test:** the Tab key, the order of the calls after a tick, the choice of the camera and the listener. Ship read its diff against the plan. It did not run in a window.
- Windows not verified. The match case needs a bot that kills the human in round 1 with seed 341. Another compiler can give another fight. The case then fails with a message that asks for another seed.
- One locked test of an older ticket changed before the code: `tests/acceptance/T15-hud/huds.h`, commit e248f8e (decision 448). No assertion changed.
- For the owner: the match case loads `field.map` from the locked folder of T22, as the T23 tests do. PLAN 11 wants a map that several tickets share in `tests/support/maps/`. A move needs the unlock steps for T22, T23 and T24.
- Decisions 442 to 459 are in `docs/DECISIONS.md`. 449 to 459 were night choices. The owner accepted them on 2026-12-31 (decision 665).
- The code: `src/app/spectator.h` and `.cpp` are new. Changed: `app` and `loop` in `src/app`, `camera` and `renderer` in `src/render`, `hud` in `src/ui`, and `world` in `src/sim`, which only makes the spawn point of a player public.
