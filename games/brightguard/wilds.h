/* What lives past Goldenfen: on the open downs and along the shore. Built
 * from the same parts as the monsters in beast.h, which calls them. */
#ifndef VW_WILDS_H
#define VW_WILDS_H

/* a wild sheep of the downs, with more horn than patience */
static void hushram(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0xf0e6d2); m[MT_B] = matte(0xfffaf0); m[MT_C] = matte(0x5a4a5c); m[MT_D] = matte(0x3c3044); m[MT_E] = matte(0xc89a5c); m[MT_WOOD] = matte(0x9c7040); m[MT_EYE] = matte(0x201828); m[MT_GLOW] = glowing(0xffc860); m[MT_WHITE] = glowing(0xffffff); m[MT_BLUSH] = matte(0xb07cb0);
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), reach = an == AN_ART1 ? 17 : 10, gal = a.walk ? sinf(a.w) : 0;
    Frame R = moved(F, 0, 0, hit * reach - back * 6 - a.hurt * 4 - a.hop * 7);
    float rear = an == AN_ART1 ? back * 0.62f : back * 0.18f;
    Frame B = turned(moved(R, 0, 13.6f + a.walk * fabsf(cosf(a.w)) * 1.8f + a.hop * 5 + 0.25f * a.breath + rear * 3, 0), gal * 0.09f + rear - hit * 0.12f - a.hurt * 0.2f, 0, 0);
    if (a.fall > 0) { R = moved(R, 0, -a.fall * 0.4f, 0); B = turned(moved(B, 0, -a.fall * 6.2f, 0), 0, a.fall * 1.45f, 0); }
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 2; i++) {
        float ph = a.w + (i ? 2.6f : 0) + (s > 0 ? 0.6f : 0), z = i ? -7 : 6.6f, sw = a.walk * sinf(ph) * 5.5f + hit * (i ? -5 : 4), up = a.walk * fmaxf(0, cosf(ph)) * 3.6f + (i ? 0 : rear * 13);
        if (!i && s > 0 && an == AN_CAST) { sw = -3 + 4 * sinf(a.w); up = fmaxf(0, cosf(a.w)) * 3; }
        e->part = (u8)(1 + i * 2 + (s > 0));
        V3 h = at(&B, s * 4.2f, -4.0f, z), f = at(&R, s * 4.4f, 1.4f + up, z + sw);
        if (a.fall > 0) f = vlerp(f, at(&B, s * 4.4f, -12.5f, z + 3), a.fall);
        V3 k = bend(h, &f, 5.8f, 5.6f, vmul(R.f, i ? -1 : 1));
        limb(e, h, k, 2.4f, 1.5f, MT_C); limb(e, k, f, 1.4f, 1.2f, MT_C); limb(e, f, vmad(vmad(f, R.f, 1.1f), R.u, -0.3f), 1.6f, 1.4f, MT_D);
    }
    /* the fleece: one great cloud made of small ones, a sprig of heather in it */
    e->part = 6;
    { Frame q = moved(B, 0, 0.4f, -0.6f); egg(e, &q, 7.8f, 7.6f, 10.6f, MT_A, NULL, NULL); }
    for (int i = 0; i < 26; i++) {
        float u = (float)i * 2.39996f, y = 1 - (float)i / 25 * 1.55f, r = sqrtf(fmaxf(0, 1 - y * y));
        e->part = (u8)(6 + i % 3);
        ball(e, at(&B, cosf(u) * r * 7.4f, 0.6f + y * 7.2f, -0.6f + sinf(u) * r * 10.2f), 3.3f + (i % 4) * 0.35f, i % 5 == 1 ? MT_B : MT_A);
    }
    e->part = 9; ball(e, at(&B, 0, 1.4f, -11.6f + 0.6f * sinf(t * 9)), 2.6f, MT_B);
    for (int i = 0; i < 4; i++) limb(e, at(&B, 3.4f + i * 0.6f, 7.4f, -3 + i * 1.1f), at(&B, 4.6f + i * 0.9f, 11.2f - i * 0.4f, -4 + i * 1.5f), 0.45f, 0.9f, MT_BLUSH);
    Frame H = turned(moved(B, 0, 5.0f - rear * 2, 11.8f), 0.22f + rear * 0.5f + back * 0.35f - hit * 0.95f - a.hurt * 0.4f + (an == AN_IDLE ? 0.07f * a.breath : 0), 0, a.hurt * 0.4f);
    e->part = 10; limb(e, at(&B, 0, 2.6f, 8.0f), H.o, 4.6f, 3.8f, MT_A);
    e->part = 11; egg(e, &H, 4.1f, 4.5f, 4.9f, MT_C, NULL, NULL); limb(e, at(&H, 0, -0.8f, 3), at(&H, 0, -2.4f, 7.4f), 3.0f, 2.1f, MT_C); ball(e, at(&H, 0, -1.7f, 9.0f), 1.0f, MT_D);
    ball(e, at(&H, 0, 4.0f, -0.4f), 3.2f, MT_B); ball(e, at(&H, 1.6f, 4.0f, 1.2f), 2.1f, MT_A); ball(e, at(&H, -1.6f, 4.2f, 1.0f), 2.1f, MT_B);
    for (int s = -1; s <= 1; s += 2) {
        eye(e, at(&H, s * 3.1f, 1.2f, 3.6f), 1.15f, hit > 0 || back > 0 || an == AN_CAST ? MT_GLOW : MT_EYE); ball(e, at(&H, s * 2.9f, 1.8f, 4.5f), 0.42f, MT_WHITE);
        limb(e, at(&H, s * 4.0f, 2.9f, 3.0f), at(&H, s * 1.7f, 2.2f, 4.9f), 0.7f, 0.6f, MT_D);
        e->part = (u8)(12 + (s > 0));                   /* the horns go once round and point where it is going */
        V3 p = at(&H, s * 2.8f, 3.6f, -0.6f);
        for (int i = 1; i <= 9; i++) {
            float w = i * 0.62f, r = 5.6f - i * 0.12f;
            V3 q = at(&H, s * (3.0f + i * 0.62f), 0.2f + cosf(w) * r, -1.6f - sinf(w) * r);
            limb(e, p, q, 2.5f - i * 0.21f, 2.4f - i * 0.21f, i & 1 ? MT_E : MT_WOOD); p = q;
        }
        limb(e, at(&H, s * 3.6f, 1.6f, -0.8f), at(&H, s * 7.4f, 0.2f - a.hurt * 2, -2.4f), 1.2f, 0.5f, MT_C);
    }
}
/* a hawk that has learned what shields are for */
static void hillkite(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0x9c5434); m[MT_B] = matte(0xf4dcae); m[MT_C] = matte(0x54304c); m[MT_D] = matte(0xd08444); m[MT_E] = matte(0x7a3c34); m[MT_GOLD] = matte(0xf4b83c); m[MT_GLOW] = glowing(0xffe060); m[MT_EYE] = matte(0x201420); m[MT_WHITE] = glowing(0xffffff);
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp);
    const Move *mv = &BMOVES[an];
    float beats = mv->loop ? fmaxf(1, floorf(mv->len / 0.46f + 0.5f)) / mv->len : 2.2f, fl = sinf(6.2831853f * beats * t), dive = an == AN_ART1 ? 1.5f : 1;
    float flap = back > 0.1f ? 0.95f : hit > 0.3f ? 0.62f : fl * 0.55f + 0.15f;
    Frame B = turned(moved(F, 0, 25 - fl * 1.6f + back * 9 * dive - hit * 10 - a.fall * 21, hit * 13 * dive - back * 6 - a.hurt * 5 - a.hop * 8), (a.walk ? -0.28f : 0.10f) - hit * 0.15f + back * 0.42f - a.hurt * 0.3f, a.fall * 1.7f, 0);
    e->part = 1; egg(e, &B, 4.3f, 4.5f, 7.6f, MT_A, NULL, NULL); { Frame q = moved(B, 0, -1.3f, 1.2f); egg(e, &q, 3.5f, 3.7f, 6.0f, MT_B, NULL, NULL); }
    e->part = 2;                                        /* the forked tail */
    for (int s = -1; s <= 1; s += 2) { V3 r = at(&B, 0, 0.4f, -6), p = at(&B, s * (6.4f + hit * 3), 1.2f + fl, -18), q = at(&B, s * 1.4f, 0.8f + fl, -13); flat3(e, r, p, q, MT_D, 0); flat3(e, at(&B, s * 2.2f, 0.4f, -5), p, r, MT_E, -0.05f); }
    for (int s = -1; s <= 1; s += 2) {
        e->part = (u8)(3 + (s > 0));
        float w = flap * (1 - a.fall) - a.fall * 0.7f, u = w * 1.15f - 0.10f, sweep = hit * 5 + a.walk * 1.5f;
        V3 sh = at(&B, s * 3.2f, 2.2f, 2.4f), el = vadd(sh, vadd(vmul(B.r, s * cosf(w) * 9), vmad(vmul(B.u, sinf(w) * 9 + 1.0f), B.f, 2.2f - sweep * 0.4f))), wr_ = vadd(el, vadd(vmul(B.r, s * cosf(u) * 9), vmad(vmul(B.u, sinf(u) * 9), B.f, -1 - sweep)));
        V3 rt = at(&B, s * 2.8f, 0.6f, -5.0f);
        V3 last = rt;
        for (int i = 0; i <= 8; i++) {                  /* feathers, from the body out to the fingers at the tip */
            float k = (float)i / 8;
            V3 b0 = k < 0.5f ? vlerp(sh, el, k * 2) : vlerp(el, wr_, k * 2 - 1);
            float ln = 9.5f + (k > 0.55f ? (k - 0.55f) * 11 : 0);
            V3 d = vnorm(vadd(vmul(B.f, -1), vadd(vmul(B.r, s * cosf(u) * k * k * 1.9f), vmul(B.u, sinf(u) * k * k * 1.7f))));
            V3 tip = vmad(b0, d, ln), side = vnorm(vcross(d, B.u)), p0 = vmad(vmad(b0, d, ln * 0.55f), side, 1.9f), p1 = vmad(vmad(b0, d, ln * 0.55f), side, -1.9f);
            flat3(e, b0, p0, tip, i & 1 ? MT_D : MT_A, 0.02f); flat3(e, b0, tip, p1, i & 1 ? MT_D : MT_A, -0.07f); if (k > 0.3f) { V3 z = vmad(b0, d, ln * 0.72f); flat3(e, vlerp(z, p0, 0.5f), tip, vlerp(z, p1, 0.5f), MT_C, 0.02f); }
            if (i) flat3(e, b0, last, vmad(b0, d, ln * 0.5f), MT_E, 0);
            last = vmad(b0, d, ln * 0.5f);
        }
        limb(e, sh, el, 2.0f, 1.6f, MT_E); limb(e, el, wr_, 1.6f, 0.7f, MT_E);
        e->part = (u8)(7 + (s > 0));                    /* claws */
        V3 hp = at(&B, s * 1.8f, -3.2f, -1.4f), ft = at(&B, s * 2.4f, -7.4f + hit * 1.5f, 0.5f + hit * 10);
        limb(e, hp, ft, 1.5f, 0.8f, MT_B); for (int i = -1; i <= 1; i++) limb(e, ft, vadd(ft, dirof(&B, v3(i * 1.6f, -2.4f + hit, 1.4f + hit * 2.2f))), 0.75f, 0.2f, MT_GOLD);
    }
    Frame H = turned(moved(B, 0, 3.9f, 7.4f), -0.1f - hit * 0.1f + (a.walk ? 0.25f : 0) - a.hurt * 0.4f, 0, 0);
    e->part = 9; egg(e, &H, 3.9f, 3.8f, 4.2f, MT_B, NULL, NULL); { Frame q = moved(H, 0, 1.4f, -0.8f); egg(e, &q, 3.7f, 3.0f, 3.9f, MT_A, NULL, NULL); }
    for (int i = 0; i < 3; i++) limb(e, at(&H, 0, 3 - i, -2), at(&H, 0, 5.6f - i * 1.6f, -6.4f), 1.1f, 0.2f, MT_C);
    e->part = 10; V3 b0 = at(&H, 0, -0.4f, 3.2f), b1 = at(&H, 0, -0.2f, 6.0f); limb(e, b0, b1, 1.6f, 1.1f, MT_GOLD); limb(e, b1, at(&H, 0, -2.6f, 6.6f), 1.0f, 0.2f, MT_C);
    if (hit > 0.1f || back > 0.1f || an == AN_CAST) limb(e, at(&H, 0, -2.4f, 3.0f), at(&H, 0, -3.4f, 5.0f), 0.9f, 0.3f, MT_GOLD);
    for (int s = -1; s <= 1; s += 2) { e->part = 9; eye(e, at(&H, s * 2.6f, 0.7f, 2.8f), 1.2f, MT_GLOW); ball(e, at(&H, s * 2.7f, 0.6f, 3.6f), 0.55f, MT_EYE); limb(e, at(&H, s * 3.2f, 2.3f, 1.6f), at(&H, s * 1.5f, 1.4f, 4.0f), 0.8f, 0.5f, MT_C); }
}
static int mossy(const void *arg, V3 q) {                /* stone, green on top, and warm in the cracks */
    (void)arg;
    if (q.y > 0.80f - 0.10f * sinf(q.x * 9) || (q.y > 0.45f && q.x * 0.8f + q.z * 0.4f + 0.12f * sinf(q.y * 17) > 0.52f)) return MT_B;
    if (q.z > 0.25f && fabsf(fabsf(q.x) - 0.16f - 0.10f * fabsf(sinf(q.y * 7))) < 0.045f && q.y < 0.12f && q.y > -0.62f) return MT_GLOW;
    return q.y < -0.7f + 0.1f * sinf(q.x * 12) ? MT_C : MT_A;
}
/* a standing stone that has stopped standing. king: the biggest of them */
/* what: 0 of the downs, 1 their king, 2 of coral, from the caves */
static void walkstone(Easel *e, Frame F, int an, float t, int what) {
    int king = what == 1;
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    float g = king ? 1.62f : 1;
    m[MT_A] = matte(king ? 0x8c88a4 : 0xa49c98); m[MT_B] = matte(king ? 0xb89c44 : 0x7ca04c); m[MT_C] = matte(king ? 0x64607c : 0x7c7470); m[MT_D] = matte(king ? 0x9894ac : 0xb4aca4); m[MT_GLOW] = glowing(king ? 0xffb050 : 0x74e8d0); m[MT_WHITE] = glowing(0xfff8e0); m[MT_EYE] = matte(0x2c2438); m[MT_GOLD] = matte(0xd8b04c);
    if (what == 2) { m[MT_A] = matte(0xd88078); m[MT_B] = matte(0x58b0a4); m[MT_C] = matte(0xa85468); m[MT_D] = matte(0xf0a890); m[MT_GLOW] = glowing(0x90f0ff); m[MT_GOLD] = matte(0xf4d4b0); }
    e->k *= g; F.o = vmul(F.o, 1 / g);
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), s1 = a.walk * sinf(a.w), slam = an == AN_ART1;
    Frame R = moved(F, 0, 0, hit * 9 / g - back * 3 - a.hurt * 2 - a.hop * 5);
    Frame B = turned(moved(R, s1 * 0.8f, 16.6f + 0.3f * a.breath + a.walk * fabsf(cosf(a.w)) * 1.3f + back * (slam ? 3.5f : 0.6f) - hit * 1.2f, 0), back * 0.16f - hit * 0.30f - a.hurt * 0.14f, s1 * 0.10f, (back - hit) * (slam ? 0 : 0.4f));
    float gone = a.fall;                                /* it comes apart into what it was */
    for (int s = -1; s <= 1; s += 2) {
        e->part = (u8)(1 + (s > 0));
        Frame q = moved(R, s * (4.4f + gone * 4), 2.6f + a.walk * fmaxf(0, cosf(a.w + (s > 0 ? 3.14f : 0))) * 3, a.walk * sinf(a.w + (s > 0 ? 3.14f : 0)) * 4 + 0.6f);
        egg(e, &q, 3.7f, 2.9f, 4.6f, MT_C, NULL, NULL);
    }
    if (gone > 0) B = turned(moved(B, 0, -gone * 11, -gone * 3), gone * 1.35f, 0, 0);
    e->part = 3; { Frame q = moved(B, 0, -7.4f, 0); egg(e, &q, 6.6f, 4.4f, 5.2f, MT_C, NULL, NULL); }
    e->part = 4; egg(e, &B, 8.0f, 13.4f, 5.6f, MT_A, mossy, NULL);
    { Frame q = moved(B, 0.6f, 9.6f, -0.4f); egg(e, &q, 5.6f, 5.2f, 4.7f, MT_A, mossy, NULL); }
    for (int i = 0; i < 7; i++) limb(e, at(&B, (i - 3) * 1.7f, 11.8f - abs(i - 3) * 0.9f, 0.4f), at(&B, (i - 3) * 2.2f + sinf(t * 2 + i), 16.6f - abs(i - 3) * 1.1f + (i & 1), -0.6f), 0.6f, 0.2f, MT_B);
    /* two lights where eyes would be */
    for (int s = -1; s <= 1; s += 2) { e->part = 5; ball(e, at(&B, s * 2.7f, 5.4f, 4.6f), 1.75f, MT_EYE); if (gone < 0.7f) { ball(e, at(&B, s * 2.7f, 5.4f, 5.6f), 1.1f + 0.35f * a.tele * (1 + sinf(a.w * 3)), MT_GLOW); ball(e, at(&B, s * 2.7f, 5.6f, 6.4f), 0.45f, MT_WHITE); } }
    limb(e, at(&B, -4.6f, 7.8f, 4.0f), at(&B, 4.6f, 7.8f, 4.0f), 1.3f, 1.3f, MT_A);
    /* arms of loose stones, held on by habit */
    for (int s = -1; s <= 1; s += 2) {
        float up = slam ? back * 15 : (s > 0 ? back * 12 : 0), fw = slam ? hit * 10 : (s > 0 ? hit * 10 : hit * 2), dn = slam ? hit * 6 : 0;
        V3 sh = at(&B, s * 8.6f, 4.8f, 0), hd = at(&B, s * (11.6f - fw * 0.45f), -5.4f + up - dn + 0.8f * sinf(t * 2.6f + s) + a.tele * 9, 2 + fw + s1 * s * 3);
        if (gone > 0) hd = vlerp(hd, at(&R, s * 13, 2.4f, 3), gone);
        e->part = (u8)(6 + (s > 0)); ball(e, sh, 3.3f, MT_D);
        for (int i = 1; i < 3; i++) ball(e, vadd(vlerp(sh, hd, i / 3.0f), vmul(B.r, s * 1.6f)), 2.3f - i * 0.15f, i & 1 ? MT_C : MT_D);
        Frame q = B; q.o = hd; e->part = (u8)(8 + (s > 0)); egg(e, &q, 3.7f, 4.4f, 3.9f, MT_A, NULL, NULL); for (int i = 0; i < 3; i++) ball(e, vadd(hd, dirof(&B, v3((i - 1) * 2.2f, -3.2f, 2.0f))), 1.6f, MT_C);
        if (hit > 0.4f || a.tele > 0) ball(e, vadd(hd, dirof(&B, v3(0, 0.6f, 3.5f))), 0.9f, MT_GLOW);
    }
}
/* a hermit crab in the lamp of a lighthouse that fell into the sea */
/* kind: 1 the pale ones in the caves, 2 the oldest of them */
static void lampcrab(Easel *e, Frame F, int an, float t, int kind) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0xe0684c); m[MT_B] = matte(0xf8b088); m[MT_C] = matte(0xa03c44); m[MT_GOLD] = metal(0xc89048); m[MT_GLOW] = glowing(0xffe490); m[MT_GLOW2] = glowing(0xffb848); m[MT_WHITE] = glowing(0xffffff); m[MT_EYE] = matte(0x201828); m[MT_STEEL] = metal(0x6c98a0); m[MT_D] = matte(0x4c8478);
    if (kind) { m[MT_A] = matte(kind == 2 ? 0x3c5c94 : 0x8cb8c4); m[MT_B] = matte(kind == 2 ? 0x90b4d4 : 0xd8ecec); m[MT_C] = matte(kind == 2 ? 0x2c3c6c : 0x54849c); }
    if (kind == 1) { m[MT_GLOW] = glowing(0xa0f4f0); m[MT_GLOW2] = glowing(0x50c8dc); }
    if (kind == 2) { e->k *= 1.9f; F.o = vmul(F.o, 1 / 1.9f); }
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), snap = an == AN_ART1;
    Frame R = moved(F, a.walk * 0.8f * sinf(a.w), 0, hit * 7 - back * 4 - a.hurt * 4 - a.hop * 7);
    Frame B = turned(moved(R, 0, 7.6f + 0.35f * a.breath + a.walk * fabsf(sinf(a.w)) * 0.9f - back * 1.6f + a.hop * 3, 0), back * 0.12f - hit * 0.16f, a.walk * 0.05f * sinf(a.w), 0);
    if (a.fall > 0) B = turned(moved(B, 0, -a.fall * 2.0f, 0), -a.fall * 0.2f, a.fall * 0.9f, 0);
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 3; i++) {
        float ph = a.w + i * 2.1f + (s > 0 ? 3.14f : 0), z = 5 - i * 4.4f, up = a.walk * fmaxf(0, sinf(ph)) * 3, sw = a.walk * cosf(ph) * 2.6f;
        e->part = (u8)(1 + i);
        V3 h = at(&B, s * 5.4f, -1.4f, z), f = at(&R, s * (13.6f - i * 0.6f), 0.8f + up, z * 1.5f + sw);
        if (a.fall > 0) f = vlerp(f, at(&B, s * 9, -5, z * 1.4f), a.fall);
        V3 k = bend(h, &f, 6.8f, 7.4f, vmad(R.u, R.r, s * 0.3f));
        limb(e, h, k, 1.9f, 1.5f, MT_A); ball(e, k, 1.6f, MT_B); limb(e, k, f, 1.5f, 0.5f, MT_C);
    }
    e->part = 5; egg(e, &B, 7.8f, 4.6f, 7.0f, MT_A, NULL, NULL); { Frame q = moved(B, 0, -1.6f, 1.2f); egg(e, &q, 6.8f, 3.4f, 6.2f, MT_B, NULL, NULL); }
    /* the lamp: still lit. It ducks the light when it snaps shut */
    Frame L_ = turned(moved(B, 0, 5.4f, -4.6f), 0.26f + back * 0.14f - hit * 0.12f + 0.03f * sinf(t * 3), 0.05f * sinf(t * 2.2f), 0);
    static const float base_[4] = {7.6f, 8.0f, 7.2f, 6.6f}, glass[4] = {5.6f, 6.0f, 6.0f, 5.6f}, roof[5] = {7.6f, 7.2f, 5.2f, 3.0f, 0.9f};
    e->part = 6; lathe(e, at(&L_, 0, -3.4f, 0), at(&L_, 0, 0.8f, 0), base_, 4, MT_STEEL, MT_GOLD);
    e->part = 7; lathe(e, at(&L_, 0, 0.8f, 0), at(&L_, 0, 10.6f, 0), glass, 4, a.fall > 0.6f ? MT_STEEL : MT_GLOW2, MT_GLOW);
    if (a.fall < 0.6f) for (int i = 0; i < 3; i++) ball(e, at(&L_, 0, 3.4f + i * 1.8f, 3.6f), 3.3f - i * 0.6f, i == 1 ? MT_WHITE : MT_GLOW);
    for (int i = 0; i < 6; i++) { float w = i * 1.0472f + 0.5f; e->part = 8; limb(e, at(&L_, cosf(w) * 6.6f, 0.4f, sinf(w) * 6.6f), at(&L_, cosf(w) * 6.4f, 10.8f, sinf(w) * 6.4f), 0.62f, 0.62f, MT_GOLD); }
    e->part = 9; lathe(e, at(&L_, 0, 10.6f, 0), at(&L_, 0, 17.4f, 0), roof, 5, MT_STEEL, MT_STEEL); ball(e, at(&L_, 0, 18.2f, 0), 1.4f, MT_GOLD);
    for (int i = 0; i < 4; i++) limb(e, at(&L_, 5 - i, 12.2f + i * 0.8f, -3 + i), at(&L_, 7.4f - i * 0.5f, 5.0f + i + sinf(t * 2 + i) * 0.5f, -3.4f + i * 1.2f), 0.9f, 0.4f, MT_D);       /* weed */
    for (int s = -1; s <= 1; s += 2) {
        e->part = (u8)(10 + (s > 0));                   /* eyes on stalks */
        V3 p = at(&B, s * 2.2f, 2.2f, 5.6f), q = at(&B, s * (2.9f + 0.4f * sinf(t * 2.3f + s)), 7.4f - a.hurt * 3 - a.fall * 3, 8.4f); limb(e, p, q, 1.0f, 0.8f, MT_B); ball(e, q, 1.7f, MT_EYE); ball(e, vadd(q, dirof(&B, v3(-0.4f, 0.8f, 1.1f))), 0.55f, MT_WHITE);
        /* one claw large, one small */
        float big = s > 0 ? 1.5f : 0.95f, open = clampf(back * 0.9f + a.tele * (0.5f + 0.5f * sinf(a.w * 4)) + (hit > 0 ? 0 : 0.22f), 0, 1);
        V3 sh = at(&B, s * 6.4f, 0.4f, 4.6f), hd = at(&B, s * (9.6f - hit * 5 - (snap ? hit * 1.5f : 0)), 2.6f + back * 7 + a.tele * 4 + 0.7f * sinf(t * 3 + s), 9 + hit * 8 - back * 2);
        if (a.fall > 0) hd = vlerp(hd, at(&R, s * 12, 2, 10), a.fall);
        e->part = (u8)(12 + (s > 0)); V3 k = bend(sh, &hd, 5.6f, 5.6f, vmad(R.u, R.r, s)); limb(e, sh, k, 2.0f, 1.7f, MT_C); limb(e, k, hd, 1.7f, 1.6f, MT_A);
        Frame q2 = B; q2.o = hd; q2 = turned(q2, 0.2f, 0, -s * 0.35f); { Frame c = moved(q2, 0, 0.4f, 2.4f * big); egg(e, &c, 2.7f * big, 2.6f * big, 3.4f * big, MT_A, NULL, NULL); }
        limb(e, at(&q2, 0, 1.2f, 4.6f * big), at(&q2, 0, (0.7f + open * 3.4f) * big, 9.2f * big), 1.5f * big, 0.35f, MT_A); limb(e, at(&q2, 0, -0.8f, 4.6f * big), at(&q2, 0, (-0.1f - open * 1.6f) * big, 8.8f * big), 1.2f * big, 0.35f, MT_B);
    }
}
static int bell_skin(const void *arg, V3 q) { (void)arg; if (q.y < -0.30f) return -1; float w = atan2f(q.x, q.z); return q.y < -0.14f ? MT_D : fabsf(sinf(w * 4)) < 0.16f && q.y < 0.72f ? MT_B : q.y > 0.80f ? MT_C : MT_A; }
/* comes in with the evening tide, and doesn't stop at the water's edge */
static void driftbell(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = glowing(0xb07ce8); m[MT_B] = glowing(0xecc4ff); m[MT_C] = glowing(0x8858d0); m[MT_D] = glowing(0xff9cd0); m[MT_E] = glowing(0x7ce4f0); m[MT_WHITE] = glowing(0xffffff); m[MT_EYE] = matte(0x34205c); for (int i = 0; i < TONES; i++) m[MT_EYE].c[i] = HEX(0x34205c);
    for (int k = 0; k < 2; k++) { m[k ? MT_C : MT_A].c[1] = m[k ? MT_C : MT_A].c[0] = HEX(k ? 0x5c3ca4 : 0x7c50c0); m[k ? MT_C : MT_A].c[2] = HEX(k ? 0x7048b8 : 0x9466d8); }
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), beat = sinf(an == AN_WALK ? a.w : an == AN_IDLE ? a.w : 6.2831853f * t), sq = beat * 0.10f + back * 0.18f - hit * 0.12f;
    Frame B = turned(moved(F, a.hop * 6, 25 + 1.9f * beat - a.fall * 19 + back * 3 + a.tele * 2, hit * 10 - back * 4 - a.hurt * 5), -a.walk * 0.22f - hit * 0.5f + back * 0.3f + a.hurt * 0.3f, 0.06f * sinf(6.2831853f * t / BMOVES[an].len) + a.fall * 0.5f, 0);
    float w0 = 9.6f * (1 - sq) + a.fall * 2, h0 = 9.0f * (1 + sq) - a.fall * 5;
    /* long arms, trailing or thrown forward */
    for (int i = 0; i < 9; i++) {
        float u = i * 0.698f, r = w0 * 0.62f, ph = t * 6.2831853f / BMOVES[an].len + i * 1.3f, ln = 3.9f + (i % 3) * 0.7f;
        e->part = (u8)(1 + i % 4);
        V3 p = at(&B, cosf(u) * r, -1.5f, sinf(u) * r);
        for (int k = 1; k <= 5; k++) {
            float f = hit * k * 0.85f - a.walk * k * 0.42f + back * -k * 0.3f, dn = 1 - hit * 0.62f - a.fall * 0.75f;
            V3 q = vadd(p, dirof(&B, v3(sinf(ph + k * 0.9f) * 0.8f * (1 - hit * 0.5f) + cosf(u) * (0.35f + a.tele * 1.2f), -ln * dn, sinf(u) * 0.35f + f * 1.3f)));
            if (q.y < 0.8f) q.y = 0.8f;
            limb(e, p, q, 1.15f - k * 0.17f, 1.0f - k * 0.17f, i % 3 == 0 ? MT_E : k & 1 ? MT_D : MT_B); p = q;
        }
        ball(e, p, 0.9f, i % 3 == 0 ? MT_WHITE : MT_D);
    }
    e->part = 6; for (int i = 0; i < 6; i++) { float u = i * 1.047f; ball(e, at(&B, cosf(u) * 3.4f, -2.4f, sinf(u) * 3.4f), 2.5f, MT_D); }
    e->part = 7; { Frame q = moved(B, 0, -1.0f, 0); egg(e, &q, w0 * 0.93f, 2.6f, w0 * 0.93f, MT_C, NULL, NULL); }
    e->part = 8; egg(e, &B, w0, h0, w0, MT_A, bell_skin, NULL);
    for (int i = 0; i < 12; i++) { float u = i * 0.5236f; ball(e, at(&B, cosf(u) * w0 * 0.96f, -h0 * 0.26f, sinf(u) * w0 * 0.96f), 1.5f, i & 1 ? MT_B : MT_D); }
    e->part = 9; ball(e, at(&B, -w0 * 0.42f, h0 * 0.60f, w0 * 0.50f), 1.5f, MT_WHITE); ball(e, at(&B, -w0 * 0.60f, h0 * 0.34f, w0 * 0.54f), 0.8f, MT_WHITE);
    for (int s = -1; s <= 1; s += 2) { V3 q = at(&B, s * 2.9f, 0.9f, w0 * 0.92f); limb(e, q, vmad(q, B.u, a.hurt > 0.2f ? 0.4f : 1.9f), 1.15f, 1.15f, MT_EYE); if (hit > 0 || back > 0 || a.tele > 0) limb(e, at(&B, s * 4.6f, 4.7f, w0 * 0.80f), at(&B, s * 1.7f, 3.5f, w0 * 0.90f), 0.65f, 0.65f, MT_EYE); }
}
/* ---------- on the fell ---------- */
/* a fox the colour of nothing at all, until it is quite close */
static void hoarfox(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0xdce8f6); m[MT_B] = matte(0xffffff); m[MT_C] = matte(0x8ca4c8); m[MT_D] = matte(0x4c5478); m[MT_E] = matte(0xb4c8e4); m[MT_EYE] = matte(0x1c2038); m[MT_GLOW] = glowing(0x78dcff); m[MT_WHITE] = glowing(0xffffff);
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), reach = an == AN_ART1 ? 19 : 12, gal = a.walk ? sinf(a.w) : 0;
    Frame R = moved(F, 0, 0, hit * reach - back * 5 - a.hurt * 4 - a.hop * 8);
    Frame B = turned(moved(R, 0, 11.2f + a.walk * fabsf(cosf(a.w)) * 2.2f + a.hop * 5 + 0.25f * a.breath - back * 2.6f + hit * 2.0f, 0), gal * 0.14f - back * 0.20f + hit * 0.12f - a.hurt * 0.2f, 0, 0);
    if (a.fall > 0) B = turned(moved(B, 0, -a.fall * 6.4f, 0), 0, a.fall * 1.45f, 0);
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 2; i++) {
        float ph = a.w + (i ? 2.8f : 0) + (s > 0 ? 0.5f : 0), z = i ? -6.4f : 6.0f, sw = a.walk * sinf(ph) * 6.5f + hit * (i ? -7 : 8), up = a.walk * fmaxf(0, cosf(ph)) * 3.4f + (i ? 0 : hit * 5);
        e->part = (u8)(1 + i * 2 + (s > 0));
        V3 h = at(&B, s * 2.9f, -2.2f, z), f = at(&R, s * 3.0f, 1.2f + up, z + sw);
        if (a.fall > 0) f = vlerp(f, at(&B, s * 3.2f, -10.5f, z + 3), a.fall);
        V3 k = bend(h, &f, 5.2f, 5.2f, vmul(R.f, i ? -1 : 1));
        limb(e, h, k, 2.3f, 1.3f, MT_A); limb(e, k, f, 1.2f, 1.0f, MT_D); limb(e, f, vmad(f, R.f, 1.8f), 1.3f, 1.0f, MT_D);
    }
    e->part = 5; { Frame q = moved(B, 0, 0.4f, -3.4f); egg(e, &q, 4.3f, 4.5f, 6.2f, MT_A, NULL, NULL); q = moved(B, 0, 0.8f, 4.2f); egg(e, &q, 4.8f, 5.2f, 5.6f, MT_A, NULL, NULL); q = moved(B, 0, -0.8f, 6.8f); egg(e, &q, 3.7f, 4.6f, 3.8f, MT_B, NULL, NULL); }
    for (int i = 0; i < 7; i++) { V3 p = at(&B, 0, 4.6f, 5.4f - i * 2.2f); limb(e, p, vadd(p, vadd(vmul(B.u, 2.6f + back * 2), vmul(B.f, -2.2f))), 1.3f, 0.2f, i & 1 ? MT_E : MT_B); }
    /* a tail as long as the rest of it, with weather at the end */
    { V3 p = at(&B, 0, 1.4f, -8.4f); e->part = 6;
      for (int i = 1; i <= 8; i++) { float k = i / 8.0f, w = sinf(t * 3.2f - i * 0.55f) * (1.2f + 2.8f * k); V3 q = at(&B, w, 1.6f + 7.5f * k * k * (1 - hit * 0.7f) + back * 5 * k, -8.4f - 13 * k); limb(e, p, q, 1.6f + 2.9f * sinf(k * 2.7f), 1.6f + 2.9f * sinf((k + 0.12f) * 2.7f), i > 6 ? MT_WHITE : i > 4 ? MT_B : MT_A); p = q; } }
    Frame H = turned(moved(B, 0, 6.6f - back * 2.2f - hit * 0.8f, 9.6f), 0.18f - hit * 0.3f + back * 0.2f - a.hurt * 0.4f, 0, a.hurt * 0.4f);
    e->part = 7; limb(e, at(&B, 0, 2.6f, 6.4f), H.o, 3.6f, 3.0f, MT_A);
    e->part = 8; egg(e, &H, 4.2f, 3.8f, 4.0f, MT_A, NULL, NULL); limb(e, at(&H, 0, -0.8f, 2.6f), at(&H, 0, -1.8f, 7.6f), 2.2f, 0.9f, MT_B); ball(e, at(&H, 0, -1.6f, 8.6f), 0.9f, MT_D);
    if (hit > 0.2f || an == AN_CAST) limb(e, at(&H, 0, -3.0f, 3.0f), at(&H, 0, -4.2f, 6.0f), 1.0f, 0.6f, MT_D);
    for (int s = -1; s <= 1; s += 2) {
        limb(e, at(&H, s * 2.6f, -1.4f, 1.8f), at(&H, s * 5.6f, -2.8f, -0.6f), 1.9f, 0.3f, MT_B);
        eye(e, at(&H, s * 2.1f, 0.7f, 3.3f), 1.1f, hit > 0 || back > 0 || an == AN_CAST ? MT_GLOW : MT_EYE); ball(e, at(&H, s * 1.9f, 1.2f, 4.2f), 0.4f, MT_WHITE);
        e->part = (u8)(9 + (s > 0)); V3 b0 = at(&H, s * 2.4f, 2.6f, 0), b1 = at(&H, s * (4.2f + a.hurt * 2), 9.6f - a.hurt * 4 - hit * 2, -1.2f - hit * 2); limb(e, b0, b1, 2.0f, 0.3f, MT_A); limb(e, vmad(b0, H.f, 1.1f), vmad(vlerp(b0, b1, 0.6f), H.f, 0.8f), 1.1f, 0.3f, MT_C); e->part = 8;
    }
}
/* somebody, under the snow, whose lamp went out */
static void lampless(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0x4c5c8c); m[MT_B] = matte(0x36426c); m[MT_C] = matte(0xe8f0fc); m[MT_D] = matte(0xe8b494); m[MT_WOOD] = matte(0xc84c40); m[MT_EYE] = matte(0x30283c); m[MT_E] = matte(0x7888b4); m[MT_GOLD] = metal(0xa08858); m[MT_GLOW] = glowing(0xb8e4ff); m[MT_GLOW2] = glowing(0xffd070); m[MT_STEEL] = matte(0x5c6480); m[MT_WHITE] = matte(0xc4d0e4);
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), sway = 0.6f * sinf(t * 1.7f);
    Frame R = moved(F, 0, 0, hit * 9 - back * 3 - a.hurt * 4 - a.hop * 6), T = turned(moved(R, sway * 0.5f, 17.5f - a.fall * 9 + 0.5f * a.breath + a.walk * 0.8f * sinf(a.w * 2), 0), 0.12f + hit * 0.42f - back * 0.16f - a.hurt * 0.4f + a.fall * 0.9f, sway * 0.03f + a.walk * 0.05f * sinf(a.w), (back - hit) * 0.45f);
    /* the coat hangs to the ground, and there is snow along every edge of it */
    static const float r[9] = {3.4f, 5.4f, 6.0f, 6.0f, 6.2f, 6.7f, 7.4f, 8.2f, 9.0f};
    V3 top = at(&T, 0, 10.5f, 0), foot = at(&R, -sway + a.walk * 1.4f * sinf(a.w), 0.8f, -1.5f - hit * 2);
    e->part = 1; lathe(e, top, foot, r, 9, MT_A, MT_C);
    for (int i = 0; i < 7; i++) { float u = i * 0.9f + 0.3f; V3 b = at(&R, cosf(u) * 8.4f, 1.4f, sinf(u) * 8.0f - 1.5f); ball(e, b, 2.0f + (i % 3) * 0.4f, MT_C); }
    for (int i = -1; i <= 1; i++) limb(e, at(&T, i * 1.8f, 6, 5.4f), vadd(vlerp(at(&T, i * 1.8f, 6, 5.4f), foot, 0.85f), vmad(vmul(R.r, i * 4), R.f, 7.2f)), 0.55f, 0.7f, MT_B);
    e->part = 2; for (int s = -1; s <= 1; s += 2) { ball(e, at(&T, s * 5.0f, 8.6f, 0), 3.2f, MT_A); ball(e, at(&T, s * 5.4f, 10.4f, -0.2f), 2.6f, MT_C); }
    /* the arm that holds the lamp up, to be asked about it */
    V3 sr = at(&T, 5.2f, 8.6f, 0.6f), hr = at(&T, 7.6f - hit * 6, 5.5f + back * 11 - hit * 4 + a.tele * 9, 8 + hit * 6 - back * 8);
    if (a.fall > 0) hr = vlerp(hr, at(&R, 11, 5, 4), a.fall);
    e->part = 3; V3 el = bend(sr, &hr, 7, 7, vmad(vmul(T.u, -1), T.r, 0.5f)); limb(e, sr, el, 2.6f, 2.6f, MT_A); limb(e, el, vlerp(el, hr, 0.75f), 2.6f, 3.3f, MT_A); ball(e, hr, 1.6f, MT_WHITE);
    V3 dn = vnorm(vadd(vmul(R.u, -1), vadd(vmul(R.f, -hit * 1.2f + back * 0.7f), vmul(R.r, 0.18f * sinf(t * 2.6f))))), ln = vmad(hr, dn, 8.4f);
    int lit_ = a.fall > 0.55f || an == AN_CAST;
    e->part = 4; limb(e, hr, vmad(hr, dn, 4), 0.45f, 0.45f, MT_GOLD); limb(e, vmad(hr, dn, 4), vmad(hr, dn, 5.4f), 0.8f, 2.9f, MT_STEEL); limb(e, vmad(ln, dn, 3.2f), vmad(ln, dn, 4.0f), 2.9f, 2.6f, MT_STEEL);
    for (int i = 0; i < 4; i++) { V3 o = vadd(vmul(R.r, i & 1 ? 2.2f : -2.2f), vmul(R.f, i & 2 ? 2.2f : -2.2f)); limb(e, vadd(vmad(ln, dn, -2.8f), o), vadd(vmad(ln, dn, 3.2f), o), 0.45f, 0.45f, MT_GOLD); }
    e->part = 5; limb(e, vmad(ln, dn, -1), vmad(ln, dn, 1.8f), 1.7f, 1.9f, lit_ ? MT_GLOW2 : MT_B);
    V3 sl = at(&T, -5.2f, 8.6f, 0.6f), hl = at(&T, -5.6f + hit * 2, -1.5f + a.tele * 9, 4.5f + a.tele * 4); e->part = 6; el = bend(sl, &hl, 7, 7, vmad(vmul(T.u, -1), T.r, -0.5f)); limb(e, sl, el, 2.6f, 2.6f, MT_A); limb(e, el, vlerp(el, hl, 0.8f), 2.6f, 3.3f, MT_A); ball(e, hl, 1.6f, MT_WHITE);
    /* a hood full of snow, a red scarf, and somebody very cold */
    Frame K = turned(moved(T, 0, 15.2f, 1.2f), 0.14f - a.hurt * 0.3f + 0.05f * sinf(t * 1.3f), 0.10f * sinf(t * 0.9f) + a.fall * 0.5f, (hit - back) * 0.4f);
    e->part = 7; egg(e, &K, 5.8f, 6.4f, 5.9f, MT_A, NULL, NULL); limb(e, at(&K, 0, 4.6f, -1.5f), at(&K, 0, 6.6f, -6.4f), 3.2f, 0.8f, MT_A); { Frame q = moved(K, 0, 5.0f, -0.8f); egg(e, &q, 4.6f, 2.2f, 4.8f, MT_C, NULL, NULL); }
    e->part = 8; { Frame q = moved(K, 0, -0.6f, 2.7f); egg(e, &q, 4.2f, 4.7f, 3.7f, MT_D, NULL, NULL); }
    for (int s = -1; s <= 1; s += 2) { ball(e, at(&K, s * 1.7f, 0.2f, 6.0f), 0.75f, MT_EYE); limb(e, at(&K, s * 1.0f, 1.9f, 6.0f), at(&K, s * 2.6f, 1.5f, 5.6f), 0.4f, 0.35f, MT_C); }
    e->part = 9; { Frame q = moved(K, 0, -4.9f, 1.2f); egg(e, &q, 5.4f, 2.2f, 5.2f, MT_WOOD, NULL, NULL); limb(e, at(&q, 2.6f, -0.5f, 4.4f), at(&q, 3.4f, -6.5f, 4.6f), 1.3f, 1.5f, MT_WOOD); }
}
static int mask_skin(const void *arg, V3 q) { (void)arg; if (q.z > 0) { float dx = (fabsf(q.x) - 0.38f) / 0.20f, dy = (q.y - 0.10f) / 0.09f; if (dx * dx + dy * dy < 1) return MT_EYE; if (fabsf(q.y + 0.46f + q.x * q.x * 0.3f) < 0.05f && fabsf(q.x) < 0.34f) return MT_EYE; if (fabsf(q.x) < 0.05f && q.y < 0.05f && q.y > -0.22f) return MT_WHITE; } return MT_C; }
/* terribly tall, terribly polite */
static void creditor(Easel *e, Frame F, int an, float t) {
    Act8 a = act_of(an, t);
    Mat *m = e->mat;
    m[MT_A] = matte(0x3a3454); m[MT_B] = matte(0x6c2c48); m[MT_C] = matte(0xf4eee4); m[MT_D] = matte(0x242038); m[MT_E] = matte(0x8c3c54); m[MT_GOLD] = metal(0xe8c060); m[MT_STEEL] = metal(0xa8b4d0); m[MT_EYE] = matte(0x181020); for (int i = 0; i < TONES; i++) m[MT_EYE].c[i] = HEX(0x181020); m[MT_WHITE] = matte(0xcfc4bc); m[MT_GLOW] = glowing(0x9cd8ff); m[MT_WOOD] = matte(0x5c3c44); m[MT_DARK] = matte(0x1c182c);
    float hit = fmaxf(a.blow, a.sp), back = fmaxf(-a.blow, -a.sp), s1 = a.walk * sinf(a.w), rise = a.tele;
    e->k *= 1.55f; F.o = vmul(F.o, 1 / 1.55f);
    Frame R = moved(F, 0, 0, hit * 7 - back * 2 - a.hurt * 1.5f);
    Frame H = moved(R, 0, 19 - a.fall * 13 + 0.4f * a.breath - back * 1.0f - hit * 2.0f, 0), T = turned(H, 0.08f + hit * 0.5f - back * 0.2f - rise * 0.12f - a.hurt * 0.25f + a.fall * 0.6f, s1 * 0.05f, (back - hit) * 0.5f);
    V3 fr = at(&R, 2.6f, 1.2f + a.walk * fmaxf(0, cosf(a.w)) * 2.6f, s1 * 7 + hit * 6), fl = at(&R, -2.6f, 1.2f + a.walk * fmaxf(0, -cosf(a.w)) * 2.6f, -s1 * 7 - hit * 4);
    for (int s = 0; s < 2; s++) { V3 f = s ? fl : fr, h = at(&H, s ? -2.0f : 2.0f, 0, 0); e->part = (u8)(1 + s); V3 k = bend(h, &f, 9.6f, 9.4f, R.f); limb(e, h, k, 1.7f, 1.2f, MT_D); limb(e, k, f, 1.2f, 0.9f, MT_D); limb(e, f, vmad(vmad(f, R.f, 4.4f), R.u, -0.5f), 1.3f, 0.6f, MT_DARK); }
    /* a tail coat, cut for somebody else, some time ago */
    e->part = 3; cape(e, &T, &R, 0.06f + a.walk * 0.2f + hit * 0.4f + rise * 0.3f, t, 4.4f, 6.4f, 21, MT_A, MT_E);
    e->part = 4; limb(e, at(&H, 0, -0.6f, 0), at(&T, 0, 6, 0), 3.2f, 3.4f, MT_A); { Frame q = moved(T, 0, 9.4f, 0.1f); egg(e, &q, 4.7f, 7.0f, 3.6f, MT_A, NULL, NULL); q = moved(T, 0, 8.4f, 1.6f); egg(e, &q, 2.6f, 5.6f, 2.8f, MT_B, NULL, NULL); }
    for (int i = 0; i < 4; i++) ball(e, at(&T, 0, 4.4f + i * 2.4f, 4.5f - fabsf(i - 1.5f) * 0.25f), 0.6f, MT_GOLD);
    for (int s = -1; s <= 1; s += 2) { e->part = (u8)(5 + (s > 0)); limb(e, at(&T, s * 1.5f, 14.4f, 1.6f), at(&T, s * 3.6f, 8.2f, 3.6f), 1.3f, 0.5f, MT_E); ball(e, at(&T, s * 4.8f, 13.4f, 0), 2.4f, MT_A); }
    V3 sr = at(&T, 5.0f, 13.2f, 0), sl = at(&T, -5.0f, 13.2f, 0);
    V3 hr = at(&T, 8.6f - hit * 7, 9 + back * 12 - hit * 4 + rise * 13, 7 + hit * 9 - back * 9 - rise * 2), hl = at(&T, -5.4f, 5.6f + rise * 2, 6.4f);
    if (a.fall > 0) hr = vlerp(hr, at(&R, 11, 6, 5), a.fall);
    e->part = 7; V3 el = bend(sr, &hr, 9, 9, vmad(vmul(T.u, -1), T.r, 0.7f)); limb(e, sr, el, 1.9f, 1.4f, MT_A); limb(e, el, vlerp(el, hr, 0.8f), 1.4f, 1.6f, MT_A); ball(e, vlerp(el, hr, 0.84f), 1.7f, MT_C); ball(e, hr, 1.4f, MT_C);
    e->part = 8; el = bend(sl, &hl, 9, 9, vmad(vmul(T.u, -1), T.r, -0.7f)); limb(e, sl, el, 1.9f, 1.4f, MT_A); limb(e, el, vlerp(el, hl, 0.8f), 1.4f, 1.6f, MT_A); ball(e, hl, 1.4f, MT_C);
    { V3 c = vadd(hl, vadd(vmul(T.u, 2.6f), vmul(T.f, 0.8f))), w = vmul(T.r, 3.6f), h = vadd(vmul(T.u, 4.8f), vmul(T.f, 1.0f)), d = vmul(T.f, 1.7f); e->part = 9; flat4(e, vsub(vsub(c, w), h), vsub(vadd(c, w), h), vadd(vadd(c, w), h), vadd(vsub(c, w), h), MT_B, 0); c = vadd(c, d); flat4(e, vsub(vsub(c, w), h), vsub(vadd(c, w), h), vadd(vadd(c, w), h), vadd(vsub(c, w), h), MT_B, 0.12f); V3 a0 = vadd(vsub(c, w), h), a1 = vadd(vadd(c, w), h); flat4(e, a0, a1, vsub(a1, d), vsub(a0, d), MT_C, 0.2f); ball(e, vadd(c, vmul(T.f, 0.2f)), 1.2f, MT_GOLD); }
    /* the scales: a beam that tips toward whoever is to pay */
    { float tip = 0.18f * sinf(t * 1.6f) + hit * 0.7f - back * 0.5f + rise * 0.55f * sinf(t * 9); V3 up = R.u, bm = vnorm(vadd(R.r, vmul(up, tip))), c = vmad(hr, up, 4.4f);
      e->part = 10; limb(e, vmad(hr, up, -2), vmad(c, up, 1.6f), 0.6f, 0.6f, MT_GOLD); ball(e, vmad(c, up, 2.4f), 1.1f, MT_GOLD); limb(e, vmad(c, bm, -9), vmad(c, bm, 9), 0.75f, 0.75f, MT_GOLD);
      for (int s = -1; s <= 1; s += 2) { V3 q = vmad(c, bm, s * 9), d = vnorm(vadd(vmul(up, -1), vadd(vmul(R.f, -hit * 0.9f + back * 0.5f), vmul(R.r, 0.10f * sinf(t * 2.2f + s))))), p = vmad(q, d, 8); e->part = (u8)(11 + (s > 0)); static const float pan[4] = {4.4f, 4.0f, 2.8f, 0.8f};
        for (int k = 0; k < 3; k++) { float u = k * 2.0944f; limb(e, q, vadd(p, vadd(vmul(R.r, cosf(u) * 4), vmul(R.f, sinf(u) * 4))), 0.28f, 0.28f, MT_STEEL); }
        lathe(e, p, vmad(p, d, 2.4f), pan, 4, MT_GOLD, MT_GOLD); if (s > 0 || rise > 0) ball(e, vmad(p, d, -0.6f), 1.8f + rise * 0.8f, MT_GLOW); } }
    Frame K = turned(moved(T, 0, 21.0f, 1.0f), 0.06f - hit * 0.25f + 0.04f * sinf(t * 1.1f), 0.13f * sinf(t * 0.7f) + a.fall * 0.5f, (hit - back) * 0.3f);
    e->part = 14; limb(e, at(&T, 0, 14, 0), at(&K, 0, -3, -0.6f), 1.7f, 1.4f, MT_C); egg(e, &K, 4.0f, 5.6f, 4.0f, MT_C, mask_skin, NULL);
    e->part = 15; { Frame h1 = turned(moved(K, 0, 4.2f, -0.2f), -0.08f, 0.08f, 0); egg(e, &h1, 6.6f, 0.9f, 6.4f, MT_D, NULL, NULL); limb(e, at(&h1, 0, 0.6f, 0), at(&h1, 0.3f, 11.5f, -0.6f), 3.9f, 4.4f, MT_D); Frame b = moved(h1, 0, 1.8f, 0); egg(e, &b, 4.3f, 1.2f, 4.2f, MT_E, NULL, NULL); }
}
#endif
