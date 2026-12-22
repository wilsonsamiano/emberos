/*
 * Ember's own game player: runs a libretro core (an emulator built as a
 * library, the same ones RetroArch uses) inside the launcher, so the Android
 * app needs no emulator app of its own. Included by main.c in the Android
 * build. To try it in the Linux app: build with
 *   make ember-desktop CFLAGS="-O2 -DEMBER_PLAY" LDLIBS=-lz
 * and run with EMBER_PLAY=1 and EMBER_PLAY_CORES=<folder with *_libretro.so>.
 *
 * What it does: the picture (software-drawn cores only: no OpenGL ones such as
 * N64, PSP or Dreamcast), sound, up to four controllers, the keyboard, touch
 * controls on the screen, the game's saves (.srm) and save states, and
 * picking up where you left off (.state.auto, as RetroArch does, so the game
 * switcher's pictures work). Saves go where RetroArch on the handhelds puts
 * them: <games folder>/saves/<console folder>/<game>.srm.
 *
 * The pause menu: the controller's Home button, SELECT + START, Android's
 * back button, Escape, or the button at the top of the screen.
 *
 * Fast-forward: SELECT + R2 on a controller, or the >> button at the top of
 * the screen, steps through the speeds, then off (as on the handhelds). The
 * fastest steps are left out on weaker devices (EMBER_TIER, as for the
 * consoles in android.h); the sound is muted while it is on.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#if !defined(_WIN32) && (defined(__ANDROID__) || defined(EMBER_PLAY))
#include <dlfcn.h>
#include <zlib.h>
#include "libretro.h"

/* the cores the player runs, for each console's core in systems.cfg: the
   libretro cores to try, in order (the first one the build server has for
   this device). A console not here goes to an emulator app. The heavier ones
   draw with OpenGL ES (pl_hw_*), and android.h leaves them out on devices
   too weak for them (AN_HEAVY). */
static const char *const PL_CORES[][4] = {
    {"gambatte", "gambatte"}, {"mgba", "mgba"}, {"fceumm", "fceumm"},
    {"snes9x2010", "snes9x2010"}, {"snes9x", "snes9x"}, {"genesis_plus_gx", "genesis_plus_gx"},
    {"picodrive", "picodrive"}, {"pcsx_rearmed", "pcsx_rearmed"}, {"mednafen_pce_fast", "mednafen_pce_fast"},
    {"mednafen_ngp", "mednafen_ngp"}, {"mednafen_wswan", "mednafen_wswan"}, {"mednafen_vb", "mednafen_vb"},
    {"stella2014", "stella2014"}, {"prosystem", "prosystem"}, {"handy", "handy"}, {"bluemsx", "bluemsx"},
    {"fbneo", "fbneo"}, {"mame2003_plus", "mame2003_plus"},
    /* more consoles and computers (Dec 2026) */
    {"mednafen_supergrafx", "mednafen_supergrafx"}, {"neocd", "neocd"}, {"pokemini", "pokemini"}, {"gw", "gw"},
    {"potator", "potator"}, {"gearcoleco", "gearcoleco"}, {"freeintv", "freeintv"}, {"vecx", "vecx"},
    {"o2em", "o2em"}, {"freechaf", "freechaf"}, {"atari800", "atari800"}, {"opera", "opera"},
    {"vice_x64", "vice_x64"}, {"puae", "puae"}, {"cap32", "cap32"}, {"fuse", "fuse"}, {"px68k", "px68k"},
    {"dosbox_pure", "dosbox_pure"}, {"fake08", "fake08", "retro8"}, {"prboom", "prboom"}, {"tyrquake", "tyrquake"},
    {"ecwolf", "ecwolf"},
    /* heavier: N64, DS, PSP, Dreamcast, GameCube/Wii, PS2, 3DS */
#ifdef __ANDROID__
    {"mupen64plus_next", "mupen64plus_next_gles3"},
#else
    {"mupen64plus_next", "mupen64plus_next"},
#endif
    {"desmume2015", "desmume2015", "melonds"},
    {"ppsspp", "ppsspp"},
    {"flycast", "flycast"},
    {"app:dolphin", "dolphin"},
    {"app:pcsx2", "play"},                 /* GUESS: Play! is the only PS2 core with Android builds, if any */
    {"app:azahar", "azahar", "citra"},     /* GUESS: whether Android builds of these exist */
    {NULL}
};

static struct {
    void *dl;
    void (*init)(void), (*deinit)(void), (*run)(void), (*reset)(void), (*unload)(void);
    void (*get_info)(struct retro_system_info *);
    void (*get_av)(struct retro_system_av_info *);
    void (*set_env)(retro_environment_t);
    void (*set_video)(retro_video_refresh_t);
    void (*set_sample)(retro_audio_sample_t);
    void (*set_batch)(retro_audio_sample_batch_t);
    void (*set_poll)(retro_input_poll_t);
    void (*set_state)(retro_input_state_t);
    bool (*load)(const struct retro_game_info *);
    void *(*mem_data)(unsigned);
    size_t (*mem_size)(unsigned);
    size_t (*ser_size)(void);
    bool (*ser)(void *, size_t);
    bool (*unser)(const void *, size_t);

    char core[64], sysdir[PATH_LEN], savedir[PATH_LEN], base[PATH_LEN * 2], optfile[PATH_LEN];
    enum retro_pixel_format fmt;
    struct retro_system_av_info av;
    SDL_Texture *tex;
    int tex_w, tex_h, frame_w, frame_h;
    float aspect;
    SDL_AudioDeviceID audio;
    int16_t abuf[8192];
    int an;
    /* core options: key, value, the choices ("a|b|c") */
    struct { char key[64], val[64], choices[512]; } var[256];
    int nvar;
    int running, menu, menu_sel, msg_until;
    int ff_step;                       /* fast-forward: index in pl_ff_steps(), -1 off */
    Uint32 played_ms;                  /* time in the game itself (not paused, not in the background) */
    char msg[160];
    void *rom_data;
    char tmp_rom[PATH_LEN];
    SDL_GameController *pad[4];
    unsigned touch_bits;
    int touch_seen;
    /* the pointer (the DS's touch screen): where the game is drawn, and a
       finger or the mouse on it */
    SDL_Rect dst;
    int ptr_x, ptr_y, ptr_down;
    /* the bezel (bezels.h), drawn over the game, and the game's place in it */
    SDL_Texture *bz_tex;
    SDL_Rect bz_game;
    /* OpenGL ES cores: their context, and the framebuffer they draw into */
    struct retro_hw_render_callback hw;
    int hw_on;
    SDL_GLContext ctx;
    unsigned fbo, fbo_tex, fbo_rb;
    int fbo_w, fbo_h;
    uint8_t *readback;
} PL;

/* the libretro cores to try for a console's core, or NULL */
static const char *const *pl_cores_for(const char *core) {
    static const char *one[2];
    for (int i = 0; PL_CORES[i][0]; i++) if (!strcmp(core, PL_CORES[i][0])) return PL_CORES[i] + 1;
    /* another libretro core chosen for the game (cores.h): that one, as named */
    if (strncmp(core, "app:", 4) && strcmp(core, "port") && *core) { one[0] = core; one[1] = NULL; return one; }
    return NULL;
}

static void pl_log(enum retro_log_level lv, const char *fmt, ...) {
    (void)lv;
    va_list ap;
    va_start(ap, fmt);
#ifdef __ANDROID__
    __android_log_vprint(ANDROID_LOG_INFO, "ember-core", fmt, ap);
#else
    fputs("core: ", stderr);
    vfprintf(stderr, fmt, ap);
#endif
    va_end(ap);
}

/* the fast-forward speeds this device gets (0 = as fast as it goes) */
static const int *pl_ff_steps(int *n) {
    static const int weak[] = {2, 3, 4, 0}, mid[] = {2, 3, 4, 6, 0}, strong[] = {2, 3, 4, 6, 8, 10, 0};
#ifdef __ANDROID__
    int tier = atoi(env_or("EMBER_TIER", "0"));
#else
    int tier = 3;                      /* the Linux app, trying it out */
#endif
    if (tier >= 3) { *n = 7; return strong; }
    if (tier >= 1) { *n = 5; return mid; }
    *n = 4;
    return weak;
}

static void pl_message(const char *m) {
    snprintf(PL.msg, sizeof PL.msg, "%s", m);
    PL.msg_until = (int)SDL_GetTicks() + 2500;
}

/* ---- core options: the defaults, with the user's changes from <core>.opt ---- */
static void pl_opts_add(const char *key, const char *val, const char *choices) {
    for (int i = 0; i < PL.nvar; i++) if (!strcmp(PL.var[i].key, key)) return;
    if (PL.nvar >= 256) return;
    snprintf(PL.var[PL.nvar].key, sizeof PL.var[0].key, "%s", key);
    snprintf(PL.var[PL.nvar].val, sizeof PL.var[0].val, "%s", val);
    snprintf(PL.var[PL.nvar].choices, sizeof PL.var[0].choices, "%s", choices);
    PL.nvar++;
}

static void pl_opts_user(void) {
    FILE *f = fopen(PL.optfile, "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        char *k = line, *v = eq + 1;
        trim(k);
        trim(v);
        if (*v == '"') { v++; char *q = strchr(v, '"'); if (q) *q = 0; }
        for (int i = 0; i < PL.nvar; i++) if (!strcmp(PL.var[i].key, k)) snprintf(PL.var[i].val, sizeof PL.var[i].val, "%s", v);
    }
    fclose(f);
}

/* ---- OpenGL ES cores (N64, PSP, Dreamcast...): they draw into a framebuffer
   of ours, in a GL context of their own on Ember's window; each frame is read
   back and shown like a software core's. Reading back costs a little speed
   (GUESS: a few ms a frame on budget phones), but keeps SDL's own drawing
   (menus, touch buttons) as it is. ---- */
#define PL_GL_RGBA 0x1908
#define PL_GL_UNSIGNED_BYTE 0x1401
#define PL_GL_TEXTURE_2D 0x0DE1
#define PL_GL_FRAMEBUFFER 0x8D40
#define PL_GL_RENDERBUFFER 0x8D41
#define PL_GL_COLOR_ATTACHMENT0 0x8CE0
#define PL_GL_DEPTH_ATTACHMENT 0x8D00
#define PL_GL_STENCIL_ATTACHMENT 0x8D20
#define PL_GL_DEPTH24_STENCIL8 0x88F0
#define PL_GL_DEPTH_COMPONENT16 0x81A5
#define PL_GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define PL_GL_TEXTURE_MIN_FILTER 0x2801
#define PL_GL_TEXTURE_MAG_FILTER 0x2800
#define PL_GL_NEAREST 0x2600
#define PL_GL_PACK_ALIGNMENT 0x0D05
static struct {
    void (*GenFramebuffers)(int, unsigned *);
    void (*DeleteFramebuffers)(int, const unsigned *);
    void (*BindFramebuffer)(unsigned, unsigned);
    void (*FramebufferTexture2D)(unsigned, unsigned, unsigned, unsigned, int);
    void (*GenTextures)(int, unsigned *);
    void (*DeleteTextures)(int, const unsigned *);
    void (*BindTexture)(unsigned, unsigned);
    void (*TexImage2D)(unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
    void (*TexParameteri)(unsigned, unsigned, int);
    void (*GenRenderbuffers)(int, unsigned *);
    void (*DeleteRenderbuffers)(int, const unsigned *);
    void (*BindRenderbuffer)(unsigned, unsigned);
    void (*RenderbufferStorage)(unsigned, unsigned, int, int);
    void (*FramebufferRenderbuffer)(unsigned, unsigned, unsigned, unsigned);
    unsigned (*CheckFramebufferStatus)(unsigned);
    void (*ReadPixels)(int, int, int, int, unsigned, unsigned, void *);
    void (*PixelStorei)(unsigned, int);
} pgl;

static uintptr_t pl_hw_fbo(void) { return PL.fbo; }
static retro_proc_address_t pl_hw_proc(const char *sym) { return (retro_proc_address_t)SDL_GL_GetProcAddress(sym); }

/* SET_HW_RENDER: which GL the core wants. OpenGL ES everywhere; desktop
   OpenGL too where there is one (the Linux app, for testing) */
static bool pl_hw_request(struct retro_hw_render_callback *h) {
    switch (h->context_type) {
    case RETRO_HW_CONTEXT_OPENGLES2: case RETRO_HW_CONTEXT_OPENGLES3: case RETRO_HW_CONTEXT_OPENGLES_VERSION:
        break;
#ifndef __ANDROID__
    case RETRO_HW_CONTEXT_OPENGL: case RETRO_HW_CONTEXT_OPENGL_CORE:
        break;
#endif
    default:
        return false;                  /* Vulkan, Direct3D: not here */
    }
    h->get_current_framebuffer = pl_hw_fbo;
    h->get_proc_address = pl_hw_proc;
    PL.hw = *h;
    PL.hw_on = 1;
    return true;
}

static void pl_hw_free(void) {
    if (!PL.ctx) return;
    SDL_GL_MakeCurrent(G.win, PL.ctx);
    if (PL.hw.context_destroy) PL.hw.context_destroy();
    if (PL.fbo) pgl.DeleteFramebuffers(1, &PL.fbo);
    if (PL.fbo_tex) pgl.DeleteTextures(1, &PL.fbo_tex);
    if (PL.fbo_rb) pgl.DeleteRenderbuffers(1, &PL.fbo_rb);
    SDL_GL_DeleteContext(PL.ctx);
    PL.ctx = NULL;
    free(PL.readback);
    PL.readback = NULL;
}

/* after the game is loaded: the context, the framebuffer, then the core's
   context_reset. 1, or 0 and why */
static int pl_hw_start(char *why, size_t wn) {
    int es = PL.hw.context_type != RETRO_HW_CONTEXT_OPENGL && PL.hw.context_type != RETRO_HW_CONTEXT_OPENGL_CORE;
    int major = PL.hw.context_type == RETRO_HW_CONTEXT_OPENGLES2 ? 2 : PL.hw.context_type == RETRO_HW_CONTEXT_OPENGLES3 ? 3 : (int)PL.hw.version_major;
    int minor = PL.hw.context_type == RETRO_HW_CONTEXT_OPENGLES_VERSION || !es ? (int)PL.hw.version_minor : 0;
    if (major <= 0) { major = es ? 2 : 2; minor = es ? 0 : 1; }
    SDL_GL_ResetAttributes();
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, es ? SDL_GL_CONTEXT_PROFILE_ES :
                        PL.hw.context_type == RETRO_HW_CONTEXT_OPENGL_CORE ? SDL_GL_CONTEXT_PROFILE_CORE : SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, major);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, minor);
    PL.ctx = SDL_GL_CreateContext(G.win);
    SDL_GL_ResetAttributes();
    if (!PL.ctx) { snprintf(why, wn, "This device has no OpenGL%s %d.%d for the %s core: %s", es ? " ES" : "", major, minor, PL.core, SDL_GetError()); return 0; }
    SDL_GL_MakeCurrent(G.win, PL.ctx);
#define PL_GLF(n) do { *(void **)&pgl.n = SDL_GL_GetProcAddress("gl" #n); if (!pgl.n) { snprintf(why, wn, "OpenGL: no gl" #n); return 0; } } while (0)
    PL_GLF(GenFramebuffers); PL_GLF(DeleteFramebuffers); PL_GLF(BindFramebuffer); PL_GLF(FramebufferTexture2D);
    PL_GLF(GenTextures); PL_GLF(DeleteTextures); PL_GLF(BindTexture); PL_GLF(TexImage2D); PL_GLF(TexParameteri);
    PL_GLF(GenRenderbuffers); PL_GLF(DeleteRenderbuffers); PL_GLF(BindRenderbuffer); PL_GLF(RenderbufferStorage);
    PL_GLF(FramebufferRenderbuffer); PL_GLF(CheckFramebufferStatus); PL_GLF(ReadPixels); PL_GLF(PixelStorei);
#undef PL_GLF
    PL.fbo_w = (int)PL.av.geometry.max_width;
    PL.fbo_h = (int)PL.av.geometry.max_height;
    if (PL.fbo_w <= 0 || PL.fbo_w > 4096) PL.fbo_w = PL.fbo_w > 4096 ? 4096 : 640;
    if (PL.fbo_h <= 0 || PL.fbo_h > 4096) PL.fbo_h = PL.fbo_h > 4096 ? 4096 : 480;
    pgl.GenTextures(1, &PL.fbo_tex);
    pgl.BindTexture(PL_GL_TEXTURE_2D, PL.fbo_tex);
    pgl.TexParameteri(PL_GL_TEXTURE_2D, PL_GL_TEXTURE_MIN_FILTER, PL_GL_NEAREST);
    pgl.TexParameteri(PL_GL_TEXTURE_2D, PL_GL_TEXTURE_MAG_FILTER, PL_GL_NEAREST);
    pgl.TexImage2D(PL_GL_TEXTURE_2D, 0, PL_GL_RGBA, PL.fbo_w, PL.fbo_h, 0, PL_GL_RGBA, PL_GL_UNSIGNED_BYTE, NULL);
    pgl.GenFramebuffers(1, &PL.fbo);
    pgl.BindFramebuffer(PL_GL_FRAMEBUFFER, PL.fbo);
    pgl.FramebufferTexture2D(PL_GL_FRAMEBUFFER, PL_GL_COLOR_ATTACHMENT0, PL_GL_TEXTURE_2D, PL.fbo_tex, 0);
    if (PL.hw.depth) {
        pgl.GenRenderbuffers(1, &PL.fbo_rb);
        pgl.BindRenderbuffer(PL_GL_RENDERBUFFER, PL.fbo_rb);
        pgl.RenderbufferStorage(PL_GL_RENDERBUFFER, PL.hw.stencil ? PL_GL_DEPTH24_STENCIL8 : PL_GL_DEPTH_COMPONENT16, PL.fbo_w, PL.fbo_h);
        pgl.FramebufferRenderbuffer(PL_GL_FRAMEBUFFER, PL_GL_DEPTH_ATTACHMENT, PL_GL_RENDERBUFFER, PL.fbo_rb);
        if (PL.hw.stencil) pgl.FramebufferRenderbuffer(PL_GL_FRAMEBUFFER, PL_GL_STENCIL_ATTACHMENT, PL_GL_RENDERBUFFER, PL.fbo_rb);
    }
    if (pgl.CheckFramebufferStatus(PL_GL_FRAMEBUFFER) != PL_GL_FRAMEBUFFER_COMPLETE) { snprintf(why, wn, "OpenGL: the %dx%d framebuffer isn't usable", PL.fbo_w, PL.fbo_h); return 0; }
    PL.readback = malloc((size_t)PL.fbo_w * PL.fbo_h * 4);
    if (!PL.readback) { snprintf(why, wn, "Out of memory"); return 0; }
    if (PL.hw.context_reset) PL.hw.context_reset();
    return 1;
}

/* a frame the core drew: read back into PL.tex */
static void pl_hw_frame(unsigned w, unsigned h) {
    if (!PL.ctx || (int)w > PL.fbo_w || (int)h > PL.fbo_h) return;
    pgl.BindFramebuffer(PL_GL_FRAMEBUFFER, PL.fbo);
    pgl.PixelStorei(PL_GL_PACK_ALIGNMENT, 4);
    pgl.ReadPixels(0, 0, (int)w, (int)h, PL_GL_RGBA, PL_GL_UNSIGNED_BYTE, PL.readback);
    if (!PL.tex || PL.tex_w < PL.fbo_w || PL.tex_h < PL.fbo_h) {
        if (PL.tex) SDL_DestroyTexture(PL.tex);
        PL.tex_w = PL.fbo_w;
        PL.tex_h = PL.fbo_h;
        PL.tex = SDL_CreateTexture(G.ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, PL.tex_w, PL.tex_h);
        if (!PL.tex) return;
    }
    /* GL's rows go bottom to top unless the core says otherwise */
    SDL_Rect r = {0, 0, (int)w, (int)h};
    void *px;
    int tp;
    if (SDL_LockTexture(PL.tex, &r, &px, &tp) == 0) {
        for (unsigned y = 0; y < h; y++) {
            unsigned sy = PL.hw.bottom_left_origin ? h - 1 - y : y;
            memcpy((uint8_t *)px + (size_t)y * tp, PL.readback + (size_t)sy * w * 4, (size_t)w * 4);
        }
        SDL_UnlockTexture(PL.tex);
    }
    PL.frame_w = (int)w;
    PL.frame_h = (int)h;
}

/* ---- what the core asks of us ---- */
static void pl_rumble_set(unsigned port, enum retro_rumble_effect e, uint16_t s);
static bool pl_rumble(unsigned port, enum retro_rumble_effect e, uint16_t strength) {
    pl_rumble_set(port, e, strength);
    return true;
}
static retro_time_t pl_time_usec(void) { return (retro_time_t)(SDL_GetPerformanceCounter() * 1000000.0 / SDL_GetPerformanceFrequency()); }
static retro_perf_tick_t pl_perf_counter(void) { return (retro_perf_tick_t)SDL_GetPerformanceCounter(); }
static uint64_t pl_cpu_features(void) { return 0; }
static void pl_perf_noop(struct retro_perf_counter *c) { (void)c; }
static void pl_perf_log(void) { }

static bool pl_env(unsigned cmd, void *data) {
    switch (cmd & ~RETRO_ENVIRONMENT_EXPERIMENTAL) {
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE & ~RETRO_ENVIRONMENT_EXPERIMENTAL:
        ((struct retro_log_callback *)data)->log = pl_log;
        return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = true;
        return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *(const char **)data = PL.sysdir;
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = PL.savedir;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: {
        enum retro_pixel_format f = *(const enum retro_pixel_format *)data;
        if (f != RETRO_PIXEL_FORMAT_0RGB1555 && f != RETRO_PIXEL_FORMAT_XRGB8888 && f != RETRO_PIXEL_FORMAT_RGB565) return false;
        PL.fmt = f;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
        PL.av.geometry = *(const struct retro_game_geometry *)data;
        return true;
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
        PL.av = *(const struct retro_system_av_info *)data;
        return true;
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
        /* "Description; default|other|..." */
        for (const struct retro_variable *v = data; v && v->key; v++) {
            const char *semi = strchr(v->value, ';');
            const char *ch = semi ? semi + 1 : v->value;
            while (*ch == ' ') ch++;
            char def[64];
            snprintf(def, sizeof def, "%.*s", (int)strcspn(ch, "|"), ch);
            pl_opts_add(v->key, def, ch);
        }
        pl_opts_user();
        return true;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v = data;
        for (int i = 0; i < PL.nvar; i++)
            if (!strcmp(PL.var[i].key, v->key)) { v->value = PL.var[i].val; return true; }
        v->value = NULL;
        return false;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *(bool *)data = false;
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS & ~RETRO_ENVIRONMENT_EXPERIMENTAL:
        return true;
    case RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE:
        ((struct retro_rumble_interface *)data)->set_rumble_state = pl_rumble;
        return true;
    case RETRO_ENVIRONMENT_GET_PERF_INTERFACE: {
        struct retro_perf_callback *p = data;
        p->get_time_usec = pl_time_usec;
        p->get_cpu_features = pl_cpu_features;
        p->get_perf_counter = pl_perf_counter;
        p->perf_register = pl_perf_noop;
        p->perf_start = pl_perf_noop;
        p->perf_stop = pl_perf_noop;
        p->perf_log = pl_perf_log;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_HW_RENDER:
        return pl_hw_request(data);
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER & ~RETRO_ENVIRONMENT_EXPERIMENTAL:
#ifdef __ANDROID__
        *(unsigned *)data = RETRO_HW_CONTEXT_OPENGLES3;
#else
        *(unsigned *)data = RETRO_HW_CONTEXT_OPENGL;
#endif
        return true;
    case RETRO_ENVIRONMENT_GET_LANGUAGE:
        *(unsigned *)data = RETRO_LANGUAGE_ENGLISH;
        return true;
    case RETRO_ENVIRONMENT_GET_AUDIO_VIDEO_ENABLE & ~RETRO_ENVIRONMENT_EXPERIMENTAL:
        if (data) *(int *)data = 3;
        return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE:
        pl_message(((const struct retro_message *)data)->msg);
        return true;
    case RETRO_ENVIRONMENT_GET_USERNAME:
        *(const char **)data = "Ember";
        return true;
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO:
    case RETRO_ENVIRONMENT_SET_SUBSYSTEM_INFO:
    case RETRO_ENVIRONMENT_SET_MEMORY_MAPS & ~RETRO_ENVIRONMENT_EXPERIMENTAL:
    case RETRO_ENVIRONMENT_SET_SUPPORT_ACHIEVEMENTS & ~RETRO_ENVIRONMENT_EXPERIMENTAL:
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
    case RETRO_ENVIRONMENT_SET_ROTATION:
        return true;
    default:
        /* not here: OpenGL (SET_HW_RENDER), the newer option lists (the core
           then sends the older SET_VARIABLES), files through us (VFS)... */
        return false;
    }
}

/* ---- the picture ---- */
static void pl_video(const void *data, unsigned w, unsigned h, size_t pitch) {
    if (!data || !G.ren) return;                      /* a repeated frame */
    if (data == RETRO_HW_FRAME_BUFFER_VALID) { pl_hw_frame(w, h); return; }
    Uint32 sf = PL.fmt == RETRO_PIXEL_FORMAT_XRGB8888 ? SDL_PIXELFORMAT_ARGB8888
              : PL.fmt == RETRO_PIXEL_FORMAT_RGB565 ? SDL_PIXELFORMAT_RGB565 : SDL_PIXELFORMAT_ARGB1555;
    if (!PL.tex || (int)w > PL.tex_w || (int)h > PL.tex_h) {
        if (PL.tex) SDL_DestroyTexture(PL.tex);
        PL.tex_w = (int)w > (int)PL.av.geometry.max_width ? (int)w : (int)PL.av.geometry.max_width;
        PL.tex_h = (int)h > (int)PL.av.geometry.max_height ? (int)h : (int)PL.av.geometry.max_height;
        PL.tex = SDL_CreateTexture(G.ren, sf, SDL_TEXTUREACCESS_STREAMING, PL.tex_w, PL.tex_h);
        if (!PL.tex) return;
    }
    SDL_Rect r = {0, 0, (int)w, (int)h};
    if (PL.fmt == RETRO_PIXEL_FORMAT_0RGB1555) {
        /* the top bit is unused, SDL's ARGB1555 reads it as see-through: set it */
        void *px;
        int tp;
        if (SDL_LockTexture(PL.tex, &r, &px, &tp) == 0) {
            for (unsigned y = 0; y < h; y++) {
                const uint16_t *s = (const uint16_t *)((const uint8_t *)data + y * pitch);
                uint16_t *d = (uint16_t *)((uint8_t *)px + y * tp);
                for (unsigned x = 0; x < w; x++) d[x] = s[x] | 0x8000;
            }
            SDL_UnlockTexture(PL.tex);
        }
    } else SDL_UpdateTexture(PL.tex, &r, data, (int)pitch);
    PL.frame_w = (int)w;
    PL.frame_h = (int)h;
}

/* ---- sound: queued for SDL, which plays it at the core's own rate ---- */
static void pl_flush_audio(void) {
    if (PL.audio && PL.an) SDL_QueueAudio(PL.audio, PL.abuf, (Uint32)(PL.an * sizeof(int16_t)));
    PL.an = 0;
}
static size_t pl_batch(const int16_t *data, size_t frames) {
    if (PL.ff_step >= 0) return frames;          /* fast-forward: no sound */
    size_t n = frames * 2;
    if (PL.an + n > sizeof PL.abuf / sizeof PL.abuf[0]) pl_flush_audio();
    if (n > sizeof PL.abuf / sizeof PL.abuf[0]) { if (PL.audio) SDL_QueueAudio(PL.audio, data, (Uint32)(n * sizeof(int16_t))); return frames; }
    memcpy(PL.abuf + PL.an, data, n * sizeof(int16_t));
    PL.an += (int)n;
    return frames;
}
static void pl_sample(int16_t l, int16_t r) { int16_t s[2] = {l, r}; pl_batch(s, 1); }

/* ---- controls ---- */
enum { PB_B, PB_Y, PB_SELECT, PB_START, PB_UP, PB_DOWN, PB_LEFT, PB_RIGHT, PB_A, PB_X, PB_L, PB_R, PB_L2, PB_R2, PB_L3, PB_R3 };

static void pl_pads_open(void) {
    for (int i = 0; i < 4; i++) if (PL.pad[i] && !SDL_GameControllerGetAttached(PL.pad[i])) { SDL_GameControllerClose(PL.pad[i]); PL.pad[i] = NULL; }
    for (int j = 0; j < SDL_NumJoysticks(); j++) {
        if (!SDL_IsGameController(j)) continue;
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(j);
        int have = 0;
        for (int i = 0; i < 4; i++) if (PL.pad[i] && SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(PL.pad[i])) == id) have = 1;
        if (have) continue;
        for (int i = 0; i < 4; i++) if (!PL.pad[i]) { PL.pad[i] = SDL_GameControllerOpen(j); break; }
    }
}

static void pl_rumble_set(unsigned port, enum retro_rumble_effect e, uint16_t s) {
    static uint16_t st[4][2];
    if (port >= 4 || !PL.pad[port]) return;
    st[port][e == RETRO_RUMBLE_STRONG ? 0 : 1] = s;
    SDL_GameControllerRumble(PL.pad[port], st[port][0], st[port][1], st[port][0] || st[port][1] ? 1000 : 0);
}

/* the retro pad is laid out as a Super Nintendo's: B below, A right, Y left, X on top */
static unsigned pl_pad_bits(SDL_GameController *c) {
    unsigned b = 0;
    static const struct { int sdl, retro; } map[] = {
        {SDL_CONTROLLER_BUTTON_A, PB_B}, {SDL_CONTROLLER_BUTTON_B, PB_A}, {SDL_CONTROLLER_BUTTON_X, PB_Y}, {SDL_CONTROLLER_BUTTON_Y, PB_X},
        {SDL_CONTROLLER_BUTTON_BACK, PB_SELECT}, {SDL_CONTROLLER_BUTTON_START, PB_START},
        {SDL_CONTROLLER_BUTTON_DPAD_UP, PB_UP}, {SDL_CONTROLLER_BUTTON_DPAD_DOWN, PB_DOWN},
        {SDL_CONTROLLER_BUTTON_DPAD_LEFT, PB_LEFT}, {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, PB_RIGHT},
        {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, PB_L}, {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PB_R},
        {SDL_CONTROLLER_BUTTON_LEFTSTICK, PB_L3}, {SDL_CONTROLLER_BUTTON_RIGHTSTICK, PB_R3},
    };
    if (!c) return 0;
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) if (SDL_GameControllerGetButton(c, map[i].sdl)) b |= 1u << map[i].retro;
    if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000) b |= 1u << PB_L2;
    if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000) b |= 1u << PB_R2;
    /* the left stick moves as the d-pad too (most of these consoles had only that) */
    int x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX), y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
    if (x < -20000) b |= 1u << PB_LEFT;
    if (x > 20000) b |= 1u << PB_RIGHT;
    if (y < -20000) b |= 1u << PB_UP;
    if (y > 20000) b |= 1u << PB_DOWN;
    return b;
}

static unsigned pl_key_bits(void) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    unsigned b = 0;
    static const struct { SDL_Scancode sc; int retro; } map[] = {
        {SDL_SCANCODE_Z, PB_B}, {SDL_SCANCODE_X, PB_A}, {SDL_SCANCODE_A, PB_Y}, {SDL_SCANCODE_S, PB_X},
        {SDL_SCANCODE_RSHIFT, PB_SELECT}, {SDL_SCANCODE_RETURN, PB_START},
        {SDL_SCANCODE_UP, PB_UP}, {SDL_SCANCODE_DOWN, PB_DOWN}, {SDL_SCANCODE_LEFT, PB_LEFT}, {SDL_SCANCODE_RIGHT, PB_RIGHT},
        {SDL_SCANCODE_Q, PB_L}, {SDL_SCANCODE_W, PB_R}, {SDL_SCANCODE_E, PB_L2}, {SDL_SCANCODE_R, PB_R2},
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) if (k[map[i].sc]) b |= 1u << map[i].retro;
    return b;
}

/* ---- touch controls: drawn over the game while a finger is used ---- */
typedef struct { int x, y, r, bit; const char *label; } PlTouch;
static int pl_touch_layout(PlTouch *t) {
    int w = SCREEN_W, h = SCREEN_H, n = 0;
    t[n++] = (PlTouch){w - 62, h - 150, 34, PB_A, "A"};
    t[n++] = (PlTouch){w - 132, h - 92, 34, PB_B, "B"};
    t[n++] = (PlTouch){w - 132, h - 208, 34, PB_X, "X"};
    t[n++] = (PlTouch){w - 202, h - 150, 34, PB_Y, "Y"};
    t[n++] = (PlTouch){w / 2 - 60, h - 26, 22, PB_SELECT, "SELECT"};
    t[n++] = (PlTouch){w / 2 + 60, h - 26, 22, PB_START, "START"};
    t[n++] = (PlTouch){46, 70, 30, PB_L, "L"};
    t[n++] = (PlTouch){w - 46, 70, 30, PB_R, "R"};
    return n;
}
#define PL_DPAD_X 120
#define PL_DPAD_Y (SCREEN_H - 140)
#define PL_DPAD_R 78
#define PL_MENU_BIT 31                     /* the pause button at the top */
#define PL_FF_BIT 30                       /* the fast-forward button beside it */
#define PL_FF_X (SCREEN_W / 2 + 64)

static void pl_touch_read(void) {
    PL.touch_bits = 0;
    PL.ptr_down = 0;
    {   /* the mouse counts as a finger (the Linux app) */
        int mx, my;
        if (SDL_GetMouseState(&mx, &my) & SDL_BUTTON_LMASK) {
            float lx, ly;
            SDL_RenderWindowToLogical(G.ren, mx, my, &lx, &ly);
            PL.ptr_x = (int)lx; PL.ptr_y = (int)ly; PL.ptr_down = 1;
        }
    }
    PlTouch t[12];
    int nt = pl_touch_layout(t);
    for (int d = 0; d < SDL_GetNumTouchDevices(); d++) {
        SDL_TouchID dev = SDL_GetTouchDevice(d);
        for (int f = 0; f < SDL_GetNumTouchFingers(dev); f++) {
            SDL_Finger *fg = SDL_GetTouchFinger(dev, f);
            if (!fg) continue;
            float x = fg->x * SCREEN_W, y = fg->y * SCREEN_H;
            PL.touch_seen = 1;
            float dx = x - PL_DPAD_X, dy = y - PL_DPAD_Y;
            if (dx * dx + dy * dy < (PL_DPAD_R * 1.5f) * (PL_DPAD_R * 1.5f) && dx * dx + dy * dy > 12 * 12) {
                /* eight directions: a diagonal within 30 degrees of the corner */
                float ax = fabsf(dx), ay = fabsf(dy);
                if (ax > ay * 0.55f) PL.touch_bits |= 1u << (dx < 0 ? PB_LEFT : PB_RIGHT);
                if (ay > ax * 0.55f) PL.touch_bits |= 1u << (dy < 0 ? PB_UP : PB_DOWN);
                continue;
            }
            int on_control = 0;
            for (int i = 0; i < nt; i++) {
                float bx = x - t[i].x, by = y - t[i].y, rr = t[i].r * 1.3f;
                if (bx * bx + by * by < rr * rr) { PL.touch_bits |= 1u << t[i].bit; on_control = 1; }
            }
            if (fabsf(x - SCREEN_W / 2.0f) < 32 && y < 50) { PL.touch_bits |= 1u << PL_MENU_BIT; on_control = 1; }
            if (fabsf(x - PL_FF_X) < 32 && y < 50) { PL.touch_bits |= 1u << PL_FF_BIT; on_control = 1; }
            /* anywhere else on the picture: the pointer (the DS's lower screen) */
            if (!on_control && !PL.ptr_down) { PL.ptr_x = (int)x; PL.ptr_y = (int)y; PL.ptr_down = 1; }
        }
    }
}

static SDL_Texture *pl_circle(void) {
    static SDL_Texture *t;
    static unsigned gen;
    if (t && gen == ren_gen) return t;
    int s = 128;
    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, s, s, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!sf) return NULL;
    Uint32 *px = sf->pixels;
    for (int y = 0; y < s; y++)
        for (int x = 0; x < s; x++) {
            float d = hypotf(x - s / 2.0f + 0.5f, y - s / 2.0f + 0.5f), a = s / 2.0f - d;
            a = a < 0 ? 0 : a > 1 ? 1 : a;
            px[y * (sf->pitch / 4) + x] = ((Uint32)(a * 255) << 24) | 0xffffff;
        }
    t = SDL_CreateTextureFromSurface(G.ren, sf);
    SDL_FreeSurface(sf);
    if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    gen = ren_gen;
    return t;
}

static void pl_disc(int x, int y, int r, Col c) {
    SDL_Texture *t = pl_circle();
    if (!t) return;
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t, c.a);
    SDL_Rect d = {x - r, y - r, r * 2, r * 2};
    SDL_RenderCopy(G.ren, t, NULL, &d);
}

static void pl_draw_touch(unsigned held) {
    Col idle = {255, 255, 255, 46}, on = {255, 154, 60, 140}, txt = {255, 255, 255, 170};
    pl_disc(PL_DPAD_X, PL_DPAD_Y, PL_DPAD_R, idle);
    static const struct { int bit, dx, dy; const char *s; } arrows[] = {{PB_UP, 0, -1, "^"}, {PB_DOWN, 0, 1, "v"}, {PB_LEFT, -1, 0, "<"}, {PB_RIGHT, 1, 0, ">"}};
    for (int i = 0; i < 4; i++) {
        int ax = PL_DPAD_X + arrows[i].dx * 48, ay = PL_DPAD_Y + arrows[i].dy * 48;
        pl_disc(ax, ay, 24, held & 1u << arrows[i].bit ? on : idle);
        draw_text(G.f_small, arrows[i].s, ax, ay - 10, txt, 1, 40);
    }
    PlTouch t[12];
    int nt = pl_touch_layout(t);
    for (int i = 0; i < nt; i++) {
        pl_disc(t[i].x, t[i].y, t[i].r, held & 1u << t[i].bit ? on : idle);
        draw_text(G.f_small, t[i].label, t[i].x, t[i].y - 10, txt, 1, t[i].r * 4);
    }
    pl_disc(SCREEN_W / 2, 24, 18, idle);
    draw_text(G.f_small, "||", SCREEN_W / 2, 14, txt, 1, 40);
    pl_disc(PL_FF_X, 24, 18, PL.ff_step >= 0 ? on : idle);
    draw_text(G.f_small, ">>", PL_FF_X, 14, txt, 1, 40);
}

static unsigned pl_held[4];

static void pl_poll(void) {
    SDL_GameControllerUpdate();
    pl_touch_read();
    for (int p = 0; p < 4; p++) pl_held[p] = pl_pad_bits(PL.pad[p]);
    pl_held[0] |= pl_key_bits() | (PL.touch_bits & ~(1u << PL_MENU_BIT | 1u << PL_FF_BIT));
}

static int16_t pl_input(unsigned port, unsigned device, unsigned index, unsigned id) {
    if (port >= 4 || PL.menu) return 0;
    device &= RETRO_DEVICE_MASK;
    if (device == RETRO_DEVICE_JOYPAD) {
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK) return (int16_t)(pl_held[port] & 0xffff);
        return id < 16 && (pl_held[port] & 1u << id) ? 1 : 0;
    }
    if (device == RETRO_DEVICE_POINTER || device == RETRO_DEVICE_LIGHTGUN) {
        if (port != 0 || index != 0 || PL.dst.w <= 0) return 0;
        if (id == RETRO_DEVICE_ID_POINTER_PRESSED) return (int16_t)PL.ptr_down;
        if (id == RETRO_DEVICE_ID_POINTER_X) return (int16_t)((PL.ptr_x - PL.dst.x) * 65534L / PL.dst.w - 32767);
        if (id == RETRO_DEVICE_ID_POINTER_Y) return (int16_t)((PL.ptr_y - PL.dst.y) * 65534L / PL.dst.h - 32767);
        return 0;
    }
    /* no stick: the d-pad (or the touch d-pad) moves the left one (N64, PSP) */
    if (device == RETRO_DEVICE_ANALOG && index == RETRO_DEVICE_INDEX_ANALOG_LEFT && !PL.pad[port]) {
        unsigned b = pl_held[port];
        if (id == RETRO_DEVICE_ID_ANALOG_X) return (int16_t)((b & 1u << PB_RIGHT ? 32767 : 0) - (b & 1u << PB_LEFT ? 32767 : 0));
        return (int16_t)((b & 1u << PB_DOWN ? 32767 : 0) - (b & 1u << PB_UP ? 32767 : 0));
    }
    if (device == RETRO_DEVICE_ANALOG && PL.pad[port]) {
        SDL_GameControllerAxis ax;
        if (index == RETRO_DEVICE_INDEX_ANALOG_LEFT) ax = id == RETRO_DEVICE_ID_ANALOG_X ? SDL_CONTROLLER_AXIS_LEFTX : SDL_CONTROLLER_AXIS_LEFTY;
        else if (index == RETRO_DEVICE_INDEX_ANALOG_RIGHT) ax = id == RETRO_DEVICE_ID_ANALOG_X ? SDL_CONTROLLER_AXIS_RIGHTX : SDL_CONTROLLER_AXIS_RIGHTY;
        else return 0;
        int v = SDL_GameControllerGetAxis(PL.pad[port], ax);
        return (int16_t)(v < -32767 ? -32767 : v);
    }
    return 0;
}
static void pl_input_poll(void) { }          /* read once a frame in pl_poll() */

/* ---- files ---- */
static int pl_read_file(const char *p, void **data, size_t *n) {
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    void *b = len > 0 ? malloc((size_t)len) : NULL;
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len) { free(b); fclose(f); return 0; }
    fclose(f);
    *data = b;
    *n = (size_t)len;
    return 1;
}
static int pl_write_file(const char *p, const void *data, size_t n) {
    char tmp[PATH_LEN * 2 + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    int ok = fwrite(data, 1, n, f) == n;
    if (fclose(f) != 0) ok = 0;
    if (ok) ok = rename(tmp, p) == 0;
    else unlink(tmp);
    return ok;
}

/* A .zip of a cartridge: the first file in it the core takes, written out
   (cores read plain files; RetroArch unpacks them the same way). 1, or 0
   when it isn't a zip we can read (then the core gets the zip itself). */
static int pl_unzip(const char *zip, const char *exts, char *out, size_t on) {
    void *z;
    size_t zn;
    if (!pl_read_file(zip, &z, &zn)) return 0;
    const unsigned char *b = z;
    int ok = 0;
    /* the central directory, from the end-of-directory record */
    long eocd = -1;
    for (long i = (long)zn - 22; i >= 0 && i >= (long)zn - 65557; i--)
        if (b[i] == 'P' && b[i + 1] == 'K' && b[i + 2] == 5 && b[i + 3] == 6) { eocd = i; break; }
#define U16(p) ((unsigned)(p)[0] | (unsigned)(p)[1] << 8)
#define U32(p) ((unsigned long)U16(p) | (unsigned long)U16((p) + 2) << 16)
    if (eocd >= 0) {
        unsigned long cd = U32(b + eocd + 16), cnt = U16(b + eocd + 10);
        for (unsigned long k = 0; k < cnt && cd + 46 <= zn && !ok; k++) {
            const unsigned char *c = b + cd;
            if (U32(c) != 0x02014b50) break;
            unsigned method = U16(c + 10), nl = U16(c + 28), el = U16(c + 30), cl = U16(c + 32);
            unsigned long csize = U32(c + 20), usize = U32(c + 24), loc = U32(c + 42);
            char name[256];
            snprintf(name, sizeof name, "%.*s", (int)(nl < 255 ? nl : 255), (const char *)c + 46);
            cd += 46 + nl + el + cl;
            const char *dot = strrchr(name, '.');
            char ext[16];
            snprintf(ext, sizeof ext, " %s ", dot ? dot + 1 : "");
            for (char *e = ext; *e; e++) *e = (char)tolower((unsigned char)*e);
            if (!dot || !strstr(exts, ext) || loc + 30 > zn) continue;
            const unsigned char *l = b + loc;
            unsigned long data = loc + 30 + U16(l + 26) + U16(l + 28);
            if (data + csize > zn || usize > (256u << 20)) continue;
            unsigned char *u = malloc(usize ? usize : 1);
            if (!u) continue;
            int good = 0;
            if (method == 0 && csize == usize) { memcpy(u, b + data, usize); good = 1; }
            else if (method == 8) {
                z_stream s;
                memset(&s, 0, sizeof s);
                if (inflateInit2(&s, -MAX_WBITS) == Z_OK) {
                    s.next_in = (Bytef *)(b + data);
                    s.avail_in = (uInt)csize;
                    s.next_out = u;
                    s.avail_out = (uInt)usize;
                    int r = inflate(&s, Z_FINISH);
                    good = r == Z_STREAM_END && s.total_out == usize;
                    inflateEnd(&s);
                }
            }
            if (good) {
                const char *slash = strrchr(name, '/');
                snprintf(out, on, "%s/%s", dk_run_dir, slash ? slash + 1 : name);
                ok = pl_write_file(out, u, usize);
            }
            free(u);
        }
    }
#undef U16
#undef U32
    free(z);
    return ok;
}

/* <saves>/<console folder>/<game> (without its extension) */
static void pl_paths(const char *rom) {
    char folder[PATH_LEN], name[PATH_LEN];
    snprintf(folder, sizeof folder, "%s", rom);
    char *sl = strrchr(folder, '/');
    snprintf(name, sizeof name, "%s", sl ? sl + 1 : rom);
    if (sl) *sl = 0;
    char *fs = strrchr(folder, '/');
    char *dot = strrchr(name, '.');
    if (dot) *dot = 0;
    char sd[PATH_LEN];
    prof_saves_dir(sd, sizeof sd);         /* this player's (profiles.h) */
    snprintf(PL.savedir, sizeof PL.savedir, "%s/%s", sd, fs ? fs + 1 : "games");
    pf_mkdirs(PL.savedir);
    snprintf(PL.base, sizeof PL.base, "%s/%s", PL.savedir, name);
    snprintf(PL.sysdir, sizeof PL.sysdir, "%s/bios", G.roms_dir);
    pf_mkdirs(PL.sysdir);
}

static void pl_sram(int save) {
    if (!PL.mem_size || !PL.mem_data) return;
    size_t n = PL.mem_size(RETRO_MEMORY_SAVE_RAM);
    void *m = PL.mem_data(RETRO_MEMORY_SAVE_RAM);
    if (!n || !m) return;
    char p[PATH_LEN * 2 + 16];
    snprintf(p, sizeof p, "%s.srm", PL.base);
    if (save) { pl_write_file(p, m, n); return; }
    void *d;
    size_t dn;
    if (pl_read_file(p, &d, &dn)) { memcpy(m, d, dn < n ? dn : n); free(d); }
}

/* the picture beside a save state, for the game switcher (main.c reads
   <state>.png). GUESS: SDL_image's PNG writer, here without libpng */
static void pl_state_picture(const char *state) {
    if (!PL.tex || PL.frame_w <= 0) return;
    char p[PATH_LEN * 2 + 32];
    snprintf(p, sizeof p, "%s.png", state);
    SDL_Texture *tgt = SDL_CreateTexture(G.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, PL.frame_w, PL.frame_h);
    if (!tgt) return;
    SDL_Rect src = {0, 0, PL.frame_w, PL.frame_h};
    SDL_SetRenderTarget(G.ren, tgt);
    SDL_RenderSetLogicalSize(G.ren, 0, 0);
    SDL_RenderCopy(G.ren, PL.tex, &src, NULL);
    SDL_Surface *sf = SDL_CreateRGBSurfaceWithFormat(0, PL.frame_w, PL.frame_h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (sf && SDL_RenderReadPixels(G.ren, NULL, SDL_PIXELFORMAT_ARGB8888, sf->pixels, sf->pitch) == 0) IMG_SavePNG(sf, p);
    if (sf) SDL_FreeSurface(sf);
    SDL_SetRenderTarget(G.ren, NULL);
    SDL_RenderSetLogicalSize(G.ren, SCREEN_W, SCREEN_H);
    SDL_DestroyTexture(tgt);
}

static int pl_state(int save, const char *suffix) {
    if (!PL.ser_size) return 0;
    if (PL.ctx) SDL_GL_MakeCurrent(G.win, PL.ctx);
    char p[PATH_LEN * 2 + 32];
    snprintf(p, sizeof p, "%s.state%s", PL.base, suffix);
    if (save) {
        size_t n = PL.ser_size();
        void *b = n ? malloc(n) : NULL;
        int ok = b && PL.ser(b, n) && pl_write_file(p, b, n);
        free(b);
        if (ok) pl_state_picture(p);
        return ok;
    }
    void *d;
    size_t dn;
    if (!pl_read_file(p, &d, &dn)) return 0;
    int ok = PL.unser(d, dn);
    free(d);
    return ok;
}

/* ---- the core itself ---- */
static void pl_close(void) {
    if (PL.ctx) {
        SDL_GL_MakeCurrent(G.win, PL.ctx);
        if (PL.hw.context_destroy) PL.hw.context_destroy();
        PL.hw.context_destroy = NULL;
    }
    if (PL.dl) {
        if (PL.running) { PL.unload(); PL.deinit(); }
        dlclose(PL.dl);
    }
    pl_hw_free();
    if (PL.tex) SDL_DestroyTexture(PL.tex);
    if (PL.bz_tex) SDL_DestroyTexture(PL.bz_tex);
    if (PL.audio) SDL_CloseAudioDevice(PL.audio);
    for (int i = 0; i < 4; i++) if (PL.pad[i]) SDL_GameControllerClose(PL.pad[i]);
    free(PL.rom_data);
    if (PL.tmp_rom[0]) unlink(PL.tmp_rom);
    memset(&PL, 0, sizeof PL);
}

/* where the core's library is: downloaded on Android (android.h), in
   EMBER_PLAY_CORES elsewhere. Tries each libretro core for the console
   (PL_CORES). NULL and a reason in why when none is there; why starts with
   "NOTFOUND" when there is none for this device at all */
static const char *pl_core_file(const char *core, char *name, size_t nn, char *why, size_t wn) {
    static char p[PATH_LEN + 128];
    const char *const *list = pl_cores_for(core);
    why[0] = 0;
    for (int i = 0; list && i < 3 && list[i]; i++) {
        snprintf(name, nn, "%s", list[i]);
#ifdef __ANDROID__
        if (an_core_file(list[i], p, sizeof p, why, wn)) return p;
        if (strncmp(why, "NOTFOUND", 8)) return NULL;          /* no internet: don't try the others */
#else
        const char *dir = env_or("EMBER_PLAY_CORES", dk_intern(dk_lib_dir, "cores"));
        snprintf(p, sizeof p, "%s/%s_libretro" CORE_EXT, dir, list[i]);
        if (file_exists(p)) return p;
        snprintf(why, wn, "NOTFOUND: the %s core isn't in %s", list[i], dir);
#endif
    }
    if (!why[0]) snprintf(why, wn, "NOTFOUND: no built-in emulator for %s", core);
    return NULL;
}

#define PL_SYM(field, name) do { *(void **)&PL.field = dlsym(PL.dl, name); if (!PL.field) { snprintf(why, wn, "%s: no %s", core, name); return 0; } } while (0)

static int pl_open(const System *s, const char *rom, char *why, size_t wn) {
    char core[64];
    const char *lib = pl_core_file(s->core, core, sizeof core, why, wn);
    if (!lib) return 0;
    PL.dl = dlopen(lib, RTLD_NOW | RTLD_LOCAL);
    if (!PL.dl) { snprintf(why, wn, "The %s core didn't load: %s", core, dlerror()); return 0; }
    snprintf(PL.core, sizeof PL.core, "%s", core);
    PL_SYM(init, "retro_init");
    PL_SYM(deinit, "retro_deinit");
    PL_SYM(run, "retro_run");
    PL_SYM(reset, "retro_reset");
    PL_SYM(unload, "retro_unload_game");
    PL_SYM(get_info, "retro_get_system_info");
    PL_SYM(get_av, "retro_get_system_av_info");
    PL_SYM(set_env, "retro_set_environment");
    PL_SYM(set_video, "retro_set_video_refresh");
    PL_SYM(set_sample, "retro_set_audio_sample");
    PL_SYM(set_batch, "retro_set_audio_sample_batch");
    PL_SYM(set_poll, "retro_set_input_poll");
    PL_SYM(set_state, "retro_set_input_state");
    PL_SYM(load, "retro_load_game");
    PL_SYM(mem_data, "retro_get_memory_data");
    PL_SYM(mem_size, "retro_get_memory_size");
    PL_SYM(ser_size, "retro_serialize_size");
    PL_SYM(ser, "retro_serialize");
    PL_SYM(unser, "retro_unserialize");

    pl_paths(rom);
    snprintf(PL.optfile, sizeof PL.optfile, "%s/ember/core-options/%s.opt", dk_data_dir, core);
    PL.fmt = RETRO_PIXEL_FORMAT_0RGB1555;
    PL.set_env(pl_env);
    PL.init();
    PL.set_video(pl_video);
    PL.set_sample(pl_sample);
    PL.set_batch(pl_batch);
    PL.set_poll(pl_input_poll);
    PL.set_state(pl_input);

    struct retro_system_info si;
    memset(&si, 0, sizeof si);
    PL.get_info(&si);
    char exts[256];
    snprintf(exts, sizeof exts, " %s ", si.valid_extensions ? si.valid_extensions : "");
    for (char *e = exts; *e; e++) *e = *e == '|' ? ' ' : (char)tolower((unsigned char)*e);

    const char *path = rom;
    if (ext_is(rom, "zip") && !strstr(exts, " zip ") && pl_unzip(rom, exts, PL.tmp_rom, sizeof PL.tmp_rom)) path = PL.tmp_rom;
    struct retro_game_info gi = {path, NULL, 0, NULL};
    size_t n = 0;
    if (!si.need_fullpath) {
        if (!pl_read_file(path, &PL.rom_data, &n)) { snprintf(why, wn, "Could not read the game"); PL.deinit(); return 0; }
        gi.data = PL.rom_data;
        gi.size = n;
    }
    if (!PL.load(&gi)) { snprintf(why, wn, "The %s core couldn't open this game (BIOS missing?)", core); PL.deinit(); return 0; }
    PL.running = 1;
    PL.get_av(&PL.av);
    if (PL.av.timing.fps <= 0) PL.av.timing.fps = 60;
    if (PL.av.timing.sample_rate <= 0) PL.av.timing.sample_rate = 44100;
    if (PL.hw_on && !pl_hw_start(why, wn)) return 0;       /* (pl_close unloads it) */

    SDL_InitSubSystem(SDL_INIT_AUDIO);
    SDL_AudioSpec want, got;
    memset(&want, 0, sizeof want);
    want.freq = (int)lround(PL.av.timing.sample_rate);
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    PL.audio = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);    /* SDL converts to what the device plays */
    if (PL.audio) SDL_PauseAudioDevice(PL.audio, 0);
    else fprintf(stderr, "ember: sound: %s\n", SDL_GetError());

    /* the bezel: made at twice the screen's size (its picture stays sharp
       when the screen has more pixels than Ember's layout) */
    SDL_Rect g;
    SDL_Surface *bz = bezel_compose((int)(s - G.systems), rom, SCREEN_W * 2, SCREEN_H * 2, &g);
    if (bz) {
        PL.bz_tex = SDL_CreateTextureFromSurface(G.ren, bz);
        if (PL.bz_tex) SDL_SetTextureBlendMode(PL.bz_tex, SDL_BLENDMODE_BLEND);
        PL.bz_game = (SDL_Rect){g.x / 2, g.y / 2, g.w / 2, g.h / 2};
        SDL_FreeSurface(bz);
    }

    pl_sram(0);
    if (pref_int("ember/play_resume", 1) && pl_state(0, ".auto")) pl_message("Back where you left off");
    pl_pads_open();
    PL.touch_seen = getenv("EMBER_PLAY_TOUCH") != NULL;     /* dev aid: the touch controls without a touch screen */
    return 1;
}

/* ---- the pause menu ---- */
static const char *PL_MENU[] = {"Resume", "Save state", "Load state", "Restart", "Quit game"};
#define PL_NMENU 5

static void pl_draw(void) {
    SDL_SetRenderDrawColor(G.ren, 0, 0, 0, 255);
    SDL_RenderClear(G.ren);
    if (PL.tex && PL.frame_w > 0) {
        float a = PL.av.geometry.aspect_ratio > 0 ? PL.av.geometry.aspect_ratio : (float)PL.frame_w / PL.frame_h;
        int h = SCREEN_H, w = (int)lroundf(h * a);
        if (w > SCREEN_W) { w = SCREEN_W; h = (int)lroundf(w / a); }
        SDL_Rect src = {0, 0, PL.frame_w, PL.frame_h}, dst = {(SCREEN_W - w) / 2, (SCREEN_H - h) / 2, w, h};
        if (PL.bz_tex) dst = PL.bz_game;                  /* in the bezel's hole */
        SDL_RenderCopy(G.ren, PL.tex, &src, &dst);
        if (PL.bz_tex) SDL_RenderCopy(G.ren, PL.bz_tex, NULL, NULL);
        PL.dst = dst;
    }
    if (PL.touch_seen && !PL.menu) pl_draw_touch(pl_held[0] | PL.touch_bits);
    if (PL.menu) {
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(G.ren, 0, 0, 0, 170);
        SDL_RenderFillRect(G.ren, NULL);
        int w = 320, x = (SCREEN_W - w) / 2, y0 = 100;
        draw_text(G.f_med, "Paused", SCREEN_W / 2, 50, C_ACCENT2, 1, SCREEN_W - 40);
        for (int i = 0; i < PL_NMENU; i++) {
            fill_round(x, y0 + i * 56, w, 46, 12, i == PL.menu_sel ? C_ACCENT : C_PANEL);
            draw_text(G.f_med, PL_MENU[i], SCREEN_W / 2, y0 + i * 56 + 10, C_TEXT, 1, w - 20);
        }
    }
    if ((int)SDL_GetTicks() < PL.msg_until) {
        SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
        fill_round(SCREEN_W / 2 - 220, 64, 440, 40, 12, (Col){0, 0, 0, 180});
        draw_text(G.f_small, PL.msg, SCREEN_W / 2, 74, C_TEXT, 1, 420);
    }
    SDL_RenderPresent(G.ren);
}

static void pl_menu_pick(void) {
    switch (PL.menu_sel) {
    case 0: PL.menu = 0; break;
    case 1: pl_message(pl_state(1, "") ? "State saved" : "Could not save the state"); PL.menu = 0; break;
    case 2: pl_message(pl_state(0, "") ? "State loaded" : "No saved state yet"); PL.menu = 0; break;
    case 3: PL.reset(); PL.menu = 0; break;
    case 4: PL.running = 2; break;                     /* 2: quit */
    }
    if (!PL.menu && PL.audio) { SDL_ClearQueuedAudio(PL.audio); SDL_PauseAudioDevice(PL.audio, 0); }
}

static void pl_menu_open(void) {
    PL.menu = 1;
    PL.menu_sel = 0;
    if (PL.audio) SDL_PauseAudioDevice(PL.audio, 1);
    pl_sram(1);
}

static void pl_menu_key(enum Action a) {
    if (a == A_UP) PL.menu_sel = (PL.menu_sel + PL_NMENU - 1) % PL_NMENU;
    else if (a == A_DOWN) PL.menu_sel = (PL.menu_sel + 1) % PL_NMENU;
    else if (a == A_OK) pl_menu_pick();
    else if (a == A_BACK) { PL.menu_sel = 0; pl_menu_pick(); }
}

/* Plays the game until it is quit. 1, or 0 and why (nothing was started) */
static int play_game(const System *s, const char *rom, char *why, size_t wn) {
    memset(&PL, 0, sizeof PL);
    PL.ff_step = -1;
    why[0] = 0;
    if (!pl_open(s, rom, why, wn)) { pl_close(); return 0; }
    SDL_RenderSetVSync(G.ren, 0);           /* paced by the sound instead (below) */
    double frame_ms = 1000.0 / PL.av.timing.fps;
    Uint32 bytes_per_frame = (Uint32)(PL.av.timing.sample_rate / PL.av.timing.fps) * 4;
    double next = SDL_GetTicks();
    unsigned prev_combo = 0, prev_ff = 0;
    while (PL.running == 1 && G.running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) { G.running = 0; break; }
            if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED) pl_pads_open();
            if (e.type == SDL_APP_WILLENTERBACKGROUND) { pl_sram(1); pl_state(1, ".auto"); if (!PL.menu) pl_menu_open(); }
            if (e.type == SDL_CONTROLLERBUTTONDOWN || e.type == SDL_KEYDOWN) PL.touch_seen = 0;   /* hide the touch controls */
            if (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE) { if (PL.menu) pl_menu_key(A_BACK); else pl_menu_open(); continue; }
            if (e.type == SDL_KEYDOWN && (e.key.keysym.sym == SDLK_ESCAPE || e.key.keysym.sym == SDLK_AC_BACK)) { if (PL.menu) pl_menu_key(A_BACK); else pl_menu_open(); continue; }
            if (!PL.menu) continue;
            if (e.type == SDL_KEYDOWN) pl_menu_key(e.key.keysym.sym == SDLK_UP ? A_UP : e.key.keysym.sym == SDLK_DOWN ? A_DOWN :
                                                   e.key.keysym.sym == SDLK_RETURN || e.key.keysym.sym == SDLK_z ? A_OK : A_NONE);
            if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                Uint8 b = e.cbutton.button;
                pl_menu_key(b == SDL_CONTROLLER_BUTTON_DPAD_UP ? A_UP : b == SDL_CONTROLLER_BUTTON_DPAD_DOWN ? A_DOWN :
                            b == SDL_CONTROLLER_BUTTON_A ? A_OK : b == SDL_CONTROLLER_BUTTON_B ? A_BACK : A_NONE);
            }
            if (e.type == SDL_FINGERDOWN || e.type == SDL_MOUSEBUTTONDOWN) {
                float y = e.type == SDL_FINGERDOWN ? e.tfinger.y * SCREEN_H : (float)e.button.y;
                int i = (int)((y - 100) / 56);
                if (y >= 100 && i >= 0 && i < PL_NMENU) { PL.menu_sel = i; pl_menu_pick(); }
            }
        }
        if (PL.running != 1 || !G.running) break;
        pl_poll();
        /* SELECT + START, or the pause button on the screen */
        unsigned combo = 0;
        for (int p = 0; p < 4; p++) if ((pl_held[p] & (1u << PB_SELECT | 1u << PB_START)) == (1u << PB_SELECT | 1u << PB_START)) combo = 1;
        if (PL.touch_bits & 1u << PL_MENU_BIT) combo = 1;
        if (combo && !prev_combo && !PL.menu) pl_menu_open();
        prev_combo = combo;
        /* SELECT + R2, or the >> button: the next fast-forward speed, or off
           after the fastest (R2 then stays away from the game while SELECT is held) */
        unsigned ff = (PL.touch_bits & 1u << PL_FF_BIT) != 0;
        for (int p = 0; p < 4; p++)
            if ((pl_held[p] & (1u << PB_SELECT | 1u << PB_R2)) == (1u << PB_SELECT | 1u << PB_R2)) { ff = 1; pl_held[p] &= ~(1u << PB_R2); }
        /* one step per press: a trigger or finger that wavers on the line
           within 0.15 s is the same press */
        static Uint32 ff_at;
        if (ff && !prev_ff && !PL.menu && SDL_GetTicks() - ff_at < 150) ff_at = SDL_GetTicks();
        else if (ff && !prev_ff && !PL.menu) {
            ff_at = SDL_GetTicks();
            int n;
            const int *st = pl_ff_steps(&n);
            PL.ff_step = PL.ff_step + 1 >= n ? -1 : PL.ff_step + 1;
            char m[48];
            if (PL.ff_step < 0) snprintf(m, sizeof m, "Fast-forward off");
            else if (st[PL.ff_step]) snprintf(m, sizeof m, "Fast-forward %dx", st[PL.ff_step]);
            else snprintf(m, sizeof m, "Fast-forward max");
            pl_message(m);
            PL.an = 0;
            if (PL.audio) SDL_ClearQueuedAudio(PL.audio);
        }
        prev_ff = ff;

        if (PL.menu) { pl_draw(); SDL_Delay(16); next = SDL_GetTicks(); continue; }
        {
            static Uint32 last;
            Uint32 now = SDL_GetTicks();
            if (last && now - last < 1000) PL.played_ms += now - last;     /* a gap: paused or away */
            last = now;
        }
        if (PL.ctx) SDL_GL_MakeCurrent(G.win, PL.ctx);
        if (PL.ff_step < 0) PL.run();
        else {
            /* fast-forward: several frames for each one shown (Max: as many as
               fit in a frame's time), paced by the clock as the sound is off */
            int n;
            int sp = pl_ff_steps(&n)[PL.ff_step], k = 0;
            Uint32 t0 = SDL_GetTicks();
            do { PL.run(); k++; } while (sp ? k < sp : k < 50 && SDL_GetTicks() - t0 < (Uint32)frame_ms);
        }
        pl_flush_audio();
        pl_draw();
        /* pacing: keep about three frames of sound queued; without sound (or
           while fast-forwarding), the clock */
        if (PL.audio && PL.ff_step < 0) {
            while (SDL_GetQueuedAudioSize(PL.audio) > bytes_per_frame * 3) SDL_Delay(1);
        } else {
            next += frame_ms;
            double now = SDL_GetTicks();
            if (next > now) SDL_Delay((Uint32)(next - now));
            else if (now - next > 100) next = now;
        }
    }
    pl_sram(1);
    pl_state(1, ".auto");
    SDL_RenderSetVSync(G.ren, 1);
    play_add(s->id, rom, (long)(PL.played_ms / 1000));      /* play time (main.c) */
    pl_close();
    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    return 1;
}

/* launch_net(): 1 when the game was ours to play (or to say why not), 0 when
   it goes to an emulator elsewhere. Android: the cores above unless turned
   off (EMBER_PLAY=0); the Linux app: only with EMBER_PLAY=1, to try it out */
static void music_stop(void);
static void preview_stop(void);
static int play_try(const System *s, const char *rom) {
#ifdef __ANDROID__
    if (!strcmp(env_or("EMBER_PLAY", "1"), "0")) return 0;
#else
    if (strcmp(env_or("EMBER_PLAY", "0"), "1")) return 0;
#endif
    if (!pl_cores_for(s->core)) return 0;
    char why[256];
    music_stop();
    preview_stop();
    if (!play_game(s, rom, why, sizeof why)) {
        /* no core for this device: an emulator app can still play it */
        if (!strncmp(why, "NOTFOUND", 8)) { fprintf(stderr, "ember: %s\n", why); return 0; }
        toast(why);
        G.toast_until = SDL_GetTicks() + 6000;
    }
    cloud_auto();                          /* the game's new saves to the cloud (if on) */
    G.last_input = SDL_GetTicks();
    G.held = A_NONE;
    return 1;
}
#else
static int play_try(const void *s, const char *rom) { (void)s; (void)rom; return 0; }
#endif
