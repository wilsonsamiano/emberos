/* ---------- Today's game: a daily challenge with streaks ----------
 *
 * Each day Ember picks one game from the library, the same one for everyone
 * on the device that day. It is the "Today's game" tile on the Home screen
 * (with its box art). Playing it for DAILY_GOAL seconds (10 minutes, added
 * up over the day) completes the day; days completed one after another are a
 * streak. Each player (profiles.h) has their own streak, so the screen shows
 * everyone's.
 *
 * The pick: a game from every console on Home (so only consoles this device
 * runs: heavier ones aren't there on weaker devices), weighted by how many
 * games each console has, never a port, a PC store (Steam, Heroic, GOG), a
 * hidden game or an arcade BIOS, and not one picked in the last two weeks.
 * It is kept in DATA/ember/daily-pick.txt, "YYYYMMDD<TAB>console<TAB>path",
 * today's first and then the earlier ones, so it stays the same all day even
 * when games are added or the device restarts.
 *
 * Each player's progress: <player's data folder>/daily.txt (DATA/ember for
 * the first player, DATA/ember/profiles/<folder> for the others):
 *   day <YYYYMMDD> <seconds of that day's game played that day>
 *   streak <days in a row> <YYYYMMDD of the last day completed>
 *   best <longest streak>
 *   done <days completed in all>
 *
 * Days are the device's own (its time zone, Settings > Time zone).
 */

#define DAILY_GOAL 600                 /* seconds of today's game: 10 minutes */
#define DAILY_KEEP 14                  /* earlier picks remembered (not picked again) */

typedef struct { int day, last, streak, best, done; long secs; } DailyProg;

static struct {
    int day;                           /* the YYYYMMDD the pick is for (0: none yet) */
    int sys;                           /* -1: no game to pick */
    char path[PATH_LEN], name[160];
    char genre[48], year[8];
    Uint32 checked;                    /* the last time the date was looked at */
    int prog_for;                      /* the player whose progress is in prog (-1: none) */
    DailyProg prog;
    SDL_Texture *art;                  /* the box art, for the tile and the screen */
    char art_for[PATH_LEN];
    int art_none;
    int ret;                           /* the screen it goes back to */
} dly = {0, -1, "", "", "", "", 0, -1, {0}, NULL, "", 0, SCR_HOME};

static int ymd_of(time_t t) {
    struct tm tm;
    localtime_r(&t, &tm);
    return (tm.tm_year + 1900) * 10000 + (tm.tm_mon + 1) * 100 + tm.tm_mday;
}
static int ymd_today(void) { return ymd_of(time(NULL)); }
/* the day before (noon, so a clock change doesn't skip or repeat a day) */
static int ymd_before(int ymd) {
    struct tm tm = {0};
    tm.tm_year = ymd / 10000 - 1900;
    tm.tm_mon = ymd / 100 % 100 - 1;
    tm.tm_mday = ymd % 100 - 1;
    tm.tm_hour = 12;
    tm.tm_isdst = -1;
    return ymd_of(mktime(&tm));
}

/* ---------- each player's progress ---------- */
static void daily_prog_path(int player, char *p, size_t n) {
    if (player <= 0 || player >= nprof) snprintf(p, n, "%s/ember/daily.txt", G.data_dir);
    else snprintf(p, n, "%s/ember/profiles/%s/daily.txt", G.data_dir, profs[player].dir);
}

static void daily_prog_read(int player, DailyProg *d) {
    memset(d, 0, sizeof *d);
    char p[PATH_LEN + 64], line[128];
    daily_prog_path(player, p, sizeof p);
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        long a = 0, b = 0;
        if (sscanf(line, "day %ld %ld", &a, &b) == 2) { d->day = (int)a; d->secs = b; }
        else if (sscanf(line, "streak %ld %ld", &a, &b) == 2) { d->streak = (int)a; d->last = (int)b; }
        else if (sscanf(line, "best %ld", &a) == 1) d->best = (int)a;
        else if (sscanf(line, "done %ld", &a) == 1) d->done = (int)a;
    }
    fclose(f);
}

static void daily_prog_write(int player, const DailyProg *d) {
    char p[PATH_LEN + 64], tmp[PATH_LEN + 72], dir[PATH_LEN + 64];
    daily_prog_path(player, p, sizeof p);
    snprintf(dir, sizeof dir, "%s", p);
    char *sl = strrchr(dir, '/');
    if (sl) { *sl = 0; pf_mkdirs(dir); }
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "day %d %ld\nstreak %d %d\nbest %d\ndone %d\n", d->day, d->secs, d->streak, d->last, d->best, d->done);
    if (fclose(f) == 0) rename(tmp, p);
}

/* the streak as it stands today: still going if the last day done was today or yesterday */
static int daily_streak_now(const DailyProg *d, int today) {
    if (d->streak <= 0) return 0;
    return d->last == today || d->last == ymd_before(today) ? d->streak : 0;
}
static long daily_secs_today(const DailyProg *d, int today) { return d->day == today ? d->secs : 0; }
static int daily_done_today(const DailyProg *d, int today) { return d->last == today && d->streak > 0; }

/* ---------- today's pick ---------- */
static int daily_sys_ok(int sys) {
    const System *s = &G.systems[sys];
    if (!strcmp(s->core, "port")) return 0;
    static const char *no[] = {"steam", "heroic", "gog", "ports", "pcports", "android", NULL};
    for (int i = 0; no[i]; i++) if (!strcmp(s->id, no[i])) return 0;
    return !(DESKTOP && !strcmp(s->core, "app:ports"));
}

/* arcade BIOS sets sit with the games but don't play on their own */
static int daily_is_bios(const char *path) {
    static const char *bios[] = {"neogeo", "pgm", "naomi", "naomi2", "awbios", "hod2bios", "skns", "stvbios", "qsound",
                                 "decocass", "isgsm", "nmk004", "ym2608", "cpzn1", "cpzn2", "konamigv", "kick", "megatech",
                                 "playch10", "nss", "coleco", "msx", "spec128", "fdsbios", "segacd", NULL};
    const char *b = strrchr(path, '/');
    b = b ? b + 1 : path;
    char name[64];
    snprintf(name, sizeof name, "%s", b);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    for (int i = 0; bios[i]; i++) if (!strcasecmp(name, bios[i])) return 1;
    return !strncasecmp(name, "bios", 4) || strstr(name, "[BIOS]") != NULL;
}

static void daily_fill_info(void) {
    const char *b = strrchr(dly.path, '/');
    make_label(b ? b + 1 : dly.path, dly.name, sizeof dly.name);
    dly.genre[0] = dly.year[0] = 0;
    MEnt *m = media_get(dly.sys, dly.path);
    if (m) {
        if (m->f[MF_NAME] && m->f[MF_NAME][0]) snprintf(dly.name, sizeof dly.name, "%s", m->f[MF_NAME]);
        if (m->f[MF_GENRE]) genre_main(m->f[MF_GENRE], dly.genre, sizeof dly.genre);
        if (m->f[MF_YEAR]) snprintf(dly.year, sizeof dly.year, "%.4s", m->f[MF_YEAR]);
    }
}

static void daily_pick_path(char *p, size_t n) { snprintf(p, n, "%s/ember/daily-pick.txt", G.data_dir); }

/* today's game: the one already picked for today, or a new pick */
static void daily_pick(int today) {
    char p[PATH_LEN + 64], line[PATH_LEN + 96];
    char (*old)[PATH_LEN + 48] = calloc(DAILY_KEEP + 1, sizeof *old);
    int nold = 0;
    dly.day = today;
    dly.sys = -1;
    dly.path[0] = 0;
    if (!old) return;
    daily_pick_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (f) {
        while (nold <= DAILY_KEEP && fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            char *t1 = strchr(line, '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL;
            if (!t2) continue;
            *t1 = *t2 = 0;
            if (atoi(line) == today && dly.sys < 0) {
                int sys = find_system(t1 + 1);
                if (sys >= 0 && file_exists(t2 + 1) && !hidden_skip(t2 + 1)) {
                    dly.sys = sys;
                    snprintf(dly.path, sizeof dly.path, "%s", t2 + 1);
                }
                continue;                     /* (today's line is written again below) */
            }
            snprintf(old[nold++], sizeof old[0], "%s\t%s\t%s", line, t1 + 1, t2 + 1);
        }
        fclose(f);
    }
    if (dly.sys < 0) {
        long total = 0;
        for (int v = 0; v < G.nvis; v++) if (daily_sys_ok(G.vis[v])) total += G.systems[G.vis[v]].rom_count;
        if (total > 0) {
            if (!G.scratch) G.scratch = calloc(MAX_ROMS, sizeof(Rom));
            for (int tries = 0; tries < 12 && dly.sys < 0 && G.scratch; tries++) {
                unsigned h = 2166136261u;
                h = (h ^ (unsigned)today) * 16777619u;
                h = (h ^ (unsigned)tries * 2654435761u) * 16777619u;
                h ^= h >> 15;
                long k = (long)(h % (unsigned long)total);
                int sys = -1;
                for (int v = 0; v < G.nvis && sys < 0; v++) {
                    if (!daily_sys_ok(G.vis[v])) continue;
                    if (k < G.systems[G.vis[v]].rom_count) sys = G.vis[v];
                    else k -= G.systems[G.vis[v]].rom_count;
                }
                if (sys < 0) break;
                int got = scan_system(&G.systems[sys], G.scratch, MAX_ROMS);
                if (got <= 0) continue;
                const Rom *r = &G.scratch[k % got];
                if (daily_is_bios(r->path) || hidden_skip(r->path)) continue;
                int seen = 0;
                for (int i = 0; i < nold && !seen; i++) {
                    char *pp = strrchr(old[i], '\t');
                    seen = pp && !strcmp(pp + 1, r->path);
                }
                if (seen && tries < 11) continue;   /* (a small library: an old one is better than none) */
                dly.sys = sys;
                snprintf(dly.path, sizeof dly.path, "%s", r->path);
            }
        }
        if (dly.sys >= 0) {
            char d[PATH_LEN];
            snprintf(d, sizeof d, "%s/ember", G.data_dir);
            pf_mkdirs(d);
            char tmp[PATH_LEN + 72];
            snprintf(tmp, sizeof tmp, "%s.tmp", p);
            FILE *w = fopen(tmp, "w");
            if (w) {
                fprintf(w, "%d\t%s\t%s\n", today, G.systems[dly.sys].id, dly.path);
                for (int i = 0; i < nold && i < DAILY_KEEP; i++) fprintf(w, "%s\n", old[i]);
                if (fclose(w) == 0) rename(tmp, p);
            }
        }
    }
    free(old);
    if (dly.sys >= 0) daily_fill_info();
    dly.art_for[0] = 0;                       /* a new picture */
    dly.art_none = 0;
}

/* up to date: today's pick and this player's progress (cheap: called every frame) */
static void daily_check(void) {
    if (dly.day && SDL_GetTicks() - dly.checked < 1000 && dly.prog_for == prof_cur) return;
    dly.checked = SDL_GetTicks();
    int today = ymd_today();
    if (dly.day != today || (dly.sys >= 0 && !file_exists(dly.path))) daily_pick(today);
    if (dly.prog_for != prof_cur) {
        daily_prog_read(prof_cur, &dly.prog);
        dly.prog_for = prof_cur;
    }
}

/* the games were rescanned or hidden: pick again if today's went away */
static void daily_forget(void) { dly.day = 0; dly.prog_for = -1; }

static int daily_has(void) {
    daily_check();
    return dly.sys >= 0;
}

/* from play_add: time played in a game, for today's challenge */
static void daily_played(const char *path, long secs) {
    if (secs <= 0 || !daily_has() || strcmp(path, dly.path)) return;
    int today = dly.day;
    DailyProg *d = &dly.prog;
    if (d->day != today) { d->day = today; d->secs = 0; }
    int was = daily_done_today(d, today);
    d->secs += secs;
    if (!was && d->secs >= DAILY_GOAL) {
        d->streak = daily_streak_now(d, today) + 1;   /* yesterday's goes on, or a new one starts */
        d->last = today;
        if (d->streak > d->best) d->best = d->streak;
        d->done++;
        char m[160];
        if (d->streak >= 2) snprintf(m, sizeof m, tr("Today's game: done! %d days in a row"), d->streak);
        else snprintf(m, sizeof m, "%s", tr("Today's game: done! Come back tomorrow for a new one"));
        toast(m);
        G.toast_until = SDL_GetTicks() + 5000;
    }
    daily_prog_write(prof_cur, d);
}

/* ---------- the Home tile ---------- */
static void daily_tile_sub(char *sub, size_t n) {
    if (!daily_has()) { snprintf(sub, n, "%s", tr("no games yet")); return; }
    int today = dly.day, st = daily_streak_now(&dly.prog, today);
    if (daily_done_today(&dly.prog, today))
        snprintf(sub, n, st >= 2 ? tr("done  \xC2\xB7  %d days in a row") : tr("done today"), st);
    else if (st >= 1) snprintf(sub, n, st == 1 ? tr("%s  \xC2\xB7  1-day streak") : tr("%s  \xC2\xB7  %d-day streak"), dly.name, st);
    else snprintf(sub, n, "%s", dly.name);
}

static SDL_Texture *daily_art(void) {
    if (!daily_has()) return NULL;
    if (!strcmp(dly.art_for, dly.path)) return dly.art;
    if (dly.art) SDL_DestroyTexture(dly.art);
    dly.art = NULL;
    static int job;                       /* it loads beside the drawing (picload.h) */
    SDL_Surface *sf = NULL;
    const char *id = G.systems[dly.sys].id;
    if (pic_start()) {
        static char job_for[PATH_LEN];
        int r = strcmp(job_for, dly.path) ? -1 : pic_take(job, 0, 1, &sf);
        if (r < 0) {
            pic_cancel(job);
            job = pic_ask(id, dly.path, art_media(id, dly.path), 0);
            snprintf(job_for, sizeof job_for, "%s", dly.path);
        }
        if (r <= 0) return NULL;
        job = 0;
    } else {
        char p[PATH_LEN + 600];
        if (art_find(id, dly.path, p, sizeof p)) sf = load_art_cached(p);
    }
    snprintf(dly.art_for, sizeof dly.art_for, "%s", dly.path);
    if (!sf) return NULL;
    dly.art = SDL_CreateTextureFromSurface(G.ren, sf);
    SDL_FreeSurface(sf);
    return dly.art;
}

/* the box art in the tile's picture square; 0 when there is none (the icon is drawn) */
static int daily_tile_art(int x, int y, int w, int h) {
    SDL_Texture *t = daily_art();
    if (!t) return 0;
    draw_art(t, x, y, w, h);
    return 1;
}

/* ---------- the "Today's game" screen ---------- */
static void daily_open(int ret) {
    dly.ret = ret;
    dly.prog_for = -1;                   /* read again: it may have changed on another screen */
    daily_check();
    G.screen = SCR_DAILY;
}

static void daily_input(int act) {
    enum Action a = (enum Action)act;
    if (a == A_BACK) { G.screen = dly.ret == SCR_SETTINGS ? SCR_SETTINGS : SCR_HOME; return; }
    if (!daily_has()) return;
    if (a == A_OK) {
        if (!file_exists(dly.path)) { daily_forget(); toast("That game isn't on the card any more"); return; }
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s", dly.path);
        launch(dly.sys, path);
    } else if (a == A_X) gmenu_open(dly.sys, dly.path);
}

static void daily_bar(int x, int y, int w, int h, long secs) {
    fill_round(x, y, w, h, h / 2, C_PANEL);
    int fw = (int)((long)w * (secs > DAILY_GOAL ? DAILY_GOAL : secs) / DAILY_GOAL);
    if (fw > 0) fill_round(x, y, fw < h ? h : fw, h, h / 2, C_ACCENT);
}

static void draw_daily(void) {
    draw_header("Today's game");
    if (!daily_has()) {
        draw_text(G.f_med, "No games yet", SCREEN_W / 2, 180, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, "Add games, and Ember picks one for you every day.", SCREEN_W / 2, 220, C_DIM, 1, SCREEN_W - 40);
        draw_footer("B  back");
        return;
    }
    int today = dly.day;
    const DailyProg *d = &dly.prog;
    /* the box art on the left */
    int aw = SCREEN_W < 700 ? 200 : 230, ah = 250, ax = 20, ay = 62;
    SDL_Texture *t = daily_art();
    if (t) draw_art(t, ax, ay, aw, ah);
    else {
        fill_round(ax, ay, aw, ah, 16, C_PANEL);
        draw_text(G.f_med, sys_name(dly.sys), ax + aw / 2, ay + ah / 2 - 12, C_DIM, 1, aw - 20);
    }
    /* the game and today's goal on the right */
    int x = ax + aw + 22, w = SCREEN_W - x - 20, y = ay;
    draw_text(G.f_med, dly.name, x, y, C_TEXT, 0, w);
    y += 34;
    char b[160];
    if (dly.genre[0] && dly.year[0]) snprintf(b, sizeof b, "%s  \xC2\xB7  %s  \xC2\xB7  %s", sys_name(dly.sys), dly.genre, dly.year);
    else if (dly.genre[0] || dly.year[0]) snprintf(b, sizeof b, "%s  \xC2\xB7  %s", sys_name(dly.sys), dly.genre[0] ? dly.genre : dly.year);
    else snprintf(b, sizeof b, "%s", sys_name(dly.sys));
    draw_text(G.f_small, b, x, y, C_DIM, 0, w);
    y += 40;
    long secs = daily_secs_today(d, today);
    int done = daily_done_today(d, today);
    if (done) draw_text(G.f_small, "Done for today! A new game tomorrow.", x, y, C_TEXT, 0, w);
    else if (secs >= 60) {
        snprintf(b, sizeof b, tr("%ld of %d minutes played today"), secs / 60, DAILY_GOAL / 60);
        draw_text(G.f_small, b, x, y, C_TEXT, 0, w);
    } else {
        snprintf(b, sizeof b, tr("Play it for %d minutes today"), DAILY_GOAL / 60);
        draw_text(G.f_small, b, x, y, C_TEXT, 0, w);
    }
    y += 30;
    daily_bar(x, y, w, 14, done ? DAILY_GOAL : secs);
    y += 34;
    int st = daily_streak_now(d, today);
    if (st >= 2) snprintf(b, sizeof b, tr("Streak: %d days in a row"), st);
    else if (st == 1) snprintf(b, sizeof b, "%s", tr("Streak: 1 day"));
    else snprintf(b, sizeof b, "%s", tr("Streak: none yet"));
    draw_text(G.f_med, b, x, y, st ? C_ACCENT : C_TEXT, 0, w);
    y += 34;
    if (d->best > 0) {
        if (d->best == 1) snprintf(b, sizeof b, tr("Best: 1 day  \xC2\xB7  %d done in all"), d->done);
        else snprintf(b, sizeof b, tr("Best: %d days  \xC2\xB7  %d done in all"), d->best, d->done);
        draw_text(G.f_small, b, x, y, C_DIM, 0, w);
    } else draw_text(G.f_small, "Play today's game each day to build a streak.", x, y, C_DIM, 0, w);

    /* everyone's streaks, with two or more players (highlighted: done today) */
    if (nprof >= 2) {
        int ry = ay + ah + 12, cols = nprof < 4 ? nprof : 4, gap = 10;
        draw_text(G.f_small, "Everyone's days in a row  \xC2\xB7  lit up: done today", 20, ry, C_DIM, 0, SCREEN_W - 40);
        ry += 26;
        int cw = (SCREEN_W - 40 - gap * (cols - 1)) / cols, chh = 38;
        for (int i = 0; i < nprof; i++) {
            DailyProg pd;
            if (i == prof_cur) pd = *d;
            else daily_prog_read(i, &pd);
            int cx = 20 + (i % 4) * (cw + gap), cy = ry + (i / 4) * (chh + 6);
            int dn = daily_done_today(&pd, today);
            fill_round(cx, cy, cw, chh, 12, dn ? C_ACCENT_DIM : C_PANEL);
            prof_avatar(i, cx + 20, cy + chh / 2, 13, G.f_small);
            char num[16];
            snprintf(num, sizeof num, "%d", daily_streak_now(&pd, today));
            int nw = 0;
            text_size(G.f_med, num, &nw);
            draw_text(G.f_med, num, cx + cw - 12, cy + 4, dn ? C_TEXT : C_ACCENT, 2, 0);
            draw_text(G.f_small, profs[i].name, cx + 40, cy + 9, i == prof_cur || dn ? C_TEXT : C_DIM, 0, cw - 60 - nw);
        }
    }
    draw_footer("A  play     X  game options     B  back");
}
