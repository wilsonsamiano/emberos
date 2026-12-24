/* The wide lands past Goldenfen, made for riding: Harrowdown, open grass and
 * old stones, and the Saltlight Shore, where the land ends. */
#ifndef VW_LANDS_H
#define VW_LANDS_H

static void wring(Zone *z, int cx, int cy, int rx, int ry, int n, int kind, int open) {      /* a ring of standing things, open to the south or not */
    static const short C[16] = {256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98, 0, 98, 181, 237};
    for (int i = 0; i < n; i++) { int a = i * 16 / n; if (open && a == 4) continue; wprop(z, kind, cx + C[a & 15] * rx / 256, cy + C[(a + 12) & 15] * ry / 256, 1, 1); }
}
static void make_down(Zone *z) {
    zalloc(z, 176, 120);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = x < y ? x : y, f = z->w - 1 - x < z->h - 1 - y ? z->w - 1 - x : z->h - 1 - y;
        if (f < e) e = f;
        int t = wnoise(x, y, 14, 131) > 118 ? T_MEADOW : T_GRASS;
        if (e < 3 + wnoise(x, y, 7, 132) / 60) t = T_ROCK;
        else if (wnoise(x, y, 13, 133) > 214 && e > 10) t = T_ROCK;       /* tors */
        z->t[y * z->w + x] = (u8)t;
    }
    /* the Harrow brook, from a tarn in the north, and dew ponds for the sheep */
    wblob(z, 80, 20, 12, 7, T_WATER, 134);
    for (int y = 24; y < 117; y++) { int x = 78 + (wnoise(y, 5, 17, 135) - 128) / 7; wrect(z, x, y, 3 + (y >> 4 & 1), 1, T_WATER); }
    wblob(z, 32, 90, 6, 4, T_WATER, 136); wblob(z, 136, 64, 5, 3, T_WATER, 137); wblob(z, 28, 26, 5, 4, T_WATER, 138);
    /* clear ground for the places that matter */
    wblob(z, 56, 60, 9, 6, T_GRASS, 139); wblob(z, 124, 30, 15, 11, T_GRASS, 140); wblob(z, 148, 88, 8, 6, T_GRASS, 141); wblob(z, 30, 46, 7, 5, T_GRASS, 142);
    /* the road, and what leaves it */
    wpath(z, 0, 60, 54, 60, 3, T_PATH, 143); wrect(z, 0, 59, 7, 5, T_PATH);
    wpath(z, 54, 60, 106, 66, 3, T_PATH, 144); wpath(z, 106, 66, 146, 88, 3, T_PATH, 145); wpath(z, 146, 88, 142, 119, 3, T_PATH, 146); wrect(z, 140, 113, 6, 7, T_PATH);
    wpath(z, 104, 66, 122, 40, 2, T_PATH, 147); wpath(z, 56, 60, 54, 98, 2, T_PATH, 148); wpath(z, 54, 97, 36, 98, 2, T_PATH, 149); wpath(z, 50, 60, 32, 48, 2, T_PATH, 150);
    wpath(z, 122, 41, 160, 16, 2, T_PATH, 195); wpath(z, 160, 16, 160, 0, 2, T_PATH, 196); wrect(z, 158, 0, 6, 5, T_PATH);       /* the swept road */
    wblob(z, 124, 30, 7, 5, T_COBBLE, 151); wpath(z, 122, 40, 123, 33, 2, T_PATH, 152);
    make_room(z); zsolid(z);
    wprop(z, PR_WAYSTONE, 51, 57, 1, 1); wprop(z, PR_WAYSTONE, 116, 44, 1, 1); wprop(z, PR_WAYSTONE, 152, 86, 1, 1);
    /* Maud's camp at the crossing, the mill, the shepherd's house */
    wprop(z, PR_TENT, 58, 56, 5, 3); wprop(z, PR_TENT, 64, 57, 5, 3); wprop(z, PR_LAMP, 61, 58, 1, 1); wprop(z, PR_LAMP, 52, 64, 1, 1); wprop(z, PR_CRATE, 56, 57, 1, 1); wprop(z, PR_CRATE, 61, 56, 1, 1); wprop(z, PR_CRATE, 66, 58, 1, 1); wprop(z, PR_WELL, 48, 65, 1, 1);
    wprop(z, PR_MILL, 144, 82, 5, 3); wprop(z, PR_CRATE, 147, 83, 1, 1); wprop(z, PR_LAMP, 150, 90, 1, 1); whouse(z, PR_HOUSE, 30, 43); wprop(z, PR_WELL, 35, 45, 1, 1);
    /* the circle, and the stones that walked away from it */
    wring(z, 124, 30, 10, 7, 16, PR_MENHIR, 1); wring(z, 124, 30, 4, 3, 4, PR_MENHIR, 0);
    static const u8 st[][2] = {{140, 40}, {146, 34}, {152, 27}, {100, 22}, {96, 28}, {110, 14}, {34, 78}, {40, 76}, {46, 79}, {22, 70}, {90, 92}, {96, 96}, {102, 92}, {160, 60}, {164, 66}, {158, 70}, {66, 40}, {70, 44}, {20, 102}, {118, 100}};
    for (int i = 0; i < LEN(st); i++) if (!blocked(z, st[i][0], st[i][1])) wprop(z, PR_MENHIR, st[i][0], st[i][1], 1, 1);
    for (int i = 0; i < 9; i++) { int x = 12 + i * 10 + (i > 4) * 8, y = 58 + (i & 1) * 7; if (!blocked(z, x, y) && tile_at(z, x, y) != T_PATH && tile_at(z, x, y) != T_BRIDGE) wprop(z, PR_LAMP, x, y, 1, 1); }
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 153);
        if (blocked(z, x, y) || t == T_COBBLE || abs(x - 124) + abs(y - 30) < 17 || near_tile(z, x, y, T_PATH, 1) || near_tile(z, x, y, T_BRIDGE, 1)) continue;
        if (near_tile(z, x, y, T_WATER, 1)) { if (h % 5 == 0) wprop(z, PR_REED, x, y, 0, 0); else if (h % 41 == 1) wprop(z, PR_WILLOW, x, y, 1, 1); continue; }
        int copse = wnoise(x, y, 10, 154);
        if (copse > 206 && h % 5 == 0) wprop(z, h & 64 ? PR_PINE : PR_TREE, x, y, 1, 1);        /* few trees, and those together */
        else if (h % 260 == 0) wprop(z, PR_TREE, x, y, 1, 1);
        else if (h % 130 == 1) wprop(z, PR_STONE, x, y, 1, 1);
        else if (h % 90 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
        else if (t == T_MEADOW && h % 26 == 3) wprop(z, PR_HEATHER, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){0, 58, 1, 7, Z_FEN, 107, 46};
    z->ex[z->nex++] = (Exit){140, 119, 6, 1, Z_SHORE, 32, 5};
    z->ex[z->nex++] = (Exit){157, 0, 7, 1, Z_FELL, 60, 102};
    static const Spawn sp[] = {{M_RAM, 22, 74, 9, 5}, {M_RAM, 40, 34, 9, 5}, {M_RAM, 46, 82, 8, 5}, {M_RAM, 66, 76, 7, 4}, {M_RAM, 20, 38, 8, 4}, {M_RAM, 62, 26, 8, 4},
                               {M_KITE, 98, 50, 8, 4}, {M_KITE, 100, 82, 9, 5}, {M_KITE, 60, 104, 8, 4}, {M_KITE, 126, 56, 8, 4}, {M_KITE, 156, 104, 7, 3},
                               {M_STONE, 104, 22, 7, 3}, {M_STONE, 148, 34, 8, 4}, {M_STONE, 120, 98, 8, 4}, {M_STONE, 162, 64, 6, 3}, {M_KING, 124, 30, 1, 1}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
static void make_shore(Zone *z) {
    zalloc(z, 176, 96);
    for (int x = 0; x < z->w; x++) {
        /* where the grass stops, and where the sand does */
        int grass = 40 + (wnoise(x, 3, 19, 171) - 128) / 9, sea = grass + 9 + wnoise(x, 9, 11, 172) / 28;
        if (x > 118 && x < 150) { int d = x < 134 ? x - 118 : 150 - x; grass += d; sea += d + (d > 8 ? 4 : d / 2); }       /* the headland */
        for (int y = 0; y < z->h; y++) {
            int side = x < z->w - 1 - x ? x : z->w - 1 - x, e = side < y ? side : y, t = wnoise(x, y, 8, 173) > 140 ? T_MEADOW : T_GRASS;
            if (y >= sea) t = T_WATER; else if (y >= grass + (wnoise(x, y, 5, 174) - 128) / 40) t = T_SAND;
            if (e < 3 + wnoise(x, y, 6, 175) / 60 && y < sea) t = T_ROCK;
            else if (t != T_WATER && t != T_SAND && wnoise(x, y, 11, 176) > 212 && e > 9) t = T_ROCK;
            z->t[y * z->w + x] = (u8)t;
        }
    }
    /* islands to look at, pools the tide leaves, a stream coming down */
    wblob(z, 28, 74, 6, 3, T_ROCK, 177); wblob(z, 100, 80, 8, 4, T_ROCK, 178); wblob(z, 164, 78, 4, 3, T_ROCK, 179);
    wblob(z, 44, 45, 3, 2, T_WATER, 180); wblob(z, 90, 45, 4, 2, T_WATER, 181); wblob(z, 160, 42, 3, 2, T_WATER, 182);
    for (int y = 4; y < 60; y++) { int x = 106 + (wnoise(y, 6, 13, 183) - 128) / 12; if (tile_at(z, x + 1, y) != T_WATER) wrect(z, x, y, 3, 1, T_WATER); }
    wblob(z, 60, 34, 8, 5, T_GRASS, 184); wblob(z, 134, 50, 6, 5, T_GRASS, 185);
    wpath(z, 31, 0, 32, 24, 3, T_PATH, 186); wrect(z, 29, 0, 7, 6, T_PATH); wpath(z, 32, 24, 62, 36, 3, T_PATH, 187); wpath(z, 62, 36, 102, 34, 3, T_PATH, 188); wpath(z, 102, 34, 133, 46, 3, T_PATH, 189);
    wpath(z, 62, 36, 66, 48, 2, T_PATH, 190); wpath(z, 133, 46, 134, 56, 2, T_PATH, 191); wpath(z, 118, 40, 160, 26, 2, T_PATH, 192);
    wrect(z, 65, 47, 3, 25, T_BRIDGE); wrect(z, 61, 69, 11, 3, T_BRIDGE);       /* the pier */
    for (int y = 47; y < 56; y++) if (tile_at(z, 64, y) == T_SAND && tile_at(z, 68, y) == T_SAND) wrect(z, 65, y, 3, 1, T_SAND);
    make_room(z); zsolid(z);
    wprop(z, PR_WAYSTONE, 57, 32, 1, 1); wprop(z, PR_WAYSTONE, 128, 48, 1, 1);
    whouse(z, PR_HOUSE, 66, 31); whouse(z, PR_HOUSE, 78, 32); wprop(z, PR_TENT, 54, 38, 5, 3); wprop(z, PR_CRATE, 69, 45, 1, 1); wprop(z, PR_CRATE, 70, 46, 1, 1); wprop(z, PR_CRATE, 57, 39, 1, 1); wprop(z, PR_WELL, 71, 38, 1, 1);
    wprop(z, PR_LIGHT, 135, 52, 5, 3);
    static const u8 bo[][2] = {{60, 47}, {74, 48}, {82, 49}, {26, 46}, {148, 52}}, la[][2] = {{60, 33}, {64, 42}, {80, 38}, {124, 40}, {130, 55}, {28, 12}, {36, 24}};
    for (int i = 0; i < LEN(bo); i++) if (!blocked(z, bo[i][0], bo[i][1]) && !blocked(z, bo[i][0] - 1, bo[i][1])) wprop(z, PR_BOAT, bo[i][0], bo[i][1], 3, 1);
    for (int i = 0; i < LEN(la); i++) if (!blocked(z, la[i][0], la[i][1]) && tile_at(z, la[i][0], la[i][1]) != T_PATH) wprop(z, PR_LAMP, la[i][0], la[i][1], 1, 1);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 193);
        if (blocked(z, x, y) || t == T_BRIDGE || near_tile(z, x, y, T_PATH, 1) || near_tile(z, x, y, T_BRIDGE, 1)) continue;
        if (t == T_SAND) { if (h % 70 == 0) wprop(z, PR_STONE, x, y, 1, 1); else if (h % 36 == 1) wprop(z, PR_DRIFT, x, y, 0, 0); continue; }
        if (near_tile(z, x, y, T_WATER, 1)) { if (h % 4 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        int wood = wnoise(x, y, 9, 194);
        if (wood > 168 && y < 34 && h % 6 == 0) wprop(z, PR_PINE, x, y, 1, 1);
        else if (h % 120 == 0) wprop(z, PR_PINE, x, y, 1, 1);
        else if (h % 100 == 1) wprop(z, PR_STONE, x, y, 1, 1);
        else if (h % 60 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
        else if (t == T_MEADOW && h % 16 == 3) wprop(z, PR_FLOWER, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){29, 0, 7, 1, Z_DOWN, 142, 115};
    static const Spawn sp[] = {{M_CRAB, 38, 46, 9, 5}, {M_CRAB, 92, 48, 9, 5}, {M_CRAB, 156, 48, 8, 5}, {M_CRAB, 134, 68, 7, 4}, {M_KITE, 48, 18, 8, 4}, {M_KITE, 90, 22, 8, 4},
                               {M_BELL, 18, 44, 7, 4}, {M_BELL, 146, 30, 8, 5}, {M_BELL, 126, 20, 8, 4}, {M_BELL, 162, 40, 7, 4}, {M_BELL, 94, 60, 6, 3}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
/* Stillwick and the hills round it, where it has not stopped snowing */
static void make_fell(Zone *z) {
    zalloc(z, 128, 108);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = x < y ? x : y, f = z->w - 1 - x < z->h - 1 - y ? z->w - 1 - x : z->h - 1 - y;
        if (f < e) e = f;
        int t = wnoise(x, y, 12, 201) > 150 ? T_MEADOW : T_GRASS;
        if (e < 4 + wnoise(x, y, 7, 202) / 50) t = T_ROCK;
        else if (wnoise(x, y, 12, 203) > 202 && e > 9) t = T_ROCK;
        z->t[y * z->w + x] = (u8)t;
    }
    /* the lake, frozen but for the middle, and a pool that never is */
    wblob(z, 28, 50, 14, 9, T_ICE, 204); wblob(z, 26, 50, 5, 3, T_WATER, 205); wblob(z, 104, 74, 8, 5, T_ICE, 206); wblob(z, 78, 64, 4, 2, T_WATER, 207);
    wblob(z, 63, 54, 13, 8, T_GRASS, 208); wblob(z, 98, 20, 13, 9, T_GRASS, 209); wblob(z, 34, 72, 8, 6, T_GRASS, 210); wblob(z, 88, 58, 7, 5, T_GRASS, 211); wblob(z, 60, 95, 6, 5, T_GRASS, 212);
    wpath(z, 60, 107, 60, 92, 3, T_PATH, 213); wrect(z, 58, 101, 6, 7, T_PATH); wpath(z, 60, 93, 62, 56, 2, T_PATH, 214); wblob(z, 62, 52, 6, 4, T_COBBLE, 215);
    wpath(z, 63, 55, 94, 38, 2, T_PATH, 216); wpath(z, 94, 38, 98, 27, 2, T_PATH, 217); wpath(z, 61, 55, 42, 52, 2, T_PATH, 218); wpath(z, 60, 78, 36, 72, 2, T_PATH, 219);
    wblob(z, 98, 20, 7, 5, T_ICE, 220);
    make_room(z); zsolid(z);
    wprop(z, PR_WAYSTONE, 57, 94, 1, 1); wprop(z, PR_WAYSTONE, 67, 51, 1, 1); wprop(z, PR_WAYSTONE, 91, 36, 1, 1);
    wprop(z, PR_BEACON, 62, 51, 5, 3);
    whouse(z, PR_HOUSE, 52, 50); whouse(z, PR_HOUSE, 73, 54); whouse(z, PR_HOUSE, 55, 60); whouse(z, PR_HOUSE, 71, 47); wprop(z, PR_WELL, 66, 59, 1, 1);
    wprop(z, PR_CRATE, 76, 56, 1, 1); wprop(z, PR_CRATE, 77, 55, 1, 1); wprop(z, PR_CRATE, 68, 55, 1, 1); wprop(z, PR_CRATE, 52, 62, 1, 1); wprop(z, PR_CRATE, 51, 61, 1, 1);
    static const u8 la[][2] = {{57, 55}, {66, 55}, {58, 88}, {64, 82}, {58, 74}, {64, 66}, {76, 50}, {46, 50}, {88, 44}};
    for (int i = 0; i < LEN(la); i++) if (!blocked(z, la[i][0], la[i][1]) && tile_at(z, la[i][0], la[i][1]) != T_PATH) wprop(z, PR_LAMP, la[i][0], la[i][1], 1, 1);
    wring(z, 98, 20, 9, 6, 16, PR_MENHIR, 1);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 221);
        if (blocked(z, x, y) || t == T_COBBLE || t == T_ICE || abs(x - 98) + abs(y - 20) < 14 || abs(x - 62) + abs(y - 53) < 11 || near_tile(z, x, y, T_PATH, 1)) continue;
        if (near_tile(z, x, y, T_WATER, 1) || near_tile(z, x, y, T_ICE, 1)) { if (h % 7 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        int wood = wnoise(x, y, 9, 222);
        if (wood > 156 && h % 7 == 0) wprop(z, PR_PINE, x, y, 1, 1);
        else if (h % 90 == 0) wprop(z, PR_PINE, x, y, 1, 1);
        else if (h % 110 == 1) wprop(z, PR_STONE, x, y, 1, 1);
        else if (h % 100 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){57, 107, 8, 1, Z_DOWN, 160, 5};
    static const Spawn sp[] = {{M_LAMPLESS, 34, 70, 7, 5}, {M_LAMPLESS, 88, 58, 7, 5}, {M_LAMPLESS, 38, 34, 7, 4}, {M_LAMPLESS, 84, 82, 7, 4},
                               {M_FOX, 44, 86, 7, 4}, {M_FOX, 104, 72, 8, 5}, {M_FOX, 22, 58, 7, 4}, {M_FOX, 74, 28, 8, 5}, {M_CREDITOR, 98, 20, 1, 1}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
#endif
