/* The heads of toon.h: face, eyes, mouth and hair. The face is seen a little
 * from the side, turned to the right. */
#ifndef VW_TOONFACE_H
#define VW_TOONFACE_H

/* points that a trait moves: everything beside the middle of the face wider or narrower */
static void widened(float *q, int n, float k) { for (int i = 0; i < n; i++) if (q[i * 2 + 1] > 170) q[i * 2] = 210 + (q[i * 2] - 210) * (1 + (k - 1) * clampf((q[i * 2 + 1] - 170) / 40, 0, 1)); }
static int face_shape(const Toon *t, float *q) {
    static const float M[] = {244, 92, 253, 122, 251, 146, 256, 166, 252, 188, 245, 211, 233, 232, 219, 242, 219, 242, 202, 242, 202, 242, 183, 233, 161, 213, 161, 213, 152, 188, 149, 160, 146, 120, 166, 84, 208, 70};
    static const float W[] = {243, 94, 251, 124, 248, 146, 252, 164, 248, 186, 237, 209, 224, 226, 214, 232, 206, 231, 188, 219, 169, 199, 159, 178, 155, 156, 151, 120, 170, 86, 208, 72};
    const float *s = t->man ? M : W;
    int n = t->man ? N2(M) : N2(W);
    memcpy(q, s, sizeof(float) * 2 * (size_t)n);
    widened(q, n, t->jaw);
    return n;
}
/* one eye: x, y its middle, w half its width, h half its height, in: which side the nose is on */
static void toon_eye(const Toon *t, float x, float y, float w, float h, float in) {
    int m = t->man;
    u32 lash = t->old ? HEX(0x4a4050) : blendc(t->hairink, HEX(0x1a1020), 0.7f);
    float up = m ? 0.04f : 0.16f;                       /* how far the outer corner is lifted */
#define X(u) (x + in * (u) * w)
#define Y(v) (y + (v) * h)
    if (t->shut) {                                      /* a curve of lashes */
        float l[] = {X(-1.08f), Y(0.10f - up), X(-0.5f), Y(0.52f), X(0.1f), Y(0.62f), X(0.9f), Y(0.36f)};
        ink_(l, 4, m ? 3.6f : 4.6f, 0.5f, 0.15f, flat(lash));
        if (!m) for (int i = 0; i < 2; i++) { float a[] = {X(-0.95f + i * 0.25f), Y(0.12f + i * 0.2f), X(-1.32f + i * 0.2f), Y(0.36f + i * 0.28f)}; ink_(a, 2, 2.6f, 0.8f, 0.05f, flat(lash)); }
        return;
    }
    float lid = t->mood == TM_GRIM ? 0.16f : t->mood == TM_WARM ? 0.04f : 0, low = t->mood == TM_WARM ? 0.20f : 0;
    float e[] = {X(-1), Y(-up), X(-1), Y(-up), X(-0.62f), Y(-0.72f + lid * 0.4f), X(-0.05f), Y(-1 + lid), X(0.55f), Y(-0.72f + lid * 1.5f), X(1), Y(0.34f), X(1), Y(0.34f), X(0.52f), Y(0.74f - low), X(-0.05f), Y(0.88f - low), X(-0.62f), Y(0.62f - low)};
    fill_(e, N2(e), flat(HEX(0xfbf7f4)));
    inside_(e, N2(e));
    float ix = X(m ? 0.10f : 0.06f) + 0.8f, iy = Y(-0.06f), rx = m ? h * 0.86f : h * 0.80f, ry = m ? h * 0.98f : h * 0.96f;
    if (w < 15) rx *= 0.86f;                            /* the far one is seen more from the side */
    oval(ix, iy, rx, ry, flat(blendc(t->iris, HEX(0x140c28), 0.72f)), 0);
    oval(ix, iy + 0.4f, rx - 1.5f, ry - 1.5f, fade(blendc(t->iris, HEX(0x140c28), 0.50f), blendc(t->iris, HEX(0xffffff), 0.30f), ix, iy - ry * 0.7f, ix, iy + ry * 0.9f), 0);
    oval(ix, iy + ry * 0.52f, rx * 0.56f, ry * 0.30f, thin(blendc(t->iris, HEX(0xffffff), 0.62f), 0.75f), 0);
    oval(ix, iy - ry * 0.05f, rx * 0.44f, ry * 0.48f, flat(HEX(0x140e20)), 0);
    {   /* the lid's shadow over the ball */
        float s[] = {X(-1.1f), Y(-1.3f), X(1.1f), Y(-1.3f), X(1.1f), Y(0.1f), X(0.5f), Y(-0.42f + lid), X(-0.1f), Y(-0.62f + lid), X(-0.7f), Y(-0.36f), X(-1.1f), Y(0)};
        fill_(s, N2(s), thin(HEX(0x3c2450), 0.42f));
    }
    oval(ix - rx * 0.36f, iy - ry * 0.42f, rx * 0.31f, ry * 0.29f, flat(HEX(0xffffff)), 0);
    oval(ix + rx * 0.40f, iy + ry * 0.36f, rx * 0.15f, ry * 0.14f, thin(HEX(0xffffff), 0.9f), 0);
    anywhere();
    /* the upper line, thickest outside, ending in a flick */
    float u[] = {X(-1.22f), Y(-up * 1.6f - (m ? 0.02f : 0.26f)), X(-0.98f), Y(-up - 0.10f), X(-0.60f), Y(-0.76f + lid * 0.4f), X(-0.05f), Y(-1.04f + lid), X(0.56f), Y(-0.75f + lid * 1.5f), X(1.02f), Y(0.30f)};
    ink_(u, 6, m ? 4.2f : 5.6f, m ? 0.5f : 0.3f, 0.12f, flat(lash));
    if (!m) { float a[] = {X(-0.86f), Y(-0.48f), X(-1.34f), Y(-0.72f)}, b[] = {X(-0.66f), Y(-0.76f), X(-1.06f), Y(-1.12f)}; ink_(a, 2, 3.0f, 0.9f, 0.05f, flat(lash)); ink_(b, 2, 2.6f, 0.9f, 0.05f, flat(lash)); }
    float d[] = {X(-0.86f), Y(0.36f - low), X(-0.40f), Y(0.80f - low), X(0.2f), Y(0.90f - low), X(0.62f), Y(0.70f - low)};
    ink_(d, 4, m ? 1.8f : 1.7f, 0.3f, 0.1f, thin(blendc(lash, t->skin2, 0.35f), 0.9f));
    float c[] = {X(-0.86f), Y(-0.98f), X(-0.2f), Y(-1.42f), X(0.55f), Y(-1.10f)};
    ink_(c, 3, 1.8f, 0.05f, 0.05f, thin(t->skin2, 0.85f));
    if (t->old) { float g[] = {X(-0.7f), Y(1.30f), X(0), Y(1.62f), X(0.7f), Y(1.35f)}; ink_(g, 3, 1.8f, 0.05f, 0.05f, thin(t->skin2, 0.9f)); for (int i = 0; i < 2 && w > 15; i++) { float r[] = {X(-1.30f), Y(0.1f + i * 0.5f), X(-1.72f), Y(-0.05f + i * 0.8f)}; ink_(r, 2, 1.6f, 0.3f, 0.05f, thin(t->skin2, 0.6f)); } }
#undef X
#undef Y
}
static void toon_brow(const Toon *t, float x, float y, float w, float in) {
    float d = (t->mood == TM_GRIM ? 5.5f : t->mood == TM_WARM ? -2.5f : t->man ? 2.2f : 0) + t->brow, a = t->mood == TM_WARM ? 1.5f : 0, k = t->man ? 1 : 0.62f;
#define X(u) (x + in * (u) * w)
    float q[] = {X(1), y + d - 3.4f * k, X(1.02f), y + d + 3.4f * k, X(1.02f), y + d + 3.4f * k, X(0.2f), y - 2 - a + d * 0.35f + 3.2f * k, X(-0.45f), y - 6 - a + 2.6f * k, X(-1.12f), y - 0.5f, X(-1.12f), y - 0.5f, X(-0.5f), y - 7 - a - 1.8f * k, X(0.2f), y - 3.4f - a + d * 0.35f - 3.4f * k};
#undef X
    fill_(q, N2(q), flat(t->old ? t->hair : blendc(t->hair1, t->hairink, 0.55f)));
    if (t->old) inked(&pen, 1, 1.2f, 1, 1, flat(t->hairink));
}
static void toon_nose(const Toon *t) {
    if (t->man) {
        FILL(thin(t->skin1, 0.9f), 236, 143, 232, 160, 233, 170, 243, 185, 239, 193, 228, 196, 223, 192, 232, 190, 233, 184, 228, 168, 227, 152);
        LINE(t->skin2, 2.6f, 236, 158, 239, 172, 246, 186, 240, 193, 233, 194);
        LINE(t->skin2, 2.2f, 222, 189, 220, 194, 225, 196);
    } else {
        FILL(thin(t->skin1, 0.8f), 237, 180, 240, 186, 234, 191, 226, 191, 231, 187);
        LINE(t->skin2, 2.1f, 237, 172, 241.5f, 184, 236, 189.5f);
        LINE(t->skin2, 1.8f, 225, 188, 228, 191, 231, 190);
        oval(236, 180, 1.7f, 2.2f, thin(HEX(0xffffff), 0.55f), 0);
    }
}
static void toon_mouth(const Toon *t) {
    int m = t->man;
    float x = m ? 219 : 218, y = m ? 211 : 204, w = m ? 19 : 14.5f, up = t->mood == TM_WARM ? 3.6f : t->mood == TM_GRIM ? -2.2f : 1.3f, o = t->open * (m ? 5.0f : 4.6f);
    u32 dark = blendc(t->skin2, HEX(0x4a1424), 0.75f);
#define L(u, v) x + (u) * w, y + (v)
    if (t->open) {
        float c[] = {L(-0.86f, -up * 0.8f), L(-0.86f, -up * 0.8f), L(-0.3f, -1.6f), L(0.25f, -1.8f), L(0.82f, -up * 0.7f), L(0.82f, -up * 0.7f), L(0.5f, o * 1.25f), L(-0.05f, o * 1.75f), L(-0.55f, o * 1.2f)};
        if (!m) { float l[] = {L(-1.0f, -up * 0.8f), L(-0.35f, -4.6f), L(0.08f, -3.6f), L(0.42f, -4.8f), L(0.95f, -up * 0.7f), L(0.62f, o * 1.4f + 2), L(0, o * 1.8f + 4.2f), L(-0.66f, o * 1.4f + 2)}; fill_(l, N2(l), flat(t->lip)); }
        fill_(c, N2(c), flat(HEX(0x5c1626)));
        inside_(c, N2(c));
        oval(x, y + o * 1.75f, w * 0.52f, o * 0.72f, flat(HEX(0xd8606c)), 0);
        float th[] = {L(-1, -6), L(1, -6), L(0.8f, 1.2f), L(0.1f, 2.4f), L(-0.7f, 1.6f)};
        fill_(th, N2(th), flat(HEX(0xfffaf4)));
        anywhere();
        curved(&pen, c, N2(c), 1); inked(&pen, 1, m ? 2.2f : 1.7f, 1, 1, flat(dark));
    } else {
        if (!m) {
            float u[] = {L(-1.02f, -up), L(-1.02f, -up), L(-0.40f, -4.4f), L(-0.02f, -3.0f), L(0.36f, -4.6f), L(0.98f, -up), L(0.98f, -up), L(0.4f, 0.4f), L(-0.3f, 0.6f)};
            float d[] = {L(-0.92f, -up * 0.8f), L(-0.3f, 0.4f), L(0.4f, 0.3f), L(0.9f, -up * 0.8f), L(0.55f, 4.6f), L(0.02f, 6.2f), L(-0.5f, 4.8f)};
            fill_(d, N2(d), flat(t->lip)); fill_(u, N2(u), flat(blendc(t->lip, HEX(0x6a1c34), 0.34f)));
            oval(x + 3, y + 3.4f, 3.4f, 0.9f, thin(HEX(0xffffff), 0.38f), 0);
        }
        float l[] = {L(-1.12f, -up - 0.6f), L(-0.45f, 0.5f), L(0.1f, m ? 0.4f : 0), L(0.5f, 0.3f), L(1.06f, -up - 0.4f)};
        ink_(l, 5, m ? 3.0f : 2.2f, 0.35f, 0.25f, flat(dark));
    }
    if (m) { float s[] = {L(-0.36f, 9.0f + o * 1.3f), L(0.05f, 10.4f + o * 1.3f), L(0.45f, 8.8f + o * 1.3f)}; ink_(s, 3, 2.4f, 0.05f, 0.05f, thin(t->skin2, 0.8f)); }
    if (t->mood == TM_WARM) { float s[] = {L(-1.26f, -up - 5), L(-1.36f, -up - 0.5f), L(-1.20f, -up + 3)}; ink_(s, 3, 1.8f, 0.05f, 0.05f, thin(t->skin2, 0.8f)); }
#undef L
}
static void toon_beard(const Toon *t) {
    if (hairdo(&t->k) == 1) {                           /* down to the chest */
        static const float B1[] = {147, 172, 156, 196, 176, 208, 190, 200, 206, 197, 218, 200, 232, 197, 244, 202, 254, 186, 255, 202, 252, 236, 246, 268, 236, 300, 222, 336, 222, 336, 214, 318, 206, 338, 206, 338, 190, 312, 172, 280, 156, 246, 148, 210};
        shape_(B1, N2(B1), fade(t->hair, t->hair1, 190, 200, 214, 330));
        inside_(B1, N2(B1));
        FILL(thin(t->hair1, 0.8f), 256, 190, 262, 260, 232, 340, 226, 300, 238, 260, 244, 222);
        FILL(thin(t->hair1, 0.7f), 150, 196, 176, 250, 200, 300, 206, 340, 170, 300, 146, 240);
        anywhere();
        LINE(t->hairink, 2.0f, 172, 232, 184, 268, 200, 300); LINE(t->hairink, 2.0f, 204, 236, 210, 276, 214, 312); LINE(t->hairink, 2.0f, 240, 230, 236, 262, 226, 296);
        LINE(t->hair2, 3.0f, 190, 226, 196, 252, 206, 280); LINE(t->hair2, 2.4f, 224, 230, 224, 254, 220, 280);
    } else {                                            /* trimmed close along the jaw */
        static const float B2[] = {147, 160, 156, 182, 170, 204, 190, 208, 198, 199, 219, 201, 238, 198, 246, 204, 254, 184, 254, 200, 247, 222, 236, 242, 222, 252, 200, 252, 178, 242, 158, 222, 149, 194};
        shape_(B2, N2(B2), flat(t->hair1));
        inside_(B2, N2(B2));
        FILL(flat(t->hair), 150, 170, 164, 200, 186, 214, 204, 214, 214, 240, 196, 246, 172, 232, 152, 206);
        anywhere();
        LINE(t->hairink, 1.8f, 168, 214, 176, 226, 188, 234); LINE(t->hairink, 1.8f, 190, 226, 200, 238, 212, 242); LINE(t->hair2, 2.2f, 160, 200, 168, 214, 180, 222);
    }
    /* the mouth's own window in it, and a moustache over it */
    oval(219, 212 + t->open * 2.5f, 15.5f, 7.0f + t->open * 4, flat(t->skin1), 0);
    toon_mouth(t);
    SHAPE(flat(t->hair), 220, 197, 232, 198, 243, 206, 246, 216, 246, 216, 236, 210, 221, 206, 204, 211, 192, 219, 192, 219, 196, 206, 208, 198);
    LINE(t->hairink, 1.6f, 204, 205, 212, 201, 219, 201); LINE(t->hairink, 1.6f, 238, 206, 230, 202, 224, 201);
}
static void toon_face(const Toon *t) {
    float q[60];
    int n = face_shape(t, q);
    line_col = t->skin2; line_w = 2.8f;
    if (t->man || hairdo(&t->k) != 0) {                 /* the near ear */
        SHAPE(flat(t->skin), 156, 150, 148, 142, 139, 144, 136, 156, 141, 172, 149, 184, 156, 182);
        LINE(t->skin2, 2, 152, 152, 145, 150, 144, 158, 149, 166, 148, 174);
        FILL(thin(t->skin1, 0.8f), 156, 156, 149, 158, 151, 170, 150, 182, 156, 180);
    }
    shape_(q, n, flat(t->skin));
    inside_(q, n);
    /* one shadow, from the light that comes over the near shoulder: along the far side, under the brow and under the hair */
    FILL(flat(t->skin1), 262, 90, 262, 250, 212, 250, 222, 238, 236, 224, 243, 206, 246, 188, 249, 166, 245, 146, 246, 120, 240, 96);
    FILL(flat(t->skin1), 140, 78, 262, 78, 258, 112, 240, 108, 216, 114, 190, 112, 168, 122, 160, 150, 158, 176, 146, 176);
    if (t->man) {
        FILL(thin(t->skin1, 0.75f), 146, 178, 160, 186, 178, 206, 184, 226, 196, 236, 186, 244, 156, 220);        /* under the cheekbone, down the jaw */
        FILL(thin(t->skin1, 0.65f), 214, 146, 226, 147, 224, 152, 210, 151);
    }
    soft(183, t->man ? 188 : 184, 17, 9, t->blush, t->man ? 0.22f : 0.50f); soft(243, t->man ? 184 : 181, 9, 7, t->blush, t->man ? 0.18f : 0.45f);
    if (!t->man) { LINE(blendc(t->blush, t->skin2, 0.3f), 1.5f, 176, 185, 180, 180); LINE(blendc(t->blush, t->skin2, 0.3f), 1.5f, 184, 185, 188, 180); }
    if (t->old) { LINE(t->skin2, 1.8f, 196, 124, 216, 120, 236, 124); LINE(t->skin2, 1.8f, 200, 113, 218, 110, 234, 113); if (t->man) LINE(t->skin2, 2.2f, 196, 184, 190, 194, 192, 204); }
    if (t->who == N_CAPTAIN) { LINE(blendc(t->skin2, HEX(0xc05050), 0.4f), 2.6f, 172, 176, 180, 190, 184, 200); }       /* she held a door once */
    if (t->who == N_JOSS || t->who == N_STABLE) for (int i = 0; i < 6; i++) { static const float f[6][2] = {{190, 180}, {197, 184}, {204, 179}, {232, 177}, {240, 180}, {184, 176}}; oval(f[i][0], f[i][1], 1.3f, 1.2f, thin(t->skin2, 0.55f), 0); }
    anywhere();
    if (t->man) LINE(t->skin2, 1.8f, 212, 233, 215, 236, 214, 240);
    float ey = t->man ? 159 : 160;
    toon_eye(t, 188, ey, (t->man ? 18.0f : 18.5f) * t->eye, (t->man ? 9.6f : 14.0f) * t->eye, 1);
    toon_eye(t, t->man ? 238.5f : 237.5f, ey - 0.5f, (t->man ? 11.5f : 11.0f) * t->eye, (t->man ? 9.2f : 13.4f) * t->eye, -1);
    toon_nose(t);
    if (bearded(&t->k)) toon_beard(t); else toon_mouth(t);
}

/* ---------- hair ---------- */
/* a lock: from a root to a tip, bent to one side, thick in the middle */
static void lock(const Toon *t, float x0, float y0, float x1, float y1, float bow, float w, Paint p) {
    float dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy), nx = -dy / l, ny = dx / l, mx = (x0 + x1) / 2 + nx * bow, my = (y0 + y1) / 2 + ny * bow;
    float q[] = {x0 - nx * w * 0.42f, y0 - ny * w * 0.42f, mx - nx * w * 0.5f, my - ny * w * 0.5f, x1, y1, x1, y1, mx + nx * w * 0.5f, my + ny * w * 0.5f, x0 + nx * w * 0.42f, y0 + ny * w * 0.42f};
    (void)t;
    shape_(q, N2(q), p);
}
static void gleam(const Toon *t, const float *q, int n, float w) { ink_(q, n, w, 0.05f, 0.05f, thin(t->hair2, 0.9f)); }
#define GLEAM(w, ...) do { static const float q_[] = {__VA_ARGS__}; gleam(t, q_, N2(q_), w); } while (0)
/* behind the head and shoulders */
static void toon_hair_back(const Toon *t) {
    line_col = t->hairink; line_w = 2.6f;
    Paint p = fade(t->hair1, blendc(t->hair1, t->hairink, 0.35f), 180, 120, 170, 330);
    int d = hairdo(&t->k);
    if (t->man) {
        if (d == 1) { SHAPE(p, 150, 100, 132, 150, 122, 200, 112, 250, 112, 250, 134, 246, 150, 262, 150, 262, 172, 240, 196, 220, 240, 180, 250, 120, 210, 80); }
        else if (d == 2) { SHAPE(p, 150, 90, 130, 140, 126, 186, 116, 214, 116, 214, 138, 206, 146, 222, 146, 222, 164, 200, 200, 150); }
        return;
    }
    if (d == 0) SHAPE(p, 158, 70, 132, 104, 122, 150, 124, 196, 138, 226, 138, 226, 164, 224, 196, 210, 240, 214, 262, 206, 262, 206, 268, 160, 258, 104, 220, 66);
    else if (d == 1) SHAPE(p, 158, 70, 128, 104, 114, 160, 108, 220, 94, 280, 86, 340, 96, 396, 96, 396, 130, 372, 170, 330, 220, 300, 262, 300, 282, 330, 282, 330, 284, 270, 274, 210, 268, 150, 256, 96, 216, 64);
    else SHAPE(p, 170, 60, 134, 84, 112, 118, 108, 156, 94, 186, 84, 216, 90, 248, 78, 276, 62, 290, 62, 290, 92, 296, 112, 282, 112, 282, 110, 304, 98, 322, 98, 322, 132, 316, 152, 294, 176, 270, 240, 264, 262, 286, 290, 302, 312, 298, 312, 298, 296, 286, 294, 262, 294, 262, 306, 270, 322, 268, 322, 268, 302, 246, 296, 212, 288, 186, 282, 150, 268, 108, 238, 66);
}
/* over the face; hat: only what shows under a brim */
static void toon_hair_front(const Toon *t, int hat) {
    line_col = t->hairink; line_w = 2.6f;
    Paint p = fade(t->hair, t->hair1, 190, 90, 180, 200), top = fade(t->hair, t->hair1, 180, 50, 214, 130);
    int d = hairdo(&t->k);
    if (t->man) {
        if (d == 1) {                                   /* long, swept back off the face, one strand loose */
            SHAPE(p, 176, 76, 150, 96, 138, 130, 134, 170, 122, 210, 110, 254, 110, 254, 132, 238, 146, 210, 152, 176, 154, 146, 164, 116, 186, 96);
            if (!hat) SHAPE(top, 150, 122, 152, 84, 176, 56, 212, 46, 244, 60, 258, 90, 256, 124, 256, 124, 246, 104, 232, 94, 212, 92, 190, 98, 170, 110, 156, 142, 156, 142);
            GLEAM(5, 160, 98, 176, 76, 200, 64); GLEAM(3, 144, 150, 142, 176, 134, 204);
            LINE(t->hairink, 2, 166, 108, 184, 84, 212, 72); LINE(t->hairink, 2, 200, 94, 220, 78, 240, 82); LINE(t->hairink, 1.8f, 146, 140, 144, 176, 132, 214);
            lock(t, 238, 96, 258, 148, -8, 7, flat(t->hair));
        } else if (d == 2) {                            /* thick and windblown */
            if (!hat) {
                lock(t, 186, 52, 150, 34, -7, 20, top); lock(t, 206, 48, 184, 20, -8, 20, top); lock(t, 230, 50, 226, 20, -7, 18, top); lock(t, 160, 78, 126, 74, -8, 20, top);
                SHAPE(top, 154, 164, 144, 140, 138, 112, 146, 78, 170, 52, 204, 40, 238, 43, 262, 60, 274, 88, 270, 122, 270, 122, 260, 106, 250, 97, 248, 128, 248, 128, 238, 112, 228, 102, 214, 132, 214, 132, 208, 116, 200, 107, 180, 140, 180, 140, 179, 122, 170, 116, 164, 142, 160, 170);
                GLEAM(6, 156, 98, 172, 74, 198, 60); GLEAM(4, 222, 62, 240, 66, 256, 80);
                LINE(t->hairink, 2.2f, 200, 107, 200, 88, 210, 70); LINE(t->hairink, 2.2f, 228, 102, 226, 84, 232, 68); LINE(t->hairink, 2.2f, 250, 97, 250, 84, 246, 72); LINE(t->hairink, 2, 170, 116, 170, 98, 180, 78);
            } else { lock(t, 160, 100, 138, 178, 6, 20, p); lock(t, 158, 104, 126, 156, 4, 14, p); lock(t, 196, 98, 178, 134, 6, 15, p); lock(t, 214, 98, 206, 130, 5, 13, p); lock(t, 246, 100, 262, 140, -5, 11, p); }
            lock(t, 154, 120, 156, 180, 4, 11, p);
        } else {                                        /* short at the sides, brushed up and over in front */
            SHAPE(flat(t->hair1), 160, 84, 146, 108, 142, 140, 148, 150, 154, 178, 154, 178, 160, 160, 160, 138, 168, 112);
            if (!hat) {
                SHAPE(top, 148, 122, 146, 92, 160, 64, 160, 64, 166, 52, 190, 40, 220, 36, 252, 42, 272, 58, 272, 58, 262, 66, 264, 84, 256, 108, 256, 108, 250, 98, 234, 92, 212, 96, 194, 106, 176, 104, 162, 116, 158, 134);
                GLEAM(6, 166, 80, 186, 62, 214, 54); GLEAM(4, 214, 74, 232, 66, 252, 68);
                LINE(t->hairink, 2.2f, 176, 104, 186, 82, 214, 66); LINE(t->hairink, 2.2f, 196, 104, 212, 86, 240, 76); LINE(t->hairink, 2.2f, 222, 93, 236, 84, 254, 80); LINE(t->hairink, 1.8f, 156, 112, 160, 92, 172, 76);
            }
            else { lock(t, 206, 96, 190, 122, 6, 14, p); lock(t, 222, 94, 214, 120, 5, 12, p); }
        }
        return;
    }
    if (d == 0) {                                       /* a bob, a full fringe to the side */
        if (!hat) SHAPE(top, 146, 130, 138, 98, 154, 62, 194, 44, 234, 52, 262, 82, 266, 124, 266, 124, 256, 104, 240, 90, 226, 86);
        SHAPE(p, 176, 60, 148, 82, 134, 120, 130, 160, 134, 200, 146, 222, 146, 222, 160, 206, 162, 176, 158, 148, 164, 126, 178, 104);
        SHAPE(p, 206, 66, 178, 80, 160, 106, 156, 146, 156, 146, 178, 136, 206, 122, 232, 96, 238, 82);
        SHAPE(p, 226, 74, 236, 100, 252, 122, 262, 160, 262, 200, 262, 200, 272, 178, 272, 130, 262, 94, 246, 74);
        if (!hat) SHAPE(top, 162, 100, 164, 72, 196, 52, 232, 58, 250, 82, 250, 82, 234, 92, 214, 116, 184, 132, 160, 138, 160, 138);
        GLEAM(6, 150, 112, 146, 134, 146, 160); if (!hat) GLEAM(7, 172, 88, 194, 72, 222, 70); GLEAM(3, 266, 126, 268, 150, 266, 172);
        LINE(t->hairink, 2, 172, 126, 194, 108, 214, 84); LINE(t->hairink, 2, 188, 128, 210, 112, 230, 88); LINE(t->hairink, 1.8f, 142, 120, 140, 160, 146, 196);
    } else if (d == 1) {                                /* long, parted, falling over the near shoulder */
        SHAPE(p, 210, 62, 176, 68, 148, 92, 134, 136, 130, 186, 120, 236, 112, 290, 118, 344, 134, 376, 134, 376, 146, 340, 162, 296, 164, 250, 156, 214, 156, 180, 156, 146, 168, 118, 196, 94, 222, 78);
        SHAPE(p, 222, 72, 240, 94, 254, 122, 258, 160, 264, 210, 274, 256, 274, 256, 282, 210, 278, 156, 268, 104, 244, 70);
        if (!hat) SHAPE(top, 146, 116, 146, 84, 168, 56, 206, 44, 244, 54, 266, 88, 268, 116, 268, 116, 256, 100, 240, 84, 224, 74, 224, 74, 212, 92, 188, 104, 166, 122, 156, 152, 156, 152, 146, 134);
        GLEAM(8, 160, 96, 176, 78, 200, 68); GLEAM(7, 140, 190, 134, 226, 128, 262); GLEAM(4, 268, 130, 272, 160, 272, 190);
        LINE(t->hairink, 2.2f, 220, 76, 190, 90, 164, 116); LINE(t->hairink, 2.2f, 146, 150, 142, 196, 130, 246, 124, 296); LINE(t->hairink, 2, 154, 210, 150, 256, 138, 306, 134, 340); LINE(t->hairink, 2, 228, 76, 246, 96, 260, 128);
        lock(t, 214, 80, 166, 146, 14, 9, flat(t->hair));
    } else {                                            /* thick and wild, in curling locks */
        SHAPE(p, 186, 60, 150, 82, 130, 116, 126, 152, 112, 184, 102, 214, 110, 244, 98, 268, 84, 278, 84, 278, 112, 280, 132, 262, 136, 238, 136, 238, 146, 250, 142, 270, 142, 270, 160, 248, 160, 216, 150, 186, 156, 150, 172, 116, 196, 94);
        SHAPE(p, 232, 64, 246, 90, 258, 116, 260, 146, 268, 176, 264, 200, 274, 222, 290, 228, 290, 228, 284, 206, 288, 184, 278, 158, 278, 126, 264, 90, 250, 68);
        if (!hat) SHAPE(top, 142, 134, 130, 112, 138, 80, 160, 56, 188, 40, 214, 40, 240, 46, 264, 66, 278, 96, 280, 126, 280, 126, 264, 108, 250, 88, 232, 74, 214, 74, 190, 86, 166, 104, 152, 132);
        SHAPE(p, 222, 66, 196, 78, 170, 98, 156, 126, 146, 150, 146, 150, 168, 144, 184, 128, 184, 128, 184, 138, 178, 148, 178, 148, 200, 136, 214, 112, 214, 112, 216, 122, 212, 132, 212, 132, 230, 114, 240, 90);
        if (!hat) GLEAM(7, 166, 92, 184, 74, 210, 66);
        GLEAM(5, 142, 130, 140, 152, 138, 172); if (!hat) GLEAM(4, 236, 66, 250, 78, 260, 96);
LINE(t->hairink, 2.2f, 184, 128, 198, 108, 218, 84); LINE(t->hairink, 2.2f, 214, 112, 222, 98, 230, 80); LINE(t->hairink, 2, 142, 130, 140, 172, 124, 210, 126, 244); LINE(t->hairink, 2, 154, 160, 144, 190, 148, 222); if (!hat) { LINE(t->hairink, 2, 150, 104, 170, 78, 198, 62); LINE(t->hairink, 2, 232, 72, 250, 80, 264, 100); }
    }
}
#endif
