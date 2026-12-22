#!/usr/bin/env python3
"""Make /etc/ember/vertical-arcade.txt: the arcade games whose screen stands
upright (vertical shooters, Pac-Man, Galaga...), for Tate mode (tate.h).

Taken from MAME 2003-Plus's own game list, which says each game's screen
orientation:
  https://raw.githubusercontent.com/libretro/mame2003-plus-libretro/master/metadata/mame2003-plus.xml
FBNeo mostly uses the same short names. Games missing here can still be set
to sideways one by one (X on the game > Hold it).

usage: tools/gen-vertical.py mame2003-plus.xml > external/board/rg34xx/rootfs-overlay/etc/ember/vertical-arcade.txt
"""
import re
import sys

# read line by line, not as XML: the file upstream ends part-way through a
# game (Dec 2026), which an XML parser refuses
names, game = set(), None
with open(sys.argv[1], encoding="utf-8", errors="replace") as f:
    for line in f:
        m = re.search(r'<game name="([^"]+)"', line)
        if m:
            game = m.group(1)
        elif game and "<video " in line and 'orientation="vertical"' in line:
            names.add(game)
print("# arcade games with an upright screen, one short name per line (tools/gen-vertical.py)")
for n in sorted(names):
    print(n)
