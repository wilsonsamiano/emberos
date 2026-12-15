/* ---------- Device care (handhelds) ----------
 *
 * - Settings > System > Check the games card: restarts and has fsck.exfat
 *   check and repair the ROMS partition before it is mounted (S05roms; like
 *   Knulli's Disk Check). The row shows the last result, from
 *   DATA/logs/card-check.log.
 * - Settings > System > Reset settings: ember-reset moves ROMS/.ember aside
 *   (nothing deleted), keeps the player's own things and restarts.
 * - Settings > Controls > Calibrate sticks: the centre and edges of each
 *   stick, for ember-padd (DATA/stick-cal.txt), like muOS's joystick
 *   calibration. While the screen is open /run/ember-stickcal makes ember-padd
 *   pass the sticks through uncalibrated.
 * Both restarts want A twice: the first press says what happens.
 * Included by main.c after the Settings code.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

static Uint32 dc_armed_at;
static int dc_armed_item = -1;

/* A pressed once: arm; again within 4 s: go */
static int dc_second_press(int item, const char *first_msg) {
    Uint32 t = SDL_GetTicks();
    if (dc_armed_item == item && t - dc_armed_at < 4000) { dc_armed_item = -1; return 1; }
    dc_armed_item = item;
    dc_armed_at = t;
    toast(first_msg);
    G.toast_until = t + 4000;
    return 0;
}

/* the row's value: the last check */
static void cardcheck_value(char *out, size_t n) {
    char p[PATH_LEN + 48], when[32] = "", line[160];
    snprintf(p, sizeof p, "%s/logs/card-check.log", G.data_dir);
    FILE *f = fopen(p, "r");
    if (!f) { snprintf(out, n, "%s", tr("Never checked")); return; }
    int rc = -1;
    if (fgets(line, sizeof line, f)) snprintf(when, sizeof when, "%.10s", line);
    while (fgets(line, sizeof line, f)) if (!strncmp(line, "result: ", 8)) { rc = atoi(line + 8); break; }
    fclose(f);
    const char *what = rc == 0 ? tr("No problems") : rc == 1 ? tr("Repaired") : tr("Problems left: see logs/card-check.log");
    snprintf(out, n, "%s (%s)", what, when);
}

static void cardcheck_go(void) {
    if (!dc_second_press(SET_CARDCHECK, "Press A again to restart and check the card (a minute or two)")) return;
    if (mkdir("/var/lib/ember", 0755) != 0 && errno != EEXIST) { toast("Couldn't set up the check"); return; }
    FILE *f = fopen("/var/lib/ember/card-check", "w");
    if (!f) { toast("Couldn't set up the check"); return; }
    fclose(f);
    power_action(2);
}

static void reset_go(void) {
    if (!dc_second_press(SET_RESET, "Press A again to reset Ember's settings and restart. Games, saves and play time stay.")) return;
    video_down();
    sync();
    char *argv[] = {"ember-reset", NULL};
    run_quiet(argv);                     /* restarts the console */
    G.running = 0;
}

/* ---- stick calibration ---- */
static const int SC_AXES[4] = {ABS_X, ABS_Y, ABS_RX, ABS_RY};
static struct {
    int fd;                              /* the built-in pad (padd's "H700 Gamepad") */
    int has[4], lo[4], hi[4];            /* the axes it has, and their ranges */
    int step;                            /* 0 hold still, 1 turn them round, 2 saved */
    Uint32 since;
    long sum[4];
    int nsum, centre[4], seen_min[4], seen_max[4];
} sc = {.fd = -1};

static int sc_value(int a) {
    struct input_absinfo ai;
    return sc.fd >= 0 && ioctl(sc.fd, EVIOCGABS(SC_AXES[a]), &ai) == 0 ? ai.value : 0;
}

static int sc_find_pad(void) {
    for (int k = 0; k < G.npads; k++) {
        char name[128] = "";
        if (ioctl(G.pads[k], EVIOCGNAME(sizeof name), name) < 0 || strcmp(name, "H700 Gamepad")) continue;
        return G.pads[k];
    }
    return -1;
}

static void stickcal_open(void) {
    memset(&sc, 0, sizeof sc);
    sc.fd = sc_find_pad();
    int any = 0;
    for (int a = 0; a < 4 && sc.fd >= 0; a++) {
        struct input_absinfo ai;
        if (ioctl(sc.fd, EVIOCGABS(SC_AXES[a]), &ai) == 0 && ai.maximum > ai.minimum) {
            sc.has[a] = 1; sc.lo[a] = ai.minimum; sc.hi[a] = ai.maximum; any = 1;
        }
    }
    if (!any) { sc.fd = -1; toast("This device has no analog sticks"); return; }
    FILE *f = fopen("/run/ember-stickcal", "w");    /* ember-padd: raw values from now */
    if (f) fclose(f);
    sc.step = 0;
    sc.since = SDL_GetTicks() + 700;                 /* ember-padd notices within 0.5 s */
    G.screen = SCR_STICKCAL;
}

static void stickcal_close(void) {
    unlink("/run/ember-stickcal");
    G.screen = SCR_SETTINGS;
}

static int stickcal_save(void) {
    char p[PATH_LEN + 32], tmp[PATH_LEN + 40];
    snprintf(p, sizeof p, "%s/stick-cal.txt", G.data_dir);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) return -1;
    for (int a = 0; a < 4; a++)
        if (sc.has[a] && sc.seen_min[a] < sc.centre[a] && sc.centre[a] < sc.seen_max[a])
            fprintf(f, "%d %d %d %d\n", SC_AXES[a], sc.centre[a], sc.seen_min[a], sc.seen_max[a]);
    if (fclose(f) != 0) return -1;
    return rename(tmp, p);
}

/* how far round the edge each axis has gone, 0-100: both ends at least
   60% of the way from the centre to the end of the range */
static int sc_progress(void) {
    int worst = 100;
    for (int a = 0; a < 4; a++) {
        if (!sc.has[a]) continue;
        int lo_span = sc.centre[a] - sc.lo[a], hi_span = sc.hi[a] - sc.centre[a];
        int pl = lo_span > 0 ? (int)(100L * (sc.centre[a] - sc.seen_min[a]) / lo_span) : 100;
        int ph = hi_span > 0 ? (int)(100L * (sc.seen_max[a] - sc.centre[a]) / hi_span) : 100;
        int p = (pl < ph ? pl : ph) * 100 / 60;
        if (p > 100) p = 100;
        if (p < worst) worst = p;
    }
    return worst;
}

static void sc_draw_stick(int cx, int cy, int r, int ax, int ay, const char *label) {
    fill_disc(cx, cy, r, C_PANEL);
    fill_disc(cx, cy, r - 3, C_BG);
    /* the area reached so far, as a box */
    if (sc.step >= 1 && sc.has[ax] && sc.has[ay]) {
        int x0 = cx + (sc.seen_min[ax] - (sc.lo[ax] + sc.hi[ax]) / 2) * r * 2 / (sc.hi[ax] - sc.lo[ax]);
        int x1 = cx + (sc.seen_max[ax] - (sc.lo[ax] + sc.hi[ax]) / 2) * r * 2 / (sc.hi[ax] - sc.lo[ax]);
        int y0 = cy + (sc.seen_min[ay] - (sc.lo[ay] + sc.hi[ay]) / 2) * r * 2 / (sc.hi[ay] - sc.lo[ay]);
        int y1 = cy + (sc.seen_max[ay] - (sc.lo[ay] + sc.hi[ay]) / 2) * r * 2 / (sc.hi[ay] - sc.lo[ay]);
        SDL_SetRenderDrawColor(G.ren, C_ACCENT_DIM.r, C_ACCENT_DIM.g, C_ACCENT_DIM.b, 255);
        SDL_Rect box = {x0, y0, x1 - x0, y1 - y0};
        SDL_RenderDrawRect(G.ren, &box);
    }
    if (sc.has[ax] && sc.has[ay]) {
        int x = cx + (sc_value(ax) - (sc.lo[ax] + sc.hi[ax]) / 2) * r * 2 / (sc.hi[ax] - sc.lo[ax]);
        int y = cy + (sc_value(ay) - (sc.lo[ay] + sc.hi[ay]) / 2) * r * 2 / (sc.hi[ay] - sc.lo[ay]);
        fill_disc(x, y, 9, C_ACCENT);
    }
    draw_text(G.f_small, label, cx, cy + r + 8, C_DIM, 1, 0);
}

static void draw_stickcal(void) {
    draw_header("Calibrate sticks");
    Uint32 t = SDL_GetTicks();
    const char *say = "";
    if (sc.step == 0) {
        say = "Let go of both sticks and leave them in the middle...";
        if ((Sint32)(t - sc.since) >= 0) {
            for (int a = 0; a < 4; a++) if (sc.has[a]) sc.sum[a] += sc_value(a);
            sc.nsum++;
            if (sc.nsum >= 60) {                 /* about a second of frames */
                for (int a = 0; a < 4; a++)
                    if (sc.has[a]) { sc.centre[a] = (int)(sc.sum[a] / sc.nsum); sc.seen_min[a] = sc.seen_max[a] = sc.centre[a]; }
                sc.step = 1;
            }
        }
    } else if (sc.step == 1) {
        for (int a = 0; a < 4; a++) {
            if (!sc.has[a]) continue;
            int v = sc_value(a);
            if (v < sc.seen_min[a]) sc.seen_min[a] = v;
            if (v > sc.seen_max[a]) sc.seen_max[a] = v;
        }
        say = sc_progress() < 100 ? "Now turn each stick slowly round its edge, two or three times."
                                  : "Done. Press A to save (or keep turning them).";
    } else say = "Saved. The sticks now use these settings, in games too.";
    draw_text(G.f_small, say, SCREEN_W / 2, 56, C_TEXT, 1, SCREEN_W - 30);
    int two = sc.has[2] || sc.has[3], r = two ? SCREEN_W / 7 : SCREEN_W / 6, cy = SCREEN_H / 2 + 6;
    if (two) {
        sc_draw_stick(SCREEN_W / 4, cy, r, 0, 1, "Left stick");
        sc_draw_stick(SCREEN_W * 3 / 4, cy, r, 2, 3, "Right stick");
    } else sc_draw_stick(SCREEN_W / 2, cy, r, 0, 1, "Stick");
    if (sc.step == 1) {
        int p = sc_progress(), w = SCREEN_W - 120;
        fill_round(60, SCREEN_H - 78, w, 8, 4, C_PANEL);
        if (p > 0) fill_round(60, SCREEN_H - 78, w * p / 100, 8, 4, C_ACCENT);
    }
    draw_footer(sc.step == 1 && sc_progress() >= 100 ? "A  save     X  start again     B  cancel" : sc.step == 2 ? "B  back" : "X  start again     B  cancel");
}

static void stickcal_input(enum Action a) {
    if (a == A_BACK) { stickcal_close(); return; }
    if (a == A_X) { int fd = sc.fd; stickcal_open(); (void)fd; return; }
    if (a == A_OK && sc.step == 1 && sc_progress() >= 100) {
        if (stickcal_save() == 0) { sc.step = 2; toast("Sticks calibrated"); }
        else toast("Couldn't save the calibration");
        unlink("/run/ember-stickcal");
    } else if (a == A_OK && sc.step == 2) stickcal_close();
}

static void stickcal_value(char *out, size_t n) {
    char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/stick-cal.txt", G.data_dir);
    struct stat st;
    snprintf(out, n, "%s", stat(p, &st) == 0 && st.st_size > 0 ? tr("Calibrated") : tr("Not yet"));
}
