/* Trees, bushes, stones, lamps and whatever grows: in the walking view they are
 * the very pictures of the map from above, standing up, one and the same at any
 * distance. So nothing turns into something else as one comes nearer. All lie
 * on one sheet, in smaller and smaller copies, so that they don't glitter. */
#ifndef VW_AFAR_H
#define VW_AFAR_H
#include "solid.h"
#include "towers.h"

#define SOLID_FAR 560                                   /* from here on things go out in rows */
static float sight(int kind) {                          /* how far off this can be seen */
    if (indoors(my_zone)) return LAND_FAR;
    if (haze > 0) return LAND_ALL;
    switch (kind) {
    case PR_REED: case PR_FLOWER: case PR_HEATHER: case PR_DRIFT: case PR_BONES: case PR_CRATE: case PR_FENCE: case PR_TORCH: return LAND_FAR;
    default: return LAND_ALL;
    }
}
#if SDL_VERSION_ATLEAST(2, 0, 18)
enum { AFSIZE = 2048, AFMIPS = 4 };
static const u8 AFAR[] = {PR_TREE, PR_PINE, PR_WILLOW, PR_MENHIR, PR_LAMP, PR_BUSH, PR_STONE, PR_REED, PR_FLOWER, PR_HEATHER, PR_DRIFT, PR_BONES};
static struct { SDL_Texture *t[AFMIPS]; struct { short x, y, w, h; float k; u32 mean; } at[LEN(AFAR) * 4]; } afar[2];     /* snow or none; k: pixels to a unit of the map */
static u32 afar_mean(int no, int v) { u32 m = afar[snowy(my_zone)].at[no * 4 + (v & 3)].mean; return m ? m : PX(110, 100, 80); }
static int afar_no(int kind) { for (int i = 0; i < LEN(AFAR); i++) if (AFAR[i] == kind) return i; return -1; }

static void afar_make(int snow) {
    static u8 tried[2];
    if (tried[snow]) return;
    tried[snow] = 1;
    u32 *b = calloc((size_t)(AFSIZE * AFSIZE), sizeof(u32)), *to = malloc(sizeof(u32) * (size_t)(AFSIZE * AFSIZE / 4));
    if (!b || !to) { free(b); free(to); return; }
    int x = 0, y = 0, row = 0;
    for (int i = 0; i < LEN(AFAR) * 4; i++) {
        int kind = AFAR[i / 4], v = i & 3;
        cv_new(1, 1); make_prop(kind, v);
        if (snow) snow_on(kind, v);
        const u32 *q = cv_up();
        int w = cv.w * 2, h = cv.h * 2, e = 16;         /* (room round it, so that the smaller copies don't touch) */
        if (x + w + e > AFSIZE) { x = 0; y += row; row = 0; }
        if (y + h + e > AFSIZE) break;
        for (int j = 0; j < h; j++) memcpy(b + (y + j + e / 2) * AFSIZE + x + e / 2, q + j * w, sizeof(u32) * (size_t)w);
        afar[snow].at[i].x = (short)x; afar[snow].at[i].y = (short)y; afar[snow].at[i].w = (short)(w + e); afar[snow].at[i].h = (short)(h + e); afar[snow].at[i].k = 2 / grown(kind);
        long sum[4] = {0}; for (int j = 0; j < w * h; j++) if (q[j] >> 24 > 127) { sum[0] += cr(q[j]); sum[1] += cg(q[j]); sum[2] += cb(q[j]); sum[3]++; }
        if (sum[3]) afar[snow].at[i].mean = PX(sum[0] / sum[3], sum[1] / sum[3], sum[2] / sum[3]);
        x = (x + w + e + 7) & ~7; if (((h + e + 7) & ~7) > row) row = (h + e + 7) & ~7;
    }
    for (int l = 0, n = AFSIZE; l < AFMIPS; l++) {
        bleed(b, n, n);
        SDL_Texture *p = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, n, n);
        if (p) { SDL_UpdateTexture(p, NULL, b, n * 4); SDL_SetTextureBlendMode(p, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(p, SDL_ScaleModeLinear); }
        afar[snow].t[l] = p;
        if (l < AFMIPS - 1) { halved(b, n, n, to); n /= 2; memcpy(b, to, sizeof(u32) * (size_t)(n * n)); }
    }
    free(b); free(to);
}
static void draw_afar(int no, int v, float x, float y, float base, u32 lc, float a) {
    static const u8 N[6] = {0, 1, 2, 0, 2, 3};
    int i = no * 4 + (v & 3), snow = snowy(my_zone);
    float sx, sy, k = cam_see(x, y, base, &sx, &sy, NULL), q = k / afar[snow].at[i].k, h = q * bc.cp, w = afar[snow].at[i].w, H = afar[snow].at[i].h, dot = q * FS;
    float x0 = sx - w / 2 * q, x1 = sx + w / 2 * q, y1 = sy + (8 + 6) * h, y0 = y1 - H * h;      /* (3 units of it lie before the foot) */
    int l = dot > 0.72f ? 0 : dot > 0.36f ? 1 : dot > 0.18f ? 2 : 3;
    SDL_Texture *t = afar[snow].t[l];
    if (!t || !w || k <= 0 || a < 0.02f || x1 < 0 || x0 > VWw || y1 < 0 || y0 > VWh) return;
    float u0 = afar[snow].at[i].x / (float)AFSIZE, u1 = u0 + w / AFSIZE, v0 = afar[snow].at[i].y / (float)AFSIZE, v1 = v0 + H / AFSIZE;
    SDL_Color c = lit(lc, 1, a);
    SDL_Vertex p[4] = {{{x0, y0}, c, {u0, v0}}, {{x1, y0}, c, {u1, v0}}, {{x1, y1}, c, {u1, v1}}, {{x0, y1}, c, {u0, v1}}};
    if (gvt != t) { gsend(); gvt = t; }
    if (ngvb + 6 > LEN(gvb)) gsend();
    for (int j = 0; j < 6; j++) gvb[ngvb++] = p[N[j]];
    land_quads++;
}
static void draw_thing(int kind, int v, float x, float y, float base, u32 lc, float a, float dp) {
    int no = afar_no(kind);
    float all = sight(kind), sx, sy;
    if (dp > 540) cam_see(x, y, base, &sx, &sy, &dp);      /* (what goes out in rows has the depth of its row) */
    a *= clampf((all - dp) / (all > 1000 ? 400 : 160), 0, 1);
    if (no < 0) draw_solid(kind, v, x, y, base, lc, a); else draw_afar(no, v, x, y, base, lc, a);
}
#else
static void afar_make(int snow) { (void)snow; }
static int afar_no(int kind) { (void)kind; return -1; }
static u32 afar_mean(int no, int v) { (void)no; (void)v; return PX(110, 100, 80); }
static void draw_thing(int kind, int v, float x, float y, float base, u32 lc, float a, float dp) { (void)kind; (void)v; (void)x; (void)y; (void)base; (void)lc; (void)a; (void)dp; }
#endif
#endif
