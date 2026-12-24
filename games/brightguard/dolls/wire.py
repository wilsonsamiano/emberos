"""Cuts a turnaround sheet from a few points on each border (heroes.py).

Between two points the border follows the ink, so a rough guess is enough. What
arms and hair covered is filled in from the cloth beside it. cut.py packs the
pieces."""
import numpy as np
from PIL import Image, ImageDraw
from scipy.ndimage import (binary_closing, binary_dilation, binary_erosion, binary_fill_holes, binary_opening,
                           distance_transform_edt as distance, gaussian_filter, label)
from skimage.graph import route_through_array
import cut

K = 1 / 0.7         # sheet pixels to a unit of heroes.py
UNIT = 25           # sheet pixels to a unit of the figure
VIEWS = ["front", "half", "side", "away", "back"]
UP = np.array([[0, 0, 0], [0, 1, 0], [0, 1, 0]], bool)      # for growing upward only


class Sheet:
    def __init__(self, img):
        self.img = img
        self.H, self.W = img.shape[:2]
        a, light = img[..., 3] / 255, (img[..., :3] @ np.array([0.3, 0.59, 0.11])) / 255
        self.on = a > 0.05
        self.cost = np.where(a > 0.4, 0.04 + np.minimum(light, 0.6) ** 1.3 * 1.6, 0.10)

    def wire(self, pts, closed=False):
        """the way along the ink from point to point"""
        pts = [(min(max(int(round(x * K)), 0), self.W - 1), min(max(int(round(y * K)), 0), self.H - 1)) for x, y in pts]
        at = []
        for i, (x, y) in enumerate(pts):
            if not closed and i in (0, len(pts) - 1):
                at.append((x, y))
                continue
            y0, x0 = max(0, y - 5), max(0, x - 5)           # a point goes to the darkest place close by
            c = self.cost[y0:y + 6, x0:x + 6]
            yy, xx = np.mgrid[y0:y0 + c.shape[0], x0:x0 + c.shape[1]]
            j = np.argmin(c + 0.012 * np.hypot(yy - y, xx - x))
            at.append((int(xx.flat[j]), int(yy.flat[j])))
        if closed:
            at.append(at[0])
        out = []
        for (x0, y0), (x1, y1) in zip(at, at[1:]):
            long = max(1, np.hypot(x1 - x0, y1 - y0))
            if long < 3:
                out += [(x0, y0), (x1, y1)]
                continue
            ax, bx = max(0, min(x0, x1) - 30), min(self.W, max(x0, x1) + 31)
            ay, by = max(0, min(y0, y1) - 30), min(self.H, max(y0, y1) + 31)
            yy, xx = np.mgrid[ay:by, ax:bx]
            off = abs((xx - x0) * (y1 - y0) - (yy - y0) * (x1 - x0)) / long         # not too far from the straight line
            path, _ = route_through_array(self.cost[ay:by, ax:bx] + 0.0012 * off, (y0 - ay, x0 - ax), (y1 - ay, x1 - ax), geometric=True)
            out += [(x + ax, y + ay) for y, x in path]
        return out

    def area(self, poly):
        return cut.inside(poly, self.W, self.H)


def big(m, share=0.03):
    """without the crumbs"""
    tag, n = label(m)
    if n < 2:
        return m
    size = np.bincount(tag.ravel())
    size[0] = 0
    return (size > size.max() * share)[tag]


def disk(r):
    y, x = np.mgrid[-r:r + 1, -r:r + 1]
    return x * x + y * y <= r * r


def grow(m, n, within, how=None):
    return binary_dilation(m, how, n, mask=within | m)


def shut(m, r):
    """with every notch narrower than 2r closed"""
    q = np.pad(m, r + 2)
    return (distance(distance(~q) <= r) > r)[r + 2:-r - 2, r + 2:-r - 2] | m


def ramp(v, a, b):
    return ((v - a) / (b - a)).clip(0, 1)


def middle(m, y):
    """the middle of a piece at this height, or at the closest one it has"""
    rows = np.nonzero(m.any(1))[0]
    xs = np.nonzero(m[rows[np.argmin(abs(rows - int(y)))]])[0]
    return (xs.min() + xs.max()) / 2


def masks(s, kind, v, x0, x1):
    """which pixels belong to which piece"""
    on = np.zeros((s.H, s.W), bool)
    on[:, x0:x1] = True
    on &= s.on

    def above(path):
        return s.area(path + [(x1, path[-1][1]), (x1, 0), (x0, 0), (x0, path[0][1])])

    def beside(path, edge):
        return s.area(path + [(edge, path[-1][1]), (edge, path[0][1])])

    neck, hem = above(s.wire(v["neck"])), above(s.wire(v["hem"]))
    head, hair = on & neck, np.zeros_like(on)
    if "hair" in v:
        for p in v["hair"]:
            hair |= s.area(s.wire(p, True))
        r, g, b = [s.img[..., i].astype(int) for i in range(3)]
        hair = big(hair & on & (0.3 * r + 0.59 * g + 0.11 * b < 175) & (r >= b - 4), 0.02)
    for p in v.get("extra", []):
        hair |= s.area([(x * K, y * K) for x, y in p]) & on
    m = {"above": neck, "hem": hem}
    if kind == "side":
        arms = m["arm_r"] = on & s.area(s.wire(v["arm"], True)) & ~head
    else:
        arms = np.zeros_like(on)
        near_, other = ("arm_r", "arm_l") if kind in ("front", "half") else ("arm_l", "arm_r")
        right = v["right"] if "right" in v else [(2 * v["c"] - x, y) for x, y in v["left"]]
        for name, pts, edge in ((near_, v["left"], x0), (other, right, x1)):
            m[name] = on & beside(s.wire(pts), edge) & ~head
            arms |= m[name]
    m["body"] = on & ~neck & hem & ~arms
    legs = on & ~hem & ~arms & ~neck
    div = s.wire(v["div"]) if "div" in v else [(int(v["c"] * K), 0), (int(v["c"] * K), s.H)]
    if kind == "side":
        m["leg_r"] = legs & s.area([(div[0][0], 0)] + div + [(x0, div[-1][1]), (x0, 0)])
    else:
        left = s.area([(div[0][0], 0)] + div + [(x0, s.H), (x0, 0)])
        a, b = ("leg_r", "leg_l") if kind in ("front", "half") else ("leg_l", "leg_r")
        m[a], m[b] = legs & left, legs & ~left
    m["head"] = big(head | hair)
    m["hair"] = hair & ~head        # what hangs down over the body and the arms
    for p in m:
        if p not in ("head", "hair", "above", "hem"):
            m[p] = big(m[p], 0.005 if p == "body" else 0.03)
    return m


def looks(img, m, h, kind, nx, ne, area):
    """red: skin, green: hair. Leather, wood and gold are warm as well"""
    r, g, b = [img[..., i].astype(np.float32) for i in range(3)]
    q = np.maximum(r, 1)
    warm = ramp(r - b, 6, 20) * ramp(g / q, 0.36, 0.46) * (img[..., 3] / 255) * (((r - b) / q < 0.72) | (r < 140))
    head = m["head"] | m["hair"]
    # the face: a large light patch, with the eyes and the mouth in it, and its shadows close by
    face = binary_opening((r > 190) & (g / q > 0.62) & (g / q < 0.87) & (b / q > 0.46) & (b / q < 0.76) & head, disk(2))
    tag, n = label(face)
    if n:
        size = np.bincount(tag.ravel())
        size[0] = 0
        face = (size > 400)[tag]
    ys, xs = np.nonzero(head)
    at = slice(ys.min(), ys.max() + 1), slice(xs.min(), xs.max() + 1)
    zone = np.zeros_like(head)
    zone[at] = binary_dilation(binary_fill_holes(binary_closing(np.pad(face[at], 12), disk(9)))[12:-12, 12:-12], disk(4))
    zone &= head
    wide = binary_dilation(zone, iterations=16) & head
    skin = np.maximum(warm * zone * ramp(r, 112, 150), warm * wide * ramp(b / q, 0.45, 0.51) * ramp(r, 78, 110))
    hair = warm * head * (1 - skin) * ramp(g / q, 0.44, 0.52) * np.maximum(ramp((g - b) / q, 0.03, 0.09), r < 70)
    Y, X = np.mgrid[0:head.shape[0], 0:head.shape[1]]
    tone = warm * ramp(r, 100, 140) * (g / q < 0.87) * (g / q > 0.5)
    for piece, y0, y1, w in h["skin"]:
        for a in ["arm_r", "arm_l"] if piece == "arm" else [piece]:
            if a not in m:
                continue
            z = m[a] & (Y > y0 * K) & (Y < y1 * K)
            if piece == "body":
                z &= abs(X - nx) < w * K
                if kind in ("away", "back"):
                    z &= Y < ne + 16 * K
                sure = binary_opening(z & (r > 165) & (b / q > 0.54) & (g / q > 0.66) & (b / q < 0.80) & (r - b > 45), disk(2))
                z &= binary_dilation(sure, disk(5)) | (binary_dilation(sure, iterations=26) & (b / q > 0.47))
            skin = np.maximum(skin, tone * z * (1 - hair))
    for p in h[kind].get("nohair", []):
        hair = hair * ~area(p)
    return np.dstack([skin * 255, hair * 255, skin * 0]).astype(np.uint8)


def wanted(m, kind, nx, hair):
    """for each piece: what the sheet shows of it, what has to be made up, and what not to take colours from"""
    arms, body, none = m["arm_r"] | m.get("arm_l", False), m["body"], np.zeros_like(hair)
    out = {}
    if kind == "side":
        hid = arms & (distance(m["arm_r"] | body | m["leg_r"]) > 13) & m["hem"]
    else:
        hid = (shut(body & ~hair, 60) | (distance(~body) < 9)) & arms & m["hem"]
    hid = binary_opening(body | hid, disk(9)) & hid
    hid |= binary_fill_holes(body | hid) & ~body
    tag, _ = label(body | hid)
    hid &= tag == np.bincount(tag[body]).argmax()
    chin = m["head"] & ~hair & (abs(np.arange(hair.shape[1]) - nx) < 75)
    chin = grow(body & ~hair, 40, chin, UP) & m["head"]
    out["body"] = body, hid | chin, hair
    for p in ("arm_r", "arm_l"):
        if p not in m:
            continue
        a, hole = big(binary_opening(m[p] & ~hair, disk(3))), none.copy()
        if (hair & m[p]).any():         # hair lay over it
            ys, xs = np.nonzero(m[p])
            at = slice(max(0, ys.min() - 50), ys.max() + 50), slice(max(0, xs.min() - 50), xs.max() + 50)
            hole[at] = binary_closing(a[at], disk(34)) & hair[at] & m[p][at]
        out[p] = a, hole, none
    for p, q in (("leg_r", "leg_l"), ("leg_l", "leg_r")):
        if p not in m:
            continue
        leg = big(binary_opening(m[p], disk(3)))
        all_ = leg | (arms & ~m["hem"] & ~m["above"]) if kind == "side" else shut(leg, 45) & (leg | (arms & ~m["hem"]))
        all_ = grow(all_, 48, (body | arms) & ~m.get(q, none), UP)
        out[p] = leg, all_ & ~leg, none
    out["head"] = m["head"] | hair, none, none
    return out, hid


def fill(c, look, have, want, no, body, hid, side=False):
    """the picture and the look of a piece, with what was covered made up from the cloth beside it"""
    al = np.where(have, c[..., 3], 0)
    if want.any():
        rgb = c[..., :3]
        core = binary_erosion(have & (c[..., 3] > 200) & ~no, iterations=3)
        if not core.any():
            core = have
        if body:                        # not from the ink and the folds
            top = rgb.max(2)
            lit = core & (top > 0.55 * np.median(top[core]))
            core = lit if lit.sum() > 500 else core
        _, (iy, ix) = distance(~core, return_indices=True)
        soft = np.dstack([gaussian_filter(np.where(core, rgb[..., i], rgb[iy, ix, i]).astype(np.float32), 7) for i in range(3)])
        ink = binary_dilation(want, iterations=4) & have & ~no & (rgb.max(2) < 95) & ~want     # the line where it was covered goes too
        if body:                        # in the shade of the arm, with a line round it like everything else
            edge = distance(np.pad(have | want, 1))[1:-1, 1:-1]
            shade = 1 - (1 - np.where(edge < 3.6, 0.16, 0.70)) * np.minimum(1, distance(~(have & ~want)) / 7)
            soft = soft * np.where(hid & want, 1 if side else shade, 1)[..., None]
            if side:
                soft = np.where((hid & want)[..., None], cut.across(np.where(core[..., None], rgb, soft).clip(0, 255).astype(np.uint8), core, hid & want, have | want), soft)
        c = np.dstack([np.where((want | ink)[..., None], soft, rgb), np.where(want, 255, al)]).astype(np.uint8)
        look = np.where(want[..., None], look[iy, ix] * np.array([1, 0, 0]) if body else 0, look).astype(np.uint8)     # skin goes on under the chin
    else:
        c = np.dstack([c[..., :3], al]).astype(np.uint8)
    return c, (look * (have | want)[..., None]).astype(np.uint8)


def pieces(full, h):
    """for each view, every piece: picture, look, joints; and the bones, measured from the front"""
    sh, el, ha, hip, kn, an, ne = [y * K for y in h["levels"]]
    lit, views, bones = np.dstack([cut.lighter(full.img[..., :3]), full.img[..., 3]]), [], None
    for kind, box in zip(VIEWS, h["boxes"]):
        v = h[kind]
        m = masks(full, kind, v, int(box[0] * K), int(box[1] * K))
        x0, x1 = max(0, int(box[0] * K) - 60), min(full.W, int(box[1] * K) + 60)
        m = {p: a[:, x0:x1] for p, a in m.items()}
        hair, W = m["hair"], x1 - x0
        m["body"] &= binary_opening(m["body"], disk(2)) | hair
        if "c" in v:
            c = nx = v["c"] * K - x0
        else:
            c = middle(m["leg_r"] | m.get("leg_l", False), hip + 30)
            nx = middle(m["body"] & ~hair & (abs(np.arange(W) - middle(m["head"], ne - 25)) < 110), ne + 14)
        look = looks(full.img[:, x0:x1], m, h, kind, nx, ne, lambda p: full.area([(x * K, y * K) for x, y in p])[:, x0:x1])
        want, hid = wanted(m, kind, nx, hair)
        j = {"head": [(nx, ne)], "body": [(c, hip), (nx, ne)]}
        for p in want:
            a = want[p][0] | want[p][1]
            if p.startswith("arm"):
                j[p] = [(middle(a, y), y) for y in (sh, el, ha)]
            elif p.startswith("leg"):
                up = p == "leg_l" and kind in ("half", "away")          # the far leg stands higher on the sheet
                j[p] = [(middle(a, hip + 20), hip)] + [(middle(a, y), y) for y in (kn - 16 * up, an - 44 * up)]
        if kind == "front":
            def long(p, i):
                return float(np.hypot(j[p][i][0] - j[p][i + 1][0], j[p][i][1] - j[p][i + 1][1])) / UNIT
            bones = dict(thigh=long("leg_r", 0), shin=long("leg_r", 1), ankle=2.6, hipw=(j["leg_l"][0][0] - j["leg_r"][0][0]) / UNIT / 2,
                         neck=(hip - ne) / UNIT, shy=(hip - sh) / UNIT, shw=(j["arm_l"][0][0] - j["arm_r"][0][0]) / UNIT / 2,
                         upper=(long("arm_r", 0) + long("arm_l", 0)) / 2, fore=(long("arm_r", 1) + long("arm_l", 1)) / 2)
        done = {}
        for p, (have, more, no) in want.items():
            ys, xs = np.nonzero(have | more)
            ax, ay = max(0, xs.min() - 6), max(0, ys.min() - 6)
            at = slice(ay, ys.max() + 7), slice(ax, xs.max() + 7)
            img, l = fill(lit[:, x0:x1][at], look[at], have[at], more[at], no[at], p == "body", hid[at], kind == "side")
            done[p] = img, l, [(x - ax, y - ay) for x, y in j[p]]
            if p == "body":
                spots = [(j[a][0][0] - ax, j[a][0][1] - ay) for a in ("arm_r", "arm_l" if "arm_l" in j else "arm_r")]
        views.append((done, spots))
    return views, bones


def build(name, img, h, out, want=6.0):
    """want: how many pixels to keep for a unit of the figure"""
    views, bones = pieces(Sheet(img), h)
    k, crops, spots = want / UNIT, [], []
    for done, at in views:
        for p in cut.PIECES:
            q = p if p in done else p.replace("_l", "_r")
            c, l, j = done[q]
            l = np.dstack([l, np.full(l.shape[:2], 255, np.uint8)])
            crops.append((cut.bleed(cut.shrink(c, k)), cut.shrink(l, k), [(x * k, y * k) for x, y in j], int(q != p)))
        spots.append([(x * k, y * k) for x, y in at])
    cut.pack(name, crops, spots, bones, want, out)
