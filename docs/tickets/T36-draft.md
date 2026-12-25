# T36 Draft

Status: todo
Depends on: T35
Read: PLAN sections 11, 14, 15

## Do

the draft functions `draftStart`, `draftTurn`, `draftBotChoice`, `draftApply` and `draftCharacters`, the bot captain, the full draft inside `autoDraft`.

## Test scenarios

Folder: tests/acceptance/T36-draft/
Run: `ctest --preset debug -L T36-draft`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] the order of turns for `teamSize` 1 to 5.
- [ ] [test] A banned or taken character is an error.
- [ ] [test] Over 10,000 seeded bot choices, each character's share follows its weight, ±2 percentage points.
- [ ] [test] Equal seeds give equal drafts.
- [ ] [test] A finished draft gives the character of each slot in the order of section 15, with the human's chosen character in slot 0.
- [ ] [test] With the full roster, the auto-draft bans and never gives one character twice.

## Results

_commands run, output summary, commit_
