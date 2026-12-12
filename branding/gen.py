#!/usr/bin/env python3
"""Ember OS logo: writes the SVGs in this folder and PNGs in png/ (needs
rsvg-convert). The lettering is drawn here as strokes, so the logo needs no
font and looks the same everywhere. Run: python3 gen.py"""
import os, subprocess

HERE = os.path.dirname(os.path.abspath(__file__))
# the launcher's "Ember" theme
CHARCOAL, PANEL = "#121014", "#1e1b22"
ORANGE, GOLD, RED = "#ff7a30", "#ffba49", "#e8462a"
CREAM, INK = "#f0eae4", "#1e1b22"

# ---- the mark: a flame with a gold heart and a white-hot core (100 x 120) ----
def flame(dx=0, dy=0, s=1.0, uid="f"):
    def t(x, y):
        return f"{dx + x * s:.2f} {dy + y * s:.2f}"
    outer = (f"M{t(50,4)} C{t(59,27)} {t(86,42)} {t(86,76)} C{t(86,100)} {t(70,116)} {t(50,116)} "
             f"C{t(30,116)} {t(14,100)} {t(14,77)} C{t(14,61)} {t(22,50)} {t(31,41)} "
             f"C{t(31,54)} {t(36,62)} {t(44,65)} C{t(39,45)} {t(43,23)} {t(50,4)} Z")
    inner = (f"M{t(53,50)} C{t(57,63)} {t(70,70)} {t(70,89)} C{t(70,101)} {t(61,109)} {t(50,109)} "
             f"C{t(39,109)} {t(30,101)} {t(30,91)} C{t(30,84)} {t(34,79)} {t(38,76)} "
             f"C{t(38,83)} {t(41,87)} {t(46,88)} C{t(44,76)} {t(47,62)} {t(53,50)} Z")
    return f"""<defs>
  <linearGradient id="{uid}o" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="{GOLD}"/><stop offset=".45" stop-color="{ORANGE}"/><stop offset="1" stop-color="{RED}"/></linearGradient>
  <linearGradient id="{uid}i" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="#ffe08a"/><stop offset="1" stop-color="{GOLD}"/></linearGradient>
</defs>
<path d="{outer}" fill="url(#{uid}o)"/>
<path d="{inner}" fill="url(#{uid}i)"/>
<ellipse cx="{dx + 50 * s:.2f}" cy="{dy + 97 * s:.2f}" rx="{7 * s:.2f}" ry="{8.5 * s:.2f}" fill="#fff4dc"/>"""

# ---- the lettering: geometric strokes; cap height 50 (y 45..95 on stroke centres) ----
SW = 10          # stroke width
GAP = 13         # space between letters (outer edges)
WORD = 34        # space between "Ember" and "OS"

def letters(with_os=True):
    """[(path, width, colour_key)] with x from 0 for each letter"""
    E = ("M30 45 H5 V95 H30 M5 70 H26", 30 + SW / 2)
    m = ("M5 95 V65 A11 11 0 0 1 27 65 V95 M27 65 A11 11 0 0 1 49 65 V95", 49 + SW / 2)
    b = ("M5 38 V95 M5 74 A21 21 0 1 1 47 74 A21 21 0 1 1 5 74", 47 + SW / 2)
    e = ("M5 74 H47 A21 21 0 1 0 41.5 89", 47 + SW / 2)
    r = ("M5 95 V67 A14 14 0 0 1 19 53 H27", 27 + SW / 2)
    O = ("M5 70 A25 25 0 1 1 55 70 A25 25 0 1 1 5 70", 55 + SW / 2)
    S = ("M33 51.25 A15 12.5 0 1 0 20 70 A15 12.5 0 1 1 7 88.75", 35 + SW / 2)
    word = [(E, "w"), (m, "w"), (b, "w"), (e, "w"), (r, "w")]
    return word + [(None, None), (O, "a"), (S, "a")] if with_os else word

def wordmark(x0, y0, scale, word_col, os_col, with_os=True):
    out, x = [], 0.0
    for item, key in letters(with_os):
        if item is None:
            x += WORD - GAP
            continue
        d, w = item
        col = word_col if key == "w" else os_col
        out.append(f'<path d="{d}" transform="translate({x0 + x * scale:.2f} {y0:.2f}) scale({scale})" '
                   f'fill="none" stroke="{col}" stroke-width="{SW}" stroke-linecap="round" stroke-linejoin="round"/>')
        x += w + GAP - SW / 2 + SW / 2
    return "\n".join(out), x - GAP

def svg(w, h, body, bg=None):
    rect = f'<rect width="{w}" height="{h}" fill="{bg}"/>' if bg else ""
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}">{rect}\n{body}\n</svg>\n'

def write(name, text):
    with open(os.path.join(HERE, name), "w") as f:
        f.write(text)

def main():
    # mark alone
    write("ember-os-mark.svg", svg(100, 120, flame()))
    # app icon: the mark on a rounded charcoal square
    write("ember-os-icon.svg", svg(512, 512, f'<rect width="512" height="512" rx="112" fill="{PANEL}"/>\n' + flame(106, 58, 3.0, "ic")))
    # horizontal logo: mark + lettering, for dark and light backgrounds
    _, ww = wordmark(0, 0, 1, "", "")
    for kind, word, osc, bg in (("dark", CREAM, ORANGE, None), ("light", INK, "#e0611c", None)):
        lw, _ = wordmark(118, 0, 1, word, osc)
        write(f"ember-os-logo-{kind}.svg", svg(int(118 + ww + 8), 120, flame(0, 0, 1, kind) + "\n" + lw, bg))
    # stacked logo (mark over lettering), on charcoal: social avatar / splash
    k = 0.9
    lw, _ = wordmark((600 - ww * k) / 2, 330, k, CREAM, ORANGE)
    write("ember-os-stacked.svg", svg(600, 600, f'<rect width="600" height="600" fill="{CHARCOAL}"/>\n' + flame(195, 60, 2.1, "st") + "\n" + lw))

    # banners: the horizontal lockup centred (X header 1500x500; YouTube 2560x1440,
    # inside its 1546x423 safe area so it shows on phones and TVs alike)
    def banner(name, W, H, k, uid):
        lockw = (118 + ww) * k
        x0, y0 = (W - lockw) / 2, (H - 120 * k) / 2
        lw, _ = wordmark(x0 + 118 * k, y0, k, CREAM, ORANGE)
        gx = (x0 + 50 * k) / W
        write(name, svg(W, H, f'<rect width="{W}" height="{H}" fill="{CHARCOAL}"/>\n'
              f'<radialGradient id="glow" cx="{gx:.3f}" cy=".55" r=".45"><stop offset="0" stop-color="{ORANGE}" stop-opacity=".22"/><stop offset="1" stop-color="{ORANGE}" stop-opacity="0"/></radialGradient>'
              f'<rect width="{W}" height="{H}" fill="url(#glow)"/>\n' + flame(x0, y0, k, uid) + "\n" + lw))
    banner("ember-os-banner-x.svg", 1500, 500, 1.6, "bx")
    banner("ember-os-banner-youtube.svg", 2560, 1440, 2.4, "by")

    # lettering alone (the launcher's start-up animation draws the mark itself)
    lw, _ = wordmark(0, 0, 1, CREAM, ORANGE)
    write("ember-os-wordmark-dark.svg", svg(int(ww + 2), 120, lw))

    # the desktop app's pictures in Steam's library, when it is added as a
    # non-Steam game (tools/ember-steam-shortcut): the app is "Ember"
    _, aw = wordmark(0, 0, 1, "", "", False)
    def lockup(W, H, k, uid, cx=None, cy=None):
        lockw = (118 + aw) * k
        x0 = (W - lockw) / 2 if cx is None else cx - lockw / 2
        y0 = (H - 120 * k) / 2 if cy is None else cy - 60 * k
        lw, _ = wordmark(x0 + 118 * k, y0, k, CREAM, ORANGE, False)
        return flame(x0, y0, k, uid) + "\n" + lw, x0
    def glow(W, H, gx, gy, r, a=".22"):
        return (f'<rect width="{W}" height="{H}" fill="{CHARCOAL}"/>\n<radialGradient id="g{W}" cx="{gx}" cy="{gy}" r="{r}">'
                f'<stop offset="0" stop-color="{ORANGE}" stop-opacity="{a}"/><stop offset="1" stop-color="{ORANGE}" stop-opacity="0"/></radialGradient>'
                f'<rect width="{W}" height="{H}" fill="url(#g{W})"/>\n')
    lw, _ = wordmark((600 - aw * 1.3) / 2, 600, 1.3, CREAM, ORANGE, False)
    write("steam-portrait.svg", svg(600, 900, glow(600, 900, ".5", ".38", ".6", ".28") + flame(150, 120, 3.0, "sp") + "\n" + lw))
    body, _ = lockup(920, 430, 1.55, "sw")
    write("steam-wide.svg", svg(920, 430, glow(920, 430, ".32", ".55", ".5") + body))
    write("steam-hero.svg", svg(1920, 620, glow(1920, 620, ".78", ".6", ".55", ".3") +
                                f'<g opacity=".55">{flame(1290, -40, 5.6, "sh")}</g>'))
    body, _ = lockup(1280, 400, 2.6, "sl")
    write("steam-logo.svg", svg(1280, 400, body))
    steam = os.path.join(HERE, "..", "launcher", "steam")
    os.makedirs(steam, exist_ok=True)
    for src, w, dst in (("steam-portrait.svg", 600, "portrait.png"), ("steam-wide.svg", 920, "wide.png"),
                        ("steam-hero.svg", 1920, "hero.png"), ("steam-logo.svg", 1280, "logo.png"), ("ember-os-icon.svg", 256, "icon.png")):
        subprocess.run(["rsvg-convert", "-w", str(w), os.path.join(HERE, src), "-o", os.path.join(steam, dst)], check=True)

    png = os.path.join(HERE, "png")
    os.makedirs(png, exist_ok=True)
    jobs = [("ember-os-mark.svg", 512, "ember-os-mark-512.png"), ("ember-os-icon.svg", 512, "ember-os-icon-512.png"),
            ("ember-os-icon.svg", 1024, "ember-os-icon-1024.png"), ("ember-os-logo-dark.svg", 1600, "ember-os-logo-dark.png"),
            ("ember-os-logo-light.svg", 1600, "ember-os-logo-light.png"), ("ember-os-stacked.svg", 1200, "ember-os-stacked.png"),
            ("ember-os-banner-x.svg", 1500, "ember-os-banner-x.png"), ("ember-os-banner-youtube.svg", 2560, "ember-os-banner-youtube.png")]
    for src, w, dst in jobs:
        subprocess.run(["rsvg-convert", "-w", str(w), os.path.join(HERE, src), "-o", os.path.join(png, dst)], check=True)
    # for the launcher (boot logo and start-up animation)
    icons = os.path.join(HERE, "..", "launcher", "icons", "png")
    subprocess.run(["rsvg-convert", "-h", "240", os.path.join(HERE, "ember-os-mark.svg"), "-o", os.path.join(icons, "brand-mark.png")], check=True)
    subprocess.run(["rsvg-convert", "-w", "640", os.path.join(HERE, "ember-os-wordmark-dark.svg"), "-o", os.path.join(icons, "brand-wordmark.png")], check=True)
    print("logo files written")

if __name__ == "__main__":
    main()
