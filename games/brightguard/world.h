/* Brightguard's zones, the first three here and the wide ones in lands.h. Every device builds the same maps from the same
 * whole-number arithmetic, so no map files are sent or shipped. */
#ifndef VW_WORLD_H
#define VW_WORLD_H
#include "data.h"
#include <time.h>
enum { Z_TOWN, Z_FEN, Z_TOLL, Z_DOWN, Z_SHORE, Z_FELL, Z_ROOMS, Z_QUARRY, Z_CAVES, NZONES };       /* a new one goes last: where one was is saved by number */
static const char *const ZONE_NAMES[NZONES] = {"Lanternrest", "Goldenfen", "The Sunken Tollhouse", "Harrowdown", "The Saltlight Shore", "Stillwick Fell", "Indoors", "The Harrow Quarry", "The Singing Caves"};
enum { T_GRASS, T_PATH, T_WATER, T_COBBLE, T_ROCK, T_CAVE, T_BRIDGE, T_MEADOW, T_MUD, T_SAND, T_ICE, T_DROP, T_FLOOR, T_RUG };      /* T_DROP: past the edge of a high land, nothing but air; T_FLOOR: boards, in the houses */
enum { PR_TREE, PR_PINE, PR_BUSH, PR_STONE, PR_REED, PR_LAMP, PR_HOUSE, PR_SHOP, PR_INN, PR_BEACON, PR_WAYSTONE, PR_PILLAR, PR_TORCH, PR_CRATE, PR_FENCE, PR_GATE, PR_WELL, PR_BONES, PR_FLOWER, PR_WILLOW, PR_MENHIR, PR_HEATHER, PR_TENT, PR_MILL, PR_LIGHT, PR_BOAT, PR_DRIFT, PR_POST, PR_COLUMN,
       PR_TABLE, PR_STOOL, PR_BED, PR_SHELF, PR_COUNTER, PR_HEARTH, PR_ANVIL, PR_CHEST, PR_PLANT, PR_STAIRS, PR_CANDLE, PR_MILLSTONE, PR_SACK, PR_GEAR, PR_STAIRWELL, PR_LADDER, NPROPS };      /* from PR_TABLE on: in the houses, see rooms.h */
typedef struct { u8 kind, var; short x, y; } Prop;        /* x, y: the middle of its foot, in pixels */
typedef struct { short x, y, w, h; u8 to; short tx, ty; u8 key; } Exit; /* tiles; tx, ty: where you come out; key: what one has to carry to pass, or 0 */
typedef struct { u8 mob; short x, y, r, n; } Spawn;
enum { N_CAPTAIN, N_SMITH, N_PEDLAR, N_INN, N_TAM, N_WREN, N_STABLE, N_MAUD, N_INNIS, N_ALDITH, N_JOSS,
       N_NESSA, N_NELL, N_IDONY, N_PERRIN, N_SELA, N_GAR, N_DUNSTAN, N_TOBIN, N_FENNA, N_BRIONY, N_ODILE, N_MARGET, N_RUFUS, N_OSRIC, N_TILDA, N_WAT, N_ALDER, N_THEA, N_COLM, N_MORWEN, N_BRAN, N_PETRA, N_HOB, N_MERCY, N_EVANDER, NNPCS };      /* from N_NESSA on: those one meets at home, see folk.h */
typedef struct { const char *name, *role; u8 zone, look_job, skin, hair, style; short x, y; } Npc;
/* the weather, the same for everyone at the same time: 0 clear, 1 wind, 2 rain, 3 mist */
static u32 whash(u32 x, u32 y, u32 s);
static inline int weather_now(void) { u32 q = whash((u32)(time(NULL) / 300), 5, 7) % 100; return q < 50 ? 0 : q < 70 ? 1 : q < 88 ? 2 : 3; }
static inline int indoors(int zone) { return zone == Z_TOLL || zone >= Z_ROOMS; }
static inline int halls(int zone) { return zone == Z_TOLL || zone > Z_ROOMS; }      /* the dungeons: under a vault, by torchlight */
static inline int snowy(int zone) { return zone == Z_FELL; }
/* the vesperwings at the stable: tile, coat, side */
#define NSTALLS 3
static const u8 STALLS[NSTALLS][4] = {{154, 64, 2, 7}, {163, 62, 1, 1}, {172, 65, 3, 6}};
static Npc NPCS[NNPCS] = {
    {"Captain Ysolde", "Quests", Z_TOWN, J_VANGUARD, 1, 2, 1, 99, 88},
    {"Bram", "Weapons", Z_ROOMS, J_DUELIST, 3, 0, 6, 0, 0},
    {"Pell", "Clothes and supplies", Z_ROOMS, J_STRIDER, 2, 1, 3, 0, 0},
    {"Orla", "Companions", Z_ROOMS, J_MENDER, 4, 1, 1, 0, 0},
    {"Old Tam", "Jobs", Z_ROOMS, J_KINDLER, 0, 5, 7, 0, 0},
    {"Wren", "Keeper of the Beacon", Z_TOWN, J_MENDER, 2, 3, 2, 85, 83},
    {"Hollis", "Stable", Z_TOWN, J_STRIDER, 1, 4, 4, 163, 73},
    {"Maud", "Road supplies", Z_DOWN, J_STRIDER, 3, 5, 1, 87, 86},
    {"Innis", "Keeper of the light", Z_SHORE, J_VANGUARD, 1, 4, 7, 88, 48},
    {"Aldith", "The second light", Z_FELL, J_MENDER, 2, 5, 1, 84, 77},
    {"Joss", "Supplies", Z_ROOMS, J_STRIDER, 1, 1, 0, 0, 0},
    /* at home; rooms.h says where, folk.h what they have to say. Styles from 3 on are men's */
#define HOME(name, role, job, skin, hair, style) {name, role, Z_ROOMS, job, skin, hair, style, 0, 0}
    HOME("Nessa", "Weaver", J_MENDER, 3, 0, 1), HOME("Nell", "Baker", J_STRIDER, 1, 3, 2), HOME("Idony", "Lamplighter", J_KINDLER, 2, 4, 0), HOME("Perrin", "Teacher", J_RED, 4, 0, 4), HOME("Sela", "Healer", J_MENDER, 4, 0, 2),
    HOME("Gar", "Angler", J_STRIDER, 0, 3, 5), HOME("Dunstan", "Cooper", J_VANGUARD, 2, 1, 6), HOME("Tobin", "Apprentice", J_DUELIST, 1, 3, 3), HOME("Fenna", "Mapmaker", J_RED, 1, 1, 2), HOME("Briony", "Gardener", J_STRIDER, 2, 3, 1),
    HOME("Odile", "Quilts", J_MENDER, 2, 5, 0), HOME("Marget", "Old Tam's wife", J_KINDLER, 0, 5, 1), HOME("Rufus", "Night watch", J_VANGUARD, 1, 3, 5), HOME("Osric", "Ferryman", J_STRIDER, 3, 5, 6), HOME("Tilda", "Orchard farmer", J_DUELIST, 1, 4, 1),
    HOME("Wat", "Shepherd", J_MENDER, 1, 1, 4), HOME("Alder", "Carver", J_DUELIST, 4, 0, 7), HOME("Thea", "Woodcutter", J_VANGUARD, 3, 0, 2), HOME("Colm", "Net maker", J_RED, 0, 1, 7), HOME("Morwen", "Pearl diver", J_DUELIST, 3, 1, 0),
    HOME("Bran", "Harbour master", J_VANGUARD, 2, 5, 4), HOME("Petra", "Ice fisher", J_KINDLER, 1, 2, 2), HOME("Hob", "Baker", J_MENDER, 1, 3, 6), HOME("Mercy", "Knitter", J_STRIDER, 4, 5, 2), HOME("Evander", "The first rider", J_VANGUARD, 3, 5, 5),
#undef HOME
};
#define MAXPROPS 18000
#define MAXSPAWNS 180
typedef struct { int w, h, past; u8 *t, *block, *reach; Prop pr[MAXPROPS]; int npr; Exit ex[8]; int nex; Spawn sp[MAXSPAWNS]; int nsp; } Zone;      /* past: the tile that goes on where the map ends */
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
static inline int tile_at(const Zone *z, int x, int y) { return x < 0 || y < 0 || x >= z->w || y >= z->h ? z->past : z->t[y * z->w + x]; }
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
static void wprop(Zone *z, int kind, int tx, int ty, int bw, int bh) {       /* bw x bh tiles are solid, ending at the foot */
    if (z->npr >= MAXPROPS) return;
    z->pr[z->npr++] = (Prop){(u8)kind, (u8)(whash(tx, ty, 9) & 255), (short)(tx * TILE + 8), (short)(ty * TILE + 13)};
    for (int j = 0; j < bh; j++) for (int i = 0; i < bw; i++) {
        int x = tx - bw / 2 + i, y = ty - j;
        if (x >= 0 && y >= 0 && x < z->w && y < z->h) z->block[y * z->w + x] = 1;
    }
}
static int near_tile(Zone *z, int x, int y, int t, int r) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (tile_at(z, x + i, y + j) == t) return 1; return 0; }
static void zalloc(Zone *z, int w, int h) { free(z->t); free(z->block); free(z->reach); memset(z, 0, sizeof *z); z->w = w; z->h = h; z->past = T_ROCK; z->t = calloc((size_t)(w * h), 1); z->block = calloc((size_t)(w * h), 1); z->reach = calloc((size_t)(w * h), 1); }
static void zsolid(Zone *z) { for (int i = 0; i < z->w * z->h; i++) if (z->t[i] == T_WATER || z->t[i] == T_ROCK || z->t[i] == T_DROP) z->block[i] = 1; }

/* houses take the room they need: see homes.h */
static void whouse(Zone *z, int kind, int tx, int ty) { wprop(z, kind, tx, ty, kind == PR_INN ? 27 : kind == PR_SHOP ? 21 : 17, kind == PR_INN ? 15 : kind == PR_SHOP ? 13 : 11); }      /* as large as the rooms inside */
static void make_room(Zone *z);
static void grow_at(int zone, int *x, int *y);
static void gprop(Zone *z, int zone, int kind, int x, int y, int bw, int bh);
static void ghouse(Zone *z, int zone, int kind, int x, int y);
static void gblob(Zone *z, int zone, int x, int y, int rx, int ry, int t, u32 s);
#include "sights.h"
/* ---------- wide lands ----------
 * The lands are drawn on small charts and grow threefold when they are built.
 * What belongs together, a camp or a village, keeps its measure, or, with houses
 * in it, takes twice that: such a place moves as one, by its middle. Everything with a position goes through here. */
enum { GROWN = 3 };
enum { TOWN_X = 91, TOWN_Y = 90 };                      /* where one stands on first coming to Lanternrest */
static const short CHART[NZONES][2] = {{0, 0}, {162, 116}, {0, 0}, {255, 174}, {255, 126}, {186, 157}, {0, 0}, {0, 0}, {0, 0}};
static const struct { u8 zone; short x, y, r, k; } SITES[] = {
    {Z_FEN, 0, 59, 14, 1}, {Z_FEN, 161, 66, 8, 1}, {Z_FEN, 142, 11, 9, 1}, {Z_FEN, 93, 55, 7, 1}, {Z_FEN, 50, 98, 12, 2}, {Z_FEN, 142, 96, 11, 1}, {Z_FEN, 104, 22, 9, 1},
    {Z_DOWN, 0, 88, 8, 1}, {Z_DOWN, 206, 173, 9, 1}, {Z_DOWN, 232, 0, 9, 1}, {Z_DOWN, 82, 87, 17, 1}, {Z_DOWN, 180, 44, 27, 1}, {Z_DOWN, 215, 126, 14, 1}, {Z_DOWN, 46, 65, 12, 2}, {Z_DOWN, 66, 30, 24, 2}, {Z_DOWN, 160, 152, 16, 1}, {Z_DOWN, 230, 107, 13, 1},
    {Z_SHORE, 46, 0, 8, 1}, {Z_SHORE, 97, 52, 22, 2}, {Z_SHORE, 192, 72, 12, 1}, {Z_SHORE, 24, 62, 10, 1}, {Z_SHORE, 236, 37, 12, 2}, {Z_SHORE, 124, 21, 9, 1},
    {Z_FELL, 87, 156, 7, 1}, {Z_FELL, 87, 137, 10, 1}, {Z_FELL, 91, 78, 21, 2}, {Z_FELL, 142, 29, 15, 1}, {Z_FELL, 132, 52, 6, 1}, {Z_FELL, 33, 33, 12, 2}, {Z_FELL, 162, 69, 8, 1}, {Z_FELL, 142, 130, 12, 1},
};
static void grow_at(int zone, int *x, int *y) {
    if (!CHART[zone][0]) return;
    for (int i = 0; i < LEN(SITES); i++) if (SITES[i].zone == zone && abs(*x - SITES[i].x) <= SITES[i].r && abs(*y - SITES[i].y) <= SITES[i].r) {
        int a = SITES[i].x, b = SITES[i].y;           /* (what lies at the border stays at the border) */
        *x = (*x - a) * SITES[i].k + (a == CHART[zone][0] - 1 ? GROWN * CHART[zone][0] - 1 : GROWN * a); *y = (*y - b) * SITES[i].k + (b == CHART[zone][1] - 1 ? GROWN * CHART[zone][1] - 1 : GROWN * b);
        return;
    }
    *x *= GROWN; *y *= GROWN;
}
static void spread_out(void) {                          /* once: people and hidden places */
    static int done;
    if (done++) return;
    for (int i = 0; i < NNPCS; i++) { int x = NPCS[i].x, y = NPCS[i].y; grow_at(NPCS[i].zone, &x, &y); NPCS[i].x = (short)x; NPCS[i].y = (short)y; }
    for (int i = 0; i < NSIGHTS; i++) { int x = SIGHTS[i].x, y = SIGHTS[i].y; grow_at(SIGHTS[i].zone, &x, &y); SIGHTS[i].x = (short)x; SIGHTS[i].y = (short)y; }
}
/* the same as wprop, whouse, wblob and wring, by the chart. A blob in a place keeps its size as well. */
static int in_place(int zone, int x, int y) { for (int i = 0; i < LEN(SITES); i++) if (SITES[i].zone == zone && abs(x - SITES[i].x) <= SITES[i].r && abs(y - SITES[i].y) <= SITES[i].r) return SITES[i].k; return 0; }
static void gprop(Zone *z, int zone, int kind, int x, int y, int bw, int bh) { grow_at(zone, &x, &y); wprop(z, kind, x, y, bw, bh); }
static void ghouse(Zone *z, int zone, int kind, int x, int y) { grow_at(zone, &x, &y); whouse(z, kind, x, y); }
static void gblob(Zone *z, int zone, int x, int y, int rx, int ry, int t, u32 s) { int k = in_place(zone, x, y); if (!k) k = GROWN; grow_at(zone, &x, &y); wblob(z, x, y, rx * k, ry * k, t, s); }
/* A road through these spots: wide, with a verge where nothing is in the way. It winds in between, and meets the others exactly. */
static void groad(Zone *z, int zone, const u8 (*at)[2], int n, int w, u32 s) {
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i + 1 < n; i++) {
        int x0 = at[i][0], y0 = at[i][1], x1 = at[i + 1][0], y1 = at[i + 1][1];
        grow_at(zone, &x0, &y0); grow_at(zone, &x1, &y1);
        int l = abs(x1 - x0) > abs(y1 - y0) ? abs(x1 - x0) : abs(y1 - y0), ns = abs(y1 - y0) >= abs(x1 - x0), amp = l / 9 < 16 ? l / 9 : 16;
        for (int k = 0; k <= l; k++) {
            int e = k < l - k ? k : l - k, bend = l > 20 ? (wnoise(k + 3, 7 + i, 31, s) - 128) * amp / 128 * (e < 30 ? e : 30) / 30 : 0;
            int x = x0 + (x1 - x0) * k / (l ? l : 1) + (ns ? bend : 0), y = y0 + (y1 - y0) * k / (l ? l : 1) + (ns ? 0 : bend), r = w / 2;
            if (!pass) { int v = r + 5 + wnoise(x, y, 9, s + 5) / 40 + (z->past == T_DROP ? 5 : 0); for (int j = -v; j <= v; j++) for (int q = -v; q <= v; q++) if (j * j + q * q <= v * v && x + q >= 0 && y + j >= 0 && x + q < z->w && y + j < z->h) { int o = z->t[(y + j) * z->w + x + q]; if (o == T_ROCK || o == T_DROP) wset(z, x + q, y + j, T_GRASS); } continue; }
            for (int j = -r; j <= r; j++) for (int q = -r; q <= r; q++) { int o = tile_at(z, x + q, y + j); wset(z, x + q, y + j, o == T_WATER || o == T_BRIDGE ? T_BRIDGE : T_PATH); }
        }
    }
}
#define ROAD(z, zone, w, s, ...) do { static const u8 p_[][2] = {__VA_ARGS__}; groad(z, zone, p_, LEN(p_), w, s); } while (0)
/* Patches of meadow, rock or wood with a winding edge: noise, looked up a little beside where one stands */
static int patch(int x, int y, int size, u32 s) { return wnoise(x + (wnoise(x, y, 19, s + 700) - 128) / 7 + (wnoise(x, y, 7, s + 702) - 128) / 30 + 40, y + (wnoise(x, y, 21, s + 701) - 128) / 7 + (wnoise(x, y, 6, s + 703) - 128) / 30 + 40, size, s); }
/* The outline of a land: bays and headlands of all sizes, no straight side and no corner. How far inside it x, y lies, in tiles; less than 0 is outside. */
static int inland(const Zone *z, int x, int y, int bays, u32 s) {
    int ex = x < z->w - 1 - x ? x : z->w - 1 - x, ey = y < z->h - 1 - y ? y : z->h - 1 - y;
    int e = (int)((long long)ex * ey * 10 / ((ex + ey + 1) * 6)), lo = ex < ey ? ex : ey;      /* round in the corners */
    if (e > lo) e = lo;
    return e - 14 - wnoise(x, y, 74, s) * bays / 255 - wnoise(x, y, 27, s + 1) * bays / 1000 - wnoise(x, y, 8, s + 2) / 50;
}
/* Trees stand apart: at most one to a patch of six by six tiles, somewhere in its middle. Is it here? */
static int tree_spot(int x, int y, u32 s) { u32 h = whash((u32)(x / 6), (u32)(y / 6), s); return x % 6 == 1 + (int)(h % 4) && y % 6 == 1 + (int)((h >> 4) % 4); }
static u32 tree_luck(int x, int y, u32 s) { return whash((u32)(x / 6), (u32)(y / 6), s + 1) % 100; }
/* lamps on both sides of a road, not on it */
static void road_lamps(Zone *z, int x0, int x1, int step) {
    for (int x = x0, k = 0; x < x1; x += step, k++) for (int y = 4; y < z->h - 4; y++) if (tile_at(z, x, y) == T_PATH && tile_at(z, x, y + 3) == T_PATH) {
        int Y = y; while (tile_at(z, x, Y) == T_PATH && Y < z->h - 4) Y++;
        Y = k & 1 ? Y + 1 : y - 2;
        if (Y - y < 14 && !blocked(z, x, Y) && tile_at(z, x, Y) != T_PATH) wprop(z, PR_LAMP, x, Y, 0, 0);
        break;
    }
}

/* Lanternrest: three streets from west to east, three from north to south, and the square with the beacon where the middle ones cross */
static void make_town(Zone *z) {
    zalloc(z, 192, 152);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = x < y ? x : y, f = z->w - 1 - x < z->h - 1 - y ? z->w - 1 - x : z->h - 1 - y;
        if (f < e) e = f;
        z->t[y * z->w + x] = e < 7 + wnoise(x, y, 13, 11) / 45 ? T_ROCK : patch(x, y, 15, 12) > 176 ? T_MEADOW : T_GRASS;
    }
    enum { NORTH = 44, MAIN = 78, SOUTH = 113, WEST = 40, MID = 88, EAST = 140 };
    wrect(z, 16, NORTH, 160, 7, T_COBBLE); wrect(z, 16, SOUTH, 160, 7, T_COBBLE); wrect(z, 16, MAIN, 176, 8, T_COBBLE);
    wrect(z, WEST, NORTH, 7, 76, T_COBBLE); wrect(z, MID, 18, 8, 116, T_COBBLE); wrect(z, EAST, NORTH, 7, 76, T_COBBLE);
    wrect(z, 74, 66, 34, 32, T_COBBLE);                 /* the square */
    wblob(z, 126, 99, 9, 6, T_WATER, 13);               /* the pond in the green */
    /* houses along the streets, each with a path to its door, and a yard behind */
    static const u8 home[][3] = {{26, 41, PR_HOUSE}, {58, 41, PR_HOUSE}, {78, 41, PR_HOUSE}, {106, 41, PR_HOUSE}, {127, 41, PR_HOUSE}, {158, 41, PR_HOUSE}, {26, 75, PR_HOUSE}, {60, 75, PR_SHOP}, {123, 75, PR_INN},
                                 {26, 110, PR_HOUSE}, {58, 110, PR_HOUSE}, {78, 110, PR_HOUSE}, {158, 110, PR_HOUSE}};
    for (int i = 0; i < LEN(home); i++) wrect(z, home[i][0] - 2, home[i][1] + 1, 5, 2, T_PATH);
    wrect(z, 124, 105, 5, 8, T_PATH);
    zsolid(z);
    wprop(z, PR_BEACON, 91, 80, 7, 5);
    for (int i = 0; i < LEN(home); i++) whouse(z, home[i][2], home[i][0], home[i][1]);
    wprop(z, PR_WELL, 80, 92, 1, 1); wprop(z, PR_WAYSTONE, 103, 74, 1, 1);
    /* lamps in two straight rows along each street */
    for (int x = 20; x < 180; x += 16) for (int k = 0; k < 6; k++) { static const u8 row[6] = {NORTH - 1, NORTH + 7, MAIN - 1, MAIN + 8, SOUTH - 1, SOUTH + 7}; int y = row[k]; if (!blocked(z, x, y) && tile_at(z, x, y) != T_COBBLE && tile_at(z, x, y) != T_PATH) wprop(z, PR_LAMP, x, y, 0, 0); }
    for (int y = 24; y < 136; y += 12) for (int k = 0; k < 2; k++) if (!blocked(z, k ? MID + 8 : MID - 1, y) && tile_at(z, k ? MID + 8 : MID - 1, y) != T_COBBLE) wprop(z, PR_LAMP, k ? MID + 8 : MID - 1, y, 0, 0);
    static const u8 trees[][2] = {{54, 57}, {70, 56}, {104, 57}, {152, 90}, {168, 92}, {116, 90}, {136, 93}, {136, 104}, {115, 105}, {30, 58}, {20, 92}, {33, 93}, {56, 92}, {66, 129}, {80, 126}, {104, 126}, {122, 132}, {138, 126}, {30, 128}, {48, 134}, {156, 128}, {170, 134}, {40, 26}, {68, 25}, {118, 24}, {142, 25}, {172, 28}, {24, 24}};
    for (int i = 0; i < LEN(trees); i++) if (!blocked(z, trees[i][0], trees[i][1]) && tile_at(z, trees[i][0], trees[i][1]) != T_COBBLE) wprop(z, near_tile(z, trees[i][0], trees[i][1], T_WATER, 4) ? PR_WILLOW : PR_TREE, trees[i][0], trees[i][1], 1, 1);
    for (int i = 0; i < NSTALLS; i++) for (int k = -1; k < 2; k++) z->block[STALLS[i][1] * z->w + STALLS[i][0] + k] = 1;
    for (int x = 148; x < 179; x++) wprop(z, PR_FENCE, x, 57, 1, 1);
    for (int y = 58; y < 71; y++) { wprop(z, PR_FENCE, 148, y, 1, 1); wprop(z, PR_FENCE, 178, y, 1, 1); }
    wprop(z, PR_CRATE, 72, 74, 0, 0); wprop(z, PR_CRATE, 73, 73, 0, 0); wprop(z, PR_CRATE, 138, 74, 0, 0); wprop(z, PR_CRATE, 68, 108, 0, 0); wprop(z, PR_CRATE, 151, 59, 0, 0);
    for (int i = 0; i < LEN(home); i++) { int w = home[i][2] == PR_INN ? 13 : home[i][2] == PR_SHOP ? 10 : 8; for (int k = -w; k <= w; k++) if (abs(k) > 2 && !blocked(z, home[i][0] + k, home[i][1] + 1)) wprop(z, abs(k) == w ? PR_BUSH : PR_FLOWER, home[i][0] + k, home[i][1] + 1, 0, 0); }      /* a bed in front of each */
    for (int i = 0; i < 420; i++) {
        int x = 10 + whash(i, 1, 21) % 172, y = 10 + whash(i, 2, 21) % 132;
        if (!blocked(z, x, y) && (tile_at(z, x, y) == T_MEADOW || (tile_at(z, x, y) == T_GRASS && i % 3 == 0))) wprop(z, i % 5 ? PR_FLOWER : PR_BUSH, x, y, 0, 0);
    }
    int fx = 4, fy = 59; grow_at(Z_FEN, &fx, &fy);
    z->ex[z->nex++] = (Exit){191, 78, 1, 8, Z_FEN, (short)fx, (short)fy, 0};
}
static Exit gexit(int zone, int x, int y, int w, int h, int to, int tx, int ty) { grow_at(zone, &x, &y); grow_at(to, &tx, &ty); return (Exit){(short)x, (short)y, (short)w, (short)h, (u8)to, (short)tx, (short)ty, 0}; }
static void gspawns(Zone *z, const Spawn *sp, int n) { for (int i = 0; i < n; i++) { Spawn s = sp[i]; if (!is_great(s.mob)) { s.r = 12; } s.x *= GROWN; s.y *= GROWN; z->sp[z->nsp++] = s; } }
static void make_fen(Zone *z) {
    zalloc(z, 162 * GROWN, 116 * GROWN);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = inland(z, x, y, 34, 32), t = patch(x, y, 24, 31) > 150 ? T_MEADOW : T_GRASS;
        if (e < 0 || (patch(x, y, 29, 33) > 214 && e > 24)) t = T_ROCK;
        z->t[y * z->w + x] = (u8)t;
    }
    /* the river from the north, the mere in the south */
    for (int y = 0; y < 270; y++) { int x = 231 + (wnoise(y, 3, 47, 34) - 128) / 5; for (int k = 0; k < 9; k++) if (inland(z, x + k, y, 34, 32) >= -6) wset(z, x + k, y, T_WATER); }
    gblob(z, Z_FEN, 87, 90, 22, 13, T_WATER, 35); gblob(z, Z_FEN, 87, 87, 5, 2, T_GRASS, 36);
    gblob(z, Z_FEN, 35, 87, 9, 6, T_WATER, 37); gblob(z, Z_FEN, 128, 58, 9, 6, T_MUD, 38); gblob(z, Z_FEN, 113, 84, 8, 5, T_MUD, 39);
    sight_ground(z, Z_FEN);
    /* roads: the town gate, over the bridge, up to the Tollhouse, and side trails */
    ROAD(z, Z_FEN, 5, 40, {0, 59}, {12, 59}, {44, 57}, {58, 57}, {73, 55}, {93, 55}, {102, 55}, {119, 46}, {140, 29}, {142, 16}, {142, 12});
    ROAD(z, Z_FEN, 5, 41, {44, 57}, {38, 20}); ROAD(z, Z_FEN, 5, 42, {58, 57}, {55, 90}, {51, 99}); ROAD(z, Z_FEN, 5, 43, {102, 55}, {125, 90}, {142, 97});
    ROAD(z, Z_FEN, 5, 44, {119, 46}, {150, 62}, {161, 66}); ROAD(z, Z_FEN, 3, 45, {119, 46}, {104, 25});
    { int x = 142, y = 11; grow_at(Z_FEN, &x, &y); wrect(z, x - 12, y - 9, 25, 8, T_ROCK); wrect(z, x - 9, y - 1, 19, 14, T_PATH); wrect(z, x - 3, y - 3, 7, 3, T_PATH); }      /* the forecourt of the Tollhouse, and its door */
    make_room(z); zsolid(z);
    gprop(z, Z_FEN, PR_GATE, 142, 10, 0, 0);
    { int x = 142, y = 11; grow_at(Z_FEN, &x, &y); for (int k = 0; k < 6; k++) wprop(z, PR_PILLAR, x + (k & 1 ? 8 : -8), y + 1 + k / 2 * 5, 1, 1); }
    gprop(z, Z_FEN, PR_WAYSTONE, 12, 54, 1, 1); gprop(z, Z_FEN, PR_WAYSTONE, 96, 51, 1, 1); gprop(z, Z_FEN, PR_WAYSTONE, 137, 18, 1, 1);
    sight_props(z, Z_FEN);
    road_lamps(z, 20, 210, 30);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash(x, y, 47);
        if (blocked(z, x, y)) continue;
        if (t == T_PATH || t == T_BRIDGE || near_tile(z, x, y, T_PATH, 2) || near_tile(z, x, y, T_BRIDGE, 2)) continue;
        if (near_tile(z, x, y, T_WATER, 1)) { if (h % 4 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        if (t == T_MUD) { if (h % 90 == 0) wprop(z, PR_STONE, x, y, 0, 0); else if (h % 12 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        if (tree_spot(x, y, 48) && !in_place(Z_FEN, x / GROWN, y / GROWN)) {
            int wood = patch(x, y, 26, 48), wet = near_tile(z, x, y, T_WATER, 5);
            if ((int)tree_luck(x, y, 48) < (wet ? 22 : wood > 168 ? 62 : 5)) { wprop(z, wet ? PR_WILLOW : x > 260 && h & 3 ? PR_PINE : PR_TREE, x, y, 1, 1); continue; }
        }
        if (h % 700 == 1) wprop(z, PR_STONE, x, y, 0, 0);
        else if (h % 170 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
        else if (t == T_MEADOW && h % 22 == 3) wprop(z, PR_FLOWER, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){0, 174, 1, 7, Z_TOWN, 187, 82, 0};
    { int x = 142, y = 11; grow_at(Z_FEN, &x, &y); z->ex[z->nex++] = (Exit){(short)(x - 3), (short)(y - 3), 7, 2, Z_TOLL, 22, 118, 0}; }
    z->ex[z->nex++] = gexit(Z_FEN, 161, 63, 1, 7, Z_DOWN, 4, 88);
    static const Spawn sp[] = {{M_HOPPER, 23, 49, 10, 5}, {M_HOPPER, 26, 70, 12, 5}, {M_HOPPER, 44, 38, 12, 5}, {M_HOPPER, 49, 73, 10, 4}, {M_BEETLE, 36, 20, 10, 5}, {M_BEETLE, 64, 41, 10, 5}, {M_BEETLE, 62, 90, 12, 5},
                               {M_BEETLE, 46, 80, 7, 3}, {M_BOAR, 104, 41, 12, 5}, {M_BOAR, 122, 54, 12, 5}, {M_BOAR, 133, 41, 10, 4}, {M_WISP, 113, 81, 12, 5}, {M_WISP, 125, 96, 10, 4}, {M_WISP, 128, 61, 10, 3}, {M_THORNBACK, 150, 78, 3, 1},
                               {M_HOPPER, 22, 88, 10, 5}, {M_HOPPER, 66, 100, 9, 4}, {M_BEETLE, 62, 20, 10, 5}, {M_BOAR, 100, 34, 9, 4}, {M_BOAR, 146, 40, 9, 5}, {M_WISP, 98, 106, 9, 4}, {M_WISP, 144, 86, 8, 3}};
    gspawns(z, sp, LEN(sp));
}
/* The Sunken Tollhouse: a tax office built to last. Three by three great halls, and straight passages wide enough for carts. */
static void make_toll(Zone *z) {
    zalloc(z, 140, 126);
    wrect(z, 0, 0, z->w, z->h, T_ROCK);
    static const u8 rooms[][4] = {{8, 94, 28, 24}, {8, 58, 28, 24}, {52, 92, 30, 26}, {52, 54, 30, 26}, {98, 88, 34, 28}, {8, 20, 28, 26}, {52, 16, 30, 26}, {98, 56, 34, 20}, {96, 8, 38, 38}};
    static const u8 ways[][4] = {{17, 82, 10, 12}, {17, 46, 10, 12}, {36, 100, 16, 10}, {36, 64, 16, 10}, {36, 26, 16, 10}, {62, 80, 10, 12}, {62, 42, 10, 12}, {82, 98, 16, 10}, {82, 61, 16, 10}, {110, 76, 10, 12}, {110, 46, 10, 10}, {17, 118, 10, 8}};
    for (int i = 0; i < LEN(rooms); i++) wrect(z, rooms[i][0], rooms[i][1], rooms[i][2], rooms[i][3], T_CAVE);
    for (int i = 0; i < LEN(ways); i++) wrect(z, ways[i][0], ways[i][1], ways[i][2], ways[i][3], T_CAVE);
    wblob(z, 74, 112, 5, 3, T_WATER, 80); wblob(z, 124, 110, 5, 3, T_WATER, 81); wblob(z, 58, 21, 3, 3, T_WATER, 82);
    wrect(z, 103, 14, 24, 25, T_COBBLE); wrect(z, 20, 94, 4, 32, T_COBBLE);      /* the Warden's floor; and the way in, laid in stone */
    zsolid(z);
    for (int i = 0; i < LEN(rooms); i++) {              /* a pillar in each corner, well out of the way, and lights between them */
        int x0 = rooms[i][0] + 3, y0 = rooms[i][1] + 4, x1 = rooms[i][0] + rooms[i][2] - 4, y1 = rooms[i][1] + rooms[i][3] - 3;
        for (int k = 0; k < 4; k++) if (!blocked(z, k & 1 ? x1 : x0, k & 2 ? y1 : y0)) wprop(z, PR_PILLAR, k & 1 ? x1 : x0, k & 2 ? y1 : y0, 1, 1);
        for (int k = 0; k < 4; k++) { int x = k & 1 ? x1 - 5 : x0 + 5, y = k & 2 ? y1 + 2 : y0 - 3; if (!blocked(z, x, y)) wprop(z, PR_TORCH, x, y, 0, 0); }
    }
    static const u8 tor[][2] = {{17, 88}, {26, 88}, {17, 52}, {26, 52}, {62, 86}, {71, 86}, {62, 48}, {71, 48}, {110, 82}, {119, 82}, {110, 51}, {119, 51}, {44, 100}, {44, 64}, {44, 26}, {90, 98}, {90, 61}, {17, 121}, {26, 121}};
    for (int i = 0; i < LEN(tor); i++) wprop(z, PR_TORCH, tor[i][0], tor[i][1], 0, 0);
    wprop(z, PR_WAYSTONE, 29, 111, 1, 1); wprop(z, PR_WAYSTONE, 104, 71, 1, 1);
    for (int i = 0; i < 200; i++) {
        int x = 3 + whash(i, 1, 90) % 134, y = 3 + whash(i, 2, 90) % 120;
        if (!blocked(z, x, y) && tile_at(z, x, y) == T_CAVE && near_tile(z, x, y, T_ROCK, 3)) wprop(z, i % 3 ? PR_BONES : PR_CRATE, x, y, 0, 0);
    }
    int fx = 142, fy = 11; grow_at(Z_FEN, &fx, &fy);
    z->ex[z->nex++] = (Exit){17, 123, 10, 3, Z_FEN, (short)fx, (short)(fy + 5), 0};      /* just before the gate */
    static const Spawn sp[] = {{M_BAT, 22, 68, 9, 4}, {M_BAT, 67, 66, 10, 4}, {M_BONES, 67, 104, 9, 4}, {M_BONES, 114, 100, 11, 5}, {M_BAT, 22, 32, 9, 4}, {M_BONES, 67, 29, 9, 4}, {M_BONES, 116, 64, 10, 4}, {M_BAT, 100, 100, 6, 3}, {M_BONES, 44, 69, 5, 2}, {M_BAT, 44, 31, 5, 2}, {M_WARDEN, 115, 20, 1, 1}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
#include "halls.h"
#include "lands.h"
#include "rooms.h"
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
/* The groups the maps name are spread thin over lands this wide: round each of them a few more of its kind */
static void more_mobs(Zone *z, int zone) {
    static const signed char A[4][2] = {{-34, -20}, {30, -27}, {-24, 31}, {36, 22}};
    if (zone == Z_TOWN || indoors(zone)) return;
    for (int i = 0, n = z->nsp; i < n; i++) if (!is_great(z->sp[i].mob)) for (int k = 0; k < 4 && z->nsp < MAXSPAWNS; k++) {
        u32 h = whash((u32)i, (u32)k, 400 + (u32)zone);
        int x = z->sp[i].x + A[k][0] + (int)(h % 13) - 6, y = z->sp[i].y + A[k][1] + (int)(h >> 8) % 13 - 6, near_ = 0;
        if (x < 4 || y < 4 || x >= z->w - 4 || y >= z->h - 4 || !z->reach[y * z->w + x] || near_tile(z, x, y, T_PATH, 7)) continue;
        for (int j = 0; j < z->nsp && !near_; j++) near_ = abs(z->sp[j].x - x) + abs(z->sp[j].y - y) < 26;
        if (!near_) z->sp[z->nsp++] = (Spawn){z->sp[i].mob, (short)x, (short)y, 9, 4};
    }
}
static u32 fnv(u32 h, const void *p, size_t n) { const u8 *b = p; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static u32 vw_rules;                /* the fingerprint two devices compare */
static u32 story_print(u32 h);      /* sim.h */
static u32 errand_print(u32 h);
static u32 craft_print(u32 h);      /* craft.h */
/* what was put where nobody gets to, in a rock or a pond, comes to the nearest open ground */
static void on_ground(Zone *z) {
    for (int i = 0; i < z->nsp; i++) for (int r = 0; r < 40; r++) {
        int done = 0;
        for (int k = 0; k < 16 && !done; k++) {
            static const signed char C[16] = {10, 9, 7, 4, 0, -4, -7, -9, -10, -9, -7, -4, 0, 4, 7, 9};
            int x = z->sp[i].x + C[k] * r / 10, y = z->sp[i].y + C[(k + 4) & 15] * r / 10;
            if (x > 3 && y > 3 && x < z->w - 4 && y < z->h - 4 && z->reach[y * z->w + x] && z->reach[(y + 1) * z->w + x] && z->reach[y * z->w + x + 1]) { z->sp[i].x = (short)x; z->sp[i].y = (short)y; done = 1; }
        }
        if (done) break;
    }
}
static void make_worlds(void) {
    spread_out();
    make_town(&ZN[Z_TOWN]); make_fen(&ZN[Z_FEN]); make_toll(&ZN[Z_TOLL]); make_down(&ZN[Z_DOWN]); make_shore(&ZN[Z_SHORE]); make_fell(&ZN[Z_FELL]); rooms_find(); make_rooms(&ZN[Z_ROOMS]); make_quarry(&ZN[Z_QUARRY]); make_caves(&ZN[Z_CAVES]);
    static const short from[NZONES][2] = {{TOWN_X, TOWN_Y}, {4, 59}, {22, 112}, {4, 88}, {46, 5}, {87, 151}, {0, 0}, {77, 198}, {80, 196}};
    for (int i = 0; i < NZONES; i++) if (i != Z_ROOMS) {
        int x = from[i][0], y = from[i][1];
        grow_at(i, &x, &y); find_reach(&ZN[i], x, y);
        for (int k = 0; k < ZN[i].nex; k++) if (ZN[i].ex[k].to == i) find_reach(&ZN[i], ZN[i].ex[k].tx, ZN[i].ex[k].ty);      /* its other floors */
        on_ground(&ZN[i]); more_mobs(&ZN[i], i); }
    for (int k = 0; k < NROOMS; k++) find_reach(&ZN[Z_ROOMS], ROOMS[k].x + ROOMS[k].w / 2, ROOMS[k].y + ROOMS[k].h - 3);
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
    vw_rules = craft_print(errand_print(story_print(h)));
}
#endif
