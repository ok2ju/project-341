# CLAUDE.md

Project 341 (`project-341`, a temporary code name): a native C++20 first-person shooter, 5v5 rounds with bots. Developed on macOS, shipped mainly on Windows.

Two documents are the source of truth:

- `docs/PLAN.md`: scope, values, formulas, tickets.
- `docs/adr/0001-architecture.md`: modules, the contracts between them, data flow.

Tickets live in `docs/tickets/`.

## Ticket steps

Work on one ticket only. `<ticket>` is the ticket's file name without `.md` (`T06-player-movement`); it is also the branch and the test folder. The acceptance tests and the code reach `main` together. For every ticket with a `[test]` check, the acceptance tests come before the code.

1. Claude: read the ticket, every PLAN section it lists, the architecture doc and `docs/DECISIONS.md`. Check that every ticket under "Depends on" has status `done`. `needs-owner-check` is not `done`. If one is not `done`, stop. Then create the branch: `git switch -c <ticket>`.
2. Claude: `/core:plan <ticket>` builds `.scratch/<ticket>/plan.md` from the ticket file. Explore runs first when `.scratch/<ticket>/notes.md` is missing. The ticket stays the source of requirements. `plan.md` holds:
    - the interface section: every public header, type and signature the tests may use;
    - the criteria. The Accept lines name the checks that must exist. `/core:plan` adds one criterion for every other rule in the ticket's Read sections that its Do covers. A rule that belongs to another ticket is context only. It also adds one for each decision from 111 on that names the ticket, and for each older decision that decision 119 gives to the ticket;
    - a tag for each check, and the command of each `[manual]` check;
    - "Invalidates": the locked tests that this ticket affects;
    - a proposed worry line;
    - a last step "fill the ticket".
3. Owner: `/core:write-test-scenarios <ticket>: <worry>`. Claude cannot start this skill. It receives the `[test]` checks only, writes the tests in `tests/acceptance/<ticket>/`, runs them and stops. Its proposal to cut tests above ten is declined. A table of cases in a check becomes one table-driven test.
4. Owner: review the tests, then run `python3 tools/lock_tests.py lock <ticket>`. It commits the tests only and adds the deny rule `Edit(/tests/acceptance/<ticket>/**)`. Commit a change to `tests/support/` separately. Claude MUST NOT run this script.
5. Claude: `/core:ship <ticket>` writes the code. MUST NOT write code for the ticket before step 4 is finished. The first step declares the interface of `plan.md` with empty bodies. The last step fills the ticket: the Test scenarios block from `.scratch/<ticket>/tests.md`, the Command lines, Results including the green Windows CI run or "Windows not verified", Status.
6. Claude: `git diff <tests commit> -- tests/acceptance/<ticket>/`. The empty output goes into Results.
7. Owner: review, commit, run `python3 tools/lock_tests.py unlock <ticket>`, merge.

A ticket with no `[test]` check runs steps 1, 2, 5 and 7.

Each folder under `tests/acceptance/` builds its own test program, so a test for code that does not exist yet breaks only that program. A red test is valid only if the first compiler error in its program is a missing header or symbol that `plan.md` names. Any other compiler error is a broken test, fixed before the tests are committed and locked.

## Night run

The owner starts `python3 tools/night.py T22 T23 T24` in a terminal before the night. The script opens a new Claude session for each step and does the owner's part of steps 3, 4 and 7: it starts the test skill, commits and locks the tests, runs the final checks, commits, unlocks and merges into the local `main`. It never pushes. Claude MUST NOT run this script.

Evening, with the owner: when the owner asks to prepare a night, Claude reads the tickets, their PLAN sections and `docs/DECISIONS.md`, names the locked tests that each ticket must change, asks every open question at once, and writes the answers to `.scratch/<ticket>/answers.md`.

These rules hold only in a session whose system prompt says that it is a night run. There they replace every instruction to wait for the owner, also in skills:

- A question with an answer in `answers.md` is an owner answer. For any other open question, take the recommended answer. Record it in `docs/DECISIONS.md` in the ship step as "night choice, owner review pending". Never write "owner answer" for it.
- Write `Confirmed: <date>, night run, owner review pending` in `plan.md` when the plan is complete.
- MUST NOT commit, switch the branch, push, or edit `CLAUDE.md`, `docs/PLAN.md`, the architecture doc, `tools/night.py`, `tools/lock_tests.py` or the test folder of another ticket. Exception: `T22:T08,T21` on the command line is the owner's approval of "Unlock steps" for T22 and those two folders. Only the steps "unlock" and "test-review" change them, and the ship step records the unlock in `docs/DECISIONS.md`.
- When PLAN or the architecture doc only lacks a line, put the proposed text into the night choice and go on.
- Stop the ticket when PLAN, the architecture doc and the ticket contradict each other, a locked test must change, a check still fails after three different fixes, or the work needs a paid tool, an account, a new dependency or an asset with an unclear licence. To stop, write the reason, the evidence and the question for the owner to `.scratch/<ticket>/stopped.md` and end the session.
- Write "Windows not verified" in the results. The ticket can still be `done`.
- Only the owner closes an OWNER CHECK, also after a night.
- Claude has no display, and the script has one. A step that writes code can ask for runs of the game: write one command for each line to `.scratch/<ticket>/window-request.txt`, for example `build/debug/project341 --seed 1 --ticks 1250` or `build/debug/project341 --screenshot build/hud.png --size 1920x1080 --seed 1 --ticks 6300`, and end the session. The next session of the step finds the results in `window-result.md` and can read the pictures. A path in a command must be under `build/`. At most 6 requests for each step. Build first: the script does not build for a request.
- The script runs `build/debug/project341 --seed 1 --ticks 1250` at the end of each ticket, for T39 with each quality level, and writes the result into the ticket. So a ticket can be `done` when this run is its only open `[manual]` check: write "run by `tools/night.py`" beside it and leave its box empty.

Mode "no stops" (`night.py --no-stops`, named in the system prompt). The owner approved it for the whole night. It changes these rules:

- When PLAN, the architecture doc and the ticket contradict each other, do not stop. The newest decision in `docs/DECISIONS.md` wins, then PLAN, then the architecture doc, then the ticket. Record the choice and the proposed text for the document as a night choice.
- Every locked test that the ticket must change is approved. The step "unlock" changes the tests that "Invalidates" of `plan.md` names, before the code exists.
- When a locked test turns out to be wrong during the code work, do not edit it. Write the file, the lines, the reason and the proposed diff to `.scratch/<ticket>/unlock-request.md` and end the session. A session that did not write the code decides. A test is wrong only when it contradicts the documents above or is broken, never because the code fails it.
- Never wait for an answer and never write `stopped.md` for a question that has a recommended option. Take that option, record it as a night choice and go on. This also holds where `answers.md` or a ticket says "stop" or "ask the owner".
- When a check cannot pass under a rule of PLAN, first prove the cause with a trial. Then make the smallest rule change in the code that lets the check pass, only if all locked tests of the older tickets still pass. Do not edit PLAN. Record the old rule, the new rule, the trial and the proposed text as a night choice that starts with "RULE CHANGE". Never change an acceptance number, the difficulty table or a test for this.
- When the best option needs a paid tool, an account, a new dependency or an asset with an unclear licence, take the best option without it. When none exists, leave that part out and say so in the results.
- An open gate does not hold up later tickets. `needs-owner-check` counts as `done` under "Depends on", and nothing in the results may say that the owner played.
- Claude drafts the rows, rules and answers that a `blocked` ticket waits for, in the section "Night design (owner review pending)" of that ticket. For T32 and T34 this section counts as approved rows of PLAN 8 and 14 until the owner changes it. A gate copies its values from there.
- Never report a check as passed that did not pass. A ticket with a red check is not merged, in this mode too.

Morning: the owner reads `.scratch/night/<date-time>/report.md`, then the tests, the night choices and the code of each merge, and pushes. A night choice that the owner accepts becomes "owner answer" in `docs/DECISIONS.md`.

## Gate tickets

- T09, T17, T31, T33, T35, T43 and T54 have only an `[owner]` check, so `/core:plan` and `/core:ship` have nothing to build. Claude confirms the dependencies, writes the start commands for the play session into the ticket and sets `needs-owner-check`.
- T03 and T25 also have a `[manual]` check. Claude runs it and records the result before that.
- The tuning loop: the owner names the variants to try, Claude changes the numbers and rebuilds, and the owner plays. The final values go under "Final values" and into PLAN after `ctest --preset release` passes with them.
- After a failed OWNER CHECK, `[tune]` changes happen inside the gate ticket and are recorded in `docs/DECISIONS.md`. A change of behaviour needs a new ticket and a change of PLAN by owner answer.

## Unlock steps

A locked test folder changes for two reasons only: a broken test found when ship first compiles it, or a later ticket that changes a signature or rule by owner decision.

1. Claude stops and reports the file, lines, reason and proposed diff.
2. The owner approves and runs `python3 tools/lock_tests.py unlock <ticket>`, with the ticket of the locked folder.
3. The change goes in its own commit that touches only that folder.
4. The owner restores the rule: `python3 tools/lock_tests.py lock <ticket>`.
5. Record the unlock in `docs/DECISIONS.md` with the date, both ticket IDs and the reason.

An asserted value changes only if the PLAN value behind it changed by owner answer.

## Checks and tests

Every acceptance check carries one tag:

- `[test]`: deterministic and headless. Run by `ctest`. Written before the code.
- `[manual]`: an objective result from a command. Claude runs it and records the result in the ticket.
- `[owner]`: human judgement. This is the OWNER CHECK, and it appears only on gate tickets. The owner runs it.

Timing checks are always `[manual]`. They live in test programs labelled `timing`. The `debug` and `release` presets exclude that label; the `timing` preset runs it in release on the development Mac. CI never runs it.

Test rules (PLAN 11 has the full text):

- Start from the neutral `MatchConfig` of `tests/support/`. Every ticket that adds a `MatchConfig` field adds its neutral value there.
- Use fixture maps with only the entities the test needs, place players through `restoreState`, and read values from `state()`.
- Read a `[tune]` value from the table row, from the default `MatchConfig` or from a named constant. A literal number is allowed only where the number itself is the requirement.
- A damage test fires one shot from a restored state and derives the hits to kill from it.
- A change to `tests/support/` is shown in review as an item of its own.

## Rules

- MUST follow PLAN values, names, formulas and folder layout exactly.
- MUST follow the module table and the contracts in the architecture doc.
- MUST stay inside the ticket's scope. Put other ideas in `docs/BACKLOG.md`; do not build them.
- MUST use "skill" only for a character ability and "difficulty" for the bot level, in every name. The flags `--skill`, `--skill-a` and `--skill-b` keep their names.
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
- MUST NOT read the clock or use global random functions in the draft functions.
- MUST NOT call `World::restoreState` under `src/`. Only tests and tools call it.
- MUST NOT write code per character, skill or weapon. Characters, skills and weapons are rows of data; code exists only per weapon kind, per skill delivery and per skill effect.
- MUST NOT enable fast-math (`-ffast-math`, `/fp:fast`).

## Stop and ask the owner when

- PLAN, the architecture doc and the ticket disagree, or a decision you need is missing from all of them.
- An acceptance check still fails after three different fixes.
- The work needs a paid tool, an account or an asset with an unclear licence.
- A locked test must change. Follow the unlock steps.
- The ticket is `blocked` (T32, T34, T42). It waits for an owner answer.

Record each answer in `docs/DECISIONS.md` with the date and ticket ID.

## Commands

```
cmake --preset debug        # configure, ASan + UBSan on
cmake --build --preset debug
ctest --preset debug        # tests labelled slow and timing are excluded
cmake --preset release
cmake --build --preset release
ctest --preset release      # all tests except timing
cmake --build --preset debug --target format         # rewrite files with clang-format
cmake --build --preset debug --target format-check   # fail on any formatting difference
cmake --preset lint && cmake --build --preset lint   # clang-tidy, every warning is an error
```

The timing checks, and the tests of one ticket:

```
cmake --preset timing
cmake --build --preset timing
ctest --preset timing                # tests labelled timing only, in release
ctest --preset debug -L <ticket>     # the tests of one ticket
ctest --preset release -L <ticket>   # also, for a ticket with slow cases
```

On Windows, run them from a Visual Studio developer shell. The `format`, `format-check`, `lint` and `timing` commands run on macOS only. `docs/BUILDING.md` lists the prerequisites and the steps for both systems; T01 writes it.

## A ticket is finished when

1. Every acceptance check passes, with the commands and results written in the ticket.
2. Every test under the ticket's "Test scenarios" passes, and no file in `tests/acceptance/<ticket>/` changed after the owner committed it, except by the unlock steps.
3. All tests pass in debug and release, with zero compiler warnings. `format-check` and the `lint` build are clean.
4. Once T41 is done, CI is green on macOS and Windows. If you cannot see CI, say so; do not assume it. Until T41 is done, CI covers Windows only (`.github/workflows/windows.yml`): name the green run in the ticket's results, or write there that Windows was not verified.
5. Status is `done`, or `needs-owner-check` if the ticket has an OWNER CHECK. Only the owner may close an OWNER CHECK.

Never report a check as passed unless you ran it.
