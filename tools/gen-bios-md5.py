#!/usr/bin/env python3
"""Writes launcher/web/bios-md5.tsv: every known good copy of the BIOS files
Ember's consoles use, by MD5. The companion app's "Get my BIOS" button uses it
to find BIOS files in a folder on a PC or phone, and ember-biosfix uses it on
the device to give a BIOS file with any name its right name.

The files come from BIOS_NEEDS in launcher/web/app.js (so the two never drift
apart), the MD5s from libretro-database's System.dat:

  curl -LO https://raw.githubusercontent.com/libretro/libretro-database/master/dat/System.dat
  tools/gen-bios-md5.py System.dat

Columns: md5, size, where it goes (relative to the BIOS folder), consoles
(comma separated system ids). One MD5 may have several lines (bios_U.sms and
bios_E.sms are the same file): it goes to each place.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
APP = os.path.join(ROOT, 'launcher', 'web', 'app.js')
OUT = os.path.join(ROOT, 'launcher', 'web', 'bios-md5.tsv')


def wanted():
    """basename (lower case) -> (target path, [system ids]) from BIOS_NEEDS"""
    src = open(APP, encoding='utf-8').read()
    block = src[src.index('const BIOS_NEEDS = ['):]
    block = block[:block.index('].map(')]
    want = {}
    for sysid, files in re.findall(r"^\s*\['(\w+)', '([^']*)'", block, re.M):
        alts = files.split('|')
        for f in alts:
            if f.startswith('@') or '*' in f or f.startswith(('Machines/', 'Databases/')):
                continue
            base = f.rsplit('/', 1)[-1].lower()
            # the first place in the row for this name; "fbneo/neogeo.zip" and
            # "mame2003-plus/..." are other emulators' spots: the plain name wins
            path = next(a for a in alts if not a.startswith('@') and a.rsplit('/', 1)[-1].lower() == base)
            if path.startswith(('fbneo/', 'mame2003-plus/')):
                path = path.split('/', 1)[1]
            t = want.setdefault(base, (path, []))
            if sysid not in t[1]:
                t[1].append(sysid)
    return want


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    want = wanted()
    rom = re.compile(r'rom \( name ("[^"]+"|\S+) size (\d+) .*?md5 ([0-9a-fA-F]{32})')
    rows = set()
    for line in open(sys.argv[1], encoding='utf-8', errors='replace'):
        m = rom.search(line)
        if not m:
            continue
        name = m.group(1).strip('"')
        base = name.rsplit('/', 1)[-1].lower()
        if base in want:
            path, systems = want[base]
            rows.add((m.group(3).lower(), int(m.group(2)), path, ','.join(systems)))
    missing = sorted(b for b in want if not any(r[2].rsplit('/', 1)[-1].lower() == b for r in rows))
    with open(OUT, 'w', encoding='utf-8') as o:
        o.write('# md5\tsize\tpath\tconsoles - made by tools/gen-bios-md5.py from libretro System.dat, do not edit\n')
        for r in sorted(rows, key=lambda r: (r[3], r[2], r[0])):
            o.write('%s\t%d\t%s\t%s\n' % r)
    print('%d lines in %s' % (len(rows), os.path.relpath(OUT, ROOT)))
    if missing:
        print('not in System.dat (matched by name only):', ', '.join(missing))


main()
