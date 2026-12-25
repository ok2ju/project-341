# T26 Characters and loadout

Status: todo
Depends on: T25
Read: PLAN sections 8, 11, 14, 15

## Do

the character table with Bolt and Mast, their weapon rows, `MatchConfig.characters`, `--chars-a` and `--chars-b`, `autoDraft` with the small-roster rule, the signature weapon slot, weapon switch.

## Test scenarios

Folder: tests/acceptance/T26-characters-and-loadout/
Run: `ctest --preset debug -L T26-characters-and-loadout`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] each character spawns with the base weapon and its signature weapon.
- [ ] [test] A switch takes 50 ticks, and the weapon cannot fire during it.
- [ ] [test] A switch cancels a reload and loses the progress; a holstered weapon does not reload; recoil resets on a switch.
- [ ] [test] Duplicate characters are accepted; an unknown code name is an error.
- [ ] [test] The small-roster rule: the auto-draft gives every slot a weighted random character, and equal seeds give equal results.

## Results

_commands run, output summary, commit_
