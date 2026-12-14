"""Reproduce the "which renderer does the APK use" findings from the binaries alone.

For the engine:
  * locates the renderer name strings and prints the .data.rel.ro array that holds them,
    in slot order (this is `short_names[]` / `long_names[]` from ref_common.c);
  * finds the `r_refdll` cvar struct and prints its default value.

For each ref library:
  * finds `viewmodel_fov` and prints the cvar struct fields (name / default / description)
    plus the flags integer.

It also lists the GL-related imports of the engine and of every module that could render.

Usage:
    python renderer_probe.py <libxash.so> <libref_gles3compat.so> <libref_gles1.so> <libref_gl4es.so>
"""
import re
import struct
import sys

from elftools.elf.elffile import ELFFile


class Elf:
    def __init__(self, path):
        self.path = path
        self.data = open(path, 'rb').read()
        self.f = open(path, 'rb')
        self.elf = ELFFile(self.f)
        self.secs = [(s.name, s['sh_addr'], s['sh_offset'], s['sh_size'], s['sh_type'])
                     for s in self.elf.iter_sections()]
        self._relocs = None

    def section_of(self, va):
        for n, a, o, sz, t in self.secs:
            if a <= va < a + sz:
                return n
        return '?'

    def cstr(self, va):
        for n, a, o, sz, t in self.secs:
            if a <= va < a + sz:
                buf = self.data[o + (va - a): o + sz]
                end = buf.find(b'\0')
                if end < 0:
                    return None
                try:
                    return buf[:end].decode('utf-8')
                except UnicodeDecodeError:
                    return None
        return None

    def find_string(self, needle):
        out, start = [], 0
        nb = needle.encode()
        while True:
            i = self.data.find(nb, start)
            if i < 0:
                return out
            for n, a, o, sz, t in self.secs:
                if o <= i < o + sz:
                    out.append(a + (i - o))
                    break
            start = i + 1

    @property
    def relocs(self):
        if self._relocs is None:
            self._relocs = {}
            for sec in self.elf.iter_sections():
                if sec['sh_type'] != 'SHT_RELA':
                    continue
                for r in sec.iter_relocations():
                    self._relocs[r['r_offset']] = r['r_addend']
        return self._relocs

    def slots_pointing_to(self, addend):
        return sorted(off for off, a in self.relocs.items() if a == addend)

    def imports(self):
        d = self.elf.get_section_by_name('.dynsym')
        out = []
        for s in d.iter_symbols():
            if s.name and s['st_shndx'] == 'SHN_UNDEF':
                out.append(s.name)
        return out


def renderer_arrays(elf):
    names = ['gles3compat', 'gles1', 'gl4es', 'GLES3 (gl2_shim)', 'GLES1 (NanoGL)', 'GL4ES']
    vas = {}
    for n in names:
        for va in elf.find_string(n):
            vas.setdefault(va, n)

    slot_to_name = {}
    for va, n in vas.items():
        for slot in elf.slots_pointing_to(va):
            slot_to_name.setdefault(slot, n)

    print("renderer name array (.data.rel.ro slots in address order):")
    for slot in sorted(slot_to_name):
        print(f"  0x{slot:08x}  {slot_to_name[slot]}")

    ref = elf.find_string('r_refdll')
    for va in ref:
        for slot in elf.slots_pointing_to(va):
            if elf.section_of(slot) not in ('.data', '.data.rel.ro'):
                continue
            nxt = slot + 8
            default = elf.relocs.get(nxt)
            print(f"r_refdll cvar at 0x{slot:x}: default slot 0x{nxt:x} -> {elf.cstr(default) if default is not None else '?'}")


def viewmodel_fov(elf):
    vas = elf.find_string('viewmodel_fov')
    if not vas:
        print("viewmodel_fov: not present")
        return
    desc = [v for v in elf.find_string('NextClient: viewmodel field of view')]
    desc_slots = set()
    for d in desc:
        desc_slots.update(elf.slots_pointing_to(d))
    for va in vas:
        for slot in elf.slots_pointing_to(va):
            if elf.section_of(slot) not in ('.data',):
                continue
            default = elf.relocs.get(slot + 8)
            dslot = slot + 0x20
            flags = None
            for n, a, o, sz, t in elf.secs:
                if a <= slot + 0x10 < a + sz:
                    blob = elf.data[o + (slot + 0x10 - a): o + (slot + 0x18 - a)]
                    flags = struct.unpack('<I', blob[:4])[0]
                    break
            print(f"{elf.path.split(chr(92))[-1]}: cvar 0x{slot:x} name={elf.cstr(va)} "
                  f"default={elf.cstr(default) if default is not None else '?'} "
                  f"flags={flags} desc_slot=0x{dslot:x}"
                  f"{' (matches)' if dslot in desc_slots else ''}")


def main():
    engine, *refs = sys.argv[1:]
    e = Elf(engine)
    print(f"== {engine}")
    gl = sorted({s for s in e.imports() if re.match(r'(SDL_GL_|SDL_Render|gl|egl)', s)})
    print("GL/window imports:", ', '.join(gl) if gl else '-')
    renderer_arrays(e)
    print()
    for p in refs:
        r = Elf(p)
        print(f"== {p}")
        gl = sorted({s for s in r.imports() if re.match(r'(gl|egl|SDL_GL)', s)})
        print("GL imports:", ', '.join(gl) if gl else '(none - entry points come from the engine)')
        viewmodel_fov(r)
        print()


if __name__ == '__main__':
    main()
