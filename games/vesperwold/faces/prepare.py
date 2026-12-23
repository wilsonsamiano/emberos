#!/usr/bin/env python3
"""Makes a painted character ready for the game: head to chest, facing right,
small enough to build in (needs pngquant).  prepare.py in.png out.png left top right bottom [mirror]
The four numbers are the part of the picture to keep."""
import subprocess
import sys
from PIL import Image, ImageOps

TALL = 660
src, out = sys.argv[1:3]
a = Image.open(src).convert("RGBA").crop([int(v) for v in sys.argv[3:7]])
if "mirror" in sys.argv[7:]:
    a = ImageOps.mirror(a)
a = a.convert("RGBa").resize((round(a.width * TALL / a.height), TALL), Image.LANCZOS).convert("RGBA")
a.save(out)
subprocess.run(["pngquant", "--force", "--speed", "1", "--strip", "--output", out, "256", out], check=True)
