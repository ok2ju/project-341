# T18 Lighting pass

Status: todo
Depends on: T09, T17
Read: PLAN sections 7, 10

## Do

shadow map, ambient light, point lights, quality levels low and high, the quality entry in the video settings menu.

PLAN lines outside section 12 that name T18, copied word for word:

- Section 7: `tools/gen_arena01.py` writes the file from these boxes. Interior is 2048 × 2048 × 640. Materials: ceiling `sky`, floor `floor`, jump pad `pad`, walkways, ramps, centre step and high platform `trim`, the rest `wall`. Each ramp is one wedge brush. Light entities are added in T18: the ticket first lists their positions, colours and radii, the owner approves the list, and it is then added to this section.
- Section 10: **World:** flat-shaded brushes with grid textures generated in code, chosen by material name. One sun with a 2048 shadow map, sky and ground ambient light, up to 16 point lights. Each point light takes its colour and radius from its `light` entity. The sun direction, the sun colour and the two ambient colours are constants in `render`, set in T18.

## Do not

_None listed in PLAN section 12._

## Files expected to change

_None listed in PLAN section 12._

## Test scenarios

Folder: tests/acceptance/T18-lighting-pass/
Run: _todo_

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] low quality turns shadows off
  - Command: _todo_
- [ ] no OpenGL errors
  - Command: _todo_
- [ ] OWNER CHECK: players stay easy to see everywhere.

## Results

_commands run, output summary, commit_
