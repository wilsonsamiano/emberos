/* The wide lands past Goldenfen, made for riding: Harrowdown, open grass and
 * old stones, and the Saltlight Shore, where the land ends. */
#ifndef VW_LANDS_H
#define VW_LANDS_H

static void make_down(Zone *z) {
    zalloc(z, 255, 174);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = x < y ? x : y, f = z->w - 1 - x < z->h - 1 - y ? z->w - 1 - x : z->h - 1 - y;
        if (f < e) e = f;
        int t = wnoise(x, y, 14, 131) > 118 ? T_MEADOW : T_GRASS;
        if (e < 3 + wnoise(x, y, 7, 132) / 60) t = T_ROCK;
        else if (wnoise(x, y, 13, 133) > 214 && e > 10) t = T_ROCK;       /* tors */
        z->t[y * z->w + x] = (u8)t;
    }
    /* the Harrow brook, from a tarn in the north, and dew ponds for the sheep */
    wblob(z, 116, 29, 17, 10, T_WATER, 134);
    for (int y = 35; y < 171; y++) { int x = 113 + (wnoise(y, 5, 17, 135) - 128) / 7; wrect(z, x, y, 3 + (y >> 4 & 1), 1, T_WATER); }
    wblob(z, 46, 131, 9, 6, T_WATER, 136); wblob(z, 197, 93, 7, 4, T_WATER, 137); wblob(z, 41, 38, 7, 6, T_WATER, 138);
    /* clear ground for the places that matter */
    wblob(z, 81, 87, 13, 9, T_GRASS, 139); wblob(z, 180, 44, 22, 16, T_GRASS, 140); wblob(z, 215, 128, 12, 9, T_GRASS, 141); wblob(z, 44, 67, 10, 7, T_GRASS, 142);
    /* the road, and what leaves it */
    wpath(z, 0, 87, 78, 87, 3, T_PATH, 143); wrect(z, 0, 86, 7, 5, T_PATH);
    wpath(z, 78, 87, 154, 96, 3, T_PATH, 144); wpath(z, 154, 96, 212, 128, 3, T_PATH, 145); wpath(z, 212, 128, 206, 173, 3, T_PATH, 146); wrect(z, 204, 167, 6, 7, T_PATH);
    wpath(z, 151, 96, 177, 58, 3, T_PATH, 147); wpath(z, 81, 87, 78, 142, 3, T_PATH, 148); wpath(z, 78, 141, 52, 142, 3, T_PATH, 149); wpath(z, 73, 87, 46, 70, 3, T_PATH, 150);
    wpath(z, 177, 59, 232, 23, 3, T_PATH, 195); wpath(z, 232, 23, 232, 0, 3, T_PATH, 196); wrect(z, 230, 0, 6, 5, T_PATH);       /* the swept road */
    wblob(z, 180, 44, 10, 7, T_COBBLE, 151); wpath(z, 177, 58, 178, 48, 3, T_PATH, 152);
    sight_ground(z, Z_DOWN); make_room(z); zsolid(z);
    wprop(z, PR_WAYSTONE, 74, 83, 1, 1); wprop(z, PR_WAYSTONE, 168, 64, 1, 1); wprop(z, PR_WAYSTONE, 220, 125, 1, 1);
    sight_props(z, Z_DOWN);
    /* Maud's camp at the crossing, the mill, the shepherd's house */
    wprop(z, PR_TENT, 84, 81, 5, 3); wprop(z, PR_TENT, 93, 83, 5, 3); wprop(z, PR_LAMP, 88, 84, 1, 1); wprop(z, PR_LAMP, 75, 93, 1, 1); wprop(z, PR_CRATE, 81, 83, 1, 1); wprop(z, PR_CRATE, 88, 81, 1, 1); wprop(z, PR_CRATE, 96, 84, 1, 1); wprop(z, PR_WELL, 70, 94, 1, 1);
    wprop(z, PR_MILL, 209, 119, 5, 3); wprop(z, PR_CRATE, 213, 120, 1, 1); wprop(z, PR_LAMP, 218, 131, 1, 1); whouse(z, PR_HOUSE, 44, 62); wprop(z, PR_WELL, 51, 65, 1, 1);
    /* the circle, and the stones that walked away from it */
    wring(z, 180, 44, 15, 10, 16, PR_MENHIR, 1); wring(z, 180, 44, 6, 4, 4, PR_MENHIR, 0);
    static const u8 st[][2] = {{203, 58}, {212, 49}, {220, 39}, {145, 32}, {139, 41}, {160, 20}, {49, 113}, {58, 110}, {67, 115}, {32, 102}, {131, 133}, {139, 139}, {148, 133}, {232, 87}, {238, 96}, {229, 102}, {96, 58}, {102, 64}, {29, 148}, {171, 145}};
    for (int i = 0; i < LEN(st); i++) if (!blocked(z, st[i][0], st[i][1])) wprop(z, PR_MENHIR, st[i][0], st[i][1], 1, 1);
    for (int i = 0; i < 14; i++) { int x = 14 + i * 10, y = 84 + (i & 1) * 8 + (x > 78 ? (x - 78) / 8 : 0); if (!blocked(z, x, y) && tile_at(z, x, y) != T_PATH && tile_at(z, x, y) != T_BRIDGE) wprop(z, PR_LAMP, x, y, 1, 1); }
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 153);
        if (blocked(z, x, y) || t == T_COBBLE || abs(x - 180) + abs(y - 44) < 25 || near_tile(z, x, y, T_PATH, 1) || near_tile(z, x, y, T_BRIDGE, 1)) continue;
        if (near_tile(z, x, y, T_WATER, 1)) { if (h % 5 == 0) wprop(z, PR_REED, x, y, 0, 0); else if (h % 41 == 1) wprop(z, PR_WILLOW, x, y, 1, 1); continue; }
        int copse = wnoise(x, y, 10, 154);
        if (copse > 206 && h % 5 == 0) wprop(z, h & 64 ? PR_PINE : PR_TREE, x, y, 1, 1);        /* few trees, and those together */
        else if (h % 260 == 0) wprop(z, PR_TREE, x, y, 1, 1);
        else if (h % 130 == 1) wprop(z, PR_STONE, x, y, 1, 1);
        else if (h % 90 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
        else if (t == T_MEADOW && h % 26 == 3) wprop(z, PR_HEATHER, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){0, 85, 1, 7, Z_FEN, 157, 66};
    z->ex[z->nex++] = (Exit){204, 173, 6, 1, Z_SHORE, 46, 5};
    z->ex[z->nex++] = (Exit){229, 0, 7, 1, Z_FELL, 87, 151};
    static const Spawn sp[] = {{M_RAM, 32, 107, 13, 5}, {M_RAM, 58, 49, 13, 5}, {M_RAM, 67, 119, 12, 5}, {M_RAM, 96, 110, 10, 4}, {M_RAM, 29, 55, 12, 4}, {M_RAM, 90, 38, 12, 4},
                               {M_KITE, 142, 73, 12, 4}, {M_KITE, 145, 119, 13, 5}, {M_KITE, 87, 151, 12, 4}, {M_KITE, 183, 81, 12, 4}, {M_KITE, 226, 151, 10, 3},
                               {M_STONE, 151, 32, 10, 3}, {M_STONE, 215, 49, 12, 4}, {M_STONE, 174, 142, 12, 4}, {M_STONE, 235, 93, 9, 3}, {M_KING, 180, 44, 1, 1},
                               {M_RAM, 30, 146, 12, 5}, {M_RAM, 98, 66, 10, 4}, {M_RAM, 82, 22, 9, 4}, {M_KITE, 204, 108, 10, 4}, {M_KITE, 140, 158, 9, 4},
                               {M_STONE, 204, 22, 10, 4}, {M_STONE, 240, 52, 8, 4}, {M_STONE, 180, 164, 6, 3}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
static void make_shore(Zone *z) {
    zalloc(z, 255, 126);
    for (int x = 0; x < z->w; x++) {
        /* where the grass stops, and where the sand does */
        int grass = 58 + (wnoise(x, 3, 23, 171) - 128) / 8, sea = grass + 12 + wnoise(x, 9, 13, 172) / 24;
        if (x > 171 && x < 217) { int d = x < 194 ? x - 171 : 217 - x; grass += d; sea += d + (d > 8 ? 4 : d / 2); }       /* the headland */
        for (int y = 0; y < z->h; y++) {
            int side = x < z->w - 1 - x ? x : z->w - 1 - x, e = side < y ? side : y, t = wnoise(x, y, 8, 173) > 140 ? T_MEADOW : T_GRASS;
            if (y >= sea) t = T_WATER; else if (y >= grass + (wnoise(x, y, 5, 174) - 128) / 40) t = T_SAND;
            if (e < 3 + wnoise(x, y, 6, 175) / 60 && y < sea) t = T_ROCK;
            else if (t != T_WATER && t != T_SAND && wnoise(x, y, 11, 176) > 212 && e > 9) t = T_ROCK;
            z->t[y * z->w + x] = (u8)t;
        }
    }
    /* islands to look at, pools the tide leaves, a stream coming down */
    wblob(z, 41, 107, 9, 4, T_ROCK, 177); wblob(z, 145, 116, 12, 6, T_ROCK, 178); wblob(z, 238, 113, 6, 4, T_ROCK, 179);
    wblob(z, 64, 65, 4, 3, T_WATER, 180); wblob(z, 131, 65, 6, 3, T_WATER, 181); wblob(z, 232, 61, 4, 3, T_WATER, 182);
    for (int y = 4; y < 87; y++) { int x = 154 + (wnoise(y, 6, 13, 183) - 128) / 12; if (tile_at(z, x + 1, y) != T_WATER) wrect(z, x, y, 3, 1, T_WATER); }
    wblob(z, 87, 49, 12, 7, T_GRASS, 184); wblob(z, 194, 73, 9, 7, T_GRASS, 185);
    wpath(z, 45, 0, 46, 35, 3, T_PATH, 186); wrect(z, 43, 0, 7, 6, T_PATH); wpath(z, 46, 35, 90, 52, 3, T_PATH, 187); wpath(z, 90, 52, 148, 49, 3, T_PATH, 188); wpath(z, 148, 49, 193, 67, 3, T_PATH, 189);
    wpath(z, 90, 52, 96, 70, 3, T_PATH, 190); wpath(z, 193, 67, 194, 81, 3, T_PATH, 191); wpath(z, 171, 58, 232, 38, 3, T_PATH, 192);
    wrect(z, 96, 68, 3, 33, T_BRIDGE); wrect(z, 91, 98, 13, 3, T_BRIDGE);       /* the pier */
    for (int y = 68; y < 84; y++) if (tile_at(z, 95, y) == T_SAND && tile_at(z, 99, y) == T_SAND) wrect(z, 96, y, 3, 1, T_SAND);
    sight_ground(z, Z_SHORE); make_room(z); zsolid(z);
    wprop(z, PR_WAYSTONE, 83, 46, 1, 1); wprop(z, PR_WAYSTONE, 186, 70, 1, 1);
    sight_props(z, Z_SHORE);
    whouse(z, PR_HOUSE, 96, 45); whouse(z, PR_HOUSE, 113, 46); wprop(z, PR_TENT, 78, 55, 5, 3); wprop(z, PR_CRATE, 100, 65, 1, 1); wprop(z, PR_CRATE, 102, 67, 1, 1); wprop(z, PR_CRATE, 83, 57, 1, 1); wprop(z, PR_WELL, 103, 55, 1, 1);
    wprop(z, PR_LIGHT, 196, 75, 5, 3);
    static const u8 bo[][2] = {{87, 68}, {107, 70}, {119, 71}, {38, 67}, {215, 75}}, la[][2] = {{87, 48}, {93, 61}, {116, 55}, {180, 58}, {189, 80}, {41, 17}, {52, 35}};
    for (int i = 0; i < LEN(bo); i++) if (!blocked(z, bo[i][0], bo[i][1]) && !blocked(z, bo[i][0] - 1, bo[i][1])) wprop(z, PR_BOAT, bo[i][0], bo[i][1], 3, 1);
    for (int i = 0; i < LEN(la); i++) if (!blocked(z, la[i][0], la[i][1]) && tile_at(z, la[i][0], la[i][1]) != T_PATH) wprop(z, PR_LAMP, la[i][0], la[i][1], 1, 1);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 193);
        if (blocked(z, x, y) || t == T_BRIDGE || near_tile(z, x, y, T_PATH, 1) || near_tile(z, x, y, T_BRIDGE, 1)) continue;
        if (t == T_SAND) { if (h % 70 == 0) wprop(z, PR_STONE, x, y, 1, 1); else if (h % 36 == 1) wprop(z, PR_DRIFT, x, y, 0, 0); continue; }
        if (near_tile(z, x, y, T_WATER, 1)) { if (h % 4 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        int wood = wnoise(x, y, 9, 194);
        if (wood > 168 && y < 49 && h % 6 == 0) wprop(z, PR_PINE, x, y, 1, 1);
        else if (h % 120 == 0) wprop(z, PR_PINE, x, y, 1, 1);
        else if (h % 100 == 1) wprop(z, PR_STONE, x, y, 1, 1);
        else if (h % 60 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
        else if (t == T_MEADOW && h % 16 == 3) wprop(z, PR_FLOWER, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){43, 0, 7, 1, Z_DOWN, 206, 169};
    static const Spawn sp[] = {{M_CRAB, 55, 67, 13, 5}, {M_CRAB, 133, 70, 13, 5}, {M_CRAB, 226, 70, 12, 5}, {M_CRAB, 194, 99, 10, 4}, {M_KITE, 70, 26, 12, 4}, {M_KITE, 131, 32, 12, 4},
                               {M_BELL, 26, 64, 10, 4}, {M_BELL, 212, 44, 12, 5}, {M_BELL, 183, 29, 12, 4}, {M_BELL, 235, 58, 10, 4}, {M_BELL, 136, 64, 9, 3},
                               {M_CRAB, 26, 70, 9, 4}, {M_CRAB, 116, 76, 9, 4}, {M_BELL, 208, 26, 9, 4}, {M_KITE, 102, 20, 9, 4}, {M_KITE, 26, 30, 9, 4}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
/* Stillwick and the hills round it, where it has not stopped snowing */
static void make_fell(Zone *z) {
    zalloc(z, 186, 157);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = x < y ? x : y, f = z->w - 1 - x < z->h - 1 - y ? z->w - 1 - x : z->h - 1 - y;
        if (f < e) e = f;
        int t = wnoise(x, y, 12, 201) > 150 ? T_MEADOW : T_GRASS;
        if (e < 4 + wnoise(x, y, 7, 202) / 50) t = T_ROCK;
        else if (wnoise(x, y, 12, 203) > 202 && e > 9) t = T_ROCK;
        z->t[y * z->w + x] = (u8)t;
    }
    /* the lake, frozen but for the middle, and a pool that never is */
    wblob(z, 41, 73, 20, 13, T_ICE, 204); wblob(z, 38, 73, 7, 4, T_WATER, 205); wblob(z, 151, 107, 12, 7, T_ICE, 206); wblob(z, 113, 93, 6, 3, T_WATER, 207);
    wblob(z, 91, 78, 19, 12, T_GRASS, 208); wblob(z, 142, 29, 19, 13, T_GRASS, 209); wblob(z, 49, 104, 12, 9, T_GRASS, 210); wblob(z, 128, 84, 10, 7, T_GRASS, 211); wblob(z, 87, 138, 9, 7, T_GRASS, 212);
    wpath(z, 87, 156, 87, 133, 3, T_PATH, 213); wrect(z, 85, 150, 6, 7, T_PATH); wpath(z, 87, 135, 90, 81, 3, T_PATH, 214); wblob(z, 90, 75, 9, 6, T_COBBLE, 215);
    wpath(z, 91, 80, 136, 55, 3, T_PATH, 216); wpath(z, 136, 55, 142, 39, 3, T_PATH, 217); wpath(z, 88, 80, 61, 75, 3, T_PATH, 218); wpath(z, 87, 113, 52, 104, 3, T_PATH, 219);
    wblob(z, 142, 29, 10, 7, T_ICE, 220);
    sight_ground(z, Z_FELL); make_room(z); zsolid(z);
    wprop(z, PR_WAYSTONE, 83, 136, 1, 1); wprop(z, PR_WAYSTONE, 97, 74, 1, 1); wprop(z, PR_WAYSTONE, 132, 52, 1, 1);
    sight_props(z, Z_FELL);
    wprop(z, PR_BEACON, 90, 74, 5, 3);
    whouse(z, PR_HOUSE, 75, 73); whouse(z, PR_HOUSE, 106, 78); whouse(z, PR_HOUSE, 80, 87); whouse(z, PR_HOUSE, 103, 68); wprop(z, PR_WELL, 96, 86, 1, 1);
    wprop(z, PR_CRATE, 110, 81, 1, 1); wprop(z, PR_CRATE, 112, 80, 1, 1); wprop(z, PR_CRATE, 99, 80, 1, 1); wprop(z, PR_CRATE, 75, 90, 1, 1); wprop(z, PR_CRATE, 74, 88, 1, 1);
    static const u8 la[][2] = {{83, 80}, {96, 80}, {84, 128}, {93, 119}, {84, 107}, {93, 96}, {110, 73}, {67, 73}, {128, 64}};
    for (int i = 0; i < LEN(la); i++) if (!blocked(z, la[i][0], la[i][1]) && tile_at(z, la[i][0], la[i][1]) != T_PATH) wprop(z, PR_LAMP, la[i][0], la[i][1], 1, 1);
    wring(z, 142, 29, 13, 9, 16, PR_MENHIR, 1);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 221);
        if (blocked(z, x, y) || t == T_COBBLE || t == T_ICE || abs(x - 142) + abs(y - 29) < 21 || abs(x - 90) + abs(y - 77) < 16 || near_tile(z, x, y, T_PATH, 1)) continue;
        if (near_tile(z, x, y, T_WATER, 1) || near_tile(z, x, y, T_ICE, 1)) { if (h % 7 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        int wood = wnoise(x, y, 9, 222);
        if (wood > 156 && h % 7 == 0) wprop(z, PR_PINE, x, y, 1, 1);
        else if (h % 90 == 0) wprop(z, PR_PINE, x, y, 1, 1);
        else if (h % 110 == 1) wprop(z, PR_STONE, x, y, 1, 1);
        else if (h % 100 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
    }
    z->ex[z->nex++] = (Exit){84, 156, 8, 1, Z_DOWN, 232, 5};
    static const Spawn sp[] = {{M_LAMPLESS, 49, 102, 10, 5}, {M_LAMPLESS, 128, 84, 10, 5}, {M_LAMPLESS, 55, 49, 10, 4}, {M_LAMPLESS, 122, 119, 10, 4},
                               {M_FOX, 64, 125, 10, 4}, {M_FOX, 151, 104, 12, 5}, {M_FOX, 32, 84, 10, 4}, {M_FOX, 107, 41, 12, 5}, {M_CREDITOR, 142, 29, 1, 1},
                               {M_LAMPLESS, 26, 44, 9, 4}, {M_LAMPLESS, 160, 124, 10, 4}, {M_LAMPLESS, 58, 142, 10, 4}, {M_FOX, 164, 56, 9, 4}, {M_FOX, 124, 140, 9, 4}, {M_FOX, 24, 112, 9, 4}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
#endif
