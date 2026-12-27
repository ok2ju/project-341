# T09 Gate: movement

Status: done
Depends on: T04, T05, T06, T07, T08, T44
Read: PLAN sections 4, 6, 7

## Do

### Checklist

- mouse feel
- on Windows: the window opens, the mouse is captured and released, fullscreen toggles
- walking, strafe-jumping, both ramps and the jump pad
- walk
- running into idle players
- a boost from a teammate's head onto the block of `boost01`, started with `--map boost01 --team-size 2`
- an attempt to reach the south shelf from the south catwalk
- the layout of `arena01` in TrenchBroom and in the game, which closes draft D15

### Values to try

`pm_autohop`, `pm_aircontrol`, the walk speed factor, the layout of `arena01`, the 5 % limit of the measured rules.

Current numbers, copied from PLAN:

`pm_autohop`, `pm_aircontrol` and the walk speed factor (section 6):

| Constant                          | Value                       |
| --------------------------------- | --------------------------- |
| Hold to keep jumping `pm_autohop` | false **[tune]**            |
| Extra air control `pm_aircontrol` | 0 **[tune]**, 150 is strong |
| Walk speed factor                 | 0.5 **[tune]**              |

The layout of `arena01` (section 7):

The tables under "The map: `arena01`" in PLAN section 7. They are draft D15 until this gate closes it.

The 5 % limit of the measured rules (section 7):

| Rule                                                                                                              | Value                |
| ----------------------------------------------------------------------------------------------------------------- | -------------------- |
| Difference between the two sides, for the shortest path from spawn index 0 to the zone and to each lane point     | at most 5 % **[tune]** |

### Final values

The starting values, with no change, from the sessions on macOS and Windows (decisions 232 and 233):

- `pm_autohop`: false
- `pm_aircontrol`: 0
- the walk speed factor: 0.5
- the layout of `arena01`: the tables of PLAN section 7 as they are. Draft D15 is closed, and PLAN lost the mark.
- the limit of the measured rules: at most 5 %

## Test scenarios

none

## Acceptance checks

- [x] [owner] OWNER CHECK: the mouse feels direct on macOS and Windows, and everything on the checklist feels right.

OWNER: Build `main` in release on both systems: `cmake --preset release`, then `cmake --build --preset release`. On Windows, run both from the "x64 Native Tools Command Prompt for VS 2022" (`docs/BUILDING.md`).

OWNER: macOS only, before the session: switch off System Settings > Mouse > Advanced > Pointer acceleration (decision 185).

OWNER: Session 1, `arena01`. macOS: `./build/release/project341`. Windows: `build\release\project341.exe`. The match has 10 players. You are slot 0 in the west spawn room and face east. The 9 other players stand still on their spawn points.

1. Windows only (decision 188). The window opens, 1280 x 720. The pointer is hidden and stays inside the window. F1 frees the pointer, and F1 again captures it. A switch to another program frees the pointer, and a click on the window captures it. Alt+Enter gives fullscreen, and Alt+Enter again gives the window.
2. Mouse feel, on both systems. The view follows the hand with no delay, no smoothing and no acceleration.
3. Press F1 and tick "speed meter" in the "Debug" window. Press F1 again. Walk with W, A, S and D: the steady speed is 320. Hold Left Shift: the steady speed is 160.
4. Run into the teammates in the spawn room. You slide along them, and nobody is pushed.
5. Strafe-jump along the north lane. The speed rises above 320.
6. North ramp: go out of the door, turn left in the lobby, and the ramp starts at the north wall and rises to the east. South ramp: it is at the east end of the south lane, at the south wall, and rises to the west. Run up and down both. Stop on each. Strafe-jump onto each (decision 218).
7. Jump pad: it is in the middle of the north lane at the north wall. Step onto it from the west, the south and the east. Each time, release all keys in the air. You land on the north shelf and stay on it.
8. South shelf: go up the south ramp and along the south catwalk to its west end. Jump to the south shelf, which is to the north-west at the same height. Try it at run speed and at strafe-jump speed. The expected result is that you do not reach it: PLAN 7 gives this shelf to a Movement skill only.
9. Layout: walk both outer lanes, the four connectors, the court and the zone room. Then open `assets/maps/arena01.map` in TrenchBroom (game "Generic", format "Valve") and look at it from above.

OWNER: Session 2, the boost. macOS: `./build/release/project341 --map boost01 --team-size 2`. Windows: `build\release\project341.exe --map boost01 --team-size 2`. The block is 96 high and stands in front of the two west spawn points. Your teammate stands on the other west spawn point.

1. Jump at the block from the floor. You do not reach its top.
2. Jump against the teammate. Near the top of the jump you step onto the head: the jump gives 45.6 units, the step 18, and the head is 56 high. Claude worked this out from PLAN 6 and `stepMove` in `src/sim/move.cpp` and did not run it.
3. Jump from the head to the block. You land on its top.

OWNER: The values. F1 opens the "Movement" window: the box "pm_autohop", and the values "pm_aircontrol" and "walk factor". Drag a value, or double-click it and type a number. The program does not save them, so write down the ones that you keep. The layout of `arena01` and the 5 % limit are compiled in: name the variant, and Claude changes the tables of `tools/gen_arena01.py`, writes the map again and builds. When you name the final values, Claude writes them under "Final values" and into PLAN 6 and 7, after `ctest --preset release` passes with them.

## Results

Run on the development Mac on 2026-12-27, branch `T09-gate-movement` at commit `7af0cda` (equal to `main`).

- The dependencies T04, T05, T06, T07, T08 and T44 have the status `done`.
- This ticket has no `[test]` and no `[manual]` check, so it has no `plan.md` and no code.
- `cmake --preset release` and `cmake --build --preset release` gave exit 0, and the build log has no warning line. `ctest --preset release` gave `100% tests passed out of 165`. The owner can start `build/release/project341` on the Mac as it is.
- Claude did not open the window: the sandbox of Claude has no display. No item of the checklist was tried.
- Windows: not verified. Claude could not read the Windows CI run of `main`: `gh run list` failed in the sandbox of Claude with a certificate error. The owner can read it with `gh run list --branch main --workflow windows.yml --limit 1`.

OWNER CHECK, reported by the owner on 2026-12-27. The owner closed the gate (decision 233).

- macOS: "everything feels good". The checklist passes (decision 232).
- Windows: "Windows session passed". This closes item 1 of session 1 (the window, the mouse capture and fullscreen, decision 188) and the mouse feel on Windows (decision 233).

- The owner named no variant to try, so no value changed and no file under `src`, `tools` or `assets` changed. The run of `ctest --preset release` above is the run with the final values.
- PLAN and the ADR lost the draft mark D15 and the sentences that call it open. No value of PLAN changed.
