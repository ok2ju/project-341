# T09 Gate: movement

Status: todo
Depends on: T04, T05, T06, T07, T08
Read: PLAN sections 4, 6, 7

## Do

### Checklist

- mouse feel
- walking, strafe-jumping, both ramps and the jump pad
- walk
- running into idle players
- a boost from a teammate's head onto the block of `boost01`, started with `--map boost01 --team-size 2`
- an attempt to reach the south shelf from the south catwalk
- the layout of `arena01` in TrenchBroom and in the game, which closes draft D15

### Values to try

`pm_autohop`, `pm_aircontrol`, the walk speed factor, the layout of `arena01`, the 5 % limit of the measured rules.

Current numbers, copied from PLAN:

`pm_autohop`, `pm_aircontrol` and the walk speed factor (section 6):

| Constant                          | Value                       |
| --------------------------------- | --------------------------- |
| Hold to keep jumping `pm_autohop` | false **[tune]**            |
| Extra air control `pm_aircontrol` | 0 **[tune]**, 150 is strong |
| Walk speed factor                 | 0.5 **[tune]**              |

The layout of `arena01` (section 7):

The tables under "The map: `arena01`" in PLAN section 7. They are draft D15 until this gate closes it.

The 5 % limit of the measured rules (section 7):

| Rule                                                                                                              | Value                |
| ----------------------------------------------------------------------------------------------------------------- | -------------------- |
| Difference between the two sides, for the shortest path from spawn index 0 to the zone and to each lane point     | at most 5 % **[tune]** |

### Final values

## Test scenarios

none

## Acceptance checks

- [ ] [owner] OWNER CHECK: the mouse feels direct on macOS and Windows, and everything on the checklist feels right.

OWNER: build and run the tests on the Windows PC with `docs/BUILDING.md`, and report the result.

## Results

_commands run, output summary, commit_
