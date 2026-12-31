# T33 Gate: roster of 6

Status: done
Depends on: T32
Read: PLAN sections 8, 14

## Do

### Checklist

- three rounds with each new character
- every new skill and weapon

### Values to try

the rows of the four new characters.

Current numbers, copied from the section "Night design (owner review pending)" of T32. PLAN 8 and 14 hold them since 2026-12-31 (decision 667). Every number is **[tune]**.

#### Skill rows

Every row has `input` = pressed. A dash is 0 in the code, and so is a column that a table leaves out. The three rows of a character are its Movement, its Control and its Protect skill, in this order.

The new rows go behind the old ones, in this order: Kite, Wren, Flint and Moss are the characters 2 to 5, their weapons are 3 to 6 and their skills are 6 to 17. Each `draftWeight` is 1.0, the default. Reason: an ID is the index of a row and is part of the state hash.

**Kite [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Tether | `aim_point` | tether | 1000 | 125 | 800 | – | 700 | `traverse` (800, 300) | beam | 0.25, 0.9, 0.75 |
| Smoke | `aim_point` | vision cloud | 3125 | 750 | 1024 | 160 | – | `cover_retreat` (60, 900) | area volume | 0.4, 0.42, 0.46 |
| Brace | `self` | damage reduction | 3125 | 625 | – | – | 0.25 | `fight_start` (1200) | tint | 0.8, 0.8, 0.85 |

- Tether: 700 units per second for 1 s covers nearly the whole range. The cooldown is the longest one allowed for Movement (8 s), because no other skill moves a player so far.
- Smoke: a radius of 160 on the floor covers a lane gap of 128 and stands higher than a player. 6 s is enough to cross or to leave a lane.
- Brace: 0.25 is exact in binary, so the rounding of step 4 gives no surprise. Against the base weapon it is worth 7 body hits in place of 5, the same as Guard. One head hit of the long rifle still deals 120 and kills.

**Wren [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Lift | `up` | impulse | 875 | 0 | – | – | – | 450 | `traverse` (800, 400) | burst | 0.75, 1.0, 0.95 |
| Blast | `around_self` | knockback | 2500 | 0 | – | 256 | – | 500 | `cover_retreat` (60, 240) | burst | 1.0, 0.45, 0.6 |
| Cover | `aim_ally` | shield | 2500 | 750 | 768 | – | 15 | 30 | `ally_in_fight` (768) | beam | 1.0, 0.95, 0.55 |

- Lift: from the ground it rises 126 units. Right after a jump it rises about 320, so the south shelf is easy and the north shelf is just possible, as PLAN 7 says for a Movement skill.
- Blast: the push of Shove, all around and at a shorter reach. `t2` is under the radius, so the visible enemy is always inside.
- Cover: 30 points, a little under the 35 of Guard, because Wren gives them without a risk to itself. Range and angle are those of Mend.

**Flint [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Sprint | `self` | speed factor | 1000 | 375 | – | – | 1.4 | `traverse` (800, 400) | tint | 0.95, 1.0, 0.3 |
| Drag | `aim_point` | pull | 3125 | 0 | 1024 | 240 | 600 | `enemy_group` (2, 240) | beam | 0.8, 0.2, 0.75 |
| Rally | `around_self` | heal over time | 3750 | 360 | – | 320 | 30 | `ally_low` (60, 290) | tint | 0.5, 1.0, 0.65 |

- Sprint: 448 units per second for 3 s gains about 380 units, close to a strafe-jump (447.6 in PLAN 6).
- Drag: a grounded player without keys slides about 90 units, so a group ends inside the splash of the lobber. That is the combination of this character.
- Rally: it reaches the whole team, so it gives less than the 40 of Mend and has the longest cooldown allowed for Protect. `t2` counts from the eye and the radius from the origin, 26 units lower, so 290 is always inside 320.

**Moss [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | `triggerTicks` | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Hop | `back` | impulse | 750 | 0 | – | – | 500 | – | `escape` (50) | burst | 0.6, 0.9, 0.4 |
| Snare | `aim_point` | slow trigger | 3125 | 2500 | 768 | 128 | 0.5 | 250 | `zone_deny` (768) | area volume | 0.45, 0.55, 0.2 |
| Canopy | `aim_point` | shield | 3125 | 750 | 768 | 200 | 25 | – | `ally_in_fight` (700) | tint | 0.95, 0.9, 0.75 |

- Hop: the numbers of Dash, in the other direction.
- Snare: it waits 20 s, less than its cooldown, so one player never has two. The factor is that of Slow field. The centre of the zone of `arena01` is inside the cover, so the ray stops at the cover. With a radius of 128, decision 547 still allows the use from most directions.
- Canopy: 25 points, the smallest shield, because it can reach the whole team.

`triggerTicks` is a new column of the skill row: how long the slow lasts after the trigger fires. Reason: `durationTicks` already is the wait, and a **[tune]** value belongs in the row. It is 0 for every other effect.

#### Signature weapons

A dash is a column that the weapon does not use.

| Column | Kite: rail | Wren: launcher | Flint: lobber | Moss: lance |
| --- | --- | --- | --- | --- |
| `kind` | `Penetrating` | `Projectile` | `Projectile` | `Beam` |
| `damage` | 55 | 60 | 80 | 3 |
| `fireInterval` | 60 | 45 | 90 | 1 |
| `falloffStart`, `falloffEnd`, `falloffMin` | 8192, 8192, 1 | 8192, 8192, 1 | 8192, 8192, 1 | 8192, 8192, 1 |
| `pelletCount` | 1 | 1 | 1 | 1 |
| `projectileSpeed` | – | 1100 | 950 | – |
| `gravity` | no | no | yes | no |
| `splashRadius`, `knockback` | 0, 0 | 140, 2.5 | 180, 2.5 | 0, 0 |
| `beamRange` | – | – | – | 320 |
| `magazine`, `reloadTicks`, `reserve` | 6, 300, 12 | 5, 300, 10 | 4, 300, 8 | 100, 300, 300 |
| `headMultiplier`, `legMultiplier` | 1.5, 0.85 | 1, 1 | 1, 1 | 1, 1 |
| `spreadStill`, `spreadMove`, `spreadAir` | 0, 0.04, 0.08 | 0, 0.01, 0.02 | 0, 0.01, 0.02 | 0, 0, 0 |
| `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover` | 3, 0.5, 6, 8 | 2, 0.5, 5, 8 | 3, 0.5, 6, 8 | 0, 0, 0, 0 |
| `zoomFov`, `spreadZoomed` | 0, – | 0, – | 0, – | 0, – |
| `botRangeMin`, `botRangeMax` | 1000, 8192 | 250, 1000 | 300, 800 | 0, 300 |

#### Open points of T32

- `kTouchDistance`, 48 units: how near an enemy must be for a bot to see it inside a cloud (decision 549).
- Two blocks of 96 units in the court were for a teammate boost only (PLAN 7). Dash, Lift and a jump with a shot at the own feet reach them too. Keep that, or lower `knockback` to 1.
- Splash and the south shelf: the design calculates 155 units of height, and the shelf needs 174. No test covers it, so try it.
- A cloud in the way of the own team, and how a cloud, a projectile and an explosion look.

### Final values

The owner closed the gate on 2026-12-31 with the current values (decision 667). No value changed: the final values are the rows of Kite, Wren, Flint and Moss under "Values to try" above, the night design of T32. They go into PLAN 8 and 14 with this answer (decisions 548 and 667).

## Test scenarios

none

## Acceptance checks

- [x] [owner] OWNER CHECK: the 6 characters are distinct, fair and fun.

Closed by the owner on 2026-12-31 with the current values (decision 667). The text below is the guide for the play sessions.

OWNER: Build in release: `cmake --preset release`, then `cmake --build --preset release`. This gate has no Windows checklist (decision 188). To play on Windows, run both commands from the "x64 Native Tools Command Prompt for VS 2022" (`docs/BUILDING.md`). In the commands below, use `build\release\project341.exe` in place of `./build/release/project341`.

OWNER: What the build has. Claude read this from the code and did not see the game.

- You are slot 0, team A (blue). The first name of `--chars-a` is your character, and the second one is your escort. The names need a capital letter. Each list needs one name for each player of the team.
- Skill keys: Q is Movement, E is Control, F is Protect. 1 is the base weapon and 2 is the signature weapon. None of the four new weapons has a zoom. The other keys are as in T25.
- There is no menu and no Esc yet: close the window to quit.
- The rows of the four characters are a night design (decision 548). PLAN did not have them until the owner accepted them on 2026-12-31 (decision 667).

OWNER: Sessions 1 to 4, each new character alone on the map. No round ends, so ammunition does not come back, and lost health comes back only through Rally: start again for a fresh state.

1. Kite: `./build/release/project341 --bots 0 --chars-a Kite`
    - Tether (Q, teal beam, every 8 s) pulls you to the point under the crosshair, up to 800 units away. Try the floor, a wall, a shelf and the air.
    - Smoke (E, dark grey cloud for 6 s, every 25 s). Look at it from outside, walk in and walk out. Inside you see only its colour (decision 556).
    - Brace (F, pale grey tint for 5 s, every 25 s) shows only its tint here.
    - The rail (2): the interval of 0.48 s, the recoil, and the spread while you move.
2. Wren: `./build/release/project341 --bots 0 --chars-a Wren`
    - Lift (Q, pale burst, every 7 s). Use it from the ground and right after a jump. Try the south shelf, and the north shelf without the jump pad.
    - The launcher (2). Shoot at a wall and at the floor, and judge how the projectile and the explosion look. The explosion shows the reach of the splash (decision 555).
    - Jump and shoot at your own feet. Try the two blocks of 96 units in the court, and then the south shelf. The shelf must stay closed without Lift.
    - Blast and Cover do nothing here, because they find no target. They also start no cooldown.
3. Flint: `./build/release/project341 --bots 0 --chars-a Flint`
    - Sprint (Q, yellow tint for 3 s, every 8 s). Run, jump and strafe with it.
    - The lobber (2). Learn the arc over the cover of the zone and over a crate. Try the south shelf with a jump and a shot at your own feet.
    - Rally (F, green tint, every 30 s) heals you by 30 after a shot at your own feet. At full health the use is lost.
    - Drag does nothing here, because it finds no enemy.
4. Moss: `./build/release/project341 --bots 0 --chars-a Moss`
    - Hop (Q, green burst, every 6 s) throws you back, whatever the pitch of your view.
    - Snare (E, olive sphere for up to 20 s, every 25 s). Judge how well you can place it and see its edge. It does not react to you.
    - Canopy (F, cream tint for 6 s, every 25 s) reaches players within 200 units of the point, so look at the floor near you. The HUD shows 25 shield points.
    - The lance (2) reaches 320 units, and a full magazine lasts 0.8 s.

OWNER: Sessions 5 to 8, a match with each new character. All six characters play in each one. Three round wins end the match, so it has at least three rounds with a winner.

5. Kite: `./build/release/project341 --skill 3 --rounds 3 --chars-a Kite,Wren,Flint,Moss,Bolt --chars-b Mast,Moss,Flint,Wren,Kite`. Use the rail on a long lane and on enemies in a line, Smoke to cross a lane, and Brace at the start of a fight. Your escort is a Wren, so it can give you Cover.
6. Wren: `./build/release/project341 --skill 3 --rounds 3 --chars-a Wren,Flint,Moss,Kite,Mast --chars-b Bolt,Kite,Moss,Flint,Wren`. Use the launcher around corners, Blast on enemies within 256 units, and Cover on a teammate within 768 units and 15 degrees of your view.
7. Flint: `./build/release/project341 --skill 3 --rounds 3 --chars-a Flint,Moss,Kite,Wren,Bolt --chars-b Mast,Wren,Kite,Moss,Flint`. Use Drag on two enemies and then the lobber on the group. Use Rally with teammates near you.
8. Moss: `./build/release/project341 --skill 3 --rounds 3 --chars-a Moss,Kite,Wren,Flint,Mast --chars-b Bolt,Flint,Wren,Kite,Moss`. Get close with the lance, get away with Hop, put Snare on the way into the zone, and give Canopy to the team.

OWNER: What to judge in the sessions 5 to 8.

1. Distinct: can you tell the six characters apart by the silhouette, the name tag, the colours and the sounds? Can you see which skill hit you?
2. Fair: does a death feel earned? Look at the lance at close range, at splash that you did not see come, and at the slow of Snare.
3. Fun: is there a skill that you do not use, or a weapon that you leave for the base weapon?
4. Clouds: does Smoke help the team that uses it, or is it in the way of your own team?
5. Bots: after your death you watch a teammate in first person, and the left mouse button shows the next one. Judge how the bots use the new skills and weapons.

OWNER: Session 9, a small and easy match to try skills on players: `./build/release/project341 --team-size 2 --skill 1 --rounds 3 --chars-a Flint,Wren --chars-b Moss,Kite`. Change the first name to play another character.

OWNER: Open points that this gate can decide. The decisions are night choices in `docs/DECISIONS.md`.

- 549, a RULE CHANGE: a cloud does not hide an enemy within 48 units from a bot. From inside a cloud you see nobody, so a bot that touches you there has an advantage.
- 550, a RULE CHANGE: bots use Tether, Lift and Sprint toward the last waypoint that they can reach in a straight line, not toward the next one.
- 555 and 556: how an explosion and the inside of a cloud look.
- 562: the two blocks of 96 units, which PLAN 7 keeps for a teammate boost. Keep the rule as the design has it, or lower `knockback` to 1. Dash and Lift reach the blocks in both cases.
- 501 and 507 hold for the new skills too: a crouched player in the slow of Snare almost stands still, and Drag moves a grounded player along the floor at full speed.
- The shield cap of 50 counts now: Guard gives 35, Cover 30 and Canopy 25, so two of them reach it.

OWNER: **The six characters are not equally strong when bots play them.** The table is under "Results". Mast won 12 % of its rounds and Moss 65 %. The other four are between 50 % and 60 %. Claude changed nothing, and the causes are not known. The clearest pairs are Mast against every other character, and Moss against Bolt and Wren, where Moss won about two thirds. Mast is not a new character, so its numbers belong to the open gate T31. The table says nothing about how strong a character is in your hands.

OWNER: The values. All of them are compiled in: name the variant, and Claude changes the number, builds and tells you to start the game again.

- the skill rows: `kSkills` in `src/sim/skill.cpp`
- the weapon rows: `kWeapons` in `src/sim/weapon.cpp`
- the shield cap and the end of a tether: `kShieldCap` and `kTetherArriveDistance` in `src/sim/skill.h`
- the touch distance: `kTouchDistance` in `src/bots/perception.h`
- the looks: `kExplosionTicks`, `kExplosionParticles`, `kProjectileSize` and `kProjectileTrail` in `src/render/effects.h`, `kTintShare` in `src/render/models.h`, and `kAreaAlpha` in `src/render/renderer.cpp`

When you name the final values, Claude writes them under "Final values" and into PLAN 8 and 14, after `ctest --preset release` passes with them. A change of behaviour is not a `[tune]` change. It needs a new ticket and a change of PLAN by your answer.

## Results

Run on the development Mac on 2026-12-30, in a night run, branch `T33-gate-roster-of-6` at commit `d0e7e27`. Windows not verified.

- The dependency T32 has the status `done`.
- This gate changed no file under `src`, `tests`, `tools` or `assets`, so it has no `plan.md`.
- The skill and weapon tables under "Values to try" are equal to those of T32 (`diff` printed nothing). `python3 .scratch/T32-characters-3-to-6/compare_rows.py` compares T32 with the code and gave `0 differences in 323 values`.
- `cmake --preset release` and `cmake --build --preset release` gave exit 0, with no compiler warning. `ctest --preset release -j 6` gave `100% tests passed out of 862`.
- The line-ups of the sessions 5 to 8 ran without a window and without `--rounds`, with `--headless --seed 1 --ticks 150000`: exit 0 and `invalid=0` each. Rounds of team A and team B: 14 to 10, 10 to 14, 13 to 10, and 13 to 11. The line-up of session 9 ran with `--headless --seed 1 --ticks 75000`: `invalid=0`, 2 to 10. The bots of Moss and Kite won that one clearly.
- Five players of one character against five of another, bots only: `build/release/project341 --headless --seed <seed> --ticks 150000 --skill 3 --chars-a <five times one name> --chars-b <five times the other>`, for all 15 pairs, with each side, and with the seeds 1 and 11. All 60 runs gave exit 0 and `invalid=0`. Team A won 722 rounds and team B 729, so the side does not matter.

Rounds that the character of the row won, to rounds that the character of the column won. Each cell is the sum of four runs, about 96 rounds. The last column is the share of the rounds that the row won.

| Row against column | Bolt | Mast | Kite | Wren | Flint | Moss | Share |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Bolt | – | 94 to 5 | 50 to 46 | 52 to 45 | 51 to 49 | 30 to 66 | 57 % |
| Mast | 5 to 94 | – | 13 to 83 | 19 to 78 | 10 to 90 | 14 to 83 | 12 % |
| Kite | 46 to 50 | 83 to 13 | – | 52 to 43 | 41 to 56 | 49 to 45 | 57 % |
| Wren | 45 to 52 | 78 to 19 | 43 to 52 | – | 43 to 55 | 30 to 63 | 50 % |
| Flint | 49 to 51 | 90 to 10 | 56 to 41 | 55 to 43 | – | 44 to 52 | 60 % |
| Moss | 66 to 30 | 83 to 14 | 45 to 49 | 63 to 30 | 52 to 44 | – | 65 % |

- Stuck events in these 60 runs: 21 on average and 56 at most (Bolt against Wren, seed 11), per 150000 ticks. The limit of the match test, under 20 in 75000 ticks, holds for its own line-ups and seeds only. Three of the 60 runs are above that rate, with 41, 41 and 56. Their causes were not examined; `docs/BACKLOG.md` has two known causes from T32.
- Claude did not open the window: the sandbox of Claude has no display. No item of the checklist was tried, and the commands with `--bots 0` did not run, because `--headless` does not go with them. What the text above says about looks and reach comes from the code and from T32.
- Windows: not verified.
- The OWNER CHECK: closed by the owner on 2026-12-31 with the current values (decision 667). Claude saw no play session. `ctest --preset release -j 12` passed on the same code on 2026-12-31: 1053 tests, 0 failed. The open points of this gate that the owner did not name stay as the game has them.
