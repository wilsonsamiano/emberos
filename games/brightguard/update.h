/* Brightguard updates itself, apart from Ember OS. At the start, and when asked
 * on the first screen, it reads a short list from the project's releases. A
 * newer version is downloaded quietly, checked against the list, tried with
 * --check, and only then put down as the one to play.
 *
 * The program that came with the device is never touched. It starts first and
 * hands over to the newest version in the update folder. If that one is
 * damaged, or twice doesn't get as far as running for a few seconds, it is
 * dropped for good and the old one plays on. Characters live elsewhere
 * (client.h) and are left alone. */
#ifndef VW_UPDATE_H
#define VW_UPDATE_H
#include "version.h"

#if defined(__ANDROID__) || !(defined(__x86_64__) || defined(__aarch64__) || defined(_M_X64))
#define UPD_PLAT NULL                                   /* Android installs apps itself */
#elif defined(_WIN32)
#define UPD_PLAT "windows-x86_64"
#elif defined(__APPLE__)
#define UPD_PLAT "macos"
#elif defined(__aarch64__)
#define UPD_PLAT "linux-aarch64"                        /* Ember handhelds: uses the SDL that is there */
#else
#define UPD_PLAT "linux-x86_64"
#endif
#define UPD_URL "https://github.com/wilsonsamiano/emberos/releases/download/brightguard"
#ifdef _WIN32
#define UPD_EXE ".exe"
#else
#define UPD_EXE ""
#include <sys/wait.h>
#endif

enum { UP_NONE, UP_LOOKING, UP_SAME, UP_GETTING, UP_READY, UP_FAILED };
typedef struct { int build; long size; char sha[65], file[80]; } UpdRec;
static struct { SDL_Thread *th; SDL_atomic_t state, stop; char dir[600], news[200], why[120]; int build; long size; int fine; } upd;

/* ---------- SHA-256 ---------- */
typedef struct { u32 h[8]; u8 b[64]; size_t n; unsigned long long all; } Sha;
static void sha_block(Sha *s, const u8 *p) {
    static const u32 K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    u32 w[64], v[8];
#define ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))
    for (int i = 0; i < 16; i++) w[i] = (u32)p[i * 4] << 24 | (u32)p[i * 4 + 1] << 16 | (u32)p[i * 4 + 2] << 8 | p[i * 4 + 3];
    for (int i = 16; i < 64; i++) w[i] = w[i - 16] + w[i - 7] + (ROR(w[i - 15], 7) ^ ROR(w[i - 15], 18) ^ w[i - 15] >> 3) + (ROR(w[i - 2], 17) ^ ROR(w[i - 2], 19) ^ w[i - 2] >> 10);
    memcpy(v, s->h, sizeof v);
    for (int i = 0; i < 64; i++) {
        u32 a = v[7] + (ROR(v[4], 6) ^ ROR(v[4], 11) ^ ROR(v[4], 25)) + ((v[4] & v[5]) ^ (~v[4] & v[6])) + K[i] + w[i], b = (ROR(v[0], 2) ^ ROR(v[0], 13) ^ ROR(v[0], 22)) + ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
        memmove(v + 1, v, 7 * sizeof *v); v[4] += a; v[0] = a + b;
    }
    for (int i = 0; i < 8; i++) s->h[i] += v[i];
#undef ROR
}
static void sha_add(Sha *s, const u8 *p, size_t n) {
    s->all += n;
    while (n) { size_t k = 64 - s->n < n ? 64 - s->n : n; memcpy(s->b + s->n, p, k); s->n += k; p += k; n -= k; if (s->n == 64) { sha_block(s, s->b); s->n = 0; } }
}
static void sha_end(Sha *s, char out[65]) {
    unsigned long long bits = s->all * 8;
    u8 one = 0x80, z = 0, l[8];
    sha_add(s, &one, 1);
    while (s->n != 56) sha_add(s, &z, 1);
    for (int i = 0; i < 8; i++) l[i] = (u8)(bits >> (56 - i * 8));
    sha_add(s, l, 8);
    for (int i = 0; i < 8; i++) snprintf(out + i * 8, 9, "%08x", s->h[i]);
}
static int sha_file(const char *path, long size, const char *want) {     /* is it what the list says, whole? */
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    Sha s = {.h = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19}};
    u8 *b = malloc(1 << 16);
    size_t n;
    char have[65] = "";
    while (b && (n = fread(b, 1, 1 << 16, f)) > 0) sha_add(&s, b, n);
    int ok = b && !ferror(f) && (long)s.all == size;
    fclose(f); free(b);
    sha_end(&s, have);
    return ok && !strcmp(have, want);
}

/* ---------- files ---------- */
static void upd_path(char *o, size_t n, const char *name) { snprintf(o, n, "%s/%s", upd.dir, name); }
static int upd_read(const char *name, char *o, size_t n) {
    char p[720]; upd_path(p, sizeof p, name);
    FILE *f = fopen(p, "rb");
    if (!f) { *o = 0; return 0; }
    size_t k = fread(o, 1, n - 1, f); o[k] = 0; fclose(f);
    return 1;
}
static void upd_sync(const char *path) {
#ifndef _WIN32
    int fd = open(path, O_RDONLY);
    if (fd >= 0) { fsync(fd); close(fd); }
#else
    (void)path;
#endif
}
static int upd_write(const char *name, const char *text) {
    char p[720], t[740]; upd_path(p, sizeof p, name); snprintf(t, sizeof t, "%s.tmp", p);
    FILE *f = fopen(t, "wb");
    if (!f) return 0;
    int ok = fputs(text, f) >= 0; ok &= fclose(f) == 0;
    if (ok) upd_sync(t);
    if (ok) ok = eg_replace(t, p) == 0; else remove(t);
    return ok;
}
static void upd_remove(const char *name) { char p[720]; upd_path(p, sizeof p, name); remove(p); }
static int upd_number(const char *name) { char t[40]; upd_read(name, t, sizeof t); return atoi(t); }
/* a name out of the list becomes part of a path: nothing but a plain file name will do */
static int upd_plain(const char *s) { if (!*s || *s == '.' || *s == '-') return 0; for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= '0' && *s <= '9') || *s == '-' || *s == '_' || *s == '.')) return 0; return 1; }
static int upd_rec(const char *t, UpdRec *r) { memset(r, 0, sizeof *r); return sscanf(t, "%d %ld %64s %79s", &r->build, &r->size, r->sha, r->file) == 4 && strlen(r->sha) == 64 && r->size > 0 && upd_plain(r->file); }
static void upd_mkdirs(char *p) { for (char *c = p + 1; *c; c++) if (*c == '/') { *c = 0; mkdir(p, 0755); *c = '/'; } mkdir(p, 0755); }
static void upd_find_dir(void) {
    const char *own = getenv("BRIGHTGUARD_UPDATES"), *home = getenv("HOME");
    struct stat st;
    if (own && *own) snprintf(upd.dir, sizeof upd.dir, "%s", own);
    else if (stat("/roms/.ember", &st) == 0) snprintf(upd.dir, sizeof upd.dir, "/roms/.ember/brightguard");
#ifdef _WIN32
    else if (getenv("LOCALAPPDATA")) snprintf(upd.dir, sizeof upd.dir, "%s/Brightguard", getenv("LOCALAPPDATA"));
#elif defined(__APPLE__)
    else if (home) snprintf(upd.dir, sizeof upd.dir, "%s/Library/Application Support/Brightguard", home);
#endif
    else if (home && *home) snprintf(upd.dir, sizeof upd.dir, "%s/.local/share/brightguard", home);
}

/* ---------- other programs ---------- */
/* runs it without a shell and without a window; the exit code, or -1. Ends it when we are to stop */
static int upd_run(char *const *arg) {
#ifdef _WIN32
    char line[2600] = "";
    size_t n = 0;
    for (int i = 0; arg[i]; i++) { int k = snprintf(line + n, sizeof line - n, "%s\"%s\"", i ? " " : "", arg[i]); if (strchr(arg[i], '"') || k < 0 || (n += (size_t)k) >= sizeof line) return -1; }
    STARTUPINFOA si = {.cb = sizeof si};
    PROCESS_INFORMATION pi;
    if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, NULL, NULL, &si, &pi)) return -1;
    while (WaitForSingleObject(pi.hProcess, 100) == WAIT_TIMEOUT) if (SDL_AtomicGet(&upd.stop)) TerminateProcess(pi.hProcess, 99);
    DWORD code = 99;
    GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
    return (int)code;
#else
    int st = 0;
    pid_t p = fork();
    if (p < 0) return -1;
    if (!p) {
        for (int i = 3; i < 256; i++) close(i);
        if (nice(10) == -1) { }
        execvp(arg[0], arg);
        _exit(127);
    }
    for (;;) {
        pid_t r = waitpid(p, &st, WNOHANG);
        if (r == p) return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
        if (r < 0 && errno != EINTR) return -1;
        if (SDL_AtomicGet(&upd.stop)) { kill(p, SIGKILL); waitpid(p, &st, 0); return -1; }
        SDL_Delay(50);
    }
#endif
}
static int upd_get(const char *file, const char *to, const char *most, const char *secs) {
    const char *base = getenv("BRIGHTGUARD_UPDATE_URL");
    char url[400], out[740];
    int own = base && *base;
    snprintf(url, sizeof url, "%s/%s", own ? base : UPD_URL, file); upd_path(out, sizeof out, to);
    const char *arg[] = {"curl", "-fsSL", "--proto", own ? "=http,https,file" : "=https", "--connect-timeout", "10", "--speed-limit", "500", "--speed-time", "40", "--retry", "2", "--max-time", secs, "--max-filesize", most, "-o", out, url, NULL};
    return upd_run((char *const *)arg);
}

/* ---------- looking and fetching, on a thread ---------- */
static int upd_fail(const char *why) { snprintf(upd.why, sizeof upd.why, "%s", why); fprintf(stderr, "brightguard: update: %s\n", why); SDL_AtomicSet(&upd.state, UP_FAILED); return 0; }
static int upd_look(void *u) {
    (void)u;
    static char t[4000];
    char p[720], rec[260];
    UpdRec r = {0}, q;
    int build = 0, rc = upd_get("brightguard.manifest", "list.part", "4000", "40");
    if (rc) return upd_fail(rc == -1 || rc == 127 ? "This device has no curl to download with." : rc == 22 ? "No updates have been published yet." : "Couldn't reach the updates. Is this device online?");
    upd_read("list.part", t, sizeof t); upd_remove("list.part");
    upd.news[0] = 0;
    for (char *l = t, *next; *l; l = next) {
        next = l + strcspn(l, "\r\n");
        if (*next) *next++ = 0;
        char plat[40];
        int at = 0;
        if (!strncmp(l, "build ", 6)) build = atoi(l + 6);
        else if (!strncmp(l, "news ", 5)) snprintf(upd.news, sizeof upd.news, "%s", l + 5);
        else if (sscanf(l, "file %39s %n", plat, &at) == 1 && at && !strcmp(plat, UPD_PLAT)) { snprintf(rec, sizeof rec, "%d %s", build, l + at); if (upd_rec(rec, &q)) r = q; }
    }
    if (!build) return upd_fail("The list of updates couldn't be read.");
    if (build <= VW_BUILD || !r.build) { SDL_AtomicSet(&upd.state, UP_SAME); return 0; }
    if (build == upd_number("bad")) return upd_fail("The newest version didn't start on this device, so this one stays. The next one will be tried.");
    upd.build = build; upd.size = r.size;
    upd_read("current", rec, sizeof rec); upd_path(p, sizeof p, r.file);
    if (!(upd_rec(rec, &q) && q.build == build && !strcmp(q.sha, r.sha) && sha_file(p, r.size, r.sha))) {
        SDL_AtomicSet(&upd.state, UP_GETTING);
        upd_remove("game.part");
        char most[24]; snprintf(most, sizeof most, "%ld", r.size);
        if (upd_get(r.file, "game.part", most, "3600")) { upd_remove("game.part"); return upd_fail("The download stopped. You can go on playing this version."); }
        char part[720]; upd_path(part, sizeof part, "game.part");
        if (!sha_file(part, r.size, r.sha)) { upd_remove("game.part"); return upd_fail("The download arrived damaged and was thrown away."); }
        upd_sync(part);
#ifndef _WIN32
        chmod(part, 0755);
#endif
        if (eg_replace(part, p)) { upd_remove("game.part"); return upd_fail("There was no room to keep the update."); }
        const char *arg[] = {p, "--check", NULL};       /* does it run here at all? */
        if (upd_run((char *const *)arg)) { if (SDL_AtomicGet(&upd.stop)) return 0; char n[20]; snprintf(n, sizeof n, "%d", build); upd_write("bad", n); remove(p); return upd_fail("The new version doesn't run on this device, so this one stays."); }
        snprintf(rec, sizeof rec, "%d %ld %s %s\n", r.build, r.size, r.sha, r.file);
        upd_remove("trying");
        if (!upd_write("current", rec)) return upd_fail("There was no room to keep the update.");
    }
    fprintf(stderr, "brightguard: version %d is ready\n", build);
    SDL_AtomicSet(&upd.state, UP_READY);
    return 0;
}
static int upd_busy(void) { int s = SDL_AtomicGet(&upd.state); return s == UP_LOOKING || s == UP_GETTING; }
static int upd_can(void) { return UPD_PLAT != NULL && upd.dir[0]; }
static void upd_start(void) {
    if (!upd_can() || upd_busy() || SDL_AtomicGet(&upd.state) == UP_READY) return;
    if (upd.th) { SDL_WaitThread(upd.th, NULL); upd.th = NULL; }
    upd_mkdirs(upd.dir);
    SDL_AtomicSet(&upd.stop, 0); SDL_AtomicSet(&upd.state, UP_LOOKING);
    if (!(upd.th = SDL_CreateThread(upd_look, "update", NULL))) SDL_AtomicSet(&upd.state, UP_NONE);
}
static void upd_end(void) { SDL_AtomicSet(&upd.stop, 1); if (upd.th) SDL_WaitThread(upd.th, NULL); upd.th = NULL; }
static long upd_have(void) { char p[720]; struct stat st; upd_path(p, sizeof p, "game.part"); return stat(p, &st) == 0 ? (long)st.st_size : 0; }
/* once a frame: a new version that has run this long is a good one, and the one before it can go */
static void upd_tick(float dt) {
    static float ran;
    if (upd.fine || !upd_can() || (ran += dt) < 5) return;
    upd.fine = 1;
    if (atoi(SDL_getenv("BRIGHTGUARD_PLAYS") ? SDL_getenv("BRIGHTGUARD_PLAYS") : "0") != VW_BUILD) return;
    upd_remove("trying");
    char rec[260]; UpdRec r;
    upd_read("current", rec, sizeof rec);
    DIR *d = upd_rec(rec, &r) ? opendir(upd.dir) : NULL;
    for (struct dirent *e; d && (e = readdir(d)); ) if (!strncmp(e->d_name, "brightguard-", 12) && strcmp(e->d_name, r.file)) upd_remove(e->d_name);
    if (d) closedir(d);
}
/* first thing in the program: is there a newer one to play? Comes back only if not */
static void upd_hand_over(char **argv) {
    char rec[260], p[720], n[20];
    UpdRec r;
    if (!UPD_PLAT) return;
    upd_find_dir();
    if (!upd.dir[0] || !upd_read("current", rec, sizeof rec)) return;
    const char *plays = SDL_getenv("BRIGHTGUARD_PLAYS");
    if (!upd_rec(rec, &r)) { upd_remove("current"); return; }
    upd_path(p, sizeof p, r.file);
    if (r.build < VW_BUILD || (r.build == VW_BUILD && !plays)) { upd_remove("current"); upd_remove("trying"); remove(p); return; }     /* Ember OS brought a newer one since */
    if (r.build == VW_BUILD || (plays && atoi(plays) == r.build)) return;
    int tried = upd_number("trying");
    if (tried >= 2 || !sha_file(p, r.size, r.sha)) {
        fprintf(stderr, "brightguard: version %d %s, playing %d\n", r.build, tried >= 2 ? "didn't start twice" : "is damaged", VW_BUILD);
        if (tried >= 2) { snprintf(n, sizeof n, "%d", r.build); upd_write("bad", n); }
        upd_remove("current"); upd_remove("trying"); remove(p);
        return;
    }
    snprintf(n, sizeof n, "%d", tried + 1);
    if (!upd_write("trying", n)) return;                /* a card that can't be written couldn't stop a bad one either */
    snprintf(n, sizeof n, "%d", r.build); SDL_setenv("BRIGHTGUARD_PLAYS", n, 1);
#ifndef VW_APP
    SDL_setenv("BRIGHTGUARD_EMBER", "1", 1);            /* the program from the releases fills the screen, like this one */
#endif
    fprintf(stderr, "brightguard: version %d hands over to %d\n", VW_BUILD, r.build);
#ifdef _WIN32
    char line[2600];
    size_t at = (size_t)snprintf(line, sizeof line, "\"%s\"", p);
    for (int i = 1; argv[i] && at < sizeof line; i++) at += (size_t)snprintf(line + at, sizeof line - at, " \"%s\"", argv[i]);
    STARTUPINFOA si = {.cb = sizeof si};
    PROCESS_INFORMATION pi;
    if (at < sizeof line && CreateProcessA(p, line, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) exit(0);
#else
    execv(p, argv);
    perror("brightguard: handing over");
#endif
    SDL_setenv("BRIGHTGUARD_PLAYS", "", 1);
}
/* from the first screen: close everything and begin again as the new version */
static void upd_restart(char **argv) {
    upd_end();
#ifndef _WIN32
    signal(SIGALRM, SIG_DFL); alarm(6);                 /* should SDL get stuck closing, end; it is the new one next time */
    SDL_Quit();
    alarm(0);
    for (int i = 3; i < 256; i++) fcntl(i, F_SETFD, FD_CLOEXEC);
#else
    SDL_Quit();
#endif
    upd_hand_over(argv);
    exit(1);
}
#endif
