/*
 * Settings > Library > Get themes & games: themes and free games to download
 * (homebrew that its makers share, such as Homebrew Hub's Game Boy games).
 * ember-get does the work: it writes the list (/tmp/ember-get.tsv), installs
 * a theme into ROMS/themes or a game into its console's folder, and removes
 * them again. A new theme is picked up by themes_check within a second; a new
 * game by refresh_systems. Not on Windows or Android (ember-get is Python).
 * Included by main.c.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_GET_H
#define EMBER_GET_H

#if defined(_WIN32) || defined(__ANDROID__)
#define HAVE_GET 0
#else
#define HAVE_GET 1
#endif

typedef struct {
    char id[96], kind[16], title[84], by[84], lic[44], size[24], about[608], pic[PATH_LEN];
    int inst;
} GetItem;

enum { GJ_NONE, GJ_LIST, GJ_INSTALL, GJ_REMOVE };
static GetItem *gt_items;
static int gt_n, gt_cap;
static char gt_cats[16][16];             /* "themes", then console folders, in list order */
static int gt_ncats, gt_cat, gt_sel, gt_top, gt_del_armed;
static int gt_vis[4096], gt_nvis;        /* the items of the shown category */
static pf_pid gt_pid;                    /* list / install / remove */
static int gt_job;
static char gt_job_id[96], gt_job_title[84];
static char gt_queued[96], gt_queued_title[84];   /* asked for while the list was still coming */
static Uint32 gt_next;
static pf_pid gt_ppid;                   /* a picture being fetched */
static char gt_ptried[96];               /* the last item whose picture was asked for */
static Uint32 gt_rest;                   /* when the selection last moved */
static SDL_Texture *gt_tex;
static char gt_tex_for[PATH_LEN];
static unsigned gt_tex_gen;

static const char *gt_status_file(void) { return RP("/tmp/ember-get.status"); }
static const char *gt_list_file(void) { return RP("/tmp/ember-get.tsv"); }

static void gt_env(const char *status) {
    setenv("EMBER_ROMS", G.roms_dir, 1);
    setenv("EMBER_DATA", G.data_dir, 1);
    setenv("EMBER_GET_LIST", gt_list_file(), 1);
    setenv("EMBER_GET_STATUS", status, 1);
}

static void gt_status(char *word, size_t wn, char *text, size_t tn) {
    char line[256] = "";
    FILE *f = fopen(gt_status_file(), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\r\n")] = 0;
    char *sp = strchr(line, ' ');
    if (sp) *sp++ = 0;
    snprintf(word, wn, "%s", line);
    snprintf(text, tn, "%s", sp ? sp : "");
}

/* a category's name: Themes, or its console's */
static const char *gt_cat_name(const char *kind) {
    if (!strcmp(kind, "themes")) return "Themes";
    int s = find_system(kind);
    return s >= 0 ? G.systems[s].name : kind;
}

static void gt_filter(void) {
    gt_nvis = 0;
    if (gt_cat >= gt_ncats) gt_cat = 0;
    for (int i = 0; i < gt_n && gt_nvis < (int)(sizeof gt_vis / sizeof gt_vis[0]); i++)
        if (gt_ncats && !strcmp(gt_items[i].kind, gt_cats[gt_cat])) gt_vis[gt_nvis++] = i;
    if (gt_sel >= gt_nvis) gt_sel = gt_nvis ? gt_nvis - 1 : 0;
    if (gt_sel < 0) gt_sel = 0;
}

static void gt_field(char **p, char *out, size_t n) {
    char *s = *p, *t = s ? strchr(s, '\t') : NULL;
    if (t) *t = 0;
    snprintf(out, n, "%s", s ? s : "");
    *p = t ? t + 1 : NULL;
}

/* reads the list ember-get wrote; keeps the shown category where it can */
static void gt_read(void) {
    char keep[16] = "";
    if (gt_ncats) snprintf(keep, sizeof keep, "%s", gt_cats[gt_cat]);
    FILE *f = fopen(gt_list_file(), "r");
    if (!f) return;
    gt_n = 0;
    gt_ncats = 0;
    static char line[4096];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        GetItem it;
        memset(&it, 0, sizeof it);
        char *p = line, inst[4];
        gt_field(&p, it.id, sizeof it.id);
        gt_field(&p, it.kind, sizeof it.kind);
        gt_field(&p, it.title, sizeof it.title);
        gt_field(&p, it.by, sizeof it.by);
        gt_field(&p, it.lic, sizeof it.lic);
        gt_field(&p, it.size, sizeof it.size);
        gt_field(&p, inst, sizeof inst);
        gt_field(&p, it.about, sizeof it.about);
        gt_field(&p, it.pic, sizeof it.pic);
        it.inst = inst[0] == '1';
        if (!it.id[0]) continue;
        /* games only for consoles this device has (heavier ones aren't offered
           where they can't run: they aren't in its systems list) */
        if (strcmp(it.kind, "themes") && find_system(it.kind) < 0) continue;
        if (gt_n >= gt_cap) {
            int nc = gt_cap ? gt_cap * 2 : 256;
            GetItem *ni = realloc(gt_items, (size_t)nc * sizeof *ni);
            if (!ni) break;
            gt_items = ni;
            gt_cap = nc;
        }
        gt_items[gt_n++] = it;
        int c = 0;
        while (c < gt_ncats && strcmp(gt_cats[c], it.kind)) c++;
        if (c == gt_ncats && gt_ncats < 16) snprintf(gt_cats[gt_ncats++], sizeof gt_cats[0], "%s", it.kind);
    }
    fclose(f);
    gt_cat = 0;
    for (int c = 0; c < gt_ncats; c++) if (!strcmp(gt_cats[c], keep)) gt_cat = c;
    gt_filter();
}

static void gt_start(int job, const char *id, const char *title) {
    if (gt_pid > 0) return;
    gt_env(gt_status_file());
    unlink(gt_status_file());
    char *argv[4] = {"ember-get", NULL, NULL, NULL};
    argv[1] = job == GJ_LIST ? "list" : job == GJ_INSTALL ? "install" : "remove";
    argv[2] = job == GJ_LIST ? (id && id[0] ? "--refresh" : NULL) : (char *)id;
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid <= 0) { toast("Could not start the download"); return; }
    gt_pid = pid;
    gt_job = job;
    snprintf(gt_job_id, sizeof gt_job_id, "%s", job == GJ_LIST ? "" : id);
    snprintf(gt_job_title, sizeof gt_job_title, "%s", title ? title : "");
    gt_next = SDL_GetTicks() + 1000;
}

static void get_open(void) {
    if (!HAVE_GET) { toast("Not in this version of Ember yet"); return; }
    G.screen = SCR_GET;
    gt_del_armed = 0;
    gt_read();                                  /* the last list, at once */
    if (!DESKTOP && strcmp(G.wstate, "COMPLETED") && gt_n) toast("No Wi-Fi: showing the last list");
    gt_start(GJ_LIST, NULL, NULL);
}

/* Settings row: what is going on */
static void get_row_status(char *out, size_t n) {
    out[0] = 0;
    if (gt_pid <= 0) return;
    char w[16], t[200];
    gt_status(w, sizeof w, t, sizeof t);
    snprintf(out, n, "%s", gt_job == GJ_LIST ? "" : t[0] ? t : "Working...");
}

static GetItem *gt_find(const char *id) {
    for (int i = 0; i < gt_n; i++) if (!strcmp(gt_items[i].id, id)) return &gt_items[i];
    return NULL;
}

static void theme_use_name(const char *name);

/* called often from the main loop: progress, and the end of a job */
static void get_reap(void) {
    if (gt_ppid > 0 && pf_done(gt_ppid, NULL)) gt_ppid = 0;
    if (gt_pid <= 0) return;
    char w[16], t[200];
    if (pf_done(gt_pid, NULL)) {
        gt_pid = 0;
        gt_status(w, sizeof w, t, sizeof t);
        int ok = !strcmp(w, "done");
        if (gt_job == GJ_LIST) {
            gt_read();
            if (!ok && G.screen == SCR_GET) toast(t[0] ? t : "Couldn't get the list");
            if (gt_queued[0]) {
                gt_start(GJ_INSTALL, gt_queued, gt_queued_title);
                gt_queued[0] = 0;
            }
            return;
        }
        GetItem *it = gt_find(gt_job_id);
        if (ok && it) it->inst = gt_job == GJ_INSTALL;
        if (!ok && !t[0]) snprintf(t, sizeof t, "Could not get %s", gt_job_title);
        toast(t);
        G.toast_until = SDL_GetTicks() + 5000;
        if (ok && it && strcmp(it->kind, "themes")) refresh_systems();
        if (ok) gt_start(GJ_LIST, NULL, NULL);  /* the saved list says so too, next time */
        return;
    }
    if (gt_job == GJ_LIST || !SDL_TICKS_PASSED(SDL_GetTicks(), gt_next)) return;
    gt_next = SDL_GetTicks() + 2500;
    gt_status(w, sizeof w, t, sizeof t);
    if (G.screen != SCR_GET && !strcmp(w, "running") && t[0]) toast(t);
}

static const char *gt_label(int i, char *b, size_t n) {
    const GetItem *it = &gt_items[gt_vis[i]];
    if ((gt_pid > 0 && gt_job != GJ_LIST && !strcmp(gt_job_id, it->id)) || !strcmp(gt_queued, it->id)) snprintf(b, n, "%s  \xC2\xB7  %s", it->title, tr("downloading"));
    else if (it->inst) snprintf(b, n, "\x03%s", it->title);
    else snprintf(b, n, "\x04%s", it->title);
    return b;
}

/* the selected item's picture: fetched by ember-get once the selection rests */
static SDL_Texture *gt_picture(const GetItem *it) {
    if (!it->pic[0]) return NULL;
    if (!file_exists(it->pic)) {
        if (gt_ppid <= 0 && strcmp(gt_ptried, it->id) && SDL_GetTicks() - gt_rest > 350) {
            snprintf(gt_ptried, sizeof gt_ptried, "%s", it->id);
            gt_env(RP("/tmp/ember-get-pic.status"));
            char *argv[] = {"ember-get", "preview", (char *)it->id, NULL};
            gt_ppid = pf_spawn(argv, PF_QUIET);
        }
        return NULL;
    }
    if (gt_tex && !strcmp(gt_tex_for, it->pic) && gt_tex_gen == ren_gen) return gt_tex;
    if (gt_tex && gt_tex_gen == ren_gen) SDL_DestroyTexture(gt_tex);
    gt_tex = NULL;
    snprintf(gt_tex_for, sizeof gt_tex_for, "%s", it->pic);
    gt_tex_gen = ren_gen;
    SDL_Surface *sf = load_art_cached(it->pic);
    if (!sf) return NULL;
    gt_tex = SDL_CreateTextureFromSurface(G.ren, sf);
    SDL_FreeSurface(sf);
    return gt_tex;
}

static void draw_get(void) {
    char title[160];
    if (gt_ncats > 1) snprintf(title, sizeof title, "%s  \xC2\xB7  < %s >", tr("Get"), tr(gt_cat_name(gt_cats[gt_cat])));
    else snprintf(title, sizeof title, "%s", tr("Get themes & games"));
    int keep_w = list_w;
    list_w = SCREEN_W * 52 / 100;
    draw_list(title, gt_nvis, gt_sel, &gt_top, gt_label);
    list_w = keep_w;
    int px = SCREEN_W * 52 / 100 + 6, pw = SCREEN_W - px - 14;
    if (gt_nvis == 0) {
        if (gt_pid > 0 && gt_job == GJ_LIST) draw_text(G.f_med, tr("Getting the list..."), SCREEN_W / 2, 240, C_DIM, 1, 0);
        draw_footer(gt_pid > 0 ? "B  back" : "Y  try again     B  back");
        return;
    }
    const GetItem *it = &gt_items[gt_vis[gt_sel]];
    int ph = pw * 2 / 3;
    fill_round(px, 58, pw, ph, 10, C_PANEL);
    SDL_Texture *t = gt_picture(it);
    if (t) draw_art(t, px + 4, 62, pw - 8, ph - 8);
    else draw_text(G.f_small, tr(gt_ppid > 0 ? "Getting the picture..." : "No picture"), px + pw / 2, 58 + ph / 2 - 10, C_DIM, 1, pw - 20);
    int y = 58 + ph + 8;
    draw_text(G.f_med, it->title, px, y, C_TEXT, 0, pw);
    y += 32;
    char meta[256] = "";
    size_t l = 0;
    if (it->by[0]) l += (size_t)snprintf(meta + l, sizeof meta - l, "%s %s", tr("by"), it->by);
    if (it->lic[0] && l < sizeof meta) l += (size_t)snprintf(meta + l, sizeof meta - l, "%s%s", l ? "  \xC2\xB7  " : "", it->lic);
    if (it->size[0] && l < sizeof meta) snprintf(meta + l, sizeof meta - l, "%s%s", l ? "  \xC2\xB7  " : "", it->size);
    if (meta[0]) { draw_text(G.f_small, meta, px, y, C_ACCENT2, 0, pw); y += 24; }
    if (it->about[0]) draw_wrapped(G.f_small, it->about, px, y, pw, 21, 0, (SCREEN_H - 40 - y) / 21, C_DIM);
    char foot[240];
    const char *what = !strcmp(it->kind, "themes") ? (it->inst ? "A  use it" : "A  get") : (it->inst ? "A  get again" : "A  get");
    if (gt_pid > 0 && gt_job != GJ_LIST) {
        char w[16], s[200];
        gt_status(w, sizeof w, s, sizeof s);
        snprintf(foot, sizeof foot, "%s     B  back", s[0] ? s : tr("Working..."));
    } else if (gt_del_armed) snprintf(foot, sizeof foot, "%s", "X  delete it from the card     B  cancel");
    else snprintf(foot, sizeof foot, "%s%s%s     Y  refresh     B  back", what, it->inst ? "     X  delete" : "",
                  gt_ncats > 1 ? "     LEFT/RIGHT  more" : "");
    draw_footer(foot);
}

static void get_input(enum Action a) {
    if (a != A_X && a != A_NONE) {
        if (gt_del_armed && a == A_BACK) { gt_del_armed = 0; return; }
        gt_del_armed = 0;
    }
    int n = gt_nvis, was = gt_sel;
    if (a == A_UP && gt_sel > 0) gt_sel--;
    if (a == A_DOWN && gt_sel < n - 1) gt_sel++;
    if (a == A_PGUP) gt_sel = gt_sel > 8 ? gt_sel - 8 : 0;
    if (a == A_PGDN) gt_sel = gt_sel + 8 < n ? gt_sel + 8 : (n ? n - 1 : 0);
    if ((a == A_LEFT || a == A_RIGHT) && gt_ncats > 1) {
        gt_cat = (gt_cat + (a == A_LEFT ? gt_ncats - 1 : 1)) % gt_ncats;
        gt_sel = gt_top = 0;
        gt_filter();
        gt_rest = SDL_GetTicks();
        return;
    }
    if (gt_sel != was) gt_rest = SDL_GetTicks();
    if (a == A_BACK) { G.screen = SCR_SETTINGS; return; }
    if (a == A_Y) {
        if (gt_pid > 0) { toast("Wait for this download to finish"); return; }
        gt_start(GJ_LIST, "refresh", NULL);
        toast("Getting the newest list");
        return;
    }
    if (n == 0 || gt_sel >= n) return;
    GetItem *it = &gt_items[gt_vis[gt_sel]];
    if (a == A_OK) {
        if (it->inst && !strcmp(it->kind, "themes")) { theme_use_name(it->title); return; }
        if (gt_pid > 0 && gt_job != GJ_LIST) { toast("Wait for this download to finish"); return; }
        if (!DESKTOP && strcmp(G.wstate, "COMPLETED")) { toast("Connect to Wi-Fi first"); return; }
        if (gt_pid > 0) {                       /* the list is being refreshed: right after it */
            snprintf(gt_queued, sizeof gt_queued, "%s", it->id);
            snprintf(gt_queued_title, sizeof gt_queued_title, "%s", it->title);
        } else gt_start(GJ_INSTALL, it->id, it->title);
        char m[160];
        snprintf(m, sizeof m, "%s %s", tr("Getting"), it->title);
        toast(m);
    }
    if (a == A_X && it->inst) {
        if (gt_pid > 0) { toast("Wait for this download to finish"); return; }
        if (!gt_del_armed) { gt_del_armed = 1; return; }
        gt_del_armed = 0;
        gt_start(GJ_REMOVE, it->id, it->title);
    }
}

#endif
