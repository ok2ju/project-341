# T18 Navigation

Status: done
Depends on: T17
Read: PLAN sections 5, 6, 7, 9

## Do

graph generation with 8 neighbours, link checks, A\*, debug drawing.

## Test scenarios

Folder: tests/acceptance/T18-navigation/
Run: `ctest --preset debug -L T18-navigation`

Tests commit: `a428596`. The column "Today" is the result with only the interface declared, before the code. `w1` to `w25` are the worries in the order of the worry line of the plan.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| nodes: a flat room has one node on each free grid position | R1, w20 | fails: `node_test.cpp:32` `0 == 48` | step 2 |
| nodes: a platform gives a second node below it only with room for the player box (table: 2 rows) | R1, w19 | fails: `node_test.cpp:90` `0 == 58` | step 2 |
| nodes: a slope has nodes only when a player can walk on it (table: 2 rows) | R1 | fails: `node_test.cpp:142` `0 == 21` | step 2 |
| nodes: every node of arena01 is a standing position and no standing position on a flat top is missing | R1, w20 | fails: `node_test.cpp:157` the graph has no node | step 2 |
| links: no walk or jump or drop link of arena01 passes through a solid | A2, w4, w5 | fails: `link_test.cpp:42` the graph has no link | step 3 |
| links: a thin wall between two floor nodes removes their link (table: 2 rows) | A2 | fails: `link_test.cpp:29` no node on the column (0, 0) | step 3 |
| links: a node on open floor has a walk link to each of its 8 neighbours | R2 | fails: `link_test.cpp:29` no node on the column (-2, -2) | step 3 |
| links: a pillar at a corner removes the diagonal link past it | R2, w4, w6 | fails: `link_test.cpp:29` no node on the column (-1, 0) | step 3 |
| links: the height of a step decides the kind of the link up and down (table: 6 rows) | R2, decision 128, w18 | fails: `link_test.cpp:29` no node, row 18 | step 3 |
| jump pad: each node on the pad of arena01 has one link and it goes to the north shelf where a player comes to rest | R3, w10, w11 | fails: `pad_test.cpp:40` no node on the north shelf | step 4 |
| search: findNavPath and navTravelTimes give the smallest time for seeded pairs of arena01 nodes | R4, w1, w21 | fails: `search_test.cpp:55` the graph has no node | step 5 |
| search: an index outside the graph or a goal with no path gives the empty path (table: 6 rows) | R4, w22 | fails: `search_test.cpp:105` no node on the column (0, 0) | step 5 |
| travel times: a walk of 10 nodes along a corridor costs 9 cells at maxSpeed | R5 | fails: `search_test.cpp:138` `0 == 10` | step 5 |
| travel times: one search from a spawn node of arena01 gives the smallest time to every node | R5, w2, w22 | fails: `nav.h:267` the spawn point (-1920 0 24) has the node -1 | step 5 |
| paths: every spawn point of arena01 has a path to the zone and to both lane points and to every other spawn point | A1, decisions 111 and 112, w1, w2, w3 | fails: `nav.h:267` the spawn point (-1920 0 24) has the node -1 | step 5 |
| ledges: no spawn point reaches a boost block or the south shelf and the north shelf is reached through the jump pad only | A4, decisions 85 and 127, w7, w8, w9 | fails: `ledge_test.cpp:41` no node on the west boost block | step 5 |
| arena01 rules: the path from spawn index 0 to the zone is 2400 to 3200 units long on each side | A3 rule 1, decision 128, w16, w17 | fails: `nav.h:267` the spawn point has the node -1 | step 5 |
| arena01 rules: the two sides differ by at most 5 percent on the way to the zone and to each lane point (table: 3 rows) | A3 rule 2, w15, w17 | fails: `nav.h:267` the spawn point has the node -1 | step 5 |
| arena01 rules: no node of a spawn room sees a node of the other spawn room or of the zone | A3 rule 3, w12 | fails: `rules_test.cpp:112` no node in the zone | step 5 |
| arena01 rules: no node sees more than 3 of the 4 zone doors and each door is seen | A3 rule 4, w13 | fails: `rules_test.cpp:160` the graph has no node | step 2 |
| arena01 rules: every main route is at least 128 wide in the file and in the map | A3 rule 5, decision 193, w14 | passes as a guard: it needs no graph. It fails (`rules_test.cpp:206` and `:209`, route "west lobby") when a copy of `arena01.rules.toml` puts `b` of that route 8 units into the west block. Fails today as the whole program does | step 1, then always |
| repeat: two builds of the arena01 graph are equal | R6, w23 | fails: `repeat_test.cpp:38` the graph has no node | step 3 |
| nearest: nearestNavNode gives the node with the smallest distance and the lower index on a tie and -1 for an empty graph | R6 | fails: `repeat_test.cpp:49` the graph has no node | step 5 |
| debug lines: navLines gives one line for each link in the colour of its kind | R7 | fails: `lines_test.cpp:48` the graph has no link | step 6 |
| debug lines: the graph of a started match equals buildNavGraph of its map | R7, choice 7 | fails: `lines_test.cpp:98` the graph has no node | step 6 |
| timing: the graph of arena01 is generated in under 2 seconds | A5 `[manual]`, decisions 128 and 174, w24 | not run in release. In the debug program it stops at `timing_test.cpp:36`: a timing case refuses a build without `NDEBUG` | step 7 |
| timing: the search between the two spawn points with index 0 takes under 0.4 ms | A5 `[manual]`, w24 | not run in release. In the debug program it stops at `timing_test.cpp:51` | step 7 |

Not tested: R8, the start of the game, is a run by hand. R9, every other test, is the two full runs of `ctest`.

## Acceptance checks

- [x] [test] a path exists from every spawn point to the zone, to both lane points and to every other spawn point.
- [x] [test] No link passes through a solid.
- [x] [test] Every measured rule of `arena01` in section 7, with the data of `arena01.rules.toml`.
- [x] [test] No navigation node on a boost block or on the south shelf can be reached from a spawn point, and the nodes on the north shelf only through the jump pad.
  - Command of the four `[test]` checks: `ctest --preset debug -L T18-navigation`.
- [x] [manual] Generation takes under 2 s and the search of section 9 under 0.4 ms, in the `timing` preset.
  - Command: `cmake --preset timing && cmake --build --preset timing && ctest --preset timing -L T18-navigation -V`.
  - Pass: `nav_generation_s` under 2 and `nav_search_ms` under 0.4, on the printed lines.
- [x] [manual] The game starts with the graph and with no OpenGL error (criterion R8 of the plan).
  - Command: `build/debug/project341 --ticks 250 > .scratch/T18-navigation/run.log 2>&1; echo "exit=$?"; grep -c "GL error" .scratch/T18-navigation/run.log; grep "nav:" .scratch/T18-navigation/run.log`
  - Pass: `exit=0`, then `0`, then `[info] nav: <n> nodes, <m> links` with both above 0.

## Results

Run on the development Mac on 2026-12-28, before the commit of the code. Windows: CI run on pull request #35, see below.

- Tests of the ticket: `ctest --preset debug -L T18-navigation` gave `100% tests passed out of 26`: 25 test cases and the build of the program.
- All tests: `ctest --preset debug` gave `100% tests passed out of 344`, `ctest --preset release` gave `100% tests passed out of 349`. No build printed a compiler warning.
- `format-check` and the `lint` build: exit 0.
- Timing, three runs in release: `nav_generation_s` 0.012, 0.013 and 0.012. `nav_search_ms` 0.2673, 0.2401 and 0.2359.
- `git diff a428596 -- tests/acceptance/T18-navigation/` printed nothing.
- The start of the game (R8), run by the owner on the development Mac, because the sandbox of Claude has no display: `exit=0`, `0` lines with `GL error`, `[info] nav: 6423 nodes, 47039 links`. This run does not open the overlay, so it does not show the lines of the graph. The owner ran it again after review round 1, with the same result.
- After review round 1: `tests/nav_test.cpp` tests the jump pad on which a player never comes to rest, and `Match::start` refuses a map that is too large for the graph (decision 345). The numbers above are from the runs after these changes. The new jump pad test fails when the code links such a pad.
- After review round 2: the owner confirmed decision 345, `tests/nav_test.cpp` passes its folder as UTF-8, and the checklist of T25 names the look at the drawn graph (decision 346). No file under `src/` changed. The debug and release tests and `format-check` ran again, with the same results.
- Windows CI: the run of pull request #35 on commit 2e6f3bf is green, `windows-debug` and `windows-release` (https://github.com/ok2ju/project-341/actions/runs/52333480487). It builds the program and runs the tests. It does not start the game, so the start (R8) and the drawn lines are not verified on Windows.
- Commit: 2e6f3bf on branch `T18-navigation`, after the tests commit a428596 and the change of `tests/support/` in 0cd69d4. Merged to `main` as c7ed97e (#35).
