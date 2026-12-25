# T38 Menus and draft screen

Status: todo
Depends on: T36, T37
Read: PLAN sections 4, 10, 11, 15

## Do

the menu state model of section 10, main menu, team size and difficulty, the draft screen, pause, the app state of the match result screen, the settings screens, the start into the menu when no match flag is given.

## Test scenarios

Folder: tests/acceptance/T38-menus-and-draft-screen/
Run: `ctest --preset debug -L T38-menus-and-draft-screen`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] every screen can be reached and left with the keyboard only and with the mouse only, shown on the menu state model.
- [ ] [test] The draft screen offers only characters that are not banned or taken.
- [ ] [test] A setting changed through the menu state model is read back by a fresh load of the settings file.
- [ ] [test] Any match flag starts straight into the match; with no match flag the menu opens.
- [ ] [test] The smoke test of milestone 7: the result of the auto-draft starts a match on `arena01` with the default config.

## Results

_commands run, output summary, commit_
