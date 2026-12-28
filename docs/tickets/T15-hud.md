# T15 HUD

Status: done
Depends on: T11, T14
Read: PLAN sections 8, 10, 11

## Do

2D quads and text in `render`, the font, the HUD items that exist so far, the round-end banner, the content of the match-end scoreboard, `--screenshot`.

## Test scenarios

Folder: tests/acceptance/T15-hud/
Run: `ctest --preset debug -L T15-hud`

Tests commit: `1ab97e6`. The column "Today" is the result with only the interface declared, before the code.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| layout: every element stays on screen at the four sizes and each state shows its elements and no other (table: 11 states and 4 sizes) | A1, w1, w2, w3, w4 | fails: `huds.h:115` the font is not loaded. With a loaded font: `layout_test.cpp:161` `"" == "Crosshair Health Ammo RoundTimer RoundScore AliveCount Zone"`, 44 of 44 | step 3 |
| crosshair: crosshairGap is the radius of the spread disc on screen (table: 4 spreads and 4 sizes and 3 fields of view) | A2 bullet 1, w5 | fails: `crosshair_test.cpp:54` the gap is not the projected point, 36 of 48 rows, and `:61` 27 of 36 rows at 16:9. The 12 rows with spread 0 pass as guards | step 3 |
| crosshair: the gap follows currentSpread while the view slot stands and runs and jumps and crouches | A2 bullet 2, decision 132, w5, w6 | fails: `huds.h:115`. With a loaded font: `crosshair_test.cpp:145` `2004 == 0` broken checks (501 ticks at 4 sizes), then `:146` to `:148` | step 3 |
| crosshair: the gap follows the spread of the view slot and the field of view of the view | A2 bullet 3, w5 | fails: `huds.h:115`. With a loaded font: `crosshair_test.cpp:177` no crosshair of four quads, 16 of 16 | step 3 |
| texts: each element shows the values of the state for the view slot (table: 21 rows) | R1, w7, w8, w9, w10 | fails: `huds.h:115`. With a loaded font: `text_test.cpp:187` `"" == "73"`, 20 of 21 rows. The row "the zone off" passes as a guard | step 3 |
| texts: clockText rounds the seconds up and shows them as m:ss (table: 11 values) | R1, w8 | fails: `text_test.cpp:213` `"" == "0:00"`, 11 of 11 | step 3 |
| kill feed: a Death event gives one row and one text with the killer and the victim and the zone (table: 6 events) | R2, w11 | fails: `feed_test.cpp:62` `feed, marker 0 None == feed [0>5 Body 625], marker 0 None`, 6 of 6 | step 3 |
| kill feed: the rows keep the order of the events and the oldest row leaves a full feed | R2, w11 | fails: `feed_test.cpp:90` `0 == 5` rows | step 3 |
| kill feed: a row leaves after kKillFeedTicks calls of tickHud | R2, w11 | fails: `feed_test.cpp:103` no row after the Death event | step 3 |
| kill feed: a kill on a map gives the line of the shot to both players and the hit marker to the shooter (2 zones) | R2 and R3 "the real path", w11, w12 | fails: `feed_test.cpp:240` `feed, marker 0 None == feed [0>5 Head 625], marker 25 Head`, both zones | step 3 |
| hit marker: only a Damage event with the view slot as attacker of another player starts it (table: 18 event lists) | R3, w12 | fails: `feed_test.cpp:175` `feed, marker 0 None == feed, marker 25 Body`, 6 of 18 rows. The 4 "no marker" rows and the 8 other event types pass as guards | step 3 |
| hit marker: it shows around the centre as quads for kHitMarkerTicks calls of tickHud | R3 | fails: `feed_test.cpp:187` `feed, marker 0 None == feed, marker 1 Head` | step 3 |
| banner: RoundEnd shows the result of the last round and no other phase shows a banner (table: 8 rows and 2 scores) | R4, w13 | fails: `huds.h:115`. With a loaded font: `banner_test.cpp:55` `"" == "TEAM A WINS THE ROUND"`, 6 of 16. The 5 rows with no banner pass as guards | step 3 |
| banner: a round that a kill ends shows the banner of the winner until the next round starts (2 winners) | R4 "the real path", w13 | fails: `huds.h:115`. With a loaded font: `banner_test.cpp:96` `"" == "TEAM A WINS THE ROUND"`, every RoundEnd tick of both rows | step 3 |
| scoreboard: MatchEnd shows the title and the score and the headings and one row per active slot in slot order (table: 1v1 and 5v5 at 4 sizes) | R5, decisions 132 and 144, w14 | fails: `huds.h:115`. With a loaded font: `scoreboard_test.cpp:100` `"" == "Scoreboard"`, then it stops at `:103` with 0 texts | step 3 |
| scoreboard: Freeze and Playing and RoundEnd show no scoreboard | R5, w14 | fails: `huds.h:115`. With a loaded font: `scoreboard_test.cpp:137` no `Health` element, 3 of 3. The "no scoreboard" checks pass as guards | step 3 |
| scoreboard: playerName is Player 1 to Player 10 for slots 0 to 9 | R5, decision 132 | fails: `scoreboard_test.cpp:150` `"" == "Player 1"`, 10 of 10 | step 3 |
| font: a path with no file is refused and the font of the assets loads with no window | R6 | fails: `font_test.cpp:31` the refusal has no message, then `:36` and `:38` the font of the assets does not load | step 2 |
| font: textWidth grows in step with the size and is the sum of its characters and textRect is the place of a text | R6, w17 | fails: `huds.h:115`. With a loaded font: `font_test.cpp:60` `0 > 0`, 10 of 10 texts | step 2 |
| options: --screenshot and --size parse together in both orders and with other flags (table: 5 lines) | R7 | fails: `options_test.cpp:85` `result.ok` is false, then it stops at `:87` | step 4 |
| options: without --screenshot and --size both fields are empty | R7 "no flag" | passes as a guard, fails (`options_test.cpp:106`) when the default of `Options::size` is not empty | always, from step 1 |
| options: one flag without the other or a bad file or a bad size is an error that names the flag (table: 16 lines) | R7, w15, w16 | fails: `options_test.cpp:145` the message does not name `--size`, the 11 lines with a bad size. The 5 other lines pass as guards: today both flags are unknown flags | step 4 |

The worries:
- w1 an element leaves the screen at 3440x1440 or at 1280x720 with the largest numbers. w2 a long kill feed line or a 10-row scoreboard runs off an edge. w3 an element is missing and the test still passes on an empty list. w4 the bounds of an element do not cover its items.
- w5 the crosshair gap uses the 16:9 angle on a wide window, or a copy of the spread formula, or the spread of slot 0 for another view slot. w6 the gap does not change when the player runs or jumps.
- w7 the HUD shows slot 0 when the view slot is another one. w8 the timer rounds down or counts the wrong phase. w9 the alive count includes dead or inactive players. w10 the zone text ignores the holder.
- w11 the kill feed swaps killer and victim, or drops the hit zone, or never loses a row. w12 the hit marker shows for a hit by another player.
- w13 the banner shows outside RoundEnd or names the wrong team. w14 the scoreboard lists an inactive slot, or mixes the teams, or shows outside MatchEnd.
- w15 `--screenshot` passes without `--size`. w16 a size like `0x720` or `1280X720` or `1280x720x1` passes. w17 the text width does not scale with the size.

Not tested: the `[manual]` checks, and the drawing with OpenGL (`drawHud`, `Renderer::draw2d`, `ScreenshotTarget`, `runScreenshot`).

## Acceptance checks

- [x] [test] every HUD element stays on screen at 1280×720, 1920×1080, 2560×1440 and 3440×1440.
- [x] [test] The crosshair gap follows the formula of section 8.
  - Command of both `[test]` checks: `ctest --preset debug -L T15-hud`.
- [x] [manual] Screenshots at those sizes are committed under `docs/tickets/T15-hud/`.
  - Command: `for s in 1280x720 1920x1080 2560x1440 3440x1440; do build/debug/project341 --screenshot docs/tickets/T15-hud/hud-$s.png --size $s --seed 1 --ticks 11800; done`, then `sips -g pixelWidth -g pixelHeight docs/tickets/T15-hud/hud-*.png` and `git ls-files docs/tickets/T15-hud`.
  - Pass: four tracked files under `docs/tickets/T15-hud/`, each of the right size.

## Results

Run on the development Mac on 2026-12-28, before the commit of the code. Windows: CI run on pull request #30, see below.

- Tests of the ticket: `ctest --preset debug -L T15-hud` gave `100% tests passed out of 23`: 22 test cases and the build of the program. With only the interface declared, 21 of the 22 cases failed, as the table expects. The other one is a guard.
- All tests: `ctest --preset debug` gave `100% tests passed out of 303`, `ctest --preset release` gave `100% tests passed out of 308`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- `git diff 1ab97e6 -- tests/acceptance/T15-hud/` printed nothing. No locked test changed.
- The font: `git ls-files assets/fonts` prints `JetBrainsMono-Bold.ttf` and `OFL.txt`, and `OFL.txt` names the SIL Open Font License, Version 1.1.
- Tests outside the locked folder: `tests/draw2d_test.cpp` checks a file that is not a font, the place of every glyph in the line and in the atlas, an unknown byte, and the texel for quads.
- The `[manual]` checks ran in Terminal by the owner on the final code of `src/` and `assets/`, because the sandbox of Claude has no display. Claude read the logs and the files. The log names `OpenGL 4.1 Metal - 91.7`.
  - The four screenshots: no run failed, no line contains `GL error`, and `sips` prints 1280 x 720, 1920 x 1080, 2560 x 1440 and 3440 x 1440. `git ls-files docs/tickets/T15-hud` prints the four files. They show tick 11800 of seed 1, the banner `DRAW`.
  - `build/debug/project341 --ticks 1250`: exit code 0, no `GL error` line, and the log ends with `ticks=1250 frames=2464`.
  - `--screenshot /nonexistent-dir/x.png --size 1280x720`: exit code 1 and one `[error]` line.
- Claude drew frames with a temporary program outside the repository, with the code of `render` and `ui` and an OpenGL context with no window ("Apple Software Renderer"). The HUD, the kill feed, the hit marker, the banner and the scoreboard looked right, and no line contained `GL error`. In that renderer the floor of the map was missing at every size wider than 16:9, also with no HUD. The screenshot at 3440 x 1440 from the graphics card shows the floor, so the fault is in the software renderer.
- The kill feed, the hit marker and the scoreboard were seen in those temporary frames only, not in the game. T17 judges them.
- After review round 1: decisions 312 and 313, and the command of the screenshot check. All checks above ran again after these changes, the `[manual]` ones by the owner. The four screenshots are the same files, byte for byte, as before the change. The UTF-8 arguments did not run on Windows.
- Open from the review: a font file that is cut off after its header is not refused. The font is part of the build, so only a damaged copy can cause this.
- Windows CI: the run of pull request #30 on commit 6b5cc2b is green, `windows-debug` and `windows-release` (https://github.com/ok2ju/project-341/actions/runs/52302624935). It builds the program and runs the tests. It does not start the game, so the drawing and the UTF-8 arguments are not verified on Windows.
- Commit: 6b5cc2b on branch `T15-hud`, after the tests commit 1ab97e6. Merged to `main` as 24fa04d (#30).
