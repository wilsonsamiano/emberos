/* The monsters of Brightguard, built and moved the same way as its people. */
#ifndef VW_BEAST_H
#define VW_BEAST_H
#include "hero.h"

static const Move BMOVES[NANIMS] = {
    [AN_IDLE] = {NULL, 1.8f, 0, 8, 1}, [AN_WALK] = {NULL, 0.56f, 0, 8, 1}, [AN_READY] = {NULL, 1.0f, 0, 8, 1}, [AN_HIT1] = {NULL, 0.56f, 0.22f, 12, 0}, [AN_ART1] = {NULL, 0.80f, 0.36f, 15, 0},
    [AN_CAST] = {NULL, 0.7f, 0, 8, 1}, [AN_HURT] = {NULL, 0.32f, 0, 6, 0}, [AN_DODGE] = {NULL, 0.36f, 0, 7, 0}, [AN_FALL] = {NULL, 0.62f, 0, 11, 0},
};
/* how a blow goes: drawing back (toward -1), landing (1), settling (0) */
typedef struct { float w, blow, sp, tele, hurt, fall, hop, walk, breath; } Act8;
static float ease(float a, float b, float t) { t = clampf((t - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static Act8 act_of(int an, float t) {
    const Move *m = &BMOVES[an];
    Act8 a = {0};
    a.w = 6.2831853f * t / m->len; a.breath = sinf(6.2831853f * t / (m->loop ? m->len : 1));
    float h = m->hit;
    if (an == AN_HIT1 || an == AN_ART1) {
        float s = -ease(0, h * 0.62f, t) * (1 - ease(h * 0.68f, h, t)) + ease(h * 0.68f, h, t) * (1 - ease(h + 0.10f, m->len - 0.02f, t));
        if (an == AN_HIT1) a.blow = s; else a.sp = s;
    }
    if (an == AN_CAST) a.tele = 1;
    if (an == AN_WALK) a.walk = 1;
    if (an == AN_HURT) a.hurt = 1 - ease(0.10f, 0.32f, t);
    if (an == AN_DODGE) a.hop = sinf(3.14159f * clampf(t / 0.34f, 0, 1));
    if (an == AN_FALL) a.fall = ease(0, 0.5f, t);
    return a;
}
static void eye(Easel *e, V3 p, float r, int mat) { ball(e, p, r, mat); }
static void hopper(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0xdcae78); m[MT_B] = matte(0xfbeed2); m[MT_C] = matte(0xa06a44); m[MT_D] = matte(0xf0a49c); m[MT_EYE] = matte(0x2c1c30); m[MT_WHITE] = glowing(0xffffff);
    float hop = a.walk ? fmaxf(0, sinf(a.w)) * 8 : 0, st = a.walk ? cosf(a.w) : 0, kick = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp);
    if (an == AN_ART1) hop += 9 * ease(0.10f, 0.26f, t) * (1 - ease(0.36f, 0.58f, t));
    Frame R = moved(F, 0, hop + a.hop * 6, kick * 9 - back * 4 - a.hurt * 4 - a.hop * 8);
    if (a.fall > 0) R = turned(moved(R, 0, a.fall * 1.5f, 0), 0, a.fall * 1.5f, 0);
    float sq = back * 0.22f - (a.walk ? sinf(a.w) * 0.10f : 0) + a.tele * 0.12f * (1 + sinf(a.w * 2));
    Frame B = turned(moved(R, 0, 7.6f - sq * 9, 0), kick * -0.55f + a.hurt * -0.4f + (a.walk ? -0.25f * st : 0) + 0.05f * a.breath, 0, 0);
    e->part = 1;
    egg(e, &B, 7.2f, 6.9f - sq * 6 + 0.25f * a.breath, 8.0f, MT_A, NULL, NULL);
    { Frame q = moved(B, 0, -1.6f, 3.4f); egg(e, &q, 5.6f, 5.4f, 5.4f, MT_B, NULL, NULL); }
    e->part = 2;
    for (int s = -1; s <= 1; s += 2) {                  /* big back feet */
        V3 h = at(&B, s * 5.0f, -2.4f, -2.6f), ft = at(&R, s * 5.0f, 1.5f + kick * 6, -1.5f + kick * 11 - hop * 0.7f);
        ball(e, h, 4.4f, MT_A); limb(e, h, ft, 2.6f, 1.8f, MT_A); limb(e, ft, vadd(ft, vmad(vmul(R.f, 6.5f), R.u, kick * 3)), 1.9f, 1.6f, MT_B);
        V3 p = at(&B, s * 3.0f, -1.6f, 6.4f); limb(e, p, vmad(at(&B, s * 2.8f, -5.4f, 7.6f), R.u, back * 3), 1.6f, 1.3f, MT_C);
    }
    e->part = 3; for (int i = 0; i < 5; i++) ball(e, at(&B, cosf(i * 1.25f) * 1.5f, 1.5f + sinf(i * 1.25f) * 1.5f, -8.2f), 1.9f, MT_B);
    Frame H = turned(moved(B, 0, 5.8f, 5.6f), 0.12f + kick * 0.3f - a.hurt * 0.2f, 0, a.fall * 0.3f);
    e->part = 4;
    egg(e, &H, 5.7f, 5.4f, 5.6f, MT_A, NULL, NULL);
    for (int s = -1; s <= 1; s += 2) ball(e, at(&H, s * 1.7f, -2.2f, 4.2f), 2.2f, MT_B);
    ball(e, at(&H, 0, -0.6f, 5.8f), 0.95f, MT_D);
    { V3 q = at(&H, 0, -3.8f, 5.0f); limb(e, vmad(q, H.r, -0.5f), vmad(vmad(q, H.r, -0.5f), H.u, -1), 0.5f, 0.5f, MT_WHITE); limb(e, vmad(q, H.r, 0.5f), vmad(vmad(q, H.r, 0.5f), H.u, -1), 0.5f, 0.5f, MT_WHITE); }
    for (int s = -1; s <= 1; s += 2) {
        eye(e, at(&H, s * 3.6f, 1.0f, 3.9f), 1.35f, MT_EYE); ball(e, at(&H, s * 3.4f - 0.3f, 1.7f, 4.9f), 0.5f, MT_WHITE);
        if (a.blow != 0 || a.sp != 0 || a.tele > 0) limb(e, at(&H, s * 4.4f, 3.3f, 4.0f), at(&H, s * 2.2f, 2.3f, 5.2f), 0.6f, 0.6f, MT_C);
        /* the ears say how it feels */
        float ln = 0.2f + (a.walk ? 0.5f * fmaxf(0, st) : 0) + kick * 0.9f + a.hurt * 0.9f + 0.05f * a.breath;
        e->part = (u8)(5 + (s > 0));
        Frame E = turned(moved(H, s * 2.6f, 4.2f, -0.6f), -ln, s * (0.18f + a.hurt * 0.5f), 0);
        limb(e, E.o, at(&E, 0, 8, 0), 1.7f, 2.3f, MT_A); limb(e, at(&E, 0, 8, 0), at(&E, s * 0.6f, 14, -1.2f), 2.3f, 0.9f, MT_A); limb(e, at(&E, 0, 3, 1.3f), at(&E, s * 0.3f, 10.5f, 1.2f), 0.9f, 1.3f, MT_D); ball(e, at(&E, s * 0.7f, 14.4f, -1.3f), 1.3f, MT_C);
        e->part = 4;
    }
}
static int shell_skin(const void *arg, V3 q) {
    (void)arg;
    if (q.y < -0.25f) return -1;
    if (fabsf(q.x) < 0.045f && q.z < 0.62f) return MT_DARK;
    if (q.z > 0.62f) return q.z > 0.70f ? MT_B : MT_GOLD;
    static const float sp[5][3] = {{0.5f, 0.22f, 0.21f}, {0.42f, -0.42f, 0.23f}, {0.78f, -0.12f, 0.15f}, {0.22f, -0.78f, 0.13f}, {0.18f, -0.06f, 0.12f}};
    for (int i = 0; i < 5; i++) if (hypotf(fabsf(q.x) - sp[i][0], q.z - sp[i][1]) < sp[i][2]) return hypotf(fabsf(q.x) - sp[i][0], q.z - sp[i][1]) < sp[i][2] * 0.6f ? MT_GOLD : MT_C;
    return MT_A;
}
static void beetle(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = metal(0x2c9a96); m[MT_B] = metal(0x2f6f86); m[MT_C] = metal(0xb87830); m[MT_D] = matte(0x3c3a5c); m[MT_GOLD] = metal(0xf2c65a); m[MT_DARK] = matte(0x143c48); m[MT_GLOW] = glowing(0xff8a4c); m[MT_E] = matte(0xc0a06a);
    float hit = fmaxf(a.blow, a.sp * 1.5f), back = fmaxf(-a.blow, -a.sp * 1.4f);
    Frame R = moved(F, 0, 0, hit * 9 - back * 4 - a.hurt * 4 - a.hop * 7);
    Frame B = turned(moved(R, 0, 7.4f + 0.3f * a.breath + a.hop * 4 - back * 1.5f, 0), back * 0.22f - hit * 0.22f - a.hurt * 0.25f + a.tele * 0.1f * sinf(a.w * 3), a.walk * 0.06f * sinf(a.w), 0);
    if (a.fall > 0) B = turned(moved(B, 0, a.fall * 1.6f, 0), 0, a.fall * 3.0f, 0);
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++) {
        float ph = a.w + i * 2.1f + (s > 0 ? 3.14f : 0), z = 6 - i * 6.0f, up = a.walk * fmaxf(0, sinf(ph)) * 3, sw = a.walk * cosf(ph) * 3;
        e->part = (u8)(1 + i);
        V3 h = at(&B, s * 6.0f, -2.5f, z), f = at(&R, s * 13.5f, 0.9f + up, z * 1.35f + sw);
        if (a.fall > 0) f = vlerp(f, at(&B, s * 10, -7 + 1.5f * sinf(t * 30 + i), z), a.fall);
        V3 k = bend(h, &f, 6.4f, 7.6f, vmad(R.u, R.r, s * 0.4f));
        limb(e, h, k, 1.7f, 1.4f, MT_D); limb(e, k, f, 1.4f, 0.6f, MT_D);
    }
    e->part = 5; { Frame q = moved(B, 0, -1.4f, 0); egg(e, &q, 9, 4.2f, 10.5f, MT_D, NULL, NULL); }
    float open = a.sp > 0 ? a.sp * 0.5f : a.tele * 0.18f * (1 + sinf(a.w * 4));
    e->part = 6;
    if (open > 0.05f) {
        for (int s = -1; s <= 1; s += 2) { Frame q = turned(moved(B, s * open * 6, open * 5, -1), -open * 0.8f, s * open * 0.9f, s * open * 0.6f); e->part = (u8)(6 + (s > 0)); egg(e, &q, 8.2f, 8.0f, 11.4f, MT_A, shell_skin, NULL); }
        for (int s = -1; s <= 1; s += 2) { V3 o = at(&B, s * 3, 3, -4); flat3(e, o, at(&B, s * 17, 10 + 3 * sinf(t * 70), -7), at(&B, s * 13, 6, -15), MT_E, 0.2f); }
    } else egg(e, &B, 10.0f, 8.6f, 11.8f, MT_A, shell_skin, NULL);
    Frame H = turned(moved(B, 0, -0.8f, 11.0f), -hit * 0.3f + back * 0.35f, 0, 0);
    e->part = 9; egg(e, &H, 5.4f, 4.4f, 4.6f, MT_B, NULL, NULL);
    for (int s = -1; s <= 1; s += 2) {
        eye(e, at(&H, s * 3.6f, 1.6f, 2.8f), 1.4f, MT_GLOW);
        V3 p = at(&H, s * 2.4f, -1.6f, 4.0f), q = at(&H, s * (4.6f - hit * 1.4f + back * 1.4f), -1.8f, 7.6f); limb(e, p, q, 1.3f, 1.0f, MT_GOLD); limb(e, q, at(&H, s * (1.8f - hit + back * 2), -1.8f, 10.6f), 1.0f, 0.4f, MT_GOLD);
        V3 u = at(&H, s * 2, 3.4f, 2.5f), v = at(&H, s * 5.5f, 9 + sinf(t * 8 + s), 6); limb(e, u, v, 0.55f, 0.5f, MT_D); ball(e, v, 1.0f, MT_GOLD);
    }
    e->part = 10;                                       /* the ram it charges with */
    V3 h0 = at(&H, 0, 2.4f, 3.0f), h1 = at(&H, 0, 6.0f, 8.4f), h2 = at(&H, 0, 11.4f, 10.0f);
    limb(e, h0, h1, 2.2f, 1.5f, MT_B); limb(e, h1, h2, 1.5f, 0.9f, MT_B); for (int s = -1; s <= 1; s += 2) limb(e, h2, at(&H, s * 3.0f, 14.4f, 11.0f), 1.0f, 0.4f, MT_B);
}
static void boarbeast(Easel *e, Frame F, int an, float t, int old) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    float g = old ? 1.5f : 1.0f;
    m[MT_A] = matte(old ? 0x7c7480 : 0x94644a); m[MT_B] = matte(old ? 0xb4a6a0 : 0xc89468); m[MT_C] = matte(old ? 0x9c3c5c : 0x68a044); m[MT_D] = matte(old ? 0x4c4454 : 0x5c3c38); m[MT_E] = matte(0xd48c80); m[MT_WHITE] = matte(0xf8ecd0); m[MT_GLOW] = glowing(old ? 0xff5a40 : 0xffc850); m[MT_DARK] = matte(0x34242c); m[MT_WOOD] = matte(old ? 0x5c4048 : 0x6c5038);
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), reach = an == AN_ART1 ? 17 : 9;
    e->k *= g;
    F.o = vmul(F.o, 1 / g);
    Frame R = moved(F, 0, 0, hit * reach / g - back * 5 - a.hurt * 4 - a.hop * 6);
    float gal = a.walk ? sinf(a.w) : 0;
    Frame B = turned(moved(R, 0, 11.8f + a.walk * fabsf(cosf(a.w)) * 1.4f - back * 2.2f + a.hop * 4 + 0.25f * a.breath, 0), gal * 0.10f + back * 0.20f - hit * 0.16f - a.hurt * 0.22f, 0, 0);
    if (a.fall > 0) { R = moved(R, 0, -a.fall * 0.4f, 0); B = turned(moved(B, 0, -a.fall * 5.4f, 0), 0, a.fall * 1.45f, 0); }
    if (an == AN_CAST || an == AN_READY) { B = turned(B, 0.10f, 0, 0); }
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 2; i++) {
        float ph = a.w + (i ? 2.4f : 0) + (s > 0 ? 0.7f : 0), z = i ? -8 : 7.4f, sw = a.walk * sinf(ph) * 5.5f + hit * (i ? -5 : 5), up = a.walk * fmaxf(0, cosf(ph)) * 3.6f + (i ? 0 : hit * 2);
        if (!i && s > 0 && (an == AN_CAST)) { sw = -3 + 4 * sinf(a.w); up = fmaxf(0, cosf(a.w)) * 3; }   /* it scrapes the ground */
        e->part = (u8)(1 + i * 2 + (s > 0));
        V3 h = at(&B, s * 4.8f, -2.4f, z), f = at(&R, s * 5.0f, 1.5f + up, z + sw);
        if (a.fall > 0) f = vlerp(f, at(&B, s * 5, -11.5f, z + 3), a.fall);
        V3 k = bend(h, &f, 5.6f, 5.4f, vmul(R.f, i ? -1 : 1));
        limb(e, h, k, i ? 4.4f : 3.6f, 2.3f, MT_A); limb(e, k, f, 2.2f, 1.6f, MT_D); limb(e, f, vmad(vmad(f, R.f, 1.2f), R.u, -0.4f), 1.9f, 1.7f, MT_DARK);
    }
    e->part = 6;
    { Frame q = moved(B, 0, -0.4f, -5.6f); egg(e, &q, 7.6f, 7.4f, 8.6f, MT_A, NULL, NULL); q = moved(B, 0, 1.2f, 3.6f); egg(e, &q, 8.4f, 8.8f, 8.8f, MT_A, NULL, NULL); q = moved(B, 0, -4.6f, 0); egg(e, &q, 5.8f, 4.4f, 11, MT_B, NULL, NULL); }
    limb(e, at(&B, 0, 2, -13.4f), at(&B, sinf(t * 7) * 1.4f, 5.4f, -17), 0.9f, 0.6f, MT_D); ball(e, at(&B, sinf(t * 7) * 1.4f, 5.6f, -17.4f), 1.3f, MT_D);
    /* brambles for a mane */
    for (int i = 0; i < 9; i++) for (int s = -1; s <= 1; s++) {
        float z = 9 - i * 2.6f, y = 8.6f - fabsf(z - 2) * 0.16f - abs(s) * 1.4f, x = s * 3.2f;
        e->part = (u8)(7 + (i & 1));
        V3 q = at(&B, x, y, z), r = at(&B, x * 1.5f + ((i * 7) % 3 - 1), y + (old ? 6.4f : 4.8f) - abs(s) + back * 1.4f + ((i * 5) % 3) * 0.7f, z - 3.2f);
        limb(e, q, r, 1.9f, 0.3f, (i + s) & 1 ? MT_C : MT_WOOD);
        if (!old && (i + s * 2) % 4 == 0) { ball(e, r, 1.2f, MT_E); }
    }
    Frame H = turned(moved(B, 0, 0.2f, 11.6f), 0.18f + back * 0.42f - hit * 0.62f - a.hurt * 0.4f + (an == AN_IDLE ? 0.06f * a.breath : 0), 0, 0);
    e->part = 12;
    egg(e, &H, 5.9f, 6.2f, 6.2f, MT_A, NULL, NULL);
    limb(e, at(&H, 0, -1.4f, 3), at(&H, 0, -2.6f, 8.8f), 4.2f, 3.0f, MT_A); { Frame q = moved(H, 0, -2.6f, 11.0f); e->part = 13; egg(e, &q, 3.3f, 2.9f, 1.4f, MT_E, NULL, NULL); for (int s = -1; s <= 1; s += 2) ball(e, at(&q, s * 1.2f, 0.1f, 1.0f), 0.65f, MT_DARK); }
    e->part = 14; if (hit > 0.2f || an == AN_CAST) limb(e, at(&H, 0, -4.4f, 4), at(&H, 0, -6.2f - hit, 8.6f), 2.4f, 1.8f, MT_B);
    for (int s = -1; s <= 1; s += 2) {
        eye(e, at(&H, s * 3.9f, 2.2f, 4.6f), 1.15f, MT_GLOW); limb(e, at(&H, s * 5.4f, 4.4f, 3.8f), at(&H, s * 2.2f, 2.8f, 6.2f), 0.95f, 0.8f, MT_D);
        e->part = 15;
        V3 p = at(&H, s * 3.4f, -3.4f, 7.4f), q = at(&H, s * 6.2f, -2.2f, 10.2f); limb(e, p, q, 1.5f, 1.25f, MT_WHITE); limb(e, q, at(&H, s * 6.0f, 3.2f + old, 12.0f), 1.25f, 0.3f, MT_WHITE);
        if (old) { V3 p2 = at(&H, s * 3.6f, -2.0f, 5.4f), q2 = at(&H, s * 7.4f, -0.8f, 7.0f); limb(e, p2, q2, 1.2f, 1.0f, MT_WHITE); limb(e, q2, at(&H, s * 7.8f, 3.6f, 8.0f), 1.0f, 0.3f, MT_WHITE); }
        e->part = 16; limb(e, at(&H, s * 4.4f, 4.2f, -0.4f), vmad(at(&H, s * 7.4f, 7.2f, -2.6f), R.u, -a.hurt * 4), 1.9f, 0.6f, MT_D);
        e->part = 14;
    }
    if (old) { e->part = 17; limb(e, at(&B, -6.2f, 5, 4), at(&B, -8.2f, -1, 1), 0.7f, 0.5f, MT_E); limb(e, at(&B, 4, 6, -7), at(&B, 7, 13, -11), 0.7f, 0.6f, MT_WOOD); limb(e, at(&B, 6.6f, 12, -10.4f), at(&B, 8, 16, -12), 1.2f, 0.9f, MT_WHITE); }    /* old scars, and an arrow it kept */
}
static void wisp(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = glowing(0x58b8f4); m[MT_B] = glowing(0x9ce4ff); m[MT_WHITE] = glowing(0xf0fdff); m[MT_C] = glowing(0x3c7ce0); m[MT_EYE] = matte(0x1c2a68); for (int i = 0; i < TONES; i++) m[MT_EYE].c[i] = HEX(0x1c2a68); m[MT_D] = glowing(0x86f0e0);
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), r = 7.2f + back * 1.6f + hit * 0.8f - a.fall * 5.5f + a.tele * (1 + sinf(a.w * 3)) - a.hurt * 1.2f;
    Frame B = moved(F, a.hop * 6, 20 + 1.8f * sinf(an == AN_WALK ? a.w : t * 3.6f) - a.fall * 14, hit * 11 - back * 5 - a.hurt * 5);
    for (int i = 0; i < 7; i++) {                       /* flame licks upward */
        float ph = t * 9 + i * 0.9f, x = (i - 3) * 1.9f, h = (12 - fabsf(x) * 1.3f) * (0.8f + 0.25f * sinf(ph)) * (1 - a.fall);
        e->part = (u8)(1 + (i & 1));
        V3 p = at(&B, x, r * 0.3f, -1.5f), q = at(&B, x * 0.7f + sinf(ph) * 1.6f, r * 0.55f + h, -3 - hit * 6);
        limb(e, p, q, 3.2f * r / 7, 0.3f, i & 1 ? MT_C : MT_A);
    }
    e->part = 3; ball(e, B.o, r, MT_A); ball(e, at(&B, 0, 0.6f, 1.0f), r * 0.86f, MT_B); ball(e, at(&B, 0, 0.4f, 2.6f), r * 0.62f, MT_WHITE);
    for (int s = -1; s <= 1; s += 2) {
        limb(e, at(&B, s * 2.5f, 1.8f, r * 0.80f), at(&B, s * 2.5f, a.hurt > 0.2f ? 1.4f : -0.8f, r * 0.84f), 1.1f, 1.1f, MT_EYE);
        if (hit > 0 || back > 0 || a.tele > 0) limb(e, at(&B, s * 4.2f, 4.0f, r * 0.7f), at(&B, s * 1.4f, 2.8f, r * 0.84f), 0.7f, 0.7f, MT_C);
        /* two small hands of light */
        V3 h = at(&B, s * (9.6f + a.tele * 1.5f), -2.6f + 1.6f * sinf(t * 5 + s) + back * 9 + a.tele * 7, 2.4f + hit * 8); ball(e, h, 2.3f, MT_B); ball(e, vmad(h, B.u, 0.2f), 1.4f, MT_WHITE); limb(e, h, vmad(vmad(h, B.u, 4), B.f, -2), 1.6f, 0.2f, MT_A);
    }
    if (hit > 0.2f) { V3 q = at(&B, 0, -2.6f, r * 0.84f); limb(e, vmad(q, B.r, -1), vmad(q, B.r, 1), 1.3f, 1.3f, MT_EYE); }
    for (int i = 0; i < 6; i++) { float ph = t * 3.6f + i * 1.047f, o = 11.5f + 2 * sinf(t * 5 + i) - back * 4; e->part = 6; ball(e, at(&B, cosf(ph) * o, -3 + 4 * sinf(ph * 2), sinf(ph) * o), 0.95f + (i & 1) * 0.4f, i & 1 ? MT_WHITE : MT_D); }
    for (int i = 0; i < 3; i++) ball(e, at(&B, sinf(t * 6 + i) * 2.0f, -r - 2 - i * 3.0f, -1), 2.2f - i * 0.6f, i ? MT_C : MT_A);
}
static void batbeast(Easel *e, Frame F, int an, float t, int pit) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0x845a9c); m[MT_B] = matte(0x5a3a78); m[MT_C] = matte(0xc89cc8); m[MT_D] = matte(0xe0b4a8); m[MT_GLOW] = glowing(0xffd850); m[MT_WHITE] = glowing(0xffffff); m[MT_DARK] = matte(0x3a1c34); m[MT_E] = matte(0x9c5c8c); m[MT_EYE] = matte(0x2c1020);
    if (pit) { m[MT_A] = matte(0x9c7858); m[MT_B] = matte(0x6c4c38); m[MT_C] = matte(0xd8b088); m[MT_E] = matte(0xa87858); m[MT_DARK] = matte(0x3c2818); }
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), fl = sinf(t * (an == AN_WALK ? 22.4f : 18.85f));
    const Move *mv = &BMOVES[an];
    float beats = mv->loop ? floorf(mv->len / 0.33f + 0.5f) / mv->len : 3;
    fl = sinf(6.2831853f * beats * t);
    float flap = back > 0.1f ? 0.95f : hit > 0.3f ? -0.5f : fl * 0.75f + 0.1f;
    Frame B = turned(moved(F, 0, 22 - fl * 1.6f + back * 7 - hit * 7 - a.fall * 18, hit * 12 - back * 4 - a.hurt * 5 - a.hop * 8), hit * 0.7f - back * 0.35f - a.hurt * 0.4f + 0.12f, a.fall * 1.6f, 0);
    e->part = 1;
    egg(e, &B, 5.4f, 6.6f, 5.0f, MT_A, NULL, NULL); { Frame q = moved(B, 0, -1.4f, 1.9f); egg(e, &q, 3.9f, 4.8f, 3.6f, MT_C, NULL, NULL); }
    for (int s = -1; s <= 1; s += 2) {
        e->part = (u8)(2 + (s > 0));
        float w = flap * (1 - a.fall) - a.fall * 0.9f, u = w * 1.2f + 0.35f;
        V3 sh = at(&B, s * 4.0f, 2.8f, -0.8f), el = vadd(sh, vadd(vmul(B.r, s * cosf(w) * 9.5f), vmul(B.u, sinf(w) * 9.5f + 2.6f))), tip = vadd(el, vadd(vmul(B.r, s * cosf(u) * 13), vmad(vmul(B.u, sinf(u) * 13), B.f, -2)));
        V3 f1 = vadd(el, vadd(vmul(B.r, s * 9.0f), vmad(vmul(B.u, sinf(u) * 6 - 9.5f), B.f, -3.5f))), f2 = vadd(el, vadd(vmul(B.r, s * 1.6f), vmad(vmul(B.u, sinf(w) * 2 - 11.5f), B.f, -3.5f))), rt = at(&B, s * 3.4f, -4.4f, -1.6f);
        V3 n1 = vlerp(vlerp(tip, f1, 0.5f), el, 0.22f), n2 = vlerp(vlerp(f1, f2, 0.5f), el, 0.26f), n3 = vlerp(vlerp(f2, rt, 0.5f), el, 0.24f);
        flat3(e, el, tip, n1, MT_E, 0); flat3(e, el, n1, f1, MT_E, -0.08f); flat3(e, el, f1, n2, MT_E, 0.03f); flat3(e, el, n2, f2, MT_E, -0.08f); flat3(e, el, f2, n3, MT_E, 0.02f); flat3(e, el, n3, rt, MT_E, -0.05f); flat3(e, el, rt, sh, MT_E, 0);
        limb(e, sh, el, 1.7f, 1.2f, MT_B); limb(e, el, tip, 1.15f, 0.4f, MT_B); limb(e, el, f1, 0.7f, 0.35f, MT_B); limb(e, el, f2, 0.7f, 0.35f, MT_B); limb(e, el, vmad(vmad(el, B.u, 2.6f), B.f, 1), 0.8f, 0.2f, MT_WHITE);
        V3 ft = at(&B, s * 2, -6, 0.6f); limb(e, ft, vadd(vmad(ft, B.u, -2.6f), vmul(B.f, 1 + hit * 5)), 1.1f, 0.8f, MT_B);
    }
    Frame H = turned(moved(B, 0, 6.6f, 2.0f), -hit * 0.5f + back * 0.2f, 0, 0);
    e->part = 5; egg(e, &H, 5.6f, 5.0f, 5.0f, MT_A, NULL, NULL); { Frame q = moved(H, 0, -1.4f, 4.0f); egg(e, &q, 2.6f, 2.0f, 2.0f, MT_C, NULL, NULL); ball(e, at(&q, 0, 0.9f, 1.8f), 0.8f, MT_DARK); }
    if (hit > 0.1f || an == AN_CAST) { V3 q = at(&H, 0, -3.8f, 3.8f); limb(e, vmad(q, H.r, -1.1f), vmad(q, H.r, 1.1f), 1.6f, 1.6f, MT_EYE); }
    for (int s = -1; s <= 1; s += 2) {
        eye(e, at(&H, s * 2.8f, 1.0f, 3.9f), 1.35f, MT_GLOW); ball(e, at(&H, s * 2.6f, 0.9f, 5.1f), 0.5f, MT_EYE);
        limb(e, at(&H, s * 1.2f, -2.8f, 5.2f), at(&H, s * 1.2f, -5.0f, 5.4f), 0.65f, 0.15f, MT_WHITE);
        e->part = (u8)(6 + (s > 0)); V3 b0 = at(&H, s * 3.4f, 3.0f, 0), b1 = at(&H, s * (6.6f + hit), 11.0f - a.hurt * 4, -2); limb(e, b0, b1, 2.5f, 0.5f, MT_A); limb(e, vmad(b0, H.f, 1.6f), vmad(vlerp(b0, b1, 0.7f), H.f, 1.1f), 1.5f, 0.5f, MT_D); e->part = 5;
    }
}
static int brass_face(const void *arg, V3 q) {           /* two round lamps, and a slot for tickets */
    (void)arg;
    float ax = fabsf(q.x);
    if (q.z > 0) {
        float r = hypotf(ax - 0.38f, q.y - 0.08f);
        if (r < 0.31f) return r < 0.19f ? MT_GLOW : MT_GOLD;
        if (q.y < -0.34f && q.y > -0.46f && ax < 0.42f) return MT_EYE;
    }
    if (fabsf(q.y - 0.52f) < 0.05f) return MT_GOLD;
    return MT_WHITE;
}
static int coat_skin(const void *arg, V3 q) { (void)arg; if (q.z > 0 && fabsf(q.x) < 0.30f) return fabsf(sinf(q.y * 7)) > 0.45f ? MT_WHITE : MT_EYE; if (q.z > 0 && fabsf(q.x) < 0.40f) return MT_GOLD; return MT_A; }
/* a clerk made of brass, wound up long ago and still collecting */
/* dig: 1 a digger from the quarry, with a helmet, a lamp and a pick; 2 their foreman, larger, in red */
static void clerk(Easel *e, Frame F, int an, float t, int dig) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0x3c7478); m[MT_B] = matte(0x2c4a5c); m[MT_C] = matte(0xa4543c); m[MT_D] = matte(0x54404c); m[MT_WHITE] = metal(0xd09a50); m[MT_GOLD] = metal(0xe8c070); m[MT_EYE] = matte(0x201c34); for (int i = 0; i < TONES; i++) m[MT_EYE].c[i] = HEX(0x201c34); m[MT_GLOW] = glowing(0xffe8a0); m[MT_GLOW2] = glowing(0xffc85c); m[MT_E] = matte(0x6c9c50); m[MT_WOOD] = matte(0x8c6444);
    if (dig) { m[MT_A] = matte(dig == 2 ? 0x8c3830 : 0x4c6078); m[MT_B] = matte(dig == 2 ? 0xc89040 : 0x8c6440); m[MT_D] = matte(0x4c3c34); m[MT_STEEL] = metal(0x9ca4b0); m[MT_WOOD] = matte(0x8c6440); m[MT_GLOW] = glowing(0xffe8a0); }
    if (dig == 2) { e->k *= 1.28f; F.o = vmul(F.o, 1 / 1.28f); }
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), s1 = a.walk * sinf(a.w);
    Frame R = moved(F, 0, 0, hit * 8 - back * 3 - a.hurt * 4 - a.hop * 7), up = R;
    Frame H = moved(R, 0, 16 - a.fall * 11 + 0.5f * a.breath - back * 1.5f, 0), T = turned(H, 0.24f + hit * 0.45f - back * 0.2f - a.hurt * 0.5f + a.fall * 0.7f, s1 * 0.12f, (back - hit) * 0.55f);
    V3 fr = at(&R, 2.8f, 1.8f + a.walk * fmaxf(0, cosf(a.w)) * 2, s1 * 5 + hit * 4), fl = at(&R, -2.8f, 1.8f + a.walk * fmaxf(0, -cosf(a.w)) * 2, -s1 * 5 - hit * 3);
    for (int s = 0; s < 2; s++) { V3 f = s ? fl : fr, h = at(&H, s ? -2.4f : 2.4f, 0, 0); e->part = (u8)(1 + s); V3 k = bend(h, &f, 7.8f, 7.6f, R.f); limb(e, h, k, 1.5f, 1.3f, MT_WHITE); ball(e, k, 1.7f, MT_WHITE); limb(e, k, f, 1.3f, 1.0f, MT_WHITE); limb(e, f, vmad(vmad(f, R.f, 3.6f), R.u, -0.7f), 1.8f, 1.4f, MT_D); }
    e->part = 3; Frame q = moved(T, 0, 8.4f, 0); egg(e, &q, 5.2f, 5.8f, 3.9f, MT_A, coat_skin, NULL);
    limb(e, at(&H, 0, 0, 0), at(&T, 0, 6, 0), 3.2f, 3.8f, MT_A);
    e->part = 4; skirt(e, &H, fr, fl, dig ? 5.5f : 13.5f, 4.0f, 3.5f, dig ? 5.0f : 7.2f, t, 0.2f + a.walk * 0.5f + hit * 0.7f, MT_A, MT_B, 1);      /* the diggers wear a short apron */
    for (int i = 0; i < 5 && !dig; i++) { V3 p = at(&T, (i - 2) * 2.2f, 5 + (i % 2) * 5, 4); limb(e, p, vmad(vmad(p, up.u, -5 - i % 3 * 2), up.r, sinf(t * 4 + i)), 0.7f, 0.35f, MT_E); }     /* weed */
    /* lantern hand, ledger hand */
    V3 sr = at(&T, 5.0f, 11, 0), sl = at(&T, -5.0f, 11, 0);
    V3 hr = at(&T, 6.6f - hit * 6, 4 + back * 13 - hit * 1.0f + a.tele * 9, 6 + hit * 5 - back * 7), hl = at(&T, -4.6f, 4.0f, 6.5f);
    if (a.fall > 0) { hr = vlerp(hr, at(&T, 10, 2, 2), a.fall); }
    e->part = 6; V3 el = bend(sr, &hr, 7, 7, vmad(vmul(T.u, -1), T.r, 0.4f)); limb(e, sr, el, 2.5f, 2.2f, MT_A); limb(e, el, vlerp(el, hr, 0.6f), 2.3f, 2.8f, MT_A); limb(e, vlerp(el, hr, 0.6f), hr, 0.9f, 0.9f, MT_WHITE); ball(e, hr, 1.6f, MT_WHITE);
    V3 sw = vnorm(vadd(vmul(up.u, -1), vadd(vmul(R.f, -hit * 1.3f + back * 0.8f), vmul(R.r, 0.2f * sinf(t * 4))))), ln = vmad(hr, sw, 8);
    if (dig) {                                          /* a pick, and a fist */
        V3 w = vnorm(dirof(&T, v3(0.1f - hit * 0.3f, 0.75f + back * 0.4f - hit * 1.0f + a.tele * 0.5f, 0.6f - back * 1.3f + hit * 0.6f))), top = vmad(hr, w, 12), n = vnorm(vcross(T.r, w));
        if (a.fall > 0) { w = vnorm(vlerp(w, R.r, a.fall)); top = vmad(hr, w, 12); }
        e->part = 7; limb(e, vmad(hr, w, -4.5f), vmad(top, w, 1.2f), 0.9f, 1.0f, MT_WOOD); ball(e, top, 1.5f, MT_STEEL);
        for (int s = -1; s <= 1; s += 2) { V3 b = vmad(vmad(top, n, s * 4.2f), w, -0.6f), c = vmad(vmad(top, n, s * 8.0f), w, -3.0f); e->part = 8; limb(e, top, b, 1.3f, 1.0f, MT_STEEL); limb(e, b, c, 1.0f, 0.25f, MT_STEEL); }
    } else { e->part = 7; limb(e, hr, vmad(hr, sw, 4), 0.45f, 0.45f, MT_GOLD); limb(e, vmad(hr, sw, 4.2f), vmad(hr, sw, 5.2f), 1.0f, 2.6f, MT_GOLD); limb(e, vmad(ln, sw, 3.4f), vmad(ln, sw, 4.0f), 2.7f, 2.4f, MT_GOLD); e->part = 8; limb(e, vmad(ln, sw, -1.2f), vmad(ln, sw, 1.8f), 2.3f, 2.5f, MT_GLOW2); }
    e->part = 9; el = bend(sl, &hl, 7, 7, vmad(vmul(T.u, -1), T.r, -0.4f)); limb(e, sl, el, 2.5f, 2.2f, MT_A); limb(e, el, vlerp(el, hl, 0.7f), 2.3f, 2.8f, MT_A); ball(e, hl, 1.6f, MT_WHITE);
    if (!dig) { V3 c = vadd(hl, vadd(vmul(T.u, 2.4f), vmul(T.f, 0.6f))), w = vmul(T.r, 3.8f), h = vadd(vmul(T.u, 4.6f), vmul(T.f, 1.0f)), d = vmul(T.f, 1.5f); e->part = 10;
      flat4(e, vsub(vsub(c, w), h), vsub(vadd(c, w), h), vadd(vadd(c, w), h), vadd(vsub(c, w), h), MT_C, 0); c = vadd(c, d); flat4(e, vsub(vsub(c, w), h), vsub(vadd(c, w), h), vadd(vadd(c, w), h), vadd(vsub(c, w), h), MT_C, 0.12f);
      V3 a0 = vadd(vsub(c, w), h), a1 = vadd(vadd(c, w), h); flat4(e, a0, a1, vsub(a1, d), vsub(a0, d), MT_WHITE, 0.2f); ball(e, vadd(c, vmul(T.f, 0.2f)), 1.3f, MT_GOLD); }
    Frame K = turned(moved(T, 0, 18.6f, 1.6f), 0.05f - T.f.y * 0 + 0.1f * sinf(t * 2.4f) - a.hurt * 0.4f, 0.12f * sinf(t * 2.1f) + a.fall * 0.8f, (hit - back) * 0.4f);
    limb(e, at(&T, 0, 12, 0), at(&K, 0, -3, -1), 1.3f, 1.2f, MT_WHITE);
    e->part = 11; egg(e, &K, 5.7f, 5.9f, 5.7f, MT_WHITE, brass_face, NULL); { Frame j = moved(K, 0, -4.6f - fmaxf(hit, a.tele * 0.6f) * 1.6f, 1.6f); e->part = 12; egg(e, &j, 3.7f, 1.7f, 3.8f, MT_WHITE, NULL, NULL); }
    if (dig) {                                          /* a round helmet with a brim, and the lamp on its front */
        e->part = 13; Frame h1 = turned(moved(K, 0, 2.6f, -0.2f), -0.1f, 0, 0), dome = moved(h1, 0, 1.6f, 0), lamp = moved(h1, 0, 2.6f, 5.6f);
        egg(e, &h1, 7.4f, 0.9f, 7.6f, MT_B, NULL, NULL); egg(e, &dome, 6.2f, 4.8f, 6.2f, MT_B, NULL, NULL); limb(e, at(&h1, 0, 6.2f, -4.4f), at(&h1, 0, 6.4f, 2.6f), 0.9f, 0.9f, MT_GOLD);
        e->part = 14; limb(e, at(&lamp, 0, 0, -1), at(&lamp, 0, 0, 1.2f), 1.8f, 2.4f, MT_GOLD); ball(e, at(&lamp, 0, 0, 1.6f), 1.8f, MT_GLOW);
        return;
    }
    e->part = 13; Frame h1 = turned(moved(K, 0, 3.8f, -0.4f), -0.12f, 0.1f, 0); egg(e, &h1, 8.4f, 1.1f, 8.0f, MT_B, NULL, NULL); limb(e, at(&h1, 0, 0.5f, 0), at(&h1, 0.6f, 7.0f, -0.6f), 5.3f, 4.6f, MT_B); { Frame b = moved(h1, 0, 1.9f, 0); egg(e, &b, 5.8f, 1.1f, 5.7f, MT_C, NULL, NULL); }
}
static int plate_skin(const void *arg, V3 q) { (void)arg; if (q.z > 0 && fabsf(q.x) < 0.09f) return MT_GOLD; if (fabsf(q.y + 0.30f) < 0.08f || fabsf(q.y - 0.62f) < 0.07f) return MT_GOLD; if (q.z > 0 && hypotf(q.x, q.y - 0.18f) < 0.24f) return hypotf(q.x, q.y - 0.18f) < 0.15f ? MT_GLOW : MT_GOLD; return MT_A; }
static int visor_skin(const void *arg, V3 q) { (void)arg; if (q.z > 0 && fabsf(q.y - 0.02f - fabsf(q.x) * 0.22f) < 0.13f && fabsf(q.x) < 0.74f) return fabsf(q.x) > 0.16f && fabsf(q.x) < 0.52f ? MT_GLOW : MT_EYE; if (q.z > 0 && q.y < -0.25f && fabsf(sinf(q.x * 9)) < 0.28f) return MT_EYE; if (fabsf(q.x) < 0.09f && q.y > 0) return MT_GOLD; return MT_STEEL; }
/* the keeper of the flooded tollhouse, and the bell he carries */
static void warden(Easel *e, Frame F, int an, float t, int quarry) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = metal(0x5c5a80); m[MT_B] = matte(0x4a2c64); m[MT_C] = matte(0x8c3444); m[MT_D] = matte(0x34304c); m[MT_STEEL] = metal(0x8c90b0); m[MT_GOLD] = metal(0xe0a840); m[MT_WHITE] = matte(0xdcd0b4); m[MT_EYE] = matte(0x181020); for (int i = 0; i < TONES; i++) m[MT_EYE].c[i] = HEX(0x181020); m[MT_GLOW] = glowing(0xffd880); m[MT_WOOD] = matte(0x6c5040); m[MT_E] = matte(0x5c8c5c); m[MT_DARK] = matte(0x241c30);
    if (quarry) { m[MT_A] = metal(0xa87c44); m[MT_B] = matte(0x5c4430); m[MT_C] = matte(0x3c5878); m[MT_D] = matte(0x4c3c34); m[MT_STEEL] = metal(0xb89058); m[MT_WHITE] = matte(0xd8c8a8); m[MT_E] = metal(0x8c949c); }
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), s1 = a.walk * sinf(a.w), rise = a.tele;
    e->k *= 1.62f; F.o = vmul(F.o, 1 / 1.62f);
    Frame R = moved(F, 0, 0, hit * 6 - back * 2 - a.hurt * 1.5f);
    Frame H = moved(R, 0, 15 - a.fall * 9 + 0.4f * a.breath - back * 1.2f - hit * 1.5f + a.walk * fabsf(cosf(a.w)), 0), T = turned(H, 0.14f + hit * 0.4f - back * 0.22f - rise * 0.16f - a.hurt * 0.25f + a.fall * 0.9f, s1 * 0.08f, (back - hit) * 0.5f);
    V3 fr = at(&R, 4.4f, 2 + a.walk * fmaxf(0, cosf(a.w)) * 2.6f, s1 * 5 - 1 + hit * 4), fl = at(&R, -4.4f, 2 + a.walk * fmaxf(0, -cosf(a.w)) * 2.6f, -s1 * 5 + 1 - hit * 2);
    for (int s = 0; s < 2; s++) { V3 f = s ? fl : fr, h = at(&H, s ? -3.4f : 3.4f, 0, 0); e->part = (u8)(1 + s); V3 k = bend(h, &f, 7.4f, 7.2f, R.f); limb(e, h, k, 3.6f, 3.0f, MT_D); limb(e, k, f, 3.2f, 2.9f, MT_A); ball(e, vmad(k, R.f, 1), 3.0f, MT_GOLD); limb(e, f, vmad(vmad(f, R.f, 4.2f), R.u, -0.8f), 2.9f, 2.0f, MT_STEEL); }
    e->part = 3; cape(e, &T, &R, 0.12f + a.walk * 0.25f + hit * 0.5f + rise * 0.4f + 0.05f * a.breath, t, 7.4f, 11.5f, 25, MT_B, MT_C);
    e->part = 4; limb(e, at(&H, 0, 0, 0), at(&T, 0, 6, 0), 5.4f, 6.0f, MT_D); skirt(e, &H, fr, fl, 9, 5.8f, 4.8f, 8.4f, t, 0.1f + hit * 0.5f, MT_C, MT_GOLD, 1);
    e->part = 5; Frame q = moved(T, 0, 8.8f, 0.3f); egg(e, &q, 8.6f, 7.2f, 6.4f, MT_A, plate_skin, NULL);
    for (int s = -1; s <= 1; s += 2) { e->part = (u8)(6 + (s > 0)); Frame p = turned(moved(T, s * 9.0f, 13.4f, 0), 0, s * 0.4f, 0); egg(e, &p, 5.4f, 4.4f, 5.6f, MT_STEEL, NULL, NULL); p = moved(p, 0, -2.2f, 0); egg(e, &p, 5.5f, 1.5f, 5.7f, MT_GOLD, NULL, NULL); }
    /* the bell, on a haft in both hands' reach */
    V3 sr = at(&T, 8.6f, 12.2f, 0), sl = at(&T, -8.6f, 12.2f, 0);
    V3 hr = at(&T, 8.6f - hit * 7, 3 + back * 16 - hit * 2 + rise * 18, 6 + hit * 7 - back * 8 - rise * 2), hl = at(&T, -7.4f + hit * 2, 1.6f + rise * 4, 5.5f);
    if (a.fall > 0) hr = vlerp(hr, at(&R, 12, 3, 4), a.fall);
    V3 w = vnorm(dirof(&T, v3(0.12f - hit * 0.5f, 0.55f + back * 0.6f - hit * 0.75f + rise * 1.2f, 0.75f - back * 1.5f + hit * 0.4f - rise * 0.6f)));
    if (a.fall > 0) w = vnorm(vlerp(w, R.r, a.fall));
    e->part = 8; V3 el = bend(sr, &hr, 8, 7.6f, vmad(vmul(T.u, -1), T.r, 0.5f)); limb(e, sr, el, 3.2f, 2.7f, MT_D); limb(e, el, hr, 3.0f, 2.8f, MT_A); ball(e, el, 2.9f, MT_GOLD); ball(e, hr, 2.7f, MT_STEEL);
    e->part = 9; el = bend(sl, &hl, 8, 7.6f, vmad(vmul(T.u, -1), T.r, -0.5f)); limb(e, sl, el, 3.2f, 2.7f, MT_D); limb(e, el, hl, 3.0f, 2.8f, MT_A); ball(e, el, 2.9f, MT_GOLD); ball(e, hl, 2.7f, MT_STEEL);
    e->part = 10; V3 top = vmad(hr, w, 12); limb(e, vmad(hr, w, -6), top, 1.1f, 1.1f, MT_WOOD); ball(e, vmad(hr, w, -6.4f), 1.6f, MT_GOLD);
    if (quarry) {                                       /* a mason's maul: a block of stone, banded with iron */
        V3 n = vnorm(vcross(T.r, w)), a0 = vmad(vmad(top, w, 3), n, -8), a1 = vmad(vmad(top, w, 3), n, 8);
        e->part = 11; limb(e, a0, a1, 5.6f, 5.6f, MT_WHITE); e->part = 12; for (int s = -1; s <= 1; s += 2) { V3 c = vmad(vmad(top, w, 3), n, s * 6.0f); limb(e, vmad(c, n, -0.8f), vmad(c, n, 0.8f), 6.3f, 6.3f, MT_E); }
        ball(e, vmad(top, w, 3), 6.2f, MT_E);
    } else { float tl = rise > 0 ? 0.5f * sinf(a.w * 2) : 0.12f * sinf(t * 3); V3 d = vnorm(vadd(w, vmul(R.r, tl))); static const float bell[8] = {2.6f, 4.4f, 5.0f, 5.3f, 5.7f, 6.4f, 7.6f, 9.0f};
      V3 b0 = vmad(top, d, 0.5f), b3 = vmad(top, d, 13.4f);
      e->part = 11; ball(e, b0, 2.7f, MT_GOLD); lathe(e, b0, b3, bell, 8, MT_GOLD, MT_STEEL);
      for (int i = 0; i < 2; i++) { float r2[3] = {5.55f, 5.75f, 5.9f}; if (i) { r2[0] = 5.25f; r2[1] = 5.3f; r2[2] = 5.35f; } lathe(e, vmad(top, d, i ? 4.0f : 6.8f), vmad(top, d, i ? 4.9f : 8.4f), r2, 3, MT_C, MT_C); }
      e->part = 13; V3 cl = vmad(vmad(b3, d, 1.4f), R.r, -tl * 5); limb(e, vmad(top, d, 5), cl, 0.8f, 0.8f, MT_DARK); ball(e, cl, 2.6f, MT_DARK); }
    Frame K = turned(moved(T, 0, 19.4f, 1.4f), -T.f.y * 0 - 0.05f + hit * -0.25f + rise * -0.1f, a.fall * 0.5f, (hit - back) * 0.35f);
    e->part = 14; limb(e, at(&T, 0, 13, 0), at(&K, 0, -2, -1), 3.4f, 3.0f, MT_D); egg(e, &K, 5.9f, 6.6f, 6.1f, MT_STEEL, visor_skin, NULL);
    e->part = 17; { Frame c = moved(K, 0, 4.2f, 0); egg(e, &c, 5.6f, 1.2f, 5.7f, MT_GOLD, NULL, NULL); for (int i = 0; i < 5; i++) { float g = (i - 2) * 0.62f; limb(e, at(&c, sinf(g) * 5.2f, 0.4f, cosf(g) * 5.2f), at(&c, sinf(g) * 5.9f, 4.4f - abs(i - 2) * 0.6f, cosf(g) * 5.6f), 1.0f, 0.2f, MT_GOLD); } }
    for (int i = 0; i < 4 && !quarry; i++) { V3 p = at(&T, -7 + i * 4.5f, 2, 5.6f); e->part = 18; limb(e, p, vmad(vmad(p, F.u, -6 - i % 2 * 3), F.r, sinf(t * 3 + i)), 0.7f, 0.3f, MT_E); }
}
#include "wilds.h"
static void beast(Easel *e, int kind, int an, float t, float facing) {
    /* a little toward us, so that we see its face */
    if (facing == 2) facing = 1.5f; else if (facing == 6) facing = 6.5f;
    if (kind == M_BAT || kind == M_BAT2) facing += facing == 1.5f ? -0.4f : facing == 6.5f ? 0.4f : 0;
    easel_clear(e, 0.92f);
    if (BMOVES[an].len <= 0) an = AN_IDLE;
    Frame F = standing(facing);
    switch (kind) {
    case M_HOPPER: hopper(e, F, an, t); break;
    case M_BEETLE: beetle(e, F, an, t); break;
    case M_BOAR: boarbeast(e, F, an, t, 0); break;
    case M_THORNBACK: boarbeast(e, F, an, t, 1); break;
    case M_WISP: wisp(e, F, an, t); break;
    case M_BAT: batbeast(e, F, an, t, 0); break;
    case M_BAT2: batbeast(e, F, an, t, 1); break;
    case M_BONES: clerk(e, F, an, t, 0); break;
    case M_DIGGER: clerk(e, F, an, t, 1); break;
    case M_FOREMAN: clerk(e, F, an, t, 2); break;
    case M_MASTER: warden(e, F, an, t, 1); break;
    case M_RAM: hushram(e, F, an, t); break;
    case M_KITE: hillkite(e, F, an, t); break;
    case M_STONE: walkstone(e, F, an, t, 0); break;
    case M_KING: walkstone(e, F, an, t, 1); break;
    case M_CRAB: lampcrab(e, F, an, t, 0); break;
    case M_ECHO: lampcrab(e, F, an, t, 1); break;
    case M_LANTERN: lampcrab(e, F, an, t, 2); break;
    case M_CORAL: walkstone(e, F, an, t, 2); break;
    case M_BELL: driftbell(e, F, an, t); break;
    case M_FOX: hoarfox(e, F, an, t); break;
    case M_LAMPLESS: lampless(e, F, an, t); break;
    case M_CREDITOR: creditor(e, F, an, t); break;
    default: warden(e, F, an, t, 0); break;
    }
    finish(e);
}
/* one that waits without a rider */
static void steed(Easel *e, int coat, int go, float t, float facing) { if (facing == 2) facing = 1.6f; else if (facing == 6) facing = 6.4f; easel_clear(e, FIGSCALE); bird(e, standing(facing), coat, go, t, RIDE[go].len, NULL, NULL); finish(e); }
#endif
