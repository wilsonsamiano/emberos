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
# Clock: an alarm clock with two bells and feet (Recent is a plain clock face)
I["clock"] = icon(circ(50, 56, 36)
    + '<path d="M8,28a17,17 0 0 1 26-18z"/><path d="M92,28a17,17 0 0 0-26-18z"/>'
    + pill(26, 90, 16, 7, 40) + pill(74, 90, 16, 7, -40),
    circ(50, 56, 29) + '</g><g fill="#fff">'
    + rect(46.5, 33, 7, 27, 3.5) + rect(46.5, 52.5, 20, 7, 3.5, 'transform="rotate(30 50 56)"') + circ(50, 56, 5) + '</g><g fill="#000">')
# Calendar: a page with rings on top and a grid of days
I["calendar"] = icon(rect(8, 14, 84, 78, 12) + rect(26, 4, 9, 20, 4.5) + rect(65, 4, 9, 20, 4.5),
    rect(16, 38, 68, 46, 4) + '</g><g fill="#fff">' + rect(22, 44, 10, 8, 2)+rect(38, 44, 10, 8, 2)+rect(54, 44, 10, 8, 2)+rect(70, 44, 10, 8, 2)+rect(22, 57, 10, 8, 2)+rect(38, 57, 10, 8, 2)+rect(54, 57, 10, 8, 2)+rect(70, 57, 10, 8, 2)+rect(22, 70, 10, 8, 2)+rect(38, 70, 10, 8, 2)+rect(54, 70, 10, 8, 2)+rect(70, 70, 10, 8, 2) + '</g><g fill="#000">' + rect(24, 6, 13, 16, 6) + rect(63, 6, 13, 16, 6))
# Photos: a picture with mountains and a sun
I["photos"] = icon(rect(6, 16, 88, 68, 12),
    rect(14, 24, 72, 52, 6) + '</g><g fill="#fff">' + '<path d="M14,76l22-28l14,16l10-10l26,22z"/>' + circ(68, 38, 7) + '</g><g fill="#000">')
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
I["pcports"] = I["ports"]      # PC Ports on a computer (ports.h)

# ---- the other systems: a few shapes shared by similar machines ----
def cart(label_holes=""):        # cartridge with a label and grip lines
    return icon('<path d="M20,8h60a6,6 0 0 1 6,6v76h-72v-76a6,6 0 0 1 6-6z"/>',
                rect(28, 20, 44, 34, 4) + rect(26, 66, 48, 4, 2) + rect(26, 76, 48, 4, 2) + label_holes)
def disc():                      # CD
    return icon(circ(50, 50, 44), circ(50, 50, 9) + '<path d="M50,14a36,36 0 0 1 36,36h-6a30,30 0 0 0-30-30z"/>')
def wide_handheld(stick=False):  # landscape handheld, screen in the middle
    left = circ(17, 50, 8) if stick else dpad(17, 50, 16)
    return icon(rect(2, 26, 96, 48, 16), rect(31, 32, 38, 36, 3) + left + circ(82, 45, 4.5) + circ(90, 55, 4.5))
def cabinet():                   # arcade cabinet
    return icon('<path d="M26,4h48l-4,14v26l10,14v38h-60v-38l10-14v-26z"/>',
                rect(33, 20, 34, 24, 3) + rect(30, 62, 40, 6, 3) + circ(40, 78, 4) + circ(60, 78, 4))
I["n64"] = icon('<path d="M10,30h80c6,0 9,6 8,12l-6,22c-2,7-10,8-14,2l-8-12h-6l-4,30c-1,6-14,6-15,0l-4-30h-6l-8 12c-4,6-12,5-14-2l-6-22c-1-6 2-12 8-12z"/>',
                dpad(22, 44, 14) + circ(50, 46, 5) + circ(74, 40, 3.6) + circ(82, 46, 3.6) + circ(74, 52, 3.6) + circ(66, 46, 3.6))
I["nds"] = icon(rect(18, 2, 64, 46, 8) + rect(18, 52, 64, 46, 8),
                rect(26, 8, 48, 34, 2) + rect(30, 58, 40, 30, 2) + rect(18, 47, 64, 6))
I["psp"] = icon(rect(2, 28, 96, 44, 22), rect(26, 34, 48, 32, 2) + dpad(14, 46, 12) + circ(86, 42, 3.4) + circ(86, 54, 3.4) + circ(80, 48, 3.4) + circ(92, 48, 3.4) + circ(16, 62, 3.5))
I["dreamcast"] = icon(circ(50, 50, 44), '<path d="M50,16a34,34 0 1 1-30,18a26,26 0 1 0 30-8a18,18 0 1 1-16,10a10,10 0 1 0 16-4z"/>')
I["naomi"] = cabinet()
I["fbneo"] = cabinet()
I["mame"] = cabinet()
I["neogeo"] = cabinet()
I["segacd"] = disc()
I["pcenginecd"] = disc()
I["pcengine"] = icon(rect(6, 26, 88, 52, 8), rect(14, 34, 42, 8, 2) + rect(14, 48, 42, 4, 2) + rect(14, 58, 42, 4, 2) + circ(76, 52, 10))
I["sg1000"] = cart()
I["sega32x"] = cart()
I["atari2600"] = cart()
I["atari7800"] = cart()
I["msx"] = icon(rect(2, 30, 96, 42, 6), ''.join(rect(8 + i * 9, 38, 7, 7, 1.5) for i in range(10)) + ''.join(rect(12 + i * 9, 49, 7, 7, 1.5) for i in range(9)) + rect(24, 60, 52, 7, 2))
I["virtualboy"] = icon('<path d="M8,28h84c4,0 6,3 6,7v18c0,5-3,8-8,8h-24l-6-8h-20l-6,8h-24c-5,0-8-3-8-8v-18c0-4 2-7 6-7z"/>' + rect(44, 60, 12, 34, 3),
                       circ(28, 44, 10) + circ(72, 44, 10))
I["ngp"] = wide_handheld(stick=True)
I["ngpc"] = wide_handheld(stick=True)
I["wswan"] = wide_handheld()
I["wswanc"] = wide_handheld()
I["lynx"] = wide_handheld()
# more consoles and computers (Dec 2026)
I["supergrafx"] = I["pcengine"]
I["neogeocd"] = disc()
I["3do"] = disc()
I["pokemini"] = icon(rect(16, 8, 68, 84, 20), rect(28, 20, 44, 32, 3) + circ(36, 70, 7) + circ(64, 70, 7))
I["gameandwatch"] = icon(rect(2, 22, 96, 56, 8), rect(28, 30, 44, 34, 2) + dpad(15, 50, 14) + circ(86, 56, 6))
I["supervision"] = wide_handheld()
I["colecovision"] = cart()
I["intellivision"] = cart()
I["odyssey2"] = cart()
I["channelf"] = cart()
I["atari5200"] = cart()
I["vectrex"] = icon(rect(18, 2, 64, 96, 8), rect(26, 10, 48, 62, 3) + rect(30, 80, 40, 8, 3))
def computer():                  # a home computer: keyboard in a case
    return icon(rect(2, 30, 96, 42, 6), ''.join(rect(8 + i * 9, 38, 7, 7, 1.5) for i in range(10)) + ''.join(rect(12 + i * 9, 49, 7, 7, 1.5) for i in range(9)) + rect(24, 60, 52, 7, 2))
for k in ("c64", "amiga", "amstradcpc", "zxspectrum", "atari800"): I[k] = computer()
def pc():                        # a monitor on a stand
    return icon(rect(6, 8, 88, 62, 6) + rect(40, 70, 20, 14) + rect(24, 84, 52, 10, 4), rect(14, 16, 72, 46, 2))
for k in ("dos", "x68000"): I[k] = pc()
I["pico8"] = icon(rect(6, 6, 88, 88, 14), rect(18, 18, 64, 64, 4) + '</g><g fill="#fff">' + rect(30, 34, 10, 10) + rect(60, 34, 10, 10) + rect(30, 58, 40, 8) + '</g><g fill="#000">')
def crosshair():                 # first-person shooters: a crosshair
    return icon(circ(50, 50, 44), circ(50, 50, 34) + '</g><g fill="#fff">' + rect(46, 14, 8, 26, 3) + rect(46, 60, 8, 26, 3) + rect(14, 46, 26, 8, 3) + rect(60, 46, 26, 8, 3) + '</g><g fill="#000">')
for k in ("doom", "quake", "wolf3d"): I[k] = crosshair()
# newer consoles (the desktop app)
def box(holes, w=84, h=56, r=8):  # a console seen from the front
    return icon(rect(50 - w / 2, 50 - h / 2, w, h, r), holes)
def tower(holes, w=40):           # standing console
    return icon(rect(50 - w / 2, 4, w, 92, 6), holes)
I["gc"] = icon(rect(12, 14, 76, 76, 8) + rect(32, 4, 36, 14, 5), circ(50, 42, 20) + rect(20, 70, 14, 12, 3) + rect(43, 70, 14, 12, 3) + rect(66, 70, 14, 12, 3)
               + '</g><g fill="#fff">' + circ(50, 42, 6) + '</g><g fill="#000">')
I["wii"] = icon(rect(36, 2, 28, 96, 8), dpad(50, 18, 15) + circ(50, 38, 5) + circ(50, 53, 2.4) + circ(50, 66, 3.4) + circ(50, 78, 3.4))
I["ps2"] = tower(rect(38, 14, 4, 60, 2) + rect(47, 14, 4, 60, 2) + rect(37, 82, 26, 5, 2), 44)
I["xbox"] = box(rect(16, 30, 68, 6, 3) + circ(50, 52, 8) + rect(18, 68, 12, 8, 2) + rect(34, 68, 12, 8, 2) + rect(54, 68, 12, 8, 2) + rect(70, 68, 12, 8, 2), 88, 64)
I["n3ds"] = icon(rect(14, 2, 72, 46, 8) + rect(14, 52, 72, 46, 8), rect(22, 9, 56, 32, 2) + rect(34, 59, 32, 26, 2) + circ(24, 66, 5)
                 + dpad(24, 82, 11) + circ(76, 64, 3) + circ(76, 76, 3) + circ(71, 70, 2.4) + circ(81, 70, 2.4) + rect(14, 47, 72, 6))
I["wiiu"] = icon(rect(2, 22, 96, 56, 14), rect(24, 30, 52, 34, 2) + circ(13, 36, 5) + dpad(13, 56, 13) + circ(87, 36, 5) + circ(87, 52, 2.8) + circ(87, 62, 2.8)
                 + circ(82, 57, 2.4) + circ(92, 57, 2.4) + circ(50, 71, 3))
I["xbox360"] = icon('<path d="M30,4h40c-8,30-8,62,0,92h-40c8-30 8-62 0-92z"/>', circ(50, 78, 7) + rect(47, 16, 6, 44, 3))
I["psvita"] = icon(rect(2, 28, 96, 44, 22), rect(28, 34, 44, 32, 2) + dpad(15, 42, 12) + circ(17, 58, 4.6) + circ(83, 58, 4.6) + circ(85, 36, 2.6) + circ(85, 48, 2.6) + circ(79, 42, 2.6) + circ(91, 42, 2.6))
I["ps3"] = icon('<path d="M8,40c24-14 60-14 84,0v28a6,6 0 0 1-6,6h-72a6,6 0 0 1-6-6z"/>', rect(18, 48, 50, 4, 2) + circ(80, 50, 3.4) + rect(8, 60, 84, 3))
I["ps4"] = icon('<path d="M14,30h80l-8,18h-80zM6,52h80l8,18h-80z"/>', rect(56, 36, 22, 4, 2))
# Steam: iconic logo
I["steam"] = icon(
    '<path d="M50,8 A42,42 0 1,0 92,50 A42,42 0 0,0 50,8 Z"/>',
    '<circle cx="68" cy="32" r="14"/><circle cx="35" cy="65" r="12"/><path d="M35,65 L68,32" stroke="#000" stroke-width="12" stroke-linecap="round"/>'
    + '</g><g fill="#fff">' + '<circle cx="68" cy="32" r="6.5"/><circle cx="35" cy="65" r="5"/>' + '</g><g fill="#000">')
# Heroic (GOG, Epic, Amazon games): a shield. GOG installers: a boxed game with its disc
I["heroic"] = icon('<path d="M50,4l40,14v28c0,26-17,42-40,50c-23-8-40-24-40-50v-28z"/>',
                   '<path d="M50,22l7,15l16,2l-12,11l3,16l-14-8l-14,8l3-16l-12-11l16-2z"/>')
I["gog"] = icon(rect(14, 6, 60, 88, 6) + circ(70, 50, 26), rect(20, 12, 40, 76, 3) + '</g><g fill="#fff">' + circ(70, 50, 20)
                + '</g><g fill="#000">' + circ(70, 50, 6))
I["music"] = icon('<path d="M38,14l50-10v60a12,12 0 1 1-8-11v-33l-34,7v47a12,12 0 1 1-8-11z"/>', "")
# Videos: a screen with a play button
I["videos"] = icon(rect(4, 16, 92, 68, 12), '<path d="M40,34v32l28-16z"/>')

# Discover: compass
I["discover"] = icon(circ(50, 50, 46), circ(50, 50, 38) + '</g><g fill="#fff">'
    + '<path d="M66,34l-10,24l-24,10l10-24z"/>' + '</g><g fill="#000">' + circ(50, 50, 4.5))

# Search: magnifying glass
I["search"] = icon(circ(42, 42, 32) + rect(58, 66, 34, 14, 7, 'transform="rotate(45 62 70)"'), circ(42, 42, 22))

# Genres: four different shapes in a grid (kinds of games)
I["genres"] = icon(rect(6, 6, 40, 40, 9) + circ(74, 26, 21) + '<path d="M26,54l22,40h-44z"/>'
    + '<path d="M74,52l22,22l-22,22l-22-22z"/>', "")

# Collections (your own lists): a stack of game cases, the front one with a bookmark
I["collection"] = icon(rect(30, 4, 58, 70, 7) + rect(20, 14, 58, 70, 7) + rect(10, 24, 60, 72, 8),
    rect(36, 10, 46, 58, 3) + rect(26, 20, 46, 58, 3) + '</g><g fill="#fff">' + rect(10, 24, 60, 72, 8) + '</g><g fill="#000">'
    + '<path d="M44,24h16v30l-8-7l-8,7z"/>')
# Most played: a podium, the tallest step with a star
I["mostplayed"] = icon(rect(4, 58, 30, 38, 4) + rect(35, 38, 30, 58, 4) + rect(66, 70, 30, 26, 4)
    + '<path d="M50,4l5.3,10.7l11.8,1.7l-8.5,8.3l2,11.7l-10.6-5.6l-10.6,5.6l2-11.7l-8.5-8.3l11.8-1.7z"/>', "")

# Today's game: a flame (a streak of days), with a play triangle cut out
I["daily"] = icon('<path d="M50,4c4,14 20,24 26,40c8,20 0,48-26,52c-26-4-34-32-26-52c4-10 10-14 12-24c6,6 8,14 6,22c8-10 10-24 8-38z"/>',
    '<path d="M42,52l20,13l-20,13z"/>')

# Shelves: a bookcase, two shelves of game boxes standing on them
I["shelves"] = icon(rect(6, 4, 88, 92, 8),
    rect(14, 12, 72, 34, 3) + rect(14, 54, 72, 34, 3) + '</g><g fill="#fff">'
    + rect(18, 20, 14, 26, 2) + rect(35, 16, 14, 30, 2) + rect(52, 22, 12, 24, 2) + '<path d="M68,46l7-26l9,2.5l-7,26z"/>'
    + rect(18, 60, 18, 28, 2) + rect(39, 58, 13, 30, 2) + rect(55, 62, 15, 26, 2) + '</g><g fill="#000">')

out = sys.argv[1]
os.makedirs(out, exist_ok=True)
for k, v in I.items():
    with open(os.path.join(out, k + ".svg"), "w") as f:
        f.write(v)
