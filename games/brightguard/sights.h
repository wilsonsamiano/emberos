/* Places worth the walk: they lie off the roads, nobody sends you there, and
 * finding one is remembered (Char.found, a bit each) and paid for. Order and
 * number are kept in saves: add only at the end. */
#ifndef VW_SIGHTS_H
#define VW_SIGHTS_H
typedef struct { u8 zone; short x, y; u8 lvl; const char *name, *line; } Sight;
static Sight SIGHTS[] = {
    {Z_FEN, 50, 98, 3, "The Ferryman's House", "A boat, a kettle, and nobody home. The kettle is still warm."},
    {Z_FEN, 142, 97, 7, "The Woodcutters' Camp", "They take one tree in ten, and plant two."},
    {Z_FEN, 104, 23, 6, "The Leaning Stones", "Each of them leans toward Lanternrest."},
    {Z_DOWN, 62, 30, 9, "Orchard Farm", "Straight rows, whitewashed gate. Take one, says the sign. Take two, says another."},
    {Z_DOWN, 160, 152, 11, "The Long Row", "Forty paces between two lines of stones. Nobody knows who walked here first."},
    {Z_DOWN, 230, 108, 10, "The Old Sheepfold", "The gate is tied with good new string."},
    {Z_SHORE, 24, 62, 12, "What's Left of the Patience", "All hands came home, it says on the board. All of them."},
    {Z_SHORE, 234, 37, 12, "Pinewatch", "Two houses, one well, and the best view of the sea there is."},
    {Z_SHORE, 124, 21, 12, "The Singing Circle", "When the wind is in the west, it holds one low note."},
    {Z_FELL, 33, 34, 13, "The Fishers' Hut", "A hole in the ice, a stool, and a line somebody is coming back for."},
    {Z_FELL, 162, 70, 14, "The Hearth in the Snow", "Four pillars and a fire. Whoever tends it leaves wood for the next one."},
    {Z_FELL, 142, 132, 13, "The Travellers' Shelter", "Names are cut into the tent pole. There is room for yours."},
};
#define NSIGHTS LEN(SIGHTS)
static inline int sight_xp(int i) { return 60 + SIGHTS[i].lvl * 25; }
static inline int sight_marks(int i) { return 30 + SIGHTS[i].lvl * 10; }
static void wring(Zone *z, int cx, int cy, int rx, int ry, int n, int kind, int open) {      /* a ring of standing things, open to the south or not */
    static const short C[16] = {256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98, 0, 98, 181, 237};
    for (int i = 0; i < n; i++) { int a = i * 16 / n; if (open && a == 4) continue; wprop(z, kind, cx + C[a & 15] * rx / 256, cy + C[(a + 12) & 15] * ry / 256, 1, 1); }
}
/* no rock right beside people, waystones and houses */
static void no_rock(Zone *z, int x, int y, int r) { for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (x + i > 3 && y + j > 3 && x + i < z->w - 4 && y + j < z->h - 4 && tile_at(z, x + i, y + j) == T_ROCK) wset(z, x + i, y + j, T_GRASS); }
/* the ground they stand on, and the trails there */
static void sight_ground(Zone *z, int zone) {
    for (int i = 0; i < NSIGHTS; i++) if (SIGHTS[i].zone == zone && i != 6) wblob(z, SIGHTS[i].x, SIGHTS[i].y, 27, 22, T_GRASS, 300 + (u32)i);
    static const u8 clear[][4] = {{Z_FEN, 12, 54, 3}, {Z_FEN, 96, 51, 3}, {Z_FEN, 137, 18, 2}, {Z_DOWN, 74, 83, 3}, {Z_DOWN, 168, 64, 3}, {Z_DOWN, 220, 125, 3}, {Z_DOWN, 172, 155, 3}, {Z_DOWN, 209, 118, 5}, {Z_DOWN, 88, 83, 6}, {Z_DOWN, 44, 62, 14},
        {Z_SHORE, 83, 46, 3}, {Z_SHORE, 186, 70, 3}, {Z_SHORE, 238, 40, 4}, {Z_SHORE, 96, 45, 14}, {Z_SHORE, 113, 46, 14}, {Z_FELL, 83, 136, 3}, {Z_FELL, 97, 74, 3}, {Z_FELL, 132, 52, 3}, {Z_FELL, 167, 71, 3}, {Z_FELL, 75, 73, 14}, {Z_FELL, 106, 78, 14}, {Z_FELL, 80, 87, 14}, {Z_FELL, 103, 68, 14}};
    for (int i = 0; i < LEN(clear); i++) if (clear[i][0] == zone) { int x = clear[i][1], y = clear[i][2]; grow_at(zone, &x, &y); no_rock(z, x, y, clear[i][3] + 3); }
    static const u8 trodden[][3] = {{Z_FEN, 12, 55}, {Z_FEN, 137, 19}, {Z_FEN, 96, 52}, {Z_DOWN, 74, 84}, {Z_DOWN, 168, 65}, {Z_DOWN, 220, 126}, {Z_DOWN, 220, 131}, {Z_DOWN, 172, 156}, {Z_SHORE, 83, 47}, {Z_SHORE, 186, 71}, {Z_SHORE, 238, 41}, {Z_FELL, 83, 137}, {Z_FELL, 132, 53}, {Z_FELL, 167, 72}, {Z_DOWN, 87, 87}, {Z_SHORE, 88, 49}, {Z_FELL, 82, 91}};
    for (int i = 0; i < LEN(trodden); i++) if (trodden[i][0] == zone) { int x = trodden[i][1], y = trodden[i][2]; grow_at(zone, &x, &y); wblob(z, x, y, 3, 2, T_PATH, 340 + (u32)i); }     /* bare ground where people stand: nothing grows in front of them */
    if (zone == Z_FELL) { gblob(z, Z_FELL, 27, 31, 6, 4, T_ICE, 331); gblob(z, Z_FELL, 26, 31, 2, 1, T_WATER, 332); }
}
static void sput(Zone *z, int zone, int kind, int x, int y, int solid) { grow_at(zone, &x, &y); if (kind == PR_CRATE || kind == PR_LAMP) solid = 0; if (!blocked(z, x, y)) wprop(z, kind, x, y, solid, solid); }
static void sight_props(Zone *z, int zone) {
    if (zone == Z_FEN) {
        ghouse(z, Z_FEN, PR_HOUSE, 47, 96); sput(z, Z_FEN, PR_LAMP, 53, 98, 1); sput(z, Z_FEN, PR_CRATE, 42, 98, 1); sput(z, Z_FEN, PR_CRATE, 41, 97, 1); sput(z, Z_FEN, PR_WELL, 54, 102, 1); gprop(z, Z_FEN, PR_BOAT, 48, 102, 3, 1);
        gprop(z, Z_FEN, PR_TENT, 138, 93, 5, 3); gprop(z, Z_FEN, PR_TENT, 146, 94, 5, 3); sput(z, Z_FEN, PR_TORCH, 142, 94, 1); sput(z, Z_FEN, PR_CRATE, 149, 96, 1); sput(z, Z_FEN, PR_CRATE, 135, 95, 1); sput(z, Z_FEN, PR_CRATE, 148, 99, 1);
        wring(z, 312, 64, 5, 4, 8, PR_MENHIR, 1);
    }
    if (zone == Z_DOWN) {
        ghouse(z, Z_DOWN, PR_HOUSE, 62, 27); sput(z, Z_DOWN, PR_WELL, 68, 29, 1); sput(z, Z_DOWN, PR_CRATE, 56, 28, 1); sput(z, Z_DOWN, PR_LAMP, 57, 31, 1);
        for (int j = 0; j < 3; j++) for (int i = 0; i < 4; i++) sput(z, Z_DOWN, PR_TREE, 71 + i * 5, 24 + j * 5, 1);
        for (int i = 0; i < 9; i++) { sput(z, Z_DOWN, PR_MENHIR, 148 + i * 3, 147, 1); sput(z, Z_DOWN, PR_MENHIR, 148 + i * 3, 156, 1); }
        for (int i = 0; i < 13; i++) { sput(z, Z_DOWN, PR_FENCE, 224 + i, 102, 1); if (i < 4 || i > 7) sput(z, Z_DOWN, PR_FENCE, 224 + i, 111, 1); }
        for (int j = 1; j < 9; j++) { sput(z, Z_DOWN, PR_FENCE, 224, 102 + j, 1); sput(z, Z_DOWN, PR_FENCE, 236, 102 + j, 1); }
        sput(z, Z_DOWN, PR_WELL, 233, 105, 1);
        gprop(z, Z_DOWN, PR_WAYSTONE, 172, 155, 1, 1);
    }
    if (zone == Z_SHORE) {
        gprop(z, Z_SHORE, PR_BOAT, 21, 60, 3, 1); gprop(z, Z_SHORE, PR_BOAT, 28, 64, 3, 1); sput(z, Z_SHORE, PR_CRATE, 25, 59, 1); sput(z, Z_SHORE, PR_CRATE, 19, 63, 1); sput(z, Z_SHORE, PR_CRATE, 31, 61, 1); sput(z, Z_SHORE, PR_PILLAR, 24, 58, 1);
        for (int i = 0; i < 7; i++) sput(z, Z_SHORE, PR_DRIFT, 17 + i * 3, 62 + (i * 5) % 4, 0);
        ghouse(z, Z_SHORE, PR_HOUSE, 229, 33); ghouse(z, Z_SHORE, PR_HOUSE, 241, 34); sput(z, Z_SHORE, PR_WELL, 235, 34, 1); sput(z, Z_SHORE, PR_LAMP, 234, 41, 1); sput(z, Z_SHORE, PR_CRATE, 247, 35, 1);
        wring(z, 372, 61, 6, 4, 8, PR_MENHIR, 1);
        gprop(z, Z_SHORE, PR_WAYSTONE, 238, 40, 1, 1);
    }
    if (zone == Z_FELL) {
        ghouse(z, Z_FELL, PR_HOUSE, 38, 30); sput(z, Z_FELL, PR_CRATE, 32, 31, 1); sput(z, Z_FELL, PR_LAMP, 33, 36, 1);
        static const signed char at[4][2] = {{-4, -3}, {4, -3}, {-4, 2}, {4, 2}};
        for (int i = 0; i < 4; i++) sput(z, Z_FELL, PR_PILLAR, 162 + at[i][0], 68 + at[i][1], 1);
        sput(z, Z_FELL, PR_TORCH, 162, 67, 1); sput(z, Z_FELL, PR_CRATE, 166, 66, 1);
        gprop(z, Z_FELL, PR_TENT, 138, 128, 5, 3); gprop(z, Z_FELL, PR_TENT, 147, 129, 5, 3); sput(z, Z_FELL, PR_TORCH, 142, 129, 1); sput(z, Z_FELL, PR_CRATE, 151, 131, 1);
        gprop(z, Z_FELL, PR_WAYSTONE, 167, 71, 1, 1);
    }
}
/* what lies within reach of x, y and hasn't been found, or -1 */
static int sight_near(int zone, float x, float y, u32 found) {
    for (int i = 0; i < NSIGHTS; i++) if (SIGHTS[i].zone == zone && !(found >> i & 1) && hypotf(SIGHTS[i].x * TILE + 8 - x, SIGHTS[i].y * TILE + 8 - y) < 90) return i;
    return -1;
}
#endif
