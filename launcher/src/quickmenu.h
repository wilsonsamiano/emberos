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
 *   Save state        to slot 1-6: the resume point and its picture copied
 *   Load state        any of the game's states (slots, SELECT + R1 saves),
 *                     newest first, with their pictures; becomes the resume point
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
 * Also here: a game's saved states from its X menu (Save states), and
 * Settings > System > On start-up: Resume last game.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#define QM_SLOTS 6              /* slots shown when saving */
#define QM_MAXSTATES 12         /* states shown when loading (newest first) */
enum { QM_RESUME, QM_SAVE, QM_LOAD, QM_RESTART, QM_OPTIONS, QM_RAMENU, QM_QUIT, QM_MANUAL };
enum { QMV_MENU, QMV_SAVE, QMV_LOAD, QMV_MANUAL };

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
    QmState st[QM_MAXSTATES > QM_SLOTS ? QM_MAXSTATES : QM_SLOTS];
    int nst, top;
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

/* QMV_SAVE: slots 1..QM_SLOTS, empty or not. QMV_LOAD: the states there are,
   newest first. Pictures are loaded as they are drawn (qm_thumb). */
static int qm_scan_into(const char *rom, int view, QmState *out) {
    if (view == QMV_SAVE) {
        for (int i = 0; i < QM_SLOTS; i++) {
            char p[PATH_LEN + 640];
            struct stat sb;
            qm_slot_path(rom, i + 1, p, sizeof p);
            memset(&out[i], 0, sizeof out[i]);
            out[i].slot = i + 1;
            out[i].mtime = stat(p, &sb) == 0 ? sb.st_mtime : 0;
        }
        return QM_SLOTS;
    }
    char dir[PATH_LEN + 600];
    qm_state_base(rom, dir, sizeof dir);
    char *sl = strrchr(dir, '/');
    if (!sl) return 0;
    *sl = 0;
    const char *stem = sl + 1;
    size_t sn = strlen(stem);
    DIR *d = opendir(dir);
    if (!d) return 0;
    QmState all[64];
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)) && n < 64) {
        /* <stem> (slot 0) or <stem><digits> (slot N); not .auto, .png or others */
        if (strncmp(e->d_name, stem, sn)) continue;
        const char *rest = e->d_name + sn;
        int ok = strlen(rest) <= 3;
        for (const char *c = rest; *c; c++) if (*c < '0' || *c > '9') ok = 0;
        if (!ok) continue;
        char p[PATH_LEN * 2];
        struct stat sb;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (stat(p, &sb) != 0 || !S_ISREG(sb.st_mode)) continue;
        memset(&all[n], 0, sizeof all[n]);
        all[n].slot = *rest ? atoi(rest) : 0;
        all[n].mtime = sb.st_mtime;
        n++;
    }
    closedir(d);
    qsort(all, n, sizeof *all, qm_cmp_new);
    if (n > QM_MAXSTATES) n = QM_MAXSTATES;
    memcpy(out, all, n * sizeof *all);
    return n;
}
static void qm_scan(int view) {
    qm_free_states();
    qm.nst = qm_scan_into(qm.path, view, qm.st);
}
static int qm_has_states(const char *rom) {
    QmState tmp[QM_MAXSTATES > QM_SLOTS ? QM_MAXSTATES : QM_SLOTS];
    return qm_scan_into(rom, QMV_LOAD, tmp) > 0;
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

static void qm_build_items(void) {
    qm.n = 0;
    qm.items[qm.n++] = QM_RESUME;
    /* rows can be hidden in Settings > Controls > In-game menu rows (qmrows.h) */
    if (!qr_hidden(QR_STATES)) qm.items[qm.n++] = QM_SAVE;
    if (!qr_hidden(QR_STATES) && qm_has_states(qm.path)) qm.items[qm.n++] = QM_LOAD;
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
    qm_scan(QMV_LOAD);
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

static void qm_save(int slot) {
    char rp[PATH_LEN + 600], dst[PATH_LEN + 640], a[PATH_LEN + 700], b[PATH_LEN + 700];
    resume_path(qm.path, rp, sizeof rp);
    if (!file_exists(rp)) { toast("Nothing to save yet: play the game first"); return; }
    qm_slot_path(qm.path, slot, dst, sizeof dst);
    if (qm_copy(rp, dst) != 0) { toast("Could not save: is the card full or read-only?"); return; }
    snprintf(a, sizeof a, "%s.png", rp);
    snprintf(b, sizeof b, "%s.png", dst);
    if (file_exists(a)) qm_copy(a, b); else remove(b);
    char m[64];
    snprintf(m, sizeof m, "%s %d", tr("Saved to slot"), slot);
    toast(m);
    qm_build_items();
}

/* the state becomes the resume point, and the game goes on from there. The
   resume point it replaces is kept as .state.auto.undo (one step back) */
static void qm_load(int slot) {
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

static void qm_ago(time_t t, char *out, size_t n) {
    long s = (long)(time(NULL) - t);
    if (s < 60) snprintf(out, n, "%s", tr("just now"));
    else if (s < 3600) snprintf(out, n, "%ld %s", s / 60, tr("min ago"));
    else if (s < 86400) snprintf(out, n, "%ld %s", s / 3600, tr("h ago"));
    else if (s < 86400 * 14) snprintf(out, n, "%ld %s", s / 86400, tr(s < 86400 * 2 ? "day ago" : "days ago"));
    else {
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(out, n, "%d %b %Y", &tm);
    }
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
static void qm_draw_top(const char *what) {
    char sub[160];
    int si = qm.sys >= 0 && qm.sys < G.nsys ? qm.sys : -1;
    snprintf(sub, sizeof sub, "%s%s%s", si >= 0 ? G.systems[si].name : "", what ? "  \xC2\xB7  " : "", what ? tr(what) : "");
    draw_text(G.f_med, qm.label, 24, 16, C_TEXT, 0, SCREEN_W - 200);
    draw_text(G.f_small, sub, 24, 46, C_ACCENT2, 0, SCREEN_W - 200);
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
    qm_draw_top(NULL);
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

/* a grid of states: 3 across, 2 rows on the screen (it scrolls) */
static void qm_draw_grid(void) {
    int save = qm.view == QMV_SAVE;
    qm_draw_bg(200);
    qm_draw_top(save ? "Save state" : "Load state");
    if (!qm.nst) {
        draw_text(G.f_med, "No saved states yet", SCREEN_W / 2, 200, C_TEXT, 1, SCREEN_W - 60);
        draw_text(G.f_small, "In a game: M > Save state, or SELECT + R1", SCREEN_W / 2, 240, C_DIM, 1, SCREEN_W - 60);
        draw_footer("B  back");
        return;
    }
    const int cols = 3, gap = 14, y0 = 82;
    int tw = (SCREEN_W - 48 - gap * (cols - 1)) / cols, th = tw * 3 / 5, cell = th + 44;
    int rows = (SCREEN_H - 34 - y0) / cell;
    if (rows < 1) rows = 1;
    int r = qm.sel / cols;
    if (r < qm.top) qm.top = r;
    if (r >= qm.top + rows) qm.top = r - rows + 1;
    for (int i = qm.top * cols; i < qm.nst && i < (qm.top + rows) * cols; i++) {
        int c = i % cols, rr = i / cols - qm.top;
        int x = 24 + c * (tw + gap), y = y0 + rr * cell, sel = i == qm.sel;
        QmState *s = &qm.st[i];
        fill_round(x - 5, y - 5, tw + 10, th + 38, 12, sel ? C_ACCENT : C_PANEL);
        fill(x, y, tw, th, C_BG);
        SDL_Texture *t = qm_thumb(s);
        if (t) draw_art(t, x, y, tw, th);
        else draw_text(G.f_small, s->mtime ? "No picture" : "Empty", x + tw / 2, y + th / 2 - 10, C_DIM, 1, tw - 10);
        char l[96], ago[48] = "";
        if (s->mtime) qm_ago(s->mtime, ago, sizeof ago);
        if (s->slot > 0) snprintf(l, sizeof l, "%s %d%s%s", tr("Slot"), s->slot, ago[0] ? "  \xC2\xB7  " : "", ago);
        else snprintf(l, sizeof l, "%s%s%s", tr("Slot 0"), ago[0] ? "  \xC2\xB7  " : "", ago);
        draw_text(G.f_small, l, x + tw / 2, y + th + 7, sel ? C_DARK : C_TEXT, 1, tw - 6);
    }
    QmState *s = &qm.st[qm.sel];
    if (save) draw_footer(qm.armed ? "Slot in use: A again to replace it     B  back"
                                   : s->mtime ? "A  save here (replaces it)     B  back" : "A  save here     B  back");
    else draw_footer(qm.from_gm ? "A  play from here     B  back" : "A  load and play from here     B  back");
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
            qm.armed = 0;
            if (qm.from_gm) { qm_close(); return; }
            qm.view = QMV_MENU;
            qm.sel = qm.msel;
            qm_free_states();
            return;
        }
        if (!n) return;
        int old = qm.sel;
        if (a == A_LEFT && qm.sel > 0) qm.sel--;
        if (a == A_RIGHT && qm.sel < n - 1) qm.sel++;
        if (a == A_UP && qm.sel >= cols) qm.sel -= cols;
        if (a == A_DOWN) qm.sel = qm.sel + cols < n ? qm.sel + cols : n - 1;
        if (qm.sel != old) qm.armed = 0;
        if (a == A_OK) {
            QmState *s = &qm.st[qm.sel];
            if (qm.view == QMV_SAVE) {
                if (s->mtime && !qm.armed) { qm.armed = 1; return; }
                qm.armed = 0;
                qm_save(s->slot);
                qm.view = QMV_MENU;
                qm.sel = 0;                 /* on Resume: saved, back to the game */
                qm_free_states();
            } else qm_load(s->slot);
        }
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
    case QM_SAVE: qm.view = QMV_SAVE; qm_scan(QMV_SAVE); qm.sel = qm.top = 0; qm.armed = 0;
        /* the first empty slot, else the oldest one */
        for (int i = 0; i < qm.nst; i++) if (!qm.st[i].mtime) { qm.sel = i; break; }
        if (qm.st[qm.sel].mtime) for (int i = 0; i < qm.nst; i++) if (qm.st[i].mtime < qm.st[qm.sel].mtime) qm.sel = i;
        break;
    case QM_LOAD: qm.view = QMV_LOAD; qm_scan(QMV_LOAD); qm.sel = qm.top = 0; break;
    case QM_RESTART: qm_play(1, 0); break;
    case QM_OPTIONS: gmenu_open(qm.sys, qm.path); break;     /* B there comes back here */
    case QM_RAMENU: qm_play(0, 1); break;
    case QM_QUIT: qm_close(); cloud_auto(); break;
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
/* before the game: whether M opens this menu in it (ember-padd) */
static void qm_game_start(const System *s, const Net *net) {
    remove(qm_open_run());
    int m = qm_ra_menu_once ? 0 : qm_allowed(s, net);
    if (m) write_int_file(qm_flag_run(), m);
    else remove(qm_flag_run());
}
/* while it runs (every 250 ms) */
static void qm_game_tick(Uint32 ms) {
#ifndef _WIN32
    if (qm_ra_menu_once && ms >= 700) {
        /* RetroArch reads its commands from this pipe (ember-run makes it) */
        int fd = open(env_or("EMBER_RA_CMD", RP("/run/ember-ra.cmd")), O_WRONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd >= 0) {
            const char m[] = "MENU_TOGGLE\n";
            if (write(fd, m, sizeof m - 1) < 0) { /* nothing more to do */ }
            close(fd);
            qm_ra_menu_once = 0;
        } else if (ms > 8000) qm_ra_menu_once = 0;
    }
#endif
    if (qm_boot_marker[0] && ms >= 20000) qm_boot_ok();
}
/* after it: 1 when it closed because M was tapped (this menu opens) */
static int qm_game_end(void) {
    remove(qm_flag_run());
    qm_ra_menu_once = 0;
    qm_boot_ok();
    if (!file_exists(qm_open_run())) return 0;
    /* "manual": M was held (ember-padd), the manual opens over the menu */
    char w[16] = "";
    FILE *f = fopen(qm_open_run(), "r");
    if (f) { if (!fgets(w, sizeof w, f)) w[0] = 0; fclose(f); }
    qm_want_manual = !strncmp(w, "manual", 6);
    remove(qm_open_run());
    return 1;
}
