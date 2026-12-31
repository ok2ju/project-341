# T37 Settings

Status: done
Depends on: T35
Read: PLAN sections 4, 10

## Do

the TOML settings file, every setting of section 10, key bindings.

## Test scenarios

Folder: tests/acceptance/T37-settings/
Run: `ctest --preset debug -L T37-settings`, and `ctest --preset release -L T37-settings`

Today the program does not compile. The first error of each of the 5 source files names a missing part of the Interface in `plan.md`: the header `app/settings.h` (4 files), and `HudTeamView::nextPlayerKey` (`spectator_line_test.cpp`). Two builds gave the same errors.

The column "Today" gives the first line that fails with the interface declared and empty bodies (plan step 1), from a debug run outside the repo. There 21 tests fail and 3 guards pass. The column "Green at" comes from reading `plan.md`.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| defaults: the settings are those of PLAN 10 and the 18 inputs are those of PLAN 4 | R1, and "Exact rules", `actionForKey` and `actionForMouseButton` | does not compile. Then `inputOf(settings.keys, row.action) == row.defaultInput` | step 3 |
| load: each name sets its own setting and a missing name gives the default with no warning (table: all 31 names) | R2 | does not compile. Then `text(loaded.settings) == text(expected)` | step 4 |
| load: a missing file and an empty file give the defaults with no warning and no file is created | R2, A3 | does not compile. Then guard: passes, fails when a missing file warns or is created | always |
| load: an unknown name gives one warning with the name and the rest loads (table: 3 names) | R2 | does not compile. Then `text(loaded.settings) == text(changedSettings())` | step 4 |
| load: a wrong value gives the default of its setting and one warning with its name and keeps the others (table: 89 values, each of the 31 names) | A2 | does not compile. Then `text(loaded.settings) == text(changedSettings(row.name))` | step 4 |
| load: the limits of each range are right and a whole number is right for a decimal setting (table: 18 values) | R3 | does not compile. Then `text(loaded.settings) == text(expected)` | step 4 |
| load: the resolution is the desktop or a size of the given list (table: 15 texts) | R4 | does not compile. Then `text(loaded.settings) == text(expected)` | step 4 |
| load: a broken file gives the defaults and one warning with its path and stays as it was (table: 6 files and a folder) | A3 | does not compile. Then `loaded.warnings.size() == 1U` | step 4 |
| save: the settings come back equal (table: defaults and all changed and the limits and each display mode) | A1 | does not compile. Then `saveSettings(utf8(path), settings)` | step 4 |
| save: a decimal setting comes back as the same float (3.3 and 200 values of a fixed seed) | A1 | does not compile. Then `saveSettings(utf8(path), settings)` | step 4 |
| save: the file holds all 31 names of plan.md and no other | "Exact rules", `saveSettings` | does not compile. Then `saveSettings(utf8(path), Settings{})` | step 4 |
| save: it replaces an older file and works with a path that is not ASCII and leaves no second file | R5 | does not compile. Then `saveSettings(utf8(path), changedSettings())` | step 4 |
| save: a failed save gives false and keeps what was there and leaves no second file | R5 | does not compile. Then guard: passes, fails when the save writes in place or leaves its second file | always |
| input names: any case gives the exact name and an unknown text gives none | "Exact rules", `inputName` | does not compile. Then `mouseButtonName(MouseButton::Left) == "Left mouse"` | step 3 |
| binding: each action takes a free key and each mouse button and frees its old key and survives a save (table: 18 actions and 6 inputs) | A4 | does not compile. Then `bindAction(settings.keys, row.action, lower(input))` | step 4. `plan.md` runs A4 at step 3, but this test also saves and loads |
| binding: the input of another action and an unknown input are refused and change nothing (table: each pair of actions) | A5 | does not compile. Then `bindAction(keys, row.action, input) == isOwn` | step 3 |
| duplicates: a file with one input for two actions loads with 18 different inputs in any order of the lines (table: 13 files) | A5 | does not compile. Then `text(loaded.settings) == text(expected)` | step 4 |
| duplicates: random files give 18 different inputs and keep an input that nobody else can have (300 files of a fixed seed) | A5 | does not compile. Then `differentInputs(loaded.settings.keys) == actionRows().size()` | step 4 |
| zoom mode: hold zooms while the key is held and a fast click zooms for one command | R6 | does not compile. Then guard: passes, fails when `endToggledZoom` releases a held zoom | always |
| zoom mode: toggle changes on each press and not on a release or while the key is held | R6 | does not compile. Then `nextZoom(input) == isOn` | step 5 |
| zoom mode: a toggled zoom ends by a weapon key and the release of the mouse and a round start and a new mode (table: 7 ends) | R6 | does not compile. Then a check of `nextZoom(input)` | step 5 |
| mouse release: it releases each action on a mouse button and no action on a key | R7 | does not compile. Then `input.isHeld(row.action) == !isOnMouse` | step 5 |
| held actions: isHeld follows each action and the scoreboard and pause and debug overlay change nothing in the command | R7 | does not compile. Then `input.isHeld(row.action)` | step 5 |
| spectator line: it shows the key names of the view and the text of T24 without them | R8 | does not compile. Then the line with `G` and `Mouse 4` | step 6 |

Not tested:

- R9: the test programs of T02, T15, T16, T24 and T27.
- M1, and the use of each setting in `app.cpp`: `[manual]`, plan step 9.
- That `app` ignores a key repeat. The test holds the zoom key over five commands with one press. A second press without a release has no rule in `plan.md`.
- Two fast clicks of the toggled zoom between two commands. No rule names the result.
- A toggled zoom that ends before the next command is built.
- A save into a folder that takes no new file runs on macOS only, because Windows has no such permission. The case of a target that is a folder runs on both.
- Windows.

**Proof with a reference**

A reference implementation of the Interface was written in a temporary folder outside the repo, only for this proof: `/tmp/claude-502/t37-proof`. The permission check of the session refused to delete it. Ship must not read or copy it: it is a quick draft, and no review saw it. Nothing under `src/` changed.

- Right code: 24 of 24 tests pass in debug with ASan and UBSan and in release, after the changes of the night review. The test files compile with the warning flags of the project and `-Werror`.
- Wrong code: 84 variants of the reference with one mistake each, in release. All 84 fail a test or never end. They cover the worry line for the functions, but not the code in `app.cpp`. The first version of the tests missed 6 of the 84. `night-test-review.md` lists the changes.
- Older tests with the reference, in debug: all cases of T02, T15 and T24 pass. T16, T27 and the others did not run with it.
- `format-check` is clean.

## Acceptance checks

- [x] [test] settings written and read back are equal.
- [x] [test] Each value outside its range falls back to its default with a log message; a corrupt file loads the defaults.
- [x] [test] Every action of section 4 can be bound, and one key cannot hold two actions.
- [ ] [manual] M1 of the plan: the game runs in the window with the settings of the file. Run by `tools/night.py`. The part about the file is open, see Results.
  - Command: `build/debug/project341 --seed 1 --ticks 1250`
  - Pass: exit code 0, no `GL error` line and no `[warn]` line about a setting or the window mode, and `settings.toml` exists after the run.

## Results

- `ctest --preset debug -L T37-settings` and `ctest --preset release -L T37-settings`: `100% tests passed out of 25`, the 24 tests of the table and the build test.
- Rules of the plan: `ctest --preset release -L "T02-window-input-and-main-loop|T15-hud|T16-sound|T24-spectating-and-team-display|T27-pellets-and-zoom"` gave `100% tests passed out of 100`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 992`, `ctest --preset release` gave `100% tests passed out of 1011`. Both builds have no compiler warning. `format-check` and the `lint` build are clean.
- `git diff ee135da -- tests/acceptance/T37-settings/` printed nothing, and `git status --porcelain` of that folder printed nothing. No locked test of an older ticket changed. `tests/input_test.cpp`, which is not locked, passes the bindings to `releaseMouseButtons`.
- M1, window run by `tools/night.py` in fullscreen: exit code 0, `ticks=1250 frames=838`, no `GL error` line, no `[warn]` line about the window mode. **It did not pass in full**: the log has `[warn] the settings file cannot be written`, and `~/Library/Application Support/project-341/project-341/settings.toml` does not exist. The sandbox of `tools/night.py` allows writes only under `build/` and the temporary folders, so no window run of the night can create the file. The log file gives the same kind of line in each night run.
- In place of the open part, the same program ran with its home folder in a temporary folder (`CFFIXED_USER_HOME`) and `SDL_VIDEO_DRIVER=dummy`. This driver has no OpenGL, so each run ended with exit code 1 at `the window does not open`, after it had read the settings. The first run wrote `settings.toml` with the defaults and no `[warn]` line, and the second run read it with no `[warn]` line. With `frame_limit = 5` and `jump = 'W'` the log had one `[warn]` line for each of the two names. With broken syntax it had one `[warn]` line with the path. The program changed neither file.
- The code review of the night changed two things in the reading of the file. An empty table in the place of a setting, such as `fps = {}`, now gives a `[warn]` line with the name. A read that stops early now counts as a file that cannot be read. `tests/settings_test.cpp`, which is not locked, tests the empty tables and a file without the permission to read. No test makes a read stop early. All results above except the window run come from the code after this review.
- To close M1, the owner runs `build/debug/project341 --seed 1 --ticks 1250` in a terminal and checks that `settings.toml` is there.
- No test covers the use of the settings in `app.cpp`: which setting reaches which user, the window mode and vsync. No run checked a resolution other than the desktop mode, a binding on a real key or mouse button, or the FPS text on a display.
- The game starts in fullscreen from now on, as PLAN 10 says. `docs/BUILDING.md`, "Settings", describes the file.
- Windows not verified. The rename over an existing settings file is the part to watch there.
- Decisions 584 to 597 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665).
- Commit: `tools/night.py` makes it after this step.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
