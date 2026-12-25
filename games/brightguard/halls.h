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
/* timber posts in the corners of a hall, lights between them */
static void hall_posts(Zone *z, const Hall *r, int n) {
    for (int i = 0; i < n; i++) {
        int x0 = r[i].x + 3, y0 = r[i].y + 4, x1 = r[i].x + r[i].w - 4, y1 = r[i].y + r[i].h - 3;
        for (int k = 0; k < 4; k++) if (!blocked(z, k & 1 ? x1 : x0, k & 2 ? y1 : y0)) wprop(z, PR_POST, k & 1 ? x1 : x0, k & 2 ? y1 : y0, 1, 1);
        for (int k = 0; k < 4; k++) { int x = k & 1 ? x1 - 5 : x0 + 5, y = k & 2 ? y1 + 1 : y0 - 2; if (!blocked(z, x, y)) wprop(z, PR_TORCH, x, y, 0, 0); }
    }
}
/* a stair down at x, y, and the one up at X, Y that it comes out by; key: what opens it */
static void hall_stairs(Zone *z, int zone, int x, int y, int X, int Y, int key) {
    wprop(z, PR_STAIRWELL, x, y, 0, 0); wprop(z, PR_STAIRS, X, Y, 0, 0); z->pr[z->npr - 1].var = 1;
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
    hall_posts(z, r, LEN(r));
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
#endif
