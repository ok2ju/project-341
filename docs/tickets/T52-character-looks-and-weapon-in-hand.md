# T52 Character looks and the weapon in hand

Status: todo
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

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] Every character row has a look row; its body and its attachments load, and every bone that it names is in the body.
- [ ] [test] No two look rows are equal.
- [ ] [test] In the idle clip and in the crouch clip, every attachment of every character obeys the size rules of section 10.
- [ ] [test] For the fixture skeleton in two poses, the `grip` node of the weapon in hand lies on the bone of the right hand.
- [ ] [test] A player with no character has the first body and no attachment.
- [ ] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [ ] [manual] Screenshots that together show all 12 characters show 12 looks.
  - Command: `build/debug/project341 --screenshot build/t52-<n>.png --size 1920x1080 --seed <n> --ticks 6300`. `plan.md` gives the seeds.
  - Pass: every character is in at least one picture, holds its weapon, and differs from every other character by more than the name tag.

## Results

_commands run, output summary, commit_
