/*
 * Cloud saves (Settings > Saves): the saves folder backed up to, and kept in
 * step through, a cloud drive with rclone (https://rclone.org). The same code
 * runs on the handheld, the Linux/macOS/Windows app and Android, and they all
 * keep saves the same way (<games folder>/saves/<system>/<game>.srm, .state),
 * so one cloud folder serves them all:
 *
 *   <remote>:Ember/saves                   kept in step with every device
 *                                          (rclone bisync, newest file wins,
 *                                          the older one kept as .conflictN)
 *   <remote>:Ember/backups/<device>/latest a copy of this device's saves
 *   <remote>:Ember/backups/<device>/<date> what each backup replaced or removed
 *
 * The cloud login is an rclone config file. Ember looks for it in
 *   <games folder>/.ember/rclone.conf   (where "Sign in" on the PC app puts it,
 *                                        so a card set up on a PC is ready)
 *   <games folder>/rclone.conf          (dropped there with the companion app
 *                                        or a card reader; moved to .ember/)
 *   Download/rclone.conf                (Android)
 *   rclone's own config                 (PC only: a login you already have)
 *
 * rclone itself: in PATH (the handheld has it, package rclone-bin), the APK's
 * librclone.so on Android, <games folder>/.ember/bin/rclone, or EMBER_RCLONE.
 *
 * Syncing runs in the background: when Ember starts and after each game, while
 * "Cloud saves" is on. Its state is in <games folder>/.ember/cloud/status:
 *   "run|ok|err <unix time> <message>", and rclone's log beside it.
 *
 * Included into main.c (after the pref_* helpers), like desktop.h.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_CLOUD_H
#define EMBER_CLOUD_H

#include <time.h>

/* the clouds "Sign in" can set up on a PC (rclone backend names). Dropbox is
   first: rclone's shared Google sign-in is being shut down during 2026
   (rclone.org/drive, "Making your own client_id"), and a Box login can't be
   copied to a second device (each use replaces it). */
static const char *CLOUD_KINDS[][2] = {
    {"dropbox", "Dropbox"}, {"drive", "Google Drive"}, {"onedrive", "OneDrive"}, {"pcloud", "pCloud"}, {"box", "Box"},
};
#define NCLOUD_KINDS ((int)(sizeof CLOUD_KINDS / sizeof CLOUD_KINDS[0]))

/* what a background job needs, copied (pf_detach_call): no pointers into G */
enum CloudJob { CLOUD_SYNC, CLOUD_BACKUP, CLOUD_RESTORE, CLOUD_LOGIN };
typedef struct {
    int job;
    char rclone[PATH_LEN], conf[PATH_LEN + 32], dir[PATH_LEN + 32], saves[PATH_LEN + 16];
    char remote[64], device[64], arg[64];
} CloudCall;

static struct {
    Uint32 checked;                 /* when remotes were last listed */
    char remotes[8][64];
    int nremotes;
    int kind;                       /* Sign in: which of CLOUD_KINDS */
    Uint32 status_at;
    char status[160];
} cloud;

static void cloud_dir(char *out, size_t n) { snprintf(out, n, "%s/.ember/cloud", G.roms_dir); }

/* the rclone program: EMBER_RCLONE, Android's packaged one, or rclone in PATH */
static int cloud_rclone(char *out, size_t n) {
    const char *e = getenv("EMBER_RCLONE");
    if (e && *e) { snprintf(out, n, "%s", e); return pf_exists(out); }
#ifdef __ANDROID__
    /* in the APK as lib/<abi>/librclone.so: the only place Android lets an app run a program from */
    e = getenv("EMBER_NATIVE_LIB_DIR");
    if (e && *e) { snprintf(out, n, "%s/librclone.so", e); if (pf_exists(out)) return 1; }
#endif
    snprintf(out, n, "rclone");
    if (pf_find_program("rclone")) return 1;
    /* one put on the card by hand (a build without the rclone-bin package) */
    snprintf(out, n, "%s/.ember/bin/rclone", G.roms_dir);
    return pf_exists(out);
}

/* the config file to use: "" for rclone's own (PC); 0 when there is none at all */
static int cloud_conf(char *out, size_t n) {
    char top[PATH_LEN + 32];
    snprintf(out, n, "%s/.ember/rclone.conf", G.roms_dir);
    if (pf_exists(out)) return 1;
    snprintf(top, sizeof top, "%s/rclone.conf", G.roms_dir);
#ifdef __ANDROID__
    /* (a phone's own games folder is hard to reach: Downloads works too) */
    if (!pf_exists(top)) snprintf(top, sizeof top, "/sdcard/Download/rclone.conf");
#endif
    if (pf_exists(top)) {
        char d[PATH_LEN + 16];
        snprintf(d, sizeof d, "%s/.ember", G.roms_dir);
        pf_mkdirs(d);
        if (rename(top, out) == 0) return 1;
        snprintf(out, n, "%s", top);
        return 1;
    }
#ifdef EMBER_DESKTOP
    out[0] = 0;
    return 1;
#else
    return 0;
#endif
}

/* letters, digits, - and _ only: a folder name on any cloud */
static void cloud_clean(char *s) {
    for (; *s; s++)
        if (!isalnum((unsigned char)*s) && *s != '-' && *s != '_') *s = '-';
}

/* this device's name for its backup folder: "Cloud saves name" if set, else
   the kind of device and its host name */
static void cloud_device(char *out, size_t n) {
    char host[64] = "";
    pref_str("ember/cloud_device", out, n);
    if (out[0]) { cloud_clean(out); return; }
#ifdef _WIN32
    snprintf(host, sizeof host, "%s", env_or("COMPUTERNAME", ""));
#else
    if (gethostname(host, sizeof host) != 0) host[0] = 0;
    host[sizeof host - 1] = 0;
#endif
#if defined(__ANDROID__)
    const char *kind = "Android";
#elif defined(_WIN32)
    const char *kind = "Windows";
#elif defined(__APPLE__)
    const char *kind = "Mac";
#elif defined(EMBER_DESKTOP)
    const char *kind = "Linux";
#else
    const char *kind = "Handheld";
#endif
    if (host[0] && strcmp(host, "localhost")) snprintf(out, n, "%s-%s", kind, host);
    else snprintf(out, n, "%s", kind);
    cloud_clean(out);
}

/* the rclone remotes the config has (rclone listremotes), at most every 5 s */
static void cloud_list(int force) {
    char rc[PATH_LEN], conf[PATH_LEN + 32], buf[600];
    if (!force && cloud.checked && !SDL_TICKS_PASSED(SDL_GetTicks(), cloud.checked + 5000)) return;
    cloud.checked = SDL_GetTicks() | 1;
    cloud.nremotes = 0;
    if (!cloud_rclone(rc, sizeof rc) || !cloud_conf(conf, sizeof conf)) return;
    char *argv[] = {rc, "listremotes", conf[0] ? "--config" : NULL, conf, NULL};
    if (cmd_capture(argv, buf, sizeof buf) != 0) return;
    for (char *l = strtok(buf, "\r\n"); l && cloud.nremotes < 8; l = strtok(NULL, "\r\n")) {
        size_t k = strlen(l);
        if (k && l[k - 1] == ':') l[--k] = 0;
        if (k && k < sizeof cloud.remotes[0]) snprintf(cloud.remotes[cloud.nremotes++], sizeof cloud.remotes[0], "%s", l);
    }
}

/* the remote saves go to: the one picked in Settings, else the first */
static int cloud_remote(char *out, size_t n) {
    char want[64];
    cloud_list(0);
    out[0] = 0;
    if (!cloud.nremotes) return 0;
    pref_str("ember/cloud_remote", want, sizeof want);
    for (int i = 0; i < cloud.nremotes; i++)
        if (!strcmp(cloud.remotes[i], want)) { snprintf(out, n, "%s", want); return 1; }
    snprintf(out, n, "%s", cloud.remotes[0]);
    return 1;
}

static void cloud_status_write(const char *dir, const char *state, const char *msg) {
    char p[PATH_LEN + 64];
    snprintf(p, sizeof p, "%s/status", dir);
    FILE *f = fopen(p, "w");
    if (!f) return;
    fprintf(f, "%s %lld %s\n", state, (long long)time(NULL), msg ? msg : "");
    fclose(f);
}

/* the last thing rclone complained about, for the status line */
static void cloud_last_error(const char *dir, char *out, size_t n) {
    char p[PATH_LEN + 64], line[512];
    snprintf(p, sizeof p, "%s/rclone.log", dir);
    snprintf(out, n, "see .ember/cloud/rclone.log");
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        char *e = strstr(line, "ERROR");
        if (!e && !(e = strstr(line, "CRITICAL"))) continue;
        if (strstr(line, "aborted")) continue;             /* ("Bisync aborted": the line before says why) */
        e = strchr(e, ':');
        e = e ? e + 1 : line;
        while (*e == ' ') e++;
        e[strcspn(e, "\r\n")] = 0;
        snprintf(out, n, "%s", e);
    }
    fclose(f);
}

/* runs rclone with the shared options (config, log, timeouts) and argv's rest */
/* whether rclone's log (this job's) has that in it */
static int cloud_log_has(const char *dir, const char *what) {
    char p[PATH_LEN + 64], line[512];
    int found = 0;
    snprintf(p, sizeof p, "%s/rclone.log", dir);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    while (!found && fgets(line, sizeof line, f)) found = strstr(line, what) != NULL;
    fclose(f);
    return found;
}

static int cloud_rclone_run(const CloudCall *c, const char *const *args) {
    char log[PATH_LEN + 64], cache[PATH_LEN + 64];
    snprintf(log, sizeof log, "%s/rclone.log", c->dir);
    snprintf(cache, sizeof cache, "%s/cache", c->dir);
    const char *argv[48];
    int a = 0;
    argv[a++] = c->rclone;
    for (int i = 0; args[i] && a < 30; i++) argv[a++] = args[i];
    if (c->conf[0]) { argv[a++] = "--config"; argv[a++] = c->conf; }
    argv[a++] = "--cache-dir"; argv[a++] = cache;
    argv[a++] = "--log-file"; argv[a++] = log;
    argv[a++] = "--log-level"; argv[a++] = "NOTICE";
    argv[a++] = "--contimeout"; argv[a++] = "15s";
    argv[a++] = "--timeout"; argv[a++] = "60s";
    argv[a++] = "--retries"; argv[a++] = "2";
    /* a FAT card keeps times to 2 seconds: not a change */
    argv[a++] = "--modify-window"; argv[a++] = "2s";
    argv[a++] = "--exclude"; argv[a++] = ".upload-*";            /* companion app uploads in progress */
    argv[a++] = "--exclude"; argv[a++] = ".stfolder/**";         /* Syncthing's own (Save sync) */
    argv[a++] = "--exclude"; argv[a++] = ".stversions/**";
    argv[a] = NULL;
    return pf_run((char *const *)argv, PF_QUIET | PF_NO_INPUT | PF_LOW_PRIORITY);
}

/* the device whose backup a restore uses: want (this device) if it has one,
   else the device whose backup changed last. 0 when there are none. */
static int cloud_newest_backup(const CloudCall *c, char *want, size_t n) {
    char root[PATH_LEN], buf[4096], best[64] = "", bestt[32] = "";
    snprintf(root, sizeof root, "%s:Ember/backups", c->remote);
    char *argv[] = {(char *)c->rclone, "lsf", "--dirs-only", "--format", "tp", "--separator", "|", root,
                    c->conf[0] ? "--config" : NULL, (char *)c->conf, NULL};
    int fd;
    size_t len = 0;
    long r;
    pf_pid pid = pf_spawn_reader(argv, PF_QUIET, &fd, 0, 0);
    if (pid < 0) return 0;
    while ((r = pf_read(fd, buf + len, sizeof buf - 1 - len)) > 0 && len + 1 < sizeof buf) len += (size_t)r;
    buf[len] = 0;
    pf_close(fd);
    if (pf_wait(pid) != 0) return 0;
    /* lines: "2026-12-14 06:53:20|Handheld-x/" (time first, so they compare as text) */
    for (char *l = strtok(buf, "\r\n"); l; l = strtok(NULL, "\r\n")) {
        char *bar = strchr(l, '|');
        if (!bar) continue;
        *bar++ = 0;
        bar[strcspn(bar, "/")] = 0;
        if (!strcmp(bar, want)) return 1;
        if (strcmp(l, bestt) > 0) { snprintf(bestt, sizeof bestt, "%s", l); snprintf(best, sizeof best, "%s", bar); }
    }
    if (!best[0]) return 0;
    snprintf(want, n, "%s", best);
    return 1;
}

/* the background job (a process of its own on Linux, a thread on Windows) */
static void cloud_job(void *arg) {
    const CloudCall *c = arg;
    char dst[PATH_LEN + 128], old[PATH_LEN + 128], stamp[32], msg[200], done_msg[96] = "";
    time_t now = time(NULL);
    strftime(stamp, sizeof stamp, "%Y-%m-%d_%H%M%S", localtime(&now));
    int r = -1;
    pf_mkdirs(c->saves);
    snprintf(msg, sizeof msg, "%s/rclone.log", c->dir);
    FILE *lf = fopen(msg, "w");                 /* this job's log only */
    if (lf) fclose(lf);
    switch (c->job) {
    case CLOUD_SYNC: {
        char work[PATH_LEN + 64], pairf[PATH_LEN + 96], pair[PATH_LEN + 160], had[PATH_LEN + 160];
        snprintf(work, sizeof work, "%s/bisync", c->dir);
        snprintf(dst, sizeof dst, "%s:Ember/saves", c->remote);
        /* bisync needs a first --resync for each pair of folders: this file
           lists the pairs that had it (a PC sees the card at another path) */
        snprintf(pairf, sizeof pairf, "%s/pairs", c->dir);
        snprintf(pair, sizeof pair, "%s|%s", c->saves, dst);
        int first = 1;
        FILE *pf = fopen(pairf, "r");
        if (pf) {
            while (first && fgets(had, sizeof had, pf)) { had[strcspn(had, "\r\n")] = 0; first = strcmp(had, pair) != 0; }
            fclose(pf);
        }
        const char *base[] = {"bisync", c->saves, dst, "--workdir", work, "--resilient", "--recover",
                              "--max-lock", "5m", "--conflict-resolve", "newer", "--conflict-loser", "num",
                              "--compare", "size,modtime", "--create-empty-src-dirs", NULL};
        if (!first) r = cloud_rclone_run(c, base);
        /* first time, or the listings are gone: --resync merges both sides,
           the newer file wins and nothing is deleted */
        if (first || (r != 0 && cloud_log_has(c->dir, "--resync"))) {
            const char *mk[] = {"mkdir", dst, NULL};      /* (bisync wants both folders there) */
            cloud_rclone_run(c, mk);
            const char *resync[] = {"bisync", c->saves, dst, "--workdir", work, "--resilient", "--recover",
                                    "--max-lock", "5m", "--resync", "--resync-mode", "newer",
                                    "--compare", "size,modtime", "--create-empty-src-dirs", NULL};
            r = cloud_rclone_run(c, resync);
            FILE *f;
            if (r == 0 && first && (f = fopen(pairf, "a"))) { fprintf(f, "%s\n", pair); fclose(f); }
        }
        break;
    }
    case CLOUD_BACKUP: {
        /* "latest" is a copy; what it replaces goes to a dated folder, so no
           backup is ever lost to a later one */
        snprintf(dst, sizeof dst, "%s:Ember/backups/%s/latest", c->remote, c->device);
        snprintf(old, sizeof old, "%s:Ember/backups/%s/%s", c->remote, c->device, stamp);
        const char *args[] = {"sync", c->saves, dst, "--backup-dir", old, NULL};
        r = cloud_rclone_run(c, args);
        break;
    }
    case CLOUD_RESTORE: {
        /* this device's backup; on a new device (none of its own yet), the
           one another device made most lately */
        char from[64];
        snprintf(from, sizeof from, "%s", c->arg);
        if (!cloud_newest_backup(c, from, sizeof from)) { cloud_status_write(c->dir, "err", "No backups in the cloud yet"); return; }
        snprintf(done_msg, sizeof done_msg, "Restored from %s", from);
        /* the saves here that a restore replaces go to .ember/cloud/undo/<date> */
        snprintf(dst, sizeof dst, "%s:Ember/backups/%s/latest", c->remote, from);
        snprintf(old, sizeof old, "%s/undo/%s", c->dir, stamp);
        const char *args[] = {"copy", dst, c->saves, "--backup-dir", old, NULL};
        r = cloud_rclone_run(c, args);
        break;
    }
    case CLOUD_LOGIN: {
        /* opens the browser to sign in; rclone writes the token to conf */
        const char *args[] = {"config", "create", "ember", c->arg, NULL};
        r = cloud_rclone_run(c, args);
        break;
    }
    }
    static const char *done[] = {"Saves in sync", "Backed up", "Restored", "Signed in"};
    if (r == 0) cloud_status_write(c->dir, "ok", done_msg[0] ? done_msg : done[c->job]);
    else {
        char why[160];
        cloud_last_error(c->dir, why, sizeof why);
        snprintf(msg, sizeof msg, "%s", r == 127 || r < 0 ? "rclone could not start" : why);
        cloud_status_write(c->dir, "err", msg);
    }
}

/* the status file: state ("run", "ok", "err" or ""), its age in seconds, message */
static void cloud_status(char *state, size_t sn, long long *age, char *msg, size_t mn) {
    char dir[PATH_LEN + 32], p[PATH_LEN + 64], line[256] = "";
    cloud_dir(dir, sizeof dir);
    snprintf(p, sizeof p, "%s/status", dir);
    read_line(p, line, sizeof line);
    state[0] = msg[0] = 0;
    *age = 0;
    long long t = 0;
    int used = 0;
    char st[8] = "";
    if (sscanf(line, "%7s %lld %n", st, &t, &used) >= 2) {
        snprintf(state, sn, "%s", st);
        *age = (long long)time(NULL) - t;
        snprintf(msg, mn, "%s", line + used);
    }
}

static int cloud_busy(void) {
    char st[8], msg[8];
    long long age;
    cloud_status(st, sizeof st, &age, msg, sizeof msg);
    return !strcmp(st, "run") && age < 20 * 60;     /* (a job that died doesn't block forever) */
}

/* starts a job in the background; 0, or why not (for a toast) */
static const char *cloud_start(int job, const char *arg) {
    CloudCall c;
    memset(&c, 0, sizeof c);
    c.job = job;
    if (!cloud_rclone(c.rclone, sizeof c.rclone)) return "Cloud saves need rclone (rclone.org)";
    if (!cloud_conf(c.conf, sizeof c.conf)) return "No cloud login yet: sign in on the PC app, or put rclone.conf on the card";
    cloud_dir(c.dir, sizeof c.dir);
    pf_mkdirs(c.dir);
    if (job == CLOUD_LOGIN) {
        /* signing in writes to the card's file, so the handheld can use it too */
        snprintf(c.conf, sizeof c.conf, "%s/.ember/rclone.conf", G.roms_dir);
        snprintf(c.arg, sizeof c.arg, "%s", arg);
    } else if (!cloud_remote(c.remote, sizeof c.remote)) return "No cloud login yet: sign in on the PC app, or put rclone.conf on the card";
    if (cloud_busy()) return "Cloud saves are busy, try again in a moment";
    snprintf(c.saves, sizeof c.saves, "%s/saves", G.roms_dir);
    cloud_device(c.device, sizeof c.device);
    if (job == CLOUD_RESTORE) snprintf(c.arg, sizeof c.arg, "%s", arg && *arg ? arg : c.device);
    static const char *what[] = {"Syncing saves", "Backing up", "Restoring", "Waiting for sign-in in the browser"};
    cloud_status_write(c.dir, "run", what[job]);
    cloud.status_at = 0;
    if (pf_detach_call(cloud_job, &c, sizeof c) != 0) { cloud_status_write(c.dir, "err", "could not start"); return "Could not start rclone"; }
    return NULL;
}

/* whether there is a network to sync over: the handheld's Wi-Fi is up (at
   start-up it often isn't yet); a PC or phone is taken to be online */
static int cloud_online(void) {
#ifdef EMBER_DESKTOP
    return 1;
#else
    char st[16];
    read_line("/sys/class/net/wlan0/operstate", st, sizeof st);
    return !strcmp(st, "up");
#endif
}

/* automatic sync (when Ember starts, after each game), if it is on: asked
   for here, started by cloud_tick once there is a network */
static int cloud_pending;
static void cloud_auto(void) {
    if (pref_int("ember/cloud_auto", 0)) cloud_pending = 1;
}

/* every second (main loop) */
static void cloud_tick(void) {
    if (!cloud_pending || !cloud_online() || cloud_busy()) return;
    cloud_pending = 0;
    if (pref_int("ember/cloud_auto", 0)) cloud_start(CLOUD_SYNC, NULL);
}

/* "5 min ago" */
static void cloud_ago(long long s, char *out, size_t n) {
    if (s < 60) snprintf(out, n, "just now");
    else if (s < 3600) snprintf(out, n, "%lld min ago", s / 60);
    else if (s < 86400) snprintf(out, n, "%lld h ago", s / 3600);
    else snprintf(out, n, "%lld days ago", s / 86400);
}

/* the value shown on Settings > Saves > Cloud saves */
static void cloud_value(char *out, size_t n) {
    char rc[PATH_LEN], conf[PATH_LEN + 32], remote[64];
    if (!cloud_rclone(rc, sizeof rc)) { snprintf(out, n, "Needs rclone"); return; }
    if (!cloud_conf(conf, sizeof conf) || !cloud_remote(remote, sizeof remote)) {
#if defined(EMBER_DESKTOP) && !defined(__ANDROID__)
        snprintf(out, n, "< Sign in: %s >", CLOUD_KINDS[cloud.kind % NCLOUD_KINDS][1]);
#else
        snprintf(out, n, "Set up on the PC app first");
#endif
        return;
    }
    char st[8], msg[160], ago[32];
    long long age;
    cloud_status(st, sizeof st, &age, msg, sizeof msg);
    const char *on = pref_int("ember/cloud_auto", 0) ? "On" : "Off";
    const char *arrows = cloud.nremotes > 1 ? "< " : "";
    if (!strcmp(st, "run") && age < 20 * 60) snprintf(out, n, "%s%s, %s...%s", arrows, remote, msg, arrows[0] ? " >" : "");
    else if (!strcmp(st, "err")) snprintf(out, n, "%s, %s: %s", on, remote, msg);
    else if (!strcmp(st, "ok")) { cloud_ago(age, ago, sizeof ago); snprintf(out, n, "%s%s, %s, %s %s%s", arrows, on, remote, msg, ago, arrows[0] ? " >" : ""); }
    else snprintf(out, n, "%s%s, %s%s", arrows, on, remote, arrows[0] ? " >" : "");
}

/* Settings: A on "Cloud saves" */
static void cloud_toggle(void) {
    char rc[PATH_LEN], conf[PATH_LEN + 32], remote[64];
    if (!cloud_rclone(rc, sizeof rc)) {
#if defined(EMBER_DESKTOP) && !defined(__ANDROID__) && !defined(_WIN32) && !defined(__APPLE__)
        toast("Install rclone first (e.g. sudo pacman -S rclone, or sudo apt install rclone)");
#else
        toast("Cloud saves need rclone (rclone.org) and it isn't in this build");
#endif
        return;
    }
    cloud_list(1);
    if (!cloud_conf(conf, sizeof conf) || !cloud_remote(remote, sizeof remote)) {
#if defined(EMBER_DESKTOP) && !defined(__ANDROID__)
        const char *why = cloud_start(CLOUD_LOGIN, CLOUD_KINDS[cloud.kind % NCLOUD_KINDS][0]);
        toast(why ? why : "Sign in in your browser. Then cloud saves can be turned on here.");
#else
        toast("Sign in with Ember on a PC with this card in it, or put rclone.conf on the card");
#endif
        return;
    }
    int on = !pref_int("ember/cloud_auto", 0);
    pref_set_int("ember/cloud_auto", on);
    if (on) {
        const char *why = cloud_start(CLOUD_SYNC, NULL);
        toast(why ? why : "Cloud saves on: saves sync now, when Ember starts and after each game");
    } else toast("Cloud saves off");
}

/* Settings: left/right on "Cloud saves": the cloud to sign in to, or which login to use */
static void cloud_change(int d) {
    char conf[PATH_LEN + 32], remote[64];
    cloud_list(1);
    if (!cloud_conf(conf, sizeof conf) || !cloud.nremotes) { cloud.kind = (cloud.kind + NCLOUD_KINDS + d) % NCLOUD_KINDS; return; }
    if (cloud.nremotes < 2 || !cloud_remote(remote, sizeof remote)) return;
    int k = 0;
    for (int i = 0; i < cloud.nremotes; i++) if (!strcmp(cloud.remotes[i], remote)) k = i;
    pref_set_str("ember/cloud_remote", cloud.remotes[(k + cloud.nremotes + d) % cloud.nremotes]);
}

static void cloud_now(int job) {
    const char *why = cloud_start(job, NULL);
    if (why) { toast(why); return; }
    if (job == CLOUD_SYNC) toast("Syncing saves with the cloud");
    else if (job == CLOUD_BACKUP) toast("Backing up saves. Earlier backups are kept by date.");
    else toast("Restoring the last backup. Saves it replaces are kept in .ember/cloud/undo");
}

#endif
