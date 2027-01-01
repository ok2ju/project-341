# T54 Gate: art

Status: todo
Depends on: T53
Read: PLAN sections 1, 10

## Do

### Checklist

A full match from the menu on the Windows PC and on the development Mac; every weapon in the view; all 12 characters in both team colours; players in light and in shadow, near and far; the sky; both quality levels; the dressing of the map in every lane and room; the arms in the view with every weapon; the 36 skill images in the HUD and on the draft screen; the benchmark on the owner's Windows PC.

### Values to try

The repeat size of each material, the sun and ambient constants of `render/lighting.h`, the `team` share, the speed limit of `idle`, the clip rates and the blend time, the accent colours, the size margins of the models, the materials and the two limits of the dressing.

### Final values

_filled in after the session_

## Test scenarios

none

## Acceptance checks

- [ ] [owner] OWNER CHECK: the benchmark prints a `frame_ms_p99` at or under 4.17 on the owner's Windows PC, players stay easy to see everywhere and the team of a player is clear at once, each of the 12 characters can be told from the others, no weapon hides the target, the world, the characters and the weapons look like one game, the map reads as a place and not as bare boxes, and each skill of a character can be told by its image.

## Results

_commands run, output summary, commit_
