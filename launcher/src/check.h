/*
 * Settings > Library > BIOS & game check (SCR_CHECK), the lines on a game's
 * "About this game" page, and the warning when a game's BIOS is missing.
 *
 * BIOS: bios.h, checked here (a few small files; MD5s are cached).
 * Games: ember-romcheck (romcheck.c) in the background. Ember writes the games
 * it lists to DATA/ember/romcheck/list.tsv; the answers come back in
 * DATA/ember/romcheck/results.tsv, the No-Intro lists stay in
 * DATA/ember/romcheck/dats (downloaded once, needs Wi-Fi), progress in
 * /tmp/ember-romcheck.status. Ember never downloads BIOS files or games.
 *
 * Part of main.c (included before the Settings screens).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include "bios.h"

enum ChkState { CK_GOOD, CK_UNKNOWN, CK_BAD, CK_INTACT, CK_UNCHECKED, CK_NODAT, CK_UNSUP, CK_NSTATES };
static const char *CK_KEYS[CK_NSTATES] = {"good", "unknown", "bad", "intact", "unchecked", "nodat", "unsupported"};

typedef struct { char *path, *detail; short sys; signed char state; } ChkRes;
static ChkRes *chk_res;
static int chk_nres, chk_loaded;
static pf_pid chk_pid;
static int chk_sel, chk_top, chk_sys = -1, chk_dsel, chk_dtop;   /* the list; one console's page */
static int chk_rows[MAX_SYSTEMS], chk_nrows;

static const char *chk_status_file(void) { return RP("/tmp/ember-romcheck.status"); }
static void chk_file(const char *name, char *out, size_t n) { snprintf(out, n, "%s/ember/romcheck/%s", G.data_dir, name); }

static const char *chk_bios_dir(void) {
#ifdef EMBER_DESKTOP
    return dk_bios_dir();
#else
    static char b[PATH_LEN];
    snprintf(b, sizeof b, "%s/bios", G.roms_dir);
    return b;
#endif
}

/* systems Ember doesn't check: stores and ports */
static int chk_skip_sys(const System *s) {
    return !strcmp(s->core, "port") || !strncmp(s->core, "app:steam", 9) || !strncmp(s->core, "app:heroic", 10) ||
           !strncmp(s->core, "app:gog", 7) || !strncmp(s->core, "app:ports", 9);
}

static int chk_cmp(const void *a, const void *b) { return strcmp(((const ChkRes *)a)->path, ((const ChkRes *)b)->path); }

static void chk_free(void) {
    for (int i = 0; i < chk_nres; i++) { free(chk_res[i].path); free(chk_res[i].detail); }
    free(chk_res);
    chk_res = NULL;
    chk_nres = 0;
}

/* the last check's answers */
static void chk_load(void) {
    chk_free();
    chk_loaded = 1;
    char p[PATH_LEN];
    chk_file("results.tsv", p, sizeof p);
    FILE *f = fopen(p, "r");
    if (!f) return;
    char line[PATH_LEN * 2];
    int cap = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *t[6] = {0};
        int n = 0;
        for (char *q = line; q && n < 6; n++) { t[n] = q; q = strchr(q, '\t'); if (q) *q++ = 0; }
        if (n < 4) continue;
        int st = -1, sy = find_system(t[0]);
        for (int k = 0; k < CK_NSTATES; k++) if (!strcmp(t[2], CK_KEYS[k])) st = k;
        if (st < 0 || sy < 0) continue;
        if (chk_nres == cap) { cap = cap ? cap * 2 : 512; chk_res = realloc(chk_res, (size_t)cap * sizeof *chk_res); }
        chk_res[chk_nres++] = (ChkRes){strdup(t[1]), strdup(t[3]), (short)sy, (signed char)st};
    }
    fclose(f);
    if (chk_nres) qsort(chk_res, (size_t)chk_nres, sizeof *chk_res, chk_cmp);
}

static const ChkRes *chk_for(const char *path) {
    if (!chk_loaded) chk_load();
    if (!chk_nres) return NULL;
    ChkRes k = {(char *)path, NULL, 0, 0};
    return bsearch(&k, chk_res, (size_t)chk_nres, sizeof *chk_res, chk_cmp);
}

/* how many of a console's games (sys -1: all) are in each state */
static void chk_counts(int sys, int c[CK_NSTATES]) {
    if (!chk_loaded) chk_load();
    memset(c, 0, sizeof(int) * CK_NSTATES);
    for (int i = 0; i < chk_nres; i++) if (sys < 0 || chk_res[i].sys == sys) c[chk_res[i].state]++;
}

/* a console's games folders, on every card (for BIOS sets kept beside the games) */
static int chk_game_dirs(int sys, char dirs[][1024], int max) {
    int n = 0;
    for (int r = -1; r < G.nroots && n < max; r++) {
        const char *root = r < 0 ? G.roms_dir : G.roots[r];
        char d[PATH_LEN];
        for (int w = 0; n < max && system_dir_n(root, &G.systems[sys], w, d, sizeof d); w++) snprintf(dirs[n++], 1024, "%s", d);
    }
    return n;
}

static int chk_bios_rows(int sys, const char *core, BiosRow *rows, int max) {
    char dirs[8][1024];
    int nd = chk_game_dirs(sys, dirs, 8);
    return bios_check_system(G.systems[sys].id, core ? core : G.systems[sys].core, chk_bios_dir(), dirs, nd, rows, max);
}

/* the box art set (systems.cfg's 5th column) is also the No-Intro list's name */
static void chk_dat_name(const char *id, char *out, size_t n) {
    out[0] = 0;
    FILE *f = fopen(G.systems_cfg, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        char *parts[5] = {0};
        int np = 0;
        char *save = NULL;
        for (char *t = strtok_r(line, "|", &save); t && np < 5; t = strtok_r(NULL, "|", &save)) parts[np++] = t;
        if (np < 5) continue;
        trim(parts[0]);
        trim(parts[4]);
        if ((int)strcspn(parts[0], " \t") == (int)strlen(id) && !strncmp(parts[0], id, strlen(id))) { snprintf(out, n, "%s", parts[4]); break; }
    }
    fclose(f);
}

static void chk_start(void) {
#ifdef __ANDROID__
    toast("Checking games isn't on Android yet");
#else
    if (chk_pid > 0) { toast("Already checking your games"); return; }
    char dir[PATH_LEN], list[PATH_LEN], res[PATH_LEN], dats[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember/romcheck", G.data_dir);
    pf_mkdirs(dir);
    chk_file("list.tsv", list, sizeof list);
    chk_file("results.tsv", res, sizeof res);
    chk_file("dats", dats, sizeof dats);
    FILE *f = fopen(list, "w");
    if (!f) { toast("Can't write to the card"); return; }
    Rom *buf = calloc(MAX_ROMS, sizeof *buf);
    int total = 0;
    for (int i = 0; buf && i < G.nsys; i++) {
        System *s = &G.systems[i];
        if (chk_skip_sys(s)) continue;
        char dat[160], exts[160];
        chk_dat_name(s->id, dat, sizeof dat);
        snprintf(exts, sizeof exts, "%s", s->exts);
        trim(exts);
        fprintf(f, "S\t%s\t%s\t%s\t%s\n", s->id, dat[0] ? dat : "-", exts, s->name);
        char dirs[8][1024];
        int nd = chk_game_dirs(i, dirs, 8);
        for (int k = 0; k < nd; k++) fprintf(f, "D\t%s\t%s\n", s->id, dirs[k]);
        int n = scan_system(s, buf, MAX_ROMS);
        for (int k = 0; k < n; k++) fprintf(f, "G\t%s\t%s\n", s->id, buf[k].path);
        total += n;
    }
    free(buf);
    fclose(f);
    char *argv[] = {"ember-romcheck", list, (char *)chk_status_file(), res, dats, NULL};
    unlink(chk_status_file());
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid > 0) {
        chk_pid = pid;
        char m[160];
        snprintf(m, sizeof m, "%s (%d). %s", tr("Checking your games"), total, tr("You can keep using Ember meanwhile"));
        toast(m);
    } else toast("Couldn't start the game check");
#endif
}

/* "dats a/b", "running a/b name", "done ..." */
static void chk_status(char *out, size_t n, int *running_name) {
    char line[600] = "";
    FILE *f = fopen(chk_status_file(), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    int a = 0, b = 0;
    if (running_name) *running_name = 0;
    if (chk_pid > 0) {
        if (sscanf(line, "running %d/%d", &a, &b) == 2 && b > 0) {
            snprintf(out, n, "%d%%  \xC2\xB7  %d / %d", a * 100 / b, a, b);
            if (running_name) *running_name = 1;
        } else if (sscanf(line, "dats %d/%d", &a, &b) == 2) snprintf(out, n, "%s %d/%d", tr("Getting game lists"), a, b);
        else snprintf(out, n, "%s", tr("Starting..."));
        return;
    }
    int c[CK_NSTATES];
    chk_counts(-1, c);
    int all = 0;
    for (int k = 0; k < CK_NSTATES; k++) all += c[k];
    if (!all) { snprintf(out, n, "%s", tr("Not checked yet")); return; }
    snprintf(out, n, "%d %s  \xC2\xB7  %d %s  \xC2\xB7  %d %s", c[CK_GOOD], tr("verified"), c[CK_BAD] + c[CK_UNSUP], tr(c[CK_BAD] + c[CK_UNSUP] == 1 ? "problem" : "problems"),
             c[CK_UNKNOWN], tr("unknown"));
}

static void chk_reap(void) {
    if (chk_pid <= 0 || !pf_done(chk_pid, NULL)) return;
    chk_pid = 0;
    chk_load();
    char line[200] = "";
    FILE *f = fopen(chk_status_file(), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    int total = 0, good = 0, unk = 0, bad = 0, uns = 0, nodat = 0;
    char m[240];
    if (sscanf(line, "done %d %d %d %d %d %d", &total, &good, &unk, &bad, &uns, &nodat) >= 5) {
        snprintf(m, sizeof m, "%s: %d %s, %d %s, %d %s", tr("Game check"), good, tr("verified"), bad + uns, tr(bad + uns == 1 ? "problem" : "problems"), unk, tr("unknown"));
        if (nodat) snprintf(m + strlen(m), sizeof m - strlen(m), ". %s", tr("Some lists need Wi-Fi to download"));
    } else snprintf(m, sizeof m, "%s", tr("The game check stopped"));
    toast(m);
}

/* ---------- the screen ---------- */
static const char *BSYS_TEXT[] = {"BIOS missing", "Wrong BIOS file", "Some games need a BIOS", "Ready (optional files missing)", "Ready", "No BIOS needed"};

static void chk_build_rows(void) {
    chk_nrows = 0;
    /* consoles with games first, then the ones still to fill (for a new card) */
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < G.nsys; i++) {
            const System *s = &G.systems[i];
            if (chk_skip_sys(s) || (pass == 0) != (s->rom_count > 0)) continue;
            int needs = 0;
            for (int k = 0; k < NBIOS_NEEDS && !needs; k++) needs = bios_applies(&BIOS_NEEDS[k], s->id, s->core);
            if (pass == 1 && !needs) continue;
            chk_rows[chk_nrows++] = i;
        }
}

static void chk_open(void) {
    chk_load();
    chk_build_rows();
    chk_sel = chk_top = 0;
    chk_sys = -1;
    G.screen = SCR_CHECK;
}

static Col chk_col(int bsys) { return bsys <= BSYS_BAD ? C_ACCENT : bsys == BSYS_SOME ? C_ACCENT2 : C_DIM; }

/* the list: "Check games" first, then every console */
static void chk_draw_list(void) {
    draw_header("BIOS & game check");
    int row_h = 54, y0 = 56, rows = (SCREEN_H - 34 - 30 - y0) / row_h, n = chk_nrows + 1;
    if (chk_sel < chk_top) chk_top = chk_sel;
    if (chk_sel >= chk_top + rows) chk_top = chk_sel - rows + 1;
    BiosRow br[16];
    for (int r = 0; r < rows && chk_top + r < n; r++) {
        int i = chk_top + r, y = y0 + r * row_h, sel = i == chk_sel;
        fill_round(12, y, SCREEN_W - 28, row_h - 6, 12, sel ? C_ACCENT : C_PANEL);
        hot_add(12, y, SCREEN_W - 28, row_h - 6, i, chk_sel, A_DOWN, A_UP, 1);
        Col tc = sel ? C_DARK : C_TEXT, dc = sel ? C_DARK : C_DIM;
        char val[200];
        if (i == 0) {
            draw_text(G.f_med, "Check games", 30, y + 9, tc, 0, 0);
            chk_status(val, sizeof val, NULL);
            draw_text_fit(val, SCREEN_W - 34, y + 9, dc, 2, SCREEN_W - 300);
            continue;
        }
        int sy = chk_rows[i - 1];
        const System *s = &G.systems[sy];
        int nb = chk_bios_rows(sy, NULL, br, 16), bs = bios_summary(br, nb);
        draw_text(G.f_small, s->name, 30, y + 4, tc, 0, SCREEN_W / 2 - 40);
        int c[CK_NSTATES];
        chk_counts(sy, c);
        char games[120] = "";
        const char *gw = tr(s->rom_count == 1 ? "game" : "games");
        if (s->rom_count <= 0) snprintf(games, sizeof games, "%s", tr("No games yet"));
        else if (c[CK_BAD] + c[CK_UNSUP]) snprintf(games, sizeof games, "%d %s  \xC2\xB7  %d %s", s->rom_count, gw, c[CK_BAD] + c[CK_UNSUP], tr(c[CK_BAD] + c[CK_UNSUP] == 1 ? "problem" : "problems"));
        else if (c[CK_GOOD] + c[CK_UNKNOWN] + c[CK_INTACT]) snprintf(games, sizeof games, "%d %s  \xC2\xB7  %s", s->rom_count, gw, tr("no problems"));
        else snprintf(games, sizeof games, "%d %s", s->rom_count, gw);
        draw_text(G.f_small, games, 30, y + 25, dc, 0, SCREEN_W / 2 - 40);
        Col bc = sel ? C_DARK : chk_col(bs);
        snprintf(val, sizeof val, "%s", tr(BSYS_TEXT[bs]));
        if (bs == BSYS_MISSING || bs == BSYS_BAD)
            for (int k = 0; k < nb; k++)
                if (bs == BSYS_BAD ? br[k].state == BS_BAD : br[k].state != BS_OK && br[k].state != BS_OTHER && br[k].need->need != BN_OPT) {
                    snprintf(val + strlen(val), sizeof val - strlen(val), ": %s", br[k].want);
                    break;
                }
        draw_text(G.f_small, val, SCREEN_W - 34, y + 14, bc, 2, SCREEN_W / 2 - 20);
    }
    if (n > rows) {                       /* scrollbar */
        int track = rows * row_h - 6, bar = track * rows / n, by = y0 + (track - bar) * chk_top / (n - rows);
        fill_round(SCREEN_W - 10, y0, 4, track, 2, C_PANEL);
        fill_round(SCREEN_W - 10, by, 4, bar, 2, C_ACCENT2);
    }
    char where[PATH_LEN + 80];
    snprintf(where, sizeof where, "%s %s", tr("BIOS folder:"), chk_bios_dir());
    draw_text(G.f_small, where, 20, SCREEN_H - 34 - 26, C_DIM, 0, SCREEN_W - 40);
    if (chk_sel == 0 && chk_pid > 0) {
        char line[600] = "", hint[400];
        FILE *f = fopen(chk_status_file(), "r");
        if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
        line[strcspn(line, "\n")] = 0;
        char *nm = !strncmp(line, "running ", 8) ? strchr(line + 8, ' ') : NULL;
        snprintf(hint, sizeof hint, "%s %s", tr("Checking:"), nm ? nm + 1 : "...");
        draw_footer(hint);
    } else draw_footer(chk_sel == 0 ? "A  check (needs Wi-Fi the first time)     B  back" : "A  details     B  back");
}

/* one console: each BIOS file, then the games with problems */
typedef struct { const char *title; char line[700]; Col c; } ChkLine;
static int chk_detail_lines(ChkLine *L, int max) {
    int n = 0, sy = chk_sys;
    BiosRow br[16];
    int nb = chk_bios_rows(sy, NULL, br, 16);
    static char titles[16][200];
    static const char *NEEDS[] = {"Needed", "One of these is needed", "Needed by some games", "Optional"};
    static const char *STATES[] = {"OK", "Found (another version, usually fine)", "Wrong file: not a known good copy", "Wrong letter case", "Missing"};
    for (int k = 0; k < nb && n < max; k++) {
        snprintf(titles[k], sizeof titles[k], "%s  \xC2\xB7  %s", br[k].want, tr(br[k].need->what));
        L[n].title = titles[k];
        int st = br[k].state;
        snprintf(L[n].line, sizeof L[n].line, "%s. %s", tr(NEEDS[br[k].need->need]), tr(STATES[st]));
        if (st == BS_CASE) {
            const char *b = strrchr(br[k].found, '/');
            snprintf(L[n].line + strlen(L[n].line), sizeof L[n].line - strlen(L[n].line), ": %s %s", b ? b + 1 : br[k].found, tr("needs renaming"));
        } else if (st == BS_OK || st == BS_OTHER || st == BS_BAD) {
            const char *b = br[k].found + (strncmp(br[k].found, chk_bios_dir(), strlen(chk_bios_dir())) ? 0 : strlen(chk_bios_dir()) + 1);
            snprintf(L[n].line + strlen(L[n].line), sizeof L[n].line - strlen(L[n].line), " (%s)", b);
        }
        L[n].c = st == BS_OK || st == BS_OTHER ? C_ACCENT2 : br[k].need->need == BN_OPT ? C_DIM : C_ACCENT;
        n++;
    }
    if (!nb && n < max) { L[n].title = tr("No BIOS needed"); snprintf(L[n].line, sizeof L[n].line, "%s", tr("This console's emulator has everything built in")); L[n].c = C_DIM; n++; }
    /* the games: problems first, then the unknown ones */
    static const int order[] = {CK_BAD, CK_UNSUP, CK_UNKNOWN, CK_NODAT};
    for (int o = 0; o < 4; o++)
        for (int i = 0; i < chk_nres && n < max; i++) {
            if (chk_res[i].sys != sy || chk_res[i].state != order[o]) continue;
            const char *b = strrchr(chk_res[i].path, '/');
            L[n].title = b ? b + 1 : chk_res[i].path;
            snprintf(L[n].line, sizeof L[n].line, "%s", chk_res[i].state == CK_NODAT ? tr("Not checked: the game list needs Wi-Fi to download") : tr(chk_res[i].detail));
            L[n].c = order[o] == CK_BAD || order[o] == CK_UNSUP ? C_ACCENT : C_DIM;
            n++;
        }
    int c[CK_NSTATES];
    chk_counts(sy, c);
    if (n < max && c[CK_GOOD] + c[CK_INTACT]) {
        static char t[80];
        snprintf(t, sizeof t, "%d %s", c[CK_GOOD] + c[CK_INTACT], tr("games check out fine"));
        L[n].title = t;
        snprintf(L[n].line, sizeof L[n].line, "%s", c[CK_GOOD] ? tr("Their hashes match the No-Intro list of good dumps") : tr("All their disc files are there"));
        L[n].c = C_ACCENT2;
        n++;
    }
    return n;
}

static int chk_dn;
static void chk_draw_detail(void) {
    draw_header(G.systems[chk_sys].name);
    static ChkLine L[400];
    chk_dn = chk_detail_lines(L, 400);
    int row_h = 52, y0 = 56, rows = (SCREEN_H - 34 - 30 - y0) / row_h;
    if (chk_dsel >= chk_dn) chk_dsel = chk_dn - 1;
    if (chk_dsel < 0) chk_dsel = 0;
    if (chk_dsel < chk_dtop) chk_dtop = chk_dsel;
    if (chk_dsel >= chk_dtop + rows) chk_dtop = chk_dsel - rows + 1;
    for (int r = 0; r < rows && chk_dtop + r < chk_dn; r++) {
        int i = chk_dtop + r, y = y0 + r * row_h, sel = i == chk_dsel;
        fill_round(12, y, SCREEN_W - 28, row_h - 4, 10, sel ? C_ACCENT : C_PANEL);
        hot_add(12, y, SCREEN_W - 28, row_h - 4, i, chk_dsel, A_DOWN, A_UP, 1);
        draw_text(G.f_small, L[i].title, 26, y + 3, sel ? C_DARK : C_TEXT, 0, SCREEN_W - 60);
        draw_text(G.f_small, L[i].line, 26, y + 24, sel ? C_DARK : L[i].c, 0, SCREEN_W - 60);
    }
    char where[PATH_LEN + 120];
    snprintf(where, sizeof where, "%s %s  %s", tr("BIOS folder:"), chk_bios_dir(), tr("(the companion app uploads to it)"));
    draw_text(G.f_small, where, 20, SCREEN_H - 34 - 26, C_DIM, 0, SCREEN_W - 40);
    draw_footer("UP/DOWN  scroll     B  back");
}

static void draw_check(void) {
    if (chk_sys >= 0) chk_draw_detail(); else chk_draw_list();
}

static void check_input(enum Action a) {
    if (chk_sys >= 0) {
        if (a == A_UP && chk_dsel > 0) chk_dsel--;
        if (a == A_DOWN && chk_dsel < chk_dn - 1) chk_dsel++;
        if (a == A_PGUP) chk_dsel = chk_dsel > 6 ? chk_dsel - 6 : 0;
        if (a == A_PGDN) chk_dsel = chk_dsel + 6 < chk_dn ? chk_dsel + 6 : chk_dn - 1;
        if (a == A_BACK) chk_sys = -1;
        return;
    }
    int n = chk_nrows + 1;
    if (a == A_UP) chk_sel = (chk_sel + n - 1) % n;
    if (a == A_DOWN) chk_sel = (chk_sel + 1) % n;
    if (a == A_PGUP) chk_sel = chk_sel > 6 ? chk_sel - 6 : 0;
    if (a == A_PGDN) chk_sel = chk_sel + 6 < n ? chk_sel + 6 : n - 1;
    if (a == A_OK && chk_sel == 0) chk_start();
    if (a == A_OK && chk_sel > 0) { chk_sys = chk_rows[chk_sel - 1]; chk_dsel = chk_dtop = 0; }
    if (a == A_BACK) G.screen = SCR_SETTINGS;
}

/* Settings > Library: the row's value */
static void chk_value(char *out, size_t n) {
    if (chk_pid > 0) { chk_status(out, n, NULL); return; }
    BiosRow br[16];
    int missing = 0;
    for (int i = 0; i < G.nsys; i++) {
        if (G.systems[i].rom_count <= 0 || chk_skip_sys(&G.systems[i])) continue;
        int nb = chk_bios_rows(i, NULL, br, 16);
        missing += bios_summary(br, nb) <= BSYS_BAD;
    }
    int c[CK_NSTATES];
    chk_counts(-1, c);
    if (missing) snprintf(out, n, "%d %s", missing, tr(missing == 1 ? "console needs a BIOS" : "consoles need a BIOS"));
    else if (c[CK_BAD] + c[CK_UNSUP]) snprintf(out, n, "%d %s", c[CK_BAD] + c[CK_UNSUP], tr("game problems"));
    else snprintf(out, n, "%s", tr("BIOS files OK"));
}

/* ---------- a game's "About this game" page ---------- */
static int chk_has_info(int sys, const char *path) {
    if (chk_for(path)) return 1;
    BiosRow br[16];
    int nb = chk_bios_rows(sys, NULL, br, 16);
    return bios_blocking(br, nb, path) != NULL;
}

/* lines under the play time; returns the new y */
static int chk_info_lines(int sys, const char *path, int x, int y, int w) {
    BiosRow br[16];
    int nb = chk_bios_rows(sys, NULL, br, 16);
    const BiosRow *miss = bios_blocking(br, nb, path);
    char t[800];
    if (miss) {
        snprintf(t, sizeof t, "%s %s %s", tr("Needs BIOS:"), miss->want, tr(miss->state == BS_CASE ? "(rename it: wrong letter case)" : "is missing from the BIOS folder"));
        draw_text(G.f_small, t, x, y, C_ACCENT, 0, w);
        y += 26;
    }
    const ChkRes *r = chk_for(path);
    if (!r) return y;
    Col c = C_DIM;
    switch (r->state) {
    case CK_GOOD: snprintf(t, sizeof t, "%s %s", tr("Verified good dump:"), r->detail); c = C_ACCENT2; break;
    case CK_UNKNOWN: snprintf(t, sizeof t, "%s", tr("Not in the No-Intro list: a hack, translation, homebrew or bad dump")); break;
    case CK_BAD: snprintf(t, sizeof t, "%s %s", tr("Problem:"), tr(r->detail)); c = C_ACCENT; break;
    case CK_INTACT: snprintf(t, sizeof t, "%s", tr("Disc files all there")); c = C_ACCENT2; break;
    default: snprintf(t, sizeof t, "%s", tr(r->detail)); break;
    }
    if (t[0]) { draw_text(G.f_small, t, x, y, c, 0, w); y += 26; }
    return y;
}

/* starting a game whose BIOS is missing: say so first. A second try within
   20 s starts it anyway (the file may be somewhere the check doesn't look) */
static int chk_launch_blocked(int sys, const char *path, const char *core) {
    if (core && !strncmp(core, "app:", 4)) return 0;   /* emulator apps keep their own BIOS folders */
    static char last[PATH_LEN];
    static Uint32 at;
    BiosRow br[16];
    int nb = chk_bios_rows(sys, core, br, 16);
    const BiosRow *miss = bios_blocking(br, nb, path);
    if (!miss) return 0;
    if (!strcmp(last, path) && SDL_GetTicks() - at < 20000) { last[0] = 0; return 0; }
    snprintf(last, sizeof last, "%s", path);
    at = SDL_GetTicks();
    char m[400];
    const char *b = strrchr(miss->found, '/');
    if (miss->state == BS_CASE)
        snprintf(m, sizeof m, "%s %s %s (%s %s). %s", G.systems[sys].name, tr("needs"), miss->want, tr("rename"), b ? b + 1 : miss->found, tr("Start again to try anyway"));
    else snprintf(m, sizeof m, "%s %s %s %s. %s", G.systems[sys].name, tr("needs"), miss->want, tr("in the BIOS folder"), tr("See Settings > Library > BIOS & game check. Start again to try anyway"));
    toast(m);
    G.toast_until = SDL_GetTicks() + 7000;
    return 1;
}
