/* The land seen from behind your character: the camera that walks along, and
 * what then has to stand up from the map, cliffs and houses. Like the fight
 * it is only a way of looking; nothing here changes where anyone can go. */
#ifndef VW_LAND_H
#define VW_LAND_H
#include "stage.h"

static int behind;                                      /* Menu > Walking view */
static float turn_in, turn_drag, turn_at, walk_vx;                 /* the camera turned by buttons or a stick, by a finger or the mouse, how long ago, and the walk to the side of the picture */
static float cam_sy = 158;
static float reach = 1, reach_to = 1;                   /* how far things are drawn; less when the device can't keep up */
#define LAND_FAR (760 * reach)                          /* small things */
#define LAND_ALL 2600.0f                                /* whatever stands out: nothing of it may spring up as we come nearer */
#define ROCK_FAR (indoors(my_zone) ? fmaxf(LAND_FAR, 540) : 900 + 1200 * reach)      /* cliffs hold the land together: thinned out any nearer, it looks hollow */
#define FOLLOW_DIST 236.0f
#define CLOSEST 118.0f                                  /* with a wall behind us; nearer still, it looks down more steeply */
#define STEEPEST 1.0f
#define FOLLOW_TILT 0.28f                               /* how far down it looks: low enough that trees and houses stand up against the sky */

/* a device that can't keep up sees less far, and gets by without the shadows of clouds and, in the end, the light on the water */
static void pace_tick(float dt) {
    static float pace = 1 / 60.0f, slow_t, told = 5;
    pace += (dt - pace) * 0.02f; slow_t = pace > 0.0245f ? slow_t + dt : 0;
    if (slow_t > 2 && reach_to > 0.5f) { reach_to -= 0.15f; slow_t = 0; pace = 1 / 60.0f; }
    if (reach > reach_to) reach = fmaxf(reach_to, reach - dt * 0.08f);         /* bit by bit, so that nothing is gone all at once */
    if ((told -= dt) < 0) { told = 60; fprintf(stderr, "brightguard: %s, %.1f ms a frame, reach %.2f\n", follow ? "behind view" : bc.on ? "a fight" : "from above", pace * 1000, reach); }
}
static float ahead_yaw(float dx, float dy) { return atan2f(dy, dx) + 1.5707963f; }       /* the yaw that looks this way */
/* how far one can step back from here, in this direction, before a house, a cliff or the edge of the map is in the way */
static float step_back(float x, float y, float dx, float dy, float most) {
    const Zone *z = &ZN[my_zone];
    for (int a = 0; a < 2; a++) { float at_ = a ? y : x, d = a ? dy : dx, end = d > 0 ? (float)((a ? z->h : z->w) * TILE) : 0; if (fabsf(d) > 0.001f) most = fminf(most, fmaxf(0, (end - at_) / d)); }
    for (int i = 0; !indoors(my_zone) && i < z->npr; i++) {
        const Prop *p = &z->pr[i];
        if (!is_house(p->kind)) continue;
        const Home *o = home_tall(p->kind);
        float t0 = 0, t1 = most, lo[2] = {p->x - o->W - 10.0f, p->y - o->D - 8.0f}, hi[2] = {p->x + o->W + 10.0f, p->y + 10.0f}, at_[2] = {x, y}, d[2] = {dx, dy};
        for (int a = 0; a < 2; a++) {
            if (fabsf(d[a]) < 0.001f) { if (at_[a] < lo[a] || at_[a] > hi[a]) t1 = -1; continue; }
            float s0 = (lo[a] - at_[a]) / d[a], s1 = (hi[a] - at_[a]) / d[a];
            t0 = fmaxf(t0, fminf(s0, s1)); t1 = fminf(t1, fmaxf(s0, s1));
        }
        if (t1 > t0 && t0 < most) most = t0;
    }
    for (float d = 8; d < most; d += 5) { int tx = (int)floorf((x + dx * d) / TILE), ty = (int)floorf((y + dy * d) / TILE); if (tx >= 0 && ty >= 0 && tx < z->w && ty < z->h && tile_at(z, tx, ty) == T_ROCK) return d - 5; }
    return most;
}
static void follow_tick(float dt, int panel) {
    static const float D[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    static float off_x, off_y;                          /* from where we are to where it looks: ahead, when we fly */
    bc.x -= off_x; bc.y -= off_y; off_x = off_y = 0;
    if (!bc.on || hypotf(my_x - bc.x, my_y - bc.y) > 150) {
        bc.on = follow = 1; bc.x = my_x; bc.y = my_y; bc.sx = 0; cam_sy = 176;
        bc.yaw = ahead_yaw(D[my_dir & 3][0], D[my_dir & 3][1]); bc.pitch = 0.40f;
        bc.dist = fmaxf(130, step_back(my_x, my_y, -sinf(bc.yaw), cosf(bc.yaw), FOLLOW_DIST)) + 34;
    }
    follow = 1;
    turn_at += dt;
    /* frames are timed in whole milliseconds and a finger reports when it likes: taken as they come, both make a turn stutter */
    static float even = 1 / 60.0f, glide_in;
    even += (dt - even) * (fabsf(dt - even) > 0.012f ? 1 : 0.12f); dt = even;
    if (turn_drag != 0) { turn_at = 0; glide_in += turn_drag * 3.2f; turn_drag = 0; }
    if (glide_in != 0) { float o = glide_in * fminf(1, dt * 22); if (fabsf(glide_in) < 0.0004f) o = glide_in; bc.yaw += o; glide_in -= o; turn_at = 0; }
    if (turn_in != 0) { turn_at = 0; bc.yaw += turn_in * 2.1f * dt; }
    else if (my_ent >= 0 && V[my_ent].flags & EF_ENGAGED && V[my_ent].target < MAXENT && V[V[my_ent].target].type) {
        const View *f = &V[V[my_ent].target];           /* a fight without its own camera: keep the foe before us */
        if (hypotf(f->x - my_x, f->y - my_y) > 10) bc.yaw += wrap_pi(ahead_yaw(f->x - my_x, f->y - my_y) + 0.5f - bc.yaw) * fminf(1, dt * 2);
    } else if (my_moving && turn_at > 0.4f) bc.yaw += walk_vx * 1.15f * dt;      /* it comes round behind whoever walks to the side */
    bc.yaw = wrap_pi(bc.yaw);
    float e = fminf(1, dt * 4.5f);
    bc.x += (my_x - bc.x) * fminf(1, dt * 9); bc.y += (my_y - bc.y) * fminf(1, dt * 9);
    /* up in the air the eye goes up with us, and looks at the ground ahead */
    float up = my_ent >= 0 ? P[my_ent].high / HIGH_BEHIND : 0, tilt = FOLLOW_TILT + 0.18f * up, eye = FOLLOW_DIST * sinf(FOLLOW_TILT) + (HIGH_BEHIND + 34) * up;
    float want = eye / sinf(tilt);
    /* a wall behind us: it comes closer and looks down over our head rather than through the wall. It feels for
     * walls to both sides as well, so it has begun to move before the wall is there, and never starts or stops with a jerk */
    static float pull, dip;
    if (up < 0.2f) {
        float sum = 0, all = 0;
        for (int i = -4; i <= 4; i++) { float a = bc.yaw + i * 0.16f, w = 5 - abs(i); sum += w * step_back(my_x, my_y, -sinf(a), cosf(a), want * cosf(tilt)); all += w; }
        float full = want * cosf(tilt), room = fminf(sum / all, step_back(my_x, my_y, -sinf(bc.yaw), cosf(bc.yaw), full)) - 4;
        if (room < full) {
            float p = tilt + (0.60f - tilt) * (1 - room / full);
            want = fmaxf(CLOSEST, room / cosf(p)); tilt = fminf(want > CLOSEST ? p : fmaxf(p, acosf(clampf(room / CLOSEST, 0, 1))), STEEPEST);
        }
    }
    if (fabsf(want - bc.dist) > 200) pull = dip = 0;
    pull += ((want - bc.dist) * 9 - pull * 6) * dt; bc.dist += pull * dt; dip += ((tilt - bc.pitch) * 9 - dip * 6) * dt; bc.pitch += dip * dt;
    { float air_ = clampf(up * 5, 0, 1); bc.dist += (want - bc.dist) * air_; bc.pitch += (tilt - bc.pitch) * air_; if (air_ >= 1) pull = dip = 0; }      /* off the ground it keeps to the bird: lagging behind, it would lose sight of it */
    cam_sy += (180 - 16 * up - cam_sy) * e;
    if (up > 0) { float o = fmaxf(0, bc.dist * cosf(bc.pitch) - FOLLOW_DIST * cosf(FOLLOW_TILT) - 26 * up) * fminf(1, up * 4); off_x = sinf(bc.yaw) * o; off_y = -cosf(bc.yaw) * o; bc.x += off_x; bc.y += off_y; }
    bc.sx += ((panel && !upright ? -VWw * 0.17f : 0) - bc.sx) * fminf(1, dt * 6);
    bc.sy = cam_sy + down_by();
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
static float cliff_h(int zone) { return zone == Z_TOLL ? 96 : 70; }
static void find_edges(int zone) {
    const Zone *z = &ZN[zone];
    if (edges[zone]) return;
    edges[zone] = malloc(sizeof(Edge) * (size_t)(z->w * z->h * 4)); crowns[zone] = malloc(sizeof(Crown) * (size_t)(z->w * z->h));
    if (!edges[zone] || !crowns[zone]) return;
    static const signed char N[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        if (z->t[y * z->w + x] != T_ROCK) continue;
        int by = 0;
        for (int k = 0; k < 4; k++) { int a = x + N[k][0], b = y + N[k][1]; int out = a < 0 || b < 0 || a >= z->w || b >= z->h; if (out ? zone != Z_TOLL : z->t[b * z->w + a] != T_ROCK) { edges[zone][nedges[zone]++] = (Edge){(short)x, (short)y, (u8)k}; by |= !out; } }       /* (and where the map ends: who comes in looks from out there) */
        u32 h = whash((u32)x, (u32)y, 77);
        if (zone != Z_TOLL && (by ? h % 5 == 0 : h % (snowy(zone) ? 3 : 2) == 0)) crowns[zone][ncrowns[zone]++] = (Crown){(short)(x * TILE + 3 + (h >> 4) % 10), (short)(y * TILE + 3 + (h >> 9) % 10), by ? PR_BUSH : (h >> 14) % 5 < 2 || snowy(zone) ? PR_PINE : PR_TREE, (u8)(h >> 18 & 3)};
    }
}
enum { WTW = 128, WTH = 100 };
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
    int lip = 5 + (int)(whash((u32)x / 2, 3, 16) % 5) + (NOISE(1, x * 2, 9) >> 6), h = 70;       /* as high as cliff_h; from above only the upper 22 show */
    if (cave && y < lip) return y == lip - 1 ? PX(150, 172, 206) : y < 2 ? PX(255, 255, 255) : PX(232, 240, 252);
    if (y < lip) return y == lip - 1 ? PX(58, 108, 62) : (whash((u32)x, (u32)y, 4) & 7) == 0 ? PX(150, 200, 96) : y < 2 ? PX(136, 186, 88) : PX(100, 156, 74);
    int col = (x + n1 / 20) % 16, face = (int)(whash((u32)((x + n1 / 20) % WTW) / 16, 7, 18) & 3), lay = (y + n1 / 22) % 11;
    float f = 0.80f + face * 0.06f + (col < 3 ? 0.17f : col > 13 ? -0.24f : 0) + (lay == 0 ? -0.2f : lay == 1 ? 0.1f : 0) + (n0 > 190 ? 0.08f : n0 < 60 ? -0.1f : 0) - 0.18f * (y < 40 ? y : 40) / 40;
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
    for (int i = 0; i < nedges[zone]; i++) if (edges[zone][i].side == 0 && edges[zone][i].y + 1 < ZN[zone].h) {
        const Edge *e = &edges[zone][i];
        SDL_Rect d = {e->x * TILE - cam_x, (e->y + 1) * TILE - H - cam_y, TILE, H}, s = {e->x % 8 * TILE, 0, TILE, H};
        if (d.x > -TILE && d.x < VWw && d.y > -H && d.y < VWh) SDL_RenderCopy(eg.ren, t, &s, &d);
    }
    SDL_SetTextureColorMod(t, 255, 255, 255);
}

/* ---------- pictures laid on upright and sloping faces ---------- */
#if SDL_VERSION_ATLEAST(2, 0, 18)
typedef struct { float x, y, h, u, v; } P3;
static SDL_Vertex gvb[6 * 256];
static int ngvb;
static SDL_Texture *gvt;
static int land_quads, land_sends;                      /* how many were drawn, and in how many goes, for measuring */
static void gsend(void) { if (ngvb) { SDL_RenderGeometry(eg.ren, gvt, gvb, ngvb, NULL, 0); land_sends++; } ngvb = 0; }
static SDL_Color lit(u32 c, float f, float a) { return (SDL_Color){(u8)clampf(cr(c) * f, 0, 255), (u8)clampf(cg(c) * f, 0, 255), (u8)clampf(cb(c) * f, 0, 255), (u8)(255 * a)}; }
/* a, b, c, d around the face; cut into nx by ny so that the picture keeps its perspective: inside one piece it is laid flat,
 * and pieces that are too large slide about when the camera turns */
enum { NXMAX = 20, NYMAX = 12 };
static void face3(SDL_Texture *t, P3 a, P3 b, P3 c, P3 d, int nx, int ny, SDL_Color q) {
    static SDL_Vertex v[NXMAX + 1][NYMAX + 1];
    static u8 ok[NXMAX + 1][NYMAX + 1];
    nx = clampi(nx, 1, NXMAX); ny = clampi(ny, 1, NYMAX);
    if (gvt != t) { gsend(); smooth(t); }
    gvt = t;
    for (int i = 0; i <= nx; i++) for (int j = 0; j <= ny; j++) {
        float p = (float)i / nx, s = (float)j / ny, w0 = (1 - p) * (1 - s), w1 = p * (1 - s), w2 = p * s, w3 = (1 - p) * s;
        SDL_Vertex *o = &v[i][j];
        ok[i][j] = cam_see(a.x * w0 + b.x * w1 + c.x * w2 + d.x * w3, a.y * w0 + b.y * w1 + c.y * w2 + d.y * w3, a.h * w0 + b.h * w1 + c.h * w2 + d.h * w3, &o->position.x, &o->position.y, NULL) > 0;
        o->tex_coord = (SDL_FPoint){a.u * w0 + b.u * w1 + c.u * w2 + d.u * w3, a.v * w0 + b.v * w1 + c.v * w2 + d.v * w3}; o->color = q;
    }
    for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) {
        if (!(ok[i][j] && ok[i + 1][j] && ok[i + 1][j + 1] && ok[i][j + 1])) continue;                 /* this piece reaches behind us */
        if (ngvb + 6 > LEN(gvb)) gsend();
        SDL_Vertex *o = &gvb[ngvb]; o[0] = v[i][j]; o[1] = v[i + 1][j]; o[2] = v[i + 1][j + 1]; o[3] = v[i][j]; o[4] = v[i + 1][j + 1]; o[5] = v[i][j + 1]; ngvb += 6; land_quads++;
    }
}
static float eye_x, eye_y;
static void eye_set(void) { eye_x = bc.x - bc.dist * bc.cp * bc.s; eye_y = bc.y + bc.dist * bc.cp * bc.c; }
/* how far off things pale: into the dark below the ground, into nothing under the sky */
static float air(float d, int cave) { return cave ? clampf(1.22f - d / 420, 0.16f, 1.1f) : 1; }
/* something this wide at sx would cover the hero (in a fight: those who fight) */
static int in_front(float sx, float half) { return fabsf(sx - VWw / 2.0f - bc.sx) < half + (follow ? 14 : 110); }
/* the same, with soft edges: how much something at this depth stands in the way, 0 to 1 */
static float covers(float sx, float half, float depth) { return clampf((half + (follow ? 20 : 116) - fabsf(sx - VWw / 2.0f - bc.sx)) / 12, 0, 1) * clampf((hero_d - depth) / 4, 0, 1); }
/* A cliff between the eye and the hero is cut away, with its trees: 0 not, 1 quite. Beside us it stays. */
static float cut;
static void cut_tick(float dt) {
    const Zone *z = &ZN[my_zone];
    static int was = -1;
    float dx = eye_x - my_x, dy = eye_y - my_y, l = hypotf(dx, dy), h = my_ent >= 0 ? P[my_ent].high : 0;
    int hit = 0;
    /* (in a fight the camera sways: whatever it may sway behind is gone from the start) */
    if (!indoors(my_zone) && h < 20) for (int r = follow ? 0 : -2; r <= (follow ? 0 : 2) && !hit; r++) for (float d = 10, c = cosf(r * 0.16f), s = sinf(r * 0.16f); d < l - 2 && !hit; d += 6) { int tx = (int)floorf((my_x + (dx * c - dy * s) / l * d) / TILE), ty = (int)floorf((my_y + (dx * s + dy * c) / l * d) / TILE); hit = tx >= 0 && ty >= 0 && tx < z->w && ty < z->h && tile_at(z, tx, ty) == T_ROCK; }
    if (was != my_zone) { was = my_zone; cut = (float)hit; }
    cut += clampf(hit - cut, -dt * 4, dt * 4);
}
/* how much something round, this wide, stands on the line from the hero to the eye: 0 to 1 */
static float between(float x, float y, float r) {
    float dx = eye_x - my_x, dy = eye_y - my_y, u = clampf(((x - my_x) * dx + (y - my_y) * dy) / (dx * dx + dy * dy + 1), 0, 1);
    return clampf((r + 8 - hypotf(x - my_x - dx * u, y - my_y - dy * u)) / 8, 0, 1);
}
static float uncut(float depth) { return 1 - cut * clampf((hero_d - 6 - depth) / 24, 0, 1); }
/* Where a cliff is cut it is not hollow: between a tile that stands and the one before it that is gone there is rock.
   How much of it shows; side: which way it looks */
static float cut_face(const Zone *z, int x, int y, int side, float *depth) {
    static const signed char N[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    int a = x + N[side][0], b = y + N[side][1];
    float mx = x * TILE + 8 + N[side][0] * 8.0f, my = y * TILE + 8 + N[side][1] * 8.0f, sx, sy, own, his, k;
    if (a < 0 || b < 0 || a >= z->w || b >= z->h || z->t[b * z->w + a] != T_ROCK) return 0;      /* a side of its own (find_edges) */
    if ((eye_x - mx) * N[side][0] + (eye_y - my) * N[side][1] <= 0) return 0;
    if (cam_see(x * TILE + 8, y * TILE + 8, 0, &sx, &sy, &own) <= 0 || cam_see(a * TILE + 8, b * TILE + 8, 0, &sx, &sy, &his) <= 0) return 0;
    if ((k = cam_see(mx, my, 0, &sx, &sy, depth)) <= 0 || sx < -14 * k || sx > VWw + 14 * k) return 0;
    return clampf(uncut(own) - uncut(his), 0, 1);
}
static int edge_seen(const Edge *e, float *depth) {
    float x0 = e->x * TILE, y0 = e->y * TILE, mx = x0 + 8, my = y0 + 8, sx, sy, k;
    if (e->side == 0) { my = y0 + 16; if (eye_y <= my) return 0; } else if (e->side == 1) { my = y0; if (eye_y >= my) return 0; } else if (e->side == 2) { mx = x0; if (eye_x >= mx) return 0; } else { mx = x0 + 16; if (eye_x <= mx) return 0; }
    k = cam_see(mx, my, 0, &sx, &sy, depth);
    return k > 0 && *depth < ROCK_FAR && sx > -14 * k && sx < VWw + 14 * k;
}
static void draw_edge(int zone, const Edge *e, float depth, u32 lc, float section) {    /* section: a cut through the rock, and how much of it shows; else 0 */
    static const float SH[4] = {1.0f, 0.66f, 0.80f, 0.92f};
    SDL_Texture *t = wall_of(zone);
    float x = e->x * TILE, y = e->y * TILE, h = cliff_h(zone), a = 1, sx, sy, u = (e->side < 2 ? e->x % 8 : e->y % 8) / 8.0f, v1 = h / WTH;
    float ax = e->side == 3 ? x + 16 : x, ay = e->side == 0 ? y + 16 : y, bx = e->side == 2 ? x : x + 16, by = e->side == 1 ? y : y + 16;
    cam_see(x + 8, y + 8, 0, &sx, &sy, NULL);
    a = 1 - 0.94f * covers(sx, 12 * bc.f / depth, depth);                          /* it stands between us and the hero */
    if (zone != Z_TOLL) a *= clampf((ROCK_FAR - depth) / 200, 0, 1) * (section > 0 ? section : uncut(depth));
    if (a < 0.02f) return;
    float near_k = depth < 200 ? bc.f / fmaxf(depth - 10, 20) / 14 : 0;       /* close to, in small pieces, or the stones bend */
    float hh = h + (zone == Z_TOLL ? 0 : (whash((u32)(e->x / 3), (u32)(e->y / 3), 5) & 7) * 0.7f);
    face3(t, (P3){ax, ay, hh, u, 0}, (P3){bx, by, hh, u + 0.125f, 0}, (P3){bx, by, 0, u + 0.125f, v1}, (P3){ax, ay, 0, u, v1}, (int)(20 * near_k), (int)(h * near_k / 3), lit(lc, SH[e->side] * air(depth, zone == Z_TOLL), a));
}

/* the ground goes on for a while past the edge of the map: a piece of its own grass, laid again and again */
static void draw_apron(SDL_Texture *g, u32 lc) {
    static short from[NZONES][2];
    const Zone *z = &ZN[my_zone];
    enum { AP = 3 * TILE };
    int W = z->w * TILE, H = z->h * TILE, cx = (int)floorf(bc.x / AP), cy = (int)floorf(bc.y / AP);
    if (!g || my_zone == Z_TOLL || (bc.x > 420 && bc.y > 420 && bc.x < W - 420 && bc.y < H - 420)) return;
    if (!from[my_zone][0]) for (int y = 2, ok = 0; y < z->h - 5 && !ok; y++) for (int x = 2; x < z->w - 5 && !ok; x++) {
        ok = 1;
        for (int j = -1; j < 4 && ok; j++) for (int i = -1; i < 4 && ok; i++) ok = tile_at(z, x + i, y + j) == T_GRASS && !blocked(z, x + i, y + j);
        if (ok || !from[my_zone][0]) { from[my_zone][0] = (short)x; from[my_zone][1] = (short)y; }
    }
    for (int gy = cy - 9; gy <= cy + 9; gy++) for (int gx = cx - 9; gx <= cx + 9; gx++) {
        float x0 = gx * AP, y0 = gy * AP, x1 = x0 + AP, y1 = y0 + AP, sx, sy, dp;
        if (x0 >= 0 && y0 >= 0 && x1 <= W && y1 <= H) continue;
        if (x0 >= 0 && x0 < W && y0 >= 0 && y0 < H) { if (x1 > W) x0 = W; else if (y1 > H) y0 = H; }      /* the map ends within this piece */
        if (my_zone == Z_SHORE && y0 > 44 * TILE) continue;
        if (cam_see((x0 + x1) / 2, (y0 + y1) / 2, 0, &sx, &sy, &dp) <= -1 || dp > 430 || dp < -AP) continue;
        float a = clampf((430 - dp) / 220, 0, 1), u0 = (from[my_zone][0] * TILE + 0.5f) / W, u1 = ((from[my_zone][0] + 3) * TILE - 0.5f) / W, v0 = (from[my_zone][1] * TILE + 0.5f) / H, v1 = ((from[my_zone][1] + 3) * TILE - 0.5f) / H;
        if (gx & 1) { float q = u0; u0 = u1; u1 = q; }      /* every other piece the other way round, so that they join */
        if (gy & 1) { float q = v0; v0 = v1; v1 = q; }
        face3(g, (P3){x0, y0, 0, u0, v0}, (P3){x1, y0, 0, u1, v0}, (P3){x1, y1, 0, u1, v1}, (P3){x0, y1, 0, u0, v1}, dp < 160 ? 6 : 2, dp < 160 ? 6 : 2, lit(lc, 1, a));
    }
    gsend();
}
/* the tops of the cliffs, which the trees on them stand on: two tiles in a row where they belong together */
typedef struct { short x, y, n; } Top;
static Top *tops[NZONES];
static int ntops[NZONES];
static void find_tops(int zone) {
    const Zone *z = &ZN[zone];
    if (tops[zone] || !(tops[zone] = malloc(sizeof(Top) * (size_t)(z->w * z->h)))) return;
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int n = 0;
        while (n < 2 && x + n < z->w && z->t[y * z->w + x + n] == T_ROCK) n++;
        if (n) { tops[zone][ntops[zone]++] = (Top){(short)x, (short)y, (short)n}; x += n - 1; }
    }
}
static void draw_top(int zone, const Top *o, float depth, u32 lc) {
    const Zone *z = &ZN[zone];
    SDL_Texture *t = depth > 300 && ground_far[zone] ? ground_far[zone] : ground_tex[zone];
    float x = o->x * TILE, y = o->y * TILE, X = x + o->n * TILE, h = cliff_h(zone), a = clampf((ROCK_FAR - depth) / 200, 0, 1) * uncut(depth), sx, sy, u0 = (float)o->x / z->w, u1 = (float)(o->x + o->n) / z->w, v0 = (float)o->y / z->h, v1 = (float)(o->y + 1) / z->h;
    cam_see(x + o->n * 8, y + 8, h, &sx, &sy, NULL);
    a *= 1 - 0.94f * covers(sx, 20 * bc.f / fmaxf(depth, 24), depth);
    if (t && a > 0.02f) face3(t, (P3){x, y, h, u0, v0}, (P3){X, y, h, u1, v0}, (P3){X, y + TILE, h, u1, v1}, (P3){x, y + TILE, h, u0, v1}, depth < 200 ? 3 : 1, depth < 140 ? 2 : 1, lit(lc, 1.05f, a));
}

/* The road goes on where the map ends: the last tiles inside, turned over again and again, until it is lost in the meadow.
   Without it a way out looks like a hole with a green cloth behind it. */
static int way_out(const Zone *z, const Exit *q, float *x, float *y, float *dx, float *dy) {       /* the middle of the border there, and which way is out */
    *x = (q->x + q->w * 0.5f) * TILE; *y = (q->y + q->h * 0.5f) * TILE; *dx = *dy = 0;
    if (q->x == 0 && q->w < q->h) { *x = 0; *dx = -1; } else if (q->x + q->w >= z->w && q->w < q->h) { *x = (float)(z->w * TILE); *dx = 1; }
    else if (q->y == 0) { *y = 0; *dy = -1; } else if (q->y + q->h >= z->h) { *y = (float)(z->h * TILE); *dy = 1; }
    return !indoors(my_zone) && *dx + *dy != 0;
}
static void draw_ways(const Zone *z, SDL_Texture *g, u32 lc) {
    enum { STEP = 4 * TILE, STEPS = 8 };
    float W = (float)(z->w * TILE), H = (float)(z->h * TILE), x, y, dx, dy;
    if (g) for (int i = 0; i < z->nex; i++) if (way_out(z, &z->ex[i], &x, &y, &dx, &dy) && hypotf(x - my_x, y - my_y) < LAND_ALL) {
        float half = (dx != 0 ? z->ex[i].h : z->ex[i].w) * TILE * 0.5f + 6;
        for (int k = 0; k < STEPS; k++) {
            P3 p[4];
            for (int j = 0; j < 4; j++) {
                int far_ = j == 0 || j == 1;
                float side = j == 0 || j == 3 ? -half : half, out = (float)((k + far_) * STEP) - 10, in = (k + far_) & 1 ? (float)STEP : 12;      /* (the last tiles are ragged with the rock beside them) */
                p[j] = (P3){x + dx * out + dy * side, y + dy * out + dx * side, 0, (x - dx * in + dy * side) / W, (y - dy * in + dx * side) / H};
            }
            face3(g, p[0], p[1], p[2], p[3], 4, 4, lit(lc, 1, k < STEPS - 3 ? 1 : (STEPS - k) * 0.25f));
        }
    }
    gsend();
}
/* trees out there, seen through the gap: this near to a way out, but not on it */
static int near_way(const Zone *z, float px, float py) {     /* on the road that leads out there */
    float x, y, dx, dy;
    for (int i = 0; i < z->nex; i++) if (way_out(z, &z->ex[i], &x, &y, &dx, &dy) && fabsf((px - x) * dy + (py - y) * dx) < (dx != 0 ? z->ex[i].h : z->ex[i].w) * TILE * 0.5f + 40 && (px - x) * dx + (py - y) * dy > -40) return 1;
    return 0;
}
static int by_way_out(const Zone *z, float px, float py) {
    float x, y, dx, dy;
    for (int i = 0; i < z->nex; i++) if (way_out(z, &z->ex[i], &x, &y, &dx, &dy) && hypotf(x - my_x, y - my_y) < LAND_ALL) {
        float out = (px - x) * dx + (py - y) * dy, side = fabsf((px - x) * dy + (py - y) * dx);
        if (out > 40 && out < 520 && side < 260 && (out > 400 || side > (dx != 0 ? z->ex[i].h : z->ex[i].w) * TILE * 0.5f + 26)) return 1;
    }
    return 0;
}

/* ---------- houses: a box under a roof, papered with homes.h ---------- */
typedef struct { float x0, y0, x1, y1; } Plot;
static Plot plot_of(const Prop *p) { const Home *o = home_tall(p->kind); return (Plot){p->x - o->W, p->y + 2 - o->D, p->x + o->W, p->y + 2}; }
/* what stands on our side of a wall that we see comes after the house, everything else before it */
static int before_house(const Plot *q, float x, float y) { return !((eye_y > q->y1 && y >= q->y1) || (eye_y < q->y0 && y <= q->y0) || (eye_x < q->x0 && x <= q->x0) || (eye_x > q->x1 && x >= q->x1)); }
static int house_seen(const Prop *p, float *depth) {
    const Home *o = home_tall(p->kind);
    float cx = p->x, cy = p->y + 2 - o->D / 2.0f, dx = cx - bc.x, dy = cy - bc.y, sx, sy, dp, lo = 1e9f, hi = -1e9f;
    int any = 0;
    *depth = bc.dist - (-dx * bc.s + dy * bc.c) * bc.cp;
    if (*depth > LAND_ALL) return 0;
    for (int i = 0; i < 8; i++) if (cam_see(cx + (i & 1 ? o->W : -o->W), cy + (i & 2 ? o->D : -o->D) / 2.0f, i & 4 ? o->wall + o->rise : 0, &sx, &sy, &dp) > 0) { any++; lo = fminf(lo, sx); hi = fmaxf(hi, sx); }
    return any && (any < 8 || (hi > -10 && lo < VWw + 10));
}
/* does the line from the hero to the eye go through it? */
static int house_hides(const Plot *q) {
    float t0 = 0, t1 = 1, d[2] = {eye_x - my_x, eye_y - my_y}, o[2] = {my_x, my_y}, lo[2] = {q->x0 - 8, q->y0 - 8}, hi[2] = {q->x1 + 8, q->y1 + 4};
    for (int a = 0; a < 2; a++) {
        if (fabsf(d[a]) < 0.01f) { if (o[a] < lo[a] || o[a] > hi[a]) return 0; continue; }
        float s0 = (lo[a] - o[a]) / d[a], s1 = (hi[a] - o[a]) / d[a];
        if (s0 > s1) { float t = s0; s0 = s1; s1 = t; }
        t0 = fmaxf(t0, s0); t1 = fminf(t1, s1);
    }
    return t1 > t0;
}
static float house_a[MAXPROPS];                         /* one in the way turns to glass, slowly */
static void draw_house(const Prop *p, float depth, u32 lc) {
    static int was = -1;
    const Home *o = home_tall(p->kind);
    Plot q = plot_of(p);
    int id = (int)(p - ZN[my_zone].pr), S = eye_y > q.y1, N = eye_y < q.y0, Wd = eye_x < q.x0, E = eye_x > q.x1;
    float sx, sy, e = EAVES, wall = o->wall, top = wall + o->rise, eave = wall - 3, D = o->D, W2 = o->W * 2, ym = (q.y0 + q.y1) / 2, pw = home_pw(o), ph = home_ph(o), rl = floorf(home_slope(o));
    if (was != my_zone) { was = my_zone; for (int i = 0; i < MAXPROPS; i++) house_a[i] = 1; }
    cam_see(p->x, ym, 0, &sx, &sy, NULL);
    float beside = hypotf(fmaxf(0, fmaxf(q.x0 - eye_x, eye_x - q.x1)), fmaxf(0, fmaxf(q.y0 - eye_y, eye_y - q.y1)));      /* so close to the eye that it would only be in the way */
    float to = (my_ent < 0 || P[my_ent].high < 60) && (house_hides(&q) || beside < 46 || (!follow && depth < hero_d + 40 && in_front(sx, o->W * bc.f / fmaxf(depth, 24)))) ? 0.14f : 1, near_d = fmaxf(24, depth - o->W * 0.7f), px = bc.f / near_d;
    house_a[id] += clampf(to - house_a[id], -eg.dt * 3.5f, eg.dt * 3.5f);
    float a = house_a[id] * clampf((LAND_ALL - depth) / 400, 0, 1);
    if (a < 0.01f) return;
    SDL_Texture *t = home_pic(p->kind, p->var, snowy(my_zone), px * FS >= 2.6f ? 0 : px * FS >= 1.25f ? 1 : 2);
    int g = px > 2 ? 9 : px > 1 ? 12 : 20, uh = (int)(wall / g) / 2 + 1;           /* the size of a piece */
#define U(x_) ((x_) / pw)
#define V_(y_) ((y_) / ph)
    float f0 = V_(0.5f), f1 = V_(wall - 0.25f), s0 = V_(wall + 1.5f), s1 = V_(wall * 2 + 0.75f), r0 = V_(wall * 2 + 2.5f), r1 = V_(wall * 2 + 2 + rl - 0.5f);
    if (N) for (int i = 0; i < 2; i++) { float m = p->x, a0 = i ? m : q.x1, a1 = i ? q.x0 : m, u = U(D * 0.5f), l = o->W / D; face3(t, (P3){a0, q.y0, wall, u - U(D * 0.5f * fminf(l, 1)), s0}, (P3){a1, q.y0, wall, u + U(D * 0.5f * fminf(l, 1)), s0}, (P3){a1, q.y0, 0, u + U(D * 0.5f * fminf(l, 1)), s1}, (P3){a0, q.y0, 0, u - U(D * 0.5f * fminf(l, 1)), s1}, o->W / g + 1, uh, lit(lc, 0.72f, a)); }
    if (Wd || E) { float x = Wd ? q.x0 : q.x1; face3(t, (P3){x, q.y0, wall, U(0.5f), s0}, (P3){x, q.y1, wall, U(D - 0.5f), s0}, (P3){x, q.y1, 0, U(D - 0.5f), s1}, (P3){x, q.y0, 0, U(0.5f), s1}, o->D / g + 1, uh, lit(lc, Wd ? 0.80f : 0.88f, a)); }
    if (S) face3(t, (P3){q.x0, q.y1, wall, U(0.5f), f0}, (P3){q.x1, q.y1, wall, U(W2 - 0.5f), f0}, (P3){q.x1, q.y1, 0, U(W2 - 0.5f), f1}, (P3){q.x0, q.y1, 0, U(0.5f), f1}, (int)W2 / g + 1, uh, lit(lc, 1, a));
    /* the roof slopes to all four sides; a side shows when the eye is above its plane. The shingles run level on each. */
    float eh = bc.dist * bc.sp, X0 = q.x0 - e, X1 = q.x1 + e, Y0 = q.y0 - e, Y1 = q.y1 + e, hd = (Y1 - Y0) / 2, in = hd * 0.8f, R0 = X0 + in, R1 = X1 - in, sl = (top - eave) / hd, sx_ = (top - eave) / in, rw = X1 - X0;
    int Rs = eh > eave + (Y1 - eye_y) * sl, Rn = eh > eave + (eye_y - Y0) * sl, Rw = eh > eave + (eye_x - X0) * sx_, Re = eh > eave + (X1 - eye_x) * sx_, nr = (int)rw / g + 1, nd = (int)(Y1 - Y0) / g + 1, nh = (int)rl / g + 1;
    float mu = U(hd);
    for (int far1 = 1; far1 >= 0; far1--) {             /* the ones turned away come first */
        if (Rn && far1 == S) face3(t, (P3){R1, ym, top, U(in), r0}, (P3){R0, ym, top, U(rw - in), r0}, (P3){X0, Y0, eave, U(rw), r1}, (P3){X1, Y0, eave, 0, r1}, nr, nh, lit(lc, 0.72f, a));
        if (Rs && far1 != S) face3(t, (P3){R0, ym, top, U(in), r0}, (P3){R1, ym, top, U(rw - in), r0}, (P3){X1, Y1, eave, U(rw), r1}, (P3){X0, Y1, eave, 0, r1}, nr, nh, lit(lc, 1.04f, a));
        if (!far1) {
            if (Rw) face3(t, (P3){R0, ym, top, mu, r0}, (P3){R0, ym, top, mu, r0}, (P3){X0, Y1, eave, mu * 2, r1}, (P3){X0, Y0, eave, 0, r1}, nd, nh, lit(lc, 0.84f, a));
            if (Re) face3(t, (P3){R1, ym, top, mu, r0}, (P3){R1, ym, top, mu, r0}, (P3){X1, Y0, eave, mu * 2, r1}, (P3){X1, Y1, eave, 0, r1}, nd, nh, lit(lc, 0.92f, a));
        }
    }
    /* the chimney stands on the ridge */
    float cx = p->x + o->W * 0.34f, c0 = cx - 7, c1 = cx + 7, z0 = ym - 6, z1 = ym + 6, hb = top - 8, ht = top + 18, k0 = U(D + 2.5f), k1 = U(D + 1.5f + SMOKE_W), k2 = V_(wall + 1.5f), k3 = V_(wall + 0.5f + SMOKE_H);
    if (eye_y > z1) face3(t, (P3){c0, z1, ht, k0, k2}, (P3){c1, z1, ht, k1, k2}, (P3){c1, z1, hb, k1, k3}, (P3){c0, z1, hb, k0, k3}, 1, 2, lit(lc, 1, a));
    if (eye_y < z0) face3(t, (P3){c1, z0, ht, k0, k2}, (P3){c0, z0, ht, k1, k2}, (P3){c0, z0, hb, k1, k3}, (P3){c1, z0, hb, k0, k3}, 1, 2, lit(lc, 0.72f, a));
    if (eye_x < c0) face3(t, (P3){c0, z0, ht, k0, k2}, (P3){c0, z1, ht, k1, k2}, (P3){c0, z1, hb, k1, k3}, (P3){c0, z0, hb, k0, k3}, 1, 2, lit(lc, 0.8f, a));
    if (eye_x > c1) face3(t, (P3){c1, z1, ht, k0, k2}, (P3){c1, z0, ht, k1, k2}, (P3){c1, z0, hb, k1, k3}, (P3){c1, z1, hb, k0, k3}, 1, 2, lit(lc, 0.9f, a));
#undef U
#undef V_
}
#else
static void gsend(void) { }
#endif
#endif
