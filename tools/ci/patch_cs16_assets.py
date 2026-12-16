#!/usr/bin/env python3
"""Keep the pre-staged NextClient assets when the CS16 CMake project configures.

cs16-client's root CMakeLists.txt does

    file(REMOVE_RECURSE ${EXTRAS_OUTPUT})
    file(COPY ${EXTRAS_FILES} ... DESTINATION ${EXTRAS_OUTPUT})

on every configure, which would delete the NextClient asset tree that CI stages
into android/app/src/main/assets before Gradle runs.  Dropping the removal turns
the copy into a merge: the upstream extras land on top of the NextClient files,
which is exactly the layering the launcher APK needs.  Using one asset directory
also avoids AGP's "Duplicate resources" failure that a second Gradle asset
source set produces for the files both trees share.
"""
from __future__ import annotations

import sys

NEEDLE = "file(REMOVE_RECURSE ${EXTRAS_OUTPUT})"
REPLACEMENT = (
    "# CI stages the NextClient assets here before Gradle runs; keep them so the\n"
    "\t# extras COPY below merges instead of wiping the tree.\n"
    "\t# file(REMOVE_RECURSE ${EXTRAS_OUTPUT})"
)


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <cs16-client/CMakeLists.txt>", file=sys.stderr)
        return 2

    path = sys.argv[1]
    with open(path, "r", encoding="utf-8") as f:
        text = f.read()

    if "CI stages the NextClient assets" in text:
        print(f"{path}: asset merge already enabled")
        return 0

    if NEEDLE not in text:
        print(f"{path}: could not find '{NEEDLE}'", file=sys.stderr)
        return 1

    text = text.replace(NEEDLE, REPLACEMENT, 1)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print(f"{path}: extras now merge into the pre-staged assets")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
