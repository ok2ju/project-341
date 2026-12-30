# T35 Gate: roster of 12

Status: todo
Depends on: T34
Read: PLAN sections 8, 14

## Do

### Checklist

- three rounds with each new character
- every new skill and weapon

### Values to try

the rows of the six new characters.

Current numbers, copied from the section "Night design (owner review pending)" of T34. PLAN does not have them yet. Every number is **[tune]**.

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

## Test scenarios

none

## Acceptance checks

- [ ] [owner] OWNER CHECK: the 12 characters are distinct, fair and fun.

## Results

_commands run, output summary, commit_
