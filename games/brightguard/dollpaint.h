/* Puts the pieces of a painted figure (doll.h) on the easel. Each is a net of
 * points that follows its bones, with the painting stretched over it. */
#ifndef VW_DOLLPAINT_H
#define VW_DOLLPAINT_H

/* one colour of a painting in the skin and hair that were picked. Sheets are painted with sand-coloured skin and chestnut hair; m: red where the skin is, green where the hair is */
static u32 dyed(u32 p, u32 m, const Look *k) {
    u32 to = HSKIN[k->skin % 5], was = HSKIN[1], hue = HHAIR[k->hair % 6], out = p & 0xff000000u;
    int dark = k->hair % 6 == 0;
    float a = k->skin % 5 != 1 ? (m >> 16 & 255) / 255.0f : 0, b = k->hair % 6 != 1 ? (m >> 8 & 255) / 255.0f : 0, li = 0;
    if (a + b <= 0) return p;
    if (b > 0) li = (0.30f * (p >> 16 & 255) + 0.59f * (p >> 8 & 255) + 0.11f * (p & 255)) / 95;
    float d = b > 0 ? powf(li, dark ? 0.9f : 0.85f) : 0;
    for (int i = 16; i >= 0; i -= 8) {
        float c = (float)(p >> i & 255), h = (float)(hue >> i & 255);
        c += c * ((float)(to >> i & 255) / (float)(was >> i & 255) - 1) * a;
        h = li < 1 || dark ? h * d : h + (255 - h) * fminf(1, (li - 1) * 0.45f);      /* the shine goes towards white */
        c += (h - c) * b;
        out |= (u32)fmaxf(0, fminf(255, c)) << i;
    }
    return out;
}
/* the painting at a place between its pixels; 0 where there is nothing */
static u32 doll_at(const Doll *d, const DollPiece *q, const Look *k, float x, float y) {
    x -= 0.5f; y -= 0.5f;
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy, a = 0, r = 0, g = 0, b = 0;
    for (int n = 0; n < 4; n++) {
        int px = ix + (n & 1), py = iy + (n >> 1);
        if (px < 0 || py < 0 || px >= q->w || py >= q->h) continue;
        size_t i = (size_t)(q->y + py) * (size_t)d->w + (size_t)(q->x + px);
        u32 c = d->px[i];
        if (!(c >> 24)) continue;
        if (d->look) c = dyed(c, d->look[i], k);
        float w = (n & 1 ? fx : 1 - fx) * (n >> 1 ? fy : 1 - fy) * (float)(c >> 24);
        a += w; r += w * (float)(c >> 16 & 255); g += w * (float)(c >> 8 & 255); b += w * (float)(c & 255);
    }
    if (a < 110) return 0;
    float s = (q->shade ? 0.74f : 1) / a;
    return 0xff000000u | (u32)(r * s) << 16 | (u32)(g * s) << 8 | (u32)(b * s);
}
typedef struct { V3 p; float u, v; } Pin;
static void doll_tri(Easel *e, const Doll *d, const DollPiece *q, const Look *k, Pin a, Pin b, Pin c) {
    float ar = (b.p.x - a.p.x) * (c.p.y - a.p.y) - (b.p.y - a.p.y) * (c.p.x - a.p.x);
    if (fabsf(ar) < 1e-5f) return;
    int x0, y0, x1, y1;
    if (!span(e, fminf(a.p.x, fminf(b.p.x, c.p.x)), fminf(a.p.y, fminf(b.p.y, c.p.y)), fmaxf(a.p.x, fmaxf(b.p.x, c.p.x)), fmaxf(a.p.y, fmaxf(b.p.y, c.p.y)), &x0, &y0, &x1, &y1)) return;
    EACH(e) {
        float px = UX(e, x), py = UY(e, y);
        float w1 = ((px - a.p.x) * (c.p.y - a.p.y) - (py - a.p.y) * (c.p.x - a.p.x)) / ar, w2 = ((b.p.x - a.p.x) * (py - a.p.y) - (b.p.y - a.p.y) * (px - a.p.x)) / ar, w0 = 1 - w1 - w2;
        if (w0 < -0.001f || w1 < -0.001f || w2 < -0.001f) continue;
        float z = a.p.z * w0 + b.p.z * w1 + c.p.z * w2;
        size_t i = (size_t)y * EP + (size_t)x;
        if (e->id[i] && e->z[i] >= z) continue;
        u32 col = doll_at(d, q, k, a.u * w0 + b.u * w1 + c.u * w2, a.v * w0 + b.v * w1 + c.v * w2);
        if (!col) continue;
        e->z[i] = z; e->id[i] = MT_DARK + 1; e->tag[i] = e->part; e->over[i] = col; e->lum[i] = 0.56f;      /* as bright as it was painted */
    }
}
#define NETM 15
static void doll_net(Easel *e, const Doll *d, const DollPiece *q, const Look *k, Pin (*n)[NETM], int W, int H) {
    for (int j = 0; j < H - 1; j++) for (int i = 0; i < W - 1; i++) { doll_tri(e, d, q, k, n[j][i], n[j][i + 1], n[j + 1][i + 1]); doll_tri(e, d, q, k, n[j][i], n[j + 1][i + 1], n[j + 1][i]); }
}
/* the side of the painting to use for something that looks this way, and whether to turn it over */
static int doll_view(const Frame *F, int *flip) {
    float a = atan2f(F->f.x, F->f.z * cosf(TILT) - F->f.y * sinf(TILT)) / 0.785398f;
    int v = (int)floorf(a + 0.5f);
    if (v == -4) v = 4;
    *flip = v < 0;
    return abs(v);
}
/* a head or a body: a card that stands up in the figure and turns with it. o: where its first joint goes */
typedef struct { const DollPiece *q; V3 o, X, Y; } Card;
static Card doll_card(const Doll *d, const DollPiece *q, const Frame *F, V3 o, int v, int flip) {
    float a = (flip ? -v : v) * 0.785398f;
    Card c = {q, o, dirof(F, v3(-cosf(a), 0, sinf(a))), F->u};      /* right on the picture, as the figure itself would say it */
    if (hypotf(c.X.x, c.X.y) < 0.35f) c.X = v3(1, 0, 0);
    float ly = hypotf(c.Y.x, c.Y.y);
    if (ly < 0.55f && ly > 0.01f) c.Y = v3(c.Y.x * 0.55f / ly, c.Y.y * 0.55f / ly, c.Y.z);
    c.X = vmul(c.X, (flip ? -1 : 1) / d->unit); c.Y = vmul(c.Y, 1 / d->unit);
    return c;
}
static V3 card_at(const Card *c, float x, float y) { return vadd(c->o, vadd(vmul(c->X, x - c->q->j[0][0]), vmul(c->Y, c->q->j[0][1] - y))); }
static void doll_show(Easel *e, const Doll *d, const Card *c, const Look *k, float front) {
    Pin n[2][NETM];
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) { float x = (float)(i * c->q->w), y = (float)(j * c->q->h); n[j][i] = (Pin){card_at(c, x, y), x, y}; n[j][i].p.z += front; }
    doll_net(e, d, c->q, k, n, 2, 2);
}
/* where a bone points on the picture. When it points at us or away that is hardly anywhere: then it takes the way of the bone
   before, or hands and feet would stick out sideways */
static float bone_dir(float *v, const float *before, float least) {
    float l = hypotf(v[0], v[1]), by = before ? fmaxf(0, least - l) : 0, x = v[0] + (before ? before[0] * by : 0), y = v[1] + (before ? before[1] * by : 0), m = hypotf(x, y);
    if (m < 0.05f) { v[0] = before ? before[0] : 0; v[1] = before ? before[1] : -1; } else { v[0] = x / m; v[1] = y / m; }
    return l;
}
/* the elbow and the hand as they will be painted, so that the arm holds together and what it carries is in the hand */
static void arm_shown(const Doll *d, const DollPiece *q, V3 a, V3 *el, V3 *hand) {
    float u[2] = {el->x - a.x, el->y - a.y}, f[2] = {hand->x - el->x, hand->y - el->y}, lu = 0.5f * hypotf(q->j[1][0] - q->j[0][0], q->j[1][1] - q->j[0][1]) / d->unit, lf = 0.5f * hypotf(q->j[2][0] - q->j[1][0], q->j[2][1] - q->j[1][1]) / d->unit;
    lu = fmaxf(lu, bone_dir(u, NULL, 0)); lf = fmaxf(lf, bone_dir(f, u, lf));
    el->x = a.x + u[0] * lu; el->y = a.y + u[1] * lu; hand->x = el->x + f[0] * lf; hand->y = el->y + f[1] * lf;
}
/* an arm or a leg: two bones, the painting bent over the joint. A leg ends in a foot that keeps to its own slope */
static void doll_limb(Easel *e, const Doll *d, const DollPiece *q, const Look *k, V3 a, V3 b, V3 c, const Frame *foot, int flip, float front, float more) {
    Pin n[NETM][NETM];
    int W = 7, H = 15;
    float sx = flip ? -1 : 1;
    V3 P[3] = {a, b, c};
    float J[3][2], rd[2][2], rl[2], pd[2][2], pl[2];
    for (int i = 0; i < 3; i++) { J[i][0] = q->j[i][0] * sx; J[i][1] = -q->j[i][1]; }
    for (int i = 0; i < 2; i++) {
        rd[i][0] = J[i + 1][0] - J[i][0]; rd[i][1] = J[i + 1][1] - J[i][1]; rl[i] = fmaxf(1, hypotf(rd[i][0], rd[i][1])); rd[i][0] /= rl[i]; rd[i][1] /= rl[i];
        pd[i][0] = P[i + 1].x - P[i].x; pd[i][1] = P[i + 1].y - P[i].y; pl[i] = hypotf(pd[i][0], pd[i][1]);
        pl[i] = bone_dir(pd[i], i ? pd[0] : NULL, 0.5f * rl[i] / d->unit);
    }
    for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) {
        float u = (float)(i * q->w) / (W - 1), w = (float)(j * q->h) / (H - 1), x = u * sx, y = -w, px[2], py[2], pz[2];
        for (int s = 0; s < 2; s++) {
            float dx = x - J[s][0], dy = y - J[s][1], al = dx * rd[s][0] + dy * rd[s][1], ac = (dx * -rd[s][1] + dy * rd[s][0]) / d->unit;
            float g = al / rl[s], out = g < 0 ? al / d->unit : g > 1 ? (al - rl[s]) / d->unit : 0;       /* past an end it keeps its size */
            float len = clampf(g, 0, 1) * fmaxf(pl[s], 0.5f * rl[s] / d->unit) + out;       /* pointing at us it gets short, but not flat */
            px[s] = P[s].x + pd[s][0] * len - pd[s][1] * ac; py[s] = P[s].y + pd[s][1] * len + pd[s][0] * ac; pz[s] = P[s].z + (P[s + 1].z - P[s].z) * clampf(g, 0, 1);
        }
        float mx = rd[0][0] + rd[1][0], my = rd[0][1] + rd[1][1], ml = fmaxf(0.1f, hypotf(mx, my)), soft = 1.6f * d->unit;
        float t = clampf(((x - J[1][0]) * mx + (y - J[1][1]) * my) / ml / soft * 0.5f + 0.5f, 0, 1);
        t = t * t * (3 - 2 * t);
        V3 o = v3(px[0] * (1 - t) + px[1] * t, py[0] * (1 - t) + py[1] * t, pz[0] * (1 - t) + pz[1] * t);
        if (!foot) {                                    /* what sits on a shoulder stays on it, more than it follows the arm */
            float dx = (x - J[0][0]) / d->unit, dy = (y - J[0][1]) / d->unit, f = clampf((1.6f + dy) / 2.6f, 0, 1) * 0.75f;
            o = vlerp(o, v3(a.x + dx, a.y + dy, a.z), f);
        }
        if (foot) {
            float dx = (x - J[2][0]) / d->unit, dy = (y - J[2][1]) / d->unit, f = clampf(0.5f - dy / 1.2f, 0, 1);
            V3 up = foot->u, r = v3(up.y, -up.x, 0);
            float l = fmaxf(0.3f, hypotf(r.x, r.y));
            V3 g = v3(c.x + r.x / l * dx + up.x * dy, c.y + r.y / l * dx + up.y * dy, c.z);
            o = vlerp(o, g, f);
        }
        o.z += front + more * clampf((y - J[2][1]) / (J[1][1] - J[2][1] + 0.01f) < 0.3f ? 1.0f : 0.0f, 0, 1);
        n[j][i] = (Pin){o, u, w};
    }
    doll_net(e, d, q, k, n, W, H);
}
/* a painting has no top of the head to show: whoever falls does so to the side, all in one piece */
static V3 toppled(V3 v, float c, float s) { return v3(v.x * c + v.y * s, v.y * c - v.x * s, v.z); }
static void topple(Bones *b, float a, float down) {
    float c = cosf(a), s = sinf(a);
    V3 o = b->H.o, to = o;
    to.y -= down;
    V3 *pt[] = {&b->H.o, &b->T.o, &b->D.o, &b->R.o, &b->G.o, &b->hip[0], &b->hip[1], &b->knee[0], &b->knee[1], &b->ank[0], &b->ank[1], &b->sh[0], &b->sh[1], &b->el[0], &b->el[1], &b->hand[0], &b->hand[1]};
    V3 *dir[] = {&b->H.r, &b->H.u, &b->H.f, &b->T.r, &b->T.u, &b->T.f, &b->D.r, &b->D.u, &b->D.f, &b->G.r, &b->G.u, &b->G.f, &b->w[0], &b->w[1]};
    for (int i = 0; i < LEN(pt); i++) *pt[i] = vadd(to, toppled(vsub(*pt[i], o), c, s));
    for (int i = 0; i < LEN(dir); i++) *dir[i] = toppled(*dir[i], c, s);
}
/* what holds a limb to the body where the paintings do not meet: the colour of the limb's own top, behind everything else (way: 1 looks for it down the piece, -1 up) */
static void doll_seam(Easel *e, const Doll *d, const DollPiece *q, const Look *k, V3 a, V3 b, float r, float back, float way) {
    int x0, y0, x1, y1;
    u32 col = 0;
    for (int i = 0; i < 6 && !col; i++) col = doll_at(d, q, k, q->j[0][0], q->j[0][1] + (float)i * d->unit * 0.6f * way);
    if (!col || !span(e, fminf(a.x, b.x) - r, fminf(a.y, b.y) - r, fmaxf(a.x, b.x) + r, fmaxf(a.y, b.y) + r, &x0, &y0, &x1, &y1)) return;
    float dx = b.x - a.x, dy = b.y - a.y, l = fmaxf(1e-4f, dx * dx + dy * dy);
    col = 0xff000000u | (((col >> 1) & 0x7f7f7f) + ((col >> 2) & 0x3f3f3f));
    EACH(e) {
        float px = UX(e, x) - a.x, py = UY(e, y) - a.y, t = clampf((px * dx + py * dy) / l, 0, 1), z = a.z + (b.z - a.z) * t - back;
        size_t i = (size_t)y * EP + (size_t)x;
        if (hypotf(px - dx * t, py - dy * t) > r || (e->id[i] && e->z[i] >= z)) continue;
        e->z[i] = z; e->id[i] = MT_DARK + 1; e->tag[i] = e->part; e->over[i] = col; e->lum[i] = 0.56f;
    }
}
/* long hair hides the upper part of an arm on some paintings: then the one from the side is used, which is whole */
static const DollPiece *arm_piece(const Doll *d, int v, int left) {
    const DollPiece *q = &d->p[v][DP_ARM_R + left], *side = &d->p[2][DP_ARM_R + left];
    if (q->j[0][1] < -6) return side;
    for (int i = 1; i < 4; i++) {                       /* or only a sliver of the sleeve could be seen */
        int y = clampi((int)(q->j[0][1] + (q->j[1][1] - q->j[0][1]) * 0.25f * (float)i), 0, q->h - 1), n = 0;
        for (int x = 0; x < q->w; x++) n += d->px[(size_t)(q->y + y) * (size_t)d->w + (size_t)(q->x + x)] >> 24 > 128;
        if ((float)n < 0.7f * d->unit) return side;
    }
    return q;
}
static void doll_hero(Easel *e, const Doll *d, const Look *k, const Pose *p, int an, float t, float facing, int coat) {
    Bones b;
    int man = is_man(k), fh = 0, fb = 0, fl = 0, vh = 2, vb = 2, vl = 2, lying = an == AN_FALL && p->pit > 0.02f;
    easel_clear(e, FIGSCALE * (man ? 1.08f : 1));
    e->fine = 1;
    hero_mats(e, k);
    if (lying) {
        Pose q = *p;
        float u = clampf(p->pit / 1.42f, 0, 1), left = facing > 4 ? -1 : 1;
        q.yaw = q.pit = q.lean = q.side = q.twist = q.hy = 0; q.pel[1] = -8.6f * (1 - u); q.hr[0] = 8.6f; q.hl[0] = -8.6f; q.hr[1] = -8; q.hl[1] = -6; q.hr[2] = 5 * u; q.hl[2] = 7 * u; q.fr[2] = -6 * (1 - u) + 1.5f * u; q.fl[2] = -6 * (1 - u) - 2 * u;
        doll_bones(d, &q, man, an, left > 0 ? 2 : 6, &b);
        fh = fb = fl = left < 0;
        topple(&b, left * p->pit, (vdot(vsub(b.H.o, b.G.o), b.G.u) * cosf(TILT) - 4.5f) * u);
    } else doll_bones(d, p, man, an, facing, &b);
    if (!lying) {
        /* head and body always come from the same painting: hair, collar and shoulders were painted as one, and only meet there. So a chest that is
           wound up for a blow turns less than its bones do; the arms still go the whole way */
        V3 f = vadd(vmul(b.D.f, 0.75f), vmul(b.T.f, 0.25f));
        f = vnorm(vmad(f, b.T.u, -vdot(f, b.T.u)));
        V3 r = vcross(b.T.u, f);
        b.T.f = f; b.T.r = vdot(r, b.T.r) < 0 ? vmul(r, -1) : r;
        vb = vh = doll_view(&b.D, &fh); fb = fh; vl = doll_view(&b.H, &fl);
        int turn = (fl ? -vl : vl) - (fb ? -vb : vb);
        if (abs(turn) > 1 && abs(turn) < 7) { vl = vb; fl = fb; }
    }
    if (!coat && (an == AN_WALK || an == AN_IDLE)) { vh = vb = vl = doll_view(&b.R, &fh); fb = fl = fh; }      /* a stride turns the chest to and fro, but never enough for another painting */
    /* the painted shoulders and neck are never quite where bones would have them: arms and head go to the painted ones, and swing about them as the bones do */
    Card body = doll_card(d, &d->p[vb][DP_BODY], &b.T, b.H.o, vb, fb), head = doll_card(d, &d->p[vh][DP_HEAD], &b.D, b.D.o, vh, fh);
    float a = (fb ? -vb : vb) * 0.785398f;
    for (int s = 0; s < 2; s++) {
        const float *at_ = d->sh[vb][s ^ fb];
        V3 to = card_at(&body, at_[0], at_[1]), was = vsub(b.sh[s], b.T.o);
        float swing = clampf(was.x - (s ? 1 : -1) * d->shw * cosf(a) - b.T.u.x * d->shy, -2.5f, 2.5f);
        V3 by = v3(to.x + (lying ? 0 : swing) - b.sh[s].x, to.y - b.sh[s].y, 0);
        b.sh[s] = vadd(b.sh[s], by); b.el[s] = vadd(b.el[s], by); b.hand[s] = vadd(b.hand[s], by);
    }
    for (int s = 0; s < 2; s++) arm_shown(d, arm_piece(d, vb, s ^ fb), b.sh[s], &b.el[s], &b.hand[s]);
    { V3 to = card_at(&body, body.q->j[1][0], body.q->j[1][1]); head.o.x = to.x; head.o.y = to.y; }
    for (int s = 0; s < 2; s++) {
        Frame ft = turned(b.G, coat ? -0.12f : an == AN_WALK ? (s ? p->al : p->ar) : (s ? p->fl : p->fr)[1] > 1 ? 0.5f : 0, 0, 0);
        e->part = (u8)(1 + s);
        doll_limb(e, d, &d->p[vl][DP_LEG_R + (s ^ fl)], k, b.hip[s], b.knee[s], b.ank[s], &ft, fl, 1.2f, 0);
    }
    e->part = 3;
    doll_show(e, d, &body, k, 3.4f);
    for (int s = 0; s < 2; s++) { e->part = (u8)(11 + s); doll_limb(e, d, arm_piece(d, vb, s ^ fb), k, b.sh[s], b.el[s], b.hand[s], NULL, fb, 4.6f, 1.6f); }
    V3 low = card_at(&body, body.q->j[0][0], body.q->j[0][1] - 2.2f * d->unit), chest = card_at(&body, body.q->j[1][0], body.q->j[1][1] + 5.5f * d->unit);
    for (int s = 0; s < 2; s++) {
        e->part = (u8)(1 + s);
        doll_seam(e, d, &d->p[vl][DP_LEG_R + (s ^ fl)], k, b.hip[s], low, 3.0f, 3, 1);
        e->part = (u8)(11 + s);
        doll_seam(e, d, arm_piece(d, vb, s ^ fb), k, vadd(b.sh[s], vmul(vsub(b.el[s], b.sh[s]), 0.15f)), chest, 1.7f, 3, 1);
    }
    e->part = 8;
    doll_seam(e, d, head.q, k, vmad(head.o, b.D.u, 1.2f), card_at(&body, body.q->j[1][0], body.q->j[1][1] + 2 * d->unit), 1.7f, 2, -1);
    doll_show(e, d, &head, k, 5.4f);
    if (k->job == J_RED && (an == AN_CAST || an == AN_LOOSE)) { V3 c = vmad(vmad(b.hand[1], b.T.u, 2.6f), b.T.f, 1.2f); e->part = 19; ball(e, c, 1.7f + 0.4f * sinf(t * 16), MT_GLOW2); ball(e, c, 1.0f, MT_GLOW); }
    if (!e->bare && !coat && put_away(e, k->job, an)) for (int s = -1; s <= (k->job == J_DUELIST); s += 2) worn(e, k->job, &b.R, at(&b.H, s * (man ? 5.6f : 4.6f), 2.4f, 0.6f), s, 0, 0);
    if (!e->bare) held(e, d, k->job, man, p, an, t, facing, coat, &b.T, b.hand[0], b.hand[1], b.w[0], b.w[1], b.sh[0], b.sh[1], b.ank);
    finish(e);
}
#endif
