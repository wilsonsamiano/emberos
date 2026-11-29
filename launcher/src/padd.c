/* ember-padd - d-pad filter for the built-in controls.
 *
 * The RG34XX d-pad often registers a second direction when only one is
 * pressed ("false diagonals"). This daemon takes the built-in gamepad for
 * itself (EVIOCGRAB) and re-creates it through uinput with the same name and
 * IDs, so RetroArch's autoconfig still matches it, cleaning up the d-pad on
 * the way. A udev rule hides the real device from RetroArch.
 *
 * Mode, from /run/ember-dpad (set by the launcher per game) or else
 * DATA/dpad_filter:
 *   0 off     - passed through untouched
 *   1 light   - a direction that would turn a held direction into a diagonal
 *               must stay down 50 ms to count, so brief slips are dropped
 *   2 strong  - the same with 120 ms
 *   3 4-way   - never a diagonal: the first direction pressed wins until it
 *               is let go
 *
 * DS touch (/run/ember-touch exists, set by the launcher for DS games): while
 * L2 is held the d-pad moves the stylus cursor and A taps. Those presses go out
 * as extra buttons (BTN_TRIGGER_HAPPY1-5) that RetroArch has bound to the DS
 * core's emulated pointer stick and "Tap Stylus"; L2 itself (lid close) is kept
 * back while touch mode is on.
 *
 * Fast-forward / rewind (/run/ember-ffrw exists, set by the launcher for
 * consoles whose games don't use L2/R2): holding R2 fast-forwards and holding
 * L2 rewinds, through RetroArch's command pipe (/run/ember-ra.cmd); the game
 * doesn't see L2/R2 then.
 *
 * usage: ember-padd [DATA] [device name]
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

static const char *DATA = "/roms/.ember";
static const char *NAME = "H700 Gamepad";
static int in_fd = -1, out_fd = -1;

enum { UP, DOWN, LEFT, RIGHT, NDIR };
static const int DIR_CODE[NDIR] = {BTN_DPAD_UP, BTN_DPAD_DOWN, BTN_DPAD_LEFT, BTN_DPAD_RIGHT};
static int phys[NDIR], out[NDIR];
static double pend[NDIR];          /* when a delayed press started, 0 = none */
static int active = -1;            /* 4-way: the direction being reported */
static int mode;
static int sel_down, start_down;
static int touch_mode, l2_down;         /* DS stylus: L2 held with /run/ember-touch present */
static double next_touch_check;
static int ffrw_mode, ff_on, rw_held;   /* R2 = fast-forward, L2 = rewind */
static double next_rw;
static const int TOUCH_KEY[5] = {BTN_TRIGGER_HAPPY1, BTN_TRIGGER_HAPPY2, BTN_TRIGGER_HAPPY3, BTN_TRIGGER_HAPPY4, BTN_TRIGGER_HAPPY5};
static double combo_since;        /* SELECT + START both held since, 0 = not */

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static int dir_of(int code) {
    for (int d = 0; d < NDIR; d++) if (DIR_CODE[d] == code) return d;
    return -1;
}

static int perpendicular(int a, int b) { return (a < 2) != (b < 2); }

static void emit(int type, int code, int value) {
    struct input_event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.code = code;
    ev.value = value;
    if (write(out_fd, &ev, sizeof ev) < 0) { /* nothing useful to do */ }
}

static void set_out(int d, int v) {
    if (out[d] == v) return;
    out[d] = v;
    emit(EV_KEY, DIR_CODE[d], v);
}

static int read_mode(void) {
    char p[512];
    const char *files[2] = {"/run/ember-dpad", NULL};
    snprintf(p, sizeof p, "%s/dpad_filter", DATA);
    files[1] = p;
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(files[i], "r");
        if (!f) continue;
        int v = 0;
        int ok = fscanf(f, "%d", &v) == 1;
        fclose(f);
        if (ok && v >= 0 && v <= 3) return v;
        if (ok) return 0;
    }
    return 0;
}

/* release everything and start clean (mode changed) */
static void reset_filter(void) {
    for (int d = 0; d < NDIR; d++) {
        pend[d] = 0;
        set_out(d, phys[d]);
    }
    active = -1;
    if (mode == 3) {
        for (int d = 0; d < NDIR; d++) set_out(d, 0);
        for (int d = 0; d < NDIR; d++) if (phys[d]) { active = d; set_out(d, 1); break; }
    }
    emit(EV_SYN, SYN_REPORT, 0);
}

static double hold_time(void) { return mode == 1 ? 0.050 : 0.120; }

static void dpad(int d, int v) {
    phys[d] = v;
    if (mode == 0) { set_out(d, v); return; }
    if (mode == 3) {
        if (v && active < 0) { active = d; set_out(d, 1); }
        else if (!v && d == active) {
            set_out(d, 0);
            active = -1;
            for (int e = 0; e < NDIR; e++) if (phys[e]) { active = e; set_out(e, 1); break; }
        }
        return;
    }
    /* light / strong */
    if (!v) {
        pend[d] = 0;
        set_out(d, 0);
        /* a delayed direction whose partner was let go is now a clean press */
        for (int e = 0; e < NDIR; e++)
            if (pend[e]) {
                int diag = 0;
                for (int f = 0; f < NDIR; f++) if (f != e && out[f] && perpendicular(e, f)) diag = 1;
                if (!diag) { pend[e] = 0; set_out(e, 1); }
            }
        return;
    }
    int makes_diagonal = 0;
    for (int e = 0; e < NDIR; e++) if (e != d && out[e] && perpendicular(d, e)) makes_diagonal = 1;
    if (makes_diagonal) pend[d] = now();
    else set_out(d, 1);
}

/* delayed presses that have been held long enough */
static int tick(void) {
    int sent = 0;
    double t = now();
    for (int d = 0; d < NDIR; d++)
        if (pend[d] && t - pend[d] >= hold_time()) { pend[d] = 0; set_out(d, 1); sent = 1; }
    return sent;
}

static int next_timeout_ms(void) {
    int ms = rw_held ? 8 : sel_down && start_down ? 100 : 500;   /* also how often the mode is re-read */
    double t = now();
    for (int d = 0; d < NDIR; d++)
        if (pend[d]) {
            int left = (int)((pend[d] + hold_time() - t) * 1000) + 1;
            if (left < ms) ms = left < 0 ? 0 : left;
        }
    return ms;
}

/* SELECT + START held for two seconds ends a running port (some PortMaster
   games have no quit option of their own); ember-port writes its pid */
static void port_combo(void) {
    if (!(sel_down && start_down)) { combo_since = 0; return; }
    if (!combo_since) { combo_since = now(); return; }
    if (now() - combo_since < 2.0) return;
    combo_since = 0;
    FILE *f = fopen("/run/ember-port.pid", "r");
    if (!f) return;
    int pid = 0;
    if (fscanf(f, "%d", &pid) != 1) pid = 0;
    fclose(f);
    if (pid <= 1) return;
    fprintf(stderr, "padd: ending port %d\n", pid);
    kill(-pid, SIGTERM);
    kill(pid, SIGTERM);
    usleep(1500 * 1000);
    kill(-pid, SIGKILL);
    kill(pid, SIGKILL);
}

static void ra_cmd(const char *cmd) {
    int fd = open("/run/ember-ra.cmd", O_WRONLY | O_NONBLOCK);
    if (fd < 0) return;
    char line[64];
    int n = snprintf(line, sizeof line, "%s\n", cmd);
    if (write(fd, line, (size_t)n) < 0) { /* RetroArch busy: skip */ }
    close(fd);
}

static int find_device(void) {
    glob_t g;
    int fd = -1;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return -1;
    for (size_t i = 0; i < g.gl_pathc && fd < 0; i++) {
        int f = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (f < 0) continue;
        char name[128] = {0}, phys_s[128] = {0};
        ioctl(f, EVIOCGNAME(sizeof name - 1), name);
        ioctl(f, EVIOCGPHYS(sizeof phys_s - 1), phys_s);
        /* our own uinput copy has no phys */
        if (!strcmp(name, NAME) && phys_s[0]) fd = f;
        else close(f);
    }
    globfree(&g);
    return fd;
}

static int make_uinput(int src) {
    int fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) { perror("padd: /dev/uinput"); return -1; }
    unsigned long keys[KEY_MAX / (8 * sizeof(unsigned long)) + 1];
    memset(keys, 0, sizeof keys);
    ioctl(src, EVIOCGBIT(EV_KEY, sizeof keys), keys);
    ioctl(fd, UI_SET_EVBIT, EV_KEY);
    for (int i = 0; i < 5; i++) ioctl(fd, UI_SET_KEYBIT, TOUCH_KEY[i]);   /* DS stylus (after every real button) */
    for (int k = 0; k <= KEY_MAX; k++)
        if (keys[k / (8 * sizeof(unsigned long))] & (1UL << (k % (8 * sizeof(unsigned long)))))
            ioctl(fd, UI_SET_KEYBIT, k);
    struct uinput_setup us;
    memset(&us, 0, sizeof us);
    ioctl(src, EVIOCGID, &us.id);
    snprintf(us.name, sizeof us.name, "%s", NAME);
    if (ioctl(fd, UI_DEV_SETUP, &us) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        perror("padd: uinput create");
        close(fd);
        return -1;
    }
    return fd;
}

int main(int argc, char **argv) {
    if (argc > 1) DATA = argv[1];
    if (argc > 2) NAME = argv[2];
    setvbuf(stderr, NULL, _IOLBF, 0);

    for (int tries = 0; (in_fd = find_device()) < 0; tries++) {
        if (tries >= 30) { fprintf(stderr, "padd: no \"%s\" found\n", NAME); return 1; }
        sleep(1);
    }
    if ((out_fd = make_uinput(in_fd)) < 0) return 1;
    if (ioctl(in_fd, EVIOCGRAB, 1) < 0) { perror("padd: grab"); return 1; }
    mode = read_mode();
    fprintf(stderr, "padd: filtering \"%s\", mode %d\n", NAME, mode);

    double next_mode = now() + 0.5;
    for (;;) {
        struct pollfd p = {in_fd, POLLIN, 0};
        int r = poll(&p, 1, next_timeout_ms());
        if (r < 0 && errno != EINTR) break;
        int sent = tick();
        if (r > 0) {
            if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) break;
            struct input_event ev;
            ssize_t n;
            while ((n = read(in_fd, &ev, sizeof ev)) == (ssize_t)sizeof ev) {
                int d = ev.type == EV_KEY ? dir_of(ev.code) : -1;
                if (ffrw_mode && ev.type == EV_KEY && (ev.code == BTN_TR2 || ev.code == BTN_TL2)) {
                    if (ev.value != 2) {
                        if (ev.code == BTN_TR2 && (ev.value != 0) != ff_on) { ff_on = ev.value != 0; ra_cmd("FAST_FORWARD"); }
                        if (ev.code == BTN_TL2) { rw_held = ev.value != 0; next_rw = 0; }
                    }
                    continue;                       /* the game doesn't use them */
                }
                if (ev.type == EV_KEY && ev.code == BTN_TL2 && ev.value != 2) {
                    l2_down = ev.value != 0;
                    if (touch_mode) {
                        if (!l2_down) for (int i = 0; i < 5; i++) emit(EV_KEY, TOUCH_KEY[i], 0);
                        sent = 1;
                        continue;                   /* L2 = "touch", not the DS lid */
                    }
                }
                if (touch_mode && l2_down && ev.type == EV_KEY && ev.value != 2 && (d >= 0 || ev.code == BTN_EAST)) {
                    /* d-pad up/down/left/right -> HAPPY1-4, A -> HAPPY5 (tap) */
                    int k = d == UP ? 0 : d == DOWN ? 1 : d == LEFT ? 2 : d == RIGHT ? 3 : 4;
                    emit(EV_KEY, TOUCH_KEY[k], ev.value != 0);
                    if (d >= 0) phys[d] = ev.value != 0;
                    sent = 1;
                    continue;
                }
                if (d >= 0) {
                    if (ev.value != 2) { dpad(d, ev.value != 0); sent = 1; }
                } else if (ev.type == EV_SYN) {
                    emit(EV_SYN, ev.code, ev.value);
                    sent = 0;
                } else {
                    if (ev.type == EV_KEY && ev.code == BTN_SELECT && ev.value != 2) sel_down = ev.value != 0;
                    if (ev.type == EV_KEY && ev.code == BTN_START && ev.value != 2) start_down = ev.value != 0;
                    emit(ev.type, ev.code, ev.value);
                    sent = 1;
                }
            }
            if (n < 0 && errno != EAGAIN && errno != EINTR) break;
        }
        if (sent) emit(EV_SYN, SYN_REPORT, 0);
        port_combo();
        if (rw_held && now() >= next_rw) { ra_cmd("REWIND"); next_rw = now() + 0.008; }   /* rewinds while held */
        if (now() >= next_touch_check) {
            touch_mode = access("/run/ember-touch", F_OK) == 0;
            int f = access("/run/ember-ffrw", F_OK) == 0;
            if (!f && ffrw_mode) { if (ff_on) ra_cmd("FAST_FORWARD"); ff_on = 0; rw_held = 0; }
            ffrw_mode = f;
            next_touch_check = now() + 0.5;
        }
        if (now() >= next_mode) {
            int m = read_mode();
            if (m != mode) { mode = m; reset_filter(); fprintf(stderr, "padd: mode %d\n", mode); }
            next_mode = now() + 0.5;
        }
    }
    fprintf(stderr, "padd: device lost\n");
    ioctl(out_fd, UI_DEV_DESTROY);
    return 1;
}
