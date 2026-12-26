/* The mountains round a land. The map only says that nobody can go there; how
 * high they stand follows from how far it is to open ground: a cliff first,
 * then slopes, ridges and snow. Both views draw from this, so what is a peak
 * from above is the same peak from the road. Where a land lies high itself
 * (T_DROP) there is nothing out there but air. */
#ifndef VW_RISE_H
#define VW_RISE_H
#include "world.h"
enum { RISE_OUT = 40, CLIFF = 70 };                     /* how many tiles it goes on past the map */
static struct { int zone, w, h, bw, bh; short *top; u8 *rock, *full; } rise = {.zone = -1};      /* the height at each corner of each tile; which tiles are rock, and which blocks of eight by eight: 0 none, 1 some, 2 all, and all around them */
/* Outside the map a road goes on for a while between the slopes and bends out of sight. How far it has swung to the side, k tiles out */
enum { WAY_ON = 30 };
static float way_bend(float k) { return k > 6 ? (k - 6) * (k - 6) * 0.028f : 0; }
static int way_side(const Zone *z, const Exit *q) { return q->x == 0 && q->w < q->h ? 0 : q->x + q->w >= z->w && q->w < q->h ? 1 : q->y == 0 ? 2 : q->y + q->h >= z->h ? 3 : -1; }
/* is this tile, in or out of the map, open ground? */
static int open_at(const Zone *z, int x, int y) {
    if (x >= 0 && y >= 0 && x < z->w && y < z->h) return z->t[y * z->w + x] != T_ROCK;
    if (z->past == T_DROP) return 1;
    for (int i = 0; i < z->nex; i++) {
        const Exit *q = &z->ex[i];
        int s = way_side(z, q);
        if (s < 0) continue;
        int out = s == 0 ? -x : s == 1 ? x - z->w + 1 : s == 2 ? -y : y - z->h + 1;
        float mid = s < 2 ? q->y + q->h * 0.5f : q->x + q->w * 0.5f, at = (s < 2 ? y : x) + 0.5f;
        if (out > 0 && out < WAY_ON && fabsf(at - mid - way_bend((float)out)) < (s < 2 ? q->h : q->w) * 0.5f + 1.5f) return 1;
    }
    return z == &ZN[Z_SHORE] && y > 150 && (x < -14 - (y - 150) / 6 || x > z->w + 14 + (y - 150) / 6 || (x >= 0 && x < z->w));      /* the sea goes on */
}
static void rise_make(int zone) {
    const Zone *z = &ZN[zone];
    if (rise.zone == zone) return;
    rise.zone = zone; free(rise.top); free(rise.rock); free(rise.full); rise.top = NULL; rise.rock = rise.full = NULL;
    if (indoors(zone)) return;
    int W = z->w + 2 * RISE_OUT + 1, H = z->h + 2 * RISE_OUT + 1;
    short *d = malloc(sizeof(short) * (size_t)(W * H));
    rise.w = W; rise.h = H; rise.bw = (W - 1) / 8; rise.bh = (H - 1) / 8;
    rise.rock = calloc((size_t)(W * H), 1); rise.full = calloc((size_t)(rise.bw * rise.bh), 1);
    if (!d || !rise.rock || !rise.full) { free(d); return; }
    for (int i = 0; i < W * H; i++) d[i] = 3000;
    for (int y = 0; y < H - 1; y++) for (int x = 0; x < W - 1; x++) if (!open_at(z, x - RISE_OUT, y - RISE_OUT)) rise.rock[y * W + x] = 1; else d[y * W + x] = d[y * W + x + 1] = d[(y + 1) * W + x] = d[(y + 1) * W + x + 1] = 0;
    /* the distance, in fifths of a tile, there and back again */
#define LOW(o, c) if (d[i + (o)] + (c) < d[i]) d[i] = (short)(d[i + (o)] + (c))
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { int i = y * W + x; if (x) LOW(-1, 5); if (y) { LOW(-W, 5); if (x) LOW(-W - 1, 7); if (x < W - 1) LOW(-W + 1, 7); } }
    for (int y = H - 1; y >= 0; y--) for (int x = W - 1; x >= 0; x--) { int i = y * W + x; if (x < W - 1) LOW(1, 5); if (y < H - 1) { LOW(W, 5); if (x) LOW(W - 1, 7); if (x < W - 1) LOW(W + 1, 7); } }
#undef LOW
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        int i = y * W + x, X = x - RISE_OUT, Y = y - RISE_OUT;
        float k = d[i] / 5.0f, o = fmaxf(fmaxf(-X, X - z->w), fmaxf(-Y, Y - z->h));      /* (past the map there are no cliffs: there the slopes begin at the ground) */
        float big = wnoise(x + 7, y + 3, 19, 501) / 255.0f, crag = wnoise(x, y, 5, 502) / 255.0f - 0.5f, up = 1 - expf(-fmaxf(0, k - 1) / 13);
        d[i] = (short)((o > 0 ? CLIFF * fminf(1, k / 2.5f) : CLIFF) + up * (330 + 420 * big) + crag * fminf(k * 7, 74) * (k > 1));
    }
    for (int j = 0; j < rise.bh; j++) for (int i = 0; i < rise.bw; i++) { int n = 0, by = 0; for (int k = 0; k < 100; k++) { int x = i * 8 + k % 10 - 1, y = j * 8 + k / 10 - 1, in = k % 10 && k % 10 < 9 && k / 10 && k / 10 < 9, r = x < 0 || y < 0 || x >= W - 1 || y >= H - 1 || rise.rock[y * W + x]; if (in) n += r; else by += r; } rise.full[j * rise.bw + i] = n == 64 && by == 36 ? 2 : n > 0; }
    /* Seen from far off a slope is drawn in pieces of four tiles, and those of its neighbour may be of two: along the borders of
     * the blocks the ground runs straight from fourth to fourth, so that no gap opens between them. */
#define SOLID_(X, Y) (rise.rock[(Y) * W + (X)] && rise.rock[(Y) * W + (X) - 1] && rise.rock[((Y) - 1) * W + (X)] && rise.rock[((Y) - 1) * W + (X) - 1])
    for (int y = 8; y < H - 9; y++) for (int x = 8; x < W - 9; x++) {
        if (y % 8 == 0 && x % 4) { int a = x & ~3, ok = 1; for (int k = a; k <= a + 4; k++) ok &= SOLID_(k, y); if (ok) d[y * W + x] = (short)((d[y * W + a] * (4 - x % 4) + d[y * W + a + 4] * (x % 4)) / 4); }
        else if (x % 8 == 0 && y % 4) { int a = y & ~3, ok = 1; for (int k = a; k <= a + 4; k++) ok &= SOLID_(x, k); if (ok) d[y * W + x] = (short)((d[a * W + x] * (4 - y % 4) + d[(a + 4) * W + x] * (y % 4)) / 4); }
    }
#undef SOLID_
    rise.top = d;
}
static float rise_at(int x, int y) { x += RISE_OUT; y += RISE_OUT; return !rise.top ? CLIFF : rise.top[clampi(y, 0, rise.h - 1) * rise.w + clampi(x, 0, rise.w - 1)]; }
static int rock_at(int x, int y) { x += RISE_OUT; y += RISE_OUT; return rise.rock && x >= 0 && y >= 0 && x < rise.w - 1 && y < rise.h - 1 && rise.rock[y * rise.w + x]; }
/* how steep it is about this tile, a step to a step: trees don't hold on a wall */
static float rise_steep(int x, int y) {
    float s = 0;
    for (int k = -2; k <= 2; k += 2) s = fmaxf(s, hypotf(rise_at(x + k + 1, y) - rise_at(x + k - 1, y), rise_at(x, y + k + 1) - rise_at(x, y + k - 1)) / (2 * TILE));
    return s;
}
static float rise_px(float px, float py) {              /* in between the corners, by pixels of the map */
    float x = px / TILE, y = py / TILE, fx = x - floorf(x), fy = y - floorf(y);
    int i = (int)floorf(x), j = (int)floorf(y);
    return (rise_at(i, j) * (1 - fx) + rise_at(i + 1, j) * fx) * (1 - fy) + (rise_at(i, j + 1) * (1 - fx) + rise_at(i + 1, j + 1) * fx) * fy;
}
#endif
