"""Map `SurfaceNext::method` -> backend vtable slot in libvgui2.so.

`SurfaceNext` is a pure forwarder: every method does

    adrp/ldr  x8, [GOT slot of vgui::g_pSurfaceNext]
    ldr       x0, [x8]              ; backend object
    ldr       x8, [x0]              ; backend vtable
    ldr       xN, [x8, #SLOT]
    br        xN

so reading the `#SLOT` immediate of the `ldr` that feeds the final `br` gives the
backend interface (ISurfaceNext) layout, in the same order the shipped host
implemented it. That is the contract our own backend has to satisfy.

Usage:
    python surface_slots.py <libvgui2.so> [--ndk <bin dir>]
"""
import argparse
import os
import re
import subprocess

def _default_ndk_bin():
    """Locate llvm-* tools without baking in a machine-specific path."""
    roots = [os.environ.get('ANDROID_NDK_ROOT'), os.environ.get('ANDROID_NDK_HOME')]
    sdk = os.environ.get('ANDROID_HOME') or os.environ.get('ANDROID_SDK_ROOT')
    if sdk:
        ndk_dir = os.path.join(sdk, 'ndk')
        if os.path.isdir(ndk_dir):
            for name in sorted(os.listdir(ndk_dir), reverse=True):
                roots.append(os.path.join(ndk_dir, name))
    for root in filter(None, roots):
        host = os.environ.get('HOSTTAG')
        if host is None:
            host = ('windows-x86_64' if os.name == 'nt'
                    else 'linux-x86_64' if os.uname().sysname == 'Linux'
                    else 'darwin-x86_64')
        cand = os.path.join(root, 'toolchains', 'llvm', 'prebuilt', host, 'bin')
        if os.path.isdir(cand):
            return cand
    return ''

NDK_BIN = _default_ndk_bin()

LINE = re.compile(r'^\s*([0-9a-f]+):\s+(\S+)\s*(.*)$')
LDR_IMM = re.compile(r'x\d+, \[x\d+, #(0x[0-9a-f]+|\d+)\]')
LDR_BASE = re.compile(r'x\d+, \[x\d+\]')


def symbols(bin_dir, path):
    txt = subprocess.run([f'{bin_dir}\\llvm-nm.exe', '-S', '--defined-only', path],
                         capture_output=True, text=True).stdout
    out = []
    for line in txt.splitlines():
        p = line.split()
        if len(p) == 4:
            try:
                out.append((int(p[0], 16), int(p[1], 16), p[3]))
            except ValueError:
                pass
    out.sort()
    return out


def owner(syms, addr):
    lo, hi, best = 0, len(syms) - 1, None
    while lo <= hi:
        mid = (lo + hi) // 2
        if syms[mid][0] <= addr:
            best, lo = syms[mid], mid + 1
        else:
            hi = mid - 1
    if best and best[0] <= addr < best[0] + max(best[1], 4):
        return best[2]
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('lib')
    ap.add_argument('--ndk', default=NDK_BIN)
    args = ap.parse_args()

    syms = symbols(args.ndk, args.lib)
    proc = subprocess.Popen([f'{args.ndk}\\llvm-objdump.exe', '-d', '--no-show-raw-insn',
                             args.lib], stdout=subprocess.PIPE, text=True)

    rows = {}
    last_imm = None          # (offset) of the last `ldr xN, [xM, #off]`
    fn = None
    for line in proc.stdout:
        m = LINE.match(line)
        if not m:
            continue
        addr = int(m.group(1), 16)
        mnem, ops = m.group(2), m.group(3).strip()

        name = owner(syms, addr)
        if name != fn:
            fn, last_imm = name, None

        if mnem == 'ldr':
            mi = LDR_IMM.match(ops)
            if mi:
                last_imm = int(mi.group(1), 0)
            elif LDR_BASE.match(ops):
                last_imm = None
        elif mnem == 'br':
            if fn and fn.startswith('_ZN11SurfaceNext') and last_imm is not None:
                rows.setdefault(fn, set()).add(last_imm)
            last_imm = None
    proc.stdout.close()
    proc.wait()

    def human(mangled):
        # _ZN11SurfaceNext13DrawPrintTextEPKwi -> DrawPrintText
        body = mangled[len('_ZN11SurfaceNext'):]
        m = re.match(r'(\d+)(.*)', body)
        if not m:
            return mangled
        return m.group(2)[:int(m.group(1))]

    print(f'{len(rows)} SurfaceNext methods forward through vgui::g_pSurfaceNext\n')
    for fn in sorted(rows, key=lambda f: (min(rows[f]), human(f))):
        slots = ', '.join(f'0x{s:x}' for s in sorted(rows[fn]))
        print(f'  {slots:>12}  {human(fn)}')

    seen = {}
    for fn, slots in rows.items():
        for s in slots:
            seen.setdefault(s, []).append(human(fn))
    dup = {s: n for s, n in seen.items() if len(n) > 1}
    print(f'\nslots used: {len(seen)}')
    if dup:
        print('slots shared by more than one method (inheritance/overloads):')
        for s in sorted(dup):
            print(f'  0x{s:03x}  {", ".join(sorted(dup[s]))}')


if __name__ == '__main__':
    main()
