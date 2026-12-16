#!/usr/bin/env python3
"""Add the staged NextClient asset tree to the CS16 launcher APK.

The cs16-client CMake project writes its own generated extras into
android/app/src/main/assets at configure time (it deletes that directory
first), so NextClient assets cannot live there.  They are staged in a
separate directory and added as an extra Gradle asset source set, which
also lets them override the upstream extras where paths overlap.
"""
from __future__ import annotations

import sys


def main() -> int:
    if len(sys.argv) != 2:
        print(f"usage: {sys.argv[0]} <android/app/build.gradle>", file=sys.stderr)
        return 2

    path = sys.argv[1]
    with open(path, "r", encoding="utf-8") as f:
        text = f.read()

    marker = "CS16_NEXTCLIENT_ASSETS"
    if marker in text:
        print(f"{path}: NextClient asset source set already present")
        return 0

    needle = "android {\n"
    if needle not in text:
        print(f"{path}: could not find 'android {{' block", file=sys.stderr)
        return 1

    block = (
        "android {\n"
        "\tsourceSets {\n"
        "\t\tmain {\n"
        "\t\t\tassets.srcDirs += [System.getenv(\"CS16_NEXTCLIENT_ASSETS\")]\n"
        "\t\t}\n"
        "\t}\n"
    )
    text = text.replace(needle, block, 1)
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print(f"{path}: added NextClient assets source set")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
