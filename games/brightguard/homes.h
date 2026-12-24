/* Houses, painted at the size of the people who live in them: a door that a
 * man in a tall hat walks through upright, windows at the height of his eyes.
 * From above one sees the front under its roof. From behind you a house is a
 * box: the front, a side, the shingles and the chimney lie together in one
 * picture, which land.h lays round it. */
#ifndef VW_HOMES_H
#define VW_HOMES_H

typedef struct { int W, D, wall, rise, floors; } Home;  /* half the width, the depth, how high the walls and the roof above them are */
static inline int is_house(int kind) { return kind == PR_HOUSE || kind == PR_SHOP || kind == PR_INN; }
/* The same from every side, and as large outside as the rooms are inside: 17 by 11 tiles, the smithy 21 by 13, the inn 27 by 15. */
static inline const Home *home_of(int kind) {
    static const Home house = {136, 176, 104, 74, 2}, shop = {168, 208, 108, 84, 2}, inn = {216, 240, 156, 100, 3};
    return kind == PR_INN ? &inn : kind == PR_SHOP ? &shop : &house;
}
#define EAVES 6                                         /* how far the roof reaches past the walls */
#define SMOKE_W 14                                      /* the chimney */
#define SMOKE_H 30
static float home_slope(const Home *o) { return hypotf(o->D / 2.0f + EAVES, o->rise + 3.0f); }
/* where the parts lie in the picture: front, side, roof below one another, the chimney beside the side */
static int home_pw(const Home *o) { return o->W * 2 + EAVES * 2 + 2; }
static int home_ph(const Home *o) { return o->wall * 2 + (int)home_slope(o) + 3; }

static u32 shingle(int x, int y, Ramp r, int snow, int end) {      /* y from the ridge down, end: how long the slope is */
    int row = y / 7, o = (row & 1) * 5, u = (x + o + 700) % 10, v = y % 7, c = (x + o + 700) / 10;
    u32 h = whash((u32)c, (u32)row, 5), q = mul(r.c[2], 0.88f + (h & 31) * 0.009f);
    if (y < 3) q = r.c[y == 2 ? 1 : 3];
    else if (v == 6) q = r.c[1]; else if (u == 0) q = mix(r.c[1], r.c[2], 0.35f); else if (v == 0) q = mix(q, r.c[3], 0.4f);
    if (y >= end - 2) q = r.c[y == end - 1 ? 0 : 1];
    if (snow) {
        int thin = y > end - 12 ? (int)(whash((u32)x / 5, 1, 62) % 5) : (int)(whash((u32)x / 6, (u32)y / 5, 62) % 26);
        if (y < end - 2 - (int)(whash((u32)x / 4, 9, 62) % 4) && thin) q = mix(PX(214, 227, 246), PX(251, 253, 255), v == 6 || u == 0 ? 0.35f : 0.9f);
    }
    return q;
}
static void home_window(int x, int y, int w, int h, u32 shut, int box_, int snow) {
    Ramp wd = ramp(PX(112, 72, 50)), s = ramp(shut);
    slab(x - 8, y, 6, h, s); slab(x + w + 2, y, 6, h, s);
    for (int j = 3; j < h - 2; j += 3) { box(x - 7, y + j, 4, 1, s.c[1]); box(x + w + 3, y + j, 4, 1, s.c[1]); }
    box(x - 2, y - 2, w + 4, h + 4, wd.c[1]); box(x - 2, y - 2, w + 4, 1, wd.c[3]);
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) pset(x + i, y + j, i + j < w / 2 ? PX(255, 246, 204) : j > h - 5 ? PX(238, 178, 92) : PX(255, 216, 126));
    box(x + w / 2, y, 1, h, wd.c[1]); box(x, y + h / 2, w, 1, wd.c[1]);
    slab(x - 3, y + h + 1, w + 6, 2, wd);
    if (snow) box(x - 3, y + h, w + 6, 1, PX(246, 250, 255));
    else if (box_) { slab(x - 1, y + h + 2, w + 2, 4, wd); for (int i = 0; i < w + 2; i += 2) { u32 q = whash((u32)(x + i), (u32)y, 8); box(x - 1 + i, y + h - (int)(q % 2), 2, 3, PX(86, 140, 70)); if (q >> 4 & 1) pset(x - 1 + i, y + h - 1, q >> 6 & 1 ? PX(240, 110, 120) : PX(255, 232, 140)); } }
}
static void home_door(int cx, int foot, int w, int h) {
    Ramp fr = ramp(PX(104, 66, 46)), d = ramp(PX(128, 70, 50)), st = ramp(PX(150, 146, 154));
    int x = cx - w / 2, y = foot - h;
    for (int j = -5; j < h; j++) for (int i = -4; i < w + 4; i++) {        /* an arch of wood in the wall */
        float u = (i + 0.5f - w / 2.0f) / (w / 2.0f), top = 7 * u * u;
        if (j < top - 5) continue;
        int in = i >= 0 && i < w && j >= top;
        pset(x + i, y + j, !in ? fr.c[i < -2 ? 3 : i > w + 1 ? 1 : 2] : j < top + 1 || i == 0 ? d.c[0] : d.c[i % 6 == 0 ? 0 : i % 6 == 1 ? 3 : 2]);
    }
    for (int k = 0; k < 2; k++) box(x + 1, y + 12 + k * (h - 24), w * 2 / 3, 2, PX(66, 60, 76));
    box(x + w - 5, y + h / 2, 2, 3, PX(244, 204, 96));
    if (w > 28) { box(cx, y + 2, 1, h - 2, d.c[0]); box(cx - 4, y + h / 2, 2, 3, PX(244, 204, 96)); }
    slab(x - 6, foot - 3, w + 12, 3, st);
}
/* one wall: stone at the foot, plaster between timbers; front or side */
static void home_wall(int x0, int y0, const Home *o, int front, int kind, int v, int snow) {
    static const u32 PL[4] = {PX(236, 219, 188), PX(228, 222, 206), PX(240, 224, 184), PX(222, 216, 190)}, SH[4] = {PX(92, 128, 112), PX(166, 84, 74), PX(84, 112, 152), PX(150, 106, 64)};
    int w = front ? o->W * 2 : o->D, h = o->wall, fh = h / o->floors, inn = kind == PR_INN, bays = front ? (inn ? 13 : kind == PR_SHOP ? 11 : 9) : (inn ? 9 : 7);
    Ramp wd = ramp(PX(120, 78, 54));
    u32 pl = kind == PR_INN ? PX(242, 226, 192) : PL[v & 3], sh = kind == PR_INN ? PX(70, 118, 110) : SH[v & 3];
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        u32 c = mul(pl, 0.97f + (whash((u32)x / 3, (u32)y / 2, 3) & 7) * 0.007f - (y < 5 ? 0.22f - y * 0.03f : 0));      /* in the shade of the eaves */
        if (y >= h - 11) { int row = (h - 1 - y) / 4, u = (x + (row & 1) * 5) % 11; c = u == 0 || (h - 1 - y) % 4 == 3 ? PX(94, 90, 104) : mul(PX(148, 144, 154), 0.9f + (whash((u32)(x + (row & 1) * 5) / 11, (u32)row, 4) & 15) * 0.013f); }
        pset(x0 + x, y0 + y, c);
    }
    for (int f = 0; f < o->floors; f++) {
        int top = y0 + f * fh, bot = f == o->floors - 1 ? y0 + h - 11 : top + fh;
        slab(x0, top, w, 4, wd); if (f < o->floors - 1) slab(x0, bot - 4, w, 5, wd); else box(x0, bot - 2, w, 2, wd.c[1]);
        for (int k = 0; k <= bays; k++) slab(x0 + (w - 4) * k / bays, top + 3, 4, bot - top - 3, wd);
        for (int k = 0; k < bays; k++) {
            int a = x0 + (w - 4) * k / bays + 4, b = x0 + (w - 4) * (k + 1) / bays, m = (a + b) / 2, win = front ? (k - bays / 2) & 1 : k & 1;
            if (front && k == bays / 2 && f == o->floors - 1) continue;                                  /* the door */
            if (front && f == 0 && o->floors > 1 && k == bays / 2) win = 1;
            if (win) home_window(m - 6, y0 + (f + 1) * fh - 42, 12, 17, sh, front, snow);
            else { box(a, top + (bot - top) / 2, b - a, 3, wd.c[2]); box(a, top + (bot - top) / 2 + 2, b - a, 1, wd.c[1]); if (k == 0 || k == bays - 1 || !front) line(k < bays / 2 ? a : b, bot - 2, k < bays / 2 ? b : a, top + (bot - top) / 2 + 3, 3, wd.c[2]); }
        }
    }
    if (!front) return;
    home_door(x0 + o->W, y0 + h, kind == PR_INN ? 46 : 34, 46);
    if (kind == PR_SHOP) {                              /* the smith's sign */
        int x = x0 + o->W + 25, y = y0 + h - 44;
        box(x - 2, y - 4, 20, 2, PX(64, 58, 74)); slab(x, y, 17, 14, ramp(PX(150, 100, 60)));
        line(x + 3, y + 11, x + 13, y + 3, 2, PX(224, 230, 240)); line(x + 4, y + 4, x + 12, y + 11, 2, PX(96, 70, 56)); box(x + 2, y + 2, 5, 3, PX(170, 176, 190));
    } else if (kind == PR_INN) {
        int x = x0 + o->W + 31, y = y0 + h - 45;
        box(x - 4, y - 4, 24, 2, PX(64, 58, 74)); slab(x, y, 18, 15, ramp(PX(74, 104, 100))); box(x + 5, y + 4, 7, 8, PX(246, 216, 130)); box(x + 12, y + 6, 2, 4, PX(246, 216, 130)); box(x + 5, y + 3, 7, 2, PX(255, 252, 240));
    } else { int x = x0 + o->W + 23, y = y0 + h - 40; box(x, y - 2, 5, 1, PX(64, 58, 74)); box(x, y, 5, 6, PX(255, 222, 130)); box(x, y + 6, 5, 1, PX(64, 58, 74)); }      /* a lamp by the door */
}
static u32 home_tile(int kind, int v) {
    static const u32 c[4] = {PX(184, 84, 66), PX(86, 118, 162), PX(166, 114, 62), PX(112, 136, 88)};
    return kind == PR_INN ? PX(200, 104, 60) : kind == PR_SHOP ? PX(92, 104, 130) : c[v & 3];
}
static void home_smoke(int x, int y, int snow) {
    for (int j = 0; j < SMOKE_H; j++) for (int i = 0; i < SMOKE_W; i++) { int row = j / 4, u = (i + (row & 1) * 3) % 7; pset(x + i, y + j, j < 3 ? PX(120, 98, 98) : u == 0 || j % 4 == 3 ? PX(112, 88, 88) : mul(PX(164, 132, 122), 0.92f + (whash((u32)(i + (row & 1) * 3) / 7, (u32)row, 6) & 7) * 0.02f)); }
    box(x, y, SMOKE_W, snow ? 3 : 1, snow ? PX(248, 251, 255) : PX(176, 150, 144));
}
/* as it stands on the map seen from above */
static void home_sprite(int kind, int v, int snow) {
    const Home *o = home_of(kind);
    int w = o->W * 2 + EAVES * 2, rh = o->D, h = o->wall + rh;      /* (all of the floor it covers, and the wall in front) */
    Ramp r = ramp(home_tile(kind, v));
    cv_new(w, h);
    home_wall(EAVES, rh, o, 1, kind, v, snow);
    home_smoke(w * 3 / 4, 0, snow);
    for (int y = 6; y < rh; y++) { int in = (int)((1 - (float)(y - 6) / (rh - 6)) * w * 0.15f); for (int x = in; x < w - in; x++) { u32 c = shingle(x, y - 6, r, snow, rh - 6); pset(x, y, x > w - in - w / 9 ? mul(c, 0.88f) : c); } }
    outline();
}
/* the parts for the box */
static void home_parts(int kind, int v, int snow) {
    const Home *o = home_of(kind);
    Ramp r = ramp(home_tile(kind, v));
    int rl = (int)home_slope(o);
    cv_new(home_pw(o), home_ph(o));
    home_wall(0, 0, o, 1, kind, v, snow); home_wall(0, o->wall + 1, o, 0, kind, v, snow); home_smoke(o->D + 2, o->wall + 1, snow);
    for (int y = 0; y < rl; y++) for (int x = 0; x < o->W * 2 + EAVES * 2; x++) pset(x, o->wall * 2 + 2 + y, shingle(x, y, r, snow, rl));
}
/* three sizes of it: up close with sharp pixels, and two for further off, so that nothing flickers when it turns */
static SDL_Texture *home_tex[3][4][2][3];
static SDL_Texture *home_pic(int kind, int v, int snow, int size) {
    int k = kind == PR_INN ? 2 : kind == PR_SHOP;
    SDL_Texture **t = home_tex[k][v & 3][snow];
    if (k) t = home_tex[k][0][snow];
    if (t[size]) return t[size];
    home_parts(kind, v, snow);
    int w = cv.w, h = cv.h;
    u32 *q = cv_up(), *b = size ? NULL : malloc(sizeof(u32) * (size_t)(w * h * 16));      /* the largest only once somebody comes that close */
    for (int s = 0; s < 3; s++) {
        if (t[s] || (s == 0 && !b)) continue;
        int m = 4 >> s;
        const u32 *src = s == 0 ? b : s == 1 ? q : cv.p;
        if (s == 0) for (int y = 0; y < h * 4; y++) for (int x = 0; x < w * 4; x++) b[y * w * 4 + x] = q[y / 2 * w * 2 + x / 2];
        if (!(t[s] = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w * m, h * m))) continue;
        SDL_UpdateTexture(t[s], NULL, src, w * m * 4); SDL_SetTextureBlendMode(t[s], SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t[s], SDL_ScaleModeLinear);
    }
    free(b);
    return t[size];
}
#endif
