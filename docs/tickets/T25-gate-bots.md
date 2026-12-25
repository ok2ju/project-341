# T25 Gate: bots

Status: todo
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
| Take a lane post           | 0.5 from round start until first contact                      | the bot's post                            |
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

## Test scenarios

none

## Acceptance checks

- [ ] [manual] The slot-order measurement of section 8 is in the ticket: in 20 headless matches at equal difficulty with seeds 1 to 20, team A wins 14 or fewer, or a new ticket for the tick order exists.
  - Command: `build/release/project341 --headless --seed 1 --skill 3 --ticks 4000000`.
  - Pass: the first 20 letters of `winners` hold 14 or fewer `a`. With fewer than 20 letters, run again with more ticks.
- [ ] [owner] OWNER CHECK: 5v5 with the base weapon only is fun, and difficulty 3 is a fair and believable opponent.

OWNER: build and run the tests on the Windows PC with `docs/BUILDING.md`, and report the result.

## Results

_commands run, output summary, commit_
