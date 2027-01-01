# T52 Character looks and the weapon in hand

Status: done
Depends on: T50, T51
Read: PLAN sections 10, 14

## Do

The look row of each of the 12 characters: body, accent colour and attachments. The attachment models, from the packs or made in Blender from their parts. The `accent` material. The weapon in hand.

Notes:

- The audit of T46 names the body and the attachments of each character. The owner may have changed it: read the results of T46.
- The free part of the character pack has base bodies and no outfits. So a character differs from the others by its body, its accent colour and its attachments: a helmet, a visor, a pack on the back, a plate on a shoulder.
- An attachment made in Blender is our own work from CC0 parts. Its row in `assets/sources.toml` names the parts.
- A player with no character (`kNone`) has the first body and no attachment.

## Test scenarios

Folder: tests/acceptance/T52-character-looks-and-weapon-in-hand/
Run: ctest --preset debug -L T52-character-looks-and-weapon-in-hand

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| look rows: every character has one whose body and attachments load and whose bones are in the body | A1 | does not compile: `no member named 'Attachment' in namespace 'p341'` | step 3 |
| look rows: no two characters have the same row, parts or accent colour (every pair) | A2, worry | same | step 3 |
| look rows: each character has the accent colour and the parts that the owner accepted, on their bones and sides | owner answer 1, worry | same | step 3 |
| look rows: an ID gives its own row, and a player with no character has the first body and no attachment | A5, worry | same | step 3 |
| attachment size: inside the grown hit boxes and outside the head box, in the clips at rest | A3, worry | same | step 3 |
| attachment size: with the arms of the hold pose, none is inside the head box | R5, worry | same | step 3 |
| attachment size: every attachment stays close to the body | worry | same | step 3 |
| attachment place: the centre goes to the place, and the model turns by X, then Y, then Z (8 rows) | R1, worry | same | step 3 |
| loadCharacterModels: each file once, and the parts of each character with their bones and places | R2 | same | step 3 |
| loadCharacterModels: one missing or broken file, or one missing bone, refuses all | R2, worry | same | step 3 |
| attachment models: no image of any kind in the file, no skeleton, and every character has `accent` on a part | R6 | same | step 3 |
| weapon in hand: the grip lies on the bone of the hand and the weapon turns with it (fixture skeleton) | A4, worry | same | step 3 |
| weapon in hand: every gun is in the right hand and points where the player looks (8 states, 3 pitches) | R4, worry | same | step 3 |
| loadBody: a body with no right hand is refused with the bone and the path | R7, worry | same | step 3 |
| look colour: `accent` in linear light, any other material as the body, with and without a tint | R3, worry | same | step 3 |

"Today" is the state before the code. The criteria and the steps are those of the plan of this ticket.

Not tested: the renderer itself (that it draws the parts and the weapon of the right player, in both passes), a part that is upside down or turned around its long axis, a part in front of the face, and the size of the parts in the run, air and crouch-move states. The pictures of the results cover the draw and the look of the parts.

## Acceptance checks

- [x] [test] Every character row has a look row; its body and its attachments load, and every bone that it names is in the body.
- [x] [test] No two look rows are equal.
- [x] [test] In the idle clip and in the crouch clip, every attachment of every character obeys the size rules of section 10.
- [x] [test] For the fixture skeleton in two poses, the `grip` node of the weapon in hand lies on the bone of the right hand.
- [x] [test] A player with no character has the first body and no attachment.
- [x] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [x] [manual] Screenshots that together show all 12 characters show 12 looks.
  - Command: `build/debug/project341 --size 1920x1080 --seed 11 --ticks 491` four times (decision 773), with
    - `--screenshot build/t52-1.png --chars-a Flint,Quill,Bolt,Mast,Kite`: shows Bolt, Mast and Kite
    - `--screenshot build/t52-2.png --chars-a Dune,Kite,Wren,Flint,Moss`: shows Wren, Flint and Moss
    - `--screenshot build/t52-3.png --chars-a Ember,Moss,Pike,Dune,Rook`: shows Pike, Dune and Rook
    - `--screenshot build/t52-4.png --chars-a Mast,Rook,Vale,Ember,Quill`: shows Vale, Ember and Quill
  - Pass: every character is in at least one picture, holds its weapon, and differs from every other character by more than the name tag.

## Results

Run on the development Mac on 2027-01-01, in a night run, before the commit. Windows not verified. CI not verified.

- Tests of the ticket: `ctest --preset debug -L T52-character-looks-and-weapon-in-hand`: all 16 tests pass (15 cases and the build test).
- All tests: `ctest --preset debug`: all 1126 pass. `ctest --preset release`: all 1145 pass. `format-check` and the `lint` build exit with 0. No compiler warning.
- The locked tests: `git diff 2c1d356 -- tests/acceptance/T52-character-looks-and-weapon-in-hand/` printed nothing. No folder of an older ticket changed.
- Both quality levels: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and `--quality high`, run by `tools/night.py` on request: exit code 0 twice, `ticks=1250`, and no line with `GL error`.
- The four pictures, run the same way: exit code 0 each time and no `GL error`. Each of the 12 characters is in one of them, with its own attachments and accent colour. All are of team A, running, with the base weapon in the right hand. Bolt, Wren, Pike and Vale are seen from the side, and the other eight from behind. Of the gun of Kite, Moss, Rook and Quill only the front end shows, because the body covers the rest.
- The line-up pictures `build/t52-line-1.png` to `build/t52-line-6.png` show both teams from the front, from behind and crouched, with the signature weapons too. They came from temporary code in `runScreenshot`, which is gone: `git diff main -- src/app` prints nothing. Every character has its weapon in the right hand there. The joints of Ember are black and those of Mast are white on both team colours. No part has a hole.
- **Not met, a criterion of the plan:** the plan asked for the weapon "in both hands". The left hand does not touch a short gun, because one hold pose serves all 13 weapons (decision 775). PLAN 10 and the checks of this ticket ask for the right hand only.
- **For the eye of the owner at T54:** the parts on a shoulder show a gap to the body of up to 2.0 units in the clip `idle` and up to 2.2 units crouched, running or in the air. It is visible in the pictures, most of all on Kite, Rook and Quill (decision 776).
- The shadow: the shadow pass draws the attachments and not the weapon in hand, read in `Renderer::drawShadowMap`.
- The model files: all 24 attachments, `body` and `weapon_base` exported again gave the same checksums, and `--check` passed for each. `python3 tools/check_assets.py`: `check_assets: 53 files, 53 rows, no problem`.
- The start logs `attachment models: count=24 triangles=28131`.
- The decisions 761 and 762 are owner answers. The decisions 763 to 777 are night choices, owner review pending. 763, 766, 771 and 774 propose text for PLAN 10 or the ADR.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
