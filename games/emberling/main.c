/* Emberling for Ember OS: a side-scrolling platformer with a story. The
 * Hearthfire went out and the Hush put the world to sleep; a little ember
 * named an Emberling relights the beacons across four worlds (a meadow, a
 * crystal cave, a snowy ridge and moonlit ruins), twelve levels in all.
 * Short scenes between levels tell the story, with two endings. Layered
 * parallax backgrounds, sparks and three ember shards (memories of the old
 * world) in every level, lanterns as checkpoints, and permanent power-ups:
 * a new ability at the end of each of the first three worlds (double jump,
 * dash, glide), which also opens a hidden shard in earlier levels, and
 * upgrades bought with sparks at the Hearth. Progress is kept in
 * $HOME/.config/ember-games/emberling.sav.
 *
 * Controls: d-pad to move, B or A to jump (hold for higher), hold Y or X to
 * run, DOWN + jump drops through thin ledges, L or R dashes once you can,
 * START pauses (and skips a scene).
 *
 * Everything is drawn from shapes (no image files). The game runs a fixed
 * 120 steps per second, so it plays the same at any frame rate.
 * Testing: EMB_LEVEL=n starts straight in level n (1-12) with the powers
 * you'd have by then; EMB_CHECK=1 checks that every level can be finished
 * with those powers, and every shard reached with all of them, then quits
 * (no screen needed). */
#define EG_IMPL
#include "eg.h"

#define TILE 24
#define ROWS 20
#define CROWS 14                   /* a chunk is the bottom 14 rows of the screen */
#define MAXCOLS 480
#define NLEVELS 12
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
#define DASHV 600.0f
#define DASHT 0.2f
#define GLIDEV 70.0f
enum { AB_DJ = 1, AB_DASH = 2, AB_GLIDE = 4 };   /* the powers from the end of worlds 1, 2 and 3 */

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
    {"ledges", "....................|........o.o.........|........--..........|....--......--......|....................|"
               "....................|###............#####|###............#####"},
    {"hoppers", "....o.....o.....o...|....................|......h.....h.......|####################|####################"},
    {"towers", "............o.......|...........===......|......o....===......|.....===...===......|.....===...===......|"
               "####################|####################"},
    /* hidden shards that need a power from a later world */
    {"dj", "..........*.......|..........o.......|.........---......|..................|..................|"
           "..........o.......|..................|......o...........|......===.........|......===.........|"
           "......===.........|##################|##################"},
    {"dashx", "......o...o...o.....|....................|....############....|....############....|"
              "................#...|=.......^^^^^^.*#...|####################|####################"},
    {"glidex", ".......=-===============================================....|.............................................=..............|.............................................=..............|..............o..............................=..............|....................o........................=..............|..........................o..................=..............|................................*............=..............|"
               "...o.........................................=..............|.............................................=..............|...S................................................o.......|...=........................................................|...=........................................................|######..........................................############|######..........................................############"},
};
#define NCHUNKS ((int)(sizeof CHUNKS / sizeof CHUNKS[0]))

typedef struct { const char *name; int world; const char *chunks; } LevelDef;
/* a chunk name ending in 0 is that chunk with its shard turned into a spark */
static const LevelDef LEVELS[NLEVELS] = {
    {"First Light", 0, "start flat step gap rest plats flat climb spring0 islands pillars dj goal"},
    {"Windy Rise", 0, "start walkers gap spikes plats rest islands climb dj walkers pillars0 spring gap goal"},
    {"The Dimming Fields", 0, "start flat walkers2 gap rest crumble plats0 spikes rest spring islands dj pillars ledges goal"},
    {"Crumbling Hollow", 1, "start flat crumble walkers rest spikes plats crumble dashx islands rest pillars spring0 goal"},
    {"Crystal Drop", 1, "start walkers2 crumble gap2 rest spikes2 plats walkers dashx spring rest crumble pillars0 goal"},
    {"Mira's Lanternway", 1, "start hoppers gap2 towers rest crumble spikes2 dashx plats0 rest ledges spring pillars goal"},
    {"Snowbound Path", 2, "start flat gap step rest walkers2 plats islands glidex rest spikes pillars spring0 goal"},
    {"Icicle Climb", 2, "start climb gap2 crumble rest spikes2 walkers2 glidex plats0 rest islands spring pillars goal"},
    {"The Warden's Peak", 2, "start towers spikes2 ledges rest glidex crumble hoppers rest plats spring0 pillars goal"},
    {"Moonlit Steps", 3, "start walkers2 spikes2 rest crumble plats gap2 rest walkers spring pillars islands goal"},
    {"The Fallen Observatory", 3, "start towers dj gap2 rest ledges dashx spikes2 hoppers rest crumble plats0 spring0 pillars goal"},
    {"The Last Beacon", 3, "start spikes2 crumble walkers2 rest gap2 plats spikes2 rest islands spring crumble pillars walkers2 ledges goal"},
};
static int powers_for(int L) { return (1 << LEVELS[L].world) - 1; }   /* the powers you have on a first visit */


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
        int plain = p[n - 1] == '0';
        const Chunk *ch = find_chunk(p, plain ? n - 1 : n);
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
            for (int c = 0; c < lens[i]; c++) map[ROWS - nr + i][LW + c] = plain && rows[i][c] == '*' ? 'o' : rows[i][c];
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
typedef struct {
    float x, y, vx, vy;
    int ground, face, jumping, powers, air_jumps, dash_ready, dash_dir, gliding;
    float coyote, buffer, drop, dash_t, speed;
} Body;
typedef struct { int dir, jump, jump_pressed, run, down, dash_pressed; } Pad;
enum { EV_JUMP = 1, EV_LAND = 2, EV_SPRING = 4, EV_HEAD = 8, EV_DROP = 16, EV_AIRJUMP = 32, EV_DASH = 64 };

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
    float sp = b->speed > 0 ? b->speed : 1;
    if (b->ground) { b->air_jumps = 1; b->dash_ready = 1; }
    if (in.dir) b->face = in.dir;
    /* Flare Dash: a short burst straight across, no falling */
    if (in.dash_pressed && (b->powers & AB_DASH) && b->dash_ready && b->dash_t <= 0) {
        b->dash_t = DASHT; b->dash_dir = in.dir ? in.dir : b->face; b->dash_ready = 0; b->jumping = 0;
        ev |= EV_DASH;
    }
    if (b->dash_t > 0) {
        b->dash_t -= dt;
        b->vx = b->dash_dir * DASHV; b->vy = 0;
        b->x += b->vx * dt;
        resolve_x(b);
        if (b->vx == 0) b->dash_t = 0;
        if (b->dash_t <= 0) b->vx = b->dash_dir * RUN * sp;
        if (in.jump_pressed) b->buffer = 0.12f;
        int was = b->ground;
        b->ground = 0;
        float old = b->y;
        b->vy = 30; b->y += 0.5f;                   /* still standing if there is ground under */
        ev |= resolve_y(b, old);
        if (ev & EV_SPRING) b->dash_t = 0;
        else { if (!b->ground) b->y = old; b->vy = 0; }
        if (b->ground && !was) ev |= EV_LAND;
        return ev;
    }
    float fric = W->fric, target = in.dir * (in.run ? RUN : WALK) * sp, acc;
    if (b->ground) {
        if (in.dir) acc = b->vx * in.dir < 0 ? GACC * 1.6f * (0.3f + 0.7f * fric) : GACC * (0.45f + 0.55f * fric);
        else acc = GDEC * fric;
    } else acc = in.dir ? AACC : ADEC;
    if (b->vx < target) { b->vx += acc * dt; if (b->vx > target) b->vx = target; }
    else if (b->vx > target) { b->vx -= acc * dt; if (b->vx < target) b->vx = target; }
    /* a jump pressed a moment early, or a moment after running off a ledge, still counts */
    if (in.jump_pressed) b->buffer = 0.12f; else if (b->buffer > 0) b->buffer -= dt;
    if (b->ground) b->coyote = 0.09f; else if (b->coyote > 0) b->coyote -= dt;
    if (b->buffer > 0 && b->coyote > 0) {
        b->buffer = 0; b->coyote = 0;
        if (in.down && b->ground && ledge_only_under(b)) { b->drop = 0.22f; b->ground = 0; ev |= EV_DROP; }
        else { b->vy = -JUMPV; b->ground = 0; b->jumping = 1; ev |= EV_JUMP; }
    } else if (in.jump_pressed && !b->ground && (b->powers & AB_DJ) && b->air_jumps > 0) {
        b->buffer = 0; b->air_jumps--;                 /* Second Breath: one more jump in the air */
        b->vy = -JUMPV * 0.88f; b->jumping = 1; ev |= EV_AIRJUMP;
    }
    if (b->jumping && !in.jump && b->vy < -JUMPCUT) b->vy = -JUMPCUT;    /* let go early: a lower jump */
    if (b->vy >= 0) b->jumping = 0;
    b->vy += (b->vy < 0 ? GUP : GDOWN) * dt;
    if (b->vy > MAXFALL) b->vy = MAXFALL;
    b->gliding = 0;
    if ((b->powers & AB_GLIDE) && in.jump && !b->jumping && b->vy > GLIDEV) { b->vy = GLIDEV; b->gliding = 1; }   /* Updraft */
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
enum { UP_HEART1 = 1, UP_HEART2 = 2, UP_MAGNET = 4, UP_SHIELD = 8, UP_SWIFT = 16 };
typedef struct {
    int version, unlocked, music, bank, upgrades, abilities, intro_seen, ending_seen;
    int best_ms[NLEVELS], best_sparks[NLEVELS], shards[NLEVELS], cleared[NLEVELS], scene_seen[NLEVELS];
} Save;
static Save sv = {2, 1, 1, 0, 0, 0, 0, 0, {0}, {0}, {0}, {0}, {0}};
static int extra_powers;                 /* EMB_LEVEL / EMB_POWERS, for testing */
static int max_hearts(void) { return 3 + !!(sv.upgrades & UP_HEART1) + !!(sv.upgrades & UP_HEART2); }
static int shards_found(void) {
    int n = 0;
    for (int l = 0; l < NLEVELS; l++) n += __builtin_popcount((unsigned)sv.shards[l]);
    return n;
}

typedef struct { const char *name, *what; int cost, needs; } Upgrade;
static const Upgrade UPGRADES[5] = {
    {"Heartwood I", "Start every life with 4 hearts", 40, 0},
    {"Heartwood II", "Start every life with 5 hearts", 100, UP_HEART1},
    {"Spark Magnet", "Nearby sparks fly to you", 50, 0},
    {"Ember Shield", "Shrug off one hit; lanterns renew it", 80, 0},
    {"Swift Flame", "Run and walk a little faster", 60, 0},
};
static const char *const POWER_NAME[3] = {"Second Breath", "Flare Dash", "Updraft"};
static const char *const POWER_HOW[3] = {"Jump again in the air", "L or R: dash ahead", "Hold jump while falling"};

/* ---------- the story ----------
 * A line is "who:text". N the narrator, E the Emberling, W Old Wick, M Mira,
 * V Vessa, H the Hush, C Cinder; G is a new power ("NAME|how to use it"). */
static const char *const SC_INTRO[] = {
    "N:Long ago the Hearthfire burned at the top of the world, and four beacons carried its warmth to every land.",
    "N:Then the Hush came: a grey, cold quiet that put out every flame it touched.",
    "N:The beacons went dark. The meadow folk stopped singing. Snow fell on the summer fields.",
    "W:Wake up, little one. Easy now. You're the last spark I could save.",
    "E:Where am I? Who are you?",
    "W:Old Wick. I kept the beacons once. Now I keep a candle stub and a lot of regrets.",
    "W:The Hush took the Hearthfire, but a beacon remembers. Light all of them, and the road home opens.",
    "W:Gather sparks as you go. Bring them to my Hearth, and I'll make you stronger.",
    "E:Then I'll go. Someone has to.", NULL};
static const char *const SC_1_1[] = {
    "W:The first beacon is lit! Do you feel that? The grass remembers summer.",
    "W:Those golden shards you saw are memories, pieces of the old world scattered when the fire died.",
    "E:They felt warm. Like someone laughing.",
    "W:Keep them safe. A world is only as alive as what it remembers.", NULL};
static const char *const SC_1_2[] = {
    "N:The wind carried the glow over the hills. Far below, a meadow mouse lit a candle in its window for the first time in years.",
    "E:Wick, why didn't you light the beacons yourself?",
    "W:These old legs. And an old mistake. Ask me again when you're farther along.", NULL};
static const char *const SC_1_3[] = {
    "W:Three beacons in the meadow, and you didn't even singe your toes.",
    "W:You've earned this. When I was young, I could catch my breath in the middle of the air.",
    "G:SECOND BREATH|Press jump again in the air for a second jump.",
    "W:There's a shard up high in each meadow level that you couldn't reach before. Go back for them if you like.",
    "W:Next comes the Hollow Deep. It's dark down there. Find Mira. She'll help.", NULL};
static const char *const SC_2_1[] = {
    "M:Oh! A light! A real light! I haven't seen one since the stones went quiet.",
    "M:I'm Mira. Moths are meant to fly toward flames, you know. I've been flying toward nothing for a very long time.",
    "E:Then follow me. I'm going to light the cave beacons.",
    "M:Then I'll light the way ahead. I know every crack in these rocks.", NULL};
static const char *const SC_2_2[] = {
    "M:The crystals used to sing when the beacon burned. Listen. They're humming again.",
    "M:Wick sent you? He used to come down here with another spark, long ago. A brighter one.",
    "E:Another spark? He never told me.",
    "M:Then maybe that's his to tell.", NULL};
static const char *const SC_2_3[] = {
    "M:You lit my whole lanternway! I can see my own wings!",
    "M:Take this. A moth knows how to flare toward the light all at once.",
    "G:FLARE DASH|Press L or R to dash ahead, even in the air.",
    "M:Some tunnels hide a shard behind a gap only a quick flame can cross. You can go back for them now.",
    "M:Go up to Frostpine Ridge. The Warden lives there. Vessa. She doesn't like visitors.", NULL};
static const char *const SC_3_1[] = {
    "V:Stop there, little flame. Every spark that climbs this ridge melts my snow and leaves.",
    "E:I'm not leaving. I'm lighting the beacons.",
    "V:That is what the last one said. Then he burned too bright and tried to keep the fire for himself.",
    "V:Show me you are different. Climb.", NULL};
static const char *const SC_3_2[] = {
    "V:You stopped to gather the shards. The last one never did. He only wanted the flame.",
    "E:Who was he?",
    "V:Wick called him Cinder. Ask Wick why he never says that name.", NULL};
static const char *const SC_3_3[] = {
    "V:The peak is warm again. My owlets can feel their feet.",
    "V:I was wrong about you. Here. An owl rides the warm air and never falls too fast.",
    "G:UPDRAFT|Hold jump while you fall to glide.",
    "V:A long drop in each level of the ridge hides a memory. Float down and find them.",
    "V:The Starfall Ruins wait above. That is where the Hush lives now. Be careful, Emberling.", NULL};
static const char *const SC_4_1[] = {
    "W:You found my letter in the ruins, didn't you? I should have told you myself.",
    "W:Before you, there was Cinder. My first Emberling. The brightest spark I ever raised.",
    "W:I told him a beacon could never be bright enough. So he tried to hold the whole Hearthfire alone.",
    "W:He burned out. All the cold and quiet left over... that is the Hush.",
    "E:The Hush is Cinder?",
    "W:What's left of him. I'm sorry, little one. I was afraid you'd stop if you knew.", NULL};
static const char *const SC_4_2[] = {
    "H:...warm. you are... so warm.",
    "H:give it to me. i was meant to keep it. i was meant to be enough.",
    "E:You don't have to be enough alone. Nobody does.",
    "H:...then run, little spark. before i take it anyway.",
    "N:Grey fog rose behind the last road. The Hush was coming. Keep moving, and don't let it catch you.", NULL};
static const char *const SC_END[] = {
    "N:The last beacon roared to life. Its light ran down the four roads and met at the top of the world.",
    "N:The Hearthfire woke. At its edge stood a grey shape, shaking with cold.",
    "E:Cinder. Come closer. There's room.",
    "C:I took and took. And it was never warm.",
    "E:That's because fire isn't for keeping. It's for sharing.",
    "N:The Emberling gave him a little of its glow. It didn't feel smaller. It felt bigger.", NULL};
static const char *const SC_END_SOME[] = {
    "N:Cinder's grey faded a little. But too much of him was forgotten, and he drifted away on the wind.",
    "E:I'll find the rest of you. Every memory. I promise.",
    "N:The world was warm again, and somewhere the shards still waited. Find all 36 to bring Cinder home.", NULL};
static const char *const SC_END_TRUE[] = {
    "N:The Emberling held out every memory it had gathered. All thirty-six.",
    "N:In each one Cinder was there. Racing in the meadow. Laughing in the cave. Teaching an owlet to fly.",
    "C:I remember. I remember being warm.",
    "N:The grey burned away. Where it had been stood a small, bright, very surprised flame.",
    "C:...thank you... for remembering me.",
    "W:Two embers now. And the world remembers fire.",
    "N:The End.", NULL};
static const char *const *const SC_AFTER[NLEVELS] = {SC_1_1, SC_1_2, SC_1_3, SC_2_1, SC_2_2, SC_2_3,
                                                     SC_3_1, SC_3_2, SC_3_3, SC_4_1, SC_4_2, SC_END};

/* the memories: one for each shard, in the order the shards sit in the level */
static const char *const MEMS[NLEVELS][3] = {
    {"The meadow folk carried coals in their pockets on cold nights, to share with anyone they met.",
     "Every spring there was a race to the first beacon. A bright spark named Cinder always won.",
     "Old Wick tended four beacons, and he hummed the same song at each one."},
    {"The wind once carried warm seeds from the meadow all the way up to the snow.",
     "Cinder liked to stand on the highest hill and shout, so the echo came back warm.",
     "Wick said: a beacon isn't bright because it's big. It's bright because it's shared."},
    {"When the first frost came early, nobody worried. The fire had always come back.",
     "Cinder began to skip the race. He said he had more important things to do.",
     "The fields went dark one beacon at a time, and the songs went quiet with them."},
    {"Miners in the Hollow Deep kept one candle lit at all times. They called it the Promise.",
     "Cinder and Mira raced through the tunnels, and the crystals sang as they passed.",
     "The Promise went out on the night the stones went quiet."},
    {"Each crystal holds one note. Together they once played a lullaby.",
     "Mira asked Cinder why he burned so hot. He said: so no one ever has to be cold again.",
     "Cinder stopped visiting the Hollow, and the crystals forgot his song."},
    {"Mira hung a lantern for every friend who passed through. Once she ran out of hooks.",
     "One lantern had a little flame painted on it. It was Cinder's.",
     "When the Hush came, Mira kept that lantern, even dark."},
    {"The owls of Frostpine kept the cold, so the meadow had its winter and its spring.",
     "Vessa taught a young flame to warm the snow without melting it. He learned too fast.",
     "Snow is only fire resting. That is what the owls say."},
    {"Cinder climbed the ridge alone and asked the Warden for the cold beneath the snow.",
     "Vessa told him no. He took it anyway, and the ridge has been frozen ever since.",
     "An owlet found a warm pebble in the snow and kept it for years. It was a piece of Cinder."},
    {"From the peak you can see every beacon. Wick used to sit here and count them.",
     "Vessa said: he was not cruel. He was frightened that warmth runs out.",
     "Warmth does not run out. It moves from hand to hand."},
    {"Stargazers built the Starfall Ruins to see where fire comes from.",
     "Cinder came here with the whole Hearthfire in his arms. It was too heavy for one spark.",
     "A letter in the ruins: Cinder, come home. It was never your job alone. From W."},
    {"The great lens could focus starlight into a beacon. Cinder tried to focus everything into himself.",
     "The Hearthfire slipped from him and went out, and the grey cold rushed in where he stood.",
     "The Hush is not a monster. It is a spark that forgot it was ever warm."},
    {"The last beacon was lit first, long ago, by everyone together, each holding one coal.",
     "Wick's first words to Cinder: hello, little one. You're going to be wonderful.",
     "The Hearthfire is not one flame. It is every fire anyone ever shared."},
};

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
enum { SCR_TITLE, SCR_SELECT, SCR_PLAY, SCR_PAUSE, SCR_CLEAR, SCR_SCENE, SCR_HEARTH, SCR_MEMS };
enum { GO_TITLE = -1, GO_SELECT = -2, GO_MEMS = -3 };
static int screen = SCR_TITLE, menu_sel, pause_sel, sel_level, reset_armed, cover;
static Body pl;
static int cur, hearts, deaths, sparks_got, shard_mask, cp, new_best, all_done, shield, new_power, first_clear;
static int hearth_sel, hearth_back, mem_sel;
static float hush_x, hearth_msg_t, trail_x[8], trail_y[8], trail_a[8];
static const char *hearth_msg = "";
static float t_now, cam_x, look, invuln, level_time, dying, clear_t, intro_t, land_sq, acc_t, hurt_flash, spring_t, cam_shake;

static void spawn_player(void) {
    memset(&pl, 0, sizeof pl);
    pl.x = cp >= 0 ? lanterns[cp].x : start_x;
    pl.y = cp >= 0 ? lanterns[cp].y : start_y;
    pl.face = 1;
    pl.powers = sv.abilities | extra_powers;
    pl.speed = sv.upgrades & UP_SWIFT ? 1.12f : 1;
    hearts = max_hearts();
    shield = !!(sv.upgrades & UP_SHIELD);
    hush_x = pl.x - 430;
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
    if (shield) {                     /* the Ember Shield takes this one */
        shield = 0;
        invuln = 1.3f;
        pl.vx = pl.x < from_x ? -220.0f : 220.0f;
        pl.vy = -300; pl.jumping = 0; pl.ground = 0;
        eg_tone(900, 0.2f, EW_TRI, 0.18f, -1200);
        puff(pl.x, pl.y - 10, 14, RGB(255, 230, 150), 160, 3, 0, 0.5f);
        return;
    }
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
    first_clear = !sv.cleared[cur];
    sv.cleared[cur] = 1;
    sv.bank += sparks_got;
    new_power = 0;
    int w = LEVELS[cur].world;
    if (cur % 3 == 2 && w < 3 && !(sv.abilities & 1 << w)) { sv.abilities |= 1 << w; new_power = w + 1; }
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
        hearts = max_hearts();
        if (sv.upgrades & UP_SHIELD) shield = 1;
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
    int mh = max_hearts();
    for (int i = 0; i < mh; i++) draw_heart_icon(22 + i * 24.0f, 17, i < hearts);
    int nx = 22 + mh * 24;
    if (shield) {
        float sx = nx + 2.0f;
        glow(sx, 17, 16, RGB(255, 220, 140), 90);
        eg_ring(sx, 17, 9, 2.5f, RGB(255, 226, 160));
        nx += 26;
    }
    char b[64];
    snprintf(b, sizeof b, "%d-%d  %s", LEVELS[cur].world + 1, cur % 3 + 1, LEVELS[cur].name);
    shadow_text(eg.f_small, b, nx + 6, 8, C_CREAM, 0);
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

/* the Hush in 4-3: a wall of grey fog that follows the ember */
static void draw_hush(int ox) {
    if (cur != NLEVELS - 1 || screen == SCR_CLEAR) return;
    float hx = hush_x - ox;
    if (hx < -80) return;
    if (hx > 40) eg_rect(0, 0, (int)hx - 40, eg.h, RGBA(64, 68, 84, 236));
    for (int k = 0; k < 16; k++) {
        float y = k * eg.h / 15.0f, r = 34 + 10 * sinf(t_now * 2 + k * 1.7f), dx = 12 * sinf(t_now * 1.3f + k * 2.1f);
        eg_circle(hx - 34 + dx, y, r, RGBA(64, 68, 84, 236));
        eg_circle(hx - 12 + dx * 1.4f, y + 10, r * 0.55f, RGBA(110, 116, 134, 110));
    }
    float ey = clampf(pl.y - 70, 70, eg.h - 120.0f) + sinf(t_now * 1.5f) * 10;
    glow(hx - 66, ey, 44, RGB(150, 190, 255), 50);
    eg_round((int)hx - 82, (int)ey - 7, 10, 15, 5, RGB(220, 236, 255));
    eg_round((int)hx - 60, (int)ey - 7, 10, 15, 5, RGB(220, 236, 255));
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
        for (int i = 0; i < 8; i++) if (trail_a[i] > 0) draw_ember(trail_x[i] - ox, trail_y[i], pl.face, t_now, 1, 1, (int)(trail_a[i] * 110), 1);
        if (pl.gliding) {
            float fl = sinf(t_now * 18) * 2, ex = pl.x - ox, ey = pl.y - 14;
            tri(ex - 5, ey, ex - 24, ey - 9 + fl, ex - 19, ey + 5, RGBA(255, 226, 170, 230));
            tri(ex + 5, ey, ex + 24, ey - 9 + fl, ex + 19, ey + 5, RGBA(255, 226, 170, 230));
        }
        if (shield) eg_ring(pl.x - ox, pl.y - 12, 17 + sinf(t_now * 4), 1.5f, RGBA(255, 226, 160, 110));
        draw_ember(pl.x - ox, pl.y, pl.face, t_now, sx, sy, a, 1);
    }
    draw_parts(dt, ox);
    draw_hush(ox);
    draw_weather(world);
    if (hurt_flash > 0) eg_rect(0, 0, eg.w, eg.h, RGBA(255, 60, 30, (int)(hurt_flash * 300)));
}

static float title_cam;
/* ---------- the story's faces ---------- */
static void draw_flame(float x, float y, int face, float t, float s, int a, Col o, Col g, Col cr, Col gl, Col eye, int gla) {
    glow(x, y - 12 * s, 34 * s, gl, a * gla / 255);
    float flick = sinf(t * 13) * 1.6f + sinf(t * 21) * 1.0f;
    o = alpha(o, a); g = alpha(g, a); cr = alpha(cr, a);
    tri(x - 8.6f * s, y - 11 * s, x + 8.6f * s, y - 11 * s, x - face * 4 * s + flick * s * 0.5f, y - 29 * s, o);
    eg_circle(x, y - 9 * s, 9.2f * s, o);
    tri(x - 4.5f * s, y - 10 * s, x + 4.5f * s, y - 10 * s, x - face * 2 * s + flick * 0.3f * s, y - 21 * s, g);
    eg_circle(x, y - 8 * s, 5.4f * s, g);
    eg_circle(x - face * 1.0f, y - 7 * s, 2.6f * s, cr);
    int blink = fmodf(t + 0.3f, 3.4f) < 0.12f;
    float ex = x + face * 2.5f * s, ey = y - 12 * s;
    eg_rect((int)(ex - 4 * s), (int)(ey - (blink ? 0 : 2 * s)), (int)(2.4f * s + 0.5f), blink ? 1 : (int)(4.5f * s), alpha(eye, a));
    eg_rect((int)(ex + 2 * s), (int)(ey - (blink ? 0 : 2 * s)), (int)(2.4f * s + 0.5f), blink ? 1 : (int)(4.5f * s), alpha(eye, a));
}

static void draw_wick(float x, float y, float s, float t) {
    Col wax = RGB(232, 218, 190), hi = RGB(246, 236, 214), dk = RGB(70, 50, 44);
    glow(x, y - 96 * s, 46 * s, RGB(255, 150, 70), 130);
    eg_round((int)(x - 24 * s), (int)(y - 80 * s), (int)(48 * s), (int)(80 * s), (int)(10 * s), wax);
    eg_rect((int)(x - 24 * s), (int)(y - 12 * s), (int)(48 * s), (int)(12 * s), RGB(204, 188, 160));
    eg_round((int)(x - 18 * s), (int)(y - 82 * s), (int)(9 * s), (int)(30 * s), (int)(4 * s), hi);
    eg_round((int)(x + 7 * s), (int)(y - 82 * s), (int)(8 * s), (int)(20 * s), (int)(4 * s), hi);
    eg_line(x, y - 80 * s, x + 1 * s, y - 90 * s, 2.4f * s, dk);
    float f = sinf(t * 11) * 1.5f;
    tri(x - 6 * s, y - 92 * s, x + 6 * s, y - 92 * s, x + f, y - 112 * s, C_ORANGE);
    eg_circle(x, y - 94 * s, 5 * s, C_ORANGE);
    eg_circle(x, y - 94 * s, 2.6f * s, C_GOLD);
    eg_line(x - 15 * s, y - 58 * s, x - 4 * s, y - 55 * s, 4 * s, RGB(176, 164, 150));       /* bushy brows */
    eg_line(x + 4 * s, y - 55 * s, x + 15 * s, y - 58 * s, 4 * s, RGB(176, 164, 150));
    eg_line(x - 13 * s, y - 48 * s, x - 6 * s, y - 48 * s, 3 * s, dk);                       /* sleepy eyes */
    eg_line(x + 6 * s, y - 48 * s, x + 13 * s, y - 48 * s, 3 * s, dk);
    eg_line(x - 7 * s, y - 37 * s, x, y - 35 * s, 2.4f * s, dk);
    eg_line(x, y - 35 * s, x + 7 * s, y - 37 * s, 2.4f * s, dk);
}

static void draw_mira(float x, float y, float s, float t) {
    float fl = 1 + sinf(t * 9) * 0.18f;
    Col wing = RGB(200, 176, 222), wing2 = RGB(160, 132, 196), body = RGB(118, 94, 124), dk = RGB(40, 30, 50);
    y += sinf(t * 2) * 4 * s;
    glow(x, y - 56 * s, 70 * s, RGB(190, 160, 255), 70);
    tri(x, y - 58 * s, x - 50 * s * fl, y - 96 * s, x - 44 * s * fl, y - 42 * s, wing);
    tri(x, y - 58 * s, x + 50 * s * fl, y - 96 * s, x + 44 * s * fl, y - 42 * s, wing);
    tri(x, y - 46 * s, x - 32 * s * fl, y - 18 * s, x - 8 * s, y - 22 * s, wing2);
    tri(x, y - 46 * s, x + 32 * s * fl, y - 18 * s, x + 8 * s, y - 22 * s, wing2);
    eg_circle(x - 30 * s * fl, y - 70 * s, 6 * s, RGB(255, 214, 150));
    eg_circle(x + 30 * s * fl, y - 70 * s, 6 * s, RGB(255, 214, 150));
    eg_round((int)(x - 9 * s), (int)(y - 70 * s), (int)(18 * s), (int)(48 * s), (int)(9 * s), body);
    eg_circle(x, y - 74 * s, 12 * s, body);
    eg_line(x - 4 * s, y - 84 * s, x - 15 * s, y - 102 * s, 2 * s, body);
    eg_line(x + 4 * s, y - 84 * s, x + 15 * s, y - 102 * s, 2 * s, body);
    eg_circle(x - 15 * s, y - 102 * s, 3 * s, body);
    eg_circle(x + 15 * s, y - 102 * s, 3 * s, body);
    eg_circle(x - 5 * s, y - 76 * s, 4.2f * s, dk);
    eg_circle(x + 5 * s, y - 76 * s, 4.2f * s, dk);
    eg_circle(x - 4 * s, y - 77.5f * s, 1.5f * s, RGB(255, 255, 255));
    eg_circle(x + 6 * s, y - 77.5f * s, 1.5f * s, RGB(255, 255, 255));
}

static void draw_vessa(float x, float y, float s, float t) {
    Col b = RGB(226, 232, 240), sh = RGB(176, 186, 204), d = RGB(40, 44, 60), bl = RGB(246, 248, 252);
    glow(x, y - 50 * s, 70 * s, RGB(170, 210, 255), 50);
    tri(x - 32 * s, y - 76 * s, x - 16 * s, y - 86 * s, x - 30 * s, y - 104 * s, b);
    tri(x + 32 * s, y - 76 * s, x + 16 * s, y - 86 * s, x + 30 * s, y - 104 * s, b);
    eg_round((int)(x - 34 * s), (int)(y - 92 * s), (int)(68 * s), (int)(88 * s), (int)(30 * s), b);
    eg_round((int)(x - 42 * s), (int)(y - 62 * s), (int)(16 * s), (int)(48 * s), (int)(8 * s), sh);
    eg_round((int)(x + 26 * s), (int)(y - 62 * s), (int)(16 * s), (int)(48 * s), (int)(8 * s), sh);
    eg_round((int)(x - 20 * s), (int)(y - 48 * s), (int)(40 * s), (int)(42 * s), (int)(18 * s), bl);
    for (int k = 0; k < 5; k++) {
        float vx = x - 12 * s + (k % 3) * 12 * s, vy = y - 38 * s + (k / 3) * 12 * s;
        eg_line(vx - 3 * s, vy - 2 * s, vx, vy, 1.6f * s, sh);
        eg_line(vx, vy, vx + 3 * s, vy - 2 * s, 1.6f * s, sh);
    }
    int blink = fmodf(t + 1.1f, 4.0f) < 0.14f;
    for (int e = -1; e <= 1; e += 2) {
        eg_circle(x + e * 14 * s, y - 66 * s, 11 * s, RGB(250, 206, 90));
        if (blink) eg_rect((int)(x + e * 14 * s - 11 * s), (int)(y - 67 * s), (int)(22 * s), (int)(3 * s), d);
        else { eg_circle(x + e * 14 * s, y - 66 * s, 5.5f * s, d); eg_circle(x + e * 14 * s + 2 * s, y - 68 * s, 1.8f * s, bl); }
    }
    tri(x - 5 * s, y - 58 * s, x + 5 * s, y - 58 * s, x, y - 47 * s, RGB(206, 152, 80));
    eg_rect((int)(x - 14 * s), (int)(y - 6 * s), (int)(8 * s), (int)(6 * s), RGB(220, 150, 70));
    eg_rect((int)(x + 6 * s), (int)(y - 6 * s), (int)(8 * s), (int)(6 * s), RGB(220, 150, 70));
}

static void draw_hush_face(float x, float y, float s, float t) {
    for (int k = 0; k < 7; k++) {
        float a = t * 0.7f + k * 0.9f;
        eg_circle(x + cosf(a) * 26 * s, y - 40 * s + sinf(a * 1.3f) * 20 * s, (12 + 5 * sinf(a * 2)) * s, RGBA(110, 116, 134, 140));
    }
    draw_flame(x, y, 1, t * 0.5f, s * 1.1f, 235, RGB(118, 122, 138), RGB(156, 162, 178), RGB(196, 202, 214), RGB(120, 150, 210), RGB(230, 244, 255), 70);
}

static void draw_portrait(char who, float x, float y, float t) {
    switch (who) {
    case 'E': draw_ember(x, y, 1, t, 1, 1, 255, 3.2f); break;
    case 'W': draw_wick(x, y, 1.3f, t); break;
    case 'M': draw_mira(x, y, 1.2f, t); break;
    case 'V': draw_vessa(x, y, 1.2f, t); break;
    case 'H': draw_hush_face(x, y, 3.2f, t); break;
    case 'C': draw_flame(x, y, -1, t, 3.0f, 255, RGB(226, 70, 44), RGB(255, 150, 70), RGB(255, 226, 190), RGB(255, 80, 40), RGB(60, 20, 16), 120); break;
    default: break;
    }
}
static const char *speaker(char who) {
    switch (who) {
    case 'E': return "Emberling";
    case 'W': return "Old Wick";
    case 'M': return "Mira";
    case 'V': return "Vessa";
    case 'H': return "The Hush";
    case 'C': return "Cinder";
    default: return "";
    }
}

/* draw s word-wrapped to maxw, showing only its first `limit` characters; returns the lines used */
static int wrap_text(TTF_Font *f, const char *s, int limit, int x, int y, int maxw, Col c, int lh) {
    char line[320];
    int rows = 0, used = 0;
    const char *p = s;
    while (*p) {
        int n = 0;
        for (;;) {
            int m = n;
            while (p[m] == ' ') m++;
            while (p[m] && p[m] != ' ') m++;
            if (m == n) break;
            snprintf(line, sizeof line, "%.*s", m, p);
            if (n && eg_text_w(f, line) > maxw) break;
            n = m;
            if (!p[n]) break;
        }
        int show = limit - used;
        if (show > n) show = n;
        if (show > 0) { snprintf(line, sizeof line, "%.*s", show, p); eg_text(f, line, x, y + rows * lh, c, 0); }
        used += n; p += n;
        while (*p == ' ') { p++; used++; }
        rows++;
    }
    return rows;
}

static void draw_power_icon(int k, float x, float y, float s, float t) {
    if (k == 0) {
        eg_ring(x, y + 5 * s, 11 * s, 2.5f * s, alpha(C_GOLD, 200));
        eg_ring(x, y + 12 * s, 15 * s, 2 * s, alpha(C_GOLD, 110));
    } else if (k == 1) {
        for (int i = 0; i < 3; i++) eg_line(x - 44 * s, y - (18 - i * 8) * s, x - 18 * s, y - (18 - i * 8) * s, 3 * s, alpha(C_GOLD, 220 - i * 50));
    } else {
        float fl = sinf(t * 6) * 3 * s;
        tri(x - 6 * s, y - 14 * s, x - 38 * s, y - 26 * s + fl, x - 30 * s, y - 6 * s, RGB(255, 226, 170));
        tri(x + 6 * s, y - 14 * s, x + 38 * s, y - 26 * s + fl, x + 30 * s, y - 6 * s, RGB(255, 226, 170));
    }
    draw_ember(x, y, 1, t, 1, 1, 255, s);
}

/* ---------- scenes ---------- */
static const char *scene_lines[48];
static int scene_n, scene_i, scene_then, scene_world;
static float scene_t;
static void start_level(int L);
static void play_scene(const char *const *a, const char *const *b, int world, int then) {
    scene_n = 0;
    for (; a && *a && scene_n < 48; a++) scene_lines[scene_n++] = *a;
    for (; b && *b && scene_n < 48; b++) scene_lines[scene_n++] = *b;
    scene_i = 0; scene_t = 0; scene_then = then; scene_world = world;
    screen = SCR_SCENE;
}
static void end_scene(void) {
    if (scene_then >= 0) start_level(scene_then);
    else screen = scene_then == GO_SELECT ? SCR_SELECT : scene_then == GO_MEMS ? SCR_MEMS : SCR_TITLE;
}
static void play_ending(int then) {
    int all = shards_found() >= NLEVELS * 3;
    play_scene(SC_END, all ? SC_END_TRUE : SC_END_SOME, 3, then);
    if (sv.ending_seen < (all ? 2 : 1)) { sv.ending_seen = all ? 2 : 1; eg_save(&sv, sizeof sv); }
}

static void draw_scene(void) {
    W = &WORLDS[scene_world];
    title_cam += eg.dt * 18;
    cam_x = title_cam;
    draw_sky(scene_world);
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 120));
    const char *ln = scene_lines[scene_i];
    char who = ln[0];
    const char *txt = ln + 2;
    int n = (int)(scene_t * 55), len = (int)strlen(txt);
    if (who == 'G') {                                /* a new power */
        const char *bar = strchr(txt, '|');
        char name[64];
        snprintf(name, sizeof name, "%.*s", bar ? (int)(bar - txt) : len, txt);
        int k = scene_world, w = 460 < eg.w - 40 ? 460 : eg.w - 40, h = 290, x = (eg.w - w) / 2, y = 54;
        float pop = clampf(scene_t * 3, 0, 1);
        glow(eg.w / 2.0f, y + 90.0f, 200 * pop, RGB(255, 150, 60), 150);
        eg_round(x, y, w, h, 20, RGBA(30, 24, 30, 240));
        eg_frame_round(x, y, w, h, 20, 3, C_GOLD);
        eg_text(eg.f_small, "A new power", eg.w / 2, y + 16, C_DIM, 1);
        draw_power_icon(k, eg.w / 2.0f, y + 104.0f, 2.2f * pop, t_now);
        eg_text(eg.f_big, name, eg.w / 2, y + 176, C_GOLD, 1);
        if (bar) eg_text(eg.f_small, bar + 1, eg.w / 2, y + 236, C_CREAM, 1);
        eg_footer("A  next     START  skip");
        return;
    }
    if (who == 'N') {
        for (int k = 0; k < 6; k++) draw_spark(eg.w * (0.2f + 0.12f * k), 120 + sinf(t_now * 1.3f + k) * 30, t_now + k, 1.2f);
    } else draw_portrait(who, eg.w / 2.0f, (float)eg.h - 158, t_now);
    int bx = 24, by = eg.h - 150, bw = eg.w - 48, bh = 108;
    eg_round(bx, by, bw, bh, 16, RGBA(22, 18, 26, 238));
    eg_frame_round(bx, by, bw, bh, 16, 2, alpha(who == 'H' ? RGB(150, 170, 210) : C_ORANGE, 150));
    const char *nm = speaker(who);
    if (*nm) {
        int tw = eg_text_w(eg.f_small, nm);
        eg_round(bx + 18, by - 16, tw + 28, 30, 10, who == 'H' ? RGB(120, 128, 150) : who == 'C' ? RGB(220, 70, 44) : C_ORANGE);
        eg_text(eg.f_small, nm, bx + 32, by - 12, C_CHAR, 0);
    }
    Col tc = who == 'N' ? RGB(226, 218, 238) : who == 'H' ? RGB(190, 204, 226) : C_CREAM;
    wrap_text(eg.f_small, txt, n, bx + 22, by + 22, bw - 44, tc, 26);
    if (n >= len && fmodf(t_now, 0.8f) < 0.5f) tri(bx + bw - 30.0f, by + bh - 22.0f, bx + bw - 18.0f, by + bh - 22.0f, bx + bw - 24.0f, by + bh - 14.0f, C_ORANGE);
    char b[32];
    snprintf(b, sizeof b, "%d/%d", scene_i + 1, scene_n);
    eg_text(eg.f_tiny, b, bx + bw - 14, by + 8, C_DIM, 2);
    eg_footer("A  next     START  skip");
}

/* ---------- screens ---------- */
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
    float bounce = fabsf(sinf(t_now * 3.2f)) * (cover ? 0 : 26), cx = cover ? eg.w / 2.0f : eg.w / 2.0f - 190;
    float sq = bounce < 3 ? 0.3f : 0;
    draw_ember(cx, (float)gy - bounce, 1, t_now, 1 + sq, 1 - sq * 0.8f, 255, cover ? 3.2f : 2.4f);
    if (cover) {          /* the Ports cover: the middle 360 x 480 of this frame */
        for (int k = 0; k < 5; k++) draw_spark(cx - 120 + k * 60.0f, 190 + (k & 1) * 26.0f, t_now + k, 1.5f);
        shadow_text(eg.f_big, "Emberling", eg.w / 2, 46, RGB(255, 244, 226), 1);
        return;
    }
    shadow_text(eg.f_huge, "Emberling", eg.w / 2, 22, RGB(255, 244, 226), 1);
    shadow_text(eg.f_small, "Relight the Hearthfire", eg.w / 2, 94, RGB(255, 236, 210), 1);
    const char *names[5] = {sv.intro_seen ? "Play" : "New story", "The Hearth", "Memories", "Music", "Reset progress"};
    int x0 = eg.w / 2 - 70, y0 = 136, rh = 44;
    for (int i = 0; i < 5; i++) {
        int y = y0 + i * rh, sel = i == menu_sel;
        eg_round(x0, y, 320, rh - 6, 12, sel ? C_ORANGE : RGBA(30, 27, 34, 210));
        Col tc = sel ? C_CHAR : C_CREAM, vc = sel ? C_CHAR : C_DIM;
        eg_text(eg.f_med, names[i], x0 + 18, y + 4, tc, 0);
        char b[32] = "";
        if (i == 0 && sv.intro_seen) snprintf(b, sizeof b, "%d/%d", shards_found(), NLEVELS * 3);
        if (i == 1) snprintf(b, sizeof b, "%d", sv.bank);
        if (i == 3) snprintf(b, sizeof b, "%s", sv.music ? "< On >" : "< Off >");
        if (i == 4 && reset_armed) snprintf(b, sizeof b, "Press again");
        if (*b) eg_text(eg.f_small, b, x0 + 302, y + 8, vc, 2);
        float ix = x0 + 302 - eg_text_w(eg.f_small, b) - 14.0f;
        if (i == 0 && *b) {
            tri(ix, y + 7, ix + 5, y + 18, ix, y + 29, sel ? C_CHAR : C_ORANGE);
            tri(ix, y + 7, ix - 5, y + 18, ix, y + 29, sel ? C_CHAR : C_ORANGE);
        }
        if (i == 1) {
            eg_line(ix - 6, y + 18, ix + 6, y + 18, 3, sel ? C_CHAR : C_GOLD);
            eg_line(ix, y + 12, ix, y + 24, 3, sel ? C_CHAR : C_GOLD);
        }
    }
    eg_footer(menu_sel == 3 ? "LEFT/RIGHT  change     A  select     SELECT+START  quit" : "A  select     SELECT+START  quit");
}

/* cut a label with "..." so it fits in w pixels */
static const char *fit_text(TTF_Font *f, const char *s, int w) {
    static char out[80];
    snprintf(out, sizeof out, "%s", s);
    if (eg_text_w(f, out) <= w) return out;
    for (int n = (int)strlen(out); n > 1; n--) {
        while (n > 1 && out[n - 1] == ' ') n--;
        snprintf(out + n, sizeof out - n, "...");
        if (eg_text_w(f, out) <= w) return out;
        out[n] = 0;
    }
    return out;
}

static void draw_select(void) {
    int L = sel_level, world = LEVELS[L].world;
    cur = L;
    W = &WORLDS[world];
    title_cam += eg.dt * 30;
    cam_x = title_cam;
    draw_sky(world);
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 90));
    shadow_text(eg.f_big, "Choose a level", eg.w / 2, 6, C_CREAM, 1);
    int cw = (eg.w - 40 - 3 * 10) / 4, ch = 104, y0 = 80;
    for (int c = 0; c < 4; c++) shadow_text(eg.f_tiny, WORLDS[c].name, 20 + c * (cw + 10) + cw / 2, 58, c == world ? C_GOLD : C_CREAM, 1);
    for (int i = 0; i < NLEVELS; i++) {
        int col = LEVELS[i].world, row = i % 3, x = 20 + col * (cw + 10), y = y0 + row * (ch + 8);
        int locked = i + 1 > sv.unlocked, sel = i == L;
        Col bg = sel ? RGB(255, 204, 150) : RGBA(30, 27, 34, 220);
        eg_round(x, y, cw, ch, 14, bg);
        if (sel) eg_frame_round(x, y, cw, ch, 14, 3, C_ORANGE);
        Col tc = sel ? RGB(30, 22, 20) : C_CREAM, dc = sel ? RGB(60, 44, 40) : C_DIM;
        char b[48];
        snprintf(b, sizeof b, "%d-%d", col + 1, row + 1);
        eg_text(eg.f_med, b, x + 12, y + 4, tc, 0);
        if (locked) {
            eg_round(x + cw / 2 - 14, y + 60, 28, 22, 4, dc);
            eg_frame_round(x + cw / 2 - 9, y + 46, 18, 22, 8, 4, dc);
            continue;
        }
        TTF_Font *nf = eg_text_w(eg.f_small, LEVELS[i].name) > cw - 20 ? eg.f_tiny : eg.f_small;
        eg_text(nf, fit_text(nf, LEVELS[i].name, cw - 20), x + 12, y + (nf == eg.f_tiny ? 40 : 36), tc, 0);
        for (int s = 0; s < 3; s++) {
            int got = sv.shards[i] >> s & 1;
            float cx = cw > 150 ? x + cw - 64 + s * 18.0f : x + 20 + s * 18.0f, cy = cw > 150 ? y + 20.0f : y + 72.0f;
            tri(cx, cy - 8, cx + 5, cy, cx, cy + 8, got ? C_ORANGE : alpha(dc, 90));
            tri(cx, cy - 8, cx - 5, cy, cx, cy + 8, got ? RGB(255, 170, 90) : alpha(dc, 70));
        }
        int ty = cw > 150 ? y + 72 : y + 84;
        if (sv.cleared[i]) {
            fmt_time(b, sizeof b, sv.best_ms[i]);
            eg_text(eg.f_tiny, b, x + 12, ty, tc, 0);
            snprintf(b, sizeof b, "%d sparks", sv.best_sparks[i]);
            if (cw > 150) eg_text(eg.f_tiny, b, x + cw - 12, ty, dc, 2);
        } else eg_text(eg.f_tiny, "New", x + 12, ty, sel ? RGB(150, 40, 10) : C_GOLD, 0);
    }
    eg_footer("D-PAD  choose     A  play     X  the Hearth     B  back");
}

static void draw_hearth(void) {
    W = &WORLDS[0];
    eg_clear(RGB(26, 18, 20));
    glow(130, eg.h - 120.0f, 220, RGB(255, 110, 40), 70);
    eg_rect(0, eg.h - 104, 260, 70, RGB(52, 34, 30));
    for (int k = 0; k < 5; k++) eg_round(30 + k * 40, eg.h - 112, 34, 14, 6, RGB(84, 54, 40));
    draw_wick(130, (float)eg.h - 104, 1.3f, t_now);
    shadow_text(eg.f_big, "The Hearth", 20, 8, C_GOLD, 0);
    char b[96];
    snprintf(b, sizeof b, "%d", sv.bank);
    int bw = eg_text_w(eg.f_med, b);
    eg_text(eg.f_med, b, eg.w - 20, 14, C_GOLD, 2);
    draw_spark((float)(eg.w - 36 - bw), 30, t_now, 1.1f);
    if (hearth_msg_t > 0) {
        eg_round(18, 70, 228, 64, 12, RGBA(255, 244, 226, 230));
        tri(110, 132, 130, 132, 124, 150, RGBA(255, 244, 226, 230));
        wrap_text(eg.f_tiny, hearth_msg, 1 << 20, 30, 78, 206, C_CHAR, 18);
    }
    int x = 262, w = eg.w - x - 18, y0 = 62, rh = 46;
    for (int i = 0; i < 5; i++) {
        const Upgrade *u = &UPGRADES[i];
        int y = y0 + i * rh, sel = i == hearth_sel, own = sv.upgrades >> i & 1, need = u->needs && !(sv.upgrades & u->needs);
        eg_round(x, y, w, rh - 6, 10, sel ? C_ORANGE : RGBA(44, 34, 38, 230));
        Col tc = sel ? C_CHAR : own ? C_GOLD : C_CREAM, dc = sel ? RGB(70, 40, 20) : C_DIM;
        eg_text(eg.f_small, u->name, x + 14, y + 2, tc, 0);
        eg_text(eg.f_tiny, u->what, x + 14, y + 22, dc, 0);
        if (own) eg_text(eg.f_small, "Yours", x + w - 14, y + 9, tc, 2);
        else if (need) eg_text(eg.f_tiny, "Needs Heartwood I", x + w - 14, y + 12, dc, 2);
        else {
            snprintf(b, sizeof b, "%d", u->cost);
            int cw = eg_text(eg.f_small, b, x + w - 14, y + 9, sv.bank >= u->cost ? tc : RGB(200, 90, 70), 2);
            float sx = x + w - 26.0f - cw;
            eg_line(sx - 6, y + 20, sx + 6, y + 20, 3, sel ? C_CHAR : C_GOLD);
            eg_line(sx, y + 14, sx, y + 26, 3, sel ? C_CHAR : C_GOLD);
        }
    }
    int py = y0 + 5 * rh + 6;
    eg_text(eg.f_small, "Powers", x + 4, py, C_CREAM, 0);
    for (int k = 0; k < 3; k++) {
        int y = py + 26 + k * 24, has = sv.abilities >> k & 1;
        snprintf(b, sizeof b, "%s", has ? POWER_NAME[k] : "???");
        eg_text(eg.f_tiny, b, x + 4, y, has ? C_GOLD : C_DIM, 0);
        snprintf(b, sizeof b, "%s", has ? POWER_HOW[k] : k == 0 ? "Light the beacon at 1-3" : k == 1 ? "Light the beacon at 2-3" : "Light the beacon at 3-3");
        eg_text(eg.f_tiny, b, x + w, y, C_DIM, 2);
    }
    eg_footer("UP/DOWN  choose     A  buy     B  back");
}

static void draw_mems(void) {
    W = &WORLDS[LEVELS[mem_sel].world];
    title_cam += eg.dt * 20;
    cam_x = title_cam;
    draw_sky(LEVELS[mem_sel].world);
    eg_rect(0, 0, eg.w, eg.h, RGBA(0, 0, 0, 150));
    shadow_text(eg.f_big, "Memories", 20, 6, C_GOLD, 0);
    char b[96];
    snprintf(b, sizeof b, "%d of %d found", shards_found(), NLEVELS * 3);
    eg_text(eg.f_small, b, eg.w - 20, 16, C_CREAM, 2);
    int lx = 18, lw = 214, y0 = 58, rh = 29;
    for (int i = 0; i < NLEVELS; i++) {
        int y = y0 + i * rh, sel = i == mem_sel, open = i < sv.unlocked;
        if (sel) eg_round(lx, y, lw, rh - 3, 8, C_ORANGE);
        snprintf(b, sizeof b, "%d-%d  %s", LEVELS[i].world + 1, i % 3 + 1, open ? LEVELS[i].name : "???");
        Col tc = sel ? C_CHAR : open ? C_CREAM : C_DIM;
        eg_text(eg.f_tiny, fit_text(eg.f_tiny, b, lw - 58), lx + 8, y + 4, tc, 0);
        for (int s = 0; s < 3; s++) {
            float cx = lx + lw - 40 + s * 12.0f, cy = y + 13.0f;
            int got = sv.shards[i] >> s & 1;
            tri(cx, cy - 6, cx + 4, cy, cx, cy + 6, got ? (sel ? C_CHAR : C_ORANGE) : alpha(tc, 60));
            tri(cx, cy - 6, cx - 4, cy, cx, cy + 6, got ? (sel ? C_CHAR : RGB(255, 170, 90)) : alpha(tc, 45));
        }
    }
    int x = lx + lw + 16, w = eg.w - x - 18, bh = 104;
    for (int s = 0; s < 3; s++) {
        int y = 58 + s * (bh + 8), got = sv.shards[mem_sel] >> s & 1;
        eg_round(x, y, w, bh, 12, got ? RGBA(48, 36, 34, 235) : RGBA(30, 28, 34, 200));
        if (got) {
            draw_shard(x + 22.0f, y + 30.0f, t_now + s);
            wrap_text(eg.f_small, MEMS[mem_sel][s], 1 << 20, x + 44, y + 12, w - 58, C_CREAM, 23);
        } else {
            tri(x + 22, y + 18, x + 30, y + 30, x + 22, y + 42, alpha(C_DIM, 80));
            tri(x + 22, y + 18, x + 14, y + 30, x + 22, y + 42, alpha(C_DIM, 60));
            eg_text(eg.f_small, mem_sel < sv.unlocked ? "Still hidden in this level." : "A level you haven't reached yet.", x + 44, y + 14, C_DIM, 0);
        }
    }
    eg_footer(sv.ending_seen ? "UP/DOWN  choose     A  watch the ending     B  back" : "UP/DOWN  choose     B  back");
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
    int w = 400, h = new_power ? 290 : 262, x = (eg.w - w) / 2, y = (eg.h - h) / 2 - 18 + (int)((1 - k) * 30);
    eg_round(x, y, w, h, 18, C_PANEL);
    int last = cur + 1 >= NLEVELS;
    eg_text(eg.f_big, last ? "The last beacon!" : "Beacon lit!", eg.w / 2, y + 12, C_GOLD, 1);
    char b[64], t[32];
    fmt_time(t, sizeof t, (int)(level_time * 1000));
    eg_text(eg.f_huge, t, eg.w / 2, y + 56, C_CREAM, 1);
    if (new_best) eg_text(eg.f_small, "New best time!", eg.w / 2, y + 132, C_ORANGE, 1);
    else { fmt_time(t, sizeof t, sv.best_ms[cur]); snprintf(b, sizeof b, "Best %s", t); eg_text(eg.f_small, b, eg.w / 2, y + 132, C_DIM, 1); }
    snprintf(b, sizeof b, "Sparks %d/%d", sparks_got, sparks_total);
    eg_text(eg.f_med, b, x + 30, y + 164, C_CREAM, 0);
    for (int s = 0; s < shards_total; s++) {
        int got = shard_mask >> s & 1;
        float cx = x + w - 84 + s * 24.0f, cy = y + 178;
        tri(cx, cy - 11, cx + 7, cy, cx, cy + 11, got ? C_ORANGE : RGBA(255, 255, 255, 50));
        tri(cx, cy - 11, cx - 7, cy, cx, cy + 11, got ? RGB(255, 170, 90) : RGBA(255, 255, 255, 35));
    }
    snprintf(b, sizeof b, "+%d sparks to the Hearth (%d saved)", sparks_got, sv.bank);
    eg_text(eg.f_tiny, b, eg.w / 2, y + 206, C_GOLD, 1);
    if (new_power) {
        snprintf(b, sizeof b, "New power: %s", POWER_NAME[new_power - 1]);
        eg_text(eg.f_small, b, eg.w / 2, y + 228, C_ORANGE, 1);
    }
    if (deaths) { snprintf(b, sizeof b, "Tries %d", deaths + 1); eg_text(eg.f_tiny, b, eg.w / 2, y + h - 26, C_DIM, 1); }
    eg_footer(last ? "A  continue     B  choose a level" : "A  next level     B  choose a level");
}

/* ---------- the level check (EMB_CHECK=1) ----------
 * From every place the ember can stand, try walking off and jumps of several
 * heights, standing or running, left, right and straight up, plus whatever
 * the powers allow (a second jump, a dash, gliding, dropping through ledges);
 * see where each one lands. Enemies are left out. */
static unsigned char seen[ROWS][MAXCOLS], got_item[400];
typedef struct { int dir, run, st, jf, dj, dash, down; } Plan;
static Plan plans[600];
static int nplans;
static void add_plan(int dir, int run, int st, int jf, int dj, int dash, int down) {
    if (nplans < 600) plans[nplans++] = (Plan){dir, run, st, jf, dj, dash, down};
}
static void make_plans(int powers) {
    static const int JF[5] = {0, 4, 10, 18, 70}, DJ[5] = {8, 16, 26, 36, 48}, DA[4] = {0, 8, 18, 30};
    nplans = 0;
    for (int dir = -1; dir <= 1; dir++)
        for (int run = 0; run <= 1; run++)
            for (int st = 0; st <= 1; st++) {
                if (!dir && (run || st)) continue;
                for (int j = 0; j < 5; j++) {
                    if (!dir && !JF[j]) continue;
                    add_plan(dir, run, st, JF[j], -1, -1, 0);
                }
                if (powers & AB_GLIDE) add_plan(dir, run, st, 900, -1, -1, 0);
                if (powers & AB_DJ) {
                    for (int k = 0; k < 5; k++) add_plan(dir, run, st, 70, DJ[k], -1, 0);
                    if (dir) { add_plan(dir, run, st, 0, 8, -1, 0); add_plan(dir, run, st, 0, 20, -1, 0); }
                }
                if ((powers & AB_DASH) && dir) {
                    for (int k = 0; k < 4; k++) { add_plan(dir, run, st, 0, -1, DA[k], 0); add_plan(dir, run, st, 70, -1, DA[k], 0); }
                    if (powers & AB_DJ) { add_plan(dir, run, st, 70, 30, 14, 0); add_plan(dir, run, st, 70, 16, 30, 0); add_plan(dir, run, st, 70, 40, 24, 0); }
                }
            }
    for (int dir = -1; dir <= 1; dir++) { add_plan(dir, 0, 0, 1, -1, -1, 1); if (powers & AB_GLIDE) {
            add_plan(dir, 0, 0, 900, -1, -1, 1);
            if (dir) { add_plan(dir, 1, 0, 900, -1, -1, 1); add_plan(dir, 1, 0, 900, 30, -1, 1); add_plan(dir, 1, 0, 900, 60, -1, 1); }
        } }
}
static void mark_items(float l, float t, float r, float b) {
    int lo = 0, hi = nitems;                  /* items are in column order */
    while (lo < hi) { int m = (lo + hi) / 2; if (items[m].x < l - 12) lo = m + 1; else hi = m; }
    for (int i = lo; i < nitems && items[i].x <= r + 12; i++) {
        float sz = items[i].type == '*' ? 11 : 8;
        if (box_hit(l, t, r, b, items[i].x - sz, items[i].y - sz, items[i].x + sz, items[i].y + sz)) got_item[i] = 1;
    }
}
static int reach(int L, int powers, int *sparks, int *shards, int report) {
    static int qc[ROWS * MAXCOLS], qr[ROWS * MAXCOLS];
    build_level(L);
    make_plans(powers);
    memset(seen, 0, sizeof seen);
    memset(got_item, 0, sizeof got_item);
    int qh = 0, qt = 0, goal = 0;
    int sc = (int)(start_x / TILE), sr = (int)((start_y - 1) / TILE);
    seen[sr][sc] = 1; qc[qt] = sc; qr[qt++] = sr;
    while (qh < qt) {
        int c = qc[qh], r = qr[qh++];
        for (int o = -1; o <= 1; o++)
            for (int k = 0; k < nplans; k++) {
                Plan P = plans[k];
                Body b;
                memset(&b, 0, sizeof b);
                b.x = c * TILE + TILE / 2.0f + o * 8; b.y = (r + 1.0f) * TILE; b.face = 1; b.powers = powers;
                if (P.down && !ledge_only_under(&b)) continue;
                b.vx = P.st ? P.dir * (P.run ? RUN : WALK) : 0;
                if (is_solid((int)floorf((b.x - PW / 2.0f) / TILE), r) || is_solid((int)floorf((b.x + PW / 2.0f - 0.01f) / TILE), r)) continue;
                Body t = b;
                phys_step(&t, (Pad){0, 0, 0, 0, 0, 0}, STEP);
                if (!t.ground) continue;
                b.ground = 1;
                int air = 0, sc0 = (int)floorf(b.x / TILE), acts = P.jf > 0 || P.dj >= 0 || P.dash >= 0 || P.down;
                for (int s = 0; s < 1100; s++) {
                    Pad in = {P.dir, s < P.jf || (P.dj >= 0 && s >= P.dj), (s == 0 && P.jf > 0) || s == P.dj, P.run, P.down, s == P.dash};
                    if (!P.jf && P.dj < 0 && (P.dash < 0 || s > P.dash + 30) && (int)floorf(b.x / TILE) != sc0 && b.ground) in.dir = 0;
                    phys_step(&b, in, STEP);
                    if (b.y > ROWS * TILE + 40 || on_spikes(b.x, b.y)) break;
                    float l = b.x - PW / 2.0f, rr = b.x + PW / 2.0f, tp = b.y - PH;
                    mark_items(l, tp, rr, b.y);
                    if (box_hit(l, tp, rr, b.y, goal_x - 22, goal_y - 64, goal_x + 22, goal_y)) goal = 1;
                    if (!b.ground) air = 1;
                    int done = b.ground && (air || (int)floorf(b.x / TILE) != sc0) && fabsf(b.vx) < 1 && s > 2 && (P.dash < 0 || s > P.dash + 30);
                    if (b.ground && air && acts && (P.dj < 0 || s > P.dj) && (P.dash < 0 || s > P.dash)) done = 1;
                    if (done) {
                        int nc = (int)floorf(b.x / TILE), nr = (int)floorf((b.y - 1) / TILE);
                        if (nr >= 0 && nr < ROWS && nc >= 0 && nc < LW && !seen[nr][nc]) { seen[nr][nc] = 1; qc[qt] = nc; qr[qt++] = nr; }
                        break;
                    }
                }
            }
    }
    *sparks = *shards = 0;
    for (int i = 0; i < nitems; i++) {
        if (items[i].type == '*') *shards += got_item[i]; else *sparks += got_item[i];
        if (report && !got_item[i]) printf("  level %d: %s at column %d, row %d can't be reached\n", L + 1, items[i].type == '*' ? "shard" : "spark", (int)(items[i].x / TILE), (int)(items[i].y / TILE));
    }
    return goal;
}
static int check_level(int L) {
    int sp1, sh1, sp7, sh7;
    int goal = reach(L, powers_for(L), &sp1, &sh1, 0);
    reach(L, AB_DJ | AB_DASH | AB_GLIDE, &sp7, &sh7, 1);
    int gated = sh7 - sh1, want_gate = L < 9;
    printf("level %2d %-23s %3d tiles  beacon %s  sparks %d/%d  shards %d/%d on a first visit, %d/%d with every power%s\n", L + 1, LEVELS[L].name, LW,
           goal ? "reached" : "NOT REACHED", sp7, sparks_total, sh1, shards_total, sh7, shards_total, want_gate && gated < 1 ? "  (NO SHARD NEEDS THE NEXT POWER)" : "");
    return goal && sh7 == shards_total && shards_total == 3 && sp7 == sparks_total && (!want_gate || gated >= 1);
}

static void update_magnet(float dt) {
    if (!(sv.upgrades & UP_MAGNET)) return;
    for (int i = 0; i < nitems; i++) {
        Item *it = &items[i];
        if (it->taken || it->type != 'o') continue;
        float dx = pl.x - it->x, dy = pl.y - 10 - it->y, d = dx * dx + dy * dy;
        if (d < 84 * 84) { float k = clampf(dt * 8, 0, 1); it->x += dx * k; it->y += dy * k; }
    }
}
static void update_hush(float dt) {
    if (cur != NLEVELS - 1 || intro_t > 0.4f || dying > 0) return;
    float gap = pl.x - hush_x;
    hush_x += (112 + clampf((gap - 380) * 0.8f, 0, 300)) * dt;       /* it never falls far behind */
    if (pl.x - PW / 2.0f < hush_x - 26) die();
    else if (gap < 200 && eg.frame % 40 == 0) eg_tone(70, 0.4f, EW_NOISE, 0.05f, 0);
}

static const char *const WICK_SAYS[5] = {
    "Heartwood! Your flame will hold out longer now.",
    "More heartwood. You'll be very hard to put out.",
    "Sparks will come to you now. Like moths to a lamp.",
    "This shield takes one hit for you. Lanterns renew it.",
    "Quick feet! Mind the edges.",
};
static char wick_buf[96];
static void hearth_buy(void) {
    const Upgrade *u = &UPGRADES[hearth_sel];
    int bit = 1 << hearth_sel;
    hearth_msg_t = 3.5f;
    if (sv.upgrades & bit) { hearth_msg = "That one's already yours, little one."; eg_tone(300, 0.08f, EW_SQUARE, 0.1f, 0); return; }
    if (u->needs && !(sv.upgrades & u->needs)) { hearth_msg = "Heartwood I comes first. One log at a time."; eg_tone(200, 0.12f, EW_SQUARE, 0.12f, 0); return; }
    if (sv.bank < u->cost) {
        snprintf(wick_buf, sizeof wick_buf, "You need %d more sparks. Every level you finish adds its sparks here.", u->cost - sv.bank);
        hearth_msg = wick_buf;
        eg_tone(200, 0.12f, EW_SQUARE, 0.12f, 0);
        return;
    }
    sv.bank -= u->cost;
    sv.upgrades |= bit;
    eg_save(&sv, sizeof sv);
    hearth_msg = WICK_SAYS[hearth_sel];
    float n[4] = {523, 659, 784, 1047};
    for (int k = 0; k < 4; k++) eg_tone_at(k * 0.08f, n[k], 0.14f, EW_TRI, 0.18f, 0);
    eg_rumble(0.3f, 0.4f, 120);
}

static void leave_clear(int next) {
    int L = cur, last = L + 1 >= NLEVELS;
    int then = last ? GO_TITLE : next ? L + 1 : GO_SELECT;
    sel_level = last || !next ? L : L + 1;
    if (last) {
        if (!sv.scene_seen[L] || (shards_found() >= NLEVELS * 3 && sv.ending_seen < 2)) {
            sv.scene_seen[L] = 1;
            play_ending(GO_TITLE);
            return;
        }
        screen = SCR_SELECT;
        return;
    }
    if (!sv.scene_seen[L]) {
        sv.scene_seen[L] = 1;
        eg_save(&sv, sizeof sv);
        play_scene(SC_AFTER[L], NULL, LEVELS[L].world, then);
        return;
    }
    if (then >= 0) start_level(then);
    else screen = SCR_SELECT;
}

int main(void) {
    if (getenv("EMB_CHECK")) {
        checking = 1;
        int ok = 1;
        for (int L = 0; L < NLEVELS; L++) ok &= check_level(L);
        printf(ok ? "every level can be finished, and every shard reached\n" : "SOME LEVELS FAIL\n");
        return ok ? 0 : 1;
    }
    if (!eg_init("emberling", "Emberling")) return 1;
    Save ld;
    if (eg_load(&ld, sizeof ld) && ld.version == 2) sv = ld;
    if (sv.unlocked < 1 || sv.unlocked > NLEVELS) sv.unlocked = 1;
    const char *seed = getenv("EMB_SEED");
    if (seed) eg_rng = (Uint32)strtoul(seed, NULL, 10) | 1u;
    cover = getenv("EMB_COVER") != NULL;
    if (getenv("EMB_DEMO")) {          /* screenshots: a game well under way (not saved unless something changes) */
        sv.intro_seen = 1; sv.unlocked = 11; sv.bank = 137; sv.abilities = 7; sv.upgrades = UP_HEART1 | UP_MAGNET; sv.ending_seen = 1;
        for (int i = 0; i < 10; i++) { sv.cleared[i] = 1; sv.scene_seen[i] = 1; sv.best_ms[i] = 52000 + i * 7300; sv.best_sparks[i] = 20 + i; sv.shards[i] = i % 3 == 1 ? 3 : 7; }
    }
    const char *pw = getenv("EMB_POWERS");
    if (pw) extra_powers = atoi(pw) & 7;
    const char *lv = getenv("EMB_LEVEL");
    if (lv && atoi(lv) >= 1 && atoi(lv) <= NLEVELS) { sel_level = atoi(lv) - 1; extra_powers |= powers_for(sel_level); start_level(sel_level); }
    const char *sc = getenv("EMB_SCENE");     /* 0 the opening, 1-11 after that level, 12 the ending */
    if (sc && atoi(sc) >= 0 && atoi(sc) <= NLEVELS) {
        int n = atoi(sc);
        if (n == 0) play_scene(SC_INTRO, NULL, 0, GO_TITLE);
        else if (n == NLEVELS) play_ending(GO_TITLE);
        else play_scene(SC_AFTER[n - 1], NULL, LEVELS[n - 1].world, GO_TITLE);
    }
    while (eg_frame()) {
        float dt = eg.dt;
        t_now += dt;
        if (hearth_msg_t > 0) hearth_msg_t -= dt;
        if (screen == SCR_TITLE) {
            if (eg_pressed(EB_UP)) { menu_sel = (menu_sel + 4) % 5; reset_armed = 0; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_pressed(EB_DOWN)) { menu_sel = (menu_sel + 1) % 5; reset_armed = 0; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (menu_sel == 3 && (eg_pressed(EB_LEFT) || eg_pressed(EB_RIGHT))) { sv.music = !sv.music; eg_save(&sv, sizeof sv); eg_tone(440, 0.05f, EW_SQUARE, 0.15f, 0); }
            if (eg_ok() || eg_pressed(EB_START)) {
                int pick = eg_pressed(EB_START) ? 0 : menu_sel;
                eg_tone(700, 0.05f, EW_SQUARE, 0.12f, 0);
                if (pick == 0 && !sv.intro_seen) {
                    sv.intro_seen = 1;
                    eg_save(&sv, sizeof sv);
                    play_scene(SC_INTRO, NULL, 0, 0);
                } else if (pick == 0) {
                    screen = SCR_SELECT;
                    sel_level = 0;
                    for (int i = 0; i < sv.unlocked; i++) if (!sv.cleared[i]) { sel_level = i; break; }
                    if (sv.cleared[sv.unlocked - 1]) sel_level = sv.unlocked - 1;
                } else if (pick == 1) { screen = SCR_HEARTH; hearth_back = SCR_TITLE; hearth_msg_t = 0; }
                else if (pick == 2) { screen = SCR_MEMS; mem_sel = 0; }
                else if (pick == 3) { sv.music = !sv.music; eg_save(&sv, sizeof sv); }
                else if (!reset_armed) { reset_armed = 1; eg_tone(300, 0.1f, EW_TRI, 0.2f, 0); }
                else {
                    int m = sv.music;
                    memset(&sv, 0, sizeof sv);
                    sv.version = 2; sv.unlocked = 1; sv.music = m;
                    eg_save(&sv, sizeof sv);
                    reset_armed = 0;
                    eg_tone(300, 0.2f, EW_TRI, 0.3f, -300);
                }
            }
            eg_clear(C_CHAR);
            if (screen == SCR_TITLE) draw_title();
        } else if (screen == SCR_SELECT) {
            int col = LEVELS[sel_level].world, row = sel_level % 3, moved = 1;
            if (eg_pressed(EB_LEFT) && col > 0) col--;
            else if (eg_pressed(EB_RIGHT) && col < 3) col++;
            else if (eg_pressed(EB_UP) && row > 0) row--;
            else if (eg_pressed(EB_DOWN) && row < 2) row++;
            else moved = 0;
            if (moved) { sel_level = col * 3 + row; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_back()) { screen = SCR_TITLE; eg_tone(400, 0.05f, EW_SQUARE, 0.1f, 0); }
            else if (eg_pressed(EB_X)) { screen = SCR_HEARTH; hearth_back = SCR_SELECT; hearth_msg_t = 0; eg_tone(700, 0.05f, EW_SQUARE, 0.12f, 0); }
            else if (eg_ok() || eg_pressed(EB_START)) {
                if (sel_level + 1 <= sv.unlocked) { eg_tone(880, 0.08f, EW_SQUARE, 0.14f, 300); start_level(sel_level); }
                else eg_tone(160, 0.12f, EW_SQUARE, 0.12f, 0);
            }
            eg_clear(C_CHAR);
            if (screen == SCR_SELECT) draw_select();
        } else if (screen == SCR_HEARTH) {
            if (eg_pressed(EB_UP)) { hearth_sel = (hearth_sel + 4) % 5; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_pressed(EB_DOWN)) { hearth_sel = (hearth_sel + 1) % 5; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_back()) { screen = hearth_back; eg_tone(400, 0.05f, EW_SQUARE, 0.1f, 0); }
            else if (eg_ok()) hearth_buy();
            if (screen == SCR_HEARTH) draw_hearth();
            else { eg_clear(C_CHAR); if (screen == SCR_SELECT) draw_select(); else draw_title(); }
        } else if (screen == SCR_MEMS) {
            if (eg_pressed(EB_UP)) { mem_sel = (mem_sel + NLEVELS - 1) % NLEVELS; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_pressed(EB_DOWN)) { mem_sel = (mem_sel + 1) % NLEVELS; eg_tone(600, 0.03f, EW_SQUARE, 0.1f, 0); }
            if (eg_back()) { screen = SCR_TITLE; eg_tone(400, 0.05f, EW_SQUARE, 0.1f, 0); }
            else if (eg_ok() && sv.ending_seen) play_ending(GO_MEMS);
            eg_clear(C_CHAR);
            if (screen == SCR_MEMS) draw_mems();
            else if (screen == SCR_SCENE) draw_scene();
            else draw_title();
        } else if (screen == SCR_SCENE) {
            scene_t += dt;
            const char *ln = scene_lines[scene_i];
            int len = (int)strlen(ln + 2), shown = (int)(scene_t * 55);
            if (eg_pressed(EB_START)) { eg_tone(500, 0.05f, EW_TRI, 0.12f, 0); end_scene(); }
            else if (eg_ok()) {
                if (ln[0] != 'G' && shown < len) scene_t = 1000;
                else if (ln[0] != 'G' || scene_t > 0.5f) {
                    eg_tone(760, 0.04f, EW_TRI, 0.1f, 0);
                    scene_t = 0;
                    if (++scene_i >= scene_n) end_scene();
                    else if (scene_lines[scene_i][0] == 'G') {
                        float n[5] = {523, 659, 784, 1047, 1319};
                        for (int k = 0; k < 5; k++) eg_tone_at(k * 0.09f, n[k], 0.2f, EW_TRI, 0.18f, 0);
                        eg_rumble(0.4f, 0.6f, 300);
                    }
                }
            } else if (ln[0] != 'G' && ln[0] != 'N' && shown < len && (int)((scene_t - dt) * 55) / 3 != shown / 3)
                eg_tone(ln[0] == 'H' ? 140 : ln[0] == 'W' ? 300 : ln[0] == 'V' ? 520 : ln[0] == 'M' ? 880 : 640, 0.02f, EW_SQUARE, 0.03f, 0);
            eg_clear(C_CHAR);
            if (screen == SCR_SCENE) draw_scene();
            else if (screen == SCR_PLAY) { draw_world(0); draw_hud(); }
            else if (screen == SCR_SELECT) draw_select();
            else if (screen == SCR_MEMS) draw_mems();
            else draw_title();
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
                for (int i = 0; i < 8; i++) if (trail_a[i] > 0) trail_a[i] -= dt * 4;
                if (dying > 0) {
                    if ((dying -= dt) <= 0) { dying = 0; spawn_player(); eg_tone(520, 0.2f, EW_TRI, 0.16f, 400); }
                } else {
                    Pad in = {(eg_held(EB_RIGHT) ? 1 : 0) - (eg_held(EB_LEFT) ? 1 : 0), eg_held(EB_A) || eg_held(EB_B), eg_pressed(EB_A) || eg_pressed(EB_B),
                              eg_held(EB_X) || eg_held(EB_Y), eg_held(EB_DOWN), eg_pressed(EB_L) || eg_pressed(EB_R)};
                    float prev_y = pl.y;
                    acc_t += dt;
                    int ev = 0;
                    while (acc_t >= STEP) {
                        acc_t -= STEP;
                        ev |= phys_step(&pl, in, STEP);
                        in.jump_pressed = 0; in.dash_pressed = 0;
                        level_time += STEP;
                    }
                    if (ev & EV_JUMP) { eg_tone(330, 0.12f, EW_SQUARE, 0.11f, 1100); puff(pl.x, pl.y, 4, RGB(255, 220, 180), 50, 3, 0, 0.3f); }
                    if (ev & EV_AIRJUMP) { eg_tone(440, 0.14f, EW_TRI, 0.14f, 1400); puff(pl.x, pl.y - 4, 10, C_GOLD, 110, 3, 0, 0.35f); }
                    if (ev & EV_DASH) { eg_tone(900, 0.16f, EW_NOISE, 0.1f, -2000); eg_tone(260, 0.14f, EW_SAW, 0.08f, 900); eg_rumble(0.2f, 0.3f, 70); }
                    if (pl.dash_t > 0) {
                        int k = eg.frame % 8;
                        trail_x[k] = pl.x; trail_y[k] = pl.y; trail_a[k] = 1;
                        puff(pl.x - pl.dash_dir * 8, pl.y - 10, 1, C_GOLD, 40, 3, 0, 0.3f);
                    }
                    if (pl.gliding && eg.frame % 6 == 0) puff(pl.x, pl.y - 2, 1, RGB(255, 236, 200), 20, 2, -30, 0.5f);
                    if (ev & EV_DROP) eg_tone(240, 0.08f, EW_TRI, 0.1f, -400);
                    if (ev & EV_SPRING) { eg_tone(220, 0.35f, EW_TRI, 0.2f, 1500); spring_t = 0.2f; eg_rumble(0.2f, 0.4f, 80); }
                    if (ev & EV_HEAD) eg_tone(150, 0.06f, EW_SQUARE, 0.08f, 0);
                    if (ev & EV_LAND) { land_sq = 1; eg_tone(110, 0.05f, EW_NOISE, 0.05f, 0); puff(pl.x, pl.y, 5, W->top, 60, 3, 200, 0.3f); }
                    if (pl.ground && fabsf(pl.vx) > 200 && eg.frame % 5 == 0) puff(pl.x - pl.face * 6, pl.y - 2, 1, C_GOLD, 30, 2, -40, 0.4f);
                    update_foes(dt);
                    update_crumbles(dt);
                    update_magnet(dt);
                    player_vs_world(prev_y);
                    update_hush(dt);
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
                snprintf(b, sizeof b, "%d-%d", LEVELS[cur].world + 1, cur % 3 + 1);
                eg_text(eg.f_huge, b, eg.w / 2, 120, alpha(C_CREAM, a), 1);
                eg_text(eg.f_med, LEVELS[cur].name, eg.w / 2, 196, alpha(C_GOLD, a), 1);
                eg_text(eg.f_small, cur == NLEVELS - 1 ? "The Hush is coming. Keep moving!" : W->name, eg.w / 2, 230, alpha(C_CREAM, a * 3 / 4), 1);
            }
            if (screen == SCR_PAUSE) draw_pause();
        } else if (screen == SCR_PAUSE) {
            if (eg_pressed(EB_UP)) pause_sel = (pause_sel + 2) % 3;
            if (eg_pressed(EB_DOWN)) pause_sel = (pause_sel + 1) % 3;
            if (eg_back() || eg_pressed(EB_START)) screen = SCR_PLAY;
            else if (eg_ok()) {
                if (pause_sel == 0) screen = SCR_PLAY;
                else if (pause_sel == 1) start_level(cur);
                else { screen = SCR_SELECT; sel_level = cur; }
            }
            acc_t = 0;
            eg_clear(C_CHAR);
            if (screen == SCR_SELECT) draw_select();
            else { draw_world(0); draw_hud(); if (screen == SCR_PAUSE) draw_pause(); }
        } else if (screen == SCR_CLEAR) {
            clear_t += dt;
            if (clear_t > 1.0f) {
                if (eg_ok() || eg_pressed(EB_START)) leave_clear(1);
                else if (eg_back()) leave_clear(0);
            }
            eg_clear(C_CHAR);
            if (screen == SCR_CLEAR) { draw_world(dt); draw_hud(); draw_clear(); }
            else if (screen == SCR_PLAY) { draw_world(0); draw_hud(); }
            else if (screen == SCR_SELECT) draw_select();
            else if (screen == SCR_SCENE) draw_scene();
            else draw_title();
        }
        eg_present();
    }
    eg_save(&sv, sizeof sv);
    eg_quit();
    return 0;
}
