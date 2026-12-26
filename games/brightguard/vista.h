/* All lands as one: each lies beside the next just as one flies across, so from the air one looks over
 * the mountains into the land beyond. From far off a land is a coarse sheet, a height at every other
 * tile and a dot of paint for each; it also carries our own mountains on, out to the horizon. */
#ifndef VW_VISTA_H
#define VW_VISTA_H
#include "land.h"
enum { VS = 2, VSIZES = 3, FELL_UP = 420 };             /* tiles to a step; the sheets, each half as fine as the one before; how high the snowy land lies */
typedef struct { int on, wx, wy, w, h, gw, gh; short *top; u8 *not; SDL_Texture *t[VSIZES]; } Vista;      /* wx, wy: where its map begins, in tiles, seen from the town. not: another land lies there */
static Vista vista[NZONES];

/* one land after the other, from road to road */
static void vista_place(int zone) {
    const Zone *z = &ZN[zone];
    for (int s = 0; s < 4; s++) {
        const Exit *q = border_way(z, s), *b;
        if (!q || indoors(q->to) || vista[q->to].on || !(b = border_way(&ZN[q->to], s ^ 1)) || b->to != zone) continue;
        const Zone *o = &ZN[q->to];
        Vista *v = &vista[q->to];
        v->on = 1;
        v->wx = vista[zone].wx + (s == 0 ? -o->w : s == 1 ? z->w : q->x + q->w / 2 - b->x - b->w / 2);
        v->wy = vista[zone].wy + (s == 2 ? -o->h : s == 3 ? z->h : q->y + q->h / 2 - b->y - b->h / 2);
        vista_place(q->to);
    }
}
/* which land's map holds this tile of the whole world? */
static int vista_whose(int x, int y) {
    for (int i = 0; i < NZONES; i++) if (vista[i].on && x >= vista[i].wx && y >= vista[i].wy && x < vista[i].wx + ZN[i].w && y < vista[i].wy + ZN[i].h) return i;
    return -1;
}
/* a spot on or past the border of our map: which other land lies there? */
static int vista_other(int x, int y) {
    const Zone *z = &ZN[my_zone];
    if ((x > 0 && y > 0 && x < z->w && y < z->h) || !vista[my_zone].on || snowy(my_zone)) return -1;
    x += vista[my_zone].wx; y += vista[my_zone].wy;
    for (int i = 0; i < NZONES; i++) if (i != my_zone && vista[i].on && x >= vista[i].wx && y >= vista[i].wy && x <= vista[i].wx + ZN[i].w && y <= vista[i].wy + ZN[i].h) return i;
    return -1;
}
/* a high land comes down to the road that leads up to it */
static float vista_ramp(const Zone *z, int x, int y) {
    float k = 1;
    for (int s = 0; s < 4; s++) if (border_way(z, s)) { float d = border_dist(z, s, x * TILE, y * TILE) / (70 * TILE); d = clampf(d, 0, 1); k = fminf(k, d * d * (3 - 2 * d)); }
    return k;
}
static u32 vista_dot(const Zone *z, int zone, int x, int y) {
    u32 cliff = mix(PX(122, 128, 150), PX(176, 184, 204), wnoise(x, y * 3, 7, 91) / 255.0f);
    int in = x >= 0 && y >= 0 && x < z->w && y < z->h;
    if (!in && z->past == T_DROP) return cliff;
    if (!in) {
        int X = clampi(x, 0, z->w - 1), Y = clampi(y, 0, z->h - 1);
        if (!open_at(z, x, y)) {                        /* rock, wherever there is some beside it */
            X = clampi(X < x ? 2 * X - x : x < X ? 2 * X - x : x, 0, z->w - 1); Y = clampi(2 * Y - y, 0, z->h - 1);
            for (int k = 0; k < 40 && z->t[Y * z->w + X] != T_ROCK; k++) { if (x < 0 || x >= z->w) Y = Y + 3 < z->h ? Y + 3 : 0; else X = X + 3 < z->w ? X + 3 : 0; }
        }
        x = X; y = Y;
    }
    if (z->t[y * z->w + x] == T_DROP) return cliff;
    if (in && z->t[y * z->w + x] == T_ROCK && !snowy(zone) && (tile_at(z, x - 1, y) != T_ROCK || tile_at(z, x + 1, y) != T_ROCK || tile_at(z, x, y - 1) != T_ROCK || tile_at(z, x, y + 1) != T_ROCK)) return mul(PX(134, 96, 70), 0.75f + (whash((u32)x, (u32)y, 9) & 31) * 0.012f);      /* the face of the cliff */
    return ground_dot(z, zone, x * TILE + 6, y * TILE + 9) | 0xff000000u;
}
static void vista_make(int zone) {
    const Zone *z = &ZN[zone];
    Vista *v = &vista[zone];
    if (!v->on) return;
    rise_make(zone); make_shade(z);
    int W = v->w = z->w + 2 * RISE_OUT, H = v->h = z->h + 2 * RISE_OUT;
    v->gw = W / VS + 1; v->gh = H / VS + 1;
    v->top = malloc(sizeof(short) * (size_t)(v->gw * v->gh)); v->not = calloc((size_t)(v->gw * v->gh), 1);
    u32 *b = malloc(sizeof(u32) * (size_t)(W * H));
    if (!v->top || !v->not || !b || !rise.top) { free(b); v->on = 0; return; }
    for (int y = 0; y < v->gh; y++) for (int x = 0; x < v->gw; x++) {
        int X = x * VS - RISE_OUT, Y = y * VS - RISE_OUT, in = X >= 0 && Y >= 0 && X < z->w && Y < z->h, o = vista_whose(X + VS / 2 + v->wx, Y + VS / 2 + v->wy);
        v->top[y * v->gw + x] = (short)(z->past == T_DROP ? (in && z->t[Y * z->w + X] != T_DROP) * (int)(FELL_UP * vista_ramp(z, X, Y)) + (in && rock_at(X, Y) && rock_at(X - 1, Y) && rock_at(X, Y - 1) && rock_at(X - 1, Y - 1) ? rise_at(X, Y) : 0) : !rock_at(X, Y) || !rock_at(X - 1, Y) || !rock_at(X, Y - 1) || !rock_at(X - 1, Y - 1) ? 0 : rise_at(X, Y));      /* (where a cliff begins the heights tell of its top) */
        v->not[y * v->gw + x] = o >= 0 && o != zone;
    }
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) b[y * W + x] = vista_dot(z, zone, x - RISE_OUT, y - RISE_OUT);
    for (int l = 0, w = W, h = H; l < VSIZES; l++) {
        if ((v->t[l] = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h))) { SDL_UpdateTexture(v->t[l], NULL, b, w * 4); SDL_SetTextureScaleMode(v->t[l], SDL_ScaleModeLinear); SDL_SetTextureBlendMode(v->t[l], SDL_BLENDMODE_BLEND); }
        if (!l) {                                       /* so far off that no tree is drawn any more, they are dabs of green */
            for (int i = 0; i < z->npr; i++) { int k = z->pr[i].kind, x = z->pr[i].x / TILE + RISE_OUT, y = z->pr[i].y / TILE + RISE_OUT; if (k == PR_TREE || k == PR_PINE || k == PR_WILLOW) for (int d = 0; d < 4; d++) { u32 *p = &b[clampi(y - (d >> 1), 0, H - 1) * W + clampi(x + (d & 1), 0, W - 1)]; *p = mix(*p, k == PR_PINE ? PX(38, 92, 62) : PX(66, 124, 58), 0.8f); } }
        }
        int w2 = w / 2, h2 = h / 2;
        for (int y = 0; y < h2; y++) for (int x = 0; x < w2; x++) {
            u32 p[4] = {b[2 * y * w + 2 * x], b[2 * y * w + 2 * x + 1], b[(2 * y + 1) * w + 2 * x], b[(2 * y + 1) * w + 2 * x + 1]};
            b[y * w2 + x] = PX((cr(p[0]) + cr(p[1]) + cr(p[2]) + cr(p[3])) / 4, (cg(p[0]) + cg(p[1]) + cg(p[2]) + cg(p[3])) / 4, (cb(p[0]) + cb(p[1]) + cb(p[2]) + cb(p[3])) / 4);
        }
        w = w2; h = h2;
    }
    free(b);
}
static void vista_start(void) {
    vista[Z_TOWN].on = 1; vista_place(Z_TOWN);
    for (int i = 0; i < NZONES; i++) vista_make(i);
    for (int i = 0; i < NZONES; i++) for (int k = i + 1; k < NZONES; k++) if (vista[i].on && vista[k].on) {      /* where two meet they are as high as each other */
        Vista *a = &vista[i], *b = &vista[k];
        for (int y = 0; y < a->gh; y++) for (int x = 0; x < a->gw; x++) {
            int X = x * VS - RISE_OUT, Y = y * VS - RISE_OUT, p = X + a->wx - b->wx, q = Y + a->wy - b->wy;
            if (X < 0 || Y < 0 || X > ZN[i].w || Y > ZN[i].h || p < 0 || q < 0 || p > ZN[k].w || q > ZN[k].h) continue;
            short *h = &a->top[y * a->gw + x], *o = &b->top[(q + RISE_OUT) / VS * b->gw + (p + RISE_OUT) / VS];
            *h = *o = (short)((*h + *o) / 2);
        }
    }
}
/* seen from the air the heights are pressed down, so that one looks over them */
static float vista_low(float h) { return h > CLIFF ? CLIFF + (h - CLIFF) * (1 - rise_low) : h; }
static float vista_raw(const Vista *v, float px, float py) {     /* by pixels of that land's own map */
    float x = clampf((px / TILE + RISE_OUT) / VS, 0, v->gw - 1.01f), y = clampf((py / TILE + RISE_OUT) / VS, 0, v->gh - 1.01f), fx = x - floorf(x), fy = y - floorf(y);
    const short *h = &v->top[(int)y * v->gw + (int)x];
    return (h[0] * (1 - fx) + h[1] * fx) * (1 - fy) + (h[v->gw] * (1 - fx) + h[v->gw + 1] * fx) * fy;
}
static float vista_at(const Vista *v, float px, float py) { return vista_low(vista_raw(v, px, py)); }
/* our own hills past the border turn into those of the land that lies there as we go up */
static float vista_meet(int x, int y, float h) {
    int o = vista_up > 0 ? vista_other(x, y) : -1;
    return o < 0 ? h : h + (vista_raw(&vista[o], (x + vista[my_zone].wx - vista[o].wx) * TILE, (y + vista[my_zone].wy - vista[o].wy) * TILE) - h) * vista_up;
}
#if SDL_VERSION_ATLEAST(2, 0, 18)
#define VISTA_NO(zone, l, x, y) ((zone) << 24 | (l) << 20 | (y) << 10 | (x))
static void draw_vista(int no, u32 lc) {
    static const u8 N[6] = {0, 1, 2, 0, 2, 3};
    int zone = no >> 24, n = 1 << (no >> 20 & 15), gx = no & 1023, gy = no >> 10 & 1023;
    const Vista *v = &vista[zone], *me_ = &vista[my_zone];
    int gX = gx + n < v->gw ? gx + n : v->gw - 1, gY = gy + n < v->gh ? gy + n : v->gh - 1;
    float ox = (v->wx - me_->wx - RISE_OUT) * TILE, oy = (v->wy - me_->wy - RISE_OUT) * TILE, dp[4], U = (float)(VS) / v->w, V_ = (float)(VS) / v->h;
    SDL_Vertex p[4];
    float h[4];
    for (int i = 0; i < 4; i++) {
        int x = i == 1 || i == 2 ? gX : gx, y = i > 1 ? gY : gy;
        h[i] = v->top[y * v->gw + x];
        float wx = x * VS * TILE, wy = y * VS * TILE;
        if (x * VS == RISE_OUT) wx -= 5; else if (x * VS + RISE_OUT == v->w) wx += 5;      /* a little over the border, so that no gap shows between two lands */
        if (y * VS == RISE_OUT) wy -= 5; else if (y * VS + RISE_OUT == v->h) wy += 5;
        if (cam_see(ox + wx, oy + wy, vista_low(h[i]), &p[i].position.x, &p[i].position.y, &dp[i]) <= 0) return;
        p[i].tex_coord = (SDL_FPoint){x * U, y * V_};
    }
    if (fmaxf(fmaxf(p[0].position.x, p[1].position.x), fmaxf(p[2].position.x, p[3].position.x)) < 0 || fminf(fminf(p[0].position.x, p[1].position.x), fminf(p[2].position.x, p[3].position.x)) > VWw) return;
#define ROUND_(a, b, c) ((p[b].position.x - p[a].position.x) * (p[c].position.y - p[a].position.y) - (p[b].position.y - p[a].position.y) * (p[c].position.x - p[a].position.x))
    if (ROUND_(0, 1, 2) < 0 && ROUND_(0, 2, 3) < 0) return;
#undef ROUND_
    float d = (dp[0] + dp[1] + dp[2] + dp[3]) / 4, sx = (gX - gx) * VS * TILE * 2.0f, sy = (gY - gy) * VS * TILE * 2.0f, nx = (h[1] + h[2] - h[0] - h[3]) / sx, ny = (h[2] + h[3] - h[0] - h[1]) / sy;
    float flat = h[0] + h[1] + h[2] + h[3] <= 0, li = flat ? 1 : clampf(0.62f + 0.56f * (nx * 0.42f - ny * 0.40f + 0.82f) / sqrtf(nx * nx + ny * ny + 1), 0.60f, 1.12f);
    SDL_Color c = lit(lc, li, (1 - 0.5f * clampf((d - LAND_ALL) / 9000, 0, 1)) * (zone == my_zone && d < LAND_ALL ? clampf(flat ? vista_melt : 2 * vista_melt, 0, 1) : 1));      /* the farther, the more of the haze behind */
    SDL_Texture *t = v->t[d < LAND_ALL ? 0 : d < 5600 ? 1 : 2];
    float mx = (p[0].position.x + p[1].position.x + p[2].position.x + p[3].position.x) / 4, my = (p[0].position.y + p[1].position.y + p[2].position.y + p[3].position.y) / 4;
    for (int i = 0; i < 4; i++) { float ax = p[i].position.x - mx, ay = p[i].position.y - my, o = hair(p[i].position.y, dp[i]) * (d < LAND_ALL ? 0.6f : 0.3f) / (hypotf(ax, ay) + 0.1f); p[i].position.x += ax * o; p[i].position.y += ay * o; p[i].color = c; }
    if (!t) return;
    if (gvt != t) { tsend(); gvt = t; }
    if (ngvb + 6 > LEN(gvb)) tsend();
    for (int i = 0; i < 6; i++) gvb[ngvb++] = p[N[i]];
    land_quads++;
    if (fog_on) fog_quad(&p[0], &p[1], &p[2], &p[3], dp, c.a / 255.0f);
}
#endif
#endif
