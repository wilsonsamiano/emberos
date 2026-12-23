/* The land seen from behind your character: the camera that walks along, and
 * what then has to stand up from the map, cliffs and houses. Like the fight
 * it is only a way of looking; nothing here changes where anyone can go. */
#ifndef VW_LAND_H
#define VW_LAND_H
#include "stage.h"

static int behind;                                      /* Menu > Walking view */
static float turn_in, turn_drag, turn_at, walk_vx;                 /* the camera turned by buttons or a stick, by a finger or the mouse, how long ago, and the walk to the side of the picture */
static float cam_sy = 158;
static float reach = 1;                                 /* how far things are drawn; less when the device can't keep up */
#define LAND_FAR (760 * reach)
#define FOLLOW_DIST 172.0f

/* a device that can't keep up sees less far, and gets by without the shadows of clouds and, in the end, the light on the water */
static void pace_tick(float dt) {
    static float pace = 1 / 60.0f, slow_t, told = 5;
    pace += (dt - pace) * 0.02f; slow_t = pace > 0.0245f ? slow_t + dt : 0;
    if (slow_t > 2 && reach > 0.5f) { reach -= 0.15f; slow_t = 0; pace = 1 / 60.0f; }
    if ((told -= dt) < 0) { told = 60; fprintf(stderr, "vesperwold: %s, %.1f ms a frame, reach %.2f\n", follow ? "behind view" : bc.on ? "a fight" : "from above", pace * 1000, reach); }
}
static float ahead_yaw(float dx, float dy) { return atan2f(dy, dx) + 1.5707963f; }       /* the yaw that looks this way */
static void follow_tick(float dt, int panel) {
    static const float D[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    static float off_x, off_y;                          /* from where we are to where it looks: ahead, when we fly */
    bc.x -= off_x; bc.y -= off_y; off_x = off_y = 0;
    if (!bc.on || hypotf(my_x - bc.x, my_y - bc.y) > 150) {
        bc.on = follow = 1; bc.x = my_x; bc.y = my_y; bc.sx = 0; bc.dist = FOLLOW_DIST + 90; bc.pitch = 0.62f; cam_sy = 176;
        bc.yaw = ahead_yaw(D[my_dir & 3][0], D[my_dir & 3][1]);
    }
    follow = 1;
    turn_at += dt;
    if (turn_drag != 0) { turn_at = 0; bc.yaw += turn_drag * 3.2f; turn_drag = 0; }
    if (turn_in != 0) { turn_at = 0; bc.yaw += turn_in * 2.1f * dt; }
    else if (my_ent >= 0 && V[my_ent].flags & EF_ENGAGED && V[my_ent].target < MAXENT && V[V[my_ent].target].type) {
        const View *f = &V[V[my_ent].target];           /* a fight without its own camera: keep the foe before us */
        if (hypotf(f->x - my_x, f->y - my_y) > 10) bc.yaw += wrap_pi(ahead_yaw(f->x - my_x, f->y - my_y) + 0.5f - bc.yaw) * fminf(1, dt * 2);
    } else if (my_moving && turn_at > 0.4f) bc.yaw += walk_vx * 1.15f * dt;      /* it comes round behind whoever walks to the side */
    bc.yaw = wrap_pi(bc.yaw);
    float e = fminf(1, dt * 3.2f);
    bc.x += (my_x - bc.x) * fminf(1, dt * 9); bc.y += (my_y - bc.y) * fminf(1, dt * 9);
    /* up in the air the eye goes up with us, and looks at the ground ahead */
    float up = my_ent >= 0 ? P[my_ent].high / HIGH_BEHIND : 0, tilt = 0.33f + 0.13f * up, eye = FOLLOW_DIST * sinf(0.33f) + (HIGH_BEHIND + 34) * up;
    bc.dist += (eye / sinf(tilt) - bc.dist) * e; bc.pitch += (tilt - bc.pitch) * e; cam_sy += (180 - 16 * up - cam_sy) * e;
    if (up > 0) { float o = fmaxf(0, bc.dist * cosf(bc.pitch) - FOLLOW_DIST * cosf(0.33f) - 26 * up) * fminf(1, up * 4); off_x = sinf(bc.yaw) * o; off_y = -cosf(bc.yaw) * o; bc.x += off_x; bc.y += off_y; }
    bc.sx += ((panel ? -VWw * 0.17f : 0) - bc.sx) * fminf(1, dt * 6);
    bc.sy = cam_sy;
    cam_set();
    float sx, sy;
    cam_see(my_x, my_y, my_ent >= 0 ? P[my_ent].high : 0, &sx, &sy, &hero_d);
}

/* ---------- cliffs ---------- */
typedef struct { short x, y; u8 side; } Edge;           /* a side of a rock tile that is open: 0 south, 1 north, 2 west, 3 east */
static Edge *edges[NZONES];
static int nedges[NZONES];
typedef struct { short x, y; u8 kind, var; } Crown;     /* trees on top of the cliffs */
static Crown *crowns[NZONES];
static int ncrowns[NZONES];
static float cliff_h(int zone) { return zone == Z_TOLL ? 78 : 40; }
static void find_edges(int zone) {
    const Zone *z = &ZN[zone];
    if (edges[zone]) return;
    edges[zone] = malloc(sizeof(Edge) * (size_t)(z->w * z->h * 4)); crowns[zone] = malloc(sizeof(Crown) * (size_t)(z->w * z->h));
    if (!edges[zone] || !crowns[zone]) return;
    static const signed char N[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        if (z->t[y * z->w + x] != T_ROCK) continue;
        int by = 0;
        for (int k = 0; k < 4; k++) { int a = x + N[k][0], b = y + N[k][1]; if (a >= 0 && b >= 0 && a < z->w && b < z->h && z->t[b * z->w + a] != T_ROCK) { edges[zone][nedges[zone]++] = (Edge){(short)x, (short)y, (u8)k}; by = 1; } }
        u32 h = whash((u32)x, (u32)y, 77);
        if (zone != Z_TOLL && (by ? h % 5 == 0 : h % (snowy(zone) ? 3 : 2) == 0)) crowns[zone][ncrowns[zone]++] = (Crown){(short)(x * TILE + 3 + (h >> 4) % 10), (short)(y * TILE + 3 + (h >> 9) % 10), by ? PR_BUSH : (h >> 14) % 5 < 2 || snowy(zone) ? PR_PINE : PR_TREE, (u8)(h >> 18 & 3)};
    }
}
enum { WTW = 128, WTH = 80 };
static SDL_Texture *wall_tex[3];                        /* cliffs under the sky, and the walls of the tollhouse */
static u32 wall_px(int cave, int x, int y) {            /* y counts down from the top */
    int n0 = NOISE(0, x * 2, y * 2), n1 = NOISE(1, x * 2, y * 2);
    if (cave == 1) {
        int row = y / 10, off = (row & 1) * 8, u = (x + off) % 16, v = y % 10;
        u32 k = mul(PX(104, 94, 128), 0.84f + (whash((u32)(((x + off) % WTW) / 16), (u32)row, 15) & 31) * 0.010f);
        if (y < 8) { k = PX(134, 122, 160); if (y == 7) k = mul(k, 0.6f); else if (y == 0) k = mul(k, 1.2f); if (x % 32 == 0) k = mul(k, 0.7f); return k; }
        if (u == 0 || v == 0) k = mul(k, 0.6f); else if (v == 1 || u == 1) k = mul(k, 1.18f); else if (v == 9) k = mul(k, 0.84f);
        if (n1 > 170 && y > 30) k = mix(k, PX(66, 104, 84), 0.45f);
        if (n0 > 214) k = mul(k, 0.74f);
        return y > WTH - 8 ? mul(k, 0.7f) : k;
    }
    int lip = 5 + (int)(whash((u32)x / 2, 3, 16) % 5) + (NOISE(1, x * 2, 9) >> 6), h = 40;       /* only the upper 40 are used */
    if (cave && y < lip) return y == lip - 1 ? PX(150, 172, 206) : y < 2 ? PX(255, 255, 255) : PX(232, 240, 252);
    if (y < lip) return y == lip - 1 ? PX(58, 108, 62) : (whash((u32)x, (u32)y, 4) & 7) == 0 ? PX(150, 200, 96) : y < 2 ? PX(136, 186, 88) : PX(100, 156, 74);
    int col = (x + n1 / 20) % 16, face = (int)(whash((u32)((x + n1 / 20) % WTW) / 16, 7, 18) & 3), lay = (y + n1 / 22) % 11;
    float f = 0.80f + face * 0.06f + (col < 3 ? 0.17f : col > 13 ? -0.24f : 0) + (lay == 0 ? -0.2f : lay == 1 ? 0.1f : 0) + (n0 > 190 ? 0.08f : n0 < 60 ? -0.1f : 0) - 0.18f * y / h;
    if (y < lip + 3) f -= 0.24f;
    u32 c = mul(cave ? PX(150, 150, 170) : PX(176, 146, 122), f);
    if (cave) return lay == 1 && col < 11 && y > lip + 3 ? PX(226, 236, 250) : y > h - 6 && NOISE(1, x * 2, 40) > 70 + (h - y) * 16 ? PX(236, 242, 252) : c;
    if (y > h - 9 && NOISE(1, x * 2, 40) > 60 + (h - y) * 16) c = mix(c, PX(92, 140, 72), 0.75f);
    return c;
}
static SDL_Texture *wall_of(int zone) {
    int cave = zone == Z_TOLL ? 1 : snowy(zone) ? 2 : 0;
    if (wall_tex[cave]) return wall_tex[cave];
    u32 *b = malloc(sizeof(u32) * WTW * WTH);
    SDL_Texture *t = b ? SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, WTW, WTH) : NULL;
    if (t) {
        for (int y = 0; y < WTH; y++) for (int x = 0; x < WTW; x++) b[y * WTW + x] = wall_px(cave, x, y);
        SDL_UpdateTexture(t, NULL, b, WTW * 4); SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    }
    free(b);
    return wall_tex[cave] = t;
}
/* seen from above only the faces to the south show */
static void draw_faces(int zone, u32 lc) {
    SDL_Texture *t = wall_of(zone);
    int H = zone == Z_TOLL ? 24 : 22;
    if (!t) return;
    SDL_SetTextureColorMod(t, (u8)cr(lc), (u8)cg(lc), (u8)cb(lc)); SDL_SetTextureAlphaMod(t, 255);
    for (int i = 0; i < nedges[zone]; i++) if (edges[zone][i].side == 0) {
        const Edge *e = &edges[zone][i];
        SDL_Rect d = {e->x * TILE - cam_x, (e->y + 1) * TILE - H - cam_y, TILE, H}, s = {e->x % 8 * TILE, 0, TILE, H};
        if (d.x > -TILE && d.x < VWw && d.y > -H && d.y < 240) SDL_RenderCopy(eg.ren, t, &s, &d);
    }
    SDL_SetTextureColorMod(t, 255, 255, 255);
}

/* ---------- pictures laid on upright and sloping faces ---------- */
#if SDL_VERSION_ATLEAST(2, 0, 18)
typedef struct { float x, y, h, u, v; } P3;
static SDL_Vertex gvb[6 * 128];
static int ngvb;
static SDL_Texture *gvt;
static int land_quads;                                  /* how many were drawn, for measuring */
static void gsend(void) { if (ngvb) SDL_RenderGeometry(eg.ren, gvt, gvb, ngvb, NULL, 0); ngvb = 0; }
static SDL_Color lit(u32 c, float f, float a) { return (SDL_Color){(u8)clampf(cr(c) * f, 0, 255), (u8)clampf(cg(c) * f, 0, 255), (u8)clampf(cb(c) * f, 0, 255), (u8)(255 * a)}; }
/* a, b, c, d around the face; cut into nx by ny so that the picture keeps its perspective */
static void face3(SDL_Texture *t, P3 a, P3 b, P3 c, P3 d, int nx, int ny, SDL_Color q) {
    SDL_Vertex v[7][5];
    if (gvt != t || ngvb + nx * ny * 6 > LEN(gvb)) gsend();
    gvt = t;
    for (int i = 0; i <= nx; i++) for (int j = 0; j <= ny; j++) {
        float p = (float)i / nx, s = (float)j / ny, w0 = (1 - p) * (1 - s), w1 = p * (1 - s), w2 = p * s, w3 = (1 - p) * s;
        SDL_Vertex *o = &v[i][j];
        if (cam_see(a.x * w0 + b.x * w1 + c.x * w2 + d.x * w3, a.y * w0 + b.y * w1 + c.y * w2 + d.y * w3, a.h * w0 + b.h * w1 + c.h * w2 + d.h * w3, &o->position.x, &o->position.y, NULL) <= 0) return;
        o->tex_coord = (SDL_FPoint){a.u * w0 + b.u * w1 + c.u * w2 + d.u * w3, a.v * w0 + b.v * w1 + c.v * w2 + d.v * w3}; o->color = q;
    }
    for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) { SDL_Vertex *o = &gvb[ngvb]; o[0] = v[i][j]; o[1] = v[i + 1][j]; o[2] = v[i + 1][j + 1]; o[3] = v[i][j]; o[4] = v[i + 1][j + 1]; o[5] = v[i][j + 1]; ngvb += 6; land_quads++; }
}
static float eye_x, eye_y;
static void eye_set(void) { eye_x = bc.x - bc.dist * bc.cp * bc.s; eye_y = bc.y + bc.dist * bc.cp * bc.c; }
/* how far off things pale: into the dark below the ground, into nothing under the sky */
static float air(float d, int cave) { return cave ? clampf(1.22f - d / 420, 0.16f, 1.1f) : 1; }
/* something this wide at sx would cover the hero (in a fight: those who fight) */
static int in_front(float sx, float half) { return fabsf(sx - VWw / 2.0f - bc.sx) < half + (follow ? 14 : 110); }
/* below the ground: is there a wall between us and this spot? */
static int walled(float x, float y) {
    const Zone *z = &ZN[my_zone];
    float dx = eye_x - x, dy = eye_y - y, l = hypotf(dx, dy), sx, sy, dp;
    if (my_zone != Z_TOLL || !bc.on) return 0;
    for (float d = 8; d < l; d += 6) { float X = x + dx / l * d, Y = y + dy / l * d; if (cam_see(X, Y, 0, &sx, &sy, &dp) <= 0 || dp < hero_d) break; if (tile_at(z, (int)X / TILE, (int)Y / TILE) == T_ROCK) return 1; }
    return 0;
}
static int edge_seen(const Edge *e, float *depth) {
    float x0 = e->x * TILE, y0 = e->y * TILE, mx = x0 + 8, my = y0 + 8, sx, sy, k;
    if (e->side == 0) { my = y0 + 16; if (eye_y <= my) return 0; } else if (e->side == 1) { my = y0; if (eye_y >= my) return 0; } else if (e->side == 2) { mx = x0; if (eye_x >= mx) return 0; } else { mx = x0 + 16; if (eye_x <= mx) return 0; }
    k = cam_see(mx, my, 0, &sx, &sy, depth);
    return k > 0 && *depth < LAND_FAR && sx > -14 * k && sx < VWw + 14 * k;
}
static void draw_edge(int zone, const Edge *e, float depth, u32 lc) {
    static const float SH[4] = {1.0f, 0.66f, 0.80f, 0.92f};
    SDL_Texture *t = wall_of(zone);
    float x = e->x * TILE, y = e->y * TILE, h = cliff_h(zone), a = 1, sx, sy, u = (e->side < 2 ? e->x % 8 : e->y % 8) / 8.0f, v1 = h / WTH;
    float ax = e->side == 3 ? x + 16 : x, ay = e->side == 0 ? y + 16 : y, bx = e->side == 2 ? x : x + 16, by = e->side == 1 ? y : y + 16;
    cam_see(x + 8, y + 8, 0, &sx, &sy, NULL);
    if (depth < hero_d - 4 && in_front(sx, 12 * bc.f / depth)) a = 0.22f;          /* it stands between us and the hero */
    if (zone != Z_TOLL) a *= clampf((LAND_FAR - depth) / 160, 0, 1);
    float hh = h + (zone == Z_TOLL ? 0 : (whash((u32)(e->x / 3), (u32)(e->y / 3), 5) & 7) - 3.0f);
    face3(t, (P3){ax, ay, hh, u, 0}, (P3){bx, by, hh, u + 0.125f, 0}, (P3){bx, by, 0, u + 0.125f, v1}, (P3){ax, ay, 0, u, v1}, depth < 120 ? 3 : 1, 1, lit(lc, SH[e->side] * air(depth, zone == Z_TOLL), a));
}

/* from the air one sees the tops of the cliffs too: as many tiles in a row as belong together */
typedef struct { short x, y, n; } Top;
static Top *tops[NZONES];
static int ntops[NZONES];
static void find_tops(int zone) {
    const Zone *z = &ZN[zone];
    if (tops[zone] || !(tops[zone] = malloc(sizeof(Top) * (size_t)(z->w * z->h)))) return;
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int n = 0;
        while (n < 4 && x + n < z->w && z->t[y * z->w + x + n] == T_ROCK) n++;
        if (n) { tops[zone][ntops[zone]++] = (Top){(short)x, (short)y, (short)n}; x += n - 1; }
    }
}
static void draw_top(int zone, const Top *o, float depth, u32 lc) {
    const Zone *z = &ZN[zone];
    SDL_Texture *t = depth > 300 && ground_far[zone] ? ground_far[zone] : ground_tex[zone];
    float x = o->x * TILE, y = o->y * TILE, X = x + o->n * TILE, h = cliff_h(zone), a = clampf((LAND_FAR - depth) / 160, 0, 1), u0 = (float)o->x / z->w, u1 = (float)(o->x + o->n) / z->w, v0 = (float)o->y / z->h, v1 = (float)(o->y + 1) / z->h;
    if (t) face3(t, (P3){x, y, h, u0, v0}, (P3){X, y, h, u1, v0}, (P3){X, y + TILE, h, u1, v1}, (P3){x, y + TILE, h, u0, v1}, depth < 200 ? 4 : 1, 1, lit(lc, 1.05f, a));
}

/* ---------- houses: the painted front, wrapped round a box with a roof ---------- */
static int is_house(int kind) { return kind == PR_HOUSE || kind == PR_SHOP || kind == PR_INN; }
static void draw_house(const Prop *p, SDL_Texture *t, float depth, u32 lc) {
    float w = prop_w[p->kind], h = prop_h[p->kind], wy = h - (int)h * 45 / 100, rt = p->kind == PR_INN ? 8 : 6, W = w / 2 - 6, D = p->kind == PR_INN ? 60 : 44, wall = h - wy + 1, top = wall + (p->kind == PR_INN ? 34 : 26), a = 1, sx, sy;
    float x0 = p->x - W, x1 = p->x + W, y1 = p->y + 2, y0 = y1 - D, o = 5, eave = wall - 3, rx = W - D * 0.42f, ym = (y0 + y1) / 2;
    cam_see(p->x, ym, 0, &sx, &sy, NULL);
    if (depth < hero_d - 10 && in_front(sx, W * bc.f / depth)) a = 0.25f;
#define U(x_) ((x_) / w)
#define V_(y_) ((y_) / h)
    int S = eye_y > y1, N = eye_y < y0, Wd = eye_x < x0, E = eye_x > x1;
    float vt = V_(wy + 1), vb_ = V_(h - 1), s0 = U(6), s1 = U(29);
    if (N) for (int i = 0; i < 3; i++) { float q0 = x1 + (x0 - x1) * i / 3, q1 = x1 + (x0 - x1) * (i + 1) / 3; face3(t, (P3){q0, y0, wall, i & 1 ? s1 : s0, vt}, (P3){q1, y0, wall, i & 1 ? s0 : s1, vt}, (P3){q1, y0, 0, i & 1 ? s0 : s1, vb_}, (P3){q0, y0, 0, i & 1 ? s1 : s0, vb_}, 2, 2, lit(lc, 0.72f, a)); }
    if (Wd || E) for (int i = 0; i < 2; i++) { float x = Wd ? x0 : x1, q0 = y0 + D * i / 2, q1 = y0 + D * (i + 1) / 2; face3(t, (P3){x, q0, wall, i ? s1 : s0, vt}, (P3){x, q1, wall, i ? s0 : s1, vt}, (P3){x, q1, 0, i ? s0 : s1, vb_}, (P3){x, q0, 0, i ? s1 : s0, vb_}, 2, 2, lit(lc, Wd ? 0.80f : 0.88f, a)); }
    if (S) face3(t, (P3){x0, y1, wall, U(6), vt}, (P3){x1, y1, wall, U(w - 6), vt}, (P3){x1, y1, 0, U(w - 6), vb_}, (P3){x0, y1, 0, U(6), vb_}, 6, 2, lit(lc, 1, a));
    /* the roof slopes to all four sides; a side shows when the eye is above its plane */
    float eh = bc.dist * bc.sp, X0 = x0 - o, X1 = x1 + o, Y0 = y0 - o, Y1 = y1 + o, sl = (top - eave) / (Y1 - ym), sx_ = (top - eave) / (X1 - p->x - rx), r0 = p->x - rx, r1 = p->x + rx, ta = V_(rt + 1), tb = V_(wy);
    int Rs = eh > eave + (Y1 - eye_y) * sl, Rn = eh > eave + (eye_y - Y0) * sl, Rw = eh > eave + (eye_x - X0) * sx_, Re = eh > eave + (X1 - eye_x) * sx_;
    for (int far1 = 1; far1 >= 0; far1--) {             /* the ones turned away come first */
        if (Rn && far1 == S) face3(t, (P3){r1, ym, top, U(w * 0.14f), ta}, (P3){r0, ym, top, U(w * 0.86f), ta}, (P3){X0, Y0, eave, 1, tb}, (P3){X1, Y0, eave, 0, tb}, 4, 2, lit(lc, 0.72f, a));
        if (Rs && far1 != S) face3(t, (P3){r0, ym, top, U(w * 0.14f), ta}, (P3){r1, ym, top, U(w * 0.86f), ta}, (P3){X1, Y1, eave, 1, tb}, (P3){X0, Y1, eave, 0, tb}, 4, 2, lit(lc, 1.04f, a));
        if (!far1) {
            if (Rw) face3(t, (P3){r0, ym, top, U(w * 0.48f), ta}, (P3){r0, ym, top, U(w * 0.52f), ta}, (P3){X0, Y1, eave, U(w * 0.74f), tb}, (P3){X0, Y0, eave, U(w * 0.26f), tb}, 2, 3, lit(lc, 0.84f, a));
            if (Re) face3(t, (P3){r1, ym, top, U(w * 0.48f), ta}, (P3){r1, ym, top, U(w * 0.52f), ta}, (P3){X1, Y0, eave, U(w * 0.74f), tb}, (P3){X1, Y1, eave, U(w * 0.26f), tb}, 2, 3, lit(lc, 0.92f, a));
        }
    }
#undef U
#undef V_
}
#else
static void gsend(void) { }
#endif
#endif
