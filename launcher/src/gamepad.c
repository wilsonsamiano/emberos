/* ember-gamepadd - the handheld as a controller for a computer (Settings >
 * Controls > Use as a PC controller, see padlink.h; ember-gamepad sets the USB
 * port or Bluetooth up, starts this and puts everything back afterwards).
 *
 *   ember-gamepadd usb FFS_DIR GADGET_DIR UDC [options]
 *   ember-gamepadd bt ADAPTER NAME [options]
 *     --places      buttons by where they are (bottom = A, as printed on an
 *                   Xbox pad) instead of by their label (A = A)
 *     --dpad-stick  the d-pad moves the left stick (handhelds without sticks)
 *
 * The buttons come from ember-padd's virtual pad of player 1, so its d-pad
 * filter, stick calibration and controllers connected to the handheld all
 * work here too. It is grabbed, so the launcher does nothing meanwhile. M is
 * the Xbox button; M + B held for a second ends it (neither reaches the
 * computer: Steam closes the game on Xbox + B).
 *
 * USB: a wired Xbox 360 controller, which Linux, Windows, Steam and nearly
 * every PC game know without any setup. It isn't a HID device but a vendor
 * interface with two interrupt endpoints, made here through FunctionFS (the
 * kernel has it on already).
 *
 * Bluetooth: a Bluetooth LE HID gamepad ("HID over GATT") with the report
 * layout and ids of an Xbox Series controller, so games show the right
 * buttons there as well. BlueZ holds the link and the pairing; this registers
 * the HID service, the advertisement and a pairing agent over D-Bus. Needs
 * GIO (HAVE_GIO).
 *
 * Rumble from either is played by the built-in motor, through ember-padd.
 * How it goes is in /run/ember-gamepad, for the launcher's screen.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <linux/input.h>
#include <linux/usb/functionfs.h>
#include <endian.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

#define EXIT_HOLD 1.0                  /* M + B held this long: the end */
#define EXIT_PRESSES 3                 /* or pressed this many times, */
#define EXIT_AGAIN 1.5                 /* each within this long of the one before */

static int by_place, dpad_stick;
static const char *status_file = "/run/ember-gamepad";
static const char *mode_name = "";
static volatile sig_atomic_t quit;

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

/* the log is on the card (logs/gamepad.log), to see why a device won't pair */
static void note(const char *what, const char *more) {
    time_t t = time(NULL);
    struct tm tm;
    char at[16] = "";
    if (localtime_r(&t, &tm)) strftime(at, sizeof at, "%H:%M:%S", &tm);
    fprintf(stderr, "%s gamepad: %s %s %s\n", at, mode_name, what, more);
}

/* state: waiting | connected | error; what: the computer's name, or why not */
static void status(const char *state, const char *what) {
    static char last[256];
    char line[256], tmp[128];
    snprintf(line, sizeof line, "mode=%s\nstate=%s\nwhat=%s\n", mode_name, state, what ? what : "");
    if (!strcmp(line, last)) return;
    snprintf(last, sizeof last, "%s", line);
    note(state, what ? what : "");
    snprintf(tmp, sizeof tmp, "%s.tmp", status_file);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fputs(line, f);
    fclose(f);
    rename(tmp, status_file);
}

/* ---------- the handheld's controls ---------- */

/* what is held, in Xbox terms. Sticks -32768..32767, up and right positive */
enum { P_A = 1, P_B = 2, P_X = 4, P_Y = 8, P_LB = 16, P_RB = 32, P_BACK = 64, P_START = 128, P_GUIDE = 256,
       P_LS = 512, P_RS = 1024, P_UP = 2048, P_DOWN = 4096, P_LEFT = 8192, P_RIGHT = 16384 };
typedef struct { unsigned btn; unsigned char lt, rt; int16_t lx, ly, rx, ry; } Pad;

static int in_fd = -1;
static unsigned char key[KEY_MAX + 1];
static int axis[4];                    /* ABS_X, Y, RX, RY as -32767..32767, down positive */
static const int AXES[4] = {ABS_X, ABS_Y, ABS_RX, ABS_RY};
static struct { int min, max; } range[4];
static double chord_since;             /* M + B went down */
static int chord_presses;              /* M + B pressed again and again ends it too */
static double chord_last;
static int chorded;                    /* and the computer sees neither until both are up again */

static int find_pad(void) {
    unsigned vid = 0, pid = 0;
    FILE *f = fopen("/run/ember-pad-ids", "r");       /* ember-padd's player 1 */
    if (f) { if (fscanf(f, "%x %x", &vid, &pid) != 2) vid = pid = 0; fclose(f); }
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return -1;
    int found = -1;
    for (size_t i = 0; i < g.gl_pathc && found < 0; i++) {
        /* a virtual pad: it has no "phys" (the built-in one behind it does,
           with the same name and ids, and belongs to ember-padd) */
        char p[128], phys[64] = "";
        const char *ev = strrchr(g.gl_pathv[i], '/') + 1;
        snprintf(p, sizeof p, "/sys/class/input/%s/device/phys", ev);
        if ((f = fopen(p, "r"))) { if (!fgets(phys, sizeof phys, f)) phys[0] = 0; fclose(f); }
        if (phys[0] && phys[0] != '\n') continue;
        int fd = open(g.gl_pathv[i], O_RDWR | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        struct input_id id;
        unsigned long keys[KEY_MAX / (8 * sizeof(unsigned long)) + 1] = {0};
        if (ioctl(fd, EVIOCGID, &id) == 0 && ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys) >= 0 &&
            (keys[BTN_SOUTH / (8 * sizeof(unsigned long))] >> (BTN_SOUTH % (8 * sizeof(unsigned long))) & 1) &&
            (!vid || (id.vendor == vid && id.product == pid))) found = fd;
        else close(fd);
    }
    globfree(&g);
    return found;
}

static int input_open(void) {
    in_fd = find_pad();
    if (in_fd < 0) return -1;
    for (int a = 0; a < 4; a++) {
        struct input_absinfo ai;
        if (ioctl(in_fd, EVIOCGABS(AXES[a]), &ai) == 0) { range[a].min = ai.minimum; range[a].max = ai.maximum; }
    }
    /* the press that started this belongs to the launcher */
    return ioctl(in_fd, EVIOCGRAB, 1);
}

static int scale(int a, int v) {
    if (range[a].max <= range[a].min) return 0;
    double x = (v - (range[a].min + range[a].max) / 2.0) / ((range[a].max - range[a].min) / 2.0);
    return (int)((x < -1 ? -1 : x > 1 ? 1 : x) * 32767);
}

static void pad_state(Pad *p) {
    static const struct { int code; unsigned label, place; } MAP[] = {
        {BTN_EAST, P_A, P_B}, {BTN_SOUTH, P_B, P_A},          /* right: "A", bottom: "B" */
        {BTN_NORTH, P_X, P_Y}, {BTN_WEST, P_Y, P_X},          /* top: "X", left: "Y" */
        {BTN_TL, P_LB, P_LB}, {BTN_TR, P_RB, P_RB}, {BTN_SELECT, P_BACK, P_BACK}, {BTN_START, P_START, P_START},
        {BTN_MODE, P_GUIDE, P_GUIDE}, {BTN_THUMBL, P_LS, P_LS}, {BTN_THUMBR, P_RS, P_RS},
    };
    memset(p, 0, sizeof *p);
    for (size_t i = 0; i < sizeof MAP / sizeof *MAP; i++)
        if (key[MAP[i].code] && !(chorded && (MAP[i].code == BTN_MODE || MAP[i].code == BTN_SOUTH)))
            p->btn |= by_place ? MAP[i].place : MAP[i].label;
    p->lt = key[BTN_TL2] ? 255 : 0;
    p->rt = key[BTN_TR2] ? 255 : 0;
    p->lx = (int16_t)axis[0]; p->ly = (int16_t)-axis[1];
    p->rx = (int16_t)axis[2]; p->ry = (int16_t)-axis[3];
    int x = key[BTN_DPAD_RIGHT] - key[BTN_DPAD_LEFT], y = key[BTN_DPAD_UP] - key[BTN_DPAD_DOWN];
    if (dpad_stick) {
        /* a real stick is round: diagonals don't reach the corner */
        int full = x && y ? 23170 : 32767;
        if (x) p->lx = (int16_t)(x * full);
        if (y) p->ly = (int16_t)(y * full);
    } else {
        if (y > 0) p->btn |= P_UP;
        if (y < 0) p->btn |= P_DOWN;
        if (x < 0) p->btn |= P_LEFT;
        if (x > 0) p->btn |= P_RIGHT;
    }
}

/* everything waiting on the pad; calls sync() after each complete change.
   Returns -1 when the pad is gone */
static int input_read(void (*sync)(void)) {
    struct input_event ev;
    ssize_t n;
    while ((n = read(in_fd, &ev, sizeof ev)) == (ssize_t)sizeof ev) {
        if (ev.type == EV_KEY && ev.value != 2) key[ev.code] = ev.value != 0;
        else if (ev.type == EV_ABS) {
            for (int a = 0; a < 4; a++) if (ev.code == AXES[a]) axis[a] = scale(a, ev.value);
        } else if (ev.type == EV_SYN && ev.code == SYN_DROPPED) {       /* missed some: ask what is held */
            unsigned long keys[KEY_MAX / (8 * sizeof(unsigned long)) + 1] = {0};
            if (ioctl(in_fd, EVIOCGKEY(sizeof keys), keys) >= 0)
                for (int k = 0; k <= KEY_MAX; k++)
                    key[k] = keys[k / (8 * sizeof(unsigned long))] >> (k % (8 * sizeof(unsigned long))) & 1;
            struct input_absinfo ai;
            for (int a = 0; a < 4; a++) if (ioctl(in_fd, EVIOCGABS(AXES[a]), &ai) == 0) axis[a] = scale(a, ai.value);
        } else if (ev.type == EV_SYN && ev.code == SYN_REPORT) {
            if (key[BTN_MODE] && key[BTN_SOUTH]) {
                chorded = 1;
                if (!chord_since) {
                    chord_since = now();
                    chord_presses = chord_since - chord_last < EXIT_AGAIN ? chord_presses + 1 : 1;
                    chord_last = chord_since;
                }
            }
            else { chord_since = 0; if (!key[BTN_MODE] && !key[BTN_SOUTH]) chorded = 0; }
            sync();
        }
    }
    return n < 0 && errno != EAGAIN && errno != EINTR ? -1 : 0;
}

static int chord_done(void) { return chord_presses >= EXIT_PRESSES || (chord_since && now() - chord_since >= EXIT_HOLD); }

/* ---------- rumble: on a thread of its own, since uploading an effect waits
   for ember-padd's answer and the buttons shouldn't ---------- */
static pthread_mutex_t rm_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t rm_cond = PTHREAD_COND_INITIALIZER;
static int rm_strong, rm_weak, rm_new;

static void rumble(int strong, int weak) {             /* 0-65535 */
    pthread_mutex_lock(&rm_lock);
    if (strong != rm_strong || weak != rm_weak) { rm_strong = strong; rm_weak = weak; rm_new = 1; pthread_cond_signal(&rm_cond); }
    pthread_mutex_unlock(&rm_lock);
}

static void *rumble_thread(void *arg) {
    (void)arg;
    int id = -1;
    for (;;) {
        pthread_mutex_lock(&rm_lock);
        while (!rm_new) pthread_cond_wait(&rm_cond, &rm_lock);
        rm_new = 0;
        int s = rm_strong, w = rm_weak;
        pthread_mutex_unlock(&rm_lock);
        struct input_event ev = {.type = EV_FF};
        if (s || w) {
            struct ff_effect e = {.type = FF_RUMBLE, .id = (__s16)id};
            e.u.rumble.strong_magnitude = (__u16)s;
            e.u.rumble.weak_magnitude = (__u16)w;
            e.replay.length = 10000;                    /* never on for good if the computer goes quiet */
            if (ioctl(in_fd, EVIOCSFF, &e) < 0) continue;
            id = e.id;
            ev.value = 1;
        }
        if (id < 0) continue;
        ev.code = (__u16)id;
        if (write(in_fd, &ev, sizeof ev) < 0) { /* no motor */ }
    }
    return NULL;
}

/* ---------- USB: a wired Xbox 360 controller ---------- */

#define EP_IN  1                      /* FunctionFS numbers them in the order they are described */
#define EP_OUT 2

static int ep0 = -1, ep_in = -1, ep_out = -1;
static pthread_mutex_t us_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t us_cond = PTHREAD_COND_INITIALIZER;
static Pad us_pad;
static int us_new;

struct xb_descs {
    struct usb_interface_descriptor intf;
    struct usb_endpoint_descriptor_no_audio in, out;
} __attribute__((packed));

#define XB_DESCS(in_iv, out_iv) { \
    .intf = {.bLength = sizeof(struct usb_interface_descriptor), .bDescriptorType = USB_DT_INTERFACE, .bNumEndpoints = 2, \
             .bInterfaceClass = 0xff, .bInterfaceSubClass = 0x5d, .bInterfaceProtocol = 1, .iInterface = 1}, \
    .in = {.bLength = USB_DT_ENDPOINT_SIZE, .bDescriptorType = USB_DT_ENDPOINT, .bEndpointAddress = 1 | USB_DIR_IN, \
           .bmAttributes = USB_ENDPOINT_XFER_INT, .wMaxPacketSize = htole16(32), .bInterval = in_iv}, \
    .out = {.bLength = USB_DT_ENDPOINT_SIZE, .bDescriptorType = USB_DT_ENDPOINT, .bEndpointAddress = 2 | USB_DIR_OUT, \
            .bmAttributes = USB_ENDPOINT_XFER_INT, .wMaxPacketSize = htole16(32), .bInterval = out_iv}}

static int usb_describe(const char *dir) {
    const struct {
        struct usb_functionfs_descs_head_v2 head;
        __le32 fs_count, hs_count;
        struct xb_descs fs, hs;
    } __attribute__((packed)) descs = {
        .head = {.magic = htole32(FUNCTIONFS_DESCRIPTORS_MAGIC_V2), .length = htole32(sizeof descs),
                 .flags = htole32(FUNCTIONFS_HAS_FS_DESC | FUNCTIONFS_HAS_HS_DESC | FUNCTIONFS_ALL_CTRL_RECIP)},
        .fs_count = htole32(3), .hs_count = htole32(3),
        .fs = XB_DESCS(1, 8),                           /* asked for every ms (full speed: in ms) */
        .hs = XB_DESCS(4, 7),                           /* (high speed: 2^(n-1) eighths of a ms) */
    };
#define XB_NAME "Ember controller"
    const struct {
        struct usb_functionfs_strings_head head;
        __le16 code;
        char str[sizeof XB_NAME];
    } __attribute__((packed)) strings = {
        .head = {.magic = htole32(FUNCTIONFS_STRINGS_MAGIC), .length = htole32(sizeof strings), .str_count = htole32(1), .lang_count = htole32(1)},
        .code = htole16(0x0409), .str = XB_NAME,
    };
    char p[256];
    snprintf(p, sizeof p, "%s/ep0", dir);
    if ((ep0 = open(p, O_RDWR | O_CLOEXEC)) < 0) return -1;
    if (write(ep0, &descs, sizeof descs) != (ssize_t)sizeof descs || write(ep0, &strings, sizeof strings) != (ssize_t)sizeof strings) return -1;
    snprintf(p, sizeof p, "%s/ep%d", dir, EP_IN);
    if ((ep_in = open(p, O_WRONLY | O_CLOEXEC)) < 0) return -1;
    snprintf(p, sizeof p, "%s/ep%d", dir, EP_OUT);
    if ((ep_out = open(p, O_RDONLY | O_CLOEXEC)) < 0) return -1;
    return 0;
}

static void usb_report(const Pad *p, unsigned char r[20]) {
    static const struct { unsigned btn; int byte, bit; } MAP[] = {
        {P_UP, 2, 0x01}, {P_DOWN, 2, 0x02}, {P_LEFT, 2, 0x04}, {P_RIGHT, 2, 0x08}, {P_START, 2, 0x10}, {P_BACK, 2, 0x20}, {P_LS, 2, 0x40}, {P_RS, 2, 0x80},
        {P_LB, 3, 0x01}, {P_RB, 3, 0x02}, {P_GUIDE, 3, 0x04}, {P_A, 3, 0x10}, {P_B, 3, 0x20}, {P_X, 3, 0x40}, {P_Y, 3, 0x80},
    };
    memset(r, 0, 20);
    r[1] = 20;
    for (size_t i = 0; i < sizeof MAP / sizeof *MAP; i++) if (p->btn & MAP[i].btn) r[MAP[i].byte] |= (unsigned char)MAP[i].bit;
    r[4] = p->lt;
    r[5] = p->rt;
    const int16_t ax[4] = {p->lx, p->ly, p->rx, p->ry};
    for (int a = 0; a < 4; a++) { r[6 + a * 2] = (unsigned char)(ax[a] & 0xff); r[7 + a * 2] = (unsigned char)((uint16_t)ax[a] >> 8); }
}

static void usb_kick(void) {
    pthread_mutex_lock(&us_lock);
    pad_state(&us_pad);
    us_new = 1;
    pthread_cond_signal(&us_cond);
    pthread_mutex_unlock(&us_lock);
}

/* sends the controls as they are now whenever they changed. The write waits
   for the computer to ask, so nothing queues up and grows old */
static void *usb_send(void *arg) {
    (void)arg;
    unsigned char last[20] = {0xff};
    for (;;) {
        unsigned char r[20];
        pthread_mutex_lock(&us_lock);
        while (!us_new) pthread_cond_wait(&us_cond, &us_lock);
        us_new = 0;
        Pad p = us_pad;
        pthread_mutex_unlock(&us_lock);
        usb_report(&p, r);
        if (!memcmp(r, last, sizeof r)) continue;
        if (write(ep_in, r, sizeof r) == (ssize_t)sizeof r) memcpy(last, r, sizeof r);
        else {                                         /* unplugged meanwhile: again, as it is by then */
            last[0] = 0xff;
            usleep(50000);
            pthread_mutex_lock(&us_lock);
            us_new = 1;
            pthread_mutex_unlock(&us_lock);
        }
    }
    return NULL;
}

/* rumble: 00 08 00 strong weak 00 00 00. (01 03 xx sets the ring of lights) */
static void *usb_receive(void *arg) {
    (void)arg;
    for (;;) {
        unsigned char r[32];
        ssize_t n = read(ep_out, r, sizeof r);
        if (n < 0) { rumble(0, 0); usleep(50000); continue; }
        if (n >= 5 && r[0] == 0 && r[1] == 8) rumble(r[3] * 257, r[4] * 257);
    }
    return NULL;
}

/* what drivers ask a 360 pad when it is plugged in: a serial number and what
   it can do. Anything else is refused, as USB does (the other direction) */
static void usb_setup(const struct usb_ctrlrequest *s) {
    static const unsigned char caps[20] = {0x00, 0x14, 0xff, 0xf7, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    static const unsigned char motors[8] = {0x00, 0x08, 0x00, 0xff, 0xff, 0x00, 0x00, 0x00};
    static const unsigned char serial[4] = {0x45, 0x4d, 0x42, 0x52};
    size_t len = le16toh(s->wLength);
    ssize_t r;
    char none;
    if ((s->bRequestType & (USB_TYPE_MASK | USB_DIR_IN)) == (USB_TYPE_VENDOR | USB_DIR_IN) && s->bRequest == 1) {
        const unsigned char *d = serial;
        size_t n = sizeof serial;
        if ((s->bRequestType & USB_RECIP_MASK) == USB_RECIP_INTERFACE) {
            if (le16toh(s->wValue) == 0x0100) { d = caps; n = sizeof caps; }
            else { d = motors; n = sizeof motors; }
        }
        r = write(ep0, d, n < len ? n : len);
    } else if (s->bRequestType & USB_DIR_IN) r = read(ep0, &none, 0);
    else r = write(ep0, &none, 0);
    (void)r;
}

static int usb_bind(const char *gadget, const char *udc) {
    char p[256];
    snprintf(p, sizeof p, "%s/UDC", gadget);
    int fd = open(p, O_WRONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    ssize_t n = write(fd, udc, strlen(udc));
    close(fd);
    return n < 0 ? -1 : 0;
}

static int run_usb(const char *dir, const char *gadget, const char *udc) {
    if (usb_describe(dir) != 0 || usb_bind(gadget, udc) != 0) {
        fprintf(stderr, "gamepad: usb: %s\n", strerror(errno));
        status("error", "The USB port can't act as a controller");
        return 1;
    }
    status("waiting", "");
    pthread_t t;
    if (pthread_create(&t, NULL, usb_send, NULL) || pthread_create(&t, NULL, usb_receive, NULL)) return 1;
    int on = 0, asleep = 0;
    while (!quit && !chord_done()) {
        struct pollfd p[2] = {{.fd = in_fd, .events = POLLIN}, {.fd = ep0, .events = POLLIN}};
        int r = poll(p, 2, chord_since ? 50 : 500);
        if (r < 0 && errno != EINTR) return 1;
        if (r <= 0) continue;
        if (p[0].revents && input_read(usb_kick) < 0) { status("error", "The controls stopped answering"); return 1; }
        if (p[1].revents & POLLIN) {
            struct usb_functionfs_event ev[4];
            ssize_t n = read(ep0, ev, sizeof ev);
            for (int i = 0; n > 0 && i < (int)(n / (ssize_t)sizeof *ev); i++) {
                switch (ev[i].type) {
                case FUNCTIONFS_ENABLE: on = 1; asleep = 0; usb_kick(); break;
                case FUNCTIONFS_DISABLE: case FUNCTIONFS_UNBIND: on = 0; rumble(0, 0); break;
                case FUNCTIONFS_SUSPEND: asleep = 1; rumble(0, 0); break;     /* also what unplugging looks like */
                case FUNCTIONFS_RESUME: asleep = 0; break;
                case FUNCTIONFS_SETUP: usb_setup(&ev[i].u.setup); break;
                }
            }
            status(on && !asleep ? "connected" : "waiting", "");
        }
    }
    return 0;
}

/* ---------- Bluetooth: an LE gamepad, like an Xbox Series controller ---------- */
#ifdef HAVE_GIO
#include <gio/gio.h>
#include <glib-unix.h>

/* report 1, the controls (16 bytes): sticks 4 x u16, triggers 2 x 10 bits, hat,
   15 buttons, share; report 3, rumble (8 bytes): which motors, 4 strengths in
   percent, how long, pause, repeats */
static const unsigned char REPORT_MAP[] = {
    0x05, 0x01, 0x09, 0x05, 0xa1, 0x01, 0x85, 0x01,
    0x09, 0x01, 0xa1, 0x00, 0x09, 0x30, 0x09, 0x31, 0x15, 0x00, 0x27, 0xff, 0xff, 0x00, 0x00, 0x95, 0x02, 0x75, 0x10, 0x81, 0x02, 0xc0,
    0x09, 0x01, 0xa1, 0x00, 0x09, 0x32, 0x09, 0x35, 0x15, 0x00, 0x27, 0xff, 0xff, 0x00, 0x00, 0x95, 0x02, 0x75, 0x10, 0x81, 0x02, 0xc0,
    0x05, 0x02, 0x09, 0xc5, 0x15, 0x00, 0x26, 0xff, 0x03, 0x95, 0x01, 0x75, 0x0a, 0x81, 0x02,
    0x15, 0x00, 0x25, 0x00, 0x75, 0x06, 0x95, 0x01, 0x81, 0x03,
    0x05, 0x02, 0x09, 0xc4, 0x15, 0x00, 0x26, 0xff, 0x03, 0x95, 0x01, 0x75, 0x0a, 0x81, 0x02,
    0x15, 0x00, 0x25, 0x00, 0x75, 0x06, 0x95, 0x01, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x39, 0x15, 0x01, 0x25, 0x08, 0x35, 0x00, 0x46, 0x3b, 0x01, 0x66, 0x14, 0x00, 0x75, 0x04, 0x95, 0x01, 0x81, 0x42,
    0x75, 0x04, 0x95, 0x01, 0x15, 0x00, 0x25, 0x00, 0x35, 0x00, 0x45, 0x00, 0x65, 0x00, 0x81, 0x03,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x0f, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x0f, 0x81, 0x02,
    0x15, 0x00, 0x25, 0x00, 0x75, 0x01, 0x95, 0x01, 0x81, 0x03,
    0x05, 0x0c, 0x0a, 0xb2, 0x00, 0x15, 0x00, 0x25, 0x01, 0x95, 0x01, 0x75, 0x01, 0x81, 0x02,
    0x15, 0x00, 0x25, 0x00, 0x75, 0x07, 0x95, 0x01, 0x81, 0x03,
    0x05, 0x0f, 0x09, 0x21, 0x85, 0x03, 0xa1, 0x02,
    0x09, 0x97, 0x15, 0x00, 0x25, 0x01, 0x75, 0x04, 0x95, 0x01, 0x91, 0x02,
    0x15, 0x00, 0x25, 0x00, 0x75, 0x04, 0x95, 0x01, 0x91, 0x03,
    0x09, 0x70, 0x15, 0x00, 0x25, 0x64, 0x75, 0x08, 0x95, 0x04, 0x91, 0x02,
    0x09, 0x50, 0x66, 0x01, 0x10, 0x55, 0x0e, 0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02,
    0x09, 0xa7, 0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02,
    0x65, 0x00, 0x55, 0x00, 0x09, 0x7c, 0x15, 0x00, 0x26, 0xff, 0x00, 0x75, 0x08, 0x95, 0x01, 0x91, 0x02,
    0xc0, 0xc0,
};
static const unsigned char HID_INFO[] = {0x11, 0x01, 0x00, 0x03};      /* HID 1.11, may wake, connectable */
static const unsigned char REF_IN[] = {1, 1}, REF_OUT[] = {3, 2};      /* report number, input/output */

#define BT_ROOT "/org/ember/pad"
#define S_HID BT_ROOT "/hid"
#define S_BAT BT_ROOT "/battery"
#define UUID(x) "0000" x "-0000-1000-8000-00805f9b34fb"

static unsigned char bt_rep[16] = {0, 0x80, 0, 0x80, 0, 0x80, 0, 0x80}, bt_bat[1] = {100}, bt_out[8];

/* the services as BlueZ reads them. Everything a game's input could be read
   from needs an encrypted (paired) link */
typedef struct {
    const char *path, *iface, *uuid, *parent;           /* parent: "Service" or "Characteristic" */
    const char *flags[4];
    const unsigned char *val;
    size_t len;
} Attr;
#define I_SVC "org.bluez.GattService1"
#define I_CHR "org.bluez.GattCharacteristic1"
#define I_DSC "org.bluez.GattDescriptor1"
#define P_IN  S_HID "/report1"
#define P_OUT S_HID "/report3"
#define P_BAT S_BAT "/level"
static const Attr ATTRS[] = {
    {S_HID, I_SVC, UUID("1812"), NULL, {NULL}, NULL, 0},
    {S_HID "/info", I_CHR, UUID("2a4a"), S_HID, {"read"}, HID_INFO, sizeof HID_INFO},
    {S_HID "/map", I_CHR, UUID("2a4b"), S_HID, {"encrypt-read"}, REPORT_MAP, sizeof REPORT_MAP},
    {S_HID "/control", I_CHR, UUID("2a4c"), S_HID, {"write-without-response"}, NULL, 0},
    {P_IN, I_CHR, UUID("2a4d"), S_HID, {"encrypt-read", "encrypt-notify"}, bt_rep, sizeof bt_rep},
    {P_IN "/ref", I_DSC, UUID("2908"), P_IN, {"encrypt-read"}, REF_IN, sizeof REF_IN},
    {P_OUT, I_CHR, UUID("2a4d"), S_HID, {"encrypt-read", "encrypt-write", "write-without-response"}, bt_out, sizeof bt_out},
    {P_OUT "/ref", I_DSC, UUID("2908"), P_OUT, {"encrypt-read"}, REF_OUT, sizeof REF_OUT},
    {S_BAT, I_SVC, UUID("180f"), NULL, {NULL}, NULL, 0},
    {P_BAT, I_CHR, UUID("2a19"), S_BAT, {"read", "notify"}, bt_bat, sizeof bt_bat},
};
#define NATTRS (sizeof ATTRS / sizeof *ATTRS)

static const char BT_XML[] =
    "<node>"
    "<interface name='org.freedesktop.DBus.ObjectManager'><method name='GetManagedObjects'><arg type='a{oa{sa{sv}}}' direction='out'/></method></interface>"
    "<interface name='" I_SVC "'><property name='UUID' type='s' access='read'/><property name='Primary' type='b' access='read'/></interface>"
    "<interface name='" I_CHR "'><property name='UUID' type='s' access='read'/><property name='Service' type='o' access='read'/>"
    "<property name='Flags' type='as' access='read'/><property name='Value' type='ay' access='read'/>"
    "<method name='ReadValue'><arg type='a{sv}' direction='in'/><arg type='ay' direction='out'/></method>"
    "<method name='WriteValue'><arg type='ay' direction='in'/><arg type='a{sv}' direction='in'/></method>"
    "<method name='StartNotify'/><method name='StopNotify'/></interface>"
    "<interface name='" I_DSC "'><property name='UUID' type='s' access='read'/><property name='Characteristic' type='o' access='read'/>"
    "<property name='Flags' type='as' access='read'/>"
    "<method name='ReadValue'><arg type='a{sv}' direction='in'/><arg type='ay' direction='out'/></method></interface>"
    "<interface name='org.bluez.LEAdvertisement1'><property name='Type' type='s' access='read'/><property name='ServiceUUIDs' type='as' access='read'/>"
    "<property name='LocalName' type='s' access='read'/><property name='Appearance' type='q' access='read'/><property name='Discoverable' type='b' access='read'/>"
    "<method name='Release'/></interface>"
    "<interface name='org.bluez.Agent1'><method name='Release'/><method name='Cancel'/>"
    "<method name='RequestAuthorization'><arg type='o' direction='in'/></method>"
    "<method name='RequestConfirmation'><arg type='o' direction='in'/><arg type='u' direction='in'/></method>"
    "<method name='AuthorizeService'><arg type='o' direction='in'/><arg type='s' direction='in'/></method></interface>"
    "</node>";

static GDBusConnection *bus;
static GMainLoop *loop;
static const char *bt_name;
static char bt_under[80];                              /* the adapter's devices: /org/bluez/hci0/ */
static int bt_failed;

static GVariant *bytes(const unsigned char *v, size_t n) { return g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, v, n, 1); }

static const Attr *attr_at(const char *path, const char *iface) {
    for (size_t i = 0; i < NATTRS; i++) if (!strcmp(ATTRS[i].path, path) && !strcmp(ATTRS[i].iface, iface)) return &ATTRS[i];
    return NULL;
}

static GVariant *attr_prop(const Attr *a, const char *prop) {
    if (!strcmp(prop, "UUID")) return g_variant_new_string(a->uuid);
    if (!strcmp(prop, "Primary")) return g_variant_new_boolean(TRUE);
    if (!strcmp(prop, "Service") || !strcmp(prop, "Characteristic")) return g_variant_new_object_path(a->parent);
    if (!strcmp(prop, "Flags")) return g_variant_new_strv(a->flags, -1);
    return bytes(a->val, a->len);
}

static GVariant *managed_objects(void) {
    static const char *const SVC[] = {"UUID", "Primary", NULL}, *const CHR[] = {"UUID", "Service", "Flags", NULL},
                      *const DSC[] = {"UUID", "Characteristic", "Flags", NULL};
    GVariantBuilder all;
    g_variant_builder_init(&all, G_VARIANT_TYPE("a{oa{sa{sv}}}"));
    for (size_t i = 0; i < NATTRS; i++) {
        const Attr *a = &ATTRS[i];
        const char *const *p = !strcmp(a->iface, I_SVC) ? SVC : !strcmp(a->iface, I_CHR) ? CHR : DSC;
        g_variant_builder_open(&all, G_VARIANT_TYPE("{oa{sa{sv}}}"));
        g_variant_builder_add(&all, "o", a->path);
        g_variant_builder_open(&all, G_VARIANT_TYPE("a{sa{sv}}"));
        g_variant_builder_open(&all, G_VARIANT_TYPE("{sa{sv}}"));
        g_variant_builder_add(&all, "s", a->iface);
        g_variant_builder_open(&all, G_VARIANT_TYPE("a{sv}"));
        for (; *p; p++) g_variant_builder_add(&all, "{sv}", *p, attr_prop(a, *p));
        g_variant_builder_close(&all);
        g_variant_builder_close(&all);
        g_variant_builder_close(&all);
        g_variant_builder_close(&all);
    }
    return g_variant_new("(a{oa{sa{sv}}})", &all);
}

static GVariant *bluez_get(const char *path, const char *iface, const char *prop) {
    GVariant *r = g_dbus_connection_call_sync(bus, "org.bluez", path, "org.freedesktop.DBus.Properties", "Get",
                                              g_variant_new("(ss)", iface, prop), G_VARIANT_TYPE("(v)"), 0, 3000, NULL, NULL);
    if (!r) return NULL;
    GVariant *v = NULL;
    g_variant_get(r, "(v)", &v);
    g_variant_unref(r);
    return v;
}

static int bluez_bool(const char *path, const char *prop) {
    GVariant *v = bluez_get(path, "org.bluez.Device1", prop);
    int on = v && g_variant_is_of_type(v, G_VARIANT_TYPE_BOOLEAN) && g_variant_get_boolean(v);
    if (v) g_variant_unref(v);
    return on;
}

static char bt_host[256];                              /* the computer playing, "" = none */
static double bt_save_at;                             /* then: keep the pairings on the card */

/* a computer came or went, or finished pairing */
static void bt_device(const char *dev) {
    int con = bluez_bool(dev, "Connected"), paired = bluez_bool(dev, "Paired");
    note(dev + strlen(bt_under), con ? paired ? "connected, paired" : "connected, not paired" : "disconnected");
    if (con && paired) {
        if (bt_host[0] && strcmp(bt_host, dev)) return;
        /* not only when the mode ends: it may end by turning the handheld off,
           and after an update the card's copy is all there is */
        if (!bt_host[0]) bt_save_at = now() + 3;
        snprintf(bt_host, sizeof bt_host, "%s", dev);
        GVariant *v = bluez_get(dev, "org.bluez.Device1", "Alias");
        status("connected", v && g_variant_is_of_type(v, G_VARIANT_TYPE_STRING) ? g_variant_get_string(v, NULL) : "");
        if (v) g_variant_unref(v);
    } else if (!strcmp(bt_host, dev)) {
        bt_host[0] = 0;
        rumble(0, 0);
        status("waiting", "");
    }
}

static void bt_changed(GDBusConnection *c, const char *from, const char *path, const char *iface, const char *sig, GVariant *args, gpointer d) {
    (void)c; (void)from; (void)iface; (void)sig; (void)d;
    const char *which;
    GVariant *props;
    g_variant_get(args, "(&s@a{sv}@as)", &which, &props, NULL);
    GVariant *a = g_variant_lookup_value(props, "Connected", NULL), *b = g_variant_lookup_value(props, "Paired", NULL);
    if (!strcmp(which, "org.bluez.Device1") && (a || b) && !strncmp(path, bt_under, strlen(bt_under))) bt_device(path);
    if (a) g_variant_unref(a);
    if (b) g_variant_unref(b);
    g_variant_unref(props);
}

static void bt_call(GDBusConnection *c, const char *from, const char *path, const char *iface, const char *method, GVariant *args, GDBusMethodInvocation *inv, gpointer d) {
    (void)c; (void)from; (void)d;
    if (!strcmp(method, "GetManagedObjects")) { g_dbus_method_invocation_return_value(inv, managed_objects()); return; }
    const Attr *a = attr_at(path, iface);
    if (a && !strcmp(method, "ReadValue")) {
        GVariant *o = g_variant_get_child_value(args, 0);
        guint16 off = 0;                               /* long values are read in pieces */
        g_variant_lookup(o, "offset", "q", &off);
        g_variant_unref(o);
        if (off > a->len) g_dbus_method_invocation_return_dbus_error(inv, "org.bluez.Error.InvalidOffset", "past the end");
        else g_dbus_method_invocation_return_value(inv, g_variant_new("(@ay)", bytes(a->val + off, a->len - off)));
        return;
    }
    if (a && !strcmp(method, "WriteValue") && !strcmp(path, P_OUT)) {
        GVariant *v = g_variant_get_child_value(args, 0);
        gsize n = 0;
        const unsigned char *b = g_variant_get_fixed_array(v, &n, 1);
        if (n >= 5) {
            int s = b[0] & 2 ? b[3] : 0, w = b[0] & 1 ? b[4] : 0;      /* percent; the trigger motors we don't have */
            rumble((s > 100 ? 100 : s) * 655, (w > 100 ? 100 : w) * 655);
        }
        g_variant_unref(v);
    }
    /* pairing: anyone may while this is on and no computer plays yet, as with
       a controller in pairing mode */
    if (!strcmp(method, "RequestAuthorization") || !strcmp(method, "RequestConfirmation")) {
        const char *dev = "";
        GVariant *v = g_variant_get_child_value(args, 0);
        dev = g_variant_get_string(v, NULL);
        int ok = !bt_host[0] || !strcmp(bt_host, dev);
        note(dev, ok ? "may pair" : "refused: another device is connected");
        g_variant_unref(v);
        if (!ok) { g_dbus_method_invocation_return_dbus_error(inv, "org.bluez.Error.Rejected", "in use"); return; }
    }
    g_dbus_method_invocation_return_value(inv, NULL);
}

static GVariant *bt_prop(GDBusConnection *c, const char *from, const char *path, const char *iface, const char *prop, GError **err, gpointer d) {
    (void)c; (void)from; (void)err; (void)d;
    const Attr *a = attr_at(path, iface);
    if (a) return attr_prop(a, prop);
    static const char *const uuids[] = {UUID("1812"), NULL};
    if (!strcmp(prop, "Type")) return g_variant_new_string("peripheral");
    if (!strcmp(prop, "ServiceUUIDs")) return g_variant_new_strv(uuids, -1);
    if (!strcmp(prop, "LocalName")) return g_variant_new_string(bt_name);
    if (!strcmp(prop, "Appearance")) return g_variant_new_uint16(0x03c4);        /* gamepad */
    return g_variant_new_boolean(TRUE);                                           /* Discoverable */
}

static void bt_notify(const char *path, const unsigned char *v, size_t n) {
    GVariantBuilder b;
    g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&b, "{sv}", "Value", bytes(v, n));
    g_dbus_connection_emit_signal(bus, NULL, path, "org.freedesktop.DBus.Properties", "PropertiesChanged",
                                  g_variant_new("(sa{sv}as)", I_CHR, &b, NULL), NULL);
}

/* the controls as they are now, at most every 8 ms: the radio takes one round
   in 7.5-11.25 ms, and faster changes (sticks) would queue up and lag */
#define BT_GAP 0.008
static double bt_sent;
static guint bt_timer;
static gboolean bt_send(gpointer d) {
    (void)d;
    bt_timer = 0;
    Pad p;
    pad_state(&p);
    unsigned char r[16] = {0};
    const int ax[4] = {p.lx, -p.ly, p.rx, -p.ry};
    for (int a = 0; a < 4; a++) {
        int v = ax[a] + 32768;
        if (v > 65535) v = 65535;
        r[a * 2] = (unsigned char)(v & 0xff);
        r[a * 2 + 1] = (unsigned char)(v >> 8);
    }
    if (p.lt) { r[8] = 0xff; r[9] = 0x03; }
    if (p.rt) { r[10] = 0xff; r[11] = 0x03; }
    int x = !!(p.btn & P_RIGHT) - !!(p.btn & P_LEFT), y = !!(p.btn & P_DOWN) - !!(p.btn & P_UP);
    static const unsigned char HAT[3][3] = {{8, 1, 2}, {7, 0, 3}, {6, 5, 4}};      /* [y + 1][x + 1], 1 = up, clockwise */
    r[12] = HAT[y + 1][x + 1];
    static const struct { unsigned btn; int bit; } MAP[] = {
        {P_A, 0}, {P_B, 1}, {P_X, 3}, {P_Y, 4}, {P_LB, 6}, {P_RB, 7}, {P_BACK, 10}, {P_START, 11}, {P_GUIDE, 12}, {P_LS, 13}, {P_RS, 14},
    };
    for (size_t i = 0; i < sizeof MAP / sizeof *MAP; i++) if (p.btn & MAP[i].btn) r[13 + MAP[i].bit / 8] |= (unsigned char)(1 << MAP[i].bit % 8);
    if (memcmp(r, bt_rep, sizeof r)) {
        memcpy(bt_rep, r, sizeof r);
        bt_sent = now();
        bt_notify(P_IN, bt_rep, sizeof bt_rep);
    }
    return G_SOURCE_REMOVE;
}
static void bt_kick(void) {
    if (bt_timer) return;
    double left = bt_sent + BT_GAP - now();
    if (left <= 0) bt_send(NULL);
    else bt_timer = g_timeout_add((guint)(left * 1000) + 1, bt_send, NULL);
}

static gboolean bt_input(gint fd, GIOCondition cond, gpointer d) {
    (void)fd; (void)cond; (void)d;
    if (input_read(bt_kick) == 0) return G_SOURCE_CONTINUE;
    status("error", "The controls stopped answering");
    bt_failed = 1;
    g_main_loop_quit(loop);
    return G_SOURCE_REMOVE;
}

static gboolean bt_tick(gpointer d) {
    (void)d;
    if (quit || chord_done()) { g_main_loop_quit(loop); return G_SOURCE_REMOVE; }
    if (bt_save_at && now() >= bt_save_at) {
        bt_save_at = 0;
        if (system("ember-bt save &") != 0) note("pairings", "not saved");
    }
    static int n;
    /* until the first report, a computer takes the sticks for pushed to the
       top left (0), and it may not be listening yet when it connects: the
       controls as they are, again each half second. No change costs nothing */
    if (n % 5 == 0 && bt_host[0]) bt_notify(P_IN, bt_rep, sizeof bt_rep);
    if (n++ % 600 == 0) {                               /* the battery, once a minute */
        glob_t g;
        if (glob("/sys/class/power_supply/*/capacity", 0, NULL, &g) == 0) {
            FILE *f = fopen(g.gl_pathv[0], "r");
            int v;
            if (f) {
                if (fscanf(f, "%d", &v) == 1 && v >= 0 && v <= 100 && v != bt_bat[0]) { bt_bat[0] = (unsigned char)v; bt_notify(P_BAT, bt_bat, 1); }
                fclose(f);
            }
            globfree(&g);
        }
    }
    return G_SOURCE_CONTINUE;
}

static void bt_registered(GObject *o, GAsyncResult *res, gpointer what) {
    (void)o;
    GError *e = NULL;
    GVariant *r = g_dbus_connection_call_finish(bus, res, &e);
    if (r) { g_variant_unref(r); fprintf(stderr, "gamepad: %s ready\n", (const char *)what); return; }
    fprintf(stderr, "gamepad: %s: %s\n", (const char *)what, e->message);
    g_error_free(e);
    status("error", "Bluetooth can't act as a controller");
    bt_failed = 1;
    g_main_loop_quit(loop);
}

static void bluez_call(const char *path, const char *iface, const char *method, GVariant *args, const char *what) {
    g_dbus_connection_call(bus, "org.bluez", path, iface, method, args, NULL, 0, 15000, NULL, bt_registered, (gpointer)what);
}

static int adapter_set(const char *path, const char *prop) {
    GError *e = NULL;
    GVariant *r = g_dbus_connection_call_sync(bus, "org.bluez", path, "org.freedesktop.DBus.Properties", "Set",
                                              g_variant_new("(ssv)", "org.bluez.Adapter1", prop, g_variant_new_boolean(TRUE)), NULL, 0, 10000, NULL, &e);
    if (r) { g_variant_unref(r); return 0; }
    fprintf(stderr, "gamepad: %s: %s\n", prop, e->message);
    g_error_free(e);
    return -1;
}

static int run_bt(const char *adapter, const char *name) {
    static const GDBusInterfaceVTable VT = {bt_call, bt_prop, NULL, {0}};
    char path[64];
    snprintf(path, sizeof path, "/org/bluez/%s", adapter);
    bt_name = name;
    GError *e = NULL;
    bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, &e);
    if (!bus || adapter_set(path, "Powered") != 0 || adapter_set(path, "Pairable") != 0) {
        if (e) fprintf(stderr, "gamepad: %s\n", e->message);
        status("error", "Bluetooth isn't available");
        return 1;
    }
    GDBusNodeInfo *xml = g_dbus_node_info_new_for_xml(BT_XML, NULL);
    struct { const char *path, *iface; } own[] = {
        {BT_ROOT, "org.freedesktop.DBus.ObjectManager"}, {BT_ROOT "/advert", "org.bluez.LEAdvertisement1"}, {BT_ROOT "/agent", "org.bluez.Agent1"}};
    int ok = 1;
    for (size_t i = 0; i < sizeof own / sizeof *own; i++)
        ok &= g_dbus_connection_register_object(bus, own[i].path, g_dbus_node_info_lookup_interface(xml, own[i].iface), &VT, NULL, NULL, NULL) != 0;
    for (size_t i = 0; i < NATTRS; i++)
        ok &= g_dbus_connection_register_object(bus, ATTRS[i].path, g_dbus_node_info_lookup_interface(xml, ATTRS[i].iface), &VT, NULL, NULL, NULL) != 0;
    if (!ok) { status("error", "Bluetooth can't act as a controller"); return 1; }

    loop = g_main_loop_new(NULL, FALSE);
    snprintf(bt_under, sizeof bt_under, "%s/", path);
    g_dbus_connection_signal_subscribe(bus, "org.bluez", "org.freedesktop.DBus.Properties", "PropertiesChanged", NULL, "org.bluez.Device1", 0, bt_changed, NULL, NULL);
    GVariantBuilder none;
    g_variant_builder_init(&none, G_VARIANT_TYPE("a{sv}"));
    bluez_call("/org/bluez", "org.bluez.AgentManager1", "RegisterAgent", g_variant_new("(os)", BT_ROOT "/agent", "NoInputNoOutput"), "pairing agent");
    bluez_call("/org/bluez", "org.bluez.AgentManager1", "RequestDefaultAgent", g_variant_new("(o)", BT_ROOT "/agent"), "default agent");
    bluez_call(path, "org.bluez.GattManager1", "RegisterApplication", g_variant_new("(oa{sv})", BT_ROOT, &none), "controller service");
    g_variant_builder_init(&none, G_VARIANT_TYPE("a{sv}"));
    bluez_call(path, "org.bluez.LEAdvertisingManager1", "RegisterAdvertisement", g_variant_new("(oa{sv})", BT_ROOT "/advert", &none), "advertisement");
    status("waiting", "");
    g_unix_fd_add(in_fd, G_IO_IN | G_IO_ERR | G_IO_HUP, bt_input, NULL);
    g_timeout_add(100, bt_tick, NULL);
    g_main_loop_run(loop);
    return bt_failed;
}
#endif

static void on_signal(int s) { (void)s; quit = 1; }

int main(int argc, char **argv) {
    setvbuf(stderr, NULL, _IOLBF, 0);
    int n = argc;
    for (; n > 1 && !strncmp(argv[n - 1], "--", 2); n--) {
        if (!strcmp(argv[n - 1], "--places")) by_place = 1;
        else if (!strcmp(argv[n - 1], "--dpad-stick")) dpad_stick = 1;
        else break;
    }
    int usb = n == 5 && !strcmp(argv[1], "usb"), bt = n == 4 && !strcmp(argv[1], "bt");
    if (!usb && !bt) {
        fprintf(stderr, "usage: ember-gamepadd usb FFS_DIR GADGET_DIR UDC | bt ADAPTER NAME  [--places] [--dpad-stick]\n");
        return 2;
    }
    mode_name = argv[1];
    if (getenv("EMBER_GAMEPAD_STATUS")) status_file = getenv("EMBER_GAMEPAD_STATUS");      /* dev aid */
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGPIPE, SIG_IGN);
    if (input_open() != 0) { status("error", "The controls aren't available"); return 1; }
    pthread_t t;
    if (pthread_create(&t, NULL, rumble_thread, NULL)) return 1;
    int r = 1;
    if (usb) r = run_usb(argv[2], argv[3], argv[4]);
#ifdef HAVE_GIO
    else r = run_bt(argv[2], argv[3]);
#else
    else status("error", "This build has no Bluetooth controller mode");
#endif
    rumble(0, 0);
    usleep(50000);                    /* the motor's stop goes out */
    /* the other threads may be waiting on the USB port: don't wait for them */
    _exit(r);
}
