"""ELF dependency/export summary for a shipped .so.

Prints SONAME, DT_NEEDED, and the exported/imported dynamic symbols that look like
NextClient-specific entry points (Nk / Next / Nitro / VGui / Steam / HTTP).
"""
import re
import sys

from elftools.elf.elffile import ELFFile

INTERESTING = re.compile(r'(Nk|NextClient|Nitro|Next_|VGui|Steam|Avatar|Presenca|Tranco)', re.I)


def main(path):
    with open(path, 'rb') as f:
        elf = ELFFile(f)
        print(f"== {path.split(chr(92))[-1].split('/')[-1]}")
        print(f"   class={elf.elfclass} machine={elf['e_machine']} type={elf['e_type']}")
        dyn = elf.get_section_by_name('.dynamic')
        soname = None
        needed = []
        if dyn:
            for tag in dyn.iter_tags():
                if tag.entry.d_tag == 'DT_SONAME':
                    soname = tag.soname
                elif tag.entry.d_tag == 'DT_NEEDED':
                    needed.append(tag.needed)
        print(f"   SONAME={soname}")
        print(f"   NEEDED={', '.join(needed) if needed else '-'}")

        symtab = elf.get_section_by_name('.dynsym')
        if not symtab:
            print("   (no .dynsym)")
            return
        exports, imports = [], []
        for sym in symtab.iter_symbols():
            if not sym.name:
                continue
            shndx = sym['st_shndx']
            defined = isinstance(shndx, int) and shndx != 0
            (exports if defined else imports).append(sym.name)
        print(f"   exported={len(exports)} imported(undefined)={len(imports)}")

        hits = sorted({s for s in exports if INTERESTING.search(s)})
        if hits:
            print("   notable exports:")
            for s in hits[:60]:
                print(f"      E {s}")
            if len(hits) > 60:
                print(f"      ... {len(hits) - 60} more")
        ihits = sorted({s for s in imports if INTERESTING.search(s)})
        if ihits:
            print("   notable imports:")
            for s in ihits[:60]:
                print(f"      I {s}")
            if len(ihits) > 60:
                print(f"      ... {len(ihits) - 60} more")


if __name__ == '__main__':
    for p in sys.argv[1:]:
        main(p)
