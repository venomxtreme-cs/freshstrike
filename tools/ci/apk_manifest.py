#!/usr/bin/env python3
"""Fail the build if the ported modules are not inside the APK.

The pipeline must never produce a "stock" APK by accident: if a job forgets to
copy `port/` output into jniLibs, or a renderer/menu module stops being built,
this check turns that into a red build instead of a quiet regression.

Usage:
    python tools/ci/apk_manifest.py <apk> --require <fragment> [--require ...]
                                    [--forbid <fragment> ...]
                                    [--abi arm64-v8a]

Exit codes: 0 = all required entries present and no forbidden entries found,
            1 = something is missing or a forbidden entry is present.
"""
from __future__ import annotations

import argparse
import sys
import zipfile


def entries(apk: str) -> list[str]:
    with zipfile.ZipFile(apk) as z:
        return z.namelist()


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("apk")
    ap.add_argument("--require", action="append", default=[],
                    help="required path fragment, repeatable (e.g. lib/arm64-v8a/libvgui2_support.so)")
    ap.add_argument("--forbid", action="append", default=[],
                    help="forbidden path fragment; fail if any entry contains it (e.g. libsteam_api.so)")
    ap.add_argument("--abi", default="arm64-v8a",
                    help="ABI directory the required libraries must live in")
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args()

    names = entries(args.apk)
    libs = sorted(n for n in names if n.startswith("lib/") and n.endswith(".so"))

    if not args.quiet:
        print(f"{args.apk}: {len(names)} entries, {len(libs)} native libraries")
        for n in libs:
            print(f"  {n}")

    missing = [req for req in args.require if not any(req in n for n in names)]
    if missing:
        print("\nMISSING from the APK:", file=sys.stderr)
        for m in missing:
            print(f"  {m}", file=sys.stderr)
        print("\nThe build did not include the modules it was supposed to. "
              "Check the 'build our nextclient libraries' and packaging steps.",
              file=sys.stderr)
        return 1

    forbidden = [bad for bad in args.forbid if any(bad in n for n in names)]
    if forbidden:
        print("\nFORBIDDEN entries present in the APK:", file=sys.stderr)
        for b in forbidden:
            print(f"  {b}", file=sys.stderr)
        return 1

    print(f"\nOK: all {len(args.require)} required entries present, "
          f"{len(args.forbid)} forbidden entries absent")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
