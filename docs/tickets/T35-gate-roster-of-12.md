# T35 Gate: roster of 12

Status: done
Depends on: T34
Read: PLAN sections 8, 14

## Do

### Checklist

- three rounds with each new character
- every new skill and weapon

### Values to try

the rows of the six new characters.

Current numbers, copied from the section "Night design (owner review pending)" of T34. PLAN 8 and 14 hold them since 2026-12-31 (decision 667). Every number is **[tune]**.

#### Skill rows

Every row has `input` = pressed. A dash is 0 in the code, and so is a column that a table leaves out. The three rows of a character are its Movement, its Control and its Protect skill, in this order.

The new rows go behind the old ones, in the order of this section: Pike, Dune, Rook, Vale, Ember and Quill are the characters 6 to 11, their weapons are 7 to 12 and their skills are 18 to 35. Each `draftWeight` is 1.0, the default. Reason: an ID is the index of a row and is part of the state hash.

**Pike [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Blink | `aim_point` | teleport | 1000 | 0 | 384 | – | – | `escape` (50, 320) | beam | 0.3, 0.5, 1.0 |
| Tar | `line` | slow area | 3125 | 625 | 640 | 96 | 0.6 | `zone_deny` (600) | area volume | 0.7, 0.5, 0.15 |
| Patch | `self` | heal over time | 3125 | 480 | – | – | 40 | `self_low` (60) | tint | 0.55, 0.95, 0.2 |

- Blink: about half the way of Tether, because it takes no time and nobody can shoot the user on the way. It has the longest cooldown allowed for Movement (8 s).
- Tar: 192 wide, the width of a connector of `arena01`. It covers more ground than Slow field, so its factor is weaker than 0.5. The two different factors also let a test see that the smallest slow counts, which T32 could not test.
- Patch: the numbers of Mend. `t1` + 40 is 100, so a bot loses no point of the heal.

**Dune [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Slip | `move` | impulse | 750 | 0 | – | – | – | 500 | `engage` (200, 700) | burst | 1.0, 0.7, 0.35 |
| Shroud | `around_self` | vision cloud | 3125 | 500 | – | 160 | – | – | `cover_retreat` (60, 900) | area volume | 0.5, 0.42, 0.33 |
| Plate | `aim_ally` | damage reduction | 2500 | 500 | 768 | – | 15 | 0.25 | `ally_in_fight` (768) | beam | 0.45, 0.6, 0.85 |

- Slip: the numbers of Dash, in the direction of the keys.
- Shroud: the radius of Smoke. It lasts 4 s and not 6, because it needs no aim and always hides the user at once.
- Plate: the amount of Brace, 1 s shorter, because Dune gives it without a risk to itself. 0.375, the next eighth, would cut the lance from 3 to 1 per tick, because step 4 rounds down. Range, angle and cooldown are those of Cover.

**Rook [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Drift | `self` | air factor | 1000 | 250 | – | – | – | 3 | `traverse` (800, 400) | tint | 0.6, 0.85, 1.0 |
| Reel | `cone` | pull | 3125 | 0 | 512 | – | 30 | 600 | `enemy_group` (2, 200) | burst | 0.75, 0.1, 0.3 |
| Bulwark | `around_self` | damage reduction | 3125 | 625 | – | 320 | – | 0.125 | `fight_start` (900) | tint | 0.85, 0.7, 0.55 |

- Drift: with perfect strafing from 320 units per second, 2 s give 1147, against 714 without it. One jump gives 718. A factor of 4 would give 1309, too fast for lanes that a baffle breaks. It only helps a player that strafes, which is the niche.
- Reel: the push of Drag and the angle of Shove. The range is longer than that of Shove, because a pull is for an enemy that is far away. The group radius of 200 fits into the cone from about 350 units on.
- Bulwark: it can reach the whole team, so it is half of Brace. The base weapon then deals 17 and needs 6 body hits in place of 5. 0.125 is exact in binary. The radius is that of Rally.

**Vale [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Cord | `aim_ally` | tether | 1000 | 150 | 768 | – | 15 | 700 | `escape` (50, 200) | beam | 0.3, 0.85, 0.55 |
| Surge | `aim_point` | knockback | 2500 | 0 | 768 | 200 | – | 500 | `zone_deny` (700) | beam | 1.0, 0.4, 0.25 |
| Spring | `aim_point` | heal over time | 3125 | 360 | 768 | 160 | – | 30 | `ally_low` (60, 700) | tint | 0.4, 1.0, 0.8 |

- Cord: the speed of Tether. On the floor the friction leaves about 666 units per second, so 720 units take 135 ticks, and 150 always reach the teammate. Range and angle are those of Mend.
- Surge: the push of Shove. The centre of the zone of `arena01` is inside the cover, so the ray stops at the cover, 32 to about 130 units from the centre. With a radius of 200 the skill still reaches the centre from every direction, and most of the zone on the side of the user.
- Spring: the heal of Rally in half the radius, so its cooldown is 5 s shorter.

**Ember [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Flicker | `back` | teleport | 875 | 0 | 320 | – | – | `escape` (50) | beam | 1.0, 0.6, 0.2 |
| Kicker | `aim_point` | knockback trigger | 3125 | 2500 | 768 | 128 | 500 | `zone_deny` (768) | area volume | 0.9, 0.35, 0.1 |
| Screen | `aim_point` | damage reduction | 3125 | 375 | 768 | 160 | 0.25 | `ally_in_fight` (700) | tint | 0.75, 0.8, 0.7 |

- Flicker: shorter than Blink and 1 s sooner back, because the user cannot choose the place.
- Kicker: wait, range and radius of Snare, so one player never has two and the bots can place it as well as Snare. The push is that of Shove.
- Screen: full strength, but for 3 s only, because it can reach several players.

**Quill [tune]**

| Skill | Delivery | Effect | Cooldown | Duration | Range | Radius | Angle | Amount | Bot trigger (`t1`, `t2`) | Effect kind | Colour |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Relay | `aim_ally` | teleport | 1000 | 0 | 1024 | – | 15 | – | `traverse` (800, 300) | beam | 0.75, 0.45, 1.0 |
| Mire | `around_self` | slow area | 3125 | 500 | – | 224 | – | 0.5 | `cover_retreat` (60, 220) | area volume | 0.35, 0.3, 0.7 |
| Ward | `around_self` | shield | 3125 | 750 | – | 320 | – | 25 | `fight_start` (900) | tint | 1.0, 0.9, 0.4 |

- Relay: the longest reach of all Movement skills, because it needs a teammate at the other end.
- Mire: the factor of Slow field in a larger circle for 4 s, because it lies around the user and cannot be thrown. `t2` is under the radius, so the visible enemy is always inside.
- Ward: the 25 points of Canopy, for the same reason. The radius is that of Rally.

#### Signature weapons

A dash is a column that the weapon does not use.

| Column | Pike: coil gun | Dune: stinger | Rook: hand cannon | Vale: dart gun | Ember: choke gun | Quill: thumper |
| --- | --- | --- | --- | --- | --- | --- |
| `kind` | `Charge` | `Hitscan` | `Hitscan` | `Projectile` | `Hitscan` | `Projectile` |
| `damage` | 90 | 10 | 40 | 35 | 10 | 50 |
| `fireInterval` | 15 | 4 | 40 | 20 | 40 | 100 |
| `chargeTicks` | 60 | – | – | – | – | – |
| `falloffStart`, `falloffEnd`, `falloffMin` | 8192, 8192, 1 | 512, 1024, 0.4 | 900, 1800, 0.5 | 8192, 8192, 1 | 800, 1600, 0.5 | 8192, 8192, 1 |
| `pelletCount` | 1 | 1 | 1 | 1 | 6 | 1 |
| `projectileSpeed` | – | – | – | 2200 | – | 1000 |
| `gravity` | no | no | no | no | no | no |
| `splashRadius`, `knockback` | 0, 0 | 0, 0 | 0, 0 | 0, 0 | 0, 0 | 220, 4.8 |
| `beamRange` | – | – | – | – | – | – |
| `magazine`, `reloadTicks`, `reserve` | 4, 375, 8 | 50, 275, 100 | 6, 300, 12 | 15, 275, 30 | 6, 300, 12 | 5, 300, 10 |
| `headMultiplier`, `legMultiplier` | 1, 1 | 1.5, 0.85 | 2.5, 0.85 | 1.5, 0.85 | 1.5, 0.85 | 1, 1 |
| `spreadStill`, `spreadMove`, `spreadAir` | 0.04, 0.06, 0.1 | 0.01, 0.015, 0.03 | 0.002, 0.05, 0.08 | 0, 0.01, 0.02 | 0.015, 0.01, 0.02 | 0, 0.01, 0.02 |
| `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover` | 4, 0.5, 8, 10 | 0.25, 0.25, 4, 6 | 3.5, 0.6, 7, 9 | 1, 0.3, 4, 8 | 2.5, 0.4, 5, 8 | 2, 0.5, 5, 8 |
| `zoomFov`, `spreadZoomed` | 0, – | 0, – | 0, – | 0, – | 0, – | 0, – |
| `botRangeMin`, `botRangeMax` | 1000, 8192 | 0, 550 | 350, 900 | 250, 1000 | 0, 900 | 300, 600 |

#### Try these first

- Hand cannon, `headMultiplier` 2.25 in place of 2.5. With 2.5 one head hit kills up to 900 units, every 40 ticks, and the long rifle needs 150 ticks for its next shot. With 2.25 one hit does not kill a player with full health. The locked test `table_test.cpp` of T34 asks for that kill, so this value needs an unlock of T34.
- Coil gun, `chargeTicks` 50 in place of 60, if Pike is weak. It then beats the base weapon from about 1410 units on, not from about 1670.
- Thumper: keep `fireInterval` at 100 or more with this `knockback`. Under it, a second shot at a wall can open the south shelf without a Movement skill.

#### Seen in the matches of bots (T34)

In six matches of 75,000 ticks the bots killed nobody with the thumper and one player with the hand cannon, and they used Blink 2 times. The base weapon had 313 of 495 kills. Judge whether these three are too weak, or whether only the bots use them badly.

### Final values

The owner closed the gate on 2026-12-31 with the current values (decision 667). No value changed: the final values are the rows of Pike, Dune, Rook, Vale, Ember and Quill under "Values to try" above, the night design of T34. They go into PLAN 8 and 14 with this answer (decisions 563 and 667).

## Test scenarios

none

## Acceptance checks

- [x] [owner] OWNER CHECK: the 12 characters are distinct, fair and fun.

Closed by the owner on 2026-12-31 with the current values (decision 667). The text below is the guide for the play sessions.

OWNER: Build in release: `cmake --preset release`, then `cmake --build --preset release`. This gate has no Windows checklist (decision 188). To play on Windows, run both commands from the "x64 Native Tools Command Prompt for VS 2022" (`docs/BUILDING.md`). In the commands below, use `build\release\project341.exe` in place of `./build/release/project341`.

OWNER: What the build has. Claude read this from the code and did not see the game.

- You are slot 0, team A (blue). The first name of `--chars-a` is your character, and the second one is your escort. The names need a capital letter. Each list needs one name for each player of the team.
- Skill keys: Q is Movement, E is Control, F is Protect. 1 is the base weapon and 2 is the signature weapon. None of the six new weapons has a zoom. The other keys are as in T25.
- There is no menu and no Esc yet: close the window to quit.
- A skill that finds no target does nothing and starts no cooldown.
- The rows of the six characters are a night design (decision 563). PLAN did not have them until the owner accepted them on 2026-12-31 (decision 667).

OWNER: Sessions 1 to 6, each new character alone on the map. No round ends, so ammunition does not come back: start again for a fresh state. Skills that need a teammate or an enemy do nothing here. Session 13 is for them.

1. Pike: `./build/release/project341 --bots 0 --chars-a Pike`
    - Blink (Q, blue beam, every 8 s) moves you at once to the point under the crosshair, up to 384 units away. Try the floor, a wall, a shelf, a ramp and the air.
    - Tar (E, brown box for 5 s, every 25 s) runs along the floor direction of your view for up to 640 units and ends at a wall. Judge how it looks and whether you can see its edge.
    - Patch (F, green tint, every 25 s) shows only its tint here, because nothing hurts you.
    - The coil gun (2): hold fire for 0.48 s until the crosshair is closed, then release. An early release gives no shot. The reload takes 3 s.
2. Dune: `./build/release/project341 --bots 0 --chars-a Dune`
    - Slip (Q, orange burst, every 6 s) pushes you where the movement keys point, or forward with no key. Try it sideways and in the air.
    - Shroud (E, brown cloud around you for 4 s, every 25 s). Look at it from inside and from outside.
    - The stinger (2): a full magazine lasts 1.6 s. Judge the recoil and the spread.
    - Plate needs a teammate.
3. Rook: `./build/release/project341 --bots 0 --chars-a Rook`
    - Drift (Q, pale blue tint for 2 s, every 8 s) helps only while you strafe-jump. Compare your speed with and without it.
    - Bulwark (F, tan tint for 5 s, every 25 s) shows only its tint here.
    - The hand cannon (2): precise at rest, wide while you move. It has 6 shots.
    - Reel needs an enemy.
4. Vale: `./build/release/project341 --bots 0 --chars-a Vale`
    - Spring (F, mint tint, every 25 s) reaches players within 160 units of the point, so look at the floor near you.
    - The dart gun (2): judge the speed of the dart and how well you see it.
    - Cord needs a teammate, and Surge needs an enemy.
5. Ember: `./build/release/project341 --bots 0 --chars-a Ember`
    - Flicker (Q, orange beam, every 7 s) moves you 320 units back at once, whatever the pitch of your view. Try it with a wall behind you.
    - Kicker (E, red sphere for up to 20 s, every 25 s). Judge how well you can place it. It does not react to you.
    - Screen (F, grey tint for 3 s, every 25 s) reaches players within 160 units of the point, so look at the floor near you.
    - The choke gun (2): the 6 pellets at 400, 800 and 1000 units.
6. Quill: `./build/release/project341 --bots 0 --chars-a Quill`
    - Mire (E, violet sphere for 4 s, every 25 s) lies around you and does not follow you.
    - Ward (F, yellow tint for 6 s, every 25 s). The HUD shows 25 shield points.
    - The thumper (2): look at the size of the explosion. Jump and shoot at your own feet at the two blocks of 96 units in the court, and then at the south shelf. The shelf must stay closed.
    - Relay needs a teammate.

OWNER: Sessions 7 to 12, a match with each new character. All six new characters play in each one. Three round wins end the match, so it has at least three rounds with a winner.

7. Pike: `./build/release/project341 --skill 3 --rounds 3 --chars-a Pike,Dune,Vale,Rook,Ember --chars-b Quill,Moss,Flint,Wren,Bolt`. Use the coil gun from cover on a long lane, Tar across the way into the zone, Blink to get away, and Patch after a hit. Your escort is a Dune, so it can give you Plate.
8. Dune: `./build/release/project341 --skill 3 --rounds 3 --chars-a Dune,Quill,Pike,Ember,Vale --chars-b Rook,Kite,Mast,Flint,Moss`. Use the stinger within 550 units, Slip in a duel, Shroud to retreat, and Plate on a teammate within 768 units and 15 degrees of your view.
9. Rook: `./build/release/project341 --skill 3 --rounds 3 --chars-a Rook,Vale,Quill,Dune,Pike --chars-b Ember,Bolt,Wren,Kite,Mast`. Aim the hand cannon at heads. Use Reel on enemies within 512 units and 30 degrees, Bulwark at the start of a fight, and Drift on a long way.
10. Vale: `./build/release/project341 --skill 3 --rounds 3 --chars-a Vale,Ember,Rook,Quill,Dune --chars-b Pike,Moss,Bolt,Flint,Wren`. Use Surge to push enemies out of the zone, Spring on a hurt teammate or on yourself, and Cord to reach a teammate.
11. Ember: `./build/release/project341 --skill 3 --rounds 3 --chars-a Ember,Rook,Dune,Pike,Quill --chars-b Vale,Kite,Moss,Mast,Bolt`. Put Kicker on a way into the zone, use Screen on the team in a fight, the choke gun at middle range, and Flicker out of a bad duel.
12. Quill: `./build/release/project341 --skill 3 --rounds 3 --chars-a Quill,Vale,Ember,Rook,Pike --chars-b Dune,Wren,Flint,Bolt,Kite`. Clear the zone with the thumper, and use Relay to a teammate in front, Mire when an enemy is close, and Ward with the team.

OWNER: Session 13, a small and easy match to try the skills that need a player: `./build/release/project341 --team-size 2 --skill 1 --rounds 3 --chars-a Vale,Quill --chars-b Ember,Rook`. Change the first name to Quill, Dune or Rook for Relay, Plate and Reel.

OWNER: What to judge in the sessions 7 to 12.

1. Distinct: can you tell the 12 characters apart by the silhouette, the name tag, the colours and the sounds? Can you see which skill hit you? Compare the pairs that are close to each other: Slip and Dash, Flicker and Hop, Shroud and Smoke, Kicker and Snare, Patch and Mend.
2. Fair: does a death feel earned? Look at one head hit of the hand cannon, at the hit of 90 of the coil gun, and at an enemy that appears by Blink or Relay.
3. Fun: is there a skill that you do not use, or a weapon that you leave for the base weapon?
4. Clouds and areas: can you still read a fight when several of them lie in the zone?
5. Bots: after your death you watch a teammate in first person, and the left mouse button shows the next one. Judge how the bots use the new skills and weapons.

OWNER: Open points that this gate can decide. The decisions are night choices in `docs/DECISIONS.md`.

- 564, a RULE CHANGE: five rules of bots, for `escape`, `traverse`, fast weapons, `back` and `cone`.
- 565: no skill of the 12 characters is `held`. PLAN can drop the column `input` and the `held` rule, or you name a skill that shall use them.
- 573: Drift does nothing for a bot, because bots do not strafe-jump. A crouched player in Tar can hardly move. A full charge of the coil gun has no limit in time. A shield together with a damage reduction lets a player survive a head hit of the long rifle.
- 562 holds for the thumper too: a jump and a shot at the own feet reach the two blocks of 96 units, which PLAN 7 keeps for a teammate boost.
- Plate shows a beam when it is used and no tint while it runs, the same as Cover. Judge whether you must see that an enemy has it.
- The gates T25, T31 and T33 are still open. A change of a value there changes the results here.

OWNER: **The 12 characters are not equally strong when bots play them.** The table is under "Results". Mast won 15 % of its rounds. Of the new characters Rook (37 %), Vale (39 %) and Pike (44 %) are the weakest, and Ember (64 %) is as strong as Bolt. Dune has 49 % and Quill 54 %. Claude changed nothing, and the causes are not known. One candidate for Rook: Drift gives a bot nothing. The table says nothing about how strong a character is in your hands.

OWNER: The values. All of them are compiled in: name the variant, and Claude changes the number, builds and tells you to start the game again. Start with "Try these first" above.

- the skill rows: `kSkills` in `src/sim/skill.cpp`
- the weapon rows: `kWeapons` in `src/sim/weapon.cpp`
- the shield cap: `kShieldCap` in `src/sim/skill.h`
- the wait of a bot for its aim: `kSkillAimTicks` in `src/bots/skill_use.h`
- the looks: `kSkillBeamParticles`, `kSkillBurstParticles` and `kExplosionParticles` in `src/render/effects.h`, `kTintShare` in `src/render/models.h`, and `kAreaAlpha` in `src/render/renderer.cpp`

When you name the final values, Claude writes them under "Final values" and into PLAN 8 and 14, after `ctest --preset release` passes with them. A change of behaviour is not a `[tune]` change. It needs a new ticket and a change of PLAN by your answer.

## Results

Run on the development Mac on 2026-12-30, in a night run, branch `T35-gate-roster-of-12` at commit `f024e0e` (equal to the local `main`). Windows not verified.

- The dependency T34 has the status `done`.
- This gate changed no file under `src`, `tests`, `tools` or `assets`, so it has no `plan.md`.
- The skill and weapon tables under "Values to try" are equal to those of T34 (`diff` printed nothing). `python3 .scratch/T34-characters-7-to-12/compare_rows.py` compares T34 with the code and gave `0 differences in 489 values`.
- `cmake --preset release` and `cmake --build --preset release` gave exit 0, with no compiler warning. `ctest --preset release -j 12` gave `100% tests passed out of 965`.
- The line-ups of the sessions 7 to 13 ran without a window and without `--rounds`, with `--headless --seed 1 --ticks 75000 --skill 3`: exit 0 and `invalid=0` each. Rounds of team A and team B: 6 to 6, 6 to 5, 6 to 5, 4 to 8, 2 to 9, 4 to 8, and 6 to 7. In session 11 your team is the weaker one when only bots play. Session 13 starts with `--skill 1` for you, and this run used 3.
- Five players of one character against five of another, bots only, for all 66 pairs, with each side: `python3 .scratch/T35-gate-roster-of-12/balance.py` runs `build/release/project341 --headless --seed 1 --ticks 75000 --skill 3 --chars-a <five times one name> --chars-b <five times the other>`. All 132 runs gave exit 0 and `invalid=0`. Team A won 806 rounds and team B 760.

Rounds that the character of the row won, to rounds that the character of the column won. Each cell is the sum of two runs, about 24 rounds, so a single cell is rough. The last column is the share over all 11 opponents, about 260 rounds, with an error of about 3 points up or down.

| Row against column | Bolt | Mast | Kite | Wren | Flint | Moss | Pike | Dune | Rook | Vale | Ember | Quill | Share |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Bolt | – | 23 to 1 | 10 to 14 | 13 to 11 | 16 to 8 | 10 to 13 | 20 to 4 | 15 to 8 | 16 to 8 | 16 to 8 | 15 to 9 | 13 to 11 | 64 % of 262 |
| Mast | 1 to 23 | – | 2 to 22 | 5 to 19 | 2 to 22 | 4 to 20 | 7 to 17 | 3 to 21 | 4 to 20 | 6 to 18 | 3 to 21 | 3 to 21 | 15 % of 264 |
| Kite | 14 to 10 | 22 to 2 | – | 11 to 13 | 8 to 16 | 18 to 6 | 12 to 12 | 14 to 9 | 21 to 3 | 18 to 6 | 8 to 16 | 11 to 13 | 60 % of 263 |
| Wren | 11 to 13 | 19 to 5 | 13 to 11 | – | 10 to 14 | 6 to 17 | 15 to 9 | 12 to 11 | 16 to 8 | 14 to 9 | 9 to 14 | 11 to 13 | 52 % of 260 |
| Flint | 8 to 16 | 22 to 2 | 16 to 8 | 14 to 10 | – | 11 to 13 | 15 to 9 | 17 to 7 | 19 to 5 | 16 to 7 | 7 to 17 | 16 to 9 | 61 % of 264 |
| Moss | 13 to 10 | 20 to 4 | 6 to 18 | 17 to 6 | 13 to 11 | – | 16 to 8 | 14 to 7 | 14 to 10 | 18 to 5 | 13 to 10 | 16 to 8 | 62 % of 257 |
| Pike | 4 to 20 | 17 to 7 | 12 to 12 | 9 to 15 | 9 to 15 | 8 to 16 | – | 13 to 11 | 11 to 13 | 15 to 9 | 8 to 16 | 9 to 15 | 44 % of 264 |
| Dune | 8 to 15 | 21 to 3 | 9 to 14 | 11 to 12 | 7 to 17 | 7 to 14 | 11 to 13 | – | 15 to 8 | 15 to 8 | 8 to 15 | 12 to 12 | 49 % of 255 |
| Rook | 8 to 16 | 20 to 4 | 3 to 21 | 8 to 16 | 5 to 19 | 10 to 14 | 13 to 11 | 8 to 15 | – | 8 to 15 | 6 to 18 | 8 to 16 | 37 % of 262 |
| Vale | 8 to 16 | 18 to 6 | 6 to 18 | 9 to 14 | 7 to 16 | 5 to 18 | 9 to 15 | 8 to 15 | 15 to 8 | – | 6 to 16 | 10 to 14 | 39 % of 257 |
| Ember | 9 to 15 | 21 to 3 | 16 to 8 | 14 to 9 | 17 to 7 | 10 to 13 | 16 to 8 | 15 to 8 | 18 to 6 | 16 to 6 | – | 14 to 10 | 64 % of 259 |
| Quill | 11 to 13 | 21 to 3 | 13 to 11 | 13 to 11 | 9 to 16 | 8 to 16 | 15 to 9 | 12 to 12 | 16 to 8 | 14 to 10 | 10 to 14 | – | 54 % of 265 |

- These runs have one seed and half the ticks of T33, so a cell here is less exact than a cell there. The shares are not comparable with T33, because the opponents are others.
- Stuck events in these 132 runs: 11.4 on average for 75000 ticks. The limit of the match test, under 20, holds for its own line-ups and seeds only. 8 of the 132 runs have 20 or more, and the most is 32 (Dune against Ember). Their causes were not examined; `docs/BACKLOG.md` has two known causes from T32.
- Claude did not open the window: the sandbox of Claude has no display. No item of the checklist was tried, and the commands with `--bots 0` did not run, because `--headless` does not go with them. What the text above says about looks and reach comes from the code and from T34.
- Windows: not verified.
- The OWNER CHECK: closed by the owner on 2026-12-31 with the current values (decision 667). Claude saw no play session. `ctest --preset release -j 12` passed on the same code on 2026-12-31: 1053 tests, 0 failed. The open points of this gate that the owner did not name stay as the game has them.
