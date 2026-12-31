# T26 Characters and loadout

Status: done
Depends on: T25
Read: PLAN sections 8, 11, 14, 15

## Do

the character table with Bolt and Mast, their weapon rows, `MatchConfig.characters`, `--chars-a` and `--chars-b`, `autoDraft` with the small-roster rule, the signature weapon slot, weapon switch.

## Test scenarios

Folder: tests/acceptance/T26-characters-and-loadout/
Run: `ctest --preset debug -L T26-characters-and-loadout`

Tests commit: `dc0cda6`. The column "Today" is the result before the code. The column "Green at" is the step that the plan names. The plan, the notes and `night-test-review.md` are in `.scratch/T26-characters-and-loadout/`.

Status on 2026-12-29: the folder has the helper `loadout.h` and 12 test files with 32 cases. They are committed as `dc0cda6` and locked. `CLAUDE.md` step 3 declines a cut to ten. No fixture map is new: the match cases load `field.map` of the T22 folder. `tests/support/` did not change. The night review changed the cases of A2 and R2 in `switch_test.cpp`: see `night-test-review.md`.

Today, `cmake --build --preset debug --target T26-characters-and-loadout` and then the run command, twice with the same result: `T26-characters-and-loadout.build` fails, 1 failed out of 1. The only compiler error of each source file is `fatal error: 'sim/character.h' file not found`, and `plan.md` names that header. `format-check` is clean. `git status` shows the new folder and nothing else.

The tests use `shots.h` of T12 and `cues.h` of T16 with the changes of "Invalidates". The unlock step must make them before ship compiles this folder.

The "Today" column comes from a copy of the repo outside the repo, with the Interface of `plan.md`, empty bodies and the changes of "Invalidates". It was built in debug with AddressSanitizer, UBSan and `-Werror`. Two runs gave the same counts: 30 of 32 cases fail, 2 pass, no sanitizer report. With an empty roster most cases stop at the first line that needs Bolt or Mast (`loadout.h:55`, "the roster has no such character"). So this column does not show that the later assertions can fail. The broken variants below show that.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| load: a character with no row on an active slot is an error that names the slot and keeps the world (4 slots and 3 IDs) | R9 | fails: no Mast in the roster | step 2 |
| load: a character with no row on an inactive slot is accepted and stays out of the state (1v1 and solo) | R9 | fails: no Mast in the roster | step 2 |
| load: the default config and the neutral config have no character | R9 | guard once step 1 adds the field: passes, fails when the default of `characters` is 0 | step 1 |
| load: one character in all 10 slots is accepted (every character) | A4 | fails: `load_test.cpp:46` the roster is empty | step 2 |
| tables: each character has a unique code name and a weight and a signature weapon with a finite reserve | R10 | fails: the roster is empty | step 2 |
| spawn: each character has the base weapon in hand and both weapons full (every character on slot 0 and on slot 5) | A1 | fails: `spawn_test.cpp:22` the roster is empty | step 2 |
| signature weapon: a shot of the long rifle follows the row of the rifle | R5 | fails: no Mast in the roster | step 3 |
| signature weapon: currentSpread follows the row of the weapon in hand (Bolt and Mast and table: 4 hands and 4 stances) | R5 | fails: no Bolt in the roster | step 3 |
| signature weapon: the shots of the long rifle scatter over its own disc | R5 | fails: no Mast in the roster | step 3 |
| signature weapon: a reload moves shots from its finite reserve (Bolt and Mast and table: 5 rows) | R5 | fails: no Bolt in the roster | step 3 |
| spawn: after a switch the first shot is one of the signature weapon (Bolt and Mast on slot 0 and on slot 5) | A1 | fails: no Bolt in the roster | step 4 |
| switch: it takes kSwitchTicks ticks with no shot and then the new weapon fires (both directions and 4 requests during the switch) | A2, R1 | fails: no Mast in the roster | step 4 |
| switch: a request that names no other carried weapon does nothing (table: 9 rows) | R1 | fails: no Mast in the roster | step 4 |
| switch: a request for the old slot during a switch starts a full switch back (both directions) | R1 | fails: no Mast in the roster | step 4 |
| switch: it comes before the reload and the shot of its tick and a reload waits for its end (both directions and table: 3 rows) | R2, R5 | fails: no Mast in the roster | step 4 |
| switch: the refire timer of the last shot goes on (both directions) | R3 | fails: no Mast in the roster | step 4 |
| switch: an empty signature weapon stays in hand while fire is held (Bolt and Mast) | R4 | fails: no Bolt in the roster | step 4 |
| switch: Freeze ignores a request and RoundEnd accepts it and a dead player starts none | R6 | fails: no Mast in the roster | step 4 |
| switch: one event at its start holds the player and the new weapon and the origin (both directions on slot 0 and on slot 5) | R8 | fails: no Mast in the roster | step 4 |
| switch: it ends the reload with no progress and resets the recoil at its start (both directions) | A3 | fails: no Mast in the roster | step 4 |
| round start: slot 1 is in hand with full counts and the character stays with its slot (two round starts and the second one after the side swap) | R7 | fails: no Mast in the roster | step 4 |
| memory: switches and shots and reloads of both weapons allocate nothing and keep nothing outside the state (two runs and 5 copy points) | R15 | fails: no Mast in the roster | step 4 |
| auto-draft: each slot gets each character with the share of its weight (table: 6 rosters and 10000 seeds) | A5 | fails: `draft_test.cpp:26` the roster is empty | step 5 |
| auto-draft: equal seeds give equal drafts and different seeds do not | A5 | fails: `draft_test.cpp:26` the roster is empty | step 5 |
| auto-draft: teamSize fills that many picks of each team and no more (table: 1 to 5) | A5 | fails: `draft_test.cpp:26` the roster is empty | step 5 |
| flags: --chars-a and --chars-b give the characters of each team in slot order (table: 13 lines) | A4, R11 | fails: `CHECK( result.ok )` | step 6 |
| flags: a wrong list of characters is an error that names the flag (table: 26 lines) | A4, R11 | passes before step 6, because "unknown flag --chars-a" names the flag too. The variants below show that it can fail | step 6 |
| match: a team without a list has the picks of the auto-draft and a team with a list has the list (4 seeds and 4 kinds of command line) | R12 | fails: no Bolt in the roster | step 6 |
| match: a 5v5 match has 10 drafted characters and a solo match has one | R12 | fails: the picks are `kNone` | step 6 |
| match: the second match of a headless run has the draft of its own seed | R12 | fails: `REQUIRE( seed < lastSeed )` every draft is equal | step 6 |
| hud: the ammunition and the crosshair are those of the weapon in hand (table: 4 hands on 2 view slots) | R13 | fails: no Mast in the roster | step 6 |
| sound: a switch is plain for the view slot and positional at the event for another slot (table: 4 rows) | R14 | fails: no Mast in the roster | step 2 |

Not tested:

- R16: the other test programs, at plan step 9.
- M1, M2 and M3: commands in `plan.md`. No test here compares the two new weapon rows with PLAN 14.
- "The switch time is a literal and not kSwitchTicks": the tests read `kSwitchTicks`, so they cannot see a second literal 50 in the code. The review of the diff checks it.
- The key 2 in the window, the look of the HUD and the sound itself. The plan lists them under "Risks".
- Windows.

### Proof that the tests can pass and can fail

A reference implementation of the Interface was written outside the repo only for this proof. All 32 cases pass with it, two runs in debug with the sanitizers and two in release. The older tests ran on the same copy in debug, with the changes of "Invalidates": see "Older tests" below.

95 broken variants of it were compiled and run in debug. 94 failed a case at once. The one that passed gave both teams the same picks. The first auto-draft case now compares every pair of slots, and that variant fails too. After that change only the five variants of the draft that it can affect ran again. The variants cover the worry line, for example: 49 and 51 ticks, a held request that restarts the switch, the way back lost or instant, a shot or a reload during the switch, the recoil reset at the end, the refire timer reset at the start or at the end, the counts of slot 1 read twice, `kBaseWeapon` in each event, a request in Freeze, a dead player that switches, slot 2 or a running switch after the round start, a character that follows the side, an unknown ID on an active or an inactive slot, a failed load that changes the config or the state, the last row never picked, the weights ignored, one draft for every match, a trailing comma, and state outside `WorldState`.

In debug the whole program takes about 10 s. The case with 16 match starts takes about 5 s, and the headless case about 3 s.

After the night review: the 32 cases pass with the reference again, two runs in debug and two in release. The copy with empty bodies gives the same counts as before, 30 failed and 2 passed. Eight more broken variants were added. Six of them passed the tests before the review, and all 103 fail a case now. In the repo, the only compiler error is still the missing `sim/character.h`, in all 12 source files.

### Older tests

All older cases that the `debug` preset runs pass with the reference implementation and the changes of "Invalidates". So that list needs no other locked test in debug. The `slow` cases of T22, T23 and T44 did not finish and were stopped, and no older test ran in release: R16 runs both. The bots of the slow matches now start with drafted characters, but keep slot 1 in hand.

### What the tests fix beyond the words of plan.md

1. `pos` of `WeaponSwitch` is the origin after the move of its tick, as for a shot (ADR 8, step 3).
2. A fire key in the same tick as a refused request still shoots.
3. The error of `World::load` holds the slot as a whole number, for example "slot 5".
4. When `--chars-a` is given twice, the last one counts, as `options.h` says for every flag.
5. Two slots of a draft have the same character as often as two independent picks, within 2 points. "Each slot gets a weighted random character" of PLAN 15 is read as independent picks.
6. The shot of A1 is tested for Bolt and Mast only, not for every character. A later weapon kind, such as `Charge`, needs more than one tick of fire.

## Acceptance checks

- [x] [test] each character spawns with the base weapon and its signature weapon.
  - Command: `ctest --preset debug -L T26-characters-and-loadout`, the cases `spawn:` and `tables:`.
- [x] [test] A switch takes 50 ticks, and the weapon cannot fire during it.
  - Command: the same command, the cases `switch:`.
- [x] [test] A switch cancels a reload and loses the progress; a holstered weapon does not reload; recoil resets on a switch.
  - Command: the same command, the case `switch: it ends the reload with no progress and resets the recoil at its start`.
- [x] [test] Duplicate characters are accepted; an unknown code name is an error.
  - Command: the same command, the cases `load:` and `flags:`.
- [x] [test] The small-roster rule: the auto-draft gives every slot a weighted random character, and equal seeds give equal results.
  - Command: the same command, the cases `auto-draft:` and `match:`.

`plan.md` adds three `[manual]` checks:

- [x] M1: the rows of the scatter gun and the long rifle equal PLAN 14 for every column that `WeaponRow` has.
  - Command: `grep -A 16 'Bolt: scatter gun' docs/PLAN.md` beside `git diff main -- src/sim/weapon.cpp`.
- [x] M2: the program takes the two flags.
  - Command: `build/debug/project341 --headless --ticks 1250 --seed 1 --team-size 2 --chars-a Bolt,Bolt --chars-b Mast,Bolt`, and `build/debug/project341 --headless --ticks 1 --chars-a Nobody`.
- [x] M3: the bots play as before.
  - Command: `build/release/project341 --headless --ticks 75000 --seed 1`.

## Results

Run on the development Mac on 2026-12-29, in a night run, before the commit of the code. Windows not verified.

- The tests of the ticket: `ctest --preset debug -L T26-characters-and-loadout` runs 32 cases and the build check, and all pass. They pass in release too.
- All tests: `ctest --preset debug` gave `100% tests passed out of 573`, `ctest --preset release` gave `100% tests passed out of 582`. Both ran with `-j 7`, side by side. No build printed a compiler warning.
- `tests/draft_test.cpp` is new: a team size outside 0 to 5 does not make `autoDraft` write past the picks. The case crashes when the limit is removed.
- `format-check` and the `lint` build: exit 0.
- M1: a script compared the two rows with the table of PLAN 14: 36 values equal, none differs. `WeaponRow` has no `pelletCount`, `splashRadius`, `knockback`, `zoomFov`, `spreadZoomed`, `botRangeMin` and `botRangeMax` yet (decision 463).
- M2: the first command gave exit code 0 and `invalid=0`. The second gave exit code 1 and `[error] --chars-a needs code names of characters separated by commas, not "Nobody"`.
- M3: `matches=1 winners=b rounds_a=3 rounds_b=9 draws=0 kills_a=38 kills_b=51 stuck=5 invalid=0`, as before the change. The hash is now `f156691b3ae7da02`, because the state has new fields. `docs/BUILDING.md` has the new value.
- `git diff dc0cda6 -- tests/acceptance/T26-characters-and-loadout/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- Locked tests of older tickets that changed before the code: T08 (1057313), T12 (09f5a82) and T16 (4b950c8), decision 473.
- **Not verified:** the sound of the switch, the look of the HUD, and the keys 1 and 2 in a window. The night session has no display and no sound. T31 judges them.
- Until T27 the scatter gun fires one weak trace, and the long rifle has no zoom.
- The bots keep the base weapon in hand until T30.
- `python3 tools/gen_sounds.py` wrote one new file, `assets/sounds/weapon_switch.wav`. The other 14 files did not change.
- Decisions 462 to 475 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665).
- The code: `character` and `draft` in `src/sim` are new. Changed: `weapon`, `world`, `world_state.h`, `match_config.h` and `game_event.h` in `src/sim`, `options` and `match` in `src/app`, `sounds` in `src/audio`, `hud` in `src/ui`, and `tools/gen_sounds.py`.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
