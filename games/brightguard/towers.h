/* Inside the towers. They are round, so their walls don't follow the tiles
 * like those of the houses (land.h) but stand in a ring: stone all the way up,
 * with the door to the south on the ground floor and the window over it on the
 * floor above, where they are outside. */
#ifndef VW_TOWERS_H
#define VW_TOWERS_H
enum { TWH = 118, TSIDES = 16, TBAY = 56 };              /* how high they are painted; the bay with the door or the window: two sides wide */
#define TOWER_IN 72.0f                                  /* from the middle of the room to its wall */
static u32 tower_wall_px(int what, int kind, int dark, int x, int y) {      /* what: 0 stone, 1 a window in its middle, 2 a door */
    int row = y / 12, a = (x + (row & 1) * 8) % 16, v = y % 12, mx = abs(x * 2 - 127) / 2;
    u32 c = mul(kind == PR_MILL ? PX(226, 208, 178) : kind == PR_LIGHT ? PX(222, 218, 212) : PX(200, 188, 184), 0.88f + (whash((u32)((x + (row & 1) * 8) % 128 / 16), (u32)row, 15) & 31) * 0.005f);
    if (a == 0 || v == 0) c = mul(c, 0.8f); else if (v == 1) c = mul(c, 1.06f);
    if (y < 8) return mul(PX(124, 84, 58), y == 7 ? 0.55f : y == 0 ? 1.2f : 0.95f);
    if (what == 2 && y > 40) {                          /* an arch of darker stone, boards, two iron bands and a ring */
        float top = 46 + (mx * mx) * 0.022f;
        if (mx < 24 && y > top - 6) {
            if (mx > 18 || y < top) return mul(PX(150, 140, 146), (y / 9 + mx) % 5 == 0 ? 0.76f : 1);
            if (hypotf(x - 74.0f, y - 84.0f) < 2.6f) return PX(224, 184, 98);
            return abs(y - 62) < 2 || abs(y - 104) < 2 ? PX(84, 84, 98) : mul(PX(150, 98, 62), x % 8 == 5 ? 0.66f : 0.92f + (whash((u32)(x + 3) / 8, 5, 2) & 15) * 0.012f);
        }
    }
    if (what == 1 && mx < 16 && y > 22 && y < 70) {
        if (mx > 12 || y < 26 || y > 65) return mul(PX(140, 96, 64), y > 65 ? 1.25f : 1);
        if (mx == 0 || y == 45) return PX(104, 70, 48);
        float q = (y - 26) / 40.0f;
        if (dark) return whash((u32)x, (u32)y, 23) % 47 == 0 ? PX(236, 236, 255) : mix(PX(30, 38, 84), PX(66, 72, 126), q);
        return x + y > 78 && x + y < 86 ? PX(255, 255, 250) : mix(PX(150, 200, 240), PX(226, 240, 246), q);      /* up here one sees only the sky */
    }
    return y > TWH - 6 ? mul(c, 0.7f) : c;
}
static SDL_Texture *tower_wall(int what, int kind) {
    static SDL_Texture *t[3][3][2];
    int dark = daytime < 0.25f || daytime > 0.8f;
    SDL_Texture **o = &t[what][kind == PR_MILL ? 1 : kind == PR_LIGHT ? 2 : 0][dark];
    if (*o) return *o;
    static u32 b[128 * TWH];
    for (int y = 0; y < TWH; y++) for (int x = 0; x < 128; x++) b[y * 128 + x] = tower_wall_px(what, kind, dark, x, y);
    if ((*o = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 128, TWH))) { SDL_UpdateTexture(*o, NULL, b, 128 * 4); SDL_SetTextureScaleMode(*o, SDL_ScaleModeNearest); }
    return *o;
}
static void round_mid(int k, float *x, float *y) { *x = (ROOMS[k].x + ROOMS[k].w * 0.5f) * TILE; *y = (ROOMS[k].y + ROOMS[k].h * 0.5f) * TILE; }
/* in third-person: the wall all round, but not the part that is behind our back */
static void draw_round(u32 lc) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    int k = my_room();
    float cx, cy;
    if (!is_round(k)) return;
    round_mid(k, &cx, &cy);
    int boards = bc.dist * bc.sp < ROOM_HIGH - 4;
    for (int i = 0; i < TSIDES; i++) {                  /* the first two on either side of the south */
        float a = 1.5707963f + (i - 1) * 6.2831853f / TSIDES, b = a + 6.2831853f / TSIDES, x0 = cx + cosf(a) * TOWER_IN, y0 = cy + sinf(a) * TOWER_IN, x1 = cx + cosf(b) * TOWER_IN, y1 = cy + sinf(b) * TOWER_IN, mx = (x0 + x1) / 2, my = (y0 + y1) / 2, d;
        if (boards) { SDL_Texture *t = tower_wall(0, PR_MILL); face3(t, (P3){cx, cy, ROOM_HIGH, 0.5f, 0.02f}, (P3){x0, y0, ROOM_HIGH, 0.4f, 0.04f}, (P3){x1, y1, ROOM_HIGH, 0.6f, 0.04f}, (P3){cx, cy, ROOM_HIGH, 0.5f, 0.02f}, 6, 6, lit(lc, 0.66f, 1)); }
        if ((eye_x - mx) * (cx - mx) + (eye_y - my) * (cy - my) <= 0) continue;
        cam_see(mx, my, 0, &(float){0}, &(float){0}, &d);
        int bay = i < 2, what = !bay ? 0 : ROOMS[k].down >= 0 ? 1 : 2;
        float u0 = bay ? (64 + (1 - i) * TBAY / 2) / 128.0f : (i % 4) / 4.0f, u1 = bay ? u0 - TBAY / 256.0f : u0 + 0.25f, near_k = d < 200 ? bc.f / fmaxf(d - 10, 20) / 14 : 1;
        SDL_Texture *t = tower_wall(what, ROOMS[k].kind);
        if (t) face3(t, (P3){x0, y0, ROOM_HIGH, u0, 0}, (P3){x1, y1, ROOM_HIGH, u1, 0}, (P3){x1, y1, 0, u1, 1}, (P3){x0, y0, 0, u0, 1}, (int)(30 * near_k), (int)(ROOM_HIGH * near_k / 3), lit(lc, 0.86f - 0.14f * sinf(a + 0.2f) + 0.06f * cosf(a), 1));
    }
    gsend();
#else
    (void)lc;
#endif
}
/* from above: the far half, as much of it as of the walls of the houses */
static void draw_round_flat(u32 lc) {
    int k = my_room();
    float cx, cy;
    if (!is_round(k)) return;
    round_mid(k, &cx, &cy);
    SDL_Texture *t = tower_wall(0, ROOMS[k].kind);
    if (!t) return;
    for (int x = -(int)TOWER_IN; x < (int)TOWER_IN; x += 2) {
        float a = asinf((x + 1) / TOWER_IN), f = 0.78f + 0.22f * cosf(a);
        int y = (int)(cy - cosf(a) * TOWER_IN), u = ((int)(a / 6.2831853f * 4 * 128) + 512) % 128;
        SDL_Rect s = {clampi(u, 0, 126), 0, 2, TWH}, d = {(int)cx + x - cam_x, y - WALL_UP - cam_y, 2, WALL_UP};
        SDL_SetTextureColorMod(t, (u8)(cr(lc) * f), (u8)(cg(lc) * f), (u8)(cb(lc) * f));
        SDL_RenderCopy(eg.ren, t, &s, &d);
        eg_rect(d.x, d.y - 5, 2, 5, RGB((u8)(cr(lc) * 0.58f), (u8)(cg(lc) * 0.55f), (u8)(cb(lc) * 0.57f)));
    }
    for (int i = 0; i < 2; i++) eg_rect((int)cx - cam_x + (i ? (int)TOWER_IN : -(int)TOWER_IN - 7), (int)cy - WALL_UP - 5 - cam_y, 7, WALL_UP + 6, RGB((u8)(cr(lc) * 0.58f), (u8)(cg(lc) * 0.55f), (u8)(cb(lc) * 0.57f)));
    SDL_SetTextureColorMod(t, 255, 255, 255);
}
#endif
