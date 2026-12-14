"""List every source file recorded in an ELF's .debug_line tables.

The reference libs ship unstripped debug info, including the *build machine paths*
(D:/MUSICAS/...). Those paths are the ground truth for "which modules did the dev
actually compile into this binary", which no public repo can tell us.

Usage:
    python dwarf_sources.py <lib.so> [substring-filter]
"""
import os
import sys

from elftools.elf.elffile import ELFFile


def collect(path):
    with open(path, "rb") as f:
        elf = ELFFile(f)
        dwarf = elf.get_dwarf_info()
        seen = set()
        for cu in dwarf.iter_CUs():
            lp = cu.get_top_DIE().attributes.get("DW_AT_stmt_list")
            if lp is None:
                continue
            try:
                prog = dwarf.line_program_for_CU(cu)
            except Exception:
                continue
            if prog is None:
                continue
            header = prog.header
            incl = header.get("include_directory", [])
            dirs = [d.decode("utf-8", "replace") for d in incl]
            for fn in header.get("file_entry", []):
                name = fn.name.decode("utf-8", "replace")
                d = fn.get("dir_index", 0)
                if d and d <= len(dirs):
                    full = os.path.join(dirs[d - 1], name)
                else:
                    full = name
                seen.add(full.replace("\\", "/"))
        return seen


def main():
    files = collect(sys.argv[1])
    flt = sys.argv[2] if len(sys.argv) > 2 else None
    for p in sorted(files):
        if flt is None or flt.lower() in p.lower():
            print(p)


if __name__ == "__main__":
    main()
