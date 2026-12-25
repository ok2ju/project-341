# Decisions

Owner answers to open questions. Each entry has its date and the tickets it affects. Add new entries at the end.

`docs/PLAN.md` and `docs/adr/0001-architecture.md` already contain every answer listed here. "PLAN 8" means section 8 of `docs/PLAN.md`; "ADR 6.4" means section 6.4 of the architecture doc.

## 2026-12-25: review of PLAN and ADR before T01

The owner accepted every proposal from the review.

1. **Bot count** (T02, T17). The game allows 0–7 bots, not 1–7. PLAN 1.
2. **Benchmark load** (T19). The frame target is measured with 8 players: benchmark mode runs 8 bots with the camera on slot 0. PLAN 1.
3. **Rocket trail** (T09). Effects come only from `GameEvent`, except the rocket trail, which is drawn from `projectiles` as ADR 6.7 says. PLAN 12.
4. **Light colours** (T18). Each point light takes its colour and radius from its `light` entity. The `render` constants are the sun direction, the sun colour and the two ambient colours. PLAN 10.
5. **T16 timing** (T16). The CI job checks invalid state, kills and hashes. The 1.0 ms check runs by hand on the development Mac. PLAN 11, 12.
6. **Headless match length** (T15, T16). A headless match has no frag limit and stops after `--ticks N`. `fragLimit = 0` means no limit. PLAN 11, ADR 6.4.
7. **Bot rocket range** (T15). Bots use rockets from 120 to 700 units, so the range no longer overlaps the 120-unit no-fire rule. PLAN 9.
8. **Mouse feel check** (T02, T06). The check moves from T02 to T06's OWNER CHECK, because T02 draws nothing to aim at. T02 depends on T01 only. T06 also depends on T20. PLAN 12.
9. **Read lists** (T05, T06, T07, T08, T11, T15, T17, T18, T19). Added the sections these tickets need. T05: 7, 11. T06: 6, 7. T07: 7. T08: 7. T11: 11. T15: 11. T17: 9, 11. T18: 7. T19: 11. PLAN 12.
10. **Command line** (T02). T02 parses `--map`, `--bots`, `--skill` and `--seed`, and reads PLAN 11. PLAN 12.
11. **Default keys** (T02, T17). W, A, S and D move. Space jumps. Left Ctrl crouches. The left mouse button fires. 1, 2 and 3 select the weapon with that ID. Tab shows the scoreboard. Esc pauses. Alt+Enter toggles fullscreen. F1 toggles the debug overlay and its panels. PLAN 4.
12. **Light data** (T18). T18 first lists light positions, colours and radii in its ticket. The owner approves the list, then it is added to PLAN 7.
13. **Dependencies** (T10, T12, T15, T16). T10 also depends on T02. T12 also depends on T06, because debug drawing needs `render`. T15 builds the headless match loop; T16 keeps the command and the CI job. PLAN 12.
14. **Quality setting** (T17, T18). T18 also depends on T17 and adds the quality entry to the video settings menu. PLAN 12.
15. **Repository** (T20). The GitHub repository is public. T20 is `done` when its acceptance checks pass. An `OWNER` line is an action for the owner and does not block `done`. PLAN 2, 12.
16. **Milestone gate** (T12). No change: with answer 13, T12 needs T06 `done`, so no Milestone 4 ticket can start before the T06 approval.
17. **Ticket format** (all). `OWNER CHECK` is the last checkbox under Acceptance checks. `OWNER` is a plain line below it. `blocked` means the ticket waits for an owner answer. There is no milestone field. PLAN 13.
18. **Spawn choice** (T08). Remove the blocked spawns, sort the rest by distance to the nearest living enemy, keep the furthest half (rounded up), choose one at random. If every spawn is blocked, use the furthest one. At match start, players spawn in slot order: slot 0 chooses at random from all spawns, and players already spawned count as living enemies for later slots. PLAN 8.
19. **Match end** (T08, T15). The frag limit compares score, which is kills minus suicides. The 10 minutes count the playing phase only. T15 matches run a fixed 75,000 ticks with no frag limit; the higher score wins; a tie does not count. PLAN 8, 12.
20. **Gravity** (T05). When airborne, the move in step 6 uses the gravity formula. PLAN 6.
21. **Jump pad target** (T03, T05). `loadMap` returns an error unless the target Z is greater than the volume's maximum Z + 24. This keeps `t.z − p.z` positive. PLAN 7.
22. **Damage numbers** (T07). Health and armor are integers. Splash damage is rounded down, and knockback uses the rounded value. Machine gun spread is a uniform offset over a disc of radius `0.0244 × 8192` at the end of the full-range trace. PLAN 8.
23. **Bot rules** (T14). The current goal's score is multiplied by 1.15. The view is 120° in total, 60° to each side. An item is visibly absent when the bot has line of sight to its position inside that view and the item is not present. PLAN 9.
24. **Fake clock** (T02). The test clock returns absolute timestamps, with frame `i` at `round(i × 1e9 / fps)` ns. Truncated frame times would give 124 ticks at 30 and 60 FPS. PLAN 12.
25. **Timing checks** (T04, T12, T16). They run in release on the development Mac, and the result is recorded in the ticket. CI does not assert times. PLAN 11.
26. **Tuning panel** (T06, T17). The panel exists in every build, because the T06 check on Windows uses the release zip. It opens with the debug overlay key. Its values are never saved and are not in the settings file. The owner writes final values into PLAN 6. PLAN 6, 11.
27. **Presentation terms** (T09, T11). Weapon view: the current weapon, built from boxes, at the lower right of the first-person view. Items: one box-built shape and one colour per item type. Scoreboard: one row per player, sorted by score, with colour, name and score. PLAN 10.
28. **Screenshots** (T11). They are committed under `docs/tickets/T11/`. PLAN 12.
29. **Icon and crash log** (T21). `tools/gen_icon.py` writes the icon, standard library only. The crash log design is agreed with the owner when T21 starts. PLAN 12.
30. **High platform** (T03). It floats by design: nothing supports it. PLAN 7.
31. **This file** (T01). It is created before T01, because these answers had to be recorded first. T01 keeps it. PLAN 12.
32. **Acceptance tests first** (T02 and later). Each ticket runs `/core:plan`, then `/core:write-test-scenarios`, then `/core:ship`. The owner starts the scenario skill, reviews the tests, commits them and locks their folder before any code is written. The ticket file stays the source of requirements; `.scratch/<ticket>/plan.md` is derived from it. T01 and T20 are exempt: T01 creates the test runner, and T20's checks are CI results. `CLAUDE.md`, PLAN 11, 13.
33. **Red tests in C++** (T01). A test for code that does not exist cannot compile, and the scenario skill forbids stubs. So each folder `tests/acceptance/<ticket>/` builds its own test program, and a build failure counts as "fails: behaviour missing". Work happens on a ticket branch, so `main` stays green. `CLAUDE.md`, PLAN 11, 12, ADR 13.

## 2026-12-25: CI moved to the end

34. **CI at the end** (T01, T06, T16, T20, T21). The GitHub repository is private for now. The CI ticket moves to Milestone 5: it depends on T19, and T21 depends on it. Until T20 is done there is no CI. Every check runs on the development Mac, and the owner builds on Windows by hand, so each ticket's results say that Windows was not verified. T01 writes `docs/BUILDING.md` with the prerequisites and commands for both systems, and gets an `OWNER` line for the first Windows build. T06 no longer depends on T20; its Windows check uses a release build that the owner makes. T16 writes the match check as a `slow` test, and T20 runs it in CI. This replaces the public repository in answer 15, the T20 dependency in answer 8, the release zip in answer 26 and the CI job in answers 5 and 13. `CLAUDE.md`, PLAN 2, 11, 12.

## 2026-12-25: tickets renumbered

35. **Ticket numbers** (all). The CI ticket becomes T20. The former T03–T20 become T02–T19, in the same order. T01 and T21 keep their numbers. Every document uses the new numbers, including the ticket file names and the earlier entries in this file. PLAN 12.

## 2026-12-25: build with a red test program

36. **Build with a red test program** (T01). A build stops at the first compile error by default, so one red acceptance program could leave the other test programs unbuilt or stale. T01 gets one more acceptance check: with the commands in `CLAUDE.md`, a test program under `tests/acceptance/` that does not compile fails `ctest`, and every other test still builds and passes. T01 chooses how. This completes answer 33. PLAN 12.
