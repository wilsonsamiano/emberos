/* The orchestra: a small software synthesiser with string sections, horns,
 * trumpets, trombones, a choir, harp, flute, bells, drums and a large hall to
 * play them in, and the noises of the fights. It runs in the audio callback;
 * no sound files. */
#ifndef VW_SYNTH_H
#define VW_SYNTH_H
#include "eg.h"
#include "data.h"

#define SR 48000.0f
#define BLK 32
enum { W_SAW, W_SQR, W_BRASS, W_AH, W_FLUTE, W_ORGAN, W_REED, NWAVES };
#define WN 1024
#define WOCT 9
static float wt[NWAVES][WOCT][WN + 1], sint[WN + 1];
static inline float fsin(float p) { p -= floorf(p); float x = p * WN; int i = (int)x; return sint[i] + (sint[i + 1] - sint[i]) * (x - (float)i); }
static void make_waves(void) {
    for (int i = 0; i <= WN; i++) sint[i] = sinf(6.2831853f * i / WN);
    for (int k = 0; k < NWAVES; k++) for (int o = 0; o < WOCT; o++) {
        float f = 32.7f * (float)(1 << o) * 1.41f, peak = 0, *w = wt[k][o];
        int hm = (int)(15000 / (32.7f * (float)(2 << o)));
        if (hm < 1) hm = 1;
        if (hm > 160) hm = 160;
        memset(w, 0, sizeof wt[k][o]);
        for (int h = 1; h <= hm; h++) {
            float a = 0, hz = h * f;
            static const float fl[7] = {0, 1, 0.34f, 0.15f, 0.05f, 0.02f, 0.01f}, og[9] = {0, 1, 0.75f, 0.45f, 0.4f, 0, 0.22f, 0, 0.2f};
#define BUMP(F, B) expf(-(hz - (F)) * (hz - (F)) / (2.0f * (B) * (B)))
            switch (k) {
            case W_SAW: a = 1.0f / h; break;
            case W_SQR: a = h & 1 ? 1.0f / h : 0; break;
            case W_BRASS: a = (1.0f / h) * (0.55f + 1.7f * BUMP(1100, 650)); break;
            case W_AH: a = powf((float)h, -0.55f) * (0.03f + BUMP(660, 170) + 0.55f * BUMP(1120, 150) + 0.18f * BUMP(2700, 260)) + (h == 1 ? 0.25f : 0); break;
            case W_FLUTE: a = h < 7 ? fl[h] : 0; break;
            case W_ORGAN: a = h < 9 ? og[h] : 0; break;
            case W_REED: a = (h & 1 ? 1.0f : 0.35f) / h * (0.4f + 1.5f * BUMP(1300, 500)); break;
            }
            if (a < 0.0005f) continue;
            u32 st = (u32)h, p = k == W_AH || k == W_BRASS ? (u32)(h * h * 37) : 0;
            for (int i = 0; i < WN; i++) w[i] += a * sint[(p + (u32)i * st) % WN];
        }
        for (int i = 0; i < WN; i++) if (fabsf(w[i]) > peak) peak = fabsf(w[i]);
        for (int i = 0; i < WN; i++) w[i] /= peak > 0 ? peak : 1;
        w[WN] = w[0];
    }
}

/* ---------- the sections: many players at once ----------
 * Twenty violins are never quite together, so each overtone is a narrow band
 * rather than a line. The bands are laid out in the spectrum with random
 * phases and turned into sound once (after Nasca's PADsynth), which gives a
 * loop without a seam. Read from two places, it fills both ears. */
enum { B_VIOLINS, B_LOWS, B_HORNS, B_TRUMPETS, B_BONES, B_AH, B_OH, NBANKS };
#define SEN 65536
typedef struct { u8 lo, step, n; float cents; } Bank;
static const Bank BANK[NBANKS] = {{52, 6, 9, 17}, {24, 6, 8, 15}, {36, 6, 7, 9}, {52, 6, 7, 6.5f}, {28, 6, 8, 7.5f}, {52, 5, 8, 21}, {40, 5, 8, 21}};
typedef int16_t s16;
static s16 *sect[NBANKS][10];
static float bump(float hz, float f, float b) { return expf(-(hz - f) * (hz - f) / (2 * b * b)); }
static float roll_off(float hz, float at, float order) { return 1 / sqrtf(1 + powf(hz / at, 2 * order)); }
static float overtone(int bank, int h, float hz) {
    float n = (float)h;
    switch (bank) {
    case B_VIOLINS: return powf(n, -0.85f) * (0.55f + 0.5f * bump(hz, 480, 150) + 0.40f * bump(hz, 1100, 300) + 0.18f * bump(hz, 2700, 800)) * roll_off(hz, 4200, 1.6f);
    case B_LOWS: return powf(n, -0.9f) * (0.45f + 0.3f * bump(hz, 110, 50) + 0.6f * bump(hz, 230, 90) + 0.8f * bump(hz, 600, 250) + 0.3f * bump(hz, 1500, 500)) * roll_off(hz, 3800, 1.5f);
    case B_HORNS: return powf(n, -0.35f) * (0.35f + bump(hz, 380, 210)) * roll_off(hz, 1200, 1.6f);
    case B_TRUMPETS: return powf(n, -0.30f) * (0.4f + 0.9f * bump(hz, 1250, 500)) * roll_off(hz, 3400, 1.6f);
    case B_BONES: return powf(n, -0.32f) * (0.4f + 0.9f * bump(hz, 560, 260)) * roll_off(hz, 1700, 1.5f);
    case B_AH: return powf(n, -0.5f) * (0.05f + bump(hz, 720, 160) + 0.6f * bump(hz, 1180, 170) + 0.28f * bump(hz, 2850, 350) + 0.14f * bump(hz, 3700, 400)) + (h == 1 ? 0.3f : 0);
    default: return powf(n, -0.6f) * (0.05f + bump(hz, 430, 130) + 0.4f * bump(hz, 820, 140) + 0.09f * bump(hz, 2700, 300)) + (h == 1 ? 0.3f : 0);
    }
}
static void fft(float *re, float *im, const float *co, const float *si) {
    for (int i = 1, j = 0; i < SEN; i++) { int b = SEN >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) { float x = re[i]; re[i] = re[j]; re[j] = x; x = im[i]; im[i] = im[j]; im[j] = x; } }
    for (int len = 2; len <= SEN; len <<= 1) {
        int half = len >> 1, st = SEN / len;
        for (int i = 0; i < SEN; i += len) for (int k = 0; k < half; k++) {
            float c = co[k * st], s = si[k * st], *ar = re + i + k, *ai = im + i + k, xr = ar[half] * c - ai[half] * s, xi = ar[half] * s + ai[half] * c;
            ar[half] = *ar - xr; ai[half] = *ai - xi; *ar += xr; *ai += xi;
        }
    }
}
static void make_sections(void) {
    float *m = malloc(sizeof(float) * SEN * 3), *re = m, *im = m + SEN, *co = m + SEN * 2, *si = co + SEN / 2;
    u32 rnd = 77;
    if (!m) return;
    for (int i = 0; i < SEN / 2; i++) { co[i] = cosf(6.2831853f * (float)i / SEN); si[i] = sinf(6.2831853f * (float)i / SEN); }
    for (int b = 0; b < NBANKS; b++) for (int k = 0; k < BANK[b].n; k += 2) {
        memset(re, 0, sizeof(float) * SEN * 2);
        for (int two = 0; two < 2; two++) {             /* two tables from one transform */
            float f = 440 * powf(2, (float)(BANK[b].lo + (k + two) * BANK[b].step - 69) / 12), wide = powf(2, BANK[b].cents / 1200) - 1;
            for (int h = 1; h * f < 13000; h++) {
                float hz = h * f, mid = hz * SEN / SR, sg = fmaxf(0.55f, mid * wide), a = overtone(b, h, hz) / sqrtf(sg);
                for (int i = (int)(mid - 3 * sg); i <= (int)(mid + 3 * sg) + 1; i++) {
                    if (i < 1 || i >= SEN / 2) continue;
                    float x = ((float)i - mid) / sg, g = a * expf(-0.5f * x * x), c, s;
                    rnd = rnd * 1664525u + 1013904223u;
                    int ph = (int)(rnd >> 16 & (SEN / 2 - 1));
                    c = g * co[ph]; s = g * si[ph];
                    if (rnd >> 8 & 1) { c = -c; s = -s; }
                    if (two) { re[i] -= s; im[i] += c; re[SEN - i] += s; im[SEN - i] += c; }
                    else { re[i] += c; im[i] += s; re[SEN - i] += c; im[SEN - i] -= s; }
                }
            }
        }
        fft(re, im, co, si);
        for (int two = 0; two < 2 && k + two < BANK[b].n; two++) {
            const float *x = two ? im : re;
            s16 *q = malloc(sizeof(s16) * (SEN + 1));
            double e = 0;
            if (!q) continue;
            for (int i = 0; i < SEN; i++) e += x[i] * x[i];
            float g = 0.2f * 32767 / (float)sqrt(e / SEN + 1e-9);
            for (int i = 0; i < SEN; i++) q[i] = (s16)clampf(x[i] * g, -32700, 32700);
            q[SEN] = q[0];
            sect[b][k + two] = q;
        }
    }
    free(m);
}

enum { IT_WAVE, IT_PLUCK, IT_FM, IT_DRUM, IT_SECT };
typedef struct { u8 type, wave, n; float detune, a, d, s, r, cut, cutenv, cutdec, vib, send, gain, breath; } Inst;
/* cut: the filter, in multiples of the note; for plucks, brightness 0..1 and d the ringing time; for bells, wave is the ratio;
 * for sections, in kHz and opened by playing louder, and vib is how much a long note grows */
enum { IN_HARP, IN_LUTE, IN_PIZZ, IN_BASS, IN_STRINGS, IN_VIOLIN, IN_CELLO, IN_TREM, IN_LOWS, IN_BRASS, IN_HORN, IN_BONES, IN_FLUTE, IN_OCARINA, IN_OBOE, IN_CHOIR, IN_MEN, IN_ORGAN, IN_CELESTA, IN_BELL, IN_TOLL, IN_ANVIL, IN_DRONE, IN_STAB,
       IN_KICK, IN_SNARE, IN_TAIKO, IN_CRASH, IN_FRAME, IN_TIMP, IN_TRIANGLE, IN_RIM, IN_GRAN, IN_SWELL, IN_GONG, NINST };
static const Inst INST[NINST] = {
    [IN_HARP]    = {IT_PLUCK, 0, 1, 0, 0, 2.2f, 0, 0.25f, 0.20f, 0, 0, 0, 0.35f, 0.62f, 0},
    [IN_LUTE]    = {IT_PLUCK, 0, 1, 0, 0, 1.3f, 0, 0.10f, 0.72f, 0, 0, 0, 0.16f, 0.62f, 0},
    [IN_PIZZ]    = {IT_PLUCK, 0, 1, 0, 0, 0.45f, 0, 0.12f, 0.35f, 0, 0, 0, 0.30f, 0.8f, 0},
    [IN_BASS]    = {IT_SECT, B_LOWS, 0, 0, 0.03f, 0.5f, 0.85f, 0.14f, 1.6f, 1.6f, 0.10f, 0, 0.16f, 0.60f, 0.05f},
    [IN_STRINGS] = {IT_SECT, B_VIOLINS, 0, 0, 0.16f, 1, 0.92f, 0.40f, 3.6f, 0.8f, 0.5f, 0.35f, 0.40f, 0.50f, 0},
    [IN_VIOLIN]  = {IT_SECT, B_VIOLINS, 0, 0, 0.055f, 0.5f, 0.88f, 0.17f, 4.2f, 2, 0.2f, 0.25f, 0.38f, 1.10f, 0.03f},
    [IN_CELLO]   = {IT_SECT, B_LOWS, 0, 0, 0.06f, 0.6f, 0.90f, 0.20f, 3.4f, 1.5f, 0.3f, 0.25f, 0.32f, 0.85f, 0.03f},
    [IN_TREM]    = {IT_SECT, B_VIOLINS, 0, 0, 0.006f, 0.13f, 0.30f, 0.06f, 2.8f, 2.6f, 0.06f, 0, 0.26f, 0.72f, 0.12f},
    [IN_LOWS]    = {IT_SECT, B_LOWS, 0, 0, 0.006f, 0.16f, 0.35f, 0.07f, 2.4f, 3.5f, 0.07f, 0, 0.24f, 0.85f, 0.18f},
    [IN_BRASS]   = {IT_SECT, B_TRUMPETS, 0, 0, 0.022f, 0.25f, 0.82f, 0.13f, 3.2f, 4.5f, 0.12f, 0.35f, 0.34f, 0.84f, 0.02f},
    [IN_HORN]    = {IT_SECT, B_HORNS, 0, 0, 0.040f, 0.4f, 0.90f, 0.22f, 1.5f, 1.6f, 0.20f, 0.40f, 0.48f, 1.10f, 0},
    [IN_BONES]   = {IT_SECT, B_BONES, 0, 0, 0.028f, 0.4f, 0.88f, 0.15f, 2.0f, 3, 0.15f, 0.40f, 0.36f, 0.72f, 0.02f},
    [IN_FLUTE]   = {IT_WAVE, W_FLUTE, 1, 0, 0.045f, 0.3f, 0.88f, 0.12f, 9, 0, 0, 15, 0.38f, 0.29f, 0.02f},
    [IN_OCARINA] = {IT_WAVE, W_FLUTE, 1, 0, 0.03f, 0.3f, 0.9f, 0.1f, 4, 0, 0, 10, 0.45f, 0.26f, 0.015f},
    [IN_OBOE]    = {IT_WAVE, W_REED, 1, 0, 0.035f, 0.3f, 0.88f, 0.10f, 7, 0, 0, 13, 0.38f, 0.26f, 0.01f},
    [IN_CHOIR]   = {IT_SECT, B_AH, 0, 0, 0.10f, 1, 0.95f, 0.35f, 7, 0, 0, 0.40f, 0.55f, 0.72f, 0.01f},
    [IN_MEN]     = {IT_SECT, B_OH, 0, 0, 0.10f, 1, 0.95f, 0.35f, 5, 0, 0, 0.40f, 0.55f, 0.72f, 0.01f},
    [IN_ORGAN]   = {IT_WAVE, W_ORGAN, 2, 3, 0.01f, 1, 1, 0.08f, 12, 0, 0, 0, 0.40f, 0.15f, 0},
    [IN_CELESTA] = {IT_FM, 4, 1, 0, 0, 0.9f, 0, 0.3f, 1.1f, 0, 0.18f, 0, 0.42f, 0.34f, 0},
    [IN_BELL]    = {IT_FM, 0, 1, 0, 0, 2.2f, 0, 1, 1.6f, 0, 0.7f, 0, 0.5f, 0.26f, 0},
    [IN_TOLL]    = {IT_FM, 1, 1, 0, 0, 5.5f, 0, 2, 2.4f, 0, 2.2f, 0, 0.55f, 0.5f, 0},
    [IN_ANVIL]   = {IT_FM, 3, 1, 0, 0, 0.7f, 0, 0.3f, 2.2f, 0, 0.3f, 0, 0.40f, 0.20f, 0},
    [IN_DRONE]   = {IT_SECT, B_LOWS, 0, 0, 1.0f, 1, 1, 1.3f, 1.3f, 0, 0, 0.3f, 0.40f, 0.60f, 0},
    [IN_STAB]    = {IT_SECT, B_BONES, 0, 0, 0.010f, 0.20f, 0.45f, 0.10f, 1.8f, 5, 0.09f, 0, 0.34f, 0.85f, 0.03f},
    [IN_KICK]    = {IT_DRUM, 0, 0, 0, 0, 0.22f, 0, 0, 0, 0, 0, 0, 0.04f, 0.85f, 0},
    [IN_SNARE]   = {IT_DRUM, 1, 0, 0, 0, 0.21f, 0, 0, 0, 0, 0, 0, 0.30f, 0.44f, 0},
    [IN_TAIKO]   = {IT_DRUM, 3, 0, 0, 0, 0.50f, 0, 0, 0, 0, 0, 0, 0.42f, 0.30f, 0},
    [IN_CRASH]   = {IT_DRUM, 4, 0, 0, 0, 2.8f, 0, 0, 0, 0, 0, 0, 0.40f, 0.30f, 0},
    [IN_FRAME]   = {IT_DRUM, 6, 0, 0, 0, 0.24f, 0, 0, 0, 0, 0, 0, 0.26f, 0.6f, 0},
    [IN_TIMP]    = {IT_DRUM, 7, 0, 0, 0, 1.5f, 0, 0, 0, 0, 0, 0, 0.42f, 0.27f, 0},
    [IN_TRIANGLE]= {IT_DRUM, 8, 0, 0, 0, 1.1f, 0, 0, 0, 0, 0, 0, 0.35f, 0.12f, 0},
    [IN_RIM]     = {IT_DRUM, 9, 0, 0, 0, 0.05f, 0, 0, 0, 0, 0, 0, 0.18f, 0.3f, 0},
    [IN_GRAN]    = {IT_DRUM, 10, 0, 0, 0, 1.6f, 0, 0, 0, 0, 0, 0, 0.40f, 0.23f, 0},
    [IN_SWELL]   = {IT_DRUM, 11, 0, 0, 0, 1.6f, 0, 0, 0, 0, 0, 0, 0.40f, 0.36f, 0},
    [IN_GONG]    = {IT_DRUM, 12, 0, 0, 0, 5.0f, 0, 0, 0, 0, 0, 0, 0.45f, 0.50f, 0},
};
static const float FMR[5] = {3.5f, 1.414f, 2.0f, 5.07f, 4.0f};
typedef struct {
    int on, inst, deck, ks, note;
    float f, amp, l, r, t, dur, env, p[3], q, s1, s2, a1, a2, vib, last, kd, kap, kz;
    int kn, ki;
    const float *w;
    const s16 *sw;
    u32 pl, pr;
} Voice;
#define NVOICE 72
#define NKS 20
#define KSN 1100
static Voice vo[NVOICE];
static float ksb[NKS][KSN];
static u32 syn_rnd = 0x5EED1234u;
static inline float nz1(void) { syn_rnd = syn_rnd * 1664525u + 1013904223u; return (float)(int)(syn_rnd >> 8 & 0xFFFF) / 32768.0f - 1; }
static float note_hz(float n) { return 440 * powf(2, (n - 69) / 12); }

/* ---------- songs as lists of notes, and decks that play them ---------- */
typedef struct { float at, len; u8 note, inst, layer; float vel, pan; } Ev;
typedef struct { Ev *ev; int n, max; float bps, end, from, gain; int loops; } Song;       /* times in beats */
typedef struct { double pos; int i, on; float gain, goal, up, down; } Deck;
#define NDECKS 15
static Song songs[NDECKS];
static Deck decks[NDECKS];
static int syn_mask = 1;                                /* the layers that sound: more as things get serious */
static int syn_ready;

static void voice_start(int deck, const Ev *e, float bps) {
    const Inst *I = &INST[e->inst];
    int b = -1, k = -1;
    if (I->type == IT_DRUM) { int n = 0, old = -1; for (int i = 0; i < NVOICE; i++) if (vo[i].on && vo[i].inst == e->inst) { n++; if (old < 0 || vo[i].t > vo[old].t) old = i; } if (n >= 4) b = old; }     /* a drum has one skin */
    if (b < 0) for (int i = 0; i < NVOICE; i++) if (!vo[i].on) { b = i; break; }
    if (b < 0) { float worst = 1e9f; for (int i = 0; i < NVOICE; i++) { float s = vo[i].env * vo[i].amp * (vo[i].t > vo[i].dur ? 0.3f : 1); if (s < worst) { worst = s; b = i; } } }
    Voice *v = &vo[b];
    if (I->type == IT_PLUCK) {
        int used[NKS] = {0};
        for (int i = 0; i < NVOICE; i++) if (vo[i].on && vo[i].ks >= 0 && i != b) used[vo[i].ks] = 1;
        for (int i = 0; i < NKS; i++) if (!used[i]) { k = i; break; }
        if (k < 0) return;
    }
    memset(v, 0, sizeof *v);
    v->on = 1; v->inst = e->inst; v->deck = deck; v->ks = k; v->note = e->note;
    v->f = note_hz(e->note); v->amp = e->vel * I->gain; v->dur = e->len / bps; v->env = 1;
    float a = (clampf(e->pan, -1, 1) + 1) * 0.7853982f;
    v->l = cosf(a) * 1.2f; v->r = sinf(a) * 1.2f;
    if (I->type == IT_SECT) {
        const Bank *B = &BANK[I->wave];
        int z = clampi((e->note - B->lo + B->step / 2) / B->step, 0, B->n - 1);
        v->sw = sect[I->wave][z]; v->env = 0;
        if (!v->sw) { v->on = 0; return; }
        v->q = v->f / note_hz((float)(B->lo + z * B->step));
        nz1(); v->pl = syn_rnd; nz1(); v->pr = syn_rnd;     /* somewhere else in the loop every time */
    } else if (I->type == IT_WAVE) {
        int o = 0;
        while (o < WOCT - 1 && v->f > 32.7f * (float)(2 << o)) o++;
        v->w = wt[I->wave][o]; v->env = 0;
        for (int i = 0; i < 3; i++) v->p[i] = (nz1() + 1) * 0.5f;
        v->vib = nz1();
    } else if (I->type == IT_PLUCK) {
        float n = SR / v->f + 0.48f, lp = 0, br = I->cut * (0.55f + 0.45f * e->vel), *q = ksb[k];
        while (n > KSN - 2) n *= 0.5f;
        v->kn = (int)n; v->kap = (1 - (n - (float)v->kn)) / (1 + (n - (float)v->kn));
        for (int i = 0; i < v->kn; i++) { lp += (nz1() - lp) * br; q[i] = lp; }
        int pick = v->kn / 7 + 1;                       /* plucked near the end: a hollow, stringy tone */
        for (int i = v->kn - 1; i >= pick; i--) q[i] -= q[i - pick] * 0.8f;
        float mx = 0.001f; for (int i = 0; i < v->kn; i++) mx = fmaxf(mx, fabsf(q[i]));
        for (int i = 0; i < v->kn; i++) q[i] *= 0.9f / mx;
        v->kd = powf(0.001f, 1 / (v->f * I->d * clampf(330 / v->f, 0.45f, 1.6f)));
    }
}
/* one voice, one block, added to the dry and the hall's inputs */
static void voice_run(Voice *v, float g, float *L, float *R, float *S) {
    const Inst *I = &INST[v->inst];
    float buf[BLK], dt = 1 / SR;
    switch (I->type) {
    case IT_SECT: {
        float e0 = v->env, goal, tb = BLK * dt, vel = v->amp / I->gain, len = fmaxf(v->dur, 0.05f), a = fminf(I->a, len * 0.4f);
        if (v->t >= v->dur) { goal = e0 - e0 * fminf(1, tb * 4.6f / I->r); if (goal * v->amp < 0.0015f) { v->on = 0; goal = 0; } }
        else if (v->t < a) goal = fminf(1, e0 + tb / a);
        else {
            goal = I->s + (1 - I->s) * expf(-(v->t - a) / I->d * 2.5f);
            if (len > 0.6f) goal *= 1 + I->vib * clampf(len - 0.6f, 0, 1) * (v->t / len - 0.45f);    /* long notes grow */
            goal = e0 + clampf(goal - e0, -tb * 12, tb * 12);
        }
        float khz = (I->cut + I->cutenv * expf(-v->t / fmaxf(I->cutdec, 0.01f))) * (0.35f + 0.75f * vel), c = 1 - expf(-6.2831853f * khz * 1000 / SR), ds = (goal - e0) / BLK, noise = I->breath > 0 ? I->breath * expf(-v->t * 45) : 0;
        u32 inc = (u32)(v->q * 65536), pl = v->pl, pr = v->pr;
        const s16 *q = v->sw;
        float al = v->s1, bl = v->s2, ar = v->a1, br = v->a2, gm = v->amp * g, gl = gm * v->l, gr = gm * v->r, gs = gm * I->send * 0.7f;
        if (noise < 0.002f) noise = 0;
        float X[BLK], Y[BLK];
        for (int i = 0; i < BLK; i++) {
            u32 j = pl >> 16, k = pr >> 16;
            X[i] = ((float)q[j] + (float)(q[j + 1] - q[j]) * ((float)(int)(pl & 65535) * (1 / 65536.0f))) * (1 / 32768.0f);
            Y[i] = ((float)q[k] + (float)(q[k + 1] - q[k]) * ((float)(int)(pr & 65535) * (1 / 65536.0f))) * (1 / 32768.0f);
            pl += inc; pr += inc;
        }
        if (noise > 0) for (int i = 0; i < BLK; i++) { float n = nz1() * noise; X[i] += n; Y[i] += n; }
        for (int i = 0; i < BLK; i++) {
            al += (X[i] - al) * c; bl += (al - bl) * c; ar += (Y[i] - ar) * c; br += (ar - br) * c;
            e0 += ds;
            float l = bl * e0, o = br * e0;
            L[i] += l * gl; R[i] += o * gr; S[i] += (l + o) * gs;
        }
        v->pl = pl; v->pr = pr; v->s1 = al; v->s2 = bl; v->a1 = ar; v->a2 = br; v->env = goal; v->t += tb;
        return; }
    case IT_WAVE: {
        float e0 = v->env, goal, tb = BLK * dt;
        if (v->t >= v->dur) { goal = e0 - e0 * fminf(1, tb * 4.6f / I->r); if (goal < 0.0006f) { v->on = 0; goal = 0; } }
        else if (v->t < I->a) goal = fminf(1, e0 + tb / I->a);
        else goal = I->s + (1 - I->s) * expf(-(v->t - I->a) / I->d * 2.5f);
        float vd = I->vib * clampf((v->t - 0.18f) * 4, 0, 1);
        v->vib += 5.4f * tb;
        float f = v->f * (1 + vd * fsin(v->vib) * 0.000578f), cut = v->f * (I->cut + I->cutenv * (I->cutdec > 0 ? expf(-v->t / I->cutdec) : 0) * v->amp / I->gain);
        cut = clampf(cut, 200, 15000);
        float w = tanf(3.14159f * cut / SR), k = 1.25f, a1 = 1 / (1 + w * (w + k)), a2 = w * a1, a3 = w * a2, ds = (goal - e0) / BLK;
        for (int i = 0; i < BLK; i++) buf[i] = 0;
        for (int n = 0; n < I->n; n++) {
            float det = I->n == 1 ? 0 : (n * 2.0f / (I->n - 1) - 1) * I->detune, inc = f * (1 + det * 0.000578f) / SR * WN, p = v->p[n] * WN;
            const float *q = v->w;
            for (int i = 0; i < BLK; i++) { int j = (int)p; buf[i] += q[j] + (q[j + 1] - q[j]) * (p - (float)j); p += inc; if (p >= WN) p -= WN; }
            v->p[n] = p / WN;
        }
        float nn = I->n > 1 ? 0.62f : 1;
        for (int i = 0; i < BLK; i++) {
            float x = buf[i] * nn;
            if (I->breath > 0) { v->last += (nz1() - v->last) * 0.35f; x += v->last * I->breath * 3; }
            float v3x = x - v->s2, v1 = a1 * v->s1 + a2 * v3x, v2 = v->s2 + a2 * v->s1 + a3 * v3x;
            v->s1 = 2 * v1 - v->s1; v->s2 = 2 * v2 - v->s2;
            buf[i] = v2 * (e0 += ds);
        }
        v->env = goal;
        break; }
    case IT_PLUCK: {
        float *q = ksb[v->ks], kd = v->t > v->dur ? v->kd * powf(0.001f, 1 / (v->f * I->r * 3)) : v->kd, pk = 0;
        for (int i = 0; i < BLK; i++) {
            int j = v->ki + 1 < v->kn ? v->ki + 1 : 0;
            float x = q[v->ki], y = (x * 0.52f + q[j] * 0.48f) * kd, z = v->kap * (y - v->kz) + v->a1;
            v->a1 = y; v->kz = z;                       /* an all-pass for the part of a sample, to be in tune */
            q[v->ki] = z; v->ki = j; buf[i] = x;
            pk = fmaxf(pk, fabsf(x));
        }
        v->env = pk;
        if (pk < 0.0008f) v->on = 0;
        break; }
    case IT_FM: {
        float ratio = FMR[I->wave], ea = expf(-v->t * 3.2f / I->d), eb = expf(-(v->t + BLK * dt) * 3.2f / I->d), ix = I->cut * expf(-v->t / I->cutdec) * 0.16f, ds = (eb - ea) / BLK, inc = v->f / SR, at = v->t < 0.002f ? 0.0f : 1.0f;
        for (int i = 0; i < BLK; i++) {
            v->p[0] += inc; v->p[1] += inc * ratio; v->p[2] += inc * 2.76f;
            at = fminf(1, at + 0.01f);
            ea += ds;
            buf[i] = (fsin(v->p[0] + ix * fsin(v->p[1])) + 0.25f * ea * fsin(v->p[2])) * ea * at;
        }
        for (int i = 0; i < 3; i++) v->p[i] -= floorf(v->p[i]);
        v->env = eb;
        if (eb < 0.001f) v->on = 0;
        break; }
    default: {
        /* the decays, stepped along rather than worked out for every sample: the body, the skin's slackening, the stick */
        static const float SLACK[13] = {38, 60, 0, 22, 9, 0, 30, 16, 0, 0, 22, 0, 0}, STICK[13] = {0, 30, 0, 34, 0, 0, 45, 45, 0, 0, 22, 0, 0};
        float d = I->d, t = v->t, e = expf(-t * 5 / d), ke = expf(-dt * 5 / d), sl = expf(-t * SLACK[I->wave]), kl = expf(-dt * SLACK[I->wave]), sk = expf(-t * STICK[I->wave]), kk = expf(-dt * STICK[I->wave]);
        for (int i = 0; i < BLK; i++, t += dt, e *= ke, sl *= kl, sk *= kk) {
            float x = 0, n = nz1();
            switch (I->wave) {
            case 0: v->p[0] += (46 + 120 * sl) * dt; x = fsin(v->p[0]) * e + (t < 0.004f ? n * 0.4f : 0); break;
            case 1: v->s1 += (n - v->s1) * 0.55f; v->s2 += (v->s1 - v->s2) * 0.14f; v->p[0] += (186 + 40 * sl) * dt; x = (v->s1 - v->s2) * e * 1.2f + fsin(v->p[0]) * sk * 0.5f; break;
            case 3: v->p[0] += (78 + 80 * sl) * dt; v->s1 += (n - v->s1) * 0.12f; x = fsin(v->p[0]) * e + v->s1 * sk * 3; break;
            case 4: v->s1 += (n - v->s1) * 0.30f; v->s2 += ((n - v->s1) - v->s2) * 0.7f; v->p[0] += 3170 * dt; v->p[1] += 4490 * dt; x = (v->s2 * (0.75f + 0.5f * sl) + 0.10f * fsin(v->p[0] + 0.4f * fsin(v->p[1])) * e) * e * fminf(1, t * 300); break;
            case 6: v->p[0] += (88 + 50 * sl) * dt; v->s1 += (n - v->s1) * 0.2f; x = fsin(v->p[0]) * e + v->s1 * sk * 0.9f; break;
            case 7: { float fr = v->f * (1 + 0.025f * sl) * dt; v->p[0] += fr; v->p[1] += fr * 1.504f; v->p[2] += fr * 1.98f; v->s1 += (n - v->s1) * 0.08f; x = fsin(v->p[0]) * e + fsin(v->p[1]) * e * e * 0.6f + fsin(v->p[2]) * e * e * e * 0.4f + v->s1 * sk * 4; break; }
            case 8: v->p[0] += 4630 * dt; v->p[1] += 7710 * dt; x = (fsin(v->p[0]) + 0.6f * fsin(v->p[1]) * e) * e * fminf(1, t * 500); break;
            case 10: v->p[0] += (47 + 30 * sl) * dt; v->s1 += (n - v->s1) * 0.05f; x = fsin(v->p[0]) * e + v->s1 * sk * 3; break;
            case 11: { float u = t / v->dur; v->s1 += (n - v->s1) * 0.3f; x = (n - v->s1) * (u < 1 ? u * u * u : expf(-(t - v->dur) * 5 / d)); break; }
            case 12: v->p[0] += 71 * dt; v->p[1] += 163.3f * dt; v->p[2] += 402.7f * dt; v->s1 += (n - v->s1) * 0.25f; x = (0.5f * fsin(v->p[0] + 1.1f * fsin(v->p[1])) + 0.35f * fsin(v->p[2] + 1.6f * fsin(v->p[1])) * e + 0.5f * (n - v->s1) * e * e * fminf(1, t * 5)) * e * fminf(1, t * 60); break;
            default: v->p[0] += 820 * dt; v->s1 += (n - v->s1) * 0.4f; x = (fsin(v->p[0]) * 0.7f + (n - v->s1) * 0.4f) * e; break;
            }
            buf[i] = x;
        }
        for (int i = 0; i < 3; i++) v->p[i] -= floorf(v->p[i]);
        v->env = I->wave == 11 ? (t < v->dur ? 1 : expf(-(t - v->dur) * 5 / d)) : expf(-t * 5 / d);
        if (v->env * v->amp < 0.0012f) v->on = 0;
        break; }
    }
    v->t += BLK * dt;
    float gl = v->amp * g * v->l, gr = v->amp * g * v->r, gs = v->amp * g * I->send;
    for (int i = 0; i < BLK; i++) { L[i] += buf[i] * gl; R[i] += buf[i] * gr; S[i] += buf[i] * gs; }
}
/* the hall: a large one. Eight long echoes that feed each other, dull with distance */
static void hall(const float *S, float *L, float *R) {
    static const int n[8] = {1543, 1801, 2089, 2411, 2777, 3181, 3559, 3907};
    static float line[8][4096], pre[2048], ap[2][512], lp[8], low, fb[8];
    static u32 at;
    if (fb[0] == 0) for (int k = 0; k < 8; k++) fb[k] = powf(10, -3 * (float)n[k] / (SR * 2.5f));
    for (int i = 0; i < BLK; i++, at++) {
        low += (S[i] - low) * 0.018f;                   /* the lowest notes stay dry, or it all turns to mud */
        pre[at & 2047] = S[i] - low * 0.8f;
        float x = pre[(at - 1100) & 2047], y[8], sum = 0;
        for (int k = 0; k < 2; k++) { float o = ap[k][(at - (k ? 163 : 397)) & 511], w = x + o * 0.6f; ap[k][at & 511] = w; x = o - w * 0.6f; }
        for (int k = 0; k < 8; k++) { float o = line[k][(at - (u32)n[k]) & 4095]; lp[k] += (o - lp[k]) * 0.52f; y[k] = lp[k] * fb[k]; sum += y[k]; }
        sum *= 0.25f;
        for (int k = 0; k < 8; k++) line[k][at & 4095] = x * 0.35f + y[k] - sum;
        L[i] += (y[0] - y[2] + y[4] - y[6]) * 0.85f; R[i] += (y[1] - y[3] + y[5] - y[7]) * 0.85f;
    }
}

/* ---------- noises: each a few layers ---------- */
enum { G_NOISE, G_TONE, G_METAL };
typedef struct { int on, type; float f0, f1, dur, atk, vol, q, l, r, t, delay, p, p2, s1, s2; } Grain;
static Grain gr[40];
static void grain_add(int type, float f0, float f1, float dur, float atk, float vol, float q, float pan, float delay) {
    int b = 0;
    for (int i = 0; i < LEN(gr); i++) { if (!gr[i].on) { b = i; break; } if (gr[i].t > gr[b].t) b = i; }
    float a = (clampf(pan, -1, 1) + 1) * 0.7853982f;
    gr[b] = (Grain){1, type, f0, f1, dur, atk, vol, q, cosf(a) * 1.4f, sinf(a) * 1.4f, 0, delay, 0, 0, 0, 0};
}
static void grain_run(Grain *g, float *L, float *R, float *S) {
    if (g->delay > 0) { g->delay -= BLK / SR; return; }
    float u = g->t / g->dur;
    if (u >= 1) { g->on = 0; return; }
    float f = g->f0 * powf(g->f1 / g->f0, u), w = tanf(3.14159f * fminf(f, 18000) / SR), k = g->q, a1 = 1 / (1 + w * (w + k)), a2 = w * a1, a3 = w * a2;
    for (int i = 0; i < BLK; i++) {
        float t = g->t, v = t / g->dur, e = (t < g->atk ? t / g->atk : 1) * (1 - v) * (1 - v), x;
        if (g->type == G_NOISE) { float n = nz1(), v3x = n - g->s2, v1 = a1 * g->s1 + a2 * v3x, v2 = g->s2 + a2 * g->s1 + a3 * v3x; g->s1 = 2 * v1 - g->s1; g->s2 = 2 * v2 - g->s2; x = v1 * (0.6f + k); }
        else if (g->type == G_TONE) { g->p += f / SR; x = fsin(g->p); }
        else { g->p += f / SR; g->p2 += f * 2.417f / SR; x = fsin(g->p + 0.35f * (1 - v) * fsin(g->p2)) * 0.7f + 0.3f * fsin(g->p2 * 1.31f) * (1 - v); }
        x *= e * g->vol; g->t += 1 / SR;
        L[i] += x * g->l; R[i] += x * g->r; S[i] += x * 0.16f;
    }
}

/* ---------- everything together, called from the audio thread ---------- */
static float syn_music = 1, syn_noise = 1;
static float syn_duck = 1, syn_fader = 1;
static void synth_block(float *out) {
    float L[BLK] = {0}, R[BLK] = {0}, S[BLK] = {0};
    for (int d = 0; d < NDECKS; d++) {
        Deck *k = &decks[d];
        const Song *s = &songs[d];
        if (!k->on) continue;
        if (k->gain < k->goal) k->gain = fminf(k->goal, k->gain + BLK / SR / k->up); else if (k->gain > k->goal) k->gain = fmaxf(k->goal, k->gain - BLK / SR / k->down);
        if (k->goal <= 0 && k->gain <= 0.0001f) { k->on = 0; for (int i = 0; i < NVOICE; i++) if (vo[i].on && vo[i].deck == d) vo[i].on = 0; continue; }
        while (k->i < s->n && s->ev[k->i].at <= k->pos) { const Ev *e = &s->ev[k->i++]; if (syn_mask >> e->layer & 1) voice_start(d, e, s->bps); }
        k->pos += BLK / SR * s->bps;
        if (k->pos >= s->end) { if (s->loops) { k->pos -= s->end - s->from; k->i = 0; while (k->i < s->n && s->ev[k->i].at < s->from) k->i++; } else if (k->pos > s->end + 6 * s->bps) { k->goal = 0; k->gain = 0; } }
    }
    for (int i = 0; i < NVOICE; i++) if (vo[i].on) voice_run(&vo[i], decks[vo[i].deck].gain * songs[vo[i].deck].gain * syn_music * syn_duck, L, R, S);
    float NL[BLK] = {0}, NR[BLK] = {0};
    for (int i = 0; i < LEN(gr); i++) if (gr[i].on) grain_run(&gr[i], NL, NR, S);
    hall(S, L, R);
    /* a hand on the fader, one block ahead, so that a tutti is loud but never harsh */
    static float hold[BLK * 2];
    float pk = 0, was = syn_fader;
    for (int i = 0; i < BLK; i++) { L[i] = (L[i] + NL[i] * syn_noise) * 0.62f; R[i] = (R[i] + NR[i] * syn_noise) * 0.62f; pk = fmaxf(pk, fmaxf(fabsf(L[i]), fabsf(R[i]))); }
    float want = pk > 0.80f ? 0.80f / pk : 1;
    syn_fader = want < was ? want : was + (want - was) * 0.0035f;
    for (int i = 0; i < BLK; i++) {
        float k = was + (syn_fader - was) * (float)(i + 1) / BLK;
        out[i * 2] = clampf(hold[i * 2] * k, -0.98f, 0.98f); out[i * 2 + 1] = clampf(hold[i * 2 + 1] * k, -0.98f, 0.98f);
        hold[i * 2] = L[i]; hold[i * 2 + 1] = R[i];
    }
}
static void synth_cb(float *lr, int frames) {
    static float b[BLK * 2];
    static int at = BLK;
    for (int i = 0; i < frames; i++) { if (at == BLK) { if (syn_ready) synth_block(b); else memset(b, 0, sizeof b); at = 0; } lr[i * 2] = b[at * 2]; lr[i * 2 + 1] = b[at * 2 + 1]; at++; }
}
#endif
