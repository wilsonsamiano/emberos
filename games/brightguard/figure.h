/* Paints Brightguard's living things as 2D sprites. A figure is built from
 * rounded limbs, balls and folded cloth on a posed skeleton, lit from the upper
 * left in a few flat tones, outlined, and shrunk to a sprite. Nothing here
 * touches SDL, so the sprites can be painted on threads of their own. */
#ifndef VW_FIGURE_H
#define VW_FIGURE_H
#include "data.h"

typedef struct { float x, y, z; } V3;
static inline V3 v3(float x, float y, float z) { return (V3){x, y, z}; }
static inline V3 vadd(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static inline V3 vsub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V3 vmul(V3 a, float k) { return v3(a.x * k, a.y * k, a.z * k); }
static inline V3 vmad(V3 a, V3 b, float k) { return v3(a.x + b.x * k, a.y + b.y * k, a.z + b.z * k); }
static inline float vdot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline V3 vcross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float vlen(V3 a) { return sqrtf(vdot(a, a)); }
static inline V3 vnorm(V3 a) { float l = vlen(a); return l > 1e-5f ? vmul(a, 1 / l) : v3(0, 1, 0); }
static inline V3 vlerp(V3 a, V3 b, float t) { return vmad(vmul(a, 1 - t), b, t); }
/* a place with three directions: right, up, forward */
typedef struct { V3 o, r, u, f; } Frame;
static inline V3 at(const Frame *F, float x, float y, float z) { return v3(F->o.x + F->r.x * x + F->u.x * y + F->f.x * z, F->o.y + F->r.y * x + F->u.y * y + F->f.y * z, F->o.z + F->r.z * x + F->u.z * y + F->f.z * z); }
static inline V3 dirof(const Frame *F, V3 d) { return v3(F->r.x * d.x + F->u.x * d.y + F->f.x * d.z, F->r.y * d.x + F->u.y * d.y + F->f.y * d.z, F->r.z * d.x + F->u.z * d.y + F->f.z * d.z); }
/* pitch: forward over the toes; roll: to the right; yaw: to the right */
static inline Frame turned(Frame F, float pitch, float roll, float yaw) {
    float c, s; V3 a, b;
    if (yaw != 0) { c = cosf(yaw); s = sinf(yaw); a = F.r; b = F.f; F.r = vmad(vmul(a, c), b, -s); F.f = vmad(vmul(b, c), a, s); }
    if (pitch != 0) { c = cosf(pitch); s = sinf(pitch); a = F.u; b = F.f; F.u = vmad(vmul(a, c), b, s); F.f = vmad(vmul(b, c), a, -s); }
    if (roll != 0) { c = cosf(roll); s = sinf(roll); a = F.u; b = F.r; F.u = vmad(vmul(a, c), b, s); F.r = vmad(vmul(b, c), a, -s); }
    return F;
}
static inline Frame moved(Frame F, float x, float y, float z) { F.o = at(&F, x, y, z); return F; }

/* ---------- colours ---------- */
#define TONES 6
typedef struct { u32 c[TONES]; u8 metal, glow, soft; } Mat;       /* soft: one tone runs into the next, as on skin */
enum { MT_SKIN, MT_HAIR, MT_A, MT_B, MT_C, MT_D, MT_E, MT_STEEL, MT_GOLD, MT_LEATHER, MT_WOOD, MT_WHITE, MT_DARK, MT_GLOW, MT_GLOW2, MT_EYE, MT_MOUTH, MT_BLUSH, MT_IRIS, MT_EWHITE, MT_LIP, MT_SHADE, MT_BROW, MT_HCOAT, MT_HPALE, MT_HDARK, MT_HHORN, MT_HBLANKET, MT_HLIGHT, MT_HBEAK, NMT };
static u32 rgbf(float r, float g, float b) { return 0xFF000000u | (u32)clampi((int)r, 0, 255) << 16 | (u32)clampi((int)g, 0, 255) << 8 | (u32)clampi((int)b, 0, 255); }
static u32 blendc(u32 a, u32 b, float t) { return rgbf((a >> 16 & 255) + ((int)(b >> 16 & 255) - (int)(a >> 16 & 255)) * t, (a >> 8 & 255) + ((int)(b >> 8 & 255) - (int)(a >> 8 & 255)) * t, (a & 255) + ((int)(b & 255) - (int)(a & 255)) * t); }
static u32 darker(u32 c, float f) { return rgbf((c >> 16 & 255) * f, (c >> 8 & 255) * f, (c & 255) * f); }
#define HEX(h) (0xFF000000u | (h))
/* shadows lean to violet, lights to warm yellow */
static Mat matte(u32 c) {
    c |= 0xFF000000u;
    Mat m = {{blendc(darker(c, 0.30f), HEX(0x241540), 0.42f), blendc(darker(c, 0.52f), HEX(0x3a2058), 0.28f), blendc(darker(c, 0.77f), HEX(0x5a3468), 0.13f), c, blendc(c, HEX(0xfff0c4), 0.24f), blendc(c, HEX(0xfff6d8), 0.42f)}, 0, 0, 0};
    return m;
}
static Mat metal(u32 c) { Mat m = matte(c); m.c[0] = blendc(darker(c, 0.26f), HEX(0x1c1840), 0.5f); m.c[5] = blendc(c, HEX(0xffffff), 0.86f); m.metal = 1; return m; }
static Mat glowing(u32 c) { Mat m = matte(c); m.c[2] = m.c[1] = m.c[0] = c | 0xFF000000u; m.c[4] = blendc(c, HEX(0xffffff), 0.45f); m.c[5] = HEX(0xffffff); m.glow = 1; return m; }

/* ---------- the easel ---------- */
#define FS 2                /* sprite pixels for each pixel of the world */
#define SS 2                /* painted this much larger, then shrunk */
#define EW 144              /* the world pixels an easel can hold, either way */
#define EP (EW * FS * SS)
typedef struct {
    int w, h, x0, y0, x1, y1;                           /* the part painted on */
    float k, ox, oy;                                    /* easel pixels for each unit, and where (0, 0) is */
    float zk, z0, was_k, was_x, was_y;                  /* (shrunk) */
    float zoom, sink;                                   /* for a close-up: this much larger (0: as usual), the feet this far below the middle */
    Mat mat[NMT];
    float *z, *lum;
    u8 *id, *tag;                                       /* material + 1; body part, for the inner lines */
    u32 *over;                                          /* what is painted on top, with how thickly: faces */
    u32 *out;                                           /* the sprite */
    int sw, sh, ax, ay;                                 /* its size, and where the feet are in it */
    int fine;                                           /* not shrunk: a sprite with SS times the pixels, for paintings, whose small things are worth seeing up close */
    u8 part, bare, armed;                               /* bare: nothing in their hands. armed: in a fight, so no blade is put away for a few steps */
} Easel;
static Easel *easel_new(void) {
    Easel *e = calloc(1, sizeof *e);
    if (!e) return NULL;
    size_t n = (size_t)EP * EP;
    e->z = malloc(n * sizeof(float)); e->lum = malloc(n * sizeof(float)); e->id = calloc(n, 1); e->tag = calloc(n, 1); e->over = malloc(n * sizeof(u32)); e->out = malloc(n * sizeof(u32));
    if (!e->z || !e->lum || !e->id || !e->tag || !e->over || !e->out) { free(e->z); free(e->lum); free(e->id); free(e->tag); free(e->over); free(e->out); free(e); return NULL; }
    e->x0 = e->y0 = EP; e->x1 = e->y1 = -1;
    return e;
}
static void easel_clear(Easel *e, float scale) {
    for (int y = e->y0; y <= e->y1; y++) memset(e->id + (size_t)y * EP + e->x0, 0, (size_t)(e->x1 - e->x0 + 1));
    e->w = e->h = EP; e->x0 = e->y0 = EP; e->x1 = e->y1 = -1;
    e->k = scale * FS * SS * (e->zoom > 0 ? e->zoom : 1); e->ox = EP / 2.0f; e->oy = e->zoom > 0 ? EP * 0.5f + e->sink * e->k : EP * 0.78f; e->part = 0; e->zk = 1; e->z0 = 0; e->fine = 0;
}
/* what comes next is drawn s times as large about p, until unshrunk */
static void shrunk(Easel *e, V3 p, float s) { e->was_k = e->k; e->was_x = e->ox; e->was_y = e->oy; e->ox += p.x * e->k * (1 - s); e->oy -= p.y * e->k * (1 - s); e->k *= s; e->zk = s; e->z0 = p.z * (1 - s); }
static void unshrunk(Easel *e) { e->k = e->was_k; e->ox = e->was_x; e->oy = e->was_y; e->zk = 1; e->z0 = 0; }
static const V3 SUN = {-0.50f, 0.68f, 0.54f};
static inline float shine(const Mat *m, V3 n) {
    float d = vdot(n, SUN);
    if (m->glow) return 0.20f + n.z * 0.72f;
    if (m->metal) { float s = n.x * -0.31f + n.y * 0.42f + n.z * 0.85f; float l = 0.40f + d * 0.40f; if (s > 0.93f) l += (s - 0.93f) * 9; if (n.y < -0.25f) l += 0.13f; return l; }
    return 0.47f + d * 0.42f + (n.x > 0.75f ? (n.x - 0.75f) * 0.5f : 0);
}
static inline void put(Easel *e, int x, int y, float z, V3 n, int mat, float add) {
    size_t i = (size_t)y * EP + (size_t)x;
    z = z * e->zk + e->z0;
    if (e->id[i] && e->z[i] >= z) return;
    e->z[i] = z; e->id[i] = (u8)(mat + 1); e->tag[i] = e->part; e->over[i] = 0; e->lum[i] = shine(&e->mat[mat], n) + add;
}
static int span(Easel *e, float a, float b, float c, float d, int *x0, int *y0, int *x1, int *y1) {   /* in units: left, bottom, right, top */
    *x0 = (int)floorf(e->ox + a * e->k); *x1 = (int)ceilf(e->ox + c * e->k); *y0 = (int)floorf(e->oy - d * e->k); *y1 = (int)ceilf(e->oy - b * e->k);
    if (*x0 < 3) *x0 = 3;
    if (*y0 < 3) *y0 = 3;
    if (*x1 > EP - 4) *x1 = EP - 4;
    if (*y1 > EP - 4) *y1 = EP - 4;
    if (*x0 > *x1 || *y0 > *y1) return 0;
    if (*x0 < e->x0) e->x0 = *x0;
    if (*y0 < e->y0) e->y0 = *y0;
    if (*x1 > e->x1) e->x1 = *x1;
    if (*y1 > e->y1) e->y1 = *y1;
    return 1;
}
#define EACH(e) for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++)
#define UX(e, x) (((x) + 0.5f - (e)->ox) / (e)->k)
#define UY(e, y) (((e)->oy - (y) - 0.5f) / (e)->k)
static void ball(Easel *e, V3 c, float r, int mat) {
    int x0, y0, x1, y1;
    if (!span(e, c.x - r, c.y - r, c.x + r, c.y + r, &x0, &y0, &x1, &y1)) return;
    EACH(e) { float u = UX(e, x) - c.x, v = UY(e, y) - c.y, d = r * r - u * u - v * v; if (d <= 0) continue; float w = sqrtf(d); put(e, x, y, c.z + w, v3(u / r, v / r, w / r), mat, 0); }
}
/* a limb: thick at one end, thin at the other, both round */
static void limb(Easel *e, V3 a, V3 b, float ra, float rb, int mat) {
    V3 ba = vsub(b, a);
    float rr = ra - rb, m0 = vdot(ba, ba), d2 = m0 - rr * rr, m2 = -ba.z, k2 = d2 - m2 * m2;
    if (d2 < 1e-3f || k2 < 1e-3f) { ball(e, a, ra, mat); ball(e, b, rb, mat); return; }
    int x0, y0, x1, y1;
    if (!span(e, fminf(a.x - ra, b.x - rb), fminf(a.y - ra, b.y - rb), fmaxf(a.x + ra, b.x + rb), fmaxf(a.y + ra, b.y + rb), &x0, &y0, &x1, &y1)) return;
    EACH(e) {
        V3 oa = v3(UX(e, x) - a.x, UY(e, y) - a.y, -a.z);
        float m1 = vdot(ba, oa), m3 = -oa.z, m5 = vdot(oa, oa);
        float k1 = d2 * m3 - m1 * m2 + m2 * rr * ra, k0 = d2 * m5 - m1 * m1 + m1 * rr * ra * 2 - m0 * ra * ra, h = k1 * k1 - k0 * k2;
        if (h < 0) continue;
        float t = (-sqrtf(h) - k1) / k2, yy = m1 - ra * rr + t * m2;
        if (yy > 0 && yy < d2) { V3 p = oa; p.z -= t; put(e, x, y, -t, vnorm(vsub(vmul(p, d2), vmul(ba, yy))), mat, 0); continue; }
        float h1 = m3 * m3 - m5 + ra * ra;
        V3 ob = vsub(oa, ba);
        float m6 = -ob.z, h2 = m6 * m6 - vdot(ob, ob) + rb * rb;
        if (h1 > 0) { float q = -m3 - sqrtf(h1); V3 p = oa; p.z -= q; put(e, x, y, -q, vmul(p, 1 / ra), mat, 0); }
        if (h2 > 0) { float q = -m6 - sqrtf(h2); V3 p = ob; p.z -= q; put(e, x, y, -q, vmul(p, 1 / rb), mat, 0); }
    }
}
/* an egg, turned any way. The skin function may choose the material by the
   place on it (right, up, forward, each -1..1), or leave a hole with -1 */
typedef int (*Skin)(const void *arg, V3 q);
static void egg(Easel *e, const Frame *F, float a, float b, float c, int mat, Skin sk, const void *arg) {
    float ex = sqrtf(F->r.x * F->r.x * a * a + F->u.x * F->u.x * b * b + F->f.x * F->f.x * c * c), ey = sqrtf(F->r.y * F->r.y * a * a + F->u.y * F->u.y * b * b + F->f.y * F->f.y * c * c);
    int x0, y0, x1, y1;
    if (!span(e, F->o.x - ex, F->o.y - ey, F->o.x + ex, F->o.y + ey, &x0, &y0, &x1, &y1)) return;
    V3 d = v3(-F->r.z / a, -F->u.z / b, -F->f.z / c);
    float dd = vdot(d, d);
    EACH(e) {
        float u = UX(e, x) - F->o.x, v = UY(e, y) - F->o.y;
        V3 o = v3((u * F->r.x + v * F->r.y) / a, (u * F->u.x + v * F->u.y) / b, (u * F->f.x + v * F->f.y) / c);
        float B = vdot(o, d), h = B * B - dd * (vdot(o, o) - 1);
        if (h < 0) continue;
        h = sqrtf(h);
        for (int side = 0; side < (sk ? 2 : 1); side++) {
            float t = (-B - (side ? -h : h)) / dd;
            V3 q = vmad(o, d, t);
            int m = sk ? sk(arg, q) : mat;
            if (m < 0) continue;
            V3 n = vnorm(v3(F->r.x * q.x / a + F->u.x * q.y / b + F->f.x * q.z / c, F->r.y * q.x / a + F->u.y * q.y / b + F->f.y * q.z / c, F->r.z * q.x / a + F->u.z * q.y / b + F->f.z * q.z / c));
            if (side) n = vmul(n, -1);
            put(e, x, y, F->o.z - t, n, m, side ? -0.24f : 0);
            break;
        }
    }
}
/* a corner of cloth or metal */
typedef struct { V3 p, n; } Vtx;
static void facet(Easel *e, Vtx a, Vtx b, Vtx c, int mat, float add) {
    float ar = (b.p.x - a.p.x) * (c.p.y - a.p.y) - (b.p.y - a.p.y) * (c.p.x - a.p.x);
    if (fabsf(ar) < 1e-4f) return;
    int x0, y0, x1, y1;
    if (!span(e, fminf(a.p.x, fminf(b.p.x, c.p.x)), fminf(a.p.y, fminf(b.p.y, c.p.y)), fmaxf(a.p.x, fmaxf(b.p.x, c.p.x)), fmaxf(a.p.y, fmaxf(b.p.y, c.p.y)), &x0, &y0, &x1, &y1)) return;
    EACH(e) {
        float px = UX(e, x), py = UY(e, y);
        float w1 = ((px - a.p.x) * (c.p.y - a.p.y) - (py - a.p.y) * (c.p.x - a.p.x)) / ar, w2 = ((b.p.x - a.p.x) * (py - a.p.y) - (b.p.y - a.p.y) * (px - a.p.x)) / ar, w0 = 1 - w1 - w2;
        if (w0 < -0.002f || w1 < -0.002f || w2 < -0.002f) continue;
        V3 n = vnorm(vadd(vadd(vmul(a.n, w0), vmul(b.n, w1)), vmul(c.n, w2)));
        float in = add;
        if (n.z < 0) { n = vmul(n, -1); in -= 0.2f; }
        put(e, x, y, a.p.z * w0 + b.p.z * w1 + c.p.z * w2, n, mat, in);
    }
}
static void flat3(Easel *e, V3 a, V3 b, V3 c, int mat, float add) { V3 n = vnorm(vcross(vsub(b, a), vsub(c, a))); if (n.z < 0) n = vmul(n, -1); facet(e, (Vtx){a, n}, (Vtx){b, n}, (Vtx){c, n}, mat, add); }
static void flat4(Easel *e, V3 a, V3 b, V3 c, V3 d, int mat, float add) { flat3(e, a, b, c, mat, add); flat3(e, a, c, d, mat, add); }
/* cloth: a net of points, W across and H down; the last rows may be a trim */
#define NETW 18
static void cloth(Easel *e, V3 (*p)[NETW], int W, int H, int closed, int mat, int trim, int trimrows) {
    V3 nn[12][NETW];
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
        int l = i ? i - 1 : closed ? W - 1 : 0, r = i < W - 1 ? i + 1 : closed ? 0 : W - 1, u = j ? j - 1 : 0, d = j < H - 1 ? j + 1 : H - 1;
        nn[j][i] = vnorm(vcross(vsub(p[d][i], p[u][i]), vsub(p[j][r], p[j][l])));
    }
    for (int j = 0; j < H - 1; j++) for (int i = 0; i < (closed ? W : W - 1); i++) {
        int r = (i + 1) % W, m = trimrows && j >= H - 1 - trimrows ? trim : mat;
        Vtx a = {p[j][i], nn[j][i]}, b = {p[j][r], nn[j][r]}, c = {p[j + 1][r], nn[j + 1][r]}, d = {p[j + 1][i], nn[j + 1][i]};
        facet(e, a, b, c, m, 0); facet(e, a, c, d, m, 0);
    }
}
/* something turned on a wheel: a bell, a cup. r: its width at n places along a..b */
static void lathe(Easel *e, V3 a, V3 b, const float *r, int n, int mat, int trim) {
    V3 p[12][NETW], d = vnorm(vsub(b, a)), u = vnorm(vcross(d, fabsf(d.z) < 0.8f ? v3(0, 0, 1) : v3(1, 0, 0))), v = vcross(d, u);
    for (int j = 0; j < n; j++) for (int i = 0; i < 16; i++) { float g = 6.2831853f * i / 16; p[j][i] = vmad(vmad(vlerp(a, b, (float)j / (n - 1)), u, sinf(g) * r[j]), v, cosf(g) * r[j]); }
    cloth(e, p, 16, n, 1, mat, trim, 1);
}
/* a blade: two faces that meet in a ridge, one catching the light */
static void blade(Easel *e, V3 a, V3 b, V3 side, float w, float tip, int mat) {
    V3 d = vnorm(vsub(b, a));
    side = vnorm(vmad(side, d, -vdot(side, d)));
    V3 s = v3(d.y, -d.x, 0);                            /* never quite edge on to us */
    if (vdot(s, side) < 0) s = vmul(s, -1);
    side = vnorm(vlerp(side, s, 0.6f));
    V3 e0 = vmad(b, d, -tip), l0 = vmad(a, side, w), l1 = vmad(e0, side, w * 0.86f), r0 = vmad(a, side, -w), r1 = vmad(e0, side, -w * 0.86f);
    flat4(e, a, l0, l1, b, mat, 0.34f); flat4(e, a, r0, r1, b, mat, -0.16f);
}

/* ---------- finishing: shadows, lines, then shrink to the sprite ---------- */
static void finish(Easel *e) {
    e->sw = e->sh = 0;
    if (e->x1 < e->x0) return;
    int ss = e->fine ? 1 : SS, m = SS * 2 + 1, X0 = clampi((e->x0 - m) / ss * ss, 0, EP - ss), Y0 = clampi((e->y0 - m) / ss * ss, 0, EP - ss), X1 = clampi(e->x1 + m, 0, EP - 1), Y1 = clampi(e->y1 + m, 0, EP - 1);
    int W = (X1 - X0 + ss) / ss, H = (Y1 - Y0 + ss) / ss;
    if (W > EP / ss) W = EP / ss;
    if (H > EP / ss) H = EP / ss;
    e->sw = W; e->sh = H; e->ax = (int)(e->ox / ss) - X0 / ss; e->ay = (int)(e->oy / ss) - Y0 / ss;
    float k = e->k;
    for (int Y = 0; Y < H; Y++) for (int X = 0; X < W; X++) {
        int r = 0, g = 0, b = 0, a = 0;
        for (int j = 0; j < ss; j++) for (int i = 0; i < ss; i++) {
            int x = X0 + X * ss + i, y = Y0 + Y * ss + j;
            if (x < 2 || y < 2 || x >= EP - 2 || y >= EP - 2) continue;
            size_t p = (size_t)y * EP + (size_t)x;
            u32 c;
            if (!e->id[p]) {                            /* outside: the line around it */
                int edge = 0;
                static const signed char o[12][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {-1, 1}, {1, -1}, {-1, -1}, {2, 0}, {-2, 0}, {0, 2}, {0, -2}};
                for (int q = 0; q < 12 && !edge; q++) edge = e->id[p + (size_t)(o[q][1] * EP + o[q][0])];
                if (!edge) continue;
                const Mat *t = &e->mat[edge - 1];
                c = t->glow ? blendc(t->c[3], HEX(0x301840), 0.35f) : blendc(t->c[0], HEX(0x140c22), 0.55f);
            } else {
                const Mat *t = &e->mat[e->id[p] - 1];
                float z = e->z[p], l = e->lum[p];
                if (!t->glow) {
                    /* what stands between here and the sun */
                    for (int q = 1; q <= 4; q++) {
                        int sx = x + (int)(SUN.x * q * 1.3f * k), sy = y - (int)(SUN.y * q * 1.3f * k);
                        if (sx < 0 || sy < 0 || sx >= EP || sy >= EP) break;
                        size_t s = (size_t)sy * EP + (size_t)sx;
                        float dz = e->id[s] ? e->z[s] - z - SUN.z * q * 1.3f : 0;
                        if (dz > 0.7f && dz < 9) { l -= t->soft ? 0.12f : 0.17f; break; }
                    }
                    /* a line where one part passes in front of another */
                    int ln = 0;
                    static const signed char o[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                    for (int q = 0; q < 4; q++) { size_t s = p + (size_t)(o[q][1] * EP + o[q][0]); if (e->id[s]) { float dz = e->z[s] - z; if (dz > (e->tag[s] != e->tag[p] ? 0.9f : 2.2f)) ln = 1; } }
                    if (ln) l = t->soft ? l * 0.62f - 0.04f : l * 0.4f - 0.08f;
                }
                int n = l < 0.10f ? 0 : l < 0.27f ? 1 : l < 0.46f ? 2 : l < 0.70f ? 3 : l < 0.86f ? 4 : 5;
                c = t->c[n];
                if (t->soft) { static const float mid[TONES] = {0.02f, 0.18f, 0.36f, 0.58f, 0.78f, 0.96f}; int j = 0; while (j < TONES - 2 && l > mid[j + 1]) j++; c = blendc(t->c[j], t->c[j + 1], clampf((l - mid[j]) / (mid[j + 1] - mid[j]), 0, 1)); }
                u32 ov = e->over[p];
                if (ov >> 24) c = blendc(c, darker(ov, clampf(0.60f + l * 0.72f, 0.68f, 1.0f)), (ov >> 24) / 255.0f);
            }
            a++; r += (int)(c >> 16 & 255); g += (int)(c >> 8 & 255); b += (int)(c & 255);
        }
        e->out[Y * W + X] = a ? (u32)(a * 255 / (ss * ss)) << 24 | (u32)(r / a) << 16 | (u32)(g / a) << 8 | (u32)(b / a) : 0;
    }
}

/* ---------- which way it faces ---------- */
/* facing 0..7: down, down-right, right, up-right, up, up-left, left, down-left */
#define TILT 0.44f
static Frame standing(float facing) {
    float a = facing * 0.785398f, fx = sinf(a), fy = cosf(a), c = cosf(TILT), s = sinf(TILT);
    Frame F;
    F.o = v3(0, 0, 0);
    F.f = v3(fx, -fy * s, fy * c); F.r = v3(-fy, -fx * s, fx * c); F.u = v3(0, c, s);
    return F;
}
/* the joint between two bones that must reach from a to b */
static V3 bend(V3 a, V3 *b, float l1, float l2, V3 hint) {
    V3 d = vsub(*b, a);
    float l = vlen(d), m = (l1 + l2) * 0.998f;
    if (l > m) { *b = vmad(a, d, m / l); d = vsub(*b, a); l = m; }
    if (l < 0.01f) l = 0.01f;
    d = vmul(d, 1 / l);
    float t = clampf((l1 * l1 - l2 * l2 + l * l) / (2 * l), -l1, l1), h = sqrtf(fmaxf(0, l1 * l1 - t * t));
    V3 n = vsub(hint, vmul(d, vdot(hint, d)));
    return vmad(vmad(a, d, t), vnorm(n), h);
}

/* ---------- running ---------- */
/* One leg of somebody jogging, u from 0 to 1 over the two steps. While the foot is down it goes back exactly as fast as the
 * ground under it (78 a second), or they would skate. Then the heel comes up behind, passes low under the hips and swings
 * forward: the thigh never gets near level, or the knees stick out. Ankle, forward and up, and how far the toes point down. */
#define FOOT_DOWN 0.29f
static float through(const float *k, int n, float x) {   /* a smooth line through points that are evenly apart */
    x = clampf(x, 0, 1) * (float)(n - 1);
    int i = (int)x < n - 2 ? (int)x : n - 2;
    float t = x - (float)i, b = k[i], c = k[i + 1], m0 = i ? (c - k[i - 1]) / 2 : c - b, m1 = i < n - 2 ? (k[i + 2] - b) / 2 : c - b;
    return b + t * (m0 + t * (3 * (c - b) - 2 * m0 - m1 + t * (2 * (b - c) + m0 + m1)));
}
static void run_leg(float u, float *f, float *toe) {
    static const float Z[] = {-10.1f, -11.7f, -8.6f, -2.4f, 4.6f, 8.0f}, Y[] = {2.0f, 6.2f, 7.4f, 4.6f, 2.0f, 0}, TOE[] = {0.75f, 1.15f, 1.05f, 0.45f, -0.10f, -0.34f};
    u -= floorf(u);
    if (u < FOOT_DOWN) {
        float q = u / FOOT_DOWN;
        f[2] = 8.0f - 18.1f * q; f[1] = 2.0f * clampf((q - 0.7f) / 0.3f, 0, 1); *toe = q < 0.25f ? -0.34f * (1 - q * 4) : 0.75f * clampf((q - 0.55f) / 0.45f, 0, 1);
    } else {
        float v = (u - FOOT_DOWN) / (1 - FOOT_DOWN);
        f[2] = through(Z, LEN(Z), v); f[1] = fmaxf(0, through(Y, LEN(Y), v)); *toe = through(TOE, LEN(TOE), v);
    }
}
/* a big bird's: longer steps, and the knees come up high */
static void bird_leg(float u, float *f, float *toe) {
    u -= floorf(u);
    if (u < 0.34f) {
        float q = u / 0.34f;
        f[2] = 10.4f - 22.2f * q; f[1] = 2.0f * clampf((q - 0.7f) / 0.3f, 0, 1); *toe = q < 0.25f ? -0.34f * (1 - q * 4) : 0.75f * clampf((q - 0.55f) / 0.45f, 0, 1);
    } else {
        float v = (u - 0.34f) / (1 - 0.34f), g = v * v * (3 - 2 * v), up = sinf(3.1415927f * powf(v, 0.72f));
        f[2] = -11.8f + 22.2f * g - 2.4f * sinf(3.1415927f * fminf(1, v * 2.4f)) + 2.4f * sinf(3.1415927f * clampf((v - 0.45f) / 0.55f, 0, 1));
        f[1] = 2.0f * (1 - v) + 8.4f * up; *toe = 0.75f + 0.45f * up - 1.09f * g - 0.3f * up * g;
    }
}

/* ---------- motion, written as text ----------
   "0 lean=.2 hr=-5,2,6; .3 hr=2,4,9; ^.45 ..." : at each moment, the parts
   that changed; the rest stays. ^ speeds up into the moment (a blow), without
   it the movement eases in and out. */
typedef struct { const char *name; int at, n; } Knob;
static int read_motion(const char *s, const Knob *kn, int nk, const float *base, int nf, float t, float *out) {
    float a[80], b[80], ta = -1, tb = -1;
    int hard = 0;
    memcpy(a, base, sizeof(float) * (size_t)nf); memcpy(b, base, sizeof(float) * (size_t)nf);
    while (*s) {
        while (*s == ' ' || *s == ';') s++;
        if (!*s) break;
        hard = *s == '^'; s += hard;
        memcpy(a, b, sizeof(float) * (size_t)nf); ta = tb;
        char *end;
        tb = strtof(s, &end);
        if (end == s) return 0;
        s = end;
        while (*s && *s != ';') {
            while (*s == ' ') s++;
            size_t l = strcspn(s, "=;");
            if (s[l] != '=') { s += l; break; }
            int k = 0;
            while (k < nk && (strlen(kn[k].name) != l || strncmp(kn[k].name, s, l))) k++;
            if (k == nk) { fprintf(stderr, "motion: no such part: %.12s\n", s); return 0; }
            s += l + 1;
            for (int i = 0; i < kn[k].n; i++) { b[kn[k].at + i] = strtof(s, &end); s = end; if (*s == ',') s++; }
        }
        if (tb >= t) break;
    }
    float k = tb <= ta || t >= tb ? 1 : ta < 0 ? 1 : (t - ta) / (tb - ta);
    k = hard ? k * k : k * k * (3 - 2 * k);
    for (int i = 0; i < nf; i++) out[i] = a[i] + (b[i] - a[i]) * k;
    return 1;
}
#endif
