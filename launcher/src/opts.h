/* ---------- Options: everything a screen does with its extra buttons (X, Y,
   START, SELECT, L/R, R2), as a list. Holding OK on a TV remote opens it
   (ember-padd sends BTN_TRIGGER_HAPPY6, the launcher's A_OPTS), so a remote
   with only arrows, OK and Back reaches all of the launcher. Choosing an
   entry hands the screen the button it stands for. Screens without a list of
   their own take the hold as X (a game list: the game's menu).

   Included into main.c after the apps (it reads their state). ---------- */

#define MAX_OPTS 10
static struct { char label[64]; enum Action a; } opt_items[MAX_OPTS];
static int opt_n, opt_sel, opt_on;
static char opt_title[48];

static void opt_add(const char *label, enum Action a) {
    if (opt_n >= MAX_OPTS) return;
    snprintf(opt_items[opt_n].label, sizeof opt_items[opt_n].label, "%s", tr(label));
    opt_items[opt_n].a = a;
    opt_n++;
}

/* the list for the screen in front; 0 when it has none */
static int opts_build(void) {
    opt_n = opt_sel = 0;
    switch (G.screen) {
    case SCR_CALENDAR:
        if (cal_ed_open) return 0;
        snprintf(opt_title, sizeof opt_title, "%s", tr("Calendar"));
        if (cal_detail >= 0) {
            if (cal_ev[cal_detail].src != 0) return 0;
            opt_add("Edit this event", A_OK);
            opt_add("Delete this event", A_X);
            return opt_n;
        }
        opt_add("New event", A_X);
        opt_add("Go to today", A_Y);
        opt_add("Next view (Day, Week, Month, Year, Agenda)", A_PGDN);
        opt_add("Previous view", A_PGUP);
        opt_add("Display mode (the screen stays on)", A_MENU);
        opt_add(cal_week_start() ? "Weeks start on Sunday" : "Weeks start on Monday", A_SEARCH);
        return opt_n;
    case SCR_CLOCK:
        if (clk_edit >= 0 || world_pick >= 0) return 0;
        snprintf(opt_title, sizeof opt_title, "%s", tr(CLK_TABS[clk_tab]));
        switch (clk_tab) {
        case 0:
            opt_add(clk_24h() ? "Use a 12-hour clock" : "Use a 24-hour clock", A_Y);
            if (clk_sel < nworld) opt_add("Remove this city", A_X);
            break;
        case 1:
            if (clk_sel < nalarms) {
                opt_add("Turn this alarm on or off", A_Y);
                opt_add("Delete this alarm", A_X);
            }
            break;
        case 2:
            if (tm_state == 0) opt_add("Quick times (1, 3, 5, 10 min...)", A_Y);
            else {
                if (tm_state == 1) opt_add("Add a minute", A_Y);
                opt_add("Stop the timer", A_X);
            }
            break;
        default:
            if (sw_state == 1) opt_add("Lap", A_X);
            else if (sw_state == 2) opt_add("Reset", A_X);
            break;
        }
        opt_add("Next tab", A_PGDN);
        opt_add("Previous tab", A_PGUP);
        return opt_n;
    case SCR_PHOTOS:
        snprintf(opt_title, sizeof opt_title, "%s", tr("Photos"));
        if (ph_frame) {
            opt_add("Clock on or off", A_Y);
            return opt_n;
        }
        if (ph_view >= 0) {
            opt_add("Start the photo frame from this photo", A_MENU);
            return opt_n;
        }
        opt_add("Start the photo frame", A_MENU);
        opt_add(pref_int("ember/frame_shuffle", 1) ? "Shuffle: on (turn off)" : "Shuffle: off (turn on)", A_X);
        opt_add("Time per photo", A_Y);
        opt_add(pref_int("ember/frame_fill", 1) ? "Fill the screen: on (turn off)" : "Fill the screen: off (turn on)", A_CANCEL);
        return opt_n;
    case SCR_HOME:
        snprintf(opt_title, sizeof opt_title, "Ember OS");
        opt_add("Search every console", A_SEARCH);
        opt_add("Switch to a recent game", A_CANCEL);
        opt_add("Sleep, restart, power off", A_MENU);
        return opt_n;
    default:
        return 0;
    }
}

static void handle(enum Action a);
static void opts_open(void) {
    if (opts_build() > 0) opt_on = 1;
    else handle(A_X);                         /* no list here: the hold is X */
}

static void opts_input(enum Action a) {
    if (a == A_UP) opt_sel = (opt_sel + opt_n - 1) % opt_n;
    if (a == A_DOWN) opt_sel = (opt_sel + 1) % opt_n;
    if (a == A_BACK || a == A_OPTS) opt_on = 0;
    if (a == A_OK) {
        opt_on = 0;
        handle(opt_items[opt_sel].a);
    }
}

static void draw_opts(void) {
    if (!opt_on) return;
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 150});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    int row = 42, w = 560, h = 64 + opt_n * row + 8, x = (SCREEN_W - w) / 2, y = (SCREEN_H - 34 - h) / 2;
    fill_round(x, y, w, h, 18, C_PANEL);
    draw_text(G.f_med, opt_title, SCREEN_W / 2, y + 14, C_ACCENT2, 1, w - 40);
    for (int i = 0; i < opt_n; i++) {
        int yy = y + 56 + i * row, sel = i == opt_sel;
        hot_add(x + 12, yy, w - 24, row - 4, i, opt_sel, A_DOWN, A_UP, 1);
        if (sel) fill_round(x + 12, yy, w - 24, row - 4, 10, C_ACCENT);
        draw_text_fit(opt_items[i].label, x + 30, yy + (row - 4 - 26) / 2, sel ? C_DARK : C_TEXT, 0, w - 60);
    }
    draw_footer("A  choose     B  close");
}
