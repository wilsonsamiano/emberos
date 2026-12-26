/* A hero whose moves were drawn as video clips (films/, cut by films/make.py):
 * whole pictures of the body, from the front, the side and the back. The other
 * side is the same turned over. The hands were drawn empty, and the weapon is
 * painted here as for everyone else (held). What a clip doesn't show, the
 * jointed figure still does (dollpaint.h): riding, sitting, fishing. */
#ifndef VW_FILM_H
#define VW_FILM_H

enum { FI_STILL, FI_RUN, FI_READY, FI_CUT, FI_LUNGE, NFI };
typedef struct { short x, y, w, h; float mx, my, hx, hy, a, l; int over; } Still;       /* the spot between the feet; the right fist, the way of the blade, how much of its length one sees, and whether it is before the body */
typedef struct {
    int w, h; float unit; int skin, hair;               /* so many places of the palette are skin, and then hair */
    u8 n[3][NFI], key[3][4]; float left[3][2];          /* front, side, back. key: arm back, and landed, for the cut and for the lunge */
    u32 pal[256]; Still q[160]; const u8 *px;
} Film;
static Film *FILMS[NJOBS][2];                           /* filled once, before anything is painted */

static const Still *film_shot(const Film *f, int v, int move, float at) {
    int i = 0, n = f->n[v][move];
    for (int k = 0; k < v * NFI + move; k++) i += f->n[k / NFI][k % NFI];
    return &f->q[i + clampi((int)(at + 0.5f), 0, n - 1)];
}
/* which picture of a blow is shown when: the arm goes back, lands with the moment the move does, and returns */
static float blow_at(int an, float t, float len, float hit, float back, float land, float last) {
    float k[14][2] = {{0, 0}, {hit * 0.58f, back}, {hit, land}, {hit + 0.10f, land + 4}, {len, last}};
    int n = 5;
    if (an == AN_ART2) { float q[][2] = {{0, 0}, {0.12f, back}, {0.21f, land}, {0.26f, land + 2}, {0.32f, back}, {0.38f, land}, {0.47f, land + 4}, {len, last}}; memcpy(k, q, sizeof q); n = LEN(q); }
    if (an == AN_ART3) { float q[][2] = {{0, 0}, {0.11f, back}, {0.18f, land}, {0.23f, land - 2}, {0.28f, land + 1}, {0.33f, land - 2}, {0.38f, land + 1}, {0.43f, land - 2}, {0.48f, land + 1}, {0.58f, back}, {0.67f, land}, {0.78f, land + 4}, {len, last}}; memcpy(k, q, sizeof q); n = LEN(q); }
    for (int i = 1; i < n; i++) if (t <= k[i][0]) return k[i - 1][1] + (k[i][1] - k[i - 1][1]) * (t - k[i - 1][0]) / (k[i][0] - k[i - 1][0]);
    return last;
}
static V3 still_at(const Still *q, const Card *c, float x, float y) { return vadd(c->o, vadd(vmul(c->X, x - q->mx), vmul(c->Y, q->my - y))); }
/* the hand once more, over what it holds or hangs beside */
static void film_fist(Easel *e, const Doll *d, const DollPiece *whole, const Look *k, const Still *q, const Card *C) {
    int x0 = clampi((int)q->hx - 9, 0, q->w - 1), y0 = clampi((int)q->hy - 8, 0, q->h - 1), x1 = clampi(x0 + 19, 1, q->w), y1 = clampi(y0 + 17, 1, q->h);
    Pin n[2][NETM];
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { float x = (float)(i ? x1 : x0), y = (float)(j ? y1 : y0); n[j][i] = (Pin){still_at(q, C, x, y), x, y}; n[j][i].p.z += 24; }
    e->part = 12;
    doll_net(e, d, whole, k, n, 2, 2);
}
/* 0: no clip shows this */
static int film_hero(Easel *e, const Film *f, const Look *k, const Pose *p, int an, float t, float facing) {
    static const u8 SEEN[5] = {0, 1, 1, 1, 2}, FOUGHT[5] = {0, 1, 1, 2, 2};
    const Move *m = an == AN_WALK ? &STRIDE : move_of(k->job, an);
    int flip, face = (int)(facing + 0.5f) & 7, side, v, move = FI_READY, blow = 0, last;
    Frame F = standing((float)face);
    side = doll_view(&F, &flip);
    v = an == AN_IDLE || an == AN_WALK ? SEEN[side] : FOUGHT[side];
    float at_ = 0, tip = 0, aim = 0, w = 6.2831853f * t / m->len, breath = 0;
    int aimed = 0;
    switch (an) {
    case AN_IDLE: move = FI_STILL; breath = 0.30f * sinf(w); break;
    case AN_WALK: move = FI_RUN; at_ = (float)((int)(t / m->len * 16 + 0.01f) & 15); break;
    case AN_READY: at_ = (0.5f - 0.5f * cosf(w)) * (f->n[v][FI_READY] - 1); break;
    case AN_CAST: at_ = 3; breath = 0.35f * sinf(w); aimed = 1; aim = 1.45f; break;
    case AN_HURT: tip = 0.26f * clampf(1.2f - t / m->len, 0, 1); break;
    case AN_DODGE: tip = 0.30f * sinf(3.1415927f * clampf(t / m->len, 0, 1)); break;
    case AN_FALL: tip = p->pit > 0.02f ? 1.50f * clampf(p->pit / 1.42f, 0, 1) : 0.18f; move = p->pit > 0.5f ? FI_STILL : FI_READY; break;
    case AN_HIT1: case AN_HIT2: case AN_ART1: case AN_ART2: case AN_ART3: case AN_LOOSE: case AN_CHEER: blow = 1; break;
    default: return 0;
    }
    if (blow) {
        move = (an == AN_HIT2 || an == AN_ART1 || an == AN_ART3 || an == AN_CHEER) && f->n[v][FI_LUNGE] ? FI_LUNGE : FI_CUT;
        const u8 *key = &f->key[v][move == FI_LUNGE ? 2 : 0];
        last = f->n[v][move] - 1;
        if (an == AN_CHEER) { at_ = t < 0.10f || t > m->len - 0.06f ? 0 : (float)key[0] + (v == 2 ? 2 : v == 0 ? 1 : 0); if (at_ > 0) { aimed = 1; aim = 1.5f; } blow = 0; }
        else if (an == AN_LOOSE) { at_ = t < 0.13f ? t / 0.13f * key[1] : t < 0.36f ? (float)key[1] + 2 : (float)last; blow = 0; }
        else at_ = blow_at(an, t, m->len, m->hit, key[0], key[1], (float)last);
    }
    if (!f->n[v][move]) return 0;
    const Still *q = film_shot(f, v, move, at_);
    easel_clear(e, FIGSCALE * (is_man(k) ? 1.08f : 1));
    e->fine = 1;
    hero_mats(e, k);
    /* this one picture, in the skin and hair that were picked */
    u32 pal[256], *px = malloc(sizeof(u32) * (size_t)(q->w * q->h));
    if (!px) { finish(e); return 1; }
    for (int i = 0; i < 256; i++) pal[i] = i ? dyed(0xff000000u | f->pal[i], i <= f->skin ? 0xff0000u : i <= f->skin + f->hair ? 0xff00u : 0, k) : 0;
    for (int y = 0; y < q->h; y++) for (int x = 0; x < q->w; x++) px[y * q->w + x] = pal[f->px[(size_t)(q->y + y) * (size_t)f->w + (size_t)(q->x + x)]];
    Doll d = {.w = q->w, .h = q->h, .unit = f->unit, .px = px};
    DollPiece whole = {.w = q->w, .h = q->h};
    float sx = flip ? -1.0f : 1.0f, lie = an == AN_FALL ? clampf(p->pit / 1.42f, 0, 1) : 0, mid = 27 * lie, c = cosf(tip), s = sinf(tip);
    V3 up = v3(0, cosf(TILT), sinf(TILT)), foot = vmad(F.o, F.f, p->go);
    /* leaning or falling back is away from where one looks; it turns about the feet, and about the hips when it goes all the way down */
    Card C = {&whole, vmad(foot, up, mid * (1 - lie) + 4.5f * lie), vadd(v3(sx * c, 0, 0), vmul(up, s)), vadd(v3(-sx * s, 0, 0), vmul(up, c)), };
    C.X = vmul(C.X, 1 / f->unit); C.Y = vmul(C.Y, 1 / f->unit);
    C.o = vmad(C.o, C.Y, -mid * f->unit);
    e->part = 3;
    Pin n[3][NETM];
    for (int j = 0; j < 3; j++) for (int i = 0; i < 2; i++) {        /* the chest rises; hips and feet stay */
        float x = (float)(i * q->w), y = j == 0 ? 0 : j == 1 ? q->h * 0.46f : (float)q->h;
        n[j][i] = (Pin){vmad(still_at(q, &C, x, y), C.Y, j ? 0 : breath * f->unit), x, y};
        n[j][i].p.z += 3.4f;
    }
    doll_net(e, &d, &whole, k, n, 2, 3);
    if (!e->bare && put_away(e, k->job, an)) {
        /* at the left hip, half way up: before the body when one sees that side of it */
        float hy = q->my * 0.52f, mid_ = 0, m_ = 0;
        const u32 *row = px + (size_t)clampi((int)(q->my * 0.40f), 0, q->h - 1) * (size_t)q->w;
        for (int x = 0; x < q->w; x++) if (row[x]) { mid_ += x; m_++; }
        int near_ = v == 1 && flip;
        V3 hip = vmad(still_at(q, &C, m_ > 0 ? mid_ / m_ : q->mx, hy), F.r, v == 1 ? -1.0f : v ? -5.4f : -6.3f);
        if (v == 1) hip = vmad(hip, F.f, near_ ? -0.6f : 0.6f);
        worn(e, k->job, &F, hip, -1, near_ ? 12 : v == 0 ? 7 : v == 2 ? 4 : -9, near_ ? 12 : v == 2 ? 9 : v == 0 ? -4 : -9);
        if (near_) film_fist(e, &d, &whole, k, q, &C);
    } else if (!e->bare) {
        #define BLADE(q_, a_) v3(sx * cosf((a_) + tip) * (q_)->l, sinf((a_) + tip) * (q_)->l, ((q_)->over ? 1 : -1) * sqrtf(1 - (q_)->l * (q_)->l))
        V3 h = still_at(q, &C, q->hx, q->hy), wr = BLADE(q, aimed ? aim : q->a);
        Frame T = {F.o, v3(0, 0, 1), up, v3(sx, 0, 0)};
        Pose still = *p;
        still.trail = 0;
        h.z += q->over ? 9 : -7;
        held(e, NULL, k->job, is_man(k), &still, an, t, facing, 0, &T, h, h, wr, wr, h, h, NULL);
        if (blow && t < m->len - 0.12f) {               /* the light that follows the blade: from picture to picture where it was a moment ago */
            const u8 *key = &f->key[v][move == FI_LUNGE ? 2 : 0];
            V3 a0 = h, a1 = h;
            for (int i = 0; i <= 14; i++) {
                float u = i / 14.0f, g = blow_at(an, fmaxf(0, t - 0.055f * u), m->len, m->hit, key[0], key[1], (float)last), r = g - floorf(g);
                const Still *q0 = film_shot(f, v, move, floorf(g)), *q1 = film_shot(f, v, move, floorf(g) + 1);
                if (g < key[0] || g > key[1] + 3) break;
                float da = q1->a - q0->a;
                if (da > 3.1415927f) da -= 6.2831853f;
                if (da < -3.1415927f) da += 6.2831853f;
                V3 hand = vlerp(still_at(q0, &C, q0->hx, q0->hy), still_at(q1, &C, q1->hx, q1->hy), r), way = vlerp(BLADE(q0, q0->a + da * r), BLADE(q1, q0->a + da * r), r);
                V3 out = vmad(hand, way, WLEN[k->job] + 2), in = vlerp(vmad(hand, way, WLEN[k->job] * 0.5f), out, 0.95f * u * u);
                out.z = in.z = h.z - 0.6f;
                if (i) flat4(e, a0, a1, out, in, u < 0.45f ? MT_GLOW : MT_GLOW2, 0.2f - u * 0.5f);
                a0 = in; a1 = out;
            }
        }
        if (q->over) {                                  /* the fingers close over the grip */
            film_fist(e, &d, &whole, k, q, &C);
        }
    }
    if (an == AN_CAST || (an == AN_LOOSE && t < 0.2f)) { V3 g = vadd(foot, vadd(v3(sx * f->left[v][0], 0, 0), vmul(up, f->left[v][1] + 3))); g.z += v == 2 ? -4 : 14; e->part = 19; ball(e, g, 1.7f + 0.4f * sinf(t * 16), MT_GLOW2); ball(e, g, 1.0f, MT_GLOW); }
    free(px);
    finish(e);
    return 1;
}
#endif
