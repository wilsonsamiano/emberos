/* The people as they look when they talk to you: drawn like a cartoon, with
 * ink lines of a living width, flat colours, one clear shadow and a light in
 * the eyes. Everything is a handful of curves on a sheet 400 wide and 420 high,
 * with smooth edges at any size. They look to the right; the other side of the
 * screen shows them mirrored. */
#ifndef VW_TOON_H
#define VW_TOON_H
#include "hero.h"
#include "world.h"

#define SHEETW 400
#define SHEETH 420
#define TOONPTS 1600
typedef struct { float x, y; } P2;
typedef struct { P2 p[TOONPTS]; int n; } Curve;
static struct { u32 *px; float *acc; u8 *mask; int w, h, clip, x0, y0, x1, y1; float s, dx, dy, ca, sa, cx, cy; } tn;     /* x0 to y1: the part being painted */

/* ---------- curves ---------- */
static P2 sheet(float x, float y) {                     /* the head may be tilted: everything drawn meanwhile turns about the neck */
    float ox = x - tn.cx, oy = y - tn.cy;
    return (P2){(tn.cx + ox * tn.ca - oy * tn.sa + tn.dx) * tn.s, (tn.cy + ox * tn.sa + oy * tn.ca + tn.dy) * tn.s};
}
static void tilted(float a, float cx, float cy) { tn.ca = cosf(a); tn.sa = sinf(a); tn.cx = cx; tn.cy = cy; }
/* a smooth line through the points; a point given twice is a corner */
static void curved(Curve *c, const float *q, int n, int closed) {
    c->n = 0;
    for (int i = 0; i < (closed ? n : n - 1); i++) {
#define Q(j) (closed ? &q[((j) + n) % n * 2] : &q[clampi(j, 0, n - 1) * 2])
        const float *a = Q(i - 1), *b = Q(i), *d = Q(i + 1), *f = Q(i + 2);
#undef Q
        float len = hypotf(d[0] - b[0], d[1] - b[1]);
        if (len < 0.01f) continue;
        int m = clampi((int)(len * tn.s / 5) + 3, 3, 24);
        float la = hypotf(b[0] - a[0], b[1] - a[1]), lf = hypotf(f[0] - d[0], f[1] - d[1]);
        /* the tangents weigh each side by its length, so uneven points do not make bulges */
        float t0[2], t1[2];
        for (int k = 0; k < 2; k++) {
            t0[k] = la < 0.01f ? d[k] - b[k] : ((b[k] - a[k]) / la * len + (d[k] - b[k]) / len * la) * len / (la + len);
            t1[k] = lf < 0.01f ? d[k] - b[k] : ((d[k] - b[k]) / len * lf + (f[k] - d[k]) / lf * len) * len / (lf + len);
        }
        for (int j = 0; j < m && c->n < TOONPTS - 1; j++) {
            float t = (float)j / m, t2 = t * t, t3 = t2 * t, h0 = 2 * t3 - 3 * t2 + 1, h1 = t3 - 2 * t2 + t, h2 = -2 * t3 + 3 * t2, h3 = t3 - t2;
            c->p[c->n++] = sheet(h0 * b[0] + h1 * t0[0] + h2 * d[0] + h3 * t1[0], h0 * b[1] + h1 * t0[1] + h2 * d[1] + h3 * t1[1]);
        }
    }
    if (!closed) c->p[c->n++] = sheet(q[n * 2 - 2], q[n * 2 - 1]);
}
/* ---------- filling: each edge adds the area it covers to the pixels it crosses, a sum along the row does the rest ---------- */
static int mini(int a, int b) { return a < b ? a : b; }
static int maxi(int a, int b) { return a > b ? a : b; }
static int bx0, by0, bx1, by1;
static void edge(P2 a, P2 b) {
    float dir = 1;
    if (a.y == b.y) return;
    if (a.y > b.y) { P2 t = a; a = b; b = t; dir = -1; }
    float dxdy = (b.x - a.x) / (b.y - a.y), x = a.x;
    if (b.y <= tn.y0 || a.y >= tn.y1) return;
    if (a.y < tn.y0) { x += (tn.y0 - a.y) * dxdy; a.y = tn.y0; }
    int W = tn.w + 2;
    for (int y = (int)a.y; y < tn.y1 && y < (int)ceilf(b.y); y++) {
        float *row = tn.acc + y * W, dy = fminf(y + 1.0f, b.y) - fmaxf((float)y, a.y), xn = x + dxdy * dy, d = dy * dir, l = clampf(fminf(x, xn), 0, tn.w), r = clampf(fmaxf(x, xn), 0, tn.w), lf = floorf(l);
        int li = (int)lf, ri = (int)ceilf(r);
        x = xn;
        if (ri <= li + 1) { float m = 0.5f * (l + r) - lf; row[li] += d - d * m; row[li + 1] += d * m; }
        else {
            float s = 1 / (r - l), x0 = l - lf, a0 = 0.5f * s * (1 - x0) * (1 - x0), x1 = r - ri + 1, am = 0.5f * s * x1 * x1;
            row[li] += d * a0;
            if (ri == li + 2) row[li + 1] += d * (1 - a0 - am);
            else {
                row[li + 1] += d * (s * (1.5f - x0) - a0);
                for (int i = li + 2; i < ri - 1; i++) row[i] += d * s;
                float a2 = s * (1.5f - x0) + (ri - li - 3) * s;
                row[ri - 1] += d * (1 - a2 - am);
            }
            row[ri] += d * am;
        }
    }
}
static void add_area(const P2 *p, int n) {
    for (int i = 0; i < n; i++) {
        edge(p[i], p[(i + 1) % n]);
        bx0 = mini(bx0, (int)floorf(p[i].x)); bx1 = maxi(bx1, (int)ceilf(p[i].x));
        by0 = mini(by0, (int)floorf(p[i].y)); by1 = maxi(by1, (int)ceilf(p[i].y));
    }
}
static void fresh(void) { bx0 = by0 = 99999; bx1 = by1 = -1; }
typedef struct { u32 a, b; float x0, y0, x1, y1, al; } Paint;     /* from one colour to the other between two points */
static Paint flat(u32 c) { return (Paint){c, c, 0, 0, 0, 1, 1}; }
static Paint fade(u32 a, u32 b, float x0, float y0, float x1, float y1) { return (Paint){a, b, x0, y0, x1, y1, 1}; }
static Paint thin(u32 c, float al) { Paint p = flat(c); p.al = al; return p; }
static void settle(Paint p, u8 *into) {                 /* what was covered becomes paint, or a mask */
    int W = tn.w + 2;
    bx0 = clampi(bx0, 0, tn.w - 1); by0 = clampi(by0, 0, tn.h - 1); bx1 = clampi(bx1 + 1, 0, tn.w - 1); by1 = clampi(by1 + 1, 0, tn.h - 1);
    by0 = maxi(by0, tn.y0); by1 = mini(by1, tn.y1 - 1);
    P2 g0 = sheet(p.x0, p.y0), g1 = sheet(p.x1, p.y1);
    float gx = g1.x - g0.x, gy = g1.y - g0.y, gl = gx * gx + gy * gy;
    if (into) memset(into + tn.y0 * tn.w, 0, (size_t)(tn.w * (tn.y1 - tn.y0)));
    for (int y = by0; y <= by1; y++) {
        float *row = tn.acc + y * W, sum = 0;
        for (int x = bx0; x <= bx1; x++) {
            sum += row[x];
            float c = fminf(1, fabsf(sum));
            if (c < 0.004f || x < tn.x0) continue;
            if (x >= tn.x1) break;
            if (into) { into[y * tn.w + x] = (u8)(c * (tn.clip ? tn.mask[y * tn.w + x] : 255) + 0.5f); continue; }
            c *= p.al; if (tn.clip) c *= tn.mask[y * tn.w + x] / 255.0f;
            if (c <= 0) continue;
            u32 col = p.a == p.b ? p.a : blendc(p.a, p.b, clampf(((x - g0.x) * gx + (y - g0.y) * gy) / gl, 0, 1)), *o = &tn.px[y * tn.w + x], was = *o;
            float oa = (was >> 24) / 255.0f, na = c + oa * (1 - c);
            u32 m = oa <= 0 ? col : blendc(was, col, c / na);
            *o = (u32)(na * 255 + 0.5f) << 24 | (m & 0xFFFFFF);
        }
        memset(row + bx0, 0, sizeof(float) * (size_t)(bx1 - bx0 + 3 > W - bx0 ? W - bx0 : bx1 - bx0 + 3));
    }
}
/* ink: a line of round strokes, w wide in the middle; the ends taper to a and b times that */
static void inked(const Curve *c, int closed, float w, float a, float b, Paint p) {
    float all = 0, at_ = 0;
    int n = c->n;
    w *= tn.s * 0.5f;
    for (int i = 1; i < n; i++) all += hypotf(c->p[i].x - c->p[i - 1].x, c->p[i].y - c->p[i - 1].y);
    if (all <= 0) return;
    fresh();
    for (int i = 0; i < (closed ? n : n - 1); i++) {
        P2 u = c->p[i], v = c->p[(i + 1) % n];
        float l = hypotf(v.x - u.x, v.y - u.y), r[2];
        if (l < 0.0001f) continue;
        for (int k = 0; k < 2; k++) { float t = (at_ + k * l) / all; r[k] = closed ? w : w * (t < 0.5f ? a + (1 - a) * sinf(t * 3.14159f) : b + (1 - b) * sinf(t * 3.14159f)); r[k] = fmaxf(r[k], 0.12f); }
        at_ += l;
        float nx = -(v.y - u.y) / l, ny = (v.x - u.x) / l;
        P2 q[4] = {{u.x + nx * r[0], u.y + ny * r[0]}, {u.x - nx * r[0], u.y - ny * r[0]}, {v.x - nx * r[1], v.y - ny * r[1]}, {v.x + nx * r[1], v.y + ny * r[1]}};
        add_area(q, 4);
        if (r[1] > 0.4f) {                              /* a joint, only where the line bends; both turn the same way, so they add up */
            P2 e = c->p[(i + 2) % n];
            float m = hypotf(e.x - v.x, e.y - v.y);
            if (m > 0.0001f && ((v.x - u.x) * (e.x - v.x) + (v.y - u.y) * (e.y - v.y)) / (l * m) < 0.995f) { P2 o[10]; for (int k = 0; k < 10; k++) o[k] = (P2){v.x + r[1] * cosf(k * 0.6283f), v.y + r[1] * sinf(k * 0.6283f)}; add_area(o, 10); }
        }
    }
    settle(p, NULL);
}
static u32 line_col;                                    /* the ink: a dark cousin of what it surrounds */
static float line_w = 2.6f;
static Curve pen;
#define N2(q) ((int)(sizeof(q) / sizeof(float) / 2))
static void fill_(const float *q, int n, Paint p) { curved(&pen, q, n, 1); fresh(); add_area(pen.p, pen.n); settle(p, NULL); }
static void shape_(const float *q, int n, Paint p) { fill_(q, n, p); inked(&pen, 1, line_w, 1, 1, flat(line_col)); }
static void ink_(const float *q, int n, float w, float a, float b, Paint p) { curved(&pen, q, n, 0); inked(&pen, 0, w, a, b, p); }
static void inside_(const float *q, int n) { tn.clip = 0; curved(&pen, q, n, 1); fresh(); add_area(pen.p, pen.n); settle(flat(0), tn.mask); tn.clip = 1; }
static void anywhere(void) { tn.clip = 0; }
#define FILL(p, ...) do { static const float q_[] = {__VA_ARGS__}; fill_(q_, N2(q_), p); } while (0)
#define SHAPE(p, ...) do { static const float q_[] = {__VA_ARGS__}; shape_(q_, N2(q_), p); } while (0)
#define INSIDE(...) do { static const float q_[] = {__VA_ARGS__}; inside_(q_, N2(q_)); } while (0)
#define LINE(c, w, ...) do { static const float q_[] = {__VA_ARGS__}; ink_(q_, N2(q_), w, 0.1f, 0.1f, flat(c)); } while (0)
static void oval(float x, float y, float rx, float ry, Paint p, int line) {
    float q[24];
    for (int i = 0; i < 12; i++) { q[i * 2] = x + rx * cosf(i * 0.5235988f); q[i * 2 + 1] = y + ry * sinf(i * 0.5235988f); }
    if (line) shape_(q, 12, p); else fill_(q, 12, p);
}
static void soft(float x, float y, float rx, float ry, u32 c, float al) { for (int i = 0; i < 7; i++) oval(x, y, rx * (1 - i / 7.5f), ry * (1 - i / 7.5f), thin(c, al / 5), 0); }

/* ---------- a person ---------- */
enum { TM_PLAIN, TM_WARM, TM_GRIM };                    /* how they take it */
typedef struct {
    Look k; int man, old, who, mood, shut, open;        /* shut: eyes; open: the mouth, 0 to 2 */
    u32 skin, skin1, skin2, blush, lip, hair, hair1, hair2, hairink, iris;
    float eye, jaw, brow;                               /* what makes one face not the other */
} Toon;
#include "toonface.h"
#include "toonwear.h"

/* draws one whole, or only the part of the sheet given; the sheet belongs to us and is used again */
static const u32 *toon_draw(Toon *t, float scale, const SDL_Rect *part, int *w, int *h) {
    int W = (int)(SHEETW * scale), H = (int)(SHEETH * scale);
    if (tn.w != W || tn.h != H) {
        free(tn.px); free(tn.acc); free(tn.mask);
        tn.px = malloc((size_t)(W * H) * 4); tn.acc = calloc((size_t)((W + 2) * (H + 1)), sizeof(float)); tn.mask = malloc((size_t)(W * H));
        if (!tn.px || !tn.acc || !tn.mask) { tn.w = 0; return NULL; }
        tn.w = W; tn.h = H;
    }
    tn.x0 = part ? part->x : 0; tn.y0 = part ? part->y : 0; tn.x1 = part ? part->x + part->w : W; tn.y1 = part ? part->y + part->h : H;
    for (int y = tn.y0; y < tn.y1; y++) memset(tn.px + y * W + tn.x0, 0, (size_t)(tn.x1 - tn.x0) * 4);
    tn.s = scale; tn.clip = 0; tn.dx = tn.dy = 0; tilted(0, 0, 0);
    toon_person(t);
    *w = W; *h = H;
    return tn.px;
}
#endif
