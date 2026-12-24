/* Painted people. Whoever has a turnaround sheet (one figure seen from the
 * front, half right, the side, half away and behind) is not built from limbs
 * and balls: the painting is cut into a head, a body, two arms and two legs
 * (dolls/cut.py), and those move on the same poses as everyone else. This part
 * has the pieces and the skeleton; dollpaint.h puts them on the easel. */
#ifndef VW_DOLL_H
#define VW_DOLL_H

enum { DP_HEAD, DP_BODY, DP_ARM_R, DP_ARM_L, DP_LEG_R, DP_LEG_L, NDP };
/* a piece: where it is on the sheet, and its joints there. Head: neck. Body:
   hips, neck. Arm: shoulder, elbow, hand. Leg: hip, knee, ankle */
typedef struct { short x, y, w, h; float j[3][2]; u8 shade; } DollPiece;      /* shade: on the far side, painted darker */
typedef struct {
    const char *name;
    int w, h;
    float unit;                                         /* sheet pixels for each unit of the figure */
    float thigh, shin, ankle, hipw, neck, shy, shw, upper, fore;             /* its bones, in units */
    DollPiece p[5][NDP];                                /* for each side it was painted from */
    float sh[5][2][2];                                  /* the right and the left shoulder, on the body */
    const u32 *px, *look;                               /* the sheet, and red for skin, green for hair */
} Doll;
static Doll *DOLLS[NJOBS][2];                           /* by job, and man; filled once, before anything is painted */
static const Doll *doll_of(const Look *k) { return DOLLS[k->job % NJOBS][is_man(k)]; }

/* 0 is the right one, 1 the left */
typedef struct { Frame R, H, T, D, G; V3 hip[2], knee[2], ank[2], sh[2], el[2], hand[2], w[2]; } Bones;
/* the pose, for a body with these bones */
static void doll_bones(const Doll *d, const Pose *pose, int man, int an, float facing, Bones *b) {
    Pose mild = *pose;                                  /* a fighter's stance turned half away looks like crossed legs on a painting: turn it half as far */
    if (an != AN_FALL) { mild.yaw -= 0.5f * clampf(mild.yaw, -1, 1); mild.hy *= 0.5f; }
    const Pose *p = &mild;
    float legs = (d->thigh + d->shin) / (2 * THIGH), arms = (d->upper + d->fore) / 13.4f, low = fmaxf(0, -p->pel[1]), high;
    /* a painted leg shows its knee: so they bend about half as far as the poses say, until someone really crouches or kneels */
    if (an != AN_REST && an != AN_FALL && an != AN_WALK) low = low < 4 ? low * 0.45f : fminf(low, 1.8f + (low - 4) * 1.3f);
    high = (hips(p) + fmaxf(0, -p->pel[1]) - low - (an == AN_WALK ? 2.0f : 1.2f)) * legs + d->ankle;
    hero_frames(p, facing, &b->R, &b->H, &b->T, &b->D);
    V3 up = v3(0, cosf(TILT), sinf(TILT)), lift = vmul(up, high - hips(p));
    b->H.o = vadd(b->H.o, lift); b->T.o = vadd(b->T.o, lift); b->R.o = vadd(b->R.o, lift);
    b->D.o = at(&b->T, 0, d->neck, 0);
    b->G = b->R; b->G.o = vmad(b->R.o, up, -high);
    if (fabsf(p->pit) > 0.01f && !(an == AN_FALL && p->pit > 0)) { b->G = b->H; b->G.o = vmad(b->H.o, b->H.u, -high); }
    for (int s = 0; s < 2; s++) {
        const float *f = s ? p->fl : p->fr, *h = s ? p->hl : p->hr, *w = s ? p->wl : p->wr;
        float sg = s ? -1 : 1, was = man ? 8.1f : 5.3f;
        b->hip[s] = at(&b->H, sg * d->hipw, 0, 0);
        b->ank[s] = at(&b->G, f[0] * (man ? 0.95f : 0.9f), f[1] * legs + d->ankle, f[2] * legs);
        b->knee[s] = bend(b->hip[s], &b->ank[s], d->thigh, d->shin, vmad(b->G.f, b->G.r, sg * (an == AN_WALK || an == AN_IDLE ? 0.02f : 0.12f)));
        b->sh[s] = at(&b->T, sg * d->shw, d->shy, 0);
        b->hand[s] = at(&b->T, sg * d->shw + (h[0] - sg * was) * arms, d->shy + h[1] * arms, h[2] * arms);
        b->el[s] = bend(b->sh[s], &b->hand[s], d->upper, d->fore, vadd(vadd(vmul(b->T.u, -1), vmul(b->T.r, 0.08f * sg)), vmul(b->T.f, -0.9f)));
        b->w[s] = vnorm(dirof(&b->T, v3(w[0], w[1], w[2])));
    }
}
#endif
