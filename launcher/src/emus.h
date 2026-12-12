/*
 * Newer consoles on a computer: separate emulators (Dolphin, PCSX2, ...) the
 * desktop app finds and starts. Included by desktop.h only. Ember doesn't
 * bring these along; emulators.cfg lists them. An emulator that was never used
 * gets a first controller setup (see dk_emu_defaults); later settings are its own.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef _WIN32
#include <fnmatch.h>           /* Windows: in platform-win32.h */
#endif
#ifdef __APPLE__
#include <sys/sysctl.h>
#endif

#define MAX_EMUS 32
typedef struct {
    char id[32], name[40], progs[160], flatpak[64], args[256], site[96], needs[128];
    int weight;
    /* where it was found; "" = not found */
    char path[PATH_LEN];
    int is_flatpak;
} Emu;
static Emu dk_emus[MAX_EMUS];
static int dk_nemus, emu_sel, emu_top;

static void dk_emus_read(const char *file) {
    FILE *f = fopen(file, "r");
    if (!f) return;
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        trim(line);
        if (!*line || *line == '#') continue;
        /* fields may be empty, so not strtok */
        char *p[8] = {0}, *c = line;
        int np = 0;
        while (np < 8) {
            p[np++] = c;
            char *bar = strchr(c, '|');
            if (!bar) break;
            *bar = 0;
            c = bar + 1;
        }
        if (np < 5) continue;
        for (int i = 0; i < np; i++) trim(p[i]);
        if (!p[0][0]) continue;
        int k = 0;
        while (k < dk_nemus && strcmp(dk_emus[k].id, p[0])) k++;
        if (k == MAX_EMUS) continue;
        if (k == dk_nemus) dk_nemus++;
        Emu *e = &dk_emus[k];
        memset(e, 0, sizeof *e);
        snprintf(e->id, sizeof e->id, "%s", p[0]);
        snprintf(e->name, sizeof e->name, "%s", p[1]);
        snprintf(e->progs, sizeof e->progs, "%s", p[2]);
        snprintf(e->flatpak, sizeof e->flatpak, "%s", strcmp(p[3], "-") ? p[3] : "");
        snprintf(e->args, sizeof e->args, "%s", p[4]);
        if (np > 5) snprintf(e->site, sizeof e->site, "%s", p[5]);
        if (np > 6) snprintf(e->needs, sizeof e->needs, "%s", p[6]);
        e->weight = np > 7 ? atoi(p[7]) : 1;
    }
    fclose(f);
}

static int dk_is_app(const System *s) { return !strncmp(s->core, "app:", 4); }
static Emu *dk_emu(const System *s) {
    if (!dk_is_app(s)) return NULL;
    for (int i = 0; i < dk_nemus; i++) if (!strcmp(dk_emus[i].id, s->core + 4)) return &dk_emus[i];
    return NULL;
}

/* a program in dir (and one folder down) whose name matches; the last in the
   alphabet when there are several, usually the newest version */
static int dk_emu_in(const char *dir, const char *pat, int depth, char *out, size_t n) {
    DIR *d = opendir(dir);
    struct dirent *e;
    char best[256] = "", p[PATH_LEN + 300];
    struct stat st;
    int got = 0;
    if (!d) return 0;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (fnmatch(pat, e->d_name, FNM_CASEFOLD)) continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
#ifdef __APPLE__
        /* an app ("Dolphin.app", a folder): the program inside it */
        char inner[PATH_LEN];
        if (ext_is(e->d_name, "app")) {
            if (pf_app_program(p, inner, sizeof inner) && strverscmp(e->d_name, best) > 0) {
                snprintf(best, sizeof best, "%s", e->d_name);
                snprintf(out, n, "%s", inner);
                got = 1;
            }
            continue;
        }
#endif
        if (stat(p, &st) != 0 || !S_ISREG(st.st_mode)) continue;
        /* a downloaded AppImage usually isn't marked as a program yet */
        if (!pf_is_program(p) && !ext_is(p, "appimage")) continue;
        if (strverscmp(e->d_name, best) > 0) { snprintf(best, sizeof best, "%s", e->d_name); snprintf(out, n, "%s", p); got = 1; }
    }
    if (!got && depth == 0) {
        rewinddir(d);
        while (!got && (e = readdir(d))) {
            if (e->d_name[0] == '.' || ext_is(e->d_name, "app")) continue;     /* not inside other apps */
            snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
            if (stat(p, &st) == 0 && S_ISDIR(st.st_mode)) got = dk_emu_in(p, pat, 1, out, n);
        }
    }
    closedir(d);
    return got;
}

/* the names in emulators.cfg that are for this computer: on Windows only the
   *.exe ones, on a Mac the *.app ones and plain program names (Homebrew),
   on Linux all but those */
static int dk_prog_here(const char *t) {
#ifdef _WIN32
    return ext_is(t, "exe");
#elif defined(__APPLE__)
    return !ext_is(t, "exe") && !ext_is(t, "appimage");
#else
    return !ext_is(t, "exe") && !ext_is(t, "app");
#endif
}

#ifdef __APPLE__
/* whether this emulator has a Mac version at all (Xenia doesn't): one of its
   names is an .app. Its systems aren't offered where it hasn't */
static int dk_emu_exists_here(const Emu *e) {
    char progs[sizeof e->progs], *save = NULL;
    snprintf(progs, sizeof progs, "%s", e->progs);
    for (char *t = strtok_r(progs, " ", &save); t; t = strtok_r(NULL, " ", &save))
        if (ext_is(t, "app")) return 1;
    return 0;
}
#endif

static int dk_emu_find(Emu *e) {
    char progs[sizeof e->progs], *save = NULL, dirs[4][PATH_LEN + 16];
    const char *home = env_or("HOME", "");
    int nd = 0;
    e->path[0] = 0;
    e->is_flatpak = 0;
    snprintf(dirs[nd++], sizeof dirs[0], "%s/emulators", dk_roms_dir);
#ifdef _WIN32
    /* where installers put them (one folder down: "Dolphin-x64/Dolphin.exe");
       portable ones go in the emulators folder of the games */
    const char *wd[3] = {getenv("LOCALAPPDATA"), getenv("ProgramFiles"), getenv("ProgramFiles(x86)")};
    for (int i = 0; i < 3; i++) if (wd[i] && *wd[i]) snprintf(dirs[nd++], sizeof dirs[0], i ? "%s" : "%s/Programs", wd[i]);
    (void)home;
#elif defined(__APPLE__)
    snprintf(dirs[nd++], sizeof dirs[0], "/Applications");
    snprintf(dirs[nd++], sizeof dirs[0], "%s/Applications", home);
#else
    snprintf(dirs[nd++], sizeof dirs[0], "%s/Applications", home);
    snprintf(dirs[nd++], sizeof dirs[0], "%s/AppImages", home);
#endif
    snprintf(progs, sizeof progs, "%s", e->progs);
    for (char *t = strtok_r(progs, " ", &save); t; t = strtok_r(NULL, " ", &save)) {
        if (!dk_prog_here(t)) continue;
        for (int i = 0; i < nd; i++) if (dk_emu_in(dirs[i], t, 0, e->path, sizeof e->path)) return 1;
        if (!strpbrk(t, "*?[") && dk_host_which(t, e->path, sizeof e->path)) return 1;
    }
    e->path[0] = 0;
#if defined(_WIN32) || defined(__APPLE__)
    return 0;                               /* no Flatpak */
#endif
    /* the Flatpak: how most people install emulators on SteamOS and Bazzite */
    if (dk_flatpak_has(e->flatpak) && dk_host_which("flatpak", e->path, sizeof e->path)) return e->is_flatpak = 1;
    e->path[0] = 0;
    return 0;
}

static void dk_emus_load(void) {
    char p[PATH_LEN + 64];
    dk_emus_read(dk_share("emulators.cfg"));
    snprintf(p, sizeof p, "%s/ember/emulators.cfg", dk_data_dir);
    dk_emus_read(p);
}

/* the user's own consoles: added to ours in one list, which the helpers read too */
static void dk_systems_merge(void) {
    char mine[PATH_LEN + 64], all[PATH_LEN + 64], buf[4096];
    size_t r;
    if (getenv("EMBER_SYSTEMS")) return;
    setenv("EMBER_SYSTEMS", dk_share("systems.cfg"), 1);
    snprintf(mine, sizeof mine, "%s/ember/systems.cfg", dk_data_dir);
    if (!file_exists(mine)) return;
    snprintf(all, sizeof all, "%s/ember/systems-all.cfg", dk_data_dir);
    FILE *o = fopen(all, "w");
    if (!o) return;
    const char *in[2] = {dk_share("systems.cfg"), mine};
    int ok = 1;
    for (int i = 0; i < 2; i++) {
        FILE *f = fopen(in[i], "r");
        if (!f) continue;
        while ((r = fread(buf, 1, sizeof buf, f)) > 0) ok &= fwrite(buf, 1, r, o) == r;
        fclose(f);
        fputc('\n', o);
    }
    if (fclose(o) == 0 && ok) setenv("EMBER_SYSTEMS", all, 1);
}

/* ---------- games that are a folder (PS3, PS4, Wii U) ---------- */
/* the file to start in it, or 0 */
static int dk_folder_game(const System *s, const char *dir, char *out, size_t n) {
    static const char *M[][3] = {
        {"ps3", "PS3_GAME/USRDIR/EBOOT.BIN", "USRDIR/EBOOT.BIN"}, {"ps4", "eboot.bin", NULL}, {"wiiu", "code/*.rpx", NULL}, {"xbox360", "default.xex", NULL},
    };
    for (size_t i = 0; i < sizeof M / sizeof *M; i++) {
        if (strcmp(M[i][0], s->id)) continue;
        for (int k = 1; k < 3 && M[i][k]; k++) {
            char p[PATH_LEN + 64];
            const char *star = strstr(M[i][k], "/*");
            if (!star) {
                snprintf(p, sizeof p, "%s/%s", dir, M[i][k]);
                if (file_exists(p)) { snprintf(out, n, "%s", p); return 1; }
                continue;
            }
            snprintf(p, sizeof p, "%s/%.*s", dir, (int)(star - M[i][k]), M[i][k]);
            DIR *d = opendir(p);
            struct dirent *e;
            int got = 0;
            while (d && !got && (e = readdir(d)))
                if (!fnmatch(star + 1, e->d_name, FNM_CASEFOLD)) { snprintf(out, n, "%s/%s", p, e->d_name); got = 1; }
            if (d) closedir(d);
            if (got) return 1;
        }
    }
    return 0;
}

/* ---------- starting one ---------- */
/* the command line of a game or emulator, kept here until it has started */
typedef struct {
    char *argv[48], *hostv[48];
    char log[PATH_LEN + 80], file[PATH_LEN * 2], fs[PATH_LEN * 2 + 32], expanded[PATH_LEN * 2], args[256];
} DkCmd;

/* from inside Ember's Flatpak: the same command, started on the computer
   through flatpak-spawn --host (desktop.h). Elsewhere g stays as it is */
static void dk_host_cmd(DkCmd *c, PfGame *g) {
#ifdef _WIN32
    (void)c; (void)g;
#else
    if (!dk_sandboxed()) return;
    int n = 0;
    c->hostv[n++] = "flatpak-spawn";
    c->hostv[n++] = "--host";
    c->hostv[n++] = (char *)dk_host_path(g->program ? g->program : g->argv[0]);
    for (int i = 1; g->argv[i] && n < 47; i++) c->hostv[n++] = (char *)dk_host_path(g->argv[i]);
    c->hostv[n] = NULL;
    g->program = NULL;                     /* flatpak-spawn from the PATH */
    g->argv = c->hostv;
#endif
}

/* how to start it (into c and g): its own process group, its output in
   logs/<id>.log. s and rom NULL: the emulator by itself */
static void dk_emu_cmd(const System *s, Emu *e, const char *rom, DkCmd *c, PfGame *g) {
    char dir[PATH_LEN * 2], id[PATH_LEN] = "", *save = NULL, *file = c->file, *fs = c->fs, *args = c->args, **argv = c->argv;
    int a = 0, bigpic = 0;
    snprintf(c->log, sizeof c->log, "%s/logs/%s.log", dk_data_dir, e->id);
    g->program = e->path;
    g->argv = argv;
    g->in_fd = -1;
    g->log = c->log;
    g->flags = PF_GROUP | PF_NO_INPUT;
    argv[a++] = e->path;
    if (rom) {
        snprintf(file, sizeof c->file, "%s", rom);
        dk_folder_game(s, rom, file, sizeof c->file);
        snprintf(dir, sizeof dir, "%s", file);
        char *sl = strrchr(dir, '/');
        if (sl) *sl = 0;
        if (strstr(e->args, "{id}")) {
            FILE *f = fopen(file, "r");
            if (f) { if (!fgets(id, sizeof id, f)) id[0] = 0; fclose(f); }
            trim(id);
            /* Steam Big Picture's file ("-gamepadui"): Steam's own address for it */
            bigpic = !strcmp(e->id, "steam") && id[0] == '-';
            if (id[0] == '-') id[0] = 0;
        }
    }
    if (e->is_flatpak) {
        argv[a++] = "run";
        if (rom && strcmp(e->id, "steam") && strcmp(e->id, "heroic")) {
            /* the game's own folder too, wherever it is */
            snprintf(fs, sizeof c->fs, "--filesystem=%s", dir);
            argv[a++] = fs;
            a = dk_flatpak_fs(argv, a, 20, 0);
        }
        argv[a++] = e->flatpak;
    }
    snprintf(args, sizeof c->args, "%s", rom ? e->args : "");
    for (char *t = strtok_r(args, " ", &save); t && a < 39; t = strtok_r(NULL, " ", &save)) {
        size_t l = strlen(t);
        char *id_pos = strstr(t, "{id}");
        if (id_pos && bigpic) argv[a++] = "steam://open/bigpicture";
        else if (id_pos) {
            snprintf(c->expanded, sizeof c->expanded, "%.*s%s%s", (int)(id_pos - t), t, id, id_pos + 4);
            argv[a++] = c->expanded;
        } else if (!strcmp(t, "{rom}")) argv[a++] = file;
        else if (!strcmp(t, "{full}")) argv[a++] = G.windowed ? "false" : "true";
        else if (!strncmp(t, "{fs:", 4) && l > 5 && t[l - 1] == '}') { if (!G.windowed) { t[l - 1] = 0; argv[a++] = t + 4; } }
        else argv[a++] = t;
    }
    argv[a] = NULL;
    dk_host_cmd(c, g);
}

/* ---------- Steam games: Steam starts them, Ember waits while they run ----------
   "steam steam://rungameid/N" hands the game to the Steam already running and
   ends at once, so Steam's own note of the game it runs (RunningAppID in
   registry.vdf, 0 when none) tells when the game started and ended. Started
   through Steam, a game has the overlay, Proton, Steam Input and its play time. */
static int dk_steam_running(void) {
    static const char *where[] = {".steam/registry.vdf", ".var/app/com.valvesoftware.Steam/.steam/registry.vdf"};
    for (int i = 0; i < 2; i++) {
        char p[PATH_LEN], line[256], v[32];
        snprintf(p, sizeof p, "%s/%s", env_or("HOME", ""), where[i]);
        FILE *f = fopen(p, "r");
        if (!f) continue;
        int id = -1;
        while (id < 0 && fgets(line, sizeof line, f)) if (steam_parse_kv(line, "RunningAppID", v, sizeof v)) id = atoi(v);
        fclose(f);
        if (id >= 0) return id;
    }
    return -1;                               /* not known: no waiting */
}
/* the Steam game's number, for a .steam file; 0 for none */
static int dk_steam_appid(const System *s, const char *rom) {
    char id[32] = "";
    if (!s || !rom || strcmp(s->core, "app:steam")) return 0;
    read_line(rom, id, sizeof id);
    return atoi(id);
}

/* waits for it to end; START + SELECT held for over a second closes it (it has
   its own ways too), or stops waiting for a Steam game. Returns 1 when we closed it */
static int dk_emu_wait(pf_pid pid, const Emu *e, int *code, int steam_app) {
    Uint32 held = 0, stop = 0, scan = 0, since = SDL_GetTicks();
    int started = 0;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    for (;;) {
        Uint32 now = SDL_GetTicks();
        if (pid > 0) {
            if (pf_done(pid, code)) {
                pid = 0;
                /* then the Steam game itself, as long as Steam says one runs */
                if (stop || steam_app <= 0 || dk_steam_running() < 0) break;
            }
        }
        if (pid == 0) {
            int run = dk_steam_running();
            if (run == steam_app) started = 1;
            /* it ended, or never began (2 minutes: Steam may update it first) */
            if ((started && run != steam_app) || (!started && now - since > 120000) || run < 0 || stop) break;
        }
        SDL_PumpEvents();
        SDL_GameControllerUpdate();
        if (!stop && SDL_HasEvent(SDL_QUIT)) { G.running = 0; held = now > 1300 ? now - 1300 : 1; }    /* Ember is asked to end: logging out */
        SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
        if (!scan || now - scan > 2000) { dk_open_pads(); scan = now ? now : 1; }
        int both = 0;
        for (int i = 0; i < MAX_PADS; i++)
            both |= dk_pads[i] && SDL_GameControllerGetButton(dk_pads[i], SDL_CONTROLLER_BUTTON_START) &&
                    SDL_GameControllerGetButton(dk_pads[i], SDL_CONTROLLER_BUTTON_BACK);
        if (!both && G.running) held = 0;
        else if (!held) held = now ? now : 1;
        if (!stop && held && now - held > 1200 && pid == 0) break;     /* Steam's game: Ember stops waiting */
        if (!stop && held && now - held > 1200) {
            stop = now ? now : 1;
            fprintf(stderr, "ember: closing %s\n", e->name);
            if (e->is_flatpak) {
                char *argv[] = {"flatpak-spawn", "--host", "flatpak", "kill", (char *)e->flatpak, NULL};
                cmd_capture(dk_sandboxed() ? argv : argv + 2, NULL, 0);
            }
            pf_stop(pid, 0);
        }
        if (stop && pid > 0 && now - stop > 8000) { pf_stop(pid, 1); stop = now; }
        SDL_Delay(pid ? 50 : 250);
    }
    if (stop && pid > 0) pf_stop(pid, 1);             /* nothing of it stays behind */
    dk_close_pads();
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
    return stop != 0;
}

/* ---------- first settings for an emulator that has none yet: controllers ---------- */
/* Only files that don't exist are written, so nobody's own settings change. (The
   one exception: Dolphin's controller name, as long as it is the one we wrote.) */
#ifdef _WIN32
/* Windows: rest as the Linux path ("PCSX2/inis/PCSX2.ini", "dolphin-emu/X.ini",
   "azahar-emu/qt-config.ini") -> where that emulator's Windows version keeps
   it: beside the program when it is a portable copy, else its user folder.
   GUESS from each project's documentation; not checked on Windows. */
static const char *dk_emu_conf(const Emu *e, char *out, size_t n, const char *rest) {
    char dir[PATH_LEN], mark[PATH_LEN + 32];
    const char *docs = pf_documents_dir(), *appdata = env_or("APPDATA", ""), *file = strchr(rest, '/');
    file = file ? file + 1 : rest;
    snprintf(dir, sizeof dir, "%s", e->path);
    char *sl = strrchr(dir, '/'), *bs = strrchr(dir, '\\');
    if (bs > sl) sl = bs;
    if (sl) *sl = 0;
#define DK_HAS(x) (snprintf(mark, sizeof mark, "%s/%s", dir, x), file_exists(mark))
    if (!strncmp(rest, "PCSX2/", 6)) {
        /* portable.ini (or .txt) beside it, else Documents\PCSX2 */
        if (DK_HAS("portable.ini") || DK_HAS("portable.txt")) snprintf(out, n, "%s/%s", dir, rest + 6);
        else snprintf(out, n, "%s/PCSX2/%s", docs, rest + 6);
    } else if (!strncmp(rest, "dolphin-emu/", 12)) {
        /* portable.txt: User\ beside it; else Documents\Dolphin Emulator when
           that exists (older versions), else %APPDATA%\Dolphin Emulator */
        char d[PATH_LEN + 32];
        snprintf(d, sizeof d, "%s/Dolphin Emulator", docs);
        if (DK_HAS("portable.txt")) snprintf(out, n, "%s/User/Config/%s", dir, file);
        else if (file_exists(d)) snprintf(out, n, "%s/Config/%s", d, file);
        else snprintf(out, n, "%s/Dolphin Emulator/Config/%s", appdata, file);
    } else if (!strncmp(rest, "azahar-emu/", 11)) {
        /* a "user" folder beside it: portable; else %APPDATA%\Azahar */
        if (DK_HAS("user")) snprintf(out, n, "%s/user/config/%s", dir, file);
        else snprintf(out, n, "%s/Azahar/config/%s", appdata, file);
    } else snprintf(out, n, "%s/%s", appdata, rest);
#undef DK_HAS
    return out;
}
#else
static const char *dk_emu_conf(const Emu *e, char *out, size_t n, const char *rest) {
    const char *home = env_or("HOME", "/tmp");
#ifdef __APPLE__
    /* their Mac versions keep settings in ~/Library/Application Support.
       Dolphin and PCSX2: as their guides say. Azahar: GUESS, as Citra had it */
    static const char *M[][2] = {{"dolphin-emu/", "Dolphin/Config/"}, {"PCSX2/", "PCSX2/"}, {"azahar-emu/", "Azahar/config/"}};
    for (size_t i = 0; i < sizeof M / sizeof *M; i++) {
        size_t l = strlen(M[i][0]);
        if (!strncmp(rest, M[i][0], l)) { snprintf(out, n, "%s/Library/Application Support/%s%s", home, M[i][1], rest + l); return out; }
    }
#endif
    if (e->is_flatpak) snprintf(out, n, "%s/.var/app/%s/config/%s", home, e->flatpak, rest);
    else {
        const char *x = getenv("XDG_CONFIG_HOME");
        if (x && *x) snprintf(out, n, "%s/%s", x, rest);
        else snprintf(out, n, "%s/.config/%s", home, rest);
    }
    return out;
}
#endif
static FILE *dk_emu_new(const char *file) {
    char dir[PATH_LEN];
    if (file_exists(file)) return NULL;
    snprintf(dir, sizeof dir, "%s", file);
    char *sl = strrchr(dir, '/');
    if (sl) { *sl = 0; dk_mkdirs(dir); }
    return fopen(file, "w");
}

static void dk_defaults_pcsx2(const Emu *e) {
    static const char *B[][3] = {
        {"Up", "DPadUp", "Up"}, {"Right", "DPadRight", "Right"}, {"Down", "DPadDown", "Down"}, {"Left", "DPadLeft", "Left"},
        {"Triangle", "FaceNorth", "I"}, {"Circle", "FaceEast", "L"}, {"Cross", "FaceSouth", "K"}, {"Square", "FaceWest", "J"},
        {"Select", "Back", "Backspace"}, {"Start", "Start", "Return"}, {"L1", "LeftShoulder", "Q"}, {"L2", "+LeftTrigger", "1"},
        {"R1", "RightShoulder", "E"}, {"R2", "+RightTrigger", "3"}, {"L3", "LeftStick", "2"}, {"R3", "RightStick", "4"},
        {"LUp", "-LeftY", "W"}, {"LRight", "+LeftX", "D"}, {"LDown", "+LeftY", "S"}, {"LLeft", "-LeftX", "A"},
        {"RUp", "-RightY", "T"}, {"RRight", "+RightX", "H"}, {"RDown", "+RightY", "G"}, {"RLeft", "-RightX", "F"},
        {"LargeMotor", "LargeMotor", NULL}, {"SmallMotor", "SmallMotor", NULL},
    };
    char p[PATH_LEN];
    FILE *f = dk_emu_new(dk_emu_conf(e, p, sizeof p, "PCSX2/inis/PCSX2.ini"));
    if (!f) return;
    /* (a whole file: PCSX2 skips its first-run questions, the BIOS is looked for
       in Ember's bios folder) */
    fprintf(f, "[UI]\nSettingsVersion = 1\nSetupWizardIncomplete = false\nConfirmShutdown = false\n\n"
               "[Folders]\nBios = %s\n\n[EmuCore]\nEnableFastBoot = true\n\n"
               "[InputSources]\nKeyboard = true\nMouse = true\nSDL = true\nSDLControllerEnhancedMode = true\nSDLPS5PlayerLED = true\n\n"
               "[Hotkeys]\nToggleFullscreen = Keyboard/Alt & Keyboard/Return\nOpenPauseMenu = Keyboard/Escape\n"
               "OpenPauseMenu = SDL-0/Guide\nScreenshot = Keyboard/F8\nSaveStateToSlot = Keyboard/F1\nLoadStateFromSlot = Keyboard/F3\n"
               "ToggleTurbo = Keyboard/Tab\n\n", dk_bios_dir());
    for (int pad = 0; pad < 2; pad++) {
        fprintf(f, "[Pad%d]\nType = DualShock2\n", pad + 1);
        for (size_t i = 0; i < sizeof B / sizeof *B; i++) {
            fprintf(f, "%s = SDL-%d/%s\n", B[i][0], pad, B[i][1]);
            if (!pad && B[i][2]) fprintf(f, "%s = Keyboard/%s\n", B[i][0], B[i][2]);
        }
        fputc('\n', f);
    }
    fclose(f);
}

static void dk_defaults_azahar(const Emu *e) {
    static const struct { const char *k; int b; } B[] = {        /* by place, as on a 3DS */
        {"a", 1}, {"b", 0}, {"x", 3}, {"y", 2}, {"up", 11}, {"down", 12}, {"left", 13}, {"right", 14}, {"l", 9}, {"r", 10},
        {"start", 6}, {"select", 4}, {"home", 5},
    };
    char p[PATH_LEN];
    if (!dk_pads[0]) return;                     /* else its keyboard setup stays */
    FILE *f = dk_emu_new(dk_emu_conf(e, p, sizeof p, "azahar-emu/qt-config.ini"));
    if (!f) return;
#define AZ(key, ...) (fprintf(f, "profiles\\1\\%s\\default=false\nprofiles\\1\\%s=\"", key, key), fprintf(f, __VA_ARGS__), fputs("\"\n", f))
    fputs("[Controls]\nprofile=0\nprofile\\default=true\nprofiles\\1\\input_maptype=2\nprofiles\\1\\input_maptype\\default=false\n", f);
    for (size_t i = 0; i < sizeof B / sizeof *B; i++) {
        char k[32];
        snprintf(k, sizeof k, "button_%s", B[i].k);
        AZ(k, "api:controller,button:%d,engine:sdl,guid:0,maptype:all,port:0", B[i].b);
    }
    AZ("button_zl", "api:controller,axis:4,direction:+,engine:sdl,guid:0,maptype:all,port:0,threshold:0.5");
    AZ("button_zr", "api:controller,axis:5,direction:+,engine:sdl,guid:0,maptype:all,port:0,threshold:0.5");
    AZ("circle_pad", "api:controller,axis_x:0,axis_y:1,engine:sdl,guid:0,maptype:all,port:0");
    AZ("c_stick", "api:controller,axis_x:2,axis_y:3,engine:sdl,guid:0,maptype:all,port:0");
#undef AZ
    fputs("profiles\\1\\name=Ember\nprofiles\\1\\name\\default=false\nprofiles\\size=1\n", f);
    fclose(f);
}

static void dk_dolphin_stick(FILE *f, const char *group, const char *stick) {
    fprintf(f, "%s/Up = `%s Y+`\n%s/Down = `%s Y-`\n%s/Left = `%s X-`\n%s/Right = `%s X+`\n", group, stick, group, stick, group, stick, group, stick);
}
static void dk_defaults_dolphin(const Emu *e) {
    char p[PATH_LEN], mark[PATH_LEN + 64], old[128] = "", dev[128];
    static const char *FILES[] = {"dolphin-emu/GCPadNew.ini", "dolphin-emu/WiimoteNew.ini"};
    FILE *f = dk_emu_new(dk_emu_conf(e, p, sizeof p, "dolphin-emu/Dolphin.ini"));
    if (f) {                                     /* no questions at the first start */
        fputs("[Analytics]\nEnabled = False\nPermissionAsked = True\n[Interface]\nConfirmStop = False\n", f);
        fclose(f);
    }
    const char *name = dk_pads[0] ? SDL_GameControllerName(dk_pads[0]) : NULL;
    if (!name) return;
    snprintf(dev, sizeof dev, "SDL/0/%s", name);
    snprintf(mark, sizeof mark, "%s/ember/dolphin-controller", dk_data_dir);
    read_line(mark, old, sizeof old);
    for (int k = 0; k < 2; k++) {
        dk_emu_conf(e, p, sizeof p, FILES[k]);
        if (file_exists(p)) {
            /* another controller than last time: only our own line is changed */
            if (!old[0] || !strcmp(old, dev)) continue;
            char want[160], line[1024], tmp[PATH_LEN + 8];
            snprintf(want, sizeof want, "Device = %s", old);
            snprintf(tmp, sizeof tmp, "%s.new", p);
            FILE *in = fopen(p, "r"), *o = fopen(tmp, "w");
            int ok = in && o;
            while (ok && fgets(line, sizeof line, in)) {
                int end = (int)strcspn(line, "\r\n");
                if (end == (int)strlen(want) && !strncmp(line, want, (size_t)end)) ok = fprintf(o, "Device = %s\n", dev) > 0;
                else ok = fputs(line, o) >= 0;
            }
            if (in) fclose(in);
            if (o && fclose(o) != 0) ok = 0;
            if (ok) ok = rename(tmp, p) == 0;
            if (!ok) unlink(tmp);
            continue;
        }
        if (!(f = dk_emu_new(p))) continue;
        if (k == 0) {
            fprintf(f, "[GCPad1]\nDevice = %s\nButtons/A = `Button S`\nButtons/B = `Button W`\nButtons/X = `Button E`\nButtons/Y = `Button N`\n"
                       "Buttons/Z = `Shoulder R`\nButtons/Start = `Start`\n", dev);
            dk_dolphin_stick(f, "Main Stick", "Left");
            dk_dolphin_stick(f, "C-Stick", "Right");
            fputs("Triggers/L = `Trigger L`\nTriggers/R = `Trigger R`\nTriggers/L-Analog = `Trigger L`\nTriggers/R-Analog = `Trigger R`\n"
                  "D-Pad/Up = `Pad N`\nD-Pad/Down = `Pad S`\nD-Pad/Left = `Pad W`\nD-Pad/Right = `Pad E`\nRumble/Motor = `Motor L` | `Motor R`\n", f);
        } else {
            /* a Wii Remote and Nunchuk: the right stick points, its button shakes */
            fprintf(f, "[Wiimote1]\nSource = 1\nDevice = %s\nButtons/A = `Button S`\nButtons/B = `Trigger R`\nButtons/1 = `Button W`\nButtons/2 = `Button N`\n"
                       "Buttons/- = `Back`\nButtons/+ = `Start`\nButtons/Home = `Guide`\nD-Pad/Up = `Pad N`\nD-Pad/Down = `Pad S`\nD-Pad/Left = `Pad W`\n"
                       "D-Pad/Right = `Pad E`\nShake/X = `Thumb R`\nShake/Y = `Thumb R`\nShake/Z = `Thumb R`\n", dev);
            dk_dolphin_stick(f, "IR", "Right");
            fputs("Extension = Nunchuk\nNunchuk/Buttons/C = `Shoulder L`\nNunchuk/Buttons/Z = `Trigger L`\n", f);
            dk_dolphin_stick(f, "Nunchuk/Stick", "Left");
            fputs("Nunchuk/Shake/X = `Thumb L`\nNunchuk/Shake/Y = `Thumb L`\nNunchuk/Shake/Z = `Thumb L`\nRumble/Motor = `Motor L` | `Motor R`\n", f);
        }
        fclose(f);
    }
    if (strcmp(old, dev) && (f = fopen(mark, "w"))) { fprintf(f, "%s\n", dev); fclose(f); }
}

static void dk_emu_defaults(const Emu *e) {
    if (!strcmp(e->id, "pcsx2")) dk_defaults_pcsx2(e);
    else if (!strcmp(e->id, "azahar")) dk_defaults_azahar(e);
    else if (!strcmp(e->id, "dolphin")) dk_defaults_dolphin(e);
}

/* an AppImage fresh from the download isn't marked as a program */
static int dk_emu_ready(Emu *e) {
    char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/logs", dk_data_dir);
    dk_mkdirs(p);
    if (!dk_emu_find(e)) return 0;
#ifndef _WIN32
    if (!dk_host_runnable(e->path)) chmod(e->path, 0755);
    if (!dk_host_runnable(e->path)) return 0;
#endif
    dk_emu_defaults(e);
    return 1;
}

/* code: its exit code, -1 when it didn't end by itself (a crash), 127 when it
   could not be started */
static void dk_emu_done(const Emu *e, int closed, int code) {
    char m[200];
    if (closed || code == 0) return;
    if (code == 127) snprintf(m, sizeof m, "%s could not be started", e->name);
#ifdef __APPLE__
    /* macOS stops a downloaded app it hasn't been allowed to open yet */
    else if (code < 0) snprintf(m, sizeof m, "%s stopped. If macOS blocked it, open it once from Finder, then try again", e->name);
#endif
    else snprintf(m, sizeof m, "%s closed with an error (see logs/%s.log in Ember's folder)", e->name, e->id);
    toast(m);
    G.toast_until = SDL_GetTicks() + 6000;
}

/* ---------- how strong this computer is: 1 weak graphics, 2, 3 strong ---------- */
#ifdef __APPLE__
static long long dk_sysctl(const char *name) {
    long long v = 0;
    size_t len = sizeof v;
    if (sysctlbyname(name, &v, &len, NULL, 0) != 0) return 0;
    return len == sizeof(int) ? *(int *)&v : v;
}
/* GUESS, to tune on real Macs. Apple chips (also when Ember's Intel half
   runs under Rosetta): the plain M1-M4 with 8 GB are 2, the Pro, Max and
   Ultra chips (6 or more fast cores) or 16 GB and more are 3. Intel Macs:
   the Mac Pro and iMac Pro are 3; a MacBook Pro or iMac with 6 or more cores
   usually has an AMD graphics chip, 2; the rest (Air, mini, 13-inch) have
   Intel graphics only, 1 */
static int dk_mac_power(void) {
    long long gb = dk_sysctl("hw.memsize") >> 30;
    if (dk_sysctl("hw.optional.arm64") || dk_sysctl("sysctl.proc_translated")) {
        long long fast = dk_sysctl("hw.perflevel0.physicalcpu");
        if (!fast) fast = dk_sysctl("hw.physicalcpu") / 2;
        return fast >= 6 || gb >= 16 ? 3 : 2;
    }
    char model[64] = "";
    size_t len = sizeof model - 1;
    if (sysctlbyname("hw.model", model, &len, NULL, 0) != 0) model[0] = 0;
    if (!strncmp(model, "MacPro", 6) || !strncmp(model, "iMacPro", 7)) return 3;
    if ((!strncmp(model, "MacBookPro", 10) || !strncmp(model, "iMac", 4)) && dk_sysctl("hw.physicalcpu") >= 6) return 2;
    return 1;
}
#endif
static int dk_power(void);

/* Consoles this computer can't run aren't offered at all (Wilson's rule for
   every device): on a Mac, those whose emulator has no Mac version (Xbox 360,
   GOG's Linux games) or wants more than this Mac has (weight in
   emulators.cfg). EMBER_SHOW_ALL=1 offers them anyway, for testing. Linux
   still offers them, with "may be slow here" in Settings > Emulators */
static void dk_gate_systems(void) {
#ifdef __APPLE__
    if (getenv("EMBER_SHOW_ALL") && *getenv("EMBER_SHOW_ALL") == '1') return;
    int k = 0;
    for (int i = 0; i < G.nsys; i++) {
        Emu *e = dk_emu(&G.systems[i]);
        if (e && (!dk_emu_exists_here(e) || e->weight > dk_power())) {
            fprintf(stderr, "ember: %s not offered on this Mac (%s)\n", G.systems[i].name, dk_emu_exists_here(e) ? "too heavy" : "no Mac version");
            continue;
        }
        if (k != i) G.systems[k] = G.systems[i];
        k++;
    }
    G.nsys = k;
    k = 0;
    for (int i = 0; i < dk_nemus; i++) {
        if (!dk_emu_exists_here(&dk_emus[i]) || dk_emus[i].weight > dk_power()) continue;
        if (k != i) dk_emus[k] = dk_emus[i];
        k++;
    }
    dk_nemus = k;
#endif
}
static int dk_power(void) {
    static int power;
    if (power) return power;
#ifdef _WIN32
    return power = 3;                    /* GUESS: no /sys to look at; no warnings rather than wrong ones */
#elif defined(__APPLE__)
    return power = dk_mac_power();
#endif
    glob_t g;
    int best = 1;
    if (glob("/sys/class/drm/card[0-9]", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            char p[PATH_LEN], v[32] = "", d[32] = "", m[32] = "";
            snprintf(p, sizeof p, "%s/device/vendor", g.gl_pathv[i]);
            read_line(p, v, sizeof v);
            snprintf(p, sizeof p, "%s/device/device", g.gl_pathv[i]);
            read_line(p, d, sizeof d);
            snprintf(p, sizeof p, "%s/device/mem_info_vram_total", g.gl_pathv[i]);
            read_line(p, m, sizeof m);
            int k = 1;
            if (!strcmp(v, "0x10de")) k = 3;
            else if (!strcmp(v, "0x1002")) k = strtoull(m, NULL, 10) >= 3500000000ULL ? 3 : 2;
            else if (!strcmp(v, "0x8086") && (!strncmp(d, "0x56", 4) || !strncmp(d, "0xe2", 4))) k = 3;   /* Arc cards */
            if (k > best) best = k;
        }
        globfree(&g);
    }
    if (best == 3 && sysconf(_SC_NPROCESSORS_ONLN) < 8) best = 2;
    return power = best;
}

/* ---------- installing one from Flathub ----------
   On SteamOS and Bazzite the system can't be changed, and emulators come as
   Flatpaks: A on one that isn't installed installs its Flatpak for this user
   (no password; Flathub added for this user first if it isn't there). */
static int dk_can_flatpak(const Emu *e) {
#ifdef _WIN32
    (void)e;
    return 0;
#else
    char p[PATH_LEN];
    return e->flatpak[0] && dk_host_which("flatpak", p, sizeof p);
#endif
}
static pf_pid dk_install_pid;
static char dk_installing[40];
static void dk_emu_install(const Emu *e) {
    if (dk_install_pid > 0) { toast("One moment: another emulator is being installed"); return; }
    char *argv[] = {"flatpak-spawn", "--host", "sh", "-c",
                    "flatpak remote-add --user --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo &&"
                    " flatpak install --user -y --noninteractive flathub \"$0\"", (char *)e->flatpak, NULL};
    char log[PATH_LEN + 32];
    snprintf(log, sizeof log, "%s/logs/install.log", dk_data_dir);
    PfGame g = {NULL, dk_sandboxed() ? argv : argv + 2, -1, log, PF_NO_INPUT};
    pf_pid pid = pf_spawn_game(&g);
    if (pid <= 0) { toast("Could not start the installation"); return; }
    dk_install_pid = pid;
    snprintf(dk_installing, sizeof dk_installing, "%s", e->name);
    char m[120];
    snprintf(m, sizeof m, "Installing %s from Flathub. It says Ready here when done.", e->name);
    toast(m);
    G.toast_until = SDL_GetTicks() + 5000;
}
/* while the Emulators page is open: the installation's end, and a fresh look now and then */
static void dk_emus_tick(void) {
    static Uint32 next;
    int st = -1;
    if (dk_install_pid > 0 && pf_done(dk_install_pid, &st)) {
        char m[160];
        dk_install_pid = 0;
        if (st == 0) snprintf(m, sizeof m, "%s is installed", dk_installing);
        else snprintf(m, sizeof m, "%s could not be installed (see logs/install.log in Ember's folder)", dk_installing);
        toast(m);
        G.toast_until = SDL_GetTicks() + 6000;
        next = 0;
    }
    if (next && !SDL_TICKS_PASSED(SDL_GetTicks(), next)) return;
    for (int i = 0; i < dk_nemus; i++) dk_emu_find(&dk_emus[i]);
    next = SDL_GetTicks() + 4000;
}

/* in Steam's Game Mode (gamescope): no browser to open a website in */
static int dk_game_mode(void);

/* ---------- Settings > Library > Emulators ---------- */
static void emus_open(void) {
    for (int i = 0; i < dk_nemus; i++) dk_emu_find(&dk_emus[i]);
    emu_sel = emu_top = 0;
}
static void draw_emus(void) {
    dk_emus_tick();
    draw_header("Emulators");
    int rows = 6, row_h = 54, y0 = 58;
    if (emu_sel < emu_top) emu_top = emu_sel;
    if (emu_sel >= emu_top + rows) emu_top = emu_sel - rows + 1;
    for (int r = 0; r < rows && emu_top + r < dk_nemus; r++) {
        int i = emu_top + r, y = y0 + r * row_h, sel = i == emu_sel;
        Emu *e = &dk_emus[i];
        char who[160] = "";
        for (int k = 0; k < G.nsys; k++) {
            if (dk_emu(&G.systems[k]) != e) continue;
            size_t l = strlen(who);
            snprintf(who + l, sizeof who - l, "%s%s", l ? ", " : "", G.systems[k].name);
        }
        fill_round(12, y, SCREEN_W - 28, 46, 12, sel ? C_ACCENT : C_PANEL);
        draw_text(G.f_med, e->name, 30, y + 9, sel ? C_DARK : C_TEXT, 0, 130);
        draw_text(G.f_small, who, 170, y + 13, sel ? C_DARK : C_DIM, 0, 250);
        const char *how = e->is_flatpak ? "f" : "";
        char st[64];
        if (dk_install_pid > 0 && !strcmp(dk_installing, e->name) && !e->path[0]) snprintf(st, sizeof st, "Installing...");
        else if (!e->path[0]) snprintf(st, sizeof st, "Not installed");
        else if (*how) snprintf(st, sizeof st, "%s (Flatpak)", e->weight > dk_power() ? "May be slow here" : "Ready");
        else snprintf(st, sizeof st, "%s", e->weight > dk_power() ? "Ready, may be slow here" : "Ready");
        draw_text(G.f_small, st,
                  SCREEN_W - 34, y + 13, sel ? C_DARK : e->path[0] ? C_ACCENT2 : C_DIM, 2, 260);
    }
    if (dk_nemus > rows) {
        int track = rows * row_h - 8, bar = track * rows / dk_nemus;
        fill_round(SCREEN_W - 10, y0, 4, track, 2, C_PANEL);
        fill_round(SCREEN_W - 10, y0 + (track - bar) * emu_top / (dk_nemus - rows), 4, bar, 2, C_ACCENT2);
    }
    if (dk_nemus) {
        Emu *e = &dk_emus[emu_sel];
        char n[200] = "";
        if (e->needs[0]) snprintf(n, sizeof n, "Needs: %s", e->needs);
        else if (e->weight > dk_power()) snprintf(n, sizeof n, "Wants a stronger graphics card than this computer seems to have");
        if (n[0]) draw_text(G.f_small, n, SCREEN_W / 2, y0 + rows * row_h + 4, C_ACCENT2, 1, SCREEN_W - 40);
        draw_text(G.f_small, dk_can_flatpak(e) ? "Install its Flatpak with A, or put its AppImage in the emulators folder of your games"
                                               : "Install it, or put its AppImage in the emulators folder of your games",
                  SCREEN_W / 2, y0 + rows * row_h + 28, C_DIM, 1, SCREEN_W - 40);
        draw_footer(e->path[0] ? "A  open it to set it up     B  back" : dk_can_flatpak(e) ? "A  install from Flathub     B  back" : "A  open its website     B  back");
    }
}
static void music_stop(void);
static void preview_stop(void);
static void video_down(void);
static int video_up(void);
static void close_pads(void);
static void open_pads(void);
static void emus_handle(enum Action a) {
    if (a == A_BACK) { G.screen = SCR_SETTINGS; return; }
    if (!dk_nemus) return;
    if (a == A_UP) emu_sel = (emu_sel + dk_nemus - 1) % dk_nemus;
    if (a == A_DOWN) emu_sel = (emu_sel + 1) % dk_nemus;
    if (a != A_OK) return;
    Emu *e = &dk_emus[emu_sel];
    if (!dk_emu_ready(e)) {
        if (dk_can_flatpak(e)) { dk_emu_install(e); return; }
        if (strncmp(e->site, "https://", 8)) { toast("Not installed"); return; }
        char m[160];
        if (dk_game_mode()) {
            snprintf(m, sizeof m, "Get it at %s (in Desktop Mode)", e->site + 8);
            toast(m);
            G.toast_until = SDL_GetTicks() + 6000;
            return;
        }
        pf_open_url(e->site);
        snprintf(m, sizeof m, "Opening %s", e->site + 8);
        toast(m);
        return;
    }
    music_stop();
    preview_stop();
    video_down();
    close_pads();
    DkCmd c;
    PfGame g;
    dk_emu_cmd(NULL, e, NULL, &c, &g);
    pf_pid pid = pf_spawn_game(&g);
    int code = 127, closed = pid > 0 ? dk_emu_wait(pid, e, &code, 0) : 0;
    if (!G.running) return;
    if (video_up() != 0) { G.running = 0; return; }
    open_pads();
    G.held = A_NONE;
    dk_emu_done(e, closed, code);
}
