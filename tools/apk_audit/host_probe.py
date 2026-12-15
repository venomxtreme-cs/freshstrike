"""Probe what a VGUI support library (the GameUI host) actually is.

Facts this reproduces, from the binaries alone:

  * the host exports `InitAPI` (and, in the reference build, `CreateInterface`);
  * how many `vgui::` (VGUI1 / freevgui) vs `vgui2::` (VGUI2 / SDK) symbols it
    defines -- the reference host defines **zero** `vgui2::` symbols and 841
    `vgui::` ones, i.e. it is a freevgui build, not a VGUI2 build;
  * its DT_NEEDED, and whether it imports any vgui/vgui2 symbol at all;
  * in `libvgui2.so`: `vgui::g_pSurfaceNext` is an exported *data* symbol whose
    initial value is NULL, and every `SurfaceNext::*` method is just
    `ldr x0, [g_pSurfaceNext]; ldr x8, [x0]; br x8[slot]`. So whatever draws
    GameUI must install that pointer -- which is exactly what the host's
    `vgui2_surf.cpp` does.

Usage:
    python host_probe.py <libvgui2_support.so> [libvgui2.so]
"""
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

    def section_of(self, va):
        for n, a, o, sz, t in self.secs:
            if a <= va < a + sz:
                return n
        return '?'

    def defined(self):
        return [s for s in self.elf.get_section_by_name('.dynsym').iter_symbols()
                if s.name and s['st_shndx'] != 'SHN_UNDEF']

    def undefined(self):
        return [s.name for s in self.elf.get_section_by_name('.dynsym').iter_symbols()
                if s.name and s['st_shndx'] == 'SHN_UNDEF']

    def needed(self):
        dyn = self.elf.get_section_by_name('.dynamic')
        return [t.needed for t in dyn.iter_tags() if t.entry.d_tag == 'DT_NEEDED']

    def read(self, va, size):
        for n, a, o, sz, t in self.secs:
            if a <= va < a + sz:
                return self.data[o + (va - a): o + (va - a) + size]
        return b''


def host_report(path):
    e = Elf(path)
    syms = e.defined()
    names = [s.name for s in syms]

    vgui1 = sum(1 for n in names if n.startswith('_ZN4vgui') or n.startswith('_ZNK4vgui'))
    vgui2 = sum(1 for n in names if n.startswith('_ZN5vgui2') or n.startswith('_ZNK5vgui2'))

    print(f'== {path}')
    print(f'  exports          : {len(syms)}  (vgui:: {vgui1}, vgui2:: {vgui2}, other {len(syms) - vgui1 - vgui2})')
    for entry in ('InitAPI', 'InitAPIEx', 'CreateInterface', 'GetVGUISupportAPI',
                  'InitVGUISupportAPI'):
        print(f'  {entry:17}: {"yes" if entry in names else "-"}')

    print(f'  DT_NEEDED        : {", ".join(e.needed())}')
    ui_imports = sorted({n for n in e.undefined()
                         if n.startswith('_ZN4vgui') or n.startswith('_ZN5vgui2')})
    print(f'  undefined vgui   : {len(ui_imports)}'
          + ('  -> self-contained' if not ui_imports else ''))
    print('  verdict          : '
          + ('freevgui (VGUI1) build' if vgui1 > vgui2 else
             'VGUI2 (SDK) build' if vgui2 else 'neither (pure loader)'))
    print()


def surface_next(path):
    e = Elf(path)
    syms = {s.name: s for s in e.defined()}
    name = '_ZN5vgui214g_pSurfaceNextE'
    s = syms.get(name)
    if not s:
        print(f'{path}: no vgui::g_pSurfaceNext')
        return
    va = s['st_value']
    raw = e.read(va, 8)
    val = struct.unpack('<Q', raw)[0] if len(raw) == 8 else None
    n_methods = sum(1 for n in syms if n.startswith('_ZN11SurfaceNext'))
    print(f'== {path}')
    print(f'  vgui::g_pSurfaceNext : {e.section_of(va)}+0x{va:x}  initial value = '
          f'{("NULL" if val == 0 else hex(val))}  size={s["st_size"]}')
    print(f'  SurfaceNext methods  : {n_methods}  (each forwards through that pointer)')
    print()


def main():
    host = sys.argv[1]
    host_report(host)
    if len(sys.argv) > 2:
        surface_next(sys.argv[2])


if __name__ == '__main__':
    main()
