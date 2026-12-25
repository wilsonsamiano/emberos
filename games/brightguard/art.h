/* Brightguard's land, houses and icons, painted here when the game starts: no
 * image files. The living are painted by figure.h. Shapes are laid down in a small pixel canvas with four-step shading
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

#define CMAX 512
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
/* at twice the size, with the steps in slanting edges filled in (Scale2x) */
static u32 *cv_up(void) {                                /* at twice the size, corners smoothed */
    static u32 q[CMAX * CMAX * 4];
    for (int y = 0; y < cv.h; y++) for (int x = 0; x < cv.w; x++) {
        u32 c = pget(x, y), u = pget(x, y - 1), d = pget(x, y + 1), l = pget(x - 1, y), r = pget(x + 1, y), *o = q + y * 2 * cv.w * 2 + x * 2;
        int e = u != d && l != r;
        o[0] = e && l == u ? l : c; o[1] = e && u == r ? r : c; o[cv.w * 2] = e && l == d ? l : c; o[cv.w * 2 + 1] = e && d == r ? r : c;
    }
    return q;
}
/* what can't be seen takes the colour next to it, so that a smoothed edge doesn't darken */
static void bleed(u32 *q, int w, int h) {
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        u32 *o = q + y * w + x, c = 0;
        if (*o >> 24) continue;
        if (x && o[-1] >> 24) c = o[-1]; else if (x < w - 1 && o[1] >> 24) c = o[1]; else if (y && o[-w] >> 24) c = o[-w]; else if (y < h - 1 && o[w] >> 24) c = o[w];
        *o = c & 0xFFFFFF;
    }
}
static SDL_Texture *cv_tex(void) {
    u32 *q = cv_up();
    bleed(q, cv.w * 2, cv.h * 2);
    SDL_Texture *t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, cv.w * 2, cv.h * 2);
    if (!t) return NULL;
    SDL_UpdateTexture(t, NULL, q, cv.w * 8);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    return t;
}

/* ---------- things that stand about ---------- */
static SDL_Texture *prop_tex[NPROPS][4], *prop_snow[NPROPS][4];      /* the same things under snow */
static int prop_w[NPROPS], prop_h[NPROPS];
/* Whatever stands about is as large as it is in life, beside the people, in both views. Some pictures are drawn smaller than that and laid on this much larger. */
#define TREE_Z 0.74f
static int tree_no(int kind) { return kind == PR_TREE ? 0 : kind == PR_PINE ? 1 : kind == PR_WILLOW ? 2 : -1; }
/* towers and gates are as large as the houses beside them: how much of that is added to the solid ones as well */
static float big_too(int kind) { return kind == PR_BEACON || kind == PR_LIGHT || kind == PR_MILL ? 1.35f : kind == PR_GATE ? 1.9f : 1; }
static float grown(int kind) {
    switch (kind) {
    case PR_LAMP: return 1.55f; case PR_BEACON: return 1.6f * 1.35f; case PR_MILL: case PR_LIGHT: return 1.5f * 1.35f; case PR_TENT: return 1.15f; case PR_GATE: return 1.5f * 1.9f; case PR_MENHIR: return 1.7f;
    case PR_WAYSTONE: return 1.3f; case PR_BUSH: return 1.3f; case PR_REED: return 1.3f; case PR_STONE: return 1.25f; case PR_TORCH: case PR_PILLAR: case PR_POST: case PR_COLUMN: return 1.3f;
    default: return 1;
    }
}
#include "homes.h"
#include "trees.h"
/* snow lies on whatever faces up, and on what is already the lightest */
static void snow_on(int k, int v) {
    static u32 o[CMAX * CMAX];
    int deep = k == PR_PINE || k == PR_TREE || k == PR_BUSH || k == PR_WILLOW || k == PR_WELL || k == PR_WAYSTONE ? 3 : 2;
    memcpy(o, cv.p, sizeof(u32) * (size_t)(cv.w * cv.h));
    for (int y = 0; y < cv.h - 3; y++) for (int x = 0; x < cv.w; x++) {
        u32 c = o[y * cv.w + x];
        if (!(c >> 24)) continue;
        int up = 0, d = deep + (int)(whash((u32)x / 2, (u32)v, 61) % 2);
        for (int j = 1; j <= d && !up; j++) if (y - j < 0 || !(o[(y - j) * cv.w + x] >> 24)) up = j;
        if (up) pset(x, y, up == 1 ? PX(176, 192, 222) : up == 2 ? PX(255, 255, 255) : PX(232, 240, 252));
        else if ((k == PR_PINE || k == PR_TREE || k == PR_WILLOW || k == PR_BUSH) && y < cv.h * 78 / 100) { int row = (y + (int)(whash((u32)x / 3, 5, 63) % 3)) % 13; if (row < 5 && whash((u32)x / 2, (u32)y / 2, 64) % 4) pset(x, y, row < 2 ? PX(250, 252, 255) : PX(206, 220, 242)); else pset(x, y, mix(c, PX(84, 120, 140), 0.35f)); }
    }
}
/* furniture as one sees it from above: of every box its top and its front (rooms.h) */
static u32 bit_px(int mat, int x, int y, int w, int h, u32 col) {
    float f = 1;
    switch (mat) {
    case BM_WOOD: f = 0.93f + (whash((u32)x / 5, 3, col) & 15) * 0.009f - (x % 5 == 4 && w > 8 ? 0.16f : 0); break;
    case BM_STONE: { int row = y / 6, u = (x + (row & 1) * 5) % 10; f = 0.92f + (whash((u32)((x + (row & 1) * 5) / 10), (u32)row, 7) & 15) * 0.012f - (u == 0 || y % 6 == 0 ? 0.24f : 0); break; }
    case BM_BOOKS: { int row = h > 14 ? y * 4 / h : 0, rh = h > 14 ? h / 4 : h, v = y - row * rh, b = x / 3; static const u32 K[6] = {PX(176, 70, 62), PX(74, 108, 152), PX(96, 138, 96), PX(212, 170, 92), PX(128, 82, 134), PX(232, 218, 190)}; u32 q = whash((u32)b, (u32)row, 11); if (h > 14 && (v == 0 || v >= rh - 1)) return PX(98, 64, 46); if (v < 2 + (int)(q >> 8 & 1)) return PX(58, 38, 34); return mul(K[q % 6], x % 3 == 2 ? 0.7f : v == rh / 2 ? 1.2f : 1); }
    case BM_JARS: { int row = y * 4 / h, rh = h / 4, v = y - row * rh, jw = h > 50 ? 11 : 7, b = x / jw, u = x % jw; static const u32 K[5] = {PX(196, 92, 82), PX(120, 170, 196), PX(150, 178, 110), PX(224, 178, 96), PX(200, 190, 210)}; u32 q = whash((u32)b, (u32)row, 13); if (v >= rh - 1) return PX(98, 64, 46); if (u == 0 || u == jw - 1 || v < rh / 4 || q % 7 == 0) return PX(58, 38, 34); if (v < rh / 4 + rh / 6 + 1) return u > 1 && u < jw - 2 ? PX(180, 140, 100) : PX(58, 38, 34); return u == 2 ? mix(K[q % 5], PX(255, 255, 255), 0.4f) : K[q % 5]; }
    case BM_STEEL: f = x < w / 3 ? 1.18f : 0.94f; break;
    case BM_CLOTH: f = 0.97f + ((x + y) % 4 == 0 ? 0.05f : 0) - (y == h - 1 ? 0.14f : 0); break;
    default: break;
    }
    return mul(col, f);
}
static void furniture_sprite(int k, int v) {
    enum { UP = 74 };                                    /* how much of its height a thing shows, in hundredths */
    float half = 4, top = 0;
    for (int i = 0; i < LEN(BITS); i++) if (BITS[i].kind == k && BITS[i].vars >> v & 1) { const Bit *b = &BITS[i]; half = fmaxf(half, fabsf(b->x) + b->w); top = fmaxf(top, b->d - b->y + b->h1 * UP / 100); }
    int W = (int)half * 2 + 6, H = (int)top + 6;
    cv_new(W, H);
    for (int i = 0; i < LEN(BITS); i++) if (BITS[i].kind == k && BITS[i].vars >> v & 1) {
        const Bit *b = &BITS[i];
        int x0 = (int)floorf(W / 2 + b->x - b->w), w = (int)ceilf(b->w * 2), base = H - 3 + (int)roundf(b->y + b->d), y1 = base - (int)(b->h0 * UP / 100), y0 = base - (int)(b->h1 * UP / 100), d = (int)roundf(b->d * 2);
        if (b->mat == BM_FIRE) { for (int y = y0; y < y1; y++) { float u = 1 - (float)(y - y0) / (float)(y1 - y0); for (int x = 0; x < w; x++) { float q = fabsf(x + 0.5f - w / 2.0f) / (w / 2.0f), lick = w > 8 ? 0.72f + 0.28f * sinf(x * 1.3f) : 1; if (u < lick * (1 - q * q)) pset(x0 + x, y, u > 0.6f * lick ? PX(255, 120, 50) : q < 0.45f && u < 0.4f ? PX(255, 246, 200) : PX(255, 196, 84)); } } continue; }
        if (b->mat == BM_ROUND) {
            for (int x = 0; x < w; x++) { float u = (x + 0.5f - b->w) / b->w; int q = (int)(sqrtf(fmaxf(0, 1 - u * u)) * b->d); for (int y = -q; y < q + y1 - y0; y++) pset(x0 + x, y0 - d / 2 + y, mul(b->col, y >= q ? 0.8f - 0.12f * u : hypotf(u, y / b->d) > 0.86f ? 1 : hypotf(u, y / b->d) > 0.7f ? 0.86f : 1.12f)); }
            continue;
        }
        if (b->mat == BM_LEAF) { Ramp g = ramp(v & 1 ? PX(82, 146, 74) : PX(110, 154, 68)); for (int q = 0; q < 6; q++) ell(W / 2 + cosf(q * 1.05f) * 5, y1 - 8 + sinf(q * 1.05f) * 5, 5, 4.6f, g); ell(W / 2, y1 - 10, 5.5f, 5, g); if (v > 1) for (int q = 0; q < 5; q++) box(W / 2 - 7 + q * 3, y1 - 13 + (q * 5) % 9, 2, 2, v == 2 ? PX(244, 146, 168) : PX(255, 232, 140)); continue; }
        for (int y = y0 - d; y < y0; y++) for (int x = 0; x < w; x++) pset(x0 + x, y, mul(bit_px(b->mat == BM_BOOKS || b->mat == BM_JARS ? BM_WOOD : b->mat, x, y - y0 + d, w, d, b->col), y == y0 - 1 ? 1.24f : 1.12f));
        for (int y = y0; y < y1; y++) for (int x = 0; x < w; x++) pset(x0 + x, y, mul(bit_px(b->mat, x, y - y0, w, y1 - y0, b->col), b->mat == BM_BOOKS || b->mat == BM_JARS ? 0.96f : x == w - 1 ? 0.7f : 0.84f));
    }
    outline();
}
/* how far back from its foot the middle of a thing is */
static float mid_of(int kind) { return tower_kind(kind) ? TOWER_R : kind == PR_TABLE ? 13 : kind == PR_BED ? 22 : kind == PR_STAIRS || kind == PR_STAIRWELL ? 24 : kind == PR_HEARTH ? 12 : is_furniture(kind) ? 7 : 0; }
static void make_prop(int k, int v) {
    if (is_furniture(k)) { furniture_sprite(k, v); return; }
    u32 s = (u32)(k * 31 + v * 7 + 1);
    switch (k) {
    case PR_TREE: case PR_WILLOW: case PR_PINE: big_tree(k, v, TREE_Z); break;
    case PR_BUSH: { cv_new(26, 20); Ramp g = ramp(v & 1 ? PX(82, 146, 74) : PX(110, 154, 68)); ell(8, 12, 7, 6, g); ell(17, 12, 7.5f, 6.5f, g); ell(12, 8, 7, 6, g); grain(0, 0, 26, 20, 6, 1.15f, 0.85f, s); if (v > 1) for (int i = 0; i < 6; i++) box(4 + (int)(whash(i, v, 8) % 17), 5 + (int)(whash(i, v, 9) % 9), 2, 2, PX(226, 70, 80)); outline(); break; }
    case PR_STONE: { cv_new(26, 22); Ramp g = ramp(PX(150, 150, 160)); ell(12, 13, 10, 7.5f, g); ell(18, 15, 6, 5, g); if (v & 1) { box(5, 7, 6, 2, PX(104, 150, 84)); box(8, 6, 6, 1, PX(130, 176, 98)); } grain(0, 0, 26, 22, 9, 1.1f, 0.88f, s); outline(); break; }
    case PR_REED: { cv_new(18, 26); for (int i = 0; i < 7; i++) { float x = 3 + i * 2, l = 10 + whash(i, v, 5) % 11; line(9 + (x - 9) * 0.6f, 25, x + (i & 1), 25 - l, 1, i & 1 ? PX(122, 160, 84) : PX(94, 134, 76)); if (i % 3 == 1) box((int)x, (int)(25 - l - 3), 2, 5, PX(132, 84, 54)); } break; }
    case PR_FLOWER: { cv_new(16, 14); static const u32 c[4] = {PX(255, 236, 150), PX(244, 146, 168), PX(172, 160, 250), PX(255, 255, 255)}; for (int i = 0; i < 4; i++) { int x = 2 + (int)(whash(i, v, 5) % 11), y = 3 + (int)(whash(i, v, 6) % 7); box(x, y + 1, 1, 4, PX(74, 130, 62)); pset(x - 1, y, c[v]); pset(x + 1, y, c[v]); pset(x, y - 1, c[v]); pset(x, y + 1, c[v]); pset(x, y, PX(240, 170, 60)); } break; }
    case PR_LAMP: { cv_new(16, 44); Ramp p = ramp(PX(82, 76, 98)); slab(7, 14, 3, 28, p); slab(5, 40, 7, 3, p); box(4, 5, 9, 9, PX(255, 214, 120)); box(5, 6, 4, 5, PX(255, 246, 206)); box(3, 4, 11, 1, p.c[2]); tri(3, 4, 14, 4, 8.5f, -1, p.c[2]); box(3, 14, 11, 1, p.c[1]); outline(); break; }
    case PR_TORCH: { cv_new(16, 34); Ramp p = ramp(PX(120, 84, 60)); slab(7, 14, 3, 18, p); slab(4, 30, 9, 3, ramp(PX(100, 96, 110))); slab(5, 11, 7, 4, ramp(PX(100, 96, 110))); outline(); break; }
    case PR_HOUSE: case PR_SHOP: case PR_INN: home_sprite(k, v, 0); break;
    case PR_BEACON: {
        cv_new(100, 184);
        Ramp s1 = ramp(PX(190, 178, 172)), g = ramp(PX(226, 176, 84));
        for (int y = 58; y < 174; y++) { int w = 34 + (y - 58) / 5; for (int x = 0; x < w; x++) { int row = y / 7, u = (x + (row & 1) * 6) % 13, seam = y % 7 == 6 || u == 0; float q = (float)x / w; pset(50 - w / 2 + x, y, mul(s1.c[seam ? 1 : q < 0.2f ? 3 : q > 0.75f ? 1 : 2], 0.95f + (whash((u32)(x + (row & 1) * 6) / 13, (u32)row, 2) & 7) * 0.012f)); } }
        slab(17, 172, 66, 10, s1); slab(23, 166, 54, 6, s1); slab(24, 50, 52, 9, s1); slab(28, 44, 44, 6, g); for (int x = 26; x < 74; x += 6) box(x, 38, 2, 7, g.c[2]); box(25, 37, 50, 2, g.c[3]);
        slab(31, 18, 4, 26, g); slab(65, 18, 4, 26, g); tri(20, 19, 80, 19, 50, -6, PX(150, 74, 66)); tri(50, 19, 80, 19, 50, -6, PX(116, 54, 62)); for (int y = 4; y < 18; y += 5) for (int x = 20; x < 80; x++) if (pget(x, y) >> 24) pset(x, y, mul(pget(x, y), 0.82f)); box(20, 18, 60, 3, g.c[3]);
        home_door(50, 174, 24, 45); home_window(45, 100, 10, 15, PX(112, 72, 50), 0, 0); home_window(46, 70, 8, 12, PX(112, 72, 50), 0, 0); outline(); break; }
    case PR_WAYSTONE: { cv_new(24, 40); Ramp g = ramp(PX(134, 142, 172)); for (int y = 4; y < 36; y++) { int w = 9 + y / 6 - (y < 8 ? 8 - y : 0); slab(12 - w / 2, y, w, 1, g); } slab(3, 35, 18, 4, g); for (int i = 0; i < 4; i++) { box(11, 10 + i * 6, 3, 1, PX(130, 240, 230)); box(i & 1 ? 10 : 13, 12 + i * 6, 1, 2, PX(130, 240, 230)); } outline(); break; }
    case PR_POST: { cv_new(26, 62); Ramp wd = ramp(PX(150, 104, 66)); slab(4, 8, 7, 52, wd); slab(15, 8, 7, 52, wd); slab(8, 5, 10, 48, wd); for (int y = 12; y < 58; y += 9) { pset(6, y, wd.c[0]); pset(18, y + 3, wd.c[0]); } slab(1, 2, 24, 7, wd); slab(9, 0, 8, 11, wd); box(12, 4, 2, 2, PX(70, 66, 74)); grain(0, 0, 26, 62, 9, 1.12f, 0.85f, s); outline(); break; }
    case PR_COLUMN: { cv_new(26, 62); Ramp g = ramp(PX(112, 136, 144)); for (int y = 2; y < 60; y++) { float u = (y - 30) / 29.0f; int w = 5 + (int)(8 * u * u) + (int)(whash((u32)y / 5, s, 7) & 1); for (int x = 13 - w; x < 13 + w; x++) pset(x, y, g.c[x < 13 - w / 2 ? 3 : x < 13 + w / 3 ? 2 : 1]); } grain(0, 0, 26, 62, 9, 1.12f, 0.82f, s); outline(); break; }
    case PR_PILLAR: { cv_new(26, 62); Ramp g = ramp(PX(120, 124, 146)); slab(6, 8, 14, 48, g); for (int y = 8; y < 56; y++) { pset(10, y, g.c[1]); pset(15, y, g.c[1]); } slab(3, 3, 20, 6, g); slab(3, 55, 20, 6, g); if (v & 1) { box(4, 1, 12, 9, 0); box(5, 8, 12, 6, 0); } grain(0, 0, 26, 62, 9, 1.12f, 0.85f, s); outline(); break; }
    case PR_CRATE: { cv_new(20, 20); Ramp w = ramp(PX(164, 116, 72)); if (v & 1) { slab(2, 4, 16, 14, w); box(2, 4, 16, 2, w.c[3]); line(3, 7, 16, 17, 1, w.c[1]); box(2, 10, 16, 1, w.c[1]); } else { ell(10, 12, 8, 7, w); box(3, 9, 14, 1, PX(100, 100, 114)); box(3, 14, 14, 1, PX(100, 100, 114)); ell(10, 6, 7, 2.6f, ramp(PX(126, 86, 56))); } outline(); break; }
    case PR_FENCE: cv_new(16, 16); slab(2, 4, 3, 11, ramp(PX(150, 110, 74))); break;
    case PR_WELL: { cv_new(34, 44); Ramp g = ramp(PX(146, 144, 156)), w = ramp(PX(130, 88, 58)); slab(5, 12, 3, 22, w); slab(26, 12, 3, 22, w); ell(17, 34, 14, 8, g); ell(17, 31, 13, 5, ramp(PX(172, 170, 180))); ell(17, 31, 9.5f, 3.2f, ramp(PX(46, 70, 110))); for (int y = 2; y < 13; y++) slab(17 - y - 2, y, y * 2 + 4, 1, ramp(PX(178, 82, 66))); outline(); break; }
    case PR_GATE: { cv_new(72, 60); Ramp g = ramp(PX(132, 128, 150)); slab(4, 10, 14, 48, g); slab(54, 10, 14, 48, g); for (int y = 10; y < 58; y += 7) { box(4, y, 14, 1, g.c[1]); box(54, y, 14, 1, g.c[1]); } slab(0, 2, 72, 10, g); box(18, 12, 36, 46, PX(18, 14, 28)); for (int k = 0; k < 9; k++) box(20 + k * 4, 12, 1, 8 + (k * 5) % 7, PX(74, 70, 92)); ell(36, 7, 5, 4, ramp(PX(214, 168, 78))); grain(0, 0, 72, 60, 11, 1.1f, 0.86f, s); outline(); break; }
    case PR_MENHIR: {                                   /* taller than a man, and older than the road */
        int h = 40 + v * 5, w = 13 + (v & 1) * 3;
        cv_new(26, h + 6);
        Ramp g = ramp(v & 2 ? PX(142, 138, 152) : PX(156, 148, 142));
        for (int y = 0; y < h; y++) { float u = (float)y / h; int lean = (int)((1 - u) * (v - 1.5f) * 2.4f), hw = (int)(w * (u < 0.14f ? 0.55f + u * 3.2f : 1) * (0.82f + 0.18f * u)); slab(13 - hw / 2 + lean, y + 3, hw, 1, g); }
        for (int i = 0; i < 6; i++) { int y = 8 + (int)(whash((u32)i, (u32)v, 21) % (u32)(h - 12)), x = 9 + (int)(whash((u32)i, (u32)v, 22) % 8); box(x, y, 3, 1, g.c[1]); box(x, y + 1, 2, 1, g.c[3]); }
        for (int i = 0; i < 22; i++) { int x = 7 + (int)(whash((u32)i, (u32)v, 23) % 12), y = i < 12 ? 3 + (int)(whash((u32)i, (u32)v, 24) % 7) : h - 5 + (int)(whash((u32)i, (u32)v, 24) % 8); if (pget(x, y) >> 24) pset(x, y, i & 1 ? PX(124, 158, 84) : PX(150, 176, 92)); }
        if (v == 3) for (int i = 0; i < 4; i++) { box(12, 15 + i * 6, 3, 1, PX(116, 214, 196)); box(i & 1 ? 11 : 15, 16 + i * 6, 1, 3, PX(116, 214, 196)); }
        grain(0, 0, 26, h + 6, 9, 1.1f, 0.88f, s); outline(); break; }
    case PR_HEATHER: { cv_new(20, 15); static const u32 c[4] = {PX(186, 108, 168), PX(160, 100, 184), PX(206, 132, 176), PX(170, 118, 196)}; ell(10, 11, 8, 3.4f, ramp(PX(92, 122, 74))); for (int i = 0; i < 26; i++) { int x = 2 + (int)(whash((u32)i, (u32)v, 5) % 16), y = 3 + (int)(whash((u32)i, (u32)v, 6) % 8) + abs(x - 10) / 4; box(x, y, 1, 2, i % 5 == 0 ? mix(c[v], PX(255, 236, 250), 0.5f) : i & 1 ? c[v] : mul(c[v], 0.8f)); } break; }
    case PR_TENT: {
        static const u32 c[4] = {PX(206, 92, 66), PX(70, 124, 142), PX(214, 160, 74), PX(126, 92, 150)};
        cv_new(102, 76); Ramp r = ramp(c[v]);
        for (int y = 9; y < 71; y++) { int hw = 4 + (y - 9) * 43 / 62; for (int x = -hw; x <= hw; x++) { int fold = (x * 60 / (hw + 9) + 60) % 12; pset(51 + x, y, (x < -hw + 3) ? r.c[3] : ((x + 300) * 7 / (hw * 2 + 1)) & 1 ? mix(r.c[2], PX(250, 236, 206), 0.55f) : r.c[fold == 0 ? 1 : 2]); } }
        tri(36, 71, 66, 71, 51, 24, PX(64, 40, 44)); tri(51, 24, 66, 71, 72, 71, r.c[3]); line(51, 1, 51, 10, 2, PX(150, 100, 60)); tri(52, 1, 52, 9, 66, 5, PX(255, 214, 110)); box(4, 70, 94, 1, r.c[0]); outline(); break; }
    case PR_MILL: {
        cv_new(168, 188); Ramp st = ramp(PX(216, 200, 178)), ro = ramp(PX(150, 72, 62)), wd = ramp(PX(140, 98, 62));
        for (int y = 66; y < 186; y++) { int w = 42 + (y - 66) * 24 / 120; for (int x = 0; x < w; x++) { int row = y / 8, seam = y % 8 == 7 || (x + (row & 1) * 7) % 14 == 0; float u = (float)x / w; pset(84 - w / 2 + x, y, st.c[seam && whash((u32)x / 14, (u32)row, 3) % 3 ? 1 : u < 0.22f ? 3 : u > 0.74f ? 1 : 2]); } }
        for (int y = 36; y < 69; y++) { int hw = (y - 30) * 26 / 38; for (int x = -hw; x <= hw; x++) pset(84 + x, y, ro.c[y % 6 == 5 ? 1 : x < -hw / 3 ? 3 : x > hw / 2 ? 1 : 2]); }
        home_door(84, 186, 24, 45); home_window(78, 112, 12, 16, PX(150, 72, 62), 0, 0); home_window(79, 82, 10, 13, PX(150, 72, 62), 0, 0);
        static const float a[4] = {0.42f, 1.99f, 3.56f, 5.13f};
        for (int k = 0; k < 4; k++) {                   /* the sails */
            float cx = cosf(a[k]), sy = sinf(a[k]), px = -sy, py = cx;
            for (float q = 13; q < 64; q += 0.5f) for (float w = 1; w < 17; w += 0.5f) { int g = (int)q % 8 == 0 || (int)w % 5 == 0; pset((int)(84 + cx * q + px * w), (int)(64 + sy * q + py * w), g ? wd.c[1] : PX(246, 234, 206)); }
            line(84, 64, 84 + cx * 67, 64 + sy * 67, 3, wd.c[2]);
        }
        ell(84.5f, 64.5f, 6, 6, wd); outline(); break; }
    case PR_LIGHT: {
        cv_new(116, 192); Ramp w = ramp(PX(238, 232, 222)), rd = ramp(PX(200, 74, 66)), g = ramp(PX(226, 176, 84)), st = ramp(PX(140, 134, 148));
        for (int y = 50; y < 182; y++) { int hw = 17 + (y - 50) * 13 / 132, band = (y - 50) / 26 & 1; Ramp *c = band ? &rd : &w; for (int x = -hw; x <= hw; x++) { float u = (float)(x + hw) / (2 * hw); int d = (whash((u32)(x + 60) / 3, (u32)y / 4, 9) & 15) == 0; pset(52 + x, y, mul(c->c[u < 0.2f ? 3 : u > 0.72f ? 1 : 2], d ? 0.86f : 1)); } }
        for (int i = 0; i < 6; i++) ell(18 + i * 15, 185, 11, 6, st);
        slab(30, 45, 45, 6, g); box(36, 20, 33, 25, PX(255, 226, 140)); box(44, 23, 14, 20, PX(255, 250, 220)); for (int x = 36; x < 70; x += 8) box(x, 20, 2, 25, g.c[1]); for (int x = 28; x < 77; x += 5) box(x, 38, 1, 8, g.c[2]); box(27, 37, 51, 1, g.c[3]);
        tri(30, 20, 75, 20, 52.5f, 0, rd.c[2]); tri(53, 20, 75, 20, 52.5f, 0, rd.c[1]); box(52, 0, 1, 4, g.c[3]);
        home_door(52, 182, 24, 45); home_window(47, 114, 10, 13, PX(84, 112, 152), 0, 0); home_window(48, 76, 8, 11, PX(84, 112, 152), 0, 0);
        slab(80, 150, 32, 34, w); tri(76, 150, 115, 150, 96, 128, rd.c[2]); home_window(91, 158, 10, 13, PX(84, 112, 152), 0, 0); outline(); break; }
    case PR_BOAT: {
        static const u32 c[4] = {PX(74, 134, 160), PX(196, 84, 70), PX(226, 184, 96), PX(98, 142, 104)};
        cv_new(58, 40); Ramp r = ramp(c[v]), wd = ramp(PX(150, 104, 66));
        for (int y = 0; y < 13; y++) { int x0 = 3 + y * y / 22, x1 = 54 - y * y / 14; for (int x = x0; x < x1; x++) pset(x, 24 + y, y < 2 ? wd.c[3] : y == 6 ? PX(246, 236, 212) : y > 9 ? r.c[1] : x < 14 ? r.c[3] : r.c[2]); }
        box(8, 23, 42, 2, PX(74, 48, 44)); line(26, 24, 30, 2, 2, wd.c[2]); line(30, 4, 46, 21, 1, PX(226, 214, 190)); tri(28, 6, 26, 20, 12, 20, PX(236, 222, 190)); box(18, 21, 9, 4, wd.c[2]); box(36, 20, 7, 5, PX(170, 150, 110)); outline(); break; }
    case PR_DRIFT: { cv_new(26, 14); Ramp r = ramp(PX(190, 174, 156)); if (v & 1) { line(2, 11, 22, 7, 3, r.c[2]); line(3, 10, 21, 6, 1, r.c[3]); line(14, 8, 18, 2, 2, r.c[2]); line(8, 10, 5, 5, 1, r.c[1]); } else { for (int k = 0; k < 3; k++) { int x = 3 + k * 7; ell(x + 2.0f, 9.0f - k % 2 * 3, 3, 2.6f, ramp(k == 1 ? PX(246, 176, 160) : PX(244, 226, 200))); pset(x + 1, 9 - k % 2 * 3, PX(255, 255, 255)); } line(17, 12, 24, 11, 1, PX(74, 120, 92)); } outline(); break; }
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
static u8 *shade;                                        /* of the land we stand in: how dark it is under the trees, one value for 4x4 pixels */
static void make_shade(const Zone *z) {
    int w = z->w * TILE / 4, h = z->h * TILE / 4;
    free(shade);
    if (!(shade = calloc((size_t)w, (size_t)h))) return;
    for (int i = 0; i < z->npr; i++) {
        int k = z->pr[i].kind, rx = k == PR_TREE || k == PR_WILLOW ? 9 : k == PR_PINE ? 7 : k == PR_BUSH || k == PR_STONE || k == PR_MENHIR || k == PR_BOAT ? 4 : 0, cx = z->pr[i].x / 4 + 1, cy = z->pr[i].y / 4;
        for (int y = -rx; rx && y <= rx; y++) for (int x = -rx - 2; x <= rx + 2; x++) {
            int X = cx + x, Y = cy + y; float d = 1 - (x * x / (float)((rx + 2) * (rx + 2)) + y * y * 1.7f / (rx * rx));
            if (d > 0 && X >= 0 && Y >= 0 && X < w && Y < h) { int v = shade[Y * w + X] + (int)(150 * d); shade[Y * w + X] = (u8)(v > 200 ? 200 : v); }
        }
    }
}
/* how many pixels to the nearest tile of this kind, up to 9 */
static int next_to(const Zone *z, int x, int y, int kind) {
    for (int d = 3; d <= 9; d += 3) if (tile_at(z, (x + d) >> 4, y >> 4) == kind || tile_at(z, (x - d) >> 4, y >> 4) == kind || tile_at(z, x >> 4, (y + d) >> 4) == kind || tile_at(z, x >> 4, (y - d) >> 4) == kind) return d;
    return 99;
}
#include "rise.h"
/* The floors in the houses, and the top of the walls around them as one sees it from above. */
enum { WALL_UP = 60 };                                   /* how much of a wall shows from above */
static const u32 BOARDS[4] = {PX(176, 124, 80), PX(158, 106, 70), PX(190, 142, 96), PX(148, 104, 78)}, RUGS[5] = {PX(170, 66, 62), PX(66, 100, 146), PX(78, 124, 92), PX(196, 146, 70), PX(122, 78, 130)};
static u32 room_px(const Zone *z, int x, int y) {
    int t = tile_at(z, x >> 4, y >> 4), k = room_at(x >> 4, y >> 4), n1 = NOISE(1, x + 40, y + 9);
    if (k < 0) return PX(14, 10, 16);
    const Room *r = &ROOMS[k];
    if (is_round(k)) {                                  /* flags in rings round the middle, and the top of the near wall (the far one: towers.h) */
        float dx = x - (r->x + r->w * 0.5f) * TILE, dy = y - (r->y + r->h * 0.5f) * TILE, d = hypotf(dx, dy);
        if (d > 72) return d > 79 || dy < 0 ? PX(14, 10, 16) : d < 74 ? PX(92, 82, 84) : mul(PX(150, 142, 146), 0.94f + (n1 & 31) * 0.004f);
        if (r->down < 0 && dy > 52 && fabsf(dx) < 21) return mix(PX(150, 116, 74), PX(255, 238, 196), clampf((d - 56) / 16, 0, 1));      /* the light at the door */
        int row = (int)(d / 12), n = row * 6 + 1;
        float g = (atan2f(dy, dx) / 6.2831853f + 0.5f) * n + row * 0.37f, fr = g - floorf(g);
        u32 c = mul(r->down >= 0 ? BOARDS[k & 3] : PX(156, 148, 150), 0.90f + (whash((u32)((int)g % n), (u32)row, 8) & 31) * 0.006f);
        if (t == T_RUG && hypotf(dx, dy) < 26) c = d > 23 ? PX(230, 206, 160) : mul(RUGS[k % 5], d > 18 ? 1 : 1.14f);
        else if (fmodf(d, 12) < 1 || fr * d * 6.2831853f / n < 1) c = mul(c, 0.74f);
        return d > 64 ? mul(c, 1 - (d - 64) * 0.03f) : c;
    }
    if (t == T_ROCK) {
        static const signed char D[8][2] = {{6, 0}, {-6, 0}, {0, 6}, {0, -6}, {5, 5}, {-5, 5}, {5, -5}, {-5, -5}};
#define IN_(X, Y) (tile_at(z, (X) >> 4, (Y) >> 4) != T_ROCK || (tile_at(z, (X) >> 4, ((Y) + WALL_UP) >> 4) != T_ROCK && (Y) < r->y * TILE))
        if (IN_(x, y)) return PX(60, 42, 40);
        for (int i = 0; i < 8; i++) if (IN_(x + D[i][0], y + D[i][1])) return IN_(x + D[i][0] / 5, y + D[i][1] / 5) ? PX(92, 62, 48) : mul(PX(128, 86, 60), 0.94f + (n1 & 31) * 0.004f);
#undef IN_
        return PX(14, 10, 16);
    }
    int px = x - r->x * TILE, py = y - r->y * TILE, smith = r->kind == PR_SHOP;
    u32 c;
    if (smith) { int row = y / 16, u = (x + (row & 1) * 11) % 22, v = y % 16; c = mul(PX(146, 138, 142), 0.90f + (whash((u32)((x + (row & 1) * 11) / 22), (u32)row, 8) & 31) * 0.006f); if (u == 0 || v == 0) c = mul(c, 0.72f); else if (u == 1 || v == 1) c = mul(c, 1.07f); }
    else {
        int row = py / 9, v = py - row * 9, len = 60, u = (px + (int)(whash((u32)row, (u32)k, 5) % 60) + 60) % len;
        c = mul(BOARDS[k & 3], 0.92f + (whash((u32)row, (u32)((px + (int)(whash((u32)row, (u32)k, 5) % 60) + 60) / len), 6) & 31) * 0.005f);
        if (v == 0 || u == 0) c = mul(c, 0.72f); else if (v == 1) c = mul(c, 1.06f);
        if ((NOISE(0, x / 3, y * 5) & 63) < 7) c = mul(c, 0.93f);
        if ((u == 3 || u == 57) && v == 5) c = mul(c, 0.66f);
    }
    if (t == T_RUG) {
        int d = 0;
        while (d < 9 && tile_at(z, (x + d + 1) >> 4, y >> 4) == T_RUG && tile_at(z, (x - d - 1) >> 4, y >> 4) == T_RUG && tile_at(z, x >> 4, (y + d + 1) >> 4) == T_RUG && tile_at(z, x >> 4, (y - d - 1) >> 4) == T_RUG) d++;
        u32 g = RUGS[(k * 3 + 1) % 5];
        c = d < 1 ? PX(230, 206, 160) : d < 3 ? mul(g, 0.8f) : d == 4 || d == 8 ? PX(236, 214, 166) : d < 8 ? mul(g, 1.12f) : g;
        if (d >= 9) { int gx = (px + 4000) % 24 - 12, gy = (py + 4000) % 24 - 12, q = abs(gx) + abs(gy); if (q == 8 || q == 7) c = PX(232, 204, 150); else if (q < 3) c = mul(g, 1.35f); }
        if ((x + y) & 1) c = mul(c, 0.96f);
        return c;
    }
    if (y >= (r->y + r->h) * TILE) {                    /* the way out: a mat, and the light from outside */
        int u = abs(px - r->w * TILE / 2), v = py - r->h * TILE;
        if (u > 21) return PX(86, 58, 46);
        c = v < 3 ? PX(120, 80, 58) : mix(PX(150, 116, 74), PX(255, 238, 196), clampf((v - 6) / 26.0f, 0, 1));
        return (x + y) % 3 ? c : mul(c, 0.94f);
    }
    int e = px < 7 || px >= r->w * TILE - 7 ? 1 : 0;
    if (py < 9) c = mul(c, 0.66f + py * 0.035f); else if (e) c = mul(c, 0.84f);      /* in the shade of the wall */
    return c;
}
static u32 ground_bare(const Zone *z, int zone, int x, int y) {
    int jx = x + (NOISE(0, x, y + 31) - 128) / 26, jy = y + (NOISE(0, x + 97, y) - 128) / 26;
    int t = tile_at(z, jx >> 4, jy >> 4);
#define SOFT(t_) ((t_) == T_GRASS || (t_) == T_MEADOW || (t_) == T_PATH || (t_) == T_MUD || (t_) == T_SAND)
    if (SOFT(t) && zone != Z_TOWN) {                    /* out in the land nothing ends in a straight line */
        int wx = x + (NOISE(0, x / 2 + 11, y / 2 + 70) - 128) / 7, wy = y + (NOISE(0, x / 2 + 150, y / 2 + 5) - 128) / 7, w = tile_at(z, wx >> 4, wy >> 4);
        if (SOFT(w)) { t = w; jx = wx; jy = wy; }
    }
#undef SOFT
    int n0 = NOISE(0, x, y), n1 = NOISE(1, x + 40, y + 9), n2 = NOISE(2, x, y);
    u32 h = whash((u32)x, (u32)y, 5), c;
    int cave = halls(zone), snow = snowy(zone);
    if (zone == Z_ROOMS) return room_px(z, x, y);
    switch (t) {
    case T_ICE: {
        c = mix(PX(150, 196, 222), PX(186, 220, 236), n1 / 255.0f);
        int e = next_to(z, jx, jy, T_WATER), cr1 = abs(NOISE(1, x * 2 + 60, y * 2) - 128), cr2 = abs(NOISE(2, x * 3, y * 3 + 40) - 128);
        if (cr1 < 3 || cr2 < 2) c = PX(236, 248, 255); else if (cr1 < 5) c = mul(c, 0.88f);
        if (n2 > 168) c = mix(c, PX(240, 247, 255), 0.7f);     /* blown snow */
        if (e <= 6) c = mix(c, PX(96, 150, 190), e <= 3 ? 0.55f : 0.25f);
        if ((x + y * 2) % 53 < 2 && n0 > 120) c = mul(c, 1.08f);
        return c; }
    case T_ROCK: {
        if (cave) return mix(PX(24, 20, 36), PX(34, 28, 50), n1 / 255.0f);
        int lx = (x + n1 / 16) % 14 - 7, ly = (y + n0 / 16 + ((x + n1 / 16) / 14 & 1) * 7) % 14 - 7, lit = -lx - ly * 2;
        c = lit > 8 ? PX(74, 126, 76) : lit > -4 ? PX(56, 104, 70) : lit > -13 ? PX(42, 82, 64) : PX(32, 62, 58);
        if (snow) c = lit > 8 ? PX(252, 254, 255) : lit > -4 ? PX(214, 228, 244) : lit > -13 ? PX(104, 140, 156) : PX(58, 90, 108);
        if (n2 > 150) c = mul(c, 1.08f);
        if (rise.top && !cave) {                        /* woods on the lower slopes, then bare rock, then snow */
            int gx = x >> 4, gy = y >> 4;
            float fx = (x & 15) / 16.0f, fy = (y & 15) / 16.0f, h00 = rise_at(gx, gy), h10 = rise_at(gx + 1, gy), h01 = rise_at(gx, gy + 1), h11 = rise_at(gx + 1, gy + 1);
            float up = (h00 * (1 - fx) + h10 * fx) * (1 - fy) + (h01 * (1 - fx) + h11 * fx) * fy + (n1 - 128) * 0.5f + (n0 - 128) * 0.2f, tilt = clampf(((h10 - h00) + (h11 - h01) + (h01 - h00) + (h11 - h10)) / 90, -1, 1);
            u32 r = mul(mix(PX(150, 138, 134), PX(122, 116, 124), n0 / 255.0f), 1 + 0.26f * tilt);
            if ((y + n1 / 6 + n2 / 5) % 13 < 2) r = mul(r, 0.86f);
            if (up > 215) c = up < 255 ? mix(c, r, (up - 215) / 40) : r;
            if (up > 430) c = mix(c, tilt > -0.1f ? PX(248, 251, 255) : PX(206, 220, 242), clampf((up - 430) / 26, 0, 1));
        }
        return c; }
    case T_DROP: return PX(206, 220, 240) & 0xFFFFFF;    /* nothing: what lies below shows through */
    case T_WATER: {
        int up = tile_at(z, jx >> 4, (jy - 7) >> 4), shore = 0;
        for (int d = 1; d <= 4 && !shore; d++) if (tile_at(z, (jx + d) >> 4, jy >> 4) != T_WATER || tile_at(z, (jx - d) >> 4, jy >> 4) != T_WATER || tile_at(z, jx >> 4, (jy + d) >> 4) != T_WATER || tile_at(z, jx >> 4, (jy - d) >> 4) != T_WATER) shore = d;
        c = snow ? mix(PX(38, 88, 132), PX(54, 108, 152), n1 / 255.0f) : cave ? mix(PX(30, 60, 84), PX(40, 84, 104), n1 / 255.0f) : mix(PX(52, 118, 168), PX(74, 148, 190), n1 / 255.0f);
        if (up != T_WATER && up != T_BRIDGE) return mul(c, 0.7f);
        if (shore == 1) return mix(c, PX(226, 244, 240), cave ? 0.25f : 0.7f);
        if (shore) return mix(c, PX(140, 206, 206), cave ? 0.12f : 0.4f);
        if (n2 < 90) c = mul(c, 0.9f);
        return c; }
    case T_PATH: c = snow ? mix(PX(190, 176, 170), PX(168, 152, 150), n1 / 255.0f) : mix(PX(200, 166, 116), PX(178, 142, 98), n1 / 255.0f); if (snow && n2 + n0 / 3 > 190) return PX(226, 232, 244);
        if (h % 41 == 0) c = PX(150, 122, 92); else if (h % 53 == 1) c = PX(222, 194, 146);
        for (int d = 2; d <= 2; d++) if (tile_at(z, jx >> 4, (jy - d) >> 4) < T_PATH || tile_at(z, (jx - d) >> 4, jy >> 4) < T_PATH) c = mul(c, 0.86f);
        return c;
    case T_COBBLE: { int row = y / 8, ox = x + (row & 1) * 6, sx = ox % 12, sy = y % 8; u32 k = whash((u32)(ox / 12), (u32)row, 8) & 63; c = cave ? PX(92, 88, 112) : PX(176, 164, 160); c = mul(c, 0.88f + k * 0.0035f); if (sx == 0 || sy == 0) return mul(c, 0.68f); if (sx == 1 || sy == 1) return mul(c, 1.1f); return c; }
    case T_CAVE: { c = mix(PX(70, 62, 88), PX(88, 78, 104), n1 / 255.0f); if (n2 > 150) c = mul(c, 1.08f); if (h % 37 == 0) c = mul(c, 0.75f); if (h % 61 == 1) c = mul(c, 1.25f); if (tile_at(z, jx >> 4, (jy - 5) >> 4) == T_ROCK) c = mul(c, 0.62f); return c; }
    case T_BRIDGE: { int p = x % 6; c = mul(PX(168, 118, 76), 0.86f + (whash((u32)(x / 6), 3, 4) & 31) * 0.009f); if (p == 0) return PX(92, 60, 50); if (tile_at(z, x >> 4, (y - 3) >> 4) != T_BRIDGE || tile_at(z, x >> 4, (y + 3) >> 4) != T_BRIDGE) return p % 3 ? PX(120, 80, 58) : PX(92, 60, 50); return c; }
    case T_SAND: {
        c = mix(PX(236, 214, 164), PX(222, 194, 142), n1 / 255.0f);
        int wet = next_to(z, jx, jy, T_WATER);
        if (wet <= 6) c = mix(c, PX(176, 148, 112), wet <= 3 ? 0.75f : 0.4f);
        else if ((y + n1 / 9 + n2 / 7) % 11 == 0 && n0 > 110) c = mul(c, 0.93f);      /* the wind's own handwriting */
        if (h % 67 == 0) c = PX(250, 236, 204); else if (h % 83 == 1) c = mul(c, 0.82f);
        if (tile_at(z, jx >> 4, (jy - 6) >> 4) == T_ROCK) c = mul(c, 0.78f);
        return c; }
    case T_MUD: c = mix(PX(122, 122, 78), PX(98, 104, 76), n1 / 255.0f); if (n0 > 190) c = PX(86, 110, 108); if (h % 29 == 0) c = mul(c, 0.8f); return c;
    default: {
        if (snow) {                                     /* drifts, blue where the light doesn't reach */
            float u = 0.5f + 0.5f * sinf((y + n1 / 7.0f + n2 / 4.0f + x * 0.35f) * 0.21f);
            c = mix(PX(222, 232, 248), PX(250, 252, 255), clampf(u * 0.7f + (n1 - 90) / 260.0f, 0, 1));
            if (t == T_MEADOW && n2 > 120) c = mix(c, PX(204, 218, 242), 0.45f);
            int wet = next_to(z, jx, jy, T_WATER), way = next_to(z, jx, jy, T_PATH);
            if (wet <= 3) c = PX(188, 208, 232); else if (way <= 3) c = PX(206, 214, 232);
            { int rim = next_to(z, jx, jy, T_DROP); if (rim <= 6) c = rim <= 3 ? PX(168, 186, 214) : PX(255, 255, 255); }      /* the edge, and the snow that hangs over it */
            if (tile_at(z, jx >> 4, (jy - 6) >> 4) == T_ROCK) c = mul(c, 0.84f);
            if (h % 211 == 0) c = PX(255, 255, 255); else if (h % 389 == 1) c = PX(170, 186, 214);
            return c;
        }
        c = t == T_MEADOW ? mix(PX(170, 180, 84), PX(196, 184, 88), n2 / 255.0f) : mix(PX(88, 152, 78), PX(148, 186, 80), clampf((n2 - 60) / 140.0f, 0, 1));
        if (zone == Z_DOWN) {                           /* gold and green, and purple where the heather is */
            c = t == T_MEADOW ? mix(PX(206, 184, 92), PX(182, 178, 84), n2 / 255.0f) : mix(PX(128, 166, 78), PX(168, 184, 86), clampf((n2 - 60) / 140.0f, 0, 1));
            int he = wnoise(jx >> 2, jy >> 2, 34, 159) + n0 / 8;
            if (he > 196) c = mix(c, (h & 3) == 0 ? PX(206, 140, 186) : PX(158, 110, 146), he > 204 ? 0.62f : 0.32f);
        } else if (zone == Z_SHORE) c = mix(c, PX(172, 188, 130), 0.4f);
        if (wnoise(jx >> 4, jy >> 4, 8, 48) > 150 && t != T_MEADOW) c = mix(c, PX(92, 140, 70), 0.3f);          /* the floor of a wood */
        int wet = next_to(z, jx, jy, T_WATER), way = next_to(z, jx, jy, T_PATH);
        if (wet <= 3 + n0 / 60) c = wet <= 3 ? mix(PX(196, 176, 122), PX(214, 196, 142), n1 / 255.0f) : mix(c, PX(150, 160, 92), 0.6f);      /* a sandy bank */
        else if (way <= 3) c = mul(c, 0.88f);
        if (n1 > 160) c = mul(c, 1.05f); else if (n1 < 88) c = mul(c, 0.94f);
        int gx = x % 8, gy = y % 8; u32 k = whash((u32)(x / 8), (u32)(y / 8), 6);     /* tufts */
        if (k % 5 == 0) { int ax = (int)(k >> 8 & 3) + 1, ay = (int)(k >> 12 & 3) + 1; if ((gx == ax && gy >= ay && gy < ay + 3) || (gx == ax + 2 && gy >= ay + 1 && gy < ay + 3)) return mul(c, 0.8f); if (gx == ax + 1 && gy == ay + 2) return mul(c, 1.12f); }
        if (tile_at(z, jx >> 4, (jy - 6) >> 4) == T_ROCK) c = mul(c, 0.74f);
        if (h % 97 == 0) c = mul(c, 1.16f);
        return c; }
    }
}
/* What the dungeons are made of. r, g, b: what their stone is tinted with, in hundredths of its brightness (none: slate, as in
 * the Tollhouse); natural: no mason was ever here; caps: how many glowing mushrooms */
typedef struct { u8 r, g, b, natural, caps; u32 deep, dark, light, sheen; } HallLook;      /* what the far end fades into, what is behind everything, the light, and its gloss in third person */
static const HallLook *hall_look(int zone) {
    static const HallLook L[] = {{0, 0, 0, 0, 5, PX(22, 18, 34), PX(12, 10, 20), PX(122, 114, 156), PX(214, 204, 240)},
        {142, 112, 78, 0, 2, PX(28, 20, 16), PX(15, 10, 8), PX(158, 136, 122), PX(244, 220, 196)},
        {92, 112, 118, 1, 4, PX(12, 26, 34), PX(6, 14, 20), PX(116, 142, 158), PX(200, 228, 236)}};
    return &L[zone == Z_QUARRY ? 1 : zone == Z_CAVES ? 2 : 0];
}
static u32 hall_stone(int zone, u32 c) {
    const HallLook *l = hall_look(zone);
    if (!halls(zone) || !l->r) return c;
    int g = (cr(c) + cg(c) + cb(c)) / 3;
    return (c & 0xff000000u) | (PX(clampi(g * l->r / 100, 0, 255), clampi(g * l->g / 100, 0, 255), clampi(g * l->b / 100, 0, 255)) & 0xffffff);
}
static u32 ground_px(const Zone *z, int zone, int x, int y) {
    u32 c = ground_bare(z, zone, x, y);
    if (!halls(zone) || !(c >> 24)) return c;
    { int t = tile_at(z, x >> 4, y >> 4); if (t != T_WATER && t != T_SAND && t != T_BRIDGE) { c = hall_stone(zone, c); if (hall_look(zone)->natural) c = PX(clampi(cr(c) * 150 / 100, 0, 255), clampi(cg(c) * 116 / 100, 0, 255), clampi(cb(c) * 96 / 100, 0, 255)); } }      /* (drier than the walls, not to be taken for water) */
    if (y < (z->h - 14) * TILE) return c;
    float v = clampf((y - (z->h - 14) * TILE) / (14.0f * TILE), 0, 1), u = fabsf(x - (z->ex[0].x + 5.0f) * TILE) / (40 + 40 * v), k = 0.95f * v * v * clampf((1.25f - u) * 3, 0, 1);      /* light falls in at the gate */
    if (tile_at(z, x >> 4, y >> 4) == T_ROCK || k <= 0) return c;
    k = floorf(k * 10 + ((x + y) & 1) * 0.5f) / 10;
    return mix(c, PX(250, 236, 190), k);
}
#include "ground.h"

static SDL_Texture *prop_pic(int zone, int kind, int var) { return snowy(zone) ? prop_snow[kind][var & 3] : prop_tex[kind][var & 3]; }
static SDL_Texture *glow_tex, *shadow_tex, *icon_tex[NITEMS];
static void item_icon(int it) {
    static const u8 like[NITEMS] = {[I_HERRING] = I_DACE, [I_SAILFISH] = I_PIKE};      /* the same shape in another coat */
    const Item *I = &ITEMS[it];
    cv_new(20, 20);
    Ramp st = ramp(PX(186, 198, 216)), gd = ramp(PX(232, 184, 84)), wd = ramp(PX(150, 100, 60));
    int tier = I->lvl >= 10 ? 2 : I->lvl >= 5 ? 1 : 0;
    if (I->lvl >= 13 && I->kind == IK_WEAPON) st = ramp(PX(120, 214, 206));        /* made, not bought */
    u32 gem = I->lvl >= 13 ? PX(255, 90, 130) : tier == 2 ? PX(255, 130, 60) : tier ? PX(90, 190, 220) : PX(150, 150, 160);
    if ((it >= I_SWORD1 && it <= I_SWORD3) || it == I_SWORD4) { line(6, 14, 16, 4, 3, st.c[2]); line(6, 13, 15, 4, 1, st.c[3]); line(3, 11, 9, 17, 2, gd.c[2]); line(3, 17, 5, 15, 2, wd.c[1]); pset(6, 14, gem); }
    else if ((it >= I_KNIFE1 && it <= I_KNIFE3) || it == I_KNIFE4) { line(5, 15, 10, 5, 2, st.c[3]); line(13, 15, 15, 5, 2, st.c[2]); box(3, 14, 4, 2, gem); box(11, 14, 4, 2, gem); }
    else if ((it >= I_STAFF1 && it <= I_STAFF3) || it == I_STAFF4) { line(4, 17, 13, 6, 2, wd.c[2]); ell(14, 5, 3.5f, 3.5f, ramp(gem)); }
    else if ((it >= I_WAND1 && it <= I_WAND3) || it == I_WAND4) { line(6, 16, 12, 8, 2, wd.c[2]); ell(13, 6, 3, 3, ramp(gem)); pset(17, 3, gem); pset(9, 3, gem); }
    else if ((it >= I_BOW1 && it <= I_BOW3) || it == I_BOW4) { for (int k = -8; k <= 8; k++) box(12 - k * k / 9, 10 + k, 2, 1, wd.c[2 + tier % 2]); line(5, 2, 5, 18, 1, PX(236, 232, 220)); box(12, 9, 2, 3, gem); }
    else if ((it >= I_RAPIER1 && it <= I_RAPIER3) || it == I_RAPIER4) { line(7, 13, 17, 3, 1, st.c[3]); line(3, 17, 6, 14, 2, wd.c[1]); ell(7, 13, 3.6f, 3.6f, gd); ell(7, 13, 1.6f, 1.6f, ramp(gem)); }
    else if (I->kind == IK_ARMOUR) { Ramp c = ramp(it == I_CLOTH ? PX(150, 120, 90) : it == I_PADDED ? PX(150, 90, 80) : it == I_RING_MAIL ? PX(160, 170, 190) : it == I_VEST ? PX(52, 142, 140) : it == I_EELCOAT ? PX(100, 92, 74) : it == I_NIGHTCOAT ? PX(48, 54, 104) : it == I_CLOAK ? PX(214, 196, 160) : it == I_FURCOAT ? PX(226, 236, 250) : it == I_LEDGERCOAT ? PX(108, 44, 72) : PX(90, 70, 150)); slab(5, 4, 10, 13, c); slab(2, 4, 4, 7, c); slab(14, 4, 4, 7, c); box(8, 3, 4, 3, c.c[0]); box(5, 12, 10, 1, gd.c[2]); }
    else if (it == I_COPPER) { ell(10, 11, 6, 6, ramp(PX(206, 122, 74))); ell(10, 11, 3.4f, 3.4f, (Ramp){{0, 0, 0, 0}}); ell(10, 4.5f, 2.4f, 2, ramp(PX(220, 90, 80))); }
    else if (it == I_BEAD) ell(10, 10, 6, 6, ramp(PX(80, 160, 220)));
    else if (it == I_FANG || it == I_TUSK) { for (int k = 0; k < 13; k++) box(5 + k * k / 20, 16 - k, 5 - k / 3, 1, PX(240, 230, 204)); if (it == I_FANG) box(4, 14, 7, 3, gd.c[2]); }
    else if (it == I_LANTERN) { box(6, 6, 9, 10, PX(255, 250, 226)); box(8, 8, 5, 6, PX(255, 255, 255)); slab(5, 4, 11, 2, gd); slab(5, 16, 11, 2, gd); box(5, 6, 1, 10, gd.c[1]); box(15, 6, 1, 10, gd.c[1]); box(9, 2, 3, 2, gd.c[2]); }
    else if (it == I_BELL) { ell(10, 9, 5.5f, 6, gd); box(4, 13, 12, 2, gd.c[1]); ell(10, 16, 1.6f, 1.6f, wd); }
    else if (it == I_ROD1 || it == I_ROD2) { line(4, 17, 15, 3, 2, it == I_ROD2 ? PX(170, 72, 50) : wd.c[2]); ell(6, 13, 2, 2, st); for (int k = 0; k < 9; k++) pset(16, 3 + k, PX(236, 232, 220)); box(15, 12, 3, 3, PX(226, 80, 70)); }
    else if ((it >= I_DACE && it <= I_KINGFISH) || like[it]) {        /* one shape, ten coats: eels are long, and the great ones deep */
        static const u32 body[] = {PX(176, 194, 210), PX(150, 176, 84), PX(236, 138, 64), PX(226, 186, 76), PX(108, 100, 82), PX(206, 196, 214), PX(98, 142, 96), PX(150, 176, 240), PX(120, 82, 110), PX(250, 206, 110)}, fin[] = {PX(120, 140, 170), PX(200, 80, 60), PX(250, 220, 150), PX(180, 120, 50), PX(70, 64, 60), PX(150, 130, 170), PX(200, 180, 90), PX(230, 236, 255), PX(80, 50, 80), PX(230, 90, 50)};
        int was = it, f = (like[it] ? like[it] : it) - I_DACE;
        Ramp b = ramp(was == I_HERRING ? PX(150, 196, 226) : was == I_SAILFISH ? PX(84, 92, 176) : body[f]);
        if (like[it]) it = like[it];
        if (it == I_EEL || it == I_LAMPREY) { for (int k = 0; k < 15; k++) { int y = 10 + (int)lroundf(3.4f * sinf(k * 0.55f)); box(2 + k, y - 1, 2, 4 - k / 8, b.c[2]); pset(2 + k, y - 1, b.c[3]); pset(2 + k, y + 2 - k / 8, b.c[1]); } pset(3, 10, PX(20, 16, 24)); }
        else {
            int slim = it == I_DACE || it == I_PIKE || it == I_TROUT, big = it == I_KINGFISH, top = big ? 6 : slim ? 3 : 5, x0 = it == I_DACE ? 4 : 1;
            for (int x = x0; x < 15; x++) {              /* nose left; the back dark, the belly pale */
                float u = (float)(x - x0) / (14 - x0), h = (float)top * (u < 0.35f ? sqrtf(1 - (0.35f - u) * (0.35f - u) / 0.1225f * 0.92f) : 1 - 0.78f * (u - 0.35f) / 0.65f);
                int up = (int)(h + 0.5f), dn = (int)(h * 0.85f + 0.5f);
                for (int y = -up; y <= dn; y++) pset(x, 10 + y, y < -up / 2 ? b.c[1] : y > dn / 2 ? mix(b.c[3], PX(255, 250, 236), 0.6f) : b.c[2]);
                if (u > 0.3f && x & 1) pset(x, 10, b.c[3]);
            }
            for (int k = 0; k < 5; k++) { box(15 + k, 10 - k, 1, 2, fin[f]); box(15 + k, 9 + k, 1, 2, fin[f]); if (k < 4) box(15 + k, 10, 1, 1, mul(fin[f], 0.7f)); }
            for (int k = 0; k < 5; k++) box(7 + k, 10 - top - 1 + k / 2, 1, 2, fin[f]);
            box(8, 10 + top - 1, 3, 2, fin[f]); line(6, 11, 8, 13, 1, mul(fin[f], 0.8f)); line(5, 8, 5, 12, 1, b.c[0]);
            box(x0 + 1, 8, 2, 2, it == I_COD ? b.c[1] : PX(250, 246, 230)); if (it != I_COD) pset(x0 + 1, 9, PX(20, 16, 24));
            if (it == I_PERCH || it == I_PIKE) for (int k = 0; k < 4; k++) line(7 + k * 2, 8, 7 + k * 2, 10, 1, b.c[0]);
            if (was == I_SAILFISH) for (int k = 0; k < 8; k++) line(5 + k, 7, 6 + k, 1 + abs(k - 2) / 2, 1, k & 1 ? PX(250, 170, 110) : PX(236, 120, 110));
            if (it == I_TROUT || it == I_CARP || big) for (int k = 0; k < 4; k++) pset(7 + k * 2, 8 + k % 2 * 2, fin[f]);
        }
    }
    else if (it == I_WOOL) { Ramp c = ramp(PX(244, 234, 214)); for (int k = 0; k < 7; k++) ell(5 + k * 1.7f, 9 + (k * 5) % 6, 3.8f, 3.6f, c); grain(0, 0, 20, 20, 6, 1.05f, 0.9f, 3); }
    else if (it == I_FEATHER) { for (int k = 0; k < 14; k++) { int w = k < 3 ? k : k > 10 ? 1 : 3; line(16 - k - w * 0.7f, 3 + k - w * 0.7f, 16 - k + w * 0.7f, 3 + k + w * 0.7f, 1, k % 4 == 3 ? PX(98, 52, 60) : PX(208, 132, 72)); } line(16, 3, 2, 17, 1, PX(250, 232, 196)); }
    else if (it == I_EMBERSTONE) { ell(10, 11, 7, 6, ramp(PX(140, 124, 132))); line(7, 9, 10, 12, 1, PX(255, 190, 90)); line(10, 12, 13, 9, 1, PX(255, 150, 70)); line(10, 12, 10, 15, 1, PX(255, 226, 150)); }
    else if (it == I_CROWN) { ell(10, 11, 7, 5.6f, gd); ell(10, 11, 4.4f, 3.2f, (Ramp){{0, 0, 0, 0}}); for (int k = 0; k < 5; k++) box(3 + k * 3, 3 + abs(k - 2), 2, 5, k & 1 ? PX(180, 176, 196) : PX(140, 136, 160)); }
    else if (it == I_LENS) { ell(10, 10, 7, 7, ramp(PX(108, 152, 160))); ell(10, 10, 5.2f, 5.2f, ramp(PX(255, 224, 140))); ell(8.5f, 8.5f, 2, 2, ramp(PX(255, 252, 230))); }
    else if (it == I_PEARL) { ell(10, 10, 5.6f, 5.6f, ramp(PX(222, 190, 246))); box(7, 7, 3, 2, PX(255, 255, 255)); pset(13, 13, PX(160, 230, 240)); }
    else if (it == I_PEARLRING) { ell(10, 12, 6, 6, ramp(PX(170, 180, 206))); ell(10, 12, 3.6f, 3.6f, (Ramp){{0, 0, 0, 0}}); ell(10, 5, 3.2f, 3.2f, ramp(PX(222, 190, 246))); pset(9, 4, PX(255, 255, 255)); }
    else if (it == I_SKATE) { Ramp b = ramp(PX(196, 160, 116)); for (int y = 0; y < 13; y++) { int w = y < 6 ? 2 + y : 14 - y; box(9 - w, 2 + y, w * 2 + 1, 1, b.c[y < 4 ? 3 : 2]); } line(9, 14, 14, 18, 1, b.c[1]); box(7, 5, 1, 2, PX(20, 16, 24)); box(11, 5, 1, 2, PX(20, 16, 24)); for (int k = 0; k < 3; k++) pset(5 + k * 4, 9, PX(255, 240, 170)); }
    else if (it == I_FROSTFUR) { ell(10, 10, 7, 6, ramp(PX(222, 234, 250))); grain(0, 0, 20, 20, 5, 1.08f, 0.84f, 5); box(6, 6, 2, 2, PX(255, 255, 255)); box(12, 11, 2, 2, PX(120, 200, 240)); }
    else if (it == I_PITKEY) { ell(6, 6, 4.6f, 4.6f, gd); ell(6, 6, 2, 2, (Ramp){{0, 0, 0, 0}}); line(9, 9, 16, 16, 2, gd.c[2]); line(13, 16, 15, 14, 2, gd.c[1]); line(10, 13, 12, 11, 2, gd.c[1]); }
    else if (it == I_COG) { for (int k = 0; k < 8; k++) box(9 + (int)roundf(cosf(k * 0.785f) * 7), 9 + (int)roundf(sinf(k * 0.785f) * 7), 3, 3, gd.c[1 + (k & 1)]); ell(10, 10, 6, 6, gd); ell(10, 10, 2, 2, (Ramp){{0, 0, 0, 0}}); }
    else if (it == I_PITLAMP) { box(7, 2, 6, 2, gd.c[2]); box(5, 5, 10, 2, gd.c[3]); ell(10, 11, 4.4f, 4.6f, ramp(PX(255, 214, 120))); box(9, 9, 2, 4, PX(255, 252, 226)); box(5, 15, 10, 3, gd.c[1]); line(5, 7, 5, 15, 1, gd.c[2]); line(14, 7, 14, 15, 1, gd.c[2]); }
    else if (it == I_SEAGLASS) { ell(8, 12, 5.4f, 4.6f, ramp(PX(120, 214, 200))); ell(13, 8, 4, 3.4f, ramp(PX(150, 226, 236))); box(6, 9, 2, 1, PX(240, 255, 255)); box(12, 6, 2, 1, PX(240, 255, 255)); }
    else if (it == I_GREATLENS) { ell(10, 10, 8, 8, gd); ell(10, 10, 6, 6, ramp(PX(150, 220, 240))); ell(10, 10, 3, 3, ramp(PX(210, 246, 255))); box(6, 6, 3, 2, PX(255, 255, 255)); }
    else if (it == I_WICK) { line(10, 18, 10, 9, 2, PX(206, 196, 180)); line(9, 18, 12, 12, 1, PX(150, 138, 130)); ell(10.5f, 6, 2.6f, 4, ramp(PX(130, 206, 250))); box(10, 6, 2, 3, PX(240, 250, 255)); }
    else if (it == I_CARRIED) { ell(9, 11, 6, 6, gd); ell(12, 9, 5.4f, 5.4f, ramp(PX(250, 226, 150))); ell(12, 9, 3.2f, 3.2f, gd); box(11, 7, 2, 4, PX(255, 250, 220)); }
    else if (it == I_BOOT) { slab(6, 3, 6, 9, wd); slab(6, 11, 11, 5, wd); box(6, 16, 11, 1, PX(60, 40, 30)); box(6, 3, 6, 2, wd.c[3]); }
    else if (it == I_HERB) { Ramp g = ramp(PX(96, 176, 92)); line(10, 18, 10, 6, 1, g.c[1]); ell(6, 11, 3.4f, 2.2f, g); ell(14, 9, 3.4f, 2.2f, g); ell(10, 4.5f, 2.6f, 3, g); pset(10, 3, PX(250, 236, 150)); pset(6, 10, g.c[3]); }
    else if (it == I_ORE) { ell(8, 12, 6, 5, ramp(PX(130, 116, 120))); ell(14, 10, 4, 4, ramp(PX(112, 100, 108))); box(6, 10, 3, 2, PX(220, 110, 70)); box(11, 13, 2, 2, PX(240, 150, 90)); box(14, 8, 2, 2, PX(210, 96, 60)); }
    else if (it == I_TIMBER) { for (int k = 0; k < 3; k++) { slab(2 + k, 13 - k * 4, 14, 4, wd); ell(16.5f + k * 0.6f, 14.5f - k * 4, 2, 2, ramp(PX(226, 186, 130))); } }
    else if (it == I_SKEWER) { line(3, 17, 17, 3, 1, wd.c[3]); ell(10, 10, 5, 3, ramp(PX(204, 140, 80))); box(6, 9, 1, 2, PX(90, 50, 40)); line(9, 8, 9, 12, 1, PX(120, 70, 46)); line(12, 8, 12, 11, 1, PX(120, 70, 46)); }
    else if (I->kind == IK_FOOD) {
        u32 c = it == I_SOUP ? PX(150, 190, 96) : it == I_PIE ? PX(232, 172, 90) : it == I_SMOKED ? PX(170, 96, 60) : it == I_MOONLIT ? PX(170, 190, 246) : it == I_PASTY ? PX(222, 160, 84) : it == I_CHOWDER ? PX(246, 228, 180) : PX(250, 200, 100);
        ell(10, 13, 8, 4, ramp(PX(206, 200, 214))); ell(10, 11, 6.2f, 3, ramp(c)); if (it != I_SOUP && it != I_CHOWDER) ell(10, 9, 4.6f, 2.8f, ramp(c));
        pset(8, 8, PX(255, 255, 255)); box(12, 8, 2, 1, PX(96, 176, 92)); for (int k = 0; k < 3; k++) pset(7 + k * 3, 3 + k % 2, PX(230, 230, 240));
    }
    else if (it == I_KNOT) { ell(10, 11, 5.5f, 5.5f, ramp(PX(214, 186, 130))); ell(10, 11, 2.6f, 2.6f, (Ramp){{0, 0, 0, 0}}); line(5, 5, 15, 17, 1, PX(140, 100, 60)); box(9, 3, 3, 4, PX(226, 80, 70)); }
    else if (I->kind == IK_USE) { Ramp c = ramp(it == I_DRAUGHT ? PX(210, 70, 80) : PX(90, 170, 220)); ell(10, 12, 5.5f, 5.5f, c); box(8, 4, 4, 4, PX(220, 230, 236)); box(8, 2, 4, 2, wd.c[2]); pset(7, 10, PX(255, 255, 255)); }
    else if (it == I_PELT) { ell(10, 10, 7, 6, ramp(PX(222, 184, 128))); grain(0, 0, 20, 20, 5, 1.12f, 0.86f, 3); }
    else if (it == I_SHELL) { ell(10, 11, 7.5f, 6, ramp(PX(52, 142, 140))); line(10, 5, 10, 16, 1, PX(30, 80, 90)); }
    else if (it == I_DUST) for (int k = 0; k < 9; k++) box(4 + (int)(whash((u32)k, 1, 2) % 12), 4 + (int)(whash((u32)k, 2, 2) % 12), 2, 2, k & 1 ? PX(150, 220, 250) : PX(230, 250, 255));
    else { ell(10, 10, 6.5f, 6.5f, ramp(PX(120, 160, 130))); ell(10, 10, 3, 3, ramp(PX(80, 110, 100))); }
    outline();
}
static void make_art(void) {
    make_noise();
    for (int k = 0; k < NPROPS; k++) for (int v = 0; v < 4; v++) { cv_new(1, 1); make_prop(k, v); prop_tex[k][v] = cv_tex(); if (is_house(k)) home_sprite(k, v, 1); else if (cv.w > 1) snow_on(k, v); prop_snow[k][v] = cv_tex(); prop_w[k] = cv.w; prop_h[k] = cv.h; }
    for (int i = 1; i < NITEMS; i++) { item_icon(i); icon_tex[i] = cv_tex(); }
    cv_new(64, 64);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float d = hypotf(x - 31.5f, y - 31.5f) / 32; float a = d < 1 ? (1 - d) * (1 - d) : 0; cv.p[y * 64 + x] = (u32)(a * 255) << 24 | 0xFFFFFF; }
    glow_tex = cv_tex(); SDL_SetTextureBlendMode(glow_tex, SDL_BLENDMODE_ADD); SDL_SetTextureScaleMode(glow_tex, SDL_ScaleModeLinear);
    cv_new(24, 10);
    for (int y = 0; y < 10; y++) for (int x = 0; x < 24; x++) { float u = (x - 11.5f) / 12, v = (y - 4.5f) / 5; if (u * u + v * v < 1) cv.p[y * 24 + x] = 0x50140A28u; }
    shadow_tex = cv_tex();
}
#endif
