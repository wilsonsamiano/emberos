/* ---------- TV mode: the handheld on a TV over HDMI.

   ember-hwd moves the picture and sound to the TV when a cable is plugged in
   (/run/ember-hdmi); ember-cec lets the TV's remote work Ember. On top of
   that, TV mode makes the launcher fit the couch:
     - the couch layout (Settings > TV > Couch layout, on by default): bigger
       home tiles and pictures, larger text, taller list rows, and the game
       lists as box art (the TV keeps its own game list view, so the handheld
       keeps the one chosen there). tv_big() in main.c says when.
     - picture size (Settings > TV > Picture size): TVs that cut the edges of
       the picture off ("overscan") get it shown smaller, black round it.
       ren_present() in main.c does it, through the same frame texture the
       RG28XX's turned panel uses. Games get a RetroArch custom viewport of
       their own shape inside that smaller area (tv_game_viewport); a game
       with a bezel keeps the bezel's own frame.
     - controllers when the TV connects (Settings > TV > When the TV
       connects): the Controllers screen opens, for everyone to press A and
       join; with no other controller connected, Bluetooth searches and the
       first controller found in pairing mode is paired by itself (pads.h).
       On the TV the built-in controls don't play as player 1 by themselves
       (ember-padd), so this is where the handheld joins too, if wanted.
   Also when Ember starts with the TV already connected.

   Included into main.c after pads.h. ---------- */

static const int TV_SIZES[] = {100, 97, 95, 92, 90, 87, 85};
#define NTV_SIZES ((int)(sizeof TV_SIZES / sizeof TV_SIZES[0]))
static int tv_pending;                 /* the TV connected while something else was on screen */

/* the Controllers screen as the TV's welcome */
static void tv_pads_open(void) {
    pads_open(-1, NULL);
    pads_tv = 1;
    pads_read();
    if (!pads_others()) pads_pair_start();     /* nothing to play with yet: look for one */
}

/* screens where the TV's welcome can open without getting in the way */
static int tv_can_open(void) {
    return G.screen == SCR_HOME || G.screen == SCR_GAMES || G.screen == SCR_RECENT;
}

/* ember-hwd switched the picture to the TV (on) or back (off) */
static void tv_connected(int on) {
    tv_pending = 0;
    if (!on) {
        if (G.screen == SCR_PADS && pads_tv) pads_close();
        return;
    }
    if (!pref_int("ember/tv_pair", 1)) return;
    if (tv_can_open()) tv_pads_open();
    else tv_pending = 1;                        /* after the start-up animation, the setup wizard... */
}

/* every second (from hdmi_check) */
static void tv_tick(void) {
    if (!tv_pending) return;
    if (!hdmi_active()) { tv_pending = 0; return; }
    if (G.screen == SCR_HOME) { tv_pending = 0; tv_pads_open(); }
}

/* the picture again, after a TV setting changed (size: the frame texture) */
static void tv_video_redo(void) {
    if (!hdmi_active()) return;
    video_down();
    if (video_up() != 0) G.running = 0;
}

/* Settings > TV: the value shown beside an item (0: not a TV item) */
static int tv_set_value(int item, char *val, size_t n) {
    switch (item) {
    case SET_TVLAYOUT:
        snprintf(val, n, "< %s >", tr(pref_int("ember/tv_layout", 1) ? "On" : "Off"));
        return 1;
    case SET_TVSIZE: {
        int s = pref_int("ember/tv_size", 100);
        if (s >= 100) snprintf(val, n, "< %s >", tr("Whole screen"));
        else snprintf(val, n, "< %d%% >", s);
        return 1;
    }
    case SET_TVPAIR:
        snprintf(val, n, "< %s >", tr(pref_int("ember/tv_pair", 1) ? "Show controllers" : "Do nothing"));
        return 1;
    }
    return 0;
}

/* Settings > TV: LEFT/RIGHT (d) or A (d = 1) on an item (0: not a TV item) */
static int tv_set_change(int item, int d) {
    switch (item) {
    case SET_TVLAYOUT:
        pref_set_int("ember/tv_layout", !pref_int("ember/tv_layout", 1));
        if (hdmi_active()) theme_apply(theme_sel);         /* the text's size, from now */
        else toast("Used when a TV is connected");
        return 1;
    case SET_TVSIZE: {
        int s = pref_int("ember/tv_size", 100), k = 0;
        for (int i = 0; i < NTV_SIZES; i++) if (TV_SIZES[i] == s) k = i;
        k = (k + NTV_SIZES + d) % NTV_SIZES;               /* RIGHT: smaller */
        pref_set_int("ember/tv_size", TV_SIZES[k]);
        if (hdmi_active()) tv_video_redo();
        else toast("Used when a TV is connected");
        return 1;
    }
    case SET_TVPAIR:
        pref_set_int("ember/tv_pair", !pref_int("ember/tv_pair", 1));
        return 1;
    }
    return 0;
}

/* a game's picture on the TV shown smaller (Settings > TV > Picture size): a
   RetroArch custom viewport (in the TV mode's pixels, tvw x tvh) of the
   game's own shape, centred in that % of the screen. 0: fill as usual (no
   TV, whole screen, or the TV's mode isn't known). N64 and Dreamcast run in
   their widescreen modes on a TV (16:9); PSP is close to 16:9 by itself. */
static int tv_game_viewport(int sys, int tvw, int tvh, SDL_Rect *r) {
    int s = pref_int("ember/tv_size", 100);
    if (!hdmi_active() || s >= 100 || s < 80 || tvw <= 0 || tvh <= 0 || sys < 0 || sys >= G.nsys) return 0;
    int aw = tvw * s / 100, ah = tvh * s / 100, w = 4, h = 3, tv = 1;
    const char *core = G.systems[sys].core;
    if (!strcmp(core, "mupen64plus_next") || !strcmp(core, "flycast")) { w = 16; h = 9; }
    else native_size(G.systems[sys].id, &w, &h, &tv);
    double a = (double)w / h;
    if ((double)aw / ah > a) aw = (int)lround(ah * a);
    else ah = (int)lround(aw / a);
    r->w = aw; r->h = ah;
    r->x = (tvw - aw) / 2; r->y = (tvh - ah) / 2;
    return 1;
}
