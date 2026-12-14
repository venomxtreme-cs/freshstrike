"""List the functions a shipped .so defines in files whose DWARF path matches a substring.

This is the "what do I have to write/port" view: for every dev-only file (or a stock file the
dev extended) it prints each defined function with its declaration line and code size.

Usage:
    python file_funcs.py <lib.so> <path-substr> [<path-substr> ...]
"""
import os
import posixpath
import sys

from elftools.elf.elffile import ELFFile

PROJECT_MARKERS = (
    'cs16-client', 'xash3d-fwgs', 'ncl-hl1-source-sdk', 'NclNitroApi',
    'nextclient', 'NextClient',
)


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
    lib, *needles = sys.argv[1:]
    rows = {}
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
                nm = die.attributes.get('DW_AT_name')
                fi = die.attributes.get('DW_AT_decl_file')
                if not nm or not fi:
                    continue
                path = files.get(fi.value)
                if not path or not any(n.lower() in path.lower() for n in needles):
                    continue
                line = die.attributes.get('DW_AT_decl_line')
                high = die.attributes.get('DW_AT_high_pc')
                size = None
                if high is not None:
                    size = high.value if high.form.startswith('DW_FORM_addr') else high.value
                rows.setdefault(path, []).append(
                    (line.value if line else 0, nm.value.decode('utf-8', 'replace'), size))

    for path in sorted(rows):
        funcs = sorted(rows[path])
        print(f"\n### {path}  ({len(funcs)} functions)")
        for line, name, size in funcs:
            sz = f" 0x{size:x}" if isinstance(size, int) and size else ""
            print(f"    {line:>5}  {name}{sz}")


if __name__ == '__main__':
    main()
