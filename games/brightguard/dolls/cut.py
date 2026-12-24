#!/usr/bin/env python3
"""Cuts a turnaround sheet into the pieces doll.h moves about.

build() takes the sheet with five figures (front, half right, side, half away,
back), and for each the outline of every piece and the joints in it; sheets.py
has those. What a limb hid is filled in from around it, so that nothing gapes
when it moves away. It writes <name>.png (all the pieces, packed),
<name>-look.png (red: skin, green: hair) and <name>.h (where each piece is, and
its joints)."""
import sys, os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from scipy.ndimage import distance_transform_edt, gaussian_filter, gaussian_filter1d, label

PIECES = ["head", "body", "arm_r", "arm_l", "leg_r", "leg_l"]
JOINTS = {"head": 1, "body": 2, "arm_r": 3, "arm_l": 3, "leg_r": 3, "leg_l": 3}


def fill(px, have, want):
    """spreads the colours at the edge of `have` over the rest of `want`"""
    px, have = px.astype(np.float32).copy(), have.copy()
    while True:
        todo = want & ~have
        if not todo.any():
            return px.astype(np.uint8), have
        n = np.zeros(have.shape, np.float32)
        s = np.zeros(px.shape, np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0), (1, 1), (1, -1), (-1, 1), (-1, -1)):
            h = np.roll(have, (dy, dx), (0, 1))
            n += h
            s += np.roll(px, (dy, dx), (0, 1)) * h[..., None]
        now = todo & (n > 0)
        if not now.any():
            return px.astype(np.uint8), have
        px[now] = s[now] / n[now][:, None]
        have |= now


def across(rgb, core, hole, all_, band=34, gap=7):
    """what an arm hid seen from the side: the coat, its seams and its belt go on round the body, so each row turns back
    the cloth in front of the arm. Smears of the arm's own colours looked like one more arm behind the one that swings"""
    H, W = hole.shape
    rows = np.nonzero(hole.any(1))[0]
    if not len(rows):
        return rgb
    edge = np.array([np.nonzero(hole[y])[0].max() for y in rows], np.float32)
    edge = gaussian_filter1d(edge, 6, mode="nearest")
    _, (iy, ix) = distance_transform_edt(~core, return_indices=True)
    ys, xs = np.nonzero(hole)
    far = np.maximum(0, edge[np.searchsorted(rows, ys)] - xs) % (2 * band)
    sx = (edge[np.searchsorted(rows, ys)] + gap + np.minimum(far, 2 * band - far)).round().astype(int).clip(0, W - 1)
    new = rgb.astype(np.float32).copy()
    new[ys, xs] = rgb[iy[ys, sx], ix[ys, sx]]
    n = np.maximum(gaussian_filter(hole.astype(np.float32), (1.2, 3)), 1e-3)
    soft = np.dstack([gaussian_filter(new[..., i] * hole, (1.2, 3)) / n for i in range(3)])
    rim = distance_transform_edt(np.pad(hole | all_, 1))[1:-1, 1:-1]
    return np.where(hole[..., None], soft * np.where(rim < 3.6, 0.3, 0.86)[..., None], rgb).clip(0, 255).astype(np.uint8)


def bleed(rgba):
    """gives see-through pixels the colour next to them, so that edges stay clean when they are blended"""
    rgb, have = fill(rgba[..., :3], rgba[..., 3] > 200, rgba[..., 3] >= 0)
    return np.dstack([rgb, rgba[..., 3]])


def inside(poly, w, h):
    m = Image.new("1", (w, h))
    ImageDraw.Draw(m).polygon([tuple(p) for p in poly], fill=1)
    return np.array(m)


def whole(m):
    """without the crumbs: only the largest patch, and others that are a fair size beside it"""
    tag, n = label(m)
    if n < 2:
        return m
    size = np.bincount(tag.ravel())
    size[0] = 0
    return (size > size.max() * 0.03)[tag]


def lighter(rgb):
    """paintings are dark for something so small on a sunlit field: lift the shadows, keep the colours full"""
    c = (rgb.astype(np.float32) / 255) ** 0.80
    grey = c @ np.array([0.3, 0.59, 0.11], np.float32)
    return ((grey[..., None] + (c - grey[..., None]) * 1.14).clip(0, 1) * 255).round().astype(np.uint8)


def shrink(a, k):
    """a smaller copy; see-through pixels do not darken the edges"""
    h, w = a.shape[:2]
    size = (max(1, round(w * k)), max(1, round(h * k)))
    al = a[..., 3:].astype(np.float32) / 255
    pre = [Image.fromarray(a[..., i].astype(np.float32) * al[..., 0]).resize(size, Image.LANCZOS) for i in range(3)]
    al = np.array(Image.fromarray(al[..., 0]).resize(size, Image.LANCZOS)).clip(0, 1)
    rgb = np.dstack([np.array(p) for p in pre]) / np.maximum(al, 0.02)[..., None]
    return np.dstack([rgb.clip(0, 255), al * 255]).round().astype(np.uint8)


def build(name, sheet, views, bones, unit, out, want=6.0):
    """sheet: the picture (rgba) and which of it is skin and hair (rgb). A view has, for each piece, `cut` (its outline
    on the sheet), `under` (outlines of what is hidden and must be filled in), `cloth` (the same, from the dark cloth around it only), `joints`, and `far` (a piece that is
    hidden altogether, and the one to use for it). unit: sheet pixels to a unit of the figure; want: how many to keep"""
    img, look = sheet
    img = np.dstack([lighter(img[..., :3]), img[..., 3]])
    H, W = img.shape[:2]
    k = want / unit
    crops, spots = [], []
    for v in views:
        own = {p: inside(o, W, H) & (img[..., 3] > 0) for p, o in v["cut"].items()}
        arms = own["arm_r"] | own.get("arm_l", False)
        body = own["body"] & ~arms & ~own["head"]
        legs = {p: own[p] & ~arms & ~(inside(v["skirt"], W, H) if "skirt" in v else False) for p in ("leg_r", "leg_l") if p in own}
        own.update(body=body, **legs)
        own = {p: whole(m) for p, m in own.items()}
        for p in PIECES:
            src = v.get("far", {}).get(p)
            q = src or p
            m = own[q]
            want_, cloth = np.zeros((H, W), bool), np.zeros((H, W), bool)
            for o in v.get("under", {}).get(q, []):
                want_ |= inside(o, W, H)
            for o in v.get("cloth", {}).get(q, []):
                cloth |= inside(o, W, H)
            want_ |= cloth
            ys, xs = np.nonzero(m | want_)
            x0, y0, x1, y1 = max(0, xs.min() - 6), max(0, ys.min() - 6), min(W, xs.max() + 7), min(H, ys.max() + 7)
            c, l, m, want_, cloth = [a[y0:y1, x0:x1] for a in (img, look, m, want_, cloth)]
            al = np.where(m, c[..., 3], 0)
            if want_.any():
                # not from the ink line at the edge of what is there
                core = np.array(Image.fromarray(np.where(m & (c[..., 3] > 200), 255, 0).astype(np.uint8)).filter(ImageFilter.MinFilter(7))) > 0
                rgb, have = fill(c[..., :3], core, want_ | m)
                if cloth.any():
                    plain = core & (c[..., :3].max(2) < 105) & ~cloth
                    r2, h2 = fill(c[..., :3], plain, cloth | m)
                    rgb = np.where((cloth & h2)[..., None], r2, rgb)
                    if "arm_l" in v.get("far", {}):        # seen from the side
                        rgb = across(np.where(core[..., None], c[..., :3], rgb), core & ~cloth, cloth, m)
                keep = m & ~(want_ & ~core)
                c = np.dstack([np.where(keep[..., None], c[..., :3], rgb), np.where(want_ & have, 255, al)]).astype(np.uint8)
            else:
                c = np.dstack([c[..., :3], al]).astype(np.uint8)
            l = np.dstack([l * (m | want_)[..., None] * ([1, 1, 1] if p == "head" else [1, 0, 0]), np.full(m.shape, 255, np.uint8)]).astype(np.uint8)
            crops.append((bleed(shrink(c, k)), shrink(l, k), [((x - x0) * k, (y - y0) * k) for x, y in v["joints"][q]], 1 if src else 0))
            if p == "body":
                spots.append([((x - x0) * k, (y - y0) * k) for x, y in (v["joints"]["arm_r"][0], v["joints"][v.get("far", {}).get("arm_l", "arm_l")][0])])
    pack(name, crops, spots, bones, want, out)


def pack(name, crops, spots, bones, unit, out):
    """crops: picture, look, joints and shade of the six pieces of each view; spots: the shoulders on each body"""
    # shelves, tallest first
    W, x, y, shelf, at = 1024, 1, 1, 0, {}
    for i in sorted(range(len(crops)), key=lambda i: -crops[i][0].shape[0]):
        h, w = crops[i][0].shape[:2]
        if x + w + 1 > W:
            x, y, shelf = 1, y + shelf + 1, 0
        at[i] = (x, y)
        x += w + 1
        shelf = max(shelf, h)
    H = y + shelf + 1
    sheet, dye = np.zeros((H, W, 4), np.uint8), np.zeros((H, W, 3), np.uint8)
    lines = []
    for i, (img, look, js, shade) in enumerate(crops):
        x, y = at[i]
        h, w = img.shape[:2]
        sheet[y:y + h, x:x + w] = img
        dye[y:y + h, x:x + w] = look[..., :3]
        js = list(js) + [js[-1]] * (3 - len(js))
        lines.append("{%d, %d, %d, %d, {%s}, %d}" % (x, y, w, h, ", ".join("{%.1ff, %.1ff}" % j for j in js), shade))
    Image.fromarray(sheet).save(os.path.join(out, name + ".png"))
    Image.fromarray(dye).save(os.path.join(out, name + "-look.png"))
    with open(os.path.join(out, name + ".h"), "w") as f:
        f.write("/* made by cut.py */\n{.w = %d, .h = %d, .unit = %.3ff, " % (W, H, unit))
        f.write(", ".join(".%s = %.2ff" % b for b in bones.items()) + ", .p = {\n")
        for v in range(5):
            f.write("    {" + ",\n     ".join(lines[v * 6:v * 6 + 6]) + "},\n")
        f.write("}, .sh = {%s}}\n" % ", ".join("{%s}" % ", ".join("{%.1ff, %.1ff}" % j for j in s) for s in spots))
    print(name, W, H)
