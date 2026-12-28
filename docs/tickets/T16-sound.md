# T16 Sound

Status: done
Depends on: T02, T13
Read: PLAN sections 10

## Do

sound generator, playback, positional audio, volume control.

## Test scenarios

Folder: tests/acceptance/T16-sound/
Run: `ctest --preset debug -L T16-sound`

Tests commit: `4ae3782`. The column "Today" is the result with only the interface declared, before the code.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| table: every event type has a sound or a listed reason for none (table: the 10 event types) | A1 | fails: `table_test.cpp:24` the table has no row | step 3 |
| cue: each event gives the cue of its row (table: 39 rows) | R1 | fails: `cues.h:138` no cue, 26 of 39 rows. The 13 rows with no cue pass as guards | step 3 |
| fire: each weapon kind has a fire sound of its own (table: the 5 kinds) | R2 | fails: `fire_test.cpp:35` the wrong sound, 5 of 5 kinds, then `:38` | step 3 |
| fire: a WeaponFire plays the sound of the kind of its weapon row and a param outside the table plays nothing | R2 | fails: `cues.h:138` no cue, 2 of 2 events of the base weapon. The params outside the table pass as guards | step 3 |
| fire: one shot of the world gives one fire cue at the eye of the shooter | R2 | fails: `fire_test.cpp:85` no cue | step 3 |
| wav: the sound table has one row per sound in the order of the enum and no file twice | R3 | fails: `wav_test.cpp:21` the table has no row | step 2 |
| wav: every sound file is mono 16-bit 48 kHz PCM and holds 1 sample to 2 seconds | R3 | fails: `wav_test.cpp:43` the table has no row | step 2 |
| volume: the gain is the percent over 100 limited to 0 to 100 (table: 7 values) | R4 | fails: `volume_test.cpp:25` 7 of 7 values | step 3 |
| volume: the master volume of the audio keeps a value from 0 to 100 with and without a device (table: 2 devices and 5 steps) | R4 | fails: `volume_test.cpp:51` the volume before `init`, then `:54` | step 4 |
| device: with no open device the audio takes events and starts no sound (table: before init and Fail) | A2 | fails: `device_test.cpp:39` the events give no cue | step 4 |
| device: with the null device the audio starts one sound per cue | A2 | fails: `device_test.cpp:76` the events give no cue | step 4 |
| device: a sound file that does not load fails the start but only with an open device | R5 | fails: `device_test.cpp:103` the table has no row | step 4 |

Not tested: the `[manual]` checks, `AudioDevice::Default`, the side and the distance of a sound, the loudness, a full voice pool, and a device that stops during the game (decision 329): a test has no way to stop it. The owner judges the sound at T17 and T25.

## Acceptance checks

- [x] [test] every event type has a sound or a listed reason for none.
- [x] [test] When the audio device fails to open, which the test injects, `audio` still takes events and plays nothing.
  - Command of both `[test]` checks: `ctest --preset debug -L T16-sound`.
- [x] [manual] The committed sounds are the output of the generator.
  - Command: `rm -rf "$TMPDIR/t16-sounds" && python3 tools/gen_sounds.py "$TMPDIR/t16-sounds" && diff -r "$TMPDIR/t16-sounds" assets/sounds && echo same; git add assets/sounds; git ls-files assets/sounds | wc -l`
  - Pass: `same`, then `14`.
- [x] [manual] The game runs with sound and with no OpenGL error.
  - Command: `build/debug/project341 --ticks 1250 > .scratch/T16-sound/run.log 2>&1; echo "exit=$?"; grep -c "GL error" .scratch/T16-sound/run.log; grep "audio:" .scratch/T16-sound/run.log`
  - Pass: `exit=0`, then `0`, then `[info] audio: device open` and `[info] audio: started <n> sounds` with `n` of 1 or more.

## Results

Run on the development Mac on 2026-12-28, before the commit of the code. Windows: CI run on pull request #32, see below.

- Tests of the ticket: `ctest --preset debug -L T16-sound` gave `100% tests passed out of 13`: 12 test cases and the build of the program.
- All tests: `ctest --preset debug` gave `100% tests passed out of 316`, `ctest --preset release` gave `100% tests passed out of 321`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- `git diff 4ae3782 -- tests/acceptance/T16-sound/` printed nothing. The tests were first committed as 83aec39. Six test names held commas, so the program did not build, and the owner changed the names (decision 327).
- The generator check printed `same` and `14`.
- The run of the game, by the owner on the development Mac on the final code, because the sandbox of Claude has no display: `exit=0`, `0` lines with `GL error`, `[info] audio: device open` and `[info] audio: started 16 sounds`.
- Outside the repository, with temporary programs: `Audio` with `AudioDevice::Default` in the sandbox, which has no sound device, gave a good start with no open device and 0 started sounds. With the null device, 40 events in one tick started 32 sounds, the size of the pool, and 40 more after 0.6 s started 32 again. The calls of `Audio` on a miniaudio engine with no device gave a sound on the right a level 5 times higher in the right channel, the mirror of that on the left, half the level at volume 50, and silence at volume 0.
- After review round 1: decisions 329 and 330. The tests, `format-check`, `lint` and the generator check above ran again after these changes, with the same results. The owner ran the game again. A temporary program stopped the null device: 40 events then started 0 sounds, and 32 after the device started again. The loss of a real device was not tested.
- After review round 2: decision 329 changed, and `audio` logs one warning when the device stops. The tests, `format-check`, `lint` and the generator check ran again, with the same results. The temporary program showed one warning per stop. The owner ran the game again.
- Windows CI: the run of pull request #32 on commit 59b7e0a is green, `windows-debug` and `windows-release` (https://github.com/ok2ju/project-341/actions/runs/52314814786). It builds the program and runs the tests, with the null device of miniaudio. It does not start the game, so a real sound device and the loss of one are not verified on Windows.
- Commit: 59b7e0a on branch `T16-sound`, after the tests commit 4ae3782. Merged to `main` as 243982f (#32).
