# T58 Audit of the character bodies

Status: blocked
Depends on: T52
Read: PLAN sections 1, 10, 14

## Do

`blocked` until the owner has put the packs "Ultimate Modular Men" and "Ultimate Modular Women" of Quaternius into `art/`. Their files are on Google Drive, which refuses the download of a script (decision 782).

The audit, written into the ticket. The licence file of each pack, quoted. For each of the 21 characters: triangles, materials, images, height and bind pose. The rig: the bone names and the bone count. The clips of the packs against the states and the hold pose of section 10. Route A: the rig and the clips of the packs. Route B: the export script skins a mesh of the packs to the rig of `body.glb`, so that every clip, the hold pose, the arms and the attachments stay; a trial with one body, with pictures standing, running, crouched and with a weapon. For each body, the share that a `team` material can reach. A table: the body for each of the 12 characters.

Notes:

- Owner answers: decisions 780 and 782.
- The pages, read on 2027-01-01: https://quaternius.com/packs/ultimatemodularcharacters.html and https://quaternius.com/packs/ultimatemodularwomen.html. They say CC0, 11 and 10 characters (Spacesuit, Swat, Worker, SciFi, Soldier and others), "24 animations", glTF. Nobody has opened a file yet.
- No CC0 body in a sci-fi style exists on the rig of `body.glb`. "Characters - Fantasy Races" shares the rig, but its licence is the Quaternius Asset License, not CC0.
- Route B keeps the work of T51, T52 and T57. Route A needs a clip for each of the five states with its four run directions and for the hold pose.

## Do not

Put a file of the packs into `assets/`, or change `src/`.

## Test scenarios

none

## Acceptance checks

- [ ] [manual] The ticket holds the audit, both routes with what each one costs, and the pictures of the trial.
  - Command: `plan.md` gives it.
  - Pass: the ticket holds what the check names.
- [ ] [manual] The licence of each pack is CC0, and the ticket names the file that says so.
  - Command: `plan.md` gives it.
  - Pass: the ticket holds what the check names.

OWNER: choose the route, and accept or change the table of bodies.

## Results

_commands run, output summary, commit_
