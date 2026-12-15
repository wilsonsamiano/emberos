/*
 * Choosing the emulator: which libretro core (or, in the desktop app, which
 * separate emulator) plays a console's games, for one game or for all of a
 * console's games. Included by main.c.
 *
 * The game menu's "Emulator" row: LEFT/RIGHT picks one for this game, A makes
 * the one shown the default for every game of that console. Saved as the
 * game's "core" setting in games.txt and as ember/core/<console> in the data
 * folder. Nothing chosen: "Automatic", the console's own core (systems.cfg),
 * or on a computer a better one when it is installed (desktop.h, dk_core).
 *
 * Only cores this device can run are offered: each has a weight, and a device
 * a level (an RG34XX-class handheld 0, a computer 1 to 3 by its graphics, as
 * emulators.cfg weighs the separate emulators). A choice saved on a stronger
 * device (games.txt synced from a PC) is not used on a weaker one: the game
 * starts with the automatic one there. EMBER_SHOW_ALL=1 offers everything
 * installed, for testing.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

/* weight: 0 runs well on an H700 handheld, 1 any computer, 2 a graphics card
   helps, 3 a strong computer. lib: the core's own name, as RetroArch shows it
   and names its remap folder. "app:<id>" entries are emulators.cfg's programs
   (desktop app only), weighed by that file. */
static const struct { const char *ids, *core, *lib; int weight; } CORE_OPTS[] = {
    {" gb gbc ", "gambatte", "Gambatte", 0},
    {" gb gbc gba ", "mgba", "mGBA", 0},
    {" gb gbc ", "sameboy", "SameBoy", 1},
    {" gb gbc ", "gearboy", "Gearboy", 0},
    {" gba ", "gpsp", "gpSP", 0},
    {" gba ", "vba_next", "VBA Next", 0},
    {" gba gb gbc ", "vbam", "VBA-M", 1},
    {" nes ", "fceumm", "FCEUmm", 0},
    {" nes ", "nestopia", "Nestopia", 0},
    {" nes ", "quicknes", "QuickNES", 0},
    {" nes ", "mesen", "Mesen", 1},
    {" snes ", "snes9x2010", "Snes9x 2010", 0},
    {" snes ", "snes9x2005", "Snes9x 2005", 0},
    {" snes ", "snes9x", "Snes9x", 1},
    {" snes ", "mesen-s", "Mesen-S", 1},
    {" snes ", "bsnes", "bsnes", 2},
    {" md sms gg sg1000 segacd ", "genesis_plus_gx", "Genesis Plus GX", 0},
    {" md sms gg sg1000 segacd sega32x ", "picodrive", "PicoDrive", 0},
    {" sms gg sg1000 ", "gearsystem", "Gearsystem", 0},
    {" md ", "blastem", "BlastEm", 1},
    {" psx ", "pcsx_rearmed", "PCSX-ReARMed", 0},
    {" psx ", "swanstation", "SwanStation", 1},
    {" psx ", "mednafen_psx", "Beetle PSX", 1},
    {" psx ", "mednafen_psx_hw", "Beetle PSX HW", 2},
    {" n64 ", "mupen64plus_next", "Mupen64Plus-Next", 0},
    {" n64 ", "parallel_n64", "ParaLLEl N64", 1},
    {" nds ", "desmume2015", "DeSmuME 2015", 0},
    {" nds ", "melondsds", "melonDS DS", 1},
    {" nds ", "melonds", "melonDS", 1},
    {" nds ", "desmume", "DeSmuME", 1},
    {" virtualboy ", "mednafen_vb", "Beetle VB", 0},
    {" psp ", "ppsspp", "PPSSPP", 0},
    {" dreamcast naomi ", "flycast", "Flycast", 0},
    {" fbneo neogeo mame ", "fbneo", "FinalBurn Neo", 0},
    {" mame fbneo neogeo ", "mame2003_plus", "MAME 2003-Plus", 0},
    {" mame fbneo ", "mame2003", "MAME 2003 (0.78)", 0},
    {" mame fbneo ", "mame2010", "MAME 2010", 1},
    {" mame fbneo ", "mame", "MAME", 2},
    {" neogeo ", "geolith", "Geolith", 1},
    {" pcengine pcenginecd ", "mednafen_pce_fast", "Beetle PCE Fast", 0},
    {" pcengine pcenginecd ", "mednafen_pce", "Beetle PCE", 1},
    {" pcengine pcenginecd ", "mednafen_supergrafx", "Beetle SuperGrafx", 0},
    {" ngp ngpc ", "mednafen_ngp", "Beetle NeoPop", 0},
    {" ngp ngpc ", "race", "RACE", 0},
    {" wswan wswanc ", "mednafen_wswan", "Beetle WonderSwan", 0},
    {" atari2600 ", "stella2014", "Stella 2014", 0},
    {" atari2600 ", "stella", "Stella", 1},
    {" atari7800 ", "prosystem", "ProSystem", 0},
    {" lynx ", "handy", "Handy", 0},
    {" lynx ", "mednafen_lynx", "Beetle Lynx", 1},
    {" msx ", "bluemsx", "blueMSX", 0},
    {" msx ", "fmsx", "fMSX", 0},
    /* more consoles and computers (Dec 2026) */
    {" supergrafx pcengine ", "mednafen_supergrafx", "Beetle SuperGrafx", 0},
    {" neogeocd ", "neocd", "NeoCD", 0},
    {" pokemini ", "pokemini", "PokeMini", 0},
    {" gameandwatch ", "gw", "Game & Watch", 0},
    {" supervision ", "potator", "Potator", 0},
    {" colecovision ", "gearcoleco", "Gearcoleco", 0},
    {" colecovision ", "bluemsx", "blueMSX", 0},
    {" intellivision ", "freeintv", "FreeIntv", 0},
    {" vectrex ", "vecx", "VecX", 0},
    {" odyssey2 ", "o2em", "O2EM", 0},
    {" channelf ", "freechaf", "FreeChaF", 0},
    {" atari5200 atari800 ", "atari800", "Atari800", 0},
    {" 3do ", "opera", "Opera", 0},
    {" c64 ", "vice_x64", "VICE x64", 0},
    {" c64 ", "vice_x64sc", "VICE x64sc", 1},
    {" amiga ", "puae", "PUAE", 0},
    {" amstradcpc ", "cap32", "cap32", 0},
    {" zxspectrum ", "fuse", "Fuse", 0},
    {" x68000 ", "px68k", "PX68K", 0},
    {" dos ", "dosbox_pure", "DOSBox-pure", 0},
    {" pico8 ", "fake08", "fake-08", 0},
    {" pico8 ", "retro8", "retro8", 0},
    {" doom ", "prboom", "PrBoom", 0},
    {" quake ", "tyrquake", "TyrQuake", 0},
    {" wolf3d ", "ecwolf", "ECWolf", 0},
    /* consoles only a computer plays: their own program, or a libretro core */
    {" gc wii ", "app:dolphin", NULL, 0},
    {" gc wii ", "dolphin", "Dolphin (libretro)", 2},
    {" ps2 ", "app:pcsx2", NULL, 0},
    {" ps2 ", "pcsx2", "LRPS2", 2},
    {" n3ds ", "app:azahar", NULL, 0},
    {" n3ds ", "citra", "Citra (libretro)", 2},
};
#define NCORE_OPTS (int)(sizeof CORE_OPTS / sizeof *CORE_OPTS)

/* how strong this device is, on the weights' scale */
static int core_level(void) {
    if (getenv("EMBER_SHOW_ALL") && *getenv("EMBER_SHOW_ALL") == '1') return 99;
#ifdef __ANDROID__
    return atoi(env_or("EMBER_TIER", "0"));   /* the device's tier (android.h, DeviceTier.java) */
#elif defined(EMBER_DESKTOP)
    return dk_power();
#else
    return 0;
#endif
}

static int core_opt_find(const System *s, const char *core) {
    char k[40];
    snprintf(k, sizeof k, " %s ", s->id);
    for (int i = 0; i < NCORE_OPTS; i++)
        if (!strcmp(CORE_OPTS[i].core, core) && strstr(CORE_OPTS[i].ids, k)) return i;
    return -1;
}

static int core_weight(int i) {
#ifdef EMBER_DESKTOP
    if (!strncmp(CORE_OPTS[i].core, "app:", 4)) {
        for (int e = 0; e < dk_nemus; e++) if (!strcmp(dk_emus[e].id, CORE_OPTS[i].core + 4)) return dk_emus[e].weight;
        return 99;                         /* not in emulators.cfg: unknown here */
    }
#endif
    return CORE_OPTS[i].weight;
}

/* the name shown for a core or program */
static const char *core_display(const char *core) {
#ifdef EMBER_DESKTOP
    if (!strncmp(core, "app:", 4))
        for (int e = 0; e < dk_nemus; e++) if (!strcmp(dk_emus[e].id, core + 4)) return dk_emus[e].name;
#endif
    for (int i = 0; i < NCORE_OPTS; i++) if (!strcmp(CORE_OPTS[i].core, core) && CORE_OPTS[i].lib) return CORE_OPTS[i].lib;
    return core;
}

/* is it on this device: a core file RetroArch can load, or a program found */
static int core_installed(const char *core) {
    if (!strncmp(core, "app:", 4)) {
#ifdef EMBER_DESKTOP
        for (int e = 0; e < dk_nemus; e++)
            if (!strcmp(dk_emus[e].id, core + 4)) return dk_emus[e].path[0] || dk_emu_find(&dk_emus[e]);
#endif
        return 0;
    }
    char p[PATH_LEN + 64];
#ifdef __ANDROID__
    /* Ember's player downloads cores when first used (play.h); one the build
       server doesn't have for this device goes to an emulator app */
    (void)p;
    return 1;
#elif defined(EMBER_DESKTOP)
    return dk_core_path(core, p, sizeof p);
#else
    /* the image's own, or one put in the games card's cores folder (ember-run) */
    snprintf(p, sizeof p, "%s/%s_libretro.so", env_or("EMBER_CORES", "/usr/lib/libretro"), core);
    if (file_exists(p)) return 1;
    snprintf(p, sizeof p, "%s/cores/%s_libretro.so", G.roms_dir, core);
    return file_exists(p);
#endif
}

/* may this device use it for this console (known, light enough, installed) */
static int core_usable(const System *s, const char *core) {
    int i = core_opt_find(s, core);
    return i >= 0 && core_weight(i) <= core_level() && core_installed(core);
}

/* the choices for a console on this device, in CORE_OPTS order */
static int core_choices(const System *s, const char **out, int max) {
    int n = 0;
    for (int i = 0; i < NCORE_OPTS && n < max; i++) {
        char k[40];
        snprintf(k, sizeof k, " %s ", s->id);
        if (strstr(CORE_OPTS[i].ids, k) && core_usable(s, CORE_OPTS[i].core)) out[n++] = CORE_OPTS[i].core;
    }
    return n;
}

/* saved choices: the game's ("auto" = automatic even if the console has one),
   then the console's; "" when none */
static void core_sys_pref(const System *s, char *out, size_t n) {
    char name[80];
    snprintf(name, sizeof name, "ember/core/%s", s->id);
    pref_str(name, out, n);
}
static void core_sys_set(const System *s, const char *core) {
    char name[80], dir[PATH_LEN + 16];
    snprintf(dir, sizeof dir, "%s/ember/core", G.data_dir);
    pf_mkdirs(dir);
    snprintf(name, sizeof name, "ember/core/%s", s->id);
    if (core && *core) pref_set_str(name, core);
    else {
        char p[PATH_LEN + 96];
        snprintf(p, sizeof p, "%s/%s", G.data_dir, name);
        unlink(p);
    }
}

/* the core to start this game with, or NULL for the automatic one */
static const char *core_pick(int sys, const char *rom) {
    static char pick[64];
    const System *s = &G.systems[sys];
    const char *g = gopt_get(rom, "core");
    if (g && !strcmp(g, "auto")) return NULL;
    if (g && *g) snprintf(pick, sizeof pick, "%s", g);
    else core_sys_pref(s, pick, sizeof pick);
    if (!pick[0]) return NULL;
    if (!core_usable(s, pick)) {
        fprintf(stderr, "ember: %s chosen for %s, but not usable on this device: automatic\n", pick, rom);
        return NULL;
    }
    return pick;
}

/* ---------- the game menu's Emulator row ---------- */
#define CORE_MENU_MAX 12
/* the row's entries: 0 the console's default, 1 Automatic, then the cores */
static const char *cm_core[CORE_MENU_MAX];
static int cm_n;
static char cm_auto[64];               /* what Automatic uses, for showing */

/* called when the game menu opens; 0 when there is nothing to choose */
static int core_menu_load(int sys) {
    System *s = &G.systems[sys];
    cm_n = core_choices(s, cm_core, CORE_MENU_MAX);
    snprintf(cm_auto, sizeof cm_auto, "%s", s->core);
#ifdef EMBER_DESKTOP
    if (!dk_is_app(s) && strcmp(s->core, "port")) {
        char p[PATH_LEN * 2];
        if (dk_core(s, 0, p, sizeof p)) snprintf(cm_auto, sizeof cm_auto, "%s", s->core);
        dk_core(s, 1, p, sizeof p);          /* back to the one online games use, as after a game */
    }
#endif
    /* one choice that is the automatic one anyway: nothing to choose */
    if (cm_n == 0 || (cm_n == 1 && !strcmp(cm_core[0], cm_auto))) return 0;
    return 1;
}

/* this game's entry: -1 the console's default, -2 Automatic, else cm_core's index */
static int core_menu_cur(void) {
    const char *g = gopt_get(G.gm_path, "core");
    if (!g || !*g) return -1;
    if (!strcmp(g, "auto")) return -2;
    for (int i = 0; i < cm_n; i++) if (!strcmp(cm_core[i], g)) return i;
    return -1;                             /* one this device can't use: shown as the default */
}

static void core_menu_value(char *out, size_t n) {
    const System *s = &G.systems[G.gm_sys];
    int c = core_menu_cur();
    if (c >= 0) { snprintf(out, n, "< %s >", core_display(cm_core[c])); return; }
    if (c == -2) { snprintf(out, n, "< Auto: %s >", core_display(cm_auto)); return; }
    char d[64];
    core_sys_pref(s, d, sizeof d);
    if (d[0] && core_usable(s, d)) snprintf(out, n, "< Default: %s >", core_display(d));
    else snprintf(out, n, "< Auto: %s >", core_display(cm_auto));
}

static void core_menu_change(int d) {
    int c = core_menu_cur();
    /* order: the console's default, Automatic (only when that default isn't
       it already), the cores */
    char def[64];
    core_sys_pref(&G.systems[G.gm_sys], def, sizeof def);
    int has_def = def[0] && core_usable(&G.systems[G.gm_sys], def);
    int k = c == -1 ? 0 : c == -2 ? 1 : c + 2, total = cm_n + 2;
    do k = (k + d + total) % total; while (k == 1 && !has_def);
    gopt_set(G.gm_path, "core", k == 0 ? NULL : k == 1 ? "auto" : cm_core[k - 2]);
}

/* A: what this game shows becomes the default for the console's games */
static void core_menu_for_all(void) {
    const System *s = &G.systems[G.gm_sys];
    int c = core_menu_cur();
    char m[200];
    if (c == -1) {
        char d[64];
        core_sys_pref(s, d, sizeof d);
        if (!d[0]) { toast("LEFT/RIGHT picks one; A then uses it for all of them"); return; }
        core_sys_set(s, NULL);
        snprintf(m, sizeof m, "%s games: back to automatic (%s)", s->name, core_display(cm_auto));
    } else {
        core_sys_set(s, c == -2 ? NULL : cm_core[c]);
        gopt_set(G.gm_path, "core", NULL);
        snprintf(m, sizeof m, "All %s games now use %s", s->name, c == -2 ? "the automatic one" : core_display(cm_core[c]));
    }
    toast(m);
}
