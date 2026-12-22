/* ---------- Who's playing: player profiles ----------
 *
 * Each person who plays on the device is a player with their own in-game
 * saves, save states (and resume points), favourites, recent games and play
 * time. The games, emulators, settings and collections are the same for
 * everyone.
 *
 * The first player is the one Ember always had: their data stays where it
 * was (DATA/ember/games.txt, recent.txt, ROMS/saves/), so nothing moves when
 * the feature arrives. Every other player has
 *   DATA/ember/profiles/<folder>/games.txt   favourites and play time (only
 *                                            those keys: see gopt_mine)
 *   DATA/ember/profiles/<folder>/recent.txt
 *   ROMS/saves/players/<folder>/...          RetroArch saves and states, the
 *                                            same layout as ROMS/saves
 * <folder> comes from the name when the player is added and stays when they
 * are renamed. The same name on another device gives the same folder, so
 * cloud saves and save sync (which take the whole of ROMS/saves) keep each
 * player's saves in step across devices too.
 *
 * DATA/ember/profiles.txt lists them, "folder<TAB>name<TAB>colour<TAB>kid"
 * (folder "-" for the first player); DATA/ember/player holds who is playing.
 * A kid player turns Kid mode on when picked; the start-up question isn't
 * asked while Kid mode is on (leaving needs the Kid mode code, as before).
 *
 * Not split per player yet: standalone emulators (PPSSPP, DuckStation... on
 * the PC and Android apps keep their own saves), RetroAchievements login.
 */

#define PROF_MAX 7                     /* + "Add player": two rows of four */
typedef struct { char dir[24], name[24]; int color, kid; } Prof;
static Prof profs[PROF_MAX];
static int nprof, prof_cur;
static const Col PROF_COLS[] = {{255, 122, 69, 255}, {80, 160, 255, 255}, {120, 200, 90, 255}, {235, 90, 160, 255},
                                {170, 120, 255, 255}, {250, 200, 60, 255}, {60, 200, 200, 255}, {230, 70, 70, 255}};
#define NPROF_COLS ((int)(sizeof PROF_COLS / sizeof PROF_COLS[0]))

static int prof_first(void) { return prof_cur <= 0; }
static int prof_count(void) { return nprof; }
static const char *prof_name(void) { return nprof ? profs[prof_cur].name : ""; }

static void prof_list_path(char *p, size_t n) { snprintf(p, n, "%s/ember/profiles.txt", G.data_dir); }

/* where this player's favourites, play time and recent list are kept */
static void prof_data_dir(char *p, size_t n) {
    if (prof_first()) snprintf(p, n, "%s/ember", G.data_dir);
    else snprintf(p, n, "%s/ember/profiles/%s", G.data_dir, profs[prof_cur].dir);
}

/* where RetroArch keeps this player's saves and states */
static void prof_saves_dir(char *p, size_t n) {
    if (prof_first()) snprintf(p, n, "%s/saves", G.roms_dir);
    else snprintf(p, n, "%s/saves/players/%s", G.roms_dir, profs[prof_cur].dir);
}

/* "" or "/players/<folder>": after <games folder>/saves */
static inline const char *prof_saves_sub(void) {
    static char b[48];
    if (prof_first()) return "";
    snprintf(b, sizeof b, "/players/%s", profs[prof_cur].dir);
    return b;
}

static void prof_save_list(void) {
    char p[PATH_LEN], tmp[PATH_LEN + 8], d[PATH_LEN];
    snprintf(d, sizeof d, "%s/ember", G.data_dir);
    pf_mkdirs(d);
    prof_list_path(p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    for (int i = 0; i < nprof; i++)
        fprintf(f, "%s\t%s\t%d\t%d\n", profs[i].dir[0] ? profs[i].dir : "-", profs[i].name, profs[i].color, profs[i].kid);
    if (fclose(f) == 0) rename(tmp, p);
    pref_set_str("ember/player", prof_first() ? "-" : profs[prof_cur].dir);
}

/* before games.txt and recent.txt are read */
static void prof_load(void) {
    nprof = 0;
    prof_cur = 0;
    char p[PATH_LEN], line[160];
    prof_list_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    while (f && fgets(line, sizeof line, f) && nprof < PROF_MAX) {
        line[strcspn(line, "\r\n")] = 0;
        char *name = strchr(line, '\t');
        if (!name) continue;
        *name++ = 0;
        char *col = strchr(name, '\t'), *kid = NULL;
        if (col) { *col++ = 0; kid = strchr(col, '\t'); if (kid) *kid++ = 0; }
        Prof *q = &profs[nprof];
        snprintf(q->dir, sizeof q->dir, "%s", nprof == 0 || !strcmp(line, "-") ? "" : line);
        if (nprof > 0 && !q->dir[0]) continue;              /* only the first keeps the old places */
        if (strstr(q->dir, "..") || strchr(q->dir, '/')) continue;
        snprintf(q->name, sizeof q->name, "%s", name[0] ? name : "Player");
        q->color = col ? atoi(col) % NPROF_COLS : nprof % NPROF_COLS;
        if (q->color < 0) q->color = 0;
        q->kid = kid && atoi(kid) != 0;
        nprof++;
    }
    if (f) fclose(f);
    if (!nprof) {
        nprof = 1;
        profs[0] = (Prof){"", "Player 1", 0, 0};
    }
    char cur[32];
    pref_str("ember/player", cur, sizeof cur);
    for (int i = 1; i < nprof; i++)
        if (!strcmp(profs[i].dir, cur)) prof_cur = i;
}

/* "Emma" -> "emma", a folder name no other player has */
static void prof_slug(const char *name, char *out, size_t n) {
    char b[20];
    size_t k = 0;
    for (const char *c = name; *c && k < sizeof b - 4; c++) {
        unsigned char ch = (unsigned char)*c;
        if (isalnum(ch)) b[k++] = (char)tolower(ch);
        else if (k && b[k - 1] != '-') b[k++] = '-';
    }
    while (k && b[k - 1] == '-') k--;
    b[k] = 0;
    if (!k) snprintf(b, sizeof b, "player");
    for (int tries = 1; tries < 100; tries++) {
        if (tries == 1) snprintf(out, n, "%s", b);
        else snprintf(out, n, "%s-%d", b, tries);
        int used = 0;
        for (int i = 0; i < nprof; i++) used |= !strcmp(profs[i].dir, out);
        if (!used) return;
    }
}

/* favourites and play time of player i, for the picker */
static void prof_stats(int i, long *secs, int *favs) {
    *secs = 0;
    *favs = 0;
    char p[PATH_LEN + 64], line[PATH_LEN + 128];
    if (i == 0) snprintf(p, sizeof p, "%s/ember/games.txt", G.data_dir);
    else snprintf(p, sizeof p, "%s/ember/profiles/%s/games.txt", G.data_dir, profs[i].dir);
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *k = strchr(line, '\t');
        if (!k) continue;
        k++;
        if (!strncmp(k, "ptime\t", 6)) *secs += atol(k + 6);
        else if (!strncmp(k, "fav\t", 4)) (*favs)++;
    }
    fclose(f);
}

static void fill_disc(int cx, int cy, int r, Col c) {
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, c.a);
    for (int dy = -r; dy <= r; dy++) {
        int dx = (int)lroundf(sqrtf((float)(r * r - dy * dy)));
        SDL_RenderDrawLine(G.ren, cx - dx, cy + dy, cx + dx, cy + dy);
    }
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
}

/* a round badge with the first letter of the name */
static void prof_avatar(int i, int cx, int cy, int r, TTF_Font *font) {
    if (i < 0 || i >= nprof) return;
    fill_disc(cx, cy, r, PROF_COLS[profs[i].color % NPROF_COLS]);
    char init[8] = {0};
    const unsigned char *s = (const unsigned char *)profs[i].name;
    int l = s[0] < 0x80 ? 1 : s[0] < 0xE0 ? 2 : s[0] < 0xF0 ? 3 : 4;   /* one letter, even in UTF-8 */
    for (int k = 0; k < l && s[k]; k++) init[k] = (char)s[k];
    if (l == 1) init[0] = (char)toupper((unsigned char)init[0]);
    int fh = TTF_FontHeight(font);
    draw_text(font, init, cx, cy - fh / 2, (Col){20, 20, 24, 255}, 1, 0);
}

static void prof_avatar_now(int cx, int cy, int r) { prof_avatar(prof_cur, cx, cy, r, G.f_big); }

/* the home screen's header: who is playing, next to the title */
static void prof_header_chip(const char *title) {
    if (nprof < 2) return;
    int w = 0;
    text_size(G.f_med, title, &w);
    int x = 18 + (w < 420 ? w : 420) + 14;
    prof_avatar(prof_cur, x + 14, 22, 14, G.f_small);
    draw_text(G.f_small, profs[prof_cur].name, x + 34, 13, C_TEXT, 0, 160);
}

/* ---------- switching ---------- */
static void prof_switch(int i) {
    if (i < 0 || i >= nprof) return;
    gopt_save();                          /* (written on every change anyway) */
    prof_cur = i;
    prof_save_list();
    gopt_load();
    load_recent();
    refresh_systems();                    /* favourite stars, tiles */
    char d[PATH_LEN];
    prof_data_dir(d, sizeof d);
    pf_mkdirs(d);
    prof_saves_dir(d, sizeof d);
    pf_mkdirs(d);
    if (profs[i].kid) {
        G.coll_dirty |= COLL_ALL;
        coll_counts();
        kg_load();
        if (kg_active_count() > 0 || G.coll_count[T_FAV] > 0 || ncolls > 0) {
            pref_set_int("ember/kid_mode", 1);
            build_tiles();
        } else {
            char m[160];
            snprintf(m, sizeof m, "No games are picked for %s yet, so Kid mode stays off. Settings > System > Kids' games, then pick %s again", profs[i].name, profs[i].name);
            toast(m);
            G.toast_until = SDL_GetTicks() + 6000;
            return;
        }
    }
    char m[96];
    snprintf(m, sizeof m, "%s is playing", profs[i].name);
    toast(m);
}

/* ---------- the "Who's playing?" screen ---------- */
static struct {
    int sel, ret, startup;
    int menu, msel, del_armed;    /* X: the options for one player */
    int renaming;
    long secs[PROF_MAX];
    int favs[PROF_MAX];
} pp;

enum { PFM_RENAME, PFM_COLOR, PFM_KID, PFM_REMOVE, PFM_N };

/* startup: asked after the start-up animation (B keeps whoever played last) */
static void prof_open(int ret, int startup) {
    pp.sel = prof_cur;
    pp.ret = ret;
    pp.startup = startup;
    pp.menu = pp.del_armed = 0;
    for (int i = 0; i < nprof; i++) prof_stats(i, &pp.secs[i], &pp.favs[i]);
    G.screen = SCR_PROFILES;
}

static int prof_ask_startup(void) {
    return nprof >= 2 && pref_int("ember/player_ask", 1) && !kid_on();
}

static void prof_leave(void) {
    pp.menu = 0;
    G.screen = pp.ret == SCR_SETTINGS ? SCR_SETTINGS : SCR_HOME;
    if (G.screen == SCR_HOME) { build_tiles(); G.home_sel = 0; }
    /* Settings > On start-up: Resume last game, for the one who picked */
    if (pp.startup && !DESKTOP && pref_int("ember/boot_resume", 0) && !qm_boot_skip) qm_boot_due = 1;
    pp.startup = 0;
}

static void prof_pick(int i) {
    if (i != prof_cur) prof_switch(i);
    else if (profs[i].kid && !kid_on()) prof_switch(i);    /* Kid mode on again */
    prof_leave();
}

/* from the keyboard */
static void prof_named(const char *name) {
    char t[24];
    snprintf(t, sizeof t, "%s", name);
    trim(t);
    if (!t[0]) return;
    if (pp.renaming) {
        if (pp.sel >= 0 && pp.sel < nprof) snprintf(profs[pp.sel].name, sizeof profs[pp.sel].name, "%s", t);
        prof_save_list();
        return;
    }
    if (nprof >= PROF_MAX) return;
    Prof *q = &profs[nprof];
    memset(q, 0, sizeof *q);
    snprintf(q->name, sizeof q->name, "%s", t);
    prof_slug(t, q->dir, sizeof q->dir);
    /* a colour no one has yet */
    for (int c = 0; c < NPROF_COLS; c++) {
        int used = 0;
        for (int i = 0; i < nprof; i++) used |= profs[i].color == c;
        if (!used) { q->color = c; break; }
    }
    pp.secs[nprof] = 0;
    pp.favs[nprof] = 0;
    prof_stats(nprof, &pp.secs[nprof], &pp.favs[nprof]);   /* the same name again: their old saves come back */
    pp.sel = nprof;
    nprof++;
    prof_save_list();
    char m[160];
    snprintf(m, sizeof m, "Added %s. Press A to play as %s", q->name, q->name);
    toast(m);
}

static void prof_menu_do(void) {
    Prof *q = &profs[pp.sel];
    char m[200];
    switch (pp.msel) {
    case PFM_RENAME:
        pp.renaming = 1;
        pp.menu = 0;
        kb_open("New name", KB_PLAYER, q->name);
        break;
    case PFM_COLOR:
        q->color = (q->color + 1) % NPROF_COLS;
        prof_save_list();
        break;
    case PFM_KID:
        q->kid = !q->kid;
        prof_save_list();
        snprintf(m, sizeof m, q->kid ? "%s is a kid: picking %s turns on Kid mode (only the games picked in Settings > System > Kids' games)" : "%s is not a kid player any more", q->name, q->name);
        toast(m);
        G.toast_until = SDL_GetTicks() + 6000;
        break;
    case PFM_REMOVE:
        if (pp.sel == 0) { toast("The first player can't be removed, only renamed"); break; }
        if (pp.sel == prof_cur) { toast("Pick someone else first, then remove this player"); break; }
        if (!pp.del_armed) { pp.del_armed = 1; break; }
        pp.del_armed = 0;
        snprintf(m, sizeof m, "Removed %s. Their saves stay on the card: add %s again to get them back", q->name, q->name);
        {
            const char *keep = profs[prof_cur].dir;
            char curdir[24];
            snprintf(curdir, sizeof curdir, "%s", keep);
            for (int i = pp.sel; i < nprof - 1; i++) {
                profs[i] = profs[i + 1];
                pp.secs[i] = pp.secs[i + 1];
                pp.favs[i] = pp.favs[i + 1];
            }
            nprof--;
            for (int i = 0; i < nprof; i++) if (!strcmp(profs[i].dir, curdir)) prof_cur = i;
        }
        prof_save_list();
        if (pp.sel >= nprof) pp.sel = nprof - 1;
        pp.menu = 0;
        toast(m);
        build_tiles();
        break;
    }
}

static void prof_kb_done(const char *text) { prof_named(text); pp.renaming = 0; }

static void prof_input(int act) {
    enum Action a = (enum Action)act;
    int n = nprof + (nprof < PROF_MAX);   /* the players, then "Add player" */
    if (pp.menu) {
        if (a != A_OK && a != A_NONE) pp.del_armed = 0;
        if (a == A_UP) pp.msel = (pp.msel + PFM_N - 1) % PFM_N;
        if (a == A_DOWN) pp.msel = (pp.msel + 1) % PFM_N;
        if (a == A_OK) prof_menu_do();
        if (a == A_BACK || a == A_X) pp.menu = 0;
        return;
    }
    if (a == A_LEFT && pp.sel > 0) pp.sel--;
    if (a == A_RIGHT && pp.sel < n - 1) pp.sel++;
    if (a == A_UP && pp.sel >= 4) pp.sel -= 4;
    if (a == A_DOWN) pp.sel = pp.sel + 4 < n ? pp.sel + 4 : n - 1;
    if (a == A_BACK) { prof_leave(); return; }
    if (a == A_OK) {
        if (pp.sel >= nprof) { pp.renaming = 0; kb_open("New player's name", KB_PLAYER, ""); return; }
        prof_pick(pp.sel);
        return;
    }
    if (a == A_X && pp.sel < nprof) { pp.menu = 1; pp.msel = 0; pp.del_armed = 0; }
}

static void draw_profiles(void) {
    draw_header(pp.startup ? "Who's playing?" : "Who's playing");
    int n = nprof + (nprof < PROF_MAX);
    int cols = 4, gap = 14;
    int cw = (SCREEN_W - 40 - gap * (cols - 1)) / cols, ch = 178;
    int rows = (n + cols - 1) / cols;
    int y0 = rows > 1 ? 62 : 120;
    for (int i = 0; i < n; i++) {
        int r = i / cols, c = i % cols;
        int inrow = r == rows - 1 ? n - r * cols : cols;
        int rx = (SCREEN_W - (inrow * cw + (inrow - 1) * gap)) / 2;   /* each row centred */
        int x = rx + c * (cw + gap), y = y0 + r * (ch + gap);
        int sel = i == pp.sel;
        fill_round(x, y, cw, ch, 18, sel ? C_ACCENT : C_PANEL);
        hot_add(x, y, cw, ch, i, pp.sel, A_RIGHT, A_LEFT, 0);
        if (i < nprof) {
            if (sel) fill_disc(x + cw / 2, y + 58, 46, C_DARK);    /* stands out on the highlight */
            prof_avatar(i, x + cw / 2, y + 58, 42, G.f_big);
            draw_text(G.f_med, profs[i].name, x + cw / 2, y + 108, sel ? C_DARK : C_TEXT, 1, cw - 14);
            char sub[64], pt[32];
            if (pp.secs[i] >= 60) fmt_playtime(pp.secs[i], pt, sizeof pt);
            else snprintf(pt, sizeof pt, "%s", tr("new"));
            if (i == prof_cur) snprintf(sub, sizeof sub, "%s", profs[i].kid ? "Kid  \xC2\xB7  now" : tr(pp.startup ? "last played" : "playing now"));
            else if (profs[i].kid) snprintf(sub, sizeof sub, "Kid  \xC2\xB7  %s", pt);
            else snprintf(sub, sizeof sub, "%s", pt);
            draw_text(G.f_small, sub, x + cw / 2, y + 140, sel ? C_DARK : C_DIM, 1, cw - 14);
        } else {
            fill_disc(x + cw / 2, y + 58, 42, sel ? C_DARK : col_mix(C_PANEL, C_DIM, 35));
            draw_text(G.f_big, "+", x + cw / 2, y + 58 - TTF_FontHeight(G.f_big) / 2, sel ? C_ACCENT : C_TEXT, 1, 0);
            draw_text(G.f_med, "Add player", x + cw / 2, y + 108, sel ? C_DARK : C_TEXT, 1, cw - 14);
            draw_text(G.f_small, "own saves", x + cw / 2, y + 140, sel ? C_DARK : C_DIM, 1, cw - 14);
        }
    }
    if (nprof < 2 && !pp.menu)
    {
        draw_text(G.f_small, "Each player gets their own saves, favorites and play time.", SCREEN_W / 2, y0 + rows * (ch + gap) + 6, C_DIM, 1, SCREEN_W - 40);
        draw_text(G.f_small, "The games are the same for everyone.", SCREEN_W / 2, y0 + rows * (ch + gap) + 30, C_DIM, 1, SCREEN_W - 40);
    }
    if (pp.menu && pp.sel < nprof) {
        Prof *q = &profs[pp.sel];
        int mw = 380, mh = 56 + PFM_N * 46, mx = (SCREEN_W - mw) / 2, my = (SCREEN_H - mh) / 2;
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
        fill(0, 46, SCREEN_W, SCREEN_H - 46, (Col){0, 0, 0, 150});
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
        fill_round(mx, my, mw, mh, 16, C_PANEL);
        prof_avatar(pp.sel, mx + 30, my + 26, 16, G.f_small);
        draw_text(G.f_med, q->name, mx + 56, my + 12, C_TEXT, 0, mw - 70);
        const char *lab[PFM_N] = {"Rename", "Color", q->kid ? "Kid player: on" : "Kid player: off",
                                 pp.del_armed ? "Remove: press A again" : "Remove player"};
        for (int k = 0; k < PFM_N; k++) {
            int ry = my + 50 + k * 46;
            if (k == pp.msel) fill_round(mx + 10, ry, mw - 20, 40, 10, C_ACCENT);
            hot_add(mx + 10, ry, mw - 20, 40, k, pp.msel, A_DOWN, A_UP, 1);
            draw_text(G.f_med, lab[k], mx + 26, ry + 7, k == pp.msel ? C_DARK : C_TEXT, 0, mw - 60);
            if (k == PFM_COLOR) fill_disc(mx + mw - 40, ry + 20, 12, PROF_COLS[q->color % NPROF_COLS]);
        }
        draw_footer("A  choose     B  back");
        return;
    }
    if (pp.sel >= nprof) draw_footer(pp.startup ? "A  add a player     B  keep the last player" : "A  add a player     B  back");
    else draw_footer(pp.startup ? "A  play     X  edit player     B  keep the last player" : "A  play     X  edit player     B  back");
}
