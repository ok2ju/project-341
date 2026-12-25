# T43 Gate: release

Status: todo
Depends on: T36, T37, T38, T39, T40, T41, T42
Read: PLAN sections 1, 10, 15

## Do

### Checklist

- the Windows zip on a PC with no developer tools
- the macOS app zip on the development Mac
- a full match from the menu through the draft
- every settings screen
- the benchmark on the owner's Windows PC

### Values to try

the light list, the quality levels, the draft weights.

Current numbers, copied from PLAN:

The light list:

None in PLAN yet. T39 lists the lights, the owner approves the list, and it is then added to PLAN section 7 and copied here.

The quality levels (section 10):

| Setting             | Range                               | Default       |
| ------------------- | ----------------------------------- | ------------- |
| Quality             | low, high                           | high          |

The draft weights (section 14):

- One data row per character: `id`, `codeName`, `signatureWeapon`, `movementSkill`, `controlSkill`, `protectSkill`, `draftWeight` (default 1.0) and the box table of its model (section 10).

### Final values

## Test scenarios

none

## Acceptance checks

- [ ] [owner] OWNER CHECK: both zips run, the benchmark prints a `frame_ms_p99` at or under 4.17 on the owner's Windows PC, players stay easy to see everywhere, and the draft and menus are clear.

OWNER: build and run the tests on the Windows PC with `docs/BUILDING.md`, and report the result.

## Results

_commands run, output summary, commit_
