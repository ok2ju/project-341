# T13 Spread, recoil and reload

Status: todo
Depends on: T12
Read: PLAN sections 8

## Do

spread, recoil, magazine, reserve, reload.

## Test scenarios

Folder: tests/acceptance/T13-spread-recoil-and-reload/
Run: `ctest --preset debug -L T13-spread-recoil-and-reload`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] the spread formula as one table: speeds 0, 80, 200, 320 and 500, airborne, crouched.
- [ ] [test] 10,000 seeded offsets lie inside the disc, and their mean radius is two thirds of the disc radius, ±2 %.
- [ ] [test] Recoil adds, stops at `recoilMax`, recovers and resets.
- [ ] [test] The simulation never writes view angles.
- [ ] [test] Every rule under "Ammo and reload" that needs one weapon.
- [ ] [test] The smoke test of milestone 3: one scripted round on `arena01` with the default config runs from the freeze to a round result.
- [ ] [test] Two equal runs give equal hashes.

## Results

_commands run, output summary, commit_
