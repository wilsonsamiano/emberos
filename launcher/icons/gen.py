#!/usr/bin/env python3
"""Writes the system icons as single-colour SVGs (white shape, details cut out).
The launcher tints them to the theme. Run `make icons` to regenerate the PNGs."""
import os, sys

def dpad(cx, cy, s, t=None):
    t = t or s / 3
    h = t / 2
    return (f'<path d="M{cx-h},{cy-s/2}h{t}v{s/2-h}h{s/2-h}v{t}h{-(s/2-h)}v{s/2-h}h{-t}'
            f'v{-(s/2-h)}h{-(s/2-h)}v{-t}h{s/2-h}z"/>')

def circ(cx, cy, r): return f'<circle cx="{cx}" cy="{cy}" r="{r}"/>'
def rect(x, y, w, h, r=0, extra=""): return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" {extra}/>'
def pill(cx, cy, w, h, rot=0):
    return f'<rect x="{cx-w/2}" y="{cy-h/2}" width="{w}" height="{h}" rx="{h/2}" transform="rotate({rot} {cx} {cy})"/>'

def icon(body, holes):
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100" width="100" height="100">'
            '<defs><mask id="m"><g fill="#fff">' + body + '</g><g fill="#000">' + holes + '</g></mask></defs>'
            '<rect width="100" height="100" fill="#fff" mask="url(#m)"/></svg>\n')

I = {}
# Game Boy: tall body, big rounded bottom-right corner
I["gb"] = icon(
    '<path d="M24,4h52a6,6 0 0 1 6,6v62a24,24 0 0 1-24,24h-34a6,6 0 0 1-6-6v-80a6,6 0 0 1 6-6z"/>',
    rect(27, 11, 46, 38, 3) + dpad(35, 66, 15) + circ(62, 70, 4.6) + circ(72, 63, 4.6)
    + pill(43, 85, 9, 3.4, -25) + pill(54, 85, 9, 3.4, -25))
# Game Boy Color: narrower, evenly rounded, screen with lens dot
I["gbc"] = icon(
    rect(22, 4, 56, 92, 12) ,
    rect(28, 11, 44, 38, 6) + circ(31, 18, 1.5) + rect(34, 16, 32, 28, 1) + dpad(36, 66, 15)
    + circ(62, 69, 4.6) + circ(71, 61, 4.6) + pill(50, 86, 9, 3.4))
I["gbc"] = I["gbc"].replace(rect(34, 16, 32, 28, 1), '')
# Game Boy Advance: wide, rounded wings
I["gba"] = icon(
    '<path d="M18,26h64c10,0 16,10 16,24s-6,26-18,26c-8,0-10-4-16-4h-28c-6,0-8,4-16,4c-12,0-18-12-18-26s6-24 16-24z"/>',
    rect(31, 32, 38, 28, 2) + dpad(17, 45, 14) + circ(83, 42, 4.2) + circ(91, 49, 4.2)
    + circ(28, 66, 1.6) + circ(72, 66, 1.6))
# NES: square controller, d-pad, two buttons, select/start
I["nes"] = icon(
    rect(4, 28, 92, 44, 4),
    dpad(21, 50, 22) + pill(44, 58, 9, 3.6) + pill(56, 58, 9, 3.6)
    + rect(40, 37, 20, 6, 1.5) + circ(72, 55, 5.4) + circ(85, 55, 5.4))
# SNES: dog-bone controller, diamond of four buttons
I["snes"] = icon(
    '<path d="M28,26h44a22,22 0 0 1 0,48c-8,0-12-6-22-6s-14,6-22,6a22,22 0 0 1 0-48z"/>',
    dpad(26, 50, 22) + pill(45, 50, 8, 3.4, -30) + pill(55, 50, 8, 3.4, -30)
    + circ(74, 40, 4.6) + circ(84, 50, 4.6) + circ(64, 50, 4.6) + circ(74, 60, 4.6))
# Mega Drive: kidney controller, three buttons in a slanted row
I["md"] = icon(
    '<path d="M26,24h48c14,0 24,10 24,24c0,14-8,26-22,26c-10,0-14-8-26-8s-16,8-26,8c-14,0-22-12-22-26c0-14 10-24 24-24z"/>',
    '<circle cx="24" cy="48" r="13"/>' + pill(50, 38, 10, 3.6)
    + circ(64, 54, 5.2) + circ(76, 49, 5.2) + circ(88, 44, 5.2))
I["md"] = I["md"].replace('<circle cx="24" cy="48" r="13"/>', circ(24, 48, 13) + '</g><g fill="#fff">' + dpad(24, 48, 18, 5.4) + '</g><g fill="#000">' + circ(24, 48, 2))
# Master System: boxy controller, square d-pad plate, buttons 1 and 2
I["sms"] = icon(
    rect(6, 30, 88, 40, 8),
    rect(13, 37, 26, 26, 4) + rect(56, 43, 13, 13, 3) + rect(75, 43, 13, 13, 3))
I["sms"] = I["sms"].replace(rect(13, 37, 26, 26, 4), rect(13, 37, 26, 26, 4) + '</g><g fill="#fff">' + dpad(26, 50, 20) + '</g><g fill="#000">')
# Game Gear: wide oval handheld, big screen
I["gg"] = icon(
    rect(2, 24, 96, 52, 26),
    rect(32, 30, 36, 40, 4) + circ(17, 50, 9) + circ(80, 54, 4.8) + circ(90, 46, 4.8) + pill(84, 33, 6, 3))
I["gg"] = I["gg"].replace(circ(17, 50, 9), circ(17, 50, 9) + '</g><g fill="#fff">' + dpad(17, 50, 14, 4.6) + '</g><g fill="#000">')
# PlayStation: controller with grips
I["psx"] = icon(
    '<path d="M24,26h52c12,0 18,8 20,20l2,24c1,10-5,16-12,16c-8,0-10-8-14-14h-44c-4,6-6,14-14,14c-7,0-13-6-12-16l2-24c2-12 8-20 20-20z"/>',
    dpad(23, 44, 20) + pill(43, 46, 7, 3) + pill(57, 46, 7, 3)
    + circ(77, 35, 4.4) + circ(87, 44, 4.4) + circ(67, 44, 4.4) + circ(77, 53, 4.4))
# Recent: clock
I["recent"] = icon(circ(50, 50, 44), circ(50, 50, 36) + '</g><g fill="#fff">'
    + rect(46.5, 22, 7, 32, 3.5) + rect(46.5, 46.5, 24, 7, 3.5) + '</g><g fill="#000">')
# Settings: gear
teeth = ''.join(rect(43, 2, 14, 20, 3, f'transform="rotate({a} 50 50)"') for a in range(0, 360, 45))
I["settings"] = icon(circ(50, 50, 34) + teeth, circ(50, 50, 14))

import math
# Favorites: star
pts = []
for k in range(10):
    r = 46 if k % 2 == 0 else 19
    a = math.radians(-90 + k * 36)
    pts.append(f"{50 + r * math.cos(a):.1f},{53 + r * math.sin(a):.1f}")
I["favorites"] = icon('<polygon stroke="#fff" stroke-width="6" stroke-linejoin="round" points="' + " ".join(pts) + '"/>', "")

def person(cx, top, s):
    """head + rounded shoulders, s = scale"""
    w, r = 17 * s, 13 * s
    y0, y1 = top + 30 * s, top + 56 * s
    return (circ(cx, top + 12 * s, 11 * s)
            + f'<path d="M{cx - w},{y1}V{y0 + r}a{r},{r} 0 0 1 {r},{-r}h{2 * (w - r)}a{r},{r} 0 0 1 {r},{r}V{y1}z"/>')
# 2 Players: two people
I["players2"] = icon(person(27, 14, 1.25) + person(73, 14, 1.25), "")
# 3-4 Players: four people, two rows
I["players4"] = icon(person(28, 2, .82) + person(72, 2, .82) + person(28, 52, .82) + person(72, 52, .82), "")

# Ports: arcade joystick (PC-style games, decomp ports)
I["ports"] = icon(circ(42, 22, 16) + rect(38, 30, 8, 40, 3) + rect(8, 64, 84, 30, 10),
                  circ(74, 79, 6) + rect(18, 77, 24, 4, 2))

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
for k, v in I.items():
    with open(os.path.join(out, k + ".svg"), "w") as f:
        f.write(v)
