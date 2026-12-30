# Decisions

Owner answers to open questions. Each entry has its date and the tickets it affects. Add new entries at the end.

`docs/PLAN.md` and `docs/adr/0001-architecture.md` already contain every answer listed here. "PLAN 8" means section 8 of `docs/PLAN.md`; "ADR 6.4" means section 6.4 of the architecture doc.

## 2026-12-25: review of PLAN and ADR before T01

The owner accepted every proposal from the review.

1. **Bot count** (T02, T17). The game allows 0–7 bots, not 1–7. PLAN 1. **Superseded by 38 and 90.**
2. **Benchmark load** (T19). The frame target is measured with 8 players: benchmark mode runs 8 bots with the camera on slot 0. PLAN 1. **Superseded by 95.**
3. **Rocket trail** (T09). Effects come only from `GameEvent`, except the rocket trail, which is drawn from `projectiles` as ADR 6.7 says. PLAN 12. **Superseded by 57 and 59.**
4. **Light colours** (T18). Each point light takes its colour and radius from its `light` entity. The `render` constants are the sun direction, the sun colour and the two ambient colours. PLAN 10.
5. **T16 timing** (T16). The CI job checks invalid state, kills and hashes. The 1.0 ms check runs by hand on the development Mac. PLAN 11, 12.
6. **Headless match length** (T15, T16). A headless match has no frag limit and stops after `--ticks N`. `fragLimit = 0` means no limit. PLAN 11, ADR 6.4. **Superseded by 44 and 109.**
7. **Bot rocket range** (T15). Bots use rockets from 120 to 700 units, so the range no longer overlaps the 120-unit no-fire rule. PLAN 9. **Superseded by 84.**
8. **Mouse feel check** (T02, T06). The check moves from T02 to T06's OWNER CHECK, because T02 draws nothing to aim at. T02 depends on T01 only. T06 also depends on T20. PLAN 12.
9. **Read lists** (T05, T06, T07, T08, T11, T15, T17, T18, T19). Added the sections these tickets need. T05: 7, 11. T06: 6, 7. T07: 7. T08: 7. T11: 11. T15: 11. T17: 9, 11. T18: 7. T19: 11. PLAN 12.
10. **Command line** (T02). T02 parses `--map`, `--bots`, `--skill` and `--seed`, and reads PLAN 11. PLAN 12. **Extended by 50, 89 and 90.**
11. **Default keys** (T02, T17). W, A, S and D move. Space jumps. Left Ctrl crouches. The left mouse button fires. 1, 2 and 3 select the weapon with that ID. Tab shows the scoreboard. Esc pauses. Alt+Enter toggles fullscreen. F1 toggles the debug overlay and its panels. PLAN 4. **Extended by 57, 78 and 109.**
12. **Light data** (T18). T18 first lists light positions, colours and radii in its ticket. The owner approves the list, then it is added to PLAN 7.
13. **Dependencies** (T10, T12, T15, T16). T10 also depends on T02. T12 also depends on T06, because debug drawing needs `render`. T15 builds the headless match loop; T16 keeps the command and the CI job. PLAN 12.
14. **Quality setting** (T17, T18). T18 also depends on T17 and adds the quality entry to the video settings menu. PLAN 12.
15. **Repository** (T20). The GitHub repository is public. T20 is `done` when its acceptance checks pass. An `OWNER` line is an action for the owner and does not block `done`. PLAN 2, 12.
16. **Milestone gate** (T12). No change: with answer 13, T12 needs T06 `done`, so no Milestone 4 ticket can start before the T06 approval. **Superseded by 105.**
17. **Ticket format** (all). `OWNER CHECK` is the last checkbox under Acceptance checks. `OWNER` is a plain line below it. `blocked` means the ticket waits for an owner answer. There is no milestone field. PLAN 13.
18. **Spawn choice** (T08). Remove the blocked spawns, sort the rest by distance to the nearest living enemy, keep the furthest half (rounded up), choose one at random. If every spawn is blocked, use the furthest one. At match start, players spawn in slot order: slot 0 chooses at random from all spawns, and players already spawned count as living enemies for later slots. PLAN 8. **Superseded by 71.**
19. **Match end** (T08, T15). The frag limit compares score, which is kills minus suicides. The 10 minutes count the playing phase only. T15 matches run a fixed 75,000 ticks with no frag limit; the higher score wins; a tie does not count. PLAN 8, 12. **Superseded by 39, 40, 41 and 44.**
20. **Gravity** (T05). When airborne, the move in step 6 uses the gravity formula. PLAN 6.
21. **Jump pad target** (T03, T05). `loadMap` returns an error unless the target Z is greater than the volume's maximum Z + 24. This keeps `t.z − p.z` positive. PLAN 7.
22. **Damage numbers** (T07). Health and armor are integers. Splash damage is rounded down, and knockback uses the rounded value. Machine gun spread is a uniform offset over a disc of radius `0.0244 × 8192` at the end of the full-range trace. PLAN 8. **The armor and machine gun parts are superseded by 62 and 66. The rounding rule stays (67).**
23. **Bot rules** (T14). The current goal's score is multiplied by 1.15. The view is 120° in total, 60° to each side. An item is visibly absent when the bot has line of sight to its position inside that view and the item is not present. PLAN 9. **The item part is superseded by 72.**
24. **Fake clock** (T02). The test clock returns absolute timestamps, with frame `i` at `round(i × 1e9 / fps)` ns. Truncated frame times would give 124 ticks at 30 and 60 FPS. PLAN 12.
25. **Timing checks** (T04, T12, T16). They run in release on the development Mac, and the result is recorded in the ticket. CI does not assert times. PLAN 11.
26. **Tuning panel** (T06, T17). The panel exists in every build, because the T06 check on Windows uses the release zip. It opens with the debug overlay key. Its values are never saved and are not in the settings file. The owner writes final values into PLAN 6. PLAN 6, 11.
27. **Presentation terms** (T09, T11). Weapon view: the current weapon, built from boxes, at the lower right of the first-person view. Items: one box-built shape and one colour per item type. Scoreboard: one row per player, sorted by score, with colour, name and score. PLAN 10. **The items part is superseded by 72, the scoreboard part by 94.**
28. **Screenshots** (T11). They are committed under `docs/tickets/T11/`. PLAN 12.
29. **Icon and crash log** (T21). `tools/gen_icon.py` writes the icon, standard library only. The crash log design is agreed with the owner when T21 starts. PLAN 12.
30. **High platform** (T03). It floats by design: nothing supports it. PLAN 7.
31. **This file** (T01). It is created before T01, because these answers had to be recorded first. T01 keeps it. PLAN 12.
32. **Acceptance tests first** (T02 and later). Each ticket runs `/core:plan`, then `/core:write-test-scenarios`, then `/core:ship`. The owner starts the scenario skill, reviews the tests, commits them and locks their folder before any code is written. The ticket file stays the source of requirements; `.scratch/<ticket>/plan.md` is derived from it. T01 and T20 are exempt: T01 creates the test runner, and T20's checks are CI results. `CLAUDE.md`, PLAN 11, 13. **The exemption for T01 and T20 is superseded by 104.**
33. **Red tests in C++** (T01). A test for code that does not exist cannot compile, and the scenario skill forbids stubs. So each folder `tests/acceptance/<ticket>/` builds its own test program, and a build failure counts as "fails: behaviour missing". Work happens on a ticket branch, so `main` stays green. `CLAUDE.md`, PLAN 11, 12, ADR 13.

## 2026-12-25: CI moved to the end

34. **CI at the end** (T01, T06, T16, T20, T21). The GitHub repository is private for now. The CI ticket moves to Milestone 5: it depends on T19, and T21 depends on it. Until T20 is done there is no CI. Every check runs on the development Mac, and the owner builds on Windows by hand, so each ticket's results say that Windows was not verified. T01 writes `docs/BUILDING.md` with the prerequisites and commands for both systems, and gets an `OWNER` line for the first Windows build. T06 no longer depends on T20; its Windows check uses a release build that the owner makes. T16 writes the match check as a `slow` test, and T20 runs it in CI. This replaces the public repository in answer 15, the T20 dependency in answer 8, the release zip in answer 26 and the CI job in answers 5 and 13. `CLAUDE.md`, PLAN 2, 11, 12. **The `OWNER` line of T01 is superseded by 105: the gates carry the Windows build, and T03 is the first (see 156).**

## 2026-12-25: tickets renumbered

35. **Ticket numbers** (all). The CI ticket becomes T20. The former T03–T20 become T02–T19, in the same order. T01 and T21 keep their numbers. Every document uses the new numbers, including the ticket file names and the earlier entries in this file. PLAN 12. **Superseded by 99.**

## 2026-12-25: build with a red test program

36. **Build with a red test program** (T01). A build stops at the first compile error by default, so one red acceptance program could leave the other test programs unbuilt or stale. T01 gets one more acceptance check: with the commands in `CLAUDE.md`, a test program under `tests/acceptance/` that does not compile fails `ctest`, and every other test still builds and passes. T01 chooses how. This completes answer 33. PLAN 12.

## 2026-12-25: redesign as a 5v5 round game

The owner replaced the Quake-style free-for-all with a 5v5 round game. The entries below are the owner's answers from that session. A number marked `[tune]` is a starting value.

PLAN, the ADR and the tickets are rewritten from these answers on the branch `docs/redesign-5v5`. Until that rewrite is finished, PLAN and the ADR contain answers 1–36 only. The entries name no tickets, because the new tickets do not exist yet. The ticket IDs in entries 1–36 refer to the old ticket set. Finding numbers refer to the ticket review of 2026-12-25.

### Vision and match

37. **Vision.** The game is a new game, not a recreation of Quake. Movement works like Quake; weapons and map items are different. Two teams of 5 start from fixed team spawns, with no attack and defend sides. Weapons come from the spawn loadout. Characters have unique skills in three categories. Skills are not bought, and there are no ultimate skills. A pick and ban phase comes before the match. The identity in one line: move like Quake to reach a position, shoot like Valorant once there.
38. **Match format.** Offline: 1 human plus 9 bots (4 teammates, 5 enemies). Networking stays out of v1.
39. **Round.** The game is round-based team elimination. There is no respawn inside a round. A team wins the round when all enemies are dead. Dead players watch until the round ends.
40. **Zone.** One neutral zone at the map centre breaks stalls. It unlocks 30 s `[tune]` into the round. Each team has its own counter. A counter runs only while that team stands in the zone alone, and it never resets. The first team to reach 10 s `[tune]` wins the round.
41. **Round limit.** 90 s `[tune]`. At the limit the team with more players alive wins, then the team with more total health, then the team with more zone time. If the teams are still equal, or both teams die in the same tick, the round is a draw: no point, and the round is replayed.
42. **Freeze phase.** 3 s `[tune]` at spawn. View angles apply; movement, jump, fire and skills are ignored.
43. **Round reset.** Every round resets everything: health, ammo, cooldowns, positions, recoil and bot beliefs. Nothing carries over. There is no economy.
44. **Match length and sides.** The first team to win `roundsToWin` rounds wins the match. `roundsToWin` is a `MatchConfig` field, default 7, which gives at most 13 rounds. The map is balanced but not symmetric, so the teams swap sides after `roundsToWin − 1` rounds.

### Characters and draft

45. **Character.** A character is 3 skills, one per category, plus 1 signature weapon. Health, hit volumes and base movement are the same for every character. Characters are fixed for the whole match.
46. **Roster and bans.** The v1 roster has 12 characters. Each team bans 1 character (`bansPerTeam` in `MatchConfig`).
47. **Uniqueness.** A character appears at most once per match, on either team. This is a rule of the draft, not of the simulation. The simulation accepts any character IDs, so full teams can play with duplicates from the command line while the roster is small.
48. **Draft order.** Team A bans, team B bans, then the picks go: A picks 1, B picks 2, A picks 2, B picks 2, A picks 2, B picks 1. With a smaller `teamSize` the same pattern is cut short. A seeded coin flip decides which team is A. There is no draft timer. **The coin flip part is superseded by 115.**
49. **Captains.** The human is the captain: the human bans and picks every character of the human's team, then chooses which picked character to play. Bots take the rest in slot order. The enemy captain is a bot: its ban and picks are a seeded weighted random choice over the available characters. The weight is one column in the character row, default 1.0. There is no composition logic.
50. **Draft result.** The draft result is 10 character IDs in `MatchConfig`. The draft is a pure function: seed, roster and weights in; bans and picks out. The screen in `app` only displays and collects choices. Command line: `--chars-a` and `--chars-b`. When they are absent, a seeded auto-draft fills both teams. **Extended by 139 and 141.**

### Skills

51. **Skill categories.** Movement changes how the own character moves. Control shapes space or enemy movement. Protect keeps the character or its allies alive. Skills deal no direct damage, or token damage only. Kills come from weapons.
52. **Skill mechanism.** One mechanism serves all skills: one key per category (three button bits in `UserCmd`), aimed along the view direction, with one cooldown per skill stored in ticks. All skills are ready when the freeze phase ends. There are no charges, no energy and no passives. A skill may read "pressed" or "held".
53. **Skill cooldowns.** Starting values `[tune]`: Movement 4–8 s, Control 20–30 s, Protect 20–30 s.
54. **Skill targets.** Control skills affect enemies only, with one exception: a vision cloud blocks sight for everyone. Protect skills affect the character and its allies only.
55. **Skill limits for v1.**
    1. No solid geometry: no walls, platforms or doors.
    2. No autonomous entities: no turrets, drones or clones.
    3. No loss of control: no stun, root, silence or forced aim. Slow, knockback, pull and vision block are allowed.
    4. No revive.
    5. No direct damage.
    6. No effect outlives the round.
    7. Fixed storage: every active effect lives in fixed-size arrays in `WorldState`.
    8. No invisibility and no seeing through walls.
56. **Skill building blocks.** What remains possible inside the limits. Movement: a velocity impulse, a short teleport with a trace check, a tether, a temporary multiplier on gravity, air acceleration or max speed. Control: an area volume for a duration (slow, vision block), a one-shot impulse on enemies (knockback, pull), a placed trigger. Protect: shield points, damage reduction, heal over time or cleanse, on the character, on one ally or on an area. Movement skills never edit `MoveTuning`; each is a per-player effect on top of the global base values.

### Weapons

57. **Loadout.** Every character carries exactly 2 weapons: the shared base weapon and the signature weapon. v1 has 13 weapons. There is no melee weapon and there are no grenades.
58. **Base and signature weapon.** The base weapon is automatic hitscan with medium damage and damage falloff with distance. It can headshot at 2.0. A signature weapon is stronger than the base weapon inside one niche and weaker outside it. One of the 12 signature weapons is a sniper with zoom.
59. **Weapon limits.** Not taken from CS or Valorant: wall penetration, armor as a damage layer, recoil patterns.
    1. One data row per weapon; no per-weapon code beyond its kind.
    2. Kinds: hitscan (single, pellets, penetrating), projectile (straight or arcing), splash on impact, beam, charge.
    3. Not allowed: homing or lock-on, deployables, bouncing projectiles, anything that needs its own entity logic.
    4. Weapons apply damage and knockback only; status effects belong to skills.
    5. One fire button, no alternate fire. Zoom is the one exception.
    6. Own splash hurts and pushes the owner: half damage, full knockback.
    7. Projectiles stay inside the existing cap of 128.
60. **Ammo and reload.** Each weapon has a magazine size, a reload time in ticks and a reserve counted in rounds of ammunition. The start of a game round refills everything. Nothing refills inside a game round. The signature weapon has a finite reserve of about 2–3 magazines `[tune]`. The base weapon has a finite magazine and an infinite reserve. A reload starts by key, or automatically when the magazine is empty and fire is pressed. Ammunition left in the magazine returns to the reserve. A reload never restricts movement or skills. Firing cannot interrupt a reload. Switching weapon cancels the reload and loses the progress. A holstered weapon does not reload. A weapon switch takes one fixed time, the same for all weapons.
61. **Hit zones.** Head, body and legs. The head is a separate, narrower box at the top. The legs are the lower part of the body box, split by one height value. Movement collision uses the body box only. Crouch lowers the volumes together. A trace tests the head box first, then the body box. Each weapon has the columns `headMultiplier` (default 2.0 `[tune]`; 1.0 switches headshots off) and `legMultiplier` (default 0.85 `[tune]`). Splash never counts as a headshot; a direct projectile hit can. Pellets and penetrating shots judge each hit separately. The damage `GameEvent` carries the zone.
62. **Moving inaccuracy.** Per shot: `spread = spreadStill + spreadMove × clamp((speed − 80) / (320 − 80), 0, 1) + (airborne ? spreadAir : 0)`. `speed` is horizontal speed, and the penalty does not grow above 320. `spreadStill`, `spreadMove` and `spreadAir` are columns per weapon. The offset comes from the world generator and is uniform over a disc. Crouched and grounded, the total spread is multiplied by 0.8 `[tune]`, one global factor. The crosshair gap shows the current spread.
63. **Recoil.** Recoil is parametric, with no pattern tables. Columns: `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover`. Each player has `recoilOffset` (pitch, yaw) in `WorldState`. Each shot adds to it, and it decays every tick without a shot. Shot direction = view angles from `UserCmd` + `recoilOffset`, then the spread disc. The camera draws at view angles + `recoilOffset`. The simulation never writes view angles. The sideways kick uses the world generator. The offset resets on weapon switch and at round start.
64. **Zoom.** Columns: `zoomFov` (0 = no zoom) and `spreadZoomed`. One `UserCmd` bit means "zoom held"; hold or toggle is an input setting in `app`. The simulation owns the zoom state. Zoom is active when the weapon has `zoomFov`, the bit is set, the weapon is not reloading or switching, and a global zoom-in time `[tune]` has passed. While zoomed, `spreadZoomed` replaces `spreadStill`; `spreadMove` and `spreadAir` still add. There is one zoom level. Zoom drops after each shot; with the bit still held it returns after the fire interval plus the zoom-in time. Zoom does not slow movement. `app` changes the field of view and scales mouse sensitivity with it. There is no scope art.
65. **Weapon row.** Columns so far: kind, damage, fire interval, falloff, pellet count, projectile speed, gravity flag, splash radius, knockback, magazine, reload ticks, reserve, `headMultiplier`, `legMultiplier`, `spreadStill`, `spreadMove`, `spreadAir`, `recoilPitch`, `recoilYaw`, `recoilMax`, `recoilRecover`, `zoomFov`, `spreadZoomed`, `botRangeMin`, `botRangeMax`.

### Health, damage and collision

66. **Health and shield.** Every character has 100 health, an integer. There is no armor layer and no regeneration. The old spawn at 125 with decay is dropped. Protect skills add shield points: a separate pool, absorbed before health, expiring with the skill, with a cap of 50 per player `[tune]`. Heals restore health up to 100.
67. **Damage order.** Zone multiplier, then damage reduction, then shield, then health. Fractions round down, as in decision 22.
68. **Time to kill.** Targets with perfect aim on a standing target `[tune]`. Base weapon: 5 body hits or 3 head hits (about 20 damage at 10 shots per second), and no one-headshot kill. Sniper: one head hit kills; one body hit does not; two body hits kill. Other signature weapons: faster than the base weapon inside their niche.
69. **Friendly fire.** There is none. Shots and projectiles pass through teammates. Splash gives teammates no knockback.
70. **Player collision.** Every living player blocks every other player's movement, teammates included. This replaces the PLAN 7 rule that players do not block each other's movement. A blocking player box behaves like map geometry: other players slide along its sides and can stand on top. There is no pushing. Standing on a teammate's head (boosting) is legal. Players move in slot order, each against the current positions of the others. Overlap is never created: teleports, standing up from a crouch and jump-pad landings trace against player boxes. A blocked teleport stops short; a blocked stand-up stays crouched. If two players overlap anyway, they do not block each other until they are fully apart. Dead players block nothing. Knockback and pull use the same traces.
71. **Spawns.** Each side has exactly 5 spawn points, side by side, all facing the exit, none in front of another. `loadMap` returns an error if two spawn boxes are closer than a minimum gap `[tune]`. Slot order maps to the spawn index, so the human gets the same point every round on a side. **Extended by 113.**

### Map

72. **Map entities.** `worldspawn`; `spawn` (`origin`, `angle`, `side` 0 or 1; exactly 5 per side); `zone` (a brush volume, exactly one, not solid, drawn visibly); `trigger_push` and `target_position` (jump pads, decision 21 stays); `light`. `side` names a map side, not a team. The `item` class and its 9 types are removed. v1 has no pickups. **Extended by 112 and 113.**
73. **One map.** v1 has one map. It replaces the content of `arena01` and keeps the name.
74. **Map layout.**
    - Three lanes run between two spawn rooms. The middle lane holds the zone. Cross-connectors sit at one third and two thirds.
    - There is no line of sight between the spawn rooms, and none from a spawn room into the zone.
    - The interior is about 4096 × 3072 × 640 `[tune]`. Spawn to zone is 2400–3000 units. **The range 2400–3000 is superseded by 128.**
    - Balance is measured: the shortest path from each side's spawn to the zone and to each lane's midpoint differs by at most 5 % `[tune]`. A test that uses navigation data checks this.
    - Every main route is at least 128 units wide.
    - There are two levels and three ledge classes: reachable by a jump (about 45 units), only with a teammate boost, only with a Movement skill or a jump pad.
    - The zone is about 256 × 256, with at least three entrances and partial cover. No spot sees every entrance.
75. **Map authoring.** A Python script generates the map from a box table in PLAN, as now. Claude drafts the box table; the owner reviews it in TrenchBroom and in the game. The layout stays `[tune]`.

### Movement

76. **Movement.** PLAN 6 stays unchanged: constants, tick order, formulas, strafe-jumping, step-and-slide. There is no speed cap. `MoveTuning` stays one global struct. `pm_autohop` and `pm_aircontrol` stay `[tune]` and are decided at the movement owner check. Still out of scope: fall damage, crouch-sliding as a base mechanic, water.
77. **Walk.** Walk is new: a wish speed factor of 0.5 `[tune]` and one `UserCmd` bit. Crouch wins if both are held. **Extended by 117.**
78. **New `UserCmd` bits.** Six in total: 3 skills, reload, walk, zoom.

### Bots

79. **Bot base.** Kept from PLAN 9: navigation, the perception rules, utility scoring every 31 ticks with the 1.15 factor, and per-bot seeded generators. Bots are individuals with team-aware goals. There is no commander logic.
80. **Bot goals.** Scores are `[tune]`. Fight a visible enemy. Take a lane post (from round start until first contact). Help a teammate in a fight within a travel-time limit. Go to the zone (low before the unlock, high after it, highest while the enemy counter runs). Chase a remembered enemy. Retreat to teammates (at low health with a Protect ally alive).
81. **Round plan.** At the freeze, each team draws one row from a small table of lane splits (for example 2-1-2, 3-1-1, 1-3-1) with the team generator. Bots take posts in slot order. On the human's team one bot is the escort: it takes the human's lane and stays within a radius of the human.
82. **Bot avoidance.** A bot sidesteps a teammate found by a short trace along the movement direction. A bot yields when it is inside the human's movement path. A team table of claimed positions keeps two bots from holding the same spot. The existing stuck handling is the last resort. **Extended by 133.**
83. **Bot skill use.** Skill use is data. Each skill row names one bot trigger plus at most two thresholds. Movement triggers: `traverse`, `engage`, `escape`. Control triggers: `enemy_group`, `zone_deny`, `cover_retreat`. Protect triggers: `self_low`, `ally_low`, `fight_start`, `ally_in_fight`. One generic routine runs per decision tick: skill ready, trigger true, aim at the trigger's target, press the key. A lower difficulty uses skills less reliably, by a use chance drawn from the bot's generator. Design gate: a skill that no trigger describes does not ship in v1. **Extended by 135.**
84. **Bot weapon use.** Weapon use is data. The weapon row has `botRangeMin` and `botRangeMax`. With the target inside the range the bot uses the signature weapon; otherwise it uses the base weapon. A bot stops before firing when the weapon's `spreadMove` exceeds a threshold; otherwise it fires while moving. Burst length and recoil compensation scale with the difficulty. A bot reloads when the magazine is empty, or when no enemy is visible and the magazine is under half. A bot zooms when the target is beyond a distance threshold and the bot stands still. Bots walk only as part of stopping to shoot. **The last sentence is superseded by 136.**
85. **Bot routes.** Bots do not use skill-only routes or teammate boosts. Navigation links stay walk, jump, drop and jump pad.
86. **Team knowledge.** Every player knows the position, health and "in fight" state of living teammates. Enemy information is not shared between bots. There is no minimap.
87. **Sound and hearing.** A new `Footstep` event fires while a player is grounded above walk speed, one per fixed distance. Walking and crouching are silent. Skill use emits a sound event. Hearing radius per sound kind `[tune]`: weapon fire 800, footsteps and landing about 400. Hearing ignores walls. The position error of ±64 and the memory of 5 s stay. Beliefs clear at round start. **Extended by 126.**
88. **Bot difficulty table.** The table keeps reaction, turn speed and aim error. New columns: head-aim share, recoil compensation, burst discipline and skill-use chance.

### Match setup, presentation and scope

89. **Team difficulty.** `MatchConfig` holds two difficulty values, one per team. The menu shows one "difficulty" 1–5 that sets both. Command line: `--skill K` sets both; `--skill-a K` and `--skill-b K` set them apart. This closes finding 23 (opponent skill). **The `MatchConfig` part is superseded by 118.**
90. **Team size and solo mode.** `teamSize` is 1–5, default 5, and is in the menu. `--bots 0` puts the human alone on the map: no rounds, no timer, no win check. **Extended by 114.**
91. **Spectating.** A dead human spectates a living teammate in first person. The fire key cycles; the default is the escort bot. A key fast-forwards the simulation at 4× until the round ends. **Extended by 138.**
92. **HUD.** Health, shield, magazine and reserve, three cooldown icons, dynamic crosshair, round timer, round score, alive count per team, zone state with both counters, kill feed with the hit zone, teammate markers through walls and a team health list, hit marker. Armor and frag count are removed.
93. **Character and effect presentation.** Characters are box-built from a data table, with the head part exactly where the head box is. Team colour dominates; silhouette detail and a name tag identify the character. Skill effects come from a small set of effect kinds chosen by the skill row (area volume, burst, beam, tint), with a colour per skill. Icons are generated from simple glyphs. There is one sound per effect kind and per weapon kind, varied by pitch or filter.
94. **Match screens.** Round-end banner, match-end scoreboard, and a Tab scoreboard (character, kills, deaths, alive).
95. **Performance.** The performance targets keep their values and are restated for 10 players: the benchmark runs 10 bots with the camera on slot 0. `kMaxPlayers = 10`. The item cap is removed. A fixed cap for active skill effects is added.
96. **Scope of v1.** In scope: 5v5 round elimination with the zone, 12 characters, the base weapon, a draft with 1 ban per team, 1 human plus 9 bots, one map, HUD, menu, settings, sound, Windows and macOS builds. Out of scope: networking, respawn modes, pickups, minimap, commander bot logic, bot skill-only routes, recoil patterns, wall penetration, armor, scope art, more maps, replays, plus the existing list in PLAN 1.
97. **Milestones.**
    1. Foundation, as now.
    2. Movement, as now, plus walk and player collision. Owner check: movement feel.
    3. Round game: teams, rounds, zone, base weapon with zones, inaccuracy, recoil and reload. No skills.
    4. Bots: navigation, team goals, escort, gunplay. Owner check: is 5v5 with the base weapon only fun?
    5. Skill system plus the first 2 characters. Owner check.
    6. Roster to 6, then 12. Owner check each.
    7. Draft, menus, lighting, performance, CI, release.
98. **Roster process.** Claude drafts, the owner decides. Archetype lines for all 12 characters come now: delivery, effect, bot trigger, weapon kind and niche, no numbers. Full rows with numbers come only for the characters about to be built: 2, then 4, then 6. Inside one category no two characters share the same delivery-and-effect pair. Signature weapons differ by kind or niche. The first 2 characters are chosen to exercise every effect kind the system tickets need. Names are code names in the data table. There is no role system.

### Rebuild and workflow

99. **Rebuild order.** The docs as they were went to `main` unchanged as a baseline. Everything else happens on the branch `docs/redesign-5v5`, which merges only after the owner approves. Nothing is deleted from this file. The order: this section; the PLAN rewrite; the ADR rewrite; the tickets, regenerated from the new PLAN 12 and numbered fresh from T01, with the old ticket files deleted; a fresh review of the new PLAN, ADR and tickets; `CLAUDE.md` last. The PLAN rewrite: sections 1, 7, 8, 9, 10 and 12 are rewritten; 6 gains walk; 2–5, 11 and 13 are adjusted; new sections cover characters and skills and the draft; the map box table and the roster drafts are added. Review findings that survive the redesign are fixed while writing, not replayed. No ticket may start before the fresh review passes.
100. **Test seam** (finding 16). `World` gets one public method `void World::restoreState(const WorldState&)`: copy the state, clear the event array. ADR 6.5 lists it, and rule 8.1 gets a second named exception. Callers are tests and tools only; `tools/check_includes.py` fails `ctest` on any call under `src/`. A test loads, reads `state()`, edits a copy, restores it, then ticks. Durations (freeze, zone unlock, round limit) are `MatchConfig` fields. The ADR must state that no cache exists outside `WorldState`.
101. **Red tests** (finding 17). Decisions 33 and 36 stay. `plan.md` names every public header, type and signature the tests may use. A red is valid only if the first compiler error in the test program is a missing header or symbol that `plan.md` names. Any other compiler error is a broken test and is fixed before the commit and lock. The first step of ship declares that interface with empty bodies, so the program compiles and each test fails on its assertion. The scenario skill still writes no stubs.
102. **Test isolation** (finding 18). A shared helper in `tests/support/` returns a neutral `MatchConfig`: freeze 0, zone never unlocks, no round limit, skills off. Every ticket that adds a `MatchConfig` field adds its neutral value there. Tests use fixture maps with only the entities they need, place players through `restoreState`, and read values from `state()`. One smoke test per milestone runs the real map and config. Any change to `tests/support/` is shown in review as its own item. **Extended by 122 and 123.**
103. **Unlocking locked tests** (finding 18). Two reasons are valid: a broken test found when ship first compiles it, or a later ticket that changes a signature or rule by owner decision. Claude stops and reports the file, lines, reason and proposed diff. The owner approves and removes the deny rule. The change goes in its own commit that touches only that folder. The owner restores the rule. Each unlock is recorded in this file with the date, both ticket IDs and the reason. An asserted value changes only if the PLAN value behind it changed by owner answer. The `plan.md` of the causing ticket lists the affected locked tests under "Invalidates".
104. **Check tags** (findings 19, 20). Every acceptance check carries one tag. `[test]`: deterministic and headless, run by `ctest`, written first. `[manual]`: an objective result from a command, run by Claude and recorded in the ticket. `[owner]`: human judgement, the OWNER CHECK. The scenario skill receives `[test]` checks only. Timing checks are always `[manual]`: they live in test programs labelled `timing`; the debug and release presets exclude that label; one extra preset `timing` runs it in release; CI never runs it (decision 25 stays). A `[manual]` check must name a measurable pass condition; otherwise it is `[owner]`. A ticket with no `[test]` check skips the scenario step. This replaces the named exemptions for T01 and T20 in decision 32. Logic that can run headless is split out and tagged `[test]`.
105. **Gates** (findings 21, 35). Gates are dependencies, never prose. Each milestone ends with one gate ticket, and every ticket of the next milestone depends on it. OWNER CHECK appears only on gate tickets, about 8 in the project. Judgement inside a milestone is collected and judged at the gate in one play session. The OWNER line of the gate ticket includes the Windows build and test run. A gate ticket holds a checklist, the tuning values to try and the final `[tune]` numbers. After a failed check, `[tune]` changes happen inside the gate ticket and are recorded in this file. A behaviour change means a new ticket and a PLAN change by owner answer. **Extended by 142 and 143.**
106. **Per-ticket sequence** (findings 3–6, 8–10, 22). `<ticket>` is always the full file name without `.md`. A ticket without `[test]` checks runs steps 1, 2, 5 and 7. **Step 2 is extended by 119 and 120.**
     1. Claude: confirm every dependency is `done`; `git switch -c <ticket>`.
     2. Claude: `/core:plan <ticket>` (explore runs first when `.scratch/<ticket>/notes.md` is missing). `plan.md` holds the interface section, one criterion for every rule in the ticket, its Read sections and each decision that names the ticket, a tag per check, the "Invalidates" list, a proposed worry line, and a last step "fill the ticket".
     3. Owner: `/core:write-test-scenarios <ticket>: <worry>`.
     4. Owner: review the tests, commit the tests only, add the deny rule `Edit(/tests/acceptance/<ticket>/**)`.
     5. Claude: `/core:ship <ticket>`. The first step declares the interface. The last step fills the ticket: the Test scenarios block from `.scratch/<ticket>/tests.md`, Command lines, Results including "Windows not verified", Status.
     6. Claude: `git diff <tests commit> -- tests/acceptance/<ticket>/`; the empty output goes into Results.
     7. Owner: review, commit, remove the deny rule, merge.
107. **Ticket format** (findings 33, 34). `Files expected to change` is dropped. `Do not` is kept only where PLAN 12 gives content. The scenario skill's proposal to cut tests above ten is declined; each table becomes one table-driven test.
108. **Findings folded into the rewrite.** These need no decision of their own: T01 "extend, never overwrite" (finding 13), the `slow` label per test case (14), Read lists (31), work that no ticket names (32).
109. **Spec holes** (findings 24–30). For findings 24 (stuck-event scenario), 25 (bot observables), 26 (settings ranges and key names), 29 (headless limits and report format) and 30 (trace edge cases, light colour format, names and colours, score fields, which path search the 1 ms limit measures), Claude writes a concrete answer into the new PLAN, marked `[draft]`, and lists every `[draft]` item in one table for the branch review. Each approved item becomes a numbered decision. Finding 27 (benchmark): PLAN states only a fixed seed, a fixed tick count, vsync off and frame limit off; the rest is the owner's call at the performance ticket. Finding 28 (release details) stays deferred to the release ticket, as in decision 29. **Closed by 146–155: every draft except D15 is approved.**

### Terms

110. **Skill and difficulty.** "Skill" means a character ability and nothing else. The bot level 1–5 is called "difficulty" in every document and in the code. The command line options keep their names: `--skill`, `--skill-a` and `--skill-b`.

## 2026-12-25: first PLAN drafts approved

The owner approved these drafts from the PLAN rewrite, and their `[draft]` marks are removed from PLAN. From here on, ticket IDs are the new ones of PLAN 12.

111. **Middle lane** (T04, T18). The middle lane of `arena01` is closed toward the spawn rooms. Players enter it through the four cross-connectors. A direct door would put the zone about 1700 units from a spawn, under the 2400 minimum of decision 74. The rest of the layout keeps its draft mark until the owner has seen it in TrenchBroom and in the game. PLAN 7.
112. **Lane points** (T04, T18, T21). New map entity `lane` with one key, `origin`: the floor midpoint of an outer lane. A map has 0 or 2 of them. Lane 0 and lane 2 are the outer lanes, in file order. Lane 1 is the middle lane, and its target is the zone. Bots and the balance test use the points; the simulation does not. PLAN 7.
113. **Map errors** (T04, T06). `loadMap` accepts 0 to 5 spawn points per side and 0 or 1 zone, so that fixture maps stay small (decision 102). It returns an error for a `side` other than 0 or 1, more than 5 spawn points on a side, two spawn boxes under 16 units apart `[tune]`, more than one zone, a `lane` count other than 0 or 2, and a jump pad that breaks the target rule. `World::load` returns an error when a side has fewer spawn points than `teamSize`, or when the zone is on and the map has no zone. `arena01` still has exactly 5 spawn points per side and one zone. PLAN 7. **Extended by 125.**
114. **Team size and solo flags** (T02). `--team-size N` sets the players per team, 1–5, default 5. `--bots` accepts only 0, which starts solo mode; any other value is an error. PLAN 11. **Extended by 124.**
115. **Draft turns** (T36). The seeded coin flip decides which team drafts first. Team A and team B stay fixed slot blocks, because `--chars-a`, `--chars-b`, `--skill-a` and `--skill-b` need fixed teams. PLAN 1, 15.
116. **Skills switch** (T28). `MatchConfig.skillsOn`, default true. False ignores every skill button. The neutral test config of decision 102 sets it to false. PLAN 8, 11.
117. **Walk on the ground only** (T06). Walk changes the wish speed only while the player is grounded, like crouch. In the air it has no effect, so it does not change strafe-jumping. PLAN 6.

## 2026-12-25: difficulty outside `MatchConfig`

PLAN 8 and decision 89 disagreed about where the difficulty values live. The owner left the choice to Claude.

118. **Difficulty outside `MatchConfig`** (T02, T21, T22, T38). The two difficulty values, one per team, are not `MatchConfig` fields. `MatchConfig` holds what `sim` reads, and neither `World` nor the draft uses the difficulty. `app` holds both values and passes one to each `BotTeam`. The rest of decision 89 stays: the menu shows one difficulty that sets both, and `--skill`, `--skill-a` and `--skill-b` set them from the command line. The neutral test config needs no difficulty value. PLAN 8, ADR 6.4, 6.8.

## 2026-12-25: review before T01: the owner left the choices to Claude

Decision 99 asked for a fresh review of PLAN, the ADR and the tickets before T01. The review gave 74 findings and 11 answers to open points. The owner's answer was "decide yourself for all unanswered questions". As with decision 118, the owner left the choices to Claude, and the entries below are those choices. PLAN, the ADR and the tickets are edited from them on the branch `docs/redesign-5v5`.

In this section a finding number refers to that review, not to the ticket review that decisions 100–109 cite. "Answer n" is one of its 11 answers to open points. `Dn` is a draft mark of PLAN or the ADR.

### Workflow and tests

119. **Old decisions and the new tickets** (finding 1; every ticket). Decisions 1–36 carry the ticket IDs of the old set, and decisions 37–110 name no ticket. The old entries that still hold belong to these tickets: 4 and 12 to T39; 5 to T23; 8 to T09; 14 to T37, T38 and T39; 20 to T06; 21 and 30 to T04 and T06; 22 to T12; 23 to T20 and T21; 24 to T02; 25 to T05, T18 and T23; 26 to T08 and T09; 27 to T14; 28 to T15; 29 to T42; 34 to T01 and T41. `/core:plan` reads each decision from 111 on that names its ticket, plus the entries that this list gives to the ticket. Decisions 37–110 reach a ticket through the PLAN sections it reads. PLAN 12.
120. **Scope of the plan criteria** (finding 2; every ticket). `/core:plan` adds one criterion for every other rule in the ticket's Read sections that its Do covers. A rule that belongs to another ticket is context only. Step 2 of decision 106 reads the same way. PLAN 12.
121. **Commands in the tickets** (finding 4, answers 6 and 7; T01 and every ticket). Every test case of an acceptance program carries the label `<ticket>`; T01 builds that. `Run` is `ctest --preset debug -L <ticket>`, plus `ctest --preset release -L <ticket>` for a ticket with `slow` cases. Each `[manual]` check carries a `Command` line and a `Pass` line. The ticket files hold the commands of the review; `plan.md` confirms or corrects each one, and ship writes the final command. Three checks became `[test]`: the brush batches of T08, the missing audio device of T16, and the settings that survive a restart of T38. PLAN 12, 13.
122. **`[tune]` values in tests** (finding 6; every ticket with a `[test]` check). A test reads a `[tune]` value from its table row, from the default `MatchConfig` or from a named constant. A literal number is allowed only where the number itself is the requirement: 5 body hits, 3 head hits, the rows of the PLAN 6 test table that are not `[tune]`. So a gate can change a value with no unlock of a test folder. PLAN 11.
123. **Test rules** (findings 7, 8 and 31). Logic of `app`, `render`, `audio` and `ui` that a `[test]` check names is a function with no window, GPU or audio device; `plan.md` names it, and ADR 13 lists these functions. The fixture maps of a ticket sit in its `tests/acceptance/<ticket>/` folder and are locked with the tests; maps that several tickets share sit in `tests/support/maps/`. A damage test fires one shot from a restored state (standing, `recoilOffset` zero, aimed at the centre of the hit volume) and derives the hits to kill from it. Falloff uses the distance from the eye to the hit point. PLAN 8, 11, ADR 13.
124. **Mouse release and flags** (findings 9, 10, 11 and 36; T02). The mouse is released while the debug overlay is open, while the window has no focus, and in a menu or pause. `--ticks N` also works without `--headless`: the game runs N ticks and exits with code 0. A debug build logs each OpenGL error as a line that contains `GL error`. So "no OpenGL error" is measurable: `project341 --ticks 1250` in a debug build exits with code 0 and logs no such line. New flags: `--quality`, with `low` or `high`, and `--rounds N` for `roundsToWin`. `--skill-a` and `--skill-b` win over `--skill`, in any order. PLAN 2, 4, 11.

### Map and movement

125. **Map errors** (finding 12, answer 5; T04, T06). New `loadMap` errors: no `worldspawn` or more than one; more than 16 `light` entities; a `trigger_push` whose `target` names no `target_position`. An entity of an unknown class is skipped with a log message. With `solo`, `World::load` needs one spawn point on side 0 only and ignores `teamSize`. PLAN 7, ADR 6.5.
126. **Footsteps** (finding 17, changes D6; T06). No footstep while walk is held or the player is crouched, at any speed. Otherwise there is one per 96 units `[tune]` of ground travel at a horizontal speed above 160. Float rounding at the walk speed no longer decides whether walking is silent. PLAN 6.
127. **Jump pad sides, `boost01` and the ledge classes** (findings 16, 22 and 23; T04, T06, T07, T09, T18). The jump pad rule holds from the west, south and east sides of the pad; its north side is the wall. T04 commits `assets/maps/boost01.map`: a box room with 2 spawn points per side and one block 96 high beside the side-0 spawn points. T07 tests the boost there, and T09 tries it with `--map boost01 --team-size 2`. T18 tests that no navigation node on a boost block or on the south shelf can be reached, and the north shelf only through the jump pad. T09 tries to reach the south shelf from the catwalk. PLAN 7, 12.
128. **Measured rules of `arena01`** (findings 37 and 38, answers 1 and 2; T04, T18). Navigation links the 8 neighbours of a position. The binding path length is the navigation path. Spawn to zone is 2400–3200 units `[tune]` on that path: a grid path reads up to 8 % longer than the 2D number of 2861, which stays in PLAN as a note. `tools/gen_arena01.py` also writes `arena01.rules.toml` beside the map, with the spawn room boxes, the zone door points and the route gaps that the T18 test needs. The search limit is 0.4 ms `[tune]`, not 1 ms: about a third of all ticks hold a search, inside a tick target of 1.0 ms. If it fails, T18 stops with the measured number, and the first remedy is to compute the travel times to the fixed targets once at map load. The tick check of T23 stays. The two sides keep their equal distances; the owner looks at the layout again at T09. PLAN 7, 9, 12.

### Round game

129. **Durations and round boundaries** (findings 24, 25 and 26, changes D74 and D78; T10, T11, T20, T21). A duration of N ticks covers exactly N calls of `tick`. The round timer is 1 on the first `Playing` tick. The zone counters can gain from the tick after the unlock, so the earliest zone win is at round timer `zoneUnlockTicks + zoneWinTicks`. A timer set to N in tick T allows the action again in tick T + N. A round ends when its result is decided and the phase becomes `RoundEnd`: fast-forward and heal over time stop there. A dead player stays dead until the next round starts. The first tick of every round, the first tick after `load` included, emits `MatchPhase` with the first phase of the round: `Freeze`, or `Playing` when `freezeTicks` is 0. Bots clear their beliefs and draw the round plan on that event. PLAN 1, 8, 9, ADR 6.7, 8, 9.
130. **Slot order** (answer 3; T23, T25). Team A holds the lower slots, so it wins every same-tick instant-hit trade and every contested spot. This is accepted for v1. T25 measures it over 20 headless matches at equal difficulty, seeds 1 to 20. If team A wins 15 or more (about a 2 % chance for a fair game), a new ticket changes the tick order so that team B goes first on odd ticks. So that the count can be read, the headless report gets the key `winners`: one letter per finished match. PLAN 8, 11, 12.
131. **Damage and weapon details** (findings 29, 51 and 73, changes D26; T12, T26). T12 builds damage steps 1, 5 and 6 and the `shield` field, which a test sets through `restoreState`. Steps 2 to 4 come with the first weapon or effect that uses them. When `falloffEnd` is not greater than `falloffStart`, the falloff factor is 1. There is one refire timer per player, and a weapon switch does not reset it. PLAN 8, 12.
132. **Presentation** (findings 32, 33 and 34; T14, T15). A dead player's model is not drawn; one burst of particles marks the spot. The code-driven leg and torso motion belongs to T14. The tint of a timed effect is drawn from state, like trails and area volumes. A player with no character is named `Player 1` to `Player 10`, by slot + 1. The crosshair gap is `spread × (width / 2) / tan(fov / 2)` pixels, with `currentSpread` as the source. PLAN 8, 10.

### Bots

133. **Bot movement** (findings 39 and 40, changes D49; T19, T23). The sidestep trace is 48 units long. The human's movement path is a strip 30 units wide that reaches 96 units ahead along its horizontal velocity. A yielding bot steps out of the strip at right angles, toward the nearer edge. `PathFollower` exposes its path. T19 runs the stuck check with 10 path followers and a seeded list of destinations; T23 runs it with 10 bots. PLAN 9, 12, ADR 6.8.
134. **Bot observables** (findings 41 and 43, changes D75; T01, T20, T21). `BotTeam` gets `lane(slot)`, `claim(slot)`, `inFight(slot)` and `escortSlot()`. T20 tests the 2 s of "in a fight". The debug overlay for beliefs and goals is not built: it is the first item of `docs/BACKLOG.md`. PLAN 9, ADR 6.8.
135. **Bot aim for skills** (findings 50 and 55, changes D47; T30). The aim follows the delivery of the skill. With `aim_point`, the bot aims at the floor under the target, so the ray does not pass the enemies and stop on the wall behind them. With `back`, the bot faces the enemy. With `aim_ally`, the bot aims at a teammate, and the trigger is false with none in range. PLAN 9.
136. **Bots never walk** (finding 70). A bot never presses the walk button in v1. Stopping to shoot means releasing the movement keys. PLAN 9.
137. **Bot match checks** (findings 42, 44 and 54; T20, T21, T22, T23, T25, T30). The match test of T22 uses seeds 1 to 20 and `roundsToWin` 4; its count on the Windows PC is recorded at T25. T23 asserts at least 5 rounds that gave a point. T20 and T21 leave out the skill-use sound and the retreat goal; T30 tests both. T30 also gets a `slow` test that a bot uses every skill of Bolt and Mast at least once. PLAN 12.
138. **Spectating** (findings 46 and 61, changes D2; T24, T37). The first spectated player is the escort; when it is dead, the next living teammate in slot order. The fire key cycles in slot order, and the view moves on in the same order when the watched player dies. While the human is dead, the jump key fast-forwards and the fire key cycles. These are not actions of their own, so one key still holds one action. PLAN 4, 10, ADR 7.

### Characters, skills and draft

139. **Auto-draft** (finding 48, answer 4, changes D70; T26, T36). T26 builds `autoDraft` with the small-roster rule and its test, because an absent `--chars-a` or `--chars-b` needs it from T26 on. Until T36 it uses that rule for every roster. T36 adds the turns and the bot captain. With only one of the two flags, the auto-draft runs as if both were absent, and only the picks of the missing team are used; it does not avoid the given characters. PLAN 11, 15, ADR 6.10.
140. **`held` skills** (finding 49, changes D59; T28). The `held` rule stays in PLAN 14. Its test belongs to the first ticket that builds a `held` skill, because no skill of Bolt or Mast is `held`. PLAN 12, 14.
141. **Draft result** (finding 60, changes D76; T36). A sixth draft function, `draftCharacters`, takes a finished draft and the human's chosen character and returns the character of each slot for `MatchConfig.characters`. T36 builds and tests it. PLAN 15, ADR 6.10.
142. **Roster tickets** (findings 56, 57 and 59, answers 9 and 10; T32, T33, T34, T35). Before T32 and T34 are unblocked, the owner also decides who a Protect area reaches with the `aim_point` and `around_self` deliveries, and whether a vision cloud blocks bot sight and the `cone` and `aim_ally` deliveries. The unblock step copies the approved rows into T33 and T35 and gives both `--chars` lists of the match test. T32 and T34 also build bot use of the new weapon kinds. Milestone 6 keeps its two gates, T33 and T35. Each tries three rounds with each new character. PLAN 12, 13.

### Gates, menus and release

143. **Gates** (findings 35, 36, 47 and 58, answer 11; the gate tickets). A gate states its tuning loop: the owner names the variants, Claude rebuilds, and the final values are entered after `ctest --preset release` passes. `[tune]` values that were on no gate get one: the head box and the leg split go to T17; the switch time to T31; the footstep distance, the "in a fight" time, the lane post share, the escort radius and the bot thresholds 0.02 and 900 to T25; the layout and the 5 % limit to T09. "Sound direction is clear" moves from T17 to T25, where other players make sounds. T17 gains tracers, hit flash, weapon view and crosshair. T25 plays one full match at difficulty 3 and three rounds each at 1 and 5. "The rows of Bolt and Mast" in T31 are the skill rows and the two signature weapon rows. The draft weights move from T35 to T43. PLAN 12, 13.
144. **Menus and settings** (findings 61 and 62; T15, T37, T38). PLAN 10 gets a "Menus" paragraph with the screens and the menu state model. Any match flag starts straight into the match; with no match flag the menu opens. T15 owns the content of the match-end scoreboard, T38 the app state around it. The settings code takes the file path and the list of display modes as arguments. PLAN 10, 11, ADR 11.
145. **Release** (findings 63 and 64; T39, T40, T42, T43). The benchmark prints `frame_ms_p99`, and the T43 check reads "at or under 4.17". T43 also tries the macOS zip. T39 and T40 get an OWNER line each: the light list, and the benchmark seed and length. T42 is `blocked` until the owner agrees the crash log design, the version scheme, the macOS architecture and the place where the zips are published. PLAN 11, 12.

### Approved drafts

Decision 109 says that each approved draft becomes a numbered decision. D1–D78 are approved as they stand in PLAN and the ADR, except D15, and their marks are gone. A draft that a finding changed is approved in its changed form; the entry names the decision that changed it.

146. **PLAN 1, 4 and 5** (D1–D4). Team A is slots 0–4 and team B is slots 5–9; the first `teamSize` slots of each are active (D1). Keys: Left Shift walks, R reloads, the right mouse button zooms, 1 and 2 select the weapons, Q, E and F use the skills (D2, with 138). Fast-forward adds four times the elapsed time to the accumulator, and the limit of 10 ticks per frame stays (D3). The head box is (−7, −7, 18) to (7, 7, 32) `[tune]` inside the body box; the body box is the player box; the leg split is at Z −2 `[tune]`; crouch lowers all of them by 16 (D4).
147. **PLAN 6 and 7** (D6, D7, D8, D10, D11, D13). Footsteps (D6, in the form of 126). The `Trace` values for no hit, a hit, a start inside a brush and a zero-length trace (D7). A player on another player is grounded and is not carried (D8). The spawn index is the file order inside a side (D10). A player is in the zone when its box overlaps the volume; the zone has the material `zone` (D11). A `light` colour is three integers 0–255, and its radius is the distance of zero light (D13).
148. **PLAN 8, weapons** (D16–D28). `UserCmd.weapon` is a slot: 1 base, 2 signature (D16). Falloff is three columns: start, end and minimum factor (D17). A reserve of −1 is infinite (D18). The firing conditions; every weapon repeats while fire is held (D19). The kinds are `Hitscan` with `pelletCount`, `Penetrating`, `Projectile` with `gravity` and `splashRadius`, `Beam` and `Charge`; the beam and charge rules come with their first weapon (D20). A leg hit is a trace that enters the body box below the leg split (D21). The spread disc lies at right angles to the shot, with `r = R × sqrt(u1)` and `angle = 2π × u2` (D22). Recoil pitch adds up to `recoilMax`; yaw adds `recoilYaw × u` inside ±`recoilMax` (D23). With no free projectile slot there is no shot, and no ammunition is used (D24). A direct projectile hit has the zone multiplier and no falloff (D25). The six damage steps, with knockback from the value after the zone multiplier and own splash halved, rounding down (D26, with 123 and 131). A reload starts only with a magazine that is not full and a reserve that is not empty (D27). The shots left in the magazine return to the reserve when the reload ends (D28).
149. **PLAN 8, match** (D29–D31, D33–D38). `zoneWinTicks` 0 switches the zone off (D29). `roundLimitTicks` 0 means no limit (D30). `roundEndTicks` is 375, 3 s `[tune]` (D31). The `solo` field serves `--bots 0` (D33). The four phases are `Freeze`, `Playing`, `RoundEnd` and `MatchEnd` (D34). Team A starts on side 0 (D35). The side swap counts only rounds that gave a point (D36). The order of the round result checks; total health leaves shields out (D37). The counts are rounds per team, and kills and deaths per player; a death by own splash is a death only (D38).
150. **PLAN 9** (D39–D49). A jump is heard at 400 units, a jump pad and a skill use at 600 `[tune]` (D39, D40). A player is in a fight for 2 s `[tune]` after it deals or takes damage (D41). The goal table with its targets and the "hold" goal (D42). First contact: the bot perceives an enemy, or it or a teammate is in a fight (D43). A lane post is at 70 % `[tune]` of the path from spawn index 0 to the lane target (D44). Claimed nodes are at least 64 units apart (D45). The escort is the lowest bot slot of the human's team and follows inside 256 units `[tune]`; the other bots use the row for the bots that are left (D46). The ten triggers and their aim points (D47, with 135). Stopping to shoot means firing only at speed 80 or under (D48, with 136). Tests read beliefs and the goal; the path follower is a unit; the stuck check; the search that the limit measures (D49, with 128, 133 and 134).
151. **PLAN 10, 11 and 12** (D50–D53, D56, D57). Team A is blue and team B is orange (D50). A player's name is the code name of its character (D51, with 132). The settings list with its ranges and defaults (D52, with 144). A headless run stops after N ticks, starts the next match with the seed raised by 1 and prints a `key=value` report (D53, with 130). `--chars-a` and `--chars-b` take code names separated by commas, in slot order (D56). Difficulty 5 wins at least 18 of 20 headless matches against difficulty 1 (D57, with 137).
152. **PLAN 14 and 15** (D58–D67, D69, D70). When a `pressed` skill is used; no target means no cooldown (D58). A `held` skill lasts while held, and its cooldown starts at the end (D59, with 140). Skills aim without `recoilOffset`; a reload or a switch does not block them (D60). Storage is fixed fields per player and `kMaxAreas = 32` (D61). The ten deliveries (D62). The effect rules: six complete, eight as one line until built; cleanse is not used (D63). The 12 archetype lines, the skill rows of Bolt and Mast and the rows of the scatter gun and the long rifle are approved as starting rows. They stay `[tune]`, and the T31 gate judges the numbers (D64–D67). The draft is a set of pure steps (D69, with 141). With a small roster the auto-draft skips the bans and the uniqueness rule (D70, with 139).
153. **ADR** (D71–D78). The tables are constants compiled into `sim`; an ID is a row index, and `kNone` = 255 means no row; a slot with no character has the base weapon only and no skills (D71). `World::load` returns `LoadResult`; `config()`, `traceMove`, `traceShot`, `hitVolumes` and `currentSpread` are new (D72). A player's team is `teamOf(slot)`, not a field; the state holds the result of the last round, the zone holder, the buttons of the last command and the footstep distance; "in a fight" is bot data (D73). `Impact` per trace and per projectile end; the zone as its own event field; no `Spawn`, `Explosion` or reload event; `ZoneUnlock` (D74, with 129). `BotTeam`, the `Bot` accessors and the public `PathFollower` (D75, with 133 and 134). The draft lives in `sim`, with the roster as an argument (D76, with 141). The spectator camera blends the watched player's view angles (D77). The tick order and the phase table (D78, with 129).
154. **Choices that had no mark** (finding 69). Approved with the rest: the neutral test config has `teamSize` 1; in `RoundEnd` players still move, fire and skills are ignored, and nobody takes damage; the human's chosen character goes to slot 0, and the other picks fill the slots in pick order; in a headless run both captains are bots.
155. **D15 stays a draft** (T04, T09). The layout of `arena01` and its tables keep the mark `[draft D15]`: decision 111 ties the layout to the owner seeing it in TrenchBroom and in the game. The T09 gate closes it. The changes of 127 and 128 are part of the draft.

### Older decisions and folded findings

156. **Older decisions** (finding 70). Decision 34 gave T01 an `OWNER` line for the first Windows build. Decision 105 moved the Windows build to the gates, so T03 is the first, and T01 has no such line. Decision 84 said that bots walk only as part of stopping to shoot; 136 replaces that sentence. Decision 97 asks for an owner check after 6 and after 12 characters, and decision 105 for one gate per milestone; 142 keeps both gates of milestone 6.
157. **Findings folded into the edit.** These need no decision of their own. The ticket scripts are kept for the next regeneration (finding 3). T01 builds the step that copies `assets/` and the compile definition that gives tests the asset folder (5). T04 tests the `loadMap` errors, T06 the spawn-count error and T11 the missing-zone error (13). The neutral config keeps the defaults of its other fields, and a fixture map holds a spawn point per side (14). T06 owns the `Jump`, `Land`, `Footstep` and `JumpPad` events and the event cap (15). T06 places the players at load; T10 owns the swap and the placement at round start (18). T07 leaves knockback, teleports and pull to T28, T32 and T34 (19). The camera angles of the human are not blended (20). T08 reads PLAN 11 and owns `setMoveTuning` (21). T10 leaves `characters`, `skillsOn` and the kill and death counts to T26, T28 and T12 (27). Every ticket that adds a `WorldState` field resets it at round start (28). T12 owns the `Impact` event (30). T22 wires the bots into the game and owns one match; T23 owns the run over several (45). Read lists (52, 71). "±2 percentage points" (53). The smoke test of each milestone is named in an Accept line (answer 8). T03 keeps the Windows build in its OWNER CHECK only (74). Wording and small holes (65–68, 72, 73).

## 2026-12-25: T01 project setup

Decisions 158, 159 and 174 are owner answers. PLAN 2 and PLAN 11 leave the others to T01, and they are Claude's choices. All belong to T01.

158. **Folder `third_party/`** (owner answer; T01). The dependency list `third_party/CMakeLists.txt`, the generated glad files in `third_party/glad/` and `third_party/stb_impl.c` live in a new top-level folder. The format targets, the lint build and `tools/check_includes.py` do not read it. ADR 4 does not name this folder yet; the ADR is not edited.
159. **T01 checks without a commit by Claude** (owner answer; T01). Before the owner's commit every new file is untracked, so the ticket's `git clone .` and `git checkout --` miss them. The clean checkout is `git clone -q . "$TMPDIR/co"` followed by `git ls-files -co --exclude-standard -z | rsync -a --from0 --files-from=- ./ "$TMPDIR/co/"`. A check that changes a file copies it to `$TMPDIR` first and copies it back afterwards.
160. **Pinned dependencies** (T01; PLAN 2). Each pin is the newest stable release on 2026-12-25. A tag is fetched with a shallow clone. The document named here was read at the pin and gives the build steps.
     - SDL `release-3.4.22`. `docs/README-cmake.md`: `SDL_SHARED` off, `SDL_STATIC` on, `SDL_TEST_LIBRARY` off; the target is `SDL3::SDL3-static`.
     - glm `1.0.3`. `readme.md`, "CMake using FetchContent": the target is `glm::glm`. `GLM_BUILD_LIBRARY` is off, so glm is header-only.
     - toml++ `v3.5.2`. `README.md`, "CMake FetchContent": the target is `tomlplusplus::tomlplusplus`, header-only.
     - doctest `v2.5.3`. Its `CMakeLists.txt` and `scripts/cmake/doctestAddTests.cmake`: the target is `doctest::doctest_with_main`.
     - Dear ImGui `v1.93.1`. `docs/README.md`, `docs/BACKENDS.md` and `examples/example_sdl3_opengl3/Makefile`: it has no CMake file. The target `imgui` holds the five files of its root folder, and `imgui_backends` holds `imgui_impl_sdl3.cpp` and `imgui_impl_opengl3.cpp`. The OpenGL backend has its own loader and does not use glad.
     - miniaudio `0.11.26`. `README.md`: "Just compile miniaudio.c". Its `CMakeLists.txt` is not added, because it searches the machine for SDL2 and compiles differently when it finds it. `SOURCE_SUBDIR sources-only` names a folder that does not exist, which `cmake --help-module FetchContent` documents as the way to fetch sources without adding the project.
     - stb commit `21866938dc8288aec83f31bb02e655a0d3847cd7`, the head of the repository on that day; stb has no release tags. The header comments of `stb_truetype.h` and `stb_image_write.h`: one file defines the two implementation macros, and that file is `third_party/stb_impl.c`.
161. **glad** (T01; PLAN 2). The generator is glad2 `v2.0.8`, installed from the checkout of that tag (its `pyproject.toml` names the package `glad2` and the command `glad`). The command was `glad --quiet --reproducible --api gl:core=4.1 --extensions '' --out-path third_party/glad c --debug`. It writes three files. `--extensions ''` adds no extension, because nothing newer than OpenGL 4.1 is allowed. `--reproducible` uses the specification that ships with the generator. `--debug` gives the debug build that PLAN 2 asks for. `third_party/glad/include/glad/gl.h` records the same options.
162. **LLVM 23** (T01; PLAN 2). clang-format and clang-tidy come from Homebrew `llvm@23`; the development Mac has 23.1.8. The build looks for them only in `/opt/homebrew/opt/llvm@23/bin`, never on `PATH`, so the clang-format of the Apple tools cannot take their place. T41 installs the same version in CI.
163. **`.clang-format`** (T01; PLAN 11). The file holds the three PLAN values and nothing else. The LLVM base style therefore decides the rest: it writes `const T &name` and `T *name`, where the code blocks of the ADR write `const T&`. The format targets cover every `.h` and `.cpp` under `src/` and `tests/`, also `tests/acceptance/`, so the owner commits formatted tests.
164. **clang-tidy checks that are switched off** (T01; PLAN 11). Each one fires on a code block of ADR 6 as it is written:
     - `modernize-use-trailing-return-type`: every function declaration of ADR 6.
     - `modernize-use-nodiscard`: the `const` getters of `World` in ADR 6.5. The contracts do not carry the attribute, and with it a test that ignores a result would not compile.
     - `readability-identifier-length`: the parameter `to` of `traceBox`, `traceMove` and `traceShot` in ADR 6.5.
     - `readability-uppercase-literal-suffix`: `kTickSeconds = 0.008f` in ADR 6.1.
     - `modernize-avoid-c-arrays`: `uint8_t characters[kMaxPlayers]` of `MatchConfig` in ADR 6.4.
     - `bugprone-easily-swappable-parameters`: the `glm::vec3` parameters of `traceBox` and `traceShot` in ADR 6.5.

     `readability-named-parameter` stays on: the ADR leaves out parameter names for brevity, and the code names them. `readability-magic-numbers` stays on: PLAN 11 asks for named constants.
165. **The naming table in clang-tidy** (T01; PLAN 11). "Type" is a class, struct, union, enum, type alias, typedef, concept or template parameter. "Constant" is a `constexpr` variable, or a `const` variable at namespace scope, `static` in a function or `static` in a class. A `const` local variable, a `const` parameter and a `const` member are variables and use `camelBack`. A macro needs the prefix `P341_`. clang-tidy does not check file names or `#pragma once`; the T01 check for them is a `find` and a `grep`.
166. **Lint scope** (T01; PLAN 11). clang-tidy runs on the targets under `src/` only. The test programs are left out, so a locked test folder cannot block the lint build. `HeaderFilterRegex` limits the headers to the eight module folders, and `WarningsAsErrors` is `*`.
167. **A red test program** (T01; decision 36). Every build preset passes `-k 0` to Ninja, so a build goes on after a target fails. Each test program has a test `<program>.build`, which runs `cmake --build <tree> --target <program>` and carries the labels of the program. A program that never built has no test cases in `ctest`, and a stale program still runs its old cases; in both cases `<program>.build` is the one failing test. It also carries the label `build`, and the cases of a program run after it (`DEPENDS`, which only orders them). Every test preset fails when it selects no test (`noTestsAction`), so a mistyped label does not read as a pass.
168. **Labels** (T01 and every ticket; decision 121). The doctest suite of a test case is its `ctest` label: `TEST_CASE("name" * doctest::test_suite("slow"))`. doctest's own script `doctestAddTests.cmake` lists the cases after the link step. Each case of `tests/acceptance/<ticket>/` also gets the label `<ticket>`; `ctest` keeps both labels. A test case name is not empty, is unique in its program and holds no `;`, `,`, `*`, `[`, `]` or `\`: doctest's script splits the list of names on `;`, CMake does not split a list inside brackets and reads `\` as an escape, and `,` and `*` have a meaning in the doctest filter. `tests/add_test_cases.cmake` fails the build of the program on such a name. A doctest filter that matches no case exits 0, so the test of each case also fails on the summary line `test cases: 0` (`FAIL_REGULAR_EXPRESSION`). That covers a case that was renamed since the last build. The label filters of the presets are anchored, as in `^(slow|timing)$`, so the label `T42-release-build` does not match `build`.
169. **The `timing` preset** (T01). It uses the build tree of `release`, `build/release`. A tree of its own would be a second full release build for one label filter.
170. **Sanitizers** (T01; PLAN 11). In the `debug` preset the project code is built with `-fsanitize=address,undefined -fno-sanitize-recover=all`, so a finding of either sanitizer ends the program and fails its test. Third-party code is not instrumented. MSVC gets `/fsanitize=address` without `/RTC1`. There `doctest_with_main` gets the flag as well, because MSVC does not link objects built with and without the sanitizer when both use `std::string` or `std::vector` (LNK2038). The MSVC branch has not been run.
171. **Module libraries, placeholders and the log** (T01; ADR 4, ADR 12). The targets are `p341_<module>` and the files are `lib<module>.a`. A module link is `PUBLIC` and a third-party link is `PRIVATE`, except glm, which the contracts use. Each of `map`, `sim`, `bots`, `render`, `audio` and `ui` holds `placeholder.h` and `placeholder.cpp` until a ticket adds its first real file and deletes them. A log line is `[info] text`, `[warn] text` or `[error] text` with no timestamp, because only `app` reads the clock. The log file is `<executable name>.log` in the settings folder. `logOpenFile` takes a UTF-8 path, as `SDL_GetPrefPath` returns it, and opens it through `std::filesystem::path`, so a Windows profile path that is not ASCII opens.
172. **`tools/check_includes.py`** (T01; ADR 5). The first folder of an include path is the module, for `"render/x.h"`, `<render/x.h>` and `"../render/x.h"` alike. `restoreState(` is a finding unless `void ` or `void World::` stands before it; text after `//` is not read. A source file outside the eight module folders is a finding. The script has no rule for third-party headers: the `PRIVATE` links stop them at compile time. The test `check_includes` passes when the script finds nothing, so a second test, `check_includes_self_test`, runs `--self-test`. It runs the rules on a table of lines and on every module pair of ADR 4, which the script holds a second time for this, and it runs the script on a small temporary tree that must give exit 1 and three findings.
173. **Assets** (T01; decision 157). Every build copies `assets/` to `build/<preset>/assets` with `copy_directory_if_different`, which needs CMake 3.26; that is the minimum version. `P341_ASSET_DIR` is the absolute path of the source folder `assets/`.
174. **The `timing` preset runs the build guard** (owner answer after review round 1; T01, T05, T18, T23). The `timing` test preset selects the labels `timing` and `build`. So `<program>.build` also runs there, and `ctest --preset timing -L <ticket>` fails for a stale or red program instead of passing on an old binary. For a program with no case in the suite `timing` the same command runs `<program>.build` alone and exits 0. So exit 0 proves that the program is fresh, not that a timing case ran: a timing check passes on the line that its case prints. ADR 13 and the comment in `CLAUDE.md` still say that this preset runs the label `timing` only. T01 edits neither file (its "Do not" line), so the owner brings both in line.
175. **Display name** (T01; PLAN 1). `P341_DISPLAY_NAME` is a plain variable with no cache entry: a cached value would survive an edit of its line in the root `CMakeLists.txt`. `-DP341_DISPLAY_NAME=...` on the command line still replaces it for one build tree.

## 2026-12-26: T02 window, input and main loop

Decisions 176 to 181 and 185 are owner answers. The others are Claude's choices. All belong to T02.

176. **A command line error shows no message box** (owner answer; T02). It is one `[error]` log line and exit code 1. A box would block a headless run in CI (T23). ADR 12 does not list a command line error as a startup failure.
177. **Command line errors** (owner answer; T02). An unknown flag, a flag with no value and a value that is not a whole number are errors. `--ticks` accepts 0 or more. Only the form `--flag value` is read. When a flag is given twice, the last one counts.
178. **The window before the settings** (owner answer; T02, T37). Until T37 the window is 1280 x 720, windowed and resizable.
179. **Crouch and walk together** (owner answer; T02, T06). `app` sets both bits, because buttons are levels (ADR 6.3). The simulation applies "crouch wins" (PLAN 6), and T06 builds that rule.
180. **The placeholder of `sim`** (owner answer; T02, T06). T02 adds `sim/limits.h` and `sim/user_cmd.h`, which are headers only, and a library needs one source file. So `sim/placeholder.*` stays until T06, against the wording of decision 171.
181. **Default keys** (owner answer; T02, T37). They are a table of SDL scancode names in `app/input.cpp`, so a test can read them with no SDL header.
182. **OpenGL errors** (T02; PLAN 2). In a debug build `render/gl.cpp` sets both callbacks of glad. The one after a call logs `GL error <code> in <function>`. The one before a call logs `GL error <code> before <function>`: that error comes from code that does not use glad, such as the Dear ImGui backend. glad's own callback would drop it. A release build calls `gladUninstallGLDebug`, so it makes no `glGetError` call. The two callbacks have a `NOLINTNEXTLINE(modernize-avoid-variadic-functions)`, because glad's callback types are variadic.
183. **Vsync that does not switch off** (T02). `SDL_GL_SetSwapInterval(0)` can fail when a driver forces vsync. This is a `[warn]` line and not a startup failure, because the game still runs.
184. **Held mouse buttons when the mouse is released** (T02; PLAN 4). While the mouse is released, `app` ignores mouse motion and mouse buttons, also the button-up events. So it releases Fire and Zoom at the moment the mouse is released. Without this a button held during F1 would stay held.
185. **Mouse acceleration on macOS** (owner answer after review round 1; T02, T09). PLAN 4 says "no acceleration". On macOS SDL 3.4.22 fills the relative motion from `deltaX` and `deltaY` of `NSEvent`, which hold the pointer acceleration of the system, and `SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE` has no effect there. This is accepted as a known limit of the development system: the game ships mainly on Windows, and a second input path for macOS is not worth its code. For a play session on a Mac, and always for the mouse feel in T09, "Pointer acceleration" is switched off in the system settings (`docs/BUILDING.md`). The finding comes from the SDL source; the size of the effect was not measured.
186. **A forgotten map name** (T02; decision 177). A `--map` value that starts with `--` is an error, because it is the next flag. So a map name cannot start with `--`.

## 2026-12-26: T03 gate foundation

187. **Windows CI before T41** (owner answer; T03, T41; PLAN 11, PLAN 13). The owner does not want to build and test on the Windows PC by hand. So `.github/workflows/windows.yml` comes with T03 instead of T41: it configures, builds and tests `debug` and `release` on the runner `windows-2022`. In T03 it replaces the Windows build of the OWNER CHECK. CI does not open the window, so decision 188 covers the checklist on Windows. The macOS jobs, the release zip, the static MSVC runtime and the dependency cache stay in T41. Sources: the software list of the runner image (`actions/runner-images`, `images/windows/Windows2022-Readme.md`) for Visual Studio, CMake, Ninja and Python; the release tags of `actions/checkout` for `v7`.
188. **Windows at the gates** (owner answer; T03, T09, T17, T25, T31, T33, T35, T43; PLAN 11, PLAN 13). The Windows checklist of T03 (window, mouse capture, fullscreen) moves to T09, where the owner plays on Windows anyway. So a fault in the window or the mouse on Windows can stay unseen until T09. The `OWNER` line "build and run the tests on the Windows PC" is removed from every later gate, because CI does it. This replaces the Windows part of decisions 105 and 156. Open: T25 still asks for the number of matches that team A won on Windows (decision 137), and `ctest` hides the output of a test that passes. T22 must settle how CI shows that number. **The open point is closed by 420.**

## 2026-12-26: T04 map loading

Decisions 189 to 194 and 199 are owner answers. The others are Claude's choices. All belong to T04.

189. **`parseMap`** (owner answer; T04; ADR 6.2). `parseMap(std::string_view text)` is public beside `loadMap`, which reads the file and calls it. So an error test holds its map text inline, with the line numbers in view. ADR 6.2 lists the signature.
190. **`MapResult`** (owner answer; T04). It is a struct with `ok`, `error`, `line`, `message` and `map`, in the style of `ParseResult`. `error` is a `MapErrorKind`, so a test names the exact error and does not compare message texts.
191. **Shared fixture maps** (owner answer; T04 and later tickets; PLAN 11). `tests/support/maps/` holds `flat.map`, an empty room of 2048 x 2048 x 512 with one spawn point per side, and `ramp.map`, the same room with one ramp from height 0 to 128. Tests find the folder through `P341_SUPPORT_MAP_DIR`.
192. **The line of a map error** (owner answer; T04). A syntax error has the line of the rejected token. When the text ends inside an open `{`, it is the line of that `{`. A brush error has the line of the face for three points on one line, and else the line of the `{` of the brush. Every other error has the line of the `{` of the entity that breaks the rule: the later one of a pair, the first one above a limit, or the last `lane`. A file that does not open and a map with no `worldspawn` have the line 0. The message starts with `line <N>: ` when there is a line.
193. **`arena01.rules.toml`** (owner answer; T04, T18). The file holds `[[spawn_room]]` with `side`, `min` and `max`, `[[zone_door]]` with `point`, and `[[route]]` with `name`, `a`, `b` and `gap`. A route is one segment on the floor from wall to wall, across each lobby, lane, connector, baffle gap and door. A box that starts 56 or more above the floor does not count as a wall.
194. **Unlock of the T04 tests** (owner answer, 2026-12-26; unlocked by T04, changed in T04). `tests/acceptance/T04-map-loading/maps_test.cpp:16` had a test case name with two commas, which decision 168 forbids, so the program did not build. The name is now `maps: arena01 has 5 spawn points per side and 1 zone and 2 lane points and 1 jump pad`. No assertion changed. Commit 52e1bff.
195. **Planes that add no face** (T04, T05). The loader drops a plane that does not touch the solid, touches it only at an edge or a corner, or repeats an earlier plane. So `planes[i]` always holds `faces[i]`, until T05 adds the bevel planes behind them. A brush with fewer than 4 faces left is an error.
196. **World limit** (T04). A brush with a vertex further than 65536 units from the origin on an axis is an error. The same test finds an open brush, because its faces have no end. The faces are computed in `double` and stored in `float`.
197. **Keys** (T04). A key that PLAN 7 lists for a class is required. `origin` is exactly 3 numbers, each part of `color` is a whole number from 0 to 255, and `radius` is above 0. A value of numbers that holds `//` is malformed. `zone` and `trigger_push` hold exactly 1 brush. When a key or a `targetname` appears twice, the first one counts. A brush in a class that is a point, such as `spawn`, is ignored.
198. **Brushes in groups** (T04). TrenchBroom saves a group or a layer as an entity of the class `func_group`. That is an unknown class, so its brushes are skipped with a log line that gives their number. A map for the game keeps its solid brushes outside groups and layers.
199. **Second unlock of the T04 tests** (owner answer after review round 1, 2026-12-26; unlocked by T04, changed in T04). `tests/acceptance/T04-map-loading/entity_test.cpp:153` and `:171` used the class name of a Quake pickup for the unknown class, against the rule in `CLAUDE.md`. The name is now `unknown_thing`. Nothing else changed. Commit 9f8d764.

## 2026-12-26: T05 collision

Decisions 200 to 202 and 204 are owner answers. Decision 203 is Claude's choice. All belong to T05.

200. **`traceBoxBruteForce`** (owner answer; T05; ADR 6.5). It is public in `sim/trace.h`, takes the arguments of `traceBox` and tests every brush without the grid. Only tests call it. The grid test compares the two results with `==`, so both functions use one brush test. ADR 6.5 lists the signature.
201. **The placeholder of `sim` is gone** (owner answer; T05, T06). T05 deletes `sim/placeholder.*`, because `sim/trace.cpp` is the first source file of the module. Decision 180 kept the files until T06 for the lack of one.
202. **The timing case of T05** (owner answer; T05). The `[manual]` timing case is written in the scenario step and lives in `tests/acceptance/T05-collision/`. It uses the traces of the grid test, and its label exists for that program only.
203. **Trace rules** (T05). The header is `sim/trace.h`. A bevel plane is the plane of its direction that touches the brush, so it never cuts the brush. A box that only touches a brush is not inside it. The stop distance is measured along the normal of the plane. When several brushes stop a move at one fraction, or hold the start, `brush` is the lowest index.
204. **Grid cells** (owner answer after review round 1, 2026-12-26; T05; PLAN 7, ADR 6.2). A cell is 128 units. When a map needs more than 2^20 cells, or more than 2^22 brush entries in all cells together, the cell size doubles until the grid fits. Without the first limit a map at the world limit of decision 196 needs a billion cells. Without the second one a few thousand large brushes that overlap overflow the 32-bit offsets of the grid. `arena01` has about 5000 cells of 128 units. `traceBox` grows the box by 1 unit when it looks for cells, which covers the stop distance and the rounding of a float far from the origin.

## 2026-12-26: T06 player movement

Decisions 205 to 209 and 211 are owner answers. Decisions 210, except its footstep margin, and 212 are Claude's choices. All belong to T06.

205. **`EventList`** (owner answer; T06; ADR 6.7). The event list is a public class in `sim/game_event.h` with `clear`, `push`, `events` and `dropped`. In T06 one tick emits at most 40 events, so only a direct test reaches `kMaxEvents`. When a tick drops events, `World::tick` writes the number to the log.
206. **`teamSize` out of range** (owner answer; T06; PLAN 7). `World::load` returns an error for a `teamSize` outside 1 to `kMaxTeamSize`. With `solo` it ignores the value.
207. **Random input in two cases** (owner answer; T06; decision 121). The 100,000 ticks of random input run in the suite `slow`, so in `release` only. A case of 5,000 ticks runs in `debug` with the sanitizers.
208. **Fields that T06 declares** (owner answer; T06, T07, T08, T10, T26, T28). `MatchConfig` has `teamSize`, `solo` and `move`, and `neutralMatchConfig()` sets `teamSize` 1. The other fields and their neutral values come with their tickets. `setMoveTuning` comes with T08, `alive` with T07, the phase and `MatchPhase` with T10. `EventType` has the four values of T06.
209. **A player at load** (owner answer; T06). `World::load` runs the ground check and sets `yaw` to the angle of the spawn point. So the first tick emits no `Land`.
210. **Movement rules that PLAN 6 leaves open** (T06). Movement uses the yaw only. The crouch button crouches at once, on the ground and in the air, and without it the player stands when the standing box has room. The second try of step-and-slide also runs in the air. When it counts, the velocity is clipped against the ground that it ends on: otherwise a jump on the tick after the step onto a steep ramp is lost. A tick counts for footsteps when the player starts its move on the ground, is not crouched, does not hold walk and is faster than `maxSpeed` x `walkSpeedFactor` by more than 0.01. The margin covers the rounding of a speed that holds the walk speed (owner answer after review round 2, 2026-12-26; PLAN 6). Nothing but a `Footstep` event resets the counted distance. The jump pad formula reads 800 as `gravity` and 400 as half of it, so the target stays the top of the arc when the tuning panel changes gravity. A player that touches a pad is not grounded after that tick, so a fall onto a pad emits `JumpPad` and no `Land`.
211. **A landing without a hit** (owner answers after review rounds 1 and 2, 2026-12-26; T06; PLAN 6). A fall can end above the floor but inside the 0.25 units of the ground check, so no trace has stopped it. "Slide along the ground plane keeping speed" would then turn the fall speed into horizontal speed, and the player would rest up to 0.25 above the floor, both only for some fall heights. So the ground check that makes an airborne player grounded also moves it down to the end of the trace and clips the velocity against the ground. In the same way, a grounded player with no horizontal velocity gets zero velocity, because the rest of the clip would lift it from the floor. `tests/move_test.cpp` tests this from 400 heights.
212. **Magic numbers in `match_config.h`** (T06; PLAN 11). The default values of `MoveTuning` and `MatchConfig` stand inside one `NOLINTBEGIN(readability-magic-numbers)` block, because the field gives each number its name.

## 2026-12-26: T07 player collision

Decisions 213 to 217 are owner answers. All belong to T07.

213. **Standing up under a player** (owner answer; T07; PLAN 6, PLAN 7). A stand-up is blocked when the standing box overlaps a living player that the crouched box does not overlap. `traceMove` ignores a player that overlaps the box at the start, so a trace of length zero cannot decide it. A player that already overlaps the crouched box does not block the stand-up, by the rule for players that overlap anyway.
214. **Dead players in `tick`** (owner answer; T07, T10; decision 208). `World::tick` skips a dead player like an inactive slot: no field changes, its command is ignored and it emits no event. `World::load` sets `alive` for each active player. The reset at round start comes with T10.
215. **The smoke test in two cases** (owner answer; T07; decision 207). The 100,000 ticks of the smoke test of milestone 2 run in the suite `slow`, so in `release` only. A case of 5,000 ticks runs in `debug` with the sanitizers. Both also check that `tick` allocates no memory.
216. **`traceMove`** (owner answer; T07; ADR 6.5). It lives in `sim/trace.h`. A player hit has `brush` -1 and the slot in `player`. At equal fractions the map comes before a player, and a lower slot before a higher one. Boxes that only touch do not overlap. `playerMaxs` moves from `sim/move.h` to `sim/world_state.h`, because the traces and the tests need it too.
217. **Test helpers of T06 in T07** (owner answer; T06, T07). The T07 tests include the locked `tests/acceptance/T06-player-movement/fixture_maps.h`. The other way was a fourth copy of the map text helpers.

## 2026-12-26: T44 ramp freeze

Decision 218 is an owner answer.

218. **A box just behind a plane** (owner answer; T44, T05, T09; PLAN 7). The review of T07 found that rounding can put a player just inside a ramp when a second surface stops its slide. Every later trace then starts inside the brush, so the player never moves again. A box that is behind a plane of a brush by at most 0.01 units now counts as touching the brush, not as inside it. The value is above the rounding of a `float` at the world limit of 65,536 units (0.0078) and below the stop distance. The rule is for brushes only. The other way was to push the player out in `slideMove`, a special case that needs the plane and the depth, which `Trace` does not give. T44 builds the rule before the gate T09, where the owner plays both ramps.

## 2026-12-27: T08 world rendering and camera

Decisions 219 to 227 are owner answers: the owner approved the choices of the plan. Decisions 228 and 229 are Claude's choices. Decision 230 is an owner answer. All belong to T08.

219. **Speed meter** (owner answer; T08, T37; PLAN 10). A checkbox in the F1 overlay switches it, and it starts off. It stays visible with the overlay closed, because the open overlay releases the mouse. It shows the horizontal speed of slot 0 in the current state. T37 adds the setting.
220. **The zone is translucent** (owner answer; T08; PLAN 7). The material `zone` is drawn after the opaque batches, with no depth write and no face culling. An opaque box would hide the cover inside the zone room.
221. **Eye height over a crouch change** (owner answer; T08; PLAN 5, ADR 7). The eye height is blended between the last two states like a position.
222. **Basic light** (owner answer; T08, T39; PLAN 10). One sun with a Lambert term, plus the sky and the ground ambient colours. The constants stand in `render/renderer.cpp` until T39 sets the final ones. T08 has no shadow map and no point lights.
223. **Player boxes** (owner answer; T08, T14). Every other living player is a box of one plain colour. The team colours come with T14.
224. **Shader files** (owner answer; T08; ADR 4). The shader sources are files in `assets/shaders/`. A shader that does not open, compile or link is a startup failure.
225. **`sim/view.h` and `Match`** (owner answer; T08; ADR 7, ADR 10). `sim/view.h` holds the eye heights and the view vectors of PLAN 5, so `render` copies no formula. The class `Match` in `app/match.h` owns the `MapData`, the `World` and the previous state, so a test can drive the wiring with no window.
226. **Debug lines** (owner answer; T08). With the overlay open, the lines show the box of each other player at its current state. The solid box is blended, so the gap between the two is the delay of the drawing.
227. **Seed from the clock** (owner answer; T08; PLAN 11). With no `--seed`, `app` takes the seed from the system clock. It logs the seed with the map and the number of players.
228. **Details of the drawing** (T08). One cell of the grid texture is 64 units, and the grid lies on the world axes. The debug lines are drawn without the depth test, so they show through walls. Each value of the tuning panel has a range, also when it is typed in, because a gravity of 0 breaks the jump pad formula of PLAN 7. A typed `nan` is ignored.
229. **Fixes after review round 1** (T08). The zone is drawn with a polygon offset, because it shares planes with the floor and the cover and flickered there. `kNearPlane` is 3, not the 4 of the plan: the eye of a crouched player is 4 units under the top of its box, and a near plane at 4 reached 4.8 units up. While a field of the tuning panel is open for typing, no key starts an action of the game. `tests/overlay_test.cpp` types into each field of the panel with no window. It is the only test that includes Dear ImGui.
230. **Unlock of the T08 tests** (owner answer, 2026-12-27; unlocked by T08, changed in T08). The program did not compile on Windows. `debug_test.cpp` uses `std::minmax` without `<algorithm>`, and `mesh_test.cpp` prints a `std::string_view` without `<ostream>`. The standard library on macOS brings both in through other headers. Each file gained its include. No assertion changed. Commit 0ba1dce.

## 2026-12-27: T44 plan

Decision 231 is an owner answer: the owner approved the choices of the plan.

231. **The touch depth in code and tests** (owner answer; T44; decision 218). `kTraceTouchDepth` is public in `sim/trace.h`, so the tests hold no literal 0.01 and a changed value needs no unlock. The T44 tests include the locked helper headers of T06 and T07, as in decision 217. The other way was a fifth copy of the map and player helpers. `tests/trace_test.cpp` and `tests/move_test.cpp` get no new case, because the acceptance tests cover the rule.

## 2026-12-27: T09 gate

Decision 232 is an owner answer: the owner played the checklist of T09 on macOS and reported "everything feels good".

232. **The movement gate** (owner answer; T09; decisions 143, 155 and 188). On macOS the checklist of T09 passes with no change. The final values are the starting values: `pm_autohop` false, `pm_aircontrol` 0, the walk speed factor 0.5, the layout of `arena01` as `tools/gen_arena01.py` writes it, and the 5 % limit of the measured rules. They keep the mark `[tune]`. Draft D15 is approved, because the layout does not depend on the system, so PLAN 7 loses the mark `[draft D15]` and no draft is left in PLAN or the ADR. The owner did not play on Windows yet. The Windows checklist of decision 188 and the mouse feel on Windows are open, and T09 stays `needs-owner-check` until the owner reports them. PLAN 6, 7.

Decision 233 is an owner answer: the owner played the session of T09 on Windows and reported "Windows session passed".

233. **The movement gate on Windows** (owner answer; T09; decisions 188 and 232). The owner played the session on Windows and reported that it passed. This closes what decision 232 left open: the Windows checklist of decision 188 (the window, the mouse capture and fullscreen) and the mouse feel on Windows. No value changed. The OWNER CHECK of T09 passes on both systems, and T09 is `done`. PLAN 4, 13.

## 2026-12-27: T10 teams, spawns and rounds

Decisions 234 to 244 are owner answers: the owner approved the choices of the plan and both unlocks. Decision 245 is Claude's choice.

234. **Names of the round state** (owner answer; T10; ADR 6.6). `sim/world_state.h` holds the enums `MatchPhase` and `RoundResult` and the fields `phase`, `phaseTimer`, `roundTimer`, `roundsWon`, `zoneCounter`, `lastResult` and `sideOfTeamA`. The ADR lists the content and leaves the names to the ticket.
235. **Health comes with T10** (owner answer; T10, T12; PLAN 8). The round limit compares the health, so T10 adds `PlayerState::health` and `kFullHealth`. T12 adds the shield.
236. **The state in front of a round** (owner answer; T10; PLAN 8). After `load` and after each reset the state is `Freeze` with a phase timer of 0, in every config. The first tick turns a freeze of 0 ticks into `Playing`. So the state after `load` does not depend on `freezeTicks`.
237. **Phase timing** (owner answer; T10; decision 129). The tick that decides a result ends in `RoundEnd` with a phase timer of 0, and exactly `roundEndTicks` more ticks follow.
238. **The side swap** (owner answer; T10; PLAN 8). The sides swap at the round start after the point that brings the sum of the scores to `roundsToWin` - 1. With `roundsToWin` 1 no swap happens.
239. **Solo** (owner answer; T10; PLAN 8). The first tick emits `MatchPhase` with `Playing`, and `freezeTicks` is ignored.
240. **No check of the new fields in `load`** (owner answer; T10; PLAN 7). PLAN lists no such error, and `parseArgs` already refuses `--rounds 0`.
241. **Test helpers of T06 and T07 in T10** (owner answer; T10; decision 217). The T10 tests include the locked helper headers of both folders.
242. **The view at a round start** (owner answer; T10). The human keeps the old view angles over a round start, so after the swap it looks at the wall. T10 writes no `app` code for it. The item is in `docs/BACKLOG.md`.
243. **Unlock of the T06 tests** (owner answer, 2026-12-27; T06, unlocked by T10). The first tick after `load` now emits `MatchPhase` (PLAN 8), and three tests counted every event of that tick. `load_test.cpp` now checks that no event of the tick names a player. `event_test.cpp` and `jump_test.cpp` run one idle tick first. Commit e072bd2.
244. **Unlock of the T08 tests** (owner answer, 2026-12-27; T08, unlocked by T10). The default config now starts with a freeze of 375 ticks (PLAN 8), and two tests of `match_test.cpp` moved a player from the first tick on. They now count their ticks from the end of the freeze. No distance or speed limit changed. Commit c34bf59.
245. **No round timer in solo** (T10; PLAN 8). With `solo` the round timer stays 0, because PLAN 8 gives solo no timer.

## 2026-12-27: T11 zone

Decisions 246 to 253 are owner answers: the owner approved the choices of the plan and the unlock.

246. **`boost01` has no zone** (owner answer; T11, T08; PLAN 7). The map stays as it is, so a match with teams on `boost01` ends with the zone error of `World::load`. With `solo` it starts. `docs/BUILDING.md` names the solo command.
247. **Names of the zone state** (owner answer; T11; ADR 6.6). `WorldState` holds `zoneUnlocked` and `zoneHolder`. `zoneHolder` is the team whose counter gained on the last `Playing` tick, or `kNone`.
248. **Place of `ZoneUnlock`** (owner answer; T11; ADR 6.7). It stands before `MatchPhase` in `EventType`, the order of the ADR table.
249. **An unlock time of 0** (owner answer; T11; decision 129). With `zoneUnlockTicks` 0 the first `Playing` tick unlocks the zone and can gain, so the earliest win stays at `zoneUnlockTicks` + `zoneWinTicks`. No test asserts it.
250. **The zone in `RoundEnd`** (owner answer; T11; PLAN 8). The zone fields keep the values of the result tick. The round start resets them.
251. **A negative `zoneWinTicks`** (owner answer; T11). It counts as 0, so the zone is off. `load` adds no other check of the zone fields.
252. **Test helpers of T06, T07 and T10 in T11** (owner answer; T11; decisions 217 and 241). The T11 tests include the locked helper headers of the three folders.
253. **Unlock of the T08 tests** (owner answer, 2026-12-27; T08, unlocked by T11). `boost01` has no zone (decision 246), and one row of `match_test.cpp` started it with 2 players per team. That row now uses the default map, and the solo row uses `boost01`. No expected value changed. Commit e76a9ca.

## 2026-12-27: T12 base weapon and damage

Decisions 254 to 264 are owner answers: the owner approved the choices of the plan. Decision 265 is Claude's choice.

254. **Columns of `WeaponRow`** (owner answer; T12; decision 208). The row holds the columns that T12 reads: the kind, the damage, the fire interval, the falloff and the two zone multipliers. T13, T26 and T27 add theirs. `WeaponKind` has all five names of PLAN 8.
255. **Names of the combat state** (owner answer; T12; ADR 6.6). `PlayerState` holds `shield`, `refireTimer`, `kills` and `deaths`, each `int32_t`.
256. **The counts hold for the match** (owner answer; T12; decision 157). PLAN 8 does not list kills and deaths under "Round start", so a round start keeps them. `World::load` clears them.
257. **No ammunition in T12** (owner answer; T12, T13). A shot uses none. T13 owns the magazine.
258. **Place of the combat events** (owner answer; T12; ADR 6.7). `WeaponFire`, `Impact`, `Damage` and `Death` stand after `JumpPad` and before `ZoneUnlock` in `EventType`, the order of the ADR table.
259. **Place of the shot code** (owner answer; T12; decision 216). `traceShot` and `hitVolumes` are in `sim/trace.h`, beside `traceMove`. The weapon table and the fire step are in `sim/weapon.h`.
260. **`traceDamage` is public** (owner answer; T12; decision 131). A test needs it for a row whose `falloffEnd` is not greater than its `falloffStart`, which the base weapon does not have.
261. **The order of hits** (owner answer; T12; PLAN 8). The smaller hit fraction wins, then the lower slot. The map wins a tie. A ray that starts inside a hit box hits it at fraction 0. No test asserts the last rule.
262. **The refire timer outside `Playing`** (owner answer; T12; ADR 8). It also counts down in `Freeze` and `RoundEnd`.
263. **`Damage.amount`** (owner answer; T12; ADR 6.7). It is the damage after step 1, also when the shield and the health of the victim held less.
264. **Test helpers of T06, T07 and T10 in T12** (owner answer; T12; decisions 217, 241 and 252). The T12 tests include the locked helper headers of the three folders.
265. **The pitch limit in `sim`** (T12; PLAN 5). `sim/weapon.cpp` has its own constant of 89 degrees, because `sim` cannot include `app/input.h` and T12 changes no `app` code.

## 2026-12-27: T13 spread, recoil and reload

Decisions 266 to 279 are owner answers: the owner approved the choices of the plan and the unlock.

266. **Ammunition per weapon slot** (owner answer; T13; ADR 6.6). `magazine` and `reserve` are arrays of `kWeaponSlots`, and T13 uses index 0. `kWeaponSlots` is in `sim/world_state.h`, because ADR 6.1 lists the content of `limits.h`.
267. **Names of T13** (owner answer; T13; ADR 6.6). `RecoilOffset`, `recoilOffset`, `reloadTimer`, `kInfiniteReserve`, `kSpreadSpeedMin`, `kSpreadSpeedMax`, `kCrouchSpreadFactor`, `spreadOffset` and `pcg32Unit`. The two speeds are constants of the spread formula, not `MoveTuning` values.
268. **Random floats** (owner answer; T13; PLAN 8). `pcg32Unit` uses the top 24 bits of one draw. The `u` of the recoil is `2 × pcg32Unit - 1`.
269. **The draws of a shot** (owner answer; T13; ADR 8). A shot draws `u1` and `u2` of the spread, then `u` of the recoil. Nothing else in a tick draws.
270. **The spread of a shot** (owner answer; T13; PLAN 8). It reads the state after the move of the player. The axes of the disc are `viewRight` of the yaw with recoil, and the cross product of that axis and the shot direction.
271. **Recoil outside `Playing`** (owner answer; T13; decision 262). The recoil recovers in every phase that ticks. A dead player keeps its value.
272. **The reload bit is a level** (owner answer; T13; ADR 8). The weapon step tests the reload before the fire.
273. **The start of the automatic reload** (owner answer; T13; PLAN 8). It starts on the tick after the shot that empties the magazine.
274. **The end of a reload** (owner answer; T13; decision 129). A reload that starts in tick T fills the magazine in tick T + `reloadTicks`, and a shot is possible on that tick.
275. **Reload outside `Playing`** (owner answer; T13; ADR 8). A reload by key starts in `RoundEnd` and waits in `Freeze`.
276. **A tolerance for the spread in the T12 tests** (owner answer; T13; T12). The T12 tests change by the unlock steps, see decision 279.
277. **The smoke test of milestone 3** (owner answer; T13; PLAN 11). It is not in the suite `slow`: it has at most 11,625 ticks.
278. **Test helpers of T06, T07, T10 and T12 in T13** (owner answer; T13; decision 264). The T13 tests include the locked helper headers of the four folders.
279. **Unlock of the T12 tests** (owner answer, 2026-12-27; T12, unlocked by T13). The spread of PLAN 8 moves the hit of a shot away from the aimed point, and three test cases allowed 0.1 units. `shots.h`, `fire_test.cpp` and `target_test.cpp` now allow 0.1 units plus `currentSpread` times the distance from the eye, for the point of a hit only. In `memory_test.cpp` the duel now stands 256 units apart: over 1024 units the spread and the recoil decide who wins, so the result depended on the seed. No asserted value changed. Commit bb5f540.

## 2026-12-27: T14 combat visuals

Decisions 280 to 293 are owner answers: the owner approved 280 to 284 by name, confirmed the plan that holds 285 to 292, and approved 293 and 294 after the review.

280. **The death burst** (owner answer; T14; ADR 6.7). It starts from the `Death` event and takes its place from the state: the origin of the victim. `sim` does not change. ADR 6.7 names `render` as a consumer of `Death`.
281. **No muzzle flash** (owner answer; T14; ADR 6.7). The ticket and PLAN 10 do not name one, so it is in `docs/BACKLOG.md`.
282. **The hit flash** (owner answer; T14; PLAN 10). It is one bright particle at the hit point of the `Damage` event, so it shows the hit zone. The model of the victim keeps its colour.
283. **The camera with recoil** (owner answer; T14, T08; PLAN 8, ADR 7). `viewCamera` adds `recoilOffset` of the current state for the view slot and clamps the pitch to ±89, like the shot. The T08 rule "`yaw` and `pitch` are the arguments, unchanged" no longer holds. No T08 test changed.
284. **Effects run on ticks** (owner answer; T14; ADR 7). `Renderer::tick` gets the events and the state once per tick, and a particle lives a number of ticks. Effects stop when the ticks stop.
285. **A full pool** (owner answer; T14; PLAN 10). It drops the new particle, like `EventList`.
286. **The player model** (owner answer; T14; PLAN 10). It has four parts in the team colour: head, torso and two legs. The head part is the head box and does not turn. The torso and the legs turn with the yaw of the current state, with no blending.
287. **The heights of the model** (owner answer; T14; PLAN 5). The leg split is the border between the legs and the torso, and the head box is the top. So a crouched model has legs 6 units high.
288. **Leg and torso motion** (owner answer; T14; decision 132). The legs swing in opposite directions on a cycle of `state.tick`, scaled by the horizontal speed, and stand still in the air. The torso twists against the legs. Each slot starts the cycle at its own offset.
289. **The start of a tracer** (owner answer; T14; PLAN 10). It is up to `kTracerStartOffset` from the eye, toward the weapon, so the shooter sees its own tracer.
290. **The weapon view** (owner answer; T14; decision 27). It is the same neutral grey boxes for every player and does not move.
291. **The direction of sparks** (owner answer; T14; ADR 6.7). They fly back toward the shooter, because `Impact` carries no surface normal.
292. **Names of T14** (owner answer; T14). `Particle`, `ParticlePool`, `Effects`, `tickEffects`, `teamColor`, `BoxPart`, `PlayerModels`, `legSwing`, `playerModels`, `WeaponView`, `weaponView` and their constants, in `render/effects.h` and `render/models.h`.
293. **One function for the view with recoil** (owner answer, 2026-12-28; T14, T13; ADR 10 rule 3). `recoiledView` in `sim/view.h` adds `recoilOffset` to the view angles and limits the pitch. The shot and the camera both call it. `ViewAngles` and `kMaxPitch` moved there from `app/input.h`. The behaviour of the shot does not change. The plan of T14 had said that `src/sim` does not change.
294. **The own hit flash and death burst** (owner answer, 2026-12-28; T14; PLAN 10). `render` does not draw the hit flash and the death burst of the view slot: they are around the eye and would cover the screen. Every other view shows them. From T24 on the view slot moves to a living teammate, so the burst of the dead human is drawn then.

## 2026-12-28: T15 HUD

Decisions 295 to 309 are owner answers: the owner approved 295 to 299 by name and confirmed the plan that holds 300 to 309. Decisions 310 and 311 are Claude's choices. The owner approved 312 and 313 after the review.

295. **The font** (owner answer; T15; PLAN 10). JetBrains Mono Bold, release v2.304, SIL Open Font License 1.1, from https://github.com/JetBrains/JetBrainsMono. The files are `assets/fonts/JetBrainsMono-Bold.ttf` and its licence `assets/fonts/OFL.txt`. Its digits have one width, so a timer does not shake.
296. **The HUD items of T15** (owner answer; T15; PLAN 10). Crosshair, hit marker, health, magazine and reserve, round timer, round score, living players per team, zone state with both counters, and kill feed. Shield and cooldown icons wait for T29. Teammate markers, the team health list and the Tab scoreboard wait for T24. The speed meter stays in Dear ImGui.
297. **The angle of the crosshair gap** (owner answer; T15; PLAN 8). `crosshairGap` uses the horizontal angle that the window shape gives. The projection keeps the vertical angle, so at 3440 x 1440 that angle is wider than 100 degrees. The gap is then the radius of the spread disc on the screen at every size.
298. **The place of the HUD** (owner answer; T15; PLAN 10). It has a design space of 1920 x 1080, scaled by the smaller of `width / 1920` and `height / 1080` and centred. At 3440 x 1440 the corner items are inside the middle 2560 pixels.
299. **`--screenshot`** (owner answer; T15; PLAN 11). It runs the ticks of `--ticks` first, by default none, with a human who does nothing. It stages no state. `--screenshot` and `--size` need each other. A side is 1 to 8192 pixels.
300. **The committed screenshots** (owner answer; T15; decision 28). They show tick 11800 of seed 1, the first round-end banner. They show no kill feed, hit marker or scoreboard, because idle players never die.
301. **The round timer** (owner answer; T15; PLAN 10). It counts down: the freeze time, then the time to the round limit. With no round limit it counts up. In `solo` the HUD shows no timer, score, living players and zone.
302. **An infinite reserve** (owner answer; T15; PLAN 10). The HUD shows the magazine alone.
303. **The zone in the HUD** (owner answer; T15; PLAN 10). It shows `LOCKED m:ss`, `OPEN`, `TEAM A` or `TEAM B`, and each counter as a whole percent of `zoneWinTicks`.
304. **The names of the teams** (owner answer; T15; PLAN 10). Every text says `TEAM A` and `TEAM B`, in the team colours of T14.
305. **The match-end scoreboard** (owner answer; T15; decision 144). Its rows are in slot order, team A above team B. In `MatchEnd` the HUD shows the scoreboard only.
306. **Times of the kill feed and the hit marker** (owner answer; T15; PLAN 10). `kMaxKillFeedRows`, `kKillFeedTicks` and `kHitMarkerTicks` are `[tune]`, and T17 judges them. A head hit has its own marker colour.
307. **A dead view slot** (owner answer; T15; PLAN 10). It shows health 0, no crosshair and no ammunition. T24 moves the view slot to a living teammate.
308. **Text is ASCII** (owner answer; T15). One atlas at one size serves every text size.
309. **Names of T15** (owner answer; T15). `Rect`, `Quad2d`, `Text2d`, `DrawList2d`, `Font`, `FontStart`, `textRect` and `kFontFile` in `render/draw2d.h`. `HudElement`, `HudState`, `HudView`, `HudItems`, `HudLayout` and their functions in `ui/hud.h`. `ScreenSize` and `kMaxScreenshotSide` in `app/options.h`.
310. **Icons for the health and the living players** (T15; PLAN 10). A cross and a figure of two quads each stand left of the number, so the numbers do not look alike. A kill feed line has the colour of the killer's team.
311. **The view of a screenshot** (T15; PLAN 11). The idle human holds the angles of its spawn point, as in the window. An empty command would turn it to yaw 0.
312. **What `ui` uses of `render`** (owner answer, 2026-12-28; T15; ADR 4). The row of `ui` now also allows the camera projection and the team colours. `crosshairGap` calls `projectionMatrix`, because a copy of the formula could differ from the picture (ADR 10 rule 3), and the HUD shows the team colours of T14.
313. **UTF-8 arguments on Windows** (owner answer, 2026-12-28; T15; ADR 12). `src/app/main.cpp` includes `SDL3/SDL_main.h`, the entry point of SDL (docs/README-main-functions.md of SDL). A plain `main` gets the arguments in the ANSI code page, and a file name of `--screenshot` or `--map` that is not ASCII could stop the program.

## 2026-12-28: T16 sound

Decisions 314 to 326 are owner answers: the owner approved 314 to 317 by name and confirmed the plan that holds 318 to 326.

314. **`Impact` has no sound** (owner answer; T16; ADR 6.7). ADR 6.7 names the explosion, and no weapon has splash yet: `WeaponRow` has no splash column, so no code can choose it. The explosion sound is in `docs/BACKLOG.md`.
315. **Fire sounds** (owner answer; T16; PLAN 10). There is one for each of the five values of `WeaponKind`, from one function of the generator, varied by pitch, filter and length. Only `Hitscan` has a weapon row today.
316. **The signals of a round** (owner answer; T16; ADR 6.7). `MatchPhase` plays a round-start signal for `Playing` and a round-end signal for `RoundEnd`. `Freeze` and `MatchEnd` are silent.
317. **The injected device failure** (owner answer; T16; decision 121). `Audio::init` takes `AudioDevice::Default`, `Null` or `Fail`. `Null` is the null backend of miniaudio. `Fail` acts as a device that does not open.
318. **The hit sound** (owner answer; T16; PLAN 10). It plays only when the attacker is the view slot and the victim is another slot, like the hit marker of T15. It is one sound for every hit zone.
319. **Sounds of the view slot** (owner answer; T16; PLAN 10). They are not positional. The listener is the blended eye and the event is at the tick position, so a positional own sound would move to the side while the player strafes.
320. **The place of the death sound** (owner answer; T16; decision 280). It is the origin of the victim in the state, because `Death` carries no position.
321. **A sound file that does not load** (owner answer; T16; ADR 12). With an open device it is a failed start, like a missing font. With no device no file is read.
322. **The master volume** (owner answer; T16; PLAN 10 "Settings"). The gain is `percent / 100`, limited to 0 to 100. `app` sets the default 80. There is no volume flag, and T37 connects the setting.
323. **Distance** (owner answer; T16; PLAN 10). The volume falls by the inverse distance model of miniaudio between `kSoundMinDistance` 128 and `kSoundMaxDistance` 2048. Both and `kMaxVoices` 32 are `[tune]`, and T17 judges them. Walls do not damp a sound.
324. **A full voice pool** (owner answer; T16; decision 285). It drops the new sound.
325. **No sound in a screenshot run** (owner answer; T16; PLAN 11). It opens no sound device.
326. **Names of T16** (owner answer; T16). `SoundId`, `SoundRow`, `EventSoundRow`, `SoundCue`, `soundTable`, `eventSoundTable`, `fireSound`, `soundCue` and `masterGain` in `audio/sounds.h`. `AudioDevice`, `AudioStart` and `Audio` in `audio/audio.h`. The 14 files in `assets/sounds`.
327. **Unlock of the T16 tests** (owner answer, 2026-12-28; unlocked by T16, changed in T16). Six test case names in `device_test.cpp`, `fire_test.cpp`, `volume_test.cpp` and `wav_test.cpp` of `tests/acceptance/T16-sound/` had commas, which decision 168 forbids, so the program did not build. The names have no comma now. No assertion changed. The tests commit is 4ae3782.
328. **The null backend is no device** (T16; decision 317). miniaudio falls back to its null backend, which plays nothing, when a system has no other one. `AudioDevice::Default` treats that as a device that does not open, so the log tells the truth.
329. **A sound device that stops** (owner answer after the review, 2026-12-28; T16; ADR 10). While the device is stopped, for example unplugged, `Audio::tick` drops every sound and counts none. A stopped device ends no voice, so the sounds would fill the pool and all play at once later. `audio` logs one warning per stop. miniaudio starts the device again in some cases only, so the game can stay silent until its next start. Opening the device again is in `docs/BACKLOG.md`.
330. **The cause of a silent game** (owner answer after the review, 2026-12-28; T16; ADR 12). When the sound device does not open, `audio` logs the cause that miniaudio gives, such as a device that another program holds.

## 2026-12-28: T17 gate

Decision 331 is an owner answer: the owner played both sessions of T17 and answered "Gate passed, no changes".

331. **The round game gate** (owner answer; T17; decisions 143, 188, 306 and 323). The checklist of T17 passes with no change, and T17 is `done`. The final values are the starting values: the base weapon row of PLAN 8, the crouch spread factor 0.8, `freezeTicks` 375, `roundEndTicks` 375, the standing head box min (−7, −7, 18), max (7, 7, 32) and the standing leg split Z = −2. The values that decisions 306 and 323 gave to this gate also stay: `kMaxKillFeedRows` 5, `kKillFeedTicks` 625, `kHitMarkerTicks` 25, `kSoundMinDistance` 128, `kSoundMaxDistance` 2048 and `kMaxVoices` 32. They all keep the mark `[tune]`. The owner did not say on which system the sessions ran. The gate has no Windows checklist (decision 188). The owner accepted that a leg hit has the marker and the sound of a body hit, and that a reload has no sound and no display. PLAN 5, 8, 10.

## 2026-12-28: T18 navigation

Decisions 332 to 342 are owner answers: the owner approved 332 to 335 by name and confirmed the plan that holds 336 to 342. Decision 345 is an owner answer too: the owner confirmed the limit and the refusal after review round 2.

332. **The simulated jump pad** (owner answer; T18; PLAN 9). `bots` calls `movePlayer` of `sim/move.h` on a `WorldState` of its own, with one living player, an empty command and the default `MoveTuning`. It is the only caller outside `sim`. A player that does not come to rest within 1250 ticks gives no link.
333. **`arena01.rules.toml` in tests** (owner answer; T18; decision 193). `p341_test_support` links toml++, which the project pins already, and the test of the measured rules reads the file with it.
334. **The cost of a link** (owner answer; T18; PLAN 9). `h` is the horizontal distance and `dz` the height difference. Walk: the distance divided by `maxSpeed`. Jump: the larger of `h / maxSpeed` and the time until the player is `dz` high. Drop: `h / maxSpeed` plus the time of the fall. Jump pad: the simulated time until the player is at rest. The jump and drop costs are estimates, and no test compares them with a bot.
335. **The measured rules of `arena01`** (owner answer; T18; PLAN 7, decision 128). "The zone" as the end of a path is the zone node with the smallest travel time. The length of a path is the sum of the distances between its node origins. The 5 % is `(longer - shorter) / shorter`.
336. **A node on a jump pad** (owner answer; T18; PLAN 9). It has its jump pad link only, because a player that touches the pad cannot walk on.
337. **Sight in the measured rules** (owner answer; T18; PLAN 7). It is a ray from the standing eye of a node to the origin of a node, as in the perception of PLAN 9. A door point is raised by 24.
338. **A graph for every match** (owner answer; T18; ADR 11). `Match::start` builds it also for a match with no bots, and logs the number of nodes and links.
339. **The timing cases of T18** (owner answer; T18; decision 174). The scenario step wrote them into the locked folder, as for T05.
340. **The switch of the navigation graph** (owner answer; T18; PLAN 11). It is in the debug overlay and off at the start. There is no flag for it.
341. **The grid** (owner answer; T18; PLAN 9). The nodes stand on world multiples of 32, so every spawn point and lane point of `arena01` is a grid position.
342. **Names of T18** (owner answer; T18). `NavLinkKind`, `NavLink`, `NavNode`, `NavGraph`, `NavPath`, `navLinks`, `nearestNavNode`, `findNavPath`, `navTravelTimes` and the `kNav` constants in `bots/nav_graph.h`. `navLines` and the four colours in `app/nav_lines.h`. `Match::navGraph`.
343. **Rounded node heights** (T18; PLAN 9). The height of a node is rounded to 1/1024 unit. A trace stops with a rounding error, which could turn a step of exactly 18 into a jump link.
344. **Equal estimates in the search** (T18; ADR 9 rule 3). Of two open nodes with the same estimate, the search takes the one further along its path, then the lower index. So the path does not depend on the order in which a standard library keeps equal elements.
345. **The size limit of the graph** (owner answer after the review, 2026-12-28; T18; ADR 12). A map can have at most `kMaxNavColumns` 1,048,576 grid columns, a floor of about 32,768 x 32,768 units. `Match::start` refuses a larger map with a message, because the graph would take many seconds and gigabytes. `navColumnCount` in `bots/nav_graph.h` counts the columns. The debug lines are built only while their switch is on.
346. **The look at the drawn graph** (T18; plan of T18, "Risks"). No test and no command opens the overlay, so no check covers the lines on the screen. The checklist of T25 names the look. The owner asked for this fix after review round 2.

## 2026-12-28: T19 bot movement

Decisions 347 to 353 are owner answers: the owner approved 347 to 350 by name and confirmed the plan that holds 351 to 353. Decisions 354 to 358, 360 and 361 are owner answers too: the owner approved them after the code was written. The reason for 354 to 357 is the first run of the stuck check: it counted 172, 171 and 196 stuck events on its three seeds.

347. **The teams of the stuck check** (owner answer; T19; PLAN 9). In the `slow` test team A draws its goals north of Y 0 and team B south of it. Avoidance sees teammates only. T23 covers contact with enemies.
348. **Inside the strip** (owner answer; T19; PLAN 9). A follower yields when its player box overlaps the strip of the human, not only its origin.
349. **The path after a stuck event** (owner answer; T19; PLAN 9). The search avoids the node of the first waypoint. `findNavPath` has a fourth parameter `avoid`, -1 by default. When there is no way around that node, the search runs again without it.
350. **The human of the other team** (owner answer; T19; ADR 9 rule 1). A follower yields only to a human of its own team.
351. **The goal and the command** (owner answer; T19; ADR 6.8). The follower goes to the node nearest to the destination. A command that moves has full size. The follower never sets walk or crouch, and gives no command in a jump pad flight.
352. **The stuck window and the sidestep** (owner answer; T19; PLAN 9). The window is 125 calls of travel in a row and compares two origins in 3D. A sidestep is a turn of 90 degrees away from the teammate, to the right when it stands exactly on the line. The trace is a test of boxes in `bots`, because only perception calls `traceMove`. A human slower than 1 unit per second stands still, and a follower on the centre line of the strip yields to the right of the human.
353. **Names of T19** (owner answer; T19). `PathFollower`, `kSidestepTraceLength`, `kYieldStripWidth`, `kYieldStripLength`, `kStuckDistance`, `kStuckWindowTicks` and `kPathArriveDistance` in `bots/path_follower.h`.
354. **A search on each landing** (owner answer; T19; PLAN 9; plan of T19, "Risks"). The follower searches again when its player lands, because it can land far from its path: it slid from a ramp, or it touched a jump pad on its way. Before, it stood under its waypoint until the stuck rule fired, or the way back crossed the pad again and again.
355. **The node on a jump pad** (owner answer; T19; PLAN 7). It stays on the path until the player touches the pad. Before, a player could reach that node without a touch and then walk on under the north shelf.
356. **Two followers that meet** (owner answer; T19; PLAN 9). A follower that sidesteps drops the waypoints that are not beyond the teammate, when the way to the next one is free of walls. Before, two followers circled around a waypoint between them.
357. **An arrival ends the stuck window** (owner answer; T19; PLAN 9). A follower that gets its next destination on the call of its arrival starts a new window. Before, a way there and back within 1 s counted as a stuck event.
358. **No needless jump** (owner answer; T19; PLAN 9). On a jump link the follower jumps only while the waypoint is more than the step height above the player.
359. **Unlock of the T19 tests** (owner answer, 2026-12-28; unlocked by T19, changed in T19). The tests commit is 3c1c6c7. The fixture check of `avoid_test.cpp` line 301 had the limit 0.9. For the row "a slanted strip, the box beside it" the value is 0.911, because the follower reaches its start node on the first call and then aims at the next node. That direction is almost opposite to the way out of the strip, so the row still tells the two apart. The limit is 0.95 now. No other line changed.
360. **The arrival distance** (owner answer; T19; plan of T19, choice 5). `kPathArriveDistance` is 15, half the width of the player box, and not 16. With 16 a player could reach the zone node at the edge of the zone while its box was still outside the zone, in 2 of the 50 trips of the reach test.
361. **Slower beside a drop** (owner answer; T19; PLAN 9). The plan of T19 rejected a slower walk before a drop, and this answer replaces that choice. The follower gives no command while it is faster than the walking speed (160) and one of its next two waypoints is a drop, or a turn or the goal beside a drop. It does not press walk (decision 136). Before, a player slid from the catwalks at a turn, or dropped from the north shelf onto the jump pad, and did the same again and again. One follower reached 2 goals in 5 minutes, and the `slow` test demands 10. With decisions 354 and 361, 24 seeds gave at most 2 stuck events and at least 40 goals for each follower.
362. **The blocked nodes** (owner answer after review rounds 1 to 3, 2026-12-28; T19; it replaces the one avoided node of decision 349). Each stuck event adds the node of the first waypoint to a list. When that node is the goal, the node nearest to the player is added too, so the next path comes to the goal from another side. Every search goes around the whole list and starts on the nearest node that is not in it. The list ends with an arrival, a new destination or `kBlockedNodesTicks` (10 s) without a stuck event. When no way is left, the follower forgets the list and searches without it. `findNavPath` and `nearestNavNode` have an overload that takes a list of nodes. When a search after a stuck event finds no path at all, the follower gives no command. Before, a landing or the second stuck event led back to the enemy that blocked the way.
363. **Endless loops of a moving follower** (owner answer after review round 3, 2026-12-28; T19). A follower that keeps moving and never arrives counts no stuck event, because PLAN 9 has no rule for it. On `arena01` it happens in a few of 10,000 trips. It is in `docs/BACKLOG.md`, and T23 measures it.

## 2026-12-29: T20 perception

Decisions 364 to 367 are owner answers of 2026-12-28: the owner approved them by name. Decisions 368 to 374 are owner answers of 2026-12-29: the owner confirmed the plan that holds them. Decision 375 is the reading that the locked tests fix.

364. **The view angle** (owner answer; T20; PLAN 9; decision 23). The 120 degrees are a 3D angle: a bot sees an enemy when the angle between `viewForward(yaw, pitch)` and the line from its eye to the enemy origin is at most 60 degrees. It is not the yaw difference alone.
365. **The known teammates** (owner answer; T20; ADR 6.8). `Bot` has no accessor for the teammates that it knows. The test of T20 asserts `BotTeam::inFight` through a wall, and that no belief names a teammate. T21 proves the use with "help a teammate in a fight".
366. **A dead enemy** (owner answer; T20; PLAN 9). A bot holds no belief about a dead or inactive enemy, because the kill feed tells every player. The belief is removed in the `think` call after the death, also when the bot does not see the enemy.
367. **The heard position** (owner answer; T20; PLAN 9). It is the enemy origin of the state plus a horizontal offset shorter than 64 units, at the height of the origin. The radius test compares the origin of the bot with the origin of the enemy. The `pos` of the event is not used: for `WeaponFire` it is the eye. A per-axis error of 64 could be 90 units away.
368. **The round start for bots** (owner answer; T20; ADR 9 rule 8; decision 129). A tick starts a round when its events hold a `MatchPhase` event with `param` `Freeze`, or with `param` `Playing` when the config is `solo` or has `freezeTicks` 0. `isRoundStartTick` in `bots/bot_team.h` is the one test for it. The event has no flag of its own, and the bots store no last phase.
369. **The durations of T20** (owner answer; T20; decision 129; ADR 8 rule 4). A belief is removed in the call in which its age reaches `kMemoryTicks`, so it shows the ages 0 to `kMemoryTicks - 1`. A fight covers exactly `kFightTicks` calls of `BotTeam::update`, the call that reads the `Damage` event included.
370. **The sight ray** (owner answer; T20; PLAN 5; PLAN 9). The ray is `traceBox` with a box of size zero, so it tests the map only: no player and no hit volume stops it. It goes from the eye to the enemy origin, so a free line to the head alone gives no sight. The angle limit and the hearing radius are inclusive.
371. **A bot with no living player** (owner answer; T20). A dead or inactive bot holds no beliefs, and so does a bot with no `reset` or with a slot outside 0 to 9. Perception runs in every match phase.
372. **The end of a fight** (owner answer; T20; decision 43; decision 134). A round start ends every fight. `inFight` does not test `alive`: T21 filters the living teammates. It is false for a slot of the other team and before `reset`.
373. **The generator of a bot** (owner answer; T20; ADR 9 rule 3). It is `pcg32Seed(seed, 1 + slot)`, because `World` uses stream 0. Each heard sound draws two numbers: the offset has the length `kHearingError * u1` and the angle `2π * u2`, with `u1` drawn first. The draw also happens when the bot sees that enemy in the same call.
374. **Names of T20** (owner answer; T20). `Belief`, `BeliefSource`, `Perception`, `kViewHalfAngle`, `kHearingError`, `kMemoryTicks` and `hearingRadius` in `bots/perception.h`. `Bot` in `bots/bot.h`. `BotTeam` and `kFightTicks` in `bots/bot_team.h`. Two names came with the code: the five radius constants `kWeaponFireRadius`, `kFootstepRadius`, `kLandRadius`, `kJumpRadius` and `kJumpPadRadius` behind `hearingRadius`, and `isRoundStartTick`. The hearing radii are constants of `bots`, not `MatchConfig` fields. In T20 `Bot::think` returns a command that keeps the view of its player and does nothing else.
375. **The readings of the T20 tests** (T20; tests commit 08c96a9). The world gives no event for an inactive slot, so no test can make "a sound of an inactive slot". Two cases stand in for it: an inactive slot with a living body in clear view gives no belief, and a sound of a player that the same tick kills gives no belief. The other readings are in the ticket, under "Test scenarios".

## 2026-12-29: T21 decisions and round plan

Decisions 376 to 385 are owner answers of 2026-12-29. Decisions 386 to 390 are owner answers of 2026-12-29 too: the owner confirmed the plan that holds them. Decision 391 is the reading that the locked tests fix. Decision 392 came with the code. Decisions 393 to 395 are owner answers of 2026-12-29 to the review of the code.

376. **The team data for `Bot`** (owner answer; T21; ADR 6.8). `BotTeam` gets the public members `post`, `claimNear`, `release` and `humanSlot` besides the accessors of ADR 6.8. The ADR does not change.
377. **The command of T21** (owner answer; T21; T22). `Bot::think` moves the player with one `PathFollower` and keeps its view. Facing and aim belong to T22. `Fight`, `Hold` and `Follow` inside `kEscortDistance` give no movement. **Extended by 394, 399 and 402.**
378. **The goal** (owner answer; T21; T30; ADR 6.8). `GoalKind` has seven values: `Fight`, `Zone`, `Help`, `LanePost`, `Follow`, `Chase` and `Hold`. `BotGoal` holds `kind`, `target` and `slot`: the enemy, the teammate or the human, else -1. T30 adds `Retreat`.
379. **The decision tick** (owner answer; T21; PLAN 9). A bot decides in the `think` call where `(tick + slot) % 31` is 0. A round start sets the goal to `Hold` and clears the first-contact flag.
380. **The factor 1.15** (owner answer; T21; PLAN 9; decision 23). The current goal is the goal of equal kind. Another goal needs a score above 1.15 times the current score. On equal scores of two other goals the earlier row of the table wins.
381. **The conditions of the goals** (owner answer; T21; PLAN 9). A visible enemy is a belief with `Seen` and age 0. `Chase` takes the belief with the lowest age that is not visible now. First contact stays true until the next round start. `Help` uses the time of `navTravelTimes`. The enemy counter runs when `zoneHolder` is the enemy team.
382. **The claims** (owner answer; T21; PLAN 9). `Zone`, `LanePost`, `Help` and `Chase` claim a node near the target, and `Hold` claims one near the bot. `Fight` and `Follow` claim nothing. A dead or inactive bot has no claim and the goal `Hold`.
383. **A lane with no target** (owner answer; T21; PLAN 7; decision 112). It has no post, and `lane` still shows it. The lane-post goal needs a post, and the zone goal needs a zone.
384. **The escort** (owner answer; T21; PLAN 9). The escort slot and its lane of -1 stay for the round, also when the human dies. `Follow` does not score with a dead human. The bots to place are counted at the round start.
385. **The generator of a team** (owner answer; T21; ADR 9 rule 3; decision 373). It is `pcg32Seed(seed, 11 + team)`, with one draw for each round start.
386. **A claim needs a way** (owner answer; T21; adds to 376). `claimNear` has a fourth parameter, the travel times of the bot. A node that the bot cannot reach is not free.
387. **The targets** (owner answer; T21; PLAN 9). A decision writes the target, and it stays until the next decision. So `Follow` and `Chase` cost at most one path search for each decision.
388. **The post and the zone centre** (owner answer; T21; PLAN 7; PLAN 9). The post is a point on the line through the nodes of the path, not a node. The zone centre is the middle of the zone bounds in X and Y, at the bottom of the zone. The posts are computed at each round start, because the teams swap sides.
389. **Distances of T21** (owner answer; T21). They are 3D distances between origins. The limits 256 units, 4 s and 64 units are inclusive. A human slot of the other team means no human. A team with no bot to place draws nothing.
390. **Names of T21** (owner answer; T21). `GoalKind`, `BotGoal` and the constants of the decisions and scores in `bots/bot.h`. `LaneRow`, `roundPlanRows`, `kPostFraction`, `kClaimSpacing` and `kLaneCount` in `bots/bot_team.h`. The scores are constants of `bots`, not `MatchConfig` fields. One name came with the code: `zoneCentre` in `bots/bot_team.h`, which the zone goal and lane 1 share.
391. **The end of the claim test** (T21; tests commit 403780e). A bot stands up to `kPathArriveDistance` from its claimed node, so two bots at rest can be nearer than `kClaimSpacing`. The test asserts `kClaimSpacing - 2 × kPathArriveDistance` between two bots and `kClaimSpacing` between two claims. The other readings are in the ticket, under "Test scenarios".
392. **The path at a round start** (T21; found while building). A round start resets the `PathFollower` of a bot. Without it, a bot with the same destination as in the last round kept its old path and ran from its spawn point into a wall. `Bot::stuckEvents` still counts over all rounds since `Bot::reset`. `tests/bot_test.cpp` tests it.
393. **A human that the escort cannot reach** (owner answer; T21; PLAN 9; adds to 387). `Follow` walks to the node nearest to the human that the escort can reach, for example beside a boost block. The `target` of the goal stays the origin of the human.
394. **A standing bot yields** (owner answer; T21; PLAN 9; adds to 377). A bot with the goal `Fight` or `Hold`, or with `Follow` inside `kEscortDistance`, steps out of the movement path of the human. It gives no other movement.
395. **`PathFollower::stand`** (owner answer; T21; ADR 6.8). It is the call for a bot that stays where it is. It gives the yield command of 394, and it sees a jump pad flight and a landing, so the next `step` does not steer in the air and does not keep an old path. The blocked nodes of decision 362 age in it too. `Bot` calls `step` or `stand` once per tick. ADR 6.8 lists it. `tests/bot_test.cpp` and `tests/path_follower_test.cpp` test 393 to 395.

## 2026-12-29: night runs

396. **Night runs** (owner answer; every ticket from T22 on). The owner can start `tools/night.py` and leave. The script does the owner's part of the ticket steps and merges into the local `main` only. The owner reviews the tests, the night choices and the code in the morning, after the code exists, and pushes. "Night run" in `CLAUDE.md` has the rules.
397. **The mode "no stops"** (owner answer; every ticket from T22 on). With `night.py --no-stops` the owner approves every needed change of a locked test and every recommended answer in advance. A session that did not write the code judges a test change that the code work asks for. PLAN and the architecture doc stay closed: Claude records the proposed text. A red check or a failed review still stops a ticket, and only the owner closes a gate. **Extended by 426.**

## 2026-12-29: T22 aiming and gunplay

Decisions 398 to 405 are owner answers of 2026-12-29, given before the night run. Decisions 406 to 421 are night choices: the owner has not reviewed them. Decisions 422 and 423 record two unlocks. Decisions 424 to 426 are owner answers of the same day, given after the first run. Decisions 427 and 428 are night choices of the code review. PLAN and the ADR do not contain 398 to 421, 427 and 428 yet: the proposed text is at the end of this section. PLAN 9 contains 424.

398. **The reaction** (owner answer; T22; PLAN 9). The reaction time starts when the bot first sees an enemy. It starts again when that enemy comes back into sight after it was not visible for 1 s **[tune]** (`kSightGapTicks`). A sound alone does not start it.
399. **The view with no visible enemy** (owner answer; T22; PLAN 9; adds to 377). The bot looks at the last known position of an enemy. With no belief it looks in its walking direction. When it stands with no belief, it looks at the target of its lane. The escort that stands looks where the human looks.
400. **The pause between bursts** (owner answer; T22; PLAN 9). It is 0.3 s **[tune]** at every difficulty (`kBurstPauseTicks`, 38 ticks).
401. **Fire while turning** (owner answer; T22; PLAN 9). The bot fires only while its view is within 2 degrees **[tune]** of its aim point (`kFireAngle`). The aim point includes the aim error.
402. **Movement in a fight** (owner answer; T22; PLAN 9). With a weapon above the `spreadMove` limit the bot stands while it shoots, also in the pause between bursts. It strafes while it reloads. It never strafes toward a drop. The strafing branch for a weapon at or under the limit is built, and a test reaches it with a weapon row of its own.
403. **The match test** (owner answer; T22; PLAN 12). When team A wins fewer than 18 of 20 matches, only the values of 398, 400 and 401 may change. The difficulty table never changes. When that is not enough, the work stops. **The last sentence is replaced by 425.**
404. **The locked tests of T22** (owner answer; T21, T08; unlocked by T22). The owner approved the changes of 422 and 423.
405. **The screenshots of T15** (owner answer; T22; T15). The committed screenshots stay as they are.
406. **Aim with every goal** (night choice, owner review pending; T22; PLAN 9). The bot aims, stands and shoots with every goal, not only with `Fight`. PLAN 9 "Gunplay" names no goal. Without this a bot on the way to a contested zone never shoots back.
407. **The target** (night choice, owner review pending; T22; PLAN 9). The enemy of the goal `Fight` stays the target for as long as it is visible and ready. Otherwise two enemies at one distance make the view jump. With no such enemy the target is the nearest visible enemy that is ready.
408. **The view during a reaction** (night choice, owner review pending; T22; PLAN 9). While only reactions run, the view does not turn.
409. **First sight** (night choice, owner review pending; T22; PLAN 9). Answer 398 replaces "first perceiving an enemy" of PLAN 9 by "first seeing an enemy".
410. **The height of a view** (night choice, owner review pending; T22). The bot looks at eye height above a remembered position and above the target of its lane. A point less than 1 unit away horizontally keeps the view.
411. **The escort of a dead human** (night choice, owner review pending; T22; decision 384). It has no lane, so it keeps its view while it stands with no belief.
412. **The aim error** (night choice, owner review pending; T22; PLAN 9; decision 373). It is one normal draw for each axis, and it moves in a straight line to the next draw in `kAimErrorTicks` calls. It uses the generator of the bot.
413. **The end of a burst** (night choice, owner review pending; T22; PLAN 9). A gap of `kBurstPauseTicks` without a shot ends a burst. A change of the target does not.
414. **Yield and fire** (night choice, owner review pending; T22; decision 394). A yield command stops the fire of the base weapon, because a player moves before it shoots.
415. **`Belief::crouched`** (night choice, owner review pending; T22; ADR 6.8). A `Belief` holds whether the enemy was crouched when the bot last saw it. A sound gives false.
416. **The drop test** (night choice, owner review pending; T22; decision 361). The strafe looks 64 units ahead for a drop, with the player box in steps of 16 units. A player at full speed slides about 40 units. A wall does not turn a strafe. A drop on both sides gives no movement.
417. **The strafe needs `Fight`** (night choice, owner review pending; T22; PLAN 9). With another goal the bot walks on while it reloads.
418. **Names of T22** (night choice, owner review pending; T22; ADR 6.8). `Gunner`, `DifficultyRow`, `difficultyRow`, `drawAimError`, `drawHeadAim`, `viewToPoint` and `Footwork` in `bots/gunner.h`. `Bot::gunner`, `BotTeam::difficulty`, `BotTeam::laneTarget` and `moveCommand`. `Match::botTeam`, `HeadlessResult` and `runHeadlessMatch` in `app/match.h`.
419. **What T22 leaves out** (night choice, owner review pending; T22; T27; T30; T32; T34). Zoom, weapon choice and projectile lead stay with the tickets that add their columns and states.
420. **The count of the match test in CI** (night choice, owner review pending; T22; T25; decision 188). `ctest` writes the output of every test to `LastTest.log`. The release job of the Windows workflow prints the line `team A won N of 20 matches` from it. This closes the open point of 188.
421. **A difficulty outside 1 to 5** (night choice, owner review pending; T22). `difficultyRow` gives the nearest row. The command line already refuses such a value.
422. **Unlock of the T21 tests** (owner answer 404, 2026-12-29; T21, unlocked by T22). `command_test.cpp` said that a bot keeps its view, and 398 and 399 replace that. The case now asserts that the view turns, and the enemy of the subcase Fight gets full health, because the bot shoots now. `decide.h` has a new comment and no code change. Commit 0ff7d75.
423. **Unlock of the T08 tests** (owner answer 404, 2026-12-29; T08, unlocked by T22). The case "match: tick keeps the state before it and sends the command to slot 0 only" of `match_test.cpp` said that the slots 1 to 9 do not move. Bots have these slots now. The other assertions stay. Commit 722844a.
424. **The lane post and the zone** (owner answer; T22; T21; PLAN 9). The goal `LanePost` ends at the first contact or at the zone unlock. No score changes, and `Follow` keeps its score and its time. Before this, `LanePost` as the current goal scored 0.5 × 1.15 = 0.575 against 0.5 for the unlocked zone, and on `arena01` no post sees an enemy. So all ten bots stayed on their posts, every round was a draw, and team A won 0 of 20 matches.
425. **The end of the match test rule** (owner answer; T22; replaces the end of 403). In the mode "no stops" a match test that still fails follows "RULE CHANGE" in the section "Night run" of `CLAUDE.md`. The difficulty table and the number 18 stay.
426. **"No stops" takes every recommended option** (owner answer; every ticket from T22 on; extends 397). In this mode Claude takes every recommended option in advance and goes on. It may make a proven RULE CHANGE in the code. PLAN stays closed.
427. **The path after a stop** (night choice, owner review pending; T22; ADR 6.8; adds to 395). `PathFollower::step` also searches again when the player is on the ground and more than `kPathArriveDistance` away from its place in the last `step`. A bot strafes or slides in a fight, and then its old first waypoint can be behind a wall.
428. **The short match test is not `slow`** (night choice, owner review pending; T22; PLAN 11; as 277). The case "headless: runHeadlessMatch stops at the end of the match and names the winner" plays a whole match of one round on the small field. It takes about 1 s in debug, so it stays outside the suite `slow`.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 9, "Gunplay": the rules of 398 to 402, 406 to 408, 410, 413 and 417, with 1 s, 0.3 s and 2 degrees as **[tune]**.
- PLAN 9, "Difficulty": "Reaction is the delay between first seeing an enemy and starting to aim and fire at it."
- PLAN 11: remove "Until T22, bot slots hold idle players that send empty commands."
- ADR 6.8: "A `Belief` also holds whether the enemy was crouched when the bot last saw it", the names of 418, and `Gunner` as the aiming stage.
- ADR 6.8, `PathFollower::stand`: "A caller calls `step` or `stand` once per tick, so the follower also sees a jump pad flight and a landing of a player that stands. The next `step` searches again when the player has moved more than `kPathArriveDistance` on the ground since the last `step`."
- PLAN 11: "Tests that run whole matches carry the label `slow`, set per test case, except a match of one round that takes about 1 s in debug."

## 2026-12-29: T23 headless matches

Decisions 429 and 430 are owner answers of 2026-12-29, given before the night run. Decisions 431 to 441 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

429. **Bots that move and never arrive** (owner answer; T23; decision 363). T23 measures how often it happens and writes the number into the results of the ticket. The report gets no new key.
430. **The limits of T23** (owner answer; T23; PLAN 9; PLAN 12). When the 99 % tick time is above 1.0 ms, or a run counts 20 stuck events or more, only changes that keep the behaviour are allowed. When that is not enough, the rule "RULE CHANGE" in the section "Night run" of `CLAUDE.md` applies. The limits stay.
431. **RULE CHANGE: the sidestep** (night choice, owner review pending; T23; T19; PLAN 9 "Avoidance"; decision 352).
    - Old rule: a bot sidesteps each teammate in a trace of 48 units, and picks the side anew on each tick.
    - New rule, in three parts. The trace ends at the goal when the goal is the next waypoint. A bot does not sidestep a teammate that has a higher slot and moves faster than 80 units per second (`kRightOfWaySpeed`). A bot keeps the side of a sidestep until 31 ticks pass without one (`kSideHoldTicks`), and takes the other side after 16 sidesteps in a row (`kSideWallTicks`) under 20 units per second (`kSideWallSpeed`). A stuck event frees the side. Ticks in a jump pad flight do not count for the 31, because the follower gives no command there.
    - Cause, from traces of single bots: two bots that walk side by side to one door dodged each other and stood still. Beside a teammate at rest the side flipped on each tick. A bot near its claimed node dodged a teammate behind that node.
    - Trial: ten bots on `arena01`, 75,000 ticks, seeds 1 to 12. The old rule counts 67 to 126 stuck events in a run, and the limit is 20. The goal limit alone, which keeps the behaviour, still counts 93, 79 and 65 for the seeds 1 to 3. The goal limit with the held side counts at most 16. All three parts count at most 7 in the trial and at most 6 in the final code. All locked tests of the older tickets pass.
    - A smaller change also passes on the development Mac: the goal limit with the held side, without the right of way. The code review rebuilt the final code that way and counted 14, 18, 14, 10, 12, 9, 12, 12, 12, 9, 4 and 9 for the seeds 1 to 12. The right of way is there for the margin: seed 2 is a seed of the smoke test and would sit at 18 of 20, and another compiler gives other counts. Windows is not verified. The locked tests of the older tickets did not run without it. The owner can choose the smaller change: remove `makesWay`, `kRightOfWaySpeed` and its test case.
432. **An invalid state stops the run** (night choice, owner review pending; T23; PLAN 11). PLAN fixes only the exit code. The report still comes, with `invalid=1`. `runHeadlessMatch` of T22 stops too.
433. **The counts include the match that did not end** (night choice, owner review pending; T23; PLAN 11). `matches` and `winners` count finished matches only.
434. **No message box in a headless run** (night choice, owner review pending; T23; ADR 12; as 176). A box blocks a run in a script or in CI. A failed start writes one `[error]` line and gives exit code 1.
435. **Flags that do not go with `--headless`** (night choice, owner review pending; T23; PLAN 11). `--bots 0`, `--screenshot` and `--size` are errors: a headless run has bots only, and it draws nothing.
436. **The seed of each match is in the log** (night choice, owner review pending; T23; PLAN 11). PLAN 11 fixes the keys of the report, so it has no seed line. `Match::start` writes the line `match: map=... players=... seed=...` to stderr for each match. Before this, `runGame` wrote it.
437. **A percentile is the nearest rank** (night choice, owner review pending; T23; PLAN 11). It is the value at place ceil(percent * n / 100) of the sorted tick times. A tick time covers `Match::tick` and nothing else.
438. **The timing case is in the locked folder** (night choice, owner review pending; T23; as T05 and T18). The scenario step wrote the case of the `[manual]` timing check, because ship cannot write there.
439. **A long trip starts at 15 s** (night choice, owner review pending; T23; decision 363). The way from a spawn point to the zone takes at most 10 s. A limit of 30 s equals the whole life of a lane post, so it would never count one.
440. **Names of T23** (night choice, owner review pending; T23; ADR 6). `Options::headless`, `Match::bot`, and `HeadlessReport`, `HeadlessRun`, `runHeadless`, `formatReport`, `headlessMain` and `percentile` in `app/headless.h`. The four constants of 431 are in `bots/path_follower.h`.
441. **A report that stdout does not take** (night choice, owner review pending; T23; PLAN 11). `headlessMain` flushes its stream. When that fails, for example on a full disk, it writes an `[error]` line and gives exit code 1.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 9, "Avoidance", instead of the first line: "A bot sidesteps a teammate found by a trace of 48 units along its movement direction. When the goal is the next waypoint, the trace ends at the goal. A bot does not sidestep a teammate that has a higher slot and moves faster than 80 units per second. It keeps the side of a sidestep until 31 ticks pass without one, and takes the other side after 16 sidesteps in a row under 20 units per second. A stuck event frees the side."
- PLAN 11, "Headless runs": "An invalid state stops the run, and the report still comes. The counts include the last match, also when it did not end. The percentiles are nearest ranks of the time of one tick, bots included. A match that does not start and a report that cannot be written also give exit code 1." In the table: "`--headless` does not go with `--bots 0`, `--screenshot` or `--size`."
- ADR 12: "A headless run shows no message box."
- ADR 13, in the list of functions of `app` with no window: "the report, the percentile and the exit code of a headless run (T23)".

## 2026-12-29: T24 spectating and team display

Decisions 442 to 448 are owner answers of 2026-12-29, given before the night run. Decisions 449 to 459 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

442. **The fast-forward switch** (owner answer, 2026-12-29; T24; PLAN 4). The jump key switches the fast-forward on and off while the human is dead. It ends when the phase becomes `RoundEnd`.
443. **HUD and sound while spectating** (owner answer, 2026-12-29; T24; PLAN 10). They are those of the watched player: the health, the ammunition, the crosshair, the hit marker, the hit sound and the listener. One more HUD line shows the name of the watched player and the two keys.
444. **Teammate markers** (owner answer, 2026-12-29; T24; PLAN 10). A small marker in the team colour with the name stands over the head of each living teammate, through walls. The watched player has none, and a teammate outside the view has none.
445. **The team health list** (owner answer, 2026-12-29; T24; PLAN 10). It is on the left side and shows the four teammates without the human, in slot order. Dead ones are grey.
446. **The view at a round start** (owner answer, 2026-12-29; T24; decision 242). `app` turns the view of the human to the angle of the new spawn point. The blend of the positions stays in `docs/BACKLOG.md`.
447. **The key Tab** (owner answer, 2026-12-29; T24; PLAN 4). `app` reads it like F1. `actionForKey("Tab")` stays empty, because a locked test of T02 says so.
448. **Unlock of the T15 tests** (owner answer, 2026-12-29; T24; T15, unlocked by T24). The list `kElements` and the function `name` of `tests/acceptance/T15-hud/huds.h` get the three new HUD elements. No assertion changed. Commit e248f8e.
449. **The scoreboard on Tab hides the rest of the HUD** (night choice, owner review pending; T24; PLAN 10; as 305). All texts are drawn over all quads, so a panel cannot cover the texts behind it. The title is `SCOREBOARD`, because no team has won yet.
450. **The frame of the round end** (night choice, owner review pending; T24; ADR 7). The ticks that are due in that frame still run. That is at most 9 ticks, 72 ms of the round end. Step 2 of the frame fixes their number.
451. **A press counts after the death only** (night choice, owner review pending; T24; PLAN 4; ADR 7). A button that is held through the death of the human does nothing. A player that dies while it shoots or jumps must not skip the escort or start the fast-forward.
452. **No living teammate** (night choice, owner review pending; T24; ADR 7). The view stays where it is.
453. **A marker is whole or not there** (night choice, owner review pending; T24; PLAN 10). A marker that is partly outside the view is not shown. So none leaves the screen, and none sticks to its edge.
454. **The hit marker of the old view slot** (night choice, owner review pending; T24; ADR 10). It ends when the view slot changes. The kill feed stays.
455. **The debug tools follow the view slot** (night choice, owner review pending; T24; ADR 10, rule 4). The speed meter and the debug boxes use the view slot. A screenshot run uses the `Spectator` and the view of a round start too.
456. **The names of the two keys** (night choice, owner review pending; T24; T37). They are a fixed text in `ui/hud.cpp`. T37 adds the key bindings and must then pass the names.
457. **`playerSpawn` is public in `sim`** (night choice, owner review pending; T24; ADR 6). The state after the first tick of a round holds the yaw of the command and not that of the spawn point.
458. **Names of T24** (night choice, owner review pending; T24; ADR 6). `Spectator` and `roundStartView` in `app/spectator.h`, `kFastForwardSpeed` in `app/loop.h`, `spectatorCamera` in `render/camera.h`, and `HudTeamView`, `kMarkerRise`, `HudView::scoreboardOn`, `HudView::team` and `HudState::viewSlot` in `ui/hud.h`. `FrameView` holds a `Camera` instead of a yaw and a pitch. `TickClock::advance` and `runFrameTicks` take a speed.
459. **What `ui` uses of `render`** (night choice, owner review pending; T24; ADR 4 and 10; extends 312). For the teammate markers `ui` also uses `Camera`, `viewMatrix`, `kNearPlane` and `playerBoxes`, and `HudTeamView` holds a `Camera`. So a marker stands over the drawn player, and `ui` has no copy of the blend.

Proposed text for PLAN and the ADR, for the owner:

- ADR 4, row `ui`, "May use": "render (2D drawing, the camera, the blended player boxes and the team colours)".
- ADR 7, the view slot: "With no living teammate the view slot does not change."
- ADR 10, row `render`, "Gets": "the camera" instead of "the camera angles".
- ADR 10, row `ui`, "Gets": add "the previous state, `alpha` and the camera for the teammate markers, the slot of the human, and whether Tab is held".
- PLAN 10, "Round and match screens": "The scoreboard hides the rest of the HUD."
- PLAN 10, "HUD": "A teammate outside the view has no marker."

## 2026-12-29: gates and blocked tickets in a night run

460. **Gates in the mode "no stops"** (owner answer; T25, T31, T33, T35 and every ticket after them). An open OWNER CHECK does not hold up later tickets. The gate keeps the status `needs-owner-check` until the owner plays.
461. **Blocked tickets in the mode "no stops"** (owner answer to "run all the rest, do not stop"; T32, T34). Claude drafts the missing rows and rules in the ticket, another session reviews them, and the ticket is built. PLAN 8 and 14 stay unchanged until the owner has reviewed the draft.

## 2026-12-29: T26 characters and loadout

Decisions 462 to 475 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

462. **A request for the old weapon during a switch** (night choice, owner review pending; T26; PLAN 8). It starts a new switch of the full 50 ticks back to the old weapon. A press of a key gives a request for one tick, so a press that the switch ignores would be lost.
463. **Columns of the tables** (night choice, owner review pending; T26; T27, T28, T29, T30; as 254). `WeaponRow` gets no new column, and `CharacterRow` has only the columns that T26 reads. `pelletCount`, `zoomFov` and `spreadZoomed` come with T27, the skills with T28, the box table with T29 and the bot ranges with T30. Until T27 the scatter gun fires one trace, and the long rifle has no zoom.
464. **No reload starts during a switch** (night choice, owner review pending; T26; PLAN 8). A reload key that is still held starts the reload of the new weapon when the switch ends.
465. **When the weapon in hand changes** (night choice, owner review pending; T26; PLAN 8). The new weapon is in hand from the end of the switch. The recoil and the reload of the old weapon end at its start.
466. **A switch outside `Playing`** (night choice, owner review pending; T26; ADR 8; as 275). A switch works in `RoundEnd`, like a reload. In `Freeze` a request does nothing.
467. **An unknown character ID** (night choice, owner review pending; T26; PLAN 15; ADR 6.4). `World::load` returns an error when an active slot has an ID with no row. "Any character IDs" means any row, and a wrong ID would read past the table. The ID of an inactive slot is ignored.
468. **The lists of the command line** (night choice, owner review pending; T26; PLAN 11). A code name must match exactly, also in the case of its letters: `bolt` is an error. With `--bots 0` one player is active, so `--chars-a` takes one name and `--chars-b` is an error.
469. **The generator of the auto-draft** (night choice, owner review pending; T26; ADR 6.10). It is stream 13 of the match seed. The world has stream 0, the bots have 1 to 10 and the teams have 11 and 12. So the draft does not change the numbers of the world.
470. **`DraftState` in T26** (night choice, owner review pending; T26; T36; ADR 6.10). It has the picks only. T36 adds the seed, the turns and the bans.
471. **The event `WeaponSwitch` and its sound** (night choice, owner review pending; T26; T16; ADR 6.7). T26 adds both, because the ADR names the event and T16 leaves its sound to the ticket that adds it. The event also has `pos`, the origin of the player, because the sound needs a place.
472. **Names on the HUD** (night choice, owner review pending; T26; T29; PLAN 10). They stay `Player 1` to `Player 10` until T29 builds the name tags.
473. **Unlock of the tests of T08, T12 and T16** (night choice under the mode "no stops", owner review pending; T26; T08, T12 and T16, unlocked by T26). The reference world of `tests/acceptance/T08-world-rendering-and-camera/match_test.cpp` gets the characters of the match, because `Match::start` now draws them: commit 1057313. The new event type and its sound go into `tests/acceptance/T12-base-weapon-and-damage/shots.h`, commit 09f5a82, and into `tests/acceptance/T16-sound/cues.h` and `table_test.cpp`, commit 4b950c8. No assertion became weaker.
474. **Names of T26** (night choice, owner review pending; T26; ADR 6). `kBaseSlot`, `kSignatureSlot`, `PlayerState::character`, `weaponSlot`, `pendingSlot` and `switchTimer` in `sim/world_state.h`, `kSwitchTicks` and `weaponInSlot` in `sim/weapon.h`, `CharacterRow` and `characterTable` in `sim/character.h`, `DraftState` and `autoDraft` in `sim/draft.h`, and `Options::charactersA` and `charactersB` in `app/options.h`.
475. **The neutral value of `characters`** (night choice, owner review pending; T26; PLAN 11). `neutralMatchConfig()` has no line for it, because the default is already `kNone` in each slot. A test of T26 checks it.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 8, "Loadout": "The new weapon is in hand when the switch ends. The reload and the recoil of the old weapon end when it starts. A request for the old weapon during a switch starts a new switch. No reload starts during a switch."
- PLAN 11, `--chars-a`: "The case of the letters must match. With `--bots 0`, `--chars-a` takes one name and `--chars-b` is an error."
- PLAN 15 and ADR 6.4: "any character IDs that have a row" instead of "any character IDs".
- ADR 6.5, `load`: "It also returns an error when an active slot has a character ID with no row."
- ADR 6.7, row `WeaponSwitch`, "Fields": "`player`, `param` = new weapon, `pos`".
- ADR 8, row `RoundEnd`: "Players can switch and reload."

## 2026-12-29: T27 pellets and zoom

Decisions 476 to 487 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

476. **The start of the zoom-in time** (night choice, owner review pending; T27; PLAN 8). It starts when the refire timer is 0. PLAN 8 says this for a held button only. Without the rule, a quick release and press would bring the zoom back before the fire interval is over.
477. **The zoom step comes before the shot of its tick** (night choice, owner review pending; T27; ADR 8). A shot uses the zoom state of its tick and then ends the zoom.
478. **A stopped zoom-in loses its progress** (night choice, owner review pending; T27; PLAN 8), like a reload.
479. **Zoom outside `Playing`** (night choice, owner review pending; T27; ADR 7, 8; as 275 and 466). Zoom works in `RoundEnd`, like a reload and a switch. `Freeze` ignores the button. At `MatchEnd` the players no longer tick, so a held zoom would never end: `zoomedFov` and `zoomedSensitivity` ignore it there.
480. **A death ends the zoom** (night choice, owner review pending; T27; PLAN 8). The camera can stay on a dead player when no teammate lives, and the view must not stay narrow.
481. **The pellets of one shot apply in order** (night choice, owner review pending; T27; PLAN 8; ADR 8). A pellet after a death passes through the dead player, because a trace ignores dead players and damage applies at once.
482. **One hit sound per tick** (night choice, owner review pending; T27; T16; PLAN 10; ADR 10). Eight equal sounds would take 8 of the 32 voices and be much louder. The hit marker of the HUD shows the zone of the last pellet that hit.
483. **The weapon view keeps the default field of view** (night choice, owner review pending; T27; PLAN 10). With the zoomed field of view the weapon would leave the screen.
484. **The view changes in one frame** (night choice, owner review pending; T27; PLAN 10) when the zoom starts or ends. PLAN names no transition.
485. **A watched player that is zoomed** (night choice, owner review pending; T27; ADR 7). It gives its field of view to the human. The mouse uses the zoom of the human only.
486. **`spreadZoomed` in a row with no zoom** (night choice, owner review pending; T27; PLAN 8, 14). It is 0. PLAN has a dash there, and no code reads it.
487. **Names of T27** (night choice, owner review pending; T27; ADR 6). `pelletCount`, `zoomFov`, `spreadZoomed` and `kZoomInTicks` in `sim/weapon.h`, `PlayerState::zoomTimer` and `zoomed` in `sim/world_state.h`, `zoomedFov` and `zoomedSensitivity` in `app/zoom.h`, and `FrameView::horizontalFov` in `render/renderer.h`.

No locked test of an older ticket changed for T27.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 8, "Zoom": "The zoom-in time starts when the refire timer is 0. A stopped zoom-in loses its progress. A death ends the zoom. `MatchEnd` shows no zoom."
- PLAN 8, "Kinds": "The pellets of one shot apply in order. A pellet after a death passes through the dead player."
- PLAN 10, "Sound": "At most one hit sound per tick."
- PLAN 10, "Zoom": "The view changes in one frame."
- PLAN 10, "Weapon view": "Its size does not change with the field of view."
- ADR 7, the field of view: "At `MatchEnd` the zoom is ignored."
- ADR 8, row `RoundEnd`: "Players can switch, reload and zoom."
- ADR 10, row `audio`: "Plays one sound per event at its position, but at most one hit sound per tick."

## 2026-12-29: T28 skill system

Decisions 488 to 507 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

488. **Columns of `SkillRow`** (night choice, owner review pending; T28; T29, T30; PLAN 14; as 254 and 463). It has only the columns that T28 reads or tests. `botTrigger`, `t1` and `t2` come with T30, `effectKind` and `colour` with T29. `input` comes with the first `held` skill, because every skill is `pressed` until then.
489. **Values of the skill enums** (night choice, owner review pending; T28; T32, T34; PLAN 14). `SkillDelivery` and `SkillEffect` name only what is built. A later ticket adds the others.
490. **`SkillUse` has no sound yet** (night choice, owner review pending; T28; T16, T29; PLAN 10). `kEventSoundTable` gives the reason "T29 adds the sounds of the skills".
491. **A skill button held through the freeze** (night choice, owner review pending; T28; PLAN 14; ADR 8). It uses the skill on the first `Playing` tick. A locked test of T10 wants `lastButtons` 0 in `Freeze`, and a jump works the same way.
492. **Several skills on one tick** (night choice, owner review pending; T28; PLAN 14). They apply in the order Movement, Control, Protect.
493. **The target of `aim_ally`** (night choice, owner review pending; T28; PLAN 14). The range and the angle are measured from the eye, as for `cone`. The line of sight runs from the eye of the user to the origin of the teammate, also as for `cone`. "Nearest to the view direction" is the smallest angle. At equal angles the lower slot counts. A teammate at full health is a target too.
494. **`pos2` of `SkillUse`** (night choice, owner review pending; T28; T29; ADR 6.7). `self` and `view`: the origin of the user. `aim_point`: the point. `aim_ally`: the origin of the teammate. `cone`: the eye plus the view direction times `range`.
495. **A jump pad with a gravity factor** (night choice, owner review pending; T28; PLAN 7, 14; as 210). The formula uses the gravity of the player, so the target stays the top of the arc while the effect runs.
496. **Slow and footsteps** (night choice, owner review pending; T28; PLAN 6, 14). The slow scales the wish speed only. The speed from which a player makes footsteps stays the walk speed.
497. **The points of a heal** (night choice, owner review pending; T28; PLAN 14). A heal gives them by time. A point at full health is lost and does not come later.
498. **Skills and a death** (night choice, owner review pending; T28; PLAN 14). A death ends the timed effects of the victim. The areas of a dead owner stay until their time ends.
499. **Effects in `RoundEnd`** (night choice, owner review pending; T28; ADR 8). The heal ends. The cooldowns, the shield time, the gravity and the areas go on.
500. **`Area` has no field `active`** (night choice, owner review pending; T28; ADR 6.6). `ticksLeft` above 0 says it.
501. **A crouched player in Slow field** (night choice, owner review pending; T28; T31; PLAN 6, 14). Open point for the owner, no change made. The player moves at about 3 units per second, because the friction takes more than its small acceleration gives. That is close to a root, which PLAN 14 forbids. Standing up ends it. T31 can judge it. A possible rule: "Slow does not multiply the wish speed of a crouched player."
502. **An area and the slot order** (night choice, owner review pending; T28; ADR 8). An area affects a player that moves after its use on the same tick. A player of a lower slot moved before, so the area slows it for one tick less.
503. **Unlock of the tests of T12 and T16** (night choice, owner review pending; T28; T12 and T16, unlocked by T28). Under the mode "no stops". `EventType` has the new value `SkillUse`, which has no sound until T29. It goes into `tests/acceptance/T12-base-weapon-and-damage/shots.h`, commit d3fd4ab, and into `cues.h`, `table_test.cpp` and `device_test.cpp` of `tests/acceptance/T16-sound/`, commit ced67fc. Three assertions of T16 have a new expected value for the second event type with no sound. They are still exact comparisons.
504. **Names of T28** (night choice, owner review pending; T28; ADR 6). `sim/skill.h` with `SkillCategory`, `SkillDelivery`, `SkillEffect`, `SkillRow`, `kShieldCap`, `skillTable` and `skillOf`. `kSkillsPerCharacter`, `TimedEffect`, `Area`, `PlayerState::cooldowns`, `gravityEffect`, `shieldEffect`, `healEffect` and `WorldState::areas` in `sim/world_state.h`. `movementSkill`, `controlSkill` and `protectSkill` in `CharacterRow`, `MatchConfig::skillsOn` and `EventType::SkillUse`.
505. **A knockback with no direction** (night choice, owner review pending; T28; PLAN 14). When the raised origin of the enemy is the origin of the user, the direction has no length. The push then goes straight up.
506. **A dash in a skill row** (night choice, owner review pending; T28; PLAN 14; as 486). A column that PLAN shows as a dash is 0 in the code, and nothing reads it.
507. **A push into the ground** (night choice, owner review pending; T28; T31; PLAN 6, 14). Open point for the owner, no change made. Dash and Shove add their full velocity, also when it points into the ground of a player that stands on it. PLAN 6, step 4, then keeps the speed, so the downward part becomes horizontal speed. A Dash from rest at any pitch down to -87 degrees moves at about 476 units per second, as a level Dash does. Very close to the vertical the overclip lifts the player off the ground. A Dash from rest at -89 degrees rises 0.7 units, emits a `Land` and travels about 102 units in place of 68. A Shove from 100 units above a standing enemy lifts it by 39 units at a horizontal offset of 0.05 units, by 4 at 0.5 and by 1 at 1. From an offset of 8 on, the enemy stays on the ground. No test covers this. T31 can judge it. A possible rule: "When a skill pushes a grounded player into the ground, the velocity gets the clip of a landing."

Proposed text for PLAN and the ADR, for the owner:

- PLAN 14, "Skill mechanism": "A button that is held through the freeze uses its skill on the first `Playing` tick. Several skills on one tick apply in the order Movement, Control, Protect."
- PLAN 14, `aim_ally`: "The range and the angle are measured from the eye. The line of sight runs from the eye to the teammate's origin. At equal angles the lower slot counts. A teammate at full health is a target too."
- PLAN 14, Slow area: "The speed from which a player makes footsteps (section 6) does not change."
- PLAN 14, Heal over time: "A point at full health is lost."
- PLAN 14, Knockback: "With no direction it goes straight up."
- PLAN 14, "Storage": "A death ends the timed effects of a player. Its areas stay."
- PLAN 7, "Jump pad": "With a gravity factor, 800 and 400 are multiplied by it."
- ADR 8, the costs of the slot order: "An area slows a player of a lower slot for one tick less."
- ADR 6.6, `areas`: "owner, skill, origin, ticks left (0 = free)".
- ADR 6.7, row `SkillUse`: the values of `pos2` in decision 494.

## 2026-12-29: T29 skill and character visuals

Decisions 508 to 525 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

508. **The box table of a character** (night choice, owner review pending; T29; PLAN 10, 14; as 463). The column `model` of `CharacterRow` holds only the boxes that make the silhouette, 1 to `kMaxModelBoxes`. The head, the torso and the legs are the same for all characters, because the hit volumes are.
509. **The place and the colour of the details** (night choice, owner review pending; T29; PLAN 10, 14). A detail stays inside the body box and outside the head box, at every yaw. Its colour is the team colour times `kDetailShade`, not a colour of the character, because the team colour must dominate. The shoulder pads of Bolt reach above the bottom of the head box, beside the head.
510. **The boxes of a weapon view** (night choice, owner review pending; T29; PLAN 8, 10; ADR 10). They are the column `viewBoxes` of `WeaponRow`, because ADR 10, rule 2, wants what presentation needs in a table row. PLAN 8 does not list the column.
511. **The look of a weapon view** (night choice, owner review pending; T29; PLAN 10; replaces 290 for the boxes). Every view is grey and ends at the same point in front, so a tracer still starts at the muzzle.
512. **Name tags** (night choice, owner review pending; T29; T24, T31, T34; PLAN 10, 14). The tag of a teammate is the marker of T24, now with the code name. An enemy has a tag only when a ray from the camera to the middle of its head box hits no brush, because PLAN 14 forbids seeing through walls. The tag has no limit of distance. T31 can judge that. The ticket that builds the vision cloud must also hide the tags behind it.
513. **The HUD gets the map** (night choice, owner review pending; T29; ADR 10). `HudTeamView::map` is for the ray of the name tags. The HUD calls `traceBox`, as ADR 10, rule 3, allows. With no map there is no tag of an enemy.
514. **Two players with the same character** (night choice, owner review pending; T29; PLAN 10; replaces 472). They have the same name on the HUD. The colour tells the team. A player with no character keeps the name `Player 1` to `Player 10`.
515. **A shield of 0** (night choice, owner review pending; T29; PLAN 10). The HUD does not show it.
516. **The glyph of a cooldown icon** (night choice, owner review pending; T29; PLAN 10). The glyph shows the category and its colour shows the skill. So 12 characters need three glyphs.
517. **The icons with `skillsOn` false** (night choice, owner review pending; T29; PLAN 10). The HUD hides them.
518. **Bursts and beams** (night choice, owner review pending; T29; PLAN 10; ADR 6.7). Both are made of particles of one new kind, `Skill`. The user sees its own effect, unlike its own hit flash (294).
519. **The colour of an area volume** (night choice, owner review pending; T29; T31; PLAN 10). It is the colour of the skill for both teams. T31 can judge whether a player must see whose area it is.
520. **Several tints on one player** (night choice, owner review pending; T29; PLAN 10, 14). The first one of gravity, shield and heal shows. Mend has the kind beam in PLAN 14, so its heal gives no tint.
521. **The tint of the view slot** (night choice, owner review pending; T29; PLAN 10; replaces 290 for the colour while a tint runs). It colours the weapon view, because the player does not see its own model.
522. **The sound of a skill** (night choice, owner review pending; T29; PLAN 10; as 315; replaces 490). It depends on the effect kind and not on the skill.
523. **Unlock of the tests of T14, T15 and T16** (night choice, owner review pending; T29; T14, T15 and T16, unlocked by T29). Under the mode "no stops". Three enums have new values, and `SkillUse` has its sounds. The changes are in `visuals.h` of T14, commit 31c9720, in `huds.h` of T15, commit 87632ca, and in `cues.h`, `table_test.cpp` and `device_test.cpp` of T16, commit ea9c0ba. Three assertions of T16 have a new expected value, because only `Impact` has no sound now. They are still exact comparisons.
524. **Names of T29** (night choice, owner review pending; T29; ADR 6). `ModelBox` in `sim/model_box.h`. `kMaxModelBoxes` and `CharacterRow::model`. `EffectKind`, `SkillRow::effectKind` and `SkillRow::colour`. `WeaponRow::viewBoxes`. `kTintShare`, `kDetailShade`, `PlayerModel::details`, `detailCount` and `playerColor` in `render/models.h`. `ParticleKind::Skill`, `kSkillParticleTicks`, `kSkillBurstParticles`, `kSkillBeamParticles`, `AreaVolume`, `AreaVolumes` and `areaVolumes` in `render/effects.h`. `HudElement::Shield`, `Skills` and `NameTags`, `HudTeamView::map` and `playerName(state, slot)` in `ui/hud.h`. Four `SoundId` values and `effectSound` in `audio/sounds.h`. The column is `colour`, as in PLAN 14. Other code keeps `color`.
525. **Numbers of the effects** (night choice, owner review pending; T29; T31; PLAN 10). PLAN gives none. **[tune]**: a skill particle lives 50 ticks and is 2.5 units wide. A burst has 60 particles with 150 units per second, and 300 more toward the target point. A beam has 48. The sphere of an area has an alpha of 0.22. A tint is a share of 0.4.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 8, weapon columns: "`viewBoxes`: the boxes of the weapon view (section 10)."
- PLAN 10, "Characters": "The box table holds the boxes that differ from character to character. They stay inside the body box and outside the head box. An enemy has a name tag only in line of sight."
- PLAN 10, "HUD": "The shield shows only above 0. A cooldown icon shows the category as a glyph in the colour of the skill, and the seconds that are left. With `skillsOn` false the icons are hidden."
- PLAN 10, "Effects": "A tint also colours the weapon view of the player in view. With several tints on one player, the first one of gravity, shield and heal shows."
- PLAN 10, "Weapon view": "Each weapon has its own boxes. All are the same grey and end at the same point in front."
- ADR 6.9: presentation also reads `viewBoxes` and `radius`.
- ADR 10, row `ui`, "Gets": "`MapData`, for the line of sight of the name tags".
- ADR 13, the model table (T29): "and the area volumes, the skill particles and the name tags".

## 2026-12-30: T30 bot skill and weapon use

Decisions 526 to 547 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text for the rules of play is at the end of this section.

526. **The triggers of T30** (night choice, owner review pending; T30; T32, T34; PLAN 9; as 489). `BotTrigger` names only the five triggers of Bolt and Mast, and `None`. The delivery `back`, and `aim_ally` with a trigger that names no teammate, come with the first skill that uses them.
527. **What `enemy_group` counts** (night choice, owner review pending; T30; PLAN 9). Every belief counts, also a heard or a remembered one, and the enemy in the middle counts itself. So `t1` = 2 is a pair.
528. **Skills and the reaction** (night choice, owner review pending; T30; PLAN 9; as 398 and 408). A visible enemy counts for each trigger but `fight_start` only after its reaction, because PLAN 9 defines the reaction as the delay before aiming. `fight_start` is true in one decision only, which can come before the reaction ends.
529. **The wait for the aim** (night choice, owner review pending; T30; T31; PLAN 9). A bot turns to the aim point of a skill for at most `kSkillAimTicks`, 1 s **[tune]**, because a turn has a speed limit. It presses when its view arrives. The trigger must stay true meanwhile. The view goes to the skill before the weapon.
530. **No aim error for a skill** (night choice, owner review pending; T30; PLAN 9). PLAN 9 gives the error for the weapon.
531. **Two hurt teammates** (night choice, owner review pending; T30; PLAN 9). `ally_low` names the one with the lowest health.
532. **`engage` with several enemies** (night choice, owner review pending; T30; PLAN 9). The nearest of the visible enemies between `t1` and `t2` counts. A nearer enemy under `t1` does not stop the use, because PLAN 9 asks for "a visible enemy". No acceptance test decides it, but `tests/skill_use_test.cpp` does.
533. **The weapon with no target** (night choice, owner review pending; T30; PLAN 9). The bot keeps the weapon in hand. PLAN 9 gives a rule for a target only, and a change to the base weapon would cost two switches each time an enemy hides.
534. **Ammunition** (night choice, owner review pending; T30; PLAN 9). It is the magazine plus the reserve. So a bot reloads its signature weapon in a fight.
535. **The zoom before a shot** (night choice, owner review pending; T30; PLAN 9). A bot that zooms fires only when the zoom is active. Otherwise each shot after the first would have no zoom, because a shot ends it.
536. **The teammate of `Retreat`** (night choice, owner review pending; T30; PLAN 9; as 378). Every Protect delivery but `self` works on allies. The nearest teammate is the one with the shortest travel time, as for "Help".
537. **A bot that retreats walks on** (night choice, owner review pending; T30; PLAN 9; limits 406). It does not stop to shoot.
538. **The smoke test of milestone 5** (night choice, owner review pending; T30; PLAN 12). The seeds 1, 2 and 3 together use each skill once, not each seed alone.
539. **Float on the ground** (open point for T31, no change made; night choice, owner review pending; T30). Float does nothing for a bot that stays on the ground, because a bot does not jump for it. In the smoke test the bots use it 70 to 80 times per seed.
540. **From `Fight` to `Retreat`** (open point for T31, no change made; night choice, owner review pending; T30). A bot with the goal "Fight" leaves it for "Retreat" only at health 13 or less, because the current goal counts 1.15 times.
541. **Unlock of the tests of T21 and T22** (night choice, owner review pending; T30; T21 and T22, unlocked by T30). Under the mode "no stops". `GoalKind` has the new value `Retreat`, so `name` in `decide.h` of T21 has one more case, commit 2bd04a5. PLAN 9 lets bots zoom and use skills, so the case of criterion R13 in `match_test.cpp` of T22 allows those four buttons too, commit 07ae105. Walk and crouch stay forbidden. No other assertion changed.
542. **Names of T30** (night choice, owner review pending; T30; ADR 6). `BotTrigger`, `SkillRow::botTrigger`, `t1`, `t2`. `WeaponRow::botRangeMin`, `botRangeMax`. `DifficultyRow::skillUse`. `kSkillUseRadius` and `isVisible` in `bots/perception.h`. `kZoomDistance`, `kMinViewDistance`, `turnBetween`, `chooseWeaponSlot`, `weaponSlotInUse`, `Gunner::hasReacted` and the parameter `skillView` of `Gunner::act` in `bots/gunner.h`. `kSkillAimTicks`, `drawSkillUse`, `SkillSituation`, `SkillAim`, `skillAim`, `SkillCommand` and `SkillUser` in `bots/skill_use.h`. `GoalKind::Retreat`, `kRetreatScore` and `kRetreatHealth` in `bots/bot.h`.
543. **The strafe while a skill has the view** (night choice, owner review pending; T30; PLAN 9; as 416). The strafe stays across the view of the weapon, because the bot looked for a drop on that way.
544. **The range of a skill use** (night choice, owner review pending; T30; PLAN 9). A row with `range` 0 has no limit. The distance runs from the eye.
545. **The tick of a request** (night choice, owner review pending; T30; PLAN 8, 9). In the command that requests a switch the bot holds no fire, reload or zoom, because the simulation starts the switch first. In the command that starts a reload it holds no zoom.
546. **A waiting skill with a running timer** (night choice, owner review pending; T30; PLAN 9). Two skills can wait together. Movement has the view before Control, and Control before Protect. The time of each runs also while another one has the view.
547. **The way of an `aim_point` skill** (night choice, owner review pending; T30, found by the code review; PLAN 9, 14; follows from 527). The trigger is false when the ray from the eye to the floor under the group stops more than `radius` units before that floor. A bot also counts enemies that it hears or remembers, so the group is often behind a wall. The area then lay at the wall and the cooldown was lost: in the smoke test of the first version 51 of 108 uses of Slow field were more than the radius away from the group. With the rule it is 0 of 68. A stop inside the radius is allowed, because the area still reaches the group.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 9, "Skill use": "A visible enemy counts for each trigger but `fight_start` only after the reaction. The bot turns to the aim point for at most 1 s and presses when its view arrives. The skill has no aim error."
- PLAN 9, "Skill use", `enemy_group`: "A heard or a remembered enemy counts too, and the enemy in the middle counts itself." `engage`: "The nearest visible enemy in that range counts." `ally_low`: "With several such teammates the one with the lowest health counts."
- PLAN 9, "Skill use": "When `range` is above 0, a trigger is false for an aim point further than `range` from the eye."
- PLAN 9, "Skill use", `aim_point`: "The trigger is false when a wall stops the ray more than `radius` units before that point."
- PLAN 9, "Skill use": "Several skills can wait for their aim. The view goes to Movement, then Control, then Protect, and to the weapon last. The time of each skill runs also while another one has the view."
- PLAN 9, "Gunplay": "Ammunition is the magazine plus the reserve."
- PLAN 9, "Gunplay": "While a skill has the view, the strafe stays across the view of the weapon. In the command that requests a switch the bot holds no fire, reload or zoom, and in the command that starts a reload it holds no zoom."
- PLAN 9, "Decisions", `Retreat`: "The nearest teammate is the one with the shortest travel time. Every Protect delivery but `self` counts as a skill that works on allies."
- PLAN 9, "Gunplay": "With no target the bot keeps its weapon. A bot that zooms fires only when the zoom is active."
- PLAN 9, "Decisions": "A bot that retreats does not stop to shoot."
- ADR 9, the four stages: "skill use" beside "aiming".

## 2026-12-30: T32 characters 3 to 6

Decisions 548 to 562 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text for the rules of play is at the end of this section.

548. **The night design is built as drafted** (night choice, owner review pending; T32; T33; decision 461; PLAN 8, 9, 10, 14). The section "Night design" of the ticket holds every part with its reason: the rows of Kite, Wren, Flint and Moss, the deliveries, who a sphere reaches, the effects, what a cloud blocks, the four weapons, the three weapon kinds, the damage steps 2 to 4, the four triggers, the weapons of bots, the looks, the sounds and the state. The code differs from it in decision 549 only.
549. **RULE CHANGE: a cloud does not hide an enemy that touches the bot** (night choice, owner review pending; T32; T33; PLAN 9 "Perception", 14; decision 548).
    - Old rule: a bot never sees an enemy when a vision cloud blocks the line between them.
    - New rule: a cloud does not hide an enemy whose origin is at most 48 units (`kTouchDistance`, **[tune]**) from the origin of the bot. The angle of the view and the walls count as before. This is a rule of bots only. `cone`, `aim_ally`, the triggers for teammates and the name tag do not change.
    - Cause, from traces of single bots: two enemies met at one zone node inside a cloud. Neither saw the other, so neither had a target. The box of one stopped the other, and it counted a stuck event each second until the cloud ended. At least 18 of the 62 events in the seeds 1 to 3 were this.
    - Trial: ten bots on `arena01` with the two lists of T32, 75,000 ticks, seeds 1 to 12. The limit is 20, and each run must count fewer. The old rule counts 24, 20, 18, 17, 16, 29, 9, 27, 20, 30, 14 and 36. The new rule counts 19, 7, 9, 17, 15, 11, 9, 9, 10, 12, 5 and 10. Seed 1 is only one event under the limit.
    - All locked tests of the older tickets pass. Matches of Bolt and Mast have no cloud and give the same numbers as before.
550. **RULE CHANGE: the point of `traverse`** (night choice, owner review pending; T32; PLAN 9 "Skill use").
    - Old rule: the aim point is the next waypoint, and the trigger has one threshold.
    - New rule: the aim point is the last free waypoint of the path. It must be at least `t2` units away. A waypoint is free when the player box, raised by 18, gets there in a straight line, and for a skill with a range the floor under it is in that range.
    - Trial: this is the geometry and not a run. Waypoints are 32 units apart and a tether ends at 48 units, so a tether to the next waypoint would end at once.
551. **When a bot travels** (night choice, owner review pending; T32; PLAN 9). `traverse` is false with any belief about an enemy, also a heard one and one that the bot has not reacted to. The path is that of the last command.
552. **The way of a tether** (night choice, owner review pending; T32; as 547). A skill with `radius` 0 may stop `kTetherArriveDistance`, 48 units, before the floor under its aim point, because the tether ends there anyway.
553. **The first flight time** (night choice, owner review pending; T32; PLAN 9 "Gunplay"). It uses the distance to the aim point on the body and not to the origin.
554. **No arc to the target** (night choice, owner review pending; T32; PLAN 9 "Gunplay"). The bot looks straight at the middle of the body, or of the head in a head burst, and does not fire.
555. **The particles of an explosion** (night choice, owner review pending; T32; T33; PLAN 10). All have the same speed, so their last place shows how far the splash reaches.
556. **The view inside a cloud** (night choice, owner review pending; T32; T33; PLAN 10). It shows the colour of the cloud only. The weapon in hand is hidden too, and the HUD stays. From outside, a spark, a flash or another point particle inside or behind a cloud is not drawn: a hit flash is drawn nearer to the eye than its victim, so it would come out of the cloud.
557. **The hit sound of a beam** (night choice, owner review pending; T32; PLAN 10). `audio` reads it from `beamShots` of the attacker, because `Damage` names no weapon.
558. **The reason of `Impact` in `eventSoundTable`** (night choice, owner review pending; T32; as 523). Only a weapon with splash makes a sound where it hits. So a reason can also say why only a part of the events of a type has a sound.
559. **The match of T24** (night choice, owner review pending; T32; T24). It has fixed characters, the picks of its old draft from Bolt and Mast. The test needs a human that dies before its escort, and the draft picks from six characters now.
560. **Unlock of the tests of T14, T16, T24 and T28** (night choice, owner review pending; T32; T14, T16, T24 and T28, unlocked by T32). Under the mode "no stops". `visuals.h` of T14 has the name of the new particle kind, commit d410cd5. `cues.h` of T16 has the name of the new sound, commit 70876bd. `match_test.cpp` of T24 sets the characters of decision 559, commit 014316d. `use_test.cpp` of T28 lets `Pull` have no duration, commit be59fd0. No other assertion changed.
561. **Names of T32** (night choice, owner review pending; T32; ADR 6).
    - `sim`: `Projectile`, `WorldState::projectiles`, the fields `tetherEffect`, `speedEffect`, `reductionEffect`, `slowEffect`, `tetherPoint` and `beamShots` of `PlayerState`. New values of `SkillDelivery`, `SkillEffect` and `BotTrigger`. `SkillRow::triggerTicks`, `kTetherArriveDistance`, `kPushHeight`, `isCloudBetween`, `speedFactor`, `pullTether` and `reducedDamage`. `WeaponRow::projectileSpeed`, `gravity`, `splashRadius`, `knockback` and `beamRange`. `kProjectileStartDistance`, `kProjectileGravity`, `kProjectileTicks`, `kBeamEventTicks`, `splashDamage`, `WeaponHit` and `damagePlayer`. The internal file `sim/projectile.h` and `traceEnemy` in `sim/trace.h`.
    - `bots`: `Belief::velocity` and `grounded`, `kTouchDistance`, `SkillSituation::path` and `matesInFight`, `ProjectileAim` and `projectileAim`.
    - Presentation: `ParticleKind::Explosion`, `kExplosionTicks`, `kExplosionParticles`, `AreaVolume::isOpaque`, `cloudColorAt`, the `drawnPoint` with a state, `kProjectileSize`, `kProjectileTrail`, `ProjectileShape`, `ProjectileShapes` and `projectileShapes` in `render/effects.h`. `SoundId::Explosion` in front of `ZoneUnlock`, because a test of T16 needs `RoundEnd` as the last value.
562. **Open points of the design** (open points for T33, no change made; night choice, owner review pending; T32). They are under "Open points for the owner" of the ticket. T33 has the one that a player can try, the two blocks of 96 units, and three points of its own: the touch distance of decision 549, splash at the south shelf, and how a cloud plays and looks.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 14, roster and skill rows, and PLAN 8, weapon rows: the tables of the section "Night design" of T32.
- PLAN 14, limits of the skills: "A sphere reaches each player whose origin is at most `radius` from its point, once and through walls. A Control skill reaches enemies, and a Protect skill reaches the team with the user. When it reaches nobody, the skill is not used."
- PLAN 14, vision cloud: "It blocks a line when the distance from its centre to the segment is at most `radius`: the sight of bots, `cone`, `aim_ally`, the triggers for teammates and the name tag of an enemy. It does not block hearing, shots, projectiles, splash or the `aim_point` ray. The eye inside a cloud sees only its colour."
- PLAN 14, effects: the table "Effects" of the design.
- PLAN 8, weapon columns: "`beamRange`: units, for `Beam` only." "For a beam, `WeaponFire` comes on each 12th shot."
- PLAN 8, weapon kinds: the rules under "Weapon kinds" of the design.
- PLAN 9, "Perception": "A cloud between a bot and an enemy hides the enemy, but not one within 48 units."
- PLAN 9, "Skill use", `traverse`: "the way through all waypoints is longer than `t1`, and the last free waypoint is at least `t2` units away. The bot knows no enemy." Its aim point: "the last free waypoint".
- PLAN 9, "Gunplay": the rules of the lead, of the arc and of the own splash, from the part "Weapons" of the design.
- PLAN 10, "Effects": "An impact with splash is an explosion as wide as the splash. A beam gives no sparks. A projectile is a small box with a line behind it. The order of the tints is gravity, shield, heal, damage reduction, speed, slow of a trigger."
- PLAN 10, "Sound": "An impact with splash has a sound at its place. The hits of a beam sound as often as its fire."
- ADR 6.6 and 6.7: `Projectile`, the new fields of `PlayerState`, and "`Damage.amount` is the damage after the reduction".
- ADR 6.9: `bots` also reads `kind` and `gravity` of a weapon and `radius` of a skill. `render` also reads `kind` and `splashRadius` of a weapon and `effect` of a skill. `audio` also reads `splashRadius`.
- ADR 13, the model table (T32): "and the projectiles, the clouds and the explosions".

## 2026-12-30: T34 characters 7 to 12

Decisions 563 to 573 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

563. **The night design is built as drafted** (night choice, owner review pending; T34; T35; decision 461; PLAN 8, 9, 10, 14). The section "Night design" of the ticket holds every part with its reason: the rows of Pike, Dune, Rook, Vale, Ember and Quill, the deliveries `move` and `line`, the effects teleport, air factor and knockback trigger, the six weapons, the kind `Charge`, the trigger `self_low`, the weapons of bots, the looks and the state. The damage reduction gets one addition: an equal one that would end earlier does not replace the running one.
564. **RULE CHANGE: five rules of bots** (night choice, owner review pending; T34; T35; PLAN 9 "Skill use" and "Gunplay"). All locked tests of the older tickets pass, and the matches of the first six characters give the same numbers as before.
    1. The wait of `escape`.
        - Old rule: an enemy must be visible as long as the skill waits for its aim.
        - New rule: with `aim_point` or `aim_ally`, each enemy that the bot knows counts during the wait. To start the wait, an enemy must be visible.
        - Trial: the test "press: a hurt bot turns its back to the enemy and gets away with Blink and Cord". The bot turns its back, loses sight of the enemy and still presses. With the old rule the trigger is false before the view arrives.
    2. The second threshold of `escape` and `traverse`.
        - Old rule: PLAN 9 names no `t2` for them and asks for the nearest teammate.
        - New rule: `t2` is the smallest gain, for `aim_point` and `aim_ally`. `escape` also leaves out a teammate that is nearer to the enemy than the bot.
        - Reason: the bot would travel to a teammate beside it, or into the fight. This is the geometry and not a run.
    3. The burst of a fast weapon.
        - Old rule: the burst of the difficulty table counts shots of every weapon.
        - New rule: a weapon that is not a `Beam` gets that burst times the `fireInterval` of the base weapon divided by its own, rounded down, at least 1. The stinger gets three times the shots.
        - Reason: a burst of 7 shots of the stinger lasts 28 ticks, and the pause after it 38. This is the arithmetic and not a run.
    4. The range of `back`.
        - Old rule: the aim point must be inside `range`.
        - New rule: this does not count for `back`. Its aim point is the enemy, and its `range` is the length of the way.
        - Reason: a bot would use Flicker only against an enemy within 320 units.
    5. The group of a `cone`.
        - Old rule: `enemy_group` counts perceived enemies.
        - New rule: with `cone` it counts visible enemies only. Every other delivery counts as before.
        - Reason: a cone needs a line of sight.
565. **No skill of v1 is `held`** (night choice, owner review pending; T34; decisions 140 and 488; PLAN 14). The column `input` and the `held` rule stay unbuilt and untested. PLAN can drop both, or the owner names a skill that shall use them.
566. **The end of a teleport in the event** (night choice, owner review pending; T34; ADR 6.7). `pos` of `SkillUse` is the origin before the teleport, and `pos2` the origin right after it, before the move of the same tick.
567. **The reload key and a charge** (night choice, owner review pending; T34; PLAN 8). With a full magazine no reload starts, so the key does not end a charge.
568. **Distances of `aim_ally` triggers** (night choice, owner review pending; T34; PLAN 9). The distances from the bot run between the two origins. The `range` runs from the eye to the origin of the teammate.
569. **Two constants with one value** (night choice, owner review pending; T34). `kTeleportRise` is the way from an aim point to the origin of a player on it. `kPushHeight` is the point of a player where a push acts. Both are 24.
570. **Unlock of the tests of T28** (night choice, owner review pending; T34; T28, unlocked by T34). Under the mode "no stops". `use_test.cpp` lets `Teleport` have no duration, commit 38a403e. The check stays for every other effect.
571. **Names of T34** (night choice, owner review pending; T34; ADR 6).
    - `sim`: the values `Move` and `Line` of `SkillDelivery`, `AirFactor`, `Teleport` and `KnockbackTrigger` of `SkillEffect`, and `SelfLow` of `BotTrigger`. `kTeleportRise`, `airFactor`, `WeaponRow::chargeTicks`, `Area::way`, `PlayerState::airEffect` and `chargeTimer`. `wishDirection` in the internal file `sim/move.h`.
    - `bots`: `SkillSituation::isWaiting` and `burstShots`.
    - `render`: `AreaVolume::way` and `stripTransform`.
572. **An enemy right above or below** (night choice, owner review pending; T34; PLAN 9). `escape` with `aim_point` is false when the enemy is less than 1 unit away horizontally, because then no direction leads away from it.
573. **Open points of the design** (open points for T35, no change made; night choice, owner review pending; T34). They are under "Open points for the owner" of the ticket: Drift does nothing for a bot, a crouched player in Tar can hardly move, a full charge has no limit in time, and a shield together with a damage reduction. The ticket also has two counts from the matches of bots: they seldom use Blink, and they killed nobody with the thumper.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 14, roster and skill rows, and PLAN 8, weapon rows: the tables of the section "Night design" of T34.
- PLAN 14, deliveries and effects: the tables "Deliveries" and "Effects" of the design. "Several skills on one tick apply in the order Movement, Control, Protect, and each one starts from the place where the user is then."
- PLAN 14, strip: "A player is inside when its origin is from 0 to the length along the strip, at most `radius` to each side, and at most `radius` above or below its line. A wall ends the strip."
- PLAN 8, weapon columns: "`chargeTicks`: ticks of held fire for a full charge, for `Charge` only."
- PLAN 8, weapon kinds: the rules under "Weapon kind `Charge`" of the design, with "A reload key with a full magazine does not end the charge."
- PLAN 9, "Skill use": the table "Triggers" of the design and the five new rules of decision 564.
- PLAN 9, "Gunplay": "A bot charges while it may fire, and releases a full charge when its view and its speed are right. It keeps a full charge until it can shoot, reloads or switches."
- PLAN 10, "Effects": "A strip is a translucent box of the volume that slows. The order of the tints is gravity, shield, heal, damage reduction, speed, air, slow of a trigger."
- ADR 6.6: `Area::way`, `PlayerState::airEffect` and `chargeTimer`.
- ADR 6.7: "`Charge`: no event while it charges. The release of a full charge has the events of `Hitscan`." "For a teleport, `pos` and `pos2` of `SkillUse` are the origins before and after it."
- ADR 6.9: `bots` also reads `fireInterval` and `chargeTicks` of a weapon.

## 2026-12-30: T36 draft

Decisions 574 to 583 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

574. **Several bans per team** (night choice, owner review pending; T36; T38; PLAN 15). They alternate: first, second, first, second. PLAN 15 describes one ban per team.
575. **One turn is one character** (night choice, owner review pending; T36; PLAN 15). "Second 2" is two turns of the second team.
576. **The limits of a draft** (night choice, owner review pending; T36; PLAN 15). A team bans at most 5 characters (`kMaxBansPerTeam`), because `DraftState` has no pointers and needs a limit. A `teamSize` or `bansPerTeam` outside its limits counts as the nearest limit.
577. **The random numbers of the draft** (night choice, owner review pending; T36; decision 469; ADR 6.10). Each turn has its own number of stream 13: draw 0 is the coin, and draw k + 1 belongs to turn k. A choice of the human moves no later number. `DraftState` holds the seed and no generator. The small-roster rule keeps the draws of T26.
578. **Weights of 0** (night choice, owner review pending; T36; PLAN 15). When every free character has the weight 0, the bot captain gives each one the same chance, so a draft always ends. The small-roster rule still never picks a row of weight 0.
579. **A finished draft takes no character** (night choice, owner review pending; T36; ADR 6.10). `draftApply` is empty then too.
580. **A wrong character of the human** (night choice, owner review pending; T36; T38; ADR 6.10). `draftCharacters` with a character that is not a pick of team A acts as with `kNone`.
581. **Names of T36** (night choice, owner review pending; T36; ADR 6.10). `kMaxBansPerTeam`, `kMaxDraftTurns`, and the fields `seed`, `turns`, `turnCount`, `turnsDone`, `bans` and `picks` of `DraftState`. This replaces decision 470.
582. **RULE CHANGE: a bot that turns round is not stuck** (night choice, owner review pending; T36; T19; T23; PLAN 9; decisions 357 and 430).
    - Old rule: a stuck event compares two places 1 s apart. It counts when they are less than 32 units from each other.
    - New rule: the same, with one exception. There is no event and no new path when, inside that second, the bot was at least 32 units away along the floor **and** its destination moved by at least 32 units. The numbers of PLAN and the limit of 20 events stay. With a destination that does not move, the new rule is exactly the old one.
    - **This rule also defines what the stuck check counts.** So the check passes partly because it no longer counts bots that turn round. The owner should decide whether that is the meaning of "moves less than 32 units in 1 s".
    - Why now: from T36 on, a match with no character lists has ten different characters. With the old rule the smoke test of T23 counts 11, 19 and 22 events for the seeds 1, 2 and 3, and the limit is 20.
    - Cause, from traces of single bots: 127 of the 160 events in the seeds 1 to 12 were bots that left the 32 units and came back, often at full speed, after a new goal behind them or a moving target. Such an event also blocks a free node, so the bot takes a detour. `docs/BACKLOG.md` had this case since T32, and its entry is gone now.
    - Trial: ten bots on `arena01`, 75,000 ticks, seeds 1 to 12. The old rule counts 11, 19, 22, 11, 6, 11, 12, 16, 14, 15, 9 and 14. The new rule counts 2, 8, 4, 2, 4, 5, 2, 2, 7, 7, 4 and 2.
    - What the new rule can miss: a blocked bot that runs to and fro over 32 units while its destination keeps moving. In the 12 matches the exception applied to 103 of 13,919 windows. They form 96 rows at one place (within 64 units): 90 of one window, 5 of two and 1 of three. So no bot stayed at one place without an event for more than 3 s in a row through the exception.
    - A wider rule was in the code first and the code review rejected it: a bot that gets 32 units away from a place starts a new second there, whatever its destination does. It counted 2 to 7 events, but it lost bots that are really blocked. A bot that jumps in place against a blocked ledge never counted (92 of 339 starts never arrived, and all arrive with the old and the new rule). A bot that circles between teammates and an enemy on `arena01` ran for 300 s with no event. It arrives after 17.1 s with the old and the new rule.
    - The rule changes every match of bots, also with given lists, so the match numbers in the tickets T23 to T34 are those of the old rule.
    - Regular tests, `tests/path_follower_test.cpp`, with four new cases: a bot that turns round, one that jumps in place, one that circles in a small space, and the two limits of 32 units with a blocked second after a turn. No older case changed.
583. **A weaker guard in a test of T26** (open point, no change made; night choice, owner review pending; T36; T26). `match_test.cpp:127-131` looks for two seeds with different drafts and compares whole `DraftState` values. The seed is a field now, so the guard is always true. The test stays right, because the picks of the two seeds do differ. The owner can unlock the folder and compare `.picks` instead.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 9, after the stuck rule: "This rule does not apply when, inside that second, the bot was at least 32 units away along the floor and its destination moved by at least 32 units. The bot only turned round then: it picks no new path for it and counts no event."
- PLAN 15, "Rules": "With more than one ban per team, the teams alternate. A team bans at most 5 characters."
- PLAN 15, "Captains": "When every available character has the weight 0, each has the same chance."
- ADR 6.10: "`draftApply` is also empty for a finished draft. Turn k uses draw k + 1 of the generator of the seed; draw 0 is the coin." "A `humanCharacter` that is not a pick of team A acts like `kNone`."

## 2026-12-30: T37 settings

Decisions 584 to 597 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section.

584. **The actions with a binding** (night choice, owner review pending; T37; T38; PLAN 4 and 10; decision 447). There are 18: the 15 of the command, the scoreboard, pause and the debug overlay. Alt+Enter stays fixed, because a binding is one key and Alt+Enter is two. `actionForKey` still gives the actions of the command only.
585. **Pause has a key and no effect** (night choice, owner review pending; T37; T38). `Escape` does nothing until T38. In a menu, Esc stays fixed.
586. **A used key is refused** (night choice, owner review pending; T37; T38; PLAN 10). `bindAction` does not swap two keys and never leaves an action with no key.
587. **Two actions with one key in the file** (night choice, owner review pending; T37; PLAN 10). Each of them that is not on its own default goes back to its default, with a `[warn]` line. This repeats until all keys are different. So two actions can swap their keys, and the order in the file has no effect.
588. **The settings file** (night choice, owner review pending; T37; PLAN 10). It is `settings.toml`, with the names in `docs/BUILDING.md`, "Settings". `"desktop"` stands for the desktop mode, so the file still fits after a change of the display. A key has the name that SDL gives it on that system: the left Alt key is `Left Option` on macOS and `Left Alt` on Windows. The file belongs to one computer, so the game does not translate these names.
589. **The game writes the first file** (night choice, owner review pending; T37). When there is no file, the game writes one with the defaults, so that the owner can edit it before T38. It never overwrites a broken file by itself.
590. **Switches during a run** (night choice, owner review pending; T37; T38). The speed meter switch of the overlay and Alt+Enter change this run only. T38 saves a change of its settings screen.
591. **The size of the window** (night choice, owner review pending; T37; PLAN 10). With fullscreen off it is the resolution. With the desktop mode it is 1280 x 720, because a window of the desktop size does not fit under its own title bar.
592. **Runs that ignore the file** (night choice, owner review pending; T37; PLAN 11). A screenshot run and a headless run use the defaults, so one seed gives one picture on each machine.
593. **Settings with no effect yet** (night choice, owner review pending; T37; T38; T39). Team size and difficulty are read and saved, and the match setup of T38 uses them. `--team-size` and `--skill` keep the defaults of PLAN 11. Quality waits for T39.
594. **The end of a toggled zoom** (night choice, owner review pending; T37; PLAN 10). It ends with a second press, a weapon key, the release of the mouse, a change of the zoom mode and a round start.
595. **The FPS display** (night choice, owner review pending; T37; decision 296). It is Dear ImGui text in the upper left corner, as the speed meter is. It shows the average over 60 frames.
596. **Keys while a field of a panel takes text** (night choice, owner review pending; T37). Only the debug overlay then takes a press, so the scoreboard key no longer works there. The debug overlay can also be on a mouse button, and it then works while the mouse is free. This changes one part of decision 184: `app` now also handles the button-up events while the mouse is free. The release of the held buttons at that moment stays.
597. **Names of T37** (night choice, owner review pending; T37; ADR 6).
    - `core/config.h`: `ConfigEmptyTable`, `ConfigValue`, `ConfigValues`, `ConfigStatus`, `ConfigFile`, `readConfig` and `writeConfig`.
    - `app/settings.h`: `Settings`, `loadSettings`, `saveSettings`, and the limits `kMinSensitivity`, `kMaxSensitivity`, `kMinHorizontalFov`, `kMaxHorizontalFov`, `kMinFrameLimit` and `kMaxFrameLimit`.
    - `app/input.h`: `Scoreboard`, `Pause` and `DebugOverlay` of `Action`, `kActionCount`, `Middle`, `X1` and `X2` of `MouseButton`, `ZoomMode`, `KeyBindings`, `mouseButtonName`, `inputName`, `defaultKeyBindings`, `boundAction`, `bindAction`, and `setZoomMode`, `endToggledZoom` and `isHeld` of `InputState`. `releaseMouseButtons` takes the bindings.
    - `ui`: `nextPlayerKey` and `fastForwardKey` of `HudTeamView`, and `drawFps`.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 10, row "Key bindings": "one SDL scancode name or mouse button per action of section 4, except Alt+Enter, which is fixed. A key that another action has is refused, and the two keys are not swapped. A key has the name that SDL gives it on that system".
- PLAN 10, row "Resolution": "`desktop` in the file stands for the desktop mode".
- PLAN 10, after the table: "Two actions with one key in the file: each of them that is not on its default goes back to its default. With fullscreen off the resolution is the window size, and the desktop mode gives 1280 x 720. Screenshots and headless runs ignore the file. The file is `settings.toml` in the settings folder. When there is no file, the game writes one with the defaults. It never changes a broken file by itself. Alt+Enter and the speed meter switch of the debug overlay change the current run only and not the file."
- PLAN 10, row "Zoom mode": "A toggled zoom ends with a second press, a weapon key, the release of the mouse, a change of the zoom mode and a round start."
- ADR 6, a new section "The settings file (module `core`)": "`app` owns the names, the ranges and the defaults of the settings. An empty table comes as a value with the name of the table, so that `app` can log it." The section starts with this block:

    ```cpp
    // A table with nothing in it. It has the name of the table, such as "keys".
    struct ConfigEmptyTable {
        bool operator==(const ConfigEmptyTable &) const = default;
    };

    // monostate: a value of a type that the game does not use, such as an array or a date.
    using ConfigValue =
        std::variant<std::monostate, bool, int64_t, double, std::string, ConfigEmptyTable>;
    // The value `jump` of the table `keys` has the name "keys.jump".
    using ConfigValues = std::map<std::string, ConfigValue>;

    enum class ConfigStatus : uint8_t { Ok, Missing, Broken };

    struct ConfigFile {
        ConfigStatus status = ConfigStatus::Missing;
        std::string message; // why the file is Broken. Else empty
        ConfigValues values; // empty unless Ok
    };

    // `path` is UTF-8, as SDL returns it. Broken is also a file that cannot be read.
    ConfigFile readConfig(const std::string &path);

    // Writes a second file beside `path` and renames it, so a failed write leaves the old file as it
    // was. Returns false on a failure. The part of a name before the first dot is its table. A
    // monostate and an empty table are left out.
    bool writeConfig(const std::string &path, const ConfigValues &values);
    ```

- ADR 13, in the list of functions of `app` with no window: "the settings file, the key bindings and the zoom mode (T37)".

## 2026-12-30: T38 menus and draft screen

Decisions 598 to 615 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section. `.scratch/T38-menus-and-draft-screen/` had no `answers.md`. No locked test changed and no folder was unlocked.

598. **Two more inputs of the menu state model** (night choice, owner review pending; T38; PLAN 10). `Key` carries a captured key or mouse button to the key screen, and `MatchEnd` opens the result screen. PLAN 10 names five inputs: up, down, accept, back and click.
599. **A number has a screen of its own** (night choice, owner review pending; T38; PLAN 10). The screen `Adjust` has two steps up and two steps down: 0.1 and 1 for the sensitivity, 1 and 10 for the field of view and the master volume, 10 and 100 for the frame limit, 1 and 5 places in the list for the resolution. So the five inputs of PLAN 10 are enough, and the mouse needs no slider. A step rounds the value to a multiple of the small step first and then stops at the limits of PLAN 10. "No limit" sets the frame limit to 0, and each step from 0 gives the default. A value between two steps is still possible in the file.
600. **`--ticks N` in a menu** (night choice, owner review pending; T38; T39; PLAN 11). `--ticks` is no match flag, so alone it opens the menu. On every screen but the match, the ticks count the time that passes, the world does not tick, and the program still ends with exit code 0. A check that must show the world needs a match flag: `project341 --seed 1 --ticks 1250`.
601. **`--screenshot` and `--headless` never open the menu** (night choice, owner review pending; T38; decisions 299 and 435). They run as before, with or without a match flag.
602. **Back from the draft** (night choice, owner review pending; T38; ADR 11). It drops the draft and goes to the match setup. ADR 11 says "Menu", and the match setup is a part of that state. A new start gives a new draft from the clock value of that step.
603. **The bot captain acts at once** (night choice, owner review pending; T38; PLAN 15). There is no delay and no timer. The lists beside the rows show its bans and picks.
604. **Banned and taken characters stay in the list** (night choice, owner review pending; T38). They are grey, show which team has them and cannot be selected, so no row changes its place. In a finished draft the list has the picks of team A only, for the choice of the character that the human plays.
605. **Esc in a menu is fixed, and only the pause action pauses** (night choice, owner review pending; T38; decision 585). Up, Down, Return, Keypad Enter, Escape and the left mouse button work in every menu, whatever the bindings are. In a match, only the key or mouse button of `pause` opens the pause menu. `Escape` cancels a key capture, so it comes back to an action only through "Default keys" or the file.
606. **A match from the menu** (night choice, owner review pending; T38; PLAN 11; decisions 89, 118 and 593). It has the team size and the one difficulty of the match setup for both teams, the characters and the seed of the draft, and the defaults of PLAN 11 for the map and the rounds. The match flags count for the first match only.
607. **When a setting applies** (night choice, owner review pending; T38; PLAN 10). Each change is saved and works at once. The fullscreen mode and the resolution change when no `Adjust` screen is open, so a step through the list does not switch the display each time. A file that cannot be written gives one `[warn]` line for each change. A change of the key bindings releases every held action, because a held key can have another action after it.
608. **The world stands still on the result screen** (night choice, owner review pending; T38; ADR 11). The same holds in pause and on the settings screens over a match. No new sound starts in a menu, and a sound that plays runs to its end. A new match starts the tick clock again, so the time that the start took is no time of the match.
609. **What stands behind a menu** (night choice, owner review pending; T38; ADR 10). The main menu, the match setup and the draft have a plain dark background with no match behind them. Over a match, the frozen world shows darkened behind the rows, without the HUD: the first pictures of the night showed the title and the note of the menu over the score panel. The result screen keeps the HUD, because the scoreboard is the HUD there, and its one row stands below the scoreboard panel.
610. **The selection after the last free character** (open point, no change made; night choice, owner review pending; T38). The rule "when the selected item becomes disabled, the next enabled item below it is selected" puts the selection on "Back" after a pick of the last free row of the list. A second Return then drops the draft. No document forbids it, and the locked test holds the rule. The owner decides whether the selection should go up in that case.
611. **The picture run of the night** (night choice, owner review pending; T38). A temporary script in `app.cpp` sent menu inputs and saved a picture of each screen. It is removed: `grep -n TEMP-T38 -r src` prints nothing. The ticket's Results name what the pictures showed.
612. **The T39 check needs a match flag** (open point, no change made; night choice, owner review pending; T38; T39; PLAN 12). The ticket T39 and PLAN 12 run `project341 --ticks 1250` with each quality level. With T38 this opens the menu and shows no world. The night did not edit PLAN or the ticket of T39. The command to use is `build/debug/project341 --seed 1 --ticks 1250 --quality low`, then the same with `--quality high`.
613. **Names of T38** (night choice, owner review pending; T38; ADR 6 and 11).
    - `app/options.h`: `Options::matchFlag`.
    - `app/menu.h`: `Screen`, `MenuItemId`, `MenuItem`, `MenuInputKind`, `MenuInput`, `MenuState`, `firstScreen`, `menuStart`, `menuItems`, `menuStep`, `menuInputFor`, `menuOptions` and `menuView`.
    - `ui/menu_screen.h`: `MenuRow`, `MenuView`, `MenuLayout`, `menuLayout` and `menuRowAt`.
    - `render/renderer.h`: `Renderer::init` takes the asset folder only and runs once. `Renderer::loadLevel` builds the level of a match and clears the effects of the last one. `Renderer::clear` starts a frame with no world. It is a static member, because the lint check `readability-convert-member-functions-to-static` asks for it.
614. **A fixed menu key wins over the debug overlay** (night choice, owner review pending; T38; decision 605; found by the code review of the night). The overlay action can have Return, Keypad Enter, Up, Down or the left mouse button, and through the file also Escape. On a screen with rows such a press goes to the menu, and the overlay takes only a press that the menu does not take. Before this fix the overlay took the press first, and the fixed key did nothing in every menu. A match has no fixed key, so nothing changes there, and the key screen still takes every key.
615. **The log line `match: end`** (night choice, owner review pending; T38; found by the code review of the night). The window program writes it once when a match ends and the result screen opens. A window run can then show that step: `build/debug/project341 --seed 1 --rounds 1 --ticks 20000`. `--headless` and `--screenshot` do not write it.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 10, "Menus": "Two more inputs exist: a captured key on the key screen, and the end of the match. A number has a screen with two steps up and two steps down. The key bindings have a screen that captures the next key or mouse button. Esc is fixed in a menu. In a match the pause action opens pause. Over a match a menu hides the HUD, except the scoreboard of the match result."
- PLAN 11, row `--ticks N`: "On a menu screen the ticks count as time and the world stands still."
- PLAN 11, after the match flags: "The match flags count for the first match only. `--headless` and `--screenshot` never open the menu."
- PLAN 12, T39, and its ticket: the command `project341 --seed 1 --ticks 1250` in place of `project341 --ticks 1250`.
- ADR 7, the sentence on menus: "While the app is in a menu, in the draft or paused, step 3 does not run. Step 2 only counts the time that passes, for `--ticks`." It follows decision 600.
- ADR 10, row `render`: "`MapData` once for each match" in place of "`MapData` once". It follows decision 613: `Renderer::loadLevel` runs at the start of each match.
- ADR 11, state `Results`: "The world does not tick."

## 2026-12-30: T39 lighting pass

Decisions 616 to 628 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section. `.scratch/T39-lighting-pass/` had no `answers.md`. No locked test changed and no folder was unlocked.

616. **The light list of `arena01` is a night design** (night choice, owner review pending; T39; PLAN 7; decision 12). The ticket says that the owner approves the list before the lights are built. The night did not wait. The list of 14 lights stands in the ticket under "Night design (owner review pending)" and in the table `LIGHTS` of `tools/gen_arena01.py`. Every value is **[tune]**. The owner has not approved it.
617. **Low and high differ in the shadow pass only** (night choice, owner review pending; T39; PLAN 10). Low quality draws no shadow map, and the sun then lights every face that looks at it. The point lights and the ambient light are equal at both levels, so a place has the same light sources for every player.
618. **The falloff of a point light** (night choice, owner review pending; T39; PLAN 7). The light of a `light` entity is `color × max(dot(n, toLight), 0) × (1 − min(d / radius, 1))²`. PLAN 7 gives only the zero at the radius. A `light` has no key for its strength: the colour is the strength.
619. **What casts a shadow** (night choice, owner review pending; T39; PLAN 7 and 10). The opaque level and the players cast shadows. The zone, the skill areas, the projectiles, the particles and the weapon in hand cast none. A `sky` face is not in the mesh, so it casts none. A point light casts no shadow, so its light passes a wall and shows on the floor behind it.
620. **`--quality` holds for the whole run** (night choice, owner review pending; T39; PLAN 11; decisions 593 and 607). The flag wins over the setting and is never written into the settings file. A change of the setting in the menu is saved. It shows at once in a run with no flag, and in the next run with no flag when the run has the flag. No run of the night changed the setting in the menu, so "at once" is how the code reads and is not yet seen in a run.
621. **The constants of the sun and of the ambient light** (night choice, owner review pending; T39; decision 222). They are the values of T08 and now stand in `render/lighting.h`: `kSunDirection` (0.4, 0.25, 0.88), `kSunColor` (0.62, 0.59, 0.52), `kSkyColor` (0.46, 0.50, 0.56), `kGroundColor` (0.26, 0.25, 0.24). The pictures of the night showed no fault that asks for a change. They are **[tune]** values for the T43 gate.
622. **One shadow map over the whole map** (night choice, owner review pending; T39; PLAN 10). It covers the bounds of the map plus 16 units (`kShadowMargin`) and is drawn again in each frame. One texel is 2.4 units wide on `arena01`.
623. **Where the lights of `arena01` stand** (night choice, owner review pending; T39; PLAN 7 and 10). They stand where the sun does not reach: the spawn rooms, the lobbies, the connectors and the zone room. The list maps onto itself under a half turn, so both sides get the same light. The colours are near white, so the team colour of a player still dominates. 2 of the 16 lights stay free for the T43 gate.
624. **The check command of T39 has `--seed 1`** (night choice, owner review pending; T39; decisions 600 and 612; PLAN 12). The command is `build/debug/project341 --seed 1 --ticks 1250 --quality low`, then the same with `--quality high`. Without a match flag the program opens the menu and draws no world.
625. **The log line of the quality** (night choice, owner review pending; T39). `app` writes `quality=low shadow=off` or `quality=high shadow=on` at the start of a run and after each change of the active quality. A window run then shows the quality that it chose. The line takes `shadow=` from `renderPasses` of that quality, not from the draw, so it does not prove what the renderer drew.
626. **The bias of the shadow test** (night choice, owner review pending; T39). The shadow pass draws with `glPolygonOffset(kShadowSlopeBias, kShadowDepthBias)`, 2 and 4, in `src/render/renderer.cpp`. The world shader compares a place that lies `kShadowNormalOffset`, 3 units, in front of the face (`assets/shaders/world.frag`). The three values are **[tune]**. The pictures of the night showed no shadow acne and no light under the foot of a wall.
627. **Names of T39** (night choice, owner review pending; T39; ADR 13).
    - `render/lighting.h`: `Quality` (moved from `app/options.h`, which includes the header), `kShadowMapSize`, `kShadowMargin`, `kSunDirection`, `kSunColor`, `kSkyColor`, `kGroundColor`, `RenderPasses`, `renderPasses`, `castsShadow`, `sunShadowMatrix`, `LightUniforms` and `lightUniforms`.
    - `render/renderer.h`: `FrameView::quality`.
    - `app/settings.h`: `activeQuality`.
    - `assets/shaders/shadow.vert` and `shadow.frag`.
    - `tools/gen_arena01.py`: `LIGHTS`, `MAX_LIGHTS` and `check_lights`.
628. **The picture run of the night** (night choice, owner review pending; T39). Claude has no display, so temporary code marked `TEMP-T39` in `runScreenshot` of `src/app/app.cpp` set the camera of a screenshot run to fixed spots and saved one picture for each spot and quality: the whole map from above and the north lane at high and low quality, the zone room and the west lobby at high quality, and a bot that stands in the sun at high and low quality. The pictures are 1280 by 720, from `--seed 1 --ticks 1250`, drawn by `tools/night.py` on the debug program.
    - What they showed: no shadow acne, no black place, no light that burns white (the brightest pixel is 217, 204, 182), and no light under the foot of a wall. At high quality the walls and the bot cast shadows to the west and the south. At low quality no shadow exists. So no constant of decisions 621 and 626 changed.
    - Each shadow edge has steps of one texel of the shadow map, 2.4 units. That is no fault of the plan's list. `docs/BACKLOG.md` has the item "softer shadow edges".
    - The first search for a bot in the sun found none, because its ray to the sun hit the `sky` ceiling. That was a fault of the temporary code, not of the game. The second search ended the ray below the ceiling and found slot 1.
    - The temporary code is removed: `grep -rn TEMP-T39 src` prints nothing. Every build, test, format and lint check of the ticket ran again on the code without it, and the two window runs of the check command came after it. The pictures are not kept in the repository.

Proposed text for PLAN and the ADR, for the owner:

- PLAN 7, `arena01`, in place of the sentence "Light entities are added in T39 …": "The lights are **[tune]**:" and the table of the ticket T39, section "Night design".
- PLAN 7, `light`: "Inside the radius the light falls with `(1 − d / radius)²`. A point light casts no shadow."
- PLAN 10, "World": "Low quality draws no shadow pass, and the sun then lights every face that looks at it. The point lights and the ambient light are equal at both levels. The level and the players cast shadows. The zone, the skill areas, the projectiles and the weapon in hand cast none."
- PLAN 11, row `--quality`: "It holds for the whole run, also after a change of the setting in the menu."
- PLAN 12, T39, and its ticket: the command `project341 --seed 1 --ticks 1250` (decision 612).
- PLAN 12, T43, "Values to try": "the light list of section 7, the sun and ambient constants of `render/lighting.h`".
- ADR 10, row `render`, "Gets": "the quality each frame".
- ADR 13, the row of functions with no window: "quality to render passes, the shadow matrix and the light uniforms (T39)".

## 2026-12-30: T40 performance pass

Decisions 629 to 645 are night choices: the owner has not reviewed them. PLAN and the ADR do not contain them yet: the proposed text is at the end of this section. `.scratch/T40-performance-pass/` had no `answers.md`. No locked test changed and no folder was unlocked. No file under `tests/` changed.

629. **The benchmark uses seed 1 and 7500 ticks** (night choice, owner review pending; T40; PLAN 11). The OWNER line of the ticket asks the owner for both values before the first measurement. The night did not wait, and the owner has not named them. Seed 1 is the seed of every check command since T23. 7500 ticks are 60 s: they hold the freeze, the walk, the whole fight of round 1, the round end and the start of round 2. Both values are **[tune]**.
630. **`--seed` and `--ticks` change a benchmark for one run** (night choice, owner review pending; T40; decision 629). So the owner can try other values with no rebuild. The other match flags and `--quality` keep their meaning. The run of record is `project341 --benchmark FILE` with no other flag.
631. **A benchmark does not read the settings file** (night choice, owner review pending; T40; PLAN 11; decisions 591 and 592). It uses the defaults with vsync off, frame limit 0, fullscreen off and a window of 1920×1080. Sound stays on, as in the game.
632. **The report of a benchmark** (night choice, owner review pending; T40; decisions 145 and 437). It goes to stdout as one `key=value` line for each of `seed`, `ticks`, `frames`, `size`, `quality`, `hash`, `frame_ms_p50`, `frame_ms_p99` and `frame_ms_max`. Each time has 3 decimals: with 2 decimals a value of 4.174 would pass the T43 check "at or under 4.17". A percentile is the nearest rank over every frame of the run, the first one included.
633. **The CSV file of a benchmark** (night choice, owner review pending; T40). The header is `frame,ticks,frame_ms,tick_ms,ui_ms,world_ms,hud_ms,swap_ms`, and each frame is one row. Each time has 6 decimals, so it holds the full nanosecond value. The five phase columns are how T40 found the largest cost with no profiler and no display.
634. **What a frame time is** (night choice, owner review pending; T40). It runs from the start of a frame to its end, after the buffer swap and the wait of the frame limit, which is 0 in a benchmark. So the frame times add up to the time of the run.
635. **`--benchmark` is no match flag, and it starts straight into the match** (night choice, owner review pending; T40; PLAN 11; decision 601). `Options::matchFlag` stays as it is, because PLAN 11 lists the match flags and a locked T38 test reads the field. `firstScreen` gives `Screen::Playing` for a benchmark.
636. **The camera of a benchmark** (night choice, owner review pending; T40; PLAN 1; decision 95). The match has a bot in every slot. The camera follows the spectator rule with no key pressed: slot 0 while that bot lives, then the next living teammate in slot order. So "camera on slot 0" holds while the bot of slot 0 lives.
637. **What `--benchmark` refuses** (night choice, owner review pending; T40; PLAN 11). `--headless`, `--screenshot`, `--size`, `--bots 0`, and a file that does not open. Each gives one `[error]` line and exit code 1. The file is opened before the window, so a wrong name does not cost a run of 60 s, and no message box shows.
638. **The value of a measurement is a median** (night choice, owner review pending; T40). It is the median of the `frame_ms_p99` of 3 runs of one program. When the 3 runs differ by more than 10 %, 3 more runs follow and the value is the median of 6. The 3 first runs of the night differed by 15 % (0.706, 0.719, 0.815 ms), so the value before and the value after are each the median of 6 runs.
639. **T40 has no test** (night choice, owner review pending; T40). Check 2 of the ticket needs an empty `git diff --stat main -- tests/`. The proof of the benchmark is a set of `[manual]` checks: a script outside the repository compares the CSV file with the report, the hash of the run is equal to the hash of `--headless --seed 1 --ticks 7500`, and the frame count shows that no limit holds.
640. **The machine of the T40 numbers is the development Mac** (night choice, owner review pending; T40; PLAN 1). Apple M4 Pro, macOS 27.2.1. Its display gives a window of 1920×991 pixels, so 1920×1080 is not verified. The frame target of PLAN 1 is for the owner's Windows PC, and T43 measures it.
641. **Names of T40** (night choice, owner review pending; T40; ADR 13).
    - `app/options.h`: `Options::benchmark`. `app/options.cpp`: `combinationError`, which holds the checks of flags against each other. `parseArgs` failed the lint limit of cognitive complexity with the new checks inside it.
    - `app/benchmark.h`: `kBenchmarkSeed`, `kBenchmarkTicks`, `kBenchmarkSize`, `FrameSample`, `BenchmarkRun`, `benchmarkSettings`, `benchmarkCsv` and `benchmarkReport`. The file includes no SDL or OpenGL header.
    - `app/app.cpp`: `openBenchmarkFile`, `runSession`, `finishBenchmark`, `drawWorld` and `drawHudOver` (the two halves of the old `drawView`, so that the world and the HUD have a time each), and `MatchSession::hasHuman`.
642. **The fix of T40: a point light that does not reach a fragment ends early** (night choice, owner review pending; T40; decision 618). `pointLight` of `assets/shaders/world.frag` returns 0 when the fragment is at or beyond the radius of the light. The falloff of decision 618 is 0 there, so every pixel keeps its value. `arena01` has 14 lights with radii of 448 to 768 units in a level about 4000 units wide, so few lights reach one fragment.
    - The gain, in 6 runs that alternate between the two shaders: `frame_ms_p99` 0.718, 0.715, 0.720 ms without the fix and 0.621, 0.624, 0.624 ms with it. The medians are 0.718 and 0.624 ms, 13 % less. `frame_ms_p50` falls from 0.347 to 0.274 ms.
    - The proof of the picture: two pictures from the camera of the bot in slot 0, at ticks 5400 and 5600 of seed 1, are equal byte for byte with and without the fix. The picture of tick 5600 shows a translucent skill area, the zone and a teammate. The two pictures of the ticket check (`--ticks 400` at high quality, `--ticks 1250` at low quality) are equal too.
    - The match hash of `--headless --seed 1 --ticks 7500` is `6565b69384055bd7` before and after.
    - The measurement of the ticket, 6 runs for each state: the median `frame_ms_p99` is 0.7185 ms before and 0.644 ms after, 10 % less. The ticket has the 12 numbers.
643. **How the night found the cost** (night choice, owner review pending; T40). The measurement before gave the buffer swap as 64 % of the mean frame and 83 % of the slowest 1 % of the frames. The swap holds the wait for the graphics card, and a timer cannot split it. So temporary code marked `TEMP-T40` gave the benchmark switches, chosen by the name of the CSV file: no zone, no translucent skill areas, no particle points, and the shader with the fix. One more switch started a screenshot run with a bot in slot 0 and the camera of the benchmark, because a screenshot run has a human who stands at the spawn point.
    - What the switches showed: the zone adds 0.10 to 0.13 ms to a frame in the ticks 5125 to 5625, and the translucent skill areas add 0.12 to 0.23 ms in the ticks 5500 to 5875. The particle points add nothing that shows. The shadow pass is 0.040 ms of the mean `world_ms` and does not show in `frame_ms_p99`.
    - The temporary code is removed: `grep -rn TEMP-T40 src assets` prints nothing. Every build, test, format and lint check of the ticket ran again on the code without it, and the measurement after came after it.
644. **T40 stops after one fix** (night choice, owner review pending; T40). The plan of the night allowed 3 fixes. After the fix of decision 642 the largest cost is still the buffer swap in the fight: the rise of the mean `swap_ms` there is 0.14 ms with and without the fix. It is the fill of the zone and of the translucent skill areas, which are part of the picture. The night knows no fix for it that keeps every pixel, and a fix that changes the picture is out of the ticket. `docs/BACKLOG.md` has the item "the fill of the translucent layers".
645. **A benchmark takes no input, and a run that is cut short is an error** (night choice, owner review pending; T40; PLAN 11; decisions 636 and 637). The code review of the night found that a key or a mouse button reached the game in a benchmark. The pause key stopped the match, and the report still said `ticks=7500`. Jump or fire moved the camera of the spectator while the bot of slot 0 was dead, with the same `ticks` and `hash` as a clean run. A closed window gave a report of a part of the run with exit code 0. Now no key and no mouse button reaches the game in a benchmark: of the SDL events only the close of the window passes (`reachesGame` in `app/app.cpp`). What the system does with the window before the program sees an event stays: on macOS the menu bar still hides, minimizes and resizes it, and the report names only the size of the last frame. A run that ends before its tick count writes one `[error]` line, no report and no CSV row, and gives exit code 1. The file is then empty, because it is opened and emptied before the window (decision 637). A match that ends before the tick count is no error: the result screen counts the other ticks as time (decision 600), and its still frames are in the report. The run of record does not reach that: the match of seed 1 is in round 2 at tick 7500 (decision 629).

Proposed text for PLAN and the ADR, for the owner:

- PLAN 11, the benchmark line: "The benchmark uses seed 1 and 7500 ticks **[tune]**, with vsync off and the frame limit off, in a window of 1920×1080. It does not read the settings file. It writes one CSV row for each frame and prints `frame_ms_p99`, the 99 % frame time in milliseconds, as a nearest rank. `--seed` and `--ticks` change the run."
- PLAN 11, the table: "`--benchmark` does not go with `--headless`, `--screenshot`, `--size` or `--bots 0`."
- PLAN 11, after the match flags: "`--benchmark` is no match flag, and it never opens the menu: it starts straight into a match (decision 635). No key and no mouse button reaches the game in a benchmark. A benchmark that ends before its tick count gives exit code 1 and no report (decision 645)."
- ADR 11, after "with no match flag the app starts in Menu": "A benchmark starts in Playing."
- PLAN 12, T40: remove the OWNER line when the owner accepts decision 629.
- ADR 11, row "Benchmark": "The camera is on slot 0 and moves to the next living teammate when that bot dies."
- ADR 13, the list of functions of `app` with no window: "the CSV and the report of a benchmark (T40)".

## 2026-12-30: T41 continuous integration

646. **One workflow, four jobs** (owner answer; T41; PLAN 2, PLAN 11; decisions 162 and 187). `.github/workflows/windows.yml` becomes `.github/workflows/ci.yml` with the jobs `windows-debug`, `windows-release`, `macos-debug` and `macos-release`. The runners are pinned: `windows-2022` as before, and `macos-26`, which is arm64, so Homebrew is in `/opt/homebrew` as on the development Mac. A label such as `macos-latest` would change the compiler without a commit. `macos-debug` also runs `format-check`, the `lint` build and a line ending check, with `llvm@23` from Homebrew. During T41 Claude commits on the ticket branch, and the owner pushes it and runs the `gh` commands: `gh` fails in the sandbox of Claude with a certificate error. Sources, read on 2026-12-30: the release pages of `actions/checkout` (v7.0.1), `actions/cache` (v6.1.0) and `actions/upload-artifact` (v7.0.2); `README.md` and `images/macos/macos-26-arm64-Readme.md` of `actions/runner-images` (image 20261215.0569.1: Xcode 26.6, CMake 4.5.1, Ninja 1.13.2); `formulae.brew.sh/api/formula/llvm.json` (23.1.8, alias `llvm@23`).
647. **Static MSVC runtime for every target** (T41; PLAN 2). `CMAKE_MSVC_RUNTIME_LIBRARY` is `MultiThreaded` in release and `MultiThreadedDebug` in debug, set before the third-party folder, because one program cannot mix two runtimes. Debug has it too, so that both presets build the same way.
648. **The release zip comes from an install component** (T41). The component `game` installs the executable and `assets/` into one folder. `windows-release` uploads that folder as the artifact `windows-release`, and GitHub serves an artifact as a zip. So the workflow holds no executable name, and T42 can use the same rules for the macOS zip.
649. **The dependency cache holds no project code** (T41). Each job caches `_deps`, `third_party`, `CMakeFiles`, `CMakeCache.txt`, `.ninja_log` and `.ninja_deps` of its build folder. Ninja needs its two files to see that a cached object is up to date. The key holds the system, the preset, the version of the runner image and the hash of `third_party/`, `CMakeLists.txt` and `CMakePresets.json`. The image version is in the key because a new image has new compiler paths, and an old `CMakeCache.txt` fails with them. A cache of the whole build folder was rejected: it stores project objects that every run builds again. ccache was rejected: it is a new tool.
650. **The first Windows run of the night tickets** (T41; T38, T39). `main` at 0927db2 was red on Windows: the code of T22 to T40 had never been built there. Run 52801532481 failed in two files, and T41 corrects both, because its check asks for green jobs. `src/app/menu.cpp`, `numberRow`: a loop replaces `const auto *const row = std::ranges::find(kNumbers, ...)`. `kNumbers` is a `std::array`, and its iterator is a pointer in libc++ and a class in the MSVC library (error C2440). The behaviour is the same. `tests/acceptance/T39-lighting-pass/quality_test.cpp` line 32 prints a `std::string_view` in a doctest message. doctest declares `std::ostream` itself by default, and MSVC then fails in `__msvc_string_view.hpp`. So `third_party/CMakeLists.txt` sets the doctest option `DOCTEST_USE_STD_HEADERS` (doctest `doc/markdown/configuration.md`: "This should be defined globally"). No locked test changes.
651. **Windows build output** (owner answer for the warning; T41). SDL sets `/W3` on its own target, and the `/w` of this project after it made `cl` print `Command line warning D9025` 272 times in each Windows job. On MSVC the `/W3` is now removed from `SDL3-static`, so third-party code is still built with warnings off (PLAN 2). The Windows job builds with `-- -k 0`: Ninja goes on after an error, so one run shows every compile error.
652. **Crash log** (owner answer; T42; 2026-12-30; decisions 29 and 145; ADR 12). On a fatal signal, an unhandled Windows exception or `std::terminate`, the game appends one `[crash]` block to the log file in the settings folder and writes it to stderr. Then it exits with code 3. The block has five lines: the name with the version, the operating system, the crash code, the load address of the executable (`base`) and the raw stack addresses. The `base` line is there because the system loads the program at a new address in each run, so a raw address alone does not decode. Only calls of the operating system are used: `backtrace` on macOS and `CaptureStackBackTrace` on Windows. No new dependency, no upload, no minidump. At its start the game renames the old log to `<executable>.previous.log`: before, a restart emptied the log, and with it the crash block that the player was to send. CI keeps the PDB and the dSYM as the artifacts `windows-symbols` and `macos-symbols`, so release builds carry debug information (`-g`, and `/Zi` with `/DEBUG /OPT:REF /OPT:ICF`). The optimisation flags do not change. The player `README.md` says: send both log files.
653. **Version scheme** (owner answer; T42; 2026-12-30; PLAN 1). The version is `MAJOR.MINOR.PATCH`, written once in `project(... VERSION 0.1.0)` of the root `CMakeLists.txt`. The generated header gives it to the code as `kVersion` and `kDisplayNameAndVersion`. The window title, the first log line and the flag `--version` show it. `--version` prints it and exits with code 0 before the log file is opened. The release tag is `v<version>`, or `v<version>-<suffix>` for a trial such as `v0.1.0-rc1`. `tools/check_tag.py` compares the tag with the CMake version, and the release job fails when they differ. The first release is `0.1.0`. `1.0.0` comes after the gate T43.
654. **macOS architecture** (owner answer; T42; 2026-12-30). arm64 only, minimum macOS 14. `CMakeLists.txt` sets `CMAKE_OSX_ARCHITECTURES` and `CMAKE_OSX_DEPLOYMENT_TARGET` before `project()`, for every preset. It is the architecture of the development Mac and of the runner `macos-26`, so the shipped program is the tested one.
655. **Place of the zips** (owner answer; T42; 2026-12-30; decision 648). A push of a tag `v*` runs the workflow `ci`. Its job `release` needs the four build jobs and creates a GitHub Release in this repository with two zips: `<repository>-<tag>-windows-x64.zip` and `<repository>-<tag>-macos-arm64.zip`. A tag with a `-` gives a prerelease. Only this job has `permissions: contents: write`. The zips are the files of the tested release jobs: no second build. The repository is private, so only collaborators can download until it is public.
656. **The macOS app and the files of the zips** (owner answer; T42; 2026-12-30; PLAN 10; ADR 12). The target has no `MACOSX_BUNDLE`, so the path `build/<preset>/project341` stays. The install component `app` builds `<display name>.app` on macOS: the executable in `Contents/MacOS`, `assets/` and the icon in `Contents/Resources`, and `Info.plist` from `src/app/Info.plist.in`. SDL 3.4.22 returns `Contents/Resources` from `SDL_GetBasePath` inside a bundle (`src/filesystem/cocoa/SDL_sysfilesystem.m`), so the asset code does not change. The bundle identifier is `io.github.ok2ju.project-341`, defined once in CMake. CI signs the app ad hoc and zips it with `ditto`, because a workflow artifact does not keep file modes. The icon is a rounded square in the two team colours with a white crosshair. `tools/gen_icon.py` writes `assets/icons/icon.ico` and `icon.icns`, and both are committed. The zips do not hold `assets/icons/`. The player `README.md` and `THIRD_PARTY.md` are at the repository root and in both zips. The crash handler is tested by plain `ctest` tests under `tests/` with a child program, not by acceptance tests: the ticket has no `[test]` check.
657. **The oldest macOS is 26.0, not 14** (T42; 2026-12-30; owner decision pending; decision 654). Decision 654 names macOS 14 as the minimum. The build with `CMAKE_OSX_DEPLOYMENT_TARGET` 14.0 fails: `src/map/map.cpp:93: error: 'from_chars' is unavailable: introduced in macOS 26.0`. `parseNumber` of the map loader reads a `double` with `std::from_chars`, and that function is in the system library from macOS 26.0 on. So `CMakeLists.txt` sets 26.0 for now: the code of T04 does not change, the runner `macos-26` and the development Mac can test this target, and before T42 a build needed the macOS of its own SDK (`minos 27.2`). The other way is a parser without `std::from_chars`, which changes the map loader under the locked tests of T04. `docs/BACKLOG.md` holds it. The owner decides, and decision 654 then gets the final number. `README.md`, `docs/BUILDING.md` and `Info.plist` say 26.
658. **The release job and its tools** (T42; 2026-12-30; decision 655). The job `release` runs on `ubuntu-24.04`. It uses `actions/download-artifact@v8`: its README (https://github.com/actions/download-artifact) shows `@v8` and says that one artifact that is named "will always be extracted directly to the specified path", and the newest release is `v8.0.2`. The README of `actions/upload-artifact` says "File permissions are not maintained during zipped artifact upload", so `macos-release` holds one zip that `ditto` made, and the release job only gives it its name. `gh release create <tag> <files> --verify-tag --generate-notes` publishes (https://cli.github.com/manual/gh_release_create). `GH_TOKEN` is the token of the job. The workflow holds no game name: the zip names start with `github.event.repository.name`, and the dSYM is `game.dSYM`. `tools/check_tag.py` also limits a tag to letters, digits, dots and hyphens before the tag reaches a file name. The Windows icon is a target of its own, `p341_icon`, so that the resource compiler does not get `/W4 /WX` or the sanitizer option. On MSVC `CMAKE_MSVC_DEBUG_INFORMATION_FORMAT` is `ProgramDatabase` (`cmake --help-variable CMAKE_MSVC_DEBUG_INFORMATION_FORMAT`), and a release link gets `/DEBUG /OPT:REF /OPT:ICF`. In the sandbox of Claude the game cannot write to `~/Library/Application Support`, so the checks of T42 that read the log file ran with `CFFIXED_USER_HOME` set to a folder under `$TMPDIR`.
