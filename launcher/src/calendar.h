/* ---------- Calendar: a family calendar for the house.
 *
 * Included into main.c. Views: day, week, month, year and a list of what's
 * coming (agenda). Events live in ROMS/calendar/family.ics (iCalendar, so it
 * can be copied to and from phones and computers), are added here (on-screen,
 * USB or Bluetooth keyboard) or from the companion app, and other calendars
 * (Google, Apple, Outlook...) can be shown by their iCal link: Settings in the
 * calendar, or ROMS/calendar/links.txt, one "Name = https://..." per line.
 *
 * Display mode (START) hides the buttons' help and keeps the screen on, for a
 * calendar on the wall; it can dim at night.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#define CAL_MAX_EV 2000
#define CAL_MAX_SRC 9                  /* 0 = our own, 1.. = linked calendars */
#define CAL_MAX_EX 16
#define CAL_MAX_OCC 400

typedef struct {
    char uid[64], title[96], where[96], notes[200];
    time_t start, end;                 /* end is exclusive; all-day: local midnights */
    int allday, src, color;
    int freq, interval, byday, count; /* freq: 0 none, 1 daily, 2 weekly, 3 monthly, 4 yearly */
    time_t until;
    time_t ex[CAL_MAX_EX];             /* skipped occurrences (EXDATE) */
    int nex;
} CalEv;

typedef struct { int ev; time_t s, e; } CalOcc;

static CalEv *cal_ev;
static int cal_nev, cal_loaded;
static char cal_src_name[CAL_MAX_SRC][48], cal_src_url[CAL_MAX_SRC][300];
static int cal_nsrc = 1;
static time_t cal_src_mtime[CAL_MAX_SRC];
static pf_pid cal_fetch_pid;           /* curl, for source cal_fetch_src */
static int cal_fetch_src;
static double cal_fetch_next;

static int cal_view = 2;               /* 0 day, 1 week, 2 month, 3 year, 4 agenda */
static const char *CAL_VIEWS[5] = {"Day", "Week", "Month", "Year", "Agenda"};
static time_t cal_day;                 /* the chosen day (local midnight) */
static int cal_sel_occ = -1;           /* day view / agenda: chosen event */
static int cal_display;                /* display mode: no help, screen stays on */
static enum Screen cal_ret = SCR_HOME;
static int cal_scroll_hour = 7;        /* day/week view: first hour shown */

/* editing */
static CalEv cal_ed;
static int cal_ed_idx = -1, cal_ed_open, cal_ed_field, cal_ed_new;
static int cal_kb_field;
static int cal_detail = -1;            /* showing one event (index into cal_ev) */
static int cal_tabf;                   /* the view tabs have the focus: LEFT/RIGHT switch views (a TV remote's way) */
static time_t cal_detail_s;

static const Col CAL_COLORS[8] = {
    {255, 122, 48, 255}, {80, 160, 255, 255}, {90, 200, 120, 255}, {230, 90, 170, 255},
    {250, 200, 60, 255}, {160, 120, 255, 255}, {60, 200, 210, 255}, {235, 80, 80, 255}};
static const char *CAL_COLOR_NAMES[8] = {"Orange", "Blue", "Green", "Pink", "Yellow", "Purple", "Teal", "Red"};

/* ---- dates ---- */
static time_t cal_midnight(time_t t) {
    struct tm tm;
    localtime_r(&t, &tm);
    tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
    tm.tm_isdst = -1;
    return mktime(&tm);
}

static time_t cal_add_days(time_t day, int n) {
    struct tm tm;
    localtime_r(&day, &tm);
    tm.tm_mday += n;
    tm.tm_isdst = -1;
    return mktime(&tm);
}

static time_t cal_add_months(time_t t, int n) {
    struct tm tm;
    localtime_r(&t, &tm);
    int d = tm.tm_mday;
    tm.tm_mday = 1;
    tm.tm_mon += n;
    tm.tm_isdst = -1;
    time_t first = mktime(&tm);
    localtime_r(&first, &tm);
    static const int dim[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int y = tm.tm_year + 1900, m = tm.tm_mon;
    int max = dim[m] + (m == 1 && ((y % 4 == 0 && y % 100) || y % 400 == 0));
    tm.tm_mday = d > max ? max : d;
    tm.tm_isdst = -1;
    return mktime(&tm);
}

static int cal_days_in_month(int y, int m) {
    static const int dim[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return dim[m] + (m == 1 && ((y % 4 == 0 && y % 100) || y % 400 == 0));
}

static time_t cal_make(int y, int mo, int d, int h, int mi) {
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = y - 1900; tm.tm_mon = mo; tm.tm_mday = d; tm.tm_hour = h; tm.tm_min = mi;
    tm.tm_isdst = -1;
    return mktime(&tm);
}

static int cal_week_start(void) { return pref_int("ember/cal_monday", 0) ? 1 : 0; }

static void cal_fmt_time(time_t t, char *b, size_t n) {
    struct tm tm;
    localtime_r(&t, &tm);
    if (pref_int("ember/clock_24h", 0)) snprintf(b, n, "%02d:%02d", tm.tm_hour, tm.tm_min);
    else if (tm.tm_min) snprintf(b, n, "%d:%02d%s", tm.tm_hour % 12 ? tm.tm_hour % 12 : 12, tm.tm_min, tm.tm_hour < 12 ? "am" : "pm");
    else snprintf(b, n, "%d%s", tm.tm_hour % 12 ? tm.tm_hour % 12 : 12, tm.tm_hour < 12 ? "am" : "pm");
}

/* ---- iCalendar reading ---- */
static void cal_dir(char *p, size_t n) { snprintf(p, n, "%s/calendar", G.roms_dir); }

/* "20261202", "20261202T150000Z", "20261202T090000" with TZID */
static time_t ics_time(const char *v, const char *tzid, int *allday) {
    int y, mo, d, h = 0, mi = 0, s = 0;
    if (sscanf(v, "%4d%2d%2d", &y, &mo, &d) != 3) return 0;
    *allday = strchr(v, 'T') == NULL;
    if (!*allday) sscanf(strchr(v, 'T') + 1, "%2d%2d%2d", &h, &mi, &s);
    struct tm tm;
    memset(&tm, 0, sizeof tm);
    tm.tm_year = y - 1900; tm.tm_mon = mo - 1; tm.tm_mday = d; tm.tm_hour = h; tm.tm_min = mi; tm.tm_sec = s;
    tm.tm_isdst = -1;
    if (!*allday && v[strlen(v) - 1] == 'Z') return timegm(&tm);
    if (!*allday && tzid && tzid[0]) {
        char old[96] = "";
        const char *e = getenv("TZ");
        int had = e != NULL;
        if (e) snprintf(old, sizeof old, "%s", e);
        char z[128];
        snprintf(z, sizeof z, ":%s", tzid);
        setenv("TZ", z, 1);
        tzset();
        time_t t = mktime(&tm);
        if (had) setenv("TZ", old, 1); else unsetenv("TZ");
        tzset();
        return t;
    }
    return mktime(&tm);
}

static void ics_unescape(char *s) {
    char *o = s;
    for (char *p = s; *p; p++) {
        if (*p == '\\' && p[1]) {
            p++;
            *o++ = *p == 'n' || *p == 'N' ? ' ' : *p;
        } else *o++ = *p;
    }
    *o = 0;
}

static int ics_day(const char *s) {
    static const char *d[7] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    for (int i = 0; i < 7; i++) if (!strncmp(s, d[i], 2)) return i;
    return -1;
}

static void ics_rrule(CalEv *e, char *v) {
    for (char *part = strtok(v, ";"); part; part = strtok(NULL, ";")) {
        char *eq = strchr(part, '=');
        if (!eq) continue;
        *eq = 0;
        char *val = eq + 1;
        if (!strcmp(part, "FREQ"))
            e->freq = !strcmp(val, "DAILY") ? 1 : !strcmp(val, "WEEKLY") ? 2 : !strcmp(val, "MONTHLY") ? 3 : !strcmp(val, "YEARLY") ? 4 : 0;
        else if (!strcmp(part, "INTERVAL")) e->interval = atoi(val);
        else if (!strcmp(part, "COUNT")) e->count = atoi(val);
        else if (!strcmp(part, "UNTIL")) { int ad; e->until = ics_time(val, NULL, &ad); if (ad) e->until = cal_add_days(e->until, 1); }
        else if (!strcmp(part, "BYDAY")) {
            for (char *p = val; *p; ) {
                while (*p && (*p == ',' || *p == '+' || *p == '-' || isdigit((unsigned char)*p))) p++;
                int d = ics_day(p);
                if (d >= 0) e->byday |= 1 << d;
                while (*p && *p != ',') p++;
            }
        }
    }
    if (e->interval < 1) e->interval = 1;
}

static void cal_load_file(const char *path, int src) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[1024], cur[2048] = "";
    CalEv e;
    int in = 0, have_end = 0, dur_s = -1;
    /* lines that continue on the next one (folded) start with a space */
    for (int done = 0; !done; ) {
        int got = fgets(line, sizeof line, f) != NULL;
        if (got) { line[strcspn(line, "\r\n")] = 0; }
        if (got && (line[0] == ' ' || line[0] == '\t')) {
            size_t l = strlen(cur);
            snprintf(cur + l, sizeof cur - l, "%s", line + 1);
            continue;
        }
        if (cur[0]) {
            char *colon = strchr(cur, ':');
            if (colon) {
                *colon = 0;
                char *name = cur, *val = colon + 1, *tzid = NULL;
                char *semi = strchr(name, ';');
                if (semi) {
                    *semi = 0;
                    char *tz = strstr(semi + 1, "TZID=");
                    if (tz) { tzid = tz + 5; char *x = strchr(tzid, ';'); if (x) *x = 0; if (*tzid == '"') { tzid++; char *q = strchr(tzid, '"'); if (q) *q = 0; } }
                }
                if (!strcmp(name, "BEGIN") && !strcmp(val, "VEVENT")) {
                    memset(&e, 0, sizeof e);
                    e.src = src; e.interval = 1; e.color = src % 8;
                    in = 1; have_end = 0; dur_s = -1;
                } else if (in && !strcmp(name, "END") && !strcmp(val, "VEVENT")) {
                    in = 0;
                    if (e.start && cal_nev < CAL_MAX_EV) {
                        if (!have_end) e.end = dur_s >= 0 ? e.start + dur_s : e.allday ? cal_add_days(e.start, 1) : e.start + 3600;
                        if (e.end <= e.start) e.end = e.allday ? cal_add_days(e.start, 1) : e.start + 1;
                        if (!e.title[0]) snprintf(e.title, sizeof e.title, "(no title)");
                        cal_ev[cal_nev++] = e;
                    }
                } else if (in) {
                    int ad = 0;
                    if (!strcmp(name, "UID")) snprintf(e.uid, sizeof e.uid, "%s", val);
                    else if (!strcmp(name, "SUMMARY")) { ics_unescape(val); snprintf(e.title, sizeof e.title, "%s", val); }
                    else if (!strcmp(name, "LOCATION")) { ics_unescape(val); snprintf(e.where, sizeof e.where, "%s", val); }
                    else if (!strcmp(name, "DESCRIPTION")) { ics_unescape(val); snprintf(e.notes, sizeof e.notes, "%s", val); }
                    else if (!strcmp(name, "DTSTART")) { e.start = ics_time(val, tzid, &ad); e.allday = ad; }
                    else if (!strcmp(name, "DTEND")) { e.end = ics_time(val, tzid, &ad); have_end = 1; }
                    else if (!strcmp(name, "DURATION")) {
                        int w = 0, d = 0, h = 0, m = 0, s = 0;
                        char *p = val;
                        while (*p) { int n = atoi(p); while (isdigit((unsigned char)*p)) p++; if (*p == 'W') w = n; else if (*p == 'D') d = n; else if (*p == 'H') h = n; else if (*p == 'M') m = n; else if (*p == 'S') s = n; if (*p) p++; }
                        dur_s = w * 604800 + d * 86400 + h * 3600 + m * 60 + s;
                    }
                    else if (!strcmp(name, "RRULE")) ics_rrule(&e, val);
                    else if (!strcmp(name, "EXDATE"))
                        for (char *p = strtok(val, ","); p && e.nex < CAL_MAX_EX; p = strtok(NULL, ",")) e.ex[e.nex++] = ics_time(p, tzid, &ad);
                    else if (!strcmp(name, "X-EMBER-COLOR")) e.color = atoi(val) & 7;
                }
            }
        }
        if (!got) done = 1;
        else snprintf(cur, sizeof cur, "%s", line);
    }
    fclose(f);
}

static void cal_src_path(int src, char *p, size_t n) {
    char d[PATH_LEN];
    cal_dir(d, sizeof d);
    if (src == 0) snprintf(p, n, "%s/family.ics", d);
    else snprintf(p, n, "%s/.linked-%d.ics", d, src);
}

static void cal_links_load(void) {
    char d[PATH_LEN], p[PATH_LEN + 16], line[400];
    cal_dir(d, sizeof d);
    snprintf(p, sizeof p, "%s/links.txt", d);
    cal_nsrc = 1;
    snprintf(cal_src_name[0], sizeof cal_src_name[0], "Family");
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (cal_nsrc < CAL_MAX_SRC && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == '#' || !strstr(line, "://")) continue;
        char *eq = strstr(line, " = ");
        char *url = eq ? eq + 3 : line;
        if (eq) *eq = 0;
        trim(url);
        if (!strncmp(url, "webcal://", 9)) { memmove(url + 5, url + 7, strlen(url + 7) + 1); memcpy(url, "https", 5); }
        snprintf(cal_src_url[cal_nsrc], sizeof cal_src_url[0], "%s", url);
        snprintf(cal_src_name[cal_nsrc], sizeof cal_src_name[0], "%s", eq ? line : "Linked calendar");
        cal_nsrc++;
    }
    fclose(f);
}

static void cal_reload(void) {
    if (!cal_ev) cal_ev = calloc(CAL_MAX_EV, sizeof(CalEv));
    if (!cal_ev) return;
    cal_nev = 0;
    cal_links_load();
    for (int s = 0; s < cal_nsrc; s++) {
        char p[PATH_LEN + 32];
        cal_src_path(s, p, sizeof p);
        struct stat st;
        cal_src_mtime[s] = stat(p, &st) == 0 ? st.st_mtime : 0;
        cal_load_file(p, s);
    }
    cal_loaded = 1;
}

/* ---- writing our own calendar ---- */
static void ics_escape(FILE *f, const char *s) {
    for (; *s; s++) {
        if (*s == ',' || *s == ';' || *s == '\\') fputc('\\', f);
        fputc(*s, f);
    }
}

static void ics_put_time(FILE *f, const char *name, time_t t, int allday) {
    struct tm tm;
    if (allday) { localtime_r(&t, &tm); fprintf(f, "%s;VALUE=DATE:%04d%02d%02d\r\n", name, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday); }
    else { gmtime_r(&t, &tm); fprintf(f, "%s:%04d%02d%02dT%02d%02d%02dZ\r\n", name, tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec); }
}

static void cal_save(void) {
    char d[PATH_LEN], p[PATH_LEN + 32], tmp[PATH_LEN + 40];
    cal_dir(d, sizeof d);
    pf_mkdir(d);
    cal_src_path(0, p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) { toast("The calendar could not be saved"); return; }
    fprintf(f, "BEGIN:VCALENDAR\r\nVERSION:2.0\r\nPRODID:-//Ember OS//Calendar//EN\r\nX-WR-CALNAME:Family\r\n");
    static const char *fq[5] = {"", "DAILY", "WEEKLY", "MONTHLY", "YEARLY"};
    static const char *dn[7] = {"SU", "MO", "TU", "WE", "TH", "FR", "SA"};
    for (int i = 0; i < cal_nev; i++) {
        CalEv *e = &cal_ev[i];
        if (e->src != 0) continue;
        fprintf(f, "BEGIN:VEVENT\r\nUID:%s\r\n", e->uid);
        ics_put_time(f, "DTSTAMP", time(NULL), 0);
        ics_put_time(f, "DTSTART", e->start, e->allday);
        ics_put_time(f, "DTEND", e->end, e->allday);
        fputs("SUMMARY:", f); ics_escape(f, e->title); fputs("\r\n", f);
        if (e->where[0]) { fputs("LOCATION:", f); ics_escape(f, e->where); fputs("\r\n", f); }
        if (e->notes[0]) { fputs("DESCRIPTION:", f); ics_escape(f, e->notes); fputs("\r\n", f); }
        if (e->freq) {
            fprintf(f, "RRULE:FREQ=%s", fq[e->freq]);
            if (e->interval > 1) fprintf(f, ";INTERVAL=%d", e->interval);
            if (e->byday) { fputs(";BYDAY=", f); int first = 1; for (int k = 0; k < 7; k++) if (e->byday & (1 << k)) { fprintf(f, "%s%s", first ? "" : ",", dn[k]); first = 0; } }
            if (e->count) fprintf(f, ";COUNT=%d", e->count);
            fputs("\r\n", f);
        }
        for (int k = 0; k < e->nex; k++) ics_put_time(f, "EXDATE", e->ex[k], e->allday);
        fprintf(f, "X-EMBER-COLOR:%d\r\nEND:VEVENT\r\n", e->color);
    }
    fprintf(f, "END:VCALENDAR\r\n");
    if (fclose(f) == 0) rename(tmp, p); else unlink(tmp);
    struct stat st;
    if (stat(p, &st) == 0) cal_src_mtime[0] = st.st_mtime;
}

/* ---- occurrences in a range ---- */
static int cal_occ_cmp(const void *a, const void *b) {
    const CalOcc *x = a, *y = b;
    time_t dx = cal_midnight(x->s), dy = cal_midnight(y->s);
    if (dx != dy) return dx < dy ? -1 : 1;              /* by day, */
    int ax = cal_ev[x->ev].allday, ay = cal_ev[y->ev].allday;
    if (ax != ay) return ay - ax;                       /* all-day first */
    return x->s < y->s ? -1 : x->s > y->s ? 1 : x->ev - y->ev;
}

static int cal_excluded(const CalEv *e, time_t s) {
    for (int k = 0; k < e->nex; k++) if (e->ex[k] == s) return 1;
    return 0;
}

static int cal_occurrences(time_t a, time_t b, CalOcc *out, int max) {
    int n = 0;
    for (int i = 0; i < cal_nev && n < max; i++) {
        CalEv *e = &cal_ev[i];
        time_t len = e->end - e->start;
        if (!e->freq) {
            if (e->start < b && e->end > a) out[n++] = (CalOcc){i, e->start, e->end};
            continue;
        }
        if (e->start >= b) continue;
        int k = 0;                                     /* occurrences so far, for COUNT */
        if (e->freq == 2) {
            int mask = e->byday;
            struct tm st;
            localtime_r(&e->start, &st);
            if (!mask) mask = 1 << st.tm_wday;
            time_t week0 = cal_add_days(cal_midnight(e->start), -st.tm_wday);   /* Sunday of the first week */
            for (int w = 0; w < 5000 && n < max; w += e->interval) {
                time_t wk = cal_add_days(week0, w * 7);
                if (wk >= b) break;
                int stop = 0;
                for (int d = 0; d < 7; d++) {
                    if (!(mask & (1 << d))) continue;
                    time_t day = cal_add_days(wk, d);
                    struct tm dt;
                    localtime_r(&day, &dt);
                    dt.tm_hour = st.tm_hour; dt.tm_min = st.tm_min; dt.tm_sec = st.tm_sec; dt.tm_isdst = -1;
                    time_t s = mktime(&dt);
                    if (s < e->start) continue;
                    if ((e->until && s >= e->until) || (e->count && k >= e->count)) { stop = 1; break; }
                    k++;
                    if (s >= b) { stop = 1; break; }
                    if (s + len > a && !cal_excluded(e, s) && n < max) out[n++] = (CalOcc){i, s, s + len};
                }
                if (stop) break;
            }
            continue;
        }
        for (int step = 0; step < 20000 && n < max; step++) {
            time_t s;
            if (e->freq == 1) s = cal_add_days(e->start, step * e->interval);
            else if (e->freq == 3) s = cal_add_months(e->start, step * e->interval);
            else s = cal_add_months(e->start, step * e->interval * 12);
            if ((e->until && s >= e->until) || (e->count && k >= e->count) || s >= b) break;
            k++;
            /* skip ahead quickly for old daily events */
            if (s + len <= a) continue;
            if (!cal_excluded(e, s)) out[n++] = (CalOcc){i, s, s + len};
        }
    }
    qsort(out, (size_t)n, sizeof *out, cal_occ_cmp);
    return n;
}

/* ---- linked calendars: downloaded every 30 minutes in the background ----
   one at a time, by curl (Windows 10 and later have it too) into NAME.part,
   which becomes the calendar when it arrived whole */
static void cal_fetch_part(int s, char *p, size_t pn, char *tmp, size_t tn) {
    cal_src_path(s, p, pn);
    snprintf(tmp, tn, "%s.part", p);
}
/* starts source s and the ones after it, until one starts */
static void cal_fetch_from(int s) {
    cal_fetch_pid = 0;
    for (; s < cal_nsrc; s++) {
        char p[PATH_LEN + 32], tmp[PATH_LEN + 40];
        cal_fetch_part(s, p, sizeof p, tmp, sizeof tmp);
        char *argv[] = {"curl", "-fsL", "--connect-timeout", "10", "--max-time", "60", "-o", tmp, cal_src_url[s], NULL};
        pf_pid pid = pf_spawn(argv, PF_QUIET | PF_NO_INPUT);
        if (pid > 0) { cal_fetch_pid = pid; cal_fetch_src = s; return; }
    }
}
static void cal_fetch(void) {
    if (cal_fetch_pid > 0 || cal_nsrc <= 1) return;
    char d[PATH_LEN];
    cal_dir(d, sizeof d);
    cal_fetch_from(1);
}
/* the one downloading has finished: keep it, then the next */
static void cal_fetch_check(void) {
    int code = -1;
    if (cal_fetch_pid <= 0 || !pf_done(cal_fetch_pid, &code)) return;
    char p[PATH_LEN + 32], tmp[PATH_LEN + 40];
    cal_fetch_part(cal_fetch_src, p, sizeof p, tmp, sizeof tmp);
    if (code == 0) rename(tmp, p); else unlink(tmp);
    cal_fetch_from(cal_fetch_src + 1);
}

/* every second: pick up changes (the companion app, a finished download) */
static void cal_tick(void) {
    if (!cal_loaded) return;
    cal_fetch_check();
    double t = boot_now();
    if (t >= cal_fetch_next && strcmp(G.wstate, "COMPLETED") == 0) { cal_fetch(); cal_fetch_next = t + 1800; }
    int changed = 0;
    char d[PATH_LEN], p[PATH_LEN + 32];
    cal_dir(d, sizeof d);
    snprintf(p, sizeof p, "%s/links.txt", d);
    struct stat st;
    static time_t links_m;
    time_t lm = stat(p, &st) == 0 ? st.st_mtime : 0;
    if (lm != links_m) { links_m = lm; changed = 1; cal_fetch_next = 0; }
    for (int s = 0; s < cal_nsrc && !changed; s++) {
        cal_src_path(s, p, sizeof p);
        time_t m = stat(p, &st) == 0 ? st.st_mtime : 0;
        if (m != cal_src_mtime[s]) changed = 1;
    }
    if (changed && !cal_ed_open) cal_reload();
}

static void calendar_open(void) {
    if (!cal_loaded) cal_reload();
    cal_ret = G.screen == SCR_POWER ? SCR_HOME : G.screen;
    G.screen = SCR_CALENDAR;
    if (!cal_day) cal_day = cal_midnight(time(NULL));
    cal_sel_occ = -1;
    cal_detail = -1;
    cal_tabf = 0;
    cal_fetch_next = 0;
}

/* night dimming in display mode: "ember/frame_night" 1 = dim 22:00-7:00 */
static void frame_night_check(int on) {
    static int dimmed, saved = -1;
    int want = 0;
    if (on && pref_int("ember/frame_night", 1)) {
        time_t t = time(NULL);
        struct tm tm;
        localtime_r(&t, &tm);
        want = tm.tm_hour >= 22 || tm.tm_hour < 7;
    }
    if (want == dimmed || DESKTOP) return;
    dimmed = want;
    if (want) { saved = G.bright; brightness_set(5); }
    else if (saved > 0) { brightness_set(saved); saved = -1; }
}

/* ---- drawing ---- */
static void cal_chip(int x, int y, int w, int h, const CalEv *e, const char *text, int sel) {
    Col c = CAL_COLORS[e->color & 7];
    fill_round(x, y, w, h, 6, sel ? C_ACCENT2 : (Col){(Uint8)(c.r * 0.35 + C_PANEL.r * 0.65), (Uint8)(c.g * 0.35 + C_PANEL.g * 0.65), (Uint8)(c.b * 0.35 + C_PANEL.b * 0.65), 255});
    fill_round(x, y, 4, h, 2, c);
    if (h >= 14) draw_text(G.f_small, text, x + 8, y + (h - 20) / 2, sel ? C_DARK : C_TEXT, 0, w - 12);
}

static void cal_title(char *b, size_t n) {
    struct tm tm;
    localtime_r(&cal_day, &tm);
    switch (cal_view) {
    case 0: strftime(b, n, "%A, %B %-d, %Y", &tm); break;
    case 1: {
        time_t ws = cal_add_days(cal_day, -((tm.tm_wday - cal_week_start() + 7) % 7));
        time_t we = cal_add_days(ws, 6);
        struct tm a, z;
        localtime_r(&ws, &a);
        localtime_r(&we, &z);
        char x[32], y[32];
        strftime(x, sizeof x, "%b %-d", &a);
        strftime(y, sizeof y, a.tm_mon == z.tm_mon ? "%-d, %Y" : "%b %-d, %Y", &z);
        snprintf(b, n, "%s - %s", x, y);
        break;
    }
    case 2: strftime(b, n, "%B %Y", &tm); break;
    case 3: strftime(b, n, "%Y", &tm); break;
    default: snprintf(b, n, "Coming up"); break;
    }
}

static void cal_header(void) {
    char t[80];
    cal_title(t, sizeof t);
    /* the header: the view's title on the left, the views on the right */
    draw_header(t);
    if (cal_display) return;
    int x = SCREEN_W - 16;
    for (int v = 4; v >= 0; v--) {
        int w = v == 4 ? 80 : v == 2 ? 70 : 58;
        x -= w;
        int sel = v == cal_view;
        if (sel && cal_tabf) fill_round(x - 1, 47, w + 2, 32, 13, C_TEXT);     /* focus ring */
        if (sel) fill_round(x + 2, 50, w - 4, 26, 10, C_ACCENT);
        draw_text(G.f_small, CAL_VIEWS[v], x + w / 2, 52, sel ? C_DARK : C_DIM, 1, w - 6);
    }
}

static void draw_cal_month(void) {
    struct tm tm;
    localtime_r(&cal_day, &tm);
    int y = tm.tm_year + 1900, m = tm.tm_mon, ws = cal_week_start();
    time_t first = cal_make(y, m, 1, 0, 0);
    struct tm ft;
    localtime_r(&first, &ft);
    time_t grid0 = cal_add_days(first, -((ft.tm_wday - ws + 7) % 7));
    int top = cal_display ? 52 : 80, rows = 6;
    int cw = (SCREEN_W - 16) / 7, ch = (SCREEN_H - top - (cal_display ? 8 : 36) - 22) / rows;
    for (int d = 0; d < 7; d++) {
        struct tm dt = ft;
        (void)dt;
        static const char *dn[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
        draw_text(G.f_small, dn[(d + ws) % 7], 8 + d * cw + cw / 2, top, C_DIM, 1, cw);
    }
    top += 22;
    static CalOcc occ[CAL_MAX_OCC];
    int n = cal_occurrences(grid0, cal_add_days(grid0, 42), occ, CAL_MAX_OCC);
    time_t today = cal_midnight(time(NULL));
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < 7; c++) {
            time_t day = cal_add_days(grid0, r * 7 + c), next = cal_add_days(day, 1);
            struct tm dt;
            localtime_r(&day, &dt);
            int x = 8 + c * cw, yy = top + r * ch;
            int inmonth = dt.tm_mon == m, sel = day == cal_day, istoday = day == today;
            if (!cal_display) hot_add(x + 2, yy + 2, cw - 4, ch - 4, r * 7 + c, (int)((cal_day - grid0 + 43200) / 86400), A_RIGHT, A_LEFT, 0);
            fill_round(x + 2, yy + 2, cw - 4, ch - 4, 8, sel && !cal_display ? C_ACCENT : inmonth ? C_PANEL : C_BG);
            char num[8];
            snprintf(num, sizeof num, "%d", dt.tm_mday);
            if (istoday) fill_round(x + 6, yy + 5, 26, 22, 11, sel && !cal_display ? C_DARK : C_ACCENT);
            draw_text(G.f_small, num, x + 19, yy + 6, istoday ? (sel && !cal_display ? C_ACCENT : C_DARK) : sel && !cal_display ? C_DARK : inmonth ? C_TEXT : C_DIM, 1, 0);
            /* the day's events: as many as fit, then "+N" */
            int line = 0, fit = (ch - 34) / 18, more = 0;
            for (int i = 0; i < n; i++) {
                if (occ[i].s >= next || occ[i].e <= day) continue;
                if (line >= fit) { more++; continue; }
                CalEv *e = &cal_ev[occ[i].ev];
                char t[120], hm[16];
                if (e->allday || occ[i].s < day) snprintf(t, sizeof t, "%s", e->title);
                else { cal_fmt_time(occ[i].s, hm, sizeof hm); snprintf(t, sizeof t, "%s %s", hm, e->title); }
                cal_chip(x + 4, yy + 30 + line * 18, cw - 8, 16, e, t, 0);
                line++;
            }
            if (more) {
                char t[16];
                snprintf(t, sizeof t, "+%d", more);
                draw_text(G.f_small, t, x + cw - 8, yy + 5, sel && !cal_display ? C_DARK : C_DIM, 2, 0);
            }
        }
}

/* day and week: hours down the side, events as blocks */
static void draw_cal_days(int ndays) {
    struct tm tm;
    localtime_r(&cal_day, &tm);
    time_t d0 = ndays == 1 ? cal_day : cal_add_days(cal_day, -((tm.tm_wday - cal_week_start() + 7) % 7));
    int top = cal_display ? 52 : 82, left = 56;
    int colw = (SCREEN_W - left - 8) / ndays;
    static CalOcc occ[CAL_MAX_OCC];
    int n = cal_occurrences(d0, cal_add_days(d0, ndays), occ, CAL_MAX_OCC);
    time_t today = cal_midnight(time(NULL));
    /* day names */
    for (int d = 0; d < ndays; d++) {
        time_t day = cal_add_days(d0, d);
        struct tm dt;
        localtime_r(&day, &dt);
        char t[32];
        strftime(t, sizeof t, ndays == 1 ? "%A" : "%a %-d", &dt);
        int x = left + d * colw, sel = day == cal_day && ndays > 1 && !cal_display;
        if (sel) fill_round(x + 2, top, colw - 4, 24, 8, C_ACCENT);
        draw_text(G.f_small, t, x + colw / 2, top + 2, sel ? C_DARK : day == today ? C_ACCENT : C_DIM, 1, colw - 4);
    }
    top += 28;
    /* all-day events in a band */
    int band = 0;
    for (int d = 0; d < ndays; d++) {
        time_t day = cal_add_days(d0, d), next = cal_add_days(day, 1);
        int k = 0;
        for (int i = 0; i < n; i++) {
            CalEv *e = &cal_ev[occ[i].ev];
            if (!e->allday && !(occ[i].e - occ[i].s >= 86400)) continue;
            if (occ[i].s >= next || occ[i].e <= day) continue;
            if (k < 2) cal_chip(left + d * colw + 2, top + k * 20, colw - 4, 18, e, e->title, ndays == 1 && i == cal_sel_occ);
            k++;
        }
        if (k > band) band = k > 2 ? 2 : k;
    }
    top += band * 20 + (band ? 4 : 0);
    int bottom = SCREEN_H - (cal_display ? 8 : 36);
    int hours = 12, hh = (bottom - top) / hours;
    int first = cal_scroll_hour;
    if (first > 24 - hours) first = 24 - hours;
    for (int h = 0; h < hours; h++) {
        int y = top + h * hh;
        fill(left, y, SCREEN_W - left - 8, 1, C_PANEL);
        char t[16];
        cal_fmt_time(cal_make(2000, 0, 1, first + h, 0), t, sizeof t);
        draw_text(G.f_small, t, left - 6, y - 2, C_DIM, 2, 0);
    }
    /* now */
    time_t now = time(NULL);
    for (int d = 0; d < ndays; d++) {
        time_t day = cal_add_days(d0, d);
        if (day != today) continue;
        double hrs = (now - day) / 3600.0 - first;
        if (hrs >= 0 && hrs < hours) { int y = top + (int)(hrs * hh); fill(left + d * colw, y, colw, 2, C_ACCENT); fill_round(left + d * colw - 4, y - 3, 8, 8, 4, C_ACCENT); }
    }
    for (int i = 0; i < n; i++) {
        CalEv *e = &cal_ev[occ[i].ev];
        if (e->allday || occ[i].e - occ[i].s >= 86400) continue;
        for (int d = 0; d < ndays; d++) {
            time_t day = cal_add_days(d0, d), next = cal_add_days(day, 1);
            if (occ[i].s >= next || occ[i].e <= day) continue;
            double s = ((occ[i].s > day ? occ[i].s : day) - day) / 3600.0 - first;
            double en = ((occ[i].e < next ? occ[i].e : next) - day) / 3600.0 - first;
            if (en <= 0 || s >= hours) continue;
            if (s < 0) s = 0;
            if (en > hours) en = hours;
            /* events at the same time share the column */
            int lanes = 1, lane = 0;
            for (int j = 0; j < n; j++) {
                if (j == i || cal_ev[occ[j].ev].allday) continue;
                if (occ[j].s < occ[i].e && occ[j].e > occ[i].s) { lanes++; if (j < i) lane++; }
            }
            int lw = (colw - 4) / lanes;
            int y = top + (int)(s * hh), h = (int)((en - s) * hh) - 2;
            char t[160], a[16];
            cal_fmt_time(occ[i].s, a, sizeof a);
            snprintf(t, sizeof t, ndays == 1 ? "%s  %s%s%s" : "%s %s", a, e->title, ndays == 1 && e->where[0] ? "  -  " : "", ndays == 1 ? e->where : "");
            cal_chip(left + d * colw + 2 + lane * lw, y + 1, lw - 2, h < 16 ? 16 : h, e, t, ndays == 1 && i == cal_sel_occ);
        }
    }
}

static void draw_cal_year(void) {
    struct tm tm;
    localtime_r(&cal_day, &tm);
    int y = tm.tm_year + 1900, ws = cal_week_start();
    time_t ys = cal_make(y, 0, 1, 0, 0), ye = cal_make(y + 1, 0, 1, 0, 0);
    static CalOcc occ[CAL_MAX_OCC];
    int n = cal_occurrences(ys, ye, occ, CAL_MAX_OCC);
    static unsigned char busy[372];
    memset(busy, 0, sizeof busy);
    for (int i = 0; i < n; i++)
        for (time_t d = cal_midnight(occ[i].s); d < occ[i].e && d < ye; d = cal_add_days(d, 1)) {
            struct tm dt;
            localtime_r(&d, &dt);
            if (dt.tm_year + 1900 == y) busy[dt.tm_yday] = 1;
        }
    int top = cal_display ? 50 : 80, mw = (SCREEN_W - 16) / 4, mh = (SCREEN_H - top - (cal_display ? 6 : 34)) / 3;
    time_t today = cal_midnight(time(NULL));
    for (int m = 0; m < 12; m++) {
        int x = 8 + (m % 4) * mw, yy = top + (m / 4) * mh;
        int cur = m == tm.tm_mon && !cal_display;
        fill_round(x + 3, yy + 3, mw - 6, mh - 6, 10, cur ? C_PANEL : C_BG);
        char name[16];
        struct tm mt = tm;
        mt.tm_mon = m; mt.tm_mday = 1;
        strftime(name, sizeof name, "%B", &mt);
        draw_text(G.f_small, name, x + mw / 2, yy + 5, cur ? C_ACCENT : C_TEXT, 1, mw - 10);
        time_t first = cal_make(y, m, 1, 0, 0);
        struct tm ft;
        localtime_r(&first, &ft);
        int off = (ft.tm_wday - ws + 7) % 7, dim = cal_days_in_month(y, m);
        int cw = (mw - 16) / 7, rh = (mh - 34) / 6;
        for (int d = 1; d <= dim; d++) {
            int cell = off + d - 1, cx = x + 8 + (cell % 7) * cw, cy = yy + 28 + (cell / 7) * rh;
            time_t day = cal_make(y, m, d, 0, 0);
            struct tm dt;
            localtime_r(&day, &dt);
            int sel = day == cal_day && !cal_display;
            if (sel) fill_round(cx, cy, cw, rh, 4, C_ACCENT);
            else if (day == today) fill_round(cx, cy, cw, rh, 4, C_ACCENT2);
            char t[4];
            snprintf(t, sizeof t, "%d", d);
            /* days with something on are in the accent colour */
            if (rh >= 12) draw_text(G.f_small, t, cx + cw / 2, cy + (rh - 20) / 2, sel || day == today ? C_DARK : busy[dt.tm_yday] ? C_ACCENT : C_DIM, 1, 0);
        }
    }
}

static int cal_agenda_occ(CalOcc *occ, int max) {
    time_t from = cal_midnight(time(NULL));
    if (cal_day > from) from = cal_day;
    return cal_occurrences(from, cal_add_days(from, 60), occ, max);
}

static void draw_cal_agenda(void) {
    static CalOcc occ[CAL_MAX_OCC];
    int n = cal_agenda_occ(occ, CAL_MAX_OCC);
    int top = cal_display ? 54 : 84, y = top, bottom = SCREEN_H - (cal_display ? 8 : 40);
    if (!n) { draw_text(G.f_med, "Nothing in the next 60 days", SCREEN_W / 2, 200, C_DIM, 1, 0); return; }
    if (cal_sel_occ < 0) cal_sel_occ = 0;
    if (cal_sel_occ >= n) cal_sel_occ = n - 1;
    /* scroll so the chosen one is shown */
    static int first;
    if (cal_sel_occ < first) first = cal_sel_occ;
    for (;;) {
        int yy = top, last = -1;
        time_t lastday = 0;
        for (int i = first; i < n; i++) {
            time_t d = cal_midnight(occ[i].s);
            if (d != lastday) { yy += 30; lastday = d; }
            yy += 40;
            if (yy > bottom) break;
            last = i;
        }
        if (cal_sel_occ <= last || first >= cal_sel_occ) break;
        first++;
    }
    time_t lastday = 0, today = cal_midnight(time(NULL));
    for (int i = first; i < n; i++) {
        time_t d = cal_midnight(occ[i].s);
        if (d != lastday) {
            if (y + 70 > bottom) break;
            struct tm dt;
            localtime_r(&d, &dt);
            char t[48];
            if (d == today) snprintf(t, sizeof t, "Today");
            else if (d == cal_add_days(today, 1)) snprintf(t, sizeof t, "Tomorrow");
            else strftime(t, sizeof t, "%A, %B %-d", &dt);
            draw_text(G.f_small, t, 20, y + 4, d == today ? C_ACCENT : C_DIM, 0, 0);
            y += 30;
            lastday = d;
        }
        if (y + 40 > bottom) break;
        CalEv *e = &cal_ev[occ[i].ev];
        int sel = i == cal_sel_occ && !cal_display;
        char when[48], a[16], b[16], t[240];
        if (e->allday) snprintf(when, sizeof when, "All day");
        else { cal_fmt_time(occ[i].s, a, sizeof a); cal_fmt_time(occ[i].e, b, sizeof b); snprintf(when, sizeof when, "%s - %s", a, b); }
        fill_round(14, y, SCREEN_W - 28, 36, 10, sel ? C_ACCENT : C_PANEL);
        fill_round(14, y, 6, 36, 3, CAL_COLORS[e->color & 7]);
        draw_text(G.f_small, when, 30, y + 7, sel ? C_DARK : C_DIM, 0, 150);
        snprintf(t, sizeof t, "%s%s%s", e->title, e->where[0] ? "  -  " : "", e->where);
        draw_text(G.f_med, t, 190, y + 4, sel ? C_DARK : C_TEXT, 0, SCREEN_W - 220);
        y += 40;
    }
}

static void draw_cal_detail(void) {
    CalEv *e = &cal_ev[cal_detail];
    draw_header(e->title);
    char a[64], b[64], t[200];
    struct tm st;
    localtime_r(&cal_detail_s, &st);
    strftime(a, sizeof a, "%A, %B %-d, %Y", &st);
    draw_text(G.f_med, a, 30, 70, C_TEXT, 0, SCREEN_W - 60);
    if (e->allday) snprintf(t, sizeof t, "All day");
    else {
        cal_fmt_time(cal_detail_s, a, sizeof a);
        cal_fmt_time(cal_detail_s + (e->end - e->start), b, sizeof b);
        snprintf(t, sizeof t, "%s - %s", a, b);
    }
    draw_text(G.f_med, t, 30, 104, C_ACCENT2, 0, 0);
    int y = 146;
    if (e->freq) {
        static const char *fq[5] = {"", "Every day", "Every week", "Every month", "Every year"};
        draw_text(G.f_small, fq[e->freq], 30, y, C_DIM, 0, 0); y += 28;
    }
    if (e->where[0]) { draw_text(G.f_small, e->where, 30, y, C_TEXT, 0, SCREEN_W - 60); y += 28; }
    snprintf(t, sizeof t, "Calendar: %s", cal_src_name[e->src < cal_nsrc ? e->src : 0]);
    draw_text(G.f_small, t, 30, y, C_DIM, 0, 0); y += 34;
    if (e->notes[0]) draw_wrapped(G.f_small, e->notes, 30, y, SCREEN_W - 60, 24, 0, 8, C_TEXT);
    draw_footer(e->src == 0 ? "A  edit     X  delete     B  back" : "B  back   (a linked calendar: change it where it comes from)");
}

/* the editor */
enum { CF_TITLE, CF_DATE, CF_ALLDAY, CF_START, CF_LEN, CF_REPEAT, CF_COLOR, CF_WHERE, CF_NOTES, CF_SAVE, CF_N };

static void draw_cal_edit(void) {
    CalEv *e = &cal_ed;
    draw_header(cal_ed_new ? "New event" : "Edit event");
    static const char *names[CF_N] = {"Title", "Date", "All day", "Starts", "Lasts", "Repeats", "Colour", "Where", "Notes", ""};
    static const char *fq[5] = {"Never", "Every day", "Every week", "Every month", "Every year"};
    int y = 54, rh = 39;
    for (int f = 0; f < CF_N; f++) {
        if ((f == CF_START || f == CF_LEN) && e->allday) continue;
        int sel = f == cal_ed_field;
        if (sel) fill_round(16, y, SCREEN_W - 32, rh - 4, 10, C_ACCENT);
        Col c = sel ? C_DARK : C_TEXT;
        if (f == CF_SAVE) { draw_text(G.f_med, cal_ed_new ? "Add to the calendar" : "Save", SCREEN_W / 2, y + 3, c, 1, 0); y += rh; continue; }
        draw_text(G.f_med, names[f], 32, y + 3, sel ? C_DARK : C_DIM, 0, 0);
        char v[200], a[16];
        struct tm st;
        localtime_r(&e->start, &st);
        switch (f) {
        case CF_TITLE: snprintf(v, sizeof v, "%s", e->title[0] ? e->title : "(type a title)"); break;
        case CF_DATE: strftime(v, sizeof v, "< %a, %b %-d, %Y >", &st); break;
        case CF_ALLDAY: snprintf(v, sizeof v, "< %s >", e->allday ? "Yes" : "No"); break;
        case CF_START: cal_fmt_time(e->start, a, sizeof a); snprintf(v, sizeof v, "< %s >", a); break;
        case CF_LEN: {
            int m = (int)((e->end - e->start) / 60);
            if (m % 60) snprintf(v, sizeof v, "< %d h %d min >", m / 60, m % 60); else snprintf(v, sizeof v, "< %d hour%s >", m / 60, m / 60 == 1 ? "" : "s");
            break;
        }
        case CF_REPEAT: snprintf(v, sizeof v, "< %s >", fq[e->freq]); break;
        case CF_COLOR: snprintf(v, sizeof v, "< %s >", CAL_COLOR_NAMES[e->color & 7]); fill_round(SCREEN_W - 240, y + 9, 18, 18, 9, CAL_COLORS[e->color & 7]); break;
        case CF_WHERE: snprintf(v, sizeof v, "%s", e->where[0] ? e->where : "none"); break;
        case CF_NOTES: snprintf(v, sizeof v, "%s", e->notes[0] ? e->notes : "none"); break;
        default: v[0] = 0;
        }
        draw_text(G.f_med, v, SCREEN_W - 32, y + 3, c, 2, SCREEN_W - 200);
        y += rh;
    }
    const char *hint = cal_ed_field == CF_TITLE || cal_ed_field == CF_WHERE || cal_ed_field == CF_NOTES ? "A  type     X  clear     B  cancel"
                     : cal_ed_field == CF_SAVE ? "A  save     B  cancel"
                     : cal_ed_field == CF_START ? "LEFT/RIGHT  15 minutes (hold: faster)     B  cancel"
                     : "LEFT/RIGHT  change     B  cancel";
    draw_footer(hint);
}

static void draw_calendar(void) {
    if (cal_ed_open) { draw_cal_edit(); return; }
    if (cal_detail >= 0 && cal_detail < cal_nev) { draw_cal_detail(); return; }
    cal_header();
    switch (cal_view) {
    case 0: draw_cal_days(1); break;
    case 1: draw_cal_days(7); break;
    case 2: draw_cal_month(); break;
    case 3: draw_cal_year(); break;
    default: draw_cal_agenda(); break;
    }
    if (cal_display) return;
    static const char *hints[5] = {
        "UP/DOWN  event     LEFT/RIGHT  day     A  open     X  new     Y  today     L/R  view     START  display",
        "LEFT/RIGHT  day     UP/DOWN  hours     X  new     Y  today     L/R  view     START  display     B  back",
        "D-PAD  day     A  that day     X  new     Y  today     L/R  view     START  display     B  back",
        "D-PAD  day     A  that month     Y  today     L/R  view     START  display     B  back",
        "UP/DOWN  event     A  open     X  new     Y  today     L/R  view     START  display     B  back"};
    draw_footer(cal_tabf ? "LEFT/RIGHT  view     DOWN  back to the calendar     B  back" : hints[cal_view]);
}

/* ---- buttons ---- */
static void cal_new_event(void) {
    memset(&cal_ed, 0, sizeof cal_ed);
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    int h = cal_day == cal_midnight(now) ? tm.tm_hour + 1 : 9;
    if (h > 23) h = 23;
    struct tm d;
    localtime_r(&cal_day, &d);
    cal_ed.start = cal_make(d.tm_year + 1900, d.tm_mon, d.tm_mday, h, 0);
    cal_ed.end = cal_ed.start + 3600;
    cal_ed.interval = 1;
    snprintf(cal_ed.uid, sizeof cal_ed.uid, "%ld-%d@ember", (long)now, rand() % 100000);
    cal_ed_idx = -1;
    cal_ed_new = 1;
    cal_ed_open = 1;
    cal_ed_field = CF_TITLE;
}

static void cal_edit_event(int i) {
    cal_ed = cal_ev[i];
    cal_ed_idx = i;
    cal_ed_new = 0;
    cal_ed_open = 1;
    cal_ed_field = CF_TITLE;
}

static void cal_kb_done(const char *text) {
    char *dst = cal_kb_field == CF_TITLE ? cal_ed.title : cal_kb_field == CF_WHERE ? cal_ed.where : cal_ed.notes;
    size_t n = cal_kb_field == CF_TITLE ? sizeof cal_ed.title : cal_kb_field == CF_WHERE ? sizeof cal_ed.where : sizeof cal_ed.notes;
    snprintf(dst, n, "%s", text);
    trim(dst);
}

static void cal_edit_input(enum Action a) {
    CalEv *e = &cal_ed;
    int d = a == A_RIGHT ? 1 : a == A_LEFT ? -1 : 0;
    if (a == A_BACK) { cal_ed_open = 0; return; }
    if (a == A_UP || a == A_DOWN) {
        do cal_ed_field = (cal_ed_field + CF_N + (a == A_DOWN ? 1 : -1)) % CF_N;
        while (e->allday && (cal_ed_field == CF_START || cal_ed_field == CF_LEN));
        return;
    }
    if (a == A_X && (cal_ed_field == CF_TITLE || cal_ed_field == CF_WHERE || cal_ed_field == CF_NOTES)) { cal_kb_done(""); return; }
    time_t len = e->end - e->start;
    switch (cal_ed_field) {
    case CF_TITLE: case CF_WHERE: case CF_NOTES:
        if (a == A_OK) {
            cal_kb_field = cal_ed_field;
            kb_open(cal_ed_field == CF_TITLE ? "Event title" : cal_ed_field == CF_WHERE ? "Where" : "Notes", KB_CAL,
                    cal_ed_field == CF_TITLE ? e->title : cal_ed_field == CF_WHERE ? e->where : e->notes);
        }
        break;
    case CF_DATE: if (d) { e->start = cal_add_days(e->start, d); e->end = e->start + len; } break;
    case CF_ALLDAY:
        if (d || a == A_OK) {
            e->allday = !e->allday;
            if (e->allday) { e->start = cal_midnight(e->start); e->end = cal_add_days(e->start, 1); }
            else { e->start += 9 * 3600; e->end = e->start + 3600; }
        }
        break;
    case CF_START: if (d) { e->start += d * 900; e->end = e->start + len; } break;
    case CF_LEN: if (d) { len += d * 900; if (len < 900) len = 900; if (len > 24 * 3600) len = 24 * 3600; e->end = e->start + len; } break;
    case CF_REPEAT: if (d) { e->freq = (e->freq + 5 + d) % 5; e->byday = 0; } break;
    case CF_COLOR: if (d) e->color = (e->color + 8 + d) % 8; break;
    case CF_SAVE:
        if (a == A_OK) {
            if (!e->title[0]) { toast("Give it a title first"); cal_ed_field = CF_TITLE; return; }
            if (cal_ed_idx >= 0 && cal_ed_idx < cal_nev) cal_ev[cal_ed_idx] = *e;
            else if (cal_nev < CAL_MAX_EV) cal_ev[cal_nev++] = *e;
            cal_save();
            cal_ed_open = 0;
            cal_detail = -1;
            cal_day = cal_midnight(e->start);
            toast(cal_ed_new ? "Added" : "Saved");
        }
        break;
    }
}

static void cal_delete(int i) {
    if (i < 0 || i >= cal_nev || cal_ev[i].src != 0) return;
    memmove(&cal_ev[i], &cal_ev[i + 1], (size_t)(cal_nev - i - 1) * sizeof(CalEv));
    cal_nev--;
    cal_save();
    toast("Deleted");
}

/* two days in the same month (year = 0) or the same year (year = 1) */
static int cal_same(time_t a, time_t b, int year) {
    struct tm x, y;
    localtime_r(&a, &x);
    localtime_r(&b, &y);
    return x.tm_year == y.tm_year && (year || x.tm_mon == y.tm_mon);
}

static void calendar_input(enum Action a) {
    if (cal_ed_open) { cal_edit_input(a); return; }
    if (cal_detail >= 0) {
        if (a == A_BACK) cal_detail = -1;
        else if (a == A_OK && cal_ev[cal_detail].src == 0) cal_edit_event(cal_detail);
        else if (a == A_X && cal_ev[cal_detail].src == 0) {
            static Uint32 armed;
            if (SDL_GetTicks() - armed < 3000) { cal_delete(cal_detail); cal_detail = -1; armed = 0; }
            else { armed = SDL_GetTicks(); toast(cal_ev[cal_detail].freq ? "Press X again to delete it (every time it repeats)" : "Press X again to delete it"); }
        }
        return;
    }
    if (cal_display) {                         /* any button leaves display mode */
        cal_display = 0;
        frame_night_check(0);
        return;
    }
    if (cal_tabf) {                            /* on the view tabs */
        if (a == A_LEFT || a == A_RIGHT) { cal_view = (cal_view + 5 + (a == A_RIGHT ? 1 : -1)) % 5; cal_sel_occ = -1; return; }
        if (a == A_DOWN || a == A_OK) { cal_tabf = 0; return; }
        if (a != A_BACK && a != A_MENU && a != A_X && a != A_Y && a != A_PGUP && a != A_PGDN && a != A_SEARCH) return;
        cal_tabf = 0;
    }
    if (a == A_MENU) { cal_display = 1; toast("Display mode: the screen stays on. Any button to leave"); return; }
    if (a == A_BACK) { G.screen = cal_ret; return; }
    if (a == A_PGUP || a == A_PGDN) { cal_view = (cal_view + 5 + (a == A_PGDN ? 1 : -1)) % 5; cal_sel_occ = -1; return; }
    if (a == A_Y) { cal_day = cal_midnight(time(NULL)); cal_sel_occ = -1; return; }
    if (a == A_X) { cal_new_event(); return; }
    if (a == A_SEARCH) { pref_set_int("ember/cal_monday", !cal_week_start()); toast(cal_week_start() ? "Weeks start on Monday" : "Weeks start on Sunday"); return; }
    switch (cal_view) {
    case 0: {                                  /* day: up/down chooses an event */
        static CalOcc occ[CAL_MAX_OCC];
        int n = cal_occurrences(cal_day, cal_add_days(cal_day, 1), occ, CAL_MAX_OCC);
        if (a == A_LEFT || a == A_RIGHT) { cal_day = cal_add_days(cal_day, a == A_RIGHT ? 1 : -1); cal_sel_occ = -1; }
        if (a == A_UP && cal_sel_occ <= 0) { cal_tabf = 1; cal_sel_occ = -1; return; }   /* up past the first: the tabs */
        if (a == A_UP && n) cal_sel_occ--;
        if (a == A_DOWN && n) cal_sel_occ = (cal_sel_occ + 1) % n;
        if (cal_sel_occ >= 0 && cal_sel_occ < n) {
            struct tm st;
            localtime_r(&occ[cal_sel_occ].s, &st);
            if (!cal_ev[occ[cal_sel_occ].ev].allday) { if (st.tm_hour < cal_scroll_hour) cal_scroll_hour = st.tm_hour; if (st.tm_hour > cal_scroll_hour + 10) cal_scroll_hour = st.tm_hour - 10; }
            if (a == A_OK) { cal_detail = occ[cal_sel_occ].ev; cal_detail_s = occ[cal_sel_occ].s; }
        }
        break;
    }
    case 1:
        if (a == A_LEFT || a == A_RIGHT) cal_day = cal_add_days(cal_day, a == A_RIGHT ? 1 : -1);
        if (a == A_UP && cal_scroll_hour == 0) { cal_tabf = 1; return; }
        if (a == A_UP && cal_scroll_hour > 0) cal_scroll_hour--;
        if (a == A_DOWN && cal_scroll_hour < 12) cal_scroll_hour++;
        if (a == A_OK) { cal_view = 0; cal_sel_occ = -1; }
        break;
    case 2:
        if (a == A_UP && !cal_same(cal_day, cal_add_days(cal_day, -7), 0)) { cal_tabf = 1; return; }   /* the first week: the tabs */
        if (a == A_LEFT || a == A_RIGHT) cal_day = cal_add_days(cal_day, a == A_RIGHT ? 1 : -1);
        if (a == A_UP || a == A_DOWN) cal_day = cal_add_days(cal_day, a == A_DOWN ? 7 : -7);
        if (a == A_OK) { cal_view = 0; cal_sel_occ = -1; }
        break;
    case 3:
        if (a == A_UP && !cal_same(cal_day, cal_add_days(cal_day, -7), 1)) { cal_tabf = 1; return; }   /* the first week of the year */
        if (a == A_LEFT || a == A_RIGHT) cal_day = cal_add_days(cal_day, a == A_RIGHT ? 1 : -1);
        if (a == A_UP || a == A_DOWN) cal_day = cal_add_days(cal_day, a == A_DOWN ? 7 : -7);
        if (a == A_OK) cal_view = 2;
        break;
    default: {
        static CalOcc occ[CAL_MAX_OCC];
        int n = cal_agenda_occ(occ, CAL_MAX_OCC);
        if (a == A_UP && cal_sel_occ <= 0) { cal_tabf = 1; return; }
        if (a == A_UP && n) cal_sel_occ--;
        if (a == A_DOWN && n) cal_sel_occ = cal_sel_occ + 1 < n ? cal_sel_occ + 1 : n - 1;
        if (a == A_LEFT || a == A_RIGHT) { cal_day = cal_add_days(cal_day, a == A_RIGHT ? 7 : -7); cal_sel_occ = 0; }
        if (a == A_OK && cal_sel_occ >= 0 && cal_sel_occ < n) { cal_detail = occ[cal_sel_occ].ev; cal_detail_s = occ[cal_sel_occ].s; }
        break;
    }
    }
}
