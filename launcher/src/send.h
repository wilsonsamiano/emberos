/* ---------- Send to another Ember: games and saves from one device to another.

   No set-up and no addresses. On the sending device a game's menu (X) has
   "Send to another Ember" (Settings > Saves: "Send all saves to another
   Ember"). That screen asks the Wi-Fi who is there: a small UDP broadcast
   "EMBER1-WHO" on Play together's port (netnear.h), once a second. Every
   Ember that lets others send to it (Settings > Network > Receive from other
   Embers, on unless turned off) answers the asker alone with its name, its
   model and the TCP port it takes files on.

   Choosing one opens a TCP connection and sends a list of what is coming:

       EMBERSEND1
       from <TAB> name <TAB> model
       what <TAB> label            (the game's name, or "All saves")
       mode <TAB> game | saves | allsaves
       sys <TAB> console id        (not for allsaves)
       folder <TAB> the sender's saves folder for the game
       key <TAB> the game's name key (players_key), to find this device's copy
       file <TAB> kind <TAB> bytes <TAB> mtime <TAB> relative path     (one per file)
       end

   kind is rom (under the console's folder), save (in the game's saves
   folder), art (box art) or allsave (under the player's saves folder). Nothing
   is written until a person on the other device presses A on "<name> wants to
   send you ...". It answers "ok", then "skip <TAB> n" for each file it already
   has (same size and time), then "go"; or "no <TAB> why". The files follow one
   after another, bytes only; "done" when they are all in.

   Files land as name.part first, then take the name. A file this device
   already has that differs is moved to <data>/ember/received-backups/<time>/
   first: a send never loses a save. A console this device can't play (not
   in its systems.cfg, as the heavy ones on an H700) is refused with why.

   Included into main.c after netnear.h. Everything runs in the main loop with
   non-blocking sockets, a few milliseconds a frame, so the screen stays live. */

#define SND_TCP 55437
#define SND_MAXF 6000                     /* files in one send */
#define SND_PEERS 8
#define SND_CHUNK (256 * 1024)
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

enum { SK_ROM, SK_SAVE, SK_ART, SK_ALLSAVE, SK_N };
static const char *SK_NAMES[SK_N] = {"rom", "save", "art", "allsave"};
enum { SM_GAME, SM_SAVES, SM_ALL };
static const char *SM_NAMES[3] = {"game", "saves", "allsaves"};

typedef struct {
    int kind, skip;
    long long size, mtime;
    char rel[400];
    char path[PATH_LEN];                  /* sender: where it is; receiver: where it goes */
} SFile;

typedef struct { char ip[48], id[12], name[48], model[64]; int port; Uint32 seen; } SPeer;

static char snd_me[12];                   /* this launcher, so it never lists itself */
static SPeer snd_peers[SND_PEERS];
static int nsnd_peers;

/* a link to the other device: the socket, what waits to go out, what came in */
typedef struct {
    int fd;
    char *out;
    size_t outn, outoff, outcap;
    char in[8192];
    size_t inn;
    Uint32 last;                          /* when anything last moved */
} SLink;

static void sl_close(SLink *l) {
    if (l->fd >= 0) pf_sock_close(l->fd);
    l->fd = -1;
    free(l->out);
    l->out = NULL;
    l->outn = l->outoff = l->outcap = l->inn = 0;
}

static int snd_wouldblock(void) {
#ifdef _WIN32
    int e = WSAGetLastError();
    return e == WSAEWOULDBLOCK || e == WSAEINPROGRESS;
#else
    return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR;
#endif
}

static void sl_put(SLink *l, const void *p, size_t n) {
    if (l->outoff == l->outn) l->outoff = l->outn = 0;
    if (l->outn + n > l->outcap) {
        size_t c = l->outcap ? l->outcap : 4096;
        while (c < l->outn + n) c *= 2;
        char *o = realloc(l->out, c);
        if (!o) return;
        l->out = o;
        l->outcap = c;
    }
    memcpy(l->out + l->outn, p, n);
    l->outn += n;
}

static void sl_printf(SLink *l, const char *fmt, ...) {
    char b[1200];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    if (n > 0) sl_put(l, b, (size_t)n < sizeof b ? (size_t)n : sizeof b - 1);
}

/* 1 all sent, 0 more to go, -1 broken */
static int sl_flush(SLink *l) {
    while (l->outoff < l->outn) {
        int w = (int)send(l->fd, l->out + l->outoff, (int)(l->outn - l->outoff), MSG_NOSIGNAL);
        if (w < 0) return snd_wouldblock() ? 0 : -1;
        if (w == 0) return 0;
        l->outoff += (size_t)w;
        l->last = SDL_GetTicks();
    }
    return 1;
}

/* the next line from the other side into line (without the newline):
   1 a line, 0 not yet, -1 closed or broken */
static int sl_line(SLink *l, char *line, size_t n) {
    for (;;) {
        char *nl = memchr(l->in, '\n', l->inn);
        if (nl) {
            size_t k = (size_t)(nl - l->in);
            snprintf(line, n, "%.*s", (int)k, l->in);
            memmove(l->in, nl + 1, l->inn - k - 1);
            l->inn -= k + 1;
            return 1;
        }
        if (l->inn >= sizeof l->in - 1) return -1;          /* a line that long: not ours */
        int r = (int)recv(l->fd, l->in + l->inn, (int)(sizeof l->in - 1 - l->inn), 0);
        if (r == 0) return -1;
        if (r < 0) return snd_wouldblock() ? 0 : -1;
        l->inn += (size_t)r;
        l->last = SDL_GetTicks();
    }
}

static void snd_model(char *out, size_t n) {
    out[0] = 0;
    if (getenv("EMBER_DEVICE_MODEL")) { snprintf(out, n, "%s", getenv("EMBER_DEVICE_MODEL")); return; }   /* dev aid */
#ifndef EMBER_DESKTOP
    read_line("/proc/device-tree/model", out, n);
#endif
    if (!out[0]) {
#ifdef _WIN32
        snprintf(out, n, "%s", "Windows PC");
#elif defined(__APPLE__)
        snprintf(out, n, "%s", "Mac");
#elif defined(__ANDROID__)
        snprintf(out, n, "%s", "Android");
#else
        if (gethostname(out, n) != 0 || !out[0]) snprintf(out, n, "%s", DESKTOP ? "Computer" : "Handheld");
        out[n - 1] = 0;
#endif
    }
    for (char *p = out; *p; p++) if (*p == '\t' || *p == '\n' || *p == '\r') *p = ' ';
}

/* a path from the network: only plain names below the folder it goes in */
static int snd_rel_ok(const char *r) {
    if (!r[0] || r[0] == '/' || strlen(r) > 380) return 0;
    if (strchr(r, '\\') || strchr(r, ':')) return 0;
    const char *p = r;
    while (*p) {
        const char *e = strchr(p, '/');
        size_t k = e ? (size_t)(e - p) : strlen(p);
        if (k == 0 || p[0] == '.' ) return 0;                /* "", ".", "..", hidden */
        for (size_t i = 0; i < k; i++) if ((unsigned char)p[i] < 32) return 0;
        p += k;
        if (*p == '/') p++;
    }
    return 1;
}

/* what the other devices call this one: the netplay name, else the device
   name the person gave it, else the model */
static void snd_name(char *out, size_t n) {
    char nick[64];
    pref_str("ember/netplay_name", nick, sizeof nick);
    if (!nick[0] && G.ra_user[0]) snprintf(nick, sizeof nick, "%s", G.ra_user);
    char host[72] = "";
#ifndef _WIN32
    if (!DESKTOP && gethostname(host, sizeof host) == 0) host[sizeof host - 1] = 0;
    else host[0] = 0;
#endif
    if (nick[0]) snprintf(out, n, "%s", nick);
    else if (host[0] && strcasecmp(host, "emberos")) snprintf(out, n, "%s", host);   /* Settings > Network > Device name */
    else snd_model(out, n);
    for (char *c = out; *c; c++) if (*c == '\t' || *c == '\n' || *c == '\r') *c = ' ';
}

static int snd_receive_on(void) { return pref_int("ember/receive", 1) != 0; }

/* ======================= sending ======================= */
enum { SP_PICK, SP_CONNECT, SP_ASK, SP_SEND, SP_WAITDONE, SP_DONE, SP_FAIL };
static struct {
    int phase, mode, sys, sel, can_saves;
    char rom[PATH_LEN], label[200], folder[256], key[56];
    SFile *f;
    int nf, cur;
    long long total, sent, cur_left, rate_mark;
    Uint32 t0, rate_t;
    float rate;
    FILE *fp;
    SLink l;
    SPeer to;
    char msg[300];
    enum Screen ret;
    Uint32 next_who;
    char plan[PATH_LEN], devices[512];    /* a Steam game's port (steamport.h): its list of files, the handhelds it runs on */
} S = {.l = {.fd = -1}};

static void snd_add(int kind, const char *path, const char *rel) {
    if (S.nf >= SND_MAXF || !snd_rel_ok(rel)) return;
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) return;
    for (int i = 0; i < S.nf; i++) if (!strcmp(S.f[i].path, path)) return;    /* a .bin two .cue files share */
    SFile *f = &S.f[S.nf++];
    memset(f, 0, sizeof *f);
    f->kind = kind;
    f->size = (long long)st.st_size;
    f->mtime = (long long)st.st_mtime;
    snprintf(f->rel, sizeof f->rel, "%s", rel);
    snprintf(f->path, sizeof f->path, "%s", path);
    S.total += f->size;
}

/* the console folder a game is in: the nearest folder above it that is one
   of the console's names (so psx/Final Fantasy VII/disc1.cue keeps its own folder) */
static const char *snd_rom_rel(int sys, const char *rom) {
    const System *s = &G.systems[sys];
    const char *best = NULL;
    for (const char *p = rom; (p = strchr(p, '/')); p++) {
        const char *e = strchr(p + 1, '/');
        if (!e) break;
        char key[80];
        snprintf(key, sizeof key, " %.*s ", (int)(e - p - 1), p + 1);
        str_lower(key);
        if (strstr(s->aliases, key)) best = e + 1;
    }
    if (best) return best;
    const char *b = strrchr(rom, '/');
    return b ? b + 1 : rom;
}

/* a .cue's tracks and an .m3u's discs, beside it */
static void snd_add_listed(int sys, const char *list, int depth) {
    if (depth > 2) return;
    FILE *fp = fopen(list, "r");
    if (!fp) return;
    size_t l = strlen(list);
    int cue = l > 4 && !strcasecmp(list + l - 4, ".cue");
    char dir[PATH_LEN], line[1024];
    snprintf(dir, sizeof dir, "%s", list);
    char *sl = strrchr(dir, '/');
    if (!sl) { fclose(fp); return; }
    *sl = 0;
    while (fgets(line, sizeof line, fp)) {
        line[strcspn(line, "\r\n")] = 0;
        char *name = line;
        if (cue) {
            char *t = line;
            while (*t == ' ' || *t == '\t') t++;
            if (strncasecmp(t, "FILE ", 5)) continue;
            char *q1 = strchr(t, '"'), *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
            if (q1 && q2) { *q2 = 0; name = q1 + 1; }
            else {
                name = t + 5;
                while (*name == ' ') name++;
                char *e = strrchr(name, ' ');
                if (e) *e = 0;
            }
        } else {
            while (*name == ' ' || *name == '\t') name++;
            if (!*name || *name == '#') continue;
        }
        if (name[0] == '/' || strstr(name, "..")) continue;
        char p[PATH_LEN + 1100];
        snprintf(p, sizeof p, "%s/%s", dir, name);
        snd_add(SK_ROM, p, snd_rom_rel(sys, p));
        size_t pl = strlen(p);
        if (pl > 4 && (!strcasecmp(p + pl - 4, ".cue") || !strcasecmp(p + pl - 4, ".m3u"))) snd_add_listed(sys, p, depth + 1);
    }
    fclose(fp);
}

/* name and folder of a game's saves (as delete_saves finds them) */
static int snd_game_names(const char *rom, char *name, size_t nn, char *folder, size_t fn) {
    const char *base = strrchr(rom, '/');
    if (!base) return 0;
    snprintf(name, nn, "%s", base + 1);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    const char *f0 = rom;
    for (const char *c = rom; c < base; c++) if (*c == '/') f0 = c + 1;
    snprintf(folder, fn, "%.*s", (int)(base - f0), f0);
    return name[0] && folder[0];
}

static int snd_add_saves(const char *rom) {
    char name[512], folder[256], sd[PATH_LEN], dir[PATH_LEN + 300];
    if (!snd_game_names(rom, name, sizeof name, folder, sizeof folder)) return 0;
    prof_saves_dir(sd, sizeof sd);
    snprintf(dir, sizeof dir, "%s/%s", sd, folder);
    DIR *d = opendir(dir);
    if (!d) return 0;
    size_t nl = strlen(name);
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (strncmp(e->d_name, name, nl) || e->d_name[nl] != '.') continue;
        char p[PATH_LEN + 600];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        int before = S.nf;
        snd_add(SK_SAVE, p, e->d_name);
        n += S.nf > before;
    }
    closedir(d);
    return n;
}

static void snd_add_art(int sys, const char *rom) {
    char name[512], folder[256];
    if (!snd_game_names(rom, name, sizeof name, folder, sizeof folder)) return;
    static const char *EXT[] = {"png", "jpg"};
    for (int i = 0; i < 2; i++) {
        char p[PATH_LEN + 700], rel[600];
        snprintf(rel, sizeof rel, "%s.%s", name, EXT[i]);
        snprintf(p, sizeof p, "%s/%s/%s", G.art_dir, G.systems[sys].id, rel);
        snd_add(SK_ART, p, rel);
    }
}

static void snd_walk_saves(const char *dir, const char *rel, int depth) {
    if (depth > 6 || S.nf >= SND_MAXF) return;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && S.nf < SND_MAXF) {
        if (e->d_name[0] == '.') continue;
        if (depth == 0 && prof_first() && !strcmp(e->d_name, "players")) continue;     /* the other players' */
        char p[PATH_LEN + 300], r[800];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        snprintf(r, sizeof r, "%s%s%s", rel, rel[0] ? "/" : "", e->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) snd_walk_saves(p, r, depth + 1);
        else if (S_ISREG(st.st_mode)) snd_add(SK_ALLSAVE, p, r);
    }
    closedir(d);
}

/* a port and its game files, as ember-steamports wrote them down; they go
   under the handheld's ports folder, the port's package last, so it installs
   once the files are there */
static int snd_build_plan(void) {
    FILE *fp = fopen(S.plan, "r");
    if (!fp) return 0;
    static char line[PATH_LEN + 600];
    int want = 0;
    while (fgets(line, sizeof line, fp)) {
        line[strcspn(line, "\r\n")] = 0;
        char *a = strchr(line, '\t');
        if (!a) continue;
        *a++ = 0;
        if (!strcmp(line, "title")) snprintf(S.label, sizeof S.label, "%s", a);
        else if (!strcmp(line, "folder")) snprintf(S.folder, sizeof S.folder, "%s", a);
        else if (!strcmp(line, "devices")) snprintf(S.devices, sizeof S.devices, " %s ", a);
        else if (!strcmp(line, "files")) want = atoi(a);
        else if (!strcmp(line, "file")) {
            char *p = strchr(a, '\t');
            if (!p) continue;
            *p++ = 0;
            snd_add(SK_ROM, p, a);
        }
    }
    fclose(fp);
    if (S.nf == want && want > 0) return 1;
    S.nf = 0;                                               /* not all of it: rather nothing */
    S.total = 0;
    return 0;
}

/* a handheld's name in PortMaster's lists, from its model; "" when it isn't one */
static const char *snd_pm_device(const char *model) {
    static const struct { const char *model, *id; } D[] = {
        {"rg34xxsp", "rg34xx-sp"}, {"rg34xx", "rg34xx-h"}, {"rg35xxsp", "rg35xx-sp"}, {"rg35xxh", "rg35xx-h"},
        {"rg35xxplus", "rg35xx-plus"}, {"rg35xx2024", "rg35xx-plus"}, {"rg40xxh", "rg40xx-h"}, {"rg40xxv", "rg40xx-v"},
        {"rgcubexx", "rgcubexx"}, {"rg28xx", "rg28xx"},
    };
    char m[64];
    size_t k = 0;
    if (!strncasecmp(model, "Anbernic ", 9)) model += 9;
    for (const char *c = model; *c && k + 1 < sizeof m; c++) if (isalnum((unsigned char)*c)) m[k++] = (char)tolower((unsigned char)*c);
    m[k] = 0;
    for (size_t i = 0; i < sizeof D / sizeof D[0]; i++) if (!strcmp(m, D[i].model)) return D[i].id;
    return "";
}

/* what goes, for the mode chosen */
static void snd_build(void) {
    S.nf = 0;
    S.total = 0;
    if (S.plan[0]) { snd_build_plan(); return; }
    if (S.mode == SM_ALL) {
        char sd[PATH_LEN];
        prof_saves_dir(sd, sizeof sd);
        snd_walk_saves(sd, "", 0);
        return;
    }
    if (S.mode == SM_GAME) {
        snd_add(SK_ROM, S.rom, snd_rom_rel(S.sys, S.rom));     /* the game first: the other side files its saves beside it */
        size_t l = strlen(S.rom);
        if (l > 4 && (!strcasecmp(S.rom + l - 4, ".cue") || !strcasecmp(S.rom + l - 4, ".m3u"))) snd_add_listed(S.sys, S.rom, 0);
    }
    snd_add_saves(S.rom);
    snd_add_art(S.sys, S.rom);
}

static void snd_screen_open(void) {
    if (!S.f) S.f = calloc(SND_MAXF, sizeof(SFile));
    if (!S.f) { toast("Not enough memory to send"); return; }
    sl_close(&S.l);
    if (S.fp) { fclose(S.fp); S.fp = NULL; }
    S.phase = SP_PICK;
    S.sel = 0;
    S.next_who = 0;
    S.msg[0] = 0;
    snd_build();
    S.ret = G.screen == SCR_SEND ? S.ret : G.screen;
    G.screen = SCR_SEND;
}

/* X > Send to another Ember */
static void snd_open_game(int sys, const char *rom) {
    if (!S.f) S.f = calloc(SND_MAXF, sizeof(SFile));
    if (!S.f) { toast("Not enough memory to send"); return; }
    S.sys = sys;
    S.plan[0] = 0;
    snprintf(S.rom, sizeof S.rom, "%s", rom);
    const char *b = strrchr(rom, '/');
    make_label(b ? b + 1 : rom, S.label, sizeof S.label);
    char name[512];
    if (!snd_game_names(rom, name, sizeof name, S.folder, sizeof S.folder)) S.folder[0] = 0;
    players_key(rom, S.key, sizeof S.key);
    S.nf = 0;
    S.can_saves = snd_add_saves(rom) > 0;
    S.mode = SM_GAME;
    snd_screen_open();
}

/* Settings > Saves > Send all saves to another Ember */
static void snd_open_all(void) {
    S.sys = -1;
    S.plan[0] = 0;
    S.rom[0] = S.folder[0] = S.key[0] = 0;
    snprintf(S.label, sizeof S.label, "%s", tr("All saves"));
    S.can_saves = 0;
    S.mode = SM_ALL;
    snd_screen_open();
}

/* a Steam game for a handheld (steamport.h) */
static void snd_open_plan(const char *plan) {
    S.sys = find_system("ports");
    if (S.sys < 0) { toast("Nothing to send"); return; }
    S.rom[0] = S.key[0] = S.folder[0] = S.devices[0] = 0;
    snprintf(S.plan, sizeof S.plan, "%s", plan);
    S.can_saves = 0;
    S.mode = SM_GAME;
    snd_screen_open();
}

static void snd_fail(const char *why) {
    fprintf(stderr, "ember: send to %s stopped (step %d): %s\n", S.to.ip, S.phase, why);
    if (S.fp) { fclose(S.fp); S.fp = NULL; }
    sl_close(&S.l);
    snprintf(S.msg, sizeof S.msg, "%s", tr(why));
    S.phase = SP_FAIL;
}

static void snd_start(const SPeer *p) {
    if (!S.nf) { toast(S.mode == SM_ALL ? "There are no saves to send yet" : "Nothing to send"); return; }
    if (S.plan[0]) {                                        /* only to a handheld that runs it */
        char d[24];
        snprintf(d, sizeof d, " %s ", snd_pm_device(p->model));
        if (!d[2]) { toast("This goes to an Ember handheld, not a computer"); return; }
        if (!strstr(S.devices, d)) { toast("That handheld can't run this game"); return; }
    }
    S.to = *p;
    if (pf_net_init() != 0) { snd_fail("No network"); return; }
    int fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { snd_fail("No network"); return; }
#ifdef SO_NOSIGPIPE
    { int one = 1; setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, (const void *)&one, sizeof one); }
#endif
    pf_sock_nonblock(fd);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)p->port);
    inet_pton(AF_INET, p->ip, &a.sin_addr);
    if (connect(fd, (struct sockaddr *)&a, sizeof a) != 0 && !snd_wouldblock()) { pf_sock_close(fd); snd_fail("Could not reach that device"); return; }
    S.l.fd = fd;
    S.l.last = SDL_GetTicks();
    char nick[64], model[64];
    snd_name(nick, sizeof nick);
    snd_model(model, sizeof model);
    sl_printf(&S.l, "EMBERSEND1\nfrom\t%s\t%s\nwhat\t%s\nmode\t%s\n", nick, model, S.label, SM_NAMES[S.mode]);
    if (S.mode != SM_ALL) sl_printf(&S.l, "sys\t%s\nfolder\t%s\nkey\t%s\n", G.systems[S.sys].id, S.folder, S.key);
    for (int i = 0; i < S.nf; i++) {
        S.f[i].skip = 0;
        sl_printf(&S.l, "file\t%s\t%lld\t%lld\t%s\n", SK_NAMES[S.f[i].kind], S.f[i].size, S.f[i].mtime, S.f[i].rel);
    }
    sl_printf(&S.l, "end\n");
    S.cur = -1;
    S.sent = 0;
    S.phase = SP_CONNECT;
    S.t0 = SDL_GetTicks();
}

/* the next file to go out (-1: all of them have) */
static int snd_next_file(void) {
    for (;;) {
        S.cur++;
        if (S.cur >= S.nf) return -1;
        if (S.f[S.cur].skip) { S.sent += S.f[S.cur].size; continue; }
        if (S.f[S.cur].size == 0) continue;
        S.fp = fopen(S.f[S.cur].path, "rb");
        if (!S.fp) return -2;
        S.cur_left = S.f[S.cur].size;
        return S.cur;
    }
}

static const char *snd_why(const char *w) {
    if (!strcmp(w, "declined")) return "They said no thanks";
    if (!strcmp(w, "busy")) return "That device is busy with another send. Try again in a moment";
    if (!strcmp(w, "off")) return "That device doesn't take files from other Embers (Settings > Network)";
    if (!strcmp(w, "kid")) return "That device is in Kid mode";
    if (!strcmp(w, "space")) return "There isn't enough room on that device's card";
    if (!strcmp(w, "system")) return "That device can't play this console";
    if (!strcmp(w, "timeout")) return "No one answered on that device";
    return "That device turned it down";
}

static void snd_tick_send(void) {
    if (S.phase < SP_CONNECT || S.phase > SP_WAITDONE) return;
    Uint32 now = SDL_GetTicks();
    if (S.phase == SP_CONNECT) {
        fd_set w;
        FD_ZERO(&w);
        FD_SET(S.l.fd, &w);
        struct timeval tv = {0, 0};
        if (select(S.l.fd + 1, NULL, &w, NULL, &tv) > 0) {
            int err = 0;
            socklen_t el = sizeof err;
            getsockopt(S.l.fd, SOL_SOCKET, SO_ERROR, (void *)&err, &el);
            if (err) { snd_fail("Could not reach that device"); return; }
            S.phase = SP_ASK;
            S.t0 = now;
        } else if (now - S.t0 > 6000) { snd_fail("Could not reach that device"); return; }
        else return;
    }
    if (sl_flush(&S.l) < 0) { snd_fail("The connection was lost"); return; }
    char line[600];
    int r;
    if (S.phase == SP_ASK) {
        while ((r = sl_line(&S.l, line, sizeof line)) > 0) {
            if (!strcmp(line, "no\tsystem") && S.sys >= 0) {
                char m[200];
                snprintf(m, sizeof m, "%s: %s", tr("That device can't play this console"), G.systems[S.sys].name);
                snd_fail(m);
                return;
            }
            if (!strncmp(line, "no\t", 3)) { snd_fail(snd_why(line + 3)); return; }
            if (!strncmp(line, "skip\t", 5)) { int i = atoi(line + 5); if (i >= 0 && i < S.nf) S.f[i].skip = 1; }
            if (!strcmp(line, "go")) {
                S.phase = SP_SEND;
                S.rate_t = now;
                S.rate_mark = 0;
                S.rate = 0;
                int k = snd_next_file();
                if (k == -2) { snd_fail("A file could not be read"); return; }
                if (k == -1) { S.phase = SP_WAITDONE; S.t0 = now; }
                break;
            }
        }
        if (r < 0) { snd_fail("The connection was lost"); return; }
        if (S.phase == SP_ASK && now - S.t0 > 120000) { snd_fail(snd_why("timeout")); return; }
        if (S.phase == SP_ASK) return;
    }
    if (S.phase == SP_SEND) {
        Uint32 until = now + 12;                               /* a little of every frame */
        static int slow = -1;
        if (slow < 0) slow = getenv("EMBER_SEND_SLOW") != NULL;   /* dev aid: one piece a frame, to watch it */
        for (int pieces = 0; SDL_GetTicks() < until && !(slow && pieces); pieces++) {
            int f = sl_flush(&S.l);
            if (f < 0) { snd_fail("The connection was lost"); return; }
            if (f == 0) break;                                  /* the network is full: next frame */
            if (!S.fp) {
                int k = snd_next_file();
                if (k == -2) { snd_fail("A file could not be read"); return; }
                if (k == -1) { S.phase = SP_WAITDONE; S.t0 = SDL_GetTicks(); break; }
            }
            char buf[SND_CHUNK / 4];
            size_t want = (size_t)(S.cur_left < (long long)sizeof buf ? S.cur_left : (long long)sizeof buf);
            size_t got = fread(buf, 1, want, S.fp);
            if (got < want) { snd_fail("A file changed while it was being sent"); return; }
            sl_put(&S.l, buf, got);
            S.cur_left -= (long long)got;
            S.sent += (long long)got;
            if (S.cur_left <= 0) { fclose(S.fp); S.fp = NULL; }
        }
        if (now - S.rate_t >= 1000) {
            float r1 = (float)(S.sent - S.rate_mark) * 1000.0f / (float)(now - S.rate_t);
            S.rate = S.rate > 0 ? S.rate * 0.5f + r1 * 0.5f : r1;
            S.rate_mark = S.sent;
            S.rate_t = now;
        }
        if (S.phase == SP_SEND && SDL_GetTicks() - S.l.last > 20000) { snd_fail("The connection was lost"); return; }   /* (now is from before this frame's sending) */
    }
    if (S.phase == SP_WAITDONE) {
        if (sl_flush(&S.l) < 0) { snd_fail("The connection was lost"); return; }
        while ((r = sl_line(&S.l, line, sizeof line)) > 0) {
            if (!strcmp(line, "done")) {
                sl_close(&S.l);
                S.phase = SP_DONE;
                snprintf(S.msg, sizeof S.msg, "%s %s %s%s%s", S.label, tr("is on"), S.to.name, S.plan[0] ? ". " : "",
                         S.plan[0] ? tr("It installs there by itself, then it's under Ports") : "");
                navsnd_play(1);
                return;
            }
            if (!strncmp(line, "no\t", 3)) { snd_fail("That device could not save it (is its card full or read-only?)"); return; }
        }
        if (r < 0 || SDL_GetTicks() - S.l.last > 30000) { snd_fail("The connection was lost"); return; }
    }
}

/* ---- finding the others: asked once a second while the Send screen is open ---- */
static void snd_who_tick(void) {
    if (G.screen != SCR_SEND || S.phase != SP_PICK) return;
    Uint32 now = SDL_GetTicks();
    for (int i = 0; i < nsnd_peers; i++)
        if (now - snd_peers[i].seen > 4000) snd_peers[i--] = snd_peers[--nsnd_peers];
    if (S.sel >= nsnd_peers) S.sel = nsnd_peers ? nsnd_peers - 1 : 0;
    if (now < S.next_who || near_fd < 0) return;
    S.next_who = now + 1000;
    char m[64];
    snprintf(m, sizeof m, "EMBER1-WHO\t%s", snd_me);
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons(NEAR_PORT);
    a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    sendto(near_fd, m, (int)strlen(m), 0, (struct sockaddr *)&a, sizeof a);
    const char *extra = getenv("EMBER_SEND_PEER");         /* tests: an address to ask as well ("ip:udp-port") */
    if (extra && *extra) {
        char ip[48];
        int port = NEAR_PORT;
        snprintf(ip, sizeof ip, "%s", extra);
        char *c = strchr(ip, ':');
        if (c) { *c = 0; port = atoi(c + 1); }
        a.sin_port = htons((unsigned short)port);
        inet_pton(AF_INET, ip, &a.sin_addr);
        sendto(near_fd, m, (int)strlen(m), 0, (struct sockaddr *)&a, sizeof a);
    }
}

/* ======================= receiving ======================= */
enum { RP_IDLE, RP_HEAD, RP_ASK, RP_RECV };
static struct {
    int lfd, port, phase, mode, sys, nf, cur, roms, saves, backups, magic;
    char from[48], model[64], what[200], sysid[32], folder[256], key[56], why[16];
    SFile *f;
    long long total, got, cur_left, need;
    FILE *fp;
    SLink l;
    enum Screen ret;
    Uint32 t0;
    char stamp[32];
    int had_saves;                        /* this device already had saves for it */
} R = {.lfd = -1, .l = {.fd = -1}};

static void rcv_listen(void) {
    int want = snd_receive_on() && (DESKTOP || G.wip[0]);
    if (!want) {
        if (R.lfd >= 0 && R.phase == RP_IDLE) { pf_sock_close(R.lfd); R.lfd = -1; }
        return;
    }
    if (R.lfd >= 0) return;
    static Uint32 retry;
    if (SDL_GetTicks() < retry || pf_net_init() != 0) return;
    retry = SDL_GetTicks() + 5000;
    int fd = (int)socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const void *)&one, sizeof one);
    int port = atoi(env_or("EMBER_SEND_PORT", "0"));
    if (port <= 0) port = SND_TCP;
    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)port);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (bind(fd, (struct sockaddr *)&a, sizeof a) != 0 || listen(fd, 2) != 0) { pf_sock_close(fd); return; }
    pf_sock_nonblock(fd);
    R.lfd = fd;
    R.port = port;
}

/* "EMBER1-WHO" from someone's Send screen: say who we are, to them alone */
static void snd_udp(const char *buf, const struct sockaddr_in *from) {
    if (!strncmp(buf, "EMBER1-WHO\t", 11)) {
        if (!strcmp(buf + 11, snd_me) || R.lfd < 0 || R.phase != RP_IDLE || kid_on()) return;
        char nick[64], model[64], m[220];
        snd_name(nick, sizeof nick);
        snd_model(model, sizeof model);
        snprintf(m, sizeof m, "EMBER1-RX\t%s\t%s\t%s\t%d", snd_me, nick, model, R.port);
        sendto(near_fd, m, (int)strlen(m), 0, (const struct sockaddr *)from, sizeof *from);
        return;
    }
    if (!strncmp(buf, "EMBER1-RX\t", 10) && G.screen == SCR_SEND) {
        char tmp[300], *f[5] = {0};
        int nf = 0;
        snprintf(tmp, sizeof tmp, "%s", buf);
        for (char *p = tmp; nf < 5; ) {
            f[nf++] = p;
            char *t = strchr(p, '\t');
            if (!t) break;
            *t = 0;
            p = t + 1;
        }
        if (nf < 5 || !strcmp(f[1], snd_me)) return;
        SPeer *p = NULL;
        for (int i = 0; i < nsnd_peers; i++) if (!strcmp(snd_peers[i].id, f[1])) p = &snd_peers[i];
        if (!p) {
            if (nsnd_peers >= SND_PEERS) return;
            p = &snd_peers[nsnd_peers++];
            memset(p, 0, sizeof *p);
            navsnd_play(0);
        }
        inet_ntop(AF_INET, &from->sin_addr, p->ip, sizeof p->ip);
        snprintf(p->id, sizeof p->id, "%s", f[1]);
        snprintf(p->name, sizeof p->name, "%s", f[2]);
        snprintf(p->model, sizeof p->model, "%s", f[3]);
        p->port = atoi(f[4]);
        p->seen = SDL_GetTicks();
    }
}

static void rcv_end(void) {
    if (R.fp) { fclose(R.fp); R.fp = NULL; }
    if (R.cur >= 0 && R.cur < R.nf && R.phase == RP_RECV) {         /* a half-written file goes */
        char part[PATH_LEN + 8];
        snprintf(part, sizeof part, "%s.part", R.f[R.cur].path);
        remove(part);
    }
    sl_close(&R.l);
    R.phase = RP_IDLE;
    if (G.screen == SCR_RECV) G.screen = R.ret == SCR_RECV ? SCR_HOME : R.ret;
}

static void rcv_refuse(const char *why) {
    sl_printf(&R.l, "no\t%s\n", why);
    sl_flush(&R.l);
    rcv_end();
}

/* where this device keeps the game: its folder under saves, from the copy it has */
static void rcv_game_folder(char *out, size_t n) {
    snprintf(out, n, "%s", R.folder);
    if (R.sys < 0) return;
    for (int i = 0; i < R.nf; i++)
        if (R.f[i].kind == SK_ROM) {                       /* the game comes too: beside its new place */
            char name[512], folder[256];
            if (snd_game_names(R.f[i].path, name, sizeof name, folder, sizeof folder)) snprintf(out, n, "%s", folder);
            return;
        }
    Rom *tmp = calloc(MAX_ROMS, sizeof(Rom));
    if (!tmp) return;
    int k = scan_system(&G.systems[R.sys], tmp, MAX_ROMS);
    for (int i = 0; i < k; i++) {
        char key[56];
        players_key(tmp[i].path, key, sizeof key);
        if (strcmp(key, R.key)) continue;
        char name[512], folder[256];
        if (snd_game_names(tmp[i].path, name, sizeof name, folder, sizeof folder)) snprintf(out, n, "%s", folder);
        break;
    }
    free(tmp);
}

/* the whole list is in: check it, work out where each file goes, ask */
static void rcv_header_done(void) {
    if (kid_on()) { rcv_refuse("kid"); return; }
    if (!snd_receive_on()) { rcv_refuse("off"); return; }
    if (!R.nf) { rcv_refuse("bad"); return; }
    R.sys = -1;
    if (R.mode != SM_ALL) {
        R.sys = find_system(R.sysid);
        if (R.sys < 0) { rcv_refuse("system"); return; }
    }
    char consoledir[PATH_LEN], sd[PATH_LEN];
    prof_saves_dir(sd, sizeof sd);
    if (R.sys >= 0 && !system_dir_n(G.roms_dir, &G.systems[R.sys], 0, consoledir, sizeof consoledir))
        snprintf(consoledir, sizeof consoledir, "%s/%s", G.roms_dir, G.systems[R.sys].id);
    /* the games first: the saves' folder follows the game's place */
    for (int i = 0; i < R.nf; i++)
        if (R.f[i].kind == SK_ROM) snprintf(R.f[i].path, sizeof R.f[i].path, "%s/%s", consoledir, R.f[i].rel);
    char folder[256];
    rcv_game_folder(folder, sizeof folder);
    if (!snd_rel_ok(folder)) snprintf(folder, sizeof folder, "%s", R.sys >= 0 ? G.systems[R.sys].id : "saves");
    R.need = 0;
    R.had_saves = 0;
    for (int i = 0; i < R.nf; i++) {
        SFile *f = &R.f[i];
        if (f->kind == SK_SAVE) snprintf(f->path, sizeof f->path, "%s/%s/%s", sd, folder, f->rel);
        else if (f->kind == SK_ART) snprintf(f->path, sizeof f->path, "%s/%s/%s", G.art_dir, G.systems[R.sys].id, f->rel);
        else if (f->kind == SK_ALLSAVE) snprintf(f->path, sizeof f->path, "%s/%s", sd, f->rel);
        struct stat st;
        f->skip = 0;
        if (stat(f->path, &st) == 0) {
            long long dt = (long long)st.st_mtime - f->mtime;
            if ((long long)st.st_size == f->size && dt >= -2 && dt <= 2) f->skip = 1;   /* the same file */
            else if (f->kind == SK_SAVE || f->kind == SK_ALLSAVE) R.had_saves = 1;
        }
        if (!f->skip) R.need += f->size;
    }
    unsigned long long free_b = 0, total_b = 0;
    if (pf_disk_space(G.roms_dir, &free_b, &total_b) && (unsigned long long)R.need + 8 * 1024 * 1024 > free_b) { rcv_refuse("space"); return; }
    R.phase = RP_ASK;
    R.t0 = SDL_GetTicks();
    R.ret = G.screen == SCR_RECV ? R.ret : G.screen;
    G.screen = SCR_RECV;
    navsnd_play(1);
}

static void rcv_parse(char *line) {
    char *f[6] = {0};
    int nf = 0;
    for (char *p = line; nf < 6; ) {
        f[nf++] = p;
        char *t = strchr(p, nf < 5 ? '\t' : '\0');            /* the path may hold anything but a newline */
        if (!t || !*t) break;
        *t = 0;
        p = t + 1;
    }
    if (!strcmp(f[0], "from") && nf >= 3) { snprintf(R.from, sizeof R.from, "%s", f[1]); snprintf(R.model, sizeof R.model, "%s", f[2]); }
    else if (!strcmp(f[0], "what") && nf >= 2) snprintf(R.what, sizeof R.what, "%s", f[1]);
    else if (!strcmp(f[0], "mode") && nf >= 2) R.mode = !strcmp(f[1], "saves") ? SM_SAVES : !strcmp(f[1], "allsaves") ? SM_ALL : SM_GAME;
    else if (!strcmp(f[0], "sys") && nf >= 2) snprintf(R.sysid, sizeof R.sysid, "%s", f[1]);
    else if (!strcmp(f[0], "folder") && nf >= 2) snprintf(R.folder, sizeof R.folder, "%s", f[1]);
    else if (!strcmp(f[0], "key") && nf >= 2) snprintf(R.key, sizeof R.key, "%s", f[1]);
    else if (!strcmp(f[0], "file") && nf >= 5) {
        if (R.nf >= SND_MAXF) { snprintf(R.why, sizeof R.why, "bad"); return; }
        int k = -1;
        for (int i = 0; i < SK_N; i++) if (!strcmp(f[1], SK_NAMES[i])) k = i;
        long long sz = atoll(f[2]);
        /* each mode takes only its own kinds of file */
        int fits = k >= 0 && (R.mode == SM_ALL ? k == SK_ALLSAVE : R.mode == SM_SAVES ? (k == SK_SAVE || k == SK_ART) : k != SK_ALLSAVE);
        if (!fits || sz < 0 || !snd_rel_ok(f[4])) { snprintf(R.why, sizeof R.why, "bad"); return; }
        SFile *x = &R.f[R.nf++];
        memset(x, 0, sizeof *x);
        x->kind = k;
        x->size = sz;
        x->mtime = atoll(f[3]);
        snprintf(x->rel, sizeof x->rel, "%s", f[4]);
        R.total += sz;
    }
}

/* a file is all in: the old one (if it differs) to the backups, then the new one in its place */
static int rcv_finish_file(SFile *f) {
    char part[PATH_LEN + 8];
    snprintf(part, sizeof part, "%s.part", f->path);
    if (pf_exists(f->path)) {
        char bdir[PATH_LEN + 600], bpath[PATH_LEN + 1200];
        snprintf(bdir, sizeof bdir, "%s/ember/received-backups/%s/%s", G.data_dir, R.stamp, SK_NAMES[f->kind]);
        char rd[420];
        snprintf(rd, sizeof rd, "%s", f->rel);
        char *sl = strrchr(rd, '/');
        if (sl) { *sl = 0; snprintf(bdir + strlen(bdir), sizeof bdir - strlen(bdir), "/%s", rd); }
        pf_mkdirs(bdir);
        const char *b = strrchr(f->path, '/');
        snprintf(bpath, sizeof bpath, "%s/%s", bdir, b ? b + 1 : f->path);
        remove(bpath);
        if (rename(f->path, bpath) != 0) {
            snprintf(bpath, sizeof bpath, "%s.before-send", f->path);       /* another card: beside it */
            remove(bpath);
            if (rename(f->path, bpath) != 0) remove(f->path);
        }
        R.backups++;
    }
    if (rename(part, f->path) != 0) return 0;
#ifndef _WIN32
    struct utimbuf ut = {(time_t)f->mtime, (time_t)f->mtime};
    utime(f->path, &ut);                                    /* the same time as there: Save sync and the next send see it is the same */
#endif
    if (f->kind == SK_ROM) R.roms++;
    if (f->kind == SK_SAVE || f->kind == SK_ALLSAVE) R.saves++;
    return 1;
}

static int rcv_open_next(void) {
    for (;;) {
        R.cur++;
        if (R.cur >= R.nf) return 0;
        SFile *f = &R.f[R.cur];
        if (f->skip) continue;
        char dir[PATH_LEN], part[PATH_LEN + 8];
        snprintf(dir, sizeof dir, "%s", f->path);
        char *sl = strrchr(dir, '/');
        if (sl) { *sl = 0; pf_mkdirs(dir); }
        snprintf(part, sizeof part, "%s.part", f->path);
        R.fp = fopen(part, "wb");
        if (!R.fp) return -1;
        R.cur_left = f->size;
        if (f->size == 0) {
            fclose(R.fp);
            R.fp = NULL;
            if (!rcv_finish_file(f)) return -1;
            continue;
        }
        return 1;
    }
}

static void rcv_accept(void) {
    if (R.phase != RP_ASK) return;
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    strftime(R.stamp, sizeof R.stamp, "%Y-%m-%d %H%M%S", tm);
    for (int i = 0; i < R.nf; i++) if (R.f[i].skip) sl_printf(&R.l, "skip\t%d\n", i);
    sl_printf(&R.l, "go\n");
    R.phase = RP_RECV;
    R.cur = -1;
    R.got = 0;
    R.roms = R.saves = R.backups = 0;
    R.l.last = SDL_GetTicks();
    int k = rcv_open_next();
    if (k < 0) { rcv_refuse("write"); toast("Could not write to the card"); return; }
    if (k == 0) R.cur = R.nf;
}

static void rcv_done(void) {
    fprintf(stderr, "ember: received %d file(s), %lld bytes, from %s\n", R.nf, R.got, R.from);
    sl_printf(&R.l, "done\n");
    for (int i = 0; i < 50 && sl_flush(&R.l) == 0; i++) SDL_Delay(10);
    char m[400];
    if (R.mode == SM_ALL) snprintf(m, sizeof m, "%s %s: %d %s", tr("Saves from"), R.from, R.saves, tr("saves"));
    else snprintf(m, sizeof m, "%s %s %s", R.what, tr("came from"), R.from);
    if (R.backups) {
        char b[160];
        snprintf(b, sizeof b, ". %s", tr("What it replaced is in received-backups"));
        strncat(m, b, sizeof m - strlen(m) - 1);
    }
    int roms = R.roms;
    rcv_end();
    if (roms) refresh_systems();                            /* the new game is in the list */
    toast(m);
    navsnd_play(1);
}

static void rcv_tick(void) {
    rcv_listen();
    if (R.lfd >= 0) {
        int c = (int)accept(R.lfd, NULL, NULL);
        if (c >= 0) {
            if (R.phase != RP_IDLE) {                       /* one at a time */
                send(c, "no\tbusy\n", 8, MSG_NOSIGNAL);
                pf_sock_close(c);
            } else {
#ifdef SO_NOSIGPIPE
                { int one = 1; setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, (const void *)&one, sizeof one); }
#endif
                pf_sock_nonblock(c);
                if (!R.f) R.f = calloc(SND_MAXF, sizeof(SFile));
                if (!R.f) { pf_sock_close(c); return; }
                R.l.fd = c;
                R.l.last = SDL_GetTicks();
                R.phase = RP_HEAD;
                R.nf = 0;
                R.total = 0;
                R.from[0] = R.model[0] = R.what[0] = R.sysid[0] = R.folder[0] = R.key[0] = R.why[0] = 0;
                R.mode = SM_GAME;
                R.magic = 0;
                R.t0 = SDL_GetTicks();
            }
        }
    }
    if (R.phase == RP_IDLE) return;
    if (sl_flush(&R.l) < 0) { rcv_end(); return; }
    char line[1200];
    int r = 0;
    if (R.phase == RP_HEAD) {
        while ((r = sl_line(&R.l, line, sizeof line)) > 0) {
            if (!R.magic) {
                if (strcmp(line, "EMBERSEND1")) { rcv_end(); return; }
                R.magic = 1;
                continue;
            }
            if (!strcmp(line, "end")) {
                if (R.why[0]) rcv_refuse(R.why);
                else rcv_header_done();
                return;
            }
            rcv_parse(line);
        }
        if (r < 0 || SDL_GetTicks() - R.t0 > 15000) rcv_end();
        return;
    }
    if (R.phase == RP_ASK) {
        /* the sender gave up or went away: the question goes too */
        char peek;
        int k = (int)recv(R.l.fd, &peek, 1, MSG_PEEK);
        if (k == 0 || (k < 0 && !snd_wouldblock())) { rcv_end(); toast("The other device stopped sending"); return; }
        if (SDL_GetTicks() - R.t0 > 110000) rcv_refuse("timeout");
        return;
    }
    if (R.phase == RP_RECV) {
        Uint32 until = SDL_GetTicks() + 12;
        static char buf[SND_CHUNK];
        while (R.cur < R.nf && SDL_GetTicks() < until) {
            size_t want = (size_t)(R.cur_left < (long long)sizeof buf ? R.cur_left : (long long)sizeof buf);
            int n = (int)recv(R.l.fd, buf, (int)want, 0);
            if (n == 0 || (n < 0 && !snd_wouldblock())) { rcv_end(); toast("The other device stopped sending"); return; }
            if (n < 0) break;
            R.l.last = SDL_GetTicks();
            if (fwrite(buf, 1, (size_t)n, R.fp) != (size_t)n) { fclose(R.fp); R.fp = NULL; rcv_refuse("write"); toast("Could not write to the card (is it full?)"); return; }
            R.cur_left -= n;
            R.got += n;
            if (R.cur_left <= 0) {
                int bad = fclose(R.fp) != 0;
                R.fp = NULL;
                if (bad || !rcv_finish_file(&R.f[R.cur])) { rcv_refuse("write"); toast("Could not write to the card (is it full?)"); return; }
                int k = rcv_open_next();
                if (k < 0) { rcv_refuse("write"); toast("Could not write to the card"); return; }
                if (k == 0) { R.cur = R.nf; break; }
            }
        }
        if (R.cur >= R.nf) { rcv_done(); return; }
        if (SDL_GetTicks() - R.l.last > 20000) { rcv_end(); toast("The other device stopped sending"); }
    }
}

/* every frame, from the main loop */
static void snd_tick(void) {
    if (!snd_me[0]) snprintf(snd_me, sizeof snd_me, "%08lx", (unsigned long)(((Uint32)time(NULL) * 2654435761u) ^ SDL_GetPerformanceCounter()) & 0xffffffffu);
    snd_who_tick();
    snd_tick_send();
    rcv_tick();
}

/* ======================= the screens ======================= */
static void snd_size(long long b, char *out, size_t n) {
    if (b >= 1000000000LL) snprintf(out, n, "%.1f GB", b / 1e9);
    else if (b >= 1000000LL) snprintf(out, n, "%.1f MB", b / 1e6);
    else if (b >= 1000LL) snprintf(out, n, "%.0f KB", b / 1e3);
    else snprintf(out, n, "%lld bytes", b);
}

/* "game, 3 saves, box art" */
static void snd_summary(const SFile *f, int nf, int skipped_too, char *out, size_t n) {
    int c[SK_N] = {0};
    long long bytes = 0;
    for (int i = 0; i < nf; i++) if (skipped_too || !f[i].skip) { c[f[i].kind]++; bytes += f[i].size; }
    char sz[32];
    snd_size(bytes, sz, sizeof sz);
    out[0] = 0;
    size_t l = 0;
    if (c[SK_ROM]) l += (size_t)snprintf(out + l, n - l, "%s", c[SK_ROM] > 1 ? tr("the game (several files)") : tr("the game"));
    int sv = c[SK_SAVE] + c[SK_ALLSAVE];
    if (sv && l < n) l += (size_t)snprintf(out + l, n - l, "%s%d %s", l ? ", " : "", sv, sv == 1 ? tr("save file") : tr("save files"));
    if (c[SK_ART] && l < n) l += (size_t)snprintf(out + l, n - l, "%s%s", l ? ", " : "", tr("box art"));
    if (l < n) snprintf(out + l, n - l, "%s%s", l ? "  \xC2\xB7  " : "", sz);
}

static void snd_bar(int y, long long done, long long total, const char *left, const char *right) {
    int x = 40, w = SCREEN_W - 80, h = 18;
    fill_round(x, y, w, h, 9, C_PANEL);
    int fw = total > 0 ? (int)((double)w * (double)done / (double)total) : w;
    if (fw > w) fw = w;
    if (fw > 0) fill_round(x, y, fw < 18 ? 18 : fw, h, 9, C_ACCENT);
    if (left) draw_text(G.f_small, left, x, y + 26, C_DIM, 0, w / 2);
    if (right) draw_text(G.f_small, right, x + w, y + 26, C_DIM, 2, w / 2);
}

static void draw_send(void) {
    draw_header("Send to another Ember");
    char sum[200], line[300];
    if (S.phase == SP_PICK) {
        int y = 58;
        draw_text(G.f_med, S.label, 24, y, C_ACCENT2, 0, SCREEN_W - 48);
        y += 34;
        snd_summary(S.f, S.nf, 1, sum, sizeof sum);
        if (S.mode != SM_ALL && S.can_saves) {
            snprintf(line, sizeof line, "< %s >", tr(S.mode == SM_GAME ? "Game and saves" : "Saves only"));
            draw_text(G.f_small, line, 24, y, C_TEXT, 0, SCREEN_W - 48);
            y += 26;
        }
        draw_text(G.f_small, S.nf ? sum : tr("Nothing to send"), 24, y, C_DIM, 0, SCREEN_W - 48);
        y += 36;
        if (!nsnd_peers) {
            draw_text(G.f_med, DESKTOP ? "Looking for Ember devices on this network..." : "Looking for Ember devices on this Wi-Fi...", SCREEN_W / 2, y + 40, C_TEXT, 1, SCREEN_W - 40);
            wrap_center = 1;
            draw_wrapped(G.f_small, "Turn the other device on, on the same Wi-Fi, and leave it on any Ember screen (not in a game), with Settings > Network > Receive from other Embers on. It shows up here by itself.",
                         40, y + 84, SCREEN_W - 80, 26, 0, 4, C_DIM);
            wrap_center = 0;
            draw_footer(S.mode != SM_ALL && S.can_saves ? "LEFT/RIGHT  game or saves only     B  back" : "B  back");
            return;
        }
        int row_h = 60;
        for (int i = 0; i < nsnd_peers && y + row_h < SCREEN_H - 34; i++) {
            SPeer *p = &snd_peers[i];
            int sel = i == S.sel;
            hot_add(12, y, SCREEN_W - 24, row_h - 8, i, S.sel, A_DOWN, A_UP, 1);
            fill_round(12, y, SCREEN_W - 24, row_h - 8, 12, sel ? C_ACCENT : C_PANEL);
            int two = strcmp(p->model, p->name) != 0;
            draw_text(G.f_med, p->name, 30, two ? y + 4 : y + 12, sel ? C_DARK : C_TEXT, 0, SCREEN_W - 220);
            if (two) draw_text(G.f_small, p->model, 30, y + 30, sel ? C_DARK : C_DIM, 0, SCREEN_W - 220);
            if (sel) draw_text(G.f_small, "A  send", SCREEN_W - 30, y + 16, C_DARK, 2, 160);
            y += row_h;
        }
        draw_footer(S.mode != SM_ALL && S.can_saves ? "A  send     LEFT/RIGHT  game or saves only     B  back" : "A  send     B  back");
        return;
    }
    int y = 70;
    draw_text(G.f_med, S.label, SCREEN_W / 2, y, C_ACCENT2, 1, SCREEN_W - 40);
    y += 40;
    if (S.phase == SP_CONNECT || S.phase == SP_ASK) {
        snprintf(line, sizeof line, "%s %s...", tr("Waiting for a yes on"), S.to.name);
        draw_text(G.f_med, line, SCREEN_W / 2, y + 30, C_TEXT, 1, SCREEN_W - 40);
        wrap_center = 1;
        draw_wrapped(G.f_small, "Someone on that device presses A to take it.", 40, y + 76, SCREEN_W - 80, 26, 0, 2, C_DIM);
        wrap_center = 0;
        draw_footer("B  cancel");
        return;
    }
    if (S.phase == SP_SEND || S.phase == SP_WAITDONE) {
        snprintf(line, sizeof line, "%s %s", tr("Sending to"), S.to.name);
        draw_text(G.f_med, line, SCREEN_W / 2, y, C_TEXT, 1, SCREEN_W - 40);
        if (S.cur >= 0 && S.cur < S.nf) {
            const char *b = strrchr(S.f[S.cur].rel, '/');
            draw_text(G.f_small, b ? b + 1 : S.f[S.cur].rel, SCREEN_W / 2, y + 36, C_DIM, 1, SCREEN_W - 60);
        }
        char a[40], t[40], l2[100], r2[60];
        snd_size(S.sent, a, sizeof a);
        snd_size(S.total, t, sizeof t);
        snprintf(l2, sizeof l2, "%s / %s", a, t);
        r2[0] = 0;
        if (S.rate > 0) { snd_size((long long)S.rate, a, sizeof a); snprintf(r2, sizeof r2, "%s/s", a); }
        snd_bar(y + 80, S.sent, S.total, l2, r2);
        draw_footer("B  cancel");
        return;
    }
    draw_text(G.f_med, S.phase == SP_DONE ? "Sent" : "Not sent", SCREEN_W / 2, y + 20, S.phase == SP_DONE ? C_ACCENT : C_TEXT, 1, SCREEN_W - 40);
    wrap_center = 1;
    draw_wrapped(G.f_small, S.msg, 40, y + 66, SCREEN_W - 80, 26, 0, 4, C_DIM);
    wrap_center = 0;
    draw_footer(S.phase == SP_DONE ? "A  done" : "A  try again     B  back");
}

static void send_input(enum Action a) {
    if (S.phase == SP_PICK) {
        if (a == A_UP && S.sel > 0) S.sel--;
        if (a == A_DOWN && S.sel < nsnd_peers - 1) S.sel++;
        if ((a == A_LEFT || a == A_RIGHT) && S.mode != SM_ALL && S.can_saves) { S.mode = S.mode == SM_GAME ? SM_SAVES : SM_GAME; snd_build(); }
        if (a == A_OK && S.sel < nsnd_peers) snd_start(&snd_peers[S.sel]);
        if (a == A_BACK) G.screen = S.ret == SCR_SEND ? SCR_HOME : S.ret;
        return;
    }
    if (S.phase == SP_DONE || S.phase == SP_FAIL) {
        if (a == A_OK && S.phase == SP_FAIL) { S.phase = SP_PICK; nsnd_peers = 0; S.next_who = 0; snd_build(); return; }
        if (a == A_OK || a == A_BACK) G.screen = S.ret == SCR_SEND ? SCR_HOME : S.ret;
        return;
    }
    if (a == A_BACK) {                                      /* cancel: the other side sees the line drop */
        snd_fail("You stopped it");
        G.screen = S.ret == SCR_SEND ? SCR_HOME : S.ret;
        toast("Sending stopped");
    }
}

static void draw_recv(void) {
    draw_header("From another Ember");
    char line[300], sum[200];
    int y = 64;
    if (strcmp(R.from, R.model)) snprintf(line, sizeof line, "%s  (%s)", R.from, R.model);
    else snprintf(line, sizeof line, "%s", R.from);
    draw_text(G.f_small, line, SCREEN_W / 2, y, C_DIM, 1, SCREEN_W - 40);
    y += 30;
    if (R.phase == RP_ASK) {
        draw_text(G.f_med, "wants to send you", SCREEN_W / 2, y, C_TEXT, 1, SCREEN_W - 40);
        y += 36;
        draw_text(G.f_med, R.what, SCREEN_W / 2, y, C_ACCENT2, 1, SCREEN_W - 40);
        y += 40;
        snd_summary(R.f, R.nf, 0, sum, sizeof sum);
        if (R.sys >= 0) snprintf(line, sizeof line, "%s  \xC2\xB7  %s", G.systems[R.sys].name, sum);
        else snprintf(line, sizeof line, "%s", sum);
        draw_text(G.f_small, line, SCREEN_W / 2, y, C_TEXT, 1, SCREEN_W - 40);
        y += 34;
        int same = 0;
        for (int i = 0; i < R.nf; i++) same += R.f[i].skip;
        wrap_center = 1;
        if (same == R.nf) { draw_wrapped(G.f_small, "You already have all of it.", 40, y, SCREEN_W - 80, 24, 0, 2, C_DIM); y += 30; }
        else if (same) {
            snprintf(line, sizeof line, "%s %d %s", tr("Left out:"), same, tr(same == 1 ? "file you already have" : "files you already have"));
            draw_text(G.f_small, line, SCREEN_W / 2, y, C_DIM, 1, SCREEN_W - 40);
            y += 30;
        }
        if (same < R.nf && R.had_saves) draw_wrapped(G.f_small, "Saves you have that differ are kept as a backup (received-backups), not lost.", 40, y, SCREEN_W - 80, 24, 0, 3, C_DIM);
        wrap_center = 0;
        draw_footer("A  take it     B  no thanks");
        return;
    }
    snprintf(line, sizeof line, "%s %s", tr("Getting"), R.what);
    draw_text(G.f_med, line, SCREEN_W / 2, y + 10, C_TEXT, 1, SCREEN_W - 40);
    char a[40], t[40], l2[100];
    snd_size(R.got, a, sizeof a);
    snd_size(R.need, t, sizeof t);
    snprintf(l2, sizeof l2, "%s / %s", a, t);
    snd_bar(y + 70, R.got, R.need, l2, NULL);
    draw_footer("B  stop");
}

static void recv_input(enum Action a) {
    if (R.phase == RP_ASK) {
        if (a == A_OK) rcv_accept();
        if (a == A_BACK) rcv_refuse("declined");
        return;
    }
    if (R.phase == RP_RECV && a == A_BACK) { rcv_end(); toast("Stopped. Nothing half-copied was kept"); }
    if (R.phase == RP_IDLE && (a == A_OK || a == A_BACK)) G.screen = R.ret == SCR_RECV ? SCR_HOME : R.ret;
}

/* Settings > Network > Receive from other Embers */
static void rcv_toggle(void) {
    int on = !snd_receive_on();
    pref_set_int("ember/receive", on);
    toast(on ? "Other Ember devices can send you games and saves. You're asked each time" : "Other Ember devices can't send you anything now");
}
