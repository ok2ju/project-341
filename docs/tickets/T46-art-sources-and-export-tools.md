# T46 Art sources and export tools

Status: todo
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

- [ ] [manual] `python3 tools/check_assets.py` reports no problem, and `--self-test` finds each of the four faults of section 10.
  - Command: `python3 tools/check_assets.py && python3 tools/check_assets.py --self-test`
  - Pass: both exit with code 0. The self-test names the four faults that it built and found: a file with no row, a row with no file, a licence that is not `CC0-1.0`, a source outside the list.
- [ ] [manual] The export script writes the `.glb` of one gun in the background mode of Blender, and Blender reads it back with the nodes `muzzle` and `grip`.
  - Command: `/Applications/Blender.app/Contents/MacOS/Blender --background --python tools/blender/export_glb.py -- <row>`, then the same script with `--check <file>`. `plan.md` gives the final form.
  - Pass: the file is under `assets/models/`, and the check prints both node names and the number of triangles.
- [ ] [manual] The ticket holds the audit, and every state of section 10 and the hold pose have a clip.
  - Command: read the three tables under "Results".
  - Pass: no cell is empty.

OWNER: read the audit and name the changes before T50 to T52 start.

## Results

_commands run, output summary, commit_
