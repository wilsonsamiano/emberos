/* ember-cec - lets a TV's remote control work Ember OS over HDMI (HDMI-CEC).
 *
 * The kernel's CEC framework does the protocol; this tells it who we are and
 * answers the few questions it leaves to the device:
 *   - claims a "playback device" address named "Ember OS", asking the kernel
 *     to turn the remote's key presses into key events (an input device that
 *     ember-padd plays as the built-in pad)
 *   - when a TV appears on the HDMI port: wakes it and asks it to show us
 *     (Image View On + Active Source)
 *   - answers "are you on?", "who is showing?", "is your menu open?" (some TVs
 *     only pass on remote keys once a device says its menu is active), and
 *     says "not supported" to anything else asked of it, as CEC requires
 *     (Samsung TVs wait on an answer before they treat a device as working)
 *   - LG TVs (SimpLink) pass the remote on only to a device that gives LG's
 *     vendor id and answers their own greeting: done once the TV says it is one
 * Its state goes to /run/ember-cec: "tv" (a TV answered), "no tv" or "none"
 * (no CEC on this device).
 *
 * usage: ember-cec [/dev/cec0]
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/cec.h>
#include <linux/cec-funcs.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static int fd = -1;
static __u16 my_pa = CEC_PHYS_ADDR_INVALID;
static int active;                           /* we told the TV to show us */
static __u32 vendor = CEC_VENDOR_ID_NONE;    /* who we say made us: LG on an LG TV */
static int lg_ready;                         /* the LG TV and we have greeted each other */
static long long show_at;                    /* when to say again that we are showing (ms), 0 = not */
static int logged;                           /* messages logged for this TV */

#define VENDOR_LG       0x00e091
/* LG's vendor commands, the first byte after the opcode */
#define LG_INIT         0x01
#define LG_ACK_INIT     0x02                 /* + the kind of device */
#define LG_POWER_ON     0x03
#define LG_CONNECT      0x04
#define LG_DEVICE_MODE  0x05                 /* + the kind of device */
#define LG_RECONNECT    0x0b
#define LG_POWER_STATUS 0xa0
#define LG_KIND_RECORDER 0x05                /* what LG TVs pass their keys to */
#define LG_DECK_SHOWING 0x20                 /* LG's own deck status: the source on screen */

static long long now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000LL + t.tv_nsec / 1000000;
}

static void state(const char *s) {
    FILE *f = fopen("/run/ember-cec.tmp", "w");
    if (!f) return;
    fprintf(f, "%s\n", s);
    fclose(f);
    rename("/run/ember-cec.tmp", "/run/ember-cec");
}

static int send(struct cec_msg *m) {
    m->timeout = 0;
    m->reply = 0;
    if (ioctl(fd, CEC_TRANSMIT, m) < 0) return -1;
    return 0;
}

/* Sent until it gets through. Right after we announce ourselves a TV (Samsung
 * especially) fills the bus with questions about us, and the HDMI block then
 * fails a send at once; the kernel's own retries come within a millisecond
 * and fail the same way. A TV that is not there does not acknowledge (NACK):
 * no point going on then. Returns 1 if the TV took it. */
static int send_sure(const struct cec_msg *msg) {
    int nacks = 0;
    for (int tries = 0; tries < 8; tries++) {
        struct cec_msg m = *msg;
        if (send(&m) == 0) {
            if (m.tx_status & CEC_TX_STATUS_OK) return 1;
            if ((m.tx_status & CEC_TX_STATUS_NACK) && ++nacks >= 2) return 0;
        }
        usleep(250000);
    }
    return 0;
}

static int my_la(void) {
    struct cec_log_addrs la;
    memset(&la, 0, sizeof la);
    if (ioctl(fd, CEC_ADAP_G_LOG_ADDRS, &la) < 0 || !la.num_log_addrs || la.log_addr[0] == CEC_LOG_ADDR_INVALID) return -1;
    return la.log_addr[0];
}

/* the TV comes on (if it was in standby) and switches to our input */
static void show_us(void) {
    struct cec_msg m;
    int la = my_la();
    if (la < 0 || my_pa == CEC_PHYS_ADDR_INVALID) return;
    cec_msg_init(&m, la, CEC_LOG_ADDR_TV);
    cec_msg_image_view_on(&m);
    int tv = send_sure(&m);
    cec_msg_init(&m, la, CEC_LOG_ADDR_BROADCAST);
    cec_msg_active_source(&m, my_pa);
    send_sure(&m);
    active = 1;
    cec_msg_init(&m, la, CEC_LOG_ADDR_TV);       /* an LG? (its answer: on_message) */
    cec_msg_give_device_vendor_id(&m, 0);
    if (tv) send_sure(&m);
    state(tv ? "tv" : "no tv");
    fprintf(stderr, "cec: %s (address %x.%x.%x.%x, device %d)\n", tv ? "TV answered, asked it to show us" : "no TV answered",
            my_pa >> 12, (my_pa >> 8) & 15, (my_pa >> 4) & 15, my_pa & 15, la);
}

static void configure(void) {
    struct cec_caps caps;
    memset(&caps, 0, sizeof caps);
    if (ioctl(fd, CEC_ADAP_G_CAPS, &caps) == 0)
        fprintf(stderr, "cec: %s (%s)%s\n", caps.name, caps.driver, caps.capabilities & CEC_CAP_RC ? ", remote keys" : "");
    __u32 mode = CEC_MODE_INITIATOR | CEC_MODE_FOLLOWER;
    if (ioctl(fd, CEC_S_MODE, &mode) < 0) perror("cec: mode");
    struct cec_log_addrs la;
    memset(&la, 0, sizeof la);
    ioctl(fd, CEC_ADAP_S_LOG_ADDRS, &la);       /* (clears an earlier setup) */
    memset(&la, 0, sizeof la);
    la.cec_version = CEC_OP_CEC_VERSION_1_4;
    la.vendor_id = vendor;
    snprintf(la.osd_name, sizeof la.osd_name, "Ember OS");
    la.num_log_addrs = 1;
    la.log_addr_type[0] = CEC_LOG_ADDR_TYPE_PLAYBACK;
    la.primary_device_type[0] = CEC_OP_PRIM_DEVTYPE_PLAYBACK;
    la.all_device_types[0] = CEC_OP_ALL_DEVTYPE_PLAYBACK;
    la.flags = CEC_LOG_ADDRS_FL_ALLOW_RC_PASSTHRU;    /* the remote's keys as key events */
    if (ioctl(fd, CEC_ADAP_S_LOG_ADDRS, &la) < 0) perror("cec: claiming an address");
}

static void send_power(int la, int to, __u8 status) {
    struct cec_msg m;
    cec_msg_init(&m, la, to);
    cec_msg_report_power_status(&m, status);
    send(&m);
}

static void send_lg(int la, int to, __u8 cmd, __u8 arg) {
    struct cec_msg m;
    __u8 b[2] = {cmd, arg};
    cec_msg_init(&m, la, to);
    cec_msg_vendor_command(&m, 2, b);
    send(&m);
}

static void send_deck(int la, int to) {
    struct cec_msg m;
    cec_msg_init(&m, la, to);
    cec_msg_deck_status(&m, active ? LG_DECK_SHOWING : CEC_OP_DECK_INFO_STOP);
    send(&m);
}

/* an LG TV's own commands (SimpLink), answered as LG's players do. Returns 0
 * for one we don't know. */
static int on_lg(const struct cec_msg *in, int la, int from) {
    if (in->len < 3) return 0;
    switch (in->msg[2]) {
    case LG_INIT:
        if (!active) send_power(la, from, CEC_OP_POWER_STATUS_STANDBY);
        send_lg(la, from, LG_ACK_INIT, LG_KIND_RECORDER);
        lg_ready = 1;
        return 1;
    case LG_POWER_ON:                         /* it wants to show us */
        active = lg_ready = 1;
        send_power(la, from, CEC_OP_POWER_STATUS_TO_ON);
        show_at = now_ms() + 3000;            /* (once it has changed input) */
        return 1;
    case LG_CONNECT:
        lg_ready = 1;
        send_lg(la, from, LG_DEVICE_MODE, CEC_OP_PRIM_DEVTYPE_RECORD);
        if (active) {
            send_deck(la, from);
            send_power(la, from, CEC_OP_POWER_STATUS_ON);
        }
        return 1;
    case LG_RECONNECT:
    case LG_POWER_STATUS:
        send_power(la, from, CEC_OP_POWER_STATUS_TO_ON);
        return 1;
    }
    return 0;
}

static void on_message(struct cec_msg *in) {
    if (logged < 60) {                        /* what this TV says, for when its remote doesn't work */
        logged++;
        fprintf(stderr, "cec: got");
        for (unsigned i = 0; i < in->len && i < CEC_MAX_MSG_SIZE; i++) fprintf(stderr, " %02x", in->msg[i]);
        fprintf(stderr, "\n");
    }
    int la = my_la();
    if (la < 0 || in->len < 2) return;
    struct cec_msg m;
    int from = cec_msg_initiator(in), lg = vendor == VENDOR_LG && from == CEC_LOG_ADDR_TV;
    switch (cec_msg_opcode(in)) {
    case CEC_MSG_GIVE_DEVICE_POWER_STATUS:
        /* (an LG TV is confused by a device that is on but not showing) */
        send_power(la, from, lg && !active ? CEC_OP_POWER_STATUS_STANDBY : CEC_OP_POWER_STATUS_ON);
        break;
    case CEC_MSG_DEVICE_VENDOR_ID: {
        if (from != CEC_LOG_ADDR_TV || in->len < 5) break;
        __u32 tv = (in->msg[2] << 16) | (in->msg[3] << 8) | in->msg[4];
        __u32 want = tv == VENDOR_LG ? VENDOR_LG : CEC_VENDOR_ID_NONE;
        if (want == vendor) break;
        fprintf(stderr, "cec: the TV's maker is %06x%s\n", tv, want == VENDOR_LG ? ": an LG, greeting it as one" : "");
        vendor = want;
        lg_ready = 0;
        my_pa = CEC_PHYS_ADDR_INVALID;        /* (so the new setup's event shows us again) */
        configure();
        break;
    }
    case CEC_MSG_VENDOR_COMMAND:
        if (lg && on_lg(in, la, from)) break;
        if (cec_msg_is_broadcast(in)) break;
        cec_msg_init(&m, la, from);
        cec_msg_feature_abort(&m, CEC_MSG_VENDOR_COMMAND, CEC_OP_ABORT_UNRECOGNIZED_OP);
        send(&m);
        break;
    case CEC_MSG_GIVE_DECK_STATUS:
        if (lg) { send_deck(la, from); break; }
        cec_msg_init(&m, la, from);
        cec_msg_feature_abort(&m, CEC_MSG_GIVE_DECK_STATUS, CEC_OP_ABORT_UNRECOGNIZED_OP);
        send(&m);
        break;
    case CEC_MSG_REQUEST_ACTIVE_SOURCE:
        if (lg && !lg_ready) { send_lg(la, from, LG_ACK_INIT, LG_KIND_RECORDER); lg_ready = 1; }
        if (!active) break;
        cec_msg_init(&m, la, CEC_LOG_ADDR_BROADCAST);
        cec_msg_active_source(&m, my_pa);
        send(&m);
        break;
    case CEC_MSG_SET_STREAM_PATH: {
        __u16 pa = (in->msg[2] << 8) | in->msg[3];
        if (pa != my_pa) { active = 0; break; }
        active = 1;
        cec_msg_init(&m, la, CEC_LOG_ADDR_BROADCAST);
        cec_msg_active_source(&m, my_pa);
        send(&m);
        break;
    }
    case CEC_MSG_ACTIVE_SOURCE: {             /* another device took over */
        __u16 pa = (in->msg[2] << 8) | in->msg[3];
        if (pa != my_pa) active = 0;
        break;
    }
    case CEC_MSG_MENU_REQUEST:
        cec_msg_init(&m, la, from);
        cec_msg_menu_status(&m, CEC_OP_MENU_STATE_ACTIVATED);
        send(&m);
        break;
    case CEC_MSG_STANDBY:
        lg_ready = 0;
        break;
    case CEC_MSG_USER_CONTROL_PRESSED:        /* the kernel makes these key events */
    case CEC_MSG_USER_CONTROL_RELEASED:
    case CEC_MSG_FEATURE_ABORT:
    case CEC_MSG_ROUTING_CHANGE:              /* (and answers to questions: never aborted) */
    case CEC_MSG_REPORT_POWER_STATUS:
    case CEC_MSG_SET_OSD_NAME:
    case CEC_MSG_CEC_VERSION:
    case CEC_MSG_MENU_STATUS:
    case CEC_MSG_DECK_STATUS:
    case CEC_MSG_REPORT_AUDIO_STATUS:
    case CEC_MSG_SET_SYSTEM_AUDIO_MODE:
    case CEC_MSG_SYSTEM_AUDIO_MODE_STATUS:
        break;
    default:
        /* asked something we do not do: say so, as CEC requires (never to a
         * broadcast, a reply, or from "unregistered") */
        if (cec_msg_is_broadcast(in) || (in->flags & CEC_MSG_FL_REPLY_TO_FOLLOWERS) || from == CEC_LOG_ADDR_UNREGISTERED) break;
        if (in->sequence) break;                  /* a reply to something we sent */
        cec_msg_init(&m, la, from);
        cec_msg_feature_abort(&m, cec_msg_opcode(in), CEC_OP_ABORT_UNRECOGNIZED_OP);
        send(&m);
        break;
    }
}

int main(int argc, char **argv) {
    const char *dev = argc > 1 ? argv[1] : "/dev/cec0";
    setvbuf(stderr, NULL, _IOLBF, 0);
    for (int tries = 0; (fd = open(dev, O_RDWR | O_CLOEXEC)) < 0; tries++) {
        if (tries >= 20) {
            fprintf(stderr, "cec: no %s: this device or kernel has no HDMI-CEC\n", dev);
            state("none");
            return 0;
        }
        sleep(1);
    }
    configure();
    state("no tv");
    for (;;) {
        struct pollfd p = {fd, POLLIN | POLLPRI, 0};
        long long wait = show_at ? show_at - now_ms() : -1;
        if (show_at && wait < 0) wait = 0;
        if (poll(&p, 1, (int)wait) < 0) { if (errno == EINTR) continue; break; }
        if (show_at && now_ms() >= show_at) {
            int la = my_la();
            show_at = 0;
            if (la >= 0 && active && my_pa != CEC_PHYS_ADDR_INVALID) {
                struct cec_msg m;
                cec_msg_init(&m, la, CEC_LOG_ADDR_BROADCAST);
                cec_msg_active_source(&m, my_pa);
                send_sure(&m);
            }
        }
        if (p.revents & POLLPRI) {
            struct cec_event ev;
            memset(&ev, 0, sizeof ev);
            /* the device is opened blocking (sends wait for their result), so
             * only take an event while one is waiting: a blocking DQEVENT on
             * an empty queue would stop us reading the TV's messages */
            for (struct pollfd q = {fd, POLLPRI, 0}; poll(&q, 1, 0) > 0 && (q.revents & POLLPRI) && ioctl(fd, CEC_DQEVENT, &ev) == 0;) {
                if (ev.event != CEC_EVENT_STATE_CHANGE) continue;
                __u16 pa = ev.state_change.phys_addr;
                int configured = ev.state_change.log_addr_mask != 0;
                if (pa == CEC_PHYS_ADDR_INVALID || !configured) {
                    if (my_pa != CEC_PHYS_ADDR_INVALID) fprintf(stderr, "cec: HDMI unplugged\n");
                    my_pa = CEC_PHYS_ADDR_INVALID;
                    active = lg_ready = logged = 0;
                    show_at = 0;
                    state("no tv");
                } else if (pa != my_pa) {
                    my_pa = pa;
                    show_us();
                }
            }
        }
        if (p.revents & POLLIN) {
            struct cec_msg m;
            memset(&m, 0, sizeof m);
            m.timeout = 1;
            if (ioctl(fd, CEC_RECEIVE, &m) == 0) on_message(&m);
        }
        if (p.revents & (POLLERR | POLLHUP | POLLNVAL)) break;
    }
    close(fd);
    return 1;
}
