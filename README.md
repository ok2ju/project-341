# Project 341

A fast first-person team shooter. You and four bots fight five bots in rounds on one map. Each
character has three skills and a signature weapon, and a draft before the match gives each team its
characters.

Project 341 is a temporary name.

## Start the game

The game is not signed, because code signing costs money. So Windows and macOS ask you before the
first start.

### Windows 10 or 11, 64-bit

1. Unzip the file `...-windows-x64.zip` into a folder.
2. Start `project341.exe`.
3. Windows shows "Windows protected your PC". Select "More info", then "Run anyway".

### macOS 26 or later, Apple Silicon

1. Unzip the file `...-macos-arm64.zip`.
2. Open `Project 341`. macOS says that it cannot check the app, and does not open it.
3. Open System Settings, then "Privacy & Security". Scroll down to "Security" and select
   "Open Anyway" beside the name of the game. Then open the game again.

The other way is one command in the Terminal, with the path of the app on your Mac:

```
xattr -dr com.apple.quarantine "/Applications/Project 341.app"
```

## Keys

You can change each key in the settings.

| Key | Action |
| --- | --- |
| W, A, S, D | Move |
| Space | Jump |
| Left Ctrl | Crouch |
| Left Shift | Walk |
| Left mouse button | Fire |
| Right mouse button | Zoom |
| R | Reload |
| 1, 2 | Base weapon, signature weapon |
| Q, E, F | Movement skill, Control skill, Protect skill |
| Tab | Scoreboard |
| Esc | Pause, or one screen back |
| Alt+Enter | Fullscreen on or off |

While you are dead, the fire key shows the next teammate and the jump key runs the round faster.

## Settings and log files

The game keeps its settings and two log files in one folder:

- Windows: `%APPDATA%\project-341\project-341`
- macOS: `~/Library/Application Support/project-341/project-341`

`project341.log` is the log of the last start. `project341.previous.log` is the log of the start
before it.

## When the game crashes

The game writes a `[crash]` block at the end of its log file. Please open an issue at
https://github.com/ok2ju/project-341/issues, say what you did before the crash, and attach both log
files. Run `project341 --version` in a terminal to see the version of your game.

## Licences

`THIRD_PARTY.md` lists the software, the font and the art sources that the game uses, with their licences.
