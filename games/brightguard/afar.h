/* Trees, bushes, stones and lamps a long way off: a small picture of each,
 * taken once from the solid thing itself. One face instead of a hundred, so
 * they can be seen as far as the land goes and nothing springs up on the way.
 * Close by the solid ones take over, one fading into the other. */
#ifndef VW_AFAR_H
#define VW_AFAR_H
#include "solid.h"

#define SOLID_FAR (560 * reach)                         /* from here on the pictures do */
static float sight(int kind) {                          /* how far off this can be seen */
    if (indoors(my_zone)) return LAND_FAR;
    switch (kind) {
    case PR_REED: case PR_FLOWER: case PR_HEATHER: case PR_DRIFT: case PR_BONES: case PR_CRATE: case PR_FENCE: case PR_TORCH: return LAND_FAR;
    default: return LAND_ALL;
    }
}
#if SDL_VERSION_ATLEAST(2, 0, 18)
enum { AFW = 160, AFH = 240, AFCOLS = 8, AFROWS = 3, AFFOOT = 14 };          /* a cell, and how far its lower edge is below the foot */
static const u8 AFAR[6] = {PR_TREE, PR_PINE, PR_WILLOW, PR_BUSH, PR_STONE, PR_LAMP};
static const float AFAR_PX[6] = {0.86f, 0.86f, 0.86f, 2.5f, 3.2f, 2.8f};     /* pixels to a unit of the map */
typedef struct { u8 x0, y0, x1, y1; } Trim;
static Trim afar_trim[2][24];                           /* how much of its cell each one fills */
static SDL_Texture *afar_tex[2][3];                     /* snow or none; whole, half and quarter size */
static int afar_no(int kind) { for (int i = 0; i < LEN(AFAR); i++) if (AFAR[i] == kind) return i; return -1; }

static void afar_make(int snow) {
    static u8 tried[2];
    if (tried[snow]) return;
    tried[snow] = 1;
    int w = AFW * AFCOLS, h = AFH * AFROWS;
    u32 *b = malloc(sizeof(u32) * (size_t)(w * h)), *half = malloc(sizeof(u32) * (size_t)(w * h / 4));
    SDL_Texture *t = b && half ? SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h) : NULL, *was = SDL_GetRenderTarget(eg.ren);
    if (t && !SDL_SetRenderTarget(eg.ren, t)) {
        Cam keep = bc;
        float kx, ky;
        SDL_RenderGetScale(eg.ren, &kx, &ky);
        if (kx != 1 || ky != 1) SDL_RenderSetScale(eg.ren, 1, 1);
        SDL_SetRenderDrawColor(eg.ren, 0, 0, 0, 0); SDL_RenderClear(eg.ren);
        for (int i = 0; i < LEN(AFAR) * 4; i++) {
            int k = i / 4;
            bc.on = 1; bc.x = 40 + i * 77.0f; bc.y = 90; bc.yaw = 0; bc.pitch = 0.12f; bc.dist = 900; bc.f = AFAR_PX[k] * 900;
            bc.sx = i % AFCOLS * AFW + AFW / 2 - VWw / 2.0f; bc.sy = i / AFCOLS * AFH + AFH - AFFOOT;
            cam_set(); eye_set();
            draw_solid(AFAR[k], i & 3, bc.x, bc.y, 0, PX(255, 255, 255), 1);
        }
        gsend();
        int ok = !SDL_RenderReadPixels(eg.ren, NULL, SDL_PIXELFORMAT_ARGB8888, b, w * 4);
        bc = keep;
        SDL_SetRenderTarget(eg.ren, was); SDL_RenderSetScale(eg.ren, kx, ky);
        if (bc.on) eye_set();
        for (int i = 0; i < w * h; i++) { u32 a = b[i] >> 24; if (a && a < 255) b[i] = (PX((u32)clampi((int)(cr(b[i]) * 255 / a), 0, 255), (u32)clampi((int)(cg(b[i]) * 255 / a), 0, 255), (u32)clampi((int)(cb(b[i]) * 255 / a), 0, 255)) & 0xFFFFFF) | a << 24; }      /* (drawn over nothing the colours come out darkened) */
        for (int i = 0; ok && i < LEN(AFAR) * 4; i++) {
            int x0 = AFW, y0 = AFH, x1 = 0, y1 = 0;
            for (int y = 0; y < AFH; y++) for (int x = 0; x < AFW; x++) if (b[(i / AFCOLS * AFH + y) * w + i % AFCOLS * AFW + x] >> 24) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
            afar_trim[snow][i] = (Trim){(u8)clampi(x0 - 4, 4, AFW - 8), (u8)clampi(y0 - 4, 4, AFH - 8), (u8)clampi(x1 + 5, 8, AFW - 4), (u8)clampi(y1 + 5, 8, AFH - 4)};
        }
        for (int l = 0; ok && l < 3; l++) {
            bleed(b, w, h);
            SDL_Texture *p = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
            if (p) { SDL_UpdateTexture(p, NULL, b, w * 4); SDL_SetTextureBlendMode(p, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(p, SDL_ScaleModeLinear); }
            afar_tex[snow][l] = p;
            if (l < 2) { halved(b, w, h, half); w /= 2; h /= 2; memcpy(b, half, sizeof(u32) * (size_t)(w * h)); }
        }
    }
    if (t) SDL_DestroyTexture(t);
    free(b); free(half);
}
static void draw_afar(int no, int v, float x, float y, float base, u32 lc, float a) {
    static const u8 N[6] = {0, 1, 2, 0, 2, 3};
    float sx, sy, k = cam_see(x, y, base, &sx, &sy, NULL), q = k / AFAR_PX[no], h = q * bc.cp;
    int cell = no * 4 + (v & 3), l = q * FS > 0.8f ? 0 : q * FS > 0.4f ? 1 : 2, cx = cell % AFCOLS * AFW, cy = cell / AFCOLS * AFH;
    const Trim *r = &afar_trim[snowy(my_zone)][cell];
    float x0 = sx + (r->x0 - AFW / 2) * q, x1 = sx + (r->x1 - AFW / 2) * q, y0 = sy + (r->y0 - AFH + AFFOOT) * h, y1 = sy + (r->y1 - AFH + AFFOOT) * h;
    SDL_Texture *t = afar_tex[snowy(my_zone)][l];
    if (!t || k <= 0 || a < 0.02f || x1 < 0 || x0 > VWw || y1 < 0 || y0 > VWh) return;
    float u0 = (float)(cx + r->x0) / (AFW * AFCOLS), u1 = (float)(cx + r->x1) / (AFW * AFCOLS), v0 = (float)(cy + r->y0) / (AFH * AFROWS), v1 = (float)(cy + r->y1) / (AFH * AFROWS);
    SDL_Color c = lit(lc, 1, a);
    SDL_Vertex p[4] = {{{x0, y0}, c, {u0, v0}}, {{x1, y0}, c, {u1, v0}}, {{x1, y1}, c, {u1, v1}}, {{x0, y1}, c, {u0, v1}}};
    if (gvt != t) { gsend(); gvt = t; }
    if (ngvb + 6 > LEN(gvb)) gsend();
    for (int i = 0; i < 6; i++) gvb[ngvb++] = p[N[i]];
    land_quads++;
}
/* whichever suits how far off it is */
static void draw_thing(int kind, int v, float x, float y, float base, u32 lc, float a, float dp) {
    int no = afar_no(kind);
    float all = sight(kind), sx, sy;
    if (dp > 540) cam_see(x, y, base, &sx, &sy, &dp);      /* (what goes out in rows has the depth of its row) */
    a *= clampf((all - dp) / (all > 1000 ? 400 : 160), 0, 1);
    if (no < 0 || indoors(my_zone) || !afar_tex[snowy(my_zone)][0]) { draw_solid(kind, v, x, y, base, lc, a); return; }
    draw_afar(no, v, x, y, base, lc, a * clampf((dp - SOLID_FAR + 90) / 30, 0, 1));
    draw_solid(kind, v, x, y, base, lc, a * clampf((SOLID_FAR - dp) / 60, 0, 1));
}
#else
static void afar_make(int snow) { (void)snow; }
static int afar_no(int kind) { (void)kind; return -1; }
static void draw_thing(int kind, int v, float x, float y, float base, u32 lc, float a, float dp) { (void)kind; (void)v; (void)x; (void)y; (void)base; (void)lc; (void)a; (void)dp; }
#endif
#endif
