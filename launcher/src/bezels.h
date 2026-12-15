/* ---------- Bezels: the picture round the game ----------
   Settings > Display > Bezels sets the default, X on a game > Bezel sets one
   game (A there: every game of that console):
     Off          the game alone, black round it
     Theme frame  a frame in the theme's colours (the old "Borders")
     Artwork      the game's own picture, else its console's, else the theme
                  frame. Pictures: DATA/bezels/<console>/<game file name>.png
                  and DATA/bezels/<console>.png, from The Bezel Project
                  (Settings > Display > Download bezels, ember-scrape bezels)
                  or anyone's own 16:9 PNGs with a see-through hole.
   Kept: gopt "bezel" (this game), DATA/ember/bezel/<console> (the console),
   DATA/ember/border (the default; 0/1 were the old Borders off/on).

   RetroArch draws them: the game goes in a fixed rectangle (custom viewport)
   and an overlay the size of the screen goes over it. Only where the screen
   has room: a picture whose hole would take (nearly) the whole width shows
   nothing of itself, so the game is shown as usual instead (4:3 screens like
   the RG28XX/RG35XX with 4:3 consoles, the square CubeXX, a GBA on a 3:2
   screen). Not in a window on computers (its size isn't known in advance)
   nor with Picture size > Stretch. */
enum { BZ_OFF, BZ_THEME, BZ_ART, BZ_N };
static const char *BZ_NAMES[BZ_N] = {"Off", "Theme frame", "Artwork"};

static int bezel_default(void) { int m = pref_int("ember/border", 0); return m >= 0 && m < BZ_N ? m : BZ_OFF; }

static int bezel_sys_mode(const System *s) {
    char name[80];
    snprintf(name, sizeof name, "ember/bezel/%s", s->id);
    int m = pref_int(name, -1);
    return m >= 0 && m < BZ_N ? m : -1;
}
static void bezel_sys_set(const System *s, int m) {
    char name[80];
    snprintf(name, sizeof name, "ember/bezel/%s", s->id);
    if (m >= 0) { pref_set_int(name, m); return; }
    char p[PATH_LEN + 96];
    snprintf(p, sizeof p, "%s/%s", G.data_dir, name);
    unlink(p);
    pref_cache_clear();
}

/* what this game gets: its own choice, else its console's, else the default */
static int bezel_mode(int sys, const char *rom) {
    int m = rom ? gopt_int(rom, "bezel", -1) : -1;
    if (m >= 0 && m < BZ_N) return m;
    if (sys >= 0 && sys < G.nsys && (m = bezel_sys_mode(&G.systems[sys])) >= 0) return m;
    return bezel_default();
}

/* the picture for this game: its own, else its console's ("" if none) */
static int bezel_art(const System *s, const char *rom, char *out, size_t n) {
    char label[PATH_LEN];
    const char *b = rom ? strrchr(rom, '/') : NULL;
#ifdef _WIN32
    const char *b2 = rom ? strrchr(rom, '\\') : NULL;
    if (b2 > b) b = b2;
#endif
    snprintf(label, sizeof label, "%s", b ? b + 1 : rom ? rom : "");
    char *dot = strrchr(label, '.');
    if (dot && dot != label) *dot = 0;
    if (label[0]) {
        snprintf(out, n, "%s/bezels/%s/%s.png", G.data_dir, s->id, label);
        if (file_exists(out)) return 1;
    }
    snprintf(out, n, "%s/bezels/%s.png", G.data_dir, s->id);
    if (file_exists(out)) return 1;
    out[0] = 0;
    return 0;
}

/* the see-through hole: from the middle out, along the middle row and column */
static int bezel_hole(SDL_Surface *s, SDL_Rect *h) {
    const Uint8 *px = s->pixels;
    int w = s->w, ht = s->h, cx = w / 2, cy = ht / 2;
#define BZ_A(x, y) px[(size_t)(y) * s->pitch + (size_t)(x) * 4 + 3]
    if (BZ_A(cx, cy) >= 128) return 0;
    int l = cx, r = cx, t = cy, b = cy;
    while (l > 0 && BZ_A(l - 1, cy) < 128) l--;
    while (r < w - 1 && BZ_A(r + 1, cy) < 128) r++;
    while (t > 0 && BZ_A(cx, t - 1) < 128) t--;
    while (b < ht - 1 && BZ_A(cx, b + 1) < 128) b++;
#undef BZ_A
    h->x = l; h->y = t; h->w = r - l + 1; h->h = b - t + 1;
    return h->w >= w / 5 && h->h >= ht / 5;
}

/* src (RGBA32) scaled into dst (RGBA32) at (dx, dy) size dw x dh, cut to dst:
   averaged when smaller (the 1920x1080 pictures on a 480-line screen),
   smooth when bigger */
static void bezel_scale(SDL_Surface *src, SDL_Surface *dst, int dx, int dy, int dw, int dh) {
    const Uint8 *sp = src->pixels;
    Uint8 *dp = dst->pixels;
    double fx = (double)src->w / dw, fy = (double)src->h / dh;
    for (int y = dy < 0 ? 0 : dy; y < dst->h && y < dy + dh; y++) {
        double sy0 = (y - dy) * fy, sy1 = sy0 + fy;
        for (int x = dx < 0 ? 0 : dx; x < dst->w && x < dx + dw; x++) {
            double sx0 = (x - dx) * fx, sx1 = sx0 + fx;
            double acc[4] = {0, 0, 0, 0}, wt = 0;
            if (fx > 1 || fy > 1) {                         /* box: every source pixel under this one */
                for (int yy = (int)sy0; yy < (int)ceil(sy1) && yy < src->h; yy++) {
                    double wy = fmin(sy1, yy + 1) - fmax(sy0, yy);
                    for (int xx = (int)sx0; xx < (int)ceil(sx1) && xx < src->w; xx++) {
                        double k = wy * (fmin(sx1, xx + 1) - fmax(sx0, xx));
                        const Uint8 *p = sp + (size_t)yy * src->pitch + (size_t)xx * 4;
                        double a = p[3] * k;                 /* colours weighted by alpha */
                        acc[0] += p[0] * a; acc[1] += p[1] * a; acc[2] += p[2] * a; acc[3] += a; wt += k;
                    }
                }
            } else {                                        /* bilinear */
                double sx = sx0 + fx / 2 - 0.5, sy = sy0 + fy / 2 - 0.5;
                int x0 = (int)floor(sx), y0 = (int)floor(sy);
                double ax = sx - x0, ay = sy - y0;
                for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
                    int xx = SDL_clamp(x0 + i, 0, src->w - 1), yy = SDL_clamp(y0 + j, 0, src->h - 1);
                    double k = (i ? ax : 1 - ax) * (j ? ay : 1 - ay);
                    const Uint8 *p = sp + (size_t)yy * src->pitch + (size_t)xx * 4;
                    double a = p[3] * k;
                    acc[0] += p[0] * a; acc[1] += p[1] * a; acc[2] += p[2] * a; acc[3] += a; wt += k;
                }
            }
            Uint8 *q = dp + (size_t)y * dst->pitch + (size_t)x * 4;
            if (acc[3] > 0) for (int c = 0; c < 3; c++) q[c] = (Uint8)SDL_min(255.0, acc[c] / acc[3] + 0.5);
            else q[0] = q[1] = q[2] = 0;
            q[3] = wt > 0 ? (Uint8)SDL_min(255.0, acc[3] / wt + 0.5) : 0;
        }
    }
}

/* the artwork for a sw x sh screen: the picture as tall as the screen, in
   the middle (its sides cut off on narrow screens, black beside it on very
   wide ones); the game goes in its hole. NULL when there's no room for it */
static SDL_Surface *bezel_compose_art(const char *png, int sw, int sh, SDL_Rect *game) {
    SDL_Surface *raw = IMG_Load(png);
    if (!raw) return NULL;
    SDL_Surface *art = SDL_ConvertSurfaceFormat(raw, SDL_PIXELFORMAT_RGBA32, 0);   /* (palette and colour-key pictures too) */
    SDL_FreeSurface(raw);
    if (!art) return NULL;
    SDL_Rect h;
    SDL_Surface *out = NULL;
    if (SDL_LockSurface(art) == 0) {
        if (bezel_hole(art, &h)) {
            double k = (double)sh / art->h;
            int aw = (int)lround(art->w * k), ox = (sw - aw) / 2;
            game->x = ox + (int)lround(h.x * k); game->y = (int)lround(h.y * k);
            game->w = (int)lround(h.w * k);      game->h = (int)lround(h.h * k);
            /* room for it: some of the picture shows on both sides */
            if (game->x >= 0 && game->x + game->w <= sw && sw - game->w >= sw * 8 / 100 &&
                (out = SDL_CreateRGBSurfaceWithFormat(0, sw, sh, 32, SDL_PIXELFORMAT_RGBA32))) {
                SDL_FillRect(out, NULL, SDL_MapRGBA(out->format, 0, 0, 0, 255));
                if (SDL_LockSurface(out) == 0) {
                    bezel_scale(art, out, ox, 0, aw, sh);
                    SDL_UnlockSurface(out);
                }
            }
        }
        SDL_UnlockSurface(art);
    }
    SDL_FreeSurface(art);
    return out;
}

/* the theme frame for a sw x sh screen: the game at a whole-number size
   (a TV-shaped console: 4:3 as tall as the screen), a thin accent frame, the
   theme's wallpaper or colour round it. NULL when the game fills the screen */
static SDL_Surface *bezel_compose_theme(const System *s, int sw, int sh, SDL_Rect *game) {
    int w, h, tv;
    native_size(s->id, &w, &h, &tv);
    if (tv) {                                          /* 4:3, as big as fits */
        if (sh * 4 / 3 <= sw) { game->h = sh; game->w = sh * 4 / 3; }
        else { game->w = sw; game->h = sw * 3 / 4; }
    }
    else {
        int k = sw / w < sh / h ? sw / w : sh / h;
        if (k < 1) k = 1;
        game->w = w * k; game->h = h * k;
    }
    if (game->w >= sw * 96 / 100 && game->h >= sh * 96 / 100) return NULL;   /* fills the screen: nothing to frame */
    if (game->w > sw || game->h > sh) return NULL;
    game->x = (sw - game->w) / 2; game->y = (sh - game->h) / 2;
    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, sw, sh, 32, SDL_PIXELFORMAT_RGBA32);
    if (!sf) return NULL;
    const Theme *t = &THEMES[theme_sel];
    SDL_FillRect(sf, NULL, SDL_MapRGBA(sf->format, t->bg.r, t->bg.g, t->bg.b, 255));
    if (t->wall[0]) {
        SDL_Surface *wp = IMG_Load(t->wall);
        if (wp) {
            SDL_Surface *cv = SDL_ConvertSurface(wp, sf->format, 0);
            if (cv) { SDL_BlitScaled(cv, NULL, sf, NULL); SDL_FreeSurface(cv); }
            SDL_FreeSurface(wp);
        }
    }
    int b = sh >= 720 ? sh / 120 : 4;                  /* the frame grows with the screen */
    SDL_Rect fr = {game->x - b, game->y - b, game->w + 2 * b, game->h + 2 * b};
    SDL_FillRect(sf, &fr, SDL_MapRGBA(sf->format, t->accent.r, t->accent.g, t->accent.b, 255));
    SDL_Rect fi = {game->x - b / 2, game->y - b / 2, game->w + b, game->h + b};
    SDL_FillRect(sf, &fi, SDL_MapRGBA(sf->format, t->panel.r, t->panel.g, t->panel.b, 255));
    SDL_FillRect(sf, game, SDL_MapRGBA(sf->format, 0, 0, 0, 0));
    return sf;
}

/* the picture for this game and screen, by its bezel mode (artwork falls back
   to the theme frame). NULL: none, show the game as usual */
static SDL_Surface *bezel_compose(int sys, const char *rom, int sw, int sh, SDL_Rect *game) {
    if (sys < 0 || sys >= G.nsys || sw < 320 || sh < 240) return NULL;
    const System *s = &G.systems[sys];
    int m = bezel_mode(sys, rom);
    if (m == BZ_OFF) return NULL;
    char png[PATH_LEN];
    SDL_Surface *sf = NULL;
    if (m == BZ_ART && bezel_art(s, rom, png, sizeof png)) sf = bezel_compose_art(png, sw, sh, game);
    if (!sf) sf = bezel_compose_theme(s, sw, sh, game);
    return sf;
}

/* the screen RetroArch will fill, in pixels (0: unknown, so no bezel) */
static void bezel_screen(int *w, int *h) {
    *w = *h = 0;
#ifdef EMBER_DESKTOP
    if (G.windowed) return;                            /* a window: its size isn't known */
    static int cw, ch;                                 /* (the last one seen, if Ember's window is down) */
    if (G.ren && SDL_GetRendererOutputSize(G.ren, w, h) == 0 && *w > 0) { cw = *w; ch = *h; return; }
    if (cw) { *w = cw; *h = ch; return; }
    SDL_DisplayMode dm;
    if (SDL_GetDesktopDisplayMode(G.win ? SDL_GetWindowDisplayIndex(G.win) : 0, &dm) == 0) { *w = dm.w; *h = dm.h; }
#else
    if (hdmi_active()) tv_mode(w, h);                   /* the TV's mode, as the game will use it */
    else if (lcd_turn) return;                         /* RG28XX: RetroArch turns the picture; not tried yet */
    else if (lcd_pw > 0 && lcd_ph > 0) { *w = lcd_pw; *h = lcd_ph; }   /* the panel's own pixels (CubeXX: 720x720) */
    else { *w = LCD_W; *h = SCREEN_H; }
#endif
}

/* for RetroArch: the overlay (written beside its settings) and the game's
   place on the screen. 0: no bezel */
static int bezel_overlay(int sys, const char *rom, char *ovl, size_t n, SDL_Rect *game) {
    int sw, sh;
    bezel_screen(&sw, &sh);
    if (!sw || !sh) return 0;
    SDL_Surface *sf = bezel_compose(sys, rom, sw, sh, game);
    if (!sf) return 0;
    char png[PATH_LEN];
#ifdef EMBER_DESKTOP
    pf_mkdir(G.ra_config_dir);                         /* where RetroArch can read it (even in a Flatpak) */
    snprintf(png, sizeof png, "%s/ember-bezel.png", G.ra_config_dir);
    snprintf(ovl, n, "%s/ember-bezel.cfg", G.ra_config_dir);
#else
    snprintf(png, sizeof png, "/tmp/ember-bezel.png");
    snprintf(ovl, n, "/tmp/ember-bezel.cfg");
#endif
    int ok = IMG_SavePNG(sf, png) == 0;
    SDL_FreeSurface(sf);
    if (!ok) return 0;
    FILE *f = fopen(ovl, "w");
    if (!f) return 0;
    fprintf(f, "overlays = 1\noverlay0_overlay = \"%s\"\noverlay0_full_screen = true\noverlay0_descs = 0\n", png);
    fclose(f);
    return 1;
}

/* dev aid: EMBER_BEZEL_SHOT=out.png EMBER_BEZEL_GAME=<console id>:<game path>
   EMBER_BEZEL_SIZE=720x480 saves the picture a game would get, and exits */
static void bezel_shot(void) {
    const char *out = getenv("EMBER_BEZEL_SHOT"), *game = getenv("EMBER_BEZEL_GAME");
    if (!out || !game) return;
    int sw = 720, sh = 480, sys = -1;
    sscanf(env_or("EMBER_BEZEL_SIZE", "720x480"), "%dx%d", &sw, &sh);
    char id[32] = "";
    const char *colon = strchr(game, ':');
    snprintf(id, sizeof id, "%.*s", colon ? (int)(colon - game) : 0, game);
    for (int i = 0; i < G.nsys; i++) if (!strcmp(G.systems[i].id, id)) sys = i;
    SDL_Rect r = {0, 0, 0, 0};
    SDL_Surface *sf = bezel_compose(sys, colon ? colon + 1 : NULL, sw, sh, &r);
    printf("bezel %s: %s, game at %d,%d %dx%d\n", game, sf ? "yes" : "none", r.x, r.y, r.w, r.h);
    if (sf) { IMG_SavePNG(sf, out); SDL_FreeSurface(sf); }
    exit(0);
}
