/* The wide lands past Goldenfen, made for riding: Harrowdown, open grass and
 * old stones, and the Saltlight Shore, where the land ends. */
#ifndef VW_LANDS_H
#define VW_LANDS_H

static void make_down(Zone *z) {
    zalloc(z, 255 * GROWN, 174 * GROWN);
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = inland(z, x, y, 58, 132), t = patch(x, y, 38, 131) > 118 ? T_MEADOW : T_GRASS;
        if (e < 0 || (patch(x, y, 35, 133) > 218 && e > 26)) t = T_ROCK;       /* tors */
        z->t[y * z->w + x] = (u8)t;
    }
    /* the Harrow brook, from a tarn in the north, and dew ponds for the sheep */
    gblob(z, Z_DOWN, 116, 34, 15, 9, T_WATER, 134);
    for (int y = 105; y < z->h; y++) { int x = 339 + (wnoise(y, 5, 53, 135) - 128) / 3; for (int k = 0; k < 7 + (y >> 5 & 1); k++) if (inland(z, x + k, y, 58, 132) >= -6) wset(z, x + k, y, T_WATER); }
    gblob(z, Z_DOWN, 46, 125, 8, 5, T_WATER, 136); gblob(z, Z_DOWN, 197, 93, 6, 4, T_WATER, 137); gblob(z, Z_DOWN, 36, 44, 5, 4, T_WATER, 138);
    /* clear ground for the places that matter */
    gblob(z, Z_DOWN, 82, 87, 24, 18, T_GRASS, 139); gblob(z, Z_DOWN, 180, 44, 30, 26, T_GRASS, 140); gblob(z, Z_DOWN, 215, 126, 20, 16, T_GRASS, 141); gblob(z, Z_DOWN, 46, 65, 17, 14, T_GRASS, 142);
    sight_ground(z, Z_DOWN);
    /* the road, and what leaves it */
    ROAD(z, Z_DOWN, 5, 143, {0, 88}, {7, 88}, {40, 90}, {73, 88}, {87, 88}, {110, 86}, {151, 96}, {180, 112}, {212, 129}, {208, 150}, {206, 173});
    ROAD(z, Z_DOWN, 5, 144, {151, 96}, {165, 74}, {177, 64}, {178, 48}); ROAD(z, Z_DOWN, 5, 145, {87, 88}, {78, 120}, {78, 142}, {52, 142}); ROAD(z, Z_DOWN, 5, 146, {73, 88}, {50, 70});
    ROAD(z, Z_DOWN, 5, 147, {177, 64}, {214, 50}, {232, 23}, {232, 0});       /* the swept road */
    ROAD(z, Z_DOWN, 3, 148, {50, 70}, {54, 48}, {60, 33}); ROAD(z, Z_DOWN, 3, 149, {208, 150}, {172, 152}); ROAD(z, Z_DOWN, 3, 150, {212, 129}, {230, 113});
    ROAD(z, Z_DOWN, 5, 152, {110, 86}, {102, 60}, {96, 36}, {98, 20}, {98, 13});        /* to the quarry */
    gblob(z, Z_DOWN, 180, 44, 10, 7, T_COBBLE, 151);
    hall_front(z, Z_DOWN, 98, 12);
    make_room(z); zsolid(z);
    gprop(z, Z_DOWN, PR_WAYSTONE, 74, 83, 1, 1); gprop(z, Z_DOWN, PR_WAYSTONE, 168, 64, 1, 1); gprop(z, Z_DOWN, PR_WAYSTONE, 220, 125, 1, 1);
    hall_gate(z, Z_DOWN, 98, 12);
    sight_props(z, Z_DOWN);
    /* Maud's camp at the crossing, the mill, the shepherd's house */
    gprop(z, Z_DOWN, PR_TENT, 84, 81, 5, 3); gprop(z, Z_DOWN, PR_TENT, 93, 83, 5, 3); gprop(z, Z_DOWN, PR_LAMP, 88, 84, 0, 0); gprop(z, Z_DOWN, PR_LAMP, 75, 93, 0, 0); gprop(z, Z_DOWN, PR_CRATE, 81, 83, 0, 0); gprop(z, Z_DOWN, PR_CRATE, 88, 81, 0, 0); gprop(z, Z_DOWN, PR_CRATE, 96, 84, 0, 0); gprop(z, Z_DOWN, PR_WELL, 70, 94, 1, 1);
    gprop(z, Z_DOWN, PR_MILL, 209, 119, 7, 5); gprop(z, Z_DOWN, PR_CRATE, 213, 120, 0, 0); gprop(z, Z_DOWN, PR_LAMP, 218, 131, 0, 0); ghouse(z, Z_DOWN, PR_HOUSE, 44, 62); gprop(z, Z_DOWN, PR_WELL, 51, 65, 1, 1);
    /* the circle, and the stones that walked away from it */
    wring(z, 540, 132, 15, 10, 16, PR_MENHIR, 1); wring(z, 540, 132, 6, 4, 4, PR_MENHIR, 0);
    static const u8 st[][2] = {{203, 58}, {212, 49}, {220, 39}, {145, 32}, {139, 41}, {160, 20}, {49, 113}, {58, 110}, {67, 115}, {32, 102}, {131, 133}, {139, 139}, {148, 133}, {232, 87}, {238, 96}, {229, 102}, {96, 58}, {102, 64}, {29, 148}, {171, 145}};
    for (int i = 0; i < LEN(st); i++) { int x = st[i][0], y = st[i][1]; grow_at(Z_DOWN, &x, &y); if (!blocked(z, x, y) && tile_at(z, x, y) != T_PATH) wprop(z, PR_MENHIR, x, y, 1, 1); }
    road_lamps(z, 24, 430, 34);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 153);
        if (blocked(z, x, y) || t == T_COBBLE || t == T_PATH || t == T_BRIDGE || abs(x - 540) + abs(y - 132) < 32 || near_tile(z, x, y, T_PATH, 2) || near_tile(z, x, y, T_BRIDGE, 2)) continue;
        if (near_tile(z, x, y, T_WATER, 1)) { if (h % 6 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        if (tree_spot(x, y, 154) && !in_place(Z_DOWN, x / GROWN, y / GROWN)) {
            int wet = near_tile(z, x, y, T_WATER, 5), copse = patch(x, y, 28, 154);        /* few trees, and those together */
            if ((int)tree_luck(x, y, 154) < (wet ? 14 : copse > 196 ? 55 : 3)) { wprop(z, wet ? PR_WILLOW : h & 64 ? PR_PINE : PR_TREE, x, y, 1, 1); continue; }
        }
        if (h % 900 == 1) wprop(z, PR_STONE, x, y, 0, 0);
        else if (h % 300 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
        else if (t == T_MEADOW && h % 44 == 3) wprop(z, PR_HEATHER, x, y, 0, 0);
    }
    z->ex[z->nex++] = gexit(Z_DOWN, 0, 85, 1, 7, Z_FEN, 157, 66);
    z->ex[z->nex++] = gexit(Z_DOWN, 203, 173, 7, 1, Z_SHORE, 46, 5);
    z->ex[z->nex++] = gexit(Z_DOWN, 229, 0, 7, 1, Z_FELL, 87, 151);
    z->ex[z->nex++] = hall_door(Z_DOWN, 98, 12, Z_QUARRY, 77, 202);
    static const Spawn sp[] = {{M_RAM, 32, 107, 13, 5}, {M_RAM, 58, 49, 13, 5}, {M_RAM, 67, 119, 12, 5}, {M_RAM, 96, 110, 10, 4}, {M_RAM, 29, 55, 12, 4}, {M_RAM, 90, 38, 12, 4},
                               {M_KITE, 142, 73, 12, 4}, {M_KITE, 145, 119, 13, 5}, {M_KITE, 87, 151, 12, 4}, {M_KITE, 183, 81, 12, 4}, {M_KITE, 226, 151, 10, 3},
                               {M_STONE, 151, 32, 10, 3}, {M_STONE, 215, 49, 12, 4}, {M_STONE, 174, 142, 12, 4}, {M_STONE, 235, 93, 9, 3}, {M_KING, 180, 44, 1, 1},
                               {M_RAM, 30, 146, 12, 5}, {M_RAM, 98, 66, 10, 4}, {M_RAM, 82, 22, 9, 4}, {M_KITE, 204, 108, 10, 4}, {M_KITE, 140, 158, 9, 4},
                               {M_STONE, 204, 22, 10, 4}, {M_STONE, 240, 52, 8, 4}, {M_STONE, 180, 164, 6, 3}};
    gspawns(z, sp, LEN(sp));
}
static void make_shore(Zone *z) {
    zalloc(z, 255 * GROWN, 126 * GROWN);
    for (int x = 0; x < z->w; x++) {
        /* where the grass stops, and where the sand does */
        int grass = 180 + (wnoise(x, 3, 71, 171) - 128) / 4 + (wnoise(x, 5, 23, 170) - 128) / 14, sea = grass + 24 + wnoise(x, 9, 39, 172) / 12;
        if (x > 513 && x < 651) { int d = x < 582 ? x - 513 : 651 - x; d = d * (138 - d) / 100; grass += d; sea += d + (d > 24 ? 6 : d / 4); }       /* the headland */
        for (int y = 0; y < z->h; y++) {
            int e = inland(z, x, y < 150 ? y : 150, 40, 175) - (y > 150 ? (wnoise(x, y, 31, 195) - wnoise(x, 150, 31, 195)) / 9 : 0), t = patch(x, y, 23, 173) > 140 ? T_MEADOW : T_GRASS;
            if (y >= sea) t = T_WATER; else if (y >= grass + (wnoise(x, y, 7, 174) - 128) / 30) t = T_SAND;
            if (e < 0 && y < sea + 14 - (x < z->w - x ? x : z->w - x) / 3) t = T_ROCK;
            else if (t != T_WATER && t != T_SAND && patch(x, y, 29, 176) > 216 && e > 24) t = T_ROCK;
            z->t[y * z->w + x] = (u8)t;
        }
    }
    /* islands to look at, pools the tide leaves, a stream coming down */
    gblob(z, Z_SHORE, 41, 108, 6, 3, T_ROCK, 177); gblob(z, Z_SHORE, 145, 116, 8, 4, T_ROCK, 178); gblob(z, Z_SHORE, 232, 113, 5, 3, T_ROCK, 179);
    gblob(z, Z_SHORE, 64, 66, 3, 2, T_WATER, 180); gblob(z, Z_SHORE, 136, 66, 4, 2, T_WATER, 181); gblob(z, Z_SHORE, 222, 62, 3, 2, T_WATER, 182);
    for (int y = 4; y < 261; y++) { int x = 462 + (wnoise(y, 6, 41, 183) - 128) / 5; if (tile_at(z, x + 3, y) != T_WATER) for (int k = 0; k < 7; k++) if (y > 170 || inland(z, x + k, y, 40, 175) >= -6) wset(z, x + k, y, T_WATER); }
    gblob(z, Z_SHORE, 97, 48, 26, 13, T_GRASS, 184); gblob(z, Z_SHORE, 192, 72, 16, 12, T_GRASS, 185);
    sight_ground(z, Z_SHORE); hall_front(z, Z_SHORE, 138, 12);
    ROAD(z, Z_SHORE, 5, 186, {46, 0}, {46, 6}, {46, 34}, {70, 48}, {90, 52}, {117, 52}, {128, 50}, {148, 50}, {171, 58}, {192, 67});
    ROAD(z, Z_SHORE, 5, 187, {171, 58}, {205, 44}, {236, 40}); ROAD(z, Z_SHORE, 3, 188, {128, 50}, {124, 26}); ROAD(z, Z_SHORE, 3, 189, {46, 34}, {30, 48}, {26, 60});
    ROAD(z, Z_SHORE, 5, 190, {141, 50}, {137, 38}, {139, 24}, {138, 13});        /* to the caves */
    /* the pier: from the village down over the beach and far out */
    int surf = 160;
    while (surf < z->h && tile_at(z, 290, surf) != T_WATER) surf++;
    wrect(z, 288, 157, 5, surf - 157, T_PATH); wrect(z, 288, surf - 4, 5, 44, T_BRIDGE); wrect(z, 280, surf + 37, 21, 5, T_BRIDGE);
    make_room(z); zsolid(z);
    gprop(z, Z_SHORE, PR_WAYSTONE, 83, 46, 1, 1); gprop(z, Z_SHORE, PR_WAYSTONE, 186, 70, 1, 1);
    hall_gate(z, Z_SHORE, 138, 12); sight_props(z, Z_SHORE);
    ghouse(z, Z_SHORE, PR_HOUSE, 96, 46); ghouse(z, Z_SHORE, PR_HOUSE, 109, 46); ghouse(z, Z_SHORE, PR_HOUSE, 115, 62); gprop(z, Z_SHORE, PR_TENT, 80, 60, 5, 3); gprop(z, Z_SHORE, PR_CRATE, 88, 62, 0, 0); gprop(z, Z_SHORE, PR_CRATE, 90, 63, 0, 0); gprop(z, Z_SHORE, PR_CRATE, 84, 61, 0, 0); gprop(z, Z_SHORE, PR_WELL, 103, 58, 1, 1);
    gprop(z, Z_SHORE, PR_LIGHT, 196, 75, 7, 5);
    static const short bo[] = {258, 312, 334, 118, 650, 690};      /* boats drawn up where the waves end */
    for (int i = 0; i < LEN(bo); i++) { int y = 150; while (y < z->h - 5 && tile_at(z, bo[i], y) != T_WATER) y++; y -= 3; if (!blocked(z, bo[i], y) && !blocked(z, bo[i] - 1, y) && tile_at(z, bo[i], y) == T_SAND) wprop(z, PR_BOAT, bo[i], y, 3, 1); }
    static const u8 la[][2] = {{88, 48}, {94, 58}, {116, 56}, {183, 73}, {189, 80}, {41, 7}, {52, 5}};
    for (int i = 0; i < LEN(la); i++) gprop(z, Z_SHORE, PR_LAMP, la[i][0], la[i][1], 0, 0);
    road_lamps(z, 160, 460, 34);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 193);
        if (blocked(z, x, y) || t == T_BRIDGE || t == T_PATH || near_tile(z, x, y, T_PATH, 2) || near_tile(z, x, y, T_BRIDGE, 1)) continue;
        if (t == T_SAND) { if (h % 500 == 0) wprop(z, PR_STONE, x, y, 0, 0); else if (h % 80 == 1) wprop(z, PR_DRIFT, x, y, 0, 0); continue; }
        if (near_tile(z, x, y, T_WATER, 1)) { if (h % 5 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        if (tree_spot(x, y, 194) && !in_place(Z_SHORE, x / GROWN, y / GROWN) && (int)tree_luck(x, y, 194) < (patch(x, y, 25, 194) > 176 && y < 160 ? 58 : 5)) { wprop(z, h & 7 ? PR_PINE : PR_TREE, x, y, 1, 1); continue; }
        if (h % 800 == 1) wprop(z, PR_STONE, x, y, 0, 0);
        else if (h % 220 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
        else if (t == T_MEADOW && h % 32 == 3) wprop(z, PR_FLOWER, x, y, 0, 0);
    }
    z->ex[z->nex++] = gexit(Z_SHORE, 43, 0, 7, 1, Z_DOWN, 206, 169);
    z->ex[z->nex++] = hall_door(Z_SHORE, 138, 12, Z_CAVES, 80, 200);
    static const Spawn sp[] = {{M_CRAB, 55, 67, 13, 5}, {M_CRAB, 133, 70, 13, 5}, {M_CRAB, 226, 70, 12, 5}, {M_CRAB, 194, 99, 10, 4}, {M_KITE, 70, 26, 12, 4}, {M_KITE, 131, 32, 12, 4},
                               {M_BELL, 26, 64, 10, 4}, {M_BELL, 212, 44, 12, 5}, {M_BELL, 183, 29, 12, 4}, {M_BELL, 235, 58, 10, 4}, {M_BELL, 136, 64, 9, 3},
                               {M_CRAB, 26, 70, 9, 4}, {M_CRAB, 116, 76, 9, 4}, {M_BELL, 208, 26, 9, 4}, {M_KITE, 102, 20, 9, 4}, {M_KITE, 26, 30, 9, 4}};
    gspawns(z, sp, LEN(sp));
}
/* Stillwick and the hills round it, where it has not stopped snowing */
static void make_fell(Zone *z) {
    zalloc(z, 186 * GROWN, 157 * GROWN);
    z->past = T_DROP;                                   /* high up: where it ends it falls away */
    for (int y = 0; y < z->h; y++) for (int x = 0; x < z->w; x++) {
        int e = inland(z, x, y, 46, 202), t = patch(x, y, 31, 201) > 150 ? T_MEADOW : T_GRASS;
        if (e < 0) t = T_DROP;
        else if (patch(x, y, 31, 203) > 208 && e > 12) t = T_ROCK;
        z->t[y * z->w + x] = (u8)t;
    }
    /* the lake, frozen but for the middle, and a pool that never is */
    gblob(z, Z_FELL, 46, 73, 14, 10, T_ICE, 204); gblob(z, Z_FELL, 43, 73, 5, 3, T_WATER, 205); gblob(z, Z_FELL, 148, 104, 10, 6, T_ICE, 206); gblob(z, Z_FELL, 118, 96, 5, 3, T_WATER, 207);
    gblob(z, Z_FELL, 91, 78, 28, 22, T_GRASS, 208); gblob(z, Z_FELL, 142, 29, 24, 20, T_GRASS, 209); gblob(z, Z_FELL, 49, 104, 9, 7, T_GRASS, 210); gblob(z, Z_FELL, 128, 84, 8, 6, T_GRASS, 211); gblob(z, Z_FELL, 87, 137, 16, 13, T_GRASS, 212);
    sight_ground(z, Z_FELL);
    ROAD(z, Z_FELL, 5, 213, {87, 156}, {87, 151}, {87, 137}, {88, 128}, {87, 113}, {90, 84}); gblob(z, Z_FELL, 90, 76, 12, 8, T_COBBLE, 215);
    ROAD(z, Z_FELL, 5, 216, {94, 82}, {115, 68}, {135, 55}, {142, 40}); ROAD(z, Z_FELL, 5, 218, {86, 80}, {66, 84}, {61, 62}, {36, 39}); ROAD(z, Z_FELL, 5, 219, {87, 113}, {52, 104});
    ROAD(z, Z_FELL, 3, 220, {135, 55}, {161, 71}); ROAD(z, Z_FELL, 3, 221, {88, 128}, {112, 134}, {142, 133});
    gblob(z, Z_FELL, 142, 29, 10, 7, T_ICE, 220);
    make_room(z); zsolid(z);
    gprop(z, Z_FELL, PR_WAYSTONE, 83, 136, 1, 1); gprop(z, Z_FELL, PR_WAYSTONE, 97, 74, 1, 1); gprop(z, Z_FELL, PR_WAYSTONE, 132, 52, 1, 1);
    sight_props(z, Z_FELL);
    gprop(z, Z_FELL, PR_BEACON, 90, 74, 7, 5);
    ghouse(z, Z_FELL, PR_HOUSE, 75, 73); ghouse(z, Z_FELL, PR_HOUSE, 106, 78); ghouse(z, Z_FELL, PR_HOUSE, 80, 87); ghouse(z, Z_FELL, PR_HOUSE, 103, 68); gprop(z, Z_FELL, PR_WELL, 96, 86, 1, 1);
    gprop(z, Z_FELL, PR_CRATE, 110, 81, 0, 0); gprop(z, Z_FELL, PR_CRATE, 112, 80, 0, 0); gprop(z, Z_FELL, PR_CRATE, 99, 80, 0, 0); gprop(z, Z_FELL, PR_CRATE, 75, 90, 0, 0); gprop(z, Z_FELL, PR_CRATE, 74, 88, 0, 0);
    static const u8 la[][2] = {{83, 80}, {96, 82}, {84, 129}, {93, 133}, {110, 74}, {72, 78}, {129, 55}};
    for (int i = 0; i < LEN(la); i++) gprop(z, Z_FELL, PR_LAMP, la[i][0], la[i][1], 0, 0);
    wring(z, 426, 87, 13, 9, 16, PR_MENHIR, 1);
    for (int y = 3; y < z->h - 2; y++) for (int x = 3; x < z->w - 2; x++) {
        int t = tile_at(z, x, y);
        u32 h = whash((u32)x, (u32)y, 221);
        if (blocked(z, x, y) || t == T_COBBLE || t == T_ICE || t == T_PATH || abs(x - 426) + abs(y - 87) < 26 || abs(x - 270) + abs(y - 231) < 18 || near_tile(z, x, y, T_PATH, 2)) continue;
        if (near_tile(z, x, y, T_WATER, 1) || near_tile(z, x, y, T_ICE, 1)) { if (h % 8 == 0) wprop(z, PR_REED, x, y, 0, 0); continue; }
        if (tree_spot(x, y, 222) && !in_place(Z_FELL, x / GROWN, y / GROWN) && (int)tree_luck(x, y, 222) < (patch(x, y, 25, 222) > 164 ? 55 : 6)) { wprop(z, PR_PINE, x, y, 1, 1); continue; }
        if (h % 700 == 1) wprop(z, PR_STONE, x, y, 0, 0);
        else if (h % 340 == 2) wprop(z, PR_BUSH, x, y, 0, 0);
    }
    z->ex[z->nex++] = gexit(Z_FELL, 84, 156, 7, 1, Z_DOWN, 232, 5);
    static const Spawn sp[] = {{M_LAMPLESS, 49, 102, 10, 5}, {M_LAMPLESS, 128, 84, 10, 5}, {M_LAMPLESS, 55, 49, 10, 4}, {M_LAMPLESS, 122, 119, 10, 4},
                               {M_FOX, 64, 125, 10, 4}, {M_FOX, 151, 104, 12, 5}, {M_FOX, 32, 84, 10, 4}, {M_FOX, 107, 41, 12, 5}, {M_CREDITOR, 142, 29, 1, 1},
                               {M_LAMPLESS, 26, 44, 9, 4}, {M_LAMPLESS, 160, 124, 10, 4}, {M_LAMPLESS, 58, 142, 10, 4}, {M_FOX, 164, 56, 9, 4}, {M_FOX, 124, 140, 9, 4}, {M_FOX, 24, 112, 9, 4}};
    gspawns(z, sp, LEN(sp));
}
#endif
