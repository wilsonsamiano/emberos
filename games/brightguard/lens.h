/* Where things on the map come out on screen. Out walking, the map is seen
 * from above and a pixel is a pixel. In a fight a camera hangs low behind
 * the party, and the map lies in perspective before it. Everything is drawn
 * through the lens: first it is set on the spot of ground something stands
 * on, then the drawing goes on in map pixels, up being up. */
#ifndef VW_LENS_H
#define VW_LENS_H
#include "data.h"
#include "eg.h"

static int VWw, VWh = 240, cam_x, cam_y;                /* the part of the map on screen */
static int upright;                                       /* the device is held upright: a narrow, high picture */
static int touch_on;                                    /* played with fingers just now */
/* what the camera looks at then sits this much lower: just above the quick skills */
static float down_by(void) { return !upright ? 0 : fmaxf((VWh - 384) * 0.65f + 20, -20); }
typedef struct { int on; float x, y, yaw, dist, pitch, f, sx, sy, c, s, cp, sp; } Cam;    /* x, y: what it looks at; sx, sy: where that is on screen, sx from the middle */
static Cam bc = {.pitch = 0.30f, .f = 250, .sy = 158};
typedef struct { float ox, oy, k, sx, sy, flat; } Lens;
static Lens ln = {0, 0, 1, 0, 0, 1};
static int follow;                                      /* the camera walks along behind you: no fight */
#define SCENE (bc.on && !follow)                        /* it shows a fight */
static float wrap_pi(float a) { return a - 6.2831853f * roundf(a / 6.2831853f); }
static float glide(float u) { u = clampf(u, 0, 1); return u * u * (3 - 2 * u); }

static void cam_set(void) { bc.c = cosf(bc.yaw); bc.s = sinf(bc.yaw); bc.cp = cosf(bc.pitch); bc.sp = sinf(bc.pitch); }
/* a spot h above the ground at x, y; returns how large things are there, 0 when it is behind us */
static float cam_see(float x, float y, float h, float *sx, float *sy, float *depth) {
    float dx = x - bc.x, dy = y - bc.y, rx = dx * bc.c + dy * bc.s, rz = -dx * bc.s + dy * bc.c, d = bc.dist - rz * bc.cp - h * bc.sp;
    if (depth) *depth = d;
    if (d < 24) { *sx = -9999; *sy = -9999; return 0; }
    float k = bc.f / d;
    *sx = VWw / 2.0f + bc.sx + rx * k; *sy = bc.sy - (h * bc.cp - rz * bc.sp) * k;
    return k;
}
/* a direction on the map, as seen from the camera (x right, y towards us), and back */
static void cam_turn(float dx, float dy, float *x, float *y) { *x = dx * bc.c + dy * bc.s; *y = -dx * bc.s + dy * bc.c; }
static void cam_unturn(float x, float y, float *dx, float *dy) { *dx = x * bc.c - y * bc.s; *dy = x * bc.s + y * bc.c; }
/* the same, for something that stands h above the ground */
static void lens_up(float x, float y, float h) { ln.ox = x; ln.oy = y; ln.flat = 0.62f; ln.k = cam_see(x, y, h, &ln.sx, &ln.sy, NULL); }
static void lens_at(float x, float y) {
    if (!bc.on) { ln = (Lens){cam_x, cam_y, 1, 0, 0, 1}; return; }
    ln.ox = x; ln.oy = y; ln.flat = 0.62f;
    ln.k = cam_see(x, y, 0, &ln.sx, &ln.sy, NULL);
}
static inline float lx(float x) { return (x - ln.ox) * ln.k + ln.sx; }
static inline float ly(float y) { return (y - ln.oy) * ln.k + ln.sy; }
static void lrect(float x, float y, float w, float h, Col c) {
    SDL_FRect r = {lx(x), ly(y), w * ln.k, h * ln.k};
    if (!bc.on) { r.x = floorf(r.x); r.y = floorf(r.y); }
    if (ln.k <= 0) return;
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(eg.ren, c.r, c.g, c.b, c.a); SDL_RenderFillRectF(eg.ren, &r);
}

/* From above a pixel is a pixel, and stays sharp. In perspective a picture falls between the pixels, by another part of one in
 * every frame: taken from the nearest, its lines come and go and everything trembles while the camera turns. */
static SDL_Texture *smooth(SDL_Texture *t) {
    SDL_ScaleMode is, want = bc.on ? SDL_ScaleModeLinear : SDL_ScaleModeNearest;
    if (t && SDL_GetTextureScaleMode(t, &is) == 0 && is != want) SDL_SetTextureScaleMode(t, want);
    return t;
}

/* the ground under what is being added now: sparks and flashes keep it, as they are given in map pixels, height and all */
static float on_x, on_y;
static int on_set;
static void stand(float x, float y) { on_x = x; on_y = y; on_set = 1; }
static void stand_off(void) { on_set = 0; }
#endif
