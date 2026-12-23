/* Faces. A head is one piece, sculpted: skull, brow, cheekbones, nose, lips
 * and jaw run into one another, and the light falls softly over them. Eyes,
 * brows and mouth are painted on it with smooth edges, finer the closer one
 * looks. Everyone differs a little in nose, jaw, brow and set of the eyes. */
#ifndef VW_VISAGE_H
#define VW_VISAGE_H

typedef struct {
    int man, beard, longb, old, lips, mood;             /* mood: 0 calm, 1 with all their strength, 2 eyes closed */
    float jaw, nose, wing, brow, set, tilt, mouth, cheek;                /* what differs from one to the next */
    float gaze, fine;                                   /* where they look, and how small a thing can be seen */
    u32 skin, hair, iris;
} Visage;

static inline float smin(float a, float b, float k) { float h = fmaxf(k - fabsf(a - b), 0) / k; return fminf(a, b) - h * h * k * 0.25f; }
static inline float smax(float a, float b, float k) { float h = fmaxf(k - fabsf(a - b), 0) / k; return fmaxf(a, b) + h * h * k * 0.25f; }
static inline float d_ell(float x, float y, float z, float a, float b, float c) {
    const float ia = 1 / a, ib = 1 / b, ic = 1 / c;
    x *= ia; y *= ib; z *= ic;
    float k0 = sqrtf(x * x + y * y + z * z); x *= ia; y *= ib; z *= ic;
    float k1 = sqrtf(x * x + y * y + z * z);
    return k1 > 1e-5f ? k0 * (k0 - 1) / k1 : -fminf(a, fminf(b, c));
}
static inline float d_cap(V3 p, V3 a, V3 b, float r0, float r1) { V3 pa = vsub(p, a), ba = vsub(b, a); float h = clampf(vdot(pa, ba) / vdot(ba, ba), 0, 1); return vlen(vmad(pa, ba, -h)) - (r0 + (r1 - r0) * h); }
static inline float ramp01(float a, float b, float x) { x = clampf((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); }

/* how far inside the beard, in units */
static float beard_in(const Visage *v, float ax, float y) {
    float cheek = -2.3f - (4.8f - ax) * 0.62f, d = cheek - y;                       /* down from the ears along the jaw */
    if (ax < 2.6f) d = fmaxf(d, fminf(fminf(y + 3.72f - ax * -0.02f, -2.86f - ax * 0.16f - y), 2.15f - ax));   /* the moustache */
    if (ax < 1.25f) d = fminf(d, fmaxf(fabsf(y + 4.02f) - 0.40f, ax - 1.25f) < 0 ? -0.1f : 9);
    (void)v;
    return d;
}
static float head_dist(const Visage *v, V3 p) {
    float ax = fabsf(p.x), y = p.y, z = p.z;
    V3 q = v3(ax, y, z);
    int m = v->man;
    float d = d_ell(ax, y - 1.1f, z + 0.5f, m ? 5.35f : 5.3f, 5.5f, 5.6f);
    d = smin(d, d_ell(ax, y + 1.7f, z - 0.7f, (m ? 4.35f : 4.30f) * (0.5f + 0.5f * v->jaw), 5.0f, m ? 4.35f : 4.5f), m ? 1.6f : 2.0f);
    /* the jaw, from under the ear to the chin */
    float jx = (m ? 3.75f : 3.0f) * v->jaw;
    d = smin(d, d_cap(q, v3(jx, m ? -3.6f : -3.1f, -0.2f), v3(m ? 1.25f : 0.5f, m ? -6.25f : -6.0f, 3.35f), m ? 1.25f : 1.0f, m ? 1.30f : 1.15f), 1.5f);
    d = smin(d, d_ell(ax, y + (m ? 6.0f : 5.8f), z - 3.95f, m ? 1.55f : 1.0f, 1.0f, 0.95f), 0.9f);
    if (z < -0.4f) goto back;                          /* nothing of the face reaches round here */
    d = smin(d, d_ell(ax - 3.0f, y + 1.75f, z - (m ? 2.9f : 2.7f), 1.55f, 1.0f, 1.5f), (m ? 1.1f : 1.5f) + 0.3f * v->cheek);
    /* under the brow the eyes lie in */
    if (y > -3.2f && y < 3) {
    d = smin(d, d_cap(q, v3(0, 0.95f, 4.75f), v3(3.0f, 1.15f, 3.7f), m ? 0.72f : 0.5f, m ? 0.62f : 0.45f), 0.9f);
    d = smax(d, -(d_ell(ax - 2.15f * v->set, y + 0.35f, z - 5.9f, 1.55f, 0.95f, 1.25f)), 0.9f);
    d = smin(d, d_ell(ax - 2.1f * v->set, y + 0.38f, z - 3.55f, 1.5f, 1.28f, 1.42f), 0.35f);
    }
    /* muzzle, lips and nose */
    if (ax < 4 && y < 2.4f && z > 1.5f) {
    if (y < -1.5f) {
    d = smin(d, d_ell(ax, y + 3.9f, z - 3.75f, 1.9f, 1.35f, 1.35f), 1.0f);
    float mw = (m ? 0.95f : 0.75f) * v->mouth;
    d = smin(d, d_cap(q, v3(0, -3.68f, 5.0f), v3(mw, -3.86f, 4.70f), m ? 0.30f : 0.36f, 0.16f), 0.4f);
    d = smin(d, d_cap(q, v3(0, -4.42f, 4.86f), v3(mw * 0.8f, -4.34f, 4.62f), m ? 0.36f : 0.44f, 0.2f), 0.4f);
    }
    float tip = -2.15f * v->nose, out = (m ? 6.35f : 6.0f) + (v->nose - 1) * 1.6f;
    d = smin(d, d_cap(q, v3(0, 0.75f, 4.75f), v3(0, tip, out - 0.35f), m ? 0.42f : 0.28f, m ? 0.62f : 0.46f), 0.75f);
    d = smin(d, d_ell(ax, y - tip, z - out + 0.42f, 0.62f * v->wing, 0.55f, 0.62f), 0.4f);
    d = smin(d, d_ell(ax - 0.66f * v->wing, y - tip + 0.22f, z - 5.05f, 0.46f, 0.42f, 0.62f), 0.35f);
    }
back:
    if (v->beard && z > -1.5f) {
        float b = beard_in(v, ax, y);
        if (b > -0.4f) d -= 0.42f * ramp01(-0.4f, 0.7f, b);
        if (v->longb) d = smin(d, d_cap(q, v3(0.5f, -6.2f, 3.6f), v3(0, -10.6f, 4.0f), 2.0f, 0.35f), 1.2f); else d = smin(d, d_ell(ax, y + 6.7f, z - 3.6f, 2.0f, 1.35f, 1.4f), 1.0f);
    }
    return d;
}

typedef struct { float r, g, b, a; } Glaze;
static void lay(Glaze *o, u32 c, float a) {
    if (a <= 0) return;
    float t = a + o->a * (1 - a), k = o->a * (1 - a);
    o->r = ((c >> 16 & 255) * a + o->r * k) / t; o->g = ((c >> 8 & 255) * a + o->g * k) / t; o->b = ((c & 255) * a + o->b * k) / t; o->a = t;
}
static void visage_paint(const Visage *v, V3 p, Glaze *o) {
    float x = p.x, y = p.y, ax = fabsf(x), s = x > 0 ? 1 : -1, w = v->fine;
    int m = v->man, close_up = w < 0.12f;
#define COV(d) clampf(0.5f - (d) / w, 0, 1)
    if (p.z < 0.8f) return;
    u32 deep = blendc(v->skin, HEX(0x6a2430), 0.60f), line_ = blendc(v->skin, HEX(0x24141f), 0.86f), hair_ = blendc(v->hair, HEX(0x241a2c), 0.38f);
    /* warmth on the cheeks, the shadow of a beard that was shaved */
    if (!m) lay(o, blendc(v->skin, HEX(0xe04848), 0.6f), 0.30f * expf(-((ax - 3.0f) * (ax - 3.0f) / 1.7f + (y + 2.3f) * (y + 2.3f) / 0.9f)));
    else if (!v->beard) lay(o, blendc(blendc(v->skin, v->hair, 0.35f), HEX(0x3c3a4c), 0.45f), 0.26f * ramp01(-0.2f, 1.3f, beard_in(v, ax, y)) );
    lay(o, blendc(v->skin, HEX(0xd84c44), 0.5f), 0.16f * expf(-(x * x / 0.8f + (y + 2.1f) * (y + 2.1f) / 0.8f)));
    /* the eye */
    if (y > -1.9f && y < 3.8f) {
    float ex = 2.12f * v->set, ew = m ? 1.18f : 1.30f, small_ = close_up ? 1 : 1.42f, hu = (m ? 0.52f : 0.74f) * small_, hl = (m ? 0.36f : 0.44f) * small_;
    if (v->mood == 1) { hu *= 0.82f; hl *= 0.85f; }
    float U = (ax - ex) / ew, y0 = -0.42f + v->tilt * U * 0.22f, au = fminf(fabsf(U), 1), up = hu * powf(fmaxf(0, 1 - powf(au, 2.3f)), 0.75f) * (1 - 0.10f * U), lo = hl * fmaxf(0, 1 - au * au);
    u32 lash = m ? blendc(line_, HEX(0x20141c), 0.4f) : HEX(0x20121c);
    lay(o, deep, 0.20f * expf(-((ax - ex) * (ax - ex) / 1.9f + (y - y0 - hu) * (y - y0 - hu) / 0.35f)));                /* the lid */
    if (v->mood == 2) {
        float c = y0 - hl * 0.55f * (1 - au * au), th = close_up ? 0.09f : 0.20f;
        if (fabsf(U) < 1.1f) lay(o, lash, 0.92f * COV(fabsf(y - c) - th) * ramp01(1.1f, 0.95f, fabsf(U)));
    } else {
        float in = COV(fmaxf(fmaxf(y - y0 - up, y0 - lo - y), (fabsf(U) - 1) * ew));
        if (in > 0) {
            lay(o, HEX(0xf1ebea), in);
            lay(o, HEX(0x8e7a92), in * (close_up ? 0.55f : 0.15f) * clampf(1 - (y0 + up - y) / 0.42f, 0, 1));
            lay(o, HEX(0xd08a86), in * 0.5f * ramp01(-0.72f, -1.0f, U));
            float ir = (m ? 0.60f : 0.72f) * (close_up ? 1 : 0.95f), dx = x - s * ex - v->gaze, dy = y - (y0 + (hu - hl) * 0.42f), r = hypotf(dx, dy);
            u32 ic = blendc(v->iris, HEX(0xfff2c8), 0.35f * clampf(-dy / ir, 0, 1)); ic = blendc(ic, HEX(0x140c1c), 0.55f * clampf(dy / ir, 0, 1));
            lay(o, blendc(v->iris, HEX(0x140c1c), 0.72f), in * COV(r - ir)); lay(o, ic, in * COV(r - ir * (close_up ? 0.86f : 0.74f)));
            lay(o, HEX(0x120a16), in * COV(r - ir * 0.42f));
            if (close_up) { lay(o, HEX(0xffffff), in * 0.95f * COV(hypotf(dx + ir * 0.36f, dy - ir * 0.40f) - ir * 0.22f)); lay(o, HEX(0xffffff), in * 0.35f * COV(hypotf(dx - ir * 0.34f, dy + ir * 0.44f) - ir * 0.15f)); }
            else lay(o, HEX(0xffffff), in * 0.7f * COV(hypotf(dx + ir * 0.5f, dy - ir * 0.3f) - 0.20f));
        }
        float th = (m ? 0.085f : 0.12f) * (close_up ? 1 : 2.3f) * (0.65f + 0.35f * clampf(U + 1, 0, 1.4f));
        if (U > -1.06f && U < 1.02f) lay(o, lash, 0.94f * COV(fabsf(y - y0 - up) - th));
        if (!m && U > 0.80f && U < 1.32f) lay(o, lash, 0.9f * COV(fabsf(y - y0 - (U - 0.86f) * 0.62f) - 0.10f * (1.34f - U) / 0.5f - (close_up ? 0 : 0.08f)));
        if (fabsf(U) < 1) lay(o, deep, (close_up ? 0.55f : 0.35f) * COV(fabsf(y - y0 + lo) - 0.05f));
        if (close_up && fabsf(U) < 1.05f) lay(o, deep, 0.50f * COV(fabsf(y - y0 - up * 0.9f - (m ? 0.24f : 0.32f)) - 0.035f) * (1 - 0.5f * au));
    }
    /* brows: strong at the nose, thin at the temple */
    float bu = (ax - 0.85f) / (m ? 2.75f : 2.65f), arch = v->mood == 1 ? -0.42f + 0.95f * bu : v->mood == 2 ? 0.10f - 0.12f * bu : 0.55f * sinf(clampf(bu, 0, 1) * 2.5f) - 0.12f, by = (m ? 0.72f : 1.05f) + v->brow * 0.18f + arch * (m ? 0.52f : 0.62f);
    if (bu > -0.06f && bu < 1.04f) {
        float th = (m ? 0.30f : 0.165f) * (close_up ? 1 : 1.4f) * (bu < 0.25f ? 0.80f + 0.8f * bu : 1 - 0.82f * (bu - 0.25f) / 0.75f), hairs = close_up ? 0.05f * sinf((x * s + y * 0.8f) * 26) : 0;
        lay(o, close_up ? hair_ : blendc(hair_, HEX(0x20141c), 0.35f), 0.92f * COV(fabsf(y - by) - th - hairs) * ramp01(-0.06f, 0.06f, bu) * ramp01(1.04f, 0.92f, bu));
    }
    }
    if (y < -1.8f && y > -5.6f) {
    /* under the nose */
    float tip = -2.15f * v->nose;
    if (close_up) { float nx = (ax - 0.40f * v->wing) / 0.24f, ny = (y - tip + 0.46f) / 0.12f; lay(o, blendc(deep, HEX(0x200c14), 0.6f), 0.75f * clampf(1.6f - (nx * nx + ny * ny), 0, 1)); }
    else lay(o, deep, 0.55f * COV(fmaxf(ax - 0.75f, fabsf(y - tip + 0.52f) - 0.16f)));
    /* the mouth */
    float mw = (m ? 1.50f : 1.28f) * v->mouth, mu = ax / mw, my = -4.05f + 0.10f * mu * mu - 0.05f * cosf(ax * 4), red = v->lips ? 0.82f : m ? 0.34f : 0.58f;
    u32 lip = blendc(v->skin, v->lips ? HEX(0xb01c3c) : m ? HEX(0x9c3c3c) : HEX(0xc4404c), m ? 0.55f : 0.72f);
    if (mu < 1.1f) {
        float open = v->mood == 1 ? 0.62f * sqrtf(fmaxf(0, 1 - mu * mu)) : 0, cl = fmaxf(0, 1 - mu), ut = (m ? 0.24f : 0.33f) * powf(cl, 0.6f) * (1 - 0.22f * expf(-ax * ax / 0.05f)), lt = (m ? 0.40f : 0.46f) * powf(fmaxf(0, 1 - mu * mu), 0.6f);
        lay(o, blendc(lip, HEX(0x50142c), 0.18f), red * COV(fmaxf(my + open * 0.4f - y, y - my - open * 0.4f - ut)));
        lay(o, lip, red * COV(fmaxf(y - my + open * 0.6f, my - open * 0.6f - lt - y)));
        if (!m || close_up) lay(o, blendc(lip, HEX(0xffe8e0), 0.6f), 0.35f * red * COV(hypotf((x + 0.15f) / 2.4f, y - my + open * 0.6f + lt * 0.45f) - 0.10f));
        if (open > 0.05f) { float in = COV(fmaxf(y - my - open * 0.4f, my - open * 0.6f - y)); lay(o, HEX(0x4a1420), in); lay(o, HEX(0xf2ece6), in * COV(my + open * 0.4f - 0.26f - y)); }
        else lay(o, blendc(deep, HEX(0x2a0c18), 0.62f), (m ? 0.88f : 0.8f) * COV(fabsf(y - my) - (close_up ? 0.05f : 0.13f)) * ramp01(1.1f, 0.9f, mu));
    }
    }
    /* years */
    if (v->old && close_up) {
        float ex = 2.12f * v->set, ew = 1.18f, y0 = -0.42f;
        float f = 1.05f + (-2.4f - y) * 0.42f; if (y < -2.4f && y > -3.9f) lay(o, deep, 0.42f * COV(fabsf(ax - f) - 0.05f));
        for (int i = 0; i < 3; i++) if (ax < 2.6f - i * 0.3f) lay(o, deep, 0.30f * COV(fabsf(y - 2.3f - i * 0.62f - 0.12f * cosf(ax * 1.6f)) - 0.035f));
        for (int i = -1; i < 2; i++) { float q = ax - ex - ew - 0.25f; if (q > 0 && q < 0.8f) lay(o, deep, 0.35f * COV(fabsf(y - y0 - i * (0.12f + q * 0.35f)) - 0.03f)); }
    }
#undef COV
}
static void visage(Easel *e, const Frame *F, const Visage *v) {
    int x0, y0, x1, y1, fine = v->fine < 0.12f;
    float r = v->longb && v->beard ? 11.5f : 8.4f;
    if (!span(e, F->o.x - 7.2f, F->o.y - r, F->o.x + 7.2f, F->o.y + 7.6f, &x0, &y0, &x1, &y1)) return;
    V3 d = v3(-F->r.z, -F->u.z, -F->f.z);               /* into the picture, as the head sees it */
    /* first every fourth spot, all the way from the front; the ones between start just before their neighbours */
    int gw = (x1 - x0) / 4 + 2, gh = (y1 - y0) / 4 + 2;
    float *grid = malloc(sizeof(float) * (size_t)(gw * gh)), t0 = v->longb && v->beard ? -11.5f : -9.2f;
    if (!grid) return;
    for (int j = 0; j < gh; j++) for (int i = 0; i < gw; i++) {
        float a = UX(e, x0 + i * 4) - F->o.x, b = UY(e, y0 + j * 4) - F->o.y, t = t0, h = 1;
        V3 q = v3(a * F->r.x + b * F->r.y, a * F->u.x + b * F->u.y, a * F->f.x + b * F->f.y);
        for (int n = 0; n < 24 && t < 6; n++) { h = head_dist(v, vmad(q, d, t)); if (h < 0.05f) break; t += h * 0.95f; }
        grid[j * gw + i] = h < 0.2f ? t : 99;
    }
    float step_ = 4 / e->k;
    EACH(e) {
        int gi = (x - x0) / 4, gj = (y - y0) / 4;
        float *g4 = grid + gj * gw + gi, near_t = fminf(fminf(g4[0], g4[1]), fminf(g4[gw], g4[gw + 1])), far_t = fmaxf(fmaxf(g4[0], g4[1]), fmaxf(g4[gw], g4[gw + 1]));
        if (near_t > 50) continue;
        float a = UX(e, x) - F->o.x, b = UY(e, y) - F->o.y, t = near_t - step_ * (far_t > 50 || far_t - near_t > step_ * 3 ? 3 : 0.6f), h = 1;
        V3 q = v3(a * F->r.x + b * F->r.y, a * F->u.x + b * F->u.y, a * F->f.x + b * F->f.y), p = q;
        for (int i = 0; i < 16 && t < 6; i++) { p = vmad(q, d, t); h = head_dist(v, p); if (h < (fine ? 0.02f : 0.06f)) break; t += h * 0.95f; }
        if (h > 0.10f || p.y > 6.9f) continue;
        size_t i = (size_t)y * EP + (size_t)x;
        if (e->id[i] && e->z[i] >= (F->o.z - t) * e->zk + e->z0) continue;
        float g = fine ? 0.05f : 0.12f, na = head_dist(v, v3(p.x + g, p.y - g, p.z - g)), nb = head_dist(v, v3(p.x - g, p.y - g, p.z + g)), nc = head_dist(v, v3(p.x - g, p.y + g, p.z - g)), nd = head_dist(v, v3(p.x + g, p.y + g, p.z + g));
        V3 n = vnorm(v3(na - nb - nc + nd, -na - nb + nc + nd, -na + nb - nc + nd));
        int hairy = v->beard && p.z > -1.5f && (beard_in(v, fabsf(p.x), p.y) > 0.05f * sinf(p.x * 9 + p.y * 5) || p.y < -6.9f);
        float add = hairy && fine ? 0.10f * sinf(p.x * 15 + sinf(p.y * 2.2f) * 1.6f) : 0;
        put(e, x, y, F->o.z - t, vnorm(v3(F->r.x * n.x + F->u.x * n.y + F->f.x * n.z, F->r.y * n.x + F->u.y * n.y + F->f.y * n.z, F->r.z * n.x + F->u.z * n.y + F->f.z * n.z)), hairy ? MT_HAIR : MT_SKIN, add);
        Glaze o = {0, 0, 0, 0};
        visage_paint(v, p, &o);
        if (hairy) o.a = p.y > -5.0f && fabsf(p.x) < 1.6f ? o.a : 0;
        e->over[i] = (u32)(o.a * 255) << 24 | (rgbf(o.r, o.g, o.b) & 0xFFFFFF);
    }
    free(grid);
}
#endif
