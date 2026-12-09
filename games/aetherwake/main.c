/* Aetherwake for Ember OS - a top-down space shooter: waves of eleven kinds
 * of enemy, a forge between waves where you grow the ship's skill tree,
 * pickups, and high scores. Based on Wilson Samiano's Aetherwake.
 *
 * Controls: move with the d-pad (or left stick); hold a face button to fire
 * that way - X up, B down, Y left, A right, two at once for a diagonal - or
 * aim with the right stick; Auto aim (Pause > Aim) fires at the nearest
 * enemy instead. R dash (once learned), L skills, START pause. */
#define EG_IMPL
#include "eg.h"

#ifndef AW_ASSETS
#define AW_ASSETS "/usr/share/ember/games/aetherwake"
#endif
#define PI 3.14159265f
#define SC 0.8f                     /* the handheld's field is smaller than a browser's */

/* ---------- colours ---------- */
static const Col C_BG = RGB(8, 9, 13), C_ICE = RGB(142, 184, 200), C_WHITE = RGB(232, 234, 239),
                 C_ROSE = RGB(197, 107, 107), C_JADE = RGB(125, 186, 154), C_EMBER = RGB(212, 138, 106),
                 C_GREYB = RGB(139, 144, 160);
static Col alpha(Col c, float a) { c.a = (Uint8)(a < 0 ? 0 : a > 1 ? 255 : a * 255); return c; }

/* ---------- data ---------- */
enum { K_SCOUT, K_FIGHTER, K_BOMBER, K_CRUISER, K_LANCE, K_MINER, K_MINE, K_SHARD, K_MITE, K_FLAK, K_MORTAR, K_N };
typedef struct { float hp, spd, r; int value; float fire; int frame; Col color; } KindSpec;
static KindSpec KIND[K_N];
static void kinds_init(void) {
    KindSpec k[K_N] = {
        {2, 155, 14, 100, 0, 0, RGB(197, 107, 107)}, {5, 100, 18, 250, 1.55f, 1, RGB(197, 107, 107)},
        {11, 72, 22, 420, 2.1f, 2, RGB(197, 107, 107)}, {48, 46, 36, 1600, 1.05f, 3, RGB(197, 107, 107)},
        {7, 78, 16, 340, 0, -1, RGB(232, 234, 239)}, {9, 62, 18, 380, 2.35f, -1, RGB(125, 186, 154)},
        {3, 0, 11, 40, 0, -1, RGB(197, 107, 107)}, {4, 120, 13, 180, 0, -1, RGB(142, 184, 200)},
        {1, 190, 8, 40, 0, -1, RGB(142, 184, 200)}, {6, 128, 16, 280, 1.35f, -1, RGB(197, 107, 107)},
        {10, 58, 20, 400, 2.4f, -1, RGB(197, 107, 107)}};
    for (int i = 0; i < K_N; i++) { k[i].spd *= SC; k[i].r *= SC; }
    memcpy(KIND, k, sizeof k);
}
enum { P_MULTI, P_SHIELD, P_SPEED, P_REPAIR };

typedef struct { int alive, kind; float x, y, vx, vy, hp, maxHp, r; int value; float fireCd, flash, knock, aim, charge, spin; } Enemy;
typedef struct { int alive, friendly; float x, y, vx, vy, r, dmg, ttl; int pierce, homing; float rot; } Bullet;
typedef struct { int alive, kind; float x, y, ttl, bob; } Pickup;
typedef struct { int alive; float x, y, vx, vy, life, max, size, drag; Col c; int add; } Part;
typedef struct { int alive; float x, y, vy, life; char text[24]; Col c; } Floater;
typedef struct { int alive; float x, y, rot, life, max; } Muzzle;
typedef struct { float x, y, z, s; } Star;
typedef struct {
    float x, y, vx, vy, aim, want, omega;
    float hp, maxHp; int lives;
    float invuln, deadT, shield, maxShield, fireCd, dashCd, multiT, speedT, magnet;
    int extraShots; float fireMul, dmgMul; int pierce, homing; float speedMul, regen, regenAcc, radius;
} Player;

#define ENEMY_CAP 96
#define BULLET_CAP 280
#define PART_CAP 420
static Enemy en[ENEMY_CAP];
static Bullet bl[BULLET_CAP];
static Pickup pk[24];
static Part pt[PART_CAP];
static Floater fl[40];
static Muzzle mz[16];
static Star stars[220];
static int nstars;
static Player P;

/* skills */
enum { S_CORE, S_HULL1, S_HULL2, S_REGEN, S_CANNON1, S_CANNON2, S_SPREAD, S_PIERCE, S_HOMING, S_DRIVE1, S_DRIVE2,
       S_DASH, S_OVER, S_SHIELD1, S_SHIELD2, S_MAGNET, S_N };
typedef struct { const char *name, *shrt, *desc; int cost; float x, y; int req; } Skill;
static const Skill SK[S_N] = {
    {"Wake Core", "CORE", "The ship's living heart. Already online.", 0, .5f, .48f, -1},
    {"Plated Hull", "HULL", "+2 maximum hull.", 1, .5f, .3f, S_CORE},
    {"Bulkheads", "BULK", "+2 maximum hull.", 2, .5f, .14f, S_HULL1},
    {"Nanite Weave", "NANO", "Slow hull regeneration in combat.", 2, .62f, .14f, S_HULL2},
    {"Rapid Coil", "COIL", "Fire 25% faster.", 1, .66f, .48f, S_CORE},
    {"Hot Cores", "HOT", "Shots deal 40% more damage.", 2, .8f, .48f, S_CANNON1},
    {"Tri-Vane", "TRI", "Permanent extra side shots.", 3, .9f, .32f, S_CANNON2},
    {"Phase Tips", "PHASE", "Shots pierce one extra target.", 2, .8f, .66f, S_CANNON2},
    {"Seek Lattice", "SEEK", "Shots gently curve toward foes.", 3, .9f, .66f, S_PIERCE},
    {"Afterburn", "BURN", "+18% engine speed.", 1, .34f, .48f, S_CORE},
    {"Slipstream", "SLIP", "+18% engine speed.", 2, .2f, .48f, S_DRIVE1},
    {"Blink Drive", "BLINK", "R to dash forward.", 2, .2f, .66f, S_DRIVE2},
    {"Overcharge", "OVER", "Fire rate and damage both climb.", 3, .1f, .32f, S_DRIVE2},
    {"Aegis Ring", "AEGIS", "Start each life with a shield.", 1, .5f, .66f, S_CORE},
    {"Double Aegis", "DBL", "Larger shield capacity.", 2, .38f, .84f, S_SHIELD1},
    {"Salvage Well", "WELL", "Pull pickups from farther away.", 2, .62f, .84f, S_SHIELD1},
};
static int owned[S_N];
static int can_dash;

/* waves */
typedef struct { const char *title, *threat, *blurb; int spawns[6][2]; } Wave;
static const Wave SCRIPT[10] = {
    {"Probe Wake", "Ram probes", "Unarmed scouts. Strafe, don't sit still.", {{K_SCOUT, 7}, {-1}}},
    {"Coil Line", "Fighter tracers", "Single aimed bolts. Cut across their aim.", {{K_SCOUT, 5}, {K_FIGHTER, 4}, {-1}}},
    {"Tri-Vane", "Bomber spread", "Triple cones. The middle shot is a lie.", {{K_SCOUT, 4}, {K_FIGHTER, 2}, {K_BOMBER, 3}, {-1}}},
    {"Shard Bloom", "Splitters", "Shards hatch mites on death. Kill them cold.", {{K_SHARD, 6}, {K_SCOUT, 3}, {-1}}},
    {"Old Ironside", "Cruiser battery", "A heavy hull and escorts. Break the screen first.", {{K_CRUISER, 1}, {K_FIGHTER, 4}, {K_SCOUT, 4}, {-1}}},
    {"Rail Net", "Lance rails", "Snipers telegraph a beam, then fire a rail. Sidestep the line.", {{K_LANCE, 4}, {K_FIGHTER, 3}, {-1}}},
    {"Minefield", "Mine layers", "Miners seed fused charges. Clear the floor or eat the bloom.", {{K_MINER, 4}, {K_SCOUT, 5}, {-1}}},
    {"Flak Wolves", "Shotgun cones", "They only bite up close. Keep the range or eat pellets.", {{K_FLAK, 5}, {K_FIGHTER, 2}, {-1}}},
    {"Mortar Choir", "Fat shells", "Slow, heavy rounds. Never stop moving.", {{K_MORTAR, 4}, {K_SCOUT, 5}, {K_BOMBER, 2}, {-1}}},
    {"Siege Wake", "Mixed battery", "Cruiser, rails, and mines. Spend forge like you mean it.", {{K_CRUISER, 1}, {K_LANCE, 3}, {K_MINER, 2}, {K_FIGHTER, 3}, {-1}}},
};
static const Wave CYCLE[4] = {
    {"Shard Storm", "Splitters+", "More blooms, faster mites.", {{K_SHARD, 8}, {K_FLAK, 3}, {-1}}},
    {"Crossfire", "Rails and cones", "Lances at range, flak if you hide close.", {{K_LANCE, 5}, {K_FLAK, 4}, {K_SCOUT, 4}, {-1}}},
    {"Seeded Void", "Mines and mortars", "Floor and sky both kill.", {{K_MINER, 5}, {K_MORTAR, 4}, {K_FIGHTER, 3}, {-1}}},
    {"Twin Siege", "Double cruiser", "Two heavies. Strip escorts, then the hulls.", {{K_CRUISER, 2}, {K_LANCE, 2}, {K_BOMBER, 3}, {-1}}},
};
static void wave_spec(int wave, Wave *out, char *title, size_t tn) {
    if (wave <= 10) { *out = SCRIPT[wave - 1]; snprintf(title, tn, "%s", out->title); return; }
    int extra = wave - 10, bump = 1 + (wave - 1) / 10;
    *out = CYCLE[(extra - 1) % 4];
    if (bump > 1) snprintf(title, tn, "%s Mk.%d", out->title, bump); else snprintf(title, tn, "%s", out->title);
    for (int i = 0; i < 6 && out->spawns[i][0] >= 0; i++) out->spawns[i][1] += extra / 4;
}

/* ---------- save ---------- */
typedef struct { char name[4]; int score, wave; } Score;
typedef struct { int version, mute, shake, aim_auto; Score top[10]; } Save;
static Save sv = {.version = 1, .shake = 1};

/* ---------- state ---------- */
enum { PH_TITLE, PH_PLAY, PH_PAUSE, PH_SKILLS, PH_FORGE, PH_OVER, PH_SCORES, PH_HELP, PH_NAME };
static int phase = PH_TITLE, menu, from_pause, skill_sel;
static int forge, score, wave, combo, in_wave, clearing, clear_bonus = 1;
static float comboT, clearT, clearDur = 3.2f, banner_t, trauma, hitstop, t_now, time_scale = 1;
static char banner[80];
static char name_ent[4] = "AAA";
static int name_pos, new_rank = -1;
static float OX, OY;               /* screen shake offset */
static SDL_Texture *tx_player, *tx_enemies, *tx_power, *tx_muzzle, *tx_boltp, *tx_bolte, *tx_title;

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float randf(float a, float b) { return a + eg_rand() * (b - a); }
static float wrap(float a) { return atan2f(sinf(a), cosf(a)); }

/* ---------- sound (the original's recipes on the shared synth) ---------- */
static void sfx(const char *n) {
    if (!strcmp(n, "hit")) eg_rumble(0.22f, 0.30f, 35);
    else if (!strcmp(n, "explode")) eg_rumble(0.65f, 0.45f, 140);
    else if (!strcmp(n, "hurt")) eg_rumble(0.90f, 0.70f, 220);
    else if (!strcmp(n, "dash")) eg_rumble(0.35f, 0.50f, 70);
    else if (!strcmp(n, "over")) eg_rumble(1.00f, 0.80f, 340);
    if (sv.mute) return;
    float r = 1 + (eg_rand() * 0.16f - 0.08f);
    if (!strcmp(n, "shoot")) eg_tone(680 * r, 0.06f, EW_SQUARE, 0.10f, -680 * r * 0.45f / 0.06f);
    else if (!strcmp(n, "hit")) { eg_tone(220 * r, 0.05f, EW_SAW, 0.14f, -2000); eg_tone(800, 0.04f, EW_NOISE, 0.12f, 0); }
    else if (!strcmp(n, "explode")) { eg_tone(180, 0.22f, EW_NOISE, 0.32f, 0); eg_tone(140 * r, 0.18f, EW_SAW, 0.18f, -500); }
    else if (!strcmp(n, "pickup")) { eg_tone(520, 0.08f, EW_SINE, 0.2f, 2600); eg_tone(780, 0.1f, EW_SINE, 0.16f, 1500); }
    else if (!strcmp(n, "hurt")) { eg_tone(90, 0.16f, EW_SQUARE, 0.22f, -280); eg_tone(200, 0.12f, EW_NOISE, 0.22f, 0); }
    else if (!strcmp(n, "wave")) eg_tone(240, 0.22f, EW_TRI, 0.18f, 1200);
    else if (!strcmp(n, "ui")) eg_tone(440, 0.05f, EW_SINE, 0.12f, 0);
    else if (!strcmp(n, "dash")) { eg_tone(1200, 0.1f, EW_NOISE, 0.16f, 0); eg_tone(180, 0.12f, EW_SINE, 0.14f, 2000); }
    else if (!strcmp(n, "over")) { eg_tone(200, 0.3f, EW_TRI, 0.2f, -300); eg_tone(140, 0.4f, EW_SINE, 0.16f, -150); }
}

/* ---------- world helpers ---------- */
static void seed_stars(void) {
    nstars = eg.w * eg.h / 2800;
    if (nstars > 220) nstars = 220;
    static const float Z[4] = {0.18f, 0.45f, 0.85f, 1.15f};
    for (int i = 0; i < nstars; i++) stars[i] = (Star){eg_rand() * eg.w, eg_rand() * eg.h, Z[eg_randi(4)], randf(0.6f, 2.2f)};
}

static void apply_skills(int fill) {
    float maxHp = 5 + (owned[S_HULL1] ? 2 : 0) + (owned[S_HULL2] ? 2 : 0);
    float gain = maxHp - P.maxHp;
    P.maxHp = maxHp;
    if (gain > 0) P.hp = fminf(P.maxHp, P.hp + gain);
    P.fireMul = (owned[S_CANNON1] ? 1.25f : 1) * (owned[S_OVER] ? 1.2f : 1);
    P.dmgMul = (owned[S_CANNON2] ? 1.4f : 1) * (owned[S_OVER] ? 1.2f : 1);
    P.extraShots = owned[S_SPREAD] ? 2 : 0;
    P.pierce = owned[S_PIERCE];
    P.homing = owned[S_HOMING];
    P.speedMul = (owned[S_DRIVE1] ? 1.18f : 1) * (owned[S_DRIVE2] ? 1.18f : 1);
    float ms = owned[S_SHIELD2] ? 6 : owned[S_SHIELD1] ? 3 : 0, sg = ms - P.maxShield;
    P.maxShield = ms;
    if (sg > 0) P.shield = fminf(P.maxShield, P.shield + sg);
    if (fill && P.maxShield) P.shield = P.maxShield;
    P.magnet = (owned[S_MAGNET] ? 160 : 72) * SC;
    P.regen = owned[S_REGEN] ? 0.35f : 0;
    can_dash = owned[S_DASH];
}

static void reset_player(int full) {
    P.x = eg.w / 2.0f; P.y = eg.h / 2.0f; P.vx = P.vy = 0;
    P.aim = P.want = -PI / 2; P.omega = 0;
    P.invuln = full ? 0 : 2.2f; P.deadT = 0; P.fireCd = P.dashCd = P.multiT = P.speedT = P.regenAcc = 0;
    P.radius = 16 * SC;
    if (full) {
        P.lives = 3; P.hp = P.maxHp = 5; P.shield = P.maxShield = 0; P.magnet = 72 * SC;
        P.extraShots = 0; P.fireMul = P.dmgMul = P.speedMul = 1; P.pierce = P.homing = 0; P.regen = 0; can_dash = 0;
    } else { apply_skills(1); P.hp = P.maxHp; }
}

static void clear_combat(void) {
    memset(en, 0, sizeof en); memset(bl, 0, sizeof bl); memset(pk, 0, sizeof pk);
    memset(pt, 0, sizeof pt); memset(fl, 0, sizeof fl); memset(mz, 0, sizeof mz);
    in_wave = 0; clearing = 0; clearT = 0; time_scale = 1;
}

static void burst(float x, float y, int n, Col c, float spd, int add) {
    for (int i = 0, k = 0; i < n; i++) {
        while (k < PART_CAP && pt[k].alive) k++;
        if (k >= PART_CAP) return;
        Part *p = &pt[k];
        float a = eg_rand() * 2 * PI, s = randf(spd * 0.3f, spd) * SC;
        *p = (Part){1, x, y, cosf(a) * s, sinf(a) * s, 0, 0, randf(1.4f, 3.6f), randf(2.2f, 4.5f), c, add};
        p->life = p->max = randf(0.25f, 0.7f);
    }
}
static void floater(float x, float y, const char *t, Col c) {
    for (int i = 0; i < 40; i++) if (!fl[i].alive) { fl[i] = (Floater){1, x, y, -36, 0.85f, "", c}; snprintf(fl[i].text, 24, "%s", t); return; }
}
static void muzzle(float x, float y, float rot) {
    for (int i = 0; i < 16; i++) if (!mz[i].alive) { mz[i] = (Muzzle){1, x, y, rot, 0.07f, 0.07f}; return; }
}
static void fire(float x, float y, float ang, float spd, int friendly, float dmg, float r, float ttl, int pierce, int homing) {
    for (int i = 0; i < BULLET_CAP; i++)
        if (!bl[i].alive) {
            bl[i] = (Bullet){1, friendly, x, y, cosf(ang) * spd * SC, sinf(ang) * spd * SC, r * SC, dmg, ttl, pierce, homing, ang};
            return;
        }
}

static int place_enemy(int kind, float x, float y) {
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *e = &en[i];
        if (e->alive) continue;
        KindSpec *s = &KIND[kind];
        float hs = kind == K_CRUISER ? 2.2f : (kind == K_MITE || kind == K_MINE) ? 0 : 0.35f;
        *e = (Enemy){1, kind, x, y, 0, 0, 0, 0, s->r, s->value, 0, 0, 0, 0, 0, 0};
        e->hp = e->maxHp = s->hp + floorf(wave * hs);
        e->fireCd = kind == K_MINE ? 0 : randf(0.3f, s->fire ? s->fire : 1.2f);
        e->aim = atan2f(P.y - y, P.x - x);
        e->charge = kind == K_MINE ? randf(0.4f, 1.2f) : 0;
        e->spin = eg_rand() * 2 * PI;
        return 1;
    }
    return 0;
}
static int spawn_enemy(int kind) {
    int edge = eg_randi(4);
    float x, y;
    if (edge == 0) { x = randf(0, eg.w); y = -20; }
    else if (edge == 1) { x = randf(0, eg.w); y = eg.h + 20; }
    else if (edge == 2) { x = -20; y = randf(0, eg.h); }
    else { x = eg.w + 20; y = randf(0, eg.h); }
    float dx = P.x - x, dy = P.y - y;
    if (hypotf(dx, dy) < 140 * SC) { x = P.x + (dx >= 0 ? -220 : 220) * SC; y = randf(40, eg.h - 40); }
    return place_enemy(kind, x, y);
}
static void spawn_pickup(float x, float y, int kind) {
    for (int i = 0; i < 24; i++) if (!pk[i].alive) { pk[i] = (Pickup){1, kind < 0 ? eg_randi(4) : kind, x, y, 12, eg_rand() * 2 * PI}; return; }
}

static void next_wave(void) {
    wave++;
    in_wave = 1;
    Wave w;
    char title[48];
    wave_spec(wave, &w, title, sizeof title);
    snprintf(banner, sizeof banner, "Wave %d  -  %s", wave, title);
    banner_t = 2.4f;
    sfx("wave");
    int n = 0;
    for (int i = 0; i < 6 && w.spawns[i][0] >= 0; i++) for (int k = 0; k < w.spawns[i][1]; k++) n += spawn_enemy(w.spawns[i][0]);
    if (!n) { spawn_enemy(K_SCOUT); spawn_enemy(K_SCOUT); }
}

static int skill_available(int i) { return !owned[i] && (SK[i].req < 0 || owned[SK[i].req]); }
static int buy_skill(int i) {
    if (!skill_available(i) || forge < SK[i].cost) return 0;
    forge -= SK[i].cost;
    owned[i] = 1;
    apply_skills(0);
    sfx("ui");
    floater(P.x, P.y - 24, SK[i].name, C_ICE);
    return 1;
}

static void open_forge(void) {
    clearing = 0; clearT = 0; time_scale = 1; hitstop = 0;
    for (int i = 0; i < S_N; i++) if (skill_available(i)) { skill_sel = i; break; }
    phase = PH_FORGE;
}
static void finish_wave(void) {
    if (!in_wave) return;
    in_wave = 0;
    clear_bonus = wave % 5 == 0 ? 2 : 1;
    forge += clear_bonus;
    score += wave * 500;
    floater(P.x, P.y - 30, clear_bonus > 1 ? "FORGE +2" : "FORGE +1", C_ICE);
    sfx("wave");
    clearing = 1; clearT = 0; time_scale = 0.14f;
    hitstop = fmaxf(hitstop, 0.22f);
    trauma = fminf(1, trauma + 0.42f);
    banner_t = 0;
    for (int i = 0; i < BULLET_CAP; i++) if (!bl[i].friendly) bl[i].ttl = fminf(bl[i].ttl, 0.55f);
}

static void start_run(void) {
    memset(owned, 0, sizeof owned);
    owned[S_CORE] = 1;
    forge = score = wave = combo = 0; comboT = trauma = 0;
    clear_combat();
    P.maxHp = 0;
    reset_player(1);
    phase = PH_PLAY;
    sfx("wave");
    next_wave();
}

static int qualifies(int s) { return s > 0 && (s > sv.top[9].score); }
static void game_over(void) {
    sfx("over");
    if (qualifies(score)) { phase = PH_NAME; name_pos = 0; }
    else phase = PH_OVER;
    menu = 0;
}
static void submit_name(void) {
    int i = 9;
    while (i > 0 && sv.top[i - 1].score < score) { sv.top[i] = sv.top[i - 1]; i--; }
    sv.top[i] = (Score){"", score, wave};
    memcpy(sv.top[i].name, name_ent, 4);
    new_rank = i;
    eg_save(&sv, sizeof sv);
    phase = PH_SCORES;
}

/* ---------- combat ---------- */
static Enemy *nearest(float x, float y) {
    Enemy *b = NULL;
    float bd = 1e18f;
    for (int i = 0; i < ENEMY_CAP; i++) {
        if (!en[i].alive) continue;
        float d = (en[i].x - x) * (en[i].x - x) + (en[i].y - y) * (en[i].y - y);
        if (d < bd) { bd = d; b = &en[i]; }
    }
    return b;
}
static void hurt_player(float n);
static void kill_enemy(Enemy *e) {
    if (!e->alive) return;
    int kind = e->kind;
    float x = e->x, y = e->y;
    e->alive = 0;
    combo = combo < 8 ? combo + 1 : 8;
    comboT = 1.25f;
    int pts = kind == K_MINE ? e->value : e->value * combo;
    score += pts;
    char b[24];
    snprintf(b, sizeof b, "+%d", pts);
    floater(x, y, b, C_WHITE);
    burst(x, y, kind == K_CRUISER ? 36 : kind == K_MINE ? 24 : 16, kind == K_CRUISER || kind == K_MINE ? C_ROSE : C_EMBER, 260, 1);
    trauma = fminf(1, trauma + (kind == K_CRUISER ? 0.55f : kind == K_MINE ? 0.32f : 0.18f));
    hitstop = kind == K_CRUISER ? 0.07f : 0.028f;
    sfx("explode");
    float drop = kind == K_CRUISER ? 1 : (kind == K_BOMBER || kind == K_MORTAR) ? 0.28f : (kind == K_MINE || kind == K_MITE) ? 0.04f : 0.12f;
    if (eg_rand() < drop) spawn_pickup(x, y, -1);
    if (kind == K_CRUISER) { spawn_pickup(x + 16, y, P_SHIELD); forge++; }
    if (kind == K_SHARD) {
        float a = eg_rand() * 2 * PI;
        place_enemy(K_MITE, x + cosf(a) * 16, y + sinf(a) * 16);
        place_enemy(K_MITE, x - cosf(a) * 16, y - sinf(a) * 16);
    }
    if (kind == K_MINE && P.deadT <= 0 && hypotf(P.x - x, P.y - y) < 86 * SC) hurt_player(2);
}
static void hurt_enemy(Enemy *e, float dmg, float ang) {
    e->hp -= dmg; e->flash = 0.06f; e->knock = 0.05f;
    e->x += cosf(ang) * 6; e->y += sinf(ang) * 6;
    burst(e->x, e->y, 4, C_WHITE, 140, 1);
    sfx("hit");
    if (e->hp <= 0) kill_enemy(e);
}
static void hurt_player(float n) {
    if (P.invuln > 0 || P.deadT > 0) return;
    if (P.shield > 0) {
        P.shield = fmaxf(0, P.shield - n); P.invuln = 0.35f;
        burst(P.x, P.y, 10, C_JADE, 180, 1);
        sfx("hit");
        trauma = fminf(1, trauma + 0.25f);
        return;
    }
    P.hp -= n; P.invuln = 0.7f;
    trauma = fminf(1, trauma + 0.45f);
    hitstop = 0.055f;
    sfx("hurt");
    burst(P.x, P.y, 14, C_ROSE, 200, 1);
    if (P.hp <= 0) {
        P.lives--; P.deadT = 1.15f; P.hp = 0;
        burst(P.x, P.y, 28, C_ICE, 280, 1);
        sfx("explode");
    }
}
static void take_pickup(int kind) {
    sfx("pickup");
    if (kind == P_MULTI) { P.multiT = 8; floater(P.x, P.y, "TRI-FIRE", C_ICE); }
    else if (kind == P_SPEED) { P.speedT = 8; floater(P.x, P.y, "SLIPSTREAM", C_WHITE); }
    else if (kind == P_SHIELD) { float cap = fmaxf(P.maxShield, 3); P.maxShield = cap; P.shield = cap; floater(P.x, P.y, "AEGIS", C_JADE); }
    else { P.hp = fminf(P.maxHp, P.hp + 2); floater(P.x, P.y, "REPAIR", C_JADE); }
}

static void shoot_player(void) {
    P.fireCd = 0.155f / P.fireMul;
    int extra = P.extraShots + (P.multiT > 0 ? 2 : 0);
    float sp1[1] = {0}, sp3[3] = {-0.16f, 0, 0.16f}, sp5[5] = {-0.28f, -0.12f, 0, 0.12f, 0.28f}, spx[3] = {-0.22f, 0, 0.22f};
    float *spread = extra == 0 ? sp1 : extra == 2 ? sp3 : extra == 4 ? sp5 : spx;
    int n = extra == 0 ? 1 : extra == 4 ? 5 : 3;
    float nose = 20 * SC, ox = P.x + cosf(P.aim) * nose, oy = P.y + sinf(P.aim) * nose, torque = 0;
    for (int i = 0; i < n; i++) { fire(ox, oy, P.aim + spread[i], 620, 1, P.dmgMul, 4.2f, 0.85f, P.pierce, P.homing); torque += spread[i] * 9; }
    P.omega += torque;
    P.vx -= cosf(P.aim) * 10; P.vy -= sinf(P.aim) * 10;
    muzzle(ox, oy, P.aim);
    sfx("shoot");
    trauma = fminf(1, trauma + 0.045f);
}

static void step_enemy(Enemy *e, float dt) {
    KindSpec *s = &KIND[e->kind];
    if (e->flash > 0) e->flash -= dt;
    if (e->knock > 0) e->knock -= dt;
    e->spin += dt;
    if (e->fireCd > 0) e->fireCd -= dt;
    float dx = P.x - e->x, dy = P.y - e->y, dist = hypotf(dx, dy);
    if (dist < 1) dist = 1;
    float ux = dx / dist, uy = dy / dist;
    if (e->kind == K_MINE) {
        e->vx *= expf(-3 * dt); e->vy *= expf(-3 * dt);
        e->x += e->vx * dt; e->y += e->vy * dt;
        e->charge += dt;
        if (e->charge >= 4.2f || dist < 40 * SC) kill_enemy(e);
        return;
    }
    float tx = ux, ty = uy, spd = s->spd, D = SC;
    if (e->kind == K_LANCE) {
        if (e->charge > 0) {
            spd *= 0.18f;
            e->charge += dt;
            if (e->charge >= 1.08f) {
                fire(e->x + cosf(e->aim) * e->r, e->y + sinf(e->aim) * e->r, e->aim, 820, 0, 2, 4.6f, 0.95f, 0, 0);
                muzzle(e->x, e->y, e->aim);
                sfx("shoot");
                e->charge = 0; e->fireCd = 1.65f;
            }
        } else {
            if (dist < 240 * D) { tx = -ux; ty = -uy; spd *= 1.15f; }
            else if (dist > 420 * D) { tx = ux; ty = uy; }
            else { tx = -uy; ty = ux; spd *= 0.85f; }
            if (e->fireCd <= 0 && dist > 200 * D && dist < 460 * D) { e->charge = 0.001f; e->aim = atan2f(dy, dx); }
        }
    } else if (e->kind == K_MINER) {
        spd *= 0.9f;
        if (dist < 90 * D) { tx = -ux; ty = -uy; }
        if (e->fireCd <= 0 && e->charge < 3 && dist > 70 * D)
            if (place_enemy(K_MINE, e->x - ux * 18, e->y - uy * 18)) { e->charge += 1; e->fireCd = s->fire; }
    } else if (e->kind == K_FLAK) {
        if (dist > 220 * D) spd *= 1.12f; else { spd *= 0.55f; tx = -uy; ty = ux; }
        if (e->fireCd <= 0 && dist < 240 * D) {
            e->fireCd = s->fire; e->aim = atan2f(dy, dx);
            static const float o[5] = {-0.42f, -0.22f, 0, 0.22f, 0.42f};
            for (int i = 0; i < 5; i++) fire(e->x, e->y, e->aim + o[i], 390, 0, 1, 3.1f, 0.42f, 0, 0);
        }
    } else if (e->kind == K_MORTAR) {
        if (dist < 160 * D) { tx = -ux; ty = -uy; }
        if (e->fireCd <= 0) { e->fireCd = s->fire; e->aim = atan2f(dy, dx); fire(e->x, e->y, e->aim, 175, 0, 2, 7.2f, 2.5f, 0, 0); muzzle(e->x, e->y, e->aim); }
    } else if (e->kind == K_FIGHTER || e->kind == K_BOMBER || e->kind == K_CRUISER) {
        if (e->kind == K_CRUISER && dist < 140 * D) { tx = -ux; ty = -uy; }
        if (e->fireCd <= 0 && s->fire > 0) {
            e->fireCd = s->fire * (0.85f + eg_rand() * 0.3f);
            e->aim = atan2f(dy, dx);
            if (e->kind == K_FIGHTER) fire(e->x, e->y, e->aim, 340, 0, 1, 3.6f, 1.15f, 0, 0);
            else if (e->kind == K_BOMBER) { for (int i = -1; i <= 1; i++) fire(e->x, e->y, e->aim + i * 0.22f, 290, 0, 1, 3.8f, 1.2f, 0, 0); }
            else { static const float o[4] = {-0.18f, -0.06f, 0.06f, 0.18f}; for (int i = 0; i < 4; i++) fire(e->x, e->y, e->aim + o[i], 300, 0, 1, 4, 1.3f, 0, 0); }
        }
    } else if (e->kind == K_MITE) spd *= 1.08f;
    if (e->kind != K_LANCE || e->charge <= 0) e->aim = atan2f(dy, dx);
    float k = fminf(1, 4.8f * dt) * (e->knock > 0 ? 0.35f : 1);
    e->vx += (tx * spd - e->vx) * k;
    e->vy += (ty * spd - e->vy) * k;
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *o = &en[i];
        if (!o->alive || o == e || o->kind == K_MINE) continue;
        float ox = e->x - o->x, oy = e->y - o->y, d2 = ox * ox + oy * oy, mn = e->r + o->r + 10 * SC;
        if (d2 < mn * mn && d2 > 0.25f) { float d = sqrtf(d2), push = (mn - d) / mn * 70; e->vx += ox / d * push; e->vy += oy / d * push; }
    }
    e->x += e->vx * dt; e->y += e->vy * dt;
}

static void step_world(float dt) {
    for (int i = 0; i < ENEMY_CAP; i++) if (en[i].alive) step_enemy(&en[i], dt);
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &bl[i];
        if (!b->alive) continue;
        if (b->homing && b->friendly) {
            Enemy *t = nearest(b->x, b->y);
            if (t) {
                float cur = atan2f(b->vy, b->vx), diff = wrap(atan2f(t->y - b->y, t->x - b->x) - cur);
                float turn = clampf(diff, -2.6f * dt, 2.6f * dt), spd = hypotf(b->vx, b->vy);
                b->rot = cur + turn; b->vx = cosf(b->rot) * spd; b->vy = sinf(b->rot) * spd;
            }
        } else b->rot = atan2f(b->vy, b->vx);
        b->x += b->vx * dt; b->y += b->vy * dt; b->ttl -= dt;
        if (b->ttl <= 0 || b->x < -40 || b->y < -40 || b->x > eg.w + 40 || b->y > eg.h + 40) b->alive = 0;
    }
    for (int i = 0; i < 24; i++) {
        Pickup *u = &pk[i];
        if (!u->alive) continue;
        u->ttl -= dt; u->bob += dt * 4;
        float dx = P.x - u->x, dy = P.y - u->y, d = hypotf(dx, dy);
        if (d < P.magnet && d > 1) { u->x += dx / d * 220 * dt; u->y += dy / d * 220 * dt; }
        if (u->ttl <= 0) u->alive = 0;
    }
    for (int i = 0; i < PART_CAP; i++) {
        Part *q = &pt[i];
        if (!q->alive) continue;
        q->x += q->vx * dt; q->y += q->vy * dt;
        float dr = expf(-q->drag * dt);
        q->vx *= dr; q->vy *= dr;
        q->life -= dt;
        if (q->life <= 0) q->alive = 0;
    }
    for (int i = 0; i < 40; i++) if (fl[i].alive) { fl[i].y += fl[i].vy * dt; fl[i].life -= dt; if (fl[i].life <= 0) fl[i].alive = 0; }
    for (int i = 0; i < 16; i++) if (mz[i].alive) { mz[i].life -= dt; if (mz[i].life <= 0) mz[i].alive = 0; }
}

static void collisions(void) {
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &bl[i];
        if (!b->alive) continue;
        if (b->friendly) {
            for (int k = 0; k < ENEMY_CAP; k++) {
                Enemy *e = &en[k];
                if (!e->alive) continue;
                float dx = b->x - e->x, dy = b->y - e->y;
                if (dx * dx + dy * dy < (b->r + e->r) * (b->r + e->r)) {
                    hurt_enemy(e, b->dmg, atan2f(b->vy, b->vx));
                    if (--b->pierce < 0) { b->alive = 0; break; }
                }
            }
        } else if (P.deadT <= 0 && P.invuln <= 0) {
            float dx = b->x - P.x, dy = b->y - P.y;
            if (dx * dx + dy * dy < (b->r + P.radius) * (b->r + P.radius)) { b->alive = 0; hurt_player(b->dmg); }
        }
    }
    if (P.deadT > 0) return;
    for (int k = 0; k < ENEMY_CAP; k++) {
        Enemy *e = &en[k];
        if (!e->alive) continue;
        float dx = e->x - P.x, dy = e->y - P.y;
        if (dx * dx + dy * dy < (e->r + P.radius) * (e->r + P.radius)) {
            if (e->kind == K_MINE) { kill_enemy(e); continue; }
            if (P.invuln <= 0) hurt_player(1);
            float n = hypotf(dx, dy); if (n < 1) n = 1;
            e->x += dx / n * 8; e->y += dy / n * 8;
        }
    }
    for (int i = 0; i < 24; i++) {
        Pickup *u = &pk[i];
        if (!u->alive) continue;
        float dx = u->x - P.x, dy = u->y - P.y, rr = 18 * SC + P.radius;
        if (dx * dx + dy * dy < rr * rr) { u->alive = 0; take_pickup(u->kind); }
    }
}

static void drift_stars(float dt, float vx, float vy) {
    for (int i = 0; i < nstars; i++) {
        Star *s = &stars[i];
        s->x -= vx * s->z * 0.22f * dt + s->z * 14 * dt;
        s->y -= vy * s->z * 0.22f * dt;
        if (s->x < 0) s->x += eg.w;
        if (s->x > eg.w) s->x -= eg.w;
        if (s->y < 0) s->y += eg.h;
        if (s->y > eg.h) s->y -= eg.h;
    }
}

/* the player's input this frame: move vector, aim (or none), fire, dash */
static void read_controls(float *mx, float *my, int *firing, float *aim) {
    *mx = eg.ax; *my = eg.ay;
    float l = hypotf(*mx, *my);
    if (l > 1) { *mx /= l; *my /= l; }
    *firing = 0;
    /* face buttons fire in their direction: X up, B down, Y left, A right */
    float fx = (eg_held(EB_A) ? 1 : 0) - (eg_held(EB_Y) ? 1 : 0), fy = (eg_held(EB_B) ? 1 : 0) - (eg_held(EB_X) ? 1 : 0);
    if (fx || fy) { *aim = atan2f(fy, fx); *firing = 1; return; }
    if (eg.rx || eg.ry) { *aim = atan2f(eg.ry, eg.rx); *firing = 1; return; }
    if (sv.aim_auto) {
        Enemy *t = nearest(P.x, P.y);
        if (t) { *aim = atan2f(t->y - P.y, t->x - P.x); *firing = 1; }
    }
}

static void step_play(float dt) {
    if (clearing) {
        clearT += dt;
        float u = clampf(clearT / clearDur, 0, 1), hold = 0.3f, rest = clampf((u - hold) / (1 - hold), 0, 1);
        time_scale = u < hold ? 0.12f : 0.12f + (1 - powf(1 - rest, 3)) * 0.7f;
        if (clearT >= clearDur) { open_forge(); return; }
        dt *= time_scale;
        P.invuln = fmaxf(P.invuln, 0.2f);
        for (int i = 0; i < BULLET_CAP; i++) if (!bl[i].friendly) bl[i].ttl = fminf(bl[i].ttl, 0.4f);
    }
    t_now += dt;
    if (P.deadT > 0) {
        P.deadT -= dt;
        drift_stars(dt, 0, 0);
        step_world(dt);
        if (P.deadT <= 0) { if (P.lives < 0) game_over(); else reset_player(0); }
        return;
    }
    float mx, my, aim = P.want;
    int firing;
    read_controls(&mx, &my, &firing, &aim);
    float maxSpd = 340 * SC * P.speedMul * (P.speedT > 0 ? 1.45f : 1), snap = 1 - expf(-22 * dt);
    P.vx += (mx * maxSpd - P.vx) * snap;
    P.vy += (my * maxSpd - P.vy) * snap;
    if (eg_pressed(EB_R) && can_dash && P.dashCd <= 0) {
        float dx = mx ? mx : cosf(P.aim), dy = my ? my : sinf(P.aim), n = hypotf(dx, dy); if (n < 0.01f) n = 1;
        P.vx += dx / n * 540 * SC; P.vy += dy / n * 540 * SC;
        P.dashCd = 1.45f; P.invuln = fmaxf(P.invuln, 0.2f);
        burst(P.x, P.y, 14, C_ICE, 220, 1);
        sfx("dash");
    }
    float pad = 28 * SC;
    P.x = clampf(P.x + P.vx * dt, pad, eg.w - pad);
    P.y = clampf(P.y + P.vy * dt, pad + 22, eg.h - pad);
    if (P.x == pad || P.x == eg.w - pad) P.vx *= 0.2f;
    if (P.y == pad + 22 || P.y == eg.h - pad) P.vy *= 0.2f;
    if (firing) P.want = aim;
    else if (mx || my) P.want = atan2f(my, mx);         /* nose follows movement when not firing */
    /* yaw spring (the original's feel) */
    float err = wrap(P.want - P.aim), agile = P.speedMul * (P.speedT > 0 ? 1.12f : 1);
    float k = 220 * agile * 2.2f, damp = 2 * 0.7f * sqrtf(k), maxW = 16.8f * agile * 1.4f;
    P.omega = clampf(P.omega + (k * err - damp * P.omega) * dt, -maxW, maxW);
    if (fabsf(err) < 0.006f && fabsf(P.omega) < 0.18f) { P.omega = 0; P.aim = P.want; }
    else P.aim = wrap(P.aim + P.omega * dt);
    if (P.fireCd > 0) P.fireCd -= dt;
    if (P.dashCd > 0) P.dashCd -= dt;
    if (P.invuln > 0) P.invuln -= dt;
    if (P.multiT > 0) P.multiT -= dt;
    if (P.speedT > 0) P.speedT -= dt;
    if (P.regen > 0 && P.hp < P.maxHp) { P.regenAcc += P.regen * dt; if (P.regenAcc >= 1) { P.hp = fminf(P.maxHp, P.hp + 1); P.regenAcc -= 1; } }
    /* fire toward the aim once the nose is close to it */
    if (firing && P.fireCd <= 0 && fabsf(wrap(P.want - P.aim)) < 0.5f) shoot_player();
    drift_stars(dt, P.vx, P.vy);
    step_world(dt);
    collisions();
    if (!clearing && in_wave) {
        int live = 0;
        for (int i = 0; i < ENEMY_CAP; i++) live += en[i].alive;
        if (!live) finish_wave();
    }
    if (comboT > 0) { comboT -= dt; if (comboT <= 0) combo = 0; }
    if (banner_t > 0) banner_t -= dt;
    if (trauma > 0) trauma = fmaxf(0, trauma - 1.7f * dt);
    if (eg_rand() < dt * 18) burst(P.x - cosf(P.aim) * 12, P.y - sinf(P.aim) * 12, 1, alpha(C_ICE, 0.7f), 20, 1);
}

/* ---------- drawing ---------- */
static void sprite(SDL_Texture *t, int cols, int frame, float x, float y, float w, float h, float rot, float a, int add) {
    if (!t) return;
    int tw, th;
    SDL_QueryTexture(t, NULL, NULL, &tw, &th);
    int fw = tw / cols, fh = th / cols;
    SDL_Rect src = {(frame % cols) * fw, (frame / cols % cols) * fh, fw, fh};
    SDL_FRect dst = {x - w / 2 + OX, y - h / 2 + OY, w, h};
    SDL_SetTextureBlendMode(t, add ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaMod(t, (Uint8)(clampf(a, 0, 1) * 255));
    SDL_RenderCopyExF(eg.ren, t, &src, &dst, rot * 180 / PI, NULL, SDL_FLIP_NONE);
}
static void poly(float x, float y, float rot, const float *pts, int n, Col fill, Col line) {
    SDL_Vertex v[16];
    int idx[48], ni = 0;
    float c = cosf(rot), s = sinf(rot);
    SDL_Color sc = {fill.r, fill.g, fill.b, fill.a};
    v[0] = (SDL_Vertex){{x + OX, y + OY}, sc, {0, 0}};
    for (int i = 0; i < n; i++) {
        float px = pts[i * 2], py = pts[i * 2 + 1];
        v[i + 1] = (SDL_Vertex){{x + OX + px * c - py * s, y + OY + px * s + py * c}, sc, {0, 0}};
        idx[ni++] = 0; idx[ni++] = i + 1; idx[ni++] = (i + 1) % n + 1;
    }
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(eg.ren, NULL, v, n + 1, idx, ni);
    for (int i = 0; i < n; i++) eg_line(v[i + 1].position.x, v[i + 1].position.y, v[(i + 1) % n + 1].position.x, v[(i + 1) % n + 1].position.y, 1.2f, line);
}
static void draw_enemy_shape(Enemy *e) {
    float r = KIND[e->kind].r, rot = e->aim + PI / 2;
    Col fill = KIND[e->kind].color, line = e->flash > 0 ? C_WHITE : alpha(C_WHITE, 0.38f);
    float p[16];
    int n = 0;
#define PT(a, b) (p[n * 2] = (a), p[n * 2 + 1] = (b), n++)
    switch (e->kind) {
    case K_LANCE: PT(0, -r * 1.45f); PT(r * .38f, r * .7f); PT(0, r * .22f); PT(-r * .38f, r * .7f); break;
    case K_MINER: for (int i = 0; i < 6; i++) { float a = i / 6.0f * 2 * PI - PI / 2; PT(cosf(a) * r, sinf(a) * r); } break;
    case K_MINE: {
        float pulse = 1 + sinf(e->spin * 8 + e->charge * 4) * 0.12f, rr = r * pulse;
        eg_circle(e->x + OX, e->y + OY, rr * 0.62f, fill);
        for (int i = 0; i < 8; i++) { float a = i / 8.0f * 2 * PI + e->spin; eg_line(e->x + OX, e->y + OY, e->x + OX + cosf(a) * rr, e->y + OY + sinf(a) * rr, 1.2f, line); }
        return;
    }
    case K_SHARD: PT(0, -r * 1.2f); PT(r * .7f, 0); PT(0, r * .9f); PT(-r * .7f, 0); break;
    case K_MITE: PT(0, -r * 1.1f); PT(r * .7f, r * .7f); PT(0, r * .2f); PT(-r * .7f, r * .7f); break;
    case K_FLAK: PT(0, -r); PT(r * 1.05f, r * .55f); PT(r * .3f, r * .15f); PT(0, r * .75f); PT(-r * .3f, r * .15f); PT(-r * 1.05f, r * .55f); break;
    case K_MORTAR: for (int i = 0; i < 5; i++) { float a = i / 5.0f * 2 * PI - PI / 2; PT(cosf(a) * r * 1.05f, sinf(a) * r * 1.05f); } break;
    default: PT(0, -r); PT(r * .72f, r * .7f); PT(0, r * .28f); PT(-r * .72f, r * .7f);
    }
#undef PT
    poly(e->x, e->y, rot, p, n, fill, line);
}

static void draw_world(int show_player) {
    OX = OY = 0;
    if (sv.shake && trauma > 0) { float m = trauma * trauma * 11; OX = sinf(t_now * 73.1f) * m; OY = cosf(t_now * 61.7f) * m; }
    eg_clear(C_BG);
    for (int i = 0; i < nstars; i++) {
        Star *s = &stars[i];
        eg_rect((int)(s->x + OX), (int)(s->y + OY), (int)(s->s + 0.5f), (int)(s->s + 0.5f), alpha(s->z > 0.8f ? C_WHITE : C_ICE, 0.25f + s->z * 0.55f));
    }
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_ADD);
    for (int i = 0; i < PART_CAP; i++) {
        Part *q = &pt[i];
        if (!q->alive) continue;
        Col c = alpha(q->c, fmaxf(0, q->life / q->max) * (q->c.a / 255.0f));
        SDL_SetRenderDrawBlendMode(eg.ren, q->add ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(eg.ren, c.r, c.g, c.b, c.a);
        SDL_FRect r = {q->x + OX, q->y + OY, q->size, q->size};
        SDL_RenderFillRectF(eg.ren, &r);
    }
    for (int i = 0; i < 24; i++) {
        Pickup *u = &pk[i];
        if (!u->alive) continue;
        float a = u->ttl < 2 ? (sinf(t_now * 20) > 0 ? 1 : 0.4f) : 1;
        sprite(tx_power, 2, u->kind, u->x, u->y + sinf(u->bob) * 3, 28 * SC * 1.1f, 28 * SC * 1.1f, 0, a, 0);
    }
    int fr = (int)(t_now * 12) % 4;
    for (int i = 0; i < BULLET_CAP; i++) {
        Bullet *b = &bl[i];
        if (!b->alive) continue;
        if (!b->friendly && b->r >= 6 * SC) { eg_circle(b->x + OX, b->y + OY, b->r, C_ROSE); eg_ring(b->x + OX, b->y + OY, b->r, 1.6f, alpha(C_WHITE, 0.55f)); }
        else if (b->friendly) sprite(tx_boltp, 2, fr, b->x, b->y, 18 * SC, 28 * SC, b->rot + PI / 2, 1, 1);
        else sprite(tx_bolte, 2, fr, b->x, b->y, 16 * SC, 22 * SC, b->rot + PI / 2, 1, 0);
    }
    for (int i = 0; i < ENEMY_CAP; i++) {
        Enemy *e = &en[i];
        if (!e->alive) continue;
        KindSpec *s = &KIND[e->kind];
        if (e->kind == K_LANCE && e->charge > 0.05f) {      /* the rail's telegraph: a dashed line */
            Col c = alpha(C_WHITE, 0.16f + e->charge * 0.72f);
            float w = 1.2f + e->charge * 2.4f;
            for (float d = 0; d < 640; d += 12)
                eg_line(e->x + OX + cosf(e->aim) * d, e->y + OY + sinf(e->aim) * d, e->x + OX + cosf(e->aim) * (d + 5), e->y + OY + sinf(e->aim) * (d + 5), w, c);
        }
        float size = s->r * 2.6f;
        if (s->frame >= 0 && tx_enemies) {
            sprite(tx_enemies, 2, s->frame, e->x, e->y, size, size, e->aim + PI / 2, 1, 0);
            if (e->flash > 0) sprite(tx_enemies, 2, s->frame, e->x, e->y, size, size, e->aim + PI / 2, 0.8f, 1);
        } else draw_enemy_shape(e);
        if (e->kind == K_CRUISER || e->kind == K_MINE || e->hp < e->maxHp) {
            float bw = s->r * 2, frac = e->kind == K_MINE ? clampf(1 - e->charge / 4.2f, 0, 1) : clampf(e->hp / e->maxHp, 0, 1);
            eg_rect((int)(e->x - bw / 2 + OX), (int)(e->y - s->r - 8 + OY), (int)bw, 3, alpha(C_BG, 0.6f));
            eg_rect((int)(e->x - bw / 2 + OX), (int)(e->y - s->r - 8 + OY), (int)(bw * frac), 3, e->kind == K_MINE ? C_ICE : C_ROSE);
        }
    }
    if (show_player && P.deadT <= 0) {
        if (P.maxShield > 0 && P.shield > 0) eg_ring(P.x + OX, P.y + OY, P.radius + 10, 2, alpha(C_JADE, 0.35f + 0.25f * sinf(t_now * 6)));
        float blink = P.invuln > 0 && sinf(t_now * 28) < 0 ? 0.35f : 1;
        float bank = clampf(P.omega * 0.038f, -0.38f, 0.38f);
        sprite(tx_player, 1, 0, P.x, P.y, 46 * SC, 46 * SC, P.aim + PI / 2 + bank, blink, 0);
        /* where the nose points */
        eg_line(P.x + OX + cosf(P.aim) * 18 * SC, P.y + OY + sinf(P.aim) * 18 * SC, P.x + OX + cosf(P.aim) * 34 * SC, P.y + OY + sinf(P.aim) * 34 * SC, 1.85f, alpha(C_ICE, 0.78f));
    }
    for (int i = 0; i < 16; i++) {
        Muzzle *m = &mz[i];
        if (!m->alive) continue;
        int f = (int)((1 - m->life / m->max) * 4);
        if (f > 3) f = 3;
        sprite(tx_muzzle, 2, f, m->x, m->y, 28 * SC, 36 * SC, m->rot + PI / 2, m->life / m->max, 1);
    }
    for (int i = 0; i < 40; i++) {
        Floater *f = &fl[i];
        if (!f->alive) continue;
        eg_text(eg.f_small, f->text, (int)(f->x + OX), (int)(f->y + OY) - 10, alpha(f->c, clampf(f->life / 0.4f, 0, 1)), 1);
    }
}

static void draw_hud(void) {
    char b[64];
    eg_rect(0, 0, eg.w, 30, alpha(C_BG, 0.55f));
    snprintf(b, sizeof b, "%d", score);
    eg_text(eg.f_med, b, 12, 2, C_WHITE, 0);
    if (combo > 1) { snprintf(b, sizeof b, "x%d", combo); eg_text(eg.f_small, b, 16 + eg_text_w(eg.f_med, "000000"), 7, C_GOLD, 0); }
    snprintf(b, sizeof b, "WAVE %d", wave);
    eg_text(eg.f_small, b, eg.w / 2, 7, C_ICE, 1);
    /* hull pips, shield pips, lives, forge */
    int x = eg.w - 12;
    snprintf(b, sizeof b, "FORGE %d", forge);
    x -= eg_text(eg.f_small, b, x, 7, forge ? C_GOLD : C_GREYB, 2) + 14;
    for (int i = 0; i < P.lives && i < 5; i++) { float lp[8] = {0, -6, 5, 5, 0, 2, -5, 5}; poly((float)x - 6 - OX, 15 - OY, 0, lp, 4, C_ICE, C_ICE); x -= 14; }
    x -= 8;
    for (int i = (int)P.maxShield - 1; i >= 0; i--) { eg_round(x - 8, 10, 7, 10, 2, i < P.shield ? C_JADE : alpha(C_JADE, 0.2f)); x -= 10; }
    if (P.maxShield) x -= 6;
    for (int i = (int)P.maxHp - 1; i >= 0; i--) { eg_round(x - 9, 10, 8, 10, 2, i < P.hp ? C_ROSE : alpha(C_ROSE, 0.22f)); x -= 11; }
    if (banner_t > 0) {
        float a = clampf(banner_t / 0.4f, 0, 1);
        eg_text(eg.f_med, banner, eg.w / 2, 70, alpha(C_WHITE, a), 1);
    }
    if (clearing) {
        float u = clampf(clearT / clearDur, 0, 1), ap = clampf((u - 0.06f) / 0.2f, 0, 1), ease = 1 - powf(1 - ap, 3);
        float hold = u < 0.82f ? 1 : 1 - (u - 0.82f) / 0.18f, a = ease * clampf(hold, 0, 1);
        eg_rect(0, 0, eg.w, eg.h, alpha(C_BG, fminf(0.52f, 0.18f + ease * 0.34f)));
        float ring = 1 - powf(1 - clampf(u / 0.55f, 0, 1), 2);
        eg_ring(eg.w / 2.0f, eg.h / 2.0f, 28 + ring * eg.w * 0.58f, 1.8f, alpha(C_ICE, 0.28f * (1 - ring)));
        int y = (int)(eg.h * 0.42f + (1 - ease) * 22);
        snprintf(b, sizeof b, "WAVE %d", wave);
        eg_text(eg.f_small, b, eg.w / 2, y - 34, alpha(C_ICE, a), 1);
        eg_text(eg.f_big, "WAKE CLEARED", eg.w / 2, y - 12, alpha(C_WHITE, a), 1);
        eg_text(eg.f_small, clear_bonus > 1 ? "Forge +2" : "Forge +1", eg.w / 2, y + 36, alpha(C_ICE, a), 1);
    }
}

/* the skill tree: nodes at their fractional places, lines to what they need */
static void draw_tree(int forge_bay) {
    eg_rect(0, 0, eg.w, eg.h, alpha(C_BG, 0.86f));
    int top = forge_bay ? 104 : 56, bottom = eg.h - 118, left = 34, right = eg.w - 34;
    float sx = (float)(right - left), sy = (float)(bottom - top);
    char b[96];
    if (forge_bay) {
        Wave w; char title[48];
        wave_spec(wave + 1, &w, title, sizeof title);
        snprintf(b, sizeof b, "FORGE BAY  -  wave %d cleared", wave);
        eg_text(eg.f_small, b, eg.w / 2, 8, C_ICE, 1);
        snprintf(b, sizeof b, "Next: %s  (%s)", title, w.threat);
        eg_text(eg.f_med, b, eg.w / 2, 30, C_WHITE, 1);
        eg_text(eg.f_small, w.blurb, eg.w / 2, 62, C_GREYB, 1);
    } else eg_text(eg.f_med, "Skills", eg.w / 2, 12, C_WHITE, 1);
    for (int i = 0; i < S_N; i++) {
        if (SK[i].req < 0) continue;
        int r = SK[i].req;
        Col c = owned[i] ? C_ICE : alpha(C_GREYB, 0.4f);
        eg_line(left + SK[r].x * sx, top + SK[r].y * sy, left + SK[i].x * sx, top + SK[i].y * sy, owned[i] ? 3 : 2, c);
    }
    for (int i = 0; i < S_N; i++) {
        float x = left + SK[i].x * sx, y = top + SK[i].y * sy;
        int av = skill_available(i), aff = av && forge >= SK[i].cost;
        Col fill = owned[i] ? C_ICE : aff ? RGB(40, 62, 74) : RGB(26, 28, 36);
        Col ring = i == skill_sel ? C_GOLD : owned[i] ? C_WHITE : av ? C_ICE : C_GREYB;
        eg_circle(x, y, 14, fill);
        eg_ring(x, y, 14, i == skill_sel ? 4 : 2, ring);
        eg_text(eg.f_tiny, SK[i].shrt, (int)x, (int)y + 16, owned[i] || av ? C_WHITE : C_GREYB, 1);
        if (!owned[i]) { snprintf(b, sizeof b, "%d", SK[i].cost); eg_text(eg.f_small, b, (int)x, (int)y - 10, aff ? C_GOLD : C_GREYB, 1); }
    }
    const Skill *s = &SK[skill_sel];
    eg_round(20, eg.h - 88, eg.w - 40, 50, 12, RGB(20, 22, 30));
    snprintf(b, sizeof b, "%s%s", s->name, owned[skill_sel] ? "  (owned)" : "");
    eg_text(eg.f_med, b, 36, eg.h - 84, owned[skill_sel] ? C_ICE : C_WHITE, 0);
    eg_text(eg.f_small, s->desc, 36, eg.h - 58, C_GREYB, 0);
    snprintf(b, sizeof b, "Forge %d", forge);
    eg_text(eg.f_med, b, eg.w - 36, eg.h - 84, forge ? C_GOLD : C_GREYB, 2);
    eg_footer(forge_bay ? "D-PAD  choose     A  learn     START  launch next wave" : "D-PAD  choose     A  learn     B  back");
}

static void nav_tree(int dx, int dy) {
    const Skill *c = &SK[skill_sel];
    float best = 1e9f;
    int bi = -1;
    float nd = hypotf((float)dx, (float)dy), ux = dx / nd, uy = dy / nd;
    for (int i = 0; i < S_N; i++) {
        if (i == skill_sel) continue;
        float vx = SK[i].x - c->x, vy = (SK[i].y - c->y) * 0.75f, mag = hypotf(vx, vy);
        float dot = (vx / mag) * ux + (vy / mag) * uy;
        if (dot < 0.28f) continue;
        float sc = mag / dot;
        if (sc < best) { best = sc; bi = i; }
    }
    if (bi >= 0) { skill_sel = bi; eg_tone(900, 0.02f, EW_SQUARE, 0.06f, 0); }
}

static void menu_box(const char *title, const char **items, int n, int sel, int y0) {
    int w = 320, rh = 42, x = (eg.w - w) / 2;
    if (title) eg_text(eg.f_big, title, eg.w / 2, y0 - 56, C_WHITE, 1);
    for (int i = 0; i < n; i++) {
        int y = y0 + i * rh;
        if (i == sel) eg_round(x, y, w, rh - 6, 10, C_ICE);
        eg_text(eg.f_med, items[i], eg.w / 2, y + 5, i == sel ? C_BG : C_WHITE, 1);
    }
}

static void draw_title(void) {
    if (tx_title) {
        int tw, th;
        SDL_QueryTexture(tx_title, NULL, NULL, &tw, &th);
        float k = fmaxf((float)eg.w / tw, (float)eg.h / th);
        SDL_FRect d = {(eg.w - tw * k) / 2, (eg.h - th * k) / 2 - 20, tw * k, th * k};
        SDL_RenderCopyF(eg.ren, tx_title, NULL, &d);
        eg_rect(0, eg.h - 170, eg.w, 170, alpha(C_BG, 0.55f));
    } else eg_text(eg.f_huge, "Aetherwake", eg.w / 2, 80, C_WHITE, 1);
    const char *items[4] = {"Launch", "How to play", "High scores", sv.aim_auto ? "Aim: Auto" : "Aim: Buttons"};
    int y = eg.h - 128;
    /* a row of choices on top of the art */
    int total = 4, bw = (eg.w - 40) / total;
    for (int i = 0; i < total; i++) {
        int bx = 20 + i * bw;
        if (i == menu) eg_round(bx + 4, y, bw - 8, 40, 10, C_ICE);
        eg_text(eg.f_small, items[i], bx + bw / 2, y + 11, i == menu ? C_BG : C_WHITE, 1);
    }
    if (!tx_title) eg_text(eg.f_small, "Forge the ship. Wake the void.", eg.w / 2, eg.h - 76, C_GREYB, 1);
    eg_footer("LEFT/RIGHT  choose     A  select     SELECT+START  quit");
}

static void draw_help(void) {
    eg_rect(0, 0, eg.w, eg.h, alpha(C_BG, 0.9f));
    eg_text(eg.f_big, "How to play", eg.w / 2, 24, C_WHITE, 1);
    const char *lines[] = {
        "D-pad or left stick  -  fly",
        "Hold X Y B A  -  fire up, left, down, right (two for diagonals)",
        "Right stick  -  aim and fire, on models that have one",
        "Aim: Auto  -  fire at the nearest enemy instead",
        "R  -  dash (learn Blink Drive)      L  -  skills",
        "START  -  pause",
        "",
        "Clear a wave to earn Forge, and spend it in the forge bay",
        "on hull, cannons, engines and shields. Every 5th wave pays double.",
        "Pickups: tri-fire, shield, speed and repair. Cruisers always drop.",
    };
    for (int i = 0; i < 10; i++) eg_text(eg.f_small, lines[i], eg.w / 2, 90 + i * 30, i < 6 ? C_WHITE : C_GREYB, 1);
    eg_footer("B  back");
}

static void draw_scores_screen(void) {
    eg_rect(0, 0, eg.w, eg.h, alpha(C_BG, 0.9f));
    eg_text(eg.f_big, "High scores", eg.w / 2, 20, C_WHITE, 1);
    char b[64];
    for (int i = 0; i < 10; i++) {
        int y = 84 + i * 32;
        Col c = i == new_rank ? C_GOLD : sv.top[i].score ? C_WHITE : C_GREYB;
        snprintf(b, sizeof b, "%2d", i + 1);
        eg_text(eg.f_med, b, eg.w / 2 - 170, y, c, 2);
        eg_text(eg.f_med, sv.top[i].score ? sv.top[i].name : "---", eg.w / 2 - 140, y, c, 0);
        snprintf(b, sizeof b, "%d", sv.top[i].score);
        if (sv.top[i].score) eg_text(eg.f_med, b, eg.w / 2 + 110, y, c, 2);
        if (sv.top[i].score) { snprintf(b, sizeof b, "wave %d", sv.top[i].wave); eg_text(eg.f_small, b, eg.w / 2 + 130, y + 5, C_GREYB, 0); }
    }
    eg_footer("B  back");
}

static void draw_name(void) {
    eg_rect(0, 0, eg.w, eg.h, alpha(C_BG, 0.85f));
    char b[64];
    eg_text(eg.f_big, "New high score!", eg.w / 2, 70, C_GOLD, 1);
    snprintf(b, sizeof b, "%d points, wave %d", score, wave);
    eg_text(eg.f_med, b, eg.w / 2, 128, C_WHITE, 1);
    for (int i = 0; i < 3; i++) {
        int x = eg.w / 2 - 70 + i * 70;
        eg_round(x - 26, 190, 52, 66, 10, i == name_pos ? RGB(40, 62, 74) : RGB(20, 22, 30));
        char c[2] = {name_ent[i], 0};
        eg_text(eg.f_big, c, x, 198, i == name_pos ? C_ICE : C_WHITE, 1);
        if (i == name_pos) { eg_text(eg.f_small, "\xE2\x96\xB2", x, 168, C_ICE, 1); eg_text(eg.f_small, "\xE2\x96\xBC", x, 262, C_ICE, 1); }
    }
    eg_footer("UP/DOWN  letter     LEFT/RIGHT  move     A  save");
}

static void load_tex(SDL_Texture **t, const char *f) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s", getenv("AW_ASSETS") ? getenv("AW_ASSETS") : AW_ASSETS, f);
    *t = IMG_LoadTexture(eg.ren, p);
    if (!*t) fprintf(stderr, "aetherwake: %s: %s\n", p, IMG_GetError());
}

int main(void) {
    if (!eg_init("aetherwake", "Aetherwake")) return 1;
    kinds_init();
    load_tex(&tx_player, "player.png"); load_tex(&tx_enemies, "enemies.png"); load_tex(&tx_power, "powerups.png");
    load_tex(&tx_muzzle, "muzzle.png"); load_tex(&tx_boltp, "bolt-player.png"); load_tex(&tx_bolte, "bolt-enemy.png");
    load_tex(&tx_title, "title.jpg");
    Save ld;
    if (eg_load(&ld, sizeof ld) && ld.version == 1) sv = ld;
    seed_stars();
    reset_player(1);
    float acc = 0;
    while (eg_frame()) {
        float dt = eg.dt;
        switch (phase) {
        case PH_TITLE:
            t_now += dt;
            drift_stars(dt, sinf(t_now * 0.3f) * 40, 18);
            if (eg_pressed(EB_LEFT) || eg_pressed(EB_UP)) { menu = (menu + 3) % 4; sfx("ui"); }
            if (eg_pressed(EB_RIGHT) || eg_pressed(EB_DOWN)) { menu = (menu + 1) % 4; sfx("ui"); }
            if (eg_ok() || eg_pressed(EB_START)) {
                if (menu == 0 || eg_pressed(EB_START)) start_run();
                else if (menu == 1) phase = PH_HELP;
                else if (menu == 2) { new_rank = -1; phase = PH_SCORES; }
                else { sv.aim_auto = !sv.aim_auto; eg_save(&sv, sizeof sv); sfx("ui"); }
            }
            break;
        case PH_PLAY:
            if (eg_pressed(EB_START)) { phase = PH_PAUSE; menu = 0; break; }
            if (eg_pressed(EB_L) && !clearing) { from_pause = 0; phase = PH_SKILLS; break; }
            /* a fixed 60 Hz step, like the original */
            acc += dt;
            while (acc >= 1 / 60.0f) {
                acc -= 1 / 60.0f;
                if (hitstop > 0) { hitstop -= 1 / 60.0f; continue; }
                step_play(1 / 60.0f);
                if (phase != PH_PLAY) break;
            }
            break;
        case PH_PAUSE: {
            if (eg_pressed(EB_UP)) menu = (menu + 5) % 6;
            if (eg_pressed(EB_DOWN)) menu = (menu + 1) % 6;
            if (eg_back() || eg_pressed(EB_START)) phase = PH_PLAY;
            else if (eg_ok()) {
                if (menu == 0) phase = PH_PLAY;
                else if (menu == 1) { from_pause = 1; phase = PH_SKILLS; }
                else if (menu == 2) sv.mute = !sv.mute;
                else if (menu == 3) sv.shake = !sv.shake;
                else if (menu == 4) sv.aim_auto = !sv.aim_auto;
                else { clear_combat(); wave = 0; phase = PH_TITLE; menu = 0; }
                eg_save(&sv, sizeof sv);
            }
            break;
        }
        case PH_SKILLS: case PH_FORGE:
            if (eg_pressed(EB_UP)) nav_tree(0, -1);
            if (eg_pressed(EB_DOWN)) nav_tree(0, 1);
            if (eg_pressed(EB_LEFT)) nav_tree(-1, 0);
            if (eg_pressed(EB_RIGHT)) nav_tree(1, 0);
            if (eg_ok() && !buy_skill(skill_sel)) eg_tone(140, 0.08f, EW_SQUARE, 0.15f, 0);
            if (phase == PH_FORGE && eg_pressed(EB_START)) {
                for (int i = 0; i < BULLET_CAP; i++) bl[i].alive = 0;
                phase = PH_PLAY;
                next_wave();
            } else if (phase == PH_SKILLS && (eg_back() || eg_pressed(EB_L) || eg_pressed(EB_START))) phase = from_pause ? PH_PAUSE : PH_PLAY;
            break;
        case PH_OVER:
            if (eg_pressed(EB_UP)) menu = (menu + 2) % 3;
            if (eg_pressed(EB_DOWN)) menu = (menu + 1) % 3;
            if (eg_ok()) { if (menu == 0) start_run(); else if (menu == 1) { new_rank = -1; phase = PH_SCORES; } else { clear_combat(); wave = 0; phase = PH_TITLE; menu = 0; } }
            break;
        case PH_NAME:
            if (eg_pressed(EB_UP)) name_ent[name_pos] = name_ent[name_pos] == 'Z' ? 'A' : name_ent[name_pos] + 1;
            if (eg_pressed(EB_DOWN)) name_ent[name_pos] = name_ent[name_pos] == 'A' ? 'Z' : name_ent[name_pos] - 1;
            if (eg_pressed(EB_LEFT) && name_pos > 0) name_pos--;
            if (eg_pressed(EB_RIGHT) && name_pos < 2) name_pos++;
            if (eg_ok()) { submit_name(); sfx("pickup"); }
            break;
        case PH_SCORES: case PH_HELP:
            if (eg_back() || eg_ok()) { phase = PH_TITLE; }
            break;
        }

        /* draw */
        draw_world(phase != PH_TITLE && phase != PH_SCORES && phase != PH_HELP);
        if (phase == PH_TITLE) draw_title();
        else if (phase == PH_HELP) draw_help();
        else if (phase == PH_SCORES) draw_scores_screen();
        else {
            draw_hud();
            if (phase == PH_PAUSE) {
                eg_rect(0, 0, eg.w, eg.h, alpha(C_BG, 0.6f));
                const char *items[6] = {"Resume", "Skills", sv.mute ? "Sound: off" : "Sound: on", sv.shake ? "Shake: on" : "Shake: off",
                                        sv.aim_auto ? "Aim: Auto" : "Aim: Buttons", "Quit to title"};
                menu_box("Paused", items, 6, menu, 150);
                eg_footer("A  select     B  resume");
            } else if (phase == PH_SKILLS || phase == PH_FORGE) draw_tree(phase == PH_FORGE);
            else if (phase == PH_OVER) {
                eg_rect(0, 0, eg.w, eg.h, alpha(C_BG, 0.7f));
                char b[64];
                snprintf(b, sizeof b, "%d points  -  wave %d", score, wave);
                eg_text(eg.f_med, b, eg.w / 2, 140, C_ICE, 1);
                const char *items[3] = {"Fly again", "High scores", "Title"};
                menu_box("Ship lost", items, 3, menu, 200);
                eg_footer("A  select");
            } else if (phase == PH_NAME) draw_name();
            else {
                const char *h = can_dash ? "X Y B A  fire     R  dash     L  skills     START  pause" : "X Y B A  fire     L  skills     START  pause";
                if (eg.frame < 600 || t_now < 8) eg_footer(h);
            }
        }
        eg_present();
    }
    eg_save(&sv, sizeof sv);
    eg_quit();
    return 0;
}
