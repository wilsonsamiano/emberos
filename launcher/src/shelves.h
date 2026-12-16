/* ---------- Shelves: the whole library as a bookcase ----------
 *
 * The "Shelves" tile on the Home screen opens a bookcase: one shelf under
 * another, each a row of game boxes standing on a wooden plank, with the
 * shelf's name above it. The idea is from box-art front ends that show games
 * like a shelf of real boxes (BoxShelf on Android, a "shelf" way of sorting
 * shown on YouTube): browse by shelf, not one long list.
 *
 * The shelves:
 *   Continue playing   the Recent list
 *   Favorites          games marked with Y
 *   your collections   one shelf each (DATA/ember/collections.txt, X > Collections
 *                      on a game puts it on one, or makes a new one)
 *   Most played        by play time
 *   every console      its first SH_SYS_CAP games (favourites first), then an
 *                      "All N games" end of the shelf that opens the full list
 *
 * Buttons: UP/DOWN shelf, LEFT/RIGHT game, L/R six games, A play, X the game's
 * menu, Y favourite, SELECT arrange, B back. Arranging: UP/DOWN carries the
 * shelf up or down the bookcase, A hides or shows it, B or SELECT done.
 * The order and hidden shelves are kept in DATA/ember/shelves.txt, one key a
 * line ("recent", "fav", "most", "coll:<name>", "sys:<id>"), "-" in front of
 * a hidden one. Shelves not in the file go where they are by default.
 *
 * My shelf (kidgames.h, KG_ME): once you have hand-picked games, each
 * console's shelf holds only those (consoles with none picked are left out),
 * so a big card isn't thousands of boxes. R2 switches between your picks and
 * every game (pref ember/shelves_all).
 *
 * Kid mode: only Favorites and the collections (the games picked for kids),
 * and no arranging (SELECT, X and Y are blocked there).
 *
 * Included into main.c after views.h (it uses its box drawing and covers).
 */

#define SH_MAX (4 + MAX_COLLS + MAX_SYSTEMS)
#define SH_SYS_CAP 40           /* games on a console's shelf, then "All N games" */
#define SH_LIST_CAP 300         /* games on any other shelf */
#define SH_TOP 52               /* where the bookcase starts */
#define SH_RH 152               /* one shelf: name, boxes, plank */
#define SH_BH 96                /* a box's height */
#define SH_GAP 12               /* between boxes */

enum { SK_RECENT, SK_FAV, SK_MOST, SK_COLL, SK_SYS };

typedef struct { char *path; char label[128]; short sys; signed char fav; } SGame;
typedef struct {
    char key[80];               /* in shelves.txt */
    int kind, sys;              /* SK_*, the console of SK_SYS */
    char coll[48];              /* the collection of SK_COLL */
    int hidden, loaded, n, total, sel;
    SGame *g;
    float scroll;               /* how far along the shelf it is slid (pixels) */
    Uint32 last;
} Shelf;

static Shelf shv[SH_MAX];
static int nshv, sh_cur, sh_arrange, sh_stale = 1;
static int sh_games_ret;        /* a console's full list was opened from a shelf: B comes back */
static float sh_vpos = -1;      /* the shelf at the top, gliding */
static Uint32 sh_vlast;

/* the consoles' shelves hold only My shelf's games */
static int sh_mine(void) { return !kid_on() && mine_count() > 0 && !pref_int("ember/shelves_all", 0); }

static void sh_order_path(char *b, size_t n) { snprintf(b, n, "%s/ember/shelves.txt", G.data_dir); }

static const char *sh_name(const Shelf *s) {
    switch (s->kind) {
    case SK_RECENT: return "Continue playing";
    case SK_FAV: return "Favorites";
    case SK_MOST: return "Most played";
    case SK_COLL: return s->coll;
    default: return sys_name(s->sys);
    }
}

/* about the shape of a console's boxes (width / height), so a shelf is laid
   out before its pictures load; the cover is fitted inside, standing */
static float sh_aspect(int sys) {
    static const char *wide = " snes sfc n64 satellaview sufami virtualboy ";
    static const char *square = " gb gbc gba psx ps1 dreamcast saturn segacd megacd pce pcecd tg16 tgcd gg ngp ngpc nds 3ds ws wsc pokemini 3do pcfx jaguar cdi ";
    static const char *tall = " psp ps2 gc wii ";
    if (sys < 0 || sys >= G.nsys) return 0.72f;
    char k[40];
    snprintf(k, sizeof k, " %s ", G.systems[sys].id);
    if (strstr(wide, k)) return 1.36f;
    if (strstr(square, k)) return 0.95f;
    if (strstr(tall, k)) return 0.62f;
    return 0.72f;
}

static void sh_free(Shelf *s) {
    for (int i = 0; i < s->n; i++) free(s->g[i].path);
    free(s->g);
    s->g = NULL;
    s->n = s->total = s->loaded = 0;
}

static void sh_add(Shelf *s, int cap, const char *path, const char *label, int sys, int fav) {
    if (s->n >= cap) return;
    if (!s->g && !(s->g = calloc((size_t)cap, sizeof(SGame)))) return;
    SGame *g = &s->g[s->n];
    if (!(g->path = strdup(path))) return;
    snprintf(g->label, sizeof g->label, "%s", label);
    g->sys = (short)sys;
    g->fav = (signed char)fav;
    s->n++;
}

/* the shelf's games (a console's only when it is about to be seen) */
static void sh_load(Shelf *s) {
    if (s->loaded) return;
    s->loaded = 1;
    if (!G.scratch) G.scratch = calloc(MAX_ROMS, sizeof(Rom));
    if (!G.scratch) return;
    int got = 0, cap = SH_LIST_CAP;
    switch (s->kind) {
    case SK_RECENT:
        for (int i = 0; i < G.nrecent; i++) {
            int sys = find_system(G.recent[i].sys);
            if (sys < 0) continue;
            const char *b = strrchr(G.recent[i].path, '/');
            char lab[256];
            make_label(b ? b + 1 : G.recent[i].path, lab, sizeof lab);
            sh_add(s, MAX_RECENT, G.recent[i].path, lab, sys, is_fav(G.recent[i].path));
        }
        s->total = s->n;
        return;
    case SK_FAV: got = coll_build(T_FAV, G.scratch, MAX_ROMS); break;
    case SK_MOST: got = coll_build(T_MOST, G.scratch, MAX_ROMS); break;
    case SK_COLL: {
        char keep[sizeof G.cur_coll];
        memcpy(keep, G.cur_coll, sizeof keep);
        snprintf(G.cur_coll, sizeof G.cur_coll, "%s", s->coll);
        got = coll_build(T_COLL, G.scratch, MAX_ROMS);
        memcpy(G.cur_coll, keep, sizeof keep);
        break;
    }
    default:
        if (sh_mine()) {                          /* only the ones you picked */
            int all = kg_build_who(KG_ME, G.scratch, MAX_ROMS);
            for (int i = 0; i < all; i++) if (G.scratch[i].sys == s->sys) G.scratch[got++] = G.scratch[i];
            for (int i = 0; i < got; i++) G.scratch[i].fav = (signed char)is_fav(G.scratch[i].path);
            qsort(G.scratch, (size_t)got, sizeof *G.scratch, cmp_rom);
        } else {
            got = scan_system(&G.systems[s->sys], G.scratch, MAX_ROMS);
            cap = SH_SYS_CAP;
        }
    }
    for (int i = 0; i < got; i++) sh_add(s, cap, G.scratch[i].path, G.scratch[i].label, G.scratch[i].sys, G.scratch[i].fav);
    s->total = got;
}

static int sh_has_more(const Shelf *s) { return s->kind == SK_SYS && s->loaded && G.systems[s->sys].rom_count > s->n; }
static int sh_slots(const Shelf *s) { return s->n + sh_has_more(s); }

/* a shelf seen now: not hidden (all of them while arranging), not empty */
static int sh_shown(int i) {
    if (shv[i].hidden && !sh_arrange) return 0;
    if (shv[i].kind == SK_SYS) return !sh_mine() || kg_count(KG_ME, G.systems[shv[i].sys].id) > 0;
    sh_load(&shv[i]);
    return shv[i].n > 0;
}

static void sh_save(void) {
    char p[PATH_LEN], tmp[PATH_LEN + 8], dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    pf_mkdir(G.data_dir);
    pf_mkdir(dir);
    sh_order_path(p, sizeof p);
    /* the keys of shelves not here now (an empty Favorites, a card that's out) keep their place at the end */
    char (*old)[80] = calloc(SH_MAX * 2, 80);
    int nold = 0;
    FILE *f = fopen(p, "r");
    if (f && old) {
        char line[160];
        while (nold < SH_MAX * 2 && fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            const char *k = line[0] == '-' ? line + 1 : line;
            if (!k[0]) continue;
            int here = 0;
            for (int i = 0; i < nshv && !here; i++) here = !strcmp(shv[i].key, k);
            if (!here) snprintf(old[nold++], 80, "%s", line);
        }
    }
    if (f) fclose(f);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    if ((f = fopen(tmp, "w"))) {
        for (int i = 0; i < nshv; i++) fprintf(f, "%s%s\n", shv[i].hidden ? "-" : "", shv[i].key);
        for (int i = 0; i < nold; i++) fprintf(f, "%s\n", old[i]);
        if (fclose(f) == 0) rename(tmp, p);
    }
    free(old);
}

/* every shelf, in your order; the cursor stays on the same shelf and place */
static void shelves_build(void) {
    sh_stale = 0;
    char cur_key[80] = "";
    struct { char key[80]; int sel; float scroll; } *keep = calloc(SH_MAX, sizeof *keep);
    if (nshv && sh_cur < nshv) snprintf(cur_key, sizeof cur_key, "%s", shv[sh_cur].key);
    for (int i = 0; i < nshv; i++) {
        if (keep) { snprintf(keep[i].key, sizeof keep[i].key, "%s", shv[i].key); keep[i].sel = shv[i].sel; keep[i].scroll = shv[i].scroll; }
        sh_free(&shv[i]);
    }
    int nkeep = nshv;
    load_recent();

    /* the default order */
    static Shelf def[SH_MAX];
    int nd = 0, kid = kid_on();
    if (!kid) { def[nd] = (Shelf){.kind = SK_RECENT}; snprintf(def[nd++].key, 80, "recent"); }
    def[nd] = (Shelf){.kind = SK_FAV}; snprintf(def[nd++].key, 80, "fav");
    for (int k = 0; k < ncolls; k++) {
        def[nd] = (Shelf){.kind = SK_COLL};
        snprintf(def[nd].coll, sizeof def[nd].coll, "%s", coll_names[k]);
        snprintf(def[nd++].key, 80, "coll:%s", coll_names[k]);
    }
    if (!kid) {
        def[nd] = (Shelf){.kind = SK_MOST}; snprintf(def[nd++].key, 80, "most");
        for (int v = 0; v < G.nvis && nd < SH_MAX; v++) {
            def[nd] = (Shelf){.kind = SK_SYS, .sys = G.vis[v]};
            snprintf(def[nd++].key, 80, "sys:%s", G.systems[G.vis[v]].id);
        }
    }

    /* your order (shelves.txt), then the new ones after the one before them by default */
    int used[SH_MAX] = {0};
    nshv = 0;
    char p[PATH_LEN];
    sh_order_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (f) {
        char line[160];
        while (fgets(line, sizeof line, f) && nshv < SH_MAX) {
            line[strcspn(line, "\r\n")] = 0;
            int hid = line[0] == '-';
            const char *k = hid ? line + 1 : line;
            for (int d = 0; d < nd; d++)
                if (!used[d] && !strcmp(def[d].key, k)) {
                    used[d] = 1;
                    shv[nshv] = def[d];
                    shv[nshv++].hidden = hid && !kid;
                    break;
                }
        }
        fclose(f);
    }
    for (int d = 0; d < nd && nshv < SH_MAX; d++) {
        if (used[d]) continue;
        int at = 0;                       /* after the nearest shelf before it in the default order */
        for (int e = d - 1; e >= 0 && !at; e--)
            for (int i = 0; i < nshv; i++) if (!strcmp(shv[i].key, def[e].key)) { at = i + 1; break; }
        memmove(&shv[at + 1], &shv[at], sizeof(Shelf) * (size_t)(nshv - at));
        shv[at] = def[d];
        nshv++;
        used[d] = 1;
    }

    /* back where you were */
    sh_cur = 0;
    for (int i = 0; i < nshv; i++) {
        for (int k = 0; keep && k < nkeep; k++)
            if (!strcmp(keep[k].key, shv[i].key)) { shv[i].sel = keep[k].sel; shv[i].scroll = keep[k].scroll; break; }
        if (cur_key[0] && !strcmp(shv[i].key, cur_key)) sh_cur = i;
    }
    free(keep);
    /* on a shelf that is seen */
    if (nshv && !sh_shown(sh_cur)) {
        int best = -1;
        for (int d = 1; d < nshv && best < 0; d++) {
            if (sh_cur + d < nshv && sh_shown(sh_cur + d)) best = sh_cur + d;
            else if (sh_cur - d >= 0 && sh_shown(sh_cur - d)) best = sh_cur - d;
        }
        if (best >= 0) sh_cur = best;
    }
}

static void shelves_open(void) {
    sh_stale = 1;
    sh_arrange = 0;
    sh_vpos = -1;
    G.screen = SCR_SHELVES;
}

/* -- drawing -- */
static const Col SH_WOOD_TOP = {150, 104, 64, 255}, SH_WOOD_FRONT = {104, 68, 40, 255}, SH_WOOD_EDGE = {72, 46, 28, 255};

static void sh_plank(int y) {
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill_round(10, y + 14, SCREEN_W - 20, 8, 4, (Col){0, 0, 0, 70});        /* its shadow on the wall */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    fill(8, y, SCREEN_W - 16, 5, SH_WOOD_TOP);
    fill(8, y + 5, SCREEN_W - 16, 10, SH_WOOD_FRONT);
    fill(8, y + 14, SCREEN_W - 16, 2, SH_WOOD_EDGE);
}

/* one shelf: y is its top; sel when the cursor is on it */
static void sh_row(int idx, int y, int sel) {
    Shelf *s = &shv[idx];
    sh_load(s);
    int base = y + 34 + SH_BH;                    /* the plank's top: the boxes stand on it */
    float dim = s->hidden ? 0.35f : sel ? 1.0f : 0.72f;

    /* the back of the shelf, a little darker than the wall */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill_round(8, y + 26, SCREEN_W - 16, base - y - 24, 6, (Col){0, 0, 0, (Uint8)(sel && sh_arrange ? 30 : 55)});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    if (sel && sh_arrange) {                      /* the shelf being carried */
        SDL_SetRenderDrawColor(G.ren, C_ACCENT.r, C_ACCENT.g, C_ACCENT.b, 255);
        for (int k = 0; k < 3; k++) { SDL_Rect r = {6 - k, y + 22 - k, SCREEN_W - 12 + 2 * k, base - y - 4 + 2 * k}; SDL_RenderDrawRect(G.ren, &r); }
    }

    /* its name */
    char cnt[64];
    int tot = s->kind == SK_SYS ? G.systems[s->sys].rom_count : s->total;
    if (s->kind == SK_SYS && sh_mine()) snprintf(cnt, sizeof cnt, tr("%d of %d picked"), s->n, tot);
    else snprintf(cnt, sizeof cnt, tr(tot == 1 ? "%d game" : "%d games"), tot);
    if (s->hidden) snprintf(cnt + strlen(cnt), sizeof cnt - strlen(cnt), "  \xC2\xB7  %s", tr("hidden"));
    int nw = draw_text(G.f_small, sh_name(s), 20, y + 2, sel ? C_ACCENT : shade(C_TEXT, s->hidden ? 0.5f : 1.0f), 0, SCREEN_W / 2);
    draw_text(G.f_small, cnt, 20 + nw + 12, y + 2, C_DIM, 0, SCREEN_W / 2 - 20);

    /* where each box goes along the shelf */
    int slots = sh_slots(s);
    if (s->sel >= slots) s->sel = slots ? slots - 1 : 0;
    int sel_l = 0, sel_r = 0, x = 0;
    for (int i = 0; i < slots; i++) {
        int w = i < s->n ? (int)(SH_BH * sh_aspect(s->g[i].sys)) : (int)(SH_BH * 0.9f);
        if (i == s->sel) { sel_l = x; sel_r = x + w; }
        x += w + SH_GAP;
    }
    /* slid so the chosen box is in view, with a little of the next one showing */
    float want = s->scroll;
    int left = 20, right = SCREEN_W - 20, peek = 46;
    if (sel_l - want < peek && s->sel > 0) want = (float)(sel_l - peek);
    if (s->sel == 0) want = 0;
    if (sel_r - want > right - left - peek) want = (float)(sel_r - (right - left - peek));
    if (want < 0) want = 0;
    if (!sel) want = s->scroll;
    s->scroll = glide(s->scroll, want, &s->last);

    x = 0;
    for (int i = 0; i < slots; i++) {
        int w = i < s->n ? (int)(SH_BH * sh_aspect(s->g[i].sys)) : (int)(SH_BH * 0.9f);
        int bx = left + x - (int)s->scroll, cur = sel && i == s->sel && !sh_arrange;
        x += w + SH_GAP;
        if (bx > SCREEN_W || bx + w < 0) continue;
        int bh = SH_BH, by = base - bh;
        if (cur) {                                /* the chosen box: a little bigger */
            int gw = w * 108 / 100, gh = bh * 108 / 100;
            bx -= (gw - w) / 2;
            w = gw; bh = gh;
            by = base - bh;
        }
        if (sel && !sh_arrange) hot_add(bx, by, w, bh, i, s->sel, A_RIGHT, A_LEFT, 0);
        if (i >= s->n) {                          /* the end of a console's shelf: the rest of its games */
            fill_round(bx, by, w, bh, 10, cur ? C_ACCENT : shade(C_PANEL, dim * 1.2f));
            char b[48];
            snprintf(b, sizeof b, tr("All %d"), G.systems[s->sys].rom_count);
            draw_text(G.f_med, b, bx + w / 2, by + bh / 2 - 30, cur ? C_DARK : C_TEXT, 1, w - 8);
            draw_text(G.f_small, "games  >", bx + w / 2, by + bh / 2 + 4, cur ? C_DARK : C_DIM, 1, w - 8);
            continue;
        }
        SGame *g = &s->g[i];
        int none = 0;
        SDL_Texture *t = view_pic_of(g->path, g->sys, 0, &none);
        int tw, th;
        if (t && SDL_QueryTexture(t, NULL, NULL, &tw, &th) == 0 && tw > 0 && th > 0) {
            if (cur) {                            /* an outline hugging the cover */
                double k = SDL_min((double)(w - 5) / tw, (double)bh / th);
                int dw = (int)(tw * k), dh = (int)(th * k);
                int dx = bx + (w - 5 - dw) / 2, dy = by + bh - dh;
                fill_round(dx - 5, dy - 5, dw + 15, dh + 10, 8, C_ACCENT);
            }
            draw_box_cover(t, bx, by, w, bh, cur ? 1.0f : dim);
        } else {
            if (cur) fill_round(bx - 5, by - 5, w + 10, bh + 10, 10, C_ACCENT);
            else soft_shadow(bx, by, w, bh, 6);
            blank_label(none ? g->label : "", bx, by, w, bh, cur ? 1.0f : dim);
        }
    }
    sh_plank(base);
    /* the other shelves: a tap moves there */
    if (!sel) hot_add(0, y, SCREEN_W, SH_RH, idx, sh_cur, A_DOWN, A_UP, 0);
}

/* the chosen game, under the bookcase */
static void sh_caption(int y) {
    Shelf *s = nshv ? &shv[sh_cur] : NULL;
    if (sh_arrange) {
        if (!s) return;
        char b[160];
        snprintf(b, sizeof b, tr("Moving: %s"), sh_name(s));
        draw_text(G.f_med, b, SCREEN_W / 2, y, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, s->hidden ? "Hidden: A shows it again" : "UP/DOWN carries it up or down the bookcase", SCREEN_W / 2, y + 32, C_DIM, 1, SCREEN_W - 40);
        return;
    }
    if (!s || !s->n) return;
    if (s->sel >= s->n) {
        char b[96];
        snprintf(b, sizeof b, tr("Every %s game"), sh_name(s));
        draw_text(G.f_med, b, SCREEN_W / 2, y, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, "A opens the full list", SCREEN_W / 2, y + 32, C_DIM, 1, SCREEN_W - 40);
        return;
    }
    SGame *g = &s->g[s->sel];
    int w = draw_text(G.f_med, g->label, SCREEN_W / 2, y, C_TEXT, 1, SCREEN_W - 80);
    if (g->fav) fav_star(SCREEN_W / 2 - w / 2 - 28, y + 3, 22, C_ACCENT2);
    MEnt *m = media_get(g->sys, g->path);
    char sub[200];
    int n = snprintf(sub, sizeof sub, "%s", sys_name(g->sys));
    if (m && m->f[MF_YEAR] && n < (int)sizeof sub) n += snprintf(sub + n, sizeof sub - n, "  \xC2\xB7  %.4s", m->f[MF_YEAR]);
    if (m && m->f[MF_GENRE] && n < (int)sizeof sub) snprintf(sub + n, sizeof sub - n, "  \xC2\xB7  %s", m->f[MF_GENRE]);
    draw_text(G.f_small, sub, SCREEN_W / 2, y + 32, C_DIM, 1, SCREEN_W - 40);
}

static void draw_shelves(void) {
    if (sh_stale) shelves_build();
    va_frame();
    char head[96];
    snprintf(head, sizeof head, "%s%s%s", tr(sh_arrange ? "Arrange shelves" : "Shelves"), sh_mine() ? "  \xC2\xB7  " : "", sh_mine() ? tr("My shelf") : "");
    draw_header(head);
    int vis[SH_MAX], nv = 0, ci = 0;
    for (int i = 0; i < nshv; i++)
        if (sh_shown(i)) { if (i == sh_cur) ci = nv; vis[nv++] = i; }
    if (!nv) {
        draw_text(G.f_med, "No shelves yet", SCREEN_W / 2, 170, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, kid_on() ? "Favorites and collections show up here as shelves" : "Add games to the card, mark favorites with Y, or make a collection (X > Collections on a game)",
                  SCREEN_W / 2, 210, C_DIM, 1, SCREEN_W - 40);
        draw_footer("B  back");
        return;
    }
    int cap_y = SCREEN_H - 34 - 66, bottom = cap_y - 6;
    /* the bookcase slides so the chosen shelf is on top (the last two stay on screen together) */
    float top = (float)ci;
    if (nv >= 2 && top > nv - 2) top = (float)(nv - 2);
    if (sh_vpos < 0 || fabsf(sh_vpos - top) > 4) { sh_vpos = top; sh_vlast = 0; }
    sh_vpos = glide(sh_vpos, top, &sh_vlast);
    SDL_Rect clip = {0, SH_TOP - 4, SCREEN_W, bottom - SH_TOP + 4};
    SDL_RenderSetClipRect(G.ren, &clip);
    for (int k = 0; k < nv; k++) {
        int y = SH_TOP + (int)lroundf((k - sh_vpos) * SH_RH);
        if (y > bottom || y + SH_RH < SH_TOP - 4) continue;
        sh_row(vis[k], y, k == ci);
    }
    SDL_RenderSetClipRect(G.ren, NULL);
    /* there's more below (or above) */
    if (nv > 2) {
        int track = bottom - SH_TOP - 8, bar = SDL_max(16, track * 2 / nv);
        int by = SH_TOP + (track - bar) * ci / SDL_max(1, nv - 1);
        fill_round(SCREEN_W - 6, SH_TOP, 3, track, 1, C_PANEL);
        fill_round(SCREEN_W - 6, by, 3, bar, 1, C_ACCENT2);
    }
    sh_caption(cap_y);
    if (sh_arrange) draw_footer("UP/DOWN  move shelf     A  hide/show     B  done");
    else if (kid_on()) draw_footer("A  play     UP/DOWN  shelf     B  back");
    else if (mine_count() > 0) draw_footer(sh_mine() ? "A  play     X  options     Y  favorite     SELECT  arrange     R2  every game" : "A  play     X  options     Y  favorite     SELECT  arrange     R2  My shelf");
    else draw_footer("A  play     X  options     Y  favorite     SELECT  arrange     B  back");
}

/* -- buttons -- */
static void sh_step(int d) {                     /* to the next shelf that is seen */
    for (int i = sh_cur + d; i >= 0 && i < nshv; i += d)
        if (sh_shown(i)) { sh_cur = i; return; }
}

static void shelves_input(enum Action a) {
    if (sh_stale) shelves_build();
    if (a == A_BACK && !sh_arrange) { G.screen = SCR_HOME; G.coll_dirty = 1; return; }
    if (!nshv) return;
    Shelf *s = &shv[sh_cur];
    sh_load(s);
    if (sh_arrange) {
        if ((a == A_UP && sh_cur > 0) || (a == A_DOWN && sh_cur < nshv - 1)) {
            int o = sh_cur + (a == A_UP ? -1 : 1);
            Shelf t = shv[o];
            shv[o] = shv[sh_cur];
            shv[sh_cur] = t;
            sh_cur = o;
        }
        if (a == A_OK) s->hidden = !s->hidden;
        if (a == A_BACK || a == A_CANCEL) {
            sh_arrange = 0;
            sh_save();
            if (!sh_shown(sh_cur)) { int was = sh_cur; sh_step(1); if (sh_cur == was) sh_step(-1); }
            toast("Shelves arranged");
        }
        return;
    }
    int slots = sh_slots(s);
    switch (a) {
    case A_UP: sh_step(-1); break;
    case A_DOWN: sh_step(1); break;
    case A_LEFT: if (s->sel > 0) s->sel--; break;
    case A_RIGHT: if (s->sel < slots - 1) s->sel++; break;
    case A_PGUP: s->sel = s->sel > 6 ? s->sel - 6 : 0; break;
    case A_PGDN: s->sel = s->sel + 6 < slots ? s->sel + 6 : SDL_max(0, slots - 1); break;
    case A_CANCEL:
        sh_arrange = 1;
        break;
    case A_SEARCH:                                /* R2: My shelf's games or every game */
        if (mine_count() <= 0) { toast("Pick your own games in Settings > Library > My shelf (or X > On my shelf)"); break; }
        pref_set_int("ember/shelves_all", !pref_int("ember/shelves_all", 0));
        toast(sh_mine() ? "Shelves: only My shelf" : "Shelves: every game");
        sh_stale = 1;
        break;
    case A_OK:
        if (s->sel >= s->n) {
            if (sh_has_more(s)) { open_system(s->sys); sh_games_ret = 1; }
            break;
        } else {
            char path[PATH_LEN];
            int sys = s->g[s->sel].sys;
            snprintf(path, sizeof path, "%s", s->g[s->sel].path);
            sh_stale = 1;                         /* Continue playing and Most played change */
            launch(sys, path);
        }
        break;
    case A_X:
        if (s->sel < s->n) { sh_stale = 1; gmenu_open(s->g[s->sel].sys, s->g[s->sel].path); }
        break;
    case A_Y:
        if (s->sel < s->n) {
            char path[PATH_LEN];
            snprintf(path, sizeof path, "%s", s->g[s->sel].path);
            toggle_fav(s->g[s->sel].sys, path);
            for (int i = 0; i < nshv; i++)        /* its star on every shelf it is on */
                for (int k = 0; k < shv[i].n; k++) if (!strcmp(shv[i].g[k].path, path)) shv[i].g[k].fav = !shv[i].g[k].fav;
            for (int i = 0; i < nshv; i++) if (shv[i].kind == SK_FAV) sh_free(&shv[i]);   /* Favorites again */
        }
        break;
    default: break;
    }
}
