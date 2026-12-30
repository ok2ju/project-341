# T32 Characters 3 to 6

Status: todo
Depends on: T31
Read: PLAN sections 5, 6, 7, 8, 9, 10, 11, 14

## Do

Starts as `blocked`: the owner first approves the full rows of four more characters, the exact rules of the effects and weapon kinds they need, who a Protect area reaches with the `aim_point` and `around_self` deliveries, and whether a vision cloud blocks bot sight and the `cone` and `aim_ally` deliveries. All of it goes into section 14 and section 8. The unblock step copies the approved rows into T33 and gives both `--chars` lists of the match test.

the four rows, the new deliveries, effects and weapon kinds, the damage steps and the `held` rule where they are the first to use them, their visuals, sounds and bot triggers, bot use of the new weapon kinds.

## Night design (owner review pending)

Claude drafted this section on 2026-12-30 under decision 461. It counts as approved rows and rules of PLAN 8, 9, 10 and 14 for this ticket until the owner changes it. PLAN itself does not change. Every number is **[tune]**. The gate T33 copies its values from here.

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
- T33 has no numbers yet. The ship step or the gate copies the skill rows and the weapon rows from this section.

## Test scenarios

Folder: tests/acceptance/T32-characters-3-to-6/
Run: `ctest --preset debug -L T32-characters-3-to-6`, and `ctest --preset release -L T32-characters-3-to-6` for the `slow` cases

_The test table from `/core:write-test-scenarios` goes here before any code is written._

## Acceptance checks

- [ ] [test] one test for each new rule.
- [ ] [test] These table tests pass for all 6 characters: the target rule of T28 (Control skills do not affect teammates; Protect skills do not affect enemies), the head part and the skill row mapping of T29, and the trigger check of T30.
- [ ] [test] `slow`, the smoke test of milestone 6: the match test of T23 with all 6 characters.

## Results

_commands run, output summary, commit_
