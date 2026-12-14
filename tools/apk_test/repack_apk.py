"""Repack an APK, replacing native libraries, without touching the original.

Android signature blocks (v2/v3) are dropped by rewriting the zip; call apksigner
afterwards. Existing META-INF signature files (v1) are removed too.

Usage:
    python repack_apk.py <base.apk> <out.apk> [--abi arm64-v8a] [--lib NAME=path.so ...]

Every replacement library keeps the name it will have inside the APK:
    --lib libGameUI.so=C:\\build\\libGameUI.so
"""
import argparse
import os
import sys
import zipfile

SIGNATURE_SUFFIXES = ('.SF', '.RSA', '.DSA', '.EC')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('base')
    ap.add_argument('out')
    ap.add_argument('--abi', default='arm64-v8a')
    ap.add_argument('--lib', action='append', default=[],
                    help='NAME=FILE, replaces lib/<abi>/NAME')
    ap.add_argument('--drop', action='append', default=[],
                    help='extra entry to drop (exact name)')
    args = ap.parse_args()

    lib_dir = f'lib/{args.abi}/'
    repl = {}
    for spec in args.lib:
        name, _, path = spec.partition('=')
        if not name or not path:
            sys.exit(f'bad --lib {spec!r}, expected NAME=FILE')
        if not os.path.isfile(path):
            sys.exit(f'missing replacement library: {path}')
        repl[lib_dir + name] = path

    base = os.path.abspath(args.base)
    out = os.path.abspath(args.out)
    if base == out:
        sys.exit('refusing to overwrite the base APK')
    os.makedirs(os.path.dirname(out) or '.', exist_ok=True)

    dropped = set(args.drop)
    replaced, kept = [], 0
    with zipfile.ZipFile(base) as zin, zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED) as zout:
        for info in zin.infolist():
            name = info.filename
            upper = name.upper()

            if name.startswith('META-INF/') and upper.endswith(SIGNATURE_SUFFIXES):
                continue
            if name in dropped:
                continue

            data = zin.read(name)
            if name in repl:
                with open(repl[name], 'rb') as f:
                    data = f.read()
                replaced.append(name)

            # keep the original per-entry compression method and timestamps
            zi = zipfile.ZipInfo(name, date_time=info.date_time)
            zi.compress_type = info.compress_type
            zi.external_attr = info.external_attr
            zi.internal_attr = info.internal_attr
            zi.create_system = info.create_system
            zout.writestr(zi, data)
            kept += 1

    missing = sorted(set(repl) - set(replaced))
    print(f'repacked: {out}')
    print(f'  entries kept   : {kept}')
    print(f'  libs replaced  : {len(replaced)}')
    for n in replaced:
        print(f'    {n}')
    if missing:
        print('  !! not present in the base APK:')
        for n in missing:
            print(f'    {n}')
        return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
