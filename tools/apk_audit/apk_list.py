#!/usr/bin/env python3
"""Write a full, deterministic inventory of an APK (zip) to CSV + a summary to stdout.

Usage:
    python apk_list.py <apk> <out.csv>

The APK is only ever opened read-only; nothing is extracted here.
"""
import csv
import sys
import zipfile
from collections import Counter, defaultdict


def human(n: int) -> str:
    for unit in ("B", "KB", "MB", "GB"):
        if n < 1024 or unit == "GB":
            return f"{n:,.0f} {unit}" if unit == "B" else f"{n:,.1f} {unit}"
        n /= 1024.0
    return f"{n:.1f} GB"


def main() -> int:
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    apk, out_csv = sys.argv[1], sys.argv[2]

    with zipfile.ZipFile(apk) as z:
        infos = [i for i in z.infolist() if not i.is_dir()]

    infos.sort(key=lambda i: i.filename)
    with open(out_csv, "w", newline="", encoding="utf-8") as fh:
        w = csv.writer(fh)
        w.writerow(["path", "size", "compressed", "crc32", "method"])
        for i in infos:
            w.writerow([i.filename, i.file_size, i.compress_size, f"{i.CRC:08x}", i.compress_type])

    total = sum(i.file_size for i in infos)
    print(f"{apk}")
    print(f"  entries: {len(infos)}   uncompressed: {human(total)}")

    # top-level rollup
    top: Counter = Counter()
    topsz: Counter = Counter()
    for i in infos:
        parts = i.filename.split("/")
        key = parts[0] if len(parts) > 1 else "(root)"
        top[key] += 1
        topsz[key] += i.file_size
    print("\n  top-level:")
    for k in sorted(topsz, key=lambda k: -topsz[k]):
        print(f"    {k:<28} {top[k]:>6} files  {human(topsz[k]):>10}")

    # second-level under lib/ and assets/
    for prefix in ("lib/", "assets/"):
        sub: Counter = Counter()
        subsz: Counter = Counter()
        for i in infos:
            if not i.filename.startswith(prefix):
                continue
            rest = i.filename[len(prefix):]
            key = rest.split("/")[0] if "/" in rest else "(files)"
            sub[key] += 1
            subsz[key] += i.file_size
        if sub:
            print(f"\n  {prefix}")
            for k in sorted(subsz, key=lambda k: -subsz[k])[:40]:
                print(f"    {k:<28} {sub[k]:>6} files  {human(subsz[k]):>10}")

    # extension rollup
    ext: Counter = Counter()
    extsz: Counter = Counter()
    for i in infos:
        name = i.filename.rsplit("/", 1)[-1]
        e = ("." + name.rsplit(".", 1)[1].lower()) if "." in name else "(none)"
        ext[e] += 1
        extsz[e] += i.file_size
    print("\n  extensions:")
    for k in sorted(extsz, key=lambda k: -extsz[k])[:25]:
        print(f"    {k:<16} {ext[k]:>6} files  {human(extsz[k]):>10}")

    # biggest files
    print("\n  largest 25:")
    for i in sorted(infos, key=lambda i: -i.file_size)[:25]:
        print(f"    {human(i.file_size):>10}  {i.filename}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
