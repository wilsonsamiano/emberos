/* ---------- Photos: ROMS/photos (and photos/ on the second card), a grid,
 * a full-screen viewer and a photo frame for the house.
 *
 * Included into main.c. Small pictures for the grid are made in the
 * background with ffmpeg (ROMS/photos/.thumbs), so the grid stays quick.
 * The photo frame (START) shows them one after another with a slow zoom and
 * a fade, the screen stays on, and it can show the time and dim at night.
 * Photos come from the companion app (made the right size on the way) or are
 * copied to the card.
 *
 * The same screens show Screenshots (ph_album 1): ROMS/screenshots, where
 * RetroArch saves SELECT+X pictures as "<game file>-YYMMDD-HHMMSS.png".
 * Newest first, each matched to its game: A plays it, Y makes it the game's
 * picture, X deletes it (twice).
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#define MAX_PHOTOS 4000
#define PH_COLS 4
#define PH_CACHE 24

static char (*ph_list)[PATH_LEN];
static int ph_n, ph_sel, ph_top, ph_scanned;
static int ph_view = -1;                   /* full screen: which photo */
static int ph_frame;                       /* photo frame running */
static enum Screen ph_ret = SCR_HOME;
static pf_pid ph_thumb_pid;
static int ph_thumb_next;                  /* next photo to check for a small picture */
static double ph_frame_next, ph_frame_t0;
static int ph_frame_cur = -1, ph_frame_prev = -1;
static int *ph_order;                      /* shuffled order for the frame */
static int ph_order_pos;
static int ph_album;                       /* 0 Photos, 1 Screenshots */
static short *ph_gsys;                     /* Screenshots: the game's console, -1 unknown */
static char **ph_gpath;                    /* Screenshots: the game's file, or NULL */
static time_t *ph_mt;                      /* Screenshots: when it was taken */
static int ph_del_armed = -1;              /* X pressed once on this one */

static const int PH_INTERVALS[] = {5, 10, 20, 30, 60, 300};
#define PH_NINT 6

/* pictures loaded as textures, by path; the oldest is dropped */
typedef struct { char path[PATH_LEN]; SDL_Texture *t; int w, h; Uint32 used; } PhTex;
static PhTex ph_cache[PH_CACHE];
static unsigned ph_cache_gen;

static int ph_ext(const char *n) {
    const char *d = strrchr(n, '.');
    if (!d) return 0;
    static const char *ok[] = {".jpg", ".jpeg", ".png", ".webp", ".bmp", ".gif", NULL};
    for (int i = 0; ok[i]; i++) if (!strcasecmp(d, ok[i])) return 1;
    return 0;
}

static void ph_scan_dir(const char *dir, int depth) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && ph_n < MAX_PHOTOS) {
        if (e->d_name[0] == '.') continue;                 /* .thumbs and hidden files */
        char p[PATH_LEN];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode) && depth < 3) ph_scan_dir(p, depth + 1);
        else if (S_ISREG(st.st_mode) && ph_ext(e->d_name)) snprintf(ph_list[ph_n++], PATH_LEN, "%s", p);
    }
    closedir(d);
}

static int ph_cmp(const void *a, const void *b) { return strcasecmp((const char *)a, (const char *)b); }

/* ---- Screenshots: newest first, and which game each one is from ---- */
static time_t *ph_sort_mt;
static int ph_cmp_new(const void *a, const void *b) {
    time_t x = ph_sort_mt[*(const int *)a], y = ph_sort_mt[*(const int *)b];
    return x < y ? 1 : x > y ? -1 : *(const int *)a - *(const int *)b;
}

/* "Super Mario World (USA)-261215-213005.png" -> "Super Mario World (USA)" */
static void shot_game_base(const char *path, char *b, size_t n) {
    const char *s = strrchr(path, '/');
    snprintf(b, n, "%s", s ? s + 1 : path);
    char *d = strrchr(b, '.');
    if (d) *d = 0;
    size_t l = strlen(b);
    if (l > 14 && b[l - 14] == '-' && b[l - 7] == '-') {
        int digits = 1;
        for (size_t i = l - 13; i < l; i++) if (i != l - 7 && (b[i] < '0' || b[i] > '9')) digits = 0;
        if (digits) b[l - 14] = 0;
    }
}

static void shot_free_games(void) {
    if (ph_gpath) for (int i = 0; i < ph_n; i++) free(ph_gpath[i]);
    free(ph_gpath); free(ph_gsys); free(ph_mt);
    ph_gpath = NULL; ph_gsys = NULL; ph_mt = NULL;
}

/* each screenshot's game: the file names are matched against every
   console's games once, when Screenshots opens (like Search does) */
static void shot_match_games(void) {
    if (!ph_n || !ph_gsys || !ph_gpath) return;
    char (*want)[256] = calloc((size_t)ph_n, 256);
    if (!want) return;
    for (int i = 0; i < ph_n; i++) { shot_game_base(ph_list[i], want[i], 256); ph_gsys[i] = -1; }
    if (!G.scratch) G.scratch = calloc(MAX_ROMS, sizeof(Rom));
    int left = ph_n;
    for (int v = 0; v < G.nvis && left > 0 && G.scratch; v++) {
        int got = scan_system(&G.systems[G.vis[v]], G.scratch, MAX_ROMS);
        for (int k = 0; k < got && left > 0; k++) {
            char b[256];
            const char *s = strrchr(G.scratch[k].path, '/');
            snprintf(b, sizeof b, "%s", s ? s + 1 : G.scratch[k].path);
            char *d = strrchr(b, '.');
            if (d) *d = 0;
            for (int i = 0; i < ph_n; i++)
                if (ph_gsys[i] < 0 && !strcmp(want[i], b)) {
                    ph_gsys[i] = (short)G.vis[v];
                    ph_gpath[i] = strdup(G.scratch[k].path);
                    left--;
                }
        }
    }
    free(want);
}

static void ph_scan(void) {
    if (!ph_list) ph_list = calloc(MAX_PHOTOS, PATH_LEN);
    if (!ph_list) return;
    shot_free_games();
    ph_n = 0;
    const char *folder = ph_album ? "screenshots" : "photos";
    char d[PATH_LEN];
    snprintf(d, sizeof d, "%s/%s", G.roms_dir, folder);
    pf_mkdir(d);
    ph_scan_dir(d, 0);
    for (int r = 0; r < G.nroots; r++) {
        snprintf(d, sizeof d, "%s/%s", G.roots[r], folder);
        ph_scan_dir(d, 0);
    }
    qsort(ph_list, (size_t)ph_n, PATH_LEN, ph_cmp);
    if (ph_album && ph_n) {
        ph_mt = calloc((size_t)ph_n, sizeof *ph_mt);
        ph_gsys = calloc((size_t)ph_n, sizeof *ph_gsys);
        ph_gpath = calloc((size_t)ph_n, sizeof *ph_gpath);
        int *ord = malloc(sizeof(int) * (size_t)ph_n);
        char (*tmp)[PATH_LEN] = malloc((size_t)ph_n * PATH_LEN);
        if (ph_mt && ord && tmp) {
            for (int i = 0; i < ph_n; i++) {
                struct stat st;
                ph_mt[i] = stat(ph_list[i], &st) == 0 ? st.st_mtime : 0;
                ord[i] = i;
            }
            ph_sort_mt = ph_mt;
            qsort(ord, (size_t)ph_n, sizeof *ord, ph_cmp_new);
            time_t *mt2 = malloc(sizeof *mt2 * (size_t)ph_n);
            for (int i = 0; i < ph_n; i++) { memcpy(tmp[i], ph_list[ord[i]], PATH_LEN); if (mt2) mt2[i] = ph_mt[ord[i]]; }
            memcpy(ph_list, tmp, (size_t)ph_n * PATH_LEN);
            if (mt2) { free(ph_mt); ph_mt = mt2; }
        }
        free(ord);
        free(tmp);
        shot_match_games();
    }
    ph_scanned = 1;
    ph_thumb_next = 0;
    free(ph_order);
    ph_order = NULL;
}

/* the small picture's path: <folder>/.thumbs/<name>.jpg */
static void ph_thumb_path(const char *src, char *out, size_t n) {
    const char *slash = strrchr(src, '/');
    if (!slash) { snprintf(out, n, "%s", src); return; }
    snprintf(out, n, "%.*s/.thumbs/%s.jpg", (int)(slash - src), src, slash + 1);
}

/* one small picture at a time, in the background */
static void ph_thumb_work(void) {
    if (ph_thumb_pid > 0) {
        if (!pf_done(ph_thumb_pid, NULL)) return;
        ph_thumb_pid = 0;
    }
    for (; ph_thumb_next < ph_n; ph_thumb_next++) {
        char t[PATH_LEN + 16];
        ph_thumb_path(ph_list[ph_thumb_next], t, sizeof t);
        if (file_exists(t)) continue;
        char dir[PATH_LEN + 16];
        snprintf(dir, sizeof dir, "%s", t);
        char *sl = strrchr(dir, '/');
        if (sl) { *sl = 0; pf_mkdir(dir); }
        const char *src = ph_list[ph_thumb_next++];
        char *argv[] = {"ffmpeg", "-nostdin", "-loglevel", "quiet", "-y", "-i", (char *)src,
                        "-vf", "scale=320:240:force_original_aspect_ratio=increase:flags=bilinear,crop=320:240",
                        "-frames:v", "1", "-q:v", "5", t, NULL};
        pf_pid pid = pf_spawn(argv, PF_QUIET | PF_NO_INPUT | PF_LOW_PRIORITY);
        ph_thumb_pid = pid > 0 ? pid : 0;
        return;
    }
}

static void ph_cache_clear(void) {
    for (int i = 0; i < PH_CACHE; i++) {
        if (ph_cache[i].t && ph_cache_gen == ren_gen) SDL_DestroyTexture(ph_cache[i].t);
        ph_cache[i].t = NULL;
        ph_cache[i].path[0] = 0;
    }
}

/* a picture as a texture; big ones are made screen-sized first */
static SDL_Texture *ph_tex(const char *path, int *w, int *h) {
    if (ph_cache_gen != ren_gen) { for (int i = 0; i < PH_CACHE; i++) { ph_cache[i].t = NULL; ph_cache[i].path[0] = 0; } ph_cache_gen = ren_gen; }
    int old = 0;
    for (int i = 0; i < PH_CACHE; i++) {
        if (ph_cache[i].t && !strcmp(ph_cache[i].path, path)) {
            ph_cache[i].used = SDL_GetTicks();
            *w = ph_cache[i].w; *h = ph_cache[i].h;
            return ph_cache[i].t;
        }
        if (!ph_cache[i].t) old = i;
        else if (ph_cache[old].t && ph_cache[i].used < ph_cache[old].used) old = i;
    }
    SDL_Surface *s = IMG_Load(path);
    if (!s) return NULL;
    /* keep textures modest: twice the screen at most */
    int maxw = (int)(LCD_W * ui_scale * 1.6), maxh = (int)(SCREEN_H * ui_scale * 1.6);
    if (s->w > maxw || s->h > maxh) {
        double k = fmin((double)maxw / s->w, (double)maxh / s->h);
        SDL_Surface *c = SDL_ConvertSurfaceFormat(s, SDL_PIXELFORMAT_ARGB8888, 0);
        SDL_Surface *sm = c ? SDL_CreateRGBSurfaceWithFormat(0, (int)(s->w * k), (int)(s->h * k), 32, SDL_PIXELFORMAT_ARGB8888) : NULL;
        if (sm) { SDL_SetSurfaceBlendMode(c, SDL_BLENDMODE_NONE); SDL_BlitScaled(c, NULL, sm, NULL); SDL_FreeSurface(s); s = sm; }
        if (c) SDL_FreeSurface(c);
    }
    SDL_Texture *t = SDL_CreateTextureFromSurface(G.ren, s);
    int tw = s->w, th = s->h;
    SDL_FreeSurface(s);
    if (!t) return NULL;
    if (ph_cache[old].t) SDL_DestroyTexture(ph_cache[old].t);
    ph_cache[old] = (PhTex){"", t, tw, th, SDL_GetTicks()};
    snprintf(ph_cache[old].path, sizeof ph_cache[old].path, "%s", path);
    *w = tw; *h = th;
    return t;
}

static SDL_Texture *ph_thumb_tex(int i) {
    char t[PATH_LEN + 16];
    ph_thumb_path(ph_list[i], t, sizeof t);
    if (!file_exists(t)) return NULL;
    int w, h;
    return ph_tex(t, &w, &h);
}

static void photos_open_album(int album) {
    if (album != ph_album) { shot_free_games(); ph_n = 0; ph_sel = ph_top = 0; ph_cache_clear(); }
    ph_album = album;
    ph_del_armed = -1;
    ph_scan();
    ph_ret = G.screen == SCR_POWER ? SCR_HOME : G.screen;
    G.screen = SCR_PHOTOS;
    ph_view = -1;
    ph_frame = 0;
    if (ph_sel >= ph_n) ph_sel = 0;
}
static void photos_open(void) { photos_open_album(0); }

/* how many screenshots there are (the home screen's tile shows when > 0);
   counted at most every 5 seconds */
static int shots_count(void) {
    static int n = -1;
    static Uint32 at;
    if (n >= 0 && SDL_GetTicks() - at < 5000) return n;
    at = SDL_GetTicks();
    n = 0;
    for (int r = -1; r < G.nroots; r++) {
        char d[PATH_LEN];
        snprintf(d, sizeof d, "%s/screenshots", r < 0 ? G.roms_dir : G.roots[r]);
        DIR *dd = opendir(d);
        if (!dd) continue;
        struct dirent *e;
        while ((e = readdir(dd))) if (e->d_name[0] != '.' && ph_ext(e->d_name)) n++;
        closedir(dd);
    }
    return n;
}

static int ph_interval(void) {
    int s = pref_int("ember/frame_secs", 10);
    return s >= 3 && s <= 3600 ? s : 10;
}

static int ph_frame_pick(void) {
    if (!ph_n) return -1;
    if (!pref_int("ember/frame_shuffle", 1)) return (ph_frame_cur + 1) % ph_n;
    if (!ph_order) {
        ph_order = malloc(sizeof(int) * (size_t)ph_n);
        if (!ph_order) return (ph_frame_cur + 1) % ph_n;
        for (int i = 0; i < ph_n; i++) ph_order[i] = i;
        ph_order_pos = ph_n;
    }
    if (ph_order_pos >= ph_n) {                /* a new round, in a new order */
        for (int i = ph_n - 1; i > 0; i--) { int j = rand() % (i + 1), x = ph_order[i]; ph_order[i] = ph_order[j]; ph_order[j] = x; }
        ph_order_pos = 0;
    }
    return ph_order[ph_order_pos++];
}

static void ph_frame_start(int from) {
    if (!ph_n) { toast(ph_album ? "No screenshots yet: SELECT + X in a game takes one" : "Add photos first: the companion app's Photos page, or a photos folder on the card"); return; }
    ph_frame = 1;
    ph_frame_prev = -1;
    ph_frame_cur = from >= 0 ? from : ph_frame_pick();
    ph_frame_t0 = boot_now();
    ph_frame_next = ph_frame_t0 + ph_interval();
}

/* every frame while the photo frame runs */
static void ph_frame_tick(void) {
    if (!ph_frame || !ph_n) return;
    if (boot_now() >= ph_frame_next) {
        ph_frame_prev = ph_frame_cur;
        ph_frame_cur = ph_frame_pick();
        ph_frame_t0 = boot_now();
        ph_frame_next = ph_frame_t0 + ph_interval();
    }
}

/* the whole picture on the screen; zoom > 1 fills more of it */
static void ph_draw_fit(SDL_Texture *t, int tw, int th, double zoom, double pan, Uint8 alpha, int fill_screen) {
    double k = fill_screen ? fmax((double)SCREEN_W / tw, (double)SCREEN_H / th) : fmin((double)SCREEN_W / tw, (double)SCREEN_H / th);
    k *= zoom;
    int w = (int)(tw * k), h = (int)(th * k);
    SDL_Rect r = {(SCREEN_W - w) / 2 + (int)(pan * (w - SCREEN_W) / 2), (SCREEN_H - h) / 2, w, h};
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaMod(t, alpha);
    SDL_RenderCopy(G.ren, t, NULL, &r);
    SDL_SetTextureAlphaMod(t, 255);
}

static void ph_name(int i, char *b, size_t n) {
    const char *s = strrchr(ph_list[i], '/');
    snprintf(b, n, "%s", s ? s + 1 : ph_list[i]);
    char *d = strrchr(b, '.');
    if (d) *d = 0;
}

/* "Super Mario World  -  SNES  -  Dec 15 21:30" */
static void shot_caption(int i, char *b, size_t n) {
    char game[256], when[48] = "";
    if (ph_gpath && ph_gpath[i]) {
        const char *s = strrchr(ph_gpath[i], '/');
        make_label(s ? s + 1 : ph_gpath[i], game, sizeof game);
    } else shot_game_base(ph_list[i], game, sizeof game);
    if (ph_mt && ph_mt[i] > 0) {
        struct tm tm;
        localtime_r(&ph_mt[i], &tm);
        char hm[16];
        clk_fmt_hm(tm.tm_hour, tm.tm_min, hm, sizeof hm);
        char d[24];
        strftime(d, sizeof d, "%b %-d", &tm);
        snprintf(when, sizeof when, "%s %s", d, hm);
    }
    if (ph_gsys && ph_gsys[i] >= 0) snprintf(b, n, "%s  -  %s  -  %s", game, G.systems[ph_gsys[i]].name, when);
    else snprintf(b, n, "%s%s%s", game, when[0] ? "  -  " : "", when);
}

static void draw_ph_frame(void) {
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 255});
    double t = boot_now() - ph_frame_t0, iv = ph_interval();
    int fill_mode = pref_int("ember/frame_fill", 1);
    /* slow zoom: 1.00 -> 1.08 over the photo's time, panning one way or the other */
    double pan = (ph_frame_cur % 2 ? 1 : -1) * 0.5 * (t / iv);
    int w, h;
    if (ph_frame_prev >= 0 && t < 1.0) {
        SDL_Texture *p = ph_tex(ph_list[ph_frame_prev], &w, &h);
        if (p) ph_draw_fit(p, w, h, 1.08, (ph_frame_prev % 2 ? 1 : -1) * 0.5, 255, fill_mode);
    }
    SDL_Texture *c = ph_frame_cur >= 0 ? ph_tex(ph_list[ph_frame_cur], &w, &h) : NULL;
    if (c) ph_draw_fit(c, w, h, 1.0 + 0.08 * fmin(t / iv, 1.0), fill_mode ? pan : 0, t < 1.0 && ph_frame_prev >= 0 ? (Uint8)(255 * t) : 255, fill_mode);
    if (pref_int("ember/frame_clock", 1)) {
        time_t now = time(NULL);
        struct tm tm;
        localtime_r(&now, &tm);
        char hm[16], date[48];
        clk_fmt_hm(tm.tm_hour, tm.tm_min, hm, sizeof hm);
        strftime(date, sizeof date, "%A, %B %-d", &tm);
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
        fill_round(18, SCREEN_H - 136, 330, 118, 16, (Col){0, 0, 0, 110});
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
        draw_text(G.f_big, hm, 34, SCREEN_H - 140, (Col){255, 255, 255, 255}, 0, 300);
        draw_text(G.f_med, date, 36, SCREEN_H - 54, (Col){230, 230, 230, 255}, 0, 300);
    }
}

static void draw_ph_view(void) {
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 255});
    int w, h;
    SDL_Texture *t = ph_tex(ph_list[ph_view], &w, &h);
    if (t) ph_draw_fit(t, w, h, 1.0, 0, 255, 0);
    else draw_text(G.f_med, "This picture could not be opened", SCREEN_W / 2, SCREEN_H / 2 - 12, C_DIM, 1, 0);
    char n[PATH_LEN], line[PATH_LEN + 96];
    ph_name(ph_view, n, sizeof n);
    snprintf(line, sizeof line, "%s   %d / %d", n, ph_view + 1, ph_n);
    if (ph_album) shot_caption(ph_view, line, sizeof line);
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, SCREEN_H - (ph_album ? 64 : 34), SCREEN_W, ph_album ? 64 : 34, (Col){0, 0, 0, 150});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    /* Screenshots: the game and when on a line of their own, the buttons below */
    draw_text(G.f_small, line, 16, SCREEN_H - (ph_album ? 60 : 30), (Col){230, 230, 230, 255}, 0, ph_album ? SCREEN_W - 32 : SCREEN_W / 2);
    const char *foot = "LEFT/RIGHT  photo     START  photo frame from here     B  back";
    if (ph_album)
        foot = ph_del_armed == ph_view ? "X  again to delete it     B  keep it"
             : ph_gsys && ph_gsys[ph_view] >= 0 ? "A  play     Y  game's picture     X  delete     B  back"
             : "X  delete     B  back";
    draw_text(G.f_small, foot, SCREEN_W - 16, SCREEN_H - 30, (Col){200, 200, 200, 255}, 2, ph_album ? SCREEN_W - 32 : SCREEN_W / 2 - 30);
}

static void draw_photos(void) {
    if (ph_frame) { draw_ph_frame(); return; }
    if (ph_view >= 0 && ph_view < ph_n) { draw_ph_view(); return; }
    char t[64];
    snprintf(t, sizeof t, "%s  (%d)", tr(ph_album ? "Screenshots" : "Photos"), ph_n);
    draw_header(t);
    if (!ph_n && ph_album) {
        draw_text(G.f_med, "No screenshots yet", SCREEN_W / 2, 150, C_TEXT, 1, 0);
        draw_text(G.f_small, "In a game, SELECT + X takes one. They are kept in the screenshots folder on the games card.", SCREEN_W / 2, 196, C_DIM, 1, SCREEN_W - 60);
        draw_footer("B  back");
        return;
    }
    if (!ph_n) {
        draw_text(G.f_med, "No photos yet", SCREEN_W / 2, 150, C_TEXT, 1, 0);
        draw_text(G.f_small, "Add them from your phone or computer: the companion app's Photos page.", SCREEN_W / 2, 196, C_DIM, 1, SCREEN_W - 60);
        draw_text(G.f_small, "Or copy them to the photos folder on the games card.", SCREEN_W / 2, 224, C_DIM, 1, SCREEN_W - 60);
        draw_footer("B  back");
        return;
    }
    int gap = 8, cw = (SCREEN_W - 24 - gap * (PH_COLS - 1)) / PH_COLS, ch = cw * 3 / 4;
    int rows = (SCREEN_H - 56 - 40) / (ch + gap);
    if (rows < 1) rows = 1;
    int row = ph_sel / PH_COLS;
    if (row < ph_top) ph_top = row;
    if (row >= ph_top + rows) ph_top = row - rows + 1;
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < PH_COLS; c++) {
            int i = (ph_top + r) * PH_COLS + c;
            if (i >= ph_n) break;
            int x = 12 + c * (cw + gap), y = 54 + r * (ch + gap), sel = i == ph_sel;
            hot_add(x, y, cw, ch, i, ph_sel, A_RIGHT, A_LEFT, 1);
            if (sel) fill_round(x - 4, y - 4, cw + 8, ch + 8, 12, C_ACCENT);
            fill_round(x, y, cw, ch, 8, C_PANEL);
            SDL_Texture *tx = ph_thumb_tex(i);
            if (tx) { SDL_Rect rr = {x, y, cw, ch}; SDL_RenderCopy(G.ren, tx, NULL, &rr); }
            else draw_text(G.f_small, "...", x + cw / 2, y + ch / 2 - 10, C_DIM, 1, 0);
        }
    if (ph_album && ph_sel < ph_n) {
        char cap[PATH_LEN];
        shot_caption(ph_sel, cap, sizeof cap);
        draw_text(G.f_small, cap, SCREEN_W / 2, SCREEN_H - 62, C_DIM, 1, SCREEN_W - 40);
    }
    char foot[200];
    static const char *names[2] = {"fit", "fill"};
    if (ph_album) {
        draw_footer("A  view     START  slideshow     B  back");
        return;
    }
    snprintf(foot, sizeof foot, "A  view     START  photo frame     Y  every %ds     X  shuffle %s     SELECT  %s     B  back",
             ph_interval(), pref_int("ember/frame_shuffle", 1) ? "on" : "off", names[pref_int("ember/frame_fill", 1) ? 1 : 0]);
    draw_footer(foot);
}

/* copy a file (the screenshot to the game's picture) */
static int shot_copy(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return 0;
    char tmp[PATH_LEN + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", dst);
    FILE *out = fopen(tmp, "wb");
    if (!out) { fclose(in); return 0; }
    char buf[65536];
    size_t r;
    int ok = 1;
    while ((r = fread(buf, 1, sizeof buf, in)) > 0) if (fwrite(buf, 1, r, out) != r) { ok = 0; break; }
    fclose(in);
    if (fclose(out) != 0) ok = 0;
    if (ok) ok = rename(tmp, dst) == 0;
    if (!ok) remove(tmp);
    return ok;
}

static void shot_delete(int i) {
    char th[PATH_LEN + 16];
    ph_thumb_path(ph_list[i], th, sizeof th);
    if (remove(ph_list[i]) != 0) { toast("It could not be deleted"); return; }
    remove(th);
    free(ph_gpath ? ph_gpath[i] : NULL);
    for (int k = i; k < ph_n - 1; k++) {
        memcpy(ph_list[k], ph_list[k + 1], PATH_LEN);
        if (ph_gpath) ph_gpath[k] = ph_gpath[k + 1];
        if (ph_gsys) ph_gsys[k] = ph_gsys[k + 1];
        if (ph_mt) ph_mt[k] = ph_mt[k + 1];
    }
    ph_n--;
    if (ph_gpath && ph_n >= 0) ph_gpath[ph_n] = NULL;
    ph_cache_clear();
    toast("Screenshot deleted");
}

/* the screenshot becomes the game's picture in the lists: DATA/boxart/<console>/<game>.png */
static void shot_set_art(int i) {
    if (!ph_gsys || ph_gsys[i] < 0 || !ph_gpath[i]) return;
    const System *sy = &G.systems[ph_gsys[i]];
    char name[256], d[PATH_LEN + 64], p[PATH_LEN + 600];
    const char *s = strrchr(ph_gpath[i], '/');
    snprintf(name, sizeof name, "%s", s ? s + 1 : ph_gpath[i]);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    pf_mkdir(G.art_dir);
    snprintf(d, sizeof d, "%s/%s", G.art_dir, sy->id);
    pf_mkdir(d);
    snprintf(p, sizeof p, "%s/%s.png", d, name);
    if (!shot_copy(ph_list[i], p)) { toast("The picture could not be saved"); return; }
    snprintf(p, sizeof p, "%s/%s.jpg", d, name);
    remove(p);                           /* an older picture of another kind */
    art_clear();
    G.art_for[0] = 0;
    MEnt *m = media_get(ph_gsys[i], ph_gpath[i]);
    toast(m && (m->f[MF_IMAGE] || m->f[MF_THUMB]) ? "Saved, but this game's downloaded box art still shows first. Delete that art from the game's menu to see this one."
                                                  : "Now this game's picture in the lists");
}

/* Screenshots, one on the screen: 1 when the button was used */
static int shot_view_input(enum Action a) {
    if (a == A_X) {
        if (ph_del_armed == ph_view) {
            ph_del_armed = -1;
            shot_delete(ph_view);
            if (!ph_n) { ph_view = -1; ph_sel = 0; }
            else if (ph_view >= ph_n) ph_view = ph_n - 1;
        } else ph_del_armed = ph_view;
        return 1;
    }
    if (ph_del_armed >= 0) {             /* anything else keeps it */
        ph_del_armed = -1;
        if (a == A_BACK) return 1;
    }
    int has_game = ph_gsys && ph_gsys[ph_view] >= 0 && ph_gpath[ph_view];
    if (a == A_OK && has_game) {
        char rom[PATH_LEN];
        snprintf(rom, sizeof rom, "%s", ph_gpath[ph_view]);
        int sys = ph_gsys[ph_view];
        ph_sel = ph_view;
        ph_view = -1;
        launch(sys, rom);
        return 1;
    }
    if (a == A_Y && has_game) { shot_set_art(ph_view); return 1; }
    return 0;
}

static void photos_input(enum Action a) {
    if (ph_frame) {
        /* the frame: left/right go through the photos, Y the clock, anything else stops it */
        if (a == A_LEFT || a == A_RIGHT) {
            ph_frame_prev = -1;
            ph_frame_cur = (ph_frame_cur + ph_n + (a == A_RIGHT ? 1 : -1)) % ph_n;
            ph_frame_t0 = boot_now();
            ph_frame_next = ph_frame_t0 + ph_interval();
        } else if (a == A_Y) pref_set_int("ember/frame_clock", !pref_int("ember/frame_clock", 1));
        else { ph_frame = 0; frame_night_check(0); }
        return;
    }
    if (ph_view >= 0 && ph_album && shot_view_input(a)) return;
    if (ph_view >= 0) {
        if (a == A_BACK) { ph_sel = ph_view; ph_view = -1; }
        if (a == A_LEFT || a == A_UP) ph_view = (ph_view + ph_n - 1) % ph_n;
        if (a == A_RIGHT || a == A_DOWN) ph_view = (ph_view + 1) % ph_n;
        if (a == A_MENU) { int v = ph_view; ph_view = -1; ph_frame_start(v); }
        return;
    }
    if (a == A_BACK) { G.screen = ph_ret; ph_cache_clear(); return; }
    if (a == A_MENU) { ph_frame_start(-1); return; }
    if (ph_album && (a == A_Y || a == A_X || a == A_CANCEL)) return;    /* the frame's settings live in Photos */
    if (a == A_Y) {
        int s = ph_interval(), k = 0;
        for (int i = 0; i < PH_NINT; i++) if (PH_INTERVALS[i] == s) k = (i + 1) % PH_NINT;
        pref_set_int("ember/frame_secs", PH_INTERVALS[k]);
        return;
    }
    if (a == A_X) { pref_set_int("ember/frame_shuffle", !pref_int("ember/frame_shuffle", 1)); return; }
    if (a == A_CANCEL) { pref_set_int("ember/frame_fill", !pref_int("ember/frame_fill", 1)); return; }
    if (!ph_n) return;
    if (a == A_LEFT) ph_sel = ph_sel > 0 ? ph_sel - 1 : ph_n - 1;
    if (a == A_RIGHT) ph_sel = (ph_sel + 1) % ph_n;
    if (a == A_UP && ph_sel >= PH_COLS) ph_sel -= PH_COLS;
    if (a == A_DOWN && ph_sel + PH_COLS < ph_n) ph_sel += PH_COLS;
    if (a == A_PGUP) ph_sel = ph_sel >= PH_COLS * 3 ? ph_sel - PH_COLS * 3 : 0;
    if (a == A_PGDN) ph_sel = ph_sel + PH_COLS * 3 < ph_n ? ph_sel + PH_COLS * 3 : ph_n - 1;
    if (a == A_OK) ph_view = ph_sel;
}

/* every half second: small pictures, new photos from the companion app */
static void photos_tick(void) {
    /* the Screenshots tile comes with the first one, and goes with the last */
    static int had = -1;
    int has = shots_count() > 0;
    if (had >= 0 && has != had && G.screen != SCR_PHOTOS) build_tiles();
    had = has;
    if (G.screen != SCR_PHOTOS) return;
    ph_thumb_work();
    static double next_scan;
    /* Screenshots: matching games scans every console, so only when the
       folder changed (a new one from the companion app, or one deleted there) */
    if (ph_album && boot_now() >= next_scan && shots_count() == ph_n) next_scan = boot_now() + 10;
    if (boot_now() >= next_scan && !ph_frame && ph_view < 0) {
        int before = ph_n;
        char keep[PATH_LEN] = "";
        if (ph_sel < ph_n) snprintf(keep, sizeof keep, "%s", ph_list[ph_sel]);
        ph_scan();
        for (int i = 0; i < ph_n && keep[0]; i++) if (!strcmp(ph_list[i], keep)) ph_sel = i;
        if (ph_sel >= ph_n) ph_sel = ph_n ? ph_n - 1 : 0;
        (void)before;
        next_scan = boot_now() + 10;
    }
}
