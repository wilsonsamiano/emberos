/* The fights as they look: which move everyone is in, and what flies, burns
 * and bursts around them. The host sends its events the moment it decides a
 * blow; here they wait until the blade has come down or the arrow arrived,
 * so numbers, sounds and flinches fall on the contact. */
#ifndef VW_STAGE_H
#define VW_STAGE_H
#include "client.h"
#include "lens.h"
#include "art.h"
#include "puppet.h"
#include "music.h"

static int target = -1, ally = -1;
static double st_now;                                   /* the fights' own clock: it stops for a moment on heavy blows */
static float st_stop, shake;

/* ---------- sparks ---------- */
typedef struct { float x, y, gx, gy, vx, vy, t, life, fall; u8 r, g, b, size; } Spark;
static Spark sparks[420];
static int spark_at;
static void spark(float x, float y, float vx, float vy, float life, u32 c, int size) { sparks[spark_at++ % LEN(sparks)] = (Spark){x, y, on_set ? on_x : x, on_set ? on_y : y, vx, vy, 0, life, 40, (u8)cr(c), (u8)cg(c), (u8)cb(c), (u8)size}; }
static void burst(float x, float y, int n, float sp, float life, u32 c, u32 c2, int size) { for (int i = 0; i < n; i++) { float a = eg_rand() * 6.283f, v = sp * (0.3f + eg_rand()); spark(x, y, cosf(a) * v, sinf(a) * v * 0.8f - 12, life * (0.6f + eg_rand() * 0.6f), i & 1 ? c : c2, size); } }
/* a spray one way, as from a blow */
static void spray(float x, float y, float dir, int n, float sp, float life, u32 c, u32 c2) { for (int i = 0; i < n; i++) { float a = dir + (eg_rand() - 0.5f) * 1.5f, v = sp * (0.35f + eg_rand()); spark(x, y, cosf(a) * v, sinf(a) * v * 0.7f - 24, life * (0.5f + eg_rand() * 0.7f), i & 1 ? c : c2, 1 + (i % 3 == 0)); sparks[(spark_at - 1) % LEN(sparks)].fall = 190; } }

/* ---------- shapes of light ---------- */
#if SDL_VERSION_ATLEAST(2, 0, 18)
static SDL_Vertex vb[3 * 900];
static int nvb;
static void vmode(SDL_BlendMode m) { SDL_SetRenderDrawBlendMode(eg.ren, m); }
static void vsend(void) { if (nvb) SDL_RenderGeometry(eg.ren, NULL, vb, nvb, NULL, 0); nvb = 0; }
static void vtri(float x0, float y0, u32 a, float x1, float y1, u32 b, float x2, float y2, u32 c) {   /* colours are 0xAARRGGBB */
    if (nvb + 3 > LEN(vb)) vsend();
    float X[3] = {x0, x1, x2}, Y[3] = {y0, y1, y2}; u32 C[3] = {a, b, c};
    for (int i = 0; i < 3; i++) vb[nvb++] = (SDL_Vertex){{lx(X[i]), ly(Y[i])}, {(u8)cr(C[i]), (u8)cg(C[i]), (u8)cb(C[i]), (u8)(C[i] >> 24)}, {0.5f, 0.5f}};
}
#else
#define vmode(m) ((void)0)
#define vsend() ((void)0)
#define vtri(a, b, c, d, e, f, g, h, i) ((void)(a), (void)(b), (void)(c), (void)(d), (void)(e), (void)(f), (void)(g), (void)(h), (void)(i))
#endif
static u32 al(u32 c, float a) { return (c & 0xFFFFFFu) | (u32)(clampf(a, 0, 1) * 255) << 24; }
static void vquad(float x0, float y0, u32 a, float x1, float y1, u32 b, float x2, float y2, u32 c, float x3, float y3, u32 d) { vtri(x0, y0, a, x1, y1, b, x2, y2, c); vtri(x0, y0, a, x2, y2, c, x3, y3, d); }
/* a streak that is widest near its head */
static void vstreak(float x0, float y0, float x1, float y1, float w, u32 c, float a) {
    float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy);
    if (l < 0.01f) return;
    float nx = -dy / l * w, ny = dx / l * w, mx = x0 + dx * 0.72f, my = y0 + dy * 0.72f;
    vtri(x0, y0, al(c, 0), mx + nx, my + ny, al(c, a), mx - nx, my - ny, al(c, a)); vtri(mx + nx, my + ny, al(c, a), x1, y1, al(c, a), mx - nx, my - ny, al(c, a));
}
/* a crescent, swept from u0 to u1 of its way */
static void vcrescent(float x, float y, float r, float thick, float dir, float span, float u0, float u1, float flat, u32 edge, u32 core, float a) {
    enum { N = 16 };
    float px[4], qx[4];
    for (int i = 0; i <= N; i++) {
        float u = (float)i / N, g = dir - span / 2 + span * (u0 + (u1 - u0) * u), th = thick * sinf(3.14159f * powf(u, 1.6f)), ca = cosf(g), sa = sinf(g) * flat, k = a * (0.15f + 0.85f * u);
        float q[4] = {r, r - th * 0.28f, r - th * 0.62f, r - th};
        for (int j = 0; j < 4; j++) {
            float X = x + ca * q[j], Y = y + sa * q[j];
            if (i) { u32 c0 = j < 2 ? core : edge, c1 = j < 1 ? edge : j < 2 ? core : edge; (void)c0; if (j) { float k0 = j == 3 ? k * 0.0f : k, k1 = j == 1 ? k * 0.7f : k; vquad(px[j - 1], qx[j - 1], al(j == 1 ? edge : core, k1), x + ca * q[j - 1], y + sa * q[j - 1], al(j == 1 ? edge : core, k1), X, Y, al(c1, k0), px[j], qx[j], al(c1, k0)); } }
            if (j) { px[j - 1] = x + ca * q[j - 1]; qx[j - 1] = y + sa * q[j - 1]; }
            if (j == 3) { px[3] = X; qx[3] = Y; }
        }
    }
}
static void vring(float x, float y, float r, float w, float flat, u32 c, float a) {
    if (flat < 0.8f) flat *= ln.flat;                   /* lying on the ground: the camera sees it from lower down */
    enum { N = 28 };
    for (int i = 0; i < N; i++) {
        float g = 6.28319f * i / N, h = 6.28319f * (i + 1) / N, r0 = r - w, r2 = r + w * 0.5f;
        if (r0 < 0) r0 = 0;
        vquad(x + cosf(g) * r0, y + sinf(g) * r0 * flat, al(c, 0), x + cosf(h) * r0, y + sinf(h) * r0 * flat, al(c, 0), x + cosf(h) * r, y + sinf(h) * r * flat, al(c, a), x + cosf(g) * r, y + sinf(g) * r * flat, al(c, a));
        vquad(x + cosf(g) * r, y + sinf(g) * r * flat, al(c, a), x + cosf(h) * r, y + sinf(h) * r * flat, al(c, a), x + cosf(h) * r2, y + sinf(h) * r2 * flat, al(c, 0), x + cosf(g) * r2, y + sinf(g) * r2 * flat, al(c, 0));
    }
}
/* a star of n points */
static void vstar(float x, float y, float r, float in, int n, float turn, u32 core, u32 tip, float a, float at) {
    for (int i = 0; i < n; i++) {
        float g = turn + 6.28319f * i / n, h = 3.14159f / n, R = r * (i & 1 ? 0.62f : 1);
        vtri(x, y, al(core, a), x + cosf(g - h) * in, y + sinf(g - h) * in, al(core, a), x + cosf(g) * R, y + sinf(g) * R, al(tip, at)); vtri(x, y, al(core, a), x + cosf(g + h) * in, y + sinf(g + h) * in, al(core, a), x + cosf(g) * R, y + sinf(g) * R, al(tip, at));
    }
}
static void vdisc(float x, float y, float r, float flat, u32 c, float a) { if (flat < 0.7f) flat *= ln.flat; for (int i = 0; i < 18; i++) { float g = 0.34907f * i, h = g + 0.34907f; vtri(x, y, al(c, a), x + cosf(g) * r, y + sinf(g) * r * flat, al(c, 0), x + cosf(h) * r, y + sinf(h) * r * flat, al(c, 0)); } }

/* ---------- effects ---------- */
enum { F_SLASH, F_STAR, F_RING, F_BEAM, F_FLAMES, F_ICE, F_BOLT, F_CRACK, F_RAIN, F_LINK, F_CLAW, F_STAB, F_PUFF, F_FLASH, F_TOLL, F_SINK, F_SPIRIT };
typedef struct { int kind; float x, y, gx, gy, life, dir, size; double at; u32 c; u32 seed; } Fx;
static Fx fxs[48];
static int fx_at;
static Fx *fx(int kind, float x, float y, float life, float dir, float size, u32 c, float wait) { Fx *f = &fxs[fx_at++ % LEN(fxs)]; *f = (Fx){kind, x, y, on_set ? on_x : x, on_set ? on_y : y, life, dir, size, st_now + wait, c, (u32)(eg_rand() * 1e9f)}; return f; }
static float rnd1(u32 s, int i) { return (float)(whash(s, (u32)i, 91) & 0xFFFF) / 65536.0f; }
static int fx_low(int k) { return k == F_CRACK || k == F_SINK; }     /* those lie on the ground, under everyone */
static void draw_spirit(const Fx *f, float t);
static void draw_fx(int low) {
    vmode(low ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_ADD);
    for (int n = 0; n < LEN(fxs); n++) {
        Fx *f = &fxs[n];
        if (f->life <= 0 || fx_low(f->kind) != low) continue;
        float t = (float)(st_now - f->at) / f->life, x = f->x, y = f->y, s = f->size, o = 1 - t, W = f->life * t;
        u32 white = PX(255, 255, 255), c = f->c;
        if (t < 0) continue;
        if (t >= 1) { f->life = 0; continue; }
        lens_at(f->gx, f->gy); stand(f->gx, f->gy);
        switch (f->kind) {
        case F_SPIRIT: draw_spirit(f, t); break;
        case F_SLASH: { float u1 = clampf(0.55f + t * 2.6f, 0.05f, 1), u0 = clampf(t * 1.7f - 0.6f, 0, 0.98f); vcrescent(x - cosf(f->dir) * s * 0.55f, y - sinf(f->dir) * s * 0.4f, s, s * 0.52f, f->dir, f->seed & 1 ? 2.7f : -2.7f, u0, u1, 0.72f, c, white, clampf(o * 2.4f, 0, 1)); break; }
        case F_STAR: { float g = sqrtf(t); vstar(x, y, s * (0.55f + 0.7f * g), s * 0.15f * o, 8, f->dir, white, c, clampf(o * 1.6f, 0, 1), 0.15f * o); vdisc(x, y, s * 0.7f, 1, c, 0.28f * o); break; }
        case F_RING: { float g = 1 - o * o; vring(x, y, s * g, s * 0.30f * (0.3f + o), 0.45f, c, o); break; }
        case F_TOLL: for (int i = 0; i < 3; i++) { float u = t * 1.4f - i * 0.18f; if (u > 0 && u < 1) vring(x, y, s * sqrtf(u), 9 * (1 - u) + 2, 0.55f, i ? c : white, 1 - u); } vdisc(x, y - 6, 60, 0.6f, c, 0.7f * o * o); break;
        case F_BEAM: {
            float w = s * (0.35f + 0.65f * sinf(3.14159f * powf(t, 0.6f))), a = sinf(3.14159f * powf(t, 0.7f)), h = 96;
            vquad(x - w, y - h, al(c, 0), x, y - h, al(c, 0), x, y, al(white, 0.45f * a), x - w, y, al(c, 0)); vquad(x + w, y - h, al(c, 0), x, y - h, al(c, 0), x, y, al(white, 0.45f * a), x + w, y, al(c, 0));
            vquad(x - w * 0.6f, y - h, al(c, 0), x + w * 0.6f, y - h, al(c, 0), x + w * 0.6f, y, al(c, 0.5f * a), x - w * 0.6f, y, al(c, 0.5f * a));
            for (int i = 0; i < 2; i++) { float u = fmodf(t * 1.6f + i * 0.5f, 1); vring(x, y - u * 40, w * 1.15f, 3, 0.4f, c, a * (1 - u)); }
            vring(x, y, w * 1.3f, 5, 0.42f, c, a); break; }
        case F_FLAMES: {
            vsend(); vmode(SDL_BLENDMODE_BLEND);
            float a = clampf(o * 1.6f, 0, 1), up = sinf(3.14159f * clampf(t * 1.25f, 0, 1));
            for (int i = 0; i < 9; i++) {
                float q = (rnd1(f->seed, i) - 0.5f) * 1.7f, ph = W * 13 + i * 2.1f, bx = x + q * s, w = s * (0.34f + 0.2f * rnd1(f->seed, i + 20)), h = s * (2.7f - fabsf(q) * 1.5f) * up * (0.75f + 0.3f * sinf(ph)), by = y + (i % 3) * 2, sw = sinf(ph * 0.7f) * s * 0.24f;
                vtri(bx - w, by, al(PX(255, 70, 20), 0.7f * a), bx + w, by, al(PX(255, 70, 20), 0.7f * a), bx + sw, by - h, al(PX(255, 40, 0), 0)); vtri(bx - w * 0.55f, by, al(PX(255, 190, 60), a), bx + w * 0.55f, by, al(PX(255, 190, 60), a), bx + sw * 0.7f, by - h * 0.7f, al(PX(255, 120, 20), 0)); vtri(bx - w * 0.25f, by, al(white, a), bx + w * 0.25f, by, al(white, a), bx + sw * 0.4f, by - h * 0.42f, al(PX(255, 220, 120), 0));
            }
            vsend(); vmode(SDL_BLENDMODE_ADD);
            vdisc(x, y - s * 0.6f, s * 2.2f, 0.9f, PX(255, 90, 20), 0.35f * a);
            if (eg_rand() < 0.7f) spark(x + (eg_rand() - 0.5f) * s * 1.6f, y - eg_rand() * s, (eg_rand() - 0.5f) * 20, -60 - eg_rand() * 50, 0.6f, eg_rand() < 0.5f ? PX(255, 190, 70) : PX(255, 110, 40), 1 + (eg_rand() < 0.3f));
            break; }
        case F_ICE: {
            vsend(); vmode(SDL_BLENDMODE_BLEND);
            float up = clampf(t * 7, 0, 1), a = clampf((1 - t) * 3.4f, 0, 1);
            for (int i = 0; i < 7; i++) {
                float q = (i - 3) / 3.0f, lean = q * 0.55f, h = s * (2.3f - fabsf(q) * 1.15f + 0.5f * rnd1(f->seed, i)) * up, w = s * 0.27f, bx = x + q * s * 0.95f, by = y + (1 - fabsf(q)) * 5, tx = bx + lean * h, ty = by - h, mx = bx + lean * h * 0.62f, my = by - h * 0.68f;
                vquad(bx - w * 0.6f, by, al(PX(90, 170, 255), 0.75f * a), mx - w, my, al(PX(150, 220, 255), 0.85f * a), tx, ty, al(white, a), mx, by, al(PX(120, 200, 255), 0.7f * a)); vquad(bx + w * 0.6f, by, al(PX(50, 110, 230), 0.7f * a), mx + w, my, al(PX(80, 150, 250), 0.7f * a), tx, ty, al(white, a), mx, by, al(PX(120, 200, 255), 0.7f * a));
                vstreak(bx, by, tx, ty, 0.8f, white, a);
            }
            vsend(); vmode(SDL_BLENDMODE_ADD);
            vdisc(x, y, s * 1.9f, 0.5f, PX(80, 150, 255), 0.4f * a);
            break; }
        case F_BOLT: {
            int beat = (int)(t * 7);
            float a = beat == 1 || beat == 3 ? 0.35f : clampf(o * 1.5f, 0, 1), X = x + (rnd1(f->seed, beat) - 0.5f) * 30, Y = y - 190;
            for (int i = 0; i < 9; i++) {
                float nx = i == 8 ? x : X + (x - X) * 0.3f + (rnd1(f->seed + (u32)beat, i) - 0.5f) * 26, ny = y - 190 + (i + 1) * 190 / 9.0f, w = 2.6f;
                vquad(X - w * 2.4f, Y, al(c, 0), X, Y, al(c, 0.8f * a), nx, ny, al(c, 0.8f * a), nx - w * 2.4f, ny, al(c, 0)); vquad(X + w * 2.4f, Y, al(c, 0), X, Y, al(c, 0.8f * a), nx, ny, al(c, 0.8f * a), nx + w * 2.4f, ny, al(c, 0)); vquad(X - w * 0.5f, Y, al(white, a), X + w * 0.5f, Y, al(white, a), nx + w * 0.5f, ny, al(white, a), nx - w * 0.5f, ny, al(white, a));
                if (i > 1 && i % 3 == 0) vstreak(nx + (rnd1(f->seed, i + 40) - 0.5f) * 70, ny + 34, nx, ny, 1.6f, c, a);
                X = nx; Y = ny;
            }
            vstar(x, y, s * 1.5f * o + 8, s * 0.3f, 10, beat * 1.3f, white, c, a, 0); vdisc(x, y, s * 2.6f, 0.6f, c, 0.7f * a);
            break; }
        case F_CRACK: {
            float a = clampf(o * 2, 0, 1), g = clampf(t * 9, 0, 1);
            for (int i = 0; i < 9; i++) {
                float an = i * 0.698f + rnd1(f->seed, i) * 0.5f, l = s * (0.6f + 0.6f * rnd1(f->seed, i + 9)) * g, bx = x, by = y, w = 2.1f;
                for (int j = 1; j <= 3; j++) { float an2 = an + (rnd1(f->seed, i * 3 + j) - 0.5f) * 0.9f, nx = bx + cosf(an2) * l / 3, ny = by + sinf(an2) * l / 3 * 0.5f, w2 = 2.1f * (1 - j / 3.0f); vquad(bx - w, by, al(PX(30, 18, 36), 0.85f * a), bx + w, by, al(PX(30, 18, 36), 0.85f * a), nx + w2, ny, al(PX(30, 18, 36), 0.7f * a), nx - w2, ny, al(PX(30, 18, 36), 0.7f * a)); bx = nx; by = ny; w = w2; }
            }
            break; }
        case F_RAIN:                                    /* arrows out of the sky */
            for (int i = 0; i < 11; i++) { float u = t * 2.3f - i * 0.11f, X = x + (rnd1(f->seed, i) - 0.5f) * s * 2, Y = y + (rnd1(f->seed, i + 30) - 0.5f) * s * 0.9f; if (u <= 0) continue; if (u < 0.42f) { float h = (0.42f - u) * 460; vstreak(X - h * 0.16f - 6, Y - h - 38, X - h * 0.16f, Y - h, 1.7f, c, 0.9f); vstreak(X - h * 0.16f - 3, Y - h - 18, X - h * 0.16f, Y - h, 0.8f, white, 1); } else { float v = clampf((u - 0.42f) * 2.6f, 0, 1); if (v < 1) { vstar(X, Y, 13 * v + 5, 2.4f, 6, (float)i, white, c, 1 - v, 0); vring(X, Y, 15 * v, 3, 0.45f, c, 1 - v); } } }
            break;
        case F_LINK: {
            float g = 1 - o * o * o;
            vstar(x, y, s * (0.5f + 1.1f * g), s * 0.12f, 12, t * 1.6f, white, c, o, 0); vring(x, y, s * 1.2f * g, 8 * o + 2, 1, c, o); vring(x, y, s * 0.8f * g, 5 * o + 1, 1, white, o); vdisc(x, y, s * 1.5f, 1, c, 0.4f * o);
            for (int i = 0; i < 10; i++) { float an = i * 0.628f - t * 2.2f, r = s * (1.7f - 1.5f * g); vstreak(x + cosf(an) * r * 1.5f, y + sinf(an) * r * 1.5f, x + cosf(an) * r, y + sinf(an) * r, 1.8f, c, o); }
            break; }
        case F_CLAW: for (int i = -1; i <= 1; i++) { float u1 = clampf(t * 3 - 0.1f * i, 0.04f, 1), u0 = clampf(t * 2 - 0.8f, 0, 0.95f); float ox = -sinf(0.9f) * i * s * 0.30f, oy = cosf(0.9f) * i * s * 0.30f, m = f->seed & 1 ? 1 : -1; float X0 = x + (ox - cosf(0.9f) * s * 0.8f) * m, Y0 = y + oy - sinf(0.9f) * s * 0.8f, X1 = x + (ox + cosf(0.9f) * s * 0.8f) * m, Y1 = y + oy + sinf(0.9f) * s * 0.8f; float ax = X0 + (X1 - X0) * u0, ay = Y0 + (Y1 - Y0) * u0, bx = X0 + (X1 - X0) * u1, by = Y0 + (Y1 - Y0) * u1; vstreak(ax, ay, bx, by, 3.2f, c, o); vstreak(ax, ay, bx, by, 1.3f, white, o); } break;
        case F_STAB: { float l = s * (0.8f + t), dx = cosf(f->dir), dy = sinf(f->dir) * 0.8f; vstreak(x - dx * l * 1.6f, y - dy * l * 1.6f, x + dx * l * 1.1f, y + dy * l * 1.1f, 5.0f * o, c, o); vstreak(x - dx * l, y - dy * l, x + dx * l * 1.2f, y + dy * l * 1.2f, 2.2f * o, white, o); vstar(x, y, s * 0.8f, 2.6f, 4, f->dir + 0.785f, white, c, o, 0); break; }
        case F_PUFF: for (int i = 0; i < 9; i++) { float an = i * 0.698f + rnd1(f->seed, i), r = s * (1 - o * o); vdisc(x + cosf(an) * r, y + sinf(an) * r * 0.5f - t * 7, s * (0.36f + 0.25f * t), 0.8f, c, 0.45f * o); } break;
        case F_FLASH: vdisc(x, y, s * (0.7f + 0.5f * t), 0.9f, c, o * o); break;
        default: break;
        }
    }
    vsend(); stand_off();
}
/* the ring of signs under one who casts */
static void draw_circle(float x, float y, float t, float r, u32 c, float a) {
    vmode(SDL_BLENDMODE_BLEND);
    vring(x, y, r, 3, 0.44f, c, a); vring(x, y, r * 0.72f, 2, 0.44f, c, a * 0.8f); vdisc(x, y, r * 1.1f, 0.44f, c, a * 0.35f);
    for (int k = 0; k < 2; k++) for (int i = 0; i < 3; i++) { float g = t * 0.9f + k * 1.0472f + i * 2.0944f, h = g + 2.0944f, q = r * 0.98f, dx = cosf(h) - cosf(g), dy = (sinf(h) - sinf(g)) * 0.44f, l = hypotf(dx, dy), nx = -dy / l * 0.6f, ny = dx / l * 0.6f; vquad(x + cosf(g) * q + nx, y + sinf(g) * q * 0.44f + ny, al(c, a), x + cosf(h) * q + nx, y + sinf(h) * q * 0.44f + ny, al(c, a), x + cosf(h) * q - nx, y + sinf(h) * q * 0.44f - ny, al(c, a), x + cosf(g) * q - nx, y + sinf(g) * q * 0.44f - ny, al(c, a)); }
    for (int i = 0; i < 8; i++) { float g = i * 0.785f - t * 1.3f, X = x + cosf(g) * r * 0.86f, Y = y + sinf(g) * r * 0.86f * 0.44f, h = 5 + 3 * sinf(t * 5 + i * 2); vquad(X - 0.8f, Y, al(c, a), X + 0.8f, Y, al(c, a), X + 0.8f, Y - h, al(c, 0), X - 0.8f, Y - h, al(c, 0)); }
    vsend();
}

/* ---------- what flies ---------- */
typedef struct { int on, kind; float x, y, tx, ty, gx, gy, hx, hy, dur; double at; u32 c; } Shot;   /* kind 0 arrow, 1 fire, 2 frost, 3 light */
static Shot shots[16];
static int shot_at;
static void draw_shots(void) {
    vmode(SDL_BLENDMODE_ADD);
    for (int i = 0; i < LEN(shots); i++) if (shots[i].on) {
        Shot *h = &shots[i];
        float t = (float)(st_now - h->at) / h->dur;
        if (t < 0) continue;
        if (t >= 1) { h->on = 0; continue; }
        float arc = h->kind ? 12 : 5, x = h->x + (h->tx - h->x) * t, y = h->y + (h->ty - h->y) * t - sinf(t * 3.14159f) * arc, b = fmaxf(0, t - 0.03f), px = h->x + (h->tx - h->x) * b, py = h->y + (h->ty - h->y) * b - sinf(b * 3.14159f) * arc, dx = x - px, dy = y - py, l = hypotf(dx, dy);
        lens_at(h->gx + (h->hx - h->gx) * t, h->gy + (h->hy - h->gy) * t);
        stand(h->gx + (h->hx - h->gx) * t, h->gy + (h->hy - h->gy) * t);
        if (bc.on) {                                    /* its way as the camera sees it */
            float ax, ay, bx, by;
            cam_see(h->gx, h->gy, h->gy - h->y, &ax, &ay, NULL); cam_see(h->hx, h->hy, h->hy - h->ty, &bx, &by, NULL);
            dx = bx - ax; dy = by - ay - cosf(t * 3.14159f) * arc * 3; l = hypotf(dx, dy) + 0.01f;
        }
        if (l < 0.01f) { dx = h->tx - h->x; dy = h->ty - h->y; l = hypotf(dx, dy) + 0.01f; }
        dx /= l; dy /= l;
        if (h->kind == 0) {
            vstreak(x - dx * 46, y - dy * 46, x, y, 2.6f, h->c, 0.7f);
            vsend(); vmode(SDL_BLENDMODE_BLEND);
            vquad(x - dx * 17 - dy * 0.7f, y - dy * 17 + dx * 0.7f, 0xFF6C4A34, x - dx * 3 - dy * 0.7f, y - dy * 3 + dx * 0.7f, 0xFFB88858, x - dx * 3 + dy * 0.7f, y - dy * 3 - dx * 0.7f, 0xFFB88858, x - dx * 17 + dy * 0.7f, y - dy * 17 - dx * 0.7f, 0xFF6C4A34);
            vtri(x + dx * 2, y + dy * 2, 0xFFFFFFFF, x - dx * 4 - dy * 2, y - dy * 4 + dx * 2, 0xFFB0BCD0, x - dx * 4 + dy * 2, y - dy * 4 - dx * 2, 0xFFB0BCD0); vtri(x - dx * 13, y - dy * 13, 0xFFFFF4E0, x - dx * 19 - dy * 2.4f, y - dy * 19 + dx * 2.4f, 0xFFE05C48, x - dx * 19 + dy * 2.4f, y - dy * 19 - dx * 2.4f, 0xFFE05C48);
            vsend(); vmode(SDL_BLENDMODE_ADD);
        } else {
            float r = 7 + sinf(t * 40) * 1.2f;
            vstreak(x - dx * 40, y - dy * 40, x + dx * 3, y + dy * 3, r * 0.8f, h->c, 0.8f); vstreak(x - dx * 22, y - dy * 22, x + dx * 3, y + dy * 3, r * 0.4f, PX(255, 255, 255), 0.9f); vdisc(x, y, r * 2.6f, 1, h->c, 0.8f); vstar(x, y, r * 1.5f, r * 0.55f, 6, t * 14, PX(255, 255, 255), h->c, 1, 0.1f);
            spark(x + (eg_rand() - 0.5f) * 6, y + (eg_rand() - 0.5f) * 6, -dx * 20, -dy * 20 - 6, 0.4f, eg_rand() < 0.4f ? PX(255, 255, 255) : h->c, 1 + (eg_rand() < 0.3f));
        }
        vsend();
    }
    vsend(); stand_off();
}

/* ---------- everyone's moves ---------- */
typedef struct {
    int type, look, an, alt, side, vs, seen, was;                 /* an: the move under way, or -1 */
    float t, px, py, fade;
    double land, fx_time, cast_time, dead_at, hold;   /* when its last blow lands; when it was told of an action */
    float phase;
    u32 last, warm;
    int act;
    float hx, hy, hop;                                  /* in a fight seen from behind: how far it has leapt from where it stands */
    float high;                                         /* how far above the ground it runs */
    int flank;                                          /* which side of its foe it stands on, -1 left, 1 right */
} Puppet;
static Puppet P[MAXENT];
static View *mine(void);
enum { HIGH_ABOVE = 58, HIGH_BEHIND = 350 };        /* how high one flies: seen from behind, over the tallest pine on the highest cliff, and over the beacon */
/* on the gallery of a tower: how high it is drawn there. From above one sees a tower from the front, and its gallery as a flat round */
static float perch_high(const View *v, float x, float y) { float cx, cy; if (bc.on) return PERCH_HIGH; return perch_mid(v->zone, x, y, &cx, &cy) < 0 ? 238 : 238 + (y - cy) * 0.72f; }
static int landing;                                     /* our own is on its way down */
static float hero_d;                                    /* how far we are from the camera */
/* the lens on one of the living, up in the air or not; returns how much further up it has to be drawn from above */
static float lens_on(int i, float x, float y) { if (bc.on && P[i].high > 0) { lens_up(x, y, P[i].high); return 0; } lens_at(x, y); return P[i].high; }
static u32 view_who(const View *v) { return v->type == E_MOB ? WHO_MOB((u32)v->kind) : who_look(v->skin, v->hair, v->style, v->kind) | (u32)v->ride << 13; }
static int side_to(float dx, float dy) { return (int)lroundf(atan2f(dx, dy * 1.15f) / 0.785398f) & 7; }
static float side_dir(int side) { float a = side * 0.785398f; return atan2f(cosf(a), sinf(a)); }
static void start_move(int i, int an) { P[i].an = an; P[i].t = 0; }
static float move_hit(int i, int an) { return who_move(view_who(&V[i]), an)->hit; }
static void leap(int i, int foe);
/* where it looks in a fight */
static int foe_of(int i) {
    const View *v = &V[i];
    if (i == my_ent && v->flags & EF_ENGAGED && target >= 0 && V[target].type == E_MOB) return target;
    if (v->target < MAXENT && V[v->target].type && V[v->target].type != v->type && v->target != i && (v->type == E_MOB || v->flags & EF_ENGAGED)) return v->target;
    return -1;
}
/* blades stay out while someone runs about in a fight */
static u32 armed_who(int i) { return V[i].type != E_MOB && view_who(&V[i]) >> 12 == 1 && (V[i].flags & EF_ENGAGED || foe_of(i) >= 0) ? WHO_ARMED : 0; }
static void step_puppets(float dt) {
    if (st_stop > 0) { st_stop -= dt; dt = 0; }
    st_now += dt;
    for (int i = 0; i < MAXENT; i++) {
        View *v = &V[i];
        Puppet *p = &P[i];
        if (i == my_ent && v->type && p->high > 0) v->zone = (u8)my_zone;      /* (flown over a border: word of the old land may still come in) */
        if (!v->type || v->zone != my_zone) { p->type = 0; continue; }
        u32 who = view_who(v);
        if (p->type == v->type && p->type != E_MOB && p->look != (int)who && ((u32)p->look ^ who) < 1u << 16 && !(((u32)p->look ^ who) & 0x1fff)) { p->look = (int)who; p->an = -1; p->warm = 0; }      /* in and out of the saddle */
        if (p->type != v->type || p->look != (int)who) { memset(p, 0, sizeof *p); p->type = v->type; p->look = (int)who; p->an = -1; p->px = v->x; p->py = v->y; p->phase = eg_rand() * 3; p->land = p->fx_time = p->cast_time = -9; static const int s4[4] = {0, 4, 6, 2}; p->side = v->type == E_MOB ? (int)(eg_rand() * 8) & 7 : s4[v->dir & 3]; p->fade = 0; if (v->flags & EF_DEAD) { p->an = AN_FALL; p->t = 9; p->was = 1; } if (v->fly) p->high = bc.on ? HIGH_BEHIND : HIGH_ABOVE; }      /* (who is up already when we first see them stays up) */
        p->fade = fminf(1, p->fade + dt * 5);
        if (v->perch) p->high = perch_high(v, i == my_ent ? my_x : v->x, i == my_ent ? my_y : v->y);
        else if (indoors(my_zone)) p->high = 0;
        else if (v->fly || p->high > 0) {                    /* up it goes in one long bound, and comes down a little faster */
            float to = v->fly && !(i == my_ent && landing) ? bc.on ? HIGH_BEHIND : HIGH_ABOVE : 0;
            p->high += clampf((to - p->high) * (to > 0 ? 1.7f : 3.4f), -420, 260) * dt;
            if (to <= 0 && p->high < 1.5f) p->high = 0;
        }
        int mine = i == my_ent, mv = mine ? my_moving : (v->flags & EF_MOVE) != 0 || (v->type != E_MOB && hypotf(v->nx + v->ox - v->x, v->ny + v->oy - v->y) > 10), foe = foe_of(i);
        float x = v->x, y = v->y, dx = x - p->px, dy = y - p->py;
        p->phase += dt;
        if (hypotf(dx, dy) > 1.6f) { if (mv && (foe < 0 || (v->type != E_MOB && !(v->flags & EF_ENGAGED)) || p->an < 0)) p->side = side_to(dx, dy); p->px = x; p->py = y; }
        int busy = p->an >= AN_HIT1 && p->an <= AN_ART3;
        if (foe >= 0 && !mv && !busy) p->side = side_to(V[foe].x - x, (V[foe].y - y) * 0.45f);
        else if (!mv && foe < 0 && p->an < 0 && mine) { static const int s4[4] = {0, 4, 6, 2}; static int d0 = -1; if (d0 != my_dir) { d0 = my_dir; if (!follow) p->side = s4[my_dir & 3]; } }
        if (v->flags & EF_FISH && !mv) { static const int s4[4] = {0, 4, 6, 2}; p->side = s4[v->dir & 3]; }
        if (v->flags & EF_CAST) p->cast_time = st_now;
        v->ox = v->oy = 0;
        if (SCENE) leap(i, foe);
        else if (v->type == E_MOB && foe >= 0) {        /* room between it and the one it fights */
            const View *f = &V[foe];
            float ax = v->nx - (foe == my_ent ? my_x : f->nx), ay = v->ny - (foe == my_ent ? my_y : f->ny), want = MOBS[v->kind].radius + (is_boss(v->kind) ? 32.0f : 17.0f), k = clampf((want + 30 - hypotf(ax, ay)) / 24, 0, 1);
            if (!p->flank || ax * p->flank < -8) p->flank = ax < -2 || (ax < 2 && i & 1) ? -1 : 1;
            if (ax * p->flank < want) v->ox = (want * p->flank - ax) * k;               /* side by side is how a fight reads best */
        }
        /* the fallen fall when the blow that felled them lands */
        int dead = (v->flags & EF_DEAD) != 0;
        if (dead && !p->was) { if (st_now >= p->hold) { p->was = 1; start_move(i, AN_FALL); p->dead_at = st_now; } }
        if (!dead && p->was) { p->was = 0; p->an = -1; if (v->type != E_MOB) start_move(i, AN_CHEER); }
        if (p->an >= 0) {
            const Move *m = who_move(who, p->an);
            p->t += dt;
            if (p->an == AN_FALL) p->t = fminf(p->t, m->len);
            else if (p->t >= m->len || (mv && mine && p->t > m->hit + 0.08f && p->an != AN_HURT) || (p->an == AN_HURT && mv)) p->an = -1;
        }
        p->vs = p->side;
        if (bc.on) {                                    /* the side the camera sees */
            float ax = sinf(p->side * 0.785398f), ay = cosf(p->side * 0.785398f), vx, vy;
            if (foe >= 0 && !mv && p->an != AN_DODGE) { ax = V[foe].x - x; ay = V[foe].y - y; }
            cam_turn(ax, ay, &vx, &vy);
            float a = atan2f(vx, vy) / 0.785398f, off = a - (float)p->seen;
            off -= 8 * roundf(off / 8);
            if (fabsf(off) > 0.68f) p->seen = (int)lroundf(a) & 7;      /* not back and forth at every sway */
            p->vs = p->seen;
            if (v->type != E_MOB && foe >= 0 && !mv) p->vs = p->vs == 3 ? 2 : p->vs == 5 ? 6 : p->vs;     /* the party shows its faces */
        } else p->seen = p->side;
        /* paint ahead what this one is likely to do next */
        int fighting = foe >= 0 || v->flags & EF_ENGAGED;
        u32 sig = 1 + (u32)p->vs + (u32)fighting * 8;
        if (p->warm != sig || (eg.frame + (unsigned)i * 7) % 240 == 0) {
            p->warm = sig;
            if (cel_nth) {
                if (fighting) {
                    static const u8 hero_an[] = {AN_FALL, AN_CHEER, AN_LOOSE, AN_CAST, AN_ART3, AN_ART2, AN_ART1, AN_DODGE, AN_HURT, AN_HIT2, AN_HIT1, AN_READY}, mob_an[] = {AN_FALL, AN_CAST, AN_ART1, AN_HURT, AN_HIT1, AN_READY};
                    const u8 *l = v->type == E_MOB ? mob_an : hero_an;
                    int n = v->type == E_MOB ? LEN(mob_an) : LEN(hero_an);
                    for (int k = 0; k < n; k++) { if (v->type != E_MOB && ((l[k] == AN_ART3 && (v->kind == J_MENDER || v->kind == J_KINDLER)) || (l[k] == AN_ART2 && (v->kind == J_MENDER || v->kind == J_KINDLER)) || ((l[k] == AN_CAST || l[k] == AN_LOOSE) && v->kind != J_MENDER && v->kind != J_KINDLER && v->kind != J_RED && v->type != E_PLAYER))) continue; cels_warm(who, l[k], p->vs); }
                }
                cels_warm(who | armed_who(i), AN_WALK, p->vs); cels_warm(who, AN_IDLE, p->vs);
            }
        }
    }
}
/* the move to show for a living one, and how far into it */
static int puppet_move(int i, float *t) {
    const View *v = &V[i];
    const Puppet *p = &P[i];
    int mv = i == my_ent ? my_moving : (v->flags & EF_MOVE) != 0;
    if (!v->perch && (v->fly || p->high > 4)) { *t = p->phase; return v->ride ? AN_FLY : AN_IDLE; }
    if (p->an >= 0) { *t = p->t; return p->an; }
    *t = p->phase;
    if (v->flags & EF_CAST) return AN_CAST;
    if (v->flags & EF_FISH && v->type == E_PLAYER) return AN_FISH;
    if (v->flags & EF_REST && v->type != E_MOB) return AN_REST;
    if (mv) return AN_WALK;
    if (v->flags & EF_ENGAGED || foe_of(i) >= 0) return AN_READY;
    return AN_IDLE;
}

/* ---------- blows, from the host's word to the contact ---------- */
typedef struct { int on, ev, src, dst, v, act; double at; int act2; } Later;
static Later later[96];
static void touch_down(const Later *q);
static int ev_more;                                     /* the last number of the event being told */
static void hold_event(double at, int ev, int src, int dst, int v, int act) {
    int b = 0;
    for (int i = 0; i < LEN(later); i++) { if (!later[i].on) { b = i; break; } if (later[i].at < later[b].at) b = i; }
    if (later[b].on) { Later q = later[b]; later[b].on = 0; touch_down(&q); }
    later[b] = (Later){1, ev, src, dst, v, act, at, ev == EV_MAKE || ev == EV_CATCH ? ev_more : 0};
}
static void run_later(void) {
    for (;;) {                                          /* in the order they fall due */
        int b = -1;
        for (int i = 0; i < LEN(later); i++) if (later[i].on && later[i].at <= st_now && (b < 0 || later[i].at < later[b].at)) b = i;
        if (b < 0) return;
        Later q = later[b];
        later[b].on = 0;
        if (q.dst < MAXENT) touch_down(&q);
    }
}
static void stage_clear(void) { memset(P, 0, sizeof P); memset(later, 0, sizeof later); memset(fxs, 0, sizeof fxs); memset(shots, 0, sizeof shots); memset(sparks, 0, sizeof sparks); }
static float chest(int i) { const View *v = &V[i]; static const float h[NMOBS] = {[M_HOPPER] = 11, [M_BEETLE] = 10, [M_BOAR] = 13, [M_WISP] = 20, [M_THORNBACK] = 19, [M_BAT] = 22, [M_BONES] = 20, [M_WARDEN] = 34, [M_RAM] = 16, [M_KITE] = 25, [M_STONE] = 20, [M_KING] = 32, [M_CRAB] = 14, [M_BELL] = 24, [M_FOX] = 14, [M_LAMPLESS] = 19, [M_CREDITOR] = 36, [M_DIGGER] = 20, [M_BAT2] = 22, [M_FOREMAN] = 26, [M_MASTER] = 34, [M_ECHO] = 14, [M_CORAL] = 20, [M_LANTERN] = 30}; return v->type == E_MOB ? h[v->kind] : 17; }
static const float TALL[NMOBS] = {[M_HOPPER] = 36, [M_BEETLE] = 32, [M_BOAR] = 36, [M_WISP] = 40, [M_THORNBACK] = 56, [M_BAT] = 42, [M_BONES] = 48, [M_WARDEN] = 88, [M_RAM] = 42, [M_KITE] = 52, [M_STONE] = 52, [M_KING] = 92, [M_CRAB] = 46, [M_BELL] = 52, [M_FOX] = 40, [M_LAMPLESS] = 52, [M_CREDITOR] = 96, [M_DIGGER] = 48, [M_BAT2] = 42, [M_FOREMAN] = 62, [M_MASTER] = 88, [M_ECHO] = 46, [M_CORAL] = 52, [M_LANTERN] = 84};
static void shoot(int kind, int src, int dst, double at, float dur, u32 c) { const View *s = &V[src], *d = &V[dst]; float a = atan2f(d->y - s->y, d->x - s->x); shots[shot_at++ % LEN(shots)] = (Shot){1, kind, s->x + cosf(a) * 13, s->y - 18 + sinf(a) * 6, d->x, d->y - chest(dst), s->x, s->y, d->x, d->y, dur, at, c}; }
static float spirit_call(int src, int dst, int act, double at);
/* src strikes at dst with a move; returns when it lands */
static double begin_blow(int src, int dst, int an, int act) {
    View *s = &V[src], *d = &V[dst];
    Puppet *p = &P[src];
    float hit = move_hit(src, an), dist = hypotf(d->x - s->x, d->y - s->y);
    if (!s->type) return st_now;
    if (src != dst && d->type) p->side = side_to(d->x - s->x, (d->y - s->y) * 0.45f);
    if (!p->was) start_move(src, an);
    double at = st_now + hit;
    if (s->type != E_MOB && src != dst && (s->kind == J_STRIDER ? an <= AN_ART2 : act == A_LONG || act == A_PIN)) { float dur = clampf(dist / 460, 0.05f, 0.35f); shoot(0, src, dst, at, dur, act == A_LONG ? PX(255, 220, 130) : act == A_PIN ? PX(140, 230, 170) : PX(220, 230, 255)); at += dur; }
    if (act >= 0 && ACTS[act].kind == K_SPELL && (ACTS[act].elem == EL_FIRE || ACTS[act].elem == EL_FROST) && ACTS[act].fx == FX_DMG) { float dur = clampf(dist / 330, 0.1f, 0.4f); shoot(ACTS[act].elem == EL_FIRE ? 1 : 2, src, dst, at, dur, ACTS[act].elem == EL_FIRE ? PX(255, 130, 50) : PX(120, 200, 255)); at += dur; }
    p->land = at = at + spirit_call(src, dst, act, at); p->act = act;
    return at;
}
/* the move that goes with an art. Another job's art is done in one's own way: a bow shot without a bow is thrown like a spell */
static int art_an(int src, int a) {
    int job = V[src].type == E_MOB ? NJOBS : V[src].kind;
    if (ACTS[a].job == J_STRIDER && job != J_STRIDER) return AN_LOOSE;
    if (job == J_MENDER || job == J_KINDLER) return AN_ART1;
    switch (a) { case A_BASH: case A_FANG: case A_THRUST: case A_TAP: case A_LONG: case A_LUNGE: return AN_ART1; case A_RALLY: case A_HEEL: case A_PIN: case A_THORNS: return AN_ART2; case A_BREAK: case A_WALTZ: case A_STAR: case A_ROSE: return AN_ART3; default: return AN_HIT1; }
}
static void on_event(int ev, int src, int dst, int v, int w) {
    ev_more = w;
    if (src >= MAXENT || dst >= MAXENT || !V[dst].type) return;
    Puppet *p = &P[src], *d = &P[dst];
    int act = -1;
    double at = st_now;
    if (V[dst].zone != my_zone || V[src].zone != my_zone) return;
    switch (ev) {
    case EV_FX:
        if (v >= NACTS) return;
        p->fx_time = st_now;
        at = begin_blow(src, dst, ACTS[v].kind == K_ART ? art_an(src, v) : ACTS[v].kind == K_SPELL ? AN_LOOSE : AN_CHEER, v);
        act = v;
        if (ACTS[v].kind == K_ART) sfx(SX_WHOOSH, 0.7f, 0, move_hit(src, art_an(src, v)) - 0.07f);
        break;
    case EV_HIT: case EV_CRIT: case EV_MISS: case EV_LINK: case EV_BURST:
        if (p->land >= st_now && st_now - p->fx_time < 0.08) { at = p->land; act = p->act; }    /* part of the action just told */
        else if (src != dst) {
            int an = AN_HIT1;
            if (V[src].type == E_MOB) an = ev == EV_CRIT && st_now - p->cast_time < 0.6 ? AN_ART1 : AN_HIT1; else if (p->alt++ & 1) an = AN_HIT2;
            at = begin_blow(src, dst, an, -1);
            p->fx_time = st_now;
            sfx(V[src].type != E_MOB && V[src].kind == J_STRIDER ? SX_BOW : SX_SWING, src == my_ent ? 0.55f : 0.25f, 0, V[src].type != E_MOB && V[src].kind == J_STRIDER ? move_hit(src, an) : move_hit(src, an) - 0.06f);
        }
        if (act == A_STAR) at += 0.30;
        if (ev == EV_LINK) at += v < 4 && v > 0 ? 0.10 : 0.22;
        if (ev == EV_MISS) { double q = at - 0.10; if (d->an < 0 && !d->was) hold_event(q, -2, src, dst, 0, 0); }
        else d->hold = at;
        break;
    case EV_HEAL: if (p->land >= st_now && st_now - p->fx_time < 0.08) at = p->land; break;
    case EV_DIE: at = d->hold > st_now && d->hold < st_now + 2 ? d->hold + 0.02 : st_now; d->hold = at; break;
    default: break;
    }
    hold_event(at, ev, src, dst, v, act);
}
#endif
