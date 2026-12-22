/*
 * Achievements: one game's RetroAchievements list, from the game menu
 * ("Achievements", also in the in-game menu). Each achievement with its badge,
 * points, how rare it is, and whether this player has it (in hardcore or
 * not); the game's progress at the top.
 *
 * ember-cheevos (cheevos.c) asks RetroAchievements in the background, with
 * the login from Settings > RetroAchievements, and writes
 *   DATA/ember/cheevos/<key>.txt     the list (key: MD5 of the game's path)
 *   DATA/ember/cheevos/badges/       the badges, kept for every game
 * The page shows the last list at once and puts the new one in when it comes.
 *
 * Shown for consoles RetroAchievements has, on Linux handhelds and PCs (the
 * helper isn't in the Windows and Android builds yet). The systems list is
 * already gated by what the device can run, so nothing heavy is offered here.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/* Ember system id -> RetroAchievements console id (rc_consoles.h) */
static const struct { const char *id; int ra; } CH_CONSOLES[] = {
    {"gb", 4}, {"gbc", 6}, {"gba", 5}, {"nes", 7}, {"snes", 3}, {"md", 1}, {"sms", 11}, {"gg", 15},
    {"psx", 12}, {"sg1000", 33}, {"segacd", 9}, {"sega32x", 10}, {"n64", 2}, {"nds", 18},
    {"virtualboy", 28}, {"psp", 41}, {"dreamcast", 40}, {"fbneo", 27}, {"mame", 27}, {"neogeo", 27},
    {"pcengine", 8}, {"pcenginecd", 76}, {"ngp", 14}, {"ngpc", 14}, {"wswan", 53}, {"wswanc", 53},
    {"atari2600", 25}, {"atari7800", 51}, {"lynx", 13}, {"msx", 29},
    {"gc", 16}, {"wii", 19}, {"ps2", 21},
};

static int ch_console(int sys, const char *path) {
#if defined(_WIN32) || defined(__ANDROID__)
    (void)sys; (void)path;
    return 0;
#else
    if (sys < 0 || sys >= G.nsys) return 0;
    const char *ext = strrchr(path, '.');
    for (size_t i = 0; i < sizeof CH_CONSOLES / sizeof *CH_CONSOLES; i++)
        if (!strcmp(G.systems[sys].id, CH_CONSOLES[i].id)) {
            if (CH_CONSOLES[i].ra == 7 && ext && !strcasecmp(ext, ".fds")) return 81;   /* Famicom Disk System */
            return CH_CONSOLES[i].ra;
        }
    return 0;
#endif
}

#define CH_MAX 1024
typedef struct { int id, points, state, type, rarity; char badge[40]; char *title, *desc; SDL_Texture *tex; int tex_tried; } ChAch;
static struct {
    ChAch a[CH_MAX];
    int n, sel, top, filter;            /* filter: 0 all, 1 still to get, 2 unlocked */
    int show[CH_MAX], nshow;            /* the rows the filter keeps */
    char title[160], path[PATH_LEN];
    long long fetched;
    pf_pid pid;
    int sys, tried;                     /* tried: asked RetroAchievements since the page opened */
} CH;

static const char *CH_FILTERS[] = {"All", "Still to get", "Unlocked"};
static int ch_signin;                   /* Settings > RetroAchievements opened from here: B comes back */

static void ch_file(const char *path, char *out, size_t n) {
    EhMd5 m;
    char hex[33];
    eh_md5_init(&m);
    eh_md5_add(&m, (const unsigned char *)path, strlen(path));
    eh_md5_hex(&m, hex);
    snprintf(out, n, "%s/ember/cheevos/%s.txt", G.data_dir, hex);
}
static void ch_badge_dir(char *out, size_t n) { snprintf(out, n, "%s/ember/cheevos/badges", G.data_dir); }
static const char *ch_status_file(void) { return RP("/tmp/ember-cheevos.status"); }

static void ch_free(void) {
    for (int i = 0; i < CH.n; i++) {
        free(CH.a[i].title);
        free(CH.a[i].desc);
        if (CH.a[i].tex) SDL_DestroyTexture(CH.a[i].tex);
    }
    CH.n = CH.nshow = 0;
    CH.title[0] = 0;
    CH.fetched = 0;
}

static void ch_refilter(void) {
    CH.nshow = 0;
    for (int i = 0; i < CH.n; i++)
        if (CH.filter == 0 || (CH.filter == 1 && !CH.a[i].state) || (CH.filter == 2 && CH.a[i].state))
            CH.show[CH.nshow++] = i;
    if (CH.sel >= CH.nshow) CH.sel = CH.nshow ? CH.nshow - 1 : 0;
    if (CH.top > CH.sel) CH.top = CH.sel;
}

static char *ch_field(char **p) {
    char *s = *p;
    if (!s) return "";
    char *t = strchr(s, '\t');
    if (t) { *t = 0; *p = t + 1; } else *p = NULL;
    return s;
}

/* reads the last list for this game (keeps the place in it) */
static void ch_load(void) {
    int keep = CH.n ? CH.a[CH.show[CH.sel < CH.nshow ? CH.sel : 0]].id : -1;
    ch_free();
    char fp[PATH_LEN + 80];
    ch_file(CH.path, fp, sizeof fp);
    FILE *f = fopen(fp, "r");
    if (!f) { ch_refilter(); return; }
    char line[4096];
    if (!fgets(line, sizeof line, f) || strncmp(line, "ember-cheevos 1", 15)) { fclose(f); ch_refilter(); return; }
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *p = line, *kind = ch_field(&p);
        if (!strcmp(kind, "game")) {
            ch_field(&p);
            CH.fetched = atoll(ch_field(&p));
            snprintf(CH.title, sizeof CH.title, "%s", ch_field(&p));
        } else if (!strcmp(kind, "a") && CH.n < CH_MAX) {
            ChAch *a = &CH.a[CH.n];
            memset(a, 0, sizeof *a);
            a->id = atoi(ch_field(&p));
            a->points = atoi(ch_field(&p));
            a->state = atoi(ch_field(&p));
            a->type = atoi(ch_field(&p));
            a->rarity = atoi(ch_field(&p));
            snprintf(a->badge, sizeof a->badge, "%s", ch_field(&p));
            a->title = strdup(ch_field(&p));
            a->desc = strdup(ch_field(&p));
            CH.n++;
        }
    }
    fclose(f);
    ch_refilter();
    if (keep >= 0)
        for (int i = 0; i < CH.nshow; i++) if (CH.a[CH.show[i]].id == keep) { CH.sel = i; break; }
}

static void ch_refresh(void) {
    if (CH.pid > 0) return;
#ifndef EMBER_DESKTOP
    if (strcmp(G.wstate, "COMPLETED")) return;
#endif
    char cfg[PATH_LEN + 32], out[PATH_LEN + 80], bd[PATH_LEN + 40], con[16], dir[PATH_LEN + 20];
    ra_cfg_path(cfg, sizeof cfg);
    ch_file(CH.path, out, sizeof out);
    ch_badge_dir(bd, sizeof bd);
    snprintf(dir, sizeof dir, "%s/ember/cheevos", G.data_dir);
    pf_mkdirs(bd);
    snprintf(con, sizeof con, "%d", ch_console(CH.sys, CH.path));
    cue_fix(CH.path);                     /* the disc is hashed from the files its .cue names */
    unlink(ch_status_file());
    char *argv[] = {"ember-cheevos", cfg, con, CH.path, out, (char *)ch_status_file(), bd, NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET | PF_LOW_PRIORITY);
    if (pid > 0) { CH.pid = pid; CH.tried = 1; }
}

static void ch_open(int sys, const char *path) {
    if (strcmp(CH.path, path)) { CH.sel = CH.top = 0; CH.filter = 0; ch_free(); }
    CH.sys = sys;
    snprintf(CH.path, sizeof CH.path, "%s", path);
    ch_load();
    ra_load();
    CH.tried = 0;
    if (G.ra_user[0]) ch_refresh();
    G.screen = SCR_ACHIEVE;
}

static void ch_status(char *line, size_t n) {
    line[0] = 0;
    FILE *f = fopen(ch_status_file(), "r");
    if (f) { if (!fgets(line, (int)n, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
}

static const char *ch_reason(const char *why) {
    if (!strncmp(why, "nouser", 6)) return "Sign in first: Settings > RetroAchievements";
    if (!strncmp(why, "login", 5)) return "RetroAchievements refused the login. Check it in Settings > RetroAchievements";
    if (!strncmp(why, "network", 7)) return "Can't reach RetroAchievements";
    if (!strncmp(why, "nohash", 6)) return "This file can't be identified here (7z, CHD, RVZ and CSO). Unzipped or ISO games work";
    if (!strncmp(why, "unknown", 7)) return "RetroAchievements doesn't know this version of the game. Its page there lists the versions it supports";
    if (!strncmp(why, "none", 4)) return "This game has no achievements yet";
    return "RetroAchievements didn't answer. Try again later";
}

/* main loop: the helper finished: put the new list in */
static void ch_reap(void) {
    /* Wi-Fi came up after the page opened: ask now */
    if (G.screen == SCR_ACHIEVE && !CH.tried && CH.pid <= 0 && G.ra_user[0]) ch_refresh();
    if (CH.pid <= 0 || !pf_done(CH.pid, NULL)) return;
    CH.pid = 0;
    if (G.screen != SCR_ACHIEVE) return;
    char line[200];
    ch_status(line, sizeof line);
    if (!strncmp(line, "done", 4)) ch_load();
}

static SDL_Texture *ch_badge(ChAch *a) {
    if (a->tex || a->tex_tried || !a->badge[0]) return a->tex;
    a->tex_tried = 1;
    char p[PATH_LEN + 120], bd[PATH_LEN + 40];
    ch_badge_dir(bd, sizeof bd);
    snprintf(p, sizeof p, "%s/%s%s.png", bd, a->badge, a->state ? "" : "_lock");
    SDL_Surface *sf = file_exists(p) ? IMG_Load(p) : NULL;
    if (!sf && a->state == 0) {               /* the locked one isn't here: grey out the coloured one */
        snprintf(p, sizeof p, "%s/%s.png", bd, a->badge);
        sf = file_exists(p) ? IMG_Load(p) : NULL;
        if (sf) { a->tex = SDL_CreateTextureFromSurface(G.ren, sf); SDL_FreeSurface(sf); if (a->tex) SDL_SetTextureColorMod(a->tex, 90, 90, 90); return a->tex; }
    }
    if (sf) { a->tex = SDL_CreateTextureFromSurface(G.ren, sf); SDL_FreeSurface(sf); }
    return a->tex;
}

/* only the badges near the screen stay loaded (a game can have hundreds) */
static void ch_trim_badges(int first, int last) {
    for (int i = 0; i < CH.nshow; i++) {
        if (i >= first - 8 && i <= last + 8) continue;
        ChAch *a = &CH.a[CH.show[i]];
        if (a->tex) { SDL_DestroyTexture(a->tex); a->tex = NULL; }
        a->tex_tried = 0;
    }
}

#define CH_BADGE 48
/* a row's height: 64, or more for the chosen one when its description is long */
static int ch_row_h(ChAch *a, int chosen, int desc_w) {
    if (!chosen) return 64;
    int w = 0;
    text_size(G.f_small, a->desc, &w);
    return w <= desc_w ? 64 : w <= desc_w * 2 - 40 ? 84 : 104;
}
static void draw_achieve(void) {
    MEnt *m = media_get(CH.sys, CH.path);
    draw_header(CH.title[0] ? CH.title : m && m->f[MF_NAME] ? m->f[MF_NAME] : G.gm_label);
    char line[200] = "", st[200];
    if (CH.tried) ch_status(line, sizeof line);
    int busy = CH.pid > 0;
    if (busy) {
        int a = 0, b = 0;
        if (!strcmp(line, "hash")) snprintf(st, sizeof st, "%s", tr("Identifying the game..."));
        else if (!strcmp(line, "login")) snprintf(st, sizeof st, "%s", tr("Signing in..."));
        else if (sscanf(line, "badges %d/%d", &a, &b) == 2) snprintf(st, sizeof st, "%s %d/%d", tr("Badges"), a, b);
        else snprintf(st, sizeof st, "%s", tr("Checking RetroAchievements..."));
    } else st[0] = 0;

    if (CH.n == 0) {
        const char *msg;
        if (!G.ra_user[0]) msg = "Sign in to RetroAchievements first: Settings > RetroAchievements. A free account at retroachievements.org";
        else if (busy) msg = st;
#ifndef EMBER_DESKTOP
        else if (strcmp(G.wstate, "COMPLETED")) msg = "Connect to Wi-Fi to see this game's achievements";
#endif
        else if (!strncmp(line, "error ", 6)) msg = ch_reason(line + 6);
        else msg = CH.tried ? "No achievements to show" : "Checking RetroAchievements...";
        draw_wrapped(G.f_med, tr(msg), 40, SCREEN_H / 2 - 50, SCREEN_W - 80, 32, 0, 4, C_DIM);
        draw_footer(G.ra_user[0] ? "A  try again     B  back" : "A  sign in     B  back");
        return;
    }

    /* progress */
    int got = 0, hard = 0, pts = 0, pts_got = 0;
    for (int i = 0; i < CH.n; i++) {
        pts += CH.a[i].points;
        if (CH.a[i].state) { got++; pts_got += CH.a[i].points; }
        if (CH.a[i].state == 2) hard++;
    }
    int y = 54;
    char sum[200];
    snprintf(sum, sizeof sum, "%d / %d  \xC2\xB7  %d / %d %s", got, CH.n, pts_got, pts, tr("points"));
    if (hard) snprintf(sum + strlen(sum), sizeof sum - strlen(sum), "  \xC2\xB7  %d %s", hard, tr("hardcore"));
    draw_text(G.f_med, sum, 20, y, C_TEXT, 0, SCREEN_W - 200);
    char fl[64];
    snprintf(fl, sizeof fl, "< %s >", tr(CH_FILTERS[CH.filter]));
    draw_text(G.f_small, fl, SCREEN_W - 20, y + 4, C_ACCENT2, 2, 170);
    y += 32;
    int bw = SCREEN_W - 40;
    fill_round(20, y, bw, 10, 5, C_PANEL);
    if (got) fill_round(20, y, SDL_max(10, bw * got / CH.n), 10, 5, got == CH.n ? C_ACCENT2 : C_ACCENT);
    y += 20;

    /* the list: 64 px a row; the chosen one grows to show all its description */
    int list_top = y, list_bot = SCREEN_H - 36, tx = 22 + CH_BADGE + 12, right = SCREEN_W - 26;
    int desc_w = right - tx - 110;
    #define CH_H(i) (ch_row_h(&CH.a[CH.show[i]], (i) == CH.sel, desc_w))
    if (CH.sel < CH.top) CH.top = CH.sel;
    for (;;) {                                      /* the chosen row in view */
        int h = 0;
        for (int i = CH.top; i <= CH.sel && i < CH.nshow; i++) h += CH_H(i);
        if (h <= list_bot - list_top || CH.top >= CH.sel) break;
        CH.top++;
    }
    if (CH.nshow == 0)
        draw_text(G.f_med, CH.filter == 1 ? "You have them all!" : "None unlocked yet", SCREEN_W / 2, list_top + 40, C_DIM, 1, 0);
    int ry = list_top, last = CH.top - 1;
    for (int idx = CH.top; idx < CH.nshow; idx++) {
        int s = idx == CH.sel, rh = CH_H(idx);
        if (ry + rh > list_bot) break;
        last = idx;
        ChAch *a = &CH.a[CH.show[idx]];
        fill_round(12, ry, SCREEN_W - 24, rh - 6, 12, s ? C_ACCENT : C_PANEL);
        SDL_Texture *t = ch_badge(a);
        SDL_Rect br = {22, ry + 5, CH_BADGE, CH_BADGE};
        if (t) SDL_RenderCopy(G.ren, t, NULL, &br);
        else fill_round(br.x, br.y, br.w, br.h, 8, s ? C_ACCENT_DIM : C_BG);
        Col tc = s ? C_DARK : a->state ? C_TEXT : C_DIM;
        /* points, and whether it's had (or what kind it is, or how rare) */
        char p[32];
        snprintf(p, sizeof p, "%d %s", a->points, tr(a->points == 1 ? "pt" : "pts"));
        draw_text(G.f_med, p, right, ry + 3, s ? C_DARK : C_ACCENT2, 2, 100);
        const char *tag = a->state == 2 ? "Hardcore" : a->state == 1 ? "Unlocked"
                        : a->type == 1 ? "Missable" : a->type == 3 ? "Ending" : a->type == 2 ? "Story" : NULL;
        char rare[48] = "";
        if (a->rarity >= 1000) snprintf(rare, sizeof rare, "%d%% %s", (a->rarity + 50) / 100, tr("have it"));
        else if (a->rarity > 0) snprintf(rare, sizeof rare, "%d.%d%% %s", a->rarity / 100, a->rarity % 100 / 10, tr("have it"));
        if (tag) draw_text(G.f_small, tag, right, ry + 32, s ? C_DARK : a->state ? C_ACCENT : C_DIM, 2, 110);
        else if (rare[0]) draw_text(G.f_small, rare, right, ry + 32, s ? C_DARK : C_DIM, 2, 130);
        draw_text(G.f_med, a->title, tx, ry + 3, tc, 0, desc_w);
        draw_wrapped(G.f_small, a->desc, tx, ry + 31, desc_w, 20, 0, s ? 3 : 1, s ? C_DARK : C_DIM);
        if (s && tag && rare[0] && rh > 64) draw_text(G.f_small, rare, right, ry + 52, C_DARK, 2, 130);
        ry += rh;
    }
    ch_trim_badges(CH.top, last);
    if (CH.nshow > last - CH.top + 1) {             /* scroll bar */
        int h = list_bot - list_top - 6, shown = last - CH.top + 1, bar = SDL_max(20, h * shown / CH.nshow);
        fill_round(SCREEN_W - 8, list_top + (h - bar) * CH.top / SDL_max(1, CH.nshow - shown), 4, bar, 2, C_ACCENT2);
    }
    if (st[0]) draw_text(G.f_small, st, SCREEN_W - 20, SCREEN_H - 62, C_DIM, 2, 300);
    draw_footer("LEFT/RIGHT  show     Y  refresh     B  back");
}

static void ch_input(enum Action a) {
    if (a == A_BACK) {
        for (int i = 0; i < CH.n; i++) if (CH.a[i].tex) { SDL_DestroyTexture(CH.a[i].tex); CH.a[i].tex = NULL; CH.a[i].tex_tried = 0; }
        G.screen = SCR_GMENU;
        return;
    }
    if (CH.n == 0) {
        if (a == A_OK) {
            if (!G.ra_user[0]) { ra_load(); G.ra_sel = RA_USER; ch_signin = 1; G.screen = SCR_CHEEVOS; return; }
#ifndef EMBER_DESKTOP
            if (strcmp(G.wstate, "COMPLETED")) { toast("Connect to Wi-Fi first"); return; }
#endif
            ch_refresh();
        }
        return;
    }
    if (a == A_UP && CH.sel > 0) CH.sel--;
    if (a == A_DOWN && CH.sel + 1 < CH.nshow) CH.sel++;
    if (a == A_PGUP) CH.sel = CH.sel > 5 ? CH.sel - 5 : 0;
    if (a == A_PGDN) CH.sel = CH.sel + 5 < CH.nshow ? CH.sel + 5 : (CH.nshow ? CH.nshow - 1 : 0);
    if (a == A_LEFT || a == A_RIGHT) {
        CH.filter = (CH.filter + (a == A_RIGHT ? 1 : 2)) % 3;
        CH.sel = CH.top = 0;
        for (int i = 0; i < CH.n; i++) if (CH.a[i].tex) { SDL_DestroyTexture(CH.a[i].tex); CH.a[i].tex = NULL; CH.a[i].tex_tried = 0; }
        ch_refilter();
    }
    if (a == A_Y) {
#ifndef EMBER_DESKTOP
        if (strcmp(G.wstate, "COMPLETED")) { toast("Connect to Wi-Fi first"); return; }
#endif
        if (CH.pid > 0) toast("Already checking");
        else { ch_refresh(); toast("Checking RetroAchievements"); }
    }
}
