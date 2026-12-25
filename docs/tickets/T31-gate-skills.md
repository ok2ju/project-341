# T31 Gate: skills

Status: todo
Depends on: T26, T27, T28, T29, T30
Read: PLAN sections 8, 14

## Do

### Checklist

- matches with Bolt and with Mast
- every skill used by the owner
- a look at how the bots use the skills
- both signature weapons

### Values to try

the skill rows and the signature weapon rows of Bolt and Mast, the shield cap, the zoom-in time, the switch time.

Current numbers, copied from PLAN:

The skill rows and the signature weapon rows of Bolt and Mast (section 14):

**Bolt [tune]**

| Skill      | Delivery    | Effect    | Input   | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`)  | Effect kind |
| ---------- | ----------- | --------- | ------- | -------- | -------- | ----- | ------ | ------ | ------------------------- | ----------- |
| Dash       | `view`      | impulse   | pressed | 750      | 0        | –     | –      | 500    | `engage` (200, 700)       | burst       |
| Slow field | `aim_point` | slow area | pressed | 3125     | 625      | 1024  | 160    | 0.5    | `enemy_group` (2, 300)    | area volume |
| Guard      | `self`      | shield    | pressed | 3125     | 750      | –     | –      | 35     | `fight_start` (600)       | tint        |

**Mast [tune]**

| Skill | Delivery   | Effect         | Input   | Cooldown | Duration | Range | Angle | Amount | Bot trigger (`t1`, `t2`)   | Effect kind |
| ----- | ---------- | -------------- | ------- | -------- | -------- | ----- | ----- | ------ | -------------------------- | ----------- |
| Float | `self`     | gravity factor | pressed | 1000     | 375      | –     | –     | 0.4    | `engage` (300, 1200)       | tint        |
| Shove | `cone`     | knockback      | pressed | 2500     | 0        | 384   | 30    | 500    | `cover_retreat` (60, 350)  | burst       |
| Mend  | `aim_ally` | heal over time | pressed | 3125     | 480      | 768   | 15    | 40     | `ally_low` (60, 768)       | beam        |

**Signature weapons of Bolt and Mast [tune]**

| Column                                                   | Bolt: scatter gun | Mast: long rifle |
| -------------------------------------------------------- | ----------------- | ---------------- |
| `kind`                                                   | `Hitscan`         | `Hitscan`        |
| `damage`                                                 | 13                | 80               |
| `fireInterval`                                           | 100               | 150              |
| `falloffStart`, `falloffEnd`, `falloffMin`               | 256, 768, 0.25    | 8192, 8192, 1    |
| `pelletCount`                                            | 8                 | 1                |
| `splashRadius`, `knockback`                              | 0, 0              | 0, 0             |
| `magazine`, `reloadTicks`, `reserve`                     | 5, 300, 10        | 5, 375, 10       |
| `headMultiplier`, `legMultiplier`                        | 1.5, 0.85         | 2.0, 0.85        |
| `spreadStill`, `spreadMove`, `spreadAir`                 | 0.05, 0.01, 0.02  | 0.02, 0.08, 0.12 |
| `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover` | 3, 0.5, 6, 8      | 4, 1, 8, 10      |
| `zoomFov`, `spreadZoomed`                                | 0, –              | 30, 0            |
| `botRangeMin`, `botRangeMax`                             | 0, 400            | 900, 8192        |

The shield cap (section 8):

- Protect skills add shield points: a separate pool, absorbed before health, at most 50 per player **[tune]**. Shield points expire with the skill that gave them. Heals restore health up to 100.

The zoom-in time (section 8):

- The simulation owns the zoom state. Zoom is active when the weapon has `zoomFov`, the bit is set, no reload and no switch is running, and the zoom-in time of 25 ticks **[tune]** has passed.

The switch time (section 8):

- Switching takes 50 ticks **[tune]**, the same for all weapons. The weapon cannot fire during the switch. The simulation never switches weapons by itself.

### Final values

## Test scenarios

none

## Acceptance checks

- [ ] [owner] OWNER CHECK: both characters are fun, their skills are easy to read, and the bots use them sensibly.

OWNER: build and run the tests on the Windows PC with `docs/BUILDING.md`, and report the result.

## Results

_commands run, output summary, commit_
