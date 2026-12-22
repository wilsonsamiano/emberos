/* Vesperwold's tunes, played by eg.h's little synthesiser. Written for this
 * game. Each voice is a string of notes: a letter, an optional #, an octave
 * and a length in eighths ("e5:2"); "-" is a rest. */
#ifndef VW_MUSIC_H
#define VW_MUSIC_H
#include "eg.h"
enum { MU_NONE, MU_TOWN, MU_FEN, MU_NIGHT, MU_TOLL, MU_FIGHT, MU_BOSS, NTUNES };
typedef struct { float eighth; const char *v[3]; u8 wave[3]; float vol[3]; } Tune;
static const Tune TUNES[NTUNES] = {
    [MU_TOWN] = {0.24f, {"g5:2 e5:1 d5:2 c5:1 e5:3 g4:3 a4:2 c5:1 d5:2 e5:1 d5:6 g5:2 e5:1 d5:2 c5:1 a5:3 g5:3 e5:2 d5:1 b4:2 d5:1 c5:6 a5:2 g5:1 e5:2 c5:1 f5:3 a5:3 g5:2 e5:1 c5:2 e5:1 d5:6 e5:2 d5:1 c5:2 a4:1 c5:3 g4:3 a4:2 b4:1 d5:2 b4:1 c5:6",
                          "c3:3 g3:3 a2:3 e3:3 f2:3 c3:3 g2:3 d3:3 c3:3 g3:3 f2:3 c3:3 g2:3 g3:3 c3:3 e3:3 f2:3 c3:3 f2:3 a3:3 c3:3 g3:3 g2:3 d3:3 a2:3 e3:3 f2:3 c3:3 g2:3 g3:3 c3:6",
                          "-:1 e4:1 g4:1 -:1 e4:1 g4:1 -:1 c4:1 e4:1 -:1 c4:1 e4:1 -:1 a3:1 c4:1 -:1 a3:1 c4:1 -:1 b3:1 d4:1 -:1 b3:1 d4:1"}, {EW_TRI, EW_TRI, EW_SINE}, {0.10f, 0.10f, 0.05f}},
    [MU_FEN] = {0.21f, {"d5:3 a4:1 d5:2 e5:2 f5:3 e5:1 d5:4 c5:3 g4:1 c5:2 e5:2 d5:8 d5:3 a4:1 d5:2 f5:2 g5:3 f5:1 e5:4 c5:3 d5:1 e5:2 c5:2 d5:8 a5:4 g5:2 f5:2 g5:3 e5:1 c5:4 f5:4 e5:2 d5:2 e5:8 d5:3 e5:1 f5:2 a5:2 g5:3 e5:1 c5:4 d5:3 c5:1 a4:2 c5:2 d5:8",
                         "d3:4 a3:4 a#2:4 f3:4 c3:4 g3:4 d3:4 a3:4 d3:4 a3:4 g2:4 d3:4 c3:4 e3:4 d3:8 f2:4 c3:4 c3:4 g3:4 a#2:4 f3:4 a2:4 e3:4 d3:4 a3:4 c3:4 g3:4 a#2:4 c3:4 d3:8",
                         "d4:1 a4:1 f4:1 a4:1 d4:1 a4:1 f4:1 a4:1 d4:1 a#4:1 f4:1 a#4:1 d4:1 a#4:1 f4:1 a#4:1 e4:1 g4:1 c4:1 g4:1 e4:1 g4:1 c4:1 g4:1 d4:1 a4:1 f4:1 a4:1 d4:1 a4:1 f4:1 a4:1"}, {EW_TRI, EW_TRI, EW_SINE}, {0.10f, 0.09f, 0.035f}},
    [MU_NIGHT] = {0.32f, {"a4:4 e5:4 d5:6 c5:2 b4:4 g4:4 a4:8 c5:4 g5:4 e5:6 d5:2 c5:4 b4:4 a4:8 -:8 e5:6 d5:2 c5:4 a4:4 b4:8", "a2:8 f2:8 g2:8 a2:8 c3:8 a2:8 f2:4 g2:4 a2:8 a2:8 f2:8 d3:8 e3:8", NULL}, {EW_SINE, EW_TRI, 0}, {0.09f, 0.08f, 0}},
    [MU_TOLL] = {0.34f, {"-:4 e4:2 f4:2 e4:6 b3:2 c4:8 -:4 e4:2 g4:2 f#4:6 d4:2 e4:8 -:4 b4:2 c5:2 b4:6 g4:2 a4:4 f4:4 e4:8 -:16", "e2:16 a2:8 e2:8 c2:16 b2:8 e2:8 e2:16 f2:8 e2:8", "-:7 b5:1 -:15 e5:1 -:11 c5:1 -:12"}, {EW_SINE, EW_TRI, EW_SINE}, {0.08f, 0.11f, 0.03f}},
    [MU_FIGHT] = {0.145f, {"a4:2 a4:1 c5:1 e5:2 d5:2 c5:2 b4:2 a4:4 g4:2 g4:1 b4:1 d5:2 e5:2 d5:2 b4:2 g4:4 f4:2 a4:2 c5:2 f5:2 e5:4 d5:4 c5:2 d5:2 e5:2 b4:2 a4:8", "a2:2 a2:2 e3:2 a2:2 a2:2 a2:2 e3:2 a2:2 g2:2 g2:2 d3:2 g2:2 g2:2 g2:2 d3:2 g2:2 f2:2 f2:2 c3:2 f2:2 g2:2 g2:2 d3:2 g2:2 a2:2 a2:2 e2:2 e2:2 a2:2 a2:2 a2:2 a2:2", "a5:1 -:1 a5:1 -:3 a5:1 -:1"}, {EW_SQUARE, EW_TRI, EW_NOISE}, {0.05f, 0.12f, 0.012f}},
    [MU_BOSS] = {0.15f, {"e5:4 f5:2 e5:2 d#5:4 b4:4 c5:2 b4:2 a4:2 b4:2 e4:8 g5:4 f#5:2 e5:2 d#5:4 f#5:4 e5:2 c5:2 a4:2 c5:2 b4:8", "e2:2 e2:1 e2:1 e3:2 e2:2 b2:2 b2:1 b2:1 b2:2 b2:2 a2:2 a2:1 a2:1 a2:2 b2:2 e2:2 e2:1 e2:1 e3:2 e2:2 e2:2 e2:1 e2:1 e3:2 e2:2 b2:2 b2:1 b2:1 b2:2 b2:2 a2:2 a2:1 a2:1 c3:2 a2:2 b2:2 b2:1 b2:1 b3:2 b2:2", "a5:1 -:1 a5:1 a5:1"}, {EW_SQUARE, EW_SAW, EW_NOISE}, {0.055f, 0.07f, 0.014f}},
};
static int mu_now, mu_on = 1;
static const char *mu_p[3];
static float mu_at[3], mu_clock;
static void music(int t) {
    if (!mu_on) t = MU_NONE;
    if (t != mu_now) { mu_now = t; mu_clock = -0.4f; for (int i = 0; i < 3; i++) { mu_p[i] = TUNES[t].v[i]; mu_at[i] = 0; } }
    if (!t) return;
    const Tune *T = &TUNES[t];
    mu_clock += eg.dt;
    for (int i = 0; i < 3; i++) {
        if (!T->v[i]) continue;
        while (mu_at[i] < mu_clock + 0.08f) {
            const char *p = mu_p[i];
            if (!*p) p = T->v[i];
            static const int semi[7] = {9, 11, 0, 2, 4, 5, 7};
            int rest = *p == '-', n = 0;
            if (!rest) { n = semi[*p - 'a']; p++; if (*p == '#') { n++; p++; } n += (*p - '0' + 1) * 12; }
            p++;
            int len = 0;
            if (*p == ':') p++;
            while (*p >= '0' && *p <= '9') len = len * 10 + *p++ - '0';
            while (*p == ' ') p++;
            if (len < 1) len = 1;
            float d = mu_at[i] - mu_clock, l = len * T->eighth;
            if (!rest) eg_tone_at(d > 0 ? d : 0, 440.0f * powf(2, (n - 69) / 12.0f), T->wave[i] == EW_NOISE ? 0.04f : l * 0.96f, T->wave[i], T->vol[i], 0);
            mu_at[i] += l; mu_p[i] = p;
        }
    }
}
#endif
