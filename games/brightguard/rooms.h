/* Inside the houses. Every house on the map can be walked into, and its room
 * is as large as the house is from outside. All rooms lie on one map of their
 * own, Z_ROOMS, each so far from the next that one is never seen from
 * another. Going in and out is stepping over the sill: door_way() says where
 * that comes out. */
#ifndef VW_ROOMS_H
#define VW_ROOMS_H

/* ---------- furniture ---------- */
/* Each piece is a few boxes. From above (art.h) and in third-person (solid.h) they are painted from this one list, so it is
 * the same piece in both. x, y: the middle of a box in pixels from the prop's foot, less y is further back; w, d: half its
 * width and depth; h0, h1: from how high to how high. In order from the back to the front and from below upwards. */
enum { BM_WOOD, BM_PLAIN, BM_STONE, BM_BOOKS, BM_JARS, BM_FIRE, BM_LEAF, BM_STEEL, BM_CLOTH };
typedef struct { u8 kind, vars, mat; float x, y, w, d, h0, h1; u32 col; } Bit;        /* vars: a bit for each variant that has it */
#define C3(r, g, b) (0xFF000000u | (u32)(r) << 16 | (u32)(g) << 8 | (u32)(b))
#define OAK C3(172, 122, 78)
#define DARK C3(120, 80, 56)
#define STONE C3(170, 164, 170)
#define IRON C3(96, 92, 112)
#define ALLV 15
static const Bit BITS[] = {
    /* tables: 0 laid for supper, 1 for work, 2 with a candle and a bowl, 3 with a map or a book open on it */
    {PR_TABLE, ALLV, BM_WOOD, -19, -23, 2, 2, 0, 15, DARK}, {PR_TABLE, ALLV, BM_WOOD, 19, -23, 2, 2, 0, 15, DARK}, {PR_TABLE, ALLV, BM_WOOD, -19, -4, 2, 2, 0, 15, DARK}, {PR_TABLE, ALLV, BM_WOOD, 19, -4, 2, 2, 0, 15, DARK},
    {PR_TABLE, ALLV, BM_WOOD, 0, -13, 23, 13, 15, 18, OAK},
    {PR_TABLE, 1, BM_PLAIN, -13, -16, 4, 4, 18, 19, C3(240, 232, 214)}, {PR_TABLE, 1, BM_PLAIN, 13, -10, 4, 4, 18, 19, C3(240, 232, 214)}, {PR_TABLE, 1, BM_CLOTH, 0, -14, 7, 4, 18, 23, C3(214, 158, 92)}, {PR_TABLE, 1, BM_STEEL, 10, -20, 2, 2, 18, 23, C3(196, 122, 84)}, {PR_TABLE, 1, BM_STEEL, -8, -7, 2, 2, 18, 22, C3(150, 176, 190)},
    {PR_TABLE, 2, BM_WOOD, -11, -15, 8, 5, 18, 21, C3(196, 150, 100)}, {PR_TABLE, 2, BM_STEEL, 4, -18, 5, 2, 18, 20, C3(190, 196, 210)}, {PR_TABLE, 2, BM_CLOTH, 14, -12, 5, 6, 18, 22, C3(120, 146, 176)}, {PR_TABLE, 2, BM_WOOD, 2, -7, 6, 1.5f, 18, 20, DARK},
    {PR_TABLE, 4, BM_PLAIN, -10, -15, 1.6f, 1.6f, 18, 26, C3(248, 240, 214)}, {PR_TABLE, 4, BM_FIRE, -10, -15, 1.4f, 1.4f, 26, 30, C3(255, 255, 255)}, {PR_TABLE, 4, BM_CLOTH, 7, -12, 6, 5, 18, 22, C3(150, 108, 74)}, {PR_TABLE, 4, BM_CLOTH, 7, -12, 4, 3.4f, 22, 25, C3(220, 96, 74)},
    {PR_TABLE, 8, BM_PLAIN, -2, -13, 13, 8, 18, 18.6f, C3(238, 224, 186)}, {PR_TABLE, 8, BM_PLAIN, 4, -14, 4, 3, 18.6f, 19, C3(146, 176, 150)}, {PR_TABLE, 8, BM_BOOKS, 17, -17, 4, 3.5f, 18, 24, C3(255, 255, 255)}, {PR_TABLE, 8, BM_STEEL, -17, -8, 1.6f, 1.6f, 18, 22, C3(60, 70, 110)},
    {PR_STOOL, ALLV, BM_WOOD, -4, -9, 1.2f, 1.2f, 0, 9, DARK}, {PR_STOOL, ALLV, BM_WOOD, 4, -9, 1.2f, 1.2f, 0, 9, DARK}, {PR_STOOL, ALLV, BM_WOOD, -4, -2, 1.2f, 1.2f, 0, 9, DARK}, {PR_STOOL, ALLV, BM_WOOD, 4, -2, 1.2f, 1.2f, 0, 9, DARK}, {PR_STOOL, ALLV, BM_WOOD, 0, -6, 6, 5.5f, 9, 11, OAK},
    /* a bed, its head to the wall, with the cover in one of four colours */
    {PR_BED, ALLV, BM_WOOD, -8, -44, 14, 2, 0, 24, DARK}, {PR_BED, ALLV, BM_WOOD, -8, -23, 13, 20, 0, 9, OAK}, {PR_BED, ALLV, BM_CLOTH, -8, -23, 12, 19, 9, 13, C3(240, 234, 220)}, {PR_BED, ALLV, BM_CLOTH, -8, -36, 9, 4.5f, 13, 17, C3(252, 248, 240)},
    {PR_BED, 1, BM_CLOTH, -8, -16, 12.6f, 13, 12, 15, C3(176, 74, 72)}, {PR_BED, 2, BM_CLOTH, -8, -16, 12.6f, 13, 12, 15, C3(82, 116, 160)}, {PR_BED, 4, BM_CLOTH, -8, -16, 12.6f, 13, 12, 15, C3(96, 140, 104)}, {PR_BED, 8, BM_CLOTH, -8, -16, 12.6f, 13, 12, 15, C3(208, 164, 84)},
    {PR_BED, ALLV, BM_WOOD, -8, -2, 14, 1.6f, 0, 14, DARK},
    /* shelves against the wall: 0 books, 1 jars and bottles, 2 tools and weapons, 3 rolls of cloth */
    {PR_SHELF, ALLV, BM_WOOD, 0, -10, 23, 6, 0, 62, C3(112, 74, 52)}, {PR_SHELF, 1, BM_BOOKS, 0, -3.8f, 21, 0.8f, 6, 58, C3(255, 255, 255)}, {PR_SHELF, 2, BM_JARS, 0, -3.8f, 21, 0.8f, 6, 58, C3(255, 255, 255)},
    {PR_SHELF, 4, BM_STEEL, -14, -3.6f, 1.4f, 0.8f, 10, 54, C3(206, 214, 228)}, {PR_SHELF, 4, BM_WOOD, -14, -3.4f, 5, 1, 16, 19, C3(196, 150, 76)}, {PR_SHELF, 4, BM_STEEL, -4, -3.6f, 1.2f, 0.8f, 14, 50, C3(190, 200, 214)}, {PR_SHELF, 4, BM_STEEL, -4, -3.2f, 5, 1, 42, 50, C3(170, 178, 196)}, {PR_SHELF, 4, BM_WOOD, 10, -3.6f, 9, 1, 16, 46, C3(150, 64, 60)}, {PR_SHELF, 4, BM_STEEL, 10, -2.8f, 3, 1, 28, 34, C3(236, 200, 110)},
    {PR_SHELF, 8, BM_CLOTH, 0, -3.8f, 20, 1.2f, 8, 16, C3(176, 84, 84)}, {PR_SHELF, 8, BM_CLOTH, 0, -3.8f, 20, 1.2f, 18, 26, C3(92, 128, 170)}, {PR_SHELF, 8, BM_CLOTH, 0, -3.8f, 20, 1.2f, 30, 38, C3(218, 178, 96)}, {PR_SHELF, 8, BM_CLOTH, 0, -3.8f, 20, 1.2f, 42, 50, C3(110, 150, 112)},
    /* a counter: 0 bottles, 1 cloth, 2 tools, 3 bread and cups. They stand side by side as one */
    {PR_COUNTER, ALLV, BM_WOOD, 0, -8, 24, 7, 0, 19, C3(150, 102, 66)}, {PR_COUNTER, ALLV, BM_WOOD, 0, -8, 24, 8, 19, 22, C3(196, 146, 96)},
    {PR_COUNTER, 1, BM_STEEL, -12, -9, 2.4f, 2.4f, 22, 31, C3(196, 88, 84)}, {PR_COUNTER, 1, BM_STEEL, -4, -10, 2.2f, 2.2f, 22, 29, C3(96, 160, 130)}, {PR_COUNTER, 1, BM_STEEL, 11, -9, 3, 3, 22, 28, C3(100, 134, 190)},
    {PR_COUNTER, 2, BM_CLOTH, -8, -9, 9, 4, 22, 27, C3(96, 128, 172)}, {PR_COUNTER, 2, BM_CLOTH, 12, -8, 6, 4, 22, 25, C3(206, 160, 84)},
    {PR_COUNTER, 4, BM_STEEL, -8, -9, 10, 1.6f, 22, 24, C3(206, 214, 228)}, {PR_COUNTER, 4, BM_WOOD, 12, -8, 3, 3, 22, 28, DARK},
    {PR_COUNTER, 8, BM_CLOTH, -10, -9, 6, 3.6f, 22, 27, C3(216, 160, 92)}, {PR_COUNTER, 8, BM_STEEL, 5, -9, 2.4f, 2.4f, 22, 28, C3(196, 122, 84)}, {PR_COUNTER, 8, BM_STEEL, 13, -7, 2.4f, 2.4f, 22, 28, C3(150, 176, 190)},
    /* a hearth, with its chimney up to the roof; 2 and 3 are the forge */
    {PR_HEARTH, ALLV, BM_STONE, 0, -15, 21, 8, 48, 116, STONE}, {PR_HEARTH, ALLV, BM_STONE, 0, -20, 33, 4, 0, 40, C3(78, 66, 72)}, {PR_HEARTH, ALLV, BM_STONE, -27, -13, 7, 12, 0, 40, STONE}, {PR_HEARTH, ALLV, BM_STONE, 27, -13, 7, 12, 0, 40, STONE},
    {PR_HEARTH, ALLV, BM_STONE, 0, -13, 20, 11, 0, 4, C3(110, 98, 100)}, {PR_HEARTH, ALLV, BM_WOOD, 0, -11, 11, 2.4f, 4, 8, DARK}, {PR_HEARTH, ALLV, BM_FIRE, 0, -13, 13, 0.8f, 6, 28, C3(255, 255, 255)},
    {PR_HEARTH, 3, BM_WOOD, 0, -12, 37, 14, 40, 46, DARK}, {PR_HEARTH, 12, BM_STONE, 0, -12, 36, 13, 40, 50, C3(130, 124, 134)}, {PR_HEARTH, 1, BM_STEEL, -20, -8, 3, 3, 46, 54, C3(214, 150, 90)}, {PR_HEARTH, 1, BM_PLAIN, 18, -8, 2, 2, 46, 56, C3(248, 240, 214)}, {PR_HEARTH, 2, BM_CLOTH, 6, -8, 5, 3, 46, 54, C3(96, 134, 170)},
    {PR_ANVIL, 5, BM_WOOD, 0, -7, 7, 6, 0, 11, DARK}, {PR_ANVIL, 5, BM_STEEL, 0, -7, 4, 3, 11, 17, C3(110, 110, 128)}, {PR_ANVIL, 5, BM_STEEL, 0, -7, 12, 4, 17, 23, C3(142, 144, 164)},
    {PR_ANVIL, 10, BM_WOOD, 0, -7, 9, 7, 0, 15, C3(140, 96, 62)}, {PR_ANVIL, 10, BM_PLAIN, 0, -7, 7.6f, 5.6f, 15, 15.6f, C3(86, 134, 170)},       /* the trough beside it */
    {PR_CHEST, ALLV, BM_WOOD, 0, -8, 13, 7, 0, 11, C3(150, 98, 62)}, {PR_CHEST, ALLV, BM_WOOD, 0, -8, 13.4f, 7.4f, 11, 17, C3(172, 116, 72)}, {PR_CHEST, ALLV, BM_STEEL, 0, -0.6f, 2, 0.6f, 7, 13, C3(236, 200, 110)},
    {PR_PLANT, ALLV, BM_PLAIN, 0, -6, 5, 5, 0, 11, C3(190, 104, 78)}, {PR_PLANT, ALLV, BM_LEAF, 0, -6, 9, 9, 10, 30, C3(255, 255, 255)},
    {PR_STAIRS, ALLV, BM_WOOD, 0, -42, 22, 5, 0, 72, OAK}, {PR_STAIRS, ALLV, BM_WOOD, 0, -33, 22, 5, 0, 58, OAK}, {PR_STAIRS, ALLV, BM_WOOD, 0, -24, 22, 5, 0, 44, OAK}, {PR_STAIRS, ALLV, BM_WOOD, 0, -15, 22, 5, 0, 30, OAK}, {PR_STAIRS, ALLV, BM_WOOD, 0, -6, 22, 5, 0, 15, OAK},
    {PR_CANDLE, ALLV, BM_STEEL, 0, -5, 5, 4, 0, 2, IRON}, {PR_CANDLE, ALLV, BM_STEEL, 0, -5, 1, 1, 2, 38, IRON}, {PR_CANDLE, ALLV, BM_STEEL, 0, -5, 8, 1.4f, 38, 40, IRON}, {PR_CANDLE, ALLV, BM_PLAIN, -6.4f, -5, 1.4f, 1.4f, 40, 47, C3(248, 240, 214)}, {PR_CANDLE, ALLV, BM_PLAIN, 0, -5, 1.4f, 1.4f, 40, 49, C3(248, 240, 214)}, {PR_CANDLE, ALLV, BM_PLAIN, 6.4f, -5, 1.4f, 1.4f, 40, 47, C3(248, 240, 214)},
    {PR_CANDLE, ALLV, BM_FIRE, -6.4f, -5, 1.2f, 1.2f, 47, 51, C3(255, 255, 255)}, {PR_CANDLE, ALLV, BM_FIRE, 0, -5, 1.2f, 1.2f, 49, 53, C3(255, 255, 255)}, {PR_CANDLE, ALLV, BM_FIRE, 6.4f, -5, 1.2f, 1.2f, 47, 51, C3(255, 255, 255)},
};
#undef OAK
#undef DARK
#undef STONE
#undef IRON
#undef ALLV
static inline int is_furniture(int kind) { return kind >= PR_TABLE && kind <= PR_CANDLE; }

/* ---------- plans ---------- */
/* A letter is the foot of a piece, one row to a tile, the wall to the north above the first row and the door in the middle of the
 * last. Nothing stands on the way in. */
static const struct { char c; u8 kind, var, bw, bh; } PIECE[] = {
    {'a', PR_TABLE, 0, 3, 2}, {'b', PR_TABLE, 1, 3, 2}, {'c', PR_TABLE, 2, 3, 2}, {'d', PR_TABLE, 3, 3, 2}, {'s', PR_STOOL, 0, 0, 0}, {'e', PR_BED, 0, 2, 3},
    {'B', PR_SHELF, 0, 3, 1}, {'J', PR_SHELF, 1, 3, 1}, {'W', PR_SHELF, 2, 3, 1}, {'C', PR_SHELF, 3, 3, 1}, {'K', PR_COUNTER, 0, 3, 1}, {'L', PR_COUNTER, 1, 3, 1}, {'M', PR_COUNTER, 2, 3, 1}, {'N', PR_COUNTER, 3, 3, 1},
    {'H', PR_HEARTH, 0, 5, 2}, {'I', PR_HEARTH, 1, 5, 2}, {'F', PR_HEARTH, 2, 5, 2}, {'A', PR_ANVIL, 0, 1, 1}, {'T', PR_ANVIL, 1, 1, 1}, {'h', PR_CHEST, 0, 1, 1}, {'p', PR_PLANT, 0, 1, 1}, {'S', PR_STAIRS, 0, 3, 3}, {'i', PR_CANDLE, 0, 1, 1}, {'x', PR_CRATE, 0, 1, 1}, {'y', PR_CRATE, 1, 1, 1},
};
enum { PL_FAMILY, PL_CRAFT, PL_STUDY, PL_STORE, PL_HALL, PL_SHORE, PL_SMITHY, PL_INN, NPLANS };
typedef struct { u8 w, h, rug[4]; const char *row[15]; } Plan;     /* rug: x, y, width, height */
static const Plan PLANS[NPLANS] = {
    [PL_FAMILY] = {17, 11, {3, 5, 5, 3}, {
        ".J...............",
        "........H......i.",
        ".................",
        "..............se.",
        ".................",
        "...1.............",
        "..........s...s..",
        "............a....",
        ".h.........s.s...",
        ".................",
        ".p............p.."}},
    [PL_CRAFT] = {17, 11, {6, 4, 5, 3}, {
        ".C...C......B....",
        "................p",
        ".................",
        "..............e..",
        "..b.....1........",
        "....s............",
        ".................",
        "..b...........c..",
        "....s.......s...s",
        "y................",
        "xy............i.."}},
    [PL_STUDY] = {17, 11, {5, 2, 7, 3}, {
        "p.B...B...B...B.p",
        ".................",
        "........1........",
        "............2....",
        "...s.........s...",
        "...d.........d...",
        "...s.........s...",
        ".................",
        "...d.........d...",
        "i..s.........s..i",
        "................."}},
    [PL_STORE] = {17, 11, {5, 6, 7, 3}, {
        ".J...C...J...C...",
        ".................",
        "........1.......y",
        "p...K..L..K......",
        ".................",
        "..............2..",
        ".b...............",
        ".................",
        "...............h.",
        "x................",
        "yx.............p."}},
    [PL_HALL] = {17, 11, {5, 6, 7, 3}, {
        ".................",
        "..W.....I.....B..",
        ".................",
        ".................",
        ".s.............s.",
        "..a.....1.....d..",
        ".s.s.........s.s.",
        ".................",
        "..e...........e..",
        ".................",
        "h...............h"}},
    [PL_SHORE] = {17, 11, {9, 5, 5, 3}, {
        "............J....",
        "...H............p",
        ".................",
        ".................",
        "...........1.....",
        "..s.s............",
        "...a.............",
        "..s.s..........e.",
        ".................",
        "xy.............h.",
        "y................"}},
    [PL_SMITHY] = {21, 13, {8, 9, 5, 2}, {
        ".......W...W......J..",
        "..F..................",
        ".....................",
        "..........1..........",
        "..T...M..M..M..M.....",
        "...A.................",
        ".....2...............",
        ".................b...",
        ".................s...",
        ".xy.................h",
        "x...................y",
        "...................xy",
        "p...................p"}},
    [PL_INN] = {27, 15, {9, 6, 9, 5}, {
        ".J...J.....................",
        ".............H......B...B..",
        ".1........................S",
        "N..N..N....................",
        "...........................",
        "...........................",
        "..............s.......s....",
        "p..s...s..............a....",
        "....a...............s...s..",
        "..s...s..............2.....",
        "......................s....",
        "...s..................d....",
        "....c..s............s...s..",
        "..s........................",
        "i.p.....................p.i"}},
};

/* ---------- which room belongs to which house ---------- */
/* In the order the houses stand in their lands' lists (rooms_find; reach.c checks it). who: whoever is at home. */
typedef struct { u8 zone, plan, flip, who[2]; const char *name; } House;
#define NOBODY 255
static const House HOMES[] = {
    {Z_TOWN, PL_CRAFT, 0, {N_NESSA, NOBODY}, "The Weaver's House"}, {Z_TOWN, PL_FAMILY, 0, {N_NELL, NOBODY}, "Tarrant's Bakery"}, {Z_TOWN, PL_HALL, 0, {N_IDONY, NOBODY}, "The Lamplighters' House"},
    {Z_TOWN, PL_STUDY, 0, {N_PERRIN, NOBODY}, "The Schoolroom"}, {Z_TOWN, PL_FAMILY, 1, {N_SELA, NOBODY}, "The Healer's House"}, {Z_TOWN, PL_SHORE, 0, {N_GAR, NOBODY}, "The Angler's House"},
    {Z_TOWN, PL_CRAFT, 1, {N_DUNSTAN, NOBODY}, "The Cooper's House"}, {Z_TOWN, PL_SMITHY, 0, {N_SMITH, N_TOBIN}, "Bram's Smithy"}, {Z_TOWN, PL_INN, 0, {N_INN, N_FENNA}, "The Lanternrest Inn"},
    {Z_TOWN, PL_SHORE, 1, {N_BRIONY, NOBODY}, "The Garden House"}, {Z_TOWN, PL_STORE, 0, {N_PEDLAR, N_ODILE}, "Pell's Store"}, {Z_TOWN, PL_STUDY, 0, {N_TAM, N_MARGET}, "Old Tam's House"}, {Z_TOWN, PL_HALL, 1, {N_RUFUS, NOBODY}, "The Watch House"},
    {Z_FEN, PL_SHORE, 0, {N_OSRIC, NOBODY}, "The Ferryman's House"},
    {Z_DOWN, PL_FAMILY, 1, {N_TILDA, NOBODY}, "Orchard Farm"}, {Z_DOWN, PL_SHORE, 1, {N_WAT, NOBODY}, "The Shepherd's House"},
    {Z_SHORE, PL_CRAFT, 0, {N_ALDER, NOBODY}, "The Carver's House"}, {Z_SHORE, PL_FAMILY, 0, {N_THEA, NOBODY}, "Pinewatch"},
    {Z_SHORE, PL_CRAFT, 1, {N_COLM, NOBODY}, "The Net House"}, {Z_SHORE, PL_FAMILY, 1, {N_MORWEN, NOBODY}, "The Pearl Diver's House"}, {Z_SHORE, PL_HALL, 0, {N_BRAN, NOBODY}, "The Harbour House"},
    {Z_FELL, PL_SHORE, 0, {N_PETRA, NOBODY}, "The Fishers' Hut"}, {Z_FELL, PL_FAMILY, 0, {N_HOB, NOBODY}, "Hob's Kitchen"}, {Z_FELL, PL_HALL, 1, {N_EVANDER, NOBODY}, "The Riders' House"},
    {Z_FELL, PL_STORE, 1, {N_JOSS, NOBODY}, "Joss's Store"}, {Z_FELL, PL_CRAFT, 0, {N_MERCY, NOBODY}, "Mercy's House"},
};
#define NROOMS LEN(HOMES)
typedef struct { int zone, hx, hy, kind, x, y, w, h; } Room;       /* where its door is outside, and where it lies on the map of rooms, in tiles */
static Room ROOMS[NROOMS];
enum { ROOM_W = 44, ROOM_H = 36, ROOM_X = 9, ROOM_Y = 13, ROOM_COLS = 6 };

/* the room at this spot of the map of rooms, in tiles; -1 between them */
static inline int room_at(int tx, int ty) { int c = tx / ROOM_W, r = ty / ROOM_H, k = r * ROOM_COLS + c; return tx < 0 || ty < 0 || c >= ROOM_COLS || k >= NROOMS ? -1 : k; }
static int house_kind(int kind) { return kind == PR_HOUSE || kind == PR_SHOP || kind == PR_INN; }
static void rooms_find(void) {
    int n = 0;
    for (int zone = 0; zone < Z_ROOMS; zone++) for (int i = 0; i < ZN[zone].npr; i++) {
        const Prop *p = &ZN[zone].pr[i];
        if (!house_kind(p->kind) || n >= NROOMS) continue;
        const Plan *q = &PLANS[HOMES[n].plan];
        ROOMS[n] = (Room){zone, p->x / TILE, p->y / TILE, p->kind, n % ROOM_COLS * ROOM_W + ROOM_X, n / ROOM_COLS * ROOM_H + ROOM_Y, q->w, q->h};
        n++;
    }
    for (int k = 0; k < n; k++) for (int i = -1; i <= 1; i++) ZN[ROOMS[k].zone].block[ROOMS[k].hy * ZN[ROOMS[k].zone].w + ROOMS[k].hx + i] = 0;       /* the way in */
}
static void make_rooms(Zone *z) {
    zalloc(z, ROOM_COLS * ROOM_W + 4, (NROOMS + ROOM_COLS - 1) / ROOM_COLS * ROOM_H + 4);
    wrect(z, 0, 0, z->w, z->h, T_ROCK);
    for (int k = 0; k < NROOMS; k++) {
        const Room *r = &ROOMS[k]; const Plan *q = &PLANS[HOMES[k].plan];
        wrect(z, r->x, r->y, r->w, r->h, T_FLOOR); wrect(z, r->x + r->w / 2 - 1, r->y + r->h, 3, 2, T_FLOOR);
        wrect(z, HOMES[k].flip ? r->x + r->w - q->rug[0] - q->rug[2] : r->x + q->rug[0], r->y + q->rug[1], q->rug[2], q->rug[3], T_RUG);
    }
    zsolid(z);
    for (int k = 0; k < NROOMS; k++) {
        const Room *r = &ROOMS[k]; const Plan *q = &PLANS[HOMES[k].plan];
        for (int y = 0; y < q->h; y++) for (int x = 0; x < q->w; x++) {
            char c = q->row[y][x];
            int X = r->x + (HOMES[k].flip ? q->w - 1 - x : x), Y = r->y + y;
            if (c == '1' || c == '2') { int n = HOMES[k].who[c - '1']; if (n != NOBODY) { NPCS[n].x = (short)X; NPCS[n].y = (short)Y; } }
            else for (int i = 0; i < LEN(PIECE); i++) if (PIECE[i].c == c && z->npr < MAXPROPS) {
                if (HOMES[k].flip && PIECE[i].bw == 2) X++;
                wprop(z, PIECE[i].kind, X, Y, PIECE[i].bw, PIECE[i].bh);
                z->pr[z->npr - 1].var = (u8)(PIECE[i].kind == PR_BED || PIECE[i].kind == PR_PLANT ? k + x : PIECE[i].var);
            }
        }
    }
}
/* Whoever stands on this tile is in a door: where does it lead? In, one looks into the room; out, one stands before the house. */
static int door_way(int zone, int tx, int ty, int *to, float *X, float *Y) {
    if (zone == Z_ROOMS) {
        int k = room_at(tx, ty);
        if (k < 0 || ty < ROOMS[k].y + ROOMS[k].h + 1) return 0;
        *to = ROOMS[k].zone; *X = ROOMS[k].hx * TILE + 8; *Y = (ROOMS[k].hy + 2) * TILE + 8;
        find_ground(&ZN[*to], X, Y);
        return 1;
    }
    for (int k = 0; k < NROOMS; k++) if (ROOMS[k].zone == zone && ROOMS[k].hy == ty && abs(ROOMS[k].hx - tx) <= 1) {
        *to = Z_ROOMS; *X = (ROOMS[k].x + ROOMS[k].w / 2) * TILE + 8; *Y = (ROOMS[k].y + ROOMS[k].h - 2) * TILE + 8;
        return 1;
    }
    return 0;
}
/* the way out of the room x, y is in, in pixels */
static inline void room_exit(int k, float *x, float *y) { *x = (ROOMS[k].x + ROOMS[k].w / 2) * TILE + 8; *y = (ROOMS[k].y + ROOMS[k].h) * TILE + 8; }
#endif
