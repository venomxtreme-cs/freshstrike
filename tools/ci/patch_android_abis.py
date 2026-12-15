#!/usr/bin/env python3
"""Point the Android Gradle projects at exactly the ABIs this workflow built.

AGP's ``android.injected.build.abi`` property accepts a single ABI. Passing
``arm64-v8a,armeabi-v7a`` does not fail: AGP silently keeps the first one, so the
APK ships arm64-only and a 32-bit phone refuses it with
INSTALL_FAILED_NO_MATCHING_ABIS. That is exactly what happened in run 49434405576
(the log shows only ``configureNinjaContinuous[arm64-v8a]``).

Instead of injecting, write the ABI list where each project's native build
actually reads it:

  engine : experimentalProperties["ninja.abiFilters"] = setOf("arm64-v8a", "armeabi-v7a")
  game   : defaultConfig { ndk { abiFilters "arm64-v8a", "armeabi-v7a" } }

Usage:
  patch_android_abis.py engine <build.gradle.kts> <abi> [<abi> ...]
  patch_android_abis.py game   <build.gradle>     <abi> [<abi> ...]
"""

import re
import sys


def read(path):
    with open(path, encoding="utf-8") as f:
        return f.read()


def write(path, text):
    # CI is Linux, so normalise to LF: the files come from git clones and must
    # not gain CRLF just because the helper ran on a Windows checkout.
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)


def engine(path, abis):
    text = read(path)
    literal = "setOf(" + ", ".join('"%s"' % a for a in abis) + ")"
    pattern = re.compile(
        r'experimentalProperties\["ninja\.abiFilters"\]\s*=\s*setOf\([^)]*\)'
    )
    new_text, count = pattern.subn(
        'experimentalProperties["ninja.abiFilters"] = ' + literal, text
    )
    if count != 1:
        sys.exit(
            "expected exactly one ninja.abiFilters line in %s, found %d - "
            "upstream build.gradle.kts changed shape" % (path, count)
        )
    write(path, new_text)
    print("engine abiFilters ->", literal)


def game(path, abis):
    text = read(path)

    # Drop an earlier block so re-running the step stays idempotent.
    text = re.sub(
        r"\n[ \t]*ndk[ \t]*\{\n[ \t]*abiFilters[^\n]*\n[ \t]*\}", "", text
    )

    match = re.search(r"^([ \t]*)defaultConfig[ \t]*\{[ \t]*$", text, re.M)
    if not match:
        sys.exit("defaultConfig block not found in %s" % path)

    base = match.group(1)
    unit = "\t" if "\t" in base or base == "" else "    "
    inner = base + unit
    nested = inner + unit
    block = (
        "\n%sndk {" % inner
        + "\n%sabiFilters " % nested
        + ", ".join('"%s"' % a for a in abis)
        + "\n%s}" % inner
    )

    text = text[: match.end()] + block + text[match.end() :]
    write(path, text)
    print("game abiFilters ->", ", ".join(abis))


def main(argv):
    if len(argv) < 4 or argv[1] not in ("engine", "game"):
        sys.exit(__doc__)

    mode, path, abis = argv[1], argv[2], argv[3:]

    for abi in abis:
        if not re.fullmatch(r"[A-Za-z0-9_-]+", abi):
            sys.exit("bad ABI name: %r" % abi)

    if mode == "engine":
        engine(path, abis)
    else:
        game(path, abis)


if __name__ == "__main__":
    main(sys.argv)
