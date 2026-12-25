/* The third-person view, the land seen from behind your character: the camera that walks along, and
 * what then has to stand up from the map, cliffs and houses. Like the fight
 * it is only a way of looking; nothing here changes where anyone can go. */
#ifndef VW_LAND_H
#define VW_LAND_H
#include "stage.h"

static int behind;                                      /* Menu > View: third-person, or top-down */
static float turn_in, turn_drag, turn_at, walk_vx;                 /* the camera turned by buttons or a stick, by a finger or the mouse, how long ago, and the walk to the side of the picture */
static float cam_sy = 158;
static float reach = 1, reach_to = 1;                   /* how far things are drawn; less when the device can't keep up */
#define LAND_FAR (760 * reach)                          /* small things */
static float vista_melt;                                /* just flown into this land: what it looked like from outside melts into what it is, 1 to 0 */
static float haze;                                      /* in the air one sees only so far, and all comes out of the haze bit by bit: 0 on the ground, 1 up there */
static float mist;                                      /* the same on the ground, where it lies low: trees come out of it, mountains rise above it */
#define MIST_FROM 672.0f                                /* (a row's edge) */
#define HAZE_FROM 1000.0f
#define HAZE_FULL 2450.0f                               /* less than LAND_ALL: whatever begins to be drawn does so unseen */
#define LAND_ALL 2600.0f                                /* whatever stands out: nothing of it may spring up as we come nearer */
#define ROCK_FAR (indoors(my_zone) ? fmaxf(LAND_FAR, 540) : LAND_ALL)      /* cliffs hold the land together: thinned out any nearer, it looks hollow */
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
    if ((told -= dt) < 0) { told = 60; fprintf(stderr, "brightguard: %s, %.1f ms a frame, reach %.2f\n", follow ? "third-person" : bc.on ? "a fight" : "top-down", pace * 1000, reach); }
}
static float ahead_yaw(float dx, float dy) { return atan2f(dy, dx) + 1.5707963f; }       /* the yaw that looks this way */
/* What stands in a land, sorted into squares, so that a wide one costs no more to look through than a small one */
enum { NR_PROP, NR_HOUSE, NR_EDGE, NR_CROWN, NR_TOP, NR_KINDS, NR_SIDE = 256 };
static struct { int zone, w, h, n, *from, *item, *out; } nearby[NR_KINDS] = {{-1, 0, 0, 0, 0, 0, 0}, {-1, 0, 0, 0, 0, 0, 0}, {-1, 0, 0, 0, 0, 0, 0}, {-1, 0, 0, 0, 0, 0, 0}, {-1, 0, 0, 0, 0, 0, 0}};
static int near_spot(int kind, int zone, int i, int *x, int *y);     /* where the i-th one is; 0 when it doesn't count */
static int near_count(int kind, int zone);
/* all of a kind within r of x, y, and, for the camera that walks along, not behind it; the list is good until the next call for that kind */
static int near_list(int kind, float x, float y, float r, const int **out) {
    int zone = my_zone, x_, y_;
    if (nearby[kind].zone != zone) {
        const Zone *z = &ZN[zone];
        int all = near_count(kind, zone), w = z->w * TILE / NR_SIDE + 1, h = z->h * TILE / NR_SIDE + 1;
        free(nearby[kind].from); free(nearby[kind].item); free(nearby[kind].out);
        nearby[kind].zone = zone; nearby[kind].w = w; nearby[kind].h = h;
        int *f = nearby[kind].from = calloc((size_t)(w * h + 2), sizeof(int));
        nearby[kind].item = malloc(sizeof(int) * (size_t)(all + 1)); nearby[kind].out = malloc(sizeof(int) * (size_t)(all + 1));
        if (!f || !nearby[kind].item || !nearby[kind].out) { nearby[kind].zone = -1; return 0; }
#define CELL_(X, Y) (clampi((Y) / NR_SIDE, 0, h - 1) * w + clampi((X) / NR_SIDE, 0, w - 1))
        for (int i = 0; i < all; i++) if (near_spot(kind, zone, i, &x_, &y_)) f[CELL_(x_, y_) + 2]++;
        for (int i = 2; i < w * h + 2; i++) f[i] += f[i - 1];
        for (int i = 0; i < all; i++) if (near_spot(kind, zone, i, &x_, &y_)) nearby[kind].item[f[CELL_(x_, y_) + 1]++] = i;
#undef CELL_
    }
    int n = 0, w = nearby[kind].w, h = nearby[kind].h;
    for (int j = clampi((int)((y - r) / NR_SIDE), 0, h - 1); j <= clampi((int)((y + r) / NR_SIDE), 0, h - 1); j++) for (int i = clampi((int)((x - r) / NR_SIDE), 0, w - 1); i <= clampi((int)((x + r) / NR_SIDE), 0, w - 1); i++) {
        int a = nearby[kind].from[j * w + i], b = nearby[kind].from[j * w + i + 1];
        if (a == b) continue;
        if (bc.on && kind != NR_HOUSE) {
            float dx = (i + 0.5f) * NR_SIDE - bc.x, dy = (j + 0.5f) * NR_SIDE - bc.y, d = bc.dist - (-dx * bc.s + dy * bc.c) * bc.cp + 190;
            if (d < 0 || fabsf(dx * bc.c + dy * bc.s) > d * (VWw / 2.0f + fabsf(bc.sx)) / bc.f + 300) continue;
        }
        for (int k = a; k < b; k++) nearby[kind].out[n++] = nearby[kind].item[k];
    }
    *out = nearby[kind].out;
    return n;
}
#define NEARBY(kind, x, y, r, i) for (const int *l_##i = NULL, *o_##i = NULL; !o_##i; o_##i = (const int *)1) for (int n_##i = near_list(kind, x, y, r, &l_##i), k_##i = 0, i; k_##i < n_##i && (i = l_##i[k_##i], 1); k_##i++)
/* how far one can step back from here, in this direction, before a house, a cliff or the edge of the map is in the way */
static float step_back(float x, float y, float dx, float dy, float most) {
    const Zone *z = &ZN[my_zone];
    for (int a = 0; a < 2; a++) { float at_ = a ? y : x, d = a ? dy : dx, end = d > 0 ? (float)((a ? z->h : z->w) * TILE) : 0; if (fabsf(d) > 0.001f) most = fminf(most, fmaxf(0, (end - at_) / d)); }
    if (!indoors(my_zone)) NEARBY(NR_HOUSE, x, y, 700, i) {
        const Prop *p = &z->pr[i];
        const Home *o = home_of(p->kind);
        float t0 = 0, t1 = most, lo[2] = {p->x - o->W - 10.0f, p->y - o->D - 8.0f}, hi[2] = {p->x + o->W + 10.0f, p->y + 10.0f}, at_[2] = {x, y}, d[2] = {dx, dy};
        for (int a = 0; a < 2; a++) {
            if (fabsf(d[a]) < 0.001f) { if (at_[a] < lo[a] || at_[a] > hi[a]) t1 = -1; continue; }
            float s0 = (lo[a] - at_[a]) / d[a], s1 = (hi[a] - at_[a]) / d[a];
            t0 = fmaxf(t0, fminf(s0, s1)); t1 = fminf(t1, fmaxf(s0, s1));
        }
        if (t1 > t0 && t0 < most) most = t0;
    }
    if (my_zone == Z_ROOMS) return most;                /* the wall behind us isn't drawn: one looks into the room as into a doll's house */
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
#define ROOM_HIGH 118.0f                                /* the rooms in the houses, from floor to beams */
#define HALL_HIGH 180.0f                                /* the halls of the Tollhouse, up to the vault */
typedef struct { short x, y; u8 side, drop; } Edge;     /* a side of a rock tile that is open: 0 south, 1 north, 2 west, 3 east. drop: no rock, but the last tile before the land falls away */
static Edge *edges[NZONES];
static int nedges[NZONES];
typedef struct { short x, y; u8 kind, var; } Crown;     /* trees on top of the cliffs */
static Crown *crowns[NZONES];
static int ncrowns[NZONES];
static float cliff_h(int zone) { return halls(zone) ? HALL_HIGH : zone == Z_ROOMS ? ROOM_HIGH : CLIFF; }
static void find_edges(int zone) {
    const Zone *z = &ZN[zone];
    if (edges[zone]) return;
    static const signed char N[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    if (!indoors(zone)) rise_make(zone);
    for (int pass = 0; pass < 2; pass++) {              /* count, then write down */
        int ne = 0, nc = 0;
        for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
            int t = z->t[y * z->w + x], by = 0;
            if (t == T_DROP) continue;
            if (t != T_ROCK) {
                if (z->past == T_DROP) for (int k = 0; k < 4; k++) if (tile_at(z, x + N[k][0], y + N[k][1]) == T_DROP) { if (pass) edges[zone][ne] = (Edge){(short)x, (short)y, (u8)k, 1}; ne++; }
                continue;
            }
            for (int k = 0; k < 4; k++) { int a = x + N[k][0], b = y + N[k][1], out = a < 0 || b < 0 || a >= z->w || b >= z->h; if (!out && z->t[b * z->w + a] != T_ROCK) { if (pass) edges[zone][ne] = (Edge){(short)x, (short)y, (u8)k, 0}; ne++; by = 1; } }
            u32 h = whash((u32)x, (u32)y, 77);
            if (z->t == ZN[Z_FEN].t && y < 40 && abs(x - 426) < 9) continue;      /* nothing hangs over the door of the Tollhouse */
            if (indoors(zone)) continue;
            int bush = by ? h % 5 == 0 : 0, tree = !by && tree_spot(x, y, 78) && (int)tree_luck(x, y, 78) < 46 && rise_steep(x, y) < 0.62f && rise_at(x, y) < 330;      /* not on the steep, nor up in the snow */
            if (bush || tree) { if (pass) crowns[zone][nc] = (Crown){(short)(x * TILE + 3 + (h >> 4) % 10), (short)(y * TILE + 3 + (h >> 9) % 10), bush ? PR_BUSH : (h >> 14) % 5 < 3 || snowy(zone) ? PR_PINE : PR_TREE, (u8)(h >> 18 & 3)}; nc++; }
        }
        if (!pass) { edges[zone] = malloc(sizeof(Edge) * (size_t)(ne + 1)); crowns[zone] = malloc(sizeof(Crown) * (size_t)(nc + 1)); if (!edges[zone] || !crowns[zone]) { edges[zone] = NULL; return; } }
        else { nedges[zone] = ne; ncrowns[zone] = nc; }
    }
}
enum { WTW = 128, WTH = 100 };
static SDL_Texture *wall_tex[3 + NZONES];                        /* cliffs under the sky, and the walls of the tollhouse */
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
/* the wall of a cave: worn smooth in long folds, wet at the foot */
static u32 cave_px(int x, int y) {
    int n0 = NOISE(0, x * 2, y * 2), n1 = NOISE(1, x * 2, y * 2), col = (x + n1 / 11) % 32, lay = (y + n1 / 9 + n0 / 40) % 23;
    float f = 0.80f + 0.20f * sinf(col * 0.19635f) + (lay == 0 ? -0.22f : lay == 1 ? 0.14f : 0) + (n0 - 128) / 700.0f;
    if (y > 78) f *= 1 - (y - 78) * 0.012f;
    return mul(PX(118, 118, 118), f);
}
static SDL_Texture *wall_of(int zone) {
    int cave = halls(zone) ? 3 + zone : snowy(zone) ? 2 : 0;
    if (wall_tex[cave]) return wall_tex[cave];
    u32 *b = malloc(sizeof(u32) * WTW * WTH);
    SDL_Texture *t = b ? SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, WTW, WTH) : NULL;
    if (t) {
        for (int y = 0; y < WTH; y++) for (int x = 0; x < WTW; x++) b[y * WTW + x] = cave < 3 ? wall_px(cave, x, y) : hall_stone(zone, hall_look(zone)->natural ? cave_px(x, y) : wall_px(1, x, y));
        SDL_UpdateTexture(t, NULL, b, WTW * 4); SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    }
    free(b);
    return wall_tex[cave] = t;
}
/* The walls of the rooms: boards to the height of a table, plaster between timbers above, and windows with the day or the
 * night in them. The smithy is of stone below. H: how high it is painted, less of it for the view from above. */
static u32 room_wall_px(int style, int dark, int x, int y, int H) {
    int beam = H / 14 + 2, rail = H * 64 / 100, foot = H - H / 26 - 1, u = x % 32, bay = x / 32 & 3, wide = 11, wy0 = H * 20 / 100, wy1 = H * 54 / 100;
    float f = 0.96f + (whash((u32)x / 3, (u32)y / 2, 3) & 7) * 0.008f;
    u32 wood = style == 2 ? PX(132, 82, 56) : PX(122, 82, 58), c;
    if (y < beam) return mul(wood, y == beam - 1 ? 0.55f : y == 0 ? 0.8f : 0.92f);
    if (style == 3) {                                   /* the door: its frame, boards, two iron bands and a ring */
        int top = H * 34 / 100, band = abs(y - H * 48 / 100) < 3 || abs(y - H * 86 / 100) < 3;
        if (y < top - 4) return PX(236, 222, 194);
        if (x < 5 || x > 42 || y < top) return mul(wood, 1.14f);
        if (hypotf(x - 36.0f, y - H * 0.68f) < 2.6f) return PX(224, 184, 98);
        return band ? PX(84, 84, 98) : mul(PX(150, 98, 62), (x % 8 == 5 ? 0.66f : 0.92f + (whash((u32)(x + 3) / 8, 5, 2) & 15) * 0.012f));
    }
    int mx = abs(u - 18), open = !(bay & 1);
    if (open && mx <= wide + 2 && y >= wy0 - 2 && y <= wy1 + 3) {      /* a window */
        if (y > wy1 + 1) return mul(wood, 1.3f);
        if (mx > wide || y < wy0 || y > wy1) return mul(wood, 1.12f);
        if (mx == 0 || y == (wy0 + wy1) / 2) return mul(wood, 0.8f);
        float v = (float)(y - wy0) / (float)(wy1 - wy0);
        if (dark) return whash((u32)x, (u32)y, 23) % 47 == 0 && v < 0.6f ? PX(236, 236, 255) : mix(PX(30, 38, 84), PX(66, 72, 126), v);
        return u + y < 22 + wy0 && u + y > 14 + wy0 ? PX(255, 255, 250) : v > 0.72f ? mix(PX(150, 190, 120), PX(178, 206, 140), (whash((u32)x / 3, 2, 5) & 3) / 3.0f) : mix(PX(158, 206, 240), PX(226, 240, 246), v);
    }
    if (style == 1 && y >= rail) {                      /* the smithy: stone where the sparks fly */
        int h = H > 80 ? 12 : 8, row = y / h, a = (x + (row & 1) * 8) % 16, v = y % h;
        c = mul(PX(158, 150, 156), 0.86f + (whash((u32)(((x + (row & 1) * 8) % WTW) / 16), (u32)row, 15) & 31) * 0.007f);
        if (a == 0 || v == 0) c = mul(c, 0.7f); else if (v == 1) c = mul(c, 1.08f);
        return y >= foot ? mul(c, 0.7f) : c;
    }
    if (y >= foot) return mul(wood, 0.72f);
    if (y >= rail) { if (y < rail + 3) return mul(wood, y == rail ? 1.4f : y == rail + 2 ? 0.7f : 1.15f); return mul(wood, (x % 8 == 0 ? 0.74f : x % 8 == 1 ? 1.12f : 1) * (0.94f + (whash((u32)x / 8, 3, 9) & 15) * 0.008f)); }
    if (u < 5) return mul(wood, u == 0 ? 1.2f : u == 4 ? 0.7f : 0.96f);
    c = mul(style == 2 ? PX(238, 212, 164) : PX(236, 222, 194), f * (y < beam + 4 ? 0.78f + (y - beam) * 0.05f : 1));
    if (bay == 3 && mx < 8 && y > wy0 + 1 && y < wy1 - 1) { int e = mx == 7 || y == wy0 + 2 || y == wy1 - 2; float v = (float)(y - wy0) / (float)(wy1 - wy0); return e ? PX(206, 160, 84) : v > 0.62f + 0.1f * sinf(x * 0.5f) ? PX(98, 138, 88) : v > 0.46f + 0.12f * sinf(x * 0.33f + 1) ? PX(140, 158, 178) : PX(236, 206, 160); }      /* a small painting of hills */
    if (bay == 1 && y < wy0 + (mx < 4 ? 10 : 3) && y > beam + 1 && mx < 6 && (x & 1 || y < wy0 + 1)) return mx & 1 ? PX(110, 142, 80) : PX(150, 160, 96);      /* herbs, hung up to dry */
    return c;
}
static SDL_Texture *room_wall(int k, int flat, int door) {
    static SDL_Texture *t[4][2][2];
    int style = door ? 3 : ROOMS[k].kind == PR_SHOP ? 1 : ROOMS[k].kind == PR_INN ? 2 : 0, dark = daytime < 0.25f || daytime > 0.8f, H = flat ? WALL_UP : (int)ROOM_HIGH;
    SDL_Texture **o = &t[style][dark][flat];
    if (*o) return *o;
    u32 *b = malloc(sizeof(u32) * WTW * (size_t)H);
    if (b && (*o = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, WTW, H))) {
        for (int y = 0; y < H; y++) for (int x = 0; x < WTW; x++) b[y * WTW + x] = room_wall_px(style, dark, x, y, H);
        SDL_UpdateTexture(*o, NULL, b, WTW * 4); SDL_SetTextureScaleMode(*o, SDL_ScaleModeNearest); SDL_SetTextureBlendMode(*o, SDL_BLENDMODE_BLEND);
    }
    free(b);
    return *o;
}
static int my_room(void) { return my_zone == Z_ROOMS ? room_at((int)my_x / TILE, (int)my_y / TILE) : -1; }
/* seen from above only the faces to the south show */
static void draw_faces(int zone, u32 lc) {
    int room = my_room(), H = room >= 0 ? WALL_UP : halls(zone) ? 24 : 22;
    if (is_round(room)) return;                         /* towers.h */
    SDL_Texture *t = room >= 0 ? room_wall(room, 1, 0) : wall_of(zone);
    if (!t) return;
    SDL_SetTextureColorMod(t, (u8)cr(lc), (u8)cg(lc), (u8)cb(lc)); SDL_SetTextureAlphaMod(t, 255);
    NEARBY(NR_EDGE, my_x, my_y, VWw + VWh, i) if (edges[zone][i].side == 0 && edges[zone][i].y + 1 < ZN[zone].h) {
        const Edge *e = &edges[zone][i];
        if (e->drop) {                                  /* the mountain goes on down, into the mist */
            for (int k = 0; k < 4; k++) { SDL_Rect d = {e->x * TILE - cam_x, (e->y + 1) * TILE - cam_y + k * 12 - 4, TILE, 12}, q = {e->x % 8 * TILE, 8 + k * 12, TILE, 12}; if (d.x > -TILE && d.x < VWw && d.y > -12 && d.y < VWh) { SDL_SetTextureAlphaMod(t, (u8)(230 - k * 62)); SDL_RenderCopy(eg.ren, t, &q, &d); } }
            SDL_SetTextureAlphaMod(t, 255); continue;
        }
        SDL_Rect d = {e->x * TILE - cam_x, (e->y + 1) * TILE - H - cam_y, TILE, H}, s = {(room >= 0 ? e->x - ROOMS[room].x + 8 : e->x) % 8 * TILE, 0, TILE, H};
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
/* The haze of the air is laid over each thing by itself, by how far off each of its corners is. (It used to lie between the
 * things, in sheets as wide as the screen: the graphics chip of the handheld drew those on a part of the screen only.) So a thing
 * only ever gets clearer as one comes closer. It is drawn with a white picture, like everything else, never without one. */
static int fog_on;
static u32 fog_col;
static float fogged(float y, float d);                  /* how much of it hides what is d away and seen at this height of the screen (main.c) */
static SDL_Vertex fvb[6 * 256];
static int nfvb;
static SDL_Texture *white_tex(void) {
    static SDL_Texture *t;
    static u32 b[16];
    if (!t && (t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 4, 4))) { memset(b, 255, sizeof b); SDL_UpdateTexture(t, NULL, b, 16); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); }
    return t;
}
static SDL_Color fog_at(float y, float d, float a) { return (SDL_Color){(u8)cr(fog_col), (u8)cg(fog_col), (u8)cb(fog_col), (u8)(clampf(fogged(y, d) * a, 0, 1) * 255 + 0.5f)}; }
/* pieces of a slope overlap by a hair, so that no light comes through between them. The thicker the haze the thinner the hair:
 * there it would show, and the gaps don't. */
static float hair(float y, float d) { return fog_on ? clampf(1 - 3 * fogged(y, d), 0, 1) : 1; }
static void tsend(void) {
    static int told;
    if (ngvb && SDL_RenderGeometry(eg.ren, gvt, gvb, ngvb, NULL, 0) && !told++) fprintf(stderr, "brightguard: %s\n", SDL_GetError());
    if (ngvb) land_sends++;
    ngvb = 0;
}
static void gsend(void) {                               /* what was gathered, and then the haze over it */
    tsend();
    if (nfvb) { SDL_RenderGeometry(eg.ren, white_tex(), fvb, nfvb, NULL, 0); land_sends++; }
    nfvb = 0;
}
static void fog_quad(const SDL_Vertex *a, const SDL_Vertex *b, const SDL_Vertex *c, const SDL_Vertex *d, const float *dp, float k) {
    const SDL_Vertex *q[4] = {a, b, c, d};
    static const u8 N[6] = {0, 1, 2, 0, 2, 3};
    SDL_Color col[4];
    int any = 0;
    for (int i = 0; i < 4; i++) { col[i] = fog_at(q[i]->position.y, dp[i], k); any |= col[i].a; }
    if (!any) return;
    if (nfvb + 6 > LEN(fvb)) gsend();
    for (int i = 0; i < 6; i++) fvb[nfvb++] = (SDL_Vertex){q[N[i]]->position, col[N[i]], {0.5f, 0.5f}};
}
static SDL_Color lit(u32 c, float f, float a) { return (SDL_Color){(u8)clampf(cr(c) * f, 0, 255), (u8)clampf(cg(c) * f, 0, 255), (u8)clampf(cb(c) * f, 0, 255), (u8)(255 * a)}; }
/* a, b, c, d around the face; cut into nx by ny so that the picture keeps its perspective: inside one piece it is laid flat,
 * and pieces that are too large slide about when the camera turns */
enum { NXMAX = 20, NYMAX = 12 };
static void face3(SDL_Texture *t, P3 a, P3 b, P3 c, P3 d, int nx, int ny, SDL_Color q) {
    static SDL_Vertex v[NXMAX + 1][NYMAX + 1];
    static u8 ok[NXMAX + 1][NYMAX + 1];
    static float dp[NXMAX + 1][NYMAX + 1];
    nx = clampi(nx, 1, NXMAX); ny = clampi(ny, 1, NYMAX);
    if (gvt != t) { tsend(); smooth(t); }
    gvt = t;
    for (int i = 0; i <= nx; i++) for (int j = 0; j <= ny; j++) {
        float p = (float)i / nx, s = (float)j / ny, w0 = (1 - p) * (1 - s), w1 = p * (1 - s), w2 = p * s, w3 = (1 - p) * s;
        SDL_Vertex *o = &v[i][j];
        ok[i][j] = cam_see(a.x * w0 + b.x * w1 + c.x * w2 + d.x * w3, a.y * w0 + b.y * w1 + c.y * w2 + d.y * w3, a.h * w0 + b.h * w1 + c.h * w2 + d.h * w3, &o->position.x, &o->position.y, &dp[i][j]) > 0;
        o->tex_coord = (SDL_FPoint){a.u * w0 + b.u * w1 + c.u * w2 + d.u * w3, a.v * w0 + b.v * w1 + c.v * w2 + d.v * w3}; o->color = q;
    }
    for (int i = 0; i < nx; i++) for (int j = 0; j < ny; j++) {
        if (!(ok[i][j] && ok[i + 1][j] && ok[i + 1][j + 1] && ok[i][j + 1])) continue;                 /* this piece reaches behind us */
        if (ngvb + 6 > LEN(gvb)) tsend();
        SDL_Vertex *o = &gvb[ngvb]; o[0] = v[i][j]; o[1] = v[i + 1][j]; o[2] = v[i + 1][j + 1]; o[3] = v[i][j]; o[4] = v[i + 1][j + 1]; o[5] = v[i][j + 1]; ngvb += 6; land_quads++;
        if (fog_on) fog_quad(&v[i][j], &v[i + 1][j], &v[i + 1][j + 1], &v[i][j + 1], (float[]){dp[i][j], dp[i + 1][j], dp[i + 1][j + 1], dp[i][j + 1]}, q.a / 255.0f);
    }
}
static float eye_x, eye_y;
static void eye_set(void) { eye_x = bc.x - bc.dist * bc.cp * bc.s; eye_y = bc.y + bc.dist * bc.cp * bc.c; }
/* how far off things pale: into the dark below the ground, into nothing under the sky */
static float air(float d, int cave) { return cave ? clampf(1.24f - d / 560, 0.30f, 1.1f) : 1; }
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
    if (my_zone == Z_ROOMS) { int r = room_at(e->x, e->y); if (r >= 0 && e->y >= ROOMS[r].y + ROOMS[r].h && eye_y > (ROOMS[r].y + ROOMS[r].h) * TILE - 24) return 0; }      /* the doorway we stand in to look */
    k = cam_see(mx, my, 0, &sx, &sy, depth);
    return k > 0 && *depth < ROCK_FAR && sx > -14 * k && sx < VWw + 14 * k;
}
static void draw_edge(int zone, const Edge *e, float depth, u32 lc, float section) {    /* section: a cut through the rock, and how much of it shows; else 0 */
    static const float SH[4] = {1.0f, 0.66f, 0.80f, 0.92f};
    int room = zone == Z_ROOMS ? room_at(e->x, e->y) : -1, ux = room >= 0 ? e->x - ROOMS[room].x + 8 : e->x, uy = room >= 0 ? e->y - ROOMS[room].y + 8 : e->y, door = room >= 0 && e->side == 1 && e->y >= ROOMS[room].y + ROOMS[room].h + 2;
    if (door) ux = e->x - ROOMS[room].x - ROOMS[room].w / 2 + 1;
    SDL_Texture *t = room >= 0 ? room_wall(room, 0, door) : wall_of(zone);
    float x = e->x * TILE, y = e->y * TILE, h = cliff_h(zone), a = 1, sx, sy, u = (e->side < 2 ? ux % 8 : uy % 8) / 8.0f, v1 = room >= 0 ? 1 : h / WTH;
    float ax = e->side == 3 ? x + 16 : x, ay = e->side == 0 ? y + 16 : y, bx = e->side == 2 ? x : x + 16, by = e->side == 1 ? y : y + 16;
    cam_see(x + 8, y + 8, 0, &sx, &sy, NULL);
    if (e->drop) {                                      /* down and down, and gone in the mist */
        a = clampf((LAND_ALL - depth) / 300, 0, 1);
        for (int i = 3; i >= 0; i--) { float t0 = -i * 62.0f, t1 = t0 - 62, w0 = i & 1 ? 0.38f : 0.14f; u32 c = mix(lc, PX(cr(lc) * 214 / 255, cg(lc) * 228 / 255, cb(lc) * 250 / 255), i / 3.0f); face3(t, (P3){ax, ay, t0, u, w0}, (P3){bx, by, t0, u + 0.125f, w0}, (P3){bx, by, t1, u + 0.125f, w0 + 0.5f}, (P3){ax, ay, t1, u, w0 + 0.5f}, depth < 300 ? 3 : 1, depth < 300 ? 4 : 1, lit(c, SH[e->side], a * (1 - i * 0.24f))); }
        return;
    }
    a = 1 - 0.94f * covers(sx, 12 * bc.f / depth, depth);                          /* it stands between us and the hero */
    if (!indoors(zone)) a *= clampf((ROCK_FAR - depth) / 200, 0, 1) * (section > 0 ? section : uncut(depth)) * clampf(2 - 2 * vista_melt, 0, 1);
    if (a < 0.02f) return;
    float near_k = depth < 200 ? bc.f / fmaxf(depth - 10, 20) / 14 : 0;       /* close to, in small pieces, or the stones bend */
    float hh = h + (indoors(zone) ? 0 : (whash((u32)(e->x / 3), (u32)(e->y / 3), 5) & 7) * 0.7f);
    SDL_Color col = lit(lc, SH[e->side] * air(depth, halls(zone)), a);
    if (halls(zone)) {                                  /* twice the height of the picture: its upper course of stones once, under the vault */
        float m = h / 2, v0 = 1 - m / WTH;
        face3(t, (P3){ax, ay, h, u, 0}, (P3){bx, by, h, u + 0.125f, 0}, (P3){bx, by, m, u + 0.125f, m / WTH}, (P3){ax, ay, m, u, m / WTH}, (int)(20 * near_k), (int)(m * near_k / 3), col);
        face3(t, (P3){ax, ay, m, u, v0}, (P3){bx, by, m, u + 0.125f, v0}, (P3){bx, by, 0, u + 0.125f, 1}, (P3){ax, ay, 0, u, 1}, (int)(20 * near_k), (int)(m * near_k / 3), col);
        return;
    }
    face3(t, (P3){ax, ay, hh, u, 0}, (P3){bx, by, hh, u + 0.125f, 0}, (P3){bx, by, 0, u + 0.125f, v1}, (P3){ax, ay, 0, u, v1}, (int)(20 * near_k), (int)(h * near_k / 3), col);
}

/* The way out of the Tollhouse, from within: the gate that stands outside (solid.h), its bars drawn up, and the forecourt in the
   light of the day or the night. Whoever stands in the halls can see from afar where it goes out. */
enum { DOORW = 160 };
static u32 way_px(int dark, int x, int y) {             /* y counts down from the vault */
    int H = (int)HALL_HIGH, up = H - 1 - y, mx = abs(x * 2 - DOORW + 1) / 2, row = up / 10, u = (x + (row & 1) * 8) % 16;
    if (mx < 57 && up < 148) {                          /* what lies outside */
        if (up > 112 && (mx % 15 < 3 || (up > 140 && up < 144) || (up < 118 && mx % 15 < 2))) return PX(70, 68, 88);
        float n = (NOISE(0, x * 3, up * 3) - 128) / 128.0f, tree = 74 + 10 * sinf(x * 0.21f) + 7 * sinf(x * 0.47f + 2) + n * 7;
        u32 c;
        if (up < 34) c = mx < 16 + (34 - up) * 0.9f + n * 3 ? mix(PX(206, 170, 118), PX(184, 146, 98), clampf(0.5f + n, 0, 1)) : mix(PX(126, 178, 84), PX(96, 150, 72), clampf(0.5f + n, 0, 1));
        else if (up < tree) c = mix(PX(56, 112, 74), PX(108, 164, 86), clampf((up - 34) / 50.0f + n * 0.5f, 0, 1));
        else c = mix(PX(236, 244, 240), PX(120, 178, 232), clampf((up - 70) / 78.0f, 0, 1));
        if (up >= 34 && up < 78 && (abs(mx - 42) < 5 || (abs(mx - 42) < 7 && (up < 39 || up > 73)))) c = mul(PX(150, 152, 174), x < DOORW / 2 ? 1.05f : 0.9f);      /* the pillars of the forecourt */
        return dark ? PX(cr(c) * 74 / 255, cg(c) * 88 / 255, cb(c) * 150 / 255) : c;
    }
    if ((mx < 78 && up < 148) || up < 174) {            /* the posts and the beam, of the pale stone they have outside */
        u32 k = mul(PX(172, 166, 192), 0.88f + (whash((u32)(x + (row & 1) * 8) / 16, (u32)row, 41) & 31) * 0.006f);
        if (up >= 148 && mx < 10 && up > 153 && up < 169) return PX(240, 190, 84);
        if (up % 10 == 0 || u == 0 || (up >= 148 && up < 150)) k = mul(k, 0.62f);
        return mx < 60 ? mul(k, 1.12f) : k;
    }
    return wall_px(1, x, y);
}
static void draw_way(u32 lc) {
    static SDL_Texture *t[2];
    if (!halls(my_zone) || eye_y > ZN[my_zone].h * TILE - 4) return;
    const Zone *z = &ZN[my_zone];
    for (int i = 0; i < z->nex; i++) if (z->ex[i].y + z->ex[i].h >= z->h) {
        int dark = daytime < 0.25f || daytime > 0.8f, H = (int)HALL_HIGH;
        float x = z->ex[i].x * TILE, y = z->h * TILE, d = hypotf(x + DOORW / 2 - my_x, y - my_y);
        if (d > 900) continue;
        if (!t[dark]) {
            u32 *b = malloc(sizeof(u32) * DOORW * (size_t)H);
            if (b && (t[dark] = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, DOORW, H))) {
                for (int v = 0; v < H; v++) for (int u = 0; u < DOORW; u++) b[v * DOORW + u] = way_px(dark, u, v);
                SDL_UpdateTexture(t[dark], NULL, b, DOORW * 4);
            }
            free(b);
        }
        if (t[dark]) face3(t[dark], (P3){x, y, HALL_HIGH, 0, 0}, (P3){x + DOORW, y, HALL_HIGH, 1, 0}, (P3){x + DOORW, y, 0, 1, 1}, (P3){x, y, 0, 0, 1}, 16, 12, lit(mix(lc, PX(255, 255, 255), 0.85f), 1, 1));      /* it shines: it is not lit from in here */
    }
    gsend();
}
/* The vault of the halls: dark stone between ribs, or bare rock */
static void draw_vault(u32 lc) {
    static SDL_Texture *vaults[NZONES], *t;
    enum { VC = 4 };
    const Zone *z = &ZN[my_zone];
    if (!halls(my_zone) || bc.dist * bc.sp > HALL_HIGH - 4) return;
    if (!(t = vaults[my_zone])) {
        static u32 b[64 * 64];
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            int rib = x < 9 || y < 9, row = y / 11, u = (x + (row & 1) * 9) % 18, edge = x == 0 || y == 0 || x == 8 || y == 8;
            b[y * 64 + x] = rib ? mul(PX(112, 102, 138), edge ? 0.66f : 1) : mul(PX(70, 62, 92), (u == 0 || y % 11 == 0 ? 0.62f : 0.9f + (whash((u32)(x + (row & 1) * 9) / 18, (u32)row, 6) & 15) * 0.014f) * (x < 13 || y < 13 ? 0.74f : 1));
            if (hall_look(my_zone)->natural) b[y * 64 + x] = mul(PX(84, 84, 84), 0.66f + NOISE(1, x * 4, y * 4) / 420.0f + (NOISE(0, x * 4, y * 4) > 186 ? 0.12f : 0));
            b[y * 64 + x] = hall_stone(my_zone, b[y * 64 + x]);
        }
        if (!(t = vaults[my_zone] = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 64, 64))) return;
        SDL_UpdateTexture(t, NULL, b, 64 * 4);
    }
    int cx = (int)(bc.x / TILE) / VC, cy = (int)(bc.y / TILE) / VC, rr = (int)(ROCK_FAR / (VC * TILE)) + 1;
    for (int gy = cy - rr; gy <= cy + rr; gy++) for (int gx = cx - rr; gx <= cx + rr; gx++) {
        float x = gx * VC * TILE, y = gy * VC * TILE, e = VC * TILE, sx, sy, dp;
        int open = 0;
        if (gx < 0 || gy < 0 || gx * VC >= z->w || gy * VC >= z->h) continue;
        float k = cam_see(x + e / 2, y + e / 2, HALL_HIGH, &sx, &sy, &dp);
        if (k <= 0 || dp < 40 || dp > ROCK_FAR + e || sx < -e * k || sx > VWw + e * k || sy < -e * k) continue;
        for (int j = 0; j < VC && !open; j++) for (int i = 0; i < VC && !open; i++) open = tile_at(z, gx * VC + i, gy * VC + j) != T_ROCK;
        if (!open) continue;
        int n = dp < 160 ? 5 : dp < 300 ? 3 : 1;
        face3(t, (P3){x, y, HALL_HIGH, 0, 0}, (P3){x + e, y, HALL_HIGH, 1, 0}, (P3){x + e, y + e, HALL_HIGH, 1, 1}, (P3){x, y + e, HALL_HIGH, 0, 1}, n, n, lit(lc, 0.85f * air(dp, 1), 1));
    }
    gsend();
}
/* The ceiling of the room we are in, boards on beams, for the eye below it */
static void draw_ceiling(u32 lc) {
    static SDL_Texture *t;
    int k = my_room();
    if (k < 0 || is_round(k) || bc.dist * bc.sp > ROOM_HIGH - 4) return;
    if (!t) {
        static u32 b[64 * 64];
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) b[y * 64 + x] = x < 12 ? mul(PX(112, 72, 50), x == 0 ? 1.25f : x > 9 ? 0.6f : 0.95f) : mul(PX(146, 104, 72), (y % 11 == 0 ? 0.62f : 0.88f + (whash((u32)y / 11, 4, 6) & 15) * 0.012f) * (x < 18 ? 0.72f : 1));
        if (!(t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 64, 64))) return;
        SDL_UpdateTexture(t, NULL, b, 64 * 4);
    }
    const Room *r = &ROOMS[k];
    for (int y = r->y; y < r->y + r->h; y += 4) for (int x = r->x; x < r->x + r->w; x += 4) {
        int w = clampi(r->x + r->w - x, 0, 4), h = clampi(r->y + r->h - y, 0, 4);
        float X = x * TILE, Y = y * TILE, X1 = X + w * TILE, Y1 = Y + h * TILE, u = w / 4.0f, v = h / 4.0f;
        face3(t, (P3){X, Y, ROOM_HIGH, 0, 0}, (P3){X1, Y, ROOM_HIGH, u, 0}, (P3){X1, Y1, ROOM_HIGH, u, v}, (P3){X, Y1, ROOM_HIGH, 0, v}, w * 2, h * 2, lit(lc, 0.72f, 1));
    }
    float X = (r->x + r->w / 2 - 1) * TILE, Y = (r->y + r->h) * TILE;
    if (r->down < 0 && eye_y < Y - 24) face3(t, (P3){X, Y, ROOM_HIGH, 0, 0}, (P3){X + 48, Y, ROOM_HIGH, 0.75f, 0}, (P3){X + 48, Y + 32, ROOM_HIGH, 0.75f, 0.5f}, (P3){X, Y + 32, ROOM_HIGH, 0, 0.5f}, 4, 4, lit(lc, 0.6f, 1));
    gsend();
}

/* The cliffs that fall away are under the ground, so they are drawn before it: it covers what it hides. */
static int deeper(const void *a, const void *b) { float d = ((const float *)b)[0] - ((const float *)a)[0]; return d < 0 ? -1 : d > 0; }
static void draw_drops(u32 lc) {
    static float q[4096][2];                            /* how far, which */
    int n = 0;
    float dp;
    eye_set();
    NEARBY(NR_EDGE, my_x, my_y, ROCK_FAR, i) if (n < LEN(q) && edges[my_zone][i].drop && edge_seen(&edges[my_zone][i], &dp)) { q[n][0] = dp; q[n++][1] = (float)i; }
    qsort(q, (size_t)n, sizeof *q, deeper);
    for (int k = 0; k < n; k++) draw_edge(my_zone, &edges[my_zone][(int)q[k][1]], q[k][0], lc, 0);
    gsend();
}

/* the ground goes on for a while past the edge of the map: a piece of its own grass, laid again and again */
static void draw_apron(u32 lc) {
    static SDL_Texture *g;
    static int was = -1;
    const Zone *z = &ZN[my_zone];
    enum { AP = 3 * TILE };
    int W = z->w * TILE, H = z->h * TILE, cx = (int)floorf(bc.x / AP), cy = (int)floorf(bc.y / AP);
    if (indoors(my_zone) || snowy(my_zone) || (bc.x > 520 && bc.y > 520 && bc.x < W - 520 && bc.y < H - 520)) return;
    if (was != my_zone) {
        int bx = 2, by = 2, ok = 0;
        was = my_zone;
        for (int y = 2; y < z->h - 5 && !ok; y++) for (int x = 2; x < z->w - 5 && !ok; x++) {
            ok = 1;
            for (int j = -1; j < 4 && ok; j++) for (int i = -1; i < 4 && ok; i++) ok = tile_at(z, x + i, y + j) == T_GRASS && !blocked(z, x + i, y + j);
            if (ok) { bx = x; by = y; }
        }
        if (g) SDL_DestroyTexture(g);
        g = ground_cut(my_zone, bx * TILE, by * TILE, AP, AP);
    }
    if (!g) return;
    for (int gy = cy - 11; gy <= cy + 11; gy++) for (int gx = cx - 11; gx <= cx + 11; gx++) {
        float x0 = gx * AP, y0 = gy * AP, x1 = x0 + AP, y1 = y0 + AP, sx, sy, dp;
        if (x0 >= 0 && y0 >= 0 && x1 <= W && y1 <= H) continue;
        if (x0 >= 0 && x0 < W && y0 >= 0 && y0 < H) { if (x1 > W) x0 = W; else if (y1 > H) y0 = H; }      /* the map ends within this piece */
        if (my_zone == Z_SHORE && y0 > 150 * TILE) continue;
        if (cam_see((x0 + x1) / 2, (y0 + y1) / 2, 0, &sx, &sy, &dp) <= -1 || dp > 530 || dp < -AP) continue;
        float a = clampf((530 - dp) / 160, 0, 1), u0 = 0.01f, u1 = 0.99f, v0 = 0.01f, v1 = 0.99f;
        if (gx & 1) { float q = u0; u0 = u1; u1 = q; }      /* every other piece the other way round, so that they join */
        if (gy & 1) { float q = v0; v0 = v1; v1 = q; }
        face3(g, (P3){x0, y0, 0, u0, v0}, (P3){x1, y0, 0, u1, v0}, (P3){x1, y1, 0, u1, v1}, (P3){x0, y1, 0, u0, v1}, dp < 160 ? 6 : 2, dp < 160 ? 6 : 2, lit(lc, 1, a));
    }
    gsend();
}
/* ---------- mountains ---------- */
/* A square of the slopes, n tiles wide. Its picture is the map's own, so they look the same from above. */
static float rise_low;                                  /* how much they are pressed down: from the air one looks over them */
static float vista_up;                                  /* how far the hills between two lands have made way: 0 on the ground, 1 in the air */
static float vista_meet(int x, int y, float h);
static float rise_show(int x, int y) { float h = vista_meet(x, y, rise_at(x, y)); return h > CLIFF ? CLIFF + (h - CLIFF) * (1 - rise_low) : h; }
static SDL_Color rise_lit(int x, int y, u32 lc, float a) {
    float gx = (rise_at(x + 2, y) - rise_at(x - 2, y)) / (4 * TILE), gy = (rise_at(x, y + 2) - rise_at(x, y - 2)) / (4 * TILE), l = sqrtf(gx * gx + gy * gy + 1);
    return lit(lc, clampf(0.62f + 0.56f * (-gx * -0.42f - gy * 0.40f + 0.82f) / l, 0.60f, 1.12f), a);
}
/* only rock there? A slope past the map must not be painted with the road or the meadow that ends beside it */
static int all_rock(const Zone *z, int x, int y, int n) {
    if (x < 0 || y < 0 || x + n > z->w || y + n > z->h) return 0;
    for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) if (z->t[(y + j) * z->w + x + i] != T_ROCK) return 0;
    return 1;
}
static void draw_rise(int x, int y, int n, float depth, u32 lc) {
    static const u8 N[6] = {0, 1, 2, 0, 2, 3};
    const Zone *z = &ZN[my_zone];
    if (my_zone == Z_ROOMS && room_at(x + n / 2, y + n / 2) != my_room()) return;
    float X0 = x * TILE, Y0 = y * TILE, S = n * TILE, h[4] = {rise_show(x, y), rise_show(x + n, y), rise_show(x + n, y + n), rise_show(x, y + n)}, u0, v0, u1, v1, dp[4];
    float mh = (h[0] + h[1] + h[2] + h[3]) / 4, sx, sy;
    float a = clampf((LAND_ALL - depth) / 300, 0, 1) * uncut(depth) * clampf(2 - 2 * vista_melt, 0, 1);
    if (depth < hero_d) { cam_see(X0 + S / 2, Y0 + S / 2, mh, &sx, &sy, NULL); a *= 1 - 0.94f * covers(sx, S * 0.7f * bc.f / fmaxf(depth, 24), depth); }
    if (a < 0.02f) return;
    int tx = x, ty = y;                                 /* past the map: the last rows, over and over */
    if (tx < 0) tx = (tx % 8 + 8) % 8; else if (tx + n > z->w) tx = (z->w / 8 - 1) * 8 + tx % 8;
    if (ty < 0) ty = (ty % 8 + 8) % 8; else if (ty + n > z->h) ty = (z->h / 8 - 1) * 8 + ty % 8;
    if ((tx != x || ty != y) && z->past != T_DROP && !all_rock(z, tx, ty, n)) for (int k = 1; k < 16; k++) {
        int s = (k & 1 ? 1 : -1) * ((k + 1) / 2) * 8, ax = ty != y ? tx + s : tx, ay = tx != x ? ty + s : ty;
        if (all_rock(z, ax, ay, n)) { tx = ax; ty = ay; break; }
    }
    SDL_Texture *t = ground_part(my_zone == Z_ROOMS ? 0 : depth * 0.5f, tx * TILE, ty * TILE, (tx + n) * TILE, (ty + n) * TILE, &u0, &v0, &u1, &v1);
    if (!t) return;
    SDL_Vertex p[4];
    for (int i = 0; i < 4; i++) {
        int r = i == 1 || i == 2, b = i > 1;
        if (cam_see(X0 + r * S, Y0 + b * S, h[i], &p[i].position.x, &p[i].position.y, &dp[i]) <= 0) return;
        p[i].tex_coord = (SDL_FPoint){r ? u1 : u0, b ? v1 : v0}; p[i].color = rise_lit(x + r * n, y + b * n, lc, a);
    }
    if (fmaxf(fmaxf(p[0].position.x, p[1].position.x), fmaxf(p[2].position.x, p[3].position.x)) < 0 || fminf(fminf(p[0].position.x, p[1].position.x), fminf(p[2].position.x, p[3].position.x)) > VWw) return;
#define ROUND_(a, b, c) ((p[b].position.x - p[a].position.x) * (p[c].position.y - p[a].position.y) - (p[b].position.y - p[a].position.y) * (p[c].position.x - p[a].position.x))
    if (ROUND_(0, 1, 2) < 0 && ROUND_(0, 2, 3) < 0) return;      /* it slopes away from us */
#undef ROUND_
    float mx = (p[0].position.x + p[1].position.x + p[2].position.x + p[3].position.x) / 4, my = (p[0].position.y + p[1].position.y + p[2].position.y + p[3].position.y) / 4;
    for (int i = 0; i < 4; i++) { float ox = p[i].position.x - mx, oy = p[i].position.y - my, o = hair(p[i].position.y, dp[i]) * 0.8f / (hypotf(ox, oy) + 0.1f); p[i].position.x += ox * o; p[i].position.y += oy * o; }      /* a hair larger, so that no light comes through between two */
    if (gvt != t) { tsend(); smooth(t); gvt = t; }
    if (ngvb + 6 > LEN(gvb)) tsend();
    for (int i = 0; i < 6; i++) gvb[ngvb++] = p[N[i]];
    land_quads++;
    if (fog_on) fog_quad(&p[0], &p[1], &p[2], &p[3], dp, a);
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
        while (n < 2 && x + n < z->w && (!n || (x + n) % 8) && z->t[y * z->w + x + n] == T_ROCK) n++;
        if (n) { tops[zone][ntops[zone]++] = (Top){(short)x, (short)y, (short)n}; x += n - 1; }
    }
}
static void draw_top(int zone, const Top *o, float depth, u32 lc) {
    float u0, v0, u1, v1;
    SDL_Texture *t = ground_part(depth, o->x * TILE, o->y * TILE, (o->x + o->n) * TILE, (o->y + 1) * TILE, &u0, &v0, &u1, &v1);
    float x = o->x * TILE, y = o->y * TILE, X = x + o->n * TILE, h = cliff_h(zone), a = clampf((ROCK_FAR - depth) / 200, 0, 1) * uncut(depth), sx, sy;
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
static void draw_ways(const Zone *z, u32 lc) {
    enum { STEP = 4 * TILE, STEPS = WAY_ON / 4, WAYS = 4 };
    static SDL_Texture *tx[WAYS];
    static int was = -1;
    float x, y, dx, dy;
    if (was != my_zone) { was = my_zone; for (int i = 0; i < WAYS; i++) { if (tx[i]) SDL_DestroyTexture(tx[i]); tx[i] = NULL; } }
    for (int i = 0; i < z->nex && i < WAYS; i++) if (way_out(z, &z->ex[i], &x, &y, &dx, &dy) && hypotf(x - my_x, y - my_y) < 1400) {
        float half = (dx != 0 ? z->ex[i].h : z->ex[i].w) * TILE * 0.5f + 8;
        int L = (int)(half * 2), px = dx != 0 ? dx < 0 ? 0 : (int)x - STEP : (int)(x - half), py = dx != 0 ? (int)(y - half) : dy < 0 ? 0 : (int)y - STEP;
        if (!tx[i]) tx[i] = ground_cut(my_zone, px, py, dx != 0 ? STEP : L, dx != 0 ? L : STEP);
        for (int k = 0; k < (snowy(my_zone) ? 3 : STEPS); k++) {
            P3 p[4];
            for (int j = 0; j < 4; j++) {
                int far_ = j == 0 || j == 1, rt = j == 1 || j == 2;
                float out = (float)((k + far_) * STEP), side = (rt ? half : -half) + way_bend(out / TILE) * TILE, in = (k + far_) & 1 ? 0.98f : 0.02f;      /* how far in from the border */
                float e = dx < 0 || dy < 0 ? in : 1 - in, f = rt ? 1 : 0;
                p[j] = (P3){x + dx * out + fabsf(dy) * side, y + dy * out + fabsf(dx) * side, 0, dx != 0 ? e : f, dx != 0 ? f : e};
            }
            face3(tx[i], p[0], p[1], p[2], p[3], 4, 4, lit(lc, 1, snowy(my_zone) ? 1 - k * 0.33f : 1));
        }
    }
    gsend();
}

/* ---------- houses: a box under a roof, papered with homes.h ---------- */
typedef struct { float x0, y0, x1, y1; } Plot;
static Plot plot_of(const Prop *p) { const Home *o = home_of(p->kind); return (Plot){p->x - o->W, p->y + 2 - o->D, p->x + o->W, p->y + 2}; }
/* what stands on our side of a wall that we see comes after the house, everything else before it */
static int before_house(const Plot *q, float x, float y) { return !((eye_y > q->y1 && y >= q->y1) || (eye_y < q->y0 && y <= q->y0) || (eye_x < q->x0 && x <= q->x0) || (eye_x > q->x1 && x >= q->x1)); }
static int house_seen(const Prop *p, float *depth) {
    const Home *o = home_of(p->kind);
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
static int near_count(int kind, int zone) { return kind == NR_EDGE ? nedges[zone] : kind == NR_CROWN ? ncrowns[zone] : kind == NR_TOP ? ntops[zone] : ZN[zone].npr; }
static int near_spot(int kind, int zone, int i, int *x, int *y) {
    if (kind == NR_EDGE) { *x = edges[zone][i].x * TILE; *y = edges[zone][i].y * TILE; return 1; }
    if (kind == NR_CROWN) { *x = crowns[zone][i].x; *y = crowns[zone][i].y; return 1; }
    if (kind == NR_TOP) { *x = tops[zone][i].x * TILE; *y = tops[zone][i].y * TILE; return 1; }
    const Prop *p = &ZN[zone].pr[i];
    *x = p->x; *y = p->y;
    return kind == NR_PROP || is_house(p->kind);
}
static float house_a[MAXPROPS];                         /* one in the way turns to glass, slowly */
static void draw_house(const Prop *p, float depth, u32 lc) {
    static int was = -1;
    const Home *o = home_of(p->kind);
    Plot q = plot_of(p);
    int own = p >= ZN[my_zone].pr && p < ZN[my_zone].pr + MAXPROPS, id = own ? (int)(p - ZN[my_zone].pr) : 0, S = eye_y > q.y1, N = eye_y < q.y0, Wd = eye_x < q.x0, E = eye_x > q.x1;
    float sx, sy, e = EAVES, wall = o->wall, top = wall + o->rise, eave = wall - 3, D = o->D, W2 = o->W * 2, ym = (q.y0 + q.y1) / 2, pw = home_pw(o), ph = home_ph(o), rl = floorf(home_slope(o));
    if (was != my_zone) { was = my_zone; for (int i = 0; i < MAXPROPS; i++) house_a[i] = 1; }
    cam_see(p->x, ym, 0, &sx, &sy, NULL);
    float beside = hypotf(fmaxf(0, fmaxf(q.x0 - eye_x, eye_x - q.x1)), fmaxf(0, fmaxf(q.y0 - eye_y, eye_y - q.y1)));      /* so close to the eye that it would only be in the way */
    float to = (my_ent < 0 || P[my_ent].high < 60) && (house_hides(&q) || beside < 46 || (!follow && depth < hero_d + 40 && in_front(sx, o->W * bc.f / fmaxf(depth, 24)))) ? 0.14f : 1, near_d = fmaxf(24, depth - o->W * 0.7f), px = bc.f / near_d;
    if (own) house_a[id] += clampf(to - house_a[id], -eg.dt * 3.5f, eg.dt * 3.5f);
    float a = (own ? house_a[id] : 1) * clampf((LAND_ALL - depth) / 400, 0, 1);
    if (a < 0.01f) return;
    SDL_Texture *t = home_pic(p->kind, p->var, snowy(my_zone), px * FS >= 2.6f ? 0 : px * FS >= 1.25f ? 1 : 2);
    int g = px > 2 ? 9 : px > 1 ? 12 : 20, uh = (int)(wall / g) / 2 + 1;           /* the size of a piece */
#define U(x_) ((x_) / pw)
#define V_(y_) ((y_) / ph)
    float f0 = V_(0.5f), f1 = V_(wall - 0.25f), s0 = V_(wall + 1.5f), s1 = V_(wall * 2 + 0.75f), r0 = V_(wall * 2 + 2.5f), r1 = V_(wall * 2 + 2 + rl - 0.5f);
    if (N) for (int i = 0; i < 2; i++) { float m = p->x, a0 = i ? m : q.x1, a1 = i ? q.x0 : m, u = U(D * 0.5f), l = o->W / D; face3(t, (P3){a0, q.y0, wall, u - U(D * 0.5f * fminf(l, 1)), s0}, (P3){a1, q.y0, wall, u + U(D * 0.5f * fminf(l, 1)), s0}, (P3){a1, q.y0, 0, u + U(D * 0.5f * fminf(l, 1)), s1}, (P3){a0, q.y0, 0, u - U(D * 0.5f * fminf(l, 1)), s1}, o->W / g + 1, uh, lit(lc, 0.72f, a)); }
    if (Wd || E) { float x = Wd ? q.x0 : q.x1; face3(t, (P3){x, q.y0, wall, U(0.5f), s0}, (P3){x, q.y1, wall, U(D - 0.5f), s0}, (P3){x, q.y1, 0, U(D - 0.5f), s1}, (P3){x, q.y0, 0, U(0.5f), s1}, o->D / g + 1, uh, lit(lc, Wd ? 0.80f : 0.88f, a)); }
    if (S) face3(t, (P3){q.x0, q.y1, wall, U(0.5f), f0}, (P3){q.x1, q.y1, wall, U(W2 - 0.5f), f0}, (P3){q.x1, q.y1, 0, U(W2 - 0.5f), f1}, (P3){q.x0, q.y1, 0, U(0.5f), f1}, (int)W2 / g + 1, uh, lit(lc, 1, a));
    if (fog_on) gsend();                                /* the eaves hang over the walls and their haze */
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
    if (fog_on) gsend();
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
