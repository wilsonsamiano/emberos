/*
 * The Ports library: PC ports of console games rebuilt from
 * their code (Ship of Harkinian, Super Mario 64 ports, Perfect Dark, ...).
 * ports.cfg lists them; the ones not installed yet show under Ports as .eport
 * files (share/ember/ports-get). Starting one gets it through PortMaster in
 * the background (ember-ports install); starting an installed one first
 * copies the player's own ROM to where the port wants it (ember-ports
 * prelaunch). Ember never downloads a game's files: they come from the
 * player's own ROM. On a computer the same, under PC Ports (pcports, played
 * by app:ports = "ember-ports run"), from each project's GitHub releases
 * (share/ember/ports-get-pc). Included by main.c.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_PORTS_H
#define EMBER_PORTS_H

static pf_pid ep_pid;                    /* ember-ports install */
static char ep_title[96];
static Uint32 ep_next;

static const char *ep_status_file(void) { return env_or("EMBER_PORTS_STATUS", RP("/tmp/ember-ports.status")); }

static void ep_status(char *word, size_t wn, char *text, size_t tn) {
    char line[256] = "";
    FILE *f = fopen(ep_status_file(), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\r\n")] = 0;
    char *sp = strchr(line, ' ');
    if (sp) *sp++ = 0;
    snprintf(word, wn, "%s", line);
    snprintf(text, tn, "%s", sp ? sp : "");
}

/* the games folders, for finding the player's ROM */
static void ep_env(void) {
    char r[PATH_LEN * 3];
    int n = snprintf(r, sizeof r, "%s", G.roms_dir);
    for (int i = 0; i < G.nroots && n > 0 && (size_t)n < sizeof r; i++)
        if (root_mounted(G.roots[i])) n += snprintf(r + n, sizeof r - (size_t)n, ":%s", G.roots[i]);
    setenv("EMBER_ROOTS", r, 1);
    setenv("EMBER_PORTS_STATUS", ep_status_file(), 1);
}

/* before a game in Ports starts: 1 = don't start it (a message is up) */
static int eport_check(int sys, const char *rom) {
    if (strcmp(G.systems[sys].core, DESKTOP ? "app:ports" : "port")) return 0;
    if (ep_pid > 0) {
        char w[16], t[200];
        ep_status(w, sizeof w, t, sizeof t);
        toast(t[0] ? t : "A port is being installed");
        return 1;
    }
    ep_env();
    char out[256], *argv[] = {"ember-ports", "prelaunch", (char *)rom, NULL};
    int rc = cmd_capture(argv, out, sizeof out);
    out[strcspn(out, "\r\n")] = 0;
    if (rc == 0 || rc == 127 || rc < 0) return 0;        /* ready, or not one of ours */
    if (rc != 10) { toast(out[0] ? out : "This port can't start"); G.toast_until = SDL_GetTicks() + 6000; return 1; }
    /* not installed yet: get it */
    if (!wifi_online_now()) { toast("Connect to Wi-Fi to get this game"); return 1; }
    snprintf(ep_title, sizeof ep_title, "%s", out[0] ? out : "the port");
    char id[64] = "";
    FILE *f = fopen(rom, "r");
    if (f) { if (!fgets(id, sizeof id, f)) id[0] = 0; fclose(f); }
    id[strcspn(id, "\r\n")] = 0;
    unlink(ep_status_file());
    char *inst[] = {"ember-ports", "install", id, NULL};
    pf_pid pid = pf_spawn(inst, PF_QUIET);
    if (pid > 0) {
        ep_pid = pid;
        char m[160];
        snprintf(m, sizeof m, "Getting %s. It can take a few minutes", ep_title);
        toast(m);
        ep_next = SDL_GetTicks() + 3000;
    } else toast("Could not start the download");
    return 1;
}

/* called often from the main loop: progress, and the end of an install */
static void refresh_systems(void);
static void players_refresh(int online);
static void eport_reap(void) {
    if (ep_pid <= 0) return;
    char w[16], t[200];
    if (pf_done(ep_pid, NULL)) {
        ep_pid = 0;
        ep_status(w, sizeof w, t, sizeof t);
        if (!strcmp(w, "done")) { refresh_systems(); players_refresh(0); }   /* its own cover, text (ember-media) */
        else if (!t[0]) snprintf(t, sizeof t, "Could not get %s", ep_title);
        toast(t);
        G.toast_until = SDL_GetTicks() + 6000;
        return;
    }
    if (!SDL_TICKS_PASSED(SDL_GetTicks(), ep_next)) return;
    ep_next = SDL_GetTicks() + 3000;
    ep_status(w, sizeof w, t, sizeof t);
    if (!strcmp(w, "running") && t[0]) toast(t);
}

/* ---------- ports from a zip: ports/autoinstall on either card ----------
   A PortMaster-style zip put there (by hand, or over USB) is installed by
   ember-ports autoinstall in the background: the messages say how it goes,
   and Ports shows it after. A zip that can't be installed stays there with
   the reason in the message; it is tried again only when that folder
   changes, not over and over. */
static Uint32 eauto_next = 8000;
static long eauto_sig;                   /* the folders as last tried (0: nothing there) */

static long eauto_scan(void) {
    long sig = 0;
    int nz = 0;
    for (int r = -1; r < G.nroots; r++) {
        if (r >= 0 && !root_mounted(G.roots[r])) continue;
        char d[PATH_LEN + 32];
        snprintf(d, sizeof d, "%s/ports/autoinstall", r < 0 ? G.roms_dir : G.roots[r]);
        DIR *dh = opendir(d);
        if (!dh) continue;
        struct dirent *e;
        while ((e = readdir(dh))) {
            const char *dot = strrchr(e->d_name, '.');
            if (e->d_name[0] == '.' || !dot || strcasecmp(dot, ".zip")) continue;
            nz++;
            for (const char *c = e->d_name; *c; c++) sig = sig * 31 + (unsigned char)*c;
        }
        closedir(dh);
        struct stat st;
        if (stat(d, &st) == 0) sig = sig * 31 + (long)st.st_mtime;
    }
    return nz ? (sig ? sig : 1) : 0;
}

static void eauto_tick(void) {
    if (DESKTOP || ep_pid > 0 || !SDL_TICKS_PASSED(SDL_GetTicks(), eauto_next)) return;
    eauto_next = SDL_GetTicks() + 5000;
    long sig = eauto_scan();
    if (!sig || sig == eauto_sig) { if (!sig) eauto_sig = 0; return; }
    eauto_sig = sig;
    ep_env();
    unlink(ep_status_file());
    char *argv[] = {"ember-ports", "autoinstall", NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid <= 0) return;
    ep_pid = pid;
    snprintf(ep_title, sizeof ep_title, "%s", tr("the ports in ports/autoinstall"));
    toast("Installing the ports in ports/autoinstall");
    ep_next = SDL_GetTicks() + 3000;
}

/* ---------- port updates (Settings > Library > Port updates) ----------
   ember-ports check looks for newer builds of the installed ports (PortMaster's
   lists on a handheld, each project's GitHub releases on a computer) and writes
   them to ports-updates.txt in the data folder: "checked TIME COUNT", then one
   line per port. Once a day, with a connection, the launcher checks quietly
   by itself and says so when there is something new. */
static pf_pid eu_pid;                    /* the quiet daily check */
static Uint32 eu_next = 30000;           /* not in the first half minute after start */
static int eu_known = -1;                /* updates already told about */

static void eupd_path(char *b, size_t n) { snprintf(b, n, "%s/ports-updates.txt", G.data_dir); }

/* how many updates, and when last checked (0: never); first: the first title */
static int eupd_read(long *checked, char *first, size_t fn) {
    char p[PATH_LEN + 32], line[400];
    eupd_path(p, sizeof p);
    if (checked) *checked = 0;
    if (first && fn) first[0] = 0;
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    long t = 0;
    int n = 0;
    if (fgets(line, sizeof line, f)) sscanf(line, "checked %ld %d", &t, &n);
    if (first && fn && fgets(line, sizeof line, f)) {
        char *a = strchr(line, '\t');
        char *b = a ? strchr(a + 1, '\t') : NULL;
        if (a && b) { *b = 0; snprintf(first, fn, "%s", a + 1); }
    }
    fclose(f);
    if (checked) *checked = t;
    return n < 0 ? 0 : n;
}

static int ep_online(void) { return DESKTOP || !strcmp(G.wstate, "COMPLETED"); }   /* wifi_poll keeps it current */

static void eupd_value(char *out, size_t n) {
    long t;
    char first[96];
    int k = eupd_read(&t, first, sizeof first);
    if (ep_pid > 0) {
        char w[16], tx[200];
        ep_status(w, sizeof w, tx, sizeof tx);
        snprintf(out, n, "%s", !strcmp(w, "running") && tx[0] ? tx : "Working...");
    } else if (eu_pid > 0) snprintf(out, n, "%s", tr("Checking..."));
    else if (k == 1 && first[0]) snprintf(out, n, "%s  (A: %s)", first, tr("update"));
    else if (k > 1) snprintf(out, n, "%d %s  (A: %s)", k, tr("to update"), tr("update all"));
    else if (t) snprintf(out, n, "%s", tr("Up to date  (A: check again)"));
    else snprintf(out, n, "%s", tr("Check now"));
}

static void eupd_select(void) {
    if (ep_pid > 0) { toast("A port is being installed"); return; }
    if (!wifi_online_now()) { toast("Connect to Wi-Fi first"); return; }
    if (eu_pid > 0) { toast("Checking..."); return; }
    int k = eupd_read(NULL, NULL, 0);
    ep_env();
    setenv("EMBER_DATA", G.data_dir, 1);
    unlink(ep_status_file());
    char *chk[] = {"ember-ports", "check", NULL}, *upd[] = {"ember-ports", "update", "all", NULL};
    pf_pid pid = pf_spawn(k > 0 ? upd : chk, PF_QUIET);
    if (pid <= 0) { toast("Could not start ember-ports"); return; }
    ep_pid = pid;
    snprintf(ep_title, sizeof ep_title, "%s", k > 0 ? "the updates" : "the update check");
    toast(k > 0 ? "Updating ports. Saves and settings stay" : "Checking ports for updates...");
    ep_next = SDL_GetTicks() + 3000;
    eu_known = -1;
}

/* the quiet check: once a day, when online, and nothing else is going on */
static void eupd_tick(void) {
#ifdef __ANDROID__
    return;                              /* no ports on Android yet */
#endif
    if (eu_pid > 0) {
        if (!pf_done(eu_pid, NULL)) return;
        eu_pid = 0;
        char first[96], m[200];
        int k = eupd_read(NULL, first, sizeof first);
        if (k > 0 && k != eu_known && G.screen != SCR_SETTINGS) {
            if (k == 1 && first[0]) snprintf(m, sizeof m, "%s %s: %s", tr("An update for"), first, tr("Settings > Library > Port updates"));
            else snprintf(m, sizeof m, "%s %d %s: %s", tr("Updates for"), k, tr("ports"), tr("Settings > Library > Port updates"));
            toast(m);
            G.toast_until = SDL_GetTicks() + 6000;
        }
        eu_known = k;
        return;
    }
    if (!SDL_TICKS_PASSED(SDL_GetTicks(), eu_next)) return;
    eu_next = SDL_GetTicks() + 10 * 60 * 1000;          /* look again in 10 minutes */
    if (ep_pid > 0 || !ep_online() || !pref_int("ember/port_check", 1)) return;
    long t;
    int k = eupd_read(&t, NULL, 0);
    if (eu_known < 0) eu_known = k;                     /* told before this start: not again */
    if (t && time(NULL) - t < 24 * 3600) return;
    ep_env();
    setenv("EMBER_DATA", G.data_dir, 1);
    char main_st[PATH_LEN + 32], st[PATH_LEN + 40];
    snprintf(main_st, sizeof main_st, "%s", ep_status_file());
    snprintf(st, sizeof st, "%s.check", main_st);
    setenv("EMBER_PORTS_STATUS", st, 1);                /* not the install's progress file */
    char *argv[] = {"ember-ports", "check", "--quiet", NULL};
    eu_pid = pf_spawn(argv, PF_QUIET);
    setenv("EMBER_PORTS_STATUS", main_st, 1);
    if (eu_pid < 0) eu_pid = 0;
}

/* ---------- box art for the ports ----------
   PortMaster has a picture of every port (its cover, else a screenshot);
   ember-ports art puts them in DATA/boxart/ports/<name>.png, named as the
   .eport, so a port has its box before it is installed and after. When
   online and some .eport has no picture: once after start, then every 6 h
   while one is still missing. */
static void va_forget_none(void);
static pf_pid eart_pid;
static Uint32 eart_next = 20000;         /* not in the first seconds after start */

static int eart_missing(void) {
    const char *sys = DESKTOP ? "pcports" : "ports";
    const char *gdir = env_or("EMBER_PORTS_GET", DESKTOP ? SHARE("ports-get-pc") : SHARE("ports-get"));
    DIR *d = opendir(gdir);
    if (!d) return 0;
    int n = 0;
    struct dirent *e;
    while (!n && (e = readdir(d))) {
        const char *dot = strrchr(e->d_name, '.');
        if (e->d_name[0] == '.' || !dot || strcasecmp(dot, ".eport")) continue;
        char p[PATH_LEN + 600], id[64];
        snprintf(p, sizeof p, "%s/%s", gdir, e->d_name);
        if (read_eport_id(p, id, sizeof id)) {
            snprintf(p, sizeof p, "%s/%s.png", SHARE("boxes"), id);
            if (file_exists(p)) continue;
        }
        snprintf(p, sizeof p, "%s/%s/%.*s.png", G.art_dir, sys, (int)(dot - e->d_name), e->d_name);
        if (file_exists(p)) continue;
        snprintf(p, sizeof p, "%s/%s/%.*s.jpg", G.art_dir, sys, (int)(dot - e->d_name), e->d_name);
        if (file_exists(p)) continue;
        snprintf(p, sizeof p, "%s/%s/.bundled-%.*s", G.art_dir, sys, (int)(dot - e->d_name), e->d_name);
        if (!file_exists(p)) n = 1;
    }
    closedir(d);
    return n;
}

static void eart_tick(void) {
#ifdef __ANDROID__
    return;                              /* no ports on Android yet */
#endif
    if (eart_pid > 0) {
        if (!pf_done(eart_pid, NULL)) return;
        eart_pid = 0;
        art_clear();                     /* the new pictures, without a restart */
        va_forget_none();
        return;
    }
    if (!SDL_TICKS_PASSED(SDL_GetTicks(), eart_next)) return;
    eart_next = SDL_GetTicks() + 60 * 1000;
    if (ep_pid > 0 || !ep_online() || !eart_missing()) return;
    eart_next = SDL_GetTicks() + 6 * 3600 * 1000;
    setenv("EMBER_DATA", G.data_dir, 1);
    char main_st[PATH_LEN + 32], st[PATH_LEN + 40];
    snprintf(main_st, sizeof main_st, "%s", ep_status_file());
    snprintf(st, sizeof st, "%s.art", main_st);
    setenv("EMBER_PORTS_STATUS", st, 1);                /* not the install's progress file */
    char *argv[] = {"ember-ports", "art", "--quiet", NULL};
    eart_pid = pf_spawn(argv, PF_QUIET);
    setenv("EMBER_PORTS_STATUS", main_st, 1);
    if (eart_pid < 0) eart_pid = 0;
}

/* ---------- where a port's own game files go ----------
   PortMaster's port.json (ports/<folder>/port.json, "items" naming the
   script) carries it in attr.inst: "Add your own Data.rsdk file to the
   ports/sonicmania folder." Shown on the port's About this game page. */

/* the JSON string that starts at the quote p points at, into out */
static void pj_string(const char *p, char *out, size_t n) {
    size_t o = 0;
    if (*p != '"') { out[0] = 0; return; }
    for (p++; *p && *p != '"' && o + 4 < n; p++) {
        if (*p != '\\') { out[o++] = *p; continue; }
        p++;
        switch (*p) {
        case 'n': out[o++] = '\n'; break;
        case 't': out[o++] = ' '; break;
        case 'r': break;
        case 'u': {
            unsigned c = 0;
            if (sscanf(p + 1, "%4x", &c) != 1) c = '?';
            p += 4;
            if (c < 0x80) out[o++] = (char)c;
            else if (c < 0x800) { out[o++] = (char)(0xC0 | c >> 6); out[o++] = (char)(0x80 | (c & 63)); }
            else { out[o++] = (char)(0xE0 | c >> 12); out[o++] = (char)(0x80 | (c >> 6 & 63)); out[o++] = (char)(0x80 | (c & 63)); }
            break;
        }
        case 0: p--; break;
        default: out[o++] = *p; break;
        }
    }
    out[o] = 0;
}

/* the note for the port started by script (a .sh in a ports folder), or "" */
static const char *port_inst(const char *script) {
    static char for_path[PATH_LEN], note[1024];
    if (!script || !script[0]) return "";
    if (!strcmp(for_path, script)) return note;
    snprintf(for_path, sizeof for_path, "%s", script);
    note[0] = 0;
    const char *b = strrchr(script, '/');
    if (!b || strcasecmp(b + strlen(b) - 3, ".sh")) return note;
    char dir[PATH_LEN], want[300];
    snprintf(dir, sizeof dir, "%.*s", (int)(b - script), script);
    snprintf(want, sizeof want, "\"%s\"", b + 1);
    DIR *d = opendir(dir);
    if (!d) return note;
    struct dirent *e;
    while ((e = readdir(d)) && !note[0]) {
        if (e->d_name[0] == '.') continue;
        char pj[PATH_LEN];
        snprintf(pj, sizeof pj, "%s/%s/port.json", dir, e->d_name);
        FILE *f = fopen(pj, "r");
        if (!f) continue;
        static char buf[65536];
        size_t n = fread(buf, 1, sizeof buf - 1, f);
        fclose(f);
        buf[n] = 0;
        char *items = strstr(buf, "\"items\"");
        char *end = items ? strchr(items, ']') : NULL;
        char *hit = items ? strstr(items, want) : NULL;
        if (!hit || !end || hit > end) continue;
        char *k = strstr(buf, "\"inst\"");
        if (!k) break;
        k += 6;
        while (*k == ' ' || *k == ':' || *k == '\t' || *k == '\n' || *k == '\r') k++;
        pj_string(k, note, sizeof note);
    }
    closedir(d);
    /* PortMaster's own notes end "...": fine as it is; drop blank ones */
    char *t = note;
    while (*t == ' ' || *t == '\n') t++;
    if (!*t) note[0] = 0;
    return note;
}

#endif
