/*
 * Settings > Controls > Stick lights (SCR_LIGHTS): the RGB lights round the
 * sticks of the RG40XX H, RG40XX V and RG CubeXX.
 *
 * ember-lights (rootfs-overlay/usr/bin) drives the lights' chip and keeps
 * them in step with the battery, the charger, the player and the game; this
 * page only writes its settings (DATA/lights/<name>, one number each) and
 * asks it to show them at once. Every second the launcher also writes the
 * theme's accent colour to DATA/lights/theme_rgb, for "Theme colour".
 *
 * Other handhelds have no such lights: the row says so and the page doesn't
 * open. EMBER_LIGHTS=1 shows it anyway (screenshots on a PC).
 *
 * Part of main.c (included after profiles.h: fill_disc, PROF_COLS).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/* the same order as ember-lights' "mode" */
enum { LM_OFF, LM_ONE, LM_PLAYER, LM_THEME, LM_BATTERY, LM_RAINBOW, LM_RAINBOW2, NLM };
static const char *LM_NAMES[NLM] = {"Off", "One colour", "Player's colour", "Theme colour", "Battery level", "Rainbow", "Rainbow, every light"};
static const char *LM_ABOUT[NLM] = {
    "The lights stay dark.",
    "The colour you pick below.",
    "The colour of who's playing (Settings > System > Who's playing). It changes when another player picks themselves.",
    "The main colour of your theme, so the lights match the screen.",
    "Green when full, through yellow, to red when nearly empty.",
    "All the lights fade through the colours together.",
    "Every light its own colour, going round the stick.",
};
/* ember-lights' COLORS, same order */
#define NLCOL 12
static const Col LCOLS[NLCOL] = {{255, 90, 30, 255}, {230, 30, 30, 255}, {255, 60, 140, 255}, {170, 60, 255, 255}, {60, 90, 255, 255}, {40, 170, 255, 255},
                                 {0, 200, 180, 255}, {40, 220, 60, 255}, {170, 240, 20, 255}, {255, 200, 0, 255}, {255, 255, 255, 255}, {255, 140, 80, 255}};
static const char *LCOL_NAMES[NLCOL] = {"Ember", "Red", "Pink", "Purple", "Blue", "Sky blue", "Teal", "Green", "Lime", "Yellow", "White", "Peach"};
static const char *LSPEED_NAMES[3] = {"Slow", "Medium", "Fast"};

/* LTR_, not LR_: winuser.h has LR_COLOR */
enum { LTR_MODE, LTR_COLOR, LTR_EFFECT, LTR_SPEED, LTR_BRIGHT, LTR_LOWBAT, LTR_CHARGE, LTR_INGAME, NLTR };
static int lights_sel;
static pf_pid lights_pid;
static int lights_again;          /* changed while ember-lights was still busy */

static int lights_here(void) {
    static int known = -1;
    if (known >= 0) return known;
    const char *e = getenv("EMBER_LIGHTS");
    if (e && *e) return known = atoi(e) != 0;
    known = 0;
#if !defined(_WIN32) && !defined(__ANDROID__) && !defined(EMBER_DESKTOP)
    char id[96] = "";
    FILE *f = fopen("/proc/device-tree/rocknix-dt-id", "r");
    if (f) { size_t n = fread(id, 1, sizeof id - 1, f); id[n] = 0; fclose(f); }
    known = strstr(id, "rg40xx-h") || strstr(id, "rg40xx-v") || strstr(id, "rgcubexx");
#endif
    return known;
}

static int lights_mode(void) { int m = pref_int("lights/mode", LM_PLAYER); return m >= 0 && m < NLM ? m : LM_PLAYER; }

/* the row in Settings > Controls */
static const char *lights_value(void) {
    static char b[64];
    if (!lights_here()) return "None on this handheld";
    int m = lights_mode();
    if (m == LM_ONE) snprintf(b, sizeof b, "%s", LCOL_NAMES[pref_int("lights/color", 0) % NLCOL]);
    else snprintf(b, sizeof b, "%s", LM_NAMES[m]);
    return b;
}

/* ember-lights shows the settings now (one at a time; another change in the
   meantime runs it again once it's done) */
static void lights_apply(void) {
    if (!lights_here()) return;
    if (lights_pid > 0) { lights_again = 1; return; }
    char *argv[] = {"ember-lights", "apply", NULL};
    pf_pid p = pf_spawn(argv, PF_QUIET | PF_NO_INPUT);
    lights_pid = p > 0 ? p : 0;
}

/* every second (main loop): reap ember-lights, and keep the theme's colour
   where it reads it */
static void lights_tick(void) {
    if (!lights_here()) return;
    int code;
    if (lights_pid > 0 && pf_done(lights_pid, &code)) {
        lights_pid = 0;
        if (lights_again) { lights_again = 0; lights_apply(); }
    }
    static Col last;
    static int written;
    if (written && col_same(last, C_ACCENT)) return;
    char p[PATH_LEN + 32], v[32];
    snprintf(p, sizeof p, "%s/lights", G.data_dir);
    pf_mkdir(p);
    snprintf(p, sizeof p, "%s/lights/theme_rgb", G.data_dir);
    snprintf(v, sizeof v, "%d %d %d\n", C_ACCENT.r, C_ACCENT.g, C_ACCENT.b);
    FILE *f = fopen(p, "w");
    if (f) { fputs(v, f); fclose(f); }
    last = C_ACCENT;
    written = 1;
}

static void lights_open(void) {
    if (!lights_here()) { toast("This handheld has no stick lights. The RG40XX H, RG40XX V and RG CubeXX do."); return; }
    lights_sel = 0;
    G.screen = SCR_LIGHTS;
}

/* rows that do nothing with the lights as they are now are shown dim */
static int lights_row_used(int r) {
    int m = lights_mode(), colour = m >= LM_ONE && m <= LM_BATTERY;
    switch (r) {
    case LTR_COLOR: return m == LM_ONE;
    case LTR_EFFECT: return colour;
    case LTR_SPEED: return m == LM_RAINBOW || m == LM_RAINBOW2 || (colour && pref_int("lights/effect", 0) == 1);
    case LTR_MODE: return 1;
    default: return m != LM_OFF;
    }
}

static Col lights_colour_now(void) {
    int m = lights_mode();
    if (m == LM_ONE) return LCOLS[pref_int("lights/color", 0) % NLCOL];
    if (m == LM_PLAYER) return nprof ? PROF_COLS[profs[prof_cur].color % NPROF_COLS] : PROF_COLS[0];
    if (m == LM_THEME) return C_ACCENT;
    if (m == LM_BATTERY) {
        int chg, p = battery_percent(&chg);
        if (p > 100) p = 100;
        if (p < 0) p = 0;
        return p >= 50 ? (Col){(Uint8)(255 * (100 - p) / 50), 220, 0, 255} : (Col){255, (Uint8)(220 * p / 50), 0, 255};
    }
    return C_DIM;
}

static void draw_lights(void) {
    draw_header("Stick lights");
    static const char *names[NLTR] = {"Lights", "Colour", "Effect", "Speed", "Brightness", "Low battery", "While charging", "In games"};
    int y0 = 50, rh = 36, m = lights_mode();
    for (int r = 0; r < NLTR; r++) {
        int y = y0 + r * rh, sel = r == lights_sel, used = lights_row_used(r);
        fill_round(12, y, SCREEN_W - 28, rh - 4, 12, sel ? C_ACCENT : C_PANEL);
        hot_add(12, y, SCREEN_W - 28, rh - 4, r, lights_sel, A_DOWN, A_UP, 1);
        Col tc = sel ? C_DARK : used ? C_TEXT : C_DIM, vc = sel ? C_DARK : C_DIM;
        draw_text(G.f_med, names[r], 30, y + 2, tc, 0, 0);
        char v[64] = "";
        switch (r) {
        case LTR_MODE: snprintf(v, sizeof v, "< %s >", LM_NAMES[m]); break;
        case LTR_COLOR: snprintf(v, sizeof v, "< %s >", LCOL_NAMES[pref_int("lights/color", 0) % NLCOL]); break;
        case LTR_EFFECT: snprintf(v, sizeof v, "< %s >", pref_int("lights/effect", 0) == 1 ? "Breathe" : "Steady"); break;
        case LTR_SPEED: snprintf(v, sizeof v, "< %s >", LSPEED_NAMES[pref_int("lights/speed", 1) % 3]); break;
        case LTR_BRIGHT: snprintf(v, sizeof v, "< %d%% >", pref_int("lights/bright", 60)); break;
        case LTR_LOWBAT: snprintf(v, sizeof v, "< %s >", pref_int("lights/lowbat", 1) ? "Flash red" : "No change"); break;
        case LTR_CHARGE: snprintf(v, sizeof v, "< %s >", pref_int("lights/charging", 1) ? "Show the charge" : "No change"); break;
        case LTR_INGAME: snprintf(v, sizeof v, "< %s >", pref_int("lights/ingame", 1) ? "On" : "Off"); break;
        }
        int vx = SCREEN_W - 34;
        draw_text(G.f_med, v, vx, y + 2, vc, 2, 0);
        /* a swatch of the colour the lights have now (where it is one colour) */
        if ((r == LTR_MODE && m >= LM_ONE && m <= LM_BATTERY) || (r == LTR_COLOR && m == LM_ONE)) {
            int tw = 0;
            TTF_SizeUTF8(G.f_med, v, &tw, NULL);
            Col c = r == LTR_COLOR ? LCOLS[pref_int("lights/color", 0) % NLCOL] : lights_colour_now();
            fill_disc(vx - tw - 18, y + (rh - 4) / 2, 11, sel ? C_DARK : C_BG);   /* a ring, seen on any row */
            fill_disc(vx - tw - 18, y + (rh - 4) / 2, 9, c);
        }
    }
    const char *about;
    switch (lights_sel) {
    case LTR_MODE: about = LM_ABOUT[m]; break;
    case LTR_COLOR: about = "Used with \"One colour\"."; break;
    case LTR_EFFECT: about = "Steady, or slowly fading in and out."; break;
    case LTR_SPEED: about = "How fast the lights breathe or the rainbow turns."; break;
    case LTR_BRIGHT: about = "Brighter lights use a little more battery."; break;
    case LTR_LOWBAT: about = "When the battery gets low (Settings > Battery & charging > Low battery warning), the lights breathe red, whatever they show."; break;
    case LTR_CHARGE: about = "On the charger the lights breathe slowly in the battery's colour, and stay green once it is full."; break;
    default: about = "Off: the lights go dark while you play, and come back in the menus."; break;
    }
    draw_wrapped(G.f_small, about, 30, y0 + NLTR * rh + 6, SCREEN_W - 60, 22, 0, 4, C_DIM);
    draw_footer("LEFT/RIGHT  change     B  back");
}

static void lights_change(int d) {
    int v;
    switch (lights_sel) {
    case LTR_MODE: pref_set_int("lights/mode", (lights_mode() + d + NLM) % NLM); break;
    case LTR_COLOR:
        v = (pref_int("lights/color", 0) + d + NLCOL) % NLCOL;
        if (lights_mode() != LM_ONE) pref_set_int("lights/mode", LM_ONE);   /* picking a colour means using it */
        pref_set_int("lights/color", v);
        break;
    case LTR_EFFECT: pref_set_int("lights/effect", !pref_int("lights/effect", 0)); break;
    case LTR_SPEED: pref_set_int("lights/speed", (pref_int("lights/speed", 1) + d + 3) % 3); break;
    case LTR_BRIGHT:
        v = pref_int("lights/bright", 60) + d * 10;
        if (v < 10) v = 10;
        if (v > 100) v = 100;
        pref_set_int("lights/bright", v);
        break;
    case LTR_LOWBAT: pref_set_int("lights/lowbat", !pref_int("lights/lowbat", 1)); break;
    case LTR_CHARGE: pref_set_int("lights/charging", !pref_int("lights/charging", 1)); break;
    case LTR_INGAME: pref_set_int("lights/ingame", !pref_int("lights/ingame", 1)); break;
    }
    lights_apply();
}

static void lights_input(int a) {
    if (a == A_UP) lights_sel = (lights_sel + NLTR - 1) % NLTR;
    if (a == A_DOWN) lights_sel = (lights_sel + 1) % NLTR;
    if (a == A_LEFT) lights_change(-1);
    if (a == A_RIGHT || a == A_OK) lights_change(1);
    if (a == A_BACK) G.screen = SCR_SETTINGS;
}
