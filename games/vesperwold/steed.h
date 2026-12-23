/* The lanternhart, tall and quick, with small lights in its antlers: how it
 * is built and how it runs, alone or with somebody in the saddle. */
#ifndef VW_STEED_H
#define VW_STEED_H
#include "figure.h"

/* coat, belly, legs and muzzle, antlers, blanket, light */
static const u32 COATC[NCOATS][6] = {
    {0xc88e54, 0xf6e6c4, 0x6a4230, 0xe8d2a0, 0x2f6f8c, 0xffd070},
    {0xb8bcc8, 0xf4f4f8, 0x5a5c70, 0x8c8294, 0x8c3450, 0x9cecff},
    {0x9c4630, 0xf0b070, 0x40222c, 0xf0d8a8, 0x3c4468, 0xffa050},
    {0x48507c, 0x9ca8d0, 0x262844, 0xd8dcf0, 0x7c5a9c, 0xb8d0ff},
};
#define SADDLE 16.6f                    /* how much higher one sits than one stands */
typedef struct { float y, pit, w; } Gait;
static Gait gait_of(int go, float t, float len) {
    float w = 6.2831853f * t / len;
    return go ? (Gait){1.7f - 1.9f * sinf(w), -0.085f * cosf(w), w} : (Gait){0.22f * sinf(w), 0, w};
}
static int blanket_skin(const void *arg, V3 q) { (void)arg; if (q.y < -0.18f || fabsf(q.z) > 0.80f) return -1; return q.y < -0.04f || fabsf(q.z) > 0.66f ? MT_GOLD : MT_HBLANKET; }
/* the reins end in hand r and l, when there is a rider */
static void hart(Easel *e, Frame F, int coat, int go, float t, float len, const V3 *r, const V3 *l) {
    const u32 *c = COATC[coat % NCOATS];
    Mat *m = e->mat;
    m[MT_HCOAT] = matte(c[0]); m[MT_HPALE] = matte(c[1]); m[MT_HDARK] = matte(c[2]); m[MT_HHORN] = matte(c[3]); m[MT_HBLANKET] = matte(c[4]); m[MT_HLIGHT] = glowing(c[5]);
    if (!r) { m[MT_GOLD] = metal(0xf0c25c); m[MT_EYE] = matte(0x2a1a2c); m[MT_WHITE] = matte(0xf8f4ea); m[MT_LEATHER] = matte(0x7c4e38); }
    Gait g = gait_of(go, t, len);
    Frame R = F, B = turned(moved(F, 0, 25.0f + g.y, 0), g.pit, 0, 0);
    /* legs: in a run the hind pair gathers under it as the front pair reaches out */
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 2; i++) {
        float ph = g.w + (i ? 2.5f : 0) + (s > 0 ? 0.55f : 0), z = i ? -9.6f : 8.2f, sw = 0, up = 0;
        if (go) { sw = sinf(ph) * 11.5f + (i ? 1 : 2); up = fmaxf(0, cosf(ph)) * 7.5f + 0.8f; }
        else if (!i && s > 0) { sw = 1.6f; }
        else if (i && s < 0) sw = -1.8f;
        e->part = (u8)(20 + i * 2 + (s > 0));
        V3 h = at(&B, s * 3.9f, -2.6f, z), f = at(&R, s * 3.7f, 1.6f + up, z + sw);
        V3 k = bend(h, &f, 10.8f, 10.8f, vmad(vmul(R.f, i ? -1 : 1), R.u, i ? 0 : 0.1f));
        limb(e, h, k, i ? 4.8f : 3.9f, i ? 2.1f : 2.0f, MT_HCOAT);
        limb(e, k, vlerp(k, f, 0.45f), 1.95f, 1.5f, MT_HCOAT); limb(e, vlerp(k, f, 0.4f), f, 1.5f, 1.35f, MT_HDARK);
        limb(e, f, vmad(vmad(f, R.f, 1.1f), R.u, -0.7f), 1.75f, 1.55f, MT_HDARK);
    }
    e->part = 24;
    { Frame q = moved(B, 0, 0.5f, 6.0f); egg(e, &q, 5.7f, 7.2f, 7.4f, MT_HCOAT, NULL, NULL); q = moved(B, 0, 0.6f, -7.4f); egg(e, &q, 6.0f, 6.9f, 7.4f, MT_HCOAT, NULL, NULL); q = moved(B, 0, 0.2f, -1.0f); egg(e, &q, 5.5f, 6.4f, 9.6f, MT_HCOAT, NULL, NULL); q = moved(B, 0, -3.0f, -0.5f); egg(e, &q, 4.6f, 4.2f, 10.4f, MT_HPALE, NULL, NULL); }
    /* a short white tail, up when it runs */
    e->part = 25;
    { V3 a = at(&B, 0, 4.4f, -13.6f), b = at(&B, sinf(t * 5) * (go ? 0.6f : 1.4f), go ? 8.6f : 2.0f, -17.2f); limb(e, a, b, 1.7f, 2.3f, MT_HCOAT); limb(e, vlerp(a, b, 0.5f), vmad(b, B.u, go ? 1.2f : -1.8f), 1.8f, 1.2f, MT_HPALE); }
    /* blanket and saddle */
    e->part = 26;
    { Frame q = moved(B, 0, 0.7f, -1.2f); egg(e, &q, 6.6f, 7.3f, 8.0f, MT_HBLANKET, blanket_skin, NULL); }
    e->part = 27;
    { limb(e, at(&B, 0, 7.4f, 2.4f), at(&B, 0, 7.2f, -4.2f), 2.3f, 2.7f, MT_LEATHER); limb(e, at(&B, -2.4f, 8.8f, -5.0f), at(&B, 2.4f, 8.8f, -5.0f), 1.5f, 1.5f, MT_LEATHER); limb(e, at(&B, 0, 8.4f, 2.6f), at(&B, 0, 10.6f, 3.4f), 1.4f, 1.1f, MT_GOLD); }
    /* the neck, with a pale ruff */
    float nod = go ? -0.10f * cosf(g.w) + 0.16f : 0.05f * sinf(g.w) - 0.05f;
    Frame N = turned(moved(B, 0, 4.0f, 10.4f), 0.52f + nod, 0, 0);
    V3 top = at(&N, 0, 15.0f, 0);
    e->part = 28;
    limb(e, at(&N, 0, -2, -1.4f), top, 4.9f, 2.9f, MT_HCOAT);
    for (int i = 0; i < 3; i++) { V3 a = at(&N, 0, 6.5f - i * 3.2f, 2.2f + i * 0.5f); limb(e, a, vmad(vmad(a, R.u, -4.2f), R.f, 0.8f - (go ? 1.5f : 0)), 3.2f - i * 0.2f, 1.3f, MT_HPALE); }
    /* the head */
    Frame H = turned(moved(N, 0, 16.2f, 1.0f), -0.36f - nod * 0.7f + (go ? 0.05f : 0), 0, go ? 0 : 0.05f * sinf(g.w));
    e->part = 29;
    { Frame q = moved(H, 0, 0.4f, 0.4f); egg(e, &q, 3.6f, 3.9f, 4.3f, MT_HCOAT, NULL, NULL); }
    limb(e, at(&H, 0, -0.2f, 2.4f), at(&H, 0, -2.4f, 8.0f), 2.9f, 1.9f, MT_HCOAT); limb(e, at(&H, 0, -2.2f, 4.6f), at(&H, 0, -3.4f, 8.2f), 2.0f, 1.5f, MT_HPALE);
    { Frame q = moved(H, 0, -1.9f, 9.5f); egg(e, &q, 1.45f, 1.1f, 0.9f, MT_HDARK, NULL, NULL); }
    { Frame q = moved(H, 0, 1.4f, 4.4f); egg(e, &q, 1.2f, 1.9f, 1.5f, MT_HPALE, NULL, NULL); }       /* a blaze */
    for (int s = -1; s <= 1; s += 2) {
        ball(e, at(&H, s * 2.75f, 0.9f, 3.0f), 1.25f, MT_EYE); ball(e, at(&H, s * 3.15f, 1.5f, 3.7f), 0.45f, MT_WHITE);
        e->part = 30;
        V3 a = at(&H, s * 2.7f, 2.6f, -1.6f), b = vmad(at(&H, s * 7.4f, 3.8f, -3.4f), H.u, go ? -0.8f : 0.7f * sinf(g.w * 2 + s));
        limb(e, a, vlerp(a, b, 0.55f), 1.0f, 1.65f, MT_HCOAT); limb(e, vlerp(a, b, 0.55f), b, 1.65f, 0.35f, MT_HCOAT); limb(e, vmad(vlerp(a, b, 0.35f), H.f, 0.9f), vmad(vlerp(a, b, 0.8f), H.f, 0.7f), 0.7f, 0.5f, MT_HPALE);
        /* antlers: a beam that sweeps out and up, with tines that carry the lights */
        e->part = 31;
        static const float bm[5][3] = {{1.5f, 3.4f, -0.4f}, {4.2f, 6.6f, -3.0f}, {7.8f, 9.4f, -4.2f}, {9.8f, 13.4f, -3.6f}, {9.2f, 17.6f, -2.2f}};
        for (int i = 0; i < 4; i++) limb(e, at(&H, s * bm[i][0], bm[i][1], bm[i][2]), at(&H, s * bm[i + 1][0], bm[i + 1][1], bm[i + 1][2]), 1.05f - i * 0.12f, 0.93f - i * 0.12f, MT_HHORN);
        static const float tn[4][6] = {{2.6f, 4.8f, -1.6f, 3.0f, 7.4f, 2.4f}, {7.8f, 9.4f, -4.2f, 5.6f, 14.0f, -4.4f}, {9.8f, 13.4f, -3.6f, 13.4f, 16.2f, -4.8f}, {7.8f, 9.4f, -4.2f, 12.2f, 9.8f, -6.4f}};
        for (int i = 0; i < 4; i++) limb(e, at(&H, s * tn[i][0], tn[i][1], tn[i][2]), at(&H, s * tn[i][3], tn[i][4], tn[i][5]), 0.75f, 0.4f, MT_HHORN);
        ball(e, at(&H, s * bm[4][0], bm[4][1] + 0.6f, bm[4][2]), 1.5f, MT_HLIGHT); for (int i = 1; i < 4; i++) ball(e, at(&H, s * tn[i][3], tn[i][4] + 0.4f, tn[i][5]), i == 1 ? 1.25f : 1.05f, MT_HLIGHT);
        e->part = 29;
    }
    /* bridle and reins */
    e->part = 32;
    { V3 a = at(&H, -2.6f, -1.0f, 5.6f), b = at(&H, 2.6f, -1.0f, 5.6f), n = at(&H, 0, 1.0f, 6.0f); limb(e, a, n, 0.55f, 0.55f, MT_LEATHER); limb(e, n, b, 0.55f, 0.55f, MT_LEATHER); ball(e, a, 0.85f, MT_GOLD); ball(e, b, 0.85f, MT_GOLD);
      V3 ea = r ? *l : at(&B, -1.0f, 9.4f, 3.4f), eb = r ? *r : at(&B, 1.0f, 9.4f, 3.4f), ma = vmad(vmad(vlerp(a, ea, 0.5f), R.u, -1.6f), N.r, -2.6f), mb = vmad(vmad(vlerp(b, eb, 0.5f), R.u, -1.6f), N.r, 2.6f);
      limb(e, a, ma, 0.42f, 0.42f, MT_LEATHER); limb(e, ma, ea, 0.42f, 0.42f, MT_LEATHER); limb(e, b, mb, 0.42f, 0.42f, MT_LEATHER); limb(e, mb, eb, 0.42f, 0.42f, MT_LEATHER); }
}
#endif
