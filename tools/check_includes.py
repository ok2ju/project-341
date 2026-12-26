#!/usr/bin/env python3
"""Checks the module borders of ADR 4 and 5 in the .h and .cpp files under one folder.

Usage: check_includes.py <folder>
       check_includes.py --self-test

The build runs it on src/ as the test `check_includes`, and with --self-test as the test
`check_includes_self_test`. It prints one line `file:line: text [reason]` for each finding and
exits with 1 on any finding:

- an #include of a module that the "May use" column of ADR 4 forbids;
- <chrono>, <ctime>, <random> or <thread> in sim or bots;
- a call of restoreState. Only tests and tools may call it (ADR 6.5);
- a source file outside the module folders of ADR 4.
"""

import pathlib
import re
import subprocess
import sys
import tempfile

# ADR 4, column "May use". A module may always include its own headers.
MAY_USE = {
    "core": set(),
    "map": {"core"},
    "sim": {"core", "map"},
    "bots": {"core", "map", "sim"},
    "render": {"core", "map", "sim"},
    "audio": {"core", "map", "sim"},
    "ui": {"core", "map", "sim", "render"},
    "app": {"core", "map", "sim", "bots", "render", "audio", "ui"},
}

# sim and bots count ticks and use their own seeded generators (ADR 12).
NO_CLOCK_MODULES = {"sim", "bots"}
BANNED_HEADERS = {"chrono", "ctime", "random", "thread"}

INCLUDE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]')

# The declaration `void restoreState(` and the definition `void World::restoreState(` are not
# calls. Every other use of the name is.
RESTORE_CALL = re.compile(r"(?<!void )(?<!void World::)restoreState\(")


def reasons_for(module, line):
    """Returns the rules that this source line of `module` breaks."""
    reasons = []
    include = INCLUDE.match(line)
    if include:
        header = include.group(1)
        # src/ is the include root of every module, so the first folder of the path is the
        # module: "render/x.h", <render/x.h> and "../render/x.h" all name render.
        parts = re.sub(r"^(\.\.?/)+", "", header).split("/")
        target = parts[0]
        if len(parts) > 1 and target in MAY_USE and target != module:
            if target not in MAY_USE[module]:
                reasons.append(f"{module} may not use {target}")
        if module in NO_CLOCK_MODULES and header in BANNED_HEADERS:
            reasons.append(f"{module} may not include <{header}>")
    # ponytail: only `//` comments are cut. A call named inside a /* */ comment is a finding.
    if RESTORE_CALL.search(line.split("//")[0]):
        reasons.append("only tests and tools may call restoreState")
    return reasons


# (module of the file, source line, True when the line must be a finding)
SELF_TEST_ROWS = [
    ("sim", "#include <chrono>", True),
    ("sim", "#include <ctime>", True),
    ("sim", "#include <random>", True),
    ("sim", "#include <thread>", True),
    ("bots", "#include <chrono>", True),
    ("bots", "#include <ctime>", True),
    ("bots", "#include <random>", True),
    ("bots", "#include <thread>", True),
    ("app", "#include <chrono>", False),
    ("core", '#include "map/placeholder.h"', True),
    ("map", '#include "sim/placeholder.h"', True),
    ("sim", '#include "bots/placeholder.h"', True),
    ("sim", '#include "render/placeholder.h"', True),
    ("sim", "#include <render/placeholder.h>", True),
    ("sim", '#include "../render/placeholder.h"', True),
    ("bots", '#include "render/placeholder.h"', True),
    ("render", '#include "audio/placeholder.h"', True),
    ("audio", '#include "ui/placeholder.h"', True),
    ("ui", '#include "app/app.h"', True),
    ("ui", '#include "render/placeholder.h"', False),
    ("bots", '#include "sim/placeholder.h"', False),
    ("sim", '#include "sim/world.h"', False),
    ("sim", "#include <map>", False),
    ("render", "#include <glm/glm.hpp>", False),
    ("app", "world.restoreState(state);", True),
    ("sim", "    restoreState(other);", True),
    ("sim", "    void restoreState(const WorldState &);", False),
    ("sim", "void World::restoreState(const WorldState &state) {", False),
    ("sim", "// tests call restoreState(state)", False),
]

# ADR 4 a second time, so that a wrong edit of MAY_USE fails the self-test. A row is the module of
# the file. Its marks are the included modules, in the order of the rows. `x` must be a finding.
SELF_TEST_PAIRS = """
core    .xxxxxxx
map     ..xxxxxx
sim     ...xxxxx
bots    ....xxxx
render  ...x.xxx
audio   ...xx.xx
ui      ...x.x.x
app     ........
"""

# A small source tree, and the lines that the script must print for it.
SELF_TEST_TREE = {
    "bots/bad.h": '#include "render/x.h"\n',
    "sim/bad.cpp": "#include <chrono>\n",
    "sim/good.h": '#include "core/log.h"\n',
    "sim/notes.txt": "#include <chrono>\n",
    "stray.cpp": "",
}
SELF_TEST_TREE_FINDINGS = [
    ("bots/bad.h", '1: #include "render/x.h" [bots may not use render]'),
    ("sim/bad.cpp", "1: #include <chrono> [sim may not include <chrono>]"),
    ("stray.cpp", "1: [not inside a module folder of ADR 4]"),
]


def self_test():
    """Checks reasons_for on the rows and the pairs, then the whole script on SELF_TEST_TREE.

    Returns the exit code.
    """
    failures = []

    def check(module, line, is_finding):
        if bool(reasons_for(module, line)) != is_finding:
            expected = "a finding" if is_finding else "no finding"
            failures.append(f"expected {expected} in {module}: {line}")

    for module, line, is_finding in SELF_TEST_ROWS:
        check(module, line, is_finding)

    pairs = [row.split() for row in SELF_TEST_PAIRS.strip().splitlines()]
    modules = [module for module, _ in pairs]
    if modules != list(MAY_USE) or any(len(marks) != len(modules) for _, marks in pairs):
        failures.append("SELF_TEST_PAIRS needs one row and one mark for each module of MAY_USE")
    for module, marks in pairs:
        for target, mark in zip(modules, marks):
            check(module, f'#include "{target}/x.h"', mark == "x")

    # The script runs as a program here, so the file scan and the exit code are checked too.
    with tempfile.TemporaryDirectory() as folder:
        root = pathlib.Path(folder)
        for name, text in SELF_TEST_TREE.items():
            (root / name).parent.mkdir(exist_ok=True)
            (root / name).write_text(text, encoding="utf-8")
        run = subprocess.run(
            [sys.executable, __file__, folder], capture_output=True, text=True, check=False
        )
        expected = [f"{root / name}:{text}" for name, text in SELF_TEST_TREE_FINDINGS]
        if run.returncode != 1 or run.stdout.splitlines() != expected:
            failures.append(
                f"expected exit 1 and {expected} for the tree, "
                f"got exit {run.returncode} and {run.stdout.splitlines()}"
            )

    for failure in failures:
        print(f"self-test: {failure}")
    return 1 if failures else 0


def main():
    if sys.argv[1:] == ["--self-test"]:
        return self_test()
    if len(sys.argv) != 2 or not pathlib.Path(sys.argv[1]).is_dir():
        print(__doc__, file=sys.stderr)
        return 2
    root = pathlib.Path(sys.argv[1])

    # The exit code comes from the printed lines, so a printed finding always fails the run.
    findings = []
    for path in sorted(root.rglob("*")):
        if path.suffix not in (".h", ".cpp") or not path.is_file():
            continue
        module = path.relative_to(root).parts[0]
        if module not in MAY_USE:
            findings.append(f"{path}:1: [not inside a module folder of ADR 4]")
            continue
        text = path.read_text(encoding="utf-8", errors="replace")
        for number, line in enumerate(text.splitlines(), start=1):
            for reason in reasons_for(module, line):
                findings.append(f"{path}:{number}: {line.strip()} [{reason}]")
    for finding in findings:
        print(finding)
    return 1 if findings else 0


if __name__ == "__main__":
    sys.exit(main())
