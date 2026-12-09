/* Honey Ace for Ember OS - a cute vertical shoot 'em up. Fly Bumble through
 * endless seeded stages that change with the seasons and weather, pick an
 * upgrade after each level (firepower, missiles, shields, speed, or a Twin
 * Bee), and face a boss every ten levels. Based on Wilson Samiano's Honey Ace.
 *
 * Controls: d-pad or left stick to fly; hold A to fire honey shots, hold B to
 * launch rockets (once unlocked); hold L to fly slowly for careful dodging;
 * START pause. Drawn as pixel art at half resolution, scaled up sharply. */
#define EG_IMPL
#include "eg.h"

#ifndef HA_ASSETS
#define HA_ASSETS "/usr/share/ember/games/honeyace"
#endif
#define PI 3.14159265f
#define S 0.75f                        /* the original's field is 640 tall; ours is 480 */

static int FW = 400, FH = 480, FX;     /* the playfield, centred */
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static Col hexc(unsigned h) { return RGB((h >> 16) & 255, (h >> 8) & 255, h & 255); }
static Col alpha(Col c, float a) { c.a = (Uint8)(clampf(a, 0, 1) * 255); return c; }
static Col mixc(Col a, Col b, float t) { return RGB((int)(a.r + (b.r - a.r) * t), (int)(a.g + (b.g - a.g) * t), (int)(a.b + (b.b - a.b) * t)); }

/* ---------- seeded randomness (the original's mulberry32) ---------- */
typedef struct { unsigned a; } Rng;
static float rr(Rng *r) {
    r->a += 0x6d2b79f5u;
    unsigned t = r->a;
    t = (t ^ (t >> 15)) * (1 | t);
    t = (t + ((t ^ (t >> 7)) * (61 | t))) ^ t;
    return ((t ^ (t >> 14)) >> 0) / 4294967296.0f;
}
static float rrange(Rng *r, float a, float b) { return a + rr(r) * (b - a); }
static int rint_(Rng *r, int a, int b) { return (int)floorf(rrange(r, (float)a, (float)b + 1)); }
static int chance(Rng *r, float p) { return rr(r) < p; }

/* ---------- bodies, stages ---------- */
enum { B_BIRD, B_WASP, B_FROG, B_PIG, B_CAT, B_OWL, B_QUEEN, B_WHALE, B_PEACH, B_MECHA, B_N };
static const char *BODY_FILE[B_N] = {"bird", "wasp", "frog", "pig", "cat", "boss-owl", "boss-queen", "boss-whale", "boss-peach", "boss-mecha"};
static const char *BOSS_TITLE[5] = {"Owl Baron", "Queen Buzz", "Sky Whale", "Peach Keep", "Solar Mecha"};
static const int UNLOCK_MIN[5] = {1, 2, 10, 20, 30};
static const char *UNLOCK_LABEL[5] = {"Songbirds", "Wasps", "Frog planes", "Pig balloons", "Cat fish"};
static int is_boss(int b) { return b >= B_OWL; }
enum { PT_SINE, PT_DIVE, PT_HOLD, PT_ZIGZAG, PT_SPIRAL, PT_STRAFE };
enum { F_NONE, F_DOWN, F_AIMED, F_SPREAD, F_BURST };
enum { D_EASY, D_NORMAL, D_HARD };
static const struct { float hp, fire, period, vy, elite; } RANK[3] = {{0.62f, 0.55f, 0.28f, 0.82f, 0.65f}, {1, 1, 0, 1, 1}, {1.4f, 1.35f, -0.14f, 1.2f, 1.35f}};
static const unsigned TINTS[4] = {0xffffff, 0xffd6e8, 0xd6f3ff, 0xfff1b8};

typedef struct { float x, delay; int body, pattern, fire; unsigned tint; float size; int hp; float vy, amp, period; int worth; } Spec;
#define MAXW 9
#define MAXS 16
typedef struct { Spec w[MAXW][MAXS]; int nw, n[MAXW]; char motif[48]; } Stage;

static int roster(int level, int *out) { int n = 0; for (int i = 0; i < 5; i++) if (level >= UNLOCK_MIN[i]) out[n++] = i; return n; }
static int newest(int level) { int r[5], n = roster(level, r); return n ? r[n - 1] : B_BIRD; }
static int boss_for(int level) { int n = level / 10; return n <= 0 ? -1 : B_OWL + (n - 1) % 5; }

static Spec genome(Rng *g, int level, int role /* 0 fodder 1 elite 2 boss */, int forced, int rank) {
    int unl[5], nu = roster(level, unl), fresh = newest(level), body;
    if (forced >= 0) body = forced;
    else if (role == 2) body = boss_for(level) >= 0 ? boss_for(level) : B_OWL;
    else if (role == 1) body = chance(g, 0.55f) ? fresh : unl[(int)(rr(g) * nu)];
    else body = chance(g, 0.4f) ? fresh : unl[(int)(rr(g) * nu)];
    Spec s;
    memset(&s, 0, sizeof s);
    s.body = body;
    static const int PATS[5] = {PT_SINE, PT_DIVE, PT_ZIGZAG, PT_SPIRAL, PT_STRAFE};
    s.pattern = is_boss(body) ? PT_HOLD : PATS[(int)(rr(g) * 5)];
    s.fire = F_NONE;
    if (is_boss(body)) { int f[3] = {F_SPREAD, F_BURST, F_AIMED}; s.fire = f[(int)(rr(g) * 3)]; }
    else if (role == 1) { int f[4] = {F_AIMED, F_DOWN, F_BURST, F_SPREAD}; s.fire = f[(int)(rr(g) * 4)]; }
    else if (chance(g, fminf(0.85f, (0.22f + level * 0.05f) * RANK[rank].fire))) {
        if (level >= 6 && chance(g, 0.35f)) s.fire = F_SPREAD;
        else { int f[3] = {F_DOWN, F_AIMED, F_DOWN}; s.fire = f[(int)(rr(g) * 3)]; }
    }
    int unique = body != B_BIRD && body != B_WASP;
    s.size = (float)(is_boss(body) ? 118 : role == 1 ? rint_(g, 48, 62) : rint_(g, 40, 52));
    int soak = (int)fmaxf(1, roundf((1 + floorf(level * 0.9f)) * RANK[rank].hp));
    s.hp = is_boss(body) ? (int)roundf((96 + level * 18 + rint_(g, 0, 16)) * RANK[rank].hp)
         : role == 1 ? soak * 2 + 2 + rint_(g, 0, 2) : soak + (chance(g, 0.35f) ? 1 : 0);
    s.vy = is_boss(body) ? 34 * RANK[rank].vy
         : role == 1 ? (rrange(g, 72, 108) + fminf(level, 16) * 4) * RANK[rank].vy
                     : (rrange(g, 58, 90) + fminf(level, 18) * 5) * RANK[rank].vy;
    s.tint = unique ? 0xffffff : TINTS[(int)(rr(g) * 4)];
    s.amp = rrange(g, 48, 92) + level * 2.2f;
    s.period = fmaxf(0.28f, (is_boss(body) ? 0.82f : role == 1 ? 1.15f : 1.7f) - level * 0.035f + RANK[rank].period);
    s.worth = is_boss(body) ? 4000 + level * 120 : role == 1 ? 180 + s.hp * 22 : 70 + s.hp * 22;
    return s;
}

static void gen_stage(Stage *st, unsigned seed, int level, int width, int rank) {
    Rng g = {seed ^ (unsigned)((level + 1) * 0x9e3779b9u)};
    memset(st, 0, sizeof *st);
    int fresh = 0;
    for (int i = 0; i < 5; i++) if (UNLOCK_MIN[i] <= level) fresh = i;
    int boss = boss_for(level);
    if (level % 10 == 0 && boss >= 0) snprintf(st->motif, sizeof st->motif, "Boss - %s", BOSS_TITLE[boss - B_OWL]);
    else snprintf(st->motif, sizeof st->motif, "%s", UNLOCK_LABEL[fresh]);
    int waves = 3 + level / 2;
    if (waves > 8) waves = 8;
    float pad = 40 * S, span = fmaxf(120 * S, width - pad * 2), mid = width / 2.0f;
    for (int w = 0; w < waves; w++) {
        int form = (int)(rr(&g) * 5);
        int count = 4 + (int)(level * 0.55f) + w / 2;
        if (count > 14) count = 14;
        float elite = fminf(0.62f, (0.1f + level * 0.028f + w * 0.03f) * RANK[rank].elite);
        float gap = fmaxf(90, 230 - count * 6);
        for (int i = 0; i < count; i++) {
            float x, d;
            if (form == 0) { float t = count == 1 ? 0.5f : (float)i / (count - 1); x = pad + t * span; d = i ? 40 : 80; }
            else if (form == 1) { float m = (count - 1) / 2.0f; x = mid + (i - m) * 28 * S; d = 70 + fabsf(i - m) * 55; }
            else if (form == 2) { int left = i % 2 == 0; x = left ? pad + rrange(&g, 0, 36) : width - pad - rrange(&g, 0, 36); d = 90 + (i / 2) * 70.0f; }
            else if (form == 3) { float t = (float)i / (count > 1 ? count - 1 : 1); x = mid + sinf(t * PI * 3) * span * 0.42f; d = 95; }
            else { x = pad + fmodf(i * 53 * S + rint_(&g, 0, 40), span); d = (float)rint_(&g, (int)gap - 30, (int)gap + 20); }
            Spec s = genome(&g, level, chance(&g, elite) ? 1 : 0, -1, rank);
            s.x = x; s.delay = i == 0 ? fmaxf(d, 120) : d;
            st->w[w][st->n[w]++] = s;
        }
        st->nw++;
    }
    if (level % 10 == 0 && boss >= 0) {
        int w = st->nw++;
        Spec h = genome(&g, level, 2, boss, rank);
        h.x = width / 2.0f; h.delay = 320;
        st->w[w][st->n[w]++] = h;
        int n = 2 + (level / 10 < 3 ? level / 10 : 3), minion = newest(level);
        float inner = fmaxf(80, width - 100.0f);
        for (int i = 0; i < n; i++) {
            Spec e = genome(&g, level, 1, minion, rank);
            e.x = 50 * S + i * (inner / (n > 1 ? n - 1 : 1)) * 0.9f;
            e.delay = 90;
            int p[3] = {PT_SINE, PT_STRAFE, PT_ZIGZAG};
            e.pattern = p[(int)(rr(&g) * 3)];
            st->w[w][st->n[w]++] = e;
        }
    }
}

/* ---------- climate: season, terrain, weather ---------- */
enum { FL_NONE, FL_RAIN, FL_SNOW, FL_PETAL, FL_LEAF, FL_POLLEN };
typedef struct { const char *season, *weather, *terrain; Col skyTop, skyBot, hills, cloud; float fog; Col fogTint; float wind; int flake; Col flakeTint; float flakeFreq, flakeVy, flakeVx; int lightning; int terr; Col land; } Climate;
static const char *SEASONS[4] = {"Spring", "Summer", "Autumn", "Winter"};
static const char *TERRAIN[8] = {"Meadow", "Orchard", "Coast", "Woods", "Canyon", "Town", "Dunes", "Peaks"};
static const unsigned TERRAIN_SKY[8] = {0xd8f5b8, 0xf7c6de, 0x7ec8e8, 0x8fbf90, 0xf0a060, 0xe8d0a8, 0xf5d08a, 0xc8d8f0};
static const unsigned TERRAIN_PROP[8] = {0xb6f0c4, 0xffc4e0, 0xfff6e8, 0x3d9a5a, 0xe08a3c, 0xe24b5a, 0x3d9a5a, 0xeef6ff};
static const unsigned SEASON_LAND[4] = {0xfff0f6, 0xffffff, 0xffd0a0, 0xe4f0ff};
static const unsigned BASE[4][5] = {{0x8fd7f4, 0xf7c6de, 0xb6f0c4, 0xfff6e8, 18}, {0x6ec8f5, 0xc8f4a8, 0xffffff, 0xffffff, 12},
                                   {0xf0b27a, 0xf8e0a8, 0xffb060, 0xffe6c4, 28}, {0xb9d4ea, 0xeef6ff, 0xd7ecff, 0xf4fbff, 24}};
enum { W_CLEAR, W_BREEZE, W_BLOSSOM, W_RAIN, W_STORM, W_HEAT, W_LEAVES, W_FOG, W_SNOW, W_BLIZZARD };
static const char *WEATHER[10] = {"Clear", "Breeze", "Petals", "Rain", "Storm", "Haze", "Leaves", "Mist", "Snow", "Blizzard"};
static const int BY_SEASON[4][4] = {{W_CLEAR, W_BREEZE, W_BLOSSOM, W_RAIN}, {W_CLEAR, W_HEAT, W_BREEZE, W_STORM},
                                    {W_CLEAR, W_LEAVES, W_FOG, W_RAIN}, {W_CLEAR, W_SNOW, W_FOG, W_BLIZZARD}};

static Climate climate_for(int level, unsigned seed) {
    Climate c;
    memset(&c, 0, sizeof c);
    int season = ((level < 1 ? 1 : level) - 1) / 4 % 4;
    int block = ((level < 1 ? 1 : level) - 1) / 3;
    Rng g = {(seed ^ (unsigned)(block * 7919) ^ (unsigned)SEASONS[season][0]) & 0xffffffffu};
    static const int BOSS_W[4] = {W_STORM, W_STORM, W_FOG, W_BLIZZARD}, BOSS_T[4] = {1, 4, 3, 7};
    int weather = level % 10 == 0 ? BOSS_W[season] : BY_SEASON[season][(int)(rr(&g) * 4)];
    int terr = level % 10 == 0 ? BOSS_T[season] : (((level < 1 ? 1 : level) - 1) / 2) % 8;
    c.season = SEASONS[season]; c.weather = WEATHER[weather]; c.terrain = TERRAIN[terr]; c.terr = terr;
    c.skyTop = hexc(BASE[season][0]); c.skyBot = hexc(TERRAIN_SKY[terr]); c.hills = hexc(SEASON_LAND[season]);
    c.cloud = hexc(BASE[season][3]); c.wind = (float)BASE[season][4]; c.fogTint = hexc(0xf4fbff);
    c.land = mixc(hexc(TERRAIN_PROP[terr]), hexc(SEASON_LAND[season]), 0.35f);
    c.flakeVy = 90;
    switch (weather) {
    case W_BREEZE: c.wind = 42; c.fog = 0.04f; break;
    case W_BLOSSOM: c.flake = FL_PETAL; c.flakeTint = hexc(0xffc4e0); c.flakeFreq = 90; c.flakeVy = 46; c.flakeVx = -18; break;
    case W_RAIN: c.skyTop = hexc(0x6a92b4); c.skyBot = hexc(0x9eb8c8); c.flake = FL_RAIN; c.flakeTint = hexc(0xcfe8ff); c.flakeFreq = 28; c.flakeVy = 280; c.flakeVx = -30; c.fog = 0.1f; c.cloud = hexc(0xc8d4de); break;
    case W_STORM: c.skyTop = hexc(0x3f5a78); c.skyBot = hexc(0x6d8498); c.flake = FL_RAIN; c.flakeTint = hexc(0xb8d4ee); c.flakeFreq = 16; c.flakeVy = 380; c.flakeVx = -70; c.fog = 0.16f; c.fogTint = hexc(0x4a6078); c.cloud = hexc(0x8aa0b4); c.hills = hexc(0x9ec4a0); c.lightning = 1; break;
    case W_HEAT: c.skyTop = hexc(0x5eb6f0); c.skyBot = hexc(0xffe08a); c.flake = FL_POLLEN; c.flakeTint = hexc(0xffe08a); c.flakeFreq = 110; c.flakeVy = 22; c.flakeVx = 12; c.fog = 0.08f; c.fogTint = hexc(0xffe08a); break;
    case W_LEAVES: c.flake = FL_LEAF; c.flakeTint = hexc(0xe08a3c); c.flakeFreq = 80; c.flakeVy = 52; c.flakeVx = -28; break;
    case W_FOG: c.fog = 0.28f; c.fogTint = hexc(0xe8f0f6); c.cloud = hexc(0xe8eef4); break;
    case W_SNOW: c.flake = FL_SNOW; c.flakeTint = hexc(0xffffff); c.flakeFreq = 55; c.flakeVy = 42; c.flakeVx = -12; c.fog = 0.1f; break;
    case W_BLIZZARD: c.skyTop = hexc(0x8aa8c4); c.skyBot = hexc(0xd5e6f4); c.flake = FL_SNOW; c.flakeTint = hexc(0xffffff); c.flakeFreq = 18; c.flakeVy = 140; c.flakeVx = -90; c.fog = 0.22f; break;
    default: break;
    }
    return c;
}

/* ---------- save ---------- */
typedef struct { int version, diff, best[3], mute_music; } Save;
static Save sv = {.version = 1, .diff = D_NORMAL};

/* ---------- state ---------- */
enum { PH_TITLE, PH_PLAY, PH_PAUSE, PH_UPGRADE, PH_OVER };
static int phase = PH_TITLE, menu;
enum { UP_FIRE, UP_MISSILES, UP_SHIELDS, UP_SPEED, UP_TWIN, UP_N };
static const char *UP_TITLE[UP_N] = {"Firepower", "Missiles", "Shields", "Speed", "Twin Bee"};
static const int CAPS[4] = {8, 6, 8, 6};
static int stats[4], twins, level, hp, maxhp, spare, score;
static unsigned run_seed;
static float run_t;
static Stage stage;
static int wave_i, queue_i, level_busy, run_active, clearing;
static float spawn_wait, shot_cd, missile_cd, invuln, clear_at, t_now, flash_t, shake_t, lightning_at;
static Col flash_c;
static Climate clim, clim_from;
static float clim_blend = 1;
static char motif[48];
static char boss_name[32];
static int boss_hp, boss_max;

typedef struct { int alive, body, pattern, fire, hp, maxhp, worth, burst, intro, isboss; float x, y, vx, vy, size, amp, period, shoot_at, t, flash; unsigned tint; } Enemy;
typedef struct { int alive; float x, y, vx, vy, size, rot; int missile; } Shot;
typedef struct { int alive; float x, y, vx, vy; } Pellet;
typedef struct { int alive; float x, y, vx, vy; } Heart;
typedef struct { int alive; float x, y, t, size; } Boom;
typedef struct { float x, y, vx, vy, size, rot, spin; int alive; } Flake;
typedef struct { float x, y, w, h, vy; } Cloud;
#define NE 96
static Enemy en[NE];
static Shot sh[240];
static Pellet pl[220];
static Heart ht[8];
static Boom bm[32];
static Flake fk[80];
static Cloud cl[7];
static float px, py, pvx, ptilt;               /* Bumble */
static float wx, wy;                            /* the Twin Bee */
static int wing_hp, wing_on;
static float wing_inv, hill_off, mid_off, flake_acc;

static SDL_Texture *tx_body[B_N], *tx_player, *tx_shot, *tx_missile, *tx_pellet, *tx_boom, *tx_mascot;

/* ---------- sound ---------- */
static void tone(float f, float d, int w, float v, float when, float slide_to) {
    eg_tone_at(when, f, d, w, v * 4.5f, slide_to > 0 ? (slide_to - f) / d : 0);
}
static void arp(const float *n, int k, float step, int w, float v) { for (int i = 0; i < k; i++) tone(n[i], step * 1.6f, w, v, i * step, 0); }
static float last_pew, last_pel, last_tick;
static void sfx(const char *s) {
    if (!strcmp(s, "shoot")) { if (t_now - last_pew < 0.05f) return; last_pew = t_now; tone(980 + eg_rand() * 80, 0.06f, EW_SQUARE, 0.018f, 0, 620); tone(1480, 0.03f, EW_TRI, 0.01f, 0, 0); }
    else if (!strcmp(s, "missile")) { eg_rumble(0.35f, 0.45f, 80); tone(180, 0.16f, EW_SAW, 0.03f, 0, 420); tone(520, 0.08f, EW_SQUARE, 0.016f, 0.04f, 240); }
    else if (!strcmp(s, "hit")) { if (t_now - last_tick < 0.03f) return; last_tick = t_now; tone(620 + eg_rand() * 80, 0.05f, EW_TRI, 0.028f, 0, 280); }
    else if (!strcmp(s, "bosshit")) { eg_rumble(0.28f, 0.38f, 40); tone(210, 0.07f, EW_SQUARE, 0.03f, 0, 0); tone(340, 0.05f, EW_TRI, 0.02f, 0.02f, 0); }
    else if (!strcmp(s, "boom")) { eg_rumble(0.55f, 0.40f, 130); tone(700, 0.18f, EW_NOISE, 0.08f, 0, 0); tone(160, 0.14f, EW_SAW, 0.03f, 0, 70); tone(90, 0.2f, EW_TRI, 0.022f, 0, 0); }
    else if (!strcmp(s, "bossboom")) { eg_rumble(1.00f, 0.85f, 380); tone(500, 0.42f, EW_NOISE, 0.11f, 0, 0); tone(140, 0.28f, EW_SAW, 0.04f, 0, 48); float n[4] = {392, 330, 262, 196}; arp(n, 4, 0.07f, EW_TRI, 0.024f); }
    else if (!strcmp(s, "pellet")) { if (t_now - last_pel < 0.08f) return; last_pel = t_now; tone(280 + eg_rand() * 40, 0.05f, EW_SQUARE, 0.012f, 0, 160); }
    else if (!strcmp(s, "pop")) tone(740, 0.04f, EW_TRI, 0.016f, 0, 400);
    else if (!strcmp(s, "bell")) { float n[4] = {784, 988, 1175, 1568}; arp(n, 4, 0.055f, EW_SINE, 0.032f); }
    else if (!strcmp(s, "hurt")) { eg_rumble(0.85f, 0.65f, 200); tone(220, 0.12f, EW_SQUARE, 0.04f, 0, 90); tone(400, 0.12f, EW_NOISE, 0.04f, 0, 0); }
    else if (!strcmp(s, "die")) { eg_rumble(1.00f, 0.85f, 380); tone(330, 0.4f, EW_SAW, 0.04f, 0, 70); tone(196, 0.5f, EW_SQUARE, 0.03f, 0.05f, 50); tone(350, 0.35f, EW_NOISE, 0.07f, 0, 0); }
    else if (!strcmp(s, "upgrade")) { float n[4] = {523, 659, 784, 1046}; arp(n, 4, 0.07f, EW_SINE, 0.034f); }
    else if (!strcmp(s, "twin")) { float n[4] = {659, 784, 988, 1318}; arp(n, 4, 0.06f, EW_TRI, 0.03f); }
    else if (!strcmp(s, "warning")) { eg_rumble(0.50f, 0.50f, 200); tone(392, 0.16f, EW_SQUARE, 0.036f, 0, 0); tone(262, 0.18f, EW_SQUARE, 0.03f, 0.16f, 0); tone(392, 0.16f, EW_SQUARE, 0.036f, 0.34f, 0); tone(196, 0.28f, EW_SAW, 0.024f, 0.5f, 0); }
    else if (!strcmp(s, "clear")) { float n[5] = {523, 659, 784, 988, 1318}; arp(n, 5, 0.08f, EW_SINE, 0.03f); }
    else if (!strcmp(s, "start")) { float n[4] = {392, 523, 659, 784}; arp(n, 4, 0.07f, EW_TRI, 0.032f); }
    else if (!strcmp(s, "ui")) tone(880, 0.04f, EW_SINE, 0.02f, 0, 0);
}
/* the original's gentle music loop, scheduled a beat at a time */
static const float PAD[8] = {130.81f, 110, 87.31f, 98, 146.83f, 110, 87.31f, 123.47f}, FIFTH[8] = {196, 164.81f, 130.81f, 146.83f, 220, 164.81f, 130.81f, 185},
                   BASS[8] = {65.41f, 55, 43.65f, 49, 73.42f, 55, 43.65f, 61.74f}, SCALE[6] = {261.63f, 293.66f, 329.63f, 392, 440, 523.25f};
static const int MOTIF[16] = {0, 2, 4, 2, 3, 4, 2, 0, 4, 5, 4, 2, 3, 2, 0, 2};
static float music_next;
static int music_beat;
static void music_tick(void) {
    if (sv.mute_music) return;
    const float BEAT = 60.0f / 68;
    if (music_next < t_now - 0.4f) music_next = t_now;
    while (music_next < t_now + 0.3f) {
        int i = music_beat % 128, bar = i / 4 % 8;
        float when = music_next - t_now;
        if (i % 4 == 0) {
            eg_tone_at(when, PAD[bar], BEAT * 4.4f, EW_SINE, 0.07f * 1.6f, 0);
            eg_tone_at(when, FIFTH[bar], BEAT * 4.4f, EW_SINE, 0.045f * 1.6f, 0);
            eg_tone_at(when, BASS[bar], BEAT * 3.8f, EW_TRI, 0.08f * 1.8f, 0);
        }
        if (i % 2 == 0) {
            int cyc = i / 32 % 4, shift = cyc == 2 ? 1 : cyc == 3 ? -1 : 0, idx = MOTIF[i % 16] + shift;
            idx = idx < 0 ? 0 : idx > 5 ? 5 : idx;
            eg_tone_at(when, SCALE[idx] * (cyc == 1 ? 0.5f : 1), BEAT * 2.2f, EW_SINE, 0.055f * 1.6f, 0);
        }
        music_beat++;
        music_next += BEAT;
    }
}

/* ---------- game rules ---------- */
static float key_speed(void) { return 340 * S * (0.9f + stats[UP_SPEED] * 0.1f); }
static float shot_delay(void) { return fmaxf(0.055f, 0.22f - stats[UP_FIRE] * 0.018f - stats[UP_SPEED] * 0.006f); }
static float shot_vy(void) { return (500 + stats[UP_SPEED] * 26 + stats[UP_FIRE] * 6) * S; }
static float missile_delay(void) { return stats[UP_MISSILES] <= 0 ? 999 : fmaxf(0.4f, 2.2f - stats[UP_MISSILES] * 0.28f); }
static int missile_count(void) { return stats[UP_MISSILES] <= 0 ? 0 : (1 + (stats[UP_MISSILES] - 1) / 2 > 4 ? 4 : 1 + (stats[UP_MISSILES] - 1) / 2); }
static float missile_spd(void) { return (300 + stats[UP_MISSILES] * 14 + stats[UP_SPEED] * 12) * S; }
static int base_hp(void) { return sv.diff == D_EASY ? 5 : 3; }
static float score_mult(void) { return sv.diff == D_EASY ? 0.5f : sv.diff == D_HARD ? 2 : 1; }
static void bump(int n) { score += (int)roundf(n * score_mult()); }

static void boom(float x, float y, float size) { for (int i = 0; i < 32; i++) if (!bm[i].alive) { bm[i] = (Boom){1, x, y, 0, size}; return; } }
static void flash(Col c, float t) { flash_c = c; flash_t = t; }

static void load_level(int n) {
    gen_stage(&stage, run_seed, n, FW, sv.diff);
    snprintf(motif, sizeof motif, "%s", stage.motif);
    wave_i = 0; queue_i = 0; spawn_wait = 0.35f; level_busy = 1;
    Climate next = climate_for(n, run_seed);
    if (strcmp(next.season, clim.season) || strcmp(next.weather, clim.weather) || strcmp(next.terrain, clim.terrain)) { clim_from = clim; clim_blend = clim.season ? 0 : 1; }
    clim = next;
    lightning_at = 5 + eg_rand() * 6;
}

static void start_run(void) {
    memset(stats, 0, sizeof stats);
    stats[UP_FIRE] = 1; stats[UP_SPEED] = 1;
    twins = 0; level = 1; score = 0; spare = 0;
    maxhp = base_hp(); hp = maxhp;
    run_seed = (unsigned)(time(NULL) ^ SDL_GetTicks() * 2654435761u) | 1;
    memset(en, 0, sizeof en); memset(sh, 0, sizeof sh); memset(pl, 0, sizeof pl); memset(ht, 0, sizeof ht);
    px = FW / 2.0f; py = FH - 80; invuln = 0.8f; shot_cd = 0; missile_cd = 0.5f;
    run_active = 1; clearing = 0; wing_on = 0; run_t = t_now;
    boss_name[0] = 0;
    phase = PH_PLAY;
    sfx("start");
    load_level(1);
}

static void spawn(Spec *s) {
    for (int i = 0; i < NE; i++) {
        if (en[i].alive) continue;
        Enemy *e = &en[i];
        memset(e, 0, sizeof *e);
        e->alive = 1; e->body = s->body; e->pattern = s->pattern; e->fire = s->fire;
        e->hp = e->maxhp = s->hp; e->worth = s->worth; e->amp = s->amp * S; e->period = s->period;
        e->x = s->x; e->y = -36; e->vx = 0; e->vy = s->vy * S; e->size = s->size * S; e->tint = s->tint;
        e->t = s->x * 0.02f; e->shoot_at = s->period * 0.4f;
        e->isboss = is_boss(s->body); e->intro = e->isboss;
        if (e->isboss) {
            snprintf(boss_name, sizeof boss_name, "%s", BOSS_TITLE[s->body - B_OWL]);
            boss_hp = boss_max = s->hp;
            sfx("warning");
            flash(RGB(255, 90, 106), 0.18f);
        }
        return;
    }
}

static void enemy_shot(float x, float y, float vx, float vy, int has_vy) {
    for (int i = 0; i < 220; i++)
        if (!pl[i].alive) {
            float fall = has_vy ? vy : (140 + fminf(level, 16) * 5) * (sv.diff == D_EASY ? 0.85f : sv.diff == D_HARD ? 1.2f : 1);
            pl[i] = (Pellet){1, x, y, vx * S, fall * S};
            sfx("pellet");
            return;
        }
}
static void aimed(Enemy *e, float spd) { float a = atan2f(py - e->y, px - e->x); enemy_shot(e->x, e->y + 9, cosf(a) * spd, sinf(a) * spd, 1); }
static void fan(Enemy *e, int n, float spread) { float m = (n - 1) / 2.0f; for (int i = 0; i < n; i++) enemy_shot(e->x, e->y + 12, (i - m) * spread, 165, 1); }
static void rain(Enemy *e) { enemy_shot(e->x - 36, e->y + 6, 0, 150, 1); enemy_shot(e->x, e->y + 9, 0, 170, 1); enemy_shot(e->x + 36, e->y + 6, 0, 150, 1); }
static void ring(Enemy *e, int n, float spd) { float sp = e->t * 1.4f; for (int i = 0; i < n; i++) { float a = sp + i * 2 * PI / n; enemy_shot(e->x, e->y, cosf(a) * spd, sinf(a) * spd, 1); } }
static void burstshot(Enemy *e, int n) { for (int i = 0; i < n; i++) enemy_shot(e->x + (i - (n - 1) / 2.0f) * 8, e->y + 10, 0, 180, 1); }
static int boss_phase(Enemy *e) { float r = (float)e->hp / (e->maxhp ? e->maxhp : 1); return r > 0.6f ? 0 : r > 0.3f ? 1 : 2; }

static void enemy_fire(Enemy *e, float dt) {
    if (e->isboss) {
        if (e->intro) return;
        e->shoot_at -= dt;
        if (e->shoot_at > 0) return;
        int ph = boss_phase(e);
        float period = fmaxf(0.28f, e->period * (ph == 2 ? 0.62f : ph == 1 ? 0.8f : 1));
        switch (e->body) {
        case B_OWL: if (ph == 0) fan(e, 3, 55); else if (ph == 1) { aimed(e, 210); fan(e, 3, 40); } else ring(e, 8, 150); break;
        case B_QUEEN: if (ph == 0) rain(e); else if (ph == 1) fan(e, 5, 70); else { rain(e); aimed(e, 200); } break;
        case B_WHALE: if (ph == 0) { enemy_shot(e->x - 27, e->y + 15, -30, 150, 1); enemy_shot(e->x + 27, e->y + 15, 30, 150, 1); } else if (ph == 1) fan(e, 5, 50); else ring(e, 10, 130); break;
        case B_PEACH: if (ph == 0) ring(e, 6, 120); else if (ph == 1) fan(e, 5, 80); else { ring(e, 8, 160); aimed(e, 230); } break;
        default: if (ph == 0) fan(e, 3, 80); else if (ph == 1) burstshot(e, 4); else { ring(e, 8, 170); aimed(e, 240); }
        }
        e->shoot_at = period;
        return;
    }
    if (e->fire == F_NONE) return;
    e->shoot_at -= dt;
    if (e->shoot_at > 0) return;
    if (e->fire == F_BURST) {
        if (e->burst <= 0) e->burst = 3;
        enemy_shot(e->x, e->y + 12, 0, 0, 0);
        e->burst--;
        e->shoot_at = e->burst > 0 ? 0.12f : e->period;
        return;
    }
    if (e->fire == F_DOWN) enemy_shot(e->x, e->y + 12, 0, 0, 0);
    else if (e->fire == F_AIMED) aimed(e, 190);
    else if (e->fire == F_SPREAD) { enemy_shot(e->x, e->y + 12, -70, 0, 0); enemy_shot(e->x, e->y + 12, 0, 0, 0); enemy_shot(e->x, e->y + 12, 70, 0, 0); }
    e->shoot_at = e->period;
}

static void steer_boss(Enemy *e, float dt) {
    float park = fmaxf(196 * S, FH * 0.33f), ceil_ = fmaxf(176 * S, FH * 0.29f);
    if (e->intro) {
        e->vy = 86 * S; e->vx = 0;
        if (e->y >= park) { e->intro = 0; e->y = park; e->vx = e->vy = 0; }
        return;
    }
    int ph = boss_phase(e);
    float t = e->t;
    switch (e->body) {
    case B_OWL:
        e->vx = sinf(t * 1.3f) * (90 + ph * 30) * S;
        if (ph < 2) e->vy = e->y > park ? -20 * S : 0;
        else { int dive = sinf(t * 0.9f) > 0.2f; e->vy = dive && e->y < 280 * S ? 130 * S : e->y > park ? -90 * S : 0; }
        break;
    case B_QUEEN: e->vx = (sinf(t * (1.4f + ph * 0.4f)) >= 0 ? 1 : -1) * (110 + ph * 28) * S; e->vy = (e->y > park ? -16 : 10) * S; break;
    case B_WHALE: e->vx = sinf(t * 0.7f) * 55 * S; e->vy = sinf(t * 0.5f) * 18 * S; break;
    case B_PEACH: e->vx = (FW / 2.0f + sinf(t * 0.8f) * 40 - e->x) * 2; e->vy = e->y > park ? -12 * S : 0; break;
    default: e->vx = (sinf(t * (3 + ph)) >= 0 ? 1 : -1) * (120 + ph * 20) * S; e->vy = e->y > park + 12 ? -40 * S : sinf(t * 2) * 20 * S;
    }
    (void)dt;
    e->x = clampf(e->x, 40, FW - 40);
    e->y = clampf(e->y, ceil_, 320 * S);
}

static void kill_enemy(Enemy *e);
static void hurt_player(void) {
    if (invuln > 0 || !run_active || getenv("HA_GOD")) return;     /* HA_GOD: testing */
    invuln = 1.15f + stats[UP_SHIELDS] * 0.08f;
    sfx("hurt");
    shake_t = 0.16f;
    flash(RGB(255, 90, 106), 0.08f);
    hp--;
    if (hp <= 0) {
        sfx("die");
        boom(px, py, 52 * S);
        run_active = 0; wing_on = 0;
        if (score > sv.best[sv.diff]) { sv.best[sv.diff] = score; eg_save(&sv, sizeof sv); }
        clear_at = t_now;
        phase = PH_OVER;
        menu = 0;
    }
}
static void drop_heart(float x, float y) { for (int i = 0; i < 8; i++) if (!ht[i].alive) { ht[i] = (Heart){1, x, y, (eg_rand() * 32 - 16) * S, 70 * S}; return; } }
static void heal(int n) {
    int room = maxhp - hp;
    int used = n < room ? n : room;
    hp += used;
    spare += n - used;
}
static void kill_enemy(Enemy *e) {
    bump(e->worth);
    boom(e->x, e->y, 52 * S);
    if (e->isboss) {
        for (int i = 0; i < 5; i++) boom(e->x + eg_rand() * 56 - 28, e->y + eg_rand() * 44 - 22, 52 * S);
        drop_heart(e->x - 12, e->y); drop_heart(e->x + 12, e->y);
        boss_name[0] = 0;
        shake_t = 0.28f;
        flash(RGB(255, 246, 232), 0.2f);
        sfx("bossboom");
    } else {
        if (eg_rand() < 0.02f) drop_heart(e->x, e->y);
        shake_t = fmaxf(shake_t, 0.08f);
        sfx("boom");
    }
    e->alive = 0;
}
static void strike(Enemy *e, int dmg) {
    if (e->intro) return;
    e->hp -= dmg;
    sfx(e->isboss ? "bosshit" : "hit");
    e->flash = 0.05f;
    if (e->isboss) boss_hp = e->hp > 0 ? e->hp : 0;
    if (e->hp <= 0) kill_enemy(e);
}

static void spawn_shot(float x, float y, float vx, int missile) {
    for (int i = 0; i < 240; i++)
        if (!sh[i].alive) {
            float sz = missile ? (28 + stats[UP_MISSILES] * 2) * S : (20 + fminf(stats[UP_FIRE], 6)) * S;
            sh[i] = (Shot){1, x, y, vx * S, missile ? -280 * S : -shot_vy(), sz, 0, missile};
            return;
        }
}
static void volleys(float x, float y) {
    int f = stats[UP_FIRE];
    float yy = y - 16;
    spawn_shot(x, yy, 0, 0);
    if (f >= 3) { float gap = (f >= 6 ? 10 : 6) * S, drift = f >= 6 ? 18 : 12; spawn_shot(x - gap, yy + 2, -drift, 0); spawn_shot(x + gap, yy + 2, drift, 0); }
    if (f >= 6) spawn_shot(x, yy - 6, 0, 0);
}

static float aabb(float ax, float ay, float bx, float by, float r) { float dx = ax - bx, dy = ay - by; return dx * dx + dy * dy < r * r; }

static void step(float dt) {
    /* fly */
    float mx = eg.ax, my = eg.ay;
    float l = hypotf(mx, my);
    if (l > 1) { mx /= l; my /= l; }
    float spd = key_speed() * (eg_held(EB_L) ? 0.5f : 1);
    pvx = mx * spd;
    px = clampf(px + mx * spd * dt, 16, FW - 16);
    py = clampf(py + my * spd * dt, 40, FH - 22);
    ptilt += (mx * 8 - ptilt) * fminf(1, dt * 12);
    if (wing_on) {
        float tx = px + fmaxf(52 * S, FW * 0.1f), ty = py;
        wx += (tx - wx) * fminf(1, dt * 10); wy += (ty - wy) * fminf(1, dt * 10);
        wx = clampf(wx, 16, FW - 16);
        if (wing_inv > 0) wing_inv -= dt;
    }
    /* fire */
    shot_cd -= dt; missile_cd -= dt;
    if (shot_cd < 0) shot_cd = 0;
    if (missile_cd < 0) missile_cd = 0;
    if (eg_held(EB_A) && shot_cd <= 0) { shot_cd = shot_delay(); volleys(px, py); if (wing_on) volleys(wx, wy); sfx("shoot"); }
    int n = missile_count();
    if (n > 0 && missile_cd <= 0 && eg_held(EB_B)) {
        missile_cd = missile_delay();
        for (int i = 0; i < n; i++) {
            float spread = n == 1 ? 0 : (i - (n - 1) / 2.0f) * 9;
            spawn_shot(px + spread, py - 15, 0, 1);
            if (wing_on) spawn_shot(wx + spread, wy - 14, 0, 1);
        }
        sfx("missile");
    }
    /* spawn */
    if (level_busy && queue_i < stage.n[wave_i]) {
        spawn_wait -= dt;
        if (spawn_wait <= 0) { Spec *s = &stage.w[wave_i][queue_i++]; spawn(s); spawn_wait = s->delay / 1000.0f; }
    }
    /* enemies */
    for (int i = 0; i < NE; i++) {
        Enemy *e = &en[i];
        if (!e->alive) continue;
        if (e->flash > 0) e->flash -= dt;
        e->t += dt;
        if (e->isboss) { steer_boss(e, dt); enemy_fire(e, dt); }
        else {
            float t = e->t, amp = e->amp;
            switch (e->pattern) {
            case PT_SINE: e->vx = sinf(t * 2.2f) * amp; break;
            case PT_DIVE: { float toward = px > e->x ? 1 : px < e->x ? -1 : 0; e->vx += (toward * amp - e->vx) * 0.05f; break; }
            case PT_ZIGZAG: e->vx = (sinf(t * 4.2f) >= 0 ? 1 : -1) * amp; break;
            case PT_SPIRAL: e->vx = cosf(t * 3) * amp; e->vy = (56 + sinf(t * 3) * 28) * S; break;
            case PT_STRAFE: if (e->y > 90 * S && e->y < 280 * S) e->vy = 22 * S; e->vx = (sinf(t * 1.6f) >= 0 ? 1 : -1) * amp; break;
            default: if (e->y > 118 * S) e->vy = 0; e->vx = sinf(t * 1.1f) * amp;
            }
            enemy_fire(e, dt);
        }
        e->x += e->vx * dt; e->y += e->vy * dt;
        if (!e->isboss) e->x = clampf(e->x, -20, FW + 20);
        if (!e->isboss && (e->y > FH + 60 || e->y < -80)) e->alive = 0;
        /* rams */
        float rr2 = e->size * 0.35f + 9;
        if (run_active && aabb(e->x, e->y, px, py, rr2)) { hurt_player(); if (!e->isboss) kill_enemy(e); continue; }
        if (wing_on && wing_inv <= 0 && aabb(e->x, e->y, wx, wy, rr2)) {
            wing_inv = 0.9f;
            if (--wing_hp <= 0) { wing_on = 0; twins = 0; boom(wx, wy, 52 * S); }
            sfx("hurt");
            if (!e->isboss) kill_enemy(e);
        }
    }
    /* shots and missiles */
    for (int i = 0; i < 240; i++) {
        Shot *s = &sh[i];
        if (!s->alive) continue;
        if (s->missile) {
            Enemy *best = NULL;
            float bd = 1e9f;
            for (int k = 0; k < NE; k++) if (en[k].alive) { float d = hypotf(en[k].x - s->x, en[k].y - s->y); if (d < bd) { bd = d; best = &en[k]; } }
            if (best) { float a = atan2f(best->y - s->y, best->x - s->x); s->vx = cosf(a) * missile_spd(); s->vy = sinf(a) * missile_spd(); s->rot = a + PI / 2; }
        }
        s->x += s->vx * dt; s->y += s->vy * dt;
        if (s->y < -30 || s->y > FH + 30 || s->x < -30 || s->x > FW + 30) { s->alive = 0; continue; }
        for (int k = 0; k < NE && s->alive; k++) {
            Enemy *e = &en[k];
            if (e->alive && aabb(s->x, s->y, e->x, e->y, e->size * (e->isboss ? 0.31f : 0.35f) + 8)) { s->alive = 0; strike(e, s->missile ? 3 : 1); }
        }
        /* shots break enemy pellets */
        for (int k = 0; k < 220 && s->alive; k++)
            if (pl[k].alive && fabsf(s->x - pl[k].x) < 16 && fabsf(s->y - pl[k].y) < 19) { pl[k].alive = 0; boom(pl[k].x, pl[k].y, 30 * S); sfx("pop"); }
    }
    /* pellets */
    for (int i = 0; i < 220; i++) {
        Pellet *p = &pl[i];
        if (!p->alive) continue;
        p->x += p->vx * dt; p->y += p->vy * dt;
        if (p->y > FH + 30 || p->y < -30 || p->x < -30 || p->x > FW + 30) { p->alive = 0; continue; }
        if (run_active && aabb(p->x, p->y, px, py, 13)) { p->alive = 0; hurt_player(); continue; }
        if (wing_on && wing_inv <= 0 && aabb(p->x, p->y, wx, wy, 12)) {
            p->alive = 0; wing_inv = 0.9f; sfx("hurt");
            if (--wing_hp <= 0) { wing_on = 0; twins = 0; boom(wx, wy, 52 * S); }
        }
    }
    /* hearts */
    for (int i = 0; i < 8; i++) {
        Heart *h = &ht[i];
        if (!h->alive) continue;
        h->x += h->vx * dt; h->y += h->vy * dt;
        if (h->y > FH + 30) { h->alive = 0; continue; }
        if (aabb(h->x, h->y, px, py, 24) || (wing_on && aabb(h->x, h->y, wx, wy, 24))) { h->alive = 0; heal(1); bump(50); sfx("bell"); }
    }
    if (invuln > 0) invuln -= dt;
    /* the level ends when every wave is spent */
    if (level_busy && queue_i >= stage.n[wave_i]) {
        int live = 0;
        for (int i = 0; i < NE; i++) live += en[i].alive;
        if (!live) {
            if (wave_i + 1 < stage.nw) { wave_i++; queue_i = 0; spawn_wait = 0.35f; }
            else { level_busy = 0; clearing = 1; clear_at = t_now; }
        }
    }
    if (clearing && t_now - clear_at > 0.42f) {
        clearing = 0;
        sfx("clear");
        memset(pl, 0, sizeof pl);
        phase = PH_UPGRADE;
        menu = 0;
    }
}

static int at_cap(int id) { return id == UP_TWIN ? twins >= 1 : stats[id] >= CAPS[id]; }
static const char *next_blurb(int id) {
    if (id == UP_TWIN) return twins ? "Already flying with you." : "A pink bee flies at your right side.";
    int lv = stats[id];
    if (id == UP_FIRE) return lv < 2 ? "Quicker honey shots." : lv < 3 ? "Tiny side shots join the stream." : lv < 6 ? "The stream runs hotter." : "A double core of bee-shot.";
    if (id == UP_MISSILES) return lv < 1 ? "Unlock chasing rockets - hold B to launch." : lv < 3 ? "Rockets come more often." : lv < 5 ? "A second rocket joins." : "A small swarm of bees.";
    if (id == UP_SHIELDS) return "Plus one hull and a little repair.";
    return lv < 3 ? "Faster flying, faster shots." : "Even zippier. Missiles snap to targets.";
}
static void apply_upgrade(int id) {
    if (id == UP_TWIN) { twins = 1; wing_on = 1; wing_hp = 2; wing_inv = 0.8f; wx = px + 40; wy = py; sfx("twin"); }
    else {
        stats[id] = stats[id] + 1 > CAPS[id] ? CAPS[id] : stats[id] + 1;
        maxhp = base_hp() + stats[UP_SHIELDS];
        if (id == UP_SHIELDS) hp = hp + 2 > maxhp ? maxhp : hp + 2;
        sfx("upgrade");
    }
    int room = maxhp - hp, used = spare < room ? spare : room;
    hp += used; spare -= used;
    level++;
    px = FW / 2.0f; py = FH - 80; invuln = 0.55f;
    memset(sh, 0, sizeof sh);
    run_active = 1;
    if (twins && !wing_on) { wing_on = 1; wing_hp = 2; wx = px + 40; wy = py; }
    load_level(level);
    phase = PH_PLAY;
}

/* ---------- drawing ---------- */
/* a sprite's natural size in field units: one art pixel = two field units */
static float nat(SDL_Texture *t) { int w = 0; if (t) SDL_QueryTexture(t, NULL, NULL, &w, NULL); return (float)w; }
static void sprite(SDL_Texture *t, int frame, float x, float y, float w, float h, float rot, Col tint, float a, int add) {
    if (!t) return;
    int tw = 0;
    SDL_QueryTexture(t, NULL, NULL, &tw, NULL);
    int fs = tw / 2;
    SDL_Rect src = {(frame % 2) * fs, (frame / 2 % 2) * fs, fs, fs};
    SDL_FRect dst = {FX + x - w / 2, y - h / 2, w, h};
    SDL_SetTextureColorMod(t, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(t, (Uint8)(clampf(a, 0, 1) * 255));
    SDL_SetTextureBlendMode(t, add ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
    SDL_RenderCopyExF(eg.ren, t, &src, &dst, rot * 180 / PI, NULL, SDL_FLIP_NONE);
}

static Climate cur_clim(void) {
    if (clim_blend >= 1 || !clim_from.season) return clim;
    Climate c = clim;
    float u = clim_blend * clim_blend * (3 - 2 * clim_blend);
    c.skyTop = mixc(clim_from.skyTop, clim.skyTop, u); c.skyBot = mixc(clim_from.skyBot, clim.skyBot, u);
    c.hills = mixc(clim_from.hills, clim.hills, u); c.land = mixc(clim_from.land, clim.land, u);
    c.cloud = mixc(clim_from.cloud, clim.cloud, u); c.fog = clim_from.fog + (clim.fog - clim_from.fog) * u;
    c.fogTint = mixc(clim_from.fogTint, clim.fogTint, u);
    return c;
}

/* the sky: gradient, scrolling hills shaped by the terrain, clouds, weather */
static void draw_sky(float dt, int moving) {
    Climate c = cur_clim();
    for (int y = 0; y < FH; y += 4) eg_rect(FX, y, FW, 4, mixc(c.skyTop, c.skyBot, (float)y / FH));
    if (moving) { hill_off += 24 * S * dt; mid_off += 32 * S * dt; }
    /* far hills and near terrain as rolling silhouettes */
    static const float SHAPE[8][3] = {{0.020f, 18, 0.5f}, {0.035f, 22, 1}, {0.012f, 10, 0.3f}, {0.05f, 30, 1.6f},
                                      {0.018f, 46, 0.4f}, {0.08f, 14, 2}, {0.01f, 26, 0.2f}, {0.03f, 60, 1.4f}};
    const float *sp = SHAPE[c.terr];
    for (int layer = 0; layer < 2; layer++) {
        Col col = layer ? c.land : mixc(c.hills, c.skyBot, 0.45f);
        float base = layer ? FH - 50 * S : FH - 110 * S, amp = layer ? sp[1] : sp[1] * 1.6f, off = layer ? mid_off : hill_off;
        for (int x = 0; x < FW; x += 2) {
            float h = sinf((x + off * 0.6f) * sp[0]) * amp + sinf((x * 2.3f + off) * sp[0] * sp[2]) * amp * 0.4f;
            int top = (int)(base - h);
            eg_rect(FX + x, top & ~1, 2, FH - (top & ~1), col);
        }
    }
    /* sparkles on the near layer: little flowers, waves, roofs */
    for (int i = 0; i < 14; i++) {
        float x = fmodf(i * 61.3f + 7, FW), y = fmodf(i * 37.9f + mid_off, 90) + FH - 70 * S;
        eg_circle(FX + x, y, 2.2f, alpha(RGB(255, 255, 255), 0.5f));
    }
    for (int i = 0; i < 7; i++) {
        Cloud *k = &cl[i];
        if (!k->w) { k->x = eg_rand() * FW; k->y = eg_rand() * FH; k->w = 40 + eg_rand() * 50; k->h = k->w * 0.42f; k->vy = 14 + eg_rand() * 18; }
        if (moving) { k->y += k->vy * dt * (c.wind > 30 ? 1.6f : 1); k->x += c.wind * dt * 0.15f; }
        if (k->x > FW + 50) k->x = -50;
        if (k->y > FH + 40) { k->y = -40; k->x = 20 + eg_rand() * (FW - 40); }
        Col cc = alpha(c.cloud, 0.85f);
        eg_circle(FX + k->x, k->y, k->h * 0.62f, cc);
        eg_circle(FX + k->x - k->w * 0.28f, k->y + k->h * 0.12f, k->h * 0.48f, cc);
        eg_circle(FX + k->x + k->w * 0.3f, k->y + k->h * 0.14f, k->h * 0.44f, cc);
    }
    /* weather */
    if (c.flake && moving) {
        flake_acc += dt * 1000;
        while (c.flakeFreq > 0 && flake_acc > c.flakeFreq) {
            flake_acc -= c.flakeFreq;
            for (int i = 0; i < 80; i++) if (!fk[i].alive) { fk[i] = (Flake){eg_rand() * (FW + 80) - 40, -10, c.flakeVx * S, c.flakeVy * S, 2 + eg_rand() * 3, eg_rand() * 6, eg_rand() * 4 - 2, 1}; break; }
        }
    }
    for (int i = 0; i < 80; i++) {
        Flake *f = &fk[i];
        if (!f->alive) continue;
        if (moving) { f->x += (f->vx + sinf(t_now * 2 + i) * 10) * dt; f->y += f->vy * dt; f->rot += f->spin * dt; }
        if (f->y > FH + 10) { f->alive = 0; continue; }
        if (f->x < 0 || f->x > FW) continue;
        if (c.flake == FL_RAIN) eg_line(FX + f->x, f->y, FX + f->x + f->vx * 0.04f, f->y + 10, 1.4f, alpha(c.flakeTint, 0.7f));
        else if (c.flake == FL_SNOW) eg_circle(FX + f->x, f->y, f->size * 0.7f, alpha(c.flakeTint, 0.9f));
        else if (c.flake == FL_POLLEN) eg_circle(FX + f->x, f->y, 1.6f, alpha(c.flakeTint, 0.8f));
        else { float r = f->size; eg_line(FX + f->x - cosf(f->rot) * r, f->y - sinf(f->rot) * r, FX + f->x + cosf(f->rot) * r, f->y + sinf(f->rot) * r, r * 0.9f, alpha(c.flakeTint, 0.85f)); }
    }
    if (c.fog > 0) eg_rect(FX, 0, FW, FH, alpha(c.fogTint, c.fog));
    if (c.lightning && moving) {
        lightning_at -= dt;
        if (lightning_at <= 0) { lightning_at = 6 + eg_rand() * 8; flash(RGB(210, 220, 235), 0.09f); }
    }
}

static void draw_heart(float x, float y, float s, Col c) {
    eg_circle(x - s * 0.28f, y - s * 0.12f, s * 0.3f, c);
    eg_circle(x + s * 0.28f, y - s * 0.12f, s * 0.3f, c);
    SDL_Color sc = {c.r, c.g, c.b, c.a};
    SDL_Vertex v[3] = {{{x - s * 0.56f, y - s * 0.02f}, sc, {0, 0}}, {{x + s * 0.56f, y - s * 0.02f}, sc, {0, 0}}, {{x, y + s * 0.55f}, sc, {0, 0}}};
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(eg.ren, NULL, v, 3, NULL, 0);
}

static SDL_Texture *field_tx;
static void draw_field(float dt, int moving) {
    float sx = 0, sy = 0, oy = 0;
    if (shake_t > 0) { sx = sinf(t_now * 90) * 4; sy = cosf(t_now * 77) * 4; shake_t -= dt; }
    int saved = FX;
    if (!field_tx) {
        field_tx = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, FW / 2, FH / 2);
        if (field_tx) SDL_SetTextureScaleMode(field_tx, SDL_ScaleModeNearest);
    }
    SDL_Rect clip = {saved, 0, FW, FH};
    /* remembered here: SDL_GetRenderTarget can answer with its own copy of field_tx */
    int to_tx = field_tx && SDL_SetRenderTarget(eg.ren, field_tx) == 0;
    if (to_tx) {
        SDL_RenderSetScale(eg.ren, 0.5f, 0.5f);
        /* SDL 2 on top of SDL 3 (new Linux computers) leaves it at half of this */
        SDL_Rect all = {0, 0, FW, FH};
        SDL_RenderSetViewport(eg.ren, &all);
        FX = 0;
    }
    else SDL_RenderSetClipRect(eg.ren, &clip);
    draw_sky(dt, moving);
    int fr = (int)(t_now * 8) % 4;
    for (int i = 0; i < 8; i++) if (ht[i].alive) draw_heart(FX + ht[i].x, ht[i].y + oy, 22, RGB(255, 92, 140));
    for (int i = 0; i < 220; i++) if (pl[i].alive) sprite(tx_pellet, fr, pl[i].x, pl[i].y + oy, nat(tx_pellet), nat(tx_pellet), 0, RGB(255, 255, 255), 1, 0);
    for (int i = 0; i < NE; i++) {
        Enemy *e = &en[i];
        if (!e->alive) continue;
        Col tint = e->flash > 0 ? RGB(255, 255, 255) : hexc(e->tint);
        float n = nat(tx_body[e->body]);
        sprite(tx_body[e->body], fr, e->x, e->y + oy, n, n, 0, tint, 1, 0);
        if (e->flash > 0) sprite(tx_body[e->body], fr, e->x, e->y + oy, n, n, 0, RGB(255, 255, 255), 0.7f, 1);
    }
    for (int i = 0; i < 240; i++) {
        Shot *s = &sh[i];
        if (!s->alive) continue;
        if (s->missile) sprite(tx_missile, fr, s->x, s->y + oy, nat(tx_missile), nat(tx_missile), s->rot, RGB(255, 255, 255), 1, 0);
        else {
            Col tint = stats[UP_FIRE] >= 6 ? hexc(0xffc14d) : stats[UP_FIRE] >= 3 ? hexc(0xffe08a) : RGB(255, 255, 255);
            sprite(tx_shot, (int)(t_now * 14) % 4, s->x, s->y + oy, nat(tx_shot), nat(tx_shot), 0, tint, 1, 0);
        }
    }
    if (run_active || phase != PH_OVER) {
        float blink = invuln > 0 && sinf(t_now * 45) < 0 ? 0.45f : 1;
        eg_circle(FX + px, py + 20, 12, RGBA(0, 0, 0, 40));          /* a soft shadow */
        int pf = (int)(t_now * 14) % 4;
        float pn = nat(tx_player);
        sprite(tx_player, pf, px, py + oy, pn, pn, 0, RGB(255, 255, 255), blink, 0);
        if (invuln > 0)                       /* a shimmering pixel ring */
            for (int k = 0; k < 36; k++) {
                float a = k * 2 * PI / 36 + t_now * 2;
                if ((k + (int)(t_now * 10)) % 3 == 0) continue;
                eg_rect((FX + (int)(px + cosf(a) * 30)) & ~1, (int)(py + sinf(a) * 30) & ~1, 2, 2, RGBA(170, 230, 255, (int)(200 * blink)));
            }
        if (wing_on) sprite(tx_player, pf, wx, wy + oy, pn, pn, 0, hexc(0xff8ec8), wing_inv > 0 && sinf(t_now * 45) < 0 ? 0.45f : 1, 0);
    }
    for (int i = 0; i < 32; i++) {
        Boom *b = &bm[i];
        if (!b->alive) continue;
        if (moving || phase == PH_OVER) b->t += dt;
        int f = (int)(b->t * 14);
        if (f > 3) { b->alive = 0; continue; }
        float bn = nat(tx_boom) * (b->size < 40 * S ? 0.5f : 1);
        sprite(tx_boom, f, b->x, b->y + oy, bn, bn, 0, RGB(255, 255, 255), 1, 0);
    }
    if (flash_t > 0) { eg_rect(FX, 0, FW, FH, alpha(flash_c, flash_t * 4)); flash_t -= dt; }
    FX = saved;
    if (to_tx) {
        SDL_SetRenderTarget(eg.ren, NULL);
        SDL_RenderSetClipRect(eg.ren, &clip);
        SDL_Rect dst = {FX + (int)sx, (int)sy, FW, FH};
        SDL_RenderCopy(eg.ren, field_tx, NULL, &dst);
    }
    SDL_RenderSetClipRect(eg.ren, NULL);
}

static void draw_panels(void) {
    Col panel = RGB(255, 244, 214), ink = RGB(92, 58, 30), soft = RGB(170, 120, 70), honey = RGB(255, 176, 32);
    eg_rect(0, 0, FX, eg.h, panel);
    eg_rect(FX + FW, 0, eg.w - FX - FW, eg.h, panel);
    /* honeycomb dots */
    for (int y = 10; y < eg.h; y += 26) for (int x = 10 + (y / 26 % 2) * 13; x < eg.w; x += 26)
        if (x < FX - 6 || x > FX + FW + 6) eg_circle((float)x, (float)y, 3, RGBA(255, 200, 90, 90));
    int lw = FX, rx = FX + FW, rw = eg.w - rx;
    char b[64];
    eg_text(eg.f_small, "SCORE", lw / 2, 16, soft, 1);
    snprintf(b, sizeof b, "%d", score);
    eg_text(eg.f_med, b, lw / 2, 36, ink, 1);
    eg_text(eg.f_small, "BEST", lw / 2, 76, soft, 1);
    snprintf(b, sizeof b, "%d", sv.best[sv.diff] > score ? sv.best[sv.diff] : score);
    eg_text(eg.f_med, b, lw / 2, 96, ink, 1);
    eg_text(eg.f_small, "LEVEL", lw / 2, 140, soft, 1);
    snprintf(b, sizeof b, "%d", level);
    eg_text(eg.f_big, b, lw / 2, 158, honey, 1);
    eg_text(eg.f_tiny, cur_clim().season ? clim.season : "", lw / 2, 214, ink, 1);
    eg_text(eg.f_tiny, clim.terrain ? clim.terrain : "", lw / 2, 230, ink, 1);
    eg_text(eg.f_tiny, clim.weather ? clim.weather : "", lw / 2, 246, ink, 1);
    eg_text(eg.f_tiny, motif, lw / 2, 272, soft, 1);
    char c1[48], c2[48];
    snprintf(c1, sizeof c1, "%s  fire", eg_label(EB_A));
    snprintf(c2, sizeof c2, "%s  rockets", eg_label(EB_B));
    eg_text(eg.f_tiny, c1, lw / 2, eg.h - 92, soft, 1);
    eg_text(eg.f_tiny, c2, lw / 2, eg.h - 76, stats[UP_MISSILES] ? soft : RGBA(170, 120, 70, 110), 1);
    eg_text(eg.f_tiny, "L  slow", lw / 2, eg.h - 60, soft, 1);
    /* hearts and gear on the right */
    eg_text(eg.f_small, "HULL", rx + rw / 2, 16, soft, 1);
    for (int i = 0; i < maxhp; i++) {
        int col = i % 4, row = i / 4;
        draw_heart((float)(rx + rw / 2 - 36 + col * 24), (float)(48 + row * 24), 18, i < hp ? RGB(255, 92, 140) : RGBA(200, 150, 140, 90));
    }
    if (spare) { snprintf(b, sizeof b, "+%d spare", spare); eg_text(eg.f_tiny, b, rx + rw / 2, 48 + ((maxhp + 3) / 4) * 24, soft, 1); }
    static const char *GEAR[4] = {"Fire", "Rockets", "Shields", "Speed"};
    for (int k = 0; k < 4; k++) {
        int y = 150 + k * 36;
        eg_text(eg.f_tiny, GEAR[k], rx + 14, y, ink, 0);
        for (int i = 0; i < CAPS[k]; i++) eg_round(rx + 14 + i * ((rw - 30) / CAPS[k]), y + 16, (rw - 34) / CAPS[k], 7, 3, i < stats[k] ? honey : RGBA(200, 160, 100, 90));
    }
    if (twins) eg_text(eg.f_tiny, "Twin Bee flying", rx + rw / 2, 300, RGB(230, 90, 150), 1);
    if (boss_name[0] && phase == PH_PLAY) {
        eg_rect(FX + 10, 8, FW - 20, 24, RGBA(60, 30, 40, 150));
        eg_rect(FX + 12, 26, (int)((FW - 24) * (float)boss_hp / (boss_max ? boss_max : 1)), 4, RGB(255, 90, 106));
        eg_text(eg.f_tiny, boss_name, FX + FW / 2, 10, RGB(255, 236, 220), 1);
    }
}

static void card(int x, int y, int w, int h, int sel, const char *title, const char *sub, const char *lv, int dim) {
    eg_round(x + 3, y + 4, w, h, 16, RGBA(120, 70, 20, 60));
    eg_round(x, y, w, h, 16, sel ? RGB(255, 210, 90) : dim ? RGB(236, 226, 208) : RGB(255, 247, 228));
    if (sel) eg_frame_round(x, y, w, h, 16, 3, RGB(230, 140, 20));
    eg_text(eg.f_med, title, x + 16, y + 8, dim ? RGB(160, 140, 120) : RGB(92, 58, 30), 0);
    if (lv) eg_text(eg.f_small, lv, x + w - 14, y + 12, RGB(170, 110, 40), 2);
    eg_text(eg.f_tiny, sub, x + 16, y + 38, RGB(130, 90, 50), 0);
}

static SDL_Texture *load(const char *f) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s.png", getenv("HA_ASSETS") ? getenv("HA_ASSETS") : HA_ASSETS, f);
    SDL_Texture *t = IMG_LoadTexture(eg.ren, p);
    if (!t) fprintf(stderr, "honeyace: %s: %s\n", p, IMG_GetError());
    else if (strcmp(f, "mascot")) SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);   /* pixel art stays crisp */
    return t;
}

int main(void) {
    if (!eg_init("honeyace", "Honey Ace")) return 1;
    FW = eg.w * 5 / 9 < 400 ? eg.w * 5 / 9 : 400;
    FH = eg.h;
    FX = (eg.w - FW) / 2;
    for (int i = 0; i < B_N; i++) tx_body[i] = load(BODY_FILE[i]);
    tx_player = load("player"); tx_shot = load("shot"); tx_missile = load("missile"); tx_pellet = load("pellet");
    tx_boom = load("boom"); tx_mascot = load("mascot");
    Save ld;
    if (eg_load(&ld, sizeof ld) && ld.version == 1) sv = ld;
    clim = climate_for(1, 12345);
    clim_from = clim;
    px = FW / 2.0f; py = FH - 80;
    while (eg_frame()) {
        float dt = eg.dt;
        t_now += dt;
        if (clim_blend < 1) clim_blend = fminf(1, clim_blend + dt / 6.5f);
        if (phase == PH_PLAY || phase == PH_UPGRADE || phase == PH_TITLE) music_tick();
        switch (phase) {
        case PH_TITLE:
            if (eg_pressed(EB_LEFT) || eg_pressed(EB_UP)) { sv.diff = (sv.diff + 2) % 3; sfx("ui"); eg_save(&sv, sizeof sv); }
            if (eg_pressed(EB_RIGHT) || eg_pressed(EB_DOWN)) { sv.diff = (sv.diff + 1) % 3; sfx("ui"); eg_save(&sv, sizeof sv); }
            if (eg_pressed(EB_Y)) { sv.mute_music = !sv.mute_music; eg_save(&sv, sizeof sv); }
            if (eg_ok() || eg_pressed(EB_START)) start_run();
            break;
        case PH_PLAY:
            if (eg_pressed(EB_START)) { phase = PH_PAUSE; menu = 0; break; }
            step(dt);
            break;
        case PH_PAUSE:
            if (eg_pressed(EB_UP) || eg_pressed(EB_DOWN)) menu = !menu;
            if (eg_pressed(EB_START) || eg_back() || (eg_ok() && menu == 0)) phase = PH_PLAY;
            else if (eg_ok() && menu == 1) { phase = PH_TITLE; memset(en, 0, sizeof en); memset(pl, 0, sizeof pl); memset(sh, 0, sizeof sh); boss_name[0] = 0; }
            break;
        case PH_UPGRADE: {
            if (eg_pressed(EB_UP)) menu = (menu + UP_N - 1) % UP_N;
            if (eg_pressed(EB_DOWN)) menu = (menu + 1) % UP_N;
            if (eg_ok()) { if (at_cap(menu)) eg_tone(140, 0.08f, EW_SQUARE, 0.15f, 0); else apply_upgrade(menu); }
            break;
        }
        case PH_OVER:
            if (t_now - clear_at > 1 && (eg_ok() || eg_pressed(EB_START))) start_run();
            if (t_now - clear_at > 1 && eg_back()) phase = PH_TITLE;
            break;
        }

        eg_clear(RGB(255, 244, 214));
        draw_field(dt, phase == PH_PLAY || phase == PH_TITLE || phase == PH_OVER);
        draw_panels();
        if (phase == PH_TITLE) {
            eg_rect(FX, 0, FW, FH, RGBA(255, 250, 235, 120));
            if (tx_mascot) { SDL_Rect r = {FX + FW / 2 - 80, 34 + (int)(sinf(t_now * 2) * 6), 160, 160}; SDL_RenderCopy(eg.ren, tx_mascot, NULL, &r); }
            eg_text(eg.f_big, "Honey Ace", FX + FW / 2 + 2, 200, RGBA(120, 60, 0, 120), 1);
            eg_text(eg.f_big, "Honey Ace", FX + FW / 2, 198, RGB(255, 160, 20), 1);
            eg_text(eg.f_small, "Meet Bumble.", FX + FW / 2, 248, RGB(130, 80, 30), 1);
            static const char *DN[3] = {"Easy", "Normal", "Hard"}, *DB[3] = {"Kids' cabinet. Extra hull. Half score.", "The neighborhood arcade.", "Busy skies. Double score."};
            char b[64];
            snprintf(b, sizeof b, "<  %s  >", DN[sv.diff]);
            eg_round(FX + FW / 2 - 110, 290, 220, 44, 14, RGB(255, 210, 90));
            eg_text(eg.f_med, b, FX + FW / 2, 298, RGB(92, 58, 30), 1);
            eg_text(eg.f_tiny, DB[sv.diff], FX + FW / 2, 344, RGB(110, 70, 30), 1);
            if (sv.best[sv.diff]) { snprintf(b, sizeof b, "Best on %s: %d", DN[sv.diff], sv.best[sv.diff]); eg_text(eg.f_small, b, FX + FW / 2, 372, RGB(150, 100, 40), 1); }
            eg_footer(sv.mute_music ? "LEFT/RIGHT  difficulty     A  fly!     Y  music on" : "LEFT/RIGHT  difficulty     A  fly!     Y  music off");
        } else if (phase == PH_PAUSE) {
            eg_rect(FX, 0, FW, FH, RGBA(255, 250, 235, 170));
            eg_text(eg.f_big, "Paused", FX + FW / 2, 140, RGB(255, 160, 20), 1);
            const char *it[2] = {"Keep flying", "Back to title"};
            for (int i = 0; i < 2; i++) {
                eg_round(FX + FW / 2 - 110, 210 + i * 54, 220, 44, 14, i == menu ? RGB(255, 210, 90) : RGB(255, 247, 228));
                eg_text(eg.f_med, it[i], FX + FW / 2, 218 + i * 54, RGB(92, 58, 30), 1);
            }
            eg_footer("A  select     START  resume     SELECT+START  quit");
        } else if (phase == PH_UPGRADE) {
            eg_rect(0, 0, eg.w, eg.h, RGBA(255, 244, 214, 220));
            char b[64];
            snprintf(b, sizeof b, "Level %d cleared!", level);
            eg_text(eg.f_big, b, eg.w / 2, 12, RGB(255, 150, 20), 1);
            eg_text(eg.f_small, "Pick one upgrade for Bumble", eg.w / 2, 62, RGB(130, 80, 30), 1);
            int cw = eg.w - 80 < 520 ? eg.w - 80 : 520, x = (eg.w - cw) / 2;
            for (int i = 0; i < UP_N; i++) {
                char lv[24] = "";
                if (i < 4) snprintf(lv, sizeof lv, "%d / %d", stats[i], CAPS[i]);
                card(x, 92 + i * 64, cw, 56, i == menu, UP_TITLE[i], at_cap(i) ? "All the way up." : next_blurb(i), i < 4 ? lv : NULL, at_cap(i));
            }
            eg_footer("UP/DOWN  choose     A  take it");
        } else if (phase == PH_OVER) {
            eg_rect(FX, 0, FW, FH, RGBA(60, 30, 20, 120));
            eg_text(eg.f_big, "Game over", FX + FW / 2, 150, RGB(255, 236, 200), 1);
            char b[64];
            snprintf(b, sizeof b, "%d points - level %d", score, level);
            eg_text(eg.f_med, b, FX + FW / 2, 206, RGB(255, 236, 200), 1);
            if (score >= sv.best[sv.diff] && score) eg_text(eg.f_small, "A new best!", FX + FW / 2, 244, RGB(255, 210, 90), 1);
            eg_footer("A  fly again     B  title");
        } else if (phase == PH_PLAY && t_now - run_t < 7) {
            char h[160];
            snprintf(h, sizeof h, "D-PAD  fly     %s  fire     %s  rockets     L  slow     START  pause", eg_label(EB_A), eg_label(EB_B));
            eg_rect(0, eg.h - 34, eg.w, 34, RGBA(40, 24, 10, 220));
            eg_text(eg.f_small, h, eg.w / 2, eg.h - 27, RGB(255, 236, 200), 1);
        }
        eg_present();
    }
    eg_save(&sv, sizeof sv);
    eg_quit();
    return 0;
}
