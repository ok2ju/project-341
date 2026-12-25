# T15 HUD

Status: todo
Depends on: T11, T14
Read: PLAN sections 8, 10, 11

## Do

2D quads and text in `render`, the font, the HUD items that exist so far, the round-end banner, the content of the match-end scoreboard, `--screenshot`.

## Test scenarios

Folder: tests/acceptance/T15-hud/
Run: `ctest --preset debug -L T15-hud`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] every HUD element stays on screen at 1280×720, 1920×1080, 2560×1440 and 3440×1440.
- [ ] [test] The crosshair gap follows the formula of section 8.
- [ ] [manual] Screenshots at those sizes are committed under `docs/tickets/T15-hud/`.
  - Command: four runs of `build/debug/project341 --screenshot FILE --size WxH`, then `sips -g pixelWidth -g pixelHeight` on each file.
  - Pass: four tracked files under `docs/tickets/T15-hud/`, each of the right size.

## Results

_commands run, output summary, commit_
