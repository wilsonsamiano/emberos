/*
 * The desktop side of the Ember launcher (built with -DEMBER_DESKTOP): folders,
 * finding RetroArch and its cores, and starting games. The console build
 * doesn't include this file. Nothing here may change the computer itself: no
 * shutdown, no network or sound settings.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_VERSION
#define EMBER_VERSION "development"
#endif

/* from main.c, further down */
static void read_line(const char *path, char *out, size_t n);
static int write_int_file(const char *path, int v);
static int ext_is(const char *path, const char *ext);
static int cmd_capture(char *const argv[], char *out, size_t n);
static void cmd_background(char *const argv[]);
static void toast(const char *msg);
static void draw_header(const char *title);
static void draw_footer(const char *hint);
static int draw_text(TTF_Font *font, const char *s, int x, int y, Col c, int align, int maxw);
static void fill_round(int x, int y, int w, int h, int rad, Col c);

static char dk_share_dir[PATH_LEN];      /* icons, languages, themes, sounds, systems.cfg */
static char dk_lib_dir[PATH_LEN];        /* the RetroArch and cores that come with Ember; may not exist */
static char dk_run_dir[PATH_LEN];        /* status files, gone after logging out */
static char dk_data_dir[PATH_LEN], dk_roms_dir[PATH_LEN];

static void dk_mkdirs(const char *dir) { pf_mkdirs(dir); }

/* the console's fixed paths, moved: kept for good, as callers hold on to them */
static const char *dk_intern(const char *dir, const char *name) {
    static struct { const char *dir, *name; char *full; } tab[128];
    static int n;
    for (int i = 0; i < n; i++) if (tab[i].dir == dir && !strcmp(tab[i].name, name)) return tab[i].full;
    size_t len = strlen(dir) + strlen(name) + 2;
    char *full = malloc(len);
    if (!full) abort();
    snprintf(full, len, "%s/%s", dir, name);
    if (n < 128) { tab[n].dir = dir; tab[n].name = strdup(name); tab[n].full = full; n++; }
    return full;
}
/* "/run/ember-x" and "/tmp/ember-x" -> the user's own folder */
static const char *dk_rp(const char *p) {
    const char *b = strrchr(p, '/');
    return dk_intern(dk_run_dir, b ? b + 1 : p);
}
static const char *dk_share(const char *sub) { return dk_intern(dk_share_dir, sub); }
#ifdef __ANDROID__
#include "android.h"             /* the Android app: games in other apps, touch */
#endif

#ifdef _WIN32
#define CORE_EXT ".dll"
#elif defined(__APPLE__)
#define CORE_EXT ".dylib"
#else
#define CORE_EXT ".so"
#endif

static const char *dk_detect_card(void) {
    static char found[PATH_LEN];
    const char *user = env_or("USER", "");
    char path[PATH_LEN];

#ifdef __APPLE__
    /* a card's games partition, named ROMS, mounts here */
    (void)found; (void)user; (void)path;
    if (file_exists("/Volumes/ROMS")) return "/Volumes/ROMS";
#elif defined(_WIN32)
    (void)user;
    for (char d = 'D'; d <= 'Z'; d++) {
        snprintf(path, sizeof path, "%c:/saves", d);
        if (file_exists(path)) { snprintf(found, sizeof found, "%c:/", d); return found; }
    }
#elif defined(__ANDROID__)
    if (file_exists("/storage/ROMS")) return "/storage/ROMS";
    (void)found; (void)user; (void)path;
#else
    const char *prefixes[] = {"/run/media", "/media", "/mnt", NULL};
    for (int p = 0; prefixes[p]; p++) {
        if (user[0]) {
            snprintf(path, sizeof path, "%s/%s/ROMS", prefixes[p], user);
            if (file_exists(path)) { snprintf(found, sizeof found, "%s", path); return found; }
        }
        snprintf(path, sizeof path, "%s/ROMS", prefixes[p]);
        if (file_exists(path)) { snprintf(found, sizeof found, "%s", path); return found; }
    }
#endif
    return NULL;
}

static int dk_game_mode(void);
#include "libraries.h"
#include "steam.h"
static int dk_in_path(const char *prog, char *out, size_t n);
#include "heroic.h"
static void dk_systems_merge(void);
static void dk_init(int argc, char **argv) {
    const char *home = env_or("HOME", env_or("USERPROFILE", "/tmp")), *x;
    char p[PATH_LEN * 2];
    /* next to the program (bin/ember, share/ember), macOS bundle Resources, else the system's */
    char *base = SDL_GetBasePath();
    char p_res[PATH_LEN * 2];
    snprintf(p, sizeof p, "%s../share/ember", base ? base : "./");
    snprintf(p_res, sizeof p_res, "%s../Resources/share/ember", base ? base : "./");
    const char *tries[] = {getenv("EMBER_SHARE"), p, p_res, "/usr/local/share/ember", "/usr/share/ember"};
    for (int i = 0; i < 5 && !dk_share_dir[0]; i++) {
        char c[PATH_LEN * 2 + 16];
        if (!tries[i]) continue;
        snprintf(c, sizeof c, "%s/systems.cfg", tries[i]);
        if (file_exists(c) && !pf_realpath(tries[i], dk_share_dir, sizeof dk_share_dir)) dk_share_dir[0] = 0;
    }
    if (!dk_share_dir[0]) snprintf(dk_share_dir, sizeof dk_share_dir, "/usr/share/ember");
    {
        char l[PATH_LEN * 2];
        snprintf(l, sizeof l, "%s", env_or("EMBER_LIB", ""));
        if (!l[0]) {
            snprintf(l, sizeof l, "%s../Frameworks/ember", base ? base : "./");
            /* Ember.app: Contents/Resources/lib/ember (tools/macos-package.sh) */
            if (!file_exists(l)) snprintf(l, sizeof l, "%s../Resources/lib/ember", base ? base : "./");
            if (!file_exists(l)) snprintf(l, sizeof l, "%s../lib/ember", base ? base : "./");
        }
        if (!pf_realpath(l, dk_lib_dir, sizeof dk_lib_dir)) snprintf(dk_lib_dir, sizeof dk_lib_dir, "/usr/lib/ember");
    }
    SDL_free(base);

#ifdef __ANDROID__
    const char *internal = SDL_AndroidGetInternalStoragePath();
    const char *external = SDL_AndroidGetExternalStoragePath();
    if (getenv("EMBER_DATA")) snprintf(dk_data_dir, sizeof dk_data_dir, "%s", getenv("EMBER_DATA"));
    else snprintf(dk_data_dir, sizeof dk_data_dir, "%s", internal ? internal : "/data/data/org.emberos.launcher/files");
    snprintf(dk_run_dir, sizeof dk_run_dir, "%s/run", dk_data_dir);
    (void)home; (void)x;
#elif defined(_WIN32)
    (void)x;
    const char *appdata = getenv("APPDATA");
    if (getenv("EMBER_DATA")) snprintf(dk_data_dir, sizeof dk_data_dir, "%s", getenv("EMBER_DATA"));
    else if (appdata && *appdata) snprintf(dk_data_dir, sizeof dk_data_dir, "%s/Ember", appdata);
    else snprintf(dk_data_dir, sizeof dk_data_dir, "%s/.ember", home);
    snprintf(dk_run_dir, sizeof dk_run_dir, "%s/run", dk_data_dir);
#elif defined(__APPLE__)
    (void)x;
    if (getenv("EMBER_DATA")) snprintf(dk_data_dir, sizeof dk_data_dir, "%s", getenv("EMBER_DATA"));
    else snprintf(dk_data_dir, sizeof dk_data_dir, "%s/Library/Application Support/Ember", home);
    snprintf(dk_run_dir, sizeof dk_run_dir, "%s/run", dk_data_dir);
#else
    x = getenv("XDG_DATA_HOME");
    if (getenv("EMBER_DATA")) snprintf(dk_data_dir, sizeof dk_data_dir, "%s", getenv("EMBER_DATA"));
    else if (x && *x) snprintf(dk_data_dir, sizeof dk_data_dir, "%s/ember", x);
    else snprintf(dk_data_dir, sizeof dk_data_dir, "%s/.local/share/ember", home);

    x = getenv("XDG_RUNTIME_DIR");
    if (x && *x) snprintf(dk_run_dir, sizeof dk_run_dir, "%s/ember", x);
    else snprintf(dk_run_dir, sizeof dk_run_dir, "%s/run", dk_data_dir);
#endif
    snprintf(p, sizeof p, "%s/ember", dk_data_dir);
    dk_mkdirs(p);
    dk_mkdirs(dk_run_dir);

    /* where the games are: --roms DIR is remembered, or auto-detected microSD */
    char conf[PATH_LEN + 32], line[PATH_LEN] = "";
    snprintf(conf, sizeof conf, "%s/ember/roms_dir", dk_data_dir);
    FILE *f = fopen(conf, "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); line[strcspn(line, "\r\n")] = 0; }
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--roms")) {
            if (!pf_realpath(argv[i + 1], line, sizeof line)) { dk_mkdirs(argv[i + 1]); if (!pf_realpath(argv[i + 1], line, sizeof line)) snprintf(line, sizeof line, "%s", argv[i + 1]); }
            if ((f = fopen(conf, "w"))) { fprintf(f, "%s\n", line); fclose(f); }
        }
    const char *card = dk_detect_card();
    if (getenv("EMBER_ROMS")) snprintf(dk_roms_dir, sizeof dk_roms_dir, "%s", getenv("EMBER_ROMS"));
    else if (card) snprintf(dk_roms_dir, sizeof dk_roms_dir, "%s", card);
    else if (line[0]) snprintf(dk_roms_dir, sizeof dk_roms_dir, "%s", line);
#ifdef __ANDROID__
    else snprintf(dk_roms_dir, sizeof dk_roms_dir, "%s/ROMs", external ? external : "/sdcard/Ember");
#elif defined(_WIN32)
    else snprintf(dk_roms_dir, sizeof dk_roms_dir, "%s/Documents/Ember", home);
#else
    else snprintf(dk_roms_dir, sizeof dk_roms_dir, "%s/Ember", home);
#endif

    /* the library helpers (box art, players, media) and our games */
    char path[PATH_LEN * 8];
    base = SDL_GetBasePath();
    snprintf(path, sizeof path, "%s/bin" PF_PATH_SEP_S "%s" PF_PATH_SEP_S "%s", dk_share_dir, base ? base : ".", env_or("PATH", "/usr/local/bin:/usr/bin:/bin"));
    SDL_free(base);
    setenv("PATH", path, 1);
    setenv("EMBER_DATA", dk_data_dir, 1);
    dk_systems_merge();
    setenv("EMBER_ROOTS", dk_roms_dir, 1);
    setenv("EMBER_ART", dk_intern(dk_data_dir, "boxart"), 1);
    setenv("EMBER_PLAYERS", dk_intern(dk_data_dir, "players"), 1);
    setenv("EMBER_SCRAPE_STATUS", dk_rp("/tmp/ember-scrape.status"), 1);
    setenv("EMBER_MEDIA_STATUS", dk_rp("/tmp/ember-media.status"), 1);
    setenv("EMBER_SS_STATUS", dk_rp("/tmp/ember-ss.status"), 1);
    setenv("AW_ASSETS", dk_share("games/aetherwake"), 0);
    setenv("HA_ASSETS", dk_share("games/honeyace"), 0);
    setenv("EG_FLAME", dk_share("icons/brand-mark.png"), 0);
    dk_steam_scan();
    dk_heroic_scan();
    dk_gog_scan();
}

/* a folder for each console, so it is clear where games go */
static void dk_make_rom_dirs(void) {
#ifdef __ANDROID__
    if (1) { an_make_dirs(); return; }
#endif
    char p[PATH_LEN + 64], mark[PATH_LEN + 32], had[8] = "";
    /* (folders Ember made before it knew the newer consoles get those, once) */
    snprintf(mark, sizeof mark, "%s/ember/folders", dk_data_dir);
    read_line(mark, had, sizeof had);
    if (atoi(had) >= 2) return;
    snprintf(p, sizeof p, "%s/Ember", env_or("HOME", "/tmp"));
    if (file_exists(dk_roms_dir) && strcmp(p, dk_roms_dir)) return;
    write_int_file(mark, 2);
    dk_mkdirs(dk_roms_dir);
    static const char *more[] = {"bios", "saves", "music", "emulators", NULL};
    for (int i = 0; more[i]; i++) { snprintf(p, sizeof p, "%s/%s", dk_roms_dir, more[i]); pf_mkdir(p); }
    for (int i = 0; i < G.nsys; i++) {
        if (!strcmp(G.systems[i].core, "port")) continue;
        snprintf(p, sizeof p, "%s/%s", dk_roms_dir, G.systems[i].id);
        pf_mkdir(p);
    }
}

static void dk_open_pads(void);
static void dk_close_pads(void);
static SDL_GameController *dk_pads[MAX_PADS];
/* ---------- RetroArch: the one that comes with Ember, else the computer's ---------- */
static int dk_in_path(const char *prog, char *out, size_t n) {
#ifdef _WIN32
    return pf_which(prog, out, n);      /* ';' between folders, and name.exe */
#endif
    char path[PATH_LEN * 8], *save = NULL;
    snprintf(path, sizeof path, "%s", env_or("PATH", ""));
    for (char *d = strtok_r(path, ":", &save); d; d = strtok_r(NULL, ":", &save)) {
        snprintf(out, n, "%s/%s", d, prog);
        if (access(out, X_OK) == 0) return 1;
    }
    out[0] = 0;
    return 0;
}

/* ---------- the computer's own programs, also from inside Ember's Flatpak ----------
   In a Flatpak (Flathub's Ember), the emulators, RetroArch and Steam are outside
   Ember's sandbox: they are looked for and started on the computer itself
   through flatpak-spawn --host (the manifest allows it: org.freedesktop.Flatpak).
   Outside a Flatpak all of this is the plain PATH and exec. */
static int dk_sandboxed(void) {
    static int s = -1;
    if (s < 0) s = getenv("EMBER_SANDBOX") ? atoi(getenv("EMBER_SANDBOX")) : file_exists("/.flatpak-info");
    return s;
}
#ifndef _WIN32                           /* (not needed there) */
/* a path in the sandbox's view of the computer's /usr (host-os) as the computer sees it */
static const char *dk_host_path(const char *p) { return !strncmp(p, "/run/host/usr/", 14) ? p + 9 : p; }
#endif

/* a program of the computer: found in its PATH (asked once a minute at most) */
static int dk_host_which(const char *prog, char *out, size_t n) {
    static struct { char prog[48], path[PATH_LEN]; Uint32 at; } cache[24];
    static int nc;
    if (!dk_sandboxed()) return dk_in_path(prog, out, n);
    Uint32 now = SDL_GetTicks();
    int k = 0;
    while (k < nc && strcmp(cache[k].prog, prog)) k++;
    if (k < nc && now - cache[k].at < 60000) { snprintf(out, n, "%s", cache[k].path); return out[0] != 0; }
    char *argv[] = {"flatpak-spawn", "--host", "sh", "-c", "command -v \"$0\"", (char *)prog, NULL}, got[PATH_LEN] = "";
    if (cmd_capture(argv, got, sizeof got) != 0 || got[0] != '/') got[0] = 0;
    got[strcspn(got, "\r\n")] = 0;
    if (k == nc && nc < 24) nc++;
    if (k < nc) { snprintf(cache[k].prog, sizeof cache[k].prog, "%s", prog); snprintf(cache[k].path, PATH_LEN, "%s", got); cache[k].at = now ? now : 1; }
    snprintf(out, n, "%s", got);
    return out[0] != 0;
}
#ifndef _WIN32
/* the computer's program can be started: what the sandbox can't see, the PATH lookup vouched for */
static int dk_host_runnable(const char *path) {
    const char *home = env_or("HOME", "/");
    if (dk_sandboxed() && strncmp(path, home, strlen(home))) return path[0] == '/';
    return access(path, X_OK) == 0;
}
#endif

/* a Flatpak app installed on this computer (for this user or for everyone) */
static int dk_flatpak_has(const char *id) {
    static char list[8192];
    static Uint32 at;
    char a[PATH_LEN + 128], key[80];
    if (!id || !*id) return 0;
    if (!dk_sandboxed()) {
        snprintf(a, sizeof a, "%s/.local/share/flatpak/app/%s", env_or("HOME", ""), id);
        snprintf(key, sizeof key, "/var/lib/flatpak/app/%s", id);
        return file_exists(a) || file_exists(key);
    }
    Uint32 now = SDL_GetTicks();
    if (!at || now - at > 5000) {
        char *argv[] = {"flatpak-spawn", "--host", "flatpak", "list", "--app", "--columns=application", NULL};
        if (cmd_capture(argv, list + 1, sizeof list - 2) != 0) list[1] = 0;
        list[0] = '\n';
        size_t l = strlen(list);
        list[l] = '\n';
        list[l + 1] = 0;
        at = now ? now : 1;
    }
    snprintf(key, sizeof key, "\n%s\n", id);
    return strstr(list, key) != NULL;
}

/* flatpak run: the folders an emulator's Flatpak must see for this game (the
   games, EmuDeck's or RetroDECK's, the BIOS and, for RetroArch, Ember's settings) */
static const char *dk_bios_dir(void);
static int dk_flatpak_fs(char **argv, int a, int max, int ember_data) {
    static char fs[DK_MAX_LIBS + 3][PATH_LEN + 16];
    int k = 0;
    snprintf(fs[k++], sizeof fs[0], "--filesystem=%s", dk_roms_dir);
    for (int i = 0; i < dk_nlibs; i++) snprintf(fs[k++], sizeof fs[0], "--filesystem=%s", dk_libs[i].roms);
    snprintf(fs[k++], sizeof fs[0], "--filesystem=%s", dk_bios_dir());
    if (ember_data) snprintf(fs[k++], sizeof fs[0], "--filesystem=%s", dk_data_dir);
    for (int i = 0; i < k && a < max; i++) argv[a++] = fs[i];
    return a;
}

/* ---------- Steam's Game Mode (SteamOS, Bazzite): Ember runs inside gamescope ---------- */
static int dk_game_mode(void) {
    const char *d = getenv("XDG_CURRENT_DESKTOP");
    return getenv("GAMESCOPE_WAYLAND_DISPLAY") || (d && strstr(d, "gamescope"));
}
/* Power > Switch to Desktop: SteamOS's and Bazzite's way from Game Mode to the
   desktop; elsewhere Ember just ends */
static void dk_to_desktop(void) {
    char p[PATH_LEN];
    if (!dk_host_which("steamos-session-select", p, sizeof p)) return;
    char *argv[] = {"flatpak-spawn", "--host", "sh", "-c", "steamos-session-select plasma || steamos-session-select desktop", NULL};
    cmd_capture(dk_sandboxed() ? argv : argv + 2, NULL, 0);
}

static int dk_flatpak;                   /* RetroArch is the Flatpak one */
#ifdef _WIN32
static char dk_ra_cores[PATH_LEN];       /* Windows: the cores folder beside the RetroArch found */
#endif
static int dk_bundled;                   /* it is ours */
static int dk_find_retroarch(char *out, size_t n) {
    const char *e = getenv("EMBER_RETROARCH");
    dk_flatpak = dk_bundled = 0;
#ifdef _WIN32
    dk_ra_cores[0] = 0;
#endif
    if (e && *e) { snprintf(out, n, "%s", e); return pf_is_program(out); }
#ifdef _WIN32
    snprintf(out, n, "%s/retroarch.exe", dk_lib_dir);
    if (pf_is_program(out)) return dk_bundled = 1;
    if (dk_in_path("retroarch.exe", out, n)) goto found;
    /* its installer's place, and where people unzip it */
    static const char *const W[] = {"SystemDrive", "ProgramFiles", "ProgramFiles(x86)", "LOCALAPPDATA"};
    for (int i = 0; i < 4; i++) {
        const char *d = getenv(W[i]);
        if (!d || !*d) continue;
        snprintf(out, n, i ? "%s/RetroArch/retroarch.exe" : "%s/RetroArch-Win64/retroarch.exe", d);
        if (pf_is_program(out)) goto found;
        if (i == 3) { snprintf(out, n, "%s/Programs/RetroArch/retroarch.exe", d); if (pf_is_program(out)) goto found; }
    }
    out[0] = 0;
    return 0;
found:
    {
        /* its cores are in "cores" beside it */
        snprintf(dk_ra_cores, sizeof dk_ra_cores, "%s", out);
        char *sl = strrchr(dk_ra_cores, '/'), *bs = strrchr(dk_ra_cores, '\\');
        if (bs > sl) sl = bs;
        if (sl) snprintf(sl, sizeof dk_ra_cores - (size_t)(sl - dk_ra_cores), "/cores");
        else dk_ra_cores[0] = 0;
    }
    return 1;
#endif
#ifdef __APPLE__
    snprintf(out, n, "%s/RetroArch.app/Contents/MacOS/RetroArch", dk_lib_dir);   /* tools/retroarch-bundle.sh */
    if (access(out, X_OK) == 0) return dk_bundled = 1;
#endif
    snprintf(out, n, "%s/retroarch", dk_lib_dir);
    if (access(out, X_OK) == 0) return dk_bundled = 1;
#ifdef __APPLE__
    {
        char app[PATH_LEN];
        const char *where[] = {"/Applications", env_or("HOME", ""), dk_roms_dir};
        const char *sub[] = {"", "/Applications", "/emulators"};
        for (int i = 0; i < 3; i++) {
            snprintf(app, sizeof app, "%s%s/RetroArch.app", where[i], sub[i]);
            if (pf_app_program(app, out, n)) return 1;
        }
    }
#endif
    if (dk_host_which("retroarch", out, n)) return 1;
    if (dk_flatpak_has("org.libretro.RetroArch") && dk_host_which("flatpak", out, n)) { dk_flatpak = 1; return 1; }
    return 0;
}

static int dk_core_path(const char *core, char *out, size_t n) {
    const char *home = env_or("HOME", "");
    char dirs[14][PATH_LEN];
    int nd = 0;
    if (getenv("EMBER_CORES")) snprintf(dirs[nd++], PATH_LEN, "%s", getenv("EMBER_CORES"));
    snprintf(dirs[nd++], PATH_LEN, "%s", dk_intern(dk_lib_dir, "cores"));
#ifdef __APPLE__
    snprintf(dirs[nd++], PATH_LEN, "%s/Library/Application Support/RetroArch/cores", home);
#endif
#ifdef _WIN32
    if (dk_ra_cores[0]) snprintf(dirs[nd++], PATH_LEN, "%s", dk_ra_cores);
    if (getenv("APPDATA")) snprintf(dirs[nd++], PATH_LEN, "%s/RetroArch/cores", getenv("APPDATA"));
#endif
    /* the RetroArch Flatpak's, also for Ember's own RetroArch in Ember's
       Flatpak (GUESS: cores built for the RetroArch Flatpak load in ours) */
    if (dk_flatpak || (dk_bundled && dk_sandboxed())) snprintf(dirs[nd++], PATH_LEN, "%s/.var/app/org.libretro.RetroArch/config/retroarch/cores", home);
    snprintf(dirs[nd++], PATH_LEN, "%s/retroarch/cores", env_or("XDG_CONFIG_HOME", dk_intern(home, ".config")));
    static const char *sysd[] = {"/usr/lib/libretro", "/usr/lib64/libretro", "/usr/lib/x86_64-linux-gnu/libretro",
                                 "/usr/lib/aarch64-linux-gnu/libretro", "/usr/local/lib/libretro"};
    /* in Ember's Flatpak, the computer's (in the sandbox, /usr is the runtime's) */
    for (int i = 0; i < 5; i++) snprintf(dirs[nd++], PATH_LEN, "%s%s", dk_sandboxed() ? "/run/host" : "", sysd[i]);
    for (int i = 0; i < nd; i++) {
        snprintf(out, n, "%s/%s_libretro" CORE_EXT, dirs[i], core);
        if (file_exists(out)) return 1;
    }
    return 0;
}

/* the console's cores are picked for a small chip; on a computer another one for
   the same console does as well when ours isn't installed */
static const char *DK_ALT[][5] = {
    {"snes9x2010", "snes9x", "bsnes", "mesen-s", NULL}, {"desmume2015", "melondsds", "melonds", "desmume", NULL},
    {"stella2014", "stella", "stella2023", NULL}, {"mame2003_plus", "mame2003", "mame", NULL},
    {"pcsx_rearmed", "mednafen_psx_hw", "mednafen_psx", "swanstation", NULL}, {"fceumm", "nestopia", "mesen", NULL},
    {"gambatte", "sameboy", "mgba", NULL}, {"mgba", "vbam", "gpsp", NULL}, {"mednafen_pce_fast", "mednafen_pce", NULL},
    {"genesis_plus_gx", "picodrive", NULL}, {"mupen64plus_next", "parallel_n64", NULL}, {"handy", "mednafen_lynx", NULL},
    {"bluemsx", "fmsx", NULL}, {NULL},
};
/* a better one for a computer, when it is there. Not in netplay: every player needs
   the same core, and an RG34XX has the console's */
static const char *DK_BETTER[][3] = {{"desmume2015", "melondsds", "melonds"}, {"snes9x2010", "snes9x", NULL},
                                       {"pcsx_rearmed", "mednafen_psx_hw", NULL}, {NULL}};
/* sharper PlayStation graphics, but this core doesn't run without its BIOS files
   (one for each region) */
static int dk_psx_bios(void) {
    static const char *N[3] = {"scph5500.bin", "scph5501.bin", "scph5502.bin"};
    char p[PATH_LEN + 32];
    for (int i = 0; i < 3; i++) {
        snprintf(p, sizeof p, "%s/%s", dk_bios_dir(), N[i]);
        if (!file_exists(p)) return 0;
    }
    return 1;
}
/* the game menu's choice for this game (cores.h): s->core as it is, no other */
static int dk_core_pinned;
static int dk_core(System *s, int netplay, char *out, size_t n) {
    if (dk_core_pinned) return dk_core_path(s->core, out, n);
    static struct { System *s; char core[64]; } first[MAX_SYSTEMS];      /* as systems.cfg has it */
    static int nf;
    int k = 0;
    while (k < nf && first[k].s != s) k++;
    if (k == nf) {
        if (nf == MAX_SYSTEMS) return dk_core_path(s->core, out, n);
        first[nf].s = s;
        snprintf(first[nf++].core, sizeof first[0].core, "%s", s->core);
    }
    snprintf(s->core, sizeof s->core, "%s", first[k].core);
    for (int i = 0; DK_BETTER[i][0] && !netplay; i++)
        for (int j = 1; j < 3 && DK_BETTER[i][j] && !strcmp(DK_BETTER[i][0], s->core); j++)
            if ((strcmp(DK_BETTER[i][j], "mednafen_psx_hw") || dk_psx_bios()) && dk_core_path(DK_BETTER[i][j], out, n)) { snprintf(s->core, sizeof s->core, "%s", DK_BETTER[i][j]); return 1; }
    if (dk_core_path(s->core, out, n)) return 1;
    for (int i = 0; DK_ALT[i][0]; i++) {
        if (strcmp(DK_ALT[i][0], s->core)) continue;
        for (int k = 1; k < 5 && DK_ALT[i][k]; k++)
            if (dk_core_path(DK_ALT[i][k], out, n)) { snprintf(s->core, sizeof s->core, "%s", DK_ALT[i][k]); return 1; }
    }
    return 0;
}

/* Ember's own RetroArch settings, so the user's stay as they are */
static const char *dk_ra_cfg(void) { return dk_intern(dk_data_dir, "retroarch/retroarch.cfg"); }
static void dk_ra_setup(void) {
    char p[PATH_LEN * 2];
    snprintf(p, sizeof p, "%s/retroarch/config/remaps", dk_data_dir);
    dk_mkdirs(p);
    snprintf(p, sizeof p, "%s/logs", dk_data_dir);
    pf_mkdir(p);
    /* without it RetroArch puts saves beside the games */
    static const char *need[] = {"bios", "saves", "screenshots", NULL};
    for (int i = 0; need[i]; i++) { snprintf(p, sizeof p, "%s/%s", dk_roms_dir, need[i]); dk_mkdirs(p); }
    if (file_exists(dk_ra_cfg())) return;
    FILE *f = fopen(dk_ra_cfg(), "w");
    if (!f) return;
    fprintf(f, "playlist_directory = \"%s/retroarch/playlists\"\ncontent_history_path = \"%s/retroarch/playlists/history.lpl\"\n", dk_data_dir, dk_data_dir);
    fprintf(f, "rgui_config_directory = \"%s/retroarch/config\"\ninput_remapping_directory = \"%s/retroarch/config/remaps\"\n", dk_data_dir, dk_data_dir);
    fputs("sort_savefiles_enable = \"false\"\nsort_savestates_enable = \"false\"\n"
          "sort_savefiles_by_content_enable = \"true\"\nsort_savestates_by_content_enable = \"true\"\n"
          "savestate_auto_index = \"true\"\nsavestate_auto_save = \"true\"\nsavestate_auto_load = \"true\"\n"
          "savestate_thumbnail_enable = \"true\"\nconfig_save_on_exit = \"true\"\npause_nonactive = \"true\"\n"
          "video_window_custom_size_enable = \"true\"\nvideo_windowed_position_width = \"1280\"\nvideo_windowed_position_height = \"720\"\n"
          "video_vsync = \"true\"\nvideo_smooth = \"false\"\naudio_latency = \"64\"\n"
          "menu_show_load_content = \"false\"\nmenu_show_online_updater = \"false\"\nall_users_control_menu = \"true\"\n"
          "netplay_mitm_server = \"nyc\"\ncheevos_enable = \"false\"\ncheevos_hardcore_mode_enable = \"false\"\n"
          "quit_press_twice = \"false\"\nrewind_granularity = \"2\"\nrewind_buffer_size = \"104857600\"\n"
          /* START + SELECT leaves the game, both sticks pressed open the menu */
          "input_quit_gamepad_combo = \"4\"\ninput_menu_toggle_gamepad_combo = \"2\"\n", f);
    fclose(f);
}

static int dk_first_dir(const char *const *list, char *out, size_t n) {
    for (int i = 0; list[i]; i++) if (file_exists(list[i])) { snprintf(out, n, "%s", list[i]); return 1; }
    out[0] = 0;
    return 0;
}
/* ours ("assets", "shaders", "autoconfig") with our RetroArch, else the first of list */
static int dk_res(const char *sub, const char *const *list, char *out, size_t n) {
    if (dk_bundled) { snprintf(out, n, "%s/%s", dk_lib_dir, sub); return file_exists(out); }
    return !dk_flatpak && dk_first_dir(list, out, n);
}
static const char *DK_ASSETS[] = {"/usr/share/retroarch/assets", "/usr/share/libretro/assets", NULL};
static const char *DK_SHADERS[] = {"/usr/share/libretro/shaders/shaders_glsl", "/usr/share/retroarch/shaders/shaders_glsl",
                                   "/usr/share/libretro/shaders", "/usr/share/retroarch/shaders", NULL};
static const char *DK_AUTOCONF[] = {"/usr/share/retroarch/autoconfig", "/usr/share/libretro/autoconfig", NULL};

/* the folder a GLSL filter is in, or NULL */
static int dk_shader(const char *rel, char *out, size_t n) {
    char u[PATH_LEN];
    snprintf(out, n, "%s/shaders/%s", dk_lib_dir, rel);
    if (file_exists(out)) return 1;
    snprintf(u, sizeof u, "%s/retroarch/shaders/shaders_glsl/%s", env_or("XDG_CONFIG_HOME", dk_intern(env_or("HOME", ""), ".config")), rel);
    if (file_exists(u)) { snprintf(out, n, "%s", u); return 1; }
#ifdef __APPLE__
    snprintf(u, sizeof u, "%s/Library/Application Support/RetroArch/shaders/shaders_glsl/%s", env_or("HOME", ""), rel);
    if (file_exists(u)) { snprintf(out, n, "%s", u); return 1; }
#endif
    for (int i = 0; DK_SHADERS[i]; i++) { snprintf(out, n, "%s/%s", DK_SHADERS[i], rel); if (file_exists(out)) return 1; }
    out[0] = 0;
    return 0;
}

/* PPSSPP wants its fonts and shaders in the BIOS folder */
static void dk_ppsspp_files(void) {
    char from[PATH_LEN + 16], to[PATH_LEN + 32], mark[PATH_LEN + 64];
    snprintf(from, sizeof from, "%s/ppsspp/.", dk_lib_dir);
    snprintf(to, sizeof to, "%s/PPSSPP", dk_bios_dir());
    snprintf(mark, sizeof mark, "%s/ppge_atlas.zim", to);
    if (file_exists(mark) || !file_exists(from)) return;
    dk_mkdirs(to);
#ifdef _WIN32
    char cmd[PATH_LEN * 2 + 32];
    snprintf(cmd, sizeof cmd, "xcopy /E /I /Y \"%s\" \"%s\" >nul 2>&1", from, to);
    system(cmd);
#else
    char *argv[] = {"cp", "-r", from, to, NULL};
    pf_run(argv, 0);
#endif
}

/* written for each game, as the games folder can change */
static void dk_write_dirs(FILE *f) {
    const char *r = dk_roms_dir;
    fprintf(f, "system_directory = \"%s\"\nsavefile_directory = \"%s/saves\"\nsavestate_directory = \"%s/saves\"\n"
               "screenshot_directory = \"%s/screenshots\"\n", dk_bios_dir(), r, r, r);
}

#include "emus.h"

/* why a game can't start, or NULL; fills in the programs needed */
static const char *dk_missing(System *s, int netplay, char *ra, size_t rn, char *core, size_t cn) {
    static char msg[160];
    ra[0] = core[0] = 0;
    if (!strcmp(s->core, "port")) return NULL;
    if (dk_is_app(s)) {
        Emu *e = dk_emu(s);
        if (!e) return "Ember doesn't know this console's emulator";
        if (dk_emu_ready(e)) return NULL;
        snprintf(msg, sizeof msg, "%s games need %s (see Settings > Library > Emulators)", s->name, e->name);
        return msg;
    }
    if (!dk_find_retroarch(ra, rn)) return "This copy of Ember has no emulators, and RetroArch isn't installed";
    if (!dk_core(s, netplay, core, cn)) {
        snprintf(msg, sizeof msg, "The \"%s\" core is needed to play %s games", s->core, s->name);
        return msg;
    }
    if (!strcmp(s->core, "ppsspp")) dk_ppsspp_files();
    return NULL;
}

/* How to start a game (into c and g): RetroArch, a separate emulator, or a
   port's script. extra: --appendconfig and netplay options. g->in_fd is left
   as the caller set it (RetroArch's command input). */
static void dk_game_cmd(const System *s, const char *rom, const char *ra, const char *core, char *const *extra, DkCmd *c, PfGame *g) {
    char **argv = c->argv;
    if (!strcmp(s->core, "port")) {
        /* GUESS: ports are shell scripts made for the handheld; on Windows
           only a .bat or .cmd one could run */
#ifdef _WIN32
        argv[0] = "cmd.exe"; argv[1] = "/c"; argv[2] = (char *)rom; argv[3] = NULL;
#else
        argv[0] = "sh"; argv[1] = (char *)rom; argv[2] = NULL;
#endif
        g->program = NULL;
        g->argv = argv;
        g->log = NULL;
        g->flags = 0;
        return;
    }
    if (dk_is_app(s)) { dk_emu_cmd(s, dk_emu(s), rom, c, g); return; }
    snprintf(c->log, sizeof c->log, "%s/logs/retroarch.log", dk_data_dir);
    int a = 0;
    argv[a++] = (char *)ra;
    if (dk_flatpak) { argv[a++] = "run"; a = dk_flatpak_fs(argv, a, 12, 1); argv[a++] = "org.libretro.RetroArch"; }
    argv[a++] = "--config";
    argv[a++] = (char *)dk_ra_cfg();
    for (int i = 0; extra[i] && a < 34; i++) argv[a++] = extra[i];
    argv[a++] = "-L";
    argv[a++] = (char *)core;
    argv[a++] = (char *)rom;
    argv[a] = NULL;
    g->program = ra;
    g->argv = argv;
    g->log = c->log;
    g->flags = 0;
    if (!dk_bundled) dk_host_cmd(c, g);    /* RetroArch of the computer, also from a Flatpak */
}

/* where ffmpeg plays sound */
static const char *dk_sound_out(void) {
    const char *x = getenv("XDG_RUNTIME_DIR");
    char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/pulse/native", x ? x : "");
    return file_exists(p) ? "pulse" : "alsa";
}

/* ---------- controllers (SDL), in the order the menus use ---------- */
static int dk_kind = 5;                  /* used last: 1 Xbox, 2 PlayStation, 3 Nintendo, 4 other, 5 keyboard */

static int dk_pad_kind(SDL_GameController *c) {
    switch (SDL_GameControllerGetType(c)) {
    case SDL_CONTROLLER_TYPE_XBOX360: case SDL_CONTROLLER_TYPE_XBOXONE: return 1;
    case SDL_CONTROLLER_TYPE_PS3: case SDL_CONTROLLER_TYPE_PS4: case SDL_CONTROLLER_TYPE_PS5: return 2;
    case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_PRO: case SDL_CONTROLLER_TYPE_NINTENDO_SWITCH_JOYCON_PAIR: return 3;
    default: return 1;                   /* most other pads name their buttons like Xbox */
    }
}

static void dk_open_pads(void) {
    for (int i = 0; i < MAX_PADS; i++)
        if (dk_pads[i] && !SDL_GameControllerGetAttached(dk_pads[i])) { SDL_GameControllerClose(dk_pads[i]); dk_pads[i] = NULL; }
    for (int j = 0; j < SDL_NumJoysticks(); j++) {
        if (!SDL_IsGameController(j)) continue;
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(j);
        if (SDL_GameControllerFromInstanceID(id)) continue;
        for (int i = 0; i < MAX_PADS; i++) if (!dk_pads[i]) { dk_pads[i] = SDL_GameControllerOpen(j); break; }
    }
}
static void dk_close_pads(void) {
    for (int i = 0; i < MAX_PADS; i++) { if (dk_pads[i]) SDL_GameControllerClose(dk_pads[i]); dk_pads[i] = NULL; }
}

static enum Action dk_button(int b, int nintendo) {
    switch (b) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return A_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return A_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return A_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return A_RIGHT;
    case SDL_CONTROLLER_BUTTON_A: return A_OK;
    case SDL_CONTROLLER_BUTTON_B: return A_BACK;
    case SDL_CONTROLLER_BUTTON_X: return nintendo ? A_X : A_Y;   /* the top button is X on ours, Y on Xbox pads */
    case SDL_CONTROLLER_BUTTON_Y: return nintendo ? A_Y : A_X;
    case SDL_CONTROLLER_BUTTON_START: case SDL_CONTROLLER_BUTTON_GUIDE: return A_MENU;
    case SDL_CONTROLLER_BUTTON_BACK: return A_CANCEL;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return A_PGUP;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return A_PGDN;
    default: return A_NONE;
    }
}

/* is this direction held on any pad? (d-pad or left stick) */
static int dk_dir_held(int a) {
    static const int btn[4] = {SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT};
    int d = a - A_UP;
    if (d < 0 || d > 3) return 0;
    for (int i = 0; i < MAX_PADS; i++) {
        if (!dk_pads[i]) continue;
        if (SDL_GameControllerGetButton(dk_pads[i], btn[d])) return 1;
        int v = SDL_GameControllerGetAxis(dk_pads[i], d < 2 ? SDL_CONTROLLER_AXIS_LEFTY : SDL_CONTROLLER_AXIS_LEFTX);
        if (d == 0 || d == 2 ? v < -16000 : v > 16000) return 1;
    }
    return 0;
}

/* ---------- in a game: the console's shortcuts on every controller ----------
   RetroArch knows a pad by its own button numbers, and those differ from one
   kind of controller to the next, so a hotkey set in its settings works on one
   pad and not on another. Instead, while a RetroArch game runs, Ember reads the
   controllers itself (SDL names every pad's buttons the same way, by where
   they sit) and sends the shortcuts down RetroArch's stdin, the same ones the
   console has:
     Home (Xbox, PS, Home button) alone      RetroArch menu
     Home + START, SELECT + START            back to Ember
     SELECT + R1 / L1                        save / load state
     SELECT + RIGHT / LEFT                   next / previous state slot
     SELECT + top button                     screenshot
     hold R2 / L2 (older consoles)           fast-forward / rewind
     SELECT + R2, hold SELECT + L2 (others)  fast-forward on/off, rewind
   Settings > Controls > Fast-forward & rewind picks between the last two, as on
   the console. With Ember's own RetroArch (patch 0002: SET_FASTFORWARD_RATIO),
   SELECT + R2 steps through the speeds on every console instead, as on the
   handhelds: 2x, 3x, 4x, 6x, 8x, 10x, Max, then off. Ember's own RetroArch
   comes with the Linux tarball/AppImage, the Windows zip, the Mac app and the
   Flatpak (dk_ff_steps_ok). Another RetroArch (one installed separately)
   can't change the speed during a game, so there it stays on/off at
   Settings' speed; retroarch.com's Windows build reads no commands at all
   (Ember's patch 0003 turns them on). */
static int dk_cmd_fd = -1;               /* RetroArch's stdin, while a game runs */
static unsigned dk_gb_was;               /* GB_ buttons held at the last look */
static int dk_home_used, dk_ff_held;
static const int DK_FF_STEPS[] = {2, 3, 4, 6, 8, 10, 0};     /* 0 = Max */
#define DK_NFF_STEPS ((int)(sizeof DK_FF_STEPS / sizeof DK_FF_STEPS[0]))
static int dk_ff_step = -1, dk_r2_cycled;  /* SELECT + R2's speed (-1 off); R2 went to it */
static int ff_speed_now(void);             /* Settings' speed (main.c) */
static Uint32 dk_next_rw, dk_next_scan;

/* RetroArch's stdin (fds[0] goes to the game, Ember writes to fds[1]): a
   socket rather than a pipe, so a write after RetroArch is gone is an error
   (MSG_NOSIGNAL) and not a SIGPIPE; 0 when there is none */
static int dk_cmd_open(int fds[2]) {
#ifdef _WIN32
    /* a pipe (pf_spawn_game hands RetroArch its own copy of the read end).
       PIPE_NOWAIT: a write to a full pipe is dropped, not waited on; one to
       a RetroArch that is gone fails. GUESS: RetroArch for Windows reads its
       stdin commands from a pipe (stdin_cmd_enable); if not, its own quit
       combo (START + SELECT, in our retroarch.cfg) still ends the game */
    HANDLE hRead, hWrite;
    DWORD mode = PIPE_READMODE_BYTE | PIPE_NOWAIT;
    if (!CreatePipe(&hRead, &hWrite, NULL, 4096)) return 0;
    SetNamedPipeHandleState(hWrite, &mode, NULL, NULL);
    fds[0] = _open_osfhandle((intptr_t)hRead, _O_RDONLY | _O_BINARY);
    fds[1] = _open_osfhandle((intptr_t)hWrite, _O_WRONLY | _O_BINARY);
    if (fds[0] < 0 || fds[1] < 0) {
        if (fds[0] >= 0) _close(fds[0]); else CloseHandle(hRead);
        if (fds[1] >= 0) _close(fds[1]); else CloseHandle(hWrite);
        return 0;
    }
    return 1;
#else
#ifdef SOCK_CLOEXEC
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, fds) != 0) return 0;
#else
    /* macOS: no SOCK_CLOEXEC or MSG_NOSIGNAL; SO_NOSIGPIPE does the latter */
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, fds) != 0) return 0;
    for (int i = 0; i < 2; i++) fcntl(fds[i], F_SETFD, FD_CLOEXEC);
#ifdef SO_NOSIGPIPE
    int one = 1;
    setsockopt(fds[1], SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
#endif
#endif
    shutdown(fds[0], SHUT_WR);
    fcntl(fds[1], F_SETFL, O_NONBLOCK);  /* never wait on a busy RetroArch */
    return 1;
#endif
}

/* the game started (fd: the pipe's end Ember writes to) or ended (-1) */
static void dk_game_cmds(int fd) {
    if (dk_cmd_fd >= 0) close(dk_cmd_fd);
    dk_cmd_fd = fd;
    dk_gb_was = 0;
    dk_home_used = dk_ff_held = dk_r2_cycled = 0;
    dk_ff_step = -1;
    dk_next_rw = dk_next_scan = 0;
}

static void dk_cmd(const char *c) {
    if (dk_cmd_fd < 0) return;
    char line[64];
    int n = snprintf(line, sizeof line, "%s\n", c);
#ifdef _WIN32
    if (_write(dk_cmd_fd, line, (unsigned int)n) < 0) { /* full or closed: skip it */ }
#else
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0                  /* macOS: SO_NOSIGPIPE, set in dk_cmd_open */
#endif
    if (send(dk_cmd_fd, line, (size_t)n, MSG_NOSIGNAL) < 0) { /* full or closed: skip it */ }
#endif
}

enum { GB_SEL, GB_START, GB_HOME, GB_L1, GB_R1, GB_L2, GB_R2, GB_TOP, GB_LEFT, GB_RIGHT, NGB };

/* the buttons held on any controller, as GB_ bits */
static unsigned dk_game_buttons(void) {
    static const int map[NGB] = {SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_GUIDE,
                                 SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, -1, -1, -1,
                                 SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT};
    static unsigned trig;                /* L2/R2 as last seen, for a little give either side */
    unsigned b = 0;
    int l2 = 0, r2 = 0;
    for (int i = 0; i < MAX_PADS; i++) {
        SDL_GameController *c = dk_pads[i];
        if (!c) continue;
        for (int k = 0; k < NGB; k++)
            if (map[k] >= 0 && SDL_GameControllerGetButton(c, map[k])) b |= 1u << k;
        /* the top button: Y on Xbox and PlayStation pads (Triangle), X on Nintendo ones */
        if (SDL_GameControllerGetButton(c, dk_pad_kind(c) == 3 ? SDL_CONTROLLER_BUTTON_X : SDL_CONTROLLER_BUTTON_Y)) b |= 1u << GB_TOP;
        int lv = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT);
        int rv = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        if (lv > (trig & 1u << GB_L2 ? 8000 : 16000)) l2 = 1;
        if (rv > (trig & 1u << GB_R2 ? 8000 : 16000)) r2 = 1;
    }
    trig = (l2 ? 1u << GB_L2 : 0) | (r2 ? 1u << GB_R2 : 0);
    return b | trig;
}

/* Ember's RetroArch: fast-forward on at a speed (0 = Max) or off (-1),
   said outright (SET_FAST_FORWARD). FAST_FORWARD only toggles, and two
   toggles close together count as one, so the speed could end up off while
   the message said 3x */
static void dk_ff_set(int sp) {
    char m[48];
    if (sp < 0) snprintf(m, sizeof m, "SET_FAST_FORWARD OFF");
    else snprintf(m, sizeof m, "SET_FAST_FORWARD %d", sp);
    dk_cmd(m);
}
/* SELECT + R2 with Ember's RetroArch: the next speed, or off after Max */
static void dk_ff_cycle(void) {
    char m[48];
    dk_ff_held = 0;                      /* R2 held as well: the steps take over */
    dk_ff_step = dk_ff_step + 1 >= DK_NFF_STEPS ? -1 : dk_ff_step + 1;
    if (dk_ff_step < 0) {
        dk_ff_set(-1);
        dk_cmd("SHOW_MSG Fast-forward off");
        return;
    }
    int sp = DK_FF_STEPS[dk_ff_step];
    dk_ff_set(sp);
    if (sp) snprintf(m, sizeof m, "SHOW_MSG Fast-forward %dx", sp);
    else snprintf(m, sizeof m, "SHOW_MSG Fast-forward max");
    dk_cmd(m);
}
/* Ember's own RetroArch (patch 0002) is running: the one built with Ember
   (tools/desktop-emulators.sh, tools/retroarch-bundle.sh, the Flatpak), which
   leaves retroarch-ember.txt beside it. Only "bundled" isn't enough: on
   Windows people may unzip retroarch.com's into lib\ember. */
static int dk_ff_steps_ok(void) {
    static char known[PATH_LEN];
    static int ours;
    if (!dk_bundled) return 0;
    if (strcmp(known, dk_lib_dir)) {
        char m[PATH_LEN + 24];
        snprintf(known, sizeof known, "%s", dk_lib_dir);
        snprintf(m, sizeof m, "%s/retroarch-ember.txt", dk_lib_dir);
        ours = file_exists(m);
    }
    return ours;
}

/* called every few ms while a RetroArch game runs. plain: R2/L2 alone
   fast-forward and rewind; else SELECT + R2/L2 */
static void dk_game_tick(int plain) {
    Uint32 now = SDL_GetTicks();
    if (dk_cmd_fd < 0) return;
    if (!SDL_TICKS_PASSED(now, dk_next_scan)) SDL_GameControllerUpdate();
    else { SDL_PumpEvents(); dk_open_pads(); dk_next_scan = now + 1000; }   /* pads plugged in or taken out */
    unsigned b = dk_game_buttons(), down = b & ~dk_gb_was;
#define ON(k) (b & 1u << (k))
#define PRESSED(k) (down & 1u << (k))
    if (ON(GB_HOME)) {
        if (PRESSED(GB_HOME)) dk_home_used = 0;
        else if (down) dk_home_used = 1;     /* Home + another button: not a menu tap */
        if (PRESSED(GB_START)) dk_cmd("QUIT");
    } else if (dk_gb_was & 1u << GB_HOME && !dk_home_used) dk_cmd("MENU_TOGGLE");
    if (ON(GB_SEL)) {
        if (PRESSED(GB_START)) dk_cmd("QUIT");
        if (PRESSED(GB_R1)) dk_cmd("SAVE_STATE");
        if (PRESSED(GB_L1)) dk_cmd("LOAD_STATE");
        if (PRESSED(GB_RIGHT)) dk_cmd("STATE_SLOT_PLUS");
        if (PRESSED(GB_LEFT)) dk_cmd("STATE_SLOT_MINUS");
        if (PRESSED(GB_TOP)) dk_cmd("SCREENSHOT");
        if (PRESSED(GB_R2) && dk_ff_steps_ok()) {
            /* one step per press: a trigger that wavers on the line within 0.15 s is the same press */
            static Uint32 ff_at;
            static int ff_any;
            if (!ff_any || SDL_TICKS_PASSED(now, ff_at + 150)) dk_ff_cycle();
            ff_any = 1;
            ff_at = now;
            dk_r2_cycled = 1;
        }
        else if (!plain && PRESSED(GB_R2)) dk_cmd("FAST_FORWARD");
    }
    if (!ON(GB_R2)) dk_r2_cycled = 0;
    /* on while held (not while SELECT + R2's speed is on, nor for that press) */
    int hold = plain && ON(GB_R2) && !dk_r2_cycled && dk_ff_step < 0;
    if (!hold != !dk_ff_held) {
        dk_ff_held = !dk_ff_held;
        if (dk_ff_steps_ok()) dk_ff_set(dk_ff_held ? ff_speed_now() : -1);
        else dk_cmd("FAST_FORWARD");
    }
    /* rewind goes one step for each command: sent while it is held */
    if (ON(GB_L2) && (plain || ON(GB_SEL)) && SDL_TICKS_PASSED(now, dk_next_rw)) { dk_cmd("REWIND"); dk_next_rw = now + 8; }
#undef ON
#undef PRESSED
    dk_gb_was = b;
}

static enum Action dk_pad_event(const SDL_Event *e) {
    static signed char stick[2];          /* left stick: -1, 0, 1 on x and y */
    static int r2;
    if (e->type == SDL_CONTROLLERDEVICEADDED || e->type == SDL_CONTROLLERDEVICEREMOVED) { dk_open_pads(); return A_NONE; }
    if (e->type == SDL_CONTROLLERBUTTONDOWN) {
        SDL_GameController *c = SDL_GameControllerFromInstanceID(e->cbutton.which);
        dk_kind = c ? dk_pad_kind(c) : 1;
        return dk_button(e->cbutton.button, dk_kind == 3);
    }
    if (e->type == SDL_CONTROLLERAXISMOTION) {
        int ax = e->caxis.axis, v = e->caxis.value;
        if (ax == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
            int was = r2;
            r2 = v > 16000;
            return r2 && !was ? A_SEARCH : A_NONE;
        }
        if (ax != SDL_CONTROLLER_AXIS_LEFTX && ax != SDL_CONTROLLER_AXIS_LEFTY) return A_NONE;
        int k = ax == SDL_CONTROLLER_AXIS_LEFTY, d = v < -16000 ? -1 : v > 16000 ? 1 : 0;
        if (d == stick[k]) return A_NONE;
        stick[k] = (signed char)d;
        if (!d) return A_NONE;
        SDL_GameController *c = SDL_GameControllerFromInstanceID(e->caxis.which);
        dk_kind = c ? dk_pad_kind(c) : 1;
        return k ? (d < 0 ? A_UP : A_DOWN) : (d < 0 ? A_LEFT : A_RIGHT);
    }
    return A_NONE;
}
