/* ---------- the in-game menu (M in a game, on the handhelds) ----------
 *
 * Settings > Controls > M in a game (pref ember/qmenu):
 *   0 Quick menu (default): RetroArch's Quick Menu opens at once over the
 *     paused game, with nothing closed or reloaded (QUICK_MENU, Ember's
 *     RetroArch patch 0004; B on it goes back to the game). Its rows are
 *     trimmed to the useful ones (write_menu_cfg), save states show their
 *     pictures, and Close Content goes back to Ember.
 *   1 Ember menu: the menu below, drawn by Ember (slower: the game reopens)
 *   2 RetroArch menu: RetroArch's whole menu, as before
 * /run/ember-qmenu holds 2 (quick menu) or 1 (Ember menu) for ember-padd.
 *
 * The Ember menu: RetroArch draws on the screen itself while a game runs
 * (KMS), so the launcher can't draw over it. Instead, M tapped in a game
 * tells RetroArch to close: it saves the resume
 * point (<game>.state.auto) and a picture of that moment (.state.auto.png) on
 * the way out, as it does for M + START. The launcher sees
 * /run/ember-qmenu-open and shows this menu over that picture; Resume starts
 * the game again from the resume point (about a second for 8/16-bit games, a
 * few for PlayStation).
 *
 *   Resume            the game, from where it was
 *   Save state        a NEW save every time (the next free number, up to 999):
 *                     the resume point and its picture copied. Nothing is
 *                     ever overwritten, as with SELECT + R1 (savestate_auto_index)
 *   Load state        "Your saves": every save of the game, newest first, each
 *                     with its picture, number and date and time, and the
 *                     auto-save (where you left off) first; becomes the resume point
 *   Manual / Map      the game's manual and map, when it has them (manual.h);
 *                     holding M in the game opens them straight away
 *   Restart           from the beginning (in-game saves stay)
 *   Game options      the X menu (controls, filter, d-pad...)
 *   RetroArch menu    the game again with RetroArch's own menu open
 *   Quit game         back to the list
 *
 * The states are RetroArch's own files, <game>.state<N> and .state<N>.png in
 * saves/<console folder>/, so RetroArch's menu, the hotkeys and other systems
 * on the same card (Knulli, Batocera) see the same slots.
 *
 * The Ember menu isn't used (the quick menu is, instead) with netplay and
 * RetroAchievements hardcore (it refuses to load states, so Resume would
 * restart the game). Neither is used for ports and emulator apps, nor in the
 * computer and Android apps (their own pause menus).
 *
 * Also here: a game's saved states from its X menu (Save states), a
 * "Saved: Save 15 at 3:42 PM" message in the game whenever a new save appears
 * (SELECT + R1 or RetroArch's Quick Menu; qm_watch), and
 * Settings > System > On start-up: Resume last game.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#define QM_MAXSLOT 999          /* RetroArch's highest state number */
#define QM_LIST (QM_MAXSLOT + 2)        /* every numbered save, slot 0 and the auto-save */
#define QM_AUTO (-1)            /* the "slot" of the resume point, <game>.state.auto */
enum { QM_RESUME, QM_SAVE, QM_LOAD, QM_RESTART, QM_OPTIONS, QM_RAMENU, QM_QUIT, QM_MANUAL };
enum { QMV_MENU, QMV_LOAD, QMV_MANUAL };

typedef struct { int slot; time_t mtime; SDL_Texture *tex; int tried; } QmState;

static struct {
    int sys;
    char path[PATH_LEN], label[256];
    enum Screen ret;            /* where Quit game goes */
    int view, sel, armed;
    int msel;                   /* the menu's row, kept while a grid is open */
    int items[8], n;
    int from_gm;                /* opened from a game's X menu: B goes back there */
    SDL_Texture *bg;            /* the moment the game was left */
    SDL_Texture *blur;          /* the same, blurred, for behind the menu */
    QmState st[QM_LIST];
    int nst, top, newest;       /* newest: the index of the newest numbered save, or -1 */
    char where[PATH_LEN];       /* the folder they are in, from the card's top ("saves/snes") */
} qm;
static int qm_ra_menu_once;     /* the next game opens with RetroArch's menu showing */
static int qm_boot_due;         /* the start-up animation ended: resume the last game */
static int qm_boot_skip;        /* B pressed during the start-up animation */
static char qm_boot_marker[PATH_LEN];   /* set while a start-up resume is getting going */

static const char *qm_flag_run(void) { return env_or("EMBER_QMENU_RUN", RP("/run/ember-qmenu")); }
static const char *qm_open_run(void) { return env_or("EMBER_QMENU_OPEN_RUN", RP("/run/ember-qmenu-open")); }

#include "manual.h"             /* the game's manual and map (QMV_MANUAL) */

/* "<saves>/<folder>/<game>.state": the stem of every state file of a game */
static void qm_state_base(const char *rom, char *p, size_t n) {
    resume_path(rom, p, n);
    size_t l = strlen(p);
    if (l > 5 && !strcmp(p + l - 5, ".auto")) p[l - 5] = 0;
}
static void qm_slot_path(const char *rom, int slot, char *p, size_t n) {
    if (slot == QM_AUTO) { resume_path(rom, p, n); return; }
    char b[PATH_LEN + 600];
    qm_state_base(rom, b, sizeof b);
    if (slot > 0) snprintf(p, n, "%s%d", b, slot);
    else snprintf(p, n, "%s", b);
}

static int qm_copy(const char *from, const char *to) {
    FILE *in = fopen(from, "rb");
    if (!in) return -1;
    char tmp[PATH_LEN + 700];
    snprintf(tmp, sizeof tmp, "%s.tmp", to);
    FILE *out = fopen(tmp, "wb");
    if (!out) { fclose(in); return -1; }
    char buf[65536];
    size_t k;
    int bad = 0;
    while ((k = fread(buf, 1, sizeof buf, in)) > 0) if (fwrite(buf, 1, k, out) != k) { bad = 1; break; }
    if (ferror(in)) bad = 1;
    fclose(in);
    if (fclose(out) != 0) bad = 1;
    if (bad || rename(tmp, to) != 0) { remove(tmp); return -1; }
    return 0;
}

static int qm_mode(void) { int m = pref_int("ember/qmenu", 0); return m >= 0 && m <= 2 ? m : 0; }
/* what M does in this game: 2 RetroArch's quick menu, 1 Ember's menu, 0 RetroArch's menu */
static int qm_allowed(const System *s, const Net *net) {
    if (DESKTOP) return 0;
    if (!strcmp(s->core, "port") || !strncmp(s->core, "app:", 4)) return 0;
    int m = qm_mode();
    if (m == 2) return 0;
    if (m == 1 && !net && !(G.ra_on && G.ra_hardcore)) return 1;
    return 2;
}

static SDL_Texture *qm_load_png(const char *p) {
    SDL_Surface *sf = file_exists(p) ? IMG_Load(p) : NULL;
    if (!sf) return NULL;
    SDL_Texture *t = SDL_CreateTextureFromSurface(G.ren, sf);
    SDL_FreeSurface(sf);
    return t;
}
/* a soft copy: shrunk to a few dozen pixels and drawn back large, smoothed */
static SDL_Texture *qm_load_blur(const char *p) {
    SDL_Surface *sf = file_exists(p) ? IMG_Load(p) : NULL;
    if (!sf) return NULL;
    SDL_Surface *src = SDL_ConvertSurfaceFormat(sf, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_FreeSurface(sf);
    if (!src) return NULL;
    int w = 32, h = src->w > 0 ? 32 * src->h / src->w : 24;
    if (h < 8) h = 8;
    SDL_Surface *sm = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    SDL_Texture *t = NULL;
    if (sm) {
        SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE);
        SDL_BlitScaled(src, NULL, sm, NULL);
        t = SDL_CreateTextureFromSurface(G.ren, sm);
        if (t) SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
        SDL_FreeSurface(sm);
    }
    SDL_FreeSurface(src);
    return t;
}

static void qm_free_states(void) {
    for (int i = 0; i < qm.nst; i++) if (qm.st[i].tex) SDL_DestroyTexture(qm.st[i].tex);
    memset(qm.st, 0, sizeof qm.st);
    qm.nst = 0;
}
static void qm_free(void) {
    qm_free_states();
    mn_free();
    if (qm.bg) SDL_DestroyTexture(qm.bg);
    if (qm.blur) SDL_DestroyTexture(qm.blur);
    qm.bg = qm.blur = NULL;
}

static int qm_cmp_new(const void *a, const void *b) {
    time_t x = ((const QmState *)a)->mtime, y = ((const QmState *)b)->mtime;
    return x < y ? 1 : x > y ? -1 : 0;
}

/* calls f for each numbered save of a game: <stem> (slot 0) or <stem><1-3
   digits> (slot N) in its folder; not .auto, .png or anything else. Stops when
   f returns nonzero. */
static int qm_each_state(const char *rom, int (*f)(int slot, time_t mtime, void *u), void *u) {
    char dir[PATH_LEN + 600];
    qm_state_base(rom, dir, sizeof dir);
    char *sl = strrchr(dir, '/');
    if (!sl) return 0;
    *sl = 0;
    const char *stem = sl + 1;
    size_t sn = strlen(stem);
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    int r = 0;
    while (!r && (e = readdir(d))) {
        if (strncmp(e->d_name, stem, sn)) continue;
        const char *rest = e->d_name + sn;
        int ok = strlen(rest) <= 3;
        for (const char *c = rest; *c; c++) if (*c < '0' || *c > '9') ok = 0;
        if (!ok) continue;
        char p[PATH_LEN * 2];
        struct stat sb;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (stat(p, &sb) != 0 || !S_ISREG(sb.st_mode)) continue;
        r = f(*rest ? atoi(rest) : 0, sb.st_mtime, u);
    }
    closedir(d);
    return r;
}

typedef struct { QmState *out; int n, max; } QmCollect;
static int qm_collect(int slot, time_t mtime, void *u) {
    QmCollect *c = u;
    if (c->n >= c->max) return 1;
    memset(&c->out[c->n], 0, sizeof c->out[c->n]);
    c->out[c->n].slot = slot;
    c->out[c->n].mtime = mtime;
    c->n++;
    return 0;
}
static int qm_found(int slot, time_t mtime, void *u) { (void)slot; (void)mtime; (void)u; return 1; }

/* "Your saves": the auto-save (where you left off) first, then every
   numbered save, newest first. Pictures are loaded as they are drawn (qm_thumb). */
static int qm_scan_into(const char *rom, QmState *out, int max) {
    int n = 0;
    char rp[PATH_LEN + 600];
    struct stat sb;
    resume_path(rom, rp, sizeof rp);
    if (stat(rp, &sb) == 0 && S_ISREG(sb.st_mode)) {
        memset(&out[0], 0, sizeof out[0]);
        out[0].slot = QM_AUTO;
        out[0].mtime = sb.st_mtime;
        n = 1;
    }
    QmCollect c = {out + n, 0, max - n};
    qm_each_state(rom, qm_collect, &c);
    qsort(out + n, c.n, sizeof *out, qm_cmp_new);
    return n + c.n;
}
static void qm_scan(void) {
    qm_free_states();
    qm.nst = qm_scan_into(qm.path, qm.st, QM_LIST);
    qm.newest = -1;
    for (int i = 0; i < qm.nst; i++) if (qm.st[i].slot != QM_AUTO) { qm.newest = i; break; }
    /* where they are, as seen on the card: "saves/snes" */
    char b[PATH_LEN + 600];
    qm_state_base(qm.path, b, sizeof b);
    char *sl = strrchr(b, '/');
    if (sl) *sl = 0;
    size_t rl = strlen(G.roms_dir);
    const char *w = !strncmp(b, G.roms_dir, rl) && b[rl] == '/' ? b + rl + 1 : b;
    snprintf(qm.where, sizeof qm.where, "%s", w);
}
/* whether the game has a numbered save (with_auto: or an auto-save) */
static int qm_has_states(const char *rom, int with_auto) {
    if (with_auto) {
        char rp[PATH_LEN + 600];
        resume_path(rom, rp, sizeof rp);
        if (file_exists(rp)) return 1;
    }
    return qm_each_state(rom, qm_found, NULL);
}

/* the number a new save gets: one after the highest, as RetroArch does
   (savestate_auto_index); past 999, the lowest free one; -1 when all are used */
static int qm_used_slot(int slot, time_t mtime, void *u) {
    (void)mtime;
    if (slot >= 0 && slot <= QM_MAXSLOT) ((unsigned char *)u)[slot] = 1;
    return 0;
}
static int qm_next_slot(const char *rom) {
    static unsigned char used[QM_MAXSLOT + 1];
    memset(used, 0, sizeof used);
    qm_each_state(rom, qm_used_slot, used);
    int hi = 0;
    for (int i = 1; i <= QM_MAXSLOT; i++) if (used[i]) hi = i;
    if (hi < QM_MAXSLOT) return hi + 1;
    for (int i = 1; i <= QM_MAXSLOT; i++) if (!used[i]) return i;
    return -1;
}

static SDL_Texture *qm_thumb(QmState *s) {
    if (s->tried) return s->tex;
    s->tried = 1;
    if (!s->mtime) return NULL;
    char p[PATH_LEN + 640], png[PATH_LEN + 700];
    qm_slot_path(qm.path, s->slot, p, sizeof p);
    snprintf(png, sizeof png, "%s.png", p);
    s->tex = qm_load_png(png);
    return s->tex;
}
/* pictures far off the screen are let go: a game can have hundreds of saves */
static void qm_thumb_forget(QmState *s) {
    if (s->tex) SDL_DestroyTexture(s->tex);
    s->tex = NULL;
    s->tried = 0;
}

static void qm_build_items(void) {
    qm.n = 0;
    qm.items[qm.n++] = QM_RESUME;
    /* rows can be hidden in Settings > Controls > In-game menu rows (qmrows.h) */
    if (!qr_hidden(QR_STATES)) qm.items[qm.n++] = QM_SAVE;
    if (!qr_hidden(QR_STATES) && qm_has_states(qm.path, 0)) qm.items[qm.n++] = QM_LOAD;
    if (!qr_hidden(QR_MANUAL) && mn_available(qm.sys, qm.path)) qm.items[qm.n++] = QM_MANUAL;
    if (!qr_hidden(QR_RESTART)) qm.items[qm.n++] = QM_RESTART;
    if (!qr_hidden(QR_OPTIONS)) qm.items[qm.n++] = QM_OPTIONS;
    if (!qr_hidden(QR_RAMENU)) qm.items[qm.n++] = QM_RAMENU;
    qm.items[qm.n++] = QM_QUIT;
}

static void qm_set(int sys, const char *rom) {
    qm_free();
    qm.sys = sys;
    snprintf(qm.path, sizeof qm.path, "%s", rom);
    const char *b = strrchr(rom, '/');
    make_label(b ? b + 1 : rom, qm.label, sizeof qm.label);
    char rp[PATH_LEN + 600], png[PATH_LEN + 640];
    resume_path(rom, rp, sizeof rp);
    snprintf(png, sizeof png, "%s.png", rp);
    qm.bg = qm_load_png(png);
    qm.blur = qm_load_blur(png);
    qm.armed = 0;
}

/* after a game closed because M was tapped (launch_net_run) */
static void qm_open(int sys, const char *rom, enum Screen ret) {
    qm_set(sys, rom);
    qm.ret = ret;
    qm.from_gm = 0;
    qm.view = QMV_MENU;
    qm.sel = 0;
    qm_build_items();
    G.screen = SCR_QMENU;
    if (qm_want_manual) {                   /* M was held: the manual, B back to the game */
        qm_want_manual = 0;
        if (mn_available(sys, rom)) mn_open_view(MN_BACK_GAME);
    }
}

/* a game's states from its X menu (the game isn't running) */
static void qm_open_states(int sys, const char *rom) {
    qm_set(sys, rom);
    qm.ret = G.gm_ret;
    qm.from_gm = 1;
    qm.view = QMV_LOAD;
    qm.sel = qm.top = 0;
    qm_scan();
    qm_build_items();
    G.screen = SCR_QMENU;
}

static void qm_close(void) {
    qm_free();
    G.screen = qm.ret;
}

/* leaves the menu and starts the game again (from its resume point unless
   restart) */
static void qm_play(int restart, int ra_menu) {
    int sys = qm.sys;
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s", qm.path);
    qm_close();
    if (restart) {
        /* the resume point is replaced when this run closes: one step back kept */
        char rp[PATH_LEN + 600], u[PATH_LEN + 640];
        resume_path(path, rp, sizeof rp);
        snprintf(u, sizeof u, "%s.undo", rp);
        if (file_exists(rp)) qm_copy(rp, u);
        no_resume = 1;
    }
    qm_ra_menu_once = ra_menu;
    pads_skip_once = 1;                     /* the players were picked when it started */
    launch(sys, path);
}

/* hh:mm in the clock's own style (12 or 24 hour, Settings) */
static void qm_clock(const struct tm *tm, char *out, size_t n) {
    if (pref_int("ember/clock_24h", 0)) snprintf(out, n, "%02d:%02d", tm->tm_hour, tm->tm_min);
    else snprintf(out, n, "%d:%02d %s", (tm->tm_hour + 11) % 12 + 1, tm->tm_min, tm->tm_hour < 12 ? "AM" : "PM");
}
/* when a save was made, plainly: "Today 3:42 PM", "Yesterday 9:10 PM",
   "Mon 8:05 AM", "12 Dec 3:42 PM", "12 Dec 2025" */
static void qm_when(time_t t, char *out, size_t n) {
    struct tm tm, now;
    time_t tn = time(NULL);
    localtime_r(&t, &tm);
    localtime_r(&tn, &now);
    char hm[24], day[32];
    qm_clock(&tm, hm, sizeof hm);
    /* days between the two dates, by the calendar (not 24-hour spans) */
    struct tm a = tm, b = now;
    a.tm_hour = b.tm_hour = 12; a.tm_min = b.tm_min = a.tm_sec = b.tm_sec = 0; a.tm_isdst = b.tm_isdst = -1;
    long days = (long)((mktime(&b) - mktime(&a) + 43200) / 86400);
    if (days == 0) snprintf(day, sizeof day, "%s", tr("Today"));
    else if (days == 1) snprintf(day, sizeof day, "%s", tr("Yesterday"));
    else if (days > 1 && days < 7) strftime(day, sizeof day, "%a", &tm);
    else {
        char mon[16];
        strftime(mon, sizeof mon, "%b", &tm);
        if (tm.tm_year != now.tm_year) { snprintf(out, n, "%d %s %d", tm.tm_mday, mon, tm.tm_year + 1900); return; }
        snprintf(day, sizeof day, "%d %s", tm.tm_mday, mon);
    }
    snprintf(out, n, "%s %s", day, hm);
}

/* Every play session is kept: when a game is closed (M + START, Quit game,
   RetroArch's Close Content...) its resume point, which RetroArch overwrites
   each time, is also copied to a new numbered save with its picture, so
   "Your saves" holds one per session until they're deleted (Y). Sessions under
   a minute (a quick look) only update the resume point. */
#ifndef QM_KEEP_MIN_SECS
#define QM_KEEP_MIN_SECS 60
#endif
static time_t qm_sess_t0;               /* when the game of this session started */
static time_t qm_sess_saved;            /* resume point already copied by Save state */
static char qm_sess_rom[PATH_LEN];
static void qm_keep_session(void) {
    if (!qm_sess_rom[0]) return;
    char rom[PATH_LEN];
    snprintf(rom, sizeof rom, "%s", qm_sess_rom);
    qm_sess_rom[0] = 0;
    if (time(NULL) - qm_sess_t0 < QM_KEEP_MIN_SECS) return;
    char rp[PATH_LEN + 600], dst[PATH_LEN + 640], a[PATH_LEN + 700], b[PATH_LEN + 700];
    resume_path(rom, rp, sizeof rp);
    struct stat st;
    if (stat(rp, &st) != 0 || st.st_mtime < qm_sess_t0) return;  /* not saved in this session */
    if (st.st_mtime == qm_sess_saved) return;                      /* Save state just kept it */
    int slot = qm_next_slot(rom);
    if (slot < 0) return;
    qm_slot_path(rom, slot, dst, sizeof dst);
    if (qm_copy(rp, dst) != 0) return;
    snprintf(a, sizeof a, "%s.png", rp);
    snprintf(b, sizeof b, "%s.png", dst);
    if (file_exists(a)) qm_copy(a, b); else remove(b);
#ifndef _WIN32                          /* the Windows app never gets here (qw.on is 0 on a computer) */
    /* the copies get the time the game was left, not the time of the copy */
    struct utimbuf ut = {st.st_mtime, st.st_mtime};
    utime(dst, &ut);
    if (file_exists(b)) utime(b, &ut);
#endif
}

/* Save state: a new save every time, never over an old one */
static void qm_save_new(void) {
    char rp[PATH_LEN + 600], dst[PATH_LEN + 640], a[PATH_LEN + 700], b[PATH_LEN + 700];
    resume_path(qm.path, rp, sizeof rp);
    if (!file_exists(rp)) { toast("Nothing to save yet: play the game first"); return; }
    int slot = qm_next_slot(qm.path);
    if (slot < 0) { toast("All 999 saves are used: delete some old ones in X > Save states"); return; }
    qm_slot_path(qm.path, slot, dst, sizeof dst);
    if (qm_copy(rp, dst) != 0) { toast("Could not save: is the card full or read-only?"); return; }
    snprintf(a, sizeof a, "%s.png", rp);
    snprintf(b, sizeof b, "%s.png", dst);
    if (file_exists(a)) qm_copy(a, b); else remove(b);
    struct stat rs;
    if (stat(rp, &rs) == 0) qm_sess_saved = rs.st_mtime;
    char m[96];
    snprintf(m, sizeof m, "%s %d", tr("Saved as Save"), slot);
    toast(m);
    qm_build_items();
}

/* Y in Your saves: a numbered save and its picture go, after a second press */
static void qm_delete(int i) {
    QmState *s = &qm.st[i];
    if (s->slot == QM_AUTO) return;
    char p[PATH_LEN + 640], png[PATH_LEN + 700];
    qm_slot_path(qm.path, s->slot, p, sizeof p);
    snprintf(png, sizeof png, "%s.png", p);
    if (remove(p) != 0) { toast("Could not delete that save"); return; }
    remove(png);
    char m[64];
    snprintf(m, sizeof m, "%s %d", tr("Deleted Save"), s->slot);
    toast(m);
    qm_scan();
    if (qm.sel >= qm.nst) qm.sel = qm.nst ? qm.nst - 1 : 0;
    qm_build_items();
}

/* the state becomes the resume point, and the game goes on from there. The
   resume point it replaces is kept as .state.auto.undo (one step back) */
static void qm_load(int slot) {
    if (slot == QM_AUTO) { qm_play(0, 0); return; }     /* where you left off: just carry on */
    char rp[PATH_LEN + 600], src[PATH_LEN + 640], a[PATH_LEN + 700], b[PATH_LEN + 700];
    resume_path(qm.path, rp, sizeof rp);
    qm_slot_path(qm.path, slot, src, sizeof src);
    snprintf(a, sizeof a, "%s.undo", rp);
    if (file_exists(rp)) qm_copy(rp, a);
    if (qm_copy(src, rp) != 0) { toast("Could not load that state"); return; }
    snprintf(a, sizeof a, "%s.png", src);
    snprintf(b, sizeof b, "%s.png", rp);
    if (file_exists(a)) qm_copy(a, b); else remove(b);
    qm_play(0, 0);
}

static const char *qm_name(int it) {
    switch (it) {
    case QM_RESUME: return "Resume";
    case QM_SAVE: return "Save state";
    case QM_LOAD: return "Load state";
    case QM_RESTART: return "Restart";
    case QM_OPTIONS: return "Game options";
    case QM_RAMENU: return "RetroArch menu";
    case QM_QUIT: return "Quit game";
    case QM_MANUAL: return mn_row_name(qm.sys, qm.path);
    }
    return "";
}

/* the picture the game was left on, filling the screen, darkened */
static void qm_draw_bg(int dark) {
    SDL_Texture *bg = qm.blur ? qm.blur : qm.bg;
    if (bg) {
        int tw, th;
        SDL_QueryTexture(bg, NULL, NULL, &tw, &th);
        double sc = SDL_max((double)SCREEN_W / tw, (double)SCREEN_H / th);
        int w = (int)(tw * sc), h = (int)(th * sc);
        SDL_Rect r = {(SCREEN_W - w) / 2, (SCREEN_H - h) / 2, w, h};
        SDL_RenderCopy(G.ren, bg, NULL, &r);
    } else {
        SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
        SDL_RenderClear(G.ren);
        draw_wallpaper();
    }
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){C_BG.r / 3, C_BG.g / 3, C_BG.b / 3, (Uint8)dark});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
}

/* title, console, clock and battery along the top */
static void qm_draw_top(const char *what, const char *right) {
    char sub[160];
    int si = qm.sys >= 0 && qm.sys < G.nsys ? qm.sys : -1;
    snprintf(sub, sizeof sub, "%s%s%s", si >= 0 ? G.systems[si].name : "", what ? "  \xC2\xB7  " : "", what ? tr(what) : "");
    draw_text(G.f_med, qm.label, 24, 16, C_TEXT, 0, SCREEN_W - 200);
    draw_text(G.f_small, sub, 24, 46, C_ACCENT2, 0, right ? SCREEN_W / 2 - 30 : SCREEN_W - 200);
    if (right) draw_text(G.f_small, right, SCREEN_W - 24, 46, C_DIM, 2, SCREEN_W / 2 - 30);
    char buf[48];
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(buf, sizeof buf, "%H:%M", &tm);
    int charging, pct = battery_percent(&charging);
    if (pct >= 0) {
        char b2[64];
        snprintf(b2, sizeof b2, "%s   %d%%%s", buf, pct, charging ? "+" : "");
        draw_text(G.f_med, b2, SCREEN_W - 24, 16, C_TEXT, 2, 0);
    } else draw_text(G.f_med, buf, SCREEN_W - 24, 16, C_TEXT, 2, 0);
}

static void qm_draw_menu(void) {
    qm_draw_bg(150);
    qm_draw_top(NULL, NULL);
    int row = 44, w = 300, h = qm.n * row + 24, x = 24, y = 84;
    if (y + h > SCREEN_H - 44) row = (SCREEN_H - 44 - y - 24) / qm.n, h = qm.n * row + 24;
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill_round(x, y, w, h, 18, (Col){C_PANEL.r, C_PANEL.g, C_PANEL.b, 235});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    for (int i = 0; i < qm.n; i++) {
        int yy = y + 12 + i * row, sel = i == qm.sel;
        if (sel) fill_round(x + 10, yy, w - 20, row - 4, 10, C_ACCENT);
        draw_text(G.f_med, qm_name(qm.items[i]), x + 28, yy + (row - 4 - 26) / 2, sel ? C_DARK : C_TEXT, 0, w - 50);
    }
    /* the picture again, not darkened, so the moment is easy to see */
    if (qm.bg) {
        int tw = 4, th = 3;
        SDL_QueryTexture(qm.bg, NULL, NULL, &tw, &th);
        int px = x + w + 24, room = SCREEN_W - px - 24, pw = room, ph = th > 0 && tw > 0 ? pw * th / tw : pw * 3 / 4;
        if (ph > SCREEN_H - 44 - y - 40) { ph = SCREEN_H - 44 - y - 40; pw = ph * tw / th; }
        px += (room - pw) / 2;
        fill_round(px - 6, y - 6, pw + 12, ph + 12, 14, C_PANEL);
        draw_art(qm.bg, px, y, pw, ph);
        draw_text(G.f_small, "Paused here", px + pw / 2, y + ph + 14, C_DIM, 1, pw);
    }
    int it = qm.items[qm.sel];
    const char *hint = it == QM_RESTART ? "From the beginning. In-game saves stay.   A  restart   B  resume"
                     : it == QM_RAMENU ? "Shaders, cheats, core options...   A  open   B  resume"
                     : it == QM_QUIT ? "Where you are is kept: the game picks up here next time.   A  quit"
                     : it == QM_MANUAL ? "Tip: hold M in the game to open it straight away.   A  open"
                     : "A  select     B  resume";
    music_qm_draw();
    draw_footer(hint);
}

/* Your saves: 3 across, 2 rows on the screen (it scrolls). Each card: the
   picture, its name ("Where you left off", "Save 15 - newest") and when it
   was made ("Today 3:42 PM") */
static void qm_draw_grid(void) {
    qm_draw_bg(200);
    char right[PATH_LEN + 64];
    int saves = qm.nst - (qm.nst && qm.st[0].slot == QM_AUTO);
    snprintf(right, sizeof right, "%d %s  \xC2\xB7  %s", saves, tr(saves == 1 ? "save" : "saves"), qm.where);
    qm_draw_top("Your saves", qm.nst ? right : NULL);
    if (!qm.nst) {
        draw_text(G.f_med, "No saves yet", SCREEN_W / 2, 200, C_TEXT, 1, SCREEN_W - 60);
        draw_text(G.f_small, "In a game: SELECT + R1 makes a new save. Quitting keeps your place too.", SCREEN_W / 2, 240, C_DIM, 1, SCREEN_W - 60);
        draw_footer("B  back");
        return;
    }
    const int cols = 3, gap = 14, y0 = 82;
    /* two rows always fit: the pictures give way to the two lines of words */
    int tw = (SCREEN_W - 48 - gap * (cols - 1)) / cols, th = SDL_min(tw * 3 / 5, (SCREEN_H - 34 - y0) / 2 - 62), cell = th + 62;
    int rows = (SCREEN_H - 34 - y0) / cell;
    if (rows < 1) rows = 1;
    int r = qm.sel / cols;
    if (r < qm.top) qm.top = r;
    if (r >= qm.top + rows) qm.top = r - rows + 1;
    /* keep the pictures of the rows on screen and one either side */
    int keep0 = (qm.top - 1) * cols, keep1 = (qm.top + rows + 1) * cols;
    for (int i = 0; i < qm.nst; i++) if (i < keep0 || i >= keep1) qm_thumb_forget(&qm.st[i]);
    for (int i = qm.top * cols; i < qm.nst && i < (qm.top + rows) * cols; i++) {
        int c = i % cols, rr = i / cols - qm.top;
        int x = 24 + c * (tw + gap), y = y0 + rr * cell, sel = i == qm.sel;
        QmState *s = &qm.st[i];
        int arm = sel && qm.armed;
        fill_round(x - 5, y - 5, tw + 10, th + 56, 12, arm ? C_ACCENT2 : sel ? C_ACCENT : C_PANEL);
        fill(x, y, tw, th, C_BG);
        SDL_Texture *t = qm_thumb(s);
        if (t) draw_art(t, x, y, tw, th);
        else draw_text(G.f_small, "No picture", x + tw / 2, y + th / 2 - 10, C_DIM, 1, tw - 10);
        char l[96], when[48];
        if (s->slot == QM_AUTO) snprintf(l, sizeof l, "%s", tr("Where you left off"));
        else if (i == qm.newest) snprintf(l, sizeof l, "%s %d  \xC2\xB7  %s", tr("Save"), s->slot, tr("newest"));
        else snprintf(l, sizeof l, "%s %d", tr("Save"), s->slot);
        qm_when(s->mtime, when, sizeof when);
        draw_text(G.f_small, l, x + tw / 2, y + th + 5, sel ? C_DARK : C_TEXT, 1, tw - 6);
        draw_text(G.f_small, when, x + tw / 2, y + th + 27, sel ? C_DARK : C_DIM, 1, tw - 6);
    }
    QmState *s = &qm.st[qm.sel];
    if (qm.armed) {
        char f[96];
        snprintf(f, sizeof f, "%s %d?     Y  %s     B  %s", tr("Delete Save"), s->slot, tr("yes, delete"), tr("keep it"));
        draw_footer(f);
    }
    else if (s->slot == QM_AUTO) draw_footer(qm.from_gm ? "Saved by itself when you quit.   A  play from here     B  back"
                                                        : "Saved by itself when you paused.   A  carry on     B  back");
    else draw_footer(qm.from_gm ? "A  play from here     Y  delete     B  back" : "A  load and play from here     Y  delete     B  back");
}

static void draw_qmenu(void) {
    if (qm.view == QMV_MANUAL) mn_draw();
    else if (qm.view == QMV_MENU) qm_draw_menu();
    else qm_draw_grid();
}

static void qm_input(enum Action a) {
    if (qm.view == QMV_MANUAL) { mn_input(a); return; }
    if (qm.view != QMV_MENU) {
        int cols = 3, n = qm.nst;
        if (a == A_BACK || a == A_CANCEL) {
            if (qm.armed) { qm.armed = 0; return; }    /* the delete is called off */
            if (qm.from_gm) { qm_close(); return; }
            qm.view = QMV_MENU;
            qm_free_states();
            qm_build_items();
            qm.sel = qm.msel < qm.n ? qm.msel : 0;
            return;
        }
        if (!n) return;
        int old = qm.sel;
        if (a == A_LEFT && qm.sel > 0) qm.sel--;
        if (a == A_RIGHT && qm.sel < n - 1) qm.sel++;
        if (a == A_UP && qm.sel >= cols) qm.sel -= cols;
        if (a == A_DOWN) qm.sel = qm.sel + cols < n ? qm.sel + cols : n - 1;
        if (a == A_PGUP) qm.sel = qm.sel >= cols * 2 ? qm.sel - cols * 2 : 0;
        if (a == A_PGDN) qm.sel = qm.sel + cols * 2 < n ? qm.sel + cols * 2 : n - 1;
        if (qm.sel != old) qm.armed = 0;
        if (a == A_Y && qm.st[qm.sel].slot != QM_AUTO) {
            if (!qm.armed) { qm.armed = 1; return; }
            qm.armed = 0;
            qm_delete(qm.sel);
            if (!qm.nst && qm.from_gm) qm_close();
            return;
        }
        if (a == A_OK && !qm.armed) qm_load(qm.st[qm.sel].slot);
        return;
    }
    if (music_qm_input(a)) return;          /* X / L / R: the music (media.h) */
    if (a == A_UP) qm.sel = (qm.sel + qm.n - 1) % qm.n;
    if (a == A_DOWN) qm.sel = (qm.sel + 1) % qm.n;
    if (a == A_BACK || a == A_MENU) { qm_play(0, 0); return; }
    if (a != A_OK) return;
    qm.msel = qm.sel;
    switch (qm.items[qm.sel]) {
    case QM_RESUME: qm_play(0, 0); break;
    case QM_SAVE: qm_save_new(); qm.sel = 0; break;   /* on Resume: saved, back to the game */
    case QM_LOAD: qm.view = QMV_LOAD; qm_scan(); qm.sel = qm.top = 0; qm.armed = 0;
        if (qm.nst > 1 && qm.st[0].slot == QM_AUTO) qm.sel = 1;     /* the auto-save is Resume: the newest save */
        break;
    case QM_RESTART: qm_play(1, 0); break;
    case QM_OPTIONS: gmenu_open(qm.sys, qm.path); break;     /* B there comes back here */
    case QM_RAMENU: qm_play(0, 1); break;
    case QM_QUIT: qm_keep_session(); qm_close(); cloud_auto(); break;
    case QM_MANUAL: mn_open_view(MN_BACK_MENU); break;
    }
}

/* ---------- Settings > System > On start-up: Resume last game ----------
   After the start-up animation the last game played starts again from where
   it was left (only when it has a resume point). B during the animation goes
   to the home screen instead. A marker file is kept while the game is getting
   going: if Ember starts again and finds it, that game crashed or hung the
   last time, so this once it opens the home screen. */
static void qm_boot_resume(void) {
    char mk[PATH_LEN + 32];
    snprintf(mk, sizeof mk, "%s/ember/boot-resume.pending", G.data_dir);
    if (file_exists(mk)) {
        remove(mk);
        toast("The last game didn't start properly, so Ember opened the home screen");
        return;
    }
    load_recent();
    if (!G.nrecent) return;
    int si = find_system(G.recent[0].sys);
    if (si < 0 || own_program(si)) return;
    char path[PATH_LEN], rp[PATH_LEN + 600];
    snprintf(path, sizeof path, "%s", G.recent[0].path);
    resume_path(path, rp, sizeof rp);
    if (!file_exists(path) || !file_exists(rp)) return;
    FILE *f = fopen(mk, "w");
    if (f) { fprintf(f, "%s\n", path); fclose(f); }
    snprintf(qm_boot_marker, sizeof qm_boot_marker, "%s", mk);
    pads_skip_once = 1;
    launch(si, path);
}
/* in launch_net_run: the game ran long enough (or ended): the marker goes */
static void qm_boot_ok(void) {
    if (!qm_boot_marker[0]) return;
    remove(qm_boot_marker);
    qm_boot_marker[0] = 0;
}

/* ---- launch_net_run's part ---- */
/* a game is about to start from this menu (or its X menu): the menu goes */
static void qm_leaving(void) {
    if (G.screen != SCR_QMENU) return;
    qm_free();
    G.screen = qm.ret;
}
/* a command for RetroArch while it runs (ember-run makes the pipe); 0 when sent */
static int qm_ra_send(const char *cmd) {
#ifndef _WIN32
    int fd = open(env_or("EMBER_RA_CMD", RP("/run/ember-ra.cmd")), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return -1;
    char m[256];
    int k = snprintf(m, sizeof m, "%s\n", cmd);
    int ok = write(fd, m, k) == k;
    close(fd);
    return ok ? 0 : -1;
#else
    (void)cmd;
    return -1;
#endif
}

/* qm_watch: a new save while the game runs (SELECT + R1, or RetroArch's Quick
   Menu) is told on the screen, "Saved: Save 15 at 3:42 PM", in place of
   RetroArch's own message (turned off in write_msg_cfg). Once a second the
   game's saves are looked at for one newer than any seen so far. */
static struct { int on; char rom[PATH_LEN]; time_t t0, seen; int seen_slot; Uint32 next; } qw;
typedef struct { int slot; time_t mtime; } QwNew;
static int qw_newest(int slot, time_t mtime, void *u) {
    QwNew *b = u;
    if (mtime > b->mtime || (mtime == b->mtime && slot > b->slot)) { b->slot = slot; b->mtime = mtime; }
    return 0;
}
static void qm_watch_start(const System *s, const char *rom) {
    qw.on = !DESKTOP && rom && strcmp(s->core, "port") && strncmp(s->core, "app:", 4);
    if (!qw.on) return;
    snprintf(qw.rom, sizeof qw.rom, "%s", rom);
    QwNew b = {-1, 0};
    qm_each_state(rom, qw_newest, &b);
    qw.t0 = time(NULL);
    if (strcmp(qm_sess_rom, rom)) {     /* a new session (Resume from the menu carries on the old one) */
        qm_keep_session();              /* one left from the menu without Quit game */
        snprintf(qm_sess_rom, sizeof qm_sess_rom, "%s", rom);
        qm_sess_t0 = qw.t0;
    }
    qw.seen = b.mtime;                  /* saves already there say nothing */
    qw.seen_slot = b.slot;
    qw.next = 0;
}
static void qm_watch_tick(void) {
    if (!qw.on || !SDL_TICKS_PASSED(SDL_GetTicks(), qw.next)) return;
    qw.next = SDL_GetTicks() + 1000;
    QwNew b = {-1, 0};
    qm_each_state(qw.rom, qw_newest, &b);
    if (b.slot < 0 || b.mtime < qw.t0) return;
    if (b.mtime < qw.seen || (b.mtime == qw.seen && b.slot == qw.seen_slot)) return;
    qw.seen = b.mtime;
    qw.seen_slot = b.slot;
    struct tm tm;
    char hm[24], m[160];
    localtime_r(&b.mtime, &tm);
    qm_clock(&tm, hm, sizeof hm);
    snprintf(m, sizeof m, "SHOW_MSG %s %d %s %s", tr("Saved: Save"), b.slot, tr("at"), hm);
    qm_ra_send(m);
}

/* before the game: whether M opens this menu in it (ember-padd) */
static void qm_game_start(const System *s, const Net *net, const char *rom) {
    qm_watch_start(s, rom);
    remove(qm_open_run());
    int m = qm_ra_menu_once ? 0 : qm_allowed(s, net);
    if (m) write_int_file(qm_flag_run(), m);
    else remove(qm_flag_run());
}
/* while it runs (every 250 ms) */
static void qm_game_tick(Uint32 ms) {
    if (qm_ra_menu_once && ms >= 700) {
        if (qm_ra_send("MENU_TOGGLE") == 0 || ms > 8000) qm_ra_menu_once = 0;
    }
    qm_watch_tick();
    if (qm_boot_marker[0] && ms >= 20000) qm_boot_ok();
}
/* after it: 1 when it closed because M was tapped (this menu opens) */
static int qm_game_end(void) {
    qw.on = 0;
    remove(qm_flag_run());
    qm_ra_menu_once = 0;
    qm_boot_ok();
    if (!file_exists(qm_open_run())) { qm_keep_session(); return 0; }
    /* "manual": M was held (ember-padd), the manual opens over the menu */
    char w[16] = "";
    FILE *f = fopen(qm_open_run(), "r");
    if (f) { if (!fgets(w, sizeof w, f)) w[0] = 0; fclose(f); }
    qm_want_manual = !strncmp(w, "manual", 6);
    remove(qm_open_run());
    return 1;
}
