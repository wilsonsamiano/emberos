/* ---------- USB drive, play without a router, network details (handhelds) ----------
 *
 * - Settings > Network > Use the card on a computer: the games card shows up
 *   on a PC as a USB drive, a second card as another one (ember-usbdrive, a configfs mass-storage gadget on
 *   the USB-C port). The launcher writes /run/ember-usbdrive-want and quits so
 *   nothing of Ember has the card open; ember-session starts the drive and the
 *   launcher comes back on this screen only. B gives the card back and
 *   restarts the launcher, so new games show up at once.
 * - Settings > Network > Play without a router: the handheld becomes a Wi-Fi
 *   network (ember-wifi hotspot) the other players join, then Play together
 *   works as at home. The name and password stay the same until X makes new
 *   ones; phones can scan the code to join.
 * - Settings > Network > Network details: address, router, signal, the Wi-Fi
 *   radio in use (built-in or a USB dongle) and its MAC address.
 * - Settings > Network > Device name: shown on routers, on PCs (file sharing)
 *   and to other players. DATA/hostname, applied by S05roms at start-up.
 * Included by main.c after the Settings code.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_DESKTOP
#include <ifaddrs.h>
#include <net/if.h>
#include <arpa/inet.h>

/* ---- USB drive ---- */
#define USB_STATE "/run/ember-usbdrive"
#define USB_WANT  "/run/ember-usbdrive-want"
#define USB_ERR   "/run/ember-usbdrive.err"
static Uint32 usb_stop_at;

/* the second card is on the computer too (the file holds its device) */
static int usb_two(void) {
    char l[64] = "";
    FILE *f = fopen(RP(USB_STATE), "r");
    if (f) { if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f); }
    return l[0] == '/';
}

static int usb_active(void) { return access(RP(USB_STATE), F_OK) == 0; }

static void usbdrive_open(void) { usb_stop_at = 0; G.screen = SCR_USBDRIVE; }

/* at start-up: straight to the USB screen while the card is on a computer,
   or say why it didn't start */
static void usbdrive_boot(void) {
    if (usb_active()) { G.screen = SCR_USBDRIVE; return; }
    FILE *f = fopen(RP(USB_ERR), "r");
    if (!f) return;
    char m[160] = "";
    if (!fgets(m, sizeof m, f)) m[0] = 0;
    fclose(f);
    unlink(RP(USB_ERR));
    trim(m);
    if (m[0]) { toast(m); G.toast_until = SDL_GetTicks() + 6000; }
}

/* where your own files go: folders at the top of the card (S05roms makes them) */
static void usb_folders(int y) {
    static const char *const F[][2] = {
        {"music", "Your music"}, {"videos", "Movies and videos"}, {"photos", "Your pictures"},
        {"update", "Ember OS update (.img.xz file)"},
    };
    int x = SCREEN_W / 2 - 180;
    for (int i = 0; i < 4; i++) {
        draw_text(G.f_small, F[i][0], x, y + i * 26, C_ACCENT2, 0, 100);
        draw_text(G.f_small, F[i][1], x + 110, y + i * 26, C_TEXT, 0, SCREEN_W - x - 140);
    }
}

static void draw_usbdrive(void) {
    draw_header("Use the card on a computer");
    int cx = SCREEN_W / 2, w = SCREEN_W - 60;
    wrap_center = 1;
    if (usb_active()) {
        if (usb_stop_at) {
            draw_text(G.f_big, "Getting the card back...", cx, SCREEN_H / 2 - 20, C_ACCENT2, 1, w);
            if (SDL_GetTicks() >= usb_stop_at) {          /* after this frame is on screen */
                if (system("ember-usbdrive stop >/dev/null 2>&1")) {}
                G.running = 0;                            /* ember-session starts a fresh launcher */
            }
            draw_footer("");
            wrap_center = 0;
            return;
        }
        fill_round(cx - 60, 70, 120, 84, 14, C_PANEL);
        fill_round(cx - 34, 84, 68, 50, 6, C_ACCENT);       /* a card */
        fill_round(cx - 22, 92, 10, 14, 2, C_DARK);
        fill_round(cx - 6, 92, 10, 14, 2, C_DARK);
        fill_round(cx + 10, 92, 10, 14, 2, C_DARK);
        draw_text(G.f_med, usb_two() ? "Both cards are on the computer" : "Your games card is on the computer", cx, 176, C_TEXT, 1, w);
        draw_wrapped(G.f_small, tr("Copy games, BIOS files and saves to it like any USB drive. When you're done, eject it on the computer (Safely remove / Eject), then press B here."),
                     30, 214, w, 26, 0, 4, C_DIM);
        usb_folders(324);
        draw_footer("B  done: give the card back to Ember");
    } else {
        draw_wrapped(G.f_small, tr("Connect the handheld to a computer with a USB-C cable that carries data. The games card then shows up there as a USB drive."),
                     30, 74, w, 26, 0, 3, C_TEXT);
        draw_wrapped(G.f_small, tr("Ember pauses while the computer has the card: games, saves and settings live on it. Wi-Fi sharing and syncing pause too."),
                     30, 160, w, 26, 0, 4, C_DIM);
        draw_text(G.f_small, "Besides games, it has folders for your own files:", cx, 280, C_TEXT, 1, w);
        usb_folders(312);
        draw_footer("A  start     B  back");
    }
    wrap_center = 0;
}

static void usbdrive_input(enum Action a) {
    if (usb_active()) {
        if (a == A_BACK && !usb_stop_at) usb_stop_at = SDL_GetTicks() + 120;
        return;
    }
    if (a == A_BACK) { G.screen = SCR_SETTINGS; return; }
    if (a == A_OK) {
        FILE *f = fopen(RP(USB_WANT), "w");
        if (!f) { toast("The USB drive didn't start"); return; }
        fclose(f);
        G.running = 0;            /* let go of the card: ember-session takes it from here */
    }
}

/* ---- play without a router ---- */
static struct { int on, players, busy; Uint32 next, busy_until; char ssid[64], psk[64]; } hs;

static void hs_refresh(int now) {
    if (!now && SDL_GetTicks() < hs.next) return;
    hs.next = SDL_GetTicks() + 2000;
    FILE *p = popen("ember-wifi hotspot status 2>/dev/null", "r");
    if (!p) return;
    char line[160];
    int on = 0;
    hs.players = 0;
    while (fgets(line, sizeof line, p)) {
        trim(line);
        if (!strncmp(line, "state=", 6)) on = !strcmp(line + 6, "on");
        else if (!strncmp(line, "ssid=", 5)) snprintf(hs.ssid, sizeof hs.ssid, "%s", line + 5);
        else if (!strncmp(line, "psk=", 4)) snprintf(hs.psk, sizeof hs.psk, "%s", line + 4);
        else if (!strncmp(line, "players=", 8)) hs.players = atoi(line + 8);
    }
    pclose(p);
    if (on != hs.on || SDL_GetTicks() > hs.busy_until) hs.busy = 0;
    hs.on = on;
}

static void hotspot_open(void) { hs_refresh(1); G.screen = SCR_HOTSPOT; }

static const char *hotspot_value(void) {
    return access(RP("/run/ember-hotspot"), F_OK) == 0 ? "On" : "";
}

static void draw_hotspot(void) {
    hs_refresh(0);
    draw_header("Play without a router");
    int qs = 220, qx = 40, qy = 74, tx = qx + qs + 44, tw = SCREEN_W - tx - 24;
    /* phones join by scanning: the standard Wi-Fi QR format */
    char q[200];
    snprintf(q, sizeof q, "WIFI:T:WPA;S:%s;P:%s;;", hs.ssid, hs.psk);
    SDL_Texture *t = hs.on ? qr_texture(q) : NULL;
    fill_round(qx - 12, qy - 12, qs + 24, qs + 24, 16, hs.on ? (Col){255, 255, 255, 255} : C_PANEL);
    if (t) {
        int w, h;
        SDL_QueryTexture(t, NULL, NULL, &w, &h);
        int k = qs / w, d = w * k;
        SDL_Rect r = {qx + (qs - d) / 2, qy + (qs - d) / 2, d, d};
        SDL_RenderCopy(G.ren, t, NULL, &r);
    } else {
        wrap_center = 1;
        draw_wrapped(G.f_small, tr(hs.busy ? "Starting..." : hs.on ? "On" : "Off"), qx, qy + qs / 2 - 14, qs, 26, 0, 2, C_DIM);
        wrap_center = 0;
    }
    draw_text(G.f_small, "Network", tx, 72, C_DIM, 0, tw);
    draw_text_fit(hs.ssid, tx, 96, C_ACCENT2, 0, tw);
    draw_text(G.f_small, "Password", tx, 140, C_DIM, 0, tw);
    draw_text_fit(hs.psk, tx, 164, C_ACCENT2, 0, tw);
    if (hs.on) {
        char pl[64];
        snprintf(pl, sizeof pl, tr(hs.players == 1 ? "%d player joined" : "%d players joined"), hs.players);
        draw_text(G.f_small, pl, tx, 212, C_TEXT, 0, tw);
    }
    wrap_center = 0;
    draw_wrapped(G.f_small, tr("Other handhelds join this network in Settings > Network > Wi-Fi, then use Play together as at home. No internet: online features wait until you turn this off."),
                 30, qy + qs + 24, SCREEN_W - 60, 24, 0, 3, C_DIM);
    draw_footer(hs.on ? "A  turn off     X  new password     B  back" : "A  turn on     X  new password     B  back");
}

static void hotspot_input(enum Action a) {
    if (a == A_BACK) { G.screen = SCR_SETTINGS; return; }
    if (hs.busy) return;
    if (a == A_OK) {
        if (system(hs.on ? "ember-wifi hotspot off >/dev/null 2>&1 &" : "ember-wifi hotspot on >/tmp/ember-hotspot.log 2>&1 &")) {}
        hs.busy = 1;
        hs.busy_until = SDL_GetTicks() + 15000;
        hs.next = SDL_GetTicks() + 1500;
        toast(hs.on ? "Back to your home Wi-Fi" : "Starting the network...");
        G.wifi_poll_at = 0;
    }
    if (a == A_X) {
        if (system("ember-wifi hotspot new >/dev/null 2>&1")) {}
        hs_refresh(1);
        toast("New network name and password");
    }
}

/* ---- device name ---- */
static void devname_value(char *out, size_t n) {
    char h[72] = "";
    if (gethostname(h, sizeof h) != 0) h[0] = 0;
    h[sizeof h - 1] = 0;
    snprintf(out, n, "%s", h);
}

static void devname_open(void) {
    char h[72];
    devname_value(h, sizeof h);
    kb_open("Device name", KB_DEVNAME, h);
}

/* letters, digits and hyphens (what a network name may hold); spaces become hyphens */
static void devname_save(const char *in) {
    char n[33] = "";
    size_t k = 0;
    for (const char *s = in; *s && k < sizeof n - 1; s++) {
        unsigned char c = (unsigned char)*s;
        if (isalnum(c)) n[k++] = (char)c;
        else if ((c == ' ' || c == '-' || c == '_') && k && n[k - 1] != '-') n[k++] = '-';
    }
    while (k && n[k - 1] == '-') n[--k] = 0;
    if (!k) { toast("Use letters and numbers"); return; }
    char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/hostname", G.data_dir);
    FILE *f = fopen(p, "w");
    if (!f) { toast("Couldn't save the name"); return; }
    fprintf(f, "%s\n", n);
    fclose(f);
    if (sethostname(n, strlen(n)) != 0) { toast("Saved. It's used from the next start"); return; }
    toast("Saved");
}

/* ---- network details ---- */
#define NI_MAX 14
static struct { int n; Uint32 next; char k[NI_MAX][32], v[NI_MAX][96]; } ni;

static void ni_add(const char *k, const char *v) {
    if (ni.n >= NI_MAX || !v || !v[0]) return;
    snprintf(ni.k[ni.n], sizeof ni.k[0], "%s", k);
    snprintf(ni.v[ni.n], sizeof ni.v[0], "%s", v);
    ni.n++;
}

static void ni_file(const char *path, char *out, size_t n) {
    out[0] = 0;
    FILE *f = fopen(path, "r");
    if (!f) return;
    if (!fgets(out, (int)n, f)) out[0] = 0;
    fclose(f);
    trim(out);
}

static void ni_refresh(void) {
    if (SDL_GetTicks() < ni.next) return;
    ni.next = SDL_GetTicks() + 3000;
    ni.n = 0;
    char v[128], ifc[32] = "wlan0", state[48] = "", ssid[96] = "", path[160];
    devname_value(v, sizeof v);
    ni_add("Device name", v);
    FILE *p = popen("ember-wifi iface 2>/dev/null; ember-wifi status 2>/dev/null", "r");
    if (p) {
        char line[160];
        int first = 1;
        while (fgets(line, sizeof line, p)) {
            trim(line);
            if (first) { if (line[0]) snprintf(ifc, sizeof ifc, "%s", line); first = 0; continue; }
            if (!strncmp(line, "state=", 6)) snprintf(state, sizeof state, "%s", line + 6);
            else if (!strncmp(line, "ssid=", 5)) snprintf(ssid, sizeof ssid, "%s", line + 5);
        }
        pclose(p);
    }
    if (!strcmp(state, "HOTSPOT")) snprintf(v, sizeof v, "%s", tr("Play without a router (hotspot)"));
    else if (!strcmp(state, "COMPLETED")) snprintf(v, sizeof v, "%s", ssid[0] ? ssid : tr("Connected"));
    else if (!state[0] || !strcmp(state, "OFF")) snprintf(v, sizeof v, "%s", tr("Off"));
    else snprintf(v, sizeof v, "%s", tr("Not connected"));
    ni_add("Wi-Fi", v);
    /* signal: iw's "signal: -55 dBm" */
    snprintf(path, sizeof path, "iw dev %s link 2>/dev/null", ifc);
    if ((p = popen(path, "r"))) {
        char line[160];
        while (fgets(line, sizeof line, p)) {
            char *s = strstr(line, "signal:");
            if (s) {
                int dbm = atoi(s + 7);
                const char *q = dbm >= -55 ? "Excellent" : dbm >= -67 ? "Good" : dbm >= -75 ? "Fair" : "Weak";
                snprintf(v, sizeof v, "%s (%d dBm)", tr(q), dbm);
                ni_add("Signal", v);
            }
        }
        pclose(p);
    }
    /* every interface with an IPv4 address: Wi-Fi, a USB network adapter */
    struct ifaddrs *ia = NULL;
    if (getifaddrs(&ia) == 0) {
        for (struct ifaddrs *i = ia; i; i = i->ifa_next) {
            if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET || (i->ifa_flags & IFF_LOOPBACK)) continue;
            char ip[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &((struct sockaddr_in *)i->ifa_addr)->sin_addr, ip, sizeof ip);
            if (!strcmp(i->ifa_name, ifc)) ni_add("Address", ip);
            else { snprintf(v, sizeof v, "%s (%s)", ip, i->ifa_name); ni_add("Address", v); }
        }
        freeifaddrs(ia);
    }
    /* the router: the default route in /proc/net/route (little-endian hex) */
    FILE *f = fopen("/proc/net/route", "r");
    if (f) {
        char line[256], dev[32];
        unsigned dst, gw;
        while (fgets(line, sizeof line, f))
            if (sscanf(line, "%31s %x %x", dev, &dst, &gw) == 3 && dst == 0 && gw) {
                struct in_addr a = {gw};
                ni_add("Router", inet_ntoa(a));
                break;
            }
        fclose(f);
    }
    if ((f = fopen("/etc/resolv.conf", "r"))) {
        char line[160], dns[96] = "";
        while (fgets(line, sizeof line, f)) {
            char s[64];
            if (sscanf(line, "nameserver %63s", s) == 1 && strlen(dns) + strlen(s) + 3 < sizeof dns) {
                if (dns[0]) strcat(dns, ", ");
                strcat(dns, s);
            }
        }
        fclose(f);
        ni_add("DNS", dns);
    }
    /* which radio: the driver tells built-in (sdio) from a USB dongle */
    char drv[PATH_LEN] = "", link[PATH_LEN];
    snprintf(path, sizeof path, "/sys/class/net/%s/device/driver", ifc);
    ssize_t l = readlink(path, link, sizeof link - 1);
    if (l > 0) {
        link[l] = 0;
        const char *b = strrchr(link, '/');
        snprintf(drv, sizeof drv, "%s", b ? b + 1 : link);
    }
    snprintf(path, sizeof path, "/sys/class/net/%s/device/subsystem", ifc);
    l = readlink(path, link, sizeof link - 1);
    int usb = l > 0 && (link[l] = 0, strstr(link, "/usb") != NULL);
    if (drv[0] || usb) {
        snprintf(v, sizeof v, "%s%s%s", tr(usb ? "USB adapter" : "Built-in"), drv[0] ? " - " : "", drv);
        ni_add("Wi-Fi radio", v);
    }
    snprintf(path, sizeof path, "/sys/class/net/%s/address", ifc);
    ni_file(path, v, sizeof v);
    ni_add("MAC address", v);
}

static void netinfo_open(void) { ni.next = 0; G.screen = SCR_NETINFO; }

static void draw_netinfo(void) {
    ni_refresh();
    draw_header("Network details");
    int y = 64, lh = (SCREEN_H - 120) / (ni.n > 8 ? ni.n : 8);
    if (lh > 34) lh = 34;
    for (int i = 0; i < ni.n; i++, y += lh) {
        draw_text(G.f_small, ni.k[i], 30, y, C_DIM, 0, SCREEN_W / 3);
        draw_text_fit(ni.v[i], SCREEN_W / 3 + 20, y, C_TEXT, 0, SCREEN_W * 2 / 3 - 50);
    }
    draw_footer("X  rename this device     B  back");
}

static void netinfo_input(enum Action a) {
    if (a == A_BACK) G.screen = SCR_SETTINGS;
    if (a == A_X) devname_open();
}
#endif /* !EMBER_DESKTOP */
