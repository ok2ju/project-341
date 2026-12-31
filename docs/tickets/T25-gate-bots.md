# T25 Gate: bots

Status: done
Depends on: T18, T19, T20, T21, T22, T23, T24
Read: PLAN sections 8, 9

## Do

### Checklist

- one full match of 5v5 at difficulty 3
- about three rounds each at difficulty 1 and 5, with `--rounds 2`
- the escort
- teammates that block the way
- spectating after death
- sound direction is clear
- the lines of the navigation graph: F1, then the switch "navigation graph" (decision 346)
- the Windows result of the T22 match test, as the number of matches that team A won

### Values to try

the goal scores, the difficulty table, the round plan rows, the zone times, the round limit, the hearing radii, the footstep distance, the "in a fight" time, the lane post share, the escort radius, the bot thresholds 0.02 and 900.

Current numbers, copied from PLAN:

The goal scores (section 9):

| Goal           | Score **[tune]**                                              | Target                                    |
| -------------------------- | ------------------------------------------------------------- | ----------------------------------------- |
| Fight a visible enemy      | `0.6 + 0.4 × health / 100`                                    | the nearest visible enemy                 |
| Retreat to teammates       | 0.75 when health is under 35 and a living teammate has a Protect skill that works on allies | the nearest such teammate |
| Go to the zone             | 0.15 before the unlock, 0.5 after it, 0.9 while the enemy counter runs | a free position inside the zone  |
| Help a teammate in a fight | 0.55 when the travel time is at most 4 s                      | the nearest teammate in a fight           |
| Take a lane post           | 0.5 from round start until first contact or the zone unlock   | the bot's post                            |
| Chase a remembered enemy   | 0.45                                                          | the last known position                   |
| Hold                       | 0.1                                                           | stay, facing the last known enemy or the lane |

The difficulty table (section 9):

| Difficulty | Reaction | Turn speed | Aim error | Head aim | Recoil compensation | Burst    | Skill use |
| ---------- | -------- | ---------- | --------- | -------- | ------------------- | -------- | --------- |
| 1          | 600 ms   | 180°/s     | 8°        | 5 %      | 0 %                 | 12 shots | 30 %      |
| 2          | 450 ms   | 270°/s     | 5°        | 15 %     | 25 %                | 9 shots  | 50 %      |
| 3          | 320 ms   | 400°/s     | 3°        | 30 %     | 50 %                | 7 shots  | 70 %      |
| 4          | 230 ms   | 600°/s     | 1.8°      | 45 %     | 75 %                | 5 shots  | 85 %      |
| 5          | 160 ms   | 900°/s     | 1°        | 60 %     | 90 %                | 4 shots  | 100 %     |

The round plan rows (section 9):

| Bots to place | Rows **[tune]**                          |
| ------------- | ---------------------------------------- |
| 5             | 2-1-2, 2-2-1, 1-2-2, 3-1-1, 1-1-3, 1-3-1 |
| 4             | 2-1-1, 1-1-2, 1-2-1, 2-0-2               |
| 3             | 1-1-1, 2-0-1, 1-0-2                      |
| 2             | 1-0-1, 1-1-0, 0-1-1                      |
| 1             | 1-0-0, 0-1-0, 0-0-1                      |

The zone times (section 8):

| Field              | Default | Meaning                                                                    |
| ------------------ | ------- | -------------------------------------------------------------------------- |
| `zoneUnlockTicks`  | 3750    | 30 s **[tune]**                                                            |
| `zoneWinTicks`     | 1250    | 10 s **[tune]**; 0 switches the zone off                       |

The round limit (section 8):

| Field              | Default | Meaning                                                                    |
| ------------------ | ------- | -------------------------------------------------------------------------- |
| `roundLimitTicks`  | 11250   | 90 s **[tune]**; 0 means no limit                              |

The hearing radii (section 9):

| Sound                         | Hearing radius **[tune]** |
| ----------------------------- | ------------------------- |
| Weapon fire                   | 800                       |
| Footstep, landing             | 400                       |
| Jump              | 400                       |
| Jump pad, skill use | 600                     |

The footstep distance (section 6):

- A `Footstep` event is emitted for every 96 units **[tune]** that a player travels on the ground at a horizontal speed above 160, the walk speed. Travel while walk is held or while the player is crouched does not count, at any speed, so walking and crouching are silent.

The "in a fight" time (section 9):

- Every bot knows the position, health and "in a fight" state of its living teammates, through walls. A player is in a fight for 2 s **[tune]** after it deals or takes damage. Enemy information is not shared between bots. There is no minimap.

The lane post share (section 9):

- The post of a lane is the point at 70 % **[tune]** of the team's shortest path from its spawn index 0 to the lane's target (section 7).

The escort radius (section 9):

- On the human's team, the bot in the lowest slot is the escort. It gets no lane. Its lane-post goal is replaced by "follow the human" with the same score, for the whole round: it moves until it is within 256 units **[tune]** of the human, then holds. The other bots of that team are placed by the row for the bots that are left. When the human is dead, the escort acts like any other bot.

The bot thresholds 0.02 and 900 (section 9):

- When the weapon's `spreadMove` is above 0.02 **[tune]**, the bot stops before firing: it releases the movement keys and fires only while its horizontal speed is at most 80, the speed with no penalty. Otherwise it fires while it strafes, changing direction every 0.4–1.2 s. A bot never presses the walk button in v1.
- The bot zooms when the target is beyond 900 units **[tune]** and the bot stands still.

### Final values

The owner closed the gate on 2026-12-31 with the current values (decision 667). No value changed: the final values are the values under "Values to try" above. PLAN holds them already, so PLAN does not change for this gate.

## Test scenarios

none

## Acceptance checks

- [x] [manual] The slot-order measurement of section 8 is in the ticket: in 20 headless matches at equal difficulty with seeds 1 to 20, team A wins 14 or fewer, or a new ticket for the tick order exists.
  - Command: `build/release/project341 --headless --seed 1 --skill 3 --ticks 4000000`.
  - Pass: the first 20 letters of `winners` hold 14 or fewer `a`. With fewer than 20 letters, run again with more ticks.
- [x] [owner] OWNER CHECK: 5v5 with the base weapon only is fun, and difficulty 3 is a fair and believable opponent.

Closed by the owner on 2026-12-31 with the current values (decision 667). The text below is the guide for the play sessions.

OWNER: Build in release: `cmake --preset release`, then `cmake --build --preset release`. This gate has no Windows checklist (decision 188). To play on Windows, run both commands from the "x64 Native Tools Command Prompt for VS 2022" (`docs/BUILDING.md`).

OWNER: What the build has. Claude read this from the code and did not see the game.

- You are slot 0, `Player 1`, team A (blue). Bots fill the nine other slots. `--skill K` sets the difficulty of both teams. `--skill-a K` and `--skill-b K` set one team.
- Your escort is slot 1, `Player 2`.
- Keys: W, A, S and D move. Space jumps. Left Ctrl crouches. Left Shift walks. The left mouse button fires. R reloads. Hold Tab for the scoreboard. F1 opens the debug overlay and frees the pointer. Alt+Enter toggles fullscreen. There is no pause and no Esc yet: close the window to quit.
- Every match without `--seed` is different. Add `--seed 1` to start with the same seed again.
- There are no characters, no skills, no zoom and no signature weapons yet.

OWNER: Session 1, one full match at difficulty 3. macOS: `./build/release/project341 --skill 3`. Windows: `build\release\project341.exe --skill 3`. Seven round wins end the match. With ten bots, a match took about 9 minutes and a round about 47 s on average.

1. The opponent. Judge the reaction (320 ms), the aim, the bursts of 7 shots and the pause of 0.3 s between them. A bot stands while it shoots the base weapon, and strafes while it reloads in a fight (decision 402).
2. The round plan. The bots take lane posts at the start. A lane post ends at the first contact or at the zone unlock (decision 424). Judge whether the rounds differ and whether the bots play the zone after 30 s.
3. The escort. `Player 2` follows you and holds within 256 units. While it stands and knows of no enemy, it looks where you look. Walk through a lane, stop, turn back, and jump onto a ledge.
4. Teammates that block the way. Run at a teammate in a door, on a ramp and in the spawn room. It steps out of your path at right angles. When you stand still, it does not move away. Also watch two bots that meet in a door: decision 431, a RULE CHANGE that waits for your review, changed how they pass each other.
5. The team display. The left side lists the health of your four teammates, and a dead one is grey. A marker with the name stands over each living teammate, through walls.
6. Spectating. Let an enemy kill you. The view goes to the escort, or to the next living teammate when the escort is dead. The left mouse button shows the next teammate. Space switches the fast-forward (4 times) on and off, and it ends with the round. A line names the watched player and the two keys. At the next round start you are back in your own view, and it faces as the spawn point does.
7. Sound direction. Stand still and listen to steps and shots to the left, to the right, in front and behind, near and far. Use headphones. The sounds of the watched player have no direction (decision 319).

OWNER: Session 2, difficulty 1. macOS: `./build/release/project341 --skill 1 --rounds 2`. Windows: `build\release\project341.exe --skill 1 --rounds 2`. Two round wins end the match, so it has two or three rounds that give a point. Judge whether a beginner can win.

OWNER: Session 3, difficulty 5. macOS: `./build/release/project341 --skill 5 --rounds 2`. Windows: `build\release\project341.exe --skill 5 --rounds 2`. Judge whether the bots are hard and still believable.

OWNER: Session 4, the navigation graph (decision 346). macOS: `./build/release/project341 --bots 0`. Windows: `build\release\project341.exe --bots 0`. You are alone, and no round ends. Press F1 and tick "navigation graph" in the "Debug" window. The lines show only while the overlay is open, and the mouse does not turn the view then. So close the overlay to turn, and open it again. Green is walk, blue is jump, orange is drop and pink is the jump pad. No line may pass through a wall. The graph has 6423 nodes and 47039 links, so the frame rate can fall while it shows.

OWNER: The Windows result of the T22 match test. The code of T22 to T24 is not on `origin/main` yet, so no Windows run of it exists. After your push, `gh run list --branch main --workflow windows.yml --limit 1` gives the run ID, and `gh run view <run ID> --log` holds the line `team A won N of 20 matches` in the log of the release job (decision 420). Write N under "Results". On the Mac N is 20.

OWNER: The values. All of them are compiled in: name the variant, and Claude changes the number, builds and tells you to start the game again.

- the goal scores, the 4 s of "help a teammate" and the escort radius: `src/bots/bot.h`
- the difficulty table: `kDifficultyRows` in `src/bots/gunner.cpp`
- the round plan rows: `kRowsFor1` to `kRowsFor5` in `src/bots/bot_team.cpp`
- the "in a fight" time and the lane post share: `src/bots/bot_team.h`
- the hearing radii: `src/bots/perception.h`
- the threshold 0.02: `kStopSpreadMove` in `src/bots/gunner.h`
- the zone times and the round limit: `src/sim/match_config.h`
- the footstep distance: `kFootstepDistance` in `src/sim/world_state.h`
- the threshold 900 is not in the code: bots do not zoom yet (decision 419), so this gate cannot try it.
- the skill use column of the difficulty table and the goal "Retreat to teammates" need skills, so this gate cannot try them either.
- `kSightGapTicks`, `kBurstPauseTicks` and `kFireAngle` in `src/bots/gunner.h` are also `[tune]` (decisions 398, 400 and 401). They are not in the list above, and you can try them here.

When you name the final values, Claude writes them under "Final values" and into PLAN 6, 8 and 9, after `ctest --preset release` passes with them. A change of behaviour is not a `[tune]` change. It needs a new ticket and a change of PLAN by your answer.

## Results

Run on the development Mac on 2026-12-29, in a night run, branch `T25-gate-bots` at commit `e0232b1` (equal to the local `main`). Windows not verified.

- The dependencies T18, T19, T20, T21, T22, T23 and T24 have the status `done`.
- This gate changed no file under `src`, `tests`, `tools` or `assets`, so it has no `plan.md`.
- `cmake --preset release` and `cmake --build --preset release` gave exit 0, with no compiler warning. `ctest --preset release -j 6` gave `100% tests passed out of 548`. The match test of T22 printed `team A won 20 of 20 matches`.
- **The slot-order measurement passes: team A won 8 of the 20 matches with the seeds 1 to 20.** The limit is 14, so no ticket for the tick order is needed. The command of the check gave exit 0 after 6 min 14 s, with this report:

```
ticks=4000000
hash=258037fe35463a31
matches=60
winners=bbbababababaabbbbabaabbbbaaaaabbbbabbabbbbbbbababbbabaabbbbb
rounds_a=315
rounds_b=366
draws=0
kills_a=2347
kills_b=2571
stuck=222
invalid=0
tick_ms_p50=0.01
tick_ms_p99=0.36
tick_ms_max=3.31
```

- For the owner: over all 60 matches of that run team A won 21 and team B 39, so the slot order gives team A no visible advantage. A fair game gives a split of 39 to 21 or wider, for either team, in about 3 % of the cases. The check does not cover an advantage of team B, and the cause is not known. The map sides are one candidate: they are balanced but not equal, and team A starts on side 0. Nothing was changed for it.
- Shorter runs for the session notes, seed 1: difficulty 1 with `--rounds 2` and 150,000 ticks gave 21 rounds (about 57 s each), and difficulty 5 with the same flags gave 27 rounds (about 44 s each). Both had `invalid=0`.
- Claude did not open the window: the sandbox of Claude has no display. No item of the checklist was tried.
- Windows: not verified. `gh run list` failed in the sandbox of Claude with a certificate error (`x509: OSStatus -26276`).
- The OWNER CHECK: closed by the owner on 2026-12-31 with the current values (decision 667). Claude saw no play session. `ctest --preset release -j 12` passed on the same code on 2026-12-31: 1053 tests, 0 failed. The open points of this gate that the owner did not name stay as the game has them.
