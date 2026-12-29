/* eg.h - the small shared base of Ember OS's built-in games (one header: put
 * `#define EG_IMPL` before including it in exactly one file).
 *
 *   screen   480 high, as wide as the display (720 on the RG34XX, 640 on the
 *            RG35XX family, 854 on a widescreen TV); eg.w / eg.h
 *   input    any controller (the built-in pad and Bluetooth pads, merged by
 *            ember-padd) or a keyboard; buttons by their place on the RG34XX:
 *            A right, B bottom, X top, Y left. "A confirms" follows Settings >
 *            Controls > Confirm button. Holding SELECT + START quits.
 *   sound    a tiny synthesiser (tones and noise with envelopes), no files
 *   text     the system font, three sizes
 *   saves    $HOME/.config/ember-games/<name>.sav (HOME=/roms/.ember)
 *
 * A panel on its side (the RG28XX's 480x640): EMBER_LCD_ROTATE (set by the
 * launcher) turns the picture; the game sees a 640x480 screen.
 * For testing on a PC without a screen: EG_SIZE=720x480, EG_FONT=<ttf>,
 * EG_SCRIPT="wait:30 right a shot:/tmp/1.png ..." plays inputs and saves
 * screenshots (frames at 60 per second), then quits.
 */
#ifndef EG_H
#define EG_H
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct { Uint8 r, g, b, a; } Col;
#define RGB(r, g, b) ((Col){(r), (g), (b), 255})
#define RGBA(r, g, b, a) ((Col){(r), (g), (b), (a)})
/* the Ember palette */
#define C_CHAR RGB(18, 16, 20)
#define C_PANEL RGB(30, 27, 34)
#define C_LINE RGB(52, 48, 58)
#define C_ORANGE RGB(255, 122, 48)
#define C_GOLD RGB(255, 186, 73)
#define C_RED RGB(232, 70, 42)
#define C_CREAM RGB(240, 234, 228)
#define C_DIM RGB(165, 156, 150)

enum { EB_UP, EB_DOWN, EB_LEFT, EB_RIGHT, EB_A, EB_B, EB_X, EB_Y, EB_L, EB_R, EB_L2, EB_R2,
       EB_SELECT, EB_START, EB_N };

typedef struct {
    int w, h;
    SDL_Window *win;
    SDL_Renderer *ren;
    SDL_Texture *rot;       /* a panel on its side (RG28XX): the frame, turned when shown */
    int rot_deg;            /* clockwise: 90 or 270 (EMBER_LCD_ROTATE, from the launcher) */
    TTF_Font *f_big, *f_med, *f_small, *f_huge, *f_tiny;
    char name[32];
    int running;
    int wayland;                    /* 1 on a Wayland desktop, 2 once the window had the focus */
    unsigned frame;
    float dt;                       /* seconds since the last frame (capped) */
    /* input */
    int down[EB_N], was[EB_N], rep[EB_N];
    Uint32 rep_at[EB_N];
    float ax, ay;                   /* left stick (and d-pad), -1..1 */
    float rx, ry;                   /* right stick, -1..1 (0 on models without one) */
    int confirm_b;                  /* Settings: B (the bottom button) confirms */
    int rumble_on;                  /* Settings > Controls > Rumble (1 on, 0 off) */
    int pad_kind;                   /* 0 built-in/other, 1 Xbox, 2 PlayStation */
    Uint32 quit_hold;
    SDL_GameController *pads[8];
    /* script (testing) */
    char *script, *sp;
    int wait_frames, script_hold;
} EG;
extern EG eg;

/* for games that also run on tablets and computers (all optional; set before
   eg_init): a font held in memory, a look at every event first (1 = taken),
   and buttons and a stick held on the screen by fingers */
extern const void *eg_font_mem;
extern int eg_font_mem_len;
extern int (*eg_hook)(const SDL_Event *e);
extern unsigned eg_touch_down;          /* bits: 1 << EB_A ... */
extern float eg_touch_x, eg_touch_y;
int eg_init(const char *name, const char *title);
void eg_quit(void);
/* back to drawing on the screen after drawing into a texture of your own */
void eg_to_screen(void);
int eg_frame(void);                     /* poll input; 0 = time to quit */
void eg_present(void);
void eg_typing(int on);                 /* every frame, in a game with a text field: is it open? */
int eg_held(int b);
int eg_pressed(int b);                  /* just pressed, or auto-repeat for directions */
int eg_ok(void);                        /* the confirm button was pressed */
int eg_back(void);
const char *eg_label(int b);            /* name on the controller in use */
const char *eg_hint(const char *s);     /* "A  place     B  back" with the right names */
/* drawing */
void eg_color(Col c);
void eg_clear(Col c);
void eg_rect(int x, int y, int w, int h, Col c);
void eg_round(int x, int y, int w, int h, int r, Col c);
void eg_frame_round(int x, int y, int w, int h, int r, int t, Col c);
void eg_line(float x1, float y1, float x2, float y2, float t, Col c);
void eg_circle(float cx, float cy, float r, Col c);
void eg_ring(float cx, float cy, float r, float t, Col c);
int eg_text(TTF_Font *f, const char *s, int x, int y, Col c, int align);   /* align 0 left 1 centre 2 right; returns width */
int eg_text_w(TTF_Font *f, const char *s);
void eg_footer(const char *hint);
void eg_blend(int on);
/* sound & rumble */
enum { EW_SINE, EW_SQUARE, EW_TRI, EW_SAW, EW_NOISE };
void eg_tone(float freq, float dur, int wave, float vol, float slide);   /* slide: Hz per second */
void eg_tone_at(float delay, float freq, float dur, int wave, float vol, float slide);
void eg_rumble(float strong, float weak, int ms);
/* saves */
int eg_load(void *data, size_t n);
int eg_save(const void *data, size_t n);
float eg_rand(void);
int eg_randi(int n);

#ifdef EG_IMPL
EG eg;
const void *eg_font_mem;
int eg_font_mem_len;
int (*eg_hook)(const SDL_Event *e);
void (*eg_music)(float *lr, int frames);
unsigned eg_touch_down;
float eg_touch_x, eg_touch_y;

static const char *eg_env(const char *k, const char *d) { const char *v = getenv(k); return v && *v ? v : d; }

/* ---------- sound: 24 voices mixed in the audio callback ---------- */
typedef struct { int on, wave; float freq, slide, t, dur, vol, delay, phase; Uint32 noise; } EGVoice;
static EGVoice eg_voices[24];
static SDL_AudioDeviceID eg_audio;

static void eg_audio_cb(void *ud, Uint8 *stream, int len) {
    (void)ud;
    Sint16 *out = (Sint16 *)stream;
    int frames = len / 4;
    const float rate = 48000.0f;
    static float more[2 * 1024];
    int own = eg_music && frames <= 1024;
    if (own) eg_music(more, frames);
    for (int i = 0; i < frames; i++) {
        float mix = 0;
        for (int v = 0; v < 24; v++) {
            EGVoice *o = &eg_voices[v];
            if (!o->on) continue;
            if (o->delay > 0) { o->delay -= 1.0f / rate; continue; }
            float t = o->t, env;
            float a = 0.006f, rl = o->dur * 0.6f;
            env = t < a ? t / a : (t > o->dur - rl ? (o->dur - t) / rl : 1.0f);
            if (env < 0) env = 0;
            float f = o->freq + o->slide * t;
            if (f < 20) f = 20;
            o->phase += f / rate;
            if (o->phase >= 1) o->phase -= floorf(o->phase);
            float s;
            switch (o->wave) {
            case EW_SQUARE: s = o->phase < 0.5f ? 0.6f : -0.6f; break;
            case EW_TRI: s = 4 * fabsf(o->phase - 0.5f) - 1; break;
            case EW_SAW: s = (2 * o->phase - 1) * 0.6f; break;
            case EW_NOISE: o->noise = o->noise * 1664525u + 1013904223u; s = ((o->noise >> 9) & 0xffff) / 32768.0f - 1.0f; break;
            default: s = sinf(o->phase * 6.2831853f);
            }
            mix += s * env * o->vol;
            o->t += 1.0f / rate;
            if (o->t >= o->dur) o->on = 0;
        }
        mix = tanhf(mix * 0.9f);                /* soft limit */
        for (int c = 0; c < 2; c++) {
            float s = mix * 26000 + (own ? more[i * 2 + c] * 32000 : 0);
            out[i * 2 + c] = (Sint16)(s > 32767 ? 32767 : s < -32767 ? -32767 : s);
        }
    }
}

void eg_tone_at(float delay, float freq, float dur, int wave, float vol, float slide) {
    if (!eg_audio) return;
    SDL_LockAudioDevice(eg_audio);
    int best = 0;
    for (int v = 0; v < 24; v++) { if (!eg_voices[v].on) { best = v; break; } if (eg_voices[v].t > eg_voices[best].t) best = v; }
    eg_voices[best] = (EGVoice){1, wave, freq, slide, 0, dur, vol, delay, 0, 0x1234567u + (Uint32)eg.frame * 7919u};
    SDL_UnlockAudioDevice(eg_audio);
}
void eg_tone(float freq, float dur, int wave, float vol, float slide) { eg_tone_at(0, freq, dur, wave, vol, slide); }

void eg_rumble(float strong, float weak, int ms) {
    if (!eg.rumble_on || eg.script || ms <= 0) return;
    if (strong < 0) strong = 0; else if (strong > 1) strong = 1;
    if (weak < 0) weak = 0; else if (weak > 1) weak = 1;
    Uint16 s = (Uint16)(strong * 65535.0f), w = (Uint16)(weak * 65535.0f);
    for (int i = 0; i < 8; i++)
        if (eg.pads[i]) SDL_GameControllerRumble(eg.pads[i], s, w, (Uint32)ms);
}

/* ---------- saves ---------- */
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#define WIN32_LEAN_AND_MEAN
#define NOGDI                           /* (its RGB is not ours) */
#include <windows.h>
#define mkdir(p, m) _mkdir(p)
#define fsync(fd) _commit(fd)
#define sync() ((void)0)
#define alarm(s) ((void)0)
#define SIGALRM SIGTERM
#define eg_replace(a, b) (MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING) ? 0 : -1)
#else
#define eg_replace rename
#endif
static void eg_save_path(char *p, size_t n) {
    char d[512];
    snprintf(d, sizeof d, "%s/.config", eg_env("HOME", "/roms/.ember"));
    mkdir(d, 0755);
    snprintf(d + strlen(d), sizeof d - strlen(d), "/ember-games");
    mkdir(d, 0755);
    snprintf(p, n, "%s/%s.sav", d, eg.name);
}
int eg_load(void *data, size_t n) {
    char p[600];
    eg_save_path(p, sizeof p);
    FILE *f = fopen(p, "rb");
    if (!f) return 0;
    size_t r = fread(data, 1, n, f);
    fclose(f);
    return r == n;
}
int eg_save(const void *data, size_t n) {
    char p[600], t[620];
    eg_save_path(p, sizeof p);
    snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "wb");
    if (!f) return 0;
    int ok = fwrite(data, 1, n, f) == n;
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) ok = 0;     /* on the card now, even if the power goes */
    if (fclose(f) != 0) ok = 0;
    if (ok) ok = eg_replace(t, p) == 0; else remove(t);
    char d[600];
    snprintf(d, sizeof d, "%s", p);
    char *sl = strrchr(d, '/');
    if (sl) { *sl = 0; int fd = open(d, O_RDONLY); if (fd >= 0) { fsync(fd); close(fd); } }
    return ok;
}

static Uint32 eg_rng = 2463534242u;
float eg_rand(void) { eg_rng ^= eg_rng << 13; eg_rng ^= eg_rng >> 17; eg_rng ^= eg_rng << 5; return (eg_rng >> 8) / 16777216.0f; }
int eg_randi(int n) { return n > 0 ? (int)(eg_rand() * n) % n : 0; }

/* ---------- start and stop ---------- */
static int eg_read_int(const char *p, int d) {
    FILE *f = fopen(p, "r");
    if (!f) return d;
    int v = d;
    if (fscanf(f, "%d", &v) != 1) v = d;
    fclose(f);
    return v;
}

static TTF_Font *eg_font(int size) {
    const char *paths[] = {eg_env("EG_FONT", ""), "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
                           "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", NULL};
    if (eg_font_mem && !paths[0][0]) return TTF_OpenFontRW(SDL_RWFromConstMem(eg_font_mem, eg_font_mem_len), 1, size);
    for (int i = 0; paths[i]; i++) {
        if (!paths[i][0]) continue;
        TTF_Font *f = TTF_OpenFont(paths[i], size);
        if (f) return f;
    }
    return NULL;
}

/* the built-in pad as ember-padd presents it, and the RG34XX's button order */
#define EG_H700_MAP "190000004b480000df14000000010000,H700 Gamepad,a:b1,b:b0,x:b2,y:b3,leftshoulder:b4,rightshoulder:b5,lefttrigger:b6,righttrigger:b7,back:b8,start:b9,guide:b10,leftstick:b11,rightstick:b12,dpup:b13,dpdown:b14,dpleft:b15,dpright:b16,leftx:a0,lefty:a1,rightx:a2,righty:a3,platform:Linux,"

static void eg_open_pads(void) {
    for (int i = 0; i < 8; i++) if (eg.pads[i]) { SDL_GameControllerClose(eg.pads[i]); eg.pads[i] = NULL; }
    int k = 0;
    for (int i = 0; i < SDL_NumJoysticks() && k < 8; i++)
        if (SDL_IsGameController(i)) eg.pads[k++] = SDL_GameControllerOpen(i);
}

/* Typed letters are wanted now, or no longer. Wayland sends them without text input being on, so nothing opens there. */
void eg_typing(int on) {
    if (eg.wayland == 2 && SDL_GetEventState(SDL_TEXTINPUT) != (on ? SDL_ENABLE : SDL_DISABLE)) SDL_EventState(SDL_TEXTINPUT, on ? SDL_ENABLE : SDL_DISABLE);
}

int eg_init(const char *name, const char *title) {
    memset(&eg, 0, sizeof eg);
    snprintf(eg.name, sizeof eg.name, "%s", name);
    eg.script = getenv("EG_SCRIPT");
    eg.sp = eg.script;
    if (eg.script) SDL_setenv("SDL_VIDEODRIVER", "offscreen", 0);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0 &&
        SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "%s: SDL: %s\n", name, SDL_GetError());
        return 0;
    }
    const char *drv = SDL_GetCurrentVideoDriver();
    eg.wayland = drv && !strcmp(drv, "wayland");
    SDL_GameControllerAddMapping(EG_H700_MAP);
    const char *dbf = getenv("SDL_GAMECONTROLLERCONFIG_FILE");
    if (dbf) SDL_GameControllerAddMappingsFromFile(dbf);
    TTF_Init();
    IMG_Init(IMG_INIT_PNG);
    /* 480 high, as wide as the display */
    int dw = 720, dh = 480;
    SDL_DisplayMode dm;
    const char *sz = getenv("EG_SIZE");
    if (sz && sscanf(sz, "%dx%d", &dw, &dh) == 2) { }
    else if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w > 0 && dm.h > 0) { dw = dm.w; dh = dm.h; }
#ifdef __ANDROID__
    if (dh > dw) { int t = dw; dw = dh; dh = t; }        /* asked before the screen has turned */
#endif
    /* the launcher turns its picture on a panel mounted on its side: so do we */
    int turn = atoi(eg_env("EMBER_LCD_ROTATE", "0"));
    int pdw = dw, pdh = dh;              /* the window, as the panel has it */
    if ((turn == 90 || turn == 270) && dh > dw) { eg.rot_deg = turn; dw = pdh; dh = pdw; }
    eg.h = 480;
    eg.w = (dw * 480 / dh + 1) & ~1;
    if (eg.w < 640) eg.w = 640;          /* squarer (the RG CubeXX's 720x720): bars above and below */
    if (eg.w > 960) eg.w = 960;
    Uint32 fl = eg.script ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP;
    if (!eg.script && *eg_env("EG_WINDOWED", "")) {      /* the desktop launcher is in a window */
        fl = SDL_WINDOW_RESIZABLE;
        if (!sz) { dw = 1280; dh = 720; eg.w = 854; }
    }
    eg.win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, eg.script ? eg.w : eg.rot_deg ? pdw : dw, eg.script ? eg.h : eg.rot_deg ? pdh : dh, fl);
    if (!eg.win) { fprintf(stderr, "%s: window: %s\n", name, SDL_GetError()); return 0; }
    eg.ren = SDL_CreateRenderer(eg.win, -1, eg.script ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!eg.ren) eg.ren = SDL_CreateRenderer(eg.win, -1, SDL_RENDERER_SOFTWARE);
    if (!eg.ren) return 0;
    if (eg.rot_deg && !eg.script) {
        /* drawn 1:1 into a frame of eg.w x eg.h; the window gets no logical size */
        eg.rot = SDL_CreateTexture(eg.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, eg.w, eg.h);
        if (!eg.rot || SDL_SetRenderTarget(eg.ren, eg.rot) != 0) {
            if (eg.rot) SDL_DestroyTexture(eg.rot);
            eg.rot = NULL;
        }
    }
    if (!eg.rot) SDL_RenderSetLogicalSize(eg.ren, eg.w, eg.h);
    SDL_ShowCursor(SDL_DISABLE);
    eg.f_huge = eg_font(64); eg.f_big = eg_font(40); eg.f_med = eg_font(24); eg.f_small = eg_font(17); eg.f_tiny = eg_font(12);
    if (!eg.f_med) { fprintf(stderr, "%s: no font\n", name); return 0; }
    /* settings the launcher keeps */
    const char *home = eg_env("HOME", "/roms/.ember");
    char p[512];
    snprintf(p, sizeof p, "%s/ember/confirm_b", home);
    eg.confirm_b = eg_read_int(p, 0) == 1;
    {
        int r = eg_read_int(eg_env("EMBER_RUMBLE_RUN", "/run/ember-rumble"), -1);
        if (r >= 0) eg.rumble_on = r != 0;
        else { snprintf(p, sizeof p, "%s/ember/rumble", home); eg.rumble_on = eg_read_int(p, 0) != 2; }
    }
    /* sound */
    SDL_AudioSpec want, got;
    memset(&want, 0, sizeof want);
    want.freq = 48000; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512; want.callback = eg_audio_cb;
    eg_audio = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
    if (eg_audio) SDL_PauseAudioDevice(eg_audio, 0);
    eg_open_pads();
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        fprintf(stderr, "%s: pad %d \"%s\" %s\n", name, i, SDL_JoystickNameForIndex(i), SDL_IsGameController(i) ? "mapped" : "not mapped");
    eg_rng ^= (Uint32)SDL_GetTicks() * 2654435761u ^ (Uint32)time(NULL);
    eg.running = 1;
    return 1;
}

void eg_quit(void) {
    /* The kernel frees the screen, the sound card and the controllers when we
       exit; going through SDL's own shutdown only adds ways to get stuck. A
       watchdog ends us regardless after three seconds. */
    fprintf(stderr, "%s: quitting\n", eg.name);
    signal(SIGALRM, SIG_DFL);
    alarm(3);
    if (eg_audio) SDL_PauseAudioDevice(eg_audio, 1);
    for (int i = 0; i < 8; i++) if (eg.pads[i]) SDL_GameControllerRumble(eg.pads[i], 0, 0, 1);
    sync();
    fprintf(stderr, "%s: bye\n", eg.name);
    if (!eg.script) _exit(0);
    if (eg_audio) SDL_CloseAudioDevice(eg_audio);
    for (int i = 0; i < 8; i++) if (eg.pads[i]) SDL_GameControllerClose(eg.pads[i]);
    if (eg.rot) SDL_DestroyTexture(eg.rot);
    eg.rot = NULL;
    if (eg.ren) SDL_DestroyRenderer(eg.ren);
    if (eg.win) SDL_DestroyWindow(eg.win);
    TTF_Quit();
    SDL_Quit();
}

/* ---------- input ---------- */
static int eg_key_button(SDL_Keycode k) {
    switch (k) {
    case SDLK_UP: return EB_UP; case SDLK_DOWN: return EB_DOWN; case SDLK_LEFT: return EB_LEFT; case SDLK_RIGHT: return EB_RIGHT;
    case SDLK_RETURN: case SDLK_z: case SDLK_SPACE: return EB_A;
    case SDLK_ESCAPE: case SDLK_x: case SDLK_BACKSPACE: return EB_B;
    case SDLK_c: return EB_X; case SDLK_v: return EB_Y; case SDLK_q: return EB_L; case SDLK_w: return EB_R;
    case SDLK_1: return EB_L2; case SDLK_2: return EB_R2; case SDLK_TAB: return EB_SELECT; case SDLK_p: return EB_START;
    default: return -1;
    }
}

/* EG_SCRIPT words: up down left right a b x y l r l2 r2 select start (a tap),
   hold:a / release:a, wait:N frames, shot:file.png */
static void eg_script_step(int pressed[EB_N]) {
    static const char *names[EB_N] = {"up", "down", "left", "right", "a", "b", "x", "y", "l", "r", "l2", "r2", "select", "start"};
    static int tap = -1;
    if (tap >= 0) { tap = -1; }
    if (eg.wait_frames > 0) { eg.wait_frames--; return; }
    while (eg.sp && *eg.sp == ' ') eg.sp++;
    if (!eg.sp || !*eg.sp) { eg.running = 0; return; }
    char w[256];
    int n = 0;
    while (eg.sp[n] && eg.sp[n] != ' ' && n < 255) { w[n] = eg.sp[n]; n++; }
    w[n] = 0;
    eg.sp += n;
    if (!strncmp(w, "wait:", 5)) { eg.wait_frames = atoi(w + 5); return; }
    if (!strncmp(w, "shot:", 5)) {
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, eg.w, eg.h, 32, SDL_PIXELFORMAT_ARGB8888);
        if (s) { SDL_RenderReadPixels(eg.ren, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch); IMG_SavePNG(s, w + 5); SDL_FreeSurface(s); }
        return;
    }
    int hold = !strncmp(w, "hold:", 5), rel = !strncmp(w, "release:", 8);
    const char *b = hold ? w + 5 : rel ? w + 8 : w;
    for (int i = 0; i < EB_N; i++)
        if (!strcmp(b, names[i])) {
            if (hold) eg.script_hold |= 1 << i;
            else if (rel) eg.script_hold &= ~(1 << i);
            else { pressed[i] = 1; tap = i; }
        }
    eg.wait_frames = 2;
}

int eg_frame(void) {
    static Uint32 last;
    Uint32 now = SDL_GetTicks();
    eg.dt = last ? (now - last) / 1000.0f : 1 / 60.0f;
    if (eg.script) eg.dt = 1 / 60.0f;
    if (eg.dt > 0.05f) eg.dt = 0.05f;
    last = now;
    eg.frame++;
    memcpy(eg.was, eg.down, sizeof eg.down);
    int kb[EB_N] = {0}, tapped[EB_N] = {0};
    static int kbdown[EB_N];
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (eg_hook && eg_hook(&e)) continue;
        if (e.type == SDL_QUIT) { fprintf(stderr, "%s: asked to quit\n", eg.name); eg.running = 0; }
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED && eg.wayland == 1) {
            /* With a keyboard attached, SDL turns text input on by itself. On Wayland that tells the desktop that a
               text field is open, and its on-screen keyboard covers the game. Wayfire only listens to this once the
               window has the focus. A game that types calls eg_typing. */
            eg.wayland = 2;
            SDL_StopTextInput();
        }
        if (e.type == SDL_CONTROLLERDEVICEADDED || e.type == SDL_CONTROLLERDEVICEREMOVED) eg_open_pads();
        if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
            int b = eg_key_button(e.key.keysym.sym);
            if (b >= 0) kbdown[b] = e.type == SDL_KEYDOWN;
        }
    }
    memcpy(kb, kbdown, sizeof kb);
    if (eg.script) eg_script_step(tapped);
    /* controllers */
    static const SDL_GameControllerButton map[EB_N] = {
        SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_INVALID, SDL_CONTROLLER_BUTTON_INVALID,
        SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START};
    /* by label: the built-in pad's mapping (EG_H700_MAP) names its A, B, X, Y
       as printed, and ember-padd hands Bluetooth pads over the same way */
    float ax = 0, ay = 0, rx = 0, ry = 0;
    for (int b = 0; b < EB_N; b++) eg.down[b] = kb[b] || tapped[b] || (eg.script_hold >> b & 1) || (eg_touch_down >> b & 1);
    for (int p = 0; p < 8; p++) {
        SDL_GameController *c = eg.pads[p];
        if (!c) continue;
        for (int b = 0; b < EB_N; b++)
            if (map[b] != SDL_CONTROLLER_BUTTON_INVALID && SDL_GameControllerGetButton(c, map[b])) eg.down[b] = 1;
        if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 12000) eg.down[EB_L2] = 1;
        if (SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 12000) eg.down[EB_R2] = 1;
        float x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f, y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
        if (fabsf(x) > fabsf(ax)) ax = x;
        if (fabsf(y) > fabsf(ay)) ay = y;
        float x2 = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTX) / 32767.0f, y2 = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_RIGHTY) / 32767.0f;
        if (fabsf(x2) > fabsf(rx)) rx = x2;
        if (fabsf(y2) > fabsf(ry)) ry = y2;
    }
    if (eg_touch_x || eg_touch_y) { ax = eg_touch_x; ay = eg_touch_y; }
    /* stick dead zone; it also moves the d-pad */
    eg.rx = sqrtf(rx * rx + ry * ry) < 0.3f ? 0 : rx;
    eg.ry = sqrtf(rx * rx + ry * ry) < 0.3f ? 0 : ry;
    eg.ax = fabsf(ax) < 0.2f ? 0 : ax;
    eg.ay = fabsf(ay) < 0.2f ? 0 : ay;
    if (eg.ax < -0.5f) eg.down[EB_LEFT] = 1;
    if (eg.ax > 0.5f) eg.down[EB_RIGHT] = 1;
    if (eg.ay < -0.5f) eg.down[EB_UP] = 1;
    if (eg.ay > 0.5f) eg.down[EB_DOWN] = 1;
    if (eg.down[EB_LEFT] || eg.down[EB_RIGHT] || eg.down[EB_UP] || eg.down[EB_DOWN]) {
        if (!eg.ax && eg.down[EB_LEFT] != eg.down[EB_RIGHT]) eg.ax = eg.down[EB_LEFT] ? -1 : 1;
        if (!eg.ay && eg.down[EB_UP] != eg.down[EB_DOWN]) eg.ay = eg.down[EB_UP] ? -1 : 1;
    }
    /* auto-repeat for directions */
    for (int b = 0; b < EB_N; b++) {
        eg.rep[b] = 0;
        if (b > EB_RIGHT) continue;
        if (eg.down[b] && !eg.was[b]) eg.rep_at[b] = now + 300;
        else if (eg.down[b] && now >= eg.rep_at[b]) { eg.rep[b] = 1; eg.rep_at[b] = now + 90; }
    }
    /* MENU (the guide button) quits at once */
    int guide = 0;
    for (int p = 0; p < 8; p++) if (eg.pads[p] && SDL_GameControllerGetButton(eg.pads[p], SDL_CONTROLLER_BUTTON_GUIDE)) guide = 1;
    static int guide_was;
    if (guide && !guide_was) { fprintf(stderr, "%s: MENU pressed, quitting\n", eg.name); eg.running = 0; }
    guide_was = guide;
    if (eg.down[EB_SELECT] != eg.was[EB_SELECT] || eg.down[EB_START] != eg.was[EB_START])
        fprintf(stderr, "%s: select %d start %d (pads %d)\n", eg.name, eg.down[EB_SELECT], eg.down[EB_START], SDL_NumJoysticks());
    /* SELECT + START held for a second quits */
    if (eg.down[EB_SELECT] && eg.down[EB_START]) {
        if (!eg.quit_hold) eg.quit_hold = now ? now : 1;
        else if (now - eg.quit_hold > 1000) { if (eg.running) fprintf(stderr, "%s: SELECT+START, quitting\n", eg.name); eg.running = 0; }
    } else eg.quit_hold = 0;
    /* what kind of pad was used last (ember-padd), for the button names */
    if (eg.frame % 30 == 1) {
        FILE *f = fopen("/run/ember-pad-kind", "r");
        char b[24] = "";
        if (f) { if (!fgets(b, sizeof b, f)) b[0] = 0; fclose(f); }
        eg.pad_kind = !strncmp(b, "xbox", 4) ? 1 : !strncmp(b, "playstation", 11) ? 2 : 0;
    }
    return eg.running;
}

int eg_held(int b) { return eg.down[b]; }
int eg_pressed(int b) { return (eg.down[b] && !eg.was[b]) || eg.rep[b]; }
int eg_ok(void) { return eg_pressed(eg.confirm_b ? EB_B : EB_A); }
int eg_back(void) { return eg_pressed(eg.confirm_b ? EB_A : EB_B); }

const char *eg_label(int b) {
    static const char *xb[4] = {"A", "B", "Y", "X"}, *ps[4] = {"\xE2\x9C\x95", "\xE2\x97\x8B", "\xE2\x96\xB3", "\xE2\x96\xA1"},
                      *n[4] = {"A", "B", "X", "Y"};
    int k = b == EB_A ? 0 : b == EB_B ? 1 : b == EB_X ? 2 : b == EB_Y ? 3 : -1;
    if (k < 0) {
        static const char *o[EB_N] = {"UP", "DOWN", "LEFT", "RIGHT", "", "", "", "", "L", "R", "L2", "R2", "SELECT", "START"};
        return o[b];
    }
    return eg.pad_kind == 1 ? xb[k] : eg.pad_kind == 2 ? ps[k] : n[k];
}

/* "A  place     B  back": A and B swapped when B confirms, named for the pad */
const char *eg_hint(const char *s) {
    static char out[400];
    size_t o = 0;
    for (const char *c = s; *c && o + 8 < sizeof out; c++) {
        if ((*c == 'A' || *c == 'B' || *c == 'X' || *c == 'Y') && (c == s || c[-1] == ' ') && (c[1] == ' ' || !c[1])) {
            int b = *c == 'A' ? EB_A : *c == 'B' ? EB_B : *c == 'X' ? EB_X : EB_Y;
            if (eg.confirm_b && (b == EB_A || b == EB_B)) b = b == EB_A ? EB_B : EB_A;
            const char *l = eg_label(b);
            size_t n = strlen(l);
            memcpy(out + o, l, n);
            o += n;
        } else out[o++] = *c;
    }
    out[o] = 0;
    return out;
}

/* ---------- drawing ---------- */
void eg_blend(int on) { SDL_SetRenderDrawBlendMode(eg.ren, on ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE); }
void eg_color(Col c) { SDL_SetRenderDrawColor(eg.ren, c.r, c.g, c.b, c.a); }
void eg_clear(Col c) { eg_color(c); SDL_RenderClear(eg.ren); }
void eg_rect(int x, int y, int w, int h, Col c) {
    eg_blend(c.a < 255);
    eg_color(c);
    SDL_Rect r = {x, y, w, h};
    SDL_RenderFillRect(eg.ren, &r);
}
void eg_round(int x, int y, int w, int h, int r, Col c) {
    eg_blend(c.a < 255);
    eg_color(c);
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    for (int i = 0; i < h; i++) {
        int dy = i < r ? r - i : (i >= h - r ? i - (h - r - 1) : 0), in = 0;
        if (dy > 0) in = (int)(r - sqrtf((float)(r * r - dy * dy)) + 0.5f);
        SDL_RenderDrawLine(eg.ren, x + in, y + i, x + w - 1 - in, y + i);
    }
}
void eg_frame_round(int x, int y, int w, int h, int r, int t, Col c) {
    /* outline: the shape minus a smaller one, drawn as rows */
    eg_blend(c.a < 255);
    eg_color(c);
    if (r * 2 > h) r = h / 2;
    for (int i = 0; i < h; i++) {
        int dy = i < r ? r - i : (i >= h - r ? i - (h - r - 1) : 0), in = 0;
        if (dy > 0) in = (int)(r - sqrtf((float)(r * r - dy * dy)) + 0.5f);
        int ri = r - t, j = i - t, hin = h - 2 * t, inn = -1;
        if (j >= 0 && j < hin) {
            int dy2 = j < ri ? ri - j : (j >= hin - ri ? j - (hin - ri - 1) : 0);
            inn = dy2 > 0 && ri > 0 ? (int)(ri - sqrtf((float)(ri * ri - dy2 * dy2)) + 0.5f) : 0;
        }
        if (inn < 0) SDL_RenderDrawLine(eg.ren, x + in, y + i, x + w - 1 - in, y + i);
        else {
            SDL_RenderDrawLine(eg.ren, x + in, y + i, x + t + inn - 1, y + i);
            SDL_RenderDrawLine(eg.ren, x + w - t - inn, y + i, x + w - 1 - in, y + i);
        }
    }
}
void eg_line(float x1, float y1, float x2, float y2, float t, Col c) {
    /* a thick line as a filled quad */
    float dx = x2 - x1, dy = y2 - y1, l = sqrtf(dx * dx + dy * dy);
    if (l < 0.01f) { eg_circle(x1, y1, t / 2, c); return; }
    float nx = -dy / l * t / 2, ny = dx / l * t / 2;
    SDL_Color sc = {c.r, c.g, c.b, c.a};
    SDL_Vertex v[4] = {{{x1 + nx, y1 + ny}, sc, {0, 0}}, {{x1 - nx, y1 - ny}, sc, {0, 0}},
                       {{x2 - nx, y2 - ny}, sc, {0, 0}}, {{x2 + nx, y2 + ny}, sc, {0, 0}}};
    int idx[6] = {0, 1, 2, 0, 2, 3};
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(eg.ren, NULL, v, 4, idx, 6);
}
void eg_circle(float cx, float cy, float r, Col c) {
    enum { N = 40 };
    SDL_Vertex v[N + 1];
    int idx[N * 3];
    SDL_Color sc = {c.r, c.g, c.b, c.a};
    v[0] = (SDL_Vertex){{cx, cy}, sc, {0, 0}};
    for (int i = 0; i < N; i++) {
        float a = i * 6.2831853f / N;
        v[i + 1] = (SDL_Vertex){{cx + cosf(a) * r, cy + sinf(a) * r}, sc, {0, 0}};
        idx[i * 3] = 0; idx[i * 3 + 1] = i + 1; idx[i * 3 + 2] = (i + 1) % N + 1;
    }
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(eg.ren, NULL, v, N + 1, idx, N * 3);
}
void eg_ring(float cx, float cy, float r, float t, Col c) {
    enum { N = 48 };
    SDL_Vertex v[N * 2];
    int idx[N * 6];
    SDL_Color sc = {c.r, c.g, c.b, c.a};
    for (int i = 0; i < N; i++) {
        float a = i * 6.2831853f / N;
        v[i * 2] = (SDL_Vertex){{cx + cosf(a) * (r + t / 2), cy + sinf(a) * (r + t / 2)}, sc, {0, 0}};
        v[i * 2 + 1] = (SDL_Vertex){{cx + cosf(a) * (r - t / 2), cy + sinf(a) * (r - t / 2)}, sc, {0, 0}};
        int j = (i + 1) % N;
        int q[6] = {i * 2, i * 2 + 1, j * 2 + 1, i * 2, j * 2 + 1, j * 2};
        memcpy(&idx[i * 6], q, sizeof q);
    }
    SDL_SetRenderDrawBlendMode(eg.ren, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(eg.ren, NULL, v, N * 2, idx, N * 6);
}

/* text with a small cache (most strings are drawn every frame) */
typedef struct { TTF_Font *f; Col c; char s[128]; SDL_Texture *t; int w, h; unsigned used; } EGText;
static EGText eg_tc[96];
static EGText *eg_text_get(TTF_Font *f, const char *s, Col c) {
    if (!f || !s || !*s) return NULL;
    int lru = 0;
    for (int i = 0; i < 96; i++) {
        EGText *e = &eg_tc[i];
        if (e->t && e->f == f && !memcmp(&e->c, &c, sizeof c) && !strcmp(e->s, s)) { e->used = eg.frame; return e; }
        if (eg_tc[i].used < eg_tc[lru].used) lru = i;
    }
    EGText *e = &eg_tc[lru];
    if (e->t) SDL_DestroyTexture(e->t);
    memset(e, 0, sizeof *e);
    SDL_Surface *sf = TTF_RenderUTF8_Blended(f, s, (SDL_Color){c.r, c.g, c.b, 255});
    if (!sf) return NULL;
    e->t = SDL_CreateTextureFromSurface(eg.ren, sf);
    e->w = sf->w; e->h = sf->h;
    SDL_FreeSurface(sf);
    if (e->t && c.a < 255) SDL_SetTextureAlphaMod(e->t, c.a);
    e->f = f; e->c = c; e->used = eg.frame;
    snprintf(e->s, sizeof e->s, "%s", s);
    return e->t ? e : NULL;
}
int eg_text(TTF_Font *f, const char *s, int x, int y, Col c, int align) {
    EGText *e = eg_text_get(f, s, c);
    if (!e) return 0;
    SDL_Rect r = {align == 1 ? x - e->w / 2 : align == 2 ? x - e->w : x, y, e->w, e->h};
    SDL_RenderCopy(eg.ren, e->t, NULL, &r);
    return e->w;
}
int eg_text_w(TTF_Font *f, const char *s) { int w = 0; if (f && s) TTF_SizeUTF8(f, s, &w, NULL); return w; }
void eg_footer(const char *hint) {
    eg_rect(0, eg.h - 34, eg.w, 34, C_PANEL);
    eg_text(eg.f_small, eg_hint(hint), 18, eg.h - 27, C_DIM, 0);
}

void eg_to_screen(void) { SDL_SetRenderTarget(eg.ren, eg.rot); }

void eg_present(void) {
    if (eg.rot) {
        int ow = 0, oh = 0;
        SDL_SetRenderTarget(eg.ren, NULL);
        SDL_GetRendererOutputSize(eg.ren, &ow, &oh);
        SDL_SetRenderDrawColor(eg.ren, 0, 0, 0, 255);
        SDL_RenderClear(eg.ren);
        SDL_Rect d = {(ow - eg.w) / 2, (oh - eg.h) / 2, eg.w, eg.h};
        SDL_RenderCopyEx(eg.ren, eg.rot, NULL, &d, eg.rot_deg, NULL, SDL_FLIP_NONE);
        SDL_RenderPresent(eg.ren);
        SDL_SetRenderTarget(eg.ren, eg.rot);
        return;
    }
    SDL_RenderPresent(eg.ren);
    if (eg.script) SDL_Delay(getenv("EG_REALTIME") ? 16 : 1);    /* (EG_REALTIME: two copies playing together) */
}
#endif /* EG_IMPL */
#endif /* EG_H */
