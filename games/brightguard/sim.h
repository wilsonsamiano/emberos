/* The shared world, run by whichever device hosts it (also when playing
 * alone). It owns every fight, drop and quest step; players' devices only say
 * what they would like to do. Characters travel with their players: the host
 * sends each one back whenever it changes, and the player's device keeps it. */
#ifndef VW_SIM_H
#define VW_SIM_H
#include "story.h"
#include "craft.h"
#include "net.h"
#include <time.h>

#define MAXPLAYERS 6            /* a world is one party: players and hired companions, six in all */
#define PARTY 6
#define FIRSTMOB 16
#define MAXENT 254
#define TICK 0.05f

/* ---------- a character ---------- */
#define NQUICK 8
#define NHELD 3                 /* swaps under way, see deal.h */
#define NDONE 8
#define NGOODS 8
#define NSHOP 12
#define CHARTXT 3000            /* room for a character as text */
typedef struct { u8 item, n; } Good;
typedef struct { int a, b, peer; u32 pay, paid; u8 ngive, nget, sale; Good give[NGOODS], get[NGOODS]; char with[13]; } Held;      /* a, b: its number, a is 0 when there is none */
typedef struct { int a, b, peer; } Done;
typedef struct { u8 item, n; u32 price; } Ware;
typedef struct {
    char id[20], name[13];                  /* the id is a secret: whoever has it has the character */
    u8 skin, hair, style, job, lvl[NJOBS], weap[NJOBS], arm, charm, bag[NITEMS], q[NQUESTS], qn[NQUESTS], zone;
    u8 quick[NQUICK], seen[NACTS];          /* skills on the quick buttons (act + 1), and those offered a place there already */
    u32 xp[NJOBS], marks, played, found;                  /* found: a bit for each of SIGHTS */
    u8 story, story_n, story_pick;          /* the beat it is at (story.h), monsters counted for it, the answer given */
    u16 trade[NTRADES], fish[NFISH];        /* points in each trade; the heaviest of each fish, 0 while there is none */
    u8 ride; char steed[13];                /* the plumage of its vesperwing, from 1, and what it is called */
    u8 wings;                               /* it has learned to run on the air */
    u8 er[NERRANDS], ern[NERRANDS];         /* folk.h: how far each errand is, and how many for it */
    int x, y;
    Held held[NHELD]; Done done[NDONE]; Ware shop[NSHOP];
} Char;
enum { Q_NONE, Q_ON, Q_READY, Q_DONE };

static void char_new(Char *c, const char *name, u32 r1, u32 r2) {
    memset(c, 0, sizeof *c);
    snprintf(c->id, sizeof c->id, "%08x%08x", r1, r2);
    snprintf(c->name, sizeof c->name, "%s", name);
    for (int j = 0; j < NJOBS; j++) { c->lvl[j] = 1; c->weap[j] = START_WEAPON[j]; }
    c->arm = I_CLOTH; c->marks = 40; c->bag[I_DRAUGHT] = 3; c->bag[I_CLOTH] = 1;
    for (int j = 0; j < NJOBS; j++) c->bag[START_WEAPON[j]] = 1;
    c->zone = Z_TOWN; c->x = TOWN_X * TILE; c->y = TOWN_Y * TILE;
}
/* as text, a "key value value..." line each: easy to look at, and new keys don't break old saves */
static void char_text(const Char *c, char *o, int max) {
    int n = 0;
#define P(...) do { if (n < max) n += snprintf(o + n, (size_t)(max - n), __VA_ARGS__); } while (0)
#define ARR(key, a, cnt) do { P(key); for (int i_ = 0; i_ < (cnt); i_++) P(" %u", (unsigned)(a)[i_]); P("\n"); } while (0)
    P("brightguard 1\nid %s\nname %s\nlook %d %d %d\nbody %d\njob %d 255 0\n", c->id, c->name, c->skin, c->hair, c->style % 3, c->style, c->job);
    ARR("lvl", c->lvl, NJOBS); ARR("xp", c->xp, NJOBS); ARR("weap", c->weap, NJOBS); ARR("bag", c->bag, NITEMS); ARR("q", c->q, NQUESTS); ARR("qn", c->qn, NQUESTS); ARR("quick", c->quick, NQUICK); ARR("seen", c->seen, NACTS);
    P("story %d %d %d\n", c->story, c->story_n, c->story_pick);
    ARR("trade", c->trade, NTRADES); ARR("fish", c->fish, NFISH); ARR("er", c->er, NERRANDS); ARR("ern", c->ern, NERRANDS);
    if (c->ride) P("ride %d %s\nwings %d\n", c->ride, c->steed, c->wings);
    P("wear %d %d\nmarks %u\nplayed %u\nfound %u\non %d %d %d\n", c->arm, c->charm, c->marks, c->played, c->found, c->zone, c->x, c->y);
    for (int k = 0; k < NHELD; k++) if (c->held[k].a) {
        const Held *h = &c->held[k];
        P("held %d %d %d %u %u %d %d %d", h->a, h->b, h->peer, h->pay, h->paid, h->sale, h->ngive, h->nget);
        for (int i = 0; i < h->ngive; i++) P(" %d %d", h->give[i].item, h->give[i].n);
        for (int i = 0; i < h->nget; i++) P(" %d %d", h->get[i].item, h->get[i].n);
        P(" : %s\n", h->with);
    }
    for (int k = 0; k < NDONE; k++) if (c->done[k].a) P("done %d %d %d\n", c->done[k].a, c->done[k].b, c->done[k].peer);
    for (int k = 0; k < NSHOP; k++) if (c->shop[k].n) P("ware %d %d %u\n", c->shop[k].item, c->shop[k].n, c->shop[k].price);
#undef P
#undef ARR
}
static int nums(const char *s, int *v, int max) {
    int n = 0;
    while (n < max) { char *e; long k = strtol(s, &e, 10); if (e == s) break; v[n++] = (int)k; s = e; }
    return n;
}
static int name_ok(const char *s) { int n = 0; for (; *s; s++, n++) if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == ' ' || *s == '-')) return 0; return n > 0 && n <= 12; }
/* reads a character, trusting nothing in it */
static int char_parse(Char *c, const char *t) {
    char_new(c, "?", 0, 0);
    memset(c->bag, 0, sizeof c->bag);
    c->id[0] = 0;
    if (strncmp(t, "brightguard 1", 13) && strncmp(t, "vesperwold 1", 12)) return 0;      /* its first name */
    while (*t) {
        char ln[600];
        int k = 0, v[128] = {0};
        while (*t && *t != '\n') { if (k < 599) ln[k++] = *t; t++; }
        ln[k] = 0;
        if (*t) t++;
        char *a = strchr(ln, ' ');
        if (!a) continue;
        *a++ = 0;
        int n = nums(a, v, 128);
#define ARR(key, f, cnt, lo, hi) if (!strcmp(ln, key)) for (int i = 0; i < n && i < (cnt); i++) f[i] = clampi(v[i], lo, hi)
        if (!strcmp(ln, "id")) { snprintf(c->id, sizeof c->id, "%.16s", a); for (char *p = c->id; *p; p++) if (!strchr("0123456789abcdef", *p)) return 0; }
        else if (!strcmp(ln, "name")) snprintf(c->name, sizeof c->name, "%.12s", a);
        else if (!strcmp(ln, "look")) { c->skin = clampi(v[0], 0, 4); c->hair = clampi(v[1], 0, 5); c->style = clampi(v[2], 0, 2); }
        else if (!strcmp(ln, "body")) c->style = clampi(v[0], 0, 7);       /* (older copies know only the hair) */
        else if (!strcmp(ln, "job")) c->job = clampi(v[0], 0, NJOBS - 1);
        else ARR("lvl", c->lvl, NJOBS, 1, MAXLVL);
        else ARR("xp", c->xp, NJOBS, 0, 99999);
        else ARR("bag", c->bag, NITEMS, 0, 99);
        else ARR("q", c->q, NQUESTS, 0, 3);
        else ARR("qn", c->qn, NQUESTS, 0, 99);
        else ARR("quick", c->quick, NQUICK, 0, NACTS);
        else ARR("trade", c->trade, NTRADES, 0, 999);
        else ARR("fish", c->fish, NFISH, 0, 9999);
        else ARR("seen", c->seen, NACTS, 0, 1);
        else ARR("er", c->er, NERRANDS, 0, ER_DONE);
        else ARR("ern", c->ern, NERRANDS, 0, 99);
        else ARR("weap", c->weap, NJOBS, 0, NITEMS - 1);
        else if (!strcmp(ln, "wear")) { c->arm = clampi(v[0], 0, NITEMS - 1); c->charm = clampi(v[1], 0, NITEMS - 1); }
        else if (!strcmp(ln, "wings")) c->wings = v[0] == 1;
        else if (!strcmp(ln, "ride")) { char *q = strchr(a, ' '); c->ride = (u8)clampi(v[0], 0, NCOATS); snprintf(c->steed, sizeof c->steed, "%.12s", q ? q + 1 : ""); if (!name_ok(c->steed)) snprintf(c->steed, sizeof c->steed, "%s", COATS[c->ride ? c->ride - 1 : 0].name); }
        else if (!strcmp(ln, "story")) { c->story = clampi(v[0], 0, NBEATS); c->story_n = clampi(v[1], 0, 99); c->story_pick = clampi(v[2], 0, 2); }
        else if (!strcmp(ln, "held") && n >= 8 && v[0] > 0 && v[6] >= 0 && v[6] <= NGOODS && v[7] >= 0 && v[7] <= NGOODS && n >= 8 + 2 * (v[6] + v[7])) {
            Held h = {.a = v[0], .b = v[1], .peer = v[2], .pay = (u32)clampi(v[3], 0, 999999), .paid = (u32)clampi(v[4], 0, 999999), .sale = v[5] == 1 && v[6] == 1};
            for (int i = 0; i < v[6] + v[7]; i++) { Good g = {(u8)clampi(v[8 + i * 2], 0, NITEMS - 1), (u8)clampi(v[9 + i * 2], 0, 99)}; if (i < v[6]) h.give[h.ngive++] = g; else h.get[h.nget++] = g; }
            char *q = strstr(a, ": ");
            snprintf(h.with, sizeof h.with, "%.12s", q ? q + 2 : ""); if (!name_ok(h.with)) snprintf(h.with, sizeof h.with, "someone");
            for (int k = 0; k < NHELD; k++) if (!c->held[k].a) { c->held[k] = h; break; }
        }
        else if (!strcmp(ln, "done") && v[0] > 0) { for (int k = 0; k < NDONE; k++) if (!c->done[k].a) { c->done[k] = (Done){v[0], v[1], v[2]}; break; } }
        else if (!strcmp(ln, "ware") && v[0] > 0 && v[0] < NITEMS && v[1] > 0 && v[2] > 0) { for (int k = 0; k < NSHOP; k++) if (!c->shop[k].n) { c->shop[k] = (Ware){(u8)v[0], (u8)clampi(v[1], 1, 99), (u32)clampi(v[2], 1, 999999)}; break; } }
        else if (!strcmp(ln, "marks")) c->marks = (u32)clampi(v[0], 0, 999999);
        else if (!strcmp(ln, "played")) c->played = (u32)clampi(v[0], 0, 2000000000);
        else if (!strcmp(ln, "found")) c->found = (u32)v[0] & ((1u << NSIGHTS) - 1);
        else if (!strcmp(ln, "on") || !strcmp(ln, "in") || !strcmp(ln, "at")) {
            c->zone = clampi(v[0], 0, NZONES - 1); c->x = clampi(v[1], 0, 13000); c->y = clampi(v[2], 0, 13000);
            if (ln[0] != 'o') {                         /* saved before the lands grew: once in version 105 (from "at" to "in"), and again in 106 */
                float k = ln[0] == 'a' ? 1.45f : 1, x = c->x * k, y = c->y * k;
                int tx = (int)x / TILE, ty = (int)y / TILE, X = tx, Y = ty;
                grow_at(c->zone, &X, &Y); x += (X - tx) * TILE; y += (Y - ty) * TILE;
                if (indoors(c->zone)) { x = ZN[c->zone].pr[0].x; y = 0; for (int k_ = 0; k_ < ZN[Z_TOLL].npr; k_++) if (ZN[Z_TOLL].pr[k_].kind == PR_WAYSTONE) { x = ZN[Z_TOLL].pr[k_].x; y = ZN[Z_TOLL].pr[k_].y + 14; break; } }
                if (c->zone == Z_TOWN) y = 0;           /* the streets lie elsewhere now */
                if (find_ground(&ZN[c->zone], &x, &y)) { c->x = (int)x; c->y = (int)y; } else c->x = c->y = 0;      /* (nowhere to stand: the town, below) */
            }
        }
#undef ARR
    }
    for (int j = 0; j < NJOBS; j++) {
        const Item *w = &ITEMS[c->weap[j]];
        if (w->kind != IK_WEAPON || !(w->jobs & JB(j)) || w->lvl > c->lvl[j] || !c->bag[c->weap[j]]) c->weap[j] = START_WEAPON[j];
        if (c->bag[START_WEAPON[j]] == 0) c->bag[START_WEAPON[j]] = 1;
    }
    if (ITEMS[c->arm].kind != IK_ARMOUR || !c->bag[c->arm]) { c->arm = I_CLOTH; c->bag[I_CLOTH] = 1; }
    if (c->charm && (ITEMS[c->charm].kind != IK_CHARM || !c->bag[c->charm])) c->charm = 0;
    if (!can_stand(&ZN[c->zone], (float)c->x, (float)c->y)) { c->zone = Z_TOWN; c->x = TOWN_X * TILE; c->y = TOWN_Y * TILE; }
    return strlen(c->id) == 16 && name_ok(c->name);
}
/* Every job levels on its own, and what any of them has taught stays, whichever
   is worn. A job teaches from the first time it is worn in earnest. */
static inline int trained(const Char *c, int job) { return c->job == job || c->lvl[job] > 1 || c->xp[job] > 0; }
static inline int knows(const Char *c, int act) { for (int j = 0; j < NJOBS; j++) if (trained(c, j) && job_has(j, c->lvl[j], act)) return 1; return 0; }
/* new skills go on the quick buttons while there is room, each offered once */
static void learn(Char *c) {
    for (int own = 1; own >= 0; own--) for (int a = 0; a < NACTS; a++) if (!c->seen[a] && (ACTS[a].job == c->job) == own && knows(c, a)) {     /* the worn job's first */
        c->seen[a] = 1;
        for (int k = 0; k < NQUICK; k++) if (!c->quick[k]) { c->quick[k] = (u8)(a + 1); break; }
    }
}

/* ---------- messages ---------- */
enum { C_HELLO = 1, C_MOVE, C_ENGAGE, C_ACT, C_USE, C_REST, C_CHAT, C_BUY, C_SELL, C_EQUIP, C_JOB, C_SLOT, C_HIRE, C_DISMISS, C_QUEST, C_RETURN, C_CODE, C_FETCH, C_PING, C_WARP, C_STORY, C_FISH, C_PICK, C_MAKE, C_RIDE, C_STABLE, C_SKY, C_TRADE, C_SHOP, C_SAVED, C_ERRAND };
enum { S_WELCOME = 1, S_REFUSE, S_SNAP, S_ME, S_EV, S_LOG, S_CHAR, S_WARP, S_CODE, S_BYE, S_NEXT, S_WORLD, S_FETCHED, S_PONG, S_FISH, S_PICKS, S_TRADE, S_SHOP };
enum { EV_HIT, EV_MISS, EV_HEAL, EV_LEVEL, EV_FX, EV_LINK, EV_BURST, EV_XP, EV_DIE, EV_CRIT, EV_READY, EV_PICK, EV_MAKE, EV_CATCH, EV_MOUNT, EV_FOUND };
enum { LC_SYS, LC_CHAT, LC_GOOD, LC_BAD, LC_FIGHT, LC_LINK };

/* ---------- living things ---------- */
enum { E_NONE, E_PLAYER, E_COMP, E_MOB };
enum { B_BRACE, B_HASTE, B_WARD, B_SLOW, B_AIM, B_STUN, B_KEEN, B_RENEW, B_CLEAR, B_THIN, B_DULL, B_SLEEP, B_CHAIN, NBUFFS };
enum { EF_ENGAGED = 1, EF_REST = 2, EF_DEAD = 4, EF_CAST = 8, EF_MOVE = 16, EF_SWING = 32, EF_RARE = 64, EF_FISH = 128 };
typedef struct {
    u8 type, kind, zone, lvl, skin, hair, style, dir, rest, dead, engaged, moving, linked;
    char name[13];
    float x, y, tx, ty, hx, hy;
    float hp, mp, mhp, mmp, focus, atk, def, mag, delay, swing, next_hit, rest_t, think, dead_t, stuck;
    float buff[NBUFFS], rec[NACTS], threat[FIRSTMOB];
    int range, speed, target, owner, cast, cast_at, fought;
    float cast_t, cast_len, hurt_at, hold;                /* hold: until then no monster comes after this one, who is watching a scene */
    int link_prop, link_by, burst;          /* on monsters: what the last art left open */
    float link_t, burst_t, tele_t;
    Spawn sp;
    int slot;
    u8 aloft;                               /* and it runs on the air; 2: on foot, up at the lamp of a tower */
    u8 riding;                              /* the coat of what it rides, from 1 */
    u8 fishing, meal;                       /* meal: what it ate last, for meal_t more seconds */
    float meal_t;
} Ent;

typedef struct {
    int used, ready, ent, changed;
    Sock fd;
    char ip[24];
    Buf in, out;
    Char c;
    double heard, joined, blob_at, me_at, moved_at, stairs_at, told_at;
    u8 on_stairs;                           /* just come by the stairs: first they step off them */
    int chain;
    float chain_t;
    int code;
    double code_until;
    int fetch_tries;
    int fish_st, fish_k, fish_w;            /* what is on the line: 0 no line, 1 waiting for a bite, 2 hooked */
    double fish_at;                         /* when that ends */
    u32 sent_no, saved_no, need;            /* characters sent, the last one the device has saved, and the one it has to have */
    int hurry;
    double live[NHELD], asked_at;           /* since when each swap runs, if it began in this world and isn't decided */
    int asked, with, looking, ver, agreed, noffer;     /* the living one (+ 1) asked to trade, trading with, at whose bazaar */
    Good offer[NGOODS];
    u32 offer_m;
} Conn;

typedef struct { u32 sparks, wardens; } Realm;       /* what the town remembers: the Beacon's light, wardens beaten */
static struct {
    int on, open, quiet;                              /* open: others may join */
    Ent e[MAXENT];
    Conn c[MAXPLAYERS + 4];                           /* 0 is this device's own player; a few spare to say "full" on */
    Sock lst, udp;
    double now;
    float acc, daytime;
    int tick, placeholder;
    Realm realm;
    char name[32];
    int port;
    double picked[MAXSPOTS];                          /* what has been picked up grows back at this time */
    u8 picks_told;
} W;

static float frnd(void) { static u32 s = 88172645u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; if (W.tick == 1) s += (u32)time(NULL); return (s >> 8) / 16777216.0f; }
static int beacon_level(u32 sparks) { int l = 0; while (l < 9 && sparks >= (u32)(60 * (l + 1) * (l + 2) / 2)) l++; return l; }
static float dist(const Ent *a, const Ent *b) { return hypotf(a->x - b->x, a->y - b->y); }
static int is_party(int i) { return i >= 0 && i < FIRSTMOB && W.e[i].type != E_NONE; }
static int body(const Ent *e) { return e->type == E_MOB ? MOBS[e->kind].radius : 7; }

static void to_all(Msg *m, int zone) {
    for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready && (zone < 0 || W.e[W.c[i].ent].zone == zone)) m_send(m, &W.c[i].out);
}
static void say(int zone, int col, const char *f, ...) __attribute__((format(printf, 3, 4)));
static void say(int zone, int col, const char *f, ...) {
    char s[200]; va_list a; va_start(a, f); vsnprintf(s, sizeof s, f, a); va_end(a);
    Msg m; m_begin(&m, S_LOG); w8(&m, col); wstr(&m, s); to_all(&m, zone);
}
static void inform(Conn *c, int col, const char *f, ...) __attribute__((format(printf, 3, 4)));
static void inform(Conn *c, int col, const char *f, ...) {
    char s[200]; va_list a; va_start(a, f); vsnprintf(s, sizeof s, f, a); va_end(a);
    Msg m; m_begin(&m, S_LOG); w8(&m, col); wstr(&m, s); m_send(&m, &c->out);
}
static void event(int zone, int ev, int src, int dst, int v, int w) { Msg m; m_begin(&m, S_EV); w8(&m, ev); w8(&m, src); w8(&m, dst); w16(&m, v); w8(&m, w); to_all(&m, zone); }
static Conn *conn_of(int ent) { for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready && W.c[i].ent == ent) return &W.c[i]; return NULL; }
static void send_realm(void) { Msg m; m_begin(&m, S_WORLD); w32(&m, W.realm.sparks); w32(&m, W.realm.wardens); w16(&m, (int)(W.daytime * 1000)); to_all(&m, -1); }

/* numbers from job, level and gear */
static void stats(Ent *e) {
    float hp = e->mhp > 0 ? e->hp / e->mhp : 1, mp = e->mmp > 0 ? e->mp / e->mmp : 1;
    int L = e->lvl - 1;
    if (e->type == E_MOB) {
        const Mob *m = &MOBS[e->kind];
        e->mhp = (64 + 34.0f * L) * m->hp; e->atk = (6.5f + 1.95f * L) * m->atk; e->def = (6 + 2.2f * L) * m->def; e->mag = e->atk;
        e->delay = m->delay; e->range = m->radius + 18; e->speed = (int)m->speed;
    } else {
        const Job *j = &JOBS[e->kind];
        e->mhp = j->hp + j->hpl * L; e->mmp = j->mp + j->mpl * L; e->atk = j->atk + j->atkl * L; e->def = j->def + j->defl * L; e->mag = j->mag + j->magl * L;
        Conn *c = e->type == E_PLAYER ? conn_of((int)(e - W.e)) : NULL;
        if (c) {                                        /* the other jobs add to this one: a little of everything, and more of the best head for magic */
            float mag = 0, mp = 0;
            for (int k = 0; k < NJOBS; k++) if (k != e->kind && trained(&c->c, k)) {
                const Job *s = &JOBS[k];
                int l = c->c.lvl[k];
                e->mhp += s->hpl * l * 0.10f; e->atk += s->atkl * l * 0.07f; e->def += s->defl * l * 0.07f; e->mmp += (s->mp + s->mpl * l) * 0.10f;
                mag = fmaxf(mag, s->mag + s->magl * (l - 1)); mp = fmaxf(mp, (float)s->mp + s->mpl * (l - 1));
            }
            e->mag += fmaxf(0, mag - e->mag) * 0.6f; e->mmp += fmaxf(0, mp - e->mmp) * 0.4f;
        }
        int w = e->lvl >= 10 ? 3 : e->lvl >= 5 ? 2 : 1;
        const Item *wp = &ITEMS[START_WEAPON[e->kind] + w - 1], *ar = &ITEMS[e->lvl >= 8 ? I_RING_MAIL : e->lvl >= 3 ? I_PADDED : I_CLOTH], *ch = NULL;
        if (c) { wp = &ITEMS[c->c.weap[e->kind]]; ar = &ITEMS[c->c.arm]; ch = c->c.charm ? &ITEMS[c->c.charm] : NULL; }
        if (c && e->meal) { e->atk += ITEMS[e->meal].a; e->mag += ITEMS[e->meal].a; e->mhp += ITEMS[e->meal].b; }
        e->atk += wp->a; e->mag += wp->b; e->def += ar->a; e->mhp += ar->b;
        if (ch) { e->mhp += ch->b; e->atk += ch == &ITEMS[I_BEAD] ? 0 : ch->a; e->mag += ch == &ITEMS[I_FANG] ? 0 : ch->a; }
        e->delay = j->delay; e->range = j->range; e->speed = 78;
    }
    e->hp = e->mhp * hp; e->mp = e->mmp * mp;
}
static void get_down(Ent *e) { e->riding = e->aloft = 0; }
static void stop_cast(Ent *e) { e->cast = -1; e->cast_t = 0; }
static void disengage(Ent *e) { e->engaged = 0; }

enum { MOB_ROOM = 11 * TILE, ROAD_ROOM = 7, MOB_SEES = 52, BOSS_SEES = 90, FIGHT_ROOM = 220 };      /* how far apart they keep, how many tiles from a road, and from how near they notice you */
static void place_mob(int i) {
    Ent *e = &W.e[i];
    Spawn sp = e->sp;
    int slot = e->slot, zone = e->zone;
    memset(e, 0, sizeof *e);
    e->type = E_MOB; e->sp = sp; e->slot = slot; e->zone = (u8)zone; e->kind = sp.mob; e->cast = -1; e->target = -1;
    const Mob *m = &MOBS[e->kind];
    e->lvl = (u8)(m->l0 + (int)(frnd() * (m->l1 - m->l0 + 0.99f)));
    snprintf(e->name, sizeof e->name, "%s", "");
    /* The best of many spots: well away from the others, from the players, and, for those that come after you, from the road. */
    float best = -1e9f, wide = is_great(e->kind) || indoors(zone) ? 1 : 1.5f, bx = sp.x * TILE + 8, by = sp.y * TILE + 8;
    for (int t = 0; t < 60; t++) {
        float x = (sp.x + (frnd() * 2 - 1) * sp.r * wide) * TILE + 8, y = (sp.y + (frnd() * 2 - 1) * sp.r * wide) * TILE + 8, room = MOB_ROOM;
        int tx = (int)x / TILE, ty = (int)y / TILE, tt = tile_at(&ZN[zone], tx, ty);
        if (x < 0 || y < 0 || !can_land(&ZN[zone], x, y) || tt == T_PATH || tt == T_BRIDGE) continue;
        for (int k = 0; k < MAXENT; k++) if (k != i && W.e[k].type != E_NONE && W.e[k].type != E_COMP && !W.e[k].dead && W.e[k].zone == zone) {
            const Ent *o = &W.e[k];
            float d = o->type == E_MOB ? hypotf(o->hx - x, o->hy - y) : hypotf(o->x - x, o->y - y) * 0.8f;
            if (d < room) room = d;
        }
        if (m->aggro && !is_great(e->kind)) for (int b = -ROAD_ROOM; b <= ROAD_ROOM; b++) for (int a = -ROAD_ROOM; a <= ROAD_ROOM; a++) { int u = tile_at(&ZN[zone], tx + a, ty + b); float d = hypotf((float)a, (float)b) * TILE; if ((u == T_PATH || u == T_BRIDGE) && d < room) room = d; }
        if (room > best) { best = room; bx = x; by = y; }
        if (room >= MOB_ROOM) break;
    }
    e->x = bx; e->y = by;
    e->hx = e->tx = e->x; e->hy = e->ty = e->y;
    stats(e); e->hp = e->mhp;
}
/* The lands hold far more monsters than there is any use in moving about. A group wakes when a player comes within sight of its
 * ground, and is gone again when nobody is near. Those there is one of, and those indoors, are always there. */
enum { WAKES_AT = 900, SLEEPS_AT = 1250 };
static u8 group_up[NZONES][MAXSPAWNS];
static int group_size(const Spawn *s) { return (s->n * 3 + 4) / 5; }
static int always_up(int z, int s) { return z == Z_TOLL || z == Z_ROOMS || is_great(ZN[z].sp[s].mob); }
static int group_wake(int z, int s) {                   /* the first of them, or -1: no room */
    int slot[12], n = 0, need = group_size(&ZN[z].sp[s]);
    for (int i = MAXENT - 1; i >= FIRSTMOB && n < need; i--) if (!W.e[i].sp.n) slot[n++] = i;
    if (n < need) return -1;
    for (int k = 0; k < n; k++) { Ent *e = &W.e[slot[k]]; memset(e, 0, sizeof *e); e->sp = ZN[z].sp[s]; e->zone = (u8)z; e->slot = s; place_mob(slot[k]); }
    group_up[z][s] = 1;
    return slot[0];
}
static void groups_tick(void) {
    for (int z = 0; z < NZONES; z++) {
        int here = 0;
        for (int k = 0; k < FIRSTMOB; k++) here |= W.e[k].type == E_PLAYER && W.e[k].zone == z;
        for (int s = 0; s < ZN[z].nsp; s++) {
            if (always_up(z, s) || (!here && !group_up[z][s])) continue;
            const Spawn *p = &ZN[z].sp[s];
            float best = 1e9f;
            for (int k = 0; k < FIRSTMOB; k++) if (W.e[k].type == E_PLAYER && W.e[k].zone == z) best = fminf(best, hypotf(W.e[k].x - p->x * TILE, W.e[k].y - p->y * TILE));
            if (!group_up[z][s]) { if (best < WAKES_AT) group_wake(z, s); continue; }
            if (best < SLEEPS_AT) continue;
            int busy = 0;
            for (int i = FIRSTMOB; i < MAXENT; i++) busy |= W.e[i].sp.n && W.e[i].zone == z && W.e[i].slot == s && W.e[i].fought;
            if (busy) continue;
            for (int i = FIRSTMOB; i < MAXENT; i++) if (W.e[i].sp.n && W.e[i].zone == z && W.e[i].slot == s) memset(&W.e[i], 0, sizeof W.e[i]);
            group_up[z][s] = 0;
        }
    }
}
/* for trying things out: one of this kind, of the group nearest to x, y, or -1 */
static int group_call(int mob, int zone, float x, float y) {
    int bz = -1, bs = -1;
    float best = 1e18f;
    for (int z = 0; z < NZONES; z++) for (int s = 0; s < ZN[z].nsp; s++) if (ZN[z].sp[s].mob == mob && (zone < 0 || z == zone)) { float d = zone < 0 ? s : hypotf(ZN[z].sp[s].x * TILE - x, ZN[z].sp[s].y * TILE - y); if (d < best) { best = d; bz = z; bs = s; } if (zone < 0) break; }
    if (bz < 0) return -1;
    if (!always_up(bz, bs) && !group_up[bz][bs]) return group_wake(bz, bs);
    for (int i = FIRSTMOB; i < MAXENT; i++) if (W.e[i].sp.n && W.e[i].zone == bz && W.e[i].slot == bs) { place_mob(i); return i; }
    return -1;
}
static void sim_start(const char *name, int open, const Realm *r, float daytime) {
    memset(&W, 0, sizeof W);
    W.lst = W.udp = BADSOCK;
    for (int i = 0; i < LEN(W.c); i++) W.c[i].fd = BADSOCK;
    W.on = 1; W.daytime = daytime; W.port = VW_TCP;
    if (r) W.realm = *r;
    snprintf(W.name, sizeof W.name, "%s", name);
    int i = FIRSTMOB;
    memset(group_up, 0, sizeof group_up);
    for (int z = 0; z < NZONES; z++) for (int s = 0; s < ZN[z].nsp; s++) for (int k = 0; always_up(z, s) && k < group_size(&ZN[z].sp[s]) && i < MAXENT; k++, i++) {
        W.e[i].sp = ZN[z].sp[s]; W.e[i].zone = (u8)z; W.e[i].slot = s;
        place_mob(i);
        if (W.e[i].kind == M_THORNBACK) { W.e[i].type = E_NONE; W.e[i].dead_t = 1e9f; W.placeholder = i; }
    }
    W.open = open;
}
/* let others in: 1 when the door is open */
static int sim_open(void) {
    W.open = 1;
    if (W.lst == BADSOCK) for (int p = VW_TCP; p < VW_TCP + 4 && W.lst == BADSOCK; p++) { W.lst = tcp_listen(p); W.port = p; }
    if (W.udp == BADSOCK) W.udp = udp_open(VW_UDP);
    if (W.lst == BADSOCK) W.open = 0;
    return W.open;
}
static int party_size(void) { int n = 0; for (int i = 0; i < FIRSTMOB; i++) n += W.e[i].type != E_NONE; return n; }
static int nplayers(void) { int n = 0; for (int i = 0; i < FIRSTMOB; i++) n += W.e[i].type == E_PLAYER; return n; }

/* ---------- hurting and helping ---------- */
static void add_threat(Ent *m, int who, float v) { if (is_party(who)) { m->threat[who] += v; if (m->threat[who] < 0) m->threat[who] = 0; } }
static void wake(int mi, int who) {
    Ent *m = &W.e[mi];
    if (m->type != E_MOB || m->dead) return;
    int fresh = !m->fought;
    m->fought = 1; m->rest = 0;
    add_threat(m, who, 1);
    if (fresh) {
        m->next_hit = 0.9f; m->hurt_at = (float)W.now;
        if (MOBS[m->kind].links && !m->linked) for (int i = FIRSTMOB; i < MAXENT; i++) {
            Ent *o = &W.e[i];
            if (i != mi && o->type == E_MOB && !o->dead && !o->fought && o->kind == m->kind && o->zone == m->zone && dist(o, m) < 56) { o->linked = 1; wake(i, who); break; }      /* one friend, not the whole herd */
        }
    }
}
/* what still fits in the bag, beside what is held for a swap: that may come back */
static int room_for(const Char *c, int it) { int n = 99 - c->bag[it]; for (int k = 0; k < NHELD; k++) { const Held *h = &c->held[k]; if (!h->a) continue; for (int i = 0; i < h->ngive; i++) if (h->give[i].item == it) n -= h->give[i].n; for (int i = 0; i < h->nget; i++) if (h->get[i].item == it) n -= h->get[i].n; } return n < 0 ? 0 : n; }
static void give(Conn *c, int item, int n) { int r = room_for(&c->c, item); c->c.bag[item] = (u8)(c->c.bag[item] + (n < r ? n : r)); c->changed = 1; }
static u32 story_print(u32 h) { char s[60]; for (int i = 0; i < NBEATS; i++) { const Beat *b = &STORY[i]; int n = snprintf(s, sizeof s, "%d %d %d %d %d", b->how, b->what, b->need, b->marks, b->xp); h = fnv(h, s, (size_t)n); } return h; }
static u32 errand_print(u32 h) { char s[90]; for (int i = 0; i < NERRANDS; i++) { const Errand *a = &ERRANDS[i]; int n = snprintf(s, sizeof s, "%d %d %d %d %d %d %d %d %d", a->who, a->kind, a->what, a->need, a->lvl, a->from, a->item, a->marks, a->xp); h = fnv(h, s, (size_t)n); } return h; }
static void quest_kill(Conn *c, int mob) {
    const Beat *b = &STORY[c->c.story < NBEATS ? c->c.story : 0];
    if (c->c.story < NBEATS && b->how == BT_KILL && b->what == mob && c->c.story_n < b->need) { c->c.story_n++; c->changed = 1; if (b->need > 1) inform(c, LC_GOOD, "%s: %d of %d.", b->title, c->c.story_n, b->need); }
    for (int q = 0; q < NQUESTS; q++) if (c->c.q[q] == Q_ON && QUESTS[q].mob == mob) {
        c->c.qn[q]++; c->changed = 1;
        if (c->c.qn[q] >= QUESTS[q].need) { c->c.q[q] = Q_READY; inform(c, LC_GOOD, "%s: done. Tell Captain Ysolde in Lanternrest.", QUESTS[q].name); }
        else inform(c, LC_GOOD, "%s: %d of %d.", QUESTS[q].name, c->c.qn[q], QUESTS[q].need);
    }
    for (int i = 0; i < NERRANDS; i++) if (c->c.er[i] == ER_ON && ERRANDS[i].kind == EK_HUNT && ERRANDS[i].what == mob) {
        const Errand *a = &ERRANDS[i];
        c->c.ern[i]++; c->changed = 1;
        if (c->c.ern[i] >= a->need) { c->c.er[i] = ER_READY; inform(c, LC_GOOD, "%s: done. Tell %s.", a->title, NPCS[a->who].name); }
        else inform(c, LC_GOOD, "%s: %d of %d.", a->title, c->c.ern[i], a->need);
    }
}
static void gain_xp(Conn *c, int xp) {
    Char *h = &c->c;
    int j = h->job, up = 0;
    if (h->lvl[j] >= MAXLVL) return;
    h->xp[j] += (u32)xp;
    while (h->lvl[j] < MAXLVL && h->xp[j] >= (u32)xp_need(h->lvl[j])) { h->xp[j] -= (u32)xp_need(h->lvl[j]); h->lvl[j]++; up = 1; }
    if (h->lvl[j] >= MAXLVL) h->xp[j] = 0;
    c->changed = 1;
    event(W.e[c->ent].zone, EV_XP, c->ent, c->ent, xp, 0);
    if (up) {
        Ent *e = &W.e[c->ent];
        e->lvl = h->lvl[j]; stats(e); e->hp = e->mhp; e->mp = e->mmp;
        for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type == E_COMP && W.e[i].owner == c->ent) { W.e[i].lvl = e->lvl; stats(&W.e[i]); W.e[i].hp = W.e[i].mhp; W.e[i].mp = W.e[i].mmp; }
        event(-1, EV_LEVEL, c->ent, c->ent, e->lvl, 0);
        say(-1, LC_GOOD, "%s is now a level %d %s!", h->name, e->lvl, JOBS[j].name);
        if (e->lvl == STABLE_LVL && !h->ride) inform(c, LC_GOOD, "Hollis at the stable, by Lanternrest's east gate, has been asking for you.");
        for (int a = 0; a < NACTS; a++) if (!h->seen[a] && knows(h, a)) inform(c, LC_GOOD, "You learned %s.", ACTS[a].name);
        learn(h);
    }
}
static const char *ename(const Ent *e) { return e->type == E_MOB ? MOBS[e->kind].name : e->name; }
static const char *the(const Ent *e) { return e->type == E_MOB && !is_great(e->kind) ? "the " : ""; }
static const char *The(const Ent *e) { return *the(e) ? "The " : ""; }

static void die(int i, int by) {
    Ent *e = &W.e[i];
    (void)by;
    e->hp = 0; e->dead = 1; e->rest = 0; e->focus = 0; stop_cast(e); disengage(e);
    memset(e->buff, 0, sizeof e->buff);
    event(e->zone, EV_DIE, i, i, 0, 0);
    if (e->type != E_MOB) {
        say(-1, LC_BAD, "%s is knocked out.", e->name);
        e->dead_t = e->type == E_COMP ? 25 : 0;
        for (int m = FIRSTMOB; m < MAXENT; m++) W.e[m].threat[i] = 0;
        return;
    }
    const Mob *mb = &MOBS[e->kind];
    e->dead_t = 2.2f;
    say(e->zone, LC_FIGHT, "%s%s is defeated.", The(e), mb->name);
    int np = 0, top = 1;
    for (int k = 0; k < LEN(W.c); k++) if (W.c[k].used && W.c[k].ready) { Ent *p = &W.e[W.c[k].ent]; if (p->zone == e->zone && dist(p, e) < 420) { np++; if (p->lvl > top) top = p->lvl; } }
    static const float share[] = {1, 1, 0.88f, 0.78f, 0.72f, 0.68f, 0.65f};
    int d = e->lvl - top;
    float base = d <= -5 ? 0 : d < 0 ? 100 + d * 17 : 100 + d * 22;
    if (base > 220) base = 220;
    if (e->kind == M_THORNBACK) base *= 3;
    if (is_boss(e->kind)) base *= 5;
    base *= 1 + 0.02f * beacon_level(W.realm.sparks);
    int before = beacon_level(W.realm.sparks);
    W.realm.sparks += is_boss(e->kind) ? 40 : e->kind == M_THORNBACK ? 15 : 1;
    if (e->kind == M_WARDEN) W.realm.wardens++;
    if (beacon_level(W.realm.sparks) > before) say(-1, LC_GOOD, "The Beacon of Lanternrest burns brighter! It is now at level %d.", before + 1);
    for (int k = 0; k < LEN(W.c); k++) if (W.c[k].used && W.c[k].ready) {
        Conn *c = &W.c[k];
        Ent *p = &W.e[c->ent];
        if (p->zone != e->zone || dist(p, e) >= 420) continue;
        quest_kill(c, e->kind);
        if (d >= 0) { c->chain = c->chain_t > 0 ? c->chain + 1 : 0; c->chain_t = 60; }
        float x = base * share[clampi(np, 1, 6)] * (1 + 0.15f * clampi(c->chain, 0, 6)) * (p->dead ? 0.5f : 1);
        if (x >= 1) { if (c->chain > 0 && d >= 0) inform(c, LC_GOOD, "Chain %d! %d experience.", c->chain, (int)x); else inform(c, LC_GOOD, "%d experience.", (int)x); gain_xp(c, (int)x); }
        int mk = (int)(mb->marks * (0.8f + frnd() * 0.5f));
        c->c.marks += (u32)mk; if (c->c.marks > 999999) c->c.marks = 999999;
        if (frnd() * 100 < mb->dropc) { give(c, mb->drop, 1); inform(c, LC_GOOD, "You find %s and %d marks.", ITEMS[mb->drop].name, mk); }
        else inform(c, LC_SYS, "You find %d marks.", mk);
        if (frnd() * 100 < mb->rarec) { give(c, mb->rare, 1); inform(c, LC_GOOD, "You find %s!", ITEMS[mb->rare].name); }
        c->changed = 1;
    }
    if (e->kind == M_BOAR && W.placeholder && W.e[W.placeholder].type == E_NONE && frnd() < 0.18f) {
        place_mob(W.placeholder);
        say(e->zone, LC_BAD, "The ground shakes. Old Thornback has come to see what all the noise is about.");
    }
    send_realm();
}
static void hurt(int src, int dst, float v, int ev, float hate) {
    Ent *s = &W.e[src], *d = &W.e[dst];
    if (d->dead || d->aloft) return;
    if (v < 1) v = 1;
    if (v > 60000) v = 60000;
    if (d->type != E_MOB) { d->rest = 0; get_down(d); }  /* a blow, and you are standing beside it */
    if (d->type == E_MOB) {                             /* a monster digs in against a crowd, so a party's fights last too */
        int n = 0;
        for (int k = 0; k < FIRSTMOB; k++) n += d->threat[k] > 0;
        if (n > 1) v /= 1 + 0.35f * (n - 1);
    }
    d->buff[B_SLEEP] = 0;
    d->hp -= v; d->hurt_at = (float)W.now;
    d->focus = clampf(d->focus + 4, 0, 300);
    event(d->zone, ev, src, dst, (int)v, 0);
    if (d->type == E_MOB) { wake(dst, src); add_threat(d, src, v * hate); }
    else if (d->cast >= 0 && frnd() < 0.22f) { stop_cast(d); if (d->type == E_PLAYER) say(d->zone, LC_BAD, "%s's casting is interrupted.", d->name); }
    (void)s;
    if (d->hp < 1) die(dst, src);
}
static float defence(const Ent *e) { return e->def * (e->buff[B_BRACE] > 0 ? 1.5f : 1) * (e->buff[B_WARD] > 0 ? 1.25f : 1) * (e->buff[B_THIN] > 0 ? 0.8f : 1); }
static float blow(const Ent *a, const Ent *d, float atk) { float df = defence(d); if (a->buff[B_DULL] > 0) atk *= 0.85f; return atk * atk / (atk + df) * 1.25f * (0.9f + frnd() * 0.2f) * clampf(1 + (a->lvl - d->lvl) * 0.03f, 0.7f, 1.3f); }

static void strike(int i, int t) {
    Ent *e = &W.e[i], *d = &W.e[t];
    e->swing = 0.35f;
    int aimed = e->buff[B_AIM] > 0;
    if (!aimed && frnd() > clampf(0.92f + (e->lvl - d->lvl) * 0.035f, 0.45f, 0.98f)) { event(e->zone, EV_MISS, i, t, 0, 0); wake(t, i); return; }
    float v = blow(e, d, e->atk);
    int crit = frnd() < 0.06f;
    if (aimed) { v *= 2; e->buff[B_AIM] = 0; }
    if (crit) v *= 1.6f;
    e->focus = clampf(e->focus + e->delay * (e->type == E_MOB ? 9 : 10), 0, 300);
    if (e->type != E_MOB && e->focus >= 100 && e->focus - e->delay * 10 < 100 && e->type == E_PLAYER) event(e->zone, EV_READY, i, i, 0, 0);
    hurt(i, t, v, crit ? EV_CRIT : EV_HIT, e->type != E_MOB && e->kind == J_VANGUARD ? 1.7f : 1);
    if (e->buff[B_KEEN] > 0 && !d->dead) hurt(i, t, e->mag * 0.22f + e->delay * 2, EV_HIT, 0.6f);
}
static void heal(int src, int dst, float v) {
    Ent *d = &W.e[dst];
    if (d->dead) return;
    float real = d->mhp - d->hp < v ? d->mhp - d->hp : v;
    d->hp += real;
    event(d->zone, EV_HEAL, src, dst, (int)real, 0);
    for (int m = FIRSTMOB; m < MAXENT; m++) if (W.e[m].type == E_MOB && W.e[m].fought && !W.e[m].dead && W.e[m].zone == d->zone && W.e[m].threat[dst] > 0) add_threat(&W.e[m], src, real * 0.55f);
}
/* why an action can't be done now, or NULL */
static const char *cant(int i, int a, int t) {
    Ent *e = &W.e[i];
    const Act *A = &ACTS[a];
    if (e->dead) return "You are knocked out.";
    if (e->cast >= 0) return "You are already casting.";
    if (e->buff[B_STUN] > 0) return "You are stunned.";
    if (e->rec[a] > 0) return "Not ready yet.";
    if (A->kind == K_ART && e->focus < 100) return "Not enough Focus. Keep hitting.";
    if (A->mp > e->mp) return "Not enough MP. Rest to get it back.";
    if (A->target == TG_SELF || A->target == TG_PARTY) return NULL;
    if (t < 0 || t >= MAXENT || W.e[t].type == E_NONE) return "Choose a target first.";
    Ent *d = &W.e[t];
    if (A->target == TG_ENEMY && (d->type != E_MOB || d->dead)) return "Choose a monster first.";
    if (A->target == TG_ALLY && (d->type == E_MOB || d->dead)) return "That only helps a friend.";
    if (A->target == TG_FALLEN && (d->type == E_MOB || !d->dead)) return "Nobody there needs raising.";
    if (d->zone != e->zone || dist(e, d) > A->range + body(d)) return "Too far away.";
    return NULL;
}
static void land(int i, int a, int t) {
    Ent *e = &W.e[i];
    const Act *A = &ACTS[a];
    e->rec[a] = A->recast; e->swing = 0.45f;
    event(e->zone, EV_FX, i, A->target == TG_SELF || A->target == TG_PARTY ? i : t, a, 0);
    if (A->kind == K_ART) {
        Ent *d = &W.e[t];
        float over = (e->focus - 100) / 200;
        e->focus = 0;
        float v = blow(e, d, e->atk) * A->power * (1 + 0.6f * over);
        if (e->buff[B_AIM] > 0) { v *= 1.6f; e->buff[B_AIM] = 0; }
        say(e->zone, LC_FIGHT, "%s%s uses %s on %s%s for %d.", The(e), ename(e), A->name, the(d), ename(d), (int)v);
        int prev = d->link_t > 0 && d->link_by != i ? d->link_prop : 0, el = prev ? link_of(prev, A->prop) : 0;
        if (A->fx == FX_STUN) { d->buff[B_STUN] = is_boss(d->kind) ? 1.5f : 2.5f; if (d->cast >= 0 || d->tele_t > 0) { stop_cast(d); d->tele_t = 0; d->focus = 0; say(e->zone, LC_GOOD, "%s%s is stunned and stops what it was doing.", The(d), ename(d)); } }
        if (A->fx == FX_SLOW) d->buff[B_SLOW] = 12;
        hurt(i, t, v, EV_CRIT, e->kind == J_VANGUARD ? 1.8f : 1);
        if (!d->dead) {
            if (el) {
                event(e->zone, EV_LINK, i, t, el, 0);
                say(e->zone, LC_LINK, "Link: %s! %s spells Burst now.", LINKS[el], ELEMS[el]);
                d->burst = el; d->burst_t = 7;
                hurt(i, t, v * 0.65f, EV_LINK, 0.6f);
            }
            d->link_prop = A->prop; d->link_by = i; d->link_t = 8;
        }
        return;
    }
    e->mp -= A->mp;
    float mag = e->mag * A->power;
    switch (A->fx) {
    case FX_DMG: {
        Ent *d = &W.e[t];
        float v = mag * (0.92f + frnd() * 0.16f) * clampf(1 + (e->lvl - d->lvl) * 0.04f, 0.6f, 1.25f);
        int burst = d->burst_t > 0 && d->burst == A->elem;
        if (burst) { v *= 1.6f; d->burst_t = 0; event(e->zone, EV_BURST, i, t, A->elem, 0); }
        say(e->zone, burst ? LC_LINK : LC_FIGHT, "%s%s casts %s on %s%s for %d.%s", The(e), ename(e), A->name, the(d), ename(d), (int)v, burst ? " Burst!" : "");
        hurt(i, t, v, burst ? EV_BURST : EV_HIT, 1);
        break; }
    case FX_HEAL:
        if (A->target == TG_PARTY) { for (int k = 0; k < FIRSTMOB; k++) if (is_party(k) && W.e[k].zone == e->zone && dist(e, &W.e[k]) < 150) heal(i, k, mag); }
        else heal(i, t, mag);
        say(e->zone, LC_FIGHT, "%s casts %s%s%s.", e->name, A->name, A->target == TG_PARTY ? "" : " on ", A->target == TG_PARTY ? "" : W.e[t].name);
        break;
    case FX_TAUNT: {
        Ent *d = &W.e[t];
        float top = 0;
        wake(t, i);
        for (int k = 0; k < FIRSTMOB; k++) if (d->threat[k] > top) top = d->threat[k];
        d->threat[i] = top * 1.15f + 20 + e->lvl * 6;
        say(e->zone, LC_FIGHT, "%s taunts %s%s.", e->name, the(d), ename(d));
        break; }
    case FX_BRACE: e->buff[B_BRACE] = A->power; break;
    case FX_HASTE: W.e[t].buff[B_HASTE] = A->power; if (t != i) say(e->zone, LC_FIGHT, "%s casts %s on %s.", e->name, A->name, W.e[t].name); break;
    case FX_AIM: e->buff[B_AIM] = A->power; break;
    case FX_KEEN: case FX_RENEW: case FX_CLEAR: W.e[t].buff[A->fx == FX_KEEN ? B_KEEN : A->fx == FX_RENEW ? B_RENEW : B_CLEAR] = A->power; say(e->zone, LC_FIGHT, "%s casts %s on %s.", e->name, A->name, W.e[t].name); break;
    case FX_THIN: case FX_DULL: case FX_SLEEP: {
        Ent *d = &W.e[t];
        wake(t, i); add_threat(d, i, 12);
        if (A->fx == FX_SLEEP && is_great(d->kind)) { say(e->zone, LC_BAD, "%s%s is not the sleeping kind.", The(d), ename(d)); break; }
        d->buff[A->fx == FX_THIN ? B_THIN : A->fx == FX_DULL ? B_DULL : B_SLEEP] = A->power;
        if (A->fx == FX_SLEEP) { d->tele_t = 0; d->moving = 0; }
        say(e->zone, LC_FIGHT, "%s%s %s.", The(d), ename(d), A->fx == FX_THIN ? "loses some of its armour" : A->fx == FX_DULL ? "hits less hard" : "falls asleep");
        break; }
    case FX_QUICK: e->buff[B_CHAIN] = A->power; break;
    case FX_FEINT: for (int m = FIRSTMOB; m < MAXENT; m++) W.e[m].threat[i] *= 0.3f; break;
    case FX_WARD: W.e[t].buff[B_WARD] = A->power; say(e->zone, LC_FIGHT, "%s casts Ward on %s.", e->name, W.e[t].name); break;
    case FX_SLOW: W.e[t].buff[B_SLOW] = A->power; wake(t, i); add_threat(&W.e[t], i, 15); say(e->zone, LC_FIGHT, "%s%s is slowed.", The(&W.e[t]), ename(&W.e[t])); break;
    case FX_RAISE: { Ent *d = &W.e[t]; if (d->dead) { d->dead = 0; d->hp = d->mhp * A->power; d->mp = d->mmp * 0.3f; say(-1, LC_GOOD, "%s raises %s.", e->name, d->name); } break; }
    }
}
static const char *begin_act(int i, int a, int t) {
    Ent *e = &W.e[i];
    const Act *A = &ACTS[a];
    if (A->target == TG_SELF || A->target == TG_PARTY) t = i;
    const char *no = cant(i, a, t);
    if (no) return no;
    e->rest = 0;
    if (A->cast > 0 && e->buff[B_CHAIN] <= 0) { e->cast = a; e->cast_at = t; e->cast_t = e->cast_len = A->cast * (e->buff[B_HASTE] > 0 ? 0.8f : 1); }
    else land(i, a, t);
    return NULL;
}
static void face(Ent *e, float dx, float dy) { e->dir = fabsf(dx) > fabsf(dy) ? (dx < 0 ? 2 : 3) : (dy < 0 ? 1 : 0); }

/* ---------- companions ---------- */
static void comp_think(int i) {
    Ent *e = &W.e[i], *o = &W.e[e->owner];
    if (e->dead) return;
    int tgt = -1;
    if (o->engaged && o->target >= FIRSTMOB && W.e[o->target].type == E_MOB && !W.e[o->target].dead && W.e[o->target].zone == e->zone) tgt = o->target;
    for (int m = FIRSTMOB; m < MAXENT && tgt < 0; m++) if (W.e[m].type == E_MOB && W.e[m].fought && !W.e[m].dead && W.e[m].buff[B_SLEEP] <= 0 && W.e[m].zone == e->zone && dist(&W.e[m], o) < 180) for (int k = 0; k < FIRSTMOB; k++) if (W.e[m].threat[k] > 0) { tgt = m; break; }
    e->target = tgt; e->engaged = tgt >= 0;
    e->rest = !e->engaged && o->rest;
    if (e->cast >= 0) return;
    /* a healer looks after everyone first */
    if (e->kind == J_MENDER) {
        int worst = -1, fallen = -1, hurtn = 0;
        float w = 0.62f;
        for (int k = 0; k < FIRSTMOB; k++) if (is_party(k) && W.e[k].zone == e->zone && dist(e, &W.e[k]) < 130) {
            if (W.e[k].dead) { fallen = k; continue; }
            float r = W.e[k].hp / W.e[k].mhp;
            if (r < 0.65f) hurtn++;
            if (r < w) { w = r; worst = k; }
        }
        if (hurtn >= 3 && e->lvl >= 10 && !begin_act(i, A_MENDALL, i)) return;
        if (worst >= 0 && ((w < 0.4f && e->lvl >= 8 && !begin_act(i, A_MEND2, worst)) || !begin_act(i, A_MEND, worst))) return;
        if (fallen >= 0 && e->lvl >= 6 && !begin_act(i, A_RAISE, fallen)) return;
        if (tgt >= 0 && e->lvl >= 4 && e->mp > e->mmp * 0.6f) for (int k = 0; k < FIRSTMOB; k++) if (is_party(k) && W.e[tgt].threat[k] > 0 && W.e[tgt].target == k && W.e[k].buff[B_WARD] <= 0 && !begin_act(i, A_WARD, k)) return;
    }
    if (e->kind == J_RED) {                             /* patches people up, then makes the fight a kinder one */
        int worst = -1, mender = 0;
        float w = 0.45f;
        for (int k = 0; k < FIRSTMOB; k++) if (is_party(k) && !W.e[k].dead && W.e[k].zone == e->zone && dist(e, &W.e[k]) < 130) { float r = W.e[k].hp / W.e[k].mhp; if (r < w) { w = r; worst = k; } mender |= W.e[k].type == E_COMP && W.e[k].kind == J_MENDER; }
        if (worst >= 0 && (!mender || w < 0.3f) && e->lvl >= 2 && !begin_act(i, e->lvl >= 12 ? A_MEND2 : A_MEND, worst)) return;
        if (tgt >= 0 && W.e[tgt].fought && e->mp > e->mmp * 0.3f) {
            Ent *d = &W.e[tgt];
            if (d->hp > d->mhp * 0.5f && d->buff[B_THIN] <= 0 && !begin_act(i, A_MOTH, tgt)) return;
            if (d->hp > d->mhp * 0.5f && e->lvl >= 3 && d->buff[B_DULL] <= 0 && !begin_act(i, A_DULL, tgt)) return;
            if (o->dead) return;
            if (e->lvl >= 9 && o->mmp > 60 && o->mp < o->mmp * 0.7f && o->buff[B_CLEAR] <= 0 && !begin_act(i, A_CLEAR, e->owner)) return;
            if (e->lvl >= 7 && o->buff[B_HASTE] <= 0 && !begin_act(i, A_SWIFT, e->owner)) return;
            if (e->lvl >= 4 && e->mp > e->mmp * 0.5f && o->buff[B_KEEN] <= 0 && !begin_act(i, A_KEEN, e->owner)) return;
        }
    }
    if (tgt < 0) return;
    Ent *d = &W.e[tgt];
    if (e->kind == J_VANGUARD) { if (d->target != i && d->fought) begin_act(i, A_TAUNT, tgt); if (e->hp < e->mhp * 0.5f && e->lvl >= 4) begin_act(i, A_BRACE, i); }
    if (e->kind == J_DUELIST && e->lvl >= 3 && d->hp > d->mhp * 0.6f) begin_act(i, A_QUICK, i);
    if (e->kind == J_STRIDER && e->lvl >= 3) begin_act(i, A_AIM, i);
    if (e->focus >= 100) {
        /* close a Link that is open; else wait a little for the player to open one, and open one at 180 */
        int best = -1, plain = -1;
        for (int a = 0; a < NACTS; a++) if (ACTS[a].kind == K_ART && ACTS[a].job == e->kind && ACTS[a].lvl <= e->lvl && !cant(i, a, tgt)) {
            if (a == A_BASH && (d->cast >= 0 || d->tele_t > 0)) { begin_act(i, a, tgt); return; }
            plain = a;
            if (d->link_t > 0 && d->link_by != i && link_of(d->link_prop, ACTS[a].prop)) best = a;
        }
        if (best >= 0) { begin_act(i, best, tgt); return; }
        if (plain >= 0 && (e->focus >= 180 || d->hp < d->mhp * 0.2f) && !(e->kind == J_VANGUARD && is_boss(d->kind) && e->focus < 280)) { begin_act(i, plain, tgt); return; }
    }
    if (e->kind == J_KINDLER && d->fought && d->threat[i] < 1e6f) {
        int pick = -1;
        static const u8 nukes[] = {A_FROST2, A_EMBER2, A_STORM, A_FROST, A_EMBER};
        for (int k = 0; k < LEN(nukes); k++) if (ACTS[nukes[k]].lvl <= e->lvl && !cant(i, nukes[k], tgt)) {
            if (d->burst_t > 1 && ACTS[nukes[k]].elem == d->burst) { pick = nukes[k]; break; }
            if (pick < 0) pick = nukes[k];
        }
        int tanked = d->target != i;
        if (pick >= 0 && tanked && (d->burst_t > 1 || e->mp > e->mmp * 0.35f) && (d->burst_t > 1 || frnd() < 0.35f)) begin_act(i, pick, tgt);
    }
}
static void walk_to(Ent *e, float x, float y, float sp) {
    float dx = x - e->x, dy = y - e->y, l = hypotf(dx, dy);
    if (l < 1) { e->moving = 0; return; }
    float ox = e->x, oy = e->y, s = sp * TICK;
    if (s > l) s = l;
    if (e->aloft == 2) perch_move(e->zone, &e->x, &e->y, dx / l * s, dy / l * s); else (e->aloft ? air_move : slide_move)(&ZN[e->zone], &e->x, &e->y, dx / l * s, dy / l * s);
    e->moving = hypotf(e->x - ox, e->y - oy) > 0.2f;
    e->stuck = e->moving ? 0 : e->stuck + TICK;
    face(e, dx, dy);
}
static void comp_tick(int i) {
    Ent *e = &W.e[i], *o = &W.e[e->owner];
    if (o->type != E_PLAYER) { e->type = E_NONE; return; }
    if (e->dead) { e->dead_t -= TICK; int fight = 0; for (int m = FIRSTMOB; m < MAXENT; m++) if (W.e[m].fought && !W.e[m].dead && W.e[m].type == E_MOB && W.e[m].zone == e->zone) fight = 1; if (e->dead_t <= 0 && !fight) { e->dead = 0; e->hp = e->mhp * 0.5f; e->mp = e->mmp * 0.5f; } if (e->dead) return; }
    if (e->zone != o->zone || dist(e, o) > (o->riding ? 300 : 240) || e->stuck > 1.5f) { e->zone = o->zone; e->x = o->x; e->y = o->y; e->stuck = 0; stop_cast(e); }
    if (e->aloft && !o->aloft && !can_land(&ZN[e->zone], e->x, e->y)) { e->x = o->x; e->y = o->y; }
    if (o->aloft && e->engaged) { e->engaged = 0; e->target = -1; stop_cast(e); }
    if (o->aloft && !e->aloft) for (int m = FIRSTMOB; m < MAXENT; m++) W.e[m].threat[i] = 0;
    e->aloft = o->aloft;
    e->riding = o->riding && !e->engaged ? (u8)(1 + (e->kind * 3 + 1) % NCOATS) : 0;
    if (e->cast >= 0 || e->buff[B_STUN] > 0) { e->moving = 0; return; }
    int k = 0;
    for (int j = 0; j < i; j++) k += W.e[j].type == E_COMP;
    if (e->engaged && e->target >= 0) {
        Ent *d = &W.e[e->target];
        float want = e->kind == J_STRIDER || e->kind == J_KINDLER || e->kind == J_MENDER ? 78 : e->range + body(d) - 10, l = dist(e, d);
        if (l > want + 3) walk_to(e, d->x, d->y, e->speed); else { e->moving = 0; face(e, d->x - e->x, d->y - e->y); }
    } else {
        static const float ox[] = {-16, 16, -8, 24, 0}, oy[] = {14, 12, 26, 26, 30};
        float wide = e->riding ? 2.1f : 1, tx = o->x + ox[k % 5] * wide, ty = o->y + oy[k % 5] * wide;
        if (!e->aloft && !can_stand(&ZN[e->zone], tx, ty)) { tx = o->x; ty = o->y; }
        float l = hypotf(tx - e->x, ty - e->y);
        if (e->aloft == 2) { float cx, cy, a = 0.5f + (k % 5) * 0.45f; if (perch_mid(e->zone, o->x, o->y, &cx, &cy) >= 0) { float g = atan2f(o->y - cy, o->x - cx) + (k & 1 ? -a : a); tx = cx + cosf(g) * 45; ty = cy + sinf(g) * 45; l = hypotf(tx - e->x, ty - e->y); } }
        if (l > 14 || (l > 5 && e->moving)) walk_to(e, tx, ty, e->aloft == 2 ? 80 : e->aloft ? l > 50 ? FLY_SPEED * 1.25f : FLY_SPEED : e->riding ? l > 50 ? RIDE_SPEED * 1.3f : RIDE_SPEED : l > 40 ? 105 : 80); else e->moving = 0;
    }
}
/* ---------- monsters ---------- */
static void mob_special(int i, int t) {
    Ent *e = &W.e[i], *d = &W.e[t];
    const Mob *m = &MOBS[e->kind];
    e->focus = 0; e->swing = 0.5f;
    if (is_boss(e->kind)) {
        say(e->zone, LC_BAD, "%s", BOSS_BLOWS[e->kind]);
        for (int k = 0; k < FIRSTMOB; k++) if (is_party(k) && !W.e[k].dead && W.e[k].zone == e->zone && dist(e, &W.e[k]) < 92) hurt(i, k, blow(e, &W.e[k], e->atk) * 2.4f, EV_CRIT, 0);
        return;
    }
    say(e->zone, LC_FIGHT, "%s%s uses %s on %s.", The(e), m->name, m->special, d->name);
    float v = blow(e, d, e->atk) * (e->kind == M_THORNBACK ? 2.0f : 1.6f);
    if (m->magic) v = e->mag * 1.5f;
    hurt(i, t, v, EV_CRIT, 0);
    if (e->kind == M_BAT || e->kind == M_BAT2 || e->kind == M_WISP || e->kind == M_BELL) e->hp = clampf(e->hp + v, 0, e->mhp);
}
static void mob_calm(Ent *e) { e->fought = 0; e->linked = 0; e->target = -1; memset(e->threat, 0, sizeof e->threat); e->rest = 1; e->focus = 0; e->tele_t = 0; e->link_t = e->burst_t = 0; }
/* is this player, or anyone at their side, being fought? */
static int in_a_fight(int who) {
    for (int m = FIRSTMOB; m < MAXENT; m++) {
        const Ent *o = &W.e[m];
        if (o->type != E_MOB || !o->fought || o->dead || o->zone != W.e[who].zone || dist(o, &W.e[who]) > FIGHT_ROOM) continue;
        for (int k = 0; k < FIRSTMOB; k++) if (o->threat[k] > 0 && is_party(k)) return 1;
    }
    return 0;
}
static void mob_tick(int i) {
    Ent *e = &W.e[i];
    const Mob *m = &MOBS[e->kind];
    if (e->buff[B_STUN] > 0 || e->buff[B_SLEEP] > 0) { e->moving = 0; return; }
    float slow = e->buff[B_SLOW] > 0 ? 0.6f : 1;
    if (!e->fought) {
        if (e->rest) {                                  /* walk home, healing */
            e->hp = clampf(e->hp + e->mhp * 0.15f * TICK, 0, e->mhp);
            walk_to(e, e->hx, e->hy, e->speed * 1.4f);
            if (e->stuck > 2) { e->x = e->hx; e->y = e->hy; }
            if (hypotf(e->x - e->hx, e->y - e->hy) < 6) { e->rest = 0; e->hp = e->mhp; }
            return;
        }
        if (m->aggro && (W.tick + i) % 6 == 0) for (int k = 0; k < FIRSTMOB; k++) {
            Ent *p = &W.e[k];
            if (p->type != E_PLAYER || p->dead || p->riding || W.now < p->hold || p->zone != e->zone || p->lvl >= e->lvl + 4) continue;
            float see = is_boss(e->kind) ? BOSS_SEES : MOB_SEES;
            if (dist(p, e) < see + 60 && in_a_fight(k)) { p->hold = fmaxf(p->hold, (float)W.now + 5); continue; }      /* nobody barges into a fight, nor right after it */
            if (dist(p, e) < see) { say(e->zone, LC_BAD, "%s%s has noticed %s.", The(e), m->name, p->name); wake(i, k); break; }
        }
        if ((e->think -= TICK) <= 0) {
            e->think = 2 + frnd() * 6;
            float a = frnd() * 6.283f, r = frnd() * 34;
            e->tx = e->hx + cosf(a) * r; e->ty = e->hy + sinf(a) * r;
        }
        if (hypotf(e->tx - e->x, e->ty - e->y) > 3 && e->stuck < 0.5f && !is_boss(e->kind)) walk_to(e, e->tx, e->ty, e->speed * 0.4f); else { e->moving = 0; e->stuck = 0; }
        return;
    }
    int t = -1;
    float top = 0;
    for (int k = 0; k < FIRSTMOB; k++) if (e->threat[k] > 0) {
        if (!is_party(k) || W.e[k].dead || W.e[k].zone != e->zone) { e->threat[k] = 0; continue; }
        float v = e->threat[k] * (k == e->target ? 1.1f : 1);
        if (v > top) { top = v; t = k; }
    }
    if (t < 0 || hypotf(e->x - e->hx, e->y - e->hy) > (is_boss(e->kind) ? 200 : 330) || (e->stuck > 4)) { mob_calm(e); e->stuck = 0; return; }
    e->target = t;
    Ent *d = &W.e[t];
    if (e->tele_t > 0) {                                /* a heavy blow on its way: time to stun it or step back */
        e->moving = 0;
        if ((e->tele_t -= TICK) <= 0) { e->tele_t = 0; mob_special(i, t); }
        return;
    }
    float l = dist(e, d);
    if (l > e->range - 2) walk_to(e, d->x, d->y, e->speed * slow); else { e->moving = 0; e->stuck = 0; face(e, d->x - e->x, d->y - e->y); }
    if ((e->next_hit -= TICK * slow) <= 0 && l <= e->range + 6) {
        e->next_hit = e->delay;
        if (e->focus >= 100) {
            if (is_boss(e->kind)) { e->tele_t = 3; say(e->zone, LC_BAD, "%s", BOSS_WARNS[e->kind]); }
            else mob_special(i, t);
        } else strike(i, t);
    }
}
static void ent_tick(int i) {
    Ent *e = &W.e[i];
    if (e->type == E_NONE) { if (i >= FIRSTMOB && e->dead_t > 0 && e->dead_t < 1e8f && (e->dead_t -= TICK) <= 0) place_mob(i); return; }
    if (e->type == E_MOB && e->dead) { if ((e->dead_t -= TICK) <= 0) { e->type = E_NONE; e->dead_t = e->kind == M_THORNBACK ? 2e9f : (float)MOBS[e->kind].respawn; } return; }
    if (e->swing > 0) e->swing -= TICK;
    for (int b = 0; b < NBUFFS; b++) if (e->buff[b] > 0) e->buff[b] -= TICK;
    if (e->link_t > 0) e->link_t -= TICK;
    if (e->burst_t > 0) e->burst_t -= TICK;
    if (e->type == E_MOB) { mob_tick(i); return; }
    for (int a = 0; a < NACTS; a++) if (e->rec[a] > 0) e->rec[a] -= TICK;
    if (e->type == E_COMP) { if ((e->think -= TICK) <= 0) { e->think = 0.4f; comp_think(i); } comp_tick(i); if (e->type == E_NONE) return; }
    if (e->dead) return;
    if (e->type == E_PLAYER && !e->engaged) {
        Conn *c = conn_of(i);
        int s = c ? sight_near(e->zone, e->x, e->y, c->c.found) : -1;
        if (s >= 0) {
            c->c.found |= 1u << s; c->c.marks += (u32)sight_marks(s); c->changed = 1;
            event(e->zone, EV_FOUND, i, i, s, 0);
            inform(c, LC_GOOD, "%s", SIGHTS[s].line); inform(c, LC_GOOD, "You find %d marks.", sight_marks(s));
            gain_xp(c, sight_xp(s));
            if (c->c.found == (1u << NSIGHTS) - 1) { c->c.marks += 2000; inform(c, LC_GOOD, "You have found every hidden place in the land. 2000 marks."); }
        }
    }
    /* getting better: slowly out of a fight, properly when resting, quickly in town */
    int calm = W.now - e->hurt_at > 6 && !e->engaged;
    e->rest_t += TICK;
    if (e->rest_t >= 3) {
        e->rest_t = 0;
        if (calm || e->rest) {
            float r = e->zone == Z_TOWN || e->zone == Z_ROOMS ? 0.25f : e->rest ? 0.12f : e->type == E_COMP ? 0.04f : 0.015f;
            e->hp = clampf(e->hp + e->mhp * r, 0, e->mhp); e->mp = clampf(e->mp + e->mmp * r, 0, e->mmp);
        } else e->mp = clampf(e->mp + e->mmp * 0.01f, 0, e->mmp);
        if (e->buff[B_RENEW] > 0 && e->hp < e->mhp) { float v = e->mhp * 0.035f + 2; e->hp = clampf(e->hp + v, 0, e->mhp); event(e->zone, EV_HEAL, i, i, (int)v, 0); }
        if (e->buff[B_CLEAR] > 0) e->mp = clampf(e->mp + e->mmp * 0.025f + 1, 0, e->mmp);
    }
    if (e->cast >= 0) {
        int t = e->cast_at;
        if (W.e[t].type == E_NONE || (W.e[t].dead && ACTS[e->cast].target != TG_FALLEN)) { stop_cast(e); return; }
        if ((e->cast_t -= TICK) <= 0) {
            int a = e->cast;
            stop_cast(e);
            const char *no = cant(i, a, t);
            if (!no) land(i, a, t); else { Conn *c = conn_of(i); if (c) inform(c, LC_BAD, "%s", no); }
        }
        return;
    }
    if (e->engaged) {
        Ent *d = e->target >= FIRSTMOB && e->target < MAXENT ? &W.e[e->target] : NULL;
        if (!d || d->type != E_MOB || d->dead || d->zone != e->zone || dist(e, d) > 330) { e->engaged = 0; return; }
        if (e->next_hit > 0) e->next_hit -= TICK * (e->buff[B_HASTE] > 0 ? 1.45f : 1);
        if (e->next_hit <= 0 && e->buff[B_STUN] <= 0 && dist(e, d) <= e->range + body(d) && !(e->range > 40 && e->moving)) {
            face(e, d->x - e->x, d->y - e->y);
            e->next_hit = e->delay;
            strike(i, e->target);
        }
    }
}

/* ---------- players coming, asking and going ---------- */
static void send_char(Conn *c) { char t[CHARTXT]; Ent *e = &W.e[c->ent]; if (c->ready && !e->aloft) { c->c.zone = e->zone; c->c.x = (int)e->x; c->c.y = (int)e->y; } char_text(&c->c, t, sizeof t); Msg m; m_begin(&m, S_CHAR); wstr(&m, t); w32(&m, ++c->sent_no); w8(&m, c->need > c->saved_no); m_send(&m, &c->out); c->changed = c->hurry = 0; c->blob_at = W.now; }
static void warp_to(Conn *c, int zone, float x, float y, int perch) {
    Ent *e = &W.e[c->ent];
    if (indoors(zone) || perch || e->aloft == 2) get_down(e);
    if (perch) e->aloft = 2;
    if (!perch) { c->c.zone = zone; c->c.x = (int)x; c->c.y = (int)y; }      /* (up there nobody is saved: they come back to the foot of the ladder) */
    e->zone = (u8)zone; e->x = x; e->y = y; e->engaged = 0; stop_cast(e); e->rest = 0;
    for (int m = FIRSTMOB; m < MAXENT; m++) W.e[m].threat[c->ent] = 0;
    Msg m; m_begin(&m, S_WARP); w8(&m, zone); w16(&m, (int)x); w16(&m, (int)y); w8(&m, perch); m_send(&m, &c->out);
    c->changed = 1;
}
static void warp(Conn *c, int zone, float x, float y) { warp_to(c, zone, x, y, 0); }
/* has this player the key, or somebody beside them? One opens for all */
static int unlocks(const Conn *c, int key) {
    const Ent *e = &W.e[c->ent];
    if (!key || key == KEY_TIDE) return !key || tide_out(W.daytime);
    for (int i = 0; i < LEN(W.c); i++) { const Conn *o = &W.c[i]; if (o->used && o->ready && o->c.bag[key] && W.e[o->ent].zone == e->zone && dist(e, &W.e[o->ent]) < 200) return 1; }
    return 0;
}
/* down from the lamp, to the foot of the ladder */
static void to_town(Conn *c, const char *why) { warp(c, Z_TOWN, TOWN_X * TILE, TOWN_Y * TILE); inform(c, LC_SYS, "%s", why); }
/* nobody is left inside a wall, however they got there */
static void free_stuck(Conn *c) {
    Ent *e = &W.e[c->ent];
    float x = e->x, y = e->y;
    if (e->aloft || e->dead || can_stand(&ZN[e->zone], x, y)) return;
    if (find_ground(&ZN[e->zone], &x, &y)) warp(c, e->zone, x, y); else to_town(c, "You were stuck. You are back in Lanternrest.");
}
static void perch_down(Conn *c) {
    Ent *e = &W.e[c->ent];
    float cx, cy;
    int k = perch_mid(e->zone, e->x, e->y, &cx, &cy);
    if (k < 0) k = NHOUSES;
    const Room *r = &ROOMS[ROOMS[k].up];
    c->on_stairs = 1; c->stairs_at = W.now;
    warp(c, Z_ROOMS, r->ux * TILE + 8, (r->uy + 1) * TILE + 10);
}
static void drop_comps(int owner) { for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type == E_COMP && (owner < 0 || W.e[i].owner == owner)) { W.e[i].type = E_NONE; for (int m = FIRSTMOB; m < MAXENT; m++) W.e[m].threat[i] = 0; } }
static void apply_char(Conn *c) {
    Ent *e = &W.e[c->ent];
    e->kind = c->c.job; e->lvl = c->c.lvl[c->c.job];
    e->skin = c->c.skin; e->hair = c->c.hair; e->style = c->c.style;
    snprintf(e->name, sizeof e->name, "%s", c->c.name);
    stats(e);
    for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type == E_COMP && W.e[i].owner == c->ent) { W.e[i].lvl = e->lvl; stats(&W.e[i]); }
}
#include "deal.h"
/* who takes over when this host goes: the guest who has been here longest */
static void send_next(void) {
    Conn *n = NULL;
    for (int i = 1; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready && (!n || W.c[i].joined < n->joined)) n = &W.c[i];
    for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready) { Msg m; m_begin(&m, S_NEXT); w8(&m, &W.c[i] == n); wstr(&m, n ? n->ip : ""); m_send(&m, &W.c[i].out); }
}
static void leave(Conn *c) {
    if (!c->used) return;
    deals_part(c);
    if (c->ready) {
        say(-1, LC_SYS, "%s has left.", c->c.name);
        drop_comps(c->ent);
        W.e[c->ent].type = E_NONE;
        for (int m = FIRSTMOB; m < MAXENT; m++) W.e[m].threat[c->ent] = 0;
    }
    if (c->fd != BADSOCK) sock_close(c->fd);
    int was = c->ready;
    memset(c, 0, sizeof *c);
    c->fd = BADSOCK;
    if (was) send_next();
}
static void refuse(Conn *c, const char *why) { Msg m; m_begin(&m, S_REFUSE); wstr(&m, why); m_send(&m, &c->out); if (c->fd != BADSOCK) sock_pump(c->fd, &c->in, &c->out); }
static void send_picks(Conn *only);
static int hello(Conn *c, Rd *r) {
    int proto = r16(r);
    u32 rules = r32(r);
    char t[CHARTXT + 1];
    rstr(r, t, sizeof t);
    if (proto != VW_PROTO || rules != vw_rules) { refuse(c, "This world runs another version of Brightguard. Update both devices to the same one."); return 0; }
    if (r->bad || !char_parse(&c->c, t)) { refuse(c, "The host couldn't read this character."); return 0; }
    for (int i = 0; i < LEN(W.c); i++) if (&W.c[i] != c && W.c[i].used && W.c[i].ready && !strcmp(W.c[i].c.id, c->c.id)) {
        if (i == 0) { refuse(c, "This character is already playing on the host's device."); return 0; }
        deals_part(&W.c[i]);
        if (W.c[i].c.played > c->c.played) c->c = W.c[i].c;
        leave(&W.c[i]);
    }
    if (nplayers() >= MAXPLAYERS) { refuse(c, "This world is full."); return 0; }
    if (party_size() >= PARTY) for (int i = FIRSTMOB - 1; i >= 0; i--) if (W.e[i].type == E_COMP) { say(-1, LC_SYS, "%s makes room for %s.", W.e[i].name, c->c.name); W.e[i].type = E_NONE; for (int m = FIRSTMOB; m < MAXENT; m++) W.e[m].threat[i] = 0; break; }
    int s = 0;
    while (s < FIRSTMOB && W.e[s].type != E_NONE) s++;
    Ent *e = &W.e[s];
    memset(e, 0, sizeof *e);
    e->type = E_PLAYER; e->cast = -1; e->target = -1; e->hurt_at = -99;
    c->ent = s; c->ready = 1; c->need = 1; c->joined = c->moved_at = W.now;
    e->zone = c->c.zone; e->x = (float)c->c.x; e->y = (float)c->c.y;
    learn(&c->c); apply_char(c); e->hp = e->mhp; e->mp = e->mmp;
    Msg m; m_begin(&m, S_WELCOME); w8(&m, s); wstr(&m, W.name); m_send(&m, &c->out);
    warp(c, e->zone, e->x, e->y); send_char(c); send_realm(); send_next(); send_picks(c);
    if (c != &W.c[0]) say(-1, LC_SYS, "%s has joined the world.", c->c.name);
    for (int k = 0; k < NHELD; k++) if (c->c.held[k].a) inform(c, LC_SYS, "A trade with %s was cut off. What you gave is kept safe, and it is settled when you two are in one world again.", c->c.held[k].with);
    return 1;
}
static int near_npc(Conn *c, int n) { Ent *e = &W.e[c->ent]; return e->zone == NPCS[n].zone && hypotf(e->x - NPCS[n].x * TILE - 8, e->y - NPCS[n].y * TILE - 12) < 64; }
static int near_shop(Conn *c) { return near_npc(c, N_SMITH) || near_npc(c, N_PEDLAR) || near_npc(c, N_MAUD) || near_npc(c, N_INNIS) || near_npc(c, N_JOSS) || near_npc(c, N_NELL) || near_npc(c, N_SELA) || near_npc(c, N_BRAN); }
/* ---------- the line in the water, and work ---------- */
static void trade_gain(Conn *c, int t, int pts) {
    int was = trade_lvl(c->c.trade[t]);
    c->c.trade[t] = (u16)clampi(c->c.trade[t] + pts, 0, 999); c->changed = 1;
    if (trade_lvl(c->c.trade[t]) > was) { inform(c, LC_GOOD, "%s is level %d now.", TRADES[t], was + 1); event(W.e[c->ent].zone, EV_READY, c->ent, c->ent, 0, 0); }
}
static void tell_fish(Conn *c, int w) { Msg m; m_begin(&m, S_FISH); w8(&m, c->fish_st); w8(&m, c->fish_k); w16(&m, w); m_send(&m, &c->out); }
static void fish_end(Conn *c) { if (!c->fish_st) return; c->fish_st = 0; W.e[c->ent].fishing = 0; tell_fish(c, 0); }
/* what will bite is settled as the line goes in */
static void cast_line(Conn *c, int water) {
    int night = W.daytime < 0.25f || W.daytime > 0.77f, l = trade_lvl(c->c.trade[TR_FISH]), sum = 0;
    for (int pass = 0, at = 0; pass < 2; pass++) {
        if (pass) { at = (int)(frnd() * (float)sum); c->fish_k = JUNK; }
        for (int i = 0; i < NFISH; i++) if (FISH[i].waters & water && (night || !FISH[i].night) && FISH[i].lvl <= l) {
            int w = FISH[i].often + (FISH[i].night ? 4 : 0);
            if (!pass) sum += w; else if (at >= 0 && (at -= w) < 0) c->fish_k = i;
        }
    }
    if (frnd() < 0.07f) c->fish_k = JUNK;
    if (c->fish_k < NFISH) { const Fish *f = &FISH[c->fish_k]; float u = frnd(); c->fish_w = f->w0 + (int)((float)(f->w1 - f->w0) * u * u); } else c->fish_w = 0;      /* mostly small ones */
    float wait = 3 + frnd() * 7;
    if (weather_now() == 2) wait *= 0.6f;                /* they come up in the rain */
    if (c->c.charm == I_KNOT) wait *= 0.7f;
    c->fish_st = 1; c->fish_at = W.now + wait;
    tell_fish(c, 0);
}
static void land_fish(Conn *c) {
    Char *h = &c->c;
    int zone = W.e[c->ent].zone;
    if (c->fish_k >= NFISH) {
        int it = zone == Z_CAVES ? I_SEAGLASS : zone == Z_QUARRY ? I_COG : zone == Z_TOLL ? I_COIN : I_BOOT;
        give(c, it, 1); inform(c, LC_GOOD, "Not a fish. You pull up a %s.", ITEMS[it].name); event(zone, EV_CATCH, c->ent, c->ent, it, 0); trade_gain(c, TR_FISH, 1);
        return;
    }
    const Fish *f = &FISH[c->fish_k];
    int best = h->fish[c->fish_k], l = trade_lvl(h->trade[TR_FISH]);
    give(c, f->item, 1);
    if (c->fish_w > best) h->fish[c->fish_k] = (u16)c->fish_w;
    inform(c, LC_GOOD, "%s, %d.%d lb%s", ITEMS[f->item].name, c->fish_w / 10, c->fish_w % 10, !best ? ". A new one for your log!" : c->fish_w > best ? ". Your heaviest yet!" : ".");
    if (FISH[c->fish_k].item == I_KINGFISH) say(-1, LC_GOOD, "%s has landed Old Candlewick, all %d pounds of it!", h->name, c->fish_w / 10);
    event(zone, EV_CATCH, c->ent, c->ent, f->item, !best ? 2 : c->fish_w > best);
    trade_gain(c, TR_FISH, clampi(5 + f->lvl - l, 1, 8));
}
static void fish_tick(Conn *c) {
    Ent *e = &W.e[c->ent];
    if (e->meal && (e->meal_t -= TICK) <= 0) { inform(c, LC_SYS, "The %s has worn off.", ITEMS[e->meal].name); e->meal = 0; stats(e); }
    if (!c->fish_st) return;
    if (e->dead || e->engaged || W.now - e->hurt_at < 1) { fish_end(c); return; }
    e->hold = (float)W.now + 2;                          /* nothing comes up from behind: this is meant to be restful */
    if (W.now < c->fish_at) return;
    if (c->fish_st == 1) { c->fish_st = 2; c->fish_at = W.now + 60; tell_fish(c, c->fish_w); } else fish_end(c);
}
static void send_picks(Conn *only) {
    Msg m; m_begin(&m, S_PICKS);
    for (int i = 0; i < MAXSPOTS; i += 8) { int b = 0; for (int k = 0; k < 8; k++) if (i + k < npicks && W.picked[i + k] <= W.now) b |= 1 << k; w8(&m, b); }
    if (only) m_send(&m, &only->out); else to_all(&m, -1);
}
/* companion j joins whoever c plays */
static void hire(Conn *c, int j) {
    Ent *e = &W.e[c->ent];
    int s = 0;
    while (s < FIRSTMOB && W.e[s].type != E_NONE) s++;
    if (s >= FIRSTMOB) return;
    Ent *n = &W.e[s];
    memset(n, 0, sizeof *n);
    n->type = E_COMP; n->kind = (u8)j; n->zone = e->zone; n->x = e->x; n->y = e->y; n->owner = c->ent; n->cast = -1; n->target = -1; n->lvl = e->lvl;
    n->skin = (u8)((j * 2 + 1) % 5); n->hair = (u8)((j + 2) % 6); n->style = COMP_STYLE[j];
    snprintf(n->name, sizeof n->name, "%s", COMP_NAMES[j]);
    stats(n); n->hp = n->mhp; n->mp = n->mmp;
    say(-1, LC_GOOD, "%s the %s joins %s.", n->name, JOBS[j].name, c->c.name);
}
static void handle(Conn *c, int type, Rd *r) {
    Ent *e = &W.e[c->ent];
    Char *h = &c->c;
    if (e->aloft && type != C_MOVE && type != C_RIDE && type != C_RETURN && type != C_USE && type != C_CHAT && type != C_EQUIP && type != C_SLOT && type != C_DISMISS && type != C_CODE && type != C_FETCH && type != C_PING && type != C_SAVED) return;      /* the rest is done on the ground */
    switch (type) {
    case C_MOVE: {
        int zone = r8(r);
        float x = r16(r), y = r16(r);
        int d = r8(r), mv = r8(r);
        if (r->bad || e->dead || zone != e->zone) return;
        if (mv && c->fish_st) fish_end(c);
        if (e->aloft == 2 && !perch_ok(zone, x, y)) { warp_to(c, zone, e->x, e->y, 1); return; }
        float l = hypotf(x - e->x, y - e->y), can = 30 + (e->aloft ? 130 * FLY_SPEED / 78 : e->riding ? 130 * RIDE_SPEED / 78 : 130) * (float)(W.now - c->moved_at);
        if (e->aloft == 2 ? 0 : l > can || (e->aloft ? x < 6 || y < 6 || x > ZN[zone].w * TILE - 2 || y > ZN[zone].h * TILE - 2 : !can_stand(&ZN[e->zone], x, y))) { if (l > 8) warp(c, e->zone, e->x, e->y); return; }
        c->moved_at = W.now;
        if (mv) { e->rest = 0; if (l > 3 && e->cast >= 0) { stop_cast(e); inform(c, LC_BAD, "You moved, and lost the spell."); } }
        e->x = x; e->y = y; e->moving = (u8)(mv != 0);
        if (mv || !e->engaged) e->dir = (u8)(d & 3);
        const Zone *z = &ZN[e->zone];
        if (e->aloft == 2) { if (W.now - c->stairs_at > 0.5 && perch_hatch(zone, x, y) >= 0) perch_down(c); return; }
        if (e->aloft) { int to; float X, Y; if (fly_across(e->zone, x, y, &to, &X, &Y)) { warp(c, to, X, Y); return; } }
        for (int i = 0; i < z->nex; i++) { const Exit *q = &z->ex[i]; int tx = (int)x / TILE, ty = (int)y / TILE; if (tx >= q->x && tx < q->x + q->w && ty >= q->y && ty < q->y + q->h && !(e->aloft && indoors(q->to))) {
            if (!unlocks(c, q->key)) { if (W.now - c->told_at > 4) { c->told_at = W.now; if (q->key == KEY_TIDE) inform(c, LC_BAD, "The sea is in, and the stair is full of it. It goes out again in %d minute%s.", tide_wait(W.daytime), tide_wait(W.daytime) == 1 ? "" : "s"); else inform(c, LC_BAD, "The stair is barred with brass. It wants the %s.", ITEMS[q->key].name); } return; }
            warp(c, q->to, q->tx * TILE + 8, q->ty * TILE + 8); return; } }
        if (!e->aloft) {
            int to; float X, Y;
            int way = door_way(e->zone, (int)x / TILE, (int)y / TILE, &to, &X, &Y);
            if (!way) { if (!mv || W.now - c->stairs_at > 0.8) c->on_stairs = 0; }
            else if (way == 1 || !c->on_stairs) { if (way > 1) { c->on_stairs = 1; c->stairs_at = W.now; fish_end(c); } warp_to(c, to, X, Y, way == 3); }
        }
        break; }
    case C_ENGAGE: {
        int t = r8(r);
        if (e->dead) return;
        if (t >= FIRSTMOB && t < MAXENT && W.e[t].type == E_MOB && !W.e[t].dead && W.e[t].zone == e->zone) { get_down(e); e->target = t; if (!e->engaged) e->next_hit = 0.5f; e->engaged = 1; e->rest = 0; } else { e->engaged = 0; e->target = -1; }
        break; }
    case C_ACT: {
        int a = r8(r), t = r8(r);
        if (a >= NACTS || !knows(h, a)) return;
        const char *no = begin_act(c->ent, a, t);
        if (!no) get_down(e);
        if (no) inform(c, LC_BAD, "%s: %s", ACTS[a].name, no);
        break; }
    case C_USE: {
        int it = r8(r);
        if (it >= NITEMS || (ITEMS[it].kind != IK_USE && ITEMS[it].kind != IK_FOOD) || !h->bag[it] || e->dead) return;
        if (ITEMS[it].kind == IK_FOOD) {
            h->bag[it]--; c->changed = 1; e->meal = (u8)it; e->meal_t = MEAL_TIME; stats(e);
            inform(c, LC_GOOD, "%s: +%d strength and +%d HP for 15 minutes.", ITEMS[it].name, ITEMS[it].a, ITEMS[it].b);
            return;
        }
        h->bag[it]--; c->changed = 1;
        if (ITEMS[it].a) heal(c->ent, c->ent, ITEMS[it].a);
        if (ITEMS[it].b) { e->mp = clampf(e->mp + ITEMS[it].b, 0, e->mmp); inform(c, LC_SYS, "%s gives back %d MP.", ITEMS[it].name, ITEMS[it].b); }
        break; }
    case C_REST: if (!e->dead && !e->engaged && W.now - e->hurt_at > 3) { get_down(e); e->rest = !e->rest; e->rest_t = 1; } else if (!e->dead) inform(c, LC_BAD, "You can't rest in a fight."); break;
    case C_CHAT: {
        char s[121];
        rstr(r, s, sizeof s);
        for (char *p = s; *p; p++) if ((u8)*p < 32) *p = ' ';
        if (*s) say(-1, LC_CHAT, "%s: %s", h->name, s);
        break; }
    case C_BUY: {
        int it = r8(r);
        if (it >= NITEMS || !in_shop(it) || !near_shop(c)) return;
        if (h->marks < (u32)ITEMS[it].price) { inform(c, LC_BAD, "You need %d marks.", ITEMS[it].price); return; }
        if (!room_for(h, it)) return;
        h->marks -= (u32)ITEMS[it].price; give(c, it, 1); inform(c, LC_GOOD, "You bought %s.", ITEMS[it].name);
        break; }
    case C_SELL: {
        int it = r8(r), n = r8(r);
        if (it >= NITEMS || n < 1 || h->bag[it] < n || !ITEMS[it].price || !near_shop(c)) return;
        int worn = h->arm == it || h->charm == it;
        for (int j = 0; j < NJOBS; j++) worn |= h->weap[j] == it || START_WEAPON[j] == it;
        if (it == I_CLOTH || (worn && h->bag[it] - n < 1)) { inform(c, LC_BAD, "You are wearing that, or need it."); return; }
        int each = sells_for(it);
        h->bag[it] -= (u8)n; h->marks += (u32)(each * n); c->changed = 1; inform(c, LC_GOOD, "Sold for %d marks.", each * n);
        break; }
    case C_EQUIP: {
        int it = r8(r);
        if (it >= NITEMS || !h->bag[it] || !(ITEMS[it].jobs & JB(h->job))) return;
        if (ITEMS[it].lvl > h->lvl[h->job]) { inform(c, LC_BAD, "You need to be level %d.", ITEMS[it].lvl); return; }
        if (ITEMS[it].kind == IK_WEAPON) h->weap[h->job] = (u8)it; else if (ITEMS[it].kind == IK_ARMOUR) h->arm = (u8)it; else if (ITEMS[it].kind == IK_CHARM) h->charm = h->charm == it ? 0 : (u8)it; else return;
        apply_char(c); c->changed = 1;
        break; }
    case C_JOB: { int j = r8(r); if (j < NJOBS && near_npc(c, N_TAM)) { h->job = (u8)j; if (ITEMS[h->arm].lvl > h->lvl[j]) { h->arm = I_CLOTH; if (!h->bag[I_CLOTH]) h->bag[I_CLOTH] = 1; } if (h->charm && ITEMS[h->charm].lvl > h->lvl[j]) h->charm = 0; memset(e->rec, 0, sizeof e->rec); e->focus = 0; apply_char(c); e->hp = e->mhp; e->mp = e->mmp; learn(h); c->changed = 1; inform(c, LC_GOOD, "You are a level %d %s.", e->lvl, JOBS[j].name); } break; }
    case C_SLOT: {                                       /* a skill on a quick button; from another button, the two change places */
        int k = r8(r), a = r8(r);
        if (k >= NQUICK || a > NACTS || (a && !knows(h, a - 1))) return;
        for (int q = 0; q < NQUICK && a; q++) if (h->quick[q] == a) h->quick[q] = h->quick[k];
        h->quick[k] = (u8)a; c->changed = 1;
        break; }
    case C_HIRE: {
        int j = r8(r), mine = 0;
        if (j >= NJOBS || !near_npc(c, N_INN)) return;
        for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type == E_COMP && W.e[i].owner == c->ent) { mine++; if (W.e[i].kind == j) { inform(c, LC_SYS, "%s goes back to the fire.", W.e[i].name); W.e[i].type = E_NONE; return; } }
        if (mine >= 3) { inform(c, LC_BAD, "Three companions at most."); return; }
        if (party_size() >= PARTY) { inform(c, LC_BAD, "The party is full."); return; }
        hire(c, j);
        break; }
    case C_DISMISS: drop_comps(c->ent); break;
    case C_QUEST: {
        int q = r8(r);
        if (q >= NQUESTS || !near_npc(c, N_CAPTAIN)) return;
        if (h->q[q] == Q_NONE && (q == 0 || h->q[q - 1] == Q_DONE) && h->lvl[h->job] >= QUESTS[q].lvl) { h->q[q] = Q_ON; h->qn[q] = 0; inform(c, LC_GOOD, "New task: %s.", QUESTS[q].name); }
        else if (h->q[q] == Q_READY) {
            h->q[q] = Q_DONE; h->marks += (u32)QUESTS[q].marks;
            if (QUESTS[q].item) give(c, QUESTS[q].item, 1);
            inform(c, LC_GOOD, "Task done: %s. %d marks%s%s.", QUESTS[q].name, QUESTS[q].marks, QUESTS[q].item ? " and " : "", QUESTS[q].item ? ITEMS[QUESTS[q].item].name : "");
            gain_xp(c, QUESTS[q].xp);
        }
        c->changed = 1;
        break; }
    case C_ERRAND: {                                     /* taken, handed in, or what is carried handed over */
        int i = r8(r);
        if (i >= NERRANDS || e->dead) return;
        const Errand *a = &ERRANDS[i];
        int st = h->er[i], ends = a->kind == EK_CARRY ? a->what : a->who;
        if (st == ER_NONE) {
            if (!near_npc(c, a->who) || h->lvl[h->job] < a->lvl || h->story < a->from) return;
            h->er[i] = ER_ON; h->ern[i] = 0; inform(c, LC_GOOD, "New errand: %s.", a->title);
        } else if (st != ER_DONE && near_npc(c, ends)) {
            if (a->kind == EK_HUNT && st != ER_READY) return;
            if (a->kind == EK_BRING) { if (h->bag[a->what] < a->need) { inform(c, LC_BAD, "%s: %d of %d.", ITEMS[a->what].name, h->bag[a->what], a->need); return; } h->bag[a->what] -= a->need; }
            h->er[i] = ER_DONE; h->marks += (u32)a->marks; if (h->marks > 999999) h->marks = 999999;
            if (a->item) give(c, a->item, 1);
            inform(c, LC_GOOD, "Errand done: %s. %d marks%s%s.", a->title, a->marks, a->item ? " and " : "", a->item ? ITEMS[a->item].name : "");
            gain_xp(c, a->xp);
        } else return;
        c->changed = 1;
        break; }
    case C_STORY: {                                      /* a scene has been played, or (255) is being played: nothing should come up from behind meanwhile */
        int n = r8(r), pick = r8(r);
        if (n == 255) { get_down(e); if (!e->engaged) e->hold = W.now + 6; return; }
        if (n != h->story || n >= NBEATS || e->dead) return;
        const Beat *b = &STORY[n];
        float x, y;
        beat_spot(b, &x, &y);
        if (e->zone != b->zone || (b->how == BT_TALK && !near_npc(c, b->what)) || (b->how == BT_PLACE && hypotf(e->x - x, e->y - y) > 80) || (b->how == BT_KILL && h->story_n < b->need)) return;
        if (n == STORY_ASKED) h->story_pick = (u8)clampi(pick, 1, 2);
        h->story++; h->story_n = 0; h->marks += (u32)b->marks; if (h->marks > 999999) h->marks = 999999;
        if (b->item) { give(c, b->item, 1); inform(c, LC_GOOD, "You are given the %s.", ITEMS[b->item].name); }
        if (b->marks) inform(c, LC_GOOD, "%s: %d marks and %d experience.", b->title, b->marks, b->xp);
        if (b->xp) gain_xp(c, b->xp);
        c->changed = 1;
        break; }
    case C_FISH: {                                       /* 0 and a way: cast; 1: the fish is landed; 2: it is not, or the line is taken in */
        int op = r8(r), d = r8(r);
        if (op == 0) {
            float bx, by;
            if (c->fish_st || e->dead || e->engaged || !(h->bag[I_ROD1] || h->bag[I_ROD2])) return;
            if (W.now - e->hurt_at < 4) { inform(c, LC_BAD, "Not in a fight."); return; }
            if (!cast_spot(&ZN[e->zone], e->x, e->y, d, &d, &bx, &by)) return;
            get_down(e); e->dir = (u8)d; e->fishing = 1; e->rest = 0; e->moving = 0;
            cast_line(c, which_water(e->zone, bx, by));
        } else if (c->fish_st) {
            if (op == 1 && c->fish_st == 2 && W.now > c->fish_at - 59) land_fish(c);      /* (nobody lands one within a second) */
            fish_end(c);
        }
        break; }
    case C_PICK: {
        int k = r8(r); k |= r8(r) << 8;
        if (k >= npicks || e->dead || e->engaged || PICKS[k].zone != e->zone || W.picked[k] > W.now || hypotf(PICKS[k].x - e->x, PICKS[k].y - e->y) > 48) return;
        int it = PICKS[k].item, n = 1 + (frnd() < 0.45f);
        if (!room_for(h, it)) { inform(c, LC_BAD, "You can't carry more of that."); return; }
        W.picked[k] = W.now + 150 + frnd() * 90; W.picks_told = 0;
        give(c, it, n); inform(c, LC_GOOD, n > 1 ? "You find %s, twice over." : "You find %s.", ITEMS[it].name);
        event(e->zone, EV_PICK, c->ent, c->ent, it, n);
        break; }
    case C_MAKE: {
        int k = r8(r), hits = clampi(r8(r), 0, 3);
        if (k >= NRECIPES || e->dead || !near_npc(c, bench_npc(RECIPES[k].trade))) return;
        const Recipe *q = &RECIPES[k];
        int l = trade_lvl(h->trade[q->trade]), gear = ITEMS[q->out].kind != IK_FOOD && ITEMS[q->out].kind != IK_USE;
        if (l < q->lvl) return;
        for (int i = 0; i < 3; i++) if (h->bag[q->mat[i].item] < q->mat[i].n) return;
        if (!room_for(h, q->out)) { inform(c, LC_BAD, "You can't carry more of that."); return; }
        int fine = hits == 3 && frnd() < 0.30f + 0.03f * (l - q->lvl);
        for (int i = 0; i < 3; i++) h->bag[q->mat[i].item] -= (u8)(fine && gear ? q->mat[i].n - q->mat[i].n / 2 : q->mat[i].n);
        give(c, q->out, fine && !gear ? q->n * 2 : q->n);
        event(e->zone, EV_MAKE, c->ent, c->ent, q->out, fine);
        if (fine) inform(c, LC_GOOD, gear ? "Fine work: %s, and half the material left over." : "Fine work: twice as much %s.", ITEMS[q->out].name); else if (q->n > 1) inform(c, LC_GOOD, "You made %s, %d of them.", ITEMS[q->out].name, q->n); else inform(c, LC_GOOD, "You made %s.", ITEMS[q->out].name);
        trade_gain(c, q->trade, clampi(6 + q->lvl - l, 1, 8) + hits);
        break; }
    case C_RIDE: {                                       /* into the saddle (1) or out of it (0), up into the air (2) and back to the ground (3) */
        int up = r8(r);
        if (r->bad || e->dead) return;
        if (e->aloft == 2) { if (up == 0 || up == 3) perch_down(c); return; }
        if (e->aloft) {
            if ((up != 0 && up != 3) || !can_land(&ZN[e->zone], e->x, e->y)) return;
            e->aloft = 0; event(e->zone, EV_MOUNT, c->ent, c->ent, 0, 0);
            if (up == 3) return;
        }
        if (up == 2) {
            if (!e->riding || !h->wings || indoors(e->zone)) return;
            c->c.zone = e->zone; c->c.x = (int)e->x; c->c.y = (int)e->y;
            for (int i = FIRSTMOB; i < MAXENT; i++) W.e[i].threat[c->ent] = 0;
            fish_end(c); e->aloft = 1; event(e->zone, EV_MOUNT, c->ent, c->ent, 2, 0);
            return;
        }
        if (up > 2 || !up == !e->riding) return;
        if (!up) { get_down(e); event(e->zone, EV_MOUNT, c->ent, c->ent, 0, 0); return; }
        if (!h->ride) return;
        if (indoors(e->zone)) { inform(c, LC_BAD, "%s won't come down here. Outdoors, any time.", h->steed); return; }
        if (e->engaged || e->cast >= 0 || W.now - e->hurt_at < 5) { inform(c, LC_BAD, "Not in a fight."); return; }
        fish_end(c); e->rest = 0; e->riding = h->ride; event(e->zone, EV_MOUNT, c->ent, c->ent, 1, 0);
        break; }
    case C_STABLE: {                                     /* the first time it is earned, after that its coat and name are free to change */
        int coat = r8(r), best = 0;
        char s[14];
        rstr(r, s, sizeof s);
        if (r->bad || coat >= NCOATS || !name_ok(s) || e->dead || !near_npc(c, N_STABLE)) return;
        for (int j = 0; j < NJOBS; j++) if (h->lvl[j] > best) best = h->lvl[j];
        if (!h->ride) {
            if (best < STABLE_LVL || h->bag[I_HERB] < STABLE_HERBS || h->marks < STABLE_MARKS) return;
            h->bag[I_HERB] -= STABLE_HERBS; h->marks -= STABLE_MARKS;
            say(-1, LC_GOOD, "%s has a vesperwing now. It answers to %s.", h->name, s);
            event(e->zone, EV_READY, c->ent, c->ent, 0, 0);
        }
        h->ride = (u8)(coat + 1); snprintf(h->steed, sizeof h->steed, "%.12s", s); if (e->riding) e->riding = h->ride;
        c->changed = 1;
        break; }
    case C_SKY: {                                        /* what Innis knows about lights, and about wings */
        int best = 0;
        if (e->dead || !h->ride || h->wings || !near_npc(c, N_INNIS)) return;
        for (int j = 0; j < NJOBS; j++) if (h->lvl[j] > best) best = h->lvl[j];
        if (best < SKY_LVL || h->bag[I_FEATHER] < SKY_FEATHERS || h->bag[I_PEARL] < SKY_PEARLS) return;
        h->bag[I_FEATHER] -= SKY_FEATHERS; h->bag[I_PEARL] -= SKY_PEARLS; h->wings = 1; c->changed = 1;
        say(-1, LC_GOOD, "%s's vesperwing, %s, has remembered how to fly.", h->name, h->steed);
        event(e->zone, EV_READY, c->ent, c->ent, 0, 0);
        break; }
    case C_RETURN:
        if (e->dead) {
            u32 lose = (u32)(xp_need(e->lvl) / 12);
            h->xp[h->job] = h->xp[h->job] > lose ? h->xp[h->job] - lose : 0;
            e->dead = 0; e->hp = e->mhp; e->mp = e->mmp;
            warp(c, Z_TOWN, 103 * TILE + 8, 76 * TILE);
            inform(c, LC_SYS, "You wake beside the waystone in Lanternrest.");
        } else if (e->engaged || W.now - e->hurt_at < 6) inform(c, LC_BAD, "Not during a fight.");
        else to_town(c, "You are back in Lanternrest.");
        break;
    case C_WARP: {                                       /* from one waystone to another */
        int z = r8(r), k = r8(r), ok = 0;
        for (int i = 0; i < ZN[e->zone].npr; i++) { Prop *p = &ZN[e->zone].pr[i]; if (p->kind == PR_WAYSTONE && hypotf(p->x - e->x, p->y - e->y) < 44) ok = 1; }
        if (!ok || e->dead || e->engaged || z >= NZONES || W.now - e->hurt_at < 6) { inform(c, LC_BAD, "The waystone doesn't answer during a fight."); return; }
        if (z == Z_QUARRY && k == 1 && !c->c.bag[I_PITKEY]) { inform(c, LC_BAD, "That stone lies behind the Foreman's lock."); return; }
        for (int i = 0; i < ZN[z].npr; i++) if (ZN[z].pr[i].kind == PR_WAYSTONE && k-- == 0) { float x = ZN[z].pr[i].x, y = ZN[z].pr[i].y + 14.0f; find_ground(&ZN[z], &x, &y); warp(c, z, x, y); return; }
        break; }
    case C_TRADE: on_trade_msg(c, r); break;
    case C_SHOP: on_shop_msg(c, r); break;
    case C_SAVED: { u32 n = r32(r); if (!r->bad && n <= c->sent_no && n > c->saved_no) c->saved_no = n; break; }
    case C_CODE: c->code = 1000 + (int)(frnd() * 9000); c->code_until = W.now + 300; { Msg m; m_begin(&m, S_CODE); w16(&m, c->code); m_send(&m, &c->out); } break;
    }
}
static void conn_read(Conn *c) {
    u8 tmp[4096];
    Rd r;
    int t;
    for (int n = 0; n < 60 && (t = m_take(&c->in, tmp, &r)) != 0; n++) {
        if (t < 0) { leave(c); return; }
        c->heard = W.now;
        if (t == C_HELLO && !c->ready) { if (!hello(c, &r)) { leave(c); return; } continue; }
        if (t == C_FETCH && !c->ready) {                 /* a player's other device, with the code shown on the first */
            int code = r16(&r), hit = 0;
            static int wrong;                            /* five wrong guesses cancel every code */
            for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready && W.c[i].code == code && code && W.now < W.c[i].code_until) {
                char tx[CHARTXT];
                char_text(&W.c[i].c, tx, sizeof tx);
                Msg m; m_begin(&m, S_FETCHED); wstr(&m, tx); m_send(&m, &c->out);
                W.c[i].code = 0; hit = 1; wrong = 0;
                inform(&W.c[i], LC_GOOD, "Your other device has this character now.");
                break;
            }
            if (!hit) { if (++wrong >= 5) { wrong = 0; for (int i = 0; i < LEN(W.c); i++) W.c[i].code = 0; } refuse(c, "That code isn't right, or has run out."); leave(c); return; }
            continue;
        }
        if (t == C_PING) { Msg m; m_begin(&m, S_PONG); m_send(&m, &c->out); continue; }
        if (c->ready) handle(c, t, &r);
        if (!c->used) return;
    }
}
static void send_snap(Conn *c) {
    Ent *me = &W.e[c->ent];
    Msg m; m_begin(&m, S_SNAP);
    int at = m.n, n = 0;
    w8(&m, 0);
    for (int i = 0; i < MAXENT && m.n < 3900; i++) {
        Ent *e = &W.e[i];
        if (e->type == E_NONE) continue;
        if (e->type == E_MOB && (e->zone != me->zone || fabsf(e->x - me->x) > 330 || fabsf(e->y - me->y) > 230)) continue;
        w8(&m, i); w8(&m, e->type << 4 | e->zone); w8(&m, e->kind); w8(&m, e->lvl);
        w16(&m, (int)(e->x * 5)); w16(&m, (int)(e->y * 5));      /* (a land may be 13,000 pixels wide) */
        w8(&m, (e->engaged ? EF_ENGAGED : 0) | (e->rest && e->type != E_MOB ? EF_REST : 0) | (e->dead ? EF_DEAD : 0) | (e->cast >= 0 || e->tele_t > 0 ? EF_CAST : 0) | (e->moving ? EF_MOVE : 0) | (e->swing > 0 ? EF_SWING : 0) | (e->fishing ? EF_FISH : 0));
        w8(&m, e->dir); w8(&m, e->type == E_MOB ? (e->fought ? e->target : 255) : e->target < 0 ? 255 : e->target);
        w8(&m, (int)ceilf(e->hp / (e->mhp > 0 ? e->mhp : 1) * 200));
        int b = 0;
        for (int k = 0; k < NBUFFS; k++) if (e->buff[k] > 0) b |= 1 << k;
        w16(&m, b);
        w8(&m, e->burst_t > 0 ? e->burst << 4 : e->link_t > 0 ? e->link_prop : 0);
        if (e->type != E_MOB) { w16(&m, (int)ceilf(e->hp)); w16(&m, (int)e->mhp); w16(&m, (int)e->mp); w16(&m, (int)e->mmp); w16(&m, (int)e->focus); w8(&m, e->skin); w8(&m, e->hair); w8(&m, e->style); { const Conn *q = e->type == E_PLAYER ? conn_of(i) : NULL; w8(&m, e->riding | (e->aloft != 0) << 3 | (q && has_shop(&q->c)) << 4 | (e->aloft == 2) << 5); } wstr(&m, e->name); }
        n++;
    }
    m.d[at] = (u8)n;
    m_send(&m, &c->out);
}
static void send_me(Conn *c) {
    Ent *e = &W.e[c->ent];
    Msg m; m_begin(&m, S_ME);
    w8(&m, e->cast < 0 ? 255 : e->cast); w8(&m, e->cast < 0 ? 0 : (int)(100 * (1 - e->cast_t / e->cast_len)));
    for (int a = 0; a < NACTS; a++) w8(&m, e->rec[a] > 0 ? clampi((int)ceilf(e->rec[a]), 1, 255) : 0);
    w8(&m, c->chain); w8(&m, c->chain_t > 0 ? (int)c->chain_t : 0); w8(&m, e->meal); w8(&m, (int)ceilf(e->meal_t / 60));
    m_send(&m, &c->out);
}
static void sim_net(void) {
    if (!W.open) return;
    for (;;) {
        if (W.lst == BADSOCK) break;
        struct sockaddr_in a;
        socklen_t al = sizeof a;
        Sock s = accept(W.lst, (struct sockaddr *)&a, &al);
        if (s == BADSOCK) break;
        int i = 1;
        while (i < LEN(W.c) && W.c[i].used) i++;
        if (i >= LEN(W.c)) { sock_close(s); continue; }
        Conn *c = &W.c[i];
        memset(c, 0, sizeof *c);
        c->used = 1; c->fd = s; c->heard = W.now;
        sock_quick(s);
        inet_ntop(AF_INET, &a.sin_addr, c->ip, sizeof c->ip);
    }
    for (int k = 0; k < 20 && W.udp != BADSOCK; k++) {
        char d[64];
        struct sockaddr_in f;
        socklen_t fl = sizeof f;
        int n = (int)recvfrom(W.udp, d, sizeof d, 0, (struct sockaddr *)&f, &fl);
        if (n <= 0) break;
        if (n != 11 || memcmp(d, "VESPERWOLD?", 11)) continue;
        Msg m; m.n = 0; m.bad = 0;
        w8(&m, 'V'); w8(&m, 'W'); w16(&m, VW_PROTO); w32(&m, vw_rules); w8(&m, nplayers()); w8(&m, MAXPLAYERS); w16(&m, W.port); wstr(&m, W.name);
        sendto(W.udp, (char *)m.d, (size_t)m.n, 0, (struct sockaddr *)&f, fl);
    }
    for (int i = 1; i < LEN(W.c); i++) if (W.c[i].used) {
        Conn *c = &W.c[i];
        if (!sock_pump(c->fd, &c->in, &c->out) || W.now - c->heard > (c->ready ? 12 : 6)) { conn_read(c); if (c->used) leave(c); }
    }
}
static void sim_update(double now, float dt) {
    if (!W.on) return;
    W.now = now;
    sim_net();
    for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used) conn_read(&W.c[i]);
    if (dt > 1) dt = 1;                                  /* the device slept: don't race to catch up */
    W.acc += dt;
    while (W.acc >= TICK) {
        W.acc -= TICK; W.tick++;
        W.daytime += TICK / 1200; if (W.daytime >= 1) W.daytime -= 1;       /* a day is 20 minutes */
        int busy[NZONES] = {0};
        for (int i = 0; i < FIRSTMOB; i++) if (W.e[i].type == E_PLAYER) busy[W.e[i].zone] = 1;
        for (int i = 0; i < MAXENT; i++) if (i < FIRSTMOB || busy[W.e[i].zone] || W.e[i].type == E_NONE) ent_tick(i);
        for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready) {
            Conn *c = &W.c[i];
            if (c->chain_t > 0 && (c->chain_t -= TICK) <= 0) c->chain = 0;
            fish_tick(c); deals_tick(c); if (W.tick % 20 == 0) free_stuck(c);
            if (W.tick % 20 == 0) c->c.played++;
            if (W.tick % 2 == 0 && c->out.n < 12000) send_snap(c);
            if (W.tick % 5 == 0) send_me(c);
            if ((c->changed && (c->hurry || W.now - c->blob_at > 0.3)) || W.now - c->blob_at > (has_saved(c) ? 15 : 3)) send_char(c);      /* a save a trade waits for is asked for again soon */
        }
        if (W.tick % 8 == 0) groups_tick();
        if (W.tick % 100 == 0 || !W.picks_told) { W.picks_told = 1; send_picks(NULL); }
        if (W.tick % 600 == 0) send_realm();
    }
    if (W.open) for (int i = 1; i < LEN(W.c); i++) if (W.c[i].used && !sock_pump(W.c[i].fd, &W.c[i].in, &W.c[i].out)) leave(&W.c[i]);
}
/* the host goes: everyone gets their character and carries on without us */
static void deals_stop(void) { for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used) deals_part(&W.c[i]); }
static void sim_stop(void) {
    if (!W.on) return;
    deals_stop();
    for (int i = 0; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].ready) {
        send_char(&W.c[i]);
        Msg m; m_begin(&m, S_BYE); m_send(&m, &W.c[i].out);
        if (W.c[i].fd != BADSOCK) {
            for (int t = 0; t < 20 && W.c[i].out.n; t++) { if (!sock_pump(W.c[i].fd, &W.c[i].in, &W.c[i].out)) break; }
            shutdown(W.c[i].fd, 1);
        }
    }
    for (int i = 1; i < LEN(W.c); i++) if (W.c[i].used && W.c[i].fd != BADSOCK) sock_close(W.c[i].fd);
    if (W.lst != BADSOCK) sock_close(W.lst);
    if (W.udp != BADSOCK) sock_close(W.udp);
    W.on = 0;
}
#endif
