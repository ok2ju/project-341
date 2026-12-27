#!/usr/bin/env python3
"""Locks and unlocks the acceptance tests of one ticket. The owner runs it; Claude never does.

Usage: lock_tests.py lock <ticket>
       lock_tests.py unlock <ticket>
       lock_tests.py --self-test

lock    commits tests/acceptance/<ticket>/ and nothing else, if it has changes, then adds the deny
        rule `Edit(/tests/acceptance/<ticket>/**)` to .claude/settings.local.json. It prints the
        tests commit, which step 6 of CLAUDE.md compares against.
unlock  removes the rule.

It works on the git checkout of the current folder, so each worktree has its own locks.
"""

import json
import pathlib
import subprocess
import sys
import tempfile


def git(root, *args):
    result = subprocess.run(["git", *args], cwd=root, capture_output=True, text=True)
    if result.returncode != 0:
        sys.exit(f"git {args[0]} failed: {(result.stderr or result.stdout).strip()}")
    return result.stdout.strip()


def change_rule(root, ticket, locked):
    """Adds or removes the deny rule and keeps every other setting."""
    path = root / ".claude" / "settings.local.json"
    settings = json.loads(path.read_text()) if path.exists() else {}
    deny = settings.setdefault("permissions", {}).setdefault("deny", [])
    rule = f"Edit(/tests/acceptance/{ticket}/**)"
    if (rule in deny) == locked:
        return False
    if locked:
        deny.append(rule)
    else:
        deny.remove(rule)
    path.parent.mkdir(exist_ok=True)
    path.write_text(json.dumps(settings, indent=2) + "\n")
    return True


def lock(root, ticket):
    folder = f"tests/acceptance/{ticket}"
    if git(root, "status", "--porcelain", "--", folder):
        git(root, "add", "--", folder)
        git(root, "commit", "-m", f"{ticket}: acceptance tests", "--", folder)
    commit = git(root, "log", "-1", "--format=%h", "--", folder)
    if not commit:
        sys.exit(f"{folder} has no files to lock")
    change_rule(root, ticket, True)
    print(f"locked {ticket}, tests commit {commit}")
    rest = git(root, "status", "--short")
    if rest:
        print(f"not committed:\n{rest}")


def unlock(root, ticket):
    print(f"unlocked {ticket}" if change_rule(root, ticket, False) else f"{ticket} was not locked")


def self_test():
    with tempfile.TemporaryDirectory() as temp:
        root = pathlib.Path(temp)
        git(root, "init", "-q")
        for key, value in {"user.name": "t", "user.email": "t@t", "commit.gpgsign": "false"}.items():
            git(root, "config", key, value)
        settings = root / ".claude" / "settings.local.json"
        settings.parent.mkdir()
        settings.write_text('{"model": "x", "permissions": {"deny": ["Read(a)"]}}')
        tests = root / "tests" / "acceptance" / "T1"
        tests.mkdir(parents=True)
        (tests / "a.cpp").write_text("a")
        (root / "other.cpp").write_text("b")
        git(root, "add", "other.cpp")

        lock(root, "T1")
        assert git(root, "show", "--name-only", "--format=") == "tests/acceptance/T1/a.cpp"
        assert "A  other.cpp" in git(root, "status", "--porcelain")
        rule = "Edit(/tests/acceptance/T1/**)"
        assert json.loads(settings.read_text())["permissions"]["deny"] == ["Read(a)", rule]

        lock(root, "T1")  # a second lock adds no commit and no second rule
        assert git(root, "rev-list", "--count", "HEAD") == "1"
        assert json.loads(settings.read_text())["permissions"]["deny"].count(rule) == 1

        unlock(root, "T1")
        assert json.loads(settings.read_text()) == {"model": "x", "permissions": {"deny": ["Read(a)"]}}
    print("self-test passed")


def main():
    args = sys.argv[1:]
    if args == ["--self-test"]:
        self_test()
        return
    if len(args) != 2 or args[0] not in ("lock", "unlock"):
        sys.exit(__doc__)
    root = pathlib.Path(git(".", "rev-parse", "--show-toplevel"))
    command, ticket = args
    if not (root / "docs" / "tickets" / f"{ticket}.md").is_file():
        sys.exit(f"no ticket docs/tickets/{ticket}.md")
    (lock if command == "lock" else unlock)(root, ticket)


if __name__ == "__main__":
    main()
