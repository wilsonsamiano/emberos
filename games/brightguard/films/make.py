#!/usr/bin/env python3
"""Cuts a hero's moves out of the video clips they were drawn in, for film.h.
make.py CLIPS writes red-mage-man.png (one byte a pixel: a place in the palette,
0 is nothing) and red-mage-man.h (where each picture is, the spot between the
feet, and how the right hand holds the weapon).  CLIPS holds the clips, on plain
green; they are too large for the repository.  Needs ffmpeg, numpy, scipy, PIL.

The marks (where the fist is, which way the blade points, how much of its length
one sees, and whether it is in front of the body) were set by eye, in pixels of
the clip. The clips come with empty hands: the game puts the weapon there."""
import math, subprocess, sys, tempfile
from multiprocessing import Pool
from pathlib import Path
import numpy as np
from PIL import Image
from scipy.ndimage import binary_dilation, binary_opening, label
HERE = Path(__file__).parent
sys.path.insert(0, str(HERE.parent / "dolls"))
import cut

UNIT = 5.0                                              # pixels of the sheet for each unit of the figure
FIGHT, RUN = 0.735 / 7.5, 0.42076 / 7.5                 # units for each pixel of a clip (landscape, portrait)
STANCE = list(range(60, 84, 3))
def cell(x0, y0, s): return lambda x, y: (x0 + x / s, y0 + y / s)
A, B, C = cell(330, 40, .666), cell(400, 30, .571), cell(330, 30, .662)     # the contact sheets the marks were read from
D = lambda x, y: (470 + 2 * x, 100 + 2 * y)
W = cell(60, 250, .4167)
# clip: scale, ground, the spot between the feet; then the moves: name, picture numbers, marks (x, y, angle, length seen, in front)
def hold(f, x, y, a, l=1, front=1): return (*f(x, y), a, l, front)
S = lambda x, y, a, l=1, f=1: hold(D, x, y, a, l, f)
G = lambda x, y, a, l=1, f=1: hold(B, x, y, a, l, f)
K = lambda x, y, a, l=1, f=1: hold(A, x, y, a, l, f)
F = lambda x, y, a, l=1, f=1: hold(C, x, y, a, l, f)
R = lambda x, y, a, l=1, f=1: hold(W, x, y, a, l, f)
def run(clip, first, period=24): return [first + int(round(k * period / 16)) for k in range(16)]
CUT = {107: S(75, 113, 45), 109: S(68, 90, 95), 111: S(75, 68, 130), 113: S(92, 58, 150), 114: S(122, 55, 135), 115: S(152, 58, 100), 116: S(186, 62, 55), 117: S(210, 72, 15), 118: S(216, 80, -8), 119: S(222, 81, -16),
       121: S(227, 85, -20), 124: S(230, 91, -21), 127: S(214, 112, -32), 130: S(175, 131, -34), 134: S(120, 140, -5), 138: S(85, 132, 8), 142: S(72, 131, 11)}
LUNGE = {102: G(116, 196, 8), 106: G(138, 166, 60), 108: G(141, 148, 100), 110: G(147, 124, 130), 112: G(171, 111, 158), 114: G(218, 98, 190), 116: G(273, 100, 172), 118: G(296, 113, 62), 120: G(303, 118, 22), 122: G(307, 118, 12),
         124: G(311, 119, 9), 130: G(291, 113, 9), 134: G(255, 121, 24), 136: G(231, 135, 30), 138: G(204, 155, 28), 140: G(168, 173, 20), 142: G(157, 187, 12), 146: G(140, 200, 8)}
BACK = {104: K(283, 187, 78, .8), 108: K(264, 198, 108, .8), 112: K(225, 205, 135, .9, 0), 114: K(215, 195, 145, .9, 0), 116: K(212, 150, 160, 1, 0), 118: K(222, 132, 190, 1, 0), 120: K(258, 103, 185, 1, 0), 122: K(303, 84, 150), 124: K(325, 112, 68),
        126: K(327, 154, 8), 128: K(322, 197, -32), 130: K(312, 222, -55), 134: K(296, 230, -62), 138: K(303, 220, -28), 140: K(303, 207, 0), 142: K(299, 192, 34), 144: K(291, 178, 58, .9), 146: K(281, 174, 72, .8), 150: K(275, 183, 78, .8)}
FRONT = {104: F(196, 229, 215, .7), 106: F(201, 226, 200, .8), 108: F(215, 218, 165, .9), 110: F(208, 198, 140), 118: F(106, 88, 28, 1, 0), 120: F(107, 134, 125), 122: F(179, 202, 165), 126: F(288, 214, -42), 128: F(292, 194, -20), 130: F(289, 187, -6),
         132: F(284, 194, -6), 134: F(267, 205, -30), 136: F(248, 215, -62), 138: F(227, 222, -95, .8), 140: F(193, 222, -122, .7), 142: F(196, 222, -138, .7), 144: F(190, 222, -145, .7)}
SRUN = [(118.6,187.2,.248),(121,183.6,.365),(121.7,183.9,.485),(122,184.8,.631),(124.1,171.5,.764),(128.8,157.8,.823),(140.7,152.6,.839),(152.8,146.7,.827),(168.6,147.4,.806),(168.1,157.7,.835),(162.3,164.5,.862),(145.8,171.7,.76),(101.5,178.8,.483),(81.8,182.8,.223),(90.2,185.5,.14),(96.3,187.1,.165)]
BRUN = [R(171, 160, -38, .8), R(173, 157, -38, .8), R(174, 156, -38, .8), R(173, 157, -36, .8), R(175, 160, -34, .8), R(170, 162, -30, .8), R(168, 160, -26, .8, 0), R(163, 157, -20, .8, 0), R(163, 135, -10, .8, 0), R(163, 125, 0, .8, 0),
        R(163, 125, 5, .8, 0), R(163, 128, 0, .8, 0), R(160, 140, -10, .8, 0), R(160, 162, -20, .8, 0), R(163, 168, -28, .8, 0), R(168, 168, -34, .8)]
FRUN = [(227, 617, 235, .75, 1), (227, 641, 235, .75, 1), (228, 652, 232, .75, 1), (233, 652, 225, .75, 1), (258, 616, 205, .75, 1), (290, 552, 175, .75, 1), (305, 525, 158, .75, 1), (315, 515, 150, .75, 1), (322, 517, 150, .75, 1), (320, 567, 160, .75, 1), (305, 607, 180, .75, 1), (287, 630, 205, .75, 1), (262, 652, 225, .75, 1), (245, 637, 232, .75, 1), (240, 625, 235, .75, 1), (235, 620, 235, .75, 1)]
CLIPS = [                                               # in the order of the views: front, side, back; then the still that looks half away
    ("fight-front", FIGHT, 650, 625, [("still", [2], F(161, 251, -108, .9)), ("run", ("run-front", 168), FRUN), ("ready", STANCE, F(190, 230, 215, .7)), ("cut", list(FRONT), FRONT), ("lunge", [], None)]),
    ("fight-side", FIGHT, 652, 628, [("still", [2], F(191, 244, -62, .9)), ("run", ("run-side", 140), SRUN), ("ready", [208 + 3 * i for i in range(8)], S(67, 133, 8)), ("cut", list(CUT), CUT), ("lunge", ("fight-side-2", list(LUNGE)), LUNGE)]),
    ("fight-back", FIGHT, 650, 630, [("still", [2], F(253, 243, -66, .9)), ("run", ("run-back", 178), BRUN), ("ready", STANCE, K(283, 187, 78, .8)), ("cut", list(BACK), BACK), ("lunge", [], None)]),
]
WIPE = {("fight-front", 122): (380, 280, 577, 370)}      # a blade the clip has all the same
STAND = {"fight-front": 642, "fight-side": 620, "fight-back": 638}      # the spot between the feet of the stills
KEYS = [[4, 7, 0, 0], [3, 8, 5, 8], [5, 9, 0, 0]]        # cut and lunge of each view: the picture where the arm is back, and where the blow lands
LEFT = [(13.9, 33.1), (10.7, 34.2), (-7.4, 28.1)]      # the left fist of the stance, from the spot between the feet
GROUND = {"fight-side-2": (650, 621), "run-front": None, "run-side": None, "run-back": None}

def key(c):
    """what isn't green, without the smears of light a blow leaves in the clip"""
    bg = np.median(c[:60, :60].reshape(-1, 3), 0)
    ex = c[..., 1] - np.maximum(c[..., 0], c[..., 2]); e0 = bg[1] - max(bg[0], bg[2])
    al = 1 - ((ex / e0 - 0.08) / 0.62).clip(0, 1); al[al < 0.12] = 0
    rgb = (c - bg * (1 - al[..., None])) / np.maximum(al, 0.15)[..., None]
    rgb[..., 1] = np.minimum(rgb[..., 1], np.maximum(rgb[..., 0], rgb[..., 2]) * 1.02 + 2)
    a = al * 255
    solid = binary_opening(a > 150, iterations=3); lab, _ = label(solid); solid = lab == 1 + np.argmax(np.bincount(lab.ravel())[1:])
    a = np.where(binary_dilation(solid, iterations=4) & (a > 100), a, 0)
    return np.dstack([rgb.clip(0, 255), a]).astype(np.uint8)
def picture(job):
    path, scale, wipe = job
    c = key(np.asarray(Image.open(path).convert("RGB")).astype(np.float32))
    if wipe: c[wipe[1]:wipe[3], wipe[0]:wipe[2], 3] = 0
    c = np.dstack([cut.lighter(c[..., :3]), c[..., 3]])
    ys, xs = np.nonzero(c[..., 3] > 40); x0, x1, y0, y1 = max(0, xs.min() - 4), xs.max() + 5, max(0, ys.min() - 4), ys.max() + 5
    return cut.bleed(cut.shrink(c[y0:y1, x0:x1], scale * UNIT)), x0, y0, y1 - 9
def dye(c):
    """1 where skin is, 2 where hair is: under the hat, by their colour"""
    r, g, b, a = [c[..., i].astype(np.float32) for i in range(4)]
    red = binary_opening((r > 90) & (r > 2.0 * g) & (a > 128), iterations=2); red[int(8 * UNIT):] = 0
    lab, n = label(red)
    if n: red = lab == 1 + np.argmax(np.bincount(lab.ravel())[1:])
    out = np.zeros(a.shape, np.uint8)
    if not red.any(): return out
    ys, xs = np.nonzero(red); mid = np.median(xs); brim = np.percentile(ys, 97)
    Y, X = np.mgrid[:a.shape[0], :a.shape[1]]
    near = (abs(X - mid) < 5.2 * UNIT) & (Y > brim - 1.5 * UNIT) & (Y < brim + 6 * UNIT) & (a > 128)
    skin = near & (r > 135) & (r > b * 1.22) & (r > g * 1.1) & (r < g * 1.95)
    lab, n = label(skin)
    if n: big = np.bincount(lab.ravel()); skin &= (lab == 1 + np.argmax(big[1:])) & (big[lab] > 40)
    hair = near & ~skin & ~binary_dilation(red, iterations=1) & (abs(X - mid) < 3.4 * UNIT) & (Y < brim + 3.6 * UNIT) & (r > 48) & (r > g * 1.28) & (r < g * 1.95) & (r > b * 1.35)
    lab, n = label(binary_opening(hair, iterations=1))
    if n: hair &= binary_dilation((lab > 0) & (np.bincount(lab.ravel())[lab] > 9), iterations=2)
    out[skin] = 1; out[hair] = 2
    return out

def main(src):
    tmp = Path(tempfile.mkdtemp()); jobs = []; rows = []; n = []
    def frames(clip):
        d = tmp / clip
        if not d.exists(): d.mkdir(); subprocess.run(["ffmpeg", "-v", "error", "-i", str(Path(src) / f"cavalier-{clip}.mp4"), str(d / "%03d.png")], check=True)
        return d
    for clip, scale, ground, mid, moves in CLIPS:
        for name, pick, marks in moves:
            c, s, g, m = clip, scale, ground, mid
            if isinstance(pick, tuple):
                c, pick = pick
                if name == "run": s, g, m = RUN, None, None; pick = run(c, pick)
                else: g, m = GROUND[c]
            if name == "still": g, m = "own", STAND[c]
            n.append(len(pick))
            for i, k in enumerate(pick):
                mark = marks if isinstance(marks, tuple) else marks[i] if isinstance(marks, list) else marks[k]
                jobs.append((frames(c) / f"{k:03d}.png", s, WIPE.get((c, k)))); rows.append((name, len(rows) - i, len(pick), s, g, m, mark))
    with Pool(4) as p: got = p.map(picture, jobs)
    dyes = [dye(q[0]) for q in got]
    groups = []
    for kind, size in ((1, 20), (2, 20), (0, 215)):     # each its own part of the palette: skin and hair can be given other colours
        px = np.concatenate([q[0][(q[0][..., 3] > 110) & (d == kind)][:, :3] for q, d in zip(got, dyes)])
        im = Image.fromarray(px[: len(px) // 256 * 256].reshape(-1, 256, 3)).quantize(size, method=Image.Quantize.MEDIANCUT, kmeans=2)
        pal = np.array(im.getpalette()[: size * 3], np.float32).reshape(-1, 3); pal = pal[np.argsort(pal @ [.3, .59, .11])]
        groups.append(pal)
    from scipy.spatial import cKDTree
    trees = {1: (cKDTree(groups[0]), 1), 2: (cKDTree(groups[1]), 1 + len(groups[0])), 0: (cKDTree(groups[2]), 1 + len(groups[0]) + len(groups[1]))}
    WID = 2048; x = y = 1; tall = 0; at = []
    for i in sorted(range(len(got)), key=lambda i: -got[i][0].shape[0]):
        h, w = got[i][0].shape[:2]
        if x + w + 1 > WID: x = 1; y += tall + 1; tall = 0
        at.append((i, x, y)); x += w + 1; tall = max(tall, h)
    sheet = np.zeros((y + tall + 1, WID), np.uint8); pos = {}
    for i, x, y in at:
        c, d = got[i][0], dyes[i]; o = np.zeros(d.shape, np.uint8); on = c[..., 3] > 110
        for kind, (t, base) in trees.items():
            m = on & (d == kind)
            if m.any(): o[m] = base + t.query(c[m][:, :3].astype(np.float32))[1]
        sheet[y:y + o.shape[0], x:x + o.shape[1]] = o; pos[i] = (x, y)
    Image.fromarray(sheet, "L").save(HERE / "red-mage-man.png", optimize=True)
    out = []
    for i, ((c, x0, y0, foot), (name, first, count, s, g, m, mark)) in enumerate(zip(got, rows)):
        k = s * UNIT; h, w = c.shape[:2]
        if g is None:                                   # a run on the spot: the lowest foot of all is on the ground, the body in the middle
            g = max(got[j][3] for j in range(first, first + count)); m = 360 if len(mark) == 3 else np.mean([got[j][1] + got[j][0].shape[1] / k / 2 for j in range(first, first + count)])
        if g == "own": g = foot
        if len(mark) == 3: hx, hy, a, l, f = mark[0] * UNIT / 7.5, mark[1] * UNIT / 7.5, mark[2], .9, 1
        else: hx, hy, a, l, f = (mark[0] - x0) * k, (mark[1] - y0) * k, math.radians(mark[2]), mark[3], mark[4]
        out.append("{%d, %d, %d, %d, %.1ff, %.1ff, %.1ff, %.1ff, %.3ff, %.2ff, %d}" % (*pos[i], w, h, (m - x0) * k, (g - y0) * k, hx, hy, a, l, f))
    pal = [0] + [int(r) << 16 | int(g) << 8 | int(b) for G in groups for r, g, b in G]
    txt = "/* made by make.py */\n{.w = %d, .h = %d, .unit = %.1ff, .skin = %d, .hair = %d, .n = {%s}, .key = {%s}, .left = {%s},\n .pal = {%s},\n .q = {\n    %s}}\n" % (WID, sheet.shape[0], UNIT, len(groups[0]), len(groups[1]),
        ", ".join("{%s}" % ", ".join(map(str, n[v * 5:v * 5 + 5])) for v in range(3)), ", ".join("{%d, %d, %d, %d}" % tuple(q) for q in KEYS), ", ".join("{%.1ff, %.1ff}" % q for q in LEFT), ", ".join("0x%06x" % p for p in pal), ",\n    ".join(out))
    (HERE / "red-mage-man.h").write_text(txt)
    print(len(out), "pictures", sheet.shape, (HERE / "red-mage-man.png").stat().st_size, n)
if __name__ == "__main__": main(sys.argv[1])
