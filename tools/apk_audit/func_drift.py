"""Find functions that a shipped .so defines in an upstream file but upstream does not have.

For every DWARF subprogram with a body (DW_AT_low_pc) and a source location, resolve the
file it came from, then check whether that identifier appears in the upstream text of that
file. Anything that does not is either a dev addition to a stock file, or a rename.

This is the complement of lib_surface2.py: that one finds whole *files* the dev added,
this one finds *functions* he added inside stock files.

Usage:
    python func_drift.py <lib.so> <sources.txt> <root1> [<root2> ...]
"""
import os
import posixpath
import re
import sys

from elftools.elf.elffile import ELFFile

PROJECT_MARKERS = (
    'cs16-client', 'xash3d-fwgs', 'ncl-hl1-source-sdk', 'NclNitroApi',
    'nextclient', 'NextClient',
)
TOOLCHAIN = re.compile(
    r'^(D:/AndroidDev/|out/|C:/Android|/usr/|/opt/|<stdin>|<built-in>)', re.I)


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


def cu_files(dwarf, cu):
    """file index -> normalised path, for one CU."""
    prog = dwarf.line_program_for_CU(cu)
    if prog is None:
        return {}
    dirs = [d.decode('utf-8', 'replace') for d in prog.header.get('include_directory', [])]
    out = {}
    for i, fn in enumerate(prog.header.get('file_entry', []), start=1):
        name = fn.name.decode('utf-8', 'replace')
        d = fn.get('dir_index', 0)
        full = os.path.join(dirs[d - 1], name) if d and d <= len(dirs) else name
        out[i] = normalise(full.replace('\\', '/'))
    return out


def main():
    lib, srcs, *roots = [a for a in sys.argv[1:] if not a.startswith('--')]
    roots = [os.path.abspath(r) for r in roots]
    wanted = set()
    for line in open(srcs, 'rb'):
        pass

    def read_lines(path):
        raw = open(path, 'rb').read()
        if raw[:2] in (b'\xff\xfe', b'\xfe\xff'):
            txt = raw.decode('utf-16')
        elif raw[:3] == b'\xef\xbb\xbf':
            txt = raw.decode('utf-8-sig')
        else:
            txt = raw.decode('utf-8', 'replace')
        return [l.strip().replace('\\', '/') for l in txt.splitlines() if l.strip()]

    wanted = {normalise(p) for p in read_lines(srcs)}

    found = {}          # normalised path -> {function name: decl line}
    with open(lib, 'rb') as f:
        elf = ELFFile(f)
        dwarf = elf.get_dwarf_info()
        for cu in dwarf.iter_CUs():
            files = cu_files(dwarf, cu)
            if not files:
                continue
            for die in cu.iter_DIEs():
                if die.tag != 'DW_TAG_subprogram':
                    continue
                if 'DW_AT_low_pc' not in die.attributes:
                    continue
                name = die.attributes.get('DW_AT_name')
                idx = die.attributes.get('DW_AT_decl_file')
                if not name or not idx:
                    continue
                path = files.get(idx.value)
                if not path or path not in wanted:
                    continue
                fn = name.value.decode('utf-8', 'replace')
                line = die.attributes.get('DW_AT_decl_line')
                found.setdefault(path, {})[fn] = line.value if line else 0

    print(f"{os.path.basename(lib)}: {len(found)} files with definitions")

    def upstream_text(rel):
        for r in roots:
            full = os.path.join(r, *rel.split('/'))
            if os.path.isfile(full):
                try:
                    return open(full, 'r', encoding='utf-8', errors='replace').read()
                except OSError:
                    return None
        return None

    report = []
    for rel, funcs in sorted(found.items()):
        text = upstream_text(rel)
        if text is None:
            continue                      # dev-only file: reported by lib_surface2
        missing = sorted(n for n in funcs if n not in text)
        if missing:
            report.append((rel, missing, len(funcs)))

    total = 0
    show_all = '--all' in sys.argv
    for rel, missing, n in report:
        total += len(missing)
        print(f"  {rel}  ({len(missing)}/{n} defined names absent upstream)")
        for n in (missing if show_all else missing[:12]):
            print(f"      + {n}")
        if len(missing) > 12 and not show_all:
            print(f"      ... {len(missing) - 12} more")
    print(f"total: {total} symbols absent from upstream text "
          f"across {len(report)} stock files")
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
