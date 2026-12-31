# T38 Menus and draft screen

Status: done
Depends on: T36, T37
Read: PLAN sections 4, 10, 11, 15

## Do

the menu state model of section 10, main menu, team size and difficulty, the draft screen, pause, the app state of the match result screen, the settings screens, the start into the menu when no match flag is given.

## Test scenarios

Folder: tests/acceptance/T38-menus-and-draft-screen/
Run: `ctest --preset debug -L T38-menus-and-draft-screen`, and `ctest --preset release -L T38-menus-and-draft-screen`

Today the program does not compile. The first error of each of the 5 source files is the missing header `app/menu.h` (`menus.h:13`), which `plan.md` names. Two debug builds and one release build gave the same error.

The column "Today" gives the first line that fails with the interface declared and empty bodies (plan step 1), from a debug run outside the repo. There 21 tests fail and 1 guard passes. "No item" is the check `REQUIRE(count == 1)` of `indexOf` in `menus.h`: the menu has no such item yet. The column "Green at" comes from reading `plan.md`.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| screens: each one is reached and left with the keyboard only and with the mouse only (table: 11 screens and 2 hands) | A1 | does not compile. Then no item | step 4: the way to a match goes through a draft |
| screens: the items stand in their order and each item and Back lead to their screen (table: 16 situations) | R1, and "Exact rules": the items `Back` and `Cancel` act as the input `Back`, and a new screen selects its first enabled item, also after `Back` and `MatchEnd` | does not compile. Then no item | step 4 |
| settings: they return to the screen that opened them and select the item that opened each screen (table: from the main menu and from pause) | R2, with the item `Back` and with the input | does not compile. Then no item | step 4 |
| selection: Up and Down visit each enabled item and wrap and skip the others (table: 16 situations) | R3 | does not compile. Then no item | step 4 |
| selection: an input that the screen does not take changes nothing (table: 16 situations and each kind of input) | R3 | does not compile. Then no item | step 4 |
| inputs: the pause input pauses a match and the keys of a menu are fixed (table: 5 pause inputs) | R9, and "Exact rules", `menuInputFor` | does not compile. Then no item | step 4 |
| settings: a change through the menu is in a fresh load of the file and changes nothing else (table: 13 settings and a key from the defaults and from other values) | A3 | does not compile. Then no item | step 3 |
| numbers: each step is exact and stops at the limits (table: 4 settings with 50 steps up and down and both limits and 300 random steps of a fixed seed) | R4 | does not compile. Then no item | step 3 |
| numbers: a value between two steps is rounded first and no frame limit gives the default (table: 13 steps) | R4 | does not compile. Then no item | step 3 |
| resolution: the steps go from the desktop mode through each size once and stop at both ends (table: a list of 7 sizes and an empty one) | R4 | does not compile. Then no item | step 3 |
| match setup: team size and difficulty go from 1 to 5 and start again at 1 | R5 | does not compile. Then no item | step 3 |
| key capture: a free input is bound and a used one is refused and the player can always leave (table: 10 inputs for Reload) | R6 | does not compile. Then no item | step 3 |
| key bindings: each action gets the key of its own row and the default keys come back alone (table: 18 actions) | R6 | does not compile. Then no item | step 3 |
| draft: only free characters are offered and team B acts by itself (5 team sizes and 20 seeds with random choices of the human) | A2, R7, and "The screens": the list stays the roster in its order while turns are left | does not compile. Then no item | step 4 |
| draft: a new start gives a new draft of its own seed (table: after Back in the middle and at the end and after a match and after pause) | R7 | does not compile. Then no item | step 4 |
| draft result: the match has the characters and the seed and the difficulty of the screens (5 team sizes and each pick of the human) | R8, R5 | does not compile. Then no item | step 4 |
| start: a match flag starts the match and every other command line opens the menu (table: 19 command lines) | A4 | does not compile. Then `parsed.options.matchFlag == (row.screen == Screen::Playing)` | step 3. `plan.md` runs A4 at step 2, but this test also leaves the match through pause and through the result screen |
| smoke: the auto-draft starts a match on arena01 with the default config (1250 ticks) | A5 | does not compile. Then guard: passes, fails when `Match` drafts from another seed or leaves the characters out of the config | always |
| view: it has the row of each item and the selection and the draft of the screen (table: 20 situations) | "Exact rules", `menuView` | does not compile. Then no item | step 5 |
| layout: every row and text is in the view and a click hits the row that shows its text (table: 20 situations at 5 sizes) | R10 | does not compile. Then no item | step 5 |
| layout: the result screen stands below the scoreboard of the match end (table: 5 sizes) | R10 | does not compile. Then no item | step 5 |
| layout: a point on an edge of a row belongs to the row on its right and below it | R10 | does not compile. Then `menuRowAt(layout, row.point) == row.expected` | step 5 |

In debug the smoke test takes about 11 s and the draft result about 5 s. Every other test takes under 1 s.

What the tests require beyond the words of `plan.md`:

- `menuStart` makes `displayModes` a list with each size once. The interface says "each size once", and SDL lists a size for each refresh rate.
- The label or the value of a setting changes when the setting changes, so the player sees it. The same holds for the row of an action on the key screen when its key changes.
- A screen that `Back` or `MatchEnd` opens has its first enabled item selected, whatever index the old state had. A match has no item, so the test also sets the index 1 and 2 by hand there. A model that leaves the old index would select "leave the match" after a pause.
- The two selection tests fail when no situation of their table has a disabled item. Today the draft of seed 341 has one, because team B bans first.
- The label and the value of a row stand inside the rect of that row, unshortened, and the value is right of the label. The longest key names have 18 characters. Another selected row looks different.
- The draft lists put no text on a row: the same number of texts touches the rows with the lists and without them.

For the review: after a pick of the last free character of the list, the next enabled item below it is `Back`. The rule of `plan.md` says so, and the test holds it. A second `Return` then drops the draft. No document forbids it, but it can surprise a player.

Not tested:

- R11: the older test programs.
- M1, M2 and all of `app.cpp`: starting and destroying a match, the saving, the capture of the mouse, the display mode, the pixel density, `--ticks` in a menu. Plan steps 7 to 9.
- `Renderer::loadLevel` and `Renderer::clear`: they need a window.
- Titles, notes, labels and the title `kDisplayName` of the main menu: "Rules for the tests" excludes them.
- That `Back` empties `MenuState::draft`. A new start replaces it, so no caller sees a difference.
- A step from a value exactly between two multiples, such as a field of view of 112.5. No rule names the direction.
- That the screen `Adjust` shows the value. Its items carry no value, and "Rules for the tests" excludes titles and notes. The pictures of plan step 8 show it.
- That a disabled row or the row under the mouse looks different. `plan.md` has no rule for it.
- Windows.

**Proof with a reference**

A reference implementation of the Interface was written in a temporary folder outside the repo, only for this proof: `/tmp/claude-502/t38-proof`. It still stands there. Ship must not read or copy it: it is a quick draft, and no review saw it. Nothing under `src/`, `tests/support/` or another ticket's folder changed.

- Right code: 22 of 22 tests pass, in debug with ASan and UBSan and in release. Two release runs gave the same result. The test files compile with the warning flags of the project and `-Werror`.
- Wrong code: 102 variants with one mistake each, in release. 101 fail a test. The one that passes is the `Back` that keeps the old draft, see "Not tested". The guard was broken in the same way, in a copy of `match.cpp` and not in `src/`.
- `format-check` is clean. `lint` covers `src/` only.
- The night test review (`night-test-review.md`) changed four test files: `screens_test.cpp`, `draft_screen_test.cpp`, `settings_menu_test.cpp` and `start_test.cpp`. No test case was added, removed or renamed. It wrote 9 more variants with one mistake each. All 9 passed the tests as they were, and all 9 fail the tests as they are now. The changed tests against the reference: 22 of 22 pass in release and in debug with ASan and UBSan, with 49043 assertions. With empty bodies 21 fail and the guard passes, each at the line of the column "Today". The program in the repo still stops at `menus.h:13`, `app/menu.h` not found, in all 5 source files, in debug and in release. `format-check` is clean. The builds and the variants are in `/tmp/claude-502/t38-review`. The 102 older variants did not run again: the review only added assertions, and the values it rewrote with constants are the same numbers.
- A second session of this step changed no test file and ran the checks again on the files as they stand: two debug builds of the program in the repo stop at `menus.h:13`, `app/menu.h` not found, in all 5 source files. Against the reference 22 of 22 pass in debug and in two release runs, and with empty bodies 21 fail and the guard passes. `format-check` is clean. The new builds are in `rel2`, `dbg2` and `stub2` of the proof folder.

## Acceptance checks

Command of each `[test]` check: `ctest --preset debug -L T38-menus-and-draft-screen`, then `ctest --preset release -L T38-menus-and-draft-screen`. Pass: `100% tests passed`.

- [x] [test] every screen can be reached and left with the keyboard only and with the mouse only, shown on the menu state model.
- [x] [test] The draft screen offers only characters that are not banned or taken.
- [x] [test] A setting changed through the menu state model is read back by a fresh load of the settings file.
- [x] [test] Any match flag starts straight into the match; with no match flag the menu opens.
- [x] [test] The smoke test of milestone 7: the result of the auto-draft starts a match on `arena01` with the default config.
- [ ] [manual] M1 of the plan: a match with a match flag still runs in the window. Run by `tools/night.py`: its run at the end of the ticket closes this box.
  - Command: `build/debug/project341 --seed 1 --ticks 1250`
  - Pass: exit code 0 and no `GL error` line.
- [x] [manual] M2 of the plan: the main menu opens and draws.
  - Command: `build/debug/project341 --ticks 250`
  - Pass: exit code 0, no `GL error` line, no `match:` line, and the last lines have `ticks=250`.

## Results

All commands ran on 2026-12-30 on the final code, after the last change to `src/` by the code review of the night (`src/app/app.cpp`, SHA-256 `89b71b21...e7b4ec661d`) and with both presets built from it. The one exception is the picture run of plan step 8: it ran before the two changes of the review.

- `ctest --preset debug -L T38-menus-and-draft-screen` and `ctest --preset release -L T38-menus-and-draft-screen`: `100% tests passed out of 23`, the 22 tests of the table and the build test.
- Rule R11 of the plan, the older tests: `ctest --preset release -L "T02-window-input-and-main-loop|T15-hud|T23-headless-matches|T24-spectating-and-team-display|T26-characters-and-loadout|T36-draft|T37-settings"` gave `100% tests passed out of 150`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 1015`, `ctest --preset release` gave `100% tests passed out of 1034`. Both builds have no compiler warning. `format-check` and the `lint` build are clean.
- `git diff 4091524 -- tests/acceptance/T38-menus-and-draft-screen/` printed nothing, and `git status --porcelain` of that folder printed nothing. No file under `tests/` changed, so no locked test of an older ticket changed.
- M2, window run by `tools/night.py` on the final debug program, `build/debug/project341 --ticks 250`: exit code 0, no `GL error` line, no `match:` line, `[info] ticks=250 frames=471`. The log has two `[warn]` lines: the sandbox of the night lets the game write neither the log file nor `settings.toml`. Log: `.scratch/T38-menus-and-draft-screen/window/114423-1.log`.
- M1, `build/debug/project341 --seed 1 --ticks 1250`: the final debug program ran it as a window request, with exit code 0, no `GL error` line and `[info] ticks=1250 frames=815`. Log: `.scratch/T38-menus-and-draft-screen/window/114432-2.log`. Its box stays empty: the run of `tools/night.py` at the end of the ticket closes it.
- The pictures of plan step 8. A temporary script in `app.cpp` sent menu inputs and saved 14 pictures: main menu, match setup, three states of the draft, the match, pause, settings, the screen of a number, key bindings, a refused key, the main menu again, a second match, the result screen. The first run showed every screen as planned and one fault: on the menus over a match the title and the note stood over the score panel of the HUD. The fix: only `Playing` and `Results` draw the HUD (decision 609). The last run, `build/release/project341 --ticks 3000` with the script on the code with this fix and before the two changes of the code review, gave exit code 0, no `GL error` line and 14 saved pictures. Pause, settings, the screen of a number and the refused key show no HUD, and the match and the result screen still show it. The second match shows no effect, held key or level of the first one. The script is removed: `grep -rn TEMP-T38 src` prints nothing, and both programs were built again without it.
- On the picture of the result screen the row stands over the skill icons. The script sent `MatchEnd` while the match ran. At a real match end `hudLayout` gives the scoreboard only, and the layout test holds the row below its panel. No picture shows a real match end.
- Where the code differs from the plan:
    - `Renderer::clear` is a static member, as the lint check `readability-convert-member-functions-to-static` asks.
    - A change of the key bindings resets the `InputState`, as a new match does by the plan, so a held key cannot act as another action.
    - A new match resets the `TickClock`, so the time of the start is no time of the match.
    - A menu over a match hides the HUD, see above.
    - The steps and limits of the numbers are the table `kNumbers` in `src/app/menu.cpp`.
- No test covers `app.cpp`: the start and the end of a match from the menu, the saving after a change, the capture of the mouse, the display mode, the pixel density and `--ticks` in a menu. The pictures and M2 show the drawing and the way through the screens. No run of the night showed a change of the resolution or of the fullscreen mode, a click of a real mouse or a real key on the key screen. The model side of each of them is tested.
- The code review of the night (`.scratch/T38-menus-and-draft-screen/night-code-review.md`) changed `src/app/app.cpp` twice. A fixed menu key that is also the key of the debug overlay now goes to the menu first (decision 614). The window program logs `match: end` when a match ends and the result screen opens (decision 615). Two window runs and one trial with no window are the evidence:
    - The real match end, `build/debug/project341 --seed 1 --rounds 1 --ticks 20000`: exit code 0, no `GL error` line, one line `[info] match: end`, `[info] ticks=20000 frames=33467`. Log: `.scratch/T38-menus-and-draft-screen/window/114450-3.log`.
    - A saved setting and the order of menu and overlay, `build/release/project341 --ticks 250` on a release program with a temporary probe in `app.cpp`. The probe sent presses and one click on the main menu and wrote the settings to `build/t38-review-settings.toml`. Its source is not kept, so the log lines are the only record of what it sent. Down and Return opened the settings (`screen=6`). A click on the row Fps set `fps=1`, the counter showed, the log has no second "cannot be written" line, and the file has `fps = true`. Escape went back to the main menu. With the overlay on F9 the press opened the overlay (`overlay=1`). With the overlay on Return the line is `selected before=1 screen=1 overlay=0`: the overlay stayed closed and the screen changed. The line does not say which input took the selection from row 1 to row 0 and closed the overlay before the press, so this run alone does not prove the order. The session that wrote the probe named this line as the expected one before the run. Exit code 0, no `GL error` line. Log: `.scratch/T38-menus-and-draft-screen/window/114740-4.log`.
    - The trial with no window, `.scratch/T38-menus-and-draft-screen/review-trial.cpp`. It includes the final `src/app/app.cpp`, is built outside the repo with the debug flags (ASan and UBSan) and linked with the libraries of `build/debug`, and calls `handleInput` on a `Game` with no window. 10 of 10 cases pass: with the overlay on Return, Keypad Enter, Up, Down, Escape or the left mouse button on a row, the menu takes the press and the overlay does not change; with the overlay on F9 or F1, and for a click beside the rows, the overlay opens. Against a copy of `app.cpp` with the old order (`if (overlayKey)` in place of `if (overlayKey && !made)`) 7 of the 10 cases fail. The trial is no part of the repo and of no test program.
    - The probe is removed: `grep -rn TEMP-T38 src` prints nothing, the release program was built again from the final source, `grep -a -c "probe:" build/release/project341 build/debug/project341` gives 0 for both, and `ctest --preset release` ran again on it: `100% tests passed out of 1034`. No permanent test holds the order of menu and overlay: it is in `app.cpp`, which no test program builds.
- Decisions 598 to 615 in `docs/DECISIONS.md` were night choices. The owner accepted them on 2026-12-31 (decision 665). The proposed text for PLAN 10, 11 and 12 and for ADR 7, 10 and 11 stands at the end of that section. Two of them are open points with no change made: after a pick of the last free character the selection goes to `Back` (610), and the check of T39 needs a match flag, `project341 --seed 1 --ticks 1250` (612).
- `docs/BUILDING.md` describes the start into the menu, the keys, pause, `--ticks` in a menu and the settings screens. `docs/BACKLOG.md` has "what a character can do, on the draft screen".
- Windows not verified. The parts to watch there: the list of display modes, the switch of the fullscreen mode and the pixel density.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
