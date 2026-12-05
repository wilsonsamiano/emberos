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
#include <unistd.h>

static int fd = -1;
static __u16 my_pa = CEC_PHYS_ADDR_INVALID;
static int active;                           /* we told the TV to show us */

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
    la.vendor_id = CEC_VENDOR_ID_NONE;
    snprintf(la.osd_name, sizeof la.osd_name, "Ember OS");
    la.num_log_addrs = 1;
    la.log_addr_type[0] = CEC_LOG_ADDR_TYPE_PLAYBACK;
    la.primary_device_type[0] = CEC_OP_PRIM_DEVTYPE_PLAYBACK;
    la.all_device_types[0] = CEC_OP_ALL_DEVTYPE_PLAYBACK;
    la.flags = CEC_LOG_ADDRS_FL_ALLOW_RC_PASSTHRU;    /* the remote's keys as key events */
    if (ioctl(fd, CEC_ADAP_S_LOG_ADDRS, &la) < 0) perror("cec: claiming an address");
}

static void on_message(struct cec_msg *in) {
    int la = my_la();
    if (la < 0) return;
    struct cec_msg m;
    int from = cec_msg_initiator(in);
    switch (cec_msg_opcode(in)) {
    case CEC_MSG_GIVE_DEVICE_POWER_STATUS:
        cec_msg_init(&m, la, from);
        cec_msg_report_power_status(&m, CEC_OP_POWER_STATUS_ON);
        send(&m);
        break;
    case CEC_MSG_REQUEST_ACTIVE_SOURCE:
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
    case CEC_MSG_USER_CONTROL_PRESSED:        /* the kernel makes these key events */
    case CEC_MSG_USER_CONTROL_RELEASED:
    case CEC_MSG_FEATURE_ABORT:
    case CEC_MSG_STANDBY:                     /* (and answers to questions: never aborted) */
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
        if (poll(&p, 1, -1) < 0) { if (errno == EINTR) continue; break; }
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
                    active = 0;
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
