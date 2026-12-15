/* ---------- a game's manual and map ----------
 *
 * Opened from Ember's in-game menu (its Manual row), by holding M for a
 * moment in a game (ember-padd; the game closes as for the menu and opens
 * again where it was on B), and with Y on a game's "About this game".
 *
 * Where they come from (ember-media's index, MF_MANUAL / MF_MAP):
 *   - ScreenScraper, with Settings > Library > Game info & art > Manuals and
 *     maps on (ember-ss: manuals/<game>.pdf, maps/<game>.jpg)
 *   - other frontends' files on the card: ES-DE's downloaded_media/<console>/
 *     manuals/<game>.pdf, Batocera/Knulli's manuals/<game>-manual.pdf and
 *     images/<game>-map.png
 *   - the player's own: manuals/<game>.pdf (or a folder manuals/<game>/ of
 *     page pictures) and maps/<game>.png|jpg beside the games
 *
 * A PDF is turned into page pictures by ember-manual (pdftoppm), once, into
 * DATA/cache/manuals/<id>/; the page being looked at is made first, so the
 * first page shows in about a second. The 12 manuals looked at last are kept.
 * Windows has no pdftoppm: the PDF opens in the computer's own viewer.
 *
 * Controls: L/R (and LEFT/RIGHT when the page fits) turn pages, UP/DOWN
 * scroll (past the end of a page goes on to the next), A zooms (whole page,
 * page width, twice that; a map: whole, 2x, 4x), Y switches between the
 * manual and the map, B goes back.
 *
 * Part of the in-game menu: it is a view of SCR_QMENU (QMV_MANUAL), so it
 * has the menu's game, picture and way back.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef _WIN32
#include <utime.h>
#endif

#define MN_KEEP 12                  /* PDF manuals kept as pictures */
#define MN_WIDTH 1280               /* page pictures' width */

enum { MN_BACK_MENU, MN_BACK_GAME, MN_BACK_CLOSE };

static struct {
    char manual[PATH_LEN], map[PATH_LEN];
    int is_pdf;
    char dir[PATH_LEN + 64];        /* a PDF's page pictures (or the folder of pictures) */
    char (*imgs)[PATH_LEN];         /* a folder manual's pictures, in name order */
    int nimg;
    int npages, page;               /* page: from 0 */
    int tab;                        /* 0 the manual, 1 the map */
    int back;                       /* B: MN_BACK_* */
    pf_pid pid;                     /* ember-manual, making the pages */
    SDL_Texture *tex;
    int tw, th, bad;
    char tex_for[PATH_LEN + 80];
    int level;                      /* zoom: 0 whole, 1, 2 */
    double cx, cy;                  /* the middle of the screen, in picture pixels */
    Uint32 next_poll;
    int err;                        /* 1 no pdftoppm here, 2 a PDF it can't read */
    int to_top, to_bottom;          /* a new page: show its top (or bottom) */
} mn;
static int qm_want_manual;          /* M was held in the game: open the manual */

static void mn_find(int sys, const char *rom, char *man, char *map) {
    man[0] = map[0] = 0;
    MEnt *m = media_get(sys, rom);
    if (!m) return;
    if (m->f[MF_MANUAL] && file_exists(m->f[MF_MANUAL])) snprintf(man, PATH_LEN, "%s", m->f[MF_MANUAL]);
    if (m->f[MF_MAP] && file_exists(m->f[MF_MAP])) snprintf(map, PATH_LEN, "%s", m->f[MF_MAP]);
}
/* 1 a manual, 2 a map, 3 both */
static int mn_available(int sys, const char *rom) {
    char a[PATH_LEN], b[PATH_LEN];
    mn_find(sys, rom, a, b);
    return (a[0] ? 1 : 0) | (b[0] ? 2 : 0);
}
static const char *mn_row_name(int sys, const char *rom) {
    int k = mn_available(sys, rom);
    return k == 3 ? "Manual & map" : k == 2 ? "Map" : "Manual";
}

static int mn_pdf(const char *p) {
    size_t l = strlen(p);
    return l > 4 && !strcasecmp(p + l - 4, ".pdf");
}
static int mn_img(const char *n) {
    const char *d = strrchr(n, '.');
    return d && (!strcasecmp(d, ".jpg") || !strcasecmp(d, ".jpeg") || !strcasecmp(d, ".png") || !strcasecmp(d, ".webp"));
}
static int mn_cmp(const void *a, const void *b) { return strcasecmp((const char *)a, (const char *)b); }

static void mn_stop(void) {
    if (mn.pid > 0) { pf_signal(mn.pid, PF_KILL); pf_wait(mn.pid); }
    mn.pid = 0;
}
static void mn_free_tex(void) {
    if (mn.tex) SDL_DestroyTexture(mn.tex);
    mn.tex = NULL;
    mn.tex_for[0] = 0;
    mn.bad = 0;
}
static void mn_free(void) {
    mn_stop();
    mn_free_tex();
    free(mn.imgs);
    mn.imgs = NULL;
    mn.nimg = 0;
}

#ifndef _WIN32                      /* (Windows opens PDFs in its own viewer: no pages kept) */
/* the oldest page pictures go, so MN_KEEP manuals stay */
static void mn_prune(const char *top) {
    DIR *d = opendir(top);
    if (!d) return;
    struct { char n[64]; time_t t; } e[64];
    int n = 0;
    struct dirent *de;
    while ((de = readdir(d)) && n < 64) {
        if (de->d_name[0] == '.' || strlen(de->d_name) >= sizeof e[0].n) continue;
        char p[PATH_LEN + 80];
        struct stat st;
        snprintf(p, sizeof p, "%s/%s", top, de->d_name);
        if (stat(p, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        snprintf(e[n].n, sizeof e[n].n, "%s", de->d_name);
        e[n].t = st.st_mtime;
        n++;
    }
    closedir(d);
    while (n > MN_KEEP) {
        int old = 0;
        for (int i = 1; i < n; i++) if (e[i].t < e[old].t) old = i;
        char p[PATH_LEN + 80];
        snprintf(p, sizeof p, "%s/%s", top, e[old].n);
        DIR *dd = opendir(p);
        if (dd) {
            while ((de = readdir(dd))) {
                if (de->d_name[0] == '.' && (!de->d_name[1] || (de->d_name[1] == '.' && !de->d_name[2]))) continue;
                char f[PATH_LEN * 2];
                snprintf(f, sizeof f, "%s/%s", p, de->d_name);
                remove(f);
            }
            closedir(dd);
        }
        rmdir(p);
        e[old] = e[--n];
    }
}
#endif

/* the manual's pages: a PDF's pictures (made by ember-manual), or a folder's */
static void mn_load_manual(void) {
    mn_free();
    mn.npages = mn.page = mn.err = 0;
    mn.is_pdf = mn_pdf(mn.manual);
    if (!mn.manual[0]) return;
    if (!mn.is_pdf) {
        DIR *d = opendir(mn.manual);
        if (!d) { mn.err = 2; return; }
        int cap = 0;
        struct dirent *de;
        while ((de = readdir(d)) && mn.nimg < 2000) {
            if (de->d_name[0] == '.' || !mn_img(de->d_name)) continue;
            if (mn.nimg == cap) {
                cap = cap ? cap * 2 : 64;
                void *nw = realloc(mn.imgs, (size_t)cap * sizeof *mn.imgs);
                if (!nw) break;
                mn.imgs = nw;
            }
            snprintf(mn.imgs[mn.nimg++], PATH_LEN, "%s/%s", mn.manual, de->d_name);
        }
        closedir(d);
        if (mn.nimg) qsort(mn.imgs, (size_t)mn.nimg, sizeof *mn.imgs, mn_cmp);
        mn.npages = mn.nimg;
        if (!mn.npages) mn.err = 2;
        return;
    }
#ifdef _WIN32
    mn.err = 1;                          /* no pdftoppm: the computer's own viewer */
#else
    /* DATA/cache/manuals/<the file's path, time and size>/ */
    struct stat st;
    unsigned long h = 2166136261u;
    for (const char *c = mn.manual; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
    if (stat(mn.manual, &st) == 0) h ^= (unsigned long)st.st_mtime * 31 + (unsigned long)st.st_size;
    char top[PATH_LEN + 40];
    snprintf(top, sizeof top, "%s/cache/manuals", G.data_dir);
    pf_mkdirs(top);
    snprintf(mn.dir, sizeof mn.dir, "%s/%08lx", top, h & 0xffffffffu);
    pf_mkdir(mn.dir);
    utime(mn.dir, NULL);                 /* looked at now: kept longest */
    mn_prune(top);
    char p[PATH_LEN + 80];
    snprintf(p, sizeof p, "%s/done", mn.dir);
    if (!file_exists(p)) {
        snprintf(p, sizeof p, "%s/error", mn.dir);
        remove(p);
        char w[16];
        snprintf(w, sizeof w, "%d", MN_WIDTH);
        char *argv[] = {"ember-manual", mn.manual, mn.dir, w, NULL};
        mn.pid = pf_spawn(argv, PF_QUIET);
        if (mn.pid <= 0) mn.err = 1;
    }
#endif
}

static void mn_want(void) {
    if (!mn.is_pdf || !mn.dir[0]) return;
    char p[PATH_LEN + 80];
    snprintf(p, sizeof p, "%s/want", mn.dir);
    write_int_file(p, mn.page + 1);
}

/* the picture shown now; NULL while it is being made */
static const char *mn_cur_path(char *buf, size_t n) {
    if (mn.tab == 1) return mn.map;
    if (!mn.is_pdf) return mn.page < mn.nimg ? mn.imgs[mn.page] : NULL;
    snprintf(buf, n, "%s/p%03d.jpg", mn.dir, mn.page + 1);
    return buf;
}

/* ember-manual's progress: the number of pages, an error */
static void mn_poll(void) {
    if (SDL_GetTicks() < mn.next_poll) return;
    mn.next_poll = SDL_GetTicks() + 200;
    if (mn.pid > 0) {
        int code;
        if (pf_done(mn.pid, &code)) { mn.pid = 0; if (code == 127) mn.err = 1; }
    }
    if (!mn.is_pdf || !mn.dir[0]) return;
    char p[PATH_LEN + 80], line[32] = "";
    snprintf(p, sizeof p, "%s/pages", mn.dir);
    FILE *f = fopen(p, "r");
    if (f) { if (fgets(line, sizeof line, f)) mn.npages = atoi(line); fclose(f); }
    snprintf(p, sizeof p, "%s/error", mn.dir);
    f = fopen(p, "r");
    if (f) {
        line[0] = 0;
        if (!fgets(line, sizeof line, f)) line[0] = 0;
        fclose(f);
        mn.err = !strncmp(line, "nopdf", 5) ? 1 : 2;
    }
}

static double mn_scale(int level) {
    if (mn.tw <= 0 || mn.th <= 0) return 1;
    double whole = SDL_min((double)SCREEN_W / mn.tw, (double)SCREEN_H / mn.th);
    if (mn.tab == 1) return whole * (level == 0 ? 1 : level == 1 ? 2 : 4);
    double wide = (double)SCREEN_W / mn.tw;
    if (wide < whole * 1.15) wide = whole * 1.6;        /* a wide page: the next step is a real zoom */
    return level == 0 ? whole : level == 1 ? wide : wide * 2;
}
static void mn_clamp(void) {
    double s = mn_scale(mn.level), hw = SCREEN_W / (2 * s), hh = SCREEN_H / (2 * s);
    if (hw * 2 >= mn.tw) mn.cx = mn.tw / 2.0;
    else mn.cx = SDL_max(hw, SDL_min(mn.tw - hw, mn.cx));
    if (hh * 2 >= mn.th) mn.cy = mn.th / 2.0;
    else mn.cy = SDL_max(hh, SDL_min(mn.th - hh, mn.cy));
}

static void mn_load_tex(void) {
    char buf[PATH_LEN + 80];
    const char *p = mn_cur_path(buf, sizeof buf);
    if (!p) return;
    if (mn.tex_for[0] && !strcmp(mn.tex_for, p)) return;
    struct stat st;
    if (stat(p, &st) != 0 || st.st_size == 0) {                /* not made yet */
        if (mn.tex) mn_free_tex();
        return;
    }
    mn_free_tex();
    snprintf(mn.tex_for, sizeof mn.tex_for, "%s", p);
    SDL_Surface *sf = IMG_Load(p);
    if (!sf) { mn.bad = 1; return; }
    /* a picture bigger than the GPU takes (a big map): made smaller */
    SDL_RendererInfo ri;
    int mx = SDL_GetRendererInfo(G.ren, &ri) == 0 && ri.max_texture_width > 0 ? ri.max_texture_width : 4096;
    int my = ri.max_texture_height > 0 ? ri.max_texture_height : mx;
    if (sf->w > mx || sf->h > my) {
        double k = SDL_min((double)mx / sf->w, (double)my / sf->h);
        SDL_Surface *src = SDL_ConvertSurfaceFormat(sf, SDL_PIXELFORMAT_ARGB8888, 0);
        SDL_Surface *sm = SDL_CreateRGBSurfaceWithFormat(0, (int)(sf->w * k), (int)(sf->h * k), 32, SDL_PIXELFORMAT_ARGB8888);
        if (src && sm) { SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE); SDL_BlitScaled(src, NULL, sm, NULL); }
        if (src) SDL_FreeSurface(src);
        SDL_FreeSurface(sf);
        sf = sm;
        if (!sf) { mn.bad = 1; return; }
    }
    mn.tex = SDL_CreateTextureFromSurface(G.ren, sf);
    mn.tw = sf->w;
    mn.th = sf->h;
    SDL_FreeSurface(sf);
    if (!mn.tex) { mn.bad = 1; return; }
    SDL_SetTextureScaleMode(mn.tex, SDL_ScaleModeLinear);
    double s = mn_scale(mn.level);
    mn.cx = mn.tw / 2.0;
    if (mn.to_bottom) mn.cy = mn.th;                       /* clamped to the bottom */
    else if (mn.to_top || mn.tab == 0) mn.cy = SCREEN_H / (2 * s);   /* a page starts at its top */
    else mn.cy = mn.th / 2.0;
    mn.to_top = mn.to_bottom = 0;
    mn_clamp();
}

static void mn_set_tab(int tab) {
    mn.tab = tab;
    mn.level = tab == 0 ? 1 : 0;        /* a page: its width; a map: all of it */
    mn_free_tex();
    mn.to_top = 1;
    if (tab == 0) mn_want();
}

/* B: back where it was opened from */
static void qm_play(int restart, int ra_menu);
static void qm_close(void);
static void mn_leave(void) {
    int back = mn.back;
    mn_free();
    if (back == MN_BACK_GAME) qm_play(0, 0);
    else if (back == MN_BACK_CLOSE) qm_close();
    else qm.view = QMV_MENU;
}

static void mn_open_view(int back) {
    mn_find(qm.sys, qm.path, mn.manual, mn.map);
    if (!mn.manual[0] && !mn.map[0]) {
        toast("No manual or map for this game");
        if (back == MN_BACK_CLOSE) qm_close();
        return;
    }
    mn.back = back;
    mn.next_poll = 0;
    mn.level = 0;
    mn_load_manual();
#ifdef _WIN32
    if (mn.manual[0] && mn.is_pdf && !mn.map[0]) {          /* only a PDF: the computer's own viewer */
        char url[PATH_LEN + 16];
        snprintf(url, sizeof url, "file:///%s", mn.manual);
        for (char *c = url; *c; c++) if (*c == '\\') *c = '/';
        SDL_OpenURL(url);
        if (back == MN_BACK_CLOSE) qm_close();
        return;
    }
#endif
    qm.view = QMV_MANUAL;
    mn_set_tab(mn.manual[0] ? 0 : 1);
}

/* from "About this game" (Y): the game isn't running */
static void qm_set(int sys, const char *rom);
static void qm_open_manual(int sys, const char *rom) {
    qm_set(sys, rom);
    qm.ret = G.screen;
    qm.from_gm = 1;
    qm.sel = 0;
    G.screen = SCR_QMENU;
    mn_open_view(MN_BACK_CLOSE);
}

static void mn_page(int d) {
    if (mn.tab != 0 || !mn.npages) return;
    int np = mn.page + d;
    if (np < 0 || np >= mn.npages) return;
    mn.page = np;
    mn_free_tex();
    if (!mn.to_bottom) mn.to_top = 1;
    mn_want();
}

static void mn_draw(void) {
    mn_poll();
    mn_load_tex();
    SDL_SetRenderDrawColor(G.ren, 12, 12, 14, 255);
    SDL_RenderClear(G.ren);
    if (mn.tex) {
        double s = mn_scale(mn.level);
        SDL_Rect r = {(int)(SCREEN_W / 2.0 - mn.cx * s), (int)(SCREEN_H / 2.0 - mn.cy * s), (int)(mn.tw * s + 0.5), (int)(mn.th * s + 0.5)};
        SDL_RenderCopy(G.ren, mn.tex, NULL, &r);
    } else {
        const char *msg, *sub = NULL;
        char b[96];
        if (mn.tab == 0 && mn.err == 1) {
            msg = "This manual can't be opened here";
            sub = DESKTOP ? "Install poppler (pdftoppm) to read PDF manuals in Ember" : "pdftoppm is missing from this build";
        } else if (mn.tab == 0 && mn.err == 2) msg = "This manual's file can't be read";
        else if (mn.bad) msg = mn.tab ? "This map can't be shown" : "This page can't be shown";
        else {
            snprintf(b, sizeof b, "%s %d...", tr("Opening page"), mn.page + 1);
            msg = b;
            if (mn.page == 0) sub = "The first time takes a moment";
        }
        draw_text(G.f_med, msg, SCREEN_W / 2, SCREEN_H / 2 - 24, C_TEXT, 1, SCREEN_W - 40);
        if (sub) draw_text(G.f_small, sub, SCREEN_W / 2, SCREEN_H / 2 + 14, C_DIM, 1, SCREEN_W - 40);
    }
    /* where it is: a small label at the top */
    char lab[128];
    if (mn.tab == 1) snprintf(lab, sizeof lab, "%s", tr("Map"));
    else if (mn.npages) snprintf(lab, sizeof lab, "%s  %d / %d", tr("Manual"), mn.page + 1, mn.npages);
    else snprintf(lab, sizeof lab, "%s", tr("Manual"));
    int lw = 0;
    text_size(G.f_small, lab, &lw);
    lw += 28;
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill_round(10, 8, lw, 30, 15, (Col){C_PANEL.r, C_PANEL.g, C_PANEL.b, 215});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    draw_text(G.f_small, lab, 24, 12, C_TEXT, 0, 0);
    char hint[200];
    const char *zoom = mn.level == 2 ? "A  smaller" : "A  zoom";
    const char *other = mn.manual[0] && mn.map[0] ? (mn.tab ? "     Y  manual" : "     Y  map") : "";
    const char *back = mn.back == MN_BACK_GAME ? "B  back to the game" : "B  back";
    if (mn.tab == 0 && mn.npages > 1) snprintf(hint, sizeof hint, "L/R  page     %s%s     %s", zoom, other, back);
    else snprintf(hint, sizeof hint, "%s%s     %s", zoom, other, back);
    draw_footer(hint);
}

static void mn_input(enum Action a) {
    mn.next_poll = 0;                   /* (what is there now, before acting on it) */
    mn_poll();
    mn_load_tex();
    if (a == A_BACK || a == A_MENU || a == A_CANCEL) { mn_leave(); return; }
    if (a == A_Y && mn.manual[0] && mn.map[0]) { mn_set_tab(!mn.tab); return; }
    if (a == A_PGUP) { mn_page(-1); return; }
    if (a == A_PGDN) { mn_page(1); return; }
    if (!mn.tex) {
        if (a == A_LEFT) mn_page(-1);
        if (a == A_RIGHT) mn_page(1);
        return;
    }
    double s = mn_scale(mn.level);
    if (a == A_OK) {
        /* a map zooms round the middle of the screen; a page keeps its
           top left corner where it was, so the reading goes on from there */
        double top = mn.cy - SCREEN_H / (2 * s), left = mn.cx - SCREEN_W / (2 * s);
        mn.level = (mn.level + 1) % 3;
        double ns = mn_scale(mn.level);
        if (mn.tab == 0) {
            mn.cx = SDL_max(left, 0) + SCREEN_W / (2 * ns);
            mn.cy = SDL_max(top, 0) + SCREEN_H / (2 * ns);
        }
        mn_clamp();
        return;
    }
    double stepy = SCREEN_H * 0.4 / s, stepx = SCREEN_W * 0.4 / s;
    int fits_w = mn.tw * s <= SCREEN_W + 1, fits_h = mn.th * s <= SCREEN_H + 1;
    double hh = SCREEN_H / (2 * s);
    if (a == A_DOWN) {
        if (fits_h || mn.cy >= mn.th - hh - 0.5) { if (mn.tab == 0) mn_page(1); }
        else mn.cy += stepy;
    }
    if (a == A_UP) {
        if (fits_h || mn.cy <= hh + 0.5) { if (mn.tab == 0 && mn.page > 0) { mn.to_bottom = 1; mn_page(-1); } }
        else mn.cy -= stepy;
    }
    if (a == A_LEFT) { if (fits_w) mn_page(-1); else mn.cx -= stepx; }
    if (a == A_RIGHT) { if (fits_w) mn_page(1); else mn.cx += stepx; }
    mn_clamp();
}

/* ---- launch_net's part: holding M opens the manual (ember-padd) ---- */
static void mn_game_start(int sys, const char *rom, const System *s, const Net *net) {
    const char *flag = env_or("EMBER_MANUAL_RUN", RP("/run/ember-manual"));
    int ok = !DESKTOP && strcmp(s->core, "port") && strncmp(s->core, "app:", 4) && !net && !(G.ra_on && G.ra_hardcore)
             && mn_available(sys, rom);
    if (ok) write_int_file(flag, 1);
    else remove(flag);
}
