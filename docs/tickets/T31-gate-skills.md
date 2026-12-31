# T31 Gate: skills

Status: done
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

The owner closed the gate on 2026-12-31 with the current values (decision 667). No value changed: the final values are the values under "Values to try" above. PLAN holds them already, so PLAN does not change for this gate.

## Test scenarios

none

## Acceptance checks

- [x] [owner] OWNER CHECK: both characters are fun, their skills are easy to read, and the bots use them sensibly.

Closed by the owner on 2026-12-31 with the current values (decision 667). The text below is the guide for the play sessions.

OWNER: Build in release: `cmake --preset release`, then `cmake --build --preset release`. This gate has no Windows checklist (decision 188). To play on Windows, run both commands from the "x64 Native Tools Command Prompt for VS 2022" (`docs/BUILDING.md`). In the commands below, use `build\release\project341.exe` in place of `./build/release/project341`.

OWNER: What the build has. Claude read this from the code and did not see the game.

- You are slot 0, team A (blue). The first name of `--chars-a` is your character, and the second one is your escort. The names need a capital letter. Each list needs one name for each player of the team. Without the lists, every match draws the characters at random.
- Skill keys: Q is Movement, E is Control, F is Protect. 1 is the base weapon and 2 is the signature weapon. Hold the right mouse button to zoom with the long rifle. The other keys are as in T25.
- The three icons on the HUD have the colour of the skill. An icon is dim while its cooldown runs, and it shows the seconds that are left.
- There is no menu and no Esc yet: close the window to quit.

OWNER: Session 1, Bolt alone: `./build/release/project341 --bots 0 --chars-a Bolt`. No round ends, so the ammunition does not come back: start again for new shells.

1. Dash (Q, cyan burst, every 6 s). Use it level, in the air, up and down. Look at the ground and dash: decision 507 says that you still move at almost full dash speed. Judge whether that is right.
2. Slow field (E, purple sphere for 5 s, every 25 s). It needs no target. Judge how well you can place it and see its edge. It does not slow you.
3. Guard (F, yellow tint of the weapon view for 6 s, every 25 s). The HUD shows 35 shield points.
4. The scatter gun (2): recoil, the interval of 0.8 s, the reload of 2.4 s, and the switch time of 0.4 s with 1 and 2.

OWNER: Session 2, Mast alone: `./build/release/project341 --bots 0 --chars-a Mast`.

1. Float (Q, pink tint for 3 s, every 8 s). Jump with it, and use the jump pad with it.
2. The long rifle (2): the zoom-in time of 0.2 s, the zoom that drops after each shot, the interval of 1.2 s, and the spread without zoom.
3. Shove and Mend do nothing here, because they find no target. They also start no cooldown.

OWNER: Session 3, a match as Bolt: `./build/release/project341 --skill 3 --chars-a Bolt,Mast,Bolt,Mast,Bolt --chars-b Mast,Bolt,Mast,Bolt,Mast`. Your escort is a Mast, so it can heal you. Seven round wins end the match. Add `--rounds 3` for a shorter one.

1. Use Slow field on two enemies, Guard at the start of a fight, and Dash to get into the range of the scatter gun.
2. Judge whether you can tell which character an enemy is, and which skill it used: the silhouette, the name tag, the colours and the sounds.
3. Let an enemy Slow field catch you, and crouch in it. Decision 501: a crouched player almost stands still there.

OWNER: Session 4, a match as Mast: `./build/release/project341 --skill 3 --chars-a Mast,Bolt,Mast,Bolt,Mast --chars-b Bolt,Mast,Bolt,Mast,Bolt`. Your escort is a Bolt.

1. Shove (E, red burst, every 20 s): an enemy within 384 units and 30 degrees of your view.
2. Mend (F, green beam, every 25 s): look at a teammate within 768 units and 15 degrees. It gives 40 health in 3.8 s. It also works on a teammate at full health, and then the use is lost (decision 493).
3. The long rifle against bots that move, and the change to the base weapon when they come close.

OWNER: Session 5, a small and easy match to try the skills on players: `./build/release/project341 --team-size 2 --skill 1 --rounds 3 --chars-a Mast,Bolt --chars-b Bolt,Bolt`.

OWNER: How the bots use the skills. After your death in session 3 or 4 you watch a teammate in first person. The left mouse button shows the next one. Bolt bots use Dash toward an enemy, Slow field on a group and Guard at the start of a fight. Mast bots use Float when they engage, Shove on an enemy that is close when their health is low, and Mend on a hurt teammate.

OWNER: Open points that this gate can decide. Each one is a night choice in `docs/DECISIONS.md`.

- 501: a crouched player in Slow field almost stands still.
- 507: Dash and Shove into the ground keep their full speed.
- 512: the name tag of an enemy in sight has no limit of distance.
- 519: a Slow field has the same colour for both teams, so you cannot see whose it is.
- 525: the size, the number and the time of the skill particles, and the strength of a tint.
- 529: a bot turns to the aim point of a skill for at most 1 s.
- 539: Float does nothing for a bot that stays on the ground, and bots do not jump for it.
- 540: a bot in a fight retreats only at health 13 or less.

OWNER: **Bolt is much stronger than Mast when bots play both.** The table is under "Results". At difficulty 3 the Bolt teams won 94 of 99 rounds. Claude changed nothing, and the cause is not known. Two candidates to try first: the scatter gun kills with one full hit of 104 at close range, and Float gives a bot on the ground nothing (decision 539). The numbers say nothing about how strong Mast is in your hands.

OWNER: The values. All of them are compiled in: name the variant, and Claude changes the number, builds and tells you to start the game again.

- the skill rows: `kSkills` in `src/sim/skill.cpp`
- the signature weapon rows: `kWeapons` in `src/sim/weapon.cpp`
- the shield cap: `kShieldCap` in `src/sim/skill.h`. Bolt has the only shield skill and gives 35, so no player reaches the cap of 50 in this build.
- the zoom-in time and the switch time: `kZoomInTicks` and `kSwitchTicks` in `src/sim/weapon.h`
- the numbers of the effects (decision 525): `src/render/effects.h`, `src/render/effects.cpp`, `kTintShare` in `src/render/models.h` and `kAreaAlpha` in `src/render/renderer.cpp`
- the wait for the aim (decision 529): `kSkillAimTicks` in `src/bots/skill_use.h`

When you name the final values, Claude writes them under "Final values" and into PLAN 8 and 14, after `ctest --preset release` passes with them. A change of behaviour is not a `[tune]` change. It needs a new ticket and a change of PLAN by your answer.

## Results

Run on the development Mac on 2026-12-30, in a night run, branch `T31-gate-skills` at commit `26a0a87` (equal to the local `main`). Windows not verified.

- The dependencies T26, T27, T28, T29 and T30 have the status `done`.
- This gate changed no file under `src`, `tests`, `tools` or `assets`, so it has no `plan.md`.
- The numbers under "Values to try" are equal to the tables in `src/sim/skill.cpp` and `src/sim/weapon.cpp`, and to the three constants.
- `cmake --preset release` and `cmake --build --preset release` gave exit 0, with no compiler warning. `ctest --preset release -j 6` gave `100% tests passed out of 755`.
- The line-ups of the sessions 3, 4 and 5 ran without a window, with `--headless --seed 1 --ticks 150000`: exit 0 and `invalid=0` each. Rounds of team A and team B: 19 to 5, 8 to 16, and 12 to 13. In both 5v5 line-ups the team with three Bolts won more rounds.
- Five Bolts against five Masts, bots only: `build/release/project341 --headless --seed <seed> --ticks 150000 --skill <K> --chars-a Bolt,Bolt,Bolt,Bolt,Bolt --chars-b Mast,Mast,Mast,Mast,Mast`, and the same with the two lists exchanged. Each run gave `invalid=0`.

| Difficulty | Seed | Bolt is team A: rounds Bolt to Mast | Bolt is team B: rounds Bolt to Mast |
| ---------- | ---- | ----------------------------------- | ----------------------------------- |
| 1          | 11   | 11 to 9                             | 15 to 6                             |
| 3          | 1    | 24 to 1                             | 23 to 1                             |
| 3          | 11   | 23 to 2                             | 24 to 1                             |
| 5          | 11   | 28 to 0                             | 28 to 0                             |

- Claude did not open the window: the sandbox of Claude has no display. No item of the checklist was tried, and the two commands with `--bots 0` did not run, because `--headless` does not go with them.
- Windows: not verified.
- The OWNER CHECK: closed by the owner on 2026-12-31 with the current values (decision 667). Claude saw no play session. `ctest --preset release -j 12` passed on the same code on 2026-12-31: 1053 tests, 0 failed. The open points of this gate that the owner did not name stay as the game has them.
