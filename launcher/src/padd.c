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
 * Fast-forward speeds: in a game, SELECT + R2 steps through them on every
 * console: 2x, 3x, 4x, 6x, Max, then off, with the speed shown on screen
 * (SET_FAST_FORWARD, an Ember patch to RetroArch). Holding R2 goes at the
 * speed from Settings (/run/ember-ffspeed, 0 = Max, written by the launcher
 * for each game). Each change says the speed or "off" outright: RetroArch's
 * own FAST_FORWARD only toggles, and two toggles close together (R2 pressed
 * a moment before SELECT, or a pad that reports R2 twice) counted as one, so
 * Ember's idea of the speed drifted from the game's.
 *
 * Tate mode (/run/ember-tate, set by the launcher for an upright arcade game
 * played with the device held sideways, see tate.h): 1 = D-pad at the
 * bottom, 2 = at the top. The built-in D-pad turns with the picture, so up is
 * up in the game; other controllers are left as they are. Only while a game
 * runs and Ember's in-game menu isn't open.
 *
 * In-game menu: M tapped in a game opens Ember's own menu (see quick_menu)
 * where the launcher allows it, else RetroArch's. M held for a second on its
 * own opens the game's manual instead, when it has one (/run/ember-manual).
 *
 * Other controllers (Bluetooth/USB): every gamepad that is connected is also
 * read and fed into the same virtual pad, so it plays as player 1 with the
 * built-in controls (hotkeys, button layout and the rest work the same). It is
 * grabbed, so RetroArch and the launcher see it only through the virtual pad.
 * Buttons go by their label, so "A confirms" holds on every pad: an Xbox pad's
 * A (bottom) and a PlayStation pad's Cross act as the built-in A (right), B and
 * Circle as B; the top and left buttons stay where they are. The stick and the
 * hat move the d-pad, analog triggers press L2/R2. With /run/ember-pad-separate
 * present (the launcher, for multiplayer games) they are let go instead and
 * RetroArch gives them players 2, 3, ... The kind of pad pressed last
 * (builtin, xbox, playstation, nintendo, generic) is written to
 * /run/ember-pad-kind for the launcher's on-screen button names.
 *
 * Players (Switch-like): in a game for two or more (/run/ember-pad-separate)
 * each controller plays as its own player, on a virtual pad of its own: the
 * same buttons and name as the built-in pad, product id + 1, + 2, + 3 for
 * players 2-4 (the launcher reserves them in RetroArch by those ids, so the
 * order holds). The order: the built-in first (not on a TV), then the others
 * as they connected; or, after the Controllers screen (/run/ember-pads-join
 * present while it is open), the order they pressed A in (B leaves).
 * /run/ember-pads lists them for the launcher: player|id|name|kind.
 *
 * A TV remote (HDMI-CEC, see ember-cec): its keys arrive as an input device
 * of their own and are played as the built-in pad, always player 1: arrows the
 * d-pad, OK A, Back/Exit B, channel up/down (and fast-forward/rewind) R and L,
 * Play/Pause START, the colour keys red X, green Y, yellow SELECT, blue M,
 * Guide/Info R2, and Stop leaves the game. So that a remote with only arrows,
 * OK and Back works everything, OK and Back act on release, and held for
 * 0.6 s they are "options" (BTN_TRIGGER_HAPPY6: the launcher lists what the
 * screen's other buttons do) and START (menu) instead.
 *
 * Rumble: the virtual pads take force feedback (RetroArch's rumble, from games
 * that have it and from Ember's rumble files for games that don't, see the
 * launcher's rumble_prepare) and pass it on to the controller that player is
 * using: the built-in motor or a Bluetooth/USB pad's, whichever was pressed
 * last.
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
#include <sys/inotify.h>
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
static int touch_mode, l2_down;         /* DS stylus: L2 held with /run/ember-touch present */
static double next_touch_check;
static int ffrw_mode, ff_on, rw_held;   /* R2 = fast-forward, L2 = rewind */
static const int FF_STEPS[] = {2, 3, 4, 6, 0};    /* SELECT + R2, in turn (0 = Max), then off */
#define NFF_STEPS ((int)(sizeof FF_STEPS / sizeof FF_STEPS[0]))
static int ff_step = -1;                /* the SELECT + R2 speed in use, -1 = off */
static int ff_base = 2;                 /* Settings' speed, for holding R2 */
static double ff_cycled_at;             /* the last SELECT + R2 step (one press is one step) */
static unsigned r2_bits;                /* the controllers with R2 down (bit 1 built-in, 2/4/8/16 external) */
static int sel_bits;                    /* SELECT held, by controller */
static double next_rw;
static const int TOUCH_KEY[5] = {BTN_TRIGGER_HAPPY1, BTN_TRIGGER_HAPPY2, BTN_TRIGGER_HAPPY3, BTN_TRIGGER_HAPPY4, BTN_TRIGGER_HAPPY5};
/* M (the menu button, BTN_MODE) as a modifier: M + volume rocker = brightness
   (ember-hwd leaves the volume alone while M is held), M + START = leave the
   game or port. M on its own still opens the menu: it is
   held back and sent when it is let go without having been used with another
   button (pressed, then released a moment later so RetroArch sees it). */
static int m_down, m_used, m_sent, m_bits;
static double m_release_at;       /* tap in flight: release M at this time */
static double m_since;            /* when M went down */
#define MANUAL_HOLD 1.0           /* M held this long alone: the game's manual */
static int rocker_fd = -1;        /* the volume rocker (gpio-keys), read alongside ember-hwd */
static unsigned char swallowed[KEY_MAX + 1];   /* presses kept back: keep their release back too */
static int dirty;                 /* something was sent since the last SYN */
static unsigned long has_key[KEY_MAX / (8 * sizeof(unsigned long)) + 1];   /* keys the built-in pad has */
static unsigned char held[KEY_MAX + 1];   /* per key: bit 0 built-in, bit 1+i external pad i */
static unsigned char extdir[NDIR];        /* d-pad directions held on external pads (same bits) */
static int sent_dir[NDIR];                /* what the virtual pad last reported */
/* the TV remote's OK or Back being held (see remote_hold) */
#define HOLD_S 0.6
static int rh_code, rh_bit, rh_fired;
static double rh_since;

/* K_8BITDO: an 8BitDo pad in its own (D-input) mode. Nintendo labels, but its
   HID buttons come as SOUTH = A (right) and EAST = B (bottom), the other way
   round from the Linux layout; it tells the launcher "nintendo" */
enum { K_BUILTIN, K_XBOX, K_PS, K_NINTENDO, K_GENERIC, K_REMOTE, K_8BITDO };
static const char *KIND_NAME[] = {"builtin", "xbox", "playstation", "nintendo", "generic", "remote", "nintendo"};
static int last_kind = -1;
static int rumble_dirty;              /* who rumbles may have changed: rumble_apply */
static int rumble_next_ms(void);

#define MAXP 4
#define NFX 16                         /* rumble effects a virtual pad holds (RetroArch uses 2) */
/* a controller playing as player 2+ on a virtual pad of its own */
typedef struct {
    int dir[NDIR], dbtn[NDIR], hat[2], stick[2], trig_on[2];
    unsigned char down[KEY_MAX + 1];
    int mdown, player;
} Direct;
static int pfd[MAXP + 1];              /* the virtual pads of players 1-4 (pfd[1] is out_fd) */
static char own_sys[MAXP + 1][32];     /* their sysfs names ("input12"), see node_unsafe */
static unsigned short pad_vid, pad_pid;
static Direct bdir;                    /* the built-in, when it is player 2+ */
static char order[MAXP][64];           /* who is player 1..4, when set on the Controllers screen */
static int norder, order_set, join_mode, join_fresh, on_tv, conn_seq, pads_dirty = 1;

#define MAXEXT 4
typedef struct {
    int fd, kind;
    char path[64];
    char id[64], name[64];             /* who it is (Bluetooth address, or where it is plugged) */
    int seq;                           /* when it connected */
    Direct dr;
    int grabbed;
    int hat[2], stick[2];             /* -1/0/1 on x and y */
    int smin[2], smax[2];             /* left stick ranges, max <= min: none */
    int trig[2], tmin[2], tmax[2];    /* analog L2/R2 axes, -1 = none */
    int trig_on[2];
    int dbtn[NDIR];                   /* d-pad buttons */
    int dir[NDIR];                    /* combined direction state sent */
    int ff, fx_id, fx_s, fx_w;        /* rumble: has a motor; its effect (id + 1) and what it plays */
    int heard;                        /* it has sent a press (said once in the log) */
    int lit;                          /* player lights last set for: player + 1, 0 = not yet */
    double fx_at;                     /* when that was last sent */
} Ext;
static Ext ext[MAXEXT];
static int separate;                 /* /run/ember-pad-separate: externals are players 2+ */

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
    if (type == EV_KEY || type == EV_ABS) dirty = 1;
    struct input_event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.code = code;
    ev.value = value;
    if (write(out_fd, &ev, sizeof ev) < 0) { /* nothing useful to do */ }
}

/* Tate mode: the direction the game gets for a built-in d-pad direction.
   D-pad at the bottom (device turned left): its right points up; at the top
   (turned right): its left points up */
static int tate_rot, tate_file;
static const int TATE_TURN[3][NDIR] = {
    {UP, DOWN, LEFT, RIGHT},
    {LEFT, RIGHT, DOWN, UP},          /* up, down, left, right pressed -> */
    {RIGHT, LEFT, UP, DOWN},
};
static int turn_dir(int d) { return TATE_TURN[tate_rot][d]; }
static int turn_src(int o) {
    for (int d = 0; d < NDIR; d++) if (TATE_TURN[tate_rot][d] == o) return d;
    return o;
}

/* a direction as the virtual pad reports it: the (filtered) built-in d-pad
   or any external pad. d: the direction the game sees */
static void dir_flush(int d) {
    int v = out[turn_src(d)] || extdir[d];
    if (v == sent_dir[d]) return;
    sent_dir[d] = v;
    emit(EV_KEY, DIR_CODE[d], v);
}

static void set_out(int d, int v) {
    if (out[d] == v) return;
    out[d] = v;
    dir_flush(turn_dir(d));
}

/* turning on or off (a game started or ended, Ember's menu opened over it):
   let go of the built-in d-pad first, so no direction stays down */
static void tate_sync(void) {
    int want = tate_file && access("/run/ember-qmenu-open", F_OK) != 0 ? tate_file : 0;
    if (want == tate_rot) return;
    for (int d = 0; d < NDIR; d++) { pend[d] = 0; phys[d] = 0; set_out(d, 0); }
    active = -1;
    tate_rot = want;
    emit(EV_SYN, SYN_REPORT, 0);
    fprintf(stderr, "padd: tate %d\n", tate_rot);
}

static int has(const unsigned long *bits, int k) {
    return (bits[k / (8 * sizeof(unsigned long))] >> (k % (8 * sizeof(unsigned long)))) & 1;
}

/* a button from one source (bit): sent when the first source presses it and
   when the last one lets go */
static void press(int code, int bit, int v) {
    if (code < 0 || code > KEY_MAX || !has(has_key, code)) return;
    int was = held[code] != 0;
    if (v) held[code] |= bit; else held[code] &= ~bit;
    if ((held[code] != 0) != was) emit(EV_KEY, code, held[code] != 0);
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

static int kill_pid;               /* a port told to end: killed at kill_at if still there */
static double kill_at;
static int next_timeout_ms(void) {
    int ms = rw_held ? 8 : m_release_at ? 20 : 500;   /* also how often the mode is re-read */
    double t = now();
    if (m_down && !m_used && !m_sent) {
        int left = (int)((m_since + MANUAL_HOLD - t) * 1000) + 1;
        if (left > 0 && left < ms) ms = left;
    }
    if (rh_code && !rh_fired) {
        int left = (int)((rh_since + HOLD_S - t) * 1000) + 1;
        if (left < ms) ms = left < 0 ? 0 : left;
    }
    for (int d = 0; d < NDIR; d++)
        if (pend[d]) {
            int left = (int)((pend[d] + hold_time() - t) * 1000) + 1;
            if (left < ms) ms = left < 0 ? 0 : left;
        }
    int rl = rumble_next_ms();
    if (rl < ms) ms = rl;
    if (kill_pid) {
        int left = (int)((kill_at - t) * 1000) + 1;
        if (left < ms) ms = left < 0 ? 0 : left;
    }
    return ms;
}

/* M + START ends a running port or stream (some PortMaster games have no
   quit option of their own); ember-port writes its pid */
static void rumble_stop_all(void);
static void end_port(void) {
    rumble_stop_all();
    FILE *f = fopen("/run/ember-port.pid", "r");
    if (!f) { fprintf(stderr, "padd: no port running\n"); return; }
    int pid = 0;
    if (fscanf(f, "%d", &pid) != 1) pid = 0;
    fclose(f);
    if (pid <= 1) { fprintf(stderr, "padd: no port to end\n"); return; }
    fprintf(stderr, "padd: ending port %d\n", pid);
    kill(-pid, SIGTERM);
    kill(pid, SIGTERM);
    kill_pid = pid;                     /* not waited for here: we keep serving the pads meanwhile */
    kill_at = now() + 1.5;
}

static void kill_tick(void) {
    if (!kill_pid || now() < kill_at) return;
    kill(-kill_pid, SIGKILL);
    kill(kill_pid, SIGKILL);
    kill_pid = 0;
}

/* in a RetroArch game: its command pipe is open at the other end. The pipe
   itself stays in /run after a game ends (ember-run execs RetroArch), so
   "it exists" isn't enough: opening it without blocking only works while
   RetroArch is reading it */
static int in_game(void) {
    int fd = open("/run/ember-ra.cmd", O_WRONLY | O_NONBLOCK);
    if (fd < 0) return 0;
    close(fd);
    return 1;
}

static void ra_cmd(const char *cmd) {
    int fd = open("/run/ember-ra.cmd", O_WRONLY | O_NONBLOCK);
    if (fd < 0) return;
    char line[64];
    int n = snprintf(line, sizeof line, "%s\n", cmd);
    if (write(fd, line, (size_t)n) < 0) { /* RetroArch busy: skip */ }
    close(fd);
}

/* fast-forward on at a speed (0 = Max), or off (-1) */
static void ff_set(int sp) {
    char m[48];
    if (sp < 0) snprintf(m, sizeof m, "SET_FAST_FORWARD OFF");
    else snprintf(m, sizeof m, "SET_FAST_FORWARD %d", sp);
    ra_cmd(m);
}
/* SELECT + R2: the next fast-forward speed, or off after Max */
static void ff_cycle(void) {
    ff_on = 0;                                             /* R2 held as well: the steps take over */
    ff_step = ff_step + 1 >= NFF_STEPS ? -1 : ff_step + 1;
    if (ff_step < 0) {
        ff_set(-1);
        ra_cmd("SHOW_MSG Fast-forward off");
        return;
    }
    int sp = FF_STEPS[ff_step];
    ff_set(sp);
    char m[48];
    if (sp) snprintf(m, sizeof m, "SHOW_MSG Fast-forward %dx", sp);
    else snprintf(m, sizeof m, "SHOW_MSG Fast-forward max");
    ra_cmd(m);
}

/* A /dev/input node that must not be opened from here: one of our own virtual
   pads, or any other virtual (uinput, no phys) device with force feedback.
   While a game uploads a rumble effect to such a pad (EVIOCSFF, every frame
   in Apotris), the kernel holds that node's lock until the pad's owner
   answers the upload, and for our own pads the owner is us: opening the node,
   any ioctl on it, even closing it would wait for that lock, so we never
   answered, the game froze and the buttons went dead (we were stuck), with
   the motor left running, until uinput gave up 30 s later. Decided from
   sysfs, without opening anything. */
static int node_unsafe(const char *path) {
    const char *ev = strrchr(path, '/');
    ev = ev ? ev + 1 : path;
    char p[160], link[256];
    snprintf(p, sizeof p, "/sys/class/input/%s/device", ev);
    ssize_t n = readlink(p, link, sizeof link - 1);
    if (n > 0) {
        link[n] = 0;
        const char *b = strrchr(link, '/');
        b = b ? b + 1 : link;
        for (int k = 1; k <= MAXP; k++)
            if (own_sys[k][0] && !strcmp(own_sys[k], b)) return 1;
    }
    char phys[128] = {0}, ff[256] = {0};
    snprintf(p, sizeof p, "/sys/class/input/%s/device/phys", ev);
    FILE *f = fopen(p, "r");
    if (f) { if (!fgets(phys, sizeof phys, f)) phys[0] = 0; fclose(f); }
    snprintf(p, sizeof p, "/sys/class/input/%s/device/capabilities/ff", ev);
    f = fopen(p, "r");
    if (f) { if (!fgets(ff, sizeof ff, f)) ff[0] = 0; fclose(f); }
    int has_phys = phys[0] && phys[0] != '\n';
    int has_ff = ff[0] && strspn(ff, "0 \n") != strlen(ff);
    return !has_phys && has_ff;
}

static int find_device(void) {
    glob_t g;
    int fd = -1;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return -1;
    for (size_t i = 0; i < g.gl_pathc && fd < 0; i++) {
        if (node_unsafe(g.gl_pathv[i])) continue;
        int f = open(g.gl_pathv[i], O_RDWR | O_NONBLOCK | O_CLOEXEC);      /* write: rumble */
        if (f < 0) f = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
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

static int make_uinput(int src, int k) {
    int fd = open("/dev/uinput", O_RDWR | O_NONBLOCK | O_CLOEXEC);   /* read: rumble requests */
    if (fd < 0) { perror("padd: /dev/uinput"); return -1; }
    unsigned long keys[KEY_MAX / (8 * sizeof(unsigned long)) + 1];
    memset(keys, 0, sizeof keys);
    ioctl(src, EVIOCGBIT(EV_KEY, sizeof keys), keys);
    memcpy(has_key, keys, sizeof has_key);
    ioctl(fd, UI_SET_EVBIT, EV_KEY);
    /* analog sticks (RG35XX H, RG34XX-SP, RG40XX, RG CubeXX...): the same axes, ranges and all */
    unsigned long absb[ABS_MAX / (8 * sizeof(unsigned long)) + 1];
    memset(absb, 0, sizeof absb);
    ioctl(src, EVIOCGBIT(EV_ABS, sizeof absb), absb);
    int any_abs = 0;
    for (int a = 0; a <= ABS_MAX; a++) {
        if (!(absb[a / (8 * sizeof(unsigned long))] >> (a % (8 * sizeof(unsigned long))) & 1)) continue;
        struct uinput_abs_setup as;
        memset(&as, 0, sizeof as);
        as.code = (unsigned short)a;
        if (ioctl(src, EVIOCGABS(a), &as.absinfo) < 0) continue;
        if (!any_abs) { ioctl(fd, UI_SET_EVBIT, EV_ABS); any_abs = 1; }
        ioctl(fd, UI_SET_ABSBIT, a);
        ioctl(fd, UI_ABS_SETUP, &as);
    }
    for (int i = 0; i < 5; i++) ioctl(fd, UI_SET_KEYBIT, TOUCH_KEY[i]);   /* DS stylus (after every real button) */
    ioctl(fd, UI_SET_KEYBIT, BTN_TRIGGER_HAPPY6);                          /* a TV remote's OK held: options */
    ioctl(fd, UI_SET_EVBIT, EV_FF);                                        /* rumble, passed on (see rumble_apply) */
    ioctl(fd, UI_SET_FFBIT, FF_RUMBLE);
    ioctl(fd, UI_SET_FFBIT, FF_GAIN);
    for (int k = 0; k <= KEY_MAX; k++)
        if (keys[k / (8 * sizeof(unsigned long))] & (1UL << (k % (8 * sizeof(unsigned long)))))
            ioctl(fd, UI_SET_KEYBIT, k);
    struct uinput_setup us;
    memset(&us, 0, sizeof us);
    ioctl(src, EVIOCGID, &us.id);
    if (!k) { pad_vid = us.id.vendor; pad_pid = us.id.product; }
    us.id.product = (unsigned short)(pad_pid + k);    /* players 2-4: their own id, for RetroArch */
    snprintf(us.name, sizeof us.name, "%s", NAME);
    us.ff_effects_max = NFX;
    if (ioctl(fd, UI_DEV_SETUP, &us) < 0 || ioctl(fd, UI_DEV_CREATE) < 0) {
        perror("padd: uinput create");
        close(fd);
        return -1;
    }
    if (ioctl(fd, UI_GET_SYSNAME(sizeof own_sys[0]), own_sys[k + 1]) < 0) own_sys[k + 1][0] = 0;
    own_sys[k + 1][sizeof own_sys[0] - 1] = 0;
    return fd;
}

/* ---- M + volume rocker: brightness, the launcher's mapping (pct^2 from the
   dimmest visible level), saved for the launcher and the next start ---- */
static int read_file_int(const char *p, int def) {
    FILE *f = fopen(p, "r");
    if (!f) return def;
    int v = def;
    if (fscanf(f, "%d", &v) != 1) v = def;
    fclose(f);
    return v;
}

static void write_file_int(const char *p, int v) {
    FILE *f = fopen(p, "w");
    if (!f) return;
    fprintf(f, "%d\n", v);
    fclose(f);
}

static void bright_step(int d) {
    glob_t g;
    if (glob("/sys/class/backlight/*", 0, NULL, &g) != 0 || !g.gl_pathc) { globfree(&g); return; }
    char dir[256], p[512];
    snprintf(dir, sizeof dir, "%s", g.gl_pathv[0]);
    globfree(&g);
    snprintf(p, sizeof p, "%s/max_brightness", dir);
    int max = read_file_int(p, 0);
    if (max <= 0) return;
    if (access("/run/ember-hdmi", F_OK) == 0 && read_file_int("/run/ember-hdmi", 0) == 1) return;   /* screen off: on the TV */
    int lo = max / 100 > 1 ? max / 100 : 1;
    snprintf(p, sizeof p, "%s/brightness_pct", DATA);
    int pct = read_file_int(p, 60);
    if (pct < 1 || pct > 100) pct = 60;
    pct = d > 0 ? (pct / 5 + 1) * 5 : ((pct + 4) / 5 - 1) * 5;
    if (pct < 5) pct = 5;
    if (pct > 100) pct = 100;
    int raw = lo + (int)((long)(max - lo) * pct * pct / 10000);
    char bp[300];
    snprintf(bp, sizeof bp, "%s/brightness", dir);
    write_file_int(bp, raw);
    snprintf(p, sizeof p, "%s/brightness", DATA);              /* restored at boot */
    write_file_int(p, raw);
    snprintf(p, sizeof p, "%s/brightness_pct", DATA);
    write_file_int(p, pct);
    char m[40];
    snprintf(m, sizeof m, "SHOW_MSG Brightness %d%%", pct);    /* in a game; the launcher shows its own */
    ra_cmd(m);
}

/* M + START: back to Ember OS from a game (RetroArch saves its resume point
   on the way out) or a port / stream */
static void end_port(void);
static void leave_game(void) {
    if (in_game()) {
        fprintf(stderr, "padd: M + START: leaving the game\n");
        rumble_stop_all();
        ra_cmd("QUIT");
    } else end_port();
}

/* M tapped in a game: the in-game menu the launcher picked for it
   (/run/ember-qmenu): 2 RetroArch's Quick Menu over the paused game (Ember's
   QUICK_MENU command, which also closes it again); 1 Ember's own menu:
   RetroArch is told to close, which saves the resume point and its picture,
   and the launcher, seeing /run/ember-qmenu-open, opens its menu over that
   picture. Returns 0 (M goes to RetroArch: its whole menu) otherwise. */
static int quick_menu(void) {
    int mode = read_file_int("/run/ember-qmenu", 0);
    if (!mode || !in_game()) return 0;
    if (mode == 2) {
        ra_cmd("QUICK_MENU");
        return 1;
    }
    int fd = open("/run/ember-qmenu-open", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return 0;
    close(fd);
    fprintf(stderr, "padd: M: Ember's in-game menu\n");
    rumble_stop_all();
    ra_cmd("QUIT");
    return 1;
}

/* M held alone in a game: the game's manual (and map), when the launcher said
   it has one (/run/ember-manual). As for Ember's menu, RetroArch is told to
   close (the resume point is saved) and the launcher, finding "manual" in
   /run/ember-qmenu-open, shows the manual; B goes back into the game. */
static int manual_open(void) {
    if (!in_game() || access("/run/ember-manual", F_OK) != 0) return 0;
    int fd = open("/run/ember-qmenu-open", O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) return 0;
    if (write(fd, "manual\n", 7) != 7) { /* the menu opens instead: fine */ }
    close(fd);
    fprintf(stderr, "padd: M held: the game's manual\n");
    rumble_stop_all();
    ra_cmd("QUIT");
    return 1;
}

/* M + START held 3 s with no game or port running: the launcher is restarted
   (init starts it again), for when it hangs. Like Knulli's soft reset. */
static double restart_at;
/* The handheld is a computer's controller (ember-gamepad): its own way out is
   M + B; this one doesn't need ember-gamepadd to answer. */
#define GAMEPAD_PID "/run/ember-gamepad.pid"
static void restart_launcher(void) {
    if (access(GAMEPAD_PID, F_OK) == 0) {
        fprintf(stderr, "padd: M + START held: ending the PC controller mode\n");
        pid_t g = fork();
        if (g == 0) { execlp("ember-gamepad", "ember-gamepad", "stop", (char *)NULL); _exit(127); }
        return;
    }
    fprintf(stderr, "padd: M + START held: restarting the launcher\n");
    pid_t p = fork();
    if (p == 0) { execlp("killall", "killall", "ember", (char *)NULL); _exit(127); }
}

/* M as a modifier; returns 1 when the event was used up here */
static int m_key(int bit, int code, int v) {
    if (code == BTN_MODE) {
        if (v) {
            if (!m_down) { m_down = 1; m_used = 0; m_sent = 0; m_since = now(); }
            m_bits |= bit;
            /* a computer's controller: M + B ends that, and B may well land
               first, so M can't wait here for a button that is already down */
            if (!m_sent && held[BTN_SOUTH] && access(GAMEPAD_PID, F_OK) == 0) { m_used = 1; press(BTN_MODE, 1, 1); m_sent = 1; }
            return 1;
        }
        m_bits &= ~bit;
        if (m_bits) return 1;
        m_down = 0;
        restart_at = 0;
        if (m_sent) press(BTN_MODE, 1, 0);
        else if (!m_used && !quick_menu()) { press(BTN_MODE, 1, 1); m_release_at = now() + 0.08; }   /* a tap */
        return 1;
    }
    if (code < 0 || code > KEY_MAX) return 0;
    if (!v && swallowed[code]) {
        swallowed[code] = 0;
        if (code == BTN_START) restart_at = 0;
        return 1;
    }
    if (!m_down || !v) return 0;
    m_used = 1;
    if (code == BTN_START) {
        swallowed[code] = 1;
        restart_at = !in_game() && access("/run/ember-port.pid", F_OK) != 0 ? now() + 3 : 0;
        leave_game();
        return 1;
    }
    /* another button with M: M + that button, as before */
    if (!m_sent) { press(BTN_MODE, 1, 1); m_sent = 1; }
    return 0;
}

/* timers: a tap's release */
static void m_tick(void) {
    if (restart_at && now() >= restart_at) { restart_at = 0; restart_launcher(); }
    if (m_release_at && now() >= m_release_at) { m_release_at = 0; press(BTN_MODE, 1, 0); }
    if (m_down && !m_used && !m_sent && now() - m_since >= MANUAL_HOLD && manual_open()) m_used = 1;
}

/* the volume rocker: not grabbed (ember-hwd sets the volume from it), only
   watched for M + rocker = brightness. Held, the kernel repeats it (ember-hwd
   sets 0.4 s, then every 90 ms), and each repeat is another step. */
static void rocker_open(void) {
    if (rocker_fd >= 0) return;
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc && rocker_fd < 0; i++) {
        int fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long keys[KEY_MAX / (8 * sizeof(unsigned long)) + 1] = {0};
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
#define RK(k) (keys[(k) / (8 * sizeof(unsigned long))] & (1UL << ((k) % (8 * sizeof(unsigned long)))))
        char name[64] = "";
        ioctl(fd, EVIOCGNAME(sizeof name), name);
        /* the rocker's own keys: not the TV remote's (dw_hdmi CEC has them too) */
        if (RK(KEY_VOLUMEUP) && !RK(BTN_SOUTH) && !RK(BTN_GAMEPAD) && !strncmp(name, "gpio-keys", 9)) rocker_fd = fd;
        else close(fd);
#undef RK
    }
    globfree(&g);
}

static void rocker_event(const struct input_event *ev) {
    if (ev->type != EV_KEY || !ev->value || !m_down) return;
    if (ev->code != KEY_VOLUMEUP && ev->code != KEY_VOLUMEDOWN) return;
    m_used = 1;                       /* M is not a tap now: no menu on its release */
    bright_step(ev->code == KEY_VOLUMEUP ? 1 : -1);
}

/* one key press or release, in the built-in pad's codes, from a source
   (bit 1 = built-in, 2/4/8/16 = external pads) */
static int last_bit = 1;          /* the controller pressed last (rumble goes there) */
static void key_in(int bit, int code, int v) {
    if (code == BTN_TR2) {
        /* one press, one step: a pad that reports R2 twice (button and
           trigger) or a press already seen from that controller is not
           another one */
        if (!v == !(r2_bits & (unsigned)bit)) return;
        if (v) r2_bits |= (unsigned)bit; else r2_bits &= ~(unsigned)bit;
    }
    if (v && bit != last_bit) { last_bit = bit; rumble_dirty = 1; }
    if (m_key(bit, code, v)) return;
    int d = dir_of(code);
    if (code == BTN_SELECT) { if (v) sel_bits |= bit; else sel_bits &= ~bit; }
    if (code == BTN_TR2 && v && sel_bits && in_game()) {
        swallowed[code] = 1;                     /* (its release too: m_key) */
        /* a trigger that bounces is still one step */
        if (now() - ff_cycled_at > 0.15) ff_cycle();
        ff_cycled_at = now();
        return;
    }
    if (ffrw_mode && (code == BTN_TR2 || code == BTN_TL2)) {
        if (code == BTN_TR2 && ff_step >= 0) return;   /* on with SELECT + R2: that turns it off */
        if (code == BTN_TR2 && v != ff_on) { ff_on = v; ff_set(v ? ff_base : -1); }
        if (code == BTN_TL2) { rw_held = v; next_rw = 0; }
        return;                                  /* the game doesn't use them */
    }
    if (code == BTN_TL2) {
        l2_down = v;
        if (touch_mode) {
            if (!l2_down) for (int i = 0; i < 5; i++) emit(EV_KEY, TOUCH_KEY[i], 0);
            return;                              /* L2 = "touch", not the DS lid */
        }
    }
    if (touch_mode && l2_down && (d >= 0 || code == BTN_EAST)) {
        /* d-pad up/down/left/right -> HAPPY1-4, A -> HAPPY5 (tap) */
        int k = d == UP ? 0 : d == DOWN ? 1 : d == LEFT ? 2 : d == RIGHT ? 3 : 4;
        emit(EV_KEY, TOUCH_KEY[k], v);
        if (d >= 0 && bit == 1) phys[d] = v;
        return;
    }
    if (d >= 0) {
        if (bit == 1) { tate_sync(); dpad(d, v); }
        else {
            if (v) extdir[d] |= bit; else extdir[d] &= ~bit;
            dir_flush(d);
        }
        return;
    }
    press(code, bit, v);
}

static void note_kind(int kind) {
    if (kind == last_kind) return;
    last_kind = kind;
    FILE *f = fopen("/run/ember-pad-kind.tmp", "w");
    if (!f) return;
    fprintf(f, "%s\n", KIND_NAME[kind]);
    fclose(f);
    rename("/run/ember-pad-kind.tmp", "/run/ember-pad-kind");
}

/* ---------- external controllers ---------- */

/* the kernel driver behind /dev/input/eventN ("xpad", "hid-generic"...) */
static void pad_driver(const char *path, char *out, size_t n) {
    char link[256], target[256];
    const char *ev = strrchr(path, '/');
    out[0] = 0;
    snprintf(link, sizeof link, "/sys/class/input/%s/device/device/driver", ev ? ev + 1 : path);
    ssize_t r = readlink(link, target, sizeof target - 1);
    if (r <= 0) return;
    target[r] = 0;
    const char *b = strrchr(target, '/');
    snprintf(out, n, "%s", b ? b + 1 : target);
}

static int pad_kind(int fd, const char *path) {
    struct input_id id;
    char name[128] = {0};
    memset(&id, 0, sizeof id);
    ioctl(fd, EVIOCGID, &id);
    ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
    for (char *c = name; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
    /* the xpad driver reads Xbox pads only, whoever made them and whatever they
       are called ("Afterglow Prismatic Wired Controller" and most other wired
       ones don't say Xbox): the driver says it, not the name */
    char drv[256];
    pad_driver(path, drv, sizeof drv);
    if (!strcmp(drv, "xpad")) return K_XBOX;
    /* 8BitDo (vendor 2dc8; older pads 3820 and 2810) in D-input mode, read by
       the generic HID driver. In X-input mode (xpad) they are Xbox pads, in
       Switch mode they say they are a Pro Controller. Their Sega, N64,
       NEOGEO, GameCube and P30 pads are laid out differently: generic */
    if ((id.vendor == 0x2dc8 || id.vendor == 0x3820 || id.vendor == 0x2810 || !strncmp(name, "8bitdo", 6)) &&
        !strstr(name, "m30") && !strstr(name, " 64") && !strstr(name, "n64") && !strstr(name, "neogeo") &&
        !strstr(name, "gamecube") && !strstr(name, "p30")) {
        if (drv[0] && strncmp(drv, "hid-", 4) && strcmp(drv, "hid")) return K_GENERIC;   /* another driver: leave as is */
        if (id.vendor != 0x045e && id.vendor != 0x057e) return K_8BITDO;
    }
    if (id.vendor == 0x045e || strstr(name, "xbox") || strstr(name, "x-box") || strstr(name, "xinput")) return K_XBOX;
    if (id.vendor == 0x054c || strstr(name, "dualsense") || strstr(name, "dualshock") || strstr(name, "playstation") ||
        !strcmp(name, "wireless controller")) return K_PS;
    if (id.vendor == 0x057e || strstr(name, "pro controller") || strstr(name, "joy-con") || strstr(name, "nintendo")) return K_NINTENDO;
    return K_GENERIC;
}

/* an external pad's button in the built-in pad's codes (-1: not used) */
static int map_key(int kind, int code) {
    int swap_ab = kind == K_XBOX || kind == K_PS || kind == K_8BITDO;   /* A/Cross is at the bottom; 8BitDo: see K_8BITDO */
    switch (code) {
    case BTN_SOUTH: return swap_ab ? BTN_EAST : BTN_SOUTH;
    case BTN_EAST: return swap_ab ? BTN_SOUTH : BTN_EAST;
    /* Xbox drivers report X (left) as BTN_X = BTN_NORTH and Y (top) as BTN_WEST */
    case BTN_NORTH: return kind == K_XBOX ? BTN_WEST : BTN_NORTH;
    case BTN_WEST: return kind == K_XBOX ? BTN_NORTH : BTN_WEST;
    case BTN_TL: case BTN_TR: case BTN_TL2: case BTN_TR2: case BTN_SELECT: case BTN_START:
    case BTN_MODE: case BTN_THUMBL: case BTN_THUMBR:
    case BTN_DPAD_UP: case BTN_DPAD_DOWN: case BTN_DPAD_LEFT: case BTN_DPAD_RIGHT:
        return code;
    case KEY_BACK: return BTN_SELECT;               /* some Xbox firmware: View */
    case KEY_HOMEPAGE: return BTN_MODE;             /* and the Xbox button */
    case KEY_MENU: return BTN_START;                /* and Menu (≡) over Bluetooth, on newer firmware */
    /* generic USB/Bluetooth joysticks number their buttons instead */
    case BTN_TRIGGER: return BTN_WEST;
    case BTN_THUMB: return BTN_EAST;
    case BTN_THUMB2: return BTN_SOUTH;
    case BTN_TOP: return BTN_NORTH;
    case BTN_TOP2: return BTN_TL;
    case BTN_PINKIE: return BTN_TR;
    case BTN_BASE: return BTN_TL2;
    case BTN_BASE2: return BTN_TR2;
    case BTN_BASE3: return BTN_SELECT;
    case BTN_BASE4: return BTN_START;
    case BTN_BASE5: return BTN_THUMBL;
    case BTN_BASE6: return BTN_THUMBR;
    default: return -1;
    }
}

/* the remote's OK or Back being held: A/B on a short press, X/START held */
#define OPTS_KEY BTN_TRIGGER_HAPPY6
static int rh_long(int code) { return code == BTN_EAST ? OPTS_KEY : BTN_START; }
static void rh_send(int bit, int code, int v) {
    if (code == OPTS_KEY) emit(EV_KEY, OPTS_KEY, v);     /* not one of the built-in pad's buttons */
    else key_in(bit, code, v);
}
static void key_in(int bit, int code, int v);
static void remote_tick(void) {
    if (!rh_code || rh_fired || now() - rh_since < HOLD_S) return;
    rh_fired = 1;
    rh_send(rh_bit, rh_long(rh_code), 1);
}
static void remote_hold(int bit, int code, int v) {
    if (v) {
        if (rh_code) return;
        rh_code = code; rh_bit = bit; rh_fired = 0; rh_since = now();
        return;
    }
    if (code != rh_code) return;
    if (rh_fired) rh_send(bit, rh_long(code), 0);
    else {                                      /* a short press: A or B, pressed and let go */
        key_in(bit, code, 1);
        emit(EV_SYN, SYN_REPORT, 0);
        key_in(bit, code, 0);
    }
    rh_code = 0;
}

/* a TV remote's key in the built-in pad's codes (-1: not used) */
static int map_remote(int code) {
    switch (code) {
    case KEY_UP: return BTN_DPAD_UP;
    case KEY_DOWN: return BTN_DPAD_DOWN;
    case KEY_LEFT: return BTN_DPAD_LEFT;
    case KEY_RIGHT: return BTN_DPAD_RIGHT;
    case KEY_OK: case KEY_SELECT: case KEY_ENTER: return BTN_EAST;              /* A */
    case KEY_EXIT: case KEY_BACK: case KEY_ESC: return BTN_SOUTH;               /* B */
    case KEY_CHANNELUP: case KEY_FASTFORWARD: case KEY_NEXTSONG: case KEY_PAGEUP: return BTN_TR;
    case KEY_CHANNELDOWN: case KEY_REWIND: case KEY_PREVIOUSSONG: case KEY_PAGEDOWN: return BTN_TL;
    case KEY_PLAY: case KEY_PAUSE: case KEY_PLAYPAUSE: case KEY_ROOT_MENU: case KEY_SETUP: return BTN_START;
    case KEY_RED: case KEY_CONTEXT_MENU: case KEY_OPTION: return BTN_NORTH;     /* X */
    case KEY_GREEN: return BTN_WEST;                                            /* Y */
    case KEY_YELLOW: return BTN_SELECT;
    case KEY_BLUE: case KEY_MENU: return BTN_MODE;                              /* M */
    case KEY_EPG: case KEY_INFO: return BTN_TR2;                                /* R2: search */
    default: return -1;
    }
}

static void ext_dirs(int i) {
    Ext *e = &ext[i];
    int want[NDIR];
    want[UP] = e->dbtn[UP] || e->hat[1] < 0 || e->stick[1] < 0;
    want[DOWN] = e->dbtn[DOWN] || e->hat[1] > 0 || e->stick[1] > 0;
    want[LEFT] = e->dbtn[LEFT] || e->hat[0] < 0 || e->stick[0] < 0;
    want[RIGHT] = e->dbtn[RIGHT] || e->hat[0] > 0 || e->stick[0] > 0;
    for (int d = 0; d < NDIR; d++)
        if (want[d] != e->dir[d]) { e->dir[d] = want[d]; key_in(2 << i, DIR_CODE[d], want[d]); }
}

/* let go of everything an external pad holds */
static void ext_release(int i) {
    Ext *e = &ext[i];
    int bit = 2 << i;
    for (int k = 0; k <= KEY_MAX; k++) if (held[k] & bit) key_in(bit, k, 0);
    r2_bits &= ~(unsigned)bit;            /* (an R2 that went to fast-forward isn't in held) */
    swallowed[BTN_TR2] = 0;
    memset(e->hat, 0, sizeof e->hat);
    memset(e->stick, 0, sizeof e->stick);
    memset(e->dbtn, 0, sizeof e->dbtn);
    memset(e->trig_on, 0, sizeof e->trig_on);
    ext_dirs(i);
}

static void direct_release(Direct *d);
static void players_changed(void);
static void ext_close(int i) {
    ext_release(i);
    direct_release(&ext[i].dr);
    for (int k = 0; k < norder; k++)
        if (!strcmp(order[k], ext[i].id)) {
            memmove(order[k], order[k + 1], (size_t)(norder - k - 1) * sizeof order[0]);
            if (--norder == 0) order_set = 0;
            break;
        }
    pads_dirty = 1;
    if (last_kind == ext[i].kind) note_kind(K_BUILTIN);
    fprintf(stderr, "padd: %s gone\n", ext[i].path);
    close(ext[i].fd);
    ext[i].fd = -1;
    rumble_dirty = 1;
}

static void ext_grab(int i, int on) {
    Ext *e = &ext[i];
    if (e->grabbed == on) return;
    if (!on) ext_release(i);
    if (ioctl(e->fd, EVIOCGRAB, on ? 1 : 0) == 0 || !on) e->grabbed = on;
}

static int abs_range(int fd, int code, int *mn, int *mx) {
    struct input_absinfo ai;
    if (ioctl(fd, EVIOCGABS(code), &ai) < 0) return 0;
    *mn = ai.minimum;
    *mx = ai.maximum;
    return ai.maximum > ai.minimum;
}

/* ---------- players (see the top): who plays as whom in a game for two or
   more, and their own virtual pads for players 2-4 ---------- */
/* ---- stick calibration (Settings > Controls > Calibrate sticks) ----
   DATA/stick-cal.txt, "axis centre min max" per line in the stick's own
   units, written by the launcher's calibration screen. Each half of an axis
   is stretched so the stick's real centre and edges land on the middle and
   ends of the range it reports, with a small dead zone round the centre (worn
   or off-centre sticks drift, and some never reach the edge). While the
   screen runs (/run/ember-stickcal) the sticks pass through as they are. */
static struct { int on, centre, min, max, lo, hi; } cal[ABS_RY + 1];
static double cal_next;
static time_t cal_mtime = -1;
static int cal_raw;                     /* the calibration screen is open */
static void cal_load(void) {
    double t = now();
    if (t < cal_next) return;
    cal_next = t + 0.5;
    cal_raw = access("/run/ember-stickcal", F_OK) == 0;
    char p[256];
    snprintf(p, sizeof p, "%s/stick-cal.txt", DATA);
    struct stat st;
    time_t m = stat(p, &st) == 0 ? st.st_mtime : 0;
    if (m == cal_mtime) return;
    cal_mtime = m;
    for (int a = 0; a <= ABS_RY; a++) cal[a].on = 0;
    FILE *f = m ? fopen(p, "r") : NULL;
    int a, c, lo, hi;
    while (f && fscanf(f, "%d %d %d %d", &a, &c, &lo, &hi) == 4) {
        struct input_absinfo ai;
        if (a < 0 || a > ABS_RY || !(lo < c && c < hi) || in_fd < 0 || ioctl(in_fd, EVIOCGABS(a), &ai) < 0 || ai.maximum <= ai.minimum) continue;
        cal[a].on = 1; cal[a].centre = c; cal[a].min = lo; cal[a].max = hi; cal[a].lo = ai.minimum; cal[a].hi = ai.maximum;
    }
    if (f) fclose(f);
}
static int cal_apply(int code, int v) {
    if (code < 0 || code > ABS_RY) return v;
    cal_load();
    if (cal_raw || !cal[code].on) return v;
    double mid = (cal[code].lo + cal[code].hi) / 2.0, half = (cal[code].hi - cal[code].lo) / 2.0;
    double x = v < cal[code].centre ? -(double)(cal[code].centre - v) / (cal[code].centre - cal[code].min)
                                    : (double)(v - cal[code].centre) / (cal[code].max - cal[code].centre);
    if (x > 1) x = 1;
    if (x < -1) x = -1;
    if (x > -0.06 && x < 0.06) x = 0;                          /* dead zone */
    else x = x > 0 ? (x - 0.06) / 0.94 : (x + 0.06) / 0.94;
    return (int)(mid + x * half + (x >= 0 ? 0.5 : -0.5));
}

static void emit_to(int fd, int type, int code, int value) {
    if (fd < 0) return;
    struct input_event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = type;
    ev.code = code;
    ev.value = value;
    if (write(fd, &ev, sizeof ev) < 0) { /* nothing useful to do */ }
}

/* let go of all a player 2+ controller holds on its virtual pad */
static void direct_release(Direct *d) {
    if (d->player >= 2 && d->player <= MAXP) {
        int fd = pfd[d->player];
        for (int k = 0; k <= KEY_MAX; k++) if (d->down[k]) emit_to(fd, EV_KEY, k, 0);
        for (int i = 0; i < NDIR; i++) if (d->dir[i]) emit_to(fd, EV_KEY, DIR_CODE[i], 0);
        emit_to(fd, EV_SYN, SYN_REPORT, 0);
    }
    memset(d, 0, sizeof *d);
}

static void direct_dirs(Direct *d) {
    int fd = pfd[d->player], want[NDIR];
    want[UP] = d->dbtn[UP] || d->hat[1] < 0 || d->stick[1] < 0;
    want[DOWN] = d->dbtn[DOWN] || d->hat[1] > 0 || d->stick[1] > 0;
    want[LEFT] = d->dbtn[LEFT] || d->hat[0] < 0 || d->stick[0] < 0;
    want[RIGHT] = d->dbtn[RIGHT] || d->hat[0] > 0 || d->stick[0] > 0;
    for (int i = 0; i < NDIR; i++)
        if (want[i] != d->dir[i]) { d->dir[i] = want[i]; emit_to(fd, EV_KEY, DIR_CODE[i], want[i]); }
}

/* a button of a player 2+ controller, in the built-in pad's codes */
static void direct_key(Direct *d, int code, int v) {
    int i = dir_of(code);
    if (i >= 0) { d->dbtn[i] = v; direct_dirs(d); return; }
    if (code == BTN_MODE) d->mdown = v;
    if (code == BTN_START && v && d->mdown) { leave_game(); return; }    /* M + START: any player can leave */
    if (code < 0 || code > KEY_MAX || d->down[code] == v) return;
    d->down[code] = (unsigned char)v;
    emit_to(pfd[d->player], EV_KEY, code, v);
}

/* the order when nobody has chosen one: the built-in first (not on a TV,
   where it is usually put aside), then the others as they connected */
static int default_order(const char *ids[MAXP]) {
    int n = 0;
    if (!on_tv) ids[n++] = "builtin";
    int used[MAXEXT] = {0};
    while (n < MAXP) {
        int best = -1;
        for (int i = 0; i < MAXEXT; i++)
            if (ext[i].fd >= 0 && !used[i] && ext[i].kind != K_REMOTE && (best < 0 || ext[i].seq < ext[best].seq)) best = i;
        if (best < 0) break;
        used[best] = 1;
        ids[n++] = ext[best].id;
    }
    return n;
}

/* 1-4, or 0: not playing */
static int player_of(const char *id) {
    if (order_set) {
        for (int i = 0; i < norder; i++) if (!strcmp(order[i], id)) return i + 1;
        return 0;
    }
    const char *ids[MAXP];
    int n = default_order(ids);
    for (int i = 0; i < n; i++) if (!strcmp(ids[i], id)) return i + 1;
    return 0;
}

/* where a controller's presses go now: 1 the merged player 1 pad (always,
   outside games for two or more), 2-4 a virtual pad of its own, 0 nowhere
   (left out on the Controllers screen) */
static int route_player(const char *id) {
    if (!separate) return 1;
    int p = player_of(id);
    if (p) return p;
    return order_set ? 0 : 1;
}

/* ---------- player lights: the controller shows the player it plays as ----------
   With the colours of the Controllers screen (red, blue, yellow, green) on a
   light bar (DualSense, DualShock 4) and the player number on the player
   lights: Switch-style 1-4 lights on Nintendo pads, the DualSense's five
   (its own patterns), the Xbox 360 ring. Not playing: lights off. The LEDs
   are the kernel drivers' (hid-playstation, hid-sony, hid-nintendo, xpad),
   under the controller's device in sysfs; a pad without any is left alone. */
static const unsigned char PLAYER_RGB[5][3] = {{40, 40, 40}, {235, 80, 80}, {70, 150, 255}, {245, 200, 60}, {80, 200, 120}};

static void led_write(const char *dir, const char *file, const char *v) {
    char p[512];
    snprintf(p, sizeof p, "%s/%s", dir, file);
    int fd = open(p, O_WRONLY | O_CLOEXEC);
    if (fd < 0) return;
    if (write(fd, v, strlen(v)) < 0) { /* the pad went: nothing to do */ }
    close(fd);
}

static int led_max(const char *dir) {
    char p[512], b[16] = {0};
    snprintf(p, sizeof p, "%s/max_brightness", dir);
    int fd = open(p, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return 1;
    ssize_t r = read(fd, b, sizeof b - 1);
    close(fd);
    int m = r > 0 ? atoi(b) : 1;
    return m > 0 ? m : 1;
}

static void pad_lights(Ext *e, int player) {
    if (e->lit == player + 1 || e->kind == K_REMOTE) return;
    e->lit = player + 1;
    if (player < 0 || player > 4) player = 0;
    const char *ev = strrchr(e->path, '/');
    char pat[160];
    snprintf(pat, sizeof pat, "/sys/class/input/%s/device/device/leds/*", ev ? ev + 1 : e->path);
    glob_t g;
    if (glob(pat, 0, NULL, &g) != 0) return;
    /* the DualSense's five white lights, as the PS5 shows players 1-4 (its
       driver's own table); Nintendo's four green ones: Switch-style 1, 1-2,
       1-3, 1-4 (its Home light is "blue:player-5": left alone) */
    static const unsigned char DS5[5] = {0, 0x04, 0x0a, 0x15, 0x1b};
    static const unsigned char SW[5] = {0, 0x1, 0x3, 0x7, 0xf};
    for (size_t i = 0; i < g.gl_pathc; i++) {
        const char *d = g.gl_pathv[i], *b = strrchr(d, '/');
        b = b ? b + 1 : d;
        char v[48];
        const char *pl = strstr(b, ":player-");
        if (pl) {
            int k = atoi(pl + 8) - 1, white = strstr(b, ":white:player-") != NULL;
            if (k < 0 || k > (white ? 4 : 3)) continue;
            int on = (white ? DS5[player] : SW[player]) >> k & 1;
            snprintf(v, sizeof v, "%d", on ? led_max(d) : 0);
            led_write(d, "brightness", v);
        } else if (strstr(b, ":rgb:") || strstr(b, ":indicator")) {
            /* a multicolour light bar (DualSense): colour, then brightness */
            snprintf(v, sizeof v, "%d %d %d", PLAYER_RGB[player][0], PLAYER_RGB[player][1], PLAYER_RGB[player][2]);
            led_write(d, "multi_intensity", v);
            snprintf(v, sizeof v, "%d", led_max(d));
            led_write(d, "brightness", v);
        } else if (!strncmp(b, "xpad", 4) && b[4] >= '0' && b[4] <= '9') {
            /* the Xbox 360 ring: 6-9 light quarter 1-4, 0 off */
            snprintf(v, sizeof v, "%d", player ? 5 + player : 0);
            led_write(d, "brightness", v);
        } else {
            /* a light bar in three parts (DualShock 4: ...:red, :green, :blue) */
            size_t n = strlen(b);
            int c = n > 4 && !strcmp(b + n - 4, ":red") ? 0 : n > 6 && !strcmp(b + n - 6, ":green") ? 1
                  : n > 5 && !strcmp(b + n - 5, ":blue") ? 2 : -1;
            if (c < 0) continue;
            snprintf(v, sizeof v, "%d", PLAYER_RGB[player][c] * led_max(d) / 255);
            led_write(d, "brightness", v);
        }
    }
    globfree(&g);
}

static void players_write(void) {
    for (int i = 0; i < MAXEXT; i++)
        if (ext[i].fd >= 0 && ext[i].kind != K_REMOTE) pad_lights(&ext[i], player_of(ext[i].id));
    FILE *f = fopen("/run/ember-pads.tmp", "w");
    if (!f) return;
    fprintf(f, "%d|builtin|Built-in controls|builtin\n", player_of("builtin"));
    for (int i = 0; i < MAXEXT; i++)
        if (ext[i].fd >= 0 && ext[i].kind != K_REMOTE)
            fprintf(f, "%d|%s|%s|%s\n", player_of(ext[i].id), ext[i].id, ext[i].name, KIND_NAME[ext[i].kind]);
    fclose(f);
    rename("/run/ember-pads.tmp", "/run/ember-pads");
}

/* the players changed: everything held is let go, so nothing sticks */
static void players_changed(void) {
    for (int i = 0; i < MAXEXT; i++) if (ext[i].fd >= 0) { ext_release(i); direct_release(&ext[i].dr); }
    direct_release(&bdir);
    pads_dirty = 1;
    rumble_dirty = 1;
}

/* ---------- rumble (see the top) ---------- */
typedef struct { int used, playing; unsigned short strong, weak, len; double until; } Fx;
static Fx vfx[MAXP + 1][NFX];          /* each virtual pad's effects, as the game set them */
static unsigned vgain[MAXP + 1] = {0xffff, 0xffff, 0xffff, 0xffff, 0xffff};
static int b_ff, b_fx_id, b_fx_s, b_fx_w;   /* the built-in motor, as Ext's ff/fx_* */
static double b_fx_at;
static int rumble_on = 1;                    /* 0 when Rumble is Off (for this game or globally) */

static int read_rumble_on(void) {
    int r = read_file_int("/run/ember-rumble", -1);
    if (r >= 0) return r != 0;
    char p[512];
    snprintf(p, sizeof p, "%s/ember/rumble", DATA);
    return read_file_int(p, 0) != 2;
}

static int has_rumble(int fd) {
    unsigned long ffb[FF_MAX / (8 * sizeof(unsigned long)) + 1];
    memset(ffb, 0, sizeof ffb);
    if (ioctl(fd, EVIOCGBIT(EV_FF, sizeof ffb), ffb) < 0) return 0;
    return (ffb[FF_RUMBLE / (8 * sizeof(unsigned long))] >> (FF_RUMBLE % (8 * sizeof(unsigned long)))) & 1;
}

static void ff_play(int fd, int id, int on) {
    struct input_event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = EV_FF;
    ev.code = (unsigned short)id;
    ev.value = on;
    if (write(fd, &ev, sizeof ev) < 0) { /* gone: ext_close follows */ }
}

/* One controller's motor: strong/weak 0-65535.
   A dead man's switch: what a motor is told runs out by itself after HW_LEN_MS
   and is sent again every HW_REFRESH s while it should go on, so a motor can
   never be left running for long, whatever happens to us or to the game.
   Stopping is sent at once; changes of strength at most every HW_GAP s (games
   such as Apotris change it every frame), the latest one wins. */
#define HW_LEN_MS 1000
#define HW_REFRESH 0.4
#define HW_GAP 0.030
static double rumble_due;               /* rumble_apply has to run again by then, 0 = no need */
static void rumble_at(double t) { if (!rumble_due || t < rumble_due) rumble_due = t; }

static void dev_rumble(int fd, int ff, int *id, int *cs, int *cw, double *at, int s, int w) {
    if (fd < 0 || !ff) return;
    double t = now();
    if (!s && !w) {
        if (*cs || *cw) {
            if (*id) ff_play(fd, *id - 1, 0);
            *cs = *cw = 0;
            *at = t;
        }
        return;
    }
    if (s == *cs && w == *cw) {
        if (t - *at < HW_REFRESH) { rumble_at(*at + HW_REFRESH); return; }
    } else if ((*cs || *cw) && t - *at < HW_GAP) { rumble_at(*at + HW_GAP); return; }
    *cs = s;
    *cw = w;
    *at = t;
    rumble_at(t + HW_REFRESH);
    struct ff_effect e;
    memset(&e, 0, sizeof e);
    e.type = FF_RUMBLE;
    e.id = *id ? (short)(*id - 1) : -1;
    e.u.rumble.strong_magnitude = (unsigned short)s;
    e.u.rumble.weak_magnitude = (unsigned short)w;
    e.replay.length = HW_LEN_MS;
    if (ioctl(fd, EVIOCSFF, &e) < 0) {
        e.id = -1;                               /* the effect was lost: a new one */
        if (ioctl(fd, EVIOCSFF, &e) < 0) { *id = 0; return; }
    }
    *id = e.id + 1;
    ff_play(fd, e.id, 1);
}

/* who gets player p's rumble: of the controllers playing as p, the one
   pressed last, else the built-in, else the first. -1 built-in, i ext, -2 none */
static int rumble_target(int p) {
    int first = -2;
    if (route_player("builtin") == p) {
        if (last_bit == 1) return -1;
        first = -1;
    }
    for (int i = 0; i < MAXEXT; i++) {
        if (ext[i].fd < 0 || ext[i].kind == K_REMOTE || route_player(ext[i].id) != p) continue;
        if (last_bit == 2 << i && ext[i].ff) return i;
        if (first == -2 || (first >= 0 && !ext[first].ff)) first = i;
    }
    if (first >= 0 && !ext[first].ff && route_player("builtin") == p) return -1;
    return first;
}

static void rumble_apply(void) {
    rumble_dirty = 0;
    rumble_due = 0;
    int ts[MAXEXT + 1] = {0}, tw[MAXEXT + 1] = {0};     /* [0] built-in, [1+i] ext i */
    double t = now();
    for (int p = 1; p <= MAXP && rumble_on; p++) {
        unsigned s = 0, w = 0;
        for (int k = 0; k < NFX; k++) {
            Fx *f = &vfx[p][k];
            if (!f->used || !f->playing) continue;
            if (f->until && t >= f->until) { f->playing = 0; continue; }
            if (f->strong > s) s = f->strong;
            if (f->weak > w) w = f->weak;
        }
        if (!s && !w) continue;
        s = s * vgain[p] / 0xffff;
        w = w * vgain[p] / 0xffff;
        int d = rumble_target(p) + 1;
        if (d < 0) continue;
        if ((int)s > ts[d]) ts[d] = (int)s;
        if ((int)w > tw[d]) tw[d] = (int)w;
    }
    /* the handheld has one PWM motor (rocknix-joypad ignores weak whenever strong > 0):
       blend weak in at 60% so DualShock small-motor buzzes are felt without overpowering */
    int bs = ts[0] > tw[0] * 3 / 5 ? ts[0] : tw[0] * 3 / 5;
    dev_rumble(in_fd, b_ff, &b_fx_id, &b_fx_s, &b_fx_w, &b_fx_at, bs, tw[0]);
    for (int i = 0; i < MAXEXT; i++)
        if (ext[i].fd >= 0) dev_rumble(ext[i].fd, ext[i].ff, &ext[i].fx_id, &ext[i].fx_s, &ext[i].fx_w, &ext[i].fx_at, ts[i + 1], tw[i + 1]);
}

/* leaving a game: the motors stop now, not when the game gets round to it */
static void rumble_stop_all(void) {
    for (int p = 1; p <= MAXP; p++)
        for (int k = 0; k < NFX; k++) vfx[p][k].playing = 0;
    rumble_apply();
}

/* how soon a playing effect runs out (ms), for poll */
static int rumble_next_ms(void) {
    int ms = 1 << 30;
    double t = now();
    if (rumble_due) {
        int left = (int)((rumble_due - t) * 1000) + 1;
        ms = left < 0 ? 0 : left;
    }
    for (int p = 1; p <= MAXP; p++)
        for (int k = 0; k < NFX; k++) {
            Fx *f = &vfx[p][k];
            if (!f->used || !f->playing || !f->until) continue;
            int left = (int)((f->until - t) * 1000) + 1;
            if (left < ms) ms = left < 0 ? 0 : left;
        }
    return ms;
}

/* a game (RetroArch) asks virtual pad p for rumble */
static void ui_ff_read(int p) {
    int fd = pfd[p];
    struct input_event ev;
    while (read(fd, &ev, sizeof ev) == (ssize_t)sizeof ev) {
        if (ev.type == EV_UINPUT && ev.code == UI_FF_UPLOAD) {
            struct uinput_ff_upload up;
            memset(&up, 0, sizeof up);
            up.request_id = (unsigned)ev.value;
            if (ioctl(fd, UI_BEGIN_FF_UPLOAD, &up) < 0) continue;
            int id = up.effect.id;
            if (id >= 0 && id < NFX && up.effect.type == FF_RUMBLE) {
                Fx *f = &vfx[p][id];
                f->used = 1;
                f->strong = up.effect.u.rumble.strong_magnitude;
                f->weak = up.effect.u.rumble.weak_magnitude;
                f->len = up.effect.replay.length;
                up.retval = 0;
            } else up.retval = -EINVAL;
            ioctl(fd, UI_END_FF_UPLOAD, &up);
        } else if (ev.type == EV_UINPUT && ev.code == UI_FF_ERASE) {
            struct uinput_ff_erase er;
            memset(&er, 0, sizeof er);
            er.request_id = (unsigned)ev.value;
            if (ioctl(fd, UI_BEGIN_FF_ERASE, &er) < 0) continue;
            if (er.effect_id < NFX) memset(&vfx[p][er.effect_id], 0, sizeof(Fx));
            er.retval = 0;
            ioctl(fd, UI_END_FF_ERASE, &er);
        } else if (ev.type == EV_FF) {
            if (ev.code == FF_GAIN) vgain[p] = (unsigned)ev.value & 0xffff;
            else if (ev.code < NFX) {
                Fx *f = &vfx[p][ev.code];
                f->playing = ev.value > 0;
                f->until = f->playing && f->len ? now() + f->len / 1000.0 : 0;
            }
        }
    }
    rumble_dirty = 1;
}

static void join(const char *id) {
    if (join_fresh) { order_set = 1; norder = 0; join_fresh = 0; }    /* the first A: a new order, as everyone presses A */
    for (int i = 0; i < norder; i++) if (!strcmp(order[i], id)) return;
    if (norder >= MAXP) return;
    snprintf(order[norder++], sizeof order[0], "%s", id);
    FILE *f = fopen("/run/ember-pads-picked", "w");      /* the screen then says how to go on */
    if (f) fclose(f);
    fprintf(stderr, "padd: %s joins as player %d\n", id, norder);
    players_changed();
}

static void leave(const char *id) {
    if (!order_set) {                        /* the usual order so far: it becomes the chosen one, less this one */
        const char *ids[MAXP];
        int n = default_order(ids);
        for (int i = 0; i < n; i++) snprintf(order[i], sizeof order[0], "%s", ids[i]);
        norder = n;
        order_set = 1;
        join_fresh = 0;
    }
    for (int i = 0; i < norder; i++)
        if (!strcmp(order[i], id)) {
            memmove(order[i], order[i + 1], (size_t)(norder - i - 1) * sizeof order[0]);
            norder--;
            fprintf(stderr, "padd: %s leaves\n", id);
            players_changed();
            return;
        }
}

/* on the Controllers screen: A joins as the next player, B leaves; used up
   here, their release too. A from someone who has joined goes to the launcher,
   which goes on (pads_input). which: 0 the built-in, 1 + i external pad i */
static int confirm_b;
static unsigned char join_held[1 + MAXEXT][2];
static void sync_join_mode(void) {
    int jm = access("/run/ember-pads-join", F_OK) == 0;
    if (jm == join_mode) return;
    join_mode = jm;
    if (jm) {
        char p[256];
        snprintf(p, sizeof p, "%s/ember/confirm_b", DATA);
        confirm_b = read_file_int(p, 0) == 1;
        join_fresh = 1;
        fprintf(stderr, "padd: choosing players\n");
    } else if (order_set && !norder) {
        order_set = 0;                           /* nobody left: back to the usual order */
    }
    players_changed();
}
static int join_key(int which, const char *id, int code, int v) {
    if (code != BTN_EAST && code != BTN_SOUTH) return 0;
    int k = code == (confirm_b ? BTN_SOUTH : BTN_EAST) ? 0 : 1;
    if (!v) {
        if (join_held[which][k]) { join_held[which][k] = 0; return 1; }
        return 0;
    }
    sync_join_mode();
    if (!join_mode) return 0;
    if (k == 1) {
        /* B goes back before anyone starts picking, when this pad isn't
           playing, or when only one player is left */
        if (join_fresh || !player_of(id) || (order_set && norder <= 1)) return 0;
    }
    if (k == 0 && !join_fresh && order_set && player_of(id)) return 0;
    join_held[which][k] = 1;
    if (k == 0) join(id); else leave(id);
    if (pads_dirty) { pads_dirty = 0; players_write(); }
    return 1;
}

/* an analog trigger: pressed past 40%, let go below 25%, so one resting
   near the line doesn't flicker on and off (each "on" is a press) */
static int trig_level(const Ext *e, int t, int value, int was) {
    int span = e->tmax[t] - e->tmin[t];
    return value > e->tmin[t] + (was ? span / 4 : span * 2 / 5);
}

static void ext_direct(int i, int p, const struct input_event *ev) {
    Ext *e = &ext[i];
    Direct *d = &e->dr;
    if (d->player != p) { direct_release(d); d->player = p; }
    if (ev->type == EV_KEY) {
        if (ev->value == 2) return;
        int code = map_key(e->kind, ev->code);
        if (code >= 0) direct_key(d, code, ev->value != 0);
    } else if (ev->type == EV_ABS) {
        if (ev->code == ABS_HAT0X || ev->code == ABS_HAT0Y) {
            d->hat[ev->code == ABS_HAT0Y] = ev->value < 0 ? -1 : ev->value > 0;
            direct_dirs(d);
        } else if ((ev->code == ABS_X || ev->code == ABS_Y) && e->smax[ev->code == ABS_Y] > e->smin[ev->code == ABS_Y]) {
            int a = ev->code == ABS_Y;
            int c = (e->smin[a] + e->smax[a]) / 2, half = (e->smax[a] - e->smin[a]) / 2;
            d->stick[a] = ev->value < c - half / 2 ? -1 : ev->value > c + half / 2 ? 1 : 0;
            direct_dirs(d);
        } else {
            for (int t = 0; t < 2; t++) {
                if (ev->code != e->trig[t]) continue;
                int on = trig_level(e, t, ev->value, d->trig_on[t]);
                if (on == d->trig_on[t]) return;
                d->trig_on[t] = on;
                direct_key(d, t ? BTN_TR2 : BTN_TL2, on);
            }
        }
    }
    emit_to(pfd[p], EV_SYN, SYN_REPORT, 0);
}

static void ext_open(const char *path) {
    int slot = -1;
    for (int i = 0; i < MAXEXT; i++) {
        if (ext[i].fd >= 0 && !strcmp(ext[i].path, path)) return;
        if (ext[i].fd < 0 && slot < 0) slot = i;
    }
    if (slot < 0) return;
    if (node_unsafe(path)) return;                                   /* our own pads, see there */
    int fd = open(path, O_RDWR | O_NONBLOCK | O_CLOEXEC);           /* write: rumble */
    if (fd < 0) fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return;
    char name[128] = {0}, ph[128] = {0};
    ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
    ioctl(fd, EVIOCGPHYS(sizeof ph - 1), ph);
    unsigned long keys[KEY_MAX / (8 * sizeof(unsigned long)) + 1], abs[ABS_MAX / (8 * sizeof(unsigned long)) + 1];
    memset(keys, 0, sizeof keys);
    memset(abs, 0, sizeof abs);
    ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
    ioctl(fd, EVIOCGBIT(EV_ABS, sizeof abs), abs);
    /* gamepads and joysticks with a real connection (virtual devices, such as
       ours or PortMaster's, have no phys); not the built-in pad */
    int pad = has(keys, BTN_SOUTH) || has(keys, BTN_TRIGGER) || has(keys, BTN_THUMB);
    /* a TV remote over HDMI-CEC: OK, Exit and arrows, no letters */
    int remote = has(keys, KEY_OK) && has(keys, KEY_EXIT) && has(keys, KEY_UP) && !has(keys, KEY_A);
    if (remote && strcmp(name, NAME)) {
        Ext *e = &ext[slot];
        memset(e, 0, sizeof *e);
        e->fd = fd;
        snprintf(e->path, sizeof e->path, "%s", path);
        e->kind = K_REMOTE;
        e->trig[0] = e->trig[1] = -1;
        fprintf(stderr, "padd: %s \"%s\" (TV remote) joins player 1\n", path, name);
        ext_grab(slot, 1);                       /* always player 1, multiplayer or not */
        return;
    }
    if (!pad || !ph[0] || !strcmp(name, NAME) || has(keys, KEY_A)) { close(fd); return; }
    Ext *e = &ext[slot];
    memset(e, 0, sizeof *e);
    e->fd = fd;
    snprintf(e->path, sizeof e->path, "%s", path);
    e->kind = pad_kind(fd, path);
    char uniq[64] = {0};
    ioctl(fd, EVIOCGUNIQ(sizeof uniq - 1), uniq);
    snprintf(e->id, sizeof e->id, "%s", uniq[0] ? uniq : ph);
    for (char *c = e->id; *c; c++) if (*c == '|' || *c == '\n') *c = '_';
    snprintf(e->name, sizeof e->name, "%s", name);
    for (char *c = e->name; *c; c++) if (*c == '|' || *c == '\n') *c = ' ';
    e->seq = ++conn_seq;
    e->ff = has_rumble(fd);
    pads_dirty = 1;
    for (int a = 0; a < 2; a++)
        if (!has(abs, a ? ABS_Y : ABS_X) || !abs_range(fd, a ? ABS_Y : ABS_X, &e->smin[a], &e->smax[a])) e->smin[a] = e->smax[a] = 0;
    e->trig[0] = e->trig[1] = -1;
    /* analog triggers. Brake/gas are always the triggers, even when the pad
       also lists BTN_TL2/TR2: an Xbox pad over Bluetooth does, for button
       slots it never presses, and its triggers then did nothing. Z/RZ only
       when there are no trigger buttons (on some pads they are the right stick) */
    {
        int l = -1, r = -1;
        if (has(abs, ABS_BRAKE) && has(abs, ABS_GAS)) { l = ABS_BRAKE; r = ABS_GAS; }
        else if (!has(keys, BTN_TL2) && has(abs, ABS_Z) && has(abs, ABS_RZ) && has(abs, ABS_RX)) { l = ABS_Z; r = ABS_RZ; }
        if (l >= 0 && abs_range(fd, l, &e->tmin[0], &e->tmax[0]) && abs_range(fd, r, &e->tmin[1], &e->tmax[1])) {
            e->trig[0] = l;
            e->trig[1] = r;
        }
    }
    fprintf(stderr, "padd: %s \"%s\" (%s) connected\n", path, name, e->kind == K_8BITDO ? "8bitdo" : KIND_NAME[e->kind]);
    ext_grab(slot, 1);                           /* always ours: players 2+ get their own virtual pads */
}

static void ext_scan(void) {
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc; i++) ext_open(g.gl_pathv[i]);
    globfree(&g);
}

static void ext_event(int i, const struct input_event *ev) {
    Ext *e = &ext[i];
    int bit = 2 << i;
    if (!e->grabbed) return;
    if (e->kind != K_REMOTE) {
        /* its first press, once: the log then tells a pad that sends nothing from
           one whose presses are dropped here */
        if (!e->heard && ((ev->type == EV_KEY && ev->value == 1) ||
                          (ev->type == EV_ABS && (ev->code == ABS_HAT0X || ev->code == ABS_HAT0Y) && ev->value))) {
            e->heard = 1;
            fprintf(stderr, "padd: %s \"%s\": first press (%s %d), plays as %d\n", e->path, e->name,
                    ev->type == EV_KEY ? "button" : "d-pad", ev->code, route_player(e->id));
        }
        /* a button we don't translate does nothing: say so, so it can be added */
        if (ev->type == EV_KEY && ev->value == 1 && map_key(e->kind, ev->code) < 0)
            fprintf(stderr, "padd: %s \"%s\": button code %d isn't mapped, ignored\n", e->path, e->name, ev->code);
        if (ev->type == EV_KEY && ev->value != 2) {
            int code = map_key(e->kind, ev->code);
            if (code >= 0 && join_key(1 + i, e->id, code, ev->value != 0)) return;
        }
        int p = route_player(e->id);
        if (p == 0) return;                      /* not playing (Controllers screen) */
        if (p >= 2) { ext_direct(i, p, ev); return; }
    }
    if (e->kind == K_REMOTE) {
        if (ev->type != EV_KEY || ev->value == 2) return;    /* (the launcher repeats held keys itself) */
        int v = ev->value != 0;
        if (ev->code == KEY_STOP) { if (v) leave_game(); return; }
        int code = map_remote(ev->code);
        if (code < 0) return;
        int d = dir_of(code);
        if (d >= 0) { e->dbtn[d] = v; ext_dirs(i); return; }
        if (code == BTN_EAST || code == BTN_SOUTH) { remote_hold(bit, code, v); return; }
        key_in(bit, code, v);
        return;
    }
    if (ev->type == EV_KEY) {
        if (ev->value == 2) return;
        int code = map_key(e->kind, ev->code), v = ev->value != 0;
        if (code < 0) return;
        if (v) note_kind(e->kind);
        int d = dir_of(code);
        if (d >= 0) { e->dbtn[d] = v; ext_dirs(i); return; }
        key_in(bit, code, v);
    } else if (ev->type == EV_ABS) {
        if (ev->code == ABS_HAT0X || ev->code == ABS_HAT0Y) {
            int a = ev->code == ABS_HAT0Y;
            int v = ev->value < 0 ? -1 : ev->value > 0;
            if (v && !e->hat[a]) note_kind(e->kind);
            e->hat[a] = v;
            ext_dirs(i);
        } else if ((ev->code == ABS_X || ev->code == ABS_Y) && e->smax[ev->code == ABS_Y] > e->smin[ev->code == ABS_Y]) {
            int a = ev->code == ABS_Y;
            int c = (e->smin[a] + e->smax[a]) / 2, half = (e->smax[a] - e->smin[a]) / 2;
            int v = ev->value < c - half / 2 ? -1 : ev->value > c + half / 2 ? 1 : 0;
            if (v == e->stick[a]) return;
            if (v) note_kind(e->kind);
            e->stick[a] = v;
            ext_dirs(i);
        } else {
            for (int t = 0; t < 2; t++) {
                if (ev->code != e->trig[t]) continue;
                int on = trig_level(e, t, ev->value, e->trig_on[t]);
                if (on == e->trig_on[t]) return;
                e->trig_on[t] = on;
                if (on) note_kind(e->kind);
                key_in(bit, t ? BTN_TR2 : BTN_TL2, on);
            }
        }
    }
}

int main(int argc, char **argv) {
    if (argc > 1) DATA = argv[1];
    if (argc > 2) NAME = argv[2];
    setvbuf(stderr, NULL, _IOLBF, 0);
    for (int i = 0; i < MAXEXT; i++) ext[i].fd = -1;

    for (int tries = 0; (in_fd = find_device()) < 0; tries++) {
        if (tries >= 30) { fprintf(stderr, "padd: no \"%s\" found\n", NAME); return 1; }
        sleep(1);
    }
    if ((out_fd = make_uinput(in_fd, 0)) < 0) return 1;
    pfd[1] = out_fd;
    for (int k = 1; k < MAXP; k++) pfd[k + 1] = make_uinput(in_fd, k);    /* players 2-4 */
    {
        FILE *f = fopen("/run/ember-pad-ids", "w");      /* for the launcher's RetroArch reservations */
        if (f) { fprintf(f, "%04x %04x\n", pad_vid, pad_pid); fclose(f); }
    }
    if (ioctl(in_fd, EVIOCGRAB, 1) < 0) { perror("padd: grab"); return 1; }
    b_ff = has_rumble(in_fd);
    rumble_on = read_rumble_on();
    mode = read_mode();
    separate = access("/run/ember-pad-separate", F_OK) == 0;
    fprintf(stderr, "padd: filtering \"%s\", mode %d\n", NAME, mode);
    /* new controllers show up as new /dev/input/event* files */
    int ino = inotify_init1(IN_NONBLOCK | IN_CLOEXEC);
    if (ino >= 0 && inotify_add_watch(ino, "/dev/input", IN_CREATE | IN_ATTRIB) < 0) { close(ino); ino = -1; }
    usleep(300 * 1000);                          /* our own virtual pad settles first */
    ext_scan();
    rocker_open();

    double next_mode = now() + 0.5, next_scan = now() + 10, scan_at = 0;
    for (;;) {
        struct pollfd p[3 + MAXEXT + MAXP];
        int np = 0, map[3 + MAXEXT + MAXP];
        /* the virtual pads first: a game waits in its rumble upload until we answer */
        for (int k = 1; k <= MAXP; k++)
            if (pfd[k] >= 0) { p[np].fd = pfd[k]; p[np].events = POLLIN; p[np].revents = 0; map[np++] = -10 - k; }
        p[np].fd = in_fd; p[np].events = POLLIN; p[np].revents = 0; map[np++] = -1;
        if (ino >= 0) { p[np].fd = ino; p[np].events = POLLIN; p[np].revents = 0; map[np++] = -2; }
        if (rocker_fd >= 0) { p[np].fd = rocker_fd; p[np].events = POLLIN; p[np].revents = 0; map[np++] = -3; }
        for (int i = 0; i < MAXEXT; i++)
            if (ext[i].fd >= 0) { p[np].fd = ext[i].fd; p[np].events = POLLIN; p[np].revents = 0; map[np++] = i; }
        int to = next_timeout_ms();
        if (scan_at && to > 100) to = 100;
        int r = poll(p, (nfds_t)np, to);
        if (r < 0 && errno != EINTR) break;
        tick();
        int lost = 0;
        for (int k = 0; r > 0 && k < np; k++) {
            if (!p[k].revents) continue;
            struct input_event ev;
            ssize_t n;
            if (map[k] == -2) {
                char buf[4096];
                while (read(ino, buf, sizeof buf) > 0) { }
                scan_at = now() + 0.5;           /* once udev has set it up */
                continue;
            }
            if (map[k] <= -10) { ui_ff_read(-10 - map[k]); continue; }
            if (map[k] == -3) {
                while ((n = read(rocker_fd, &ev, sizeof ev)) == (ssize_t)sizeof ev) rocker_event(&ev);
                if ((p[k].revents & (POLLERR | POLLHUP | POLLNVAL)) || (n < 0 && errno != EAGAIN && errno != EINTR)) { close(rocker_fd); rocker_fd = -1; }
                continue;
            }
            if (map[k] == -1) {
                if (p[k].revents & (POLLERR | POLLHUP | POLLNVAL)) { lost = 1; break; }
                while ((n = read(in_fd, &ev, sizeof ev)) == (ssize_t)sizeof ev) {
                    int bp = route_player("builtin");
                    if (ev.type == EV_KEY && ev.value != 2) {
                        if (join_key(0, "builtin", ev.code, ev.value != 0)) continue;
                        if (bp == 0) continue;
                        if (bp >= 2) {                   /* the built-in as player 2+ */
                            if (bdir.player != bp) { direct_release(&bdir); bdir.player = bp; }
                            direct_key(&bdir, ev.code, ev.value != 0);
                            emit_to(pfd[bp], EV_SYN, SYN_REPORT, 0);
                            continue;
                        }
                        if (ev.value) note_kind(K_BUILTIN);
                        key_in(1, ev.code, ev.value != 0);
                    } else if (ev.type == EV_ABS) {           /* sticks pass through (calibrated) */
                        ev.value = cal_apply(ev.code, ev.value);
                        if (bp >= 2) { emit_to(pfd[bp], EV_ABS, ev.code, ev.value); emit_to(pfd[bp], EV_SYN, SYN_REPORT, 0); }
                        else if (bp == 1) emit(EV_ABS, ev.code, ev.value);
                    }
                }
                if (n < 0 && errno != EAGAIN && errno != EINTR) { lost = 1; break; }
                continue;
            }
            int i = map[k];
            if (p[k].revents & (POLLERR | POLLHUP | POLLNVAL)) { ext_close(i); continue; }
            while ((n = read(ext[i].fd, &ev, sizeof ev)) == (ssize_t)sizeof ev) ext_event(i, &ev);
            if (n < 0 && errno != EAGAIN && errno != EINTR) ext_close(i);
        }
        if (lost) break;
        kill_tick();
        if (rumble_dirty || rumble_next_ms() == 0) rumble_apply();
        if (dirty) { emit(EV_SYN, SYN_REPORT, 0); dirty = 0; }
        m_tick();
        remote_tick();
        if (dirty) { emit(EV_SYN, SYN_REPORT, 0); dirty = 0; }
        if (rw_held && now() >= next_rw) { ra_cmd("REWIND"); next_rw = now() + 0.008; }   /* rewinds while held */
        if ((scan_at && now() >= scan_at) || now() >= next_scan) { ext_scan(); rocker_open(); scan_at = 0; next_scan = now() + 10; }
        if (now() >= next_touch_check) {
            touch_mode = access("/run/ember-touch", F_OK) == 0;
            tate_file = in_game() ? read_file_int("/run/ember-tate", 0) : 0;
            if (tate_file < 0 || tate_file > 2) tate_file = 0;
            tate_sync();
            int f = access("/run/ember-ffrw", F_OK) == 0;
            if (!f && ffrw_mode) { if (ff_on) ff_set(-1); ff_on = 0; rw_held = 0; }
            int fs = read_file_int("/run/ember-ffspeed", -1);
            if (fs < 0) ff_step = -1;            /* no game: the next one starts with it off */
            else ff_base = fs;
            ffrw_mode = f;
            int sep = access("/run/ember-pad-separate", F_OK) == 0;
            if (sep != separate) {
                separate = sep;
                fprintf(stderr, "padd: other controllers are %s\n", sep ? "players 2+" : "player 1");
                players_changed();
            }
            sync_join_mode();
            if (access("/run/ember-pads-reset", F_OK) == 0) {
                unlink("/run/ember-pads-reset");
                order_set = 0; norder = 0; join_fresh = 1;
                players_changed();
            }
            int tv = read_file_int("/run/ember-hdmi", 0) == 1;
            if (tv != on_tv) { on_tv = tv; players_changed(); }
            if (pads_dirty) { pads_dirty = 0; players_write(); }
            next_touch_check = now() + 0.5;
        }
        if (now() >= next_mode) {
            int m = read_mode();
            if (m != mode) { mode = m; reset_filter(); fprintf(stderr, "padd: mode %d\n", mode); }
            int ro = read_rumble_on();
            if (ro != rumble_on) { rumble_on = ro; rumble_dirty = 1; }
            next_mode = now() + 0.5;
        }
        if (dirty) { emit(EV_SYN, SYN_REPORT, 0); dirty = 0; }
    }
    fprintf(stderr, "padd: device lost\n");
    ioctl(out_fd, UI_DEV_DESTROY);
    return 1;
}
