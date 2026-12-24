/* The vesperwing, a riding bird taller than its rider, and a creature of this
 * world alone: a hawk's head on a long neck, a fan of a crest, legs made for
 * the road, and wings that really carry. How it is built, how it runs and how
 * it flies, alone or with somebody in the saddle. */
#ifndef VW_STEED_H
#define VW_STEED_H
#include "figure.h"

/* plumage, breast, legs, beak, blanket, light; crest and tips of the wings */
static const u32 COATC[NCOATS][7] = {
    {0xd98a3a, 0xf8e8c4, 0x6e4a34, 0x3e3440, 0x2f6f8c, 0xffd070, 0x7a3c2c},
    {0xc2cad8, 0xf8f8fc, 0x5a5c70, 0xe0a84c, 0x8c3450, 0x9cecff, 0x5a6c94},
    {0xc4402c, 0xf4b878, 0x4a2830, 0xecc060, 0x3c4468, 0xffa050, 0x40222c},
    {0x3e4a80, 0x9cb0dc, 0x2a2c48, 0xd8dcf0, 0x7c5a9c, 0xb8d0ff, 0x86e0dc},
};
enum { GO_STAND, GO_RUN, GO_FLY };
#define BIRDSIZE 1.16f                  /* it is drawn first and made larger then */
#define SADDLE 20.4f                    /* how much higher one sits than one stands */
typedef struct { float y, pit, w; } Gait;
static Gait gait_of(int go, float t, float len) {
    float w = 6.2831853f * t / len;
    if (go == GO_FLY) return (Gait){-2.6f * cosf(w - 0.5f), 0.10f + 0.05f * sinf(w), w};      /* each beat lifts it */
    return go ? (Gait){0.9f - 1.7f * cosf(2 * w - 2.0f), 0.05f * sinf(2 * w), w} : (Gait){0.25f * sinf(w), 0, w};
}
static int blanket_skin(const void *arg, V3 q) { (void)arg; if (q.y < -0.05f || fabsf(q.z) > 0.80f) return -1; return q.y < 0.10f || fabsf(q.z) > 0.66f ? MT_GOLD : MT_HBLANKET; }
/* a feather: a long leaf from a to b, w wide, its end in another colour */
static void feather(Easel *e, V3 a, V3 b, V3 across, float w, int mat, int tip) {
    V3 d = vnorm(vsub(b, a));
    across = vnorm(vmad(across, d, -vdot(across, d)));
    V3 m = vlerp(a, b, 0.42f), k = vlerp(a, b, 0.76f), l0 = vmad(a, across, w * 0.45f), r0 = vmad(a, across, -w * 0.45f), l1 = vmad(m, across, w * 0.62f), r1 = vmad(m, across, -w * 0.62f), l2 = vmad(k, across, w * 0.56f), r2 = vmad(k, across, -w * 0.56f);
    flat4(e, l0, l1, r1, r0, mat, 0); flat4(e, l1, l2, r2, r1, mat, 0); flat3(e, l2, b, r2, tip, 0);
}
/* a wing spread in flight, s: -1 left, 1 right. The arm goes ahead, the hand follows, the tips come last. */
static void wing_open(Easel *e, const Frame *B, int s, float w) {
    float a1 = 0.20f + 0.62f * sinf(w), a2 = 0.02f + 0.80f * sinf(w - 0.55f), a3 = -0.05f + 0.95f * sinf(w - 1.05f), fold = 0.5f + 0.5f * cosf(w + 0.2f);      /* on the way up the hand folds in a little */
    V3 o = vmul(B->r, (float)s), u = B->u, f = B->f;
#define WAY(a, fw) vnorm(vmad(vadd(vmul(o, cosf(a)), vmul(u, sinf(a))), f, fw))
    V3 sh = at(B, s * 4.6f, 4.4f, 4.6f), d1 = WAY(a1, 0.34f), d2 = WAY(a2, -0.10f - 0.30f * fold), d3 = WAY(a3, -0.55f - 0.35f * fold), el = vmad(sh, d1, 11.5f), wr = vmad(el, d2, 12.5f);
    V3 back1 = vnorm(vmad(vmul(f, -1), u, -0.10f)), chord1 = vnorm(vcross(d1, back1)), chord2 = vnorm(vcross(d2, back1));
    e->part = (u8)(33 + (s > 0) * 3);
    for (int i = 0; i < 9; i++) {                       /* along the arm, trailing back */
        float q = i / 8.0f; V3 a = q < 0.5f ? vlerp(sh, el, q * 2) : vlerp(el, wr, q * 2 - 1), b = vmad(vmad(a, back1, 14.5f - 2.0f * q), o, 0.8f + 2.2f * q);
        feather(e, vmad(a, back1, 0.6f), b, q < 0.5f ? d1 : d2, 4.4f, MT_HCOAT, MT_HHORN);
    }
    for (int i = 0; i < 7; i++) {                       /* the hand: a fan */
        float q = i / 6.0f; V3 d = vnorm(vlerp(vmad(back1, o, 0.3f), d3, q)); feather(e, vmad(wr, d2, -1.5f + 2 * q), vmad(wr, d, 15.0f + 4.5f * q), vnorm(vcross(d, chord2)), 3.7f, i % 2 ? MT_HCOAT : MT_HCOAT, MT_HHORN);
    }
    (void)chord1;
    e->part = (u8)(34 + (s > 0) * 3);
    for (int i = 0; i < 7; i++) {                       /* the short ones that lie over them */
        float q = i / 6.0f; V3 a = q < 0.5f ? vlerp(sh, el, q * 2) : vlerp(el, wr, q * 2 - 1);
        feather(e, vmad(a, u, 0.7f), vmad(vmad(vmad(a, back1, 7.4f), u, 0.5f), o, 1.0f), q < 0.5f ? d1 : d2, 4.8f, MT_HPALE, MT_HCOAT);
    }
    e->part = (u8)(35 + (s > 0) * 3);
    limb(e, sh, el, 2.6f, 1.9f, MT_HCOAT); limb(e, el, wr, 1.9f, 1.3f, MT_HCOAT); limb(e, wr, vmad(wr, d3, 5), 1.3f, 0.5f, MT_HCOAT);
#undef WAY
}
/* and folded along the side */
static void wing_shut(Easel *e, const Frame *B, int s, float lift) {
    e->part = (u8)(33 + (s > 0) * 3);
    V3 sh = at(B, s * 6.0f, 3.6f, 5.4f), o = vmul(B->r, (float)s);
    for (int i = 0; i < 5; i++) { V3 a = at(B, s * (6.4f - i * 0.15f), 3.0f - i * 1.5f, 1.0f - i * 0.7f), b = at(B, s * (4.6f + lift * 3 - i * 0.2f), 4.6f + lift * 2 - i * 1.7f, -18.0f + i * 1.7f); feather(e, a, b, B->u, 4.0f, MT_HCOAT, MT_HHORN); }
    e->part = (u8)(34 + (s > 0) * 3);
    for (int i = 0; i < 4; i++) { V3 a = at(B, s * (7.0f - i * 0.1f), 3.8f - i * 1.9f, 5.0f - i * 0.8f), b = at(B, s * (6.9f + lift * 2), 2.8f + lift - i * 1.7f, -6.4f + i * 0.8f); feather(e, a, b, B->u, 4.4f, MT_HPALE, MT_HCOAT); }
    e->part = (u8)(35 + (s > 0) * 3);
    limb(e, sh, at(B, s * 6.6f, 0.6f, 7.0f), 2.6f, 2.0f, MT_HCOAT); limb(e, sh, vmad(at(B, s * 6.6f, 4.4f, -3.0f), o, lift), 2.5f, 1.4f, MT_HCOAT);
}
/* the reins end in hand r and l, when there is a rider */
static void bird(Easel *e, Frame F, int coat, int go, float t, float len, const V3 *r, const V3 *l) {
    V3 hold[2];
    if (r) { hold[0] = vlerp(F.o, *r, 1 / BIRDSIZE); hold[1] = vlerp(F.o, *l, 1 / BIRDSIZE); r = &hold[0]; l = &hold[1]; }
    shrunk(e, F.o, BIRDSIZE);
    const u32 *c = COATC[coat % NCOATS];
    Mat *m = e->mat;
    m[MT_HCOAT] = matte(c[0]); m[MT_HPALE] = matte(c[1]); m[MT_HDARK] = matte(c[2]); m[MT_HHORN] = matte(c[6]); m[MT_HBLANKET] = matte(c[4]); m[MT_HLIGHT] = glowing(c[5]); m[MT_HBEAK] = matte(c[3]);
    if (!r) { m[MT_GOLD] = metal(0xf0c25c); m[MT_EYE] = matte(0x2a1a2c); m[MT_WHITE] = matte(0xf8f4ea); m[MT_LEATHER] = matte(0x7c4e38); }
    Gait g = gait_of(go, t, len);
    Frame R = F, B = turned(moved(F, 0, 27.0f + g.y, 0), g.pit - (go == GO_FLY ? 0 : 0.16f), 0, 0);
    /* legs: feathered to the heel, which bends backward, then the long scaled foot */
    for (int s = -1; s <= 1; s += 2) {
        float f[3] = {0, 0, 0}, toe = 0;
        if (go == GO_RUN) { bird_leg(g.w / 6.2831853f + (s > 0 ? 0 : 0.5f), f, &toe); f[2] *= 1.18f; f[1] *= 1.15f; }
        else if (go == GO_FLY) { f[1] = 13.0f + g.y + 0.8f * sinf(g.w + s); f[2] = -11.5f; toe = 1.25f; }
        else f[2] = s > 0 ? 1.8f : -1.0f;
        e->part = (u8)(20 + (s > 0));
        V3 h = at(&B, s * 3.9f, -2.6f, -1.0f), a = at(&R, s * 3.4f, 1.6f + f[1], f[2]);
        V3 k = bend(h, &a, 11.6f, 13.2f, vmad(vmul(R.f, -1), R.u, 0.1f));
        limb(e, h, vlerp(h, k, 0.75f), 5.0f, 2.8f, MT_HCOAT); limb(e, vlerp(h, k, 0.6f), k, 2.9f, 1.6f, MT_HPALE);
        limb(e, k, a, 1.35f, 1.15f, MT_HDARK); ball(e, k, 1.65f, MT_HDARK);
        Frame T = turned(R, toe * 0.9f, 0, 0); T.o = a;
        e->part = (u8)(22 + (s > 0));
        for (int i = -1; i <= 1; i++) { V3 q = at(&T, i * 3.6f, -1.0f, 5.6f - abs(i) * 1.4f); limb(e, a, q, 1.0f, 0.75f, MT_HDARK); limb(e, q, at(&T, i * 4.4f, -1.4f, 7.6f - abs(i) * 1.6f), 0.7f, 0.2f, MT_HBEAK); }
        limb(e, a, at(&T, 0, -0.8f, -3.0f), 1.0f, 0.5f, MT_HDARK);
    }
    /* the tail: a fan, and two long streamers that come after */
    float wag = 0.06f * sinf(g.w) , up = go == GO_FLY ? 0.02f : go ? 0.34f : 0.18f;
    e->part = 24;
    for (int i = -3; i <= 3; i++) { float a = i * (go == GO_FLY ? 0.17f : 0.10f) + wag; V3 o = at(&B, i * 0.7f, 2.4f, -9.6f), d = vnorm(vadd(vadd(vmul(B.f, -cosf(a)), vmul(B.r, sinf(a))), vmul(B.u, up - abs(i) * 0.03f))); feather(e, o, vmad(o, d, 15.5f - abs(i) * 1.1f), vmad(B.r, B.u, 0.35f), 3.6f, MT_HCOAT, MT_HHORN); }
    e->part = 25;
    for (int s = -1; s <= 1; s += 2) { V3 a = at(&B, s * 1.2f, 3.0f, -10.0f); for (int i = 0; i < 4; i++) { float q = (i + 1) / 4.0f; V3 b = vadd(at(&B, s * (1.2f + 3.6f * q), 3.0f + up * 17 * q - (go ? 1.5f : 6.0f) * q * q, -10.0f - 21.0f * q), vadd(vmul(B.u, 1.5f * q * sinf(g.w * (go == GO_RUN ? 2 : 1) - q * 2.4f)), vmul(B.r, 0.8f * q * sinf(g.w - q * 2)))); limb(e, a, b, 0.75f, i == 3 ? 0.4f : 0.7f, i == 3 ? MT_HPALE : MT_HHORN); if (i == 3) ball(e, b, 1.35f, MT_HPALE); a = b; } }
    /* the body, a deep breast and a back that runs down to the tail */
    e->part = 26;
    { Frame q = moved(B, 0, 0.2f, 0.8f); egg(e, &q, 6.6f, 7.2f, 9.6f, MT_HCOAT, NULL, NULL); q = turned(moved(B, 0, 1.4f, -6.0f), -0.10f, 0, 0); egg(e, &q, 4.6f, 4.6f, 7.6f, MT_HCOAT, NULL, NULL); q = moved(B, 0, -1.9f, 3.6f); egg(e, &q, 5.7f, 6.0f, 7.6f, MT_HPALE, NULL, NULL); }
    for (int s = -1; s <= 1; s += 2) if (go == GO_FLY) wing_open(e, &B, s, g.w); else wing_shut(e, &B, s, go ? 0.25f + 0.25f * sinf(2 * g.w) : 0.05f + 0.05f * sinf(g.w));
    /* blanket and saddle */
    e->part = 27;
    { Frame q = moved(B, 0, 0.7f, -0.6f); egg(e, &q, 7.2f, 7.5f, 7.0f, MT_HBLANKET, blanket_skin, NULL); }
    e->part = 28;
    { limb(e, at(&B, 0, 7.4f, 2.6f), at(&B, 0, 7.0f, -4.0f), 2.2f, 2.6f, MT_LEATHER); limb(e, at(&B, -2.4f, 8.6f, -5.2f), at(&B, 2.4f, 8.6f, -5.2f), 1.4f, 1.4f, MT_LEATHER); limb(e, at(&B, 0, 8.4f, 3.4f), at(&B, 0, 10.6f, 4.4f), 1.3f, 1.0f, MT_GOLD); }
    /* the neck, an S that keeps the head still while the body works */
    float dip = go == GO_FLY ? 9.5f : go ? 2.0f : 0, reach_ = go == GO_FLY ? 8.0f : go ? 3.0f : 0.4f * sinf(g.w);
    Frame N = F; N.o = at(&F, 0, 27.0f + g.y * 0.35f, 0);
    V3 n0 = at(&B, 0, 2.0f, 8.0f), n1 = at(&N, 0, 11.0f - dip * 0.5f, 13.6f + reach_ * 0.4f), n2 = at(&N, 0, 19.0f - dip, 12.2f + reach_), n3 = at(&N, 0, 25.0f - dip * 1.3f, 13.6f + reach_ * 1.3f);
    e->part = 29;
    limb(e, n0, n1, 5.6f, 4.0f, MT_HCOAT); limb(e, n1, n2, 4.0f, 2.9f, MT_HCOAT); limb(e, n2, n3, 2.9f, 3.0f, MT_HCOAT);
    { Frame q = N; q.o = vmad(vlerp(n0, n1, 0.45f), F.f, 1.7f); egg(e, &q, 4.3f, 5.0f, 4.2f, MT_HPALE, NULL, NULL); q.o = vmad(n1, F.f, 1.2f); egg(e, &q, 3.1f, 4.4f, 3.2f, MT_HPALE, NULL, NULL); }
    /* the lantern it wears on its breast */
    { V3 a = vmad(vmad(n0, F.f, 5.6f), F.u, -0.6f); e->part = 30; ball(e, vmad(a, F.u, -1.4f), 1.7f, MT_HLIGHT); limb(e, vmad(a, F.u, 0.5f), vmad(a, F.u, 0.3f), 1.0f, 1.3f, MT_GOLD); limb(e, vmad(a, F.u, -3.2f), vmad(a, F.u, -3.3f), 1.2f, 0.7f, MT_GOLD); }
    /* the head: brow, hooked beak, pale cheeks, and a crest that fans out behind */
    Frame H = turned(N, go == GO_FLY ? 0.16f : 0.14f + 0.03f * sinf(g.w), 0, go ? 0 : 0.10f * sinf(g.w)); H.o = vmad(n3, F.f, 0.8f);
    e->part = 31;
    for (int i = 0; i < 5; i++) { float a = 0.12f + i * 0.30f - (go ? 0.18f : 0) + 0.04f * sinf(g.w * 2 - i); V3 o = at(&H, 0, 1.9f - i * 0.5f, -1.6f), d = vnorm(vadd(vmul(H.u, sinf(1.15f - a)), vmul(H.f, -cosf(1.15f - a)))); feather(e, o, vmad(vmad(o, d, 10.6f - i * 0.8f), H.r, (i % 2 ? 1.6f : -1.6f)), vmad(vmad(H.u, H.f, 0.5f), H.r, 0.35f), 3.4f, MT_HHORN, MT_HPALE); }
    e->part = 32;
    { Frame q = moved(H, 0, 0.5f, 0.6f); egg(e, &q, 3.5f, 3.5f, 4.4f, MT_HCOAT, NULL, NULL); q = moved(H, 0, -0.9f, 1.4f); egg(e, &q, 3.2f, 2.4f, 3.6f, MT_HPALE, NULL, NULL); }
    { V3 a = at(&H, 0, 0.6f, 4.0f), b = at(&H, 0, 0.0f, 7.0f), d = at(&H, 0, -2.0f, 8.8f); limb(e, a, b, 2.0f, 1.45f, MT_HBEAK); limb(e, b, d, 1.45f, 0.35f, MT_HBEAK); limb(e, at(&H, 0, -1.2f, 3.8f), at(&H, 0, -1.7f, 6.6f), 1.4f, 0.7f, MT_HBEAK); }
    for (int s = -1; s <= 1; s += 2) {
        limb(e, at(&H, s * 2.0f, 2.5f, 3.9f), at(&H, s * 3.3f, 2.3f, 0.6f), 0.75f, 0.55f, MT_HHORN);     /* a stern brow */
        ball(e, at(&H, s * 2.75f, 1.0f, 2.5f), 1.15f, MT_EYE); ball(e, at(&H, s * 3.2f, 1.5f, 3.1f), 0.42f, MT_WHITE);
    }
    /* bridle and reins */
    e->part = 40;
    { V3 a = at(&H, -2.2f, -0.6f, 4.4f), b = at(&H, 2.2f, -0.6f, 4.4f); ball(e, a, 0.7f, MT_GOLD); ball(e, b, 0.7f, MT_GOLD);
      V3 ea = r ? *l : at(&B, -1.0f, 9.4f, 4.0f), eb = r ? *r : at(&B, 1.0f, 9.4f, 4.0f), ma = vmad(vmad(vlerp(a, ea, 0.5f), F.u, -1.8f), F.r, -3.0f), mb = vmad(vmad(vlerp(b, eb, 0.5f), F.u, -1.8f), F.r, 3.0f);
      limb(e, a, ma, 0.42f, 0.42f, MT_LEATHER); limb(e, ma, ea, 0.42f, 0.42f, MT_LEATHER); limb(e, b, mb, 0.42f, 0.42f, MT_LEATHER); limb(e, mb, eb, 0.42f, 0.42f, MT_LEATHER); }
    unshrunk(e);
}
#endif
