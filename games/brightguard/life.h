/* What makes the land live: grass and small plants, moving water, the shadows
 * of clouds, weather, and what flies about by day and by night. All of it is
 * drawing only and comes out of the map and the clock, so everyone in a world
 * sees much the same and nothing has to be sent or saved. */
#ifndef VW_LIFE_H
#define VW_LIFE_H
#include "battle.h"

/* ---------- small things on the ground ---------- */
enum { D_TUFT, D_TALL, D_FERN, D_CLOVER, D_BLOOM, D_CAP, D_PEBBLE, D_LEAVES, D_LILY, D_RUBBLE, D_GLOWCAP, NDECOR };
enum { DCW = 40, DCH = 36 };                              /* all of them on one sheet, so that they go out together; a cell of it */
static SDL_Texture *decor_tex, *wave_tex, *cloud_tex;
static int decor_w[NDECOR], decor_h[NDECOR];
static void blade_px(float x, float y, float tx, float ty, u32 lo, u32 hi) { for (int i = 0; i <= 10; i++) { float u = i / 10.0f; pset((int)(x + (tx - x) * u * u), (int)(y + (ty - y) * u), mix(lo, hi, u)); } }
static void make_decor(int k, int v) {
    u32 s = (u32)(k * 57 + v * 13 + 5);
#define R_(i, m) (int)(whash((u32)(i), s, 91) % (u32)(m))
    static const u32 BL[4] = {PX(255, 226, 120), PX(250, 150, 176), PX(186, 170, 255), PX(250, 250, 255)};
    switch (k) {
    case D_TUFT: cv_new(14, 10); for (int i = 0; i < 7; i++) blade_px(3 + i * 1.3f, 9, 1.0f + i * 2.0f, 1 + (float)R_(i, 5), PX(62, 122, 58), i & 1 ? PX(156, 206, 96) : PX(118, 178, 78)); break;
    case D_TALL: cv_new(18, 18); for (int i = 0; i < 11; i++) { float tx = 1 + i * 1.6f; int ty = 1 + R_(i, 7); blade_px(5 + i * 0.8f, 17, tx, (float)ty, PX(74, 122, 54), i % 3 ? PX(186, 196, 92) : PX(140, 184, 80)); if (i % 3 == 0) box((int)tx, ty, 1, 4, PX(226, 200, 122)); } break;
    case D_FERN: cv_new(20, 13); for (int i = -3; i <= 3; i++) for (int j = 0; j < 9; j++) { float u = j / 8.0f; int x = (int)(10 + i * 3.0f * u), y = (int)(12 - (11 - abs(i) * 2.2f) * sinf(u * 2.2f)); pset(x, y, PX(58, 118, 66)); if (j > 1) { pset(x - 1, y + 1, PX(84, 152, 78)); pset(x + 1, y, PX(112, 178, 88)); } } break;
    case D_CLOVER: cv_new(14, 7); for (int i = 0; i < 9; i++) { int x = R_(i, 11), y = 1 + R_(i + 20, 4); box(x, y, 2, 2, i & 1 ? PX(84, 156, 80) : PX(108, 180, 88)); pset(x, y, PX(150, 208, 116)); } if (v & 1) pset(R_(3, 10) + 1, 1, PX(255, 255, 255)); break;
    case D_BLOOM: cv_new(16, 12); for (int i = 0; i < 5; i++) { int x = 2 + R_(i, 11), y = 2 + R_(i + 9, 5); box(x, y, 1, 11 - y, PX(74, 132, 62)); u32 c = BL[v]; pset(x - 1, y, c); pset(x + 1, y, c); pset(x, y - 1, c); pset(x, y + 1, mul(c, 0.8f)); pset(x, y, v == 0 ? PX(214, 130, 60) : PX(255, 226, 130)); } break;
    case D_CAP: cv_new(14, 10); for (int i = 0; i < 2 + (v & 1); i++) { int x = 3 + i * 4, y = 4 + R_(i, 3); Ramp c = ramp(v > 1 ? PX(214, 84, 66) : PX(196, 146, 96)); box(x, y, 2, 9 - y, PX(240, 226, 200)); ell(x + 1, (float)y, 3, 2.2f, c); if (v > 1) { pset(x - 1, y - 1, PX(255, 246, 230)); pset(x + 2, y, PX(255, 246, 230)); } } outline(); break;
    case D_PEBBLE: cv_new(14, 8); for (int i = 0; i < 3; i++) ell(3.0f + i * 4, 5 - (float)R_(i, 2), 1.8f + 0.5f * R_(i + 5, 3), 1.6f, ramp(PX(168, 160, 156))); break;
    case D_LEAVES: cv_new(18, 9); for (int i = 0; i < 9; i++) { int x = R_(i, 16), y = R_(i + 30, 8); u32 c = i % 3 == 0 ? PX(214, 126, 52) : i % 3 == 1 ? PX(196, 92, 50) : PX(222, 176, 70); pset(x, y, c); pset(x + 1, y, mul(c, 0.8f)); } break;
    case D_LILY: { cv_new(18, 10); Ramp g = ramp(PX(82, 158, 92)); ell(6, 5, 5, 2.8f, g); ell(13, 7, 3.6f, 2, g); tri(6, 5, 12, 4, 12, 7, 0); if (v & 1) { ell(6, 3.4f, 2.4f, 1.8f, ramp(PX(255, 170, 200))); pset(6, 3, PX(255, 236, 150)); } break; }
    case D_RUBBLE: cv_new(16, 9); for (int i = 0; i < 4; i++) { int x = R_(i, 12), y = 3 + R_(i + 7, 4); slab(x, y, 3 + R_(i, 2), 3, ramp(PX(104, 96, 126))); } break;
    default: { cv_new(14, 11); for (int i = 0; i < 3; i++) { int x = 2 + i * 4, y = 3 + R_(i, 4); box(x, y, 1, 10 - y, PX(150, 190, 196)); ell(x + 0.5f, (float)y, 2.6f, 2, ramp(PX(96, 214, 214))); } break; }
    }
#undef R_
}
static void make_life(void) {
    make_solids();
    static u32 clear[DCW * 4 * DCH * NDECOR];
    if ((decor_tex = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, DCW * 4, DCH * NDECOR))) { SDL_UpdateTexture(decor_tex, NULL, clear, DCW * 4 * 4); SDL_SetTextureBlendMode(decor_tex, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(decor_tex, SDL_ScaleModeNearest); }
    for (int k = 0; k < NDECOR; k++) for (int v = 0; v < 4; v++) {
        make_decor(k, v); decor_w[k] = cv.w; decor_h[k] = cv.h;
        SDL_Rect r = {v * DCW, k * DCH, cv.w * 2, cv.h * 2};
        if (decor_tex) SDL_UpdateTexture(decor_tex, &r, cv_up(), cv.w * 8);
    }
    static u32 b[128 * 128];
    /* light on water: thin bright lines where two waves meet; it repeats every 64 */
    for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) {
        float u = x * 6.2831853f / 64, w = y * 6.2831853f / 64, q = fabsf(sinf(u + 1.4f * sinf(w) + 0.6f * sinf(2 * u + w)) + sinf(2 * w + 1.2f * sinf(u + w))), a = clampf(1 - q * 3.2f, 0, 1);
        b[y * 128 + x] = (a > 0.72f ? 0x90FFFFFFu : a > 0.45f ? 0x40D8F6FFu : 0x00FFFFFFu);
    }
    if ((wave_tex = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 128, 128))) { SDL_UpdateTexture(wave_tex, NULL, b, 128 * 4); SDL_SetTextureBlendMode(wave_tex, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(wave_tex, SDL_ScaleModeNearest); }
    /* a cloud's shadow, soft at the edge */
    for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) { float d = hypotf(x - 63.5f, (y - 63.5f) * 1.25f) / 64, n = (NOISE(2, x * 2, y * 2) + NOISE(1, x * 2, y * 2) * 0.5f) / 383.0f; b[y * 128 + x] = (u32)(255 * glide((1.05f - d - n * 0.55f) * 2.6f)) << 24 | 0x182848u; }
    if ((cloud_tex = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, 128, 128))) { SDL_UpdateTexture(cloud_tex, NULL, b, 128 * 4); SDL_SetTextureBlendMode(cloud_tex, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(cloud_tex, SDL_ScaleModeLinear); }
}
/* what grows on this tile, or -1; the same every time */
static int decor_at(const Zone *z, int tx, int ty, int *var, float *x, float *y) {
    if (tx < 0 || ty < 0 || tx >= z->w || ty >= z->h) return -1;
    int t = z->t[ty * z->w + tx], k = -1;
    u32 h = whash((u32)tx, (u32)ty, 131), q = h % 100;
    if (t == T_GRASS || t == T_MEADOW) {
        if (blocked(z, tx, ty)) return -1;
        if (snowy(my_zone)) { if (q >= 7) return -1; k = q < 4 ? D_PEBBLE : D_TUFT; goto grown; }
        int wood = wnoise(tx, ty, 8, 48) > 150, lush = wnoise(tx, ty, 5, 133);
        if (t == T_MEADOW && my_zone == Z_DOWN) k = q < 52 ? D_TALL : q < 60 ? D_BLOOM : -1;       /* long grass, for the wind */
        else if (t == T_MEADOW) k = q < 34 ? D_TALL : q < 50 ? D_BLOOM : q < 58 ? D_TUFT : -1;
        else if (wood) k = q < 18 ? D_FERN : q < 30 ? D_LEAVES : q < 37 ? D_CAP : q < 50 ? D_TUFT : -1;
        else k = lush > 150 ? (q < 24 ? D_TUFT : q < 38 ? D_CLOVER : q < 48 ? D_BLOOM : q < 54 ? D_TALL : -1) : q < 20 ? D_TUFT : q < 26 ? D_CLOVER : q < 29 ? D_PEBBLE : -1;
    } else if (t == T_PATH) k = q < 7 ? D_PEBBLE : -1;
    else if (t == T_WATER) k = !halls(my_zone) && my_zone != Z_SHORE && !snowy(my_zone) && q < 15 && (tile_at(z, tx + 1, ty) != T_WATER || tile_at(z, tx - 1, ty) != T_WATER || tile_at(z, tx, ty + 2) != T_WATER) ? D_LILY : -1;
    else if (t == T_SAND) k = q < 6 ? D_PEBBLE : -1;
    else if (t == T_MUD) k = q < 12 ? D_TALL : q < 22 ? D_PEBBLE : -1;
    else if (t == T_CAVE) k = q < 9 ? D_RUBBLE : q < (my_zone == Z_QUARRY ? 11 : 14) ? D_GLOWCAP : -1;
    if (k < 0) return -1;
grown:
    *var = h >> 9 & 3; *x = tx * TILE + 2 + (h >> 12 & 11); *y = ty * TILE + 4 + (h >> 17 & 11);
    return k;
}
/* it bends in the wind, and where somebody walks through */
static float decor_sway(int k, float x, float y, float t, float wind) {
    if (k > D_FERN && k != D_BLOOM) return 0;
    float s = sinf(t * (1.3f + wind) + x * 0.045f + y * 0.02f) * (0.8f + 1.6f * wind), dx = x - my_x, dy = y - my_y, d = dx * dx + dy * dy;
    if (d < 170) s += (dx < 0 ? -1 : 1) * 3.0f * (1 - d / 170);
    return s;
}
#if SDL_VERSION_ATLEAST(2, 0, 18)
/* walked among, it keeps its place and its sides: two sheets that cross, or one that lies on the ground */
static void decor_sheet(SDL_Texture *t, int k, int v, const P3 *p, SDL_Color c) {
    static const u8 N[6] = {0, 1, 2, 0, 2, 3};
    SDL_Vertex q[4];
    for (int i = 0; i < 4; i++) {
        if (cam_see(p[i].x, p[i].y, p[i].h, &q[i].position.x, &q[i].position.y, NULL) <= 0) return;
        q[i].tex_coord = (SDL_FPoint){(v * DCW + (i == 1 || i == 2 ? decor_w[k] * 2 - 0.5f : 0.5f)) / (DCW * 4), (k * DCH + (i > 1 ? decor_h[k] * 2 - 0.5f : 0.5f)) / (DCH * NDECOR)}; q[i].color = c;
    }
    if (gvt != t) { gsend(); gvt = t; }
    if (ngvb + 6 > LEN(gvb)) gsend();
    for (int i = 0; i < 6; i++) gvb[ngvb++] = q[N[i]];
}
static void decor_stands(SDL_Texture *t, int k, int v, float x, float y, float s, SDL_Color c) {
    float w = decor_w[k] / 2.0f * (k == D_CAP ? 0.6f : 1), h = decor_h[k] * (k == D_CAP ? 0.6f : 1), a = (whash((u32)(int)x, (u32)(int)y, 58) & 63) * 0.0982f, ca = cosf(a), sa = sinf(a);
    if (k == D_CLOVER || k == D_PEBBLE || k == D_LEAVES || k == D_LILY || k == D_RUBBLE) {
        float d = h * 0.8f, X[4] = {-w, w, w, -w}, Y[4] = {-d, -d, d, d};
        P3 p[4];
        for (int i = 0; i < 4; i++) p[i] = (P3){x + X[i] * ca - Y[i] * sa, y + X[i] * sa + Y[i] * ca, 0.6f, 0, 0};
        decor_sheet(t, k, v, p, c); return;
    }
    for (int i = 0; i < 2; i++) { float dx = (i ? -sa : ca) * w, dy = (i ? ca : sa) * w; decor_sheet(t, k, v, (P3[4]){{x - dx + s, y - dy, h, 0, 0}, {x + dx + s, y + dy, h, 0, 0}, {x + dx, y + dy, 0, 0, 0}, {x - dx, y - dy, 0, 0, 0}}, c); }
}
#endif
static void draw_decor(int k, int v, float x, float y, float t, float wind, u32 lc, float a) {
    SDL_Texture *tx = smooth(decor_tex);
    float w = decor_w[k], h = decor_h[k], s = decor_sway(k, x, y, t, wind);
    if (!tx || a <= 0) return;
    if (k == D_GLOWCAP) lc = PX(235, 245, 255);
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (bc.on) { SDL_SetTextureColorMod(tx, 255, 255, 255); SDL_SetTextureAlphaMod(tx, 255); decor_stands(tx, k, v, x, y, s, lit(lc, 1, a)); return; }
#endif
    SDL_SetTextureColorMod(tx, (u8)cr(lc), (u8)cg(lc), (u8)cb(lc)); SDL_SetTextureAlphaMod(tx, (u8)(255 * a));
    if (!bc.on && fabsf(s) < 0.5f) { SDL_Rect s0 = {v * DCW, k * DCH, decor_w[k] * 2, decor_h[k] * 2}, d = {(int)(x - w / 2) - cam_x, (int)(y - h) - cam_y, (int)w, (int)h}; SDL_RenderCopy(eg.ren, tx, &s0, &d); return; }
    /* the lower half stands, the upper one leans */
    SDL_Rect lo = {v * DCW, k * DCH + decor_h[k], decor_w[k] * 2, decor_h[k]}, hi = {v * DCW, k * DCH, decor_w[k] * 2, decor_h[k]};
    SDL_FRect d = {lx(x - w / 2), ly(y - h / 2), w * ln.k, h / 2 * ln.k}, u = {lx(x - w / 2 + (bc.on ? s : roundf(s)) * 0.7f), ly(y - h), w * ln.k, h / 2 * ln.k};
    SDL_RenderCopyF(eg.ren, tx, &lo, &d); SDL_RenderCopyF(eg.ren, tx, &hi, &u);
}

/* ---------- weather ---------- */
enum { WX_CLEAR, WX_BREEZE, WX_RAIN, WX_MIST };
static int wx_force = -2;                                 /* for tests: BRIGHTGUARD_WEATHER is 0 to 3 */
static void weather_tick(float dt) {
    pace_tick(dt);
    static int was = -1;
    if (wx_force == -2) { const char *e = getenv("BRIGHTGUARD_WEATHER"); wx_force = e ? atoi(e) : -1; }
    int k = wx_force >= 0 ? wx_force : weather_now();
    float dawn = my_zone != Z_TOWN && daytime > 0.2f && daytime < 0.36f ? 0.55f : 0, e = was < 0 ? 1 : fminf(1, dt * 0.25f);     /* you walk into the weather there is; after that it comes and goes slowly */
    if (indoors(my_zone)) { wx_rain = wx_mist = wx_wind = 0; was = -1; return; }
    was = 1;
    wx_rain += ((k == WX_RAIN) - wx_rain) * e; wx_mist += (fmaxf(k == WX_MIST, dawn) - wx_mist) * e; wx_wind += ((k == WX_BREEZE ? 1.0f : k == WX_RAIN ? 0.7f : 0.2f) - wx_wind) * e;
}
/* the light under it */
static u32 weather_light(u32 lc) { lc = mix(lc, PX(cr(lc) * 176 / 255, cg(lc) * 192 / 255, cb(lc) * 218 / 255), wx_rain * 0.85f); return mix(lc, PX(cr(lc) * 224 / 255, cg(lc) * 232 / 255, cb(lc) * 240 / 255), wx_mist); }

/* ---------- on the ground: water and the shadows of clouds ---------- */
static void ground_life(const Zone *z, float t, float night) {
    if (my_zone == Z_ROOMS) return;
    int cave = halls(my_zone);
    float ox = fmodf(t * 2.6f + 3 * sinf(t * 0.5f), 64), oy = fmodf(t * 1.7f, 64), wa = cave ? 0.3f : 0.62f - 0.25f * night;
    int X0 = cam_x / TILE, X1 = (cam_x + VWw) / TILE, Y0 = cam_y / TILE, Y1 = (cam_y + VWh) / TILE;
    if (bc.on) { X0 = (int)(bc.x / TILE) - 26; X1 = X0 + 52; Y0 = (int)(bc.y / TILE) - 26; Y1 = Y0 + 52; }
#if SDL_VERSION_ATLEAST(2, 0, 18)
    SDL_Color wc = {255, 255, 255, 255};
#endif
    if (wave_tex && reach > 0.6f) {
        SDL_SetTextureAlphaMod(wave_tex, bc.on ? 255 : (u8)(255 * wa));
        for (int y = Y0; y <= Y1; y++) for (int x = X0; x <= X1; x++) if (x >= 0 && y >= 0 && x < z->w && y < z->h && z->t[y * z->w + x] == T_WATER) {
            int u = (x % 4 * TILE + (int)ox) & 63, v = (y % 4 * TILE + (int)oy) & 63;
            if (!bc.on) { SDL_Rect s = {u, v, TILE, TILE}, d = {x * TILE - cam_x, y * TILE - cam_y, TILE, TILE}; SDL_RenderCopy(eg.ren, wave_tex, &s, &d); continue; }
#if SDL_VERSION_ATLEAST(2, 0, 18)
            float sx, sy, dp, k = cam_see(x * TILE + 8, y * TILE + 8, 0, &sx, &sy, &dp), fx = x * TILE, fy = y * TILE;
            if (k <= 0 || dp > 430 * reach || sx < -16 * k || sx > VWw + 16 * k || sy > VWh + 16 * k) continue;
            wc.a = (u8)(255 * wa * clampf((430 * reach - dp) / 160, 0, 1));
            face3(wave_tex, (P3){fx, fy, 0, u / 128.0f, v / 128.0f}, (P3){fx + 16, fy, 0, (u + 16) / 128.0f, v / 128.0f}, (P3){fx + 16, fy + 16, 0, (u + 16) / 128.0f, (v + 16) / 128.0f}, (P3){fx, fy + 16, 0, u / 128.0f, (v + 16) / 128.0f}, 1, 1, wc);
#endif
        }
        gsend();
    }
    float ca = (1 - night) * (1 - wx_rain) * (1 - 0.7f * wx_mist) * 0.20f;
    if (!cave && cloud_tex && reach > 0.9f && ca > 0.02f) for (int i = 0; i < 5; i++) {
        float W = z->w * TILE + 700.0f, H = z->h * TILE + 400.0f, sz = 300 + 60 * (i % 3), x = fmodf(i * W / 5 * 1.7f + t * (7 + 8 * wx_wind), W) - 350, y = fmodf(i * H * 0.37f + 60 + t * 2, H) - 200;
        if (!bc.on) { SDL_FRect d = {x - cam_x, y - cam_y, sz, sz * 0.8f}; if (d.x < VWw && d.x + d.w > 0 && d.y < VWh && d.y + d.h > 0) { SDL_SetTextureAlphaMod(cloud_tex, (u8)(255 * ca)); SDL_RenderCopyF(eg.ren, cloud_tex, NULL, &d); } continue; }
#if SDL_VERSION_ATLEAST(2, 0, 18)
        SDL_SetTextureAlphaMod(cloud_tex, 255); wc.a = (u8)(255 * ca);
        if (hypotf(x + sz / 2 - bc.x, y + sz * 0.4f - bc.y) < 760) for (int a = 0; a < 6; a++) for (int b = 0; b < 5; b++) { float x0 = x + sz * a / 6, x1 = x + sz * (a + 1) / 6, y0 = y + sz * 0.8f * b / 5, y1 = y + sz * 0.8f * (b + 1) / 5; face3(cloud_tex, (P3){x0, y0, 0, a / 6.0f, b / 5.0f}, (P3){x1, y0, 0, (a + 1) / 6.0f, b / 5.0f}, (P3){x1, y1, 0, (a + 1) / 6.0f, (b + 1) / 5.0f}, (P3){x0, y1, 0, a / 6.0f, (b + 1) / 5.0f}, 1, 1, wc); }
#endif
    }
    gsend();
}

/* ---------- in the air ---------- */
static void glow(float x, float y, float r, u32 c, int a);
/* each of these has a place in the land and is drawn in its turn, so that trees, walls and people in front hide it */
enum { FL_MOTE, FL_FIREFLY, FL_BUTTERFLY, FL_LEAF, FL_SPLASH };
typedef struct { float x, y, h, a; u8 kind, var; } Fly;
static Fly flies[160];
static int nflies;
static void fly_add(int kind, int var, float x, float y, float h, float a) { if (nflies < LEN(flies)) flies[nflies++] = (Fly){x, y, h, a, (u8)kind, (u8)var}; }
static float around(float v, float mid, float span) { v = fmodf(v - mid, span); return mid + (v < 0 ? v + span : v) - span / 2; }      /* repeats every span, and always lies about mid */
static void flies_now(const Zone *z, float t, float night) {
    int cave = indoors(my_zone);
    nflies = 0;
    /* small lives keep to a grid of squares, so that they stay where they belong as you walk */
    for (int gy = (int)my_y / 64 - 3; gy <= (int)my_y / 64 + 3; gy++) for (int gx = (int)my_x / 64 - 4; gx <= (int)my_x / 64 + 4; gx++) {
        u32 h = whash((u32)gx + 99, (u32)gy + 99, 17);
        float x = gx * 64 + (h & 63), y = gy * 64 + (h >> 6 & 63), p = (h >> 12 & 255) * 0.0246f;
        int tl = tile_at(z, (int)floorf(x / TILE), (int)floorf(y / TILE));
        if (my_zone == Z_ROOMS && (room_at((int)x / TILE, (int)y / TILE) != my_room() || tile_at(z, (int)x / TILE, (int)y / TILE) == T_ROCK)) continue;
        if (cave) { fly_add(FL_MOTE, 0, x + 26 * sinf(t * 0.21f + p), y + 14 * sinf(t * 0.16f + p * 2), 14 + 22 * (0.5f + 0.5f * sinf(t * 0.3f + p)), (60 + 50 * sinf(t + p)) / 255); continue; }
        if (tl == T_ROCK || tl == T_COBBLE || wx_rain >= 0.3f || snowy(my_zone)) continue;
        if (night > 0.45f && h % 3 != 0) {
            float a = sinf(t * 1.7f + p * 3);
            if (a > 0.05f) fly_add(FL_FIREFLY, 0, x + 22 * sinf(t * 0.5f + p) + 9 * sinf(t * 1.3f + p * 2), y + 12 * sinf(t * 0.4f + p * 3), 9 + 7 * sinf(t * 0.9f + p), a);
        } else if (night < 0.3f && h % 4 == 0 && (tl == T_MEADOW || tl == T_GRASS))
            fly_add(FL_BUTTERFLY, h >> 20 & 1 ? 0 : 1 + (h >> 21 & 1), x + 30 * sinf(t * 0.43f + p) + 8 * sinf(t * 1.7f + p), y + 17 * sinf(t * 0.61f + p * 2), 13 + 5 * sinf(t * 1.9f + p), fabsf(sinf(t * 11 + p)));
    }
    if (cave) return;
    if (bc.on && !snowy(my_zone) && wx_wind > 0.35f && wx_rain < 0.5f) for (int i = 0; i < (int)(40 * wx_wind); i++) {      /* leaves on the wind, blown through between the trees */
        float p = i * 37.7f;
        fly_add(FL_LEAF, i % 3, around(p * 13 + t * (46 + i % 5 * 9), my_x, 520), around(p * 29 + 14 * sinf(t * 0.7f + p), my_y, 520), 8 + fmodf(p * 3, 44) + 6 * sinf(t * 2.3f + p), sinf(t * 6 + p));
    }
    if (wx_rain > 0.03f && !snowy(my_zone)) for (int i = 0; i < (int)(26 * wx_rain); i++) {      /* where the drops land */
        float q = t * 2.4f + i * 0.37f; u32 h = whash((u32)i, (u32)floorf(q), 31);
        fly_add(FL_SPLASH, 0, my_x + (int)(h % 420) - 210, my_y + (int)(h / 420 % 260) - 150, 0, q - floorf(q));
    }
}
static void draw_fly(const Fly *f, float night) {
    float x = f->x, y = f->y, h = f->h, a = f->a;
    lens_at(x, y);
    if (ln.k <= 0) return;
    switch (f->kind) {
    case FL_MOTE: lrect(x - 0.5f, y - h, 1, 1, RGBA(200, 190, 230, (u8)(255 * a))); break;
    case FL_FIREFLY: glow(x, y - h, 9, PX(190, 255, 110), (int)(170 * a * night)); lrect(x - 0.75f, y - h, 1.5f, 1.5f, RGBA(236, 255, 170, (u8)(255 * a))); break;
    case FL_BUTTERFLY: {
        static const Col BF[3] = {{255, 240, 170, 255}, {255, 190, 120, 255}, {190, 214, 255, 255}};
        Col c = BF[f->var];
        for (int k = -1; k <= 1; k += 2) { float u = 2.2f * a, l = 1.4f * a; lrect(k < 0 ? x - 0.3f - u : x + 0.3f, y - h - 1.6f, u, 1.5f, c); lrect(k < 0 ? x - 0.3f - l : x + 0.3f, y - h, l, 1.1f, RGB(c.r * 7 / 8, c.g * 5 / 8, c.b * 5 / 8)); }
        lrect(x - 0.3f, y - h - 1.4f, 0.6f, 2.4f, RGB(60, 44, 54)); break;
    }
    case FL_LEAF: lrect(x - 1, y - h, a > 0 ? 2.2f : 1.4f, a > 0 ? 0.9f : 1.6f, f->var == 0 ? RGB(222, 150, 62) : f->var == 1 ? RGB(142, 178, 78) : RGB(204, 106, 58)); break;
    default: { float w = 1.5f + 4 * a; lrect(x - w / 2, y, w, 1 / fmaxf(1, ln.k), RGBA(214, 232, 250, (u8)(150 * (1 - a)))); }
    }
}
/* the weather between the land and the eye */
static void air_life(float t, float night) {
    if (indoors(my_zone)) return;
    float hy = bc.on ? horizon() : 0;
    if (snowy(my_zone)) {                               /* it is always snowing a little, and when it rains elsewhere, a lot */
        SDL_FRect r[260];
        int n = 70 + (int)(190 * wx_rain), nr = 0;
        for (int i = 0; i < n; i++) {
            u32 h = whash((u32)i, 5, 37);
            float d = 0.5f + (h >> 20 & 7) * 0.14f, y = fmodf(t * (26 + 30 * wx_wind + 22 * wx_rain) * d + (h & 1023) * (VWh > 300 ? 3 : 1), VWh + 10.0f) - 5, x = fmodf((float)(h >> 9 & 1023) - t * (8 + 70 * wx_wind) * d + 7 * sinf(t * 1.1f + (float)(h & 63)) + 1e5f, VWw + 8.0f) - 4;
            float s = d > 1.1f ? 2 : d > 0.8f ? 1.5f : 1;
            r[nr++] = (SDL_FRect){x, y, s, s};
        }
        SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(eg.ren, 255, 255, 255, (u8)(230 - 70 * night)); SDL_RenderFillRectsF(eg.ren, r, nr);
        eg_rect(0, 0, VWw, VWh, RGBA(196, 210, 236, (u8)(56 * wx_rain)));
    }
    /* leaves on the wind, seen from above */
    else if (!bc.on && wx_wind > 0.35f && wx_rain < 0.5f) for (int i = 0; i < (int)(16 * wx_wind); i++) {
        float p = i * 37.7f, u = fmodf(t * (46 + i % 5 * 9) + p * 11, VWw + 40.0f) - 20, v = fmodf(p * 5 + t * 14, VWh - 10.0f) + 9 * sinf(t * 2.3f + p);
        Col c = i % 3 == 0 ? RGB(222, 150, 62) : i % 3 == 1 ? RGB(142, 178, 78) : RGB(204, 106, 58);
        eg_rect((int)u, (int)v, sinf(t * 6 + p) > 0 ? 3 : 2, sinf(t * 6 + p) > 0 ? 1 : 2, c);
    }
    if (wx_mist > 0.03f) {
        Col m = {(u8)(224 - 110 * night), (u8)(234 - 104 * night), (u8)(238 - 70 * night), 0};
        for (int y = (int)fmaxf(0, hy - 66); y < VWh; y += 4) { float a = bc.on ? clampf(1 - fabsf(y - hy - 4) / 70, 0, 1) * 0.62f : 0.16f + 0.10f * sinf(y * 0.06f + t * 0.4f); m.a = (u8)(255 * a * wx_mist); eg_rect(0, y, VWw, 4, m); }
    }
    if (wx_rain > 0.03f && !snowy(my_zone)) {
        SDL_FRect r[220];
        int n = (int)(110 * wx_rain), nr = 0;
        Col c = RGBA(196, 220, 246, (u8)(120 - 30 * night));
        for (int i = 0; i < n; i++) {
            u32 h = whash((u32)i, 3, 29);
            float sp = 330 + (h >> 10 & 127), y = fmodf(t * sp + (h & 1023) * (VWh > 300 ? 3 : 1), VWh + 22.0f) - 16, x = fmodf((float)(h >> 7 & 1023) - t * 60 - y * 0.16f + 1e5f, VWw + 20.0f) - 10;
            int l = 5 + (h >> 20 & 3) * 2;
            r[nr++] = (SDL_FRect){floorf(x), floorf(y), 1, (float)(l / 2)}; r[nr++] = (SDL_FRect){floorf(x) - 1, floorf(y) + l / 2, 1, (float)(l / 2)};
        }
        SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(eg.ren, c.r, c.g, c.b, c.a); SDL_RenderFillRectsF(eg.ren, r, nr);
        eg_rect(0, 0, VWw, VWh, RGBA(70, 90, 130, (u8)(26 * wx_rain)));
    }
}
#endif
