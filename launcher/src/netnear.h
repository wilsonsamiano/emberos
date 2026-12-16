/* ---------- Play together: devices on the same Wi-Fi find each other.

   A device hosting a game (X > Host on this Wi-Fi, or Host online) says so
   on the local network every second: a small UDP broadcast on port 55436
   with its netplay name, the console, the emulator, the game's CRC and name,
   and RetroArch's netplay port. Every other Ember device listens; while
   someone nearby is hosting, a "Play together" tile leads the home screen,
   and the game's own Join list shows them first. Choosing one finds the same
   game on this device (by its name, the CRC deciding between copies) and
   joins: no addresses to type.

   Included into main.c after the apps. ---------- */

#define NEAR_PORT 55436
#define NEAR_MAX 8
#define NEAR_TTL 5000                     /* gone after 5 s without a word */

typedef struct {
    char ip[48], nick[40], sys[24], core[48], crc[12], key[56], label[96];
    int port;
    Uint32 seen;
    int have;                             /* 0 not looked yet, 1 this device has the game, -1 it hasn't */
    int sys_idx;
    char path[PATH_LEN];
} Near;
static Near nearby[NEAR_MAX];
static int nnear, near_sel;
static enum Screen near_ret = SCR_HOME;
static int near_fd = -1;
static void snd_udp(const char *buf, const struct sockaddr_in *from);   /* send.h */

static void near_open(void) {
    if (near_fd >= 0 || pf_net_init() != 0) return;
    int fd = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const void *)&one, sizeof one);
    setsockopt(fd, SOL_SOCKET, SO_BROADCAST, (const void *)&one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    int port = atoi(env_or("EMBER_NEAR_PORT", "0"));      /* tests: two launchers on one computer */
    a.sin_port = htons((unsigned short)(port > 0 ? port : NEAR_PORT));
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&a, sizeof a) != 0) { pf_sock_close(fd); return; }
    pf_sock_nonblock(fd);
    near_fd = fd;
}

/* ---- hosting: said once a second while the game runs (launch_net) ---- */
static char near_msg[512];
static Uint32 near_next;

static void near_host_begin(int sys, const char *rom, int port) {
    char nick[64], key[56], label[96];
    netplay_name(nick, sizeof nick);
    players_key(rom, key, sizeof key);
    const char *b = strrchr(rom, '/');
    snprintf(label, sizeof label, "%s", b ? b + 1 : rom);
    char *dot = strrchr(label, '.');
    if (dot) *dot = 0;
    for (char *p = nick; *p; p++) if (*p == '\t' || *p == '\n') *p = ' ';
    snprintf(near_msg, sizeof near_msg, "EMBER1\t%s\t%s\t%s\t%08lX\t%s\t%s\t%d", nick, G.systems[sys].id,
             G.systems[sys].core, content_crc(rom), key, label, port > 0 ? port : 55435);
    near_next = 0;
}

static void near_send(const char *msg) {
    if (pf_net_init() != 0) return;
    int fd = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_BROADCAST, (const void *)&one, sizeof one);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(NEAR_PORT);
    a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    sendto(fd, msg, (int)strlen(msg), 0, (struct sockaddr *)&a, sizeof a);
    pf_sock_close(fd);
}

static void near_host_tick(void) {
    if (!near_msg[0] || SDL_GetTicks() < near_next) return;
    near_next = SDL_GetTicks() + 1000;
    near_send(near_msg);
}

static void near_host_end(void) {
    if (!near_msg[0]) return;
    near_send("EMBER1-BYE");                 /* the others drop it at once */
    near_msg[0] = 0;
}

/* ---- this device: does it have the game someone is hosting? ---- */
static void near_match(Near *h) {
    if (h->have) return;
    h->have = -1;
    h->sys_idx = find_system(h->sys);
    if (h->sys_idx < 0) return;
    Rom *tmp = calloc(MAX_ROMS, sizeof(Rom));
    if (!tmp) return;
    int n = scan_system(&G.systems[h->sys_idx], tmp, MAX_ROMS), best = -1;
    for (int i = 0; i < n; i++) {
        char k[56];
        players_key(tmp[i].path, k, sizeof k);
        if (strcmp(k, h->key)) continue;
        if (best < 0) best = i;
        char c[12];
        snprintf(c, sizeof c, "%08lX", content_crc(tmp[i].path));
        if (!strcasecmp(c, h->crc)) { best = i; break; }       /* the very same file */
    }
    if (best >= 0) { h->have = 1; snprintf(h->path, sizeof h->path, "%s", tmp[best].path); }
    free(tmp);
}

/* ---- listening: every frame, cheap (a non-blocking read) ---- */
static int near_seen_count(void) { return nnear; }
static void near_poll(void) {
    near_open();
    int before = nnear;
    char buf[600];
    struct sockaddr_in from;
    socklen_t fl = sizeof from;
    ssize_t r;
    while (near_fd >= 0 && (r = recvfrom(near_fd, buf, sizeof buf - 1, 0, (struct sockaddr *)&from, &fl)) > 0) {
        buf[r] = 0;
        char ip[48];
        inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
        fl = sizeof from;
        if (!strncmp(buf, "EMBER1-WHO\t", 11) || !strncmp(buf, "EMBER1-RX\t", 10)) { snd_udp(buf, &from); fl = sizeof from; continue; }   /* Send to another Ember */
        if (G.wip[0] && !strcmp(ip, G.wip)) continue;          /* our own */
        if (!strcmp(buf, "EMBER1-BYE")) {
            for (int i = 0; i < nnear; i++)
                if (!strcmp(nearby[i].ip, ip)) { nearby[i] = nearby[--nnear]; break; }
            continue;
        }
        char *f[8] = {0};
        int nf = 0;
        for (char *p = buf; nf < 8; ) {
            f[nf++] = p;
            char *t = strchr(p, '\t');
            if (!t) break;
            *t = 0;
            p = t + 1;
        }
        if (nf < 8 || strcmp(f[0], "EMBER1")) continue;
        Near *h = NULL;
        for (int i = 0; i < nnear; i++) if (!strcmp(nearby[i].ip, ip)) h = &nearby[i];
        int fresh = !h || strcmp(h->crc, f[4]);
        if (!h) { if (nnear >= NEAR_MAX) continue; h = &nearby[nnear++]; }
        if (fresh) {
            memset(h, 0, sizeof *h);
            snprintf(h->ip, sizeof h->ip, "%s", ip);
            snprintf(h->nick, sizeof h->nick, "%s", f[1]);
            snprintf(h->sys, sizeof h->sys, "%s", f[2]);
            snprintf(h->core, sizeof h->core, "%s", f[3]);
            snprintf(h->crc, sizeof h->crc, "%s", f[4]);
            snprintf(h->key, sizeof h->key, "%s", f[5]);
            snprintf(h->label, sizeof h->label, "%s", f[6]);
            h->port = atoi(f[7]);
        }
        h->seen = SDL_GetTicks();
    }
    for (int i = 0; i < nnear; i++)
        if (SDL_GetTicks() - nearby[i].seen > NEAR_TTL) nearby[i--] = nearby[--nnear];
    if (near_sel >= nnear) near_sel = nnear ? nnear - 1 : 0;
    if (nnear != before) {
        build_tiles();                                         /* the tile comes and goes */
        if (nnear > before) {
            char t[200];
            snprintf(t, sizeof t, "%s %s %s. %s", nearby[nnear - 1].nick, tr("is hosting"), nearby[nnear - 1].label, tr("Play together is on Home"));
            toast(t);
        }
    }
}

static void near_open_screen(void) {
    near_ret = G.screen == SCR_NEARBY ? near_ret : G.screen;
    near_sel = 0;
    G.screen = SCR_NEARBY;
}

static void draw_nearby(void) {
    draw_header("Play together");
    int row_h = 64, y0 = 58;
    if (!nnear) {
        draw_text(G.f_med, "No one is hosting on this Wi-Fi right now", SCREEN_W / 2, 170, C_TEXT, 1, SCREEN_W - 40);
        wrap_center = 1;
        draw_wrapped(G.f_small, "On the other device: open a game's menu (X), then Host on this Wi-Fi. It shows up here by itself.",
                     40, 214, SCREEN_W - 80, 26, 0, 3, C_DIM);
        wrap_center = 0;
        draw_footer("B  back");
        return;
    }
    for (int i = 0; i < nnear && i < 6; i++) {
        Near *h = &nearby[i];
        near_match(h);
        int y = y0 + i * row_h, sel = i == near_sel;
        hot_add(12, y, SCREEN_W - 24, row_h - 8, i, near_sel, A_DOWN, A_UP, 1);
        fill_round(12, y, SCREEN_W - 24, row_h - 8, 12, sel ? C_ACCENT : C_PANEL);
        Col tc = sel ? C_DARK : C_TEXT, dc = sel ? C_DARK : C_DIM;
        draw_text(G.f_med, h->label, 30, y + 4, h->have > 0 ? tc : dc, 0, SCREEN_W - 260);
        char sub[160];
        int si = find_system(h->sys);
        snprintf(sub, sizeof sub, "%s  \xC2\xB7  %s", h->nick, si >= 0 ? G.systems[si].name : h->sys);
        draw_text(G.f_small, sub, 30, y + 32, dc, 0, SCREEN_W - 260);
        draw_text(G.f_small, h->have > 0 ? tr("A  join") : tr("You don't have this game"), SCREEN_W - 30, y + 18, dc, 2, 220);
    }
    draw_footer("A  play together     B  back");
}

static void near_join(Near *h) {
    near_match(h);
    if (h->have <= 0) {
        toast("This device doesn't have that game: copy the same file to its card first");
        return;
    }
    char hc[64], mc[64];
    norm_alnum(h->core, hc, sizeof hc);
    norm_alnum(G.systems[h->sys_idx].core, mc, sizeof mc);
    if (strcmp(hc, mc)) toast("The other device uses a different emulator for this console: it may not connect");
    Net net = {NET_JOIN, "", h->port, ""};
    snprintf(net.ip, sizeof net.ip, "%s", h->ip);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s", h->path);
    int sys = h->sys_idx;
    G.screen = near_ret == SCR_NEARBY ? SCR_HOME : near_ret;
    pads_skip_once = 1;                                        /* no "Who's playing?": the other device is player 2 */
    launch_net(sys, path, &net);
}

static void nearby_input(enum Action a) {
    if (a == A_UP && near_sel > 0) near_sel--;
    if (a == A_DOWN && near_sel < nnear - 1) near_sel++;
    if (a == A_OK && near_sel < nnear) near_join(&nearby[near_sel]);
    if (a == A_BACK) G.screen = near_ret == SCR_NEARBY ? SCR_HOME : near_ret;
}

/* the Join list of one game: devices on this Wi-Fi hosting it come first */
static void near_into_join(void) {
    char key[56];
    players_key(G.gm_path, key, sizeof key);
    for (int i = 0; i < nnear; i++) {
        Near *h = &nearby[i];
        if (strcmp(h->key, key) || strcmp(h->sys, G.systems[G.gm_sys].id)) continue;
        int dup = 0;
        for (int k = 0; k < G.nhosts; k++) dup |= !strcmp(G.hosts[k].ip, h->ip);
        if (dup || G.nhosts >= 64) continue;
        memmove(&G.hosts[1], &G.hosts[0], (size_t)G.nhosts * sizeof(Host));
        Host *o = &G.hosts[0];
        memset(o, 0, sizeof *o);
        snprintf(o->game, sizeof o->game, "%s", h->label);
        snprintf(o->user, sizeof o->user, "%s", h->nick);
        snprintf(o->ip, sizeof o->ip, "%s", h->ip);
        o->port = h->port;
        o->joinable = 1;
        o->lan = 1;
        G.nhosts++;
    }
}
