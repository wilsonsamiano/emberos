/* The fight as a scene: when it comes to blows the picture swirls away and a
 * camera swings in low behind the party, with the ground running off to the
 * hills. It is only another way of looking: everyone stands where the map
 * has them and the rules know nothing of it. */
#ifndef VW_BATTLE_H
#define VW_BATTLE_H
#include "stage.h"
#include "afar.h"

static int scenes = 1;                                  /* Menu > Battle view */
static double sc_foe_at;                                /* when there was last someone to fight */
static float sc_in, sc_t, sc_side = 1, swing, swing_t, sc_away, dim_t, dim_a, tall_t, tall;     /* sc_in: 0 to 1 as the camera arrives */
static float sc_yaw;                                    /* where the camera would look without its swings: the party lines up by it */
static u32 dim_c;
static float swirl = -1;                                /* the way in, 0 to 1; the way out counts from 2 to 3 */
static u32 elem_col(int e) { return e == EL_FIRE ? PX(255, 130, 50) : e == EL_FROST ? PX(140, 220, 255) : e == EL_STORM ? PX(250, 240, 120) : PX(190, 255, 200); }
static SDL_Texture *world_tex, *snap_tex, *back_tex[4];
#define SWIRL_IN 0.42f


/* ---------- those who fight ---------- */
static int by_hand(int job) { return job == J_VANGUARD || job == J_DUELIST || job == J_RED; }
/* monsters keep a stride away, and whoever strikes hand to hand leaps in and back */
static void leap(int i, int foe) {
    View *v = &V[i];
    Puppet *p = &P[i];
    static u8 beside[MAXENT];                           /* once in line, they stay in line until they are well away */
    beside[i] = v->type != E_MOB && i != my_ent && hypotf(v->nx - my_x, v->ny - my_y) < (beside[i] ? 220 : 150);
    if (beside[i]) {     /* the party lines up beside you, nobody in front of the monster */
        static const float SLOT[5][2] = {{27, -17}, {40, 12}, {66, -12}, {80, 17}, {104, -4}};
        int n = 0;
        for (int j = 0; j < i; j++) n += j != my_ent && V[j].type && V[j].type != E_MOB && V[j].zone == my_zone;
        float sx = SLOT[n % 5][0] * sc_side, sy = SLOT[n % 5][1], c = cosf(sc_yaw), s = sinf(sc_yaw), ax = sx * c - sy * s, ay = sx * s + sy * c;
        /* those who strike by hand stand round the monster, so that a blow needs no leap across the field */
        if (foe >= 0 && V[foe].type == E_MOB && by_hand(v->kind)) {
            static const float ROUND[4] = {1.15f, -1.15f, 2.1f, -2.1f};
            int k = 0;
            for (int j = 0; j < i; j++) k += j != my_ent && beside[j] && V[j].type && V[j].zone == my_zone && by_hand(V[j].kind) && V[j].target == foe;
            float a = atan2f(my_y - V[foe].y, my_x - V[foe].x) + ROUND[k % 4], far_off = MOBS[V[foe].kind].radius + (is_boss(V[foe].kind) ? 30.0f : 23.0f);
            ax = V[foe].x + cosf(a) * far_off - my_x; ay = V[foe].y + sinf(a) * far_off - my_y;
        }
        while (ax * ax + ay * ay > 100 && !can_stand(&ZN[my_zone], my_x + ax, my_y + ay)) { ax *= 0.85f; ay *= 0.85f; }       /* not inside a wall */
        v->ox = my_x + ax - v->nx; v->oy = my_y + ay - v->ny;
    }
    if (foe < 0) { p->hx *= 0.8f; p->hy *= 0.8f; p->hop = 0; return; }
    const View *f = &V[foe];
    int mob = v->type == E_MOB ? v->kind : f->type == E_MOB ? f->kind : 0;
    float r = MOBS[mob].radius + (is_boss(mob) ? 14.0f : 8.0f);
    if (v->type == E_MOB) {
        float ax = v->nx - (foe == my_ent ? my_x : f->nx), ay = v->ny - (foe == my_ent ? my_y : f->ny), l = hypotf(ax, ay), want = r + 40;
        if (l < 2) { cam_unturn(-0.5f * sc_side, -0.86f, &ax, &ay); l = 1; }
        if (l < want && !(v->flags & EF_DEAD)) { v->ox = ax / l * (want - l); v->oy = ay / l * (want - l); }
    }
    float u = 0, h = 0, dx = f->x - v->x, dy = f->y - v->y, l = hypotf(dx, dy) + 0.01f, gap = fmaxf(0, l - r - 6);
    if (p->an >= AN_HIT1 && p->an <= AN_ART3 && !(v->type != E_MOB && v->kind == J_STRIDER) && !(v->type == E_MOB && v->kind == M_WISP)) {
        const Move *m = who_move(view_who(v), p->an);
        float in = p->t / fmaxf(0.05f, m->hit - 0.03f), out = (p->t - m->hit - 0.12f) / fmaxf(0.1f, m->len - m->hit - 0.12f);
        u = in < 1 ? glide(in) : 1 - glide(out);
        h = in < 1 ? sinf(3.14159f * in) : out > 0 && out < 1 ? sinf(3.14159f * out) * 0.7f : 0;
    }
    p->hx = dx / l * gap * u; p->hy = dy / l * gap * u; p->hop = h * fminf(15, gap * 0.35f);
}

/* ---------- the camera ---------- */
static int scene_foe(void) {                            /* the one the camera has in view, or -1 */
    const View *m = &V[my_ent];
    float within = SCENE ? 190 : 126, bd = 1e9f;
    int f = foe_of(my_ent), best = -1;
    if (m->fly) return -1;
    if (f >= 0 && !(V[f].flags & EF_DEAD) && hypotf(V[f].nx - my_x, V[f].ny - my_y) < within) return f;
    for (int i = FIRSTMOB; i < MAXENT; i++) if (V[i].type == E_MOB && !(V[i].flags & EF_DEAD) && V[i].zone == my_zone && V[i].target < FIRSTMOB) {
        float d = hypotf(V[i].nx - my_x, V[i].ny - my_y);
        if (d < bd && d < (V[i].target == my_ent || V[V[i].target].type == E_COMP ? SCENE ? 110 : 60 : SCENE && (m->flags & EF_ENGAGED) ? 130 : 0)) { bd = d; best = i; }
    }
    return best;
}
static void scene_off(void) { bc.on = follow = 0; swirl = -1; sc_away = 0; swing = swing_t = dim_t = tall_t = tall = 0; }
static void scene_tick(float dt, int panel) {          /* panel: a menu covers the right of the picture */
#if SDL_VERSION_ATLEAST(2, 0, 18)
    static int last_foe = -1;
    int foe = my_ent >= 0 && V[my_ent].type && !(V[my_ent].flags & EF_DEAD) ? scene_foe() : -1;
    /* one that is felled stays in view until the blow has landed and it lies there */
    if (SCENE && last_foe >= 0 && last_foe != foe && V[last_foe].type == E_MOB && V[last_foe].flags & EF_DEAD && V[last_foe].zone == my_zone && (!P[last_foe].was || tall_t > 0 || st_now - P[last_foe].dead_at < 0.7) && !my_moving) foe = last_foe;
    if (swirl >= 0) {
        float was = swirl;
        swirl += dt / (swirl < 2 ? SWIRL_IN : 0.3f);
        if (was < 1 && swirl >= 1) {                    /* and there we are */
            if (foe >= 0) { bc.on = 1; follow = 0; sc_in = 0; cam_sy = 158; sc_side = eg_rand() < 0.5f ? 1 : -1; bc.x = my_x; bc.y = my_y; float a = atan2f(V[foe].y - my_y, V[foe].x - my_x); bc.yaw = a - atan2f(-0.8f, -0.6f * sc_side) + 2.0f * sc_side; bc.dist = 330; cam_set(); }
            swirl = -1;
        } else if (swirl >= 3) swirl = -1;
    }
    /* whoever only runs past the monsters keeps the map */
    static float still, run;
    if (my_moving) { run += dt; still = 0; } else if ((still += dt) > 0.15f) run = 0;
    int fights = my_ent >= 0 && V[my_ent].flags & EF_ENGAGED;
    if (foe >= 0 && !fights && (SCENE ? run > 0.9f : swirl < 0 && still < 0.35f)) foe = -1;
    if (foe >= 0) { sc_foe_at = st_now; last_foe = foe; }
    if (follow && !behind) scene_off();
    if (follow && scenes && foe >= 0) {                 /* already behind you: it only has to come closer */
        float a = atan2f(V[foe].y - my_y, V[foe].x - my_x), l = a - atan2f(-0.78f, 0.62f), r = a - atan2f(-0.78f, -0.62f);
        sc_side = fabsf(wrap_pi(l - bc.yaw)) < fabsf(wrap_pi(r - bc.yaw)) ? -1 : 1;
        sc_yaw = sc_side < 0 ? l : r; sc_in = 0.4f; sc_away = 0; follow = 0;
        sfx(SX_WHOOSH, 0.8f, 0, 0);
    }
    if (behind && !SCENE && swirl < 0) { follow_tick(dt, panel); return; }
    if (!bc.on) {
        if (scenes && swirl < 0 && foe >= 0) { swirl = 0; if (snap_tex) { SDL_SetRenderTarget(eg.ren, snap_tex); SDL_RenderCopy(eg.ren, world_tex, NULL, NULL); eg_to_screen(); } sfx(SX_WHOOSH, 0.8f, 0, 0); }
        return;
    }
    int gone = last_foe < 0 || !V[last_foe].type;
    sc_away = my_moving && foe < 0 && !fights ? sc_away + dt : 0;
    if (my_ent < 0 || !scenes || st_now - sc_foe_at > (V[my_ent].flags & EF_DEAD ? 1.6 : 2.6) || sc_away > 0.35f) {
        if (behind) { swing = swing_t = dim_t = dim_a = tall_t = tall = sc_away = 0; turn_at = 9; follow_tick(dt, panel); return; }
        scene_off(); swirl = 2;
        if (snap_tex) { SDL_SetRenderTarget(eg.ren, snap_tex); SDL_RenderCopy(eg.ren, world_tex, NULL, NULL); eg_to_screen(); }
        return;
    }
    sc_t += dt; sc_in = fminf(1, sc_in + dt / 1.1f);
    if (swing_t > 0) swing_t -= dt; else swing = 0;
    if (dim_t > 0) dim_t -= dt;
    if (tall_t > 0) tall_t -= dt;
    tall += ((tall_t > 0 ? 1 : 0) - tall) * fminf(1, dt * 4);     /* back and up for something tall */
    dim_a += ((dim_t > 0 ? 1 : 0) - dim_a) * fminf(1, dt * 7);
    float gx = my_x, gy = my_y, dist = 132, yaw = bc.yaw, rate = 2.0f;
    if (foe >= 0 || !gone) {
        const View *f = &V[last_foe];
        float fx = f->x - my_x, fy = f->y - my_y, l = hypotf(fx, fy);
        gx += fx * 0.5f; gy += fy * 0.5f;
        dist = 142 + fmaxf(0, l - 46) * 0.75f + fmaxf(0, TALL[f->kind] - 40) * 1.5f;
        if (l > 6 && foe >= 0) sc_yaw += wrap_pi(atan2f(fy, fx) - atan2f(-0.78f, -0.62f * sc_side) - sc_yaw) * (sc_in <= dt ? 1 : fminf(1, dt * 4));
        yaw = sc_yaw + 0.16f * sinf(sc_t * 0.45f) + swing * sc_side;
        if (swing != 0) { rate = 4.5f; dist *= tall_t > 0 ? 1 : 0.86f; }
        else if (my_moving) rate = 1.0f;
    }
    if (foe < 0) { yaw = bc.yaw + 0.7f * dt * sc_side; rate = 60; dist = 112; gx = my_x; gy = my_y; }      /* it is over: once around the one who won */
    dist *= (1 + 0.32f * tall) * (upright ? 1.16f : 1);
    float e = 1 - powf(1 - sc_in, 3);
    if (sc_in < 1) { rate = 3.6f; dist *= 1 + 0.9f * (1 - e); }
    bc.yaw += wrap_pi(yaw - bc.yaw) * fminf(1, dt * rate);
    bc.dist += (dist - bc.dist) * fminf(1, dt * (sc_in < 1 ? 5.0f : 3.0f));
    bc.x += (gx - bc.x) * fminf(1, dt * 5); bc.y += (gy - bc.y) * fminf(1, dt * 5);
    bc.pitch = 0.30f + 0.30f * (1 - e); cam_sy += (158 - cam_sy) * fminf(1, dt * 4); bc.sy = cam_sy + 26 * tall + down_by();
    bc.sx += ((panel && !upright ? -VWw * 0.17f : 0) - bc.sx) * fminf(1, dt * 6);
    cam_set(); hero_d = bc.dist;
#else
    (void)dt; (void)panel;
#endif
}

/* ---------- what lies behind ---------- */
enum { BKW = 768, BKH = 128 };
static u32 far_px(int cave, int x, int y) {             /* y counts up from the horizon; cave: 0 hills, 1 the hall's walls, 2 only the sky, over the sea; 3 hills under snow */
    float a = x * 6.2831853f / BKW;
    if (cave == 1) {                                    /* the hall of the tollhouse: arches between buttresses */
        int c = x % 96, in = abs(c - 56), top = in < 26 ? 62 + (int)sqrtf((float)(26 * 26 - in * in)) : 0;
        float fade = clampf(1.05f - y / 118.0f, 0, 1);
        u32 k;
        if (c < 16) { k = mul(PX(104, 94, 132), c < 3 ? 1.2f : c > 12 ? 0.62f : 0.92f); if (y % 22 == 0) k = mul(k, 0.7f); if (y < 9 || (y > 78 && y < 86)) k = mul(PX(118, 106, 146), c < 3 ? 1.2f : c > 12 ? 0.7f : 1); }
        else if (in < 26 && y < top - 6) { k = mix(PX(20, 16, 34), PX(34, 40, 66), clampf(1 - y / 60.0f, 0, 1)); if (in % 9 == 0 && y > 8) k = PX(62, 58, 82); if (y == 30 || y == 58) k = PX(62, 58, 82); if (y < 7) k = mix(PX(40, 84, 104), PX(70, 130, 144), (NOISE(1, x, y * 5) & 63) / 63.0f); }
        else if (in < 26 && y < top) k = mul(PX(124, 112, 150), (x / 5 + y / 6) & 1 ? 0.95f : 0.8f);
        else { int row = y / 10, off = (row & 1) * 9, u = (x + off) % 18; k = mul(PX(76, 68, 98), 0.86f + (whash((u32)((x + off) / 18), (u32)row, 12) & 31) * 0.009f); if (u == 0 || y % 10 == 0) k = mul(k, 0.66f); else if (u == 1 || y % 10 == 9) k = mul(k, 1.14f); if (NOISE(1, x, y) > 176) k = mix(k, PX(60, 92, 80), 0.35f); }
        return mix(PX(16, 12, 24), k, fade);
    }
    int dith = (x + y) & 1;
    float far1 = 62 + 23 * sinf(a * 3 + 1) + 13 * sinf(a * 7 + 2) + 8 * sinf(a * 13) + (NOISE(0, x, 7) - 128) / 22.0f, far2 = 24 + 9 * sinf(a * 4 + 4) + 5 * sinf(a * 9 + 1) + (NOISE(0, x, 90) - 128) / 40.0f, hill = 13 + 5 * sinf(a * 5 + 3) + 3 * sinf(a * 11);
    int tc = x % 11 - 5, th = 9 + (int)(whash((u32)(x / 11), 5, 6) % 9);
    float trees = fmaxf(hill, hill - 4 + th - fabsf((float)tc) * 1.4f - (y & 1));
    if (cave < 2 && y < hill - 5) { u32 g = mix(PX(104, 156, 82), PX(134, 180, 90), NOISE(1, x, y * 3) / 255.0f); return y < 3 ? mul(g, 1.04f) : g; }
    if (cave < 2 && y < trees) return NOISE(0, x * 2, y * 3) > 150 ? PX(66, 118, 78) : tc < -1 ? PX(74, 128, 82) : PX(48, 92, 72);
    if (cave < 2 && y < far2) { u32 g = mix(PX(112, 158, 138), PX(136, 178, 146), clampf(y / far2, 0, 1)); return NOISE(0, x, y * 2) > 160 ? mul(g, 0.93f) : g; }
    if (cave != 2 && y < far1) {                                     /* mountains, lit from the left */
        float nx = 17 * 3 * cosf(a * 3 + 1) + 63 * cosf(a * 7 + 2) + 78 * cosf(a * 13), ridge = nx * 0.01f + (NOISE(0, x + y, y * 2) - 128) / 170.0f;
        u32 g = ridge > 0.15f ? PX(166, 178, 206) : ridge > -0.35f ? PX(136, 150, 188) : PX(112, 126, 170);
        if (y > (cave ? 34 : 66) + (NOISE(0, x * 2, 40) & 7)) g = ridge > 0 ? PX(246, 250, 255) : PX(196, 212, 238);
        if (cave == 3) return mix(PX(222, 233, 247), g, clampf((y - 6 + (NOISE(1, x, y * 3) - 128) / 9.0f) / 38.0f, 0, 1));      /* they stand in the mist */
        return mix(PX(176, 206, 220), g, clampf(y / 34.0f, 0.25f, 1));
    }
    float up = clampf((y + dith * 2) / 118.0f, 0, 1);
    u32 sky = mix(PX(226, 240, 240), PX(94, 156, 226), floorf(up * 9) / 9);
    int cl = NOISE(2, x, y * 3) + NOISE(1, x, y * 2) / 2 - (y > 92 ? (y - 92) * 6 : 0);   /* clear sky at the top, so that it can go on above */
    if (cl > 236 && y > 40) sky = mix(sky, cl > 262 ? PX(255, 255, 255) : PX(226, 236, 250), 0.85f);
    return sky;
}
static SDL_Texture *backdrop(int cave) {
    if (back_tex[cave]) return back_tex[cave];
    u32 *b = malloc(sizeof(u32) * BKW * BKH);
    SDL_Texture *t = b ? SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, BKW, BKH) : NULL;
    if (t) {
        for (int y = 0; y < BKH; y++) for (int x = 0; x < BKW; x++) b[y * BKW + x] = far_px(cave, x, BKH - 1 - y);
        SDL_UpdateTexture(t, NULL, b, BKW * 4);
        SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
    }
    free(b);
    return back_tex[cave] = t;
}
static float horizon(void) { return bc.sy - bc.f * tanf(bc.pitch); }
static u32 dimmed(u32 c) { return dim_a > 0.01f ? mix(c, dim_c, 0.72f * dim_a) : c; }
static float wx_rain, wx_mist, wx_wind;                 /* the weather, how strong each is right now (life.h) */
/* Under a high land one looks down on clouds: puffs that lie on a plane far below, drifting, and move past as one walks */
static SDL_Texture *puff_tex(void) {
    enum { PF = 128 };
    static SDL_Texture *t;
    static int tried;
    if (tried++) return t;
    u32 *b = malloc(sizeof(u32) * PF * PF);
    if (b && (t = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, PF, PF))) {
        for (int y = 0; y < PF; y++) for (int x = 0; x < PF; x++) {
            float u = (x - 63.5f) / 62, v = (y - 63.5f) / 62, d = 1 - u * u - v * v + (NOISE(0, x * 2, y * 3) - 128) / 260.0f + (NOISE(1, x * 3, y * 4) - 128) / 420.0f, e = fminf(1, fminf(fminf(x, PF - 1 - x), fminf(y, PF - 1 - y)) / 10.0f);
            u32 c = mix(PX(146, 174, 212), PX(255, 255, 255), clampf(0.62f - v * 1.1f + (NOISE(0, x * 2 + 40, y * 3) - 128) / 200.0f, 0, 1));
            b[y * PF + x] = (c & 0xFFFFFF) | (u32)(255 * clampf(d * 1.7f, 0, 1) * e) << 24;
        }
        SDL_UpdateTexture(t, NULL, b, PF * 4); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    }
    free(b);
    return t;
}
static void cloud_sea(u32 c) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    enum { FARC = 9 };
    static const u8 N[6] = {0, 1, 2, 0, 2, 3};
    float go = sc_t * 5;
    SDL_Texture *t = puff_tex();
    if (!t) return;
    SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, 255);
    for (int CELL = 1320; CELL >= 330; CELL /= 4) for (int ring_ = FARC, cx = (int)floorf((bc.x - go) / CELL), cy = (int)floorf(bc.y / CELL); ring_ >= (CELL > 400 ? 2 : 0); ring_--) for (int j = -ring_; j <= ring_; j++) for (int i = -ring_; i <= ring_; i++) {      /* from far to near */
        if (abs(i) != ring_ && abs(j) != ring_) continue;
        u32 h = whash((u32)(cx + i + 5000), (u32)(cy + j + 5000), 640);
        float x = (cx + i) * CELL + (int)(h % (u32)CELL) + go, y = (cy + j) * CELL + (int)((h >> 9) % (u32)CELL), sx, sy, d, k = cam_see(x, y, -330, &sx, &sy, &d), a = clampf((FARC * CELL - d) / (3 * CELL), 0, 1);
        if (k <= 0 || d < 60 || a <= 0 || h >> 26 < 22) continue;
        float w = (0.8f + ((h >> 18) & 127) / 256.0f) * CELL * k, e = w * (0.20f + 0.4f * bc.sp);
        if (sx + w < 0 || sx - w > VWw || sy + e < 0 || sy - e > VWh) continue;
        SDL_Color q = {(u8)cr(c), (u8)cg(c), (u8)cb(c), (u8)(235 * a)};
        SDL_Vertex p[4] = {{{sx - w, sy - e}, q, {0.01f, 0.01f}}, {{sx + w, sy - e}, q, {0.99f, 0.01f}}, {{sx + w, sy + e}, q, {0.99f, 0.99f}}, {{sx - w, sy + e}, q, {0.01f, 0.99f}}};
        if (gvt != t) { gsend(); gvt = t; }
        if (ngvb + 6 > LEN(gvb)) gsend();
        for (int m = 0; m < 6; m++) gvb[ngvb++] = p[N[m]];
    }
    gsend();
#else
    (void)c;
#endif
}
static void draw_drops(u32 lc);
/* sky or wall, then the map laid out flat, a line of the screen at a time */
static void draw_far(u32 lc, float night) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    int room = my_zone == Z_ROOMS, cave = indoors(my_zone);
    const Zone *z = &ZN[my_zone];
    float hy = horizon(), W = z->w * TILE, H = z->h * TILE;
    SDL_Texture *b = smooth(backdrop(snowy(my_zone) ? 3 : cave));
    u32 c = dimmed(cave ? PX(214, 206, 236) : mix(lc, PX(255, 255, 255), 0.12f)), top = cave ? PX(16, 12, 24) : mix(PX(0, 0, 0), PX(94, 156, 226), 0.96f);
    if (room) eg_rect(0, 0, VWw, VWh, RGB(14, 10, 16));
    if (hy > BKH && !room) { u32 q = PX(cr(top) * cr(c) / 255, cg(top) * cg(c) / 255, cb(top) * cb(c) / 255); eg_rect(0, 0, VWw, (int)hy - BKH + 2, RGB((u8)cr(q), (u8)cg(q), (u8)cb(q))); }
    if (b && !room) {
        SDL_SetTextureColorMod(b, (u8)cr(c), (u8)cg(c), (u8)cb(c));
        float x0 = -fmodf(bc.yaw / 6.2831853f * BKW * 2 + BKW * 64, BKW);
        for (float x = x0; x < VWw; x += BKW) { SDL_FRect d = {x, hy - BKH + 1, BKW, BKH}; SDL_RenderCopyF(eg.ren, b, NULL, &d); }
    }
    if (!cave && night > 0.5f) for (int i = 0; i < 70; i++) { float x = fmodf((float)(whash((u32)i, 3, 1) % 1536) - bc.yaw / 6.2831853f * 1536 + 1536 * 64, 1536), y = (float)(whash((u32)i, 4, 1) % 70); if (x < VWw && y < hy - 50) eg_rect((int)x, (int)y, 1, 1, RGBA(255, 250, 230, (u8)(200 * (night - 0.5f) * 2 * (0.6f + 0.4f * sinf(sc_t * 2 + i))))); }
    if (!cave && wx_rain + wx_mist > 0.03f) for (int y = 0; y < hy; y += 6) {      /* clouded over, the mountains half hidden */
        u32 q = mix(PX(122, 136, 160), PX(176, 188, 200), clampf(y / hy, 0, 1)); q = PX(cr(q) * cr(c) / 255, cg(q) * cg(c) / 255, cb(q) * cb(c) / 255);
        eg_rect(0, y, VWw, (int)fminf(6, ceilf(hy) - y), RGBA((u8)cr(q), (u8)cg(q), (u8)cb(q), (u8)(255 * fminf(0.82f, 0.74f * wx_rain + 0.5f * wx_mist))));
    }
    /* on the shore there is only water to the south */
    static u8 sea[1024];
    int coast = my_zone == Z_SHORE, sea_any = 0;
    if (coast && (b = smooth(backdrop(2)))) {
        SDL_SetTextureColorMod(b, (u8)cr(c), (u8)cg(c), (u8)cb(c)); SDL_SetTextureBlendMode(b, SDL_BLENDMODE_BLEND);
        for (int x = 0; x < VWw && x < 1024; x += 4) {
            float s = clampf((-cosf(bc.yaw + atanf((x + 2 - VWw / 2.0f - bc.sx) / bc.f)) + 0.10f) * 3.2f, 0, 1);
            sea[x] = (u8)(255 * s * s * (3 - 2 * s)); sea_any |= sea[x];
            if (!sea[x]) continue;
            int u = ((int)(bc.yaw / 6.2831853f * BKW * 2) + BKW * 64 + x) % BKW;
            SDL_Rect q = {u, 0, u + 4 > BKW ? BKW - u : 4, BKH}; SDL_FRect d = {x, hy - BKH + 1, 4, BKH};
            SDL_SetTextureAlphaMod(b, (u8)(sea[x] * (1 - fminf(0.82f, 0.74f * wx_rain + 0.5f * wx_mist)))); SDL_RenderCopyF(eg.ren, b, &q, &d);
        }
    }
    /* the ground */
    u32 base = dimmed(room ? PX(14, 10, 16) : cave ? PX(26, 22, 38) : snowy(my_zone) ? PX(cr(lc) * 210 / 255, cg(lc) * 222 / 255, cb(lc) * 240 / 255) : PX(cr(lc) * 60 / 255, cg(lc) * 112 / 255, cb(lc) * 74 / 255)), gc = dimmed(lc);
    int y0 = (int)ceilf(hy);
    eg_rect(0, y0, VWw, VWh - y0, RGB((u8)cr(base), (u8)cg(base), (u8)cb(base)));
    float up = my_ent >= 0 && !snowy(my_zone) ? clampf(P[my_ent].high / 200, 0, 1) : 0;     /* from the air it is woods that go on to the hills */
    if (!cave) for (int y = 0; y0 + y < VWh; y++) {     /* meadows past the edge of the map, out of the same paint as the hills */
        u32 m = snowy(my_zone) ? mix(PX(222, 233, 247), PX(112, 152, 194), sqrtf(clampf(y / 110.0f, 0, 1))) : mix(PX(150, 190, 134), PX(108, 154, 78), clampf(y / 34.0f, 0, 1));
        if (up > 0) m = mix(m, mix(PX(118, 166, 118), PX(58, 108, 62), clampf(y / 26.0f, 0, 1)), up * 0.85f);
        u32 q = PX(cr(m) * cr(c) / 255, cg(m) * cg(c) / 255, cb(m) * cb(c) / 255);
        eg_rect(0, y0 + y, VWw, 1, RGB((u8)cr(q), (u8)cg(q), (u8)cb(q)));
    }
    if (snowy(my_zone)) { cloud_sea(c); draw_drops(gc); }
    if (up > 0) for (int y = 5; y < 60 && y0 + y < VWh; y += 3 + y / 12) {      /* their tops, row behind row, turning with the view */
        int w = 5 + y / 3; float o = fmodf(bc.yaw * bc.f + 9000, w * 64.0f);
        for (int i = -1; i * w < VWw + w; i++) {
            int k = i + (int)(o / w); u32 r = whash((u32)k & 63, (u32)y, 21); float x = i * w - fmodf(o, w) + r % 4;
            eg_rect((int)x, y0 + y - (int)(r >> 4 & 1), w * 2 / 3, 1 + y / 22, r & 256 ? RGBA(132, 172, 96, (u8)(70 * up)) : RGBA(34, 78, 56, (u8)(90 * up)));
        }
    }
    if (sea_any) for (int y = 0; y < 110 && y0 + y < VWh; y += 2) for (int x = 0; x < VWw && x < 1024; x += 4) if (sea[x]) {
        u32 m = mix(PX(120, 186, 214), PX(66, 138, 184), clampf(y / 14.0f, 0, 1)), q = PX(cr(m) * cr(c) / 255, cg(m) * cg(c) / 255, cb(m) * cb(c) / 255);
        eg_rect(x, y0 + y, 4, 2, RGBA((u8)cr(q), (u8)cg(q), (u8)cb(q), sea[x]));
    }
    if (soil[0].t) {                                   /* the whole land at a tile to a pixel, then the coarse sheet, then the fine one */
        static SDL_Vertex v[3][6 * 192];
        int n[3] = {0};
        SDL_Texture *tx[3] = {soil[0].t, soil[1].t, ground_low};
        float bx[3][4];
        const Room *in_ = room && my_room() >= 0 ? &ROOMS[my_room()] : NULL;      /* in a house only its own floor, and all of it fine */
        for (int l = 0; l < 3; l++) {
            float p = l < 2 ? (float)(GPIECE * GSTEP[l]) : 0;
            const float all[4] = {in_ ? in_->x * TILE - 6 : 0.5f, in_ ? in_->y * TILE : 0.5f, in_ ? (in_->x + in_->w) * TILE + 6 : W - 0.5f, in_ ? (in_->y + in_->h + 2) * TILE + 4 : H - 0.5f}, own[4] = {l < 2 ? soil[l].x0 * p : 0, l < 2 ? soil[l].y0 * p : 0, l < 2 ? (soil[l].x0 + GSIDE) * p : W, l < 2 ? (soil[l].y0 + GSIDE) * p : H};
            for (int k = 0; k < 4; k++) bx[l][k] = k < 2 ? fmaxf(all[k], own[k]) : fminf(all[k], own[k]);
            smooth(tx[l]); if (tx[l]) SDL_SetTextureColorMod(tx[l], 255, 255, 255);
        }
        for (int y = y0; y < VWh; y++) {
            float X[2][2], Y[2][2];                     /* top and bottom of the line, left and right */
            for (int j = 0; j < 2; j++) {
                float q = (bc.sy - fmaxf(y + j, hy + 0.35f)) / bc.f, rz = q * bc.dist / (q * bc.cp - bc.sp), d = bc.dist - rz * bc.cp, rx = d / bc.f, wx = bc.x - rz * bc.s, wy = bc.y + rz * bc.c;
                for (int i = 0; i < 2; i++) { float r = rx * ((i ? VWw / 2.0f : -VWw / 2.0f) - bc.sx); X[j][i] = wx + r * bc.c; Y[j][i] = wy + r * bc.s; }
            }
            int fine = bc.dist * bc.sp * bc.f / ((y + 0.5f - hy) * (y + 0.5f - hy) * bc.cp + 0.01f) <= 2.6f;      /* a line of the screen covers no more of the map than that */
            for (int l = 2; l >= 0; l--) {
                if (in_ ? l > 0 : l == 0 && !fine) continue;
                float u0 = 0, u1 = 1;                   /* only the part that lies on this sheet */
                int in[2] = {1, 1};
                for (int k = 0; k < 2; k++) {
                    for (int j = 0; j < 2; j++) for (int a = 0; a < 2; a++) {
                        float p = a ? Y[j][0] : X[j][0], e = (a ? Y[j][1] : X[j][1]) - p, lo = bx[k ? l : l ? l - 1 : 0][a], hi = bx[k ? l : l ? l - 1 : 0][a + 2];
                        if (!k) { if (l && fminf(p, p + e) >= lo && fmaxf(p, p + e) <= hi) continue; in[0] = 0; continue; }
                        if (fabsf(e) < 0.001f) { if (p < lo || p > hi) u1 = -1; continue; }
                        float s0 = (lo - p) / e, s1 = (hi - p) / e;
                        if (s0 > s1) { float t = s0; s0 = s1; s1 = t; }
                        u0 = fmaxf(u0, s0); u1 = fminf(u1, s1);
                    }
                }
                if (u1 <= u0 || (l && in[0] && soil[l - 1].full && (l == 2 || fine))) continue;      /* the finer one covers all of it */
                /* cut where the sheet is wrapped round */
                float w = l < 2 ? (float)(GSHEET * GSTEP[l]) : 1e9f, cut_[5] = {u0};
                int c_ = 1;
                for (int a = 0; a < 2 && l < 2; a++) {
                    float p = a ? Y[0][0] : X[0][0], e = (a ? Y[0][1] : X[0][1]) - p, seam = floorf((a ? bx[l][3] : bx[l][2]) / w) * w;
                    if (fabsf(e) < 0.001f) continue;
                    float s = (seam - p) / e;
                    if (s > u0 && s < u1) cut_[c_++] = s;
                }
                if (c_ == 3 && cut_[2] < cut_[1]) { float t = cut_[1]; cut_[1] = cut_[2]; cut_[2] = t; }
                cut_[c_] = u1;
                for (int k = 0; k < c_; k++) {
                    SDL_Vertex q[4];
                    float a0 = cut_[k], a1 = cut_[k + 1], mx = X[0][0] + (X[0][1] - X[0][0]) * (a0 + a1) / 2, my = Y[0][0] + (Y[0][1] - Y[0][0]) * (a0 + a1) / 2, ox = l < 2 ? floorf(mx / w) * w : 0, oy = l < 2 ? floorf(my / w) * w : 0, sw = l < 2 ? w : W, sh = l < 2 ? w : H, half = 0.5f / GSHEET;
                    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
                        float u = i ? a1 : a0, U = (X[j][0] + (X[j][1] - X[j][0]) * u - ox) / sw, V_ = (Y[j][0] + (Y[j][1] - Y[j][0]) * u - oy) / sh;
                        q[j * 2 + i] = (SDL_Vertex){{u * VWw, (float)(y + j)}, {(u8)cr(gc), (u8)cg(gc), (u8)cb(gc), 255}, {clampf(U, half, 1 - half), clampf(V_, half, 1 - half)}};
                    }
                    SDL_Vertex *o = &v[l][n[l]];
                    o[0] = q[0]; o[1] = q[1]; o[2] = q[2]; o[3] = q[1]; o[4] = q[3]; o[5] = q[2];
                    if ((n[l] += 6) == LEN(v[l])) { for (int m = 2; m >= l; m--) { if (n[m] && tx[m]) SDL_RenderGeometry(eg.ren, tx[m], v[m], n[m], NULL, 0); n[m] = 0; } }
                }
            }
        }
        for (int m = 2; m >= 0; m--) if (n[m] && tx[m]) SDL_RenderGeometry(eg.ren, tx[m], v[m], n[m], NULL, 0);
    }
    /* the air between */
    u32 hz = dimmed(cave ? PX(22, 18, 34) : snowy(my_zone) ? PX(cr(lc) * 216 / 255, cg(lc) * 228 / 255, cb(lc) * 246 / 255) : PX(cr(lc) * 190 / 255, cg(lc) * 214 / 255, cb(lc) * 200 / 255));
    if (!room) for (int y = 0; y < 34; y++) { float a = 1 - y / 34.0f; eg_rect(0, y0 + y, VWw, 1, RGBA((u8)cr(hz), (u8)cg(hz), (u8)cb(hz), (u8)(a * a * (cave ? 220 : 90)))); }
#else
    (void)lc; (void)night;
#endif
}
/* a ring that truly lies on the ground, as large as the map has it */
static void ground_ring(float x, float y, float r, float w, u32 c, float a) {
    enum { N = 40 };
    Lens keep = ln;
    float px[3] = {0}, py[3] = {0};
    for (int i = 0; i <= N; i++) {
        float g = 6.2831853f * i / N, X[3], Y[3];
        int ok = 1;
        for (int j = 0; j < 3; j++) if (cam_see(x + cosf(g) * (r + (j - 1) * w), y + sinf(g) * (r + (j - 1) * w), 0, &X[j], &Y[j], NULL) <= 0) ok = 0;
        ln = (Lens){0, 0, 1, 0, 0, 1};
        if (i && ok && px[1] > -9000) { vquad(px[0], py[0], al(c, 0), X[0], Y[0], al(c, 0), X[1], Y[1], al(c, a), px[1], py[1], al(c, a)); vquad(px[1], py[1], al(c, a), X[1], Y[1], al(c, a), X[2], Y[2], al(c, 0), px[2], py[2], al(c, 0)); }
        for (int j = 0; j < 3; j++) { px[j] = ok ? X[j] : -9999; py[j] = Y[j]; }
    }
    ln = keep;
}

/* ---------- the spirits that the strongest spells call ---------- */
#define SPIRIT_LIFE 1.7f
#define SPIRIT_LAND 0.60f                               /* the part of it after which it strikes */
static void winged(float x, float y, float s, float flap, float t, u32 outer, u32 mid, u32 core, float a, int kind) {
    for (int side = -1; side <= 1; side += 2) for (int i = 0; i < 10; i++) {
        float u = i / 9.0f, g = -1.15f + 1.75f * u + flap * (0.75f - 0.35f * u), l = s * (1.75f - 0.95f * u * u) * (1 + 0.04f * sinf(t * 9 + i)), rx = x + side * s * (0.10f + 0.10f * (1 - u)), ry = y - s * 0.12f + u * s * 0.30f, tx = rx + side * cosf(g) * l, ty = ry + sinf(g) * l + s * 0.10f * u;
        vstreak(rx, ry, tx, ty, s * 0.115f, outer, 0.75f * a); vstreak(rx, ry, rx + (tx - rx) * 0.86f, ry + (ty - ry) * 0.86f, s * 0.07f, mid, 0.9f * a);
        if (kind == 2) { float dx = tx - rx, dy = ty - ry; vtri(rx + dx * 0.72f, ry + dy * 0.72f, al(mid, 0), tx + dx * 0.10f, ty + dy * 0.10f, al(core, a), rx + dx * 0.9f - dy * 0.06f, ry + dy * 0.9f + dx * 0.06f, al(outer, 0.8f * a)); }
        vstreak(rx, ry, rx + (tx - rx) * 0.55f, ry + (ty - ry) * 0.55f, s * 0.03f, core, a);
    }
    if (kind != 3) {
        for (int i = -2; i <= 2; i++) {                 /* the tail */
            float X = x, Y = y + s * 0.35f;
            for (int j = 1; j <= 6; j++) { float nx = x + i * s * 0.16f * j / 3 + sinf(t * 5 + j * 0.8f + i) * s * 0.05f * j, ny = y + s * (0.35f + j * (0.24f - 0.025f * abs(i))), w = s * 0.06f * (1 - j / 7.0f) + 0.6f; vquad(X - w, Y, al(outer, a * (1 - j / 7.5f)), X + w, Y, al(mid, a * (1 - j / 7.5f)), nx + w, ny, al(mid, a * (1 - j / 6.5f)), nx - w, ny, al(outer, a * (1 - j / 6.5f))); X = nx; Y = ny; }
            vdisc(X, Y, s * 0.10f, 1, mid, 0.8f * a);
        }
        vstreak(x, y + s * 0.62f, x, y - s * 0.42f, s * 0.24f, outer, a); vstreak(x, y + s * 0.5f, x, y - s * 0.42f, s * 0.15f, mid, a); vstreak(x, y + s * 0.3f, x, y - s * 0.4f, s * 0.07f, core, a);
        vdisc(x, y - s * 0.50f, s * 0.24f, 1, core, a); vdisc(x, y - s * 0.50f, s * 0.15f, 1, core, a);
        for (int i = -1; i <= 1; i++) vstreak(x + i * s * 0.04f, y - s * 0.56f, x + i * s * 0.24f, y - s * (1.0f - 0.10f * abs(i)), s * 0.045f, i ? mid : core, a);
        vtri(x - s * 0.06f, y - s * 0.46f, al(core, a), x + s * 0.06f, y - s * 0.46f, al(core, a), x, y - s * 0.28f, al(outer, a));
    } else {                                            /* a robed one with folded hands */
        for (int i = -3; i <= 3; i++) vstreak(x + i * s * 0.13f + sinf(t * 3 + i) * s * 0.04f, y + s * 1.15f, x + i * s * 0.02f, y - s * 0.28f, s * 0.12f, i & 1 ? mid : outer, 0.8f * a);
        vstreak(x, y + s * 0.8f, x, y - s * 0.36f, s * 0.12f, core, a); vdisc(x, y - s * 0.50f, s * 0.20f, 1, core, a); vdisc(x, y - s * 0.50f, s * 0.14f, 1, core, a);
        for (int d = -1; d <= 1; d += 2) for (int j = 0; j < 3; j++) vstreak(x + d * s * 0.08f, y - s * 0.6f, x + d * s * (0.22f + 0.07f * j) + sinf(t * 4 + j) * s * 0.03f, y + s * (0.15f + 0.16f * j), s * 0.045f, mid, a);
        vring(x, y - s * 0.86f, s * 0.24f, s * 0.05f, 0.35f, core, a);
    }
    vdisc(x, y, s * 2.0f, 0.9f, outer, 0.30f * a);
}
static void serpent(float x, float y, float s, float t, float strike, u32 outer, u32 mid, u32 core, float a) {
    float px = 0, py = 0, ox = 0, oy = 0;               /* where it was, and its side there */
    enum { N = 44 };
    for (int i = 0; i < N; i++) {                       /* from the tail to the head */
        float u = i / (N - 1.0f), g = u * 9.5f - t * 5, r = s * (0.95f - 0.55f * u), X = x + cosf(g) * r, Y = y + s * 0.2f - u * s * 2.2f + sinf(g) * r * 0.30f, w = s * (0.06f + 0.16f * sinf(3.14159f * clampf(u * 0.85f + 0.1f, 0, 1)));
        if (strike > 0 && u > 0.55f) { float k = strike * (u - 0.55f) / 0.45f; X += (x - X) * k; Y += (y - s * 0.35f - Y) * k; }
        float f = sinf(g) < 0 ? 0.62f : 1;              /* behind is fainter */
        if (i) { float dx = X - px, dy = Y - py, l = hypotf(dx, dy) + 0.01f, nx = -dy / l * w, ny = dx / l * w;
            if (i == 1) { ox = nx; oy = ny; }
            vquad(px + ox, py + oy, al(outer, 0.8f * a * f), X + nx, Y + ny, al(outer, 0.8f * a * f), X, Y, al(core, a * f), px, py, al(core, a * f)); vquad(px - ox, py - oy, al(mid, 0.8f * a * f), X - nx, Y - ny, al(mid, 0.8f * a * f), X, Y, al(core, a * f), px, py, al(core, a * f));
            if (i % 2 == 0) vtri(X + nx, Y + ny, al(mid, a * f), px + ox, py + oy, al(mid, a * f), X + nx * 2.1f - dx, Y + ny * 2.1f - dy, al(outer, 0));
            ox = nx; oy = ny;
        }
        if (i == N - 1) {
            float dx = X - px, dy = Y - py, l = hypotf(dx, dy) + 0.01f, h = s * 0.42f; dx /= l; dy /= l;
            for (int d = -1; d <= 1; d += 2) {
                float nx = -dy * d, ny = dx * d;
                vtri(X - dx * h * 0.4f + nx * h * 0.55f, Y - dy * h * 0.4f + ny * h * 0.55f, al(mid, a), X - dx * h * 0.4f, Y - dy * h * 0.4f, al(core, a), X + dx * h * 1.1f + nx * h * 0.28f, Y + dy * h * 1.1f + ny * h * 0.28f, al(core, a));
                vstreak(X - dx * h * 0.2f + nx * h * 0.35f, Y - dy * h * 0.2f + ny * h * 0.35f, X - dx * h * 1.5f + nx * h * 0.9f, Y - dy * h * 1.5f + ny * h * 0.9f, h * 0.12f, core, a);
                vstreak(X + dx * h * 0.6f + nx * h * 0.3f, Y + dy * h * 0.6f + ny * h * 0.3f, X - dx * h * 0.8f + nx * h * 1.6f, Y - dy * h * 0.8f + ny * h * 1.6f + sinf(t * 8) * h * 0.3f, h * 0.05f, mid, a);
                vdisc(X + dx * h * 0.15f + nx * h * 0.24f, Y + dy * h * 0.15f + ny * h * 0.24f, h * 0.16f, 1, PX(255, 90, 60), a);
            }
            vdisc(X, Y, h * 1.6f, 1, outer, 0.5f * a);
        }
        px = X; py = Y;
    }
    for (int k = 0; k < 4; k++) if (((int)(t * 14) + k) % 3 == 0) {      /* sparks jumping off it */
        float X = x + (rnd1((u32)(t * 14), k) - 0.5f) * s * 3, Y = y - rnd1((u32)(t * 14), k + 9) * s * 2;
        for (int j = 0; j < 3; j++) { float nx = X + (rnd1((u32)(t * 14) + (u32)k, j) - 0.5f) * s * 0.7f, ny = Y + s * 0.25f; vstreak(X, Y, nx, ny, 1.6f, core, a); X = nx; Y = ny; }
    }
}
static void draw_spirit(const Fx *f, float t) {
    float a = clampf(t * 6, 0, 1) * clampf((1 - t) * 3.2f, 0, 1), s = f->size, dive = glide((t - SPIRIT_LAND + 0.16f) / 0.16f), T = t * f->life, rise = glide(t / 0.30f), x = f->x, y = f->y;
    int el = (int)f->dir;
    u32 white = PX(255, 255, 255);
    if (t > SPIRIT_LAND && el != EL_LIGHT) a *= clampf(1 - (t - SPIRIT_LAND) * 5, 0, 1);
    if (a <= 0) return;
    /* a circle opens under it */
    vring(x, y, s * 1.5f * rise, 5, 0.44f, f->c, a); vring(x, y, s * 1.2f * rise, 3, 0.44f, white, a * 0.7f);
    /* its dark side first, so that it shows on a bright day too */
    float hy = y - s * (0.3f + 1.45f * rise) * (1 - 0.72f * dive), S = s * (0.6f + 0.4f * rise) * (1 + 0.5f * dive), flap = sinf(T * 8.5f) * (1 - dive) - dive * 0.9f;
    vsend(); vmode(SDL_BLENDMODE_BLEND);
    if (el == EL_FIRE) winged(x, hy, S, flap, T, PX(214, 40, 16), PX(255, 116, 24), PX(255, 226, 120), a, 1);
    else if (el == EL_FROST) winged(x, hy, S, flap, T, PX(40, 96, 220), PX(104, 190, 255), PX(236, 250, 255), a, 2);
    else if (el == EL_STORM) serpent(x, y, s * 1.05f * (0.5f + 0.5f * rise), T, dive, PX(96, 60, 200), PX(200, 170, 255), PX(255, 250, 190), a);
    else winged(x, y - s * (0.6f + 0.5f * rise), S * 0.95f, sinf(T * 3) * 0.35f - 0.1f, T, PX(90, 200, 160), PX(190, 255, 214), white, a * 0.92f, 3);
    vsend(); vmode(SDL_BLENDMODE_ADD);
    vdisc(x, hy, S * 1.7f, 1, f->c, 0.45f * a);
    if (el == EL_FIRE) winged(x, hy, S * 0.96f, flap, T, PX(120, 30, 6), PX(130, 60, 10), PX(110, 90, 40), a * 0.8f, 1);
    if (eg_rand() < 0.9f) for (int i = 0; i < 2; i++) spark(x + (eg_rand() - 0.5f) * s * 3, hy + (eg_rand() - 0.5f) * s, 0, el == EL_FROST ? 30 : -40, 0.8f, eg_rand() < 0.4f ? white : f->c, 1 + (eg_rand() < 0.4f));
}
/* called for every blow: the camera takes part, and a great spell sends its spirit; returns how much later it lands */
static float spirit_call(int src, int dst, int act, double at) {
    if (!bc.on || src >= MAXENT || dst >= MAXENT) return 0;
    int party = V[src].type != E_MOB;
    if (act >= 0 && party) {
        const Act *A = &ACTS[act];
        int great = A->lvl >= 9 || act == A_STORM;
        if (A->kind == K_ART || (A->kind == K_SPELL && A->target == TG_ENEMY)) { swing = great ? 0.5f : 0.34f; swing_t = (float)(at - st_now) + (great ? 1.0f : 0.55f); }
        if (great) { dim_c = A->kind == K_ART ? PX(30, 14, 34) : A->elem == EL_FIRE ? PX(54, 14, 20) : A->elem == EL_FROST ? PX(12, 26, 66) : A->elem == EL_STORM ? PX(28, 16, 56) : PX(18, 50, 48); dim_t = (float)(at - st_now) + 0.7f; }
        if (A->kind == K_SPELL && great && A->fx != FX_RAISE) {
            float land = A->elem == EL_LIGHT ? 0.5f : SPIRIT_LIFE * SPIRIT_LAND;
            const View *d = &V[dst];
            stand(d->x, d->y); fx(F_SPIRIT, d->x, d->y, SPIRIT_LIFE, A->elem, d->type == E_MOB ? 34 + MOBS[d->kind].radius * 0.4f : 32, elem_col(A->elem), (float)(at - st_now)); stand_off();
            sfx(A->elem == EL_FIRE ? SX_FIRE : A->elem == EL_FROST ? SX_FROST : A->elem == EL_STORM ? SX_STORM : SX_WARD, 0.6f, 0, (float)(at - st_now)); sfx(SX_BELL, 0.4f, 0, (float)(at - st_now));
            dim_t += land; swing_t += land; tall_t = (float)(at - st_now) + land + 0.25f;
            return land;
        }
    } else if (!party && swing_t <= 0 && (dst == my_ent || is_boss(V[src].kind))) { swing = -0.3f; swing_t = 0.8f; }
    return 0;
}

/* ---------- in and out ---------- */
/* the picture of a moment ago, wound up like water in a drain; over the finished scene */
static void draw_swirl(void) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (swirl >= 0 && snap_tex) {
        if (swirl >= 2) { SDL_SetTextureAlphaMod(snap_tex, (u8)(255 * clampf(3 - swirl, 0, 1))); SDL_RenderCopy(eg.ren, snap_tex, NULL, NULL); SDL_SetTextureAlphaMod(snap_tex, 255); return; }
        enum { GX = 24, GY = 16 };
        static SDL_Vertex v[(GX + 1) * (GY + 1)];
        static int ix[GX * GY * 6];
        float u = swirl, cx = VWw / 2.0f, zoom = 1 + 1.6f * u * u;
        int n = 0;
        for (int y = 0; y <= GY; y++) for (int x = 0; x <= GX; x++) {
            float X = (float)x / GX * VWw - cx, Y = (float)y / GY * VWh - VWh / 2.0f, r = hypotf(X, Y) / 215, g = u * u * 5.0f * (1.15f - fminf(r, 1.15f)), c = cosf(g) * zoom, s = sinf(g) * zoom;
            u8 k = (u8)(255 * (1 - 0.55f * u));
            v[y * (GX + 1) + x] = (SDL_Vertex){{cx + X * c - Y * s, VWh / 2.0f + X * s + Y * c}, {k, k, (u8)fminf(255, k + 30), 255}, {(float)x / GX, (float)y / GY}};
        }
        for (int y = 0; y < GY; y++) for (int x = 0; x < GX; x++) { int a = y * (GX + 1) + x; ix[n++] = a; ix[n++] = a + 1; ix[n++] = a + GX + 1; ix[n++] = a + 1; ix[n++] = a + GX + 2; ix[n++] = a + GX + 1; }
        eg_rect(0, 0, VWw, VWh, RGB(10, 6, 18));
        SDL_RenderGeometry(eg.ren, snap_tex, v, LEN(v), ix, n);
        float w = clampf((u - 0.6f) / 0.4f, 0, 1);
        if (w > 0) eg_rect(0, 0, VWw, VWh, RGBA(255, 250, 236, (u8)(235 * w * w)));
    } else if (SCENE && sc_in < 0.25f && !behind) eg_rect(0, 0, VWw, VWh, RGBA(255, 250, 236, (u8)(235 * (1 - sc_in * 4))));
#endif
}
#endif
