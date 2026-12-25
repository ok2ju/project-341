# T29 Skill and character visuals

Status: todo
Depends on: T15, T28
Read: PLAN sections 10, 14

## Do

character models from the data table, name tags, the four effect kinds, cooldown icons, the shield on the HUD, sounds per effect kind and weapon kind, the weapon view of the signature weapons.

## Test scenarios

Folder: tests/acceptance/T29-skill-and-character-visuals/
Run: `ctest --preset debug -L T29-skill-and-character-visuals`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] the head part of every character model equals the head box.
- [ ] [test] Every skill row maps to an effect kind, a colour and a sound.
- [ ] [test] The new HUD elements stay on screen at the four sizes of T15.
- [ ] [manual] `project341 --ticks 1250` in a debug build exits with code 0 and logs no `GL error` line.
  - Command: `build/debug/project341 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

## Results

_commands run, output summary, commit_
