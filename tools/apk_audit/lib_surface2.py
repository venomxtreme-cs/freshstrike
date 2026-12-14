"""Audit which sources a shipped .so was built from, against one or more upstream checkouts.

Rules:
  * compile paths are normalised (build-root prefix removed, ./ and ../ resolved);
  * toolchain noise (NDK, clang, libc++, the dev's `out/` LLVM build) is ignored;
  * a path found under ANY given upstream root is "stock";
  * a path absent only because a submodule was not fetched here is "submodule";
  * anything else is "dev-only" = a file the dev added or vendored outside upstream.

Usage:
    python lib_surface2.py <sources.txt> <root1> [<root2> ...] [--quiet]
"""
import os
import posixpath
import re
import sys

# The dev built out of several roots on his machine. Every recorded path contains one of
# these directory names; everything after the *last* match is the path inside that project.
PROJECT_MARKERS = (
    'cs16-client', 'xash3d-fwgs', 'ncl-hl1-source-sdk', 'NclNitroApi',
    'nextclient', 'NextClient',
)

TOOLCHAIN = re.compile(
    r'^(D:/AndroidDev/|out/|C:/Android|/usr/|/opt/|<stdin>|<built-in>)', re.I)


def read_lines(path):
    raw = open(path, 'rb').read()
    if raw[:2] in (b'\xff\xfe', b'\xfe\xff'):
        txt = raw.decode('utf-16')
    elif raw[:3] == b'\xef\xbb\xbf':
        txt = raw.decode('utf-8-sig')
    else:
        txt = raw.decode('utf-8', 'replace')
    return [l.strip().replace('\\', '/') for l in txt.splitlines() if l.strip()]


def normalise(p):
    low = p.lower()
    cut = -1
    for marker in PROJECT_MARKERS:
        idx = low.rfind('/' + marker.lower() + '/')
        if idx != -1 and idx > cut:
            cut = idx + len(marker) + 2
    if cut > 0:
        p = p[cut:]
    p = p.lstrip('/')
    p = posixpath.normpath(p)
    while p.startswith('../'):
        p = p[3:]
    return p


def main():
    args = [a for a in sys.argv[1:] if not a.startswith('--')]
    quiet = '--quiet' in sys.argv
    src, roots = args[0], [os.path.abspath(r) for r in args[1:]]

    paths = set()
    for p in read_lines(src):
        if TOOLCHAIN.match(p):
            continue
        paths.add(normalise(p))

    stock, dev, sub = [], [], []
    for p in sorted(paths):
        parts = p.split('/')
        if any(os.path.exists(os.path.join(r, *parts)) for r in roots):
            stock.append(p)
            continue
        empty_sub = False
        for r in roots:
            cur = r
            for part in parts[:-1]:
                cur = os.path.join(cur, part)
                if os.path.isdir(cur) and not os.listdir(cur):
                    empty_sub = True
                    break
            if empty_sub:
                break
        (sub if empty_sub else dev).append(p)

    print(f"{os.path.basename(src)}: {len(stock)} stock, {len(dev)} dev-only, {len(sub)} in un-fetched submodule")
    if not quiet:
        for p in dev:
            print(f"    DEV  {p}")
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
