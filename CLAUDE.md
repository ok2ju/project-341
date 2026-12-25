# CLAUDE.md

Project 341 (`project-341`, a temporary code name): a native C++20 arena shooter with bots. Developed on macOS, shipped mainly on Windows.

Two documents are the source of truth:

- `docs/PLAN.md`: scope, values, formulas, tickets.
- `docs/adr/0001-architecture.md`: modules, the contracts between them, data flow.

Tickets live in `docs/tickets/`.

## Before writing code

1. Read the ticket, every PLAN section it lists, the architecture doc and `docs/DECISIONS.md`.
2. Check that every ticket under "Depends on" has status `done`. `needs-owner-check` is not `done`. If one is not `done`, stop.
3. Work on one ticket only, on a branch named after the ticket file (`T05-player-movement`). The acceptance tests and the code reach `main` together.
4. From T02 on, the acceptance tests come before the code. `<ticket>` is the ticket's file name without `.md`.
   1. `/core:plan` builds `.scratch/<ticket>/plan.md` from the ticket file. The ticket stays the source of requirements.
   2. The owner runs `/core:write-test-scenarios`. Claude cannot start this skill. It writes the tests in `tests/acceptance/<ticket>/`, runs them and stops.
   3. The owner reviews the tests, commits them and locks the folder. Copy the block from `.scratch/<ticket>/tests.md` into the ticket's "Test scenarios" section.
   4. `/core:ship` writes the code. MUST NOT write code for the ticket before step 3 is finished.

   A test for code that does not exist yet does not compile. Each folder under `tests/acceptance/` builds its own test program, so this counts as "fails: behaviour missing" and breaks no other test. T01 and T20 skip step 4: T01 creates the test runner, and T20's checks are CI results.

## Rules

- MUST follow PLAN values, names, formulas and folder layout exactly.
- MUST follow the module table and the contracts in the architecture doc.
- MUST stay inside the ticket's scope. Put other ideas in `docs/BACKLOG.md`; do not build them.
- MUST NOT add, remove or upgrade a dependency unless the ticket says so.
- MUST NOT copy or adapt code from Quake, ioquake3, OpenArena or any other GPL project. Implement from the formulas in PLAN.
- MUST NOT hard-code the game name. Use the generated header (PLAN section 1). Code goes in namespace `p341`.
- MUST NOT use Quake names, maps, models, textures or sounds.
- MUST NOT weaken, skip or delete a test or a check, or change a PLAN value, to make it pass.
- MUST NOT add `NOLINT` or `clang-format off` without the check name and a reason on the same line.
- MUST NOT change `docs/PLAN.md` or the architecture doc without the owner's answer.
- MUST NOT include SDL, OpenGL, ImGui or miniaudio headers in `src/core`, `src/map`, `src/sim` or `src/bots`.
- MUST NOT read the clock, use global random functions or allocate heap memory inside `World::tick`.
- MUST NOT read the clock or use global random functions in `src/bots`. Bots count ticks and use their own seeded generators.
- MUST NOT enable fast-math (`-ffast-math`, `/fp:fast`).

## Stop and ask the owner when

- PLAN, the architecture doc and the ticket disagree, or a decision you need is missing from all of them.
- An acceptance check still fails after three different fixes.
- The work needs a paid tool, an account or an asset with an unclear licence.

Record each answer in `docs/DECISIONS.md` with the date and ticket ID.

## Commands

```
cmake --preset debug        # configure, ASan + UBSan on
cmake --build --preset debug
ctest --preset debug        # tests labelled slow are excluded
cmake --preset release
cmake --build --preset release
ctest --preset release      # all tests
cmake --build --preset debug --target format         # rewrite files with clang-format
cmake --build --preset debug --target format-check   # fail on any formatting difference
cmake --preset lint && cmake --build --preset lint   # clang-tidy, every warning is an error
```

On Windows, run them from a Visual Studio developer shell. The `format`, `format-check` and `lint` commands run on macOS only. `docs/BUILDING.md` lists the prerequisites and the steps for both systems; T01 writes it.

## A ticket is finished when

1. Every acceptance check passes, with the commands and results written in the ticket.
2. Every test under the ticket's "Test scenarios" passes, and no file in `tests/acceptance/<ticket>/` changed after the owner committed it.
3. All tests pass in debug and release, with zero compiler warnings. `format-check` and the `lint` build are clean.
4. Once T20 is done, CI is green on macOS and Windows. If you cannot see CI, say so; do not assume it. Until T20 is done there is no CI: write in the ticket's results that Windows was not verified.
5. Status is `done`, or `needs-owner-check` if the ticket has an OWNER CHECK. Only the owner may close an OWNER CHECK.

Never report a check as passed unless you ran it.
