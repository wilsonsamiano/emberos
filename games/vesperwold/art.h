/* Vesperwold's pictures, all painted here when the game starts: no image
 * files. Shapes are laid down in a small pixel canvas with four-step shading
 * from a light in the upper left, then outlined. */
#ifndef VW_ART_H
#define VW_ART_H
#include "world.h"
#include "eg.h"

typedef struct { u32 c[4]; } Ramp;                      /* shadow, dark, plain, light */
#define PX(r, g, b) (0xFF000000u | (u32)(r) << 16 | (u32)(g) << 8 | (u32)(b))
static int cr(u32 c) { return c >> 16 & 255; }
static int cg(u32 c) { return c >> 8 & 255; }
static int cb(u32 c) { return c & 255; }
static u32 mix(u32 a, u32 b, float t) { return PX((int)(cr(a) + (cr(b) - cr(a)) * t), (int)(cg(a) + (cg(b) - cg(a)) * t), (int)(cb(a) + (cb(b) - cb(a)) * t)); }
static u32 mul(u32 a, float f) { return PX(clampi((int)(cr(a) * f), 0, 255), clampi((int)(cg(a) * f), 0, 255), clampi((int)(cb(a) * f), 0, 255)); }
static Ramp ramp(u32 c) { return (Ramp){{mix(mul(c, 0.42f), PX(40, 22, 70), 0.3f), mix(mul(c, 0.72f), PX(60, 34, 90), 0.14f), c, mix(c, PX(255, 246, 205), 0.4f)}}; }

#define CMAX 144
typedef struct { int w, h; u32 p[CMAX * CMAX]; } Canvas;
static Canvas cv;
static void cv_new(int w, int h) { cv.w = w; cv.h = h; memset(cv.p, 0, sizeof(u32) * (size_t)(w * h)); }
static void pset(int x, int y, u32 c) { if (x >= 0 && y >= 0 && x < cv.w && y < cv.h) cv.p[y * cv.w + x] = c; }
static u32 pget(int x, int y) { return x >= 0 && y >= 0 && x < cv.w && y < cv.h ? cv.p[y * cv.w + x] : 0; }
static void box(int x, int y, int w, int h, u32 c) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pset(i, j, c); }
/* a block with a lit left and a dark right side */
static void slab(int x, int y, int w, int h, Ramp r) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pset(x + i, y + j, r.c[i == 0 && w > 2 ? 3 : i >= w - (w > 5 ? 2 : 1) ? 1 : j == h - 1 ? 1 : 2]);
}
static void ell(float cx, float cy, float rx, float ry, Ramp r) {
    for (int y = (int)(cy - ry - 1); y <= (int)(cy + ry + 1); y++) for (int x = (int)(cx - rx - 1); x <= (int)(cx + rx + 1); x++) {
        float u = (x + 0.5f - cx) / rx, v = (y + 0.5f - cy) / ry, d = u * u + v * v;
        if (d > 1) continue;
        float l = -u * 0.55f - v * 0.8f;
        pset(x, y, r.c[l > 0.52f ? 3 : l > -0.18f ? 2 : l > -0.66f ? 1 : 0]);
    }
}
static void line(float x0, float y0, float x1, float y1, int w, u32 c) {
    float l = hypotf(x1 - x0, y1 - y0);
    int n = (int)(l * 2) + 1;
    for (int i = 0; i <= n; i++) { int x = (int)floorf(x0 + (x1 - x0) * i / n), y = (int)floorf(y0 + (y1 - y0) * i / n); box(x - (w - 1) / 2, y - (w - 1) / 2, w, w, c); }
}
static void tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c) {
    int a = (int)fminf(x0, fminf(x1, x2)), b = (int)fmaxf(x0, fmaxf(x1, x2)), t = (int)fminf(y0, fminf(y1, y2)), u = (int)fmaxf(y0, fmaxf(y1, y2));
    for (int y = t; y <= u; y++) for (int x = a; x <= b; x++) {
        float X = x + 0.5f, Y = y + 0.5f;
        float d0 = (x1 - x0) * (Y - y0) - (y1 - y0) * (X - x0), d1 = (x2 - x1) * (Y - y1) - (y2 - y1) * (X - x1), d2 = (x0 - x2) * (Y - y2) - (y0 - y2) * (X - x2);
        if ((d0 >= 0 && d1 >= 0 && d2 >= 0) || (d0 <= 0 && d1 <= 0 && d2 <= 0)) pset(x, y, c);
    }
}
/* a line around the figure, in a darker tone of what it touches */
static void outline(void) {
    static u32 q[CMAX * CMAX];
    memcpy(q, cv.p, sizeof(u32) * (size_t)(cv.w * cv.h));
    for (int y = 0; y < cv.h; y++) for (int x = 0; x < cv.w; x++) if (!(q[y * cv.w + x] >> 24)) {
        u32 n = 0;
        if (x > 0 && q[y * cv.w + x - 1] >> 24 == 255) n = q[y * cv.w + x - 1];
        if (x < cv.w - 1 && q[y * cv.w + x + 1] >> 24 == 255) n = q[y * cv.w + x + 1];
        if (y > 0 && q[(y - 1) * cv.w + x] >> 24 == 255) n = q[(y - 1) * cv.w + x];
        if (y < cv.h - 1 && q[(y + 1) * cv.w + x] >> 24 == 255) n = q[(y + 1) * cv.w + x];
        if (n) cv.p[y * cv.w + x] = mix(mul(n, 0.28f), PX(26, 16, 40), 0.55f);
    }
}
/* leaves, stone grain: nudge pixels a step lighter or darker */
static void grain(int x0, int y0, int w, int h, int every, float up, float dn, u32 s) {
    for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) { u32 c = pget(x, y); if (!(c >> 24)) continue; u32 k = whash(x, y, s) % (u32)every; if (k == 0) pset(x, y, mul(c, up)); else if (k == 1) pset(x, y, mul(c, dn)); }
}
static SDL_Texture *cv_tex(void) {
    SDL_Texture *t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, cv.w, cv.h);
    if (!t) return NULL;
    SDL_UpdateTexture(t, NULL, cv.p, cv.w * 4);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    return t;
}

/* ---------- people: 3 directions (down, up, right) x 7 poses in one sheet ---------- */
enum { F_STAND, F_STEP1, F_STEP2, F_SWING, F_CAST, F_KNEEL, NFRAMES };
#define PW 40
#define PH 40
static const u32 SKINS[5] = {PX(255, 219, 184), PX(240, 192, 148), PX(206, 150, 104), PX(156, 104, 72), PX(108, 72, 54)};
static const u32 HAIRS[6] = {PX(58, 42, 46), PX(140, 78, 40), PX(238, 190, 92), PX(206, 78, 48), PX(96, 128, 190), PX(218, 214, 226)};
static const u32 JOBC[NJOBS] = {PX(126, 146, 178), PX(190, 58, 62), PX(236, 230, 216), PX(104, 74, 158), PX(84, 142, 82)};
static void person(int dir, int f, int skin, int hair, int style, int job) {
    cv_new(PW, PH);
    Ramp sk = ramp(SKINS[skin % 5]), hr = ramp(HAIRS[hair % 6]), cl = ramp(JOBC[job]), boot = ramp(PX(92, 62, 48)), steel = ramp(PX(176, 188, 208)), gold = ramp(PX(232, 184, 84)), wood = ramp(PX(150, 100, 60)), dark = ramp(PX(66, 58, 84));
    int robe = job == J_MENDER || job == J_KINDLER, cx = 20, dy = f == F_KNEEL ? 5 : 0, bob = f == F_STEP1 || f == F_STEP2 ? -1 : 0, side = dir == 2;
    int y0 = 37;                                        /* the ground */
    Ramp pants = job == J_VANGUARD ? steel : job == J_DUELIST ? dark : ramp(PX(120, 92, 66));
    int l1 = f == F_STEP1 ? 2 : 0, l2 = f == F_STEP2 ? 2 : 0;
    /* weapon behind the body when seen from the back */
    int hx = side ? cx + 3 : cx + 7, hy = 26 + dy + bob;
    if (f == F_SWING) { hx = side ? cx + 9 : cx + 6; hy = dir == 1 ? 19 : dir == 0 ? 29 : 24; }
    if (f == F_CAST) { hx = side ? cx + 7 : cx + 8; hy = 19; }
    /* legs */
    if (f == F_KNEEL) { slab(cx - 5, y0 - 4, 5, 4, pants); slab(cx + 1, y0 - 4, 5, 4, pants); box(cx - 5, y0 - 1, 11, 1, boot.c[1]); }
    else if (side) {
        int a = f == F_STEP1 ? 3 : f == F_STEP2 ? -2 : 0;
        slab(cx - 2 - a, y0 - 7, 4, 5, ramp(pants.c[1])); slab(cx - 2 - a, y0 - 2, 5, 2, ramp(boot.c[1]));
        slab(cx - 1 + a, y0 - 7, 4, 5, pants); slab(cx - 1 + a, y0 - 2, 5, 2, boot);
    } else {
        slab(cx - 5, y0 - 7, 4, 5 - l1, pants); slab(cx - 5, y0 - 2 - l1, 4, 2, boot);
        slab(cx + 1, y0 - 7, 4, 5 - l2, pants); slab(cx + 1, y0 - 2 - l2, 4, 2, boot);
    }
    int by = 20 + dy + bob;                             /* top of the body */
    if (style == 1 && dir == 1) ell(cx, by + 1, 6.5f, 7, hr);
    /* body */
    int bw = side ? 8 : 11;
    slab(cx - bw / 2, by, bw, 11, cl);
    if (robe) { for (int j = 0; j < 9; j++) { int w = bw + j / 2; int sway = f == F_STEP1 ? j / 5 : f == F_STEP2 ? -j / 5 : 0; if (by + 7 + j < y0 - 1) slab(cx - w / 2 + sway, by + 7 + j, w, 1, cl); } box(cx - bw / 2 - 1, by + 8 + (f == F_KNEEL ? 0 : 6), bw + 3, 1, gold.c[2]); }
    box(cx - bw / 2, by + 7, bw, 1, robe ? gold.c[1] : boot.c[1]);
    if (!side && dir == 0) {
        if (job == J_VANGUARD) { box(cx - 1, by + 1, 3, 6, steel.c[3]); }
        if (job == J_DUELIST) { line(cx - 4, by, cx, by + 6, 1, cl.c[3]); line(cx + 4, by, cx, by + 6, 1, cl.c[1]); box(cx - 1, by, 3, 3, PX(240, 232, 220)); }
        if (job == J_MENDER) { box(cx, by, 1, 12, gold.c[2]); }
        if (job == J_KINDLER) { box(cx, by + 2, 1, 1, PX(255, 170, 60)); box(cx, by + 4, 1, 1, PX(255, 170, 60)); }
        if (job == J_STRIDER) line(cx - 5, by, cx + 4, by + 7, 1, boot.c[2]);
    }
    if (job == J_STRIDER && dir == 1) { slab(cx - 1, by - 1, 4, 9, boot); box(cx - 1, by - 3, 1, 3, PX(240, 232, 220)); box(cx + 1, by - 4, 1, 4, PX(220, 90, 70)); }
    /* the arm away from the weapon */
    int ay = by + 1, sw = f == F_STEP1 ? 1 : f == F_STEP2 ? -1 : 0;
    if (!side) { ell(cx - 7, ay + 3 + sw, 2.4f, 4, cl); box(cx - 8, ay + 6 + sw, 2, 2, sk.c[2]); }
    /* head */
    float hy0 = 12 + dy + bob;
    if (style == 1 && dir != 1) { slab(cx - 8, (int)hy0, 3, 11, hr); if (!side) slab(cx + 6, (int)hy0, 3, 11, hr); }
    if (style == 2 && side) ell(cx - 8, hy0 + 1, 3, 4.5f, hr);
    ell(cx + 0.5f, hy0, 7.4f, 7.2f, sk);
    if (dir == 0) {
        box(cx - 4, (int)hy0 + 1, 2, 3, PX(38, 28, 48)); box(cx + 3, (int)hy0 + 1, 2, 3, PX(38, 28, 48));
        pset(cx - 4, (int)hy0 + 1, PX(255, 255, 255)); pset(cx + 3, (int)hy0 + 1, PX(255, 255, 255));
        pset(cx - 5, (int)hy0 + 4, mix(sk.c[2], PX(255, 110, 100), 0.45f)); pset(cx + 5, (int)hy0 + 4, mix(sk.c[2], PX(255, 110, 100), 0.45f));
    } else if (side) { box(cx + 4, (int)hy0 + 1, 2, 3, PX(38, 28, 48)); pset(cx + 4, (int)hy0 + 1, PX(255, 255, 255)); }
    /* hair: a cap over the head, open at the face */
    for (int y = -9; y <= 7; y++) for (int x = -9; x <= 9; x++) {
        float u = (x + 0.0f) / 8.2f, v = (y + 1.0f) / 8.0f;
        if (u * u + v * v > 1) continue;
        int face = dir == 0 ? y > -2 + (style == 2 ? abs(x) % 3 : (x + 9) % 4 == 0) && abs(x) < 7 - (y < 1) : side ? x > 0 - (y > 2) && y > -2 + (x % 3 == 0) : y > 6;
        if (dir == 0 && y > 3 && style != 1) face = 1;
        if (side && y > 4 && style != 1) face = 1;
        if (!face) { float l = -u * 0.5f - v * 0.8f; pset(cx + x, (int)hy0 + y, hr.c[l > 0.5f ? 3 : l > -0.25f ? 2 : 1]); }
    }
    if (style == 2) for (int k = -2; k <= 2; k++) tri(cx + k * 3.0f - 2, hy0 - 6, cx + k * 3.0f + 2, hy0 - 6, cx + k * 4.4f, hy0 - 11 + abs(k), hr.c[2 + (k < 0)]);
    /* headwear */
    int top = (int)hy0;
    if (job == J_VANGUARD) {
        for (int y = -9; y <= -2; y++) for (int x = -9; x <= 9; x++) { float u = x / 8.8f, v = (y + 0.5f) / 9.0f; if (u * u + v * v <= 1) { float l = -u * 0.6f - v * 0.7f; pset(cx + x, top + y, steel.c[l > 0.7f ? 3 : l > 0.1f ? 2 : 1]); } }
        box(cx - 8, top - 2, 17, 1, steel.c[1]);
        if (dir != 2) { slab(cx - 9, top - 2, 2, 5, steel); slab(cx + 8, top - 2, 2, 5, steel); } else slab(cx - 7, top - 2, 6, 6, steel);
        Ramp pl = ramp(PX(214, 66, 58)); ell(side ? cx - 4 : cx + 0.5f, top - 10, side ? 5 : 2, 3.4f, pl);
    } else if (job == J_DUELIST) { box(cx - 7, top - 4, 16, 2, PX(236, 196, 92)); if (side || dir == 1) { line(cx - 7, top - 3, cx - 12, top + 1 + sw, 1, PX(236, 196, 92)); line(cx - 7, top - 2, cx - 11, top + 4, 1, PX(200, 150, 60)); } }
    else if (job == J_MENDER) { box(cx - 7, top - 4, 16, 1, gold.c[2]); if (dir != 1) { int gx = side ? cx + 6 : cx; box(gx, top - 5, 2, 2, PX(120, 220, 220)); } }
    else if (job == J_KINDLER) {
        ell(cx + 0.5f, top - 4, 12, 3.2f, cl);
        for (int k = 0; k < 11; k++) { int w = 13 - k; int lean = k * k / 22; slab(cx - w / 2 - lean, top - 6 - k, w, 1, cl); }
        box(cx - 6, top - 6, 13, 1, PX(255, 170, 60));
    } else if (job == J_STRIDER) {
        for (int y = -9; y <= -3; y++) for (int x = -9; x <= 9; x++) { float u = x / 8.6f, v = (y + 0.5f) / 9.2f; if (u * u + v * v <= 1) pset(cx + x, top + y, cl.c[-u * 0.6f - v * 0.7f > 0.6f ? 3 : x > 4 ? 1 : 2]); }
        if (side) box(cx + 2, top - 4, 10, 1, cl.c[1]); else box(cx - 9, top - 3, 19, 1, cl.c[1]);
        line(cx - 5, top - 6, cx - 10, top - 12, 1, PX(236, 96, 72)); line(cx - 4, top - 6, cx - 9, top - 13, 1, PX(255, 190, 120));
    }
    /* weapon, then the hand and arm over it */
    float ax = 0.75f, avy = 0.95f;                      /* which way it points */
    if (side) { ax = 0.8f; avy = 0.7f; }
    if (f == F_SWING) { ax = side ? 1 : 0.35f; avy = side ? 0.05f : dir == 1 ? -1 : 1; }
    if (f == F_CAST) { ax = 0.15f; avy = -1; }
    if (f != F_KNEEL) switch (job) {
    case J_VANGUARD: line(hx, hy, hx + ax * 10, hy + avy * 10, 2, steel.c[3]); line(hx + 1, hy, hx + 1 + ax * 9, hy + avy * 9, 1, steel.c[1]); line(hx - avy * 2, hy + ax * 2, hx + avy * 3, hy - ax * 3, 1, gold.c[2]); break;
    case J_DUELIST: line(hx, hy, hx + ax * 7, hy + avy * 7, 1, steel.c[3]); line(hx + 1, hy, hx + 1 + ax * 6, hy + avy * 6, 1, steel.c[1]);

        if (!side) { line(cx - 8, hy, cx - 8 - ax * 6, hy + avy * 6, 1, steel.c[3]); }
        break;
    case J_MENDER: case J_KINDLER: {
        float ln = job == J_MENDER ? 13 : 8;
        if (f == F_STAND || f == F_STEP1 || f == F_STEP2) { ax = 0.05f; avy = -1; }
        line(hx - ax * ln * 0.55f, hy - avy * ln * 0.55f, hx + ax * ln, hy + avy * ln, 1, wood.c[2]); line(hx + 1 - ax * ln * 0.55f, hy - avy * ln * 0.55f, hx + 1 + ax * ln, hy + avy * ln, 1, wood.c[1]);
        ell(hx + ax * ln + 0.5f, hy + avy * ln, job == J_MENDER ? 2.6f : 2.2f, job == J_MENDER ? 2.6f : 2.2f, ramp(job == J_MENDER ? PX(120, 220, 210) : PX(255, 140, 50))); break; }
    case J_STRIDER: { float bx = hx + 1; for (int k = -8; k <= 8; k++) { int o = (int)(4 - k * k / 16.0f); pset((int)bx + o, hy + k, wood.c[3]); pset((int)bx + o - 1, hy + k, wood.c[1]); } line(bx, hy - 8, bx - (f == F_SWING ? 0 : 0), hy + 8, 1, PX(230, 226, 214)); if (f == F_SWING) line(hx, hy, hx + 9, hy, 1, PX(240, 232, 220)); break; }
    }
    if (side) { ell(f == F_SWING || f == F_CAST ? cx + 4 : cx + 0.5f, f == F_CAST ? by + 1 : by + 4, f == F_SWING ? 5 : 2.6f, f == F_SWING ? 2.4f : 4, cl); box(hx - 1, hy - 1, 3, 3, sk.c[2]); }
    else { ell(cx + 7.5f, f == F_CAST ? by : ay + 3 - sw, 2.4f, 4, cl); box(hx - 1, hy - 1, 3, 3, sk.c[2]); }
    if (job == J_VANGUARD && f != F_KNEEL) {            /* shield on the other arm */
        if (dir == 0) { ell(cx - 8, by + 6, 4.6f, 6, ramp(PX(74, 104, 168))); box(cx - 9, by + 2, 2, 9, gold.c[2]); }
        else if (side) { ell(cx + 2, by + 7, 3.6f, 5.6f, ramp(PX(74, 104, 168))); box(cx + 2, by + 3, 1, 9, gold.c[2]); }
        else ell(cx - 9, by + 6, 2.6f, 6, ramp(PX(74, 104, 168)));
        if (!side) { ell(cx - 5.5f, by + 1.5f, 3, 2.4f, steel); ell(cx + 6.5f, by + 1.5f, 3, 2.4f, steel); }
    }
    outline();
}
typedef struct { int key; SDL_Texture *t; unsigned used; } Sheet;
static Sheet sheets[20];
static SDL_Texture *person_sheet(int skin, int hair, int style, int job) {
    int key = 1 + skin + hair * 8 + style * 64 + job * 256, lru = 0;
    for (int i = 0; i < LEN(sheets); i++) { if (sheets[i].key == key) { sheets[i].used = eg.frame; return sheets[i].t; } if (sheets[i].used < sheets[lru].used) lru = i; }
    Sheet *s = &sheets[lru];
    if (s->t) SDL_DestroyTexture(s->t);
    s->t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, PW * NFRAMES, PH * 3);
    if (!s->t) { s->key = 0; return NULL; }
    SDL_SetTextureBlendMode(s->t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(s->t, SDL_ScaleModeNearest);
    for (int d = 0; d < 3; d++) for (int f = 0; f < NFRAMES; f++) { person(d, f, skin, hair, style, job); SDL_Rect r = {f * PW, d * PH, PW, PH}; SDL_UpdateTexture(s->t, &r, cv.p, PW * 4); }
    s->key = key; s->used = eg.frame;
    return s->t;
}

/* ---------- monsters: seen from the side, facing right; stand, two steps, strike ---------- */
#define MW 64
#define MH 64
static SDL_Texture *mob_tex[NMOBS];
static void boar(int f, float s, u32 col, u32 moss, int spikes) {
    Ramp b = ramp(col), d = ramp(mul(col, 0.7f)), tusk = ramp(PX(244, 234, 208)), th = ramp(moss);
    float cx = 30, g = 60, lean = f == 3 ? 5 : 0;
    int a = f == 1 ? 2 : f == 2 ? -2 : 0;
    for (int k = 0; k < 4; k++) { float x = cx + (k < 2 ? -11 : 7) * s + (k & 1 ? 5 : 0) * s + (k & 1 ? a : -a); slab((int)x, (int)(g - 8 * s), (int)(4 * s), (int)(8 * s), k & 1 ? d : b); }
    ell(cx - 2 * s, g - 14 * s, 15 * s, 9.5f * s, b);
    ell(cx + 6 * s + lean, g - 15 * s, 9 * s, 9 * s, b);
    ell(cx + 14 * s + lean, g - 12 * s, 7.5f * s, 6.5f * s, b);
    ell(cx + 20 * s + lean, g - 10 * s, 3 * s, 3.4f * s, ramp(PX(206, 140, 126)));
    tri(cx + 9 * s + lean, g - 18 * s, cx + 13 * s + lean, g - 19 * s, cx + 8 * s + lean, g - 25 * s, d.c[2]);
    line(cx + 17 * s + lean, g - 7 * s, cx + 21 * s + lean, g - 14 * s, s > 1.2f ? 3 : 2, tusk.c[3]);
    box((int)(cx + 14 * s + lean), (int)(g - 14 * s), s > 1.2f ? 3 : 2, 2, PX(255, 210, 90));
    for (int k = 0; k < spikes; k++) { float x = cx - 14 * s + k * 22 * s / spikes, y = g - 21 * s - (k > spikes / 4 && k < spikes * 3 / 4 ? 2 : 0) * s; tri(x - 2.5f * s, y + 4 * s, x + 2.5f * s, y + 4 * s, x - 2 * s, y - 4 * s, th.c[2 + (k & 1)]); }
    line(cx - 16 * s, g - 15 * s, cx - 20 * s, g - 19 * s, 1, d.c[1]);
}
static void monster(int m, int f) {
    cv_new(MW, MH);
    float g = 60;                                       /* the ground */
    int cx = 32;
    if (m == M_HOPPER) {
        Ramp b = ramp(PX(222, 184, 128)), w = ramp(PX(250, 236, 208)), d = ramp(PX(178, 130, 86));
        float up = f == 1 ? 5 : f == 2 ? 1 : f == 3 ? 3 : 0, st = f == 3 ? 4 : 0;
        ell(cx - 5, g - 3 - up * 0.6f, 6, 3, d);
        ell(cx - 2, g - 9 - up, 9, 8, b); ell(cx - 1, g - 6 - up, 6, 5, w); ell(cx - 10, g - 9 - up, 3.6f, 3.6f, w);
        ell(cx + 6 + st, g - 14 - up, 6.4f, 6, b);
        float e = f == 1 ? 4 : 0;
        ell(cx + 3 + st - e, g - 24 - up + e, 2.2f, 7, b); ell(cx + 8 + st - e, g - 24 - up + e, 2.2f, 7, d); box((int)(cx + 3 + st - e), (int)(g - 27 - up + e), 1, 6, PX(236, 150, 140));
        box((int)(cx + 8 + st), (int)(g - 16 - up), 2, 3, PX(40, 26, 40)); pset((int)(cx + 8 + st), (int)(g - 16 - up), PX(255, 255, 255)); pset((int)(cx + 12 + st), (int)(g - 13 - up), PX(220, 100, 110));
        ell(cx + 4 + st, g - 2 - up * 0.5f, 3.6f, 2, b);
    } else if (m == M_BEETLE) {
        Ramp s = ramp(PX(52, 142, 140)), h = ramp(PX(58, 62, 88)), y = ramp(PX(236, 196, 92));
        float st = f == 3 ? 5 : 0;
        for (int k = 0; k < 3; k++) { float x = cx - 9 + k * 8, q = ((f == 1) ^ (k & 1)) && f != 0 ? 2 : 0; line(x, g - 6, x + 2 - q, g, 2, h.c[2]); }
        ell(cx + 10 + st, g - 7, 6, 5.4f, h); line(cx + 14 + st, g - 9, cx + 20 + st, g - 16, 2, h.c[3]); line(cx + 20 + st, g - 16, cx + 18 + st, g - 19, 1, h.c[3]);
        ell(cx - 2 + st / 2, g - 10, 13, 9.5f, s); line(cx - 2 + st / 2, g - 19, cx + 5 + st / 2, g - 3, 1, s.c[0]);
        ell(cx - 7 + st / 2, g - 12, 2.2f, 2, y); ell(cx - 1 + st / 2, g - 6, 1.8f, 1.6f, y); ell(cx + 5 + st / 2, g - 13, 1.8f, 1.8f, y);
        box((int)(cx + 12 + st), (int)g - 9, 2, 2, PX(255, 120, 80));
    } else if (m == M_BOAR) boar(f, 1.0f, PX(134, 92, 72), PX(110, 164, 72), 6);
    else if (m == M_THORNBACK) boar(f, 1.45f, PX(118, 112, 116), PX(150, 60, 86), 9);
    else if (m == M_WISP) {
        float b = f == 1 ? -2 : f == 2 ? 2 : 0, r = f == 3 ? 10 : 8;
        for (int k = 0; k < 3; k++) { float a = k * 2.1f + f; ell(cx + sinf(a) * 7, g - 14 + b + k * 4, 4.5f - k, 5 - k, ramp(PX(70, 150, 214))); }
        ell(cx, g - 24 + b, r, r, ramp(PX(120, 204, 244))); ell(cx, g - 23 + b, r * 0.62f, r * 0.62f, ramp(PX(226, 250, 255)));
        tri(cx - 6, g - 29 + b, cx + 6, g - 29 + b, cx - 3 + f, g - 42 + b, PX(120, 204, 244));
        box(cx - 1, (int)(g - 25 + b), 2, 4, PX(30, 50, 100)); box(cx + 4, (int)(g - 25 + b), 2, 4, PX(30, 50, 100));
    } else if (m == M_BAT) {
        Ramp b = ramp(PX(116, 78, 132)), w = ramp(PX(82, 56, 104));
        float fl = f == 0 ? 0 : f == 1 ? -8 : f == 2 ? 6 : -4, y = g - 24 + (f == 1 ? 2 : 0);
        for (int s = -1; s <= 1; s += 2) { tri(cx, y - 2, cx + s * 20, y - 6 + fl, cx + s * 8, y + 7, w.c[s < 0 ? 2 : 1]); tri(cx + s * 20, y - 6 + fl, cx + s * 17, y + 6 + fl * 0.6f, cx + s * 8, y + 7, w.c[s < 0 ? 2 : 1]); line(cx, y - 2, cx + s * 20, y - 6 + fl, 1, b.c[3]); }
        ell(cx, y, 6, 7, b); tri(cx - 5, y - 4, cx - 1, y - 6, cx - 5, y - 12, b.c[2]); tri(cx + 5, y - 4, cx + 1, y - 6, cx + 5, y - 12, b.c[1]);
        box(cx, (int)y - 3, 2, 2, PX(255, 220, 90)); box(cx + 4, (int)y - 3, 1, 2, PX(255, 220, 90)); pset(cx + 1, (int)y + 2, PX(255, 255, 255)); pset(cx + 3, (int)y + 2, PX(255, 255, 255));
    } else if (m == M_BONES) {
        Ramp b = ramp(PX(224, 220, 196)), r = ramp(PX(64, 108, 112)), l = ramp(PX(250, 200, 90));
        int st = f == 3 ? 4 : 0, a = f == 1 ? 2 : f == 2 ? -2 : 0;
        for (int j = 0; j < 24; j++) { int w = 11 + j / 3; if (j > 20 && 1) { for (int i = 0; i < w; i++) if ((i + a) % 4) pset(cx - w / 2 + i, (int)g - 25 + j, r.c[1]); } else slab(cx - w / 2 + (j > 14 ? a / 2 : 0), (int)g - 25 + j, w, 1, r); }
        for (int k = 0; k < 3; k++) box(cx - 3, (int)g - 23 + k * 3, 8, 1, b.c[2]);
        ell(cx + 1 + st / 2, g - 33, 7.4f, 7, b); box(cx - 1 + st / 2, (int)g - 34, 3, 3, PX(30, 24, 44)); box(cx + 5 + st / 2, (int)g - 34, 3, 3, PX(30, 24, 44)); pset(cx + st / 2, (int)g - 33, PX(110, 240, 220)); pset(cx + 6 + st / 2, (int)g - 33, PX(110, 240, 220));
        for (int k = 0; k < 4; k++) pset(cx + 1 + k * 2 + st / 2, (int)g - 28, PX(60, 50, 60));
        ell(cx + 1 + st / 2, g - 39, 8.5f, 3, r);
        line(cx + 5, g - 21, cx + 13 + st, g - 22 - st, 2, b.c[2]); line(cx + 13 + st, g - 22 - st, cx + 13 + st, g - 17 - st, 1, b.c[1]); ell(cx + 13.5f + st, g - 14 - st, 3.4f, 4, l);
        slab(cx - 11, (int)g - 21, 6, 9, ramp(PX(140, 78, 58))); box(cx - 10, (int)g - 19, 4, 1, PX(244, 230, 190));
    } else {
        Ramp r = ramp(PX(74, 60, 104)), gd = ramp(PX(214, 168, 78)), b = ramp(PX(214, 206, 190));
        int st = f == 3 ? 5 : 0, a = f == 1 ? 1 : f == 2 ? -1 : 0;
        for (int j = 0; j < 42; j++) { int w = 16 + j / 2 + (j > 36 ? 2 : 0); slab(cx - w / 2 + (j > 24 ? a : 0) - 3, (int)g - 42 + j, w, 1, r); }
        for (int k = 0; k < 5; k++) tri(cx - 21 + k * 8, g - 2, cx - 13 + k * 8, g - 2, cx - 17 + k * 8, g + 3, r.c[1]);
        ell(cx - 12, g - 38, 7, 5, gd); ell(cx + 6, g - 38, 7, 5, gd); box(cx - 5, (int)g - 34, 3, 30, gd.c[1]); box(cx - 5, (int)g - 34, 1, 30, gd.c[3]);
        ell(cx - 2 + st / 2, g - 47, 9, 9, r); ell(cx + 1 + st / 2, g - 45, 6, 6.5f, ramp(PX(26, 20, 40)));
        box(cx + st / 2, (int)g - 47, 3, 2, PX(255, 120, 60)); box(cx + 5 + st / 2, (int)g - 47, 2, 2, PX(255, 120, 60));
        line(cx - 8 + st / 2, g - 53, cx - 14 + st / 2, g - 60, 2, b.c[2]); line(cx + 4 + st / 2, g - 54, cx + 9 + st / 2, g - 61, 2, b.c[2]);
        float by = f == 3 ? g - 46 : g - 26;            /* its bell */
        line(cx + 8, g - 34, cx + 19, by - 8, 4, r.c[2]); ell(cx + 20, by - 1, 7, 7.5f, gd); box(cx + 13, (int)by + 4, 15, 3, gd.c[1]); box(cx + 13, (int)by + 4, 15, 1, gd.c[3]); ell(cx + 20.5f, by + 8, 2, 2, ramp(PX(120, 90, 60)));
    }
    outline();
}

/* ---------- things that stand about ---------- */
static SDL_Texture *prop_tex[NPROPS][4];
static int prop_w[NPROPS], prop_h[NPROPS];
static void canopy(float cx, float cy, float r, u32 col, u32 s) {
    Ramp c = ramp(col), d = ramp(mul(col, 0.74f));
    ell(cx, cy + r * 0.35f, r * 1.05f, r * 0.8f, d);
    static const float o[][3] = {{-0.6f, 0.2f, 0.58f}, {0.6f, 0.25f, 0.58f}, {0.0f, 0.3f, 0.66f}, {-0.35f, -0.35f, 0.62f}, {0.4f, -0.3f, 0.58f}, {0, -0.55f, 0.52f}};
    for (int i = 0; i < 6; i++) ell(cx + o[i][0] * r, cy + o[i][1] * r, o[i][2] * r, o[i][2] * r * 0.92f, c);
    grain((int)(cx - r * 1.3f), (int)(cy - r * 1.3f), (int)(r * 2.6f), (int)(r * 2.8f), 7, 1.13f, 0.86f, s);
}
static void window_px(int x, int y, int w, int h) { box(x - 1, y - 1, w + 2, h + 2, PX(84, 54, 44)); box(x, y, w, h, PX(255, 214, 120)); box(x, y, w, 1, PX(255, 240, 180)); box(x + w / 2, y, 1, h, PX(120, 78, 52)); }
static void house(int w, int h, u32 roof, int inn) {
    cv_new(w, h);
    Ramp ro = ramp(roof), wd = ramp(PX(126, 80, 54));
    int wy = h - h * 45 / 100, m = 6;
    box(m, wy - 6, w - m * 2, h - wy + 5, PX(232, 214, 182));
    for (int y = wy - 6; y < h - 1; y++) for (int x = m; x < w - m; x++) if (whash(x / 2, y, 3) % 11 == 0) pset(x, y, PX(214, 192, 158));
    for (int y = h - 7; y < h - 1; y++) for (int x = m; x < w - m; x++) pset(x, y, (x + (y / 3 & 1) * 4) % 8 == 0 || y % 3 == 0 ? PX(96, 92, 104) : PX(142, 138, 146));
    for (int x = m; x < w - m; x += (w - m * 2 - 3) / (inn ? 5 : 3)) slab(x, wy - 6, 3, h - wy + 5, wd);
    box(m, wy + (h - wy) / 2 - 4, w - 2 * m, 2, wd.c[2]);
    int dx = w / 2 - 6;                                 /* the door */
    slab(dx - 1, h - 21, 14, 20, wd); box(dx + 1, h - 19, 10, 18, PX(96, 56, 44)); box(dx + 6, h - 19, 1, 18, PX(72, 40, 36)); box(dx + 9, h - 10, 1, 2, PX(240, 200, 90));
    window_px(m + 8, h - 21, 9, 9); window_px(w - m - 17, h - 21, 9, 9);
    if (inn) { window_px(m + 26, h - 21, 9, 9); window_px(w - m - 35, h - 21, 9, 9); }
    /* the roof: rows of shingles, the ridge lit */
    int rt = inn ? 8 : 6;
    for (int y = rt; y < wy; y++) {
        float k = (float)(y - rt) / (wy - rt);
        int in = (int)((1 - k) * (w * 0.13f));
        for (int x = in; x < w - in; x++) { int row = (y - rt) / 5, seam = (x + (row & 1) * 4) % 8 == 0, lip = (y - rt) % 5 == 4; u32 c = ro.c[lip ? 1 : seam ? 1 : (whash(x / 8, row, 5) % 5 == 0) ? 3 : 2]; if (x > w - in - w / 8) c = mul(c, 0.86f); pset(x, y, c); }
    }
    box((int)(w * 0.13f), rt - 1, w - 2 * (int)(w * 0.13f), 3, ro.c[3]); box(0, wy, w, 1, ro.c[0]); box(m, wy + 1, w - 2 * m, 2, PX(150, 118, 92));
    slab(w - w / 4, 0, 9, rt + 9, ramp(PX(150, 122, 116)));
    if (inn) { for (int k = 0; k < 2; k++) { int x = k ? w * 2 / 3 : w / 4; tri(x - 11, wy - 12, x + 11, wy - 12, x, wy - 28, ro.c[3]); box(x - 7, wy - 14, 15, 11, PX(232, 214, 182)); window_px(x - 3, wy - 12, 7, 7); } }
    outline();
}
static void make_prop(int k, int v) {
    u32 s = (u32)(k * 31 + v * 7 + 1);
    switch (k) {
    case PR_TREE: { cv_new(56, 66); static const u32 c[4] = {PX(92, 154, 70), PX(74, 140, 78), PX(120, 160, 62), PX(208, 146, 60)}; Ramp w = ramp(PX(124, 84, 58)); slab(25, 40, 7, 24, w); tri(20, 65, 37, 65, 28, 52, w.c[1]); canopy(28, 26, 20 + v % 2 * 2, c[v], s); outline(); break; }
    case PR_WILLOW: { cv_new(56, 66); Ramp w = ramp(PX(116, 90, 70)); slab(25, 36, 7, 28, w); canopy(28, 22, 18, PX(136, 170, 92), s); for (int i = 0; i < 13; i++) { int x = 6 + i * 4, l = 18 + (int)(whash(i, v, 4) % 16); for (int y = 0; y < l; y++) pset(x + (y / 9) % 2, 26 + y, (y + i) % 3 ? PX(120, 156, 82) : PX(156, 190, 110)); } outline(); break; }
    case PR_PINE: { cv_new(44, 72); Ramp w = ramp(PX(104, 70, 54)); slab(19, 56, 6, 14, w); for (int t = 0; t < 4; t++) { float y = 58 - t * 13, r = 19 - t * 4; Ramp g = ramp(v & 1 ? PX(52, 112, 88) : PX(62, 122, 80)); tri(22 - r, y, 22 + r, y, 22, y - 21, g.c[2]); tri(22 + r * 0.25f, y, 22 + r, y, 22, y - 21, g.c[1]); tri(22 - r, y, 22 - r * 0.45f, y, 22, y - 20, g.c[3]); for (int x = (int)(22 - r); x < 22 + r; x += 3) pset(x, (int)y + 1, g.c[1]); } grain(0, 0, 44, 60, 8, 1.12f, 0.86f, s); outline(); break; }
    case PR_BUSH: { cv_new(26, 20); Ramp g = ramp(v & 1 ? PX(82, 146, 74) : PX(110, 154, 68)); ell(8, 12, 7, 6, g); ell(17, 12, 7.5f, 6.5f, g); ell(12, 8, 7, 6, g); grain(0, 0, 26, 20, 6, 1.15f, 0.85f, s); if (v > 1) for (int i = 0; i < 6; i++) box(4 + (int)(whash(i, v, 8) % 17), 5 + (int)(whash(i, v, 9) % 9), 2, 2, PX(226, 70, 80)); outline(); break; }
    case PR_STONE: { cv_new(26, 22); Ramp g = ramp(PX(150, 150, 160)); ell(12, 13, 10, 7.5f, g); ell(18, 15, 6, 5, g); if (v & 1) { box(5, 7, 6, 2, PX(104, 150, 84)); box(8, 6, 6, 1, PX(130, 176, 98)); } grain(0, 0, 26, 22, 9, 1.1f, 0.88f, s); outline(); break; }
    case PR_REED: { cv_new(18, 26); for (int i = 0; i < 7; i++) { float x = 3 + i * 2, l = 10 + whash(i, v, 5) % 11; line(9 + (x - 9) * 0.6f, 25, x + (i & 1), 25 - l, 1, i & 1 ? PX(122, 160, 84) : PX(94, 134, 76)); if (i % 3 == 1) box((int)x, (int)(25 - l - 3), 2, 5, PX(132, 84, 54)); } break; }
    case PR_FLOWER: { cv_new(16, 14); static const u32 c[4] = {PX(255, 236, 150), PX(244, 146, 168), PX(172, 160, 250), PX(255, 255, 255)}; for (int i = 0; i < 4; i++) { int x = 2 + (int)(whash(i, v, 5) % 11), y = 3 + (int)(whash(i, v, 6) % 7); box(x, y + 1, 1, 4, PX(74, 130, 62)); pset(x - 1, y, c[v]); pset(x + 1, y, c[v]); pset(x, y - 1, c[v]); pset(x, y + 1, c[v]); pset(x, y, PX(240, 170, 60)); } break; }
    case PR_LAMP: { cv_new(16, 44); Ramp p = ramp(PX(82, 76, 98)); slab(7, 14, 3, 28, p); slab(5, 40, 7, 3, p); box(4, 5, 9, 9, PX(255, 214, 120)); box(5, 6, 4, 5, PX(255, 246, 206)); box(3, 4, 11, 1, p.c[2]); tri(3, 4, 14, 4, 8.5f, -1, p.c[2]); box(3, 14, 11, 1, p.c[1]); outline(); break; }
    case PR_TORCH: { cv_new(16, 34); Ramp p = ramp(PX(120, 84, 60)); slab(7, 14, 3, 18, p); slab(4, 30, 9, 3, ramp(PX(100, 96, 110))); slab(5, 11, 7, 4, ramp(PX(100, 96, 110))); outline(); break; }
    case PR_HOUSE: { static const u32 c[4] = {PX(178, 82, 66), PX(86, 116, 158), PX(160, 112, 62), PX(112, 132, 88)}; house(84, 78, c[v], 0); break; }
    case PR_SHOP: { house(84, 78, PX(92, 104, 128), 0); Ramp w = ramp(PX(150, 100, 60)); slab(58, 50, 14, 11, w); line(60, 58, 69, 52, 2, PX(220, 226, 236)); line(61, 53, 68, 59, 1, PX(110, 80, 60)); outline(); break; }
    case PR_INN: house(124, 104, PX(196, 104, 60), 1); break;
    case PR_BEACON: {
        cv_new(64, 118);
        Ramp s1 = ramp(PX(190, 178, 172)), g = ramp(PX(226, 176, 84));
        for (int y = 38; y < 112; y++) { int w = 22 + (y - 38) / 5; for (int x = 0; x < w; x++) { int row = y / 6, seam = y % 6 == 5 || (x + (row & 1) * 5) % 10 == 0; float u = (float)x / w; pset(32 - w / 2 + x, y, s1.c[seam ? 1 : u < 0.2f ? 3 : u > 0.75f ? 1 : 2]); } }
        slab(12, 108, 40, 8, s1); slab(16, 32, 32, 6, s1); slab(18, 28, 28, 4, g);
        slab(20, 12, 3, 17, g); slab(41, 12, 3, 17, g); tri(14, 12, 50, 12, 32, -4, PX(150, 74, 66)); tri(32, 12, 50, 12, 32, -4, PX(116, 54, 62)); box(14, 12, 37, 2, g.c[3]);
        box(27, 84, 11, 25, PX(74, 48, 50)); ell(32.5f, 85, 5.5f, 5, ramp(PX(74, 48, 50))); box(29, 54, 7, 9, PX(255, 214, 120)); outline(); break; }
    case PR_WAYSTONE: { cv_new(24, 40); Ramp g = ramp(PX(134, 142, 172)); for (int y = 4; y < 36; y++) { int w = 9 + y / 6 - (y < 8 ? 8 - y : 0); slab(12 - w / 2, y, w, 1, g); } slab(3, 35, 18, 4, g); for (int i = 0; i < 4; i++) { box(11, 10 + i * 6, 3, 1, PX(130, 240, 230)); box(i & 1 ? 10 : 13, 12 + i * 6, 1, 2, PX(130, 240, 230)); } outline(); break; }
    case PR_PILLAR: { cv_new(26, 62); Ramp g = ramp(PX(120, 124, 146)); slab(6, 8, 14, 48, g); for (int y = 8; y < 56; y++) { pset(10, y, g.c[1]); pset(15, y, g.c[1]); } slab(3, 3, 20, 6, g); slab(3, 55, 20, 6, g); if (v & 1) { box(4, 1, 12, 9, 0); box(5, 8, 12, 6, 0); } grain(0, 0, 26, 62, 9, 1.12f, 0.85f, s); outline(); break; }
    case PR_CRATE: { cv_new(20, 20); Ramp w = ramp(PX(164, 116, 72)); if (v & 1) { slab(2, 4, 16, 14, w); box(2, 4, 16, 2, w.c[3]); line(3, 7, 16, 17, 1, w.c[1]); box(2, 10, 16, 1, w.c[1]); } else { ell(10, 12, 8, 7, w); box(3, 9, 14, 1, PX(100, 100, 114)); box(3, 14, 14, 1, PX(100, 100, 114)); ell(10, 6, 7, 2.6f, ramp(PX(126, 86, 56))); } outline(); break; }
    case PR_FENCE: cv_new(16, 16); slab(2, 4, 3, 11, ramp(PX(150, 110, 74))); break;
    case PR_WELL: { cv_new(34, 44); Ramp g = ramp(PX(146, 144, 156)), w = ramp(PX(130, 88, 58)); slab(5, 12, 3, 22, w); slab(26, 12, 3, 22, w); ell(17, 34, 14, 8, g); ell(17, 31, 13, 5, ramp(PX(172, 170, 180))); ell(17, 31, 9.5f, 3.2f, ramp(PX(46, 70, 110))); for (int y = 2; y < 13; y++) slab(17 - y - 2, y, y * 2 + 4, 1, ramp(PX(178, 82, 66))); outline(); break; }
    case PR_GATE: { cv_new(72, 60); Ramp g = ramp(PX(132, 128, 150)); slab(4, 10, 14, 48, g); slab(54, 10, 14, 48, g); for (int y = 10; y < 58; y += 7) { box(4, y, 14, 1, g.c[1]); box(54, y, 14, 1, g.c[1]); } slab(0, 2, 72, 10, g); box(18, 12, 36, 46, PX(18, 14, 28)); for (int k = 0; k < 9; k++) box(20 + k * 4, 12, 1, 8 + (k * 5) % 7, PX(74, 70, 92)); ell(36, 7, 5, 4, ramp(PX(214, 168, 78))); grain(0, 0, 72, 60, 11, 1.1f, 0.86f, s); outline(); break; }
    case PR_BONES: { cv_new(18, 12); u32 b = PX(206, 200, 178); if (v & 1) { ell(6, 6, 4, 3.6f, ramp(b)); box(4, 6, 1, 2, PX(30, 24, 40)); box(7, 6, 1, 2, PX(30, 24, 40)); line(10, 9, 16, 6, 1, b); } else { line(2, 9, 13, 4, 1, b); line(3, 4, 14, 9, 1, mul(b, 0.8f)); } outline(); break; }
    }
}

/* ---------- the ground of a zone, painted pixel by pixel ---------- */
static u8 NZ[3][256 * 256];                              /* soft noise that repeats every 256 pixels */
static void make_noise(void) {
    static const int cell[3] = {8, 16, 64};
    for (int k = 0; k < 3; k++) { int c = cell[k], m = 256 / c;
        for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) {
            int gx = x / c, gy = y / c;
            float fx = (float)(x % c) / c, fy = (float)(y % c) / c;
            fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
#define H(a, b) (float)(whash((u32)((a) % m), (u32)((b) % m), 70 + (u32)k) & 255)
            float t = H(gx, gy) * (1 - fx) + H(gx + 1, gy) * fx, u = H(gx, gy + 1) * (1 - fx) + H(gx + 1, gy + 1) * fx;
#undef H
            NZ[k][y * 256 + x] = (u8)(t * (1 - fy) + u * fy);
        } }
}
#define NOISE(k, x, y) NZ[k][((y) & 255) * 256 + ((x) & 255)]
static u32 ground_px(const Zone *z, int zone, int x, int y) {
    int jx = x + (NOISE(0, x, y + 31) - 128) / 26, jy = y + (NOISE(0, x + 97, y) - 128) / 26;
    int t = tile_at(z, jx >> 4, jy >> 4);
    int n0 = NOISE(0, x, y), n1 = NOISE(1, x + 40, y + 9), n2 = NOISE(2, x, y);
    u32 h = whash((u32)x, (u32)y, 5), c;
    int cave = zone == Z_TOLL;
    switch (t) {
    case T_ROCK: {
        int below = 0;
        for (int d = 1; d <= 22 && !below; d++) if (tile_at(z, jx >> 4, (jy + d) >> 4) != T_ROCK) below = d;
        if (below) {                                    /* the face of the cliff */
            c = cave ? PX(82, 74, 104) : PX(140, 118, 104);
            int crack = NOISE(0, x * 3, y / 3), lay = (y + n1 / 24) % 7 == 0;
            float f = 0.62f + 0.02f * below + (crack > 170 ? 0.13f : crack < 80 ? -0.13f : 0) - (lay ? 0.1f : 0);
            if (below > 19) f = cave ? 1.1f : 1.15f;
            return mul(c, f);
        }
        if (cave) return mix(PX(24, 20, 36), PX(34, 28, 50), n1 / 255.0f);
        int lx = (x + n1 / 16) % 14 - 7, ly = (y + n0 / 16 + ((x + n1 / 16) / 14 & 1) * 7) % 14 - 7, lit = -lx - ly * 2;
        c = lit > 8 ? PX(74, 126, 76) : lit > -4 ? PX(56, 104, 70) : lit > -13 ? PX(42, 82, 64) : PX(32, 62, 58);
        return n2 > 150 ? mul(c, 1.08f) : c; }
    case T_WATER: {
        int up = tile_at(z, jx >> 4, (jy - 7) >> 4), shore = 0;
        for (int d = 1; d <= 4 && !shore; d++) if (tile_at(z, (jx + d) >> 4, jy >> 4) != T_WATER || tile_at(z, (jx - d) >> 4, jy >> 4) != T_WATER || tile_at(z, jx >> 4, (jy + d) >> 4) != T_WATER || tile_at(z, jx >> 4, (jy - d) >> 4) != T_WATER) shore = d;
        c = cave ? mix(PX(30, 60, 84), PX(40, 84, 104), n1 / 255.0f) : mix(PX(52, 118, 168), PX(74, 148, 190), n1 / 255.0f);
        if (up != T_WATER && up != T_BRIDGE) return mul(c, 0.7f);
        if (shore == 1) return mix(c, PX(226, 244, 240), cave ? 0.25f : 0.7f);
        if (shore) return mix(c, PX(140, 206, 206), cave ? 0.12f : 0.4f);
        if (n2 < 90) c = mul(c, 0.9f);
        return c; }
    case T_PATH: c = mix(PX(200, 166, 116), PX(178, 142, 98), n1 / 255.0f); if (h % 41 == 0) c = PX(150, 122, 92); else if (h % 53 == 1) c = PX(222, 194, 146);
        for (int d = 2; d <= 2; d++) if (tile_at(z, jx >> 4, (jy - d) >> 4) < T_PATH || tile_at(z, (jx - d) >> 4, jy >> 4) < T_PATH) c = mul(c, 0.86f);
        return c;
    case T_COBBLE: { int row = y / 8, ox = x + (row & 1) * 6, sx = ox % 12, sy = y % 8; u32 k = whash((u32)(ox / 12), (u32)row, 8) & 63; c = cave ? PX(92, 88, 112) : PX(176, 164, 160); c = mul(c, 0.88f + k * 0.0035f); if (sx == 0 || sy == 0) return mul(c, 0.68f); if (sx == 1 || sy == 1) return mul(c, 1.1f); return c; }
    case T_CAVE: { c = mix(PX(70, 62, 88), PX(88, 78, 104), n1 / 255.0f); if (n2 > 150) c = mul(c, 1.08f); if (h % 37 == 0) c = mul(c, 0.75f); if (h % 61 == 1) c = mul(c, 1.25f); if (tile_at(z, jx >> 4, (jy - 5) >> 4) == T_ROCK) c = mul(c, 0.62f); return c; }
    case T_BRIDGE: { int p = x % 6; c = mul(PX(168, 118, 76), 0.86f + (whash((u32)(x / 6), 3, 4) & 31) * 0.009f); if (p == 0) return PX(92, 60, 50); if (tile_at(z, x >> 4, (y - 3) >> 4) != T_BRIDGE || tile_at(z, x >> 4, (y + 3) >> 4) != T_BRIDGE) return p % 3 ? PX(120, 80, 58) : PX(92, 60, 50); return c; }
    case T_MUD: c = mix(PX(122, 122, 78), PX(98, 104, 76), n1 / 255.0f); if (n0 > 190) c = PX(86, 110, 108); if (h % 29 == 0) c = mul(c, 0.8f); return c;
    default: {
        c = t == T_MEADOW ? mix(PX(170, 180, 84), PX(196, 184, 88), n2 / 255.0f) : mix(PX(112, 168, 78), PX(134, 180, 82), n2 / 255.0f);
        if (n1 > 160) c = mul(c, 1.05f); else if (n1 < 88) c = mul(c, 0.94f);
        int gx = x % 8, gy = y % 8; u32 k = whash((u32)(x / 8), (u32)(y / 8), 6);     /* tufts */
        if (k % 5 == 0) { int ax = (int)(k >> 8 & 3) + 1, ay = (int)(k >> 12 & 3) + 1; if ((gx == ax && gy >= ay && gy < ay + 3) || (gx == ax + 2 && gy >= ay + 1 && gy < ay + 3)) return mul(c, 0.8f); if (gx == ax + 1 && gy == ay + 2) return mul(c, 1.12f); }
        if (tile_at(z, jx >> 4, (jy - 6) >> 4) == T_ROCK) c = mul(c, 0.74f);
        return c; }
    }
}
static SDL_Texture *ground_tex[NZONES];
static SDL_Texture *ground(int zone) {
    if (ground_tex[zone]) return ground_tex[zone];
    const Zone *z = &ZN[zone];
    SDL_Texture *t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, z->w * TILE, z->h * TILE);
    if (!t) return NULL;
    enum { ROWS = 16 };
    u32 *b = malloc(sizeof(u32) * (size_t)(z->w * TILE * ROWS));
    if (!b) return NULL;
    Uint32 t0 = SDL_GetTicks();
    for (int y0 = 0; y0 < z->h * TILE; y0 += ROWS) {
        for (int y = 0; y < ROWS; y++) for (int x = 0; x < z->w * TILE; x++) b[y * z->w * TILE + x] = ground_px(z, zone, x, y0 + y);
        SDL_Rect r = {0, y0, z->w * TILE, ROWS};
        SDL_UpdateTexture(t, &r, b, z->w * TILE * 4);
    }
    free(b);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    fprintf(stderr, "vesperwold: painted %s in %u ms\n", ZONE_NAMES[zone], SDL_GetTicks() - t0);
    return ground_tex[zone] = t;
}

static SDL_Texture *glow_tex, *shadow_tex, *icon_tex[NITEMS];
static void item_icon(int it) {
    const Item *I = &ITEMS[it];
    cv_new(20, 20);
    Ramp st = ramp(PX(186, 198, 216)), gd = ramp(PX(232, 184, 84)), wd = ramp(PX(150, 100, 60));
    int tier = I->lvl >= 10 ? 2 : I->lvl >= 5 ? 1 : 0;
    u32 gem = tier == 2 ? PX(255, 130, 60) : tier ? PX(90, 190, 220) : PX(150, 150, 160);
    if (it >= I_SWORD1 && it <= I_SWORD3) { line(6, 14, 16, 4, 3, st.c[2]); line(6, 13, 15, 4, 1, st.c[3]); line(3, 11, 9, 17, 2, gd.c[2]); line(3, 17, 5, 15, 2, wd.c[1]); pset(6, 14, gem); }
    else if (it >= I_KNIFE1 && it <= I_KNIFE3) { line(5, 15, 10, 5, 2, st.c[3]); line(13, 15, 15, 5, 2, st.c[2]); box(3, 14, 4, 2, gem); box(11, 14, 4, 2, gem); }
    else if (it >= I_STAFF1 && it <= I_STAFF3) { line(4, 17, 13, 6, 2, wd.c[2]); ell(14, 5, 3.5f, 3.5f, ramp(gem)); }
    else if (it >= I_WAND1 && it <= I_WAND3) { line(6, 16, 12, 8, 2, wd.c[2]); ell(13, 6, 3, 3, ramp(gem)); pset(17, 3, gem); pset(9, 3, gem); }
    else if (it >= I_BOW1 && it <= I_BOW3) { for (int k = -8; k <= 8; k++) box(12 - k * k / 9, 10 + k, 2, 1, wd.c[2 + tier % 2]); line(5, 2, 5, 18, 1, PX(236, 232, 220)); box(12, 9, 2, 3, gem); }
    else if (I->kind == IK_ARMOUR) { Ramp c = ramp(it == I_CLOTH ? PX(150, 120, 90) : it == I_PADDED ? PX(150, 90, 80) : it == I_RING_MAIL ? PX(160, 170, 190) : PX(90, 70, 150)); slab(5, 4, 10, 13, c); slab(2, 4, 4, 7, c); slab(14, 4, 4, 7, c); box(8, 3, 4, 3, c.c[0]); box(5, 12, 10, 1, gd.c[2]); }
    else if (it == I_COPPER) { ell(10, 11, 6, 6, ramp(PX(206, 122, 74))); ell(10, 11, 3.4f, 3.4f, (Ramp){{0, 0, 0, 0}}); ell(10, 4.5f, 2.4f, 2, ramp(PX(220, 90, 80))); }
    else if (it == I_BEAD) ell(10, 10, 6, 6, ramp(PX(80, 160, 220)));
    else if (it == I_FANG || it == I_TUSK) { for (int k = 0; k < 13; k++) box(5 + k * k / 20, 16 - k, 5 - k / 3, 1, PX(240, 230, 204)); if (it == I_FANG) box(4, 14, 7, 3, gd.c[2]); }
    else if (it == I_BELL) { ell(10, 9, 5.5f, 6, gd); box(4, 13, 12, 2, gd.c[1]); ell(10, 16, 1.6f, 1.6f, wd); }
    else if (I->kind == IK_USE) { Ramp c = ramp(it == I_DRAUGHT ? PX(210, 70, 80) : PX(90, 170, 220)); ell(10, 12, 5.5f, 5.5f, c); box(8, 4, 4, 4, PX(220, 230, 236)); box(8, 2, 4, 2, wd.c[2]); pset(7, 10, PX(255, 255, 255)); }
    else if (it == I_PELT) { ell(10, 10, 7, 6, ramp(PX(222, 184, 128))); grain(0, 0, 20, 20, 5, 1.12f, 0.86f, 3); }
    else if (it == I_SHELL) { ell(10, 11, 7.5f, 6, ramp(PX(52, 142, 140))); line(10, 5, 10, 16, 1, PX(30, 80, 90)); }
    else if (it == I_DUST) for (int k = 0; k < 9; k++) box(4 + (int)(whash((u32)k, 1, 2) % 12), 4 + (int)(whash((u32)k, 2, 2) % 12), 2, 2, k & 1 ? PX(150, 220, 250) : PX(230, 250, 255));
    else { ell(10, 10, 6.5f, 6.5f, ramp(PX(120, 160, 130))); ell(10, 10, 3, 3, ramp(PX(80, 110, 100))); }
    outline();
}
static void make_art(void) {
    make_noise();
    for (int m = 0; m < NMOBS; m++) {
        mob_tex[m] = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, MW * 4, MH);
        SDL_SetTextureBlendMode(mob_tex[m], SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(mob_tex[m], SDL_ScaleModeNearest);
        for (int f = 0; f < 4; f++) { monster(m, f); SDL_Rect r = {f * MW, 0, MW, MH}; SDL_UpdateTexture(mob_tex[m], &r, cv.p, MW * 4); }
    }
    for (int k = 0; k < NPROPS; k++) for (int v = 0; v < 4; v++) { cv_new(1, 1); make_prop(k, v); prop_tex[k][v] = cv_tex(); prop_w[k] = cv.w; prop_h[k] = cv.h; }
    for (int i = 1; i < NITEMS; i++) { item_icon(i); icon_tex[i] = cv_tex(); }
    cv_new(64, 64);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float d = hypotf(x - 31.5f, y - 31.5f) / 32; float a = d < 1 ? (1 - d) * (1 - d) : 0; cv.p[y * 64 + x] = (u32)((int)(a * 7.99f) * 255 / 8) << 24 | 0xFFFFFF; }
    glow_tex = cv_tex(); SDL_SetTextureBlendMode(glow_tex, SDL_BLENDMODE_ADD);
    cv_new(24, 10);
    for (int y = 0; y < 10; y++) for (int x = 0; x < 24; x++) { float u = (x - 11.5f) / 12, v = (y - 4.5f) / 5; if (u * u + v * v < 1) cv.p[y * 24 + x] = 0x50140A28u; }
    shadow_tex = cv_tex();
}
#endif
