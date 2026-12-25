# T16 Sound

Status: todo
Depends on: T02, T13
Read: PLAN sections 10

## Do

sound generator, playback, positional audio, volume control.

## Test scenarios

Folder: tests/acceptance/T16-sound/
Run: `ctest --preset debug -L T16-sound`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] every event type has a sound or a listed reason for none.
- [ ] [test] When the audio device fails to open, which the test injects, `audio` still takes events and plays nothing.

## Results

_commands run, output summary, commit_
