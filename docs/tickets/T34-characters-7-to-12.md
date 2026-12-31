# T34 Characters 7 to 12

Status: done
Depends on: T33
Read: PLAN sections 5, 6, 7, 8, 9, 10, 11, 14

## Do

Starts as `blocked`, like T32, for the last six characters. The unblock step copies the approved rows into T35 and gives both `--chars` lists of the match test.

the six rows, the new deliveries, effects and weapon kinds, the damage steps and the `held` rule where they are the first to use them, their visuals, sounds and bot triggers, bot use of the new weapon kinds.

## Night design (owner review pending)

Claude drafted this section on 2026-12-30 under decision 461. It counts as approved rows and rules of PLAN 8, 9, 10 and 14 for this ticket until the owner changes it. PLAN itself does not change. Approved by the owner on 2026-12-31 (decision 667): its rows and rules are now in PLAN 8 and 14, and PLAN holds them. The heading stays, because T35 cites it by name. Every number is **[tune]**. The gate T35 copies its values from here.

The six characters are Pike, Dune, Rook, Vale, Ember and Quill. Reason: they are the last six archetype lines of PLAN 14, and no line needs a change. The section "Night design" of T32 and decisions 548 to 561 stay valid. This section names only what is new or different.

| Part | New in this ticket | Exists, and gets its first use in a new pair |
| --- | --- | --- |
| Deliveries | `move`, `line` | `aim_ally` with a Movement skill, `around_self` with a lasting area |
| Effects | teleport, air factor, knockback trigger | slow area as a strip, pull with `cone`, knockback with `aim_point` |
| Weapon kinds | `Charge` | `Projectile` with no splash |
| Damage steps | none | – |
| Bot triggers | `self_low` | `escape` with `aim_point` and `aim_ally`, `traverse` with `aim_ally`, `zone_deny` with `line`, `enemy_group` with `cone` |

No skill of the six is `held`. Reason: each works as `pressed`, which is simpler. So the column `input` and the `held` rule stay unbuilt and untested (decisions 140 and 488), and no character of v1 needs them.

### Skill rows

Every row has `input` = pressed. A dash is 0 in the code, and so is a column that a table leaves out. `triggerTicks` is 0 in all 18 rows. The three rows of a character are its Movement, its Control and its Protect skill, in this order.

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

### Deliveries

| Delivery | Exact rule | `pos2` of `SkillUse` |
| --- | --- | --- |
| `move` | The direction is `wishdir` of PLAN 6, flat and with length 1, from the yaw, `forward` and `right` of the same command. When both are 0 it is the flat forward vector of the yaw | the user's origin |
| `line` | A strip. It starts at the user's origin and runs along the flat forward vector of the yaw. It ends where a ray against the map stops, at most `range` units away. Players do not stop it. The pitch does not count | the far end of the strip |
| `back` with teleport | The point is `range` units from the user's origin along `back` | see "Teleport" |
| `aim_ally` with a Movement skill | The teammate is only the target point: its origin on the tick of the use. The effect applies to the user, and nothing happens to the teammate. With no teammate in reach the skill is not used | the point. For a teleport see "Teleport" |

- The strip ends at a wall. Reason: a strip of 640 units through walls would slow players in another lane who cannot know why. A sphere still ignores walls.
- **Inside a strip:** the origin of the player is from 0 to the length of the strip along it, at most `radius` to each side, and at most `radius` above or below its line. So it is a box. Reason: this is the strip of PLAN 14, and it can be drawn exactly.
- The delivery of the skill row says whether an area is a strip or a sphere, not the length of its way.
- `around_self` with a lasting area puts the area at the user's origin on the tick of the use. The area stays there. Reason: Slow field and Smoke do not move either.
- Who a sphere reaches at once is the rule of T32. It now also covers Surge, Spring, Screen, Bulwark and Ward. Spring and Screen reach the user when it is inside.
- Several skills on one tick keep the order Movement, Control, Protect. Each one starts from the place where the user is then. So a Control skill on the tick of a Blink starts from the new place. Reason: today the eye is computed once before all three, and the second skill would start where the user no longer is.

### Effects

| Effect | Exact rule |
| --- | --- |
| Teleport | The box of the user, crouched or standing, moves up by the step height of 18, then in a straight line to its goal, then down by as much as it went up. Each part is `traceMove`: the map and the boxes of all other living players stop it, and it ends there. The goal is raised by the same height as the user. The goal is the point raised by 24 for `aim_point`, the point itself for `back`, and the origin of the teammate for `aim_ally`. The velocity does not change |
| Air factor | For `durationTicks`, the air acceleration of the user is `airAccel` of `MoveTuning` × `amount`, so 1 × `amount` with the default. `pm_aircontrol`, the ground acceleration and the max speed do not change |
| Slow area as a strip | The rule of the slow area, with "inside a strip" in place of the sphere |
| Pull with `cone` | Each enemy found gains velocity `direction × amount`. The direction runs from the enemy's origin raised by 24 to the origin of the user. With no direction nothing happens |
| Knockback with `aim_point` | The direction runs from the aim point to the enemy's origin raised by 24. With no direction it goes straight up |
| Knockback trigger | A placed sphere of `radius` that waits for `durationTicks`. When the origin of a living enemy is inside, each living enemy inside gains velocity `direction × amount`, and the area ends. The direction runs from the centre of the sphere to the enemy's origin raised by 24, and straight up with no direction |
| Damage reduction | The rule of T32, with one addition: when the running one has the same `amount` and more ticks left, it stays |

- Teleport is a fast move and not a jump through things. Reason: PLAN 7 says that a blocked teleport stops short, and so no user can end in a wall, in a player or outside the map. The raise of 18 is a step of PLAN 6. Without it a user on a ramp stops at once, and rounding can stop one on a flat floor. The raise of 24 puts the feet on the point.
- The camera and the model blend a teleport between two ticks like every other move. Reason: one tick is 8 ms, so no rule of its own is needed. Bots hear the use at the place after the teleport, because hearing reads the origin of the state.
- A teleport counts as used, also when it stops at once. Reason: a Dash against a wall counts too.
- For a teleport, `pos` of `SkillUse` is the origin before it and `pos2` the origin after it. Reason: the beam then shows both ends to an enemy. The code must keep the old origin, because it writes the event after the effect.
- Pull and knockback need the right centre. Today the code pulls to the target point and pushes from the user. For `cone` the target point is the far end of the view, so a pull would push the enemies away. So: the centre is the user's origin for `cone` and `around_self`, and the point for `aim_point`.
- Kicker is tested in step 2 of the tick, as Snare is. So the push acts on the move of the same tick. It has no arming time. It also fires in `RoundEnd`, like Snare.
- The addition to the damage reduction is needed because Screen (3 s) would cut a new Brace (5 s) short. Plate, Screen and Brace have one amount and Bulwark another, so a test can see each case.
- A death ends the air factor. A death of the user does not end its strip, its cloud or its trigger. In `RoundEnd` all of them go on. A round start clears them. With no free place in the area array the skill is not used and starts no cooldown.

### Signature weapons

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

The times below run from the first hit to the kill of a standing target with 100 health, as in T32. The base weapon needs 48 ticks up to 1024 units, 72 at 1600, 84 at 1700 and 96 from 1950 on.

- Coil gun: 90 at any distance and in any zone, so one hit leaves 10 health. The second hit comes 75 ticks later: 15 to the next charge and 60 to charge. That beats the base weapon from about 1670 units on. It has no head multiplier, because the kill with one head hit at long range stays with the long rifle. The rail is faster in a long duel (60 ticks), and the coil gun hits harder from cover.
- Stinger: 10 hits in 36 ticks up to 512 units and 12 hits in 44 ticks at 550. From 600 on it is no better than the base weapon, and at 1024 it needs 96. So `botRangeMax` is 550. A full magazine is 1.6 s of fire.
- Hand cannon: one head hit deals exactly 100 up to 900 units and kills. One shield point or any damage reduction saves the victim, so beyond about 140 units the long rifle stays the only weapon that kills through a full shield with one shot. Nearer, all 8 pellets of the scatter gun fit into the head and deal 152. Three body hits need 80 ticks, slower than the base weapon. The head is its niche.
- Dart gun: 3 body hits in 40 ticks, 2 head hits in 20. The flight comes on top: 0.36 s for 800 units. Ten players that fire without a pause along the longest way of `arena01` have at most 120 darts in the air, under the 128 places.
- Choke gun: all 6 pellets on the body deal 60, so two shots kill in 40 ticks up to 960 units. At 1000 it needs three shots and 80 ticks. At 800 units the disc of the pellets has a radius of 12, inside the body. At close range the scatter gun kills with one shot.
- Thumper: 2 direct hits need 100 ticks, against 48 for the base weapon, so it loses each duel in the open. 50 is the lowest damage of the three splash weapons, which is the "low damage" of its niche. With 40 it would need 3 hits and 200 ticks, longer than each weapon of Bolt and Mast inside its bot range. A hit in the middle pushes with 240 units per second, against 150 of the launcher and 200 of the lobber, in the widest splash.
- The knockback of the thumper has a limit. A jump and a shot at the own feet give at most 270 + 240 units per second, which is 163 units of height. The next shot comes 100 ticks later, when the player already falls, and does not lift it higher: a second shot at a wall beside the player ends at about 158. With this push `fireInterval` must not go under 100, because 90 already gives about 176. The south shelf at 192 needs 174 with the step, so it stays closed without a Movement skill (PLAN 7). A push of 300 would reach 233.
- The splash weapon has no head and leg multiplier, as in T32.

`chargeTicks` is a new column, for `Charge` only and 0 in every other row. Reason: it is a **[tune]** value like `projectileSpeed`.

### Weapon kind `Charge`

- The state counts the charge of the weapon in hand in `chargeTimer`, from 0 to `chargeTicks`.
- On a tick on which fire is held and all other conditions of firing hold (alive, `Playing`, no switch, no reload, refire timer 0, a shot in the magazine), `chargeTimer` grows by 1 up to `chargeTicks`. There is no shot on such a tick.
- On the first tick without fire, a full charge gives one shot and `chargeTimer` becomes 0. Any smaller charge is lost: no shot, no ammunition, no refire time, no event. The shot needs the same other conditions.
- A full charge stays as long as fire is held. The weapon never shoots by itself.
- A switch, a reload, a death, the end of `Playing` and a round start set `chargeTimer` to 0. No shot leaves. So the reload key with a full charge ends the charge. Moving, jumping and skills do not change it.
- The shot is one trace like `Hitscan`: view of the command of the release tick, recoil, spread, 1 from the magazine, `fireInterval` as refire timer, one `WeaponFire`, one `Impact`, and one `Damage` when it hits. Charging emits no event, so bots hear only the shot.
- `currentSpread` uses `spreadStill × (1 − chargeTimer / chargeTicks)` in place of `spreadStill` for this kind. The shot computes its spread before `chargeTimer` becomes 0. So a shot at rest has no spread.

Reasons:

- Only a full charge shoots. That is the simplest rule: one number, no second damage formula, and "one heavy shot" as PLAN 14 says. A shot with less damage for less charge would need a step in damage step 1.
- The crosshair closes while the weapon charges and is closed when it is ready. So the player sees the charge with no new HUD element, through the function that the crosshair already calls.

### Bots

**Triggers**

| Trigger | Exact rule | Aim point |
| --- | --- | --- |
| `self_low` | The health of the bot is under `t1`. No enemy is needed | none |
| `escape` with `aim_point` | Health is under `t1`, an enemy is visible, and the bot has a free way of `t2` units straight away from the nearest visible enemy. The way is horizontal. It is free when the player box, raised by 18, moves along it and hits no map | the floor under the end of that way |
| `escape` with `aim_ally` | Health is under `t1`, an enemy is visible, and a teammate for the rule below is at least `t2` units from the bot. That teammate is not nearer to the nearest visible enemy than the bot is | the nearest such teammate |
| `traverse` with `aim_ally` | The bot knows no enemy, and its way through all waypoints is longer than `t1`, as in T32. A teammate for the rule below is at least `t2` units nearer to the last waypoint than the bot, in a straight line. No free waypoint is needed | the nearest such teammate |
| `zone_deny` with `line` | The rule of T32. In addition, a ray at the height of the bot's origin toward the centre of the zone may stop at most `radius` units before the centre, measured horizontally | the centre of the zone |
| `enemy_group` with `cone` | The rule of T30, but only enemies that the bot sees count | the middle of the group |

- A teammate for `aim_ally` when the trigger names none: living, within `range` of the eye, in line of sight, and with no cloud between. "Nearest" is the distance from the bot, and the lower slot wins on a tie. This is the rule of PLAN 9.
- With `self`, `move`, `up` and `around_self` the bot needs no aim and presses at once. With `move`, the skill goes where the keys of the same command go. In a fight that is the strafe, so Slip is a sidestep.
- Flicker faces the enemy and presses when the view arrives, like Hop. The bot does not test the way behind it. For `back` the `range` is the length of the way and is not compared with the distance to the enemy. Reason: PLAN 9 wants the aim point inside `range`, and here the aim point is the enemy. With that test a bot would use Flicker only against an enemy within 320 units.
- `line` needs only the yaw. The bot turns to the centre as for any other point.
- Around a cover arm of the zone the way rule allows Tar from 204 of 360 directions and Kicker from 244, without the walls of the zone room. Surge has a radius of 200 and works from each direction.
- `enemy_group` with `cone` counts visible enemies only, because the cone needs a line of sight. Otherwise the bot would look at a wall again and again for an enemy that it only hears.

**Changes of PLAN rules, for the owner**

1. While a skill with `escape` and the delivery `aim_point` or `aim_ally` waits for its aim, each enemy that the bot knows counts as visible, also a heard or a remembered one. To start the wait, an enemy must be visible as before. Reason: the bot turns its back to the enemy, loses sight of it, and the trigger would be false before the view arrives. So these two skills could never be used. For `back` nothing changes.
2. `escape` and `traverse` use `t2` as the smallest gain, for `aim_point` and `aim_ally`. PLAN 9 names no second threshold there and asks for the nearest teammate. Reason: without it a bot would travel to a teammate that stands beside it and lose the cooldown. `escape` with `aim_ally` also leaves out a teammate that is nearer to the enemy, because PLAN 9 wants a way away from the enemy, and Cord would pull the bot into the fight.
3. A weapon that is not a `Beam` and has a `fireInterval` under 12 gets longer bursts: the burst of the difficulty table times 12 / `fireInterval`, rounded down to a whole factor. For the stinger the factor is 3. Reason: a burst of 7 shots would last 28 ticks, with a pause of 38 after it. One shot of the table is 12 ticks of fire, as T32 says for the beam. 12 is the `fireInterval` of the base weapon and is read from its row.
4. For the delivery `back` the test "the aim point must be inside `range`" does not count, as said under Flicker.

**Weapons**

- `Charge`: while the bot may fire by all rules but the view and the speed, it holds fire until the charge is full. Then it releases on the first tick on which the view and the speed are right too, by the rules of the other weapons. When it loses its target with a smaller charge, it releases and loses the charge. With a full charge it goes on holding fire, also with no target, in a pause between two bursts and on the way, until it can shoot, reloads or switches. Reason: a release would waste the shot.
- The coil gun and the hand cannon have a `spreadMove` above 0.02, so the bot stops to shoot. The other four fire in a strafe.
- The dart gun uses the lead of T32. It has no splash, so the bot aims at the middle of the body, or of the head in a head burst.
- The thumper uses the rules of the launcher: feet, lead, and no shot when the splash reaches the bot. Its range is short, because it is weak in a duel.
- Pike is no target of "Retreat to teammates", because Patch works on Pike only. The other five are (decision 536).

### Looks and sounds

**Models.** Boxes relative to the origin, +X in front and +Y on the left. A script checked the limits of decision 509: inside the body box and outside the head box at every yaw, and no box under the leg split.

| Character | Boxes (min to max) | Look |
| --- | --- | --- |
| Pike | (−1.5, 10, 10) to (1.5, 13, 32); (−1.5, −13, 10) to (1.5, −10, 32); (5, −4, 2) to (8.5, 4, 15) | a thin spike on each shoulder and a narrow chest plate |
| Dune | (−4, 11.5, −2) to (4, 14.2, 7); (−4, −14.2, −2) to (4, −11.5, 7); (−11, −9, 0) to (−5.5, 9, 6.5) | a pouch on each hip and a low roll on the back |
| Rook | (2, 10, 9) to (6.4, 13.5, 26); (−6.4, 10, 9) to (−2, 13.5, 26); (2, −13.5, 9) to (6.4, −10, 26); (−6.4, −13.5, 9) to (−2, −10, 26) | four blocks around the head, like the top of a tower |
| Vale | (5.5, −10, −1.5) to (10, 10, 3.5); (−10, −10, −1.5) to (−5.5, 10, 3.5); (−13.5, −6, 5) to (−10.2, −2, 30) | a thick belt and a tall quiver on the right of the back |
| Ember | (5, −6, 3) to (11, 6, 16); (−11.5, −4, −1) to (−5, 4, 17); (5, −3, −1.5) to (8, 3, 3) | a big chest box and one tank on the back |
| Quill | (−13, 4, 6) to (−10, 7, 32); (−13, −7, 6) to (−10, −4, 32); (−12.5, −1.5, 3) to (−10, 1.5, 24); (−10.5, −6, 7) to (−5.5, 6, 11) | three thin plates behind the head, on a mount |

**Weapon views.** Camera space, as the column `viewBoxes`. Each ends at Z −20, like the others.

| Weapon | Boxes (min to max) |
| --- | --- |
| Coil gun | (3.1, −4.6, −12) to (4.5, −2.8, −4.5); (3.5, −3.9, −20) to (4.1, −3.3, −12); (3, −4.4, −15) to (4.6, −2.8, −13.5); (3, −4.4, −18.5) to (4.6, −2.8, −17) |
| Stinger | (3, −4.4, −14) to (4.6, −2.8, −7); (3.5, −3.8, −20) to (4.1, −3.2, −14); (3.4, −7, −11.5) to (4.2, −4.4, −10); (3.3, −5.6, −8.5) to (4.3, −4.4, −7) |
| Hand cannon | (3.1, −4.4, −13) to (4.5, −2.6, −8.5); (3.3, −3.8, −20) to (4.3, −2.7, −13); (3.3, −6.4, −10) to (4.3, −4.4, −8) |
| Dart gun | (3.2, −4.2, −14) to (4.4, −3, −5); (3.6, −3.8, −20) to (4, −3.4, −14); (3.3, −3, −13) to (4.3, −2, −8); (3.4, −5.6, −9) to (4.2, −4.2, −7.5) |
| Choke gun | (2.9, −4.6, −13) to (4.7, −2.6, −6); (2.9, −3.6, −20) to (3.7, −2.8, −13); (3.9, −3.6, −20) to (4.7, −2.8, −13); (3.3, −5.8, −10) to (4.3, −4.6, −8) |
| Thumper | (2.4, −5, −20) to (5.2, −2.2, −14); (3.1, −4.4, −14) to (4.5, −2.8, −4.5); (3.4, −6, −12) to (4.2, −4.4, −10) |

**Effects**

- A strip is a translucent box: as long as the strip, 2 × `radius` wide and 2 × `radius` high around its line. Reason: this is exactly the volume that slows. It has the colour and the alpha of the other areas, and both teams see it (decision 519).
- Shroud is drawn like Smoke, and Kicker like Snare. The push of Kicker has no effect of its own. Reason: the victim feels it.
- Blink, Flicker, Relay, Cord, Plate and Surge show a beam from `pos` to `pos2`. Reason: a burst starts at the user and would not show where the skill acts.
- The air factor comes into the order of the tints after the speed factor: gravity, shield, heal, damage reduction, speed, air, slow of a trigger.
- A dart that hits the map gives the sparks of the other weapons, because it has no splash.

**Sounds.** No new file. `Charge` has its fire sound already, and each skill has the sound of its effect kind. Neither charging nor a trigger that fires makes a sound. Reason: PLAN 10 gives one sound per weapon kind and one per effect kind.

### State

- `PlayerState` gets a timed effect for the air factor and the counter `chargeTimer`. A round start resets both. A death ends both.
- `Area` gets the way of a strip: a vector from its origin to its far end. It is zero for a sphere. Reason: a zero default keeps every existing area and every locked test that builds one.

### The match test

A match has 10 places and the roster has 12 characters, so one pair of lists cannot hold all. The test plays two pairs, each with the seeds 1, 2 and 3. Each list has 5 names, for the default `teamSize`. Each of the six new characters plays on both teams, and each of the 12 plays at least once.

| Pair | `--chars-a` | `--chars-b` |
| --- | --- | --- |
| 1 | `Pike,Dune,Rook,Vale,Ember` | `Quill,Bolt,Mast,Kite,Wren` |
| 2 | `Quill,Flint,Moss,Wren,Bolt` | `Pike,Dune,Rook,Vale,Ember` |

Limits: those of the match test of T23, for each of the six runs. Reason: this is what the Accept line asks for. The test also prints the uses of each skill and the kills of each weapon but does not require them, because `zone_deny` needs a running enemy counter.

### Tests that T32 left open

- A second damage reduction with another `amount`: Bulwark (0.125) against Plate (0.25), in both orders.
- The smallest of several slows: Tar (0.6) against Slow field (0.5).

### Locked tests of older tickets that this design touches

A hint for "Invalidates" of `plan.md`, from a search and not from a build:

- T28 `use_test.cpp`: the list of effects that may have a duration of 0 needs `Teleport`, as it got `Pull` in T32.
- T30 and T32 call `skillAim` with a `SkillSituation`. A new field, such as "this skill waits for its aim", goes behind the others and has a default value. Then these tests need no change.
- T29 compares `AreaVolume` values. The way of a strip goes behind the other fields and is zero by default.
- The table tests of T16, T26, T27, T29 and T30 that run over every row now also see the new rows. No change is expected.
- The auto-draft now picks from 12 characters, so each older test that runs matches without fixed characters plays other matches. The plan step must run the matches of T22, T23 and T26 early. T24 has fixed characters (decision 559).

### Open points for the owner

- No skill of the 12 characters is `held`. PLAN 14 can drop the column `input` and the `held` rule, or the owner names a skill that shall use them.
- Drift does nothing for a bot, because bots run and do not strafe-jump. Float has the same problem (decision 539). A bot presses the key, but the skill helps a human only. A real use needs bots that strafe-jump, which PLAN 9 does not have.
- A crouched player in Tar can hardly move, as decision 501 describes for Slow field.
- A player can hold a full charge of the coil gun behind a corner without a limit. If that is too strong, a limit in ticks is the next thing to try.
- Shield and damage reduction together let a player survive a head hit of the long rifle, as T32 says. Plate, Screen, Bulwark and Ward make that more common.
- More clouds can bring more stuck events (decision 549). Seed 1 of T32 was one event under the limit, so the code step must look at this count first.

## Test scenarios

Folder: tests/acceptance/T34-characters-7-to-12/
Run: `ctest --preset debug -L T34-characters-7-to-12`, and `ctest --preset release -L T34-characters-7-to-12` for the six `slow` cases of A3

Today the program does not compile. The first error of each of its 14 source files is the missing constant `kTeleportRise` of `sim/skill.h`, which `plan.md` names (`newcomers.h:15`). Two builds gave the same errors. All other errors are names of the Interface too.

The column "Today" gives the first failed line with the interface declared, empty bodies and no new row (plan step 1). The second part shows the first failure with the new rows of the three tables and still no code. The column "Green at" was measured: the reference was added step by step.

| Test | Criterion | Today | Green at |
|------|-----------|-------|----------|
| choice: the signature weapon of each new character inside its range (table) | R28 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| burst: only a fast weapon that is not a beam gets a longer one (table: each weapon at each difficulty) | R28 | fails: `the roster has no such character`. With the rows only: `CHECK( burstShots(weaponTable()[id], level) == level.burstShots * (isStinger ? baseInterval / row.fireInterval : 1) )` | step 5 |
| burst: a bot with the stinger fires its whole number of shots and then stops | R28 | fails: `the roster has no such character`. With the rows only: `REQUIRE( wanted > static_cast<std::size_t>(difficultyRow(kMaxDifficulty).burstShots) )` | step 5 |
| aim: the dart gun aims at the middle of the body or of the head with a lead (table) | R28 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| own splash: no thumper shot at an enemy so near that the splash reaches the bot | R28 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| stop: a bot shoots the coil gun and the hand cannon at rest and the other four in a strafe (table) | R28 | fails: `the roster has no such character`. With the rows only it passes, because the coil gun still fires like the other weapons. It fails again once step 3 has `Charge` | step 5 |
| charge of a bot: when it holds fire and when it releases (table: 11 rows) | R29 | fails: `the roster has no such character`. With the rows only: `CHECK( holds(rig.cmd, kButtonFire) == row.isFireHeld )` | step 5 |
| charge of a bot: it shoots with a full charge only and hits an enemy at rest | R29 | fails: `the roster has no such character`. With the rows only: `CHECK( before == row.chargeTicks )` | step 5 |
| charge of a bot: a small one ends with the target and a full one waits for the next target (table) | R29 | fails: `the roster has no such character`. With the rows only: `REQUIRE( duel.player().chargeTimer == wanted )` | step 5 |
| retreat: a hurt bot goes to each new character but Pike (table) | R28 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| charge: it grows by one each tick up to its end and stays there without a shot | R20 | fails: `the roster has no such character`. With the rows only: `CHECK( chargeOf(world) == std::min(n, fullCharge()) )` | step 3 |
| charge: a release one tick early gives nothing and a release of a full charge shoots | R20 | fails: `the roster has no such character`. With the rows only: `REQUIRE( chargeOf(world) == ticks )` | step 3 |
| charge shot: a trace with the damage of its row on each zone (table: 3 zones) | R21 | fails: `the roster has no such character`. With the rows only: `REQUIRE( world.events().size() == expected.size() )` | step 3 |
| charge shot: it follows the view of the release plus the recoil and adds its recoil | R21 | fails: `the roster has no such character`. With the rows only: `REQUIRE( chargeOf(world) == fullCharge() )` | step 3 |
| charge shot: the next charge starts when the refire time is over | R21 | fails: `the roster has no such character`. With the rows only: `REQUIRE( magazine(world) == coilGun().row().magazine - 1 )` | step 3 |
| charge: an empty magazine with fire held reloads and then charges | R21 | fails: `the roster has no such character`. With the rows only: `CHECK( magazine(world) == coilGun().row().magazine )` | step 3 |
| charge: what ends it without a shot (table) | R22 | fails: `the roster has no such character`. With the rows only: `CHECK( chargeOf(world) == (row.isEnded ? 0 : std::min(charge + 1, fullCharge())) )` | step 3 |
| charge: a release with a switch or a reload in the same command gives no shot | R22 | fails: `the roster has no such character`. With the rows only: `CHECK( chargeOf(ended) == 0 )` | step 3 |
| charge: the end of the round ends it and no shot leaves (table: 3 releases) | R22 | fails: `the roster has no such character`. With the rows only: `CHECK( chargeOf(world) == 0 )` | step 3 |
| spread: it falls in a straight line with the charge and the penalties still count | R23 | fails: `the roster has no such character`. With the rows only: `CHECK( isNear(spreadWith(charge, [](PlayerState &) {}), still, 1e-6f) )` | step 3 |
| spread: a full charge at rest hits exactly along the view and one in motion does not | R23 | fails: `the roster has no such character`. With the rows only: `REQUIRE( found.size() == 1U )` | step 3 |
| move: Slip pushes along the keys of the same command and level (table: 8 key directions and none at 3 pitches) | R3 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| ally: Cord and Relay act on the user and leave the teammate alone (table) | R6 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector(playerOf(world, user).tetherPoint, target) )` | step 2 |
| ally: Cord brings the user to a teammate at the end of its range | R6 | fails: `the roster has no such character`. With the rows only: `CHECK( gapX(playerOf(world, kUser), playerOf(world, kTeammate)) < roster::kTetherArriveDistance )` | step 2 |
| ally: Cord and Relay are not used with no teammate in reach (table: 2 skills and 5 rows) | R6 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| around self: Shroud and Mire lie at the origin of the user and stay there (table) | R7 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| around self: a bot loses sight of the user of Shroud | R7 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| reach: a sphere counts at the radius and through walls and not for the dead (table: 5 skills) | R8 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| reach: a protect sphere reaches the user inside and one that reaches nobody is not used (table: 5 skills) | R8 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| three skills in one tick: control and protect start where the movement skill put the user (table: Pike and Ember) | R9 | fails: `the roster has no such character`. With the rows only: `REQUIRE( found.size() == 1U )` | step 2 |
| targets: control acts on enemies only and protect on the own team only (table: both skills of each character) | A2 | fails: `CHECK( characterTable().size() == roster::kNames.size() + kNames.size() )`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| air factor: one air move gains its share for exactly its duration and the ground does not change (table: 2 config values) | R13 | fails: `the roster has no such character`. With the rows only: `CHECK( running(playerOf(world, kUser).airEffect) == Running{drift().row().durationTicks, drift().id()} ) is NO` | step 2 |
| air factor: the steady speed on the ground stays and a strafe ends faster | R13 | fails: `the roster has no such character`. With the rows only: `REQUIRE( playerOf(running, kUser).airEffect.ticksLeft > 0 )` | step 2 |
| air factor: the extra air control does not change | R13 | fails: `the roster has no such character` (by reading). With the rows only: not measured; one broken variant fails it: the factor also multiplies `airControl` | step 2 (by reading) |
| pull with a cone: each enemy gains direction times amount toward the user | R14 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector(gain, glm::normalize(user - raised) * reel().row().amount) )` | step 2 |
| pull with a cone: with no direction nothing changes | R14 | fails: `the roster has no such character`. With the rows only: `CHECK_FALSE( isTouched(world, idle, kEnemy) )` | step 2 |
| knockback: a cone and a sphere around the user push away from the user and Surge from its point (table) | R14, R15 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector(gain, pushFrom(point, kBetween, surge().row().amount), 0.2f) )` | step 2 |
| knockback trigger: it waits for its own team and an enemy fires it (both sides of the radius) | R16 | fails: `the roster has no such character`. With the rows only: `CHECK( skills::activeAreas(world) == 0 )` | step 2 |
| knockback trigger: an enemy that already stands there fires it in the next tick | R16 | fails: `the roster has no such character`. With the rows only: `CHECK( skills::activeAreas(world) == 1 )` | step 2 |
| knockback trigger: with no direction it pushes straight up | R16 | fails: `the roster has no such character` (by reading). With the rows only: not measured; one broken variant fails it: no push without a direction | step 2 (by reading) |
| knockback trigger: it ends after its duration without firing and fires in RoundEnd | R16 | fails: `the roster has no such character`. With the rows only: `CHECK( skills::activeAreas(world) == 0 )` | step 2 |
| damage reduction: the larger one and then the longer one stays (table: 6 pairs) | R17 | fails: `the roster has no such character`. With the rows only: `CHECK( running(playerOf(world, target).reductionEffect) == Running{ticks, expected.id()} )` | step 2 |
| slow: the smallest of a strip and a sphere counts in both orders of the array | R18 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| death: it ends the air factor and the charge of the victim and its areas go on (both slots as the victim) | R19 | fails: `the roster has no such character`. With the rows only: `CHECK( running(dead.airEffect) == kNotRunning )` | step 3 |
| round end: the air factor and the strip and the trigger go on | R19, R16 | fails: `the roster has no such character`. With the rows only: `CHECK( isNear(firstGain(world, kUser), firstGain(plain, kUser) * drift().row().amount, 0.01f) )` | step 2 |
| round start: no effect and no charge and no area is left and play goes on as without them | R19 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| full area array: a skill that needs a place is not used and starts no cooldown (table: 4 skills) | R19 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| looks: a strip has its start and way and a sphere has no way (table: 5 areas) | R30 | fails: `the roster has no such character`. With the rows only: `CHECK( strip.way == way )` | step 4 |
| looks: the box of a strip is the volume that slows (table: 4 yaws and 3 lengths) | R30 | fails: `the roster has no such character`. With the rows only: `CHECK( visuals::samePoints(corners, stripCorners(start, volume.way, radius)) )` | step 4 |
| looks: the air factor tints after the speed factor and before the slow of a trigger (table: 6 other effects) | R30 | fails: `the roster has no such character`. With the rows only: `CHECK( airColour != playerColor(kEnemy, plain) )` | step 4 |
| looks: Blink and Flicker and Relay show a beam between the two places of the user (table) | R30 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| match: the first pair of teams fights on arena01 with seed 1 | A3 | not run at step 1 (`slow`) | step 6 |
| match: the first pair of teams fights on arena01 with seed 2 | A3 | not run at step 1 (`slow`) | step 6 |
| match: the first pair of teams fights on arena01 with seed 3 | A3 | not run at step 1 (`slow`) | step 6 |
| match: the second pair of teams fights on arena01 with seed 1 | A3 | not run at step 1 (`slow`) | step 6 |
| match: the second pair of teams fights on arena01 with seed 2 | A3 | not run at step 1 (`slow`) | step 6 |
| match: the second pair of teams fights on arena01 with seed 3 | A3 | not run at step 1 (`slow`) | step 6 |
| memory: a tick with every new part allocates nothing and a restored copy goes on with the same hash (7 copy points) | R25 | fails: `the roster has no such character`. With the rows only: `CHECK( content.teleport )` | step 3 |
| press: a hurt bot turns its back to the enemy and gets away with Blink and Cord (table: 2 skills) | R27 | fails: `the roster has no such character`. With the rows only: `REQUIRE( playToPress(duel, skill, mostCalls()) )` | step 5 |
| press: a hurt bot does not use Cord with a teammate beside the enemy only | R27 | fails: `the roster has no such character`. With the rows only: `CHECK_FALSE( playToPress(duel, cord(), 2 * mostCalls()) )` | step 5 |
| press: a hurt bot faces the enemy and moves back with Flicker | R27 | fails: `the roster has no such character`. With the rows only: `REQUIRE( playToPress(duel, skill, isHurt ? mostCalls() : 2 * mostCalls()) == isHurt )` | step 5 |
| press: Slip pushes the bot where the keys of the same command go | R27, R3 | fails: `the roster has no such character`. With the rows only: `REQUIRE( skills::uses(duel.world) == skills::useOf(skill, kUser) )` | step 2 |
| press: a bot on a long way uses Drift and Relay and none with an enemy in view (table: 2 skills) | R27 | fails: `the roster has no such character`. With the rows only: `CHECK( skills::running(duel.player().airEffect).skill == int{skill.id()} )` | step 5 |
| press: a hurt bot hides in Shroud and slows a near enemy with Mire (table: 2 skills) | R27 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| press: a bot protects itself with Patch and Bulwark and Ward (table) | R27 | fails: `the roster has no such character`. With the rows only: `REQUIRE( playToPress(duel, patch(), isHurt ? mostCalls() : 2 * mostCalls()) == isHurt )` | step 5 |
| press: a bot protects the teammate that fights with Plate and Screen (table: 2 skills) | R27 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| press: a bot heals a hurt teammate far away with Spring | R27 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| press: a bot pulls a group toward itself with Reel and leaves one enemy alone | R27 | fails: `the roster has no such character`. With the rows only: `CHECK( gainAlong(duel, slot, enemy.velocity, playerOf(before, kUser).origin - enemy.origin) >= kFewestShare * ` | step 2 |
| press: a bot puts Tar and Surge and Kicker on the zone of the enemy and not on its own (table: 3 skills) | R27 | fails: `the roster has no such character`. With the rows only: `REQUIRE( skills::uses(duel.world) == skills::useOf(skill, kUser) )` | step 2 |
| dart gun: a direct hit has the damage of its zone and nobody beside it gets anything (table: 3 zones) | R24 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| dart gun: a shot flies with its speed and an impact on the map hurts nobody | R24 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| thumper: a jump with one shot at the own feet stays under the south shelf at every delay | R24 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| thumper: a held trigger with a jump at each landing stays under the south shelf too | R24 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| strip: it starts at the user and runs along the yaw at any pitch (table: 4 yaws and 3 pitches) | R4 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| strip: a wall ends it and nobody behind the wall is slowed | R4 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| strip: an enemy inside its box is slowed and one outside is not (table: 6 limits from both sides at 3 yaws) | R5 | fails: `the roster has no such character`. With the rows only: `CHECK( isNear(firstGain(with, slot), normal * (isSlowed ? row.amount : 1.0f), 0.01f) )` | step 2 |
| tables: the names and the IDs of the characters 6 to 11 and the columns of a kind | R1 | fails: `REQUIRE( characterTable().size() >= kFirst + kNames.size() )`. The rows alone turn it green | step 2 |
| tables: no two characters share a delivery and effect pair in one category | R1 | passes as a guard; fails when two rows share a pair (see "Proof") | always |
| time to kill: each fast signature weapon beats the base weapon at its own distance (table: 4 weapons) | R2 | fails: `the roster has no such character`. With the rows only: `REQUIRE( damage > 0 )` | step 3 |
| hits to kill: the coil gun and the thumper need two and the hand cannon one at the head | R2 | fails: `the roster has no such character`. With the rows only: `CHECK( 2 * damage >= kFullHealth )` | step 3 |
| teleport: in the open the user is at its goal and keeps its velocity (table: 3 skills standing and crouched) | R10 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| teleport: it keeps the velocity and the move of the tick comes after it (table: 3 skills) | R10 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| teleport: the goal of Flicker is its range and the goal of Blink is its point raised | R10 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector( useEvent(back.world).pos2, glm::vec3(0.0f, 0.0f, 200.0f) - viewForward(30.0f, 0.0f) * fli` | step 2 |
| teleport: what blocks a player stops it short and nothing else does (table: 3 skills and 7 rows) | R11 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| teleport: under a ceiling the way down is as short as the way up | R11 | fails: `the roster has no such character` (by reading). With the rows only: not measured; one broken variant fails it: the way down is always the step height | step 2 (by reading) |
| teleport: a crouched user passes under a beam that stops a standing one | R11 | fails: `the roster has no such character` (by reading). With the rows only: not measured; one broken variant fails it: the box of the wrong stance, both ways | step 2 (by reading) |
| teleport: a ramp does not stop a Blink to a point on it (table: 2 starts) | R11 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| teleport: it counts as used when the user cannot move (table: Blink and Flicker) | R11 | fails: `the roster has no such character`. With the rows only: `REQUIRE( uses(world) == useOf(skill, slot) )` | step 2 |
| teleport: it never ends in a brush or in a player or outside arena01 (table: 3 skills and 80 views) | R12 | fails: `the roster has no such character`. With the rows only: `CHECK( uses >= 60 )` | step 2 |
| self low: low health alone and no enemy is needed (both sides of the threshold) | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( aim.has_value() == isUnder )` | step 5 |
| escape with a point: the floor at the end of a free way away from the enemy (table: 8 maps) | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( isNearVector(*result->point, *expected, kPointError) )` | step 5 |
| escape with a point: the way is level and leads away from the nearest visible enemy | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( result.has_value() == expected.has_value() )` | step 5 |
| escape: in the wait each known enemy counts and before it a visible one only (table: 2 skills and 5 sets of beliefs) | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( result.has_value() == expected.has_value() )` | step 5 |
| escape with a teammate: the nearest one that is far enough and not nearer to the enemy (table) | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( result.has_value() == expected.has_value() )` | step 5 |
| traverse with a teammate: the nearest one that is far enough on a long way (table) | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( result.has_value() == expected.has_value() )` | step 5 |
| traverse with a teammate: a cloud between and a dead teammate stop it | R26 | fails: `the roster has no such character` (by reading). With the rows only: not measured; one broken variant fails it: Relay ignores the cloud | step 5 (by reading) |
| traverse with no aim: Drift needs a free way and gives no point | R26 | fails: `the roster has no such character`. The rows alone turn it green | step 2 |
| zone deny with a strip: the centre of the zone and a wall may stop the way near it only (table) | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( result.has_value() == expected.has_value() )` | step 5 |
| enemy group with a cone: only enemies in view count (table: 6 groups) | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( result.has_value() == expected.has_value() )` | step 5 |
| escape with back: an enemy beyond the range counts and the wait changes nothing (table: 5 rows) | R26 | fails: `the roster has no such character`. With the rows only: `CHECK( result.has_value() == expected.has_value() )` | step 5 |

Not tested:

- A2 (b) and R31: the other test programs.
- M1 to M5: commands in `plan.md`. M1 compares the numbers of the rows with the design. No test here does.
- What is drawn: the box of a strip on the screen, the tint, the beam. The tests read the values that the renderer gets. M4 and M5 run it, and the owner looks at it at T35.
- The thumper beside a wall. R24 asks for flat ground.
- The pause of a bot between two shots of the coil gun.
- "The air factor changes the config": `useSkills` gets a constant config, so no broken variant could be made. R13 checks two config values and the air move after the effect.
- Windows.

Before the program of T28 compiles, the unlock step must change `use_test.cpp` of T28, as "Invalidates" of `plan.md` says.

## Acceptance checks

- [x] [test] one test for each new rule.
  - Command: `ctest --preset debug -L T34-characters-7-to-12`. The table above names the rule of each case, R1 to R30.
- [x] [test] These table tests pass for all 12 characters: the target rule of T28 (Control skills do not affect teammates; Protect skills do not affect enemies), the head part and the skill row mapping of T29, and the trigger check of T30.
  - Command: the same command, the case `targets:`, and `ctest --preset debug -L "T29-skill-and-character-visuals|T30-bot-skill-and-weapon-use"`.
- [x] [test] `slow`: the match test of T23 with all 12 characters.
  - Command: `ctest --preset release -L T34-characters-7-to-12`, the six cases `match:`.

`plan.md` adds five `[manual]` checks:

- [x] M1: the rows equal the design.
  - Command: `python3 .scratch/T34-characters-7-to-12/compare_rows.py`
  - Pass: `0 differences`.
- [x] M2: the tick time.
  - Command: `ctest --preset timing -L T23-headless-matches`, and `build/release/project341 --headless --ticks 75000 --seed 1` with each pair of lists of the design
  - Pass: the 99 % tick time is at most 1.0 ms in each.
- [x] M3: the first six characters play as before.
  - Command: `build/release/project341 --headless --ticks 75000 --seed S` for the seeds 1, 2 and 3, with `--chars-a Bolt,Mast,Bolt,Mast,Bolt --chars-b Mast,Bolt,Mast,Bolt,Mast` and with `--chars-a Kite,Wren,Flint,Moss,Bolt --chars-b Moss,Flint,Wren,Kite,Mast`
  - Pass: rounds, kills and stuck events equal those before the ticket.
- [x] M4: the new drawing is clean.
  - Command: `build/debug/project341 --seed 1 --ticks 7500 --chars-a Pike,Dune,Rook,Vale,Ember --chars-b Quill,Bolt,Mast,Kite,Wren`
  - Pass: exit code 0 and no log line with `GL error`.
- [ ] M5: `build/debug/project341 --seed 1 --ticks 1250`, exit code 0 and no log line with `GL error`. Run by `tools/night.py`.

## Results

Run on the development Mac on 2026-12-30, in a night run, before the commit of the code. Windows not verified.

The match test, in release. `Stuck` must be under 20. No run had an invalid state, and a second run of each seed gave the same hash. The pairs of lists are under "The match test" of the design.

| Pair | Seed | Kills | Rounds | Stuck | Own splash deaths |
|---|---|---|---|---|---|
| 1 | 1 | 80 | 12 | 11 | 0 |
| 1 | 2 | 79 | 12 | 13 | 0 |
| 1 | 3 | 87 | 12 | 11 | 0 |
| 2 | 1 | 88 | 12 | 6 | 0 |
| 2 | 2 | 79 | 12 | 15 | 0 |
| 2 | 3 | 82 | 12 | 18 | 0 |

Uses of each skill. The columns are the pair and the seed.

| Skill | 1, seed 1 | 1, seed 2 | 1, seed 3 | 2, seed 1 | 2, seed 2 | 2, seed 3 | Sum |
|---|---|---|---|---|---|---|---|
| Dash | 1 | 5 | 5 | 5 | 4 | 4 | 24 |
| Slow field | 8 | 9 | 6 | 8 | 4 | 7 | 42 |
| Guard | 6 | 4 | 4 | 7 | 1 | 7 | 29 |
| Float | 13 | 16 | 13 | 0 | 0 | 0 | 42 |
| Shove | 3 | 3 | 2 | 0 | 0 | 0 | 8 |
| Mend | 10 | 7 | 8 | 0 | 0 | 0 | 25 |
| Tether | 21 | 21 | 23 | 0 | 0 | 0 | 65 |
| Smoke | 6 | 3 | 5 | 0 | 0 | 0 | 14 |
| Brace | 11 | 12 | 10 | 0 | 0 | 0 | 33 |
| Lift | 21 | 21 | 21 | 18 | 18 | 15 | 114 |
| Blast | 3 | 2 | 3 | 1 | 4 | 4 | 17 |
| Cover | 12 | 12 | 12 | 12 | 12 | 12 | 72 |
| Sprint | 0 | 0 | 0 | 18 | 17 | 17 | 52 |
| Drag | 0 | 0 | 0 | 8 | 8 | 8 | 24 |
| Rally | 0 | 0 | 0 | 7 | 10 | 9 | 26 |
| Hop | 0 | 0 | 0 | 5 | 8 | 7 | 20 |
| Snare | 0 | 0 | 0 | 3 | 3 | 5 | 11 |
| Canopy | 0 | 0 | 0 | 12 | 12 | 12 | 36 |
| Blink | 0 | 0 | 0 | 1 | 1 | 0 | 2 |
| Tar | 5 | 6 | 4 | 4 | 2 | 3 | 24 |
| Patch | 8 | 8 | 7 | 9 | 9 | 10 | 51 |
| Slip | 6 | 4 | 5 | 2 | 3 | 6 | 26 |
| Shroud | 3 | 5 | 5 | 2 | 5 | 7 | 27 |
| Plate | 11 | 11 | 12 | 12 | 10 | 12 | 68 |
| Drift | 17 | 14 | 16 | 16 | 16 | 12 | 91 |
| Reel | 1 | 1 | 0 | 2 | 3 | 2 | 9 |
| Bulwark | 3 | 4 | 6 | 5 | 3 | 3 | 24 |
| Cord | 5 | 6 | 3 | 5 | 4 | 6 | 29 |
| Surge | 4 | 5 | 7 | 4 | 1 | 6 | 27 |
| Spring | 11 | 11 | 12 | 12 | 11 | 11 | 68 |
| Flicker | 11 | 11 | 7 | 10 | 10 | 10 | 59 |
| Kicker | 4 | 6 | 3 | 3 | 2 | 2 | 20 |
| Screen | 12 | 12 | 12 | 12 | 12 | 12 | 72 |
| Relay | 3 | 5 | 4 | 4 | 2 | 2 | 20 |
| Mire | 3 | 1 | 4 | 2 | 1 | 0 | 11 |
| Ward | 7 | 5 | 5 | 3 | 6 | 4 | 30 |

Kills with each weapon.

| Weapon | 1, seed 1 | 1, seed 2 | 1, seed 3 | 2, seed 1 | 2, seed 2 | 2, seed 3 | Sum |
|---|---|---|---|---|---|---|---|
| Base weapon | 56 | 45 | 52 | 63 | 52 | 45 | 313 |
| Scatter gun | 6 | 4 | 7 | 8 | 2 | 10 | 37 |
| Long rifle | 0 | 2 | 3 | 0 | 0 | 0 | 5 |
| Rail | 5 | 5 | 2 | 0 | 0 | 0 | 12 |
| Launcher | 2 | 2 | 4 | 3 | 3 | 2 | 16 |
| Lobber | 0 | 0 | 0 | 2 | 0 | 2 | 4 |
| Lance | 0 | 0 | 0 | 2 | 2 | 3 | 7 |
| Coil gun | 0 | 3 | 2 | 1 | 3 | 1 | 10 |
| Stinger | 8 | 11 | 8 | 2 | 8 | 5 | 42 |
| Hand cannon | 1 | 0 | 0 | 0 | 0 | 0 | 1 |
| Dart gun | 1 | 1 | 3 | 2 | 4 | 3 | 14 |
| Choke gun | 1 | 6 | 6 | 5 | 5 | 11 | 34 |
| Thumper | 0 | 0 | 0 | 0 | 0 | 0 | 0 |

- **Points for T35 from these six runs:** the bots killed nobody with the thumper and one player with the hand cannon, and they used Blink 2 times. The tests show that a bot can use each of them. No check asks for a number.
- **The second pair with seed 3 has 18 stuck events, 2 under the count that fails.** Another platform can count other numbers, so watch this test in the first Windows run.
- M1: `0 differences in 489 values: 18 skills, 6 weapons, 6 models, 6 weapon views`.
- M2: `tick_ms_p99=0.371` in the timing test, and `tick_ms_p99=0.37` with each pair of lists.
- M3: with the first lists the seeds 1, 2 and 3 give `rounds_a` 9, 8, 11, `rounds_b` 3, 4, 1, `kills_a` 46, 45, 57, `kills_b` 26, 34, 25 and `stuck` 5, 2, 2. With the second lists they give 9, 7, 8, then 3, 5, 4, then 52, 44, 48, then 22, 38, 29 and `stuck` 19, 7, 9. All equal the values before the ticket.
- M4: exit code 0 and no `GL error`, 7500 ticks and 6331 frames. `tools/night.py` ran it.
- M5 is open: run by `tools/night.py`.
- `ctest --preset debug`: 946 of 946 tests passed. `ctest --preset release`: 965 of 965 passed. The `lint` build and `format-check` are clean.
- The code review added two regular tests to `tests/skill_use_test.cpp` for rules that no acceptance test covers: a skill along the movement needs no aim, and `SkillUser` starts the wait of an `escape` that turns the bot away only for a visible enemy. The locked test of that wait sets `isWaiting` itself. Each one failed with a broken variant of the code.
- `git diff 906627d -- tests/acceptance/T34-characters-7-to-12/` printed nothing, and `git status --porcelain` of that folder printed nothing.
- Locked tests of older tickets: T28 (commit 38a403e) changed in the step "unlock", before the code. Decision 570 has the reason. The code step changed none.
- **RULE CHANGE, decision 564:** five rules of PLAN 9 for bots. The design of the ticket has the reasons.
- **Not verified:** how the skills, the weapons and the looks feel in play, and how a strip looks. T35 judges them.
- Decisions 563 to 573 are in `docs/DECISIONS.md`. All were night choices. The owner accepted them on 2026-12-31 (decision 665). T35 has the numbers to try.

- Window run by `tools/night.py`: `build/debug/project341 --seed 1 --ticks 1250` gave exit code 0 and no `GL error` line.
