# T51 Skinned characters

Status: todo
Depends on: T46, T49
Read: PLAN sections 6, 8, 10, 11, 14

## Do

The skeleton and the clips in `loadModel`. The pose function. The clip table, the states, the clip rate and the blend of section 10. `kMaxBones`, set from the rig that T46 measured. Skinning in the colour pass and in the shadow pass. The body models built by the export script, with the clips, the `team` material and the size of section 10. The hold pose and the spine. Every player has the first body model. `model` leaves `CharacterRow`, and the box code of the characters leaves `render`. The locked tests that read the box table change by the unlock steps.

Notes:

- The audit of T46 names the clip of each state and of the hold pose, and the bones of the rig. The owner may have changed it: read the results of T46.
- OpenGL 4.1 promises only 1024 uniform components in a vertex shader. That is 64 matrices of 4 × 4, or 85 of 4 × 3. When the rig has more bones than fit, the export script removes bones that the game does not need, the finger bones first.
- The pose function has no OpenGL call and reads no clock, so the tests run headless.
- The head part of the model follows `hitVolumes` of `sim` (ADR 10, rule 3). Do not copy the sizes of the boxes.
- Between this ticket and T52 all players look alike, apart from the team colour and the name tag.
- Locked tests that read the box table today: `model_test.cpp` and `looks.h` of T29, `table_test.cpp` of T32 and of T34. `/core:plan` names the full list under "Invalidates".

## Do not

Do not write code for one character, one clip or one body. A dead player has no clip: it is not drawn.

## Test scenarios

Folder: tests/acceptance/T51-skinned-characters/
Run: ctest --preset debug -L T51-skinned-characters

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] A fixture with two bones and one clip gives the pose at five times, also between two keys and after the end of the clip, which loops.
- [ ] [test] The skinned positions of the vertices of the fixture in that pose.
- [ ] [test] The state, as a table of speed, direction, ground and crouch, with the values on both sides of each limit.
- [ ] [test] The clip rate at the clip speed, below 0.5 and above 2.0.
- [ ] [test] The blend weights at 0, 0.05 and 0.1 seconds after a change of state.
- [ ] [test] The same run of ticks and the same `alpha` give the same pose twice.
- [ ] [test] Every body model has at most `kMaxBones` bones and at most 4 weights for a vertex, which add up to 1, and obeys the `team` share and the size rules, standing and crouched.
- [ ] [test] Every state and the hold pose have a clip in every body model.
- [ ] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [ ] [manual] A screenshot shows players of both teams as models, with their shadows at high quality.
  - Command: `build/debug/project341 --screenshot build/t51.png --size 1920x1080 --seed 1 --ticks 6300`. `plan.md` gives a seed and a tick with players of both teams in view.
  - Pass: the picture shows at least one player of each team as a model in its team colour, with a shadow on the floor and the name tag above the head.

## Results

_commands run, output summary, commit_
