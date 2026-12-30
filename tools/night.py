#!/usr/bin/env python3
"""Works through tickets while the owner is away. The owner starts it in a terminal; Claude never does.

Usage: night.py T22 T23 T24    work through the tickets in this order
       night.py T22:T08,T21    the same, and T22 may change the locked tests of T08 and T21
       night.py --no-stops T22 T23    the same, but no question and no locked test stops a ticket
       night.py --check        test the setup: the checks on this tree, the test skill in headless Claude
       night.py --self-test

Each step of a ticket is a new `claude -p` session under the rules of "Night run" in CLAUDE.md. This
script does the steps of the owner: it starts the test skill, commits and locks the tests, runs the
checks, commits, unlocks and merges into the local main. It never pushes. A ticket that fails stays
on its branch, and tickets that depend on it are skipped. Start it again to continue such a ticket.

The names after the colon are the owner's approval of "Unlock steps" in CLAUDE.md. The step "unlock"
changes those tests before the code exists. Each folder gets its own commit and is locked again.

--no-stops approves every such change, also one that the code work asks for later: then a session that
did not write the code judges the request. Claude takes its recommended option for every question. When
a session stops all the same, a new one gets the order to go on. An open review finding goes into the
report. Only a check that stays red keeps a ticket out of main. A gate does not hold up later tickets:
its OWNER CHECK stays open. For a blocked ticket Claude drafts what the owner has to approve, and
another session reviews the draft.

Report and logs: .scratch/night/<date-time>/. See report.md there in the morning.
"""

import concurrent.futures
import datetime
import json
import os
import pathlib
import re
import subprocess
import sys
import tempfile
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
LOGS = None  # the folder of this night, set by main
NO_STOPS = False  # the flag --no-stops, set by main
SESSION_ATTEMPTS = 3
RETRY_SECONDS = 300  # before a failed session runs again
UNLOCKS = {}  # ticket: the tickets whose locked tests it may change, set by main

# A session can wait for the usage limit to reset, so this is long. It only ends a session that hangs.
SESSION_SECONDS = 8 * 3600
MAX_FIXES = 3  # CLAUDE.md: stop after three different fixes
SESSION_ENV = {
    "CLAUDE_CODE_RETRY_WATCHDOG": "1",  # wait for a usage limit to reset instead of failing
    "CLAUDE_CODE_PRINT_BG_WAIT_CEILING_MS": "3600000",  # subagents may work for up to 1 h
}
NIGHT_PROMPT = (
    "This is a night run: no person reads or answers until the morning. "
    'Follow the section "Night run" of the project CLAUDE.md. It overrides every instruction to wait '
    "for the owner or the user, also in skills."
)
NO_STOPS_PROMPT = ' The owner chose the mode "no stops": follow the rules for it in that section too.'

# Only the owner changes these. A trailing slash means the whole folder.
PROTECTED = ("CLAUDE.md", "docs/PLAN.md", "docs/adr/", "tools/lock_tests.py", "tools/night.py", ".claude/")

# A review counts for as long as nothing here changes.
CODE_PATHS = ("src", "tests", "assets", "third_party", ".github", "CMakeLists.txt", "CMakePresets.json")

# One row per build folder. The rows run at the same time, the commands of a row in order.
CHECKS = {
    "debug": (
        "cmake --preset debug",
        "cmake --build --preset debug --clean-first",
        "ctest --preset debug -j 4",
        "cmake --build --preset debug --target format-check",
    ),
    "release": (
        "cmake --preset release",
        "cmake --build --preset release --clean-first",
        "ctest --preset release -j 4",
    ),
    "lint": ("cmake --preset lint", "cmake --build --preset lint"),
}
BUILD_JOBS = str(max(1, (os.cpu_count() or 2) // 2))  # for each row, so three rows do not flood the Mac


# Claude has no display, so the script runs what needs a window. A seed starts straight into the match.
WINDOW_RUN = "build/debug/project341 --seed 1 --ticks 1250"
WINDOW_RUNS = {"T39": (WINDOW_RUN + " --quality low", WINDOW_RUN + " --quality high")}  # else WINDOW_RUN
WINDOW_COMMAND = re.compile(r"build/(debug|release)/project341( [\w.,/=-]+)*")
WINDOW_SECONDS = 900
MAX_REQUESTS = 6  # of window runs, in one step
NO_DISPLAY = "the session has no display"


class TicketFailed(Exception):
    """This ticket stops. The next one can still run."""


class NightFailed(Exception):
    """The repository is not in the state that this script left it in. Nothing more can run."""


# --- git and files ---


def git(*args, env=None):
    result = subprocess.run(["git", *args], cwd=ROOT, env=env, capture_output=True, text=True)
    if result.returncode != 0:
        raise TicketFailed(f"git {' '.join(args)} failed: {(result.stderr or result.stdout).strip()}")
    return result.stdout.strip()


def lines(text):
    return [line for line in text.splitlines() if line]


def changed_files(base="main"):
    """Files that differ from base, committed or not, and new files."""
    return lines(git("diff", "--name-only", base)) + lines(git("ls-files", "-o", "--exclude-standard"))


def scratch(ticket, name):
    return ROOT / ".scratch" / ticket / name


def read(path):
    return path.read_text() if path.is_file() else ""


def ticket_text(ticket):
    return read(ROOT / "docs" / "tickets" / f"{ticket}.md")


def status(ticket):
    match = re.search(r"^Status: *(\S+)", ticket_text(ticket), re.M)
    return match.group(1) if match else "unknown"


def full_name(short):
    found = sorted((ROOT / "docs" / "tickets").glob(f"{short}-*.md")) or sorted(
        (ROOT / "docs" / "tickets").glob(f"{short}.md")
    )
    if len(found) != 1:
        sys.exit(f"{short} names {len(found)} tickets in docs/tickets/")
    return found[0].stem


def report(text):
    print(text, flush=True)
    with open(LOGS / "report.md", "a") as file:
        file.write(text + "\n")


# --- Claude sessions ---


def parse_result(text):
    """The result message of `--output-format json`, or None. With the setting "verbose" it is the last of a list."""
    try:
        data = json.loads(text)
    except ValueError:
        return None
    messages = data if isinstance(data, list) else [data]
    return next((item for item in reversed(messages) if isinstance(item, dict) and "result" in item), None)


def claude(prompt, cwd, *extra):
    """Runs one session and returns its JSON result."""
    command = ["claude", "-p", prompt, "--permission-mode", "auto", "--permission-prompts", "none"]
    command += ["--settings", '{"autoCompactEnabled": true}']  # a full context must not end a long step
    command += ["--output-format", "json", "--append-system-prompt", NIGHT_PROMPT + (NO_STOPS_PROMPT if NO_STOPS else ""), *extra]
    try:
        run = subprocess.run(
            command,
            cwd=cwd,
            env={**os.environ, **SESSION_ENV},
            stdin=subprocess.DEVNULL,
            capture_output=True,
            text=True,
            timeout=SESSION_SECONDS,
        )
    except subprocess.TimeoutExpired:
        raise TicketFailed(f"a session ran longer than {SESSION_SECONDS // 3600} h")
    result = parse_result(run.stdout)
    record = {"command": command[2:3] + list(extra), "exit": run.returncode, "stderr": run.stderr[-2000:], "result": result}
    with open(LOGS / "sessions.jsonl", "a") as file:
        file.write(json.dumps(record) + "\n")
    if result is None:
        raise TicketFailed(f"claude gave no result, exit code {run.returncode}: {(run.stderr or run.stdout).strip()[-500:]}")
    if not is_finished(run.returncode, result):
        raise TicketFailed(f"claude failed with exit code {run.returncode}, is_error {result.get('is_error')}, "
                           f"terminal_reason {result.get('terminal_reason')}, errors {result.get('errors')}. See {LOGS / 'sessions.jsonl'}")
    return result


def unchecked_actions(result):
    """The errors for actions that auto mode could not check. They did not run, and the session went on without them."""
    return [error for error in result.get("errors") or [] if "[auto_mode_unchecked]" in str(error)]


def is_finished(code, result):
    """The result decides, not the exit code. One unchecked action marks the whole session as an error, also when
    it completed. Such a session counts: the later steps and the final checks judge its work."""
    if code == 0 and not result.get("is_error"):
        return True
    unchecked = unchecked_actions(result)
    only_unchecked = bool(unchecked) and len(unchecked) == len(result["errors"])
    return result.get("terminal_reason") == "completed" and (not result.get("is_error") or only_unchecked)


def session(ticket, step, prompt, retries=3):
    """Runs one step of a ticket and stops the ticket when the step broke a rule."""
    print(f"{datetime.datetime.now():%H:%M} {ticket}: {step}", flush=True)
    head = git("rev-parse", "HEAD")
    try:
        name = ("--name", f"night {ticket} {step}")
        for attempt in range(1, SESSION_ATTEMPTS + 1):
            try:
                result = claude(prompt, ROOT, *name)
                break
            except TicketFailed as error:  # a lost network, for example. Every step can run again
                if has_passed(ticket, step):  # ask_verdict removed the old file, so this session wrote it
                    report(f"- {step}: {error}. Its verdict is pass, so the step counts")
                    result = {}
                    break
                if attempt == SESSION_ATTEMPTS:
                    raise
                report(f"- {step}: {error}. It runs again")
                time.sleep(RETRY_SECONDS)
        (LOGS / f"{ticket}-{step}.json").write_text(json.dumps(result, indent=2))
        cost = result.get("total_cost_usd") or 0
        report(f"- {step}: finished, about ${cost:.2f} at list price, session `{result.get('session_id')}`"
               + (". Auto mode did not run some of its actions" if unchecked_actions(result) else ""))
    finally:
        if git("branch", "--show-current") != ticket or git("rev-parse", "HEAD") != head:
            raise NightFailed(f"the step {step} changed the branch or made a commit")
    check_paths(ticket)
    stopped = read(scratch(ticket, "stopped.md")).strip()
    if not stopped:
        return
    if not NO_STOPS or retries == 0:
        raise TicketFailed(f"Claude stopped the ticket in the step {step}:\n\n{stopped}\n")
    kept = scratch(ticket, f"stopped-{step}-{retries}.md")
    scratch(ticket, "stopped.md").rename(kept)
    report(f"- {step}: Claude stopped with a question and gets the order to take its recommended option, see "
           f"{kept.relative_to(ROOT)}")
    go_on = (f"\n\nThe last session of this step stopped, and {kept.relative_to(ROOT)} has its question. The owner approved "
             "the recommended option in advance. Take it, record it as a night choice, and finish this step.")
    session(ticket, step, prompt.split("\n\nThe last session of this step stopped")[0] + go_on, retries - 1)


def folder_of(ticket):
    return f"tests/acceptance/{ticket}"


def is_protected(path):
    return any(path == rule or (rule.endswith("/") and path.startswith(rule)) for rule in PROTECTED)


def check_paths(ticket):
    allowed = tuple(folder_of(name) + "/" for name in (ticket, *UNLOCKS.get(ticket, ())))
    if NO_STOPS:
        allowed = ("tests/acceptance/",)  # check_tests still guards them while code is written
    for path in changed_files():
        if NO_STOPS and is_protected(path) and git("ls-tree", "main", "--", path):
            log = LOGS / f"{ticket}-{path.replace('/', '_')}.diff"
            log.write_text(git("diff", "main", "--", path) + "\n")
            git("restore", "--source", "main", "--staged", "--worktree", "--", path)
            report(f"- Claude changed {path}, which only the owner may do. It is restored, the change is in {log}")
            continue
        protected = is_protected(path)
        if protected or (path.startswith("tests/acceptance/") and "/" in path[17:] and not path.startswith(allowed)):
            raise TicketFailed(f"only the owner may change {path}")


def verdict_file(ticket, step):
    return scratch(ticket, f"night-{step}.md")


def ask_verdict(ticket, step):
    """The end of the prompt of a review step."""
    path = verdict_file(ticket, step)
    path.unlink(missing_ok=True)
    return f" Write the result to {path.relative_to(ROOT)}. Its last line is `Verdict: pass` or `Verdict: fail`."


def has_passed(ticket, step):
    return (lines(read(verdict_file(ticket, step))) or [""])[-1].strip(" `*_.").lower() == "verdict: pass"


def judged(ticket, step, prompt, run=session):
    """Runs a review step, a second time when its verdict is not pass."""
    for _ in range(2):
        run(ticket, step, prompt + ask_verdict(ticket, step))
        if has_passed(ticket, step):
            keep_passed(ticket, step)
            return
    if NO_STOPS:
        report(f"- **open finding**: {step} gave no pass, read {verdict_file(ticket, step).relative_to(ROOT)} first")
        return
    raise TicketFailed(f"{step} gave no pass, see {verdict_file(ticket, step).relative_to(ROOT)}")


def code_snapshot():
    """The git tree of the files as they are now, new files included. It leaves the index alone."""
    with tempfile.TemporaryDirectory() as temp:
        env = {**os.environ, "GIT_INDEX_FILE": str(pathlib.Path(temp) / "index")}
        git("read-tree", "HEAD", env=env)
        git("add", "-A", env=env)
        return git("write-tree", env=env)


def keep_passed(ticket, step):
    path = scratch(ticket, "passed.json")
    path.write_text(json.dumps({**json.loads(read(path) or "{}"), step: code_snapshot()}, indent=2) + "\n")


def has_kept(ticket, *steps):
    """True when one of the steps passed in an earlier run and no code or test changed since."""
    kept = json.loads(read(scratch(ticket, "passed.json")) or "{}")
    now = code_snapshot()
    return any(step in kept and not git("diff", "--name-only", kept[step], now, "--", *CODE_PATHS) for step in steps)


# --- checks ---


def sandboxed(command):
    """No person has read this code yet, so it gets no network and writes only build output."""
    home = pathlib.Path.home()
    # The CMake cache of the development Mac keeps the dependencies under /tmp.
    writable = (ROOT / "build", *map(pathlib.Path, ("/private/tmp", "/private/var/folders", "/dev")))
    secret = (home / ".ssh", home / ".aws", home / ".gnupg", home / ".config" / "gh", home / ".netrc")
    profile = "(version 1)(allow default)(deny network*)(deny file-write*)"
    profile += "(allow file-write*" + "".join(f' (subpath "{path}")' for path in writable) + ")"
    profile += "(deny file-read*" + "".join(f' (subpath "{path}")' for path in secret) + ")"
    return ["sandbox-exec", "-p", profile, *command.split()]


def run_row(name, row):
    """Returns None when every command of the row passes, else the failed command and its log."""
    for number, command in enumerate(CHECKS[row], 1):
        log = LOGS / f"{name}-{row}{number}.log"
        with open(log, "w") as file:
            code = subprocess.run(
                sandboxed(command),
                cwd=ROOT,
                env={**os.environ, "CMAKE_BUILD_PARALLEL_LEVEL": BUILD_JOBS},
                stdout=file,
                stderr=subprocess.STDOUT,
            ).returncode
        warning = any("warning:" in line and "_deps" not in line for line in log.read_text().splitlines())
        if code != 0 or ("--build" in command and warning):
            return f"`{command}` gave exit code {code}{' and a warning' if warning else ''}, log: {log}"
    return None


def run_checks(name):
    """Returns None when every check passes, else each failed command and its log."""
    with concurrent.futures.ThreadPoolExecutor() as pool:
        failures = [failure for failure in pool.map(lambda row: run_row(name, row), CHECKS) if failure]
    return "; ".join(failures) or None


def run_window(command, log):
    """Runs the game in its window. Returns "" when it ends well, else what is wrong. The log holds its output."""
    subprocess.run(["caffeinate", "-u", "-t", "5"])  # wakes the display
    try:
        run = subprocess.run(sandboxed(command), cwd=ROOT, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, errors="replace", timeout=WINDOW_SECONDS)
    except subprocess.TimeoutExpired:
        log.write_text(f"no end after {WINDOW_SECONDS} s\n")
        return f"`{command}` did not end after {WINDOW_SECONDS} s"
    log.write_text(run.stdout)
    if "SDL does not start" in run.stdout:
        return NO_DISPLAY
    if run.returncode != 0 or "GL error" in run.stdout:
        return f"`{command}` gave exit code {run.returncode}{' and a GL error' if 'GL error' in run.stdout else ''}, log: {log}"
    return ""


def check_window(ticket):
    """The window runs of a ticket. Returns the failure or None, and writes the result into the ticket."""
    results = []
    for number, command in enumerate(WINDOW_RUNS.get(ticket.split("-")[0], (WINDOW_RUN,)), 1):
        failure = run_window(command, LOGS / f"{ticket}-window{number}.log")
        if failure == NO_DISPLAY:
            report(f"- **window not checked**: {failure}. Run `{command}` yourself")
            results.append(f"- Window run by `tools/night.py`: `{command}` did not run, because {failure}. Not verified.")
        elif failure:
            return failure
        else:
            results.append(f"- Window run by `tools/night.py`: `{command}` gave exit code 0 and no `GL error` line.")
    page = ROOT / "docs" / "tickets" / f"{ticket}.md"
    page.write_text(page.read_text().rstrip("\n") + "\n\n" + "\n".join(results) + "\n")
    return None


def answer_window_request(ticket, request):
    """Runs the commands that Claude asks for, one for each line, and writes the results for the next session."""
    answer = ["# Results of the window runs", ""]
    folder = scratch(ticket, "window")
    folder.mkdir(exist_ok=True)
    for number, command in enumerate(lines(read(request))[:10], 1):
        command = command.strip(" `-")
        if not WINDOW_COMMAND.fullmatch(command) or ".." in command:
            answer.append(f"- `{command}`: refused, not a plain run of the game")
            continue
        log = folder / f"{datetime.datetime.now():%H%M%S}-{number}.log"
        answer.append(f"- `{command}`: {run_window(command, log) or 'exit code 0, no GL error'}. Output: {log.relative_to(ROOT)}")
    scratch(ticket, "window-result.md").write_text("\n".join(answer) + "\n")
    report(f"- window runs for Claude: {len(answer) - 2}")
    request.unlink()


# --- one ticket ---


def design_step(ticket):
    """Drafts what a blocked ticket waits for. The draft is in the ticket, so the owner can review and change it."""
    page = f"docs/tickets/{ticket}.md"
    session(ticket, "design", f"{ticket} is blocked: it waits for rows, rules or answers of the owner. The owner approved your "
            f"draft in advance. Read {page}, every PLAN section it lists, the architecture doc and docs/DECISIONS.md, and look "
            "at how the finished tickets built the same kind of rows and rules. Write every row, rule and answer that the "
            f'ticket names into a new section "## Night design (owner review pending)" of {page}, before "## Test scenarios". '
            "Give full rows with numbers, exact rules and one line of reason for each choice. Keep the archetype lines, the "
            "limits and the [tune] ranges of PLAN 14. Choose the simplest rule that fits. Add the lists of names that the "
            f"match test needs. Then set the status to `todo`. Change no other file.")
    judged(ticket, "design-review", f'You did not write the "Night design" of {page}. Compare it with PLAN sections 5 to 10 and 14, '
           "the architecture doc and docs/DECISIONS.md. Look for a missing row or rule, a broken limit of PLAN 14, a rule that "
           "two people would build in two ways, a skill that a bot cannot use, and a weapon or skill far stronger or weaker "
           f"than those of Bolt and Mast. Fix what you find in {page}, and change no other file.")
    outside = [path for path in changed_files() if path != page]
    if outside or status(ticket) != "todo":
        raise TicketFailed(f"the design step left the status {status(ticket)} and changed {outside or 'no other file'}")
    git("add", "--", page)
    git("commit", "-m", f"{ticket}: night design, owner review pending")
    report(f'- **design by Claude**: read "Night design" in {page} first')


def plan_step(ticket):
    if re.search(r"^Confirmed:", read(scratch(ticket, "plan.md")), re.M):
        return
    session(ticket, "plan", f'Do steps 1 and 2 of "Ticket steps" in CLAUDE.md for {ticket}. The branch exists. '
            f"Owner answers for this ticket are in .scratch/{ticket}/answers.md, if that file exists. "
            "Write no test and no code. plan.md needs a line that starts with `Confirmed:` and the heading "
            "`## Worry line`.")
    if not re.search(r"^Confirmed:", read(scratch(ticket, "plan.md")), re.M):
        raise TicketFailed("the plan step wrote no confirmed plan.md")
    if git("status", "--porcelain"):
        raise TicketFailed("the plan step changed files outside .scratch/")


def tests_step(ticket):
    """Returns the locked folders with their commits. The file tests-commits keeps them for a second night."""
    folder = folder_of(ticket)
    kept = scratch(ticket, "tests-commits.json")
    if not kept.is_file():
        section = re.search(r"^## [^\n]*worry[^\n]*\n(.*?)(?=^## |\Z)", read(scratch(ticket, "plan.md")), re.M | re.S | re.I)
        if not section or not section.group(1).strip():
            raise TicketFailed("plan.md has no worry line")
        worry = " ".join(section.group(1).split())
        session(ticket, "tests", f"/core:write-test-scenarios {ticket}: {worry}")
        if NO_STOPS or UNLOCKS.get(ticket):
            names = ", ".join(folder_of(name) for name in UNLOCKS.get(ticket, ()))
            session(ticket, "unlock", f"The owner approved that {ticket} changes the locked tests in "
                    f"{'every older folder that needs it' if NO_STOPS else names}. Read "
                    f'"Invalidates" in .scratch/{ticket}/plan.md. Change only the assertions and helpers that a rule of '
                    f"{ticket} replaces, and keep every other assertion. Write no code under src/. Write the file, the "
                    f"lines, the reason and the old and new text of each change to .scratch/{ticket}/unlocks.md.")
        judged(ticket, "test-review", f"You did not write the tests in {folder}/. Review them in place of the owner. "
               f"Read docs/tickets/{ticket}.md, the PLAN sections it lists, .scratch/{ticket}/plan.md and tests.md, "
               'and "Checks and tests" in CLAUDE.md. Look for a criterion without a test, an assertion weaker than '
               "the rule, a test that cannot fail, a literal [tune] value, and a compiler error that is not a "
               "missing header or symbol of plan.md. Fix the tests, run them again and update tests.md. If "
               f".scratch/{ticket}/unlocks.md exists, check with git diff that each change of an older test is "
               "needed and weakens nothing else. Write no code under src/.")
        changed = changed_files()
        outside = [path for path in changed_files("HEAD") if not path.startswith("tests/")]
        if outside:
            raise TicketFailed(f"the tests step changed {', '.join(outside)}")
        if not any(path.startswith(folder + "/") for path in changed):
            raise TicketFailed(f"the tests step wrote nothing in {folder}/")
        commits = commit_older_tests(ticket)
        if git("status", "--porcelain", "--", "tests", f":(exclude){folder}"):
            git("add", "--", "tests", f":(exclude){folder}")
            git("commit", "-m", f"{ticket}: test support")
        lock_script("lock", ticket)
        commits[ticket] = git("log", "-1", "--format=%h", "--", folder)
        save_commits(ticket, commits)
    commits = json.loads(kept.read_text())
    for name in commits:
        lock_script("lock", name)
    return commits


def save_commits(ticket, commits):
    scratch(ticket, "tests-commits.json").write_text(json.dumps(commits, indent=2) + "\n")


def commit_older_tests(ticket):
    """Commits each changed test folder of another ticket on its own. Returns the folders with their commits."""
    commits = {}
    paths = git("diff", "--name-only", "HEAD", "--", "tests/acceptance")
    paths += "\n" + git("ls-files", "-o", "--exclude-standard", "--", "tests/acceptance")
    names = {path.split("/")[2] for path in lines(paths) if path.count("/") > 2}
    for name in sorted(names - {ticket}):
        git("add", "--", folder_of(name))
        git("commit", "-m", f"{name}: change of locked tests for {ticket}", "--", folder_of(name))
        commits[name] = git("log", "-1", "--format=%h", "--", folder_of(name))
    return commits


def lock_script(command, ticket):
    run = subprocess.run([sys.executable, "tools/lock_tests.py", command, ticket], cwd=ROOT, capture_output=True, text=True)
    if run.returncode != 0:
        raise TicketFailed(f"{command} of {ticket} failed: {run.stderr.strip()}")


def check_tests(ticket, commits):
    changed = git("status", "--porcelain", "--", "tests/acceptance")
    if changed and NO_STOPS:
        log = LOGS / f"{ticket}-tests.diff"
        log.write_text(git("diff", "HEAD", "--", "tests/acceptance") + "\n")
        git("restore", "--staged", "--worktree", "--", "tests/acceptance")
        report(f"- the code work changed acceptance tests. They are restored, the change is in {log}")
        changed = git("status", "--porcelain", "--", "tests/acceptance")
    if changed:
        raise TicketFailed(f"the code work changed acceptance tests:\n{changed}")
    for name, commit in commits.items():
        if git("diff", "--name-only", commit, "--", folder_of(name)):
            raise TicketFailed(f"the locked tests of {name} differ from {commit}. If the owner changed them, write the "
                               f"new commit into .scratch/{ticket}/tests-commits.json")


def build(ticket, commits, step, prompt):
    """Runs a step that writes code. It can ask for window runs and, with --no-stops, for the change of a locked test."""
    unlock = scratch(ticket, "unlock-request.md")
    window = scratch(ticket, "window-request.txt")
    unlock.unlink(missing_ok=True)
    window.unlink(missing_ok=True)
    unlocks = windows = 0
    note = ""
    while True:
        session(ticket, step, prompt + note)
        check_tests(ticket, commits)
        if unlock.is_file():
            if not NO_STOPS or unlocks == MAX_FIXES:
                raise TicketFailed(f"the step {step} asks for the change of a locked test:\n\n{read(unlock)}\n")
            unlocks += 1
            answer_request(ticket, commits)
            unlock.unlink()
            note = f" Read .scratch/{ticket}/night-unlock-request.md first: it answers your last request."
        elif window.is_file() and windows < MAX_REQUESTS:
            windows += 1
            answer_window_request(ticket, window)
            note = (f" The last session asked for window runs. Read .scratch/{ticket}/window-result.md, then finish the step. "
                    f"{MAX_REQUESTS - windows} requests are left.")
        else:
            return


def answer_request(ticket, commits):
    """A session that did not write the code judges the request and changes the test, or refuses."""
    git("add", "--intent-to-add", ".")
    code = ("diff", "HEAD", "--", ".", ":(exclude)tests/acceptance")
    before = git(*code)
    for name in commits:
        lock_script("unlock", name)
    step = "unlock-request"
    session(ticket, step, f"You did not write the code of {ticket}. Its author asks in .scratch/{ticket}/{step}.md for the "
            "change of a locked test. Compare the test with PLAN, the architecture doc, docs/DECISIONS.md, the ticket "
            f"and .scratch/{ticket}/answers.md. When the test contradicts them or is broken, change only the wrong lines, "
            "keep the test as strict as the rule, and add the file, the lines, the reason and the old and new text to "
            f".scratch/{ticket}/unlocks.md. When the code is wrong, change nothing and say why. Change nothing outside "
            "tests/acceptance/. The verdict is pass when you changed the test." + ask_verdict(ticket, step))
    if git(*code) != before:
        raise TicketFailed("the unlock step changed files outside tests/acceptance/")
    if has_passed(ticket, step):
        commits.update(commit_older_tests(ticket))
        lock_script("lock", ticket)  # commits a change of the own tests
        commits[ticket] = git("log", "-1", "--format=%h", "--", folder_of(ticket))
        save_commits(ticket, commits)
        report("- a locked test changed after the code existed: **read it first**, "
               f"see .scratch/{ticket}/unlocks.md")
    else:
        git("restore", "--staged", "--worktree", "--", "tests/acceptance")
    for name in commits:
        lock_script("lock", name)


def work(ticket):
    if status(ticket) == "blocked":
        design_step(ticket)
    text = ticket_text(ticket)
    gate = "[owner]" in text
    commits = {}
    if gate:
        session(ticket, "gate", f'Do the work of Claude in "Gate tickets" of CLAUDE.md for {ticket}. The branch exists.')
    else:
        plan_step(ticket)
        if "[test]" in text:
            commits = tests_step(ticket)
        check_tests(ticket, commits)
        if status(ticket) == "done" and has_kept(ticket, "ship", "code-review"):
            report("- ship: done in an earlier run, no code changed since")
        else:
            build(ticket, commits, "ship", f"/core:ship {ticket}")
            keep_passed(ticket, "ship")
        if has_kept(ticket, "code-review"):
            report("- code-review: passed in an earlier run, no code changed since")
        else:
            git("add", "--intent-to-add", ".")  # review-diff does not see untracked files
            judged(ticket, "code-review", f"Run the skill core:review-diff for {ticket}. The scope is everything that "
                   "differs from main, committed or not. Fix the findings that hold, run core:ship again for the "
                   "criteria that a fix voids, and review again, up to three rounds. Before a probe runs for longer "
                   "than two minutes, look for a shorter one. The verdict is fail when an important finding is still "
                   "open.", run=lambda ticket, step, prompt: build(ticket, commits, step, prompt))

    wanted = "needs-owner-check" if gate else "done"
    fixes = 2 * MAX_FIXES if NO_STOPS else MAX_FIXES
    for fix in range(fixes + 1):
        failure = run_checks(f"{ticket}-{fix}")
        if not failure and status(ticket) != wanted:
            failure = f"the ticket has the status {status(ticket)}, not {wanted}, so something in it is not finished"
        if not failure and not gate:
            failure = check_window(ticket)
        if not failure:
            break
        if fix == fixes:
            raise TicketFailed(f"a check still fails after {fixes} fixes: {failure}")
        build(ticket, commits, f"fix{fix + 1}", f"A final check of {ticket} fails: {failure}. Find the cause and fix it. "
                "Change no locked test, weaken no check, and set no status that the results do not prove. Then update the results in the ticket.")
    report("- checks: debug, release, format, lint and the window run passed")
    return commits


def finish(ticket, commits):
    choices = [line[1:] for line in git("diff", "main", "--", "docs/DECISIONS.md").splitlines()
               if line.startswith("+") and "night choice" in line]
    title = ticket_text(ticket).splitlines()[0].lstrip("# ")
    git("add", "-A")
    git("commit", "--allow-empty", "-m", f"{title}\n\nBuilt in a night run. Owner review pending.")
    for name in commits:
        lock_script("unlock", name)
    git("switch", "main")
    git("merge", "--no-ff", "-m", f"Merge {ticket}", ticket)
    report(f"- **merged** into the local main as {git('rev-parse', '--short', 'HEAD')}. "
           f"Diff: `git diff HEAD^1 HEAD` at that commit")
    older = [name for name in commits if name != ticket]
    if older:
        report(f"- changed locked tests of {', '.join(older)}: see .scratch/{ticket}/unlocks.md")
    report(f"- night choices to review: {len(choices)}")
    for choice in choices:
        report(f"  - {choice}")


def run_ticket(ticket):
    """Returns True when the ticket is merged. Leaves a clean main in every other case."""
    report(f"\n## {ticket}\n")
    if status(ticket) not in (("todo", "blocked") if NO_STOPS else ("todo",)):
        report(f"- **skipped**: the status is {status(ticket)}")
        return False
    depends = re.search(r"^Depends on:(.*)$", ticket_text(ticket), re.M)
    missing = [name for name in re.findall(r"T\d+", depends.group(1) if depends else "")
               if status(full_name(name)) not in (("done", "needs-owner-check") if NO_STOPS else ("done",))]
    if missing:
        report(f"- **skipped**: {', '.join(missing)} not done")
        return False
    try:
        scratch(ticket, "").mkdir(parents=True, exist_ok=True)
        scratch(ticket, "stopped.md").unlink(missing_ok=True)
        if git("branch", "--list", ticket):
            git("switch", ticket)
            git("merge", "--no-edit", "main")
        else:
            git("switch", "-c", ticket)
        finish(ticket, work(ticket))
        return True
    except TicketFailed as error:
        report(f"- **not finished**: {error}")
        if (ROOT / ".git" / "MERGE_HEAD").exists():
            git("merge", "--abort")
        if git("branch", "--show-current") != "main":
            if git("status", "--porcelain"):
                git("add", "-A")
                git("commit", "-m", f"{ticket}: unfinished night run")
            git("switch", "main")
        for name in json.loads(read(scratch(ticket, "tests-commits.json")) or "{}"):
            lock_script("unlock", name)  # another ticket may need these tests. A new start locks them again
        report(f"- the work is on the branch `{ticket}`, the logs are in {LOGS}")
        return False


# --- start ---


def preflight():
    if git("branch", "--show-current") != "main" or git("status", "--porcelain"):
        sys.exit("start on main with a clean tree")
    if "AC Power" not in subprocess.run(["pmset", "-g", "batt"], capture_output=True, text=True).stdout:
        sys.exit("connect the power: macOS sleeps on battery")
    # Its permission hook waits for a click for up to 24 h.
    found = subprocess.run(["pgrep", "-fil", "open ?island"], capture_output=True, text=True).stdout
    if any("OpenIslandHooks" not in line for line in lines(found)):
        sys.exit("quit Open Island first")
    subprocess.Popen(["caffeinate", "-is", "-w", str(os.getpid())])


def check_setup():
    print("running all checks on this tree ...", flush=True)
    failure = run_checks("setup")
    print(f"FAILED: {failure}" if failure else "checks: passed")
    window = run_window(WINDOW_RUN, LOGS / "setup-window.log")
    print(f"FAILED: {window}, see {LOGS / 'setup-window.log'}" if window else "window: passed")
    print("starting the test skill in an empty repository ...", flush=True)
    with tempfile.TemporaryDirectory() as temp:
        subprocess.run(["git", "init", "-q", temp], check=True)
        try:
            answer = claude("/core:write-test-scenarios probe: none", temp, "--model", "haiku").get("result")
        except TicketFailed as error:
            sys.exit(f"FAILED: {error}")
    print(f"answer of the skill:\n{answer}\n")
    print("The skill works when the answer speaks of a missing plan or missing criteria.")
    print("It does not work when the answer says that the command is unknown or not allowed.")
    sys.exit(1 if failure or window else 0)


def parse_tickets(args):
    """Fills UNLOCKS and returns the full ticket names."""
    tickets = []
    for arg in args:
        ticket, _, unlocks = arg.partition(":")
        tickets.append(full_name(ticket))
        UNLOCKS[tickets[-1]] = tuple(full_name(name) for name in unlocks.split(",") if name)
    return tickets


def self_test():
    """Runs the ticket flow in a temporary repository with a stub for Claude and for the checks."""
    global ROOT, LOGS, NO_STOPS, RETRY_SECONDS, claude, run_checks, run_window
    source = ROOT
    assert parse_result('{"result": "a"}') == {"result": "a"}
    assert parse_result('[{"type": "system"}, {"type": "result", "result": "b"}]')["result"] == "b"
    assert is_finished(0, {}) and is_finished(1, {"terminal_reason": "completed", "is_error": False})
    assert not is_finished(1, {}) and not is_finished(0, {"is_error": True, "terminal_reason": "completed"})
    unchecked = {"is_error": True, "terminal_reason": "completed", "errors": ["Auto mode ... [auto_mode_unchecked]"]}
    assert is_finished(1, unchecked) and not is_finished(1, {**unchecked, "errors": [*unchecked["errors"], "API error"]})
    assert not is_finished(1, {**unchecked, "terminal_reason": "aborted"})
    assert parse_result("no JSON") is None and parse_result("[]") is None
    with tempfile.TemporaryDirectory() as temp:
        ROOT = pathlib.Path(temp).resolve() / "repo"
        LOGS = ROOT.parent / "logs"
        LOGS.mkdir()
        (ROOT / "docs" / "tickets").mkdir(parents=True)
        (ROOT / "tools").mkdir()
        (ROOT / "tools" / "lock_tests.py").write_text((source / "tools" / "lock_tests.py").read_text())
        (ROOT / ".gitignore").write_text(".scratch/\n.claude/\n")
        (ROOT / "docs" / "PLAN.md").write_text("plan\n")
        for name, depends, check in (("T1-a", "none", "[test]"), ("T2-b", "T1", "[test]"), ("T3-c", "T2", "[test]"),
                                     ("T4-d", "T1", "[owner]"), ("T5-e", "T1", "[test]"), ("T6-f", "T1", "[test]"),
                                     ("T7-g", "T1", "[test]"), ("T8-h", "T1", "[test]"),
                                     ("T9-i", "T1", "[test]"), ("T10-j", "T1", "[test]"), ("T11-k", "T1", "[test]"),
                                     ("T12-l", "T1", "[test]"), ("T13-m", "T1", "[test]"),
                                     ("T14-n", "T1", "[test]"), ("T15-o", "T4", "[test]"), ("T16-p", "T15", "[test]")):
            (ROOT / "docs" / "tickets" / f"{name}.md").write_text(
                f"# {name}\n\nStatus: {'blocked' if name == 'T16-p' else 'todo'}\nDepends on: {depends}\n\n- [ ] {check} x\n")
        git("init", "-q", "-b", "main")
        for key, value in {"user.name": "t", "user.email": "t@t", "commit.gpgsign": "false"}.items():
            git("config", key, value)
        git("add", "-A")
        git("commit", "-q", "-m", "start")

        asked = []  # T9 and T11 ask for one change of a test each
        offline = [True]  # the first session fails once

        def stub(prompt, cwd, *extra):
            ticket, step = extra[1].split()[1:]
            if offline:
                offline.clear()
                raise TicketFailed("no network")
            tests = ROOT / "tests" / "acceptance" / ticket
            page = ROOT / "docs" / "tickets" / f"{ticket}.md"
            if step == "design":
                page.write_text(page.read_text().replace("blocked", "todo") + "design\n")
            elif step == "design-review":
                verdict_file(ticket, step).write_text("Verdict: pass\n")
            elif step == "plan":
                scratch(ticket, "plan.md").write_text("Confirmed: night\n## Worry line\nw1\nw2\n## Steps\n")
            elif step == "tests":
                assert prompt == f"/core:write-test-scenarios {ticket}: w1 w2"
                tests.mkdir(parents=True)
                (tests / "a.cpp").write_text("test")
                (ROOT / "tests" / "support.h").write_text(ticket)
                if ticket == "T8-h":
                    (ROOT / "tests" / "acceptance" / "T1-a" / "a.cpp").write_text("not approved")
            elif step == "unlock" and ticket == "T7-g":
                assert "tests/acceptance/T1-a" in prompt
                (ROOT / "tests" / "acceptance" / "T1-a" / "a.cpp").write_text("new rule")
            elif step in ("ship", "gate"):
                (ROOT / f"{ticket}.cpp").write_text("code")
                page.write_text(page.read_text().replace("todo", "done" if step == "ship" else "needs-owner-check"))
                if ticket == "T2-b":
                    (ROOT / "docs" / "PLAN.md").write_text("changed\n")
                if ticket == "T15-o" and "window-result.md" not in prompt:
                    scratch(ticket, "window-request.txt").write_text("build/debug/project341 --ticks 5\nbuild/debug/project341 --chars-a bolt,mast\nrm -rf x\n")
                    return {"session_id": "s"}
                if ticket in ("T9-i", "T11-k") and ticket not in asked:
                    asked.append(ticket)
                    scratch(ticket, "unlock-request.md").write_text("the test is wrong")
                if ticket == "T10-j":
                    (ROOT / "tests" / "acceptance" / "T1-a" / "a.cpp").write_text("weaker")
                if ticket == "T5-e":
                    (tests / "a.cpp").write_text("weaker")
                if ticket == "T12-l" and "The last session of this step stopped" not in prompt:
                    (ROOT / "docs" / "PLAN.md").write_text("changed\n")
                    scratch(ticket, "stopped.md").write_text("which option?")
                if ticket in ("T6-f", "T13-m"):
                    scratch(ticket, "stopped.md").write_text("PLAN is not clear")
            elif step == "code-review" and ticket == "T1-a":  # a failed session with a pass
                scratch(ticket, f"night-{step}.md").write_text("Verdict: pass\n")
                raise TicketFailed("a bad exit code")
            elif step in ("test-review", "code-review"):
                scratch(ticket, f"night-{step}.md").write_text("fine\n**Verdict: pass**\n\n")
            elif step == "unlock-request":
                (ROOT / "tests" / "acceptance" / "T1-a" / "a.cpp").write_text(ticket)
                (tests / "a.cpp").write_text("right")
                verdict_file(ticket, step).write_text(f"Verdict: {'pass' if ticket == 'T9-i' else 'fail'}\n")
            return {"session_id": "s", "total_cost_usd": 1}

        failures = ["`ctest` failed", None]  # T1 needs one fix, every later run passes
        claude = stub
        RETRY_SECONDS = 0
        run_checks = lambda name: failures.pop(0) if failures else None
        ran = []

        def run_window(command, log):
            ran.append(command)
            return NO_DISPLAY if len(ran) == 1 else ""

        merged = [ticket for ticket in parse_tickets(["T1", "T2", "T3", "T4", "T5", "T6", "T7:T1", "T8"]) if run_ticket(ticket)]
        assert read(ROOT / "tests" / "acceptance" / "T1-a" / "a.cpp") == "new rule"
        NO_STOPS = True
        merged += [ticket for ticket in parse_tickets(["T9", "T10", "T11", "T12", "T13"]) if run_ticket(ticket)]
        text = (LOGS / "report.md").read_text()
        assert merged == ["T1-a", "T4-d", "T7-g", "T9-i", "T10-j", "T11-k", "T12-l"], merged
        assert "fix1: finished" in text
        assert "only the owner may change docs/PLAN.md" in text
        assert "**skipped**: T2 not done" in text
        assert text.count("the code work changed acceptance tests") == 2  # T5 fails, T10 is restored
        assert "Claude changed docs/PLAN.md" in text
        assert "changed" in read(LOGS / "T12-l-docs_PLAN.md.diff")
        assert text.count("gets the order to take its recommended option") == 1 + 3  # T12, and T13 until it gives up
        assert "PLAN is not clear" in text
        assert "only the owner may change tests/acceptance/T1-a/a.cpp" in text
        assert "no network. It runs again" in text and "a bad exit code. Its verdict is pass" in text
        assert read(ROOT / "tests" / "acceptance" / "T1-a" / "a.cpp") == "T9-i"  # the request of T11 was refused
        assert read(ROOT / "tests" / "acceptance" / "T9-i" / "a.cpp") == "right"
        assert read(ROOT / "tests" / "acceptance" / "T11-k" / "a.cpp") == "test"
        assert text.count("**read it first**") == 1

        assert "window not checked" in text and "did not run" in ticket_text("T1-a")

        # An open gate does not hold up T15, which asks for a window run. T16 is blocked and gets a design.
        assert run_ticket("T15-o") and run_ticket("T16-p") and status("T4-d") == "needs-owner-check"
        assert {"build/debug/project341 --ticks 5", "build/debug/project341 --chars-a bolt,mast"} <= set(ran) and "rm -rf x" not in ran
        assert "refused" in read(scratch("T15-o", "window-result.md")) and "design" in ticket_text("T16-p")
        NO_STOPS = False
        assert not run_ticket("T15-o") and "T16-p: night design" in git("log", "--format=%s")
        NO_STOPS = True

        # A red check, then a second run: the ship and the review of the first run count.
        ticket = "T14-n"
        run_checks = lambda name: "red"
        assert not run_ticket(ticket)
        run_checks = lambda name: None
        assert run_ticket(ticket)
        text = (LOGS / "report.md").read_text()
        assert "ship: done in an earlier run" in text and "code-review: passed in an earlier run" in text
        assert json.loads(read(ROOT / ".claude" / "settings.local.json"))["permissions"]["deny"] == []
        assert "T1-a: change of locked tests for T7-g" in git("log", "--format=%s")
        assert git("branch", "--show-current") == "main" and not git("status", "--porcelain")
        assert read(ROOT / "docs" / "PLAN.md") == "plan\n" and not (ROOT / "T5-e.cpp").exists()
        assert "T1-a: acceptance tests" in git("log", "--format=%s") and "T1-a: test support" in git("log", "--format=%s")
        assert '"Edit(/tests/acceptance/T1-a/**)"' not in read(ROOT / ".claude" / "settings.local.json")
    print("self-test passed")


def main():
    global LOGS, NO_STOPS
    args = sys.argv[1:]
    if args == ["--self-test"]:
        return self_test()
    if args[:1] == ["--no-stops"]:
        NO_STOPS = True
        args = args[1:]
    if not args or (args[0].startswith("-") and args != ["--check"]):
        sys.exit(__doc__)
    tickets = [] if args == ["--check"] else parse_tickets(args)
    LOGS = ROOT / ".scratch" / "night" / f"{datetime.datetime.now():%Y-%m-%d-%H%M}"
    LOGS.mkdir(parents=True)
    if not tickets:
        return check_setup()
    preflight()
    report(f"# Night run {LOGS.name}\n\nmain before: {git('rev-parse', '--short', 'HEAD')}. Nothing is pushed."
           f"{' Mode: no stops.' if NO_STOPS else ''}")
    try:
        merged = [ticket for ticket in tickets if run_ticket(ticket)]
        gates = [page.stem for page in sorted((ROOT / "docs" / "tickets").glob("T*.md")) if status(page.stem) == "needs-owner-check"]
        if gates:
            report(f"\nOpen OWNER CHECKS: {', '.join(gates)}. Nobody has played these.")
        report(f"\n## Summary\n\nMerged: {', '.join(merged) or 'none'}, {len(merged)} of {len(tickets)}.")
    except (NightFailed, TicketFailed, subprocess.CalledProcessError) as error:
        report(f"\n**The night stopped**: {error}. The repository is as the last step left it.")
        sys.exit(1)


if __name__ == "__main__":
    main()
