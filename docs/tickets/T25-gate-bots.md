# T25 Gate: bots

Status: todo
Depends on: T18, T19, T20, T21, T22, T23, T24
Read: PLAN sections 8, 9

## Do

### Checklist

- full matches of 5v5 at difficulty 1, 3 and 5
- the escort
- teammates that block the way
- spectating after death

### Values to try

the goal scores, the difficulty table, the round plan rows, the zone times, the round limit, the hearing radii.

Current numbers, copied from PLAN:

The goal scores (section 9):

| Goal **[draft D42]**           | Score **[tune]**                                              | Target                                    |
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
| `zoneWinTicks`     | 1250    | 10 s **[tune]**; 0 switches the zone off **[draft D29]**                       |

The round limit (section 8):

| Field              | Default | Meaning                                                                    |
| ------------------ | ------- | -------------------------------------------------------------------------- |
| `roundLimitTicks`  | 11250   | 90 s **[tune]**; 0 means no limit **[draft D30]**                              |

The hearing radii (section 9):

| Sound                         | Hearing radius **[tune]** |
| ----------------------------- | ------------------------- |
| Weapon fire                   | 800                       |
| Footstep, landing             | 400                       |
| Jump **[draft D39]**              | 400                       |
| Jump pad, skill use **[draft D40]** | 600                     |

### Final values

## Test scenarios

none

## Acceptance checks

- [ ] [owner] OWNER CHECK: 5v5 with the base weapon only is fun, and difficulty 3 is a fair and believable opponent.

OWNER: build and run the tests on the Windows PC with `docs/BUILDING.md`, and report the result.

## Results

_commands run, output summary, commit_
