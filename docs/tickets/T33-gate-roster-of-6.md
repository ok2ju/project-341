# T33 Gate: roster of 6

Status: todo
Depends on: T32
Read: PLAN sections 8, 14

## Do

### Checklist

- three rounds with each new character
- every new skill and weapon

### Values to try

the rows of the four new characters.

Current numbers, copied from the section "Night design (owner review pending)" of T32. PLAN does not have them yet. Every number is **[tune]**.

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

## Test scenarios

none

## Acceptance checks

- [ ] [owner] OWNER CHECK: the 6 characters are distinct, fair and fun.

## Results

_commands run, output summary, commit_
