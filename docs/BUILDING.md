# Building

The game is C++20, built with CMake presets and Ninja. CMake downloads the dependencies with `git` the first time a build tree is configured, so that step needs a network connection. `docs/DECISIONS.md` lists the pinned versions.

Run every command from the repository root.

## Prerequisites

### macOS 26 or newer (Apple Silicon)

- Xcode Command Line Tools, for Apple Clang, `git` and Python 3: `xcode-select --install`
  - `tools/check_assets.py` needs Python 3.11 or newer, for `tomllib`. The Python 3.9 of the Command Line Tools is too old for it: `brew install python`. No build and no test runs this script.
- Homebrew packages: `brew install cmake ninja llvm@23`
  - CMake 3.26 or newer, and Ninja.
  - `llvm@23` gives `clang-format` and `clang-tidy`. Only the `format`, `format-check` and `lint` commands need it. The build looks for both tools in `/opt/homebrew/opt/llvm@23/bin` and nowhere else, so every machine uses the same LLVM major version.

### Windows 10/11 (x64)

- Visual Studio 2022, or its Build Tools, with the workload "Desktop development with C++". It brings MSVC, CMake and Ninja. Add the component "C++ AddressSanitizer": the `debug` preset uses it.
- Git for Windows and Python 3, both on `PATH`.
- Run every command from the "x64 Native Tools Command Prompt for VS 2022", so that `cl`, `cmake` and `ninja` are found.

### CI

`.github/workflows/ci.yml` runs on every pull request, on `main` and on every tag `v*`. It does not open the window.

| Job               | Runner         | Does                                                                                    |
| ----------------- | -------------- | --------------------------------------------------------------------------------------- |
| `windows-debug`   | `windows-2022` | configure, build, test                                                                  |
| `windows-release` | `windows-2022` | the same with the `slow` tests, then uploads the artifact `windows-release`             |
| `macos-debug`     | `macos-26`     | configure, build, test, then `format-check`, the art source check, the `lint` build and a line ending check |
| `macos-release`   | `macos-26`     | the same with the `slow` tests, then uploads the artifact `macos-release`               |
| `release`         | `ubuntu-24.04` | for a tag `v*` only, after the four jobs: publishes both zips. See "Release"            |

- The artifact `windows-release` downloads as a zip with `project341.exe`, `assets/`, the player `README.md` and `THIRD_PARTY.md`. The MSVC runtime is linked statically, so the zip needs no runtime DLL. The same files come from `cmake --install build/release --prefix <folder> --component game` on any machine.
- The artifact `macos-release` holds `macos-arm64.zip` with the app, signed ad hoc. The artifacts `windows-symbols` (the PDB) and `macos-symbols` (the dSYM) decode a crash log. See "Release".
- Each job keeps its dependency builds in a cache. A change to `third_party/`, `CMakeLists.txt` or `CMakePresets.json`, or a new runner image, starts a new cache, and that run builds the dependencies again.
- `macos-debug` installs `llvm@23` with Homebrew, the version of the development Mac.

## Configure, build and test

The same commands work on macOS and Windows.

```
cmake --preset debug        # configure; AddressSanitizer on, and UBSan on macOS
cmake --build --preset debug
ctest --preset debug        # every test except the labels slow and timing

cmake --preset release
cmake --build --preset release
ctest --preset release      # every test except the label timing
```

The tests of one ticket:

```
ctest --preset debug -L <ticket>
ctest --preset release -L <ticket>   # also, for a ticket with slow cases
```

- A build tree is `build/<preset>`.
- A build does not stop at the first error. When a test program does not compile, the other programs still build, and `ctest` reports the one failing test `<program>.build`.
- `ctest` fails when a filter such as `-L <ticket>` selects no test. The `timing` preset always selects `<program>.build`, so there exit 0 does not prove that a timing case ran: read the output of the case.
- A test case name is not empty and holds no `;`, `,`, `*`, `[`, `]` or `\`. The build of the test program fails on such a name.
- `tools/check_includes.py` runs as the tests `check_includes` and `check_includes_self_test`.

## Run

### macOS

```
./build/debug/project341
./build/release/project341
```

The log file is `~/Library/Application Support/project-341/project-341/project341.log`. The log of the start before is `project341.previous.log` beside it.

### Windows

```
build\debug\project341.exe
build\release\project341.exe
```

The log file is `%APPDATA%\project-341\project-341\project341.log`. The log of the start before is `project341.previous.log` beside it.

On both systems the build copies `assets/` next to the executable, into `build/<preset>/assets`.

The program opens in fullscreen and shows the main menu. "Menus" below describes the screens. With a match flag it starts a match on the map at once, with no menu and no draft screen. The match flags are `--map`, `--team-size`, `--bots`, `--skill`, `--skill-a`, `--skill-b`, `--chars-a`, `--chars-b`, `--rounds` and `--seed`. They count for that first match only: a match that starts from the menu has the map and the rounds of the defaults.

In a match the human is slot 0, and bots play every other slot at the difficulty of their team. PLAN 4 lists the default keys. Alt+Enter leaves fullscreen, and closing the window ends the program.

The settings are in `settings.toml`, in the folder of the log file. "Settings" below lists them. This table has the default keys:

| Key       | Does                                                                                       |
| --------- | ------------------------------------------------------------------------------------------ |
| F1        | Opens and closes the debug overlay: the frame time, the tick time, the switch of the speed meter, the switch of the navigation graph and the panel with the movement values. It also draws the box of each other player at its current position as lines, and, when its switch is on, each link of the navigation graph: a walk in green, a jump in blue, a drop in orange and a jump pad in pink. The open overlay releases the mouse |
| Tab       | Shows the scoreboard while it is held. The scoreboard hides the rest of the HUD            |
| Escape    | Pauses the match and opens the pause menu. The key of the action `pause` can change. In a menu, Escape always goes back |
| Alt+Enter | Switches between the window and fullscreen, for this run only. No setting changes this key |

The right mouse button zooms while it is held, or switches the zoom with `zoom_mode = "toggle"`, with the long rifle of Mast in hand. The other weapons have no zoom. The coil gun of Pike shoots when you release the fire button after a full charge: hold the button for about half a second. At rest the crosshair is then closed. While you run or jump, it stays partly open. The twelve characters are Bolt, Mast, Kite, Wren, Flint, Moss, Pike, Dune, Rook, Vale, Ember and Quill.

Q, E and F use the movement, the control and the protect skill of the character. The three icons at the bottom centre show them in this order, each with the seconds until the skill is ready.

While the human is dead, two keys of PLAN 4 do something else. The left mouse button moves the view to the next living teammate, and Space starts and ends the fast-forward: the match runs at four times the speed until the round ends.

On macOS the mouse movement has the pointer acceleration of the system, so a fast movement turns the view further than a slow one over the same distance. Before a play session, switch it off: System Settings > Mouse > Advanced > Pointer acceleration.

### Menus

Every screen is a list of rows. The keyboard and the mouse each reach and leave every screen alone.

| Input | Does |
| --- | --- |
| Up, Down | Move the selection to the next row that can be selected, with a wrap. A held key repeats |
| Return, Keypad Enter | Acts on the selected row |
| Escape | Goes back one screen. In the main menu it does nothing: use the row "Quit" |
| Left mouse button | Acts on the row under the pointer |

These keys are fixed. The key bindings change the keys of a match only.

- **Main menu**: "Play" opens the match setup, "Settings" the settings, "Quit" ends the program.
- **Match setup**: the team size and the bot difficulty, 1 to 5 each. A press adds 1, and 5 goes to 1. Both are saved as `team_size` and `difficulty`. Both teams have the one difficulty.
- **Draft** (PLAN 15): you are the captain of team A, and a bot is the captain of team B and acts at once. The note under the title says whether you ban or pick. A banned or taken character stays in the list in grey with the team that has it, and it cannot be selected. The bans and the picks of both teams stand left and right. After the last pick, choose the character of your team that you play. The match then starts. "Back" drops the draft.
- **Pause**: the pause key of a match. The world stands still. "Resume", "Settings" and "Leave the match", which goes to the main menu. The world shows behind the rows without the HUD.
- **Match result**: when a team has won, the scoreboard stays and the row "Main menu" stands below it. The world stands still.
- **Settings**: from the main menu and from pause. A switch changes with one press. A number opens a screen with two steps up and two steps down: 0.1 and 1 for the sensitivity, 1 and 10 for the field of view and the volume, 10 and 100 for the frame limit, 1 and 5 places in the list for the resolution. The frame limit also has "No limit". Each change is saved to `settings.toml` and works at once. The display changes when you leave the screen of the resolution.
- **Key bindings**: a press on an action waits for the next key or mouse button. A key that another action has is refused, and the screen names that action. Escape and "Cancel" keep the old key, so Escape can only come back to an action through "Default keys".

F1 opens the debug overlay on every screen but the one that waits for a key. When the overlay has one of the fixed keys of a menu, the menu takes its press first. The key then opens the overlay only in a match, and the left mouse button also with a click beside the rows. A sound that plays when a menu opens runs to its end, and no new one starts.

### Flags

The flags. A flag and its value are two arguments, as in `--team-size 3`. Only `--headless` has no value.

| Flag                       | Value                                                              |
| -------------------------- | ------------------------------------------------------------------ |
| `--map NAME`               | the map to load, not starting with `--`. Default `arena01`         |
| `--team-size N`            | 1 to 5. Default 5                                                  |
| `--bots 0`                 | solo: no bots and no rounds. No other value is allowed             |
| `--skill K`                | the difficulty of both teams, 1 to 5. Default 3                    |
| `--skill-a K`, `--skill-b K` | the difficulty of one team. Each wins over `--skill`, in any order |
| `--chars-a LIST`, `--chars-b LIST` | the characters of one team in slot order: code names separated by commas, as in `Bolt,Mast` or `Kite,Wren,Flint,Moss,Bolt`, one for each player of the team. A name must have the same upper and lower case letters as in the roster: `Bolt`, not `bolt`. Duplicates are allowed. With `--bots 0`, `--chars-a` takes one name and `--chars-b` is not allowed. Default: a random draft from the match seed |
| `--rounds N`               | the rounds a team needs to win, 1 or more. Default 7               |
| `--seed S`                 | the match seed, 0 to 2^64 - 1. Default: from the clock             |
| `--ticks N`                | runs N ticks, 0 or more, then exits with code 0. 125 ticks are 1 s. It is no match flag: alone it opens the menu. On a menu screen the ticks count the time that passes, and the world stands still |
| `--headless`               | no value. Runs matches with bots only, with no window and no sound, prints a report and exits. Needs `--ticks`. Not allowed with `--bots 0`, `--screenshot`, `--size` or `--benchmark` |
| `--quality LEVEL`          | `low` or `high`. High draws the shadows of the sun from a shadow map of 2048 texels. Low draws no shadow pass, and the sun lights every face that looks at it. The point lights and the ambient light are equal at both levels. The flag holds for the whole run, wins over the setting `quality` and is never saved. Default: the setting |
| `--screenshot FILE`        | draws one frame off-screen, saves it as a PNG file and exits. Needs `--size` |
| `--size WxH`               | the size of the screenshot in pixels, 1 to 8192 each, as in `1920x1080`. Needs `--screenshot` |
| `--version`                | no value. Prints the name and the version, as in `Project 341 0.1.0`, and exits with code 0. It opens no window and no log file |
| `--benchmark FILE`         | plays a match with a bot in every slot in the window, writes one CSV row for each frame to FILE and prints a report. Default: seed 1 and 7500 ticks. Not allowed with `--headless`, `--screenshot`, `--size` or `--bots 0` |

The values of the movement panel are never saved. Drag a value to change it, or double-click it to type a number and press Enter. The final values go into PLAN 6.

Every flag of the table changes what the program does. The log line `quality=low shadow=off` or `quality=high shadow=on` shows the quality that a run draws with: once at the start, and again after each change of the setting in a run with no `--quality`. The log line `match: map=... players=... seed=...` shows each match that the program started, also one from the menu. The log line `match: end` shows that a match in the window ended and the result screen opened. `--headless`, `--screenshot` and `--benchmark` never open the menu.

A screenshot run shows no window and does not read the settings file. It runs the ticks of `--ticks` first, by default none, with a human who does nothing. The folder of the file must exist. A file that cannot be saved writes an `[error]` line and gives exit code 1. This run shows the banner of the first round end:

```
./build/debug/project341 --screenshot hud.png --size 1920x1080 --seed 1 --ticks 6300
```

A headless run plays N ticks as fast as it can. When a match ends before that, the next one starts at once with the seed raised by 1. The report goes to stdout and the log goes to stderr:

```
./build/release/project341 --headless --ticks 75000 --seed 1
```

```
ticks=75000
hash=75e7fe66d95e5935
matches=1
winners=a
rounds_a=8
rounds_b=4
draws=0
kills_a=47
kills_b=29
stuck=2
invalid=0
tick_ms_p50=0.01
tick_ms_p99=0.37
tick_ms_max=0.94
```

- `hash` is the hash of the world after the last tick. The same build gives the same hash for the same flags. Another compiler can give another one.
- `matches` counts finished matches, and `winners` has one letter for each of them. The rounds, the draws, the kills and `stuck` also count the last match, which can still be running. `stuck` counts how often a bot got nowhere for 1 s.
- The three times are milliseconds for one tick: the bots think, then the world ticks.
- The exit code is 0 for a valid run. It is 1 for an invalid state: the run stops at that tick and still prints the report, with `invalid=1`. It is also 1 for a match that does not start: the run then writes one `[error]` line and no report. A report that cannot be written, for example on a full disk, also gives an `[error]` line and exit code 1. A headless run never shows a message box.

A benchmark run measures the frame time. It plays the bot match of seed 1 for 7500 ticks (60 s) in a window of 1920×1080, with vsync off and no frame limit, at the default quality. It does not read the settings file. The camera is on slot 0 and moves to the next living teammate when that bot dies. `--seed` and `--ticks` change the run, and `--quality` and the other match flags keep their meaning. No key and no mouse button reaches the game in a benchmark. Do not resize, hide or minimize the window during a run: the report names only the size of the last frame. A match that ends before the tick count, as with `--rounds 1` or a large `--ticks`, is not started again: the result screen then counts the other ticks as time, and its still frames are in the CSV file and in the report. A run that ends before its tick count, because the window closed, writes an `[error]` line and no report, leaves the file empty and gives exit code 1. The file is opened before the window: a file that does not open writes an `[error]` line and gives exit code 1. Use the release build, and close other programs first:

```
./build/release/project341 --benchmark frames.csv
```

```
seed=1
ticks=7500
frames=204977
size=1920x991
quality=high
hash=6565b69384055bd7
frame_ms_p50=0.274
frame_ms_p99=0.624
frame_ms_max=19.665
```

- `frames` counts the frames of the run, and the CSV file has one row for each. `size` is the size that the window draws in pixels. It is smaller than 1920×1080 on a smaller display, as in this run.
- `hash` is the hash of the world after the last tick. It is equal to the hash of `--headless --seed 1 --ticks 7500`. The two differ for flags with which the match ends before the tick count, because a headless run then starts the next match.
- `frame_ms_p50`, `frame_ms_p99` and `frame_ms_max` are milliseconds for one frame, from its start to the end of its buffer swap. Each is a nearest rank over all frames, the first one included: `frame_ms_p99` is the time that 99 % of the frames stay at or under.
- The CSV columns are `frame,ticks,frame_ms,tick_ms,ui_ms,world_ms,hud_ms,swap_ms`. `frame` counts from 0, and `ticks` is the number of ticks that ran in the frame. The five phase times are parts of `frame_ms`: the ticks with the bots, Dear ImGui, the world, the HUD, and the buffer swap. The swap also holds the time that the program waits for the graphics card.

A wrong command line writes one `[error]` line that names the flag and exits with code 1. It opens no window and no message box. A failed start, such as a machine with no OpenGL 4.1 or a map that does not load, also shows a message box, except in a headless run.

A debug build logs each OpenGL error as a line that contains `GL error`. These runs check the drawing. Each one ends with exit code 0 and logs no such line. The first three have a match flag and show the world. The last one shows the main menu and logs no `match:` line.

```
./build/debug/project341 --seed 1 --ticks 1250
./build/debug/project341 --map boost01 --bots 0 --ticks 250
./build/debug/project341 --bots 0 --ticks 250
./build/debug/project341 --ticks 250
```

## Settings

The game reads `settings.toml` when it starts. When there is no file, it writes one with the defaults. The settings screens of the menu change every setting and save the file after each change ("Menus" above). You can also edit it with a text editor while the game is closed.

- macOS: `~/Library/Application Support/project-341/project-341/settings.toml`
- Windows: `%APPDATA%\project-341\project-341\settings.toml`

| Name | Values | Default |
| --- | --- | --- |
| `sensitivity` | 0.1 to 20 | `3.0` |
| `horizontal_fov` | 80 to 130, in degrees at 16:9 | `100.0` |
| `zoom_mode` | `"hold"`, `"toggle"` | `"hold"` |
| `frame_limit` | 30 to 1000, or 0 for no limit | `250` |
| `vsync` | `true`, `false` | `false` |
| `fullscreen` | `true`, `false` | `true` |
| `resolution` | `"desktop"`, or the size of a mode of the main display, as `"1920x1080"` | `"desktop"` |
| `quality` | `"low"`, `"high"`: without or with the shadows of the sun. `--quality` wins over it for one run | `"high"` |
| `master_volume` | 0 to 100 | `80` |
| `speed_meter`, `fps` | `true`, `false` | `false` |
| `team_size`, `difficulty` | 1 to 5, for a match from the menu. The match setup changes them. A match with a match flag uses `--team-size` and `--skill` and their defaults | `5`, `3` |

The table `[keys]` gives each action one key or mouse button:

| Name | Default | Name | Default |
| --- | --- | --- | --- |
| `move_forward` | `"W"` | `weapon_base` | `"1"` |
| `move_back` | `"S"` | `weapon_signature` | `"2"` |
| `move_left` | `"A"` | `skill_movement` | `"Q"` |
| `move_right` | `"D"` | `skill_control` | `"E"` |
| `jump` | `"Space"` | `skill_protect` | `"F"` |
| `crouch` | `"Left Ctrl"` | `scoreboard` | `"Tab"` |
| `walk` | `"Left Shift"` | `pause` | `"Escape"` |
| `fire` | `"Left mouse"` | `debug_overlay` | `"F1"` |
| `reload` | `"R"` | `zoom` | `"Right mouse"` |

- A key has the name of its SDL scancode, such as `"G"`, `"Left Ctrl"` or `"Keypad Enter"`. SDL gives five keys another name on each system: `"Left Option"`, `"Right Option"`, `"Left Command"`, `"Right Command"` and `"Application"` on macOS are `"Left Alt"`, `"Right Alt"`, `"Left Windows"`, `"Right Windows"` and `"Menu"` on Windows. Use the names of the system that the game runs on. The mouse buttons are `"Left mouse"`, `"Right mouse"`, `"Middle mouse"`, `"Mouse 4"` and `"Mouse 5"`. Upper and lower case make no difference.
- With `fullscreen = false`, the window has the size of `resolution`. With `"desktop"` it is 1280 x 720.
- A wrong value gives the default of that setting and one `[warn]` line in the log with its name. A file that is not valid TOML gives the default of every setting and one `[warn]` line. The game does not change the file until a settings screen changes a setting. It then writes all settings as it uses them. A file that cannot be written gives one `[warn]` line.
- Two actions with one key: each of them that is not on its default key goes back to it, with a `[warn]` line. Two actions can swap their keys.
- A headless run and a screenshot run do not read the file.

## Maps

`assets/maps/arena01.map` and `assets/maps/arena01.rules.toml` are the output of a script that holds the tables of PLAN 7. Do not edit the two files by hand: change PLAN and the script, then run it.

```
python3 tools/gen_arena01.py             # writes both files to assets/maps
python3 tools/gen_arena01.py <folder>    # writes them to another folder, to compare
```

The table `LIGHTS` of the script holds the `light` entities of `arena01`: a name, the origin, the colour from 0 to 255 and the radius of each. PLAN 7 holds the same list. A map has at most 16 lights. Each light of `arena01` stands in open space inside the map, and the list maps onto itself under a half turn of the map, so both teams get the same light.

The script checks its tables first and ends with an `AssertionError` when a rule does not hold. `assets/maps/boost01.map` and the shared fixture maps in `tests/support/maps/` have no script and are edited as they are. All maps are TrenchBroom maps in the Valve 220 format.

## Sounds

The WAV files in `assets/sounds` are the output of a script and are committed. Do not edit them by hand: change the script, then run it. It needs only the standard library of Python 3 (last run with 3.14.8).

```
python3 tools/gen_sounds.py             # writes the 20 files to assets/sounds
python3 tools/gen_sounds.py <folder>    # writes them to another folder, to compare
```

A run in the window logs `audio: device open`, or `audio: no sound device, sound is off` on a machine with no sound device, where the game runs in silence. The line `audio: the sound device does not open: <cause>` before it gives the cause. A device that stops during the game logs `audio: the sound device stopped, sound is off`. At the end it logs `audio: started <n> sounds`. With an open device, a sound file that is missing or broken stops the start. A screenshot run opens no sound device.

## Icon

`assets/icons/icon.ico` and `assets/icons/icon.icns` are the output of a script and are committed. Do not edit them by hand: change the script, then run it. It needs only the standard library of Python 3.

```
python3 tools/gen_icon.py             # writes both files to assets/icons
python3 tools/gen_icon.py <folder>    # writes them to another folder, to compare
```

`icon.ico` goes into the Windows executable, and `icon.icns` into the macOS app. The release zips do not hold the folder `assets/icons`.

## Art

The files in `assets/models` are the output of a Blender script and are committed. Do not edit them by hand: change the row in `tools/blender/models.toml`, then run the script. Blender is a tool of the development Mac only. No build, no test and no CI job needs it. The version is Blender 5.3.1, at `/Applications/Blender.app`.

The downloaded packs live in `art/`, which is not committed. `THIRD_PARTY.md` has the page of each pack, and no download needs an account. Put the four zips into `art/` and unpack each one into its own folder. The rows name their source files by these folders. A pack is not trusted: run no file of it, and do not open its `.blend` files.

```
unzip -q 'art/Universal Base Characters[Standard].zip' -d art/base-characters
unzip -q 'art/Universal Animation Library[Standard].zip' -d art/animation-library
unzip -q 'art/Sci-Fi Essentials Kit[Standard].zip' -d art/essentials-kit
unzip -q art/Modular*Guns*.zip -d art/guns
```

`tools/blender/export_glb.py` builds one model from one row, and reads a model file back:

```
blender() { /Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-exit-code 1 --python tools/blender/export_glb.py -- "$@"; }
blender weapon_base                               # writes assets/models/weapon_base.glb
blender --list <file>                             # prints the nodes, triangles, materials, bones, clips and size
blender --check assets/models/weapon_base.glb     # the same, and fails on a fault
```

`--check` fails when the file has more than 20,000 triangles or more than 65 bones. It also fails when a file `weapon_*` has no node `muzzle` or `grip`, and when a file `attach_*` holds an image.

`loadModel` in `src/render/model_file.cpp` reads a model file. It refuses a file with a message that names the path and the reason:

- the file is missing, cut off or no glTF 2, or it needs an extension;
- its data or an image are in another file, an image is no PNG or JPEG, or a base colour texture has no image;
- no node has a mesh, or the nodes together draw more than `kMaxModelTriangles` triangles or 1,000,000 vertices;
- a mesh is not made of triangles, has no normals, or has a normal of length zero;
- the positions, normals, texture coordinates or indices of a mesh are in a sparse accessor;
- a position, a texture coordinate, a base colour or a roughness is no finite number;
- a node with a name or a mesh has a scale of zero, or a matrix with a perspective.

It also refuses a file with a broken skeleton or clip:

- the file has more than one skin or more than `kMaxBones` bones, or a mesh does not use the skin;
- a bone has a matrix in place of a place, a turn and a scale, or its rest place is flat, or a node between two bones is no bone;
- the bind matrices are fewer than the bones, one of them is no finite number, or the last row of one is not 0 0 0 1;
- the bone numbers of a mesh are no whole numbers of 8 or 16 bits;
- a vertex has no weights or more than 4, a weight below 0 or on a bone that does not exist, or weights whose sum is more than 0.01 away from 1;
- a track of a clip is cubic or sparse, its times do not grow from 0, or it has not one value for each time;
- a value of a track is no finite number, or a turn has the length 0;
- a track moves something other than the place, the turn or the scale of a bone, or all clips together have more than 1,000,000 keys.

A mesh needs no texture coordinates. A mesh that no node uses is left out, and so are the clips of a file with no skin. All nodes are read, whatever their scene.

To add or change a weapon model:

1. Change its row in `tools/blender/models.toml`. The nodes `muzzle` and `grip` are required. The muzzle is the centre of the front end of the barrel, because every weapon ends at the point where the tracers start.
2. Run the script for the row, then `--check`.
3. Set the file and the scale of the view in `src/render/looks.cpp`. The table there has one row for each weapon, in the order of the weapon table.
4. Give the file its row in `assets/sources.toml`.
5. Run `ctest --preset debug -L T50-weapon-view-models`. It fails when a gun leaves the lower right of the screen or comes too near to the eye.

The start of the game stops with a message that names the file when `loadModel` refuses a weapon model, or when the model has no node `muzzle` or `grip`.

All players have one body model, `assets/models/body.glb`. To change it:

1. Change the row `body` in `tools/blender/models.toml`. It has four keys more than a weapon: `turn`, `offset`, `colors` and `clips`. `tools/blender/body_clips.py` builds the clips and lists the keys of a clip. The model must look along +X with its floor at -24, because its origin is the origin of a player.
2. Keep the bone names of the rig and the materials `team` and `accent`. The game needs `spine_01` to `spine_03`, `clavicle_*`, `upperarm_*` and `hand_r`, and the attachments also need `pelvis` and `thigh_*`. The script also needs `neck_01`, `lowerarm_*`, `hand_l`, `calf_*` and `foot_*`. The tests also need `Head` and `ball_*`. Each `*` is `l` and `r`.
3. Run `blender body`, then `blender --check assets/models/body.glb`. Change the row of the file in `assets/sources.toml` when its source is another file.
4. The table in `src/render/body.cpp` names the clip of each state and the speed that a moving clip was made for. Change a speed there when the clip changes.
5. Run `ctest --preset debug -L T51-skinned-characters`. It fails when the body leaves the hit boxes, when the head is not on the head box, when a foot slides in a run clip, or when a clip does not loop. No test holds the speed of `crouch_move`, whose feet slide (decision 749).

The start of the game stops with a message that names the file when `loadModel` refuses the body model, or when the model has no clip of a state, no clip `hold`, or no bone that the pose or the weapon in hand needs. The vertex shaders `model.vert` and `shadow_model.vert` repeat the number `kMaxBones`, and so does `MAX_BONES` in `tools/blender/export_glb.py`.

Each character has a row of data in `kCharacterLooks` in `src/render/looks.cpp`, in the order of the character table: its body file, its accent colour and up to `kMaxAttachments` attachments. The accent colour is in sRGB. It colours the material `accent` of the body and of the attachments. To change a look:

1. Change the row. `place` is where the centre of the attachment goes, in units and in the axes of the body in its T-pose: +X in front, +Y to the left, +Z up, the floor at -24. `turn` is in degrees around X, then Y, then Z. The attachment then follows its bone.
2. For a new attachment model, add a row `attach_<part>` to `tools/blender/models.toml`, with `scale = 31.0` and `nodes = {}`. Name the material that takes the accent colour `accent`. Give a part with images the key `colors`: each material then gets one flat colour, and no image goes into the file. Give a part with one open side the key `cap`, with the name of a material: a flat face then closes that side. The game draws no back faces, so an open side looks like a hole.
3. Run the script for the row, then `--check`, and give the file its row in `assets/sources.toml`.
4. Run `ctest --preset debug -L T52-character-looks-and-weapon-in-hand`. It fails when an attachment leaves the grown hit boxes, enters the head box or floats more than 3 units away from the body. It also holds the part, the bone and the side of each attachment, and the colour within 0.15, so a swap of a part needs a change of that test.

The renderer draws every player with the first file of `bodyFiles()` in `src/render/body.cpp`. It does not read the body file of a look row (decision 772). The start of the game stops with a message that names the file when `loadModel` refuses an attachment, and with a message that names the bone when the body does not have the bone of a row.

The weapon in the hand of a player is the model of the weapon view. Its node `grip` lies on the bone `hand_r`, and it has no row and no scale of its own.

A texture set in `assets/textures/<set>/` is three images of one surface of ambientcg.com, copied and renamed but not changed. The folder has the name of the set on that site. Download the "1K-PNG" zip from `https://ambientcg.com/a/<set>` into `art/ambientcg/`, unpack it into its own folder there, then copy the three images:

```
unzip -q art/ambientcg/<set>_1K-PNG.zip -d art/ambientcg/<set>
mkdir -p assets/textures/<set>
cp art/ambientcg/<set>/<set>_1K-PNG_Color.png assets/textures/<set>/albedo.png
cp art/ambientcg/<set>/<set>_1K-PNG_NormalGL.png assets/textures/<set>/normal.png    # not NormalDX: green must be up
cp art/ambientcg/<set>/<set>_1K-PNG_Roughness.png assets/textures/<set>/roughness.png
```

The table in `src/render/material.cpp` names the set of each material. An image that is missing or broken stops the start of the game with a message that names the file.

The six images in `assets/sky` are the output of a Blender script and are committed. Do not edit them by hand. They come from one sky image of polyhaven.com, "Cape Recife Beach" in 4K as HDR. Download `https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/4k/cape_recife_beach_4k.hdr` into `art/polyhaven/cape_recife_beach/`, then run the script. The md5 of the file is `cbd690496229ecb28671e0fc100b653c`.

```
/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-exit-code 1 --python tools/blender/build_sky.py
```

The script turns the sky until its sun has the azimuth of `kSunDirection` in `src/render/lighting.h`. Run it again after a change of `kSunDirection`. It fails when the sun of the sky is more than 10 degrees away, because it never tilts the horizon: then the sky needs another source image. Each file has the name of the world axis that it looks along. A side image looks turned or upside down in an image viewer, and that is right: it has the row order of an OpenGL cube map. An image that is missing, broken or not 1024 × 1024 stops the start of the game.

Every file under `assets/textures`, `assets/models` and `assets/sky` needs a row in `assets/sources.toml`: its pack with the address, the file inside the pack, the licence and the day of the download. The macOS CI job checks the rows:

```
python3 tools/check_assets.py                # fails on a file with no row, a row with no file, another licence or another source
python3 tools/check_assets.py --self-test    # builds each fault in a temporary folder and finds it
```

## Release

The version is one line of the root `CMakeLists.txt`: `project(project-341 VERSION 0.1.0 ...)`. The window title, the first log line and `--version` show it.

To publish a version:

1. Set the version in `CMakeLists.txt` and merge it into `main`.
2. Tag that commit `v<version>` and push the tag: `git tag v0.1.0 && git push origin v0.1.0`. A trial tag has a suffix, as in `v0.1.0-rc1`, and gives a prerelease.
3. The workflow runs the four build jobs for the tag. Then the job `release` checks the tag with `python3 tools/check_tag.py <tag>` and creates the GitHub Release with `<repository>-<tag>-windows-x64.zip` and `<repository>-<tag>-macos-arm64.zip`.

The macOS zip holds `Project 341.app`. The target is no app bundle in the build tree: the install component `app` builds the app folder, and CI signs it ad hoc. The game is not notarized and the Windows executable is not signed. The player `README.md` at the repository root tells a player how to open both, and it is in both zips with `THIRD_PARTY.md`.

```
cmake --install build/release --prefix build/app --component app
codesign --force --sign - build/app/*.app
```

### Crash logs

A crash appends a `[crash]` block to the log file and ends the game with exit code 3. The block gives the version, the system, the crash code, the load address `base` and the stack addresses. After a signal on macOS and after a Windows exception or processor fault, the first address is the instruction that crashed. The next addresses are frames of the crash handler itself (`crash`, `onSignal` and a frame of the system), and the callers follow them. To read the stack, get the symbols of that build: the artifact `macos-symbols` or `windows-symbols` of the workflow run of the tag. GitHub keeps an artifact for 90 days.

```
# macOS: every address of the stack line, with the base of the base line
atos -o game.dSYM/Contents/Resources/DWARF/project341 -l <base> <address> <address> ...
```

On Windows, an address minus `base` is the offset in `project341.exe`. Load the executable of the zip and `project341.pdb` in a debugger, or run `llvm-symbolizer --obj=project341.exe --relative-address <offset>` with the PDB beside the executable.

`ctest --preset debug -R crash_log` runs the crash handler in a child program: once with a raised signal and once with `std::terminate`. It also runs once with a real memory fault, where the first stack address must lie in the function that crashed; on Windows only in a build without the sanitizer, so in `release`. On macOS it also runs once with a compiler trap and once with a fault while nobody reads stderr. On Windows it also runs once with an unhandled exception.

## Format, lint and timing (macOS only)

```
cmake --build --preset debug --target format         # rewrite files with clang-format
cmake --build --preset debug --target format-check   # fail on any formatting difference
cmake --preset lint && cmake --build --preset lint   # clang-tidy, every warning is an error
```

The timing checks run in release on the development Mac. The `timing` preset uses the tree `build/release`.

```
cmake --preset timing
cmake --build --preset timing
ctest --preset timing                # the timing tests, and the build check of each test program
```

## Night runs

`tools/night.py` works through tickets without the owner. It runs on macOS only and needs the `claude` command. "Night run" in `CLAUDE.md` has the rules.

```
python3 tools/night.py --check        # test the setup: all checks, a window run, and the test skill in a headless session
python3 tools/night.py T22 T23 T24    # start on main with a clean tree, power connected, lid open, Open Island closed
python3 tools/night.py T22:T08,T21    # T22 may also change the locked tests of T08 and T21
python3 tools/night.py --no-stops T22 T23    # no open question, locked test, gate or blocked ticket stops the night
python3 tools/night.py --self-test
```

The final checks run in `sandbox-exec` with no network, and they write only to `build/` and the temporary folders. When a check needs a new download, run `cmake --preset debug`, `release` and `lint` once by hand.
