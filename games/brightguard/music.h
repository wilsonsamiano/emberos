/* Brightguard's music, written for this game, and which of it plays when.
 *
 * A piece is put together when the game starts: melodies are strings of notes
 * ("d5:3" is a D held for three eighths, "-" a rest), chords are names
 * ("Dm:8 Bb:8"), and harps, basses, strings and drums follow the chords in
 * patterns. Each part belongs to a layer. Layer 0 always sounds; 1 comes in
 * when things get going, 2 at their height, 3 when we are about to fall. */
#ifndef VW_MUSIC_H
#define VW_MUSIC_H
#include "synth.h"
enum { MU_NONE, MU_TOWN, MU_FEN, MU_NIGHT, MU_TOLL, MU_FIGHT, MU_BOSS, MU_TITLE, MU_WIN, MU_TRIUMPH, MU_LEVEL, MU_LOST, MU_DOWN, MU_SKY, MU_FELL, NTUNES };
enum { SX_SWING, SX_WHOOSH, SX_CUT, SX_CRUSH, SX_PIERCE, SX_CLANG, SX_QUAKE, SX_BOW, SX_ARROW, SX_FIRE, SX_FROST, SX_STORM, SX_MIRE, SX_CURE, SX_WARD, SX_HEAL, SX_CHEER, SX_MISS, SX_HURT, SX_DIE, SX_FALL, SX_LINK, SX_BURST, SX_BELL, SX_READY, SX_SPLASH, SX_PLOP, SX_REEL, SX_HAMMER, SX_SNAP, SX_HOOF, SX_CALL, NSX };
enum { ST_LEVEL, ST_WIN, ST_TRIUMPH, ST_LOST };

/* ---------- writing it down ---------- */
static Song *sg;
static int ceiling = 86;                                /* no part of the piece climbs above this: parts that would are played an octave lower */
static int key;                                         /* everything with a pitch is moved by this many half steps */
static void put_ev(float at, float len, int note, int inst, float vel, float pan, int layer) {
    if (ceiling < 80 && (inst == IN_CRASH || inst == IN_SWELL)) vel *= 0.55f;      /* cymbals belong to the fights */
    if (sg->n == sg->max) { int m = sg->max ? sg->max * 2 : 512; Ev *e = realloc(sg->ev, sizeof(Ev) * (size_t)m); if (!e) return; sg->ev = e; sg->max = m; }
    if (INST[inst].type != IT_DRUM || inst == IN_TIMP) note += key;
    u32 h = (u32)(at * 16) * 2654435761u ^ (u32)(note * 7919 + inst * 131);
    float j = (float)(h >> 16 & 255) / 255 - 0.5f;      /* nobody plays like a machine */
    sg->ev[sg->n++] = (Ev){fmaxf(0, at + j * 0.035f * sg->bps / 4), len, (u8)note, (u8)inst, (u8)layer, vel * (1 + ((float)(h >> 24) / 255 - 0.5f) * 0.14f), pan};
}
static int note_of(const char **p) { static const int semi[7] = {9, 11, 0, 2, 4, 5, 7}; int n = semi[**p - 'a']; (*p)++; if (**p == '#') { n++; (*p)++; } else if (**p == 'b') { n--; (*p)++; } n += (**p - '0' + 1) * 12; (*p)++; return n; }
static float len_of(const char **p) { float l = 1; if (**p == ':') { (*p)++; l = strtof(*p, (char **)p); } return l; }
static int highest(const char *s) { int hi = 0; while (*s) { if (*s == ' ') s++; else if (*s == '-') { s++; len_of(&s); } else { int n = note_of(&s); if (n > hi) hi = n; len_of(&s); } } return hi; }
/* a melody; returns where it ends */
static float mel(float at, int inst, float vel, float pan, int layer, int up, const char *s) {
    int hi = highest(s) + up;
    while (hi > ceiling) { hi -= 12; if (up > 0) vel *= 0.6f; up -= 12; }       /* what was an echo from above only fills in now */
    while (*s) {
        if (*s == ' ') { s++; continue; }
        if (*s == '-') { s++; at += len_of(&s); continue; }
        int n = note_of(&s) + up;
        float l = len_of(&s), k = fmodf(at, 8) < 0.01f ? 1.06f : fmodf(at, 2) < 0.01f ? 1 : 0.92f;
        put_ev(at, l * 0.96f, n, inst, vel * k, pan, layer);
        at += l;
    }
    return at;
}
typedef struct { float at, len; int root, bass, n, t[5]; } Chord;
static Chord ch[96];
static int nch;
static float chords(float at, const char *s) {
    nch = 0;
    while (*s) {
        if (*s == ' ') { s++; continue; }
        static const int semi[7] = {9, 11, 0, 2, 4, 5, 7};
        Chord *c = &ch[nch < LEN(ch) - 1 ? nch++ : nch];
        c->root = semi[*s++ - 'A']; if (*s == '#') { c->root++; s++; } else if (*s == 'b') { c->root--; s++; }
        c->root = (c->root + 12) % 12; c->bass = c->root;
        static const struct { const char *s; int n, t[4]; } Q[] = {{"maj7", 4, {0, 4, 7, 11}}, {"m7", 4, {0, 3, 7, 10}}, {"add9", 4, {0, 2, 4, 7}}, {"sus4", 3, {0, 5, 7, 0}}, {"sus2", 3, {0, 2, 7, 0}}, {"dim", 3, {0, 3, 6, 0}}, {"5", 2, {0, 7, 0, 0}}, {"m", 3, {0, 3, 7, 0}}, {"7", 4, {0, 4, 7, 10}}, {"", 3, {0, 4, 7, 0}}};
        int q = 0;
        while (strncmp(s, Q[q].s, strlen(Q[q].s))) q++;
        s += strlen(Q[q].s); c->n = Q[q].n;
        for (int i = 0; i < 4; i++) c->t[i] = (c->root + Q[q].t[i]) % 12;
        if (*s == '/') { s++; c->bass = semi[*s++ - 'A']; if (*s == '#') { c->bass++; s++; } else if (*s == 'b') { c->bass--; s++; } }
        c->at = at; c->len = len_of(&s); at += c->len;
    }
    return at;
}
/* the k-th note of a chord, counted up from the lowest one at or above "from" */
static int tone(const Chord *c, int from, int k) { int n = from - 1; while (k >= 0) { n++; for (int i = 0; i < c->n; i++) if ((n + 120) % 12 == c->t[i]) { k--; break; } } return n; }
/* held chords, each voice moving as little as it can */
static void pad(int inst, int mid, int voices, float vel, int layer) {
    int prev[6];
    if (mid > ceiling - 18) mid = ceiling - 18;                      /* held notes lie under the melody, never over it */
    for (int i = 0; i < voices; i++) prev[i] = mid + (i - voices / 2) * 4;
    for (int k = 0; k < nch; k++) {
        int taken[6];
        for (int i = 0; i < voices; i++) {
            int best = prev[i], bd = 99;
            for (int d = -7; d <= 7; d++) for (int t = 0; t < ch[k].n; t++) if ((prev[i] + d + 120) % 12 == ch[k].t[t]) { int moved_by = abs(d) * 2 + abs(prev[i] + d - (mid + (i - voices / 2) * 4)), used = 0; for (int j = 0; j < i; j++) { if (taken[j] == prev[i] + d) used = 40; else if ((taken[j] - prev[i] - d) % 12 == 0) used += 5; } if (moved_by + used < bd) { bd = moved_by + used; best = prev[i] + d; } }
            taken[i] = prev[i] = best;
            put_ev(ch[k].at, ch[k].len * 0.99f, best, inst, vel, (i - (voices - 1) / 2.0f) * 0.42f, layer);
        }
    }
}
/* broken chords: each figure in the pattern is a note of the chord, counted up; "-" rests */
static void arp(int inst, int from, const char *pat, float step, float vel, float pan, int layer) {
    int n = (int)strlen(pat);
    while (from > ceiling - (inst == IN_HARP ? 27 : 24)) from -= 12;
    if (ceiling < 80) vel *= 0.72f;       /* what repeats all the time is the first thing to tire the ear */
    for (int k = 0; k < nch; k++) for (int i = 0; i * step < ch[k].len - 0.001f; i++) { char c = pat[i % n]; if (c != '-' && c != '.') put_ev(ch[k].at + i * step, step * 1.6f, tone(&ch[k], from, c - '0'), inst, vel * (i % 4 == 0 ? 1.08f : 0.92f), pan, layer); }
}
/* r root, 5 fifth, 8 octave, 3 third, a the note below the next root, "-" rest, "." let it ring */
static void bassline(int inst, int low, const char *pat, float step, float vel, int layer) {
    int n = (int)strlen(pat);
    for (int k = 0; k < nch; k++) {
        int r = low + (ch[k].bass - low % 12 + 12) % 12;
        for (int i = 0; i * step < ch[k].len - 0.001f; i++) {
            char c = pat[i % n];
            if (c == '-' || c == '.') continue;
            float l = step; for (int j = i + 1; pat[j % n] == '.' && j * step < ch[k].len - 0.001f; j++) l += step;
            int up = c == '5' ? 7 : c == '8' ? 12 : c == '3' ? (tone(&ch[k], r + 3, 0) - r) : 0;
            if (c == 'a' && k + 1 < nch) up = low + (ch[k + 1].bass - low % 12 + 12) % 12 - r - 1;
            put_ev(ch[k].at + i * step, l * 0.9f, r + up, inst, vel * (i == 0 ? 1.1f : 1), 0, layer);
        }
    }
}
static void beat(float at, float len, int inst, const char *pat, float step, float vel, float pan, int layer, int note) {
    int n = (int)strlen(pat);
    for (int i = 0; i * step < len - 0.001f; i++) { char c = pat[i % n]; if (c != '-') put_ev(at + i * step, step, note, inst, vel * (c == 'X' ? 1.15f : c == 'x' ? 0.8f : 0.42f), pan, layer); }
}
/* the same melody in a second voice, a chord note below: horns and trumpets in harmony */
static void mel_under(float at, int inst, float vel, float pan, int layer, int up, const char *s) {
    while (*s) {
        if (*s == ' ') { s++; continue; }
        if (*s == '-') { s++; at += len_of(&s); continue; }
        int n = note_of(&s), c = 0;
        float l = len_of(&s);
        while (c + 1 < nch && ch[c + 1].at <= at + 0.01f) c++;
        for (n -= 3; ; n--) { int hit = 0; for (int i = 0; i < ch[c].n; i++) if (n % 12 == ch[c].t[i]) hit = 1; if (hit) break; }
        put_ev(at, l * 0.96f, n + up, inst, vel, pan, layer);
        at += l;
    }
}
/* whole chords struck together: X hard, x softer, and "." holds on */
static void hits(int inst, int from, int voices, const char *pat, float step, float vel, float pan, int layer) {
    int n = (int)strlen(pat);
    for (int k = 0; k < nch; k++) for (int i = 0; i * step < ch[k].len - 0.001f; i++) {
        char c = pat[i % n];
        if (c == '-' || c == '.') continue;
        float l = step; for (int j = i + 1; pat[j % n] == '.' && j * step < ch[k].len - 0.001f; j++) l += step;
        for (int v = 0; v < voices; v++) put_ev(ch[k].at + i * step, l * 0.85f, tone(&ch[k], from, v), inst, vel * (c == 'X' ? 1 : 0.72f), pan + (v - (voices - 1) / 2.0f) * 0.15f, layer);
    }
}
/* a roll that grows, up to "at + len" */
static void roll(float at, float len, int inst, int note, float v0, float v1, float pan, int layer) {
    float st = sg->bps * 0.075f;
    int n = (int)(len / st);
    for (int i = 0; i < n; i++) { float u = (float)i / (float)n; put_ev(at + len * u, st, note, inst, v0 + (v1 - v0) * u * u, pan, layer); }
}
/* cymbals drawn up to a blow, and the blow */
static void swell(float at, float len, float vel, int layer) { put_ev(at - len, len, 60, IN_SWELL, vel, 0.3f, layer); }
static void tutti(float at, float vel, int timp, int layer) { put_ev(at, 8, 60, IN_CRASH, vel, 0.25f, layer); put_ev(at, 4, 60, IN_GRAN, vel, 0, layer); put_ev(at, 6, timp, IN_TIMP, vel, -0.1f, layer); }
/* strings rushing through the scale (its notes as semitones above c) from one note to another */
static void rush(float at, float len, int inst, int n0, int n1, const char *scale, float vel, float pan, int layer) {
    static const int semi[7] = {9, 11, 0, 2, 4, 5, 7};
    while (n0 > ceiling || n1 > ceiling) { n0 -= 12; n1 -= 12; }
    int in[12] = {0}, run[40], n = 0, d = n1 > n0 ? 1 : -1;
    while (*scale) { int p = semi[*scale++ - 'a']; if (*scale == '#') { p++; scale++; } else if (*scale == 'b') { p--; scale++; } in[(p + 12) % 12] = 1; }
    for (int k = n0; k != n1 && n < 40; k += d) if (in[k % 12]) run[n++] = k;
    for (int i = 0; i < n; i++) put_ev(at + len * (float)i / (float)n, len / (float)n * 1.3f, run[i], inst, vel * (0.6f + 0.4f * (float)i / (float)n), pan, layer);
}
static int ev_cmp(const void *a, const void *b) { float d = ((const Ev *)a)->at - ((const Ev *)b)->at; return d < 0 ? -1 : d > 0; }
static void song(int k, float quarter, float gain, int loops) { sg = &songs[k]; memset(sg, 0, sizeof *sg); sg->bps = quarter / 30; sg->gain = gain; sg->loops = loops; key = 0; ceiling = k == MU_FIGHT || k == MU_BOSS ? 86 : k == MU_TITLE || (k >= MU_WIN && k <= MU_LOST) ? 81 : k == MU_NIGHT || k == MU_FELL ? 75 : 79; if (ceiling < 80) sg->gain *= 0.78f; }      /* time in eighths; out walking the music stays in the background */
static void song_end(float end, float from) { sg->end = end; sg->from = from; qsort(sg->ev, (size_t)sg->n, sizeof(Ev), ev_cmp); }

/* ---------- Lanternrest: a waltz under the Beacon ---------- */
static void write_town(void) {
    static const char A1[] = "d5:2 g5:3 a5:1 b5:4 a5:1 g5:1 e5:4 g5:2 a5:6 b5:2 d6:3 b5:1 a5:4 f#5:2 g5:2 e5:3 g5:1 a5:6",
                      A2[] = "d5:2 g5:3 a5:1 b5:4 a5:1 g5:1 c6:3 b5:1 a5:1 g5:1 a5:4 d5:2 g5:2 b5:3 a5:1 g5:3 f#5:3 g5:6 -:6",
                      B[] = "e5:3 g5:1 c6:2 b5:4 g5:2 a5:3 c6:1 e6:2 d6:6 e6:3 d6:1 c6:2 b5:3 a5:1 g5:2 a5:2 c#6:2 e6:2 d6:4 c6:2";
    static const char CA1[] = "G:6 Em:6 Cadd9:6 D:6 G:6 Bm:6 C:6 Dsus4:3 D:3 ", CA2[] = "G:6 Em:6 C:6 D:6 Em:6 C:3 D:3 G:6 Gsus4:3 G:3 ", CB[] = "C:6 G/B:6 Am7:6 G:6 C:6 G/B:6 A7:6 Dsus4:3 D7:3 ";
    song(MU_TOWN, 104, 0.80f, 1);
    float t = 0;
    for (int pass = 0; pass < 2; pass++) {
        float t0 = t, e;
        const char *secs[4] = {CA1, CA2, CB, CA2};
        for (int s = 0; s < 4; s++) {
            e = chords(t, secs[s]);
            int busy = pass * 2 + (s >= 2);
            arp(IN_HARP, 55, s == 2 ? "024543" : "013432", 1, 0.62f, -0.35f, 0);
            bassline(s == 2 || pass ? IN_PIZZ : IN_HARP, 36, "r.--5.", 1, 0.72f, 0);
            if (busy > 0) pad(IN_STRINGS, 62, 3, 0.36f + 0.05f * busy, 0);
            if (busy > 0) hits(IN_PIZZ, 57, 3, "--x-x-", 1, 0.34f, 0.4f, 0);
            if (busy > 1) { bassline(IN_TIMP, 38, "r.....", 1, 0.34f, 0); pad(IN_HORN, 57, 2, 0.30f, 0); }
            if (busy > 2) { pad(IN_CHOIR, 67, 3, 0.30f, 0); bassline(IN_BASS, 32, "r.....", 1, 0.45f, 0); }
            if (busy > 1) arp(IN_CELESTA, 79, "--2--1", 1, 0.26f, 0.55f, 0);
            t = e;
        }
        mel(t0, pass ? IN_VIOLIN : IN_FLUTE, 0.78f, 0.08f, 0, 0, A1); mel(t0 + 48, pass ? IN_VIOLIN : IN_FLUTE, 0.80f, 0.08f, 0, 0, A2);
        mel(t0 + 96, pass ? IN_HORN : IN_VIOLIN, 0.82f, -0.2f, 0, pass ? -12 : 0, B); if (pass) mel(t0 + 96, IN_VIOLIN, 0.7f, 0.2f, 0, 0, B); else mel(t0 + 48, IN_OBOE, 0.4f, 0.35f, 0, -12, A2); mel(t0 + 144, IN_VIOLIN, 0.84f, 0.08f, 0, 0, A2);
        if (pass) { swell(t0 + 96, 4, 0.6f, 0); swell(t0 + 144, 4, 0.7f, 0); put_ev(t0 + 144, 8, 60, IN_CRASH, 0.4f, 0.3f, 0); mel(t0 + 144, IN_HORN, 0.5f, -0.35f, 0, -12, A2); mel(t0 + 144, IN_FLUTE, 0.5f, 0.35f, 0, 12, A2); mel(t0, IN_CELLO, 0.5f, -0.3f, 0, 0, "g3:6 b3:6 c4:6 f#3:3 a3:3 b3:6 d4:6 e4:4 c4:2 d4:6 g3:6 b3:6 e4:6 d4:6 b3:6 c4:3 a3:3 b3:6 g3:6"); }
        else mel(t0 + 96, IN_CELLO, 0.55f, -0.35f, 0, 0, "g3:6 d4:6 c4:6 b3:6 g3:6 d4:6 c#4:6 d4:3 c4:3");
    }
    song_end(t, 0);
}
/* ---------- Goldenfen by day: a road song ---------- */
static const char FEN_A1[] = "d5:3 e5:1 f#5:2 a5:2 a5:3 g5:1 f#5:2 e5:2 e5:3 g5:1 c6:2 b5:2 b5:2 a5:2 g5:4 a5:3 f#5:1 d5:2 f#5:2 b5:3 a5:1 f#5:4 g5:2 e5:2 c5:2 e5:2 e5:6 a4:2",
                  FEN_A2[] = "d5:3 e5:1 f#5:2 a5:2 a5:3 g5:1 f#5:2 e5:2 e5:3 g5:1 c6:2 b5:2 b5:2 a5:2 g5:4 d6:3 c#6:1 b5:2 f#5:2 b5:3 a5:1 g5:2 d5:2 e5:2 f#5:2 g5:2 e5:2 d5:8",
                  FEN_B[] = "b5:4 d6:4 c#6:3 b5:1 a5:4 a5:2 c#6:2 f#5:4 b5:6 a5:2 g5:4 b5:2 d6:2 e6:3 d6:1 c#6:4 d6:8 -:4 a4:2 c5:2";
static void write_fen(void) {
    static const char CA1[] = "D:8 D/F#:8 C:8 G:8 D:8 Bm7:8 C:8 Asus4:4 A:4 ", CA2[] = "D:8 D/F#:8 C:8 G:8 Bm:8 G:8 A7:8 D:8 ", CB[] = "G:8 A:8 F#m:8 Bm:8 G:8 A:8 D:8 C:4 A:4 ", CI[] = "D:8 C/D:8 G/D:8 D:8 ";
    song(MU_FEN, 116, 0.82f, 1);
    float e = chords(0, CI), t = 0;
    arp(IN_HARP, 50, "0234323420234321", 0.5f, 0.50f, -0.3f, 0); arp(IN_TREM, 62, "0-101-10", 0.5f, 0.35f, 0.3f, 0); bassline(IN_BASS, 38, "r.......", 1, 0.5f, 0); pad(IN_STRINGS, 66, 3, 0.26f, 0);
    mel(0, IN_HORN, 0.62f, -0.3f, 0, 0, "a3:3 d4:1 e4:4 -:8 a3:3 d4:1 g4:4 a4:8"); roll(28, 4, IN_TIMP, 45, 0.1f, 0.5f, 0, 0); swell(32, 4, 0.5f, 0);
    t = e;
    for (int s = 0; s < 6; s++) {
        static const char *const cs[6] = {CA1, CA2, CB, CA2, CI, CB}; static const char *const ms[6] = {FEN_A1, FEN_A2, FEN_B, FEN_A2, NULL, FEN_B};
        static const u8 lead[6] = {IN_FLUTE, IN_VIOLIN, IN_HORN, IN_HORN, 0, IN_VIOLIN};
        e = chords(t, cs[s]);
        int full = s == 2 || s == 3 || s == 5;
        arp(IN_HARP, 50, s == 2 ? "0-23-12302312321" : "0-2341230-234321", 0.5f, 0.42f, -0.35f, 0);
        arp(IN_TREM, 57, full ? "2010201020102010" : "2--0-0--2--0-0--", 0.5f, full ? 0.55f : 0.42f, 0.35f, 0);
        if (full) hits(IN_STAB, 50, 3, "x--x--x-", 1, 0.34f, 0.3f, 0);
        bassline(IN_BASS, 32, s == 0 ? "r...5..." : full ? "r.r.5.8." : "r..r5...", 1, 0.66f, 0);
        pad(IN_STRINGS, 66, 4, full ? 0.50f : s ? 0.36f : 0.26f, 0);
        if (full) { pad(IN_HORN, 57, 3, 0.36f, 0); pad(IN_CHOIR, 69, 3, s == 2 ? 0.24f : 0.42f, 0); }
        bassline(IN_TIMP, 38, full ? "r..r5.r." : "r.......", 1, full ? 0.55f : 0.34f, 0);
        if (full) beat(t, e - t, IN_SNARE, "x--oo-x-o-ooX-oo", 0.5f, 0.32f, 0.1f, 0, 60);
        if (full) beat(t, e - t, IN_TAIKO, "X-----x---x-----", 0.5f, 0.42f, -0.1f, 0, 60);
        if (s) { swell(t, 5, full ? 0.85f : 0.4f, 0); roll(t - 3, 3, IN_TIMP, 45, 0.1f, full ? 0.6f : 0.3f, 0, 0); if (full) { tutti(t, 0.7f, 38, 0); rush(t - 2, 2, IN_VIOLIN, 69, 81, "def#gabc#", 0.5f, -0.3f, 0); } }
        if (ms[s]) mel(t, lead[s], s == 0 ? 0.80f : 0.84f, 0.06f, 0, lead[s] == IN_HORN ? -12 : 0, ms[s]);
        if (s == 3) { mel(t, IN_VIOLIN, 0.8f, -0.3f, 0, 0, FEN_A2); mel(t, IN_FLUTE, 0.42f, -0.4f, 0, 12, FEN_A2); mel(t, IN_BRASS, 0.62f, 0.3f, 0, 0, FEN_A2); mel_under(t, IN_BRASS, 0.45f, 0.4f, 0, 0, FEN_A2); }
        if (s == 5) { mel(t, IN_HORN, 0.8f, -0.3f, 0, -12, FEN_B); mel(t, IN_BRASS, 0.55f, 0.35f, 0, 0, FEN_B); }
        if (s == 1) mel(t, IN_CELLO, 0.55f, -0.3f, 0, 0, "f#4:4 d4:4 a3:4 d4:4 g4:6 e4:2 d4:4 b3:4 f#4:4 d4:4 g4:4 b3:4 c#4:4 e4:4 d4:8");
        if (s == 2) mel(t, IN_CELLO, 0.55f, 0.3f, 0, 0, "d4:4 b3:4 e4:4 c#4:4 c#4:4 a3:4 d4:8 d4:4 g4:4 e4:4 a4:4 f#4:4 d4:4 e4:4 c#4:4");
        if (s == 4) mel(t, IN_OBOE, 0.55f, 0.35f, 0, 0, "-:2 a5:1 b5:1 a5:2 f#5:2 e5:6 g5:2 -:2 b5:1 c#6:1 b5:2 g5:2 a5:4 -:2 d6:2");
        t = e;
    }
    song_end(t, 32);
}
/* ---------- Goldenfen at night: the same road, remembered ---------- */
static void write_night(void) {
    song(MU_NIGHT, 66, 0.85f, 1);
    static const char C1[] = "Bm7:8 Gmaj7:8 Dadd9:8 A:8 Em7:8 Gmaj7:8 D/F#:8 Asus4:4 A:4 ", C2[] = "Gmaj7:8 A:8 F#m7:8 Bm7:8 Em7:8 A7:8 Dadd9:8 Dadd9:8 ";
    float t = 0, e;
    for (int s = 0; s < 4; s++) {
        e = chords(t, s & 1 ? C2 : C1);
        pad(IN_STRINGS, 60, 4, 0.30f, 0);
        if (s >= 1) pad(IN_CHOIR, 67, 3, s == 2 ? 0.34f : 0.24f, 0);
        if (s == 2) { pad(IN_HORN, 54, 2, 0.24f, 0); swell(t, 6, 0.3f, 0); }
        arp(IN_HARP, 47, s & 1 ? "02435343" : "0243-342", 1, 0.55f, -0.3f, 0); bassline(IN_CELLO, 36, "r.......", 1, 0.42f, 0);
        mel(t, s == 0 ? IN_CELESTA : s == 1 ? IN_OCARINA : s == 2 ? IN_VIOLIN : IN_CELESTA, s == 2 ? 0.55f : 0.72f, 0.15f, 0, s == 0 || s == 3 ? 12 : 0,
            s & 1 ? "b4:4 d5:4 c#5:3 b4:1 a4:4 a4:2 c#5:2 f#4:4 b4:6 a4:2 g4:4 b4:2 d5:2 e5:3 d5:1 c#5:4 d5:8 -:8" : "f#5:4 b5:4 a5:2 g5:2 d5:4 f#5:5 e5:2 d5:1 e5:8 g5:4 b5:4 d6:3 b5:1 g5:4 a5:5 f#5:3 e5:8");
        if (s == 1) mel(t, IN_CELESTA, 0.3f, 0.5f, 0, 24, "-:6 b4:1 d5:1 -:6 a4:1 c#5:1 -:6 f#4:2 -:14 g4:1 b4:1 -:7 c#5:1 -:6 a4:1 d5:1 f#5:8");
        if (s == 3) mel(t, IN_CELLO, 0.45f, -0.35f, 0, 0, "d4:8 e4:4 c#4:4 c#4:8 d4:8 b3:8 c#4:8 d4:16");
        t = e;
    }
    song_end(t, 0);
}
/* ---------- the flooded tollhouse ---------- */
static void write_toll(void) {
    song(MU_TOLL, 72, 0.95f, 1);
    static const char C1[] = "Em:16 F/E:16 Em:16 C/E:8 B:8 ", C2[] = "Am/E:8 Em:8 F:16 C:8 F#dim:8 B7:16 ";
    float t = 0, e;
    for (int s = 0; s < 4; s++) {
        e = chords(t, s & 1 ? C2 : C1);
        pad(IN_DRONE, 45, 3, 0.55f, 0); bassline(IN_BASS, 40, "r...............", 1, 0.6f, 0);
        pad(IN_MEN, 52, 3, 0.30f + 0.06f * s, 0); if (s > 1) pad(IN_CHOIR, 64, 3, 0.20f + 0.06f * s, 0);
        if (s) { swell(t, 10, 0.5f, 0); put_ev(t, 16, 60, IN_GONG, 0.5f, -0.2f, 0); arp(IN_LOWS, 40, "0-0-1-0-0-0-2-1-", 0.5f, 0.30f + 0.05f * s, 0.3f, 0); }
        if (s == 3) hits(IN_BONES, 40, 3, "x.......--------", 1, 0.42f, 0.3f, 0);
        arp(IN_PIZZ, 52, s < 2 ? "0--2---1--3-----" : "0--2-1-3--2-1---", 1, 0.42f, -0.4f, 0);
        for (float b = t; b < e; b += 32) { put_ev(b, 16, 40, IN_TOLL, 0.62f, 0.1f, 0); put_ev(b + 19, 8, 64, IN_CELESTA, 0.22f, 0.7f, 0); put_ev(b + 20, 8, 71, IN_CELESTA, 0.13f, 0.75f, 0); put_ev(b + 27, 4, 59, IN_PIZZ, 0.2f, -0.7f, 0); }
        beat(t, e - t, IN_TAIKO, s < 1 ? "x---------------" : s < 2 ? "X--------o-o----" : "X-----o-x--o-o--", 1, 0.55f, 0, 0, 60);
        if (s >= 2) beat(t, e - t, IN_RIM, "---o---o--o----o", 1, 0.5f, 0.5f, 0, 60);
        mel(t, s == 0 ? IN_CELLO : s == 1 ? IN_VIOLIN : s == 2 ? IN_OCARINA : IN_CELLO, 0.66f, s & 1 ? 0.25f : -0.2f, 0, s == 1 ? 12 : s == 2 ? 24 : 0,
            s & 1 ? "a3:4 c4:3 b3:1 b3:4 g3:4 a3:6 c4:2 f4:6 e4:2 e4:4 g4:3 e4:1 f#4:4 c4:4 b3:8 d#4:4 f#4:4" : "e3:2 b3:6 a3:2 g3:2 b3:4 c4:4 a3:4 f3:6 a3:2 g3:3 f#3:1 e3:4 b3:4 g3:4 e4:4 c4:4 d#4:2 f#3:2 b3:4");
        t = e;
    }
    song_end(t, 0);
}
/* ---------- a fight ---------- */
static const char FT_A1[] = "d5:3 a4:1 d5:1 e5:1 f5:2 e5:1 f5:1 e5:1 d5:1 a4:4 d5:3 bb4:1 d5:1 f5:1 bb5:2 a5:1 g5:1 e5:2 g5:4 a5:3 f5:1 d5:1 f5:1 a5:2 c6:2 a5:1 f5:1 c5:2 f5:2 bb5:2 a5:1 g5:1 d5:2 g5:2 a5:3 g5:1 e5:2 c#5:2",
                  FT_A2[] = "d5:3 a4:1 d5:1 e5:1 f5:2 e5:1 f5:1 e5:1 d5:1 a4:4 d5:3 bb4:1 d5:1 f5:1 bb5:2 a5:1 g5:1 e5:2 g5:4 d6:3 c6:1 bb5:2 f5:2 c6:2 bb5:1 a5:1 g5:2 e5:2 g5:2 bb5:2 a5:2 c#6:2 d6:6 -:2",
                  FT_B[] = "a5:4 c6:3 a5:1 g5:6 e5:1 g5:1 bb5:4 d6:3 bb5:1 a5:8 d6:3 c6:1 bb5:4 c6:3 a5:1 f5:4 bb5:2 a5:2 g5:2 d5:2 e5:4 a5:4";
static void war_drums(float t, float e, int hard) {
    beat(t, e - t, IN_TAIKO, hard ? "X--x--X-X--x-xX-" : "X-----x-X---x---", 0.5f, 0.74f, 0.05f, 0, 60);
    beat(t, e - t, IN_GRAN, hard ? "X-----x-X-----x-" : "X---------------", 0.5f, 0.62f, 0, 0, 60);
    beat(t, e - t, IN_SNARE, hard ? "o-ooX-oo-ooXo-oo" : "----x-oo----X-oo", 0.5f, 0.52f, 0.15f, 0, 60);
    bassline(IN_TIMP, 38, hard ? "r--r--5-r---5-r-" : "r-------5-------", 0.5f, 0.62f, 0);
    beat(t, e - t, IN_TAIKO, "-oxo-ox-oxo-xoxx", 0.5f, 0.55f, -0.35f, 1, 60);
    for (float b = t + 32; b < e + 1; b += 32) { roll(b - 2, 2, IN_TIMP, 45, 0.25f, 0.8f, 0, 0); roll(b - 1.5f, 1.5f, IN_SNARE, 60, 0.15f, 0.55f, 0.15f, 0); swell(b, 3, 0.7f, 0); }
    tutti(t, 0.95f, 38, 0); put_ev(t + 32, 8, 60, IN_CRASH, 0.55f, -0.3f, 1);
}
static void write_fight(void) {
    static const char CA1[] = "Dm:8 Dm/C:8 Bb:8 C:8 Dm:8 F:8 Gm:8 Asus4:4 A:4 ", CA2[] = "Dm:8 Dm/C:8 Bb:8 C:8 Bb:8 C:8 Gm:4 A:4 Dm:8 ", CB[] = "F:8 C/E:8 Gm:8 Dm:8 Bb:8 F/A:8 Gm:8 A:8 ", CI[] = "Dm:8 Bb/D:8 Gm/D:8 A/C#:8 Dm:8 Bb:8 Gm:8 A:8 ";
    song(MU_FIGHT, 154, 0.84f, 1);
    /* straight in: two blows of the whole orchestra and we are off */
    float t = chords(0, "Dm:4 A:4 "), e;
    tutti(0, 1, 38, 0); tutti(4, 1, 45, 0);
    hits(IN_BRASS, 62, 3, "X..-", 1, 0.85f, 0.3f, 0); hits(IN_HORN, 53, 3, "X..-", 1, 0.9f, -0.3f, 0); hits(IN_BONES, 45, 3, "X..-", 1, 0.95f, 0.35f, 0); hits(IN_CHOIR, 64, 4, "X..-", 1, 0.8f, 0, 0); bassline(IN_BASS, 28, "r..-", 1, 1, 0);
    rush(2, 2, IN_VIOLIN, 62, 81, "defgabbc", 0.8f, -0.3f, 0); rush(6, 2, IN_VIOLIN, 69, 86, "defgabbc#", 0.9f, -0.3f, 0); rush(6, 2, IN_CELLO, 45, 62, "defgabbc#", 0.8f, 0.3f, 0); roll(5, 3, IN_TIMP, 45, 0.3f, 0.9f, 0, 0); roll(6, 2, IN_SNARE, 60, 0.2f, 0.6f, 0.1f, 0); swell(8, 3.5f, 0.9f, 0);
    static const char *const cs[7] = {CA1, CA2, CB, CI, CA2, CA1, CB}, *const ms[7] = {FT_A1, FT_A2, FT_B, NULL, FT_A2, FT_A1, FT_B};
    for (int s = 0; s < 7; s++) {
        int broad = s == 2 || s == 6, top = s >= 4;
        if (s == 5) { rush(t - 2, 2, IN_VIOLIN, 71, 88, "ef#gabc#d#", 0.9f, -0.2f, 0); key = 2; }             /* up a step for the last charge */
        e = chords(t, cs[s]);
        /* the engine: low strings, violas and violins digging in */
        bassline(IN_LOWS, 38, broad ? "r.r8r.5." : "r-rrr-r8r-rrr-58", broad ? 1 : 0.5f, 0.80f, 0);
        bassline(IN_BASS, 28, broad ? "r...5..." : "r..r..r.", 1, 0.74f, 0);
        arp(IN_TREM, 57, broad ? "0121232101212321" : "0010201000102010", 0.5f, 0.66f, -0.35f, 0);
        arp(IN_TREM, 69, "2-1-0-1-2-1-0-1-", 0.5f, 0.50f, -0.55f, 1);
        if (s == 3) {                                   /* the choir and the drums alone, and then everyone */
            war_drums(t, e, 0);
            hits(IN_MEN, 50, 3, "X--X--X-", 1, 0.85f, 0.2f, 0); hits(IN_CHOIR, 64, 3, "X--X--X-", 1, 0.75f, -0.2f, 0);
            mel(t, IN_HORN, 0.9f, -0.3f, 0, 0, "d4:4 a3:2 d4:2 f4:6 d4:2 g4:4 d4:2 g4:2 a4:8"); mel(t + 32, IN_HORN, 0.95f, -0.3f, 0, 0, "d4:4 a4:2 d5:2 f5:6 d5:2 g4:2 bb4:2 d5:2 g5:2 e5:4 c#5:4"); mel(t + 32, IN_BRASS, 0.8f, 0.3f, 0, 0, "d4:4 a4:2 d5:2 f5:6 d5:2 g5:2 d5:2 bb4:2 d5:2 a5:4 e5:4");
            put_ev(t + 32, 8, 60, IN_CRASH, 0.8f, 0.3f, 0); pad(IN_STRINGS, 66, 4, 0.40f, 0); hits(IN_STAB, 45, 3, "X--X--X-", 1, 0.55f, 0.35f, 0);
            for (int i = 0; i < 4; i++) rush(t + 32 + i * 8 + 5, 3, IN_VIOLIN, 62 + i * 2, 76 + i * 2, "defgabbc", 0.6f, -0.4f, 0);
            t = e; continue;
        }
        war_drums(t, e, 1);
        pad(IN_STRINGS, 65, 4, broad ? 0.56f : 0.36f, 0);
        pad(IN_BONES, 50, 3, broad || top ? 0.50f : 0.32f, broad || top ? 0 : 1);
        if (!broad) hits(IN_STAB, 50, 3, "X--x--x-", 1, top ? 0.60f : 0.45f, 0.35f, s ? 0 : 1);
        if (s) pad(IN_CHOIR, 68, 4, broad ? 0.62f : top ? 0.52f : 0.36f, s == 1 ? 1 : 0);
        if (broad || top) pad(IN_MEN, 52, 3, 0.42f, 0);
        if (s == 0) { mel(t, IN_HORN, 0.98f, -0.3f, 0, -12, FT_A1); mel(t, IN_CELLO, 0.7f, 0.3f, 0, -12, FT_A1); mel(t, IN_VIOLIN, 0.62f, -0.4f, 1, 0, FT_A1); }
        else if (!broad) {
            mel(t, IN_BRASS, 0.95f, 0.25f, 0, 0, ms[s]); mel(t, IN_VIOLIN, 0.80f, -0.4f, 0, 12, ms[s]); mel(t, IN_HORN, 0.80f, -0.25f, 0, -12, ms[s]);
            mel_under(t, IN_BRASS, 0.62f, 0.4f, top ? 0 : 1, 0, ms[s]);
        } else {
            mel(t, IN_VIOLIN, 1.0f, -0.35f, 0, 0, FT_B); mel(t, IN_VIOLIN, 0.70f, -0.5f, 0, 12, FT_B); mel(t, IN_HORN, 1.0f, -0.2f, 0, -12, FT_B);
            mel(t, IN_CELLO, 0.75f, 0.35f, 0, 0, "c4:2 f4:2 a4:4 e4:2 g4:2 c4:4 d4:2 g4:2 bb4:4 a4:4 f4:4 f4:4 d4:4 a4:4 c4:4 d4:4 bb3:4 c#4:4 e4:4");
            if (s == 6) { mel(t, IN_BRASS, 0.85f, 0.3f, 0, 0, FT_B); mel_under(t, IN_BRASS, 0.6f, 0.4f, 0, 0, FT_B); }
        }
        /* close to falling: a racing heart, and strings that won't sit still */
        beat(t, e - t, IN_TIMP, "X-x-----X-x-----", 0.5f, 0.7f, 0, 3, 38); arp(IN_TREM, 81, "0000111100001111", 0.25f, 0.34f, 0.1f, 3);
        t = e;
    }
    /* and down again, by way of the dominant */
    key = 0; e = chords(t, "Bb:4 A:4 "); tutti(t, 0.9f, 46, 0); tutti(t + 4, 0.9f, 45, 0);
    hits(IN_BRASS, 62, 3, "X..-", 1, 0.8f, 0.3f, 0); hits(IN_HORN, 53, 3, "X..-", 1, 0.85f, -0.3f, 0); hits(IN_BONES, 45, 3, "X..-", 1, 0.9f, 0.35f, 0); bassline(IN_BASS, 28, "r..-", 1, 0.95f, 0); rush(t + 5.5f, 2.5f, IN_VIOLIN, 64, 81, "defgabbc#", 0.8f, -0.3f, 0); roll(t + 5, 3, IN_TIMP, 45, 0.3f, 0.8f, 0, 0); swell(e, 3, 0.8f, 0);
    song_end(e, 8);
}
/* ---------- the Warden ---------- */
static void write_boss(void) {
    static const char CA[] = "Cm:8 Cm:8 Ab:8 G:8 Cm:8 Db:8 Fm:8 G7:8 ", CB[] = "Ab:8 Bb:8 Cm:8 Cm/Eb:8 Fm:8 Ab:8 G:8 G7:8 ", CC[] = "Cm:8 Db/C:8 Cm:8 Bdim:8 ";
    static const char MA[] = "c5:4 eb5:3 d5:1 c5:2 b4:2 c5:4 ab5:4 g5:2 eb5:2 d5:3 eb5:1 d5:2 b4:2 c5:2 eb5:2 g5:2 c6:2 db6:3 c6:1 ab5:4 f5:2 ab5:2 c6:2 ab5:2 g5:3 f5:1 d5:2 b4:2",
                      MB[] = "c6:6 eb6:2 d6:4 bb5:4 c6:3 bb5:1 g5:4 eb5:2 g5:2 c6:2 d6:2 eb6:5 d6:2 c6:1 c6:4 ab5:4 g5:8 b5:2 d6:2 g5:4";
    song(MU_BOSS, 144, 0.80f, 1);
    float t = 0, e;
    /* the bell, and something large getting up */
    e = chords(0, "Cm:8 Db/C:8 Cm:8 G:8 ");
    for (int i = 0; i < 4; i++) { put_ev(i * 8.0f, 16, 36, IN_TOLL, 0.95f, 0, 0); tutti(i * 8.0f, 0.75f + i * 0.08f, 36, 0); }
    put_ev(0, 16, 60, IN_GONG, 1, -0.2f, 0); hits(IN_MEN, 48, 3, "X......-", 1, 0.8f, 0.2f, 0); hits(IN_CHOIR, 63, 4, "X......-", 1, 0.8f, -0.1f, 0); hits(IN_BONES, 36, 4, "X......-", 1, 0.95f, 0.3f, 0); bassline(IN_BASS, 28, "r......-", 1, 1, 0); arp(IN_TREM, 60, "0101010101010101", 0.5f, 0.45f, -0.4f, 0);
    mel(0, IN_HORN, 0.95f, -0.3f, 0, 0, "c4:4 g3:2 c4:2 db4:6 c4:2 eb4:4 c4:2 eb4:2 d4:8"); roll(26, 6, IN_TIMP, 43, 0.15f, 1, 0, 0); swell(32, 6, 1, 0); rush(29, 3, IN_VIOLIN, 55, 83, "cdebfgabb", 0.8f, -0.3f, 0);
    t = e;
    static const u8 plan[7] = {0, 1, 2, 0, 1, 2, 0};
    for (int s = 0; s < 7; s++) {
        int k = plan[s], top = s >= 3;
        if (s == 6) key = 1;                            /* one turn of the screw */
        e = chords(t, k == 0 ? CA : k == 1 ? CB : CC);
        /* the riff under everything */
        for (int c = 0; c < nch && k != 1; c++) { static const int riff[16] = {0, 0, 12, 0, 3, 0, 0, 7, 0, 0, 12, 0, 6, 5, 3, 0}; int r = 36 + ch[c].bass % 12; if (r > 43) r -= 12; for (int i = 0; i < 16; i++) { int up = riff[i]; if (up == 3 || up == 6 || up == 5) up = c % 4 == 0 || c % 4 == 1 ? up : 7; put_ev(ch[c].at + i * 0.5f, 0.42f, r + up, IN_LOWS, i % 4 == 0 ? 0.95f : 0.76f, 0.3f, 0); put_ev(ch[c].at + i * 0.5f, 0.42f, r + 12 + up, IN_LOWS, 0.62f, 0.45f, 0); if (i % 8 == 0 || i == 6) put_ev(ch[c].at + i * 0.5f, 1.2f, r, IN_STAB, 0.85f, 0.35f, 0); } }
        if (k != 1) bassline(IN_BASS, 28, "r..r..r.", 1, 0.8f, 0);
        if (k == 1) { bassline(IN_LOWS, 36, "r.r8r.r8", 0.5f, 0.85f, 0); bassline(IN_BASS, 28, "r...5...", 1, 0.85f, 0); pad(IN_BONES, 50, 4, 0.60f, 0); pad(IN_STRINGS, 66, 4, 0.55f, 0); }
        war_drums(t, e, 1);
        beat(t, e - t, IN_TAIKO, "X--X--X-X--X--xx", 0.5f, 0.50f, 0.25f, 0, 60);
        if (k == 2) beat(t, e - t, IN_ANVIL, "X--X--X-", 1, 0.8f, 0.5f, 0, 84);
        if (k == 1) { pad(IN_CHOIR, 68, 4, 0.66f, 0); pad(IN_MEN, 52, 3, 0.5f, 0); pad(IN_ORGAN, 55, 4, 0.55f, top ? 0 : 1); }
        else if (k == 0) { hits(IN_MEN, 48, 3, "X--x--x-", 1, top ? 0.8f : 0.55f, 0.15f, 0); if (top) hits(IN_CHOIR, 63, 4, "X--x--x-", 1, 0.62f, -0.15f, 0); pad(IN_ORGAN, 55, 3, 0.35f, 1); }
        else { hits(IN_BONES, 43, 4, "X..X..X.", 1, 0.8f, 0.35f, 0); hits(IN_BRASS, 60, 3, "X--X--X-", 1, 0.55f, 0.45f, top ? 0 : 1); hits(IN_MEN, 48, 3, "X..X..X.", 1, 0.85f, 0.2f, 0); pad(IN_ORGAN, 48, 4, 0.55f, 0); }
        arp(IN_TREM, 60, k == 1 ? "0123432101234321" : "0201020302010203", 0.5f, 0.62f, -0.45f, 0); arp(IN_TREM, 72, "210-210-210-2101", 0.5f, 0.45f, -0.55f, 2);
        for (float b = t; b < e; b += 32) put_ev(b, 16, 48, IN_TOLL, 0.55f, 0.1f, 0);
        put_ev(t, 16, 60, IN_GONG, 0.6f, -0.3f, 0);
        if (k == 0) { mel(t, IN_HORN, 1.0f, -0.3f, 0, -12, MA); mel(t, IN_BONES, 0.75f, 0.35f, 0, -12, MA); if (s) { mel(t, IN_VIOLIN, 0.85f, -0.4f, 0, 0, MA); mel(t, IN_BRASS, 0.85f, 0.3f, 0, 0, MA); } else mel(t, IN_VIOLIN, 0.7f, -0.4f, 1, 0, MA); if (s == 6) { mel(t, IN_VIOLIN, 0.8f, -0.5f, 0, 12, MA); mel(t, IN_CHOIR, 0.7f, 0, 0, 0, MA); mel_under(t, IN_BRASS, 0.65f, 0.4f, 0, 0, MA); } }
        if (k == 1) { mel(t, IN_VIOLIN, 1.0f, -0.35f, 0, 0, MB); mel(t, IN_HORN, 1.0f, -0.2f, 0, -12, MB); mel(t, IN_BRASS, top ? 0.85f : 0.6f, 0.3f, top ? 0 : 2, 0, MB); if (top) { mel(t, IN_VIOLIN, 0.7f, -0.5f, 0, 12, MB); mel_under(t, IN_BRASS, 0.6f, 0.4f, 0, 0, MB); } }
        if (k == 2) { mel(t, IN_CHOIR, 1.0f, 0, 0, 0, "c5:3 c5:1 g4:4 ab4:3 ab4:1 f4:4 c5:3 c5:1 eb5:4 d5:3 f5:1 b4:4"); mel(t, IN_CHOIR, 0.7f, 0, 0, 12, "c5:3 c5:1 g4:4 ab4:3 ab4:1 f4:4 c5:3 c5:1 eb5:4 d5:3 f5:1 b4:4"); for (int i = 0; i < 4; i++) rush(t + i * 8 + 4, 4, IN_VIOLIN, 60 + i * 3, 79 + i * 3, "cdebfgabb", 0.62f, -0.45f, 0); }
        beat(t, e - t, IN_GRAN, "x-x-x-x-x-x-x-x-", 0.5f, 0.4f, 0, 2, 60); beat(t, e - t, IN_TIMP, "X-x-----X-x-----", 0.5f, 0.6f, 0, 3, 36); arp(IN_TREM, 84, "0000111100001111", 0.25f, 0.32f, 0, 3);
        t = e;
    }
    key = 0; e = chords(t, "Ab:4 G:4 "); tutti(t, 1, 44, 0); tutti(t + 4, 1, 43, 0); hits(IN_BRASS, 60, 3, "X..-", 1, 0.8f, 0.3f, 0); hits(IN_BONES, 43, 4, "X..-", 1, 0.95f, 0.35f, 0); hits(IN_CHOIR, 63, 4, "X..-", 1, 0.8f, 0, 0); bassline(IN_BASS, 28, "r..-", 1, 1, 0); roll(t + 5, 3, IN_TIMP, 43, 0.3f, 0.9f, 0, 0); swell(e, 3, 0.8f, 0);
    song_end(e, 32);
}
/* ---------- the opening: the realm itself ---------- */
static void write_title(void) {
    static const char T1[] = "d5:6 e5:1 f#5:1 e5:4 a4:2 a5:2 b5:3 a5:1 f#5:2 d5:2 g5:6 f#5:1 g5:1 a5:4 d5:2 f#5:2 b5:3 a5:1 g5:2 d5:2 e5:4 g5:2 f#5:2 e5:6 a4:2",
                      T2[] = "d5:6 e5:1 f#5:1 e5:4 a5:2 c#6:2 d6:5 c#6:1 b5:1 a5:1 b5:4 g5:2 b5:2 a5:4 b5:4 g5:4 c#6:4 d6:14 -:2",
                      TB[] = "d6:6 c6:1 bb5:1 c6:4 a5:4 bb5:6 a5:1 g5:1 a5:4 f#5:4 d6:4 f6:4 e6:6 d6:1 c6:1 d6:8 c#6:4 e6:4",
                      C1[] = "D:8 A/C#:8 Bm:8 G:8 D/F#:8 G:8 Em:8 A:8 ", C2[] = "D:8 A/C#:8 Bm:8 G:8 D/F#:4 G:4 Em:4 A:4 D:16 ", CB[] = "Bb:8 F/A:8 Gm:8 D:8 Bb:8 C:8 Dsus2:8 A:8 ";
    song(MU_TITLE, 84, 0.95f, 1);
    float t = 0, e = chords(0, "D:8 C/D:8 G/D:8 A:8 ");
    pad(IN_DRONE, 45, 2, 0.6f, 0); pad(IN_STRINGS, 66, 4, 0.34f, 0); bassline(IN_BASS, 26, "r.......", 1, 0.5f, 0); arp(IN_HARP, 50, "01234543", 1, 0.45f, -0.35f, 0);
    mel(0, IN_HORN, 0.85f, -0.3f, 0, 0, "a3:2 d4:4 e4:2 g4:5 f#4:1 e4:2 d4:3 g4:1 b4:4 a4:8"); put_ev(0, 16, 60, IN_GONG, 0.35f, 0.2f, 0); roll(26, 6, IN_TIMP, 45, 0.08f, 0.6f, 0, 0); swell(32, 6, 0.6f, 0);
    t = e;
    for (int s = 0; s < 6; s++) {
        static const char *const cs[6] = {C1, C2, CB, C1, C2, CB}, *const ms[6] = {T1, T2, TB, T1, T2, TB};
        int full = s >= 2, all = s == 3 || s == 4;
        if (s == 3) key = 2;
        if (s == 5) key = 0;
        e = chords(t, cs[s]);
        pad(IN_STRINGS, 66, 4, s ? 0.55f : 0.40f, 0); bassline(IN_BASS, 28, full ? "r...5..." : "r.......", 1, 0.70f, 0);
        arp(IN_HARP, 50, "0123454321234321", 0.5f, all ? 0.42f : 0.5f, -0.4f, 0);
        if (s) pad(IN_HORN, 57, 3, 0.36f, 0);
        if (full) { arp(IN_TREM, 62, "0121012101210121", 0.5f, 0.50f, -0.45f, 0); pad(IN_CHOIR, 69, 4, all ? 0.70f : 0.5f, 0); pad(IN_MEN, 53, 3, 0.45f, 0); pad(IN_BONES, 50, 3, 0.50f, 0); bassline(IN_TIMP, 38, "r.....rr", 1, 0.62f, 0); beat(t, e - t, IN_GRAN, "X-------", 1, 0.55f, 0, 0, 60); }
        if (all) { bassline(IN_LOWS, 38, "r-rrr-r8", 0.5f, 0.62f, 0); beat(t, e - t, IN_SNARE, "x-ooo-x-o-ooX-oo", 0.5f, 0.30f, 0.15f, 0, 60); hits(IN_STAB, 50, 3, "X..x..x.", 1, 0.40f, 0.35f, 0); }
        if (s) { swell(t, 6, full ? 0.9f : 0.5f, 0); roll(t - 4, 4, IN_TIMP, 45, 0.1f, full ? 0.85f : 0.4f, 0, 0); if (full) { tutti(t, 0.95f, 38, 0); put_ev(t + 32, 8, 60, IN_CRASH, 0.5f, 0.3f, 0); rush(t - 2, 2, IN_VIOLIN, 64, 81, "def#gabc#", 0.7f, -0.3f, 0); } }
        if (s == 0) { mel(t, IN_HORN, 0.95f, -0.3f, 0, -12, T1); mel(t + 32, IN_CELLO, 0.6f, 0.3f, 0, -12, "a5:4 d5:2 f#5:2 b5:3 a5:1 g5:2 d5:2 e5:4 g5:2 f#5:2 e5:6 a4:2"); }
        if (s == 1) { mel(t, IN_VIOLIN, 0.95f, -0.35f, 0, 0, T2); mel(t, IN_CELLO, 0.8f, 0.3f, 0, -12, T2); mel(t, IN_FLUTE, 0.35f, -0.2f, 0, 12, T2); }
        if (s == 2 || s == 5) { mel(t, IN_HORN, 1.0f, -0.3f, 0, -12, TB); mel(t, IN_VIOLIN, 0.95f, -0.4f, 0, 0, TB); if (s == 2) mel(t + 32, IN_BRASS, 0.75f, 0.3f, 0, 0, "d6:4 f6:4 e6:6 d6:1 c6:1 d6:8 c#6:4 e6:4"); }
        if (all) { mel(t, IN_BRASS, 1.0f, 0.3f, 0, 0, ms[s]); mel_under(t, IN_BRASS, 0.68f, 0.4f, 0, 0, ms[s]); mel(t, IN_VIOLIN, 0.95f, -0.4f, 0, 12, ms[s]); mel(t, IN_HORN, 0.95f, -0.25f, 0, -12, ms[s]); mel(t, IN_CHOIR, 0.6f, 0, 0, 0, ms[s]); }
        t = e;
    }
    song_end(t, 32);
}
/* ---------- the wide lands: hoofbeats, and a horn a long way off ---------- */
static void write_down(void) {
    static const char CA[] = "Em:6 G:6 D:6 A:6 C:6 G:6 Am7:6 Bsus4:3 B:3 ", CA2[] = "Em:6 G:6 D:6 A:6 C:6 D:6 Em:6 Em:6 ", CB[] = "C:6 D:6 G:6 Em:6 C:6 D:6 Bm:6 B7:6 ", CC[] = "G:6 D/F#:6 Em:6 C:6 G:6 D:6 C:6 D:6 ", CI[] = "Em:6 Em/D:6 Cmaj7:6 D:6 ";
    static const char MA[] = "e5:2 b4:1 e5:2 f#5:1 g5:3 b5:2 a5:1 f#5:3 d5:2 f#5:1 a5:6 g5:2 e5:1 c5:2 e5:1 g5:3 d5:3 e5:2 g5:1 c6:2 b5:1 b5:3 a5:2 f#5:1",
                      MA2[] = "e5:2 b4:1 e5:2 f#5:1 g5:3 b5:2 a5:1 f#5:3 d5:2 f#5:1 a5:6 g5:2 a5:1 b5:2 c6:1 b5:2 a5:1 f#5:3 e5:9 -:3",
                      MB[] = "e5:3 g5:2 c6:1 b5:2 a5:1 d5:3 b5:4 d6:2 e6:6 e6:2 d6:1 c6:2 g5:1 a5:2 b5:1 a5:2 f#5:1 b5:6 a5:3 d#5:3",
                      MC[] = "b5:4 d6:2 a5:4 d6:2 g5:4 b5:2 e6:6 d6:3 b5:2 g5:1 a5:3 f#5:2 d5:1 e5:3 g5:3 f#5:2 e5:1 d5:3";
    song(MU_DOWN, 176, 0.82f, 1);
    float e = chords(0, CI), t = 0;
    bassline(IN_PIZZ, 40, "r--r-r", 1, 0.6f, 0); pad(IN_STRINGS, 64, 3, 0.26f, 0); beat(0, e, IN_TAIKO, "x--o-o", 1, 0.34f, -0.1f, 0, 60);
    mel(0, IN_HORN, 0.66f, -0.35f, 0, 0, "b3:3 e4:3 g4:6 e4:3 g4:3 f#4:6"); swell(24, 4, 0.5f, 0); roll(21, 3, IN_TIMP, 40, 0.1f, 0.5f, 0, 0);
    t = e;
    static const char *const cs[8] = {CA, CA2, CB, CA2, CC, CC, CB, CA2}, *const ms[8] = {MA, MA2, MB, MA2, MC, MC, MB, MA2};
    static const u8 lead[8] = {IN_FLUTE, IN_VIOLIN, IN_HORN, IN_VIOLIN, IN_CELLO, IN_VIOLIN, IN_HORN, IN_BRASS};
    for (int s = 0; s < 8; s++) {
        if (s == 5) key = 0;
        e = chords(t, cs[s]);
        int full = s == 2 || s == 3 || s >= 5, wide = s == 4 || s == 5;
        /* the horse, or what passes for one here: low strings and small drums, two and two */
        arp(IN_LOWS, 40, "0-00-1", 1, full ? 0.60f : 0.42f, 0.25f, 0);
        bassline(IN_BASS, 28, full ? "r..r.5" : "r..r..", 1, 0.66f, 0);
        beat(t, e - t, IN_TAIKO, full ? "X-xo-xx-xo-x" : "x--o-o", 1, full ? 0.46f : 0.32f, -0.1f, 0, 60);
        if (full) beat(t, e - t, IN_SNARE, "o-oX-oo-oXoo", 1, 0.26f, 0.15f, 0, 60);
        arp(IN_HARP, 55, "024342", 1, 0.40f, -0.4f, 0);
        if (s) arp(IN_TREM, 64, full ? "210210" : "2--1--", 1, full ? 0.46f : 0.34f, -0.45f, 0);
        pad(IN_STRINGS, 66, 4, full ? 0.48f : 0.32f, 0);
        if (full) { pad(IN_HORN, 55, 3, 0.34f, 0); pad(IN_CHOIR, 69, 3, wide ? 0.50f : 0.36f, 0); hits(IN_STAB, 52, 3, "x--x-x", 1, 0.30f, 0.35f, 0); }
        bassline(IN_TIMP, 40, full ? "r....5" : "r.....", 1, full ? 0.5f : 0.28f, 0);
        if (s) { swell(t, 5, full ? 0.85f : 0.4f, 0); if (full) { tutti(t, 0.7f, 40, 0); rush(t - 2, 2, IN_VIOLIN, 67, 83, "ef#gabcd", 0.55f, -0.3f, 0); } }
        mel(t, lead[s], s ? 0.86f : 0.80f, 0.05f, 0, lead[s] == IN_HORN || lead[s] == IN_CELLO ? -12 : 0, ms[s]);
        if (s == 1) mel(t, IN_OBOE, 0.42f, 0.35f, 0, 0, "b4:6 d5:6 a4:6 c#5:6 e5:6 a4:6 g4:12");
        if (s == 2 || s == 6) mel(t, IN_VIOLIN, 0.70f, -0.35f, 0, 0, MB);
        if (s == 3) { mel(t, IN_HORN, 0.72f, -0.3f, 0, -12, MA2); mel(t, IN_FLUTE, 0.42f, 0.4f, 0, 12, MA2); }
        if (s == 5) { mel(t, IN_HORN, 0.8f, -0.3f, 0, -12, MC); mel(t, IN_VIOLIN, 0.6f, 0.35f, 0, 12, MC); mel_under(t, IN_BRASS, 0.45f, 0.4f, 0, 0, MC); }
        if (s == 6) mel(t, IN_BRASS, 0.62f, 0.3f, 0, 0, MB);
        if (s == 7) { mel(t, IN_VIOLIN, 0.8f, -0.3f, 0, 12, MA2); mel(t, IN_HORN, 0.8f, -0.25f, 0, -12, MA2); mel_under(t, IN_BRASS, 0.55f, 0.4f, 0, 0, MA2); }
        t = e;
    }
    song_end(t, 24);
}
/* ---------- above it all: one long line, and everyone who can carry it ---------- */
/* snow, and a light a long way off: few notes at first, and room round each */
static void write_fell(void) {
    static const char CI[] = "Bm:8 Gmaj7:8 ", CA[] = "Bm:8 G:8 D:8 A:8 Bm:8 G:8 Em7:8 F#sus4:4 F#:4 ", CB[] = "G:8 A:8 D/F#:8 Bm:8 G:8 A:8 Bm:8 Bm:8 ", CC[] = "D:8 A/C#:8 Bm:8 F#m:8 G:8 D/F#:8 Em7:8 A:8 ", CD[] = "G:8 A:8 F#m:8 Bm:8 Em7:8 F#:8 Bm:8 Bm:8 ";
    static const char MA[] = "f#5:6 e5:1 d5:1 b4:8 a4:4 d5:2 f#5:2 e5:8 f#5:6 g5:1 f#5:1 d5:4 b4:4 g4:4 b4:2 e5:2 c#5:4 a#4:4",
                      MB[] = "b5:4 a5:2 g5:2 a5:6 e5:2 f#5:4 a5:2 d6:2 b5:8 b5:4 a5:2 g5:2 c#6:6 a5:2 b5:12 -:4",
                      MC[] = "f#5:3 g5:1 a5:4 e5:6 a5:2 d6:3 c#6:1 b5:4 a5:6 f#5:2 b5:3 a5:1 g5:4 a5:3 g5:1 f#5:4 g5:4 b5:4 a5:8",
                      MD[] = "d6:4 b5:2 g5:2 c#6:4 a5:4 a5:4 c#6:2 f#5:2 b5:8 g5:4 b5:2 e6:2 c#6:4 a#5:4 b5:12 -:4";
    song(MU_FELL, 84, 0.80f, 1);
    float e = chords(0, CI), t;
    arp(IN_CELESTA, 71, "0.2.1.3.", 1, 0.42f, 0.3f, 0); pad(IN_TREM, 71, 3, 0.18f, 0); pad(IN_CHOIR, 66, 3, 0.20f, 0);
    t = e;
    static const char *const cs[7] = {CA, CA, CB, CC, CA, CC, CD}, *const ms[7] = {MA, MA, MB, MC, MA, MC, MD};
    static const u8 lead[7] = {IN_OCARINA, IN_VIOLIN, IN_CELLO, IN_VIOLIN, IN_OBOE, IN_BRASS, IN_VIOLIN};
    for (int s = 0; s < 7; s++) {
        e = chords(t, cs[s]);
        int full = s == 3 || s >= 5, bare = s == 0 || s == 4;
        arp(IN_CELESTA, 71, bare ? "0...2.1." : "0.2.3.1.", 1, 0.32f, 0.35f, 0);
        arp(IN_HARP, 50, full ? "01234321" : "0.2.3.2.", 1, bare ? 0.30f : 0.42f, -0.35f, 0);
        pad(IN_STRINGS, 62, 4, full ? 0.52f : bare ? 0.24f : 0.38f, 0); pad(IN_CHOIR, 66, 3, full ? 0.50f : bare ? 0.16f : 0.30f, 0);
        if (!bare) bassline(IN_BASS, 28, full ? "r...r.5." : "r.......", 1, 0.58f, 0);
        if (full) { pad(IN_HORN, 54, 3, 0.36f, 0); arp(IN_TREM, 66, "20212021", 1, 0.32f, 0.4f, 0); bassline(IN_TIMP, 35, "r.....rr", 1, 0.42f, 0); beat(t, e - t, IN_TAIKO, "X.....x.", 1, 0.36f, -0.1f, 0, 60); tutti(t, 0.7f, 35, 0); }
        swell(t, 6, full ? 0.8f : 0.3f, 0);
        mel(t, lead[s], bare ? 0.70f : 0.84f, 0.05f, 0, lead[s] == IN_CELLO ? -12 : 0, ms[s]);
        if (s == 1) mel(t, IN_CELLO, 0.44f, -0.35f, 0, -12, "b4:8 d5:8 f#5:8 c#5:8 d5:8 b4:8 g4:8 b4:4 a#4:4");
        if (s == 2) mel(t, IN_FLUTE, 0.40f, 0.35f, 0, 0, MB);
        if (s == 3) mel(t, IN_HORN, 0.66f, -0.3f, 0, -12, MC);
        if (s == 5) { mel(t, IN_VIOLIN, 0.78f, -0.35f, 0, 12, MC); mel(t, IN_HORN, 0.74f, -0.25f, 0, -12, MC); }
        if (s == 6) { mel(t, IN_HORN, 0.74f, -0.3f, 0, -12, MD); mel(t, IN_FLUTE, 0.40f, 0.4f, 0, 0, MD); mel_under(t, IN_BRASS, 0.42f, 0.3f, 0, 0, MD); }
        t = e;
    }
    song_end(t, 16);
}
static void write_sky(void) {
    static const char CI[] = "D:8 G/D:8 ", CA[] = "D:8 A/C#:8 Bm:8 G:8 D/F#:8 G:8 Em7:8 Asus4:4 A:4 ", CB[] = "Bm:8 G:8 D:8 A:8 Bm:8 G:8 Em7:8 A:8 ", CC[] = "G:8 A:8 F#m:8 Bm:8 G:8 A:8 D:8 D:8 ";
    static const char MA[] = "a4:3 d5:1 f#5:4 e5:3 c#5:1 e5:4 d5:3 f#5:1 b5:4 b5:2 a5:2 g5:4 a5:6 d5:2 g5:3 b5:1 d6:4 b5:3 a5:1 g5:4 e5:4 a5:4",
                      MB[] = "d6:6 c#6:1 b5:1 b5:4 g5:4 a5:6 f#5:2 e5:8 d6:6 c#6:1 d6:1 e6:4 d6:4 b5:6 g5:2 a5:8",
                      MC[] = "b5:3 a5:1 b5:2 d6:2 c#6:4 a5:4 a5:3 f#5:1 a5:2 c#6:2 b5:8 b5:3 a5:1 b5:2 d6:2 e6:4 c#6:4 d6:12 -:4";
    song(MU_SKY, 116, 0.80f, 1);
    float e = chords(0, CI), t;
    arp(IN_HARP, 57, "01234321", 1, 0.5f, -0.3f, 0); pad(IN_STRINGS, 64, 4, 0.34f, 0); pad(IN_CHOIR, 69, 3, 0.26f, 0); swell(8, 8, 0.7f, 0); roll(13, 3, IN_TIMP, 38, 0.1f, 0.6f, 0, 0); rush(14, 2, IN_VIOLIN, 69, 86, "def#gabc#", 0.6f, -0.3f, 0);
    t = e;
    static const char *const cs[6] = {CA, CA, CB, CC, CA, CC}, *const ms[6] = {MA, MA, MB, MC, MA, MC};
    static const u8 lead[6] = {IN_HORN, IN_VIOLIN, IN_FLUTE, IN_VIOLIN, IN_CELLO, IN_BRASS};
    for (int s = 0; s < 6; s++) {
        e = chords(t, cs[s]);
        int full = s == 1 || s == 3 || s == 5, low = s == 2 || s == 4;
        arp(IN_HARP, 57, "02413142", 1, 0.38f, -0.4f, 0);
        arp(IN_TREM, 66, full ? "20212021" : "2---1---", 1, full ? 0.44f : 0.3f, 0.4f, 0);
        bassline(IN_BASS, 28, full ? "r..rr.5." : "r...5...", 1, 0.64f, 0); if (!low) bassline(IN_LOWS, 40, "r.rrr.rr", 1, full ? 0.44f : 0.3f, 0);
        pad(IN_STRINGS, 66, 4, full ? 0.54f : 0.40f, 0); pad(IN_CHOIR, 69, 3, full ? 0.50f : 0.28f, 0);
        if (full) { pad(IN_HORN, 55, 3, 0.36f, 0); bassline(IN_TIMP, 38, "r.....rr", 1, 0.46f, 0); beat(t, e - t, IN_TAIKO, "X...x.xx", 1, 0.40f, -0.1f, 0, 60); beat(t, e - t, IN_SNARE, "o.ooX.oo", 1, 0.2f, 0.15f, 0, 60); tutti(t, 0.75f, 38, 0); }
        else if (!low) beat(t, e - t, IN_TAIKO, "x.....o.", 1, 0.3f, -0.1f, 0, 60);
        swell(t, 6, full ? 0.9f : 0.4f, 0); rush(t - 2, 2, IN_VIOLIN, 69, 86, "def#gabc#", full ? 0.55f : 0.3f, -0.3f, 0);
        mel(t, lead[s], 0.86f, 0.05f, 0, lead[s] == IN_HORN || lead[s] == IN_CELLO ? -12 : 0, ms[s]);
        if (s == 1) { mel(t, IN_HORN, 0.62f, -0.3f, 0, -12, MA); mel(t, IN_FLUTE, 0.36f, 0.4f, 0, 12, MA); }
        if (s == 2) mel(t, IN_OBOE, 0.42f, 0.35f, 0, 0, "f#5:8 d5:8 f#5:8 c#5:8 f#5:8 g5:8 g5:8 e5:8");
        if (s == 3) { mel(t, IN_BRASS, 0.52f, 0.3f, 0, 0, MC); mel(t, IN_HORN, 0.72f, -0.3f, 0, -12, MC); }
        if (s == 5) { mel(t, IN_VIOLIN, 0.84f, -0.35f, 0, 12, MC); mel(t, IN_HORN, 0.8f, -0.25f, 0, -12, MC); }
        t = e;
    }
    song_end(t, 16);
}
/* ---------- short ones ---------- */
static void write_short(void) {
    float t;
    song(MU_WIN, 132, 0.90f, 0);                        /* the road song's first steps, proud */
    t = chords(0, "D:4 C:2 G:2 D:8 ");
    mel(0, IN_BRASS, 0.85f, 0, 0, 0, "d5:1.5 e5:0.5 f#5:1 a5:1 g5:1 e5:1 b5:2 a5:7"); mel(0, IN_HORN, 0.7f, -0.3f, 0, -12, "f#5:1.5 g5:0.5 a5:1 d6:1 c6:1 g5:1 d6:2 d6:7"); mel(0, IN_VIOLIN, 0.5f, 0.3f, 0, 12, "d5:1.5 e5:0.5 f#5:1 a5:1 g5:1 e5:1 b5:2 a5:7");
    mel_under(0, IN_BRASS, 0.6f, 0.4f, 0, 0, "d5:1.5 e5:0.5 f#5:1 a5:1 g5:1 e5:1 b5:2 a5:7"); pad(IN_STRINGS, 62, 4, 0.55f, 0); pad(IN_CHOIR, 69, 4, 0.55f, 0); hits(IN_BONES, 50, 3, "X.", 1, 0.55f, 0.35f, 0); bassline(IN_BASS, 28, "r.5.", 1, 0.8f, 0);
    tutti(0, 0.8f, 38, 0); beat(0, 6, IN_SNARE, "X-xxX-xx", 0.5f, 0.4f, 0.1f, 0, 60); roll(5.5f, 2.5f, IN_TIMP, 43, 0.2f, 0.9f, 0, 0); roll(6, 2, IN_SNARE, 60, 0.2f, 0.55f, 0.1f, 0); swell(8, 3, 0.8f, 0); tutti(8, 1, 38, 0); arp(IN_HARP, 62, "0123456789", 0.25f, 0.4f, -0.4f, 0);
    song_end(t, 0);
    song(MU_TRIUMPH, 126, 1.0f, 0);                     /* for the great ones */
    t = chords(0, "D:8 C:4 G:4 Bb:4 C:4 D:16 ");
    mel(0, IN_BRASS, 0.95f, 0, 0, 0, "a4:1 d5:2 e5:1 f#5:2 a5:2 g5:3 e5:1 b5:4 bb5:2 d6:2 c6:3 e6:1 d6:1 a5:1 f#5:1 a5:1 d6:12"); mel(0, IN_VIOLIN, 0.7f, 0.3f, 0, 12, "a4:1 d5:2 e5:1 f#5:2 a5:2 g5:3 e5:1 b5:4 bb5:2 d6:2 c6:3 e6:1 d6:1 a5:1 f#5:1 a5:1 d6:12"); mel(0, IN_HORN, 0.8f, -0.3f, 0, 0, "f#4:4 a4:4 c5:4 d5:4 d5:4 e5:4 f#5:16");
    mel_under(0, IN_BRASS, 0.7f, 0.4f, 0, 0, "a4:1 d5:2 e5:1 f#5:2 a5:2 g5:3 e5:1 b5:4 bb5:2 d6:2 c6:3 e6:1 d6:1 a5:1 f#5:1 a5:1 d6:12");
    pad(IN_CHOIR, 69, 4, 0.80f, 0); pad(IN_MEN, 53, 3, 0.6f, 0); pad(IN_STRINGS, 62, 4, 0.65f, 0); pad(IN_BONES, 48, 4, 0.65f, 0); pad(IN_ORGAN, 55, 4, 0.5f, 0); bassline(IN_BASS, 28, "r...", 1, 0.95f, 0); bassline(IN_LOWS, 38, "r-rr", 0.5f, 0.7f, 0);
    beat(0, 24, IN_TAIKO, "X-xxX-X-", 0.5f, 0.6f, 0, 0, 60); beat(0, 24, IN_SNARE, "X--xX-xx", 0.5f, 0.42f, 0.1f, 0, 60);
    tutti(0, 1, 38, 0); tutti(8, 0.9f, 36, 0); tutti(16, 0.9f, 46, 0); tutti(24, 1, 38, 0); tutti(32, 0.8f, 38, 0); roll(20, 4, IN_TIMP, 45, 0.2f, 1, 0, 0); swell(24, 5, 1, 0); roll(27, 5, IN_TIMP, 38, 0.15f, 0.8f, 0, 0); swell(32, 4, 0.7f, 0); rush(22, 2, IN_VIOLIN, 62, 86, "def#gabc#", 0.8f, -0.4f, 0);
    arp(IN_HARP, 50, "0123456789", 0.25f, 0.4f, -0.4f, 0);
    song_end(t, 0);
    song(MU_LEVEL, 138, 0.95f, 0);
    t = chords(0, "G:2 A:2 Bm:2 D:8 ");
    arp(IN_HARP, 55, "02468642", 0.25f, 0.6f, -0.3f, 0); mel(0, IN_CELESTA, 0.7f, 0.2f, 0, 12, "g5:0.5 b5:0.5 d6:1 a5:0.5 c#6:0.5 e6:1 b5:0.5 d6:0.5 f#6:1 a6:6"); mel(0, IN_HORN, 0.75f, -0.1f, 0, 0, "d4:2 e4:2 f#4:2 a4:6"); pad(IN_STRINGS, 66, 4, 0.55f, 0); pad(IN_CHOIR, 69, 3, 0.4f, 0); swell(6, 4, 0.8f, 0); roll(3, 3, IN_TIMP, 45, 0.15f, 0.7f, 0, 0); tutti(6, 0.75f, 38, 0); mel(0, IN_BRASS, 0.7f, 0.3f, 0, 0, "g4:2 a4:2 b4:2 d5:6"); bassline(IN_BASS, 38, "r.", 1, 0.6f, 0);
    song_end(t, 0);
    song(MU_LOST, 60, 0.95f, 0);                        /* the night song's shadow */
    t = chords(0, "Bm:8 Gmaj7:4 Em:4 F#sus4:4 F#:4 Bm:12 ");
    mel(0, IN_CELLO, 0.8f, 0, 0, 0, "f#4:3 b3:1 d4:4 b3:3 a3:1 g3:4 b3:3 c#4:1 a#3:4 b3:12"); mel(0, IN_OCARINA, 0.4f, 0.3f, 0, 12, "-:4 f#5:4 d5:4 b4:4 c#5:4 a#4:4 b4:12"); pad(IN_STRINGS, 57, 4, 0.46f, 0); pad(IN_CHOIR, 64, 3, 0.36f, 0); bassline(IN_BASS, 28, "r.......", 1, 0.5f, 0); arp(IN_HARP, 47, "02134-3-", 1, 0.5f, -0.3f, 0); put_ev(0, 16, 47, IN_TOLL, 0.5f, 0, 0); put_ev(24, 16, 35, IN_TOLL, 0.5f, 0, 0);
    song_end(t, 0);
}

/* ---------- playing it ---------- */
static int mu_now, mu_on = 1, mu_sting;                 /* mu_on: 0 off, 1 full, 2 half, 3 low */
static int mu_steady;                                   /* a story is being told: no pauses */
#define NVOLUMES 4
static const char *const VOLUME[NVOLUMES] = {"Off", "Full", "Half", "Low"};
static float mu_sting_t;
static SDL_atomic_t mu_written;
static int music_write(void *u) {                       /* on its own thread: it takes a moment on a handheld */
    (void)u;
    make_waves(); make_sections(); write_title(); write_town(); write_fen(); write_night(); write_toll(); write_fight(); write_boss(); write_short(); write_down(); write_sky(); write_fell();
    SDL_AtomicSet(&mu_written, 1);
    return 0;
}
static void sound_lock(int on) { if (!eg_audio) return; if (on) SDL_LockAudioDevice(eg_audio); else SDL_UnlockAudioDevice(eg_audio); }
static void music_start(void) {
    eg_music = synth_cb;
    if (eg.script) { music_write(NULL); return; }
    SDL_Thread *t = SDL_CreateThread(music_write, "music", NULL);
    if (t) SDL_DetachThread(t); else music_write(NULL);
}
static void deck_play(int k, float up, int again) { Deck *d = &decks[k]; if (!d->on) { d->on = 1; d->gain = up < 0.05f ? 1 : 0; if (again) { d->pos = 0; d->i = 0; } } d->goal = 1; d->up = up; }
static void music_layers(int mask) { syn_mask = mask | 1; }
static void stinger(int k) {
    static const u8 s[] = {MU_LEVEL, MU_WIN, MU_TRIUMPH, MU_LOST};
    if (!mu_on || !syn_ready) return;
    k = s[k];
    if (mu_sting && mu_sting_t > 0.4f && k == MU_WIN) return;          /* a greater one is still sounding */
    sound_lock(1);
    if (mu_sting) { decks[mu_sting].goal = 0; decks[mu_sting].down = 0.15f; }
    decks[k].on = 0; deck_play(k, 0.01f, 1);
    sound_lock(0);
    mu_sting = k; mu_sting_t = songs[k].end / songs[k].bps * 0.94f;
}
/* Out in the world the music comes and goes: a good minute of it, then about as
 * long with only the wind and the birds. It goes on where it left off, so the
 * next stretch is another part of the piece. */
static int resting;
static int with_rests(int t) {
    static float left;
    static int tune;
    if (mu_steady || !(t == MU_TOWN || t == MU_FEN || t == MU_NIGHT || t == MU_TOLL || t >= MU_DOWN)) { resting = resting && t != MU_TITLE; return t; }
    if (t != tune) { tune = t; resting = 0; left = 70 + eg_rand() * 30; }
    if ((left -= eg.dt) <= 0) { resting = !resting; left = resting ? 50 + eg_rand() * 40 : 70 + eg_rand() * 30; }
    return resting ? MU_NONE : t;
}
/* once a frame: what should be heard now */
static void music(int t) {
    static int was_ready;
    if (!syn_ready) { if (!SDL_AtomicGet(&mu_written)) return; sound_lock(1); syn_ready = 1; sound_lock(0); }
    static const float LOUD[NVOLUMES] = {1, 1, 0.5f, 0.22f};
    syn_music = LOUD[mu_on];
    t = mu_on ? with_rests(t) : MU_NONE;
    if (mu_sting) { mu_sting_t -= eg.dt; if (mu_sting_t <= 0 || !mu_on || ((t == MU_FIGHT || t == MU_BOSS) && mu_sting != MU_LEVEL)) { sound_lock(1); decks[mu_sting].goal = 0; decks[mu_sting].down = 1.2f; sound_lock(0); mu_sting = 0; was_ready = 0; } }
    int hush = mu_sting != 0, st = t * 2 + hush;
    if (st == mu_now && was_ready) return;
    was_ready = 1;
    int old = mu_now / 2, war = t == MU_FIGHT || t == MU_BOSS;
    mu_now = st;
    sound_lock(1);
    for (int k = 1; k < NTUNES; k++) if ((k != t || hush) && (k < MU_WIN || k > MU_LOST)) { decks[k].goal = 0; decks[k].down = war || hush ? 0.35f : resting ? 6 : 1.6f; }
    if (t && !hush) deck_play(t, war ? 0.01f : old == MU_FIGHT || old == MU_BOSS ? 1.5f : 2.2f, war);
    if (t && hush && mu_sting == MU_LEVEL) { decks[t].goal = 0.22f; if (!decks[t].on) deck_play(t, 1, war); }
    sound_lock(0);
}

/* ---------- the noises ---------- */
/* the world itself: wind, a dove, an owl at night, drips below ground. All of it low and a way off */
static void world_sounds(int below, int by_night, float dt) {
    static float wind = 2, call = 6;
    float v = below ? 0.14f : 0.24f, pan = eg_rand() * 1.6f - 0.8f;
    wind -= dt; call -= dt;
    if (wind > 0 && call > 0) return;
    sound_lock(1);
    if (wind <= 0) { wind = 2.5f + eg_rand() * 4; float f = below ? 110 : 200 + eg_rand() * 160; grain_add(G_NOISE, f, f * (0.8f + eg_rand() * 0.7f), 5 + eg_rand() * 3, 2.2f, v * (0.6f + eg_rand()), 0.5f, pan * 0.6f, 0); if (!below && eg_rand() < 0.5f) grain_add(G_NOISE, 1100, 700, 2.6f, 1, 0.022f, 0.8f, pan, 1); }
    if (call <= 0) {
        call = 9 + eg_rand() * 14;
        float q = 0.06f + eg_rand() * 0.04f;
        if (below) { grain_add(G_TONE, 640, 380, 0.10f, 0.004f, q * 1.5f, 1, pan, 0); if (eg_rand() < 0.5f) grain_add(G_TONE, 560, 350, 0.10f, 0.004f, q, 1, pan, 0.4f); }
        else if (by_night) { grain_add(G_TONE, 345, 330, 0.30f, 0.06f, q, 1, pan, 0); grain_add(G_TONE, 350, 300, 0.75f, 0.10f, q, 1, pan, 0.5f); }
        else { grain_add(G_TONE, 430, 470, 0.28f, 0.07f, q, 1, pan, 0); grain_add(G_TONE, 520, 455, 0.55f, 0.08f, q * 1.2f, 1, pan, 0.32f); grain_add(G_TONE, 440, 425, 0.34f, 0.07f, q, 1, pan, 0.95f); grain_add(G_TONE, 440, 420, 0.34f, 0.07f, q * 0.8f, 1, pan, 1.4f); }
    }
    sound_lock(0);
}

static void sfx(int k, float v, float pan, float wait) {
    float d = wait > 0 ? wait : 0, j = 0.94f + eg_rand() * 0.12f;
    if (v <= 0.02f) return;
#define N(f0, f1, dur, atk, vol, q) grain_add(G_NOISE, (f0) * j, (f1) * j, dur, atk, (vol) * v, q, pan, d)
#define T(f0, f1, dur, atk, vol) grain_add(G_TONE, (f0) * j, (f1) * j, dur, atk, (vol) * v, 1, pan, d)
#define M(f0, f1, dur, atk, vol) grain_add(G_METAL, (f0) * j, (f1) * j, dur, atk, (vol) * v, 1, pan, d)
    sound_lock(1);
    switch (k) {
    case SX_SWING: N(700, 2600, 0.14f, 0.05f, 0.55f, 0.5f); break;
    case SX_WHOOSH: N(400, 3200, 0.26f, 0.12f, 0.8f, 0.45f); break;
    case SX_CUT: N(5200, 1500, 0.13f, 0.002f, 0.9f, 0.55f); M(2300, 1700, 0.16f, 0.001f, 0.10f); T(190, 70, 0.11f, 0.001f, 0.55f); break;
    case SX_CRUSH: T(165, 42, 0.24f, 0.001f, 0.95f); N(900, 180, 0.17f, 0.001f, 1.1f, 0.8f); break;
    case SX_PIERCE: N(7000, 2200, 0.10f, 0.001f, 0.9f, 0.4f); T(900, 240, 0.12f, 0.001f, 0.35f); T(150, 60, 0.16f, 0.001f, 0.7f); break;
    case SX_CLANG: M(620, 600, 0.75f, 0.001f, 0.32f); M(1430, 1400, 0.5f, 0.001f, 0.18f); T(140, 48, 0.25f, 0.001f, 0.9f); N(3000, 800, 0.1f, 0.001f, 0.8f, 0.7f); break;
    case SX_QUAKE: T(110, 28, 0.75f, 0.002f, 1.1f); N(500, 60, 0.7f, 0.002f, 1.5f, 1.0f); N(2400, 300, 0.22f, 0.001f, 0.9f, 0.7f); d += 0.08f; N(300, 80, 0.6f, 0.02f, 0.8f, 1); break;
    case SX_BOW: T(420, 170, 0.10f, 0.001f, 0.4f); N(2600, 5200, 0.16f, 0.01f, 0.5f, 0.35f); break;
    case SX_ARROW: N(3600, 700, 0.09f, 0.001f, 1.0f, 0.6f); T(260, 90, 0.10f, 0.001f, 0.65f); break;
    case SX_FIRE: N(300, 1300, 0.75f, 0.06f, 1.2f, 0.9f); N(180, 90, 0.6f, 0.01f, 1.3f, 1.0f); T(95, 40, 0.45f, 0.002f, 0.8f); d += 0.12f; N(4200, 2400, 0.4f, 0.02f, 0.25f, 0.3f); break;
    case SX_FROST: for (int i = 0; i < 6; i++) { M(1900 + i * 420, 1850 + i * 420, 0.5f, 0.001f, 0.10f); d += 0.035f; } N(7500, 4200, 0.35f, 0.002f, 0.5f, 0.3f); break;
    case SX_STORM: N(6000, 500, 0.30f, 0.001f, 1.6f, 0.9f); T(75, 32, 0.9f, 0.002f, 1.0f); d += 0.07f; N(3000, 120, 0.95f, 0.004f, 1.4f, 1.1f); break;
    case SX_MIRE: T(330, 80, 0.8f, 0.05f, 0.5f); N(260, 700, 0.8f, 0.2f, 0.8f, 0.2f); break;
    case SX_CURE: { static const float n[5] = {523, 659, 784, 1047, 1319}; for (int i = 0; i < 5; i++) { grain_add(G_TONE, n[i], n[i], 0.9f, 0.01f, 0.20f * v, 1, pan + i * 0.1f - 0.2f, d + i * 0.06f); grain_add(G_TONE, n[i] * 2, n[i] * 2, 0.6f, 0.01f, 0.08f * v, 1, pan, d + i * 0.06f + 0.02f); } N(5000, 9000, 0.7f, 0.2f, 0.12f, 0.3f); break; }
    case SX_WARD: { static const float n[3] = {392, 587, 784}; for (int i = 0; i < 3; i++) grain_add(G_METAL, n[i], n[i], 1.1f, 0.03f, 0.18f * v, 1, pan, d + i * 0.09f); break; }
    case SX_HEAL: grain_add(G_TONE, 784, 784, 0.35f, 0.01f, 0.2f * v, 1, pan, d); grain_add(G_TONE, 1175, 1175, 0.5f, 0.01f, 0.16f * v, 1, pan, d + 0.07f); break;
    case SX_CHEER: { static const float n[3] = {294, 440, 587}; for (int i = 0; i < 3; i++) grain_add(G_METAL, n[i], n[i] * 1.01f, 0.5f, 0.02f, 0.2f * v, 1, pan, d); N(900, 4200, 0.4f, 0.15f, 0.5f, 0.4f); break; }
    case SX_MISS: N(1200, 3000, 0.12f, 0.04f, 0.5f, 0.4f); break;
    case SX_HURT: N(1500, 400, 0.11f, 0.001f, 0.9f, 0.8f); T(210, 80, 0.13f, 0.001f, 0.7f); break;
    case SX_DIE: T(300, 55, 0.5f, 0.004f, 0.55f); N(1800, 200, 0.55f, 0.01f, 0.8f, 0.8f); break;
    case SX_FALL: T(240, 45, 0.7f, 0.004f, 0.8f); N(600, 120, 0.4f, 0.002f, 0.9f, 1); break;
    case SX_LINK: { static const float n[4] = {587, 880, 1175, 1760}; for (int i = 0; i < 4; i++) grain_add(G_METAL, n[i], n[i], 0.8f, 0.002f, 0.24f * v, 1, i * 0.25f - 0.4f, d + i * 0.045f); T(130, 40, 0.5f, 0.001f, 0.9f); N(6000, 1200, 0.4f, 0.002f, 0.7f, 0.5f); break; }
    case SX_BURST: T(120, 26, 0.95f, 0.001f, 1.2f); N(4000, 90, 0.95f, 0.001f, 1.7f, 1.1f); { static const float n[3] = {440, 659, 880}; for (int i = 0; i < 3; i++) grain_add(G_METAL, n[i], n[i], 1.1f, 0.002f, 0.2f * v, 1, i * 0.3f - 0.3f, d + 0.03f); } break;
    case SX_BELL: M(196, 195, 2.6f, 0.002f, 0.5f); M(311, 310, 2.0f, 0.002f, 0.3f); M(98, 98, 2.8f, 0.002f, 0.5f); break;
    case SX_READY: grain_add(G_TONE, 880, 880, 0.12f, 0.004f, 0.22f * v, 1, pan, d); grain_add(G_TONE, 1319, 1319, 0.35f, 0.004f, 0.22f * v, 1, pan, d + 0.08f); break;
    case SX_SPLASH: N(900, 3400, 0.34f, 0.01f, 0.9f, 0.7f); N(420, 180, 0.22f, 0.002f, 0.7f, 0.8f); d += 0.08f; N(3800, 1500, 0.3f, 0.03f, 0.35f, 0.5f); break;
    case SX_PLOP: T(520, 190, 0.09f, 0.002f, 0.5f); N(1500, 700, 0.12f, 0.004f, 0.4f, 0.5f); break;
    case SX_REEL: N(3200, 2600, 0.03f, 0.001f, 0.35f, 0.3f); T(1500, 1300, 0.02f, 0.001f, 0.08f); break;
    case SX_HAMMER: M(1240, 1230, 0.5f, 0.001f, 0.22f); M(2210, 2200, 0.3f, 0.001f, 0.10f); T(180, 70, 0.1f, 0.001f, 0.7f); break;
    case SX_HOOF: T(150, 62, 0.07f, 0.001f, 0.8f); N(900, 300, 0.05f, 0.001f, 0.5f, 0.6f); break;
    case SX_CALL: M(620, 930, 0.34f, 0.03f, 0.30f); M(930, 1240, 0.30f, 0.05f, 0.16f); M(1860, 2480, 0.4f, 0.06f, 0.06f); break;
    case SX_SNAP: N(5200, 1100, 0.08f, 0.001f, 1.0f, 0.4f); T(760, 180, 0.16f, 0.001f, 0.4f); break;
    }
    sound_lock(0);
#undef N
#undef T
#undef M
}
#endif
