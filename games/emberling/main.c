/* Emberling for Ember OS: a side-scrolling platformer. A little ember hops
 * across four worlds (a sunny meadow, a crystal cave, a snowy ridge and
 * moonlit ruins) to light the beacon at the end of each road. Eight levels,
 * layered parallax backgrounds, sparks and three ember shards to find in
 * every level, lanterns as checkpoints, and the best time, sparks and shards
 * per level kept in $HOME/.config/ember-games/emberling.sav.
 *
 * Controls: d-pad to move, B or A to jump (hold for higher), hold Y or X to
 * run, DOWN + jump drops through thin ledges, START pauses.
 *
 * Everything is drawn from shapes (no image files). The game runs a fixed
 * 120 steps per second, so it plays the same at any frame rate.
 * Testing: EMB_LEVEL=n starts straight in level n (1-8); EMB_CHECK=1 checks
 * that every level can be finished and that its sparks and shards can be
 * reached, then quits (no screen needed). */
#define EG_IMPL
#include "eg.h"

#define TILE 24
#define ROWS 20
#define CROWS 14                   /* a chunk is the bottom 14 rows of the screen */
#define MAXCOLS 480
#define NLEVELS 8
#define PW 14                      /* the player's box */
#define PH 20
#define STEP (1.0f / 120)

/* how the ember moves, in pixels and seconds */
#define WALK 190.0f
#define RUN 290.0f
#define GACC 1700.0f
#define GDEC 2100.0f
#define AACC 1250.0f
#define ADEC 500.0f
#define JUMPV 540.0f
#define JUMPCUT 190.0f
#define GUP 1450.0f
#define GDOWN 1900.0f
#define MAXFALL 640.0f
#define SPRINGV 860.0f

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static Col mixc(Col a, Col b, float t) { t = clampf(t, 0, 1); return RGBA((Uint8)(a.r + (b.r - a.r) * t), (Uint8)(a.g + (b.g - a.g) * t), (Uint8)(a.b + (b.b - a.b) * t), a.a); }
static Col alpha(Col c, int a) { c.a = (Uint8)(a < 0 ? 0 : a > 255 ? 255 : a); return c; }
static unsigned hsh(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static float hf(unsigned x) { return (hsh(x) & 0xffff) / 65535.0f; }

/* ---------- worlds ---------- */
typedef struct {
    const char *name;
    Col sky0, sky1, far, mid, near, top, body, dark, block, blockhi, plank, glow;
    float fric;                    /* 1 = grippy; the snowy ridge is icy */
    int cave;
} World;
static const World WORLDS[4] = {
    {"Glowmeadow", RGB(108, 168, 232), RGB(255, 218, 172), RGB(150, 164, 210), RGB(104, 158, 112), RGB(62, 118, 76),
     RGB(126, 196, 84), RGB(156, 98, 62), RGB(112, 68, 44), RGB(204, 124, 72), RGB(240, 170, 110), RGB(186, 132, 82), RGB(255, 214, 120), 1, 0},
    {"Hollow Deep", RGB(18, 14, 30), RGB(46, 30, 56), RGB(40, 32, 60), RGB(56, 42, 76), RGB(70, 54, 92),
     RGB(120, 92, 170), RGB(70, 56, 84), RGB(48, 38, 60), RGB(98, 80, 124), RGB(140, 118, 170), RGB(120, 96, 80), RGB(96, 232, 255), 1, 1},
    {"Frostpine Ridge", RGB(62, 72, 142), RGB(250, 168, 172), RGB(138, 128, 178), RGB(92, 102, 152), RGB(40, 62, 84),
     RGB(238, 244, 255), RGB(108, 118, 150), RGB(78, 86, 118), RGB(150, 204, 236), RGB(214, 240, 255), RGB(150, 120, 100), RGB(200, 236, 255), 0.32f, 0},
    {"Starfall Ruins", RGB(10, 12, 40), RGB(54, 42, 96), RGB(38, 38, 78), RGB(52, 48, 94), RGB(70, 62, 112),
     RGB(92, 172, 142), RGB(80, 72, 110), RGB(58, 52, 84), RGB(128, 120, 160), RGB(170, 162, 200), RGB(130, 110, 96), RGB(255, 236, 160), 1, 0},
};

/* ---------- the map: built from chunks ----------
 *  #  ground      =  block       -  thin ledge (jump up through, DOWN + jump to drop)
 *  ^  spikes      x  crumbles    S  spring
 *  o  spark       *  ember shard C  lantern (checkpoint)   E  beacon (the end)
 *  P  start       w  puddle      k  icicle crawler (don't jump on it)
 *  h  drip (hops) f  cloudlet (floats)
 * A chunk's rows sit at the bottom of the screen; rows not given are empty. */
typedef struct { const char *name, *rows; } Chunk;
static const Chunk CHUNKS[] = {
    {"start", ".........o.o....|................|................|..P.............|################|################"},
    {"rest", "..............|......C.......|##############|##############"},
    {"goal", "..................|..................|..........E.......|##################|##################"},
    {"flat", ".....o.o.o......|................|................|..........w.....|################|################"},
    {"step", "........o.......|.......###......|.....o#####o....|....###########.|################|################"},
    {"gap", "......o.o.o.....|................|................|................|######....######|######....######"},
    {"gap2", "......o....o......|..................|..................|........--........|..................|####..........####|####..........####"},
    {"plats", "...........*........|..........---.......|....................|......o.............|.....---.....o......|"
              ".............o......|..o..........o......|.---.....h..........|....................|####################|####################"},
    {"spikes", "....o.....o.......|..................|....===..===......|...^^^^^^^^^^.....|##################|##################"},
    {"spikes2", ".........f............|....o.......o.........|......................|....=.......=.........|"
                "........=.......=.....|.^^^^^^^^^^^^^^^^^^^^.|######################|######################"},
    {"walkers", "..............o.....|....................|.......f............|....................|............===.....|"
                "...w............w...|####################|####################"},
    {"walkers2", ".........o.o.o........|......................|........#######.......|...k....#######...h...|"
                 "######################|######################"},
    {"pillars", "..........*.........|....................|.........---........|....................|....##........##....|"
                "....##..o..o..##....|....##........##....|######...##...######|######...##...######"},
    {"crumble", ".....o.o.o.o.o......|....................|....................|....................|####xxxxxxxxxxxx####|####............####"},
    {"spring", ".............*......|...........=====....|....................|....................|....................|"
               "....................|....................|....................|....................|.......S............|"
               "####################|####################"},
    {"climb", "..............o.....|.........o..........|...........=====....|.....o..............|......===...........|"
              "..===...............|####################|####################"},
    {"islands", ".....o.....o.....o..|....................|...........h........|###...###..###...###|###...###..###...###"},
};
#define NCHUNKS ((int)(sizeof CHUNKS / sizeof CHUNKS[0]))

typedef struct { const char *name; int world; const char *chunks; } LevelDef;
static const LevelDef LEVELS[NLEVELS] = {
    {"First Light", 0, "start flat step gap rest plats flat climb spring islands pillars goal"},
    {"Windy Rise", 0, "start walkers gap spikes plats rest islands climb walkers pillars spring gap goal"},
    {"Crumbling Hollow", 1, "start flat crumble walkers rest spikes plats crumble islands rest pillars spring goal"},
    {"Crystal Drop", 1, "start walkers2 crumble gap2 rest spikes2 plats walkers spring rest crumble pillars goal"},
    {"Snowbound Path", 2, "start flat gap step rest walkers2 plats islands rest spikes pillars spring goal"},
    {"Icicle Climb", 2, "start climb gap2 crumble rest spikes2 walkers2 plats rest islands spring pillars goal"},
    {"Moonlit Steps", 3, "start walkers2 spikes2 rest crumble plats gap2 rest walkers spring pillars islands goal"},
    {"The Last Beacon", 3, "start spikes2 crumble walkers2 rest gap2 plats spikes2 rest islands spring crumble pillars walkers2 goal"},
};

static char map[ROWS][MAXCOLS];
static float crumb[ROWS][MAXCOLS];     /* > 0: shaking for this long */
static float gone[ROWS][MAXCOLS];      /* > 0: fallen, back in this long */
static int LW;                         /* the level's width in tiles */
static int checking;                   /* EMB_CHECK: crumbles never fall */
static const World *W = &WORLDS[0];

typedef struct { char type; float x, y; int taken, bit; } Item;
typedef struct { char type; float x, y, x0, y0, vy, t, dead; int face, alive; } Foe;
typedef struct { float x, y; int lit; } Lantern;
static Item items[400];
static Foe foes[120];
static Lantern lanterns[16];
static int nitems, nfoes, nlanterns, sparks_total, shards_total;
static float start_x, start_y, goal_x, goal_y;

static int is_solid(int c, int r) {
    if (c < 0 || c >= LW) return 1;               /* the ends of the level are walls */
    if (r < 0 || r >= ROWS) return 0;
    char t = map[r][c];
    if (t == 'x') return gone[r][c] <= 0;
    return t == '#' || t == '=' || t == 'S';
}
static int is_ledge(int c, int r) { return c >= 0 && c < LW && r >= 0 && r < ROWS && map[r][c] == '-'; }
static char tile(int c, int r) { return c >= 0 && c < LW && r >= 0 && r < ROWS ? map[r][c] : '.'; }

static const Chunk *find_chunk(const char *n, int len) {
    for (int i = 0; i < NCHUNKS; i++) if ((int)strlen(CHUNKS[i].name) == len && !strncmp(CHUNKS[i].name, n, (size_t)len)) return &CHUNKS[i];
    return NULL;
}

static void build_level(int L) {
    const LevelDef *d = &LEVELS[L];
    W = &WORLDS[d->world];
    memset(map, '.', sizeof map);
    memset(crumb, 0, sizeof crumb);
    memset(gone, 0, sizeof gone);
    LW = 0;
    for (const char *p = d->chunks; *p;) {
        while (*p == ' ') p++;
        int n = 0;
        while (p[n] && p[n] != ' ') n++;
        if (!n) break;
        const Chunk *ch = find_chunk(p, n);
        p += n;
        if (!ch) { fprintf(stderr, "emberling: no chunk %.*s\n", n, p - n); continue; }
        /* rows: '|' between them, the last one at the bottom of the screen */
        const char *rows[CROWS];
        int lens[CROWS], nr = 0, w = 0;
        for (const char *r = ch->rows; *r && nr < CROWS;) {
            int k = 0;
            while (r[k] && r[k] != '|') k++;
            rows[nr] = r; lens[nr] = k;
            if (k > w) w = k;
            nr++;
            r += k;
            if (*r == '|') r++;
        }
        if (LW + w > MAXCOLS) break;
        for (int i = 0; i < nr; i++)
            for (int c = 0; c < lens[i]; c++) map[ROWS - nr + i][LW + c] = rows[i][c];
        LW += w;
    }
    if (W->cave)                       /* a rocky ceiling over the whole cave */
        for (int c = 0; c < LW; c++) {
            int deep = 4 + (hsh((unsigned)c * 31u + 7u) % 3 == 0);
            for (int r = 0; r < deep; r++) map[r][c] = '#';
        }
    /* things that move or get picked up come off the map */
    nitems = nfoes = nlanterns = sparks_total = shards_total = 0;
    goal_x = (LW - 4) * TILE; goal_y = 18 * TILE;
    start_x = 2 * TILE; start_y = 18 * TILE;
    for (int c = 0; c < LW; c++)
        for (int r = 0; r < ROWS; r++) {
            char t = map[r][c];
            float cx = c * TILE + TILE / 2.0f, cy = r * TILE + TILE / 2.0f, feet = (r + 1) * TILE;
            switch (t) {
            case 'P': start_x = cx; start_y = feet; break;
            case 'E': goal_x = cx; goal_y = feet; break;
            case 'C': if (nlanterns < 16) lanterns[nlanterns++] = (Lantern){cx, feet, 0}; break;
            case 'o': case '*':
                if (nitems < 400) {
                    items[nitems] = (Item){t, cx, cy, 0, t == '*' ? shards_total : 0};
                    if (t == '*') shards_total++; else sparks_total++;
                    nitems++;
                }
                break;
            case 'w': case 'k': case 'h': case 'f':
                if (nfoes < 120) foes[nfoes++] = (Foe){t, cx, t == 'f' ? cy : feet, cx, t == 'f' ? cy : feet, 0, hf((unsigned)(c * 7 + r)) * 6, 0, -1, 1};
                break;
            default: continue;
            }
            map[r][c] = '.';
        }
}

/* ---------- the ember's body: one step of movement ---------- */
typedef struct { float x, y, vx, vy; int ground, face, jumping; float coyote, buffer, drop; } Body;
typedef struct { int dir, jump, jump_pressed, run, down; } Pad;
enum { EV_JUMP = 1, EV_LAND = 2, EV_SPRING = 4, EV_HEAD = 8, EV_DROP = 16 };

static int ledge_only_under(const Body *b) {
    int r = (int)floorf((b->y + 1) / TILE), c0 = (int)floorf((b->x - PW / 2.0f) / TILE), c1 = (int)floorf((b->x + PW / 2.0f - 0.01f) / TILE), any = 0;
    for (int c = c0; c <= c1; c++) { if (is_solid(c, r)) return 0; if (is_ledge(c, r)) any = 1; }
    return any;
}

static void resolve_x(Body *b) {
    int r0 = (int)floorf((b->y - PH) / TILE), r1 = (int)floorf((b->y - 0.01f) / TILE);
    if (b->vx > 0) {
        int c = (int)floorf((b->x + PW / 2.0f - 0.01f) / TILE);
        for (int r = r0; r <= r1; r++) if (is_solid(c, r)) { b->x = c * TILE - PW / 2.0f; b->vx = 0; break; }
    } else if (b->vx < 0) {
        int c = (int)floorf((b->x - PW / 2.0f) / TILE);
        for (int r = r0; r <= r1; r++) if (is_solid(c, r)) { b->x = (c + 1) * TILE + PW / 2.0f; b->vx = 0; break; }
    }
}

static int resolve_y(Body *b, float old) {
    int c0 = (int)floorf((b->x - PW / 2.0f) / TILE), c1 = (int)floorf((b->x + PW / 2.0f - 0.01f) / TILE), ev = 0;
    if (b->vy > 0) {
        int r = (int)floorf((b->y - 0.01f) / TILE);
        float top = (float)(r * TILE);
        if (old <= top + 0.01f) {          /* coming down onto row r from above */
            int land = 0, spring = 0;
            for (int c = c0; c <= c1; c++)
                if (is_solid(c, r) || (b->drop <= 0 && is_ledge(c, r))) {
                    land = 1;
                    if (tile(c, r) == 'S') spring = 1;
                    if (!checking && tile(c, r) == 'x' && crumb[r][c] <= 0) crumb[r][c] = 0.001f;
                }
            if (land) {
                b->y = top;
                if (spring) { b->vy = -SPRINGV; b->jumping = 0; ev |= EV_SPRING; }
                else { b->vy = 0; b->ground = 1; }
            }
        }
    } else if (b->vy < 0) {
        int r = (int)floorf((b->y - PH) / TILE);
        float bot = (float)((r + 1) * TILE);
        if (old - PH >= bot - 0.01f)
            for (int c = c0; c <= c1; c++)
                if (is_solid(c, r)) { b->y = bot + PH; b->vy = 0; ev |= EV_HEAD; break; }
    }
    return ev;
}

static int phys_step(Body *b, Pad in, float dt) {
    int ev = 0;
    float fric = W->fric, target = in.dir * (in.run ? RUN : WALK), acc;
    if (b->ground) {
        if (in.dir) acc = b->vx * in.dir < 0 ? GACC * 1.6f * (0.3f + 0.7f * fric) : GACC * (0.45f + 0.55f * fric);
        else acc = GDEC * fric;
    } else acc = in.dir ? AACC : ADEC;
    if (b->vx < target) { b->vx += acc * dt; if (b->vx > target) b->vx = target; }
    else if (b->vx > target) { b->vx -= acc * dt; if (b->vx < target) b->vx = target; }
    if (in.dir) b->face = in.dir;
    /* a jump pressed a moment early, or a moment after running off a ledge, still counts */
    if (in.jump_pressed) b->buffer = 0.12f; else if (b->buffer > 0) b->buffer -= dt;
    if (b->ground) b->coyote = 0.09f; else if (b->coyote > 0) b->coyote -= dt;
    if (b->buffer > 0 && b->coyote > 0) {
        b->buffer = 0; b->coyote = 0;
        if (in.down && b->ground && ledge_only_under(b)) { b->drop = 0.22f; b->ground = 0; ev |= EV_DROP; }
        else { b->vy = -JUMPV; b->ground = 0; b->jumping = 1; ev |= EV_JUMP; }
    }
    if (b->jumping && !in.jump && b->vy < -JUMPCUT) b->vy = -JUMPCUT;    /* let go early: a lower jump */
    if (b->vy >= 0) b->jumping = 0;
    b->vy += (b->vy < 0 ? GUP : GDOWN) * dt;
    if (b->vy > MAXFALL) b->vy = MAXFALL;
    if (b->drop > 0) b->drop -= dt;
    b->x += b->vx * dt;
    resolve_x(b);
    float old = b->y;
    int was = b->ground;
    b->ground = 0;
    b->y += b->vy * dt;
    ev |= resolve_y(b, old);
    if (b->ground && !was) ev |= EV_LAND;
    return ev;
}

static int box_hit(float ax0, float ay0, float ax1, float ay1, float bx0, float by0, float bx1, float by1) {
    return ax0 < bx1 && ax1 > bx0 && ay0 < by1 && ay1 > by0;
}
static int on_spikes(float x, float y) {
    float l = x - PW / 2.0f + 2, r = x + PW / 2.0f - 2, t = y - PH + 2;
    for (int row = (int)floorf(t / TILE); row <= (int)floorf((y - 0.01f) / TILE); row++)
        for (int c = (int)floorf(l / TILE); c <= (int)floorf(r / TILE); c++)
            if (tile(c, row) == '^' && box_hit(l, t, r, y, c * TILE + 3.0f, row * TILE + TILE - 11.0f, c * TILE + TILE - 3.0f, (row + 1) * TILE))
                return 1;
    return 0;
}

/* ---------- saves ---------- */
typedef struct {
    int version, unlocked, music;
    int best_ms[NLEVELS], best_sparks[NLEVELS], shards[NLEVELS], cleared[NLEVELS];
} Save;
static Save sv = {1, 1, 1, {0}, {0}, {0}, {0}};

/* ---------- particles ---------- */
typedef struct { float x, y, vx, vy, life, max, size, grav; Col c; } Part;
static Part parts[320];
static void puff(float x, float y, int n, Col c, float spd, float size, float grav, float life) {
    for (int k = 0; k < n; k++) {
        int best = 0;
        for (int i = 0; i < 320; i++) { if (parts[i].life <= 0) { best = i; break; } if (parts[i].life < parts[best].life) best = i; }
        float a = eg_rand() * 6.2831853f, s = spd * (0.35f + 0.65f * eg_rand());
        parts[best] = (Part){x, y, cosf(a) * s, sinf(a) * s - spd * 0.3f, life * (0.6f + 0.4f * eg_rand()), life, size * (0.6f + 0.6f * eg_rand()), grav, c};
    }
}

/* ---------- the game ---------- */
enum { SCR_TITLE, SCR_SELECT, SCR_PLAY, SCR_PAUSE, SCR_CLEAR };
static int screen = SCR_TITLE, menu_sel, pause_sel, sel_level, reset_armed, cover;
static Body pl;
static int cur, hearts, deaths, sparks_got, shard_mask, cp, new_best, all_done;
static float t_now, cam_x, look, invuln, level_time, dying, clear_t, intro_t, land_sq, acc_t, hurt_flash, spring_t, cam_shake;

static void spawn_player(void) {
    memset(&pl, 0, sizeof pl);
    pl.x = cp >= 0 ? lanterns[cp].x : start_x;
    pl.y = cp >= 0 ? lanterns[cp].y : start_y;
    pl.face = 1;
    hearts = 3;
    invuln = cp >= 0 ? 1.0f : 0;
    look = 50;
    cam_x = clampf(pl.x - eg.w * 0.42f + look, 0, (float)(LW * TILE - eg.w));
}

static void start_level(int L) {
    cur = L;
    build_level(L);
    cp = -1; deaths = 0; sparks_got = 0; shard_mask = 0; level_time = 0; dying = 0; new_best = 0; acc_t = 0;
    memset(parts, 0, sizeof parts);
    spawn_player();
    intro_t = 2.4f;
    screen = SCR_PLAY;
    fprintf(stderr, "emberling: level %d (%s), %d tiles wide, %d sparks, %d shards\n", L + 1, LEVELS[L].name, LW, sparks_total, shards_total);
}

static void die(void) {
    if (dying > 0) return;
    dying = 1.1f;
    deaths++;
    puff(pl.x, pl.y - 10, 26, C_ORANGE, 220, 4, 300, 0.9f);
    puff(pl.x, pl.y - 10, 12, C_GOLD, 140, 3, 200, 0.7f);
    eg_tone(300, 0.5f, EW_TRI, 0.22f, -500);
    eg_tone_at(0.08f, 120, 0.4f, EW_NOISE, 0.08f, 0);
    eg_rumble(0.8f, 0.5f, 250);
    fprintf(stderr, "emberling: lost a life at x %d (deaths %d)\n", (int)pl.x / TILE, deaths);
}

static void hurt(float from_x) {
    if (invuln > 0 || dying > 0) return;
    hearts--;
    invuln = 1.3f;
    hurt_flash = 0.25f;
    pl.vx = pl.x < from_x ? -220.0f : 220.0f;
    pl.vy = -330; pl.jumping = 0; pl.ground = 0;
    eg_tone(200, 0.22f, EW_SAW, 0.2f, -260);
    eg_rumble(0.6f, 0.3f, 160);
    puff(pl.x, pl.y - 10, 8, C_RED, 120, 3, 300, 0.4f);
    if (hearts <= 0) die();
}

static void win_level(void) {
    screen = SCR_CLEAR;
    clear_t = 0;
    int ms = (int)(level_time * 1000);
    new_best = !sv.best_ms[cur] || ms < sv.best_ms[cur];
    if (new_best) sv.best_ms[cur] = ms;
    if (sparks_got > sv.best_sparks[cur]) sv.best_sparks[cur] = sparks_got;
    sv.shards[cur] |= shard_mask;
    sv.cleared[cur] = 1;
    if (sv.unlocked < cur + 2 && cur + 1 < NLEVELS) sv.unlocked = cur + 2;
    all_done = 1;
    for (int i = 0; i < NLEVELS; i++) if (!sv.cleared[i]) all_done = 0;
    eg_save(&sv, sizeof sv);
    float n[6] = {523, 659, 784, 1047, 784, 1047};
    for (int k = 0; k < 6; k++) eg_tone_at(k * 0.11f, n[k], k == 5 ? 0.5f : 0.14f, EW_SQUARE, 0.16f, 0);
    eg_rumble(0.4f, 0.6f, 300);
    puff(goal_x, goal_y - 60, 40, C_GOLD, 260, 4, 120, 1.4f);
    fprintf(stderr, "emberling: level %d cleared in %.2f s, sparks %d/%d, shards %d, deaths %d%s\n", cur + 1, level_time, sparks_got,
            sparks_total, __builtin_popcount((unsigned)shard_mask), deaths, new_best ? " (new best time)" : "");
}

static void foe_box(const Foe *f, float *l, float *t, float *r, float *b) {
    float w = f->type == 'f' ? 26 : f->type == 'h' ? 16 : 22, h = f->type == 'h' ? 18 : 16;
    *l = f->x - w / 2; *r = f->x + w / 2;
    if (f->type == 'f') { *t = f->y - h / 2; *b = f->y + h / 2; }
    else { *t = f->y - h; *b = f->y; }
}

static void update_foes(float dt) {
    for (int i = 0; i < nfoes; i++) {
        Foe *f = &foes[i];
        if (!f->alive) { if (f->dead > 0) f->dead -= dt; continue; }
        f->t += dt;
        if (f->type == 'w' || f->type == 'k') {
            float sp = f->type == 'k' ? 34 : 46, nx = f->x + f->face * sp * dt, front = nx + f->face * 11;
            int c = (int)floorf(front / TILE), r = (int)floorf((f->y - 1) / TILE);
            if (is_solid(c, r) || !(is_solid(c, r + 1) || is_ledge(c, r + 1))) f->face = -f->face;
            else f->x = nx;
        } else if (f->type == 'h') {
            f->face = pl.x < f->x ? -1 : 1;
            if (f->y >= f->y0 && f->t > 1.4f) { f->vy = -440; f->t = 0; if (fabsf(pl.x - f->x) < eg.w) eg_tone(500, 0.08f, EW_SINE, 0.05f, 700); }
            f->vy += 1500 * dt;
            f->y += f->vy * dt;
            if (f->y >= f->y0) { f->y = f->y0; f->vy = 0; }
        } else if (f->type == 'f') {
            f->x = f->x0 + sinf(f->t * 0.8f) * 64;
            f->y = f->y0 + sinf(f->t * 2.4f) * 8;
            f->face = cosf(f->t * 0.8f) > 0 ? 1 : -1;
        }
    }
}

static void player_vs_world(float prev_y) {
    float l = pl.x - PW / 2.0f, r = pl.x + PW / 2.0f, t = pl.y - PH, b = pl.y;
    for (int i = 0; i < nitems; i++) {
        Item *it = &items[i];
        if (it->taken) continue;
        float s = it->type == '*' ? 11 : 8;
        if (!box_hit(l, t, r, b, it->x - s, it->y - s, it->x + s, it->y + s)) continue;
        it->taken = 1;
        if (it->type == '*') {
            shard_mask |= 1 << it->bit;
            float n[4] = {784, 988, 1175, 1568};
            for (int k = 0; k < 4; k++) eg_tone_at(k * 0.06f, n[k], 0.12f, EW_TRI, 0.2f, 0);
            puff(it->x, it->y, 18, C_GOLD, 180, 3, 0, 0.7f);
            eg_rumble(0.2f, 0.5f, 80);
        } else {
            sparks_got++;
            eg_tone(1320 + (sparks_got % 5) * 90, 0.07f, EW_SINE, 0.13f, 400);
            puff(it->x, it->y, 5, C_GOLD, 90, 2, 0, 0.35f);
        }
    }
    for (int i = 0; i < nfoes; i++) {
        Foe *f = &foes[i];
        if (!f->alive) continue;
        float fl, ft, fr, fb;
        foe_box(f, &fl, &ft, &fr, &fb);
        if (!box_hit(l + 1, t + 2, r - 1, b, fl, ft, fr, fb)) continue;
        if (pl.vy > 0 && prev_y <= ft + 8 && f->type != 'k') {          /* landed on it */
            f->alive = 0; f->dead = 0.45f;
            int held = eg_held(EB_A) || eg_held(EB_B);
            pl.vy = held ? -JUMPV * 0.95f : -360;
            pl.jumping = held;
            eg_tone(260, 0.12f, EW_SQUARE, 0.18f, -700);
            eg_tone_at(0.02f, 900, 0.05f, EW_NOISE, 0.08f, 0);
            eg_rumble(0.3f, 0.2f, 60);
            puff(f->x, (ft + fb) / 2, 12, f->type == 'f' ? RGB(220, 226, 240) : RGB(120, 180, 255), 150, 3, 200, 0.5f);
        } else hurt(f->x);
    }
    if (on_spikes(pl.x, pl.y)) hurt(pl.x - pl.face * 10);
    for (int i = 0; i < nlanterns; i++) {
        Lantern *ln = &lanterns[i];
        if (ln->lit || !box_hit(l, t, r, b, ln->x - 12, ln->y - 50, ln->x + 12, ln->y)) continue;
        ln->lit = 1; cp = i;
        hearts = 3;
        eg_tone(660, 0.12f, EW_TRI, 0.18f, 0);
        eg_tone_at(0.1f, 990, 0.25f, EW_TRI, 0.18f, 0);
        puff(ln->x, ln->y - 40, 16, C_GOLD, 130, 3, -60, 0.8f);
        fprintf(stderr, "emberling: lantern %d lit\n", i + 1);
    }
    if (box_hit(l, t, r, b, goal_x - 22, goal_y - 64, goal_x + 22, goal_y)) win_level();
}

static void update_crumbles(float dt) {
    int c0 = (int)(cam_x / TILE) - 4, c1 = c0 + eg.w / TILE + 9;
    if (c0 < 0) c0 = 0;
    if (c1 > LW) c1 = LW;
    for (int r = 0; r < ROWS; r++)
        for (int c = 0; c < LW; c++) {
            if (crumb[r][c] > 0 && (crumb[r][c] += dt) > 0.45f) {
                crumb[r][c] = 0; gone[r][c] = 3.0f;
                if (c >= c0 && c < c1) {
                    puff(c * TILE + 12.0f, r * TILE + 12.0f, 8, W->body, 90, 4, 700, 0.6f);
                    eg_tone(140, 0.15f, EW_NOISE, 0.08f, 0);
                }
            } else if (gone[r][c] > 0 && (gone[r][c] -= dt) <= 0) {
                /* back, unless the ember is standing in its place */
                if (box_hit(pl.x - PW / 2.0f, pl.y - PH, pl.x + PW / 2.0f, pl.y, c * TILE, r * TILE, (c + 1) * TILE, (r + 1) * TILE)) gone[r][c] = 0.2f;
            }
        }
}

/* ---------- music: a short loop per world on the synthesiser ---------- */
#define R_ -99
static const signed char MEL[4][32] = {
    {0, R_, 4, 7, 9, R_, 7, 4, 2, R_, 4, R_, 0, R_, R_, R_, 4, R_, 7, 9, 12, R_, 9, 7, 9, R_, 7, 4, 2, R_, R_, R_},
    {0, R_, R_, 7, R_, R_, 5, R_, 3, R_, R_, R_, 0, R_, R_, R_, 10, R_, R_, 7, R_, R_, 5, R_, 7, R_, R_, R_, R_, R_, R_, R_},
    {12, R_, 9, R_, 7, R_, 9, R_, 12, R_, 14, R_, 16, R_, R_, R_, 14, R_, 12, R_, 9, R_, 7, R_, 9, R_, 12, R_, 9, R_, R_, R_},
    {0, 3, 7, R_, 10, R_, 7, R_, 5, 3, 0, R_, 3, R_, R_, R_, 0, 3, 7, R_, 12, R_, 10, R_, 7, 5, 3, R_, 0, R_, R_, R_},
};
static const signed char BASS[4][8] = {{0, 0, 5, 5, 7, 7, 0, 0}, {0, 0, -2, -2, -4, -4, -5, -5}, {0, 0, -3, -3, -5, -5, -7, -7}, {0, 0, -4, -4, -2, -2, -7, -7}};
static const float ROOT[4] = {261.6f, 220.0f, 293.7f, 246.9f};
static const float TEMPO[4] = {0.15f, 0.2f, 0.17f, 0.16f};
static float mus_t;
static int mus_step;
static void music(float dt, int world) {
    if (!sv.music) return;
    mus_t -= dt;
    while (mus_t <= 0) {
        mus_t += TEMPO[world];
        int s = mus_step++ % 32, n = MEL[world][s];
        float root = ROOT[world];
        if (n != R_) eg_tone(root * powf(2, n / 12.0f), TEMPO[world] * 0.9f, world == 2 ? EW_SINE : EW_TRI, 0.045f, 0);
        if (s % 4 == 0) eg_tone(root * 0.5f * powf(2, BASS[world][s / 4] / 12.0f), TEMPO[world] * 3.5f, EW_SINE, 0.07f, 0);
    }
}

/* ---------- drawing ---------- */
static void tri(float x1, float y1, float x2, float y2, float x3, float y3, Col c) {
    SDL_Color sc = {c.r, c.g, c.b, c.a};
    SDL_Vertex v[3] = {{{x1, y1}, sc, {0, 0}}, {{x2, y2}, sc, {0, 0}}, {{x3, y3}, sc, {0, 0}}};
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(eg.ren, NULL, v, 3, NULL, 0);
}
static void grad(float x, float y, float w, float h, Col top, Col bot) {
    SDL_Color a = {top.r, top.g, top.b, top.a}, b = {bot.r, bot.g, bot.b, bot.a};
    SDL_Vertex v[4] = {{{x, y}, a, {0, 0}}, {{x + w, y}, a, {0, 0}}, {{x + w, y + h}, b, {0, 0}}, {{x, y + h}, b, {0, 0}}};
    int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(eg.ren, NULL, v, 4, idx, 6);
}
/* a soft light: bright in the middle, fading to nothing, added onto what is under it */
static void glow(float cx, float cy, float r, Col c, int a) {
    enum { N = 28 };
    SDL_Vertex v[N + 1];
    int idx[N * 3];
    SDL_Color mid = {c.r, c.g, c.b, (Uint8)(a < 0 ? 0 : a > 255 ? 255 : a)}, rim = {c.r, c.g, c.b, 0};
    v[0] = (SDL_Vertex){{cx, cy}, mid, {0, 0}};
    for (int i = 0; i < N; i++) {
        float t = i * 6.2831853f / N;
        v[i + 1] = (SDL_Vertex){{cx + cosf(t) * r, cy + sinf(t) * r}, rim, {0, 0}};
        idx[i * 3] = 0; idx[i * 3 + 1] = i + 1; idx[i * 3 + 2] = (i + 1) % N + 1;
    }
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_ADD);
    SDL_RenderGeometry(eg.ren, NULL, v, N + 1, idx, N * 3);
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
}
static float peak(float x) { x = fmodf(x + 100000, 1); return 1 - fabsf(x * 2 - 1); }

/* the height of each background layer at a point of that layer */
static float layer_h(int kind, float x) {
    switch (kind) {
    case 0: return 150 + 38 * sinf(x * 0.0042f + 1) + 24 * sinf(x * 0.011f + 2) + 12 * sinf(x * 0.029f);           /* meadow mountains */
    case 1: return 100 + 22 * sinf(x * 0.0075f + 0.5f) + 12 * sinf(x * 0.019f + 1.3f);                              /* meadow hills */
    case 2: return 70 + 90 * peak(x * 0.006f) * (0.6f + 0.4f * sinf(x * 0.0021f)) + 20 * peak(x * 0.023f);          /* cave rock (both ways) */
    case 3: return 40 + 60 * peak(x * 0.011f + 0.3f) * (0.5f + 0.5f * sinf(x * 0.004f + 2)) + 14 * peak(x * 0.04f);
    case 4: return 120 + 130 * peak(x * 0.0035f) * (0.55f + 0.45f * sinf(x * 0.0017f + 1)) + 30 * peak(x * 0.013f); /* snowy peaks */
    case 5: return 92 + 26 * sinf(x * 0.008f + 2) + 14 * sinf(x * 0.021f);                                            /* ridge hills */
    case 6: return 120 + 50 * sinf(x * 0.003f + 4) + 30 * sinf(x * 0.009f + 1) + 18 * peak(x * 0.02f);               /* night mountains */
    default: {                                                                                                         /* ruined towers */
        float b = floorf(x / 46);
        unsigned k = hsh((unsigned)(int)b + 99u);
        return (k & 1) ? 150 + (k >> 8) % 110 : 60 + (k >> 8) % 40;
    }
    }
}

static void silhouette(float par, int kind, Col c, int from_top, float lift) {
    enum { SP = 12, MAXN = 84 };
    SDL_Vertex v[MAXN * 2];
    int idx[(MAXN - 1) * 6], n = 0;
    float off = cam_x * par, base = floorf(off / SP) * SP;
    SDL_Color sc = {c.r, c.g, c.b, c.a};
    for (int i = 0; i < MAXN; i++) {
        float wx = base + i * SP, sx = wx - off;
        float h = layer_h(kind, wx) + lift;
        v[i * 2] = (SDL_Vertex){{sx, from_top ? h : eg.h - h}, sc, {0, 0}};
        v[i * 2 + 1] = (SDL_Vertex){{sx, from_top ? 0 : (float)eg.h}, sc, {0, 0}};
        n = i + 1;
        if (sx > eg.w) break;
    }
    int k = 0;
    for (int i = 0; i + 1 < n; i++) {
        int q[6] = {i * 2, i * 2 + 1, i * 2 + 3, i * 2, i * 2 + 3, i * 2 + 2};
        memcpy(&idx[k], q, sizeof q);
        k += 6;
    }
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(eg.ren, NULL, v, n * 2, idx, k);
}

static void draw_near(int world) {
    float par = 0.55f, off = cam_x * par, sp = world == 2 ? 70 : world == 1 ? 90 : 120;
    int k0 = (int)floorf(off / sp) - 1, k1 = (int)floorf((off + eg.w) / sp) + 1;
    float ground = eg.h - 54;
    for (int k = k0; k <= k1; k++) {
        float j = hf((unsigned)k * 13u + (unsigned)world), x = k * sp + j * sp * 0.6f - off, s = 0.7f + 0.6f * hf((unsigned)k * 7u + 3u);
        if (world == 0) {
            Col leaf = hsh((unsigned)k) % 4 == 0 ? RGB(206, 128, 62) : W->near;
            eg_rect((int)(x - 4 * s), (int)(ground - 44 * s), (int)(8 * s), (int)(46 * s), RGB(84, 62, 52));
            eg_circle(x, ground - 60 * s, 26 * s, leaf);
            eg_circle(x - 17 * s, ground - 44 * s, 18 * s, mixc(leaf, RGB(0, 0, 0), 0.12f));
            eg_circle(x + 17 * s, ground - 46 * s, 20 * s, mixc(leaf, RGB(255, 255, 255), 0.06f));
        } else if (world == 1) {
            Col cry = hsh((unsigned)k * 5u) % 3 == 0 ? RGB(190, 120, 255) : W->glow;
            float gl = 0.6f + 0.4f * sinf(t_now * 1.7f + k);
            glow(x, ground - 24 * s, 48 * s, cry, (int)(70 * gl));
            tri(x - 8 * s, ground, x + 8 * s, ground, x + 2 * s, ground - 56 * s, alpha(cry, 190));
            tri(x - 16 * s, ground, x - 4 * s, ground, x - 14 * s, ground - 32 * s, alpha(cry, 150));
            tri(x + 4 * s, ground, x + 18 * s, ground, x + 16 * s, ground - 38 * s, alpha(cry, 160));
            tri(x - 30 * s, 0, x - 18 * s, 0, x - 24 * s, 70 * s + 30 * j, W->near);       /* a stalactite */
        } else if (world == 2) {
            Col p = W->near;
            float h = 60 * s;
            eg_rect((int)(x - 3), (int)(ground - 10), 6, 12, RGB(60, 48, 52));
            for (int t = 0; t < 3; t++) {
                float yb = ground - 6 - t * h * 0.28f, w = (22 - t * 5) * s;
                tri(x - w, yb, x + w, yb, x, yb - h * 0.45f, p);
                tri(x - w * 0.45f, yb - h * 0.25f, x + w * 0.45f, yb - h * 0.25f, x, yb - h * 0.45f, RGB(226, 236, 250));
            }
        } else {
            Col c = W->near;
            float h = (50 + 70 * j) * s, w = 18 * s;
            eg_rect((int)(x - w / 2), (int)(ground - h), (int)w, (int)h + 4, c);
            eg_rect((int)(x - w / 2 - 4), (int)(ground - h - 6), (int)w + 8, 7, mixc(c, RGB(255, 255, 255), 0.1f));
            tri(x - w / 2, ground - h - 6, x + w / 2, ground - h - 6, x - w / 4, ground - h - 6 - 14 * j, c);
            for (int y = (int)(ground - h + 10); y < ground; y += 16) eg_rect((int)(x - w / 2 + 3), y, 2, 10, mixc(c, RGB(0, 0, 0), 0.25f));
        }
    }
}

static void draw_sky(int world) {
    grad(0, 0, (float)eg.w, (float)eg.h, W->sky0, W->sky1);
    if (world == 0) {                                    /* the sun */
        float sx = eg.w * 0.78f - cam_x * 0.02f, sy = 92;
        eg_circle(sx, sy, 80, RGBA(255, 240, 200, 26));
        eg_circle(sx, sy, 54, RGBA(255, 240, 200, 40));
        eg_circle(sx, sy, 34, RGB(255, 238, 176));
    } else if (world == 2) {                             /* a low evening sun */
        float sx = eg.w * 0.3f - cam_x * 0.02f, sy = 250;
        eg_circle(sx, sy, 90, RGBA(255, 210, 190, 30));
        eg_circle(sx, sy, 44, RGB(255, 214, 186));
    } else if (world == 3) {                             /* stars and the moon */
        for (int i = 0; i < 90; i++) {
            float x = fmodf(hf((unsigned)i * 3u) * (eg.w + 200) - cam_x * 0.03f + 100000, (float)eg.w + 40) - 20, y = hf((unsigned)i * 5u + 1u) * 300;
            float tw = 0.5f + 0.5f * sinf(t_now * (1 + hf((unsigned)i)) * 3 + i);
            int s = i % 7 == 0 ? 3 : 2;
            eg_rect((int)x, (int)y, s, s, RGBA(255, 255, 240, (int)(110 + 140 * tw)));
        }
        float mx = eg.w * 0.72f - cam_x * 0.015f, my = 84;
        eg_circle(mx, my, 70, RGBA(220, 220, 255, 22));
        eg_circle(mx, my, 30, RGB(236, 236, 250));
        eg_circle(mx - 9, my - 6, 6, RGB(214, 214, 232));
        eg_circle(mx + 8, my + 9, 4, RGB(214, 214, 232));
    }
    switch (world) {
    case 0:
        silhouette(0.12f, 0, W->far, 0, 0);
        silhouette(0.3f, 1, W->mid, 0, 0);
        break;
    case 1:
        silhouette(0.12f, 2, W->far, 0, 30);
        silhouette(0.12f, 2, W->far, 1, -10);
        silhouette(0.3f, 3, W->mid, 0, 30);
        silhouette(0.3f, 3, W->mid, 1, 40);
        break;
    case 2:
        silhouette(0.1f, 4, RGB(236, 232, 248), 0, 0);  /* snow on the peaks: the same ridge, lower and darker */
        silhouette(0.1f, 4, W->far, 0, -16);
        silhouette(0.3f, 5, W->mid, 0, 0);
        break;
    default:
        silhouette(0.1f, 6, W->far, 0, 0);
        {   /* lit windows in the far ruins */
            silhouette(0.25f, 7, W->mid, 0, 0);
            float off = cam_x * 0.25f;
            for (int b = (int)floorf(off / 46); b * 46 < off + eg.w; b++) {
                float h = layer_h(7, b * 46.0f + 1);
                if (h < 140) continue;
                unsigned k = hsh((unsigned)b * 17u);
                for (int w = 0; w < 4; w++)
                    if ((k >> w) & 1) eg_rect((int)(b * 46 - off + 12 + (w & 1) * 14), (int)(eg.h - h + 20 + (w / 2) * 26), 6, 9, RGBA(255, 220, 140, 150));
            }
        }
    }
    draw_near(world);
}

static void draw_weather(int world) {
    float W2 = (float)eg.w + 40, H2 = (float)eg.h + 40;
    int n = world == 2 ? 70 : 34;
    for (int i = 0; i < n; i++) {
        float a = hf((unsigned)i * 11u + 5u), b = hf((unsigned)i * 23u + 9u), sp = 0.6f + 0.8f * hf((unsigned)i * 31u);
        float x, y;
        if (world == 2) {                       /* snow */
            x = fmodf(a * W2 - cam_x * 1.15f * sp + sinf(t_now * 1.3f + i) * 14 + t_now * -12 * sp + 100000, W2) - 20;
            y = fmodf(b * H2 + t_now * 46 * sp, H2) - 20;
            eg_rect((int)x, (int)y, sp > 1.1f ? 3 : 2, sp > 1.1f ? 3 : 2, RGBA(255, 255, 255, 200));
        } else if (world == 1) {                /* glowing spores drifting up */
            x = fmodf(a * W2 - cam_x * 1.1f + sinf(t_now * 0.9f + i) * 20 + 100000, W2) - 20;
            y = H2 - fmodf(b * H2 + t_now * 18 * sp, H2) - 20;
            glow(x, y, 9, W->glow, 120);
            eg_rect((int)x - 1, (int)y - 1, 2, 2, alpha(W->glow, 200));
        } else if (world == 3) {                /* fireflies */
            x = fmodf(a * W2 - cam_x * 1.1f + sinf(t_now * 0.7f + i * 2) * 30 + 100000, W2) - 20;
            y = 140 + b * 280 + sinf(t_now * 1.1f + i) * 18;
            float on = 0.5f + 0.5f * sinf(t_now * 2.3f + i * 1.7f);
            glow(x, y, 10, RGB(200, 255, 120), (int)(170 * on));
            eg_rect((int)x - 1, (int)y - 1, 3, 3, RGBA(230, 255, 160, (int)(240 * on)));
        } else {                                /* floating pollen */
            x = fmodf(a * W2 - cam_x * 1.12f + t_now * 14 * sp + 100000, W2) - 20;
            y = fmodf(b * H2 + sinf(t_now * 0.8f + i) * 20 + t_now * 6 + 100000, H2) - 20;
            eg_rect((int)x, (int)y, 2, 2, RGBA(255, 246, 200, 170));
        }
    }
}

static void draw_tiles(void) {
    int ox = (int)floorf(cam_x), c0 = ox / TILE - 1, c1 = (ox + eg.w) / TILE + 1;
    if (c0 < 0) c0 = 0;
    if (c1 >= LW) c1 = LW - 1;
    for (int c = c0; c <= c1; c++) {
        int x = c * TILE - ox;
        for (int r = 0; r < ROWS; r++) {
            char t = map[r][c];
            int y = r * TILE;
            unsigned h = hsh((unsigned)(c * 131 + r * 7));
            if (t == '#') {
                int r2 = r;          /* one rectangle for a run of ground */
                while (r2 + 1 < ROWS && map[r2 + 1][c] == '#') r2++;
                eg_rect(x, y, TILE, (r2 - r + 1) * TILE, W->body);
                for (int k = r; k <= r2; k++) {
                    unsigned hk = hsh((unsigned)(c * 131 + k * 7));
                    eg_rect(x + (int)(hk % 16) + 2, k * TILE + (int)((hk >> 5) % 16) + 3, 4, 3, W->dark);
                    if (tile(c - 1, k) != '#' && !is_solid(c - 1, k)) eg_rect(x, k * TILE, 3, TILE, W->dark);
                    if (tile(c + 1, k) != '#' && !is_solid(c + 1, k)) eg_rect(x + TILE - 3, k * TILE, 3, TILE, W->dark);
                }
                if (r == 0 || !is_solid(c, r - 1)) {           /* grass, moss or snow on top */
                    eg_rect(x, y, TILE, 7, W->top);
                    eg_rect(x, y + 7, TILE, 2, mixc(W->top, RGB(0, 0, 0), 0.3f));
                    if (h & 1) eg_rect(x + (int)((h >> 3) % 18) + 2, y - 3, 3, 3, W->top);
                    if (h & 2) eg_rect(x + (int)((h >> 7) % 18) + 2, y - 2, 2, 2, W->top);
                }
                if (r2 + 1 < ROWS && !is_solid(c, r2 + 1) && W->cave) {      /* drips under the ceiling */
                    unsigned hb = hsh((unsigned)(c * 77 + r2));
                    if (hb % 3 == 0) tri(x + 4.0f + hb % 10, (r2 + 1.0f) * TILE, x + 12.0f + hb % 10, (r2 + 1.0f) * TILE, x + 8.0f + hb % 10, (r2 + 1.0f) * TILE + 10 + hb % 12, W->dark);
                }
                r = r2;
            } else if (t == '=') {
                eg_rect(x, y, TILE, TILE, W->block);
                eg_rect(x, y, TILE, 3, W->blockhi);
                eg_rect(x, y, 3, TILE, W->blockhi);
                eg_rect(x, y + TILE - 3, TILE, 3, mixc(W->block, RGB(0, 0, 0), 0.35f));
                eg_rect(x + TILE - 3, y, 3, TILE, mixc(W->block, RGB(0, 0, 0), 0.35f));
                eg_rect(x + 8, y + 8, 8, 8, mixc(W->block, RGB(255, 255, 255), 0.12f));
            } else if (t == '-') {
                eg_rect(x, y, TILE, 7, W->plank);
                eg_rect(x, y, TILE, 2, mixc(W->plank, RGB(255, 255, 255), 0.25f));
                eg_rect(x, y + 7, TILE, 2, mixc(W->plank, RGB(0, 0, 0), 0.4f));
                if (tile(c - 1, r) != '-') eg_rect(x + 2, y + 9, 3, 8, mixc(W->plank, RGB(0, 0, 0), 0.3f));
                if (tile(c + 1, r) != '-') eg_rect(x + TILE - 5, y + 9, 3, 8, mixc(W->plank, RGB(0, 0, 0), 0.3f));
            } else if (t == '^') {
                Col s = RGB(226, 228, 236), d = RGB(140, 144, 160);
                for (int k = 0; k < 3; k++) {
                    float bx = x + 1 + k * 7.5f;
                    tri(bx, y + TILE, bx + 7.5f, y + TILE, bx + 3.75f, y + TILE - 12.0f, d);
                    tri(bx + 1, y + TILE, bx + 3.75f, y + TILE, bx + 3.75f, y + TILE - 11.0f, s);
                }
            } else if (t == 'x') {
                if (gone[r][c] > 0) {
                    if (gone[r][c] < 0.6f) eg_frame_round(x + 2, y + 2, TILE - 4, TILE - 4, 3, 1, alpha(W->blockhi, 120));
                    continue;
                }
                int sx = crumb[r][c] > 0 ? (int)(sinf(t_now * 70 + c) * 2) : 0;
                eg_rect(x + sx, y, TILE, TILE, mixc(W->body, W->block, 0.5f));
                eg_rect(x + sx, y, TILE, 3, W->blockhi);
                eg_line(x + sx + 5.0f, y + 4.0f, x + sx + 11.0f, y + 13.0f, 2, W->dark);
                eg_line(x + sx + 11.0f, y + 13.0f, x + sx + 18.0f, y + 9.0f, 2, W->dark);
                eg_line(x + sx + 11.0f, y + 13.0f, x + sx + 9.0f, y + 21.0f, 2, W->dark);
            } else if (t == 'S') {
                float sq = spring_t > 0 && fabsf(pl.x - (c * TILE + 12)) < 20 ? spring_t * 20 : 0;
                eg_rect(x + 2, y + 16, TILE - 4, 8, RGB(90, 90, 110));
                for (int k = 0; k < 3; k++) eg_line(x + 5.0f, y + 15 - k * (4 - sq * 0.3f), x + TILE - 5.0f, y + 13 - k * (4 - sq * 0.3f), 2, RGB(200, 200, 216));
                eg_round(x + 1, (int)(y + sq), TILE - 2, 6, 3, C_RED);
                eg_rect(x + 4, (int)(y + sq + 1), TILE - 8, 2, RGB(255, 140, 110));
            }
        }
    }
}

static void draw_spark(float x, float y, float t, float s) {
    float r = (5 + sinf(t * 5) * 1.2f) * s;
    glow(x, y, 14 * s, RGB(255, 190, 90), 150);
    eg_line(x - r - 1, y, x + r + 1, y, 4.4f * s, RGB(214, 110, 30));
    eg_line(x, y - r - 1, x, y + r + 1, 4.4f * s, RGB(214, 110, 30));
    eg_line(x - r, y, x + r, y, 2.4f * s, C_GOLD);
    eg_line(x, y - r, x, y + r, 2.4f * s, C_GOLD);
    eg_circle(x, y, 2.4f * s, RGB(255, 246, 210));
}
static void draw_shard(float x, float y, float t) {
    float b = sinf(t * 2.6f) * 3;
    y += b;
    glow(x, y, 26, RGB(255, 130, 50), 150 + (int)(40 * sinf(t * 4)));
    tri(x, y - 12, x + 8, y, x, y + 12, C_ORANGE);
    tri(x, y - 12, x - 8, y, x, y + 12, RGB(255, 160, 80));
    tri(x, y - 12, x - 8, y, x - 2, y - 1, RGB(255, 226, 170));
    eg_rect((int)x - 1, (int)y - 8, 2, 4, RGB(255, 250, 230));
}

/* the emberling: a round little flame with eyes */
static void draw_ember(float x, float y, int face, float t, float sx, float sy, int a, float scale) {
    float s = scale;
    glow(x, y - 12 * s * sy, 34 * s, RGB(255, 120, 40), a * 110 / 255);
    float flick = sinf(t * 13) * 1.6f + sinf(t * 21) * 1.0f;
    Col o = alpha(C_ORANGE, a), g = alpha(C_GOLD, a), cr = alpha(RGB(255, 244, 214), a);
    tri(x - 8.6f * s * sx, y - 11 * s * sy, x + 8.6f * s * sx, y - 11 * s * sy, x - face * 4 * s + flick, y - 29 * s * sy, o);
    eg_circle(x, y - 9 * s * sy, 9.2f * s * sx, o);
    tri(x - 4.5f * s * sx, y - 10 * s * sy, x + 4.5f * s * sx, y - 10 * s * sy, x - face * 2 * s + flick * 0.6f, y - 21 * s * sy, g);
    eg_circle(x, y - 8 * s * sy, 5.4f * s * sx, g);
    eg_circle(x - face * 1.0f, y - 7 * s * sy, 2.6f * s, cr);
    int blink = fmodf(t + 0.3f, 3.4f) < 0.12f;
    Col e = alpha(RGB(50, 26, 20), a);
    float ex = x + face * 2.5f * s, ey = y - 12 * s * sy;
    eg_rect((int)(ex - 4 * s), (int)(ey - (blink ? 0 : 2 * s)), (int)(2.4f * s + 0.5f), blink ? 1 : (int)(4.5f * s), e);
    eg_rect((int)(ex + 2 * s), (int)(ey - (blink ? 0 : 2 * s)), (int)(2.4f * s + 0.5f), blink ? 1 : (int)(4.5f * s), e);
}

static void draw_foe(const Foe *f, float x, float y) {
    if (!f->alive) {
        if (f->dead <= 0) return;
        float k = f->dead / 0.45f;
        eg_round((int)(x - 12), (int)(y - 4 * k - (f->type == 'f' ? -4 : 0)), 24, (int)(4 * k) + 2, 2, f->type == 'f' ? RGBA(220, 226, 240, (int)(255 * k)) : RGBA(110, 170, 250, (int)(255 * k)));
        return;
    }
    float bob = sinf(f->t * 8) * 1.5f;
    if (f->type == 'w') {                       /* a puddle on the move */
        Col c = RGB(96, 160, 240), hi = RGB(170, 214, 255);
        eg_round((int)(x - 12), (int)(y - 14 + bob), 24, (int)(14 - bob), 7, c);
        eg_rect((int)(x - 12), (int)(y - 4), 24, 4, c);
        eg_rect((int)(x - 6), (int)(y - 12 + bob), 6, 2, hi);
        eg_rect((int)(x + f->face * 4 - 1), (int)(y - 10 + bob), 3, 4, RGB(20, 30, 60));
        eg_rect((int)(x + f->face * 4 + 5), (int)(y - 10 + bob), 3, 4, RGB(20, 30, 60));
    } else if (f->type == 'k') {                /* an icicle crawler: spikes on its back */
        Col c = RGB(180, 220, 246), d = RGB(110, 150, 190);
        for (int k = 0; k < 4; k++) tri(x - 12 + k * 6, y - 10, x - 6 + k * 6, y - 10, x - 9 + k * 6, y - 22 - (k & 1) * 3, d);
        eg_round((int)(x - 12), (int)(y - 12), 24, 12, 5, c);
        float lg = sinf(f->t * 12) * 2;
        eg_rect((int)(x - 9 + lg), (int)y - 2, 3, 3, d);
        eg_rect((int)(x + 6 - lg), (int)y - 2, 3, 3, d);
        eg_rect((int)(x + f->face * 6 - 1), (int)(y - 8), 3, 3, RGB(20, 30, 60));
    } else if (f->type == 'h') {                /* a drip that hops */
        float st = f->vy < 0 ? 1.15f : f->y >= f->y0 && f->t > 1.1f ? 0.8f : 1;
        Col c = RGB(80, 150, 255);
        eg_circle(x, y - 8 * st, 8, c);
        tri(x - 7, y - 10 * st, x + 7, y - 10 * st, x, y - 22 * st, c);
        eg_rect((int)(x - 4), (int)(y - 14 * st), 2, 3, RGB(200, 230, 255));
        eg_rect((int)(x + f->face * 2 - 2), (int)(y - 10 * st), 2, 3, RGB(20, 30, 60));
        eg_rect((int)(x + f->face * 2 + 2), (int)(y - 10 * st), 2, 3, RGB(20, 30, 60));
    } else {                                    /* a little rain cloud */
        Col c = RGB(214, 222, 238), sh = RGB(160, 170, 196);
        eg_circle(x - 8, y + 2, 8, sh);
        eg_circle(x + 8, y + 2, 8, sh);
        eg_circle(x - 7, y, 8, c);
        eg_circle(x + 6, y - 2, 10, c);
        eg_circle(x, y - 6, 8, c);
        eg_rect((int)(x + f->face * 4 - 3), (int)(y - 3), 2, 4, RGB(40, 50, 80));
        eg_rect((int)(x + f->face * 4 + 3), (int)(y - 3), 2, 4, RGB(40, 50, 80));
        for (int k = 0; k < 3; k++) {
            float dy = fmodf(t_now * 40 + k * 9, 24);
            eg_rect((int)(x - 8 + k * 8), (int)(y + 10 + dy), 1, 4, RGBA(140, 190, 255, (int)(200 - dy * 8)));
        }
    }
}

static void draw_lantern(const Lantern *l, float x) {
    float y = l->y;
    eg_rect((int)x - 2, (int)y - 40, 4, 40, RGB(70, 58, 54));
    eg_rect((int)x - 8, (int)y - 4, 16, 4, RGB(70, 58, 54));
    eg_round((int)x - 9, (int)y - 54, 18, 18, 4, RGB(90, 76, 70));
    eg_rect((int)x - 6, (int)y - 51, 12, 12, l->lit ? RGB(255, 214, 130) : RGB(50, 44, 52));
    eg_rect((int)x - 10, (int)y - 57, 20, 4, RGB(110, 92, 84));
    if (l->lit) {
        float f = 0.8f + 0.2f * sinf(t_now * 9 + x);
        glow(x, y - 45, 48 * f, RGB(255, 170, 70), 160);
        tri(x - 3, y - 41, x + 3, y - 41, x + sinf(t_now * 12) * 1.2f, y - 50, C_ORANGE);
    }
}

static void draw_beacon(float x, int lit) {
    float y = goal_y;
    Col st = mixc(W->block, RGB(60, 60, 70), 0.3f);
    eg_rect((int)x - 14, (int)y - 40, 28, 40, st);
    eg_rect((int)x - 18, (int)y - 6, 36, 6, mixc(st, RGB(0, 0, 0), 0.25f));
    eg_rect((int)x - 14, (int)y - 40, 28, 3, mixc(st, RGB(255, 255, 255), 0.2f));
    eg_round((int)x - 24, (int)y - 52, 48, 14, 6, RGB(120, 92, 70));
    eg_rect((int)x - 24, (int)y - 52, 48, 5, RGB(150, 116, 88));
    if (lit) {
        float f = 1 + 0.08f * sinf(t_now * 11);
        glow(x, y - 70, 110 * f, RGB(255, 150, 60), 190);
        tri(x - 20, y - 50, x + 20, y - 50, x + sinf(t_now * 7) * 4, y - 50 - 48 * f, C_ORANGE);
        tri(x - 11, y - 50, x + 11, y - 50, x + sinf(t_now * 9) * 3, y - 50 - 30 * f, C_GOLD);
    } else {
        for (int k = 0; k < 4; k++) eg_circle(x - 12 + k * 8, y - 50, 4, RGBA(255, 120, 60, (int)(90 + 60 * sinf(t_now * 3 + k))));
        if (!cover) eg_text(eg.f_tiny, "Light me!", (int)x, (int)y - 84 + (int)(sinf(t_now * 3) * 3), RGB(255, 236, 200), 1);
    }
}

static void draw_parts(float dt, int ox) {
    for (int i = 0; i < 320; i++) {
        Part *p = &parts[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->vy += p->grav * dt;
        p->x += p->vx * dt; p->y += p->vy * dt;
        float k = clampf(p->life / p->max, 0, 1);
        int s = (int)(p->size * (0.4f + 0.6f * k) + 0.5f);
        if (s < 1) s = 1;
        eg_rect((int)p->x - ox - s / 2, (int)p->y - s / 2, s, s, alpha(p->c, (int)(255 * k)));
    }
}

static void shadow_text(TTF_Font *f, const char *s, int x, int y, Col c, int align) {
    eg_text(f, s, x + 2, y + 2, RGBA(0, 0, 0, 120), align);
    eg_text(f, s, x, y, c, align);
}
static void fmt_time(char *b, size_t n, int ms) { snprintf(b, n, "%d:%02d.%d", ms / 60000, ms / 1000 % 60, ms / 100 % 10); }

static void draw_heart_icon(float x, float y, int full) {
    Col c = full ? C_ORANGE : RGBA(60, 50, 56, 200), g = full ? C_GOLD : RGBA(90, 80, 86, 200);
    tri(x - 7, y + 1, x + 7, y + 1, x, y - 13, c);
    eg_circle(x, y + 3, 7, c);
    eg_circle(x, y + 4, 3.5f, g);
}

static void draw_hud(void) {
    eg_rect(0, 0, eg.w, 36, RGBA(0, 0, 0, 70));
    for (int i = 0; i < 3; i++) draw_heart_icon(22 + i * 24.0f, 17, i < hearts);
    char b[64];
    snprintf(b, sizeof b, "%d-%d  %s", LEVELS[cur].world + 1, cur % 2 + 1, LEVELS[cur].name);
    shadow_text(eg.f_small, b, 100, 8, C_CREAM, 0);
    int x = eg.w - 16;
    fmt_time(b, sizeof b, (int)(level_time * 1000));
    shadow_text(eg.f_small, b, x, 8, C_CREAM, 2);
    x -= eg_text_w(eg.f_small, b) + 22;
    for (int i = shards_total - 1; i >= 0; i--) {
        int got = shard_mask >> i & 1;
        float cx = x - (shards_total - 1 - i) * 16.0f;
        tri(cx, 9, cx + 6, 18, cx, 27, got ? C_ORANGE : RGBA(255, 255, 255, 60));
        tri(cx, 9, cx - 6, 18, cx, 27, got ? RGB(255, 170, 90) : RGBA(255, 255, 255, 40));
    }
    x -= shards_total * 16 + 14;
    snprintf(b, sizeof b, "%d/%d", sparks_got, sparks_total);
    shadow_text(eg.f_small, b, x, 8, C_GOLD, 2);
    x -= eg_text_w(eg.f_small, b) + 14;
    draw_spark((float)x, 18, t_now, 0.8f);
}

static void draw_world(float dt) {
    int ox = (int)floorf(cam_x) + (cam_shake > 0 ? (int)(sinf(t_now * 80) * 3 * cam_shake * 4) : 0);
    int world = LEVELS[cur].world;
    draw_sky(world);
    draw_tiles();
    for (int i = 0; i < nlanterns; i++) if (fabsf(lanterns[i].x - ox - eg.w / 2) < eg.w) draw_lantern(&lanterns[i], lanterns[i].x - ox);
    if (fabsf(goal_x - ox - eg.w / 2) < eg.w) draw_beacon(goal_x - ox, screen == SCR_CLEAR);
    for (int i = 0; i < nitems; i++) {
        Item *it = &items[i];
        if (it->taken || it->x - ox < -30 || it->x - ox > eg.w + 30) continue;
        if (it->type == '*') draw_shard(it->x - ox, it->y, t_now + i);
        else draw_spark(it->x - ox, it->y + sinf(t_now * 3 + i) * 2, t_now + i, 1);
    }
    for (int i = 0; i < nfoes; i++) if (fabsf(foes[i].x - ox - eg.w / 2) < eg.w) draw_foe(&foes[i], foes[i].x - ox, foes[i].y);
    if (dying <= 0 && screen != SCR_CLEAR) {
        float sx = 1, sy = 1;
        if (land_sq > 0) { sx = 1 + 0.32f * land_sq; sy = 1 - 0.26f * land_sq; }
        else if (!pl.ground && pl.vy < 0) { sy = 1 + clampf(-pl.vy / 2600, 0, 0.22f); sx = 1 / sy; }
        int a = invuln > 0 && fmodf(invuln, 0.16f) < 0.08f ? 90 : 255;
        draw_ember(pl.x - ox, pl.y, pl.face, t_now, sx, sy, a, 1);
    }
    draw_parts(dt, ox);
    draw_weather(world);
    if (hurt_flash > 0) eg_rect(0, 0, eg.w, eg.h, RGBA(255, 60, 30, (int)(hurt_flash * 300)));
}

/* ---------- screens ---------- */
static float title_cam;
static void draw_title(void) {
    cur = 0;
    W = &WORLDS[0];
    title_cam += eg.dt * 40;
    cam_x = title_cam;
    draw_sky(0);
    int gy = eg.h - 60;
    eg_rect(0, gy, eg.w, 60, W->body);
    eg_rect(0, gy, eg.w, 7, W->top);
    eg_rect(0, gy + 7, eg.w, 2, mixc(W->top, RGB(0, 0, 0), 0.3f));
    for (int x = -((int)title_cam % 48); x < eg.w; x += 48) eg_rect(x + 18, gy + 22 + (x / 48 & 1) * 14, 4, 3, W->dark);
    float bounce = fabsf(sinf(t_now * 3.2f)) * (cover ? 0 : 26), cx = cover ? eg.w / 2.0f : eg.w / 2.0f - 160;
    float sq = bounce < 3 ? 0.3f : 0;
    draw_ember(cx, (float)gy - bounce, 1, t_now, 1 + sq, 1 - sq * 0.8f, 255, cover ? 3.2f : 2.4f);
    if (cover) {          /* the Ports cover: the middle 360 x 480 of this frame */
        for (int k = 0; k < 5; k++) draw_spark(cx - 120 + k * 60.0f, 190 + (k & 1) * 26.0f, t_now + k, 1.5f);
        shadow_text(eg.f_big, "Emberling", eg.w / 2, 46, RGB(255, 244, 226), 1);
        return;
    }
    shadow_text(eg.f_huge, "Emberling", eg.w / 2, 30, RGB(255, 244, 226), 1);
    shadow_text(eg.f_small, "Light the beacons across four worlds", eg.w / 2, 104, RGB(255, 236, 210), 1);
    const char *names[3] = {"Play", "Music", "Reset progress"};
    int x0 = eg.w / 2 - 40, y0 = 168, rh = 48;
    for (int i = 0; i < 3; i++) {
        int y = y0 + i * rh, sel = i == menu_sel;
        eg_round(x0, y, 300, rh - 8, 12, sel ? C_ORANGE : RGBA(30, 27, 34, 210));
        Col tc = sel ? C_CHAR : C_CREAM;
        eg_text(eg.f_med, names[i], x0 + 18, y + 6, tc, 0);
        const char *v = i == 1 ? (sv.music ? "< On >" : "< Off >") : i == 2 && reset_armed ? "Press again" : "";
        if (i == 0) {
            int sh = 0;
            for (int l = 0; l < NLEVELS; l++) sh += __builtin_popcount((unsigned)sv.shards[l]);
            static char b[32];
            snprintf(b, sizeof b, "%d/24", sh);
            v = b;
        }
        if (*v) eg_text(eg.f_small, v, x0 + 282, y + 10, sel ? C_CHAR : C_DIM, 2);
        if (i == 0) {
            float sx = x0 + 282 - eg_text_w(eg.f_small, v) - 12.0f;
            tri(sx, y + 8, sx + 5, y + 19, sx, y + 30, sel ? C_CHAR : C_ORANGE);
            tri(sx, y + 8, sx - 5, y + 19, sx, y + 30, sel ? C_CHAR : C_ORANGE);
        }
    }
    eg_footer(menu_sel == 1 ? "LEFT/RIGHT  change     A  select     SELECT+START  quit" : "A  select     SELECT+START  quit");
}

static void draw_select(void) {
    int L = sel_level, world = LEVELS[L].world;
    cur = L;
    W = &WORLDS[world];
    title_cam += eg.dt * 30;
    cam_x = title_cam;
    draw_sky(world);
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 90));
    shadow_text(eg.f_big, "Choose a level", eg.w / 2, 10, C_CREAM, 1);
    int cw = (eg.w - 40 - 3 * 10) / 4, ch = 144, y0 = 88;
    for (int c = 0; c < 4; c++) shadow_text(eg.f_tiny, WORLDS[c].name, 20 + c * (cw + 10) + cw / 2, 66, c == world ? C_GOLD : C_CREAM, 1);
    for (int i = 0; i < NLEVELS; i++) {
        int col = LEVELS[i].world, row = i % 2, x = 20 + col * (cw + 10), y = y0 + row * (ch + 12);
        int locked = i + 1 > sv.unlocked, sel = i == L;
        Col bg = sel ? mixc(WORLDS[col].sky0, WORLDS[col].sky1, 0.5f) : RGBA(30, 27, 34, 220);
        eg_round(x, y, cw, ch, 14, bg);
        if (sel) eg_frame_round(x, y, cw, ch, 14, 3, C_ORANGE);
        Col tc = sel ? RGB(30, 22, 20) : C_CREAM, dc = sel ? RGB(60, 44, 40) : C_DIM;
        char b[48];
        snprintf(b, sizeof b, "%d-%d", col + 1, row + 1);
        eg_text(eg.f_med, b, x + 14, y + 10, tc, 0);
        if (locked) {
            eg_round(x + cw / 2 - 14, y + 70, 28, 22, 4, dc);
            eg_frame_round(x + cw / 2 - 9, y + 56, 18, 22, 8, 4, dc);
            continue;
        }
        TTF_Font *nf = eg_text_w(eg.f_small, LEVELS[i].name) > cw - 22 ? eg.f_tiny : eg.f_small;
        eg_text(nf, LEVELS[i].name, x + 14, y + (nf == eg.f_tiny ? 46 : 42), tc, 0);
        for (int s = 0; s < 3; s++) {
            int got = sv.shards[i] >> s & 1;
            float cx = x + 22 + s * 18.0f, cy = y + 82;
            tri(cx, cy - 9, cx + 6, cy, cx, cy + 9, got ? C_ORANGE : alpha(dc, 90));
            tri(cx, cy - 9, cx - 6, cy, cx, cy + 9, got ? RGB(255, 170, 90) : alpha(dc, 70));
        }
        if (sv.cleared[i]) {
            fmt_time(b, sizeof b, sv.best_ms[i]);
            eg_text(eg.f_small, b, x + 14, y + 100, tc, 0);
            snprintf(b, sizeof b, "Sparks %d", sv.best_sparks[i]);
            eg_text(eg.f_tiny, b, x + 14, y + 122, dc, 0);
        } else eg_text(eg.f_small, "New", x + 14, y + 102, sel ? RGB(150, 40, 10) : C_GOLD, 0);
    }
    eg_footer("D-PAD  choose     A  play     B  back");
}

static void draw_pause(void) {
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 150));
    const char *it[3] = {"Resume", "Restart level", "Choose a level"};
    int w = 320, h = 3 * 50 + 60, x = (eg.w - w) / 2, y = (eg.h - h) / 2;
    eg_round(x, y, w, h, 18, C_PANEL);
    eg_text(eg.f_med, "Paused", eg.w / 2, y + 14, C_ORANGE, 1);
    for (int i = 0; i < 3; i++) {
        int yy = y + 54 + i * 50;
        if (i == pause_sel) eg_round(x + 16, yy, w - 32, 42, 10, C_ORANGE);
        eg_text(eg.f_med, it[i], eg.w / 2, yy + 7, i == pause_sel ? C_CHAR : C_CREAM, 1);
    }
    eg_footer("A  select     START  resume");
}

static void draw_clear(void) {
    if (clear_t < 1.0f) return;              /* the beacon flares up first */
    float k = clampf((clear_t - 1.0f) * 4, 0, 1);
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, (int)(130 * k)));
    int w = 380, h = 250, x = (eg.w - w) / 2, y = (eg.h - h) / 2 - 14 + (int)((1 - k) * 30);
    eg_round(x, y, w, h, 18, C_PANEL);
    int last = cur + 1 >= NLEVELS;
    eg_text(eg.f_big, last && all_done ? "Every beacon lit!" : "Beacon lit!", eg.w / 2, y + 14, C_GOLD, 1);
    char b[64], t[32];
    fmt_time(t, sizeof t, (int)(level_time * 1000));
    eg_text(eg.f_huge, t, eg.w / 2, y + 62, C_CREAM, 1);
    if (new_best) eg_text(eg.f_small, "New best time!", eg.w / 2, y + 140, C_ORANGE, 1);
    else { fmt_time(t, sizeof t, sv.best_ms[cur]); snprintf(b, sizeof b, "Best %s", t); eg_text(eg.f_small, b, eg.w / 2, y + 140, C_DIM, 1); }
    snprintf(b, sizeof b, "Sparks %d/%d", sparks_got, sparks_total);
    eg_text(eg.f_med, b, x + 36, y + 176, C_CREAM, 0);
    for (int s = 0; s < shards_total; s++) {
        int got = shard_mask >> s & 1;
        float cx = x + w - 90 + s * 24.0f, cy = y + 190;
        tri(cx, cy - 11, cx + 7, cy, cx, cy + 11, got ? C_ORANGE : RGBA(255, 255, 255, 50));
        tri(cx, cy - 11, cx - 7, cy, cx, cy + 11, got ? RGB(255, 170, 90) : RGBA(255, 255, 255, 35));
    }
    if (deaths) { snprintf(b, sizeof b, "Tries %d", deaths + 1); eg_text(eg.f_tiny, b, eg.w / 2, y + 220, C_DIM, 1); }
    eg_footer(last ? "A  choose a level     B  title" : "A  next level     B  choose a level");
}

/* ---------- the level check (EMB_CHECK=1) ----------
 * From every place the ember can stand, try walking off and jumps of four
 * heights, standing or running, left, right and straight up; see where each
 * one lands. Enemies are left out. */
static unsigned char seen[ROWS][MAXCOLS], got_item[400];
static int check_level(int L) {
    build_level(L);
    memset(seen, 0, sizeof seen);
    memset(got_item, 0, sizeof got_item);
    int qc[ROWS * MAXCOLS], qr[ROWS * MAXCOLS], qh = 0, qt = 0, goal = 0;
    int sc = (int)(start_x / TILE), sr = (int)((start_y - 1) / TILE);
    seen[sr][sc] = 1; qc[qt] = sc; qr[qt++] = sr;
    static const int JF[5] = {0, 4, 10, 18, 70};
    while (qh < qt) {
        int c = qc[qh], r = qr[qh++];
        for (int o = -1; o <= 1; o++)
            for (int dir = -1; dir <= 1; dir++)
                for (int run = 0; run <= 1; run++)
                    for (int st = 0; st <= 1; st++)
                        for (int j = 0; j < 5; j++) {
                            if (!dir && (run || st)) continue;
                            if (!dir && !JF[j]) continue;
                            Body b;
                            memset(&b, 0, sizeof b);
                            b.x = c * TILE + TILE / 2.0f + o * 8; b.y = (r + 1.0f) * TILE; b.face = 1;
                            b.vx = st ? dir * (run ? RUN : WALK) : 0;
                            /* is this a place to stand? */
                            if (is_solid((int)floorf((b.x - PW / 2.0f) / TILE), r) || is_solid((int)floorf((b.x + PW / 2.0f - 0.01f) / TILE), r)) continue;
                            Body t = b;
                            phys_step(&t, (Pad){0, 0, 0, 0, 0}, STEP);
                            if (!t.ground) continue;
                            b.ground = 1;
                            int air = 0, sc0 = (int)floorf(b.x / TILE);
                            for (int s = 0; s < 600; s++) {
                                Pad in = {dir, s < JF[j], s == 0 && JF[j] > 0, run, 0};
                                if (!JF[j] && (int)floorf(b.x / TILE) != sc0 && b.ground) in.dir = 0;
                                phys_step(&b, in, STEP);
                                if (b.y > ROWS * TILE + 40 || on_spikes(b.x, b.y)) break;
                                float l = b.x - PW / 2.0f, rr = b.x + PW / 2.0f, tp = b.y - PH;
                                for (int i = 0; i < nitems; i++) {
                                    float sz = items[i].type == '*' ? 11 : 8;
                                    if (box_hit(l, tp, rr, b.y, items[i].x - sz, items[i].y - sz, items[i].x + sz, items[i].y + sz)) got_item[i] = 1;
                                }
                                if (box_hit(l, tp, rr, b.y, goal_x - 22, goal_y - 64, goal_x + 22, goal_y)) goal = 1;
                                if (!b.ground) air = 1;
                                int done = b.ground && (air || (int)floorf(b.x / TILE) != sc0) && fabsf(b.vx) < 1 && s > 2;
                                if (b.ground && air && JF[j]) done = 1;
                                if (done) {
                                    int nc = (int)floorf(b.x / TILE), nr = (int)floorf((b.y - 1) / TILE);
                                    if (nr >= 0 && nr < ROWS && nc >= 0 && nc < LW && !seen[nr][nc]) { seen[nr][nc] = 1; qc[qt] = nc; qr[qt++] = nr; }
                                    break;
                                }
                            }
                        }
    }
    int sp = 0, sh = 0;
    for (int i = 0; i < nitems; i++) {
        if (items[i].type == '*') sh += got_item[i]; else sp += got_item[i];
        if (!got_item[i]) printf("  level %d: %s at column %d, row %d can't be reached\n", L + 1, items[i].type == '*' ? "shard" : "spark", (int)(items[i].x / TILE), (int)(items[i].y / TILE));
    }
    printf("level %d %-18s %3d tiles  beacon %s  sparks %d/%d  shards %d/%d  places %d\n", L + 1, LEVELS[L].name, LW, goal ? "reached" : "NOT REACHED", sp,
           sparks_total, sh, shards_total, qt);
    return goal && sh == shards_total;
}

int main(void) {
    if (getenv("EMB_CHECK")) {
        checking = 1;
        int ok = 1;
        for (int L = 0; L < NLEVELS; L++) ok &= check_level(L);
        printf(ok ? "all levels can be finished, with every shard\n" : "SOME LEVELS FAIL\n");
        return ok ? 0 : 1;
    }
    if (!eg_init("emberling", "Emberling")) return 1;
    Save ld;
    if (eg_load(&ld, sizeof ld) && ld.version == 1) sv = ld;
    if (sv.unlocked < 1 || sv.unlocked > NLEVELS) sv.unlocked = 1;
    const char *seed = getenv("EMB_SEED");
    if (seed) eg_rng = (Uint32)strtoul(seed, NULL, 10) | 1u;
    cover = getenv("EMB_COVER") != NULL;
    const char *lv = getenv("EMB_LEVEL");
    if (lv && atoi(lv) >= 1 && atoi(lv) <= NLEVELS) { sel_level = atoi(lv) - 1; start_level(sel_level); }
    while (eg_frame()) {
        float dt = eg.dt;
        t_now += dt;
        if (screen == SCR_TITLE) {
            if (eg_pressed(EB_UP)) { menu_sel = (menu_sel + 2) % 3; reset_armed = 0; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_pressed(EB_DOWN)) { menu_sel = (menu_sel + 1) % 3; reset_armed = 0; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (menu_sel == 1 && (eg_pressed(EB_LEFT) || eg_pressed(EB_RIGHT))) { sv.music = !sv.music; eg_save(&sv, sizeof sv); eg_tone(440, 0.05f, EW_SQUARE, 0.15f, 0); }
            if (eg_ok() || eg_pressed(EB_START)) {
                if (menu_sel == 0 || eg_pressed(EB_START)) {
                    screen = SCR_SELECT;
                    sel_level = 0;
                    for (int i = 0; i < sv.unlocked; i++) if (!sv.cleared[i]) { sel_level = i; break; }
                    if (sv.cleared[sv.unlocked - 1]) sel_level = sv.unlocked - 1;
                    eg_tone(700, 0.05f, EW_SQUARE, 0.12f, 0);
                } else if (menu_sel == 1) { sv.music = !sv.music; eg_save(&sv, sizeof sv); }
                else if (!reset_armed) { reset_armed = 1; eg_tone(300, 0.1f, EW_TRI, 0.2f, 0); }
                else {
                    int m = sv.music;
                    memset(&sv, 0, sizeof sv);
                    sv.version = 1; sv.unlocked = 1; sv.music = m;
                    eg_save(&sv, sizeof sv);
                    reset_armed = 0;
                    eg_tone(300, 0.2f, EW_TRI, 0.3f, -300);
                }
            }
            eg_clear(C_CHAR);
            draw_title();
        } else if (screen == SCR_SELECT) {
            int col = LEVELS[sel_level].world, row = sel_level % 2, moved = 1;
            if (eg_pressed(EB_LEFT) && col > 0) col--;
            else if (eg_pressed(EB_RIGHT) && col < 3) col++;
            else if (eg_pressed(EB_UP) && row > 0) row--;
            else if (eg_pressed(EB_DOWN) && row < 1) row++;
            else moved = 0;
            if (moved) { sel_level = col * 2 + row; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_back()) { screen = SCR_TITLE; eg_tone(400, 0.05f, EW_SQUARE, 0.1f, 0); }
            else if (eg_ok() || eg_pressed(EB_START)) {
                if (sel_level + 1 <= sv.unlocked) { eg_tone(880, 0.08f, EW_SQUARE, 0.14f, 300); start_level(sel_level); }
                else eg_tone(160, 0.12f, EW_SQUARE, 0.12f, 0);
            }
            eg_clear(C_CHAR);
            if (screen == SCR_SELECT) draw_select();
        } else if (screen == SCR_PLAY) {
            if (eg_pressed(EB_START)) { screen = SCR_PAUSE; pause_sel = 0; eg_tone(500, 0.05f, EW_TRI, 0.15f, 0); }
            else {
                music(dt, LEVELS[cur].world);
                if (intro_t > 0) intro_t -= dt;
                if (invuln > 0) invuln -= dt;
                if (hurt_flash > 0) hurt_flash -= dt;
                if (land_sq > 0) land_sq -= dt * 5;
                if (spring_t > 0) spring_t -= dt;
                if (cam_shake > 0) cam_shake -= dt;
                if (dying > 0) {
                    if ((dying -= dt) <= 0) { dying = 0; spawn_player(); eg_tone(520, 0.2f, EW_TRI, 0.16f, 400); }
                } else {
                    Pad in = {(eg_held(EB_RIGHT) ? 1 : 0) - (eg_held(EB_LEFT) ? 1 : 0), eg_held(EB_A) || eg_held(EB_B),
                              eg_pressed(EB_A) || eg_pressed(EB_B), eg_held(EB_X) || eg_held(EB_Y), eg_held(EB_DOWN)};
                    float prev_y = pl.y;
                    acc_t += dt;
                    int ev = 0;
                    while (acc_t >= STEP) {
                        acc_t -= STEP;
                        ev |= phys_step(&pl, in, STEP);
                        in.jump_pressed = 0;
                        level_time += STEP;
                    }
                    if (ev & EV_JUMP) { eg_tone(330, 0.12f, EW_SQUARE, 0.11f, 1100); puff(pl.x, pl.y, 4, RGB(255, 220, 180), 50, 3, 0, 0.3f); }
                    if (ev & EV_DROP) eg_tone(240, 0.08f, EW_TRI, 0.1f, -400);
                    if (ev & EV_SPRING) { eg_tone(220, 0.35f, EW_TRI, 0.2f, 1500); spring_t = 0.2f; eg_rumble(0.2f, 0.4f, 80); }
                    if (ev & EV_HEAD) eg_tone(150, 0.06f, EW_SQUARE, 0.08f, 0);
                    if (ev & EV_LAND) { land_sq = 1; eg_tone(110, 0.05f, EW_NOISE, 0.05f, 0); puff(pl.x, pl.y, 5, W->top, 60, 3, 200, 0.3f); }
                    if (pl.ground && fabsf(pl.vx) > 200 && eg.frame % 5 == 0) puff(pl.x - pl.face * 6, pl.y - 2, 1, C_GOLD, 30, 2, -40, 0.4f);
                    update_foes(dt);
                    update_crumbles(dt);
                    player_vs_world(prev_y);
                    if (pl.y > ROWS * TILE + 40) die();
                    /* the camera leads a little the way the ember faces */
                    look += (pl.face * 50 - look) * clampf(dt * 2.5f, 0, 1);
                    float target = clampf(pl.x - eg.w * 0.42f + look, 0, (float)(LW * TILE - eg.w));
                    cam_x += (target - cam_x) * clampf(dt * 7, 0, 1);
                }
                if (screen == SCR_CLEAR) cam_shake = 0.25f;
            }
            eg_clear(C_CHAR);
            draw_world(screen == SCR_PAUSE ? 0 : dt);
            draw_hud();
            if (intro_t > 0 && screen == SCR_PLAY) {
                int a = (int)(255 * clampf(intro_t, 0, 1));
                char b[64];
                snprintf(b, sizeof b, "%d-%d", LEVELS[cur].world + 1, cur % 2 + 1);
                eg_text(eg.f_huge, b, eg.w / 2, 120, alpha(C_CREAM, a), 1);
                eg_text(eg.f_med, LEVELS[cur].name, eg.w / 2, 196, alpha(C_GOLD, a), 1);
                eg_text(eg.f_small, W->name, eg.w / 2, 230, alpha(C_CREAM, a * 3 / 4), 1);
            }
            if (screen == SCR_PAUSE) draw_pause();
        } else if (screen == SCR_PAUSE) {
            if (eg_pressed(EB_UP)) pause_sel = (pause_sel + 2) % 3;
            if (eg_pressed(EB_DOWN)) pause_sel = (pause_sel + 1) % 3;
            if (eg_back() || eg_pressed(EB_START)) screen = SCR_PLAY;
            else if (eg_ok()) {
                if (pause_sel == 0) screen = SCR_PLAY;
                else if (pause_sel == 1) start_level(cur);
                else screen = SCR_SELECT;
            }
            acc_t = 0;
            eg_clear(C_CHAR);
            if (screen == SCR_SELECT) draw_select();
            else { draw_world(0); draw_hud(); if (screen == SCR_PAUSE) draw_pause(); }
        } else if (screen == SCR_CLEAR) {
            clear_t += dt;
            if (clear_t > 1.0f) {
                int last = cur + 1 >= NLEVELS;
                if (eg_ok() || eg_pressed(EB_START)) {
                    if (last) { screen = SCR_SELECT; sel_level = cur; }
                    else start_level(cur + 1);
                } else if (eg_back()) { screen = last ? SCR_TITLE : SCR_SELECT; sel_level = cur; }
            }
            eg_clear(C_CHAR);
            if (screen == SCR_CLEAR) { draw_world(dt); draw_hud(); draw_clear(); }
            else if (screen == SCR_PLAY) { draw_world(0); draw_hud(); }
            else if (screen == SCR_SELECT) draw_select();
            else draw_title();
        }
        eg_present();
    }
    eg_save(&sv, sizeof sv);
    eg_quit();
    return 0;
}
