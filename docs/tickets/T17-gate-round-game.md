# T17 Gate: round game

Status: done
Depends on: T10, T11, T12, T13, T14, T15, T16
Read: PLAN sections 5, 8, 10

## Do

### Checklist

- shooting idle players at rest, while moving and in the air
- recoil
- reload
- head, body and leg hits are easy to read
- tracers, the hit flash, the weapon view and the crosshair
- freeze, round end and the zone display are clear
- no sound is irritating

### Values to try

the base weapon row, the crouch spread factor, the freeze and round-end times, the head box and the leg split.

Current numbers, copied from PLAN:

The base weapon row (section 8):

| Column                                                   | Meaning                                                                                 | Base weapon **[tune]** |
| -------------------------------------------------------- | --------------------------------------------------------------------------------------- | ---------------------- |
| `kind`                                                   | `Hitscan`, `Penetrating`, `Projectile`, `Beam` or `Charge`                              | `Hitscan`              |
| `damage`                                                 | damage of one hit, before falloff and the zone multiplier                               | 20                     |
| `fireInterval`                                           | ticks between two shots                                                                 | 12                     |
| `falloffStart`, `falloffEnd`, `falloffMin`               | distance where damage starts to drop, distance where it stops, and the factor from there on | 1024, 2048, 0.6 |
| `pelletCount`                                            | traces per shot                                                                         | 1                      |
| `projectileSpeed`                                        | units per second, `Projectile` only                                                     | –                      |
| `gravity`                                                | the projectile falls with gravity 800                                                   | –                      |
| `splashRadius`                                           | 0 means no splash                                                                       | 0                      |
| `knockback`                                              | speed added per point of damage                                                         | 0                      |
| `magazine`                                               | shots in a full magazine                                                                | 30                     |
| `reloadTicks`                                            | ticks for one reload                                                                    | 250                    |
| `reserve`                                                | spare shots at round start; −1 means infinite                               | −1                     |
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
| `roundEndTicks`    | 375     | 3 s **[tune]**                                                 |

The head box and the leg split (section 5):

| Volume   | Standing                       | Crouched                      |
| -------- | ------------------------------ | ----------------------------- |
| Head box | min (−7, −7, 18), max (7, 7, 32) **[tune]** | min (−7, −7, 2), max (7, 7, 16) |
| Leg split | Z = −2 **[tune]**             | Z = −18                       |

### Final values

The starting values, with no change (decision 331):

- the base weapon row: the row of PLAN section 8 as it is
- the crouch spread factor: 0.8
- `freezeTicks`: 375
- `roundEndTicks`: 375
- the head box, standing: min (−7, −7, 18), max (7, 7, 32)
- the leg split, standing: Z = −2
- `kMaxKillFeedRows` 5, `kKillFeedTicks` 625 and `kHitMarkerTicks` 25 (decision 306)
- `kSoundMinDistance` 128, `kSoundMaxDistance` 2048 and `kMaxVoices` 32 (decision 323)

## Test scenarios

none

## Acceptance checks

- [x] [owner] OWNER CHECK: the base weapon feels right, and a round is easy to follow.

OWNER: Build `main` in release: `cmake --preset release`, then `cmake --build --preset release`. This gate has no Windows checklist (decision 188). To play on Windows, run both commands from the "x64 Native Tools Command Prompt for VS 2022" (`docs/BUILDING.md`).

OWNER: What the build has and does not have. Claude read all of this from the code and did not run the game.

- The match has 10 players. You are slot 0, `Player 1`, team A (blue), in the west spawn room, and you face east. There are no bots yet: the 9 other players never move and never fire. So you cannot die, and team B cannot win a round.
- There is no friendly fire (PLAN 8): shots pass through the teammates. The targets are the five players of team B in the east spawn room. They face east, so you see their backs first.
- Keys: W, A, S and D move. Space jumps. Left Ctrl crouches. Left Shift walks. The left mouse button fires. R reloads. F1 opens the debug overlay, and Alt+Enter toggles fullscreen. There is no pause, no Esc and no scoreboard on Tab yet: close the window to quit.
- F1 frees the pointer, so you cannot aim or fire while the overlay is open. While it is open, a yellow wire box marks every other living player through the walls.

OWNER: Session 1, the weapon. macOS: `./build/release/project341`. Windows: `build\release\project341.exe`. The map is `arena01`, and 7 round wins end the match.

1. At rest. Stand still and fire single shots, then hold the button for a full magazine. The crosshair gap follows the spread. The view climbs 0.9 degrees per shot up to 5 degrees and comes back at 5 degrees per second.
2. Crouched. Hold Left Ctrl and fire: the spread is 0.8 times the standing spread.
3. While moving. Fire while you run, then while you walk with Left Shift. The spread grows between the speeds 80 and 320.
4. In the air. Fire during a jump, and during a flight from the jump pad in the middle of the north lane.
5. Reload. Press R, or fire with an empty magazine. The reload takes 250 ticks (2 s), the magazine has 30 shots and the reserve is infinite. The build has no reload sound and no reload display, the weapon view does not move, and the ammo number keeps the old count until the reload ends.
6. Hit zones. Inside 1024 units a head hit gives 40, a body hit 20 and a leg hit 17, so a kill takes 3 head hits, 5 body hits or 6 leg hits. The hit marker is red for a head hit and white for a body hit and for a leg hit. The hit sound is the same for all three. Only the kill feed names the zone, and only for the last hit: `Player 1 > Player 6 (head)`, `(body)` or `(legs)`. Judge whether that is enough for "head, body and leg hits are easy to read".
7. The head box and the leg split. The game does not draw them. The head part of the model sits where the head box is (PLAN 10). Aim at the edges of the head and at the line between the body and the legs, on a standing target only: an idle player never crouches. Count the hits to a kill.
8. Falloff. From more than 2048 units a body hit gives 12, so a kill takes 9 body hits. The west and east spawn rooms are 3840 units apart.
9. Tracers, hit flash, weapon view and crosshair. The tracer is pale yellow and lasts 6 ticks. A white flash at the hit point lasts 12 ticks. A wall hit gives sparks, and a death gives one burst in the team colour. The weapon view is three boxes at the lower right.
10. Kill feed and hit marker (decision 306). The feed shows at most 5 rows, each for 5 s. The hit marker stays for 0.2 s.
11. Sound. These play: the shot, the hit, the death, the footstep, the jump, the landing, the jump pad, the zone unlock, the round start and the round end. The master volume is fixed at 80 %. Your own sounds have no position, so the death of an enemy is the only sound that shows the distance values (decision 323). The direction of a sound belongs to T25 (decision 143).

OWNER: Session 2, the round. macOS: `./build/release/project341 --rounds 3`. Windows: `build\release\project341.exe --rounds 3`. Three round wins end the match.

1. Freeze. For 3 s you can turn, and you cannot move or fire. The countdown stands in the place of the round timer and has no label. The round-start sound plays when the freeze ends.
2. Round 1, the time limit. Hurt nobody and stay out of the zone for 90 s. The banner shows `DRAW`. A draw gives no point.
3. Round 2, elimination. Kill all five. The banner shows `TEAM A WINS THE ROUND`. During the 3 s of the round end you can move, and you cannot fire. Then every player is back with full health and a full magazine.
4. Round 3, the zone. Leave at least one enemy alive. The zone is the room in the centre of the map. The zone display shows `LOCKED` with a countdown for 30 s, then `OPEN`, and the unlock sound plays. Stand in the zone alone for 10 s: the display shows the team name and a percentage for each team. The zone volume in the world never changes its look.
5. Round 4, the other side. The score is 2 : 0, so the teams swap sides: you start in the east spawn room. The view keeps the direction it had at the end of round 3. Hurt one enemy and wait 90 s: team A has more health and wins at the time limit. Or kill all five.
6. Match end. The scoreboard replaces the HUD and shows `TEAM A WINS`. This state is final: close the window.

OWNER: The values. Every value of this gate is compiled in. The F1 overlay has the windows "Debug" and "Movement" only, and "crouch factor" there is the crouch speed, not the crouch spread. So name the variant, and Claude changes the number, builds and tells you to start the game again.

- the base weapon row: `kWeapons` in `src/sim/weapon.cpp`
- the crouch spread factor: `src/sim/weapon.h`
- `freezeTicks` and `roundEndTicks`: `src/sim/match_config.h`
- the head box and the leg split: `src/sim/world_state.h`. The crouched values are the standing values minus 16, so they follow.
- `kMaxKillFeedRows` 5, `kKillFeedTicks` 625 and `kHitMarkerTicks` 25 (decision 306): `src/ui/hud.h`
- `kSoundMinDistance` 128, `kSoundMaxDistance` 2048 and `kMaxVoices` 32 (decision 323): `src/audio/audio.h`

When you name the final values, Claude writes them under "Final values" and into PLAN 5 and 8, after `ctest --preset release` passes with them. A change of behaviour is not a `[tune]` change: for example a marker colour or a sound for a leg hit, a reload sound or a reload display. It needs a new ticket and a change of PLAN by your answer.

## Results

Run on the development Mac on 2026-12-28, branch `T17-gate-round-game` at commit `b6f545f` (equal to `main`).

- The dependencies T10, T11, T12, T13, T14, T15 and T16 have the status `done`.
- This ticket has no `[test]` and no `[manual]` check, so it has no `plan.md` and no code.
- `cmake --preset release` and `cmake --build --preset release` gave exit 0. The build was incremental, and its log has no warning line. `ctest --preset release` gave `100% tests passed out of 321`. The owner can start `build/release/project341` on the Mac as it is.
- Claude did not open the window: the sandbox of Claude has no display. No item of the checklist was tried.
- Windows: not verified. Claude could not read the Windows CI run of `main`: `gh run list` failed in the sandbox of Claude with a certificate error (`x509: OSStatus -26276`). The owner can read it with `gh run list --branch main --workflow windows.yml --limit 1`.

OWNER CHECK, reported by the owner on 2026-12-28. The owner closed the gate (decision 331).

- The owner's answer: "Gate passed, no changes". Both sessions were played and the checklist passes. The owner did not say on which system.
- The owner named no variant to try, so no value changed and no file under `src`, `tools` or `assets` changed. The run of `ctest --preset release` above is the run with the final values.
- No value of PLAN changed, and the values keep the mark `[tune]`.
- The owner accepted the build as the session notes describe it: a leg hit has the marker and the sound of a body hit, and a reload has no sound and no display.
