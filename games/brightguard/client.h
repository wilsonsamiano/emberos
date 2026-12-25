/* What a player's device keeps: the link to the world it plays in (its own,
 * or another device's), what it last heard about everyone, and the files. */
#ifndef VW_CLIENT_H
#define VW_CLIENT_H
#include "sim.h"
#include "eg.h"
#include <dirent.h>
#include <sys/stat.h>

typedef struct {
    int type, kind, zone, lvl, flags, dir, target, buffs, link, skin, hair, style, ride, fly, perch, shop;
    float hp, mhp, mp, mmp, focus, part, x, y, nx, ny, flash, ox, oy;                  /* ox, oy: shown a little aside, to not stand inside its foe */
    char name[13];
    unsigned seen;
} View;
enum { L_NONE, L_OWN, L_CONNECTING, L_AWAY };
static struct {
    int mode;
    Sock fd;
    Buf in, out;
    char where[40], host[32], why[160];     /* why: what to tell the player on the first screen */
    double since, heard, sent, moved;
    int next_me; char next_ip[24];
    int bye;
    double retry_until, retry_at;           /* the host went: looking for the one who took over */
    char retry_ip[40];
    int fetch;                              /* only here to collect a character with this code */
} L;
static View V[MAXENT];
static Char me;                             /* our character, as the host last sent it */
static int my_ent = -1, my_zone, my_dir, my_moving, playing;
static float my_x, my_y;
static int cast_act = 255, cast_pct, rec[NACTS], chain_n, chain_s, share_code, meal, meal_min;
static u8 picks_up[MAXSPOTS / 8];           /* which of PICKS can be picked just now */
static Realm realm;
static float daytime = 0.3f;
static unsigned snap_no;
static double now_s;

typedef struct { char s[160]; int col; double at; } LogLine;
static LogLine logs[60];
static int nlogs;
static void add_log(int col, const char *s) {
    if (nlogs == LEN(logs)) { memmove(logs, logs + 1, sizeof(LogLine) * (LEN(logs) - 1)); nlogs--; }
    snprintf(logs[nlogs].s, sizeof logs[0].s, "%s", s); logs[nlogs].col = col; logs[nlogs++].at = now_s;
}

/* ---------- files ---------- */
/* Characters are kept in Ember's saves folder when there is one, so that
   Ember's save sync and backups carry them too. */
static char save_dir[512];
static void find_save_dir(void) {
    char d[480], was[480] = "";                         /* was: where they were while the game was called Vesperwold */
    const char *own = getenv("BRIGHTGUARD_SAVES"), *roms = getenv("EMBER_ROMS"), *home = getenv("HOME");
    struct stat st;
    if (own && *own) snprintf(d, sizeof d, "%s", own);
    else if (roms && *roms && stat(roms, &st) == 0) { snprintf(d, sizeof d, "%s/saves", roms); mkdir(d, 0755); snprintf(d, sizeof d, "%s/saves/brightguard", roms); snprintf(was, sizeof was, "%s/saves/vesperwold", roms); }
    else if (stat("/roms/.ember", &st) == 0) { mkdir("/roms/saves", 0755); snprintf(d, sizeof d, "/roms/saves/brightguard"); snprintf(was, sizeof was, "/roms/saves/vesperwold"); }
    else { snprintf(d, sizeof d, "%s/.config", home ? home : "."); mkdir(d, 0755); snprintf(d, sizeof d, "%s/.config/brightguard", home ? home : "."); snprintf(was, sizeof was, "%s/.config/vesperwold", home ? home : "."); }
    if (*was && stat(d, &st) != 0 && stat(was, &st) == 0 && rename(was, d) != 0) snprintf(d, sizeof d, "%s", was);
    mkdir(d, 0755);
    snprintf(save_dir, sizeof save_dir, "%s", d);
}
static int touring;                                     /* "Try everything" (tour.h) leaves nothing behind */
static int write_file(const char *name, const char *text) {
    if (touring) return 1;
    char p[600], t[620];
    snprintf(p, sizeof p, "%s/%s", save_dir, name); snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "wb");
    if (!f) return 0;
    int ok = fputs(text, f) >= 0;
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) ok = 0;
    if (fclose(f) != 0) ok = 0;
    if (ok) ok = eg_replace(t, p) == 0; else remove(t);
#ifndef _WIN32
    int d = ok ? open(save_dir, O_RDONLY) : -1;          /* and its new name, should the power go */
    if (d >= 0) { (void)!fsync(d); close(d); }
#endif
    return ok;
}
static int read_file(const char *name, char *o, size_t max) {
    char p[600];
    snprintf(p, sizeof p, "%s/%s", save_dir, name);
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    size_t n = fread(o, 1, max - 1, f);
    fclose(f);
    o[n] = 0;
    return n > 0;
}
static Char chars[8];
static int nchars;
static void load_chars(void) {
    nchars = 0;
    DIR *d = opendir(save_dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && nchars < LEN(chars)) {
        size_t n = strlen(e->d_name);
        char t[CHARTXT + 200];
        if (n < 5 || strcmp(e->d_name + n - 4, ".chr") || !read_file(e->d_name, t, sizeof t)) continue;
        Char c;
        if (!char_parse(&c, t)) continue;
        int dup = 0;                        /* (a sync that kept both sides of a clash: the longer played one counts) */
        for (int i = 0; i < nchars; i++) if (!strcmp(chars[i].id, c.id)) { dup = 1; if (c.played > chars[i].played) chars[i] = c; }
        if (!dup) chars[nchars++] = c;
    }
    closedir(d);
    for (int i = 0; i < nchars; i++) for (int j = i + 1; j < nchars; j++) if (chars[j].played > chars[i].played) { Char t = chars[i]; chars[i] = chars[j]; chars[j] = t; }
}
static double saved_at;
static u32 saved_hash;
static int save_char(const Char *c) {                   /* 1 when it is in the file for good */
    char t[CHARTXT], n[40];
    if (strlen(c->id) != 16) return 0;
    char_text(c, t, sizeof t);
    u32 h = fnv(2166136261u, t, strlen(t));
    if (h == saved_hash) return 1;
    snprintf(n, sizeof n, "%s.chr", c->id);
    if (write_file(n, t)) { saved_hash = h; saved_at = now_s; return 1; }
    fprintf(stderr, "brightguard: could not save to %s\n", save_dir);
    return 0;
}
static void erase_char(const Char *c) { char p[600]; snprintf(p, sizeof p, "%s/%s.chr", save_dir, c->id); char q[620]; snprintf(q, sizeof q, "%s.deleted", p); eg_replace(p, q); }
static void save_realm(void) { char t[80]; const Realm *r = W.on ? &W.realm : &realm; snprintf(t, sizeof t, "sparks %u\nwardens %u\ntime %d\n", r->sparks, r->wardens, (int)((W.on ? W.daytime : daytime) * 1000)); write_file("world.txt", t); }
static void load_realm(void) { char t[200]; unsigned a = 0, b = 0; int d = 300; if (read_file("world.txt", t, sizeof t) && sscanf(t, "sparks %u wardens %u time %d", &a, &b, &d) >= 1) { realm.sparks = a; realm.wardens = b; daytime = clampi(d, 0, 999) / 1000.0f; } }

/* ---------- the link ---------- */
static Buf *to_host(void) { return L.mode == L_OWN ? &W.c[0].in : &L.out; }
static void ask(int type, int a, int b) { if (L.mode != L_OWN && L.mode != L_AWAY) return; Msg m; m_begin(&m, type); w8(&m, a); w8(&m, b); m_send(&m, to_host()); L.sent = now_s; }
static void ask_text(int type, const char *s) { Msg m; m_begin(&m, type); wstr(&m, s); m_send(&m, to_host()); L.sent = now_s; }
static void say_hello(void) { char t[CHARTXT]; char_text(&me, t, sizeof t); Msg m; m_begin(&m, C_HELLO); w16(&m, VW_PROTO); w32(&m, vw_rules); wstr(&m, t); m_send(&m, to_host()); }
static void trade_forget(void);
static void forget_world(void) { memset(V, 0, sizeof V); my_ent = -1; cast_act = 255; memset(rec, 0, sizeof rec); share_code = 0; chain_n = chain_s = 0; meal = 0; memset(picks_up, 0, sizeof picks_up); trade_forget(); }
static void link_down(void) {
    if (L.fd != BADSOCK) sock_close(L.fd);
    L.fd = BADSOCK; L.in.n = L.out.n = 0; L.mode = L_NONE; L.fetch = 0; L.bye = 0; L.next_me = 0; L.next_ip[0] = 0;
}
static char device_name[32];
static void start_own(int open) {
    link_down(); forget_world();
    sim_start(device_name, 0, &realm, daytime);
    W.c[0].used = 1;
    L.mode = L_OWN; L.heard = now_s; playing = 1;
    snprintf(L.host, sizeof L.host, "%s", device_name);
    if (open && !sim_open()) add_log(LC_BAD, "Others can't join: another program is using the network port.");
    say_hello();
}
static void read_link(Buf *b);
/* our own world ends: swaps on the way are called off first, and we hear of it */
static void own_ends(void) {
    if (!W.on) return;
    if (playing && L.mode == L_OWN) { deals_stop(); if (W.c[0].ready) { send_char(&W.c[0]); read_link(&W.c[0].out); } }
    save_realm();
}
static void start_away(const char *where) {
    if (W.on) { own_ends(); sim_stop(); }
    link_down();
    L.fd = tcp_connect(where);
    snprintf(L.where, sizeof L.where, "%s", where);
    if (L.fd == BADSOCK) { snprintf(L.why, sizeof L.why, "\"%.30s\" is not an address like 192.168.1.20.", where); return; }
    L.mode = L_CONNECTING; L.since = L.heard = now_s;
}
static void leave_world(void) {
    own_ends();
    if (playing) save_char(&me);
    if (W.on) sim_stop();
    if (L.mode == L_AWAY && L.fd != BADSOCK) sock_pump(L.fd, &L.in, &L.out);
    link_down(); forget_world(); playing = 0; L.retry_until = 0;
    load_chars();
}
/* The host went quiet. It may only have slept, or our own Wi-Fi did, so ask it
   again for a few seconds (not after a goodbye). Then the player who was in its
   world longest takes over: that is us, or a device whose address we know. */
static struct { int stage, mine; char ip[24]; } R;
static void retry(const char *where, double secs) { snprintf(L.retry_ip, sizeof L.retry_ip, "%s", where); L.retry_until = now_s + secs; L.retry_at = now_s + 0.7; }
static void take_over(void) {
    R.stage = 2;
    if (R.mine) { L.retry_until = 0; start_own(1); add_log(LC_SYS, "The host has left. This device is hosting the world now."); }
    else if (R.ip[0]) retry(R.ip, 9);
    else { L.retry_until = 0; start_own(0); add_log(LC_SYS, "The host has left. You carry on in a world of your own."); }
}
static void host_gone(int said_bye) {
    char where[40];
    R.stage = 1; R.mine = L.next_me;
    snprintf(R.ip, sizeof R.ip, "%s", L.next_ip); snprintf(where, sizeof where, "%s", L.where);
    me.zone = (u8)my_zone; me.x = (int)my_x; me.y = (int)my_y;
    save_char(&me);
    link_down(); my_ent = -1;
    if (said_bye) take_over(); else retry(where, 4);
}

/* a trade face to face, ours first; and the bazaar we are looking at */
static struct { int st, who, ver, yes[2], n[2], told; Good g[2][NGOODS]; u32 m[2]; double at; } TR;
static struct { int who, n; Ware w[NSHOP]; } SH = {.who = -1};
static double SH_at;
static void on_event(int ev, int src, int dst, int v, int w);       /* pictures and sounds: main.c */
static void on_warp(float dx, float dy);
static void trade_forget(void) { memset(&TR, 0, sizeof TR); SH.who = -1; SH.n = 0; }
static void on_fish(int st, int k, int w);                         /* work.h */
static void on_message(int t, Rd *r) {
    switch (t) {
    case S_WELCOME: my_ent = r8(r); rstr(r, L.host, sizeof L.host); playing = 1; L.retry_until = 0; break;
    case S_REFUSE: rstr(r, L.why, sizeof L.why); link_down(); if (playing && !L.retry_until) { start_own(0); add_log(LC_BAD, L.why); L.why[0] = 0; } break;
    case S_WARP: { float x = my_x, y = my_y; my_zone = clampi(r8(r), 0, NZONES - 1); my_x = r16(r); my_y = r16(r); int perch = r8(r) != 0; if (my_ent >= 0) { V[my_ent].perch = perch; if (perch || indoors(my_zone)) V[my_ent].fly = perch; } on_warp(my_x - x, my_y - y); break; }
    case S_CHAR: { char s[CHARTXT + 1]; Char c; rstr(r, s, sizeof s); u32 no = r32(r); int must = r8(r); if (!r->bad && char_parse(&c, s) && !strcmp(c.id, me.id)) { int news = c.lvl[c.job] != me.lvl[c.job] || c.marks != me.marks; if (!strstr(s, "\nbody ")) c.style = me.style; me = c; int ok = 0; if (must || news || now_s - saved_at > 10) ok = save_char(&me); if (must && ok) { Msg m; m_begin(&m, C_SAVED); w32(&m, no); m_send(&m, to_host()); } } break; }
    case S_FETCHED: { char s[CHARTXT + 1]; Char c; rstr(r, s, sizeof s); if (!r->bad && char_parse(&c, s)) { saved_hash = 0; save_char(&c); load_chars(); snprintf(L.why, sizeof L.why, "%s is on this device now.", c.name); } link_down(); break; }
    case S_ME: cast_act = r8(r); cast_pct = r8(r); for (int a = 0; a < NACTS; a++) rec[a] = r8(r); chain_n = r8(r); chain_s = r8(r); meal = r8(r) % NITEMS; meal_min = r8(r); break;
    case S_FISH: { int st = r8(r), k = r8(r), w = r16(r); if (!r->bad) on_fish(st, k, w); break; }
    case S_TRADE: {
        int st = r8(r), who = r8(r), ver = r16(r), a = r8(r), b = r8(r);
        Good g[2][NGOODS] = {{{0, 0}}};
        int n[2] = {0, 0};
        u32 q[2] = {0, 0};
        for (int s = 0; s < 2; s++) { q[s] = r32(r); n[s] = clampi(r8(r), 0, NGOODS); for (int i = 0; i < n[s]; i++) { int it = r8(r), k = r8(r); g[s][i] = (Good){(u8)clampi(it, 0, NITEMS - 1), (u8)k}; } }
        if (r->bad || st > TR_OPEN) break;
        if (st == TR_ASKED) { if (TR.st != TR_OPEN) { TR.st = TR_ASKED; TR.who = who; TR.at = now_s; TR.told = 0; } break; }
        if (st == TR_OFF && TR.st == TR_ASKED) break;
        if (st != TR.st || q[1] != TR.m[1] || n[1] != TR.n[1] || memcmp(g[1], TR.g[1], sizeof g[1])) TR.at = now_s;
        TR.st = st; TR.who = who; TR.ver = ver; TR.yes[0] = a; TR.yes[1] = b;
        memcpy(TR.g, g, sizeof g); memcpy(TR.n, n, sizeof n); memcpy(TR.m, q, sizeof q);
        break; }
    case S_SHOP: {
        int who = r8(r), n = clampi(r8(r), 0, NSHOP);
        Ware w[NSHOP];
        for (int i = 0; i < n; i++) { w[i].item = (u8)clampi(r8(r), 0, NITEMS - 1); w[i].n = (u8)r8(r); w[i].price = r32(r); }
        if (!r->bad) { SH.who = who < FIRSTMOB ? who : -1; SH.n = n; memcpy(SH.w, w, sizeof(Ware) * (size_t)n); }
        break; }
    case S_PICKS: for (int i = 0; i < MAXSPOTS / 8; i++) picks_up[i] = (u8)r8(r); break;
    case S_EV: { int e = r8(r), a = r8(r), b = r8(r), v = r16(r), w = r8(r); if (!r->bad && a < MAXENT && b < MAXENT) on_event(e, a, b, v, w); break; }
    case S_LOG: { int c = r8(r); char s[200]; rstr(r, s, sizeof s); add_log(clampi(c, 0, 5), s); break; }
    case S_CODE: share_code = r16(r); break;
    case S_NEXT: L.next_me = r8(r); rstr(r, L.next_ip, sizeof L.next_ip); break;
    case S_WORLD: realm.sparks = r32(r); realm.wardens = r32(r); daytime = clampi(r16(r), 0, 999) / 1000.0f; break;
    case S_BYE: if (L.mode == L_AWAY) { L.heard = -100; L.bye = 1; } break;
    case S_SNAP: {
        int n = r8(r);
        snap_no++;
        for (int k = 0; k < n && !r->bad; k++) {
            int i = r8(r), tz = r8(r), kind = r8(r), lvl = r8(r);
            float x = r16(r) / 5.0f, y = r16(r) / 5.0f;
            if (i >= MAXENT) { r->bad = 1; break; }
            View *e = &V[i], o = *e;
            int fresh = !e->type || e->type != tz >> 4 || e->kind != kind || snap_no - e->seen > 5;
            e->type = tz >> 4; e->zone = tz & 15; e->kind = clampi(kind, 0, e->type == E_MOB ? NMOBS - 1 : NJOBS - 1); e->lvl = lvl; e->nx = x; e->ny = y;
            e->flags = r8(r); e->dir = r8(r) & 3; e->target = r8(r); e->part = r8(r) / 200.0f; e->buffs = r16(r); e->link = r8(r);
            if (e->type != E_MOB) { e->hp = r16(r); e->mhp = r16(r); e->mp = r16(r); e->mmp = r16(r); e->focus = r16(r); e->skin = r8(r) % 5; e->hair = r8(r) % 6; e->style = r8(r) & 7; e->ride = r8(r); e->fly = e->ride >> 3 & 1; e->perch = e->ride >> 5 & 1; e->shop = e->ride >> 4 & 1; e->ride = (e->ride & 7) % (NCOATS + 1); rstr(r, e->name, sizeof e->name); }
            if (fresh || o.zone != e->zone || hypotf(x - e->x, y - e->y) > 70 + hypotf(e->ox, e->oy)) { e->x = x; e->y = y; e->flash = e->ox = e->oy = 0; }
            if (e->type < E_PLAYER || e->type > E_MOB || e->zone >= NZONES) e->type = E_NONE;
            e->seen = snap_no;
        }
        for (int i = 0; i < MAXENT; i++) if (V[i].type && V[i].seen != snap_no) V[i].type = E_NONE;
        break; }
    }
}
static void read_link(Buf *b) {
    static u8 tmp[4096];
    Rd r;
    int t, mode = L.mode;
    for (int k = 0; k < 400 && (t = m_take(b, tmp, &r)) != 0; k++) {
        if (t < 0) { if (L.mode == L_AWAY) L.heard = -100; return; }
        if (L.heard > 0) L.heard = now_s;
        on_message(t, &r);
        if (L.mode != mode) return;
    }
}
static void client_update(float dt) {
    if (W.on) { sim_update(now_s, dt); read_link(&W.c[0].out); }
    if (L.mode == L_CONNECTING) {
        int k = tcp_ready(L.fd);
        if (k < 0 || (k == 0 && now_s - L.since > (L.retry_until ? 2 : 5))) { link_down(); if (!L.retry_until) snprintf(L.why, sizeof L.why, "No world answered at %s. Is it open, and on the same Wi-Fi? A firewall on the host can also stop it.", L.where); }
        else if (k > 0) { L.mode = L_AWAY; L.heard = now_s; if (L.fetch) { Msg m; m_begin(&m, C_FETCH); w16(&m, L.fetch); m_send(&m, &L.out); } else say_hello(); }
    }
    if (L.mode == L_AWAY) {
        int up = sock_pump(L.fd, &L.in, &L.out);
        read_link(&L.in);
        if (L.mode == L_AWAY) {
            if (now_s - L.sent > 2) { L.sent = now_s; Msg m; m_begin(&m, C_PING); m_send(&m, &L.out); }
            if (!up || now_s - L.heard > 9) { if (playing && my_ent >= 0) host_gone(L.bye); else { link_down(); if (!L.why[0]) snprintf(L.why, sizeof L.why, "The connection was lost."); } }
        }
    }
    if (L.retry_until && L.mode == L_NONE) {
        if (now_s > L.retry_until) { if (R.stage == 1) take_over(); else { L.retry_until = 0; start_own(0); add_log(LC_SYS, "The host has left. You carry on in a world of your own."); } }
        else if (now_s > L.retry_at) { double u = L.retry_until; char ip[40]; snprintf(ip, sizeof ip, "%s", L.retry_ip); L.retry_at = now_s + 1; my_ent = -1; start_away(ip); L.retry_until = u; }
    }
    /* tell the host where we stand */
    static float sx, sy;
    static int sd, sm;
    if (playing && my_ent >= 0 && now_s - L.moved > 0.1 && (sx != my_x || sy != my_y || sd != my_dir || sm != my_moving || now_s - L.moved > 1)) {
        L.moved = L.sent = now_s; sx = my_x; sy = my_y; sd = my_dir; sm = my_moving;
        Msg m; m_begin(&m, C_MOVE); w8(&m, my_zone); w16(&m, (int)my_x); w16(&m, (int)my_y); w8(&m, my_dir); w8(&m, my_moving); m_send(&m, to_host());
    }
    /* others glide to where they were last seen */
    for (int i = 0; i < MAXENT; i++) if (V[i].type) {
        View *e = &V[i];
        float dx = e->nx + e->ox - e->x, dy = e->ny + e->oy - e->y, k = clampf(dt * 9, 0, 1), most = 210 * dt / (hypotf(dx, dy) + 0.01f);
        if (k > most && (e->ox != 0 || e->oy != 0)) k = most;       /* walking to its place in a fight, not flying there */
        e->x += dx * k; e->y += dy * k;
        if (e->flash > 0) e->flash -= dt;
    }
    static double rs;
    if (W.on && now_s - rs > 60) { rs = now_s; save_realm(); }
}
#endif
