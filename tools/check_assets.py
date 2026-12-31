#!/usr/bin/env python3
"""Checks that every art file has a CC0 source row in assets/sources.toml (PLAN 10, "Art sources").

Usage: check_assets.py
       check_assets.py --self-test

The macOS CI job runs both forms. The art files are the files under assets/textures/,
assets/models/ and assets/sky/. A file whose name starts with a dot is no art file. The script
prints one line for each problem and exits with 1 on any problem:

- a file with no row;
- a row with no file;
- a licence that is not CC0-1.0;
- a source outside the list: the address must be https on quaternius.com, ambientcg.com or
  polyhaven.com, or on a subdomain of one of them;
- a row with a missing key, an empty value, or a `downloaded` that is no date.

Two rows may name one path: a file can be built from two packs. --self-test builds each fault
in a temporary folder and prints one line `self-test: found <fault>` for each fault it found.
"""

import datetime
import pathlib
import sys
import tempfile
import tomllib
import urllib.parse

ART_FOLDERS = ("assets/textures", "assets/models", "assets/sky")
SOURCES_FILE = "assets/sources.toml"
KEYS = ("path", "pack", "address", "file", "licence", "downloaded")
SOURCES = ("quaternius.com", "ambientcg.com", "polyhaven.com")
LICENCE = "CC0-1.0"


def art_files(root):
    """Returns the art files under root, as paths from root. A missing folder holds no file."""
    found = set()
    for folder in ART_FOLDERS:
        if not (root / folder).is_dir():
            continue
        for path in (root / folder).rglob("*"):
            # `rglob` does not enter a linked folder, so a link counts as a file and needs a row.
            if (path.is_file() or path.is_symlink()) and not path.name.startswith("."):
                found.add(path.relative_to(root).as_posix())
    return found


def load_rows(root):
    """Returns the rows of the sources file and the problems of the file itself.

    A missing file has no row.
    """
    path = root / SOURCES_FILE
    if not path.is_file():
        return [], []
    try:
        with path.open("rb") as file:
            data = tomllib.load(file)
    except (tomllib.TOMLDecodeError, UnicodeDecodeError) as error:
        return [], [f"{SOURCES_FILE}: {error}"]
    rows = data.get("file", [])
    if not isinstance(rows, list) or not all(isinstance(row, dict) for row in rows):
        return [], [f"{SOURCES_FILE}: `file` is not a list of [[file]] tables"]
    return rows, []


def is_listed_source(address):
    """True for an https address on a host of SOURCES or on a subdomain of one."""
    try:
        parts = urllib.parse.urlsplit(address)
        host = parts.hostname or ""
    except ValueError:
        return False
    # The host is compared whole, or as a suffix after a dot: `quaternius.com.example.org` and
    # `notquaternius.com` are other hosts.
    listed = any(host == source or host.endswith("." + source) for source in SOURCES)
    return parts.scheme == "https" and listed


def row_problems(row, files):
    """Returns the problems of one row, without the place of the row."""
    found = []
    for key in KEYS:
        if key not in row:
            found.append(f"the key `{key}` is missing")
        elif key == "downloaded":
            # A TOML date with a time is a datetime, which is a date too. Only the plain date
            # counts.
            if type(row[key]) is not datetime.date:
                found.append("`downloaded` is not a date such as 2026-12-31")
        elif not isinstance(row[key], str) or not row[key].strip():
            found.append(f"the value of `{key}` is empty or no text")
    if found:
        return found
    if row["path"] not in files:
        found.append(f"the row has no file under {', '.join(ART_FOLDERS)}")
    if row["licence"] != LICENCE:
        found.append(f"the licence `{row['licence']}` is not `{LICENCE}`")
    if not is_listed_source(row["address"]):
        found.append(f"the source `{row['address']}` is not https on {', '.join(SOURCES)}")
    return found


def problems(root):
    """Returns one line for each problem of the art files and the rows under root."""
    files = art_files(root)
    rows, found = load_rows(root)
    # A path that is no text is a problem of its row, and a set cannot hold every such value.
    paths = {row["path"] for row in rows if isinstance(row.get("path"), str)}
    for name in sorted(files - paths):
        found.append(f"{name}: the file has no row in {SOURCES_FILE}")
    for number, row in enumerate(rows, start=1):
        for problem in row_problems(row, files):
            found.append(f"{SOURCES_FILE}: row {number} ({row.get('path', 'no path')}): {problem}")
    return found


SELF_TEST_FILES = (
    "assets/models/gun.glb",
    "assets/textures/floor/albedo.png",
    "assets/sky/px.png",
)

SELF_TEST_ADDRESSES = (
    "https://quaternius.com/packs/pack.html",
    "https://docs.ambientcg.com/pack",
    "https://polyhaven.com/a/pack",
)


def set_row(**values):
    """Returns a change of the clean tree that sets these values in the first row."""
    return lambda files, rows: rows[0].update(values)


# The name of each fault, and its variants: a change of the clean tree, and the words that the
# one problem line must hold.
SELF_TEST_FAULTS = [
    (
        "a file with no row",
        [(lambda files, rows: files.append("assets/sky/nx.png"), "nx.png: the file has no row")],
    ),
    (
        "a row with no file",
        [(lambda files, rows: files.remove("assets/models/gun.glb"), "the row has no file")],
    ),
    (
        "a licence that is not CC0-1.0",
        [
            (set_row(licence="CC-BY-4.0"), "the licence `CC-BY-4.0`"),
            (set_row(licence="CC0"), "the licence `CC0`"),
        ],
    ),
    (
        "a source outside the list",
        [
            (set_row(address=address), f"the source `{address}`")
            for address in (
                "https://quaternius.com.example.org/",
                "https://notquaternius.com/",
                "https://quaternius.com@example.org/",
                "http://quaternius.com/",
                "https://[quaternius.com/",
            )
        ],
    ),
    (
        "a row with a missing key",
        [
            (lambda files, rows: rows[0].pop("pack"), "the key `pack` is missing"),
            (set_row(file=" "), "the value of `file` is empty"),
            (set_row(downloaded="2026-12-31"), "`downloaded` is not a date"),
        ],
    ),
]


def toml_value(value):
    """Returns a date or a plain text as a TOML value."""
    return value.isoformat() if isinstance(value, datetime.date) else f'"{value}"'


def self_test_problems(change=None):
    """Builds the clean tree in a temporary folder, with one change, and returns its problems."""
    # The clean tree has a hidden file with no row, and two rows for its last file.
    files = [*SELF_TEST_FILES, "assets/models/.gitkeep"]
    rows = [
        {
            "path": name,
            "pack": "Pack",
            "address": address,
            "file": "Pack/file",
            "licence": LICENCE,
            "downloaded": datetime.date(2026, 12, 31),
        }
        for name, address in zip(SELF_TEST_FILES, SELF_TEST_ADDRESSES)
    ]
    rows.append(dict(rows[-1], pack="Second pack"))
    if change is not None:
        change(files, rows)
    lines = []
    for row in rows:
        lines.append("[[file]]")
        lines.extend(f"{key} = {toml_value(value)}" for key, value in row.items())
    with tempfile.TemporaryDirectory() as folder:
        root = pathlib.Path(folder)
        for name in [*files, SOURCES_FILE]:
            (root / name).parent.mkdir(parents=True, exist_ok=True)
            (root / name).write_bytes(b"")
        (root / SOURCES_FILE).write_text("\n".join(lines) + "\n", encoding="utf-8")
        return problems(root)


def self_test():
    """Checks the clean tree, an empty folder, a broken sources file, a link and each fault.

    Returns the exit code.
    """
    failures = []
    clean = self_test_problems()
    if clean:
        failures.append(f"expected no problem in the clean tree, got {clean}")
    with tempfile.TemporaryDirectory() as folder:
        empty = problems(pathlib.Path(folder))
    if empty:
        failures.append(f"expected no problem in an empty folder, got {empty}")
    with tempfile.TemporaryDirectory() as folder:
        root = pathlib.Path(folder)
        (root / "assets/models").mkdir(parents=True)
        for text, words in (("[[file]", SOURCES_FILE), ('file = "x"', "`file` is not a list")):
            (root / SOURCES_FILE).write_text(text, encoding="utf-8")
            found = problems(root)
            if len(found) != 1 or words not in found[0]:
                failures.append(f"expected one line with `{words}` for `{text}`, got {found}")
        (root / SOURCES_FILE).unlink()
        (root / "assets/models/link").symlink_to(root, target_is_directory=True)
        found = problems(root)
        if len(found) != 1 or "link: the file has no row" not in found[0]:
            failures.append(f"expected one line for a linked folder with no row, got {found}")

    for fault, variants in SELF_TEST_FAULTS:
        missed = []
        for change, words in variants:
            found = self_test_problems(change)
            if len(found) != 1 or words not in found[0]:
                missed.append(f"expected one line with `{words}`, got {found}")
        if missed:
            failures.extend(f"did not find {fault}: {line}" for line in missed)
        else:
            print(f"self-test: found {fault}")

    for failure in failures:
        print(f"self-test: {failure}")
    return 1 if failures else 0


def main():
    if sys.argv[1:] == ["--self-test"]:
        return self_test()
    if len(sys.argv) != 1:
        print(__doc__, file=sys.stderr)
        return 2
    root = pathlib.Path(__file__).resolve().parent.parent

    # The exit code comes from the printed lines, so a printed problem always fails the run.
    found = problems(root)
    for line in found:
        print(line)
    if found:
        return 1
    print(f"check_assets: {len(art_files(root))} files, {len(load_rows(root)[0])} rows, no problem")
    return 0


if __name__ == "__main__":
    sys.exit(main())
