# T37 Settings

Status: todo
Depends on: T35
Read: PLAN sections 4, 10

## Do

the TOML settings file, every setting of section 10, key bindings.

## Test scenarios

Folder: tests/acceptance/T37-settings/
Run: `ctest --preset debug -L T37-settings`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] settings written and read back are equal.
- [ ] [test] Each value outside its range falls back to its default with a log message; a corrupt file loads the defaults.
- [ ] [test] Every action of section 4 can be bound, and one key cannot hold two actions.

## Results

_commands run, output summary, commit_
