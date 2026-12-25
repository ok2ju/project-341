# T11 HUD

Status: todo
Depends on: T08, T06
Read: PLAN sections 10, 11

## Do

all HUD items, the scoreboard on Tab, and `--screenshot`.

PLAN lines outside section 12 that name T11, copied word for word:

- Section 10: **Font:** one OFL-licensed font, with its licence committed. T11 picks it and records it in `docs/DECISIONS.md`.
- Section 11: `--screenshot FILE --size WxH` | T11: draw one frame off-screen at that size, save a PNG, exit

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

Folder: tests/acceptance/T11-hud/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] a unit test proves that every HUD element stays on screen at 1280×720, 1920×1080, 2560×1440 and 3440×1440
  - Command: _todo_
- [ ] screenshots at those sizes are committed under `docs/tickets/T11/`
  - Command: _todo_

## Results

_commands run, output summary, commit_
