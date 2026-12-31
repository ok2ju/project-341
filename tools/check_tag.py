#!/usr/bin/env python3
"""Checks a release tag against the version of the root CMakeLists.txt (decision 653).

    python3 tools/check_tag.py <tag>

Exit code 0: the tag is `v<version>` or `v<version>-<suffix>`, as in v1.2.3 and v1.2.3-rc1. The
suffix holds letters, digits and dots. Exit code 1: any other tag. The release job of CI runs this
before it publishes.
"""

import re
import sys
from pathlib import Path


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    cmake = (Path(__file__).resolve().parent.parent / "CMakeLists.txt").read_text()
    version = re.search(r"^project\([^)]*\bVERSION (\d+\.\d+\.\d+)", cmake, re.MULTILINE)
    if not version:
        sys.exit("CMakeLists.txt has no line project(... VERSION <major>.<minor>.<patch>)")
    tag = sys.argv[1]
    if not re.fullmatch(re.escape("v" + version.group(1)) + r"(-[0-9A-Za-z.]+)?", tag):
        sys.exit(f"the tag {tag} does not fit the version {version.group(1)} of CMakeLists.txt")


if __name__ == "__main__":
    main()
