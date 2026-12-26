/*
 * Ember launcher - the front end of EmberOS for the Anbernic RG34XX.
 *
 * Plain C + SDL2 + SDL2_ttf. Runs fullscreen on KMS/DRM on the device, and as an
 * ordinary app on a Linux computer when built with -DEMBER_DESKTOP (desktop.h).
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
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <math.h>
#include <time.h>
#include <stdarg.h>
#include <unistd.h>
#ifndef _WIN32                  /* Windows: platform-win32.h has what main.c needs of these */
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <glob.h>
#include <poll.h>
#include <sys/resource.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <utime.h>
#endif
#ifdef __linux__
#include <sys/prctl.h>
#endif
#ifdef __linux__
#include <linux/input.h>
#endif
#include "platform.h"           /* starting programs, folders: per operating system */

#ifdef EMBER_DESKTOP
#define OS_NAME "Ember"
#else
#define OS_NAME "Ember OS"
#endif
/* the built-in screen: 720x480 on the RG34XX, 640x480 on the RG35XX and RG40XX
   families (read from the panel at start); on a widescreen TV the launcher is
   laid out wider (854x480, 16:9). Panels that aren't 480 tall: the RG CubeXX's
   720x720 gets the 640x480 layout drawn a little larger (bars above and below),
   the RG28XX's 480x640 panel is mounted on its side: the frame is drawn at
   640x480 and turned (lcd_rot) when it is shown. */
static int lcd_w = 720;
#define LCD_W lcd_w
static int lcd_pw, lcd_ph;          /* the panel's own mode (0: not known) */
static int lcd_rot;                 /* degrees clockwise the frame is turned on the panel: 0, 90 or 270 */
static int lcd_turn;                /* the same for the panel, also while a TV is in use (boot logo) */
static float lcd_scale = 1.0f;      /* the layout is drawn this much larger on the panel */
static SDL_Texture *rot_tex;        /* lcd_rot: the frame, drawn upright (also on a TV shown smaller, tv_size) */
static int tv_size = 100;           /* on the TV the picture is shown this % of the screen (TVs that cut the edges off) */
static int screen_w = 720;
static float ui_scale = 1.0f;       /* text is drawn this much larger than laid out (desktop windows) */
#define SCREEN_W screen_w
#define SCREEN_H 480
#define MAX_SYSTEMS 96
#define MAX_ROMS 4096
#define MAX_RECENT 20
#define MAX_PADS 8
#define SUPPORT_URL "buymeacoffee.com/wilsonsamiano"   /* Settings > Support EmberOS */
#define PATH_LEN 1024

/* the desktop app or the console: where files are, and what exists at all */
#ifdef EMBER_DESKTOP
#define DESKTOP 1
#define RP(p) dk_rp(p)                   /* status files ("/run/ember-x") */
#define SHARE(sub) dk_share(sub)         /* our pictures, languages, themes, sounds */
static const char *dk_rp(const char *p);
static const char *dk_share(const char *sub);
#else
#define DESKTOP 0
#define RP(p) (p)
#define SHARE(sub) "/usr/share/ember/" sub
#endif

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
    int style;           /* -1, or the style it asks for (0 flat, 1 glass, 2 gloss) */
    int round;           /* corner roundness in percent (100 = as designed, 0 = square) */
    Col hl;              /* text on the highlight; a = 0: chosen from the accent */
    char sounds[1024];   /* folder of .wav files replacing the built-in ones, "" = none */
    char bootpic[1024];  /* picture shown while the device starts, "" = name on the wallpaper */
    char dir[256];       /* its folder under ROMS/themes (themes made in the companion app) */
} Theme;
static float ui_round = 1.0f;          /* the theme's roundness */
static int no_resume;                  /* the next game starts from its beginning, not its resume point */
static int wrap_center;                /* draw_wrapped: centre each line in its width */
static int draw_wrapped(TTF_Font *font, const char *text, int x, int y, int w, int lh, int skip, int max, Col c);
static void pads_read(void);
static int pads_others(void);
static int pads_players(void);
static void pads_open(int sys, const char *rom);
static int pads_skip_once;
/* which renderer this is: goes up each time it is destroyed (around every
   game). Texture caches compare this, not the renderer's address: a new
   renderer is often allocated where the old one was, and its textures are
   gone all the same */
static unsigned ren_gen = 1;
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
    short base;                 /* length of its console folder's path (library.h folders), 0 = none */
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
enum TileKind { T_FAV, T_RECENT, T_SYS, T_MULTI, T_PARTY, T_DISCOVER, T_SEARCH, T_GENRE, T_CLOCK, T_CALENDAR, T_PHOTOS, T_NEARBY, T_MOST, T_COLL, T_SHOTS, T_PLAYER, T_DAILY, T_MUSIC, T_VIDEOS, T_KIDS, T_SHELVES, T_MINE, T_SETTINGS };
#define MAX_COLLS 24             /* your own collections (T_COLL tiles, sys = which one) */
typedef struct { enum TileKind kind; int sys; } Tile;

/* a game RetroArch's lobby says someone is hosting */
typedef struct {
    char game[96], user[40], country[8], ip[48], session[48];
    int port, joinable, password;
    int lan;                    /* a device on this Wi-Fi (netnear.h), not the online lobby */
} Host;

/* netplay for one launch */
enum NetMode { NET_NONE, NET_HOST_INTERNET, NET_HOST_LAN, NET_JOIN };
typedef struct { enum NetMode mode; char ip[64]; int port; char session[48]; } Net;

typedef struct {
    char sys[32];
    char path[PATH_LEN];
} Recent;

enum { COLL_ALL = 1, COLL_LISTS = 2 };          /* what coll_counts has to count again */
enum Screen { SCR_HOME, SCR_GAMES, SCR_RECENT, SCR_SETTINGS, SCR_WIFI, SCR_KEYBOARD, SCR_POWER,
              SCR_BT, SCR_ABOUT, SCR_CHEEVOS, SCR_UPDATE, SCR_GMENU, SCR_JOIN, SCR_HOMESET, SCR_BATHIST, SCR_SWITCH, SCR_STREAM, SCR_MUSIC, SCR_SUPPORT, SCR_INFO, SCR_SAVER, SCR_CONTROLS, SCR_GENRES, SCR_INTRO, SCR_WELCOME, SCR_EMUS, SCR_CLOCK, SCR_CALENDAR, SCR_PHOTOS, SCR_WEBQR, SCR_PADS, SCR_NEARBY, SCR_SCRAPE, SCR_COLLS, SCR_SHARE, SCR_GET, SCR_QMENU, SCR_CHECK, SCR_PROFILES, SCR_LIGHTS, SCR_DAILY, SCR_STATS, SCR_STICKCAL, SCR_ACHIEVE, SCR_USBDRIVE, SCR_HOTSPOT, SCR_NETINFO, SCR_KIDPICK, SCR_KIDFOR, SCR_SHELVES, SCR_SEND, SCR_RECV, SCR_MYSHELF, SCR_QMROWS, SCR_PADLINK, SCR_STEAMPORT };
enum KbFor { KB_WIFI, KB_RA_USER, KB_RA_PASS, KB_NICK, KB_NETIP, KB_STREAMIP, KB_SEARCH, KB_ALARM, KB_CAL, KB_SS_USER, KB_SS_PASS, KB_COLL, KB_COLLREN, KB_PLAYER, KB_DEVNAME };
enum Action { A_NONE, A_UP, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_MENU, A_PGUP, A_PGDN, A_X, A_Y, A_CANCEL, A_SEARCH, A_OPTS, A_QUIT };   /* A_OPTS: a TV remote's OK held (opts.h) */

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

    Tile tiles[MAX_SYSTEMS + T_SETTINGS + 1 + MAX_COLLS];   /* every console, every list tile, your collections, Settings */
    int ntiles;
    int coll_count[T_SETTINGS + 1];
    int coll_dirty;                                     /* COLL_* */
    int home_flags[18];         /* Favorites, Recent, 2 Players, 3-4 Players, Discover, Search, Genres, Clock, Calendar, Photos, Most played, Today's game, Music & videos, Shelves, My shelf, Collections, Who's playing, Nearby tiles shown */
    char genres[64][40];        /* the Genres list: main genre names */
    int genre_n[64], ngenres, genre_sel, genre_top;
    char cur_genre[40];         /* the genre whose games are listed */
    char cur_coll[48];          /* the collection whose games are listed (T_COLL) */
    char search_query[64];
    int search_sys;             /* console searched, -1 = every console */
    enum Screen search_ret;
    Rom *scratch;               /* MAX_ROMS, for building collections */
    time_t players_mtime;

    GOpt *gopts;
    int ngopts;
    PTab ptab[MAX_SYSTEMS];
    char ra_config_dir[PATH_LEN];

    /* game options menu */
    int gm_sys, gm_sel, gm_n, gm_top, gm_items[32];
    int gm_del_armed;           /* Delete game pressed once: the next A deletes */
    char gm_path[PATH_LEN], gm_label[256];
    enum Screen gm_ret;
    int homeset_sel;

    /* joining a netplay game */
    Host hosts[64];
    int nhosts, join_sel, join_top, join_state;  /* 0 loading, 1 done, -1 failed */
    pf_pid lobby_pid, players_pid;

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
    dev_t pad_dev[MAX_PADS];    /* which /dev/input/event* each one is */
    int npads;
    struct { int min, max; } absx[MAX_PADS], absy[MAX_PADS];
    int stick_x[MAX_PADS], stick_y[MAX_PADS];
    Uint32 repeat_at, held_since;
    enum Action held;
    int set_top;
    int set_cat, set_pos, cat_sel;   /* Settings: section (-1 = the list of sections), row in it */
    Uint32 intro_t0;            /* start-up animation began */
    int wel_page, wel_active, wel_lang, wel_sel, wel_ret;   /* setup wizard: page, running, language row, row, screen to go back to */

    /* extra places games can live (second SD card; on a computer, EmuDeck's
       and RetroDECK's games) */
    char roots[4][PATH_LEN];
    int nroots;
    time_t media_mtime;

    /* volume / brightness as the user set them (no rounding drift) */
    int volume, bright;
    Uint32 osd_until;
    int osd_kind;               /* 1 volume, 2 brightness */
    pf_pid vol_pid;
    int vol_pending;

    /* box art for the selected game */
    SDL_Texture *art;
    char art_for[PATH_LEN];
    char art_dir[PATH_LEN];
    char icon_dir[PATH_LEN];
    /* per system, then one per TileKind (sized from the enum: when Genres was
       added a fixed size let the Settings tile write past the end, onto the
       wallpaper, and the launcher crashed when Settings came on screen) */
    SDL_Texture *icon[MAX_SYSTEMS + T_SETTINGS + 1];
    signed char icon_state[MAX_SYSTEMS + T_SETTINGS + 1]; /* 0 not tried, 1 tinted, 2 custom colours, -1 none */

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
    pf_pid bt_pid;
    char bt_busy[80];

    /* RetroAchievements */
    char ra_user[64], ra_pass[64];
    int ra_on, ra_hardcore, ra_sel, ra_sending;

    /* box art download (ember-scrape, or ember-ss for ScreenScraper's full
       game info) and system update (ember-update) */
    pf_pid scrape_pid, update_pid;
    int scrape_kind;            /* the last download: 0 box art, 1 ScreenScraper */
    char ss_user[64], ss_pass[64];
    int ss_sel, ss_videos;      /* ss_videos: 0 small, 1 full size, 2 none */
    pf_pid pm_pid;              /* ember-portmaster install */
    Uint32 chg_until;           /* charger popup open until (ticks), 0 = closed */
    int chg_sel;
    enum Screen sw_ret;         /* where the game switcher goes back to */
    int stream_sel;
    int info_scroll;            /* About this game: first line shown */
    int ctl_sel, ctl_scope;     /* Controls page: row; 0 = this game, 1 = every game of the console */
    Uint32 last_input;          /* for the screensaver */
    pf_pid report_pid;          /* problem report being saved */
    enum Screen saver_ret;
    int saver_sys;
    char saver_path[PATH_LEN];
    Uint32 saver_next;          /* when to move on to another game */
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
    pf_pid bg_pid;              /* running on/off/connect, reaped in the main loop */

    /* on-screen keyboard (Wi-Fi passwords, RetroAchievements login) */
    char kb_text[64], kb_ssid[64];
    int kb_row, kb_col, kb_layer, kb_show;
    enum KbFor kb_for;

    const char *shot;           /* dev aid: EMBER_SHOT */
    int shot_done;
    char shot_req[256];         /* /run/ember-shot asked for a screenshot to this .png */
    char toast[256];
    Uint32 toast_until, toast_t0;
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

static int file_exists(const char *p) { return pf_exists(p); }

/* Who's playing (profiles.h): each player's own recent list, favourites, play time and saves */
static int prof_first(void);
static void prof_data_dir(char *p, size_t n);
static void prof_saves_dir(char *p, size_t n);
static inline const char *prof_saves_sub(void);
static int prof_count(void);
static const char *prof_name(void);
static void prof_load(void);
static void prof_open(int ret, int startup);
static int prof_ask_startup(void);
static void prof_header_chip(const char *title);
static void prof_avatar_now(int cx, int cy, int r);
static void draw_profiles(void);
static void prof_input(int a);
static void prof_kb_done(const char *text);
/* Today's game (daily.h): a game picked each day, with each player's streak */
static void daily_played(const char *path, long secs);
static int daily_has(void);
static void daily_forget(void);
static void daily_tile_sub(char *sub, size_t n);
static int daily_tile_art(int x, int y, int w, int h);
static void daily_open(int ret);
static void daily_input(int a);
static void draw_daily(void);
#ifdef EMBER_DESKTOP
#include "desktop.h"
#endif

static void toast(const char *msg) {
    snprintf(G.toast, sizeof G.toast, "%s", msg);
    /* longer messages stay up longer */
    G.toast_until = SDL_GetTicks() + 2000 + 35 * (Uint32)strlen(msg);
    G.toast_t0 = SDL_GetTicks();
}

/* ---------- menu animation: values glide toward their target ----------
   Frame-rate independent: about 90% of the way in 130 ms. */
static float glide(float cur, float target, Uint32 *last) {
    Uint32 now = SDL_GetTicks();
    float dt = *last ? (now - *last) / 1000.0f : 1.0f;
    *last = now;
    if (dt > 0.25f) dt = 0.25f;
    float k = 1.0f - expf(-dt * 18.0f);
    float v = cur + (target - cur) * k;
    return fabsf(target - v) < 0.002f ? target : v;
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
#ifdef __ANDROID__
        if (!an_system_allowed(s->id)) G.nsys--;      /* too much for this device (android.h) */
#endif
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
static int is_hidden(const char *path);
static int hidden_shown(void);
static int hidden_skip(const char *path);

/* a system's folder under root: any of its names, any letter case ("GBA",
   "megadrive"), also inside a roms/ folder as Knulli/Batocera cards have it.
   which picks the n-th match so a card with both "md" and "megadrive" gives both. */
/* while every console is counted (systems_count), each card's list of folders is
   read once and kept: asked again for each of ~90 consoles, a card with many
   folders was a good part of the start-up */
static struct DirNames { char base[PATH_LEN]; char **name; int n; } dnames[12];
static int ndnames, dnames_on;
static struct DirNames *dir_names(const char *base) {
    for (int i = 0; i < ndnames; i++) if (!strcmp(dnames[i].base, base)) return &dnames[i];
    if (!dnames_on || ndnames == (int)(sizeof dnames / sizeof *dnames)) return NULL;
    DIR *d = opendir(base);
    if (!d) return NULL;
    struct DirNames *l = &dnames[ndnames++];
    snprintf(l->base, sizeof l->base, "%s", base);
    l->name = NULL;
    l->n = 0;
    int cap = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (l->n == cap) {
            char **nn = realloc(l->name, sizeof *nn * (size_t)(cap = cap ? cap * 2 : 64));
            if (!nn) break;
            l->name = nn;
        }
        if ((l->name[l->n] = strdup(e->d_name))) l->n++;
    }
    closedir(d);
    return l;
}
static void dir_names_keep(int on) {
    dnames_on = on;
    while (ndnames) {
        struct DirNames *l = &dnames[--ndnames];
        for (int i = 0; i < l->n; i++) free(l->name[i]);
        free(l->name);
    }
}
static int system_alias(const System *s, const char *name) {
    char key[80];
    snprintf(key, sizeof key, " %s ", name);
    str_lower(key);
    return strstr(s->aliases, key) != NULL;
}

static int system_dir_n(const char *root, const System *s, int which, char *out, size_t n) {
    if (dnames_on) {
        struct DirNames *l = dir_names(root);
        if (l) {
            char sub[PATH_LEN] = "";
            int k = 0;
            for (int i = 0; i < l->n; i++) {
                if (!sub[0] && !strcasecmp(l->name[i], "roms")) snprintf(sub, sizeof sub, "%s/%s", root, l->name[i]);
                if (system_alias(s, l->name[i]) && k++ == which) { snprintf(out, n, "%s/%s", root, l->name[i]); return 1; }
            }
            if (!sub[0]) return 0;
            if ((l = dir_names(sub))) {
                for (int i = 0; i < l->n; i++)
                    if (system_alias(s, l->name[i]) && k++ == which) { snprintf(out, n, "%s/%s", sub, l->name[i]); return 1; }
                return 0;
            }
        }
    }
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
            if (!system_alias(s, e->d_name)) continue;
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

/* every game the last scan saw, as hashes of their paths. Home counts the
   favourites and most played each time you come back to it: asked of the card,
   each one is a search through a big exFAT folder (up to 10 ms, far more while
   something else reads the card). known_clear: a game was deleted. */
static Uint64 *known;
static size_t known_n, known_cap;        /* (a power of two; 0 = empty place) */
static Uint64 known_hash(const char *p) {
    Uint64 h = 14695981039346656037ull;
    for (; *p; p++) h = (h ^ (unsigned char)*p) * 1099511628211ull;
    return h ? h : 1;
}
static size_t known_at(const Uint64 *t, size_t cap, Uint64 h) {
    size_t i = (size_t)(h ^ h >> 32) & (cap - 1);
    while (t[i] && t[i] != h) i = (i + 1) & (cap - 1);
    return i;
}
static void known_add(const char *path) {
    if (known_n * 2 >= known_cap) {
        size_t nc = known_cap ? known_cap * 2 : 4096;
        Uint64 *t = calloc(nc, sizeof *t);
        if (!t) return;
        for (size_t i = 0; i < known_cap; i++) if (known[i]) t[known_at(t, nc, known[i])] = known[i];
        free(known);
        known = t;
        known_cap = nc;
    }
    Uint64 h = known_hash(path);
    size_t i = known_at(known, known_cap, h);
    if (!known[i]) { known[i] = h; known_n++; }
}
static void known_clear(void) {
    if (known) memset(known, 0, known_cap * sizeof *known);
    known_n = 0;
}
/* for counting: the scan saw it, or it is there */
static int file_known(const char *path) {
    if (known_n && known[known_at(known, known_cap, known_hash(path))]) return 1;
    if (!file_exists(path)) return 0;
    known_add(path);
    return 1;
}

/* games in dir, and in two levels of folders below it (a PlayStation game in a
   folder of its own, "Final Fantasy VII/... (Disc 1).cue", or a whole dropped
   folder of them, "My PS1 games/Final Fantasy VII/..."). Scripts (Ports) stay
   at the top: their folders hold the game's own files. */
static int scan_base_len;               /* the console folder being scanned (Rom.base) */
static int scan_dir(const System *s, const char *dir, int depth, Rom *out, int n, int max) {
    if (!depth) scan_base_len = (int)strlen(dir);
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
            out[n].base = (short)scan_base_len;
            known_add(p);
            n++;
        } else if (depth < 2 && !scripts && !media_dir(e->d_name)) {
            struct stat st;
            if (stat(p, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
#ifdef EMBER_DESKTOP
            char start[PATH_LEN * 2];
            if (dk_folder_game(s, p, start, sizeof start)) {        /* the folder is the game */
                snprintf(out[n].path, sizeof out[n].path, "%s", p);
                make_label(e->d_name, out[n].label, sizeof out[n].label);
                out[n].sys = (short)(s - G.systems);
                out[n].fav = 0;
                out[n].players = 0;
                out[n].base = (short)scan_base_len;
                n++;
                continue;
            }
#endif
            n = scan_dir(s, p, depth + 1, out, n, max);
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
    /* (looked up once: at start-up this runs on a thread of its own, scan_begin) */
    static const char *builtin_ports, *ports_get;
    if (!builtin_ports) {
        builtin_ports = env_or("EMBER_BUILTIN_PORTS", SHARE("ports"));
        ports_get = env_or("EMBER_PORTS_GET", DESKTOP ? SHARE("ports-get-pc") : SHARE("ports-get"));
    }
    if (!s) return 0;
    int n = 0;
    /* (the desktop app only runs the built-in ports: the others are for ARM handhelds) */
    for (int r = -1; r < G.nroots && !(DESKTOP && !strcmp(s->core, "port")); r++) {
        const char *root = r < 0 ? G.roms_dir : G.roots[r];
        char dir[PATH_LEN];
        if (r >= 0 && !DESKTOP && !root_mounted(root)) continue;
        for (int w = 0; system_dir_n(root, s, w, dir, sizeof dir); w++) n = scan_dir(s, dir, 0, out, n, max);
    }
    /* ports: Ember OS's own games, built in (/usr/share/ember/ports) */
    if (strstr(s->exts, " sh ")) n = scan_dir(s, builtin_ports, 0, out, n, max);
    /* ports Ember can get (ports.h); after the cards, so an installed one hides its .eport
       (on a computer: PC Ports, all from share/ember) */
    if (strstr(s->exts, " eport ") && (!DESKTOP || strcmp(s->core, "port")))
        n = scan_dir(s, ports_get, 0, out, n, max);
    n = fold_discs(out, n);
    /* ports: the same script on both cards (PortMaster on this card and on a
       Knulli card) shows once, the games card's copy first */
    if (strstr(s->exts, " sh ")) {
        int m = 0;
        for (int i = 0; i < n; i++) {
            int dup = 0;
            for (int j = 0; j < m && !dup; j++) dup = !strcasecmp(out[j].label, out[i].label);
            if (!dup) { if (m != i) out[m] = out[i]; m++; }
        }
        n = m;
    }
    /* hidden games: left out, or marked when Settings shows them */
    if (!hidden_shown()) {
        int m = 0;
        for (int i = 0; i < n; i++) if (!is_hidden(out[i].path)) { if (m != i) out[m] = out[i]; m++; }
        n = m;
    } else if (out != count_buf) {
        for (int i = 0; i < n; i++)
            if (is_hidden(out[i].path)) {
                size_t l = strlen(out[i].label);
                snprintf(out[i].label + l, sizeof out[i].label - l, "  (hidden)");
            }
    }
    if (out != count_buf) {
        for (int i = 0; i < n; i++) out[i].fav = (signed char)is_fav(out[i].path);
        qsort(out, (size_t)n, sizeof *out, cmp_rom_fav);
    }
    return n;
}

static void build_tiles(void);

static void systems_count(void) {        /* reads the cards */
    known_clear();
    dir_names_keep(1);
    for (int i = 0; i < G.nsys; i++) G.systems[i].rom_count = scan_system(&G.systems[i], NULL, MAX_ROMS);
    dir_names_keep(0);
}
static void systems_counted(void) {
    G.nvis = 0;
    for (int i = 0; i < G.nsys; i++) if (G.systems[i].rom_count > 0) G.vis[G.nvis++] = i;
    G.coll_dirty |= COLL_ALL;
    build_tiles();
}
static void refresh_systems(void) {
    systems_count();
    systems_counted();
}

/* At start-up on the handheld the cards are read on a thread, while the screen
   comes up and the start-up animation plays. Until scan_wait nothing else may
   use what scan_system does: the counts, the known games, the hidden ones. */
static SDL_Thread *scan_t;
static SDL_atomic_t scan_done;
static int scan_thread(void *u) {
    (void)u;
    systems_count();
    SDL_AtomicSet(&scan_done, 1);
    return 0;
}
static void scan_begin(void) {
    /* what the thread would otherwise read or work out for itself */
    scan_system(NULL, NULL, 0);
    hidden_shown();
    is_hidden("");
    SDL_AtomicSet(&scan_done, 0);
    if (!DESKTOP) scan_t = SDL_CreateThread(scan_thread, "games", NULL);
    if (!scan_t) systems_count();
}
static void scan_wait(void) {
    if (scan_t) SDL_WaitThread(scan_t, NULL);
    scan_t = NULL;
    systems_counted();
}

static int find_system(const char *id) {
    for (int i = 0; i < G.nsys; i++) if (!strcmp(G.systems[i].id, id)) return i;
    return -1;
}

/* ---------- recent list ---------- */
static void recent_path(char *buf, size_t n) {
    char d[PATH_LEN];
    prof_data_dir(d, sizeof d);
    snprintf(buf, n, "%s/recent.txt", d);
}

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
        if (!file_known(tab + 1) || hidden_skip(tab + 1)) continue;
        Recent *r = &G.recent[G.nrecent++];
        snprintf(r->sys, sizeof r->sys, "%s", line);
        snprintf(r->path, sizeof r->path, "%s", tab + 1);
    }
    fclose(f);
}

static void save_recent(void) {
    char p[PATH_LEN], dir[PATH_LEN];
    prof_data_dir(dir, sizeof dir);
    pf_mkdirs(dir);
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
static int hid_dirty;           /* the hidden games' list needs building again (hidden games, below) */
static void gopt_path(char *buf, size_t n) { snprintf(buf, n, "%s/ember/games.txt", G.data_dir); }

/* Who's playing (profiles.h): these keys are each player's own; everything
   else (emulator, options, hidden...) is the same for everyone. The first
   player keeps theirs in games.txt; for anyone else they are in their own
   games.txt, and the first player's are kept aside (gstash) to be written back */
static int gopt_mine(const char *key) {
    return !strcmp(key, "fav") || !strcmp(key, "ptime") || !strcmp(key, "plays") || !strcmp(key, "plast") || !strcmp(key, "psys");
}
static GOpt *gstash;
static int ngstash;

static void gopt_add(GOpt **list, int *n, int *cap, const char *path, const char *k, const char *v) {
    if (*n == *cap) {
        *cap = *cap ? *cap * 2 : 64;
        *list = realloc(*list, sizeof(GOpt) * (size_t)*cap);
    }
    GOpt *o = &(*list)[(*n)++];
    o->path = strdup(path);
    snprintf(o->key, sizeof o->key, "%s", k);
    snprintf(o->val, sizeof o->val, "%s", v);
}

/* mode 0: every line; 1: a player's own keys go to gstash; 2: only a player's own keys */
static void gopt_read(const char *p, int mode, int *cap, int *scap) {
    FILE *f = fopen(p, "r");
    if (!f) return;
    char line[PATH_LEN + 128];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *k = strchr(line, '\t');
        if (!k) continue;
        *k++ = 0;
        char *v = strchr(k, '\t');
        if (!v) continue;
        *v++ = 0;
        int mine = gopt_mine(k);
        if (mode == 2 && !mine) continue;
        if (mode == 1 && mine) gopt_add(&gstash, &ngstash, scap, line, k, v);
        else gopt_add(&G.gopts, &G.ngopts, cap, line, k, v);
    }
    fclose(f);
}

static void gopt_load(void) {
    hid_dirty = 1;
    for (int i = 0; i < G.ngopts; i++) free(G.gopts[i].path);
    free(G.gopts);
    G.gopts = NULL;
    G.ngopts = 0;
    for (int i = 0; i < ngstash; i++) free(gstash[i].path);
    free(gstash);
    gstash = NULL;
    ngstash = 0;
    char p[PATH_LEN];
    int cap = 0, scap = 0;
    gopt_path(p, sizeof p);
    gopt_read(p, prof_first() ? 0 : 1, &cap, &scap);
    if (!prof_first()) {
        char d[PATH_LEN];
        prof_data_dir(d, sizeof d);
        snprintf(p, sizeof p, "%s/games.txt", d);
        gopt_read(p, 2, &cap, &scap);
    }
}

/* which: 0 every line, 1 the shared ones and gstash, 2 a player's own */
static void gopt_write(const char *dir, const char *p, int which) {
    char tmp[PATH_LEN + 8];
    pf_mkdirs(dir);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    for (int i = 0; i < G.ngopts; i++)
        if (!which || (which == 2) == (gopt_mine(G.gopts[i].key) != 0))
            fprintf(f, "%s\t%s\t%s\n", G.gopts[i].path, G.gopts[i].key, G.gopts[i].val);
    if (which == 1)
        for (int i = 0; i < ngstash; i++) fprintf(f, "%s\t%s\t%s\n", gstash[i].path, gstash[i].key, gstash[i].val);
    if (fclose(f) == 0) rename(tmp, p);
}

static void gopt_save(void) {
    char p[PATH_LEN], dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    pf_mkdir(G.data_dir);
    gopt_path(p, sizeof p);
    gopt_write(dir, p, prof_first() ? 0 : 1);
    if (prof_first()) return;
    prof_data_dir(dir, sizeof dir);
    snprintf(p, sizeof p, "%s/games.txt", dir);
    gopt_write(dir, p, 2);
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
    if (!strcmp(key, "hide")) hid_dirty = 1;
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

/* ---------- hidden games ----------
   gopt "hide": the game stays on the card but is left out of every list
   (consoles, Favorites, Recent, Search, Discover, Genres, collections) until
   Settings > Library > Hidden games shows them again. Looked up in a sorted
   copy of the hidden paths: scan_system asks for every game on the card. */
static int pref_int(const char *name, int def);
static char **hid;
static int nhid, hid_dirty = 1, hid_show = -1;
static void hid_build(void) {
    for (int i = 0; i < nhid; i++) free(hid[i]);
    free(hid);
    hid = NULL;
    nhid = 0;
    hid_dirty = 0;
    int n = 0;
    for (int i = 0; i < G.ngopts; i++) n += !strcmp(G.gopts[i].key, "hide");
    if (!n || !(hid = malloc(sizeof *hid * (size_t)n))) return;
    for (int i = 0; i < G.ngopts; i++)
        if (!strcmp(G.gopts[i].key, "hide") && (hid[nhid] = strdup(G.gopts[i].path))) nhid++;
    qsort(hid, (size_t)nhid, sizeof *hid, cmp_str);
}
static int is_hidden(const char *path) {
    if (hid_dirty) hid_build();
    return nhid && bsearch(&path, hid, (size_t)nhid, sizeof *hid, cmp_str) != NULL;
}
static int hidden_shown(void) {
    if (hid_show < 0) hid_show = pref_int("ember/show_hidden", 0) != 0;
    return hid_show;
}
/* left out of the lists: hidden, and hidden games aren't being shown */
static int hidden_skip(const char *path) { return !hidden_shown() && is_hidden(path); }

/* ---------- play time ----------
   Ember's own count, per game (gopts): "ptime" seconds played, "plays" times
   started, "plast" when it was last played (Unix time), "psys" its system. Time asleep doesn't
   count: SDL's ticks stop while the device sleeps. */
static long play_secs(const char *path) {
    const char *v = gopt_get(path, "ptime");
    return v ? atol(v) : 0;
}

static void stats_log_add(const char *sys, const char *path, long secs);   /* stats.h */
static void stats_open(void);
static void lib_take(int keep_dir);   /* library.h */
static void theme_random_start(void);
static void navsnd_close(void);   /* uisound.h */
#ifndef EMBER_DESKTOP
static void cardcheck_value(char *out, size_t n);   /* devcare.h */
static void cardcheck_go(void);
static void reset_go(void);
static void stickcal_open(void);
static void stickcal_value(char *out, size_t n);
static void usbdrive_open(void);      /* netextra.h */
static void hotspot_open(void);
static const char *hotspot_value(void);
static void netinfo_open(void);
static void padlink_open(void);      /* padlink.h */
static void devname_open(void);
static void devname_value(char *out, size_t n);
static void devname_save(const char *in);
#endif
static void play_add(const char *sys, const char *path, long secs) {
    if (secs < 10) return;
    stats_log_add(sys, path, secs);                  /* a game that didn't start, or closed at once */
    gopt_set(path, "psys", sys);          /* for Most played */
    char v[24];
    snprintf(v, sizeof v, "%ld", play_secs(path) + secs);
    gopt_set(path, "ptime", v);
    snprintf(v, sizeof v, "%d", gopt_int(path, "plays", 0) + 1);
    gopt_set(path, "plays", v);
    snprintf(v, sizeof v, "%lld", (long long)time(NULL));
    gopt_set(path, "plast", v);
    daily_played(path, secs);             /* Today's game (daily.h) */
}

/* "45m", "3h 05m", "under a minute" */
static void fmt_playtime(long sec, char *b, size_t n) {
    if (sec < 60) snprintf(b, n, "under a minute");
    else if (sec < 3600) snprintf(b, n, "%ldm", sec / 60);
    else snprintf(b, n, "%ldh %02ldm", sec / 3600, sec / 60 % 60);
}

/* ---------- your own collections ----------
   DATA/ember/collections.txt, "name<TAB>system<TAB>path" per game, in the
   order they were added. A collection is there while it has a game in it;
   each one is a tile on the Home screen. */
typedef struct { char name[48]; char sys[32]; char *path; } CEnt;
static CEnt *cents;
static int ncents;
static char coll_names[MAX_COLLS][48];
static int coll_n[MAX_COLLS], ncolls;

static void coll_path(char *buf, size_t n) { snprintf(buf, n, "%s/ember/collections.txt", G.data_dir); }

static void coll_index(void) {
    ncolls = 0;
    for (int i = 0; i < ncents; i++) {
        int k = 0;
        while (k < ncolls && strcmp(coll_names[k], cents[i].name)) k++;
        if (k == ncolls) {
            if (ncolls == MAX_COLLS) continue;
            snprintf(coll_names[ncolls], sizeof coll_names[0], "%s", cents[i].name);
            coll_n[ncolls++] = 0;
        }
        coll_n[k]++;
    }
}

static void coll_load(void) {
    for (int i = 0; i < ncents; i++) free(cents[i].path);
    free(cents);
    cents = NULL;
    ncents = 0;
    char p[PATH_LEN];
    coll_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (f) {
        char line[PATH_LEN + 128];
        int cap = 0;
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            char *sy = strchr(line, '\t');
            if (!sy) continue;
            *sy++ = 0;
            char *pa = strchr(sy, '\t');
            if (!pa || !line[0] || !*++pa) continue;
            pa[-1] = 0;
            if (ncents == cap) {
                cap = cap ? cap * 2 : 64;
                CEnt *nc = realloc(cents, sizeof(CEnt) * (size_t)cap);
                if (!nc) break;
                cents = nc;
            }
            CEnt *c = &cents[ncents];
            snprintf(c->name, sizeof c->name, "%s", line);
            snprintf(c->sys, sizeof c->sys, "%s", sy);
            if ((c->path = strdup(pa))) ncents++;
        }
        fclose(f);
    }
    coll_index();
}

static void coll_save(void) {
    char p[PATH_LEN], tmp[PATH_LEN + 8], dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    pf_mkdir(G.data_dir);
    pf_mkdir(dir);
    coll_path(p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (f) {
        for (int i = 0; i < ncents; i++) fprintf(f, "%s\t%s\t%s\n", cents[i].name, cents[i].sys, cents[i].path);
        if (fclose(f) == 0) rename(tmp, p);
    }
    coll_index();
}

static int coll_find(const char *name) {
    for (int k = 0; k < ncolls; k++) if (!strcmp(coll_names[k], name)) return k;
    return -1;
}

static int coll_has(const char *name, const char *path) {
    for (int i = 0; i < ncents; i++) if (!strcmp(cents[i].name, name) && !strcmp(cents[i].path, path)) return 1;
    return 0;
}

/* how many collections a game is in */
static int coll_count_of(const char *path) {
    int n = 0;
    for (int i = 0; i < ncents; i++) n += !strcmp(cents[i].path, path);
    return n;
}

static void coll_drop(int i) {
    free(cents[i].path);
    memmove(&cents[i], &cents[i + 1], sizeof(CEnt) * (size_t)(ncents - i - 1));
    ncents--;
}

/* in it -> out of it, and the other way; returns 1 when it is in it now */
static int coll_toggle(const char *name, const char *sys, const char *path) {
    for (int i = 0; i < ncents; i++)
        if (!strcmp(cents[i].name, name) && !strcmp(cents[i].path, path)) { coll_drop(i); coll_save(); return 0; }
    if (coll_find(name) < 0 && ncolls >= MAX_COLLS) return -1;
    CEnt *nc = realloc(cents, sizeof(CEnt) * (size_t)(ncents + 1));
    if (!nc) return -1;
    cents = nc;
    CEnt *c = &cents[ncents];
    snprintf(c->name, sizeof c->name, "%s", name);
    snprintf(c->sys, sizeof c->sys, "%s", sys);
    if (!(c->path = strdup(path))) return -1;
    ncents++;
    coll_save();
    return 1;
}

static void coll_delete(const char *name) {
    for (int i = 0; i < ncents;) if (!strcmp(cents[i].name, name)) coll_drop(i); else i++;
    coll_save();
}

static void coll_rename(const char *from, const char *to) {
    for (int i = 0; i < ncents; i++) {
        if (strcmp(cents[i].name, from)) continue;
        if (coll_has(to, cents[i].path)) { coll_drop(i--); continue; }   /* already in the one it joins */
        snprintf(cents[i].name, sizeof cents[i].name, "%s", to);
    }
    coll_save();
}

/* a deleted game leaves every collection */
static void coll_forget(const char *path) {
    int was = ncents;
    for (int i = 0; i < ncents;) if (!strcmp(cents[i].path, path)) coll_drop(i); else i++;
    if (ncents != was) coll_save();
}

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
    G.coll_dirty |= COLL_ALL;
}

/* ---------- game media index (ember-media): pictures, videos and info that
   Knulli/Batocera/ES-DE/muOS already put on the cards, DATA/media/<system>.tsv ---------- */
enum { MF_NAME, MF_IMAGE, MF_THUMB, MF_MARQUEE, MF_VIDEO, MF_DESC, MF_YEAR, MF_GENRE, MF_DEV, MF_PUB,
       MF_PLAYERS, MF_RATING, MF_PLAYCOUNT, MF_GAMETIME, MF_LASTPLAYED, MF_FAV, MF_CART, MF_FANART, MF_MANUAL, MF_MAP, MF_N };   /* MF_CART: a picture of the cartridge or disc itself; MF_MANUAL a PDF or a folder of pages, MF_MAP a picture (manual.h) */
typedef struct { char *path; char *f[MF_N]; } MEnt;
static struct { int loaded, n; MEnt *e; } mtab[MAX_SYSTEMS];
static time_t media_mtime;

static void unesc(char *s) {           /* "\\n" -> newline, "\\\\" -> "\\" (in place) */
    char *o = s;
    for (; *s; s++) {
        if (*s == '\\' && s[1] == 'n') { *o++ = '\n'; s++; }
        else if (*s == '\\' && s[1] == '\\') { *o++ = '\\'; s++; }
        else *o++ = *s;
    }
    *o = 0;
}

static int cmp_ment(const void *a, const void *b) { return strcmp(((const MEnt *)a)->path, ((const MEnt *)b)->path); }

/* one console's index file, sorted by path; the number of games. Touches
   nothing shared: the warm-up thread below uses it too. */
static int media_read(const char *id, MEnt **out) {
    MEnt *e = NULL;
    int n = 0;
    *out = NULL;
    char p[PATH_LEN + 64];
    snprintf(p, sizeof p, "%s/media/%s.tsv", G.data_dir, id);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    size_t cap = 0;
    char *line = NULL;
    ssize_t len;
    int ncap = 0;
    while ((len = getline(&line, &cap, f)) > 0) {
        if (line[len - 1] == '\n') line[--len] = 0;
        char *buf = strdup(line);
        if (!buf) break;
        MEnt m;
        memset(&m, 0, sizeof m);
        char *save = NULL, *t = buf;
        m.path = buf;
        char *tab = strchr(t, '\t');
        if (!tab) { free(buf); continue; }
        *tab = 0;
        t = tab + 1;
        for (int k = 0; k < MF_N; k++) {
            char *nx = strchr(t, '\t');
            if (nx) *nx = 0;
            unesc(t);
            m.f[k] = *t ? t : NULL;
            if (!nx) break;
            t = nx + 1;
        }
        (void)save;
        if (n == ncap) {
            MEnt *ne = realloc(e, (size_t)(ncap ? ncap * 2 : 256) * sizeof(MEnt));
            if (!ne) { free(buf); break; }
            e = ne;
            ncap = ncap ? ncap * 2 : 256;
        }
        e[n++] = m;
    }
    free(line);
    fclose(f);
    if (n) qsort(e, (size_t)n, sizeof(MEnt), cmp_ment);
    *out = e;
    return n;
}

static void media_load(int sys) {
    if (sys < 0 || sys >= G.nsys || mtab[sys].loaded) return;
    mtab[sys].loaded = 1;
    mtab[sys].n = media_read(G.systems[sys].id, &mtab[sys].e);
}

/* Home counts "Most played" over every console's index. Reading them all
   takes seconds with a big scraped library, so a thread reads them after
   start-up and after each new index; Home counts again once they are in. A
   screen that needs one console's index sooner still reads it itself. */
static struct {
    SDL_Thread *t;
    SDL_atomic_t done;
    unsigned gen;                        /* the index it is reading */
    int nsys, n[MAX_SYSTEMS], want[MAX_SYSTEMS];
    char id[MAX_SYSTEMS][sizeof ((System *)0)->id];
    MEnt *e[MAX_SYSTEMS];
} mwarm;
static unsigned media_gen = 1, mwarm_gen;   /* the index in use, and the last one read ahead */
static int mwarm_thread(void *arg) {
    (void)arg;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    for (int i = 0; i < mwarm.nsys; i++) if (mwarm.want[i]) mwarm.n[i] = media_read(mwarm.id[i], &mwarm.e[i]);
    SDL_AtomicSet(&mwarm.done, 1);
    return 0;
}
/* every index in memory, or being read here (0: read by the thread, wait) */
static int media_ready(void) { return !mwarm.t && mwarm_gen == media_gen; }
static void media_warm_tick(void) {
    if (mwarm.t) {
        if (!SDL_AtomicGet(&mwarm.done)) return;
        SDL_WaitThread(mwarm.t, NULL);
        mwarm.t = NULL;
        for (int i = 0; i < mwarm.nsys; i++) {
            if (!mwarm.want[i]) continue;
            if (mwarm.gen == media_gen && i < G.nsys && !mtab[i].loaded && !strcmp(G.systems[i].id, mwarm.id[i])) {
                mtab[i].e = mwarm.e[i]; mtab[i].n = mwarm.n[i]; mtab[i].loaded = 1;
            } else {                     /* read meanwhile, or an old index */
                for (int k = 0; k < mwarm.n[i]; k++) free(mwarm.e[i][k].path);
                free(mwarm.e[i]);
            }
            mwarm.e[i] = NULL; mwarm.n[i] = 0;
        }
        if (mwarm.gen == media_gen) G.coll_dirty |= COLL_LISTS;
        return;
    }
    if (mwarm_gen == media_gen) return;
    mwarm_gen = mwarm.gen = media_gen;
    mwarm.nsys = G.nsys;
    SDL_AtomicSet(&mwarm.done, 0);
    for (int i = 0; i < G.nsys; i++) {
        mwarm.want[i] = !mtab[i].loaded && G.systems[i].rom_count > 0;
        mwarm.n[i] = 0; mwarm.e[i] = NULL;
        snprintf(mwarm.id[i], sizeof mwarm.id[i], "%s", G.systems[i].id);
    }
    mwarm.t = SDL_CreateThread(mwarm_thread, "media", NULL);
    if (!mwarm.t) G.coll_dirty |= COLL_LISTS;          /* Home reads them itself, as before */
}

static MEnt *media_get(int sys, const char *path) {
    if (sys < 0 || sys >= G.nsys) return NULL;
    media_load(sys);
    if (!mtab[sys].n) return NULL;
    MEnt k = {(char *)path, {0}};
    return bsearch(&k, mtab[sys].e, (size_t)mtab[sys].n, sizeof(MEnt), cmp_ment);
}

/* new index from ember-media: forget the old one */
static void media_index_check(void) {
    char p[PATH_LEN + 32];
    struct stat st;
    snprintf(p, sizeof p, "%s/media/.updated", G.data_dir);
    time_t m = stat(p, &st) == 0 ? st.st_mtime : 0;
    if (m == media_mtime) return;
    media_mtime = m;
    media_gen++;
    for (int i = 0; i < MAX_SYSTEMS; i++) {
        for (int k = 0; k < mtab[i].n; k++) free(mtab[i].e[k].path);
        free(mtab[i].e);
        mtab[i].e = NULL; mtab[i].n = 0; mtab[i].loaded = 0;
    }
}

/* play time: Ember's own, plus what another system on the card counted
   (Knulli/Batocera's gamelist.xml, through the media index) */
static long play_total(int sys, const char *path) {
    MEnt *m = media_get(sys, path);      /* (reads the console's index the first time) */
    long t = play_secs(path);
    if (m && m->f[MF_GAMETIME] && atol(m->f[MF_GAMETIME]) > 0) t += atol(m->f[MF_GAMETIME]);
    return t;
}

/* ---------- home tiles and collections ---------- */
static int pref_int(const char *name, int def);
static const char *HOME_PREF[18] = {"ember/home_fav", "ember/home_recent", "ember/home_multi", "ember/home_party", "ember/home_discover", "ember/home_search", "ember/home_genres", "ember/home_clock", "ember/home_calendar", "ember/home_photos", "ember/home_most", "ember/home_daily", "ember/home_media", "ember/home_shelves", "ember/home_mine", "ember/home_colls", "ember/home_player", "ember/home_nearby"};
static const char *HOME_NAME[18] = {"Favorites", "Recent", "2 Players", "3-4 Players", "Discover", "Search", "Genres", "Clock", "Calendar", "Photos", "Most played", "Today's game", "Music & videos", "Shelves", "My shelf", "Collections", "Who's playing", "Games nearby"};
#define NHOME 18
static int home_idx(enum TileKind k) { return k == T_FAV ? 0 : k == T_RECENT ? 1 : k == T_MULTI ? 2 : k == T_PARTY ? 3 : k == T_DISCOVER ? 4 : k == T_SEARCH ? 5 : k == T_GENRE ? 6 : k == T_CLOCK ? 7 : k == T_CALENDAR ? 8 : k == T_MOST ? 10 : k == T_DAILY ? 11 : k == T_MUSIC || k == T_VIDEOS ? 12 : k == T_SHELVES ? 13 : k == T_MINE ? 14 : k == T_COLL ? 15 : k == T_PLAYER ? 16 : k == T_NEARBY ? 17 : 9; }

/* console tiles taken off Home (Settings > Home screen): ids in DATA/ember/home-consoles-off.txt.
   The console's games stay everywhere else (Search, Shelves, Recent...). */
static unsigned char home_sys_off[MAX_SYSTEMS];
static void home_sys_load(void) {
    memset(home_sys_off, 0, sizeof home_sys_off);
    char p[PATH_LEN + 64], line[128];
    snprintf(p, sizeof p, "%s/ember/home-consoles-off.txt", G.data_dir);
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        for (int i = 0; i < G.nsys; i++) if (line[0] && !strcmp(G.systems[i].id, line)) home_sys_off[i] = 1;
    }
    fclose(f);
}
static void home_sys_save(void) {
    char p[PATH_LEN + 64];
    snprintf(p, sizeof p, "%s/ember", G.data_dir);
    pf_mkdirs(p);
    snprintf(p, sizeof p, "%s/ember/home-consoles-off.txt", G.data_dir);
    FILE *f = fopen(p, "w");                     /* small: written in place (rename can't replace on Windows) */
    if (!f) return;
    for (int i = 0; i < G.nsys; i++) if (home_sys_off[i]) fprintf(f, "%s\n", G.systems[i].id);
    fclose(f);
}

static void home_flags_load(void) {
    /* every list is shown at first except Genres */
    for (int i = 0; i < NHOME; i++) G.home_flags[i] = pref_int(HOME_PREF[i], i == 6 ? 0 : 1) != 0;
    home_sys_load();
}

static int near_seen_count(void);
static int shots_count(void);
static int kid_on(void);
static void kid_start(void);
static void kg_load(void);               /* Kids' games (kidgames.h) */
static int kg_active_count(void);
static int mine_count(void);             /* My shelf: your hand-picked games (kidgames.h) */
static int md_available(void);
/* Home is four stops, top to bottom, UP and DOWN moving between them without
   wrapping: Search, the main row (G.tiles), a second row (home2: calendar,
   photos, music, videos, clock) and Settings. The second row is skipped when
   everything on it is hidden. */
static Tile home2[8];
static int nhome2, home2_sel;
static int home_lv;                      /* -1 Search, 0 the main row, 1 the second row, 2 Settings */
static void build_tiles(void) {
    Tile prev = G.ntiles && G.home_sel < G.ntiles ? G.tiles[G.home_sel] : (Tile){T_SYS, -1};
    Tile prev2 = nhome2 && home2_sel < nhome2 ? home2[home2_sel] : (Tile){T_SYS, -1};
    G.ntiles = nhome2 = 0;
    if (kid_on()) {                        /* Kid mode: the games you picked for kids (kidgames.h) */
        kg_load();
        G.coll_dirty |= COLL_ALL;
        if (kg_active_count() > 0) { G.tiles[G.ntiles++] = (Tile){T_KIDS, -1}; goto keep_sel; }
        /* none picked: Favorites and your collections, as before */
        G.tiles[G.ntiles++] = (Tile){T_FAV, -1};
        if (G.home_flags[13]) G.tiles[G.ntiles++] = (Tile){T_SHELVES, -1};   /* the same games, as shelves (shelves.h) */
        for (int k = 0; k < ncolls; k++) G.tiles[G.ntiles++] = (Tile){T_COLL, k};
        goto keep_sel;
    }
    if (G.home_flags[17] && near_seen_count() > 0) G.tiles[G.ntiles++] = (Tile){T_NEARBY, -1};   /* someone on this Wi-Fi is hosting */
    if (!DESKTOP && G.home_flags[14]) { kg_load(); G.tiles[G.ntiles++] = (Tile){T_MINE, -1}; }   /* My shelf, first (myshelf.h) */
    if (G.home_flags[0]) G.tiles[G.ntiles++] = (Tile){T_FAV, -1};
    if (G.home_flags[1]) G.tiles[G.ntiles++] = (Tile){T_RECENT, -1};
    if (G.home_flags[13] && G.nvis) G.tiles[G.ntiles++] = (Tile){T_SHELVES, -1};   /* the library as a bookcase (shelves.h) */
    if (G.home_flags[11] && daily_has()) G.tiles[G.ntiles++] = (Tile){T_DAILY, -1};   /* Today's game (daily.h) */
    if (G.home_flags[10]) G.tiles[G.ntiles++] = (Tile){T_MOST, -1};
    if (G.home_flags[15]) for (int k = 0; k < ncolls; k++) G.tiles[G.ntiles++] = (Tile){T_COLL, k};
    if (G.home_flags[4]) G.tiles[G.ntiles++] = (Tile){T_DISCOVER, -1};
    if (G.home_flags[6]) G.tiles[G.ntiles++] = (Tile){T_GENRE, -1};
    for (int i = 0; i < G.nvis; i++) if (!home_sys_off[G.vis[i]]) G.tiles[G.ntiles++] = (Tile){T_SYS, G.vis[i]};
    if (G.home_flags[2]) G.tiles[G.ntiles++] = (Tile){T_MULTI, -1};
    if (G.home_flags[3]) G.tiles[G.ntiles++] = (Tile){T_PARTY, -1};
    /* the second row (DOWN once) */
    if (G.home_flags[8]) home2[nhome2++] = (Tile){T_CALENDAR, -1};
    if (G.home_flags[9]) home2[nhome2++] = (Tile){T_PHOTOS, -1};
    if (G.home_flags[9] && shots_count() > 0) home2[nhome2++] = (Tile){T_SHOTS, -1};   /* with Photos, once there are some */
    if (G.home_flags[12] && md_available()) {          /* Ember's music and video players (media.h) */
        home2[nhome2++] = (Tile){T_MUSIC, -1};
        home2[nhome2++] = (Tile){T_VIDEOS, -1};
    }
    if (G.home_flags[7]) home2[nhome2++] = (Tile){T_CLOCK, -1};
    for (int i = 0; i < nhome2; i++)
        if (home2[i].kind == prev2.kind) { home2_sel = i; break; }
    if (home2_sel >= nhome2) home2_sel = nhome2 ? nhome2 - 1 : 0;
    if (G.home_flags[16] && prof_count() >= 2) G.tiles[G.ntiles++] = (Tile){T_PLAYER, -1};   /* Who's playing (profiles.h) */
    /* Search and Settings have no tiles: they are the stops above and below the rows */
keep_sel:
    if (kid_on() || (home_lv == 1 && !nhome2)) home_lv = 0;
    /* stay on the same tile if it is still there */
    for (int i = 0; i < G.ntiles; i++)
        if (G.tiles[i].kind == prev.kind && G.tiles[i].sys == prev.sys) { G.home_sel = i; return; }
    if (G.home_sel >= G.ntiles) G.home_sel = G.ntiles - 1;
    if (G.home_sel < 0) G.home_sel = 0;
}

static const char *sys_name(int sys) { return sys >= 0 && sys < G.nsys ? G.systems[sys].name : "?"; }

/* Settings > Home screen rows: k < NHOME a list, k >= HS_SYS a console (k - HS_SYS).
   Search (list 5) has no row: it is always Home's top stop, as Settings is the bottom one. */
#define HS_SYS 1000
static int homeset_lists(void) { return NHOME - 1 - (DESKTOP ? 1 : 0); }   /* My shelf is handheld only */
static int homeset_rows(void) { return homeset_lists() + G.nvis; }
static int homeset_row(int r) {
    int nl = homeset_lists();
    if (r < nl) {
        int k = r >= 5 ? r + 1 : r;                 /* past Search */
        return DESKTOP && k >= 14 ? k + 1 : k;
    }
    return HS_SYS + G.vis[r - nl];
}
static int homeset_shown(int k) { return k >= HS_SYS ? !home_sys_off[k - HS_SYS] : G.home_flags[k]; }

/* games for a collection tile; out NULL only counts */
static void media_load(int sys);
static MEnt *media_get(int sys, const char *path);
static int is_fav(const char *path);
static int is_hidden(const char *path);
static int hidden_shown(void);
static int hidden_skip(const char *path);
/* ---------- Discover: a daily pick of games worth trying ----------
   Scores every game the media index knows: its rating, whether its genre is
   one you play (favorites and recent games), whether you have never played it,
   and a little daily shuffle so the list changes each day. */
typedef struct { MEnt *m; int sys; int score; } Pick;
static int cmp_pick(const void *a, const void *b) { return ((const Pick *)b)->score - ((const Pick *)a)->score; }
static int is_recent(const char *path) {
    for (int i = 0; i < G.nrecent; i++) if (!strcmp(G.recent[i].path, path)) return 1;
    return 0;
}

/* the genres of your favorites and recent games (up to 8) */
static int liked_genres(char liked[8][48]) {
    int nliked = 0;
    for (int pass = 0; pass < 2; pass++) {
        int cnt = pass == 0 ? G.ngopts : G.nrecent;
        for (int i = 0; i < cnt && nliked < 8; i++) {
            const char *path, *sid;
            if (pass == 0) { if (strcmp(G.gopts[i].key, "fav")) continue; path = G.gopts[i].path; sid = G.gopts[i].val; }
            else { path = G.recent[i].path; sid = G.recent[i].sys; }
            MEnt *m = media_get(find_system(sid), path);
            if (!m || !m->f[MF_GENRE]) continue;
            int dup = 0;
            for (int k = 0; k < nliked; k++) dup |= !strcmp(liked[k], m->f[MF_GENRE]);
            if (!dup) snprintf(liked[nliked++], sizeof liked[0], "%s", m->f[MF_GENRE]);
        }
    }
    return nliked;
}

static int discover_build(Rom *out, int max) {
    char liked[8][48];
    int nliked = liked_genres(liked);
    int day = (int)(time(NULL) / 86400), cap = 0, n = 0;
    Pick *pk = NULL;
    for (int v = 0; v < G.nvis; v++) {
        int sys = G.vis[v];
        if (!strcmp(G.systems[sys].core, "port")) continue;
        media_load(sys);
        for (int i = 0; i < mtab[sys].n; i++) {
            MEnt *m = &mtab[sys].e[i];
            if (!m->f[MF_IMAGE] && !m->f[MF_DESC]) continue;     /* nothing to show for it */
            int sc = m->f[MF_RATING] ? (int)(atof(m->f[MF_RATING]) * 60) : 25;
            for (int k = 0; k < nliked; k++) if (m->f[MF_GENRE] && !strcmp(liked[k], m->f[MF_GENRE])) sc += 30;
            int played = (m->f[MF_PLAYCOUNT] && atoi(m->f[MF_PLAYCOUNT]) > 0) || is_recent(m->path);
            if (!played) sc += 15; else sc -= 40;
            if (m->f[MF_VIDEO]) sc += 5;
            unsigned h = 2166136261u + (unsigned)day * 7919u;
            for (const char *c = m->path; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
            sc += (int)(h % 25);
            if (n == cap) { cap = cap ? cap * 2 : 512; pk = realloc(pk, (size_t)cap * sizeof *pk); }
            pk[n++] = (Pick){m, sys, sc};
        }
    }
    if (n) qsort(pk, (size_t)n, sizeof *pk, cmp_pick);
    int k = 0;
    for (int i = 0; i < n && k < max && k < 40; i++) {
        if (!file_exists(pk[i].m->path) || hidden_skip(pk[i].m->path)) continue;
        Rom *r = &out[k++];
        snprintf(r->path, sizeof r->path, "%s", pk[i].m->path);
        const char *b = strrchr(r->path, '/');
        make_label(b ? b + 1 : r->path, r->label, sizeof r->label);
        r->sys = (short)pk[i].sys;
        r->fav = (signed char)is_fav(r->path);
        r->players = 0;
    }
    free(pk);
    return k;
}

/* ---------- Most played: Ember's play time and what other systems counted ---------- */
typedef struct { const char *path; int sys; long t; } MostP;
static int cmp_most(const void *a, const void *b) {
    long x = ((const MostP *)a)->t, y = ((const MostP *)b)->t;
    return x < y ? 1 : x > y ? -1 : 0;
}

static int most_build(Rom *out, int max) {
    MostP *v = NULL;
    int n = 0, cap = 0;
    for (int pass = 0; pass < 2; pass++) {
        int cnt = pass == 0 ? G.ngopts : G.nvis;
        for (int i = 0; i < cnt; i++) {
            /* pass 0: games Ember timed; pass 1: games another system timed (and Ember didn't) */
            int sys, ne = 1;
            if (pass == 0) {
                if (strcmp(G.gopts[i].key, "ptime")) continue;
                const char *sid = gopt_get(G.gopts[i].path, "psys");
                if (!sid || (sys = find_system(sid)) < 0) continue;
            } else {
                sys = G.vis[i];
                if (out || media_ready()) media_load(sys);     /* (only a count: not before the thread has them) */
                ne = mtab[sys].n;
            }
            for (int k = 0; k < ne; k++) {
                const char *path = pass == 0 ? G.gopts[i].path : mtab[sys].e[k].path;
                if (pass == 1 && (!mtab[sys].e[k].f[MF_GAMETIME] || atol(mtab[sys].e[k].f[MF_GAMETIME]) <= 0 || gopt_get(path, "ptime"))) continue;
                long t = play_total(sys, path);
                if (t < 60) continue;
                if (n == cap) {
                    cap = cap ? cap * 2 : 64;
                    MostP *nv = realloc(v, sizeof *v * (size_t)cap);
                    if (!nv) { free(v); return 0; }
                    v = nv;
                }
                v[n++] = (MostP){path, sys, t};
            }
        }
    }
    if (n) qsort(v, (size_t)n, sizeof *v, cmp_most);
    int k = 0;
    for (int i = 0; i < n && k < max && k < 50; i++) {
        if (!(out ? file_exists(v[i].path) : file_known(v[i].path)) || hidden_skip(v[i].path)) continue;
        if (out) {
            Rom *r = &out[k];
            snprintf(r->path, sizeof r->path, "%s", v[i].path);
            const char *b = strrchr(r->path, '/');
            char pt[48];
            make_label(b ? b + 1 : r->path, r->label, sizeof r->label);
            fmt_playtime(v[i].t, pt, sizeof pt);
            size_t l = strlen(r->label);
            snprintf(r->label + l, sizeof r->label - l, "  \xC2\xB7  %s", pt);
            r->sys = (short)v[i].sys;
            r->fav = (signed char)is_fav(r->path);
            r->players = 0;
        }
        k++;
    }
    free(v);
    return k;
}

/* ---------- Genres: games by kind across every console ----------
   Scraped genres look like "Shoot'em Up / Vertical" or "Racing, Driving";
   the list groups them by the main part. */
static void genre_main(const char *g, char *out, size_t n) {
    out[0] = 0;
    if (!g) return;
    while (*g == ' ') g++;
    size_t k = 0;
    for (; g[k] && k + 1 < n; k++) {
        if (g[k] == '/' || g[k] == ',' || (g[k] == ' ' && g[k + 1] == '/')) break;
        out[k] = g[k];
    }
    out[k] = 0;
    while (k && out[k - 1] == ' ') out[--k] = 0;
    static const char *SAME[][2] = {{"Sports with animals", "Sports"}, {"Asiatic board game", "Board game"},
                                    {"Lightgun Shooter", "Shooter"}, {"Role Playing Game", "Role-Playing"},
                                    {"Role-Playing Game", "Role-Playing"}, {"RPG", "Role-Playing"}, {"Shmup", "Shoot'em Up"},
                                    {"Shoot-'em-up", "Shoot'em Up"}, {"Beat-'em-up", "Beat'em Up"}, {"Platformer", "Platform"}};
    for (size_t i = 0; i < sizeof SAME / sizeof *SAME; i++)
        if (!strcasecmp(out, SAME[i][0])) { snprintf(out, n, "%s", SAME[i][1]); break; }
    if (out[0] >= 'a' && out[0] <= 'z') out[0] = (char)(out[0] - 32);
}

static int cmp_genre(const void *a, const void *b) { return strcasecmp((const char *)a, (const char *)b); }

static void genres_build(void) {
    G.ngenres = 0;
    for (int v = 0; v < G.nvis; v++) {
        int sys = G.vis[v];
        if (!strcmp(G.systems[sys].core, "port")) continue;
        media_load(sys);
        for (int i = 0; i < mtab[sys].n; i++) {
            char g[40];
            genre_main(mtab[sys].e[i].f[MF_GENRE], g, sizeof g);
            if (!g[0]) continue;
            int k = 0;
            while (k < G.ngenres && strcasecmp(G.genres[k], g)) k++;
            if (k == G.ngenres) {
                if (G.ngenres == 64) continue;
                snprintf(G.genres[k], sizeof G.genres[k], "%s", g);
                G.genre_n[k] = 0;
                G.ngenres++;
            }
            G.genre_n[k]++;
        }
    }
    /* alphabetical, counts kept with their names */
    struct { char name[40]; int n; } t[64];
    for (int i = 0; i < G.ngenres; i++) { memcpy(t[i].name, G.genres[i], sizeof t[i].name); t[i].n = G.genre_n[i]; }
    qsort(t, (size_t)G.ngenres, sizeof t[0], cmp_genre);
    for (int i = 0; i < G.ngenres; i++) { memcpy(G.genres[i], t[i].name, sizeof G.genres[i]); G.genre_n[i] = t[i].n; }
}

static const char *genre_label(int i, char *b, size_t n) {
    snprintf(b, n, "%s  \xC2\xB7  %d game%s", G.genres[i], G.genre_n[i], G.genre_n[i] == 1 ? "" : "s");
    return b;
}

/* lower case letters and digits only, so "zelda", "Zelda:" and "ZELDA" match */
static void search_norm(const char *in, char *out, size_t n) {
    size_t j = 0;
    for (; *in && j + 1 < n; in++) {
        unsigned char c = (unsigned char)*in;
        if (isalnum(c)) out[j++] = (char)tolower(c);
        else if (c >= 0x80) out[j++] = (char)c;   /* keep accented letters as they are */
    }
    out[j] = 0;
}

static int kg_build(Rom *out, int max);
static int kg_build_who(const char *who, Rom *out, int max);
static int coll_build(enum TileKind kind, Rom *out, int max) {
    int n = 0;
    if (kind == T_KIDS) {
        n = kg_build(out, max);
    } else if (kind == T_MINE) {
        n = kg_build_who("@me", out, max);
        if (out) for (int i = 0; i < n; i++) out[i].fav = (signed char)is_fav(out[i].path);
    } else if (kind == T_FAV) {
        for (int i = 0; i < G.ngopts && n < max; i++) {
            if (strcmp(G.gopts[i].key, "fav")) continue;
            int sys = find_system(G.gopts[i].val);
            if (sys < 0 || !(out ? file_exists(G.gopts[i].path) : file_known(G.gopts[i].path)) || hidden_skip(G.gopts[i].path)) continue;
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
    } else if (kind == T_COLL) {
        for (int i = 0; i < ncents && n < max; i++) {
            if (strcmp(cents[i].name, G.cur_coll)) continue;
            int sys = find_system(cents[i].sys);
            if (sys < 0 || !file_exists(cents[i].path) || hidden_skip(cents[i].path)) continue;
            if (out) {
                Rom *r = &out[n];
                snprintf(r->path, sizeof r->path, "%s", cents[i].path);
                const char *b = strrchr(r->path, '/');
                make_label(b ? b + 1 : r->path, r->label, sizeof r->label);
                if (is_hidden(r->path)) { size_t l = strlen(r->label); snprintf(r->label + l, sizeof r->label - l, "  (hidden)"); }
                r->sys = (short)sys;
                r->fav = (signed char)is_fav(r->path);
                r->players = 0;
            }
            n++;
        }
    } else if (kind == T_MOST) {
        return most_build(out, max);            /* already in its own order */
    } else if (kind == T_DISCOVER) {
        if (out) n = discover_build(out, max);
        return n;                               /* already in its own order */
    } else if (kind == T_GENRE) {
        if (!out) return 0;
        for (int v = 0; v < G.nvis && n < max; v++) {
            int sys = G.vis[v];
            if (!strcmp(G.systems[sys].core, "port")) continue;
            media_load(sys);
            for (int i = 0; i < mtab[sys].n && n < max; i++) {
                MEnt *m = &mtab[sys].e[i];
                char g[40];
                genre_main(m->f[MF_GENRE], g, sizeof g);
                if (strcasecmp(g, G.cur_genre) || !file_exists(m->path) || hidden_skip(m->path)) continue;
                Rom *r = &out[n++];
                snprintf(r->path, sizeof r->path, "%s", m->path);
                const char *b = strrchr(r->path, '/');
                make_label(b ? b + 1 : r->path, r->label, sizeof r->label);
                r->sys = (short)sys;
                r->fav = (signed char)is_fav(r->path);
                r->players = 0;
            }
        }
    } else if (kind == T_SEARCH) {
        if (!out) return 0;
        char q[80];
        search_norm(G.search_query, q, sizeof q);
        if (!q[0]) return 0;
        if (!G.scratch) G.scratch = calloc(MAX_ROMS, sizeof(Rom));
        for (int v = 0; v < G.nvis && n < max; v++) {
            int sys = G.vis[v];
            if (G.search_sys >= 0 && sys != G.search_sys) continue;
            int got = scan_system(&G.systems[sys], G.scratch, MAX_ROMS);
            for (int i = 0; i < got && n < max; i++) {
                char l[300];
                search_norm(G.scratch[i].label, l, sizeof l);
                int hit = strstr(l, q) != NULL;
                if (!hit) {                     /* the full title from the game info too */
                    MEnt *me = media_get(sys, G.scratch[i].path);
                    if (me && me->f[MF_NAME]) { search_norm(me->f[MF_NAME], l, sizeof l); hit = strstr(l, q) != NULL; }
                }
                if (hit) out[n++] = G.scratch[i];
            }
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

/* games for 2 or more and for 3 or more: every console's folders are read, so
   both are counted in one go (a big library takes seconds) */
static void coll_count_players(void) {
    int multi = 0, party = 0;
    if (!G.scratch) G.scratch = calloc(MAX_ROMS, sizeof(Rom));
    if ((G.home_flags[2] || G.home_flags[3]) && G.scratch)
        for (int v = 0; v < G.nvis; v++) {
            int got = scan_system(&G.systems[G.vis[v]], G.scratch, MAX_ROMS);
            for (int i = 0; i < got; i++) {
                int pl = game_players(G.vis[v], G.scratch[i].path);
                multi += pl >= 2;
                party += pl >= 3;
            }
        }
    G.coll_count[T_MULTI] = SDL_min(multi, MAX_ROMS);
    G.coll_count[T_PARTY] = G.home_flags[3] ? SDL_min(party, MAX_ROMS) : 0;
}

/* coll_dirty: COLL_LISTS (back from a list: favourites or play times may have
   changed) is quick; COLL_ALL (the games, the player counts or what is hidden
   changed) reads the cards again */
static void coll_counts(void) {
    if (!G.coll_dirty) return;
    int all = G.coll_dirty & COLL_ALL;
    Uint32 t0 = SDL_GetTicks();
    G.coll_dirty = 0;
    G.coll_count[T_FAV] = coll_build(T_FAV, NULL, MAX_ROMS);
    if (all) coll_count_players();
    G.coll_count[T_MOST] = G.home_flags[10] ? coll_build(T_MOST, NULL, MAX_ROMS) : 0;
    G.coll_count[T_KIDS] = kid_on() ? coll_build(T_KIDS, NULL, MAX_ROMS) : 0;
    if (SDL_GetTicks() - t0 > 100) fprintf(stderr, "ember: counting the lists took %u ms (%s)\n", SDL_GetTicks() - t0, all ? "all" : "lists");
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

/* the battery, read at most every 2 s (the header asks every frame) */
static int battery_percent_now(int *charging);
static int battery_percent(int *charging) {
    static Uint32 at;
    static int pct = -1, chg;
    if (!at || SDL_GetTicks() - at > 2000) { pct = battery_percent_now(&chg); at = SDL_GetTicks(); }
    *charging = chg;
    return pct;
}
static int battery_percent_now(int *charging) {
    char dir[PATH_LEN], p[PATH_LEN + 32];
    glob_t g;
    int pct = -1;
    *charging = 0;
    if (glob(DESKTOP ? "/sys/class/power_supply/BAT*" : "/sys/class/power_supply/*", 0, NULL, &g) == 0) {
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

/* a TV is connected and in use (ember-hwd switches the picture over) */
static int hdmi_active(void) {
    if (DESKTOP) return 0;
    if (getenv("EMBER_TV")) return 1;    /* dev aid: EMBER_TV=1280x720, as if a TV were connected */
    static Uint32 at;                    /* read at most every 0.5 s */
    static int on;
    if (at && SDL_GetTicks() - at < 500) return on;
    at = SDL_GetTicks();
    on = 0;
    FILE *f = fopen(RP("/run/ember-hdmi"), "r");
    if (!f) return 0;
    int v = 0;
    if (fscanf(f, "%d", &v) != 1) v = 0;
    fclose(f);
    return on = v == 1;
}

/* the picture size for the TV: 1280x720, else 1920x1080, else 0x0 (leave the
   TV's mode as it is). The screen used to stay at the built-in screen's
   720x480, a 4:3 TV signal that widescreen TVs stretch out. */
static void tv_mode(int *w, int *h) {
    *w = *h = 0;
    if (getenv("EMBER_TV")) { if (sscanf(getenv("EMBER_TV"), "%dx%d", w, h) != 2) *w = *h = 0; return; }
    glob_t g;
    if (glob("/sys/class/drm/card*-HDMI-A-*/modes", 0, NULL, &g) != 0) return;
    int has720 = 0, has1080 = 0;
    for (size_t i = 0; i < g.gl_pathc; i++) {
        FILE *f = fopen(g.gl_pathv[i], "r");
        char l[64];
        while (f && fgets(l, sizeof l, f)) {
            if (!strncmp(l, "1280x720", 8) && (l[8] == '\n' || l[8] == 0)) has720 = 1;
            if (!strncmp(l, "1920x1080", 9) && (l[9] == '\n' || l[9] == 0)) has1080 = 1;
        }
        if (f) fclose(f);
    }
    globfree(&g);
    if (has720) { *w = 1280; *h = 720; }
    else if (has1080) { *w = 1920; *h = 1080; }
}

/* TV mode (tv.h): on the TV the launcher is laid out for the couch (bigger
   tiles, text and rows, box art) unless Settings > TV turns that off */
static int tv_big(void) { return hdmi_active() && pref_int("ember/tv_layout", 1); }

/* a charger is connected (also true while charging is paused) */
static int battery_plugged(void) {
    if (DESKTOP) return 0;
    static Uint32 at;                    /* read at most every second */
    static int on;
    if (at && SDL_GetTicks() - at < 1000) return on;
    at = SDL_GetTicks();
    return on = read_int_file(env_or("EMBER_USB_ONLINE", "/sys/class/power_supply/axp20x-usb/online"), 0) == 1;
}

/* Settings > Confirm button: 0 = A confirms, B cancels (default);
   1 = B (the bottom button) confirms and A cancels, everywhere */
static int confirm_b;
static const char *PLUGGED_NAMES[3] = {"Ask each time", "Run from charger", "Charge battery"};
/* A USB-C hub ("dongle") in the handheld's port (linux patch 0166): 0 none,
   1 the console powers it, 2 a charger in the hub charges the console,
   3 nothing powers it. EMBER_USB_HOST_POWER overrides the file for tests. */
#define USB_HOST_VBUS "/sys/module/phy_sun4i_usb/parameters/host_vbus"
#define USB_HOST_CHECK "/sys/module/phy_sun4i_usb/parameters/host_vbus_check"
static int usbhub_state(void) {
    return read_int_file(env_or("EMBER_USB_HOST_POWER", "/sys/module/phy_sun4i_usb/parameters/host_power"), 0);
}

/* Brightness: the user-facing 1-100% is mapped on a curve (pct^2) from the
   dimmest level that can be seen up to full. The kernel bends the levels once
   more (CIE 1931), so the bottom 1% of them light nothing at all: 1% must not
   start below that. Same mapping in ember-settings and S20hardware. */
static int backlight_min(int max) { return max / 100 > 1 ? max / 100 : 1; }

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
    int lo = backlight_min(max);
    int raw = lo + (int)((long)(max - lo) * pct * pct / 10000);
    snprintf(p, sizeof p, "%s/brightness", dir);
    write_int_file(p, raw);
    snprintf(p, sizeof p, "%s/brightness", G.data_dir);       /* restored at boot */
    write_int_file(p, raw);
    snprintf(p, sizeof p, "%s/brightness_pct", G.data_dir);
    write_int_file(p, pct);
}

static void brightness_load(void) {
    if (DESKTOP) { G.bright = -1; return; }
    char dir[PATH_LEN], p[PATH_LEN + 32];
    int max;
    snprintf(p, sizeof p, "%s/brightness_pct", G.data_dir);
    G.bright = read_int_file(p, -1);
    if (G.bright >= 1 && G.bright <= 100) return;
    G.bright = -1;
    if (!backlight(dir, sizeof dir, &max)) return;
    snprintf(p, sizeof p, "%s/brightness", dir);
    int raw = read_int_file(p, max);
    int lo = backlight_min(max);
    G.bright = raw > lo && max > lo ? (int)(SDL_sqrt((double)(raw - lo) * 10000.0 / (max - lo)) + 0.5) : 1;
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
    char *argv[] = {"ember-volume", "set", arg, NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    G.vol_pid = pid > 0 ? pid : 0;
}

static void volume_set(int pct) {
    if (DESKTOP) return;                 /* the computer has its own volume */
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    G.volume = pct;
    /* one mixer update at a time; a held button only applies the latest level */
    if (G.vol_pid > 0) G.vol_pending = pct;
    else { G.vol_pending = -1; volume_spawn(pct); }
}

static void volume_reap(void) {
    if (pf_done(G.vol_pid, NULL)) {
        G.vol_pid = 0;
        if (G.vol_pending >= 0) { int v = G.vol_pending; G.vol_pending = -1; volume_spawn(v); }
    }
}

/* ---------- input ---------- */
/* Opens the gamepads that aren't open yet and closes the ones that are gone.
   Pads that stay connected are kept open: closing and reopening them (it used
   to happen every 5 seconds) lost a release that came in between, and the
   launcher then kept scrolling as if the direction were still held. */
static void open_pads(void) {
#ifdef EMBER_DESKTOP
    dk_open_pads();
#elif defined(__linux__)
    glob_t g;
    if (glob("/dev/input/event*", 0, NULL, &g) != 0) g.gl_pathc = 0;
    dev_t now[64];
    int nnow = 0;
    for (size_t i = 0; i < g.gl_pathc && nnow < 64; i++) {
        struct stat st;
        if (stat(g.gl_pathv[i], &st) == 0) now[nnow++] = st.st_rdev;
    }
    /* drop the pads that went away */
    for (int i = 0; i < G.npads;) {
        int there = 0;
        for (int k = 0; k < nnow; k++) if (now[k] == G.pad_dev[i]) there = 1;
        struct stat st;
        if (there && fstat(G.pads[i], &st) == 0 && st.st_rdev == G.pad_dev[i]) { i++; continue; }
        close(G.pads[i]);
        int last = --G.npads;
        G.pads[i] = G.pads[last]; G.pad_dev[i] = G.pad_dev[last];
        G.absx[i] = G.absx[last]; G.absy[i] = G.absy[last];
        G.stick_x[i] = G.stick_x[last]; G.stick_y[i] = G.stick_y[last];
        G.held = A_NONE;                     /* whatever it held is let go */
    }
    for (size_t i = 0; i < g.gl_pathc && G.npads < MAX_PADS; i++) {
        struct stat st;
        if (stat(g.gl_pathv[i], &st) != 0) continue;
        int open_already = 0;
        for (int k = 0; k < G.npads; k++) if (G.pad_dev[k] == st.st_rdev) open_already = 1;
        if (open_already) continue;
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
            G.pad_dev[k] = st.st_rdev;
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

/* is a direction really still held on some pad? (asks the devices, so a
   missed release can't keep a list scrolling) */
static int dir_still_held(int a) {
#ifdef EMBER_DESKTOP
    return dk_dir_held(a);
#elif defined(__linux__)
    static const int code[4] = {BTN_DPAD_UP, BTN_DPAD_DOWN, BTN_DPAD_LEFT, BTN_DPAD_RIGHT};
    int d = a - A_UP;                       /* A_UP, A_DOWN, A_LEFT, A_RIGHT in order */
    if (d < 0 || d > 3) return 0;
    for (int i = 0; i < G.npads; i++) {
        unsigned long keys[(KEY_MAX + 1) / (8 * sizeof(unsigned long)) + 1];
        memset(keys, 0, sizeof keys);
        if (ioctl(G.pads[i], EVIOCGKEY(sizeof keys), keys) >= 0 &&
            (keys[code[d] / (8 * sizeof(unsigned long))] >> (code[d] % (8 * sizeof(unsigned long))) & 1)) return 1;
        struct input_absinfo ai;
        int axis = d < 2 ? ABS_HAT0Y : ABS_HAT0X, want = d == 0 || d == 2 ? -1 : 1;
        if (ioctl(G.pads[i], EVIOCGABS(axis), &ai) == 0 && ai.maximum > ai.minimum && (ai.value < 0 ? -1 : ai.value > 0) == want) return 1;
        int *cur = d < 2 ? &G.stick_y[i] : &G.stick_x[i];
        if (*cur == want) return 1;
    }
    return 0;
#else
    (void)a;
    return 1;
#endif
}

static void close_pads(void) {
#ifdef EMBER_DESKTOP
    dk_close_pads();
#endif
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
    case SDLK_AC_BACK: return A_BACK;  /* Android's back button or gesture */
    case SDLK_TAB: case SDLK_m: return A_MENU;
    case SDLK_PAGEUP: case SDLK_q: return A_PGUP;
    case SDLK_PAGEDOWN: case SDLK_w: return A_PGDN;
    case SDLK_c: return A_X;
    case SDLK_v: return A_Y;
    case SDLK_s: return A_CANCEL;
    case SDLK_f: return A_SEARCH;
    case SDLK_o: return A_OPTS;        /* what a TV remote's held OK does */
    default: return A_NONE;
    }
}

#if defined(__linux__) && !defined(EMBER_DESKTOP)
static enum Action evdev_action_raw(int code);
static enum Action evdev_action(int code) {
    enum Action a = evdev_action_raw(code);
    if (confirm_b && a == A_OK) return A_BACK;
    if (confirm_b && a == A_BACK) return A_OK;
    return a;
}
static enum Action evdev_action_raw(int code) {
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
    case BTN_TR2: return A_SEARCH;     /* R2: search */
    case BTN_TRIGGER_HAPPY6: return A_OPTS;   /* a TV remote's OK held (ember-padd) */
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

/* ---------- holding a direction in a game list: after 5 seconds it goes a
   letter at a time (A, B, C...), the letter shown big, so a long list
   crosses quickly ---------- */
#define LETTER_HOLD_MS 5000
static char letter_shown;
static Uint32 letter_until;
static char game_letter(int i) {
    for (const char *p = G.roms[i].label; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (isalpha(c)) return (char)toupper(c);
        if (isdigit(c)) return '#';
    }
    return '#';
}
/* the first game of the next (or this, going back: the previous) letter */
static int letter_step(enum Action a) {
    if (G.nroms < 2) return 0;
    int fwd = a == A_DOWN || a == A_RIGHT, s = G.game_sel;
    char cur = game_letter(s);
    if (fwd) {
        while (s < G.nroms - 1 && game_letter(s) == cur) s++;
        if (game_letter(s) == cur) return 0;            /* already the last letter */
    } else {
        /* back to the start of this letter, or if there already, of the one before */
        if (s > 0 && game_letter(s - 1) == cur) { while (s > 0 && game_letter(s - 1) == cur) s--; }
        else if (s > 0) { s--; char p = game_letter(s); while (s > 0 && game_letter(s - 1) == p) s--; }
        else return 0;
    }
    G.game_sel = s;
    letter_shown = game_letter(s);
    letter_until = SDL_GetTicks() + 700;
    return 1;
}
/* the music and video lists do the same, sooner (media.h) */
#define MD_LETTER_HOLD_MS 2000
static int md_letter_step(enum Action a);
/* Returns one action per call; repeats held directions, faster the longer
   they are held (so sliders sweep 1% at a time but still cross quickly). */
static enum Action poll_pads(void) {
#if defined(__linux__) && !defined(EMBER_DESKTOP)
    struct input_event ev;
    for (int i = 0; i < G.npads; i++) {
        ssize_t n;
        if ((n = read(G.pads[i], &ev, 0)) < 0 && errno == ENODEV) {
            /* unplugged: drop it now, so a pad that reconnects under the same
               /dev/input/event number is opened afresh */
            close(G.pads[i]);
            int last = --G.npads;
            G.pads[i] = G.pads[last]; G.pad_dev[i] = G.pad_dev[last];
            G.absx[i] = G.absx[last]; G.absy[i] = G.absy[last];
            G.stick_x[i] = G.stick_x[last]; G.stick_y[i] = G.stick_y[last];
            G.held = A_NONE;
            i--;
            continue;
        }
        while ((n = read(G.pads[i], &ev, sizeof ev)) == (ssize_t)sizeof ev) {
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
    if (G.held && SDL_GetTicks() >= G.repeat_at && is_dir(G.held) && !dir_still_held(G.held)) G.held = A_NONE;
    if (G.held && SDL_GetTicks() >= G.repeat_at) {
        Uint32 t = SDL_GetTicks() - G.held_since;
        if (t > LETTER_HOLD_MS && G.screen == SCR_GAMES && is_dir(G.held) && letter_step(G.held)) {
            G.repeat_at = SDL_GetTicks() + 350;          /* a letter about three times a second */
            return A_NONE;
        }
        if (t > MD_LETTER_HOLD_MS && G.screen == SCR_MUSIC && (G.held == A_UP || G.held == A_DOWN) && md_letter_step(G.held)) {
            G.repeat_at = SDL_GetTicks() + 350;
            return A_NONE;
        }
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

/* text sizes as laid out */
static int from_px(int v) { return ui_scale == 1.0f ? v : (int)ceilf(v / ui_scale); }
static int text_size(TTF_Font *f, const char *t, int *w) {
    int px = 0, r = TTF_SizeUTF8(f, t, &px, NULL);
    *w = from_px(px);
    return r;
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
/* ---------- languages: /usr/share/ember/lang/<code>.txt, one
   "English text<TAB>translation" per line. Every string on screen passes
   through draw_text, which swaps in the translation when there is one. ---------- */
typedef struct { char *en, *tr; } TrPair;
static TrPair *tr_tab;
static int tr_n;
static const char *LANGS[][3] = {   /* code, name, RetroArch's user_language */
    {"en", "English", "0"}, {"es", "Espa\xC3\xB1ol", "3"}, {"pt", "Portugu\xC3\xAAs", "7"},
    {"fr", "Fran\xC3\xA7" "ais", "2"}, {"de", "Deutsch", "4"},
};
#define NLANGS ((int)(sizeof LANGS / sizeof LANGS[0]))
static int lang_sel;

static int cmp_tr(const void *a, const void *b) { return strcmp(((const TrPair *)a)->en, ((const TrPair *)b)->en); }

static void lang_load(int i) {
    for (int k = 0; k < tr_n; k++) free(tr_tab[k].en);
    free(tr_tab);
    tr_tab = NULL; tr_n = 0;
    lang_sel = i >= 0 && i < NLANGS ? i : 0;
    if (lang_sel == 0) return;
    char p[256];
    snprintf(p, sizeof p, "%s/%s.txt", env_or("EMBER_LANG_DIR", SHARE("lang")), LANGS[lang_sel][0]);
    FILE *f = fopen(p, "r");
    if (!f) return;
    char line[1024];
    int cap = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *tab = strchr(line, '\t');
        if (!tab || line[0] == '#' || !tab[1]) continue;
        *tab = 0;
        if (tr_n == cap) { cap = cap ? cap * 2 : 256; tr_tab = realloc(tr_tab, (size_t)cap * sizeof *tr_tab); }
        size_t l1 = strlen(line) + 1;
        char *m = malloc(l1 + strlen(tab + 1) + 1);
        memcpy(m, line, l1);
        strcpy(m + l1, tab + 1);
        tr_tab[tr_n].en = m; tr_tab[tr_n].tr = m + l1;
        tr_n++;
    }
    fclose(f);
    qsort(tr_tab, (size_t)tr_n, sizeof *tr_tab, cmp_tr);
}

static const char *tr(const char *s) {
    if (!tr_n || !s || !*s) return s;
    TrPair k = {(char *)s, NULL};
    TrPair *h = bsearch(&k, tr_tab, (size_t)tr_n, sizeof *tr_tab, cmp_tr);
    return h ? h->tr : s;
}

static int draw_text(TTF_Font *font, const char *s, int x, int y, Col c, int align, int maxw) {
    s = tr(s);
    TEntry *e = text_tex(font, s, c);
    if (!e) return 0;
    int w = from_px(e->w);
    SDL_Rect src = {0, 0, e->w, e->h};
    if (maxw > 0 && w > maxw) { w = maxw; src.w = (int)(maxw * ui_scale); }
    if (align == 1) x -= w / 2;
    else if (align == 2) x -= w;
    if (ui_scale != 1.0f) {              /* pixel for pixel, or it looks soft */
        SDL_FRect fd = {(float)x, (float)y, src.w / ui_scale, src.h / ui_scale};
        SDL_RenderCopyF(G.ren, e->tex, &src, &fd);
        return w;
    }
    SDL_Rect dst = {x, y, w, e->h};
    SDL_RenderCopy(G.ren, e->tex, &src, &dst);
    return w;
}

/* medium text, or small when it would not fit in maxw (long values on the right) */
static int draw_text_fit(const char *s, int x, int y, Col c, int align, int maxw) {
    int w = 0;
    text_size(G.f_med, tr(s), &w);
    if (w <= maxw) return draw_text(G.f_med, s, x, y, c, align, maxw);
    return draw_text(G.f_small, s, x, y + 4, c, align, maxw);
}

/* ---------- Style: Flat (solid panels) or Glass (frosted panels showing the
   wallpaper blurred behind them). The blur is made once when the theme loads,
   so glass costs about as much to draw as flat. ---------- */
static int ui_style;                    /* 0 flat, 1 glass, 2 gloss */
static const char *STYLE_NAMES[] = {"Flat", "Glass", "Gloss"};
#define NSTYLES 3
static SDL_Texture *wall_blur;          /* the wallpaper blurred (or the glow, already soft) */
static SDL_Texture *glow_bg;            /* a soft glow in the theme's colours, for themes without a picture */
static int glass_over;                  /* this frame has a dimmed layer: panels on it are see-through tint only */

static int col_same(Col a, Col b) { return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a; }

/* a rounded box as one fan of triangles, coloured top to bottom (top, bot) and
   showing tex where it lies on the screen (the blurred wallpaper) */
static void round_poly(float x, float y, float w, float h, float rad, SDL_Texture *tex, Col top, Col bot) {
    enum { MAXSEG = 16 };
    SDL_Vertex v[1 + 4 * (MAXSEG + 1)];
    int idx[3 * 4 * (MAXSEG + 1)];
    if (rad * 2 > w) rad = w / 2;
    if (rad * 2 > h) rad = h / 2;
    int seg = (int)(rad * ui_scale / 3);
    seg = seg < 3 ? 3 : seg > MAXSEG ? MAXSEG : seg;
    if (rad <= 0) seg = 0;
    static const float cx[4] = {1, 0, 0, 1}, cy[4] = {1, 1, 0, 0};       /* corner centres: right/left, bottom/top */
    int n = 0;
#define RP_VERT(px, py) do { float t_ = h > 0 ? ((py) - y) / h : 0; \
        v[n] = (SDL_Vertex){{(px), (py)}, {(Uint8)(top.r + (bot.r - top.r) * t_), (Uint8)(top.g + (bot.g - top.g) * t_), \
                                          (Uint8)(top.b + (bot.b - top.b) * t_), (Uint8)(top.a + (bot.a - top.a) * t_)}, \
                            {(px) / SCREEN_W, (py) / SCREEN_H}}; n++; } while (0)
    RP_VERT(x + w / 2, y + h / 2);
    for (int c = 0; c < 4; c++) {                    /* bottom-right, bottom-left, top-left, top-right */
        float ox = x + (cx[c] ? w - rad : rad), oy = y + (cy[c] ? h - rad : rad);
        for (int k = 0; k <= seg; k++) {
            float a = (float)((c * 90 + (seg ? 90.0 * k / seg : 0)) * M_PI / 180.0);
            RP_VERT(ox + cosf(a) * rad, oy + sinf(a) * rad);
            if (!seg) break;
        }
    }
#undef RP_VERT
    int ni = 0;
    for (int i = 1; i < n; i++) { idx[ni++] = 0; idx[ni++] = i; idx[ni++] = i + 1 < n ? i + 1 : 1; }
    SDL_BlendMode bm;
    SDL_GetRenderDrawBlendMode(G.ren, &bm);
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(G.ren, tex, v, n, idx, ni);
    SDL_SetRenderDrawBlendMode(G.ren, bm);
}

/* a frosted panel: the blurred wallpaper, the colour over it, a sheen on top */
static void glass_box(int x, int y, int w, int h, int rad, Col c) {
    int accent = col_same(c, C_ACCENT);
    SDL_BlendMode bm;
    SDL_GetRenderDrawBlendMode(G.ren, &bm);
    if (!glass_over && wall_blur) round_poly(x, y, w, h, rad, wall_blur, (Col){255, 255, 255, 255}, (Col){255, 255, 255, 255});
    Uint8 a = accent ? 220 : glass_over ? 240 : 140;      /* a dialog: only a hint of what is behind */
    Col t = {c.r, c.g, c.b, a};
    round_poly(x, y, w, h, rad, NULL, t, t);
    round_poly(x, y, w, h, rad, NULL, (Col){255, 255, 255, (Uint8)(accent ? 46 : 30)}, (Col){255, 255, 255, 0});
    /* a thin bright edge along the top */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(G.ren, 255, 255, 255, accent ? 70 : 38);
    SDL_FRect edge = {x + rad * 0.7f, (float)y, w - rad * 1.4f, ui_scale > 1.2f ? 1.0f / ui_scale : 1.0f};
    if (edge.w > 0) SDL_RenderFillRectF(G.ren, &edge);
    SDL_SetRenderDrawBlendMode(G.ren, bm);
}
/* Gloss: shaded, shiny panels like glossy black plastic: lighter at the top,
   a gel shine over the top half, a bright top edge, and a soft glow in the
   accent colour round what is selected */
static Col tint(Col c, int r, int g, int b, int pct) {
    return (Col){(Uint8)(c.r + (r - c.r) * pct / 100), (Uint8)(c.g + (g - c.g) * pct / 100), (Uint8)(c.b + (b - c.b) * pct / 100), c.a};
}
static void gloss_box(int x, int y, int w, int h, int rad, Col c) {
    int accent = col_same(c, C_ACCENT);
    SDL_BlendMode bm;
    SDL_GetRenderDrawBlendMode(G.ren, &bm);
    if (accent && w >= 40)                           /* the glow: rings fading outwards */
        for (int k = 5; k >= 1; k--) {
            float o = k * 1.8f;
            Col g = {c.r, c.g, c.b, (Uint8)(14 + (5 - k) * 7)};
            round_poly(x - o, y - o, w + 2 * o, h + 2 * o, rad + o, NULL, g, g);
        }
    round_poly(x, y, w, h, rad, NULL, tint(c, 255, 255, 255, accent ? 12 : 14), tint(c, 0, 0, 0, accent ? 22 : 30));
    float in = 1.5f;
    if (h >= 12)
        round_poly(x + in, y + in, w - 2 * in, h * 0.46f, rad > in ? rad - in : 0, NULL,
                   (Col){255, 255, 255, (Uint8)(accent ? 70 : 46)}, (Col){255, 255, 255, (Uint8)(accent ? 10 : 6)});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(G.ren, 255, 255, 255, accent ? 110 : 52);
    SDL_FRect edge = {x + rad * 0.7f, (float)y, w - rad * 1.4f, ui_scale > 1.2f ? 1.0f / ui_scale : 1.0f};
    if (edge.w > 0) SDL_RenderFillRectF(G.ren, &edge);
    SDL_SetRenderDrawBlendMode(G.ren, bm);
}

static int glass_for(int w, int h, Col c) {
    return ui_style >= 1 && w >= 20 && h >= 16 && c.a == 255 && (col_same(c, C_PANEL) || col_same(c, C_ACCENT));
}

static void fill(int x, int y, int w, int h, Col c) {
    if (c.a < 255 && w >= SCREEN_W && h >= SCREEN_H) glass_over = 1;
    if (glass_for(w, h, c) && col_same(c, C_PANEL)) { (ui_style == 2 ? gloss_box : glass_box)(x, y, w, h, 0, c); return; }
    SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, c.a);
    SDL_Rect r = {x, y, w, h};
    SDL_RenderFillRect(G.ren, &r);
}

/* Rounded rectangle via scanlines (cheap, no extra libs). On a big screen the
   corners are drawn one screen pixel row at a time, with a soft edge, so they
   stay round instead of turning into steps. */
static void fill_round(int x, int y, int w, int h, int rad, Col c) {
    if (ui_round != 1.0f) rad = (int)lroundf(rad * ui_round);
    if (glass_for(w, h, c)) { (ui_style == 2 ? gloss_box : glass_box)(x, y, w, h, rad, c); return; }
    SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, c.a);
    if (rad * 2 > h) rad = h / 2;
    if (rad * 2 > w) rad = w / 2;
    if (ui_scale > 1.2f && rad > 0) {
        float s = ui_scale, px = 1.0f / s, r = (float)rad;
        SDL_BlendMode bm;
        SDL_GetRenderDrawBlendMode(G.ren, &bm);
        SDL_FRect mid = {(float)x, (float)(y + rad), (float)w, (float)(h - 2 * rad)};
        if (mid.h > 0) SDL_RenderFillRectF(G.ren, &mid);
        int rows = (int)ceilf(r * s);
        for (int i = 0; i < rows; i++) {
            float cy = (i + 0.5f) * px;                  /* this row's middle, from the top edge */
            float dy = r - cy;
            float in = r - sqrtf(fmaxf(r * r - dy * dy, 0.0f));   /* exact inset */
            float solid = ceilf(in * s) * px;             /* first whole screen pixel inside */
            float a = (solid - in) * s;                   /* how much of the pixel before it is covered */
            float y1 = y + i * px, y2 = y + h - (i + 1) * px;
            SDL_SetRenderDrawBlendMode(G.ren, bm);
            SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, c.a);
            SDL_FRect top = {x + solid, y1, w - 2 * solid, px}, bot = {x + solid, y2, w - 2 * solid, px};
            SDL_RenderFillRectF(G.ren, &top);
            SDL_RenderFillRectF(G.ren, &bot);
            if (a > 0.02f && solid >= px) {
                SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, (Uint8)(c.a * a));
                SDL_FRect e[4] = {{x + solid - px, y1, px, px}, {x + w - solid, y1, px, px},
                                  {x + solid - px, y2, px, px}, {x + w - solid, y2, px, px}};
                SDL_RenderFillRectsF(G.ren, e, 4);
            }
        }
        SDL_SetRenderDrawBlendMode(G.ren, bm);
        SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, c.a);
        return;
    }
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
/* tz_sel: an entry of TZONES, TZ_AUTO (the zone ember-clock looked up from
   the internet: the default, and it follows you when you travel) or TZ_OTHER
   (a zone not in the list, set from the web page) */
#define TZ_AUTO  (-1)
#define TZ_OTHER (-2)
static int tz_sel = TZ_AUTO;
static char tz_auto[96], tz_other[96];
static time_t tz_auto_mtime;

static void tz_path(char *buf, size_t n) { snprintf(buf, n, "%s/ember/timezone", G.data_dir); }

/* a zone name as tzdata spells it, and nothing that could leave its folder */
static int tz_name_ok(const char *z) {
    if (!z[0] || strstr(z, "..") || z[0] == '/') return 0;
    for (const char *q = z; *q; q++)
        if (!isalnum((unsigned char)*q) && !strchr("/_+-", *q)) return 0;
    return 1;
}

static const char *tz_cur(void) {
    if (tz_sel >= 0) return TZONES[tz_sel];
    if (tz_sel == TZ_OTHER) return tz_other;
    return tz_auto[0] ? tz_auto : "Etc/UTC";
}

static void tz_apply(void) {
    char v[112];
    snprintf(v, sizeof v, ":%s", tz_cur());
    setenv("TZ", v, 1);             /* inherited by RetroArch and helpers */
    tzset();
}

/* DATA/ember/timezone-auto, written by ember-clock once online */
static int tz_auto_read(void) {
    char p[PATH_LEN], line[96] = "";
    snprintf(p, sizeof p, "%s/ember/timezone-auto", G.data_dir);
    struct stat st;
    if (stat(p, &st) != 0) { tz_auto[0] = 0; return 0; }
    if (st.st_mtime == tz_auto_mtime && tz_auto[0]) return 0;
    tz_auto_mtime = st.st_mtime;
    FILE *f = fopen(p, "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    trim(line);
    if (!tz_name_ok(line) || !strcmp(line, tz_auto)) return 0;
    snprintf(tz_auto, sizeof tz_auto, "%s", line);
    return 1;
}

static void tz_load(void) {
    if (DESKTOP) return;                 /* the computer knows its own */
    char p[PATH_LEN], line[96] = "";
    tz_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    trim(line);
    tz_auto_read();
    tz_sel = TZ_AUTO;                    /* no choice made yet, or "auto" */
    if (line[0] && strcmp(line, "auto")) {
        for (int i = 0; i < NTZ; i++) if (!strcmp(line, TZONES[i])) tz_sel = i;
        if (tz_sel == TZ_AUTO && tz_name_ok(line)) {
            snprintf(tz_other, sizeof tz_other, "%s", line);
            tz_sel = TZ_OTHER;
        }
    }
    tz_apply();
}

/* the main loop: pick up a zone looked up after Wi-Fi connected */
static void tz_poll(void) {
    static Uint32 next;
    if (DESKTOP || tz_sel != TZ_AUTO || SDL_GetTicks() < next) return;
    next = SDL_GetTicks() + 10000;
    if (tz_auto_read()) tz_apply();
}

static void tz_step(int d) {
    /* Automatic, then the list */
    int i = tz_sel < 0 ? 0 : tz_sel + 1;
    i = ((i + d) % (NTZ + 1) + (NTZ + 1)) % (NTZ + 1);
    tz_sel = i - 1;
    tz_apply();
    char p[PATH_LEN], dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    pf_mkdir(G.data_dir);
    pf_mkdir(dir);
    tz_path(p, sizeof p);
    FILE *f = fopen(p, "w");
    if (f) { fprintf(f, "%s\n", tz_sel < 0 ? "auto" : TZONES[tz_sel]); fclose(f); }
}

/* "Manila  UTC+8" (city from the zone name, offset as of now incl. DST);
   "Auto: Denver  UTC-7" when looked up from the internet */
static void tz_label(char *buf, size_t n) {
    const char *z = tz_cur();
    if (tz_sel == TZ_AUTO && !tz_auto[0]) { snprintf(buf, n, "%s", tr("Automatic (once online)")); return; }
    const char *city = strrchr(z, '/');
    city = city ? city + 1 : z;
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
#ifdef _WIN32
    long off = (long)(timegm(&tm) - t) / 60;          /* no tm_gmtoff there */
#else
    long off = tm.tm_gmtoff / 60;
#endif
    int utc = !strcmp(z, "Etc/UTC");
    char c[48], o[24] = "";
    snprintf(c, sizeof c, "%s", utc ? "UTC" : city);
    for (char *q = c; *q; q++) if (*q == '_') *q = ' ';
    if (!utc) {
        if (off % 60) snprintf(o, sizeof o, "  UTC%c%ld:%02ld", off < 0 ? '-' : '+', labs(off) / 60, labs(off) % 60);
        else snprintf(o, sizeof o, "  UTC%c%ld", off < 0 ? '-' : '+', labs(off) / 60);
    }
    if (tz_sel == TZ_AUTO) snprintf(buf, n, "%s: %s%s", tr("Auto"), c, o);
    else snprintf(buf, n, "%s%s", c, o);
}

/* ---------- drawing ---------- */
static Col col_mix(Col a, Col b, int pct);
/* ---------- status icons in the header: Wi-Fi and Bluetooth ----------
   Read from the system twice every few seconds: cheap file reads, no commands. */
static struct { Uint32 next; int wifi, bt; } stat_icons;    /* wifi: -1 off, 0..3 bars; bt: -1 off, 0 on, 1 connected */
static void status_poll(void) {
    if (SDL_GetTicks() < stat_icons.next) return;
    stat_icons.next = SDL_GetTicks() + 3000;
    if (DESKTOP) { stat_icons.wifi = stat_icons.bt = -1; return; }
    char b[256] = "";
    stat_icons.wifi = -1;
    FILE *f = fopen("/sys/class/net/wlan0/operstate", "r");
    if (f) {
        if (fgets(b, sizeof b, f) && !strncmp(b, "up", 2)) {
            stat_icons.wifi = 1;
            FILE *w = fopen("/proc/net/wireless", "r");      /* link quality out of 70 */
            while (w && fgets(b, sizeof b, w)) {
                char *q = strstr(b, "wlan0:");
                if (!q) continue;
                int st = 0; float link = 0;
                if (sscanf(q + 6, "%x %f", &st, &link) == 2) stat_icons.wifi = link >= 50 ? 3 : link >= 30 ? 2 : 1;
            }
            if (w) fclose(w);
        } else stat_icons.wifi = 0;              /* on, not connected */
        fclose(f);
    }
    stat_icons.bt = -1;
    if (access("/sys/class/bluetooth/hci0", F_OK) == 0 && G.bt_on) {
        stat_icons.bt = 0;
        /* a Bluetooth controller: an input device whose "phys" is the adapter's address */
        glob_t g;
        if (glob("/sys/class/input/input*/phys", 0, NULL, &g) == 0) {
            for (size_t i = 0; i < g.gl_pathc && stat_icons.bt < 1; i++) {
                FILE *ph = fopen(g.gl_pathv[i], "r");
                if (!ph) continue;
                if (fgets(b, sizeof b, ph) && strlen(b) >= 17 && b[2] == ':' && b[5] == ':' && b[14] == ':') stat_icons.bt = 1;
                fclose(ph);
            }
            globfree(&g);
        }
    }
}

/* a line wd wide as two triangles, drawn at the screen's own resolution
   (stretched pixel lines turn into steps on a big screen); cap: overhang
   at the ends, so joined pieces meet without a gap */
static void quad_line(float x1, float y1, float x2, float y2, float wd, int cap) {
    Uint8 r, g, b, a;
    SDL_GetRenderDrawColor(G.ren, &r, &g, &b, &a);
    float dx = x2 - x1, dy = y2 - y1, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.001f) return;
    dx /= len; dy /= len;
    float h = wd / 2, ex = cap ? dx * h : 0, ey = cap ? dy * h : 0;
    SDL_Vertex v[4];
    SDL_Color c = {r, g, b, a};
    float pts[4][2] = {{x1 - ex - dy * h, y1 - ey + dx * h}, {x1 - ex + dy * h, y1 - ey - dx * h},
                       {x2 + ex + dy * h, y2 + ey - dx * h}, {x2 + ex - dy * h, y2 + ey + dx * h}};
    for (int i = 0; i < 4; i++) v[i] = (SDL_Vertex){{pts[i][0], pts[i][1]}, c, {0, 0}};
    static const int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_RenderGeometry(G.ren, NULL, v, 4, idx, 6);
}
#define SHARP_SHAPES (ui_scale > 1.2f)

static void thick_line(int x1, int y1, int x2, int y2) {
    if (SHARP_SHAPES) { quad_line(x1 + 0.5f, y1 + 0.5f, x2 + 0.5f, y2 + 0.5f, 2.2f, 1); return; }
    SDL_RenderDrawLine(G.ren, x1, y1, x2, y2);
    SDL_RenderDrawLine(G.ren, x1 + 1, y1, x2 + 1, y2);
    SDL_RenderDrawLine(G.ren, x1, y1 + 1, x2, y2 + 1);
}

/* Wi-Fi fan, 24 x 20, bottom centre at (cx, by); bars lit 0..3 */
static void icon_wifi(int cx, int by, int bars, Col on, Col off) {
    for (int k = 0; k < 3; k++) {
        int r = 7 + k * 6;
        Col c = k < bars ? on : off;
        SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, 255);
        if (SHARP_SHAPES) {                          /* the band as one strip of triangles */
            enum { STEPS = 18 };
            SDL_Vertex v[(STEPS + 1) * 2];
            int idx[STEPS * 6];
            SDL_Color col = {c.r, c.g, c.b, 255};
            float ox = cx + 0.5f, oy = by + 0.5f;
            for (int i = 0; i <= STEPS; i++) {
                float t = (float)((45 + 90.0 * i / STEPS) * M_PI / 180.0), cs = cosf(t), sn = sinf(t);
                v[i * 2] = (SDL_Vertex){{ox + cs * (r - 2.5f), oy - sn * (r - 2.5f)}, col, {0, 0}};
                v[i * 2 + 1] = (SDL_Vertex){{ox + cs * (r + 0.5f), oy - sn * (r + 0.5f)}, col, {0, 0}};
            }
            for (int i = 0; i < STEPS; i++) {
                int b = i * 2, *q = &idx[i * 6];
                q[0] = b; q[1] = b + 1; q[2] = b + 3; q[3] = b; q[4] = b + 3; q[5] = b + 2;
            }
            SDL_RenderGeometry(G.ren, NULL, v, (STEPS + 1) * 2, idx, STEPS * 6);
            continue;
        }
        for (int a = 0; a <= 90; a += 2) {           /* 45..135 degrees, 3 px thick */
            double rad = (45 + a) * M_PI / 180.0;
            for (int t = 0; t < 3; t++) {
                int x = cx + (int)lround(cos(rad) * (r - t)), y = by - (int)lround(sin(rad) * (r - t));
                SDL_RenderDrawPoint(G.ren, x, y);
            }
        }
    }
    Col c = bars > 0 ? on : off;
    SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, 255);
    SDL_Rect dot = {cx - 2, by - 3, 4, 4};
    SDL_RenderFillRect(G.ren, &dot);
}

/* battery, 26 x 14, top-left at (x, y): fill by percent, a bolt while charging */
static void icon_battery(int x, int y, int pct, int charging, Col c, Col fillc) {
    SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, 255);
    SDL_Rect o1 = {x, y, 23, 14}, o2 = {x + 1, y + 1, 21, 12};
    SDL_RenderDrawRect(G.ren, &o1);
    SDL_RenderDrawRect(G.ren, &o2);
    SDL_Rect nub = {x + 23, y + 4, 3, 6};
    SDL_RenderFillRect(G.ren, &nub);
    int w = (17 * (pct < 0 ? 0 : pct > 100 ? 100 : pct) + 50) / 100;
    if (w < 2 && pct > 0) w = 2;
    SDL_SetRenderDrawColor(G.ren, fillc.r, fillc.g, fillc.b, 255);
    SDL_Rect f = {x + 3, y + 3, w, 8};
    SDL_RenderFillRect(G.ren, &f);
    if (charging) {
        /* a lightning bolt across the middle, outlined in the panel colour */
        static const int bolt[][2] = {{13, -2}, {8, 7}, {12, 7}, {10, 16}, {16, 5}, {12, 5}, {14, -2}};
        for (int pass = 0; pass < 2; pass++) {
            Col bc = pass ? C_TEXT : C_PANEL;
            SDL_SetRenderDrawColor(G.ren, bc.r, bc.g, bc.b, 255);
            for (int k = 0; k + 1 < 7; k++)
                if (SHARP_SHAPES)
                    quad_line(x + bolt[k][0] + 0.5f, y + bolt[k][1] + 0.5f, x + bolt[k + 1][0] + 0.5f, y + bolt[k + 1][1] + 0.5f, pass ? 1.2f : 3.2f, 1);
                else for (int t = pass ? 0 : -1; t <= (pass ? 0 : 1); t++) {
                    SDL_RenderDrawLine(G.ren, x + bolt[k][0] + t, y + bolt[k][1], x + bolt[k + 1][0] + t, y + bolt[k + 1][1]);
                    SDL_RenderDrawLine(G.ren, x + bolt[k][0], y + bolt[k][1] + t, x + bolt[k + 1][0], y + bolt[k + 1][1] + t);
                }
        }
    }
}

/* Bluetooth rune, 12 x 20, top-left at (x, y) */
static void icon_bt(int x, int y, Col c) {
    SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, 255);
    int mx = x + 5;
    thick_line(mx, y, mx, y + 19);                   /* the stem */
    thick_line(mx, y, mx + 6, y + 5);                /* upper arrow */
    thick_line(mx + 6, y + 5, x, y + 14);
    thick_line(mx, y + 19, mx + 6, y + 14);          /* lower arrow */
    thick_line(mx + 6, y + 14, x, y + 5);
}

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
        snprintf(buf, sizeof buf, "%d%%", pct);
        int lw = pref_int("low_battery", 15);
        int low = pct <= (lw > 0 ? lw : 5) && !charging;
        Col bc = low ? (Col){255, 80, 80, 255} : C_DIM;
        x -= draw_text(G.f_med, buf, x, 9, bc, 2, 0) + 8;
        icon_battery(x - 26, 15, pct, charging, bc, low ? bc : charging ? C_ACCENT : C_DIM);
        x -= 26 + 16;
    }
    /* Bluetooth (lit when a controller is connected) and Wi-Fi */
    status_poll();
    Col faint = col_mix(C_PANEL, C_DIM, 55);
    if (stat_icons.bt >= 0) {
        icon_bt(x - 12, 12, stat_icons.bt ? C_ACCENT : C_DIM);
        x -= 12 + 16;
    }
    if (stat_icons.wifi >= 0) {
        icon_wifi(x - 12, 32, stat_icons.wifi, stat_icons.wifi ? C_TEXT : C_DIM, faint);
        x -= 26 + 12;
    }
}

/* with B as the confirm button the hints say so: "A  play" <-> "B  play" */
/* the kind of controller pressed last (ember-padd): 0 built-in, 1 Xbox,
   2 PlayStation, 3 Nintendo, 4 other; re-read twice a second */
static int pad_kind_now(void) {
#ifdef EMBER_DESKTOP
    return dk_kind;
#endif
    static int kind;
    static Uint32 next;
    if (SDL_GetTicks() < next) return kind;
    next = SDL_GetTicks() + 500;
    char b[32] = "";
    FILE *f = fopen(RP("/run/ember-pad-kind"), "r");
    if (f) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
    kind = !strncmp(b, "xbox", 4) ? 1 : !strncmp(b, "playstation", 11) ? 2 : !strncmp(b, "nintendo", 8) ? 3 : !strncmp(b, "generic", 7) ? 4 : 0;
    return kind;
}

/* the name printed on a controller for one of the built-in buttons (A right,
   B bottom, X top, Y left): ember-padd gives an Xbox pad's A and a PlayStation
   pad's Cross the built-in A's job, and keeps top and left where they are */
static const char *pad_label(char b) {
    static const char *nin[4] = {"A", "B", "X", "Y"};
    static const char *xbox[4] = {"A", "B", "Y", "X"};
    static const char *ps[4] = {"\xE2\x9C\x95", "\xE2\x97\x8B", "\xE2\x96\xB3", "\xE2\x96\xA1"};   /* cross circle triangle square */
    static const char *ps_words[4] = {"Cross", "Circle", "Triangle", "Square"};
    static const char *keys[4] = {"Enter", "Esc", "C", "V"};
    int k = b == 'A' ? 0 : b == 'B' ? 1 : b == 'X' ? 2 : 3;
    switch (pad_kind_now()) {
    case 1: return xbox[k];
    case 5: return keys[k];              /* desktop: the keyboard */
    case 2: return G.f_small && TTF_GlyphIsProvided(G.f_small, 0x2715) && TTF_GlyphIsProvided(G.f_small, 0x25B3) ? ps[k] : ps_words[k];
    default: return nin[k];
    }
}

/* button names in a hint line: with B as the confirm button the hints say so
   ("A  play" <-> "B  play"), and they use the names on the controller in use */
static const char *swap_ab_hint(const char *h) {
    static char out[512];
    size_t o = 0;
    /* keyboard: the other button names too, where they start a hint */
    static const char *KEYS[][2] = {{"START", "Tab"}, {"SELECT", "S"}, {"R2", "F"}, {"L/R", "PgUp/PgDn"}};
    int kb = pad_kind_now() == 5;
    for (const char *c = h; *c && o + 12 < sizeof out; c++) {
        if (kb && (c == h || c[-1] == ' ')) {
            size_t i, l = 0;
            for (i = 0; i < sizeof KEYS / sizeof *KEYS; i++) {
                l = strlen(KEYS[i][0]);
                if (!strncmp(c, KEYS[i][0], l) && (c[l] == ' ' || c[l] == 0)) break;
            }
            if (i < sizeof KEYS / sizeof *KEYS) {
                size_t n = strlen(KEYS[i][1]);
                memcpy(out + o, KEYS[i][1], n);
                o += n;
                c += l - 1;
                continue;
            }
        }
        if ((*c == 'A' || *c == 'B' || *c == 'X' || *c == 'Y') && (c == h || c[-1] == ' ') && (c[1] == ' ' || c[1] == 0) &&
            (c[1] == 0 || c[2] == ' ' || c[2] == '/')) {
            char b = *c;
            if (confirm_b && !kb && (b == 'A' || b == 'B')) b = b == 'A' ? 'B' : 'A';
            const char *l = pad_label(b);
            size_t n = strlen(l);
            memcpy(out + o, l, n);
            o += n;
        } else out[o++] = *c;
    }
    out[o] = 0;
    return out;
}

static const char *tr(const char *s);
/* a line that must be read whole (button hints): when it is too wide, the
   wide gaps between hints narrow first, then the text is squeezed a little
   sideways, never cut off */
static void draw_text_whole(TTF_Font *font, const char *s, int x, int y, Col c, int maxw) {
    int w = 0;
    text_size(font, s, &w);
    if (w <= maxw) { draw_text(font, s, x, y, c, 0, 0); return; }
    char t[600];
    size_t n = 0;
    for (const char *p = s; *p && n < sizeof t - 1; p++) {
        if (*p == ' ' && n >= 3 && t[n - 1] == ' ' && t[n - 2] == ' ' && t[n - 3] == ' ') continue;   /* gaps between hints: 3 spaces */
        t[n++] = *p;
    }
    t[n] = 0;
    text_size(font, t, &w);
    if (w <= maxw) { draw_text(font, t, x, y, c, 0, 0); return; }
    TEntry *e = text_tex(font, t, c);
    if (!e) return;
    SDL_FRect d = {(float)x, (float)y, (float)maxw, e->h / ui_scale};
    SDL_RenderCopyF(G.ren, e->tex, NULL, &d);
}

static void draw_footer(const char *hints) {
    fill(0, SCREEN_H - 34, SCREEN_W, 34, C_PANEL);
    draw_text_whole(G.f_small, swap_ab_hint(tr(hints)), 18, SCREEN_H - 27, C_DIM, SCREEN_W - 36);
}

/* notifications: centred above the footer, word-wrapped to the screen width
   (at most 3 lines) */
static void draw_toast(void) {
    if (!G.toast[0] || SDL_GetTicks() > G.toast_until) return;
    const char *msg = tr(G.toast);
    int maxw = SCREEN_W - 80;
    char lines[3][256];
    int n = 0;
    char cur[256] = "";
    const char *p = msg;
    while (*p && n < 3) {
        const char *e = p;
        while (*e && *e != ' ') e++;
        char test[512];
        snprintf(test, sizeof test, "%s%s%.*s", cur, cur[0] ? " " : "", (int)(e - p), p);
        int tw = 0;
        text_size(G.f_med, test, &tw);
        if (tw > maxw && cur[0]) {
            snprintf(lines[n++], sizeof lines[0], "%s", cur);
            snprintf(cur, sizeof cur, "%.*s", (int)(e - p), p);
        } else snprintf(cur, sizeof cur, "%s", test);
        p = *e ? e + 1 : e;
    }
    if (cur[0] && n < 3) snprintf(lines[n++], sizeof lines[0], "%s", cur);
    int lh = from_px(TTF_FontLineSkip(G.f_med)), w = 0;
    for (int i = 0; i < n; i++) {
        int tw = 0;
        text_size(G.f_med, lines[i], &tw);
        if (tw > w) w = tw;
    }
    if (w > maxw) w = maxw;
    w += 40;
    int h = n * lh + 18, y = SCREEN_H - 34 - h - 14;
    /* over a menu, at the top: at the bottom it would cover the menu's last rows */
    int top = G.screen == SCR_GMENU || G.screen == SCR_POWER;
    if (top) y = 56;
    Uint32 age = SDL_GetTicks() - G.toast_t0;
    if (age < 180) y += (int)((180 - age) * 24 / 180) * (top ? -1 : 1);    /* slides in as it appears */
    fill_round((SCREEN_W - w) / 2, y, w, h, 12, C_ACCENT2);
    for (int i = 0; i < n; i++) draw_text(G.f_med, lines[i], SCREEN_W / 2, y + 9 + i * lh, C_DARK, 1, maxw);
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

static int wall_frame(const char *path, int ins[4]);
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
    t.style = -1;
    t.round = 100;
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
        else if (!strcmp(k, "sounds")) rel_path(t.sounds, sizeof t.sounds, dir, v);
        else if (!strcmp(k, "bootlogo")) rel_path(t.bootpic, sizeof t.bootpic, dir, v);
        else if ((!strcmp(k, "highlight_text") || !strcmp(k, "on_accent")) && parse_col(v, &c)) t.hl = c;
        else if (!strcmp(k, "roundness")) t.round = atoi(v) < 0 ? 0 : atoi(v) > 300 ? 300 : atoi(v);
        else if (!strcmp(k, "style")) {
            for (int i = 0; i < NSTYLES; i++) if (!strcasecmp(v, STYLE_NAMES[i])) t.style = i;
        }
    }
    fclose(f);
    if (!colours) return;                      /* not a theme */
    if (!have_panel) t.panel = rgui ? col_mix(t.bg, border, 30) : col_mix(t.bg, t.text, 8);
    if (!have_dim) t.dim = col_mix(t.text, t.bg, 40);
    if (rgui) t.wall_dim = 25;
    /* 720x480 is closer to 16:10 than 4:3; but a frame (see wall_frame) only
       its 4:3 version, whose inside is known: the 16:10 ones move the frame */
    char wp[PATH_LEN];
    int fr[4];
    rel_path(wp, sizeof wp, dir, wall169);
    if (!wall169[0] || !file_exists(wp) || wall_frame(wall, fr)) rel_path(wp, sizeof wp, dir, wall);
    if (wall[0] && file_exists(wp)) snprintf(t.wall, sizeof t.wall, "%s", wp);
    if (t.font[0] && !file_exists(t.font)) t.font[0] = 0;
    if (t.bootpic[0] && !file_exists(t.bootpic)) t.bootpic[0] = 0;
    if (strstr(path, "/theme.ini")) {
        const char *b = strrchr(dir, '/');
        snprintf(t.dir, sizeof t.dir, "%s", b ? b + 1 : dir);
    }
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
    FILE *f = fopen(RP("/tmp/ember-themes.tsv.tmp"), "w");
    if (!f) return;
    /* name, accent, background, from, then the rest for the theme maker:
       panel, accent2, text, dim, highlight text ("-" = automatic), style
       ("-" = any), roundness, wallpaper dim, its folder ("-" = none), and "from" is "-" for a built-in one; never
       an empty field, which a shell's "read" would skip */
#define HEX(c) (c).r, (c).g, (c).b
    for (int i = 0; i < NTHEMES; i++) {
        const Theme *t = &THEMES[i];
        char hl[8] = "-";
        if (t->hl.a) snprintf(hl, sizeof hl, "#%02x%02x%02x", HEX(t->hl));
        fprintf(f, "%s\t#%02x%02x%02x\t#%02x%02x%02x\t%s\t#%02x%02x%02x\t#%02x%02x%02x\t#%02x%02x%02x\t#%02x%02x%02x\t%s\t%s\t%d\t%d\t%s\n",
                t->name, HEX(t->accent), HEX(t->bg), t->from[0] ? t->from : "-", HEX(t->panel), HEX(t->accent2), HEX(t->text), HEX(t->dim),
                hl, t->style >= 0 ? STYLE_NAMES[t->style] : "-", t->round, t->wall_dim, t->dir[0] ? t->dir : "-");
    }
#undef HEX
    fclose(f);
    rename(RP("/tmp/ember-themes.tsv.tmp"), RP("/tmp/ember-themes.tsv"));
}

static void themes_load(void) {
    NTHEMES = 0;
    for (int i = 0; i < NBUILTIN; i++) {
        const BuiltinTheme *b = &BUILTIN_THEMES[i];
        Theme *t = &THEMES[NTHEMES++];
        memset(t, 0, sizeof *t);
        snprintf(t->name, sizeof t->name, "%s", b->name);
        t->bg = b->bg; t->panel = b->panel; t->accent = b->accent; t->accent2 = b->accent2; t->text = b->text; t->dim = b->dim;
        t->style = -1;
        t->round = 100;
        t->wall_dim = 40;     /* (no wallpaper; what one added in the theme maker starts with) */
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
    for (int i = 0; i < (int)(sizeof G.icon / sizeof G.icon[0]); i++) {
        if (G.icon[i]) SDL_DestroyTexture(G.icon[i]);
        G.icon[i] = NULL;
        G.icon_state[i] = 0;
    }
}

#include "textstyle.h"           /* text size and font (Settings > Display) */
static void fonts_open(const char *path) {
    static float opened = 1.0f;          /* the scale they were opened for */
    static int opened_tv;                /* ...and whether for the TV's couch layout (a little larger) */
    static int opened_gen;               /* ...and the text size and font picked then */
    int tv = tv_big();
    if (path != ts_theme_font) snprintf(ts_theme_font, sizeof ts_theme_font, "%s", path);
    char pick[PATH_LEN];
    float fs = 1.0f;
    if (ts_font(pick, sizeof pick, &fs)) path = pick;     /* a font picked in Settings, over the theme's */
    if (G.f_big && !strcmp(path, G.font_path) && opened == ui_scale && opened_tv == tv && opened_gen == ts_gen) return;
    opened = ui_scale;
    opened_tv = tv;
    opened_gen = ts_gen;
    char old[PATH_LEN];
    snprintf(old, sizeof old, "%s", G.font_path);
    snprintf(G.font_path, sizeof G.font_path, "%s", path);
    int add = ts_size_add();
    TTF_Font *b = open_font((int)lroundf(72 * fs)), *m = open_font((int)lroundf(((tv ? 24 : 22) + add) * fs)),
             *sm = open_font((int)lroundf(((tv ? 18 : 16) + add) * fs));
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

/* RetroArch's menu pictures that are frames, not backgrounds: a console's
   screen bezel, or a window with its own title and bottom bars, drawn to sit
   round RetroArch's small menu. Behind Ember's boxes those bars and bezels
   get in the way, so only the inside is used: insets left, top, right, bottom,
   in the picture's pixels (its 4:3 and 16:10 versions have the same frame) */
static int wall_frame(const char *path, int ins[4]) {
    static const struct { const char *name; int l, t, r, b; } FRAMES[] = {
        {"game_and_watch", 12, 16, 13, 13}, {"gb_dmg", 14, 15, 16, 12}, {"gb_pocket", 14, 15, 17, 15},
        {"mageboy_color", 14, 27, 21, 30}, {"space_invaders", 18, 18, 18, 18},
    };
    const char *b = strrchr(path, '/');
    b = b ? b + 1 : path;
    for (size_t i = 0; i < sizeof FRAMES / sizeof *FRAMES; i++)
        if (!strncmp(b, FRAMES[i].name, strlen(FRAMES[i].name))) {
            ins[0] = FRAMES[i].l; ins[1] = FRAMES[i].t; ins[2] = FRAMES[i].r; ins[3] = FRAMES[i].b;
            return 1;
        }
    return 0;
}
static SDL_Surface *wall_inside(SDL_Surface *sf, const char *path) {
    int ins[4];
    if (!wall_frame(path, ins)) return sf;
    SDL_Rect in = {ins[0], ins[1], sf->w - ins[0] - ins[2], sf->h - ins[1] - ins[3]};
    if (in.w < 16 || in.h < 16) return sf;
    /* trimmed to the screen's shape instead of stretched, keeping the bottom
       (Game & Watch's waves) */
    float want = (float)SCREEN_W / SCREEN_H;
    if ((float)in.w / in.h < want) { int h = (int)(in.w / want); in.y += in.h - h; in.h = h; }
    else { int w = (int)(in.h * want); in.x += (in.w - w) / 2; in.w = w; }
    SDL_Surface *o = SDL_CreateRGBSurfaceWithFormat(0, in.w, in.h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!o) return sf;
    SDL_SetSurfaceBlendMode(sf, SDL_BLENDMODE_NONE);
    if (SDL_BlitSurface(sf, &in, o, NULL) != 0) { SDL_FreeSurface(o); return sf; }
    SDL_FreeSurface(sf);
    return o;
}

/* a small, soft copy of a picture for glass: shrunk in halves, then blurred
   (it is stretched back over the screen, smoothly) */
static SDL_Surface *soft_copy(SDL_Surface *in, int tw, Col dim, int dim_pct) {
    SDL_Surface *sf = SDL_ConvertSurfaceFormat(in, SDL_PIXELFORMAT_ARGB8888, 0);
    while (sf && sf->w >= tw * 2) {
        SDL_Surface *h = SDL_CreateRGBSurfaceWithFormat(0, sf->w / 2, sf->h / 2 > 0 ? sf->h / 2 : 1, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!h || SDL_SoftStretchLinear(sf, NULL, h, NULL) != 0) { if (h) SDL_FreeSurface(h); break; }
        SDL_FreeSurface(sf);
        sf = h;
    }
    if (!sf) return NULL;
    int w = sf->w, h = sf->h, pitch = sf->pitch / 4;
    Uint32 *px = sf->pixels, *tmp = malloc((size_t)w * h * 4);
    if (!tmp) return sf;
    for (int pass = 0; pass < 3; pass++)             /* three box blurs: close to a Gaussian */
        for (int dir = 0; dir < 2; dir++) {
            int n = dir ? h : w, m = dir ? w : h, r = 3;
            for (int j = 0; j < m; j++)
                for (int i = 0; i < n; i++) {
                    unsigned sr = 0, sg = 0, sb = 0, cnt = 0;
                    for (int k = i - r; k <= i + r; k++) {
                        int kk = k < 0 ? 0 : k >= n ? n - 1 : k;
                        Uint32 c = dir ? px[kk * pitch + j] : px[j * pitch + kk];
                        sr += (c >> 16) & 255; sg += (c >> 8) & 255; sb += c & 255; cnt++;
                    }
                    tmp[dir ? i * w + j : j * w + i] = 0xff000000u | (sr / cnt) << 16 | (sg / cnt) << 8 | (sb / cnt);
                }
            for (int y = 0; y < h; y++) memcpy(&px[y * pitch], &tmp[y * w], (size_t)w * 4);
        }
    free(tmp);
    if (dim_pct > 0)                                 /* the theme's own darkening of its picture */
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                Uint32 c = px[y * pitch + x];
                int r = ((c >> 16) & 255) * (100 - dim_pct) / 100 + dim.r * dim_pct / 100;
                int g = ((c >> 8) & 255) * (100 - dim_pct) / 100 + dim.g * dim_pct / 100;
                int b = (c & 255) * (100 - dim_pct) / 100 + dim.b * dim_pct / 100;
                px[y * pitch + x] = 0xff000000u | (Uint32)r << 16 | (Uint32)g << 8 | (Uint32)b;
            }
    return sf;
}

/* a theme without a picture, in the glass style: its background with two soft
   glows of its accent colours, so the glass has something to show */
static SDL_Surface *glow_surface(int gloss) {
    int w = 192, h = 108;
    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!sf) return NULL;
    Uint32 *px = sf->pixels;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            float u = (float)x / w, v = (float)y / h;
            float d1 = (u - 0.18f) * (u - 0.18f) * 1.6f + (v - 0.15f) * (v - 0.15f);
            float d2 = (u - 0.88f) * (u - 0.88f) * 1.6f + (v - 0.95f) * (v - 0.95f);
            float g1 = 0.42f * expf(-d1 / 0.09f), g2 = 0.30f * expf(-d2 / 0.08f);
            if (gloss) {                             /* Gloss: deep black above, the accent rising from below */
                float k = 0.45f + 0.55f * v;
                float dh = (u - 0.5f) * (u - 0.5f) * 0.35f + (v - 1.08f) * (v - 1.08f);
                float hg = 0.38f * expf(-dh / 0.06f);
                float r = C_BG.r * k + (C_ACCENT.r - C_BG.r * k) * hg, gg = C_BG.g * k + (C_ACCENT.g - C_BG.g * k) * hg,
                      b = C_BG.b * k + (C_ACCENT.b - C_BG.b * k) * hg;
                px[y * (sf->pitch / 4) + x] = 0xff000000u | (Uint32)fminf(fmaxf(r, 0), 255) << 16 |
                                              (Uint32)fminf(fmaxf(gg, 0), 255) << 8 | (Uint32)fminf(fmaxf(b, 0), 255);
                continue;
            }
            float r = C_BG.r + (C_ACCENT.r - C_BG.r) * g1 + (C_ACCENT2.r - C_BG.r) * g2;
            float g = C_BG.g + (C_ACCENT.g - C_BG.g) * g1 + (C_ACCENT2.g - C_BG.g) * g2;
            float b = C_BG.b + (C_ACCENT.b - C_BG.b) * g1 + (C_ACCENT2.b - C_BG.b) * g2;
            px[y * (sf->pitch / 4) + x] = 0xff000000u | (Uint32)fminf(fmaxf(r, 0), 255) << 16 |
                                          (Uint32)fminf(fmaxf(g, 0), 255) << 8 | (Uint32)fminf(fmaxf(b, 0), 255);
        }
    return sf;
}

static void glass_clear(void) {
    if (wall_blur && wall_blur != glow_bg) SDL_DestroyTexture(wall_blur);
    if (glow_bg) SDL_DestroyTexture(glow_bg);
    wall_blur = glow_bg = NULL;
}

static void theme_apply(int i) {
    if (NTHEMES <= 0) themes_load();
    theme_sel = (i % NTHEMES + NTHEMES) % NTHEMES;
    const Theme *t = &THEMES[theme_sel];
    C_BG = t->bg; C_PANEL = t->panel; C_ACCENT = t->accent; C_ACCENT2 = t->accent2;
    C_TEXT = t->text; C_DIM = t->dim;
    /* text drawn on top of the accent colour */
    C_DARK = t->hl.a ? t->hl : col_lum(t->accent) > 140 ? (Col){18, 16, 20, 255} : (Col){250, 248, 245, 255};
    ui_round = t->round / 100.0f;
    C_ACCENT_DIM = (Col){(Uint8)(t->accent.r * 45 / 100), (Uint8)(t->accent.g * 45 / 100), (Uint8)(t->accent.b * 45 / 100), 255};
    fonts_open(t->font[0] ? t->font : G.base_font);
    if (!G.ren) return;
    if (G.wall) SDL_DestroyTexture(G.wall);
    G.wall = NULL;
    glass_clear();
    if (t->wall[0]) {
        SDL_Surface *sf = IMG_Load(t->wall);
        if (sf) sf = wall_inside(sf, t->wall);
        if (sf) {
            G.wall = SDL_CreateTextureFromSurface(G.ren, sf);
            /* small pixel-art backgrounds (RetroArch's) stay sharp */
            if (G.wall && sf->w <= 400) SDL_SetTextureScaleMode(G.wall, SDL_ScaleModeNearest);
            if (G.wall && ui_style == 1) {
                SDL_Surface *soft = soft_copy(sf, 160, C_BG, t->wall_dim);
                if (soft) { wall_blur = SDL_CreateTextureFromSurface(G.ren, soft); SDL_FreeSurface(soft); }
                if (wall_blur) SDL_SetTextureScaleMode(wall_blur, SDL_ScaleModeLinear);
            }
            SDL_FreeSurface(sf);
        }
    }
    if (!G.wall && ui_style >= 1) {
        SDL_Surface *gs = glow_surface(ui_style == 2);
        if (gs) { glow_bg = SDL_CreateTextureFromSurface(G.ren, gs); SDL_FreeSurface(gs); }
        if (glow_bg) SDL_SetTextureScaleMode(glow_bg, SDL_ScaleModeLinear);
        if (ui_style == 1) wall_blur = glow_bg;     /* only glass shows it through its panels */
    }
    icons_clear();
}

/* the saved theme: by name (theme files), or the old number */
static void pref_str(const char *name, char *out, size_t n);
static void pref_set_str(const char *name, const char *v);
static void pref_set_int(const char *name, int v);
static int pref_int(const char *name, int def);
static void theme_load_saved(void) {
    char name[64];
    pref_str("ember/theme_name", name, sizeof name);
    ui_style = pref_int("ember/style", 0);
    if (ui_style < 0 || ui_style >= NSTYLES) ui_style = 0;
    int i = name[0] ? theme_find(name) : -1;
    /* picked in the companion app: the theme's own style comes with it */
    static char last[64];
    static int loaded;                   /* (the first load is the device starting: keep its style) */
    if (loaded && strcmp(last, name) && i >= 0 && THEMES[i].style >= 0) {
        ui_style = THEMES[i].style;
        pref_set_int("ember/style", ui_style);
    }
    snprintf(last, sizeof last, "%s", name);
    loaded = 1;
    theme_apply(i >= 0 ? i : pref_int("ember/theme", 0));
}

static void draw_wallpaper(void) {
    if (!G.wall) {
        if (glow_bg) SDL_RenderCopy(G.ren, glow_bg, NULL, NULL);
        return;
    }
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
            else {
                /* a big screen: the 480-pixel copy, when there is one */
                snprintf(p, sizeof p, "%s/hd/%s.png", G.icon_dir, id);
                if (ui_scale * 104 <= 150 || !file_exists(p)) snprintf(p, sizeof p, "%s/%s.png", G.icon_dir, id);
            }
            if (!file_exists(p)) continue;
            SDL_Surface *sf = IMG_Load(p);
            if (!sf) continue;
            /* halved until it is near the size shown: shrunk a lot at once, it looks rough */
            int want = (int)ceilf(104 * ui_scale);
            while (pass == 2 && sf->w >= want * 2 && sf->w >= 64) {
                SDL_Surface *a = SDL_ConvertSurfaceFormat(sf, SDL_PIXELFORMAT_ARGB8888, 0);
                SDL_Surface *h = a ? SDL_CreateRGBSurfaceWithFormat(0, sf->w / 2, sf->h / 2, 32, SDL_PIXELFORMAT_ARGB8888) : NULL;
                int ok = h && SDL_SoftStretchLinear(a, NULL, h, NULL) == 0;
                if (a) SDL_FreeSurface(a);
                if (!ok) { if (h) SDL_FreeSurface(h); break; }
                SDL_FreeSurface(sf);
                sf = h;
            }
            G.icon[slot] = SDL_CreateTextureFromSurface(G.ren, sf);
            SDL_FreeSurface(sf);
            if (G.icon[slot]) G.icon_state[slot] = pass < 2 ? 2 : 1;
        }
    }
    *custom = G.icon_state[slot] == 2;
    return G.icon_state[slot] > 0 ? G.icon[slot] : NULL;
}

/* ---------- the mouse: every screen notes where its items are while it is
   drawn (hot spots); pointing at one selects it, a click opens it. Moving
   there is done with the same steps the buttons make, so each screen's own
   rules (wrapping, scrolling) still apply. ---------- */
typedef struct { SDL_Rect r; int steps; enum Action fwd, back; int hover; } Hot;   /* hover: 1 pointing selects, 0 a click selects, 2 a click only switches */
#define MAX_HOT 160
static Hot hots[MAX_HOT];
static int nhot;
static Uint32 mouse_seen;                   /* last time the mouse moved (pointer shown) */

static void hot_add(int x, int y, int w, int h, int idx, int sel, enum Action fwd, enum Action back, int hover) {
    if (nhot >= MAX_HOT) return;
    hots[nhot++] = (Hot){{x, y, w, h}, idx - sel, fwd, back, hover};
}

static Hot *hot_at(int x, int y) {
    for (int i = nhot - 1; i >= 0; i--) {            /* drawn last = on top */
        SDL_Point pt = {x, y};
        if (SDL_PointInRect(&pt, &hots[i].r)) return &hots[i];
    }
    return NULL;
}

static void handle(enum Action a);
static void hot_go(Hot *h) {
    int n = h->steps;
    for (int k = 0; k < (n < 0 ? -n : n) && k < 400; k++) handle(n > 0 ? h->fwd : h->back);
    h->steps = 0;
}

/* home: a horizontal carousel of tiles (collections, systems, Settings) */
static int home_count(void) { return G.ntiles; }

/* Ember's music and video players (media.h) */
static void music_stop(void);
static void music_tick(void);
static void music_game_begin(void);
static void music_game_end(void);
static void music_games_val(char *val, size_t n);
static void music_games_change(int d);
static void music_open_from(enum Screen ret);
static void videos_open_from(enum Screen ret);
static void music_input(enum Action a);
static void draw_music(void);
static int music_wake(void);
#ifndef EMBER_DESKTOP
static int music_idle(void);
#endif
static void music_now_line(int y);
static int song_on(void);              /* a song is playing (media.h) */
static int music_qm_input(enum Action a);
static void music_qm_draw(void);
static void music_tile_sub(char *sub, size_t n);
static void home_tile_info(const Tile *t, const char **title, char *sub, size_t n) {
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
    case T_DISCOVER:
        *title = "Discover";
        snprintf(sub, n, "picked for you today");
        break;
    case T_SEARCH:
        *title = "Search";
        snprintf(sub, n, "every console");
        break;
    case T_GENRE:
        *title = "Genres";
        snprintf(sub, n, "platform, RPG, racing...");
        break;
    case T_PHOTOS:
        *title = "Photos";
        snprintf(sub, n, "pictures and photo frame");
        break;
    case T_SHOTS: {
        *title = "Screenshots";
        int c = shots_count();
        snprintf(sub, n, c == 1 ? tr("1 from your games") : tr("%d from your games"), c);
        break;
    }
    case T_CALENDAR: {
        *title = "Calendar";
        time_t now = time(NULL);
        struct tm tm;
        localtime_r(&now, &tm);
        strftime(sub, n, "%A, %B %-d", &tm);
        break;
    }
    case T_CLOCK: {
        *title = "Clock";
        time_t now = time(NULL);
        struct tm tm;
        localtime_r(&now, &tm);
        if (pref_int("ember/clock_24h", 0)) snprintf(sub, n, "%02d:%02d  -  alarms, timer", tm.tm_hour, tm.tm_min);
        else snprintf(sub, n, "%d:%02d %s  -  alarms, timer", tm.tm_hour % 12 ? tm.tm_hour % 12 : 12, tm.tm_min, tm.tm_hour < 12 ? "AM" : "PM");
        break;
    }
    case T_NEARBY: {
        *title = "Play together";
        int k = near_seen_count();
        snprintf(sub, n, "%d %s", k, tr(k == 1 ? "game on this Wi-Fi" : "games on this Wi-Fi"));
        break;
    }
    case T_MUSIC:
        *title = "Music";
        music_tile_sub(sub, n);
        break;
    case T_VIDEOS:
        *title = "Videos";
        snprintf(sub, n, "%s", tr("films, shows and clips"));
        break;
    case T_PLAYER:
        *title = "Who's playing";
        snprintf(sub, n, "%s", prof_name());
        break;
    case T_DAILY:
        *title = "Today's game";
        daily_tile_sub(sub, n);
        break;
    case T_MINE:
        *title = "My shelf";
        c = mine_count();
        if (c) snprintf(sub, n, tr(c == 1 ? "%d game, your way" : "%d games, your way"), c);
        else snprintf(sub, n, "%s", tr("put your games here"));
        break;
    case T_KIDS:
        *title = "Games";
        c = G.coll_count[T_KIDS];
        snprintf(sub, n, "%d game%s", c, c == 1 ? "" : "s");
        break;
    case T_SHELVES:
        *title = "Shelves";
        snprintf(sub, n, "%s", tr("browse by shelf"));
        break;
    case T_COLL:
        *title = t->sys >= 0 && t->sys < ncolls ? coll_names[t->sys] : "Collection";
        c = t->sys >= 0 && t->sys < ncolls ? coll_n[t->sys] : 0;
        snprintf(sub, n, "%d game%s", c, c == 1 ? "" : "s");
        break;
    case T_FAV: case T_MULTI: case T_PARTY: case T_MOST:
        *title = HOME_NAME[home_idx(t->kind)];
        c = G.coll_count[t->kind];
        if (c) snprintf(sub, n, "%d game%s", c, c == 1 ? "" : "s");
        else snprintf(sub, n, "%s", t->kind == T_FAV ? "press Y on a game" : t->kind == T_MOST ? "play a game first" : "none found yet");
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
    case T_MULTI: case T_NEARBY: return "players2";
    case T_PARTY: return "players4";
    case T_DISCOVER: return "discover";
    case T_SEARCH: return "search";
    case T_GENRE: return "genres";
    case T_CLOCK: return "clock";
    case T_CALENDAR: return "calendar";
    case T_PHOTOS: case T_SHOTS: return "photos";
    case T_COLL: case T_KIDS: return "collection";
    case T_MINE: return "shelves";
    case T_MOST: return "mostplayed";
    case T_DAILY: return "daily";
    case T_SHELVES: return "shelves";
    case T_MUSIC: return "music";
    case T_VIDEOS: return "videos";
    default: return "settings";
    }
}

/* how many UP/DOWN presses from one Home stop to another (the second row is
   skipped when it is empty); negative is up */
static int home_steps(int from, int to) {
    int d = to - from;
    if (!nhome2 && from != to && ((from < 1 && to > 1) || (from > 1 && to < 1))) d += d > 0 ? -1 : 1;
    return d;
}
/* a tap on something outside the stop you are on moves there first */
static void home_hot(int x, int y, int w, int h, int idx, int sel, int lv, int vt, int vb) {
    if (y < vt) { h -= vt - y; y = vt; }
    if (y + h > vb) h = vb - y;
    if (h <= 0) return;
    if (lv == home_lv) hot_add(x, y, w, h, idx, sel, A_RIGHT, A_LEFT, 0);
    else hot_add(x, y, w, h, home_steps(home_lv, lv), 0, A_DOWN, A_UP, 0);
}

/* ---------- Home ----------
   The main row as square cards: the one you are on large, with a ring round it
   and its name below; the others run off the edges, picture only. Search sits
   in the middle of the header, and the second row is a row of round buttons
   with Settings at its end. Everything fits on one screen: UP goes to Search,
   DOWN to the round buttons, DOWN again to Settings. */

/* a tile's picture in a square: its icon, the player's face or today's box art */
static void home_pic(const Tile *t, int x, int y, int sz, Col tint, int faded) {
    if (t->kind == T_PLAYER) { prof_avatar_now(x + sz / 2, y + sz / 2, sz / 2 - 2); return; }
    if (t->kind == T_DAILY && daily_tile_art(x, y, sz, sz)) return;
    int slot = t->kind == T_SYS ? t->sys : MAX_SYSTEMS + (int)t->kind, custom = 0;
    SDL_Texture *ic = tile_icon(slot, tile_icon_id(t), &custom);
    if (!ic) {                                   /* no picture: big initials */
        const char *title;
        char sub[64], init[4] = {0};
        home_tile_info(t, &title, sub, sizeof sub);
        int ni = 0;
        for (const char *c = title; *c && ni < 3; c++)
            if ((c == title || c[-1] == ' ') && isalnum((unsigned char)*c)) init[ni++] = *c;
        draw_text(sz >= 80 ? G.f_big : G.f_med, init, x + sz / 2,
                  y + (sz - from_px(TTF_FontLineSkip(sz >= 80 ? G.f_big : G.f_med))) / 2, tint, 1, 0);
        return;
    }
    if (custom) SDL_SetTextureColorMod(ic, 255, 255, 255);
    else SDL_SetTextureColorMod(ic, tint.r, tint.g, tint.b);
    SDL_SetTextureAlphaMod(ic, faded && custom ? 150 : 255);
    draw_art(ic, x, y, sz, sz);
    SDL_SetTextureAlphaMod(ic, 255);
}

/* the main row: square cards that slide left and right */
static void home_cards(const Tile *row, int n, int selected, float *pos, Uint32 *last,
                       int cy, int sw, int nw, int gap, int vt, int vb) {
    int cx = SCREEN_W / 2, foc = home_lv == 0;
    if (fabsf(*pos - selected) > 1.5f || n <= 1) { *pos = (float)selected; *last = 0; }   /* wrapping round the ends snaps */
    *pos = glide(*pos, (float)selected, last);
    float step = sw / 2.0f + gap + nw / 2.0f;
    float reach = (SCREEN_W / 2.0f - sw / 2.0f - gap) / (nw + gap) + 1.2f;   /* as many as reach the screen's edges */
    Col quiet = col_mix(C_BG, C_PANEL, 70);
    for (int pass = 0; pass < 2; pass++)            /* the others first, the one in the middle on top */
    for (int i = 0; i < n; i++) {
        float off = i - *pos, ao = fabsf(off);
        if (ao > reach) continue;
        int centre = ao < 0.5f;
        if (centre != pass) continue;
        float e = 1.0f - fminf(ao, 1.0f);           /* 1 at the centre */
        int w = (int)lroundf(nw + (sw - nw) * e);
        float past = ao > 1 ? (ao - 1) * (nw + gap) : 0;
        int x = cx + (int)lroundf((off > 0 ? 1 : -1) * (fminf(ao, 1.0f) * step + past)) - w / 2;
        int y = cy - w / 2;
        int sel = i == selected && foc, mark = i == selected && !foc;
        if (sel || mark) fill_round(x - 5, y - 5, w + 10, w + 10, 23, sel ? C_ACCENT : C_ACCENT_DIM);
        if (sel) fill_round(x - 1, y - 1, w + 2, w + 2, 19, C_BG);
        fill_round(x + (sel ? 2 : 0), y + (sel ? 2 : 0), w - (sel ? 4 : 0), w - (sel ? 4 : 0), 18, centre ? C_PANEL : quiet);
        home_hot(x, y, w, w, i, selected, 0, vt, vb);
        int isz = w * 62 / 100;
        home_pic(&row[i], x + (w - isz) / 2, y + (w - isz) / 2, isz, sel ? C_ACCENT : centre ? C_TEXT : C_DIM, !centre);
        if (centre) {
            const char *title;
            char sub[64];
            home_tile_info(&row[i], &title, sub, sizeof sub);
            draw_text(G.f_med, title, cx, y + w + 14, C_TEXT, 1, SCREEN_W - 80);
            draw_text(G.f_small, sub, cx, y + w + 42, C_DIM, 1, SCREEN_W - 80);
        }
    }
}

/* the second row as round buttons, then Settings after a short line; the
   name shows under the one you are on */
static void home_dock(int y, int sz, int vt, int vb) {
    int n = nhome2, cnt = n + 1, isz = sz * 52 / 100, gap = 14, sep = n ? 14 : 0;
    int total = cnt * sz + (cnt - 1) * gap + sep;
    int x = (SCREEN_W - total) / 2;
    if (x < 20) {                                   /* too many to fit: keep the one you are on in sight */
        int at = home_lv == 2 ? n : home2_sel;
        x = SCREEN_W / 2 - at * (sz + gap) - (home_lv == 2 ? sep : 0) - sz / 2;
        if (x > 20) x = 20;
        if (x + total < SCREEN_W - 20) x = SCREEN_W - 20 - total;
    }
    for (int i = 0; i < cnt; i++) {
        int gear = i == n, lv = gear ? 2 : 1;
        if (gear && n) {
            fill(x + sep / 2 - gap / 2 - 1, y + sz / 2 - 12, 2, 24, col_mix(C_BG, C_DIM, 35));
            x += sep;
        }
        int sel = home_lv == lv && (gear || i == home2_sel), mark = !gear && i == home2_sel && home_lv != 1;
        if (mark) fill_round(x - 3, y - 3, sz + 6, sz + 6, (sz + 6) / 2, C_ACCENT_DIM);
        fill_round(x, y, sz, sz, sz / 2, sel ? C_ACCENT : C_PANEL);
        home_hot(x, y, sz, sz, gear ? 0 : i, gear ? 0 : home2_sel, lv, vt, vb);
        Tile gt = {T_SETTINGS, -1};
        const Tile *t = gear ? &gt : &home2[i];
        home_pic(t, x + (sz - isz) / 2, y + (sz - isz) / 2, isz, sel ? C_DARK : mark ? C_ACCENT : C_DIM, 0);
        if (sel || mark) {
            const char *title = "Settings";
            char sub[64];
            if (!gear) home_tile_info(t, &title, sub, sizeof sub);
            draw_text(G.f_small, title, x + sz / 2, y + sz + 8, sel ? C_TEXT : C_DIM, 1, 0);
        }
        x += sz + gap;
    }
}

/* Search, in the middle of the header */
static void home_header_search(void) {
    int foc = home_lv == -1, h = 30, isz = 18, tw = 0;
    text_size(G.f_small, tr("Search"), &tw);
    int w = 14 + isz + 8 + tw + 18, x = (SCREEN_W - w) / 2, y = 7;
    fill_round(x, y, w, h, h / 2, foc ? C_ACCENT : col_mix(C_PANEL, C_BG, 45));
    home_hot(x, y, w, h, 0, 0, -1, 0, SCREEN_H);
    Tile t = {T_SEARCH, -1};
    home_pic(&t, x + 14, y + (h - isz) / 2, isz, foc ? C_DARK : C_DIM, 0);
    draw_text(G.f_small, "Search", x + 14 + isz + 8, y + (h - from_px(TTF_FontLineSkip(G.f_small))) / 2, foc ? C_DARK : C_TEXT, 0, 0);
}

/* Home's bottom bar, right end: where UP and DOWN go from here, an arrow and a
   word each (tap one to go there) */
static void home_updown_hints(void) {
    const char *lab[2] = {   /* [0] up, [1] down */
        home_lv == 0 ? "Search" : home_lv == 1 ? "Games" : home_lv == 2 ? (nhome2 ? "More" : "Games") : NULL,
        home_lv == -1 ? "Games" : home_lv == 0 ? (nhome2 ? "More" : "Settings") : home_lv == 1 ? "Settings" : NULL};
    int y = SCREEN_H - 34, x = SCREEN_W - 18;
    for (int i = 1; i >= 0; i--) {                 /* right to left: down, then up */
        if (!lab[i]) continue;
        int tw = 0;
        text_size(G.f_small, tr(lab[i]), &tw);
        int w = 22 + tw;                           /* the arrow, a gap, the word */
        x -= w;
        float ax = x + 7, ay = y + 17;
        SDL_SetRenderDrawColor(G.ren, C_ACCENT.r, C_ACCENT.g, C_ACCENT.b, 255);
        float d = i == 0 ? -3.5f : 3.5f;           /* the chevron's point: up, or down */
        quad_line(ax - 7, ay - d, ax, ay + d, 2.5f, 1);
        quad_line(ax, ay + d, ax + 7, ay - d, 2.5f, 1);
        draw_text(G.f_small, lab[i], x + 22, SCREEN_H - 27, C_TEXT, 0, 0);
        hot_add(x - 8, y, w + 16, 34, 1, 0, i ? A_DOWN : A_UP, i ? A_UP : A_DOWN, 0);
        x -= 28;
    }
}

static void draw_home(void) {
    coll_counts();
    int n = home_count(), kid = kid_on();
    if (kid) home_lv = 0;
    int tv = tv_big();                  /* the couch layout: bigger cards and buttons */
    int nw = tv ? 180 : 150, gap = 16, dock = tv ? 60 : 54;
    int line = G.nvis == 0 || (song_on() && !(home_lv == 0 && n && G.tiles[G.home_sel].kind == T_MUSIC)
                                         && !(home_lv == 1 && nhome2 && home2[home2_sel].kind == T_MUSIC));
    int vt = 46, vb = SCREEN_H - 34;
    /* on the TV: as large as leaves the round buttons' names above the bottom bar */
    int sw = !tv ? 196 : kid ? 230 : line ? 204 : 222;
    int y_row = kid ? (vt + vb - sw) / 2 - 24 : tv ? 54 : line ? 60 : 66;   /* a little higher with the song line below */
    static float pos;
    static Uint32 last;
    if (n == 0) draw_text(G.f_small, "Every tile is hidden. Settings > Home screen shows them again.", SCREEN_W / 2, y_row + sw / 2 - 10, C_DIM, 1, SCREEN_W - 40);
    else home_cards(G.tiles, n, G.home_sel, &pos, &last, y_row + sw / 2, sw, nw, gap, vt, vb);
    if (!kid) home_dock(y_row + sw + (tv ? 74 : 76), dock, vt, vb);

    draw_header(OS_NAME);
    if (!kid) home_header_search();
    prof_header_chip(OS_NAME);   /* who's playing, with two or more players */
    if (G.nvis == 0) {
        char msg[PATH_LEN + 64];
        snprintf(msg, sizeof msg, "No games yet. Copy ROMs into %s/<system>/", G.roms_dir);
        draw_text(G.f_small, msg, SCREEN_W / 2, SCREEN_H - 34 - 26, C_ACCENT2, 1, SCREEN_W - 40);
    } else if (line) music_now_line(SCREEN_H - 34 - 24);   /* the song playing, if any (media.h): small, and not twice */
    draw_footer(home_lv == -1 || home_lv == 2 ? "A  open     START  menu" : n || home_lv == 1 ? "A  open     L/R  page     START  menu" : "START  menu");
    if (!kid) home_updown_hints();
}

static int list_w = 720;   /* narrower when box art is shown beside the list */

static void draw_list(const char *title, int count, int sel, int *top,
                      const char *(*label_at)(int, char *, size_t)) {
    draw_header(title);
    int row_h = tv_big() ? 46 : 40, y0 = 56, rows = (SCREEN_H - 34 - y0 - 6) / row_h;
    int dy = (row_h - 40) / 2;           /* the row's contents, centred in a taller row */
    if (sel < *top) *top = sel;
    if (sel >= *top + rows) *top = sel - rows + 1;
    if (*top < 0) *top = 0;
    char buf[300];
    /* the highlight glides to the selected row (a different list, or a jump of
       a page, snaps) */
    static struct { const void *key; int count; float y; Uint32 last; } hl;
    float ty = (float)(y0 + (sel - *top) * row_h);
    if (hl.key != (const void *)label_at || hl.count != count || fabsf(hl.y - ty) > row_h * 3) { hl.y = ty; hl.last = 0; }
    hl.key = (const void *)label_at; hl.count = count;
    hl.y = glide(hl.y, ty, &hl.last);
    if (count > 0) fill_round(12, (int)lroundf(hl.y), list_w - 24, row_h - 4, 10, C_ACCENT);
    for (int r = 0; r < rows && *top + r < count; r++) {
        int i = *top + r;
        int y = y0 + r * row_h;
        hot_add(12, y, list_w - 24, row_h - 4, i, sel, A_DOWN, A_UP, 1);
        y += dy;
        const char *lab = label_at(i, buf, sizeof buf);
        int tx = 28;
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
        if (lab[0] == '\x03' || lab[0] == '\x04') {   /* a check box: \x03 ticked, \x04 not */
            int on = lab[0] == '\x03';
            lab++;
            fill_round(tx - 2, y + 7, 22, 22, 5, i == sel ? C_DARK : C_ACCENT2);
            if (!on) fill_round(tx + 1, y + 10, 16, 16, 3, i == sel ? C_ACCENT : C_BG);
            else {                              /* a tick */
                Col k = i == sel ? C_ACCENT : C_BG;
                SDL_SetRenderDrawColor(G.ren, k.r, k.g, k.b, 255);
                quad_line(tx + 3, y + 18, tx + 7.5f, y + 23, 3.0f, 1);
                quad_line(tx + 7.5f, y + 23, tx + 15, y + 12, 3.0f, 1);
            }
            tx += 30;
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
    else if (G.list_kind == T_DISCOVER) {
        MEnt *m = media_get(r->sys, r->path);
        if (m && m->f[MF_GENRE]) snprintf(b, n, "%s%s  \xC2\xB7  %s  \xC2\xB7  %s", star, r->label, sys_name(r->sys), m->f[MF_GENRE]);
        else snprintf(b, n, "%s%s  \xC2\xB7  %s", star, r->label, sys_name(r->sys));
    }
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
    long sec = play_total(si, G.recent[i].path);
    if (sec >= 60) {
        char pt[48];
        fmt_playtime(sec, pt, sizeof pt);
        size_t l = strlen(b);
        snprintf(b + l, n - l, "  ·  %s", pt);
    }
    return b;
}

/* ---------- running helper commands (no shell: SSIDs/passwords are argv) ---------- */
static int cmd_capture(char *const argv[], char *out, size_t n) {
    int fd;
    if (out && n) out[0] = 0;
    pf_pid pid = pf_spawn_reader(argv, PF_QUIET, &fd, 0, 0);
    if (pid < 0) return -1;
    size_t len = 0;
    char tmp[512];
    long r;
    while ((r = pf_read(fd, tmp, sizeof tmp)) > 0) {
        if (out && len + 1 < n) {
            size_t c = (size_t)r < n - 1 - len ? (size_t)r : n - 1 - len;
            memcpy(out + len, tmp, c);
            len += c;
            out[len] = 0;
        }
    }
    pf_close(fd);
    return pf_wait(pid);
}

/* Fire-and-forget for slow commands (turning Wi-Fi on, connecting). */
static void cmd_background(char *const argv[]) {
    if (G.bg_pid > 0) return;   /* one at a time */
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid > 0) G.bg_pid = pid;
}

/* Settings > System > Problem report: logs saved as a text file the user can
   read and then attach to a bug report; nothing is sent from here */
static void report_start(void) {
    if (G.report_pid > 0) return;
    char *argv[] = {"ember-diag", "report", NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET | PF_NO_INPUT);
    if (pid > 0) { G.report_pid = pid; toast("Saving the problem report..."); }
}

static void report_reap(void) {
    int code = -1;
    if (!pf_done(G.report_pid, &code)) return;
    G.report_pid = 0;
    int ok = code == 0;
    toast(ok ? "Saved in problem-reports on the card" : "The report could not be saved");
    G.toast_until = SDL_GetTicks() + 6000;
}

static void reap_background(void) {
    int code = -1;
    if (pf_done(G.bg_pid, &code)) {
        G.bg_pid = 0;
        G.wifi_poll_at = 0;     /* refresh status right away */
        if (G.ra_sending) {     /* RetroAchievements > Earned offline: sent */
            G.ra_sending = 0;
            toast(code == 0 ? "Sent to RetroAchievements" : "Some are still waiting: is Wi-Fi on?");
        }
    }
}

/* ---------- Wi-Fi ---------- */
/* ---------- status commands without stopping the screen ----------
   ember-wifi status (wpa_cli) and ember-bt status (bluetoothctl) take from a
   few hundredths of a second to over a second on the H700, more while the
   radios are still starting at boot. Run in the foreground they froze the
   start-up animation and made Settings stutter every few seconds, so the
   ones that only refresh a status line run alongside the launcher. */
typedef struct { pf_pid pid; int fd; size_t len; char buf[4096]; } AsyncCap;
static AsyncCap wifi_cap = {-1, -1, 0, ""}, bt_cap = {-1, -1, 0, ""};

/* 1 when it started (or was already running) */
static int acap_start(AsyncCap *a, char *const argv[]) {
    if (a->pid > 0) return 1;
    a->len = 0;
    a->buf[0] = 0;
    a->pid = pf_spawn_reader(argv, PF_QUIET | PF_NO_INPUT, &a->fd, 0, 1);
    return a->pid > 0;
}
/* 1 once it ended: its output in a->buf, its exit code in *code */
static int acap_poll(AsyncCap *a, int *code) {
    if (a->pid <= 0) return 0;
    char tmp[512];
    long r;
    while (a->fd >= 0 && (r = pf_read(a->fd, tmp, sizeof tmp)) > 0) {
        size_t c = (size_t)r < sizeof a->buf - 1 - a->len ? (size_t)r : sizeof a->buf - 1 - a->len;
        memcpy(a->buf + a->len, tmp, c);
        a->len += c;
        a->buf[a->len] = 0;
    }
    if (a->fd >= 0 && r < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;   /* more to come */
    pf_close(a->fd);
    a->fd = -1;
    *code = pf_wait(a->pid);
    a->pid = -1;
    return 1;
}

static void wifi_status_parse(char *buf, int ok) {
    G.wstate[0] = G.wssid[0] = G.wip[0] = 0;
    if (!ok) { snprintf(G.wstate, sizeof G.wstate, "UNAVAILABLE"); return; }
    char *save = NULL;
    for (char *l = strtok_r(buf, "\n", &save); l; l = strtok_r(NULL, "\n", &save)) {
        if (!strncmp(l, "state=", 6)) snprintf(G.wstate, sizeof G.wstate, "%s", l + 6);
        else if (!strncmp(l, "ssid=", 5)) snprintf(G.wssid, sizeof G.wssid, "%s", l + 5);
        else if (!strncmp(l, "ip=", 3)) snprintf(G.wip, sizeof G.wip, "%s", l + 3);
    }
    if (G.bg_pid <= 0) G.wifi_on = strcmp(G.wstate, "OFF") != 0;
}
/* the status line only, alongside (see AsyncCap); wifi_status_tick takes the answer */
static void wifi_status_async(void) {
    if (DESKTOP) return;
    char *argv[] = {G.wifi_cmd, "status", NULL};
    if (!acap_start(&wifi_cap, argv)) wifi_status_parse(NULL, 0);
}
static void wifi_status_tick(void) {
    int code;
    if (acap_poll(&wifi_cap, &code)) wifi_status_parse(wifi_cap.buf, code == 0);
}

static void wifi_refresh(int with_list) {
    if (DESKTOP) return;
    char buf[4096];
    char *argv_status[] = {G.wifi_cmd, "status", NULL};
    int ok = cmd_capture(argv_status, buf, sizeof buf) == 0;
    wifi_status_parse(buf, ok);
    if (!ok || !with_list) return;

    char *argv_list[] = {G.wifi_cmd, "list", NULL};
    char cur[64];
    snprintf(cur, sizeof cur, "%s", G.wifi_sel > 0 && G.wifi_sel <= G.nnets ? G.nets[G.wifi_sel - 1].ssid : "");
    G.nnets = 0;
    if (cmd_capture(argv_list, buf, sizeof buf) != 0) return;
    char *save = NULL;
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
    /* (the companion app's QR screen too: its code follows the address) */
    if (G.screen != SCR_WIFI && G.screen != SCR_SETTINGS && G.screen != SCR_WEBQR && G.screen != SCR_SHARE) {
        /* everywhere else, keep knowing whether we're online: Wi-Fi often
           joins after the launcher has started (about 18 s into boot), and
           Ports, box art, streaming... ask G.wstate before they go online */
        static Uint32 bg_at;
        if (DESKTOP || now < bg_at) return;
        int online = !strcmp(G.wstate, "COMPLETED");
        bg_at = now + (online || !G.wifi_on ? 30000 : 5000);
        wifi_status_async();
        return;
    }
    if (now < G.wifi_poll_at) return;
    G.wifi_poll_at = now + (G.screen == SCR_WIFI ? 2000 : 4000);
    if (G.screen == SCR_WIFI) wifi_refresh(1);
    else wifi_status_async();             /* Settings' status line: without a stutter */
    if (G.screen == SCR_WIFI && G.wifi_on && now >= G.wifi_scan_at) {
        char *argv[] = {G.wifi_cmd, "scan", NULL};
        cmd_capture(argv, NULL, 0);
        G.wifi_scan_at = now + 12000;
    }
}

/* online right now? Asks ember-wifi again when the last answer said no, so a
   network that joined a moment ago counts (a button press can wait 50 ms) */
static int wifi_online_now(void) {
    if (DESKTOP) return 1;
    if (strcmp(G.wstate, "COMPLETED")) wifi_refresh(0);
    return !strcmp(G.wstate, "COMPLETED");
}

static const char *wifi_summary(void) {
    static char buf[128];
    const char *st = G.wstate;
    if (G.bg_pid > 0 && !G.wifi_on) return "Turning off...";
    if (G.bg_pid > 0 && !strcmp(st, "OFF")) return "Turning on...";
    if (!strcmp(st, "UNAVAILABLE")) return "Not available";
    if (!strcmp(st, "OFF") || !st[0]) return "Off";
    if (!strcmp(st, "HOTSPOT")) return "Playing without a router";   /* ember-wifi hotspot */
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
/* settings, once read, are kept for up to a second: drawing asks for the
   same few many times a frame, and each read is a file on the card. Changed
   here (pref_set_int), the copy goes at once; changed by another program (the
   companion app), it shows within a second (main loop's 1 s tick) */
#define PCACHE_N 48
static struct { char name[40]; int def, v; } pcache[PCACHE_N];
static int npcache;
static void pref_cache_clear(void) { npcache = 0; }
static int pref_int(const char *name, int def) {
    for (int i = 0; i < npcache; i++)
        if (pcache[i].def == def && !strcmp(pcache[i].name, name)) return pcache[i].v;
    char p[PATH_LEN + 64];
    snprintf(p, sizeof p, "%s/%s", G.data_dir, name);
    int v = read_int_file(p, def);
    if (npcache < PCACHE_N && strlen(name) < sizeof pcache[0].name) {
        snprintf(pcache[npcache].name, sizeof pcache[0].name, "%s", name);
        pcache[npcache].def = def;
        pcache[npcache++].v = v;
    }
    return v;
}

static void pref_set_int(const char *name, int v) {
    char p[PATH_LEN + 64];
    pref_cache_clear();
    pf_mkdir(G.data_dir);
    snprintf(p, sizeof p, "%s/%s", G.data_dir, name);
    char *slash = strrchr(p, '/');
    if (slash && slash > p + strlen(G.data_dir)) { *slash = 0; pf_mkdir(p); *slash = '/'; }
    write_int_file(p, v);
}

static int run_quiet(char *const argv[]) { return cmd_capture(argv, NULL, 0); }

/* ---------- media changes (second SD card in/out, uploads over Wi-Fi) ---------- */
static void ra_load(void);

static int video_up(void);
static void video_down(void);
static void ren_present(void);
/* TV connected or disconnected (ember-hwd): start the picture again so it
   goes to the right screen */
static void tv_connected(int on);       /* TV mode (tv.h): controllers when the TV connects */
static void tv_tick(void);
static void hdmi_check(void) {
    static int seen = -1;
    int on = hdmi_active();
    tv_tick();
    if (seen == -1) { seen = on; if (on) tv_connected(1); return; }
    if (on == seen) return;
    seen = on;
    video_down();
    if (video_up() != 0) { G.running = 0; return; }
    toast(on ? "Showing on the TV" : "Showing on the built-in screen");
    tv_connected(on);
}

/* theme files added or removed (companion app upload, card swap) */
static void themes_check(void) {
    static time_t seen = -1;
    char d[PATH_LEN];
    snprintf(d, sizeof d, "%s/themes", G.roms_dir);
    /* the folder, and each theme folder in it (a theme saved from the
       companion app changes its own folder, not the top one) */
    struct stat st;
    time_t m = stat(d, &st) == 0 ? st.st_mtime : 0;
    DIR *dd = m ? opendir(d) : NULL;
    if (dd) {
        struct dirent *e;
        while ((e = readdir(dd))) {
            if (e->d_name[0] == '.') continue;
            char p[PATH_LEN + 300];
            snprintf(p, sizeof p, "%s/%s", d, e->d_name);
            if (stat(p, &st) == 0) m += st.st_mtime % 100003;
            snprintf(p, sizeof p, "%s/%s/theme.ini", d, e->d_name);
            if (stat(p, &st) == 0) m += st.st_mtime % 100019 + (time_t)st.st_size;
        }
        closedir(dd);
    }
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
    time_t m = stat(RP("/tmp/ember-settings"), &st) == 0 ? st.st_mtime : 0;
    if (!m || m == seen) return;
    int first = seen == 0 && m < time(NULL) - 5;
    seen = m;
    if (first) return;
    themes_load();
    theme_load_saved();
    confirm_b = pref_int("ember/confirm_b", 0) == 1;
    {
        char lc[8];
        pref_str("ember/language", lc, sizeof lc);
        int li = 0;
        for (int i = 0; i < NLANGS; i++) if (!strcmp(lc, LANGS[i][0])) li = i;
        if (li != lang_sel) lang_load(li);
    }
    tcache_clear();
    tz_load();
    brightness_load();
    ra_load();
    home_flags_load();
    build_tiles();
    G.coll_dirty |= COLL_ALL;
    G.osd_kind = 0;
}

/* an update that arrived from the companion app: say so wherever we are */
static void update_notice(void) {
    static char last[96];
    char line[96] = "";
    int card = file_exists(RP("/tmp/ember-update.card"));       /* a file copied onto the card */
    FILE *f = fopen(RP("/tmp/ember-update.status"), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    if (!strcmp(line, last)) return;
    const char *say = NULL;
    if (!strncmp(line, "card", 4) && strncmp(last, "card", 4)) say = "Found an update on the card. Getting it ready...";
    if (!strncmp(line, "error", 5) && card) say = "The update file can't be used: see Settings > Update Ember OS";
    if (say && G.screen != SCR_UPDATE) { toast(say); G.toast_until = SDL_GetTicks() + 6000; }
    snprintf(last, sizeof last, "%s", line);
    if (!strncmp(line, "ready", 5) && G.screen != SCR_UPDATE) {
        toast("Update ready: Settings > Update Ember OS");
        G.toast_until = SDL_GetTicks() + 6000;
    }
}

static void media_check(int force) {
    struct stat st;
    time_t m = stat(RP("/tmp/ember-media"), &st) == 0 ? st.st_mtime : 0;
    if (!force && m == G.media_mtime) return;
    G.media_mtime = m;
    if (!force) {
        refresh_systems();
        if (G.screen == SCR_GAMES && G.list_kind == T_SYS) { G.nroms = scan_system(&G.systems[G.cur_sys], G.roms, MAX_ROMS); lib_take(1); if (G.game_sel >= G.nroms) G.game_sel = G.nroms ? G.nroms - 1 : 0; }
    }
}

/* ---------- Bluetooth ---------- */
static void bt_status_parse(const char *buf, int ok) {
    int on = 0;
    G.bt_avail = ok;
    G.bt_scanning = 0;
    if (strstr(buf, "state=UNAVAILABLE")) G.bt_avail = 0;
    if (strstr(buf, "state=ON")) on = 1;
    if (strstr(buf, "scanning=1")) G.bt_scanning = 1;
    if (G.bt_pid <= 0) G.bt_on = on;
}
/* the status alone, alongside (see AsyncCap) */
static void bt_status_async(void) {
    if (DESKTOP) return;
    char *argv[] = {G.bt_cmd, "status", NULL};
    if (!acap_start(&bt_cap, argv)) bt_status_parse("", 0);
}
static void bt_status_tick(void) {
    int code;
    if (acap_poll(&bt_cap, &code)) bt_status_parse(bt_cap.buf, code == 0);
}

static void bt_refresh(int with_list) {
    if (DESKTOP) return;
    char buf[4096];
    char *argv_s[] = {G.bt_cmd, "status", NULL};
    buf[0] = 0;
    int ok = cmd_capture(argv_s, buf, sizeof buf) == 0;
    bt_status_parse(buf, ok);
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
    char *argv[] = {G.bt_cmd, (char *)what, (char *)mac, NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid > 0) { G.bt_pid = pid; snprintf(G.bt_busy, sizeof G.bt_busy, "%s", busy); }
}

static void bt_reap(void) {
    int code = -1;
    if (pf_done(G.bt_pid, &code)) {
        int ok = code == 0;
        if (!strncmp(G.bt_busy, "Pairing", 7)) toast(ok ? "Paired" : "Pairing failed - put it in pairing mode and try again");
        else if (!strncmp(G.bt_busy, "Connecting", 10) && !ok) toast("Couldn't connect - is it on and nearby?");
        else if (!strncmp(G.bt_busy, "Turning on", 10) && !ok) toast("Bluetooth not available");
        G.bt_pid = 0;
        G.bt_busy[0] = 0;
        G.bt_poll_at = 0;
    }
}

/* Bluetooth headphones/speaker the sound plays on now (ember-volume writes
   /run/ember-audio-bt: address, then name), "" = the speaker or the TV */
static char bt_audio_mac[18], bt_audio_name[64];
static void bt_audio_check(void) {
    if (DESKTOP) return;
    char mac[18] = "", name[64] = "";
    FILE *f = fopen(RP("/run/ember-audio-bt"), "r");
    if (f) {
        char line[96];
        if (fgets(line, sizeof line, f)) { line[strcspn(line, "\n")] = 0; snprintf(mac, sizeof mac, "%s", line); }
        if (fgets(line, sizeof line, f)) { line[strcspn(line, "\n")] = 0; snprintf(name, sizeof name, "%s", line); }
        fclose(f);
    }
    if (!strcmp(mac, bt_audio_mac)) return;
    static int first = 1;
    if (!first) {
        char m[160];
        if (mac[0]) snprintf(m, sizeof m, "%s: %s", tr("Sound plays on"), name[0] ? name : "Bluetooth");
        else {
            char out[16] = "";
            FILE *o = fopen(RP("/run/ember-audio-out"), "r");
            if (o) { if (!fgets(out, sizeof out, o)) out[0] = 0; fclose(o); }
            snprintf(m, sizeof m, "%s", tr(!strncmp(out, "tv", 2) ? "Sound is back on the TV" : "Sound is back on the speaker"));
        }
        toast(m);
    }
    first = 0;
    snprintf(bt_audio_mac, sizeof bt_audio_mac, "%s", mac);
    snprintf(bt_audio_name, sizeof bt_audio_name, "%s", name);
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
    static char b[128];
    if (bt_audio_mac[0]) { snprintf(b, sizeof b, "%s: %s", tr("Sound plays on"), bt_audio_name[0] ? bt_audio_name : "Bluetooth"); return b; }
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
        draw_text(G.f_med, "Turn Bluetooth on to add a controller or headphones", SCREEN_W / 2, ly + 50, C_DIM, 1, SCREEN_W - 40);
    } else if (G.nbts == 0) {
        draw_text(G.f_med, "Put your controller or headphones in pairing mode", SCREEN_W / 2, ly + 40, C_DIM, 1, SCREEN_W - 40);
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
                               !strcmp(G.bts[i].kind, "audio") ? "Audio" : !strcmp(G.bts[i].kind, "mouse") ? "Mouse" : "";
            draw_text(G.f_small, icon, 30, y + 11, s ? C_DARK : C_ACCENT2, 0, 62);
            draw_text(G.f_med, G.bts[i].name, 98, y + 6, c, 0, SCREEN_W - 308);
            const char *tag = G.bts[i].connected ? (!strcmp(G.bts[i].mac, bt_audio_mac) ? "Sound plays here" : "Connected")
                            : G.bts[i].paired ? "Paired" : "Tap A to pair";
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

enum { RA_ENABLE, RA_USER, RA_PASS, RA_HARDCORE, RA_OFFLINE, RA_SEND, RA_COUNT };

/* RetroAchievements without Wi-Fi (ember-raproxy): on unless turned off */
static int ra_offline_on(void) { return pref_int("ember/ra_offline", 1) != 0; }
static const char *ra_offline_dir(void) { return env_or("EMBER_RA_OFFLINE_DIR", "/roms/.ember/cheevos-offline"); }
/* achievements and scores earned offline, not sent yet (checked once a second) */
static int ra_waiting(void) {
    static Uint32 at;
    static int n;
    if (at && SDL_GetTicks() - at < 1000) return n;
    at = SDL_GetTicks();
    char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/queue.jsonl", ra_offline_dir());
    n = 0;
    FILE *f = fopen(p, "r");
    if (f) { int c; while ((c = fgetc(f)) != EOF) if (c == '\n') n++; fclose(f); }
    return n;
}

static void draw_cheevos(void) {
    draw_header("RetroAchievements");
    const char *names[RA_COUNT] = {"Achievements", "Username", "Password", "Hardcore mode", "Play without Wi-Fi", "Earned offline"};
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
        if (i == RA_OFFLINE) snprintf(val, sizeof val, "%s", ra_offline_on() ? "On" : "Off");
        if (i == RA_SEND) {
            int w = ra_waiting();
            if (G.bg_pid > 0 && G.ra_sending) snprintf(val, sizeof val, "%s", tr("Sending..."));
            else if (w) snprintf(val, sizeof val, tr("%d to send (A: send now)"), w);
            else snprintf(val, sizeof val, "%s", tr("All sent"));
        }
        draw_text_fit(val, SCREEN_W - 30, y + 9, sel ? C_DARK : C_DIM, 2, 380);
    }
    int y = 62 + RA_COUNT * 54 + 4;
    if (G.ra_sel == RA_OFFLINE || G.ra_sel == RA_SEND) {
        draw_text(G.f_small, "Play a game once with Wi-Fi; then its achievements work anywhere.", 30, y, C_DIM, 0, SCREEN_W - 60);
        draw_text(G.f_small, "Earned offline: sent when Wi-Fi is back, as softcore.", 30, y + 24, C_DIM, 0, SCREEN_W - 60);
    } else {
        draw_text(G.f_small, "Free account at retroachievements.org. Needs Wi-Fi.", 30, y, C_DIM, 0, SCREEN_W - 60);
        draw_text(G.f_small, ra_logged_in() ? "Signed in: achievements pop up while you play."
                                           : "You'll be signed in when you start your next game.", 30, y + 24, C_DIM, 0, SCREEN_W - 60);
    }
    draw_footer("A  change     LEFT/RIGHT  on/off     B  back");
}

/* ---------- box art ---------- */
static void art_unwant(void);
static void art_clear(void) {
    art_unwant();
    if (G.art) SDL_DestroyTexture(G.art);
    G.art = NULL;
    G.art_for[0] = 0;
}

/* texture for a ROM: DATA/boxart/<system>/<file name without extension>.png */
/* Pictures from other frontends are often 640px or more; decoding those on
   every move through a list is slow on this chip. The first time one is shown
   a small copy is kept in DATA/cache/art (the original is never touched). */
/* 400 on the device; a big screen keeps a larger copy (the tallest box is 360) */
#define ART_MAX art_max()
static int art_max(void) {
    int m = (int)(ui_scale * 360);
    return m < 400 ? 400 : m > 1600 ? 1600 : (m + 99) / 100 * 100;
}
/* the folders art_find_files looks in, read once from the drawing thread */
static char ad_get[PATH_LEN], ad_builtin[PATH_LEN], ad_boxes[PATH_LEN];
static void art_dirs(void) {
    if (ad_boxes[0]) return;
    snprintf(ad_get, sizeof ad_get, "%s", env_or("EMBER_PORTS_GET", DESKTOP ? SHARE("ports-get-pc") : SHARE("ports-get")));
    snprintf(ad_builtin, sizeof ad_builtin, "%s", env_or("EMBER_BUILTIN_PORTS", SHARE("ports")));
    snprintf(ad_boxes, sizeof ad_boxes, "%s", SHARE("boxes"));
}

/* the small copy, else the picture itself made small. keep: where the copy
   should go (art_keep) when it isn't there yet, else "". Used from the
   picture thread too (picload.h): nothing here may touch the renderer. */
static SDL_Surface *art_load(const char *path, int max, char *keep, size_t kn) {
    struct stat st;
    keep[0] = 0;
    if (stat(path, &st) != 0) return NULL;
    unsigned long h = 2166136261u;
    for (const char *c = path; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
    /* Ember's own pictures get a new date with every update: their size tells
       them apart, or every update would make all the Ports boxes again */
    size_t lb = strlen(ad_boxes), lp = strlen(ad_builtin);
    int own = (lb && !strncmp(path, ad_boxes, lb)) || (lp && !strncmp(path, ad_builtin, lp));
    h ^= (own ? 0 : (unsigned long)st.st_mtime * 31) + (unsigned long)st.st_size;
    if (max != 400) h ^= (unsigned long)max * 2654435761u;   /* each size cached apart */
    char cp[PATH_LEN + 64];
    snprintf(cp, sizeof cp, "%s/cache/art/%08lx.png", G.data_dir, h & 0xffffffffu);
    SDL_Surface *sf = file_exists(cp) ? IMG_Load(cp) : NULL;
    if (sf) return sf;
    sf = IMG_Load(path);
    if (!sf || (sf->w <= max && sf->h <= max)) return sf;
    double k = (double)max / (sf->w > sf->h ? sf->w : sf->h);
    SDL_Surface *src = SDL_ConvertSurfaceFormat(sf, SDL_PIXELFORMAT_ARGB8888, 0);
    SDL_Surface *small = SDL_CreateRGBSurfaceWithFormat(0, SDL_max(1, (int)(sf->w * k)), SDL_max(1, (int)(sf->h * k)), 32, SDL_PIXELFORMAT_ARGB8888);
    if (src && small && SDL_SoftStretchLinear(src, NULL, small, NULL) == 0) {
        snprintf(keep, kn, "%s", cp);
        SDL_FreeSurface(src);
        SDL_FreeSurface(sf);
        return small;
    }
    if (src) SDL_FreeSurface(src);
    if (small) SDL_FreeSurface(small);
    return sf;
}
/* written beside it first, so a half-written copy is never read */
static void art_keep(SDL_Surface *small, const char *cp) {
    char t[PATH_LEN + 96];
    snprintf(t, sizeof t, "%s/cache", G.data_dir);
    pf_mkdir(t);
    snprintf(t, sizeof t, "%s/cache/art", G.data_dir);
    pf_mkdir(t);
    snprintf(t, sizeof t, "%s.%lx", cp, (unsigned long)SDL_ThreadID());
    if (IMG_SavePNG(small, t) != 0 || rename(t, cp) != 0) unlink(t);
}
/* at once, for the few screens that show a single picture */
static SDL_Surface *load_art_cached(const char *path) {
    char keep[PATH_LEN + 64];
    SDL_Surface *sf = art_load(path, ART_MAX, keep, sizeof keep);
    if (sf && keep[0]) art_keep(sf, keep);
    return sf;
}

static int find_system(const char *id);
static MEnt *media_get(int sys, const char *path);

/* texture for a ROM: the media index (other frontends' art), our own
   DATA/boxart/<system>/<name>.png, or Batocera-named files beside the game */
static int art_find(const char *sys, const char *rom, char *p, size_t pn);
/* read and validate the port id stored on the first line of a .eport file */
static int read_eport_id(const char *path, char *out, size_t n) {
    if (!path || !out || n < 2) return 0;
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    int ok = fgets(out, (int)n, f) != NULL;
    fclose(f);
    if (!ok) return 0;
    out[strcspn(out, "\r\n")] = 0;
    if (!out[0]) return 0;
    for (size_t i = 0; out[i]; i++) {
        unsigned char c = (unsigned char)out[i];
        if (!isalnum(c) && c != '_' && c != '-') { out[0] = 0; return 0; }
    }
    return 1;
}

/* where a ROM's picture is (into p), 0 when it has none. pic: the one the
   media index names, or "". Only looks at files: the picture thread uses it
   (picload.h). */
static int art_find_files(const char *sys, const char *rom, const char *pic, char *p, size_t pn) {
    const char *base = strrchr(rom, '/');
    base = base ? base + 1 : rom;
    char name[512];
    snprintf(name, sizeof name, "%s", base);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    /* Ember's own bundled covers take priority for PortMaster, catalog ports,
       and built-in Ports games (ahead of PortMaster downloads/screenshots). */
    if (!strcasecmp(base, "PortMaster.sh")) {
        snprintf(p, pn, "%s/portmaster.png", ad_boxes);
        if (file_exists(p)) return 1;
    }
    if (!strcmp(sys, "ports") || !strcmp(sys, "pcports")) {
        const char *ext = strrchr(base, '.');
        char ep[PATH_LEN + 520], id[64];
        const char *epath = ep;
        if (ext && !strcasecmp(ext, ".eport")) epath = rom;
        else snprintf(ep, sizeof ep, "%s/%s.eport", ad_get, name);
        if (read_eport_id(epath, id, sizeof id)) {
            snprintf(p, pn, "%s/%s.png", ad_boxes, id);
            if (file_exists(p)) return 1;
        }
        if (!strcmp(sys, "ports")) {
            snprintf(p, pn, "%s/images/%s-image.png", ad_builtin, name);
            if (file_exists(p)) return 1;
        }
    }
    int found = 0;
    if (pic[0]) {
        snprintf(p, pn, "%s", pic);
        found = file_exists(p);
    }
    if (!found) {
        snprintf(p, pn, "%s/%s/%s.png", G.art_dir, sys, name);
        found = file_exists(p);
    }
    if (!found) {           /* Steam's and Heroic's covers are JPEGs */
        snprintf(p, pn, "%s/%s/%s.jpg", G.art_dir, sys, name);
        found = file_exists(p);
    }
    if (!found) {
        /* art scraped by Knulli/Batocera/EmulationStation, next to the game */
        static const char *suffix[] = {"-image.png", "-thumb.png", "-boxart.png", ".png", "-image.jpg", "-thumb.jpg"};
        char dir[PATH_LEN];
        snprintf(dir, sizeof dir, "%.*s", (int)(base - rom), rom);    /* keeps the trailing / */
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
                snprintf(p, pn, "%simages/%s%s", dir, name, suffix[i]);
                found = file_exists(p);
            }
        }
    }
    return found;
}

/* the picture the media index has for a game, "" when none */
static const char *art_media(const char *sys, const char *rom) {
    MEnt *m = media_get(find_system(sys), rom);
    return !m ? "" : m->f[MF_IMAGE] ? m->f[MF_IMAGE] : m->f[MF_THUMB] ? m->f[MF_THUMB] : "";
}
static int art_find(const char *sys, const char *rom, char *p, size_t pn) {
    art_dirs();
    return art_find_files(sys, rom, art_media(sys, rom), p, pn);
}

#include "picload.h"             /* pictures loaded beside the drawing */

/* the picture beside a list, or on a game's page. It loads beside the drawing:
   until it is there the last one stays (for 0.4 s at most) */
static int art_job;                      /* asked for, not here yet */
static char art_want[PATH_LEN];
static void art_unwant(void) {
    pic_cancel(art_job);
    art_job = 0;
    art_want[0] = 0;
}
static SDL_Texture *art_for(const char *sys, const char *rom) {
    if (!strcmp(G.art_for, rom)) return G.art;
    /* while a direction is held and the list flies by, the card isn't asked
       for each game's picture: the last one stays until it pauses (150 ms) */
    static char want[PATH_LEN];
    static Uint32 want_at, asked_at;
    if (G.held && is_dir(G.held)) {
        if (strcmp(want, rom)) { snprintf(want, sizeof want, "%s", rom); want_at = SDL_GetTicks(); }
        if (SDL_GetTicks() - want_at < 150) return G.art;
    }
    SDL_Surface *sf = NULL;
    if (pic_start()) {
        if (strcmp(art_want, rom)) {
            art_unwant();
            snprintf(art_want, sizeof art_want, "%s", rom);
            asked_at = SDL_GetTicks();
        }
        int r = pic_take(art_job, 0, 1, &sf);
        if (r < 0) art_job = pic_ask(sys, rom, art_media(sys, rom), 0);
        if (r <= 0) return SDL_GetTicks() - asked_at < 400 ? G.art : NULL;
        art_job = 0;
    } else {
        char p[PATH_LEN + 600];
        if (art_find(sys, rom, p, sizeof p)) sf = load_art_cached(p);
    }
    art_clear();
    snprintf(G.art_for, sizeof G.art_for, "%s", rom);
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

/* the progress file of the last (or current) download */
static const char *scrape_file(void) {
    return G.scrape_kind == 2 ? RP("/tmp/ember-bezels.status") : G.scrape_kind ? RP("/tmp/ember-ss.status") : RP("/tmp/ember-scrape.status");
}

/* kind 0: box art (libretro-thumbnails, no account); 1: ScreenScraper's full
   game info (descriptions, screenshots, logos, videos...) with ember-ss */
static void scrape_start_kind(int kind) {
    if (G.scrape_pid > 0) { toast("A download is already running"); return; }
#ifndef EMBER_DESKTOP
    if (!wifi_online_now()) { toast("Connect to Wi-Fi first"); return; }
#endif
    char *ss[] = {"ember-ss", "scrape", NULL}, *art[] = {"ember-scrape", NULL}, *bz[] = {"ember-scrape", "bezels", NULL};
    pf_pid pid = pf_spawn(kind == 2 ? bz : kind ? ss : art, PF_QUIET);
    if (pid > 0) {
        G.scrape_kind = kind;
        unlink(scrape_file());                       /* not the last run's "done" */
        G.scrape_pid = pid;
        if (kind == 2) toast("Downloading bezels from The Bezel Project for your games. You can keep using Ember meanwhile");
        else toast(kind ? "Downloading game info from ScreenScraper. You can keep using Ember meanwhile"
                   : "Downloading box art. It takes a few minutes: you can keep using Ember meanwhile");
    }
}

/* ember-scrape's progress: "listing N" (finding your games), "running
   done/total found new name" (asking for each game's box), "players ..."
   (how many can play each game), "done total/total found new" */
static const char *ss_reason(const char *r) {
    if (!strncmp(r, "nodev", 5)) return "This build has no ScreenScraper access yet";
    if (!strncmp(r, "devlogin", 8)) return "ScreenScraper refused Ember's developer ID";
    if (!strncmp(r, "login", 5)) return "Wrong ScreenScraper username or password";
    if (!strncmp(r, "closed", 6)) return "ScreenScraper is closed or busy. A free account helps";
    if (!strncmp(r, "blacklisted", 11)) return "ScreenScraper has blocked this version of Ember";
    if (!strncmp(r, "quota", 5)) return "Today's ScreenScraper limit reached. Carry on tomorrow";
    if (!strncmp(r, "notfoundquota", 13)) return "Too many unknown games today. Carry on tomorrow";
    if (!strncmp(r, "network", 7)) return "Can't reach ScreenScraper";
    if (!strncmp(r, "nosystems", 9)) return "No games to look up";
    return "ScreenScraper stopped";
}

static void scrape_status(char *out, size_t n) {
    char line[400] = "";
    FILE *f = fopen(scrape_file(), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    int a = 0, b = 0, found = 0, fresh = 0;
    if (G.scrape_pid > 0) {
        if (sscanf(line, "running %d/%d %d %d", &a, &b, &found, &fresh) >= 3 && b > 0)
            snprintf(out, n, "%d%%  \xC2\xB7  %d of %d  \xC2\xB7  %d %s", a * 100 / b, a, b, fresh, tr("new"));
        else if (sscanf(line, "listing %d", &a) == 1) snprintf(out, n, "%s %d", tr("Finding your games..."), a);
        else if (!strncmp(line, "players", 7)) snprintf(out, n, "%s", tr("Player counts..."));
        else if (!strncmp(line, "media", 5)) snprintf(out, n, "%s", tr("Adding it to your library..."));
        else snprintf(out, n, "%s", tr("Starting..."));
    } else if (!strncmp(line, "error ", 6)) snprintf(out, n, "%s", tr(ss_reason(line + 6)));
    else if (!strncmp(line, "stop ", 5)) {
        char why[32] = "";
        sscanf(line + 5, "%31s %d/%d %d %d", why, &a, &b, &found, &fresh);
        snprintf(out, n, "%s", tr(ss_reason(why)));
    } else if (sscanf(line, "done %d/%d %d %d", &a, &b, &found, &fresh) >= 3)
        snprintf(out, n, "%d / %d %s  \xC2\xB7  %s", found, b, tr(G.scrape_kind == 2 ? "have bezels" : G.scrape_kind ? "found" : "have art"), tr("A again"));
    else snprintf(out, n, "%s", tr("Download"));
}

/* the game being looked up right now ("" when none), for the line under
   Settings > Library */
static void scrape_current(char *out, size_t n) {
    out[0] = 0;
    if (G.scrape_pid <= 0) return;
    char line[400] = "";
    FILE *f = fopen(scrape_file(), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    if (strncmp(line, "running ", 8)) return;
    char *p = line + 8;
    for (int k = 0; k < 4 && p; k++) { p = strchr(p, ' '); if (p) p++; }   /* past the numbers */
    if (p && *p) snprintf(out, n, "%s", p);
}

static void scrape_reap(void) {
    if (pf_done(G.scrape_pid, NULL)) {
        G.scrape_pid = 0;
        art_clear();
        char line[200] = "";
        FILE *f = fopen(scrape_file(), "r");
        if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
        line[strcspn(line, "\n")] = 0;
        int a = 0, b = 0, found = 0, fresh = 0;
        char msg[200];
        if (G.scrape_kind == 2) {
            if (sscanf(line, "done %d/%d %d %d", &a, &b, &found, &fresh) == 4)
                snprintf(msg, sizeof msg, "%s: %d %s. %d %s", tr("Bezels"), fresh, tr("new pictures"), b - found, tr("games use their console's"));
            else snprintf(msg, sizeof msg, "%s", tr("Bezels updated"));
            toast(msg);
        } else if (G.scrape_kind) {
            char why[32] = "";
            if (!strncmp(line, "error ", 6)) snprintf(msg, sizeof msg, "%s", tr(ss_reason(line + 6)));
            else if (sscanf(line, "stop %31s %d/%d %d %d", why, &a, &b, &found, &fresh) == 5)
                snprintf(msg, sizeof msg, "%s. %d %s", tr(ss_reason(why)), found, tr("games got new info"));
            else if (sscanf(line, "done %d/%d %d %d", &a, &b, &found, &fresh) == 4)
                snprintf(msg, sizeof msg, "ScreenScraper: %d %s %d. %d %s", found, tr("found of"), b, b - found, tr("unknown to them"));
            else snprintf(msg, sizeof msg, "%s", tr("Game info updated"));
            toast(msg);
        } else if (sscanf(line, "done %d/%d %d %d", &a, &b, &found, &fresh) == 4) {
            if (fresh) snprintf(msg, sizeof msg, "%s: %d %s. %d %s", tr("Box art"), fresh, tr("new pictures"), b - found, tr("games have none online"));
            else snprintf(msg, sizeof msg, "%s: %s. %d %s", tr("Box art"), tr("nothing new"), b - found, tr("games have none online"));
            toast(msg);
        } else toast("Box art updated");
    }
}

/* ---------- Settings > Library > Game info & art ----------
   The ScreenScraper account lives in DATA/ember/screenscraper.cfg (user=,
   password=, videos=normalized|full|off), read by ember-ss. Other lines
   (region=, lang=, manuals=, a developer ID of the user's own) are kept. */
static const char *SS_VIDEO_KEYS[3] = {"normalized", "full", "off"};
static const char *SS_VIDEO_NAMES[3] = {"Small (for this screen)", "Full size", "None"};

static int ss_manuals;          /* manuals=1: manuals and maps too (big files; manual.h shows them) */
static void ss_cfg_path(char *p, size_t n) { snprintf(p, n, "%s/ember/screenscraper.cfg", G.data_dir); }

static void ss_load(void) {
    char p[PATH_LEN], line[256];
    ss_cfg_path(p, sizeof p);
    G.ss_user[0] = G.ss_pass[0] = 0;
    G.ss_videos = 0;
    ss_manuals = 0;
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!strncmp(line, "user=", 5)) snprintf(G.ss_user, sizeof G.ss_user, "%s", line + 5);
        else if (!strncmp(line, "password=", 9)) snprintf(G.ss_pass, sizeof G.ss_pass, "%s", line + 9);
        else if (!strncmp(line, "videos=", 7)) {
            for (int i = 0; i < 3; i++) if (!strcmp(line + 7, SS_VIDEO_KEYS[i])) G.ss_videos = i;
        } else if (!strncmp(line, "manuals=", 8)) ss_manuals = line[8] == '1';
    }
    fclose(f);
}

static void ss_save(void) {
    char p[PATH_LEN], tmp[PATH_LEN + 8], dir[PATH_LEN], line[256];
    snprintf(dir, sizeof dir, "%s/ember", G.data_dir);
    pf_mkdir(G.data_dir);
    pf_mkdir(dir);
    ss_cfg_path(p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *in = fopen(p, "r"), *out = fopen(tmp, "w");
    if (!out) { if (in) fclose(in); return; }
#ifndef _WIN32
    fchmod(fileno(out), 0600);                  /* it holds a password */
#endif
    fprintf(out, "user=%s\npassword=%s\nvideos=%s\nmanuals=%d\n", G.ss_user, G.ss_pass, SS_VIDEO_KEYS[G.ss_videos % 3], ss_manuals);
    while (in && fgets(line, sizeof line, in))
        if (strncmp(line, "user=", 5) && strncmp(line, "password=", 9) && strncmp(line, "videos=", 7) && strncmp(line, "manuals=", 8)) fputs(line, out);
    if (in) fclose(in);
    if (fclose(out) == 0) rename(tmp, p);
}

enum { SS_FULL, SS_USER, SS_PASS, SS_VIDEOS, SS_MANUALS, SS_BOX, SS_COUNT };

/* this build carries Ember's ScreenScraper developer ID (tools/ss-devid.sh),
   or the user's settings file has one of their own */
static int ss_build_ready(void) {
    if (getenv("SCREENSCRAPER_DEVID") || getenv("EMBER_SS_DEVID")) return 1;
#ifdef EMBER_DESKTOP
    if (file_exists(dk_share("screenscraper-dev"))) return 1;
#endif
    if (file_exists("/etc/ember/screenscraper-dev")) return 1;
    char p[PATH_LEN], line[256];
    ss_cfg_path(p, sizeof p);
    FILE *f = fopen(p, "r");
    int ok = 0;
    while (f && fgets(line, sizeof line, f)) if (!strncmp(line, "devid=", 6) && line[6] > ' ') ok = 1;
    if (f) fclose(f);
    return ok;
}

/* rows shown: the box-art-only download only while there is no account
   (or no ScreenScraper access in this build) */
static int ss_rows(void) { return G.ss_user[0] && G.ss_pass[0] && ss_build_ready() ? SS_BOX : SS_COUNT; }

static void scrape_open(void) {
    ss_load();
    G.ss_sel = 0;
    G.screen = SCR_SCRAPE;
}

static void draw_scrape(void) {
    draw_header("Game info & art");
    /* the last row is the other download, for people without a ScreenScraper
       account (libretro box art). With an account it isn't needed: hidden */
    const char *names[SS_COUNT] = {"Download full game info", "ScreenScraper username", "ScreenScraper password", "Videos", "Manuals and maps", "Box art without an account"};
    int pitch = ss_rows() > 5 ? 48 : 54;      /* six rows: closer, so the notes below still fit */
    for (int i = 0; i < ss_rows(); i++) {
        int y = 62 + i * pitch, sel = i == G.ss_sel;
        fill_round(12, y, SCREEN_W - 24, pitch - 8, 12, sel ? C_ACCENT : C_PANEL);
        draw_text(G.f_med, tr(names[i]), 30, y + (pitch - 34) / 2, sel ? C_DARK : C_TEXT, 0, 0);
        char val[160] = "";
        if (i == SS_FULL) {
            if (G.scrape_kind == 1 || G.scrape_pid <= 0) {
                int keep = G.scrape_kind;
                G.scrape_kind = 1;
                scrape_status(val, sizeof val);
                if (G.scrape_pid <= 0) G.scrape_kind = keep;
            } else snprintf(val, sizeof val, "%s", tr(G.scrape_kind == 2 ? "Bezels are downloading" : "Box art is downloading"));
        }
        if (i == SS_BOX) {
            if (G.scrape_kind == 0 || G.scrape_pid <= 0) {
                int keep = G.scrape_kind;
                G.scrape_kind = 0;
                scrape_status(val, sizeof val);
                if (G.scrape_pid <= 0) G.scrape_kind = keep;
            } else snprintf(val, sizeof val, "%s", tr("Game info is downloading"));
        }
        if (i == SS_USER) snprintf(val, sizeof val, "%s", G.ss_user[0] ? G.ss_user : tr("Not set"));
        if (i == SS_PASS) snprintf(val, sizeof val, "%s", G.ss_pass[0] ? "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2" : tr("Not set"));
        if (i == SS_VIDEOS) snprintf(val, sizeof val, "< %s >", tr(SS_VIDEO_NAMES[G.ss_videos % 3]));
        if (i == SS_MANUALS) snprintf(val, sizeof val, "< %s >", tr(ss_manuals ? "On" : "Off"));
        draw_text_fit(val, SCREEN_W - 30, y + (pitch - 34) / 2, sel ? C_DARK : C_DIM, 2, 330);
    }
    int y = 62 + ss_rows() * pitch + 4;
    char acct[200];
    if (!ss_build_ready()) snprintf(acct, sizeof acct, "%s", tr("This build has no ScreenScraper access yet: only free box art works."));
    else if (G.ss_user[0] && G.ss_pass[0]) snprintf(acct, sizeof acct, "%s %s", tr("Using your ScreenScraper account:"), G.ss_user);
    else snprintf(acct, sizeof acct, "%s", tr("No ScreenScraper account yet: it works, with fewer downloads a day."));
    draw_text(G.f_small, acct, 30, y, C_ACCENT2, 0, SCREEN_W - 60);
    draw_text(G.f_small, tr("Descriptions, screenshots, logos and videos from ScreenScraper.fr."), 30, y + 24, C_DIM, 0, SCREEN_W - 60);
    draw_text(G.f_small, ss_rows() > SS_BOX ? tr("No account? \"Box art without an account\" gets just the box pictures.")
                                           : tr("Needs Wi-Fi. Pictures and info stay on the card."), 30, y + 48, C_DIM, 0, SCREEN_W - 60);
    const char *hint = G.ss_sel == SS_VIDEOS ? "LEFT/RIGHT  change     B  back"
                     : G.ss_sel == SS_MANUALS ? "Big files (a manual is often 5-30 MB). Hold M in a game to read it.     B  back"
                     : "A  select     B  back";
    char cur_hint[200];
    if ((G.ss_sel == SS_FULL || G.ss_sel == SS_BOX) && G.scrape_pid > 0) {
        char cur[160];
        scrape_current(cur, sizeof cur);
        if (cur[0]) { snprintf(cur_hint, sizeof cur_hint, "%s %s", tr("Looking up:"), cur); hint = cur_hint; }
    }
    draw_footer(hint);
}

static void kb_open(const char *ssid, enum KbFor what, const char *initial);
static void scrape_input(enum Action a) {
    int n = ss_rows();
    if (G.ss_sel >= n) G.ss_sel = n - 1;
    if (a == A_UP) G.ss_sel = (G.ss_sel + n - 1) % n;
    if (a == A_DOWN) G.ss_sel = (G.ss_sel + 1) % n;
    if (G.ss_sel == SS_VIDEOS && (a == A_LEFT || a == A_RIGHT || a == A_OK)) {
        G.ss_videos = (G.ss_videos + (a == A_LEFT ? 2 : 1)) % 3;
        ss_save();
    }
    if (G.ss_sel == SS_MANUALS && (a == A_LEFT || a == A_RIGHT || a == A_OK)) {
        ss_manuals = !ss_manuals;
        ss_save();
        if (ss_manuals) toast("Download full game info to get them");
    }
    if (a == A_OK && G.ss_sel == SS_FULL) scrape_start_kind(1);
    if (a == A_OK && G.ss_sel == SS_BOX) scrape_start_kind(0);
    if (a == A_OK && G.ss_sel == SS_USER) kb_open("ScreenScraper username", KB_SS_USER, G.ss_user);
    if (a == A_OK && G.ss_sel == SS_PASS) kb_open("ScreenScraper password", KB_SS_PASS, NULL);
    if (a == A_BACK) G.screen = SCR_SETTINGS;
}

/* ---------- PortMaster (ports: decomp games and other PC-style games) ---------- */
static void refresh_systems(void);
static void pm_start(void) {
    if (G.pm_pid > 0) return;
    if (!wifi_online_now()) { toast("Connect to Wi-Fi first"); return; }
    char *argv[] = {"ember-portmaster", "install", NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid > 0) { G.pm_pid = pid; unlink(RP("/tmp/ember-portmaster.status")); toast("Downloading PortMaster"); }
}

static void pm_status(char *out, size_t n) {
    char line[128] = "", p[PATH_LEN + 40];
    FILE *f = fopen(RP("/tmp/ember-portmaster.status"), "r");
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
    if (pf_done(G.pm_pid, NULL)) {
        G.pm_pid = 0;
        char st[96];
        pm_status(st, sizeof st);
        if (!strncmp(st, "Failed", 6)) toast("PortMaster download failed");
        else { toast("PortMaster is ready under Ports"); refresh_systems(); }
    }
}

#include "ports.h"      /* the Ports library: decomp/recomp ports through PortMaster */
#include "get.h"        /* Get themes & games (ember-get) */

/* ---------- system update (ember-update; files arrive from `make push`) ---------- */
static void os_version(char *out, size_t n) {
#ifdef EMBER_DESKTOP
    snprintf(out, n, "%s", EMBER_VERSION);
    return;
#endif
    snprintf(out, n, "unknown");
    FILE *f = fopen("/etc/emberos-version", "r");
    if (f) { if (fgets(out, (int)n, f)) out[strcspn(out, "\n")] = 0; fclose(f); }
}

static void update_run(const char *what) {
    if (G.update_pid > 0) return;
    char *argv[] = {"ember-update", (char *)what, NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid > 0) G.update_pid = pid;
}

/* online updates: what `ember-update check` found (/tmp/ember-update.online.txt) */
static struct { int read, newer, small, test; long long download; char version[48], name[96], err[120], notes[620], channel[12]; } uo;
static void uo_load(void);
static void draw_installing(void);
static int update_online_ok(void);
static void update_check(void);
static int upd_channel_test(void);
static void upd_channel_set(int test);
static void update_auto(void);
static int upd_autochecked;            /* this visit to the Update screen */
static void update_poll(void) {
    if (pf_done(G.update_pid, NULL)) G.update_pid = 0;
    if (G.screen != SCR_UPDATE || SDL_GetTicks() < G.upd_poll_at) return;
    /* online now (Wi-Fi answered after the screen opened): look once */
    if (!upd_autochecked && G.update_pid <= 0 && (!G.upd_state[0] || !strcmp(G.upd_state, "waiting")) && update_online_ok()) {
        upd_autochecked = 1;
        uo_load();
        if (!uo.read || uo.err[0]) update_check();
    }
    G.upd_poll_at = SDL_GetTicks() + 500;
    char line[96] = "";
    FILE *f = fopen(RP("/tmp/ember-update.status"), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    if (line[0]) snprintf(G.upd_state, sizeof G.upd_state, "%s", line);
    else if (file_exists(RP("/tmp/ember-update.received"))) {
        snprintf(G.upd_state, sizeof G.upd_state, "received");
        if (G.update_pid <= 0) update_run("prepare");       /* unpack + verify right away */
    } else snprintf(G.upd_state, sizeof G.upd_state, "waiting");
}

static void update_open(void) {
    char *argv[] = {"ember-update", "listen", NULL};
    run_quiet(argv);
    /* an update that arrived and was checked stays ready to install (leaving
       this screen and coming back used to forget it); ember-update listen
       clears anything else */
    char st[32] = "";
    FILE *sf = fopen(RP("/tmp/ember-update.status"), "r");
    if (sf) { if (!fgets(st, sizeof st, sf)) st[0] = 0; fclose(sf); }
    int keep = !strncmp(st, "ready", 5) || file_exists(RP("/tmp/ember-update.card"));
    if (!keep) unlink(RP("/tmp/ember-update.status"));
    G.upd_state[0] = 0;
    G.upd_poll_at = 0;
    G.screen = SCR_UPDATE;
    upd_autochecked = keep;   /* update_poll looks online once */
}

static void update_close(void) {
    char *argv[] = {"ember-update", "unlisten", NULL};
    run_quiet(argv);
    G.screen = SCR_SETTINGS;
}


static void uo_load(void) {
    memset(&uo, 0, sizeof uo);
    FILE *f = fopen(RP("/tmp/ember-update.online.txt"), "r");
    if (!f) return;
    char l[700];
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\n")] = 0;
        char *v = strchr(l, '=');
        if (!v) continue;
        *v++ = 0;
        if (!strcmp(l, "newer")) uo.newer = !strcmp(v, "true");
        else if (!strcmp(l, "small")) uo.small = !strcmp(v, "true");
        else if (!strcmp(l, "test")) uo.test = !strcmp(v, "1");
        else if (!strcmp(l, "download")) uo.download = atoll(v);
        else if (!strcmp(l, "version")) snprintf(uo.version, sizeof uo.version, "%s", v);
        else if (!strcmp(l, "name")) snprintf(uo.name, sizeof uo.name, "%s", v);
        else if (!strcmp(l, "error")) snprintf(uo.err, sizeof uo.err, "%s", v);
        else if (!strcmp(l, "notes")) snprintf(uo.notes, sizeof uo.notes, "%s", v);
        else if (!strcmp(l, "channel")) snprintf(uo.channel, sizeof uo.channel, "%s", v);
    }
    fclose(f);
    uo.read = 1;
}

static int update_online_ok(void) { return !DESKTOP && !strcmp(G.wstate, "COMPLETED") && G.wip[0]; }

static void update_check(void) {
    if (G.update_pid > 0) return;
    unlink(RP("/tmp/ember-update.online.txt"));
    uo.read = 0;
    update_run("check");
}

/* Settings > System > Update channel */
static int upd_channel_test(void) {
    char p[PATH_LEN], v[16] = "";
    snprintf(p, sizeof p, "%s/update_channel", G.data_dir);
    FILE *f = fopen(p, "r");
    if (f) { if (!fgets(v, sizeof v, f)) v[0] = 0; fclose(f); }
    return !strncmp(v, "test", 4);
}

static void upd_channel_set(int test) {
    char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/update_channel", G.data_dir);
    FILE *f = fopen(p, "w");
    if (f) { fprintf(f, "%s\n", test ? "test" : "stable"); fclose(f); }
    unlink(RP("/tmp/ember-update.online.txt"));
    unlink(RP("/tmp/ember-update.online"));
    toast(test ? "Test channel: you get test builds before everyone else" : "Stable channel");
}

static void fmt_mb(long long b, char *out, size_t n) {
    if (b >= 1000000000LL) snprintf(out, n, "%.1f GB", b / 1e9);
    else if (b >= 10000000LL) snprintf(out, n, "%.0f MB", b / 1e6);
    else snprintf(out, n, "%.1f MB", b / 1e6);
}

static void upd_bar(int y, int pct) {
    int w = SCREEN_W - 84;
    fill_round(42, y, w, 10, 5, C_BG);
    if (pct >= 0) { if (pct > 0) fill_round(42, y, w * (pct > 100 ? 100 : pct) / 100, 10, 5, C_ACCENT); return; }
    int p = (SDL_GetTicks() / 8) % (w + 120), bx = 42 + p - 120, bw = 120;     /* busy, no percent */
    if (bx < 42) { bw -= 42 - bx; bx = 42; }
    if (bx + bw > 42 + w) bw = 42 + w - bx;
    if (bw > 0) fill_round(bx, y, bw, 10, 5, C_ACCENT);
}

static void draw_update(void) {
    draw_header("Update Ember OS");
    char ver[64];
    os_version(ver, sizeof ver);
    char line[200];
    snprintf(line, sizeof line, "%s: Ember OS %s", tr("Installed"), ver);
    draw_text(G.f_med, line, 30, 66, C_TEXT, 0, SCREEN_W - 60);
    fill_round(12, 108, SCREEN_W - 24, 260, 14, C_PANEL);
    const char *st = G.upd_state;
    int y = 128;
    const char *foot = "B  back";
    if (!strcmp(st, "waiting") || !st[0]) {
        if (!uo.read && G.update_pid <= 0) uo_load();
        if (!update_online_ok()) {
            draw_text(G.f_med, "Connect to Wi-Fi first", 30, y, C_ACCENT2, 0, 0);
            draw_text(G.f_small, "Settings > Wi-Fi, then come back here.", 30, y + 36, C_DIM, 0, 0);
            wrap_center = 0;
            draw_wrapped(G.f_small, tr("No Wi-Fi? Download the .img.xz file for your handheld on a computer, connect the handheld with Settings > Network > Use the card on a computer, and copy the file into the update folder."),
                         30, y + 90, SCREEN_W - 60, 26, 0, 5, C_DIM);
        } else if (G.update_pid > 0 && !uo.read) {
            draw_text(G.f_med, "Checking for updates...", 30, y, C_ACCENT2, 0, 0);
            upd_bar(y + 50, -1);
        } else if (uo.err[0]) {
            draw_text(G.f_med, "Couldn't check for updates", 30, y, C_ACCENT2, 0, 0);
            draw_text(G.f_small, uo.err, 30, y + 40, C_DIM, 0, SCREEN_W - 60);
            foot = "Y  check again     B  back";
        } else if (uo.read && uo.newer) {
            snprintf(line, sizeof line, "%s %s", tr("Available:"), uo.name[0] ? uo.name : uo.version);
            draw_text(G.f_med, line, 30, y, C_ACCENT2, 0, SCREEN_W - 60);
            char mb[32];
            fmt_mb(uo.download, mb, sizeof mb);
            snprintf(line, sizeof line, uo.small ? tr("Small update: %s to download (only what changed)") : tr("%s to download"), mb);
            draw_text(G.f_small, line, 30, y + 38, C_TEXT, 0, SCREEN_W - 60);
            if (uo.test) draw_text(G.f_small, "Test build: may have rough edges", 30, y + 64, C_DIM, 0, 0);
            wrap_center = 0;
            if (uo.notes[0]) draw_wrapped(G.f_small, uo.notes, 30, y + (uo.test ? 96 : 70), SCREEN_W - 60, 24, 0, uo.test ? 4 : 5, C_DIM);
            foot = "A  download     Y  check again     B  back";
        } else if (uo.read) {
            draw_text(G.f_med, "Ember OS is up to date", 30, y, C_ACCENT2, 0, 0);
            snprintf(line, sizeof line, "%s: %s", tr("Channel"), tr(upd_channel_test() ? "Test" : "Stable"));
            draw_text(G.f_small, line, 30, y + 40, C_DIM, 0, 0);
            foot = "Y  check again     B  back";
        } else {
            draw_text(G.f_med, "Look for a new version online", 30, y, C_ACCENT2, 0, 0);
            foot = "Y  check for updates     B  back";
        }
        /* the PC way still works on this screen */
        if (G.wip[0]) {
            snprintf(line, sizeof line, "%s make push (IP=%s)", tr("Or from your PC:"), G.wip);
            draw_text(G.f_small, line, 30, y + 214, C_DIM, 0, SCREEN_W - 60);
        }
    } else if (!strncmp(st, "download", 8)) {
        /* "download NAME SIZE": NAME.part grows in DATA/update */
        char name[64] = "";
        long long size = 0;
        sscanf(st + 8, " %63s %lld", name, &size);
        int pct = -1;
        if (size > 0) {
            char pp[PATH_LEN + 80];
            struct stat sb;
            snprintf(pp, sizeof pp, "%s/update/%s.part", G.data_dir, name);
            if (stat(pp, &sb) == 0) pct = (int)(sb.st_size * 100 / size);
            else pct = 0;
        }
        draw_text(G.f_med, "Downloading the update...", 30, y, C_ACCENT2, 0, 0);
        const char *what = !strcmp(name, "rootfs.delta") ? "Only what changed" : !strncmp(name, "rootfs", 6) ? "The system (the biggest part)" :
                           !strncmp(name, "boot", 4) ? "Boot files" : "Details";
        draw_text(G.f_small, what, 30, y + 40, C_DIM, 0, 0);
        upd_bar(y + 80, pct);
        if (pct >= 0) { snprintf(line, sizeof line, "%d%%", pct > 100 ? 100 : pct); draw_text(G.f_small, line, SCREEN_W - 42, y + 98, C_DIM, 2, 0); }
        draw_text(G.f_small, "You can keep using Ember. Keep Wi-Fi on.", 30, y + 130, C_DIM, 0, 0);
    } else if (!strncmp(st, "build", 5)) {
        draw_text(G.f_med, "Building the new system from yours...", 30, y, C_ACCENT2, 0, SCREEN_W - 60);
        draw_text(G.f_small, "Small update: this takes a minute or two.", 30, y + 40, C_DIM, 0, 0);
        upd_bar(y + 80, atoi(st + 5));
    } else if (!strncmp(st, "card", 4)) {
        draw_text(G.f_med, "Found an update on the card", 30, y, C_ACCENT2, 0, SCREEN_W - 60);
        draw_text(G.f_small, "Unpacking and checking it. You can keep using Ember.", 30, y + 40, C_DIM, 0, SCREEN_W - 60);
        upd_bar(y + 80, atoi(st + 4));
    } else if (!strcmp(st, "received") || !strncmp(st, "unpack", 6) || !strcmp(st, "check")) {
        draw_text(G.f_med, "Update received - checking it...", 30, y, C_ACCENT2, 0, 0);
        const char *what = !strcmp(st, "unpack 1") ? "Unpacking boot files" : !strcmp(st, "unpack 2") ? "Unpacking the system (about a minute)" :
                           !strcmp(st, "check") ? "Verifying checksums" : "Starting";
        draw_text(G.f_small, what, 30, y + 40, C_DIM, 0, 0);
        upd_bar(y + 80, -1);
    } else if (!strncmp(st, "ready", 5)) {
        snprintf(line, sizeof line, "Ember OS %s is ready to install", st + 6);
        draw_text(G.f_med, line, 30, y, C_ACCENT2, 0, SCREEN_W - 60);
        draw_text(G.f_small, "Games, saves, settings and Wi-Fi/Bluetooth pairings are kept.", 30, y + 40, C_DIM, 0, SCREEN_W - 60);
        draw_text(G.f_small, "Takes about a minute and restarts. Don't turn the device off.", 30, y + 66, C_DIM, 0, SCREEN_W - 60);
        fill_round(30, y + 120, 260, 50, 12, C_ACCENT);
        draw_text(G.f_med, "A  Install now", 160, y + 132, C_DARK, 1, 0);
        foot = "A  install     B  back";
    } else if (!strncmp(st, "error", 5)) {
        draw_text(G.f_med, "The update couldn't be used", 30, y, (Col){255, 110, 110, 255}, 0, 0);
        wrap_center = 0;
        draw_wrapped(G.f_small, st + 6, 30, y + 40, SCREEN_W - 60, 26, 0, 2, C_DIM);
        draw_text(G.f_small, "Press Y to check again, or send it from your PC with make push.", 30, y + 98, C_DIM, 0, SCREEN_W - 60);
        foot = "Y  check again     B  back";
    }
    draw_footer(foot);
}

static void update_input(enum Action a) {
    const char *st = G.upd_state;
    if (a == A_OK && !strncmp(st, "ready", 5)) {
        draw_installing();
        char *argv[] = {"ember-update", "install", NULL};
        run_quiet(argv);                /* only returns if it could not start */
        G.upd_poll_at = 0;
        return;
    }
    int idle = !strcmp(st, "waiting") || !st[0] || !strncmp(st, "error", 5);
    if (a == A_OK && idle && uo.read && uo.newer && G.update_pid <= 0) {
        unlink(RP("/tmp/ember-update.status"));
        update_run("fetch");
        snprintf(G.upd_state, sizeof G.upd_state, "download manifest 0");
        G.upd_poll_at = SDL_GetTicks() + 800;
    }
    if (a == A_Y && idle && update_online_ok()) {
        unlink(RP("/tmp/ember-update.status"));
        G.upd_state[0] = 0;
        update_check();
    }
    if (a == A_BACK) update_close();
}

/* once a day when online: a toast when there's a new version (once per version) */
static void update_auto(void) {
    static Uint32 next;
    static int waiting;
    if (DESKTOP || SDL_GetTicks() < next || G.screen == SCR_UPDATE) return;
    next = SDL_GetTicks() + 60000;
    if (waiting) {
        if (G.update_pid > 0) return;
        waiting = 0;
        uo_load();
        char p[PATH_LEN], told[64] = "";
        snprintf(p, sizeof p, "%s/ember/update_told", G.data_dir);
        FILE *f = fopen(p, "r");
        if (f) { if (!fgets(told, sizeof told, f)) told[0] = 0; fclose(f); }
        told[strcspn(told, "\n")] = 0;
        if (uo.newer && uo.version[0] && strcmp(told, uo.version)) {
            toast("A new Ember OS is ready: Settings > System > Update");
            G.toast_until = SDL_GetTicks() + 6000;
            if ((f = fopen(p, "w"))) { fprintf(f, "%s\n", uo.version); fclose(f); }
        }
        return;
    }
    if (!update_online_ok() || G.update_pid > 0) return;
    char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/ember/update_checked", G.data_dir);
    struct stat sb;
    if (stat(p, &sb) == 0 && time(NULL) - sb.st_mtime < 20 * 3600) return;
    FILE *f = fopen(p, "w");
    if (f) fclose(f);
    update_check();
    waiting = 1;
}

static void draw_installing(void) {
    SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(G.ren);
    draw_text(G.f_med, "Installing update...", SCREEN_W / 2, 190, C_ACCENT, 1, 0);
    draw_text(G.f_small, "Don't turn the device off. It restarts by itself.", SCREEN_W / 2, 236, C_DIM, 1, 0);
    ren_present();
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
    unsigned long long free_b, total_b;
    if (!pf_disk_space(path, &free_b, &total_b)) return 0;
    char fr[32], tot[32];
    fmt_bytes(free_b, fr, sizeof fr);
    fmt_bytes(total_b, tot, sizeof tot);
    snprintf(out, n, "%s free of %s", fr, tot);
    return 1;
}

static void draw_about(void) {
    draw_header(DESKTOP ? "About Ember" : "About this device");
    char k[24][32], v[24][128];
    int n = 0;
#define ROW(key, ...) do { snprintf(k[n], sizeof k[n], "%s", key); snprintf(v[n], sizeof v[n], __VA_ARGS__); n++; } while (0)
    char ver[64], buf[128], buf2[128], p[256];
    os_version(ver, sizeof ver);
    if (!DESKTOP) {
        char model[96] = "";
        read_line("/proc/device-tree/model", model, sizeof model);
        ROW("Device", "%s", model[0] ? model : "Anbernic RG34XX");
    }
    ROW("System", OS_NAME " %s", ver);
#ifdef EMBER_DESKTOP
    {
        char rap[PATH_LEN];
        ROW("RetroArch", "%s", !dk_find_retroarch(rap, sizeof rap) ? "not found" : dk_bundled ? "built in" : dk_flatpak ? "Flatpak" : rap);
        ROW("Games folder", "%s", G.roms_dir);
    }
#else

    const char *bat = "/sys/class/power_supply/battery";
    snprintf(p, sizeof p, "%s/capacity", bat);
    int cap = read_int_file(p, -1);
    if (cap >= 0) {
        snprintf(p, sizeof p, "%s/status", bat);
        read_line(p, buf, sizeof buf);
        int lim = pref_int("charge_limit", 100);
        if (!strcmp(buf, "Not charging") && battery_plugged() && (pref_int("charge_bypass", 0) == 1 || read_int_file(RP("/run/ember-bypass"), 0) == 1))
            snprintf(buf, sizeof buf, "Running from charger");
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
    ROW("When plugged in", "%s", PLUGGED_NAMES[pref_int("charge_bypass", 0) % 3]);
#endif
    ROW("Support Ember OS", "%s", SUPPORT_URL);
    if (pref_int("save_sync", 0)) {
        char st[160] = "";
        FILE *pp = popen("ember-sync status 2>/dev/null", "r");
        if (pp) { if (!fgets(st, sizeof st, pp)) st[0] = 0; pclose(pp); }
        char id[80] = "", pw[40] = "";
        if (sscanf(st, "running %79s %39s", id, pw) >= 1) {
            ROW("Save sync page", "http://%s:8384", G.wip[0] ? G.wip : "<this device>");
            ROW("Save sync login", "emberos / %s", pw[0] ? pw : "?");
            ROW("Save sync device ID", "%.*s...", 23, id);
        } else ROW("Save sync", "starting...");
    }

    if (storage_line(G.roms_dir, buf, sizeof buf)) ROW(DESKTOP ? "Games folder disk" : "Games card (ROMS)", "%s", buf);
    for (int r = 0; r < G.nroots; r++) {
#ifdef EMBER_DESKTOP
        if (r < dk_nlibs) { ROW(dk_libs[r].name, "%s", dk_libs[r].roms); continue; }
#endif
        ROW("Second SD card", "%s", root_mounted(G.roots[r]) && storage_line(G.roots[r], buf, sizeof buf) ? buf : "none inserted");
    }
    if (storage_line("/", buf, sizeof buf)) ROW("System partition", "%s", buf);

    if (!DESKTOP) ROW("Wi-Fi", "%s", !strcmp(G.wstate, "COMPLETED") ? G.wssid : wifi_summary());
    if (G.wip[0]) ROW("IP address", "%s", G.wip);
    if (!DESKTOP) ROW("Bluetooth", "%s", G.bt_avail ? (G.bt_on ? "On" : "Off") : "Not available");

    int best = -1;
    glob_t g;
    if (glob("/sys/class/thermal/thermal_zone*/temp", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) { int t = read_int_file(g.gl_pathv[i], -1); if (t > best) best = t; }
        globfree(&g);
    }
    if (best > 0 && !DESKTOP) ROW("Temperature", "%.0f °C", best / 1000.0);
    snprintf(p, sizeof p, "/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq");
    int khz = read_int_file(p, -1);
    if (khz > 0) ROW("CPU speed", "%d MHz (%ld cores)", khz / 1000, sysconf(_SC_NPROCESSORS_ONLN));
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
        /* a value too long for the space beside its name (the version, the
           support link) is drawn smaller instead of being cut off */
        draw_text_fit(v[j], SCREEN_W - 28, y + 6, C_TEXT, 2, SCREEN_W - 28 - 270);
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
    if (!out[0]) snprintf(out, n, "%s", G.ra_user[0] ? G.ra_user : "Ember OS player");
}

#include "cloud.h"

enum { KB_LAYER, KB_SPACE, KB_DEL, KB_SHOW, KB_DONE, KB_NSPECIAL };
static const int KB_SPECIAL_W[KB_NSPECIAL] = {110, 220, 100, 100, 120};

/* key rectangle for (row, col); rows 0-3 are characters, row 4 the specials */
static SDL_Rect kb_rect(int row, int col) {
    int kw = 62, kh = 46, gap = 6, x0 = DESKTOP ? (SCREEN_W - 674) / 2 : 23, y0 = 160;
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
    G.kb_row = what == KB_NETIP || what == KB_STREAMIP ? 0 : 1; G.kb_col = 0; G.kb_layer = 0;
    G.kb_show = what == KB_RA_USER || what == KB_SS_USER || what == KB_NICK || what == KB_NETIP || what == KB_STREAMIP || what == KB_SEARCH || what == KB_COLL || what == KB_COLLREN || what == KB_PLAYER || what == KB_DEVNAME;
    G.screen = SCR_KEYBOARD;
    SDL_StartTextInput();      /* lets a USB/desktop keyboard type too */
}

static void open_collection(enum TileKind kind);
/* search one console (sys) or every console (-1) */
static void search_open(int sys) {
    G.search_sys = sys;
    G.search_ret = G.screen == SCR_KEYBOARD ? SCR_HOME : G.screen;
    char title[96];
    if (sys >= 0) snprintf(title, sizeof title, "Search %s", G.systems[sys].name);
    else snprintf(title, sizeof title, "Search every console");
    kb_open(title, KB_SEARCH, G.search_query);
}

static void kb_close(void) {
    memset(G.kb_text, 0, sizeof G.kb_text);
    SDL_StopTextInput();
    G.screen = G.kb_for == KB_WIFI ? SCR_WIFI : G.kb_for == KB_NICK || G.kb_for == KB_DEVNAME ? SCR_SETTINGS
             : G.kb_for == KB_NETIP ? SCR_JOIN : G.kb_for == KB_STREAMIP ? SCR_STREAM
             : G.kb_for == KB_SEARCH ? G.search_ret : G.kb_for == KB_COLL || G.kb_for == KB_COLLREN ? SCR_COLLS : G.kb_for == KB_PLAYER ? SCR_PROFILES : G.kb_for == KB_ALARM ? SCR_CLOCK : G.kb_for == KB_CAL ? SCR_CALENDAR
             : G.kb_for == KB_SS_USER || G.kb_for == KB_SS_PASS ? (G.wel_active ? SCR_WELCOME : SCR_SCRAPE) : SCR_CHEEVOS;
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

static void clk_label_done(const char *text);
static void cal_kb_done(const char *text);
static void colls_named(int rename, const char *name);
static void kb_done(void) {
    size_t len = strlen(G.kb_text);
    if (G.kb_for == KB_PLAYER) {
        char t[64];
        snprintf(t, sizeof t, "%s", G.kb_text);
        kb_close();
        prof_kb_done(t);
        return;
    }
    if (G.kb_for == KB_COLL || G.kb_for == KB_COLLREN) {
        char t[48];
        snprintf(t, sizeof t, "%s", G.kb_text);
        trim(t);
        int ren = G.kb_for == KB_COLLREN;
        kb_close();
        if (t[0]) colls_named(ren, t);
        return;
    }
    if (G.kb_for == KB_CAL) {
        char t[200];
        snprintf(t, sizeof t, "%s", G.kb_text);
        kb_close();
        cal_kb_done(t);
        return;
    }
    if (G.kb_for == KB_ALARM) {
        char t[64];
        snprintf(t, sizeof t, "%s", G.kb_text);
        kb_close();
        clk_label_done(t);
        return;
    }
#ifndef EMBER_DESKTOP
    if (G.kb_for == KB_DEVNAME) {
        char n[64];
        snprintf(n, sizeof n, "%s", G.kb_text);
        kb_close();
        devname_save(n);
        return;
    }
#endif
    if (G.kb_for == KB_NICK) {
        char n[64];
        snprintf(n, sizeof n, "%s", G.kb_text);
        trim(n);
        pref_set_str("ember/netplay_name", n);
        kb_close();
        toast(n[0] ? "Saved" : "Using the default name");
        return;
    }
    if (G.kb_for == KB_SEARCH) {
        char q[64];
        snprintf(q, sizeof q, "%s", G.kb_text);
        trim(q);
        kb_close();
        if (!q[0]) return;
        snprintf(G.search_query, sizeof G.search_query, "%s", q);
        open_collection(T_SEARCH);
        return;
    }
    if (G.kb_for == KB_STREAMIP) {
        char ip[64];
        snprintf(ip, sizeof ip, "%s", G.kb_text);
        trim(ip);
        pref_set_str("ember/stream_host", ip);
        kb_close();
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
    if (G.kb_for == KB_SS_USER || G.kb_for == KB_SS_PASS) {
        if (!len) { toast("Type something first"); return; }
        snprintf(G.kb_for == KB_SS_USER ? G.ss_user : G.ss_pass, sizeof G.ss_user, "%s", G.kb_text);
        ss_save();
        kb_close();
        toast("Saved");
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
    if (!len) draw_text(G.f_med, G.kb_for == KB_RA_USER || G.kb_for == KB_SS_USER ? "Enter username" : G.kb_for == KB_NICK ? "Your name in netplay" : G.kb_for == KB_DEVNAME ? "e.g. Wilsons-RG34XX"
                                 : G.kb_for == KB_NETIP ? "Host's address, e.g. 192.168.1.20"
                                 : G.kb_for == KB_STREAMIP ? "Your PC's address, e.g. 192.168.1.20"
                                 : G.kb_for == KB_SEARCH ? "Part of a game's name"
                                 : G.kb_for == KB_COLL || G.kb_for == KB_COLLREN ? "Collection name, e.g. Couch co-op" : "Enter password", 40, 75, C_DIM, 0, 0);
    if ((SDL_GetTicks() / 500) % 2) fill(40 + tw + 2, 74, 2, 28, C_ACCENT);
    char count[16];
    snprintf(count, sizeof count, "%zu", len);
    draw_text(G.f_small, count, SCREEN_W - 40, 80, C_DIM, 2, 0);
    if (G.kb_for == KB_WIFI) draw_text(G.f_small, "8-63 characters", 30, 124, C_DIM, 0, 0);

    const char *layer_lbl[3] = {"ABC", "#+=", "abc"};
    const char *spec[KB_NSPECIAL] = {layer_lbl[G.kb_layer], "Space", "Del", G.kb_show ? "Hide" : "Show",
                                     G.kb_for == KB_WIFI || G.kb_for == KB_NETIP ? "Connect" : G.kb_for == KB_SEARCH ? "Search" : "Save"};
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
    if (pad_kind_now() == 5) draw_footer("Type, then press Enter     Esc  cancel");
    else draw_footer(G.kb_for == KB_WIFI ? "A  type   B  delete/back   X  shift   Y  space   START  connect   SELECT  cancel"
                                    : G.kb_for == KB_SEARCH ? "A  type   B  delete/back   X  shift   Y  space   START  search   SELECT  cancel"
                                    : "A  type   B  delete/back   X  shift   Y  space   START  save   SELECT  cancel");
}

/* Screen filters (RetroArch GLSL shaders, retroarch-shaders package) */
static const struct { const char *name, *shader; } FILTERS[] = {
    {"Off", ""}, {"Sharp pixels", "interpolation/sharp-bilinear-simple.glslp"},
    {"LCD grid", "handheld/zfast-lcd.glslp"}, {"CRT", "crt/zfast-crt.glslp"},
    {"Scanlines", "scanlines/scanline.glslp"}, {"Game Boy green", "handheld/gameboy.glslp"},
};
#define NFILTERS ((int)(sizeof FILTERS / sizeof FILTERS[0]))
static const char *BOOTLOGO_NAMES[3] = {"Theme", "Your picture", "Off"};

/* Night light: warmer, less blue colours, easier on the eyes in the dark.
   The display hardware has no colour control the kernel offers, so Ember's
   own screens get a multiply tint on every frame, and RetroArch games get the
   same tint as a last shader pass (after any screen filter). Ports and the
   newer consoles' own emulators aren't tinted. */
static const char *NIGHT_NAMES[3] = {"< Off >", "< On >", "< 8 PM to 7 AM >"};
static const char *WARMTH_NAMES[3] = {"< Soft >", "< Warm >", "< Warmest >"};
static const float NIGHT_GB[3][2] = {{0.90f, 0.76f}, {0.80f, 0.58f}, {0.70f, 0.42f}};   /* green, blue kept */

static int night_on(void) {
    int m = pref_int("ember/night", 0) % 3;
    if (m != 2) return m == 1;
    time_t t = time(NULL);
    struct tm lt;
    localtime_r(&t, &lt);
    return lt.tm_hour >= 20 || lt.tm_hour < 7;
}

static void night_tint(void) {
    if (!night_on()) return;
    const float *gb = NIGHT_GB[pref_int("ember/night_warmth", 1) % 3];
    SDL_BlendMode bm;
    SDL_GetRenderDrawBlendMode(G.ren, &bm);
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_MOD);            /* screen x colour */
    SDL_SetRenderDrawColor(G.ren, 255, (Uint8)(gb[0] * 255), (Uint8)(gb[1] * 255), 255);
    SDL_RenderFillRect(G.ren, NULL);
    SDL_SetRenderDrawBlendMode(G.ren, bm);
}

/* Colour filter (Settings > Display), like muOS's colour tools: for colour
   blindness, the game's colours shifted so the ones a person confuses come
   apart (Daltonize: Machado 2009 simulation, Fidaner's error shift), or grey,
   or livelier. Games only: Ember's own screens can pick a theme. One 3x3
   matrix per mode, rows for red, green, blue. */
static const char *COLOR_NAMES[6] = {"< Normal >", "< Red-weak (protan) >", "< Green-weak (deutan) >", "< Blue-weak (tritan) >", "< Greyscale >", "< Vivid >"};
#define NCOLOR 6
static const float COLOR_M[NCOLOR][9] = {
    {1, 0, 0, 0, 1, 0, 0, 0, 1},
    {1.000f, 0.000f, 0.000f, 0.479f, 0.477f, 0.044f, 0.597f, -0.689f, 1.091f},
    {1.437f, -0.631f, 0.195f, 0.000f, 1.000f, 0.000f, -0.184f, 0.186f, 0.998f},
    {0.741f, -0.407f, 0.666f, 0.075f, 0.585f, 0.340f, 0.000f, 0.000f, 1.000f},
    {0.299f, 0.587f, 0.114f, 0.299f, 0.587f, 0.114f, 0.299f, 0.587f, 0.114f},
    {1.245f, -0.205f, -0.040f, -0.105f, 1.145f, -0.040f, -0.105f, -0.205f, 1.310f},
};
/* Settings > Battery & charging > Battery in games (ember-hwd shows it) */
static const char *BATOSD_NAMES[3] = {"< Off >", "< Each 10% drop >", "< At start and each 10% >"};
/* Settings > Sound > Sound channels (ember-volume keeps it, for ALSA) */
static const char *CHANNEL_NAMES[3] = {"< Stereo >", "< Left and right swapped >", "< Mono >"};
/* Settings > Sound > Menu sounds (uisound.h) */
static const char *NAVSND_NAMES[3] = {"< Off >", "< Quiet >", "< Normal >"};
static void navsnd_play(int k);
static int channels_mode(void) {
    char p[PATH_LEN + 32], s[16] = "";
    snprintf(p, sizeof p, "%s/audio_channels", G.data_dir);
    FILE *f = fopen(p, "r");
    if (f) { if (!fgets(s, sizeof s, f)) s[0] = 0; fclose(f); }
    return !strncmp(s, "swap", 4) ? 1 : !strncmp(s, "mono", 4) ? 2 : 0;
}
static int color_mode(void) { int m = pref_int("ember/color", 0); return m > 0 && m < NCOLOR ? m : 0; }
/* a last pass for games: the colour filter, then the night light */
static int game_tint_on(void) { return night_on() || color_mode(); }

/* the games' half: a GLSL pass, colour = matrix x colour (the colour filter's
   matrix with the night light's green and blue kept, when it is on) */
static int night_shader(char *out, size_t n) {
    const float *gb = NIGHT_GB[pref_int("ember/night_warmth", 1) % 3];
    float m[9];
    memcpy(m, COLOR_M[color_mode()], sizeof m);
    if (night_on()) for (int c = 0; c < 3; c++) { m[3 + c] *= gb[0]; m[6 + c] *= gb[1]; }
    snprintf(out, n, "%s", RP("/tmp/ember-night.glsl"));
    FILE *f = fopen(out, "w");
    if (!f) return 0;
    fprintf(f,
        "#if defined(VERTEX)\n"
        "#if __VERSION__ >= 130\n#define COMPAT_VARYING out\n#define COMPAT_ATTRIBUTE in\n"
        "#else\n#define COMPAT_VARYING varying\n#define COMPAT_ATTRIBUTE attribute\n#endif\n"
        "COMPAT_ATTRIBUTE vec4 VertexCoord;\nCOMPAT_ATTRIBUTE vec4 TexCoord;\nCOMPAT_VARYING vec4 TEX0;\n"
        "uniform mat4 MVPMatrix;\n"
        "void main() { gl_Position = MVPMatrix * VertexCoord; TEX0.xy = TexCoord.xy; }\n"
        "#elif defined(FRAGMENT)\n"
        "#ifdef GL_ES\nprecision mediump float;\n#endif\n"
        "#if __VERSION__ >= 130\n#define COMPAT_VARYING in\n#define COMPAT_TEXTURE texture\nout vec4 FragColor;\n"
        "#else\n#define COMPAT_VARYING varying\n#define FragColor gl_FragColor\n#define COMPAT_TEXTURE texture2D\n#endif\n"
        "uniform sampler2D Texture;\nCOMPAT_VARYING vec4 TEX0;\n"
        "void main() { vec3 c = COMPAT_TEXTURE(Texture, TEX0.xy).rgb;\n"
        "  FragColor = vec4(clamp(vec3(dot(vec3(%.3f, %.3f, %.3f), c), dot(vec3(%.3f, %.3f, %.3f), c), dot(vec3(%.3f, %.3f, %.3f), c)), 0.0, 1.0), 1.0); }\n"
        "#endif\n", m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8]);
    fclose(f);
    return 1;
}

/* a preset: the screen filter's passes (paths made absolute), then the tint */
static int night_preset(const char *base, char *out, size_t n) {
    char glsl[PATH_LEN];
    if (!night_shader(glsl, sizeof glsl)) return 0;
    snprintf(out, n, "%s", RP("/tmp/ember-night.glslp"));
    FILE *o = fopen(out, "w");
    if (!o) return 0;
    int passes = 0, last_scaled = 0;
    FILE *b = base[0] ? fopen(base, "r") : NULL;
    if (b) {
        char dir[PATH_LEN];
        snprintf(dir, sizeof dir, "%s", base);
        char *sl = strrchr(dir, '/');
        if (sl) *sl = 0;
        char line[1024], lines[64][1024];
        int nl = 0;
        while (fgets(line, sizeof line, b) && nl < 64) snprintf(lines[nl++], sizeof lines[0], "%s", line);
        fclose(b);
        for (int i = 0; i < nl; i++)
            if (sscanf(lines[i], " shaders = \"%d\"", &passes) == 1 || sscanf(lines[i], " shaders = %d", &passes) == 1) break;
        for (int i = 0; i < nl; i++) {
            char key[128], val[900];
            int k;
            if (sscanf(lines[i], " %127[^= \t]", key) == 1 && !strcmp(key, "shaders")) continue;   /* written below */
            if ((sscanf(lines[i], " scale_type%d", &k) == 1 || sscanf(lines[i], " scale_type_x%d", &k) == 1) && k == passes - 1) last_scaled = 1;
            if (sscanf(lines[i], " %127[^= \t] = \"%899[^\"]\"", key, val) == 2 || sscanf(lines[i], " %127[^= \t] = %899[^ \t\r\n]", key, val) == 2) {
                char abs[PATH_LEN * 2];
                snprintf(abs, sizeof abs, "%s/%s", dir, val);
                if (val[0] != '/' && strchr(val, '.') && file_exists(abs)) { fprintf(o, "%s = \"%s\"\n", key, abs); continue; }
            }
            fputs(lines[i], o);
            if (!strchr(lines[i], '\n')) fputc('\n', o);
        }
    }
    if (passes > 0 && !last_scaled) fprintf(o, "scale_type%d = \"viewport\"\n", passes - 1);   /* it stays full size */
    fprintf(o, "shader%d = \"%s\"\n", passes, glsl);
    if (passes > 0) fprintf(o, "filter_linear%d = \"false\"\n", passes);
    fprintf(o, "shaders = \"%d\"\n", passes + 1);
    fclose(o);
    return 1;
}
static const char *PERF_NAMES[4] = {"Balanced", "Battery saver", "Maximum", "Auto"};
/* Auto's choice for a console on the H700 (perf_mode 3, no choice for the
   game): the cores that need every bit of the chip get Maximum even on
   battery, consoles an H700 plays at a fraction of its speed get Battery saver
   on battery (Balanced when plugged in: ember-hwd's mode 4), the rest Auto's
   usual Maximum plugged in, Balanced on battery (-1). */
static int perf_auto_for(const System *s) {
    static const char *HEAVY[] = {"mupen64plus_next", "parallel_n64", "desmume2015", "desmume", "melonds", "melondsds", "ppsspp", "flycast",
                                  "opera", "px68k", "puae", "dosbox_pure", "neocd", NULL};
    static const char *LIGHT = " gb gbc nes sms gg sg1000 atari2600 atari7800 lynx ngp ngpc wswan wswanc msx pcengine "
                               "pokemini gameandwatch supervision colecovision intellivision vectrex odyssey2 channelf atari5200 ";
    for (int i = 0; HEAVY[i]; i++) if (!strcmp(s->core, HEAVY[i])) return 2;
    /* (light by console: Genesis Plus GX plays the Master System and the Mega CD) */
    char id[48];
    snprintf(id, sizeof id, " %s ", s->id);
    return strstr(LIGHT, id) ? 4 : -1;
}
static const char *perf_auto_name(const System *s) {
    int a = perf_auto_for(s);
    return a == 2 ? "Auto: Maximum" : a == 4 ? "Auto: Battery saver" : "Auto";
}
static const int SAVER_MIN[] = {0, 2, 5, 10, 15};
#define NSAVER 5
static const int SLEEP_OFF_MIN[] = {0, 2, 5, 15, 30, 60, 120, 240};
/* low battery (ember-hwd does it): warning level, and the save-and-turn-off level */
static const int LOWBAT_WARN[] = {0, 10, 15, 20, 25};
static const int LOWBAT_OFF[] = {0, 3, 4, 5, 8};
#define NLOWBAT 5
#define NSLEEP_OFF 8
/* how a list of games looks (views.h) */
enum { VIEW_LIST, VIEW_GRID, VIEW_CARTS, NVIEWS };
static const char *VIEW_NAMES[NVIEWS] = {"List", "Grid", "Box art"};
/* the TV has its own choice, box art unless changed there (tv.h) */
static const char *view_key(void) { return tv_big() ? "ember/tv_game_view" : "ember/game_view"; }
static int game_view(void) { int v = pref_int(view_key(), tv_big() ? VIEW_CARTS : VIEW_LIST); return v >= 0 && v < NVIEWS ? v : VIEW_LIST; }
static const int AUTOSLEEP_MIN[] = {0, 3, 5, 10, 15, 30, 60};
#define NAUTOSLEEP 7

/* consoles whose games never use L2/R2: there R2 (hold) fast-forwards and L2
   (hold) rewinds on their own (ember-padd); elsewhere SELECT+R2 / SELECT+L2.
   Settings > Controls > Fast-forward & rewind can make it R2/L2 alone on every
   console (those games then lose L2/R2) or SELECT+R2/L2 on all of them */
static const char *FFKEYS_NAMES[3] = {"Auto (R2 alone on older consoles)", "R2 / L2 alone", "SELECT + R2 / L2"};
/* Settings > Controls > Fast-forward speed: RetroArch's fastforward_ratio, a
   top speed (0 = no limit). A game only goes as fast as the device can run it,
   so the handhelds' small chip gets fewer steps: 4x and up is only reached by
   8/16-bit consoles there, and PlayStation and heavier mostly stay near 2x,
   whatever the setting. A computer gets the bigger steps too. */
#ifdef EMBER_DESKTOP
static const int FF_SPEEDS[] = {2, 3, 4, 6, 8, 10, 0};
#else
static const int FF_SPEEDS[] = {2, 3, 4, 6, 0};
#endif
#define NFF_SPEEDS ((int)(sizeof FF_SPEEDS / sizeof FF_SPEEDS[0]))
/* the chosen step (a saved speed this device doesn't list, such as one copied
   from a computer, goes to the nearest step below it, or Max) */
static int ff_speed_index(void) {
    int v = pref_int("ember/ff_speed", 2), k = 0;
    if (v <= 0) return NFF_SPEEDS - 1;
    for (int i = 0; i < NFF_SPEEDS - 1; i++) if (FF_SPEEDS[i] <= v) k = i;
    return k;
}
static int ff_speed_now(void) { return FF_SPEEDS[ff_speed_index()]; }
static int ffrw_plain(const System *s) {
    int m = pref_int("ember/ffrw_keys", 0) % 3;
    if (m == 1) return 1;
    if (m == 2) return 0;
    static const char *ids = " gb gbc gba nes fds snes md segacd sega32x sms sg1000 gg pcengine pcenginecd ngp ngpc lynx atari2600 atari7800 msx "
                              "supergrafx pokemini gameandwatch supervision colecovision intellivision vectrex odyssey2 channelf atari5200 ";
    char k[40];
    snprintf(k, sizeof k, " %s ", s->id);
    return strstr(ids, k) != NULL;
}

/* heavy systems where rewind would slow the game down */
/* consoles where rewind's saving of the whole game every frame costs too
   much: on the GBA it takes ~7 ms of each 16.7 ms frame, enough for the sound
   to run dry now and then (measured with Final Fantasy IV Advance) */
static int rewind_ok(const System *s) {
    static const char *heavy[] = {"psx", "n64", "nds", "psp", "dreamcast", "naomi", "mame", "fbneo", "neogeo",
                                  "segacd", "pcenginecd", "sega32x", "port", "gba",
                                  "neogeocd", "3do", "amiga", "x68000", "dos", "doom", "quake", "wolf3d", NULL};
    for (int i = 0; heavy[i]; i++) if (!strcmp(s->id, heavy[i]) || !strcmp(s->core, heavy[i])) return 0;
    return 1;
}

/* the picture size a system makes (for borders), and whether it's a handheld
   (shown at whole-number scale) or a TV console (shown 4:3) */
static void native_size(const char *id, int *w, int *h, int *tv) {
    static const struct { const char *id; int w, h, tv; } T[] = {
        {"gb", 160, 144, 0}, {"gbc", 160, 144, 0}, {"gg", 160, 144, 0}, {"gba", 240, 160, 0},
        {"ngp", 160, 152, 0}, {"ngpc", 160, 152, 0}, {"wswan", 224, 144, 0}, {"wswanc", 224, 144, 0},
        {"lynx", 160, 102, 0}, {"virtualboy", 384, 224, 0}, {"nds", 256, 384, 0}, {"psp", 480, 272, 0},
        {"pokemini", 96, 64, 0}, {"supervision", 160, 160, 0},
    };
    for (size_t i = 0; i < sizeof T / sizeof *T; i++)
        if (!strcmp(T[i].id, id)) { *w = T[i].w; *h = T[i].h; *tv = T[i].tv; return; }
    *w = 4; *h = 3; *tv = 1;
}

#include "bezels.h"              /* the picture round the game (Settings > Display > Bezels) */

/* ---------- controls: what each button does per console, remapping, and
   the d-pad as an analog stick (the RG34XX has no sticks) ----------
   RetroArch "RetroPad" buttons and the RG34XX button that is each one by default
   (indices as in the H700 Gamepad autoconfig). */
static const struct { const char *key, *name; int idx; } PADB[] = {
    {"a", "A", 1}, {"b", "B", 0}, {"x", "X", 2}, {"y", "Y", 3}, {"l", "L1", 4}, {"r", "R1", 5},
    {"l2", "L2", 6}, {"r2", "R2", 7}, {"select", "SELECT", 8}, {"start", "START", 9},
};
#define NPADB 10
static int padb_find(const char *k) { for (int i = 0; i < NPADB; i++) if (!strcmp(PADB[i].key, k)) return i; return -1; }

/* each console's buttons: "console button=RetroPad key" pairs, and a note */
static const struct { const char *ids, *map, *note; int dpad; } CTRL[] = {
    {" gb gbc nes fds ", "A=a B=b Select=select Start=start", NULL, 0},
    {" gba ", "A=a B=b L=l R=r Select=select Start=start", NULL, 0},
    {" snes ", "A=a B=b X=x Y=y L=l R=r Select=select Start=start", NULL, 0},
    {" md segacd sega32x ", "A=y B=b C=a X=l Y=x Z=r Mode=select Start=start", "X, Y, Z and Mode are for 6-button games.", 0},
    {" sms sg1000 ", "1=b 2=a Pause=start", NULL, 0},
    {" gg ", "1=b 2=a Start=start", NULL, 0},
    {" psx ", "Cross=b Circle=a Square=y Triangle=x L1=l R1=r L2=l2 R2=r2 Select=select Start=start", "A confirms and B cancels: A is Cross, or Circle for Square and Japanese games (X on a game > A button is).", 0},
    {" psp ", "Cross=b Circle=a Square=y Triangle=x L=l R=r Select=select Start=start", "A confirms and B cancels (Cross or Circle, per game). The d-pad also works as the analog stick.", 1},
    {" n64 ", "A=b B=y Z=l2 L=l R=r Start=start", "C-buttons: hold R2 and press A, B, X or Y. The control stick is the d-pad.", 1},
    {" nds ", "A=a B=b X=x Y=y L=l R=r Select=select Start=start", "Touch screen: hold L2, move the stylus with the d-pad, tap with A.", 0},
    {" dreamcast naomi ", "A=b B=a X=y Y=x L-trigger=l2 R-trigger=r2 Start=start", "The d-pad also works as the analog stick.", 1},
    {" pcengine pcenginecd ", "I=a II=b III=y IV=x V=l VI=r Select=select Run=start", "III-VI are for 6-button games.", 0},
    {" ngp ngpc ", "A=b B=a Option=start", NULL, 0},
    {" wswan wswanc ", "A=a B=b Start=start", "The second d-pad (vertical games) is on L1, R1, L2 and R2.", 0},
    {" virtualboy ", "A=a B=b L=l R=r Select=select Start=start", "The right d-pad is on L2, R2 and the stick buttons.", 0},
    {" lynx ", "A=a B=b Option-1=l Option-2=r Pause=start", NULL, 0},
    {" atari2600 ", "Fire=b Select=select Reset=start Left-difficulty=l Right-difficulty=r", NULL, 0},
    {" atari7800 ", "Button-1=b Button-2=a Select=select Pause=start", NULL, 0},
    {" msx ", "Fire-A=a Fire-B=b Select=select Start=start", NULL, 0},
    {" neogeo ", "A=b B=a C=y D=x Coin=select Start=start", NULL, 0},
    {" supergrafx ", "I=a II=b III=y IV=x V=l VI=r Select=select Run=start", NULL, 0},
    {" neogeocd ", "A=b B=a C=y D=x Select=select Start=start", NULL, 0},
    {" pokemini ", "A=a B=b C=r Power=select Start=start", "Shake: L1.", 0},
    {" gameandwatch ", "Game-A=l Game-B=r Time=select Action=b Start=start", NULL, 0},
    {" supervision ", "A=a B=b Select=select Start=start", NULL, 0},
    {" colecovision ", "Left-fire=b Right-fire=a 1=x 2=y *=select #=start", "Keypad 3-9 and 0: L1, R1, L2, R2 and the stick buttons.", 0},
    {" intellivision ", "Top-fire=b Left-fire=a Right-fire=y Keypad=x Pause=start", "X shows the keypad (move with the d-pad, A to press).", 0},
    {" vectrex ", "1=b 2=a 3=y 4=x", NULL, 1},
    {" odyssey2 ", "Fire=b Keyboard=select", NULL, 0},
    {" channelf ", "Push=b Pull=a Twist-left=l Twist-right=r Console=start", NULL, 0},
    {" atari5200 atari800 ", "Fire=b Fire-2=a Option=x Select=select Start=start Keyboard=y", NULL, 1},
    {" 3do ", "A=y B=b C=a X=x L=l R=r P=start", NULL, 0},
    {" c64 amiga amstradcpc zxspectrum x68000 ", "Fire=b Fire-2=a Keyboard=select Start=start", "SELECT shows the on-screen keyboard. A game's own keys can be set per game.", 0},
    {" dos ", "A=a B=b X=x Y=y L=l R=r Keyboard=select Menu=start", "Hold START for DOSBox Pure's menu (mapping keys, picking the program to run).", 1},
    {" pico8 ", "O=b X=a Pause=start", NULL, 0},
    {" doom quake wolf3d ", "Fire=r2 Use=a Strafe=l Run=b Weapon=x Menu=start Map=select", "The d-pad moves; with an analog stick it looks around too.", 1},
    {" fbneo mame ", "Button-1=b Button-2=a Button-3=y Button-4=x Button-5=l Button-6=r Coin=select Start=start", "Button order can differ between arcade games.", 0},
};
#define NCTRL ((int)(sizeof CTRL / sizeof CTRL[0]))
static int ctrl_for(int sys) {
    if (sys < 0 || sys >= G.nsys) return -1;
    char k[40];
    snprintf(k, sizeof k, " %s ", G.systems[sys].id);
    for (int i = 0; i < NCTRL; i++) if (strstr(CTRL[i].ids, k)) return i;
    return -1;
}
static const char *DPADMODE_NAMES[2] = {"D-pad only", "D-pad + analog stick"};

/* remaps: DATA/ember/maps/<system>.txt, lines "*<TAB>b=1,a=0" (whole system) or
   "<game path><TAB>..." (one game); values are RG34XX button indices */
typedef struct { int idx[NPADB]; } PadMap;
/* Every console starts with its confirm button on A and its cancel button on
   B, like the launcher and RetroArch's menu. Values: RetroPad key = RG34XX
   button index (A 1, B 0, X 2, Y 3); keys not listed stay where they are. */
static const struct { const char *ids, *map; } SYSDEF[] = {
    {" n64 ", "b=1 y=0 a=3"},                         /* N64 A on A, N64 B on B */
    {" dreamcast naomi ", "b=1 a=0"},                 /* Dreamcast A on A */
    {" sms sg1000 gg ", "b=1 a=0"},                   /* button 1 on A */
    {" ngp ngpc ", "b=1 a=0"},                        /* NGP A on A */
    {" atari2600 atari7800 ", "b=1 a=0"},             /* fire / button 1 on A */
    {" neogeo fbneo mame ", "b=1 a=0"},               /* button A / 1 on A */
};
/* PlayStation and PSP: most Western games confirm with Cross, but Square's
   PlayStation games (Final Fantasy, Chrono Cross...) and Japanese releases
   with Circle. Per game: gopt "confirm" = cross | circle, else guessed. */
static int is_sony(int sys) {
    return sys >= 0 && sys < G.nsys && (!strcmp(G.systems[sys].id, "psx") || !strcmp(G.systems[sys].id, "psp"));
}
static MEnt *media_get(int sys, const char *path);
static int circle_confirms(int sys, const char *path) {
    char v[16] = "";
    for (int i = 0; path && i < G.ngopts; i++)
        if (!strcmp(G.gopts[i].path, path) && !strcmp(G.gopts[i].key, "confirm")) snprintf(v, sizeof v, "%s", G.gopts[i].val);
    if (v[0]) return !strcmp(v, "circle");
    if (!path) return 0;
    if (strstr(path, "(Japan)") || strstr(path, "(J)")) return 1;
    if (!strcmp(G.systems[sys].id, "psx")) {
        MEnt *m = media_get(sys, path);
        const char *who[2] = {m ? m->f[MF_PUB] : NULL, m ? m->f[MF_DEV] : NULL};
        for (int i = 0; i < 2; i++) if (who[i] && strcasestr(who[i], "square")) return 1;
    }
    return 0;
}
static void padmap_parse(PadMap *m, const char *v);
static void padmap_default(PadMap *m, int sys, const char *path) {
    for (int i = 0; i < NPADB; i++) m->idx[i] = PADB[i].idx;
    if (sys < 0 || sys >= G.nsys) return;
    char k[40];
    snprintf(k, sizeof k, " %s ", G.systems[sys].id);
    for (size_t i = 0; i < sizeof SYSDEF / sizeof *SYSDEF; i++)
        if (strstr(SYSDEF[i].ids, k)) {
            char buf[64];
            snprintf(buf, sizeof buf, "%s", SYSDEF[i].map);
            for (char *c = buf; *c; c++) if (*c == ' ') *c = ',';
            padmap_parse(m, buf);
        }
    if (is_sony(sys) && !circle_confirms(sys, path)) {
        m->idx[padb_find("b")] = 1;     /* Cross on A */
        m->idx[padb_find("a")] = 0;     /* Circle on B */
    }
    /* B as the confirm button: what A did, B does, and the other way round */
    if (confirm_b)
        for (int i = 0; i < NPADB; i++) m->idx[i] = m->idx[i] == 0 ? 1 : m->idx[i] == 1 ? 0 : m->idx[i];
}

static void padmap_parse(PadMap *m, const char *v) {
    char buf[256];
    snprintf(buf, sizeof buf, "%s", v);
    for (char *save = NULL, *t = strtok_r(buf, ",", &save); t; t = strtok_r(NULL, ",", &save)) {
        char *eq = strchr(t, '=');
        if (!eq) continue;
        *eq = 0;
        int i = padb_find(t), x = atoi(eq + 1);
        if (i >= 0 && x >= 0 && x < 10) m->idx[i] = x;
    }
}
static void maps_path(int sys, char *out, size_t n) { snprintf(out, n, "%s/ember/maps/%s.txt", G.data_dir, G.systems[sys].id); }
/* the map in force for a game: defaults, then the system's, then the game's */
static void padmap_get(int sys, const char *path, PadMap *m, int *game_has, int *sys_has) {
    padmap_default(m, sys, path);
    if (game_has) *game_has = 0;
    if (sys_has) *sys_has = 0;
    char p[PATH_LEN + 64], line[PATH_LEN + 300], gameval[300] = "";
    maps_path(sys, p, sizeof p);
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *tab = strchr(line, '\t');
        if (!tab) continue;
        *tab = 0;
        if (!strcmp(line, "*")) { padmap_parse(m, tab + 1); if (sys_has) *sys_has = 1; }
        else if (path && !strcmp(line, path)) { snprintf(gameval, sizeof gameval, "%s", tab + 1); if (game_has) *game_has = 1; }
    }
    fclose(f);
    if (gameval[0]) padmap_parse(m, gameval);
}
/* store m for the whole system (path NULL) or one game; NULL m removes it */
static void padmap_put(int sys, const char *path, const PadMap *m) {
    char p[PATH_LEN + 64], tmp[PATH_LEN + 80], line[PATH_LEN + 300];
    char d[PATH_LEN + 32];
    snprintf(d, sizeof d, "%s/ember/maps", G.data_dir);
    pf_mkdir(d);
    maps_path(sys, p, sizeof p);
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    const char *key = path ? path : "*";
    FILE *in = fopen(p, "r"), *out = fopen(tmp, "w");
    if (!out) { if (in) fclose(in); return; }
    if (in) {
        while (fgets(line, sizeof line, in)) {
            char *tab = strchr(line, '\t');
            if (tab && (size_t)(tab - line) == strlen(key) && !strncmp(line, key, strlen(key))) continue;
            fputs(line, out);
        }
        fclose(in);
    }
    if (m) {
        PadMap def;
        padmap_default(&def, sys, path);
        fprintf(out, "%s\t", key);
        int first = 1;
        for (int i = 0; i < NPADB; i++)
            if (m->idx[i] != def.idx[i]) { fprintf(out, "%s%s=%d", first ? "" : ",", PADB[i].key, m->idx[i]); first = 0; }
        fputc('\n', out);
    }
    fclose(out);
    rename(tmp, p);
}

static int dpad_mode(int sys, const char *path) {
    int m = gopt_int(path, "dpadmode", -1);
    if (m == 0 || m == 1) return m;
    int c = ctrl_for(sys);
    return c >= 0 ? CTRL[c].dpad : 0;
}

/* RetroArch input binds for player 1 (the built-in controls), written at every
   launch so nothing from an earlier game sticks */
#include "cores.h"      /* choosing the emulator per game or per console */

/* each core's name as RetroArch uses it for its remap folder */
static const char *core_libname(const char *core) {
    static const char *T[][2] = {
        {"pcsx_rearmed", "PCSX-ReARMed"}, {"ppsspp", "PPSSPP"}, {"mupen64plus_next", "Mupen64Plus-Next"},
        {"flycast", "Flycast"}, {"genesis_plus_gx", "Genesis Plus GX"}, {"picodrive", "PicoDrive"},
        {"desmume2015", "DeSmuME 2015"}, {"fceumm", "FCEUmm"}, {"gambatte", "Gambatte"}, {"mgba", "mGBA"},
        {"snes9x2010", "Snes9x 2010"}, {"snes9x", "Snes9x"}, {"mednafen_psx_hw", "Beetle PSX HW"}, {"melondsds", "melonDS DS"}, {"melonds", "melonDS"}, {"fbneo", "FinalBurn Neo"}, {"mame2003_plus", "MAME 2003-Plus"},
        {"mednafen_ngp", "Beetle NeoPop"}, {"mednafen_pce_fast", "Beetle PCE Fast"}, {"mednafen_vb", "Beetle VB"},
        {"mednafen_wswan", "Beetle WonderSwan"}, {"stella2014", "Stella 2014"}, {"prosystem", "ProSystem"},
        {"handy", "Handy"}, {"bluemsx", "blueMSX"},
    };
    for (size_t i = 0; i < sizeof T / sizeof *T; i++) if (!strcmp(T[i][0], core)) return T[i][1];
    for (int i = 0; i < NCORE_OPTS; i++)            /* the ones a game can be given (cores.h) */
        if (!strcmp(CORE_OPTS[i].core, core) && CORE_OPTS[i].lib && strncmp(core, "app:", 4)) return CORE_OPTS[i].lib;
    return NULL;
}

/* Button layout for the game, as a RetroArch remap file for its core
   (config/remaps/<core>/<core>.rmp). Remaps change only what the game sees,
   so RetroArch's own menu keeps A = OK, B = back. A remap file someone saved
   from RetroArch's menu (without our marker) is left alone. */
static void write_remap(int sys, const char *rom) {
    const char *lib = core_libname(G.systems[sys].core);
    if (!lib) return;
    PadMap m;
    padmap_get(sys, rom, &m, NULL, NULL);
    /* RetroPad ids as RetroArch numbers them */
    static const struct { const char *key; int id; } RID[] = {
        {"b", 0}, {"y", 1}, {"select", 2}, {"start", 3}, {"a", 8}, {"x", 9}, {"l", 10}, {"r", 11}, {"l2", 12}, {"r2", 13},
    };
    int target[NPADB];                      /* per physical button (PADB order): RetroPad id it sends */
    for (int k = 0; k < NPADB; k++)
        for (size_t r = 0; r < sizeof RID / sizeof *RID; r++) if (!strcmp(RID[r].key, PADB[k].key)) target[k] = RID[r].id;
    int changed = 0;
    for (int i = 0; i < NPADB; i++) {
        int phys = -1;
        for (int k = 0; k < NPADB; k++) if (PADB[k].idx == m.idx[i]) phys = k;
        if (phys < 0 || phys == i) continue;
        for (size_t r = 0; r < sizeof RID / sizeof *RID; r++) if (!strcmp(RID[r].key, PADB[i].key)) target[phys] = RID[r].id;
        changed = 1;
    }
    /* on a computer, where R2/L2 alone fast-forward and rewind (desktop.h) the
       game doesn't get them (on the console ember-padd keeps them back) */
    if (DESKTOP && ffrw_plain(&G.systems[sys])) {
        target[padb_find("l2")] = target[padb_find("r2")] = -1;      /* -1: RetroArch's "not mapped" */
        changed = 1;
    }
    char dir[PATH_LEN + 128], file[PATH_LEN + 256];
    snprintf(dir, sizeof dir, "%s/remaps", G.ra_config_dir);
    pf_mkdir(G.ra_config_dir);
    pf_mkdir(dir);
    snprintf(dir, sizeof dir, "%s/remaps/%s", G.ra_config_dir, lib);
    pf_mkdir(dir);
    snprintf(file, sizeof file, "%s/%s.rmp", dir, lib);
    FILE *old = fopen(file, "r");
    if (old) {
        char first[64] = "";
        if (!fgets(first, sizeof first, old)) first[0] = 0;
        fclose(old);
        if (!strstr(first, "EmberOS")) return;          /* the user's own remap */
    }
    if (!changed) { unlink(file); return; }
    FILE *f = fopen(file, "w");
    if (!f) return;
    fprintf(f, "# written by EmberOS for each game (X on a game > Controls)\n");
    for (int k = 0; k < NPADB; k++) fprintf(f, "input_player1_btn_%s = \"%d\"\n", PADB[k].key, target[k]);
    fclose(f);
}

static void write_binds(FILE *f, int sys, const char *rom) {
    if (DESKTOP) {                       /* any controller: RetroArch's own setup for it */
        write_remap(sys, rom);
        fprintf(f, "remap_save_on_exit = \"false\"\nauto_remaps_enable = \"true\"\ninput_remap_binds_enable = \"true\"\n");
        return;
    }
    int ds = !strcmp(G.systems[sys].core, "desmume2015");
    /* face buttons come from the autoconfig; the layout is in the remap file */
    for (int i = 0; i < NPADB; i++) {
        if (ds && !strcmp(PADB[i].key, "r2")) continue;     /* R2 is the stylus tap below */
        fprintf(f, "input_player1_%s_btn = \"nul\"\n", PADB[i].key);
    }
    write_remap(sys, rom);
    fprintf(f, "remap_save_on_exit = \"false\"\nauto_remaps_enable = \"true\"\ninput_remap_binds_enable = \"true\"\n");
    int dm = dpad_mode(sys, rom);
    const char *dir[4] = {"up", "down", "left", "right"};
    const int didx[4] = {13, 14, 15, 16};
    /* d-pad as the left analog stick (up = -Y, down = +Y, left = -X, right = +X) */
    fprintf(f, "input_player1_l_y_minus_btn = \"%s\"\ninput_player1_l_y_plus_btn = \"%s\"\n"
               "input_player1_l_x_minus_btn = \"%s\"\ninput_player1_l_x_plus_btn = \"%s\"\n",
            dm ? "13" : "nul", dm ? "14" : "nul", dm ? "15" : "nul", dm ? "16" : "nul");
    /* the d-pad keeps working as a d-pad too (RetroArch's menu needs it) */
    for (int i = 0; i < 4; i++) fprintf(f, "input_player1_%s_btn = \"nul\"\n", dir[i]);
    (void)didx;
    /* DS: the stylus (ember-padd sends buttons 17-21 while L2 is held) */
    fprintf(f, "input_player1_r_y_minus_btn = \"%s\"\ninput_player1_r_y_plus_btn = \"%s\"\n"
               "input_player1_r_x_minus_btn = \"%s\"\ninput_player1_r_x_plus_btn = \"%s\"\n",
            ds ? "17" : "nul", ds ? "18" : "nul", ds ? "19" : "nul", ds ? "20" : "nul");
    if (ds) fprintf(f, "input_player1_r2_btn = \"21\"\n");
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

/* Settings > Picture size: 0 the game's own shape, 1 whole pixels, 2 stretched
   to fill the screen (was "Whole-pixel scaling" on/off) */
static int picture_fit(void) {
    int v = pref_int("ember/fit", pref_int("ember/intscale", 0) ? 1 : 0);
    return v >= 0 && v < 3 ? v : 0;
}

/* ---------- battery history (ember-hwd writes DATA/battery-history.csv) ---------- */
/* the spans LEFT/RIGHT step through, in hours */
static const int BATHIST_H[] = {8, 16, 24, 96, 168, 720, 1440, 2160};
static const char *BATHIST_NAMES[] = {"8 hours", "16 hours", "24 hours", "4 days", "7 days", "30 days", "60 days", "90 days"};
#define NBATHIST 8
static int bathist_sel = 2;                 /* 24 hours */
/* the file read once, and again only when it changes (it can hold 90 days) */
static struct { long t; signed char pc, pl, ch; } *bh_rows;
static int bh_n;

static void draw_bathist(void) {
    draw_header("Battery history");
    char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/battery-history.csv", G.data_dir);
    time_t now = time(NULL), span = (time_t)BATHIST_H[bathist_sel] * 3600, t0 = now - span;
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
        if (span <= 86400) strftime(l, sizeof l, "%H:%M", &tm);
        else if (span <= 7 * 86400) strftime(l, sizeof l, "%a %d", &tm);
        else strftime(l, sizeof l, "%d %b", &tm);
        int x = X0 + (X1 - X0) * k / 4;
        draw_text(G.f_small, l, x, Y1 + 8, C_DIM, k == 0 ? 0 : k == 4 ? 2 : 1, 0);
    }
    static time_t bh_mtime;
    static off_t bh_size = -1;
    struct stat sb;
    if (stat(p, &sb) != 0) { bh_n = 0; bh_size = -1; }
    else if (sb.st_mtime != bh_mtime || sb.st_size != bh_size) {
        bh_mtime = sb.st_mtime; bh_size = sb.st_size; bh_n = 0;
        static int bh_cap;
        FILE *f = fopen(p, "r");
        char line[96];
        while (f && fgets(line, sizeof line, f)) {
            long t;
            int pc, pl, ch;
            if (sscanf(line, "%ld,%d,%d,%d", &t, &pc, &pl, &ch) != 4 || pc < 0 || pc > 100) continue;
            if (bh_n == bh_cap) { bh_cap = bh_cap ? bh_cap * 2 : 4096; bh_rows = realloc(bh_rows, (size_t)bh_cap * sizeof *bh_rows); }
            bh_rows[bh_n].t = t; bh_rows[bh_n].pc = (signed char)pc; bh_rows[bh_n].pl = (signed char)pl; bh_rows[bh_n].ch = (signed char)ch;
            bh_n++;
        }
        if (f) fclose(f);
    }
    int n = 0, lowest = 101, last_pc = -1, last_pl = 0, last_ch = 0;
    long plug_s = 0, total_s = 0;
    static struct { short x, y; char join, plug, gap; } *pt;
    static int cap;
    {
        long prev_t = 0;
        for (int r = 0; r < bh_n; r++) {
            long t = bh_rows[r].t;
            int pc = bh_rows[r].pc, pl = bh_rows[r].pl, ch = bh_rows[r].ch;
            if (t < t0 - 600) continue;
            if (n == cap) { cap = cap ? cap * 2 : 1024; pt = realloc(pt, (size_t)cap * sizeof *pt); }
            pt[n].x = (short)(X0 + (int)(((double)(t < t0 ? t0 : t) - t0) * (X1 - X0) / span));
            pt[n].y = (short)(Y1 - (Y1 - Y0) * pc / 100);
            pt[n].join = n && t - prev_t < 1200;
            pt[n].gap = n && !pt[n].join;          /* asleep or off in between: still drawn, fainter */
            pt[n].plug = (char)pl;
            if (pt[n].join) { total_s += t - prev_t; if (pt[n - 1].plug) plug_s += t - prev_t; }
            prev_t = t;
            if (pc < lowest) lowest = pc;
            last_pc = pc; last_pl = pl; last_ch = ch;
            n++;
        }
    }
    /* the stretches asleep or off: a faint line from before to after */
    SDL_SetRenderDrawColor(G.ren, C_DIM.r, C_DIM.g, C_DIM.b, 255);
    for (int i = 1; i < n; i++)
        if (pt[i].gap) SDL_RenderDrawLine(G.ren, pt[i - 1].x, pt[i - 1].y, pt[i].x, pt[i].y);
    /* plugged-in time as a soft band behind the line, then the line */
    SDL_SetRenderDrawColor(G.ren, C_PANEL.r, C_PANEL.g, C_PANEL.b, 255);
    for (int i = 1; i < n; i++)
        if (pt[i].join && pt[i - 1].plug) {
            SDL_Rect band = {pt[i - 1].x, Y0, pt[i].x - pt[i - 1].x > 0 ? pt[i].x - pt[i - 1].x : 1, Y1 - Y0};
            SDL_RenderFillRect(G.ren, &band);
        }
    SDL_SetRenderDrawColor(G.ren, C_ACCENT.r, C_ACCENT.g, C_ACCENT.b, 255);
    for (int i = 1; i < n; i++)
        if (pt[i].join && SHARP_SHAPES) quad_line(pt[i - 1].x + 1, pt[i - 1].y + 0.5f, pt[i].x + 1, pt[i].y + 0.5f, 2.0f, 1);
        else if (pt[i].join) {
            SDL_RenderDrawLine(G.ren, pt[i - 1].x, pt[i - 1].y, pt[i].x, pt[i].y);
            SDL_RenderDrawLine(G.ren, pt[i - 1].x + 1, pt[i - 1].y, pt[i].x + 1, pt[i].y);
        }
    if (n) fill_round(pt[n - 1].x - 4, pt[n - 1].y - 4, 9, 9, 4, C_ACCENT);
    char sum[160];
    if (now < 1700000000) snprintf(sum, sizeof sum, "The clock isn't set: connect to Wi-Fi and the history comes back.");
    else if (!n) snprintf(sum, sizeof sum, "No history yet: the battery is noted every 5 minutes while the device is on.");
    else snprintf(sum, sizeof sum, "Now %d%%, %s  ·  lowest %d%%  ·  plugged in %ld%% of the time", last_pc,
                  last_ch ? "charging" : last_pl ? "plugged in" : "on battery", lowest, total_s ? plug_s * 100 / total_s : 0);
    draw_text(G.f_small, sum, SCREEN_W / 2, 60, C_TEXT, 1, SCREEN_W - 40);
    char foot[96];
    snprintf(foot, sizeof foot, "LEFT/RIGHT  %s     B  back", tr(BATHIST_NAMES[bathist_sel]));
    draw_footer(foot);
}

#include "cuefix.h"     /* .cue sheets that name renamed .bin files */
#include "check.h"      /* BIOS & game check (bios.h, ember-romcheck) */
#include "cheevos.h"    /* a game's RetroAchievements page (ember-cheevos) */

static void snd_open_game(int sys, const char *rom);   /* send.h */
static void snd_open_all(void);
static void rcv_toggle(void);
static int snd_receive_on(void);
static void steamport_open(void);      /* steamport.h */
static void steamport_open_game(const char *path);
static void steamport_row(char *out, size_t n);
static void steamport_reap(void);
#include "qmrows.h"              /* Settings > Controls > In-game menu rows */
#include "tips.h"                /* first-time tips on each screen */
enum { SET_WIFI, SET_BT, SET_WEB, SET_BRIGHT, SET_VOL, SET_LANG, SET_CONFIRM, SET_PADS, SET_THEME, SET_GMENU, SET_HOME, SET_PREVIEWS, SET_SAVER, SET_SAVERSOUND, SET_FILTER, SET_FFSOUND, SET_INTSCALE, SET_BORDER, SET_REWIND, SET_DPAD, SET_PERF, SET_TZ,
       SET_CHARGE, SET_PLUGGED, SET_BATHIST, SET_SLEEPOFF,
       SET_BOOTLOGO, SET_MUSIC, SET_RA, SET_NICK, SET_STREAM, SET_SYNC, SET_ART, SET_SHAREART, SET_PORTMASTER, SET_RESCAN, SET_UPDATE, SET_SUPPORT, SET_ABOUT, SET_STARTSND, SET_SAVERPICK, SET_REPORT, SET_FULLSCREEN, SET_EMUS, SET_STYLE, SET_AUTOSLEEP, SET_AUTOSLEEP_AC, SET_GAMEVIEW, SET_CTRLS, SET_FFKEYS, SET_NIGHT, SET_WARMTH, SET_RUMBLE, SET_HIDDEN,
       SET_CLOUD, SET_CLOUDNOW, SET_CLOUDBAK, SET_CLOUDRES, SET_FFSPEED, SET_PORTUPD, SET_NETSHARE, SET_GET, SET_BZGET, SET_SETUP, SET_QMENU, SET_BOOTRESUME, SET_CHECK, SET_LOWWARN, SET_LOWOFF, SET_KID, SET_PROFILES, SET_PROFASK, SET_LIGHTS, SET_RECEIVE, SET_SENDSAVES,
       SET_TVLAYOUT, SET_TVSIZE, SET_TVPAIR, SET_STATS, SET_COLOR, SET_BATOSD, SET_CHANNELS, SET_NAVSND, SET_CARDCHECK, SET_RESET, SET_STICKCAL, SET_USBDRIVE, SET_HOTSPOT, SET_NETINFO, SET_DEVNAME, SET_UPDCHAN, SET_THEMERAND, SET_KIDGAMES, SET_MYGAMES, SET_USBPOWER, SET_TATE, SET_TEXTSIZE, SET_FONT, SET_QMROWS, SET_PWRHOLD, SET_TIPS, SET_PADLINK, SET_STEAMPORT, SET_COUNT };
static void kidpick_open(void);       /* Settings > System > Kids' games (kidgames.h) */
static void minepick_open(void);      /* Settings > Library > My shelf (kidgames.h) */
static void myshelf_open(void);       /* the My shelf tile (myshelf.h) */
static void kg_ensure(void);
static int kg_count(const char *who, const char *sys);
static int tv_set_value(int item, char *val, size_t n);   /* Settings > TV (tv.h) */
static int tv_set_change(int item, int d);
static int tv_game_viewport(int sys, int tvw, int tvh, SDL_Rect *r);
static int saver_nseen;               /* screensaver: games shown lately (see saver_pick) */
static void welcome_open(int ret);    /* the setup wizard (Settings > System > Setup wizard) */
static void lights_open(void);        /* Settings > Controls > Stick lights (lights.h) */
static const char *lights_value(void);
static int qm_mode(void);             /* M in a game (quickmenu.h) */
/* Settings sections: each a list of the SET_ items above. Get themes & games
   (get.h) needs ember-get, a Python program: not on Windows */
#ifdef _WIN32
#define SET_GET_ROW
#define SET_STEAMPORT_ROW
#else
#define SET_GET_ROW SET_GET,
#define SET_STEAMPORT_ROW SET_STEAMPORT,
#endif
static const struct { const char *name, *about, *icon; int items[20]; } SET_CATS[] = {
#ifdef __ANDROID__
    /* the picture filters and in-game menu settings go to RetroArch through
       its command line, which Android's RetroArch doesn't take from us */
    {"Display", "Theme, style, bezels", "display",
     {SET_THEME, SET_STYLE, SET_BORDER, -1}},
    {"Sound", "Start-up sound", "sound",
     {SET_STARTSND, -1}},
    {"Controls", "Confirm button", "controls",
     {SET_CONFIRM, -1}},
    {"Library", "Games folder, emulators, home screen", "library",
     {SET_EMUS, SET_HOME, SET_GAMEVIEW, SET_HIDDEN, SET_STATS, SET_SAVER, SET_SAVERPICK, SET_CHECK, SET_RESCAN, -1}},
    {"Saves", "Cloud backup, saves in step across devices", "saves",
     {SET_CLOUD, SET_CLOUDNOW, SET_CLOUDBAK, SET_CLOUDRES, SET_SENDSAVES, SET_RECEIVE, -1}},
    {"System", "Language, about", "system",
     {SET_LANG, SET_PROFILES, SET_PROFASK, SET_SETUP, SET_ABOUT, -1}},
#elif defined(EMBER_DESKTOP)
    {"Display", "Theme, picture size, filters, bezels", "display",
     {SET_FULLSCREEN, SET_THEME, SET_GET_ROW SET_STYLE, SET_TEXTSIZE, SET_FONT, SET_NIGHT, SET_WARMTH, SET_INTSCALE, SET_FILTER, SET_COLOR, SET_BORDER, SET_BZGET, SET_GMENU, -1}},
    {"Sound", "Music, fast-forward and screensaver sound", "sound",
     {SET_MUSIC, SET_STARTSND, SET_NAVSND, SET_FFSOUND, SET_SAVERSOUND, -1}},
    {"Controls", "Confirm button, fast-forward, rewind", "controls",
     {SET_CONFIRM, SET_FFKEYS, SET_FFSPEED, SET_REWIND, -1}},
    {"Library", "Emulators, home screen, box art, achievements", "library",
     {SET_EMUS, SET_HOME, SET_GAMEVIEW, SET_HIDDEN, SET_STATS, SET_PREVIEWS, SET_SAVER, SET_SAVERPICK, SET_ART, SET_SHAREART, SET_CHECK, SET_GET_ROW SET_RA, SET_STEAMPORT_ROW SET_PORTUPD, SET_RESCAN, -1}},
    {"Saves", "Cloud backup, saves in step across devices", "saves",
     {SET_CLOUD, SET_CLOUDNOW, SET_CLOUDBAK, SET_CLOUDRES, SET_SENDSAVES, SET_RECEIVE, -1}},
    {"System", "Language, netplay name, about", "system",
     {SET_LANG, SET_NICK, SET_PROFILES, SET_PROFASK, SET_SETUP, SET_ABOUT, -1}},
#else
    {"Network", "Wi-Fi, Bluetooth, file sharing, streaming", "wifi",
     {SET_WIFI, SET_HOTSPOT, SET_BT, SET_WEB, SET_NETSHARE, SET_RECEIVE, SET_USBDRIVE, SET_STREAM, SET_NICK, SET_DEVNAME, SET_NETINFO, -1}},
    {"Saves", "Save sync, cloud backup, send to another Ember", "saves",
     {SET_SYNC, SET_SENDSAVES, SET_CLOUD, SET_CLOUDNOW, SET_CLOUDBAK, SET_CLOUDRES, -1}},
    {"Display", "Brightness, theme, picture size, filters, bezels", "display",
     {SET_BRIGHT, SET_NIGHT, SET_WARMTH, SET_THEME, SET_THEMERAND, SET_GET, SET_STYLE, SET_TEXTSIZE, SET_FONT, SET_INTSCALE, SET_FILTER, SET_COLOR, SET_TATE, SET_BORDER, SET_BZGET, SET_GMENU, SET_BOOTLOGO, -1}},
    {"Sound", "Volume, music, fast-forward and screensaver sound", "sound",
     {SET_VOL, SET_MUSIC, SET_STARTSND, SET_NAVSND, SET_CHANNELS, SET_FFSOUND, SET_SAVERSOUND, -1}},
    {"Controls", "Controllers, fast-forward, rewind, d-pad", "controls",
     {SET_CTRLS, SET_PADLINK, SET_CONFIRM, SET_QMENU, SET_QMROWS, SET_FFKEYS, SET_FFSPEED, SET_REWIND, SET_PADS, SET_DPAD, SET_RUMBLE, SET_LIGHTS, SET_STICKCAL, -1}},
    {"Library", "Home screen, previews, box art, ports, achievements", "library",
     {SET_HOME, SET_MYGAMES, SET_GAMEVIEW, SET_HIDDEN, SET_STATS, SET_PREVIEWS, SET_SAVER, SET_SAVERPICK, SET_ART, SET_SHAREART, SET_CHECK, SET_GET, SET_PORTMASTER, SET_PORTUPD, SET_RA, SET_RESCAN, -1}},
    {"Sleep", "When the screen goes off, and when it turns off", "sleep",
     {SET_AUTOSLEEP, SET_AUTOSLEEP_AC, SET_SLEEPOFF, SET_PWRHOLD, -1}},
    {"Battery & charging", "Performance, charge limit, low battery", "battery",
     {SET_PERF, SET_CHARGE, SET_PLUGGED, SET_USBPOWER, SET_LOWWARN, SET_LOWOFF, SET_BATOSD, SET_BATHIST, -1}},
    {"System", "Players, language, time zone, kid mode, updates", "system",
     {SET_PROFILES, SET_PROFASK, SET_LANG, SET_TZ, SET_KID, SET_KIDGAMES, SET_SETUP, SET_TIPS, SET_BOOTRESUME, SET_UPDATE, SET_UPDCHAN, SET_CARDCHECK, SET_RESET, SET_REPORT, SET_ABOUT, -1}},
    {"TV", "Couch layout, picture size, controllers", "display",
     {SET_TVLAYOUT, SET_TVSIZE, SET_TVPAIR, SET_CTRLS, -1}},
#endif
    {"Support Ember OS", "Buy me a coffee", "about",      /* one page, not a list */
     {SET_SUPPORT, -1}},
};
#define NSET_CATS ((int)(sizeof SET_CATS / sizeof SET_CATS[0]))
static int cat_count(int c) { int n = 0; while (n < 19 && SET_CATS[c].items[n] >= 0) n++; return n; }

static const int CHARGE_LIMITS[] = {100, 90, 80, 70, 60};
static const char *RUMBLE_NAMES[3] = {"< On, added to more games >", "< Only games with it >", "< Off >"};
static const char *FIT_NAMES[3] = {"< Original shape >", "< Whole pixels >", "< Stretch to fill >"};
static const char *PADS_NAMES[3] = {"< Auto >", "< Always player 1 >", "< Player 2 and up >"};
static const char *TATE_NAMES[3] = {"Upright", "Sideways, D-pad down", "Sideways, D-pad up"};   /* tate.h */
static const char *TATE_SHORT[3] = {"Upright", "D-pad down", "D-pad up"};   /* (the game menu) */
#define NCHARGE 5

static void slider(int x, int y, int w, int pct, int sel) {
    fill_round(x, y, w, 8, 4, sel ? C_ACCENT_DIM : C_BG);
    if (pct > 0) fill_round(x, y, w * pct / 100, 8, 4, sel ? C_DARK : C_ACCENT);
}

static void draw_set_cats(void) {
    draw_header("Settings");
    /* every section fits above the footer, however many there are */
    int y0 = 56, row_h = (SCREEN_H - 34 - y0 - 4) / (NSET_CATS > 0 ? NSET_CATS : 1);
    if (row_h > 54) row_h = 54;
    int bh = row_h - 6;
    for (int c = 0; c < NSET_CATS; c++) {
        int y = y0 + c * row_h, sel = c == G.cat_sel;
        fill_round(12, y, SCREEN_W - 28, bh, 12, sel ? C_ACCENT : C_PANEL);
        hot_add(12, y, SCREEN_W - 28, bh, c, G.cat_sel, A_DOWN, A_UP, 1);
        Col tc = sel ? C_DARK : C_TEXT;
        draw_text(G.f_med, SET_CATS[c].name, 30, y + (bh - 28) / 2, tc, 0, 0);
        draw_text(G.f_small, SET_CATS[c].about, SCREEN_W - 34, y + (bh - 20) / 2, sel ? C_DARK : C_DIM, 2, SCREEN_W - 330);
    }
    draw_footer("A  open     B  back");
}

/* ---------- Settings > Network > Companion app: its address as a QR code,
   so a phone's camera opens it. libqrencode makes the code; it is drawn black
   on white with a quiet border, as scanners expect, whatever the theme. ---------- */
#ifdef HAVE_QRENCODE
#include <qrencode.h>
#endif
static SDL_Texture *qr_tex;
static unsigned qr_gen;
static char qr_for[96];
static SDL_Texture *qr_texture(const char *text) {
    if (qr_tex && qr_gen == ren_gen && !strcmp(qr_for, text)) return qr_tex;
    if (qr_tex && qr_gen == ren_gen) SDL_DestroyTexture(qr_tex);
    qr_tex = NULL;
    qr_gen = ren_gen;
    snprintf(qr_for, sizeof qr_for, "%s", text);
#ifdef HAVE_QRENCODE
    QRcode *q = QRcode_encodeString(text, 0, QR_ECLEVEL_M, QR_MODE_8, 1);
    if (!q) return NULL;
    int quiet = 4, n = q->width + 2 * quiet;
    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, n, n, 32, SDL_PIXELFORMAT_ARGB8888);
    if (sf) {
        SDL_FillRect(sf, NULL, SDL_MapRGB(sf->format, 255, 255, 255));
        Uint32 black = SDL_MapRGB(sf->format, 0, 0, 0);
        for (int y = 0; y < q->width; y++)
            for (int x = 0; x < q->width; x++)
                if (q->data[y * q->width + x] & 1) {
                    SDL_Rect r = {x + quiet, y + quiet, 1, 1};
                    SDL_FillRect(sf, &r, black);
                }
        qr_tex = SDL_CreateTextureFromSurface(G.ren, sf);
        if (qr_tex) SDL_SetTextureScaleMode(qr_tex, SDL_ScaleModeNearest);     /* sharp squares */
        SDL_FreeSurface(sf);
    }
    QRcode_free(q);
#endif
    return qr_tex;
}

static void draw_webqr(void) {
    draw_header("Companion app");
    int on = pref_int("webshare", 0);
    if (!G.wip[0]) {
        draw_text(G.f_med, "Connect to Wi-Fi first", SCREEN_W / 2, 170, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, "Settings > Network > Wi-Fi. Then come back here for the code to scan.", SCREEN_W / 2, 210, C_DIM, 1, SCREEN_W - 40);
        draw_footer("X  turn off     B  back");
        return;
    }
    char url[96];
    snprintf(url, sizeof url, "http://%s/", G.wip);
    SDL_Texture *t = qr_texture(url);
    int qs = 300, qx = 36, qy = 66;
    fill_round(qx - 12, qy - 12, qs + 24, qs + 24, 16, (Col){255, 255, 255, 255});
    if (t) {
        int tw, th;
        SDL_QueryTexture(t, NULL, NULL, &tw, &th);
        int k = qs / tw;                    /* whole pixels per square: crisp */
        int d = tw * k;
        SDL_Rect r = {qx + (qs - d) / 2, qy + (qs - d) / 2, d, d};
        SDL_RenderCopy(G.ren, t, NULL, &r);
    } else draw_text(G.f_small, "(no QR code in this build)", qx + qs / 2, qy + qs / 2 - 10, (Col){60, 60, 60, 255}, 1, qs - 20);
    int tx = qx + qs + 44, tw2 = SCREEN_W - tx - 24;
    draw_text(G.f_med, "Scan with your phone", tx, 78, C_TEXT, 0, tw2);
    wrap_center = 0;
    draw_wrapped(G.f_small, tr("Point the camera at the code, then tap the link. Your phone needs to be on the same Wi-Fi."), tx, 118, tw2, 24, 0, 5, C_DIM);
    draw_text(G.f_small, "Or open in a browser:", tx, 262, C_DIM, 0, tw2);
    draw_text_fit(url, tx, 288, C_ACCENT2, 0, tw2);
    draw_text(G.f_small, "http://emberos.local/", tx, 322, C_DIM, 0, tw2);
    (void)on;
    draw_footer("X  turn off     B  back");
}

/* ---------- Settings > Network > Network share: the games card as a network
   drive (Windows/Mac/Linux file browsers, over SMB) and over SFTP (FileZilla,
   WinSCP, phone file managers). ember-share runs both; off by default. The
   password is the device's own, made at random the first time, shown here so
   it can be typed on the computer; Y makes a new one. ---------- */
static char share_pass[40];
static void share_read(void) {
    char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/netshare-pass", G.data_dir);
    share_pass[0] = 0;
    FILE *f = fopen(p, "r");
    if (f) { if (!fgets(share_pass, sizeof share_pass, f)) share_pass[0] = 0; fclose(f); }
    share_pass[strcspn(share_pass, "\r\n")] = 0;
}

static void share_value(char *out, size_t n) {
    if (!pref_int("netshare", 0)) snprintf(out, n, "%s", tr("Off"));
    else if (G.wip[0]) snprintf(out, n, "On  -  \\\\%s", G.wip);
    else snprintf(out, n, "%s", tr("On (needs Wi-Fi)"));
}

static void share_cmd(const char *what) {
    char *argv[] = {"ember-share", (char *)what, NULL};
    run_quiet(argv);
    share_read();
}

static void share_open(void) {
    share_read();
    G.screen = SCR_SHARE;
    G.wifi_poll_at = 0;                  /* the address as it is now */
}

static void draw_share(void) {
    draw_header("Network share");
    int on = pref_int("netshare", 0), x = 36, w = SCREEN_W - 72;
    wrap_center = 0;
    if (!on) {
        draw_text(G.f_med, "Network share is off", x, 78, C_TEXT, 0, w);
        draw_wrapped(G.f_small, tr("Turn it on to open this device's games, saves and screenshots from a computer on the same Wi-Fi, like a USB drive. Windows, Mac and Linux have what it takes built in. SFTP apps (FileZilla, WinSCP, phone file managers) work too."),
                     x, 122, w, 26, 0, 6, C_DIM);
        draw_wrapped(G.f_small, tr("Anyone on your Wi-Fi who has the password can change the files, so turn it off when you are done on a network you don't trust."),
                     x, 250, w, 26, 0, 3, C_DIM);
        draw_footer("A  turn on     B  back");
        return;
    }
    if (!G.wip[0]) {
        draw_text(G.f_med, "Connect to Wi-Fi first", SCREEN_W / 2, 170, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, "Settings > Network > Wi-Fi. The share starts by itself once it is connected.", SCREEN_W / 2, 210, C_DIM, 1, SCREEN_W - 40);
        draw_footer("X  turn off     B  back");
        return;
    }
    char a[160];
    struct { const char *who, *fmt, *note; } rows[] = {
        {"Windows", "\\\\%s\\Games", "File Explorer's address bar"},
        {"Mac", "smb://%s/Games", "Finder > Go > Connect to Server"},
        {"Linux", "smb://%s/Games", "Files > Other Locations"},
        {"SFTP", "sftp://%s", "port 22"},
    };
    int y = 64;
    for (int i = 0; i < 4; i++, y += 56) {
        draw_text(G.f_small, rows[i].who, x, y + 4, C_DIM, 0, 110);
        snprintf(a, sizeof a, rows[i].fmt, G.wip);
        draw_text_fit(a, x + 120, y, C_ACCENT2, 0, w - 120);
        draw_text(G.f_small, tr(rows[i].note), x + 120, y + 28, C_DIM, 0, w - 120);
    }
    y += 8;
    fill_round(x - 12, y, w + 24, 64, 12, C_PANEL);
    draw_text(G.f_small, "User", x, y + 8, C_DIM, 0, 110);
    draw_text(G.f_med, "ember", x + 120, y + 4, C_TEXT, 0, 200);
    draw_text(G.f_small, "Password", x + 330, y + 8, C_DIM, 0, 120);
    draw_text(G.f_med, share_pass[0] ? share_pass : "...", x + 460, y + 4, C_TEXT, 0, w - 460);
    draw_text(G.f_small, "The SD2 card, when there is one, is the share named SD2.", x, y + 36, C_DIM, 0, w);
    draw_footer("X  turn off     Y  new password     B  back");
}

static void share_input(enum Action a) {
    int on = pref_int("netshare", 0);
    if (a == A_OK && !on) {
        share_cmd("on");
        pref_set_int("netshare", 1);     /* (ember-share writes it too) */
        toast(G.wip[0] ? "Network share is on" : "Network share starts once Wi-Fi is connected");
    } else if (a == A_X && on) {
        share_cmd("off");
        pref_set_int("netshare", 0);
        toast("Network share turned off");
    } else if (a == A_Y && on) {
        share_cmd("newpass");
        toast("New password: type it again on your computer");
    } else if (a == A_BACK || a == A_OK) G.screen = SCR_SETTINGS;
}

static void draw_settings(void) {
    if (G.set_cat < 0 || G.set_cat >= NSET_CATS) { draw_set_cats(); return; }
    draw_header(SET_CATS[G.set_cat].name);
    const char *names[SET_COUNT] = {"Wi-Fi", "Bluetooth", "Companion app", "Brightness", "Volume", "Language", "Confirm button", "Other controllers", "Theme",
                                    "RetroArch menu style", "Home screen", "Video previews", "Screensaver", "Screensaver sound", "Screen filter", "Fast-forward sound", "Picture size", "Bezels", "Rewind", "D-pad filter", "Performance", "Time zone", "Charge limit", "When plugged in", "Battery history", "Turn off after sleeping",
                                    "Boot logo", "Music in games", "RetroAchievements", "Netplay name", "Game streaming", "Save sync", "Game info & art", "Share art with other systems", "PortMaster (ports)", "Rescan games",
                                    "Update Ember OS", "Support Ember OS", "About", "Start-up sound", "Screensaver picks", "Problem report", "Full screen", "Emulators", "Style", "On battery, sleep after", "Plugged in, sleep after", "Game list view", "Controllers & players", "Fast-forward & rewind", "Night light", "Night light warmth", "Rumble", "Hidden games",
                                    "Cloud saves", "Sync saves now", "Back up saves", "Restore last backup", "Fast-forward speed", "Port updates", "Network share", "Get themes & games", "Download bezels", "Setup wizard",
                                    "M in a game", "On start-up", "BIOS & game check", "Low battery warning", "Save and turn off at", "Kid mode",
                                    "Who's playing", "Ask who's playing", "Stick lights", "Receive from other Embers", "Send all saves to another Ember",
                                    "Couch layout", "Picture size on the TV", "When the TV connects", "Play stats",
                                    "Colour filter", "Battery in games", "Sound channels", "Menu sounds",
                                    "Check the games card", "Reset settings", "Calibrate sticks",
                                    "Use the card on a computer", "Play without a router", "Network details", "Device name", "Update channel", "Theme at start-up", "Kids' games", "My shelf", "USB-C hub power", "Upright arcade games", "Text size", "Font", "In-game menu rows", "Hold power to turn off", "First-time tips", "Use as a PC controller", "Steam games for your handheld"};
#ifdef __ANDROID__
    names[SET_EMUS] = "Games folder & emulators";
#endif
    int rows = 7, row_h = 54, y0 = 58, cn = cat_count(G.set_cat);
    if (G.set_pos < G.set_top) G.set_top = G.set_pos;
    if (G.set_pos >= G.set_top + rows) G.set_top = G.set_pos - rows + 1;
    char val[128];
    for (int r = 0; r < rows && G.set_top + r < cn; r++) {
        int i = SET_CATS[G.set_cat].items[G.set_top + r];
        int y = y0 + r * row_h;
        int sel = i == G.set_sel;
        fill_round(12, y, SCREEN_W - 28, 46, 12, sel ? C_ACCENT : C_PANEL);
        hot_add(12, y, SCREEN_W - 28, 46, G.set_top + r, G.set_pos, A_DOWN, A_UP, 1);
        Col tc = sel ? C_DARK : C_TEXT;
        draw_text(G.f_med, names[i], 30, y + 9, tc, 0, 0);
        val[0] = 0;
        if (!tv_set_value(i, val, sizeof val)) switch (i) {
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
        case SET_TIPS: tips_value(val, sizeof val); break;
        case SET_QMROWS: {
            int h = 0;
            for (int i = 0; i < QR_N; i++) h += qr_hidden(i);
            if (h) snprintf(val, sizeof val, tr("%d hidden"), h); else snprintf(val, sizeof val, "%s", tr("All shown"));
            break;
        }
        case SET_PWRHOLD: {
            int s2 = pref_int("power_hold", 3);
            if (s2 <= 0) snprintf(val, sizeof val, "< %s >", tr("Off"));
            else snprintf(val, sizeof val, tr("< %d seconds >"), s2);
            break;
        }
        case SET_TEXTSIZE: snprintf(val, sizeof val, "< %s >", tr(TS_SIZES[ts_size()])); break;
        case SET_FONT: ts_font_value(val, sizeof val); break;
        case SET_TATE: snprintf(val, sizeof val, "< %s >", tr(TATE_NAMES[pref_int("ember/tate", 0) % 3])); break;
        case SET_THEMERAND: snprintf(val, sizeof val, "< %s >", tr(pref_int("ember/theme_random", 0) ? "A random theme" : "This theme")); break;
        case SET_TZ: { char l[64]; tz_label(l, sizeof l); snprintf(val, sizeof val, "< %s >", l); break; }
        case SET_CHARGE: {
            int lim = pref_int("charge_limit", 100);
            if (lim >= 100) snprintf(val, sizeof val, "< Off >");
            else snprintf(val, sizeof val, "< Stop at %d%% >", lim);
            break;
        }
        case SET_PLUGGED:
            snprintf(val, sizeof val, "< %s >", PLUGGED_NAMES[pref_int("charge_bypass", 0) % 3]);
            break;
        case SET_USBPOWER:
            snprintf(val, sizeof val, "< %s >", tr(pref_int("usb_hub_power", 0) == 1 ? "Hub has a charger" : "Auto"));
            break;
        case SET_RA: snprintf(val, sizeof val, "%s", !G.ra_on ? "Off" : G.ra_user[0] ? G.ra_user : "On"); break;
        case SET_HOME: {
            int on = 0, all = 0;
            for (int r = 0; r < homeset_rows(); r++) { all++; on += homeset_shown(homeset_row(r)); }
            snprintf(val, sizeof val, "%d of %d tiles shown", on, all);
            break;
        }
        case SET_DPAD: snprintf(val, sizeof val, "< %s >", DPAD_NAMES[pref_int("dpad_filter", 0) & 3]); break;
        case SET_RUMBLE: snprintf(val, sizeof val, "%s", RUMBLE_NAMES[pref_int("ember/rumble", 0) % 3]); break;
        case SET_GMENU: snprintf(val, sizeof val, "< %s >", GAME_MENUS[game_menu()].name); break;
        case SET_PREVIEWS: snprintf(val, sizeof val, "< %s >", pref_int("ember/previews", 1) ? "On" : "Off"); break;
        case SET_FFSOUND: {
            static const char *n3[3] = {"< Normal pitch >", "< Sped up >", "< Muted >"};
            snprintf(val, sizeof val, "%s", n3[pref_int("ember/ff_sound", 0) % 3]);
            break;
        }
        case SET_SAVERSOUND: snprintf(val, sizeof val, "< %s >", pref_int("ember/saver_sound", 1) ? "On" : "Off"); break;
        case SET_MUSIC: music_games_val(val, sizeof val); break;
        case SET_STARTSND: snprintf(val, sizeof val, "< %s >", pref_int("ember/startup_sound", 1) ? "On" : "Off"); break;
        case SET_SAVERPICK: {
            static const char *n3[3] = {"< Any game >", "< Picked for you >", "< New to you >"};
            snprintf(val, sizeof val, "%s", n3[pref_int("ember/saver_pick", 0) % 3]);
            break;
        }
        case SET_SAVER: {
            int m = pref_int("ember/saver", 5);
            if (m <= 0) snprintf(val, sizeof val, "< Off >"); else snprintf(val, sizeof val, "< After %d min >", m);
            break;
        }
        case SET_FILTER: snprintf(val, sizeof val, "< %s >", FILTERS[pref_int("ember/filter", 0) % NFILTERS].name); break;
        case SET_INTSCALE: snprintf(val, sizeof val, "%s", FIT_NAMES[picture_fit()]); break;
        case SET_PADS: snprintf(val, sizeof val, "%s", PADS_NAMES[pref_int("ember/pads", 0) % 3]); break;
        case SET_CTRLS: {
            pads_read();
            int o = pads_others();
            if (o) snprintf(val, sizeof val, "%d %s", o, tr(o == 1 ? "other controller" : "other controllers"));
            else snprintf(val, sizeof val, "%s", tr("Pair or choose players"));
            break;
        }
        case SET_BORDER: snprintf(val, sizeof val, "< %s >", tr(BZ_NAMES[bezel_default()])); break;
        case SET_BZGET: {
            int keep = G.scrape_kind;
            if (G.scrape_pid > 0 && keep != 2) { snprintf(val, sizeof val, "%s", tr("Another download is running")); break; }
            G.scrape_kind = 2;
            scrape_status(val, sizeof val);
            if (G.scrape_pid <= 0) G.scrape_kind = keep;
            break;
        }
        case SET_REWIND: snprintf(val, sizeof val, "< %s >", pref_int("ember/rewind", 1) ? "On" : "Off"); break;
        case SET_QMENU: {
            static const char *n3[3] = {"< Quick menu >", "< Ember menu >", "< RetroArch menu >"};
            snprintf(val, sizeof val, "%s", n3[qm_mode()]);
            break;
        }
        case SET_BOOTRESUME: snprintf(val, sizeof val, "< %s >", pref_int("ember/boot_resume", 0) ? "Resume last game" : "Home screen"); break;
        case SET_HIDDEN: {
            int k = 0;
            for (int i = 0; i < G.ngopts; i++) k += !strcmp(G.gopts[i].key, "hide");
            if (k) snprintf(val, sizeof val, "< %s (%d) >", hidden_shown() ? "Shown" : "Left out", k);
            else snprintf(val, sizeof val, "%s", tr("None: X on a game > Hide game"));
            break;
        }
        case SET_FFKEYS: snprintf(val, sizeof val, "< %s >", FFKEYS_NAMES[pref_int("ember/ffrw_keys", 0) % 3]); break;
        case SET_FFSPEED: {
            int sp = FF_SPEEDS[ff_speed_index()];
            if (sp) snprintf(val, sizeof val, "< %dx >", sp);
            else snprintf(val, sizeof val, "%s", "< Max >");
            break;
        }
        case SET_FULLSCREEN: snprintf(val, sizeof val, "< %s >", G.windowed ? "Off" : "On"); break;
        case SET_STYLE: snprintf(val, sizeof val, "< %s >", STYLE_NAMES[ui_style]); break;
        case SET_PERF: snprintf(val, sizeof val, "< %s >", pref_int("perf_mode", 3) == 3 ? "Auto (max when plugged in)" : PERF_NAMES[pref_int("perf_mode", 3) % 3]); break;
        case SET_GAMEVIEW: {
            static const char *vn[3] = {"< List >", "< Grid >", "< Box art >"};
            snprintf(val, sizeof val, "%s", vn[game_view() % 3]);
            break;
        }
        case SET_AUTOSLEEP: case SET_AUTOSLEEP_AC: {
            int m = i == SET_AUTOSLEEP ? pref_int("ember/auto_sleep", 10) : pref_int("ember/auto_sleep_ac", 0);
            if (m <= 0) snprintf(val, sizeof val, "< Never >"); else snprintf(val, sizeof val, "< %d min >", m);
            break;
        }
        case SET_LOWWARN: {
            int m = pref_int("low_battery", 15);
            if (m <= 0) snprintf(val, sizeof val, "< Off >"); else snprintf(val, sizeof val, "< %d%% >", m);
            break;
        }
        case SET_LOWOFF: {
            int m = pref_int("low_battery_off", 4);
            if (m <= 0) snprintf(val, sizeof val, "< Never >"); else snprintf(val, sizeof val, "< %d%% >", m);
            break;
        }
        case SET_SLEEPOFF: {
            int m = pref_int("sleep_poweroff", 2);
            if (m <= 0) snprintf(val, sizeof val, "< Never >");
            else if (m < 60) snprintf(val, sizeof val, "< %d min on battery >", m);
            else snprintf(val, sizeof val, "< %d h on battery >", m / 60);
            break;
        }
        case SET_NICK: netplay_name(val, sizeof val); break;
        case SET_ART: scrape_status(val, sizeof val); break;
        case SET_CHECK: chk_value(val, sizeof val); break;
        case SET_LIGHTS: snprintf(val, sizeof val, "%s", lights_value()); break;
        case SET_PORTMASTER: pm_status(val, sizeof val); break;
        case SET_PORTUPD: eupd_value(val, sizeof val); break;
        case SET_NETSHARE: share_value(val, sizeof val); break;
        case SET_GET: get_row_status(val, sizeof val); break;
        case SET_STEAMPORT: steamport_row(val, sizeof val); break;
        case SET_SHAREART: snprintf(val, sizeof val, "%s", G.players_pid > 0 ? "Working..." : ""); break;
        case SET_LANG: snprintf(val, sizeof val, "< %s >", LANGS[lang_sel][1]); break;
        case SET_CONFIRM: snprintf(val, sizeof val, "%s", confirm_b ? "< B confirms, A cancels >" : "< A confirms, B cancels >"); break;
        case SET_BOOTLOGO: snprintf(val, sizeof val, "< %s >", BOOTLOGO_NAMES[pref_int("ember/bootlogo", 0) % 3]); break;
        case SET_NIGHT: snprintf(val, sizeof val, "%s", NIGHT_NAMES[pref_int("ember/night", 0) % 3]); break;
        case SET_WARMTH: snprintf(val, sizeof val, "%s", WARMTH_NAMES[pref_int("ember/night_warmth", 1) % 3]); break;
        case SET_COLOR: snprintf(val, sizeof val, "%s", COLOR_NAMES[color_mode()]); break;
        case SET_BATOSD: snprintf(val, sizeof val, "%s", BATOSD_NAMES[(pref_int("battery_osd", 1) % 3 + 3) % 3]); break;
#ifndef EMBER_DESKTOP
        case SET_CARDCHECK: cardcheck_value(val, sizeof val); break;
        case SET_RESET: snprintf(val, sizeof val, "%s", tr("Keeps games, saves and play time")); break;
        case SET_STICKCAL: stickcal_value(val, sizeof val); break;
        case SET_HOTSPOT: snprintf(val, sizeof val, "%s", hotspot_value()); break;
        case SET_DEVNAME: devname_value(val, sizeof val); break;
        case SET_PADLINK: snprintf(val, sizeof val, "%s", tr("USB-C cable or Bluetooth")); break;
        case SET_UPDCHAN: snprintf(val, sizeof val, "< %s >", tr(upd_channel_test() ? "Test" : "Stable")); break;
#endif
        case SET_CHANNELS: snprintf(val, sizeof val, "%s", CHANNEL_NAMES[channels_mode()]); break;
        case SET_NAVSND: snprintf(val, sizeof val, "%s", NAVSND_NAMES[(pref_int("ember/navsnd", 0) % 3 + 3) % 3]); break;
        case SET_SYNC: snprintf(val, sizeof val, "%s", pref_int("save_sync", 0) ? "On  (see About)" : "Off"); break;
        case SET_RECEIVE: snprintf(val, sizeof val, "%s", snd_receive_on() ? "On, ask first" : "Off"); break;
        case SET_CLOUD: cloud_value(val, sizeof val); break;
        case SET_UPDATE: { char v[64]; os_version(v, sizeof v); snprintf(val, sizeof val, "%s", v); break; }
        case SET_REPORT: snprintf(val, sizeof val, "%s", G.report_pid > 0 ? "Saving..." : "Save to the card"); break;
        case SET_KID: snprintf(val, sizeof val, "%s", kid_on() ? "On" : "Off  -  only picked games"); break;
        case SET_MYGAMES: {
            int k = mine_count();
            if (k) snprintf(val, sizeof val, tr("%d picked"), k);
            else snprintf(val, sizeof val, "%s", tr("pick the games you want out"));
            break;
        }
        case SET_KIDGAMES: {
            kg_ensure();
            int k = kg_count("", NULL);
            if (k) snprintf(val, sizeof val, "%d picked", k);
            else snprintf(val, sizeof val, "none yet  -  Kid mode shows Favorites");
            break;
        }
        case SET_PROFILES:
            if (prof_count() < 2) snprintf(val, sizeof val, "%s", "Add players: own saves for each");
            else snprintf(val, sizeof val, "%s  (%d players)", prof_name(), prof_count());
            break;
        case SET_PROFASK: snprintf(val, sizeof val, "< %s >", pref_int("ember/player_ask", 1) ? "At start-up" : "No, keep the last one"); break;
        case SET_ABOUT: {
            int ch, b = battery_percent(&ch);
            if (b >= 0) snprintf(val, sizeof val, "Battery %d%%", b);
            else snprintf(val, sizeof val, OS_NAME);
            break;
        }
        }
        draw_text_fit(val, SCREEN_W - 34, y + 9, tc, 2, 400);
    }
    /* scrollbar, when a section is longer than the screen */
    if (cn > rows) {
        int track = rows * row_h - 8, bar = track * rows / cn;
        int by = y0 + (track - bar) * G.set_top / (cn - rows);
        fill_round(SCREEN_W - 10, y0, 4, track, 2, C_PANEL);
        fill_round(SCREEN_W - 10, by, 4, bar, 2, C_ACCENT2);
    }

    const char *hint = "A  select     B  back";
    if (G.set_sel == SET_BRIGHT || G.set_sel == SET_VOL) hint = "LEFT/RIGHT  adjust (hold to go faster)     B  back";
    else if (G.set_sel == SET_THEME || G.set_sel == SET_TZ || G.set_sel == SET_UPDCHAN || G.set_sel == SET_THEMERAND || G.set_sel == SET_TATE || G.set_sel == SET_TEXTSIZE || G.set_sel == SET_FONT || G.set_sel == SET_PWRHOLD || G.set_sel == SET_TIPS || G.set_sel == SET_CHARGE || G.set_sel == SET_PLUGGED || G.set_sel == SET_DPAD || G.set_sel == SET_GMENU ||
             G.set_sel == SET_FILTER || G.set_sel == SET_INTSCALE || G.set_sel == SET_BORDER || G.set_sel == SET_REWIND || G.set_sel == SET_FFKEYS || G.set_sel == SET_FFSPEED ||
             G.set_sel == SET_PERF || G.set_sel == SET_SLEEPOFF || G.set_sel == SET_LOWWARN || G.set_sel == SET_LOWOFF || G.set_sel == SET_AUTOSLEEP || G.set_sel == SET_AUTOSLEEP_AC || G.set_sel == SET_GAMEVIEW || G.set_sel == SET_BOOTLOGO || G.set_sel == SET_NIGHT || G.set_sel == SET_WARMTH || G.set_sel == SET_LANG || G.set_sel == SET_PREVIEWS || G.set_sel == SET_SAVER || G.set_sel == SET_CONFIRM || G.set_sel == SET_PADS || G.set_sel == SET_SAVERSOUND || G.set_sel == SET_FFSOUND || G.set_sel == SET_STARTSND || G.set_sel == SET_SAVERPICK || G.set_sel == SET_FULLSCREEN || G.set_sel == SET_STYLE || G.set_sel == SET_RUMBLE || G.set_sel == SET_HIDDEN || G.set_sel == SET_QMENU || G.set_sel == SET_BOOTRESUME ||
             G.set_sel == SET_TVLAYOUT || G.set_sel == SET_TVSIZE || G.set_sel == SET_TVPAIR ||
             G.set_sel == SET_COLOR || G.set_sel == SET_BATOSD || G.set_sel == SET_CHANNELS || G.set_sel == SET_NAVSND || G.set_sel == SET_MUSIC) hint = "LEFT/RIGHT  change     B  back";
    else if (G.set_sel == SET_WEB) hint = "A  open (QR code to scan)     B  back";
    else if (G.set_sel == SET_NETSHARE) hint = "A  open (address and password)     B  back";
    else if (G.set_sel == SET_USBPOWER) {
        int hp = usbhub_state();
        hint = hp == 1 ? "A  look for a charger in the hub     LEFT/RIGHT  change     B  back"
             : hp == 2 ? "Charging from the hub's charger     LEFT/RIGHT  change     B  back"
             : hp == 3 ? "Nothing powers the hub: plug a charger into it     LEFT/RIGHT  change     B  back"
             : "Auto: powers a hub, or charges from a charger in it     LEFT/RIGHT  change     B  back";
    }
    else if (G.set_sel == SET_STEAMPORT) hint = "A  your Steam games that can run on an Ember handheld     B  back";
    else if (G.set_sel == SET_RECEIVE) hint = "A  on/off: other Ember devices on this Wi-Fi can offer you games and saves     B  back";
    /* box art downloading: the game it is looking up, as it goes */
    char cur_hint[200];
    if ((G.set_sel == SET_ART || G.set_sel == SET_BZGET) && G.scrape_pid > 0) {
        char cur[160];
        scrape_current(cur, sizeof cur);
        if (cur[0]) { snprintf(cur_hint, sizeof cur_hint, "%s %s", tr("Looking up:"), cur); hint = cur_hint; }
        else hint = "Finding your games on the cards...";
    }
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
    if (DESKTOP || SDL_GetTicks() < next) return;
    next = SDL_GetTicks() + 120;
    if (G.vol_pid > 0) return;              /* our own change is still being applied */
    int v = volume_read();
    if (v != G.volume) { G.volume = v; G.osd_kind = 1; G.osd_until = SDL_GetTicks() + 1500; }
    /* M + volume rocker: ember-padd sets the brightness and saves it */
    char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/brightness_pct", G.data_dir);
    int b = read_int_file(p, -1);
    if (b >= 1 && b <= 100 && G.bright >= 1 && b != G.bright) { G.bright = b; G.osd_kind = 2; G.osd_until = SDL_GetTicks() + 1500; }
}

/* the START menu */
#define NPOWER 4
static void draw_power(void) {
    /* dim whatever is behind */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 170});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    static const char *opts[] = {"Resume", "Sleep", "Reboot", "Power off"};
    static const char *dopts[] = {"Resume", "Switch to Desktop", "Full screen on/off", "Quit Ember"};
    int w = 320, h = 60 + NPOWER * 52, x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2;
    fill_round(x, y, w, h, 20, C_PANEL);
    draw_text(G.f_med, "Menu", SCREEN_W / 2, y + 14, C_ACCENT2, 1, 0);
    for (int i = 0; i < NPOWER; i++) {
        int yy = y + 52 + i * 52;
        hot_add(x + 16, yy, w - 32, 44, i, G.power_sel, A_DOWN, A_UP, 1);
        if (i == G.power_sel) fill_round(x + 16, yy, w - 32, 44, 12, C_ACCENT);
        draw_text(G.f_med, DESKTOP ? dopts[i] : opts[i], SCREEN_W / 2, yy + 8, i == G.power_sel ? C_DARK : C_TEXT, 1, 0);
    }
}

/* ---------- video lifecycle (released while a game runs) ---------- */
static TTF_Font *open_font(int size) {
    TTF_Font *f = TTF_OpenFont(G.font_path, (int)lroundf(size * ui_scale));
    if (!f) fprintf(stderr, "ember: font %s: %s\n", G.font_path, TTF_GetError());
    return f;
}

/* How much finer than laid out text and pictures are made (shapes are always
   drawn at the screen's own resolution). It starts from the graphics: strong
   ones up to 4K's detail (2160 / 480), weaker ones up to 1440p's, stretched
   past that. If drawing still turns out slow here, detail_check() lowers it. */
static float detail_max;
static float detail_cap(void) {
    if (detail_max <= 0) {
#ifdef EMBER_DESKTOP
        detail_max = dk_power() >= 2 ? 4.5f : 3.0f;
        SDL_RendererInfo ri;
        if (G.ren && SDL_GetRendererInfo(G.ren, &ri) == 0 && (ri.flags & SDL_RENDERER_SOFTWARE)) detail_max = 2.25f;
#else
        detail_max = 1.5f;
#endif
        const char *ov = getenv("EMBER_UI_DETAIL");     /* dev aid */
        if (ov && atof(ov) > 0) detail_max = (float)atof(ov);
    }
    return detail_max;
}

/* desktop: lay out for the window's shape, with text as sharp as its pixels */
static void desktop_layout(void) {
    int w = 0, h = 0;
    if (!DESKTOP || !G.ren || SDL_GetRendererOutputSize(G.ren, &w, &h) != 0 || w < 1 || h < 1) return;
    int lw = (SCREEN_H * w / h + 1) & ~1;
    if (lw < 640) lw = 640;              /* narrower: bars above and below */
    if (lw > 1140) lw = 1140;            /* wider than 21:9: bars at the sides */
    float sx = (float)w / lw, sy = (float)h / SCREEN_H, sc = sx < sy ? sx : sy;
    if (sc < 0.5f) sc = 0.5f;
    if (sc > detail_cap()) sc = detail_cap();
    screen_w = list_w = lw;
    SDL_RenderSetLogicalSize(G.ren, SCREEN_W, SCREEN_H);
    if (sc != ui_scale) {
        char font[PATH_LEN];
        snprintf(font, sizeof font, "%s", G.font_path);
        ui_scale = sc;
        tcache_clear();
        icons_clear();                   /* the right size of icon for this scale */
        art_clear();
        fonts_open(font);
    }
}

/* frames that take long to draw (here, past 1440p): one step less detail,
   for as long as Ember is open */
static double draw_ms;
static void detail_check(void) {
    static double sum;
    static int n;
    static Uint32 t0;
    static float seen;
    Uint32 now = SDL_GetTicks();
    if (!DESKTOP || !G.ren || ui_scale <= 2.25f || getenv("EMBER_UI_DETAIL") || seen != ui_scale || !t0) {
        seen = ui_scale; sum = 0; n = 0; t0 = now;   /* the first frames after a change are slow anyway */
        return;
    }
    sum += draw_ms;
    n++;
    if (now - t0 < 3000) return;
    double avg = sum / n;
    sum = 0; n = 0; t0 = now;
    if (avg < 12) return;                            /* a frame on a 60 Hz screen: 16.7 ms */
    detail_max = ui_scale > 3.0f ? 3.0f : 2.25f;
    fprintf(stderr, "ember: drawing a frame takes %.1f ms: less detail (%.2f)\n", avg, detail_max);
    desktop_layout();
}

static void fullscreen_set(int on) {
    G.windowed = !on;
    pref_set_int("ember/fullscreen", on);
    if (!G.win) return;
    SDL_SetWindowFullscreen(G.win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    SDL_ShowCursor(on ? SDL_DISABLE : SDL_ENABLE);
    desktop_layout();
}

/* the panel's mode (pw x ph) decides the layout: lcd_w wide, 480 tall, drawn
   lcd_scale times larger; a portrait panel in a landscape handheld (RG28XX)
   turns the frame. use: the panel is what's shown (not a TV). */
static void panel_fit(int pw, int ph, int use) {
    if (pw <= 0 || ph <= 0) return;
    lcd_pw = pw;
    lcd_ph = ph;
    lcd_turn = 0;
    if (ph > pw) {
        /* the RG28XX: the panel is mounted with its left side up (its
           firmware's "rotation 270"), so the frame is turned a quarter
           anticlockwise: 270 clockwise. DATA/lcd_rotate holding 90 turns it
           the other way, should a panel be mounted the other way round.
           Games started from here (RetroArch, the built-in games) turn their
           picture the same way: EMBER_LCD_ROTATE. */
        char rp[PATH_LEN + 16];
        snprintf(rp, sizeof rp, "%s/lcd_rotate", G.data_dir);
        FILE *rf = fopen(rp, "r");
        int want = 270;
        if (rf) { if (fscanf(rf, "%d", &want) != 1 || (want != 90 && want != 270)) want = 270; fclose(rf); }
        lcd_turn = want;
        if (use) lcd_rot = want;
        int t = pw; pw = ph; ph = t;
    }
    if (ph == SCREEN_H && pw >= 480 && pw <= 1024) { lcd_w = pw; return; }
    /* not 480 tall (the CubeXX's 720x720): the layout closest to its shape,
       at least 640 wide like the RG35XX's, scaled up to fill the panel */
    int lw = (SCREEN_H * pw / ph + 1) & ~1;
    if (lw < 640) lw = 640;
    if (lw > 1024) lw = 1024;
    lcd_w = lw;
    float sc = fminf((float)pw / lw, (float)ph / SCREEN_H);
    if (use && sc > 0.5f) lcd_scale = fminf(sc, 2.0f);
}

/* lcd_rot: everything is drawn into rot_tex, which ren_present() shows turned */
static void rot_up(void) {
    rot_tex = NULL;
    tv_size = hdmi_active() ? pref_int("ember/tv_size", 100) : 100;
    if (tv_size < 80 || tv_size > 100) tv_size = 100;
    if (!lcd_rot && tv_size == 100) return;
    int w = (int)lroundf(SCREEN_W * ui_scale), h = (int)lroundf(SCREEN_H * ui_scale);
    rot_tex = SDL_CreateTexture(G.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h);
    if (rot_tex && SDL_SetRenderTarget(G.ren, rot_tex) == 0) {
        SDL_SetTextureBlendMode(rot_tex, SDL_BLENDMODE_NONE);
        return;
    }
    fprintf(stderr, "ember: can't turn the picture for this panel: %s\n", SDL_GetError());
    if (rot_tex) SDL_DestroyTexture(rot_tex);
    rot_tex = NULL;
    lcd_rot = 0;
    tv_size = 100;
}

/* the window is never given a logical size while the frame is turned: the
   frame (rot_tex) is drawn in layout units at ui_scale, and shown 1:1 */
static void ren_logical(void) {
    if (rot_tex) SDL_RenderSetScale(G.ren, ui_scale, ui_scale);
    else SDL_RenderSetLogicalSize(G.ren, SCREEN_W, SCREEN_H);
}

static void ren_present(void) {
    if (!rot_tex) { SDL_RenderPresent(G.ren); return; }
    int ow = 0, oh = 0, tw = 0, th = 0;
    Uint8 r, g, b, a;
    SDL_GetRenderDrawColor(G.ren, &r, &g, &b, &a);
    SDL_SetRenderTarget(G.ren, NULL);
    SDL_GetRendererOutputSize(G.ren, &ow, &oh);
    SDL_QueryTexture(rot_tex, NULL, NULL, &tw, &th);
    SDL_SetRenderDrawColor(G.ren, 0, 0, 0, 255);
    SDL_RenderClear(G.ren);
    /* turned about its middle, which is the panel's middle; on a TV that
       cuts the edges off, shown smaller in the middle (black round it) */
    if (tv_size < 100) {
        int sw = (int)lroundf(ow * tv_size / 100.0f), sh = (int)lroundf(oh * tv_size / 100.0f);
        float k = fminf((float)sw / tw, (float)sh / th);
        tw = (int)lroundf(tw * k); th = (int)lroundf(th * k);
    }
    SDL_Rect d = {(ow - tw) / 2, (oh - th) / 2, tw, th};
    SDL_RenderCopyEx(G.ren, rot_tex, NULL, &d, lcd_rot, NULL, SDL_FLIP_NONE);
    SDL_RenderPresent(G.ren);
    SDL_SetRenderTarget(G.ren, rot_tex);
    ren_logical();
    SDL_SetRenderDrawColor(G.ren, r, g, b, a);
}

static int video_up(void) {
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "ember: SDL video: %s\n", SDL_GetError());
        return -1;
    }
    Uint32 flags = G.windowed ? SDL_WINDOW_SHOWN : SDL_WINDOW_FULLSCREEN_DESKTOP;
    if (DESKTOP) flags |= SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
    int tw = 0, th = 0, win_w = 1280, win_h = 720;
    if (DESKTOP) {
        const char *sz = getenv("EMBER_SIZE");       /* dev aid: "1920x1080" */
        if (sz) sscanf(sz, "%dx%d", &win_w, &win_h);
    }
    if (!G.windowed && hdmi_active()) tv_mode(&tw, &th);
    if (tw) flags = SDL_WINDOW_FULLSCREEN;          /* a real mode change, to a widescreen mode */
    G.win = SDL_CreateWindow(OS_NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                             tw ? tw : DESKTOP ? win_w : SCREEN_W, th ? th : DESKTOP ? win_h : SCREEN_H, flags);
    if (!G.win && tw) {                              /* the TV refused: as before */
        fprintf(stderr, "ember: %dx%d on the TV: %s\n", tw, th, SDL_GetError());
        tw = th = 0;
        G.win = SDL_CreateWindow(OS_NAME, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, SCREEN_W, SCREEN_H, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
    if (!G.win) { fprintf(stderr, "ember: window: %s\n", SDL_GetError()); return -1; }
    /* the built-in panel's size: from the panel's own mode list, else the
       screen SDL got (EMBER_PANEL=480x640: dev aid, another panel's layout) */
    lcd_rot = 0;
    lcd_scale = 1.0f;
    if (!G.windowed && !DESKTOP) {
        glob_t gp;
        int pw = 0, ph = 0;
        if (getenv("EMBER_PANEL")) {
            if (sscanf(getenv("EMBER_PANEL"), "%dx%d", &pw, &ph) != 2) pw = ph = 0;
        } else if (glob("/sys/class/drm/card*-DSI-*/modes", 0, NULL, &gp) == 0) {
            FILE *mf = fopen(gp.gl_pathv[0], "r");
            if (mf) { if (fscanf(mf, "%dx%d", &pw, &ph) != 2) pw = ph = 0; fclose(mf); }
            globfree(&gp);
        }
        panel_fit(pw, ph, !tw && !hdmi_active());
    }
    if (lcd_rot) {
        char r[8];
        snprintf(r, sizeof r, "%d", lcd_rot);
        setenv("EMBER_LCD_ROTATE", r, 1);
    } else unsetenv("EMBER_LCD_ROTATE");
    if (!tw && !G.windowed && !DESKTOP) {
        SDL_DisplayMode dm;
        if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.h == SCREEN_H && dm.w >= 480 && dm.w <= 1024 && !hdmi_active())
            lcd_w = dm.w;
    }
    /* widescreen TV: a wider layout, same height */
    screen_w = tw && th ? (SCREEN_H * tw / th + 1) & ~1 : LCD_W;
    /* on a TV the text is made finer to match (720p: 1.5 times the panel) */
    if (!DESKTOP) ui_scale = th > SCREEN_H ? fminf((float)th / SCREEN_H, 1.5f) : lcd_scale;
    if (tw) {
        SDL_DisplayMode want = {0, tw, th, 60, NULL}, got;
        if (SDL_GetClosestDisplayMode(0, &want, &got)) SDL_SetWindowDisplayMode(G.win, &got);
    }
    G.ren = SDL_CreateRenderer(G.win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!G.ren) G.ren = SDL_CreateRenderer(G.win, -1, SDL_RENDERER_SOFTWARE);
    if (!G.ren) { fprintf(stderr, "ember: renderer: %s\n", SDL_GetError()); return -1; }
    rot_up();
    ren_logical();
    list_w = SCREEN_W;
    SDL_ShowCursor((DESKTOP && G.windowed) || mouse_seen ? SDL_ENABLE : SDL_DISABLE);
    desktop_layout();
    theme_apply(theme_sel);              /* wallpaper and pictures belong to the renderer */
    return 0;
}

static void video_down(void) {
    tcache_clear();
    art_clear();
    pic_drop_all();
    icons_clear();
    glass_clear();
    if (G.wall) SDL_DestroyTexture(G.wall);
    G.wall = NULL;
    if (rot_tex) SDL_DestroyTexture(rot_tex);
    rot_tex = NULL;
    if (G.ren) SDL_DestroyRenderer(G.ren);
    ren_gen++;                           /* every texture went with it */
    if (G.win) SDL_DestroyWindow(G.win);
    G.ren = NULL;
    G.win = NULL;
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

/* ---------- launching ---------- */
/* systems with a multi-player adapter we can switch on */
static int tap_kind(int sys) {
    const char *core = G.systems[sys].core;
    if (!strcmp(core, "snes9x2010") || (DESKTOP && !strcmp(core, "snes9x"))) return 1;
    if (!strcmp(core, "genesis_plus_gx") && !strcmp(G.systems[sys].id, "md")) return 2;
    if (!strcmp(core, "pcsx_rearmed") || !strcmp(core, "mednafen_psx_hw")) return 3;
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
    if (sl) { *sl = 0; char *s2 = strrchr(dir, '/'); if (s2) { *s2 = 0; pf_mkdir(dir); *s2 = '/'; } pf_mkdir(dir); }
    f = fopen(file, "w");
    if (f) {
        if (buf) fputs(buf, f);
        fprintf(f, "%s = \"%s\"\n", key, val);
        fclose(f);
    }
    free(buf);
}

/* key = val only where the file doesn't have the key yet: a starting value
   the user's own choice (RetroArch's Core Options, saved there) replaces */
static void opt_file_default(const char *file, const char *key, const char *val) {
    FILE *f = fopen(file, "r");
    if (f) {
        char line[1024];
        size_t kl = strlen(key);
        int has = 0;
        while (!has && fgets(line, sizeof line, f)) has = !strncmp(line, key, kl) && (line[kl] == ' ' || line[kl] == '=');
        fclose(f);
        if (has) return;
    }
    opt_file_set(file, key, val, 1);
}

/* The heavier cores' settings that matter most on an H700 (4 Cortex-A53 cores,
   Mali-G31), as starting values only. Option names and values checked against
   the core versions Ember builds (external/package): Mupen64Plus-Next 8623e49,
   Flycast v2.7, DeSmuME 2015 422b688. */
static void h700_core_defaults(const char *core) {
    char opt[PATH_LEN + 64];
    if (DESKTOP) return;
    if (!strcmp(core, "mupen64plus_next")) {
        snprintf(opt, sizeof opt, "%s/Mupen64Plus-Next/Mupen64Plus-Next.opt", G.ra_config_dir);
        opt_file_default(opt, "mupen64plus-43screensize", "320x240");   /* the screen's own size: a quarter of the GPU work of 640x480 */
        opt_file_default(opt, "mupen64plus-FrameDuping", "True");       /* smoother when a game dips below full speed */
    } else if (!strcmp(core, "flycast")) {
        snprintf(opt, sizeof opt, "%s/Flycast/Flycast.opt", G.ra_config_dir);
        opt_file_default(opt, "reicast_enable_dsp", "disabled");        /* Flycast's own low-end default */
        opt_file_default(opt, "reicast_auto_skip_frame", "some");       /* ditto */
        opt_file_default(opt, "reicast_anisotropic_filtering", "off");  /* 4x costs GPU time the 640x480 screen can't show */
    } else if (!strcmp(core, "desmume2015")) {
        snprintf(opt, sizeof opt, "%s/DeSmuME 2015/DeSmuME 2015.opt", G.ra_config_dir);
        opt_file_default(opt, "desmume_num_cores", "4");                /* the 3D renderer on all four cores (default 1) */
        opt_file_default(opt, "desmume_frameskip", "1");
        opt_file_default(opt, "desmume_gfx_edgemark", "disabled");
    }
}

static unsigned col_argb(Col c) { return 0xFF000000u | (unsigned)c.r << 16 | (unsigned)c.g << 8 | c.b; }

/* RetroArch's messages while playing: only the ones worth reading, all in one
   place (bottom left) in the theme's colours and font, sized for the screen,
   instead of pop-ups of several kinds around the picture */
static void write_msg_cfg(FILE *f) {
    static const char *quiet[] = {"autoconfig", "remap_load", "config_override_load", "set_initial_disk", "cheats_applied",
                                  "patch_applied", "refresh_rate", "netplay_extra", "when_menu_is_alive",
                                  "save_state"};          /* also "state saved" from the hotkeys: one switch for both */
    for (size_t i = 0; i < sizeof quiet / sizeof *quiet; i++) fprintf(f, "notification_show_%s = \"false\"\n", quiet[i]);
    fputs("cheevos_visibility_account = \"false\"\ncheevos_visibility_lboard_start = \"false\"\n"
          "cheevos_visibility_lboard_cancel = \"false\"\nmenu_enable_widgets = \"false\"\n", f);
    int h = SCREEN_H;
    SDL_DisplayMode dm;
    if (DESKTOP && SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.h > 0) h = dm.h;
    else if (!DESKTOP && hdmi_active()) { int tw = 0, th = 0; tv_mode(&tw, &th); if (th) h = th; }
    const Theme *t = &THEMES[theme_sel];
    fprintf(f, "video_font_enable = \"true\"\nvideo_font_path = \"%s\"\nvideo_font_size = \"%d.000000\"\n"
               "video_message_pos_x = \"0.030000\"\nvideo_message_pos_y = \"0.040000\"\n"
               "video_message_color = \"%02X%02X%02X\"\nvideo_msg_bgcolor_enable = \"true\"\n"
               "video_msg_bgcolor_red = \"%d\"\nvideo_msg_bgcolor_green = \"%d\"\nvideo_msg_bgcolor_blue = \"%d\"\n"
               "video_msg_bgcolor_opacity = \"0.900000\"\n",
            G.font_path, h / 30 < 22 ? 22 : h / 30, t->text.r, t->text.g, t->text.b, t->panel.r, t->panel.g, t->panel.b);
}

/* menu settings for RetroArch; the RGUI colours go in their own small file */
static void write_menu_cfg(FILE *f) {
    int m = game_menu();
    /* readable on a 3.5" 720x480 screen: RetroArch's own fonts and icons,
       a bigger menu, and a real font for messages and achievement pop-ups */
#ifdef EMBER_DESKTOP
    char as[PATH_LEN];
    if (dk_res("assets", DK_ASSETS, as, sizeof as)) fprintf(f, "assets_directory = \"%s\"\n", as);
    if (dk_res("autoconfig", DK_AUTOCONF, as, sizeof as)) fprintf(f, "joypad_autoconfig_dir = \"%s\"\n", as);
    if (dk_bundled) fprintf(f, "input_joypad_driver = \"udev\"\n");      /* the controller setups we bring are for it */
#else
    /* the Quick Menu is the in-game menu (M, quickmenu.h): only the rows that
       matter in a handheld game, and Close Content goes back to Ember */
    fprintf(f, "quit_on_close_content = \"1\"\n"
               "quick_menu_show_start_recording = \"false\"\nquick_menu_show_start_streaming = \"false\"\n"
               "quick_menu_show_add_to_favorites = \"false\"\nquick_menu_show_add_to_playlist = \"false\"\n"
               "quick_menu_show_set_core_association = \"false\"\nquick_menu_show_reset_core_association = \"false\"\n"
               "quick_menu_show_download_thumbnails = \"false\"\nquick_menu_show_replay = \"false\"\n"
               "quick_menu_show_information = \"false\"\nquick_menu_show_recording = \"false\"\n"
               "quick_menu_show_streaming = \"false\"\nquick_menu_show_save_core_overrides = \"false\"\n"
               "quick_menu_show_save_game_overrides = \"false\"\nquick_menu_show_save_content_dir_overrides = \"false\"\n");
    qr_write_ra(f);                      /* and the rows turned off in Settings */
    fprintf(f, "assets_directory = \"/usr/share/retroarch/assets\"\n"
               "menu_scale_factor = \"1.350000\"\nozone_font_scale_factor_global = \"1.150000\"\n"
               "rgui_internal_upscale_level = \"0\"\n"
               "menu_widget_scale_auto = \"false\"\nmenu_widget_scale_factor = \"1.500000\"\n");
#endif
    if (GAME_MENUS[m].ozone >= 0) {
        fprintf(f, "menu_driver = \"ozone\"\nozone_menu_color_theme = \"%d\"\n", GAME_MENUS[m].ozone);
        return;
    }
    const Theme *t = &THEMES[theme_sel];
    char preset[PATH_LEN];
    if (t->src[0]) snprintf(preset, sizeof preset, "%s", t->src);
    else {
        snprintf(preset, sizeof preset, "%s", RP("/tmp/ember-rgui.cfg"));
        FILE *r = fopen(preset, "w");
        if (r) {
            Col border = col_mix(t->bg, t->accent, 35);
            fprintf(r, "rgui_entry_normal_color = \"0x%08X\"\nrgui_entry_hover_color = \"0x%08X\"\n"
                       "rgui_title_color = \"0x%08X\"\nrgui_bg_dark_color = \"0x%08X\"\nrgui_bg_light_color = \"0x%08X\"\n"
                       "rgui_border_dark_color = \"0x%08X\"\nrgui_border_light_color = \"0x%08X\"\n"
                       "rgui_shadow_color = \"0xFF000000\"\nrgui_particle_color = \"0x%08X\"\n",
                    col_argb(t->text), col_argb(t->accent), col_argb(t->accent2),
                    /* the background a little see-through: the paused game shows behind the menu */
                    (col_argb(t->bg) & 0xFFFFFFu) | 0xD8000000u,
                    (col_argb(col_mix(t->bg, t->text, 4)) & 0xFFFFFFu) | 0xD8000000u, col_argb(border), col_argb(border), col_argb(t->dim));
            fclose(r);
        }
    }
    fprintf(f, "menu_driver = \"rgui\"\nrgui_menu_color_theme = \"0\"\nrgui_menu_theme_preset = \"%s\"\n"
               "rgui_aspect_ratio_lock = \"0\"\nrgui_background_filler_thickness_enable = \"false\"\n"
               "rgui_border_filler_thickness_enable = \"false\"\n", preset);
}

/* not run by RetroArch: a port, or a newer console's own emulator */
static int own_program(int sys) { return !strcmp(G.systems[sys].core, "port") || !strncmp(G.systems[sys].core, "app:", 4); }

/* screen filter: this game's, else the default; 0 = none */
static int filter_path(int sys, const char *rom, char *out, size_t n) {
    int flt = gopt_int(rom, "filter", -1);
    if (flt < 0 || flt >= NFILTERS) flt = pref_int("ember/filter", 0) % NFILTERS;
    out[0] = 0;
    if (own_program(sys)) return 0;
    int have = 0;
    if (flt > 0) {
#ifdef EMBER_DESKTOP
        have = dk_shader(FILTERS[flt].shader, out, n);
#else
        snprintf(out, n, "/usr/share/retroarch/shaders/%s", FILTERS[flt].shader);
        have = file_exists(out);
#endif
        if (!have) out[0] = 0;
    }
    if (game_tint_on()) {                               /* the filter, then the colour filter and night light */
        char base[PATH_LEN * 2];
        snprintf(base, sizeof base, "%s", out);
        if (night_preset(base, out, n)) return 1;
        snprintf(out, n, "%s", base);
    }
    return have;
}

/* ---------- rumble for games with and without it (Settings > Controls > Rumble) ----------
   Native rumble: PlayStation uses DualShock (starts in digital mode for older
   games), N64 inserts a Rumble Pak whenever the game saves on the cartridge
   (or a Controller Pak for the ~220 games that save there; overridable per game
   with X > Controller Pak), GBA turns on Game Boy Player rumble for games made
   with it, and GBC/Dreamcast/Arcade enable their vibration options.
   Added rumble: RetroArch can also rumble when a game's memory changes (the
   rumble_* keys of its cheat files, with cheat_type = 0 so no cheat is applied
   and RetroAchievements hardcore stays allowed). Ember's rumble files live in
   SHARE("rumble/<system id>/<name>.cht"), with DATA/rumble/... checked first. */
#define RUMBLE_OFF 2                    /* pref ember/rumble: 0 on + added, 1 only games with it, 2 off */
static char rumble_db[PATH_LEN];        /* the cheat folder for RetroArch, "" = its own */

static int rumble_eff(const char *rom) {
    int g = rom ? gopt_int(rom, "rumble", -1) : -1;
    int m = g >= 0 && g <= 2 ? g : pref_int("ember/rumble", 0);
    return (m % 3 + 3) % 3;
}

/* N64 games from mupen64plus.ini with SaveType=None and Mempak=Yes: they need
   a Controller Pak in port 1 to save in-game; all other N64 games save on the
   cartridge (EEPROM/SRAM/FlashRAM) and get a Rumble Pak automatically. */
static const char *const N64_MEMPAK_KEYS[] = {
    "007theworldisnotenough", "64oozumou2", "abugslife", "aidynchroniclesthefirstmage", "allstarbaseball2000",
    "allstarbaseball2001", "allstarbaseball99", "armorinesprojectswarm", "armymenaircombat", "armymensargesheroes",
    "armymensargesheroes2", "asteroidshyper64", "automobililamborghini", "bassmasters2000", "battletanx",
    "battletanxglobalassault", "battlezoneriseoftheblackdogs", "beetleadventureracing", "biofreaks",
    "bluesbrothers2000", "bottomofthe9th", "brunswickcircuitprobowling", "buckbumble", "bugslifea",
    "bustamove2arcadeedition", "bustamove3dx", "bustamove99", "californiaspeed", "carmageddon64", "castlevania",
    "castlevanialegacyofdarkness", "chameleontwist2", "cybertiger", "deadlyarts", "destructionderby64",
    "disneysdonaldduckgoinquackers", "disneystarzan", "donaldduckquackattack", "doom64", "doom64completeedition",
    "dualheroes", "dukenukem64", "dukenukemzer0h0ur", "ecwhardcorerevolution", "eltalemonsters", "extremeg",
    "extremegxg2", "f1poleposition64", "f1racingchampionship", "fifa99", "fifaroadtoworldcup98", "fifaroadtoworldcup98worldcuphenomichi",
    "fifasoccer64", "fightingforce64", "flyingdragon", "forsaken64", "foxsportscollegehoops99", "ganbaregoemonneomomoyamabakufunoodori",
    "gaspfightersnextream", "gauntletlegends", "gex3deepcovergecko", "gex64enterthegecko", "goemonsgreatadventure",
    "goldennugget64", "herculesthelegendaryjourneys", "hexen", "hiryuunokentwin", "holymagiccentury",
    "hotwheelsturboracing", "hsvadventureracing", "humangrandprixnewgeneration", "hybridheaven", "hydrothunder",
    "hyperolympicsinnagano64", "iggykunnoburaburapoyon", "iggysreckinballs", "internationalsuperstarsoccer2000",
    "internationalsuperstarsoccer64", "internationalsuperstarsoccer98", "internationaltrackandfield2000",
    "internationaltrackandfieldsummergames", "internationaltrackfield2000", "internationaltrackfieldsummergames",
    "jeremymcgrathsupercross2000", "johnromerosdaikatana", "kinghill64extremesnowboarding", "knockoutkings2000",
    "legoracers", "maddenfootball64", "maddennfl2000", "maddennfl2001", "maddennfl2002", "maddennfl99",
    "miahammsoccer64", "michaelowenswls2000", "micromachines64turbo", "midwaysgreatestarcadehitsvolume1",
    "mikepiazzasstrikezone", "milosastrolanes", "mortalkombat4", "mortalkombatmythologiessubzero", "mspacmanmazemadness",
    "mysticalninja2starringgoemon", "mysticalninjastarringgoemon", "naganowinterolympics98", "namcomuseum64",
    "nascar2000", "nascar99", "nbahangtime", "nbainthezone2", "nbainthezone2000", "nbainthezone98",
    "nbainthezone99", "nbajam2000", "nbajam99", "nbalive2000", "nbalive99", "nbapro98", "nbapro99",
    "nbashowtimenbaonnbc", "nflblitz", "nflblitz2000", "nflblitz2001", "nflblitzspecialedition", "nflquarterbackclub2000",
    "nflquarterbackclub2001", "nflquarterbackclub98", "nflquarterbackclub99", "nhl99", "nhlbladesofsteel99",
    "nhlbreakaway98", "nhlbreakaway99", "nhlpro99", "nightmarecreatures", "nuclearstrike64", "offroadchallenge",
    "olympichockeynagano98", "operationwinback", "paperboy", "polarissnocross", "powerrangerslightspeedrescue",
    "puzzlebobble64", "quake64", "quakeii", "quest64", "racingsimulation2", "rampage2universaltour",
    "rampageworldtour", "ratattack", "rayman2thegreatescape", "razorfreestylescooter", "ready2rumbleboxing",
    "ready2rumbleboxinground2", "revolt", "roadrash64", "roadsterstrophy", "robotron64", "rugratsinparisthemovie",
    "rush2extremeracingusa", "sanfranciscorush2049", "sanfranciscorushextremeracing", "scars", "scoobydooclassiccreepcapers",
    "sdhiryuunokendensetsu", "shadowgate64trialsofthefourtowers", "shadowman", "snobowkids", "snowboardkids",
    "southpark", "southparkrally", "spaceinvaders", "spiderman", "stuntracer64", "superbowling", "supercross2000",
    "superman", "superspeedrace64", "tgrally2", "tokisorasenshiturok", "tomclancysrainbowsix", "tonictrouble",
    "tonyhawksproskater", "tonyhawksproskater2", "tonyhawksproskater3", "topgearhyperbike", "topgearrally",
    "topgearrally2", "toystory2buzzleclairalarescousse", "toystory2buzzlightyeartotherescue", "toystory2captainbuzzlightyearaufrettungsmission",
    "tripleplay2000", "turok2seedsofevil", "turok3shadowofoblivion", "turokdinosaurhunter", "turoklegendendesverlorenenlandes",
    "turokragewars", "twistededgeextremesnowboarding", "vigilante8", "vigilante82ndoffence", "vigilante82ndoffense",
    "violencekillerturoknewgeneration", "virtualchess64", "virtualpool64", "vnes64galaga", "vnes64mario",
    "waynegretzkys3dhockey", "waynegretzkys3dhockey98", "wcwbackstageassault", "wcwmayhem", "wcwnitro",
    "wcwvsnwoworldtour", "wetrix", "winback", "winbackcovertoperations", "wipeout64", "wonderprojectj2koruronomorinojozet",
    "worldcup98", "worlddriverchampionship", "wwfattitude", "wwfwarzone", "xenawarriorprincessthetalismanoffate",
    "xenocrisis",
};
static int n64_needs_mempak(const char *rom) {
    char key[128];
    players_key(rom, key, sizeof key);
    if (!key[0]) return 0;
    int lo = 0, hi = (int)(sizeof N64_MEMPAK_KEYS / sizeof *N64_MEMPAK_KEYS) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcmp(key, N64_MEMPAK_KEYS[mid]);
        if (!c) return 1;
        if (c < 0) hi = mid - 1; else lo = mid + 1;
    }
    return 0;
}
/* gopt "pak": 0 auto, 1 rumble, 2 memory, 3 transfer */
static const char *n64_pak1(const char *rom, int rmb) {
    int p = rom ? gopt_int(rom, "pak", 0) : 0;
    if (p == 1) return rmb ? "rumble" : "none";
    if (p == 2) return "memory";
    if (p == 3) return "transfer";
    if (n64_needs_mempak(rom)) return "memory";
    return rmb ? "rumble" : "none";
}

/* GBA games built with Game Boy Player rumble (mgba_force_gbp = ON) */
static int gba_has_gbp_rumble(const char *rom) {
    static const char *const GBP[] = {
        "apotris", "goodboygalaxy", "konjikinogashbellunareyuujounozakeru",
        "marioandluigisuperstarsaga", "marioluigirpg", "marioluigisuperstarsaga",
        "pokemonpinballrubyandsapphire", "pokemonpinballrubysapphire", "sennenkazoku",
        "shikakuiatamoomarukusuruadvancekanjikeisan", "shikakuiatamoomarukusuruadvancekokugosansuurikahen",
        "summonnightcraftswordmonogatari", "summonnightcraftswordmonogatari2",
        "summonnightcraftswordmonogatarihajimarinishi", "summonnightswordcraftstory",
        "summonnightswordcraftstory2", "supermarioadvance4", "supermarioadvance4supermariobros3",
        "zatchbellelectricarena", NULL
    };
    char key[128];
    players_key(rom, key, sizeof key);
    for (int i = 0; GBP[i]; i++) if (!strcmp(key, GBP[i])) return 1;
    return 0;
}

static const char *REGION_WORDS[] = {"USA", "Europe", "Japan", "World", "Asia", "Australia", "Korea", "Brazil", "Canada", "China",
                                     "France", "Germany", "Italy", "Spain", "Netherlands", "Sweden", "UK", NULL};

/* does the file's release (its "(USA)"-style tags) match "USA, Europe"? */
static int rumble_region_ok(const char *base, const char *allowed) {
    int tagged = 0;
    for (const char *o = strchr(base, '('); o; o = strchr(o + 1, '(')) {
        const char *c = strchr(o, ')');
        if (!c) break;
        char tag[128];
        snprintf(tag, sizeof tag, "%.*s", (int)(c - o - 1), o + 1);
        char *sv1 = NULL, *sv2 = NULL;
        for (char *w = strtok_r(tag, ", ", &sv1); w; w = strtok_r(NULL, ", ", &sv1))
            for (int k = 0; REGION_WORDS[k]; k++)
                if (!strcmp(w, REGION_WORDS[k])) {
                    tagged = 1;
                    char a[160];
                    snprintf(a, sizeof a, "%s", allowed);
                    for (char *x = strtok_r(a, ", ", &sv2); x; x = strtok_r(NULL, ", ", &sv2)) if (!strcmp(x, w)) return 1;
                }
    }
    return !tagged;
}

static int rumble_copy_for_core(FILE *in, const char *db, const char *core, const char *name) {
    if (!core || !core[0] || strchr(core, '/')) return 0;
    char p[PATH_LEN * 2];
    snprintf(p, sizeof p, "%s/%s", db, core);
    pf_mkdir(p);
    snprintf(p, sizeof p, "%s/%s/%s.cht", db, core, name);
    FILE *out = fopen(p, "w");
    if (!out) return 0;
    rewind(in);
    size_t n;
    char buf[4096];
    while ((n = fread(buf, 1, sizeof buf, in)) > 0) fwrite(buf, 1, n, out);
    fclose(out);
    return 1;
}

static int rumble_write_specs(const char *specs, const char *db, const char *core, const char *name) {
    if (!core || !core[0] || strchr(core, '/')) return 0;
    char p[PATH_LEN * 2];
    snprintf(p, sizeof p, "%s/%s", db, core);
    pf_mkdir(p);
    snprintf(p, sizeof p, "%s/%s/%s.cht", db, core, name);
    FILE *out = fopen(p, "w");
    if (!out) return 0;
    char copy[2048];
    snprintf(copy, sizeof copy, "%s", specs);
    int count = 0;
    for (const char *q = specs; *q; q++) if (*q == ';') count++;
    count++;
    fprintf(out, "cheats = %d\n", count);
    int idx = 0;
    char *sv = NULL;
    for (char *tok = strtok_r(copy, ";", &sv); tok; tok = strtok_r(NULL, ";", &sv)) {
        unsigned addr = 0, sz = 3, be = 0, rt = 4, pt = 0, ps = 42000, pd = 160, ss = 28000, sd = 240;
        char desc[96] = "Rumble";
        if (sscanf(tok, "%x:%u:%u:%u:%u:%u:%u:%u:%u:%95[^\r\n]", &addr, &sz, &be, &rt, &pt, &ps, &pd, &ss, &sd, desc) < 9) continue;
        fprintf(out, "\ncheat%d_desc = \"%s\"\ncheat%d_enable = true\ncheat%d_handler = 1\n"
                     "cheat%d_address = 0x%X\ncheat%d_memory_search_size = %u\ncheat%d_big_endian = %s\n"
                     "cheat%d_cheat_type = 0\ncheat%d_rumble_type = %u\ncheat%d_rumble_port = %u\n"
                     "cheat%d_rumble_primary_strength = %u\ncheat%d_rumble_primary_duration = %u\n"
                     "cheat%d_rumble_secondary_strength = %u\ncheat%d_rumble_secondary_duration = %u\n",
                idx, desc, idx, idx, idx, addr, idx, sz, idx, be ? "true" : "false",
                idx, idx, rt, idx, pt, idx, ps, idx, pd, idx, ss, idx, sd);
        idx++;
    }
    fclose(out);
    if (!idx) { unlink(p); return 0; }
    return 1;
}

static int rumble_find_tsv(const char *tsv, const char *key, const char *base, char *specs, size_t sn) {
    FILE *f = fopen(tsv, "r");
    if (!f) return 0;
    size_t kl = strlen(key);
    char line[2304];
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || strncmp(line, key, kl) || line[kl] != '\t') continue;
        line[strcspn(line, "\r\n")] = 0;
        char *r = line + kl + 1, *t = strchr(r, '\t');
        if (!t) continue;
        *t = 0;
        if (r[0] && !rumble_region_ok(base, r)) continue;
        snprintf(specs, sn, "%s", t + 1);
        fclose(f);
        return specs[0] != 0;
    }
    fclose(f);
    return 0;
}

static void rumble_link_db(const char *db) {
    const char *real = file_exists("/usr/share/retroarch/cheats") ? "/usr/share/retroarch/cheats" : "/usr/share/libretro/cheats";
    pf_mkdir(db);
#ifndef _WIN32
    DIR *d = opendir(real);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d))) {
            if (e->d_name[0] == '.') continue;
            char from[PATH_LEN], to[PATH_LEN * 2];
            snprintf(from, sizeof from, "%s/%s", real, e->d_name);
            snprintf(to, sizeof to, "%s/%s", db, e->d_name);
            if (symlink(from, to) < 0 && errno != EEXIST) { /* the database just isn't browsable */ }
        }
        closedir(d);
    }
#else
    (void)real;
#endif
}

static void rumble_prepare(int sys, const char *rom) {
    rumble_db[0] = 0;
    if (rumble_eff(rom) != 0) return;
    const char *sid = G.systems[sys].id;
    /* N64 games with a native Rumble Pak in port 1 already have built-in rumble */
    if (!strcmp(sid, "n64") && !strcmp(n64_pak1(rom, 1), "rumble")) return;
    char key[128], prof[PATH_LEN + 300];
    players_key(rom, key, sizeof key);
    if (!key[0]) return;
    const char *base = strrchr(rom, '/');
    base = base ? base + 1 : rom;
    const char *sys_lib = core_libname(G.systems[sys].core);
    char db_buf[PATH_LEN + 64], name[512];
    const char *db = "/run/ember-cheats";
    if (DESKTOP) {
        char rdir[PATH_LEN + 32];
        snprintf(rdir, sizeof rdir, "%s/retroarch", G.data_dir);
        pf_mkdir(G.data_dir);
        pf_mkdir(rdir);
        snprintf(db_buf, sizeof db_buf, "%s/retroarch/cheats-rumble", G.data_dir);
        db = db_buf;
    }
    snprintf(name, sizeof name, "%s", base);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;

    snprintf(prof, sizeof prof, "%s/rumble/%s/%s.cht", G.data_dir, sid, key);
    if (!file_exists(prof)) snprintf(prof, sizeof prof, "%s%s/%s.cht", SHARE("rumble/"), sid, key);
    FILE *in = fopen(prof, "r");
    if (in) {
        char line[512], core[128] = "", regions[160] = "";
        while (fgets(line, sizeof line, in) && line[0] == '#') {
            line[strcspn(line, "\r\n")] = 0;
            if (!strncmp(line, "# core: ", 8)) snprintf(core, sizeof core, "%s", line + 8);
            if (!strncmp(line, "# regions: ", 11)) snprintf(regions, sizeof regions, "%s", line + 11);
        }
        const char *use_core = core[0] ? core : sys_lib;
        if (!use_core || strchr(use_core, '/') || (regions[0] && !rumble_region_ok(base, regions))) { fclose(in); return; }
        rumble_link_db(db);
        int ok = rumble_copy_for_core(in, db, use_core, name);
        if (sys_lib && strcmp(sys_lib, use_core)) ok |= rumble_copy_for_core(in, db, sys_lib, name);
        fclose(in);
        if (!ok) return;
        snprintf(rumble_db, sizeof rumble_db, "%s", db);
        fprintf(stderr, "ember: rumble added from %s\n", prof);
        return;
    }

    if (!sys_lib) return;
    const char *alt = !strcmp(sid, "neogeo") || !strcmp(sid, "arcade") ? "fbneo" : !strcmp(sid, "ngp") ? "ngpc" : NULL;
    char specs[2048] = "";
    const char *ids[2] = {sid, alt};
    for (int i = 0; i < 2 && ids[i] && !specs[0]; i++) {
        snprintf(prof, sizeof prof, "%s/rumble/%s.tsv", G.data_dir, ids[i]);
        if (!rumble_find_tsv(prof, key, base, specs, sizeof specs)) {
            snprintf(prof, sizeof prof, "%s%s.tsv", SHARE("rumble/"), ids[i]);
            rumble_find_tsv(prof, key, base, specs, sizeof specs);
        }
    }
    if (!specs[0]) return;
    rumble_link_db(db);
    if (!rumble_write_specs(specs, db, sys_lib, name)) return;
    snprintf(rumble_db, sizeof rumble_db, "%s", db);
    fprintf(stderr, "ember: rumble added from %s (%s)\n", prof, key);
}

/* NES Arkanoid: FCEUmm plugs in its paddle by itself (port 2, or the
   Famicom's expansion port), which only a mouse moves, and then the game
   ignores the controller. No mouse on a handheld: a plain gamepad and an empty
   port. (On the command line: RetroArch reads input_libretro_device_pN only
   from .rmp files, not from its settings or the launch cfg.) */
static int nes_paddle_game(int sys, const char *rom) {
    const char *b = strrchr(rom, '/');
    return !DESKTOP && !strcmp(G.systems[sys].core, "fceumm") && strcasestr(b ? b + 1 : rom, "arkanoid");
}

static void write_launch_cfg(int sys, const char *rom, const Net *net, const char *cfg) {
    int tap = tap_mode(sys, rom), kind = tap_kind(sys);
    int rmb = rumble_eff(rom) != RUMBLE_OFF;
    int is_psx = !strcmp(G.systems[sys].core, "pcsx_rearmed") || !strncmp(G.systems[sys].core, "mednafen_psx", 12);
    /* PlayStation DualShock (517) starts in digital mode so older PS1 games stay
       happy while DualShock games get native vibration */
    int p1 = is_psx ? 517 : 1, p2 = is_psx ? 517 : 1;     /* RETRO_DEVICE_JOYPAD or DualShock */
    if (kind == 1 && tap) p2 = (1 << 8) | 1;               /* SNES Multitap in port 2 */
    if (kind == 2 && tap == 1) p1 = (6 << 8) | 1;          /* Team Player in port 1 */
    if (kind == 2 && tap == 2) p1 = (4 << 8) | 1;          /* EA 4-Way Play */
#ifdef EMBER_DESKTOP
    if (!strcmp(G.systems[sys].core, "mednafen_psx_hw")) {
        char opt[PATH_LEN + 64];
        snprintf(opt, sizeof opt, "%s/Beetle PSX HW/Beetle PSX HW.opt", G.ra_config_dir);
        opt_file_set(opt, "beetle_psx_hw_enable_multitap_port1", tap ? "enabled" : "disabled", 1);
        opt_file_set(opt, "beetle_psx_hw_internal_resolution", dk_power() > 1 ? "4x" : "2x", 1);
        opt_file_set(opt, "beetle_psx_hw_analog_toggle", "enabled", 1);
        kind = 0;
    }
    if (!strncmp(G.systems[sys].core, "melonds", 7)) {
        /* the stylus: the mouse, or the right stick with a controller */
        char opt[PATH_LEN + 64];
        snprintf(opt, sizeof opt, "%s/melonDS/melonDS.opt", G.ra_config_dir);
        opt_file_set(opt, "melonds_touch_mode", dk_kind == 5 ? "Mouse" : "Joystick", 1);
    }
#endif
    if (kind == 3) {
        /* PlayStation multitap is a core option: per-game options file */
        const char *b = strrchr(rom, '/');
        char name[256], opt[PATH_LEN + 300];
        snprintf(name, sizeof name, "%s", b ? b + 1 : rom);
        char *dot = strrchr(name, '.');
        if (dot) *dot = 0;
        snprintf(opt, sizeof opt, "%s/PCSX-ReARMed/%s.opt", G.ra_config_dir, name);
        opt_file_set(opt, "pcsx_rearmed_multitap", tap ? "port 1" : "disabled", tap);
        /* a game's own options file is used instead of the core's: same fix there */
        opt_file_set(opt, "pcsx_rearmed_gpu_thread_rendering", "disabled", 0);
        opt_file_set(opt, "pcsx_rearmed_drc_thread", "disabled", 0);
        opt_file_set(opt, "pcsx_rearmed_vibration", rmb ? "enabled" : "disabled", 0);
    }
    if (kind == 3 || !strcmp(G.systems[sys].core, "pcsx_rearmed")) {
        char opt[PATH_LEN + 64], dir[PATH_LEN + 32];
        snprintf(dir, sizeof dir, "%s/PCSX-ReARMed", G.ra_config_dir);
        pf_mkdir(G.ra_config_dir);
        pf_mkdir(dir);
        snprintf(opt, sizeof opt, "%s/PCSX-ReARMed.opt", dir);
        if (!DESKTOP) {
            /* the emulator's GPU and dynarec threads never hand RetroArch a frame on
               this device (the screen stays on the launcher): keep them off */
            opt_file_set(opt, "pcsx_rearmed_gpu_thread_rendering", "disabled", 1);
            opt_file_set(opt, "pcsx_rearmed_drc_thread", "disabled", 1);
        }
        opt_file_set(opt, "pcsx_rearmed_vibration", rmb ? "enabled" : "disabled", 1);
    }
    h700_core_defaults(G.systems[sys].core);
    /* widescreen on a widescreen TV, and native rumble paks/cartridges per core */
    {
        int tw = 0, th = 0;
        if (hdmi_active()) tv_mode(&tw, &th);
        int wide = tw > 0;
        const char *core = G.systems[sys].core;
        char opt[PATH_LEN + 64];
        if (!strcmp(core, "mupen64plus_next")) {
            snprintf(opt, sizeof opt, "%s/Mupen64Plus-Next/Mupen64Plus-Next.opt", G.ra_config_dir);
            opt_file_set(opt, "mupen64plus-aspect", wide ? "16:9 adjusted" : "4:3", 1);
            opt_file_set(opt, "mupen64plus-pak1", n64_pak1(rom, rmb), 1);
            const char *mpak = rmb ? "rumble" : "none";
            opt_file_set(opt, "mupen64plus-pak2", mpak, 1);
            opt_file_set(opt, "mupen64plus-pak3", mpak, 1);
            opt_file_set(opt, "mupen64plus-pak4", mpak, 1);
        }
        if (!strcmp(core, "flycast")) {
            snprintf(opt, sizeof opt, "%s/Flycast/Flycast.opt", G.ra_config_dir);
            opt_file_set(opt, "reicast_widescreen_hack", wide ? "enabled" : "disabled", 1);
            const char *dc_vib = rmb ? "Purupuru" : "None";
            opt_file_set(opt, "reicast_device_port1_slot2", dc_vib, 1);
            opt_file_set(opt, "reicast_device_port2_slot2", dc_vib, 1);
            opt_file_set(opt, "reicast_device_port3_slot2", dc_vib, 1);
            opt_file_set(opt, "reicast_device_port4_slot2", dc_vib, 1);
        }
        if (!strcmp(core, "mgba")) {
            snprintf(opt, sizeof opt, "%s/mGBA/mGBA.opt", G.ra_config_dir);
            opt_file_set(opt, "mgba_force_gbp", (rmb && gba_has_gbp_rumble(rom)) ? "ON" : "OFF", 1);
        }
        if (!strcmp(core, "gambatte")) {
            snprintf(opt, sizeof opt, "%s/Gambatte/Gambatte.opt", G.ra_config_dir);
            opt_file_set(opt, "gambatte_rumble_level", rmb ? "10" : "0", 1);
        }
    }
    char nick[64];
    netplay_name(nick, sizeof nick);
    for (char *c = nick; *c; c++) if (*c == '"' || *c == '\\') *c = '_';
    FILE *f = fopen(cfg, "w");
    if (!f) return;
    fprintf(f, "input_max_users = \"5\"\n");
#ifdef EMBER_DESKTOP
    dk_write_dirs(f);
#endif
    if (!DESKTOP) {
        /* who's playing (profiles.h): their saves and states. Always written:
           RetroArch keeps the last ones in retroarch.cfg when it closes */
        char sd[PATH_LEN];
        prof_saves_dir(sd, sizeof sd);
        pf_mkdirs(sd);
        fprintf(f, "savefile_directory = \"%s\"\nsavestate_directory = \"%s\"\n", sd, sd);
    }
    if (!DESKTOP) {
        /* players 1-4 are ember-padd's virtual pads, told apart by product id
           (each controller on the Controllers screen plays on its player's) */
        unsigned vid = 0, pid = 0;
        FILE *idf = fopen("/run/ember-pad-ids", "r");
        int have = idf && fscanf(idf, "%x %x", &vid, &pid) == 2;
        if (idf) fclose(idf);
        /* player N on pad N to begin with: RetroArch keeps the numbers it
           shuffled in the last game */
        for (int k = 0; k < 5; k++) fprintf(f, "input_player%d_joypad_index = \"%d\"\n", k + 1, k);
        if (have)
            for (int k = 0; k < 4; k++)
                fprintf(f, "input_player%d_device_reservation_type = \"2\"\ninput_player%d_reserved_device = \"%04x:%04x \"\n",
                        k + 1, k + 1, vid, (pid + (unsigned)k) & 0xffff);
        else fprintf(f, "input_player1_device_reservation_type = \"1\"\n"
                        "input_player1_reserved_device = \"H700 Gamepad\"\n");
    }
    fprintf(f, "input_libretro_device_p1 = \"%d\"\ninput_libretro_device_p2 = \"%d\"\n"
               "input_libretro_device_p3 = \"%d\"\ninput_libretro_device_p4 = \"%d\"\n"
               "menu_swap_ok_cancel_buttons = \"%s\"\n"     /* same confirm button as the launcher */
               "netplay_nickname = \"%s\"\n"
               "netplay_public_announce = \"%s\"\n"
               "netplay_use_mitm_server = \"%s\"\n",
            p1, p2, is_psx ? 517 : 1, is_psx ? 517 : 1,
            confirm_b ? "true" : "false", nick, net && net->mode == NET_HOST_INTERNET ? "true" : "false",
            net && net->mode == NET_HOST_INTERNET ? "true" : "false");
    write_menu_cfg(f);
    write_msg_cfg(f);
    fprintf(f, "user_language = \"%s\"\n", LANGS[lang_sel][2]);
    {
        /* rumble: off for this/every game, or this game's rumble file (rumble_prepare);
           always write cheat_database_path so config_save_on_exit never leaves a stale one */
        const char *def_db = !DESKTOP || file_exists("/usr/share/retroarch/cheats") ? "/usr/share/retroarch/cheats"
                           : file_exists("/usr/share/libretro/cheats") ? "/usr/share/libretro/cheats" : ":/cheats";
        fprintf(f, "input_rumble_gain = \"%d\"\ncheat_database_path = \"%s\"\n",
                rmb ? 100 : 0, rumble_db[0] ? rumble_db : def_db);
    }
    fprintf(f, "stdin_cmd_enable = \"true\"\n");
    /* a picture beside every save state (the save lists, the game switcher);
       always written, as a "false" kept in retroarch.cfg would stop them all */
    fprintf(f, "savestate_thumbnail_enable = \"true\"\n");
    /* Kid mode: RetroArch's menu without its settings (written every time,
       so it is off again once Kid mode is) */
    fprintf(f, "kiosk_mode_enable = \"%s\"\n", kid_on() ? "true" : "false");          /* volume messages from ember-hwd; on a computer, the controller shortcuts */
    /* on a computer Ember sends the Home button's "menu" itself (desktop.h),
       for every kind of pad alike: the button RetroArch's own pad profiles give
       it (most of them do) is moved out of reach, or the menu would open and
       close again on the same press */
    if (DESKTOP) fprintf(f, "input_menu_toggle_btn = \"999\"\ninput_menu_toggle_axis = \"nul\"\n");
    /* Ember's one QUIT (M's menu, the manual, M + START, the TV unplugged) ends
       the game: RetroArch would only say "press again to quit", unseen when its
       screen is the one that is gone */
    fprintf(f, "quit_press_twice = \"false\"\n");
    write_binds(f, sys, rom);
    if (!strcmp(G.systems[sys].core, "desmume2015")) {
        /* the stylus: an on-screen pointer moved by the (d-pad driven) right stick */
        char opt[PATH_LEN + 64];
        snprintf(opt, sizeof opt, "%s/DeSmuME 2015/DeSmuME 2015.opt", G.ra_config_dir);
        char dir[PATH_LEN + 32];
        snprintf(dir, sizeof dir, "%s/DeSmuME 2015", G.ra_config_dir);
        pf_mkdir(G.ra_config_dir);
        pf_mkdir(dir);
        opt_file_set(opt, "desmume_pointer_device_r", "emulated", 1);
        opt_file_set(opt, "desmume_pointer_colour", "white", 1);
    }
    char shader[PATH_LEN * 2];
    const System *sy = &G.systems[sys];
    /* the filter itself goes on the command line (see launch_net): RetroArch no
       longer reads one from its settings */
    int on = filter_path(sys, rom, shader, sizeof shader);
    if (on && DESKTOP) fprintf(f, "video_driver = \"gl\"\n");               /* the filters are GLSL */
    fprintf(f, "video_shader_enable = \"%s\"\n", on ? "true" : "false");
    fprintf(f, "rewind_enable = \"%s\"\n", pref_int("ember/rewind", 1) && rewind_ok(sy) ? "true" : "false");
    /* X > Start over: from the game's beginning (the in-game saves are kept;
       closing it makes a new resume point as usual) */
    if (no_resume) { fprintf(f, "savestate_auto_load = \"false\"\n"); no_resume = 0; }
    /* fast-forward speed (Settings > Fast-forward speed, 2x unless changed; 0 =
       as fast as it goes); its sound (Settings > Fast-forward sound): 0 normal pitch
       (RetroArch skips bits to keep up), 1 sped up (higher and faster), 2 muted */
    int ffs = pref_int("ember/ff_sound", 0) % 3;
    fprintf(f, "fastforward_ratio = \"%d.000000\"\naudio_fastforward_speedup = \"%s\"\naudio_fastforward_mute = \"%s\"\n",
            ff_speed_now(), ffs == 1 ? "true" : "false", ffs == 2 ? "true" : "false");
    /* handhelds: SELECT + R2 is ember-padd's (the speeds, said outright);
       RetroArch's own toggle on it fired too when R2 went down a moment
       before SELECT, and turned fast-forward off behind Ember's back */
    if (!DESKTOP) fprintf(f, "input_toggle_fast_forward_btn = \"nul\"\n");
    SDL_Rect bz;
    char ovl[PATH_LEN];
    int fit = picture_fit(), tvw = 0, tvh = 0;
    if (hdmi_active()) tv_mode(&tvw, &tvh);
    if (DESKTOP) fprintf(f, "video_fullscreen = \"%s\"\n", G.windowed ? "false" : "true");
    /* on the TV the game goes in a widescreen mode, with its own shape
       (0 = the screen's current mode) */
    fprintf(f, "video_fullscreen_x = \"%d\"\nvideo_fullscreen_y = \"%d\"\n", tvw, tvh);
    int custom = 0;
    if (fit == 2 && !hdmi_active()) {
        fprintf(f, "input_overlay_enable = \"false\"\nvideo_scale_integer = \"false\"\nvideo_aspect_ratio_auto = \"false\"\naspect_ratio_index = \"24\"\n");
    } else if (bezel_overlay(sys, rom, ovl, sizeof ovl, &bz)) {
        custom = 1;
        fprintf(f, "video_scale_integer = \"false\"\nvideo_aspect_ratio_auto = \"false\"\naspect_ratio_index = \"23\"\n"
                   "custom_viewport_x = \"%d\"\ncustom_viewport_y = \"%d\"\ncustom_viewport_width = \"%d\"\ncustom_viewport_height = \"%d\"\n"
                   "input_overlay_enable = \"true\"\ninput_overlay = \"%s\"\ninput_overlay_opacity = \"1.000000\"\n"
                   "input_overlay_hide_in_menu = \"true\"\ninput_overlay_auto_scale = \"false\"\ninput_overlay_show_inputs = \"0\"\n",
                bz.x, bz.y, bz.w, bz.h, ovl);
    } else if (tv_game_viewport(sys, tvw, tvh, &bz)) {     /* Settings > TV > Picture size (tv.h) */
        custom = 1;
        fprintf(f, "input_overlay_enable = \"false\"\nvideo_scale_integer = \"false\"\nvideo_aspect_ratio_auto = \"false\"\naspect_ratio_index = \"23\"\n"
                   "custom_viewport_x = \"%d\"\ncustom_viewport_y = \"%d\"\ncustom_viewport_width = \"%d\"\ncustom_viewport_height = \"%d\"\n",
                bz.x, bz.y, bz.w, bz.h);
    } else {
        fprintf(f, "input_overlay_enable = \"false\"\nvideo_aspect_ratio_auto = \"true\"\naspect_ratio_index = \"22\"\nvideo_scale_integer = \"%s\"\n",
                fit == 1 ? "true" : "false");
    }
    /* RetroArch adds its own centring (bias 0.5) to a custom viewport's place,
       which is centred already: it ended up twice as far to the right. 0: the
       place as given, from the top left. Always written, as it is kept */
    const char *bias = custom ? "0.000000" : "0.500000";
    fprintf(f, "video_viewport_bias_x = \"%s\"\nvideo_viewport_bias_y = \"%s\"\n", bias, bias);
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
    ren_present();
    SDL_Delay(ms);
}

#include "tate.h"                /* Tate mode: upright arcade games held sideways */

/* in the data folder: the Flatpak RetroArch can't see ours in /run */
static const char *launch_cfg_desktop(void) {
    static char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/retroarch/launch.cfg", G.data_dir);
    return p;
}

static void preview_stop(void);
static void clk_check(int ingame);
/* Play together (netnear.h) */
static void near_host_begin(int sys, const char *rom, int port);
static void near_host_tick(void);
static void near_host_end(void);
#ifdef EMBER_DESKTOP
#include "play.h"               /* games played inside Ember: libretro cores (Android) */
#endif
static void players_refresh(int online);
static void launch_net_run(int sys_idx, const char *rom, const Net *net);
/* Ember's in-game menu (quickmenu.h) */
static void qm_leaving(void);
static void qm_game_start(const System *s, const Net *net, const char *rom);
static void qm_game_tick(Uint32 ms);
static int qm_game_end(void);
static void qm_open(int sys, const char *rom, enum Screen ret);
static void qm_open_states(int sys, const char *rom);
static int qm_has_states(const char *rom, int with_auto);
static void mn_game_start(int sys, const char *rom, const System *s, const Net *net);
static int mn_available(int sys, const char *rom);
static void qm_open_manual(int sys, const char *rom);
/* with the emulator chosen for the game or its console (cores.h), if any */
static void launch_net(int sys_idx, const char *rom, const Net *net) {
    System *s = &G.systems[sys_idx];
    const char *pick = core_pick(sys_idx, rom);
    if (!pick) { launch_net_run(sys_idx, rom, net); return; }
    char keep[sizeof s->core];
    snprintf(keep, sizeof keep, "%s", s->core);
    snprintf(s->core, sizeof s->core, "%s", pick);
#ifdef EMBER_DESKTOP
    dk_core_pinned = strncmp(pick, "app:", 4) != 0;
#endif
    launch_net_run(sys_idx, rom, net);
#ifdef EMBER_DESKTOP
    dk_core_pinned = 0;
#endif
    snprintf(s->core, sizeof s->core, "%s", keep);
}
static void resume_path(const char *rom, char *out, size_t n);
static int qm_ra_send(const char *cmd);

/* The TV plugged in or unplugged while a RetroArch game runs: the game keeps
   drawing where it started (unplugged: a black screen with sound). Once the
   change has lasted 2 s the game is closed, which saves its resume point, and
   the caller starts it again from there on the screen in use now. Not where
   it couldn't pick up again: ports, netplay, achievements' hardcore mode.
   Returns the time the game was asked to close, 0 = not (yet). */
static time_t screen_moved(const System *s, const Net *net, int was_tv, Uint32 *since) {
    if (DESKTOP || net || !strcmp(s->core, "port") || !strncmp(s->core, "app:", 4) || (G.ra_on && G.ra_hardcore)) return 0;
    if (hdmi_active() == was_tv) { *since = 0; return 0; }
    if (!*since) { *since = SDL_GetTicks() | 1; return 0; }
    if (SDL_GetTicks() - *since < 2000 || qm_ra_send("QUIT") != 0) return 0;
    fprintf(stderr, "ember: the TV was %s: moving the game to the other screen\n", was_tv ? "unplugged" : "connected");
    return time(NULL);
}

static void launch_net_run(int sys_idx, const char *rom, const Net *net) {
    System *s = &G.systems[sys_idx];
    navsnd_close();                       /* the sound card is the game's */
    qm_leaving();                         /* started from the in-game menu: it closes */
#ifdef __ANDROID__
    (void)net;                            /* GUESS: netplay from Ember isn't there yet on Android */
    push_recent(s->id, rom);
    if (!play_try(s, rom)) an_launch(s, rom);   /* in Ember (play.h), else in an emulator app (android.h) */
    return;
#endif
#ifdef EMBER_DESKTOP
    if (!net && play_try(s, rom)) { push_recent(s->id, rom); return; }   /* EMBER_PLAY=1 (play.h) */
    char ra[PATH_LEN], corep[PATH_LEN * 2];
    const char *why = dk_missing(s, net != NULL, ra, sizeof ra, corep, sizeof corep);
    if (why) { toast(why); G.toast_until = SDL_GetTicks() + 6000; return; }
    dk_ra_setup();
#endif
    /* a game for two or more, with two or more controllers in play: who plays first */
    if (!DESKTOP && !net && !pads_skip_once && pref_int("ember/pads", 0) % 3 != 1 && game_players(sys_idx, rom) >= 2) {
        pads_read();
        if (pads_others() + !hdmi_active() >= 2) { pads_open(sys_idx, rom); return; }
    }
    if (eport_check(sys_idx, rom)) return;
    if (!net && chk_launch_blocked(sys_idx, rom, s->core)) return;   /* its BIOS is missing (check.h) */
    pads_skip_once = 0;
    push_recent(s->id, rom);
    fprintf(stderr, "ember: launching %s with %s (netplay %d)\n", rom, s->core, net ? (int)net->mode : 0);
    cue_fix(rom);                         /* or RetroAchievements cannot identify the disc */

    const char *cfg = env_or("EMBER_LAUNCH_CFG", DESKTOP ? launch_cfg_desktop() : "/tmp/ember-launch.cfg");
    rumble_db[0] = 0;
    if (strncmp(s->core, "app:", 4) && !net) rumble_prepare(sys_idx, rom);   /* netplay: no cheats */
    if (strncmp(s->core, "app:", 4)) write_launch_cfg(sys_idx, rom, net, cfg);
    tate_game_start(sys_idx, rom, strncmp(s->core, "app:", 4) ? cfg : NULL);   /* held sideways (tate.h) */
    if (!DESKTOP) {
        /* achievements without Wi-Fi: ember-run starts ember-raproxy for the game */
        char on[16] = "";
        ra_get("cheevos_enable", on, sizeof on);
        const char *rao_run = env_or("EMBER_RA_OFFLINE_RUN", RP("/run/ember-ra-offline"));
        if (!strcmp(on, "true") && ra_offline_on() && !net) write_int_file(rao_run, 1); else unlink(rao_run);
    }
    /* d-pad filter and rumble switch for this game (ember-padd, built-in games) */
    const char *dpad_run = env_or("EMBER_DPAD_RUN", RP("/run/ember-dpad"));
    int dm = gopt_int(rom, "dpad", -1);
    if (dm < 0 || dm > 3) dm = pref_int("dpad_filter", 0);
    write_int_file(dpad_run, dm);
    const char *rmb_run = env_or("EMBER_RUMBLE_RUN", RP("/run/ember-rumble"));
    write_int_file(rmb_run, rumble_eff(rom) == RUMBLE_OFF ? 0 : 1);
    /* performance mode for this game (ember-hwd) */
    const char *perf_run = env_or("EMBER_PERF_RUN", RP("/run/ember-perf"));
    int pm = gopt_int(rom, "perf", -1);
    if ((pm < 0 || pm > 2) && !DESKTOP && pref_int("perf_mode", 3) == 3) pm = perf_auto_for(s);
    if ((pm >= 0 && pm <= 2) || pm == 4) write_int_file(perf_run, pm); else unlink(perf_run);
    /* DS: hold L2 for the stylus (ember-padd) */
    const char *touch_run = env_or("EMBER_TOUCH_RUN", RP("/run/ember-touch"));
    if (!strcmp(s->core, "desmume2015")) write_int_file(touch_run, 1); else unlink(touch_run);
    const char *ffrw_run = env_or("EMBER_FFRW_RUN", RP("/run/ember-ffrw"));
    if (ffrw_plain(s)) write_int_file(ffrw_run, 1); else unlink(ffrw_run);
    qm_game_start(s, net, rom);           /* M: Ember's in-game menu or RetroArch's */
    mn_game_start(sys_idx, rom, s, net);  /* M held: the game's manual (manual.h) */
    /* Settings' fast-forward speed, for holding R2 after SELECT + R2 has
       stepped through the others (ember-padd) */
    const char *ffsp_run = env_or("EMBER_FFSPEED_RUN", RP("/run/ember-ffspeed"));
    write_int_file(ffsp_run, ff_speed_now());
    /* Bluetooth/USB controllers (ember-padd): player 1 with the built-in
       controls, or players 2+ (Settings > Other controllers; Auto: 2+ in games
       for two or more players on the built-in screen. Not on a TV, where the
       one holding the controller is usually playing alone, and not in netplay,
       where the others are online) */
    const char *sep_run = env_or("EMBER_PADSEP_RUN", RP("/run/ember-pad-separate"));
    int padm = pref_int("ember/pads", 0) % 3;
    pads_read();
    if (padm == 2 || (padm == 0 && !net && game_players(sys_idx, rom) >= 2 && pads_players() >= 2)) write_int_file(sep_run, 1); else unlink(sep_run);

    if (net && net->mode == NET_HOST_INTERNET) {
        char nick[64], l1[160];
        netplay_name(nick, sizeof nick);
        snprintf(l1, sizeof l1, "Friends find you in RetroArch's netplay lobby as \"%s\".", nick);
        splash("Hosting online", l1, DESKTOP ? "They need the same game file and core. Press SELECT + START to stop." : "They need the same game file and core. Press START + M to stop.", 3500);
    } else if (net && net->mode == NET_HOST_LAN) {
        char l1[160];
        /* other Ember devices see it by themselves (netnear.h); the address is for anything else */
        snprintf(l1, sizeof l1, "Other Ember devices on this %s: Play together, on their Home screen. Others: join %s", DESKTOP ? "network" : "Wi-Fi", G.wip[0] ? G.wip : DESKTOP ? "this computer's address" : "this device's address");
        splash(DESKTOP ? "Hosting on this network" : "Hosting on this Wi-Fi", l1, DESKTOP ? "They need the same game file. Press SELECT + START to stop." : "They need the same game file. Press START + M to stop.", 3500);
    } else if (net && net->mode == NET_JOIN) {
        splash("Joining...", net->ip, NULL, 1200);
    }

    music_game_begin();                   /* the music goes on, or waits for the game (media.h) */
    preview_stop();
    video_down();
    close_pads();

    char *argv[24];
    int ac = 0;
    char port[16];
    argv[ac++] = G.run_cmd;
    argv[ac++] = s->core;
    argv[ac++] = (char *)rom;
    argv[ac++] = s->id;
    argv[ac++] = "--appendconfig";
    argv[ac++] = (char *)cfg;
    char shader[PATH_LEN * 2];
    if (filter_path(sys_idx, rom, shader, sizeof shader)) { argv[ac++] = "--set-shader"; argv[ac++] = shader; }
    if (nes_paddle_game(sys_idx, rom)) { argv[ac++] = "-d"; argv[ac++] = "2:513"; argv[ac++] = "-d"; argv[ac++] = "5:0"; }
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

#ifdef EMBER_DESKTOP
    /* RetroArch games: the controller shortcuts go to its stdin (desktop.h) */
    int cmdfd[2] = {-1, -1};
    if (!dk_is_app(s) && strcmp(s->core, "port") && !dk_cmd_open(cmdfd)) cmdfd[0] = cmdfd[1] = -1;
#endif
    /* the console: ember-run (G.run_cmd) with argv. The desktop app: RetroArch
       or the emulator itself (desktop.h), unless EMBER_RUN asks for a script */
    PfGame game = {NULL, argv, -1, NULL, 0};
    Uint32 play_t0 = SDL_GetTicks();      /* play time (play_add) */
#ifdef EMBER_DESKTOP
    DkCmd dkc;
    if (cmdfd[0] >= 0) game.in_fd = cmdfd[0];
    setenv("EG_WINDOWED", G.windowed ? "1" : "", 1);       /* (our own games read it) */
    if (!getenv("EMBER_RUN")) dk_game_cmd(s, rom, ra, corep, argv + 4, &dkc, &game);    /* after core, rom and system */
#endif
#ifndef _WIN32
    if (chk_pid > 0) kill(chk_pid, SIGSTOP);  /* the game check waits while you play (check.h) */
#endif
    int was_tv = hdmi_active();
    Uint32 moved_since = 0;
    time_t moved = 0;                     /* closed to go to the other screen (screen_moved) */
    pf_pid pid = pf_spawn_game(&game);
    int code = -1;
#ifdef EMBER_DESKTOP
    Emu *emu = getenv("EMBER_RUN") ? NULL : dk_emu(s);
    int closed = 0;
    if (cmdfd[0] >= 0) close(cmdfd[0]);
    if (pid > 0 && cmdfd[1] >= 0) { dk_game_cmds(cmdfd[1]); dk_open_pads(); }
    else if (cmdfd[1] >= 0) close(cmdfd[1]);
    if (emu && pid > 0) closed = dk_emu_wait(pid, emu, &code, dk_steam_appid(s, rom));
    else
#endif
    if (pid > 0) {
        /* alarms and the timer still go off (as a message in the game) */
        /* hosting: devices on this Wi-Fi hear of it (netnear.h) */
        if (net && (net->mode == NET_HOST_LAN || net->mode == NET_HOST_INTERNET)) near_host_begin(sys_idx, rom, net->port);
        int plain = ffrw_plain(s);
        Uint32 next_clk = 0;
        while (!pf_done(pid, &code)) {
            if (SDL_TICKS_PASSED(SDL_GetTicks(), next_clk)) { clk_check(1); near_host_tick(); qm_game_tick(SDL_GetTicks() - play_t0); music_tick(); if (!moved) moved = screen_moved(s, net, was_tv, &moved_since); next_clk = SDL_GetTicks() + 250; }
#ifdef EMBER_DESKTOP
            if (dk_cmd_fd >= 0) { dk_game_tick(plain); SDL_Delay(8); continue; }   /* the controllers, often */
#endif
            (void)plain;
            SDL_Delay(250);
        }
        near_host_end();
    }
#ifdef EMBER_DESKTOP
    if (dk_cmd_fd >= 0) {
        dk_game_cmds(-1);
        dk_close_pads();
        SDL_FlushEvents(SDL_JOYAXISMOTION, SDL_CONTROLLERDEVICEREMAPPED);   /* the game's presses aren't the launcher's */
    }
#endif
    /* the time it was open goes on the game's play time (not when it couldn't start) */
    if (pid > 0 && code != 127)
        play_add(s->id, rom, (long)((SDL_GetTicks() - play_t0) / 1000));
    /* back from PortMaster: the ports it installed bring their own covers
       (gameinfo.xml, port.json), indexed by ember-media */
    {
        const char *rb = strrchr(rom, '/');
        if (!strcmp(s->core, "port") && !strcasecmp(rb ? rb + 1 : rom, "PortMaster.sh")) players_refresh(0);
    }
#ifndef _WIN32
    if (chk_pid > 0) kill(chk_pid, SIGCONT);
#endif
    unlink(dpad_run);
    unlink(rmb_run);
    unlink(perf_run);
    unlink(touch_run);
    unlink(ffrw_run);
    unlink(ffsp_run);
    unlink(sep_run);
    /* the game time was play, not idling: the idle count (screensaver, sleep)
       starts again now, or a game longer than the sleep time ends in sleep */
    G.last_input = SDL_GetTicks();
    /* M in the game: Ember's in-game menu, and the game isn't over yet */
    int to_qm = qm_game_end() && pid > 0 && code != 127;
    music_game_end();
    if (moved && !to_qm && pid > 0) {      /* on the other screen from its resume point, if it made one */
        char rp[PATH_LEN];
        struct stat st;
        resume_path(rom, rp, sizeof rp);
        if (stat(rp, &st) != 0 || st.st_mtime < moved - 2) moved = 0;
    } else moved = 0;
    if (!to_qm && !moved) cloud_auto();              /* the game's new saves to the cloud (if on) */

#ifdef EMBER_DESKTOP
    if (!G.running) return;
    if (corep[0]) dk_core(s, 1, corep, sizeof corep);          /* back to the one online games use */
#endif
    if (video_up() != 0) { G.running = 0; return; }
    open_pads();
    G.held = A_NONE;
#ifdef EMBER_DESKTOP
    if (emu) { dk_emu_done(emu, closed, pid > 0 ? code : 127); return; }
#endif
    if (to_qm) { qm_open(sys_idx, rom, G.screen); return; }
    if (moved) { pads_skip_once = 1; launch_net(sys_idx, rom, NULL); return; }
    /* (code -1: it didn't end by itself, as before no message then) */
    if (pid < 0 || code == 127)
        toast("Could not start the emulator");
    else if (code > 0)
        toast("Emulator exited with an error");
}

static void launch(int sys_idx, const char *rom) { launch_net(sys_idx, rom, NULL); }

/* ---------- screen logic ---------- */
#include "library.h"             /* sort orders, folders, random theme at start-up */

static void open_system(int sys) {
    G.cur_sys = sys;
    G.list_kind = T_SYS;
    if (!G.roms) G.roms = calloc(MAX_ROMS, sizeof(Rom));
    G.nroms = scan_system(&G.systems[G.cur_sys], G.roms, MAX_ROMS);
    if (G.nroms != G.systems[sys].rom_count) {           /* games came or went since the last look */
        G.systems[sys].rom_count = G.nroms;
        G.coll_dirty |= COLL_ALL;
    }
    lib_take(0);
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
    daily_forget();
    toast("Games rescanned");
}

/* re-read gamelist.xml player counts (and with online, libretro's lists) */
static void players_refresh(int online) {
    if (G.players_pid > 0) return;
#ifdef _WIN32
    /* no nice or sh there: ember-players.exe alone, below normal priority.
       (ember-media is a Python script; GUESS: it needs Python, so it isn't
       run on Windows yet and the pictures/videos index stays empty) */
    char *argv[] = {"ember-players", online ? "--online" : NULL, NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET | PF_NO_INPUT | PF_LOW_PRIORITY);
#else
    /* player counts, then the pictures/videos/info index, at the lowest
       priority: the menus and games always come first */
    char *argv[] = {"nice", "-n", "19", "sh", "-c",
                    online ? "ember-players --online; ember-media scan" : "ember-players; ember-media scan", NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
#endif
    if (pid > 0) G.players_pid = pid;
}

static void va_forget_none(void);
static void players_reap(void) {
    if (pf_done(G.players_pid, NULL)) {
        G.players_pid = 0;
        players_check();
        time_t was = media_mtime;
        media_index_check();
        if (media_mtime != was) { art_clear(); va_forget_none(); }   /* e.g. new ports' covers */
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
        lib_fav(path, r->fav);
        lib_resort();
    }
}

/* ---------- game options menu (X on a game) ---------- */
enum { GM_PLAY, GM_INFO, GM_CONTROLS, GM_CONFIRM, GM_DPADMODE, GM_FAV, GM_HOST_NET, GM_HOST_LAN, GM_JOIN, GM_PLAYERS, GM_DPAD, GM_TAP, GM_FILTER, GM_PERF, GM_DELETE, GM_VIEW, GM_FRESH, GM_RUMBLE, GM_PAK, GM_COLL, GM_HIDE, GM_CORE, GM_BEZEL, GM_STATES, GM_CHEEVOS, GM_SORT, GM_FOLDERS, GM_KIDS, GM_SEND, GM_MINE, GM_TATE };
static void kg_gm_value(char *out, size_t n);   /* X > For kids (kidgames.h) */
static void kg_gm_select(void);
static void mine_gm_value(char *out, size_t n);   /* X > On my shelf (kidgames.h) */
static void mine_gm_select(void);

/* where RetroArch keeps a game's resume point (savestate_auto_save):
   /roms/saves/<the game's folder>/<game>.state.auto */
static void resume_path(const char *rom, char *p, size_t n) {
    char dir[PATH_LEN], base[512];
    snprintf(dir, sizeof dir, "%s", rom);
    char *sl = strrchr(dir, '/');
    snprintf(base, sizeof base, "%s", sl ? sl + 1 : rom);
    if (sl) *sl = 0;
    char *dot = strrchr(base, '.');
    if (dot) *dot = 0;
    const char *folder = strrchr(dir, '/');
    folder = folder ? folder + 1 : dir;
    char sd[PATH_LEN];
    prof_saves_dir(sd, sizeof sd);         /* this player's (profiles.h) */
    snprintf(p, n, "%s/%s/%s.state.auto", sd, folder, base);
}

static void gmenu_open(int sys, const char *path) {
    G.gm_sys = sys;
    snprintf(G.gm_path, sizeof G.gm_path, "%s", path);
    const char *b = strrchr(path, '/');
    make_label(b ? b + 1 : path, G.gm_label, sizeof G.gm_label);
    G.gm_n = 0;
    if (!DESKTOP) kg_load();
    int items[] = {GM_PLAY, GM_FRESH, GM_STATES, GM_INFO, GM_CHEEVOS, GM_CONTROLS, GM_TATE, GM_CONFIRM, GM_DPADMODE, GM_PAK, GM_FAV, GM_MINE, GM_COLL, GM_KIDS, GM_SEND, GM_HOST_NET, GM_HOST_LAN, GM_JOIN, GM_PLAYERS, GM_CORE, GM_DPAD, GM_RUMBLE, GM_FILTER, GM_BEZEL, GM_PERF};
    int ctl = ctrl_for(sys);
    int cores = core_menu_load(sys);      /* more than one emulator for it here */
    int port = own_program(sys);          /* no netplay or filter */
    int is_n64 = sys >= 0 && sys < G.nsys && !strcmp(G.systems[sys].id, "n64");
    MEnt *me = media_get(sys, path);
    int has_info = (me && (me->f[MF_DESC] || me->f[MF_YEAR] || me->f[MF_GENRE] || me->f[MF_DEV] || me->f[MF_GAMETIME])) || play_secs(path) > 0 || chk_has_info(sys, path) || mn_available(sys, path)
                   || (sys >= 0 && sys < G.nsys && !strcmp(G.systems[sys].core, "port") && port_inst(path)[0]);
    char rp[PATH_LEN + 600];
    resume_path(path, rp, sizeof rp);
    int has_resume = !port && file_exists(rp);
    struct stat sst;
    for (size_t i = 0; i < sizeof items / sizeof *items; i++)
        if (items[i] == GM_INFO && !has_info) continue;
        else if (items[i] == GM_CHEEVOS && (port || !ch_console(sys, path))) continue;
        else if (items[i] == GM_FRESH && !has_resume) continue;
        else if (items[i] == GM_STATES && (port || G.screen == SCR_QMENU || !qm_has_states(path, 1))) continue;
        else if (items[i] == GM_CONTROLS && ctl < 0) continue;
        else if (items[i] == GM_CONFIRM && !is_sony(sys)) continue;
        else if (items[i] == GM_PAK && !is_n64) continue;
        else if (items[i] == GM_CORE && !cores) continue;
        else if (items[i] == GM_TATE && !tate_gm_show(sys, path)) continue;
        else if ((items[i] == GM_KIDS || items[i] == GM_MINE) && DESKTOP) continue;    /* (Kid mode is the handheld's) */
        else if (items[i] == GM_SEND && (port || G.screen == SCR_QMENU || stat(path, &sst) != 0 || !S_ISREG(sst.st_mode))) continue;   /* send.h: a game file, not while it runs */
        else if (DESKTOP && (items[i] == GM_DPADMODE || items[i] == GM_DPAD || items[i] == GM_PERF)) continue;
        else if (items[i] == GM_DPADMODE && (ctl < 0 || !CTRL[ctl].dpad)) continue;   /* only consoles with sticks */
        else
        if (!port || (items[i] != GM_HOST_NET && items[i] != GM_HOST_LAN && items[i] != GM_JOIN && items[i] != GM_FILTER && items[i] != GM_BEZEL))
            G.gm_items[G.gm_n++] = items[i];
    if (tap_kind(sys)) G.gm_items[G.gm_n++] = GM_TAP;
    if (G.screen == SCR_GAMES) G.gm_items[G.gm_n++] = GM_VIEW;     /* how the list looks */
    if (G.screen == SCR_GAMES && G.list_kind == T_SYS) {          /* library.h */
        G.gm_items[G.gm_n++] = GM_SORT;
        G.gm_items[G.gm_n++] = GM_FOLDERS;
    }
    struct stat st;
    if (G.screen != SCR_QMENU) {           /* (from the in-game menu: the game is still going) */
        G.gm_items[G.gm_n++] = GM_HIDE;
        if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) G.gm_items[G.gm_n++] = GM_DELETE;   /* (a whole folder isn't deleted from here) */
    }
    G.gm_del_armed = 0;
    G.gm_sel = G.gm_top = 0;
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
    case GM_CONFIRM: {
        char v[16] = "";
        for (int i = 0; i < G.ngopts; i++)
            if (!strcmp(G.gopts[i].path, G.gm_path) && !strcmp(G.gopts[i].key, "confirm")) snprintf(v, sizeof v, "%s", G.gopts[i].val);
        int circle = circle_confirms(G.gm_sys, G.gm_path);
        snprintf(out, n, v[0] ? "< %s >" : "< Auto: %s >", circle ? "Circle" : "Cross");
        break;
    }
    case GM_DPADMODE: {
        int m = gopt_int(G.gm_path, "dpadmode", -1);
        int c = ctrl_for(G.gm_sys);
        if (m < 0 || m > 1) snprintf(out, n, "< Default: %s >", DPADMODE_NAMES[c >= 0 ? CTRL[c].dpad : 0]);
        else snprintf(out, n, "< %s >", DPADMODE_NAMES[m]);
        break;
    }
    case GM_FILTER: {
        int m = gopt_int(G.gm_path, "filter", -1);
        if (m < 0 || m >= NFILTERS) snprintf(out, n, "< Default: %s >", FILTERS[pref_int("ember/filter", 0) % NFILTERS].name);
        else snprintf(out, n, "< %s >", FILTERS[m].name);
        break;
    }
    case GM_PERF: {
        int m = gopt_int(G.gm_path, "perf", -1);
        int pd = pref_int("perf_mode", 3) % 4;
        if (m < 0 || m > 2) snprintf(out, n, "< Default: %s >", pd == 3 && !DESKTOP && G.gm_sys >= 0 ? perf_auto_name(&G.systems[G.gm_sys]) : PERF_NAMES[pd]);
        else snprintf(out, n, "< %s >", PERF_NAMES[m]);
        break;
    }
    case GM_DPAD: {
        int m = gopt_int(G.gm_path, "dpad", -1);
        if (m < 0 || m > 3) snprintf(out, n, "< Default: %s >", DPAD_NAMES[pref_int("dpad_filter", 0) & 3]);
        else snprintf(out, n, "< %s >", DPAD_NAMES[m]);
        break;
    }
    case GM_RUMBLE: {
        static const char *RN[3] = {"On, added", "Only built-in", "Off"};
        int m = gopt_int(G.gm_path, "rumble", -1);
        if (m < 0 || m > 2) snprintf(out, n, "< Default: %s >", RN[(pref_int("ember/rumble", 0) % 3 + 3) % 3]);
        else snprintf(out, n, "< %s >", RN[m]);
        break;
    }
    case GM_PAK: {
        static const char *PK[4] = {"", "Rumble Pak", "Memory Pak", "Transfer Pak"};
        int m = gopt_int(G.gm_path, "pak", 0);
        if (m >= 1 && m <= 3) snprintf(out, n, "< %s >", PK[m]);
        else snprintf(out, n, "< Auto: %s >", n64_needs_mempak(G.gm_path) ? "Memory Pak" : "Rumble Pak");
        break;
    }
    case GM_VIEW: snprintf(out, n, "< %s >", VIEW_NAMES[game_view()]); break;
    case GM_TATE: tate_gm_value(G.gm_sys, G.gm_path, out, n); break;
    case GM_SORT: snprintf(out, n, "< %s >", tr(SORT_NAMES[sort_mode()])); break;
    case GM_FOLDERS: snprintf(out, n, "< %s >", tr(folders_on() ? "Show folders" : "All in one list")); break;
    case GM_CORE: core_menu_value(out, n); break;
    case GM_BEZEL: {
        int m = gopt_int(G.gm_path, "bezel", -1);
        if (m >= 0 && m < BZ_N) snprintf(out, n, "< %s >", tr(BZ_NAMES[m]));
        else snprintf(out, n, "< %s: %s >", tr("Default"), tr(BZ_NAMES[bezel_mode(G.gm_sys, NULL)]));
        break;
    }
    case GM_KIDS: kg_gm_value(out, n); break;
    case GM_MINE: mine_gm_value(out, n); break;
    case GM_COLL: {
        int k = coll_count_of(G.gm_path);
        if (k) snprintf(out, n, "in %d", k);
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
    case GM_COLL: return "Collections";
    case GM_KIDS: return "For kids";
    case GM_MINE: return "On my shelf";
    case GM_HIDE: return is_hidden(G.gm_path) ? "Unhide game" : "Hide game";
    case GM_HOST_NET: return "Host online game";
    case GM_HOST_LAN: return DESKTOP ? "Host on this network" : "Host on this Wi-Fi";
    case GM_JOIN: return "Join a game";
    case GM_PLAYERS: return "Players";
    case GM_INFO: return "About this game";
    case GM_CHEEVOS: return "Achievements";
    case GM_CONTROLS: return "Controls";
    case GM_CONFIRM: return "A button is";
    case GM_DPADMODE: return "D-pad acts as";
    case GM_DPAD: return "D-pad filter";
    case GM_RUMBLE: return "Rumble";
    case GM_PAK: return "Controller Pak";
    case GM_FILTER: return "Screen filter";
    case GM_PERF: return "Performance";
    case GM_TAP: return tap_kind(G.gm_sys) == 2 ? "4-player adapter" : "Multitap";
    case GM_VIEW: return "View";
    case GM_SORT: return "Sort";
    case GM_FOLDERS: return "Folders";
    case GM_CORE: return "Emulator";
    case GM_TATE: return "Hold it";
    case GM_BEZEL: return "Bezel";
    case GM_FRESH: return "Start over";
    case GM_STATES: return "Save states";
    case GM_SEND: return strcmp(G.systems[G.gm_sys].id, "steam") ? "Send to another Ember" : "Put it on your handheld";
    case GM_DELETE: return G.gm_del_armed ? "Press A again to delete" : "Delete game";
    }
    return "";
}

static void draw_gmenu(void) {
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 170});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    /* rows of at least 30 (it scrolls when there are more than fit) */
    int vis = G.gm_n ? G.gm_n : 1, row = (SCREEN_H - 34 - 84) / vis;
    if (row < 30) { row = 30; vis = (SCREEN_H - 34 - 84) / row; }
    if (row > 42) row = 42;
    if (G.gm_sel < G.gm_top) G.gm_top = G.gm_sel;
    if (G.gm_sel >= G.gm_top + vis) G.gm_top = G.gm_sel - vis + 1;
    if (G.gm_top > G.gm_n - vis) G.gm_top = G.gm_n - vis;
    if (G.gm_top < 0) G.gm_top = 0;
    int shown = G.gm_n < vis ? G.gm_n : vis;
    int w = 600, h = 64 + shown * row + 8, x = (SCREEN_W - w) / 2, y = (SCREEN_H - 34 - h) / 2;
    fill_round(x, y, w, h, 18, C_PANEL);
    draw_text(G.f_med, G.gm_label, SCREEN_W / 2, y + 14, C_ACCENT2, 1, w - 40);
    if (G.gm_n > shown) {                  /* scrollbar */
        int track = shown * row - 4, bar = track * shown / G.gm_n;
        int by = y + 56 + (track - bar) * G.gm_top / (G.gm_n - shown);
        fill_round(x + w - 9, y + 56, 4, track, 2, C_BG);
        fill_round(x + w - 9, by, 4, bar, 2, C_ACCENT2);
    }
    char val[64];
    for (int i = G.gm_top; i < G.gm_top + shown; i++) {
        int yy = y + 56 + (i - G.gm_top) * row, sel = i == G.gm_sel;
        if (sel) fill_round(x + 12, yy, w - 24, row - 4, 10, C_ACCENT);
        Col tc = sel ? C_DARK : C_TEXT;
        int ty = yy + (row - 4 - 26) / 2;
        draw_text(G.f_med, gm_name(G.gm_items[i]), x + 30, ty, tc, 0, 300);
        gm_value(G.gm_items[i], val, sizeof val);
        if (val[0]) draw_text(G.f_med, val, x + w - 30, ty, sel ? C_DARK : C_DIM, 2, 300);
    }
    int it = G.gm_items[G.gm_sel];
    if (it == GM_FRESH) { draw_footer("Not from where you left off. In-game saves stay.   A  start   B  close"); return; }
    if (it == GM_CORE || it == GM_BEZEL) {
        char f[160];
        snprintf(f, sizeof f, "LEFT/RIGHT  this game     A  all %s games     B  close", G.systems[G.gm_sys].name);
        draw_footer(f);
        return;
    }
    if (it == GM_DELETE && G.gm_del_armed) {
        draw_footer(DESKTOP ? "Deletes the game, its saves and art. Can't be undone.   A  delete     B  cancel"
                            : "Deletes the game, saves and art for good.   A  delete   B  cancel");
        return;
    }
    draw_footer(it == GM_PLAYERS || it == GM_DPAD || it == GM_RUMBLE || it == GM_PAK || it == GM_TAP || it == GM_VIEW || it == GM_SORT || it == GM_FOLDERS || it == GM_FILTER || it == GM_PERF || it == GM_DPADMODE || it == GM_CONFIRM || it == GM_TATE ? "LEFT/RIGHT  change     B  close"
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
        G.coll_dirty |= COLL_ALL;
    } else if (item == GM_DPAD) {
        int m = gopt_int(G.gm_path, "dpad", -1) + d;        /* -1 = default, 0..3 */
        if (m < -1) m = 3;
        if (m > 3) m = -1;
        snprintf(v, sizeof v, "%d", m);
        gopt_set(G.gm_path, "dpad", m >= 0 ? v : NULL);
    } else if (item == GM_CONFIRM) {
        /* Auto -> Cross -> Circle -> Auto */
        char v[16] = "";
        for (int i = 0; i < G.ngopts; i++)
            if (!strcmp(G.gopts[i].path, G.gm_path) && !strcmp(G.gopts[i].key, "confirm")) snprintf(v, sizeof v, "%s", G.gopts[i].val);
        static const char *seq[3] = {"", "cross", "circle"};
        int k = !v[0] ? 0 : !strcmp(v, "cross") ? 1 : 2;
        k = (k + (d > 0 ? 1 : 2)) % 3;
        gopt_set(G.gm_path, "confirm", k ? seq[k] : NULL);
    } else if (item == GM_FILTER || item == GM_PERF || item == GM_DPADMODE || item == GM_RUMBLE) {
        const char *key = item == GM_FILTER ? "filter" : item == GM_PERF ? "perf" : item == GM_RUMBLE ? "rumble" : "dpadmode";
        int max = item == GM_FILTER ? NFILTERS - 1 : item == GM_DPADMODE ? 1 : 2;
        int m = gopt_int(G.gm_path, key, -1) + d;           /* -1 = default */
        if (m < -1) m = max;
        if (m > max) m = -1;
        snprintf(v, sizeof v, "%d", m);
        gopt_set(G.gm_path, key, m >= 0 ? v : NULL);
    } else if (item == GM_TATE) {
        tate_gm_change(G.gm_path, d);
    } else if (item == GM_PAK) {
        int m = (gopt_int(G.gm_path, "pak", 0) + 4 + d) % 4;
        snprintf(v, sizeof v, "%d", m);
        gopt_set(G.gm_path, "pak", m > 0 ? v : NULL);
    } else if (item == GM_VIEW) {
        pref_set_int(view_key(), (game_view() + NVIEWS + d) % NVIEWS);
    } else if (item == GM_SORT) {
        pref_set_int("ember/sort", (sort_mode() + NSORT + d) % NSORT);
        lib_resort();
    } else if (item == GM_FOLDERS) {
        pref_set_int("ember/folders", !folders_on());
        lib_resort();
    } else if (item == GM_CORE) {
        core_menu_change(d);
    } else if (item == GM_BEZEL) {
        int m = gopt_int(G.gm_path, "bezel", -1) + d;        /* -1 = the console's (or everyone's) */
        if (m < -1) m = BZ_N - 1;
        if (m >= BZ_N) m = -1;
        snprintf(v, sizeof v, "%d", m);
        gopt_set(G.gm_path, "bezel", m >= 0 ? v : NULL);
    } else if (item == GM_TAP) {
        int max = tap_kind(G.gm_sys) == 2 ? 2 : 1;
        int m = gopt_int(G.gm_path, "tap", -1) + d;         /* -1 = auto */
        if (m < -1) m = max;
        if (m > max) m = -1;
        snprintf(v, sizeof v, "%d", m);
        gopt_set(G.gm_path, "tap", m >= 0 ? v : NULL);
    }
}

/* ---------- deleting a game ----------
   Everything of the game goes: a .cue and its tracks, an .m3u and its discs,
   the folder the game had to itself, its box art and video (delete_media) and
   its saves and save states (delete_saves). */
static int del_file(const char *p) {
    struct stat st;
    if (lstat(p, &st) != 0 || !S_ISREG(st.st_mode)) return 0;
    if (unlink(p) != 0) { fprintf(stderr, "ember: delete %s: %s\n", p, strerror(errno)); return 0; }
    fprintf(stderr, "ember: deleted %s\n", p);
    return 1;
}

/* files a .cue or .m3u lists (in the same folder or below it) */
static int del_listed(const char *list, int depth) {
    if (depth > 2) return 0;
    FILE *f = fopen(list, "r");
    if (!f) return 0;
    char dir[PATH_LEN], line[PATH_LEN], tgt[PATH_LEN * 2];
    snprintf(dir, sizeof dir, "%s", list);
    char *sl = strrchr(dir, '/');
    if (sl) *sl = 0;
    int cue = strlen(list) > 4 && !strcasecmp(list + strlen(list) - 4, ".cue"), n = 0;
    char todo[32][PATH_LEN];
    int ntodo = 0;
    while (fgets(line, sizeof line, f) && ntodo < 32) {
        line[strcspn(line, "\r\n")] = 0;
        char *name = line;
        if (cue) {                              /* FILE "track 1.bin" BINARY */
            char *t = line;
            while (*t == ' ' || *t == '\t') t++;
            if (strncasecmp(t, "FILE", 4)) continue;
            char *q1 = strchr(t, '"'), *q2 = q1 ? strchr(q1 + 1, '"') : NULL;
            if (q1 && q2) { *q2 = 0; name = q1 + 1; }
            else {                              /* FILE track.bin BINARY */
                name = t + 4;
                while (*name == ' ') name++;
                char *e = strrchr(name, ' ');
                if (e) *e = 0;
            }
        } else {
            while (*name == ' ' || *name == '\t') name++;
            if (!*name || *name == '#') continue;
        }
        if (name[0] == '/' || strstr(name, "..")) continue;     /* only inside the game's folder */
        snprintf(tgt, sizeof tgt, "%s/%s", dir, name);
        snprintf(todo[ntodo++], PATH_LEN, "%s", tgt);
    }
    fclose(f);
    for (int i = 0; i < ntodo; i++) {
        size_t l = strlen(todo[i]);
        if (l > 4 && (!strcasecmp(todo[i] + l - 4, ".cue") || !strcasecmp(todo[i] + l - 4, ".m3u")))
            n += del_listed(todo[i], depth + 1);
        n += del_file(todo[i]);
    }
    return n;
}

/* is this media file used by another game too? (multi-disc games often share one) */
static int media_shared(const char *file, const char *rom) {
    for (int v = 0; v < G.nvis; v++) {
        int sy = G.vis[v];
        media_load(sy);
        for (int i = 0; i < mtab[sy].n; i++) {
            MEnt *m = &mtab[sy].e[i];
            if (!strcmp(m->path, rom)) continue;
            for (int k = MF_IMAGE; k <= MF_VIDEO; k++) if (m->f[k] && !strcmp(m->f[k], file)) return 1;
        }
    }
    return 0;
}

/* a picture, and the small copy the launcher keeps of it */
static int del_media_file(const char *file, const char *rom) {
    if (!file || !file[0] || media_shared(file, rom)) return 0;
    struct stat st;
    if (stat(file, &st) == 0) {             /* the cached copy is named after path, time and size */
        unsigned long h = 2166136261u;
        for (const char *c = file; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
        h ^= (unsigned long)st.st_mtime * 31 + (unsigned long)st.st_size;
        char cp[PATH_LEN + 64];
        snprintf(cp, sizeof cp, "%s/cache/art/%08lx.png", G.data_dir, h & 0xffffffffu);
        unlink(cp);
    }
    return del_file(file);
}

/* the game's box art, video, marquee and the rest: from the media index (what
   Knulli/Batocera/ES-DE scraped), Ember OS's own box art, and the
   Batocera-named files in images/, videos/ and manuals/ beside the game */
static int delete_media(int sys, const char *rom) {
    int n = 0;
    art_clear();
    G.art_for[0] = 0;
    preview_stop();                        /* it may be playing this game's video */
    MEnt *m = media_get(sys, rom);
    if (m) {
        for (int k = MF_IMAGE; k <= MF_VIDEO; k++) {
            char f[PATH_LEN];
            if (!m->f[k]) continue;
            snprintf(f, sizeof f, "%s", m->f[k]);
            if (del_media_file(f, rom)) { n++; m->f[k] = NULL; }
        }
    }
    const char *base = strrchr(rom, '/');
    base = base ? base + 1 : rom;
    char name[512], p[PATH_LEN + 600], dir[PATH_LEN];
    snprintf(name, sizeof name, "%s", base);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    if (sys >= 0 && sys < G.nsys) {
        snprintf(p, sizeof p, "%s/%s/%s.png", G.art_dir, G.systems[sys].id, name);
        n += del_media_file(p, rom);
        snprintf(p, sizeof p, "%s/%s/%s.jpg", G.art_dir, G.systems[sys].id, name);
        n += del_media_file(p, rom);
    }
    static const char *beside[] = {"images/%s-image.png", "images/%s-thumb.png", "images/%s-boxart.png", "images/%s-marquee.png",
                                   "images/%s.png", "images/%s-image.jpg", "images/%s-thumb.jpg", "images/%s-marquee.jpg",
                                   "videos/%s-video.mp4", "videos/%s.mp4", "manuals/%s-manual.pdf"};
    snprintf(dir, sizeof dir, "%.*s", (int)(base - rom), rom);       /* with the trailing / */
    for (int up = 0; up < 2; up++) {                                   /* beside it, or one folder up */
        if (up) {
            size_t l = strlen(dir);
            if (l < 2) break;
            dir[l - 1] = 0;
            char *sl = strrchr(dir, '/');
            if (!sl) break;
            sl[1] = 0;
        }
        for (size_t i = 0; i < sizeof beside / sizeof *beside; i++) {
            char rel[700];
            snprintf(rel, sizeof rel, beside[i], name);
            snprintf(p, sizeof p, "%s%s", dir, rel);
            n += del_media_file(p, rom);
        }
    }
    return n;
}

/* the game's saves and save states: RetroArch keeps them in
   ROMS/saves/<the game's folder name>/<game name>.srm, .state, .state1...,
   .state.auto and their .png pictures (PSP saves are filed by the game's own
   ID inside PPSSPP and can't be matched by name, so they stay) */
static int delete_saves(const char *rom) {
    const char *base = strrchr(rom, '/');
    if (!base) return 0;
    char name[512], folder[256], dir[PATH_LEN + 300];
    snprintf(name, sizeof name, "%s", base + 1);
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    int pl = (int)(base - rom);
    const char *f0 = rom;
    for (int i = 0; i < pl; i++) if (rom[i] == '/') f0 = rom + i + 1;
    snprintf(folder, sizeof folder, "%.*s", (int)(base - f0), f0);
    if (!name[0] || !folder[0]) return 0;
    char sd[PATH_LEN];
    prof_saves_dir(sd, sizeof sd);         /* this player's (profiles.h) */
    snprintf(dir, sizeof dir, "%s/%s", sd, folder);
    DIR *d = opendir(dir);
    if (!d) return 0;
    size_t nl = strlen(name);
    int n = 0;
    struct dirent *e;
    char todo[64][300];
    int nt = 0;
    while ((e = readdir(d)) && nt < 64)
        if (!strncmp(e->d_name, name, nl) && e->d_name[nl] == '.') snprintf(todo[nt++], sizeof todo[0], "%s", e->d_name);
    closedir(d);
    for (int i = 0; i < nt; i++) {
        char p[PATH_LEN + 600];
        snprintf(p, sizeof p, "%s/%s", dir, todo[i]);
        n += del_file(p);
    }
    return n;
}

static int delete_game(int sys, const char *path) {
    size_t l = strlen(path);
    int n = 0;
    if (l > 4 && (!strcasecmp(path + l - 4, ".cue") || !strcasecmp(path + l - 4, ".m3u"))) n += del_listed(path, 0);
    n += del_file(path);
    if (!n) return 0;
    known_clear();
    int media = delete_media(sys, path), saves = delete_saves(path);
    if (media || saves) fprintf(stderr, "ember: deleted %d picture/video and %d save file(s) of %s\n", media, saves, path);
    /* the folder the game had to itself (not the console's own folder) */
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s", path);
    char *sl = strrchr(dir, '/');
    if (sl) {
        *sl = 0;
        const char *base = strrchr(dir, '/');
        int console_dir = 0;
        for (int i = 0; i < G.nsys && base; i++)
            if (!strcasecmp(base + 1, G.systems[i].id)) console_dir = 1;
        if (!console_dir && rmdir(dir) == 0) fprintf(stderr, "ember: removed empty %s\n", dir);
    }
    /* forget it: favorite, per-game options, Recent */
    for (int i = 0; i < G.ngopts;) {
        if (!strcmp(G.gopts[i].path, path)) { free(G.gopts[i].path); G.gopts[i] = G.gopts[--G.ngopts]; }
        else i++;
    }
    gopt_save();
    hid_dirty = 1;
    coll_forget(path);
    build_tiles();
    int j = 0;
    for (int i = 0; i < G.nrecent; i++) if (strcmp(G.recent[i].path, path)) G.recent[j++] = G.recent[i];
    if (j != G.nrecent) { G.nrecent = j; save_recent(); }
    if (G.recent_sel >= G.nrecent) G.recent_sel = G.nrecent ? G.nrecent - 1 : 0;
    if (sys >= 0 && sys < G.nsys && G.systems[sys].rom_count > 0) G.systems[sys].rom_count--;
    /* out of the list on screen */
    j = 0;
    for (int i = 0; i < G.nroms; i++) if (strcmp(G.roms[i].path, path)) G.roms[j++] = G.roms[i];
    G.nroms = j;
    if (G.game_sel >= G.nroms) G.game_sel = G.nroms ? G.nroms - 1 : 0;
    G.coll_dirty |= COLL_ALL;
    return n;
}

/* ---------- hiding a game (X > Hide game) ---------- */
/* the "  (hidden)" mark on the list on screen */
static void list_mark_hidden(const char *path, int on) {
    for (int i = 0; i < G.nroms; i++) {
        if (strcmp(G.roms[i].path, path)) continue;
        char *m = strstr(G.roms[i].label, "  (hidden)");
        if (m) *m = 0;
        size_t l = strlen(G.roms[i].label);
        if (on) snprintf(G.roms[i].label + l, sizeof G.roms[i].label - l, "  (hidden)");
    }
}

static void hide_toggle(int sys, const char *path) {
    int on = !is_hidden(path);
    gopt_set(path, "hide", on ? "1" : NULL);
    G.coll_dirty |= COLL_ALL;
    if (!on) { list_mark_hidden(path, 0); toast("Back in the lists"); return; }
    if (hidden_shown()) { list_mark_hidden(path, 1); toast("Hidden. It still shows while Settings > Library > Hidden games is Shown"); return; }
    /* out of the lists on screen, and the menu closes (its game is gone) */
    int j = 0;
    for (int i = 0; i < G.nroms; i++) if (strcmp(G.roms[i].path, path)) G.roms[j++] = G.roms[i];
    G.nroms = j;
    if (G.game_sel >= G.nroms) G.game_sel = G.nroms ? G.nroms - 1 : 0;
    j = 0;
    for (int i = 0; i < G.nrecent; i++) if (strcmp(G.recent[i].path, path)) G.recent[j++] = G.recent[i];
    G.nrecent = j;
    if (G.recent_sel >= G.nrecent) G.recent_sel = G.nrecent ? G.nrecent - 1 : 0;
    if (sys >= 0 && sys < G.nsys && G.systems[sys].rom_count > 0 && --G.systems[sys].rom_count == 0) refresh_systems();
    toast("Hidden. Settings > Library > Hidden games shows it again");
    G.screen = G.gm_ret;
}

/* ---------- collections picker (X > Collections): which of yours the game is in ---------- */
static int cp_sel, cp_top, cp_del_armed, cp_list_stale;
static char cp_ren[48];                    /* the collection being renamed */

static void colls_open(void) {
    cp_sel = cp_top = cp_del_armed = 0;
    G.screen = SCR_COLLS;
}

static const char *colls_label(int i, char *b, size_t n) {
    if (i >= ncolls) { snprintf(b, n, "New collection..."); return b; }
    snprintf(b, n, "%c%s  \xC2\xB7  %d game%s", coll_has(coll_names[i], G.gm_path) ? '\x03' : '\x04',
             coll_names[i], coll_n[i], coll_n[i] == 1 ? "" : "s");
    return b;
}

/* the Home tiles, and the list on screen if it is a collection */
static void colls_changed(void) {
    build_tiles();
    if (G.list_kind == T_COLL) cp_list_stale = 1;
    if (cp_sel > ncolls) cp_sel = ncolls;
}

static void colls_leave(void) {
    G.screen = SCR_GMENU;
    if (!cp_list_stale) return;
    cp_list_stale = 0;
    if (G.list_kind != T_COLL || G.gm_ret != SCR_GAMES || !G.roms) return;
    G.nroms = coll_build(T_COLL, G.roms, MAX_ROMS);
    if (G.game_sel >= G.nroms) G.game_sel = G.nroms ? G.nroms - 1 : 0;
}

/* from the keyboard: a new collection with this game in it, or a new name */
static void colls_named(int rename, const char *name) {
    char m[160];
    if (rename) {
        if (!strcmp(cp_ren, name) || coll_find(cp_ren) < 0) return;
        int merge = coll_find(name) >= 0;
        coll_rename(cp_ren, name);
        if (!strcmp(G.cur_coll, cp_ren)) snprintf(G.cur_coll, sizeof G.cur_coll, "%s", name);
        snprintf(m, sizeof m, merge ? "Joined with %s" : "Renamed to %s", name);
    } else if (coll_has(name, G.gm_path)) {
        snprintf(m, sizeof m, "Already in %s", name);
    } else if (coll_toggle(name, G.systems[G.gm_sys].id, G.gm_path) < 0) {
        snprintf(m, sizeof m, "That's the most collections (%d). Delete one first", MAX_COLLS);
    } else snprintf(m, sizeof m, "Added to %s", name);
    toast(m);
    int k = coll_find(name);
    if (k >= 0) cp_sel = k;
    colls_changed();
}

static void draw_colls(void) {
    char t[320];
    snprintf(t, sizeof t, "Collections  \xC2\xB7  %s", G.gm_label);
    draw_list(t, ncolls + 1, cp_sel, &cp_top, colls_label);
    if (!ncolls) draw_text(G.f_small, "Your own lists of games, each a tile on the Home screen", SCREEN_W / 2, 120, C_DIM, 1, SCREEN_W - 40);
    if (cp_sel >= ncolls) draw_footer("A  new collection with this game     B  back");
    else if (cp_del_armed) draw_footer("Deletes the collection, not its games.   X  delete     B  cancel");
    else draw_footer("A  add / take out     Y  rename     X  delete collection     B  back");
}

static void colls_input(enum Action a) {
    int n = ncolls + 1;
    if (a != A_X && a != A_NONE) {
        if (cp_del_armed && a == A_BACK) { cp_del_armed = 0; return; }
        cp_del_armed = 0;
    }
    if (a == A_UP && cp_sel > 0) cp_sel--;
    if (a == A_DOWN && cp_sel < n - 1) cp_sel++;
    if (a == A_PGUP) cp_sel = cp_sel > 8 ? cp_sel - 8 : 0;
    if (a == A_PGDN) cp_sel = cp_sel + 8 < n ? cp_sel + 8 : n - 1;
    if (a == A_BACK) { colls_leave(); return; }
    if (a == A_OK) {
        if (cp_sel >= ncolls) {
            if (ncolls >= MAX_COLLS) { char m[96]; snprintf(m, sizeof m, "That's the most collections (%d). Delete one first", MAX_COLLS); toast(m); }
            else kb_open("New collection", KB_COLL, "");
            return;
        }
        char name[48], m[160];
        snprintf(name, sizeof name, "%s", coll_names[cp_sel]);
        int r = coll_toggle(name, G.systems[G.gm_sys].id, G.gm_path);
        snprintf(m, sizeof m, r > 0 ? "Added to %s" : r == 0 ? "Taken out of %s" : "Could not change %s", name);
        toast(m);
        colls_changed();
    }
    if (a == A_Y && cp_sel < ncolls) {
        snprintf(cp_ren, sizeof cp_ren, "%s", coll_names[cp_sel]);
        kb_open("Rename collection", KB_COLLREN, cp_ren);
    }
    if (a == A_X && cp_sel < ncolls) {
        if (!cp_del_armed) { cp_del_armed = 1; return; }
        cp_del_armed = 0;
        char name[48], m[160];
        snprintf(name, sizeof name, "%s", coll_names[cp_sel]);
        coll_delete(name);
        snprintf(m, sizeof m, "Deleted the collection %s", name);
        toast(m);
        colls_changed();
    }
}

static void gm_select(void) {
    int it = G.gm_items[G.gm_sel];
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s", G.gm_path);
    switch (it) {
    case GM_PLAY: G.screen = G.gm_ret; launch(G.gm_sys, path); break;
    case GM_FRESH: G.screen = G.gm_ret; no_resume = 1; launch(G.gm_sys, path); break;
    case GM_INFO: G.info_scroll = 0; G.screen = SCR_INFO; break;
    case GM_CHEEVOS: ch_open(G.gm_sys, path); break;
    case GM_CONTROLS: G.ctl_sel = 0; G.ctl_scope = 0; G.screen = SCR_CONTROLS; break;
    case GM_FAV:
        if (G.gm_ret == SCR_GAMES && G.nroms && !strcmp(G.roms[G.game_sel].path, path)) list_toggle_fav();
        else toggle_fav(G.gm_sys, path);
        break;
    case GM_COLL: colls_open(); break;
    case GM_KIDS: kg_gm_select(); break;
    case GM_MINE: mine_gm_select(); break;
    case GM_STATES: qm_open_states(G.gm_sys, path); break;
    case GM_HIDE: hide_toggle(G.gm_sys, path); break;
    case GM_SEND:
        if (!strcmp(G.systems[G.gm_sys].id, "steam")) steamport_open_game(path);
        else snd_open_game(G.gm_sys, path);
        break;
    case GM_HOST_NET: case GM_HOST_LAN: {
        if (!G.wip[0]) { toast("Connect to Wi-Fi first"); break; }
        Net net = {it == GM_HOST_NET ? NET_HOST_INTERNET : NET_HOST_LAN, "", 0, ""};
        G.screen = G.gm_ret;
        launch_net(G.gm_sys, path, &net);
        break;
    }
    case GM_CORE: core_menu_for_all(); break;
    case GM_BEZEL: {
        /* this game's choice for all the console's games (Default: back to Settings') */
        const System *s = &G.systems[G.gm_sys];
        int m = gopt_int(G.gm_path, "bezel", -1);
        char msg[200];
        bezel_sys_set(s, m >= 0 && m < BZ_N ? m : -1);
        gopt_set(G.gm_path, "bezel", NULL);
        if (m >= 0 && m < BZ_N) snprintf(msg, sizeof msg, "%s %s: %s", tr("All"), s->name, tr(BZ_NAMES[m]));
        else snprintf(msg, sizeof msg, "%s %s: %s (%s)", tr("All"), s->name, tr("as in Settings"), tr(BZ_NAMES[bezel_default()]));
        toast(msg);
        break;
    }
    case GM_JOIN:
        if (!G.wip[0]) { toast("Connect to Wi-Fi first"); break; }
        join_open();
        break;
    case GM_DELETE:
        if (!G.gm_del_armed) {
            G.gm_del_armed = 1;                  /* the warning is in the menu's footer, not over it */
            break;
        }
        G.gm_del_armed = 0;
        if (delete_game(G.gm_sys, path)) {
            char m[300];
            snprintf(m, sizeof m, "Deleted %s", G.gm_label);
            toast(m);
            G.screen = G.gm_ret == SCR_GAMES ? SCR_GAMES : G.gm_ret;
        } else toast("Could not delete it (is the card read-only?)");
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
    unlink(RP("/tmp/ember-lobby.tsv"));
    char *argv[] = {"ember-netplay", "lobby", (char *)RP("/tmp/ember-lobby.tsv"), NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    if (pid > 0) G.lobby_pid = pid;
}

static void near_into_join(void);
/* hosts for this game and core, joinable ones first */
static void lobby_load(void) {
    G.nhosts = 0;
    FILE *f = fopen(RP("/tmp/ember-lobby.tsv"), "r");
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
    near_into_join();                     /* devices on this Wi-Fi first */
}

static void lobby_reap(void) {
    int st;
    if (pf_done(G.lobby_pid, &st)) {
        G.lobby_pid = 0;
        if (st == 0) lobby_load();
        else G.join_state = -1;
    }
}

static void near_into_join(void);
static void join_open(void) {
    G.screen = SCR_JOIN;
    G.join_sel = G.join_top = 0;
    G.nhosts = 0;
    near_into_join();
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
        draw_text(G.f_small, h->lan ? "on your Wi-Fi" : h->password ? "password" : !h->joinable ? "can't be reached" : h->session[0] ? "via relay" : "direct",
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
/* Every Home tile can be hidden here: Settings is no tile but the bottom stop of
   Home, so with everything hidden it is still the way back in. Rows: the lists
   (HOME_NAME, but Search, the top stop of Home), then each console that has games. */
static int homeset_top;
static void draw_homeset(void) {
    draw_header("Home screen");
    int n = homeset_rows(), rh = 33, top = 50, list_h = SCREEN_H - 34 - top - 30;
    int vis = list_h / rh;
    if (vis < 1) vis = 1;
    if (G.homeset_sel >= n) G.homeset_sel = n - 1;
    if (G.homeset_sel < homeset_top) homeset_top = G.homeset_sel;
    if (G.homeset_sel >= homeset_top + vis) homeset_top = G.homeset_sel - vis + 1;
    if (homeset_top > n - vis) homeset_top = n - vis > 0 ? n - vis : 0;
    int nl = homeset_lists();
    for (int r = homeset_top; r < n && r < homeset_top + vis; r++) {
        int k = homeset_row(r), y = top + (r - homeset_top) * rh, sel = r == G.homeset_sel;
        if (r == nl) fill(24, y - 2, SCREEN_W - 52, 1, C_DIM);   /* consoles start here */
        hot_add(12, y, SCREEN_W - 28, rh - 3, r, G.homeset_sel, A_DOWN, A_UP, 1);
        fill_round(12, y, SCREEN_W - 28, rh - 3, 12, sel ? C_ACCENT : C_PANEL);
        const char *name = k >= HS_SYS ? sys_name(k - HS_SYS) : HOME_NAME[k];
        const char *st = homeset_shown(k) ? "Shown" : "Hidden";
        draw_text(G.f_med, name, 30, y + 1, sel ? C_DARK : C_TEXT, 0, SCREEN_W - 230);
        draw_text(G.f_med, st, SCREEN_W - 34, y + 1, sel ? C_DARK : homeset_shown(k) ? C_DIM : C_ACCENT2, 2, 0);
    }
    if (n > vis) {                                    /* where you are in the list */
        int bh = list_h * vis / n, by = top + (list_h - bh) * homeset_top / (n - vis);
        fill_round(SCREEN_W - 10, by, 4, bh, 2, C_DIM);
    }
    static const char *about[NHOME] = {"Games you marked with Y.", "The games you played last.",
        "Every game two or more people can play together.", "Every game three or four people can play together.",
        "Well-rated games you haven't played, like the ones you play most.", "Look through every console by name.",
        "Every console's games grouped by kind: platform, RPG, racing...",
        "The time in other cities, alarms (they wake the device from sleep), a timer and a stopwatch.",
        "A family calendar for the house: day, week, month and year, events from the companion app or Google/Apple links.",
        "Your photos, and a photo frame for the house. Add them from the companion app's Photos page.",
        "The games you've played longest, with their play time.",
        "A game picked for you every day. Play it 10 minutes a day to keep your streak going.",
        "Your own music (it keeps playing while you browse) and videos, from the music and videos folders.",
        "Your games as shelves of boxes: Favorites, collections, each console.",
        "The games you picked yourself, in your order.",
        "Your own collections (X on a game > Collections), one tile each.",
        "Switch player. Shown when there are two or more players.",
        "Shown when someone on this Wi-Fi is hosting a game."};
    int k = homeset_row(G.homeset_sel);
    const char *ab = k >= HS_SYS ? "Its games still show in Search, Recent and Shelves."
                   : about[k];
    draw_text(G.f_small, ab, 30, top + vis * rh + 2, C_DIM, 0, SCREEN_W - 60);
    draw_footer("A  show/hide     Y  show all/hide all     B  back");
}

static void homeset_set(int k, int on) {
    if (k >= HS_SYS) home_sys_off[k - HS_SYS] = !on;
    else { G.home_flags[k] = on; pref_set_int(HOME_PREF[k], on); }
}

static void homeset_toggle(int r) {
    int k = homeset_row(r);
    homeset_set(k, !homeset_shown(k));
    if (k >= HS_SYS) home_sys_save();
    G.coll_dirty |= COLL_ALL;
    build_tiles();
}

/* Y: hide everything, or show everything again if all are hidden */
static void homeset_all(void) {
    int any = 0, n = homeset_rows();
    for (int r = 0; r < n; r++) any |= homeset_shown(homeset_row(r));
    for (int r = 0; r < n; r++) homeset_set(homeset_row(r), !any);
    home_sys_save();
    G.coll_dirty |= COLL_ALL;
    build_tiles();
    toast(any ? "Everything hidden. Settings stays at the bottom of Home" : "Everything shown");
}

static void power_action(int which) {
    if (which == 0) { G.screen = SCR_HOME; return; }
#ifdef EMBER_DESKTOP
    if (which == 1) {
        /* Switch to Desktop: on SteamOS and Bazzite, their session switch; else Ember ends */
        dk_to_desktop();
        G.running = 0;
        return;
    }
    if (which == 2) { fullscreen_set(G.windowed); return; }
    G.running = 0;
    return;
#else
    if (which == 1) {                       /* sleep: ember-hwd does the work */
        char *argv[] = {"ember-sleep", NULL};
        run_quiet(argv);
        return;
    }
    video_down();
    sync();
    if (system(which == 2 ? "reboot" : "poweroff") != 0) { /* not here */ }
    G.running = 0;
#endif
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

static void fullscreen_set(int on);
static void bootlogo_write(void);
/* switch to a theme by its name (Get themes & games: "use it") */
static void theme_use_name(const char *name) {
    themes_load();
    int i = theme_find(name);
    if (i < 0) { toast("The theme isn't ready yet: try again in a second"); return; }
    if (THEMES[i].style >= 0) { ui_style = THEMES[i].style; pref_set_int("ember/style", ui_style); }
    theme_apply(i);
    tcache_clear();
    pref_set_int("ember/theme", theme_sel < NBUILTIN ? theme_sel : 0);
    pref_set_str("ember/theme_name", THEMES[theme_sel].name);
    bootlogo_write();
    char m[96];
    snprintf(m, sizeof m, "Using %s", THEMES[theme_sel].name);
    toast(m);
}
static void settings_change(int d) {
    if (tv_set_change(G.set_sel, d)) return;
    switch (G.set_sel) {
    case SET_BRIGHT: if (G.bright >= 0) { brightness_set(G.bright + d); } break;
    case SET_VOL: volume_set(G.volume + d); break;
    case SET_TZ: tz_step(d); break;
    case SET_THEMERAND: pref_set_int("ember/theme_random", !pref_int("ember/theme_random", 0)); break;
    case SET_TEXTSIZE: ts_size_step(d); break;
    case SET_TIPS: tips_change(); break;
    case SET_PWRHOLD: {
        static const int HOLD_S[5] = {0, 2, 3, 4, 6};
        int cur = pref_int("power_hold", 3), k = 2;
        for (int i = 0; i < 5; i++) if (HOLD_S[i] == cur) k = i;
        k = (k + 5 + d) % 5;
        pref_set_int("power_hold", HOLD_S[k]);
        toast(HOLD_S[k] ? "Hold the power button this long: your game saves and the device turns off. A short press still sleeps"
                        : "Holding the power button does nothing (the power chip still cuts off after a long hold)");
        break;
    }
    case SET_FONT: ts_font_step(d); break;
    case SET_TATE: {
        int m = (pref_int("ember/tate", 0) % 3 + 3 + d) % 3;
        pref_set_int("ember/tate", m);
        toast(tr(m ? "Upright arcade games (Galaga, 1942...) fill the screen: hold it sideways. Per game: X > Hold it"
                   : "Upright arcade games stay upright, in the middle of the screen"));
        break;
    }
    case SET_UPDCHAN: upd_channel_set(!upd_channel_test()); break;
    case SET_THEME:
        if (NTHEMES > 0) {
            /* a theme that asks for a style gets it (Style can still change it after) */
            int nx = ((theme_sel + d) % NTHEMES + NTHEMES) % NTHEMES;
            if (THEMES[nx].style >= 0) { ui_style = THEMES[nx].style; pref_set_int("ember/style", ui_style); }
        }
        theme_apply(theme_sel + d);
        tcache_clear();
        pref_set_int("ember/theme", theme_sel < NBUILTIN ? theme_sel : 0);
        pref_set_str("ember/theme_name", THEMES[theme_sel].name);
        bootlogo_write();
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
    case SET_SAVER: {
        int cur = pref_int("ember/saver", 5), k = 2;
        for (int i = 0; i < NSAVER; i++) if (SAVER_MIN[i] == cur) k = i;
        pref_set_int("ember/saver", SAVER_MIN[(k + NSAVER + d) % NSAVER]);
        break;
    }
    case SET_FFSOUND: {
        int m = (pref_int("ember/ff_sound", 0) % 3 + 3 + d) % 3;
        pref_set_int("ember/ff_sound", m);
        static const char *what[3] = {"Fast-forward keeps the music at its normal pitch (with small skips)",
                                      "Fast-forward plays the sound faster and higher", "Fast-forward is silent"};
        toast(what[m]);
        break;
    }
    case SET_FULLSCREEN: fullscreen_set(G.windowed); break;
    case SET_STYLE:
        ui_style = (ui_style + d + NSTYLES) % NSTYLES;
        pref_set_int("ember/style", ui_style);
        theme_apply(theme_sel);                  /* makes (or drops) the blurred wallpaper */
        break;
    case SET_SAVERSOUND: pref_set_int("ember/saver_sound", !pref_int("ember/saver_sound", 1)); break;
    case SET_MUSIC: music_games_change(d); break;
    case SET_STARTSND: pref_set_int("ember/startup_sound", !pref_int("ember/startup_sound", 1)); break;
    case SET_SAVERPICK: {
        int m = (pref_int("ember/saver_pick", 0) % 3 + 3 + d) % 3;
        pref_set_int("ember/saver_pick", m);
        saver_nseen = 0;
        static const char *what[3] = {"The screensaver shows any game in your library",
                                      "The screensaver leans toward the kinds of games you play",
                                      "The screensaver shows games you haven't played yet"};
        toast(what[m]);
        break;
    }
    case SET_PREVIEWS: pref_set_int("ember/previews", !pref_int("ember/previews", 1)); break;
    case SET_FILTER: pref_set_int("ember/filter", (pref_int("ember/filter", 0) % NFILTERS + NFILTERS + d) % NFILTERS); break;
    case SET_INTSCALE: {
        int m = (picture_fit() + 3 + d) % 3;
        pref_set_int("ember/fit", m);
        static const char *what[3] = {"Games keep their own shape, as large as the screen allows",
                                      "Games are scaled by whole pixels: sharpest, with a border",
                                      "Games fill the whole screen (slightly stretched)"};
        toast(what[m]);
        break;
    }
    case SET_PADS: {
        int m = (pref_int("ember/pads", 0) % 3 + 3 + d) % 3;
        pref_set_int("ember/pads", m);
        static const char *what[3] = {"Bluetooth/USB controllers play as player 1 (player 2 and up in multiplayer games on the built-in screen)",
                                      "Bluetooth/USB controllers always play as player 1, with the built-in controls",
                                      "Bluetooth/USB controllers are always player 2 and up"};
        toast(what[m]);
        break;
    }
    case SET_BORDER: {
        int m = (bezel_default() + BZ_N + d) % BZ_N;
        pref_set_int("ember/border", m);
        static const char *what[BZ_N] = {"No bezels: games show as usual (one game or console can still have its own: X on a game > Bezel)",
                                         "Games get a frame in the theme's colours where the screen has room",
                                         "Games get their own picture, else their console's (Download bezels), else the theme frame"};
        toast(what[m]);
        break;
    }
    case SET_HIDDEN:
        if (!hidden_shown() && !(hid_dirty ? (hid_build(), nhid) : nhid)) { toast("No hidden games yet: X on a game > Hide game"); break; }
        hid_show = !hidden_shown();
        pref_set_int("ember/show_hidden", hid_show);
        refresh_systems();
        load_recent();
        toast(hid_show ? "Hidden games show in the lists, marked (hidden). X > Unhide game puts one back for good"
                       : "Hidden games are left out of every list");
        break;
    case SET_QMENU:
    {
        pref_set_int("ember/qmenu", (qm_mode() + 3 + d) % 3);
        static const char *what[3] = {"M in a game: a quick menu at once over the paused game (resume, save states with pictures, options). B goes back to the game",
                                      "M in a game: Ember's own menu with save slots in a grid. The game closes and reopens around it, a few seconds on PlayStation",
                                      "M in a game: RetroArch's whole menu"};
        toast(what[qm_mode()]);
    }
        break;
    case SET_BOOTRESUME:
        pref_set_int("ember/boot_resume", !pref_int("ember/boot_resume", 0));
        toast(pref_int("ember/boot_resume", 0) ? "Ember starts the last game where you left it. Press B during the start-up animation for the home screen"
                                               : "Ember starts on the home screen");
        break;
    case SET_REWIND:
        pref_set_int("ember/rewind", !pref_int("ember/rewind", 1));
        toast(pref_int("ember/rewind", 1) ? "Rewind on: hold L2 (or SELECT + L2). Not on GBA, PlayStation and other heavy consoles, where it makes games lag"
                                          : "Rewind off: fast-forward still works");
        break;
    case SET_FFSPEED: {
        int k = (ff_speed_index() + NFF_SPEEDS + d) % NFF_SPEEDS;
        pref_set_int("ember/ff_speed", FF_SPEEDS[k]);
#ifdef EMBER_DESKTOP
        toast(FF_SPEEDS[k] ? "Fast-forward up to this speed. Heavier consoles go as fast as this device can run them"
                           : "Fast-forward as fast as this device can run the game");
#else
        toast("Holding R2 goes at this speed. In a game, SELECT + R2 steps through 2x, 3x, 4x, 6x, Max and off");
#endif
        break;
    }
    case SET_FFKEYS: {
        int m = (pref_int("ember/ffrw_keys", 0) + 3 + d) % 3;
        pref_set_int("ember/ffrw_keys", m);
        static const char *what[3] = {
            "Auto: R2 / L2 alone where games don't use them (Game Boy, NES, SNES, Mega Drive...), SELECT + R2 / L2 elsewhere",
            "R2 / L2 alone on every console: hold R2 to fast-forward, L2 to rewind. Games lose L2 and R2 (PlayStation, N64...)",
            "SELECT + R2 / L2 on every console: R2 and L2 stay game buttons everywhere"};
        toast(what[m]);
        break;
    }
    case SET_PERF: {
        /* order when stepping: Auto, Balanced, Battery saver, Maximum */
        static const int order[4] = {3, 0, 1, 2};
        int cur = pref_int("perf_mode", 3), k = 0;
        for (int i = 0; i < 4; i++) if (order[i] == cur) k = i;
        int m = order[(k + 4 + d) % 4];
        pref_set_int("perf_mode", m);
        static const char *what[4] = {"Balanced: full speed when a game needs it", "Battery saver: CPU capped at 1 GHz",
                                      "Maximum: CPU at 1.5 GHz all the time, uses more battery",
                                      "Auto: Maximum while plugged in, Balanced on battery"};
        toast(what[m]);
        break;
    }
    case SET_CONFIRM:
        confirm_b = !confirm_b;
        pref_set_int("ember/confirm_b", confirm_b);
        toast(confirm_b ? "B now confirms and A cancels, in menus and games" : "A now confirms and B cancels, in menus and games");
        break;
    case SET_LANG: {
        int m = (lang_sel + NLANGS + d) % NLANGS;
        lang_load(m);
        pref_set_str("ember/language", LANGS[m][0]);
        tcache_clear();
        break;
    }
    case SET_CLOUD: cloud_change(d); break;
    case SET_BOOTLOGO: {
        int m = (pref_int("ember/bootlogo", 0) % 3 + 3 + d) % 3;
        pref_set_int("ember/bootlogo", m);
        bootlogo_write();
        if (m == 1) toast("Put bootlogo.png or bootlogo.jpg on the games card (ROMS)");
        break;
    }
    case SET_NIGHT: {
        int m = (pref_int("ember/night", 0) % 3 + 3 + d) % 3;
        pref_set_int("ember/night", m);
        if (m == 1) toast("Night light on: warmer colours here and in games (not in ports)");
        if (m == 2) toast("Night light comes on by itself from 8 PM to 7 AM");
        break;
    }
    case SET_COLOR: {
        int m = (color_mode() + NCOLOR + d) % NCOLOR;
        pref_set_int("ember/color", m);
        if (m) toast("In games, from the next one started. Ember's own screens keep their theme.");
        break;
    }
    case SET_BATOSD: {
        int m = ((pref_int("battery_osd", 1) % 3 + 3) % 3 + 3 + d) % 3;
        pref_set_int("battery_osd", m);
        toast(m == 0 ? "No battery messages in games (low battery warnings stay)" : m == 1 ? "In games: the battery level each time it drops 10%"
                     : "In games: the battery and the time at the start, then each 10% drop");
        break;
    }
    case SET_CHANNELS: {
        int m = (channels_mode() + 3 + d) % 3;
        static const char *ARG[3] = {"stereo", "swap", "mono"};
        char *argv[] = {"ember-volume", "channels", (char *)ARG[m], NULL};
        if (run_quiet(argv) == 0) toast(m == 2 ? "Mono: the same sound on both sides" : m == 1 ? "Left and right swapped" : "Stereo");
        else toast("Couldn't change the sound channels");
        break;
    }
    case SET_NAVSND: {
        int m = ((pref_int("ember/navsnd", 0) % 3 + 3) % 3 + 3 + d) % 3;
        pref_set_int("ember/navsnd", m);
        navsnd_play(1);
        break;
    }
    case SET_WARMTH: {
        pref_set_int("ember/night_warmth", (pref_int("ember/night_warmth", 1) % 3 + 3 + d) % 3);
        if (!night_on()) toast("Turn Night light on to see it");
        break;
    }
    case SET_GAMEVIEW: pref_set_int(view_key(), (game_view() + NVIEWS + d) % NVIEWS); break;
    case SET_AUTOSLEEP: case SET_AUTOSLEEP_AC: {
        const char *key = G.set_sel == SET_AUTOSLEEP ? "ember/auto_sleep" : "ember/auto_sleep_ac";
        int cur = pref_int(key, G.set_sel == SET_AUTOSLEEP ? 10 : 0), k = 0;
        for (int i = 0; i < NAUTOSLEEP; i++) if (AUTOSLEEP_MIN[i] == cur) k = i;
        pref_set_int(key, AUTOSLEEP_MIN[(k + NAUTOSLEEP + d) % NAUTOSLEEP]);
        toast(G.set_sel == SET_AUTOSLEEP ? "Unplugged and left alone, it sleeps after this long. Alarms still ring."
                                         : "Plugged in and left alone, it sleeps after this long. Alarms still ring.");
        break;
    }
    case SET_LOWWARN: case SET_LOWOFF: {
        int warn = G.set_sel == SET_LOWWARN;
        const int *opt = warn ? LOWBAT_WARN : LOWBAT_OFF;
        const char *key = warn ? "low_battery" : "low_battery_off";
        int cur = pref_int(key, warn ? 15 : 4), k = 0;
        for (int i = 0; i < NLOWBAT; i++) if (opt[i] == cur) k = i;
        pref_set_int(key, opt[(k + NLOWBAT + d) % NLOWBAT]);
        toast(warn ? "A message in the game and here, and the red light blinks. Again every 5% lower."
                   : "Counts down 30 seconds, then saves your game and turns off before the battery dies. Plugging in stops it.");
        break;
    }
    case SET_SLEEPOFF: {
        int cur = pref_int("sleep_poweroff", 2), k = 1;
        for (int i = 0; i < NSLEEP_OFF; i++) if (SLEEP_OFF_MIN[i] == cur) k = i;
        k = (k + NSLEEP_OFF + d) % NSLEEP_OFF;
        pref_set_int("sleep_poweroff", SLEEP_OFF_MIN[k]);
        toast("Asleep this long on battery, it turns off to save it. Never while plugged in or with an alarm set.");
        break;
    }
    case SET_RUMBLE: {
        int m = (pref_int("ember/rumble", 0) % 3 + 3 + d) % 3;
        pref_set_int("ember/rumble", m);
        static const char *what[3] = {"Games that have rumble, and some that don't (Final Fantasy VII...)",
                                      "Only games made with rumble", "No rumble in games"};
        toast(what[m]);
        break;
    }
    case SET_DPAD: {
        int m = ((pref_int("dpad_filter", 0) & 3) + 4 + d) % 4;
        pref_set_int("dpad_filter", m);
        static const char *what[4] = {"D-pad filter off", "Light: ignores brief false diagonals",
                                      "Strong: diagonals must be held a moment", "4-way: no diagonals at all"};
        toast(what[m]);
        break;
    }
    case SET_USBPOWER: {
        int m = !pref_int("usb_hub_power", 0);
        pref_set_int("usb_hub_power", m);
        write_int_file(USB_HOST_VBUS, m ? 0 : 1);    /* ember-hwd does it too, within 3 s */
        toast(m ? "USB-C hub: never powered by the console, it charges from the hub's charger"
                : "USB-C hub: powered by the console, unless a charger is plugged into it");
        break;
    }
    case SET_PLUGGED: {
        int m = (pref_int("charge_bypass", 0) % 3 + 3 + d) % 3;
        pref_set_int("charge_bypass", m);
        static const char *what[3] = {"Plugged in: asks whether to charge or run from the charger",
                                      "Plugged in: runs from the charger, battery rests", "Plugged in: charges the battery"};
        toast(what[m]);
        break;
    }
    }
}

static void settings_select(void) {
    switch (G.set_sel) {
    case SET_WIFI: open_wifi(); break;
    case SET_BT: open_bt(); break;
    case SET_WEB:
        /* on (if it was off), and its address as a QR code for the phone */
        if (!pref_int("webshare", 0)) {
            char *argv[] = {"ember-webshare", "on", NULL};
            run_quiet(argv);
            pref_set_int("webshare", 1);
        }
        G.screen = SCR_WEBQR;
        G.wifi_poll_at = 0;                  /* the address as it is now */
        break;
    case SET_RA: ra_load(); G.ra_sel = 0; G.screen = SCR_CHEEVOS; break;
    case SET_CTRLS: pads_open(-1, NULL); break;
    case SET_USBPOWER:
        if (usbhub_state() == 1) {
            write_int_file(USB_HOST_CHECK, 1);
            toast("Looking for a charger in the hub (its controllers pause for a moment)");
        } else settings_change(1);
        break;
    case SET_PLUGGED: case SET_DPAD: case SET_GMENU: case SET_FILTER: case SET_INTSCALE: case SET_BORDER:
    case SET_REWIND: case SET_QMENU: case SET_BOOTRESUME: case SET_HIDDEN: case SET_FFKEYS: case SET_FFSPEED: case SET_PERF: case SET_SLEEPOFF: case SET_LOWWARN: case SET_LOWOFF: case SET_AUTOSLEEP: case SET_AUTOSLEEP_AC: case SET_GAMEVIEW: case SET_BOOTLOGO: case SET_NIGHT: case SET_WARMTH: case SET_LANG: case SET_PREVIEWS: case SET_SAVER: case SET_CONFIRM: case SET_PADS: case SET_SAVERSOUND: case SET_FFSOUND: case SET_STARTSND: case SET_SAVERPICK: case SET_FULLSCREEN: case SET_STYLE: case SET_RUMBLE:
    case SET_TVLAYOUT: case SET_TVSIZE: case SET_TVPAIR: case SET_COLOR: case SET_BATOSD: case SET_CHANNELS: case SET_NAVSND: case SET_MUSIC: case SET_THEMERAND: case SET_TATE: case SET_TEXTSIZE: case SET_FONT: case SET_PWRHOLD: case SET_TIPS: settings_change(1); break;
    case SET_QMROWS: qr_sel = 0; G.screen = SCR_QMROWS; break;
    case SET_HOME: G.homeset_sel = 0; homeset_top = 0; G.screen = SCR_HOMESET; break;
    case SET_BATHIST: G.screen = SCR_BATHIST; break;
    case SET_STATS: stats_open(); break;
#ifndef EMBER_DESKTOP
    case SET_CARDCHECK: cardcheck_go(); break;
    case SET_RESET: reset_go(); break;
    case SET_STICKCAL: stickcal_open(); break;
    case SET_USBDRIVE: usbdrive_open(); break;
    case SET_HOTSPOT: hotspot_open(); break;
    case SET_NETINFO: netinfo_open(); break;
    case SET_PADLINK: padlink_open(); break;
    case SET_DEVNAME: devname_open(); break;
    case SET_UPDCHAN: upd_channel_set(!upd_channel_test()); break;
#endif
    case SET_NICK: { char n[64]; pref_str("ember/netplay_name", n, sizeof n); kb_open("Netplay name", KB_NICK, n); break; }
    case SET_ART: scrape_open(); break;
    case SET_BZGET: scrape_start_kind(2); break;
    case SET_CHECK: chk_open(); break;
    case SET_LIGHTS: lights_open(); break;
    case SET_PORTMASTER: pm_start(); break;
    case SET_PORTUPD: eupd_select(); break;
    case SET_NETSHARE: share_open(); break;
    case SET_GET: get_open(); break;
    case SET_STEAMPORT: steamport_open(); break;
    case SET_SHAREART:
        /* copies EmberOS's box art next to the games and lists it in gamelist.xml,
           so Knulli/Batocera/ES-DE on the same card see it too */
        if (G.players_pid <= 0) {
            char *argv[] = {"ember-media", "export", NULL};
            pf_pid pid = pf_spawn(argv, PF_QUIET);
            if (pid > 0) { G.players_pid = pid; toast("Sharing box art with other systems on this card"); }
        }
        break;
    case SET_STREAM: G.stream_sel = 0; G.screen = SCR_STREAM; break;
    case SET_SYNC: {
        int on = !pref_int("save_sync", 0);
        if (system(on ? "ember-sync on >/dev/null 2>&1" : "ember-sync off >/dev/null 2>&1") != 0) { /* shown below */ }
        toast(on ? "Save sync on: pair it from your computer (address in About)" : "Save sync off");
        break;
    }
    case SET_RECEIVE: rcv_toggle(); break;
    case SET_SENDSAVES: snd_open_all(); break;
    case SET_CLOUD: cloud_toggle(); break;
    case SET_CLOUDNOW: cloud_now(CLOUD_SYNC); break;
    case SET_CLOUDBAK: cloud_now(CLOUD_BACKUP); break;
    case SET_CLOUDRES: cloud_now(CLOUD_RESTORE); break;
    case SET_RESCAN: rescan(); break;
    case SET_UPDATE: update_open(); break;
#ifdef __ANDROID__
    case SET_EMUS: an_settings(); break;
#elif defined(EMBER_DESKTOP)
    case SET_EMUS: emus_open(); G.screen = SCR_EMUS; break;
#endif
    case SET_SUPPORT: G.screen = SCR_SUPPORT; break;
    case SET_REPORT: report_start(); break;
    case SET_KID: kid_start(); break;
    case SET_KIDGAMES: kidpick_open(); break;
    case SET_MYGAMES: minepick_open(); break;
    case SET_PROFILES: prof_open(SCR_SETTINGS, 0); break;
    case SET_PROFASK:
        pref_set_int("ember/player_ask", !pref_int("ember/player_ask", 1));
        toast(pref_int("ember/player_ask", 1) ? "With two or more players, Ember asks who's playing when it starts" : "Ember starts as whoever played last. Switch on the home screen's Who's playing tile");
        break;
    case SET_ABOUT: G.about_scroll = 0; G.screen = SCR_ABOUT; break;
    case SET_SETUP: welcome_open(SCR_SETTINGS); break;
    }
}

/* ---------- game switcher (SELECT): recent games with where you left off ----------
   RetroArch saves a resume point when a game is closed (savestate_auto_save)
   and, with savestate_thumbnail_enable, a picture of that moment beside it:
   /roms/saves/<game's folder>/<game>.state.auto.png */
static SDL_Texture *sw_tex;
static int sw_tex_for = -1;

static void switch_open(void) {
    load_recent();
    if (!G.nrecent) { toast("Play a game and it shows up here"); return; }
    G.recent_sel = 0;
    sw_tex_for = -1;
    G.sw_ret = G.screen;
    G.screen = SCR_SWITCH;
}

static SDL_Texture *switch_shot(int i) {
    if (sw_tex_for == i) return sw_tex;
    if (sw_tex) SDL_DestroyTexture(sw_tex);
    sw_tex = NULL;
    sw_tex_for = i;
    const char *rom = G.recent[i].path;
    char dir[PATH_LEN], base[512], p[PATH_LEN * 2];
    snprintf(dir, sizeof dir, "%s", rom);
    char *sl = strrchr(dir, '/');
    snprintf(base, sizeof base, "%s", sl ? sl + 1 : rom);
    if (sl) *sl = 0;
    char *dot = strrchr(base, '.');
    if (dot) *dot = 0;
    const char *folder = strrchr(dir, '/');
    folder = folder ? folder + 1 : dir;
    char sd[PATH_LEN];
    prof_saves_dir(sd, sizeof sd);
    snprintf(p, sizeof p, "%s/%s/%s.state.auto.png", sd, folder, base);
    SDL_Surface *sf = file_exists(p) ? IMG_Load(p) : NULL;
    if (sf) {
        sw_tex = SDL_CreateTextureFromSurface(G.ren, sf);
        SDL_FreeSurface(sf);
        return sw_tex;
    }
    return NULL;
}

static void draw_switch(void) {
    SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(G.ren);
    draw_wallpaper();
    int i = G.recent_sel;
    Recent *r = &G.recent[i];
    int si = find_system(r->sys);
    SDL_Texture *t = switch_shot(i);
    int x = 60, y = 40, w = SCREEN_W - 120, h = 330;
    fill_round(x - 6, y - 6, w + 12, h + 12, 14, C_PANEL);
    if (t) draw_art(t, x, y, w, h);
    else {
        SDL_Texture *art = art_for(si >= 0 ? G.systems[si].id : r->sys, r->path);
        if (art) draw_art(art, x, y, w, h);
        else draw_text(G.f_small, "No picture yet: it's saved the next time you close this game", SCREEN_W / 2, y + h / 2 - 10, C_DIM, 1, w - 20);
    }
    const char *b = strrchr(r->path, '/');
    char label[256];
    make_label(b ? b + 1 : r->path, label, sizeof label);
    draw_text(G.f_med, label, SCREEN_W / 2, y + h + 18, C_TEXT, 1, SCREEN_W - 40);
    char sub[96];
    snprintf(sub, sizeof sub, "%s   %d / %d", si >= 0 ? G.systems[si].name : r->sys, i + 1, G.nrecent);
    draw_text(G.f_small, sub, SCREEN_W / 2, y + h + 50, C_DIM, 1, 0);
    if (i > 0) draw_text(G.f_big, "<", 22, y + h / 2 - 40, C_ACCENT, 1, 0);
    if (i < G.nrecent - 1) draw_text(G.f_big, ">", SCREEN_W - 22, y + h / 2 - 40, C_ACCENT, 1, 0);
    draw_footer("A  resume     LEFT/RIGHT  switch game     B  close");
}

static void switch_input(enum Action a) {
    if (a == A_LEFT && G.recent_sel > 0) G.recent_sel--;
    if (a == A_RIGHT && G.recent_sel < G.nrecent - 1) G.recent_sel++;
    if (a == A_BACK || a == A_CANCEL) G.screen = G.sw_ret;
    if (a == A_OK) {
        Recent *r = &G.recent[G.recent_sel];
        int si = find_system(r->sys);
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s", r->path);
        G.screen = G.sw_ret;
        if (si >= 0 && file_exists(path)) {
            if (sw_tex) SDL_DestroyTexture(sw_tex);
            sw_tex = NULL; sw_tex_for = -1;
            launch(si, path);
        }
        else toast("That game isn't on the card any more");
    }
}

#include "quickmenu.h"           /* Ember's in-game menu, save-state slots, resume on start-up */
#include "profiles.h"            /* Who's playing: each player's own saves, favourites, play time */
#include "kidgames.h"            /* Kids' games: what Kid mode shows, picked by hand */
#include "lights.h"              /* Stick lights (RG40XX H/V, CubeXX) */
#include "daily.h"               /* Today's game: a game picked each day, streaks per player */
#include "stats.h"               /* Play stats: time per console and game, play style, a web page of it */
#ifndef EMBER_DESKTOP
#include "devcare.h"             /* card check, reset settings, stick calibration (handhelds) */
#include "netextra.h"            /* USB drive, play without a router, network details */
#include "padlink.h"             /* the handheld as a controller for a computer */
#endif

/* ---------- game streaming (Moonlight; backend ember-stream) ----------
   Streams from a PC running Sunshine (or NVIDIA GameStream). Pair once with a
   PIN typed on the PC, then stream its desktop or Steam Big Picture. */
static pf_pid stream_pair_pid;
static const char *STREAM_ITEMS[4] = {"PC address", "Pair with this PC", "Stream the desktop", "Stream Steam Big Picture"};

static void stream_run(const char *app) {
    char host[64];
    pref_str("ember/stream_host", host, sizeof host);
    if (!host[0]) { toast("Enter your PC's address first"); return; }
    if (!wifi_online_now()) { toast("Connect to Wi-Fi first"); return; }
    splash("Streaming", host, "To stop: press START + M", 1500);
    music_stop();
    video_down();
    close_pads();
    char *argv[] = {"ember-stream", "stream", host, (char *)app, NULL};
    pf_pid pid = pf_spawn(argv, 0);
    int st = pid > 0 ? pf_wait(pid) : -1;
    G.last_input = SDL_GetTicks();       /* streaming wasn't idling either */
    if (video_up() != 0) { G.running = 0; return; }
    open_pads();
    G.held = A_NONE;
    if (st == 2) toast("Pair with the PC first");
    else if (pid > 0 && st > 0) toast("Couldn't reach the PC (is Sunshine running?)");
}

static void stream_pair(void) {
    char host[64];
    pref_str("ember/stream_host", host, sizeof host);
    if (!host[0]) { toast("Enter your PC's address first"); return; }
    if (stream_pair_pid > 0) return;
    unlink(RP("/tmp/ember-stream.status"));
    char *argv[] = {"ember-stream", "pair", host, NULL};
    pf_pid pid = pf_spawn(argv, PF_QUIET);
    stream_pair_pid = pid;
}

static void draw_stream(void) {
    if (pf_done(stream_pair_pid, NULL)) stream_pair_pid = 0;
    draw_header("Game streaming");
    char host[64], v[96];
    pref_str("ember/stream_host", host, sizeof host);
    for (int i = 0; i < 4; i++) {
        int y = 70 + i * 60, sel = i == G.stream_sel;
        fill_round(20, y, SCREEN_W - 40, 50, 12, sel ? C_ACCENT : C_PANEL);
        draw_text(G.f_med, STREAM_ITEMS[i], 40, y + 12, sel ? C_DARK : C_TEXT, 0, 0);
        if (i == 0) {
            snprintf(v, sizeof v, "%s", host[0] ? host : "not set");
            draw_text(G.f_med, v, SCREEN_W - 40, y + 12, sel ? C_DARK : C_DIM, 2, 0);
        }
    }
    char line[160] = "";
    FILE *f = fopen(RP("/tmp/ember-stream.status"), "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    char msg[200];
    if (!strncmp(line, "pin ", 4)) snprintf(msg, sizeof msg, "On your PC, enter PIN  %s  in Sunshine's web page (PIN tab)", line + 4);
    else if (!strncmp(line, "paired", 6)) snprintf(msg, sizeof msg, "Paired. Choose what to stream.");
    else if (!strncmp(line, "failed", 6)) snprintf(msg, sizeof msg, "Pairing failed: %s", line[6] ? line + 7 : "check the address");
    else snprintf(msg, sizeof msg, "Install Sunshine (free) on your PC, then pair once. Stop streaming: START + M.");
    wrap_center = 1;
    draw_wrapped(G.f_small, tr(msg), 20, 322, SCREEN_W - 40, 24, 0, 3, C_TEXT);
    wrap_center = 0;
    draw_footer("A  choose     B  back");
}

static void stream_input(enum Action a) {
    if (a == A_UP) G.stream_sel = (G.stream_sel + 3) % 4;
    if (a == A_DOWN) G.stream_sel = (G.stream_sel + 1) % 4;
    if (a == A_BACK) G.screen = SCR_SETTINGS;
    if (a == A_OK) {
        char host[64];
        pref_str("ember/stream_host", host, sizeof host);
        if (G.stream_sel == 0) kb_open("Game streaming", KB_STREAMIP, host);
        else if (G.stream_sel == 1) stream_pair();
        else stream_run(G.stream_sel == 2 ? "Desktop" : "Steam Big Picture");
    }
}

/* ---------- boot logo: DATA/bootlogo.raw, copied to the screen at boot
   (S06bootlogo) as raw 32-bit pixels, the panel's size (720x480 on the RG34XX). "ember/bootlogo": 0 the theme's
   (name on the theme colours), 1 your picture (ROMS/bootlogo.png or .jpg), 2 off ---------- */

static void logo_rects(int w, SDL_Rect *mark, SDL_Rect *word);

/* the LCD_W x 480 picture as the panel takes it, or NULL when it already is */
static SDL_Surface *bootlogo_panel(SDL_Surface *sf) {
    int pw = lcd_pw, ph = lcd_ph;
    if (pw <= 0 || ph <= 0 || (pw == sf->w && ph == sf->h)) return NULL;
    SDL_Surface *out = SDL_CreateRGBSurfaceWithFormat(0, pw, ph, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!out) return NULL;
    SDL_FillRect(out, NULL, SDL_MapRGB(out->format, C_BG.r, C_BG.g, C_BG.b));
    if (lcd_turn && pw == sf->h && ph == sf->w) {
        /* turned: panel pixel (x, y) shows picture pixel (W-1-y, x) at 270
           (left side up), (y, H-1-x) at 90 */
        SDL_LockSurface(sf);
        SDL_LockSurface(out);
        for (int y = 0; y < ph; y++) {
            Uint32 *row = (Uint32 *)((Uint8 *)out->pixels + y * out->pitch);
            for (int x = 0; x < pw; x++) {
                int sx = lcd_turn == 270 ? sf->w - 1 - y : y, sy = lcd_turn == 270 ? x : sf->h - 1 - x;
                row[x] = *(Uint32 *)((Uint8 *)sf->pixels + sy * sf->pitch + sx * 4);
            }
        }
        SDL_UnlockSurface(out);
        SDL_UnlockSurface(sf);
        return out;
    }
    double k = fmin((double)pw / sf->w, (double)ph / sf->h);
    SDL_Rect r = {0, 0, (int)(sf->w * k), (int)(sf->h * k)};
    r.x = (pw - r.w) / 2; r.y = (ph - r.h) / 2;
    SDL_BlitScaled(sf, NULL, out, &r);
    return out;
}

/* what the picture is made from, as text: the same text, the same picture */
static void bootlogo_key(int mode, char *key, size_t n) {
    char f[5][PATH_LEN + 32];
    snprintf(f[0], sizeof f[0], "%s/%s", G.roms_dir, "bootlogo.png");
    snprintf(f[1], sizeof f[1], "%s/%s", G.roms_dir, "bootlogo.jpg");
    snprintf(f[2], sizeof f[2], "%s/%s", G.roms_dir, "bootlogo.jpeg");
    snprintf(f[3], sizeof f[3], "%s/%s", G.icon_dir, "brand-mark.png");
    snprintf(f[4], sizeof f[4], "%s/%s", G.icon_dir, "brand-wordmark.png");
    const Theme *t = &THEMES[theme_sel];
    const char *files[] = {t->bootpic, t->wall, f[3], f[4], f[0], f[1], f[2]};
    int len = snprintf(key, n, "1 %d %dx%d %dx%d %d %02x%02x%02x %02x%02x%02x", mode, LCD_W, SCREEN_H, lcd_pw, lcd_ph, lcd_turn,
                       C_BG.r, C_BG.g, C_BG.b, C_ACCENT.r, C_ACCENT.g, C_ACCENT.b);
    for (int i = 0; i < (mode == 1 ? 7 : 4) && len > 0 && (size_t)len < n; i++) {
        struct stat st;
        int there = files[i][0] && stat(files[i], &st) == 0;
        len += snprintf(key + len, n - (size_t)len, "|%s %lld %lld", files[i], there ? (long long)st.st_size : -1LL, there ? (long long)st.st_mtime : 0LL);
    }
}

static void bootlogo_write(void) {
    if (DESKTOP) return;
    char out[PATH_LEN];
    snprintf(out, sizeof out, "%s/bootlogo.raw", G.data_dir);
    int mode = pref_int("ember/bootlogo", 0) % 3;
    /* at every start: nothing to do when the one on the card is still right
       (decoding, scaling and writing 1.4 MB kept the first frame waiting) */
    static char key[PATH_LEN * 8], had[PATH_LEN * 8];
    char keyf[PATH_LEN + 8];
    struct stat ost;
    snprintf(keyf, sizeof keyf, "%s/bootlogo.key", G.data_dir);
    bootlogo_key(mode, key, sizeof key);
    had[0] = 0;
    FILE *kf = fopen(keyf, "r");
    if (kf) { had[fread(had, 1, sizeof had - 1, kf)] = 0; fclose(kf); }
    if (mode != 2 && !strcmp(key, had) && stat(out, &ost) == 0 && ost.st_size > 0) return;
    unlink(keyf);
    if (mode == 2) { unlink(out); return; }
    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, LCD_W, SCREEN_H, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!sf) return;
    SDL_FillRect(sf, NULL, SDL_MapRGB(sf->format, C_BG.r, C_BG.g, C_BG.b));
    int have_pic = 0;
    if (mode == 1 || THEMES[theme_sel].bootpic[0]) {
        /* your picture, or (Theme) the theme's own */
        static const char *names[] = {"bootlogo.png", "bootlogo.jpg", "bootlogo.jpeg", NULL};
        for (int i = 0; (mode == 1 ? names[i] != NULL : i == 0) && !have_pic; i++) {
            char p[PATH_LEN + 20];
            if (mode == 1) snprintf(p, sizeof p, "%s/%s", G.roms_dir, names[i]);
            else snprintf(p, sizeof p, "%s", THEMES[theme_sel].bootpic);
            SDL_Surface *pic = file_exists(p) ? IMG_Load(p) : NULL;
            if (!pic) continue;
            /* fit inside the screen, keep its shape */
            double k = (double)LCD_W / pic->w < (double)SCREEN_H / pic->h ? (double)LCD_W / pic->w : (double)SCREEN_H / pic->h;
            SDL_Rect r = {0, 0, (int)(pic->w * k), (int)(pic->h * k)};
            r.x = (LCD_W - r.w) / 2; r.y = (SCREEN_H - r.h) / 2;
            SDL_Surface *cv = SDL_ConvertSurface(pic, sf->format, 0);
            if (cv) { SDL_BlitScaled(cv, NULL, sf, &r); SDL_FreeSurface(cv); have_pic = 1; }
            SDL_FreeSurface(pic);
        }
    }
    if (!have_pic) {
        if (THEMES[theme_sel].wall[0]) {
            SDL_Surface *wp = IMG_Load(THEMES[theme_sel].wall);
            if (wp) wp = wall_inside(wp, THEMES[theme_sel].wall);
            if (wp) {
                SDL_Surface *cv = SDL_ConvertSurface(wp, sf->format, 0);
                if (cv) { SDL_BlitScaled(cv, NULL, sf, NULL); SDL_FreeSurface(cv); }
                SDL_FreeSurface(wp);
            }
        }
        /* the logo where the start-up animation picks it up */
        SDL_Rect rr[2];
        logo_rects(LCD_W, &rr[0], &rr[1]);
        int drawn = 0;
        for (int k = 0; k < 2; k++) {
            char lp[PATH_LEN + 32];
            snprintf(lp, sizeof lp, "%s/%s", G.icon_dir, k ? "brand-wordmark.png" : "brand-mark.png");
            SDL_Surface *src = file_exists(lp) ? IMG_Load(lp) : NULL;
            SDL_Surface *cv = src ? SDL_ConvertSurface(src, sf->format, 0) : NULL;
            SDL_Surface *sc = cv ? SDL_CreateRGBSurfaceWithFormat(0, rr[k].w, rr[k].h, 32, sf->format->format) : NULL;
            if (sc && SDL_SoftStretchLinear(cv, NULL, sc, NULL) == 0) {
                SDL_SetSurfaceBlendMode(sc, SDL_BLENDMODE_BLEND);
                SDL_BlitSurface(sc, NULL, sf, &rr[k]);
                drawn++;
            }
            if (sc) SDL_FreeSurface(sc);
            if (cv) SDL_FreeSurface(cv);
            if (src) SDL_FreeSurface(src);
        }
        if (drawn < 2) {                   /* no logo pictures: the name in the theme colours */
            SDL_Color a = {C_ACCENT.r, C_ACCENT.g, C_ACCENT.b, 255};
            SDL_Surface *t1 = TTF_RenderUTF8_Blended(G.f_big, OS_NAME, a);
            if (t1) { SDL_Rect r = {(LCD_W - t1->w) / 2, SCREEN_H / 2 - t1->h, 0, 0}; SDL_BlitSurface(t1, NULL, sf, &r); SDL_FreeSurface(t1); }
        }
    }
    /* the panel's own size, which is what S06bootlogo finds in fb0: the
       CubeXX's 720x720 (the picture larger, bars above and below), the
       RG28XX's 480x640 (turned like the launcher) */
    SDL_Surface *pf = bootlogo_panel(sf);
    if (pf) { SDL_FreeSurface(sf); sf = pf; }
    char tmp[PATH_LEN + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", out);
    FILE *f = fopen(tmp, "wb");
    if (f) {
        SDL_LockSurface(sf);
        for (int y = 0; y < sf->h; y++) fwrite((Uint8 *)sf->pixels + y * sf->pitch, 4, sf->w, f);
        SDL_UnlockSurface(sf);
        if (fclose(f) != 0) unlink(tmp);
        else if (rename(tmp, out) == 0 && (f = fopen(keyf, "w"))) { fputs(key, f); fclose(f); }
    }
    SDL_FreeSurface(sf);
}

/* ---------- sounds: short WAVs played in the background ---------- */
static void play_sound(const char *name) {
    char p[PATH_LEN + 64];
    p[0] = 0;
    if (NTHEMES > 0 && THEMES[theme_sel].sounds[0]) {         /* the theme's own, when it has this one */
        snprintf(p, sizeof p, "%s/%s.wav", THEMES[theme_sel].sounds, name);
        if (!file_exists(p)) p[0] = 0;
    }
    if (!p[0]) snprintf(p, sizeof p, "%s/%s.wav", env_or("EMBER_SOUNDS", SHARE("sounds")), name);
    if (!file_exists(p)) return;
    navsnd_close();                       /* aplay needs the sound card */
    /* nothing is left to wait for */
    char *pw[] = {"pw-play", p, NULL}, *pa[] = {"paplay", p, NULL}, *al[] = {"aplay", "-q", p, NULL};
    char **argv = al;
    /* just started: ember-volume init may still have the sound card open */
    char *wt[] = {"sh", "-c", "i=0; while [ -e /run/ember-volume.init ] && [ $i -lt 40 ]; do sleep 0.1; i=$((i + 1)); done; exec aplay -q \"$0\"", p, NULL};
    if (!DESKTOP && file_exists(RP("/run/ember-volume.init"))) argv = wt;
    if (DESKTOP && pf_find_program("pw-play")) argv = pw;
    else if (DESKTOP && pf_find_program("paplay")) argv = pa;
    pf_spawn(argv, PF_QUIET | PF_DETACH);
}

/* ---------- the logo: flame mark and lettering (icons/brand-*.png) ---------- */
static SDL_Texture *brand_tex(int word) {
    static SDL_Texture *t[2];
    static unsigned r;
    if (r != ren_gen) { t[0] = t[1] = NULL; r = ren_gen; }
    if (!t[word]) {
        char p[PATH_LEN + 32];
        snprintf(p, sizeof p, "%s/%s", G.icon_dir, word ? "brand-wordmark.png" : "brand-mark.png");
        SDL_Surface *sf = file_exists(p) ? IMG_Load(p) : NULL;
        if (sf) { t[word] = SDL_CreateTextureFromSurface(G.ren, sf); SDL_FreeSurface(sf); }
        if (t[word]) SDL_SetTextureBlendMode(t[word], SDL_BLENDMODE_BLEND);
    }
    return t[word];
}
/* where the logo sits: the same on the boot screen and in the animation */
#define LOGO_MARK_H 132
#define LOGO_WORD_W 340
static void logo_rects(int w, SDL_Rect *mark, SDL_Rect *word) {
    mark->h = LOGO_MARK_H; mark->w = LOGO_MARK_H * 200 / 240;
    mark->x = (w - mark->w) / 2; mark->y = 112;
    word->w = LOGO_WORD_W; word->h = LOGO_WORD_W * 181 / 640;
    word->x = (w - word->w) / 2; word->y = mark->y + mark->h + 14;
}

/* ---------- start-up animation (about 2 s; any button skips it) ----------
   The boot screen shows the logo still; here the flame comes alive: it
   brightens and flickers, sparks rise, then everything fades into the menu. */
#define INTRO_MS 2100
static int welcome_due(void) { return !pref_int("ember/welcome_done", 0); }
static void welcome_open(int ret);
static void intro_end(void) {
    if (welcome_due()) welcome_open(SCR_HOME);
    else {
        G.screen = SCR_HOME;
        /* two or more players: who's playing (profiles.h; resuming the last
           game waits for the answer) */
        if (prof_ask_startup()) { prof_open(SCR_HOME, 1); return; }
        /* Settings > On start-up: Resume last game (B during the animation: not now) */
        if (!DESKTOP && pref_int("ember/boot_resume", 0) && !qm_boot_skip) qm_boot_due = 1;
    }
}

static void draw_intro(void) {
    Uint32 t = SDL_GetTicks() - G.intro_t0;
    /* it fades out at the end, once the games are counted (scan_begin): on a
       very full card the flame burns a little longer */
    static Uint32 fade;
    if (!fade && t >= INTRO_MS - 450 && !scan_t) fade = SDL_GetTicks();
    if (fade && SDL_GetTicks() - fade >= 450) { intro_end(); return; }
    SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(G.ren);
    SDL_Rect mr, wr;
    logo_rects(SCREEN_W, &mr, &wr);
    double ft = t / 1000.0;
    double ignite = ft < 0.45 ? ft / 0.45 : 1.0;             /* the flame catches */
    double flick = 1.0 + 0.018 * sin(ft * 31.0) + 0.012 * sin(ft * 53.0 + 1.3);
    SDL_Texture *mk = brand_tex(0), *wd = brand_tex(1);
    /* glow: the mark again, larger, added on top */
    if (mk) {
        double gs = 1.28 + 0.05 * sin(ft * 9.0);
        SDL_Rect g = {mr.x + mr.w / 2 - (int)(mr.w * gs / 2), mr.y + mr.h / 2 - (int)(mr.h * gs / 2) + 6, (int)(mr.w * gs), (int)(mr.h * gs)};
        SDL_SetTextureBlendMode(mk, SDL_BLENDMODE_ADD);
        SDL_SetTextureAlphaMod(mk, (Uint8)(ignite * (70 + 30 * sin(ft * 13.0))));
        SDL_RenderCopy(G.ren, mk, NULL, &g);
        SDL_SetTextureBlendMode(mk, SDL_BLENDMODE_BLEND);
        SDL_SetTextureAlphaMod(mk, 255);
        /* the flame, flickering from its base */
        SDL_Rect f = {mr.x + mr.w / 2 - (int)(mr.w * flick / 2), mr.y + mr.h - (int)(mr.h * flick), (int)(mr.w * flick), (int)(mr.h * flick)};
        SDL_RenderCopy(G.ren, mk, NULL, &f);
    }
    /* sparks rising from the flame */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_ADD);
    for (int i = 0; i < 26; i++) {
        double ph = fmod(ft * (0.55 + (i % 5) * 0.09) + i * 0.137, 1.0);
        if (ft < 0.15 + (i % 7) * 0.05) continue;
        int x = mr.x + mr.w / 2 + (int)(sin(i * 12.9898) * mr.w * 0.32 + sin(ft * 3 + i) * 10 * ph);
        int y = mr.y + mr.h * 2 / 3 - (int)(ph * 170);
        Uint8 al = (Uint8)((1.0 - ph) * 230 * ignite);
        Col c = i % 3 ? C_ACCENT2 : C_ACCENT;
        SDL_SetRenderDrawColor(G.ren, c.r, c.g, c.b, al);
        SDL_Rect sp = {x, y, 2 + i % 3, 2 + i % 3};
        SDL_RenderFillRect(G.ren, &sp);
    }
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    if (wd) SDL_RenderCopy(G.ren, wd, NULL, &wr);
    /* fade out into the menu */
    if (fade) {
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
        fill(0, 0, SCREEN_W, SCREEN_H, (Col){C_BG.r, C_BG.g, C_BG.b, (Uint8)((SDL_GetTicks() - fade) * 255 / 450)});
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    }
}

/* ---------- first-run setup wizard ----------
   Shown once, after the start-up animation; every page can be skipped, and
   Settings > System > Setup wizard runs it again. Each page only changes what
   its Settings row would, so nothing here is wizard-only state. */
enum { WP_HELLO, WP_LANG, WP_WIFI, WP_TZ, WP_PADS, WP_SS, WP_CLOUD, WP_BUTTONS, WP_DONE, WEL_PAGES };
static void open_bt(void);
static void open_wifi(void);
static void kb_open(const char *ssid, enum KbFor what, const char *initial);
/* which pages this device gets: a PC or phone has its own Wi-Fi, Bluetooth and
   clock; ScreenScraper only where the build can reach it */
static int wel_shown(int p) {
    if (DESKTOP && (p == WP_WIFI || p == WP_TZ || p == WP_PADS)) return 0;
#ifdef __ANDROID__
    if (p == WP_SS) return 0;                /* no Game info & art there yet */
#endif
    if (p == WP_SS && !ss_build_ready()) return 0;
    return 1;
}
static int wel_online(void) { return DESKTOP || (!strcmp(G.wstate, "COMPLETED") && G.wssid[0]); }

static void welcome_open(int ret) {
    G.wel_active = 1;
    G.wel_page = WP_HELLO;
    G.wel_lang = lang_sel;
    G.wel_ret = ret;
    G.wel_sel = 0;
    ss_load();
    G.screen = SCR_WELCOME;
    play_sound("welcome");
}

static void welcome_finish(void) {
    pref_set_int("ember/welcome_done", 1);
    G.wel_active = 0;
    G.screen = G.wel_ret;
}

static void wel_goto(int dir) {
    int p = G.wel_page;
    do p += dir; while (p > 0 && p < WEL_PAGES - 1 && !wel_shown(p));
    if (p < 0) p = 0;
    G.wel_page = p;
    /* ScreenScraper: start on "Continue" once there is an account */
    if (p == WP_SS) G.wel_sel = G.ss_user[0] && G.ss_pass[0] ? 2 : 0;
}

/* a row of the wizard's small lists: a rounded bar, the name left, the value right */
static void wel_row(int y, const char *name, const char *val, int sel) {
    fill_round(60, y, SCREEN_W - 120, 42, 12, sel ? C_ACCENT : C_PANEL);
    draw_text(G.f_med, name, 80, y + 7, sel ? C_DARK : C_TEXT, 0, 0);
    if (val && *val) draw_text_fit(val, SCREEN_W - 80, y + 7, sel ? C_DARK : C_DIM, 2, (SCREEN_W - 120) / 2);
}

static void draw_welcome(void) {
    SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(G.ren);
    int cx = SCREEN_W / 2;
    /* page dots */
    int nw = 0;
    for (int i = 0; i < WEL_PAGES; i++) nw += wel_shown(i);
    for (int i = 0, k = 0; i < WEL_PAGES; i++)
        if (wel_shown(i)) fill_round(cx - nw * 9 + k++ * 18, 22, 8, 8, 4, i == G.wel_page ? C_ACCENT : C_PANEL);
    const char *foot = "A  next     B  back";
    switch (G.wel_page) {
    case WP_HELLO: {
        SDL_Rect mr, wr;
        logo_rects(SCREEN_W, &mr, &wr);
        mr.y -= 40; wr.y -= 40;
        SDL_Texture *mk = brand_tex(0), *wd = brand_tex(1);
        if (mk) SDL_RenderCopy(G.ren, mk, NULL, &mr);
        if (wd) SDL_RenderCopy(G.ren, wd, NULL, &wr);
        draw_text(G.f_med, "Welcome! Let's get you set up.", cx, wr.y + wr.h + 18, C_TEXT, 1, SCREEN_W - 60);
        draw_text(G.f_small, "It takes a minute. You can change all of this later in Settings.", cx, wr.y + wr.h + 54, C_DIM, 1, SCREEN_W - 60);
        foot = "A  start     B  skip";
        break;
    }
    case WP_LANG:
        draw_text(G.f_big, "Language", cx, 34, C_ACCENT2, 1, 0);
        for (int i = 0; i < NLANGS; i++) {
            int y = 128 + i * 46, sel = i == G.wel_lang;
            fill_round(cx - 180, y, 360, 40, 12, sel ? C_ACCENT : C_PANEL);
            draw_text(G.f_med, LANGS[i][1], cx, y + 6, sel ? C_DARK : C_TEXT, 1, 0);
        }
        foot = "UP/DOWN  choose     A  next     B  back";
        break;
    case WP_WIFI: {
        int on = wel_online();
        draw_text(G.f_big, "Wi-Fi", cx, 34, C_ACCENT2, 1, 0);
        draw_text(G.f_med, on ? "You're connected." : "Connect to Wi-Fi for updates, box art,", cx, 150, C_TEXT, 1, SCREEN_W - 60);
        if (on) draw_text(G.f_med, G.wssid, cx, 190, C_ACCENT2, 1, SCREEN_W - 60);
        else draw_text(G.f_med, "the companion app and online play.", cx, 186, C_TEXT, 1, SCREEN_W - 60);
        draw_text(G.f_small, "Later: Settings > Network > Wi-Fi", cx, 260, C_DIM, 1, 0);
        foot = on ? "A  next     B  back" : "A  set up Wi-Fi     Y  skip     B  back";
        break;
    }
    case WP_TZ: {
        draw_text(G.f_big, "Time zone", cx, 34, C_ACCENT2, 1, 0);
        /* the zones around the chosen one, so it reads as a list to scroll */
        for (int r = -2; r <= 2; r++) {
            int i = (tz_sel + NTZ + r) % NTZ, y = 196 + r * 36;
            char city[64];
            const char *c = strrchr(TZONES[i], '/');
            snprintf(city, sizeof city, "%s", i == 0 ? "UTC" : c ? c + 1 : TZONES[i]);
            for (char *q = city; *q; q++) if (*q == '_') *q = ' ';
            if (!r) {
                char l[64];
                tz_label(l, sizeof l);
                fill_round(cx - 200, y - 4, 400, 40, 12, C_ACCENT);
                draw_text(G.f_med, l, cx, y + 2, C_DARK, 1, 380);
            } else draw_text(G.f_small, city, cx, y + 6, abs(r) == 1 ? C_TEXT : C_DIM, 1, 380);
        }
        char now[64], line[96];
        time_t t = time(NULL);
        struct tm tm;
        localtime_r(&t, &tm);
        strftime(now, sizeof now, "%H:%M", &tm);
        if (t < 1700000000) snprintf(line, sizeof line, "%s", tr("The clock sets itself once Wi-Fi is on."));
        else snprintf(line, sizeof line, "%s %s", tr("It's now"), now);
        draw_text(G.f_med, line, cx, 300, C_TEXT, 1, SCREEN_W - 60);
        draw_text(G.f_small, "Later: Settings > System > Time zone", cx, 340, C_DIM, 1, 0);
        foot = "UP/DOWN  choose     A  next     B  back";
        break;
    }
    case WP_PADS:
        draw_text(G.f_big, "Controllers", cx, 34, C_ACCENT2, 1, 0);
        draw_text(G.f_med, "Got a Bluetooth controller? Xbox, PlayStation", cx, 150, C_TEXT, 1, SCREEN_W - 60);
        draw_text(G.f_med, "and Switch pads play as player 1, on a TV too.", cx, 186, C_TEXT, 1, SCREEN_W - 60);
        draw_text(G.f_small, "Later: Settings > Network > Bluetooth", cx, 260, C_DIM, 1, 0);
        foot = "A  pair a controller     Y  skip     B  back";
        break;
    case WP_SS: {
        draw_text(G.f_big, "Game info & art", cx, 34, C_ACCENT2, 1, 0);
        wrap_center = 1;
        draw_wrapped(G.f_small, tr("Box art, descriptions and videos come from ScreenScraper.fr. It works without an account; a free one gets you more downloads a day."),
                     40, 120, SCREEN_W - 80, 24, 0, 3, C_TEXT);
        wrap_center = 0;
        int acct = G.ss_user[0] && G.ss_pass[0];
        wel_row(192, "Username", G.ss_user[0] ? G.ss_user : tr("Not set"), G.wel_sel == 0);
        wel_row(240, "Password", G.ss_pass[0] ? "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2" : tr("Not set"), G.wel_sel == 1);
        wel_row(288, acct ? "Continue" : "Continue without an account", "", G.wel_sel == 2);
        draw_text(G.f_small, "Sign up at screenscraper.fr. Later: Settings > Library > Game info & art", cx, 344, C_DIM, 1, SCREEN_W - 40);
        foot = G.wel_sel == 2 ? "UP/DOWN  choose     A  next     B  back" : "UP/DOWN  choose     A  type     Y  skip     B  back";
        break;
    }
    case WP_CLOUD: {
        draw_text(G.f_big, "Cloud saves", cx, 34, C_ACCENT2, 1, 0);
        wrap_center = 1;
        draw_wrapped(G.f_small, tr("Back up your saves to Google Drive, Dropbox, OneDrive and more, and carry on a game on another device where you left off."),
                     40, 120, SCREEN_W - 80, 24, 0, 3, C_TEXT);
        wrap_center = 0;
        char val[200];
        cloud_value(val, sizeof val);
        wel_row(200, "Cloud saves", tr(val), 1);
        char rc[PATH_LEN], conf[PATH_LEN + 32], remote[64];
        int have = cloud_rclone(rc, sizeof rc), ready = have && cloud_conf(conf, sizeof conf) && cloud_remote(remote, sizeof remote);
        const char *how;
#if defined(EMBER_DESKTOP) && !defined(__ANDROID__)
        how = !have ? "Needs rclone (rclone.org) installed on this computer."
            : ready ? "A turns it on or off. Saves sync when Ember starts and after each game."
                    : "LEFT/RIGHT picks the cloud, A signs in through your browser.";
#else
        how = !have ? "This build has no rclone: cloud saves aren't available."
            : ready ? "A turns it on or off. Saves sync when Ember starts and after each game."
                    : "Sign in once with the Ember app on a PC with this card in it, or put rclone.conf on the card.";
#endif
        wrap_center = 1;
        draw_wrapped(G.f_small, tr(how), 40, 258, SCREEN_W - 80, 24, 0, 3, C_DIM);
        wrap_center = 0;
        draw_text(G.f_small, "Later: Settings > Saves > Cloud saves", cx, 344, C_DIM, 1, 0);
        foot = have ? "A  select     Y  next     B  back" : "A  next     B  back";
        break;
    }
    case WP_BUTTONS: {
        draw_text(G.f_big, "Buttons", cx, 34, C_ACCENT2, 1, 0);
        static const char *rows[][2] = {
            {"A", "open, play"}, {"B", "back"}, {"X", "game options: controls, delete..."}, {"Y", "favorite"},
            {"SELECT", "switch between recent games"}, {"START", "menu: sleep, power off"}, {"R2", "search"},
            {"START + M", "in a game: back to Ember OS"}, {"M + VOLUME", "brightness; M alone in a game: the in-game menu"}, {"Hold R2 / L2", "in a game: fast-forward / rewind"}};
        static const char *drows[][2] = {
            {"A", "open, play"}, {"B", "back"}, {"X", "game options: controls, delete..."}, {"Y", "favorite"},
            {"SELECT", "switch between recent games"}, {"START", "menu: full screen, quit"}, {"R2", "search"},
            {"SELECT + START", "controller, in a game: back to Ember"}, {"Esc", "keyboard, in a game: back to Ember"}, {"F1", "keyboard, in a game: RetroArch menu"}};
        for (int i = 0; i < 10; i++) {
            int y = 122 + i * 31;
            char k[32];
            snprintf(k, sizeof k, "%s", DESKTOP ? drows[i][0] : rows[i][0]);
            draw_text(G.f_small, DESKTOP && strchr(k, '+') ? k : swap_ab_hint(k), cx - 40, y, C_ACCENT2, 2, 0);
            draw_text(G.f_small, DESKTOP ? drows[i][1] : rows[i][1], cx - 20, y, C_TEXT, 0, SCREEN_W / 2);
        }
        break;
    }
    default: {
        draw_text(G.f_big, "You're all set", cx, 130, C_ACCENT2, 1, 0);
        if (DESKTOP) {
            draw_text(G.f_med, "Put games in the console folders in", cx, 200, C_TEXT, 1, SCREEN_W - 60);
            draw_text(G.f_med, G.roms_dir, cx, 236, C_ACCENT2, 1, SCREEN_W - 60);
        } else {
            draw_text(G.f_med, "Put games in ROMS/<console>/ on the card,", cx, 200, C_TEXT, 1, SCREEN_W - 60);
            draw_text(G.f_med, "or use your Knulli, Batocera or muOS card in slot 2.", cx, 236, C_TEXT, 1, SCREEN_W - 60);
        }
        int art = wel_online() && G.scrape_pid <= 0;
        draw_text(G.f_small, art ? "Already have games? X downloads their box art now." : "Have fun!", cx, 300, C_DIM, 1, SCREEN_W - 60);
        foot = art ? "A  start playing     X  get box art     B  back" : "A  start playing     B  back";
    }
    }
    draw_footer(foot);
}

static void welcome_input(enum Action a) {
    if (G.wel_page == WP_LANG && (a == A_UP || a == A_DOWN)) {
        G.wel_lang = (G.wel_lang + (a == A_UP ? NLANGS - 1 : 1)) % NLANGS;
        lang_load(G.wel_lang);
        pref_set_str("ember/language", LANGS[G.wel_lang][0]);
        tcache_clear();
        return;
    }
    if (G.wel_page == WP_TZ && (a == A_UP || a == A_DOWN || a == A_LEFT || a == A_RIGHT)) {
        tz_step(a == A_UP ? -1 : a == A_DOWN ? 1 : a == A_LEFT ? -5 : 5);
        return;
    }
    if (G.wel_page == WP_SS && (a == A_UP || a == A_DOWN)) {
        G.wel_sel = (G.wel_sel + (a == A_UP ? 2 : 1)) % 3;
        return;
    }
    if (G.wel_page == WP_CLOUD && (a == A_LEFT || a == A_RIGHT)) { cloud_change(a == A_LEFT ? -1 : 1); return; }
    if (a == A_BACK) {
        if (G.wel_page == WP_HELLO) welcome_finish();   /* skip it all */
        else wel_goto(-1);
        return;
    }
    if (a == A_Y && (G.wel_page == WP_WIFI || G.wel_page == WP_PADS || G.wel_page == WP_SS || G.wel_page == WP_CLOUD)) { wel_goto(1); return; }
    if (a == A_X && G.wel_page == WP_DONE && wel_online() && G.scrape_pid <= 0) {
        /* ScreenScraper's full info with an account (or without, where the
           build has access); else the free box art */
        scrape_start_kind(ss_build_ready() ? 1 : 0);
        welcome_finish();
        return;
    }
    if (a != A_OK) return;
    if (G.wel_page == WP_WIFI && !wel_online()) { open_wifi(); return; }
    if (G.wel_page == WP_PADS) { wel_goto(1); open_bt(); return; }
    if (G.wel_page == WP_SS && G.wel_sel == 0) { kb_open("ScreenScraper username", KB_SS_USER, G.ss_user); return; }
    if (G.wel_page == WP_SS && G.wel_sel == 1) { kb_open("ScreenScraper password", KB_SS_PASS, NULL); return; }
    if (G.wel_page == WP_CLOUD) {
        char rc[PATH_LEN];
        if (cloud_rclone(rc, sizeof rc)) { cloud_toggle(); return; }
    }
    if (G.wel_page == WP_DONE) { welcome_finish(); return; }
    wel_goto(1);
}

/* ---------- Support EmberOS: a QR code for the developer's Buy Me a Coffee page ---------- */
/* is there a browser to open the page in? Not on the handhelds, nor in
   SteamOS's Game Mode: there the code is scanned with a phone */
static int support_browser(void) {
#ifdef __ANDROID__
    return 1;
#elif defined(EMBER_DESKTOP)
    return !dk_game_mode();
#else
    return 0;
#endif
}

static void draw_support(void) {
    static SDL_Texture *qr;
    static unsigned qr_gen;
    if (qr_gen != ren_gen) {          /* textures die with the renderer (games restart it) */
        qr = NULL;
        qr_gen = ren_gen;
        char p[PATH_LEN + 32];
        snprintf(p, sizeof p, "%s/support-qr.png", G.icon_dir);
        SDL_Surface *sf = file_exists(p) ? IMG_Load(p) : NULL;
        if (sf) {
            qr = SDL_CreateTextureFromSurface(G.ren, sf);
            if (qr) SDL_SetTextureScaleMode(qr, SDL_ScaleModeNearest);
            SDL_FreeSurface(sf);
        }
    }
    draw_header("Support Ember OS");
    draw_text(G.f_small, "Ember OS is free. If you enjoy it, you can buy me a coffee.", SCREEN_W / 2, 66, C_TEXT, 1, SCREEN_W - 40);   /* small: the whole sentence fits, translations too */
    int sz = 240, x = (SCREEN_W - sz) / 2, y = 108;
    fill_round(x - 12, y - 12, sz + 24, sz + 24, 14, (Col){255, 255, 255, 255});
    if (qr) { SDL_Rect r = {x, y, sz, sz}; SDL_RenderCopy(G.ren, qr, NULL, &r); }
    draw_text(G.f_med, SUPPORT_URL, SCREEN_W / 2, y + sz + 26, C_ACCENT, 1, 0);
    draw_text(G.f_small, support_browser() ? "Open the page here, or scan it with your phone. Thank you!" : "Scan it with your phone's camera. Thank you!",
              SCREEN_W / 2, y + sz + 60, C_DIM, 1, SCREEN_W - 40);
    draw_footer(support_browser() ? "A  open the page     B  back" : "B  back");
}

/* ---------- video previews: after resting on a game for a moment, its
   video (from Knulli/Batocera/ES-DE) plays silently where the box art is.
   ffmpeg decodes it to small raw frames read through a pipe. ---------- */
#define PV_W 252
#define PV_H 188                /* even: the frames are YUV 4:2:0 */
static struct {
    char path[PATH_LEN];        /* game the preview belongs to */
    Uint32 since;               /* when that game was selected */
    pf_pid pid;
    int fd, w, h, eof;          /* w: with the padding (pv_pad_w) */
    int show;                   /* how much of w is picture */
    unsigned char *buf;
    size_t have, bufsz;
    SDL_Texture *tex;
    unsigned gen;               /* ren_gen the texture was made in (a new renderer can sit at the old one's address) */
    int tw, th;                 /* texture size */
    int frames;
} pv = {.fd = -1};

/* ffmpeg may be stuck writing a frame nobody reads: close our end of the pipe
   first, then kill it outright (a polite SIGTERM waits for that write forever,
   and waiting for it froze the launcher when a game was started) */
static void preview_stop(void) {
    pf_close(pv.fd);
    if (pv.pid > 0) { pf_signal(pv.pid, PF_KILL); pf_wait(pv.pid); }
    pv.pid = 0; pv.fd = -1; pv.have = 0; pv.frames = 0; pv.eof = 0;
}

/* Frames are padded on the right to a multiple of 128, so that a row of the
   brightness plane and one of the half-width colour planes both fill whole
   64-byte cache lines. Mesa's panfrost before 26.2 turns a texture that is
   replaced all the time from tiles into lines within the same memory, and the
   lines of other widths (720: the full screen) need more than there is: green
   and torn pictures, GPU faults, and the launcher crashed. */
static int pv_pad_w(int w) { return (w + 127) & ~127; }

/* plays video scaled into w x h (both even) as YUV 4:2:0, which the GPU
   converts for free: frames stay small and decoding keeps up in real time.
   sound = also play its sound (screensaver). loop = start again at the end. */
static int music_playing(void);
#ifdef EMBER_DESKTOP
#define FF_AUDIO dk_sound_out()
#else
#define FF_AUDIO "alsa"
#endif
/* at >= 0: the video player (media.h), from 'at' seconds in, decoding on all 4 cores */
static void preview_start_full(const char *video, int w, int h, int loop, int sound, double at) {
    char vf[200], ss[32];
    int pw = pv_pad_w(w);
    snprintf(ss, sizeof ss, "%.2f", at > 0 ? at : 0);
    snprintf(vf, sizeof vf, "scale=%d:%d:force_original_aspect_ratio=decrease:flags=fast_bilinear,"
             "pad=%d:%d:(%d-iw)/2:(oh-ih)/2", w, h, pw, h, w);
    char *argv[40];
    int a = 0;
    const char *head[] = {"ffmpeg", "-nostdin", "-loglevel", "quiet", "-threads", at >= 0 ? "4" : "2", "-re",
                          "-stream_loop", loop ? "-1" : "0", "-ss", ss, "-i", video,
                          "-map", "0:v:0", "-vf", vf, "-f", "rawvideo", "-pix_fmt", "yuv420p", "pipe:1"};
    for (size_t i = 0; i < sizeof head / sizeof *head; i++) argv[a++] = (char *)head[i];
    if (sound) {                             /* second output: the sound card */
        /* 48 kHz stereo, like the games: scraped videos come at 96 or 24 kHz,
           and the TV's sound card turned those into distorted sound */
        const char *tail[] = {"-map", "0:a:0?", "-ar", "48000", "-ac", "2", "-sample_fmt", "s16", "-f", FF_AUDIO, "default"};
        for (size_t i = 0; i < sizeof tail / sizeof *tail; i++) argv[a++] = (char *)tail[i];
    }
    argv[a] = NULL;
    /* room for two whole frames: a 640x480 frame is 450 KB and a pipe holds
       only 64 KB by default, so ffmpeg stalled on every frame (slow motion,
       and its sound output ran dry and crackled). PF_WITH_PARENT: never
       outlive the launcher. */
    int fd;
    pf_pid pid = pf_spawn_reader(argv, PF_QUIET | PF_NO_INPUT | PF_WITH_PARENT, &fd,
                                 (size_t)pw * h * 3 / 2 * 2, 1);
    if (pid < 0) return;
    pv.pid = pid; pv.fd = fd; pv.have = 0; pv.frames = 0; pv.eof = 0; pv.w = pw; pv.show = w; pv.h = h;
}

static void preview_start_sized(const char *video, int w, int h, int loop, int sound) { preview_start_full(video, w, h, loop, sound, -1); }
static void preview_start_at(const char *video, int w, int h, double at, int sound) { preview_start_full(video, w, h, 0, sound, at < 0 ? 0 : at); }
static void preview_start(const char *video) { preview_start_sized(video, PV_W, PV_H, 1, 0); }

/* newest whole frame into the texture; NULL until there is one */
static SDL_Texture *preview_pump(void) {
    if (pv.pid <= 0) return NULL;
    size_t fsz = (size_t)pv.w * pv.h * 3 / 2;     /* Y plane, then U and V at quarter size */
    if (pv.bufsz < fsz) { free(pv.buf); pv.buf = malloc(fsz); pv.bufsz = pv.buf ? fsz : 0; }
    if (pv.gen != ren_gen || !pv.tex || pv.tw != pv.w || pv.th != pv.h) {
        if (pv.tex && pv.gen == ren_gen) SDL_DestroyTexture(pv.tex);
        pv.tex = SDL_CreateTexture(G.ren, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING, pv.w, pv.h);
        pv.gen = ren_gen; pv.tw = pv.w; pv.th = pv.h;
    }
    if (!pv.buf || !pv.tex) return NULL;
    for (;;) {
        long r = pf_read(pv.fd, pv.buf + pv.have, fsz - pv.have);
        if (r == 0) { pv.eof = 1; break; }
        if (r < 0) break;
        pv.have += (size_t)r;
        if (pv.have == fsz) {
            unsigned char *y = pv.buf, *u = y + pv.w * pv.h, *v = u + pv.w * pv.h / 4;
            SDL_UpdateYUVTexture(pv.tex, NULL, y, pv.w, u, pv.w / 2, v, pv.w / 2);
            pv.have = 0; pv.frames++;
        }
    }
    return pv.frames ? pv.tex : NULL;
}

/* the newest frame (from preview_pump), without its padding */
static void preview_draw(SDL_Texture *t, const SDL_Rect *to) {
    SDL_Rect from = {0, 0, pv.show, pv.h};
    SDL_RenderCopy(G.ren, t, &from, to);
}

/* the preview texture for this game, or NULL (box art is shown instead):
   it starts once the game has stayed chosen for wait_ms */
static SDL_Texture *preview_for_after(int sys, const char *path, Uint32 wait_ms) {
    if (!pref_int("ember/previews", 1)) { preview_stop(); return NULL; }
    if (strcmp(pv.path, path)) {
        preview_stop();
        snprintf(pv.path, sizeof pv.path, "%s", path);
        pv.since = SDL_GetTicks();
        return NULL;
    }
    if (pv.pid <= 0) {
        if (pv.since == 0 || SDL_GetTicks() - pv.since < wait_ms) return NULL;
        MEnt *m = media_get(sys, path);
        if (!m || !m->f[MF_VIDEO] || !file_exists(m->f[MF_VIDEO])) { pv.since = 0; return NULL; }
        preview_start(m->f[MF_VIDEO]);
    }
    return preview_pump();
}
static SDL_Texture *preview_for(int sys, const char *path) { return preview_for_after(sys, path, 1200); }

/* ---------- screensaver: after a few idle minutes on the home screen or a
   list, game footage from your own library plays. Only videos: pictures
   (shown whole, never cropped) only when the library has no videos at all. A or START plays the game shown; any other button
   goes back. "ember/saver": minutes idle, 0 = off (default 5). ---------- */

/* slow on purpose: a video plays for about 90 s (looping if it is short); a
   game with no video shows its picture for 20 s, slowly zooming, and fades
   into the next one */
#define SAVER_VIDEO_MS 180000           /* at most: a video plays once, then the next one */
#define SAVER_PIC_MS 20000
#define SAVER_FADE_MS 2000
static SDL_Texture *sv_pic, *sv_prev;     /* picture mode: current and fading-out picture */
static unsigned sv_gen;
static Uint32 sv_shown;                    /* when the current game appeared */
static int sv_video;                       /* current game is a video */

static void saver_free_pics(void) {
    if (sv_gen == ren_gen) {
        if (sv_pic) SDL_DestroyTexture(sv_pic);
        if (sv_prev) SDL_DestroyTexture(sv_prev);
    }
    sv_pic = sv_prev = NULL;
    sv_gen = ren_gen;
}

/* Settings > Library > Screensaver picks: 0 any game, 1 picked for you (the
   genres you play, well-rated games), 2 new to you (games never played).
   The last 50 shown don't come back until others have had a turn. */
static unsigned saver_seen[50];
static int saver_nseen;
static unsigned path_hash(const char *p) {
    unsigned h = 2166136261u;
    for (; *p; p++) h = (h ^ (unsigned char)*p) * 16777619u;
    return h;
}
static int saver_was_seen(unsigned h) {
    int n = saver_nseen < 50 ? saver_nseen : 50;
    for (int i = 0; i < n; i++) if (saver_seen[i] == h) return 1;
    return 0;
}

static int saver_pick(int want_video) {
    int mode = pref_int("ember/saver_pick", 0) % 3;
    char liked[8][48];
    int nliked = mode == 1 ? liked_genres(liked) : 0;
    /* every game that has the picture or video wanted, with a weight */
    typedef struct { int sys, idx, w; } Cand;
    Cand *c = NULL;
    int n = 0, cap = 0, unseen = 0;
    long total = 0;
    for (int v = 0; v < G.nvis; v++) {
        int sys = G.vis[v];
        if (!strcmp(G.systems[sys].core, "port")) continue;
        media_load(sys);
        for (int i = 0; i < mtab[sys].n; i++) {
            MEnt *m = &mtab[sys].e[i];
            if (want_video ? !m->f[MF_VIDEO] : !m->f[MF_IMAGE]) continue;
            int played = (m->f[MF_PLAYCOUNT] && atoi(m->f[MF_PLAYCOUNT]) > 0) || is_recent(m->path) || is_fav(m->path);
            if (mode == 2 && played) continue;
            int w = 10;
            if (mode == 1) {
                w = m->f[MF_RATING] ? 5 + (int)(atof(m->f[MF_RATING]) * 20) : 10;
                for (int k = 0; k < nliked; k++) if (m->f[MF_GENRE] && !strcmp(liked[k], m->f[MF_GENRE])) w += 40;
            }
            if (saver_was_seen(path_hash(m->path)) || !strcmp(m->path, G.saver_path)) w = 0;
            else unseen++;
            if (n == cap) { cap = cap ? cap * 2 : 1024; c = realloc(c, (size_t)cap * sizeof *c); }
            c[n++] = (Cand){sys, i, w};
            total += w;
        }
    }
    if (!unseen && n) {                      /* everything shown lately: start over */
        saver_nseen = 0;
        total = 0;
        for (int i = 0; i < n; i++) { c[i].w = 10; total += 10; }
    }
    for (int tries = 0; tries < 60 && total > 0; tries++) {
        long r = ((long)rand() << 15 ^ rand()) % total;
        int k = 0;
        while (k < n - 1 && r >= c[k].w) { r -= c[k].w; k++; }
        int sys = c[k].sys;
        MEnt *m = &mtab[sys].e[c[k].idx];
        total -= c[k].w;
        c[k].w = 0;                           /* not again on the next try */
        if (!file_exists(m->path) || !strcmp(m->path, G.saver_path)) continue;
        if (want_video && !file_exists(m->f[MF_VIDEO])) continue;
        if (!want_video && !file_exists(m->f[MF_IMAGE])) continue;
        saver_seen[saver_nseen++ % 50] = path_hash(m->path);
        free(c);
        c = NULL;
        G.saver_sys = sys;
        snprintf(G.saver_path, sizeof G.saver_path, "%s", m->path);
        preview_stop();
        if (sv_gen != ren_gen) { sv_pic = sv_prev = NULL; sv_gen = ren_gen; }
        if (sv_prev) SDL_DestroyTexture(sv_prev);
        sv_prev = sv_pic;                      /* fades out under the new one */
        sv_pic = NULL;
        sv_video = want_video;
        /* 640x480 (the size of most scraped videos) shown as is, centred: no scaling */
        if (want_video) preview_start_sized(m->f[MF_VIDEO], 640, 480, 0, pref_int("ember/saver_sound", 1) && !music_playing());
        else {
            SDL_Surface *sf = IMG_Load(m->f[MF_IMAGE]);
            if (sf) { sv_pic = SDL_CreateTextureFromSurface(G.ren, sf); SDL_FreeSurface(sf); }
        }
        sv_shown = SDL_GetTicks();
        G.saver_next = sv_shown + (want_video ? SAVER_VIDEO_MS : SAVER_PIC_MS);
        return 1;
    }
    free(c);
    return 0;
}

static void saver_next_game(void) {
    /* videos only; pictures just for a library that has no videos that play */
    if (saver_pick(1)) return;
    if (sv_video && G.saver_path[0]) {        /* the only video there is: play it again */
        G.saver_path[0] = 0;
        if (saver_pick(1)) return;
    }
    if (!saver_pick(0)) G.saver_path[0] = 0;
}

static void idle_sleep_check(void);
/* just woken from sleep (the boot clock ran on while the other one stood
   still): the idle time starts again, or the device would go straight back
   to sleep, or start the screensaver, as soon as it wakes */
static void resume_check(void) {
    struct timespec b, m;
    clock_gettime(CLOCK_BOOTTIME, &b);
    clock_gettime(CLOCK_MONOTONIC, &m);
    static double last_gap = -1;
    double gap = (b.tv_sec - m.tv_sec) + (b.tv_nsec - m.tv_nsec) / 1e9;
    if (last_gap >= 0 && gap - last_gap > 1.0) G.last_input = SDL_GetTicks();
    last_gap = gap;
}
static void saver_check(void) {
    int mins = pref_int("ember/saver", 5);
    if (mins <= 0 || G.screen == SCR_SAVER || G.chg_until) return;
    if (G.screen != SCR_HOME && G.screen != SCR_GAMES && G.screen != SCR_RECENT && G.screen != SCR_INFO) return;
    Uint32 wait = getenv("EMBER_SAVER_MS") ? (Uint32)atoi(getenv("EMBER_SAVER_MS")) : (Uint32)mins * 60000u;  /* dev aid */
    if (SDL_GetTicks() - G.last_input < wait) return;
    G.saver_ret = G.screen;
    G.saver_path[0] = 0;
    saver_free_pics();
    saver_next_game();
    if (!G.saver_path[0]) { G.last_input = SDL_GetTicks(); return; }   /* nothing to show */
    G.screen = SCR_SAVER;
}

/* a whole picture (never cropped) fitted above the name band, zoomed by z (<= 1) */
static void saver_draw_pic(SDL_Texture *t, double z, Uint8 alpha) {
    int tw, th;
    if (!t || SDL_QueryTexture(t, NULL, NULL, &tw, &th) != 0) return;
    double sc = SDL_min((double)(SCREEN_W - 32) / tw, (double)(SCREEN_H - 74 - 20) / th) * z;
    int w = (int)(tw * sc), h = (int)(th * sc);
    SDL_Rect r = {(SCREEN_W - w) / 2, (SCREEN_H - 74 - h) / 2 + 10, w, h};
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaMod(t, alpha);
    SDL_RenderCopy(G.ren, t, NULL, &r);
    SDL_SetTextureAlphaMod(t, 255);
}

static void draw_saver(void) {
    SDL_SetRenderDrawColor(G.ren, 0, 0, 0, 255);
    SDL_RenderClear(G.ren);
    Uint32 now = SDL_GetTicks(), age = now - sv_shown;
    int fade = age < SAVER_FADE_MS ? (int)(age * 255 / SAVER_FADE_MS) : 255;
    if (sv_video) {
        SDL_Texture *v = preview_pump();
        if (v) {
            SDL_SetTextureBlendMode(v, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(v, (Uint8)fade);
            SDL_Rect vr = {(SCREEN_W - 640) / 2, 0, 640, 480};
            preview_draw(v, &vr);
            SDL_SetTextureAlphaMod(v, 255);
        } else if (sv_prev) saver_draw_pic(sv_prev, 1.0, 255);
        /* a video that won't play: on to another game's video */
        if ((pv.pid > 0 && pv.eof && !pv.frames) || (!pv.frames && age > 5000)) {
            preview_stop();
            sv_video = 0;                     /* not this one again (see saver_next_game) */
            G.saver_next = now;
        }
    } else {
        double z = 0.92 + 0.08 * (double)age / SAVER_PIC_MS;    /* slow zoom in, up to the whole picture */
        if (sv_prev && fade < 255) saver_draw_pic(sv_prev, 1.0, (Uint8)(255 - fade));
        saver_draw_pic(sv_pic, z, (Uint8)fade);
    }
    if (sv_video && pv.eof && pv.frames && pv.have == 0) saver_next_game();     /* the video ended */
    else if (now >= G.saver_next) saver_next_game();
    /* name and how to play it, on a dark band */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, SCREEN_H - 74, SCREEN_W, 74, (Col){0, 0, 0, 160});
    char lab[256];
    MEnt *m = media_get(G.saver_sys, G.saver_path);
    const char *b = strrchr(G.saver_path, '/');
    make_label(b ? b + 1 : G.saver_path, lab, sizeof lab);
    draw_text(G.f_med, m && m->f[MF_NAME] ? m->f[MF_NAME] : lab, 24, SCREEN_H - 66, (Col){255, 255, 255, 255}, 0, SCREEN_W - 48);
    char sub[160];
    snprintf(sub, sizeof sub, "%s     A / START  play this game     B  back", G.systems[G.saver_sys].name);
    draw_text(G.f_small, sub, 24, SCREEN_H - 32, (Col){200, 200, 200, 255}, 0, SCREEN_W - 48);
}

static void saver_input(enum Action a) {
    preview_stop();
    saver_free_pics();
    G.last_input = SDL_GetTicks();
    if (a == A_OK || a == A_MENU) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s", G.saver_path);
        int sys = G.saver_sys;
        G.screen = G.saver_ret;
        launch(sys, path);
        return;
    }
    G.screen = G.saver_ret;
}

static int draw_wrapped(TTF_Font *font, const char *text, int x, int y, int w, int lh, int skip, int max, Col c);
/* ---------- Controls page (X on a game > Controls) ---------- */
typedef struct { char name[32]; int pad; } CtlRow;   /* console button, PADB index */
static int ctl_rows(int sys, CtlRow *rows, int max) {
    int c = ctrl_for(sys), n = 0;
    if (c < 0) return 0;
    char buf[300];
    snprintf(buf, sizeof buf, "%s", CTRL[c].map);
    for (char *save = NULL, *t = strtok_r(buf, " ", &save); t && n < max; t = strtok_r(NULL, " ", &save)) {
        char *eq = strchr(t, '=');
        if (!eq) continue;
        *eq = 0;
        int pi = padb_find(eq + 1);
        if (pi < 0) continue;
        snprintf(rows[n].name, sizeof rows[n].name, "%s", t);
        for (char *q = rows[n].name; *q; q++) if (*q == '-') *q = ' ';
        rows[n].pad = pi;
        n++;
    }
    return n;
}

static void draw_controls(void) {
    char t[96];
    snprintf(t, sizeof t, "Controls  \xC2\xB7  %s", G.systems[G.gm_sys].name);
    draw_header(t);
    CtlRow rows[12];
    int n = ctl_rows(G.gm_sys, rows, 12);
    PadMap m;
    int game_has = 0, sys_has = 0;
    padmap_get(G.gm_sys, G.ctl_scope ? NULL : G.gm_path, &m, &game_has, &sys_has);
    char scope[160];
    snprintf(scope, sizeof scope, G.ctl_scope ? "Changes apply to every %s game" : "Changes apply to this game only", G.systems[G.gm_sys].name);
    draw_text(G.f_small, scope, 20, 54, C_ACCENT2, 0, SCREEN_W - 40);
    int rh = 30, y0 = 80;
    for (int i = 0; i < n; i++) {
        int y = y0 + i * rh, sel = i == G.ctl_sel;
        if (sel) fill_round(12, y - 2, SCREEN_W - 24, rh - 2, 8, C_ACCENT);
        draw_text(G.f_small, rows[i].name, 30, y + 3, sel ? C_DARK : C_TEXT, 0, 280);
        int idx = m.idx[rows[i].pad];
        const char *bn = "?";
        for (int k = 0; k < NPADB; k++) if (PADB[k].idx == idx) bn = PADB[k].name;
        char v[48];
        PadMap def;
        padmap_default(&def, G.gm_sys, G.ctl_scope ? NULL : G.gm_path);
        snprintf(v, sizeof v, "%s%s", bn, idx != def.idx[rows[i].pad] ? "  (changed)" : "");
        draw_text(G.f_small, v, SCREEN_W - 30, y + 3, sel ? C_DARK : C_DIM, 2, 300);
    }
    int y = y0 + n * rh + 6;
    int c = ctrl_for(G.gm_sys);
    if (c >= 0 && CTRL[c].note) y += 24 * draw_wrapped(G.f_small, CTRL[c].note, 20, y, SCREEN_W - 40, 24, 0, 3, C_ACCENT2);
    if (y < SCREEN_H - 90)
        draw_wrapped(G.f_small, ffrw_plain(&G.systems[G.gm_sys])
                         ? (DESKTOP ? "Hold R2 to fast-forward, L2 to rewind. SELECT+START quit, Home menu, SELECT+R1/L1 save/load, SELECT+X screenshot."
                                    : "Hold R2 to fast-forward, L2 to rewind. START+M quit, M menu, SELECT+R1/L1 save/load, SELECT+X screenshot.")
                         : (DESKTOP ? "Any game: SELECT+START quit, Home menu, SELECT+R1/L1 save/load, SELECT+R2 fast-forward, SELECT+L2 rewind, SELECT+X screenshot."
                                    : "Any game: START+M quit, M menu, SELECT+R1/L1 save/load, SELECT+R2 fast-forward, SELECT+L2 rewind, SELECT+X screenshot."),
                     20, y, SCREEN_W - 40, 22, 0, 2, C_DIM);
    draw_footer("LEFT/RIGHT  change     Y  this game/all games     X  reset     B  back");
}

static void controls_input(enum Action a) {
    CtlRow rows[12];
    int n = ctl_rows(G.gm_sys, rows, 12);
    if (a == A_UP && n) G.ctl_sel = (G.ctl_sel + n - 1) % n;
    if (a == A_DOWN && n) G.ctl_sel = (G.ctl_sel + 1) % n;
    if (a == A_Y) G.ctl_scope = !G.ctl_scope;
    if (a == A_BACK) G.screen = SCR_GMENU;
    const char *path = G.ctl_scope ? NULL : G.gm_path;
    if (a == A_X) { padmap_put(G.gm_sys, path, NULL); toast(G.ctl_scope ? "Buttons reset for this console" : "Buttons reset for this game"); }
    if ((a == A_LEFT || a == A_RIGHT || a == A_OK) && n) {
        PadMap m;
        padmap_get(G.gm_sys, path, &m, NULL, NULL);
        int pi = rows[G.ctl_sel].pad, cur = 0;
        for (int k = 0; k < NPADB; k++) if (PADB[k].idx == m.idx[pi]) cur = k;
        cur = (cur + (a == A_LEFT ? NPADB - 1 : 1)) % NPADB;
        m.idx[pi] = PADB[cur].idx;
        padmap_put(G.gm_sys, path, &m);
    }
}

/* ---------- About this game (from the media index) ---------- */
/* draws text word-wrapped into width w from line `skip`, at most `max` lines;
   returns how many lines the whole text has */
static int draw_wrapped(TTF_Font *font, const char *text, int x, int y, int w, int lh, int skip, int max, Col c) {
    int lines = 0;
    if (wrap_center) { x += w / 2; }
#define WRAP_LINE(s, yy) draw_text(font, s, x, yy, c, wrap_center ? 1 : 0, w)
    char line[512] = "";
    const char *p = text;
    while (*p) {
        /* next word (or a newline) */
        if (*p == '\n') {
            if (lines >= skip && lines - skip < max) WRAP_LINE(line, y + (lines - skip) * lh);
            lines++; line[0] = 0; p++;
            continue;
        }
        const char *e = p;
        while (*e && *e != ' ' && *e != '\n') e++;
        char word[256];
        snprintf(word, sizeof word, "%.*s", (int)(e - p), p);
        char test[768];
        snprintf(test, sizeof test, "%s%s%s", line, line[0] ? " " : "", word);
        int tw = 0;
        text_size(font, test, &tw);
        if (tw > w && line[0]) {
            if (lines >= skip && lines - skip < max) WRAP_LINE(line, y + (lines - skip) * lh);
            lines++;
            snprintf(line, sizeof line, "%s", word);
        } else snprintf(line, sizeof line, "%s", test);
        p = *e == ' ' ? e + 1 : e;
    }
    if (line[0]) {
        if (lines >= skip && lines - skip < max) WRAP_LINE(line, y + (lines - skip) * lh);
        lines++;
    }
#undef WRAP_LINE
    return lines;
}

static int info_lines;

/* the game's logo (the "marquee" other frontends and ScreenScraper call it) */
static SDL_Texture *info_logo(const char *path) {
    static SDL_Texture *t;
    static char for_path[PATH_LEN];
    if (!path || !path[0]) return NULL;
    if (strcmp(for_path, path)) {
        if (t) SDL_DestroyTexture(t);
        t = NULL;
        snprintf(for_path, sizeof for_path, "%s", path);
        SDL_Surface *sf = load_art_cached(path);
        if (sf) { t = SDL_CreateTextureFromSurface(G.ren, sf); SDL_FreeSurface(sf); }
    }
    return t;
}

static void draw_info(void) {
    MEnt *m = media_get(G.gm_sys, G.gm_path);
    draw_header(m && m->f[MF_NAME] ? m->f[MF_NAME] : G.gm_label);
    SDL_Texture *art = art_for(G.systems[G.gm_sys].id, G.gm_path);
    int tx = 20, tw = SCREEN_W - 40;
    if (art) { fill_round(SCREEN_W - 214, 56, 196, 260, 12, C_PANEL); draw_art(art, SCREEN_W - 208, 62, 184, 248); tw = SCREEN_W - 260; }
    /* from ScreenScraper: say so (their terms ask for it) */
    int from_ss = m && ((m->f[MF_DESC] && m->f[MF_IMAGE] && strstr(m->f[MF_IMAGE], "/screenscraper/")) ||
                        (m->f[MF_MARQUEE] && strstr(m->f[MF_MARQUEE], "/screenscraper/")));
    if (art && from_ss) draw_text(G.f_small, "ScreenScraper.fr", SCREEN_W - 116, 320, C_DIM, 1, 196);
    char facts[400] = "";
    if (m) {
        const char *bits[] = {m->f[MF_YEAR], m->f[MF_GENRE], m->f[MF_DEV], m->f[MF_PUB] && (!m->f[MF_DEV] || strcmp(m->f[MF_PUB], m->f[MF_DEV])) ? m->f[MF_PUB] : NULL};
        for (int i = 0; i < 4; i++)
            if (bits[i]) snprintf(facts + strlen(facts), sizeof facts - strlen(facts), "%s%s", facts[0] ? "  ·  " : "", bits[i]);
    }
    int y = 58;
    SDL_Texture *logo = m ? info_logo(m->f[MF_MARQUEE]) : NULL;
    if (logo) {
        int lw = 0, lh0 = 0;
        SDL_QueryTexture(logo, NULL, NULL, &lw, &lh0);
        int boxh = 64, boxw = tw < 320 ? tw : 320;
        if (lw > 0 && lh0 > 0) {
            double k = SDL_min((double)boxw / lw, (double)boxh / lh0);
            SDL_Rect r = {tx, y, (int)(lw * k), (int)(lh0 * k)};
            SDL_RenderCopy(G.ren, logo, NULL, &r);
            y += r.h + 8;
        }
    }
    if (facts[0]) y += 24 * draw_wrapped(G.f_small, facts, tx, y, tw, 24, 0, 3, C_ACCENT2);
    char line2[200] = "";
    if (m && m->f[MF_PLAYERS]) snprintf(line2, sizeof line2, "%s player%s", m->f[MF_PLAYERS], strcmp(m->f[MF_PLAYERS], "1") ? "s" : "");
    if (m && m->f[MF_RATING]) {
        int stars = (int)(atof(m->f[MF_RATING]) * 5 + 0.5);
        snprintf(line2 + strlen(line2), sizeof line2 - strlen(line2), "%sRating %d/5", line2[0] ? "  ·  " : "", stars);
    }
    if (line2[0]) { draw_text(G.f_small, line2, tx, y, C_DIM, 0, tw); y += 30; }
    /* play time: how long, how often, when last */
    long sec = play_total(G.gm_sys, G.gm_path);
    if (sec > 0) {
        char pt[48], line3[200];
        fmt_playtime(sec, pt, sizeof pt);
        snprintf(line3, sizeof line3, "Played %s", pt);
        int times = gopt_int(G.gm_path, "plays", 0);
        if (times > 0) snprintf(line3 + strlen(line3), sizeof line3 - strlen(line3), "  \xC2\xB7  %d time%s", times, times == 1 ? "" : "s");
        time_t last = (time_t)atoll(gopt_get(G.gm_path, "plast") ? gopt_get(G.gm_path, "plast") : "0");
        struct tm tm;
        if (last > 0 && localtime_r(&last, &tm)) {
            char d[40];
            strftime(d, sizeof d, "%B %-d, %Y", &tm);
            snprintf(line3 + strlen(line3), sizeof line3 - strlen(line3), "  \xC2\xB7  last %s", d);
        }
        draw_text(G.f_small, line3, tx, y, C_ACCENT2, 0, tw);
        y += 30;
    }
    y = chk_info_lines(G.gm_sys, G.gm_path, tx, y, tw);      /* BIOS needed, dump verified (check.h) */
    /* a port: where its own game files go (port.json, ports.h) */
    if (!strcmp(G.systems[G.gm_sys].core, "port")) {
        const char *inst = port_inst(G.gm_path);
        if (inst[0]) {
            char t[1200];
            snprintf(t, sizeof t, "%s %s", tr("Your game files:"), inst);
            int nl = draw_wrapped(G.f_small, t, tx, y, tw, 24, 0, 4, C_ACCENT2);
            y += 24 * (nl < 4 ? nl : 4) + 6;
        }
    }
    int lh = 24, max = (SCREEN_H - 40 - y) / lh;
    if (m && m->f[MF_DESC]) info_lines = draw_wrapped(G.f_small, m->f[MF_DESC], tx, y + 4, tw, lh, G.info_scroll, max, C_TEXT);
    else { info_lines = 0; draw_text(G.f_small, "No description for this game", tx, y + 4, C_DIM, 0, 0); }
    int mk = mn_available(G.gm_sys, G.gm_path);      /* Y: its manual or map (manual.h) */
    const char *yh = mk == 1 ? "     Y  manual" : mk == 2 ? "     Y  map" : mk == 3 ? "     Y  manual & map" : "";
    char foot[160];
    snprintf(foot, sizeof foot, "%s%s     B  back", info_lines > max ? "UP/DOWN  scroll     A  play" : "A  play", yh);
    draw_footer(foot);
}

static void info_input(enum Action a) {
    if (a == A_UP && G.info_scroll > 0) G.info_scroll--;
    if (a == A_DOWN && G.info_scroll < info_lines - 3) G.info_scroll++;
    if (a == A_PGUP) G.info_scroll = G.info_scroll > 8 ? G.info_scroll - 8 : 0;
    if (a == A_PGDN && G.info_scroll + 8 < info_lines) G.info_scroll += 8;
    if (a == A_BACK) G.screen = SCR_GMENU;
    if (a == A_Y && mn_available(G.gm_sys, G.gm_path)) qm_open_manual(G.gm_sys, G.gm_path);
    if (a == A_OK) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s", G.gm_path);
        G.screen = G.gm_ret;
        launch(G.gm_sys, path);
    }
}

/* ---------- charger popup ----------
   "When plugged in" (DATA/charge_bypass): 0 ask (default), 1 always run from
   the charger, 2 always charge. Asking shows a popup when a charger is
   connected; doing nothing for 10 seconds charges the battery. The choice
   lasts until the charger is unplugged (/run/ember-bypass, read by ember-hwd). */
#define CHG_SECONDS 10

static void chg_choose(int run_from_charger) {
    FILE *f = fopen(env_or("EMBER_BYPASS_RUN", RP("/run/ember-bypass")), "w");
    if (f) { fprintf(f, "%d\n", run_from_charger); fclose(f); }
    G.chg_until = 0;
    toast(run_from_charger ? "Running from the charger, battery resting" : "Charging the battery");
    int chg, lvl = battery_percent(&chg);
    if (run_from_charger && lvl >= 0 && lvl < 50) toast("Below 50%: charging to your limit first, then running from the charger");
}

static void chg_check(void) {
    static int was = -1;
    int now = battery_plugged();
    if (was == 0 && now == 1 && pref_int("charge_bypass", 0) == 0) {
        G.chg_until = SDL_GetTicks() + CHG_SECONDS * 1000;
        G.chg_sel = 0;
    }
    if (!now) G.chg_until = 0;
    /* plugging in or unplugging is using the device: a fresh idle count, or
       unplugging after a while idle on the charger slept at once (the battery's
       idle limit had long passed) */
    if (was >= 0 && now != was) G.last_input = SDL_GetTicks();
    was = now;
    if (G.chg_until && SDL_GetTicks() >= G.chg_until) chg_choose(0);
}

/* ---------- low battery: ember-hwd writes /run/ember-lowbat, "warn <percent>
   <level>" when it is low, "off <percent> <seconds>" while it counts down to
   saving and turning off; no file = fine or plugged in ---------- */
static struct { int state, cap, left; } lowbat;   /* state 0 fine, 1 low, 2 turning off */
static void lowbat_poll(void) {
#ifndef EMBER_DESKTOP
    static int toasted = 101;
    char b[64] = "", w[8] = "";
    FILE *f = fopen(env_or("EMBER_LOWBAT_FILE", RP("/run/ember-lowbat")), "r");
    if (f) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
    int a = 0, c = 0, was = lowbat.state;
    lowbat.state = 0;
    if (sscanf(b, "%7s %d %d", w, &a, &c) == 3) {
        if (!strcmp(w, "warn")) { lowbat.state = 1; lowbat.cap = a; }
        else if (!strcmp(w, "off")) { lowbat.state = 2; lowbat.cap = a; lowbat.left = c; }
    }
    if (lowbat.state == 1 && c < toasted) {
        char m[96];
        snprintf(m, sizeof m, tr("Battery low: %d%%. Plug in soon."), a);
        toast(m);
        G.toast_until = SDL_GetTicks() + 6000;
        toasted = c;
    }
    if (lowbat.state == 0) toasted = 101;
    /* counting down: keep the screen awake and lit so it can be seen */
    if (lowbat.state == 2) G.last_input = SDL_GetTicks();
    if (was == 2 && lowbat.state == 0) toast("Charging - carrying on");
#endif
}

static void draw_lowbat(void) {
    if (lowbat.state != 2) return;
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(G.ren, 0, 0, 0, 170);
    SDL_RenderFillRect(G.ren, NULL);
    glass_over = 1;
    int w = SCREEN_W - 120, h = 210, x = 60, y = (SCREEN_H - h) / 2;
    Col red = {200, 48, 48, 255};
    fill_round(x, y, w, h, 16, red);
    /* battery outline, nearly empty */
    int bx = SCREEN_W / 2 - 30, by = y + 22;
    fill_round(bx, by, 56, 28, 5, (Col){255, 255, 255, 255});
    fill_round(bx + 3, by + 3, 50, 22, 3, red);
    fill(bx + 56, by + 8, 5, 12, (Col){255, 255, 255, 255});
    fill(bx + 6, by + 6, 6, 16, (Col){255, 255, 255, 255});
    Col white = {255, 255, 255, 255};
    draw_text(G.f_med, tr("Battery empty"), SCREEN_W / 2, y + 62, white, 1, w - 40);
    char m[160];
    snprintf(m, sizeof m, tr("Saving your game and turning off in %d s"), lowbat.left);
    draw_text(G.f_med, m, SCREEN_W / 2, y + 104, white, 1, w - 40);
    draw_text(G.f_small, tr("Plug in the charger to keep playing"), SCREEN_W / 2, y + 150, (Col){255, 220, 220, 255}, 1, w - 40);
}

static void draw_chg(void) {
    if (!G.chg_until) return;
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(G.ren, 0, 0, 0, 150);
    SDL_RenderFillRect(G.ren, NULL);
    glass_over = 1;
    int w = 480, h = 250, x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2;
    fill_round(x, y, w, h, 16, C_PANEL);
    draw_text(G.f_med, "Charger connected", SCREEN_W / 2, y + 20, C_TEXT, 1, 0);
    static const char *opt[2] = {"Charge the battery", "Run from the charger"};
    for (int i = 0; i < 2; i++) {
        int oy = y + 70 + i * 56;
        if (i == G.chg_sel) fill_round(x + 24, oy, w - 48, 46, 10, C_ACCENT);
        draw_text(G.f_med, opt[i], SCREEN_W / 2, oy + 10, i == G.chg_sel ? C_DARK : C_TEXT, 1, 0);
    }
    int left = (int)((G.chg_until - SDL_GetTicks() + 999) / 1000);
    char t[96];
    snprintf(t, sizeof t, "Charges the battery in %d s if you don't choose", left > 0 ? left : 0);
    draw_text(G.f_small, t, SCREEN_W / 2, y + h - 34, C_DIM, 1, 0);
}

#include "clock.h"
#include "calendar.h"
#include "photos.h"
#include "media.h"              /* Ember's music and video players */
#include "uisound.h"              /* Menu sounds: ticks and chimes as you move round the menus */
#include "views.h"
#include "shelves.h"             /* Shelves: the library as a bookcase, one shelf per list */
#include "myshelf.h"             /* My shelf: your own games, in your order */
#include "opts.h"
#include "pads.h"
#include "tv.h"             /* TV mode: couch layout, picture size, controllers when the TV connects */
#include "netnear.h"
#include "send.h"            /* Send to another Ember: games and saves between devices */
#include "steamport.h"       /* the player's Steam games that have a handheld version (ember-steamports) */

/* Idle sleep: after "ember/auto_sleep" idle minutes on battery (default 10)
   or "ember/auto_sleep_ac" with a charger connected (default 0 = never), the
   device goes to sleep, screensaver or not. The photo frame,
   calendar display mode, a ringing alarm and a file coming in from the
   companion app keep it awake; a running timer or alarm wakes it again
   (ember-hwd). */
static void idle_sleep_check(void) {
#ifndef EMBER_DESKTOP
    /* ember-web touches this every few seconds during an upload. A change
       counts, not its age: the clock may jump when the time is set. */
    static time_t beat;
    static Uint32 last_upload;
    struct stat ub;
    if (stat(RP("/tmp/ember-upload"), &ub) == 0 && ub.st_mtime != beat) { beat = ub.st_mtime; last_upload = SDL_GetTicks(); }
    int mins = battery_plugged() ? pref_int("ember/auto_sleep_ac", 0) : pref_int("ember/auto_sleep", 10);
    if (mins <= 0 || ring_kind || G.players_pid > 0) return;
    if ((G.screen == SCR_PHOTOS && ph_frame) || (G.screen == SCR_CALENDAR && cal_display)) return;
    Uint32 wait = getenv("EMBER_SLEEP_MS") ? (Uint32)atoi(getenv("EMBER_SLEEP_MS")) : (Uint32)mins * 60000u;  /* dev aid */
    if (SDL_GetTicks() - G.last_input < wait) return;
    if (last_upload && SDL_GetTicks() - last_upload < 60000u) return;   /* a minute: the next file may follow */
    if (music_idle()) return;              /* music playing: only the screen goes off */
    fprintf(stderr, "ember: idle %d min, going to sleep\n", mins);
    if (G.screen == SCR_SAVER) { preview_stop(); saver_free_pics(); G.screen = G.saver_ret; }
    G.last_input = SDL_GetTicks();     /* waking starts a fresh idle count */
    power_action(1);
#endif
}


/* the companion app's Remote page: lines "k up" (a button) or "t text"
   (typed into the on-screen keyboard) through /run/ember-remote */
static void remote_poll(void) {
    static int fd = -2;         /* (Windows: no mkfifo, so no Remote page yet) */
    if (fd == -2) {
        const char *p = RP("/run/ember-remote");
        unlink(p);
        fd = mkfifo(p, 0600) == 0 ? open(p, O_RDWR | O_NONBLOCK | O_CLOEXEC) : -1;   /* RDWR: never "closed" */
    }
    if (fd < 0) return;
    static char buf[512];
    static size_t have;
    ssize_t n = read(fd, buf + have, sizeof buf - 1 - have);
    if (n <= 0) return;
    have += (size_t)n;
    buf[have] = 0;
    char *nl;
    while ((nl = strchr(buf, '\n'))) {
        *nl = 0;
        if (buf[0] == 'k' && buf[1] == ' ') {
            static const struct { const char *k; enum Action a; } map[] = {
                {"up", A_UP}, {"down", A_DOWN}, {"left", A_LEFT}, {"right", A_RIGHT}, {"a", A_OK}, {"b", A_BACK},
                {"x", A_X}, {"y", A_Y}, {"l", A_PGUP}, {"r", A_PGDN}, {"start", A_MENU}, {"select", A_CANCEL}, {"r2", A_SEARCH}};
            const char *k = buf + 2;
            if (G.screen == SCR_KEYBOARD && !strcmp(k, "enter")) kb_done();
            else if (G.screen == SCR_KEYBOARD && !strcmp(k, "backspace")) kb_backspace();
            else for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) if (!strcmp(k, map[i].k)) { handle(map[i].a); break; }
        } else if (buf[0] == 't' && buf[1] == ' ') {
            if (G.screen == SCR_KEYBOARD) kb_type(buf + 2);
            else toast("Open a text box on the device first, then type");
        }
        size_t used = (size_t)(nl - buf) + 1;
        memmove(buf, nl + 1, have - used + 1);
        have -= used;
    }
    if (have >= sizeof buf - 1) have = 0;
}

/* ---------- Kid mode (Settings > System): the home screen has only the games
   picked for kids (kidgames.h; with none picked, Favorites and your
   collections), and nothing can be changed or deleted: no Settings,
   no game menu (X), no favourites to undo (Y), no search, RetroArch's menu
   without its settings. Leaving it: on the home screen
   UP UP DOWN DOWN LEFT RIGHT LEFT RIGHT B A. "ember/kid_mode". ---------- */
static const enum Action KID_CODE[] = {A_UP, A_UP, A_DOWN, A_DOWN, A_LEFT, A_RIGHT, A_LEFT, A_RIGHT, A_BACK, A_OK};
#define KID_CODE_N 10
static int kid_on(void) { return !DESKTOP && pref_int("ember/kid_mode", 0) != 0; }

static void kid_start(void) {
    if (kid_on()) return;
    G.coll_dirty |= COLL_ALL;
    coll_counts();
    kg_load();
    if (kg_active_count() <= 0 && G.coll_count[T_FAV] <= 0 && ncolls == 0) {
        toast("Pick the kids' games first: Settings > System > Kids' games, or X on a game > For kids");
        G.toast_until = SDL_GetTicks() + 6000;
        return;
    }
    pref_set_int("ember/kid_mode", 1);
    build_tiles();
    G.home_sel = 0;
    G.screen = SCR_HOME;
    toast("Kid mode on. To leave it, on the home screen press UP UP DOWN DOWN LEFT RIGHT LEFT RIGHT B A");
    G.toast_until = SDL_GetTicks() + 9000;
}

/* 1 when the button is not for kids (or finished the code) */
static int kid_input(enum Action a) {
    static int pos;
    if (G.screen == SCR_HOME) {
        if (a == KID_CODE[pos]) {
            if (++pos == KID_CODE_N) {
                pos = 0;
                pref_set_int("ember/kid_mode", 0);
                build_tiles();
                toast("Kid mode off");
                if (prof_count() >= 2) prof_open(SCR_HOME, 0);   /* a kid player's: who plays now */
                return 1;
            }
            if (a == A_BACK) return 1;     /* the code's B doesn't do anything else */
        } else pos = a == KID_CODE[0] ? 1 : 0;
    } else pos = 0;
    switch (a) {
    case A_X: case A_Y: case A_SEARCH: case A_CANCEL: case A_OPTS: return 1;
    default: break;
    }
    /* the START menu (resume, sleep, turn off) stays; Settings and the game
       menu can't be reached, but just in case */
    return G.screen == SCR_SETTINGS || G.screen == SCR_GMENU;
}

static void handle(enum Action a) {
    static enum Screen before_power = SCR_HOME;
    if (a == A_NONE) return;
    if (a == A_QUIT) { G.running = 0; return; }
    G.last_input = SDL_GetTicks();
    if (music_wake()) return;              /* the screen was off for the music */
    if (ring_input(a)) return;
    navsnd(a);
    if (opt_on) { opts_input(a); return; }
    if (a == A_OPTS && !kid_on()) { opts_open(); return; }
    if (G.screen == SCR_SAVER) { saver_input(a); return; }
    if (kid_on() && kid_input(a)) return;
    if (tip_input(a)) return;              /* a first-time tip closes (tips.h) */
    if (G.chg_until) {                       /* charger popup takes the buttons */
        if (a == A_UP || a == A_DOWN) G.chg_sel ^= 1;
        else if (a == A_OK) chg_choose(G.chg_sel);
        else if (a == A_BACK) chg_choose(0);
        return;
    }

    if (G.screen == SCR_SWITCH) { switch_input(a); return; }
    if (G.screen == SCR_QMENU) { qm_input(a); return; }
    if (G.screen == SCR_STREAM) { stream_input(a); return; }
    if (G.screen == SCR_MUSIC) { music_input(a); return; }
    if (G.screen == SCR_CLOCK) { clock_input(a); return; }
    if (G.screen == SCR_CALENDAR) { calendar_input(a); return; }
    if (G.screen == SCR_PHOTOS) { photos_input(a); return; }
    if (G.screen == SCR_INFO) { info_input(a); return; }
    if (G.screen == SCR_ACHIEVE) { ch_input(a); return; }
    if (G.screen == SCR_CONTROLS) { controls_input(a); return; }
#ifdef EMBER_DESKTOP
    if (G.screen == SCR_EMUS) { emus_handle(a); return; }
#endif
    if (G.screen == SCR_SUPPORT) {
        if (a == A_OK && support_browser()) toast(SDL_OpenURL("https://" SUPPORT_URL) == 0 ? "Opening page" : "Could not open the page");
        else if (a == A_BACK || a == A_OK) G.screen = SCR_SETTINGS;
        return;
    }
    if (a == A_CANCEL && (G.screen == SCR_HOME || G.screen == SCR_GAMES || G.screen == SCR_RECENT)) { switch_open(); return; }
    if (a == A_SEARCH && (G.screen == SCR_HOME || G.screen == SCR_GAMES || G.screen == SCR_RECENT)) {
        /* in a console's list: that console; in a search: the same place again; else every console */
        int sys = G.screen == SCR_GAMES ? (G.list_kind == T_SYS ? G.cur_sys : G.list_kind == T_SEARCH ? G.search_sys : -1) : -1;
        if (G.screen == SCR_GAMES && G.list_kind == T_SEARCH) G.screen = G.search_ret;   /* a new search returns where the first one began */
        search_open(sys);
        return;
    }
    if (G.screen == SCR_KEYBOARD && a == A_MENU) { kb_done(); return; }
    if (G.screen == SCR_PADS && a == A_MENU) { pads_input(a); return; }   /* START: play (or done), not the power menu */
    if (G.screen != SCR_POWER && a == A_MENU) {
        before_power = G.screen;
        G.screen = SCR_POWER;
        G.power_sel = 0;
        return;
    }

    switch (G.screen) {
    case SCR_SWITCH: case SCR_STREAM: case SCR_MUSIC: case SCR_CLOCK: case SCR_CALENDAR: case SCR_PHOTOS: case SCR_SUPPORT: case SCR_INFO: case SCR_ACHIEVE: case SCR_SAVER: case SCR_CONTROLS: case SCR_EMUS: case SCR_QMENU: break;   /* handled above */
    case SCR_HOME: {
        if (kid_on()) home_lv = 0;           /* kids: the one row (their UP/DOWN is the code out) */
        /* UP and DOWN go between Search, the main row, the second row and Settings,
           and stop at the top and bottom */
        if ((a == A_UP || a == A_DOWN) && !kid_on()) {
            int lv = home_lv + (a == A_DOWN ? 1 : -1);
            if (lv == 1 && !nhome2) lv += a == A_DOWN ? 1 : -1;
            if (lv >= -1 && lv <= 2) home_lv = lv;
            break;
        }
        if (a == A_BACK && home_lv != 0) { home_lv = 0; break; }   /* B: back to the main row */
        if (home_lv == -1 || home_lv == 2) {
            if (a == A_OK) {
                if (home_lv == -1) search_open(-1);
                else { G.set_cat = -1; G.screen = SCR_SETTINGS; G.wifi_poll_at = 0; }
            }
            break;
        }
        Tile *row = home_lv == 1 ? home2 : G.tiles;
        int n = home_lv == 1 ? nhome2 : home_count(), *sel = home_lv == 1 ? &home2_sel : &G.home_sel;
        if (n > 0 && (a == A_LEFT || a == A_PGUP)) *sel = (*sel + n - 1) % n;
        if (n > 0 && (a == A_RIGHT || a == A_PGDN)) *sel = (*sel + 1) % n;
        if (a == A_OK && n > 0) {
            sh_games_ret = 0;
            Tile *t = &row[*sel];
            switch (t->kind) {
            case T_SYS: open_system(t->sys); break;
            case T_NEARBY: near_open_screen(); break;
            case T_RECENT: load_recent(); G.recent_sel = 0; G.screen = SCR_RECENT; break;
            case T_FAV: case T_MULTI: case T_PARTY: case T_DISCOVER: case T_MOST: case T_KIDS: open_collection(t->kind); break;
            case T_MINE: myshelf_open(); break;
            case T_GENRE: genres_build(); G.genre_sel = G.genre_top = 0; G.screen = SCR_GENRES; break;
            case T_CLOCK: clock_open(); break;
            case T_CALENDAR: calendar_open(); break;
            case T_PHOTOS: photos_open(); break;
            case T_SHOTS: photos_open_album(1); break;
            case T_PLAYER: prof_open(SCR_HOME, 0); break;
            case T_DAILY: daily_open(SCR_HOME); break;
            case T_SHELVES: shelves_open(); break;
            case T_MUSIC: music_open_from(SCR_HOME); break;
            case T_VIDEOS: videos_open_from(SCR_HOME); break;
            case T_COLL:
                if (t->sys >= 0 && t->sys < ncolls) {
                    snprintf(G.cur_coll, sizeof G.cur_coll, "%s", coll_names[t->sys]);
                    open_collection(T_COLL);
                }
                break;
            default: break;
            }
        }
        break;
    }
    case SCR_GAMES:
        if (game_view() != VIEW_LIST) games_view_move(a);
        else {
            if (a == A_UP && G.game_sel > 0) G.game_sel--;
            if (a == A_DOWN && G.game_sel < G.nroms - 1) G.game_sel++;
            if (a == A_LEFT || a == A_PGUP) { G.game_sel -= 9; if (G.game_sel < 0) G.game_sel = 0; }
            if (a == A_RIGHT || a == A_PGDN) { G.game_sel += 9; if (G.game_sel > G.nroms - 1) G.game_sel = G.nroms - 1; }
        }
        if (G.game_sel < 0) G.game_sel = 0;
        if (G.nroms > 0 && lib_is_folder(&G.roms[G.game_sel])) {     /* a folder (library.h) */
            if (a == A_OK) lib_enter(&G.roms[G.game_sel]);
            else if (a == A_BACK && lib_up()) {}
            else if (a == A_BACK) { G.screen = SCR_HOME; G.coll_dirty |= COLL_LISTS; }
            break;
        }
        if (a == A_OK && G.nroms > 0) {
            char path[PATH_LEN];
            snprintf(path, sizeof path, "%s", G.roms[G.game_sel].path);
            launch(G.roms[G.game_sel].sys, path);
        }
        if (a == A_X && G.nroms > 0) gmenu_open(G.roms[G.game_sel].sys, G.roms[G.game_sel].path);
        if (a == A_Y) list_toggle_fav();
        if (a == A_BACK && lib_up()) break;
        if (a == A_BACK) {
            G.screen = G.list_kind == T_GENRE ? SCR_GENRES : sh_games_ret && G.list_kind == T_SYS ? SCR_SHELVES : SCR_HOME;
            sh_games_ret = 0;
            G.coll_dirty |= COLL_LISTS;
        }
        break;
    case SCR_INTRO:
        if (a == A_BACK) qm_boot_skip = 1;   /* B: the home screen, not the last game */
        if (a) intro_end();                  /* any button skips it */
        break;
    case SCR_WELCOME:
        welcome_input(a);
        break;
    case SCR_GENRES:
        if (a == A_UP && G.genre_sel > 0) G.genre_sel--;
        if (a == A_DOWN && G.genre_sel < G.ngenres - 1) G.genre_sel++;
        if (a == A_LEFT || a == A_PGUP) { G.genre_sel -= 9; if (G.genre_sel < 0) G.genre_sel = 0; }
        if (a == A_RIGHT || a == A_PGDN) { G.genre_sel += 9; if (G.genre_sel > G.ngenres - 1) G.genre_sel = G.ngenres > 0 ? G.ngenres - 1 : 0; }
        if (a == A_OK && G.ngenres > 0) {
            snprintf(G.cur_genre, sizeof G.cur_genre, "%s", G.genres[G.genre_sel]);
            open_collection(T_GENRE);
        }
        if (a == A_BACK) G.screen = SCR_HOME;
        break;
    case SCR_GMENU:
        if (a == A_UP || a == A_DOWN || a == A_BACK || a == A_X) G.gm_del_armed = 0;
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
    case SCR_PADS: pads_input(a); break;
    case SCR_NEARBY: nearby_input(a); break;
    case SCR_SEND: send_input(a); break;
    case SCR_STEAMPORT: steamport_input(a); break;
    case SCR_RECV: recv_input(a); break;
    case SCR_SHARE: share_input(a); break;
    case SCR_WEBQR:
        if (a == A_X) {                     /* turn the companion app off */
            char *argv[] = {"ember-webshare", "off", NULL};
            run_quiet(argv);
            pref_set_int("webshare", 0);
            toast("Companion app turned off");
            G.screen = SCR_SETTINGS;
        }
        if (a == A_BACK || a == A_OK) G.screen = SCR_SETTINGS;
        break;
    case SCR_STATS: stats_input(a); break;
#ifndef EMBER_DESKTOP
    case SCR_STICKCAL: stickcal_input(a); break;
    case SCR_USBDRIVE: usbdrive_input(a); break;
    case SCR_HOTSPOT: hotspot_input(a); break;
    case SCR_NETINFO: netinfo_input(a); break;
    case SCR_PADLINK: padlink_input(a); break;
#else
    case SCR_STICKCAL: case SCR_USBDRIVE: case SCR_HOTSPOT: case SCR_NETINFO: case SCR_PADLINK: G.screen = SCR_SETTINGS; break;
#endif
    case SCR_BATHIST:
        if (a == A_LEFT) bathist_sel = (bathist_sel + NBATHIST - 1) % NBATHIST;
        if (a == A_RIGHT) bathist_sel = (bathist_sel + 1) % NBATHIST;
        if (a == A_BACK || a == A_OK) G.screen = SCR_SETTINGS;
        break;
    case SCR_HOMESET:
        if (a == A_UP) G.homeset_sel = (G.homeset_sel + homeset_rows() - 1) % homeset_rows();
        if (a == A_DOWN) G.homeset_sel = (G.homeset_sel + 1) % homeset_rows();
        if (a == A_PGUP) G.homeset_sel = G.homeset_sel > 8 ? G.homeset_sel - 8 : 0;
        if (a == A_PGDN) G.homeset_sel = G.homeset_sel + 8 < homeset_rows() ? G.homeset_sel + 8 : homeset_rows() - 1;
        if (a == A_OK || a == A_LEFT || a == A_RIGHT) homeset_toggle(G.homeset_sel);
        if (a == A_Y) homeset_all();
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
        if (G.set_cat < 0) {                 /* the list of sections */
            if (a == A_UP) G.cat_sel = (G.cat_sel + NSET_CATS - 1) % NSET_CATS;
            if (a == A_DOWN) G.cat_sel = (G.cat_sel + 1) % NSET_CATS;
            if (a == A_OK || a == A_RIGHT) {
                if (SET_CATS[G.cat_sel].items[0] == SET_SUPPORT) { G.screen = SCR_SUPPORT; break; }
                G.set_cat = G.cat_sel; G.set_pos = G.set_top = 0;
                G.set_sel = SET_CATS[G.set_cat].items[0];
            }
            if (a == A_BACK) G.screen = SCR_HOME;
            break;
        } else {
            int cn = cat_count(G.set_cat);
            if (a == A_UP) G.set_pos = (G.set_pos + cn - 1) % cn;
            if (a == A_DOWN) G.set_pos = (G.set_pos + 1) % cn;
            if (a == A_PGUP) G.set_pos = 0;
            if (a == A_PGDN) G.set_pos = cn - 1;
            G.set_sel = SET_CATS[G.set_cat].items[G.set_pos];
            if (a == A_LEFT || a == A_RIGHT) settings_change(a == A_RIGHT ? 1 : -1);
            if (a == A_OK) settings_select();
            if (a == A_BACK) G.set_cat = -1;
        }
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
        if (a == A_BACK) G.screen = G.wel_active ? SCR_WELCOME : SCR_SETTINGS;
        break;
    case SCR_ABOUT:
        if (a == A_UP) G.about_scroll--;
        if (a == A_DOWN) G.about_scroll++;
        if (a == A_BACK || a == A_OK) G.screen = SCR_SETTINGS;
        break;
    case SCR_SCRAPE: scrape_input(a); break;
    case SCR_COLLS: colls_input(a); break;
    case SCR_PROFILES: prof_input(a); break;
    case SCR_LIGHTS: lights_input(a); break;
    case SCR_DAILY: daily_input(a); break;
    case SCR_KIDPICK: kidpick_input(a); break;
    case SCR_KIDFOR: kidfor_input(a); break;
    case SCR_SHELVES: shelves_input(a); break;
    case SCR_MYSHELF: myshelf_input(a); break;
    case SCR_QMROWS: qmrows_input(a); break;
    case SCR_GET: get_input(a); break;
    case SCR_CHECK: check_input(a); break;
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
        if (G.ra_sel == RA_OFFLINE && (a == A_OK || a == A_LEFT || a == A_RIGHT)) {
            int on = a == A_OK ? !ra_offline_on() : a == A_RIGHT;
            pref_set_int("ember/ra_offline", on);
            toast(on ? "Achievements work without Wi-Fi in games played once with it" : "Achievements need Wi-Fi again");
        }
        if (G.ra_sel == RA_SEND && a == A_OK && ra_waiting() > 0 && G.bg_pid <= 0) {
            char *argv[] = {"ember-raproxy", "sync", NULL};
            cmd_background(argv);
            G.ra_sending = 1;
            toast("Sending what you earned offline...");
        }
        if (a == A_OK && G.ra_sel == RA_USER) kb_open("RetroAchievements username", KB_RA_USER, G.ra_user);
        if (a == A_OK && G.ra_sel == RA_PASS) kb_open("RetroAchievements password", KB_RA_PASS, NULL);
        if (a == A_BACK) G.screen = ch_signin ? SCR_ACHIEVE : SCR_SETTINGS;
        if (a == A_BACK && ch_signin) { ch_signin = 0; ch_open(CH.sys, CH.path); }
        break;
    case SCR_UPDATE: update_input(a); break;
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
        if (a == A_BACK) { G.screen = G.wel_active ? SCR_WELCOME : SCR_SETTINGS; G.wifi_poll_at = 0; }
        break;
    case SCR_KEYBOARD:
        if (a == A_LEFT) G.kb_col = (G.kb_col + kb_cols(G.kb_row) - 1) % kb_cols(G.kb_row);
        if (a == A_RIGHT) G.kb_col = (G.kb_col + 1) % kb_cols(G.kb_row);
        if (a == A_UP) kb_move_row((G.kb_row + 4) % 5);
        if (a == A_DOWN) kb_move_row((G.kb_row + 1) % 5);
        if (a == A_OK) kb_press();
        /* B deletes a letter; with nothing left to delete it leaves, like B on
           every other screen (a TV remote's Back has no SELECT to fall back on) */
        if (a == A_BACK) { if (G.kb_text[0]) kb_backspace(); else { kb_close(); break; } }
        if (a == A_X || a == A_PGUP || a == A_PGDN) G.kb_layer = (G.kb_layer + 1) % 3;
        if (a == A_Y) kb_type(" ");
        if (a == A_CANCEL) kb_close();
        break;
    case SCR_POWER:
        if (a == A_UP) G.power_sel = (G.power_sel + NPOWER - 1) % NPOWER;
        if (a == A_DOWN) G.power_sel = (G.power_sel + 1) % NPOWER;
        if (a == A_BACK || a == A_MENU) G.screen = before_power;
        if (a == A_OK) {
            G.screen = before_power;
            if (G.power_sel > 0) power_action(G.power_sel);
        }
        break;
    }
}

static void draw_letter(void) {
    if ((G.screen != SCR_GAMES && G.screen != SCR_MUSIC) || !letter_shown || SDL_GetTicks() >= letter_until) return;
    char t[2] = {letter_shown, 0};
    int w = 120, x = (SCREEN_W - w) / 2, y = (SCREEN_H - w) / 2;
    fill_round(x, y, w, w, 22, C_ACCENT);
    TTF_Font *f = G.f_big ? G.f_big : G.f_med;
    draw_text(f, t, SCREEN_W / 2, y + (w - TTF_FontHeight(f)) / 2, C_DARK, 1, w);
}

static double up_s(void) {            /* seconds since the kernel started */
    double t = 0;
    FILE *f = fopen("/proc/uptime", "r");
    if (f) { if (fscanf(f, "%lf", &t) != 1) t = 0; fclose(f); }
    return t;
}

/* when each part of the start-up was done, for one line in the log */
static char start_marks[160];
static void start_mark(const char *what) {
    size_t l = strlen(start_marks);
    if (!DESKTOP) snprintf(start_marks + l, sizeof start_marks - l, " %s %.2f", what, up_s());
}

static void render(void) {
    nhot = 0;
    pic_now++;
    Uint64 t_draw = SDL_GetPerformanceCounter();
    glass_over = 0;
    SDL_SetRenderDrawColor(G.ren, C_BG.r, C_BG.g, C_BG.b, 255);
    SDL_RenderClear(G.ren);
    draw_wallpaper();
    enum Screen base = G.screen == SCR_POWER ? SCR_HOME : G.screen == SCR_GMENU ? G.gm_ret : G.screen;
    if (base == SCR_SAVER) { draw_saver(); draw_lowbat(); draw_toast(); goto shot; }
    if (base != SCR_GAMES && !(base == SCR_MUSIC && md_videos) && pv.pid > 0) { preview_stop(); pv.path[0] = 0; }   /* (not the video player's, media.h) */
    if (base == SCR_SWITCH) { draw_switch(); base = SCR_SWITCH; }
    if (base == SCR_QMENU) draw_qmenu();
    switch (base) {
    case SCR_HOME: draw_home(); break;
    case SCR_GAMES: {
        char t[96];
        const char *tn = G.list_kind == T_SYS ? lib_title(G.systems[G.cur_sys].name)
                       : G.list_kind == T_GENRE ? G.cur_genre : G.list_kind == T_COLL ? G.cur_coll : G.list_kind == T_KIDS ? "Games" : G.list_kind == T_MINE ? "My shelf" : HOME_NAME[home_idx(G.list_kind)];
        if (G.list_kind == T_SEARCH)
            snprintf(t, sizeof t, "\"%s\"%s%s  (%d)", G.search_query, G.search_sys >= 0 ? "  \xC2\xB7  " : "",
                     G.search_sys >= 0 ? G.systems[G.search_sys].name : "", G.nroms);
        else snprintf(t, sizeof t, "%s  (%d)", tn, G.nroms);
        if (game_view() != VIEW_LIST && G.nroms) {
            draw_header(t);
            draw_games_view();
            draw_footer(kid_on() ? "A  play     B  back" : "A  play     X  options & view     Y  favorite     B  back     R2  search");
            break;
        }
        SDL_Texture *art = G.nroms ? art_for(G.systems[G.roms[G.game_sel].sys].id, G.roms[G.game_sel].path) : NULL;
        SDL_Texture *vid = G.nroms ? preview_for(G.roms[G.game_sel].sys, G.roms[G.game_sel].path) : NULL;
        list_w = art || vid ? SCREEN_W - 290 : SCREEN_W;
        draw_list(t, G.nroms, G.game_sel, &G.game_top, rom_label);
        list_w = SCREEN_W;
        if (art || vid) {
            int px = SCREEN_W - 284;            /* the picture panel, on the right */
            fill_round(px, 56, 272, 380, 14, C_PANEL);
            if (vid) {
                /* video on top, box art (smaller) underneath */
                SDL_Rect r = {px + 10, 66, PV_W, PV_H};
                preview_draw(vid, &r);
                if (art) draw_art(art, px + 10, 66 + PV_H + 8, 252, 360 - PV_H - 8);
            } else draw_art(art, px + 10, 66, 252, 360);
        }
        if (!G.nroms && G.list_kind == T_MOST) draw_text(G.f_small, "Play a game for a minute or more and it shows up here", SCREEN_W / 2, 240, C_DIM, 1, SCREEN_W - 40);
        if (!G.nroms && G.list_kind == T_FAV) draw_text(G.f_small, "Press Y on any game to add it here", SCREEN_W / 2, 240, C_DIM, 1, 0);
        if (!G.nroms && G.list_kind == T_SEARCH) draw_text(G.f_small, "No games found. Press R2 to search again.", SCREEN_W / 2, 240, C_DIM, 1, 0);
        if (!G.nroms && (G.list_kind == T_MULTI || G.list_kind == T_PARTY))
            draw_text(G.f_small, "Settings > Box art & players finds out which games are multiplayer", SCREEN_W / 2, 240, C_DIM, 1, SCREEN_W - 40);
        draw_footer(G.nroms && lib_is_folder(&G.roms[G.game_sel]) ? "A  open     B  back" : kid_on() ? "A  play     B  back" : "A  play     X  options     Y  favorite     B  back     R2  search");
        break;
    }
    case SCR_JOIN: draw_join(); break;
    case SCR_HOMESET: draw_homeset(); break;
    case SCR_BATHIST: draw_bathist(); break;
    case SCR_STATS: draw_stats(); break;
#ifndef EMBER_DESKTOP
    case SCR_STICKCAL: draw_stickcal(); break;
    case SCR_USBDRIVE: draw_usbdrive(); break;
    case SCR_HOTSPOT: draw_hotspot(); break;
    case SCR_NETINFO: draw_netinfo(); break;
    case SCR_PADLINK: draw_padlink(); break;
#endif
    case SCR_WEBQR: draw_webqr(); break;
    case SCR_SHARE: draw_share(); break;
    case SCR_PADS: draw_pads(); break;
    case SCR_NEARBY: draw_nearby(); break;
    case SCR_SEND: draw_send(); break;
    case SCR_STEAMPORT: draw_steamport(); break;
    case SCR_RECV: draw_recv(); break;
    case SCR_STREAM: draw_stream(); break;
    case SCR_MUSIC: draw_music(); break;
    case SCR_CLOCK: draw_clock(); break;
    case SCR_CALENDAR: draw_calendar(); break;
    case SCR_PHOTOS: draw_photos(); break;
#ifdef EMBER_DESKTOP
    case SCR_EMUS: draw_emus(); break;
#endif
    case SCR_SUPPORT: draw_support(); break;
    case SCR_INFO: draw_info(); break;
    case SCR_ACHIEVE: draw_achieve(); break;
    case SCR_CONTROLS: draw_controls(); break;
    case SCR_BT: draw_bt(); break;
    case SCR_ABOUT: draw_about(); break;
    case SCR_CHEEVOS: draw_cheevos(); break;
    case SCR_SCRAPE: draw_scrape(); break;
    case SCR_COLLS: draw_colls(); break;
    case SCR_PROFILES: draw_profiles(); break;
    case SCR_LIGHTS: draw_lights(); break;
    case SCR_DAILY: draw_daily(); break;
    case SCR_KIDPICK: draw_kidpick(); break;
    case SCR_KIDFOR: draw_kidfor(); break;
    case SCR_SHELVES: draw_shelves(); break;
    case SCR_MYSHELF: draw_myshelf(); break;
    case SCR_QMROWS: draw_qmrows(); break;
    case SCR_GET: draw_get(); break;
    case SCR_CHECK: draw_check(); break;
    case SCR_UPDATE: draw_update(); break;
    case SCR_RECENT: {
        static int top = 0;
        SDL_Texture *art = G.nrecent ? art_for(G.recent[G.recent_sel].sys, G.recent[G.recent_sel].path) : NULL;
        list_w = art ? SCREEN_W - 290 : SCREEN_W;
        draw_list("Recent", G.nrecent, G.recent_sel, &top, recent_label);
        list_w = SCREEN_W;
        if (art) {
            fill_round(SCREEN_W - 284, 56, 272, 380, 14, C_PANEL);
            draw_art(art, SCREEN_W - 274, 66, 252, 360);
        }
        draw_footer("A  play     X  options     Y  favorite     B  back");
        break;
    }
    case SCR_SETTINGS: draw_settings(); break;
    case SCR_INTRO: draw_intro(); break;
    case SCR_WELCOME: draw_welcome(); break;
    case SCR_GENRES:
        draw_list("Genres", G.ngenres, G.genre_sel, &G.genre_top, genre_label);
        if (!G.ngenres) draw_text(G.f_small, "Settings > Box art & players finds out each game's genre", SCREEN_W / 2, 240, C_DIM, 1, SCREEN_W - 40);
        draw_footer("A  open     L/R  page     B  back");
        break;
    case SCR_WIFI: draw_wifi(); break;
    case SCR_KEYBOARD: draw_keyboard(); break;
    default: break;
    }
    if (G.screen == SCR_POWER) draw_power();
    if (G.screen == SCR_GMENU) draw_gmenu();
    /* a quick fade when the screen changes (not for menus drawn over it) */
    {
        static enum Screen last = SCR_HOME;
        static Uint32 t0;
        enum Screen cur = G.screen;
        if (cur != last) {
            int overlay = cur == SCR_GMENU || cur == SCR_POWER || last == SCR_GMENU || last == SCR_POWER ||
                          cur == SCR_KEYBOARD || last == SCR_KEYBOARD || last == SCR_INTRO || last == SCR_SAVER;
            if (!overlay) t0 = SDL_GetTicks();
            last = cur;
        }
        Uint32 age = SDL_GetTicks() - t0;
        if (t0 && age < 150) {
            SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
            fill(0, 46, SCREEN_W, SCREEN_H - 46, (Col){C_BG.r, C_BG.g, C_BG.b, (Uint8)((150 - age) * 170 / 150)});
            SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
        }
    }
    draw_osd();
    draw_letter();
    draw_opts();
    draw_ring();
    draw_tip();
    draw_chg();
    draw_lowbat();
    draw_toast();
shot:
    night_tint();
    if (G.shot && !G.shot_done && SDL_GetTicks() >= (Uint32)atoi(env_or("EMBER_SHOT_DELAY", "0"))) {
        int ow = SCREEN_W, oh = SCREEN_H;
        SDL_GetRendererOutputSize(G.ren, &ow, &oh);
        SDL_Surface *ss = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(G.ren, NULL, SDL_PIXELFORMAT_ARGB8888, ss->pixels, ss->pitch);
        SDL_SaveBMP(ss, G.shot);
        SDL_FreeSurface(ss);
        G.shot_done = 1;
    }
    if (G.shot_req[0]) {
        /* screenshot on request (website, media kit): the frame as shown, as PNG */
        int ow = SCREEN_W, oh = SCREEN_H;
        SDL_GetRendererOutputSize(G.ren, &ow, &oh);
        SDL_Surface *ss = SDL_CreateRGBSurfaceWithFormat(0, ow, oh, 32, SDL_PIXELFORMAT_ARGB8888);
        if (ss) {
            SDL_RenderReadPixels(G.ren, NULL, SDL_PIXELFORMAT_ARGB8888, ss->pixels, ss->pitch);
            IMG_SavePNG(ss, G.shot_req);
            SDL_FreeSurface(ss);
        }
        G.shot_req[0] = 0;
    }
    draw_ms = (SDL_GetPerformanceCounter() - t_draw) * 1000.0 / SDL_GetPerformanceFrequency();
    /* slow frames go in the log (at most one line every 2 s), so lag shows
       up in the diagnostics with the screen it happened on */
    static Uint32 slow_logged;
    if (draw_ms > 34 && SDL_GetTicks() - slow_logged > 2000) {
        slow_logged = SDL_GetTicks();
        fprintf(stderr, "ember: slow frame %.0f ms (screen %d, view %d, held %d)\n", draw_ms, G.screen, game_view(), G.held);
    }
    ren_present();
    /* how long the start took, in the log (seconds since the kernel started;
       ember-rc logs the scripts before it) */
    static int first = 0;
    if (!DESKTOP && first < 2 && (first == 0 || G.screen != SCR_INTRO)) {
        fprintf(stderr, "ember: %s at %.2f s\n", first ? "menu" : "first frame", up_s());
        if (first) fprintf(stderr, "ember: ready, in s:%s\n", start_marks);
        first++;
    }
}

/* /run/ember-shot holds a file name: the next frame is saved there (then the
   request file is removed). For screenshots of the launcher itself. */
static void shot_check(void) {
    FILE *f = fopen(RP("/run/ember-shot"), "r");
    if (!f) return;
    char p[256] = "";
    if (!fgets(p, sizeof p, f)) p[0] = 0;
    fclose(f);
    unlink(RP("/run/ember-shot"));
    p[strcspn(p, "\r\n")] = 0;
    if (p[0]) snprintf(G.shot_req, sizeof G.shot_req, "%s", p);
}

/* ---------- main ---------- */
static void find_font(void) {
    const char *candidates[] = {
        getenv("EMBER_FONT"),
#ifdef EMBER_DESKTOP
        dk_share("fonts/DejaVuSans-Bold.ttf"),       /* the console's font */
#endif
        "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/noto/NotoSans-Bold.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Bold.ttf",
        "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf",
    };
    for (size_t i = 0; i < sizeof candidates / sizeof *candidates; i++)
        if (candidates[i] && file_exists(candidates[i])) {
            snprintf(G.font_path, sizeof G.font_path, "%s", candidates[i]);
            return;
        }
#ifdef EMBER_DESKTOP
    /* whatever the computer uses */
    char *fc[] = {"fc-match", "-f", "%{file}", "sans:bold", NULL}, out[PATH_LEN];
    if (cmd_capture(fc, out, sizeof out) == 0 && file_exists(out)) snprintf(G.font_path, sizeof G.font_path, "%s", out);
#endif
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    memset(&G, 0, sizeof G);
    if (!DESKTOP) fprintf(stderr, "ember: started at %.2f s\n", up_s());
#ifndef EMBER_DESKTOP
    /* the power button while music plays (ember-hwd), first of all: a signal
       with no handler would end the launcher. A flag left by an earlier run
       goes now. */
    signal(SIGUSR2, mu_on_usr2);
    unlink(env_or("EMBER_MUSIC_FLAG", "/run/ember-music-on"));
#endif
#ifdef EMBER_DESKTOP
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "--version")) {
            printf("Ember " EMBER_VERSION "\nusage: ember [--fullscreen | --window] [--roms FOLDER]\n");
            return 0;
        }
    dk_init(argc, argv);
    setenv("EMBER_ROMS", dk_roms_dir, 1);
    setenv("EMBER_ICONS", dk_share("icons"), 0);
    setenv("EMBER_RA_CONFIG", dk_intern(dk_data_dir, "retroarch/config"), 1);
#endif
    snprintf(G.roms_dir, sizeof G.roms_dir, "%s", env_or("EMBER_ROMS", "/roms"));
    snprintf(G.data_dir, sizeof G.data_dir, "%s", env_or("EMBER_DATA", "/userdata"));
    snprintf(G.systems_cfg, sizeof G.systems_cfg, "%s", env_or("EMBER_SYSTEMS", "/etc/ember/systems.cfg"));
    snprintf(G.run_cmd, sizeof G.run_cmd, "%s", env_or("EMBER_RUN", "ember-run"));
    snprintf(G.wifi_cmd, sizeof G.wifi_cmd, "%s", env_or("EMBER_WIFI", "ember-wifi"));
    snprintf(G.bt_cmd, sizeof G.bt_cmd, "%s", env_or("EMBER_BT", "ember-bt"));
    snprintf(G.roots[0], sizeof G.roots[0], "%s", env_or("EMBER_SD2", "/sd2"));
    G.nroots = DESKTOP ? 0 : 1;
#ifdef EMBER_DESKTOP
    dk_find_libraries();
    for (int i = 0; i < dk_nlibs && G.nroots < 4; i++) snprintf(G.roots[G.nroots++], PATH_LEN, "%s", dk_libs[i].roms);
#endif
    snprintf(G.art_dir, sizeof G.art_dir, "%s/boxart", G.data_dir);
    snprintf(G.icon_dir, sizeof G.icon_dir, "%s", env_or("EMBER_ICONS", SHARE("icons")));
    {
        char d[PATH_LEN];
        snprintf(d, sizeof d, "%s/.config/retroarch/config", env_or("HOME", "/roms/.ember"));
        snprintf(G.ra_config_dir, sizeof G.ra_config_dir, "%s", env_or("EMBER_RA_CONFIG", d));
    }
    G.vol_pending = -1;
    G.windowed = getenv("EMBER_WINDOWED") != NULL;
    find_font();
    if (DESKTOP) {
        G.windowed = !pref_int("ember/fullscreen", 0);
        for (int i = 1; i < argc; i++) {
            if (!strcmp(argv[i], "--fullscreen")) G.windowed = 0;
            if (!strcmp(argv[i], "--window")) G.windowed = 1;
        }
#ifdef EMBER_DESKTOP
        if (dk_game_mode()) G.windowed = 0;           /* Steam's Game Mode: always the whole screen */
#endif
        SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");
        SDL_SetHint(SDL_HINT_APP_NAME, "Ember");
        setenv("EG_FONT", G.font_path, 0);           /* for our games */
    }
#ifdef __ANDROID__
    G.windowed = 0;                                  /* the whole screen, always */
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");     /* back is B, not "close Ember" */
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");   /* android.h turns touches into clicks and swipes */
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
#endif
    if (!G.font_path[0]) { fprintf(stderr, "ember: no font found, set EMBER_FONT\n"); return 1; }

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    if (SDL_Init(SDL_INIT_EVENTS | SDL_INIT_TIMER | (DESKTOP ? SDL_INIT_GAMECONTROLLER : 0)) != 0 || TTF_Init() != 0) {
        fprintf(stderr, "ember: init: %s\n", SDL_GetError());
        return 1;
    }
    snprintf(G.base_font, sizeof G.base_font, "%s", G.font_path);
    snprintf(G.theme_dir, sizeof G.theme_dir, "%s", env_or("EMBER_THEMES", SHARE("themes")));
    G.f_big = open_font(72);
    G.f_med = open_font(22);
    G.f_small = open_font(16);
    if (!G.f_big || !G.f_med || !G.f_small) return 1;

    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    themes_load();
    G.volume = volume_read();
    brightness_load();
    load_systems();
#ifdef EMBER_DESKTOP
    dk_emus_load();
    dk_make_rom_dirs();
#endif
    home_flags_load();
    prof_load();                          /* who's playing: whose favourites, recent games, saves */
    gopt_load();
    bezel_shot();                         /* dev aid: EMBER_BEZEL_SHOT (exits) */
    coll_load();
    players_check();
    media_check(1);
    start_mark("settings");
    scan_begin();                         /* the games, on the cards (scan_wait below) */
    tz_load();
    ra_load();
    wifi_status_async();                   /* answers arrive while the start-up animation plays */
    bt_status_async();
    theme_load_saved();
    theme_random_start();                 /* Settings > Display > Theme at start-up */
    confirm_b = pref_int("ember/confirm_b", 0) == 1;
    {
        char lc[8];
        pref_str("ember/language", lc, sizeof lc);
        for (int i = 0; i < NLANGS; i++) if (!strcmp(lc, LANGS[i][0])) lang_load(i);
    }
    start_mark("theme");
    if (video_up() != 0) return 1;
    start_mark("screen");
    bootlogo_write();
    unlink(RP("/run/ember-pad-separate"));
    unlink(RP("/run/ember-pads-join"));
    open_pads();
    /* start-up animation and chime (not for the dev screenshot mode) */
    if (!getenv("EMBER_SHOT") && !getenv("EMBER_NO_INTRO")) {
        G.screen = SCR_INTRO;
        G.intro_t0 = SDL_GetTicks();
        if (pref_int("ember/startup_sound", 1)) play_sound("boot");
    }

    G.running = 1;
    /* dev aid: EMBER_SHOT=file.bmp renders a few frames, saves one and exits;
       EMBER_KEYS="RRA" replays actions first (U D L R A B M) */
    G.shot = getenv("EMBER_SHOT");
#ifndef EMBER_DESKTOP
    usbdrive_boot();                      /* the card is on a computer: only that screen */
    padlink_boot();                       /* it is a computer's controller: only that screen */
#endif
    /* the animation plays while the games are counted */
    while (scan_t && !SDL_AtomicGet(&scan_done) && G.screen == SCR_INTRO) { render(); SDL_Delay(1); }
    scan_wait();
    start_mark("games");
    load_recent();
    players_refresh(0);
    if (getenv("EMBER_WIZARD")) welcome_open(SCR_HOME);    /* dev aid: the setup wizard, for screenshots */
    if (getenv("EMBER_STARTUP")) intro_end();               /* dev aid: what follows the start-up animation */
    srand((unsigned)time(NULL));
    if (getenv("EMBER_TOAST")) toast(getenv("EMBER_TOAST"));     /* dev aid */
    G.last_input = SDL_GetTicks();
    G.set_cat = -1;                       /* Settings opens on its list of sections */
    for (const char *k = env_or("EMBER_KEYS", ""); *k; k++) {
        const char *m = "UDLRABMXYlrSFO";
        enum Action map[] = {A_UP, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK, A_MENU, A_X, A_Y, A_PGUP, A_PGDN, A_CANCEL, A_SEARCH, A_OPTS};
        const char *f = strchr(m, *k);
        if (f) handle(map[f - m]);
    }

    cloud_auto();                          /* saves made on other devices (if on) */
    Uint32 last_scan = SDL_GetTicks();
    while (G.running) {
        navsnd_idle();
        tz_poll();
        update_auto();                     /* once a day: is there a new Ember OS? */
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) G.running = 0;
#ifdef __ANDROID__
            if (an_event(&e)) continue;
#endif
            if (e.type == SDL_TEXTINPUT && G.screen == SCR_KEYBOARD) { kb_type(e.text.text); continue; }
            if (e.type == SDL_KEYDOWN && G.screen == SCR_KEYBOARD) {
                SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_RETURN) { kb_done(); continue; }
                if (k == SDLK_ESCAPE) { kb_close(); continue; }
                if (k == SDLK_BACKSPACE) { kb_backspace(); continue; }
                if (k != SDLK_UP && k != SDLK_DOWN && k != SDLK_LEFT && k != SDLK_RIGHT && k != SDLK_TAB) continue;
            }
#ifdef EMBER_DESKTOP
            if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED || e.window.event == SDL_WINDOWEVENT_RESIZED)) desktop_layout();
            if (e.type == SDL_KEYDOWN) {
                SDL_Keycode k = e.key.keysym.sym;
                dk_kind = 5;
                if (k == SDLK_F11 || (k == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT))) {
                    if (!e.key.repeat) fullscreen_set(G.windowed);
                    continue;
                }
                if (e.key.keysym.mod & (KMOD_ALT | KMOD_CTRL | KMOD_GUI)) continue;
            }
            {
                enum Action pa = dk_pad_event(&e);
                if (confirm_b && (pa == A_OK || pa == A_BACK)) pa = pa == A_OK ? A_BACK : A_OK;
                if (is_dir(pa)) hold(pa);
                handle(pa);
            }
#endif
            if (e.type == SDL_KEYDOWN) handle(key_action(e.key.keysym.sym));
            /* a mouse, as on a computer: pointing selects, left click opens,
               right click is the menu (a game's options in a list of games),
               the wheel scrolls, the side buttons go back and forward */
            if (e.type == SDL_MOUSEWHEEL && e.wheel.y) handle(e.wheel.y > 0 ? A_UP : A_DOWN);
            if (e.type == SDL_MOUSEWHEEL && e.wheel.x) handle(e.wheel.x > 0 ? A_RIGHT : A_LEFT);
            if (e.type == SDL_MOUSEMOTION && !G.windowed) {
                if (!mouse_seen) SDL_ShowCursor(SDL_ENABLE);
                mouse_seen = SDL_GetTicks();
                Hot *h = hot_at(e.motion.x, e.motion.y);
                if (h && h->hover && h->steps) hot_go(h);
            }
            if (e.type == SDL_MOUSEBUTTONDOWN && G.screen != SCR_KEYBOARD && !G.windowed) {   /* a click into a window only brings it forward */
                if (!mouse_seen) SDL_ShowCursor(SDL_ENABLE);
                mouse_seen = SDL_GetTicks();
                Uint8 b = e.button.button;
                if (b == SDL_BUTTON_LEFT) {
                    Hot *h = hot_at(e.button.x, e.button.y);
                    /* pointed-at items (lists) open at once; others (the
                       home row, days, tabs) are chosen by the first click and
                       opened by the next; tabs only switch */
                    if (h) { int was = h->steps; hot_go(h); if (h->hover == 1 || (h->hover == 0 && !was)) handle(A_OK); }
                    else if (!nhot) handle(A_OK);        /* a screen without items (a photo, the frame) */
                } else if (b == SDL_BUTTON_RIGHT) {
                    Hot *h = hot_at(e.button.x, e.button.y);
                    if (h) hot_go(h);
                    handle(G.screen == SCR_GAMES || G.screen == SCR_RECENT ? A_X : A_MENU);
                } else if (b == SDL_BUTTON_MIDDLE) handle(A_MENU);
                else if (b == SDL_BUTTON_X1) handle(A_BACK);
                else if (b == SDL_BUTTON_X2) handle(A_OK);
            }
        }
        handle(poll_pads());
#ifdef __ANDROID__
        an_tick();
#endif
        remote_poll();
        reap_background();
        report_reap();
        volume_reap();
        bt_reap();
        scrape_reap();
        ch_reap();
        chk_reap();
        pm_reap();
        eport_reap();
        eauto_tick();
        music_power_poll();
        eupd_tick();
        eart_tick();
        media_warm_tick();
        get_reap();
        steamport_reap();
        players_reap();
        lobby_reap();
        wifi_poll();
        wifi_status_tick();
        bt_poll();
        bt_status_tick();
        update_poll();
        osd_poll();
        {
            static Uint32 next_clk;
            if (SDL_GetTicks() >= next_clk) {
                clk_check(0);
                cal_tick();
                photos_tick();
                frame_night_check((G.screen == SCR_CALENDAR && cal_display) || (G.screen == SCR_PHOTOS && ph_frame));
                next_clk = SDL_GetTicks() + 500;
            }
        }
        {
            static Uint32 next_media;
            if (SDL_GetTicks() >= next_media) { pref_cache_clear(); media_check(0); settings_check(); bt_audio_check(); themes_check(); chg_check(); lowbat_poll(); hdmi_check(); music_tick(); resume_check(); saver_check(); idle_sleep_check(); shot_check(); update_notice(); players_check(); cloud_tick(); lights_tick(); next_media = SDL_GetTicks() + 1000; }
        }
        /* pick up hot-plugged USB pads now and then */
        if (SDL_GetTicks() - last_scan > 5000) { open_pads(); last_scan = SDL_GetTicks(); }
        if (G.screen == SCR_PHOTOS) ph_frame_tick();
        pads_tick();
        near_poll();
        snd_tick();
        if (qm_boot_due) { qm_boot_due = 0; if (G.screen == SCR_HOME) qm_boot_resume(); }   /* Settings > On start-up */
        if (G.running && G.ren) { render(); detail_check(); }
        if (*env_or("EMBER_FPS", "")) {                  /* dev aid: frames drawn per second */
            static Uint32 t0, frames;
            frames++;
            if (!t0) t0 = SDL_GetTicks();
            if (SDL_GetTicks() - t0 >= 2000) {
                int ow = 0, oh = 0;
                if (G.ren) SDL_GetRendererOutputSize(G.ren, &ow, &oh);
                fprintf(stderr, "ember: %dx%d detail %.2f: %.0f frames/s\n", ow, oh, ui_scale, frames * 1000.0 / (SDL_GetTicks() - t0));
                t0 = SDL_GetTicks(); frames = 0;
            }
        }
        if (G.shot && G.shot_done) G.running = 0;
        if (!G.ren) SDL_Delay(16);
        /* nothing moving: a few frames a second are enough (battery, heat);
           videos, the screensaver, the photo frame and anything right after a
           button keep the full rate */
        else if (!DESKTOP && SDL_GetTicks() - G.last_input > 3000 && pv.pid <= 0 && G.screen != SCR_SAVER &&
                 !(G.screen == SCR_PHOTOS && ph_frame) && !ring_kind && !pic_busy() && SDL_GetTicks() > G.toast_until && SDL_GetTicks() > G.osd_until)
        {
            /* waits up to 90 ms, but a button wakes it at once */
#ifdef _WIN32
            SDL_Delay(90);      /* (the handheld only: !DESKTOP) */
#else
            struct pollfd pf[16];
            int np = 0;
            for (int i = 0; i < G.npads && np < 16; i++) pf[np++] = (struct pollfd){G.pads[i], POLLIN, 0};
            if (np) poll(pf, (nfds_t)np, 90); else SDL_Delay(90);
#endif
        }
    }

    close_pads();
    video_down();
    pic_stop();
    if (mwarm.t) SDL_WaitThread(mwarm.t, NULL);
    TTF_CloseFont(G.f_big);
    TTF_CloseFont(G.f_med);
    TTF_CloseFont(G.f_small);
    TTF_Quit();
    SDL_Quit();
    free(G.roms);
    IMG_Quit();
    return 0;
}
