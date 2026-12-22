/* First-time tips, like muOS Andromeda's first-time tour: the first time a
 * screen opens, a card over it says what the buttons do there. Any button
 * closes it, and it doesn't come back. Settings > System > First-time tips:
 * Off, or On (switching it on again shows them all once more).
 *
 * prefs: ember/tips (1 on, default), ember/tips_seen (a bit per tip).
 * Not in Kid mode, the setup wizard or the start-up animation, and not when
 * the launcher is taking a dev screenshot (EMBER_SHOT) unless EMBER_TIPS=1.
 */

enum { TIP_HOME, TIP_GAMES, TIP_GMENU, TIP_SETTINGS, TIP_MUSIC, TIP_QMENU, TIP_MUSNOW, TIP_MUSLIB, TIP_N };
static const struct { const char *title, *lines[3]; } TIPS[TIP_N] = {
    {"Welcome to Ember", {"LEFT/RIGHT goes through your lists and consoles, A opens one.",
                          "UP: Search.  DOWN: more, then Settings.  START: sleep, turn off.",
#if defined(EMBER_DESKTOP) && !defined(__ANDROID__)
                          /* (no M button: desktop.h's shortcuts) */
                          "In a game, Home opens the menu; SELECT + START quits."}},
#else
                          "In a game, M opens the in-game menu; M + START quits."}},
#endif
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
    {"Music buttons", {NULL}},
    {"Your music library", {NULL}},
};
/* the tips that are a list of buttons: each "KEY  what it does", "|" between */
static const char *const TIP_KEYS[TIP_N] = {
    [TIP_MUSNOW] = "A  Pause or play|L/R  Last or next song|LEFT/RIGHT  Back or on 10 s|X  Shuffle"
                   "|Y  Repeat|START  Options, sleep timer|SELECT  Your library|POWER  Screen off, music on",
    [TIP_MUSLIB] = "A  Open or play|X  Play shuffled|Y  Add to your list|L/R  Next letter"
                   "|SELECT  Song playing now|B  Back a step",
};

/* a button's name in a small box ("A", "L/R", "START"), as the footers show
   it; the width it takes */
static int key_chip(int x, int y, const char *key, int draw) {
    char k[32];
    snprintf(k, sizeof k, "%s", swap_ab_hint(key));
    int w = 0;
    text_size(G.f_small, k, &w);
    w += 12;
    if (draw) {
        fill_round(x, y, w, 22, 6, C_ACCENT);
        draw_text(G.f_small, k, x + w / 2, y + 1, C_DARK, 1, 0);
    }
    return w;
}
/* "KEY  label": the key, then the label; its width */
static int key_hint(int x, int y, const char *item, int draw, Col c) {
    char key[32];
    const char *sp = strstr(item, "  ");
    size_t kl = sp ? (size_t)(sp - item) : strlen(item);
    if (kl >= sizeof key) kl = sizeof key - 1;
    memcpy(key, item, kl);
    key[kl] = 0;
    const char *label = sp ? sp + 2 : "";
    while (*label == ' ') label++;
    int w = key_chip(x, y, key, draw);
    if (!*label) return w;
    int lw = 0;
    text_size(G.f_small, tr(label), &lw);
    if (draw) draw_text(G.f_small, label, x + w + 6, y + 1, c, 0, 0);
    return w + 6 + lw;
}
static int tip_on = -1;              /* the tip showing, -1 none */
static Uint32 tip_since;

static int tips_enabled(void) {
    if (pref_int("ember/tips", 1) == 0) return 0;
    if (G.shot && !getenv("EMBER_TIPS")) return 0;
    return 1;
}

static int md_videos;                 /* defined in media.h (tentative definition) */
static int mu_view;                   /* (media.h) 0 Now playing, 1 the library */
static int song_cur;                  /* (media.h) the song, -1 none */
static int tip_for_screen(void) {
    switch (G.screen) {
    case SCR_HOME: return TIP_HOME;
    case SCR_GAMES: return TIP_GAMES;
    case SCR_GMENU: return TIP_GMENU;
    case SCR_SETTINGS: return TIP_SETTINGS;
    case SCR_MUSIC:
        if (md_videos) return -1;
        if (song_cur >= 0 && mu_view == 0) return TIP_MUSNOW;
        return (pref_int("ember/tips_seen", 0) >> TIP_MUSIC) & 1 ? TIP_MUSLIB : TIP_MUSIC;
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
    int krows = 0;
    if (TIP_KEYS[tip_on]) { krows = 1; for (const char *p = TIP_KEYS[tip_on]; *p; p++) krows += *p == '|'; krows = (krows + 1) / 2; }
    int w = SCREEN_W - 80, h = krows > 3 ? 196 + (krows - 3) * 30 : 196, x = 40, y = (SCREEN_H - h) / 2 + 10;
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 120});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    fill_round(x - 3, y - 3, w + 6, h + 6, 18, C_ACCENT);
    fill_round(x, y, w, h, 16, C_PANEL);
    draw_text(G.f_med, TIPS[tip_on].title, SCREEN_W / 2, y + 14, C_ACCENT2, 1, w - 40);
    if (TIP_KEYS[tip_on]) {                 /* two columns of buttons */
        char items[12][64];
        int n = 0;
        for (const char *p = TIP_KEYS[tip_on]; *p && n < 12;) {
            const char *e = strchr(p, '|');
            size_t l = e ? (size_t)(e - p) : strlen(p);
            if (l >= sizeof items[0]) l = sizeof items[0] - 1;
            memcpy(items[n], p, l);
            items[n++][l] = 0;
            p = e ? e + 1 : p + l;
        }
        int rows = (n + 1) / 2, colw = (w - 48) / 2;
        for (int i = 0; i < n; i++)
            key_hint(x + 24 + (i / rows) * colw, y + 54 + (i % rows) * 30, items[i], 1, C_TEXT);
    } else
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
