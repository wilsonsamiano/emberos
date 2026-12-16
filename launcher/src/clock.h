/* ---------- Clock: the time and other cities, alarms, a timer and a stopwatch.
 *
 * Included into main.c (it uses the launcher's drawing and settings).
 * Saved in DATA/ember/clock.cfg (alarms) and prefs (12/24 h, cities).
 *
 * Alarms ring in the launcher, from sleep too: the next alarm (or the timer's
 * end) is written to /run/ember-wake-at and ember-hwd sets the clock chip to
 * wake the device then. In a game the alarm shows as a message (RetroArch has
 * the sound card), and the timer and stopwatch keep going while asleep.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#define MAX_ALARMS 12
#define MAX_LAPS 99
#define MAX_WORLD 4
#define RING_MAX_S 600                 /* an alarm nobody stops ends after 10 minutes */
#define RAMP_FROM 15                   /* an alarm starts quiet (volume %)... */
#define RAMP_S 90.0                    /* ...and gets to 100% over this many seconds */

typedef struct {
    int on, h, m;
    int days;                          /* bit 0 Sunday .. bit 6 Saturday; 0 = once */
    int sound;                         /* index into ALARM_SOUNDS */
    int snooze;                        /* minutes */
    char label[40];
    time_t snooze_at;                  /* ringing again then (0 = not snoozed) */
} Alarm;

static const char *ALARM_SOUNDS[] = {"alarm-beeps", "alarm-chime", "alarm-rise"};
static const char *ALARM_SOUND_NAMES[] = {"Beeps", "Chime", "Rising"};
#define NSOUNDS 3
static const int SNOOZES[] = {5, 9, 10, 15, 20};
#define NSNOOZES 5
static const char *DAY_LETTER[7] = {"S", "M", "T", "W", "T", "F", "S"};
static const char *DAY_SHORT[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char *CLK_TABS[4] = {"Clock", "Alarms", "Timer", "Stopwatch"};

static Alarm alarms[MAX_ALARMS];
static int nalarms, clk_loaded;
static int clk_tab, clk_sel, clk_top;
static int clk_edit = -1, clk_efield, clk_eday;   /* editing alarm clk_edit */
static int clk_new;                                /* the alarm being edited was just added */
static enum Screen clk_ret = SCR_HOME;

static int world[MAX_WORLD], nworld;
static int world_pick = -1;                        /* choosing a city: index into TZONES */

static int tm_hms[3] = {0, 5, 0}, tm_field = 1;    /* timer set to 5 minutes */
static int tm_state;                               /* 0 set, 1 running, 2 paused */
static double tm_end, tm_left;                     /* boot-clock end; seconds left when paused */
static int tm_total;

static int sw_state;                               /* 0 reset, 1 running, 2 stopped */
static int clk_tabf;                               /* the tabs have the focus: LEFT/RIGHT switch tabs (a TV remote's way) */
static double sw_start, sw_acc, laps[MAX_LAPS];
static int nlaps;

static int ring_kind;                              /* 0 none, 1 alarm, 2 timer */
static int ring_alarm = -1;
static double ring_since, ring_next_sound;
static int ring_prev_vol = -1;
static int ring_ramp_vol = -1;                      /* the level the rise set last; -1 not rising */
static time_t clk_last_check;
static char clk_ingame_msg[160];
static double clk_ingame_until, clk_ingame_next;

/* seconds since boot, counting time asleep (the timer and stopwatch keep going) */
static double boot_now(void) {
    struct timespec t;
#ifdef CLOCK_BOOTTIME
    if (clock_gettime(CLOCK_BOOTTIME, &t) == 0) return t.tv_sec + t.tv_nsec / 1e9;
#endif
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static int clk_24h(void) { return pref_int("ember/clock_24h", 0); }

static void clk_fmt_hm(int h, int m, char *buf, size_t n) {
    if (clk_24h()) snprintf(buf, n, "%02d:%02d", h, m);
    else snprintf(buf, n, "%d:%02d %s", h % 12 ? h % 12 : 12, m, h < 12 ? "AM" : "PM");
}

static void clk_fmt_dur(double s, char *buf, size_t n, int tenths) {
    if (s < 0) s = 0;
    long t = (long)s;
    int h = (int)(t / 3600), m = (int)(t / 60 % 60), sec = (int)(t % 60);
    if (tenths) {
        int cs = (int)((s - (double)t) * 100);
        if (h) snprintf(buf, n, "%d:%02d:%02d.%02d", h, m, sec, cs);
        else snprintf(buf, n, "%02d:%02d.%02d", m, sec, cs);
    } else if (h) snprintf(buf, n, "%d:%02d:%02d", h, m, sec);
    else snprintf(buf, n, "%02d:%02d", m, sec);
}

static void clk_days_text(int days, char *buf, size_t n) {
    if (!days) { snprintf(buf, n, "%s", tr("Once")); return; }
    if (days == 0x7f) { snprintf(buf, n, "%s", tr("Every day")); return; }
    if (days == 0x3e) { snprintf(buf, n, "%s", tr("Weekdays")); return; }
    if (days == 0x41) { snprintf(buf, n, "%s", tr("Weekends")); return; }
    buf[0] = 0;
    for (int d = 0; d < 7; d++)
        if (days & (1 << d)) {
            size_t l = strlen(buf);
            snprintf(buf + l, n - l, "%s%s", l ? " " : "", tr(DAY_SHORT[d]));
        }
}

/* ---- saving ---- */
static void clk_path(char *p, size_t n) { snprintf(p, n, "%s/ember/clock.cfg", G.data_dir); }

static void clk_save(void) {
    char p[PATH_LEN], tmp[PATH_LEN + 8], dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    pf_mkdir(G.data_dir);
    pf_mkdir(dir);
    clk_path(p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "# alarm on hour minute days(bits, Sunday = 1) sound snooze label\n");
    for (int i = 0; i < nalarms; i++) {
        Alarm *a = &alarms[i];
        fprintf(f, "alarm %d %d %d %d %d %d %s\n", a->on, a->h, a->m, a->days, a->sound, a->snooze, a->label);
    }
    if (fclose(f) == 0) rename(tmp, p); else unlink(tmp);
    /* cities */
    char w[256] = "";
    for (int i = 0; i < nworld; i++) {
        size_t l = strlen(w);
        snprintf(w + l, sizeof w - l, "%s%s", l ? "," : "", TZONES[world[i]]);
    }
    pref_set_str("ember/clock_world", w);
}

static void clk_load(void) {
    if (clk_loaded) return;
    clk_loaded = 1;
    char p[PATH_LEN], line[160];
    clk_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (f) {
        while (nalarms < MAX_ALARMS && fgets(line, sizeof line, f)) {
            Alarm a;
            memset(&a, 0, sizeof a);
            int used = 0;
            if (sscanf(line, "alarm %d %d %d %d %d %d %n", &a.on, &a.h, &a.m, &a.days, &a.sound, &a.snooze, &used) < 6) continue;
            if (a.h < 0 || a.h > 23 || a.m < 0 || a.m > 59) continue;
            a.days &= 0x7f;
            if (a.sound < 0 || a.sound >= NSOUNDS) a.sound = 0;
            if (a.snooze < 1 || a.snooze > 60) a.snooze = 10;
            if (used > 0) { snprintf(a.label, sizeof a.label, "%s", line + used); trim(a.label); }
            alarms[nalarms++] = a;
        }
        fclose(f);
    }
    char w[256];
    pref_str("ember/clock_world", w, sizeof w);
    nworld = 0;
    for (char *s = strtok(w, ","); s && nworld < MAX_WORLD; s = strtok(NULL, ","))
        for (int i = 0; i < NTZ; i++) if (!strcmp(s, TZONES[i])) { world[nworld++] = i; break; }
    clk_last_check = time(NULL);
}

/* ---- when alarms ring next ---- */
static time_t alarm_next(const Alarm *a, time_t after) {
    struct tm tm;
    localtime_r(&after, &tm);
    for (int d = 0; d < 8; d++) {
        struct tm c = tm;
        c.tm_mday += d;
        c.tm_hour = a->h; c.tm_min = a->m; c.tm_sec = 0;
        c.tm_isdst = -1;
        time_t t = mktime(&c);
        if (t <= after) continue;
        struct tm chk;
        localtime_r(&t, &chk);
        if (!a->days || (a->days & (1 << chk.tm_wday))) return t;
    }
    return 0;
}

/* the soonest thing that must wake the device: for ember-hwd */
static void clk_write_wake(void) {
    if (DESKTOP) return;
    time_t now = time(NULL), best = 0;
    for (int i = 0; i < nalarms; i++) {
        if (!alarms[i].on) continue;
        time_t t = alarms[i].snooze_at > now ? alarms[i].snooze_at : alarm_next(&alarms[i], now);
        if (t && (!best || t < best)) best = t;
    }
    if (tm_state == 1) {
        time_t t = now + (time_t)(tm_end - boot_now() + 0.5);
        if (!best || t < best) best = t;
    }
    static time_t written = -1;
    if (best == written) return;
    written = best;
    if (!best) { unlink("/run/ember-wake-at"); return; }
    FILE *f = fopen("/run/ember-wake-at.tmp", "w");
    if (!f) return;
    fprintf(f, "%ld\n", (long)best);
    fclose(f);
    rename("/run/ember-wake-at.tmp", "/run/ember-wake-at");
}

/* ---- ringing ---- */
static void ring_start(int kind, int idx) {
    ring_kind = kind;
    ring_alarm = idx;
    ring_since = boot_now();
    ring_next_sound = 0;
    G.last_input = SDL_GetTicks();
    if (G.screen == SCR_SAVER) { preview_stop(); saver_free_pics(); G.screen = G.saver_ret; }
    ring_ramp_vol = -1;
    if (!DESKTOP && ring_prev_vol < 0) {
        if (kind == 1) {                            /* an alarm: quiet first, rising to full volume */
            ring_prev_vol = G.volume;
            ring_ramp_vol = RAMP_FROM;
            volume_set(RAMP_FROM);
        } else if (G.volume < 50) { ring_prev_vol = G.volume; volume_set(50); }   /* the timer: loud enough */
    }
    fprintf(stderr, "ember: %s ringing\n", kind == 1 ? "alarm" : "timer");
}

static void ring_stop(void) {
    if (!ring_kind) return;
    ring_kind = 0;
    ring_alarm = -1;
    ring_ramp_vol = -1;
    if (ring_prev_vol >= 0) { volume_set(ring_prev_vol); ring_prev_vol = -1; }
    clk_write_wake();
}

static void ring_snooze(void) {
    if (ring_kind == 1 && ring_alarm >= 0 && ring_alarm < nalarms) {
        Alarm *a = &alarms[ring_alarm];
        a->snooze_at = time(NULL) + a->snooze * 60;
        a->on = 1;
        char t[64];
        snprintf(t, sizeof t, "Snoozing for %d minutes", a->snooze);
        toast(t);
    }
    ring_stop();
}

/* an alarm that went off: a one-time alarm turns itself off */
static void alarm_fired(int i) {
    Alarm *a = &alarms[i];
    a->snooze_at = 0;
    if (!a->days) a->on = 0;
    clk_save();
}

/* every half second, here or between frames of a game (ingame = 1) */
static void clk_check(int ingame) {
    clk_load();
    time_t now = time(NULL);
    /* the wall clock jumped (set from the network): don't ring for the gap */
    if (now < clk_last_check || now - clk_last_check > 6 * 3600) clk_last_check = now - 1;
    for (int i = 0; i < nalarms; i++) {
        Alarm *a = &alarms[i];
        if (!a->on) continue;
        int due = 0;
        if (a->snooze_at) due = now >= a->snooze_at;
        else {
            time_t t = alarm_next(a, clk_last_check);
            due = t && t <= now && now - t < RING_MAX_S;
        }
        if (!due) continue;
        int idx = i;
        char hm[16];
        clk_fmt_hm(a->h, a->m, hm, sizeof hm);
        alarm_fired(i);
        if (ingame) {
            snprintf(clk_ingame_msg, sizeof clk_ingame_msg, "%s %s%s%s  -  %s", tr("Alarm"), hm, a->label[0] ? ": " : "", a->label, tr("START + M leaves the game"));
            clk_ingame_until = boot_now() + 120;
            clk_ingame_next = 0;
        } else if (!ring_kind) ring_start(1, idx);
    }
    clk_last_check = now;
    if (tm_state == 1 && boot_now() >= tm_end) {
        tm_state = 0;
        if (ingame) {
            snprintf(clk_ingame_msg, sizeof clk_ingame_msg, "%s", tr("Timer done  -  START + M leaves the game"));
            clk_ingame_until = boot_now() + 60;
            clk_ingame_next = 0;
        } else if (!ring_kind) ring_start(2, -1);
    }
    if (ring_kind) {
        double t = boot_now();
        if (t - ring_since > RING_MAX_S) ring_stop();
        if (ring_kind && ring_ramp_vol >= 0) {
            if (G.volume != ring_ramp_vol) ring_ramp_vol = -1;        /* changed by hand: theirs now */
            else {
                double k = (t - ring_since) / RAMP_S;
                int v = RAMP_FROM + (int)((100 - RAMP_FROM) * (k > 1 ? 1 : k));
                if (v != ring_ramp_vol) { ring_ramp_vol = v; volume_set(v); }
                if (v >= 100) ring_ramp_vol = -1;
            }
        }
        if (ring_kind && t >= ring_next_sound) {
            int snd = ring_kind == 1 && ring_alarm >= 0 && ring_alarm < nalarms ? alarms[ring_alarm].sound : 0;
            play_sound(ALARM_SOUNDS[snd]);
            ring_next_sound = t + 2.5;
        }
    }
    if (ingame && clk_ingame_until > 0) {
        double t = boot_now();
        if (t > clk_ingame_until) clk_ingame_until = 0;
        else if (t >= clk_ingame_next) {
            char cmd[192];
            snprintf(cmd, sizeof cmd, "SHOW_MSG %s\n", clk_ingame_msg);
            int fd = open("/run/ember-ra.cmd", O_WRONLY | O_NONBLOCK);
            if (fd >= 0) { if (write(fd, cmd, strlen(cmd)) < 0) { } close(fd); }
            clk_ingame_next = t + 3;
        }
    }
    clk_write_wake();
}

/* ---- the time in another city ---- */
static void clk_time_in(int zone, struct tm *out) {
    char old[96] = "";
    const char *e = getenv("TZ");
    int had = e != NULL;
    if (e) snprintf(old, sizeof old, "%s", e);
    char v[96];
    snprintf(v, sizeof v, ":%s", TZONES[zone]);
    setenv("TZ", v, 1);
    tzset();
    time_t t = time(NULL);
    localtime_r(&t, out);
    if (had) setenv("TZ", old, 1); else unsetenv("TZ");
    tzset();
}

static void clk_city(int zone, char *buf, size_t n) {
    const char *c = strrchr(TZONES[zone], '/');
    snprintf(buf, n, "%s", zone == 0 ? "UTC" : c ? c + 1 : TZONES[zone]);
    for (char *q = buf; *q; q++) if (*q == '_') *q = ' ';
}

/* a big font for the clock face, made once */
static TTF_Font *clk_font(void) {
    static TTF_Font *f;
    static char path[PATH_LEN];
    static float scale;
    if (f && (strcmp(path, G.font_path) || scale != ui_scale)) { TTF_CloseFont(f); f = NULL; tcache_clear(); }
    if (!f) {
        f = open_font(112);
        snprintf(path, sizeof path, "%s", G.font_path);
        scale = ui_scale;
    }
    return f ? f : G.f_big;
}

/* ---- opening ---- */
static void clock_open(void) {
    clk_load();
    clk_ret = G.screen == SCR_POWER ? SCR_HOME : G.screen;
    G.screen = SCR_CLOCK;
    clk_edit = -1;
    world_pick = -1;
    clk_sel = clk_top = 0;
    clk_tabf = 0;
}

/* ---- drawing ---- */
static void draw_clk_tabs(void) {
    int w = (SCREEN_W - 40) / 4;
    for (int i = 0; i < 4; i++) {
        int x = 20 + i * w, sel = i == clk_tab;
        hot_add(x + 4, 52, w - 8, 34, i, clk_tab, A_PGDN, A_PGUP, 2);
        if (sel && clk_tabf) fill_round(x + 1, 49, w - 2, 40, 15, C_TEXT);    /* focus ring */
        if (sel) fill_round(x + 4, 52, w - 8, 34, 12, C_ACCENT);
        draw_text(G.f_small, CLK_TABS[i], x + w / 2, 58, sel ? C_DARK : C_DIM, 1, w - 12);
    }
}

static void draw_clk_face(void) {
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    char big[32], sec[8], ampm[8] = "", date[64];
    if (clk_24h()) snprintf(big, sizeof big, "%02d:%02d", tm.tm_hour, tm.tm_min);
    else {
        snprintf(big, sizeof big, "%d:%02d", tm.tm_hour % 12 ? tm.tm_hour % 12 : 12, tm.tm_min);
        snprintf(ampm, sizeof ampm, "%s", tm.tm_hour < 12 ? "AM" : "PM");
    }
    snprintf(sec, sizeof sec, ":%02d", tm.tm_sec);
    strftime(date, sizeof date, "%A, %B %-d", &tm);
    TTF_Font *f = clk_font();
    int y = nworld ? 96 : 130;
    draw_text(f, big, SCREEN_W / 2, y, C_TEXT, 1, 0);
    char tail[24];
    snprintf(tail, sizeof tail, "%s%s%s", sec, ampm[0] ? " " : "", ampm);
    draw_text(G.f_med, tail, SCREEN_W / 2, y + 122, C_ACCENT2, 1, 0);
    draw_text(G.f_med, date, SCREEN_W / 2, y + 152, C_DIM, 1, SCREEN_W - 40);
    /* other cities */
    int rows = nworld + (nworld < MAX_WORLD);
    int ry = 360 - (nworld ? 0 : 0), rw = (SCREEN_W - 40) / (rows > 0 ? rows : 1);
    if (rows > 0 && rows <= 2) rw = (SCREEN_W - 40) / 2;
    int start = (SCREEN_W - rw * rows) / 2;
    for (int i = 0; i < rows; i++) {
        int x = start + i * rw, sel = i == clk_sel;
        fill_round(x + 6, ry, rw - 12, 64, 12, sel ? C_ACCENT : C_PANEL);
        Col c = sel ? C_DARK : C_TEXT;
        if (i == nworld) { draw_text(G.f_small, "+ Add a city", x + rw / 2, ry + 21, sel ? C_DARK : C_DIM, 1, rw - 24); continue; }
        struct tm wt;
        clk_time_in(world[i], &wt);
        char city[48], hm[16], dd[24];
        clk_city(world[i], city, sizeof city);
        clk_fmt_hm(wt.tm_hour, wt.tm_min, hm, sizeof hm);
        int dayoff = (wt.tm_year - tm.tm_year) * 400 + wt.tm_yday - tm.tm_yday;
        snprintf(dd, sizeof dd, "%s", dayoff > 0 ? "  tomorrow" : dayoff < 0 ? "  yesterday" : "");
        draw_text(G.f_small, city, x + rw / 2, ry + 6, sel ? C_DARK : C_DIM, 1, rw - 24);
        char line[48];
        snprintf(line, sizeof line, "%s%s", hm, dd);
        draw_text(G.f_med, line, x + rw / 2, ry + 30, c, 1, rw - 24);
    }
    draw_footer(clk_sel < nworld ? "LEFT/RIGHT  city     X  remove city     Y  12 / 24 hours     L/R  tabs     B  back"
                                 : "A  add a city     Y  12 / 24 hours     L/R  tabs     B  back");
}

static void draw_world_pick(void) {
    draw_header("Add a city");
    int rows = 8, y0 = 58, rh = 46;
    if (world_pick < clk_top) clk_top = world_pick;
    if (world_pick >= clk_top + rows) clk_top = world_pick - rows + 1;
    for (int r = 0; r < rows && clk_top + r < NTZ; r++) {
        int i = clk_top + r, y = y0 + r * rh, sel = i == world_pick;
        if (sel) fill_round(16, y, SCREEN_W - 32, rh - 6, 10, C_ACCENT);
        char city[48], hm[16];
        clk_city(i, city, sizeof city);
        struct tm wt;
        clk_time_in(i, &wt);
        clk_fmt_hm(wt.tm_hour, wt.tm_min, hm, sizeof hm);
        draw_text(G.f_med, city, 32, y + 7, sel ? C_DARK : C_TEXT, 0, SCREEN_W - 220);
        draw_text(G.f_med, hm, SCREEN_W - 32, y + 7, sel ? C_DARK : C_DIM, 2, 0);
    }
    draw_footer("A  add     L/R  page     B  back");
}

static void draw_alarm_list(void) {
    int n = nalarms + (nalarms < MAX_ALARMS), rows = 6, y0 = 98, rh = 60;
    if (clk_sel >= n) clk_sel = n - 1;
    if (clk_sel < 0) clk_sel = 0;
    if (clk_sel < clk_top) clk_top = clk_sel;
    if (clk_sel >= clk_top + rows) clk_top = clk_sel - rows + 1;
    time_t now = time(NULL), soon = 0;
    for (int r = 0; r < rows && clk_top + r < n; r++) {
        int i = clk_top + r, y = y0 + r * rh, sel = i == clk_sel;
        hot_add(16, y, SCREEN_W - 32, rh - 8, i, clk_sel, A_DOWN, A_UP, 1);
        fill_round(16, y, SCREEN_W - 32, rh - 8, 12, sel ? C_ACCENT : C_PANEL);
        if (i == nalarms) { draw_text(G.f_med, "+ New alarm", SCREEN_W / 2, y + 12, sel ? C_DARK : C_DIM, 1, 0); continue; }
        Alarm *a = &alarms[i];
        char hm[16], days[64], sub[120];
        clk_fmt_hm(a->h, a->m, hm, sizeof hm);
        clk_days_text(a->days, days, sizeof days);
        snprintf(sub, sizeof sub, "%s%s%s%s%s", days, a->label[0] ? "  -  " : "", a->label, a->snooze_at > now ? "  -  " : "", a->snooze_at > now ? tr("snoozing") : "");
        Col c = sel ? C_DARK : a->on ? C_TEXT : C_DIM;
        draw_text(G.f_med, hm, 34, y + 4, c, 0, 0);
        draw_text(G.f_small, sub, 34, y + 30, sel ? C_DARK : C_DIM, 0, SCREEN_W - 200);
        /* on/off switch */
        int sx = SCREEN_W - 96, sy = y + 14;
        fill_round(sx, sy, 56, 24, 12, a->on ? (sel ? C_DARK : C_ACCENT) : C_BG);
        fill_round(a->on ? sx + 34 : sx + 2, sy + 2, 20, 20, 10, a->on ? (sel ? C_ACCENT : C_DARK) : C_DIM);
        if (a->on) { time_t t = alarm_next(a, now); if (t && (!soon || t < soon)) soon = t; }
    }
    if (!nalarms) draw_text(G.f_small, "Alarms wake the device from sleep. They can't ring while it's switched off.", SCREEN_W / 2, y0 + 2 * rh, C_DIM, 1, SCREEN_W - 60);
    else {
        for (int i = 0; i < nalarms; i++)
            if (alarms[i].on) { time_t t = alarms[i].snooze_at > now ? alarms[i].snooze_at : alarm_next(&alarms[i], now); if (t && (!soon || t < soon)) soon = t; }
        if (soon) {
            long d = (long)(soon - now + 59) / 60;
            char t[96];
            if (d >= 60 * 24) snprintf(t, sizeof t, "Next alarm in %ld day%s %ld h", d / 1440, d / 1440 == 1 ? "" : "s", d % 1440 / 60);
            else snprintf(t, sizeof t, "Next alarm in %ld h %ld min", d / 60, d % 60);
            draw_text(G.f_small, t, SCREEN_W / 2, SCREEN_H - 66, C_DIM, 1, 0);
        }
    }
    draw_footer(clk_sel < nalarms ? "A  edit     Y  on/off     X  delete     L/R  tabs     B  back"
                                  : "A  new alarm     L/R  tabs     B  back");
}

enum { EF_HOUR, EF_MIN, EF_REPEAT, EF_DAYS, EF_SOUND, EF_SNOOZE, EF_LABEL, EF_DONE, EF_N };

static int repeat_preset(int days) {
    return days == 0 ? 0 : days == 0x7f ? 1 : days == 0x3e ? 2 : days == 0x41 ? 3 : 4;
}

static void draw_alarm_edit(void) {
    Alarm *a = &alarms[clk_edit];
    draw_header(clk_new ? "New alarm" : "Edit alarm");
    char hm[16];
    clk_fmt_hm(a->h, a->m, hm, sizeof hm);
    draw_text(G.f_big, hm, SCREEN_W / 2, 52, C_TEXT, 1, 0);
    static const char *names[EF_N] = {"Hour", "Minute", "Repeat", "Days", "Sound", "Snooze", "Name", "Done"};
    static const char *presets[5] = {"Once", "Every day", "Weekdays", "Weekends", "Choose days"};
    int y = 142, rh = 38;
    for (int f = 0; f < EF_N; f++) {
        int sel = f == clk_efield, yy = y + f * rh;
        if (sel) fill_round(16, yy, SCREEN_W - 32, rh - 4, 10, C_ACCENT);
        Col c = sel ? C_DARK : C_TEXT;
        if (f == EF_DONE) { draw_text(G.f_med, "Save", SCREEN_W / 2, yy + 3, c, 1, 0); continue; }
        draw_text(G.f_med, names[f], 32, yy + 3, sel ? C_DARK : C_DIM, 0, 0);
        char v[80];
        switch (f) {
        case EF_HOUR:
            if (clk_24h()) snprintf(v, sizeof v, "< %02d >", a->h);
            else snprintf(v, sizeof v, "< %d %s >", a->h % 12 ? a->h % 12 : 12, a->h < 12 ? "AM" : "PM");
            break;
        case EF_MIN: snprintf(v, sizeof v, "< %02d >", a->m); break;
        case EF_REPEAT: snprintf(v, sizeof v, "< %s >", presets[repeat_preset(a->days)]); break;
        case EF_DAYS: {
            /* seven day letters, the chosen ones lit; A switches the one under the cursor */
            int bx = SCREEN_W - 32 - 7 * 34;
            for (int d = 0; d < 7; d++) {
                int on = (a->days >> d) & 1, cur = sel && d == clk_eday;
                int x = bx + d * 34;
                if (on) fill_round(x, yy + 3, 28, 28, 14, sel ? C_DARK : C_ACCENT);
                if (cur) { fill_round(x - 2, yy + 32, 32, 3, 1, C_DARK); }
                draw_text(G.f_small, DAY_LETTER[d], x + 14, yy + 6, on ? (sel ? C_ACCENT : C_DARK) : sel ? C_DARK : C_DIM, 1, 0);
            }
            v[0] = 0;
            break;
        }
        case EF_SOUND: snprintf(v, sizeof v, "< %s >", ALARM_SOUND_NAMES[a->sound]); break;
        case EF_SNOOZE: snprintf(v, sizeof v, "< %d min >", a->snooze); break;
        case EF_LABEL: snprintf(v, sizeof v, "%s", a->label[0] ? a->label : "none"); break;
        default: v[0] = 0;
        }
        if (v[0]) draw_text(G.f_med, v, SCREEN_W - 32, yy + 3, c, 2, SCREEN_W - 200);
    }
    const char *hint = clk_efield == EF_DAYS ? "LEFT/RIGHT  day     A  on/off     UP/DOWN  move     B  save"
                     : clk_efield == EF_LABEL ? "A  type a name     X  clear     B  save"
                     : clk_efield == EF_SOUND ? "LEFT/RIGHT  change     A  listen     B  save"
                     : clk_efield == EF_DONE ? "A  save     X  delete     B  save"
                     : "LEFT/RIGHT  change (hold: faster)     B  save";
    draw_footer(hint);
}

static void draw_timer(void) {
    char big[32];
    double left = tm_state == 1 ? tm_end - boot_now() : tm_state == 2 ? tm_left : tm_hms[0] * 3600 + tm_hms[1] * 60 + tm_hms[2];
    if (tm_state) {
        clk_fmt_dur(left + 0.999, big, sizeof big, 0);
        draw_text(clk_font(), big, SCREEN_W / 2, 130, tm_state == 2 ? C_DIM : C_TEXT, 1, 0);
        /* how much is left */
        int bw = SCREEN_W - 120;
        fill_round(60, 290, bw, 10, 5, C_PANEL);
        if (tm_total > 0) {
            int w = (int)(bw * (left / tm_total));
            if (w > 0) fill_round(60, 290, w, 10, 5, C_ACCENT);
        }
        time_t ends = time(NULL) + (time_t)left;
        struct tm e;
        localtime_r(&ends, &e);
        char hm[16], t[64];
        clk_fmt_hm(e.tm_hour, e.tm_min, hm, sizeof hm);
        snprintf(t, sizeof t, tm_state == 2 ? "Paused" : "Ends at %s", hm);
        draw_text(G.f_med, t, SCREEN_W / 2, 316, C_DIM, 1, 0);
        draw_footer(tm_state == 1 ? "A  pause     X  cancel     Y  +1 minute     L/R  tabs     B  back (keeps going)"
                                  : "A  resume     X  cancel     L/R  tabs     B  back");
        return;
    }
    /* setting it: three fields */
    static const char *unit[3] = {"hours", "minutes", "seconds"};
    int fw = 150, x0 = SCREEN_W / 2 - fw * 3 / 2;
    for (int i = 0; i < 3; i++) {
        int x = x0 + i * fw, sel = i == tm_field;
        fill_round(x + 8, 120, fw - 16, 130, 16, sel ? C_ACCENT : C_PANEL);
        char v[8];
        snprintf(v, sizeof v, "%02d", tm_hms[i]);
        draw_text(G.f_big, v, x + fw / 2, 138, sel ? C_DARK : C_TEXT, 1, 0);
        draw_text(G.f_small, unit[i], x + fw / 2, 222, sel ? C_DARK : C_DIM, 1, 0);
    }
    draw_text(G.f_small, "Quick:  Y  cycles 1, 3, 5, 10, 15, 30 minutes and 1 hour", SCREEN_W / 2, 290, C_DIM, 1, SCREEN_W - 40);
    draw_footer("UP/DOWN  set     LEFT/RIGHT  field     A  start     Y  quick     L/R  tabs     B  back");
    (void)left;
}

static double sw_elapsed(void) { return sw_acc + (sw_state == 1 ? boot_now() - sw_start : 0); }

static void draw_stopwatch(void) {
    char big[32];
    double e = sw_elapsed();
    clk_fmt_dur(e, big, sizeof big, 1);
    draw_text(nlaps ? G.f_big : clk_font(), big, SCREEN_W / 2, nlaps ? 100 : 140, sw_state == 2 ? C_DIM : C_TEXT, 1, 0);
    if (nlaps) {
        /* laps, newest first; the fastest in the accent colour, the slowest dim */
        int best = 0, worst = 0;
        for (int i = 1; i < nlaps; i++) {
            double li = laps[i] - laps[i - 1];
            if (li < laps[best] - (best ? laps[best - 1] : 0)) best = i;
            if (li > laps[worst] - (worst ? laps[worst - 1] : 0)) worst = i;
        }
        int rows = 6, y0 = 196, rh = 34;
        for (int r = 0; r < rows && r < nlaps; r++) {
            int i = nlaps - 1 - r, y = y0 + r * rh;
            double lap = laps[i] - (i ? laps[i - 1] : 0);
            char a[32], b[32], n[16];
            clk_fmt_dur(lap, a, sizeof a, 1);
            clk_fmt_dur(laps[i], b, sizeof b, 1);
            snprintf(n, sizeof n, "Lap %d", i + 1);
            Col c = nlaps > 2 && i == best ? C_ACCENT : nlaps > 2 && i == worst ? C_DIM : C_TEXT;
            draw_text(G.f_med, n, 60, y, C_DIM, 0, 0);
            draw_text(G.f_med, a, SCREEN_W / 2, y, c, 1, 0);
            draw_text(G.f_med, b, SCREEN_W - 60, y, C_DIM, 2, 0);
        }
    }
    draw_footer(sw_state == 1 ? "A  stop     X  lap     L/R  tabs     B  back (keeps going)"
              : sw_state == 2 ? "A  continue     X  reset     L/R  tabs     B  back"
                              : "A  start     L/R  tabs     B  back");
}

static void draw_clock(void) {
    if (world_pick >= 0) { draw_world_pick(); return; }
    if (clk_edit >= 0) { draw_alarm_edit(); return; }
    draw_header("Clock");
    draw_clk_tabs();
    switch (clk_tab) {
    case 0: draw_clk_face(); break;
    case 1: draw_alarm_list(); break;
    case 2: draw_timer(); break;
    default: draw_stopwatch(); break;
    }
    if (clk_tabf) draw_footer("LEFT/RIGHT  tab     DOWN  back to the clock     B  back");
}

/* drawn over every screen while an alarm or the timer rings */
static void draw_ring(void) {
    if (!ring_kind) return;
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 200});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    int w = SCREEN_W - 120, h = 300, x = 60, y = (SCREEN_H - h) / 2;
    /* a gentle pulse */
    double ph = fmod(boot_now() - ring_since, 1.2) / 1.2;
    int grow = (int)(6 * sin(ph * M_PI));
    fill_round(x - grow, y - grow, w + 2 * grow, h + 2 * grow, 24, C_ACCENT);
    fill_round(x, y, w, h, 22, C_PANEL);
    char t1[64] = "Timer", t2[80] = "Time's up";
    if (ring_kind == 1 && ring_alarm >= 0 && ring_alarm < nalarms) {
        Alarm *a = &alarms[ring_alarm];
        clk_fmt_hm(a->h, a->m, t1, sizeof t1);
        snprintf(t2, sizeof t2, "%s", a->label[0] ? a->label : "Alarm");
    }
    draw_text(clk_font(), t1, SCREEN_W / 2, y + 24, C_TEXT, 1, w - 20);
    draw_text(G.f_med, t2, SCREEN_W / 2, y + 160, C_ACCENT2, 1, w - 40);
    if (ring_kind == 1) {
        char sn[48];
        snprintf(sn, sizeof sn, "B  snooze %d min", ring_alarm >= 0 && ring_alarm < nalarms ? alarms[ring_alarm].snooze : 10);
        draw_text(G.f_med, "A  stop", SCREEN_W / 2 - 110, y + h - 60, C_TEXT, 1, 0);
        draw_text(G.f_med, sn, SCREEN_W / 2 + 110, y + h - 60, C_TEXT, 1, 0);
    } else draw_text(G.f_med, "A  stop", SCREEN_W / 2, y + h - 60, C_TEXT, 1, 0);
}

/* ---- buttons ---- */
static int ring_input(enum Action a) {
    if (!ring_kind) return 0;
    if (a == A_OK) ring_stop();
    else if (a == A_BACK || a == A_X || a == A_Y) { if (ring_kind == 1) ring_snooze(); else ring_stop(); }
    return 1;                                  /* every button belongs to the alarm while it rings */
}

static void alarm_new(void) {
    if (nalarms >= MAX_ALARMS) return;
    time_t t = time(NULL) + 3600;
    struct tm tm;
    localtime_r(&t, &tm);
    Alarm *a = &alarms[nalarms];
    memset(a, 0, sizeof *a);
    a->on = 1; a->h = tm.tm_hour; a->m = 0; a->days = 0; a->sound = 0; a->snooze = 10;
    clk_edit = nalarms++;
    clk_new = 1;
    clk_efield = EF_HOUR;
}

static void alarm_delete(int i) {
    if (i < 0 || i >= nalarms) return;
    memmove(&alarms[i], &alarms[i + 1], (size_t)(nalarms - i - 1) * sizeof(Alarm));
    nalarms--;
    clk_save();
    clk_write_wake();
}

static void alarm_edit_done(void) {
    Alarm *a = &alarms[clk_edit];
    a->on = 1;
    a->snooze_at = 0;
    clk_edit = -1;
    clk_new = 0;
    clk_save();
    clk_write_wake();
    time_t t = alarm_next(a, time(NULL));
    if (t) {
        long d = (long)(t - time(NULL) + 59) / 60;
        char m[80];
        if (d >= 1440) snprintf(m, sizeof m, "Alarm set for %ld day%s %ld h from now", d / 1440, d / 1440 == 1 ? "" : "s", d % 1440 / 60);
        else if (d >= 60) snprintf(m, sizeof m, "Alarm set for %ld h %ld min from now", d / 60, d % 60);
        else snprintf(m, sizeof m, "Alarm set for %ld min from now", d);
        toast(m);
    }
}

static void alarm_edit_input(enum Action a) {
    Alarm *al = &alarms[clk_edit];
    int d = a == A_RIGHT ? 1 : a == A_LEFT ? -1 : 0;
    if (a == A_BACK) { alarm_edit_done(); return; }
    if (a == A_UP) { clk_efield = (clk_efield + EF_N - 1) % EF_N; if (clk_efield == EF_DAYS && repeat_preset(al->days) != 4) clk_efield--; return; }
    if (a == A_DOWN) { clk_efield = (clk_efield + 1) % EF_N; if (clk_efield == EF_DAYS && repeat_preset(al->days) != 4) clk_efield++; return; }
    if (a == A_X && clk_efield == EF_LABEL) { al->label[0] = 0; return; }
    if (a == A_X && clk_efield == EF_DONE) { int i = clk_edit; clk_edit = -1; clk_new = 0; alarm_delete(i); toast("Alarm deleted"); return; }
    switch (clk_efield) {
    case EF_HOUR: if (d) al->h = (al->h + 24 + d) % 24; break;
    case EF_MIN: if (d) al->m = (al->m + 60 + d) % 60; break;
    case EF_REPEAT:
        if (d) {
            static const int pd[5] = {0, 0x7f, 0x3e, 0x41, 0x22};   /* "choose days" starts with Mon + Fri */
            int p = (repeat_preset(al->days) + 5 + d) % 5;
            al->days = pd[p];
        }
        break;
    case EF_DAYS:
        if (d) clk_eday = (clk_eday + 7 + d) % 7;
        if (a == A_OK) {
            al->days ^= 1 << clk_eday;
            if (!al->days) al->days = 1 << clk_eday;       /* at least one day */
        }
        break;
    case EF_SOUND:
        if (d) { al->sound = (al->sound + NSOUNDS + d) % NSOUNDS; play_sound(ALARM_SOUNDS[al->sound]); }
        if (a == A_OK) play_sound(ALARM_SOUNDS[al->sound]);
        break;
    case EF_SNOOZE:
        if (d) {
            int k = 0;
            for (int i = 0; i < NSNOOZES; i++) if (SNOOZES[i] == al->snooze) k = i;
            al->snooze = SNOOZES[(k + NSNOOZES + d) % NSNOOZES];
        }
        break;
    case EF_LABEL:
        if (a == A_OK) kb_open("Alarm name", KB_ALARM, al->label);
        break;
    case EF_DONE:
        if (a == A_OK) alarm_edit_done();
        break;
    }
}

/* the keyboard's answer for an alarm's name */
static void clk_label_done(const char *text) {
    if (clk_edit < 0 || clk_edit >= nalarms) return;
    snprintf(alarms[clk_edit].label, sizeof alarms[clk_edit].label, "%s", text);
    trim(alarms[clk_edit].label);
}

static void timer_start(int secs) {
    if (secs <= 0) { toast("Set a time first"); return; }
    tm_total = secs;
    tm_end = boot_now() + secs;
    tm_state = 1;
    clk_write_wake();
}

static void clock_input(enum Action a) {
    if (world_pick >= 0) {
        if (a == A_BACK) { world_pick = -1; clk_top = 0; return; }
        if (a == A_UP) world_pick = (world_pick + NTZ - 1) % NTZ;
        if (a == A_DOWN) world_pick = (world_pick + 1) % NTZ;
        if (a == A_PGUP) world_pick = world_pick > 8 ? world_pick - 8 : 0;
        if (a == A_PGDN) world_pick = world_pick + 8 < NTZ ? world_pick + 8 : NTZ - 1;
        if (a == A_OK && nworld < MAX_WORLD) {
            world[nworld++] = world_pick;
            clk_sel = nworld - 1;
            world_pick = -1;
            clk_top = 0;
            clk_save();
        }
        return;
    }
    if (clk_edit >= 0) { alarm_edit_input(a); return; }
    if (clk_tabf) {                               /* on the tabs */
        if (a == A_LEFT || a == A_RIGHT) { clk_tab = (clk_tab + 4 + (a == A_RIGHT ? 1 : -1)) % 4; clk_sel = clk_top = 0; return; }
        if (a == A_DOWN || a == A_OK) { clk_tabf = 0; return; }
        if (a != A_BACK && a != A_PGUP && a != A_PGDN) return;
        clk_tabf = 0;
    }
    /* up past the top of a tab: the tabs */
    if (a == A_UP && ((clk_tab <= 1 && clk_sel == 0) || (clk_tab == 2 && tm_state != 0) || clk_tab == 3)) { clk_tabf = 1; return; }
    if (a == A_BACK) { G.screen = clk_ret; return; }
    if (a == A_PGUP || a == A_PGDN) {
        clk_tab = (clk_tab + 4 + (a == A_PGDN ? 1 : -1)) % 4;
        clk_sel = clk_top = 0;
        return;
    }
    switch (clk_tab) {
    case 0: {                                   /* the clock and cities */
        int n = nworld + (nworld < MAX_WORLD);
        if (a == A_LEFT || a == A_UP) clk_sel = (clk_sel + n - 1) % n;
        if (a == A_RIGHT || a == A_DOWN) clk_sel = (clk_sel + 1) % n;
        if (a == A_Y) { pref_set_int("ember/clock_24h", !clk_24h()); toast(clk_24h() ? "24-hour clock" : "12-hour clock"); }
        if (a == A_OK && clk_sel == nworld && nworld < MAX_WORLD) { world_pick = tz_sel < 0 ? 0 : tz_sel; clk_top = 0; }
        if (a == A_X && clk_sel < nworld) {
            memmove(&world[clk_sel], &world[clk_sel + 1], (size_t)(nworld - clk_sel - 1) * sizeof(int));
            nworld--;
            if (clk_sel > nworld) clk_sel = nworld;
            clk_save();
        }
        break;
    }
    case 1: {                                   /* alarms */
        int n = nalarms + (nalarms < MAX_ALARMS);
        if (a == A_UP) clk_sel = (clk_sel + n - 1) % n;
        if (a == A_DOWN) clk_sel = (clk_sel + 1) % n;
        if (a == A_OK) { if (clk_sel == nalarms) alarm_new(); else { clk_edit = clk_sel; clk_new = 0; clk_efield = EF_HOUR; } }
        if (a == A_Y && clk_sel < nalarms) {
            alarms[clk_sel].on = !alarms[clk_sel].on;
            alarms[clk_sel].snooze_at = 0;
            clk_save();
            clk_write_wake();
        }
        if (a == A_X && clk_sel < nalarms) { alarm_delete(clk_sel); toast("Alarm deleted"); }
        break;
    }
    case 2:                                     /* timer */
        if (tm_state == 0) {
            static const int lim[3] = {100, 60, 60};
            if (a == A_LEFT) tm_field = (tm_field + 2) % 3;
            if (a == A_RIGHT) tm_field = (tm_field + 1) % 3;
            if (a == A_UP) tm_hms[tm_field] = (tm_hms[tm_field] + 1) % lim[tm_field];
            if (a == A_DOWN) tm_hms[tm_field] = (tm_hms[tm_field] + lim[tm_field] - 1) % lim[tm_field];
            if (a == A_Y) {
                static const int q[7] = {1, 3, 5, 10, 15, 30, 60};
                int cur = tm_hms[0] * 60 + tm_hms[1], k = 0;
                for (int i = 0; i < 7; i++) if (q[i] == cur && !tm_hms[2]) k = (i + 1) % 7;
                tm_hms[0] = q[k] / 60; tm_hms[1] = q[k] % 60; tm_hms[2] = 0;
            }
            if (a == A_OK) timer_start(tm_hms[0] * 3600 + tm_hms[1] * 60 + tm_hms[2]);
        } else {
            if (a == A_OK) {
                if (tm_state == 1) { tm_left = tm_end - boot_now(); tm_state = 2; }
                else { tm_end = boot_now() + tm_left; tm_state = 1; }
                clk_write_wake();
            }
            if (a == A_X) { tm_state = 0; clk_write_wake(); }
            if (a == A_Y && tm_state == 1) { tm_end += 60; tm_total += 60; clk_write_wake(); }
        }
        break;
    default:                                    /* stopwatch */
        if (a == A_OK) {
            if (sw_state == 1) { sw_acc += boot_now() - sw_start; sw_state = 2; }
            else { sw_start = boot_now(); sw_state = 1; }
        }
        if (a == A_X) {
            if (sw_state == 1 && nlaps < MAX_LAPS) laps[nlaps++] = sw_elapsed();
            else if (sw_state == 2) { sw_state = 0; sw_acc = 0; nlaps = 0; }
        }
        break;
    }
}
