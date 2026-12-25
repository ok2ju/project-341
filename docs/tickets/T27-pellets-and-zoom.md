# T27 Pellets and zoom

Status: todo
Depends on: T26
Read: PLAN sections 8, 10, 14

## Do

several traces per shot, the zoom state, the zoomed field of view and mouse sensitivity in `app`.

## Test scenarios

Folder: tests/acceptance/T27-pellets-and-zoom/
Run: `ctest --preset debug -L T27-pellets-and-zoom`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] each pellet has its own offset and its own hit zone.
- [ ] [test] The four conditions for zoom; `spreadZoomed` replaces `spreadStill`; zoom drops after a shot and returns after the fire interval plus the zoom-in time.
- [ ] [test] Long rifle: one head hit kills, also through a shield of 50; one body hit does not; two body hits kill.

## Results

_commands run, output summary, commit_
