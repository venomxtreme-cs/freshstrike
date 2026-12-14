"""Grep printable strings out of a binary (whole file, ASCII + UTF-16LE).

Usage:
    python strings_grep.py <file> <regex> [<regex> ...]
"""
import re
import sys


def strings(data, minlen=4):
    out = []
    cur = bytearray()
    for b in data:
        if 32 <= b < 127:
            cur.append(b)
        else:
            if len(cur) >= minlen:
                out.append(cur.decode('ascii', 'replace'))
            cur.clear()
    if len(cur) >= minlen:
        out.append(cur.decode('ascii', 'replace'))
    # UTF-16LE
    cur = bytearray()
    i = 0
    while i + 1 < len(data):
        ch = data[i]
        if data[i + 1] == 0 and 32 <= ch < 127:
            cur.append(ch)
            i += 2
        else:
            if len(cur) >= minlen:
                out.append(cur.decode('ascii', 'replace'))
            cur.clear()
            i += 1
    if len(cur) >= minlen:
        out.append(cur.decode('ascii', 'replace'))
    return out


def main():
    path, *pats = sys.argv[1:]
    data = open(path, 'rb').read()
    rxs = [re.compile(p, re.I) for p in pats]
    seen = set()
    for s in strings(data):
        if s in seen:
            continue
        if any(r.search(s) for r in rxs):
            seen.add(s)
            print(s)


if __name__ == '__main__':
    main()
