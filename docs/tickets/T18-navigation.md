# T18 Navigation

Status: todo
Depends on: T17
Read: PLAN sections 5, 6, 7, 9

## Do

graph generation with 8 neighbours, link checks, A\*, debug drawing.

## Test scenarios

Folder: tests/acceptance/T18-navigation/
Run: `ctest --preset debug -L T18-navigation`

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] a path exists from every spawn point to the zone, to both lane points and to every other spawn point.
- [ ] [test] No link passes through a solid.
- [ ] [test] Every measured rule of `arena01` in section 7, with the data of `arena01.rules.toml`.
- [ ] [test] No navigation node on a boost block or on the south shelf can be reached from a spawn point, and the nodes on the north shelf only through the jump pad.
- [ ] [manual] Generation takes under 2 s and the search of section 9 under 0.4 ms, in the `timing` preset.
  - Command: `ctest --preset timing -L T18-navigation -V`.
  - Pass: generation takes under 2 s, and the search under 0.4 ms.

## Results

_commands run, output summary, commit_
