/* The ground, painted piece by piece around whoever walks on it. Two sheets
 * lie on each other: one as fine as the map, for what is close, and one four
 * times as coarse, that reaches to the horizon. Each keeps to its size and is
 * wrapped round: a piece that is left behind on one side makes room for a new
 * one on the other. So a land costs the same memory and the same wait however
 * large it is. Under both lies the whole land at a tile to a pixel, for the
 * moments when a piece isn't dry yet. */
#ifndef VW_GROUND_H
#define VW_GROUND_H
enum { GPIECE = 128, GSIDE = 10, GSHEET = GPIECE * GSIDE };
static const int GSTEP[2] = {1, 4};                     /* how many pixels of the map a texel covers */
typedef struct { SDL_Texture *t; int x0, y0, full; short at[GSIDE * GSIDE][2]; } Sheet;    /* x0, y0: the first piece it holds; at: which piece lies where, -1 none */
static Sheet soil[2];
static SDL_Texture *ground_low;
static int ground_zone = -1;
static u32 ground_dot(const Zone *z, int zone, int x, int y) {
    u32 c = ground_px(z, zone, x, y); int d = shade ? shade[(y >> 2) * (z->w * TILE / 4) + (x >> 2)] : 0; if (snowy(zone)) d = d * 2 / 3;
    return d && c >> 24 ? mix(c, PX(cr(c) * 122 / 255, cg(c) * 140 / 255, cb(c) * 160 / 255), (d + NOISE(0, x * 2, y * 2) / 4) / 40 * 40 / 255.0f) : c;
}
static void piece_paint(int zone, int l, int px, int py, u32 *b) {
    const Zone *z = &ZN[zone];
    int s = GSTEP[l], W = z->w * TILE, H = z->h * TILE;
    for (int y = 0; y < GPIECE; y++) for (int x = 0; x < GPIECE; x++) {
        int X = (px * GPIECE + x) * s, Y = (py * GPIECE + y) * s;
        u32 *o = &b[y * GPIECE + x];
        if (X < 0 || Y < 0 || X >= W || Y >= H) { *o = 0; continue; }
        if (l == 0) { *o = ground_dot(z, zone, X, Y); continue; }
        u32 p = ground_dot(z, zone, X, Y + 1), q = ground_dot(z, zone, X + 2, Y + 3);
        *o = (p & q) >> 24 ? PX((cr(p) + cr(q)) / 2, (cg(p) + cg(q)) / 2, (cb(p) + cb(q)) / 2) : p >> 24 ? p : q;
    }
}
/* helping hands, each with a piece of its own; they wait between two pieces */
enum { HANDS = 3 };
static struct { SDL_Thread *th; SDL_sem *go; SDL_atomic_t st; int zone, l, x, y; u32 *b; } hand[HANDS];     /* st: 0 idle, 1 at work, 2 done, 3 to go home */
static int hand_run(void *u) {
    int i = (int)(intptr_t)u;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    for (;;) {
        SDL_SemWait(hand[i].go);
        if (SDL_AtomicGet(&hand[i].st) == 3) return 0;
        piece_paint(hand[i].zone, hand[i].l, hand[i].x, hand[i].y, hand[i].b);
        SDL_AtomicSet(&hand[i].st, 2);
    }
}
static int hands_up(void) {
    static int n = -1;
    if (n >= 0) return n;
    n = 0;
    for (int most = clampi(SDL_GetCPUCount() - 1, 1, HANDS); n < most; n++) {
        if (!(hand[n].b = malloc(sizeof(u32) * GPIECE * GPIECE)) || !(hand[n].go = SDL_CreateSemaphore(0)) || !(hand[n].th = SDL_CreateThread(hand_run, "ground", (void *)(intptr_t)n))) break;
    }
    return n;
}
static void hands_rest(void) { for (int i = 0; i < hands_up(); i++) { while (SDL_AtomicGet(&hand[i].st) == 1) SDL_Delay(1); SDL_AtomicSet(&hand[i].st, 0); } }
static void hands_home(void) { for (int i = 0; i < HANDS; i++) if (hand[i].th) { while (SDL_AtomicGet(&hand[i].st) == 1) SDL_Delay(1); SDL_AtomicSet(&hand[i].st, 3); SDL_SemPost(hand[i].go); SDL_WaitThread(hand[i].th, NULL); hand[i].th = NULL; } }
static int wrapped(int a) { a %= GSIDE; return a < 0 ? a + GSIDE : a; }
static int slot_of(int x, int y) { return wrapped(y) * GSIDE + wrapped(x); }
static int piece_in(const Sheet *q, int x, int y) { return x >= q->x0 && y >= q->y0 && x < q->x0 + GSIDE && y < q->y0 + GSIDE; }
static int piece_dry(int l, int x, int y) { const Sheet *q = &soil[l]; int s = slot_of(x, y); return piece_in(q, x, y) && q->at[s][0] == x && q->at[s][1] == y; }
static int piece_busy(int l, int x, int y) { for (int i = 0; i < hands_up(); i++) if (SDL_AtomicGet(&hand[i].st) && hand[i].l == l && hand[i].x == x && hand[i].y == y) return 1; return 0; }
static void piece_hang(int l, int x, int y, const u32 *b) {
    Sheet *q = &soil[l];
    int s = slot_of(x, y);
    SDL_Rect r = {s % GSIDE * GPIECE, s / GSIDE * GPIECE, GPIECE, GPIECE};
    SDL_UpdateTexture(q->t, &r, b, GPIECE * 4); q->at[s][0] = (short)x; q->at[s][1] = (short)y;
}
/* move a soil along with us; what falls off it is wiped */
static void sheet_move(int l, float x, float y) {
    static const u32 none[GPIECE * GPIECE];
    Sheet *q = &soil[l];
    const Zone *z = &ZN[ground_zone];
    float p = (float)(GPIECE * GSTEP[l]);
    int x0 = (int)floorf(x / p + 0.5f) - GSIDE / 2, y0 = (int)floorf(y / p + 0.5f) - GSIDE / 2;
    if (abs(x0 - q->x0) + abs(y0 - q->y0) == 1 && fabsf(x / p - q->x0 - GSIDE / 2) < 0.7f && fabsf(y / p - q->y0 - GSIDE / 2) < 0.7f) { x0 = q->x0; y0 = q->y0; }      /* not to and fro */
    q->x0 = x0; q->y0 = y0; q->full = 1;
    for (int j = y0; j < y0 + GSIDE; j++) for (int i = x0; i < x0 + GSIDE; i++) {
        int s = slot_of(i, j);
        if (q->at[s][0] == i && q->at[s][1] == j) continue;
        if (i < 0 || j < 0 || i * p >= z->w * TILE || j * p >= z->h * TILE) { piece_hang(l, i, j, none); continue; }      /* off the map there is nothing to paint */
        if (q->at[s][0] != -999) { piece_hang(l, i, j, none); q->at[s][0] = -999; }
        q->full = 0;
    }
}
/* the wettest piece to look after next: the nearest to us, the coarse ones first as they show so much more. within: only as far off as this */
static int piece_next(float x, float y, const float *within, int *l, int *px, int *py) {
    float best = 1e9f;
    for (int k = 0; k < 2; k++) for (int j = soil[k].y0; j < soil[k].y0 + GSIDE; j++) for (int i = soil[k].x0; i < soil[k].x0 + GSIDE; i++) {
        if (soil[k].full || piece_dry(k, i, j) || piece_busy(k, i, j)) continue;
        float p = (float)(GPIECE * GSTEP[k]), dx = fmaxf(0, fabsf((i + 0.5f) * p - x) - p / 2), dy = fmaxf(0, fabsf((j + 0.5f) * p - y) - p / 2), d = fmaxf(dx, dy);
        if (within && (dx > within[k * 2] || dy > within[k * 2 + 1])) continue;
        d = d * (k ? 0.4f : 1) + (k ? 60 : 0);
        if (d < best) { best = d; *l = k; *px = i; *py = j; }
    }
    return best < 1e9f;
}
static int hands_tick(float x, float y, const float *within) {      /* take what is done, give out what is next; how many are at work */
    int busy = 0;
    for (int i = 0; i < hands_up(); i++) {
        int st = SDL_AtomicGet(&hand[i].st);
        if (st == 2) { if (hand[i].zone == ground_zone && piece_in(&soil[hand[i].l], hand[i].x, hand[i].y)) piece_hang(hand[i].l, hand[i].x, hand[i].y, hand[i].b); SDL_AtomicSet(&hand[i].st, st = 0); }
        if (st == 0 && piece_next(x, y, within, &hand[i].l, &hand[i].x, &hand[i].y)) { hand[i].zone = ground_zone; SDL_AtomicSet(&hand[i].st, st = 1); SDL_SemPost(hand[i].go); }
        busy += st == 1;
    }
    return busy;
}
/* once a frame. x, y: what we look at; w, h: what has to be dry before anyone sees it */
static void ground_tick(int zone, float x, float y, float w, float h) {
    static u32 own[GPIECE * GPIECE];
    const Zone *z = &ZN[zone];
    int fresh = zone != ground_zone;
    Uint32 t0 = SDL_GetTicks();
    if (fresh) {
        hands_rest();
        ground_zone = zone; rise_make(zone); make_shade(z);
        for (int l = 0; l < 2; l++) {
            if (!soil[l].t && (soil[l].t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, GSHEET, GSHEET))) SDL_SetTextureBlendMode(soil[l].t, SDL_BLENDMODE_BLEND);
            for (int i = 0; i < GSIDE * GSIDE; i++) soil[l].at[i][0] = -1000;
            soil[l].x0 = -9999;
        }
        if (ground_low) SDL_DestroyTexture(ground_low);
        u32 *b = malloc(sizeof(u32) * (size_t)(z->w * z->h));
        if (b && (ground_low = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, z->w, z->h))) {
            for (int j = 0; j < z->h; j++) for (int i = 0; i < z->w; i++) b[j * z->w + i] = ground_dot(z, zone, i * TILE + 6, j * TILE + 9);
            SDL_UpdateTexture(ground_low, NULL, b, z->w * 4); SDL_SetTextureScaleMode(ground_low, SDL_ScaleModeLinear); SDL_SetTextureBlendMode(ground_low, SDL_BLENDMODE_BLEND);
        }
        free(b);
    }
    if (!soil[0].t || !soil[1].t) return;
    sheet_move(0, x, y); sheet_move(1, x, y);
    float within[4] = {w, h, fresh ? 1100 : 300, fresh ? 1100 : 300};
    for (int l, px, py, busy = 1; ; ) {                 /* what is about to be seen can't wait: everybody paints */
        busy = eg.script ? 0 : hands_tick(x, y, within);
        if (piece_next(x, y, eg.script && fresh ? NULL : within, &l, &px, &py)) { piece_paint(zone, l, px, py, own); piece_hang(l, px, py, own); } else if (busy) {
            int seen = 0;
            for (int i = 0; i < hands_up(); i++) if (SDL_AtomicGet(&hand[i].st)) { float p = (float)(GPIECE * GSTEP[hand[i].l]); seen |= fabsf((hand[i].x + 0.5f) * p - x) - p / 2 < within[hand[i].l * 2] && fabsf((hand[i].y + 0.5f) * p - y) - p / 2 < within[hand[i].l * 2 + 1]; }
            if (!seen) break;
            SDL_Delay(1);
        } else break;
    }
    if (eg.script) { int l, px, py; for (int k = 0; k < 2 && piece_next(x, y, NULL, &l, &px, &py); k++) { piece_paint(zone, l, px, py, own); piece_hang(l, px, py, own); } } else hands_tick(x, y, NULL);
    if (fresh) fprintf(stderr, "brightguard: painted the ground of %s in %u ms\n", ZONE_NAMES[zone], SDL_GetTicks() - t0);
}
/* where a stretch of the map lies in one of the sheets, or in the whole land where it isn't dry; it must not be larger than a piece */
static SDL_Texture *ground_part(float depth, float x0, float y0, float x1, float y1, float *u0, float *v0, float *u1, float *v1) {
    const Zone *z = &ZN[ground_zone];
    for (int l = depth > 320; l < 2; l++) {
        float p = (float)(GPIECE * GSTEP[l]), s = p * GSIDE;
        int ax = (int)floorf(x0 / p), ay = (int)floorf(y0 / p), bx = (int)floorf((x1 - 0.01f) / p), by = (int)floorf((y1 - 0.01f) / p);
        if (!piece_dry(l, ax, ay) || !piece_dry(l, bx, by) || !piece_dry(l, ax, by) || !piece_dry(l, bx, ay)) continue;
        float ox = floorf(x0 / s) * s, oy = floorf(y0 / s) * s;
        if (x1 - ox > s || y1 - oy > s) continue;       /* across the seam */
        *u0 = (x0 - ox) / s; *u1 = (x1 - ox) / s; *v0 = (y0 - oy) / s; *v1 = (y1 - oy) / s;
        return soil[l].t;
    }
    *u0 = x0 / (z->w * TILE); *u1 = x1 / (z->w * TILE); *v0 = y0 / (z->h * TILE); *v1 = y1 / (z->h * TILE);
    return ground_low;
}
/* from above: just a window onto it */
static void ground_flat(int cx, int cy, int w, int h, u32 lc) {
    SDL_Texture *t = soil[0].t;
    if (!t) return;
    SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest); SDL_SetTextureColorMod(t, (u8)cr(lc), (u8)cg(lc), (u8)cb(lc));
    for (int j = cy / GPIECE; j * GPIECE < cy + h; j++) for (int i = cx / GPIECE; i * GPIECE < cx + w; i++) {
        int k = slot_of(i, j);
        SDL_Rect s = {k % GSIDE * GPIECE, k / GSIDE * GPIECE, GPIECE, GPIECE}, d = {i * GPIECE - cx, j * GPIECE - cy, GPIECE, GPIECE};
        if (piece_in(&soil[0], i, j)) SDL_RenderCopy(eg.ren, t, &s, &d);
    }
    SDL_SetTextureColorMod(t, 255, 255, 255);
}
/* a piece of the ground as a picture of its own: x, y, w, h in pixels of the map */
static SDL_Texture *ground_cut(int zone, int x, int y, int w, int h) {
    u32 *b = malloc(sizeof(u32) * (size_t)(w * h));
    SDL_Texture *t = b ? SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h) : NULL;
    if (t) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) b[j * w + i] = ground_px(&ZN[zone], zone, x + i, y + j); SDL_UpdateTexture(t, NULL, b, w * 4); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); }
    free(b);
    return t;
}
#endif
