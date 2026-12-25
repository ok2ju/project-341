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

34. **CI at the end** (T01, T06, T16, T20, T21). The GitHub repository is private for now. The CI ticket moves to Milestone 5: it depends on T19, and T21 depends on it. Until T20 is done there is no CI. Every check runs on the development Mac, and the owner builds on Windows by hand, so each ticket's results say that Windows was not verified. T01 writes `docs/BUILDING.md` with the prerequisites and commands for both systems, and gets an `OWNER` line for the first Windows build. T06 no longer depends on T20; its Windows check uses a release build that the owner makes. T16 writes the match check as a `slow` test, and T20 runs it in CI. This replaces the public repository in answer 15, the T20 dependency in answer 8, the release zip in answer 26 and the CI job in answers 5 and 13. `CLAUDE.md`, PLAN 2, 11, 12.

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
50. **Draft result.** The draft result is 10 character IDs in `MatchConfig`. The draft is a pure function: seed, roster and weights in; bans and picks out. The screen in `app` only displays and collects choices. Command line: `--chars-a` and `--chars-b`. When they are absent, a seeded auto-draft fills both teams.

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
    - The interior is about 4096 × 3072 × 640 `[tune]`. Spawn to zone is 2400–3000 units.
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
82. **Bot avoidance.** A bot sidesteps a teammate found by a short trace along the movement direction. A bot yields when it is inside the human's movement path. A team table of claimed positions keeps two bots from holding the same spot. The existing stuck handling is the last resort.
83. **Bot skill use.** Skill use is data. Each skill row names one bot trigger plus at most two thresholds. Movement triggers: `traverse`, `engage`, `escape`. Control triggers: `enemy_group`, `zone_deny`, `cover_retreat`. Protect triggers: `self_low`, `ally_low`, `fight_start`, `ally_in_fight`. One generic routine runs per decision tick: skill ready, trigger true, aim at the trigger's target, press the key. A lower difficulty uses skills less reliably, by a use chance drawn from the bot's generator. Design gate: a skill that no trigger describes does not ship in v1.
84. **Bot weapon use.** Weapon use is data. The weapon row has `botRangeMin` and `botRangeMax`. With the target inside the range the bot uses the signature weapon; otherwise it uses the base weapon. A bot stops before firing when the weapon's `spreadMove` exceeds a threshold; otherwise it fires while moving. Burst length and recoil compensation scale with the difficulty. A bot reloads when the magazine is empty, or when no enemy is visible and the magazine is under half. A bot zooms when the target is beyond a distance threshold and the bot stands still. Bots walk only as part of stopping to shoot.
85. **Bot routes.** Bots do not use skill-only routes or teammate boosts. Navigation links stay walk, jump, drop and jump pad.
86. **Team knowledge.** Every player knows the position, health and "in fight" state of living teammates. Enemy information is not shared between bots. There is no minimap.
87. **Sound and hearing.** A new `Footstep` event fires while a player is grounded above walk speed, one per fixed distance. Walking and crouching are silent. Skill use emits a sound event. Hearing radius per sound kind `[tune]`: weapon fire 800, footsteps and landing about 400. Hearing ignores walls. The position error of ±64 and the memory of 5 s stay. Beliefs clear at round start.
88. **Bot difficulty table.** The table keeps reaction, turn speed and aim error. New columns: head-aim share, recoil compensation, burst discipline and skill-use chance.

### Match setup, presentation and scope

89. **Team difficulty.** `MatchConfig` holds two difficulty values, one per team. The menu shows one "difficulty" 1–5 that sets both. Command line: `--skill K` sets both; `--skill-a K` and `--skill-b K` set them apart. This closes finding 23 (opponent skill). **The `MatchConfig` part is superseded by 118.**
90. **Team size and solo mode.** `teamSize` is 1–5, default 5, and is in the menu. `--bots 0` puts the human alone on the map: no rounds, no timer, no win check. **Extended by 114.**
91. **Spectating.** A dead human spectates a living teammate in first person. The fire key cycles; the default is the escort bot. A key fast-forwards the simulation at 4× until the round ends.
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
102. **Test isolation** (finding 18). A shared helper in `tests/support/` returns a neutral `MatchConfig`: freeze 0, zone never unlocks, no round limit, skills off. Every ticket that adds a `MatchConfig` field adds its neutral value there. Tests use fixture maps with only the entities they need, place players through `restoreState`, and read values from `state()`. One smoke test per milestone runs the real map and config. Any change to `tests/support/` is shown in review as its own item.
103. **Unlocking locked tests** (finding 18). Two reasons are valid: a broken test found when ship first compiles it, or a later ticket that changes a signature or rule by owner decision. Claude stops and reports the file, lines, reason and proposed diff. The owner approves and removes the deny rule. The change goes in its own commit that touches only that folder. The owner restores the rule. Each unlock is recorded in this file with the date, both ticket IDs and the reason. An asserted value changes only if the PLAN value behind it changed by owner answer. The `plan.md` of the causing ticket lists the affected locked tests under "Invalidates".
104. **Check tags** (findings 19, 20). Every acceptance check carries one tag. `[test]`: deterministic and headless, run by `ctest`, written first. `[manual]`: an objective result from a command, run by Claude and recorded in the ticket. `[owner]`: human judgement, the OWNER CHECK. The scenario skill receives `[test]` checks only. Timing checks are always `[manual]`: they live in test programs labelled `timing`; the debug and release presets exclude that label; one extra preset `timing` runs it in release; CI never runs it (decision 25 stays). A `[manual]` check must name a measurable pass condition; otherwise it is `[owner]`. A ticket with no `[test]` check skips the scenario step. This replaces the named exemptions for T01 and T20 in decision 32. Logic that can run headless is split out and tagged `[test]`.
105. **Gates** (findings 21, 35). Gates are dependencies, never prose. Each milestone ends with one gate ticket, and every ticket of the next milestone depends on it. OWNER CHECK appears only on gate tickets, about 8 in the project. Judgement inside a milestone is collected and judged at the gate in one play session. The OWNER line of the gate ticket includes the Windows build and test run. A gate ticket holds a checklist, the tuning values to try and the final `[tune]` numbers. After a failed check, `[tune]` changes happen inside the gate ticket and are recorded in this file. A behaviour change means a new ticket and a PLAN change by owner answer.
106. **Per-ticket sequence** (findings 3–6, 8–10, 22). `<ticket>` is always the full file name without `.md`. A ticket without `[test]` checks runs steps 1, 2, 5 and 7.
     1. Claude: confirm every dependency is `done`; `git switch -c <ticket>`.
     2. Claude: `/core:plan <ticket>` (explore runs first when `.scratch/<ticket>/notes.md` is missing). `plan.md` holds the interface section, one criterion for every rule in the ticket, its Read sections and each decision that names the ticket, a tag per check, the "Invalidates" list, a proposed worry line, and a last step "fill the ticket".
     3. Owner: `/core:write-test-scenarios <ticket>: <worry>`.
     4. Owner: review the tests, commit the tests only, add the deny rule `Edit(/tests/acceptance/<ticket>/**)`.
     5. Claude: `/core:ship <ticket>`. The first step declares the interface. The last step fills the ticket: the Test scenarios block from `.scratch/<ticket>/tests.md`, Command lines, Results including "Windows not verified", Status.
     6. Claude: `git diff <tests commit> -- tests/acceptance/<ticket>/`; the empty output goes into Results.
     7. Owner: review, commit, remove the deny rule, merge.
107. **Ticket format** (findings 33, 34). `Files expected to change` is dropped. `Do not` is kept only where PLAN 12 gives content. The scenario skill's proposal to cut tests above ten is declined; each table becomes one table-driven test.
108. **Findings folded into the rewrite.** These need no decision of their own: T01 "extend, never overwrite" (finding 13), the `slow` label per test case (14), Read lists (31), work that no ticket names (32).
109. **Spec holes** (findings 24–30). For findings 24 (stuck-event scenario), 25 (bot observables), 26 (settings ranges and key names), 29 (headless limits and report format) and 30 (trace edge cases, light colour format, names and colours, score fields, which path search the 1 ms limit measures), Claude writes a concrete answer into the new PLAN, marked `[draft]`, and lists every `[draft]` item in one table for the branch review. Each approved item becomes a numbered decision. Finding 27 (benchmark): PLAN states only a fixed seed, a fixed tick count, vsync off and frame limit off; the rest is the owner's call at the performance ticket. Finding 28 (release details) stays deferred to the release ticket, as in decision 29.

### Terms

110. **Skill and difficulty.** "Skill" means a character ability and nothing else. The bot level 1–5 is called "difficulty" in every document and in the code. The command line options keep their names: `--skill`, `--skill-a` and `--skill-b`.

## 2026-12-25: first PLAN drafts approved

The owner approved these drafts from the PLAN rewrite, and their `[draft]` marks are removed from PLAN. From here on, ticket IDs are the new ones of PLAN 12.

111. **Middle lane** (T04, T18). The middle lane of `arena01` is closed toward the spawn rooms. Players enter it through the four cross-connectors. A direct door would put the zone about 1700 units from a spawn, under the 2400 minimum of decision 74. The rest of the layout keeps its draft mark until the owner has seen it in TrenchBroom and in the game. PLAN 7.
112. **Lane points** (T04, T18, T21). New map entity `lane` with one key, `origin`: the floor midpoint of an outer lane. A map has 0 or 2 of them. Lane 0 and lane 2 are the outer lanes, in file order. Lane 1 is the middle lane, and its target is the zone. Bots and the balance test use the points; the simulation does not. PLAN 7.
113. **Map errors** (T04, T06). `loadMap` accepts 0 to 5 spawn points per side and 0 or 1 zone, so that fixture maps stay small (decision 102). It returns an error for a `side` other than 0 or 1, more than 5 spawn points on a side, two spawn boxes under 16 units apart `[tune]`, more than one zone, a `lane` count other than 0 or 2, and a jump pad that breaks the target rule. `World::load` returns an error when a side has fewer spawn points than `teamSize`, or when the zone is on and the map has no zone. `arena01` still has exactly 5 spawn points per side and one zone. PLAN 7.
114. **Team size and solo flags** (T02). `--team-size N` sets the players per team, 1–5, default 5. `--bots` accepts only 0, which starts solo mode; any other value is an error. PLAN 11.
115. **Draft turns** (T36). The seeded coin flip decides which team drafts first. Team A and team B stay fixed slot blocks, because `--chars-a`, `--chars-b`, `--skill-a` and `--skill-b` need fixed teams. PLAN 1, 15.
116. **Skills switch** (T28). `MatchConfig.skillsOn`, default true. False ignores every skill button. The neutral test config of decision 102 sets it to false. PLAN 8, 11.
117. **Walk on the ground only** (T06). Walk changes the wish speed only while the player is grounded, like crouch. In the air it has no effect, so it does not change strafe-jumping. PLAN 6.

## 2026-12-25: difficulty outside `MatchConfig`

PLAN 8 and decision 89 disagreed about where the difficulty values live. The owner left the choice to Claude.

118. **Difficulty outside `MatchConfig`** (T02, T21, T22, T38). The two difficulty values, one per team, are not `MatchConfig` fields. `MatchConfig` holds what `sim` reads, and neither `World` nor the draft uses the difficulty. `app` holds both values and passes one to each `BotTeam`. The rest of decision 89 stays: the menu shows one difficulty that sets both, and `--skill`, `--skill-a` and `--skill-b` set them from the command line. The neutral test config needs no difficulty value. PLAN 8, ADR 6.4, 6.8.
