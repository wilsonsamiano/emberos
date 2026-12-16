#!/usr/bin/env python3
"""Draws Ember's own game boxes for entries that aren't games and so have no
box anywhere online: today PortMaster (the ports store under Ports), which
otherwise shows the plain card with its name. Ember's design, not PortMaster's
logo: a night harbour, a cargo ship whose containers are game cartridges, the
Ember flame on the spine. Needs Pillow; writes portmaster.png beside itself.

  python3 launcher/boxes/gen.py

SPDX-License-Identifier: GPL-2.0-or-later
"""
import math, os, random
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = os.path.join(HERE, "..", "fonts", "DejaVuSans-Bold.ttf")
FLAME = os.path.join(HERE, "..", "icons", "png", "brand-mark.png")
W, H = 600, 840          # a game case's shape (the launcher keeps a 400px copy)
S = 2                    # drawn twice the size, then scaled down: smooth edges


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(len(a)))


def gradient(w, h, stops):
    im = Image.new("RGBA", (w, h))
    px = im.load()
    for y in range(h):
        t = y / (h - 1)
        for i in range(len(stops) - 1):
            if stops[i][0] <= t <= stops[i + 1][0]:
                k = (t - stops[i][0]) / (stops[i + 1][0] - stops[i][0])
                c = lerp(stops[i][1], stops[i + 1][1], k)
                break
        for x in range(w):
            px[x, y] = c
    return im


def font(size):
    return ImageFont.truetype(FONT, size * S)


def text_c(d, cx, y, s, f, fill, spacing=0):
    if spacing:
        # letter-spaced (for small capitals)
        widths = [d.textlength(ch, font=f) for ch in s]
        total = sum(widths) + spacing * S * (len(s) - 1)
        x = cx - total / 2
        for ch, wd in zip(s, widths):
            d.text((x, y), ch, font=f, fill=fill)
            x += wd + spacing * S
        return
    wd = d.textlength(s, font=f)
    d.text((cx - wd / 2, y), s, font=f, fill=fill)


def cartridge(d, x, y, w, h, body, label):
    """a cartridge seen from the front, as a container on the ship"""
    n = 0.16 * w
    d.polygon([(x, y), (x + w - n, y), (x + w, y + n), (x + w, y + h), (x, y + h)], fill=body)
    d.rounded_rectangle([x + 0.14 * w, y + 0.18 * h, x + 0.86 * w, y + 0.62 * h], radius=0.05 * w, fill=label)
    for i in range(5):           # the contacts
        gx = x + 0.2 * w + i * 0.13 * w
        d.rectangle([gx, y + 0.76 * h, gx + 0.07 * w, y + 0.92 * h], fill=lerp(body, (0, 0, 0, 255), 0.35))


def main():
    w, h = W * S, H * S
    im = gradient(w, h, [(0.0, (14, 18, 44, 255)), (0.52, (40, 30, 80, 255)),
                         (0.70, (204, 92, 56, 255)), (0.701, (26, 54, 96, 255)), (1.0, (8, 16, 36, 255))])
    d = ImageDraw.Draw(im)
    horizon = int(0.70 * h)

    # stars
    rnd = random.Random(7)
    for _ in range(90):
        sx, sy = rnd.uniform(0, w), rnd.uniform(0.2 * h, horizon - 0.12 * h)
        r = rnd.choice((1, 1, 1.5, 2)) * S
        a = rnd.randint(90, 230)
        d.ellipse([sx - r, sy - r, sx + r, sy + r], fill=(255, 240, 220, a))

    # the setting sun: a glow, then the disc, cut by the sea
    glow = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    cx, cy = int(0.56 * w), horizon
    for r, a in ((260, 40), (200, 60), (150, 90)):
        gd.ellipse([cx - r * S, cy - r * S, cx + r * S, cy + r * S], fill=(255, 140, 60, a))
    glow = glow.filter(ImageFilter.GaussianBlur(40 * S))
    im.alpha_composite(glow)
    d = ImageDraw.Draw(im)
    r = 176 * S
    sun = gradient(2 * r, r, [(0.0, (255, 214, 120, 255)), (1.0, (255, 110, 54, 255))])
    mask = Image.new("L", (2 * r, r), 0)
    ImageDraw.Draw(mask).ellipse([0, 0, 2 * r, 2 * r], fill=255)
    im.paste(sun, (cx - r, cy - r), mask)
    d = ImageDraw.Draw(im)
    for i, yy in enumerate(range(cy - 96 * S, cy, 20 * S)):   # the sun's stripes
        d.rectangle([cx - r, yy, cx + r, yy + (3 + 2 * i) * S], fill=(200, 92, 58, 255))

    # the sea: reflections
    for i in range(9):
        yy = horizon + 56 * S + i * 20 * S
        ww = (200 - i * 14) * S
        d.rounded_rectangle([cx - ww / 2, yy, cx + ww / 2, yy + 5 * S], radius=3 * S,
                            fill=(255, 150, 80, max(30, 150 - i * 11)))

    # the ship (its own shapes; the hull rides on the horizon)
    hull_y = horizon - 22 * S
    bx0, bx1 = int(0.12 * w), int(0.86 * w)
    hull = (16, 24, 48, 255)
    d.polygon([(bx0 - 20 * S, hull_y), (bx1 + 34 * S, hull_y - 26 * S), (bx1 - 10 * S, horizon + 46 * S),
               (bx0 + 26 * S, horizon + 46 * S)], fill=hull)
    d.line([(bx0 - 10 * S, hull_y + 14 * S), (bx1 + 22 * S, hull_y - 10 * S)], fill=(255, 120, 60, 255), width=5 * S)
    # the bridge at the back
    d.rectangle([bx0 + 10 * S, hull_y - 120 * S, bx0 + 78 * S, hull_y], fill=hull)
    d.rectangle([bx0 + 22 * S, hull_y - 170 * S, bx0 + 64 * S, hull_y - 120 * S], fill=hull)
    for i in range(3):
        wy = hull_y - 106 * S + i * 30 * S
        d.rectangle([bx0 + 22 * S, wy, bx0 + 66 * S, wy + 10 * S], fill=(255, 196, 110, 255))
    # the cargo: cartridges stacked as containers
    cols = [((236, 92, 62, 255), (255, 226, 196, 255)), ((92, 178, 240, 255), (220, 240, 255, 255)),
            ((252, 186, 64, 255), (255, 246, 214, 255)), ((128, 220, 150, 255), (226, 252, 230, 255)),
            ((206, 120, 236, 255), (246, 226, 255, 255))]
    cw, ch, gap = 56 * S, 48 * S, 6 * S
    x0 = bx0 + 92 * S
    stack = [3, 2, 3, 2, 0]
    k = 0
    for c, n in enumerate(stack):
        for j in range(n):
            x = x0 + c * (cw + gap)
            y = hull_y - (j + 1) * (ch + gap) - c * 4 * S
            body, label = cols[k % len(cols)]
            cartridge(d, x, y, cw, ch, body, label)
            k += 3
    # a crane at the bow, lifting one more in over the short stack
    mx = bx1 - 2 * S
    d.rectangle([mx - 8 * S, hull_y - 216 * S, mx + 8 * S, hull_y], fill=hull)
    hx = x0 + 4 * (cw + gap) + cw / 2            # over the last column
    tip = (hx, hull_y - 236 * S)
    d.line([(mx, hull_y - 206 * S), tip], fill=hull, width=12 * S)
    d.line([(mx, hull_y - 150 * S), tip], fill=hull, width=5 * S)
    d.line([tip, (tip[0], hull_y - 150 * S)], fill=(14, 20, 40, 255), width=3 * S)
    cartridge(d, tip[0] - cw / 2, hull_y - 150 * S, cw, ch, (255, 120, 60, 255), (255, 232, 200, 255))

    # the title, over the night sky
    d = ImageDraw.Draw(im)
    f_small = font(22)
    text_c(d, w / 2, 64 * S, "PORTS  &  PC GAMES", f_small, (255, 190, 140, 255), spacing=3)
    f_title = font(92)
    # a soft shadow, then the word
    sh = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    text_c(ImageDraw.Draw(sh), w / 2 + 4 * S, 104 * S, "Port", f_title, (0, 0, 0, 200))
    text_c(ImageDraw.Draw(sh), w / 2 + 4 * S, 200 * S, "Master", f_title, (0, 0, 0, 200))
    im.alpha_composite(sh.filter(ImageFilter.GaussianBlur(6 * S)))
    d = ImageDraw.Draw(im)
    tw = gradient(w, 200 * S, [(0.0, (255, 246, 228, 255)), (1.0, (255, 178, 112, 255))])
    tm = Image.new("L", (w, 200 * S), 0)
    md = ImageDraw.Draw(tm)
    text_c(md, w / 2, 0, "Port", f_title, 255)
    text_c(md, w / 2, 96 * S, "Master", f_title, 255)
    im.paste(tw, (0, 100 * S), tm)
    d = ImageDraw.Draw(im)
    text_c(d, w / 2, 304 * S, "Hundreds of free games to download", font(20), (210, 206, 240, 255))

    # the bottom band: what it is, and Ember's flame
    d.rectangle([0, h - 74 * S, w, h], fill=(10, 12, 26, 235))
    d.line([(0, h - 74 * S), (w, h - 74 * S)], fill=(255, 120, 60, 255), width=3 * S)
    flame = Image.open(FLAME).convert("RGBA")
    fh = 50 * S
    flame = flame.resize((int(flame.width * fh / flame.height), fh), Image.LANCZOS)
    im.alpha_composite(flame, (26 * S, h - 62 * S))
    d = ImageDraw.Draw(im)
    d.text((26 * S + flame.width + 14 * S, h - 58 * S), "Ember OS", font=font(22), fill=(255, 236, 220, 255))
    d.text((26 * S + flame.width + 14 * S, h - 30 * S), "ports store", font=font(15), fill=(170, 168, 200, 255))
    f_badge = font(17)
    s = "OPEN TO BROWSE"
    bw = d.textlength(s, font=f_badge) + 34 * S
    d.rounded_rectangle([w - 26 * S - bw, h - 54 * S, w - 26 * S, h - 20 * S], radius=17 * S, fill=(255, 120, 60, 255))
    text_c(d, w - 26 * S - bw / 2, h - 47 * S, s, f_badge, (24, 14, 10, 255))

    # a thin frame, like a printed case insert
    d.rectangle([0, 0, w - 1, h - 1], outline=(255, 255, 255, 40), width=3 * S)

    out = im.resize((W, H), Image.LANCZOS).convert("RGB")
    out.save(os.path.join(HERE, "portmaster.png"), optimize=True)


if __name__ == "__main__":
    main()
