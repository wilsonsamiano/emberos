/*
 * ember-hwd - EmberOS hardware daemon. Runs as root from /etc/init.d/S21hwd.
 *
 *  - volume rocker (gpio-keys KEY_VOLUMEUP/DOWN): 5% per click, on even steps;
 *    held, it repeats after 0.4 s (set here, so a tap is always one step and
 *    never sometimes several). Works in games too. With M held it is the
 *    brightness instead: ember-padd does that, the volume stays as it is.
 *  - power button short press (axp20x-pek KEY_POWER): sleep / wake; on the
 *    clamshell models closing the lid sleeps and opening it wakes. While
 *    music plays in the launcher (/run/ember-music-on holds its pid), the
 *    press goes to the launcher instead (SIGUSR2): it turns the screen off
 *    and holds the buttons, like a music player's hold switch.
 *    SIGUSR1 does the same (the launcher's "Sleep" menu entry).
 *  - power button held DATA/power_hold seconds (default 3, 0 = off; Settings >
 *    Sleep > Hold power to turn off): the game saves its resume point and the
 *    device powers off cleanly, before the power chip's own hard cut-off
 *    (several seconds more) can cut a save short. Like spruceOS's quick
 *    power-off hold time.
 *  - charge limit: stops charging at DATA/charge_limit percent (60-100) and
 *    resumes 5% below it, by toggling the AXP717 charger via sysfs.
 *  - run from charger (DATA/charge_bypass = 1, or chosen in the plug-in popup):
 *    below 50% it first charges to the charge limit (or 80%); otherwise charging
 *    stays off and the AXP717 powers the console straight from USB, so the
 *    battery rests where it is.
 *  - low battery (awake, on battery): warns at DATA/low_battery percent
 *    (default 15, then again every 5% below it) in the game and the launcher,
 *    with the red LED blinking; at DATA/low_battery_off (default 4) it counts
 *    down 30 s, then saves the game's resume point and powers off cleanly,
 *    before the battery cuts out mid-write. Plugging in cancels it.
 *  - USB-C hub power (DATA/usb_hub_power): whether the console powers a hub
 *    in its USB-C port or charges from a charger plugged into the hub.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/input.h>
#include <sound/asound.h>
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

/* While the cards are used on a computer (ember-usbdrive) DATA is away with
   them, and every setting would read as its default: no charge limit, so the
   battery filled to 100%. ember-usbdrive leaves a copy of the settings read
   here in CARDS_AWAY for that time. */
#define CARDS_AWAY "/run/ember-cards-away"
static FILE *open_value(const char *p) {
    size_t n = strlen(DATA);
    if (!strncmp(p, DATA, n) && p[n] == '/') {
        char c[300];
        snprintf(c, sizeof c, "%s%s", CARDS_AWAY, p + n);
        FILE *f = fopen(c, "r");
        if (f) return f;
        if (access(CARDS_AWAY, F_OK) == 0) return NULL;   /* never set: the default */
    }
    return fopen(p, "r");
}

static int read_int(const char *p, int def) {
    FILE *f = open_value(p);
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
        unsigned long keys[KEY_MAX / BITS_LONG + 1] = {0}, sw[SW_MAX / BITS_LONG + 1] = {0};
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
        ioctl(fd, EVIOCGBIT(EV_SW, sizeof sw), sw);
        /* the built-in rocker and power key, and the lid of the clamshell
           models (SP): never a gamepad */
        if (((HAS(keys, KEY_VOLUMEUP) || HAS(keys, KEY_POWER)) && !HAS(keys, BTN_SOUTH) && !HAS(keys, BTN_GAMEPAD)) || HAS(sw, SW_LID)) {
            if (HAS(keys, KEY_VOLUMEUP)) {
                /* the kernel's repeat starts after 250 ms: an ordinary tap that
                   lasts a little longer then counted several times */
                unsigned int rep[2] = {400, 90};    /* delay, period (ms) */
                ioctl(fd, EVIOCSREP, rep);
            }
            devs[ndevs++] = fd;
        }
        else
            close(fd);
    }
    globfree(&g);
}

/* ---- volume: straight to the sound card's "Master" control (ember-volume's
   softvol, 0-100) with one ioctl, so a press costs nothing while a game runs.
   ember-volume (a script running amixer several times) only for muting and
   unmuting, or if the control isn't there ---- */
static int vol_last = -1;

static int vol_direct(int v) {
    static int fd = -2;
    static struct snd_ctl_elem_id id;
    static int count;
    if (fd == -2) {
        fd = -1;
        for (int card = 0; card < 4 && fd < 0; card++) {
            char p[32];
            snprintf(p, sizeof p, "/dev/snd/controlC%d", card);
            int f = open(p, O_RDWR | O_CLOEXEC);
            if (f < 0) continue;
            struct snd_ctl_elem_list list;
            memset(&list, 0, sizeof list);
            if (ioctl(f, SNDRV_CTL_IOCTL_ELEM_LIST, &list) == 0 && list.count > 0) {
                struct snd_ctl_elem_id *ids = calloc(list.count, sizeof *ids);
                list.space = list.count;
                list.pids = ids;
                if (ids && ioctl(f, SNDRV_CTL_IOCTL_ELEM_LIST, &list) == 0)
                    for (unsigned i = 0; i < list.used; i++)
                        if (!strcmp((char *)ids[i].name, "Master") && ids[i].iface == SNDRV_CTL_ELEM_IFACE_MIXER) {
                            struct snd_ctl_elem_info info;
                            memset(&info, 0, sizeof info);
                            info.id = ids[i];
                            /* the softvol: 0-100 in whole steps */
                            if (ioctl(f, SNDRV_CTL_IOCTL_ELEM_INFO, &info) == 0 && info.type == SNDRV_CTL_ELEM_TYPE_INTEGER &&
                                info.value.integer.min == 0 && info.value.integer.max == 100) {
                                id = ids[i]; count = (int)info.count; fd = f;
                            }
                            break;
                        }
                free(ids);
            }
            if (fd != f) close(f);
        }
        if (fd >= 0) fprintf(stderr, "hwd: volume set directly (%d channels)\n", count);
    }
    if (fd < 0) return -1;
    struct snd_ctl_elem_value val;
    memset(&val, 0, sizeof val);
    val.id = id;
    for (int c = 0; c < count && c < 128; c++) val.value.integer.value[c] = v;
    if (ioctl(fd, SNDRV_CTL_IOCTL_ELEM_WRITE, &val) < 0) { close(fd); fd = -2; return -1; }
    return 0;
}

/* ---- volume: keep one ember-volume running, coalesce clicks ---- */
static void vol_spawn(int v) {
    int prev = vol_last;
    vol_last = v;
    if (v > 0 && prev > 0 && vol_direct(v) == 0) { vol_child = 0; return; }
    char arg[16];
    snprintf(arg, sizeof arg, "%d", v);
    pid_t p = fork();
    if (p == 0) {
        execlp("ember-volume", "ember-volume", "set", arg, (char *)NULL);
        _exit(127);
    }
    vol_child = p > 0 ? p : 0;
}

/* in a game, RetroArch shows the new volume: ember-run gives it a pipe
   (/run/ember-ra.cmd) as its command input. Sent at once, then at most every
   0.1 s while the rocker is held; each message replaces the one on screen
   (Ember's RetroArch patch), so it never runs behind. */
static double vol_msg_at = -1, vol_msg_last = -1;
static int vol_msg_value;
static void ra_msg(const char *text) {
    int fd = open("/run/ember-ra.cmd", O_WRONLY | O_NONBLOCK);
    if (fd < 0) return;                     /* no game running */
    char line[160];
    int n = snprintf(line, sizeof line, "SHOW_MSG %s\n", text);
    if (write(fd, line, (size_t)n) < 0) { /* RetroArch busy: skip this one */ }
    close(fd);
}

/* Battery in games (Settings > Battery & charging), like muOS's battery
   indicator: DATA/battery_osd 0 off, 1 each 10% the battery drops, 2 that and
   the level and time when a game starts. Below the low-battery warning that
   one speaks instead. A game is running while RetroArch reads its pipe. */
static void battery_osd_check(int warn_at) {
    static int in_game, last_shown = -1;
    char p[256];
    snprintf(p, sizeof p, "%s/battery_osd", DATA);
    int mode = read_int(p, 1);
    int game = access("/run/ember-ra.cmd", F_OK) == 0;
    int cap = read_int("/sys/class/power_supply/battery/capacity", -1);
    int plugged = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1;
    if (!game || mode <= 0 || cap < 0) { in_game = game; last_shown = -1; return; }
    char m[64];
    if (!in_game) {                       /* a game has just started */
        in_game = 1;
        last_shown = cap;
        if (mode == 2) {
            time_t t = time(NULL);
            struct tm tm;
            localtime_r(&t, &tm);
            snprintf(m, sizeof m, "Battery %d%%%s  -  %02d:%02d", cap, plugged ? " (charging)" : "", tm.tm_hour, tm.tm_min);
            ra_msg(m);
        }
        return;
    }
    if (plugged) { last_shown = cap; return; }
    if (cap / 10 < last_shown / 10 && cap > warn_at) {
        snprintf(m, sizeof m, "Battery %d%%", cap);
        ra_msg(m);
    }
    if (cap < last_shown || cap >= last_shown + 3) last_shown = cap;   /* (a gauge wobbling round a step says it once) */
}

static void volume_step(int d) {
    char p[256];
    snprintf(p, sizeof p, "%s/volume", DATA);
    int v = vol_pending >= 0 ? vol_pending : read_int(p, 60);
    /* 5% a step (about 2 dB, a step you can hear), on multiples of 5 */
    v = d > 0 ? (v / 5 + 1) * 5 : ((v + 4) / 5 - 1) * 5;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    /* write the number now so the launcher's on-screen bar follows at once */
    char tmp[300];
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (f) { fprintf(f, "%d\n", v); fclose(f); rename(tmp, p); }
    if (vol_child > 0) vol_pending = v;
    else { vol_pending = -1; vol_spawn(v); }
    vol_msg_value = v;
    if (vol_msg_at < 0) {                            /* now, or 0.1 s after the last one */
        double t = now();
        vol_msg_at = vol_msg_last > 0 && vol_msg_last + 0.1 > t ? vol_msg_last + 0.1 : t;
    }
}

/* M (BTN_MODE) held on any controller? Read from the key state the kernel
   keeps, which a grab (ember-padd holds every pad) does not hide. */
static int m_held(void) {
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return 0;
    int held = 0;
    for (size_t i = 0; i < g.gl_pathc && !held; i++) {
        int fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long bits[KEY_MAX / BITS_LONG + 1] = {0}, st[KEY_MAX / BITS_LONG + 1] = {0};
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof bits), bits) >= 0 && HAS(bits, BTN_MODE) &&
            ioctl(fd, EVIOCGKEY(sizeof st), st) >= 0 && HAS(st, BTN_MODE)) held = 1;
        close(fd);
    }
    globfree(&g);
    return held;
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

/* ---- deep sleep: after DATA/sleep_poweroff minutes asleep (default 2,
   0 = never) the device wakes on the RTC alarm, lets the game save its resume
   point and powers off, so a forgotten console doesn't drain flat ---- */
static int sleep_limit_s(void) {
    char p[256];
    snprintf(p, sizeof p, "%s/sleep_poweroff", DATA);
    int m = read_int(p, 2);
    return m > 0 && m <= 24 * 60 ? m * 60 : 0;
}

static void rtc_alarm(int seconds) {
    glob_t g;
    if (glob("/sys/class/rtc/rtc*/wakealarm", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc; i++) {
        write_str(g.gl_pathv[i], "0");
        if (seconds > 0) {
            char v[24];
            snprintf(v, sizeof v, "+%d", seconds);
            write_str(g.gl_pathv[i], v);
        }
    }
    globfree(&g);
}

/* ---- CPU cores 1-3 while asleep: s2idle keeps every core powered (no
   deeper idle states on this firmware), so all but the first are switched
   off (PSCI CPU_OFF cuts their power) and back on at wake ---- */
static void cpus_online(int on) {
    glob_t g;
    if (glob("/sys/devices/system/cpu/cpu[1-9]*/online", 0, NULL, &g) != 0) return;
    int n = 0;
    for (size_t i = 0; i < g.gl_pathc; i++)
        if (read_int(g.gl_pathv[i], on) != on) { write_str(g.gl_pathv[i], on ? "1" : "0"); n++; }
    globfree(&g);
    if (n) fprintf(stderr, "hwd: %d CPU core(s) %s\n", n, on ? "back on" : "off for sleep");
}

static void power_off_saving(const char *why) {
    fprintf(stderr, "hwd: %s, saving and powering off\n", why);
    cpus_online(1);                          /* the game saves faster */
    signal_procs("retroarch", SIGCONT);
    signal_procs("retroarch", SIGTERM);      /* RetroArch writes its resume point on the way out */
    FILE *f = fopen("/run/ember-port.pid", "r");
    if (f) {
        int pid = 0;
        if (fscanf(f, "%d", &pid) == 1 && pid > 1) { kill(-pid, SIGTERM); kill(pid, SIGTERM); }
        fclose(f);
    }
    for (int i = 0; i < 150; i++) {
        glob_t g;
        int alive = 0;
        if (glob("/proc/[0-9]*/comm", 0, NULL, &g) == 0) {
            for (size_t k = 0; k < g.gl_pathc && !alive; k++) {
                FILE *c = fopen(g.gl_pathv[k], "r");
                char n[32] = "";
                if (c) { if (fgets(n, sizeof n, c)) n[strcspn(n, "\n")] = 0; fclose(c); }
                alive = !strcmp(n, "retroarch");
            }
            globfree(&g);
        }
        if (!alive) break;
        usleep(100 * 1000);
    }
    sync();
    execl("/sbin/poweroff", "poweroff", (char *)NULL);
}

/* ---- radios while asleep: Wi-Fi and Bluetooth are switched off (rfkill)
   and back on when waking, unless Bluetooth is on and a controller (or other
   Bluetooth input device) is paired: then Bluetooth stays on so it can wake
   the device. The kernel drops every link as it suspends ("host powered
   off") and then accepts connections only from paired devices allowed to
   wake it (BlueZ allows input devices), so pressing a controller's Home
   button reconnects it, and that wakes the device ---- */
#define MAX_RFK 8
static char rfk_path[MAX_RFK][128];
static int nrfk;
static int bt_wake;                 /* this sleep: Bluetooth kept on to wake it */

static int bt_connected(void) {
    glob_t g;
    int n = glob("/sys/class/bluetooth/hci*:*", 0, NULL, &g) == 0 ? (int)g.gl_pathc : 0;
    globfree(&g);
    return n > 0;
}

/* a paired input device (HID, or HID over LE) in BlueZ's store: read from
   the files, as bluetoothd may be slow to answer */
static int bt_input_paired(void) {
    glob_t g;
    int found = 0;
    if (glob("/var/lib/bluetooth/*/*/info", 0, NULL, &g) != 0) return 0;
    for (size_t i = 0; i < g.gl_pathc && !found; i++) {
        FILE *f = fopen(g.gl_pathv[i], "r");
        if (!f) continue;
        char line[1024];
        int key = 0, hid = 0;
        while (fgets(line, sizeof line, f)) {
            /* classic: [LinkKey]; LE: [LongTermKey] or, on newer BlueZ,
               [PeripheralLongTermKey] / [SlaveLongTermKey] */
            if (line[0] == '[' && (!strncmp(line, "[LinkKey]", 9) || strstr(line, "LongTermKey]"))) key = 1;
            if (!strncmp(line, "Services=", 9) &&
                (strstr(line, "00001124-") || strstr(line, "00001812-"))) hid = 1;
        }
        fclose(f);
        found = key && hid;
    }
    globfree(&g);
    return found;
}

/* "Wake with controller" (DATA/bt_wake, default on) */
static int bt_wake_wanted(void) {
    char p[256];
    snprintf(p, sizeof p, "%s/bt_wake", DATA);
    return read_int(p, 1) != 0;
}

/* how often the interrupt called name has fired, on every CPU (-1: none) */
static long irq_count(const char *name) {
    FILE *f = fopen("/proc/interrupts", "r");
    if (!f) return -1;
    char line[512];
    long total = -1;
    while (fgets(line, sizeof line, f)) {
        char *end = line + strcspn(line, "\n");
        *end = 0;
        size_t nl = strlen(name);
        if ((size_t)(end - line) < nl || strcmp(end - nl, name) || end[-(long)nl - 1] != ' ') continue;
        char *q = strchr(line, ':');
        if (!q) continue;
        total = 0;
        for (q++;;) {
            char *e;
            long v = strtol(q, &e, 10);
            if (e == q) break;
            total += v;
            q = e;
        }
        break;
    }
    fclose(f);
    return total;
}
/* The Bluetooth chip's UART (ttyS1 on these boards) stays running while
   asleep and wakes the device when the chip sends something (a kernel patch:
   when its serdev controller's power/wakeup is enabled) */
#define BT_SERDEV_WAKE "/sys/bus/serial/devices/serial0/power/wakeup"
#define BT_UART_IRQ "ttyS1"
#define POWER_KEY_IRQ "axp20x-pek-dbf"

/* woken by Bluetooth: does a device connect within s seconds? */
static int bt_link_within(double s) {
    double end = now() + s;
    do {
        if (bt_connected()) return 1;
        usleep(200 * 1000);
    } while (now() < end);
    return 0;
}

static void radios_off(void) {
    nrfk = 0;
    int keep_bt = bt_wake_wanted() && access(BT_SERDEV_WAKE, W_OK) == 0 && bt_input_paired();
    glob_t g;
    if (glob("/sys/class/rfkill/rfkill*", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc && nrfk < MAX_RFK; i++) {
        char p[128], type[32] = "";
        snprintf(p, sizeof p, "%s/type", g.gl_pathv[i]);
        FILE *f = fopen(p, "r");
        if (f) { if (!fgets(type, sizeof type, f)) type[0] = 0; fclose(f); }
        type[strcspn(type, "\n")] = 0;
        int wlan = !strcmp(type, "wlan"), bt = !strcmp(type, "bluetooth");
        if (!wlan && !bt) continue;
        snprintf(p, sizeof p, "%s/soft", g.gl_pathv[i]);
        if (read_int(p, 1) != 0) { if (bt) keep_bt = 0; continue; }   /* already off: leave it so */
        if (bt && keep_bt) continue;
        write_str(p, "1");
        snprintf(rfk_path[nrfk++], sizeof rfk_path[0], "%s", p);
    }
    globfree(&g);
    bt_wake = keep_bt;
    write_str(BT_SERDEV_WAKE, keep_bt ? "enabled" : "disabled");
    fprintf(stderr, "hwd: radios off for sleep (%d)%s\n", nrfk, keep_bt ? ", Bluetooth kept on: a controller can wake it" : "");
}

static void radios_on(void) {
    for (int i = 0; i < nrfk; i++) write_str(rfk_path[i], "0");
    nrfk = 0;
    if (bt_wake) write_str(BT_SERDEV_WAKE, "disabled");
    bt_wake = 0;
}

/* Waiting asleep for a Clock alarm on battery: is there charge enough to
   still ring it? Sleep here costs several percent an hour, so a far-off alarm
   could otherwise drain the battery flat (and lose the game's resume point).
   No: under 15%, or when the drain so far says it will be under 10% then. */
#define ALARM_CHECK_S 1800
static int alarm_charge_ok(int cap, int cap0, long slept_s, int wake_in) {
    if (cap < 15) return 0;
    if (slept_s >= ALARM_CHECK_S / 2 && cap0 > cap) {
        double per_s = (double)(cap0 - cap) / slept_s;
        if (cap - per_s * wake_in < 10) return 0;
    }
    return 1;
}

/* the stick lights (RG40XX H/V, CubeXX; ember-lights): dark while asleep.
   Waited for, so the chip has its frame before the device sleeps. */
static void lights_run(const char *what) {
    if (access("/usr/bin/ember-lights", X_OK) != 0) return;
    pid_t p = fork();
    if (p == 0) { execl("/usr/bin/ember-lights", "ember-lights", what, (char *)NULL); _exit(127); }
    if (p > 0) waitpid(p, NULL, 0);
}

static int history_force;
static void history_log(void);
static void charge_check(void);
static int charge_limit(void);
#define CHARGE_CHECK_S (10 * 60)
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
    /* for the diagnostic log: warnings go to the card at once */
    int km = open("/dev/kmsg", O_WRONLY | O_CLOEXEC);
    if (km >= 0) {
        static const char msg[] = "<4>ember-hwd: going to sleep\n";
        if (write(km, msg, sizeof msg - 1) < 0) {}
        close(km);
        usleep(150 * 1000);
    }
    signal_procs("retroarch", SIGSTOP);     /* game pauses exactly where it was */
    lights_run("sleep");                    /* the stick lights go dark too */
    radios_off();
    sync();
    cpus_online(0);

    history_force = 1;
    history_log();

    /* Asleep until the power key (or the lid), an alarm or timer of the Clock
       (the launcher writes when), or "Turn off after sleeping": that one only
       on battery, and not while an alarm or timer is set, or it could not
       ring. On battery with an alarm or timer set it wakes (unseen) every
       half hour to check the battery will last until it, and turns off if it
       won't, whatever "Turn off after sleeping" is set to. Plugged in, it only wakes now
       and then (unseen) to check whether it still is. */
    int limit = sleep_limit_s();
    time_t slept_at = time(NULL);
    time_t bat_since = slept_at;            /* on battery since, with cap0 then */
    int cap0 = read_int("/sys/class/power_supply/battery/capacity", 100);
    double slept_mono = now();
    int ok = 1, first = 1, was_plugged = 0, bt_false = 0;
    for (;;) {
        time_t t = time(NULL);
        long at = 0;
        FILE *wf = fopen("/run/ember-wake-at", "r");
        if (wf) { if (fscanf(wf, "%ld", &at) != 1) at = 0; fclose(wf); }
        int wake_in = at > t ? (int)(at - t) : 0;
        int plugged = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1;
        if (plugged) was_plugged = 1;
        int cap = read_int("/sys/class/power_supply/battery/capacity", 100);
        if (plugged) { bat_since = t; cap0 = cap; }
        int alarm_ok = wake_in > 0 && alarm_charge_ok(cap, cap0, (long)(t - bat_since), wake_in);
        int keep = plugged || alarm_ok;                       /* no power-off now */
        int left = limit ? limit - (int)(t - slept_at) : 0;   /* until the power-off */
        if (limit && left < 10) left = 10;
        int alarm_s, for_clock = 0;
        if (wake_in > 0 && (keep || !limit || wake_in < left)) { alarm_s = wake_in; for_clock = 1; }
        else alarm_s = limit ? left : 0;
        if (plugged && !for_clock) {                           /* plugged in: just look again now and then */
            alarm_s = limit;
            /* the chip alone stops at about 80%: a lower limit needs a look */
            if (!limit && charge_limit() < 80) alarm_s = CHARGE_CHECK_S;
        }
        if (for_clock && !plugged && wake_in > ALARM_CHECK_S) { alarm_s = ALARM_CHECK_S; for_clock = 0; }  /* battery check */
        if (alarm_s) rtc_alarm(alarm_s);
        if (for_clock && first) fprintf(stderr, "hwd: the Clock wakes the device in %d s\n", wake_in);
        time_t before = time(NULL);
        long bt0 = bt_wake ? irq_count(BT_UART_IRQ) : -1, pek0 = irq_count(POWER_KEY_IRQ);
        ok = try_suspend("mem") == 0 || try_suspend("freeze") == 0;
        first = 0;
        if (!ok) break;
        if (alarm_s) rtc_alarm(0);
        int by_timer = alarm_s && time(NULL) - before >= alarm_s - 5;
        /* Bluetooth woke it (not the power key): a controller reconnecting
           wakes the device; anything else (a phone, a link the chip still
           finished) goes back to sleep, screen still off */
        if (!by_timer && bt0 >= 0 && irq_count(BT_UART_IRQ) > bt0 && irq_count(POWER_KEY_IRQ) == pek0) {
            if (bt_link_within(5)) { fprintf(stderr, "hwd: a Bluetooth controller woke the device\n"); break; }
            fprintf(stderr, "hwd: Bluetooth woke the device but nothing connected, back to sleep\n");
            if (++bt_false >= 3) {          /* it keeps doing that: not for the rest of this sleep */
                fprintf(stderr, "hwd: Bluetooth keeps waking the device, it no longer can until it wakes\n");
                write_str(BT_SERDEV_WAKE, "disabled");
                bt_wake = 0;
            }
            continue;
        }
        if (!by_timer || for_clock) break;                    /* the power key, or the Clock: wake up */
        /* the power-off time came: keep sleeping while plugged in or an alarm waits */
        plugged = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1;
        /* The countdown is time asleep on battery: while plugged in it starts
           over, and when the charger was taken off since the last look (when
           is unknown) it starts over from now, so unplugging a console that
           slept on the charger doesn't switch it off soon after. */
        if (plugged || was_plugged) {
            charge_check();                 /* the charge limit holds asleep too */
            if (!plugged) fprintf(stderr, "hwd: charger taken off while asleep, power-off countdown starts now\n");
            was_plugged = plugged;
            slept_at = bat_since = time(NULL);
            cap0 = read_int("/sys/class/power_supply/battery/capacity", 100);
            continue;
        }
        if (wake_in > 0) {
            time_t tn = time(NULL);
            int c = read_int("/sys/class/power_supply/battery/capacity", 100);
            int still = at > tn ? (int)(at - tn) : 0;
            if (still <= 0 || alarm_charge_ok(c, cap0, (long)(tn - bat_since), still)) continue;
            fprintf(stderr, "hwd: battery at %d%% won't last until the Clock's alarm in %d s\n", c, still);
        }
        power_off_saving("asleep too long");
    }
    if (!ok) {
        /* no kernel sleep: screen stays off until the power key is pressed again */
        fprintf(stderr, "hwd: screen-off mode\n");
        signal_procs("ember", SIGSTOP);
        for (;;) {
            fd_set rf;
            FD_ZERO(&rf);
            int mx = -1;
            for (int i = 0; i < ndevs; i++) { FD_SET(devs[i], &rf); if (devs[i] > mx) mx = devs[i]; }
            struct timeval tv = {5, 0};
            int r = mx < 0 ? -1 : select(mx + 1, &rf, NULL, NULL, &tv);
            if (r < 0) { if (errno == EINTR) continue; break; }
            if (read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1) slept_mono = now();   /* on battery only */
            if (limit && now() - slept_mono >= limit) { signal_procs("ember", SIGCONT); power_off_saving("asleep too long"); }
            if (r == 0) continue;
            struct input_event ev;
            int wake = 0;
            for (int i = 0; i < ndevs; i++)
                while (read(devs[i], &ev, sizeof ev) == (ssize_t)sizeof ev)
                    if ((ev.type == EV_KEY && ev.code == KEY_POWER && ev.value == 1) ||
                        (ev.type == EV_SW && ev.code == SW_LID && ev.value == 0)) wake = 1;    /* or the lid opens */
            if (wake) break;
        }
        signal_procs("ember", SIGCONT);
    }
    cpus_online(1);

    if (blp[0]) {
        /* the brightness from before sleep, or (if the screen was already dark
           then) the one saved in Settings; applied again a moment later too,
           in case the display driver sets its own while it wakes */
        if (bright <= 0) {
            char sp[300];
            snprintf(sp, sizeof sp, "%s/brightness", DATA);
            bright = read_int(sp, 0);
            if (bright <= 0) {
                snprintf(sp, sizeof sp, "%s/max_brightness", blp);
                bright = read_int(sp, 100) / 2;
            }
        }
        snprintf(bp, sizeof bp, "%s/bl_power", blp);
        write_str(bp, "0");
        char v[16];
        snprintf(v, sizeof v, "%d", bright);
        snprintf(bp, sizeof bp, "%s/brightness", blp);
        write_str(bp, v);
        /* The backlight can stay dark after waking while sysfs (and the PWM
           registers) say it is on: the PWM core skips a write that matches
           the state it remembers, so writing the same level again does
           nothing. A level one step away and back makes it program the
           hardware for real (what M + up did by hand). Done a few times, as
           the display wakes at its own pace; skipped once the user has
           changed the brightness or the screen is off again. */
        char nv[16];
        snprintf(nv, sizeof nv, "%d", bright > 1 ? bright - 1 : bright + 1);
        pid_t bk = fork();
        if (bk == 0) {
            if (fork() == 0) {
                static const int at_ms[] = {300, 1000, 2500};
                char pw[300];
                snprintf(pw, sizeof pw, "%s/bl_power", blp);
                for (int i = 0; i < 3; i++) {
                    usleep((at_ms[i] - (i ? at_ms[i - 1] : 0)) * 1000);
                    if (read_int(pw, 0) != 0) break;           /* asleep again, or the TV has the picture */
                    int cur = read_int(bp, -1);
                    if (cur != 0 && cur != bright) break;      /* changed by the user: theirs now */
                    write_str(bp, nv);
                    write_str(bp, v);
                }
                _exit(0);
            }
            _exit(0);
        }
        if (bk > 0) waitpid(bk, NULL, 0);
    }
    history_force = 1;
    history_log();
    radios_on();
    lights_run("wake");
    signal_procs("retroarch", SIGCONT);
    drain_devices();                        /* the wake-up press must not re-sleep */
    resumed_at = now();

    /* Wi-Fi: put back to sleep while it was still reconnecting, wpa_supplicant
       can stay disconnected for minutes after the next wake. Give it a nudge
       if it isn't back after a while (nothing happens with Wi-Fi off). */
    pid_t p1 = fork();
    if (p1 == 0) {
        if (fork() == 0) {
            execl("/bin/sh", "sh", "-c",
                  "sleep 12; wpa_cli -i wlan0 status 2>/dev/null | grep -q '^wpa_state=\\(COMPLETED\\|INTERFACE_DISABLED\\)' "
                  "|| { wpa_cli -i wlan0 status >/dev/null 2>&1 && echo 'hwd: Wi-Fi not back after waking, reconnecting' >&2 "
                  "&& wpa_cli -i wlan0 reassociate >/dev/null 2>&1; }", (char *)NULL);
            _exit(127);
        }
        /* Bluetooth headphones: the link went down with the sleep and most
           headphones wait to be called back (controllers call by themselves) */
        if (fork() == 0) {
            execl("/bin/sh", "sh", "-c", "sleep 3; ember-bt reconnect", (char *)NULL);
            _exit(127);
        }
        _exit(0);
    }
    if (p1 > 0) waitpid(p1, NULL, 0);
}

/* ---- charge limit / run from charger ---- */

/* The limit in percent (100 = none). The last good one is kept on the system
   partition too: with the card missing, unreadable or its file damaged (power
   lost while saving) the limit still holds, and the file is put back. */
#define LIMIT_COPY "/var/lib/ember/charge_limit"
static void write_limit(const char *p, int v) {
    char tmp[300], b[16];
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    int n = snprintf(b, sizeof b, "%d\n", v), fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return;
    int ok = write(fd, b, (size_t)n) == n && fsync(fd) == 0;
    close(fd);
    if (!ok || rename(tmp, p) != 0) unlink(tmp);
}

static int charge_limit(void) {
    static int copy = -1, bad;
    char p[256];
    snprintf(p, sizeof p, "%s/charge_limit", DATA);
    if (copy < 0) copy = read_int(LIMIT_COPY, 0);
    int v = read_int(p, 0);
    if (v >= 50 && v <= 100) {
        bad = 0;
        if (v != copy) {
            copy = v;
            mkdir("/var/lib/ember", 0755);
            write_limit(LIMIT_COPY, v);
        }
        return v;
    }
    if (copy < 50 || copy > 100) return 100;        /* never set */
    /* missing twice in a row (not just being saved): put it back */
    if (++bad == 2) {
        fprintf(stderr, "hwd: the charge limit can't be read from the card, keeping %d%%\n", copy);
        if (access(CARDS_AWAY, F_OK) != 0) write_limit(p, copy);
    }
    return copy;
}

static void charge_check(void) {
    static int disabled_by_us, first = 1;
    char p[256];
    int limit = charge_limit();
    /* charge_bypass: 0 ask (the launcher's popup writes /run/ember-bypass for
       this time plugged in; no answer = charge), 1 always, 2 never */
    snprintf(p, sizeof p, "%s/charge_bypass", DATA);
    int mode = read_int(p, 0);
    int plugged = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1;
    if (!plugged) unlink("/run/ember-bypass");
    int bypass = mode == 1 || (mode == 0 && read_int("/run/ember-bypass", 0) == 1);
    const char *bat = "/sys/class/power_supply/battery";
    snprintf(p, sizeof p, "%s/capacity", bat);
    int cap = read_int(p, -1);
    if (cap < 0) return;

    /* The charging chip's own full-charge voltage, so the limit also holds
       while Ember OS isn't running (switched off, starting up): the chip
       charges by itself then. It keeps this voltage while switched off (only
       "charging paused" is forgotten), and the kernel leaves it alone at
       start-up (linux patch 0224). Its steps are 4.0 / 4.1 / 4.2 V, roughly
       80, 90 and 100%; below we still stop at the exact percentage while
       running. */
    {
        int uv = limit <= 85 ? 4000000 : limit <= 95 ? 4100000 : 4200000;
        snprintf(p, sizeof p, "%s/voltage_max", bat);
        if (read_int(p, 0) != uv) {
            char v[16];
            snprintf(v, sizeof v, "%d", uv);
            write_str(p, v);
            if (read_int(p, 0) == uv)
                fprintf(stderr, "hwd: charging chip stops at %.1f V (charge limit %d%%)\n", uv / 1e6, limit);
        }
    }

    /* Running from the charger: the battery rests, but once it is below 50%
       it is topped up to the charge limit (80% when there is none) first.
       Otherwise: stop charging at the limit, start again 5% below it. */
    static int topping_up;
    int want_charge;
    if (bypass && plugged) {
        int target = limit < 100 ? limit : 80;
        if (cap < 50) topping_up = 1;
        if (cap >= target) topping_up = 0;
        want_charge = topping_up;
    } else {
        topping_up = 0;
        if (limit >= 100) want_charge = 1;
        else if (!disabled_by_us) want_charge = cap < limit;
        else want_charge = cap <= limit - 5;
    }

    snprintf(p, sizeof p, "%s/status", bat);
    /* the charging chip may still be paused from before a restart */
    if (first && want_charge) write_str(p, "Charging");
    first = 0;
    if (!disabled_by_us && !want_charge) {
        write_str(p, "Not charging");
        disabled_by_us = 1;
        fprintf(stderr, "hwd: charging paused at %d%% (%s)\n", cap, bypass && plugged ? "running from charger" : "charge limit");
    } else if (disabled_by_us && want_charge) {
        write_str(p, "Charging");
        disabled_by_us = 0;
        fprintf(stderr, "hwd: charging resumed at %d%%%s\n", cap, topping_up ? " (topping up before running from the charger)" : "");
    }
}

/* ---- charge history: DATA/battery-history.csv, "time,percent,plugged,charging"
   every 5 minutes and whenever the charger or charging changes; at least the
   last 90 days are kept (a line is about 18 bytes, 288 a day while on).
   Shown in Settings > Battery history and the companion app. ---- */
static int history_force;          /* a sample now: going to sleep or just woken */
static void history_log(void) {
    static int last_plugged = -1, last_charging = -1;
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
    if (!history_force && t - last_at < 300 && plugged == last_plugged && charging == last_charging) return;
    history_force = 0;
    last_at = t; last_plugged = plugged; last_charging = charging;
    snprintf(p, sizeof p, "%s/battery-history.csv", DATA);
    struct stat sb;
    if (stat(p, &sb) == 0 && sb.st_size > 768 * 1024) {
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

/* ---- low battery: warnings, then save and power off before it dies ----
   The H700 consoles cut out at about 3.3 V with no warning of their own: the
   game's unsaved progress is lost and a card mid-write can be damaged. So,
   awake and on battery:
   - at DATA/low_battery percent (default 15, 0 = no warnings) and every 5%
     below it, a message in the game (RetroArch) and in the launcher
     (/run/ember-lowbat), and the red LED blinks slowly where there is one;
   - at DATA/low_battery_off percent (default 4, 0 = never) it counts down
     LOWBAT_GRACE_S seconds (shown in both, LED blinking fast), then saves the
     game's resume point and powers off, as after a long sleep.
   A reading must hold for two checks (6 s) so a gauge hiccup does nothing,
   and the power-off also wants the cell below 3.6 V when the voltage can be
   read: a gauge that has just started and says 0% on a full battery must not
   turn the console off. Plugging in at any point cancels it. ---- */
#define LOWBAT_GRACE_S 30
#define LOWBAT_FILE "/run/ember-lowbat"
static int lowbat_off_pending;     /* counting down to power off */
static char lowbat_led[128];       /* /sys/class/leds/<red one>, "" = none */
static void lowbat_led_find(void) {
    static int looked;
    if (looked) return;
    looked = 1;
    glob_t g;
    if (glob("/sys/class/leds/*", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc && !lowbat_led[0]; i++)
        if (strstr(g.gl_pathv[i], "red") && !strstr(g.gl_pathv[i], "mmc") && strlen(g.gl_pathv[i]) < sizeof lowbat_led)
            snprintf(lowbat_led, sizeof lowbat_led, "%s", g.gl_pathv[i]);
    globfree(&g);
    if (lowbat_led[0]) fprintf(stderr, "hwd: low battery light: %s\n", lowbat_led);
}

/* 0 off, 1 slow blink (low), 2 fast blink (turning off) */
static void lowbat_led_set(int mode) {
    static int cur;
    if (mode == cur) return;
    lowbat_led_find();
    cur = mode;
    if (!lowbat_led[0]) return;
    char p[200];
    snprintf(p, sizeof p, "%s/trigger", lowbat_led);
    if (!mode) {
        write_str(p, "none");
        snprintf(p, sizeof p, "%s/brightness", lowbat_led);
        write_str(p, "0");
        return;
    }
    write_str(p, "timer");
    snprintf(p, sizeof p, "%s/delay_on", lowbat_led);
    write_str(p, mode == 1 ? "150" : "120");
    snprintf(p, sizeof p, "%s/delay_off", lowbat_led);
    write_str(p, mode == 1 ? "2850" : "380");
}

static void lowbat_state(const char *s) {
    static char last[48] = "?";         /* first call always writes (or clears a stale file) */
    if (!strcmp(s, last)) return;
    snprintf(last, sizeof last, "%s", s);
    if (!s[0]) { unlink(LOWBAT_FILE); return; }
    FILE *f = fopen(LOWBAT_FILE ".tmp", "w");
    if (!f) return;
    fprintf(f, "%s\n", s);
    fclose(f);
    rename(LOWBAT_FILE ".tmp", LOWBAT_FILE);
}

/* the setting, clamped: warn 5-50 (0 off), off 2-10 (0 never) */
static int lowbat_pref(const char *name, int def, int lo, int hi) {
    char p[256];
    snprintf(p, sizeof p, "%s/%s", DATA, name);
    int v = read_int(p, def);
    if (v <= 0) return 0;
    return v < lo ? lo : v > hi ? hi : v;
}

static void lowbat_check(void) {
    static int warned_at = 101;     /* lowest level already warned about */
    static int low_count, crit_count;
    static double off_at = -1, next_msg;
    int cap = read_int("/sys/class/power_supply/battery/capacity", -1);
    int plugged = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1;
    int uv = read_int("/sys/class/power_supply/battery/voltage_now", -1);
    int warn = lowbat_pref("low_battery", 15, 5, 50);
    int off = lowbat_pref("low_battery_off", 4, 2, 10);
    if (warn && off >= warn) warn = off + 1;
    battery_osd_check(warn);

    if (cap < 0 || plugged) {
        if (off_at > 0) {
            fprintf(stderr, "hwd: charger plugged in, not turning off\n");
            ra_msg("Charging - carrying on");
        }
        off_at = -1;
        lowbat_off_pending = 0;
        low_count = crit_count = 0;
        if (plugged) warned_at = 101;        /* unplugged again later: warn afresh */
        lowbat_state("");
        lowbat_led_set(0);
        return;
    }
    /* back above the warning (a gauge correction): forget it */
    if ((cap > warn + 2 || !warn) && off_at < 0) { warned_at = 101; lowbat_state(""); lowbat_led_set(0); }

    int volt_low = uv <= 0 || uv < 3600000;
    crit_count = off && cap <= off && volt_low ? crit_count + 1 : 0;
    low_count = warn && cap <= warn ? low_count + 1 : 0;
    double t = now();

    if (crit_count >= 2 || off_at > 0) {
        lowbat_off_pending = 1;
        if (off_at < 0) {
            off_at = t + LOWBAT_GRACE_S;
            next_msg = 0;
            fprintf(stderr, "hwd: battery at %d%% (%.2f V): saving and turning off in %d s unless plugged in\n",
                    cap, uv > 0 ? uv / 1e6 : 0.0, LOWBAT_GRACE_S);
        }
        int left = (int)(off_at - t + 0.99);
        if (left < 0) left = 0;
        char s[48];
        snprintf(s, sizeof s, "off %d %d", cap, left);
        lowbat_state(s);
        lowbat_led_set(2);
        if (t >= next_msg) {
            char m[140];
            snprintf(m, sizeof m, "Battery empty: saving your game and turning off in %d s. Plug in to keep playing.", left);
            ra_msg(m);
            next_msg = t + 10;
        }
        if (t >= off_at) {
            ra_msg("Battery empty: saving and turning off");
            lowbat_led_set(0);
            history_force = 1;
            history_log();
            power_off_saving("battery empty");
        }
        return;
    }
    if (low_count >= 2) {
        /* warn at the setting, then at every 5% step below it */
        int level = warn - 5 * ((warn - cap) / 5);
        if (level < warned_at) {
            warned_at = level;
            char m[120];
            snprintf(m, sizeof m, "Battery low: %d%%. Plug in soon, or save your game.", cap);
            ra_msg(m);
            fprintf(stderr, "hwd: battery low, %d%%\n", cap);
        }
        char s[48];
        snprintf(s, sizeof s, "warn %d %d", cap, warned_at);
        lowbat_state(s);
        lowbat_led_set(1);
    }
}

/* the launcher playing music (not in a game): its pid from /run/ember-music-on,
   if that process is still the launcher; else 0 */
static pid_t music_launcher(void) {
    int pid = read_int("/run/ember-music-on", 0);
    if (pid <= 1) return 0;
    char p[64], comm[32] = "";
    snprintf(p, sizeof p, "/proc/%d/comm", pid);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    if (!fgets(comm, sizeof comm, f)) comm[0] = 0;
    fclose(f);
    comm[strcspn(comm, "\n")] = 0;
    return strcmp(comm, "ember") ? 0 : pid;
}

/* ---- performance mode: /run/ember-perf (one game's choice, or Auto's for
   its console, set by the launcher; 4 = light console) or DATA/perf_mode: 0 balanced, 1 battery saver, 2 maximum,
   3 auto (maximum while plugged in, balanced on battery; the default) ---- */
/* The GPU (Mali-G31, Panfrost) follows the same mode. Its speeds come from
   the device tree: 420, 456, 504, 552, 600 and 648 MHz. Maximum pins it at the
   top speed (no ramp-up stutter when a heavy scene starts); Balanced lets
   the kernel pick by load (simple_ondemand) up to the top; Battery saver does
   the same but stops at 504 MHz, plenty for the light consoles it is used for.
   0 written to max_freq means "no limit". */
static void gpu_perf(int m) {
    glob_t g;
    if (glob("/sys/class/devfreq/*.gpu", 0, NULL, &g) != 0 || !g.gl_pathc) { globfree(&g); return; }
    char p[256];
    snprintf(p, sizeof p, "%s/max_freq", g.gl_pathv[0]);
    write_str(p, m == 1 ? "504000000" : "0");
    snprintf(p, sizeof p, "%s/governor", g.gl_pathv[0]);
    write_str(p, m == 2 ? "performance" : "simple_ondemand");
    globfree(&g);
}

static void perf_check(void) {
    static int applied = -1;
    char p[256];
    int m = read_int("/run/ember-perf", -1);
    /* 4: a light console's game (the launcher's Auto): Battery saver on
       battery, Balanced when plugged in */
    if (m == 4) m = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1 ? 0 : 1;
    if (m < 0 || m > 2) {
        snprintf(p, sizeof p, "%s/perf_mode", DATA);
        m = read_int(p, 3);
        /* 3 = auto (default): Maximum while plugged in, Balanced on battery */
        if (m == 3) m = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1 ? 2 : 0;
    }
    if (m < 0 || m > 2) m = 0;
    if (m == applied) return;
    applied = m;
    const char *pol = "/sys/devices/system/cpu/cpufreq/policy0";
    snprintf(p, sizeof p, "%s/scaling_governor", pol);
    write_str(p, m == 2 ? "performance" : "schedutil");
    snprintf(p, sizeof p, "%s/scaling_max_freq", pol);
    write_str(p, m == 1 ? "1008000" : m == 2 ? "1512000" : "1416000");
    snprintf(p, sizeof p, "%s/boost", pol);
    write_str(p, m == 2 ? "1" : "0");
    snprintf(p, sizeof p, "%s/scaling_max_freq", pol);   /* again: boost must be on for 1.5 GHz */
    write_str(p, m == 1 ? "1008000" : m == 2 ? "1512000" : "1416000");
    gpu_perf(m);
    fprintf(stderr, "hwd: performance mode %d\n", m);
}

/* ---- USB-C hub ("dongle") power: DATA/usb_hub_power 0 auto (default): the
   console powers the hub unless a charger is plugged into it, then it charges
   from the hub instead; 1 the hub always has a charger: never power it. The
   kernel does the switching (linux patch 0166, phy-sun4i-usb host_vbus) ---- */
#define HOST_VBUS "/sys/module/phy_sun4i_usb/parameters/host_vbus"
/* what the USB-C port is doing with a hub on it, in the log whenever it
   changes: who powers it, and whether the charging chip sees outside power */
static void usbhub_log(void) {
    static int last = -1;
    int hp = read_int("/sys/module/phy_sun4i_usb/parameters/host_power", 0);
    int in = read_int("/sys/class/power_supply/axp20x-usb/online", 0) == 1;
    int st = hp ? hp * 2 + in : 0;
    if (st == last) return;
    if (st || last > 0)
        fprintf(stderr, "hwd: USB-C hub: %s, outside power %s, %d mV\n",
                hp == 1 ? "powered by the console" : hp == 2 ? "powered by its charger" : hp == 3 ? "not powered" : "gone",
                in ? "seen" : "not seen", read_int("/sys/class/power_supply/axp20x-usb/voltage_now", 0) / 1000);
    last = st;
}

static void usbhub_check(void) {
    static int applied = -1;
    char p[256];
    usbhub_log();
    snprintf(p, sizeof p, "%s/usb_hub_power", DATA);
    int want = read_int(p, 0) == 1 ? 0 : 1;
    if (want == applied || access(HOST_VBUS, W_OK) != 0) return;
    write_str(HOST_VBUS, want ? "1" : "0");
    if (applied >= 0 || !want) fprintf(stderr, "hwd: USB-C hub power: %s\n", want ? "auto" : "the hub has a charger");
    applied = want;
}

/* ---- TV out: when an HDMI cable is connected (and DATA/tv_out isn't 0)
   the built-in screen is switched off so programs draw on the TV; the launcher
   restarts its picture when /run/ember-hdmi changes ---- */
static void hdmi_check(void) {
    static int was = -1;
    char hp[128] = "", dp[128] = "", st[32] = "", p[256];
    glob_t g;
    if (glob("/sys/class/drm/card*-HDMI-A-*/status", 0, NULL, &g) == 0 && g.gl_pathc) snprintf(hp, sizeof hp, "%s", g.gl_pathv[0]);
    globfree(&g);
    if (glob("/sys/class/drm/card*-DSI-*/status", 0, NULL, &g) == 0 && g.gl_pathc) snprintf(dp, sizeof dp, "%s", g.gl_pathv[0]);
    globfree(&g);
    if (!hp[0] || !dp[0]) return;
    FILE *f = fopen(hp, "r");
    if (f) { if (!fgets(st, sizeof st, f)) st[0] = 0; fclose(f); }
    snprintf(p, sizeof p, "%s/tv_out", DATA);
    int on = !strncmp(st, "connected", 9) && read_int(p, 1) != 0;
    if (on == was) return;
    was = on;
    write_str(dp, on ? "off" : "detect");
    if (glob("/sys/class/backlight/*/bl_power", 0, NULL, &g) == 0 && g.gl_pathc) write_str(g.gl_pathv[0], on ? "4" : "0");
    globfree(&g);
    if ((f = fopen("/run/ember-hdmi", "w"))) { fprintf(f, "%d\n", on); fclose(f); }
    /* sound follows the picture (HDMI sound card), for programs started from now on */
    pid_t p1 = fork();
    if (p1 == 0) {
        if (fork() == 0) { execlp("ember-volume", "ember-volume", "route", on ? "tv" : "speaker", (char *)NULL); _exit(127); }
        _exit(0);
    }
    if (p1 > 0) waitpid(p1, NULL, 0);
    fprintf(stderr, "hwd: TV %s\n", on ? "connected: picture on the TV" : "off: picture on the built-in screen");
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
    int power_hold = 0;                      /* seconds, read when the button goes down */
    resumed_at = -10;

    for (;;) {
        reap();
        /* asked to sleep with the battery empty: the console would die asleep
           and lose the game, so save and power off instead */
        if (want_sleep) { want_sleep = 0; if (lowbat_off_pending) power_off_saving("battery empty, sleep asked"); else go_to_sleep(); }
        double t = now();
        if (t >= next_charge) { charge_check(); history_log(); lowbat_check(); perf_check(); hdmi_check(); usbhub_check(); next_charge = t + 3; }
        if (t >= next_rescan && ndevs == 0) { open_devices(); next_rescan = t + 10; }

        fd_set rf;
        FD_ZERO(&rf);
        int mx = -1;
        for (int i = 0; i < ndevs; i++) { FD_SET(devs[i], &rf); if (devs[i] > mx) mx = devs[i]; }
        if (vol_msg_at > 0 && now() >= vol_msg_at) {
            char m[48];
            snprintf(m, sizeof m, vol_msg_value ? "Volume %d%%" : "Muted", vol_msg_value);
            ra_msg(m);
            vol_msg_at = -1;
            vol_msg_last = now();
        }
        if (power_down_at > 0 && power_hold > 0 && now() - power_down_at >= power_hold) {
            power_down_at = -1;
            ra_msg("Saving and turning off...");
            power_off_saving("power button held");
        }
        struct timeval tv = {0, vol_child > 0 || vol_msg_at > 0 || power_down_at > 0 ? 50000 : 500000};
        int n = select(mx + 1, &rf, NULL, NULL, &tv);
        if (n <= 0) continue;
        for (int i = 0; i < ndevs; i++) {
            if (!FD_ISSET(devs[i], &rf)) continue;
            struct input_event ev;
            ssize_t r;
            while ((r = read(devs[i], &ev, sizeof ev)) == (ssize_t)sizeof ev) {
                /* closing the lid (SP models) sleeps, like the power button */
                if (ev.type == EV_SW && ev.code == SW_LID && ev.value == 1 && now() - resumed_at > 1.5) { want_sleep = 1; continue; }
                if (ev.type != EV_KEY) continue;
                if ((ev.code == KEY_VOLUMEUP || ev.code == KEY_VOLUMEDOWN) && ev.value) {
                    if (!m_held()) volume_step(ev.code == KEY_VOLUMEUP ? +1 : -1);   /* M + rocker: brightness, in ember-padd */
                }
                else if (ev.code == KEY_POWER) {
                    if (ev.value == 1) {
                        power_down_at = now();
                        char p[256];
                        snprintf(p, sizeof p, "%s/power_hold", DATA);
                        power_hold = read_int(p, 3);
                        if (power_hold < 0 || power_hold > 30) power_hold = 0;
                    }
                    else if (ev.value == 0 && power_down_at > 0) {
                        double held = now() - power_down_at;
                        power_down_at = -1;
                        if (held < 2.0 && now() - resumed_at > 1.5) {
                            pid_t m = music_launcher();
                            if (m > 0) kill(m, SIGUSR2);    /* the screen off, not sleep */
                            else want_sleep = 1;
                        }
                    }
                }
            }
            if (r < 0 && errno == ENODEV) { open_devices(); break; }
        }
    }
}
