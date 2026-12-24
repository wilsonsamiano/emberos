#!/usr/bin/env python3
"""video-chapters.py [-n] VIDEO... - finds the parts of TV episodes and writes them
to "<video>.chapters.txt" beside each one, for Ember's Videos (media.h). The
videos themselves are only read.

A part ends where the picture is black while the sound is silent too (a dark
scene in space still has sound). A stretch of about 1 to 2 minutes near the
start is the opening titles; a last short stretch is the end credits.

-n: print only, write nothing. A chapters file that is already there is kept.
Needs ffmpeg and ffprobe.

SPDX-License-Identifier: GPL-2.0-or-later
"""
import os, re, subprocess, sys

STEP = 0.1                                  # the loudness is read this often (s)
QUIET = -50                                 # dB: nothing but the sound's own noise
RMS = ("aformat=channel_layouts=mono,aresample=48000,asetnsamples=4800,astats=metadata=1:reset=1,"
       "ametadata=print:key=lavfi.astats.Overall.RMS_level:file=-")
BLACK = "blackdetect=d=0.2:pix_th=0.10:pic_th=0.97"


def run(*args):
    return subprocess.run(args, capture_output=True, text=True, check=True, stdin=subprocess.DEVNULL)


def quiet_spots(path):
    """[(start, end)] of 0.2 s of silence or more; the sound alone is quick to read"""
    out = run("ffmpeg", "-v", "error", "-i", path, "-vn", "-af", RMS, "-f", "null", "-").stdout
    level = [-120.0 if v == "-inf" else float(v) for v in re.findall(r"RMS_level=(\S+)", out)]
    spots, start = [], None
    for i, v in enumerate(level + [0.0]):
        if v < QUIET:
            start = i if start is None else start
        elif start is not None:
            if i - start >= 2:
                spots.append((start * STEP, i * STEP))
            start = None
    return spots


def black_spots(path, spots):
    """0.8 s of black or more, [(start, end)]; only the bits around the silences are decoded"""
    bits = []
    for a, b in spots:
        if bits and a - 4 < bits[-1][1] + 6:
            bits[-1][1] = b + 4
        else:
            bits.append([max(0.0, a - 4), b + 4])
    out = []
    for a, b in bits:
        err = run("ffmpeg", "-hide_banner", "-nostats", "-ss", f"{a:.2f}", "-t", f"{b - a:.2f}", "-i", path,
                  "-an", "-vf", BLACK, "-f", "null", "-").stderr
        out += [(a + float(s), a + float(e)) for s, e in re.findall(r"black_start:([\d.]+) black_end:([\d.]+)", err)
                if float(e) - float(s) >= 0.8]
    return out


def breaks(path):
    """(length, [where each new part starts])"""
    dur = float(run("ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", path).stdout)
    spots = [(a, b) for a, b in quiet_spots(path) if 10 <= b <= dur - 10]
    black, out = black_spots(path, spots), []
    for a, b in spots:
        if (not out or b - out[-1] >= 20) and any(s < b + 0.5 and e > a - 0.5 for s, e in black):
            out.append(b)
    return dur, out


def name(dur, at):
    """[(time, name)]"""
    marks, out, part, titles = [0.0] + at, [], 0, False
    for i, t in enumerate(marks):
        end = marks[i + 1] if i + 1 < len(marks) else dur
        if not titles and i <= 1 and 60 <= end - t <= 135 and end < dur:
            titles = True
            part = 0
            if i:
                out[0] = (0.0, "Before the titles")
            out.append((t, "Opening titles"))
        elif i and i + 1 == len(marks) and dur - t < 180:
            out.append((t, "End credits"))
        else:
            part += 1
            out.append((t, f"Part {part}"))
    return out


def stamp(t):
    t = int(t)
    return f"{t // 3600}:{t // 60 % 60:02}:{t % 60:02}" if t >= 3600 else f"{t // 60}:{t % 60:02}"


def main():
    args = sys.argv[1:]
    dry = "-n" in args
    files = [a for a in args if a != "-n"]
    if not files:
        sys.exit(__doc__)
    bad = 0
    for path in files:
        out = os.path.splitext(path)[0] + ".chapters.txt"
        if os.path.exists(out) and not dry:
            print(f"{path}: has chapters already")
            continue
        try:
            ch = name(*breaks(path))
        except (subprocess.CalledProcessError, ValueError, OSError) as e:
            print(f"{path}: can't be read ({e})", file=sys.stderr)
            bad = 1
            continue
        text = "".join(f"{stamp(t)} {n}\n" for t, n in ch)
        print(f"{path}: {len(ch)} chapters\n{text}", end="", flush=True)
        if not dry and len(ch) > 1:
            with open(out + ".tmp", "w") as f:
                f.write(text)
            os.replace(out + ".tmp", out)
    sys.exit(bad)


main()
