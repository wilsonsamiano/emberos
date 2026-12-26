/* Fishing, gathering, cooking and crafting: what there is to catch and pick,
 * and what can be made of it. The holder of the world decides what bites and
 * what is given (sim.h); casting, reeling and working at the bench are played
 * on each player's own device (work.h). */
#ifndef VW_CRAFT_H
#define VW_CRAFT_H
#include "world.h"

/* three trades, each with its own level, the same whatever job is worn */
enum { TR_FISH, TR_COOK, TR_MAKE, NTRADES };
#define TRADE_TOP 20
static const char *const TRADES[NTRADES] = {"Fishing", "Cooking", "Crafting"};
static inline int trade_need(int l) { return l * l / 2 + 3 * l; }             /* points for level l, in all */
static inline int trade_lvl(int pts) { int l = 0; while (l < TRADE_TOP && pts >= trade_need(l + 1)) l++; return l; }

/* ---------- waters and fish ---------- */
enum { WA_POND = 1, WA_RIVER = 2, WA_MERE = 4, WA_WEST = 8, WA_TOLL = 16, WA_BROOK = 32, WA_SEA = 64 };
typedef struct { u8 item, waters, night, lvl; float pull; int w0, w1, often; const char *where; } Fish;     /* w0, w1: how heavy, in tenths of a pound */
static const Fish FISH[] = {
    {I_DACE, WA_POND | WA_RIVER | WA_MERE | WA_WEST | WA_BROOK, 0, 0, 0.55f, 2, 9, 10, "Anywhere, but for the sea."},
    {I_PERCH, WA_RIVER | WA_WEST | WA_BROOK, 0, 1, 0.75f, 6, 30, 9, "The river in Goldenfen, and the small water west of it."},
    {I_CARP, WA_POND, 0, 2, 0.85f, 18, 90, 9, "The pond in Lanternrest."},
    {I_TENCH, WA_POND | WA_WEST | WA_MERE, 0, 4, 0.95f, 20, 76, 7, "Still water, in town or out."},
    {I_EEL, WA_RIVER | WA_MERE, 1, 6, 1.10f, 10, 66, 9, "Goldenfen, after dark."},
    {I_COD, WA_TOLL, 0, 7, 1.05f, 30, 130, 10, "The Sunken Tollhouse."},
    {I_PIKE, WA_RIVER, 0, 9, 1.30f, 60, 290, 6, "The river in Goldenfen."},
    {I_TROUT, WA_RIVER | WA_MERE | WA_BROOK, 1, 11, 1.25f, 20, 98, 6, "Goldenfen or the Harrow brook, by moonlight."},
    {I_LAMPREY, WA_TOLL, 0, 12, 1.40f, 16, 64, 6, "The Sunken Tollhouse, for a patient hand."},
    {I_KINGFISH, WA_MERE, 0, 15, 1.75f, 440, 1060, 2, "The south mere. Orla's grandmother saw it once."},
    {I_HERRING, WA_SEA, 0, 6, 0.90f, 3, 16, 12, "The Saltlight Shore, by the netful."},
    {I_SKATE, WA_SEA, 0, 11, 1.30f, 50, 320, 7, "Off the pier on the Saltlight Shore."},
    {I_SAILFISH, WA_SEA, 1, 14, 1.60f, 220, 900, 3, "The Saltlight Shore, when the light is lit."},
};
#define NFISH ((int)(sizeof FISH / sizeof *FISH))
#define JUNK 200                                         /* what bites that isn't a fish */
static inline int which_water(int zone, float x, float y) { return zone == Z_CAVES ? WA_SEA : zone == Z_TOWN ? WA_POND : zone == Z_TOLL ? WA_TOLL : zone == Z_DOWN || zone == Z_FELL || halls(zone) ? WA_BROOK : zone == Z_SHORE ? (y < 174 * TILE && x > 393 * TILE && x < 522 * TILE ? WA_BROOK : WA_SEA) : x < 192 * TILE ? WA_WEST : y > 219 * TILE ? WA_MERE : WA_RIVER; }
/* where a line cast from here would land: the way it faces first, then all round. dir: 0 down, 1 up, 2 left, 3 right */
static int cast_spot(const Zone *z, float x, float y, int dir, int *way, float *bx, float *by) {
    static const signed char D[4][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    for (int k = 0; k < 4; k++) {
        int d = k == 0 ? dir & 3 : k <= (dir & 3) ? k - 1 : k;
        for (int r = 20; r <= 52; r += 4) {
            float X = x + D[d][0] * r, Y = y + D[d][1] * r;
            int t = tile_at(z, (int)X / TILE, (int)Y / TILE);
            if (t == T_ROCK) break;
            if (t != T_WATER) continue;
            float X2 = X + D[d][0] * 14, Y2 = Y + D[d][1] * 14;       /* a little further out, if there is water */
            if (tile_at(z, (int)X2 / TILE, (int)Y2 / TILE) == T_WATER) { X = X2; Y = Y2; }
            *way = d; *bx = X; *by = Y;
            return 1;
        }
    }
    return 0;
}

/* ---------- what can be picked up on the way ---------- */
#define MAXSPOTS 760
typedef struct { u8 zone, item; short x, y; } Pick;
static Pick PICKS[MAXSPOTS];
static int npicks;
static void add_pick(int zone, int item, int tx, int ty) {
    const Zone *z = &ZN[zone];
    if (npicks >= MAXSPOTS || blocked(z, tx, ty) || !z->reach[ty * z->w + tx]) return;
    int t = tile_at(z, tx, ty);
    if (t == T_PATH || t == T_BRIDGE || (t == T_COBBLE && !halls(zone))) return;
    for (int i = 0; i < npicks; i++) if (PICKS[i].zone == zone && abs(PICKS[i].x / TILE - tx) + abs(PICKS[i].y / TILE - ty) < (zone == Z_TOWN || halls(zone) ? 5 : zone == Z_FEN ? 12 : 18)) return;
    PICKS[npicks++] = (Pick){(u8)zone, (u8)item, (short)(tx * TILE + 8), (short)(ty * TILE + 10)};
}
static void find_picks(void) {
    npicks = 0;
    for (int zone = 0; zone < NZONES; zone++) {
        const Zone *z = &ZN[zone];
        if (zone == Z_ROOMS) continue;
        int most = zone == Z_TOWN ? 6 : zone == Z_FEN ? 146 : zone == Z_TOLL ? 170 : zone == Z_DOWN ? 340 : zone == Z_SHORE ? 490 : zone == Z_FELL ? 640 : 640 + 40 * (zone - Z_ROOMS);
        for (int i = 0; i < 20000 && npicks < most; i++) {
            u32 h = whash((u32)i, (u32)zone, 71);
            int x = 2 + (int)(h % (u32)(z->w - 4)), y = 2 + (int)((h >> 9) % (u32)(z->h - 4));
            if (halls(zone)) { if (near_tile((Zone *)z, x, y, T_ROCK, 1)) add_pick(zone, i % 5 ? I_ORE : I_HERB, x, y); continue; }
            if (i % 3 == 0) { if (tile_at(z, x, y) == T_MEADOW) add_pick(zone, I_HERB, x, y); continue; }
            if (z->npr == 0) continue;
            const Prop *p = &z->pr[h % (u32)z->npr];     /* fallen wood lies by trees, ore shows by stones */
            int tx = p->x / TILE, ty = p->y / TILE + 1;
            if (p->kind == PR_TREE || p->kind == PR_PINE || p->kind == PR_WILLOW) { if (i % 3 == 1) add_pick(zone, I_TIMBER, tx, ty); }
            else if (p->kind == PR_DRIFT) add_pick(zone, I_TIMBER, tx, ty);
            else if (p->kind == PR_STONE || p->kind == PR_MENHIR) add_pick(zone, I_ORE, tx, ty);
        }
    }
}

/* ---------- recipes ---------- */
typedef struct { u8 out, n, trade, lvl; struct { u8 item, n; } mat[3]; } Recipe;
static const Recipe RECIPES[] = {
    {I_SKEWER, 1, TR_COOK, 0, {{I_DACE, 1}, {I_HERB, 1}}},
    {I_SOUP, 2, TR_COOK, 2, {{I_PERCH, 1}, {I_HERB, 2}}},
    {I_PIE, 2, TR_COOK, 5, {{I_CARP, 1}, {I_TENCH, 1}, {I_HERB, 1}}},
    {I_SMOKED, 2, TR_COOK, 8, {{I_EEL, 1}, {I_TIMBER, 2}}},
    {I_MOONLIT, 2, TR_COOK, 12, {{I_TROUT, 1}, {I_DUST, 1}, {I_HERB, 2}}},
    {I_FEAST, 6, TR_COOK, 16, {{I_KINGFISH, 1}, {I_PIKE, 1}, {I_HERB, 4}}},
    {I_DRAUGHT, 2, TR_MAKE, 0, {{I_HERB, 2}}},
    {I_KNOT, 1, TR_MAKE, 1, {{I_PELT, 2}, {I_TIMBER, 1}, {I_BOOT, 1}}},
    {I_TEA, 3, TR_MAKE, 3, {{I_HERB, 2}, {I_DUST, 1}}},
    {I_VEST, 1, TR_MAKE, 4, {{I_SHELL, 5}, {I_PELT, 3}, {I_ORE, 2}}},
    {I_ROD2, 1, TR_MAKE, 6, {{I_TIMBER, 4}, {I_ORE, 3}, {I_TUSK, 1}}},
    {I_DRAUGHT, 6, TR_MAKE, 7, {{I_COD, 1}, {I_HERB, 2}}},
    {I_EELCOAT, 1, TR_MAKE, 9, {{I_EEL, 3}, {I_PELT, 4}, {I_ORE, 3}}},
    {I_SWORD4, 1, TR_MAKE, 12, {{I_ORE, 8}, {I_COIN, 5}, {I_TUSK, 4}}},
    {I_KNIFE4, 1, TR_MAKE, 12, {{I_ORE, 8}, {I_COIN, 5}, {I_SHELL, 6}}},
    {I_STAFF4, 1, TR_MAKE, 12, {{I_TIMBER, 8}, {I_COIN, 5}, {I_DUST, 4}}},
    {I_WAND4, 1, TR_MAKE, 12, {{I_TIMBER, 5}, {I_COIN, 5}, {I_DUST, 7}}},
    {I_BOW4, 1, TR_MAKE, 12, {{I_TIMBER, 8}, {I_COIN, 5}, {I_TUSK, 3}}},
    {I_RAPIER4, 1, TR_MAKE, 12, {{I_ORE, 7}, {I_COIN, 5}, {I_DUST, 4}}},
    {I_NIGHTCOAT, 1, TR_MAKE, 14, {{I_LAMPREY, 2}, {I_PELT, 8}, {I_DUST, 6}}},
    {I_PASTY, 3, TR_COOK, 7, {{I_HERRING, 3}, {I_HERB, 3}}},
    {I_CHOWDER, 3, TR_COOK, 13, {{I_SKATE, 1}, {I_HERRING, 2}, {I_HERB, 3}}},
    {I_CLOAK, 1, TR_MAKE, 10, {{I_WOOL, 9}, {I_FEATHER, 5}, {I_EMBERSTONE, 2}}},
    {I_PEARLRING, 1, TR_MAKE, 11, {{I_PEARL, 4}, {I_LENS, 2}, {I_ORE, 3}}},
    {I_FURCOAT, 1, TR_MAKE, 13, {{I_FROSTFUR, 8}, {I_WICK, 5}, {I_WOOL, 6}}},
};
#define NRECIPES ((int)(sizeof RECIPES / sizeof *RECIPES))
static inline int bench_npc(int trade) { return trade == TR_COOK ? N_INN : N_SMITH; }      /* Orla's kitchen, Bram's workshop */
#define MEAL_TIME 900                                    /* seconds a meal lasts */

/* all of it is part of the rules two devices compare */
static u32 craft_print(u32 h) {
    char s[120];
    find_picks();
    for (int i = 0; i < NFISH; i++) { int n = snprintf(s, sizeof s, "%d %d %d %d %.2f %d %d %d", FISH[i].item, FISH[i].waters, FISH[i].night, FISH[i].lvl, FISH[i].pull, FISH[i].w0, FISH[i].w1, FISH[i].often); h = fnv(h, s, (size_t)n); }
    for (int i = 0; i < NRECIPES; i++) h = fnv(h, &RECIPES[i], sizeof RECIPES[i]);
    for (int i = 0; i < npicks; i++) { int n = snprintf(s, sizeof s, "%d %d %d %d", PICKS[i].zone, PICKS[i].item, PICKS[i].x, PICKS[i].y); h = fnv(h, s, (size_t)n); }
    return h;
}
#endif
