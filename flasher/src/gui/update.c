/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include "update.h"
#include "../fetch.h"
#include "../platform.h"
#include "../sums.h"
#include "../version.h"
#include <SDL.h>
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* the published list (flasher.manifest) and the files it names are in one place */
#ifndef EF_UPDATE_URL
#define EF_UPDATE_URL "https://github.com/" EF_REPO "/releases/download/flasher"
#endif

#if defined(_WIN32)
#define SYSTEM_NAME "windows-x86_64"
#elif defined(__APPLE__)
#define SYSTEM_NAME "macos"
#elif defined(__linux__) && defined(__x86_64__)
#define SYSTEM_NAME "linux-x86_64"
#else
#define SYSTEM_NAME ""          /* nothing is published for it */
#endif

#ifdef _WIN32
#define NUL_FILE "NUL"
#else
#define NUL_FILE "/dev/null"
#endif

#define PATHN (PATH_MAX + 320)

static SDL_mutex *mu;
static update_info U;
static char self[PATH_MAX];     /* this program; found before anything is renamed */
static char fresh[PATHN];       /* the new version, unpacked and checked */

static void set_state(update_state s, const char *err) {
    SDL_LockMutex(mu);
    U.state = s;
    snprintf(U.err, sizeof U.err, "%s", err ? err : "");
    SDL_UnlockMutex(mu);
}

void update_get(update_info *out) {
    if (!mu) { memset(out, 0, sizeof *out); return; }
    SDL_LockMutex(mu);
    *out = U;
    SDL_UnlockMutex(mu);
}

/* ---------- files ---------- */

static int exists(const char *p) { struct stat sb; return stat(p, &sb) == 0; }

static void remove_tree(const char *p) {
#ifndef _WIN32
    struct stat sb;
    if (lstat(p, &sb)) return;
    if (!S_ISDIR(sb.st_mode)) { unlink(p); return; }
#endif
    DIR *d = opendir(p);
    if (!d) { unlink(p); return; }
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char q[PATHN];
        if (snprintf(q, sizeof q, "%s/%s", p, e->d_name) < (int)sizeof q) remove_tree(q);
    }
    closedir(d);
    rmdir(p);
}

static int run(char **argv) {
    char err[256];
    ef_proc *p = ef_proc_start(argv, 0, err, sizeof err);
    return p ? ef_proc_finish(p, err, sizeof err) : -1;
}

/* What an update replaces, and where. On a Mac that's the whole app, which
 * is signed as one; elsewhere the programs, and the files that came in the
 * same folder with them (not when they're installed somewhere else). */
typedef struct { char from[PATHN], to[PATHN]; int program; } item;

static int list_items(item *it, char *dir, size_t dirn) {
    snprintf(dir, dirn, "%s", self);
    char *s = strrchr(dir, '/');
    if (!s) return 0;
#ifdef __APPLE__
    /* X.app/Contents/MacOS/ember-flasher-gui */
    char *c = strstr(dir, ".app/Contents/MacOS/");
    if (!c) return 0;
    c[4] = 0;
    snprintf(it[0].from, sizeof it[0].from, "%s/Ember Flasher.app", fresh);
    snprintf(it[0].to, sizeof it[0].to, "%s", dir);
    it[0].program = 1;
    s = strrchr(dir, '/');
    if (!s) return 0;
    *s = 0;
    return 1;
#else
    *s = 0;
#ifdef _WIN32
    static const char *const files[] = {"Ember Flasher.exe", "ember-flasher.exe", "DejaVuSans-Bold.ttf",
                                        "ember-mark.bmp", "README.txt"};
#else
    static const char *const files[] = {"ember-flasher-gui", "ember-flasher", "DejaVuSans-Bold.ttf",
                                        "ember-mark.bmp", "README.txt"};
#endif
    char p[PATHN];
    snprintf(p, sizeof p, "%s/%s", dir, files[2]);
    int together = exists(p), n = 0;
    for (int i = 0; i < (together ? 5 : 2); i++) {
        item *t = &it[n];
        snprintf(t->from, sizeof t->from, "%s/ember-flasher/%s", fresh, files[i]);
        snprintf(t->to, sizeof t->to, "%s/%s", dir, i ? files[i] : s + 1);   /* the app may have been renamed */
        t->program = i < 2;
        if (exists(t->from)) n++;
        else if (t->program) return 0;
    }
    return n;
#endif
}

static int copy_item(const item *t, const char *to) {
#ifdef __APPLE__
    char *av[] = {"/usr/bin/ditto", (char *)t->from, (char *)to, NULL};
    return run(av);
#else
    FILE *in = fopen(t->from, "rb"), *out = in ? fopen(to, "wb") : NULL;
    int bad = !out;
    static char buf[65536];
    size_t k;
    while (!bad && (k = fread(buf, 1, sizeof buf, in)) > 0) bad = fwrite(buf, 1, k, out) != k;
    if (in) { bad |= ferror(in) != 0; fclose(in); }
    if (out && fclose(out)) bad = 1;
#ifndef _WIN32
    if (!bad && chmod(to, t->program ? 0755 : 0644)) bad = 1;
#endif
    return bad ? -1 : 0;
#endif
}

static void with(char *out, size_t n, const char *path, const char *end) { snprintf(out, n, "%s%s", path, end); }

/* back to the version before: undoes the first n items */
static void put_back(const item *it, int n) {
    char old[PATHN + 8];
    for (int i = 0; i < n; i++) {
        with(old, sizeof old, it[i].to, ".old");
        if (!exists(old)) continue;
        remove_tree(it[i].to);
        rename(old, it[i].to);
    }
}

/* copies everything next to its place first, so that what can fail (a full
 * disk) fails before anything is replaced; then swaps by renaming, which
 * also works for programs that are running */
static int swap_in(const item *it, int n) {
    char neu[PATHN + 8], old[PATHN + 8];
    int bad = 0;
    for (int i = 0; i < n && !bad; i++) {
        with(neu, sizeof neu, it[i].to, ".new");
        remove_tree(neu);
        bad = copy_item(&it[i], neu);
    }
    for (int i = 0; i < n && !bad; i++) {
        with(neu, sizeof neu, it[i].to, ".new");
        with(old, sizeof old, it[i].to, ".old");
        remove_tree(old);
        if (exists(it[i].to) && rename(it[i].to, old)) bad = 1;
        else if (rename(neu, it[i].to)) bad = 1;
        if (bad) put_back(it, i + 1);
    }
    if (bad)
        for (int i = 0; i < n; i++) { with(neu, sizeof neu, it[i].to, ".new"); remove_tree(neu); }
    return bad ? -1 : 0;
}

/* what the last update left behind */
static void clean_up(void) {
    item it[8];
    char dir[PATH_MAX], old[PATHN + 8];
    snprintf(fresh, sizeof fresh, "%s", "");
#ifdef __APPLE__
    int n = list_items(it, dir, sizeof dir);
#else
    static const char *const f[] = {"", "ember-flasher", "ember-flasher.exe", "DejaVuSans-Bold.ttf", "ember-mark.bmp",
                                    "README.txt"};
    snprintf(dir, sizeof dir, "%s", self);
    char *s = strrchr(dir, '/');
    int n = 0;
    if (!s) return;
    *s = 0;
    for (; n < 6; n++) snprintf(it[n].to, sizeof it[n].to, "%s/%s", dir, n ? f[n] : s + 1);
#endif
    for (int i = 0; i < n; i++) {
        with(old, sizeof old, it[i].to, ".old");
        remove_tree(old);
    }
}

/* ---------- looking, downloading, checking ---------- */

static const char *update_url(void) {
#ifndef _WIN32   /* there the app runs as administrator, and anyone may set a variable */
    const char *u = getenv("EMBER_FLASHER_UPDATE_URL");
    if (u && *u) return u;
#endif
    return EF_UPDATE_URL;
}

/* a plain file name, not a way out of our folder */
static int safe_name(const char *s) {
    return *s && *s != '.' && *s != '-' &&
           !s[strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789._-")];
}

/* the new programs start here, and are what the list said */
static int runs(const item *it, int n, int build) {
    char prog[PATHN + 64], want[32], line[256], err[256];
    int ok = 0;
    snprintf(want, sizeof want, "(version %d)", build);
    for (int i = 0; i < 2; i++) {
#ifdef __APPLE__
        (void)n;
        snprintf(prog, sizeof prog, "%s/Contents/MacOS/%s", it[0].from, i ? "ember-flasher" : "ember-flasher-gui");
#else
        if (i >= n) return 0;
        snprintf(prog, sizeof prog, "%s", it[i].from);
#endif
        char *av[] = {prog, "--version", NULL};
        ef_proc *p = ef_proc_start(av, 1, err, sizeof err);
        if (!p) return 0;
        int good = 0;
        while (ef_proc_line(p, line, sizeof line)) if (strstr(line, want)) good = 1;
        if (ef_proc_finish(p, err, sizeof err) == 0 && good) ok++;
    }
    return ok == 2;
}

static int look(void *ud) {
    (void)ud;
    ef_sleep_ms(3000);          /* the version before this one may still be ending */
    clean_up();

    char cache[PATH_MAX], work[PATHN], path[PATHN + 200], part[PATHN + 208], url[1024];
    if (!*SYSTEM_NAME || ef_cache_dir(cache, sizeof cache)) return 0;
    snprintf(work, sizeof work, "%s/update", cache);
    ef_mkdir(work);
    snprintf(path, sizeof path, "%s/flasher.manifest", work);
    snprintf(url, sizeof url, "%s/flasher.manifest", update_url());
    if (fetch_url(url, path)) return 0;

    int build = 0, found = 0;
    unsigned long long size = 0;
    char news[200] = "", sha[65] = "", name[128] = "", line[512];
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    while (fgets(line, sizeof line, f)) {
        char sys[32];
        line[strcspn(line, "\r\n")] = 0;
        if (sscanf(line, "build %d", &build) == 1) continue;
        if (!strncmp(line, "news ", 5)) snprintf(news, sizeof news, "%s", line + 5);
        else if (!found && sscanf(line, "file %31s %llu %64s %127s", sys, &size, sha, name) == 4 &&
                 !strcmp(sys, SYSTEM_NAME))
            found = 1;
    }
    fclose(f);
    if (build <= EF_BUILD) { remove_tree(work); return 0; }
    if (!found || !safe_name(name) || strlen(sha) != 64) return 0;

    /* where it can't be replaced, don't offer it */
    char dir[PATH_MAX];
    snprintf(dir, sizeof dir, "%s", self);
    if (!strncmp(dir, "/usr/bin/", 9) || !strncmp(dir, "/app/", 5) || !strncmp(dir, "/nix/", 5))
        return 0;               /* a package's: the system updates it */
#ifdef __APPLE__
    item one[1];
    if (!list_items(one, dir, sizeof dir) || access(dir, W_OK)) return 0;   /* opened from the disk image */
#endif

    char got[65] = "", err[256];
    struct stat sb;
    snprintf(path, sizeof path, "%s/%s", work, name);
    if (stat(path, &sb) || (unsigned long long)sb.st_size != size || sha256_file(path, got, NULL, NULL, err, sizeof err) ||
        strcmp(got, sha)) {
        snprintf(part, sizeof part, "%s.part", path);
        snprintf(url, sizeof url, "%s/%s", update_url(), name);
        unlink(path);
        if (fetch_url(url, part) || stat(part, &sb) || (unsigned long long)sb.st_size != size ||
            sha256_file(part, got, NULL, NULL, err, sizeof err) || strcmp(got, sha) || rename(part, path)) {
            unlink(part);
            return 0;           /* damaged or cut off: the next start tries again */
        }
    }

    snprintf(fresh, sizeof fresh, "%s/new", work);
    remove_tree(fresh);
    ef_mkdir(fresh);
#ifdef __APPLE__
    char *unpack[] = {"/usr/bin/ditto", "-x", "-k", path, fresh, NULL};
#else
    char *unpack[] = {"tar", "-xf", path, "-C", fresh, NULL};   /* Windows' own tar reads zips */
#endif
    item it[8];
    if (run(unpack)) return 0;
    int n = list_items(it, dir, sizeof dir);
    if (!n || !runs(it, n, build)) return 0;

    SDL_LockMutex(mu);
    U.build = build;
    snprintf(U.news, sizeof U.news, "%s", news);
    U.state = UP_READY;
    SDL_UnlockMutex(mu);
    return 0;
}

/* ---------- putting it in place ---------- */

static Uint32 SDLCALL too_long(Uint32 ms, void *p) { (void)ms; ef_proc_kill(p); return 0; }

static int install(void *ud) {
    (void)ud;
    item it[8];
    char dir[PATH_MAX], err[256];
    int n = list_items(it, dir, sizeof dir), as_admin = 0;
    if (!n) { set_state(UP_FAILED, "The update is gone; start Ember Flasher again"); return 0; }
#ifdef __linux__
    if (access(dir, W_OK)) {    /* installed for everyone (make install-gui): ask for the password */
        static char script[] =
            "set -e; d=$1; shift; "
            "while [ $# -gt 0 ]; do install -m \"$3\" \"$1\" \"$2.new\"; mv -f \"$2.new\" \"$2\"; shift 3; done";
        char *av[5 + 3 * 8 + 1];
        int k = 0;
        av[k++] = "/bin/sh"; av[k++] = "-c"; av[k++] = script; av[k++] = "sh"; av[k++] = dir;
        for (int i = 0; i < n; i++) { av[k++] = it[i].from; av[k++] = it[i].to; av[k++] = it[i].program ? "755" : "644"; }
        av[k] = NULL;
        int rc = ef_run_as_admin(av, err, sizeof err);
        if (rc) {
            set_state(UP_FAILED, rc < 0 ? "Not updated: that needs your password" : "The update couldn't be put in place");
            return 0;
        }
        as_admin = 1;
    } else
#endif
    if (swap_in(it, n)) { set_state(UP_FAILED, "The update couldn't be put in place"); return 0; }

    /* the new one says when it's on screen; until then this one stays */
    char *av[] = {self, "--updated", NULL};
    ef_proc *p = ef_proc_start(av, 1, err, sizeof err);
    int ready = 0;
    if (p) {
        char line[256];
        SDL_TimerID t = SDL_AddTimer(30000, too_long, p);
        while (!ready && ef_proc_line(p, line, sizeof line)) ready = !strcmp(line, "READY");
        SDL_RemoveTimer(t);
        if (!ready) { ef_proc_kill(p); ef_proc_finish(p, err, sizeof err); }
    }
    if (ready) { set_state(UP_STARTED, NULL); return 0; }
    if (!as_admin) put_back(it, n);
    set_state(UP_FAILED, as_admin ? "The new version didn't start" : "The new version didn't start, so this one was kept");
    return 0;
}

static void in_background(SDL_ThreadFunction f, const char *name) {
    SDL_Thread *t = SDL_CreateThread(f, name, NULL);
    if (t) SDL_DetachThread(t);
}

void update_start(void) {
    mu = SDL_CreateMutex();
    if (ef_self_path(self, sizeof self)) return;
    in_background(look, "update");
}

void update_install(void) {
    update_info i;
    update_get(&i);
    if (i.state != UP_READY) return;
    set_state(UP_INSTALLING, NULL);
    in_background(install, "install");
}

void update_say_ready(void) {
    printf("READY\n");
    fflush(stdout);
    /* nobody reads it from here on */
    if (!freopen(NUL_FILE, "w", stdout)) return;
}
