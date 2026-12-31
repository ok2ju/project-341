# T29 Skill and character visuals

Status: done
Depends on: T15, T28
Read: PLAN sections 10, 14

## Do

character models from the data table, name tags, the four effect kinds, cooldown icons, the shield on the HUD, sounds per effect kind and weapon kind, the weapon view of the signature weapons.

## Test scenarios

Folder: tests/acceptance/T29-skill-and-character-visuals/
Run: `ctest --preset debug -L T29-skill-and-character-visuals`

Tests commit: `0690ae5`. The column "Today" is the result before the code.

Today the program does not compile. The one error of each of its 8 source files is the missing header `sim/model_box.h`, which `plan.md` names. Two builds gave the same errors. The column "Today" gives the first failed line with the interface declared, empty bodies and empty new columns (plan step 1): 29 cases fail and 3 pass there. The 3 that pass are guards.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| model: the head part of every character is the head box (table: each character in 2 stances with 4 yaws at rest and running) | A1 | passes as a guard. Fails when the head part turns with the yaw or shrinks for a character | always |
| silhouette: the boxes of every character stay inside the body box and outside the head box at every yaw and no two characters look the same | R1 | fails: `CHECK( row.model.size() >= 1U )` | step 2 |
| details: they are the boxes of the row and turn with the yaw and stay inside the body box (table: each character in 2 stances with 4 yaws) | R2 | fails: `REQUIRE( model.detailCount >= 1 )` | step 3 |
| details: they turn with the torso of a running player (table: each character in 2 stances) | R2 | fails: `REQUIRE( rest.detailCount >= 1 )` | step 3 |
| details: a player with no character has none and a character changes none of the four parts (table: each character in 2 stances at rest and running) | R2 | passes as a guard. Fails when a character changes its head part | always |
| colour: with no effect a character has the exact colour of its team (table: each character and no character in both teams) | R3 | passes as a guard. Fails with a `kTintShare` of 0.6 and with details that have no shade | always |
| colour: a running effect of the kind Tint mixes the colour of its skill into every part and detail and no other kind does (table: each skill in 3 fields in both teams) | R3 | fails: `REQUIRE( skills::guard().row().effectKind == EffectKind::Tint )` | step 3 |
| colour: with several effects the first running tint counts (table: 8 rows) | R3 | fails: `CHECK_NEAR` of `playerColor` and the tinted colour | step 3 |
| weapon view: every weapon lies at the lower right behind the near plane and ends where the base weapon ends and no two look the same (table: each weapon at 2 window sizes) | R4 | fails: `CHECK( row.viewBoxes.size() >= 1U )` | step 2 |
| weapon view: it shows the weapon in hand and during a switch the old one (table: each character with 2 weapon slots) | R4 | fails: "the row has no box" | step 3 |
| weapon view: a tint of the view slot mixes into its colour (table: each skill) | R4, night choice 14 | fails: `REQUIRE( plain.count >= 1 )` | step 3 |
| skill rows: every skill has an effect kind and a colour of its own and a sound (table: each skill) | A2 | fails: `CHECK( row.colour != glm::vec3(0.0f) )` | step 5 |
| effect sounds: the four kinds have four sounds of their own (table: 4 kinds) | A2, R12 | fails: `CHECK( effectSound(EffectKind::Burst) == SoundId::EffectBurst )` | step 5 |
| cue: a skill plays the sound of its kind plain for its user and at the user for anyone else (table: each skill with 2 users and 2 view slots) | R12 | fails: no cue | step 5 |
| effects: a SkillUse gives the particles of its kind in the colour of its skill (table: each skill) | R5 | fails: `CHECK( kinds.size() == 4U )` | step 4 |
| effects: a burst flies to all sides and with a target point toward it on average (table: each burst skill in 6 directions) | R5 | fails: `CHECK( bursts > 0 )` | step 4 |
| effects: skill particles leave the pool after kSkillParticleTicks | R5 | fails: `REQUIRE( all > 0 )` | step 4 |
| use: each skill shows the effect of its kind and nothing of another kind (table: 6 skills) | R6 | fails: no area volume | step 4 |
| use: an area volume and a tint last exactly durationTicks (table: Slow field and Guard and Float) | R3, R7 | fails: 625 wrong ticks | step 4 |
| area volumes: each active area of an area skill gives its place and radius and colour in order (table: no area and 7 places and a full array) | R7 | fails: no volume | step 4 |
| memory: tickEffects and areaVolumes and playerModels allocate nothing with skill events | R13 | fails: `CHECK( volumes == 3 * kMaxAreas )` | step 4 |
| skill layout: every element stays on screen at the four sizes and the shield and the icons cover nothing (table: 6 states of each character) | A3 | fails: `CHECK( shownElements(layout) == row.shown )` | step 6 |
| names: every element shows the code name of the character of its player | R8 | fails: `CHECK( Player 1 == Bolt )` | step 6 |
| shield: it shows the points of the view slot above 0 (table: 4 values and 3 hidden states) | R10 | fails: no text | step 6 |
| cooldowns: each icon shows the seconds of its own skill rounded up in the colour of the skill (table: each character with 3 categories and 5 waits) | R11 | fails: `REQUIRE( quads.size() >= 6U )` | step 6 |
| cooldowns: the three categories have three glyphs and every character has the same ones and the icons are at the bottom centre | R11, night choice 9 | fails: `REQUIRE( quads.size() >= 6U )` | step 6 |
| cooldowns: they are those of the player in view and hidden without a use for them (table: a watched player and 6 hidden states) | R11 | fails: `REQUIRE( quads.size() >= 6U )` | step 6 |
| name tag: an enemy in the open has its name over its head in the colour of its team (table: 8 rows at 4 sizes) | R9 | fails: `REQUIRE( quads.size() == 1U )` | step 6 |
| name tag: a wall hides it exactly when it hides the middle of the head box (table: 9 rows) | R9 | fails: no tag with no wall | step 6 |
| name tag: only living enemies in the view have one and only with a map and a team view (table: 7 rows) | R9 | fails: `REQUIRE( tags(seen, &map) == "Mast" )` | step 6 |
| name tag: at an edge of the view it is whole or not there (table: 4 edges at 4 sizes) | R9 | fails: `CHECK( tagAt(edge.shownInside) == "Mast" )` | step 6 |
| name tag: five enemies have five tags in slot order after the markers of the teammates | R9 | fails: no tag | step 6 |

Reading order: `looks.h`, `model_test.cpp`, `weapon_view_test.cpp`, `effect_test.cpp`, `sound_test.cpp`, `hud_test.cpp`, `name_tag_test.cpp`, `hud_layout_test.cpp`, `memory_test.cpp`.

Not tested:

- R14: the other test programs, at plan step 8. See "Older tests".
- M1 to M5: commands in `plan.md`. No test here compares the effect kinds with PLAN 14. That is M2. Three cases need Guard and Float to be `Tint`, Slow field to be `AreaVolume` and Mend not to be `Tint`.
- What is drawn: the size of a skill particle, the sphere of an area volume, the look and the sound itself. M5 and the owner at T31.
- A view slot that is dead with nobody to watch has no row for name tags, because `plan.md` gives no rule for it.
- Windows.

Before the program compiles, the unlock step must change `visuals.h` of T14, `huds.h` of T15 and `cues.h` of T16 as "Invalidates" of `plan.md` says, because `looks.h` and `sound_test.cpp` include them.

### Proof that the tests can pass and can fail

A reference implementation of the Interface was written in a temporary folder outside the repo, only for this proof, and then deleted. Nothing under `src/` of the repo changed. All 32 cases pass with it, in debug with the sanitizers and in release.

74 broken variants of the reference were compiled and run in debug. Each one fails at least one case, and none of them only failed to build. They cover every part of the worry line: a head part or a detail away from its place, tags through walls, no effect, no sound, a wrong colour, the cooldowns and the names of the wrong player, and elements off the screen or over another one.

The tests read the [tune] values: all 32 cases also pass with other values of `kSkillParticleTicks`, `kSkillBurstParticles`, `kSkillBeamParticles`, `kTintShare`, `kDetailShade`, `kShieldCap` and `kMarkerRise`, and with other cooldowns, durations, a radius and amounts in the skill rows.

With empty columns "weapon view: it shows the weapon in hand" passed at first, because an empty view equals an empty row. An empty row is now an error.

### Changes of the night review

The review changed `model_test.cpp` and `name_tag_test.cpp`. The number of cases is still 32. `night-test-review.md` gives the reasons.

- The details are checked on a model between two states, and the four parts in both stances.
- The name tag has the top and the bottom edge, and a row in which the camera is not at its player.

The numbers above come from the tests before the review. The first reference no longer existed, so the review wrote a second one outside the repo. All 32 cases pass with it in debug with the sanitizers and in release. Five new broken variants of it, one for each change and two for the edges, each fail exactly the case that was changed for it. The 74 earlier variants were not run again.

The entries of the column "Today" for the changed cases come from reading the code, not from a new run with empty bodies.

### Older tests

`ctest --preset debug` with the reference: 100% of 687 tests passed, those of T29 included. The copy had only the changes of T14, T15 and T16 that "Invalidates" of `plan.md` names. The release preset ran the program of T29 only. R14 runs both presets with the real code.

## Acceptance checks

- [x] [test] the head part of every character model equals the head box.
  - Command: `ctest --preset debug -L T29-skill-and-character-visuals`, the case `model: the head part of every character is the head box`.
- [x] [test] Every skill row maps to an effect kind, a colour and a sound.
  - Command: the same command, the cases `skill rows:` and `effect sounds:`.
- [x] [test] The new HUD elements stay on screen at the four sizes of T15.
  - Command: the same command, the case `skill layout:`.
- [ ] [manual] `project341 --ticks 1250` in a debug build exits with code 0 and logs no `GL error` line. Run by `tools/night.py`.
  - Command: `build/debug/project341 --seed 1 --ticks 1250`.
  - Pass: exit code 0, and no log line contains `GL error`.

`plan.md` adds four `[manual]` checks:

- [x] M2: the effect kinds equal PLAN 14.
  - Command: `grep -nE '^\| (Dash|Slow field|Guard|Float|Shove|Mend) ' docs/PLAN.md` beside the table in `src/sim/skill.cpp`.
  - Pass: no kind differs.
- [x] M3: the simulation did not change.
  - Command: `build/release/project341 --headless --ticks 75000 --seed 1`.
  - Pass: every line except the three times is as before the ticket, `hash=9d5cec7373dc54ae` included.
- [x] M4: the generator gives the committed sound files, and the 15 old ones did not change.
  - Command: `python3 tools/gen_sounds.py "$TMPDIR/sounds" && diff -r "$TMPDIR/sounds" assets/sounds` and `git status --short assets/sounds`.
  - Pass: no difference, and only four new files.
- [x] M5: the skill effects draw with no OpenGL error.
  - Command: `build/debug/project341 --screenshot build/t29-bolt.png --size 1920x1080 --seed 1 --ticks 500 --chars-a Bolt,Mast,Bolt,Mast,Bolt`, and the same with `build/t29-mast.png` and `Mast,Bolt,Mast,Bolt,Mast`. Both ran with a trial change that held the three skill buttons on the last 20 ticks. The finished code does not have it, so the same commands now show no skill effect.
  - Pass: exit code 0, no `GL error`, and the pictures show the sphere, the tinted weapon, the shield and the three icons.

## Results

Run on the development Mac on 2026-12-29, in a night run, before the commit of the code. Windows not verified.

- The tests of the ticket: `100% tests passed out of 33`, which is 32 cases and the build check.
- All tests: `ctest --preset debug` gave `100% tests passed out of 687`, `ctest --preset release` gave `100% tests passed out of 696`.
- `format-check` and the `lint` build: exit 0. No compiler warning.
- M2: no kind differs.
- M3: `hash=9d5cec7373dc54ae matches=1 winners=b rounds_a=3 rounds_b=9 draws=0 kills_a=38 kills_b=51 stuck=5 invalid=0`, as before the change.
- M4: no difference, and only four new files.
- M5: five pictures, each with exit code 0 and no `GL error`. They show the sphere of Slow field, the weapon with the tint of Guard and of Float, the shield, the three icons with their seconds, the beam of Mend, the details of Bolt and Mast, and the names of the teammates. After them only the shoulder pads of Bolt changed, see below.
- The run of the open `[manual]` check gave exit code 0 and no `GL error` in the build with the trial change. `tools/night.py` runs it again on the finished code.
- `git diff 0690ae5 -- tests/acceptance/T29-skill-and-character-visuals/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- Locked tests of older tickets: T14 (commit 31c9720), T15 (commit 87632ca) and T16 (commit ea9c0ba) changed in the step "unlock", before the code. Decision 523 has the reason. The code step changed none.
- The code review found that the shoulder pads of Bolt had the front and back planes of the torso, so they flickered as stripes. The pads are now 0.4 units deeper on both sides. After this fix the two presets, `format-check`, `lint` and M3 ran again with the results above. A new run of the first M5 command on the finished code gave exit code 0 and no `GL error`, and the pads in `build/t29-bolt.png` have one colour and no stripes.
- **Not seen in a picture of the game** (three more pictures, at ticks 2200, 2800 and 3200, show no enemy): the particles of a burst, the tag of an enemy, and the views of the scatter gun and the long rifle. The tests cover their data. A drawing of the weapon boxes outside the game, with the field of view of the game, showed three different shapes.
- **Not verified:** how the looks and the sounds work in play. Nobody listened to the four new sounds. The bots use no skill before T30. T31 judges them.
- **Open for the owner:** the beam of Mend starts at the user, so for 0.4 seconds it is a wide bar at the bottom centre of the view of the user. The names of two teammates that stand close together touch each other.
- Decisions 508 to 525 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665).
- The code: `src/sim/model_box.h` and four files in `assets/sounds` are new. Changed: `character`, `skill` and `weapon` in `src/sim`, `models`, `effects` and `renderer` in `src/render`, `hud` in `src/ui`, `sounds` in `src/audio`, `src/app/app.cpp`, `src/CMakeLists.txt`, `tools/gen_sounds.py` and `docs/BUILDING.md`.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
