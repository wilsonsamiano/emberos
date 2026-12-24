/* Brightguard's zones, the first three here and the wide ones in lands.h. Every device builds the same maps from the same
 * whole-number arithmetic, so no map files are sent or shipped. */
#ifndef VW_WORLD_H
#define VW_WORLD_H
#include "data.h"
#include <time.h>
enum { Z_TOWN, Z_FEN, Z_TOLL, Z_DOWN, Z_SHORE, Z_FELL, NZONES };
static const char *const ZONE_NAMES[NZONES] = {"Lanternrest", "Goldenfen", "The Sunken Tollhouse", "Harrowdown", "The Saltlight Shore", "Stillwick Fell"};
enum { T_GRASS, T_PATH, T_WATER, T_COBBLE, T_ROCK, T_CAVE, T_BRIDGE, T_MEADOW, T_MUD, T_SAND, T_ICE };
enum { PR_TREE, PR_PINE, PR_BUSH, PR_STONE, PR_REED, PR_LAMP, PR_HOUSE, PR_SHOP, PR_INN, PR_BEACON, PR_WAYSTONE, PR_PILLAR, PR_TORCH, PR_CRATE, PR_FENCE, PR_GATE, PR_WELL, PR_BONES, PR_FLOWER, PR_WILLOW, PR_MENHIR, PR_HEATHER, PR_TENT, PR_MILL, PR_LIGHT, PR_BOAT, PR_DRIFT, NPROPS };
typedef struct { u8 kind, var; short x, y; } Prop;        /* x, y: the middle of its foot, in pixels */
typedef struct { short x, y, w, h; u8 to; short tx, ty; } Exit;         /* tiles; tx, ty: where you come out */
typedef struct { u8 mob; short x, y, r, n; } Spawn;
enum { N_CAPTAIN, N_SMITH, N_PEDLAR, N_INN, N_TAM, N_WREN, N_STABLE, N_MAUD, N_INNIS, N_ALDITH, N_JOSS, NNPCS };
typedef struct { const char *name, *role; u8 zone, look_job, skin, hair, style; short x, y; } Npc;
/* the weather, the same for everyone at the same time: 0 clear, 1 wind, 2 rain, 3 mist */
static u32 whash(u32 x, u32 y, u32 s);
static inline int weather_now(void) { u32 q = whash((u32)(time(NULL) / 300), 5, 7) % 100; return q < 50 ? 0 : q < 70 ? 1 : q < 88 ? 2 : 3; }
static inline int indoors(int zone) { return zone == Z_TOLL; }
static inline int snowy(int zone) { return zone == Z_FELL; }
/* the vesperwings at the stable: tile, coat, side */
#define NSTALLS 3
static const u8 STALLS[NSTALLS][4] = {{57, 18, 2, 7}, {50, 18, 1, 1}, {60, 20, 3, 6}};
static const Npc NPCS[NNPCS] = {
    {"Captain Ysolde", "Quests", Z_TOWN, J_VANGUARD, 1, 2, 1, 39, 29},
    {"Bram", "Weapons", Z_TOWN, J_DUELIST, 3, 0, 6, 17, 20},
    {"Pell", "Clothes and supplies", Z_TOWN, J_STRIDER, 2, 1, 3, 18, 40},
    {"Orla", "Companions", Z_TOWN, J_MENDER, 4, 1, 1, 33, 17},
    {"Old Tam", "Jobs", Z_TOWN, J_KINDLER, 0, 5, 7, 49, 41},
    {"Wren", "Keeper of the Beacon", Z_TOWN, J_MENDER, 2, 3, 2, 28, 26},
    {"Hollis", "Stable", Z_TOWN, J_STRIDER, 1, 4, 4, 55, 20},
    {"Maud", "Road supplies", Z_DOWN, J_STRIDER, 3, 5, 1, 87, 86},
    {"Innis", "Keeper of the light", Z_SHORE, J_VANGUARD, 1, 4, 7, 88, 48},
    {"Aldith", "The second light", Z_FELL, J_MENDER, 2, 5, 1, 84, 77},
    {"Joss", "Supplies", Z_FELL, J_STRIDER, 1, 1, 0, 82, 89},
};
#define MAXPROPS 4600
typedef struct { int w, h; u8 *t, *block, *reach; Prop pr[MAXPROPS]; int npr; Exit ex[4]; int nex; Spawn sp[24]; int nsp; } Zone;
static Zone ZN[NZONES];

static u32 whash(u32 x, u32 y, u32 s) {
    u32 h = x * 374761393u + y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
/* smooth noise 0..255 with cells of c, in whole numbers */
static int wnoise(int x, int y, int c, u32 s) {
    int gx = x / c, gy = y / c, fx = (x % c) * 256 / c, fy = (y % c) * 256 / c;
    fx = fx * fx * (768 - 2 * fx) / 65536; fy = fy * fy * (768 - 2 * fy) / 65536;
    int a = whash(gx, gy, s) & 255, b = whash(gx + 1, gy, s) & 255, d = whash(gx, gy + 1, s) & 255, e = whash(gx + 1, gy + 1, s) & 255;
    return ((a * (256 - fx) + b * fx) * (256 - fy) + (d * (256 - fx) + e * fx) * fy) / 65536;
}
static inline int tile_at(const Zone *z, int x, int y) { return x < 0 || y < 0 || x >= z->w || y >= z->h ? T_ROCK : z->t[y * z->w + x]; }
static inline int blocked(const Zone *z, int x, int y) { return x < 0 || y < 0 || x >= z->w || y >= z->h ? 1 : z->block[y * z->w + x]; }
/* can a body (a small box at the feet) stand at this pixel? */
static int can_stand(const Zone *z, float px, float py) {
    int x0 = (int)(px - 5) / TILE, x1 = (int)(px + 5) / TILE, y0 = (int)(py - 4) / TILE, y1 = (int)(py + 2) / TILE;
    if (px < 6 || py < 6) return 0;
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) if (blocked(z, x, y)) return 0;
    return 1;
}
static int can_land(const Zone *z, float x, float y) { return can_stand(z, x, y) && z->reach[(int)y / TILE * z->w + (int)x / TILE]; }
/* the nearest good ground to come down on, not further than six tiles */
static int find_ground(const Zone *z, float *px, float *py) {
    if (can_land(z, *px, *py)) return 1;
    int tx = (int)*px / TILE, ty = (int)*py / TILE;
    float bx = 0, by = 0, bd = 6 * TILE;
    for (int y = ty - 6; y <= ty + 6; y++) for (int x = tx - 6; x <= tx + 6; x++) {
        float X = x * TILE + 8, Y = y * TILE + 8, d = hypotf(X - *px, Y - *py);
        if (x > 0 && y > 0 && x < z->w && y < z->h && d < bd && can_land(z, X, Y)) { bd = d; bx = X; by = Y; }
    }
    if (bd >= 6 * TILE) return 0;
    *px = bx; *py = by;
    return 1;
}
static void air_move(const Zone *z, float *x, float *y, float dx, float dy) { *x = clampf(*x + dx, 8, z->w * TILE - 8); *y = clampf(*y + dy, 10, z->h * TILE - 6); }
/* In the air a land ends nowhere in particular: along a whole side that leads on to the next land one can fly across.
 * Returns the exit on that side (0 west, 1 east, 2 north, 3 south), or NULL where the wilds begin. */
static const Exit *border_way(const Zone *z, int side) {
    for (int i = 0; i < z->nex; i++) {
        const Exit *q = &z->ex[i];
        int s = q->x == 0 && q->w < q->h ? 0 : q->x + q->w >= z->w && q->w < q->h ? 1 : q->y == 0 ? 2 : q->y + q->h >= z->h ? 3 : -1;
        if (s == side) return q;
    }
    return NULL;
}
static float border_dist(const Zone *z, int side, float x, float y) { return side == 0 ? x : side == 1 ? z->w * TILE - x : side == 2 ? y : z->h * TILE - y; }
/* Is x, y at a border one can fly across? Then where that comes out: the road leads on to the road, and what lies to
 * either side of it to that side over there. */
enum { BORDER_AT = 14, BORDER_IN = 34 };
static int fly_across(int zone, float x, float y, int *to, float *X, float *Y) {
    const Zone *z = &ZN[zone];
    for (int s = 0; s < 4; s++) {
        const Exit *q = border_dist(z, s, x, y) <= BORDER_AT ? border_way(z, s) : NULL, *b;
        if (!q || !(b = border_way(&ZN[q->to], s ^ 1)) || b->to != zone) continue;
        const Zone *o = &ZN[q->to];
        int ns = s < 2;                                 /* we cross to the west or east: what counts is how far north */
        float p = ns ? y : x, g = (ns ? q->y + q->h * 0.5f : q->x + q->w * 0.5f) * TILE, l = (float)((ns ? z->h : z->w) * TILE), g2 = (ns ? b->y + b->h * 0.5f : b->x + b->w * 0.5f) * TILE, l2 = (float)((ns ? o->h : o->w) * TILE);
        float p2 = clampf(p < g ? p / g * g2 : g2 + (p - g) / (l - g) * (l2 - g2), BORDER_IN, l2 - BORDER_IN);
        *to = q->to;
        *X = s == 0 ? o->w * TILE - BORDER_IN : s == 1 ? BORDER_IN : p2; *Y = s == 2 ? o->h * TILE - BORDER_IN : s == 3 ? BORDER_IN : p2;
        return 1;
    }
    return 0;
}
static void slide_move(const Zone *z, float *x, float *y, float dx, float dy) {
    if (can_stand(z, *x + dx, *y + dy)) { *x += dx; *y += dy; return; }
    if (dx && can_stand(z, *x + dx, *y)) *x += dx;
    else if (dy && can_stand(z, *x, *y + dy)) *y += dy;
}
static void wset(Zone *z, int x, int y, int t) { if (x >= 0 && y >= 0 && x < z->w && y < z->h) z->t[y * z->w + x] = (u8)t; }
static void wrect(Zone *z, int x, int y, int w, int h, int t) { for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) wset(z, i, j, t); }
static void wblob(Zone *z, int cx, int cy, int rx, int ry, int t, u32 s) {
    for (int y = cy - ry - 2; y <= cy + ry + 2; y++) for (int x = cx - rx - 2; x <= cx + rx + 2; x++) {
        if (x < 0 || y < 0) continue;
        int d = (x - cx) * (x - cx) * 1000 / (rx * rx) + (y - cy) * (y - cy) * 1000 / (ry * ry);
        if (d < 760 + wnoise(x, y, 4, s) * 2) wset(z, x, y, t);
    }
}
/* a wandering path between two tiles */
static void wpath(Zone *z, int x0, int y0, int x1, int y1, int w, int t, u32 s) {
    int n = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0);
    for (int i = 0; i <= n; i++) {
        int bend = n > 14 ? (wnoise(i + 3, 7, 9, s) - 128) * 5 / 128 * (i < 8 ? i : n - i < 8 ? n - i : 8) / 8 : 0;
        int x = x0 + (x1 - x0) * i / (n ? n : 1), y = y0 + (y1 - y0) * i / (n ? n : 1);
        if (abs(x1 - x0) > abs(y1 - y0)) y += bend; else x += bend;
        for (int j = 0; j < w; j++) for (int k = 0; k < w; k++) {
            int o = tile_at(z, x + k, y + j);
            if (t == T_PATH && (o == T_WATER || o == T_BRIDGE)) wset(z, x + k, y + j, T_BRIDGE); else wset(z, x + k, y + j, t);
        }
    }
}
static void wprop(Zone *z, int kind, int tx, int ty, int bw, int bh) {       /* bw x bh tiles are solid, ending at the foot */
    if (z->npr >= MAXPROPS) return;
    z->pr[z->npr++] = (Prop){(u8)kind, (u8)(whash(tx, ty, 9) & 255), (short)(tx * TILE + 8), (short)(ty * TILE + 13)};
    for (int j = 0; j < bh; j++) for (int i = 0; i < bw; i++) {
        int x = tx - bw / 2 + i, y = ty - j;
        if (x >= 0 && y >= 0 && x < z->w && y < z->h) z->block[y * z->w + x] = 1;
    }
}
static int near_tile(Zone *z, int x, int y, int t, int r) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (tile_at(z, x + i, y + j) == t) return 1; return 0; }
static void zalloc(Zone *z, int w, int h) { free(z->t); free(z->block); free(z->reach); memset(z, 0, sizeof *z); z->w = w; z->h = h; z->t = calloc((size_t)(w * h), 1); z->block = calloc((size_t)(w * h), 1); z->reach = calloc((size_t)(w * h), 1); }
static void zsolid(Zone *z) { for (int i = 0; i < z->w * z->h; i++) if (z->t[i] == T_WATER || z->t[i] == T_ROCK) z->block[i] = 1; }

/* houses take the room they need: see homes.h */
static void whouse(Zone *z, int kind, int tx, int ty) { if (kind == PR_INN) wprop(z, kind, tx, ty, 13, 7); else wprop(z, kind, tx, ty, 9, 5); }
static void make_room(Zone *z);
#include "sights.h"
static void make_town(Zone *z) {
    zalloc(z, 68, 56);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = x < y ? x : y, f = z->w - 1 - x < z->h - 1 - y ? z->w - 1 - x : z->h - 1 - y;
        if (f < e) e = f;
        z->t[y * z->w + x] = e < 3 + wnoise(x, y, 5, 11) / 90 ? T_ROCK : wnoise(x, y, 6, 12) > 165 ? T_MEADOW : T_GRASS;
    }
    wblob(z, 12, 48, 6, 3, T_WATER, 13);
    wblob(z, 33, 28, 10, 6, T_COBBLE, 14);
    wpath(z, 33, 27, 67, 27, 3, T_COBBLE, 15); wrect(z, 61, 25, 7, 6, T_COBBLE);
    wpath(z, 32, 28, 15, 20, 2, T_PATH, 16); wpath(z, 32, 29, 16, 40, 2, T_PATH, 17);
    wpath(z, 35, 27, 35, 17, 2, T_COBBLE, 18); wpath(z, 34, 29, 50, 40, 2, T_PATH, 19);
    wpath(z, 33, 30, 33, 47, 2, T_PATH, 20); wpath(z, 53, 27, 53, 17, 2, T_PATH, 21);
    zsolid(z);
    wprop(z, PR_BEACON, 33, 27, 5, 3);
    whouse(z, PR_INN, 35, 15); whouse(z, PR_SHOP, 15, 18); whouse(z, PR_HOUSE, 16, 38); whouse(z, PR_HOUSE, 51, 39);
    whouse(z, PR_HOUSE, 53, 15); whouse(z, PR_HOUSE, 34, 46);
    wprop(z, PR_WELL, 24, 35, 1, 1); wprop(z, PR_WAYSTONE, 44, 25, 1, 1);
    static const u8 lamps[][2] = {{25, 24}, {41, 23}, {26, 32}, {41, 32}, {51, 25}, {59, 25}, {59, 31}, {20, 21}, {22, 40}, {46, 41}, {31, 18}, {40, 18}, {30, 40}, {47, 18}};
    for (int i = 0; i < LEN(lamps); i++) if (!blocked(z, lamps[i][0], lamps[i][1])) wprop(z, PR_LAMP, lamps[i][0], lamps[i][1], 1, 1);
    static const u8 trees[][2] = {{9, 10}, {24, 9}, {44, 8}, {60, 9}, {62, 20}, {61, 35}, {60, 45}, {44, 48}, {25, 47}, {8, 29}, {9, 24}, {23, 43}, {42, 45}, {27, 8}, {57, 47}, {7, 35}, {24, 16}, {46, 11}, {42, 36}, {25, 38}, {61, 40}, {19, 48}};
    for (int i = 0; i < LEN(trees); i++) if (!blocked(z, trees[i][0], trees[i][1])) wprop(z, i % 3 ? PR_TREE : PR_WILLOW, trees[i][0], trees[i][1], 1, 1);
    for (int i = 0; i < NSTALLS; i++) for (int k = -1; k < 2; k++) z->block[STALLS[i][1] * z->w + STALLS[i][0] + k] = 1;
    wprop(z, PR_CRATE, 59, 14, 1, 1); wprop(z, PR_CRATE, 58, 13, 1, 1);
    wprop(z, PR_CRATE, 9, 19, 1, 1); wprop(z, PR_CRATE, 21, 17, 1, 1); wprop(z, PR_CRATE, 43, 15, 1, 1); wprop(z, PR_CRATE, 10, 38, 1, 1);
    for (int i = 0; i < 180; i++) {
        int x = 4 + whash(i, 1, 21) % 60, y = 4 + whash(i, 2, 21) % 48;
        if (!blocked(z, x, y) && (tile_at(z, x, y) == T_MEADOW || (tile_at(z, x, y) == T_GRASS && i % 3 == 0))) wprop(z, i % 4 ? PR_FLOWER : PR_BUSH, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){67, 25, 1, 6, Z_FEN, 4, 59};
}
static void make_fen(Zone *z) {
    zalloc(z, 162, 116);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = x < y ? x : y, f = z->w - 1 - x < z->h - 1 - y ? z->w - 1 - x : z->h - 1 - y;
        if (f < e) e = f;
        int t = wnoise(x, y, 9, 31) > 150 ? T_MEADOW : T_GRASS;
        if (e < 3 + wnoise(x, y, 6, 32) / 60) t = T_ROCK;
        else if (wnoise(x, y, 11, 33) > 208 && e > 9) t = T_ROCK;
        z->t[y * z->w + x] = (u8)t;
    }
    /* the river from the north, the mere in the south */
    for (int y = 0; y < 90; y++) { int x = 77 + (wnoise(y, 3, 15, 34) - 128) / 11; wrect(z, x, y, 4 + (y & 8 ? 1 : 0), 1, T_WATER); }
    wblob(z, 87, 90, 22, 13, T_WATER, 35); wblob(z, 87, 87, 6, 3, T_GRASS, 36);
    wblob(z, 35, 87, 9, 6, T_WATER, 37); wblob(z, 128, 58, 10, 7, T_MUD, 38); wblob(z, 113, 84, 9, 6, T_MUD, 39);
    /* roads: the town gate, over the bridge, up to the Tollhouse, and side trails */
    wpath(z, 0, 58, 73, 55, 3, T_PATH, 40); wrect(z, 0, 57, 6, 4, T_PATH);
    wpath(z, 71, 55, 93, 55, 3, T_PATH, 41); wpath(z, 91, 55, 140, 29, 3, T_PATH, 42); wpath(z, 140, 29, 141, 11, 3, T_PATH, 43);
    wpath(z, 44, 57, 38, 20, 3, T_PATH, 44); wpath(z, 58, 57, 55, 96, 3, T_PATH, 45); wpath(z, 102, 55, 125, 90, 3, T_PATH, 46);
    wrect(z, 138, 6, 8, 6, T_ROCK); wrect(z, 141, 10, 3, 3, T_PATH);
    wpath(z, 119, 46, 161, 65, 3, T_PATH, 49); wrect(z, 155, 64, 7, 5, T_PATH);       /* the old road east */
    sight_ground(z, Z_FEN); make_room(z); zsolid(z);
    wprop(z, PR_GATE, 142, 11, 0, 0);
    wprop(z, PR_WAYSTONE, 12, 54, 1, 1); wprop(z, PR_WAYSTONE, 96, 52, 1, 1); wprop(z, PR_WAYSTONE, 138, 15, 1, 1);
    sight_props(z, Z_FEN);
    for (int i = 0; i < 7; i++) wprop(z, PR_LAMP, 17 + i * 9, 53 + (i & 1) * 7, tile_at(z, 17 + i * 9, 53 + (i & 1) * 7) == T_PATH ? 0 : 1, 1);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash(x, y, 47);
        if (blocked(z, x, y) || near_tile(z, x, y, T_PATH, 1) || near_tile(z, x, y, T_BRIDGE, 1)) continue;
        if (near_tile(z, x, y, T_WATER, 1)) { if (h % 3 == 0) wprop(z, PR_REED, x, y, 0, 0); else if (h % 17 == 1) wprop(z, PR_WILLOW, x, y, 1, 1); continue; }
        if (t == T_MUD) { if (h % 13 == 0) wprop(z, PR_STONE, x, y, 1, 1); else if (h % 7 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        int wood = wnoise(x, y, 8, 48);
        if (wood > 160 && h % 6 == 0) wprop(z, x > 87 ? PR_PINE : PR_TREE, x, y, 1, 1);
        else if (h % 70 == 0) wprop(z, PR_TREE, x, y, 1, 1);
        else if (h % 90 == 1) wprop(z, PR_STONE, x, y, 1, 1);
        else if (h % 40 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
        else if (t == T_MEADOW && h % 9 == 3) wprop(z, PR_FLOWER, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){0, 56, 1, 6, Z_TOWN, 64, 27};
    z->ex[z->nex++] = (Exit){141, 9, 3, 2, Z_TOLL, 8, 49};
    z->ex[z->nex++] = (Exit){161, 63, 1, 7, Z_DOWN, 4, 88};
    static const Spawn sp[] = {{M_HOPPER, 23, 49, 10, 5}, {M_HOPPER, 26, 70, 12, 5}, {M_HOPPER, 44, 38, 12, 5}, {M_HOPPER, 49, 73, 10, 4}, {M_BEETLE, 36, 20, 10, 5}, {M_BEETLE, 64, 41, 10, 5}, {M_BEETLE, 55, 93, 12, 5},
                               {M_BEETLE, 49, 84, 7, 3}, {M_BOAR, 104, 41, 12, 5}, {M_BOAR, 119, 49, 12, 5}, {M_BOAR, 133, 41, 10, 4}, {M_WISP, 113, 81, 12, 5}, {M_WISP, 125, 96, 10, 4}, {M_WISP, 128, 61, 10, 3}, {M_THORNBACK, 151, 75, 3, 1},
                               {M_HOPPER, 18, 92, 10, 5}, {M_HOPPER, 66, 104, 9, 4}, {M_BEETLE, 62, 20, 10, 5}, {M_BOAR, 100, 34, 9, 4}, {M_BOAR, 146, 40, 9, 5}, {M_WISP, 98, 106, 9, 4}, {M_WISP, 146, 104, 8, 3}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
static void make_toll(Zone *z) {
    zalloc(z, 64, 56);
    wrect(z, 0, 0, 64, 56, T_ROCK);
    static const u8 rooms[][4] = {{4, 42, 11, 9}, {5, 27, 10, 9}, {21, 40, 12, 10}, {22, 24, 13, 9}, {39, 38, 13, 11}, {6, 10, 12, 10}, {24, 8, 10, 9}, {40, 6, 19, 17}, {43, 27, 12, 7}};
    for (int i = 0; i < LEN(rooms); i++) for (int y = 0; y < rooms[i][3]; y++) for (int x = 0; x < rooms[i][2]; x++) {
        int edge = x == 0 || y == 0 || x == rooms[i][2] - 1 || y == rooms[i][3] - 1;
        if (!edge || wnoise(x + rooms[i][0], y + rooms[i][1], 3, 60) > 110) wset(z, rooms[i][0] + x, rooms[i][1] + y, T_CAVE);
    }
    static const u8 ways[][4] = {{9, 46, 26, 45}, {9, 45, 9, 31}, {26, 44, 44, 43}, {9, 31, 27, 28}, {28, 28, 27, 44}, {9, 30, 11, 14}, {11, 14, 28, 12}, {28, 12, 28, 27}, {45, 43, 48, 30}, {48, 30, 49, 20}, {30, 28, 47, 30}};
    for (int i = 0; i < LEN(ways); i++) wpath(z, ways[i][0] - 1, ways[i][1] - 1, ways[i][2] - 1, ways[i][3] - 1, 4, T_CAVE, 61 + (u32)i);      /* four wide: room for a party, and for the camera behind it */
    wblob(z, 27, 45, 3, 2, T_WATER, 80); wblob(z, 45, 45, 4, 2, T_WATER, 81); wblob(z, 28, 11, 2, 2, T_WATER, 82);
    for (int i = 0; i < LEN(ways); i++) if (i == 2 || i == 0) wpath(z, ways[i][0] - 1, ways[i][1] - 1, ways[i][2] - 1, ways[i][3] - 1, 4, T_CAVE, 61 + (u32)i);
    wrect(z, 6, 51, 5, 3, T_CAVE);
    wrect(z, 43, 9, 13, 11, T_COBBLE);
    zsolid(z);
    static const u8 pil[][2] = {{44, 10}, {54, 10}, {44, 15}, {54, 15}, {44, 19}, {54, 19}, {24, 27}, {33, 27}, {41, 41}, {50, 41}, {7, 13}, {16, 13}};
    for (int i = 0; i < LEN(pil); i++) wprop(z, PR_PILLAR, pil[i][0], pil[i][1], 1, 1);
    static const u8 tor[][2] = {{6, 43}, {13, 43}, {6, 28}, {23, 25}, {33, 25}, {22, 41}, {31, 41}, {40, 39}, {50, 39}, {46, 9}, {52, 9}, {42, 17}, {57, 17}, {9, 11}, {25, 9}, {45, 28}, {53, 28}};
    for (int i = 0; i < LEN(tor); i++) if (!blocked(z, tor[i][0], tor[i][1])) wprop(z, PR_TORCH, tor[i][0], tor[i][1], 1, 1);
    wprop(z, PR_WAYSTONE, 12, 47, 1, 1); wprop(z, PR_WAYSTONE, 45, 32, 1, 1);
    for (int i = 0; i < 70; i++) {
        int x = 3 + whash(i, 1, 90) % 58, y = 3 + whash(i, 2, 90) % 50;
        if (!blocked(z, x, y) && tile_at(z, x, y) == T_CAVE) wprop(z, i % 3 ? PR_BONES : PR_CRATE, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){6, 53, 5, 1, Z_FEN, 142, 14};
    static const Spawn sp[] = {{M_BAT, 10, 32, 4, 4}, {M_BAT, 28, 28, 5, 4}, {M_BONES, 25, 42, 4, 3}, {M_BONES, 45, 40, 5, 4}, {M_BAT, 12, 15, 5, 3}, {M_BONES, 31, 14, 4, 3}, {M_BONES, 49, 30, 5, 4}, {M_WARDEN, 49, 13, 1, 1}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
#include "lands.h"
/* No way through between rocks is narrower than three tiles: where it is, the rock gives way */
static void make_room(Zone *z) {
    u8 *wide = calloc((size_t)(z->w * z->h), 1);
    if (!wide) return;
    for (int y = 1; y < z->h - 1; y++) for (int x = 1; x < z->w - 1; x++) {
        int open = 1;
        for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (tile_at(z, x + i, y + j) == T_ROCK) open = 0;
        if (open) for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) wide[(y + j) * z->w + x + i] = 1;
    }
    for (int y = 3; y < z->h - 3; y++) for (int x = 3; x < z->w - 3; x++) {
        if (wide[y * z->w + x] || z->t[y * z->w + x] == T_ROCK || z->t[y * z->w + x] == T_WATER) continue;
        int across = tile_at(z, x - 1, y) == T_ROCK || tile_at(z, x - 2, y) == T_ROCK, on = tile_at(z, x + 1, y) == T_ROCK || tile_at(z, x + 2, y) == T_ROCK;
        int up = tile_at(z, x, y - 1) == T_ROCK || tile_at(z, x, y - 2) == T_ROCK, down = tile_at(z, x, y + 1) == T_ROCK || tile_at(z, x, y + 2) == T_ROCK;
        if ((across && on) || (up && down)) wide[y * z->w + x] = 2;
    }
    for (int y = 3; y < z->h - 3; y++) for (int x = 3; x < z->w - 3; x++) if (wide[y * z->w + x] == 2)
        for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) if (tile_at(z, x + i, y + j) == T_ROCK) wset(z, x + i, y + j, T_GRASS);
    free(wide);
}
/* which tiles can be walked to from here: monsters appear only on those */
static void find_reach(Zone *z, int sx, int sy) {
    int *q = malloc(sizeof(int) * (size_t)(z->w * z->h)), n = 0, h = 0;
    q[n++] = sy * z->w + sx; z->reach[q[0]] = 1;
    while (h < n) {
        int x = q[h] % z->w, y = q[h] / z->w;
        h++;
        for (int k = 0; k < 4; k++) {
            int X = x + (k == 0) - (k == 1), Y = y + (k == 2) - (k == 3);
            if (!blocked(z, X, Y) && !z->reach[Y * z->w + X]) { z->reach[Y * z->w + X] = 1; q[n++] = Y * z->w + X; }
        }
    }
    free(q);
}
static u32 fnv(u32 h, const void *p, size_t n) { const u8 *b = p; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static u32 vw_rules;                /* the fingerprint two devices compare */
static u32 story_print(u32 h);      /* sim.h */
static u32 craft_print(u32 h);      /* craft.h */
static void make_worlds(void) {
    make_town(&ZN[Z_TOWN]); make_fen(&ZN[Z_FEN]); make_toll(&ZN[Z_TOLL]); make_down(&ZN[Z_DOWN]); make_shore(&ZN[Z_SHORE]); make_fell(&ZN[Z_FELL]);
    find_reach(&ZN[Z_TOWN], 34, 32); find_reach(&ZN[Z_FEN], 4, 59); find_reach(&ZN[Z_TOLL], 8, 49); find_reach(&ZN[Z_DOWN], 4, 88); find_reach(&ZN[Z_SHORE], 46, 5); find_reach(&ZN[Z_FELL], 87, 151);
    u32 h = 2166136261u;
    for (int i = 0; i < NZONES; i++) h = fnv(fnv(h, ZN[i].t, (size_t)(ZN[i].w * ZN[i].h)), ZN[i].block, (size_t)(ZN[i].w * ZN[i].h));
    char s[160];
#define HF(...) do { int n_ = snprintf(s, sizeof s, __VA_ARGS__); h = fnv(h, s, (size_t)n_); } while (0)
    HF("%d %d %d %d", VW_PROTO, NACTS, NITEMS, MAXLVL);
    for (int i = 0; i < NACTS; i++) HF("%s %d %d %d %d %.2f %.2f %.2f %d", ACTS[i].name, ACTS[i].job, ACTS[i].lvl, ACTS[i].prop, ACTS[i].fx, ACTS[i].power, ACTS[i].cast, ACTS[i].recast, ACTS[i].mp);
    for (int i = 1; i < NITEMS; i++) HF("%s %d %d %d %d", ITEMS[i].name, ITEMS[i].lvl, ITEMS[i].a, ITEMS[i].b, ITEMS[i].price);
    for (int i = 0; i < NMOBS; i++) HF("%s %.2f %.2f %.2f", MOBS[i].name, MOBS[i].hp, MOBS[i].atk, MOBS[i].def);
    HF("%d %d %d %d %d", NCOATS, RIDE_SPEED, STABLE_LVL, STABLE_HERBS, STABLE_MARKS); HF("%d %d %d %d", FLY_SPEED, SKY_LVL, SKY_FEATHERS, SKY_PEARLS);
    for (int z = 0; z < NZONES; z++) for (int i = 0; i < ZN[z].nsp; i++) { const Spawn *p = &ZN[z].sp[i]; HF("%d %d %d %d %d", p->mob, p->x, p->y, p->r, p->n); }
    for (int i = 0; i < NQUESTS; i++) HF("%s %d %d %d", QUESTS[i].name, QUESTS[i].need, QUESTS[i].marks, QUESTS[i].xp);
#undef HF
    vw_rules = craft_print(story_print(h));
}
#endif
