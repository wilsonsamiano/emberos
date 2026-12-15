/* ---------- Play stats (Settings > Library > Play stats) ----------
 *
 * What each player has played: time in all, games, sessions, the consoles and
 * games played most, when in the day they play, the last 7 days, and a "play
 * style" worked out from all that. X saves it as a web page on the card
 * (ROMS/play-stats.html) to open on a phone or computer, or to share.
 *
 * All-time totals come from games.txt (ptime/plays/psys, per game, kept since
 * play time arrived). The times of day and days need each session, so from
 * now on every session is also noted in play-log.txt beside that player's
 * games.txt: "unix-time<TAB>seconds<TAB>console<TAB>game path".
 * Included by main.c after profiles.h.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

static void stats_log_path(char *out, size_t n) {
    if (prof_first()) snprintf(out, n, "%s/ember/play-log.txt", G.data_dir);
    else snprintf(out, n, "%s/ember/profiles/%s/play-log.txt", G.data_dir, profs[prof_cur].dir);
}

/* a session that counted (play_add): noted with when it ended */
static void stats_log_add(const char *sys, const char *path, long secs) {
    char p[PATH_LEN + 64];
    stats_log_path(p, sizeof p);
    FILE *f = fopen(p, "a");
    if (!f) return;
    fprintf(f, "%lld\t%ld\t%s\t%s\n", (long long)time(NULL), secs, sys, path);
    fclose(f);
}

#define ST_TOP 5
typedef struct {
    long total, sessions, games;
    struct { char name[64]; long secs; } sys[ST_TOP], game[ST_TOP];
    int nsys, ngame;
    long top_sys_secs, top_game_secs;     /* for the shares in the play style */
    long part[4];                         /* morning 5-12, midday 12-17, evening 17-22, night 22-5 */
    long day[7];                          /* the last 7 days, today last */
    long log_secs, log_n;                 /* sessions in the log */
    int streak;                           /* days in a row with a game, up to today */
    char style[48], style_why[160];
} PlayStats;
static PlayStats pst;
static Uint32 pst_at;

static void st_top_add(int is_sys, const char *name, long secs) {
    int *n = is_sys ? &pst.nsys : &pst.ngame;
    int k = *n;
    while (k > 0 && (is_sys ? pst.sys[k - 1].secs : pst.game[k - 1].secs) < secs) k--;
    if (k >= ST_TOP) return;
    int last = *n < ST_TOP ? *n : ST_TOP - 1;
    for (int i = last; i > k; i--) { if (is_sys) pst.sys[i] = pst.sys[i - 1]; else pst.game[i] = pst.game[i - 1]; }
    if (is_sys) { snprintf(pst.sys[k].name, sizeof pst.sys[k].name, "%s", name); pst.sys[k].secs = secs; }
    else { snprintf(pst.game[k].name, sizeof pst.game[k].name, "%s", name); pst.game[k].secs = secs; }
    if (*n < ST_TOP) (*n)++;
}

static void stats_build(void) {
    memset(&pst, 0, sizeof pst);
    /* all time, from games.txt: per game, and summed per console */
    struct { char id[32]; long secs; } per[MAX_SYSTEMS];
    int nper = 0;
    for (int i = 0; i < G.ngopts; i++) {
        if (strcmp(G.gopts[i].key, "ptime")) continue;
        long s = atol(G.gopts[i].val);
        if (s <= 0) continue;
        const char *path = G.gopts[i].path;
        pst.total += s;
        pst.games++;
        pst.sessions += gopt_int(path, "plays", 1);
        const char *b = strrchr(path, '/');
        char label[128];
        make_label(b ? b + 1 : path, label, sizeof label);
        st_top_add(0, label, s);
        const char *sys = gopt_get(path, "psys");
        if (!sys) sys = "?";
        int k = 0;
        while (k < nper && strcmp(per[k].id, sys)) k++;
        if (k == nper && nper < MAX_SYSTEMS) { snprintf(per[nper].id, sizeof per[nper].id, "%s", sys); per[nper++].secs = 0; }
        if (k < nper) per[k].secs += s;
    }
    for (int k = 0; k < nper; k++) {
        int si = find_system(per[k].id);
        st_top_add(1, si >= 0 ? G.systems[si].name : per[k].id, per[k].secs);
    }
    pst.top_sys_secs = pst.nsys ? pst.sys[0].secs : 0;
    pst.top_game_secs = pst.ngame ? pst.game[0].secs : 0;
    /* each session, from the log: the time of day, the last 7 days, the streak */
    char p[PATH_LEN + 64], line[PATH_LEN + 128];
    stats_log_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    time_t now = time(NULL);
    struct tm tn;
    localtime_r(&now, &tn);
    tn.tm_hour = tn.tm_min = tn.tm_sec = 0;
    time_t today0 = mktime(&tn);
    unsigned char played[400] = {0};      /* days back from today that had a game */
    while (f && fgets(line, sizeof line, f)) {
        long long t;
        long s;
        if (sscanf(line, "%lld\t%ld", &t, &s) != 2 || s <= 0) continue;
        pst.log_secs += s;
        pst.log_n++;
        /* the session counted at its middle */
        time_t mid = (time_t)(t - s / 2);
        struct tm tm;
        localtime_r(&mid, &tm);
        int h = tm.tm_hour;
        pst.part[h >= 5 && h < 12 ? 0 : h >= 12 && h < 17 ? 1 : h >= 17 && h < 22 ? 2 : 3] += s;
        long back = mid >= today0 ? 0 : (long)((today0 - mid + 86399) / 86400);
        if (back >= 0 && back < 7) pst.day[6 - back] += s;
        if (back >= 0 && back < (long)sizeof played) played[back] = 1;
    }
    if (f) fclose(f);
    for (int d = played[0] ? 0 : 1; d < (int)sizeof played && played[d]; d++) pst.streak++;
    /* the play style: the first that fits */
    long tot = pst.total;
    long day_secs = pst.part[0] + pst.part[1] + pst.part[2] + pst.part[3];
    long avg = pst.log_n ? pst.log_secs / pst.log_n : pst.sessions ? tot / pst.sessions : 0;
    if (tot < 600) {
        snprintf(pst.style, sizeof pst.style, "%s", "Just getting started");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "Play a few games and your play style shows up here.");
    } else if (day_secs >= 3600 && pst.part[3] * 100 / day_secs >= 40) {
        snprintf(pst.style, sizeof pst.style, "%s", "Night owl");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "Most of your playing is after 10 PM.");
    } else if (day_secs >= 3600 && pst.part[0] * 100 / day_secs >= 40) {
        snprintf(pst.style, sizeof pst.style, "%s", "Early bird");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "Most of your playing is before noon.");
    } else if (avg >= 3600) {
        snprintf(pst.style, sizeof pst.style, "%s", "Marathon player");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "Your sessions last over an hour on average.");
    } else if (pst.top_game_secs * 2 > tot) {
        snprintf(pst.style, sizeof pst.style, "%s", "Devoted fan");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "One game has more than half of your play time.");
    } else if (pst.games >= 20 && pst.top_game_secs * 5 < tot) {
        snprintf(pst.style, sizeof pst.style, "%s", "Explorer");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "You've played lots of games, none of them most of the time.");
    } else if (pst.top_sys_secs * 10 > tot * 6 && pst.nsys) {
        snprintf(pst.style, sizeof pst.style, "%s", "Specialist");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "Most of your time goes to one console.");
    } else if (avg && avg < 15 * 60) {
        snprintf(pst.style, sizeof pst.style, "%s", "Quick player");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "Short sessions: a game here and there.");
    } else {
        snprintf(pst.style, sizeof pst.style, "%s", "All-rounder");
        snprintf(pst.style_why, sizeof pst.style_why, "%s", "A bit of everything, at any time of day.");
    }
    pst_at = SDL_GetTicks();
}

static const char *ST_PARTS[4] = {"Morning", "Midday", "Evening", "Night"};

/* "3h 05m" without "under a minute" for bars */
static void st_short(long s, char *b, size_t n) {
    if (s < 3600) snprintf(b, n, "%ldm", s / 60);
    else snprintf(b, n, "%ldh %02ldm", s / 3600, s / 60 % 60);
}

static void st_bar(int x, int y, int w, int h, long v, long max) {
    fill_round(x, y, w, h, h / 2, C_PANEL);
    int bw = max > 0 ? (int)((double)w * v / max) : 0;
    if (bw > 0) fill_round(x, y, bw < h ? h : bw, h, h / 2, C_ACCENT);
}

static void draw_stats(void) {
    draw_header("Play stats");
    if (!pst_at) stats_build();
    char b[160], t[32];
    int W = SCREEN_W;
    if (!pst.total) {
        draw_text(G.f_med, "Nothing played yet", W / 2, 170, C_TEXT, 1, W - 40);
        draw_text(G.f_small, "Play a game for a minute or more and your stats start here.", W / 2, 210, C_DIM, 1, W - 40);
        draw_footer("B  back");
        return;
    }
    fmt_playtime(pst.total, t, sizeof t);
    snprintf(b, sizeof b, "%s played  ·  %ld games  ·  %ld sessions", t, pst.games, pst.sessions);
    draw_text(G.f_small, b, W / 2, 54, C_TEXT, 1, W - 30);
    /* the play style card */
    fill_round(14, 80, W - 28, 52, 12, C_ACCENT);
    draw_text(G.f_med, pst.style, 30, 82, C_DARK, 0, W / 2 - 40);
    draw_text(G.f_small, pst.style_why, 30, 110, C_DARK, 0, W - 60);
    if (pst.streak > 1) {
        snprintf(b, sizeof b, "%d days in a row", pst.streak);
        draw_text(G.f_small, b, W - 30, 88, C_DARK, 2, W / 2 - 40);
    }
    /* consoles (left) and games (right), the most played first */
    int col_w = (W - 42) / 2, y0 = 144, rh = 34;
    draw_text(G.f_small, "Consoles", 14, y0, C_DIM, 0, 0);
    draw_text(G.f_small, "Games", 28 + col_w, y0, C_DIM, 0, 0);
    for (int i = 0; i < pst.nsys; i++) {
        int y = y0 + 24 + i * rh;
        st_short(pst.sys[i].secs, t, sizeof t);
        draw_text(G.f_small, pst.sys[i].name, 14, y, C_TEXT, 0, col_w - 70);
        draw_text(G.f_small, t, 14 + col_w, y, C_DIM, 2, 0);
        st_bar(14, y + 22, col_w, 6, pst.sys[i].secs, pst.sys[0].secs);
    }
    for (int i = 0; i < pst.ngame; i++) {
        int x = 28 + col_w, y = y0 + 24 + i * rh;
        st_short(pst.game[i].secs, t, sizeof t);
        draw_text(G.f_small, pst.game[i].name, x, y, C_TEXT, 0, col_w - 70);
        draw_text(G.f_small, t, x + col_w, y, C_DIM, 2, 0);
        st_bar(x, y + 22, col_w, 6, pst.game[i].secs, pst.game[0].secs);
    }
    /* when (left) and the last 7 days (right): only from sessions in the log */
    int y1 = y0 + 24 + ST_TOP * rh + 6, bh = SCREEN_H - 40 - (y1 + 22) - 22;
    if (bh > 70) bh = 70;
    if (!pst.log_n) {
        draw_text(G.f_small, "Times of day and the last 7 days start with your next game.", W / 2, y1 + 20, C_DIM, 1, W - 30);
    } else {
        draw_text(G.f_small, "When you play", 14, y1, C_DIM, 0, 0);
        draw_text(G.f_small, "Last 7 days", 28 + col_w, y1, C_DIM, 0, 0);
        long pm = 1, dm = 1;
        for (int i = 0; i < 4; i++) if (pst.part[i] > pm) pm = pst.part[i];
        for (int i = 0; i < 7; i++) if (pst.day[i] > dm) dm = pst.day[i];
        int bw4 = col_w / 4;
        for (int i = 0; i < 4; i++) {
            int x = 14 + i * bw4, h = (int)((double)bh * pst.part[i] / pm), yb = y1 + 22 + bh;
            fill_round(x + 6, y1 + 22, bw4 - 12, bh, 6, C_PANEL);
            if (h > 0) fill_round(x + 6, yb - (h < 6 ? 6 : h), bw4 - 12, h < 6 ? 6 : h, 6, C_ACCENT);
            draw_text(G.f_small, ST_PARTS[i], x + bw4 / 2, yb + 2, C_DIM, 1, bw4);
        }
        int bw7 = col_w / 7;
        time_t now = time(NULL);
        for (int i = 0; i < 7; i++) {
            int x = 28 + col_w + i * bw7, h = (int)((double)bh * pst.day[i] / dm), yb = y1 + 22 + bh;
            fill_round(x + 4, y1 + 22, bw7 - 8, bh, 5, C_PANEL);
            if (h > 0) fill_round(x + 4, yb - (h < 6 ? 6 : h), bw7 - 8, h < 6 ? 6 : h, 5, i == 6 ? C_ACCENT2 : C_ACCENT);
            time_t d = now - (time_t)(6 - i) * 86400;
            struct tm tm;
            localtime_r(&d, &tm);
            char dn[8];
            strftime(dn, sizeof dn, "%a", &tm);
            dn[2] = 0;
            draw_text(G.f_small, dn, x + bw7 / 2, yb + 2, C_DIM, 1, bw7);
        }
    }
    draw_footer("X  save as a web page     B  back");
}

static void st_html_esc(FILE *f, const char *s) {
    for (; *s; s++)
        if (*s == '<') fputs("&lt;", f);
        else if (*s == '>') fputs("&gt;", f);
        else if (*s == '&') fputs("&amp;", f);
        else if (*s == '"') fputs("&quot;", f);
        else fputc(*s, f);
}

/* ROMS/play-stats.html: one page, no outside files, readable on a phone */
static int stats_save_html(char *where, size_t n) {
    if (!pst_at) stats_build();
    snprintf(where, n, "%s/play-stats.html", G.roms_dir);
    FILE *f = fopen(where, "w");
    if (!f) return -1;
    char t[32], d[32];
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    strftime(d, sizeof d, "%d %b %Y", &tm);
    fmt_playtime(pst.total, t, sizeof t);
    fputs("<!DOCTYPE html><html><head><meta charset=\"utf-8\"><meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
          "<title>Play stats</title><style>body{font-family:system-ui,sans-serif;background:#141216;color:#eee;max-width:720px;margin:auto;padding:16px}"
          "h1{margin:0}.dim{color:#998}.card{background:#ff7a33;color:#111;border-radius:14px;padding:12px 16px;margin:14px 0}"
          ".row{display:flex;justify-content:space-between;margin-top:10px}.bar{height:8px;border-radius:4px;background:#2a2630}"
          ".bar i{display:block;height:8px;border-radius:4px;background:#ff7a33}h2{font-size:1em;color:#998;margin-top:24px}</style></head><body>", f);
    fputs("<h1>Play stats", f);
    if (!prof_first()) { fputs(": ", f); st_html_esc(f, prof_name()); }
    fprintf(f, "</h1><p class=\"dim\">Ember OS, %s</p><p>%s played &middot; %ld games &middot; %ld sessions", d, t, pst.games, pst.sessions);
    if (pst.streak > 1) fprintf(f, " &middot; %d days in a row", pst.streak);
    fputs("</p><div class=\"card\"><b>", f);
    st_html_esc(f, pst.style);
    fputs("</b><br>", f);
    st_html_esc(f, pst.style_why);
    fputs("</div>", f);
    for (int k = 0; k < 2; k++) {
        fputs(k ? "<h2>Games</h2>" : "<h2>Consoles</h2>", f);
        int cnt = k ? pst.ngame : pst.nsys;
        for (int i = 0; i < cnt; i++) {
            const char *name = k ? pst.game[i].name : pst.sys[i].name;
            long s = k ? pst.game[i].secs : pst.sys[i].secs, top = k ? pst.game[0].secs : pst.sys[0].secs;
            st_short(s, t, sizeof t);
            fputs("<div class=\"row\"><span>", f);
            st_html_esc(f, name);
            fprintf(f, "</span><span class=\"dim\">%s</span></div><div class=\"bar\"><i style=\"width:%d%%\"></i></div>", t, top ? (int)(s * 100 / top) : 0);
        }
    }
    if (pst.log_n) {
        long pm = 1;
        for (int i = 0; i < 4; i++) if (pst.part[i] > pm) pm = pst.part[i];
        fputs("<h2>When you play</h2>", f);
        for (int i = 0; i < 4; i++) {
            st_short(pst.part[i], t, sizeof t);
            fprintf(f, "<div class=\"row\"><span>%s</span><span class=\"dim\">%s</span></div><div class=\"bar\"><i style=\"width:%d%%\"></i></div>",
                    ST_PARTS[i], t, (int)(pst.part[i] * 100 / pm));
        }
    }
    fputs("</body></html>\n", f);
    int bad = ferror(f);
    if (fclose(f) || bad) return -1;
    return 0;
}

static void stats_open(void) { pst_at = 0; G.screen = SCR_STATS; }

static void stats_input(enum Action a) {
    if (a == A_X) {
        char where[PATH_LEN + 32];
        if (stats_save_html(where, sizeof where) == 0) toast("Saved as play-stats.html on the card");
        else toast("Couldn't save the page");
    }
    if (a == A_BACK || a == A_OK) G.screen = SCR_SETTINGS;
}
