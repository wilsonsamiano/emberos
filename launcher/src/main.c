/*
 * Ember launcher - the front end of EmberOS for the Anbernic RG34XX.
 *
 * Plain C + SDL2 + SDL2_ttf. Runs fullscreen on KMS/DRM on the device and in a
 * window on a desktop for development (EMBER_WINDOWED=1).
 *
 * Input: keyboard (desktop) and raw evdev gamepads (device). The RG34XX pad is
 * exposed by the rocknix-singleadc-joypad driver as "H700 Gamepad" using the
 * standard BTN_* codes, so reading evdev directly avoids needing an SDL
 * controller mapping.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __linux__
#include <linux/input.h>
#endif

#define OS_NAME "EmberOS"
#define SCREEN_W 720
#define SCREEN_H 480
#define MAX_SYSTEMS 64
#define MAX_ROMS 4096
#define MAX_RECENT 20
#define MAX_PADS 8
#define PATH_LEN 1024

/* ---------- theme (Settings > Theme) ---------- */
typedef struct { Uint8 r, g, b, a; } Col;
/* built-in themes; more come from theme files (see themes_load) */
typedef struct { const char *name; Col bg, panel, accent, accent2, text, dim; } BuiltinTheme;
static const BuiltinTheme BUILTIN_THEMES[] = {
    {"Ember",  {18, 16, 20, 255}, {30, 27, 34, 255}, {255, 122, 48, 255}, {255, 186, 73, 255}, {240, 234, 228, 255}, {150, 140, 135, 255}},
    {"Ocean",  {12, 18, 26, 255}, {22, 32, 44, 255}, {64, 170, 255, 255}, {120, 220, 255, 255}, {228, 238, 246, 255}, {130, 150, 168, 255}},
    {"Forest", {14, 20, 16, 255}, {24, 34, 27, 255}, {98, 204, 112, 255}, {190, 232, 120, 255}, {230, 240, 228, 255}, {136, 156, 138, 255}},
    {"Grape",  {20, 14, 26, 255}, {34, 25, 44, 255}, {178, 120, 255, 255}, {236, 150, 255, 255}, {240, 232, 248, 255}, {154, 138, 170, 255}},
    {"Rose",   {24, 14, 18, 255}, {40, 24, 31, 255}, {255, 99, 146, 255}, {255, 170, 190, 255}, {248, 232, 236, 255}, {170, 136, 146, 255}},
    {"Gold",   {20, 18, 12, 255}, {34, 31, 22, 255}, {240, 196, 48, 255}, {255, 228, 140, 255}, {244, 240, 226, 255}, {160, 152, 128, 255}},
    {"Mono",   {16, 16, 16, 255}, {32, 32, 32, 255}, {225, 225, 225, 255}, {255, 255, 255, 255}, {240, 240, 240, 255}, {140, 140, 140, 255}},
    {"Light",  {236, 232, 226, 255}, {255, 252, 247, 255}, {235, 100, 30, 255}, {200, 120, 20, 255}, {30, 26, 24, 255}, {120, 112, 106, 255}},
};
#define NBUILTIN ((int)(sizeof BUILTIN_THEMES / sizeof BUILTIN_THEMES[0]))
#define MAX_THEMES 128
typedef struct {
    char name[48];
    Col bg, panel, accent, accent2, text, dim;
    char wall[1024];     /* background picture, "" = plain colour */
    int wall_dim;        /* 0-100: how much the background colour covers it */
    char icons[1024];    /* folder of <system>.png tile pictures, "" = built-in */
    char font[1024];     /* .ttf, "" = default */
    char from[16];       /* "", "EmberOS" or "RetroArch" */
    char src[1024];      /* the RetroArch theme file it came from */
} Theme;
static Theme THEMES[MAX_THEMES];
static int NTHEMES;
static Col C_BG, C_PANEL, C_ACCENT, C_ACCENT2, C_TEXT, C_DIM, C_DARK, C_ACCENT_DIM;
static int theme_sel;

/* ---------- data ---------- */
typedef struct {
    char id[32];        /* folder name under roms dir */
    char aliases[96];   /* every folder name it may have (" md megadrive genesis ") */
    char name[64];      /* display name */
    char exts[128];     /* space separated, lowercase, no dots */
    char core[64];      /* libretro core name without _libretro.so */
    int rom_count;
} System;

typedef struct {
    char path[PATH_LEN];
    char label[256];
    short sys;                  /* index into G.systems */
    signed char fav;
    signed char players;        /* 0 = unknown */
} Rom;

/* per-game settings and favourites: DATA/ember/games.txt, "path<TAB>key<TAB>value" */
typedef struct {
    char *path;
    char key[12];
    char val[40];
} GOpt;

/* player counts for one system (DATA/players/<id>.{db,gl}.tsv) */
typedef struct {
    int loaded, n;
    struct PEnt { char key[56]; int seq; signed char n; } *e;
} PTab;

/* home screen tiles */
enum TileKind { T_FAV, T_RECENT, T_SYS, T_MULTI, T_PARTY, T_SETTINGS };
typedef struct { enum TileKind kind; int sys; } Tile;

/* a game RetroArch's lobby says someone is hosting */
typedef struct {
    char game[96], user[40], country[8], ip[48], session[48];
    int port, joinable, password;
} Host;

/* netplay for one launch */
enum NetMode { NET_NONE, NET_HOST_INTERNET, NET_HOST_LAN, NET_JOIN };
typedef struct { enum NetMode mode; char ip[64]; int port; char session[48]; } Net;

typedef struct {
    char sys[32];
    char path[PATH_LEN];
} Recent;

enum Screen { SCR_HOME, SCR_GAMES, SCR_RECENT, SCR_SETTINGS, SCR_WIFI, SCR_KEYBOARD, SCR_POWER,
              SCR_BT, SCR_ABOUT, SCR_CHEEVOS, SCR_UPDATE, SCR_GMENU, SCR_JOIN, SCR_HOMESET, SCR_BATHIST };
enum KbFor { KB_WIFI, KB_RA_USER, KB_RA_PASS, KB_NICK, KB_NETIP };
enum Action { A_NONE, A_UP, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_MENU, A_PGUP, A_PGDN, A_X, A_Y, A_CANCEL, A_QUIT };

static struct {
    SDL_Window *win;
    SDL_Renderer *ren;
    TTF_Font *f_big, *f_med, *f_small;
    char font_path[PATH_LEN];
    char roms_dir[PATH_LEN];
    char data_dir[PATH_LEN];
    char systems_cfg[PATH_LEN];
    char run_cmd[PATH_LEN];
    int windowed;

    System systems[MAX_SYSTEMS];
    int nsys;
    int vis[MAX_SYSTEMS];       /* indexes of systems that have roms */
    int nvis;

    Rom *roms;
    int nroms;
    enum TileKind list_kind;    /* what SCR_GAMES shows: T_SYS (cur_sys) or a collection */

    Tile tiles[MAX_SYSTEMS + 8];
    int ntiles;
    int coll_count[T_SETTINGS + 1];
    int coll_dirty;
    int home_flags[4];          /* Favorites, Recent, 2 Players, 3-4 Players tiles shown */
    Rom *scratch;               /* MAX_ROMS, for building collections */
    time_t players_mtime;

    GOpt *gopts;
    int ngopts;
    PTab ptab[MAX_SYSTEMS];
    char ra_config_dir[PATH_LEN];

    /* game options menu */
    int gm_sys, gm_sel, gm_n, gm_items[10];
    char gm_path[PATH_LEN], gm_label[256];
    enum Screen gm_ret;
    int homeset_sel;

    /* joining a netplay game */
    Host hosts[64];
    int nhosts, join_sel, join_top, join_state;  /* 0 loading, 1 done, -1 failed */
    pid_t lobby_pid, players_pid;

    Recent recent[MAX_RECENT];
    int nrecent;

    enum Screen screen;
    int home_sel;               /* 0..nvis-1 systems, then Recent, Settings */
    int game_sel, game_top;
    int cur_sys;
    int recent_sel;
    int set_sel;
    int power_sel;

    int pads[MAX_PADS];
    int npads;
    struct { int min, max; } absx[MAX_PADS], absy[MAX_PADS];
    int stick_x[MAX_PADS], stick_y[MAX_PADS];
    Uint32 repeat_at, held_since;
    enum Action held;
    int set_top;

    /* extra places games can live (second SD card) */
    char roots[2][PATH_LEN];
    int nroots;
    time_t media_mtime;

    /* volume / brightness as the user set them (no rounding drift) */
    int volume, bright;
    Uint32 osd_until;
    int osd_kind;               /* 1 volume, 2 brightness */
    pid_t vol_pid;
    int vol_pending;

    /* box art for the selected game */
    SDL_Texture *art;
    char art_for[PATH_LEN];
    char art_dir[PATH_LEN];
    char icon_dir[PATH_LEN];
    SDL_Texture *icon[MAX_SYSTEMS + 8];  /* per system, then one per TileKind */
    signed char icon_state[MAX_SYSTEMS + 8]; /* 0 not tried, 1 tinted, 2 custom colours, -1 none */

    /* theme extras */
    SDL_Texture *wall;
    char base_font[PATH_LEN];   /* font_path when the theme has none */
    char theme_dir[PATH_LEN];   /* built-in theme files */

    /* Bluetooth (backend: ember-bt) */
    char bt_cmd[PATH_LEN];
    int bt_on, bt_avail, bt_scanning;
    struct { int paired, connected; char kind[12], mac[18], name[64]; } bts[24];
    int nbts, bt_sel, bt_top;
    Uint32 bt_poll_at;
    pid_t bt_pid;
    char bt_busy[80];

    /* RetroAchievements */
    char ra_user[64], ra_pass[64];
    int ra_on, ra_hardcore, ra_sel;

    /* box art download (ember-scrape) and system update (ember-update) */
    pid_t scrape_pid, update_pid;
    pid_t pm_pid;               /* ember-portmaster install */
    int about_scroll;
    int upd_sel;
    char upd_state[96];
    Uint32 upd_poll_at;

    /* Wi-Fi (backend: the ember-wifi script) */
    char wifi_cmd[PATH_LEN];
    int wifi_on;
    char wstate[32], wssid[64], wip[32];
    struct { int signal, secure, saved; char ssid[64]; } nets[32];
    int nnets, wifi_sel, wifi_top;
    Uint32 wifi_poll_at, wifi_scan_at;
    pid_t bg_pid;               /* running on/off/connect, reaped in the main loop */

    /* on-screen keyboard (Wi-Fi passwords, RetroAchievements login) */
    char kb_text[64], kb_ssid[64];
    int kb_row, kb_col, kb_layer, kb_show;
    enum KbFor kb_for;

    const char *shot;           /* dev aid: EMBER_SHOT */
    int shot_done;
    char toast[128];
    Uint32 toast_until;
    int running;
} G;

/* ---------- small utils ---------- */
static void str_lower(char *s) { for (; *s; s++) *s = (char)tolower((unsigned char)*s); }

static void trim(char *s) {
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    char *b = s;
    while (*b && isspace((unsigned char)*b)) b++;
    if (b != s) memmove(s, b, strlen(b) + 1);
}

static const char *env_or(const char *k, const char *d) {
    const char *v = getenv(k);
    return (v && *v) ? v : d;
}

static int file_exists(const char *p) { struct stat st; return stat(p, &st) == 0; }

static void toast(const char *msg) {
    snprintf(G.toast, sizeof G.toast, "%s", msg);
    G.toast_until = SDL_GetTicks() + 2000;
}

/* Strip extension and "(USA)" style tags for a friendlier label. */
static void make_label(const char *file, char *out, size_t n) {
    snprintf(out, n, "%s", file);
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = 0;
    char *p = out;
    while ((p = strpbrk(p, "([")) != NULL) {
        if (p > out && p[-1] == ' ') p[-1] = 0; else *p = 0;
        break;
    }
    trim(out);
    /* numbered ROM sets: "0123 - Name" -> "Name" (4 digits, so "007 - ..." stays) */
    char *q = out;
    while (isdigit((unsigned char)*q)) q++;
    if (q - out == 4 && !strncmp(q, " - ", 3) && q[3]) memmove(out, q + 3, strlen(q + 3) + 1);
    /* "Legend of Zelda, The - ..." -> "The Legend of Zelda - ..." */
    char *the = strstr(out, ", The");
    if (the && (the[5] == 0 || the[5] == ' ')) {
        char tmp[300];
        size_t head = (size_t)(the - out);
        snprintf(tmp, sizeof tmp, "The %.*s%s", (int)head, out, the + 5);
        snprintf(out, n, "%s", tmp);
    }
    if (!*out) snprintf(out, n, "%s", file);
}

/* ---------- systems.cfg ---------- */
/* Format, one per line:  id | Display Name | ext ext ext | core            */
static void load_systems(void) {
    FILE *f = fopen(G.systems_cfg, "r");
    if (!f) { fprintf(stderr, "ember: cannot open %s\n", G.systems_cfg); return; }
    char line[512];
    while (fgets(line, sizeof line, f) && G.nsys < MAX_SYSTEMS) {
        trim(line);
        if (!*line || *line == '#') continue;
        char *parts[5] = {0};
        int np = 0;
        char *save = NULL;
        for (char *t = strtok_r(line, "|", &save); t && np < 5; t = strtok_r(NULL, "|", &save))
            parts[np++] = t;
        if (np < 4) continue;
        System *s = &G.systems[G.nsys++];
        memset(s, 0, sizeof *s);
        for (int i = 0; i < 4; i++) trim(parts[i]);
        snprintf(s->aliases, sizeof s->aliases, " %s ", parts[0]);
        snprintf(s->id, sizeof s->id, "%.*s", (int)strcspn(parts[0], " \t"), parts[0]);
        snprintf(s->name, sizeof s->name, "%s", parts[1]);
        snprintf(s->exts, sizeof s->exts, " %s ", parts[2]);
        str_lower(s->exts);
        snprintf(s->core, sizeof s->core, "%s", parts[3]);
    }
    fclose(f);
}

static int ext_ok(const System *s, const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot || !dot[1]) return 0;
    char key[40];
    snprintf(key, sizeof key, " %s ", dot + 1);
    str_lower(key);
    return strstr(s->exts, key) != NULL;
}

static int cmp_rom(const void *a, const void *b) {
    return strcasecmp(((const Rom *)a)->label, ((const Rom *)b)->label);
}

/* favourites first, then A-Z */
static int cmp_rom_fav(const void *a, const void *b) {
    const Rom *x = a, *y = b;
    if (x->fav != y->fav) return y->fav - x->fav;
    return strcasecmp(x->label, y->label);
}

static int is_fav(const char *path);

/* a system's folder under root: any of its names, any letter case ("GBA",
   "megadrive"), also inside a roms/ folder as Knulli/Batocera cards have it.
   which picks the n-th match so a card with both "md" and "megadrive" gives both. */
static int system_dir_n(const char *root, const System *s, int which, char *out, size_t n) {
    char bases[2][PATH_LEN];
    int nb = 0;
    snprintf(bases[nb++], PATH_LEN, "%s", root);
    DIR *d = opendir(root);
    if (!d) return 0;
    struct dirent *e;
    while ((e = readdir(d)))
        if (!strcasecmp(e->d_name, "roms")) { snprintf(bases[nb++], PATH_LEN, "%s/%s", root, e->d_name); break; }
    closedir(d);
    int k = 0;
    for (int b = 0; b < nb; b++) {
        if (!(d = opendir(bases[b]))) continue;
        while ((e = readdir(d))) {
            if (e->d_name[0] == '.') continue;
            char key[80];
            snprintf(key, sizeof key, " %s ", e->d_name);
            str_lower(key);
            if (!strstr(s->aliases, key)) continue;
            if (k++ == which) { snprintf(out, n, "%s/%s", bases[b], e->d_name); closedir(d); return 1; }
        }
        closedir(d);
    }
    return 0;
}

/* is root a mounted card (and not just the empty mount point)? */
static int root_mounted(const char *root) {
    struct stat a, b;
    char parent[PATH_LEN + 4];
    snprintf(parent, sizeof parent, "%s/..", root);
    return stat(root, &a) == 0 && stat(parent, &b) == 0 && a.st_dev != b.st_dev;
}

/* folders next to games that hold pictures, not games */
static int media_dir(const char *n) {
    static const char *skip[] = {"images", "videos", "manuals", "media", "downloaded_images", "boxart", "snap",
                                 "titles", "covers", "marquees", "wheel", "screenshots", "PortMaster", NULL};
    for (int i = 0; skip[i]; i++) if (!strcasecmp(n, skip[i])) return 1;
    return 0;
}

/* games in dir, and in one level of folders below it (a PlayStation game in a
   folder of its own, "Final Fantasy VII/... (Disc 1).cue"). Scripts (Ports) stay
   at the top: their folders hold the game's own files. */
static int scan_dir(const System *s, const char *dir, int depth, Rom *out, int n, int max) {
    DIR *d = opendir(dir);
    if (!d) return n;
    struct dirent *e;
    int scripts = strstr(s->exts, " sh ") != NULL;
    while ((e = readdir(d)) && n < max) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_LEN];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (ext_ok(s, e->d_name)) {
            snprintf(out[n].path, sizeof out[n].path, "%s", p);
            make_label(e->d_name, out[n].label, sizeof out[n].label);
            out[n].sys = (short)(s - G.systems);
            out[n].fav = 0;
            out[n].players = 0;
            n++;
        } else if (depth == 0 && !scripts && !media_dir(e->d_name)) {
            struct stat st;
            if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) n = scan_dir(s, p, 1, out, n, max);
        }
    }
    closedir(d);
    return n;
}

/* "a/./b" -> "a/b", "a/x/../b" -> "a/b" */
static void path_tidy(char *p) {
    char *q;
    while ((q = strstr(p, "/./"))) memmove(q, q + 2, strlen(q + 2) + 1);
    while ((q = strstr(p, "/../")) && q > p) {
        char *r = q - 1;
        while (r > p && *r != '/') r--;
        memmove(r, q + 3, strlen(q + 3) + 1);
    }
}

static int cmp_str(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

static int ext_is(const char *path, const char *ext) {
    const char *dot = strrchr(path, '.');
    return dot && !strcasecmp(dot + 1, ext);
}

/* multi-disc games: the discs an .m3u playlist lists are hidden, only the
   playlist shows; two playlists with the same name (Knulli keeps one beside the
   folder and one in it) show once. Returns the new count. */
static int fold_discs(Rom *r, int n) {
    char **hide = NULL;
    int nh = 0, cap = 0;
    for (int i = 0; i < n; i++) {
        if (!ext_is(r[i].path, "m3u")) continue;
        FILE *f = fopen(r[i].path, "r");
        if (!f) continue;
        char line[PATH_LEN], dir[PATH_LEN];
        snprintf(dir, sizeof dir, "%s", r[i].path);
        char *sl = strrchr(dir, '/');
        if (sl) *sl = 0;
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            trim(line);
            if (!line[0] || line[0] == '#') continue;
            if (nh == cap) { cap = cap ? cap * 2 : 64; hide = realloc(hide, (size_t)cap * sizeof *hide); }
            char full[PATH_LEN * 2];
            if (line[0] == '/') snprintf(full, sizeof full, "%s", line);
            else snprintf(full, sizeof full, "%s/%s", dir, line);
            path_tidy(full);
            hide[nh++] = strdup(full);
        }
        fclose(f);
    }
    if (nh) qsort(hide, (size_t)nh, sizeof *hide, cmp_str);
    int m = 0;
    for (int i = 0; i < n; i++) {
        char t[PATH_LEN];
        snprintf(t, sizeof t, "%s", r[i].path);
        path_tidy(t);
        const char *k = t;
        if (nh && bsearch(&k, hide, (size_t)nh, sizeof *hide, cmp_str)) continue;
        int dup = 0;
        if (ext_is(r[i].path, "m3u"))
            for (int j = 0; j < m && !dup; j++)
                dup = r[j].sys == r[i].sys && ext_is(r[j].path, "m3u") && !strcasecmp(r[j].label, r[i].label);
        if (dup) continue;
        if (m != i) r[m] = r[i];
        m++;
    }
    for (int i = 0; i < nh; i++) free(hide[i]);
    free(hide);
    return m;
}

/* Scan one system's folders on every card; if out==NULL only count. */
static int scan_system(const System *s, Rom *out, int max) {
    static Rom *count_buf;
    if (!out) {
        if (!count_buf) count_buf = calloc(MAX_ROMS, sizeof(Rom));
        if (!count_buf) return 0;
        out = count_buf;
        max = MAX_ROMS;
    }
    int n = 0;
    for (int r = -1; r < G.nroots; r++) {
        const char *root = r < 0 ? G.roms_dir : G.roots[r];
        char dir[PATH_LEN];
        if (r >= 0 && !root_mounted(root)) continue;
        for (int w = 0; system_dir_n(root, s, w, dir, sizeof dir); w++) n = scan_dir(s, dir, 0, out, n, max);
    }
    n = fold_discs(out, n);
    if (out != count_buf) {
        for (int i = 0; i < n; i++) out[i].fav = (signed char)is_fav(out[i].path);
        qsort(out, (size_t)n, sizeof *out, cmp_rom_fav);
    }
    return n;
}

static void build_tiles(void);

static void refresh_systems(void) {
    G.nvis = 0;
    for (int i = 0; i < G.nsys; i++) {
        G.systems[i].rom_count = scan_system(&G.systems[i], NULL, MAX_ROMS);
        if (G.systems[i].rom_count > 0) G.vis[G.nvis++] = i;
    }
    G.coll_dirty = 1;
    build_tiles();
}

static int find_system(const char *id) {
    for (int i = 0; i < G.nsys; i++) if (!strcmp(G.systems[i].id, id)) return i;
    return -1;
}

/* ---------- recent list ---------- */
static void recent_path(char *buf, size_t n) { snprintf(buf, n, "%s/ember/recent.txt", G.data_dir); }

static void load_recent(void) {
    char p[PATH_LEN]; recent_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    G.nrecent = 0;
    if (!f) return;
    char line[PATH_LEN + 64];
    while (fgets(line, sizeof line, f) && G.nrecent < MAX_RECENT) {
        trim(line);
        char *tab = strchr(line, '\t');
        if (!tab) continue;
        *tab = 0;
        if (!file_exists(tab + 1)) continue;
        Recent *r = &G.recent[G.nrecent++];
        snprintf(r->sys, sizeof r->sys, "%s", line);
        snprintf(r->path, sizeof r->path, "%s", tab + 1);
    }
    fclose(f);
}

static void save_recent(void) {
    char p[PATH_LEN], dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    mkdir(G.data_dir, 0755);
    mkdir(dir, 0755);
    recent_path(p, sizeof p);
    FILE *f = fopen(p, "w");
    if (!f) return;
    for (int i = 0; i < G.nrecent; i++) fprintf(f, "%s\t%s\n", G.recent[i].sys, G.recent[i].path);
    fclose(f);
}

static void push_recent(const char *sys, const char *path) {
    int j = 0;
    Recent keep[MAX_RECENT];
    snprintf(keep[0].sys, sizeof keep[0].sys, "%s", sys);
    snprintf(keep[0].path, sizeof keep[0].path, "%s", path);
    j = 1;
    for (int i = 0; i < G.nrecent && j < MAX_RECENT; i++)
        if (strcmp(G.recent[i].path, path)) keep[j++] = G.recent[i];
    memcpy(G.recent, keep, sizeof(Recent) * (size_t)j);
    G.nrecent = j;
    save_recent();
}

/* ---------- per-game settings and favourites ---------- */
static void gopt_path(char *buf, size_t n) { snprintf(buf, n, "%s/ember/games.txt", G.data_dir); }

static void gopt_load(void) {
    for (int i = 0; i < G.ngopts; i++) free(G.gopts[i].path);
    free(G.gopts);
    G.gopts = NULL;
    G.ngopts = 0;
    char p[PATH_LEN];
    gopt_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (!f) return;
    char line[PATH_LEN + 128];
    int cap = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *k = strchr(line, '\t');
        if (!k) continue;
        *k++ = 0;
        char *v = strchr(k, '\t');
        if (!v) continue;
        *v++ = 0;
        if (G.ngopts == cap) {
            cap = cap ? cap * 2 : 64;
            G.gopts = realloc(G.gopts, sizeof(GOpt) * (size_t)cap);
        }
        GOpt *o = &G.gopts[G.ngopts++];
        o->path = strdup(line);
        snprintf(o->key, sizeof o->key, "%s", k);
        snprintf(o->val, sizeof o->val, "%s", v);
    }
    fclose(f);
}

static void gopt_save(void) {
    char p[PATH_LEN], tmp[PATH_LEN + 8], dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    mkdir(G.data_dir, 0755);
    mkdir(dir, 0755);
    gopt_path(p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    for (int i = 0; i < G.ngopts; i++) fprintf(f, "%s\t%s\t%s\n", G.gopts[i].path, G.gopts[i].key, G.gopts[i].val);
    if (fclose(f) == 0) rename(tmp, p);
}

static const char *gopt_get(const char *path, const char *key) {
    for (int i = 0; i < G.ngopts; i++)
        if (!strcmp(G.gopts[i].key, key) && !strcmp(G.gopts[i].path, path)) return G.gopts[i].val;
    return NULL;
}

static int gopt_int(const char *path, const char *key, int def) {
    const char *v = gopt_get(path, key);
    return v ? atoi(v) : def;
}

/* val NULL removes the setting */
static void gopt_set(const char *path, const char *key, const char *val) {
    for (int i = 0; i < G.ngopts; i++)
        if (!strcmp(G.gopts[i].key, key) && !strcmp(G.gopts[i].path, path)) {
            if (val) snprintf(G.gopts[i].val, sizeof G.gopts[i].val, "%s", val);
            else { free(G.gopts[i].path); G.gopts[i] = G.gopts[--G.ngopts]; }
            gopt_save();
            return;
        }
    if (!val) return;
    G.gopts = realloc(G.gopts, sizeof(GOpt) * (size_t)(G.ngopts + 1));
    GOpt *o = &G.gopts[G.ngopts++];
    o->path = strdup(path);
    snprintf(o->key, sizeof o->key, "%s", key);
    snprintf(o->val, sizeof o->val, "%s", val);
    gopt_save();
}

static int is_fav(const char *path) { return gopt_get(path, "fav") != NULL; }

/* ---------- how many players a game supports ---------- */
/* "Super Bomberman 2 (USA).zip" -> "superbomberman2" (same as ember-players) */
static void players_key(const char *file, char *out, size_t n) {
    const char *base = strrchr(file, '/');
    base = base ? base + 1 : file;
    const char *q = base;
    while (isdigit((unsigned char)*q)) q++;
    if (q - base == 4 && !strncmp(q, " - ", 3)) base = q + 3;     /* numbered sets */
    const char *dot = strrchr(base, '.');
    size_t len = dot && dot > base ? (size_t)(dot - base) : strlen(base);
    size_t j = 0;
    for (size_t i = 0; i < len && j + 1 < n; i++) {
        unsigned char c = (unsigned char)base[i];
        if (c == '(' || c == '[') break;
        if (isalnum(c)) out[j++] = (char)tolower(c);
    }
    out[j] = 0;
}

static int pent_cmp(const void *a, const void *b) {
    const struct PEnt *x = a, *y = b;
    int c = strcmp(x->key, y->key);
    return c ? c : x->seq - y->seq;
}

static void ptab_load(int sys) {
    PTab *t = &G.ptab[sys];
    free(t->e);
    t->e = NULL;
    t->n = 0;
    t->loaded = 1;
    int cap = 0;
    /* the gamelist (scraped by Knulli etc.) beats the database: read it last
       and keep the last entry for each key */
    const char *kinds[2] = {"db", "gl"};
    for (int k = 0; k < 2; k++) {
        char p[PATH_LEN + 64];
        snprintf(p, sizeof p, "%s/players/%s.%s.tsv", G.data_dir, G.systems[sys].id, kinds[k]);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        char line[256];
        while (fgets(line, sizeof line, f)) {
            char *tab = strchr(line, '\t');
            if (!tab) continue;
            *tab = 0;
            int v = atoi(tab + 1);
            if (v <= 0 || !line[0]) continue;
            if (t->n == cap) { cap = cap ? cap * 2 : 512; t->e = realloc(t->e, sizeof *t->e * (size_t)cap); }
            snprintf(t->e[t->n].key, sizeof t->e[t->n].key, "%s", line);
            t->e[t->n].n = (signed char)(v > 99 ? 99 : v);
            t->e[t->n].seq = t->n;
            t->n++;
        }
        fclose(f);
    }
    qsort(t->e, (size_t)t->n, sizeof *t->e, pent_cmp);
}

/* players from the user's own setting, else the lists; 0 = unknown */
static int game_players(int sys, const char *path) {
    int o = gopt_int(path, "players", 0);
    if (o > 0) return o;
    if (sys < 0 || sys >= G.nsys) return 0;
    PTab *t = &G.ptab[sys];
    if (!t->loaded) ptab_load(sys);
    if (!t->n) return 0;
    char key[56];
    players_key(path, key, sizeof key);
    if (!key[0]) return 0;
    int lo = 0, hi = t->n - 1, found = -1;
    while (lo <= hi) {                          /* last entry with this key */
        int mid = (lo + hi) / 2, c = strcmp(t->e[mid].key, key);
        if (c == 0) { found = mid; lo = mid + 1; }
        else if (c < 0) lo = mid + 1;
        else hi = mid - 1;
    }
    return found >= 0 ? t->e[found].n : 0;
}

/* forget cached player lists when ember-players has written new ones */
static void players_check(void) {
    char p[PATH_LEN + 32];
    struct stat st;
    snprintf(p, sizeof p, "%s/players/.updated", G.data_dir);
    time_t m = stat(p, &st) == 0 ? st.st_mtime : 0;
    if (m == G.players_mtime) return;
    G.players_mtime = m;
    for (int i = 0; i < G.nsys; i++) G.ptab[i].loaded = 0;
    G.coll_dirty = 1;
}

/* ---------- home tiles and collections ---------- */
static int pref_int(const char *name, int def);
static const char *HOME_PREF[4] = {"ember/home_fav", "ember/home_recent", "ember/home_multi", "ember/home_party"};
static const char *HOME_NAME[4] = {"Favorites", "Recent", "2 Players", "3-4 Players"};

static void home_flags_load(void) {
    for (int i = 0; i < 4; i++) G.home_flags[i] = pref_int(HOME_PREF[i], 1) != 0;
}

static void build_tiles(void) {
    Tile prev = G.ntiles && G.home_sel < G.ntiles ? G.tiles[G.home_sel] : (Tile){T_SYS, -1};
    G.ntiles = 0;
    if (G.home_flags[0]) G.tiles[G.ntiles++] = (Tile){T_FAV, -1};
    if (G.home_flags[1]) G.tiles[G.ntiles++] = (Tile){T_RECENT, -1};
    for (int i = 0; i < G.nvis; i++) G.tiles[G.ntiles++] = (Tile){T_SYS, G.vis[i]};
    if (G.home_flags[2]) G.tiles[G.ntiles++] = (Tile){T_MULTI, -1};
    if (G.home_flags[3]) G.tiles[G.ntiles++] = (Tile){T_PARTY, -1};
    G.tiles[G.ntiles++] = (Tile){T_SETTINGS, -1};
    /* stay on the same tile if it is still there */
    for (int i = 0; i < G.ntiles; i++)
        if (G.tiles[i].kind == prev.kind && G.tiles[i].sys == prev.sys) { G.home_sel = i; return; }
    if (G.home_sel >= G.ntiles) G.home_sel = G.ntiles - 1;
    if (G.home_sel < 0) G.home_sel = 0;
}

static const char *sys_name(int sys) { return sys >= 0 && sys < G.nsys ? G.systems[sys].name : "?"; }

/* games for a collection tile; out NULL only counts */
static int coll_build(enum TileKind kind, Rom *out, int max) {
    int n = 0;
    if (kind == T_FAV) {
        for (int i = 0; i < G.ngopts && n < max; i++) {
            if (strcmp(G.gopts[i].key, "fav")) continue;
            int sys = find_system(G.gopts[i].val);
            if (sys < 0 || !file_exists(G.gopts[i].path)) continue;
            if (out) {
                Rom *r = &out[n];
                snprintf(r->path, sizeof r->path, "%s", G.gopts[i].path);
                const char *b = strrchr(r->path, '/');
                make_label(b ? b + 1 : r->path, r->label, sizeof r->label);
                r->sys = (short)sys;
                r->fav = 1;
                r->players = 0;
            }
            n++;
        }
    } else {
        int min = kind == T_PARTY ? 3 : 2;
        if (!G.scratch) G.scratch = calloc(MAX_ROMS, sizeof(Rom));
        for (int v = 0; v < G.nvis && n < max; v++) {
            int got = scan_system(&G.systems[G.vis[v]], G.scratch, MAX_ROMS);
            for (int i = 0; i < got && n < max; i++) {
                int pl = game_players(G.vis[v], G.scratch[i].path);
                if (pl < min) continue;
                if (out) { out[n] = G.scratch[i]; out[n].players = (signed char)pl; }
                n++;
            }
        }
    }
    if (out) qsort(out, (size_t)n, sizeof *out, cmp_rom);
    return n;
}

static void coll_counts(void) {
    if (!G.coll_dirty) return;
    G.coll_dirty = 0;
    G.coll_count[T_FAV] = coll_build(T_FAV, NULL, MAX_ROMS);
    G.coll_count[T_MULTI] = G.home_flags[2] || G.home_flags[3] ? coll_build(T_MULTI, NULL, MAX_ROMS) : 0;
    G.coll_count[T_PARTY] = G.home_flags[3] ? coll_build(T_PARTY, NULL, MAX_ROMS) : 0;
}

/* ---------- content checksum (matches what RetroArch's netplay lobby shows) ---------- */
static unsigned long crc32_buf(unsigned long crc, const unsigned char *b, size_t n) {
    static unsigned long table[256];
    if (!table[1])
        for (unsigned long i = 0; i < 256; i++) {
            unsigned long c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320UL ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
    crc ^= 0xFFFFFFFFUL;
    while (n--) crc = table[(crc ^ *b++) & 0xFF] ^ (crc >> 8);
    return crc ^ 0xFFFFFFFFUL;
}

/* zip: the first file's CRC from its header; other files are read whole
   (skipped above 64 MB: disc images are matched by name instead) */
static unsigned long content_crc(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned char h[30];
    unsigned long crc = 0;
    if (fread(h, 1, sizeof h, f) == sizeof h && h[0] == 'P' && h[1] == 'K' && h[2] == 3 && h[3] == 4) {
        crc = (unsigned long)h[14] | (unsigned long)h[15] << 8 | (unsigned long)h[16] << 16 | (unsigned long)h[17] << 24;
    } else {
        struct stat st;
        if (fstat(fileno(f), &st) == 0 && st.st_size <= 64L * 1024 * 1024) {
            rewind(f);
            unsigned char buf[65536];
            size_t r;
            while ((r = fread(buf, 1, sizeof buf, f)) > 0) crc = crc32_buf(crc, buf, r);
        }
    }
    fclose(f);
    return crc;
}

/* ---------- hardware helpers (sysfs) ---------- */
static int read_int_file(const char *path, int def) {
    FILE *f = fopen(path, "r");
    if (!f) return def;
    int v = def;
    if (fscanf(f, "%d", &v) != 1) v = def;
    fclose(f);
    return v;
}

static int write_int_file(const char *path, int v) {
    FILE *f = fopen(path, "w");
    if (!f) return -1;
    fprintf(f, "%d", v);
    fclose(f);
    return 0;
}

static int first_glob(const char *pattern, char *out, size_t n) {
    glob_t g;
    int ok = 0;
    if (glob(pattern, 0, NULL, &g) == 0 && g.gl_pathc > 0) {
        snprintf(out, n, "%s", g.gl_pathv[0]);
        ok = 1;
    }
    globfree(&g);
    return ok;
}

static int battery_percent(int *charging) {
    char dir[PATH_LEN], p[PATH_LEN + 32];
    glob_t g;
    int pct = -1;
    *charging = 0;
    if (glob("/sys/class/power_supply/*", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            snprintf(dir, sizeof dir, "%s", g.gl_pathv[i]);
            snprintf(p, sizeof p, "%s/capacity", dir);
            int c = read_int_file(p, -1);
            if (c >= 0) {
                pct = c;
                snprintf(p, sizeof p, "%s/status", dir);
                FILE *f = fopen(p, "r");
                if (f) {
                    char st[32] = {0};
                    if (fgets(st, sizeof st, f)) *charging = !strncmp(st, "Charging", 8);
                    fclose(f);
                }
                break;
            }
        }
    }
    globfree(&g);
    return pct;
}

/* a charger is connected (also true while charging is paused) */
static int battery_plugged(void) {
    return read_int_file(env_or("EMBER_USB_ONLINE", "/sys/class/power_supply/axp20x-usb/online"), 0) == 1;
}

/* Brightness: the user-facing 1-100% is mapped on a curve (pct^2) so every
   step looks about as big as the last; PWM brightness is linear in light. */
static int backlight(char *dir, size_t n, int *max) {
    if (!first_glob("/sys/class/backlight/*", dir, n)) return 0;
    char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/max_brightness", dir);
    *max = read_int_file(p, 0);
    return *max > 0;
}

static int brightness_get(void) { return G.bright; }

static void brightness_set(int pct) {
    char dir[PATH_LEN], p[PATH_LEN + 32];
    int max;
    if (pct < 1) pct = 1;
    if (pct > 100) pct = 100;
    G.bright = pct;
    if (!backlight(dir, sizeof dir, &max)) return;
    int raw = (int)((long)max * pct * pct / 10000);
    if (raw < 1) raw = 1;
    snprintf(p, sizeof p, "%s/brightness", dir);
    write_int_file(p, raw);
    snprintf(p, sizeof p, "%s/brightness", G.data_dir);       /* restored at boot */
    write_int_file(p, raw);
    snprintf(p, sizeof p, "%s/brightness_pct", G.data_dir);
    write_int_file(p, pct);
}

static void brightness_load(void) {
    char dir[PATH_LEN], p[PATH_LEN + 32];
    int max;
    snprintf(p, sizeof p, "%s/brightness_pct", G.data_dir);
    G.bright = read_int_file(p, -1);
    if (G.bright >= 1 && G.bright <= 100) return;
    G.bright = -1;
    if (!backlight(dir, sizeof dir, &max)) return;
    snprintf(p, sizeof p, "%s/brightness", dir);
    int raw = read_int_file(p, max);
    G.bright = (int)(SDL_sqrt((double)raw * 10000.0 / max) + 0.5);
    if (G.bright < 1) G.bright = 1;
}

/* Volume: ember-volume owns the mixer; the level lives in DATA/volume, which
   ember-hwd also updates when the side buttons are pressed. */
static int volume_read(void) {
    char p[PATH_LEN + 16];
    snprintf(p, sizeof p, "%s/volume", G.data_dir);
    int v = read_int_file(p, -1);
    return v >= 0 && v <= 100 ? v : 60;
}

static int volume_get(void) { return G.volume; }

static void volume_spawn(int v) {
    char arg[16];
    snprintf(arg, sizeof arg, "%d", v);
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execlp("ember-volume", "ember-volume", "set", arg, (char *)NULL);
        _exit(127);
    }
    G.vol_pid = pid > 0 ? pid : 0;
}

static void volume_set(int pct) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    G.volume = pct;
    /* one mixer update at a time; a held button only applies the latest level */
    if (G.vol_pid > 0) G.vol_pending = pct;
    else { G.vol_pending = -1; volume_spawn(pct); }
}

static void volume_reap(void) {
    if (G.vol_pid > 0 && waitpid(G.vol_pid, NULL, WNOHANG) == G.vol_pid) {
        G.vol_pid = 0;
        if (G.vol_pending >= 0) { int v = G.vol_pending; G.vol_pending = -1; volume_spawn(v); }
    }
}

/* ---------- input ---------- */
static void open_pads(void) {
#ifdef __linux__
    for (int i = 0; i < G.npads; i++) close(G.pads[i]);
    G.npads = 0;
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) return;
    for (size_t i = 0; i < g.gl_pathc && G.npads < MAX_PADS; i++) {
        int fd = open(g.gl_pathv[i], O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long keys[(KEY_MAX + 1) / (8 * sizeof(unsigned long)) + 1];
        memset(keys, 0, sizeof keys);
        ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys);
#define HAS(k) (keys[(k) / (8 * sizeof(unsigned long))] & (1UL << ((k) % (8 * sizeof(unsigned long)))))
        /* gamepads and joysticks only: keyboards come through SDL, and the
           power/volume keys belong to ember-hwd */
        if (HAS(BTN_SOUTH) || HAS(BTN_GAMEPAD) || HAS(BTN_JOYSTICK) || HAS(BTN_TRIGGER)) {
            int k = G.npads++;
            G.pads[k] = fd;
            struct input_absinfo ai;
            G.absx[k].min = G.absx[k].max = G.absy[k].min = G.absy[k].max = 0;
            if (ioctl(fd, EVIOCGABS(ABS_X), &ai) == 0) { G.absx[k].min = ai.minimum; G.absx[k].max = ai.maximum; }
            if (ioctl(fd, EVIOCGABS(ABS_Y), &ai) == 0) { G.absy[k].min = ai.minimum; G.absy[k].max = ai.maximum; }
            G.stick_x[k] = G.stick_y[k] = 0;
        } else {
            close(fd);
        }
#undef HAS
    }
    globfree(&g);
#endif
}

static void close_pads(void) {
    for (int i = 0; i < G.npads; i++) close(G.pads[i]);
    G.npads = 0;
}

static enum Action key_action(SDL_Keycode k) {
    switch (k) {
    case SDLK_UP: return A_UP;
    case SDLK_DOWN: return A_DOWN;
    case SDLK_LEFT: return A_LEFT;
    case SDLK_RIGHT: return A_RIGHT;
    case SDLK_RETURN: case SDLK_z: case SDLK_SPACE: return A_OK;
    case SDLK_ESCAPE: case SDLK_x: case SDLK_BACKSPACE: return A_BACK;
    case SDLK_TAB: case SDLK_m: return A_MENU;
    case SDLK_PAGEUP: case SDLK_q: return A_PGUP;
    case SDLK_PAGEDOWN: case SDLK_w: return A_PGDN;
    case SDLK_c: return A_X;
    case SDLK_v: return A_Y;
    default: return A_NONE;
    }
}

#ifdef __linux__
static enum Action evdev_action(int code) {
    switch (code) {
    case BTN_DPAD_UP: return A_UP;
    case BTN_DPAD_DOWN: return A_DOWN;
    case BTN_DPAD_LEFT: return A_LEFT;
    case BTN_DPAD_RIGHT: return A_RIGHT;
    case BTN_EAST: return A_OK;        /* RG34XX "A" (right face button) */
    case BTN_SOUTH: return A_BACK;     /* RG34XX "B" (bottom face button) */
    case BTN_START: case BTN_MODE: return A_MENU;
    case BTN_TL: return A_PGUP;
    case BTN_TR: return A_PGDN;
    case BTN_NORTH: return A_X;        /* RG34XX "X" (top) */
    case BTN_WEST: return A_Y;         /* RG34XX "Y" (left) */
    case BTN_SELECT: return A_CANCEL;
    /* generic USB/Bluetooth joysticks number their buttons instead */
    case BTN_TRIGGER: return A_Y;
    case BTN_THUMB: return A_OK;
    case BTN_THUMB2: return A_BACK;
    case BTN_TOP: return A_X;
    case BTN_BASE3: return A_CANCEL;
    case BTN_BASE4: return A_MENU;
    case BTN_TOP2: return A_PGUP;
    case BTN_PINKIE: return A_PGDN;
    default: return A_NONE;
    }
}
#endif

static int is_dir(enum Action a) { return a >= A_UP && a <= A_RIGHT; }

static void hold(enum Action a) {
    G.held = a;
    G.held_since = G.repeat_at = SDL_GetTicks();
    G.repeat_at += 350;
}

/* Returns one action per call; repeats held directions, faster the longer
   they are held (so sliders sweep 1% at a time but still cross quickly). */
static enum Action poll_pads(void) {
#ifdef __linux__
    struct input_event ev;
    for (int i = 0; i < G.npads; i++) {
        while (read(G.pads[i], &ev, sizeof ev) == (ssize_t)sizeof ev) {
            if (ev.type == EV_ABS && (ev.code == ABS_HAT0X || ev.code == ABS_HAT0Y)) {
                enum Action a = A_NONE;
                if (ev.code == ABS_HAT0Y) a = ev.value < 0 ? A_UP : ev.value > 0 ? A_DOWN : A_NONE;
                else a = ev.value < 0 ? A_LEFT : ev.value > 0 ? A_RIGHT : A_NONE;
                if (a) { hold(a); return a; }
                G.held = A_NONE;
                continue;
            }
            if (ev.type == EV_ABS && (ev.code == ABS_X || ev.code == ABS_Y)) {
                /* analog stick as a d-pad, with a wide dead zone */
                int mn = ev.code == ABS_X ? G.absx[i].min : G.absy[i].min;
                int mx = ev.code == ABS_X ? G.absx[i].max : G.absy[i].max;
                if (mx - mn < 8) continue;
                int c = (mn + mx) / 2, half = (mx - mn) / 2;
                int dir = ev.value < c - half / 2 ? -1 : ev.value > c + half / 2 ? 1 : 0;
                int *cur = ev.code == ABS_X ? &G.stick_x[i] : &G.stick_y[i];
                if (dir == *cur) continue;
                *cur = dir;
                enum Action a = ev.code == ABS_X ? (dir < 0 ? A_LEFT : dir > 0 ? A_RIGHT : A_NONE)
                                                 : (dir < 0 ? A_UP : dir > 0 ? A_DOWN : A_NONE);
                if (a) { hold(a); return a; }
                G.held = A_NONE;
                continue;
            }
            if (ev.type != EV_KEY) continue;
            enum Action a = evdev_action(ev.code);
            if (!a) continue;
            if (ev.value == 1) {
                if (is_dir(a)) hold(a);
                return a;
            } else if (ev.value == 0 && a == G.held) {
                G.held = A_NONE;
            }
        }
    }
#endif
    if (G.held && SDL_GetTicks() >= G.repeat_at) {
        Uint32 t = SDL_GetTicks() - G.held_since;
        G.repeat_at = SDL_GetTicks() + (t > 2000 ? 20 : t > 1000 ? 40 : 80);
        return G.held;
    }
    return A_NONE;
}

/* ---------- text rendering with a tiny cache ---------- */
#define TCACHE 192
typedef struct {
    TTF_Font *font;
    Col col;
    char text[160];
    SDL_Texture *tex;
    int w, h;
    Uint32 used;
} TEntry;
static TEntry tcache[TCACHE];

static void tcache_clear(void) {
    for (int i = 0; i < TCACHE; i++) {
        if (tcache[i].tex) SDL_DestroyTexture(tcache[i].tex);
        memset(&tcache[i], 0, sizeof tcache[i]);
    }
}

static TEntry *text_tex(TTF_Font *font, const char *s, Col c) {
    if (!s || !*s) return NULL;
    int lru = 0;
    for (int i = 0; i < TCACHE; i++) {
        TEntry *e = &tcache[i];
        if (e->tex && e->font == font && !memcmp(&e->col, &c, sizeof c) && !strncmp(e->text, s, sizeof e->text - 1)) {
            e->used = SDL_GetTicks();
            return e;
        }
        if (tcache[i].used < tcache[lru].used) lru = i;
    }
    TEntry *e = &tcache[lru];
    if (e->tex) SDL_DestroyTexture(e->tex);
    memset(e, 0, sizeof *e);
    SDL_Color sc = {c.r, c.g, c.b, c.a};
    SDL_Surface *surf = TTF_RenderUTF8_Blended(font, s, sc);
    if (!surf) return NULL;
    e->tex = SDL_CreateTextureFromSurface(G.ren, surf);
    e->w = surf->w;
    e->h = surf->h;
    SDL_FreeSurface(surf);
    e->font = font;
    e->col = c;
    snprintf(e->text, sizeof e->text, "%s", s);
    e->used = SDL_GetTicks();
    return e;
}

/* align: 0 left, 1 center, 2 right. maxw clips (0 = no clip). */
static int draw_text(TTF_Font *font, const char *s, int x, int y, Col c, int align, int maxw) {
    TEntry *e = text_tex(font, s, c);
    if (!e) return 0;
    int w = e->w;
    SDL_Rect src = {0, 0, e->w, e->h};
    if (maxw > 0 && w > maxw) { w = maxw; src.w = maxw; }
    if (align == 1) x -= w / 2;
    else if (align == 2) x -= w;
    SDL_Rect dst = {x, y, w, e->h};
    SDL_RenderCopy(G.ren, e->tex, &src, &dst);
    return w;
}

static void fill(int x, int y, int w, int h, Col c) {
    SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, c.a);
    SDL_Rect r = {x, y, w, h};
    SDL_RenderFillRect(G.ren, &r);
}

/* Rounded rectangle via scanlines (cheap, no extra libs). */
static void fill_round(int x, int y, int w, int h, int rad, Col c) {
    SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, c.a);
    if (rad * 2 > h) rad = h / 2;
    for (int i = 0; i < h; i++) {
        int inset = 0;
        int dy = i < rad ? rad - i : (i >= h - rad ? i - (h - rad - 1) : 0);
        if (dy > 0) {
            double dx = rad - SDL_sqrt((double)(rad * rad - dy * dy));
            inset = (int)(dx + 0.5);
        }
        SDL_RenderDrawLine(G.ren, x + inset, y + i, x + w - 1 - inset, y + i);
    }
}

/* ---------- time zone (saved in DATA/ember/timezone, applied via TZ) ---------- */
static const char *TZONES[] = {
    "Etc/UTC", "Pacific/Honolulu", "America/Anchorage", "America/Los_Angeles",
    "America/Denver", "America/Phoenix", "America/Chicago", "America/Mexico_City",
    "America/New_York", "America/Toronto", "America/Bogota", "America/Halifax",
    "America/Santiago", "America/Sao_Paulo", "America/Argentina/Buenos_Aires",
    "Atlantic/Azores", "Europe/London", "Europe/Lisbon", "Europe/Paris",
    "Europe/Berlin", "Europe/Madrid", "Europe/Rome", "Africa/Lagos",
    "Africa/Cairo", "Africa/Johannesburg", "Europe/Athens", "Europe/Helsinki",
    "Europe/Istanbul", "Europe/Moscow", "Africa/Nairobi", "Asia/Dubai",
    "Asia/Karachi", "Asia/Kolkata", "Asia/Dhaka", "Asia/Bangkok",
    "Asia/Jakarta", "Asia/Manila", "Asia/Singapore", "Asia/Hong_Kong",
    "Asia/Shanghai", "Asia/Taipei", "Australia/Perth", "Asia/Seoul",
    "Asia/Tokyo", "Australia/Adelaide", "Australia/Brisbane", "Australia/Sydney",
    "Pacific/Guam", "Pacific/Auckland",
};
#define NTZ ((int)(sizeof TZONES / sizeof TZONES[0]))
static int tz_sel;

static void tz_path(char *buf, size_t n) { snprintf(buf, n, "%s/ember/timezone", G.data_dir); }

static void tz_apply(void) {
    char v[96];
    snprintf(v, sizeof v, ":%s", TZONES[tz_sel]);
    setenv("TZ", v, 1);             /* inherited by RetroArch and helpers */
    tzset();
}

static void tz_load(void) {
    char p[PATH_LEN], line[96] = "";
    tz_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    trim(line);
    tz_sel = 0;
    for (int i = 0; i < NTZ; i++) if (!strcmp(line, TZONES[i])) tz_sel = i;
    tz_apply();
}

static void tz_step(int d) {
    tz_sel = (tz_sel + NTZ + d) % NTZ;
    tz_apply();
    char p[PATH_LEN], dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    mkdir(G.data_dir, 0755);
    mkdir(dir, 0755);
    tz_path(p, sizeof p);
    FILE *f = fopen(p, "w");
    if (f) { fprintf(f, "%s\n", TZONES[tz_sel]); fclose(f); }
}

/* "Manila  UTC+8" (city from the zone name, offset as of now incl. DST) */
static void tz_label(char *buf, size_t n) {
    const char *city = strrchr(TZONES[tz_sel], '/');
    city = city ? city + 1 : TZONES[tz_sel];
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    long off = tm.tm_gmtoff / 60;
    char c[48];
    snprintf(c, sizeof c, "%s", tz_sel == 0 ? "UTC" : city);
    for (char *q = c; *q; q++) if (*q == '_') *q = ' ';
    if (tz_sel == 0) snprintf(buf, n, "UTC");
    else if (off % 60) snprintf(buf, n, "%s  UTC%c%ld:%02ld", c, off < 0 ? '-' : '+', labs(off) / 60, labs(off) % 60);
    else snprintf(buf, n, "%s  UTC%c%ld", c, off < 0 ? '-' : '+', labs(off) / 60);
}

/* ---------- drawing ---------- */
static void draw_header(const char *title) {
    fill(0, 0, SCREEN_W, 44, C_PANEL);
    fill(0, 44, SCREEN_W, 2, C_ACCENT);
    draw_text(G.f_med, title, 18, 9, C_TEXT, 0, 420);

    char buf[64];
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(buf, sizeof buf, "%H:%M", &tm);
    int x = SCREEN_W - 18;
    x -= draw_text(G.f_med, buf, x, 9, C_TEXT, 2, 0) + 18;

    int charging;
    int pct = battery_percent(&charging);
    if (pct >= 0) {
        snprintf(buf, sizeof buf, "%s%d%%", charging ? "+" : "", pct);
        Col bc = pct <= 15 && !charging ? (Col){255, 80, 80, 255} : C_DIM;
        draw_text(G.f_med, buf, x, 9, bc, 2, 0);
    }
}

static void draw_footer(const char *hints) {
    fill(0, SCREEN_H - 34, SCREEN_W, 34, C_PANEL);
    draw_text(G.f_small, hints, 18, SCREEN_H - 27, C_DIM, 0, SCREEN_W - 36);
}

static void draw_toast(void) {
    if (!G.toast[0] || SDL_GetTicks() > G.toast_until) return;
    TEntry *e = text_tex(G.f_med, G.toast, C_DARK);
    if (!e) return;
    int w = e->w + 40, h = e->h + 18;
    fill_round((SCREEN_W - w) / 2, SCREEN_H - 34 - h - 14, w, h, 12, C_ACCENT2);
    draw_text(G.f_med, G.toast, SCREEN_W / 2, SCREEN_H - 34 - h - 14 + 9, C_DARK, 1, 0);
}

/* ---------- theme files ----------
   A theme is a file in THEMES/ (the "themes" folder on the games card, or the
   built-in ones in /usr/share/ember/themes):
     <Name>.ini or <Name>/theme.ini   EmberOS theme:
         name = Midnight
         background = #101018     panel = #1c1c2a     text = #f0f0f0
         dim = #8a8aa0            accent = #ff5ca8    accent2 = #ffd166
         wallpaper = wall.png     (optional; wallpaper_dim = 0-100)
         font = font.ttf          (optional)
         icons = icons            (optional folder of <system>.png, e.g. psx.png)
     <Name>.cfg                       a RetroArch RGUI theme ("rgui_entry_normal_color = ..."),
                                      wallpaper included, as they come with RetroArch
   Paths are relative to the theme file. */
static int parse_col(const char *v, Col *c) {
    while (*v == ' ' || *v == '"') v++;
    unsigned long x;
    char *end;
    if (*v == '#') {
        x = strtoul(v + 1, &end, 16);
        if (end - (v + 1) != 6) return 0;
        *c = (Col){(Uint8)(x >> 16), (Uint8)(x >> 8), (Uint8)x, 255};
        return 1;
    }
    if (v[0] == '0' && (v[1] == 'x' || v[1] == 'X')) {    /* RetroArch: 0xAARRGGBB */
        x = strtoul(v + 2, &end, 16);
        if (end - (v + 2) < 6) return 0;
        *c = (Col){(Uint8)(x >> 16), (Uint8)(x >> 8), (Uint8)x, 255};
        return 1;
    }
    int r, g, b;
    if (sscanf(v, "%d , %d , %d", &r, &g, &b) == 3) { *c = (Col){(Uint8)r, (Uint8)g, (Uint8)b, 255}; return 1; }
    return 0;
}

static Col col_mix(Col a, Col b, int pct) {
    return (Col){(Uint8)(a.r + (b.r - a.r) * pct / 100), (Uint8)(a.g + (b.g - a.g) * pct / 100),
                 (Uint8)(a.b + (b.b - a.b) * pct / 100), 255};
}

static int col_lum(Col c) { return (c.r * 299 + c.g * 587 + c.b * 114) / 1000; }

/* "key = value" (quotes stripped); 0 at end of file */
static int kv_line(FILE *f, char *k, size_t kn, char *v, size_t vn) {
    char line[1200];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#' || line[0] == ';') continue;
        *eq = 0;
        trim(line);
        char *val = eq + 1;
        trim(val);
        size_t l = strlen(val);
        if (l >= 2 && val[0] == '"' && val[l - 1] == '"') { val[l - 1] = 0; val++; }
        snprintf(k, kn, "%s", line);
        str_lower(k);
        snprintf(v, vn, "%s", val);
        return 1;
    }
    return 0;
}

static void rel_path(char *out, size_t n, const char *dir, const char *p) {
    if (!p[0]) { out[0] = 0; return; }
    if (p[0] == '/') snprintf(out, n, "%s", p);
    else snprintf(out, n, "%s/%s", dir, p);
}

static int theme_find(const char *name) {
    for (int i = 0; i < NTHEMES; i++) if (!strcasecmp(THEMES[i].name, name)) return i;
    return -1;
}

static void theme_file(const char *path, const char *fallback_name, const char *from) {
    if (NTHEMES >= MAX_THEMES) return;
    FILE *f = fopen(path, "r");
    if (!f) return;
    char dir[PATH_LEN], k[64], v[1024];
    snprintf(dir, sizeof dir, "%s", path);
    char *sl = strrchr(dir, '/');
    if (sl) *sl = 0;
    Theme t;
    memset(&t, 0, sizeof t);
    /* start from Ember so a theme may set only some colours */
    const BuiltinTheme *e = &BUILTIN_THEMES[0];
    t.bg = e->bg; t.panel = e->panel; t.accent = e->accent; t.accent2 = e->accent2; t.text = e->text; t.dim = e->dim;
    t.wall_dim = 40;
    snprintf(t.name, sizeof t.name, "%s", fallback_name);
    int rgui = 0, have_panel = 0, have_dim = 0, colours = 0;
    Col border = t.panel;
    char wall[1024] = "", wall169[1024] = "";
    while (kv_line(f, k, sizeof k, v, sizeof v)) {
        Col c;
        if (!strncmp(k, "rgui_", 5)) rgui = 1;
        if (!strcmp(k, "name") && v[0]) snprintf(t.name, sizeof t.name, "%s", v);
        else if ((!strcmp(k, "background") || !strcmp(k, "bg") || !strcmp(k, "rgui_bg_dark_color")) && parse_col(v, &c)) { t.bg = c; colours++; }
        else if (!strcmp(k, "panel") && parse_col(v, &c)) { t.panel = c; have_panel = 1; }
        else if (!strcmp(k, "rgui_border_dark_color") && parse_col(v, &c)) border = c;
        else if ((!strcmp(k, "accent") || !strcmp(k, "rgui_entry_hover_color")) && parse_col(v, &c)) { t.accent = c; colours++; }
        else if ((!strcmp(k, "accent2") || !strcmp(k, "rgui_title_color")) && parse_col(v, &c)) t.accent2 = c;
        else if ((!strcmp(k, "text") || !strcmp(k, "rgui_entry_normal_color")) && parse_col(v, &c)) { t.text = c; colours++; }
        else if (!strcmp(k, "dim") && parse_col(v, &c)) { t.dim = c; have_dim = 1; }
        else if (!strcmp(k, "wallpaper") || !strcmp(k, "rgui_wallpaper")) snprintf(wall, sizeof wall, "%s", v);
        else if (!strcmp(k, "rgui_wallpaper_16_10")) snprintf(wall169, sizeof wall169, "%s", v);
        else if (!strcmp(k, "wallpaper_dim")) t.wall_dim = atoi(v) < 0 ? 0 : atoi(v) > 100 ? 100 : atoi(v);
        else if (!strcmp(k, "font")) rel_path(t.font, sizeof t.font, dir, v);
        else if (!strcmp(k, "icons")) rel_path(t.icons, sizeof t.icons, dir, v);
    }
    fclose(f);
    if (!colours) return;                      /* not a theme */
    if (!have_panel) t.panel = rgui ? col_mix(t.bg, border, 30) : col_mix(t.bg, t.text, 8);
    if (!have_dim) t.dim = col_mix(t.text, t.bg, 40);
    if (rgui) t.wall_dim = 25;
    /* 720x480 is closer to 16:10 than 4:3 */
    char wp[PATH_LEN];
    rel_path(wp, sizeof wp, dir, wall169);
    if (!wall169[0] || !file_exists(wp)) rel_path(wp, sizeof wp, dir, wall);
    if (wall[0] && file_exists(wp)) snprintf(t.wall, sizeof t.wall, "%s", wp);
    if (t.font[0] && !file_exists(t.font)) t.font[0] = 0;
    if (!t.icons[0]) {
        char d[PATH_LEN + 8];
        snprintf(d, sizeof d, "%s/icons", dir);
        struct stat st;
        if (strstr(path, "/theme.ini") && stat(d, &st) == 0 && S_ISDIR(st.st_mode)) snprintf(t.icons, sizeof t.icons, "%s", d);
    }
    snprintf(t.from, sizeof t.from, "%s", rgui ? "RetroArch" : from);
    if (rgui) snprintf(t.src, sizeof t.src, "%s", path);
    int same = theme_find(t.name);
    if (same >= NBUILTIN) THEMES[same] = t;    /* your own file replaces a built-in one of the same name */
    else if (same < 0) THEMES[NTHEMES++] = t;
}

static int cmp_theme(const void *a, const void *b) { return strcasecmp(((const Theme *)a)->name, ((const Theme *)b)->name); }

static void themes_scan(const char *root) {
    DIR *d = opendir(root);
    if (!d) return;
    struct dirent *e;
    int before = NTHEMES;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_LEN], name[256];
        snprintf(p, sizeof p, "%s/%s", root, e->d_name);
        snprintf(name, sizeof name, "%s", e->d_name);
        char *dot = strrchr(name, '.');
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            char ini[PATH_LEN + 16];
            snprintf(ini, sizeof ini, "%s/theme.ini", p);
            if (file_exists(ini)) theme_file(ini, name, "EmberOS");
            else themes_scan(p);                 /* e.g. a folder of RetroArch .cfg themes */
        } else if (dot && (!strcasecmp(dot, ".ini") || !strcasecmp(dot, ".cfg"))) {
            *dot = 0;
            theme_file(p, name, "EmberOS");
        }
    }
    closedir(d);
    if (NTHEMES > before + 1) qsort(&THEMES[before], (size_t)(NTHEMES - before), sizeof *THEMES, cmp_theme);
}

/* the theme list for the companion app: name<TAB>accent<TAB>background */
static void themes_publish(void) {
    FILE *f = fopen("/tmp/ember-themes.tsv.tmp", "w");
    if (!f) return;
    for (int i = 0; i < NTHEMES; i++)
        fprintf(f, "%s\t#%02x%02x%02x\t#%02x%02x%02x\t%s\n", THEMES[i].name, THEMES[i].accent.r, THEMES[i].accent.g,
                THEMES[i].accent.b, THEMES[i].bg.r, THEMES[i].bg.g, THEMES[i].bg.b, THEMES[i].from);
    fclose(f);
    rename("/tmp/ember-themes.tsv.tmp", "/tmp/ember-themes.tsv");
}

static void themes_load(void) {
    NTHEMES = 0;
    for (int i = 0; i < NBUILTIN; i++) {
        const BuiltinTheme *b = &BUILTIN_THEMES[i];
        Theme *t = &THEMES[NTHEMES++];
        memset(t, 0, sizeof *t);
        snprintf(t->name, sizeof t->name, "%s", b->name);
        t->bg = b->bg; t->panel = b->panel; t->accent = b->accent; t->accent2 = b->accent2; t->text = b->text; t->dim = b->dim;
    }
    themes_scan(G.theme_dir);
    char d[PATH_LEN];
    snprintf(d, sizeof d, "%s/themes", G.roms_dir);
    themes_scan(d);
    themes_publish();
}

static TTF_Font *open_font(int size);
static void tcache_clear(void);

static void icons_clear(void) {
    for (int i = 0; i < MAX_SYSTEMS + 8; i++) {
        if (G.icon[i]) SDL_DestroyTexture(G.icon[i]);
        G.icon[i] = NULL;
        G.icon_state[i] = 0;
    }
}

static void fonts_open(const char *path) {
    if (G.f_big && !strcmp(path, G.font_path)) return;
    char old[PATH_LEN];
    snprintf(old, sizeof old, "%s", G.font_path);
    snprintf(G.font_path, sizeof G.font_path, "%s", path);
    TTF_Font *b = open_font(72), *m = open_font(22), *sm = open_font(16);
    if (!b || !m || !sm) {                   /* a broken font file: keep what we had */
        if (b) TTF_CloseFont(b);
        if (m) TTF_CloseFont(m);
        if (sm) TTF_CloseFont(sm);
        snprintf(G.font_path, sizeof G.font_path, "%s", old);
        return;
    }
    tcache_clear();
    if (G.f_big) { TTF_CloseFont(G.f_big); TTF_CloseFont(G.f_med); TTF_CloseFont(G.f_small); }
    G.f_big = b; G.f_med = m; G.f_small = sm;
}

static void theme_apply(int i) {
    if (NTHEMES <= 0) themes_load();
    theme_sel = (i % NTHEMES + NTHEMES) % NTHEMES;
    const Theme *t = &THEMES[theme_sel];
    C_BG = t->bg; C_PANEL = t->panel; C_ACCENT = t->accent; C_ACCENT2 = t->accent2;
    C_TEXT = t->text; C_DIM = t->dim;
    /* text drawn on top of the accent colour */
    C_DARK = col_lum(t->accent) > 140 ? (Col){18, 16, 20, 255} : (Col){250, 248, 245, 255};
    C_ACCENT_DIM = (Col){(Uint8)(t->accent.r * 45 / 100), (Uint8)(t->accent.g * 45 / 100), (Uint8)(t->accent.b * 45 / 100), 255};
    fonts_open(t->font[0] ? t->font : G.base_font);
    if (!G.ren) return;
    if (G.wall) SDL_DestroyTexture(G.wall);
    G.wall = NULL;
    if (t->wall[0]) {
        SDL_Surface *sf = IMG_Load(t->wall);
        if (sf) {
            G.wall = SDL_CreateTextureFromSurface(G.ren, sf);
            /* small pixel-art backgrounds (RetroArch's) stay sharp */
            if (G.wall && sf->w <= 400) SDL_SetTextureScaleMode(G.wall, SDL_ScaleModeNearest);
            SDL_FreeSurface(sf);
        }
    }
    icons_clear();
}

/* the saved theme: by name (theme files), or the old number */
static void pref_str(const char *name, char *out, size_t n);
static void pref_set_str(const char *name, const char *v);
static int pref_int(const char *name, int def);
static void theme_load_saved(void) {
    char name[64];
    pref_str("ember/theme_name", name, sizeof name);
    int i = name[0] ? theme_find(name) : -1;
    theme_apply(i >= 0 ? i : pref_int("ember/theme", 0));
}

static void draw_wallpaper(void) {
    if (!G.wall) return;
    SDL_RenderCopy(G.ren, G.wall, NULL, NULL);
    int a = THEMES[theme_sel].wall_dim * 255 / 100;
    if (a > 0) {
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, (Uint8)a);
        SDL_RenderFillRect(G.ren, NULL);
    }
}

static void draw_art(SDL_Texture *t, int x, int y, int w, int h);

/* tile pictures: DATA/icons/<id>.png (your own, drawn as is) or the built-in
   white silhouette in icon_dir, tinted to the theme */
static SDL_Texture *tile_icon(int slot, const char *id, int *custom) {
    if (!G.icon_state[slot]) {
        G.icon_state[slot] = -1;
        char p[PATH_LEN + 64];
        const char *ti = THEMES[theme_sel].icons;
        for (int pass = 0; pass < 3 && G.icon_state[slot] < 0; pass++) {
            if (pass == 0) snprintf(p, sizeof p, "%s/icons/%s.png", G.data_dir, id);
            else if (pass == 1) { if (!ti[0]) continue; snprintf(p, sizeof p, "%s/%s.png", ti, id); }
            else snprintf(p, sizeof p, "%s/%s.png", G.icon_dir, id);
            if (!file_exists(p)) continue;
            SDL_Surface *sf = IMG_Load(p);
            if (!sf) continue;
            G.icon[slot] = SDL_CreateTextureFromSurface(G.ren, sf);
            SDL_FreeSurface(sf);
            if (G.icon[slot]) G.icon_state[slot] = pass < 2 ? 2 : 1;
        }
    }
    *custom = G.icon_state[slot] == 2;
    return G.icon_state[slot] > 0 ? G.icon[slot] : NULL;
}

/* home: a horizontal carousel of tiles (collections, systems, Settings) */
static int home_count(void) { return G.ntiles; }

static void home_tile_info(int i, const char **title, char *sub, size_t n) {
    Tile *t = &G.tiles[i];
    int c;
    switch (t->kind) {
    case T_SYS: {
        System *s = &G.systems[t->sys];
        *title = s->name;
        snprintf(sub, n, "%d game%s", s->rom_count, s->rom_count == 1 ? "" : "s");
        break;
    }
    case T_RECENT:
        *title = "Recent";
        snprintf(sub, n, "%d played", G.nrecent);
        break;
    case T_FAV: case T_MULTI: case T_PARTY:
        *title = HOME_NAME[t->kind == T_FAV ? 0 : t->kind == T_MULTI ? 2 : 3];
        c = G.coll_count[t->kind];
        if (c) snprintf(sub, n, "%d game%s", c, c == 1 ? "" : "s");
        else snprintf(sub, n, "%s", t->kind == T_FAV ? "press Y on a game" : "none found yet");
        break;
    default:
        *title = "Settings";
        snprintf(sub, n, "brightness, volume, power");
    }
}

static const char *tile_icon_id(const Tile *t) {
    switch (t->kind) {
    case T_SYS: return G.systems[t->sys].id;
    case T_FAV: return "favorites";
    case T_RECENT: return "recent";
    case T_MULTI: return "players2";
    case T_PARTY: return "players4";
    default: return "settings";
    }
}

static void draw_home(void) {
    coll_counts();
    draw_header(OS_NAME);
    int n = home_count();
    int tile_w = 260, tile_h = 220, gap = 24;
    int cx = SCREEN_W / 2, cy = 80;
    for (int i = 0; i < n; i++) {
        int off = i - G.home_sel;
        if (off < -2 || off > 2) continue;
        int x = cx - tile_w / 2 + off * (tile_w + gap);
        int sel = off == 0;
        int y = cy + (sel ? 0 : 16);
        int h = tile_h - (sel ? 0 : 32);
        fill_round(x, y, tile_w, h, 22, sel ? C_ACCENT : C_PANEL);
        const char *title;
        char sub[64];
        home_tile_info(i, &title, sub, sizeof sub);
        int slot = G.tiles[i].kind == T_SYS ? G.tiles[i].sys : MAX_SYSTEMS + (int)G.tiles[i].kind;
        const char *iid = tile_icon_id(&G.tiles[i]);
        int custom = 0, isz = sel ? 104 : 92;
        SDL_Texture *ic = tile_icon(slot, iid, &custom);
        if (ic) {
            Col c = sel ? C_DARK : C_DIM;
            if (custom) SDL_SetTextureColorMod(ic, 255, 255, 255);
            else SDL_SetTextureColorMod(ic, c.r, c.g, c.b);
            SDL_SetTextureAlphaMod(ic, !custom || sel ? 255 : 170);
            draw_art(ic, x + (tile_w - isz) / 2, y + (sel ? 14 : 8), isz, isz);
        } else {
            /* big initials when there's no picture */
            char init[4] = {0};
            int ni = 0;
            for (const char *c = title; *c && ni < 3; c++)
                if ((c == title || c[-1] == ' ') && isalnum((unsigned char)*c)) init[ni++] = *c;
            draw_text(G.f_big, init, x + tile_w / 2, y + h / 2 - 50, sel ? C_DARK : C_DIM, 1, 0);
        }
        draw_text(G.f_med, title, x + tile_w / 2, y + h - 70, sel ? C_DARK : C_TEXT, 1, tile_w - 24);
        draw_text(G.f_small, sub, x + tile_w / 2, y + h - 38, sel ? C_DARK : C_DIM, 1, tile_w - 24);
    }
    /* page dots */
    int dot = 8, dg = 8, total = n * (dot + dg) - dg;
    int dx = (SCREEN_W - total) / 2;
    for (int i = 0; i < n; i++)
        fill_round(dx + i * (dot + dg), 330, dot, dot, 4, i == G.home_sel ? C_ACCENT : C_PANEL);

    if (G.nvis == 0) {
        char msg[PATH_LEN + 64];
        snprintf(msg, sizeof msg, "No games yet. Copy ROMs into %s/<system>/", G.roms_dir);
        draw_text(G.f_small, msg, SCREEN_W / 2, 360, C_ACCENT2, 1, SCREEN_W - 40);
    }
    draw_footer("A  open     L/R  page     START  menu");
}

static int list_w = SCREEN_W;   /* narrower when box art is shown beside the list */

static void draw_list(const char *title, int count, int sel, int *top,
                      const char *(*label_at)(int, char *, size_t)) {
    draw_header(title);
    int row_h = 40, y0 = 56, rows = (SCREEN_H - 34 - y0 - 6) / row_h;
    if (sel < *top) *top = sel;
    if (sel >= *top + rows) *top = sel - rows + 1;
    if (*top < 0) *top = 0;
    char buf[300];
    for (int r = 0; r < rows && *top + r < count; r++) {
        int i = *top + r;
        int y = y0 + r * row_h;
        const char *lab = label_at(i, buf, sizeof buf);
        int tx = 28;
        if (i == sel) fill_round(12, y, list_w - 24, row_h - 4, 10, C_ACCENT);
        if (lab[0] == '\x01') {            /* favourite: star picture */
            lab++;
            int custom = 0;
            SDL_Texture *st = tile_icon(MAX_SYSTEMS + T_FAV, "favorites", &custom);
            if (st) {
                Col c = i == sel ? C_DARK : C_ACCENT2;
                SDL_SetTextureColorMod(st, custom ? 255 : c.r, custom ? 255 : c.g, custom ? 255 : c.b);
                SDL_SetTextureAlphaMod(st, 255);
                draw_art(st, tx - 2, y + 7, 22, 22);
                tx += 26;
            }
        }
        draw_text(G.f_med, lab, tx, y + 6, i == sel ? C_DARK : C_TEXT, 0, list_w - 52 - tx);
    }
    if (count > rows) {
        /* scrollbar */
        int track = rows * row_h - 4;
        int bar = track * rows / count;
        if (bar < 20) bar = 20;
        int by = y0 + (track - bar) * sel / (count > 1 ? count - 1 : 1);
        fill_round(list_w - 10, y0, 4, track, 2, C_PANEL);
        fill_round(list_w - 10, by, 4, bar, 2, C_ACCENT2);
    }
    if (count == 0) draw_text(G.f_med, "Nothing here yet", SCREEN_W / 2, 200, C_DIM, 1, 0);
}

static const char *rom_label(int i, char *b, size_t n) {
    Rom *r = &G.roms[i];
    const char *star = r->fav && G.list_kind != T_FAV ? "\x01" : "";
    if (G.list_kind == T_SYS) snprintf(b, n, "%s%s", star, r->label);
    else if (r->players > 1) snprintf(b, n, "%s%s  \xC2\xB7  %s  \xC2\xB7  %dP", star, r->label, sys_name(r->sys), r->players);
    else snprintf(b, n, "%s%s  \xC2\xB7  %s", star, r->label, sys_name(r->sys));
    return b;
}

static const char *recent_label(int i, char *b, size_t n) {
    char lab[256];
    const char *slash = strrchr(G.recent[i].path, '/');
    make_label(slash ? slash + 1 : G.recent[i].path, lab, sizeof lab);
    int si = find_system(G.recent[i].sys);
    snprintf(b, n, "%s%s  ·  %s", is_fav(G.recent[i].path) ? "\x01" : "", lab,
             si >= 0 ? G.systems[si].name : G.recent[i].sys);
    return b;
}

/* ---------- running helper commands (no shell: SSIDs/passwords are argv) ---------- */
static int cmd_capture(char *const argv[], char *out, size_t n) {
    int fds[2];
    if (out && n) out[0] = 0;
    if (pipe(fds) != 0) return -1;
    pid_t pid = fork();
    if (pid == 0) {
        dup2(fds[1], 1);
        close(fds[0]);
        close(fds[1]);
        int nul = open("/dev/null", O_WRONLY);
        if (nul >= 0) dup2(nul, 2);
        execvp(argv[0], argv);
        _exit(127);
    }
    close(fds[1]);
    size_t len = 0;
    char tmp[512];
    ssize_t r;
    while ((r = read(fds[0], tmp, sizeof tmp)) > 0) {
        if (out && len + 1 < n) {
            size_t c = (size_t)r < n - 1 - len ? (size_t)r : n - 1 - len;
            memcpy(out + len, tmp, c);
            len += c;
            out[len] = 0;
        }
    }
    close(fds[0]);
    int st = 0;
    if (pid < 0 || waitpid(pid, &st, 0) < 0) return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* Fire-and-forget for slow commands (turning Wi-Fi on, connecting). */
static void cmd_background(char *const argv[]) {
    if (G.bg_pid > 0) return;   /* one at a time */
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execvp(argv[0], argv);
        _exit(127);
    }
    if (pid > 0) G.bg_pid = pid;
}

static void reap_background(void) {
    if (G.bg_pid > 0 && waitpid(G.bg_pid, NULL, WNOHANG) == G.bg_pid) {
        G.bg_pid = 0;
        G.wifi_poll_at = 0;     /* refresh status right away */
    }
}

/* ---------- Wi-Fi ---------- */
static void wifi_refresh(int with_list) {
    char buf[4096];
    char *argv_status[] = {G.wifi_cmd, "status", NULL};
    G.wstate[0] = G.wssid[0] = G.wip[0] = 0;
    if (cmd_capture(argv_status, buf, sizeof buf) != 0) { snprintf(G.wstate, sizeof G.wstate, "UNAVAILABLE"); return; }
    char *save = NULL;
    for (char *l = strtok_r(buf, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) {
        if (!strncmp(l, "state=", 6)) snprintf(G.wstate, sizeof G.wstate, "%s", l + 6);
        else if (!strncmp(l, "ssid=", 5)) snprintf(G.wssid, sizeof G.wssid, "%s", l + 5);
        else if (!strncmp(l, "ip=", 3)) snprintf(G.wip, sizeof G.wip, "%s", l + 3);
    }
    if (G.bg_pid <= 0) G.wifi_on = strcmp(G.wstate, "OFF") != 0;
    if (!with_list) return;

    char *argv_list[] = {G.wifi_cmd, "list", NULL};
    char cur[64];
    snprintf(cur, sizeof cur, "%s", G.wifi_sel > 0 && G.wifi_sel <= G.nnets ? G.nets[G.wifi_sel - 1].ssid : "");
    G.nnets = 0;
    if (cmd_capture(argv_list, buf, sizeof buf) != 0) return;
    save = NULL;
    for (char *l = strtok_r(buf, "\n", &save); l && G.nnets < 32; l = strtok_r(NULL, "\n", &save)) {
        int sig, sec, sav, off = 0;
        if (sscanf(l, "%d|%d|%d|%n", &sig, &sec, &sav, &off) < 3 || off <= 0 || !l[off]) continue;
        G.nets[G.nnets].signal = sig;
        G.nets[G.nnets].secure = sec;
        G.nets[G.nnets].saved = sav;
        snprintf(G.nets[G.nnets].ssid, sizeof G.nets[G.nnets].ssid, "%s", l + off);
        G.nnets++;
    }
    /* keep the cursor on the same network when the list reorders */
    for (int i = 0; cur[0] && i < G.nnets; i++)
        if (!strcmp(G.nets[i].ssid, cur)) { G.wifi_sel = i + 1; break; }
    if (G.wifi_sel > G.nnets) G.wifi_sel = G.nnets;
}

static void wifi_poll(void) {
    Uint32 now = SDL_GetTicks();
    if (G.screen != SCR_WIFI && G.screen != SCR_SETTINGS) return;
    if (now < G.wifi_poll_at) return;
    G.wifi_poll_at = now + (G.screen == SCR_WIFI ? 2000 : 4000);
    wifi_refresh(G.screen == SCR_WIFI);
    if (G.screen == SCR_WIFI && G.wifi_on && now >= G.wifi_scan_at) {
        char *argv[] = {G.wifi_cmd, "scan", NULL};
        cmd_capture(argv, NULL, 0);
        G.wifi_scan_at = now + 12000;
    }
}

static const char *wifi_summary(void) {
    static char buf[128];
    const char *st = G.wstate;
    if (G.bg_pid > 0 && !G.wifi_on) return "Turning off...";
    if (G.bg_pid > 0 && !strcmp(st, "OFF")) return "Turning on...";
    if (!strcmp(st, "UNAVAILABLE")) return "Not available";
    if (!strcmp(st, "OFF") || !st[0]) return "Off";
    if (!strcmp(st, "COMPLETED")) {
        if (G.wip[0]) snprintf(buf, sizeof buf, "Connected to %s  -  %s", G.wssid, G.wip);
        else snprintf(buf, sizeof buf, "Getting address from %s...", G.wssid);
        return buf;
    }
    if (strstr(st, "ASSOC") || strstr(st, "AUTH") || strstr(st, "HANDSHAKE")) return "Connecting...";
    return "Not connected";
}

static void wifi_toggle(void) {
    char *argv[] = {G.wifi_cmd, G.wifi_on ? "off" : "on", NULL};
    G.wifi_on = !G.wifi_on;
    cmd_background(argv);
    G.wifi_scan_at = SDL_GetTicks() + 4000;
    toast(G.wifi_on ? "Turning Wi-Fi on" : "Wi-Fi off");
}

static void wifi_connect(const char *ssid, const char *psk) {
    char *argv[] = {G.wifi_cmd, "connect", (char *)ssid, (char *)psk, NULL};
    if (!psk || !*psk) argv[3] = NULL;
    cmd_background(argv);
    char msg[128];
    snprintf(msg, sizeof msg, "Connecting to %s", ssid);
    toast(msg);
}

static void wifi_forget(const char *ssid) {
    char *argv[] = {G.wifi_cmd, "forget", (char *)ssid, NULL};
    cmd_capture(argv, NULL, 0);
    G.wifi_poll_at = 0;
    toast("Network forgotten");
}

static void signal_bars(int x, int y, int dbm, Col on, Col off) {
    int lvl = dbm > -55 ? 4 : dbm > -65 ? 3 : dbm > -75 ? 2 : 1;
    for (int i = 0; i < 4; i++) {
        int h = 6 + i * 5;
        fill(x + i * 7, y + 22 - h, 5, h, i < lvl ? on : off);
    }
}

static void draw_wifi(void) {
    draw_header("Wi-Fi");
    int y0 = 56, row_h = 44;
    /* row 0: the switch + status */
    int sel0 = G.wifi_sel == 0;
    fill_round(12, y0, SCREEN_W - 24, 58, 12, sel0 ? C_ACCENT : C_PANEL);
    Col tc = sel0 ? C_DARK : C_TEXT, dc = sel0 ? C_DARK : C_DIM;
    draw_text(G.f_med, "Wi-Fi", 30, y0 + 5, tc, 0, 0);
    draw_text(G.f_small, wifi_summary(), 30, y0 + 33, dc, 0, SCREEN_W - 180);
    /* switch */
    int sx = SCREEN_W - 30 - 64, sy = y0 + 15;
    fill_round(sx, sy, 64, 28, 14, G.wifi_on ? (sel0 ? C_DARK : C_ACCENT) : (sel0 ? C_ACCENT_DIM : C_BG));
    fill_round(G.wifi_on ? sx + 38 : sx + 4, sy + 4, 22, 20, 10, G.wifi_on ? (sel0 ? C_ACCENT : C_DARK) : C_DIM);

    int ly = y0 + 70;
    int rows = (SCREEN_H - 34 - ly - 4) / row_h;
    if (!G.wifi_on) {
        draw_text(G.f_med, "Turn Wi-Fi on to see networks", SCREEN_W / 2, ly + 60, C_DIM, 1, 0);
    } else if (G.nnets == 0) {
        draw_text(G.f_med, "Searching for networks...", SCREEN_W / 2, ly + 60, C_DIM, 1, 0);
    } else {
        int sel = G.wifi_sel - 1;
        if (sel >= 0) {
            if (sel < G.wifi_top) G.wifi_top = sel;
            if (sel >= G.wifi_top + rows) G.wifi_top = sel - rows + 1;
        }
        for (int r = 0; r < rows && G.wifi_top + r < G.nnets; r++) {
            int i = G.wifi_top + r, y = ly + r * row_h, s = i == sel;
            int connected = !strcmp(G.wstate, "COMPLETED") && !strcmp(G.wssid, G.nets[i].ssid);
            if (s) fill_round(12, y, SCREEN_W - 24, row_h - 4, 10, C_ACCENT);
            Col c = s ? C_DARK : C_TEXT, d = s ? C_DARK : C_DIM;
            signal_bars(28, y + 8, G.nets[i].signal, s ? C_DARK : C_ACCENT2, s ? C_ACCENT_DIM : C_PANEL);
            draw_text(G.f_med, G.nets[i].ssid, 70, y + 6, c, 0, SCREEN_W - 300);
            const char *tag = connected ? "Connected" : G.nets[i].saved ? "Saved" : G.nets[i].secure ? "Secured" : "Open";
            draw_text(G.f_small, tag, SCREEN_W - 30, y + 11, connected && !s ? C_ACCENT : d, 2, 0);
        }
    }
    if (G.wifi_sel == 0) draw_footer("A  turn on/off     Y  rescan     B  back");
    else if (G.wifi_sel > 0 && G.nets[G.wifi_sel - 1].saved) draw_footer("A  connect     X  forget     Y  rescan     B  back");
    else draw_footer("A  connect     Y  rescan     B  back");
}

/* ---------- small preference files (DATA/<name>) ---------- */
static int pref_int(const char *name, int def) {
    char p[PATH_LEN + 64];
    snprintf(p, sizeof p, "%s/%s", G.data_dir, name);
    return read_int_file(p, def);
}

static void pref_set_int(const char *name, int v) {
    char p[PATH_LEN + 64];
    mkdir(G.data_dir, 0755);
    snprintf(p, sizeof p, "%s/%s", G.data_dir, name);
    char *slash = strrchr(p, '/');
    if (slash && slash > p + strlen(G.data_dir)) { *slash = 0; mkdir(p, 0755); *slash = '/'; }
    write_int_file(p, v);
}

static int run_quiet(char *const argv[]) { return cmd_capture(argv, NULL, 0); }

/* ---------- media changes (second SD card in/out, uploads over Wi-Fi) ---------- */
static void ra_load(void);

/* theme files added or removed (companion app upload, card swap) */
static void themes_check(void) {
    static time_t seen = -1;
    char d[PATH_LEN];
    snprintf(d, sizeof d, "%s/themes", G.roms_dir);
    struct stat st;
    time_t m = stat(d, &st) == 0 ? st.st_mtime : 0;
    if (seen == -1) { seen = m; return; }
    if (m == seen) return;
    seen = m;
    char cur[48];
    snprintf(cur, sizeof cur, "%s", THEMES[theme_sel].name);
    themes_load();
    int i = theme_find(cur);
    theme_apply(i >= 0 ? i : 0);
    tcache_clear();
}

/* settings changed from the companion web app (ember-settings) */
static void settings_check(void) {
    static time_t seen;
    struct stat st;
    time_t m = stat("/tmp/ember-settings", &st) == 0 ? st.st_mtime : 0;
    if (!m || m == seen) return;
    int first = seen == 0 && m < time(NULL) - 5;
    seen = m;
    if (first) return;
    themes_load();
    theme_load_saved();
    tcache_clear();
    tz_load();
    brightness_load();
    ra_load();
    home_flags_load();
    build_tiles();
    G.coll_dirty = 1;
    G.osd_kind = 0;
}

/* an update that arrived from the companion app: say so wherever we are */
static void update_notice(void) {
    static char last[96];
    char line[96] = "";
    FILE *f = fopen("/tmp/ember-update.status", "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    if (!strcmp(line, last)) return;
    snprintf(last, sizeof last, "%s", line);
    if (!strncmp(line, "ready", 5) && G.screen != SCR_UPDATE) {
        toast("Update ready: Settings > Update EmberOS");
        G.toast_until = SDL_GetTicks() + 6000;
    }
}

static void media_check(int force) {
    struct stat st;
    time_t m = stat("/tmp/ember-media", &st) == 0 ? st.st_mtime : 0;
    if (!force && m == G.media_mtime) return;
    G.media_mtime = m;
    if (!force) {
        refresh_systems();
        if (G.screen == SCR_GAMES && G.list_kind == T_SYS) { G.nroms = scan_system(&G.systems[G.cur_sys], G.roms, MAX_ROMS); if (G.game_sel >= G.nroms) G.game_sel = G.nroms ? G.nroms - 1 : 0; }
    }
}

/* ---------- Bluetooth ---------- */
static void bt_refresh(int with_list) {
    char buf[4096];
    char *argv_s[] = {G.bt_cmd, "status", NULL};
    G.bt_avail = cmd_capture(argv_s, buf, sizeof buf) == 0;
    int on = 0;
    G.bt_scanning = 0;
    if (strstr(buf, "state=UNAVAILABLE")) G.bt_avail = 0;
    if (strstr(buf, "state=ON")) on = 1;
    if (strstr(buf, "scanning=1")) G.bt_scanning = 1;
    if (G.bt_pid <= 0) G.bt_on = on;
    if (!with_list) return;
    char cur[18];
    snprintf(cur, sizeof cur, "%s", G.bt_sel > 0 && G.bt_sel <= G.nbts ? G.bts[G.bt_sel - 1].mac : "");
    G.nbts = 0;
    char *argv_l[] = {G.bt_cmd, "list", NULL};
    if (!G.bt_on || cmd_capture(argv_l, buf, sizeof buf) != 0) return;
    char *save = NULL;
    for (char *l = strtok_r(buf, "\n", &save); l && G.nbts < 24; l = strtok_r(NULL, "\n", &save)) {
        char *f[5];
        int nf = 0;
        for (char *q = l; nf < 5; ) {
            f[nf++] = q;
            if (nf == 5) break;
            q = strchr(q, '|');
            if (!q) break;
            *q++ = 0;
        }
        if (nf < 5) continue;
        G.bts[G.nbts].paired = atoi(f[0]);
        G.bts[G.nbts].connected = atoi(f[1]);
        snprintf(G.bts[G.nbts].kind, sizeof G.bts[G.nbts].kind, "%s", f[2]);
        snprintf(G.bts[G.nbts].mac, sizeof G.bts[G.nbts].mac, "%s", f[3]);
        snprintf(G.bts[G.nbts].name, sizeof G.bts[G.nbts].name, "%s", f[4]);
        G.nbts++;
    }
    for (int i = 0; cur[0] && i < G.nbts; i++)
        if (!strcmp(G.bts[i].mac, cur)) { G.bt_sel = i + 1; break; }
    if (G.bt_sel > G.nbts) G.bt_sel = G.nbts;
}

static void bt_background(const char *what, const char *mac, const char *busy) {
    if (G.bt_pid > 0) { toast("Bluetooth is busy, one moment"); return; }
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execlp(G.bt_cmd, G.bt_cmd, what, mac, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) { G.bt_pid = pid; snprintf(G.bt_busy, sizeof G.bt_busy, "%s", busy); }
}

static void bt_reap(void) {
    int st;
    if (G.bt_pid > 0 && waitpid(G.bt_pid, &st, WNOHANG) == G.bt_pid) {
        int ok = WIFEXITED(st) && WEXITSTATUS(st) == 0;
        if (!strncmp(G.bt_busy, "Pairing", 7)) toast(ok ? "Paired" : "Pairing failed - put the pad in pairing mode");
        else if (!strncmp(G.bt_busy, "Turning on", 10) && !ok) toast("Bluetooth not available");
        G.bt_pid = 0;
        G.bt_busy[0] = 0;
        G.bt_poll_at = 0;
    }
}

static void bt_poll(void) {
    Uint32 now = SDL_GetTicks();
    if (G.screen != SCR_BT || now < G.bt_poll_at) return;
    G.bt_poll_at = now + 2000;
    bt_refresh(1);
}

static const char *bt_summary(void) {
    if (G.bt_pid > 0) return G.bt_busy;
    if (!G.bt_avail) return "Not available";
    if (!G.bt_on) return "Off";
    int c = 0;
    for (int i = 0; i < G.nbts; i++) c += G.bts[i].connected;
    static char b[64];
    if (c) { snprintf(b, sizeof b, "%d connected", c); return b; }
    return G.bt_scanning ? "Searching..." : "On";
}

static void draw_bt(void) {
    draw_header("Bluetooth");
    int y0 = 56, row_h = 44;
    int sel0 = G.bt_sel == 0;
    fill_round(12, y0, SCREEN_W - 24, 58, 12, sel0 ? C_ACCENT : C_PANEL);
    Col tc = sel0 ? C_DARK : C_TEXT, dc = sel0 ? C_DARK : C_DIM;
    draw_text(G.f_med, "Bluetooth", 30, y0 + 5, tc, 0, 0);
    draw_text(G.f_small, bt_summary(), 30, y0 + 33, dc, 0, SCREEN_W - 180);
    int sx = SCREEN_W - 30 - 64, sy = y0 + 15;
    fill_round(sx, sy, 64, 28, 14, G.bt_on ? (sel0 ? C_DARK : C_ACCENT) : (sel0 ? C_ACCENT_DIM : C_BG));
    fill_round(G.bt_on ? sx + 38 : sx + 4, sy + 4, 22, 20, 10, G.bt_on ? (sel0 ? C_ACCENT : C_DARK) : C_DIM);

    int ly = y0 + 70, rows = (SCREEN_H - 34 - ly - 4) / row_h;
    if (!G.bt_on) {
        draw_text(G.f_med, "Turn Bluetooth on to add a controller", SCREEN_W / 2, ly + 50, C_DIM, 1, 0);
    } else if (G.nbts == 0) {
        draw_text(G.f_med, "Put your controller in pairing mode", SCREEN_W / 2, ly + 40, C_DIM, 1, 0);
        draw_text(G.f_small, G.bt_scanning ? "Searching..." : "Press Y to search", SCREEN_W / 2, ly + 76, C_DIM, 1, 0);
    } else {
        int sel = G.bt_sel - 1;
        if (sel >= 0) {
            if (sel < G.bt_top) G.bt_top = sel;
            if (sel >= G.bt_top + rows) G.bt_top = sel - rows + 1;
        }
        for (int r = 0; r < rows && G.bt_top + r < G.nbts; r++) {
            int i = G.bt_top + r, y = ly + r * row_h, s = i == sel;
            if (s) fill_round(12, y, SCREEN_W - 24, row_h - 4, 10, C_ACCENT);
            Col c = s ? C_DARK : C_TEXT, d = s ? C_DARK : C_DIM;
            const char *icon = !strcmp(G.bts[i].kind, "pad") ? "Pad" : !strcmp(G.bts[i].kind, "keyboard") ? "Kbd" :
                               !strcmp(G.bts[i].kind, "audio") ? "Audio" : "";
            draw_text(G.f_small, icon, 30, y + 11, s ? C_DARK : C_ACCENT2, 0, 0);
            draw_text(G.f_med, G.bts[i].name, 90, y + 6, c, 0, SCREEN_W - 300);
            const char *tag = G.bts[i].connected ? "Connected" : G.bts[i].paired ? "Paired" : "Tap A to pair";
            draw_text(G.f_small, tag, SCREEN_W - 30, y + 11, G.bts[i].connected && !s ? C_ACCENT : d, 2, 0);
        }
    }
    if (G.bt_sel == 0) draw_footer("A  turn on/off     Y  search     B  back");
    else if (G.bt_sel <= G.nbts && G.bts[G.bt_sel - 1].paired) draw_footer("A  connect/disconnect     X  forget     Y  search     B  back");
    else draw_footer("A  pair     Y  search     B  back");
}

/* ---------- RetroArch config edits (RetroAchievements) ---------- */
static void ra_cfg_path(char *p, size_t n) { snprintf(p, n, "%s/retroarch/retroarch.cfg", G.data_dir); }

static void ra_get(const char *key, char *out, size_t n) {
    char p[PATH_LEN + 32], line[512];
    out[0] = 0;
    ra_cfg_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (!f) return;
    size_t kl = strlen(key);
    while (fgets(line, sizeof line, f)) {
        char *l = line;
        while (isspace((unsigned char)*l)) l++;
        if (strncmp(l, key, kl) || (l[kl] != ' ' && l[kl] != '=')) continue;
        char *q = strchr(l, '"');
        if (!q) continue;
        char *e = strrchr(q + 1, '"');
        if (!e) continue;
        snprintf(out, n, "%.*s", (int)(e - q - 1), q + 1);
    }
    fclose(f);
}

/* replace or append  key = "value"  (RetroArch keeps unknown lines as-is) */
static void ra_set(const char *key, const char *val) {
    char p[PATH_LEN + 32], tmp[PATH_LEN + 40], line[1024];
    ra_cfg_path(p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *in = fopen(p, "r"), *out = fopen(tmp, "w");
    if (!out) { if (in) fclose(in); return; }
    size_t kl = strlen(key);
    int done = 0;
    while (in && fgets(line, sizeof line, in)) {
        char *l = line;
        while (isspace((unsigned char)*l)) l++;
        if (!strncmp(l, key, kl) && (l[kl] == ' ' || l[kl] == '=')) {
            if (!done) fprintf(out, "%s = \"%s\"\n", key, val);
            done = 1;
        } else fputs(line, out);
    }
    if (!done) fprintf(out, "%s = \"%s\"\n", key, val);
    if (in) fclose(in);
    fclose(out);
    rename(tmp, p);
}

static void ra_load(void) {
    char v[16];
    ra_get("cheevos_username", G.ra_user, sizeof G.ra_user);
    ra_get("cheevos_password", G.ra_pass, sizeof G.ra_pass);
    ra_get("cheevos_enable", v, sizeof v);
    G.ra_on = !strcmp(v, "true");
    ra_get("cheevos_hardcore_mode_enable", v, sizeof v);
    G.ra_hardcore = !strcmp(v, "true");
}

static int ra_logged_in(void) {
    char tok[96];
    ra_get("cheevos_token", tok, sizeof tok);
    return tok[0] != 0;
}

enum { RA_ENABLE, RA_USER, RA_PASS, RA_HARDCORE, RA_COUNT };

static void draw_cheevos(void) {
    draw_header("RetroAchievements");
    const char *names[RA_COUNT] = {"Achievements", "Username", "Password", "Hardcore mode"};
    for (int i = 0; i < RA_COUNT; i++) {
        int y = 62 + i * 54, sel = i == G.ra_sel;
        fill_round(12, y, SCREEN_W - 24, 46, 12, sel ? C_ACCENT : C_PANEL);
        Col tc = sel ? C_DARK : C_TEXT;
        draw_text(G.f_med, names[i], 30, y + 9, tc, 0, 0);
        char val[96] = "";
        if (i == RA_ENABLE) snprintf(val, sizeof val, "%s", G.ra_on ? "On" : "Off");
        if (i == RA_USER) snprintf(val, sizeof val, "%s", G.ra_user[0] ? G.ra_user : "Not set");
        if (i == RA_PASS) snprintf(val, sizeof val, "%s", G.ra_pass[0] ? "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2" : ra_logged_in() ? "Saved login" : "Not set");
        if (i == RA_HARDCORE) snprintf(val, sizeof val, "%s", G.ra_hardcore ? "On (no save states)" : "Off");
        draw_text(G.f_med, val, SCREEN_W - 30, y + 9, sel ? C_DARK : C_DIM, 2, 380);
    }
    int y = 62 + RA_COUNT * 54 + 10;
    draw_text(G.f_small, "Free account at retroachievements.org. Needs Wi-Fi.", 30, y, C_DIM, 0, SCREEN_W - 60);
    draw_text(G.f_small, ra_logged_in() ? "Signed in: achievements pop up while you play."
                                       : "You'll be signed in when you start your next game.", 30, y + 24, C_DIM, 0, SCREEN_W - 60);
    draw_footer("A  change     LEFT/RIGHT  on/off     B  back");
}

/* ---------- box art ---------- */
static void art_clear(void) {
    if (G.art) SDL_DestroyTexture(G.art);
    G.art = NULL;
    G.art_for[0] = 0;
}

/* texture for a ROM: DATA/boxart/<system>/<file name without extension>.png */
static SDL_Texture *art_for(const char *sys, const char *rom) {
    if (!strcmp(G.art_for, rom)) return G.art;
    art_clear();
    snprintf(G.art_for, sizeof G.art_for, "%s", rom);
    const char *base = strrchr(rom, '/');
    base = base ? base + 1 : rom;
    char name[512], p[PATH_LEN + 600];
    snprintf(name, sizeof name, "%s", base);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    snprintf(p, sizeof p, "%s/%s/%s.png", G.art_dir, sys, name);
    if (!file_exists(p)) {
        /* art scraped by Knulli/Batocera/EmulationStation, next to the game */
        static const char *suffix[] = {"-image.png", "-thumb.png", "-boxart.png", ".png", "-image.jpg", "-thumb.jpg"};
        char dir[PATH_LEN];
        snprintf(dir, sizeof dir, "%.*s", (int)(base - rom), rom);    /* keeps the trailing / */
        int found = 0;
        /* beside the game, or one folder up for a game in a folder of its own */
        for (int up = 0; up < 2 && !found; up++) {
            if (up) {
                size_t l = strlen(dir);
                if (l < 2) break;
                dir[l - 1] = 0;
                char *sl = strrchr(dir, '/');
                if (!sl) break;
                sl[1] = 0;
            }
            for (size_t i = 0; i < sizeof suffix / sizeof *suffix && !found; i++) {
                snprintf(p, sizeof p, "%simages/%s%s", dir, name, suffix[i]);
                found = file_exists(p);
            }
        }
        if (!found) return NULL;
    }
    SDL_Surface *sf = IMG_Load(p);
    if (!sf) return NULL;
    G.art = SDL_CreateTextureFromSurface(G.ren, sf);
    SDL_FreeSurface(sf);
    return G.art;
}

static void draw_art(SDL_Texture *t, int x, int y, int w, int h) {
    int tw, th;
    if (!t || SDL_QueryTexture(t, NULL, NULL, &tw, &th) != 0 || tw <= 0 || th <= 0) return;
    double sc = SDL_min((double)w / tw, (double)h / th);
    int dw = (int)(tw * sc), dh = (int)(th * sc);
    SDL_Rect r = {x + (w - dw) / 2, y + (h - dh) / 2, dw, dh};
    SDL_RenderCopy(G.ren, t, NULL, &r);
}

static void scrape_start(void) {
    if (G.scrape_pid > 0) return;
    if (strcmp(G.wstate, "COMPLETED")) { toast("Connect to Wi-Fi first"); return; }
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execlp("ember-scrape", "ember-scrape", (char *)NULL);
        _exit(127);
    }
    if (pid > 0) { G.scrape_pid = pid; toast("Downloading box art"); }
}

static void scrape_status(char *out, size_t n) {
    char line[96] = "";
    FILE *f = fopen("/tmp/ember-scrape.status", "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    int a = 0, b = 0, found = 0;
    if (G.scrape_pid > 0) {
        if (sscanf(line, "running %d/%d %d", &a, &b, &found) == 3 && b > 0) snprintf(out, n, "%d of %d games...", a, b);
        else snprintf(out, n, "Starting...");
    } else if (sscanf(line, "done %d/%d %d", &a, &b, &found) == 3) snprintf(out, n, "Found art for %d of %d", found, b);
    else snprintf(out, n, "Download");
}

static void scrape_reap(void) {
    if (G.scrape_pid > 0 && waitpid(G.scrape_pid, NULL, WNOHANG) == G.scrape_pid) {
        G.scrape_pid = 0;
        art_clear();
        toast("Box art updated");
    }
}

/* ---------- PortMaster (ports: decomp games and other PC-style games) ---------- */
static void refresh_systems(void);
static void pm_start(void) {
    if (G.pm_pid > 0) return;
    if (strcmp(G.wstate, "COMPLETED")) { toast("Connect to Wi-Fi first"); return; }
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execlp("ember-portmaster", "ember-portmaster", "install", (char *)NULL);
        _exit(127);
    }
    if (pid > 0) { G.pm_pid = pid; unlink("/tmp/ember-portmaster.status"); toast("Downloading PortMaster"); }
}

static void pm_status(char *out, size_t n) {
    char line[128] = "", p[PATH_LEN + 40];
    FILE *f = fopen("/tmp/ember-portmaster.status", "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    if (G.pm_pid > 0) { snprintf(out, n, "%s", !strncmp(line, "running ", 8) ? line + 8 : "Starting..."); return; }
    if (!strncmp(line, "failed ", 7)) { snprintf(out, n, "Failed: %s", line + 7); return; }
    snprintf(p, sizeof p, "%s/ports/PortMaster/version", G.roms_dir);
    char ver[40] = "";
    if ((f = fopen(p, "r"))) { if (!fgets(ver, sizeof ver, f)) ver[0] = 0; fclose(f); }
    ver[strcspn(ver, "\r\n")] = 0;
    if (ver[0]) snprintf(out, n, "%.10s  (A: update)", ver);
    else snprintf(out, n, "Get it");
}

static void pm_reap(void) {
    if (G.pm_pid > 0 && waitpid(G.pm_pid, NULL, WNOHANG) == G.pm_pid) {
        G.pm_pid = 0;
        char st[96];
        pm_status(st, sizeof st);
        if (!strncmp(st, "Failed", 6)) toast("PortMaster download failed");
        else { toast("PortMaster is ready under Ports"); refresh_systems(); }
    }
}

/* ---------- system update (ember-update; files arrive from `make push`) ---------- */
static void os_version(char *out, size_t n) {
    snprintf(out, n, "unknown");
    FILE *f = fopen("/etc/emberos-version", "r");
    if (f) { if (fgets(out, (int)n, f)) out[strcspn(out, "\n")] = 0; fclose(f); }
}

static void update_run(const char *what) {
    if (G.update_pid > 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execlp("ember-update", "ember-update", what, (char *)NULL);
        _exit(127);
    }
    if (pid > 0) G.update_pid = pid;
}

static void update_poll(void) {
    if (G.update_pid > 0 && waitpid(G.update_pid, NULL, WNOHANG) == G.update_pid) G.update_pid = 0;
    if (G.screen != SCR_UPDATE || SDL_GetTicks() < G.upd_poll_at) return;
    G.upd_poll_at = SDL_GetTicks() + 500;
    char line[96] = "";
    FILE *f = fopen("/tmp/ember-update.status", "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    if (line[0]) snprintf(G.upd_state, sizeof G.upd_state, "%s", line);
    else if (file_exists("/tmp/ember-update.received")) {
        snprintf(G.upd_state, sizeof G.upd_state, "received");
        if (G.update_pid <= 0) update_run("prepare");       /* unpack + verify right away */
    } else snprintf(G.upd_state, sizeof G.upd_state, "waiting");
}

static void update_open(void) {
    char *argv[] = {"ember-update", "listen", NULL};
    run_quiet(argv);
    unlink("/tmp/ember-update.status");
    G.upd_state[0] = 0;
    G.upd_poll_at = 0;
    G.screen = SCR_UPDATE;
}

static void update_close(void) {
    char *argv[] = {"ember-update", "unlisten", NULL};
    run_quiet(argv);
    G.screen = SCR_SETTINGS;
}

static void draw_update(void) {
    draw_header("Update EmberOS");
    char ver[64];
    os_version(ver, sizeof ver);
    char line[160];
    snprintf(line, sizeof line, "Installed: EmberOS %s", ver);
    draw_text(G.f_med, line, 30, 66, C_TEXT, 0, SCREEN_W - 60);
    fill_round(12, 108, SCREEN_W - 24, 260, 14, C_PANEL);
    const char *st = G.upd_state;
    int y = 128;
    if (!strcmp(st, "waiting") || !st[0]) {
        if (strcmp(G.wstate, "COMPLETED") || !G.wip[0]) {
            draw_text(G.f_med, "Connect to Wi-Fi first", 30, y, C_ACCENT2, 0, 0);
            draw_text(G.f_small, "Settings > Wi-Fi, then come back here.", 30, y + 36, C_DIM, 0, 0);
        } else {
            draw_text(G.f_med, "Ready to receive an update", 30, y, C_ACCENT2, 0, 0);
            draw_text(G.f_small, "On your PC, in the rg34xx-os folder, run:", 30, y + 40, C_DIM, 0, 0);
            draw_text(G.f_med, "make push", 50, y + 66, C_TEXT, 0, 0);
            snprintf(line, sizeof line, "It finds this device by itself (or: make push IP=%s)", G.wip);
            draw_text(G.f_small, line, 30, y + 106, C_DIM, 0, SCREEN_W - 60);
            draw_text(G.f_small, "Keep this screen open until it's done.", 30, y + 134, C_DIM, 0, 0);
        }
    } else if (!strcmp(st, "received") || !strncmp(st, "unpack", 6) || !strcmp(st, "check")) {
        draw_text(G.f_med, "Update received - checking it...", 30, y, C_ACCENT2, 0, 0);
        const char *what = !strcmp(st, "unpack 1") ? "Unpacking boot files" : !strcmp(st, "unpack 2") ? "Unpacking the system (about a minute)" :
                           !strcmp(st, "check") ? "Verifying checksums" : "Starting";
        draw_text(G.f_small, what, 30, y + 40, C_DIM, 0, 0);
        int w = SCREEN_W - 84, p = (SDL_GetTicks() / 8) % (w + 120);
        fill_round(42, y + 80, w, 10, 5, C_BG);
        int bx = 42 + p - 120, bw = 120;
        if (bx < 42) { bw -= 42 - bx; bx = 42; }
        if (bx + bw > 42 + w) bw = 42 + w - bx;
        if (bw > 0) fill_round(bx, y + 80, bw, 10, 5, C_ACCENT);
    } else if (!strncmp(st, "ready", 5)) {
        snprintf(line, sizeof line, "EmberOS %s is ready to install", st + 6);
        draw_text(G.f_med, line, 30, y, C_ACCENT2, 0, SCREEN_W - 60);
        draw_text(G.f_small, "Games, saves, settings and Wi-Fi/Bluetooth pairings are kept.", 30, y + 40, C_DIM, 0, SCREEN_W - 60);
        draw_text(G.f_small, "Takes about a minute and restarts. Don't turn the device off.", 30, y + 66, C_DIM, 0, SCREEN_W - 60);
        fill_round(30, y + 120, 260, 50, 12, C_ACCENT);
        draw_text(G.f_med, "A  Install now", 160, y + 132, C_DARK, 1, 0);
    } else if (!strncmp(st, "error", 5)) {
        draw_text(G.f_med, "The update couldn't be used", 30, y, (Col){255, 110, 110, 255}, 0, 0);
        draw_text(G.f_small, st + 6, 30, y + 40, C_DIM, 0, SCREEN_W - 60);
        draw_text(G.f_small, "Run make push again to resend it.", 30, y + 66, C_DIM, 0, 0);
    }
    draw_footer(!strncmp(st, "ready", 5) ? "A  install     B  back" : "B  back");
}

static void draw_installing(void) {
    SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(G.ren);
    draw_text(G.f_med, "Installing update...", SCREEN_W / 2, 190, C_ACCENT, 1, 0);
    draw_text(G.f_small, "Don't turn the device off. It restarts by itself.", SCREEN_W / 2, 236, C_DIM, 1, 0);
    SDL_RenderPresent(G.ren);
}

/* ---------- About / system info ---------- */
static void read_line(const char *path, char *out, size_t n) {
    out[0] = 0;
    FILE *f = fopen(path, "r");
    if (f) { if (fgets(out, (int)n, f)) out[strcspn(out, "\n")] = 0; fclose(f); }
}

static void fmt_bytes(unsigned long long b, char *out, size_t n) {
    if (b >= 1000000000ULL) snprintf(out, n, "%.1f GB", b / 1e9);
    else snprintf(out, n, "%.0f MB", b / 1e6);
}

static int storage_line(const char *path, char *out, size_t n) {
    struct statvfs v;
    if (statvfs(path, &v) != 0 || v.f_blocks == 0) return 0;
    char fr[32], tot[32];
    fmt_bytes((unsigned long long)v.f_bavail * v.f_frsize, fr, sizeof fr);
    fmt_bytes((unsigned long long)v.f_blocks * v.f_frsize, tot, sizeof tot);
    snprintf(out, n, "%s free of %s", fr, tot);
    return 1;
}

static void draw_about(void) {
    draw_header("About this device");
    char k[24][32], v[24][128];
    int n = 0;
#define ROW(key, ...) do { snprintf(k[n], sizeof k[n], "%s", key); snprintf(v[n], sizeof v[n], __VA_ARGS__); n++; } while (0)
    char ver[64], buf[128], buf2[128];
    os_version(ver, sizeof ver);
    ROW("System", "EmberOS %s", ver);

    const char *bat = "/sys/class/power_supply/battery";
    char p[256];
    snprintf(p, sizeof p, "%s/capacity", bat);
    int cap = read_int_file(p, -1);
    if (cap >= 0) {
        snprintf(p, sizeof p, "%s/status", bat);
        read_line(p, buf, sizeof buf);
        int lim = pref_int("charge_limit", 100);
        if (!strcmp(buf, "Not charging") && pref_int("charge_bypass", 0) && battery_plugged()) snprintf(buf, sizeof buf, "Running from charger");
        else if (!strcmp(buf, "Not charging") && lim < 100) snprintf(buf, sizeof buf, "Holding at %d%% limit", lim);
        ROW("Battery", "%d%%  -  %s", cap, buf);
        snprintf(p, sizeof p, "%s/voltage_now", bat);
        int uv = read_int_file(p, -1);
        snprintf(p, sizeof p, "%s/current_now", bat);
        int ua = read_int_file(p, 0);
        if (uv > 0) ROW("Battery power", "%.2f V   %+d mA", uv / 1e6, ua / 1000);
        snprintf(p, sizeof p, "%s/health", bat);
        read_line(p, buf, sizeof buf);
        if (buf[0]) ROW("Battery health", "%s", buf);
        snprintf(p, sizeof p, "%s/voltage_max", bat);
        int vmax = read_int_file(p, -1);
        if (vmax > 0) ROW("Full-charge voltage", "%.2f V", vmax / 1e6);
    } else ROW("Battery", "not found");
    ROW("Charge limit", "%s", pref_int("charge_limit", 100) < 100 ? "On" : "Off");
    ROW("When plugged in", "%s", pref_int("charge_bypass", 0) ? "Run from charger" : "Charge battery");

    if (storage_line(G.roms_dir, buf, sizeof buf)) ROW("Games card (ROMS)", "%s", buf);
    for (int r = 0; r < G.nroots; r++)
        ROW("Second SD card", "%s", root_mounted(G.roots[r]) && storage_line(G.roots[r], buf, sizeof buf) ? buf : "none inserted");
    if (storage_line("/", buf, sizeof buf)) ROW("System partition", "%s", buf);

    ROW("Wi-Fi", "%s", !strcmp(G.wstate, "COMPLETED") ? G.wssid : wifi_summary());
    if (G.wip[0]) ROW("IP address", "%s", G.wip);
    ROW("Bluetooth", "%s", G.bt_avail ? (G.bt_on ? "On" : "Off") : "Not available");

    int best = -1;
    glob_t g;
    if (glob("/sys/class/thermal/thermal_zone*/temp", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) { int t = read_int_file(g.gl_pathv[i], -1); if (t > best) best = t; }
        globfree(&g);
    }
    if (best > 0) ROW("Temperature", "%.0f °C", best / 1000.0);
    snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq");
    int khz = read_int_file(p, -1);
    if (khz > 0) ROW("CPU speed", "%d MHz (4 cores)", khz / 1000);
    FILE *f = fopen("/proc/uptime", "r");
    double up = 0;
    if (f) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
    ROW("Running for", "%dh %02dm", (int)up / 3600, ((int)up / 60) % 60);
    f = fopen("/proc/meminfo", "r");
    long mt = 0, ma = 0;
    if (f) {
        while (fgets(buf2, sizeof buf2, f)) { sscanf(buf2, "MemTotal: %ld", &mt); sscanf(buf2, "MemAvailable: %ld", &ma); }
        fclose(f);
    }
    if (mt) ROW("Memory", "%ld MB free of %ld MB", ma / 1024, mt / 1024);
    read_line("/proc/sys/kernel/osrelease", buf, sizeof buf);
    if (buf[0]) ROW("Linux kernel", "%s", buf);
#undef ROW
    int rows = 9, y0 = 58, rh = 40;
    if (G.about_scroll > n - rows) G.about_scroll = n - rows;
    if (G.about_scroll < 0) G.about_scroll = 0;
    for (int i = 0; i < rows && G.about_scroll + i < n; i++) {
        int j = G.about_scroll + i, y = y0 + i * rh;
        if (i % 2 == 0) fill_round(12, y, SCREEN_W - 24, rh - 2, 8, C_PANEL);
        draw_text(G.f_small, k[j], 28, y + 10, C_DIM, 0, 230);
        draw_text(G.f_med, v[j], SCREEN_W - 28, y + 6, C_TEXT, 2, 420);
    }
    draw_footer(n > rows ? "UP/DOWN  scroll     B  back" : "B  back");
}

/* ---------- on-screen keyboard ---------- */
static const char *KB_ROWS[3][4] = {
    {"1234567890", "qwertyuiop", "asdfghjkl-", "zxcvbnm_.@"},
    {"!@#$%^&*()", "QWERTYUIOP", "ASDFGHJKL:", "ZXCVBNM,?/"},
    {"1234567890", "!@#$%^&*()", "-_=+[]{}\\|", "<>;:'\",./?"},
};
/* ---------- small string prefs ---------- */
static const char *DPAD_NAMES[4] = {"Off", "Light", "Strong", "4-way"};

static void pref_str(const char *name, char *out, size_t n) {
    char p[PATH_LEN + 64];
    snprintf(p, sizeof p, "%s/%s", G.data_dir, name);
    out[0] = 0;
    FILE *f = fopen(p, "r");
    if (!f) return;
    if (fgets(out, (int)n, f)) out[strcspn(out, "\r\n")] = 0;
    fclose(f);
}

static void pref_set_str(const char *name, const char *v) {
    char p[PATH_LEN + 64];
    snprintf(p, sizeof p, "%s/%s", G.data_dir, name);
    FILE *f = fopen(p, "w");
    if (!f) return;
    fprintf(f, "%s\n", v);
    fclose(f);
}

static void netplay_name(char *out, size_t n) {
    pref_str("ember/netplay_name", out, n);
    if (!out[0]) snprintf(out, n, "%s", G.ra_user[0] ? G.ra_user : "EmberOS player");
}

enum { KB_LAYER, KB_SPACE, KB_DEL, KB_SHOW, KB_DONE, KB_NSPECIAL };
static const int KB_SPECIAL_W[KB_NSPECIAL] = {110, 220, 100, 100, 120};

/* key rectangle for (row, col); rows 0-3 are characters, row 4 the specials */
static SDL_Rect kb_rect(int row, int col) {
    int kw = 62, kh = 46, gap = 6, x0 = 23, y0 = 160;
    SDL_Rect r = {0, y0 + row * (kh + gap), kw, kh};
    if (row < 4) { r.x = x0 + col * (kw + gap); return r; }
    r.x = x0;
    for (int i = 0; i < col; i++) r.x += KB_SPECIAL_W[i] + gap;
    r.w = KB_SPECIAL_W[col];
    return r;
}

static int kb_cols(int row) { return row < 4 ? 10 : KB_NSPECIAL; }

static void kb_open(const char *ssid, enum KbFor what, const char *initial) {
    snprintf(G.kb_ssid, sizeof G.kb_ssid, "%s", ssid);
    memset(G.kb_text, 0, sizeof G.kb_text);
    if (initial) snprintf(G.kb_text, sizeof G.kb_text, "%s", initial);
    G.kb_for = what;
    G.kb_row = what == KB_NETIP ? 0 : 1; G.kb_col = 0; G.kb_layer = 0;
    G.kb_show = what == KB_RA_USER || what == KB_NICK || what == KB_NETIP;
    G.screen = SCR_KEYBOARD;
    SDL_StartTextInput();      /* lets a USB/desktop keyboard type too */
}

static void kb_close(void) {
    memset(G.kb_text, 0, sizeof G.kb_text);
    SDL_StopTextInput();
    G.screen = G.kb_for == KB_WIFI ? SCR_WIFI : G.kb_for == KB_NICK ? SCR_SETTINGS
             : G.kb_for == KB_NETIP ? SCR_JOIN : SCR_CHEEVOS;
}

static void join_go(const char *ip, int port, const char *session);

static void kb_type(const char *t) {
    size_t len = strlen(G.kb_text);
    for (; *t && len < 63; t++) if ((unsigned char)*t >= 32 && (unsigned char)*t < 127) G.kb_text[len++] = *t;
    G.kb_text[len] = 0;
}

static void kb_backspace(void) {
    size_t len = strlen(G.kb_text);
    if (len) G.kb_text[len - 1] = 0;
}

static void kb_done(void) {
    size_t len = strlen(G.kb_text);
    if (G.kb_for == KB_NICK) {
        char n[64];
        snprintf(n, sizeof n, "%s", G.kb_text);
        trim(n);
        pref_set_str("ember/netplay_name", n);
        kb_close();
        toast(n[0] ? "Saved" : "Using the default name");
        return;
    }
    if (G.kb_for == KB_NETIP) {
        /* "192.168.1.20" or "192.168.1.20:55435" */
        char ip[64];
        snprintf(ip, sizeof ip, "%s", G.kb_text);
        trim(ip);
        int port = 55435;
        char *colon = strrchr(ip, ':');
        if (colon && strchr(ip, '.')) { port = atoi(colon + 1); *colon = 0; }
        if (!ip[0] || port <= 0 || port > 65535) { toast("Type an address like 192.168.1.20"); return; }
        pref_set_str("ember/netplay_last", G.kb_text);
        kb_close();
        join_go(ip, port, NULL);
        return;
    }
    if (G.kb_for != KB_WIFI) {
        if (!len) { toast("Type something first"); return; }
        if (G.kb_for == KB_RA_USER) {
            snprintf(G.ra_user, sizeof G.ra_user, "%s", G.kb_text);
            ra_set("cheevos_username", G.ra_user);
            ra_set("cheevos_token", "");            /* new account: log in again */
        } else {
            snprintf(G.ra_pass, sizeof G.ra_pass, "%s", G.kb_text);
            ra_set("cheevos_password", G.ra_pass);
            ra_set("cheevos_token", "");
        }
        if (G.ra_user[0] && G.ra_pass[0] && !G.ra_on) { G.ra_on = 1; ra_set("cheevos_enable", "true"); }
        kb_close();
        toast("Saved");
        return;
    }
    if (len < 8 || len > 63) { toast("Password must be 8-63 characters"); return; }
    char ssid[64], psk[64];
    snprintf(ssid, sizeof ssid, "%s", G.kb_ssid);
    snprintf(psk, sizeof psk, "%s", G.kb_text);
    kb_close();
    wifi_connect(ssid, psk);
    memset(psk, 0, sizeof psk);
}

static void kb_press(void) {
    if (G.kb_row < 4) {
        char c[2] = {KB_ROWS[G.kb_layer][G.kb_row][G.kb_col], 0};
        kb_type(c);
        return;
    }
    switch (G.kb_col) {
    case KB_LAYER: G.kb_layer = (G.kb_layer + 1) % 3; break;
    case KB_SPACE: kb_type(" "); break;
    case KB_DEL: kb_backspace(); break;
    case KB_SHOW: G.kb_show = !G.kb_show; break;
    case KB_DONE: kb_done(); break;
    }
}

/* move vertically to the key whose centre is closest */
static void kb_move_row(int to) {
    SDL_Rect cur = kb_rect(G.kb_row, G.kb_col);
    int cx = cur.x + cur.w / 2, best = 0, bestd = 1 << 30;
    for (int c = 0; c < kb_cols(to); c++) {
        SDL_Rect r = kb_rect(to, c);
        int d = abs(r.x + r.w / 2 - cx);
        if (d < bestd) { bestd = d; best = c; }
    }
    G.kb_row = to;
    G.kb_col = best;
}

static void draw_keyboard(void) {
    char title[96];
    if (G.kb_for == KB_WIFI) snprintf(title, sizeof title, "Password for %s", G.kb_ssid);
    else snprintf(title, sizeof title, "%s", G.kb_ssid);
    draw_header(title);

    /* text field */
    fill_round(23, 62, SCREEN_W - 46, 52, 12, C_PANEL);
    char shown[200] = {0};
    size_t len = strlen(G.kb_text);
    if (G.kb_show) snprintf(shown, sizeof shown, "%s", G.kb_text);
    else for (size_t i = 0; i < len && i < 63; i++) strcat(shown, "\xE2\x80\xA2");   /* bullet */
    int tw = len ? draw_text(G.f_med, shown, 40, 75, C_TEXT, 0, SCREEN_W - 100) : 0;
    if (!len) draw_text(G.f_med, G.kb_for == KB_RA_USER ? "Enter username" : G.kb_for == KB_NICK ? "Your name in netplay"
                                 : G.kb_for == KB_NETIP ? "Host's address, e.g. 192.168.1.20" : "Enter password", 40, 75, C_DIM, 0, 0);
    if ((SDL_GetTicks() / 500) % 2) fill(40 + tw + 2, 74, 2, 28, C_ACCENT);
    char count[16];
    snprintf(count, sizeof count, "%zu", len);
    draw_text(G.f_small, count, SCREEN_W - 40, 80, C_DIM, 2, 0);
    if (G.kb_for == KB_WIFI) draw_text(G.f_small, "8-63 characters", 30, 124, C_DIM, 0, 0);

    const char *layer_lbl[3] = {"ABC", "#+=", "abc"};
    const char *spec[KB_NSPECIAL] = {layer_lbl[G.kb_layer], "Space", "Del", G.kb_show ? "Hide" : "Show",
                                     G.kb_for == KB_WIFI || G.kb_for == KB_NETIP ? "Connect" : "Save"};
    for (int row = 0; row < 5; row++)
        for (int col = 0; col < kb_cols(row); col++) {
            SDL_Rect r = kb_rect(row, col);
            int s = row == G.kb_row && col == G.kb_col;
            Col bg = s ? C_ACCENT : (row == 4 && col == KB_DONE ? C_ACCENT_DIM : C_PANEL);
            fill_round(r.x, r.y, r.w, r.h, 9, bg);
            char lbl[8];
            if (row < 4) { lbl[0] = KB_ROWS[G.kb_layer][row][col]; lbl[1] = 0; }
            else snprintf(lbl, sizeof lbl, "%s", spec[col]);
            draw_text(row < 4 ? G.f_med : G.f_small, lbl, r.x + r.w / 2, r.y + (row < 4 ? 9 : 13), s ? C_DARK : C_TEXT, 1, 0);
        }
    draw_footer(G.kb_for == KB_WIFI ? "A  type   B  delete   X  shift   Y  space   START  connect   SELECT  cancel"
                                    : "A  type   B  delete   X  shift   Y  space   START  save   SELECT  cancel");
}

/* RetroArch's menu in a game (Settings > In-game menu): Ozone in one of its
   colour themes, or the classic RGUI menu in the EmberOS theme's colours */
static const struct { const char *name; int ozone; } GAME_MENUS[] = {
    {"Matches theme", -1}, {"Ozone dark", 1}, {"Ozone light", 0}, {"Nord", 2}, {"Gruvbox", 3},
    {"Boysenberry", 4}, {"Hacking the Kernel", 5}, {"Twilight Zone", 6}, {"Dracula", 7},
    {"Solarized", 8}, {"Purple Rain", 12}, {"Selenium", 13},
};
#define NGAME_MENUS ((int)(sizeof GAME_MENUS / sizeof GAME_MENUS[0]))
static int game_menu(void) {
    int v = pref_int("ember/game_menu", 0);
    return v >= 0 && v < NGAME_MENUS ? v : 0;
}

/* ---------- battery history (ember-hwd writes DATA/battery-history.csv) ---------- */
static int bathist_days = 1;

static void draw_bathist(void) {
    draw_header("Battery history");
    char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/battery-history.csv", G.data_dir);
    time_t now = time(NULL), span = (time_t)bathist_days * 86400, t0 = now - span;
    int X0 = 64, X1 = SCREEN_W - 24, Y0 = 92, Y1 = 400;
    /* grid */
    for (int pc = 0; pc <= 100; pc += 25) {
        int y = Y1 - (Y1 - Y0) * pc / 100;
        SDL_SetRenderDrawColor(G.ren, C_PANEL.r, C_PANEL.g, C_PANEL.b, 255);
        SDL_RenderDrawLine(G.ren, X0, y, X1, y);
        char l[8];
        snprintf(l, sizeof l, "%d%%", pc);
        draw_text(G.f_small, l, X0 - 8, y - 10, C_DIM, 2, 0);
    }
    /* time labels */
    for (int k = 0; k <= 4; k++) {
        time_t t = t0 + span * k / 4;
        struct tm tm;
        localtime_r(&t, &tm);
        char l[24];
        if (bathist_days == 1) strftime(l, sizeof l, "%H:%M", &tm);
        else strftime(l, sizeof l, "%a %d", &tm);
        int x = X0 + (X1 - X0) * k / 4;
        draw_text(G.f_small, l, x, Y1 + 8, C_DIM, k == 0 ? 0 : k == 4 ? 2 : 1, 0);
    }
    FILE *f = fopen(p, "r");
    int n = 0, lowest = 101, last_pc = -1, last_pl = 0, last_ch = 0;
    long plug_s = 0, total_s = 0;
    static struct { short x, y; char join, plug; } *pt;
    static int cap;
    if (f) {
        char line[96];
        long prev_t = 0;
        while (fgets(line, sizeof line, f)) {
            long t;
            int pc, pl, ch;
            if (sscanf(line, "%ld,%d,%d,%d", &t, &pc, &pl, &ch) != 4 || t < t0 - 600 || pc < 0 || pc > 100) continue;
            if (n == cap) { cap = cap ? cap * 2 : 1024; pt = realloc(pt, (size_t)cap * sizeof *pt); }
            pt[n].x = (short)(X0 + (int)(((double)(t < t0 ? t0 : t) - t0) * (X1 - X0) / span));
            pt[n].y = (short)(Y1 - (Y1 - Y0) * pc / 100);
            pt[n].join = n && t - prev_t < 1200;
            pt[n].plug = (char)pl;
            if (pt[n].join) { total_s += t - prev_t; if (pt[n - 1].plug) plug_s += t - prev_t; }
            prev_t = t;
            if (pc < lowest) lowest = pc;
            last_pc = pc; last_pl = pl; last_ch = ch;
            n++;
        }
        fclose(f);
    }
    /* plugged-in time as a soft band behind the line, then the line (gaps = off or asleep) */
    SDL_SetRenderDrawColor(G.ren, C_PANEL.r, C_PANEL.g, C_PANEL.b, 255);
    for (int i = 1; i < n; i++)
        if (pt[i].join && pt[i - 1].plug) {
            SDL_Rect band = {pt[i - 1].x, Y0, pt[i].x - pt[i - 1].x > 0 ? pt[i].x - pt[i - 1].x : 1, Y1 - Y0};
            SDL_RenderFillRect(G.ren, &band);
        }
    SDL_SetRenderDrawColor(G.ren, C_ACCENT.r, C_ACCENT.g, C_ACCENT.b, 255);
    for (int i = 1; i < n; i++)
        if (pt[i].join) {
            SDL_RenderDrawLine(G.ren, pt[i - 1].x, pt[i - 1].y, pt[i].x, pt[i].y);
            SDL_RenderDrawLine(G.ren, pt[i - 1].x + 1, pt[i - 1].y, pt[i].x + 1, pt[i].y);
        }
    if (n) fill_round(pt[n - 1].x - 4, pt[n - 1].y - 4, 9, 9, 4, C_ACCENT);
    char sum[160];
    if (!n) snprintf(sum, sizeof sum, "No history yet: the battery is noted every 5 minutes while the device is on.");
    else snprintf(sum, sizeof sum, "Now %d%%, %s  ·  lowest %d%%  ·  plugged in %ld%% of the time", last_pc,
                  last_ch ? "charging" : last_pl ? "plugged in" : "on battery", lowest, total_s ? plug_s * 100 / total_s : 0);
    draw_text(G.f_small, sum, SCREEN_W / 2, 60, C_TEXT, 1, SCREEN_W - 40);
    char foot[96];
    snprintf(foot, sizeof foot, "LEFT/RIGHT  %s     B  back", bathist_days == 1 ? "24 hours" : bathist_days == 7 ? "7 days" : "30 days");
    draw_footer(foot);
}

enum { SET_WIFI, SET_BT, SET_WEB, SET_BRIGHT, SET_VOL, SET_THEME, SET_GMENU, SET_HOME, SET_DPAD, SET_TZ, SET_CHARGE, SET_PLUGGED, SET_BATHIST,
       SET_RA, SET_NICK, SET_ART, SET_PORTMASTER, SET_RESCAN, SET_UPDATE, SET_ABOUT, SET_COUNT };
static const int CHARGE_LIMITS[] = {100, 90, 80, 70, 60};
#define NCHARGE 5

static void slider(int x, int y, int w, int pct, int sel) {
    fill_round(x, y, w, 8, 4, sel ? C_ACCENT_DIM : C_BG);
    if (pct > 0) fill_round(x, y, w * pct / 100, 8, 4, sel ? C_DARK : C_ACCENT);
}

static void draw_settings(void) {
    draw_header("Settings");
    const char *names[SET_COUNT] = {"Wi-Fi", "Bluetooth", "Companion app", "Brightness", "Volume", "Theme",
                                    "In-game menu", "Home screen", "D-pad filter", "Time zone", "Charge limit", "When plugged in", "Battery history",
                                    "RetroAchievements", "Netplay name", "Box art & players", "PortMaster (ports)", "Rescan games",
                                    "Update EmberOS", "About"};
    int rows = 7, row_h = 54, y0 = 58;
    if (G.set_sel < G.set_top) G.set_top = G.set_sel;
    if (G.set_sel >= G.set_top + rows) G.set_top = G.set_sel - rows + 1;
    char val[128];
    for (int r = 0; r < rows && G.set_top + r < SET_COUNT; r++) {
        int i = G.set_top + r;
        int y = y0 + r * row_h;
        int sel = i == G.set_sel;
        fill_round(12, y, SCREEN_W - 28, 46, 12, sel ? C_ACCENT : C_PANEL);
        Col tc = sel ? C_DARK : C_TEXT;
        draw_text(G.f_med, names[i], 30, y + 9, tc, 0, 0);
        val[0] = 0;
        switch (i) {
        case SET_WIFI:
            if (!strcmp(G.wstate, "COMPLETED") && G.wssid[0]) snprintf(val, sizeof val, "%s", G.wssid);
            else snprintf(val, sizeof val, "%s", wifi_summary());
            break;
        case SET_BT: snprintf(val, sizeof val, "%s", bt_summary()); break;
        case SET_WEB:
            if (!pref_int("webshare", 0)) snprintf(val, sizeof val, "Off");
            else if (G.wip[0]) snprintf(val, sizeof val, "On  -  http://%s", G.wip);
            else snprintf(val, sizeof val, "On (needs Wi-Fi)");
            break;
        case SET_BRIGHT: case SET_VOL: {
            int pct = i == SET_BRIGHT ? brightness_get() : volume_get();
            if (pct < 0) { snprintf(val, sizeof val, "n/a"); break; }
            slider(SCREEN_W - 40 - 200 - 66, y + 19, 200, pct, sel);
            snprintf(val, sizeof val, "%d%%", pct);
            break;
        }
        case SET_THEME: snprintf(val, sizeof val, "< %s >", THEMES[theme_sel].name); break;
        case SET_TZ: { char l[64]; tz_label(l, sizeof l); snprintf(val, sizeof val, "< %s >", l); break; }
        case SET_CHARGE: {
            int lim = pref_int("charge_limit", 100);
            if (lim >= 100) snprintf(val, sizeof val, "< Off >");
            else snprintf(val, sizeof val, "< Stop at %d%% >", lim);
            break;
        }
        case SET_PLUGGED:
            snprintf(val, sizeof val, "%s", pref_int("charge_bypass", 0) ? "< Run from charger >" : "< Charge battery >");
            break;
        case SET_RA: snprintf(val, sizeof val, "%s", !G.ra_on ? "Off" : G.ra_user[0] ? G.ra_user : "On"); break;
        case SET_HOME: {
            int on = 0;
            for (int k = 0; k < 4; k++) on += G.home_flags[k];
            snprintf(val, sizeof val, "%d of 4 lists shown", on);
            break;
        }
        case SET_DPAD: snprintf(val, sizeof val, "< %s >", DPAD_NAMES[pref_int("dpad_filter", 0) & 3]); break;
        case SET_GMENU: snprintf(val, sizeof val, "< %s >", GAME_MENUS[game_menu()].name); break;
        case SET_NICK: netplay_name(val, sizeof val); break;
        case SET_ART: scrape_status(val, sizeof val); break;
        case SET_PORTMASTER: pm_status(val, sizeof val); break;
        case SET_UPDATE: { char v[64]; os_version(v, sizeof v); snprintf(val, sizeof val, "%s", v); break; }
        case SET_ABOUT: {
            int ch, b = battery_percent(&ch);
            if (b >= 0) snprintf(val, sizeof val, "Battery %d%%", b);
            else snprintf(val, sizeof val, OS_NAME " for RG34XX");
            break;
        }
        }
        draw_text(G.f_med, val, SCREEN_W - 34, y + 9, tc, 2, 400);
    }
    /* scrollbar */
    int track = rows * row_h - 8, bar = track * rows / SET_COUNT;
    int by = y0 + (track - bar) * G.set_top / (SET_COUNT - rows);
    fill_round(SCREEN_W - 10, y0, 4, track, 2, C_PANEL);
    fill_round(SCREEN_W - 10, by, 4, bar, 2, C_ACCENT2);

    const char *hint = "A  select     B  back";
    if (G.set_sel == SET_BRIGHT || G.set_sel == SET_VOL) hint = "LEFT/RIGHT  adjust (hold to go faster)     B  back";
    else if (G.set_sel == SET_THEME || G.set_sel == SET_TZ || G.set_sel == SET_CHARGE || G.set_sel == SET_PLUGGED || G.set_sel == SET_DPAD || G.set_sel == SET_GMENU) hint = "LEFT/RIGHT  change     B  back";
    else if (G.set_sel == SET_WEB) hint = "A  turn on/off     B  back";
    draw_footer(hint);
}

/* on-screen bar when the volume (side buttons) or brightness changes */
static void draw_osd(void) {
    if (!G.osd_kind || SDL_GetTicks() > G.osd_until) return;
    int v = G.osd_kind == 1 ? G.volume : G.bright;
    int w = 300, h = 58, x = (SCREEN_W - w) / 2, y = 60;
    fill_round(x, y, w, h, 14, C_PANEL);
    char lbl[32];
    snprintf(lbl, sizeof lbl, "%s  %d%%", G.osd_kind == 1 ? (v == 0 ? "Muted" : "Volume") : "Brightness", v);
    draw_text(G.f_small, lbl, x + 18, y + 8, C_TEXT, 0, 0);
    fill_round(x + 18, y + 36, w - 36, 8, 4, C_BG);
    if (v > 0) fill_round(x + 18, y + 36, (w - 36) * v / 100, 8, 4, C_ACCENT);
}

static void osd_poll(void) {
    static Uint32 next;
    if (SDL_GetTicks() < next) return;
    next = SDL_GetTicks() + 120;
    if (G.vol_pid > 0) return;              /* our own change is still being applied */
    int v = volume_read();
    if (v != G.volume) { G.volume = v; G.osd_kind = 1; G.osd_until = SDL_GetTicks() + 1500; }
}

static void draw_power(void) {
    /* dim whatever is behind */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 170});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    const char *opts[] = {"Resume", "Sleep", "Reboot", "Power off"};
    int w = 320, h = 60 + 4 * 52, x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2;
    fill_round(x, y, w, h, 20, C_PANEL);
    draw_text(G.f_med, "Menu", SCREEN_W / 2, y + 14, C_ACCENT2, 1, 0);
    for (int i = 0; i < 4; i++) {
        int yy = y + 52 + i * 52;
        if (i == G.power_sel) fill_round(x + 16, yy, w - 32, 44, 12, C_ACCENT);
        draw_text(G.f_med, opts[i], SCREEN_W / 2, yy + 8, i == G.power_sel ? C_DARK : C_TEXT, 1, 0);
    }
}

/* ---------- video lifecycle (released while a game runs) ---------- */
static TTF_Font *open_font(int size) {
    TTF_Font *f = TTF_OpenFont(G.font_path, size);
    if (!f) fprintf(stderr, "ember: font %s: %s\n", G.font_path, TTF_GetError());
    return f;
}

static int video_up(void) {
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "ember: SDL video: %s\n", SDL_GetError());
        return -1;
    }
    Uint32 flags = G.windowed ? SDL_WINDOW_SHOWN : SDL_WINDOW_FULLSCREEN_DESKTOP;
    G.win = SDL_CreateWindow(OS_NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             SCREEN_W, SCREEN_H, flags);
    if (!G.win) { fprintf(stderr, "ember: window: %s\n", SDL_GetError()); return -1; }
    G.ren = SDL_CreateRenderer(G.win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!G.ren) G.ren = SDL_CreateRenderer(G.win, -1, SDL_RENDERER_SOFTWARE);
    if (!G.ren) { fprintf(stderr, "ember: renderer: %s\n", SDL_GetError()); return -1; }
    SDL_RenderSetLogicalSize(G.ren, SCREEN_W, SCREEN_H);
    SDL_ShowCursor(SDL_DISABLE);
    theme_apply(theme_sel);              /* wallpaper and pictures belong to the renderer */
    return 0;
}

static void video_down(void) {
    tcache_clear();
    art_clear();
    icons_clear();
    if (G.wall) SDL_DestroyTexture(G.wall);
    G.wall = NULL;
    if (G.ren) SDL_DestroyRenderer(G.ren);
    if (G.win) SDL_DestroyWindow(G.win);
    G.ren = NULL;
    G.win = NULL;
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

/* ---------- launching ---------- */
/* systems with a multi-player adapter we can switch on */
static int tap_kind(int sys) {
    const char *core = G.systems[sys].core;
    if (!strcmp(core, "snes9x2010")) return 1;
    if (!strcmp(core, "genesis_plus_gx") && !strcmp(G.systems[sys].id, "md")) return 2;
    if (!strcmp(core, "pcsx_rearmed")) return 3;
    return 0;
}

/* EA's Mega Drive sports games use their own 4-Way Play adapter */
static int ea_game(const char *path) {
    static const char *ea[] = {"fifa", "nhl", "madden", "nbalive", "generalchaos", "mutantleague", "rugby",
                               "billwalsh", "pgatour", "jmadden", "pga"};
    char key[56];
    players_key(path, key, sizeof key);
    for (size_t i = 0; i < sizeof ea / sizeof *ea; i++) if (strstr(key, ea[i])) return 1;
    return 0;
}

/* adapter for this game: 0 off, 1 on (Multitap / Team Player), 2 4-Way Play */
static int tap_mode(int sys, const char *rom) {
    int k = tap_kind(sys);
    if (!k) return 0;
    int m = gopt_int(rom, "tap", -1);
    if (m >= 0) return k == 2 ? m : (m > 0);
    if (game_players(sys, rom) < 3) return 0;
    return k == 2 && ea_game(rom) ? 2 : 1;
}

/* set key = "val" in a RetroArch options file (create: make the file if missing) */
static void opt_file_set(const char *file, const char *key, const char *val, int create) {
    FILE *f = fopen(file, "r");
    if (!f && !create) return;
    char *buf = NULL;
    size_t len = 0;
    if (f) {
        char line[1024];
        size_t kl = strlen(key);
        while (fgets(line, sizeof line, f)) {
            if (!strncmp(line, key, kl) && (line[kl] == ' ' || line[kl] == '=')) continue;
            size_t l = strlen(line);
            buf = realloc(buf, len + l + 1);
            memcpy(buf + len, line, l + 1);
            len += l;
        }
        fclose(f);
    }
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s", file);
    char *sl = strrchr(dir, '/');
    if (sl) { *sl = 0; char *s2 = strrchr(dir, '/'); if (s2) { *s2 = 0; mkdir(dir, 0755); *s2 = '/'; } mkdir(dir, 0755); }
    f = fopen(file, "w");
    if (f) {
        if (buf) fputs(buf, f);
        fprintf(f, "%s = \"%s\"\n", key, val);
        fclose(f);
    }
    free(buf);
}

static unsigned col_argb(Col c) { return 0xFF000000u | (unsigned)c.r << 16 | (unsigned)c.g << 8 | c.b; }

/* menu settings for RetroArch; the RGUI colours go in their own small file */
static void write_menu_cfg(FILE *f) {
    int m = game_menu();
    if (GAME_MENUS[m].ozone >= 0) {
        fprintf(f, "menu_driver = \"ozone\"\nozone_menu_color_theme = \"%d\"\n", GAME_MENUS[m].ozone);
        return;
    }
    const Theme *t = &THEMES[theme_sel];
    char preset[PATH_LEN];
    if (t->src[0]) snprintf(preset, sizeof preset, "%s", t->src);
    else {
        snprintf(preset, sizeof preset, "/tmp/ember-rgui.cfg");
        FILE *r = fopen(preset, "w");
        if (r) {
            Col border = col_mix(t->bg, t->accent, 35);
            fprintf(r, "rgui_entry_normal_color = \"0x%08X\"\nrgui_entry_hover_color = \"0x%08X\"\n"
                       "rgui_title_color = \"0x%08X\"\nrgui_bg_dark_color = \"0x%08X\"\nrgui_bg_light_color = \"0x%08X\"\n"
                       "rgui_border_dark_color = \"0x%08X\"\nrgui_border_light_color = \"0x%08X\"\n"
                       "rgui_shadow_color = \"0xFF000000\"\nrgui_particle_color = \"0x%08X\"\n",
                    col_argb(t->text), col_argb(t->accent), col_argb(t->accent2), col_argb(t->bg),
                    col_argb(col_mix(t->bg, t->text, 4)), col_argb(border), col_argb(border), col_argb(t->dim));
            fclose(r);
        }
    }
    fprintf(f, "menu_driver = \"rgui\"\nrgui_menu_color_theme = \"0\"\nrgui_menu_theme_preset = \"%s\"\n"
               "rgui_aspect_ratio_lock = \"0\"\nrgui_background_filler_thickness_enable = \"false\"\n"
               "rgui_border_filler_thickness_enable = \"false\"\n", preset);
}

static void write_launch_cfg(int sys, const char *rom, const Net *net, const char *cfg) {
    int tap = tap_mode(sys, rom), kind = tap_kind(sys);
    int p1 = 1, p2 = 1;                                   /* RETRO_DEVICE_JOYPAD */
    if (kind == 1 && tap) p2 = (1 << 8) | 1;               /* SNES Multitap in port 2 */
    if (kind == 2 && tap == 1) p1 = (6 << 8) | 1;          /* Team Player in port 1 */
    if (kind == 2 && tap == 2) p1 = (4 << 8) | 1;          /* EA 4-Way Play */
    if (kind == 3) {
        /* PlayStation multitap is a core option: per-game options file */
        const char *b = strrchr(rom, '/');
        char name[256], opt[PATH_LEN + 300];
        snprintf(name, sizeof name, "%s", b ? b + 1 : rom);
        char *dot = strrchr(name, '.');
        if (dot) *dot = 0;
        snprintf(opt, sizeof opt, "%s/PCSX-ReARMed/%s.opt", G.ra_config_dir, name);
        opt_file_set(opt, "pcsx_rearmed_multitap", tap ? "port 1" : "disabled", tap);
    }
    char nick[64];
    netplay_name(nick, sizeof nick);
    for (char *c = nick; *c; c++) if (*c == '"' || *c == '\\') *c = '_';
    FILE *f = fopen(cfg, "w");
    if (!f) return;
    fprintf(f, "input_max_users = \"5\"\n"
               "input_player1_device_reservation_type = \"1\"\n"
               "input_player1_reserved_device = \"H700 Gamepad\"\n"
               "input_libretro_device_p1 = \"%d\"\ninput_libretro_device_p2 = \"%d\"\n"
               "menu_swap_ok_cancel_buttons = \"false\"\n"     /* A confirms, B goes back, like the launcher */
               "netplay_nickname = \"%s\"\n"
               "netplay_public_announce = \"%s\"\n"
               "netplay_use_mitm_server = \"%s\"\n",
            p1, p2, nick, net && net->mode == NET_HOST_INTERNET ? "true" : "false",
            net && net->mode == NET_HOST_INTERNET ? "true" : "false");
    write_menu_cfg(f);
    fclose(f);
}

/* full-screen message (used just before a netplay game starts) */
static void splash(const char *title, const char *l1, const char *l2, Uint32 ms) {
    if (!G.ren) return;
    SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(G.ren);
    draw_text(G.f_med, title, SCREEN_W / 2, 150, C_ACCENT2, 1, SCREEN_W - 60);
    if (l1) draw_text(G.f_small, l1, SCREEN_W / 2, 210, C_TEXT, 1, SCREEN_W - 60);
    if (l2) draw_text(G.f_small, l2, SCREEN_W / 2, 245, C_DIM, 1, SCREEN_W - 60);
    SDL_RenderPresent(G.ren);
    SDL_Delay(ms);
}

static void launch_net(int sys_idx, const char *rom, const Net *net) {
    System *s = &G.systems[sys_idx];
    push_recent(s->id, rom);
    fprintf(stderr, "ember: launching %s with %s (netplay %d)\n", rom, s->core, net ? (int)net->mode : 0);

    const char *cfg = env_or("EMBER_LAUNCH_CFG", "/tmp/ember-launch.cfg");
    write_launch_cfg(sys_idx, rom, net, cfg);
    /* d-pad filter for this game (ember-padd) */
    const char *dpad_run = env_or("EMBER_DPAD_RUN", "/run/ember-dpad");
    int dm = gopt_int(rom, "dpad", -1);
    if (dm < 0 || dm > 3) dm = pref_int("dpad_filter", 0);
    write_int_file(dpad_run, dm);

    if (net && net->mode == NET_HOST_INTERNET) {
        char nick[64], l1[160];
        netplay_name(nick, sizeof nick);
        snprintf(l1, sizeof l1, "Friends find you in RetroArch's netplay lobby as \"%s\".", nick);
        splash("Hosting online", l1, "They need the same game file and core. Press SELECT + START to stop.", 3500);
    } else if (net && net->mode == NET_HOST_LAN) {
        char l1[160];
        snprintf(l1, sizeof l1, "On this Wi-Fi, others choose Join > Enter an address and type %s", G.wip[0] ? G.wip : "this device's address");
        splash("Hosting on this Wi-Fi", l1, "They need the same game file. Press SELECT + START to stop.", 3500);
    } else if (net && net->mode == NET_JOIN) {
        splash("Joining...", net->ip, NULL, 1200);
    }

    video_down();
    close_pads();

    char *argv[16];
    int ac = 0;
    char port[16];
    argv[ac++] = G.run_cmd;
    argv[ac++] = s->core;
    argv[ac++] = (char *)rom;
    argv[ac++] = s->id;
    argv[ac++] = "--appendconfig";
    argv[ac++] = (char *)cfg;
    if (net && (net->mode == NET_HOST_INTERNET || net->mode == NET_HOST_LAN)) argv[ac++] = "--host";
    if (net && net->mode == NET_JOIN) {
        argv[ac++] = "--connect";
        argv[ac++] = (char *)net->ip;
        snprintf(port, sizeof port, "%d", net->port > 0 ? net->port : 55435);
        argv[ac++] = "--port";
        argv[ac++] = port;
        if (net->session[0]) { argv[ac++] = "--mitm-session"; argv[ac++] = (char *)net->session; }
    }
    argv[ac] = NULL;

    pid_t pid = fork();
    if (pid == 0) {
        execvp(G.run_cmd, argv);
        fprintf(stderr, "ember: exec %s: %s\n", G.run_cmd, strerror(errno));
        _exit(127);
    }
    int status = 0;
    if (pid > 0) waitpid(pid, &status, 0);
    unlink(dpad_run);

    if (video_up() != 0) { G.running = 0; return; }
    open_pads();
    G.held = A_NONE;
    if (pid < 0 || (WIFEXITED(status) && WEXITSTATUS(status) == 127))
        toast("Could not start the emulator");
    else if (WIFEXITED(status) && WEXITSTATUS(status) != 0)
        toast("Emulator exited with an error");
}

static void launch(int sys_idx, const char *rom) { launch_net(sys_idx, rom, NULL); }

/* ---------- screen logic ---------- */
static void open_system(int sys) {
    G.cur_sys = sys;
    G.list_kind = T_SYS;
    if (!G.roms) G.roms = calloc(MAX_ROMS, sizeof(Rom));
    G.nroms = scan_system(&G.systems[G.cur_sys], G.roms, MAX_ROMS);
    G.game_sel = G.game_top = 0;
    G.screen = SCR_GAMES;
}

static void open_collection(enum TileKind kind) {
    G.list_kind = kind;
    G.cur_sys = -1;
    if (!G.roms) G.roms = calloc(MAX_ROMS, sizeof(Rom));
    G.nroms = coll_build(kind, G.roms, MAX_ROMS);
    G.coll_count[kind] = G.nroms;
    G.game_sel = G.game_top = 0;
    G.screen = SCR_GAMES;
}

static void players_refresh(int online);

static void rescan(void) {
    themes_load();
    theme_load_saved();
    tcache_clear();
    refresh_systems();
    load_recent();
    players_refresh(0);
    toast("Games rescanned");
}

/* re-read gamelist.xml player counts (and with online, libretro's lists) */
static void players_refresh(int online) {
    if (G.players_pid > 0) return;
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        if (online) execlp("ember-players", "ember-players", "--online", (char *)NULL);
        else execlp("ember-players", "ember-players", (char *)NULL);
        _exit(127);
    }
    if (pid > 0) G.players_pid = pid;
}

static void players_reap(void) {
    if (G.players_pid > 0 && waitpid(G.players_pid, NULL, WNOHANG) == G.players_pid) {
        G.players_pid = 0;
        players_check();
    }
}

/* ---------- favourites ---------- */
static void toggle_fav(int sys, const char *path) {
    int on = !is_fav(path);
    gopt_set(path, "fav", on ? G.systems[sys].id : NULL);
    G.coll_count[T_FAV] += on ? 1 : -1;
    toast(on ? "Added to Favorites" : "Removed from Favorites");
}

/* Y in a game list: toggle, keep the cursor on the same game */
static void list_toggle_fav(void) {
    if (!G.nroms) return;
    Rom *r = &G.roms[G.game_sel];
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s", r->path);
    toggle_fav(r->sys, path);
    r->fav = !r->fav;
    if (G.list_kind == T_FAV && !r->fav) {
        memmove(r, r + 1, sizeof *r * (size_t)(G.nroms - G.game_sel - 1));
        G.nroms--;
        if (G.game_sel >= G.nroms && G.game_sel > 0) G.game_sel--;
        return;
    }
    if (G.list_kind == T_SYS) {
        qsort(G.roms, (size_t)G.nroms, sizeof *G.roms, cmp_rom_fav);
        for (int i = 0; i < G.nroms; i++) if (!strcmp(G.roms[i].path, path)) G.game_sel = i;
    }
}

/* ---------- game options menu (X on a game) ---------- */
enum { GM_PLAY, GM_FAV, GM_HOST_NET, GM_HOST_LAN, GM_JOIN, GM_PLAYERS, GM_DPAD, GM_TAP };

static void gmenu_open(int sys, const char *path) {
    G.gm_sys = sys;
    snprintf(G.gm_path, sizeof G.gm_path, "%s", path);
    const char *b = strrchr(path, '/');
    make_label(b ? b + 1 : path, G.gm_label, sizeof G.gm_label);
    G.gm_n = 0;
    int items[] = {GM_PLAY, GM_FAV, GM_HOST_NET, GM_HOST_LAN, GM_JOIN, GM_PLAYERS, GM_DPAD};
    int port = !strcmp(G.systems[sys].core, "port");      /* no netplay for ports */
    for (size_t i = 0; i < sizeof items / sizeof *items; i++)
        if (!port || (items[i] != GM_HOST_NET && items[i] != GM_HOST_LAN && items[i] != GM_JOIN)) G.gm_items[G.gm_n++] = items[i];
    if (tap_kind(sys)) G.gm_items[G.gm_n++] = GM_TAP;
    G.gm_sel = 0;
    G.gm_ret = G.screen;
    G.screen = SCR_GMENU;
}

static void gm_value(int item, char *out, size_t n) {
    out[0] = 0;
    switch (item) {
    case GM_PLAYERS: {
        int o = gopt_int(G.gm_path, "players", 0);
        int pl = game_players(G.gm_sys, G.gm_path);
        if (o > 0) snprintf(out, n, "< %d >", o);
        else if (pl > 0) snprintf(out, n, "< Auto: %d >", pl);
        else snprintf(out, n, "< Auto: unknown >");
        break;
    }
    case GM_DPAD: {
        int m = gopt_int(G.gm_path, "dpad", -1);
        if (m < 0 || m > 3) snprintf(out, n, "< Default: %s >", DPAD_NAMES[pref_int("dpad_filter", 0) & 3]);
        else snprintf(out, n, "< %s >", DPAD_NAMES[m]);
        break;
    }
    case GM_TAP: {
        int k = tap_kind(G.gm_sys), m = gopt_int(G.gm_path, "tap", -1), eff = tap_mode(G.gm_sys, G.gm_path);
        const char *nm = eff == 0 ? "Off" : k == 2 ? (eff == 2 ? "4-Way Play" : "Team Player") : "On";
        snprintf(out, n, m < 0 ? "< Auto: %s >" : "< %s >", nm);
        break;
    }
    }
}

static const char *gm_name(int item) {
    switch (item) {
    case GM_PLAY: return "Play";
    case GM_FAV: return is_fav(G.gm_path) ? "Remove from Favorites" : "Add to Favorites";
    case GM_HOST_NET: return "Host online game";
    case GM_HOST_LAN: return "Host on this Wi-Fi";
    case GM_JOIN: return "Join a game";
    case GM_PLAYERS: return "Players";
    case GM_DPAD: return "D-pad filter";
    case GM_TAP: return tap_kind(G.gm_sys) == 2 ? "4-player adapter" : "Multitap";
    }
    return "";
}

static void draw_gmenu(void) {
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 170});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    int row = 42, w = 600, h = 64 + G.gm_n * row + 8, x = (SCREEN_W - w) / 2, y = (SCREEN_H - 34 - h) / 2;
    fill_round(x, y, w, h, 18, C_PANEL);
    draw_text(G.f_med, G.gm_label, SCREEN_W / 2, y + 14, C_ACCENT2, 1, w - 40);
    char val[64];
    for (int i = 0; i < G.gm_n; i++) {
        int yy = y + 56 + i * row, sel = i == G.gm_sel;
        if (sel) fill_round(x + 12, yy, w - 24, row - 4, 10, C_ACCENT);
        Col tc = sel ? C_DARK : C_TEXT;
        draw_text(G.f_med, gm_name(G.gm_items[i]), x + 30, yy + 6, tc, 0, 300);
        gm_value(G.gm_items[i], val, sizeof val);
        if (val[0]) draw_text(G.f_med, val, x + w - 30, yy + 6, sel ? C_DARK : C_DIM, 2, 300);
    }
    int it = G.gm_items[G.gm_sel];
    draw_footer(it == GM_PLAYERS || it == GM_DPAD || it == GM_TAP ? "LEFT/RIGHT  change     B  close"
                                                                 : "A  select     B  close");
}

static void join_open(void);

static void gm_change(int item, int d) {
    char v[16];
    if (item == GM_PLAYERS) {
        int o = gopt_int(G.gm_path, "players", 0) + d;     /* 0 = auto, 1..8 */
        if (o < 0) o = 8;
        if (o > 8) o = 0;
        snprintf(v, sizeof v, "%d", o);
        gopt_set(G.gm_path, "players", o ? v : NULL);
        G.coll_dirty = 1;
    } else if (item == GM_DPAD) {
        int m = gopt_int(G.gm_path, "dpad", -1) + d;        /* -1 = default, 0..3 */
        if (m < -1) m = 3;
        if (m > 3) m = -1;
        snprintf(v, sizeof v, "%d", m);
        gopt_set(G.gm_path, "dpad", m >= 0 ? v : NULL);
    } else if (item == GM_TAP) {
        int max = tap_kind(G.gm_sys) == 2 ? 2 : 1;
        int m = gopt_int(G.gm_path, "tap", -1) + d;         /* -1 = auto */
        if (m < -1) m = max;
        if (m > max) m = -1;
        snprintf(v, sizeof v, "%d", m);
        gopt_set(G.gm_path, "tap", m >= 0 ? v : NULL);
    }
}

static void gm_select(void) {
    int it = G.gm_items[G.gm_sel];
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s", G.gm_path);
    switch (it) {
    case GM_PLAY: G.screen = G.gm_ret; launch(G.gm_sys, path); break;
    case GM_FAV:
        if (G.gm_ret == SCR_GAMES && G.nroms && !strcmp(G.roms[G.game_sel].path, path)) list_toggle_fav();
        else toggle_fav(G.gm_sys, path);
        break;
    case GM_HOST_NET: case GM_HOST_LAN: {
        if (!G.wip[0]) { toast("Connect to Wi-Fi first"); break; }
        Net net = {it == GM_HOST_NET ? NET_HOST_INTERNET : NET_HOST_LAN, "", 0, ""};
        G.screen = G.gm_ret;
        launch_net(G.gm_sys, path, &net);
        break;
    }
    case GM_JOIN:
        if (!G.wip[0]) { toast("Connect to Wi-Fi first"); break; }
        join_open();
        break;
    default: gm_change(it, 1); break;
    }
}

/* ---------- joining a netplay game ---------- */
static void norm_alnum(const char *in, char *out, size_t n) {
    size_t j = 0;
    for (; *in && j + 1 < n; in++) if (isalnum((unsigned char)*in)) out[j++] = (char)tolower((unsigned char)*in);
    out[j] = 0;
}

static void lobby_fetch(void) {
    if (G.lobby_pid > 0) return;
    G.join_state = 0;
    unlink("/tmp/ember-lobby.tsv");
    pid_t pid = fork();
    if (pid == 0) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
        execlp("ember-netplay", "ember-netplay", "lobby", "/tmp/ember-lobby.tsv", (char *)NULL);
        _exit(127);
    }
    if (pid > 0) G.lobby_pid = pid;
}

/* hosts for this game and core, joinable ones first */
static void lobby_load(void) {
    G.nhosts = 0;
    FILE *f = fopen("/tmp/ember-lobby.tsv", "r");
    if (!f) { G.join_state = -1; return; }
    char want_core[64], want_key[56], crc[16];
    norm_alnum(G.systems[G.gm_sys].core, want_core, sizeof want_core);
    players_key(G.gm_path, want_key, sizeof want_key);
    snprintf(crc, sizeof crc, "%08lX", content_crc(G.gm_path));
    char line[1024];
    while (fgets(line, sizeof line, f) && G.nhosts < 64) {
        line[strcspn(line, "\r\n")] = 0;
        char *col[12] = {0};
        int nc = 0;
        for (char *p = line; nc < 12; ) {
            col[nc++] = p;
            char *t = strchr(p, '\t');
            if (!t) break;
            *t = 0;
            p = t + 1;
        }
        if (nc < 12) continue;
        char core[64], gkey[56];
        norm_alnum(col[0], core, sizeof core);
        if (strcmp(core, want_core)) continue;
        players_key(col[2], gkey, sizeof gkey);
        if (strcasecmp(col[1], crc) && strcmp(gkey, want_key)) continue;
        Host *h = &G.hosts[G.nhosts++];
        snprintf(h->game, sizeof h->game, "%s", col[2]);
        snprintf(h->user, sizeof h->user, "%s", col[3]);
        snprintf(h->country, sizeof h->country, "%s", col[4]);
        h->password = !strcmp(col[10], "true");
        if (col[9][0] && col[7][0]) {               /* through a relay */
            snprintf(h->ip, sizeof h->ip, "%s", col[7]);
            h->port = atoi(col[8]);
            snprintf(h->session, sizeof h->session, "%s", col[9]);
            h->joinable = !h->password;
        } else {
            snprintf(h->ip, sizeof h->ip, "%s", col[5]);
            h->port = atoi(col[6]);
            h->session[0] = 0;
            h->joinable = !strcmp(col[11], "true") && !h->password;
        }
    }
    fclose(f);
    G.join_state = 1;
}

static void lobby_reap(void) {
    int st;
    if (G.lobby_pid > 0 && waitpid(G.lobby_pid, &st, WNOHANG) == G.lobby_pid) {
        G.lobby_pid = 0;
        if (WIFEXITED(st) && WEXITSTATUS(st) == 0) lobby_load();
        else G.join_state = -1;
    }
}

static void join_open(void) {
    G.screen = SCR_JOIN;
    G.join_sel = G.join_top = 0;
    G.nhosts = 0;
    lobby_fetch();
}

static void draw_join(void) {
    char t[300];
    snprintf(t, sizeof t, "Join: %s", G.gm_label);
    draw_header(t);
    int row_h = 44, y0 = 58, rows = 7;
    int count = 1 + G.nhosts;
    if (G.join_sel < G.join_top) G.join_top = G.join_sel;
    if (G.join_sel >= G.join_top + rows) G.join_top = G.join_sel - rows + 1;
    for (int r = 0; r < rows && G.join_top + r < count; r++) {
        int i = G.join_top + r, y = y0 + r * row_h, sel = i == G.join_sel;
        fill_round(12, y, SCREEN_W - 24, row_h - 6, 10, sel ? C_ACCENT : C_PANEL);
        Col tc = sel ? C_DARK : C_TEXT;
        if (i == 0) {
            draw_text(G.f_med, "Enter an address...", 30, y + 7, tc, 0, 0);
            draw_text(G.f_small, "someone on your Wi-Fi", SCREEN_W - 30, y + 11, sel ? C_DARK : C_DIM, 2, 0);
            continue;
        }
        Host *h = &G.hosts[i - 1];
        snprintf(t, sizeof t, "%s%s%s%s", h->user, h->country[0] ? "  (" : "", h->country, h->country[0] ? ")" : "");
        draw_text(G.f_med, t, 30, y + 7, h->joinable ? tc : C_DIM, 0, 400);
        draw_text(G.f_small, h->password ? "password" : !h->joinable ? "can't be reached" : h->session[0] ? "via relay" : "direct",
                  SCREEN_W - 30, y + 11, sel ? C_DARK : C_DIM, 2, 0);
    }
    const char *msg = G.join_state == 0 ? "Looking for people hosting this game..."
                    : G.join_state < 0 ? "Couldn't reach the online lobby. Check Wi-Fi, then press Y."
                    : G.nhosts == 0 ? "No one is hosting this game online right now. Press Y to look again."
                    : "Hosts need the same game file and emulator core as you.";
    draw_text(G.f_small, msg, SCREEN_W / 2, y0 + rows * row_h + 10, C_DIM, 1, SCREEN_W - 40);
    draw_footer("A  join     Y  refresh     B  back");
}

static void join_go(const char *ip, int port, const char *session) {
    Net net = {NET_JOIN, "", port, ""};
    snprintf(net.ip, sizeof net.ip, "%s", ip);
    snprintf(net.session, sizeof net.session, "%s", session ? session : "");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s", G.gm_path);
    G.screen = G.gm_ret;
    launch_net(G.gm_sys, path, &net);
}

/* ---------- Settings > Home screen ---------- */
static void draw_homeset(void) {
    draw_header("Home screen");
    for (int i = 0; i < 4; i++) {
        int y = 62 + i * 54, sel = i == G.homeset_sel;
        fill_round(12, y, SCREEN_W - 28, 46, 12, sel ? C_ACCENT : C_PANEL);
        draw_text(G.f_med, HOME_NAME[i], 30, y + 9, sel ? C_DARK : C_TEXT, 0, 0);
        draw_text(G.f_med, G.home_flags[i] ? "Shown" : "Hidden", SCREEN_W - 34, y + 9, sel ? C_DARK : C_DIM, 2, 0);
    }
    draw_text(G.f_small, "2 Players and 3-4 Players list every game that many people can play together.",
              30, 62 + 4 * 54 + 8, C_DIM, 0, SCREEN_W - 60);
    draw_text(G.f_small, "Bluetooth or USB controllers become players 2, 3 and 4.", 30, 62 + 4 * 54 + 34, C_DIM, 0, SCREEN_W - 60);
    draw_footer("A  show/hide     B  back");
}

static void homeset_toggle(int i) {
    G.home_flags[i] = !G.home_flags[i];
    pref_set_int(HOME_PREF[i], G.home_flags[i]);
    G.coll_dirty = 1;
    build_tiles();
}

static void power_action(int which) {
    if (which == 0) { G.screen = SCR_HOME; return; }
    if (which == 1) {                       /* sleep: ember-hwd does the work */
        char *argv[] = {"ember-sleep", NULL};
        run_quiet(argv);
        return;
    }
    video_down();
    sync();
    if (system(which == 2 ? "reboot" : "poweroff") != 0) { /* desktop */ }
    G.running = 0;
}

static void open_wifi(void) {
    G.screen = SCR_WIFI;
    G.wifi_sel = 0;
    G.wifi_top = 0;
    wifi_refresh(1);            /* know the real on/off state before any input */
    G.wifi_poll_at = SDL_GetTicks() + 2000;
    G.wifi_scan_at = 0;
}

static void open_bt(void) {
    G.screen = SCR_BT;
    G.bt_sel = 0;
    G.bt_top = 0;
    bt_refresh(1);
    G.bt_poll_at = SDL_GetTicks() + 2000;
}

static void settings_change(int d) {
    switch (G.set_sel) {
    case SET_BRIGHT: if (G.bright >= 0) { brightness_set(G.bright + d); } break;
    case SET_VOL: volume_set(G.volume + d); break;
    case SET_TZ: tz_step(d); break;
    case SET_THEME:
        theme_apply(theme_sel + d);
        tcache_clear();
        pref_set_int("ember/theme", theme_sel < NBUILTIN ? theme_sel : 0);
        pref_set_str("ember/theme_name", THEMES[theme_sel].name);
        break;
    case SET_CHARGE: {
        int lim = pref_int("charge_limit", 100), k = 0;
        for (int i = 0; i < NCHARGE; i++) if (CHARGE_LIMITS[i] == lim) k = i;
        k = (k + NCHARGE + d) % NCHARGE;
        pref_set_int("charge_limit", CHARGE_LIMITS[k]);
        if (CHARGE_LIMITS[k] < 100) {
            char m[64];
            snprintf(m, sizeof m, "Charging stops at %d%%", CHARGE_LIMITS[k]);
            toast(m);
        }
        break;
    }
    case SET_GMENU:
        pref_set_int("ember/game_menu", (game_menu() + NGAME_MENUS + d) % NGAME_MENUS);
        break;
    case SET_DPAD: {
        int m = ((pref_int("dpad_filter", 0) & 3) + 4 + d) % 4;
        pref_set_int("dpad_filter", m);
        static const char *what[4] = {"D-pad filter off", "Light: ignores brief false diagonals",
                                      "Strong: diagonals must be held a moment", "4-way: no diagonals at all"};
        toast(what[m]);
        break;
    }
    case SET_PLUGGED: {
        int on = !pref_int("charge_bypass", 0);
        pref_set_int("charge_bypass", on);
        toast(on ? "Plugged in: runs from the charger, battery rests" : "Plugged in: charges the battery");
        break;
    }
    }
}

static void settings_select(void) {
    switch (G.set_sel) {
    case SET_WIFI: open_wifi(); break;
    case SET_BT: open_bt(); break;
    case SET_WEB: {
        int on = !pref_int("webshare", 0);
        char *argv[] = {"ember-webshare", on ? "on" : "off", NULL};
        run_quiet(argv);
        pref_set_int("webshare", on);
        if (on && !G.wip[0]) toast("Turn on Wi-Fi to use the companion app");
        else if (on) { char m[96]; snprintf(m, sizeof m, "Open http://%s in a browser", G.wip); toast(m); }
        break;
    }
    case SET_RA: ra_load(); G.ra_sel = 0; G.screen = SCR_CHEEVOS; break;
    case SET_PLUGGED: case SET_DPAD: case SET_GMENU: settings_change(1); break;
    case SET_HOME: G.homeset_sel = 0; G.screen = SCR_HOMESET; break;
    case SET_BATHIST: G.screen = SCR_BATHIST; break;
    case SET_NICK: { char n[64]; pref_str("ember/netplay_name", n, sizeof n); kb_open("Netplay name", KB_NICK, n); break; }
    case SET_ART: if (G.scrape_pid <= 0) scrape_start(); break;
    case SET_PORTMASTER: pm_start(); break;
    case SET_RESCAN: rescan(); break;
    case SET_UPDATE: update_open(); break;
    case SET_ABOUT: G.about_scroll = 0; G.screen = SCR_ABOUT; break;
    }
}

static void handle(enum Action a) {
    static enum Screen before_power = SCR_HOME;
    if (a == A_NONE) return;
    if (a == A_QUIT) { G.running = 0; return; }

    if (G.screen == SCR_KEYBOARD && a == A_MENU) { kb_done(); return; }
    if (G.screen != SCR_POWER && a == A_MENU) {
        before_power = G.screen;
        G.screen = SCR_POWER;
        G.power_sel = 0;
        return;
    }

    switch (G.screen) {
    case SCR_HOME: {
        int n = home_count();
        if (a == A_LEFT || a == A_PGUP) G.home_sel = (G.home_sel + n - 1) % n;
        if (a == A_RIGHT || a == A_PGDN) G.home_sel = (G.home_sel + 1) % n;
        if (a == A_OK && n > 0) {
            Tile *t = &G.tiles[G.home_sel];
            switch (t->kind) {
            case T_SYS: open_system(t->sys); break;
            case T_RECENT: load_recent(); G.recent_sel = 0; G.screen = SCR_RECENT; break;
            case T_FAV: case T_MULTI: case T_PARTY: open_collection(t->kind); break;
            default: G.set_sel = 0; G.screen = SCR_SETTINGS; G.wifi_poll_at = 0; break;
            }
        }
        break;
    }
    case SCR_GAMES:
        if (a == A_UP && G.game_sel > 0) G.game_sel--;
        if (a == A_DOWN && G.game_sel < G.nroms - 1) G.game_sel++;
        if (a == A_LEFT || a == A_PGUP) { G.game_sel -= 9; if (G.game_sel < 0) G.game_sel = 0; }
        if (a == A_RIGHT || a == A_PGDN) { G.game_sel += 9; if (G.game_sel > G.nroms - 1) G.game_sel = G.nroms - 1; }
        if (G.game_sel < 0) G.game_sel = 0;
        if (a == A_OK && G.nroms > 0) {
            char path[PATH_LEN];
            snprintf(path, sizeof path, "%s", G.roms[G.game_sel].path);
            launch(G.roms[G.game_sel].sys, path);
        }
        if (a == A_X && G.nroms > 0) gmenu_open(G.roms[G.game_sel].sys, G.roms[G.game_sel].path);
        if (a == A_Y) list_toggle_fav();
        if (a == A_BACK) { G.screen = SCR_HOME; G.coll_dirty = 1; }
        break;
    case SCR_GMENU:
        if (a == A_UP) G.gm_sel = (G.gm_sel + G.gm_n - 1) % G.gm_n;
        if (a == A_DOWN) G.gm_sel = (G.gm_sel + 1) % G.gm_n;
        if (a == A_LEFT || a == A_RIGHT) gm_change(G.gm_items[G.gm_sel], a == A_RIGHT ? 1 : -1);
        if (a == A_OK) gm_select();
        if (a == A_BACK || a == A_X) G.screen = G.gm_ret;
        break;
    case SCR_JOIN:
        if (a == A_UP && G.join_sel > 0) G.join_sel--;
        if (a == A_DOWN && G.join_sel < G.nhosts) G.join_sel++;
        if (a == A_Y) { G.join_sel = 0; lobby_fetch(); }
        if (a == A_OK) {
            if (G.join_sel == 0) {
                char last[64];
                pref_str("ember/netplay_last", last, sizeof last);
                kb_open("Join by address", KB_NETIP, last);
            } else {
                Host *h = &G.hosts[G.join_sel - 1];
                if (h->password) toast("That game needs a password");
                else if (!h->joinable) toast("That host can't be reached from the internet");
                else join_go(h->ip, h->port, h->session);
            }
        }
        if (a == A_BACK) G.screen = SCR_GMENU;
        break;
    case SCR_BATHIST:
        if (a == A_LEFT) bathist_days = bathist_days == 1 ? 30 : bathist_days == 7 ? 1 : 7;
        if (a == A_RIGHT) bathist_days = bathist_days == 1 ? 7 : bathist_days == 7 ? 30 : 1;
        if (a == A_BACK || a == A_OK) G.screen = SCR_SETTINGS;
        break;
    case SCR_HOMESET:
        if (a == A_UP) G.homeset_sel = (G.homeset_sel + 3) % 4;
        if (a == A_DOWN) G.homeset_sel = (G.homeset_sel + 1) % 4;
        if (a == A_OK || a == A_LEFT || a == A_RIGHT) homeset_toggle(G.homeset_sel);
        if (a == A_BACK) G.screen = SCR_SETTINGS;
        break;
    case SCR_RECENT:
        if (a == A_X && G.nrecent > 0) {
            int si = find_system(G.recent[G.recent_sel].sys);
            if (si >= 0) gmenu_open(si, G.recent[G.recent_sel].path);
        }
        if (a == A_Y && G.nrecent > 0) {
            int si = find_system(G.recent[G.recent_sel].sys);
            if (si >= 0) toggle_fav(si, G.recent[G.recent_sel].path);
        }
        if (a == A_UP && G.recent_sel > 0) G.recent_sel--;
        if (a == A_DOWN && G.recent_sel < G.nrecent - 1) G.recent_sel++;
        if (a == A_OK && G.nrecent > 0) {
            int si = find_system(G.recent[G.recent_sel].sys);
            if (si >= 0) {
                char path[PATH_LEN];
                snprintf(path, sizeof path, "%s", G.recent[G.recent_sel].path);
                launch(si, path);
                G.recent_sel = 0;
            }
        }
        if (a == A_BACK) G.screen = SCR_HOME;
        break;
    case SCR_SETTINGS:
        if (a == A_UP) G.set_sel = (G.set_sel + SET_COUNT - 1) % SET_COUNT;
        if (a == A_DOWN) G.set_sel = (G.set_sel + 1) % SET_COUNT;
        if (a == A_PGUP) G.set_sel = G.set_sel > 6 ? G.set_sel - 7 : 0;
        if (a == A_PGDN) G.set_sel = G.set_sel + 7 < SET_COUNT ? G.set_sel + 7 : SET_COUNT - 1;
        if (a == A_LEFT || a == A_RIGHT) settings_change(a == A_RIGHT ? 1 : -1);
        if (a == A_OK) settings_select();
        if (a == A_BACK) G.screen = SCR_HOME;
        break;
    case SCR_BT:
        if (a == A_UP && G.bt_sel > 0) G.bt_sel--;
        if (a == A_DOWN && G.bt_on && G.bt_sel < G.nbts) G.bt_sel++;
        if (G.bt_sel == 0 && (a == A_OK || a == A_LEFT || a == A_RIGHT)) {
            if (a == A_OK || (a == A_RIGHT) != G.bt_on) {
                G.bt_on = !G.bt_on;
                bt_background(G.bt_on ? "on" : "off", NULL, G.bt_on ? "Turning on..." : "Turning off...");
                if (G.bt_on) G.bt_poll_at = SDL_GetTicks() + 3000;
            }
        } else if (G.bt_sel > 0 && G.bt_sel <= G.nbts) {
            int i = G.bt_sel - 1;
            char busy[80];
            if (a == A_OK) {
                if (!G.bts[i].paired) {
                    snprintf(busy, sizeof busy, "Pairing with %s...", G.bts[i].name);
                    bt_background("pair", G.bts[i].mac, busy);
                } else if (G.bts[i].connected) {
                    snprintf(busy, sizeof busy, "Disconnecting %s...", G.bts[i].name);
                    bt_background("disconnect", G.bts[i].mac, busy);
                } else {
                    snprintf(busy, sizeof busy, "Connecting %s...", G.bts[i].name);
                    bt_background("connect", G.bts[i].mac, busy);
                }
            }
            if (a == A_X && G.bts[i].paired) {
                char *argv[] = {G.bt_cmd, "forget", G.bts[i].mac, NULL};
                run_quiet(argv);
                G.bt_poll_at = 0;
                toast("Device forgotten");
            }
        }
        if (a == A_Y && G.bt_on) {
            char *argv[] = {G.bt_cmd, "scan", NULL};
            run_quiet(argv);
            G.bt_poll_at = SDL_GetTicks() + 1500;
            toast("Searching for 20 seconds");
        }
        if (a == A_BACK) G.screen = SCR_SETTINGS;
        break;
    case SCR_ABOUT:
        if (a == A_UP) G.about_scroll--;
        if (a == A_DOWN) G.about_scroll++;
        if (a == A_BACK || a == A_OK) G.screen = SCR_SETTINGS;
        break;
    case SCR_CHEEVOS:
        if (a == A_UP) G.ra_sel = (G.ra_sel + RA_COUNT - 1) % RA_COUNT;
        if (a == A_DOWN) G.ra_sel = (G.ra_sel + 1) % RA_COUNT;
        if (G.ra_sel == RA_ENABLE && (a == A_OK || a == A_LEFT || a == A_RIGHT)) {
            G.ra_on = a == A_OK ? !G.ra_on : a == A_RIGHT;
            ra_set("cheevos_enable", G.ra_on ? "true" : "false");
        }
        if (G.ra_sel == RA_HARDCORE && (a == A_OK || a == A_LEFT || a == A_RIGHT)) {
            G.ra_hardcore = a == A_OK ? !G.ra_hardcore : a == A_RIGHT;
            ra_set("cheevos_hardcore_mode_enable", G.ra_hardcore ? "true" : "false");
        }
        if (a == A_OK && G.ra_sel == RA_USER) kb_open("RetroAchievements username", KB_RA_USER, G.ra_user);
        if (a == A_OK && G.ra_sel == RA_PASS) kb_open("RetroAchievements password", KB_RA_PASS, NULL);
        if (a == A_BACK) G.screen = SCR_SETTINGS;
        break;
    case SCR_UPDATE:
        if (a == A_OK && !strncmp(G.upd_state, "ready", 5)) {
            draw_installing();
            char *argv[] = {"ember-update", "install", NULL};
            run_quiet(argv);                /* only returns if it could not start */
            G.upd_poll_at = 0;
        }
        if (a == A_BACK) update_close();
        break;
    case SCR_WIFI:
        if (a == A_UP && G.wifi_sel > 0) G.wifi_sel--;
        if (a == A_DOWN && G.wifi_on && G.wifi_sel < G.nnets) G.wifi_sel++;
        if (G.wifi_sel == 0 && (a == A_OK || a == A_LEFT || a == A_RIGHT)) {
            if (a == A_OK || (a == A_RIGHT) != G.wifi_on) wifi_toggle();
        } else if (G.wifi_sel > 0 && G.wifi_sel <= G.nnets) {
            int i = G.wifi_sel - 1;
            if (a == A_OK) {
                if (G.nets[i].saved || !G.nets[i].secure) wifi_connect(G.nets[i].ssid, NULL);
                else kb_open(G.nets[i].ssid, KB_WIFI, NULL);
            }
            if (a == A_X && G.nets[i].saved) wifi_forget(G.nets[i].ssid);
        }
        if (a == A_Y && G.wifi_on) {
            char *argv[] = {G.wifi_cmd, "scan", NULL};
            cmd_capture(argv, NULL, 0);
            G.wifi_scan_at = SDL_GetTicks() + 12000;
            G.wifi_poll_at = SDL_GetTicks() + 3000;
            toast("Scanning");
        }
        if (a == A_BACK) { G.screen = SCR_SETTINGS; G.wifi_poll_at = 0; }
        break;
    case SCR_KEYBOARD:
        if (a == A_LEFT) G.kb_col = (G.kb_col + kb_cols(G.kb_row) - 1) % kb_cols(G.kb_row);
        if (a == A_RIGHT) G.kb_col = (G.kb_col + 1) % kb_cols(G.kb_row);
        if (a == A_UP) kb_move_row((G.kb_row + 4) % 5);
        if (a == A_DOWN) kb_move_row((G.kb_row + 1) % 5);
        if (a == A_OK) kb_press();
        if (a == A_BACK) kb_backspace();
        if (a == A_X || a == A_PGUP || a == A_PGDN) G.kb_layer = (G.kb_layer + 1) % 3;
        if (a == A_Y) kb_type(" ");
        if (a == A_CANCEL) kb_close();
        break;
    case SCR_POWER:
        if (a == A_UP) G.power_sel = (G.power_sel + 3) % 4;
        if (a == A_DOWN) G.power_sel = (G.power_sel + 1) % 4;
        if (a == A_BACK || a == A_MENU) G.screen = before_power;
        if (a == A_OK) {
            G.screen = before_power;
            if (G.power_sel > 0) power_action(G.power_sel);
        }
        break;
    }
}

static void render(void) {
    SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(G.ren);
    draw_wallpaper();
    enum Screen base = G.screen == SCR_POWER ? SCR_HOME : G.screen == SCR_GMENU ? G.gm_ret : G.screen;
    switch (base) {
    case SCR_HOME: draw_home(); break;
    case SCR_GAMES: {
        char t[96];
        const char *tn = G.list_kind == T_SYS ? G.systems[G.cur_sys].name
                       : HOME_NAME[G.list_kind == T_FAV ? 0 : G.list_kind == T_MULTI ? 2 : 3];
        snprintf(t, sizeof t, "%s  (%d)", tn, G.nroms);
        SDL_Texture *art = G.nroms ? art_for(G.systems[G.roms[G.game_sel].sys].id, G.roms[G.game_sel].path) : NULL;
        list_w = art ? 430 : SCREEN_W;
        draw_list(t, G.nroms, G.game_sel, &G.game_top, rom_label);
        list_w = SCREEN_W;
        if (art) {
            fill_round(436, 56, 272, 380, 14, C_PANEL);
            draw_art(art, 446, 66, 252, 360);
        }
        if (!G.nroms && G.list_kind == T_FAV) draw_text(G.f_small, "Press Y on any game to add it here", SCREEN_W / 2, 240, C_DIM, 1, 0);
        if (!G.nroms && (G.list_kind == T_MULTI || G.list_kind == T_PARTY))
            draw_text(G.f_small, "Settings > Box art & players finds out which games are multiplayer", SCREEN_W / 2, 240, C_DIM, 1, SCREEN_W - 40);
        draw_footer("A  play     X  options     Y  favorite     B  back     L/R  page");
        break;
    }
    case SCR_JOIN: draw_join(); break;
    case SCR_HOMESET: draw_homeset(); break;
    case SCR_BATHIST: draw_bathist(); break;
    case SCR_BT: draw_bt(); break;
    case SCR_ABOUT: draw_about(); break;
    case SCR_CHEEVOS: draw_cheevos(); break;
    case SCR_UPDATE: draw_update(); break;
    case SCR_RECENT: {
        static int top = 0;
        SDL_Texture *art = G.nrecent ? art_for(G.recent[G.recent_sel].sys, G.recent[G.recent_sel].path) : NULL;
        list_w = art ? 430 : SCREEN_W;
        draw_list("Recent", G.nrecent, G.recent_sel, &top, recent_label);
        list_w = SCREEN_W;
        if (art) {
            fill_round(436, 56, 272, 380, 14, C_PANEL);
            draw_art(art, 446, 66, 252, 360);
        }
        draw_footer("A  play     X  options     Y  favorite     B  back");
        break;
    }
    case SCR_SETTINGS: draw_settings(); break;
    case SCR_WIFI: draw_wifi(); break;
    case SCR_KEYBOARD: draw_keyboard(); break;
    default: break;
    }
    if (G.screen == SCR_POWER) draw_power();
    if (G.screen == SCR_GMENU) draw_gmenu();
    draw_osd();
    draw_toast();
    if (G.shot && !G.shot_done) {
        int ow = SCREEN_W, oh = SCREEN_H;
        SDL_GetRendererOutputSize(G.ren, &ow, &oh);
        SDL_Surface *ss = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(G.ren, NULL, SDL_PIXELFORMAT_ARGB8888, ss->pixels, ss->pitch);
        SDL_SaveBMP(ss, G.shot);
        SDL_FreeSurface(ss);
        G.shot_done = 1;
    }
    SDL_RenderPresent(G.ren);
}

/* ---------- main ---------- */
static void find_font(void) {
    const char *candidates[] = {
        getenv("EMBER_FONT"),
        "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
    };
    for (size_t i = 0; i < sizeof candidates / sizeof *candidates; i++)
        if (candidates[i] && file_exists(candidates[i])) {
            snprintf(G.font_path, sizeof G.font_path, "%s", candidates[i]);
            return;
        }
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    memset(&G, 0, sizeof G);
    snprintf(G.roms_dir, sizeof G.roms_dir, "%s", env_or("EMBER_ROMS", "/roms"));
    snprintf(G.data_dir, sizeof G.data_dir, "%s", env_or("EMBER_DATA", "/userdata"));
    snprintf(G.systems_cfg, sizeof G.systems_cfg, "%s", env_or("EMBER_SYSTEMS", "/etc/ember/systems.cfg"));
    snprintf(G.run_cmd, sizeof G.run_cmd, "%s", env_or("EMBER_RUN", "ember-run"));
    snprintf(G.wifi_cmd, sizeof G.wifi_cmd, "%s", env_or("EMBER_WIFI", "ember-wifi"));
    snprintf(G.bt_cmd, sizeof G.bt_cmd, "%s", env_or("EMBER_BT", "ember-bt"));
    snprintf(G.roots[0], sizeof G.roots[0], "%s", env_or("EMBER_SD2", "/sd2"));
    G.nroots = 1;
    snprintf(G.art_dir, sizeof G.art_dir, "%s/boxart", G.data_dir);
    snprintf(G.icon_dir, sizeof G.icon_dir, "%s", env_or("EMBER_ICONS", "/usr/share/ember/icons"));
    {
        char d[PATH_LEN];
        snprintf(d, sizeof d, "%s/.config/retroarch/config", env_or("HOME", "/roms/.ember"));
        snprintf(G.ra_config_dir, sizeof G.ra_config_dir, "%s", env_or("EMBER_RA_CONFIG", d));
    }
    G.vol_pending = -1;
    G.windowed = getenv("EMBER_WINDOWED") != NULL;
    find_font();
    if (!G.font_path[0]) { fprintf(stderr, "ember: no font found, set EMBER_FONT\n"); return 1; }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (SDL_Init(SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0 || TTF_Init() != 0) {
        fprintf(stderr, "ember: init: %s\n", SDL_GetError());
        return 1;
    }
    snprintf(G.base_font, sizeof G.base_font, "%s", G.font_path);
    snprintf(G.theme_dir, sizeof G.theme_dir, "%s", env_or("EMBER_THEMES", "/usr/share/ember/themes"));
    G.f_big = open_font(72);
    G.f_med = open_font(22);
    G.f_small = open_font(16);
    if (!G.f_big || !G.f_med || !G.f_small) return 1;

    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    themes_load();
    G.volume = volume_read();
    brightness_load();
    load_systems();
    home_flags_load();
    gopt_load();
    players_check();
    media_check(1);
    refresh_systems();
    load_recent();
    players_refresh(0);
    tz_load();
    ra_load();
    wifi_refresh(0);
    bt_refresh(0);
    theme_load_saved();
    if (video_up() != 0) return 1;
    open_pads();

    /* dev aid: EMBER_SHOT=file.bmp renders a few frames, saves one and exits;
       EMBER_KEYS="RRA" replays actions first (U D L R A B M) */
    G.shot = getenv("EMBER_SHOT");
    for (const char *k = env_or("EMBER_KEYS", ""); *k; k++) {
        const char *m = "UDLRABMXYlr";
        enum Action map[] = {A_UP, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_MENU, A_X, A_Y, A_PGUP, A_PGDN};
        const char *f = strchr(m, *k);
        if (f) handle(map[f - m]);
    }

    G.running = 1;
    Uint32 last_scan = SDL_GetTicks();
    while (G.running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) G.running = 0;
            if (e.type == SDL_TEXTINPUT && G.screen == SCR_KEYBOARD) { kb_type(e.text.text); continue; }
            if (e.type == SDL_KEYDOWN && G.screen == SCR_KEYBOARD) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_RETURN) { kb_done(); continue; }
                if (k == SDLK_ESCAPE) { kb_close(); continue; }
                if (k == SDLK_BACKSPACE) { kb_backspace(); continue; }
                if (k != SDLK_UP && k != SDLK_DOWN && k != SDLK_LEFT && k != SDLK_RIGHT && k != SDLK_TAB) continue;
            }
            if (e.type == SDL_KEYDOWN) handle(key_action(e.key.keysym.sym));
        }
        handle(poll_pads());
        reap_background();
        volume_reap();
        bt_reap();
        scrape_reap();
        pm_reap();
        players_reap();
        lobby_reap();
        wifi_poll();
        bt_poll();
        update_poll();
        osd_poll();
        {
            static Uint32 next_media;
            if (SDL_GetTicks() >= next_media) { media_check(0); settings_check(); themes_check(); update_notice(); players_check(); next_media = SDL_GetTicks() + 1000; }
        }
        /* pick up hot-plugged USB pads now and then */
        if (SDL_GetTicks() - last_scan > 5000) { open_pads(); last_scan = SDL_GetTicks(); }
        if (G.running && G.ren) render();
        if (G.shot && G.shot_done) G.running = 0;
        if (!G.ren) SDL_Delay(16);
    }

    close_pads();
    video_down();
    TTF_CloseFont(G.f_big);
    TTF_CloseFont(G.f_med);
    TTF_CloseFont(G.f_small);
    TTF_Quit();
    SDL_Quit();
    free(G.roms);
    IMG_Quit();
    return 0;
}
