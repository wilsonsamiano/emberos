/* ---------- Menu sounds (Settings > Sound > Menu sounds) ----------
 *
 * A soft tick when moving, a chime on A and a lower one on B, like muOS's
 * navigation sounds, at their own level (Quiet or Normal) under the main
 * volume. A theme can bring its own nav-move/nav-ok/nav-back.wav.
 *
 * Played in the launcher with SDL's audio, opened on the first sound and
 * closed again after 2 s without one, so the sound card is free for games and
 * songs (the handhelds' ALSA device takes one program at a time). Nothing is
 * played while a song is on, and the device is closed before a game starts.
 * Included by main.c after the music player.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

static SDL_AudioDeviceID nav_dev;
static SDL_AudioSpec nav_spec;
static Uint32 nav_last;
static int nav_failed;                  /* the sound card wouldn't open: try again later */
static Uint32 nav_failed_at;
static struct { Uint8 *buf; Uint32 len; int tried; unsigned theme; } nav_wav[3];

static void navsnd_close(void) {
    if (nav_dev) { SDL_CloseAudioDevice(nav_dev); nav_dev = 0; }
}

/* the sound, converted to the device's format (loaded once per theme) */
static int nav_load(int k) {
    static const char *NAMES[3] = {"nav-move", "nav-ok", "nav-back"};
    if (nav_wav[k].tried && nav_wav[k].theme == (unsigned)theme_sel) return nav_wav[k].buf != NULL;
    if (nav_wav[k].buf) SDL_free(nav_wav[k].buf);
    nav_wav[k].buf = NULL;
    nav_wav[k].tried = 1;
    nav_wav[k].theme = (unsigned)theme_sel;
    char p[PATH_LEN + 64];
    p[0] = 0;
    if (NTHEMES > 0 && THEMES[theme_sel].sounds[0]) {
        snprintf(p, sizeof p, "%s/%s.wav", THEMES[theme_sel].sounds, NAMES[k]);
        if (!file_exists(p)) p[0] = 0;
    }
    if (!p[0]) snprintf(p, sizeof p, "%s/%s.wav", env_or("EMBER_SOUNDS", SHARE("sounds")), NAMES[k]);
    SDL_AudioSpec ws;
    Uint8 *b;
    Uint32 len;
    if (!SDL_LoadWAV(p, &ws, &b, &len)) return 0;
    SDL_AudioCVT cvt;
    if (SDL_BuildAudioCVT(&cvt, ws.format, ws.channels, ws.freq, nav_spec.format, nav_spec.channels, nav_spec.freq) < 0) { SDL_FreeWAV(b); return 0; }
    cvt.len = (int)len;
    cvt.buf = SDL_malloc((size_t)len * (size_t)(cvt.len_mult > 0 ? cvt.len_mult : 1));
    if (!cvt.buf) { SDL_FreeWAV(b); return 0; }
    memcpy(cvt.buf, b, len);
    SDL_FreeWAV(b);
    if (cvt.needed && SDL_ConvertAudio(&cvt) < 0) { SDL_free(cvt.buf); return 0; }
    nav_wav[k].buf = cvt.buf;
    nav_wav[k].len = (Uint32)(cvt.needed ? cvt.len_cvt : cvt.len);
    return 1;
}

static void navsnd_play(int k) {
    int lvl = pref_int("ember/navsnd", 0);
    if (lvl <= 0 || lvl > 2 || music_playing()) return;
    if (nav_failed && SDL_GetTicks() - nav_failed_at < 10000) return;
    if (!nav_dev) {
        if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { nav_failed = 1; nav_failed_at = SDL_GetTicks(); return; }
        SDL_AudioSpec want;
        SDL_zero(want);
        want.freq = 48000;
        want.format = AUDIO_S16SYS;
        want.channels = 2;
        want.samples = 512;
        nav_dev = SDL_OpenAudioDevice(NULL, 0, &want, &nav_spec, 0);
        if (!nav_dev) { nav_failed = 1; nav_failed_at = SDL_GetTicks(); return; }
        if (nav_spec.format != want.format || nav_spec.freq != want.freq || nav_spec.channels != want.channels)
            for (int i = 0; i < 3; i++) nav_wav[i].tried = 0;     /* convert again for this device */
        nav_failed = 0;
        SDL_PauseAudioDevice(nav_dev, 0);
    }
    if (!nav_load(k)) return;
    static Uint8 *mix;
    static Uint32 mix_cap;
    if (mix_cap < nav_wav[k].len) { free(mix); mix = malloc(nav_wav[k].len); mix_cap = mix ? nav_wav[k].len : 0; }
    if (!mix) return;
    memset(mix, 0, nav_wav[k].len);
    SDL_MixAudioFormat(mix, nav_wav[k].buf, nav_spec.format, nav_wav[k].len, lvl == 1 ? SDL_MIX_MAXVOLUME / 4 : SDL_MIX_MAXVOLUME * 3 / 4);
    SDL_ClearQueuedAudio(nav_dev);           /* a new sound cuts the last one short: never behind the buttons */
    SDL_QueueAudio(nav_dev, mix, nav_wav[k].len);
    nav_last = SDL_GetTicks();
}

/* each button's sound */
static void navsnd(enum Action a) {
    if (G.screen == SCR_SAVER || G.screen == SCR_INTRO) return;
    if (a == A_UP || a == A_DOWN || a == A_LEFT || a == A_RIGHT || a == A_PGUP || a == A_PGDN) navsnd_play(0);
    else if (a == A_OK || a == A_X || a == A_Y) navsnd_play(1);
    else if (a == A_BACK) navsnd_play(2);
}

/* from the main loop: the sound card handed back when the menus are quiet */
static void navsnd_idle(void) {
    if (nav_dev && SDL_GetTicks() - nav_last > 2000 && !SDL_GetQueuedAudioSize(nav_dev)) navsnd_close();
}
