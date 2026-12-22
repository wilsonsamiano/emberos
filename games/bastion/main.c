/* Bastion for Ember OS: a tower defense on a floating island. Twenty waves,
 * four of them led by a boss, five towers that fight, two that strengthen their
 * neighbours and a lab that improves every tower of a kind. The rules, numbers
 * and models are those of Wilson's browser game Bastion (three.js), drawn here
 * by scene.h, with buttons in place of the mouse. The run is saved as it is
 * played, in $HOME/.config/ember-games/bastion.sav. */
#define EG_IMPL
#include "scene.h"

/* ---------- the rules ---------- */
#define COLS 14
#define ROWS 10
#define TILE 2.0f
#define WAVES 20
#define START_GOLD 165
#define START_LIVES 20

enum { T_ARROW, T_MORTAR, T_FROST, T_TESLA, T_PRISM, T_BEACON, T_AMP, T_LAB, T_N };
#define T_COMBAT 5              /* the first five fight */
enum { RED, GREEN, YELLOW, BLUE, MAGENTA, CYAN, ORANGE, FG, BG, MUTED, ACCENT, NCOL };
static const unsigned HEX[NCOL] = {0xf7768e, 0x9ece6a, 0xe0af68, 0x7aa2f7, 0xad8ee6, 0x449dab, 0xeb927b, 0xa9b1d6, 0x1a1b26, 0x414868, 0x7aa2f7};
static Lin pal[NCOL];

typedef struct { int up; float dmg, range, rate, splash, slow, slow_dur, chain_range, max_mult, ramp, boost, speed; int shots, chains; } Level;
typedef struct { const char *name, *desc; int col, cost; Level lv[3]; } TowerDef;
static const TowerDef TD[T_N] = {
    {"Watchtower", "Fast long-range bolts", GREEN, 50, {{.up = 45, .dmg = 24, .range = 5.6f, .rate = 1.5f, .shots = 1}, {.up = 75, .dmg = 38, .range = 6.3f, .rate = 1.95f, .shots = 2}, {.dmg = 58, .range = 7.0f, .rate = 2.4f, .shots = 2}}},
    {"Siege Mortar", "Shells that hit a group", ORANGE, 85, {{.up = 70, .dmg = 52, .range = 6.2f, .rate = 0.62f, .splash = 2.4f}, {.up = 115, .dmg = 90, .range = 6.9f, .rate = 0.72f, .splash = 2.9f}, {.dmg = 148, .range = 7.6f, .rate = 0.85f, .splash = 3.5f}}},
    {"Frost Spire", "Chills and slows groups", CYAN, 75, {{.up = 60, .dmg = 18, .range = 4.8f, .rate = 0.98f, .splash = 2.1f, .slow = 0.38f, .slow_dur = 2.4f}, {.up = 95, .dmg = 32, .range = 5.4f, .rate = 1.18f, .splash = 2.6f, .slow = 0.48f, .slow_dur = 2.9f}, {.dmg = 50, .range = 6.0f, .rate = 1.38f, .splash = 3.1f, .slow = 0.58f, .slow_dur = 3.4f}}},
    {"Arc Tesla", "Lightning jumps on", BLUE, 110, {{.up = 85, .dmg = 36, .range = 5.0f, .rate = 0.98f, .chains = 3, .chain_range = 3.6f}, {.up = 135, .dmg = 60, .range = 5.6f, .rate = 1.15f, .chains = 4, .chain_range = 4.1f}, {.dmg = 96, .range = 6.2f, .rate = 1.32f, .chains = 5, .chain_range = 4.6f}}},
    {"Solar Prism", "Beam that keeps growing", MAGENTA, 135, {{.up = 105, .dmg = 48, .range = 6.0f, .max_mult = 2.7f, .ramp = 0.58f}, {.up = 165, .dmg = 84, .range = 6.7f, .max_mult = 3.2f, .ramp = 0.78f}, {.dmg = 136, .range = 7.4f, .max_mult = 3.8f, .ramp = 1.05f}}},
    {"Range Relay", "Towers near it reach further", YELLOW, 90, {{.up = 75, .range = 3.2f, .boost = 1.24f}, {.up = 120, .range = 3.8f, .boost = 1.36f}, {.range = 4.4f, .boost = 1.50f}}},
    {"Power Core", "Towers near it hit harder", RED, 100, {{.up = 85, .range = 3.2f, .boost = 1.32f}, {.up = 135, .range = 3.8f, .boost = 1.50f}, {.range = 4.4f, .boost = 1.72f}}},
    {"Research Lab", "Improves all towers of a kind", FG, 115, {{.up = 90, .speed = 1.0f}, {.up = 145, .speed = 1.65f}, {.speed = 2.4f}}},
};
static const struct { float dmg, rng, rate; int cost; float dur; } TIER[4] = {{1, 1, 1, 0, 0}, {1.25f, 1.12f, 1.15f, 70, 11}, {1.55f, 1.24f, 1.32f, 120, 15}, {1.95f, 1.38f, 1.52f, 185, 19}};
static const char *MODES[3] = {"first", "strongest", "closest"};

enum { E_SCOUT, E_GRUNT, E_BRUTE, E_PHANTOM, E_BOSS, E_KINDS = E_BOSS + 4 };       /* the four bosses follow */
typedef struct { const char *name; float hp, speed; int gold, score, lives, col; float resist, regen; } EnemyDef;
static const EnemyDef ED[E_KINDS] = {
    {"Skimmer", 46, 3.65f, 8, 20, 1, YELLOW, 0, 0}, {"Vanguard", 95, 2.35f, 12, 30, 1, RED, 0, 0},
    {"Bulwark", 250, 1.50f, 22, 55, 2, ORANGE, 0, 0}, {"Wraith", 155, 2.75f, 18, 45, 1, MAGENTA, 0, 0.045f},
    {"IRON COLOSSUS", 1150, 1.22f, 130, 400, 5, ORANGE, 0.25f, 0}, {"FROST RAVAGER", 2750, 1.34f, 190, 750, 5, CYAN, 0.55f, 0.01f},
    {"OBSIDIAN TITAN", 5300, 1.28f, 260, 1200, 5, RED, 0.40f, 0.018f}, {"ABYSSAL SOVEREIGN", 9600, 1.32f, 450, 2500, 5, MAGENTA, 0.45f, 0.022f},
};
#define IS_BOSS(k) ((k) >= E_BOSS)
#define BOSS_WAVE(w) ((w) % 5 == 0)

static const int WAY[8][2] = {{0, 2}, {3, 2}, {3, 7}, {7, 7}, {7, 2}, {10, 2}, {10, 6}, {13, 6}};
static const struct { int c, r; char kind; } SCENERY[] = {
    {0, 0, 't'}, {1, 0, 't'}, {2, 0, 'r'}, {5, 0, 't'}, {6, 0, 'l'}, {9, 0, 't'}, {11, 0, 't'}, {12, 0, 't'}, {13, 0, 'r'},
    {0, 4, 't'}, {0, 5, 'r'}, {0, 8, 't'}, {0, 9, 't'}, {1, 9, 'r'}, {5, 9, 't'}, {6, 9, 't'}, {8, 9, 'r'}, {9, 9, 'l'},
    {12, 9, 't'}, {13, 9, 't'}, {13, 8, 'r'}, {12, 2, 'l'}, {13, 3, 't'}, {13, 4, 't'}, {1, 4, 'l'}, {8, 0, 'l'}};
#define NSCEN ((int)(sizeof SCENERY / sizeof *SCENERY))
enum { G_PAD, G_ROAD, G_SCENERY };

/* ---------- what is on the island ---------- */
typedef struct {
    int used, col, row, type, level, mode, invested;
    float x, z, muzzle, yaw, spin, cooldown, recoil, pop;
    int beam_e; unsigned beam_uid; float beam_ramp; int beam_on; V3 beam_to;
    int res; float res_prog, res_dur;                   /* lab: the tower being improved, -1 none */
    int adj, linked, over_range, over_power;
    float eff_mult, range_mult, dmg_mult, rate_mult, eff_range, eff_dmg, eff_rate, eff_ramp;
} Tower;
typedef struct { int used, kind; unsigned uid; float hp, max, dist, x, z, angle, slow, slow_t, flash, phase; } Enemy;
typedef struct { int used, kind; float x, y, z, sx, sy, sz, tx, tz, t, dmg, speed, splash, slow, slow_dur; int e; unsigned uid; } Shot;
typedef struct { float x, z, r, age; Lin col; } Wave;
typedef struct { V3 p[24]; int n; float life; } Arc;
typedef struct { float x, y, z, vx, vy, vz, life; Lin col; } Spark;
typedef struct { V3 a, b; float r; int amp, over; } Link;
typedef struct { int kind; float hp, delay; } Spawn;

#define NTOW (COLS * ROWS)
#define NEN 96
#define NSHOT 256
#define NWAVE 32
#define NARC 32
#define NSPARK 420
#define NLINK 600
static int grid[ROWS][COLS];
static Tower tw[NTOW];                      /* one place per tile: row * COLS + col */
static Enemy en[NEN];
static Shot shots[NSHOT];
static Wave rings[NWAVE]; static int nrings;
static Arc arcs[NARC]; static int narcs;
static Spark sparks[NSPARK]; static int nsparks;
static Link links[NLINK]; static int nlinks;
static Spawn queue[96]; static int nqueue, qat;
static unsigned next_uid = 1;

static int gold, lives, score, wave, wave_on, speed_x, research[T_COMBAT];
static float spawn_cd, prep, shake, anim, last_shot;
static int pick, cur_c, cur_r, panel = 1, sell_ask;
static float cur_x, cur_z, sell_t;

static struct { V3 p; float d; } path[64];
static int npath;
static float path_len;

enum { SC_TITLE, SC_PLAY, SC_PAUSE, SC_HELP, SC_OVER };
static int screen, help_from, menu_sel, erase_ask, won, is_best, lab_menu, lab_sel;
static float over_at, t_now;
static char toast[96];
static float toast_t;
static int toast_warn;

/* ---------- saving ---------- */
typedef struct { Sint8 col, row, type, level, mode, res; Sint16 invested; float prog, dur; } SaveTower;
typedef struct { int version, best, has_run, wave, gold, lives, score, speed, research[T_COMBAT], ntowers; SaveTower t[NTOW]; } Save;
static Save sv, sv_out;
static SDL_Thread *sv_thread;
static float sv_due = -1;                   /* seconds until the save is written */
static int sv_thread_fn(void *u) { (void)u; return eg_save(&sv_out, sizeof sv_out); }
/* written beside the game: a slow card must not make it stutter */
static void save_write(void) {
    if (sv_thread) SDL_WaitThread(sv_thread, NULL);
    sv_out = sv;
    sv_due = -1;
    sv_thread = SDL_CreateThread(sv_thread_fn, "save", NULL);
    if (!sv_thread) eg_save(&sv_out, sizeof sv_out);
}
static void save_run(void) {
    if (lives <= 0) return;
    sv.has_run = 1; sv.wave = wave; sv.gold = gold; sv.lives = lives; sv.score = score; sv.speed = speed_x;
    memcpy(sv.research, research, sizeof research);
    sv.ntowers = 0;
    for (int i = 0; i < NTOW; i++) {
        Tower *t = &tw[i];
        if (t->used) sv.t[sv.ntowers++] = (SaveTower){(Sint8)t->col, (Sint8)t->row, (Sint8)t->type, (Sint8)t->level, (Sint8)t->mode, (Sint8)t->res, (Sint16)t->invested, t->res_prog, t->res_dur};
    }
    if (sv_due < 0) sv_due = 1.0f;
}
static void save_drop_run(void) { sv.has_run = 0; save_write(); }
static int save_ok(void) {
    if (sv.version != 1 || sv.ntowers < 0 || sv.ntowers > NTOW) return 0;
    if (sv.has_run && (sv.wave < 1 || sv.wave > WAVES || sv.lives <= 0)) sv.has_run = 0;
    return 1;
}

/* ---------- sound: the original's slides, in Hz per second ---------- */
static void snd_at(float delay, float f, float dur, int wv, float to, float vol) { eg_tone_at(delay, f, dur, wv, vol * 1.7f, (to - f) / dur); }
static void snd(float f, float dur, int wv, float to, float vol) { snd_at(0, f, dur, wv, to, vol); }
static void boom(float dur, float vol, float tone) {
    eg_tone(1000, dur, EW_NOISE, vol * clampf(tone / 1400, 0.25f, 0.8f), 0);
    eg_tone(tone * 0.28f, dur * 1.2f, EW_TRI, vol * 1.4f, -tone * 0.18f / dur);
}
static void say(int warn, const char *f, ...) {
    va_list a;
    va_start(a, f);
    vsnprintf(toast, sizeof toast, f, a);
    va_end(a);
    toast_t = 2.6f; toast_warn = warn;
}
static void snd_no(void) { snd(170, 0.09f, EW_SAW, 140, 0.09f); }

/* ---------- the road ---------- */
static float tile_x(int c) { return (c - (COLS - 1) / 2.0f) * TILE; }
static float tile_z(int r) { return (r - (ROWS - 1) / 2.0f) * TILE; }
static void build_path(void) {
    V3 p[8];
    for (int i = 0; i < 8; i++) p[i] = v3(tile_x(WAY[i][0]), 0, tile_z(WAY[i][1]));
    path[npath++].p = p[0];
    for (int i = 1; i < 7; i++) {
        V3 a = vadd(p[i], vmul(vnorm(vsub(p[i - 1], p[i])), 0.58f)), b = vadd(p[i], vmul(vnorm(vsub(p[i + 1], p[i])), 0.58f));
        for (int s = 0; s <= 6; s++) {
            float t = s / 6.0f, u = 1 - t;
            path[npath++].p = vadd(vadd(vmul(a, u * u), vmul(p[i], 2 * u * t)), vmul(b, t * t));
        }
    }
    path[npath++].p = p[7];
    for (int i = 1; i < npath; i++) { V3 d = vsub(path[i].p, path[i - 1].p); path_len += sqrtf(vdot(d, d)); path[i].d = path_len; }
    for (int i = 0; i < 7; i++) {
        int c = WAY[i][0], r = WAY[i][1], c2 = WAY[i + 1][0], r2 = WAY[i + 1][1];
        for (;;) {
            grid[r][c] = G_ROAD;
            if (c == c2 && r == r2) break;
            c += (c2 > c) - (c2 < c); r += (r2 > r) - (r2 < r);
        }
    }
    for (int i = 0; i < NSCEN; i++) if (grid[SCENERY[i].r][SCENERY[i].c] == G_PAD) grid[SCENERY[i].r][SCENERY[i].c] = G_SCENERY;
}
static void path_at(float d, float *x, float *z, float *angle) {
    d = clampf(d, 0, path_len);
    int i = 1;
    while (i < npath - 1 && path[i].d <= d) i++;
    V3 a = path[i - 1].p, b = path[i].p;
    float span = path[i].d - path[i - 1].d, t = span > 1e-4f ? (d - path[i - 1].d) / span : 0;
    *x = a.x + (b.x - a.x) * t; *z = a.z + (b.z - a.z) * t;
    if (angle) *angle = atan2f(b.x - a.x, b.z - a.z);
}

/* ---------- small effects ---------- */
static void burst(float x, float y, float z, int col, int n, float speed) {
    Lin c = lmix(pal[col], (Lin){1, 1, 1}, 0.18f);
    for (int i = 0; i < n; i++) {
        if (nsparks == NSPARK) memmove(sparks, sparks + 1, --nsparks * sizeof *sparks);
        float a = eg_rand() * 2 * PI, s = (0.35f + eg_rand() * 0.85f) * speed;
        sparks[nsparks++] = (Spark){x, y, z, cosf(a) * s, 1.8f + eg_rand() * speed * 0.9f, sinf(a) * s, 0.32f + eg_rand() * 0.34f, c};
    }
}
static void ring(float x, float z, float r, int col) {
    if (nrings < NWAVE) rings[nrings++] = (Wave){x, z, r, 0, lmix(pal[col], (Lin){1, 1, 1}, 0.2f)};
}
static void arc(const V3 *p, int n) {
    if (narcs == NARC) return;
    Arc *a = &arcs[narcs++];
    a->n = 0; a->life = 0.18f;
    for (int i = 0; i + 1 < n; i++)
        for (int s = 0; s < 4; s++) {
            float t = s / 4.0f, j = s ? 0.28f : 0;
            V3 q = vadd(p[i], vmul(vsub(p[i + 1], p[i]), t));
            a->p[a->n++] = vadd(q, v3((eg_rand() - 0.5f) * j, (eg_rand() - 0.5f) * j, (eg_rand() - 0.5f) * j));
        }
    a->p[a->n++] = p[n - 1];
}

/* ---------- towers ---------- */
static float muzzle_of(int type, int level) {
    int l = level - 1;
    switch (type) {
    case T_ARROW: return 0.24f + 1.2f + l * 0.24f + 0.34f;
    case T_MORTAR: return 1.85f;
    case T_FROST: return 1.72f + l * 0.14f;
    case T_TESLA: return 0.72f + 1.25f + l * 0.22f + 0.22f;
    case T_PRISM: return 2.08f + l * 0.12f;
    case T_BEACON: return 0.24f + 1.15f + l * 0.24f + 0.34f;
    case T_AMP: return 1.38f + l * 0.14f;
    default: return 1.72f + l * 0.12f;
    }
}
static void link_add(const Tower *a, float ka, const Tower *b, float kb, int amp, int over, float r) {
    if (nlinks < NLINK) links[nlinks++] = (Link){v3(a->x, a->muzzle * ka, a->z), v3(b->x, b->muzzle * kb, b->z), r, amp, over};
}
/* what research, relays and cores make of every tower; two relays (or cores)
   side by side strengthen each other, and it doubles with each neighbour */
static void recompute(int announce) {
    int had[2] = {0, 0}, has[2] = {0, 0};
    nlinks = 0;
    for (int i = 0; i < NTOW; i++) {
        Tower *t = &tw[i];
        if (!t->used) continue;
        if ((t->type == T_BEACON || t->type == T_AMP) && t->adj) had[t->type == T_AMP] = 1;
        t->adj = t->linked = t->over_range = t->over_power = 0;
        t->eff_mult = t->range_mult = t->dmg_mult = t->rate_mult = 1;
    }
    for (int i = 0; i < NTOW; i++)
        for (int j = i + 1; j < NTOW; j++) {
            Tower *a = &tw[i], *b = &tw[j];
            if (!a->used || !b->used || a->type != b->type || (a->type != T_BEACON && a->type != T_AMP)) continue;
            if (abs(a->col - b->col) > 1 || abs(a->row - b->row) > 1) continue;
            a->adj++; b->adj++;
            has[a->type == T_AMP] = 1;
            link_add(a, 1, b, 1, a->type == T_AMP, 1, 1.35f);
        }
    for (int i = 0; i < NTOW; i++) {
        Tower *t = &tw[i];
        if (!t->used || (t->type != T_BEACON && t->type != T_AMP)) continue;
        float base = TD[t->type].lv[t->level - 1].boost;
        t->eff_mult = t->adj ? fminf(t->type == T_AMP ? 25 : 12, powf(base, powf(2, t->adj))) : base;
    }
    for (int i = 0; i < NTOW; i++) {
        Tower *t = &tw[i];
        if (!t->used) continue;
        const Level *st = &TD[t->type].lv[t->level - 1];
        if (t->type >= T_COMBAT) { t->eff_range = st->range; t->eff_dmg = t->eff_rate = t->eff_ramp = 0; continue; }
        int rl = research[t->type];
        t->dmg_mult = TIER[rl].dmg; t->range_mult = TIER[rl].rng; t->rate_mult = TIER[rl].rate;
        for (int j = 0; j < NTOW; j++) {
            Tower *b = &tw[j];
            if (!b->used || (b->type != T_BEACON && b->type != T_AMP)) continue;
            if (hypotf(t->x - b->x, t->z - b->z) > TD[b->type].lv[b->level - 1].range + 0.08f) continue;
            int amp = b->type == T_AMP;
            if (amp) { t->dmg_mult *= b->eff_mult; if (b->adj) t->over_power = 1; }
            else { t->range_mult *= b->eff_mult; if (b->adj) t->over_range = 1; }
            b->linked++;
            link_add(b, 0.88f, t, 0.85f, amp, b->adj > 0, b->adj ? 0.72f : 0.42f);
        }
        t->dmg_mult = fminf(100, t->dmg_mult);
        t->eff_range = fminf(28, st->range * t->range_mult);
        t->eff_dmg = roundf(st->dmg * t->dmg_mult);
        t->eff_rate = st->rate * t->rate_mult;
        t->eff_ramp = st->ramp * t->rate_mult;
    }
    if (announce && has[0] && !had[0]) { say(0, "Synergy! Relays side by side multiply"); snd(587, 0.12f, EW_TRI, 880, 0.12f); snd_at(0.08f, 880, 0.18f, EW_TRI, 1174, 0.12f); }
    else if (announce && has[1] && !had[1]) { say(0, "Synergy! Cores side by side multiply"); snd(440, 0.12f, EW_SAW, 660, 0.11f); snd_at(0.08f, 660, 0.18f, EW_SAW, 990, 0.11f); }
}

static Tower *tower_at(int c, int r) { Tower *t = &tw[r * COLS + c]; return t->used ? t : NULL; }
static Tower *tower_put(int c, int r, int type, int level) {
    Tower *t = &tw[r * COLS + c];
    memset(t, 0, sizeof *t);
    t->used = 1; t->col = c; t->row = r; t->type = type; t->level = level;
    t->invested = TD[type].cost; t->x = tile_x(c); t->z = tile_z(r);
    t->muzzle = muzzle_of(type, level); t->pop = 0.05f; t->res = -1; t->beam_e = -1;
    return t;
}
static void build_tower(int c, int r, int type) {
    const TowerDef *d = &TD[type];
    if (grid[r][c] != G_PAD || tower_at(c, r)) return;
    if (gold < d->cost) { snd_no(); say(1, "%s costs %dg", d->name, d->cost); return; }
    gold -= d->cost;
    Tower *t = tower_put(c, r, type, 1);
    recompute(1);
    burst(t->x, 0.7f, t->z, d->col, 12, 3.2f);
    boom(0.08f, 0.14f, 900);
    snd(340, 0.09f, EW_TRI, 560, 0.11f);
    save_run();
}
static void upgrade_tower(Tower *t) {
    if (t->level >= 3) { snd_no(); say(0, "%s is at its highest level", TD[t->type].name); return; }
    int cost = TD[t->type].lv[t->level - 1].up;
    if (gold < cost) { snd_no(); say(1, "The upgrade costs %dg", cost); return; }
    gold -= cost;
    t->invested += cost;
    t->level++;
    t->muzzle = muzzle_of(t->type, t->level);
    t->pop = 0.7f;
    recompute(0);
    burst(t->x, 1.2f, t->z, YELLOW, 16, 3.8f);
    snd(520, 0.11f, EW_TRI, 780, 0.12f); snd_at(0.055f, 780, 0.14f, EW_TRI, 1040, 0.1f);
    say(0, "%s is now level %d", TD[t->type].name, t->level);
    save_run();
}
static int refund_of(const Tower *t) { return (int)roundf(t->invested * 0.75f); }
static void sell_tower(Tower *t) {
    int back = refund_of(t);
    gold += back;
    t->used = 0;
    recompute(0);
    burst(t->x, 0.6f, t->z, YELLOW, 10, 2.8f);
    snd(620, 0.08f, EW_TRI, 380, 0.1f);
    say(0, "Sold for %dg", back);
    save_run();
}
static int being_researched(int type) {
    for (int i = 0; i < NTOW; i++) if (tw[i].used && tw[i].type == T_LAB && tw[i].res == type) return 1;
    return 0;
}
static int start_research(Tower *lab, int type) {
    int l = research[type];
    if (lab->res >= 0) return 0;
    if (l >= 3) { snd_no(); say(0, "%s research is complete", TD[type].name); return 0; }
    if (being_researched(type)) { snd_no(); say(1, "Another lab is working on it"); return 0; }
    if (gold < TIER[l + 1].cost) { snd_no(); say(1, "The research costs %dg", TIER[l + 1].cost); return 0; }
    gold -= TIER[l + 1].cost;
    lab->res = type; lab->res_prog = 0; lab->res_dur = TIER[l + 1].dur;
    snd(520, 0.1f, EW_SINE, 740, 0.1f);
    say(0, "Researching %s %d", TD[type].name, l + 1);
    save_run();
    return 1;
}

/* ---------- waves ---------- */
static void group(int kind, int n, float gap, float hp, float before) {
    for (int i = 0; i < n && nqueue < 96; i++) queue[nqueue++] = (Spawn){kind, hp, i ? gap : before};
}
static void build_wave(int w) {
    float s = powf(1.135f, w - 1);
    nqueue = qat = 0;
    if (BOSS_WAVE(w)) {
        group(E_SCOUT, 4 + w / 4, 0.42f, s * 0.85f, 0.2f);
        group(E_BOSS + w / 5 - 1, 1, 0, 1, 1.4f);
        if (w >= 10) group(E_PHANTOM, 4 + w / 5, 0.65f, s * 0.9f, 1.8f);
        if (w >= 15) group(E_BRUTE, 3 + w / 5, 1.0f, s * 0.95f, 1.5f);
        return;
    }
    switch (w) {
    case 1: group(E_GRUNT, 7, 0.95f, 0.85f, 0.2f); break;
    case 2: group(E_GRUNT, 6, 0.85f, 0.95f, 0.2f); group(E_SCOUT, 5, 0.55f, 0.9f, 1.2f); break;
    case 3: group(E_SCOUT, 8, 0.48f, 1.0f, 0.2f); group(E_BRUTE, 2, 1.6f, 0.95f, 1.2f); break;
    case 4: group(E_GRUNT, 8, 0.72f, s, 0.2f); group(E_BRUTE, 3, 1.4f, s, 1.0f); break;
    case 6: group(E_PHANTOM, 7, 0.72f, s, 0.2f); group(E_SCOUT, 8, 0.42f, s, 1.0f); break;
    case 7: group(E_BRUTE, 5, 1.25f, s, 0.2f); group(E_GRUNT, 10, 0.6f, s, 1.2f); break;
    case 8: group(E_SCOUT, 16, 0.34f, s, 0.2f); group(E_PHANTOM, 6, 0.68f, s, 1.2f); break;
    case 9: group(E_BRUTE, 5, 1.15f, s, 0.2f); group(E_PHANTOM, 7, 0.62f, s, 1.0f); group(E_GRUNT, 8, 0.55f, s, 1.0f); break;
    case 11: group(E_SCOUT, 18, 0.3f, s, 0.2f); group(E_BRUTE, 5, 1.1f, s, 1.0f); break;
    case 12: group(E_PHANTOM, 11, 0.55f, s, 0.2f); group(E_GRUNT, 12, 0.48f, s, 1.0f); break;
    case 13: group(E_BRUTE, 8, 0.98f, s, 0.2f); group(E_SCOUT, 14, 0.32f, s, 1.1f); break;
    case 14: group(E_PHANTOM, 10, 0.5f, s, 0.2f); group(E_BRUTE, 6, 1.0f, s, 1.0f); group(E_SCOUT, 12, 0.3f, s, 1.0f); break;
    case 16: group(E_SCOUT, 22, 0.26f, s, 0.2f); group(E_PHANTOM, 10, 0.48f, s, 1.0f); break;
    case 17: group(E_BRUTE, 10, 0.88f, s, 0.2f); group(E_PHANTOM, 10, 0.52f, s, 1.0f); break;
    case 18: group(E_GRUNT, 16, 0.38f, s, 0.2f); group(E_BRUTE, 8, 0.88f, s, 0.9f); group(E_PHANTOM, 10, 0.45f, s, 0.9f); break;
    case 19: group(E_SCOUT, 20, 0.24f, s, 0.2f); group(E_BRUTE, 9, 0.82f, s, 0.8f); group(E_PHANTOM, 12, 0.42f, s, 0.8f); break;
    }
}
static int have_towers(void) { for (int i = 0; i < NTOW; i++) if (tw[i].used) return 1; return 0; }
static void start_wave(int early) {
    if (wave_on || wave > WAVES) return;
    if (early && prep > 0.5f && (wave > 1 || have_towers())) {
        int bonus = (int)fminf(25, ceilf(prep * 2));
        gold += bonus;
        say(0, "Wave %d is coming! +%dg for sending it early", wave, bonus);
    } else if (!early) say(0, "Wave %d of %d", wave, WAVES);
    wave_on = 1;
    prep = 0;
    build_wave(wave);
    spawn_cd = queue[0].delay;
    if (BOSS_WAVE(wave)) {
        say(1, "BOSS WAVE: %s", ED[E_BOSS + wave / 5 - 1].name);
        shake = 0.35f;
        snd(110, 0.45f, EW_SAW, 82, 0.15f); snd_at(0.16f, 146, 0.5f, EW_SAW, 110, 0.13f);
        eg_rumble(0.4f, 0.3f, 300);
    } else snd(392, 0.11f, EW_TRI, 523, 0.1f);
    save_run();
}
static void spawn(const Spawn *s) {
    for (int i = 0; i < NEN; i++) {
        Enemy *e = &en[i];
        if (e->used) continue;
        memset(e, 0, sizeof *e);
        e->used = 1; e->kind = s->kind; e->uid = next_uid++;
        e->hp = e->max = roundf(ED[s->kind].hp * s->hp);
        e->phase = eg_rand() * 2 * PI;
        path_at(0, &e->x, &e->z, &e->angle);
        return;
    }
}
static void hurt(Enemy *e, float dmg, float slow, float slow_dur) {
    if (!e->used) return;
    const EnemyDef *d = &ED[e->kind];
    e->hp -= dmg;
    e->flash = 0.07f;
    if (slow > 0) {
        float s = slow * (1 - d->resist);
        if (s >= e->slow || e->slow_t <= 0.15f) { e->slow = fmaxf(e->slow, s); e->slow_t = fmaxf(e->slow_t, slow_dur); }
    }
    if (e->hp > 0) return;
    int boss = IS_BOSS(e->kind);
    e->used = 0;
    gold += d->gold;
    score += d->score;
    burst(e->x, boss ? 1.3f : 0.7f, e->z, d->col, boss ? 36 : 12, boss ? 6.5f : 3.8f);
    if (boss) {
        ring(e->x, e->z, 4.5f, d->col);
        shake = 0.55f;
        boom(0.35f, 0.24f, 380);
        snd(262, 0.18f, EW_TRI, 523, 0.14f); snd_at(0.11f, 523, 0.26f, EW_TRI, 784, 0.13f);
        eg_rumble(0.8f, 0.6f, 350);
        say(0, "%s defeated! +%dg", d->name, d->gold);
    } else if (anim - last_shot > 0.04f) snd(480 + eg_rand() * 140, 0.055f, EW_TRI, 260, 0.05f);
}
static int find_target(const Tower *t, float range) {
    int best = -1;
    float bm = -1e30f, r2 = range * range;
    for (int i = 0; i < NEN; i++) {
        const Enemy *e = &en[i];
        if (!e->used) continue;
        float dx = e->x - t->x, dz = e->z - t->z, d2 = dx * dx + dz * dz;
        if (d2 > r2) continue;
        float m = t->mode == 0 ? e->dist : t->mode == 1 ? e->hp * 1000 + e->dist : -d2;
        if (m > bm) { bm = m; best = i; }
    }
    return best;
}
static Shot *shot_new(void) { for (int i = 0; i < NSHOT; i++) if (!shots[i].used) { memset(&shots[i], 0, sizeof shots[i]); shots[i].used = 1; return &shots[i]; } return NULL; }
static void fire(Tower *t, Enemy *e, const Level *st) {
    float dmg = t->eff_dmg;
    int loud = anim - last_shot > 0.045f;
    if (loud) last_shot = anim;
    t->recoil = 1;
    if (t->type == T_ARROW) {
        for (int s = 0; s < st->shots; s++) {
            Shot *p = shot_new();
            if (!p) break;
            float off = st->shots > 1 ? (s ? 0.18f : -0.18f) : 0;
            p->kind = T_ARROW; p->x = t->x + cosf(t->yaw) * off; p->z = t->z - sinf(t->yaw) * off; p->y = t->muzzle;
            p->e = (int)(e - en); p->uid = e->uid; p->tx = e->x; p->tz = e->z; p->speed = 22; p->dmg = dmg;
        }
        if (loud) snd(760 + eg_rand() * 90, 0.05f, EW_TRI, 420, 0.06f);
    } else if (t->type == T_MORTAR) {
        Shot *p = shot_new();
        if (!p) return;
        p->kind = T_MORTAR; p->sx = p->x = t->x; p->sy = p->y = t->muzzle; p->sz = p->z = t->z; p->dmg = dmg; p->splash = st->splash;
        path_at(e->dist + ED[e->kind].speed * (1 - e->slow) * 0.45f, &p->tx, &p->tz, NULL);
        if (loud) boom(0.12f, 0.14f, 540);
    } else if (t->type == T_FROST) {
        Shot *p = shot_new();
        if (!p) return;
        p->kind = T_FROST; p->x = t->x; p->y = t->muzzle; p->z = t->z; p->e = (int)(e - en); p->uid = e->uid; p->tx = e->x; p->tz = e->z;
        p->speed = 15; p->dmg = dmg; p->splash = st->splash; p->slow = st->slow; p->slow_dur = st->slow_dur;
        if (loud) snd(980, 0.1f, EW_SINE, 640, 0.06f);
    } else if (t->type == T_TESLA) {
        V3 p[6];
        int n = 0, hit[6], nh = 0;
        float cx = e->x, cz = e->z, d = dmg;
        p[n++] = v3(t->x, t->muzzle, t->z); p[n++] = v3(cx, 0.85f, cz);
        hit[nh++] = (int)(e - en);
        hurt(e, d, 0, 0);
        burst(cx, 0.85f, cz, BLUE, 5, 2.4f);
        for (int c = 1; c < st->chains; c++) {
            int nx = -1;
            float b2 = st->chain_range * st->chain_range;
            for (int i = 0; i < NEN; i++) {
                int seen = !en[i].used;
                for (int k = 0; k < nh; k++) if (hit[k] == i) seen = 1;
                if (seen) continue;
                float dx = en[i].x - cx, dz = en[i].z - cz;
                if (dx * dx + dz * dz < b2) { b2 = dx * dx + dz * dz; nx = i; }
            }
            if (nx < 0) break;
            hit[nh++] = nx;
            d *= 0.84f;
            cx = en[nx].x; cz = en[nx].z;
            hurt(&en[nx], d, 0, 0);
            p[n++] = v3(cx, 0.85f, cz);
            burst(cx, 0.85f, cz, CYAN, 4, 2.0f);
        }
        arc(p, n);
        if (loud) snd(1280, 0.08f, EW_SAW, 460, 0.065f);
    }
}

/* ---------- a run ---------- */
static void clear_field(void) {
    memset(tw, 0, sizeof tw); memset(en, 0, sizeof en); memset(shots, 0, sizeof shots);
    nrings = narcs = nsparks = nlinks = nqueue = qat = 0;
    wave_on = 0; lab_menu = 0; sell_ask = 0; shake = 0; toast_t = 0;
    pick = T_ARROW; cur_c = 5; cur_r = 4; panel = 1;
    cur_x = tile_x(cur_c); cur_z = tile_z(cur_r);
}
static void reset_run(void) {
    clear_field();
    if (sv.has_run) {
        wave = sv.wave; gold = sv.gold; lives = sv.lives; score = sv.score; speed_x = sv.speed == 2 ? 2 : 1;
        for (int i = 0; i < T_COMBAT; i++) research[i] = (int)clampf((float)sv.research[i], 0, 3);
        for (int i = 0; i < sv.ntowers; i++) {
            const SaveTower *s = &sv.t[i];
            if (s->type < 0 || s->type >= T_N || s->col < 0 || s->col >= COLS || s->row < 0 || s->row >= ROWS || grid[s->row][s->col] != G_PAD) continue;
            Tower *t = tower_put(s->col, s->row, s->type, (int)clampf(s->level, 1, 3));
            t->mode = (int)clampf(s->mode, 0, 2); t->invested = s->invested;
            if (s->type == T_LAB && s->res >= 0 && s->res < T_COMBAT) { t->res = s->res; t->res_prog = s->prog; t->res_dur = s->dur; }
        }
        prep = 10;
    } else {
        wave = 1; gold = START_GOLD; lives = START_LIVES; score = 0; speed_x = 1; prep = 7.5f;
        memset(research, 0, sizeof research);
    }
    recompute(0);
}
static void begin(int fresh) {
    if (fresh) save_drop_run();
    reset_run();
    screen = SC_PLAY;
    snd(440, 0.12f, EW_SQUARE, 880, 0.12f);
    if (sv.has_run) say(0, "Back at wave %d", wave);
}
static void end_run(int w) {
    won = w;
    is_best = score > sv.best;
    if (is_best) sv.best = score;
    save_drop_run();
    lab_menu = 0;
    screen = SC_OVER; over_at = t_now; menu_sel = 0;
}

static void update(float dt) {
    if (!wave_on) { prep -= dt; if (prep <= 0) start_wave(0); }
    if (wave_on && qat < nqueue) {
        spawn_cd -= dt;
        if (spawn_cd <= 0) { spawn(&queue[qat++]); spawn_cd = qat < nqueue ? queue[qat].delay : 0; }
    }
    for (int i = 0; i < NEN; i++) {
        Enemy *e = &en[i];
        if (!e->used) continue;
        const EnemyDef *d = &ED[e->kind];
        if (e->slow_t > 0 && (e->slow_t -= dt) <= 0) e->slow = 0;
        if (d->regen > 0 && e->hp < e->max) e->hp = fminf(e->max, e->hp + e->max * d->regen * dt);
        e->dist += d->speed * (1 - e->slow) * dt;
        if (e->dist >= path_len) {
            e->used = 0;
            lives -= d->lives;
            if (lives < 0) lives = 0;
            shake = IS_BOSS(e->kind) ? 0.65f : 0.35f;
            boom(0.24f, 0.22f, 320);
            snd(140, 0.22f, EW_SAW, 80, 0.14f);
            eg_rumble(0.7f, 0.4f, 220);
            burst(e->x, 1, e->z, RED, 18, 4.5f);
            say(1, d->lives > 1 ? "The citadel was hit! -%d lives" : "The citadel was hit! -%d life", d->lives);
            if (!lives) { end_run(0); return; }
            continue;
        }
        path_at(e->dist, &e->x, &e->z, &e->angle);
    }
    for (int i = 0; i < NTOW; i++) {
        Tower *t = &tw[i];
        if (!t->used) continue;
        const Level *st = &TD[t->type].lv[t->level - 1];
        if (t->type == T_LAB && t->res >= 0) {
            t->res_prog += dt * st->speed;
            if (t->res_prog < t->res_dur) continue;
            int k = t->res;
            t->res = -1; t->res_prog = t->res_dur = 0;
            if (research[k] < 3) research[k]++;
            recompute(0);
            burst(t->x, t->muzzle, t->z, CYAN, 22, 4.5f);
            ring(t->x, t->z, 3.2f, CYAN);
            for (int j = 0; j < NTOW; j++) if (tw[j].used && tw[j].type == k) { tw[j].pop = 0.72f; burst(tw[j].x, tw[j].muzzle, tw[j].z, TD[k].col, 16, 4); }
            snd(523, 0.12f, EW_TRI, 784, 0.13f); snd_at(0.095f, 784, 0.18f, EW_TRI, 1046, 0.12f);
            say(0, "Research done: every %s is better", TD[k].name);
            save_run();
        }
        if (t->type >= T_COMBAT) continue;
        if (t->type == T_PRISM) {
            Enemy *e = t->beam_e >= 0 ? &en[t->beam_e] : NULL;
            float r2 = t->eff_range * t->eff_range;
            if (!e || !e->used || e->uid != t->beam_uid || (e->x - t->x) * (e->x - t->x) + (e->z - t->z) * (e->z - t->z) > r2) {
                t->beam_e = find_target(t, t->eff_range);
                e = t->beam_e >= 0 ? &en[t->beam_e] : NULL;
                if (e) { t->beam_uid = e->uid; t->beam_ramp = 0; }
            }
            t->beam_on = e != NULL;
            if (e) {
                t->beam_ramp = fminf(st->max_mult - 1, t->beam_ramp + t->eff_ramp * dt);
                t->beam_to = v3(e->x, IS_BOSS(e->kind) ? 1.15f : 0.72f, e->z);
                t->yaw = atan2f(e->x - t->x, e->z - t->z);
                hurt(e, t->eff_dmg * (1 + t->beam_ramp) * dt, 0, 0);
            } else t->beam_ramp = fmaxf(0, t->beam_ramp - dt * 2);
            continue;
        }
        t->cooldown = fmaxf(0, t->cooldown - dt);
        int k = find_target(t, t->eff_range);
        if (k < 0) continue;
        float d = atan2f(en[k].x - t->x, en[k].z - t->z) - t->yaw;
        while (d > PI) d -= 2 * PI;
        while (d < -PI) d += 2 * PI;
        t->yaw += d * fminf(1, dt * 14);
        if (t->cooldown <= 0) { fire(t, &en[k], st); t->cooldown = 1 / fmaxf(0.1f, t->eff_rate); }
    }
    for (int i = 0; i < NSHOT; i++) {
        Shot *p = &shots[i];
        if (!p->used) continue;
        if (p->kind == T_MORTAR) {
            p->t = fminf(1, p->t + dt / 0.62f);
            p->x = p->sx + (p->tx - p->sx) * p->t; p->z = p->sz + (p->tz - p->sz) * p->t;
            p->y = p->sy + (0.25f - p->sy) * p->t + sinf(p->t * PI) * 4.4f;
            if (p->t < 1) continue;
            p->used = 0;
            ring(p->tx, p->tz, p->splash, ORANGE);
            burst(p->tx, 0.4f, p->tz, ORANGE, 14, 4.4f);
            boom(0.16f, 0.16f, 420);
            for (int j = 0; j < NEN; j++) {
                float d = hypotf(en[j].x - p->tx, en[j].z - p->tz);
                if (en[j].used && d <= p->splash) hurt(&en[j], p->dmg * fmaxf(0.45f, 1 - d / (p->splash * 1.55f)), 0, 0);
            }
            continue;
        }
        Enemy *e = &en[p->e];
        int live = e->used && e->uid == p->uid;
        if (live) { p->tx = e->x; p->tz = e->z; }
        float dx = p->tx - p->x, dy = 0.72f - p->y, dz = p->tz - p->z, dist = sqrtf(dx * dx + dy * dy + dz * dz), step = p->speed * dt;
        if (dist > step + 0.18f) { p->x += dx / dist * step; p->y += dy / dist * step; p->z += dz / dist * step; continue; }
        p->used = 0;
        if (p->kind == T_FROST) {
            ring(p->tx, p->tz, p->splash, CYAN);
            burst(p->tx, 0.5f, p->tz, CYAN, 10, 3);
            for (int j = 0; j < NEN; j++) if (en[j].used && hypotf(en[j].x - p->tx, en[j].z - p->tz) <= p->splash) hurt(&en[j], p->dmg, p->slow, p->slow_dur);
        } else {
            if (live) hurt(e, p->dmg, 0, 0);
            burst(p->tx, 0.7f, p->tz, GREEN, 5, 2.5f);
        }
    }
    if (!wave_on || qat < nqueue) return;
    for (int i = 0; i < NEN; i++) if (en[i].used) return;
    wave_on = 0;
    int bonus = 28 + wave * 7;
    gold += bonus;
    score += 120 + wave * 35;
    snd(523, 0.12f, EW_TRI, 659, 0.12f); snd_at(0.1f, 659, 0.14f, EW_TRI, 784, 0.12f);
    if (wave >= WAVES) {
        score += lives * 100 + gold * 2;
        snd_at(0.24f, 784, 0.28f, EW_TRI, 1046, 0.15f);
        end_run(1);
        return;
    }
    say(0, "Wave %d cleared! +%dg", wave, bonus);
    wave++;
    prep = 9.5f;
    save_run();
}

#include "draw.h"

/* ---------- buttons ---------- */
static void menu_move(int n) {
    int d = eg_pressed(EB_DOWN) - eg_pressed(EB_UP);
    if (d) { menu_sel = (menu_sel + n + d) % n; erase_ask = 0; snd(440, 0.03f, EW_SINE, 480, 0.05f); }
}
static int combo = 1;     /* SELECT + START quits, and a START that opened the screen: neither acts */
static void play_input(void) {
    Tower *t = tower_at(cur_c, cur_r);
    if (lab_menu) {
        if (!t || t->type != T_LAB || t->res >= 0) lab_menu = 0;
        else {
            int d = eg_pressed(EB_DOWN) - eg_pressed(EB_UP);
            if (d) { lab_sel = (lab_sel + T_COMBAT + d) % T_COMBAT; snd(440, 0.03f, EW_SINE, 480, 0.05f); }
            if (eg_ok()) { if (start_research(t, lab_sel)) lab_menu = 0; }
            else if (eg_back() || eg_pressed(EB_Y)) lab_menu = 0;
            else if (eg_pressed(EB_START)) { lab_menu = 0; screen = SC_PAUSE; menu_sel = 0; }
            return;
        }
    }
    int dc = eg_pressed(EB_RIGHT) - eg_pressed(EB_LEFT), dr = eg_pressed(EB_DOWN) - eg_pressed(EB_UP);
    if (dc || dr) {
        int c = (int)clampf(cur_c + dc, 0, COLS - 1), r = (int)clampf(cur_r + dr, 0, ROWS - 1);
        if (c != cur_c || r != cur_r) { cur_c = c; cur_r = r; panel = 1; sell_ask = 0; snd(360, 0.025f, EW_SINE, 400, 0.03f); t = tower_at(c, r); }
    }
    int dp = eg_pressed(EB_R) - eg_pressed(EB_L);
    if (dp) { pick = (pick + T_N + dp) % T_N; snd(520, 0.04f, EW_SINE, 620, 0.05f); }
    if (eg_pressed(EB_R2) || eg_pressed(EB_L2)) { speed_x = speed_x == 1 ? 2 : 1; snd(speed_x > 1 ? 660 : 440, 0.06f, EW_TRI, speed_x > 1 ? 880 : 330, 0.07f); save_run(); }
    if (sell_ask && (sell_t -= eg.dt) <= 0) sell_ask = 0;
    if (eg_ok()) {
        if (t) upgrade_tower(t);
        else if (grid[cur_r][cur_c] == G_PAD) build_tower(cur_c, cur_r, pick);
        else { snd_no(); say(0, "Towers stand on the grass squares"); }
        sell_ask = 0;
    } else if (eg_back()) { panel = !panel; sell_ask = 0; }
    else if (eg_pressed(EB_X) && t) {
        if (sell_ask) { sell_tower(t); sell_ask = 0; } else { sell_ask = 1; sell_t = 2.5f; snd(300, 0.05f, EW_TRI, 260, 0.08f); }
    } else if (eg_pressed(EB_Y) && t) {
        if (t->type < T_COMBAT) { t->mode = (t->mode + 1) % 3; snd(660, 0.05f, EW_SINE, 740, 0.06f); save_run(); }
        else if (t->type == T_LAB && t->res < 0) { lab_menu = 1; snd(520, 0.05f, EW_SINE, 620, 0.06f); }
        panel = 1;
    }
    /* on release, so that holding the two together only quits */
    if (eg.down[EB_SELECT] && eg.down[EB_START]) combo = 1;
    if (!combo && eg.was[EB_SELECT] && !eg.down[EB_SELECT]) start_wave(1);
    if (!combo && eg.was[EB_START] && !eg.down[EB_START]) { screen = SC_PAUSE; menu_sel = 0; if (sv_due >= 0) save_write(); }
    if (!eg.down[EB_SELECT] && !eg.down[EB_START]) combo = 0;
}

int main(void) {
    if (!eg_init("bastion", "Bastion")) return 1;
    if (!eg_load(&sv, sizeof sv) || !save_ok()) { memset(&sv, 0, sizeof sv); sv.version = 1; }
    build_path();
    draw_init();
    reset_run();
#ifdef BASTION_DEMO
    if (getenv("BASTION_SIM")) { demo_sim(atoi(getenv("BASTION_SIM"))); return 0; }
    if (!getenv("BASTION_PLAIN")) demo_board();
#endif
    float acc = 0;
    while (eg_frame()) {
        t_now += eg.dt;
        if (sv_due >= 0 && (sv_due -= eg.dt) < 0) save_write();
        int start = eg_pressed(EB_START), was = screen;
        if (screen == SC_TITLE) {
            int n = title_items();
            menu_move(n);
            if (eg_ok() || start) {
                int id = title_id(menu_sel);
                if (id == M_PLAY) begin(0);
                else if (id == M_NEW) { if (erase_ask) begin(1); else erase_ask = 1; }
                else if (id == M_HELP) { screen = SC_HELP; help_from = SC_TITLE; }
                else eg.running = 0;
            } else if (eg_back()) erase_ask = 0;
        } else if (screen == SC_HELP) {
            if (eg_ok() || eg_back() || start) screen = help_from;
        } else if (screen == SC_PAUSE) {
            menu_move(4);
            if (eg_back() || start) screen = SC_PLAY;
            else if (eg_ok()) {
                if (menu_sel == 0) screen = SC_PLAY;
                else if (menu_sel == 1) { screen = SC_HELP; help_from = SC_PAUSE; }
                else if (menu_sel == 2) { if (sv_due >= 0) save_write(); reset_run(); screen = SC_TITLE; menu_sel = 0; }
                else eg.running = 0;
            }
        } else if (screen == SC_OVER) {
            if (t_now - over_at > 0.8f) {
                if (eg_ok() || start) begin(1);
                else if (eg_back()) { reset_run(); screen = SC_TITLE; menu_sel = 0; }
            }
        } else {
            play_input();
            acc += eg.dt;
            for (int i = 0; i < 12 && acc >= 1 / 120.0f && screen == SC_PLAY; i++) { update(speed_x / 120.0f); acc -= 1 / 120.0f; }
        }
        if (screen != SC_PLAY) acc = 0;
        if (screen != was) { erase_ask = 0; combo = 1; }
#ifdef BASTION_DEMO
        static Uint64 cpu; static int fr; Uint64 c0 = SDL_GetPerformanceCounter();
        draw_all();
        cpu += SDL_GetPerformanceCounter() - c0;
        static Uint32 since; if (!since) since = SDL_GetTicks();
        if (++fr == 180) { Uint32 n = SDL_GetTicks(); fprintf(stderr, "demo: %.1f fps, %.2f ms to draw\n", fr * 1000.0 / (n - since), cpu * 1000.0 / SDL_GetPerformanceFrequency() / fr); cpu = 0; fr = 0; since = n; }
#else
        draw_all();
#endif
        eg_present();
    }
    if (sv_due >= 0) save_write();
    if (sv_thread) SDL_WaitThread(sv_thread, NULL);
    eg_quit();
    return 0;
}
