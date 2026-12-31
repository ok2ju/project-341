# T46 Art sources and export tools

Status: done
Depends on: T43
Read: PLAN sections 1, 2, 10

## Do

The owner wants textures, character models and weapon models from free sources (decisions 669 to 673). This ticket gets the packs, proves that the free parts are enough, and builds the tools that the next tickets use.

Download the four packs of Quaternius that decision 672 names into `art/`, with no account. `art/` goes into `.gitignore`. `assets/sources.toml` and `tools/check_assets.py` with a `--self-test`; the macOS CI job that runs `format-check` also runs the check. The art sources in `THIRD_PARTY.md`. `tools/blender/export_glb.py`, which builds one `.glb` from one row of data: the source file, the scale, the nodes and the material names. The audit of the free parts, written into the ticket: the clip of each state and of the hold pose of section 10, the bone names and the bone count of the rig, the model for each of the 13 weapons, and the body and the attachments for each of the 12 characters. `docs/BUILDING.md` names Blender, its version and the commands.

What is known on 2026-12-31:

- The packs: Universal Base Characters, Universal Animation Library (the free part "Standard", 45 clips), Sci-Fi Essentials Kit (the free part, 39 models) and Sci-Fi Modular Gun Pack (free as a whole, 78 models). The pack pages are in decision 672.
- The download button of the first three opens a widget of itch.io. No page says whether the free download needs a login. The gun pack is a public folder of Google Drive.
- The clip names, the bone names and the list of guns in the free parts are not published. Read them from the files with Blender.
- Blender 5.3.1 is at `/Applications/Blender.app/Contents/MacOS/Blender` and runs with `--background`.
- A downloaded archive is not trusted: unpack each one into its own folder under `art/`, and run no file of it.

The audit ends with three tables in "Results": state or hold pose and its clip, weapon and its model, character and its body with its attachments. A weapon with no fitting gun in the free parts gets a gun built from the parts of the gun pack.

## Do not

Do not use an account, pay, or take a file from another source or under another licence. Stop and ask the owner when a pack needs an account, or when the free part has no clip for a state or for the hold pose.

## Test scenarios

none

## Acceptance checks

- [x] [manual] `python3 tools/check_assets.py` reports no problem, and `--self-test` finds each of the four faults of section 10.
  - Command: `python3 tools/check_assets.py && python3 tools/check_assets.py --self-test`
  - Pass: both exit with code 0. The self-test names the four faults that it built and found: a file with no row, a row with no file, a licence that is not `CC0-1.0`, a source outside the list.
- [x] [manual] The export script writes the `.glb` of one gun in the background mode of Blender, and Blender reads it back with the nodes `muzzle` and `grip`.
  - Command: `<blender> weapon_base`, then `<blender> --check assets/models/weapon_base.glb`. `<blender>` is `/Applications/Blender.app/Contents/MacOS/Blender --background --factory-startup --python-exit-code 1 --python tools/blender/export_glb.py --`.
  - Pass: the file is under `assets/models/`, and the check prints both node names and the number of triangles.
- [x] [manual] The ticket holds the audit, and every state of section 10 and the hold pose have a clip.
  - Command: read the three tables under "Results". `grep -nE '\|[[:space:]]*\|' docs/tickets/T46-art-sources-and-export-tools.md` finds an empty cell.
  - Pass: no cell is empty.

OWNER: read the audit and name the changes before T50 to T52 start.

## Results

Run on the development Mac on 2026-12-31, in a night run, with Blender 5.3.1 (hash 6dba84d904e6). Windows not verified. CI not verified: the new step "Art sources" has not run in CI, and the Python version of the image `macos-26` is not known. `tools/check_assets.py` needs Python 3.11 or newer.

### Audit: what the packs hold

Read with `<blender> --list <file>` from all 120 `.glb` and `.gltf` files of the four packs. The packs are the files that the owner downloaded (decision 674).

- Universal Animation Library, `Unreal-Godot/UAL1_Standard.glb`: 43 clips, not the 45 of the ticket text. `UAL1_Standard_RM.glb` holds the same 43 clip names.
- Universal Base Characters, `Exports/Godot - UE/`: `Male.glb` (12,913 triangles) and `Female.glb` (14,418 triangles). Each has 3 or 4 materials, 7 images and no clip.
- Sci-Fi Essentials Kit, `glTF/`: 37 models, not the 39 of the ticket text. They are 4 guns, 2 magazines, 3 enemies and 28 props.
- Sci-Fi Modular Gun Pack: 20 files in `Guns/glTF/` (19 guns and one hand grenade) and 58 parts in `Modular Parts/glTF/`. One part is there twice, as `.gltf` and as `.glb`.

The rig: 65 bones. The library and both bodies have the same bone names and the same parents. The rest positions differ, because the bodies have other proportions: by at most 0.07 source units for `Male.glb` and 0.23 for `Female.glb`, both at a finger. A vertex has at most 4 weights in all three files. The bone names:

`Head ball_l ball_leaf_l ball_leaf_r ball_r calf_l calf_r clavicle_l clavicle_r foot_l foot_r hand_l hand_r index_01_l index_01_r index_02_l index_02_r index_03_l index_03_r index_04_leaf_l index_04_leaf_r lowerarm_l lowerarm_r middle_01_l middle_01_r middle_02_l middle_02_r middle_03_l middle_03_r middle_04_leaf_l middle_04_leaf_r neck_01 pelvis pinky_01_l pinky_01_r pinky_02_l pinky_02_r pinky_03_l pinky_03_r pinky_04_leaf_l pinky_04_leaf_r ring_01_l ring_01_r ring_02_l ring_02_r ring_03_l ring_03_r ring_04_leaf_l ring_04_leaf_r root spine_01 spine_02 spine_03 thigh_l thigh_r thumb_01_l thumb_01_r thumb_02_l thumb_02_r thumb_03_l thumb_03_r thumb_04_leaf_l thumb_04_leaf_r upperarm_l upperarm_r`

65 matrices of 4 × 3 take 780 of the 1024 uniform components that OpenGL 4.1 promises, so T51 can keep every bone. 65 matrices of 4 × 4 take 1040, which is too many.

### Table 1: state or hold pose and its clip

All clips are in `Unreal-Godot/UAL1_Standard.glb`. The lengths are those of the source clip.

| State | Clip | Seconds |
| --- | --- | --- |
| idle | `Idle_Loop` | 2.50 |
| run forward | `Jog_Fwd_Loop` | 0.93 |
| run back | `Jog_Fwd_Loop`, reversed, made by script in T51 (decision 675) | 0.93 |
| run left | `Jog_Fwd_Loop`, legs and hips turned 90 degrees to the left, upper body turned back, made by script in T51 (decision 675) | 0.93 |
| run right | `Jog_Fwd_Loop`, legs and hips turned 90 degrees to the right, upper body turned back, made by script in T51 (decision 675) | 0.93 |
| air | `Jump_Loop` | 2.50 |
| crouch idle | `Crouch_Idle_Loop` | 2.93 |
| crouch move | `Crouch_Fwd_Loop` | 2.00 |
| hold pose | two-hand hold, made by script in T51 from `Pistol_Aim_Neutral` (decision 676) | 0.17 |

### Table 2: weapon and its model

Picked from pictures of all 20 files (decision 687). No two weapons share a model, and every weapon has a whole gun, so no gun is built from parts.

| Weapon | Character | Source file in `Guns/glTF/` | Triangles | Barrel direction | Why |
| --- | --- | --- | --- | --- | --- |
| base weapon | every character | `AR_4.gltf` | 4,898 | +X | one barrel, a visible magazine |
| scatter gun | Bolt | `AR_1.gltf` | 3,004 | +X | three stacked barrels in a wide front |
| long rifle | Mast | `Sniper_3.gltf` | 4,901 | +X | the plain long barrel of a sniper rifle. It has no scope. T50 can add the part `Scope_2` |
| rail | Kite | `Sniper_1.gltf` | 4,260 | +X | two rails above and below a thin barrel |
| launcher | Wren | `Grenade_2.gltf` | 2,818 | +X | the widest tube |
| lobber | Flint | `Grenade_1.gltf` | 1,979 | +X | a short wide tube with a stock |
| lance | Moss | `AR_5.gltf` | 2,274 | +X | two prongs in front: the barrel and the wedge under it |
| coil gun | Pike | `Sniper_2.gltf` | 2,529 | +X | a heavy front with a long barrel |
| stinger | Dune | `SMG_1.gltf` | 2,706 | +X | a short barrel and a long magazine |
| hand cannon | Rook | `Pistol_1.gltf` | 2,348 | +X | a pistol with one thick barrel |
| dart gun | Vale | `AR_6.gltf` | 4,093 | +X | a thin barrel and a long box on top |
| choke gun | Ember | `AR_2.gltf` | 3,537 | +X | two stacked barrels, short |
| thumper | Quill | `Grenade_3.gltf` | 3,334 | +X | a wide tube with a full stock |

- Every gun lies along X with the barrel to +X, so a row of the export script needs no rotation.
- Not used: `AR_3`, `SMG_2`, `Pistol_2`, `Pistol_3`, `Grenade` and the two crossbows. A crossbow is 1.92 source units wide. In the weapon view it would cross the screen centre, which PLAN 10 forbids.
- No gun has texture coordinates or an image. Each has the four materials `Black`, `Grey`, `White` and `Main`. T49 must load a mesh with no texture coordinates.

### Table 3: character and its body with its attachments

`Stock_*`, `Barrel_*`, `Body_*`, `Scope_*` and `Accessory_*` are parts of the gun pack. `Prop_*` and `Gun_SMG_Ammo` are models of the Essentials Kit. The silhouettes follow the box models that the characters have today.

| Character | Body | Attachments: source file, bone | Accent colour | Silhouette |
| --- | --- | --- | --- | --- |
| Bolt | `Male.glb` | `Stock_AR_6` on `clavicle_l`, `Stock_AR_6` on `clavicle_r`, `Body_Grenade_1` on `spine_03` | 1.00, 0.95, 0.20 | two high shoulder pads and a chest plate |
| Mast | `Female.glb` | `Barrel_Sniper_2` on `spine_03`, `Prop_HealthPack` on `spine_03`, `Accessory_Pistol_1` on `upperarm_l` | 0.95, 0.95, 0.95 | a thin pole and a pack on the back |
| Kite | `Male.glb` | `Body_Front_Sniper_1` on `spine_03`, `Scope_1` on `clavicle_r` | 0.10, 0.80, 0.70 | one tall plate on the back |
| Wren | `Female.glb` | `Barrel_Grenade_1` on `spine_03`, `Barrel_Grenade_1` on `spine_03`, `Prop_Grenade` on `thigh_r` | 1.00, 0.50, 0.75 | two tubes side by side on the back |
| Flint | `Male.glb` | `Stock_2` on `clavicle_l`, `Prop_Ammo_Small` on `spine_03`, `Prop_Grenade` on `pelvis` | 0.55, 0.90, 0.00 | one high shoulder pad on the left and a pack |
| Moss | `Female.glb` | `Prop_Barrel2_Closed` on `spine_03`, `Accessory_Pistol_1` on `spine_03`, `Prop_HealthPack_Tube` on `thigh_l`, `Prop_HealthPack_Tube` on `thigh_r` | 0.15, 0.50, 0.15 | a wide round hump, a disc on the chest and a tube on each leg |
| Pike | `Male.glb` | `Barrel_Sniper_1` on `clavicle_l`, `Barrel_Sniper_1` on `clavicle_r`, `Barrel_AR_3` on `spine_03` | 0.45, 0.20, 0.85 | a thin spike on each shoulder and a narrow chest plate |
| Dune | `Female.glb` | `Scope_2` on `pelvis`, `Gun_SMG_Ammo` on `thigh_l`, `Gun_SMG_Ammo` on `thigh_r` | 0.75, 0.65, 0.45 | a low roll on the back and a magazine on each leg |
| Rook | `Male.glb` | `Barrel_AR_1` on `clavicle_l`, `Barrel_AR_1` on `clavicle_r`, `Barrel_AR_3` on `clavicle_l`, `Barrel_AR_3` on `clavicle_r` | 0.65, 0.05, 0.15 | four blocks around the head |
| Vale | `Female.glb` | `Body_Pistol_3` on `spine_03`, `Prop_Syringe` on `pelvis`, `Prop_HealthPack_Tube` on `pelvis` | 0.50, 1.00, 0.65 | a tall quiver on the right of the back and a belt |
| Ember | `Male.glb` | `Prop_Barrel1` on `spine_03`, `Body_SMG_1` on `spine_03` | 0.08, 0.08, 0.08 | one big tank on the back and a big chest box |
| Quill | `Female.glb` | `Body_Front_Sniper_3` on `spine_03`, `Body_Sniper_2` on `spine_03`, `Body_Front_Sniper_3` on `spine_03` | 0.90, 0.10, 0.80 | three thin plates behind the head |

- Every character has at least one part of the gun pack with the material `Main`, which T52 can name `accent`.
- No scale and no place is set, and no attachment was tried on a body. A body is 1.74 to 1.82 source units high and the player box is 56 units, so one source unit is about 31 units. At that scale some parts are too long: `Barrel_Sniper_1` would be 42 units and `Body_Sniper_2` 47. T52 sets a scale for each attachment, so that the size rules of PLAN 10 hold.
- The models of the Essentials Kit and the bodies have normal images. PLAN 10 allows none in a model, so the export script must drop them.
- The two bodies wear underwear only and have a skin texture. The `team` material must cover at least 60 % of the surface, so T51 has to paint over the skin.

### Questions for the owner, before T50 to T52 start

1. Do the tables fit? Name the changes.
2. The animation library holds a third body, the figure `Mannequin` in `UAL1_Standard.glb`: 13,743 triangles, the same 65 bones, no image and two materials, `M_Main` for the plates and `M_Joints` for the joints. It looks like a robot, and the two materials could be `team` and `accent`. Claude recommends to look at it before T51: it needs no paint over skin. The table keeps the bodies of the character pack, as the ticket says.

### Checks

Every command ran on the final files.

- Check 1, the sources: `python3 tools/check_assets.py` printed `check_assets: 1 files, 1 rows, no problem`. `--self-test` printed `self-test: found` for a file with no row, a row with no file, a licence that is not CC0-1.0, a source outside the list and a row with a missing key. Both exit with 0.
- Check 2, the export: `<blender> weapon_base` printed `export_glb: wrote assets/models/weapon_base.glb`. `<blender> --check assets/models/weapon_base.glb` printed `node muzzle 15.9811 0.0000 5.5889`, `node grip 0.6250 0.0000 0.4464`, `triangles 4898`, `images 0` and `bones 0`. Both exit with 0. A second export gave the same SHA-1.
- Check 3, the audit: table 1 has 9 rows, table 2 has 13 and table 3 has 12. The search for an empty cell printed nothing. Four clips of table 1 do not exist yet: T51 makes them by script (decisions 675 and 676).
- The size of the gun: 1.7921 source units times the scale 17.856 is 31.9997, and the file has 32.0006.
- The refusals: `--list` with a `.blend` file and the row `no_such_row` each printed one line `export_glb:` and gave exit code 1. So did crafted files and rows, run with a copy of the script outside the repository: a `uri` with `../`, with `..\` or with `data:` and a path that leads out of the folder of the model, a missing image, an image that Blender cannot read, an image with no data, a missing buffer, JSON of a wrong type, a scale or a node position of `nan` or `1e39`, a scale of `inf`, and a mirrored node. None of them wrote a model.
- The code review of the night changed `export_glb.py` and `check_assets.py`. The export still gives the same SHA-1. `--list` gives the lines of the audit for all 120 files, except the size of three animated models of the Essentials Kit (`Enemy_QuadShell`, `Enemy_Trilobite` and `Prop_Chest`), which is now the size of the rest pose. The audit does not use these three sizes.
- The packs: `cmp` finds no difference between the four zips in `art/` and the files of the owner. All four licence files state CC0. `git status --short art` prints nothing.
- The CI step stands after "Format check" with `if: matrix.preset == 'debug'`, and `grep -ci blender .github/workflows/ci.yml` gave `0`.
- All tests: `ctest --preset debug` gave `100% tests passed out of 1034`, and `ctest --preset release` gave `100% tests passed out of 1053`. No build printed a compiler warning. `format-check` and the `lint` build exit with 0.
- No file under `src/` or `tests/` changed, so no locked test changed.
- Decisions 674 to 687 in `docs/DECISIONS.md`. Decisions 677 to 687 are night choices, owner review pending.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
