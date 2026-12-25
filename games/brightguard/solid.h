/* What stands about, as solid things: trees, lamps, wells, stones, mills.
 * Walking among them they stay where they are and as they are, with a front,
 * sides and a back, while the camera goes round. Built from flat faces that
 * share one sheet of materials; the leaves are balls, each at its own spot in
 * the crown, since a ball is the same from every side. */
#ifndef VW_SOLID_H
#define VW_SOLID_H
#include "land.h"
#if SDL_VERSION_ATLEAST(2, 0, 18)

#define WHITE_ 0xFFFFFFFFu
enum { MA_LEAF, MA_LEAF1, MA_LEAF2, MA_LEAF3, MA_LEAFB, MA_LEAFB1, MA_LEAFB2, MA_LEAFB3,          /* a clump of each tree's leaves, in two shapes */
       MA_WILLOW, MA_BUSH, MA_BUSH1, MA_BERRY, MA_BERRY1, MA_PINE, MA_PINE1, MA_CURTAIN,
       MA_BLOCK, MA_ROCK, MA_PLANK, MA_SHINGLE, MA_PLAIN, MA_STRIPE, MA_BARK, MA_GLASS,
       MA_BARREL, MA_DOOR, MA_WINDOW, MA_RUNE, MA_MOSS, MA_BARS, MA_SAIL, MA_WATER,
       MA_REED, MA_FLOWER = MA_REED + 4, MA_HEATHER = MA_FLOWER + 4, MA_DRIFT = MA_HEATHER + 4, MA_BONES = MA_DRIFT + 4, MA_BOOKS = MA_BONES + 4, MA_JARS, MA_FIRE, MA_WHITE, NMA };
enum { MTC = 64, MTW = 512, MTH = 512 };                 /* a cell, and the sheet: eight cells in a row */
static SDL_Texture *mat_tex[2][3];                       /* snow or none; whole, half and quarter size for what is further off */
static float mat_w[NMA], mat_h[NMA];                     /* how much of its cell it fills */

static void mat_paint(int m, int snow) {
    u32 t[6];
    static const u32 LEAF[4] = {PX(88, 150, 66), PX(70, 138, 78), PX(124, 158, 58), PX(212, 142, 54)};
    cv_new(MTC, MTC);
#define PIXELS for (int y = 0; y < MTC; y++) for (int x = 0; x < MTC; x++)
#define G_(v) PX(clampi((int)(v), 0, 255), clampi((int)(v), 0, 255), clampi((int)(v), 0, 255))
    if (m == MA_WHITE) { PIXELS cv.p[y * cv.w + x] = WHITE_; return; }      /* for the haze over the others */
    if (m <= MA_BERRY1) {                                /* leaves: light from straight above, as they are seen from every side */
        u32 s = 300 + (u32)m * 17;
        leaf_tones(t, m < MA_WILLOW ? LEAF[m & 3] : m == MA_WILLOW ? PX(134, 170, 90) : (m - MA_BUSH) & 1 ? PX(82, 146, 74) : PX(110, 154, 68));
        for (int i = 0; i < 9; i++) { float a = i * 0.698f + m; clump(32 + cosf(a) * 17, 33 + sinf(a) * 16, 12, 11, t, 0.42f - sinf(a) * 0.12f, s + (u32)i); }
        for (int i = 0; i < 11; i++) { float a = i * 2.4f + m * 0.7f, r = sqrtf((i + 0.5f) / 11) * 15; clump(32 + cosf(a) * r, 31 + sinf(a) * r, 10, 9, t, 0.62f - sinf(a) * r * 0.012f, s + 20 + (u32)i); }
        PIXELS if (pget(x, y) >> 24) { int d = 0; while (d < 4 && pget(x, y - d - 1) >> 24) d++; if (snow && (d < 3 || (y + (int)(whash((u32)x / 3, 5, s) % 4)) % 17 < 5)) pset(x, y, d == 0 ? PX(206, 220, 240) : PX(248, 251, 255)); }
        if (m == MA_BERRY || m == MA_BERRY1) for (int i = 0; i < 12; i++) box(14 + (int)(whash((u32)i, s, 8) % 36), 16 + (int)(whash((u32)i, s, 9) % 34), 3, 3, PX(226, 70, 80));
        return;
    }
    if (m == MA_PINE || m == MA_PINE1) {                 /* boughs side by side, hanging out over their rim */
        leaf_tones(t, m == MA_PINE ? PX(66, 126, 80) : PX(52, 116, 90));
        for (int x = 0; x < MTC; x++) {
            float u = fabsf((x % 16) - 7.5f) / 7.5f, rim = 60 - 13 * u * u - (float)(whash((u32)x / 2, (u32)m, 3) % 7);
            for (int y = 0; y < (int)rim; y++) { float w = y / rim, l = 0.42f + 0.36f * w - 0.30f * u * w + ((int)(whash((u32)x / 2, (u32)y / 3, 4) % 100) - 50) * 0.0036f; if (w > 0.93f) l -= 0.2f; pset(x, y, snow && u < 0.72f && w > 0.18f && w < 0.90f && whash((u32)x / 2, (u32)y / 3, 7) % 5 ? (u < 0.45f ? PX(248, 251, 255) : PX(212, 224, 242)) : leaf_tone(t, l)); }
        }
        return;
    }
    if (m == MA_CURTAIN) {
        leaf_tones(t, PX(134, 170, 90));
        for (int i = 0; i < 21; i++) { int x = 1 + i * 3, l = 34 + (int)(whash((u32)i, 3, 7) % 30); for (int j = 0; j < l; j++) { u32 c = leaf_tone(t, 0.66f - 0.26f * j / l + ((j + i) % 5 < 2 ? 0.14f : -0.08f)); if (snow && (j + i) % 7 < 2) c = PX(240, 246, 255); pset(x + (int)(sinf(j * 0.09f + i) * 1.4f), j, c); if ((j + i) % 4 < 3) pset(x + 1, j, mul(c, 0.9f)); } }
        return;
    }
    if (m == MA_BOOKS || m == MA_JARS) { PIXELS pset(x, y, bit_px(m == MA_BOOKS ? BM_BOOKS : BM_JARS, x, y, MTC, MTC, WHITE_)); return; }
    if (m == MA_FIRE) { PIXELS { float u = 1 - y / 63.0f, q = fabsf(x - 31.5f) / 32, l = 0.74f + 0.26f * sinf(x * 0.42f); if (u < l * (1 - q * q)) pset(x, y, u > 0.62f * l ? PX(255, 128, 54) : q < 0.5f && u < 0.36f ? PX(255, 246, 204) : PX(255, 198, 88)); } return; }
    if (m >= MA_REED) {                                  /* the small plants keep their drawing, on two sheets that cross */
        static const u8 KIND[5] = {PR_REED, PR_FLOWER, PR_HEATHER, PR_DRIFT, PR_BONES};
        make_prop(KIND[(m - MA_REED) / 4], (m - MA_REED) & 3);
        if (snow) snow_on(KIND[(m - MA_REED) / 4], (m - MA_REED) & 3);
        return;
    }
    Ramp wd = ramp(PX(150, 104, 66));
    switch (m) {
    case MA_BLOCK: PIXELS { int row = y / 8, u = (x + (row & 1) * 8) % 16, v = y % 8; float f = 218 + (float)(whash((u32)(((x + (row & 1) * 8) % 64) / 16), (u32)row, 2) & 31) - (u == 0 || v == 7 ? 70 : 0) + (v == 0 ? 14 : 0); pset(x, y, G_(f)); } break;
    case MA_ROCK: PIXELS pset(x, y, G_(206 + (NOISE(0, x * 4, y * 4) - 128) * 0.22f + (NOISE(1, x * 4, y * 4) - 128) * 0.26f - (abs(NOISE(1, x * 4 + 90, y * 4 + 31) - 128) < 5 ? 46 : 0))); break;
    case MA_MOSS: PIXELS { float f = 206 + (NOISE(0, x * 4, y * 4) - 128) * 0.22f + (NOISE(1, x * 4, y * 4) - 128) * 0.26f; int g = NOISE(1, x * 4 + 20, y * 4 + 60) + (32 - abs(y - 32)) / 2 > 150 - (y > 46 ? 60 : 0); pset(x, y, g ? snow ? PX(246, 250, 255) : whash((u32)x / 2, (u32)y / 2, 4) & 1 ? PX(124, 158, 84) : PX(146, 172, 92) : G_(f)); } break;
    case MA_PLANK: PIXELS { int p = x / 8; pset(x, y, G_(214 + (int)(whash((u32)p, 3, 4) & 31) - (x % 8 == 0 ? 90 : 0) - (whash((u32)x, (u32)y / 9, 6) % 7 == 0 ? 22 : 0))); } break;
    case MA_SHINGLE: PIXELS { int row = y / 8, u = (x + (row & 1) * 4) % 8, v = y % 8; float f = 206 + (float)(whash((u32)((x + (row & 1) * 4) % 64 / 8), (u32)row, 9) & 31) - (v == 7 ? 74 : 0) - (u == 0 ? 44 : 0) + (v == 0 ? 14 : 0); pset(x, y, snow ? (v > 5 ? PX(190, 206, 230) : PX(246, 250, 255)) : G_(f)); } break;
    case MA_STRIPE: PIXELS { int b = x / 16 & 1; float f = 1 - (x % 16 == 0 ? 0.24f : 0) - 0.12f * y / 64; pset(x, y, snow && y < 26 - (int)(whash((u32)x / 4, 2, 2) % 8) ? PX(246, 250, 255) : b ? mul(PX(255, 252, 240), f) : G_(196 * f)); } break;
    case MA_BARK: PIXELS pset(x, y, G_(204 - (whash((u32)x / 3, (u32)y / 9, 31) % 4 == 0 ? 46 : 0) + (x % 9 < 2 ? -40 : x % 9 < 4 ? 26 : 0))); break;
    case MA_GLASS: PIXELS { int e = x < 6 || x > 57 || y < 6 || y > 57 || (x > 29 && x < 34); float d = hypotf(x - 31.5f, y - 36) / 40; pset(x, y, e ? PX(74, 68, 90) : mix(PX(255, 250, 222), PX(255, 200, 96), clampf(d, 0, 1))); } break;
    case MA_BARREL: PIXELS { int h = (y > 8 && y < 15) || (y > 48 && y < 55); pset(x, y, h ? (y % 6 == 3 ? PX(134, 134, 150) : PX(100, 100, 116)) : mul(wd.c[x % 11 == 0 ? 1 : 2], 0.94f + (whash((u32)x / 11, 2, 3) & 7) * 0.02f)); } break;
    case MA_DOOR: cv_new(MTC, MTC); home_door(16, 60, 24, 45); break;
    case MA_WINDOW: home_window(6, 5, 14, 18, PX(112, 72, 50), 0, 0); break;
    case MA_RUNE: PIXELS pset(x, y, G_(206 + (NOISE(0, x * 4, y * 4) - 128) * 0.24f + (NOISE(1, x * 4, y * 4) - 128) * 0.2f)); for (int i = 0; i < 4; i++) { box(26, 8 + i * 13, 12, 3, PX(130, 240, 230)); box(i & 1 ? 23 : 36, 12 + i * 13, 4, 6, PX(130, 240, 230)); } break;
    case MA_BARS: PIXELS if (x % 12 < 3 || y % 16 < 3) pset(x, y, x % 12 == 0 ? PX(112, 108, 134) : PX(74, 70, 92)); break;
    case MA_SAIL: PIXELS { int g = x % 16 < 2 || y % 16 < 2 || x > 61 || y > 61; pset(x, y, g ? PX(140, 98, 62) : (x + y) % 9 == 0 ? PX(234, 220, 190) : PX(246, 234, 206)); } break;
    case MA_WATER: PIXELS pset(x, y, mix(PX(40, 62, 100), PX(84, 128, 168), NOISE(1, x * 4, y * 4) / 255.0f)); break;
    default: PIXELS pset(x, y, G_(236 + (int)(whash((u32)x / 2, (u32)y / 2, 12) & 15)));
    }
#undef PIXELS
#undef G_
}
/* half as large, what is see-through left out of the mixing */
static void halved(const u32 *b, int w, int h, u32 *to) {
    for (int y = 0; y < h / 2; y++) for (int x = 0; x < w / 2; x++) {
        int a = 0, r = 0, g = 0, bl = 0;
        for (int k = 0; k < 4; k++) { u32 c = b[(y * 2 + k / 2) * w + x * 2 + k % 2]; int o = (int)(c >> 24); a += o; r += (int)cr(c) * o; g += (int)cg(c) * o; bl += (int)cb(c) * o; }
        to[y * (w / 2) + x] = a ? (PX(r / a, g / a, bl / a) & 0xFFFFFF) | (u32)(a / 4) << 24 : 0;
    }
}
static void make_solids(void) {
    u32 *b = malloc(sizeof(u32) * MTW * MTH), *h = malloc(sizeof(u32) * MTW * MTH / 4);
    for (int sn = 0; sn < 2 && b && h; sn++) {
        memset(b, 0, sizeof(u32) * MTW * MTH);
        for (int m = 0; m < NMA; m++) {
            mat_paint(m, sn); bleed(cv.p, cv.w, cv.h);
            mat_w[m] = m == MA_DOOR ? 32 : fminf(cv.w, MTC); mat_h[m] = m == MA_WINDOW ? 28 : fminf(cv.h, MTC);
            if (m == MA_WINDOW) mat_w[m] = 26;
            for (int y = 0; y < cv.h && y < MTC; y++) memcpy(b + (m / 8 * MTC + y) * MTW + m % 8 * MTC, cv.p + y * cv.w, sizeof(u32) * (size_t)clampi(cv.w, 0, MTC));
        }
        int w = MTW, q = MTH;
        for (int l = 0; l < 3; l++) {
            SDL_Texture *t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, q);
            if (t) { SDL_UpdateTexture(t, NULL, b, w * 4); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear); }
            mat_tex[sn][l] = t;
            if (l == 2) break;
            halved(b, w, q, h);
            w /= 2; q /= 2; bleed(h, w, q); memcpy(b, h, sizeof(u32) * (size_t)(w * q));
        }
    }
    free(b); free(h);
}

/* ---------- the faces of one thing, gathered and then sent from the far to the near ---------- */
typedef struct { float key; SDL_Vertex v[4]; int see; } Side;      /* see: one sees through its gaps */
static Side sides[420];
static int nsides;
static struct { float x, y, b, c, s, eh, a, k; u32 lc; int snow; } so;     /* where it stands, on what height, how it is turned, how high the eye is */
typedef struct { float x, y, h; } S3;
static int side_cmp(const void *a, const void *b) { float d = ((const Side *)b)->key - ((const Side *)a)->key; return d < 0 ? -1 : d > 0; }
static u32 glint(u32 c, u32 l) { return PX(cr(c) * cr(l) / 255, cg(c) * cg(l) / 255, cb(c) * cb(l) / 255); }
static void uv_of(int m, float u, float v, SDL_FPoint *o) { u = clampf(u, 0, 1); v = clampf(v, 0, 1); o->x = (m % 8 * MTC + 2 + u * (mat_w[m] - 4)) / MTW; o->y = (m / 8 * MTC + 2 + v * (mat_h[m] - 4)) / MTH; }
static S3 stood(S3 p) { p.x *= so.k; p.y *= so.k; p.h *= so.k; return (S3){so.x + p.x * so.c - p.y * so.s, so.y + p.x * so.s + p.y * so.c, so.b + p.h}; }
/* a, b, c, d: upper left, upper right, lower right, lower left, seen from outside. two: 0 hidden from behind, 1 seen from both sides, 2 and darker within */
static float narrow = 1;                                 /* how much of the picture's width the upper edge takes, for what runs to a point */
static void quad(int m, S3 a, S3 b, S3 c, S3 d, float u0, float v0, float u1, float v1, u32 col, int two, float first) {
    if (nsides >= LEN(sides)) return;
    S3 p[4] = {stood(a), stood(b), stood(c), stood(d)};
    float ex = p[2].x - p[0].x, ey = p[2].y - p[0].y, eh = p[2].h - p[0].h, fx = p[3].x - p[1].x, fy = p[3].y - p[1].y, fh = p[3].h - p[1].h;
    float nx = ey * fh - eh * fy, ny = eh * fx - ex * fh, nh = ex * fy - ey * fx, l = sqrtf(nx * nx + ny * ny + nh * nh) + 1e-6f;
    float mx = (p[0].x + p[1].x + p[2].x + p[3].x) / 4, my = (p[0].y + p[1].y + p[2].y + p[3].y) / 4, mh = (p[0].h + p[1].h + p[2].h + p[3].h) / 4;
    int out = nx * (eye_x - mx) + ny * (eye_y - my) + nh * (so.eh - mh) > 0;
    if (!out && !two) return;
    float f = two == 1 ? 1 : 0.85f + 0.15f * ny / l + 0.04f * nx / l + 0.16f * nh / l, key = 0;
    if (!out && two == 2) f = 0.55f;
    Side *o = &sides[nsides];
    const float um = (u0 + u1) / 2, ud = (u1 - u0) / 2 * narrow, U[4] = {um - ud, um + ud, u1, u0}, V_[4] = {v0, v0, v1, v1};
    SDL_Color q = lit(glint(col, so.lc), f, so.a);
    for (int i = 0; i < 4; i++) { float dp; if (cam_see(p[i].x, p[i].y, p[i].h, &o->v[i].position.x, &o->v[i].position.y, &dp) <= 0) return; key += dp / 4; uv_of(m, U[i], V_[i], &o->v[i].tex_coord); o->v[i].color = q; }
    o->key = key - first; o->see = m == MA_SAIL || m == MA_BARS; nsides++;
}
/* a ball of leaves */
static void leafball(int m, float x, float y, float h, float r, float f, int flip) {
    if (nsides >= LEN(sides)) return;
    S3 p = stood((S3){x, y, h});
    float sx, sy, dp, k = cam_see(p.x, p.y, p.h, &sx, &sy, &dp);
    if (k <= 0 || dp < 34) return;
    Side *o = &sides[nsides++];
    SDL_Color q = lit(so.lc, f, so.a);
    for (int i = 0; i < 4; i++) { int R = i == 1 || i == 2, B = i > 1; o->v[i].position = (SDL_FPoint){sx + (R ? r : -r) * k, sy + (B ? r : -r) * 0.94f * k}; uv_of(m, R ^ flip, B, &o->v[i].tex_coord); o->v[i].color = q; }
    o->key = dp - r * 0.3f; o->see = 1;
}
/* something long and round between two points: it looks alike from all sides too */
static void bough(int m, S3 a, S3 b, float w0, float w1, u32 col) {
    if (nsides >= LEN(sides)) return;
    float x0, y0, x1, y1, d0, d1; S3 p = stood(a), q = stood(b);
    float k0 = cam_see(p.x, p.y, p.h, &x0, &y0, &d0), k1 = cam_see(q.x, q.y, q.h, &x1, &y1, &d1), dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
    if (k0 <= 0 || k1 <= 0 || l < 0.01f) return;
    dx /= l; dy /= l; w0 *= so.k; w1 *= so.k;
    Side *o = &sides[nsides++];
    const float X[4] = {x0 + dy * w0 * k0, x0 - dy * w0 * k0, x1 - dy * w1 * k1, x1 + dy * w1 * k1}, Y[4] = {y0 - dx * w0 * k0, y0 + dx * w0 * k0, y1 + dx * w1 * k1, y1 - dx * w1 * k1};
    SDL_Color c = lit(glint(col, so.lc), 0.86f, so.a);
    for (int i = 0; i < 4; i++) { o->v[i].position = (SDL_FPoint){X[i], Y[i]}; uv_of(m, i == 1 || i == 2 ? 0.45f : 0.05f, i > 1, &o->v[i].tex_coord); o->v[i].color = c; }
    o->key = (d0 + d1) / 2; o->see = 0;
}
/* turned on a lathe: n sides between two rings; u: how much of the picture a side takes */
static void ring(int m, float x, float y, int n, float r0, float h0, float r1, float h1, float v0, float v1, float u, u32 col, int two) {
    if (m != MA_STRIPE && m != MA_BARREL) narrow = clampf(r1 / r0, 0, 1);      /* never past the picture's edge: SDL then draws nothing at all of what goes with it */
    for (int i = 0; i < n; i++) {
        float a = 1.5707963f + (i - 0.5f) * 6.2831853f / n, b = a + 6.2831853f / n, ca = cosf(a), sa = sinf(a), cb_ = cosf(b), sb = sinf(b), q = u >= 1 ? 0 : fmodf(i * u, 1.0f - u + 0.001f);
        quad(m, (S3){x + cb_ * r1, y + sb * r1, h1}, (S3){x + ca * r1, y + sa * r1, h1}, (S3){x + ca * r0, y + sa * r0, h0}, (S3){x + cb_ * r0, y + sb * r0, h0}, q, v0, q + u, v1, col, two, 0);
    }
    narrow = 1;
}
static void disc(int m, float x, float y, int n, float r, float h, u32 col, float first) {      /* n even */
    for (int i = 0; i < n / 2 - 1; i++) {
        float t = 1.5707963f - 3.14159265f / n, w = 6.2831853f / n;
        float a = t + i * w, b = a + w, c = t - (i + 1) * w, d = c + w;
        quad(m, (S3){x + cosf(c) * r, y + sinf(c) * r, h}, (S3){x + cosf(d) * r, y + sinf(d) * r, h}, (S3){x + cosf(a) * r, y + sinf(a) * r, h}, (S3){x + cosf(b) * r, y + sinf(b) * r, h}, 0.1f, 0.1f, 0.9f, 0.9f, col, 1, first);
    }
}
static u32 topped(u32 c) { return so.snow ? PX(250, 252, 255) : c; }
/* a block, narrower or wider at the top; its upper side too */
static void block(int m, float x, float y, float w0, float d0, float h0, float w1, float d1, float h1, float v1, u32 col) {
    S3 t[4] = {{x - w1, y - d1, h1}, {x + w1, y - d1, h1}, {x + w1, y + d1, h1}, {x - w1, y + d1, h1}}, b[4] = {{x - w0, y - d0, h0}, {x + w0, y - d0, h0}, {x + w0, y + d0, h0}, {x - w0, y + d0, h0}};
    for (int i = 0; i < 4; i++) { int j = (i + 1) & 3; quad(m, t[j], t[i], b[i], b[j], 0, 0, 1, v1, col, 0, 0); }
    if (so.b + h1 < so.eh) quad(m == MA_GLASS || m == MA_RUNE ? MA_ROCK : m, t[0], t[1], t[2], t[3], 0, 0, 1, 1, topped(col), 1, 0);
}
/* a roof with two slopes and a gable at both ends, its ridge from west to east */
static void gable(float x, float y, float w, float d, float h0, float h1, u32 roof, u32 wall) {
    S3 r0 = {x - w, y, h1}, r1 = {x + w, y, h1};
    quad(MA_SHINGLE, r0, r1, (S3){x + w, y + d, h0}, (S3){x - w, y + d, h0}, 0, 0, 1, 1, roof, 2, 0);
    quad(MA_SHINGLE, r1, r0, (S3){x - w, y - d, h0}, (S3){x + w, y - d, h0}, 0, 0, 1, 1, roof, 2, 0);
    if (wall) for (int s = -1; s <= 1; s += 2) quad(MA_PLANK, (S3){x + s * (w - 2), y, h1 - 1}, (S3){x + s * (w - 2), y, h1 - 1}, (S3){x + s * (w - 2), y - s * (d - 2), h0}, (S3){x + s * (w - 2), y + s * (d - 2), h0}, 0, 0, 1, 1, wall, 1, 0);
}
/* two sheets that cross, for what is thin */
static void crossed(int m, float w, float h) {
    for (int i = 0; i < 2; i++) { float x = (i ? 0.7071f : 0.7071f) * w / 2, y = (i ? 0.7071f : -0.7071f) * w / 2; quad(m, (S3){-x, -y, h}, (S3){x, y, h}, (S3){x, y, 0}, (S3){-x, -y, 0}, 0, 0, 1, 1, 0xFFFFFFFFu, 1, 0); }
}
static void door_on(float y, float h) { quad(MA_DOOR, (S3){-16, y, h + 60}, (S3){16, y, h + 60}, (S3){16, y, h - 3}, (S3){-16, y, h - 3}, 0, 0, 1, 1, WHITE_, 0, 14); }
static void hatch_on(float h) { quad(MA_PLANK, (S3){-9, -42, h + 0.6f}, (S3){9, -42, h + 0.6f}, (S3){9, -26, h + 0.6f}, (S3){-9, -26, h + 0.6f}, 0, 0, 1, 1, PX(112, 78, 54), 1, 4); }
static void window_on(float x, float y, float h) { quad(MA_WINDOW, (S3){x - 13, y, h + 28}, (S3){x + 13, y, h + 28}, (S3){x + 13, y, h}, (S3){x - 13, y, h}, 0, 0, 1, 1, WHITE_, 0, 14); }

static void grow_tree(int kind, int v) {
    const u32 BK = PX(150, 108, 80);
    if (kind == PR_PINE) {
        float H = v & 1 ? 232 : 256, low = 66, R = 47;
        ring(MA_BARK, 0, 0, 6, 9, 0, 5, 84, 0, 1, 0.3f, BK, 0);
        int T = 6, N = 8, m = v & 1 ? MA_PINE1 : MA_PINE;
        for (int i = 0; i < T; i++) {
            float q = (float)i / T, h = low + (H - low) * powf(q, 0.9f) * 0.94f, up = (H - low) / T * 1.55f * (1 - q * 0.25f), r = (R * powf(1 - q, 0.85f) + 5) * (0.92f + (whash((u32)i, (u32)v, 2) % 16) * 0.01f), top = fminf(h + up, H), turn = i * 0.39f, c = so.c, s = so.s;
            so.c = c * cosf(turn) - s * sinf(turn); so.s = s * cosf(turn) + c * sinf(turn);
            ring(m, 0, 0, N, r, h - r * 0.16f, r * (i == T - 1 ? 0.02f : 0.18f), top, 0, 1, 0.5f, mix(PX(196, 204, 214), WHITE_, q), so.b + h > so.eh - 20 ? 2 : 0);
            so.c = c; so.s = s;
        }
        return;
    }
    int wl = kind == PR_WILLOW, m = wl ? MA_WILLOW : MA_LEAF + v;
    float H = wl ? 164 : v & 1 ? 192 : 208, hc = wl ? 116 : H - 64, rx = wl ? 60 : 50, rh = wl ? 26 : 40, r = wl ? 27 : 29;
    ring(MA_BARK, 0, 0, 6, 16, 0, 9.5f, 18, 0.6f, 1, 0.3f, BK, 0); ring(MA_BARK, 0, 0, 6, 9.5f, 18, 6.5f, hc - 10, 0, 0.7f, 0.3f, BK, 0);
    for (int i = 0; i < 3; i++) { float a = i * 2.1f + v; bough(MA_BARK, (S3){0, 0, hc - 44}, (S3){cosf(a) * rx * 0.7f, sinf(a) * rx * 0.7f, hc - 4}, 4.5f, 2, BK); }
    const int n = 15;
    float ex = eye_x - so.x, ey = eye_y - so.y, el = hypotf(ex, ey) + 0.01f;
    ex /= el; ey /= el;
    r *= 1.06f;
    leafball(m, 0, 0, hc, r * 1.25f, 0.62f, 0);
    for (int i = 0; i < n; i++) {                        /* spread evenly over the crown, each with the light its side gets */
        float u = 1 - (i + 0.5f) * 1.78f / n, q = sqrtf(1 - u * u), a = i * 2.39996f + v, x = cosf(a) * q, y = sinf(a) * q;
        S3 d = {x * so.c - y * so.s, x * so.s + y * so.c, u};
        float seen = clampf((d.x * ex + d.y * ey + 0.72f) / 0.3f, 0, 1);       /* those behind all the others draw in, bit by bit */
        if (seen <= 0) continue;
        leafball(i % 2 && !wl ? m + 4 : m, x * rx, y * rx, hc + u * rh, seen * r * (0.92f + (whash((u32)i, (u32)v, 5) & 15) * 0.012f), 0.86f + 0.10f * d.y + 0.03f * d.x + 0.17f * d.h, (int)(whash((u32)i, (u32)v, 6) & 1));
    }
    if (wl) ring(MA_CURTAIN, 0, 0, 10, 84, 34, 62, 122, 0, 1, 1, PX(236, 240, 232), 2);
}
/* what stands in the houses: the boxes of rooms.h. What stands on something is drawn after it */
static int so_open;                                     /* the tower we stand on ourselves: without its roof, and nothing between us and the land. 2: only the lamp room, over who stands behind it */
static void furniture_parts(int kind, int v) {
    static const u8 M[] = {[BM_WOOD] = MA_PLANK, [BM_PLAIN] = MA_PLAIN, [BM_STONE] = MA_BLOCK, [BM_BOOKS] = MA_BOOKS, [BM_JARS] = MA_JARS, [BM_FIRE] = MA_FIRE, [BM_LEAF] = MA_LEAF, [BM_STEEL] = MA_PLAIN, [BM_CLOTH] = MA_PLAIN};
    int n = 0;
    for (int i = 0; i < LEN(BITS); i++) if (BITS[i].kind == kind && BITS[i].vars >> v & 1) {
        const Bit *b = &BITS[i];
        int from = nsides;
        if (b->mat == BM_LEAF) { for (int q = 0; q < 6; q++) leafball((v > 1 ? MA_BERRY : MA_BUSH) + (v & 1), cosf(q * 1.05f) * 5, b->y + sinf(q * 1.05f) * 5, 17 + (q & 1) * 5, 7, 0.9f, q & 1); leafball(MA_BUSH, 0, b->y, 25, 7, 1, 0); }
        else if (b->mat == BM_FIRE) { u32 lc = so.lc; so.lc = WHITE_; for (int q = 0; q < (b->w < 4 ? 2 : 1); q++) { float X = q ? 0 : b->w, Y = q ? b->w : 0; quad(MA_FIRE, (S3){b->x - X, b->y - Y, b->h1}, (S3){b->x + X, b->y + Y, b->h1}, (S3){b->x + X, b->y + Y, b->h0}, (S3){b->x - X, b->y - Y, b->h0}, 0, 0, 1, 1, WHITE_, 1, 0); } so.lc = lc; }
        else if (b->mat == BM_ROUND) { ring(MA_PLAIN, b->x, b->y, 12, b->w, b->h0, b->w, b->h1, 0, 1, 1, mul(b->col, 0.86f), 0); disc(MA_PLAIN, b->x, b->y, 12, b->w, b->h1, b->col, 0); }
        else block(M[b->mat], b->x, b->y, b->w, b->d, b->h0, b->w, b->d, b->h1, b->mat == BM_STONE ? clampf((b->h1 - b->h0) / 60, 0.2f, 1) : 1, b->col);
        for (int q = from; q < nsides; q++) sides[q].key -= b->h0 * 0.8f + n * 0.3f + (kind == PR_SHELF && n ? 30 : 0);
        n++;
    }
}
/* everything a thing of this kind is made of */
static void solid_parts(int kind, int v) {
    if (is_furniture(kind)) { furniture_parts(kind, v); return; }
    static const u32 TENT[4] = {PX(206, 92, 66), PX(70, 124, 142), PX(214, 160, 74), PX(126, 92, 150)}, BOAT[4] = {PX(74, 134, 160), PX(196, 84, 70), PX(226, 184, 96), PX(98, 142, 104)};
    const u32 ST = PX(170, 170, 184), IR = PX(92, 86, 110), WD = PX(172, 122, 78), GO = PX(236, 190, 96);
    switch (kind) {
    case PR_TREE: case PR_PINE: case PR_WILLOW: grow_tree(kind, v); break;
    case PR_BUSH: { int m = (v > 1 ? MA_BERRY : MA_BUSH) + (v & 1); static const float B[6][4] = {{0, 0, 13, 12}, {-11, 3, 10, 9.5f}, {11, -2, 10, 10}, {2, 10, 9, 9}, {-3, -10, 10, 9.5f}, {3, 1, 19, 9}}; for (int i = 0; i < 6; i++) leafball(m, B[i][0], B[i][1], B[i][2], B[i][3] * 1.2f, i == 0 ? 0.8f : 0.92f + B[i][2] * 0.006f, i & 1); break; }
    case PR_STONE: {
        float R[8]; for (int i = 0; i < 7; i++) R[i] = 0.82f + (whash((u32)i, (u32)v, 41) & 15) * 0.024f;
        static const float P[4][2] = {{16, 0}, {15, 9}, {9, 17}, {0.5f, 19}};
        for (int j = 0; j < 3; j++) for (int i = 0; i < 7; i++) { int n = (i + 1) % 7; float a = i * 0.8976f, b = a + 0.8976f; quad(j == 0 && !so.snow ? MA_ROCK : MA_MOSS, (S3){cosf(b) * P[j + 1][0] * R[n], sinf(b) * P[j + 1][0] * R[n] * 0.8f, P[j + 1][1]}, (S3){cosf(a) * P[j + 1][0] * R[i], sinf(a) * P[j + 1][0] * R[i] * 0.8f, P[j + 1][1]}, (S3){cosf(a) * P[j][0] * R[i], sinf(a) * P[j][0] * R[i] * 0.8f, P[j][1]}, (S3){cosf(b) * P[j][0] * R[n], sinf(b) * P[j][0] * R[n] * 0.8f, P[j][1]}, i * 0.1f, 0, i * 0.1f + 0.4f, 0.5f, j == 2 ? topped(ST) : ST, 0, 0); }
        break; }
    case PR_MENHIR: {
        float H = (40 + v * 5) * 1.7f, w = 11 + (v & 1) * 2.5f, lean = (v - 1.5f) * 4; u32 c = v & 2 ? PX(176, 172, 188) : PX(196, 186, 178);
        const float hs[4] = {0, H * 0.45f, H * 0.86f, H}, ws[4] = {w * 1.12f, w, w * 0.86f, w * 0.45f};
        for (int j = 0; j < 3; j++) for (int i = 0; i < 6; i++) { float a = 1.5708f + (i - 0.5f) * 1.0472f, b = a + 1.0472f, l0 = lean * hs[j] / H, l1 = lean * hs[j + 1] / H; quad(j == 1 ? MA_ROCK : MA_MOSS, (S3){cosf(b) * ws[j + 1] + l1, sinf(b) * ws[j + 1] * 0.62f, hs[j + 1]}, (S3){cosf(a) * ws[j + 1] + l1, sinf(a) * ws[j + 1] * 0.62f, hs[j + 1]}, (S3){cosf(a) * ws[j] + l0, sinf(a) * ws[j] * 0.62f, hs[j]}, (S3){cosf(b) * ws[j] + l0, sinf(b) * ws[j] * 0.62f, hs[j]}, i * 0.12f, 0, i * 0.12f + 0.4f, 1, c, 0, 0); }
        if (v == 3) for (int s = 1; s >= -1; s -= 2) quad(MA_RUNE, (S3){-6 * s + lean * 0.7f, 8.4f * s, H * 0.78f}, (S3){6 * s + lean * 0.7f, 8.4f * s, H * 0.78f}, (S3){6 * s + lean * 0.3f, 9 * s, H * 0.34f}, (S3){-6 * s + lean * 0.3f, 9 * s, H * 0.34f}, 0.2f, 0, 0.8f, 1, c, 0, 6);
        break; }
    case PR_LAMP:
        block(MA_ROCK, 0, 0, 6, 6, 0, 5, 5, 5, 1, ST); block(MA_PLAIN, 0, 0, 2.2f, 2.2f, 5, 1.8f, 1.8f, 45, 1, IR);
        block(MA_PLAIN, 0, 0, 3, 3, 43, 7.5f, 7.5f, 46, 1, IR); block(MA_GLASS, 0, 0, 5.8f, 5.8f, 46, 7, 7, 60, 1, WHITE_);
        ring(MA_PLAIN, 0, 0, 4, 12.4f, 59.5f, 0.6f, 69, 0, 1, 1, topped(IR), 2); block(MA_PLAIN, 0, 0, 1, 1, 68, 1, 1, 72, 1, GO); break;
    case PR_TORCH: ring(MA_BARK, 0, 0, 6, 2.6f, 0, 2.2f, 24, 0, 1, 0.3f, WD, 0); ring(MA_PLAIN, 0, 0, 6, 6.5f, 0, 5, 4, 0, 1, 1, IR, 0); ring(MA_PLAIN, 0, 0, 6, 3, 21, 6.2f, 28, 0, 1, 1, IR, 2); break;
    case PR_CRATE:
        if (v & 1) { block(MA_PLANK, 0, 0, 8.5f, 8.5f, 0, 8.5f, 8.5f, 17, 0.6f, WD); for (int s = -1; s <= 1; s += 2) for (int j = 0; j < 2; j++) block(MA_PLAIN, s * 8.2f, (j * 2 - 1) * 8.2f, 1.2f, 1.2f, 0, 1.2f, 1.2f, 17.6f, 1, PX(128, 88, 56)); }
        else { ring(MA_BARREL, 0, 0, 8, 7, 0, 8.6f, 9, 0.5f, 1, 0.5f, WHITE_, 0); ring(MA_BARREL, 0, 0, 8, 8.6f, 9, 7, 18, 0, 0.5f, 0.5f, WHITE_, 0); disc(MA_PLANK, 0, 0, 8, 6.6f, 17, topped(PX(150, 104, 66)), 1); } break;
    case PR_FENCE: block(MA_PLANK, 0, 0, 1.8f, 1.8f, 0, 1.8f, 1.8f, 13, 1, WD); break;
    case PR_WELL:
        disc(MA_WATER, 0, 0, 8, 12, 8, WHITE_, -6); ring(MA_BLOCK, 0, 0, 8, 15.5f, 0, 15, 14, 0, 0.5f, 0.5f, ST, 0);
        for (int i = 0; i < 8; i++) { float a = 1.5708f + (i - 0.5f) * 0.7854f, b = a + 0.7854f; quad(MA_ROCK, (S3){cosf(a) * 11, sinf(a) * 11, 14}, (S3){cosf(b) * 11, sinf(b) * 11, 14}, (S3){cosf(b) * 15.5f, sinf(b) * 15.5f, 14}, (S3){cosf(a) * 15.5f, sinf(a) * 15.5f, 14}, 0, 0, 0.5f, 0.3f, topped(PX(196, 194, 206)), 1, 0); quad(MA_BLOCK, (S3){cosf(a) * 11.5f, sinf(a) * 11.5f, 14}, (S3){cosf(b) * 11.5f, sinf(b) * 11.5f, 14}, (S3){cosf(b) * 11.5f, sinf(b) * 11.5f, 7}, (S3){cosf(a) * 11.5f, sinf(a) * 11.5f, 7}, 0, 0, 0.5f, 0.3f, PX(120, 120, 136), 0, 0); }
        for (int s = -1; s <= 1; s += 2) block(MA_PLANK, s * 13, 0, 1.6f, 1.6f, 0, 1.6f, 1.6f, 39, 1, WD);
        bough(MA_BARK, (S3){-13, 0, 33}, (S3){13, 0, 33}, 1.6f, 1.6f, WD); bough(MA_PLAIN, (S3){0, 0, 33}, (S3){0, 0, 23}, 0.5f, 0.5f, PX(220, 200, 160)); ring(MA_BARREL, 0, 0, 6, 2.6f, 18, 3.2f, 23, 0, 1, 1, WHITE_, 2);
        gable(0, 0, 18, 14, 37, 50, PX(206, 98, 80), WD); break;
    case PR_WAYSTONE: block(MA_ROCK, 0, 0, 12, 10, 0, 11, 9, 5, 0.3f, ST); block(MA_RUNE, 0, 0, 9, 7, 5, 6, 5, 44, 1, PX(158, 166, 200)); block(MA_ROCK, 0, 0, 6, 5, 44, 2.5f, 2, 49, 0.3f, PX(158, 166, 200)); break;
    case PR_COLUMN: {                                   /* grown by the drop, from the floor and from the roof until they met */
        static const float R[] = {15, 11, 8.5f, 7.2f, 7, 7.6f, 9.5f, 13, 18};
        for (int j = 0; j < 8; j++) ring(MA_ROCK, 0, 0, 8, R[j], j * 23.0f, R[j + 1], j * 23.0f + 23, 0, 1, 0.33f, PX(132, 158, 166), 0);
        break; }
    case PR_POST:                                       /* in the diggings: four timbers under a cross of beams */
        for (int j = 0; j < 4; j++) block(MA_PLANK, j & 1 ? 7 : -7, j & 2 ? 7 : -7, 3.2f, 3.2f, 0, 3.2f, 3.2f, 164, 1, WD);
        block(MA_PLANK, 0, 0, 15, 4, 164, 15, 4, 174, 1, WD); block(MA_PLANK, 0, 0, 4, 15, 174, 4, 15, 184, 1, WD); break;
    case PR_PILLAR: {
        u32 c = PX(148, 152, 178); int broken = v & 1; float H = broken ? 58 : 70;
        if (halls(my_zone)) {                           /* in the halls they carry the vault */
            block(MA_BLOCK, 0, 0, 13, 13, 0, 13, 13, 9, 0.25f, c);
            for (int j = 0; j < 4; j++) ring(MA_ROCK, 0, 0, 8, 9.5f - j * 0.25f, 9 + j * 39.5f, 9.25f - j * 0.25f, 48.5f + j * 39.5f, 0, 1, 0.33f, c, 0);
            block(MA_BLOCK, 0, 0, 10, 10, 167, 15, 15, 180, 0.25f, c); break;
        }
        block(MA_BLOCK, 0, 0, 13, 13, 0, 13, 13, 7, 0.25f, c); ring(MA_ROCK, 0, 0, 8, 9.5f, 7, 8.5f, 38, 0, 1, 0.33f, c, 0); ring(MA_ROCK, 0, 0, 8, 8.5f, 38, 8.5f, H, 0, 1, 0.33f, c, 0);
        if (broken) disc(MA_ROCK, 0, 0, 8, 8.5f, H, c, 0); else block(MA_BLOCK, 0, 0, 10, 10, 70, 13, 13, 77, 0.25f, c); break; }
    case PR_GATE: {
        u32 c = PX(160, 156, 180);
        quad(MA_PLAIN, (S3){-30, -9, 78}, (S3){30, -9, 78}, (S3){30, -9, 0}, (S3){-30, -9, 0}, 0, 0, 1, 1, PX(18, 14, 28), 1, -8);
        for (int s = -1; s <= 1; s += 2) for (int j = 0; j < 2; j++) block(MA_BLOCK, s * 40, 0, 11, 11, j * 38, 11, 11, j * 38 + 38, 1, c);
        for (int j = -1; j <= 1; j++) block(MA_BLOCK, j * 36, 0, 18, 13, 75, 18, 13, 90, 0.5f, c);
        quad(MA_BARS, (S3){-29, 2, 76}, (S3){29, 2, 76}, (S3){29, 2, 56}, (S3){-29, 2, 56}, 0, 0, 1, 0.4f, WHITE_, 1, 0); quad(MA_PLAIN, (S3){-6, 13.4f, 87}, (S3){6, 13.4f, 87}, (S3){6, 13.4f, 77}, (S3){-6, 13.4f, 77}, 0, 0, 1, 1, GO, 0, 6); break; }
    case PR_TENT:
        for (int j = 0; j < 2; j++) ring(MA_STRIPE, 0, 0, 12, j ? 30 : 50, j ? 34 : 0, j ? 2 : 30, j ? 72 : 34, j ? 0 : 0.5f, j ? 0.5f : 1, 0.5f, TENT[v], 0);
        quad(MA_PLAIN, (S3){-1, 40, 44}, (S3){1, 40, 44}, (S3){13, 50, 0}, (S3){-13, 50, 0}, 0, 0, 1, 1, PX(64, 40, 44), 0, 16); quad(MA_PLAIN, (S3){1, 40.5f, 44}, (S3){2, 40.5f, 44}, (S3){20, 50.5f, 0}, (S3){12, 50.5f, 0}, 0, 0, 1, 1, mul(TENT[v], 1.2f), 0, 18);
        bough(MA_BARK, (S3){0, 0, 70}, (S3){0, 0, 86}, 1.2f, 1, WD); quad(MA_PLAIN, (S3){0, 0, 86}, (S3){17, 0, 81}, (S3){17, 0, 80}, (S3){0, 0, 75}, 0, 0, 1, 1, GO, 1, 0); break;
    case PR_BEACON: case PR_MILL: {
        int b = kind == PR_BEACON; float R0 = b ? 47 : 49, R1 = b ? 29 : 32, H = b ? 208 : 178; u32 c = b ? PX(222, 208, 200) : PX(244, 228, 204);
        if (b) { ring(MA_BLOCK, 0, 0, 12, 54, 0, 53, 9, 0, 0.25f, 0.5f, c, 0); disc(MA_ROCK, 0, 0, 12, 53, 9, topped(c), -40); }
        for (int j = 0; j < 5; j++) ring(MA_BLOCK, 0, 0, 12, R0 + (R1 - R0) * j / 5, H * j / 5 + (b && !j ? 9 : 0), R0 + (R1 - R0) * (j + 1) / 5, H * (j + 1) / 5, 0, 1, 0.5f, c, 0);
        door_on(R0 * 0.966f + 0.8f, b ? 9 : 0); window_on(0, R0 * 0.966f + (R1 - R0) * 0.5f + 1, H * 0.46f); window_on(0, R0 * 0.966f + (R1 - R0) * 0.8f + 1, H * 0.74f);
        if (b) {
            ring(MA_BLOCK, 0, 0, 12, 30, 196, 49, 214, 0, 0.5f, 0.5f, c, 0); ring(MA_BLOCK, 0, 0, 12, 49, 214, 49, 220, 0, 0.2f, 0.5f, c, 0); disc(MA_ROCK, 0, 0, 12, 49, 220, c, -30); ring(MA_BARS, 0, 0, 12, 47, 220, 47, 232, 0, 0.4f, 0.75f, GO, 1);
            ring(MA_PLAIN, 0, 0, 8, 12, 220, 18, 230, 0, 1, 1, GO, 0); disc(MA_PLAIN, 0, 0, 8, 17.4f, 229, PX(120, 60, 40), 4); for (int i = 0; i < 4; i++) { float a = 0.7854f + i * 1.5708f; block(MA_PLAIN, cosf(a) * 46, sinf(a) * 46, 2.4f, 2.4f, 220, 2.4f, 2.4f, so_open ? 233 : 264, 1, GO); }
            if (so_open) hatch_on(220); else ring(MA_SHINGLE, 0, 0, 8, 55, 262, 1, 304, 0, 1, 0.5f, PX(196, 96, 84), 2);
        } else {
            ring(MA_SHINGLE, 0, 0, 12, 40, 176, 1, 228, 0, 1, 0.5f, PX(196, 92, 78), 2);
            bough(MA_BARK, (S3){0, 28, 186}, (S3){0, 48, 186}, 4, 4, WD);
            for (int i = 0; i < 4; i++) { float a = 0.42f + i * 1.5708f, x = cosf(a), h = sinf(a); S3 p0 = {x * 18, 46, 186 + h * 18}, p1 = {x * 98, 46, 186 + h * 98}; quad(MA_SAIL, p0, p1, (S3){p1.x - h * 25, 46, p1.h + x * 25}, (S3){p0.x - h * 25, 46, p0.h + x * 25}, 0, 0, 1, 0.5f, WHITE_, 1, 0); bough(MA_PLAIN, (S3){0, 47, 186}, (S3){x * 102, 47, 186 + h * 102}, 2.2f, 1.6f, PX(150, 104, 66)); }
        }
        break; }
    case PR_LIGHT: {
        u32 w = PX(248, 242, 232), rd = PX(214, 82, 72);
        if (so_open == 2) { ring(MA_GLASS, 0, 0, 8, 19, 220, 19, 256, 0, 1, 1, WHITE_, 0); ring(MA_PLAIN, 0, 0, 8, 31, 254, 1, 288, 0, 1, 1, topped(rd), 2); break; }
        ring(MA_ROCK, 0, 0, 10, 60, 0, 48, 14, 0, 0.5f, 0.6f, ST, 0); disc(MA_ROCK, 0, 0, 10, 48, 14, topped(ST), -40);
        for (int j = 0; j < 6; j++) ring(MA_PLAIN, 0, 0, 12, 44 - j * 3, 14 + j * 33, 41 - j * 3, 47 + j * 33, 0, 1, 1, j & 1 ? rd : w, 0);
        door_on(44, 14); window_on(0, 34.5f, 112); window_on(0, 29, 172);
        ring(MA_PLAIN, 0, 0, 12, 27, 200, 48, 216, 0, 1, 1, GO, 0); ring(MA_PLAIN, 0, 0, 12, 48, 216, 48, 220, 0, 1, 1, GO, 0); disc(MA_PLAIN, 0, 0, 12, 48, 220, mul(GO, 0.8f), -30); ring(MA_BARS, 0, 0, 12, 46, 220, 46, 232, 0, 0.4f, 0.75f, GO, 1); ring(MA_GLASS, 0, 0, 8, 19, 220, 19, 256, 0, 1, 1, WHITE_, 0); if (so_open) hatch_on(220); ring(MA_PLAIN, 0, 0, 8, 31, 254, 1, 288, 0, 1, 1, topped(rd), 2);
        block(MA_PLAIN, 66, 0, 23, 20, 0, 23, 20, 50, 1, w); gable(66, 0, 28, 26, 48, 80, rd, w); window_on(66, 20.8f, 14); break; }
    case PR_BOAT: {
        static const float X[6] = {-27, -18, -6, 8, 19, 28}, W[6] = {5, 9, 11, 10.5f, 7, 0.6f}, T_[6] = {14, 12.5f, 12, 12, 13.5f, 17}; u32 c = BOAT[v], in = PX(150, 104, 66);
        for (int i = 0; i < 5; i++) for (int s = 1; s >= -1; s -= 2) {
            int a = s > 0 ? i : i + 1, b = s > 0 ? i + 1 : i;
            S3 p = {X[a], W[a] * s, T_[a]}, q = {X[b], W[b] * s, T_[b]}, p1 = {X[a], W[a] * s * 0.5f, 0}, q1 = {X[b], W[b] * s * 0.5f, 0};
            quad(MA_PLANK, p, q, q1, p1, 0, 0, 1, 1, c, 0, 0); quad(MA_PLAIN, (S3){p.x, p.y * 1.05f, p.h + 1.5f}, (S3){q.x, q.y * 1.05f, q.h + 1.5f}, (S3){q.x, q.y * 1.03f, q.h - 1}, (S3){p.x, p.y * 1.03f, p.h - 1}, 0, 0, 1, 1, PX(246, 236, 212), 0, 1);
            quad(MA_PLANK, (S3){q.x, q.y * 0.9f, q.h}, (S3){p.x, p.y * 0.9f, p.h}, p1, q1, 0, 0, 1, 1, in, 0, 0);
        }
        quad(MA_PLANK, (S3){-27, -5, 14}, (S3){-27, 5, 14}, (S3){-27, 2.5f, 0}, (S3){-27, -2.5f, 0}, 0, 0, 1, 1, c, 1, 0);
        quad(MA_PLANK, (S3){-26, -3, 3}, (S3){20, -3, 3}, (S3){20, 3, 3}, (S3){-26, 3, 3}, 0, 0, 1, 1, mul(in, 0.7f), 1, -6);
        for (int i = 0; i < 2; i++) quad(MA_PLANK, (S3){-13 + i * 22.0f, -10, 9}, (S3){-8 + i * 22.0f, -10, 9}, (S3){-8 + i * 22.0f, 10, 9}, (S3){-13 + i * 22.0f, 10, 9}, 0, 0, 0.4f, 1, WD, 1, 0);
        bough(MA_BARK, (S3){0, 0, 2}, (S3){0, 0, 44}, 1.4f, 1, WD); quad(MA_PLAIN, (S3){-1, 0, 42}, (S3){-1, 0, 42}, (S3){-1, 0, 16}, (S3){-20, 2, 16}, 0, 0, 1, 1, PX(240, 228, 200), 1, 0); break; }
    case PR_REED: crossed(MA_REED + v, 24, 34); break;
    case PR_FLOWER: crossed(MA_FLOWER + v, 16, 14); break;
    case PR_HEATHER: crossed(MA_HEATHER + v, 20, 15); break;
    case PR_DRIFT: case PR_BONES: { int m = (kind == PR_DRIFT ? MA_DRIFT : MA_BONES) + v; float w = kind == PR_DRIFT ? 13 : 9, d = w * 0.6f; quad(m, (S3){-w, -d, 1.5f}, (S3){w, -d, 1.5f}, (S3){w, d, 1}, (S3){-w, d, 1}, 0, 0, 1, 1, WHITE_, 1, 0); break; }
    }
}
/* which way round it stands: what has a front keeps it to the south, the rest as it happens */
static float solid_turn(int kind, float x, float y) {
    float h = (whash((u32)(int)x, (u32)(int)y, 57) & 63) / 64.0f;
    if (tree_no(kind) >= 0 || kind == PR_BUSH || kind == PR_STONE || kind == PR_REED || kind == PR_FLOWER || kind == PR_HEATHER || kind == PR_DRIFT || kind == PR_BONES) return h * 6.2831853f;
    return kind == PR_CRATE || kind == PR_MENHIR ? (h - 0.5f) * 0.9f : kind == PR_BOAT ? (h - 0.5f) * 0.6f : 0;
}
/* base: how high up it stands, on a cliff; a: how much of it there is to see */
static void draw_solid(int kind, int v, float x, float y, float base, u32 lc, float a) {
    float sx, sy, dp, k = cam_see(x, y, base, &sx, &sy, &dp), yaw = solid_turn(kind, x, y);
    if (a < 0.02f || k <= 0) return;
    v &= 3; nsides = 0;
    so.x = x; so.y = y; so.c = cosf(yaw); so.s = sinf(yaw); so.b = base; so.k = big_too(kind); so.eh = bc.dist * bc.sp; so.lc = lc; so.a = a; so.snow = snowy(my_zone);
    solid_parts(kind, v);
    SDL_Texture *t = mat_tex[so.snow][k * FS > 1.7f ? 0 : k * FS > 0.85f ? 1 : 2];
    if (!t || !nsides) return;
    qsort(sides, (size_t)nsides, sizeof *sides, side_cmp);
    if (gvt != t) { gsend(); gvt = t; }
    for (int i = 0; i < nsides; i++) {
        if (ngvb + 6 > LEN(gvb)) gsend();
        SDL_Vertex *o = &gvb[ngvb], *q = sides[i].v;
        if (fog_on && sides[i].see) for (int j = 0; j < 4; j++) q[j].color.a = (u8)(q[j].color.a * (1 - fogged(q[j].position.y, sides[i].key)));
        o[0] = q[0]; o[1] = q[1]; o[2] = q[2]; o[3] = q[0]; o[4] = q[2]; o[5] = q[3]; ngvb += 6;
        if (!fog_on || sides[i].see || fogged(q[0].position.y, sides[i].key) + fogged(q[2].position.y, sides[i].key) < 0.004f) continue;
        if (ngvb + 6 > LEN(gvb)) gsend();
        o = &gvb[ngvb]; ngvb += 6;
        for (int j = 0; j < 4; j++) { q[j].color = fog_at(q[j].position.y, sides[i].key, a); uv_of(MA_WHITE, 0.5f, 0.5f, &q[j].tex_coord); }
        o[0] = q[0]; o[1] = q[1]; o[2] = q[2]; o[3] = q[0]; o[4] = q[2]; o[5] = q[3];
    }
    land_quads += nsides;
}
#else
static int so_open;
static void make_solids(void) { }
static void draw_solid(int kind, int v, float x, float y, float base, u32 lc, float a) { (void)kind; (void)v; (void)x; (void)y; (void)base; (void)lc; (void)a; }
#endif
#endif
