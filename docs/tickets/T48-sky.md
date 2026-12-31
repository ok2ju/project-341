# T48 Sky

Status: todo
Depends on: T47
Read: PLAN sections 7, 10

## Do

One sky image of Poly Haven with its rows in `assets/sources.toml`, the script of `tools/blender/` that writes the six faces, the cube map, the sky drawn behind the world.

Notes:

- A `sky` face of the map is still not drawn (section 7). The sky shows wherever no face is drawn.
- Take a sky image with a clear sun, so that the shadows of the map agree with it. The script turns the image until its sun lies in the sun direction of `render`, and writes the faces as 8-bit images.
- The sky does not light the scene. T54 tunes the sun and ambient constants against it.

## Test scenarios

Folder: tests/acceptance/T48-sky/
Run: ctest --preset debug -L T48-sky

_the test table from `/core:write-test-scenarios`_

## Acceptance checks

- [ ] [test] The six images exist and are 1024 × 1024.
- [ ] [test] The brightest part of the cube map lies within 10 degrees of the sun direction of `render`.
- [ ] [manual] The run of T47 with both quality levels logs no `GL error` line.
  - Command: `build/debug/project341 --seed 1 --ticks 1250 --quality low` and the same with `--quality high`
  - Pass: both exit with code 0, and neither log holds a line with `GL error`.
- [ ] [manual] A screenshot of `arena01` shows the sky above the walls.
  - Command: `build/debug/project341 --screenshot build/t48.png --size 1920x1080 --seed 1 --ticks 1250`
  - Pass: the sky fills every part of the picture where no face is drawn, with no seam between two faces of the cube.

## Results

_commands run, output summary, commit_
