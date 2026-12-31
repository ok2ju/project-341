# T40 Performance pass

Status: done
Depends on: T38, T39
Read: PLAN sections 1, 4, 11

## Do

benchmark mode that replays a seeded bot match, writes frame times to CSV and prints `frame_ms_p99`; fix the largest measured costs only.

## Test scenarios

none

## Acceptance checks

- [x] [manual] benchmark numbers before and after are in the ticket, with the machine named, and the 99 % frame time after is not above the one before.
  - Command: `build/release/project341 --benchmark FILE`, before and after the work.
  - Pass: both `frame_ms_p99` values and the machine are in Results, and the value after is not above the value before.
- [x] [manual] No gameplay test changes.
  - Command: `git diff --stat main -- tests/`, then `ctest --preset release`.
  - Pass: the diff is empty, and every test passes.

OWNER: name the benchmark seed and the tick count before the first measurement. Closed on 2026-12-31 at the gate T43: the owner approved seed 1 and 7500 ticks (decision 664).

## Results

All commands ran on 2026-12-30. The window runs came from `tools/night.py`: 4 requests of 6 in the code step and 2 of 6 in the review step. Logs: `.scratch/T40-performance-pass/window/`.

- The owner did not name the seed and the tick count. The night took seed 1 and 7500 ticks (60 s), decision 629, then a night choice. Closed on 2026-12-31 at the gate T43: the owner approved both values (decision 664).
- Machine: Apple M4 Pro, macOS 27.2.1, the development Mac. Each benchmark log holds `size=1920x991`, because the display is smaller than the window that the benchmark asks for. So 1920×1080 is not verified. Both states ran at the same size.
- Check 1, `build/release/project341 --benchmark FILE`, 6 runs for each state. The plan named 3. The first 3 runs before differ by 15 %, so each state got 3 more. The value of a state is the median of its 6 `frame_ms_p99`.
    - Before: 0.706, 0.719, 0.815, 0.718, 0.715, 0.720 ms. Value: 0.7185 ms. `frames`: 165568, 164453, 152979, 165400, 165011, 164570.
    - After: 0.622, 0.622, 0.684, 0.653, 0.635, 0.662 ms. Value: 0.644 ms. `frames`: 205165, 205521, 192126, 193369, 198647, 197748.
    - The value after is 10 % below the value before. The slowest run after (0.684) is below the fastest run before (0.706).
    - The runs after differ by 10 %: runs 3 to 6 are slower than runs 1 and 2. Nothing shows the cause.
    - After, on the final code (with the change of the code review, decision 645): 0.667, 0.652, 0.698, 0.675, 0.653, 1.272 ms. Value: 0.671 ms, 6.6 % below the value before. `frames`: 200082, 201146, 193299, 196780, 202329, 193948. This is the value that counts for check 1.
    - Run 6 of the final code (1.272 ms) is above the value before. The other 5 runs are below it. 99.6 % of its slowest frames are long in `swap_ms`, and 981 of the 1940 are in the seconds 45 to 60, after the fight. Its `frame_ms_p50` is 0.274 ms, as in run 1. Nothing shows the cause. The rule of the median was set before these runs.
    - The runs before 4 to 6 came from a build that also held the temporary switches of decision 643, switched off, with `world.frag` of `main`. The first 6 runs after came from the code before the change of the code review (decision 645, below).
    - `frame_ms_p50`: 0.347 to 0.348 ms before (runs 4 to 6), 0.274 to 0.292 ms after. `frame_ms_max` is the first frame in each run, 19 to 20 ms.
- Each of the 12 logs holds `seed=1`, `ticks=7500` and `hash=6565b69384055bd7`. `build/release/project341 --headless --seed 1 --ticks 7500 | grep '^hash='` gives the same hash before the fix and on the final code. So the benchmark runs the bot match of the seed, and the fix keeps the simulation.
- Each run has more than 15000 frames, so vsync and the frame limit are off.
- `python3 .scratch/T40-performance-pass/check_benchmark.py build/t40-after-1.csv <log>` printed `ok`, as on the 3 first runs before and on the low run: the CSV has one row for each frame, the ticks add up to 7500, and the printed 50 %, 99 % and maximum values are the nearest ranks of the rows.
- The cost table before (run `before-1`, the other runs agree), as the share of `frame_ms`:
    - All frames, mean 0.362 ms: swap 63.9 %, world 30.6 %, hud 2.0 %, tick 1.6 %, ui 0.4 %.
    - The slowest 1 % of the frames, mean 0.968 ms: swap 83.3 %, world 10.3 %, tick 4.2 %, hud 0.8 %, ui 0.2 %.
    - 862 of those frames, more than half, are in the seconds 40 to 50, the fight of round 1. The mean `swap_ms` is 0.350 ms in the seconds 40 to 45 and 0.215 ms in the seconds 0 to 35.
    - The shadow pass: 0.040 ms of the mean `world_ms` (0.111 ms at high quality, 0.071 ms at low). It does not show in `frame_ms_p99`: the one low run gave 1.171 ms.
- The largest cost is the buffer swap, which holds the wait for the graphics card. A trial with switches (decision 643) split it: the zone adds 0.10 to 0.13 ms to a frame in the ticks 5125 to 5625, the translucent skill areas add 0.12 to 0.23 ms in the ticks 5500 to 5875, and the particle points add nothing that shows.
- Fix 1, the only fix (decision 642): `pointLight` of `assets/shaders/world.frag` returns 0 when the fragment is at or beyond the radius of the light. Its gain, in 6 runs that alternate between the two shaders: 0.718, 0.715, 0.720 ms without it and 0.621, 0.624, 0.624 ms with it. The mean `swap_ms` of the seconds 0 to 35 falls from 0.21 to 0.13 ms.
- The fix keeps the picture. `cmp build/t40-before-high.png build/t40-after-high.png` and `cmp build/t40-before-low.png build/t40-after-low.png` printed nothing. The control `cmp build/t40-before-high.png build/t40-before-high2.png` printed nothing. Those two pictures show no zone and no skill area, so two more pictures from the camera of the bot in slot 0, at ticks 5400 and 5600, were compared with and without the fix: equal byte for byte. The picture of tick 5600 shows a skill area, the zone and a teammate.
- The cost that stays (run `after-1`):
    - All frames, mean 0.292 ms: swap 50.2 %, world 42.8 %, hud 2.7 %, tick 1.6 %, ui 0.5 %.
    - The slowest 1 % of the frames, mean 0.853 ms: swap 58.4 %, tick 27.0 %, world 12.2 %, hud 0.9 %, ui 0.2 %. The frames are shorter now, so more of the slowest frames are frames with a tick.
    - The mean `swap_ms` is 0.274 ms in the seconds 40 to 45 and 0.127 to 0.149 ms in the seconds 0 to 35. The rise in the fight stays at 0.14 ms. It is the fill of the zone and of the translucent skill areas. The night knows no fix for it that keeps every pixel (decision 644). `docs/BACKLOG.md` has the item "the fill of the translucent layers".
    - The mean `world_ms` rose from 0.112 ms (run `before-4`) to 0.125 ms (run `after-1`) with the fix, over all frames. The program sends the same draws. No trial shows the cause.
- T40 stopped after 1 fix. 2 of the 6 window requests are unused.
- The debug build: `build/debug/project341 --benchmark build/t40-relink-debug.csv --ticks 1250` on the final code gave exit code 0, no GL error, and no `AddressSanitizer` or `runtime error` line.
- The command line: `--benchmark` with no value, with `--headless`, with `--screenshot` and `--size`, with `--bots 0`, and with a file in a folder that does not exist each gave exit code 1 and one `[error]` line that names the cause.
- Checks on the final code, after the temporary code left: `cmake --build --preset debug` and `cmake --build --preset release` have no compiler warning. `format-check` and the `lint` build are clean. `ctest --preset debug`: 1026 tests, 1026 passed, counted in `LastTest.log`. `grep -rn "TEMP-T40\|tempT40" src assets` prints nothing.
- Check 2: `git diff --stat main -- tests/` and `git status --porcelain -- tests/` printed nothing. `ctest --preset release` on the final code printed `100% tests passed out of 1045`.
- No test covers the benchmark, because check 2 asks for an empty diff of `tests/`. The proof is the script on real runs, the hash and the commands above. Nothing checks that the camera looks where the bot of slot 0 looks, except the two pictures of ticks 5400 and 5600.
- Where the code differs from the plan: the flag checks moved to `combinationError` in `options.cpp` and the session to `runSession` in `app.cpp`, for the lint limit. `drawView` is split into `drawWorld` and `drawHudOver`. `.scratch/T40-performance-pass/state.md` has the full list.
- Rule R9 of the plan, `build/debug/project341 --seed 1 --ticks 1250`: run by `tools/night.py`.
- Decisions 630 to 645 in `docs/DECISIONS.md` were night choices. The owner accepted them on 2026-12-31 (decision 665). The owner approved 629, the seed and the tick count, on 2026-12-31 (decision 664). The proposed text for PLAN 11 and 12 and for ADR 11 and 13 stands at the end of that section. `docs/BUILDING.md` describes `--benchmark`.
- Code review of the night: 3 rounds, `.scratch/T40-performance-pass/night-code-review.md`. Round 1 found that a key or a mouse button reached the game in a benchmark, and that a run cut short gave a report with exit code 0. The fix is decision 645: only the close of the window passes, and a benchmark that ends before its tick count gives one `[error]` line and exit code 1. No run proves the two new paths: the night cannot press a key or close the window. They are read in the code only. On the code with this change: both builds have no compiler warning, `format-check` and the `lint` build are clean, `ctest --preset debug` has 1026 passed tests and `ctest --preset release` 1045, counted in `LastTest.log`, the 5 command lines above give exit code 1 again, and the headless hash is `6565b69384055bd7`. The first window runs after this change (`build/t40-final-<n>.csv`, 0.651, 0.708, 0.774, 0.711, 0.655, 0.673 ms) do not count: `build/release/project341` and `build/debug/project341` were linked at 15:39, before the last edit of `src/app/app.cpp` at 15:40, and the build after that edit linked the test programs only. Both programs are linked again (15:58), and the 5 command lines and the headless hash are run again on them with the same results. The window runs on these programs (`build/t40-relink-<n>.csv`, logs `window/1602*` to `window/1609*`) each gave exit code 0 and no GL error. Check 1 above has the 6 numbers and the value, 0.671 ms. `check_benchmark.py` printed `ok` on each of the 6 CSV files and on the debug one. Each of the 6 logs holds `seed=1`, `ticks=7500`, `size=1920x991` and `hash=6565b69384055bd7`, and the lowest `frames` is 193299. The debug log holds no `AddressSanitizer` or `runtime error` line, and its `hash=4c6044d89ab77725` equals the hash of `build/debug/project341 --headless --seed 1 --ticks 1250`. `cmp build/t40-before-high.png build/t40-relink-high.png` and `cmp build/t40-before-low.png build/t40-relink-low.png` printed nothing, exit code 0. A build of each preset after the runs linked nothing, so the runs came from the final code.
- Windows not verified.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
