/* Settings > Controls > In-game menu rows: which rows the in-game menu shows
 * (M in a game), like spruceOS 4.6's In-Game Menu Settings. One list for both
 * kinds of in-game menu (quickmenu.h): Ember's menu leaves the row out, and
 * RetroArch's Quick Menu gets its quick_menu_show_* setting (write_menu_cfg).
 * Resume and Quit are always there. pref ember/qm_hide: a bit per row, set =
 * hidden (default: all shown).
 */

enum { QR_STATES, QR_RESTART, QR_OPTIONS, QR_CONTROLS, QR_CHEATS, QR_SHADERS, QR_SHOT, QR_MANUAL, QR_RAMENU, QR_N };
static const struct { const char *name, *about, *ra[2]; } QR_ROWS[QR_N] = {
    {"Save & load states", "Save state, Load state (and RetroArch's Undo).", {"quick_menu_show_save_load_state", "quick_menu_show_undo_save_load_state"}},
    {"Restart", "Start the game again from the beginning.", {"quick_menu_show_restart_content", NULL}},
    {"Game options", "Ember's game options, RetroArch's core options.", {"quick_menu_show_options", NULL}},
    {"Controls", "RetroArch's button remapping for the game.", {"quick_menu_show_controls", NULL}},
    {"Cheats", "RetroArch's cheat codes.", {"quick_menu_show_cheats", NULL}},
    {"Shaders", "RetroArch's picture shaders.", {"quick_menu_show_shaders", NULL}},
    {"Take screenshot", "A picture of the game, for Screenshots.", {"quick_menu_show_take_screenshot", NULL}},
    {"Manual & map", "The game's manual, when it has one (Ember's menu).", {NULL, NULL}},
    {"RetroArch menu", "RetroArch's whole menu (Ember's menu).", {NULL, NULL}},
};
static int qr_sel;

static int qr_hidden(int row) { return (pref_int("ember/qm_hide", 0) >> row) & 1; }

/* RetroArch's Quick Menu: the rows turned off here (the launch's appendconfig) */
#ifndef EMBER_DESKTOP
static void qr_write_ra(FILE *f) {
    for (int i = 0; i < QR_N; i++)
        for (int k = 0; k < 2; k++)
            if (QR_ROWS[i].ra[k]) fprintf(f, "%s = \"%s\"\n", QR_ROWS[i].ra[k], qr_hidden(i) ? "false" : "true");
}
#endif

static void draw_qmrows(void) {
    draw_header("In-game menu rows");
    int rh = (SCREEN_H - 34 - 50 - 30) / QR_N;
    if (rh > 40) rh = 40;
    for (int i = 0; i < QR_N; i++) {
        int y = 50 + i * rh, sel = i == qr_sel;
        fill_round(12, y, SCREEN_W - 28, rh - 4, 12, sel ? C_ACCENT : C_PANEL);
        TTF_Font *f = rh < 34 ? G.f_small : G.f_med;
        int ty = y + (rh - 4) / 2 - (f == G.f_small ? 10 : 14);
        draw_text(f, QR_ROWS[i].name, 30, ty, sel ? C_DARK : C_TEXT, 0, 0);
        draw_text(f, qr_hidden(i) ? "Hidden" : "Shown", SCREEN_W - 34, ty, sel ? C_DARK : C_DIM, 2, 0);
    }
    draw_text(G.f_small, QR_ROWS[qr_sel].about, 30, 50 + QR_N * rh + 4, C_DIM, 0, SCREEN_W - 60);
    draw_footer("A  show/hide     B  back     (Resume and Quit are always there)");
}

static void qmrows_input(int a) {
    if (a == A_UP) qr_sel = (qr_sel + QR_N - 1) % QR_N;
    if (a == A_DOWN) qr_sel = (qr_sel + 1) % QR_N;
    if (a == A_OK || a == A_LEFT || a == A_RIGHT) pref_set_int("ember/qm_hide", pref_int("ember/qm_hide", 0) ^ (1 << qr_sel));
    if (a == A_BACK) G.screen = SCR_SETTINGS;
}
