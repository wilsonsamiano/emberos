#!/usr/bin/env python3
"""Makes a story person's turnaround sheet (front, half right, side, half away,
back) ready for folk/: five whole figures side by side, small enough to build in
(needs pngquant and scipy).  cut.py sheet.png name
They only ever stand, so nothing is cut into limbs. Writes name.png and name.h
(where each figure is, and the spot between its feet)."""
import itertools
import os
import subprocess
import sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "dolls"))
import cut  # noqa: E402

TALL = 322          # the front figure, from hair to heel


def main(src, name):
    a = np.array(Image.open(src).convert("RGBA"))
    a[a[..., 3] < 24] = 0
    a = np.dstack([cut.lighter(a[..., :3]), a[..., 3]])
    on, x, runs = (a[..., 3] > 60).sum(0) > 3, 0, []
    for full, g in itertools.groupby(on):
        n = len(list(g))
        if full and n > 60:
            runs.append((x, x + n))
        x += n
    assert len(runs) == 5, runs
    figs, k = [], None
    for x0, x1 in runs:
        ys = np.nonzero((a[:, x0:x1, 3] > 60).any(1))[0]
        y0, y1 = ys[0], ys[-1] + 1
        k = k or TALL / (y1 - y0)
        c = a[max(0, y0 - 4):y1 + 4, max(0, x0 - 4):x1 + 4]
        feet = np.nonzero((c[int(len(c) * 0.93):, :, 3] > 60).any(0))[0]
        figs.append((cut.bleed(cut.shrink(c, k)), (feet[0] + feet[-1]) / 2 * k))
    W, H = sum(f.shape[1] + 1 for f, _ in figs) + 1, max(f.shape[0] for f, _ in figs) + 2
    out, x, lines = np.zeros((H, W, 4), np.uint8), 1, []
    for f, mid in figs:
        h, w = f.shape[:2]
        out[1:1 + h, x:x + w] = f
        lines.append("{%d, 1, %d, %d, %.1ff}" % (x, w, h, mid))
        x += w + 1
    path = os.path.join(HERE, name + ".png")
    Image.fromarray(out).save(path)
    subprocess.run(["pngquant", "--force", "--speed", "1", "--strip", "--output", path, "256", path], check=True)
    with open(os.path.join(HERE, name + ".h"), "w") as f:
        f.write("{%s}\n" % ", ".join(lines))
    print(name, W, H, os.path.getsize(path))


main(sys.argv[1], sys.argv[2])
