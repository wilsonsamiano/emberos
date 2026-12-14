/*
 * The Android app (built with -DEMBER_DESKTOP on __ANDROID__): what differs
 * from the computer app. Included by desktop.h only.
 *
 *  - Games start in other apps (RetroArch, PPSSPP, Dolphin...) as Android
 *    "intents". The Java side (android/app/src/main/java/.../EmberActivity.java)
 *    builds them from emulators-android.cfg; an_launch() hands it the game.
 *  - The games folder is picked with Android's folder picker (SetupActivity
 *    and Settings > Library > Games folder & emulators). The picked folder is
 *    written to <data>/ember/roms_dir, which dk_init() reads like --roms;
 *    an_event() picks up a new one when Ember comes back to the front.
 *  - Touch: a tap is a mouse click, a long press a right click, a swipe
 *    scrolls (moves the selection), as with the arrows.
 *
 * Nothing here has run on a real phone or tablet yet (see android/README.md).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <jni.h>
#include <android/log.h>

/* emus.h sorts versions with strverscmp(), which Android's C library may not
   have: ours, for "1.10" > "1.9" */
static int an_strverscmp(const char *a, const char *b) {
    while (*a && *b) {
        if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
            char *ea, *eb;
            unsigned long long x = strtoull(a, &ea, 10), y = strtoull(b, &eb, 10);
            if (x != y) return x < y ? -1 : 1;
            a = ea; b = eb;
            continue;
        }
        if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
        a++; b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}
#define strverscmp an_strverscmp

static void handle(enum Action a);
static void rescan(void);

/* The consoles that need a strong device, and the tier each needs
   (DeviceTier.java sets EMBER_TIER from the GPU, memory and processor).
   Below that they are left out of the list altogether, emulator app or not. */
static const struct { const char *id; int tier; } AN_HEAVY[] = {
    {"n64", 1}, {"nds", 1}, {"psp", 1},
    {"dreamcast", 2}, {"naomi", 2},
    {"gc", 3}, {"wii", 3}, {"ps2", 3}, {"n3ds", 3},
};
static int an_system_allowed(const char *id) {
    int tier = atoi(env_or("EMBER_TIER", "0"));
    for (size_t i = 0; i < sizeof AN_HEAVY / sizeof AN_HEAVY[0]; i++)
        if (!strcmp(id, AN_HEAVY[i].id)) return tier >= AN_HEAVY[i].tier;
    return 1;
}

/* a Java string from UTF-8 bytes (NewStringUTF wants Java's own variant,
   which differs for emoji and other 4-byte letters in file names) */
static jstring an_str(JNIEnv *env, const char *s) {
    jsize n = (jsize)strlen(s);
    jbyteArray b = (*env)->NewByteArray(env, n);
    if (!b) return NULL;
    (*env)->SetByteArrayRegion(env, b, 0, n, (const jbyte *)s);
    jclass sc = (*env)->FindClass(env, "java/lang/String");
    jmethodID ctor = (*env)->GetMethodID(env, sc, "<init>", "([BLjava/lang/String;)V");
    jstring cs = (*env)->NewStringUTF(env, "UTF-8");
    jstring r = (jstring)(*env)->NewObject(env, sc, ctor, b, cs);
    (*env)->DeleteLocalRef(env, b);
    (*env)->DeleteLocalRef(env, cs);
    (*env)->DeleteLocalRef(env, sc);
    return r;
}

/* calls EmberActivity.<name>(String...): its answer in out (may be NULL);
   0, or -1 when the call itself failed */
static int an_call(const char *name, const char *const *args, int nargs, char *out, size_t n) {
    JNIEnv *env = (JNIEnv *)SDL_AndroidGetJNIEnv();
    jobject act = (jobject)SDL_AndroidGetActivity();
    if (out && n) out[0] = 0;
    if (!env || !act) return -1;
    char sig[128] = "(";
    for (int i = 0; i < nargs; i++) strcat(sig, "Ljava/lang/String;");
    strcat(sig, ")Ljava/lang/String;");
    jclass cls = (*env)->GetObjectClass(env, act);
    jmethodID m = (*env)->GetMethodID(env, cls, name, sig);
    int ret = -1;
    if (m) {
        jvalue v[8];
        for (int i = 0; i < nargs && i < 8; i++) v[i].l = an_str(env, args[i] ? args[i] : "");
        jstring r = (jstring)(*env)->CallObjectMethodA(env, act, m, v);
        if ((*env)->ExceptionCheck(env)) { (*env)->ExceptionDescribe(env); (*env)->ExceptionClear(env); }
        else ret = 0;
        if (r && out && n) {
            const char *c = (*env)->GetStringUTFChars(env, r, NULL);
            if (c) { snprintf(out, n, "%s", c); (*env)->ReleaseStringUTFChars(env, r, c); }
        }
        if (r) (*env)->DeleteLocalRef(env, r);
        for (int i = 0; i < nargs && i < 8; i++) if (v[i].l) (*env)->DeleteLocalRef(env, v[i].l);
    } else if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    (*env)->DeleteLocalRef(env, cls);
    (*env)->DeleteLocalRef(env, act);
    return ret;
}

/* a game in an emulator app: counted as played until Ember is back in front */
static struct { char sys[32], rom[PATH_LEN]; time_t t0; } an_away;
static void play_add(const char *sys, const char *path, long secs);
static void cloud_auto(void);

/* starts the game in its emulator app; a message when it couldn't */
static void an_launch(const System *s, const char *rom) {
    static char msg[256];
    const char *args[] = {s->id, s->name, s->core, rom};
    __android_log_print(ANDROID_LOG_INFO, "ember", "launching %s (%s, %s)", rom, s->id, s->core);
    if (an_call("launchGame", args, 4, msg, sizeof msg) != 0) snprintf(msg, sizeof msg, "Could not start the emulator");
    if (msg[0]) { toast(msg); G.toast_until = SDL_GetTicks() + 6000; return; }
    snprintf(an_away.sys, sizeof an_away.sys, "%s", s->id);
    snprintf(an_away.rom, sizeof an_away.rom, "%s", rom);
    an_away.t0 = time(NULL);
}

/* back from an emulator app: its play time (GUESS: the time away, at most
   12 hours, as Android doesn't say when the game itself ended), its saves */
static void an_back(void) {
    if (!an_away.t0) return;
    long secs = (long)(time(NULL) - an_away.t0);
    if (secs > 0 && secs < 12 * 3600) play_add(an_away.sys, an_away.rom, secs);
    an_away.t0 = 0;
    cloud_auto();
}

/* a built-in emulator (play.h): <files>/cores/<core>_libretro_android.so,
   downloaded from libretro's build server the first time. 1, or 0 and why */
static void splash(const char *title, const char *l1, const char *l2, Uint32 ms);
static int an_core_file(const char *core, char *out, size_t n, char *why, size_t wn) {
    snprintf(out, n, "%s/cores/%s_libretro_android.so", dk_data_dir, core);
    if (file_exists(out)) return 1;
    splash("Getting the emulator", "The first game for this console downloads its emulator (a few MB).", core, 0);
    const char *args[] = {core};
    char err[256];
    if (an_call("downloadCore", args, 1, err, sizeof err) != 0) snprintf(err, sizeof err, "Could not download the %s emulator", core);
    if (!err[0] && file_exists(out)) return 1;
    snprintf(why, wn, "%s", err[0] ? err : "The emulator download failed");
    return 0;
}

/* Settings > Library > Games folder & emulators: an Android dialog */
static void an_settings(void) { an_call("openSettings", NULL, 0, NULL, 0); }

/* a games folder with nothing in it yet: a folder for each console */
static void an_make_dirs(void) {
    DIR *d = opendir(dk_roms_dir);
    if (!d) { dk_mkdirs(dk_roms_dir); d = opendir(dk_roms_dir); }
    if (!d) return;
    struct dirent *e;
    int empty = 1;
    while ((e = readdir(d))) if (e->d_name[0] != '.') { empty = 0; break; }
    closedir(d);
    if (!empty) return;
    char p[PATH_LEN + 64];
    for (int i = 0; i < G.nsys; i++) {
        if (!strcmp(G.systems[i].core, "port")) continue;
        snprintf(p, sizeof p, "%s/%s", dk_roms_dir, G.systems[i].id);
        pf_mkdir(p);
    }
}

/* the folder picked in the Android dialog, once Ember is in front again */
static void an_folder_check(void) {
    char conf[PATH_LEN + 32], line[PATH_LEN] = "";
    snprintf(conf, sizeof conf, "%s/ember/roms_dir", dk_data_dir);
    read_line(conf, line, sizeof line);
    if (!line[0] || !strcmp(line, dk_roms_dir)) return;
    snprintf(dk_roms_dir, sizeof dk_roms_dir, "%s", line);
    snprintf(G.roms_dir, sizeof G.roms_dir, "%s", line);
    setenv("EMBER_ROMS", dk_roms_dir, 1);
    setenv("EMBER_ROOTS", dk_roms_dir, 1);
    an_make_dirs();
    rescan();
}

/* ---- touch ---- */
static struct { SDL_FingerID id; int down, moved, longp; float x0, y0, x, y, carry_x, carry_y; Uint32 t0; } an_f;
#define AN_STEP 0.07f           /* a swipe this much of the screen height: one step */
#define AN_SLOP 0.025f          /* moving less than this is still a tap */
#define AN_LONG 550             /* ms held for a long press */

static void an_click(int button, float fx, float fy) {
    int w = 0, h = 0;
    if (G.win) SDL_GetWindowSize(G.win, &w, &h);
    SDL_Event m;
    memset(&m, 0, sizeof m);
    m.type = SDL_MOUSEMOTION;
    m.motion.x = (int)(fx * w);
    m.motion.y = (int)(fy * h);
    SDL_PushEvent(&m);
    memset(&m, 0, sizeof m);
    m.type = SDL_MOUSEBUTTONDOWN;
    m.button.button = (Uint8)button;
    m.button.state = SDL_PRESSED;
    m.button.clicks = 1;
    m.button.x = (int)(fx * w);
    m.button.y = (int)(fy * h);
    SDL_PushEvent(&m);
}

/* called for every event: 1 when it was ours */
static int an_event(const SDL_Event *e) {
    switch (e->type) {
    case SDL_APP_DIDENTERFOREGROUND:
        an_back();
        an_folder_check();
        G.last_input = SDL_GetTicks();
        return 0;
    case SDL_FINGERDOWN:
        if (an_f.down) return 1;           /* a second finger: ignored */
        memset(&an_f, 0, sizeof an_f);
        an_f.down = 1;
        an_f.id = e->tfinger.fingerId;
        an_f.x0 = an_f.x = e->tfinger.x;
        an_f.y0 = an_f.y = e->tfinger.y;
        an_f.t0 = SDL_GetTicks();
        G.last_input = SDL_GetTicks();
        return 1;
    case SDL_FINGERMOTION: {
        if (!an_f.down || e->tfinger.fingerId != an_f.id) return 1;
        float dx = e->tfinger.x - an_f.x, dy = e->tfinger.y - an_f.y;
        an_f.x = e->tfinger.x;
        an_f.y = e->tfinger.y;
        if (fabsf(an_f.x - an_f.x0) > AN_SLOP || fabsf(an_f.y - an_f.y0) > AN_SLOP) an_f.moved = 1;
        if (!an_f.moved || an_f.longp) return 1;
        /* the content follows the finger: dragging up goes down the list */
        an_f.carry_y += dy;
        an_f.carry_x += dx;
        while (an_f.carry_y <= -AN_STEP) { handle(A_DOWN); an_f.carry_y += AN_STEP; }
        while (an_f.carry_y >= AN_STEP) { handle(A_UP); an_f.carry_y -= AN_STEP; }
        /* sideways (the home row, tabs): wider steps, as the screen is wider */
        while (an_f.carry_x <= -AN_STEP * 1.5f) { handle(A_RIGHT); an_f.carry_x += AN_STEP * 1.5f; }
        while (an_f.carry_x >= AN_STEP * 1.5f) { handle(A_LEFT); an_f.carry_x -= AN_STEP * 1.5f; }
        G.last_input = SDL_GetTicks();
        return 1;
    }
    case SDL_FINGERUP:
        if (!an_f.down || e->tfinger.fingerId != an_f.id) return 1;
        an_f.down = 0;
        if (!an_f.moved && !an_f.longp) an_click(SDL_BUTTON_LEFT, an_f.x0, an_f.y0);
        G.last_input = SDL_GetTicks();
        return 1;
    }
    return 0;
}

/* each frame: a finger held still long enough is a long press (a right click:
   the game's options in a list of games, else the menu) */
static void an_tick(void) {
    if (an_f.down && !an_f.moved && !an_f.longp && SDL_GetTicks() - an_f.t0 >= AN_LONG) {
        an_f.longp = 1;
        an_click(SDL_BUTTON_RIGHT, an_f.x0, an_f.y0);
    }
}
