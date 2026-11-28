/*
 * ember-hwd - EmberOS hardware daemon. Runs as root from /etc/init.d/S21hwd.
 *
 *  - volume rocker (gpio-keys KEY_VOLUMEUP/DOWN): 1% per click, the kernel's
 *    autorepeat makes a held key sweep quickly. Works in games too.
 *  - power button short press (axp20x-pek KEY_POWER): sleep / wake.
 *    SIGUSR1 does the same (the launcher's "Sleep" menu entry).
 *  - charge limit: stops charging at DATA/charge_limit percent (60-100) and
 *    resumes 5% below it, by toggling the AXP717 charger via sysfs.
 *  - run from charger (DATA/charge_bypass = 1): while plugged in, charging
 *    stays off and the AXP717 powers the console straight from USB, so the
 *    battery rests where it is. It still charges back to 25% if below 20%.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/input.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAXDEV 8
static const char *DATA = "/roms/.ember";
static int devs[MAXDEV], ndevs;
static volatile sig_atomic_t want_sleep;
static pid_t vol_child;
static int vol_pending = -1;
static double resumed_at;

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static int read_int(const char *p, int def) {
    FILE *f = fopen(p, "r");
    int v = def;
    if (f) { if (fscanf(f, "%d", &v) != 1) v = def; fclose(f); }
    return v;
}

static void write_str(const char *p, const char *s) {
    int fd = open(p, O_WRONLY | O_CLOEXEC);
    if (fd < 0) return;
    if (write(fd, s, strlen(s)) < 0) { /* ignore */ }
    close(fd);
}

#define BITS_LONG (8 * sizeof(unsigned long))
#define HAS(b, k) ((b)[(k) / BITS_LONG] & (1UL << ((k) % BITS_LONG)))

static void open_devices(void) {
    for (int i = 0; i < ndevs; i++) close(devs[i]);
    ndevs = 0;
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc && ndevs < MAXDEV; i++) {
        int fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long keys[KEY_MAX / BITS_LONG + 1] = {0};
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
        /* the built-in rocker and power key only: never a gamepad */
        if ((HAS(keys, KEY_VOLUMEUP) || HAS(keys, KEY_POWER)) && !HAS(keys, BTN_SOUTH) && !HAS(keys, BTN_GAMEPAD))
            devs[ndevs++] = fd;
        else
            close(fd);
    }
    globfree(&g);
}

/* ---- volume: keep one ember-volume running, coalesce clicks ---- */
static void vol_spawn(int v) {
    char arg[16];
    snprintf(arg, sizeof arg, "%d", v);
    pid_t p = fork();
    if (p == 0) {
        execlp("ember-volume", "ember-volume", "set", arg, (char *)NULL);
        _exit(127);
    }
    vol_child = p > 0 ? p : 0;
}

static void volume_step(int d) {
    char p[256];
    snprintf(p, sizeof p, "%s/volume", DATA);
    int v = vol_pending >= 0 ? vol_pending : read_int(p, 60);
    v += d;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    /* write the number now so the launcher's on-screen bar follows at once */
    char tmp[300];
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (f) { fprintf(f, "%d\n", v); fclose(f); rename(tmp, p); }
    if (vol_child > 0) vol_pending = v;
    else { vol_pending = -1; vol_spawn(v); }
}

static void reap(void) {
    int st;
    pid_t p;
    while ((p = waitpid(-1, &st, WNOHANG)) > 0)
        if (p == vol_child) {
            vol_child = 0;
            if (vol_pending >= 0) { int v = vol_pending; vol_pending = -1; vol_spawn(v); }
        }
}

/* ---- sleep ---- */
static void signal_procs(const char *name, int sig) {
    DIR *d = opendir("/proc");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] < '1' || e->d_name[0] > '9') continue;
        char p[300], comm[64] = {0};
        snprintf(p, sizeof p, "/proc/%s/comm", e->d_name);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        if (fgets(comm, sizeof comm, f)) comm[strcspn(comm, "\n")] = 0;
        fclose(f);
        if (!strcmp(comm, name)) kill(atoi(e->d_name), sig);
    }
    closedir(d);
}

static int try_suspend(const char *state) {
    int fd = open("/sys/power/state", O_WRONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    double t0 = now();
    ssize_t r = write(fd, state, strlen(state));
    close(fd);
    if (r < 0) { fprintf(stderr, "hwd: suspend '%s' failed: %s\n", state, strerror(errno)); return -1; }
    fprintf(stderr, "hwd: resumed after %.1fs (%s)\n", now() - t0, state);
    return 0;
}

static void drain_devices(void) {
    struct input_event ev;
    for (int i = 0; i < ndevs; i++)
        while (read(devs[i], &ev, sizeof ev) > 0) {}
}

static void go_to_sleep(void) {
    char blp[256] = "", bp[300];
    glob_t g;
    if (glob("/sys/class/backlight/*", 0, NULL, &g) == 0 && g.gl_pathc) snprintf(blp, sizeof blp, "%s", g.gl_pathv[0]);
    globfree(&g);
    int bright = -1;
    if (blp[0]) {
        snprintf(bp, sizeof bp, "%s/brightness", blp);
        bright = read_int(bp, -1);
        write_str(bp, "0");
        snprintf(bp, sizeof bp, "%s/bl_power", blp);
        write_str(bp, "4");
    }
    signal_procs("retroarch", SIGSTOP);     /* game pauses exactly where it was */
    sync();

    int ok = try_suspend("mem") == 0 || try_suspend("freeze") == 0;
    if (!ok) {
        /* no kernel sleep: screen stays off until the power key is pressed again */
        fprintf(stderr, "hwd: screen-off mode\n");
        signal_procs("ember", SIGSTOP);
        for (;;) {
            fd_set rf;
            FD_ZERO(&rf);
            int mx = -1;
            for (int i = 0; i < ndevs; i++) { FD_SET(devs[i], &rf); if (devs[i] > mx) mx = devs[i]; }
            if (mx < 0 || select(mx + 1, &rf, NULL, NULL, NULL) < 0) { if (errno == EINTR) continue; break; }
            struct input_event ev;
            int wake = 0;
            for (int i = 0; i < ndevs; i++)
                while (read(devs[i], &ev, sizeof ev) == (ssize_t)sizeof ev)
                    if (ev.type == EV_KEY && ev.code == KEY_POWER && ev.value == 1) wake = 1;
            if (wake) break;
        }
        signal_procs("ember", SIGCONT);
    }

    if (blp[0]) {
        snprintf(bp, sizeof bp, "%s/bl_power", blp);
        write_str(bp, "0");
        if (bright > 0) {
            char v[16];
            snprintf(v, sizeof v, "%d", bright);
            snprintf(bp, sizeof bp, "%s/brightness", blp);
            write_str(bp, v);
        }
    }
    signal_procs("retroarch", SIGCONT);
    drain_devices();                        /* the wake-up press must not re-sleep */
    resumed_at = now();
}

/* ---- charge limit / run from charger ---- */
static void charge_check(void) {
    static int disabled_by_us;
    char p[256];
    snprintf(p, sizeof p, "%s/charge_limit", DATA);
    int limit = read_int(p, 100);
    if (limit < 50 || limit > 100) limit = 100;
    snprintf(p, sizeof p, "%s/charge_bypass", DATA);
    int bypass = read_int(p, 0) == 1;
    int plugged = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1;
    const char *bat = "/sys/class/power_supply/battery";
    snprintf(p, sizeof p, "%s/capacity", bat);
    int cap = read_int(p, -1);
    if (cap < 0) return;

    /* stop charging at off_at, start again at on_at */
    int off_at = limit < 100 ? limit : 101, on_at = limit - 5;
    if (bypass && plugged) { off_at = 25; on_at = 19; }

    snprintf(p, sizeof p, "%s/status", bat);
    if (!disabled_by_us && cap >= off_at) {
        write_str(p, "Not charging");
        disabled_by_us = 1;
        fprintf(stderr, "hwd: charging paused at %d%% (%s)\n", cap, bypass && plugged ? "running from charger" : "charge limit");
    } else if (disabled_by_us && (off_at > 100 || cap <= on_at)) {
        write_str(p, "Charging");
        disabled_by_us = 0;
        fprintf(stderr, "hwd: charging resumed at %d%%\n", cap);
    }
}

/* ---- charge history: DATA/battery-history.csv, "time,percent,plugged,charging"
   every 5 minutes and whenever the charger or charging changes; about the last
   5 weeks are kept. Shown in Settings > Battery history and the companion app. ---- */
static void history_log(void) {
    static int last_plugged = -1, last_charging = -1, last_cap = -1;
    static time_t last_at;
    time_t t = time(NULL);
    if (t < 1700000000) return;                     /* clock not set yet */
    char p[256], st[32] = "";
    int cap = read_int("/sys/class/power_supply/battery/capacity", -1);
    if (cap < 0) return;
    int plugged = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1;
    FILE *f = fopen("/sys/class/power_supply/battery/status", "r");
    if (f) { if (!fgets(st, sizeof st, f)) st[0] = 0; fclose(f); }
    int charging = !strncmp(st, "Charging", 8) || !strncmp(st, "Full", 4);
    if (t - last_at < 300 && plugged == last_plugged && charging == last_charging) return;
    last_at = t; last_plugged = plugged; last_charging = charging; last_cap = cap;
    snprintf(p, sizeof p, "%s/battery-history.csv", DATA);
    struct stat sb;
    if (stat(p, &sb) == 0 && sb.st_size > 300 * 1024) {
        /* keep the newer two thirds */
        FILE *in = fopen(p, "r");
        char tmp[300];
        snprintf(tmp, sizeof tmp, "%s.tmp", p);
        FILE *out = in ? fopen(tmp, "w") : NULL;
        if (in && out) {
            fseek(in, sb.st_size / 3, SEEK_SET);
            char line[128];
            if (fgets(line, sizeof line, in)) { /* partial line */ }
            while (fgets(line, sizeof line, in)) fputs(line, out);
        }
        if (in) fclose(in);
        if (out) { fclose(out); rename(tmp, p); }
    }
    if ((f = fopen(p, "a"))) {
        fprintf(f, "%ld,%d,%d,%d\n", (long)t, cap, plugged, charging);
        fclose(f);
    }
}

static void on_usr1(int s) { (void)s; want_sleep = 1; }

int main(int argc, char **argv) {
    if (argc > 1) DATA = argv[1];
    signal(SIGUSR1, on_usr1);
    FILE *pf = fopen("/run/ember-hwd.pid", "w");
    if (pf) { fprintf(pf, "%d\n", getpid()); fclose(pf); }
    setvbuf(stderr, NULL, _IOLBF, 0);
    open_devices();
    fprintf(stderr, "hwd: watching %d input device(s)\n", ndevs);
    double next_charge = 0, next_rescan = now() + 10, power_down_at = -1;
    resumed_at = -10;

    for (;;) {
        reap();
        if (want_sleep) { want_sleep = 0; go_to_sleep(); }
        double t = now();
        if (t >= next_charge) { charge_check(); history_log(); next_charge = t + 5; }
        if (t >= next_rescan && ndevs == 0) { open_devices(); next_rescan = t + 10; }

        fd_set rf;
        FD_ZERO(&rf);
        int mx = -1;
        for (int i = 0; i < ndevs; i++) { FD_SET(devs[i], &rf); if (devs[i] > mx) mx = devs[i]; }
        struct timeval tv = {0, vol_child > 0 ? 50000 : 500000};
        int n = select(mx + 1, &rf, NULL, NULL, &tv);
        if (n <= 0) continue;
        for (int i = 0; i < ndevs; i++) {
            if (!FD_ISSET(devs[i], &rf)) continue;
            struct input_event ev;
            ssize_t r;
            while ((r = read(devs[i], &ev, sizeof ev)) == (ssize_t)sizeof ev) {
                if (ev.type != EV_KEY) continue;
                if (ev.code == KEY_VOLUMEUP && ev.value) volume_step(+1);
                else if (ev.code == KEY_VOLUMEDOWN && ev.value) volume_step(-1);
                else if (ev.code == KEY_POWER) {
                    if (ev.value == 1) power_down_at = now();
                    else if (ev.value == 0 && power_down_at > 0) {
                        double held = now() - power_down_at;
                        power_down_at = -1;
                        if (held < 2.0 && now() - resumed_at > 1.5) want_sleep = 1;
                    }
                }
            }
            if (r < 0 && errno == ENODEV) { open_devices(); break; }
        }
    }
}
