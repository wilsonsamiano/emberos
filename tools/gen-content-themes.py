#!/usr/bin/env python3
# Makes the themes offered in Settings > Library > Get themes & games
# (content/themes/<name>/theme.ini + wallpaper.jpg) and their entries in
# content/content.cfg. The pictures are drawn here, so they are Ember's own
# (CC0). Run it again after changing a theme:  python3 tools/gen-content-themes.py
#
# SPDX-License-Identifier: GPL-2.0-or-later
import math, os, random, re
from PIL import Image, ImageDraw, ImageFilter

ROOT = os.path.join(os.path.dirname(os.path.realpath(__file__)), "..", "content")
W, H = 720, 480
RAW = "https://raw.githubusercontent.com/wilsonsamiano/emberos/main/content/themes/"


def hexc(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def lerp(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def vgrad(top, bottom, w=W, h=H):
    im = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(im)
    for y in range(h):
        d.line([(0, y), (w, y)], fill=lerp(top, bottom, y / (h - 1)))
    return im


def synthwave():
    im = vgrad(hexc("#12062a"), hexc("#3a0b4a"))
    d = ImageDraw.Draw(im)
    hor = 300
    # the sun: stripes cut out of its lower half
    cx, cy, r = 360, 230, 120
    for y in range(cy - r, hor):
        t = (y - (cy - r)) / (2 * r)
        half = int(math.sqrt(max(0, r * r - (y - cy) ** 2)))
        if y > cy and (y - cy) % 18 < 2 + (y - cy) // 14:
            continue
        d.line([(cx - half, y), (cx + half, y)], fill=lerp(hexc("#ffd166"), hexc("#ff3d9a"), t))
    d.rectangle([0, hor, W, H], fill=hexc("#0d0320"))
    for i in range(-20, 21):                       # the grid
        d.line([(360 + i * 18, hor), (360 + i * 120, H)], fill=hexc("#c026d3"), width=1)
    y, step = hor, 4
    while y < H:
        d.line([(0, y), (W, y)], fill=hexc("#c026d3"), width=1)
        step *= 1.35
        y += int(step)
    glow = im.filter(ImageFilter.GaussianBlur(6))
    return Image.blend(im, glow, 0.35)


def dmg():
    shades = [hexc(c) for c in ("#0f380f", "#306230", "#8bac0f", "#9bbc0f")]
    im = Image.new("RGB", (W, H), shades[2])
    d = ImageDraw.Draw(im)
    rnd = random.Random(4)
    px = 12
    for y in range(0, H, px):                      # big soft pixel hills
        for x in range(0, W, px):
            hgt = 300 + 40 * math.sin(x / 90) + 25 * math.sin(x / 37 + 1)
            k = 3 if y < hgt - 60 else 2 if y < hgt else 1 if y < hgt + 70 else 0
            if rnd.random() < 0.04 and k > 0:
                k -= 1
            d.rectangle([x, y, x + px - 1, y + px - 1], fill=shades[k])
    return im


def midnight():
    im = vgrad(hexc("#050816"), hexc("#141b3d"))
    d = ImageDraw.Draw(im)
    rnd = random.Random(7)
    for _ in range(260):
        x, y = rnd.randrange(W), rnd.randrange(H)
        b = rnd.randrange(90, 255)
        s = rnd.choice((0, 0, 0, 1))
        d.ellipse([x - s, y - s, x + s, y + s], fill=(b, b, min(255, b + 20)))
    d.ellipse([520, 60, 620, 160], fill=hexc("#f4f1de"))
    d.ellipse([548, 52, 648, 152], fill=hexc("#0a0f28"))
    return im.filter(ImageFilter.GaussianBlur(0.6))


def sakura():
    im = vgrad(hexc("#fff1f4"), hexc("#ffd6e0"))
    d = ImageDraw.Draw(im, "RGBA")
    rnd = random.Random(11)
    for _ in range(70):
        x, y, s = rnd.randrange(W), rnd.randrange(H), rnd.randrange(6, 16)
        a = rnd.uniform(0, math.pi)
        pts = [(x + s * math.cos(a + k * math.pi / 2) * (1 if k % 2 == 0 else 0.5),
                y + s * math.sin(a + k * math.pi / 2) * (1 if k % 2 == 0 else 0.5)) for k in range(4)]
        d.polygon(pts, fill=(255, 140 + rnd.randrange(60), 170 + rnd.randrange(40), 150))
    # a branch across the top corner
    d.line([(0, 40), (180, 70), (330, 30), (470, 60)], fill=(92, 58, 66, 200), width=7, joint="curve")
    for x, y in ((120, 60), (200, 72), (290, 42), (390, 44), (450, 58)):
        d.ellipse([x - 14, y - 14, x + 14, y + 14], fill=(255, 170, 196, 220))
    return im


def arcade():
    im = Image.new("RGB", (W, H), hexc("#07070a"))
    d = ImageDraw.Draw(im)
    rnd = random.Random(3)
    cols = [hexc(c) for c in ("#ff2e4c", "#ffe14d", "#2ee6ff", "#7cff4d")]
    for _ in range(26):                            # little invaders made of squares
        x, y, c = rnd.randrange(20, W - 60), rnd.randrange(20, H - 60), rnd.choice(cols)
        pat = [rnd.getrandbits(3) for _ in range(5)]
        for r, bits in enumerate(pat):
            row = [(bits >> 2) & 1, (bits >> 1) & 1, bits & 1]
            row = row + [1] + row[::-1]
            for k, on in enumerate(row):
                if on:
                    d.rectangle([x + k * 5, y + r * 5, x + k * 5 + 4, y + r * 5 + 4], fill=c)
    for y in range(0, H, 3):                       # scanlines
        d.line([(0, y), (W, y)], fill=(0, 0, 0))
    return im.filter(ImageFilter.GaussianBlur(0.5))


def nord():
    im = vgrad(hexc("#2e3440"), hexc("#434c5e"))
    d = ImageDraw.Draw(im)
    layers = [("#4c566a", 260, 0.012, 50), ("#3b4252", 320, 0.02, 40), ("#2e3440", 380, 0.03, 30)]
    for col, base, f, amp in layers:
        pts = [(x, base - amp * math.sin(x * f) - amp * 0.6 * math.sin(x * f * 2.7 + 1)) for x in range(0, W + 8, 8)]
        d.polygon(pts + [(W, H), (0, H)], fill=hexc(col))
    d.ellipse([90, 70, 150, 130], fill=hexc("#ebcb8b"))
    return im


def dracula():
    im = vgrad(hexc("#191a21"), hexc("#282a36"))
    d = ImageDraw.Draw(im, "RGBA")
    rnd = random.Random(5)
    for _ in range(9):
        x, y, r = rnd.randrange(W), rnd.randrange(H), rnd.randrange(60, 160)
        c = hexc(rnd.choice(("#bd93f9", "#ff79c6", "#8be9fd", "#50fa7b")))
        d.ellipse([x - r, y - r, x + r, y + r], fill=c + (40,))
    return im.filter(ImageFilter.GaussianBlur(40))


def terminal():
    im = Image.new("RGB", (W, H), hexc("#020602"))
    d = ImageDraw.Draw(im)
    rnd = random.Random(9)
    for x in range(0, W, 14):                      # falling characters, as dots
        y = rnd.randrange(-H, H)
        n = rnd.randrange(8, 30)
        for k in range(n):
            g = int(40 + 180 * (k / n))
            d.rectangle([x + 4, y + k * 16, x + 8, y + k * 16 + 8], fill=(0, g, int(g * 0.35)))
    for y in range(0, H, 2):
        d.line([(0, y), (W, y)], fill=(0, 0, 0))
    return im


def paper():
    im = Image.new("RGB", (W, H), hexc("#f3ead8"))
    d = ImageDraw.Draw(im)
    rnd = random.Random(2)
    for _ in range(9000):                          # paper grain
        x, y = rnd.randrange(W), rnd.randrange(H)
        k = rnd.randrange(-14, 6)
        b = hexc("#f3ead8")
        d.point((x, y), fill=(b[0] + k, b[1] + k, b[2] + k))
    for y in range(64, H, 32):                     # ruled lines and a margin
        d.line([(0, y), (W, y)], fill=hexc("#c9d6e8"))
    d.line([(70, 0), (70, H)], fill=hexc("#e8a4a4"), width=2)
    return im


THEMES = [
    ("Synthwave", synthwave, "Neon sunset over a glowing grid", dict(
        background="#12062a", panel="#26103f", text="#fbeaff", dim="#b08cc8", accent="#ff3d9a",
        accent2="#2ee6ff", style="Glass", roundness=120, wallpaper_dim=35)),
    ("Pocket Green", dmg, "The four greens of the first Game Boy", dict(
        background="#9bbc0f", panel="#8bac0f", text="#0f380f", dim="#306230", accent="#0f380f",
        accent2="#306230", highlight_text="#9bbc0f", style="Flat", roundness=25, wallpaper_dim=55)),
    ("Midnight Sky", midnight, "Stars and a crescent moon", dict(
        background="#070b1e", panel="#141b3d", text="#eef0ff", dim="#8c93c4", accent="#8fa8ff",
        accent2="#ffd27a", style="Glass", roundness=140, wallpaper_dim=30)),
    ("Sakura", sakura, "A light theme with cherry blossom", dict(
        background="#fff1f4", panel="#ffffff", text="#3d2830", dim="#9a7f88", accent="#e5487a",
        accent2="#b85c7c", style="Gloss", roundness=160, wallpaper_dim=20)),
    ("Arcade", arcade, "Black cabinet, neon colours, scanlines", dict(
        background="#07070a", panel="#16161c", text="#f4f4f4", dim="#8a8a96", accent="#ffe14d",
        accent2="#ff2e4c", style="Flat", roundness=40, wallpaper_dim=50)),
    ("Nord", nord, "Calm arctic blues and grey hills", dict(
        background="#2e3440", panel="#3b4252", text="#eceff4", dim="#a3abbb", accent="#88c0d0",
        accent2="#ebcb8b", style="Flat", roundness=100, wallpaper_dim=25)),
    ("Vampire", dracula, "Dark purple with soft colour glows", dict(
        background="#1e1f29", panel="#2c2e3c", text="#f8f8f2", dim="#a4a6c2", accent="#bd93f9",
        accent2="#ff79c6", style="Glass", roundness=120, wallpaper_dim=20)),
    ("Terminal", terminal, "Green text on black, square corners", dict(
        background="#020602", panel="#0b160b", text="#7dff9a", dim="#3f9a52", accent="#38e05c",
        accent2="#b6ff6e", highlight_text="#020602", style="Flat", roundness=0, wallpaper_dim=45)),
    ("Notebook", paper, "Warm paper with ruled lines", dict(
        background="#f3ead8", panel="#fffaf0", text="#2b2620", dim="#857a6a", accent="#3a6ea5",
        accent2="#c0392b", style="Flat", roundness=60, wallpaper_dim=10)),
]


def main():
    cfg = ["# Ember's downloads (ember-get): Settings > Library > Get themes & games.",
           "# Ember reads the newest copy of this file from GitHub (main), so themes",
           "# and games added here reach devices without a system update. The",
           "# [theme:...] sections are made by tools/gen-content-themes.py.",
           "#",
           "# [theme:<name>]   a theme: its files, downloaded from base into ROMS/themes/<name>",
           "#   title, by, about, license, preview (a file of it), files, base; or zip (+ sha256)",
           "# [game:<console folder>:<name>]   one free game: url (+ sha256, file, size),",
           "#   title, by, about, license, preview (a picture's URL)",
           "# [source:<name>]   a library of free games; type = homebrewhub (hh.gbdev.io):",
           "#   platforms (theirs:our folder), types (typetags shown), skip (slugs left out)",
           "",
           "[ember]",
           "format = 1",
           "",
           "[source:homebrewhub]",
           "type = homebrewhub",
           "title = Homebrew Hub",
           "api = https://hh3.gbdev.io/api",
           "platforms = GB:gb GBC:gbc GBA:gba",
           "types = game",
           ""]
    for name, draw, about, keys in THEMES:
        d = os.path.join(ROOT, "themes", name)
        os.makedirs(d, exist_ok=True)
        draw().save(os.path.join(d, "wallpaper.jpg"), quality=88, optimize=True)
        lines = [f"name = {name}", "# Ember OS theme (CC0). Made by tools/gen-content-themes.py", ""]
        lines += [f"{k} = {v}" for k, v in keys.items()]
        lines += ["wallpaper = wallpaper.jpg"]
        with open(os.path.join(d, "theme.ini"), "w") as f:
            f.write("\n".join(lines) + "\n")
        size = sum(os.path.getsize(os.path.join(d, x)) for x in ("theme.ini", "wallpaper.jpg"))
        cfg += [f"[theme:{name}]", f"title = {name}", "by = Ember OS", f"about = {about}", "license = CC0",
                f"size = {size}", f"base = {RAW}{re.sub(' ', '%20', name)}/", "files = theme.ini wallpaper.jpg",
                "preview = preview.png" if os.path.isfile(os.path.join(d, "preview.png")) else "preview = wallpaper.jpg", ""]
    with open(os.path.join(ROOT, "content.cfg"), "w") as f:
        f.write("\n".join(cfg))


if __name__ == "__main__":
    main()
