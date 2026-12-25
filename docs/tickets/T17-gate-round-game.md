# T17 Gate: round game

Status: todo
Depends on: T10, T11, T12, T13, T14, T15, T16
Read: PLAN sections 8, 10

## Do

### Checklist

- shooting idle players at rest, while moving and in the air
- recoil
- reload
- head, body and leg hits are easy to read
- freeze, round end and the zone display are clear
- sound direction is clear and nothing is irritating

### Values to try

the base weapon row, the crouch spread factor, the freeze and round-end times.

Current numbers, copied from PLAN:

The base weapon row (section 8):

| Column                                                   | Meaning                                                                                 | Base weapon **[tune]** |
| -------------------------------------------------------- | --------------------------------------------------------------------------------------- | ---------------------- |
| `kind`                                                   | `Hitscan`, `Penetrating`, `Projectile`, `Beam` or `Charge`                              | `Hitscan`              |
| `damage`                                                 | damage of one hit, before falloff and the zone multiplier                               | 20                     |
| `fireInterval`                                           | ticks between two shots                                                                 | 12                     |
| `falloffStart`, `falloffEnd`, `falloffMin`               | distance where damage starts to drop, distance where it stops, and the factor from there on **[draft D17]** | 1024, 2048, 0.6 |
| `pelletCount`                                            | traces per shot                                                                         | 1                      |
| `projectileSpeed`                                        | units per second, `Projectile` only                                                     | –                      |
| `gravity`                                                | the projectile falls with gravity 800                                                   | –                      |
| `splashRadius`                                           | 0 means no splash                                                                       | 0                      |
| `knockback`                                              | speed added per point of damage                                                         | 0                      |
| `magazine`                                               | shots in a full magazine                                                                | 30                     |
| `reloadTicks`                                            | ticks for one reload                                                                    | 250                    |
| `reserve`                                                | spare shots at round start; −1 means infinite **[draft D18]**                               | −1                     |
| `headMultiplier`                                         | 1.0 switches headshots off                                                              | 2.0                    |
| `legMultiplier`                                          |                                                                                         | 0.85                   |
| `spreadStill`, `spreadMove`, `spreadAir`                 | see "Spread"                                                                            | 0.003, 0.045, 0.06     |
| `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover` | degrees per shot, degrees per shot, degrees, degrees per second                         | 0.9, 0.3, 5, 5         |
| `zoomFov`, `spreadZoomed`                                | horizontal field of view while zoomed (0 means no zoom), and the spread that replaces `spreadStill` | 0, –       |
| `botRangeMin`, `botRangeMax`                             | distance range in which a bot uses this weapon (section 9)                              | –                      |

The crouch spread factor (section 8):

- Crouched and grounded: the total spread is multiplied by 0.8 **[tune]**.

The freeze and round-end times (section 8):

| Field              | Default | Meaning                                                                    |
| ------------------ | ------- | -------------------------------------------------------------------------- |
| `freezeTicks`      | 375     | 3 s **[tune]**; 0 means no freeze phase                                    |
| `roundEndTicks`    | 375     | 3 s **[tune]** **[draft D31]**                                                 |

### Final values

## Test scenarios

none

## Acceptance checks

- [ ] [owner] OWNER CHECK: the base weapon feels right, and a round is easy to follow.

OWNER: build and run the tests on the Windows PC with `docs/BUILDING.md`, and report the result.

## Results

_commands run, output summary, commit_
