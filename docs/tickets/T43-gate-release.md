# T43 Gate: release

Status: done
Depends on: T36, T37, T38, T39, T40, T41, T42
Read: PLAN sections 1, 10, 15

## Do

### Checklist

- the Windows zip on a PC with no developer tools
- the macOS app zip on the development Mac
- a full match from the menu through the draft
- every settings screen
- the benchmark on the owner's Windows PC

### Values to try

the light list, the quality levels, the draft weights.

Current numbers, copied from PLAN. The sun constants are a night choice that PLAN does not have yet. Every number is **[tune]**.

#### The light list

This is the section "Night design (owner review pending)" of T39 (decision 623). The owner approved it at this gate on 2026-12-31 (decision 663), and PLAN 7 now holds it. `assets/maps/arena01.map` holds the same 14 lights. Z 0 is the floor. 2 of the 16 lights are free.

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

The sun and the ambient light (decision 621, a night choice that the owner accepted on 2026-12-31, decision 665), in `src/render/lighting.h`:

| Constant | Value |
| --- | --- |
| `kSunDirection` | 0.4, 0.25, 0.88 |
| `kSunColor` | 0.62, 0.59, 0.52 |
| `kSkyColor` | 0.46, 0.50, 0.56 |
| `kGroundColor` | 0.26, 0.25, 0.24 |

#### The quality levels (section 10)

| Setting             | Range                               | Default       |
| ------------------- | ----------------------------------- | ------------- |
| Quality             | low, high                           | high          |

The two levels differ in one thing: high draws the shadows of the sun from a shadow map of 2048 texels, and low draws no shadow pass. At low the sun lights every face that looks at it. The point lights, the ambient light, the textures, the particles and the resolution are equal at both levels.

#### The draft weights (section 14)

- One data row per character: `id`, `codeName`, `signatureWeapon`, `movementSkill`, `controlSkill`, `protectSkill`, `draftWeight` (default 1.0) and the box table of its model (section 10).

No row of `kCharacters` sets a weight, so all 12 have 1.0: Bolt, Mast, Kite, Wren, Flint, Moss, Pike, Dune, Rook, Vale, Ember and Quill.

With a team size of 5 the draft has 2 bans and 10 picks for 12 characters. So every character is banned or picked, and a weight changes only which character the bot captain bans and which ones it takes first. With a smaller team a weight also decides which characters play.

### Final values

The owner closed the gate on 2026-12-31 with the current values (decision 662). No value changed.

- The light list: the 14 lights of the table above. PLAN 7 holds them.
- The quality levels: low and high, default high. PLAN 10 holds them.
- The draft weights: 1.0 for each of the 12 characters, the default of PLAN 14.
- The sun and the ambient light did not change. Decision 621 was a night choice then. The owner accepted it later on 2026-12-31 (decision 665).

## Test scenarios

none

## Acceptance checks

- [x] [owner] OWNER CHECK: both zips run, the benchmark prints a `frame_ms_p99` at or under 4.17 on the owner's Windows PC, players stay easy to see everywhere, and the draft and menus are clear.

Closed by the owner on 2026-12-31 with the answer "everything works". The benchmark: the owner reported a pass and kept no number. The text below is the guide that the owner played from.

OWNER: The release under test is `v0.1.0-rc2`. Its two zips are in `build/t42-rel/` on the development Mac, from your download for T42:

- `project-341-v0.1.0-rc2-windows-x64.zip`
- `project-341-v0.1.0-rc2-macos-arm64.zip`

The tag is on commit 92136da. The commits after it change documents only, so the zips hold the code of this branch. To get them again: `gh release download v0.1.0-rc2 -D build/t42-rel`.

OWNER: What the build has. Claude read this from the code and did not see the game.

- A start with no flag opens the main menu. The window title is `Project 341 0.1.0`. Fullscreen is on by default, and Alt+Enter switches it.
- In every menu: the arrow keys up and down move, Return accepts, and Esc goes one screen back. A click with the left mouse button selects a row and accepts it. No key changes a value to the left or to the right: Return switches an on/off setting, and a number in the settings opens a screen of its own.
- In a match, Esc opens the pause screen and the match stands still. The other keys are in the player `README.md`.
- A match from the menu plays `arena01` with `--rounds` 7, the default.
- On Windows the game is a console program (`src/CMakeLists.txt:99` has no `WIN32`). So a start by double click opens a console window beside the game window.
- The settings file `settings.toml` and the two log files are in `%APPDATA%\project-341\project-341` on Windows and in `~/Library/Application Support/project-341/project-341` on macOS.

OWNER: Session 1, the Windows zip on a PC with no developer tools.

1. On the PC, download `project-341-v0.1.0-rc2-windows-x64.zip` in a browser from the release page `https://github.com/ok2ju/project-341/releases/tag/v0.1.0-rc2`. The repository is private, so the browser needs your GitHub login. A player gets the file this way. A copy from the Mac may not show the question of Windows in step 3.
2. Unzip it into a folder. The folder holds `project341.exe`, `assets`, `README.md` and `THIRD_PARTY.md`.
3. Follow the player `README.md`: start `project341.exe` by double click. Windows shows "Windows protected your PC". Select "More info", then "Run anyway".
4. Pass: the main menu shows, with no message about a missing DLL. The title of the window is `Project 341 0.1.0`, and the exe and the task bar show the icon.
5. In a Command Prompt in that folder: `project341.exe --version` prints `Project 341 0.1.0`.

OWNER: Session 2, the macOS app zip on the development Mac.

1. The player's way: download `project-341-v0.1.0-rc2-macos-arm64.zip` in Safari from the release page, unzip it by double click, and open `Project 341`. macOS refuses. Follow the player `README.md`: System Settings, "Privacy & Security", "Open Anyway". Then open the game again.
2. The copy in `build/t42-rel/` does not show this: `xattr` gives it no `com.apple.quarantine`, so macOS does not ask. Use it only to save the download: `unzip build/t42-rel/project-341-v0.1.0-rc2-macos-arm64.zip -d build/t43-mac`, then `open "build/t43-mac/Project 341.app"`.
3. Pass: the main menu shows. The title of the window is `Project 341 0.1.0`, and the Dock shows the icon. T42 left the title and the question of macOS open for this gate.

OWNER: Session 3, a full match from the menu through the draft. Do it once on each system.

1. Main menu: "Play".
2. Match setup: "Team size" and "Bot difficulty" each go up by 1 with Return and go from 5 back to 1. The defaults are 5 and 3. Then "Start the draft".
3. The draft screen shows the 12 characters in a list, team A ("you") on the left and team B on the right, each with its bans and its picks. The note above the list says what to do:
    - "Ban a character": accept one row.
    - "Pick a character for your team": accept one row for each player of your team.
    - "Choose the character that you play": the list now holds the picks of your team. Accept one, and the match starts. You are slot 0.
4. The bot captain of team B has no turn that you can watch. Its ban and its picks are in the list after your choice, as "banned by B" and "picked by B". A coin decides which team starts, and the screen does not say who won it. When team B starts, its ban is there when the screen opens.
5. Esc in the draft drops the draft and goes back to the match setup. The next draft has a new seed.
6. Play the match to its end. Try the pause screen on the way: "Resume", "Settings" and "Leave the match".
7. The result screen shows the scoreboard and one row, "Main menu".
8. For the pick order of a small team, start a second draft with team size 2.

OWNER: Session 4, every settings screen. Open "Settings" once from the main menu and once from the pause screen: "Back" returns to the screen that opened it. Each change is saved at once.

1. The settings screen has these rows, in this order: Mouse sensitivity, Field of view, Zoom mode, Frame limit, Vsync, Fullscreen, Resolution, Quality, Master volume, Speed meter, FPS counter, Key bindings, Back.
2. The screen of a number opens from Mouse sensitivity, Field of view, Frame limit, Master volume and Resolution. Its rows are a large step up, a small step up, a small step down, a large step down and "Back". Frame limit also has "No limit". The steps are 0.1 and 1 for the sensitivity, 1 and 10 for the field of view, 10 and 100 for the frame limit, 1 and 10 for the volume, and 1 and 5 places of the list for the resolution. A new resolution holds when you leave the screen.
3. "Key bindings" shows the 18 actions with their keys, then "Default keys" and "Back". Accept an action and press a key or a mouse button. A key of another action is refused, and the screen says whose key it is: free that action first. Esc cancels, so Esc cannot be chosen. "Default keys" puts all 18 back.
4. Quality, from the pause screen: change it in a match. The picture gets or loses the shadows of the sun at once, and the log gets a second `quality=` line. No run of Claude ever did this (T39).
5. "FPS counter" shows a number at the top left, also in the menus. "Speed meter" shows the speed below the crosshair in a match.
6. Quit and start again: the values are still there. A value outside its range in `settings.toml` falls back to the default with a log line.

OWNER: Session 5, the benchmark on the Windows PC. Use the folder of session 1 and a Command Prompt in it.

1. `project341.exe --benchmark frames1.csv`, then the same with `frames2.csv` and `frames3.csv`.
2. A run takes 60 s. Do not resize, hide or minimize the window, and close no window: a run that ends early prints an `[error]` line and no report. No key and no mouse button reaches the game.
3. Each run prints 9 lines: `seed=1`, `ticks=7500`, `frames`, `size`, `quality=high`, `hash`, `frame_ms_p50`, `frame_ms_p99` and `frame_ms_max`.
4. Pass: `size=1920x1080`, and the median of the three `frame_ms_p99` is at or under 4.17. When the three values differ by more than 10 %, run 3 more and take the median of 6 (decision 638, a night choice). A window of another size does not measure the target of PLAN 1: the Mac gave `size=1920x991`.
5. A benchmark does not read the settings file. It runs with vsync off, no frame limit and quality high. A driver can still force vsync: `frames` under 15000 shows that.
6. When the value is above 4.17, run `project341.exe --benchmark frames-low.csv --quality low` and name both values.
7. Give Claude the 9 lines of each run. The Mac prints `hash=6565b69384055bd7` for this match. Keep the CSV files: they show which part of a frame is slow.

OWNER: Session 6, players stay easy to see everywhere. Play one match at quality high and one at quality low: change "Quality" in the settings, or start with `project341.exe --skill 3 --quality low` (on the Mac: `./build/release/project341 --skill 3 --quality low`). A start with a match flag such as `--skill` goes straight into the match, with no menu and no draft.

Look at players of both teams in each of these places:

- under the 14 lights: both spawn rooms, the four lobby corners, the four connectors and the zone room;
- in the sun: the lanes and the court;
- at high quality, in the shadow of a wall and at the edge of a shadow;
- behind a skill cloud or a skill area, and inside the zone.

After your death you watch a teammate, and the fire key shows the next one. So you see the far places without a fight.

OWNER: What to judge.

1. Both zips run: a player with the two `README.md` steps gets to the main menu on each system, with no tool and no command.
2. The benchmark: the value of session 5.
3. Players stay easy to see: is there a place where a player of one team is harder to see than one of the other? Is a player in a shadow or under a warm light still blue or orange? Does low quality show players worse than high?
4. The draft is clear: do you know whose turn it is, what a row does, what the bot captain did, and which character you will play?
5. The menus are clear: do you reach every screen with the keyboard only and with the mouse only? Is it clear how a number changes, and how a key is bound?

OWNER: Open points that this gate can decide.

- T39, OWNER line: approve the light list above. Closed on 2026-12-31: approved (decision 663).
- T40, OWNER line: the seed and the tick count of the benchmark. Closed on 2026-12-31: seed 1 and 7500 ticks are approved (decision 664).
- The decisions 617 to 622 and 624 to 628 (T39) and 630 to 645 (T40) were night choices. The owner accepted them on 2026-12-31 (decision 665). The proposed text for PLAN and the ADR stands at the end of each section of `docs/DECISIONS.md`.
- The console window on Windows: keep it, or hide it. To hide it is a change of behaviour and needs a ticket. The owner asked for that ticket on 2026-12-31: T45 (decision 668).
- The draft screen shows no turn of the bot captain and not the result of the coin. The owner keeps it (decision 666).
- The gates T25, T31, T33 and T35: closed by the owner on 2026-12-31 with the current values (decision 667).

OWNER: The values. All of them are compiled in or part of the map: name the variant, and Claude changes the number, builds and tells you to start the game again.

- the light list: the table `LIGHTS` in `tools/gen_arena01.py`, which writes `assets/maps/arena01.map`. A light needs its twin under a half turn of the map, so lights come in pairs, and 16 is the limit. A locked test of T39 checks both.
- the sun and the ambient light: the four constants in `src/render/lighting.h`. The bias of the shadow (decision 626): `kShadowSlopeBias` and `kShadowDepthBias` in `src/render/renderer.cpp`, `kShadowNormalOffset` in `assets/shaders/world.frag`.
- the quality levels: `renderPasses` in `src/render/lighting.cpp`, and the default `quality` in `src/app/settings.h`. A third level, or a level that changes more than the shadow pass, is a change of behaviour and needs a new ticket.
- the draft weights: `draftWeight` in the rows of `kCharacters` in `src/sim/character.cpp`.

On the Mac you try a new value with `./build/release/project341`. On the Windows PC a new value needs a new zip: after the commit, push a new tag such as `v0.1.0-rc3`, and the release job builds both zips.

When you name the final values, Claude writes them under "Final values" and into PLAN 7, 10 and 14, after `ctest --preset release` passes with them. A change of behaviour is not a `[tune]` change. It needs a new ticket and a change of PLAN by your answer.

## Results

Run on the development Mac on 2026-12-31, branch `T43-gate-release` at commit f6d1af2. The branch starts from `T42-release-build`, because the local `main` (2e3de6e) does not hold T42 yet.

- The dependencies T36, T37, T38, T39, T40, T41 and T42 have the status `done`.
- This gate changed no file under `src`, `tests`, `tools` or `assets`, so it has no `plan.md`.
- `git diff --stat v0.1.0-rc2 HEAD` lists `docs/DECISIONS.md`, `docs/adr/0001-architecture.md` and `docs/tickets/T42-release-build.md` only. So the zips of `v0.1.0-rc2` hold the code of this branch.
- `unzip -l` on the two zips in `build/t42-rel/`: the Windows zip holds `project341.exe`, `README.md`, `THIRD_PARTY.md` and `assets/`, 41 entries. The macOS zip holds `Project 341.app`, `README.md` and `THIRD_PARTY.md`, 49 entries. `xattr` prints `com.apple.provenance` for each zip and no `com.apple.quarantine`.
- `cmake --build --preset release` linked nothing new. `build/release/project341 --version` printed `Project 341 0.1.0`.
- `build/release/project341 --headless --seed 1 --ticks 7500` printed `hash=6565b69384055bd7` and `invalid=0`. It is the hash of the benchmark logs of T40, so the benchmark of this build plays the same match.
- The light table above is equal to the 14 `light` entities of `assets/maps/arena01.map` and to the table of T39. The four sun constants are those of `src/render/lighting.h`. No row of `kCharacters` sets `draftWeight`.
- `ctest --preset release -j 12` on this branch gave exit code 0: `LastTest.log` counts 1053 passed tests and 0 failed. `ctest --preset debug`, `format-check` and the `lint` build did not run in this session. T42 ran them on 2026-12-31 on the same code (1034 tests in debug), and this gate changed documents only.
- Claude did not open the window: the sandbox of Claude has no display. No item of the checklist was tried. What the text above says about screens, rows and keys comes from the code (`src/app/menu.cpp`, `src/app/options.cpp`, `src/app/benchmark.cpp`, `src/app/app.cpp`).
- Windows: Claude cannot see CI, because `gh` fails in the sandbox. T42 names the green run 52937499079 on commit 5fe87ca, and the one commit after it changes documents only. Claude did not verify the benchmark or the zip on Windows: they are sessions 1 and 5, and the owner's word on them is below.
- The OWNER CHECK: closed by the owner on 2026-12-31. The owner did the sessions and answered "everything works": both zips run, players stay easy to see, and the draft and the menus are clear. The benchmark on the owner's Windows PC: the owner reported a `frame_ms_p99` at or under 4.17 and kept no number, so this ticket holds no value of that PC. Claude saw none of these runs.
- The owner also approved the light list (decision 663, now in PLAN 7) and the benchmark seed 1 with 7500 ticks (decision 664, now in PLAN 11). The OWNER lines of T39 and T40 are closed. `docs/BUILDING.md` points to PLAN 7 for the list.
- Final values: the current ones (decision 662). PLAN 10 and 14 already hold the quality levels and the default draft weight, so only PLAN 7, 11 and 12 changed.
