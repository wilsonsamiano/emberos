/* First-time tips, like muOS Andromeda's first-time tour: the first time a
 * screen opens, a card over it says what the buttons do there. Any button
 * closes it, and it doesn't come back. Settings > System > First-time tips:
 * Off, or On (switching it on again shows them all once more).
 *
 * prefs: ember/tips (1 on, default), ember/tips_seen (a bit per tip).
 * Not in Kid mode, the setup wizard or the start-up animation, and not when
 * the launcher is taking a dev screenshot (EMBER_SHOT) unless EMBER_TIPS=1.
 */

enum { TIP_HOME, TIP_GAMES, TIP_GMENU, TIP_SETTINGS, TIP_MUSIC, TIP_QMENU, TIP_N };
static const struct { const char *title, *lines[3]; } TIPS[TIP_N] = {
    {"Welcome to Ember", {"LEFT/RIGHT goes through your lists and consoles, A opens one.",
                          "UP: Search.  DOWN: more, then Settings.  START: sleep, turn off.",
                          "In a game, M opens the in-game menu; M + START quits."}},
    {"Your games", {"A plays.  X: this game's options.  Y: favorite.",
                    "L/R jumps a page, R2 searches.",
                    "Games pick up where you left off."}},
    {"Game options", {"Changes here are for this game only.",
                      "\"Default\" follows what Settings says.",
                      "LEFT/RIGHT changes a row, B closes."}},
    {"Settings", {"Settings are grouped: Display, Sound, Controls...",
                  "LEFT/RIGHT changes a value; the bottom line explains it.",
                  "Turn these tips off in Settings > System."}},
    {"Music", {"Put your songs in the music folder on the card.",
               "Music keeps playing while you browse, and in games if you like.",
               "Internet radio is here too (needs Wi-Fi)."}},
    {"In-game menu", {"Save states, the manual, restart and more.",
                      "Pick which rows show: Settings > Controls > In-game menu rows.",
                      "Quit keeps your place: the game picks up here next time."}},
};
static int tip_on = -1;              /* the tip showing, -1 none */
static Uint32 tip_since;

static int tips_enabled(void) {
    if (pref_int("ember/tips", 1) == 0) return 0;
    if (G.shot && !getenv("EMBER_TIPS")) return 0;
    return 1;
}

static int md_videos;                 /* defined in media.h (tentative definition) */
static int tip_for_screen(void) {
    switch (G.screen) {
    case SCR_HOME: return TIP_HOME;
    case SCR_GAMES: return TIP_GAMES;
    case SCR_GMENU: return TIP_GMENU;
    case SCR_SETTINGS: return TIP_SETTINGS;
    case SCR_MUSIC: return md_videos ? -1 : TIP_MUSIC;
    case SCR_QMENU: return TIP_QMENU;
    default: return -1;
    }
}

/* each frame: a tip for this screen, if it hasn't been seen */
static void tips_check(void) {
    if (tip_on >= 0 || !tips_enabled() || kid_on()) return;
    if (G.screen == SCR_INTRO || G.screen == SCR_WELCOME) return;
    int t = tip_for_screen();
    if (t < 0 || (pref_int("ember/tips_seen", 0) >> t) & 1) return;
    tip_on = t;
    tip_since = SDL_GetTicks();
}

static void draw_tip(void) {
    tips_check();
    if (tip_on < 0) return;
    int w = SCREEN_W - 80, h = 196, x = 40, y = (SCREEN_H - h) / 2 + 10;
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 120});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    fill_round(x - 3, y - 3, w + 6, h + 6, 18, C_ACCENT);
    fill_round(x, y, w, h, 16, C_PANEL);
    draw_text(G.f_med, TIPS[tip_on].title, SCREEN_W / 2, y + 14, C_ACCENT2, 1, w - 40);
    for (int i = 0; i < 3; i++)
        if (TIPS[tip_on].lines[i]) draw_text(G.f_small, TIPS[tip_on].lines[i], x + 24, y + 58 + i * 30, C_TEXT, 0, w - 48);
    draw_text(G.f_small, "Press any button", SCREEN_W / 2, y + h - 30, C_DIM, 1, w - 40);
}

/* any button closes the tip (and does nothing else) */
static int tip_input(int a) {
    (void)a;
    if (tip_on < 0) return 0;
    if (SDL_GetTicks() - tip_since < 250) return 1;      /* the press that opened the screen */
    pref_set_int("ember/tips_seen", pref_int("ember/tips_seen", 0) | (1 << tip_on));
    tip_on = -1;
    return 1;
}

/* Settings > System > First-time tips */
static void tips_value(char *val, size_t n) { snprintf(val, n, "< %s >", tr(pref_int("ember/tips", 1) ? "On" : "Off")); }
static void tips_change(void) {
    int on = !pref_int("ember/tips", 1);
    pref_set_int("ember/tips", on);
    if (on) pref_set_int("ember/tips_seen", 0);
    toast(on ? "Each screen's tip shows once more" : "No more tips");
}
