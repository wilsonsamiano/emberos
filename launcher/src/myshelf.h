/* ---------- My shelf: one shelf that is only yours ----------
 *
 * The "My shelf" tile on Home. A bookcase holding just the games you put on
 * it, in the order you put them: no consoles, no categories. The boxes fill
 * plank after plank, like a real shelf at home.
 *
 *   LEFT/RIGHT/UP/DOWN  move     A  play     X  the game's menu (On my shelf
 *   takes it off)     Y  favourite     SELECT  pick the game up: the d-pad
 *   carries it to any place on the shelf, A, SELECT or B puts it down there
 *   (saved at once)     B  back
 *
 * The last box, "Add games", opens the picker (console by console, ticks;
 * kidgames.h). New games go at the end. The games and their order are the
 * player's <data folder>/my-games.txt ("console<TAB>path" a line, first to
 * last), shared with the picker and X > On my shelf.
 *
 * Included into main.c after shelves.h (it uses its planks and boxes).
 */

#define MS_TOP 52
#define MS_RH 194                /* one plank of boxes (about one and a half on a 640x480 screen) */
#define MS_BH 150

static SGame *ms_g;
static int ms_n, ms_sel, ms_carry, ms_stale = 1;
static float ms_vpos = -1;
static Uint32 ms_vlast;

static int ms_cols(void) { return SDL_max(3, (SCREEN_W - 32) / 190); }    /* 3 on 640 and 720 wide: big covers */

static void ms_build(void) {
    ms_stale = 0;
    for (int i = 0; i < ms_n; i++) free(ms_g[i].path);
    free(ms_g);
    ms_g = NULL;
    ms_n = 0;
    kg_load();
    if (!G.scratch) G.scratch = calloc(MAX_ROMS, sizeof(Rom));
    if (!G.scratch) return;
    int n = kg_build_who(KG_ME, G.scratch, MAX_ROMS);
    if (n > 0 && !(ms_g = calloc((size_t)n, sizeof *ms_g))) return;
    for (int i = 0; i < n; i++) {
        SGame *g = &ms_g[ms_n];
        if (!(g->path = strdup(G.scratch[i].path))) continue;
        snprintf(g->label, sizeof g->label, "%s", G.scratch[i].label);
        g->sys = G.scratch[i].sys;
        g->fav = (signed char)is_fav(g->path);
        ms_n++;
    }
    if (ms_sel > ms_n) ms_sel = ms_n;       /* (ms_n itself is "Add games") */
}

static void myshelf_open(void) {
    ms_stale = 1;
    ms_carry = 0;
    ms_vpos = -1;
    G.screen = SCR_MYSHELF;
}

/* where a game in the file is among yours (the file can hold games that are gone) */
static int ms_file_pos(const char *path) {
    int k = 0;
    for (int i = 0; i < nkg; i++) {
        if (strcmp(kg[i].who, KG_ME)) continue;
        if (!strcmp(kg[i].path, path)) return k;
        k++;
    }
    return -1;
}

static void draw_myshelf(void) {
    if (ms_stale) ms_build();
    va_frame();
    draw_header(ms_carry ? "My shelf  \xC2\xB7  moving" : "My shelf");
    int cols = ms_cols(), slots = ms_n + (ms_carry ? 0 : 1);
    int rows = (slots + cols - 1) / cols, row = ms_sel / cols;
    int cap_y = SCREEN_H - 34 - 66, bottom = cap_y - 6;
    float top = (float)row, last = rows - (float)(bottom - MS_TOP) / MS_RH;    /* the last plank ends at the bottom */
    if (top > last) top = last;
    if (top < 0) top = 0;
    if (ms_vpos < 0 || fabsf(ms_vpos - top) > 4) { ms_vpos = top; ms_vlast = 0; }
    ms_vpos = glide(ms_vpos, top, &ms_vlast);
    int sw = (SCREEN_W - 32) / cols;
    SDL_Rect clip = {0, MS_TOP - 4, SCREEN_W, bottom - MS_TOP + 4};
    SDL_RenderSetClipRect(G.ren, &clip);
    for (int r = 0; r < rows; r++) {
        int y = MS_TOP + (int)lroundf((r - ms_vpos) * MS_RH);
        if (y > bottom || y + MS_RH < MS_TOP - 4) continue;
        int base = y + 16 + MS_BH;
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
        fill_round(8, y + 6, SCREEN_W - 16, base - y - 4, 6, (Col){0, 0, 0, 55});    /* the back of the shelf */
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
        for (int c = 0; c < cols; c++) {
            int i = r * cols + c;
            if (i >= slots) break;
            int cur = i == ms_sel;
            int bw = sw - 12, bh = MS_BH, bx = 16 + c * sw + 6, by = base - bh;
            if (cur) {                        /* a little bigger; lifted off the plank while carried */
                int gw = bw * 104 / 100, gh = bh * 104 / 100;
                bx -= (gw - bw) / 2;
                bw = gw; bh = gh;
                by = base - bh - (ms_carry ? 12 : 0);
            }
            hot_add(bx, by, bw, bh, i, ms_sel, A_RIGHT, A_LEFT, 0);
            if (i >= ms_n) {                  /* the end: add more */
                fill_round(bx, by, bw, bh, 10, cur ? C_ACCENT : C_PANEL);
                draw_text(G.f_big, "+", bx + bw / 2, by + bh / 2 - 74, cur ? C_DARK : C_DIM, 1, bw);
                draw_text(G.f_small, "Add", bx + bw / 2, by + bh / 2 + 4, cur ? C_DARK : C_TEXT, 1, bw - 6);
                draw_text(G.f_small, "games", bx + bw / 2, by + bh / 2 + 24, cur ? C_DARK : C_TEXT, 1, bw - 6);
                continue;
            }
            SGame *g = &ms_g[i];
            int none = 0, tw, th;
            SDL_Texture *t = view_pic_of(g->path, g->sys, 0, &none);
            if (t && SDL_QueryTexture(t, NULL, NULL, &tw, &th) == 0 && tw > 0 && th > 0) {
                if (cur) {
                    double k = SDL_min((double)(bw - 5) / tw, (double)bh / th);
                    int dw = (int)(tw * k), dh = (int)(th * k);
                    int dx = bx + (bw - 5 - dw) / 2, dy = by + bh - dh;
                    fill_round(dx - 5, dy - 5, dw + 15, dh + 10, 8, ms_carry ? C_ACCENT2 : C_ACCENT);
                }
                draw_box_cover(t, bx, by, bw, bh, cur ? 1.0f : 0.8f);
            } else {
                if (cur) fill_round(bx - 5, by - 5, bw + 10, bh + 10, 10, ms_carry ? C_ACCENT2 : C_ACCENT);
                else soft_shadow(bx, by, bw, bh, 6);
                blank_label(none ? g->label : "", bx, by, bw, bh, cur ? 1.0f : 0.8f);
            }
        }
        sh_plank(base);
    }
    SDL_RenderSetClipRect(G.ren, NULL);
    if (rows > 1) {
        int track = bottom - MS_TOP - 8, bar = SDL_max(16, track * 2 / rows);
        int by = MS_TOP + (track - bar) * row / SDL_max(1, rows - 1);
        fill_round(SCREEN_W - 6, MS_TOP, 3, track, 1, C_PANEL);
        fill_round(SCREEN_W - 6, by, 3, bar, 1, C_ACCENT2);
    }
    /* the chosen game */
    if (ms_sel < ms_n) {
        SGame *g = &ms_g[ms_sel];
        int w = draw_text(G.f_med, g->label, SCREEN_W / 2, cap_y, C_TEXT, 1, SCREEN_W - 80);
        if (g->fav) fav_star(SCREEN_W / 2 - w / 2 - 28, cap_y + 3, 22, C_ACCENT2);
        char sub[160];
        if (ms_carry) snprintf(sub, sizeof sub, "%s", tr("Move it with the d-pad, A puts it down here"));
        else snprintf(sub, sizeof sub, tr("%s  \xC2\xB7  %d of %d on your shelf"), sys_name(g->sys), ms_sel + 1, ms_n);
        draw_text(G.f_small, sub, SCREEN_W / 2, cap_y + 32, C_DIM, 1, SCREEN_W - 40);
    } else {
        draw_text(G.f_med, ms_n ? "Add games" : "Your shelf is empty", SCREEN_W / 2, cap_y, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, "Pick any games, from any console. They stay in the order you put them.", SCREEN_W / 2, cap_y + 32, C_DIM, 1, SCREEN_W - 40);
    }
    if (ms_carry) draw_footer("D-PAD  move it     A  put it down     B  put it down");
    else if (ms_sel >= ms_n) draw_footer("A  add games     B  back");
    else draw_footer("A  play     X  options     Y  favorite     SELECT  move     B  back");
}

/* carry the chosen game to position to */
static void ms_carry_to(int to) {
    if (to < 0) to = 0;
    if (to > ms_n - 1) to = ms_n - 1;
    if (to == ms_sel) return;
    int from = ms_file_pos(ms_g[ms_sel].path), dest = ms_file_pos(ms_g[to].path);
    if (from >= 0 && dest >= 0) mine_move(from, dest);
    SGame g = ms_g[ms_sel];                  /* the same move on screen */
    if (ms_sel < to) memmove(&ms_g[ms_sel], &ms_g[ms_sel + 1], sizeof g * (size_t)(to - ms_sel));
    else memmove(&ms_g[to + 1], &ms_g[to], sizeof g * (size_t)(ms_sel - to));
    ms_g[to] = g;
    ms_sel = to;
}

static void myshelf_input(enum Action a) {
    if (ms_stale) ms_build();
    int cols = ms_cols(), slots = ms_n + (ms_carry ? 0 : 1);
    if (ms_carry) {
        if (a == A_LEFT) ms_carry_to(ms_sel - 1);
        if (a == A_RIGHT) ms_carry_to(ms_sel + 1);
        if (a == A_UP) ms_carry_to(ms_sel - cols);
        if (a == A_DOWN) ms_carry_to(ms_sel + cols);
        if (a == A_OK || a == A_CANCEL || a == A_BACK) {
            ms_carry = 0;
            kg_save(KG_ME);
            sh_stale = 1;
        }
        return;
    }
    switch (a) {
    case A_LEFT: if (ms_sel > 0) ms_sel--; break;
    case A_RIGHT: if (ms_sel < slots - 1) ms_sel++; break;
    case A_UP: if (ms_sel >= cols) ms_sel -= cols; break;
    case A_DOWN: ms_sel = ms_sel + cols < slots ? ms_sel + cols : (ms_sel / cols < (slots - 1) / cols ? slots - 1 : ms_sel); break;
    case A_PGUP: ms_sel = ms_sel >= cols * 2 ? ms_sel - cols * 2 : 0; break;
    case A_PGDN: ms_sel = ms_sel + cols * 2 < slots ? ms_sel + cols * 2 : slots - 1; break;
    case A_BACK: G.screen = SCR_HOME; G.coll_dirty |= COLL_LISTS; build_tiles(); break;
    case A_OK:
        if (ms_sel >= ms_n) { ms_stale = 1; minepick_open_from(SCR_MYSHELF); break; }
        {
            char path[PATH_LEN];
            int sys = ms_g[ms_sel].sys;
            snprintf(path, sizeof path, "%s", ms_g[ms_sel].path);
            launch(sys, path);
        }
        break;
    case A_X:
        if (ms_sel < ms_n) { ms_stale = 1; gmenu_open(ms_g[ms_sel].sys, ms_g[ms_sel].path); }
        break;
    case A_Y:
        if (ms_sel < ms_n) {
            char path[PATH_LEN];
            snprintf(path, sizeof path, "%s", ms_g[ms_sel].path);
            toggle_fav(ms_g[ms_sel].sys, path);
            ms_g[ms_sel].fav = !ms_g[ms_sel].fav;
            sh_stale = 1;
        }
        break;
    case A_CANCEL:
        if (ms_sel < ms_n && ms_n > 1) ms_carry = 1;
        break;
    default: break;
    }
}
