# T51 Skinned characters

Status: done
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

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| pose: two bones with one clip are in the right place on a key, between two keys and after the end | A1, worry | does not compile: `'render/body.h' file not found` | step 3 |
| pose: the vertices follow their bones, also with half of the weight on each | A2, worry | same | step 3 |
| loadModel: a skeleton and a clip on three axes are turned to Z-up | R1, worry | same | step 3 |
| loadModel: a broken skeleton or clip is refused (22 faults) | R2, worry | same | step 3 |
| body colour: the team material has the team colour times its brightness | R13, worry | same | step 2 |
| body state: the angle to the view picks the direction of a run | A3, worry | same | step 5 |
| body state: the speed limit, the ground, the crouch and the end of the match decide | A3, R5 | same | step 5 |
| clip rate: it is the speed divided by the speed of the clip | A4 | same | step 5 |
| blend: the share grows evenly and turns go the shorter way | A5 | same | step 5 |
| motion: the same ticks and the same alpha give the same bones twice | A6 | same | step 5 |
| motion: each tick starts with the pose that the last one ended with | R4, worry | same | step 5 |
| motion: a change of state blends evenly and then the old pose has no part | A5, R4, worry | same | step 5 |
| motion: a player that is new or alive again starts with no blend | R5 | same | step 5 |
| motion: a clip plays as fast as the player runs and a team is not in step | R6 | same | step 5 |
| motion: a foot on the floor moves against the velocity | R7, worry | same | step 5 |
| body file: at most kMaxBones bones, and the weights add up to 1 | A7 | same | step 5 |
| body file: the team material covers its share | A8 | same | step 5 |
| body file: the body is inside the hit boxes and its head is on the head box | A9, worry | same | step 5 |
| body file: every state and the hold pose have a clip of their own | A10 | same | step 5 |
| body file: the run to the back is the run to the front in reverse | R8 | same | step 5 |
| body file: the end of each clip meets its start | worry | same | step 5 |
| body file: the body stands upright, looks along +X, is not mirrored, and no limb is torn off | worry | same | step 5 |
| loadBody: every body model loads, and a file with something missing is refused | R3, worry | same | step 5 |
| hold: a standing player holds a gun in front of the chest | R9, worry | same | step 5 |
| hold: both hands follow the pitch in every state | R10, worry | same | step 5 |
| hold: the spine turns by kSpineShare of the pitch and the legs stay | R11 | same | step 5 |
| hold: the centre of the head stays inside the head box in every state | R12, worry | same | step 5 |
| memory: no heap memory for ten players | R14 | same | step 5 |

"Today" is the state before the code. The criteria and the steps are those of the plan of this ticket.

`tests/model_file_test.cpp` and `tests/body_test.cpp` hold more rules of the loader and the frame before the first tick. Not tested: a sparse track, a track that moves `weights`, the draw itself (shaders, shadow, own bones for each player), the base colour of `team` in the file, a crouched player in the air, and the sliding feet of `crouch_move`. The pictures and the window runs of the results cover the draw and the colour.

## Acceptance checks

- [x] [test] A fixture with two bones and one clip gives the pose at five times, also between two keys and after the end of the clip, which loops.
- [x] [test] The skinned positions of the vertices of the fixture in that pose.
- [x] [test] The state, as a table of speed, direction, ground and crouch, with the values on both sides of each limit.
- [x] [test] The clip rate at the clip speed, below 0.5 and above 2.0.
- [x] [test] The blend weights at 0, 0.05 and 0.1 seconds after a change of state.
- [x] [test] The same run of ticks and the same `alpha` give the same pose twice.
- [x] [test] Every body model has at most `kMaxBones` bones and at most 4 weights for a vertex, which add up to 1, and obeys the `team` share and the size rules, standing and crouched.
- [x] [test] Every state and the hold pose have a clip in every body model.
- [x] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [x] [manual] A screenshot shows players of both teams as models, with their shadows at high quality.
  - Command: `build/release/project341 --screenshot build/t51-44.png --size 1920x1080 --seed 44 --ticks 5279`, with the view of slot 9. No flag gives the view of another slot: see "The pictures" in the results.
  - Pass: the picture shows at least one player of each team as a model in its team colour, with a shadow on the floor and the name tag above the head.

## Results

Run on the development Mac on 2027-01-01, in a night run, before the commit. Windows not verified. CI not verified.

- Tests of the ticket: `ctest --preset debug -L T51-skinned-characters`: all 29 tests pass (28 cases and the build test).
- All tests: `ctest --preset debug`: all 1110 pass. `ctest --preset release`: all 1129 pass. `format-check` and the `lint` build exit with 0. No compiler warning.
- The locked tests: `git diff 97e3a53 -- tests/acceptance/T51-skinned-characters/` printed nothing.
- Unlocked folders of older tickets: T14 (commit 38a769e, decision 756), T29 (31aa50d, 757), T32 (75601cb, 758) and T34 (d35d36c, 759). All changed before the code existed.
- The pictures: the human of a screenshot run stays in the spawn room and sees no player of the other team. One temporary line in `runScreenshot` gave the view of slot 9 (decision 755). The line is gone: `git diff main -- src/app/app.cpp` prints nothing. The code of the models is final in these pictures. `tools/night.py` ran the commands on request: exit code 0 and no `GL error`.
  - `build/release/project341 --screenshot build/t51-44.png --size 1920x1080 --seed 44 --ticks 5279`: Pike of team A in blue and Flint of team B in orange are models. Each has a shadow on the floor and its name tag above the head. The white block on the head of Flint is the hit flash of PLAN 10.
  - `build/release/project341 --screenshot build/t51-53.png --size 1920x1080 --seed 53 --ticks 5659`: one player of team A and two of team B as whole models, close to the camera.
- Low quality: the command of seed 44 with `--quality low` to `build/t51-44-low.png` shows the same players in the same poses, and no shadow lies on the floor.
- The code review found that a frame before the first tick of a match drew every body a little bent. It now shows the pose that the first tick starts from, and `tests/body_test.cpp` holds the rule. The review also made `loadModel` check the last row of a bind matrix and the type of the bone numbers.
- The model is whole, in these pictures: no hole, no limb at the map origin, the face and the arms to one side, upper faces lighter than lower ones. A standing player has its feet on the floor.
- The boxes are gone: a grep for `ModelBox`, `model_box`, `BoxPart`, `legSwing`, `kDetailShade`, `kStrideTicks`, `detailCount` and `kPartHead` in `src`, `tests` and `tools` finds nothing. `world.frag` and `lighting.h` did not change.
- The model file: `body` and `weapon_base` exported again gave the same checksums, and `--check` of `body.glb` exits with 0 (65 bones, 13,743 triangles). `python3 tools/check_assets.py`: `check_assets: 29 files, 29 rows, no problem`.
- The start logs `body model: bones=65 clips=9 triangles=13743`.
- Both quality levels, final code after the fixes of the code review: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and `--quality high`, run by `tools/night.py` on request: exit code 0 twice. The logs show `quality=low shadow=off` and `quality=high shadow=on`, `ticks=1250`, and no line with `GL error`.
- The decisions 740 and 741 are owner answers. The decisions 742 to 759 are night choices, owner review pending. 742, 743, 744, 746, 750, 752, 753 and 754 propose text for PLAN 10 or the ADR. Decision 760 follows from the Do.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
