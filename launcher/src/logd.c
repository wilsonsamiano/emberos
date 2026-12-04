/*
 * ember-logd - diagnostic log that survives a freeze or a reset.
 *
 * Everything in /tmp is lost when the device is reset, so this keeps a log on
 * the card, DIR/current.log (older starts: boot-1.log = the one before, ...):
 *  - kernel messages as they happen; warnings and worse are written to the
 *    card at once, the rest within FLUSH_S seconds
 *  - new lines of the launcher's, hwd's and the ports' logs
 *  - a heartbeat line every minute (so a freeze is known to the minute), a
 *    fuller snapshot every 5 minutes
 *  - crash records the kernel left in memory (pstore), copied to DIR/crash-*
 * It also says how the session before ended: DIR/running is there while the
 * device runs and is removed by a proper shutdown.
 *
 * Nothing is ever sent anywhere; see "ember-diag report" for sharing.
 *
 * Usage: ember-logd DIR
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define KEEP_BOOTS 8
#define KEEP_CRASH 12
#define MAX_LOG (768 * 1024)            /* one file; then it becomes current.old */
#define HEARTBEAT_S 60
#define SNAPSHOT_S 300
#define FLUSH_S 10
#define KMSG_PER_MIN 600                /* a driver gone mad must not wear out the card */

static const char *DIR_ = "/roms/.ember/logs/diag";
static int out = -1, dirty;
static volatile sig_atomic_t stop_sig;
static long long out_size;
static double dirty_since;

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static double boottime(void) {           /* counts time asleep too */
    struct timespec t;
    clock_gettime(CLOCK_BOOTTIME, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}

static void path_of(char *p, size_t n, const char *name) { snprintf(p, n, "%s/%s", DIR_, name); }

static void flush_out(void) {
    if (out >= 0 && dirty) fdatasync(out);
    dirty = 0;
}

static void open_out(void) {
    char p[512];
    path_of(p, sizeof p, "current.log");
    out = open(p, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
    struct stat st;
    out_size = out >= 0 && fstat(out, &st) == 0 ? st.st_size : 0;
}

static void put(const char *s, size_t n) {
    if (out < 0) open_out();
    if (out < 0) return;
    if (out_size > MAX_LOG) {
        char a[512], b[512];
        flush_out();
        close(out);
        path_of(a, sizeof a, "current.log");
        path_of(b, sizeof b, "current.old");
        rename(a, b);
        open_out();
        if (out < 0) return;
    }
    ssize_t w = write(out, s, n);
    if (w < 0) {                         /* card gone or full: try again later */
        close(out);
        out = -1;
        return;
    }
    out_size += w;
    if (!dirty) { dirty = 1; dirty_since = now(); }
}

static void line(const char *tag, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void line(const char *tag, const char *fmt, ...) {
    char b[2048], ts[32];
    time_t t = time(NULL);
    struct tm tm;
    gmtime_r(&t, &tm);
    strftime(ts, sizeof ts, "%Y-%m-%dT%H:%M:%SZ", &tm);
    int n = snprintf(b, sizeof b, "%s %9.1f %s: ", ts, boottime(), tag);
    va_list ap;
    va_start(ap, fmt);
    int m = vsnprintf(b + n, sizeof b - (size_t)n - 1, fmt, ap);
    va_end(ap);
    if (m < 0) return;
    n += m;
    if (n > (int)sizeof b - 2) n = (int)sizeof b - 2;
    b[n++] = '\n';
    put(b, (size_t)n);
}

/* first line of a file, without its newline; "" when it can't be read */
static const char *rd(const char *path, char *b, size_t n) {
    b[0] = 0;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return b;
    ssize_t r = read(fd, b, n - 1);
    close(fd);
    b[r > 0 ? r : 0] = 0;
    b[strcspn(b, "\r\n")] = 0;
    return b;
}

static long field(const char *path, const char *key) {
    FILE *f = fopen(path, "re");
    if (!f) return -1;
    char l[256];
    long v = -1;
    size_t k = strlen(key);
    while (fgets(l, sizeof l, f))
        if (!strncmp(l, key, k) && l[k] == ':') { v = atol(l + k + 1); break; }
    fclose(f);
    return v;
}

/* ---- starting: older logs move up one, crash records are collected ---- */
static int newest_first(const void *a, const void *b) { return -strcmp(*(char *const *)a, *(char *const *)b); }

static void rotate(void) {
    char a[512], b[512], n[32];
    snprintf(n, sizeof n, "boot-%d.log", KEEP_BOOTS);
    path_of(a, sizeof a, n);
    unlink(a);
    for (int i = KEEP_BOOTS - 1; i >= 1; i--) {
        snprintf(n, sizeof n, "boot-%d.log", i);
        path_of(a, sizeof a, n);
        snprintf(n, sizeof n, "boot-%d.log", i + 1);
        path_of(b, sizeof b, n);
        rename(a, b);
    }
    path_of(a, sizeof a, "current.log");
    path_of(b, sizeof b, "boot-1.log");
    rename(a, b);
    path_of(a, sizeof a, "current.old");
    path_of(b, sizeof b, "boot-1.old");      /* only the last start's older half is kept */
    unlink(b);
    rename(a, b);
}

static int copy_file(const char *from, const char *to) {
    int in = open(from, O_RDONLY | O_CLOEXEC);
    if (in < 0) return -1;
    int o = open(to, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (o < 0) { close(in); return -1; }
    char b[8192];
    ssize_t r;
    int bad = 0;
    while ((r = read(in, b, sizeof b)) > 0) if (write(o, b, (size_t)r) != r) bad = 1;
    if (r < 0 || fsync(o) != 0) bad = 1;
    close(in);
    if (close(o) != 0) bad = 1;
    return bad ? -1 : 0;
}

static void collect_crashes(void) {
    const char *ps = "/sys/fs/pstore";
    DIR *d = opendir(ps);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d))) {
            if (e->d_name[0] == '.') continue;
            char from[512], to[700];
            snprintf(from, sizeof from, "%s/%s", ps, e->d_name);
            snprintf(to, sizeof to, "%s/crash-%010ld-%s.txt", DIR_, (long)time(NULL), e->d_name);
            if (copy_file(from, to) == 0) { line("logd", "kernel left a crash record: %s", e->d_name); unlink(from); }
        }
        closedir(d);
    }
    glob_t g;
    char pat[512];
    path_of(pat, sizeof pat, "crash-*");
    if (glob(pat, 0, NULL, &g) == 0) {
        qsort(g.gl_pathv, g.gl_pathc, sizeof *g.gl_pathv, newest_first);
        for (size_t i = KEEP_CRASH; i < g.gl_pathc; i++) unlink(g.gl_pathv[i]);
        globfree(&g);
    }
}

static void session_start(void) {
    char p[512], was[32], v[128], dev[64];
    path_of(p, sizeof p, "running");
    int there = access(p, F_OK) == 0;
    rd(p, was, sizeof was);
    rotate();
    open_out();
    line("logd", "===== started, Ember OS %s =====", rd("/etc/emberos-version", v, sizeof v));
    line("logd", "device %s, kernel %s", rd("/proc/device-tree/rocknix-dt-id", dev, sizeof dev), rd("/proc/sys/kernel/osrelease", v, sizeof v));
    if (!there) line("logd", "the session before was shut down properly (or this is the first)");
    else if (!strncmp(was, "update", 6)) line("logd", "the session before ended by installing an update");
    else line("logd", "THE SESSION BEFORE ENDED UNEXPECTEDLY (freeze, reset or empty battery): see boot-1.log");
    collect_crashes();
    int fd = open(p, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd >= 0) { if (write(fd, "running\n", 8) < 0) {} fsync(fd); close(fd); }
    flush_out();
    sync();                                  /* the renames too */
}

/* ---- kernel messages ---- */
static int kmsg = -1;
static void kmsg_read(void) {
    static double minute;
    static int count, dropped;
    char b[8192];
    for (int i = 0; i < 400; i++) {
        ssize_t r = read(kmsg, b, sizeof b - 1);
        if (r < 0) { if (errno == EPIPE) { line("logd", "some kernel messages were lost"); continue; } return; }
        if (r == 0) return;
        b[r] = 0;
        if (now() - minute > 60) {
            if (dropped) line("logd", "%d kernel messages left out (too many)", dropped);
            minute = now(); count = dropped = 0;
        }
        if (++count > KMSG_PER_MIN) { dropped++; continue; }
        unsigned pri;
        unsigned long long seq, us;
        char *msg = strchr(b, ';');
        if (!msg || sscanf(b, "%u,%llu,%llu", &pri, &seq, &us) != 3) continue;
        *msg++ = 0;
        msg[strcspn(msg, "\n")] = 0;
        line((pri & 7) <= 3 ? "KERNEL-ERR" : (pri & 7) == 4 ? "kernel-warn" : "kernel", "[%.6f] %s", (double)us / 1e6, msg);
        if ((pri & 7) <= 4) dirty_since = 0;  /* on the card at the end of this round */
    }
}

/* ---- other programs' logs: what is new since last time ---- */
static struct { const char *path, *tag; long long at; } TAILS[] = {
    {"/tmp/ember.log", "launcher", 0},
    {"/tmp/ember-hwd.log", "hwd", 0},
    {"/tmp/ember-padd.log", "padd", 0},
    {"/tmp/ember-cec.log", "cec", 0},
    {"/tmp/ember-port.log", "port", 0},
};
static void tails(void) {
    for (size_t i = 0; i < sizeof TAILS / sizeof *TAILS; i++) {
        struct stat st;
        if (stat(TAILS[i].path, &st) != 0) continue;
        if (st.st_size < TAILS[i].at) TAILS[i].at = 0;             /* started over */
        if (st.st_size == TAILS[i].at) continue;
        if (st.st_size - TAILS[i].at > 16384) TAILS[i].at = st.st_size - 16384;
        int fd = open(TAILS[i].path, O_RDONLY | O_CLOEXEC);
        if (fd < 0) continue;
        char b[16385];
        ssize_t r = pread(fd, b, sizeof b - 1, TAILS[i].at);
        close(fd);
        if (r <= 0) continue;
        b[r] = 0;
        TAILS[i].at += r;
        char *save = NULL;
        for (char *l = strtok_r(b, "\r\n", &save); l; l = strtok_r(NULL, "\r\n", &save)) line(TAILS[i].tag, "%s", l);
    }
}

/* ---- heartbeat and snapshot ---- */
static int pid_of(const char *name) {
    DIR *d = opendir("/proc");
    if (!d) return 0;
    struct dirent *e;
    int pid = 0;
    while (!pid && (e = readdir(d))) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        char p[300], c[64];
        snprintf(p, sizeof p, "/proc/%s/comm", e->d_name);
        if (!strcmp(rd(p, c, sizeof c), name)) pid = atoi(e->d_name);
    }
    closedir(d);
    return pid;
}

static void heartbeat(void) {
    char a[64], b[64], c[64], f[64], g[64], s[32], load[64], u[64], bs[32];
    glob_t gl;
    f[0] = 0;
    if (glob("/sys/class/devfreq/*.gpu/cur_freq", 0, NULL, &gl) == 0 && gl.gl_pathc) rd(gl.gl_pathv[0], f, sizeof f);
    globfree(&gl);
    rd("/proc/loadavg", load, sizeof load);
    for (int i = 0, sp = 0; load[i]; i++) if (load[i] == ' ' && ++sp == 3) { load[i] = 0; break; }
    /* is the launcher getting anywhere? its context switches since last time */
    static long last_sw;
    static int last_pid;
    char p[64], st[64] = "-";
    int pid = pid_of("ember");
    long sw = 0;
    if (pid) {
        snprintf(p, sizeof p, "/proc/%d/status", pid);
        sw = field(p, "voluntary_ctxt_switches");
        snprintf(p, sizeof p, "/proc/%d/wchan", pid);
        rd(p, st, sizeof st);
    }
    line("beat", "load %s  free %ld MB  cpu %s C %s kHz %s  gpu %s  battery %s%% %s uV %s  usb %s  launcher %s%ld (%s)",
         load, field("/proc/meminfo", "MemAvailable") / 1024,
         rd("/sys/class/thermal/thermal_zone0/temp", a, sizeof a),
         rd("/sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq", b, sizeof b),
         rd("/sys/devices/system/cpu/cpufreq/policy0/scaling_governor", c, sizeof c), f,
         rd("/sys/class/power_supply/battery/capacity", g, sizeof g),
         rd("/sys/class/power_supply/battery/voltage_now", s, sizeof s),
         rd("/sys/class/power_supply/battery/status", bs, sizeof bs),
         rd("/sys/class/power_supply/axp20x-usb/online", u, sizeof u),
         pid ? "+" : "not running ", pid && pid == last_pid ? sw - last_sw : 0, st);
    last_sw = sw;
    last_pid = pid;
}

static void snapshot(void) {
    line("snap", "mem free %ld available %ld slab-unreclaimable %ld shmem %ld kB", field("/proc/meminfo", "MemFree"),
         field("/proc/meminfo", "MemAvailable"), field("/proc/meminfo", "SUnreclaim"), field("/proc/meminfo", "Shmem"));
    glob_t g;
    if (glob("/sys/class/regulator/*/name", 0, NULL, &g) == 0) {
        char all[512] = "";
        for (size_t i = 0; i < g.gl_pathc; i++) {
            char n[64], v[64], p[512];
            rd(g.gl_pathv[i], n, sizeof n);
            if (strncmp(n, "vdd-", 4)) continue;
            snprintf(p, sizeof p, "%.*s/microvolts", (int)(strrchr(g.gl_pathv[i], '/') - g.gl_pathv[i]), g.gl_pathv[i]);
            size_t k = strlen(all);
            snprintf(all + k, sizeof all - k, "%s %s  ", n, rd(p, v, sizeof v));
        }
        line("snap", "rails %s", all);
    }
    globfree(&g);
    DIR *d = opendir("/proc");
    if (!d) return;
    struct dirent *e;
    int shown = 0;
    while ((e = readdir(d)) && shown < 40) {
        if (!isdigit((unsigned char)e->d_name[0])) continue;
        char p[300], c[64], stt[512];
        snprintf(p, sizeof p, "/proc/%s/comm", e->d_name);
        rd(p, c, sizeof c);
        snprintf(p, sizeof p, "/proc/%s/stat", e->d_name);
        rd(p, stt, sizeof stt);
        char *rp = strrchr(stt, ')');
        char state = rp && rp[1] ? rp[2] : '?';
        int ours = !strncmp(c, "ember", 5) || !strcmp(c, "retroarch") || !strcmp(c, "ffmpeg") || !strcmp(c, "syncthing");
        if (!ours && state != 'D') continue;
        snprintf(p, sizeof p, "/proc/%s/status", e->d_name);
        long rss = field(p, "VmRSS");
        int fds = 0;
        snprintf(p, sizeof p, "/proc/%s/fd", e->d_name);
        DIR *fd = opendir(p);
        if (fd) { while (readdir(fd)) fds++; closedir(fd); fds -= 2; }
        line("snap", "%s %s state %c rss %ld kB fds %d", e->d_name, c, state, rss, fds);
        shown++;
        if (state == 'D') {
            snprintf(p, sizeof p, "/proc/%s/stack", e->d_name);
            FILE *f = fopen(p, "re");
            char l[256];
            for (int k = 0; f && k < 6 && fgets(l, sizeof l, f); k++) { l[strcspn(l, "\n")] = 0; line("snap", "    %s", l); }
            if (f) fclose(f);
        }
    }
    closedir(d);
}

static void on_term(int s) { stop_sig = s; }

int main(int argc, char **argv) {
    if (argc > 1) DIR_ = argv[1];
    struct sigaction sa = {.sa_handler = on_term};
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    char p[512];
    snprintf(p, sizeof p, "%s", DIR_);
    for (char *q = p + 1; *q; q++) if (*q == '/') { *q = 0; mkdir(p, 0755); *q = '/'; }
    mkdir(p, 0755);
    session_start();
    kmsg = open("/dev/kmsg", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    double beat = now() + 5, snap = now() + 30;
    while (!stop_sig) {
        struct pollfd pf = {kmsg, POLLIN, 0};
        if (kmsg >= 0) {
            if (poll(&pf, 1, 2000) > 0) { kmsg_read(); usleep(50 * 1000); }
        } else usleep(2000 * 1000);
        if (stop_sig) break;
        tails();
        if (now() >= beat) { heartbeat(); beat = now() + HEARTBEAT_S; dirty_since = 0; }
        if (now() >= snap) { snapshot(); snap = now() + SNAPSHOT_S; dirty_since = 0; }
        if (dirty && now() - dirty_since >= FLUSH_S) flush_out();
    }
    tails();
    line("logd", "shut down properly");
    flush_out();
    path_of(p, sizeof p, "running");
    unlink(p);
    sync();
    return 0;
}
