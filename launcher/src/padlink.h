/* Settings > Controls > Use as a PC controller: the handheld plays as a
 * controller for a computer, over a USB-C cable (a wired Xbox 360 controller)
 * or Bluetooth (like an Xbox Series controller).
 *
 * ember-gamepad sets the port or the radio up and ember-gamepadd reads the
 * buttons; it takes them for itself, so this screen gets none until it ends:
 * M + B held for a second, or an error. How it goes is in /run/ember-gamepad
 * (mode, state, what). Once a computer is connected the screen goes dim, and
 * the handheld doesn't go to sleep by itself.
 *
 * prefs: ember/padlink_places (0 buttons by label, 1 by place),
 *        ember/padlink_dpad (0 d-pad, 1 left stick)
 * Included by main.c after netextra.h.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_DESKTOP
#define PL_STATUS "/run/ember-gamepad"
#define PL_PID    "/run/ember-gamepad.pid"
#define PL_DIM_MS 20000

static struct {
    int sel, on, bt, connected, dimmed;
    Uint32 grace, next, since;           /* just started; next look at the files; connected since */
    char what[128], err[128];
} pl;

/* the screen's light, without touching the saved brightness */
static void pl_dim(int dim) {
    char dir[PATH_LEN], p[PATH_LEN + 32];
    int max;
    if (dim == pl.dimmed) return;
    pl.dimmed = dim;
    if (G.bright < 1 || !backlight(dir, sizeof dir, &max)) return;
    int lo = backlight_min(max), pct = dim && G.bright > 15 ? 15 : G.bright;
    snprintf(p, sizeof p, "%s/brightness", dir);
    write_int_file(p, lo + (int)((long)(max - lo) * pct * pct / 10000));
}

static void pl_refresh(void) {
    Uint32 t = SDL_GetTicks();
    if (t < pl.next) return;
    pl.next = t + 200;
    int pid = read_int_file(RP(PL_PID), 0), was = pl.on;
    char state[24] = "";
    FILE *f = fopen(RP(PL_STATUS), "r");
    if (f) {
        char line[160];
        pl.what[0] = 0;
        while (fgets(line, sizeof line, f)) {
            trim(line);
            if (!strncmp(line, "mode=", 5)) pl.bt = !strcmp(line + 5, "bt");
            else if (!strncmp(line, "state=", 6)) snprintf(state, sizeof state, "%s", line + 6);
            else if (!strncmp(line, "what=", 5)) snprintf(pl.what, sizeof pl.what, "%s", line + 5);
        }
        fclose(f);
    }
    pl.on = pid > 0 && kill(pid, 0) == 0;
    if (pl.on) pl.grace = 0;
    else if (pl.grace && t < pl.grace) pl.on = 1;         /* on its way */
    if (pl.on && !pl.grace && !strcmp(state, "stopping")) pl.on = 0;     /* only putting Bluetooth back */
    int con = pl.on && !strcmp(state, "connected");
    if (con && !pl.connected) pl.since = t;
    pl.connected = con;
    if (!strcmp(state, "error")) {
        snprintf(pl.err, sizeof pl.err, "%s", pl.what);
        if (!pl.on) unlink(RP(PL_STATUS));
    }
    if (con) G.last_input = t;                            /* being played: no sleep */
    pl_dim(con && t - pl.since > PL_DIM_MS);
    if (was && !pl.on) { G.last_input = t; G.held = A_NONE; }
}

static void padlink_open(void) {
    pl.next = pl.grace = 0;
    pl.err[0] = 0;
    G.screen = SCR_PADLINK;
    pl_refresh();
}

/* the launcher started again while it runs: only this screen */
static void padlink_boot(void) {
    int pid = read_int_file(RP(PL_PID), 0);
    if (pid > 0 && kill(pid, 0) == 0) padlink_open();
}

static void pl_start(int bt) {
    char cmd[160];
    snprintf(cmd, sizeof cmd, "setsid ember-gamepad %s%s%s >>/tmp/ember-gamepad.log 2>&1 &", bt ? "bt" : "usb",
             pref_int("ember/padlink_places", 0) ? " --places" : "", pref_int("ember/padlink_dpad", 0) ? " --dpad-stick" : "");
    unlink(RP(PL_STATUS));
    pl.err[0] = pl.what[0] = 0;
    pl.bt = bt;
    pl.on = 1;
    pl.connected = 0;
    pl.grace = SDL_GetTicks() + 3000;
    if (system(cmd)) {}
}

static void pl_draw_pad(int cx, int y, int lit) {
    Col c = lit ? C_ACCENT : C_PANEL, k = lit ? C_DARK : C_DIM;
    fill_round(cx - 75, y, 150, 84, 30, c);
    fill_round(cx - 53, y + 37, 34, 10, 3, k);            /* d-pad */
    fill_round(cx - 41, y + 25, 10, 34, 3, k);
    fill_disc(cx + 36, y + 28, 6, k);
    fill_disc(cx + 36, y + 56, 6, k);
    fill_disc(cx + 22, y + 42, 6, k);
    fill_disc(cx + 50, y + 42, 6, k);
}

static void draw_padlink(void) {
    pl_refresh();
    draw_header("Use as a PC controller");
    int cx = SCREEN_W / 2, w = SCREEN_W - 60;
    if (pl.on) {
        wrap_center = 1;
        pl_draw_pad(cx, 68, pl.connected);
        const char *big = pl.connected ? "Connected to the computer" : pl.grace ? "Starting..." : pl.bt ? "Waiting for a computer" : "Plug the cable into the computer";
        if (pl.connected && pl.bt && pl.what[0]) {
            char m[200];
            snprintf(m, sizeof m, tr("Connected to %s"), pl.what);
            draw_text(G.f_med, m, cx, 172, C_ACCENT2, 1, w);
        } else draw_text(G.f_med, big, cx, 172, pl.connected ? C_ACCENT2 : C_TEXT, 1, w);
        const char *more;
        if (pl.connected && pl.bt) more = "Your games see an Xbox controller. M is the Xbox button. One device at a time: to use another, turn off Bluetooth on this one first.";
        else if (pl.connected) more = "Your games see an Xbox controller. M is the Xbox button. The screen goes dim while you play.";
        else if (pl.bt) more = "On the computer, open Bluetooth, look for a device whose name starts with Ember and pair it. Next time, choose Connect there if it doesn't connect by itself.";
        else more = "Use a USB-C cable that carries data, straight into the computer. The handheld charges while you play.";
        draw_wrapped(G.f_small, tr(more), 30, 212, w, 26, 0, 4, C_DIM);
        wrap_center = 0;
        draw_footer("Hold M + B to stop, or M + START for 3 seconds");
        SDL_Delay(40);                                     /* nothing moves here: save the battery */
        return;
    }
    const char *names[4] = {"Connect with a USB-C cable", "Connect over Bluetooth", "Buttons", "D-pad acts as"};
    const char *vals[4] = {"", "",
        pref_int("ember/padlink_places", 0) ? "< By place, like an Xbox pad >" : "< By name: A is A >",
        pref_int("ember/padlink_dpad", 0) ? "< Left stick >" : "< D-pad >"};
    for (int i = 0; i < 4; i++) {
        int y = 58 + i * 54, sel = i == pl.sel;
        fill_round(12, y, SCREEN_W - 28, 48, 12, sel ? C_ACCENT : C_PANEL);
        draw_text(G.f_med, names[i], 30, y + 10, sel ? C_DARK : C_TEXT, 0, SCREEN_W - 60);
        if (vals[i][0]) draw_text(G.f_small, vals[i], SCREEN_W - 34, y + 14, sel ? C_DARK : C_DIM, 2, SCREEN_W / 2);
    }
    static const char *const about[4] = {
        "The least delay, and it charges as you play. The computer sees a wired Xbox controller.",
        "No cable. Controllers and headphones connected to this handheld disconnect until you stop.",
        "By name, A here is A in the game. By place, the bottom button is A, as on an Xbox pad.",
        "Without sticks on this handheld, some PC games only move when the D-pad acts as the left stick."};
    wrap_center = 1;
    draw_wrapped(G.f_small, tr(pl.err[0] ? pl.err : about[pl.sel]), 30, 284, w, 24, 0, 3, pl.err[0] ? C_ACCENT2 : C_DIM);
    wrap_center = 0;
    draw_footer(pl.sel < 2 ? "A  start     B  back" : "LEFT/RIGHT  change     B  back");
}

static void padlink_input(enum Action a) {
    if (pl.on) return;                                     /* (a TV remote or the companion app: M + B ends it) */
    if (a == A_NONE) return;
    if (a == A_BACK) { G.screen = SCR_SETTINGS; return; }
    pl.err[0] = 0;
    if (a == A_UP) pl.sel = (pl.sel + 3) % 4;
    if (a == A_DOWN) pl.sel = (pl.sel + 1) % 4;
    if (pl.sel < 2) { if (a == A_OK) pl_start(pl.sel); return; }
    if (a == A_OK || a == A_LEFT || a == A_RIGHT) {
        const char *p = pl.sel == 2 ? "ember/padlink_places" : "ember/padlink_dpad";
        pref_set_int(p, !pref_int(p, 0));
    }
}
#endif /* !EMBER_DESKTOP */
