#!/usr/bin/env python3
"""Ember OS sounds, synthesised here (no samples, so nothing to license):
launcher/sounds/boot.wav (start-up chime) and welcome.wav (first-run welcome).
48 kHz stereo 16-bit, the rate the device plays everything at. Run: python3 sounds.py"""
import math, os, random, struct, wave

RATE = 48000
HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "launcher", "sounds")


def note(buf, start, freq, length, vol, attack=0.012, decay=0.55, pan=0.0, harm=(1.0, 0.35, 0.12)):
    """a soft bell-ish tone: a few harmonics, quick attack, exponential decay"""
    s0 = int(start * RATE)
    for i in range(int(length * RATE)):
        t = i / RATE
        env = min(1.0, t / attack) * math.exp(-t / decay)
        v = 0.0
        for k, a in enumerate(harm, 1):
            v += a * math.sin(2 * math.pi * freq * k * t) * math.exp(-t * (k - 1) * 1.6)
        v *= env * vol
        j = s0 + i
        if j >= len(buf):
            break
        l, r = buf[j]
        buf[j] = (l + v * (1 - pan) * 0.5 * 2 ** 0.5, r + v * (1 + pan) * 0.5 * 2 ** 0.5)


def pad(buf, start, freq, length, vol, rise=0.35):
    """a slow, warm swell under the notes"""
    s0 = int(start * RATE)
    n = int(length * RATE)
    for i in range(n):
        t = i / RATE
        env = math.sin(math.pi * min(1.0, i / n)) ** 1.5 * min(1.0, t / rise)
        v = vol * env * (math.sin(2 * math.pi * freq * t) + 0.4 * math.sin(2 * math.pi * freq * 2.003 * t)
                         + 0.25 * math.sin(2 * math.pi * freq * 0.5 * t))
        j = s0 + i
        if j >= len(buf):
            break
        l, r = buf[j]
        buf[j] = (l + v, r + v)


def crackle(buf, start, length, count, vol, seed=7):
    """a few soft embers popping"""
    rnd = random.Random(seed)
    for _ in range(count):
        at = start + rnd.random() * length
        f = rnd.uniform(1800, 4200)
        pan = rnd.uniform(-0.8, 0.8)
        note(buf, at, f, 0.05, vol * rnd.uniform(0.4, 1.0), attack=0.0008, decay=0.008, pan=pan, harm=(1.0, 0.2))


def write(name, buf, peak_db=-5.0):
    peak = max(max(abs(l), abs(r)) for l, r in buf) or 1.0
    g = 10 ** (peak_db / 20) / peak
    os.makedirs(OUT, exist_ok=True)
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        frames = bytearray()
        n = len(buf)
        for i, (l, r) in enumerate(buf):
            fade = min(1.0, (n - i) / (0.08 * RATE))        # no click at the end
            frames += struct.pack("<hh", int(max(-1, min(1, l * g * fade)) * 32767), int(max(-1, min(1, r * g * fade)) * 32767))
        w.writeframes(bytes(frames))


def boot():
    # A major, rising: warm and short (about 1.6 s)
    buf = [(0.0, 0.0)] * int(1.7 * RATE)
    pad(buf, 0.0, 110.0, 1.6, 0.10)
    crackle(buf, 0.0, 0.7, 9, 0.10)
    for at, f, pan in ((0.05, 440.0, -0.35), (0.16, 659.26, 0.0), (0.27, 880.0, 0.35)):
        note(buf, at, f, 1.4, 0.32, decay=0.5, pan=pan)
    note(buf, 0.27, 1108.73, 1.3, 0.12, decay=0.45, pan=0.2)      # a little brightness on top
    write("boot.wav", buf)


def welcome():
    # brighter and a little longer: D major add9, notes rolling up then a gentle swell
    buf = [(0.0, 0.0)] * int(2.2 * RATE)
    pad(buf, 0.0, 146.83, 2.1, 0.09, rise=0.5)
    crackle(buf, 0.1, 1.0, 12, 0.08, seed=11)
    for i, f in enumerate((587.33, 739.99, 880.0, 1174.66, 1318.51)):
        note(buf, 0.05 + i * 0.11, f, 1.8, 0.26 - i * 0.025, decay=0.6, pan=-0.5 + i * 0.25)
    write("welcome.wav", buf)


if __name__ == "__main__":
    boot()
    welcome()
    print("sounds written to", os.path.realpath(OUT))
