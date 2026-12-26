/* The great dungeons past the Tollhouse, one for each wide land. Like the Tollhouse each is a zone of its own, entered by a
 * gate that stands in the land; unlike it they have floors: a stair is a way out that leads to another part of the same zone,
 * and some are locked until somebody carries the key. */
#ifndef VW_HALLS_H
#define VW_HALLS_H

/* the gate of one, in a rock face of the land around it: x, y on the land's chart. Needs a road that ends there */
static void hall_front(Zone *z, int zone, int x, int y) { grow_at(zone, &x, &y); wrect(z, x - 12, y - 9, 25, 8, T_ROCK); wrect(z, x - 9, y - 1, 19, 14, T_PATH); wrect(z, x - 3, y - 3, 7, 3, T_PATH); }
static void hall_gate(Zone *z, int zone, int x, int y) { gprop(z, zone, PR_GATE, x, y - 1, 0, 0); grow_at(zone, &x, &y); for (int k = 0; k < 6; k++) wprop(z, PR_PILLAR, x + (k & 1 ? 8 : -8), y + 1 + k / 2 * 5, 1, 1); }
static Exit hall_door(int zone, int x, int y, int to, int tx, int ty) { grow_at(zone, &x, &y); return (Exit){(short)(x - 3), (short)(y - 3), 7, 2, (u8)to, (short)tx, (short)ty, 0}; }
static Exit hall_out(int x, int y, int zone, int gx, int gy) { grow_at(zone, &gx, &gy); return (Exit){(short)(x - 5), (short)y, 10, 3, (u8)zone, (short)gx, (short)(gy + 5), 0}; }

/* a hall hewn out of the hill: no wall of it is quite straight */
static void hewn(Zone *z, int x, int y, int w, int h, int rough, u32 s) {
    for (int j = y - rough; j < y + h + rough; j++) for (int i = x - rough; i < x + w + rough; i++) {
        if (i < 2 || j < 2 || i >= z->w - 2 || j >= z->h - 2) continue;
        int dx = i < x ? x - i : i >= x + w ? i - x - w + 1 : 0, dy = j < y ? y - j : j >= y + h ? j - y - h + 1 : 0;
        if (dx + dy <= (wnoise(i, j, 7, s) - 70) * rough / 130 || (!dx && !dy)) wset(z, i, j, T_CAVE);
    }
}
typedef struct { u8 x, y, w, h; } Hall;
/* what holds the roof up in the corners of a hall, and lights between */
static void hall_posts(Zone *z, const Hall *r, int n, int post) {
    for (int i = 0; i < n; i++) {
        int x0 = r[i].x + 3, y0 = r[i].y + 4, x1 = r[i].x + r[i].w - 4, y1 = r[i].y + r[i].h - 3;
        for (int k = 0; k < 4; k++) if (!blocked(z, k & 1 ? x1 : x0, k & 2 ? y1 : y0)) wprop(z, post, k & 1 ? x1 : x0, k & 2 ? y1 : y0, 1, 1);
        for (int k = 0; k < 4; k++) { int x = k & 1 ? x1 - 5 : x0 + 5, y = k & 2 ? y1 + 1 : y0 - 2; if (!blocked(z, x, y)) wprop(z, PR_TORCH, x, y, 0, 0); }
    }
}
/* What a stair may want in place of a key: that the sea is out. It goes out twice a day, for 6 minutes of every 10 */
enum { KEY_TIDE = 255 };
static inline int tide_out(float daytime) { return fmodf(daytime * 2, 1) < 0.6f; }
static inline int tide_wait(float daytime) { return 1 + (int)((1 - fmodf(daytime * 2, 1)) * 10); }      /* minutes until it does */
/* a stair down at x, y, and the one up at X, Y that it comes out by; key: what opens it */
static void hall_stairs(Zone *z, int zone, int x, int y, int X, int Y, int key) {
    wprop(z, PR_STAIRWELL, x, y, 0, 0); z->pr[z->npr - 1].var = 0; wprop(z, PR_STAIRS, X, Y, 0, 0); z->pr[z->npr - 1].var = 1;
    z->ex[z->nex++] = (Exit){(short)(x - 1), (short)(y - 2), 3, 2, (u8)zone, (short)X, (short)(Y + 3), (u8)key};
    z->ex[z->nex++] = (Exit){(short)(X - 1), (short)(Y - 1), 3, 2, (u8)zone, (short)x, (short)(y + 3), 0};
}
/* The Harrow Quarry: where the stones of the downs were cut. The brass diggers were never told to stop. Upstairs the galleries
 * round the old pit; below, behind the Foreman's lock, the deep cut and the Quarrymaster. */
static void make_quarry(Zone *z) {
    zalloc(z, 154, 210);
    wrect(z, 0, 0, z->w, z->h, T_ROCK);
    static const Hall r[] = {{62, 180, 30, 24}, {14, 168, 30, 24}, {14, 128, 30, 26}, {110, 168, 30, 24}, {110, 128, 30, 26}, {54, 122, 46, 36}, {62, 100, 30, 16},
                             {6, 66, 38, 24}, {12, 26, 30, 26}, {56, 26, 40, 28}, {56, 66, 40, 22}, {110, 66, 30, 22}, {106, 8, 42, 42}};
    static const u8 ways[][4] = {{72, 156, 10, 26}, {42, 180, 22, 10}, {90, 180, 22, 10}, {24, 152, 10, 18}, {120, 152, 10, 18}, {42, 135, 14, 10}, {98, 135, 14, 10}, {72, 114, 10, 10},
                                 {22, 50, 10, 18}, {40, 34, 18, 10}, {94, 34, 14, 10}, {42, 72, 16, 10}, {94, 72, 18, 10}, {70, 52, 12, 16}, {120, 48, 12, 20}, {72, 202, 10, 8}};
    for (int i = 0; i < LEN(r); i++) hewn(z, r[i].x, r[i].y, r[i].w, r[i].h, i == 0 || i == 6 || i == 7 ? 1 : 3, 500 + (u32)i);
    for (int i = 0; i < LEN(ways); i++) wrect(z, ways[i][0], ways[i][1], ways[i][2], ways[i][3], T_CAVE);
    wblob(z, 77, 140, 9, 6, T_WATER, 520); wblob(z, 134, 178, 4, 3, T_WATER, 521); wblob(z, 76, 40, 7, 4, T_WATER, 522); wblob(z, 18, 134, 3, 3, T_WATER, 523);
    wrect(z, 75, 176, 4, 34, T_COBBLE); wrect(z, 115, 16, 24, 24, T_COBBLE);       /* the way in; and the Quarrymaster's floor */
    zsolid(z);
    hall_posts(z, r, LEN(r), PR_POST);
    static const u8 tor[][2] = {{71, 168}, {82, 168}, {52, 179}, {101, 179}, {23, 161}, {34, 161}, {119, 161}, {130, 161}, {48, 134}, {105, 134}, {71, 119}, {82, 119}, {21, 59}, {32, 59}, {49, 33}, {101, 33}, {48, 71}, {102, 71}, {69, 59}, {82, 59}, {119, 57}, {132, 57}, {71, 205}, {82, 205}};
    for (int i = 0; i < LEN(tor); i++) if (!blocked(z, tor[i][0], tor[i][1])) wprop(z, PR_TORCH, tor[i][0], tor[i][1], 0, 0);
    wprop(z, PR_WAYSTONE, 87, 196, 1, 1); wprop(z, PR_WAYSTONE, 36, 82, 1, 1);
    for (int i = 0; i < 260; i++) {
        int x = 3 + (int)(whash((u32)i, 1, 530) % 148), y = 3 + (int)(whash((u32)i, 2, 530) % 204);
        if (!blocked(z, x, y) && tile_at(z, x, y) == T_CAVE && near_tile(z, x, y, T_ROCK, 3)) wprop(z, i % 4 ? PR_CRATE : PR_STONE, x, y, 0, 0);
    }
    z->ex[z->nex++] = hall_out(77, 207, Z_DOWN, 98, 12);
    hall_stairs(z, Z_QUARRY, 77, 105, 17, 68, I_PITKEY);
    static const Spawn sp[] = {{M_BAT2, 29, 180, 9, 4}, {M_DIGGER, 28, 140, 9, 5}, {M_BAT2, 124, 180, 9, 4}, {M_DIGGER, 125, 140, 9, 5}, {M_DIGGER, 64, 130, 6, 3}, {M_DIGGER, 91, 151, 6, 3}, {M_FOREMAN, 77, 127, 2, 1},
                               {M_DIGGER, 27, 38, 10, 5}, {M_STONE, 64, 34, 6, 4}, {M_BAT2, 88, 46, 7, 4}, {M_STONE, 76, 77, 10, 5}, {M_DIGGER, 125, 77, 9, 5}, {M_MASTER, 127, 26, 1, 1}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
/* The Singing Caves: where the sea has been at the headland for longer than anybody has been counting. Above, a lake and a
 * bridge the lamp keepers built when they still kept their oil here; below, for as long as the tide is out, the great hollow
 * where the note comes from, and Old Lanternback, who has all their lamps. */
static void make_caves(Zone *z) {
    zalloc(z, 164, 208);
    wrect(z, 0, 0, z->w, z->h, T_ROCK);
    static const Hall r[] = {{62, 176, 38, 24}, {12, 160, 38, 30}, {110, 160, 38, 30}, {50, 124, 62, 42}, {10, 110, 32, 32}, {120, 110, 32, 32}, {66, 98, 30, 18},
                             {6, 64, 42, 24}, {56, 28, 48, 54}, {10, 10, 34, 36}, {112, 8, 44, 46}, {112, 66, 38, 22}};
    static const u8 rough[] = {2, 6, 6, 6, 6, 6, 1, 1, 6, 6, 3, 5};
    static const u8 ways[][4] = {{74, 162, 12, 16}, {48, 178, 16, 10}, {98, 178, 14, 10}, {22, 138, 12, 24}, {128, 138, 12, 24}, {40, 128, 14, 10}, {108, 128, 14, 10}, {75, 114, 12, 12},
                                 {26, 42, 12, 24}, {42, 32, 16, 10}, {46, 70, 14, 10}, {100, 70, 14, 10}, {100, 34, 14, 10}, {124, 50, 14, 18}, {75, 198, 10, 10}};
    for (int i = 0; i < LEN(r); i++) hewn(z, r[i].x, r[i].y, r[i].w, r[i].h, rough[i], 600 + (u32)i);
    for (int i = 0; i < LEN(ways); i++) wrect(z, ways[i][0], ways[i][1], ways[i][2], ways[i][3], T_CAVE);
    /* the sea has brought its sand in, and left some of itself */
    for (int y = 2; y < z->h - 2; y++) for (int x = 2; x < z->w - 2; x++) if (tile_at(z, x, y) == T_CAVE && patch(x, y, 19, 620) > 132) wset(z, x, y, T_SAND);
    wblob(z, 81, 145, 20, 11, T_WATER, 621); wblob(z, 26, 172, 7, 5, T_WATER, 622); wblob(z, 132, 178, 7, 5, T_WATER, 623); wblob(z, 136, 126, 6, 5, T_WATER, 624);
    wblob(z, 80, 54, 17, 16, T_WATER, 625); wblob(z, 26, 26, 7, 6, T_WATER, 626); wblob(z, 134, 76, 5, 4, T_WATER, 627);
    wblob(z, 80, 54, 8, 7, T_SAND, 628);
    for (int y = 126; y < 164; y++) for (int x = 78; x < 84; x++) if (tile_at(z, x, y) == T_WATER) wset(z, x, y, T_BRIDGE);
    for (int y = 32; y < 80; y++) for (int x = 78; x < 83; x++) if (tile_at(z, x, y) == T_WATER) wset(z, x, y, T_BRIDGE);
    wrect(z, 78, 172, 4, 36, T_COBBLE);
    zsolid(z);
    hall_posts(z, r, LEN(r), PR_COLUMN);
    static const u8 tor[][2] = {{73, 176}, {87, 176}, {76, 162}, {85, 162}, {50, 176}, {110, 176}, {72, 116}, {89, 116}, {44, 127}, {116, 127}, {24, 64}, {39, 64}, {46, 68}, {106, 69}, {106, 33}, {122, 55}, {139, 55}, {74, 204}, {85, 204}};
    for (int i = 0; i < LEN(tor); i++) if (!blocked(z, tor[i][0], tor[i][1])) wprop(z, PR_TORCH, tor[i][0], tor[i][1], 0, 0);
    wprop(z, PR_WAYSTONE, 91, 192, 1, 1); wprop(z, PR_WAYSTONE, 38, 80, 1, 1);
    /* half way over, on the island, stands one of the keepers' lamps */
    if (!blocked(z, 75, 52)) wprop(z, PR_LAMP, 75, 52, 0, 0);
    if (!blocked(z, 85, 56)) wprop(z, PR_BOAT, 85, 58, 3, 1);
    for (int i = 0; i < 320; i++) {
        int x = 3 + (int)(whash((u32)i, 1, 630) % 158), y = 3 + (int)(whash((u32)i, 2, 630) % 202);
        if (blocked(z, x, y) || tile_at(z, x, y) == T_COBBLE || tile_at(z, x, y) == T_BRIDGE) continue;
        if (abs(x - 19) < 4 && y > 60 && y < 76) continue;      /* the foot of the stair */
        if (near_tile(z, x, y, T_ROCK, 3)) wprop(z, i % 5 == 0 ? PR_CRATE : PR_STONE, x, y, 0, 0); else if (tile_at(z, x, y) == T_SAND && i % 3 == 0) wprop(z, PR_DRIFT, x, y, 0, 0);
    }
    z->ex[z->nex++] = hall_out(80, 205, Z_SHORE, 138, 12);
    hall_stairs(z, Z_CAVES, 81, 103, 19, 66, KEY_TIDE);
    static const Spawn sp[] = {{M_ECHO, 40, 168, 8, 4}, {M_ECHO, 122, 168, 8, 5}, {M_BELL, 24, 124, 9, 4}, {M_CORAL, 130, 116, 8, 4}, {M_ECHO, 60, 158, 7, 4}, {M_BELL, 102, 132, 7, 4},
                               {M_CORAL, 32, 40, 8, 4}, {M_BELL, 18, 18, 7, 3}, {M_ECHO, 64, 74, 7, 4}, {M_CORAL, 98, 34, 6, 3}, {M_BELL, 80, 52, 6, 3}, {M_CORAL, 120, 84, 7, 4}, {M_LANTERN, 134, 28, 1, 1}};
    for (int i = 0; i < LEN(sp); i++) z->sp[z->nsp++] = sp[i];
}
#endif
