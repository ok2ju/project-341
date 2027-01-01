# T57 Arms in the weapon view and the left hand

Status: todo
Depends on: T52
Read: PLAN sections 8, 10, 11

## Do

`arms.glb`, built by the export script from the first body model. The node `support` in the export row of each weapon that a second hand holds. The two-bone solve of the left arm in the pose function, for the body in the world and for the arms in the view. The arms in the weapon view: the hold pose, the right hand on `grip`, the team colour and the tint.

Notes:

- Owner answer: decision 779. Decision 786 replaces its "hold pose for each weapon kind" by the `support` node: a weapon kind is a rule of `sim` and says nothing about the shape of a gun.
- Decision 775: one hold pose serves 13 weapons, and the left hand misses a short gun. Decision 770: `hand_r` is the wrist.
- The locked tests of T50 read the vertices of the weapon model. The arms are another model, so those tests stay.
- The arms stay those of `body.glb` when T59 brings other bodies.

## Do not

Change the muzzle point, the place or the motion of the weapon model, or the tracers. No pose and no code for one weapon.

## Test scenarios

Folder: tests/acceptance/T57-arms-in-weapon-view-and-left-hand/
Run: ctest --preset debug -L T57-arms-in-weapon-view-and-left-hand

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] The two-bone solve, as a table: a target in reach puts the hand on it within 0.01 units, a target out of reach gives a straight arm that points at it, and both bones keep their length.
- [ ] [test] For every weapon with a `support` node, in the hold pose of the body, the bone of the left hand lies within 1 unit **[tune]** of the node; a weapon with no such node leaves the left arm as the hold pose has it.
- [ ] [test] `arms.glb` loads, and each of its bones is a bone of the first body model.
- [ ] [test] For every weapon, at 16:9 and at 4:3, no vertex of the arms is above the screen centre, and the cut end of each arm is outside the screen.
- [ ] [test] The same tick and the same `alpha` give the same pose of the arms twice.
- [ ] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [ ] [manual] A screenshot for the base weapon and for one weapon of each other weapon kind shows both arms, with the right hand on the grip.
  - Command: `build/debug/project341 --screenshot build/t57-<n>.png --size 1920x1080 --seed <n> --ticks <ticks>`. `plan.md` gives the seeds and the ticks.
  - Pass: the pictures show what the check names.
- [ ] [manual] A screenshot of a character with a short gun, seen by another player, shows the left hand on the gun.
  - Command: `build/debug/project341 --screenshot build/t57-<n>.png --size 1920x1080 --seed <n> --ticks <ticks>`. `plan.md` gives the seeds and the ticks.
  - Pass: the pictures show what the check names.

## Results

_commands run, output summary, commit_
