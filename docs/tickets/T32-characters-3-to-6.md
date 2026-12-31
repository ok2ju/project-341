# T32 Characters 3 to 6

Status: done
Depends on: T31
Read: PLAN sections 5, 6, 7, 8, 9, 10, 11, 14

## Do

Starts as `blocked`: the owner first approves the full rows of four more characters, the exact rules of the effects and weapon kinds they need, who a Protect area reaches with the `aim_point` and `around_self` deliveries, and whether a vision cloud blocks bot sight and the `cone` and `aim_ally` deliveries. All of it goes into section 14 and section 8. The unblock step copies the approved rows into T33 and gives both `--chars` lists of the match test.

the four rows, the new deliveries, effects and weapon kinds, the damage steps and the `held` rule where they are the first to use them, their visuals, sounds and bot triggers, bot use of the new weapon kinds.

## Night design (owner review pending)

Claude drafted this section on 2026-12-30 under decision 461. It counts as approved rows and rules of PLAN 8, 9, 10 and 14 for this ticket until the owner changes it. PLAN itself does not change. Approved by the owner on 2026-12-31 (decision 667): its rows and rules are now in PLAN 8 and 14, and PLAN holds them. The heading stays, because T33 cites it by name. Every number is **[tune]**. The gate T33 copies its values from here.

The four characters are Kite, Wren, Flint and Moss. Reason: they are the next four archetype lines of PLAN 14, and no line needs a change.

Together they need:

| Part | New in this ticket | Left for T34 |
| --- | --- | --- |
| Deliveries | `up`, `back`, `around_self` | `move`, `line` |
| Effects | tether, speed factor, vision cloud, pull, slow trigger, damage reduction | air factor, teleport, knockback trigger |
| Weapon kinds | `Penetrating`, `Projectile` (straight and arcing, with splash), `Beam` | `Charge` |
| Bot triggers | `traverse`, `escape`, `zone_deny`, `ally_in_fight` | `self_low` |

No skill of the four is `held`. Reason: each works as `pressed`, which is simpler. So the column `input` and the `held` rule stay unbuilt and untested here (decisions 140 and 488).

### Skill rows

Every row has `input` = pressed. A dash is 0 in the code, and so is a column that a table leaves out. The three rows of a character are its Movement, its Control and its Protect skill, in this order.

The new rows go behind the old ones, in the order of this section: Kite, Wren, Flint and Moss are the characters 2 to 5, their weapons are 3 to 6 and their skills are 6 to 17. Each `draftWeight` is 1.0, the default. Reason: an ID is the index of a row and is part of the state hash.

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

### Deliveries

| Delivery | Exact rule | `pos2` of `SkillUse` |
| --- | --- | --- |
| `up` | direction (0, 0, 1) | the user's origin |
| `back` | the opposite of the flat forward vector of the yaw in `UserCmd`. The pitch does not count | the user's origin |
| `around_self` | the point is the user's origin | the user's origin |
| `aim_point` | as built: the point where the ray stops. The map stops the ray, players and clouds do not | the point |

**Who an area reaches at once.** This rule covers `aim_point` and `around_self` with an effect that happens on the use: knockback, pull, shield, heal over time, damage reduction.

- A Control skill reaches each living enemy whose origin is at most `radius` from the point.
- A Protect skill reaches each living player of the user's team, the user included, whose origin is at most `radius` from the point.
- Walls do not matter. Reason: Slow field already works this way, so there is one rule for every sphere.
- The reach is tested once, on the tick of the use. A player that enters later gets nothing, and a player that leaves keeps the effect. Reason: no new kind of lasting area.
- When it reaches nobody, the skill is not used and starts no cooldown, as PLAN 14 says for a delivery with no target. `around_self` with a Protect skill always reaches the user.

### Effects

| Effect | Exact rule |
| --- | --- |
| Tether | The state keeps the target point. Before step 1 of each move of the user (PLAN 6) while the effect runs: when the origin is at most 48 units (`kTetherArriveDistance`) from the point, the effect ends. Otherwise the velocity becomes `direction × amount`, with the direction from the origin to the point. Then the move goes on as usual, with friction, gravity and collision. The velocity stays when the effect ends |
| Speed factor | For `durationTicks`, the max speed of the user is `320 × amount`, on the ground and in the air. Walk and crouch keep their share of it. The speed limit for footsteps grows with it, so walking stays silent. A slow multiplies on top |
| Vision cloud | An area of `radius` for `durationTicks`. It blocks a line of sight when the shortest distance from the centre to the segment between the two ends of the line is at most `radius`. A cloud behind either end blocks nothing. So a player inside sees nobody and is seen by nobody. It holds for both teams and for the user |
| Pull | Each enemy reached gains velocity `direction × amount`. The direction runs from the enemy's origin raised by 24 to the point. With no direction nothing happens |
| Slow trigger | A placed area of `radius` that waits for `durationTicks`. When the origin of a living enemy is inside, each living enemy inside gets a slow of factor `amount` for `triggerTicks`, and the area ends |
| Damage reduction | As in PLAN 14. A player has one field for it. While one runs, a new one with a smaller `amount` changes nothing; any other replaces it |

- Tether sets the velocity and does not add to it. Reason: no overshoot, no swing and one number to tune. It also pulls to a point in the air, because `aim_point` allows one. 48 units is a little more than the corner of the player box, so the user always arrives at a wall, a floor or a ceiling. A push by an enemy during a tether lasts only until the next move, which sets the velocity again. When an obstacle holds the user, the effect runs to its end.
- The slow of a trigger is a timed effect of the player. `slowFactor` takes the smallest of it and of all slow areas, as PLAN 14 says for several slows. A new slow of a trigger replaces a running one. A cloud and a waiting trigger are areas too, but they slow nobody.
- The trigger is tested in step 2 of the tick, after the timers of the areas. Reason: the slow then acts on exactly `triggerTicks` moves. There is no arming time, so an enemy that already stands there is caught on the next tick. That is the simplest rule.
- A death ends the new timed effects of the player. A death of the user does not end its cloud or its trigger (decision 498). In `RoundEnd` the new effects go on (decision 499). A round start clears all of them.
- A cloud or a trigger with no free place in the area array is not used and starts no cooldown.

**What a vision cloud blocks**

| Line | Blocked | Reason |
| --- | --- | --- |
| Sight of a bot (perception) | yes | the cloud must work on bots as on a human |
| `cone` and `aim_ally` | yes | both ask for line of sight, and PLAN says "for everyone" |
| The triggers `ally_low` and `ally_in_fight` | yes | the skill behind them needs the same sight |
| The name tag of an enemy | yes | decision 512 asks for it |
| The marker of a teammate, the team list | no | they show through walls too |
| Hearing | no | it ignores walls too |
| Shots, projectiles, splash, the `aim_point` ray | no | the cloud is not solid (limit 1 of PLAN 14) |

### Signature weapons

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

- Rail: two body hits kill in 60 ticks. The base weapon needs 72 at 1600 units and 96 at 2048, because of its falloff. One head hit deals 82 and does not kill: that stays with the long rifle. One shot can hit several enemies, which is its niche. Bots use it from about the distance where the base weapon starts to lose damage.
- Launcher: from the first hit to the kill it takes 45 ticks, against 48 for the base weapon. The flight comes on top. Its niche is the corner: a miss of up to 140 units still hurts an enemy that the base weapon cannot hit.
- Lobber: two hits kill. It is slow in the open, because its niche is an enemy behind cover, where the base weapon does not hit at all. On flat ground it reaches 1128 units.
- Lance: 100 health in 34 ticks, against 48 for the base weapon. 2 damage would need 50 ticks and miss the target of PLAN 8, so 3 is the smallest whole number that works. A full magazine is 0.8 s of beam.
- The splash weapons and the lance have no head and leg multiplier. Reason: splash and bots aim at the feet, and 3 × 0.85 would round to 2.
- A shot at the own feet together with a jump gives at most 270 + 150 units per second with the launcher and 270 + 200 with the lobber, which is 110 and 138 units of height. More shots at a wall beside the player lift it to about 155 with the launcher, for 90 health, and no higher with the lobber. The shelf at 192 needs 174 with the step, so it stays closed without a Movement skill (PLAN 7). With a `knockback` of 4 two shots of the launcher reach about 256, and with 3 three shots reach about 204, so 2.5 is the limit. A strong push is the niche of Quill (PLAN 14).
- With a reduction of 0.25 the lance deals 2 per tick, a third less, because every step rounds down.

`beamRange` is a new column, for `Beam` only, like `projectileSpeed` for `Projectile`. Reason: a falloff to 0 would draw a beam that reaches further than it hurts.

### Weapon kinds

**`Penetrating`**

- One trace against the map gives the end. Each living enemy whose hit volumes the line meets before that end is hit, with its own zone and its own distance. The shot loses no damage when it passes through a player.
- The hits apply in slot order. Reason: they do not depend on each other.
- One `WeaponFire`, one `Impact` at the end on the map with `other` = `kNone`, one `Damage` for each enemy (ADR 6.7).

**`Projectile`**

- The shot takes its direction, its spread and its recoil like a trace. The launch is in step 3 of the tick, and the projectile makes its first move in step 4 of the same tick.
- The projectile starts 14 units along the shot direction from the eye. When a trace over these 14 units hits an enemy or the map, no projectile starts and the impact is there, at once in step 3. The shot still counts: it has a `WeaponFire`, uses ammunition and sets the refire timer.
- With no free place the shot does not happen, also when the first 14 units are blocked: no `WeaponFire`, no ammunition, no refire time, no random number.
- One tick of a projectile: with `gravity`, the vertical speed changes by 800 × dt as in the gravity formula of PLAN 6, and the move uses the mean of the old and the new value. Then `traceShot` for the owner runs over the way of the tick.
- Projectiles move in array order. A new one takes the first free place. `ticksLeft` starts at 1875 (15 s), and 0 is a free place. Step 4 moves a projectile and then takes 1 from `ticksLeft`, so it makes at most 1875 moves. A projectile whose time ends has an impact where it is, with splash. Reason: ADR 6.7 wants an `Impact` when a projectile ends, and one path for every end is simplest.
- An impact emits one `Impact` with `pos` = `pos2` and `other` = the player that was hit directly. Then come the direct hit and the splash.
- Splash reaches each living enemy but the one hit directly, and the owner when it lives. They are handled in slot order. The distance and the line of sight are those of PLAN 8: the line of sight tests the map only, so neither players nor clouds stop splash.
- The projectiles of a dead owner fly on and count kills for it. A round start removes all projectiles.
- In `RoundEnd` projectiles fly and have impacts, but they give no damage and no knockback.

**`Beam`**

- It follows the rules of `Hitscan`, with one trace of `beamRange` in place of 8192. `fireInterval` 1 gives a trace on every tick while fire is held, and each tick takes 1 from the magazine. No other rule of firing, reload or switch changes.
- The state counts the shots of the running beam in `beamShots`. A tick without a shot of a beam sets it to 0.
- `WeaponFire` comes with shot 1, 13, 25 and so on of a beam: every 12 ticks (`kBeamEventTicks`), the fire interval of the base weapon. Reason: the fire sound, the hearing of bots and the bursts of bots then work as they are.
- `Impact` and `Damage` come on every tick.

**Damage steps that this ticket builds first**

- Step 2, knockback: `direction × knockback × d` with the `d` of step 1. Splash with no direction pushes straight up, as decision 505 does for a skill.
- Step 3, own splash: half damage, and the full knockback of step 2.
- Step 4, damage reduction: `d = floor(d × (1 − amount))`. It also holds for own splash.
- `Damage.amount` is `d` after step 4: what the shield and the health take together. When this is 0, there is no `Damage` event, but the push of step 2 stays.
- For splash, `Damage.zone` and `Death.zone` are `None`, and `Damage.pos` is the point of the player box nearest to the impact.
- A death by own splash has `other` = the victim. It counts one death and no kill.

### Bots

**Triggers**

| Trigger | Exact rule | Aim point |
| --- | --- | --- |
| `traverse` | The bot holds no belief about any enemy, also none that it has not reacted to. It travels along a path, and the way from its origin through all waypoints still ahead is longer than `t1`. The last free waypoint is at least `t2` units from its origin | the last free waypoint |
| `escape` | Health is under `t1` and an enemy is visible | the nearest visible enemy |
| `zone_deny` | The enemy team is the zone holder of the last tick, and the centre of the zone is at most `t1` units from the bot | the centre of the zone |
| `ally_in_fight` | A living teammate within `t1` units of the eye, in line of sight, is in a fight | that teammate. With several, the one with the lowest health, as decision 531 |

- A free waypoint: the player box, raised by the step height of 18, moves from the bot to it in a straight line and hits no map. For a row with a `range`, the floor under the waypoint is also at most `range` units from the eye. The last one is the last in the order of the path, not the one with the largest distance. The path is the one of the last command, because the skill stage runs before the movement.
- **Change of a PLAN rule, for the owner.** PLAN 9 names "the next waypoint" and gives `traverse` one threshold. Waypoints are 32 units apart, so a tether to the next one would end at once, and Lift would throw the bot against the next corner. So the last free waypoint counts, and `t2` is its smallest distance.
- With `up`, `self` and `around_self` the bot needs no aim and presses at once. With `back` it faces the enemy and presses when its view arrives.
- `aim_point`: the bot aims at the floor under the aim point, and decision 547 holds. For a skill with `radius` 0, which is Tether, the ray may stop up to `kTetherArriveDistance` before that floor.
- An `aim_ally` skill whose trigger names no teammate does not exist among the four, so T34 builds that rule.
- Kite is no target of "Retreat to teammates", because Brace works on Kite only. Wren, Flint and Moss are (decision 536).
- Bots do not walk around a trigger or a slow area. Reason: PLAN 9 has no such rule.

**Weapons**

- The choice by range, the reload and the rule about stopping do not change. The rail has `spreadMove` above 0.02, so the bot stops to shoot. The other three fire in a strafe.
- Lead, for `Projectile`: `t` = distance to the enemy / `projectileSpeed`. The aim is the believed position plus the horizontal velocity × `t`. One repeat with the distance to that aim gives the final `t` and the final aim. Every distance runs from the eye, and the 14 units of the start do not count. Reason: two steps are enough at these speeds.
- A belief gets the velocity of the enemy and whether it is grounded, both from sight. A sound gives zero and grounded.
- With splash, the aim is the middle of the bottom of the body box when the enemy is grounded, and the centre of the body box when not. The head aim share does not count.
- With `gravity`, the pitch is the lower of the two angles that reach the aim. With `v` = `projectileSpeed`, `g` = 800, the horizontal distance `h` and the height `z` of the aim above the eye: `tan(pitch) = (v² − sqrt(v⁴ − g × (g × h² + 2 × z × v²))) / (g × h)`. In the repeat `t` is `h / (v × cos(pitch))`, and the pitch is computed again for the final aim. With no such angle the bot does not fire.
- The predicted impact is the end of a ray to the aim, or the aim itself with `gravity`. The bot does not fire when that point is at most `splashRadius` from the nearest point of its own box.
- `Beam`: the bursts of the difficulty table count `WeaponFire`, so one shot of the table is 12 ticks of beam. No code of its own.

### Looks and sounds

**Models.** Boxes relative to the origin, +X in front and +Y on the left. A script checked the limits of decision 509: inside the body box and outside the head box at every yaw.

| Character | Boxes (min to max) | Look |
| --- | --- | --- |
| Kite | (−13, −7, 6) to (−10, 7, 28); (−10.5, −3, 8) to (−5.5, 3, 14) | a tall plate behind the head, on a mount |
| Wren | (−12, 3, 0) to (−5.5, 7.5, 16); (−12, −7.5, 0) to (−5.5, −3, 16); (5, −8, −1) to (8.5, 8, 3) | two tubes on the back and a belt |
| Flint | (−6.4, 10, 8) to (6.4, 13.5, 25); (5, −7, 1) to (9, 7, 8); (−10, −9, 1) to (−5, 0, 12) | one high shoulder pad on the left, a chest bag, a pack on the right |
| Moss | (−12, −8, 1) to (−5, 8, 17); (5, 2, −1.5) to (9.5, 9, 6); (5, −9, −1.5) to (9.5, −2, 6) | a wide hump and two front bags |

**Weapon views.** Camera space, as the column `viewBoxes`. Each ends at Z −20, like the others.

| Weapon | Boxes (min to max) |
| --- | --- |
| Rail | (3.2, −4.4, −12) to (4.4, −2.6, −4.5); (3.3, −4, −20) to (4.3, −3.6, −12); (3.3, −3.2, −20) to (4.3, −2.8, −12); (3.4, −5.6, −9.5) to (4.2, −4.4, −8) |
| Launcher | (2.6, −4.8, −20) to (5, −2.4, −9); (3, −4.4, −9) to (4.6, −2.8, −4.5); (3.4, −6.2, −13) to (4.2, −4.8, −11) |
| Lobber | (2.6, −5.2, −12) to (5, −2.6, −8); (3, −4.4, −20) to (4.6, −2.8, −12); (3.3, −4.4, −8) to (4.3, −3.2, −4.5); (3.4, −6.4, −11) to (4.2, −5.2, −9) |
| Lance | (3, −4.8, −13) to (4.6, −2.8, −5); (2.6, −4, −20) to (3.1, −3.4, −13); (4.5, −4, −20) to (5, −3.4, −13); (3.4, −6, −10) to (4.2, −4.8, −8.5) |

**Effects**

- A vision cloud is drawn opaque, also from the inside. When the eye of the camera is inside a cloud, the whole 3D view has the colour of the cloud and the HUD stays. Reason: the translucent sphere of the other areas would block the sight of bots but not of the human.
- A trigger is a translucent area volume that both teams see, like Slow field (decision 519). Reason: a trap that nobody can see gives no counterplay.
- The order of the tints is gravity, shield, heal, damage reduction, speed, slow. The slow of a trigger tints its victim in the colour of the trigger, although the row has the kind area volume. Reason: the victim must see why it is slow.
- Tether, Drag and Cover show a beam from the user to the point. Reason: a burst starts at the user and would not show where the skill acts.
- A projectile is a small bright box of 6 units with a line of 40 units behind it, blended between two ticks like a player. It is blended only when its place held the same projectile one tick before, which is when the old `ticksLeft` is the new one plus 1. Otherwise it is drawn where it is now. Reason: a new projectile would fly in from the origin of the map or from the last user of its place.
- An `Impact` of a weapon with splash gives an explosion in place of the sparks: 60 particles for 30 ticks that fly as far as `splashRadius`, so the player sees the reach.
- An `Impact` of a `Beam` gives the tracer but no sparks. Reason: 125 impacts per second would fill the pool with sparks.

**Sounds**

- The fire sounds of the three kinds exist. One new sound, `explosion`, plays for an `Impact` of a weapon with splash, at `pos2`, for every player. `tools/gen_sounds.py` makes it, and it closes the item in `docs/BACKLOG.md`.
- The hit sound of a beam plays only on ticks with a `WeaponFire` of the attacker, for the same reason as above.
- The trigger makes no sound when it fires. Reason: PLAN 10 gives one sound per effect kind, for the use.

### State

`WorldState` gets `projectiles[128]`: origin, velocity, ticks left, owner, weapon. `PlayerState` gets a timed effect each for the tether, the speed factor, the damage reduction and the slow of a trigger, the target point of the tether, and `beamShots`. A round start resets all of them. A death ends the timed effects and `beamShots`.

### The match test

Both lists have 5 names, for the default `teamSize`. Each new character plays on both teams, and all 6 characters play.

- `--chars-a Kite,Wren,Flint,Moss,Bolt`
- `--chars-b Moss,Flint,Wren,Kite,Mast`

Limits: those of the match test of T23. Reason: this is what the Accept line asks for. The test also prints the uses of each skill per seed but does not require them, because `zone_deny` needs a running enemy counter.

### Locked tests of older tickets that this design touches

A hint for "Invalidates" of `plan.md`, from a search and not from a build:

- T28 `use_test.cpp`: the list of effects that may have a duration of 0 needs `Pull`.
- T14 `visuals.h`: a new `ParticleKind` for the explosion.
- T16 `cues.h`, `table_test.cpp`, `cue_test.cpp`, `device_test.cpp`: the new sound and the cue of an `Impact` with splash.
- T30 `trigger_test.cpp` calls `skillAim` with `.beliefs` and `.newFight` only. New fields of `SkillSituation`, such as the path and the "in a fight" state, go behind these two and have a default value. Then this test needs no change.
- The auto-draft now picks from 6 characters, so each older test that runs matches without fixed characters plays other matches. The plan step must run the matches of T22, T23, T24 and T26 early.

### Open points for the owner

- A full shield of 50 and Brace together let a player survive one head hit of the long rifle, with 30 health. PLAN 14 promises the kill for the shield alone. It takes the Protect skills of several players, so nothing changes.
- A pull and a downward knockback push a grounded player along the floor at full speed, as decision 507 describes.
- A crouched player in the slow of a trigger is close to a root for 2 s, as decision 501 describes for Slow field.
- Two blocks of 96 units in the court are for a teammate boost only (PLAN 7). Dash and Lift already reach them, and so does a jump with a shot at the own feet, for 30 or 40 health. PLAN 7 can say "without a skill or splash", or the owner lowers `knockback` to 1.

## Test scenarios

Folder: tests/acceptance/T32-characters-3-to-6/
Run: `ctest --preset debug -L T32-characters-3-to-6`, and `ctest --preset release -L T32-characters-3-to-6` for the `slow` cases

Tests commit: `7c53cb1`. The column "Today" is the result before the code.

Today the program does not compile. The first error of each of its 17 source files is the missing function `isCloudBetween` of `sim/skill.h`, which `plan.md` names (`roster.h:16`). Two builds gave the same errors.

The column "Today" gives the first failed line with the interface declared and empty bodies (plan step 1). The 95 cases of the first version all fail there, twice with the same lines. The night review added three cases (marked "added in review"). They were not run in these two states. By reading, they stop at the missing character, like the others. Most stop at the missing character. So the second line shows the first failure with the new rows of the three tables and still no code. The column "Green at" was measured: the reference was added step by step, and no case that passed after one step failed after a later one.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| tables: the names and the IDs of the characters 0 to 5 and the columns of a kind | R1 | fails: `REQUIRE( characterTable().size() >= kNames.size() )`. The rows alone turn it green | step 2 |
| time to kill: each fast signature weapon beats the base weapon at its own distance (table) | R2 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| delivery: up is up at any view and back is level and opposite to the yaw (table) | R3 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| reach: a sphere counts once and at the radius and through walls (table: 4 skills) | R4 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| reach: a player that enters later gets nothing and one that leaves keeps the effect (table: 4 skills) | R4 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| reach: rally and canopy reach the user | R4 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| reach: a sphere that reaches nobody is not used and starts no cooldown (table) | R5 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| targets: control acts on enemies only and protect on the own team only (table: both skills of 6 characters) | A2 | fails: `the roster has no such character`. With the rows only: `CHECK( isCloudBetween(world.state(), user, enemy) )` | step 2 |
| tether: every move starts with direction times amount until the user is near the point | R6 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector(playerOf(world, kUser).tetherPoint, point) )` | step 2 |
| tether: it ends at the arrive distance and pulls just outside of it | R6 | fails: `the roster has no such character`. With the rows only: `CHECK( (playerOf(world, kUser).tetherEffect.ticksLeft > 0) == isPulled )` | step 2 |
| tether: on the floor the friction acts on the velocity that it sets (added in review) | R6 | expected, not run: `the roster has no such character` | expected: step 2 |
| tether: behind an obstacle it ends after its duration (both sides of the last move) | R6 | fails: `the roster has no such character`. With the rows only: `CHECK( playerOf(world, kUser).tetherEffect.ticksLeft > 0 )` | step 2 |
| tether: a push during it lasts until the next move | R6 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector(playerOf(world, kUser).velocity, pulledVelocity(world, before)) )` | step 2 |
| tether: it never puts the user into a brush or into a player (table: 60 views) | R6 | fails: `the roster has no such character`. With the rows only: `CHECK( journeys > views / 2 )` | step 2 |
| speed factor: walking and running and crouching and the air follow it (table) | R7 | fails: `the roster has no such character`. With the rows only: `CHECK( isNear(speed, move.maxSpeed * amount * row.share * slow, 0.5f) )` | step 2 |
| speed factor: it acts on exactly its duration of moves (floor and air) | R7 | fails: `the roster has no such character`. With the rows only: `CHECK( isNear(firstGain(world, isOnGround), normal * sprint().row().amount, 0.01f) )` | step 2 |
| pull: an enemy gains direction times amount toward the point from the raised origin | R10 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector(gainOf(world, idle, kEnemy), glm::normalize(point - raised) * drag().row().amount) )` | step 2 |
| pull: another player stops a pulled player | R10 | fails: `the roster has no such character`. With the rows only: `CHECK( (playerOf(world, kEnemy).origin.x < blocker.x) == !isBlocked )` | step 2 |
| slow trigger: it waits for its own team and an enemy fires it (both sides of the radius) | R11 | fails: `the roster has no such character`. With the rows only: `CHECK( activeAreas(world) == 0 )` | step 2 |
| slow trigger: the slow acts on exactly its ticks of moves after the tick of the use | R11 | fails: `the roster has no such character`. With the rows only: `CHECK( activeAreas(world) == 1 )` | step 2 |
| slow trigger: it does not slow an enemy inside before it fires (added in review) | R11 | expected, not run: `the roster has no such character` | expected: step 2 |
| slow trigger: it ends after its duration without firing | R11 | fails: `the roster has no such character`. With the rows only: `CHECK( activeAreas(world) == 0 )` | step 2 |
| slow trigger: the smallest slow counts and a new one replaces a running one and a cloud slows nobody | R11 | fails: `the roster has no such character`. With the rows only: `CHECK( isNear(firstGain(clouded, kEnemy), normal, 0.01f) )` | step 2 |
| damage reduction: a trace takes floor of damage times the rest before the shield (table: base weapon and lance) | R12 | fails: `the roster has no such character`. With the rows only: `REQUIRE( running(playerOf(world, kUser).reductionEffect) == Running{brace().row().durationTicks, brace().id()} REQUIRE( 0 ticks of skill 255 == 625 ticks of skill 8 ) …` | step 3 |
| damage reduction: it covers its duration and an equal one renews it | R12 | fails: `the roster has no such character`. With the rows only: `CHECK( damageNow(world) == reduced )` | step 3 |
| death: it ends the new effects of the victim and its cloud and its trigger go on (both slots as the victim) | R13 | fails: `the roster has no such character`. With the rows only: `CHECK( effect.value == kNotRunning )` | step 2 |
| round end: the new effects and the cloud and the trigger go on | R13 | fails: `the roster has no such character`. With the rows only: `CHECK( effect.value.ticks == left )` | step 2 |
| round start: no new effect and no projectile is left and play goes on as without them | R13 | fails: `the roster has no such character`. With the rows only: `CHECK( activeProjectiles(used) == 0 )` | step 3 |
| full area array: a cloud and a trigger are not used and start no cooldown | R13 | fails: `the roster has no such character`. With the rows only: `CHECK( uses(world) == "" )` | step 2 |
| cloud: it blocks a line that comes within its radius between both ends (table) | R8 | fails: `the roster has no such character`. With the rows only: `CHECK( isCloudBetween(state, from, to) == row.isBlocked )` | step 2 |
| cloud: a bot sees no enemy through it but still hears it (table: both teams) | R9 | fails: `the roster has no such character`. With the rows only: `CHECK( senses::seesNow(world, mind.bot, enemy) == row.isSeen )` | step 5 |
| cloud: a cone and an aim at an ally find nobody through it (table: 3 skills) | R9 | fails: `the roster has no such character`. With the rows only: `CHECK( uses(world) == "" )` | step 2 |
| cloud: a bot aims no help at a teammate behind it (table: 4 skills with 2 triggers) | R9 | fails: `the roster has no such character`. With the rows only: `CHECK_FALSE( skillAim(world, kUser, skill.row(), situation).has_value() )` | step 5 |
| cloud: a shot and a projectile and splash and the ray of an aim point pass it (table) | R9 | fails: `the roster has no such character`. With the rows only: `CHECK( signature::damageTo(clouded, kEnemy) > 0 )` | step 3 |
| rail: three enemies in a line get their own zone and the full damage in slot order | R14 | fails: `the roster has no such character`. With the rows only: `REQUIRE( world.events().size() == expected.size() )` | step 3 |
| rail: an enemy behind the wall and a teammate and a dead player get nothing | R14 | fails: `the roster has no such character`. With the rows only: `CHECK( int{actual.other} == int{expected.other} )` | step 3 |
| shot: it follows the view plus the recoil and stays in the spread and adds its recoil (table: rail and launcher and lobber) | R14, R15 | fails: `the roster has no such character`. With the rows only: `REQUIRE( along > 0.0f )` | step 3 |
| beam: a trace and a Damage on every tick and a WeaponFire on every 12th | R22 | fails: `the roster has no such character`. With the rows only: `CHECK( playerOf(world, kUser).beamShots == shot )` | step 3 |
| beam: it ends with the magazine | R22 | fails: `the roster has no such character`. With the rows only: `CHECK( playerOf(world, kUser).beamShots == shot )` | step 3 |
| beam: it hits at its range and not beyond | R22 | fails: `the roster has no such character`. With the rows only: `CHECK( shots::eventsOf(world, EventType::Damage).size() == (isHit ? 1U : 0U) )` | step 3 |
| launch: the start and the first move and the ammunition and the refire time (table: launcher and lobber) | R15 | fails: `the roster has no such character`. With the rows only: `CHECK( shots::eventTypes(world) == "WeaponFire" )` | step 3 |
| launch: a wall or an enemy in the first 14 units gives the impact in the same tick | R15 | fails: `the roster has no such character`. With the rows only: `CHECK( impact.pos == impact.pos2 )` | step 3 |
| launch: with no free place nothing happens (table: a free way and a blocked start) | R15 | fails: `the roster has no such character`. With the rows only: `CHECK( shots::eventTypes(world) == shots::eventTypes(idle) )` | step 3 |
| flight: straight without gravity and an arc with it (table: launcher and lobber) | R16 | fails: `the roster has no such character`. With the rows only: `CHECK( wrong.count == 0 )` | step 3 |
| flight: it passes the own team and a dead player and an enemy or a thin wall stops it (table) | R16 | fails: `the roster has no such character`. With the rows only: `CHECK( (farthest > kWallX) == !row.isStopped )` | step 3 |
| flight: the last tick gives an impact with splash in the air after its move | R16 | fails: `the roster has no such character`. With the rows only: `CHECK( world.state().projectiles[0].ticksLeft == 1 )` | step 3 |
| impact: the direct hit comes first and then the splash in slot order | R17 | fails: `the roster has no such character`. With the rows only: `CHECK( shots::eventTypes(world) == "Impact Damage Damage Death Damage" )` | step 3 |
| impact: a direct hit has the damage of its zone (table: 3 zones) | R17 | fails: `the roster has no such character`. With the rows only: `REQUIRE( found.size() == 1U )` | step 3 |
| owner: the projectile of a dead owner flies on and counts its kill | R21 | fails: `the roster has no such character`. With the rows only: `REQUIRE( found.size() == 1U )` | step 3 |
| round end: a projectile flies and has an impact but gives no damage and no push | R21 | fails: `the roster has no such character`. With the rows only: `CHECK( world.state().projectiles[0].origin.x > before + 1.0f )` | step 3 |
| draw: two projectiles kill both teams in one tick | R21 | fails: `the roster has no such character`. With the rows only: `CHECK( shots::eventsOf(world, EventType::Death).size() == 2U )` | step 3 |
| splash damage: it falls in a line to 0 at the radius (table) | R18 | fails: `the roster has no such character`. With the rows only: `CHECK( splashDamage(row, 0.0f) == row.damage )` | step 3 |
| splash: the nearest point of the box gives the damage and the raised origin the push (table: 5 points) | R18, R19 | fails: `the roster has no such character`. With the rows only: `REQUIRE( found.size() == 1U )` | step 3 |
| splash: a visible origin is enough when every corner is hidden (added in review) | R18 | expected, not run: `the roster has no such character` | expected: step 3 |
| splash: a wall that hides the origin and all corners stops it and one visible corner does not (table) | R18 | fails: `the roster has no such character`. With the rows only: `CHECK( shots::eventsOf(world, EventType::Impact).size() == 1U )` | step 3 |
| knockback: a direct hit pushes along the flight with the full damage | R19 | fails: `the roster has no such character`. With the rows only: `REQUIRE( found.size() == 1U )` | step 3 |
| own splash: half of the damage and then the reduction with the full push (table) | R12, R19, R20 | fails: `the roster has no such character`. With the rows only: `REQUIRE( found.size() == 1U )` | step 3 |
| knockback: with no direction it goes straight up | R19 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector(gainOf(world, idle, kUser), pushOf(launcher(), kUpward, static_cast<float>(launcher().row( CHECK( false ) …` | step 3 |
| knockback: it stays when the damage rounds to 0 and then there is no Damage event | R19 | fails: `the roster has no such character`. With the rows only: `no distance gives 1 damage` | step 3 |
| own splash: a death by it counts one death and no kill | R20 | fails: `the roster has no such character`. With the rows only: `REQUIRE( found.size() == 1U )` | step 3 |
| memory: a tick with every new part allocates nothing and a restored copy goes on with the same hash (6 copy points) | R23 | fails: `the roster has no such character`. With the rows only: `CHECK( content.tether )` | step 3 |
| traverse: a long free way in the path of a bot that knows no enemy (table: 3 skills and 10 paths) | R24 | fails: `the roster has no such character`. With the rows only: `CHECK( aim.has_value() == place.isTrue )` | step 5 |
| traverse: a tether goes to the last waypoint with its floor in the range | R24 | fails: `the roster has no such character`. With the rows only: `REQUIRE( aim.has_value() )` | step 5 |
| traverse: a ledge near the end of the ray does not stop a tether and one far from it does (table: 2 ledges) | R24 | fails: `the roster has no such character`. With the rows only: `CHECK( aim.has_value() == isTrue )` | step 5 |
| escape: low health and a visible enemy (table: 6 rows) | R24 | fails: `the roster has no such character`. With the rows only: `CHECK( aim.has_value() == place.point.has_value() )` | step 5 |
| zone deny: the enemy team holds the zone and its centre is near (table: 6 rows) | R24 | fails: `the roster has no such character`. With the rows only: `CHECK( aim.has_value() == place.isTrue )` | step 5 |
| zone deny: on arena01 the aim is the centre of the zone from most places near it | R24 | fails: `the roster has no such character`. With the rows only: `CHECK( uses * 2 > places )` | step 5 |
| ally in fight: the weakest teammate that fights in view (table: 2 skills and 9 rows) | R24 | fails: `the roster has no such character`. With the rows only: `CHECK( aim.has_value() == (place.wanted >= 0) )` | step 5 |
| press: a bot on a long way uses Tether and Lift and Sprint and none with an enemy in view (table: 3 skills) | R25 | fails: `the roster has no such character`. With the rows only: `REQUIRE( playToPress(duel, skill, mostCalls()) )` | step 5 |
| press: an enemy that the bot has not reacted to stops Tether and Lift and Sprint (table: 3 skills) | R25 | fails: `the roster has no such character`. With the rows only: `CHECK( playToPress(duel, skill, calls) == !hasEnemy )` | step 5 |
| press: a bot in a fight uses Hop and Smoke and Blast and Brace (table) | R25 | fails: `the roster has no such character`. With the rows only: `REQUIRE( playToPress(duel, skill, mostCalls()) )` | step 5 |
| press: a bot gives Cover and Canopy to the teammate that fights (table: 2 skills and a bot or the human) | R25 | fails: `the roster has no such character`. With the rows only: `REQUIRE( playToPress(duel, skill, mostCalls(), true) )` | step 5 |
| press: a bot heals itself and its teammate with Rally | R25 | fails: `the roster has no such character`. With the rows only: `REQUIRE( skills::uses(duel.world) == skills::useOf(skill, kUser) )` | step 2 |
| press: a bot pulls a group together with Drag and leaves a smaller one alone | R25 | fails: `the roster has no such character`. With the rows only: the `CHECK` of `gainToward` for the first enemy | step 2 |
| press: a bot puts Snare on the zone of the enemy and not on its own | R25 | fails: `the roster has no such character`. With the rows only: `REQUIRE( playToPress(duel, skill, isEnemy ? calls : 2 * calls) == isEnemy )` | step 5 |
| belief: a seen enemy has its velocity and its footing and a heard one is at rest on the floor | R27 | fails: `CHECK( belief->velocity == playerOf(world, kEnemy).velocity )` | step 5 |
| projectile aim: two steps of lead and a flight that arrives (table: 2 weapons and 10 targets) | R28 | fails: `the roster has no such character`. With the rows only: `REQUIRE( aim.has_value() )` | step 5 |
| projectile aim: without splash it is the middle of the body or of the head | R28 | fails: `the roster has no such character`. With the rows only: `REQUIRE( aim.has_value() )` | step 5 |
| projectile aim: the lobber has none beyond its reach also when only the led point is beyond (table) | R28 | fails: `the roster has no such character`. With the rows only: `CHECK( projectileAim(bot, row, target, false).has_value() == place.isReached )` | step 5 |
| choice: the signature weapon of each new character inside its range (table) | R29 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| own splash: no fire at an enemy so near that the splash reaches the bot (table) | R29 | fails: `the roster has no such character`. With the rows only: `CHECK( (fires > 0) == (beyond > 0.0f) )` | step 5 |
| own splash: a bot does not fire the launcher into a near wall (table: 3 fields) | R29 | fails: `the roster has no such character`. With the rows only: `CHECK( (fires > 0) == row.isFiring )` | step 5 |
| no angle: a bot does not fire the lobber at an enemy that it cannot reach | R29 | fails: `the roster has no such character`. With the rows only: `CHECK( (fires > 0) == (speed == 0.0f) )` | step 5 |
| stop: a bot shoots the rail at rest and the other three in a strafe (table) | R29 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| burst: a burst of the lance ends after its count of WeaponFire events | R29 | fails: `the roster has no such character`. With the rows only: `CHECK( impacts > 4 * static_cast<int>(ticks.size()) )` | step 3 |
| retreat: a hurt bot goes to Wren and Flint and Moss and not to Kite (table) | R26 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| looks: an impact with splash is an explosion as wide as the splash (table: 2 weapons on the map and on a player) | R30 | fails: `the roster has no such character`. With the rows only: `CHECK( countOf(*effects, ParticleKind::Explosion) == kExplosionParticles )` | step 4 |
| looks: a beam gives its tracer and no sparks (table: lance and rail) | R30 | fails: `the roster has no such character`. With the rows only: `CHECK( countOf(*effects, ParticleKind::Spark) == (gun.name == "lance" ? 0 : kSparksPerImpact) )` | step 4 |
| looks: the first running effect in the fixed order gives the tint (table: 6 effects and each pair) | R30 | fails: `the roster has no such character`. With the rows only: `CHECK( colourOf(rows[i]) != teamColor(teamOf(kEnemy)) )` | step 4 |
| looks: only a cloud is opaque and it fills the view from inside (table: 3 places) | R30 | fails: `the roster has no such character`. With the rows only: `CHECK( volumes.volumes[2].isOpaque )` | step 4 |
| looks: a projectile is blended with itself only and its trail is behind it (table: 5 places) | R30 | fails: `the roster has no such character`. With the rows only: `CHECK( shapesOf(old, now, 0.0f) == at(from) )` | step 4 |
| looks: a cloud hides the name tag of an enemy and not the marker of a teammate (table: with and without) | R9 | fails: `the roster has no such character`. With the rows only: `CHECK( huds::textsOf(layout, HudElement::NameTags) == (hasCloud ? "" : "Bolt") )` | step 4 |
| sound: an impact with splash is an explosion at its place for every player (table: each weapon and 3 listeners) | R31 | fails: `CHECK( withSplash >= 2 )` | step 4 |
| sound: the hit of a beam is heard once for each WeaponFire (table: 8 counts and 1 s of beam) | R31 | fails: `the roster has no such character`. With the rows only: `CHECK( actual.has_value() == expected.has_value() )` | step 4 |
| sound: the explosion has its own file in the format of the others | R31 | fails: `REQUIRE( bytes.has_value() )` | step 4 |
| match: all characters fight on arena01 with seed 1 (`slow`) | A4 | fails: `the roster has no such character` | step 6 |
| match: all characters fight on arena01 with seed 2 (`slow`) | A4 | fails: `the roster has no such character` | step 6 |
| match: all characters fight on arena01 with seed 3 (`slow`) | A4 | fails: `the roster has no such character` | step 6 |

Reading order: `roster.h`, `table_test.cpp`, `reach_test.cpp`, `movement_effect_test.cpp`, `area_test.cpp`, `life_test.cpp`, `cloud_test.cpp`, `shot_test.cpp`, `projectile_test.cpp`, `splash_test.cpp`, `memory_test.cpp`, `trigger_test.cpp`, `press_test.cpp`, `aim_test.cpp`, `bot_weapon_test.cpp`, `looks_test.cpp`, `sound_test.cpp`, `match_test.cpp`.

Not tested:

- A3 and R32: the other test programs. See "Older tests".
- M1 to M6: commands in `plan.md`. M1 compares the numbers of the rows with the design. No test here does.
- R12, a second reduction with a smaller or a larger `amount`: the table has one row with this effect. A variant of the reference with the wrong rule passes all tests. T34 can close this with its rows.
- R11, that the smallest of several slows counts: Snare and Slow field have the same factor, 0.5. The case shows that the two do not multiply. It cannot tell the smallest from the largest. It can when the owner tunes one of them, or T34 adds another slow.
- What is drawn: the opaque sphere, the full screen in the colour of a cloud, the box and the line of a projectile. M4 and M5 run it, and the owner looks at it at T33.
- The explosion as a sound. The test reads the format of the file only.
- Crouching in a slow with Sprint: friction holds a player that is this slow (decision 501), so R7 leaves the pair out.
- Windows.

Before the program compiles, the unlock step must change `visuals.h` of T14 and `cues.h` of T16, and `use_test.cpp` of T28 and `match_test.cpp` of T24, as "Invalidates" of `plan.md` says. `looks_test.cpp` and `sound_test.cpp` include the first two.

## Acceptance checks

- [x] [test] one test for each new rule.
  - Command: `ctest --preset debug -L T32-characters-3-to-6`. The table above names the rule of each case, R1 to R31.
- [x] [test] These table tests pass for all 6 characters: the target rule of T28 (Control skills do not affect teammates; Protect skills do not affect enemies), the head part and the skill row mapping of T29, and the trigger check of T30.
  - Command: the same command, the case `targets:`, and `ctest --preset debug -L "T29-skill-and-character-visuals|T30-bot-skill-and-weapon-use"`.
- [x] [test] `slow`, the smoke test of milestone 6: the match test of T23 with all 6 characters.
  - Command: `ctest --preset release -L T32-characters-3-to-6`, the three cases `match:`.

`plan.md` adds six `[manual]` checks:

- [x] M1: the rows equal the design.
  - Command: `python3 .scratch/T32-characters-3-to-6/compare_rows.py`
  - Pass: `0 differences`.
- [x] M2: the tick time.
  - Command: `ctest --preset timing -L T23-headless-matches`, and `build/release/project341 --headless --ticks 75000 --seed 1 --chars-a Kite,Wren,Flint,Moss,Bolt --chars-b Moss,Flint,Wren,Kite,Mast`
  - Pass: the 99 % tick time is at most 1.0 ms in both.
- [x] M3: Bolt and Mast play as before.
  - Command: `build/release/project341 --headless --ticks 75000 --seed S --chars-a Bolt,Mast,Bolt,Mast,Bolt --chars-b Mast,Bolt,Mast,Bolt,Mast` for the seeds 1, 2 and 3.
  - Pass: rounds, kills and stuck events equal those before the ticket.
- [x] M4: the new drawing is clean.
  - Command: `build/debug/project341 --seed 1 --ticks 7500 --chars-a Kite,Wren,Flint,Moss,Bolt --chars-b Moss,Flint,Wren,Kite,Mast`
  - Pass: exit code 0 and no log line with `GL error`.
- [ ] M5: `build/debug/project341 --seed 1 --ticks 1250`, exit code 0 and no log line with `GL error`. Run by `tools/night.py`.
- [x] M6: the generator makes the committed sounds.
  - Command: `python3 tools/gen_sounds.py "$TMPDIR/sounds" && diff -r "$TMPDIR/sounds" assets/sounds`
  - Pass: exit code 0 and no output.

## Results

Run on the development Mac on 2026-12-30, in a night run, before the commit of the code. Windows not verified.

- The smoke test, in release. `Stuck` must be under 20. No run had an invalid state, and a second run of each seed gave the same hash.

| Seed | Kills | Rounds | Stuck | Own splash deaths | Tether | Smoke | Brace | Lift | Blast | Cover | Sprint | Drag | Rally | Hop | Snare | Canopy |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 1 | 74 | 12 | 19 | 0 | 48 | 8 | 19 | 38 | 3 | 22 | 34 | 16 | 18 | 14 | 7 | 22 |
| 2 | 82 | 12 | 7 | 0 | 42 | 8 | 20 | 34 | 4 | 24 | 34 | 17 | 19 | 18 | 10 | 22 |
| 3 | 77 | 12 | 9 | 0 | 48 | 7 | 19 | 33 | 8 | 24 | 36 | 14 | 16 | 12 | 9 | 23 |

| Seed | Kills with the base weapon | Scatter gun | Long rifle | Rail | Launcher | Lobber | Lance |
|---|---|---|---|---|---|---|---|
| 1 | 47 | 6 | 1 | 5 | 6 | 3 | 6 |
| 2 | 54 | 3 | 3 | 8 | 6 | 3 | 5 |
| 3 | 41 | 12 | 1 | 6 | 6 | 3 | 8 |

- **RULE CHANGE, decision 549.** The first version failed the smoke test: 24 and 20 stuck events with the seeds 1 and 2. Two enemies touched inside a cloud, neither saw the other, and each blocked the way of the other. Now a cloud does not hide an enemy within 48 units from a bot. Over the seeds 1 to 12 the count fell from 9 to 36 per run to 5 to 19.
- **Seed 1 is only one event under the limit.** Another platform can count other numbers, so watch this test in the first Windows run.
- M1: `0 differences in 323 values: 12 skills, 4 weapons, 4 models, 4 weapon views`.
- M2: `tick_ms_p99=0.370` in the timing test and `tick_ms_p99=0.37` with the two lists of the design.
- M3: the seeds 1, 2 and 3 give `rounds_a` 9, 8, 11, `rounds_b` 3, 4, 1, `kills_a` 46, 45, 57, `kills_b` 26, 34, 25 and `stuck` 5, 2, 2. All equal the values before the ticket.
- M4: exit code 0 and no `GL error`, 7500 ticks and 6340 frames. The run is from after the code review, which changed the drawing of a cloud.
- Four pictures of the cloud fix of the code review, of a second trial build that is not in `src/`. With the eye 1 unit outside a cloud, the view has the colour of the cloud only. The drawing from before the fix shows the enemy inside. A hit flash 14 units inside a cloud does not show. Before the fix it was a white square. All four runs ended with exit code 0 and no `GL error`.
- Four pictures from before the code review, of a trial build that shows the view of another player. `src/` does not contain that patch. All four runs ended with exit code 0 and no `GL error`. An opaque cloud hides the floor and the wall behind it, and only the marker of a teammate shows. From inside a cloud the 3D view has one colour and the HUD stays. An explosion is a ring of orange particles. A projectile is a small box with a line.
- M5 is open: run by `tools/night.py`.
- `ctest --preset debug`: 849 of 849 tests passed. `ctest --preset release`: 862 of 862 passed. The `lint` build and `format-check` are clean.
- M6: exit code 0 and no output. `git status --short assets/sounds` names `explosion.wav` only.
- `git diff 7c53cb1 -- tests/acceptance/T32-characters-3-to-6/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- Locked tests of older tickets: T14 (commit d410cd5), T16 (70876bd), T24 (014316d) and T28 (be59fd0) changed in the step "unlock", before the code. Decision 560 has the reasons. The code step changed none.
- The code review added regular tests for rules that no acceptance test covers. `tests/perception_test.cpp` is new and covers decision 549. `gunner_test.cpp` covers the view, the led point of the own splash and the arc over a low wall, `bot_test.cpp` decision 551, `effects_test.cpp` the points in a cloud, and `skill_use_test.cpp` the skills around the bot. Each case failed with a broken variant of the code.
- **Not verified:** how the skills, the weapons and the looks feel in play. T33 judges them.
- **Not covered by a test:** a second damage reduction with another `amount`, and that the smallest of several slows counts. The rows have only one such value each. T34 can close both.
- Two causes of stuck events are left. They are in `docs/BACKLOG.md`.
- Decisions 548 to 562 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665). T33 has the numbers to try.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
