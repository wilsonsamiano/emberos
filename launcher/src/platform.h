/*
 * What the launcher does differently on each operating system: starting and
 * watching other programs, and a few file and folder calls. main.c and its
 * headers go through these instead of fork(), waitpid(), kill(), mkdir() and
 * statvfs(), so that a Windows (and later Android) build needs its own
 * platform-*.h, not changes all over main.c.
 *
 *   platform-posix.h   Linux (the handheld and the Linux app), macOS (games
 *                      start with posix_spawn there, and .app emulators are
 *                      found by their bundle; built only by CI so far, see
 *                      tools/macos-package.sh) and Android.
 *   platform-win32.h   Windows: builds with MinGW ("make ember.exe"), tried
 *                      only under Wine so far (see the notes there)
 *
 * Like desktop.h, this is included into main.c, so the build commands
 * (launcher/Makefile, Buildroot, android/.../CMakeLists.txt) don't change.
 *
 * Starting a game (launch_net in main.c, emus.h) goes through pf_spawn_game
 * and pf_stop. Not moved here yet (ROADMAP "Windows and macOS apps"): the
 * network calls (netnear.h, the companion app), the gamepad and input devices
 * (linux/input.h), and the handheld-only shell helpers (ember-volume,
 * ember-sync, reboot...). On Windows, platform-win32.h also brings the few
 * POSIX calls main.c uses that Windows lacks (glob, fnmatch, getline...).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_PLATFORM_H
#define EMBER_PLATFORM_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef _WIN32
typedef intptr_t pf_pid;        /* a process handle, as _spawnvp() returns it */
#else
#include <sys/types.h>
typedef pid_t pf_pid;
#endif

/* the console build uses only some of these: no warnings for the rest */
#if defined(__GNUC__) || defined(__clang__)
#define PF_FN static __attribute__((unused))
#else
#define PF_FN static
#endif

/* pf_spawn() flags */
enum {
    PF_QUIET        = 1 << 0,   /* its output and errors go nowhere */
    PF_NO_INPUT     = 1 << 1,   /* it reads nothing (input from the null device) */
    PF_WITH_PARENT  = 1 << 2,   /* it ends when the launcher ends (Linux only so far) */
    PF_LOW_PRIORITY = 1 << 3,   /* the menus and games always come first */
    PF_DETACH       = 1 << 4,   /* nobody waits for it: returns 1, not a process */
    PF_GROUP        = 1 << 5,   /* pf_spawn_game: pf_stop ends it and what it started */
};

/* the separator of the folders in PATH */
#ifdef _WIN32
#define PF_PATH_SEP ';'
#define PF_PATH_SEP_S ";"
#else
#define PF_PATH_SEP ':'
#define PF_PATH_SEP_S ":"
#endif

/* pf_signal() */
enum PfSignal { PF_KILL, PF_PAUSE, PF_RESUME };

/* Starts argv[0] (looked up in PATH) with argv. Returns the process (> 0), or
   -1 if it could not be started. A program that isn't found ends with 127. */
PF_FN pf_pid pf_spawn(char *const argv[], int flags);
/* The same, with its output readable from *fd (pf_read, pf_close). pipe_size:
   how much it may write ahead of us (0: the default); nowait: reads don't block. */
PF_FN pf_pid pf_spawn_reader(char *const argv[], int flags, int *fd, size_t pipe_size, int nowait);
/* Whether it has ended, without waiting. code (may be NULL): its exit code,
   or -1 when it didn't exit by itself (killed). */
PF_FN int pf_done(pf_pid pid, int *code);
/* Waits for it to end: its exit code, or -1. */
PF_FN int pf_wait(pf_pid pid);
/* Kill, pause or resume it: 0, or -1 (also where pausing isn't possible). */
PF_FN int pf_signal(pf_pid pid, enum PfSignal sig);

/* Starting a game or an emulator: more say over it than pf_spawn has. */
typedef struct {
    const char *program;        /* the program file; NULL: argv[0], looked up in PATH */
    char *const *argv;          /* argv[0] is its name; ends with NULL */
    int in_fd;                  /* its input reads from this, or -1 */
    const char *log;            /* its output and errors go to this file, made anew
                                   (the command line first); NULL: where ours go */
    int flags;                  /* PF_NO_INPUT (with in_fd -1), PF_GROUP */
} PfGame;
/* the process (> 0), or -1 when it could not be started. (Linux: a program
   that isn't there is only seen when it ends with 127, as with pf_spawn.) */
PF_FN pf_pid pf_spawn_game(const PfGame *g);
/* Ends a pf_spawn_game program (with PF_GROUP, all it started too). force 0
   asks it to close, 1 ends it at once. Also right after pf_done or pf_wait
   said it ended, for what it left running. 0, or -1. */
PF_FN int pf_stop(pf_pid pid, int force);

/* Runs fn(arg) alongside the launcher, without waiting for it and with no
   way to stop it (downloads in the background). It gets its own copy of the
   size bytes at arg, so the caller may free them right away. 0, or -1. */
PF_FN int pf_detach_call(void (*fn)(void *), const void *arg, size_t size);

/* reading what pf_spawn_reader's program writes: bytes read, 0 at the end,
   -1 when nothing is there yet (nowait) or on an error */
PF_FN long pf_read(int fd, void *buf, size_t n);
PF_FN void pf_close(int fd);

/* whether a program of that name is in PATH */
PF_FN int pf_find_program(const char *name);
/* opens a web page in the browser, without waiting for it */
PF_FN void pf_open_url(const char *url);
#ifdef __APPLE__
/* the program inside a macOS app bundle ("/Applications/Dolphin.app" ->
   ".../Contents/MacOS/Dolphin"): 1, or 0 when it isn't an app */
PF_FN int pf_app_program(const char *app, char *out, size_t n);
#endif
/* the same, with where it is (Windows: "name" also finds name.exe) */
PF_FN int pf_which(const char *name, char *out, size_t n);
/* whether this file is a program that can be started */
PF_FN int pf_is_program(const char *path);

/* network sockets (Play together): what differs from BSD sockets */
PF_FN int pf_net_init(void);                          /* once before the first socket: 0 or -1 */
PF_FN void pf_sock_close(int fd);
PF_FN int pf_sock_nonblock(int fd);                   /* also not inherited by programs we start */

/* files and folders */
PF_FN int pf_exists(const char *path);
PF_FN int pf_mkdir(const char *dir);                  /* one level: 0 or -1 */
/* the absolute path with links resolved, in out; NULL when it doesn't exist */
PF_FN char *pf_realpath(const char *path, char *out, size_t n);
/* the disk that holds path: 1 and its free and total bytes, or 0 */
PF_FN int pf_disk_space(const char *path, unsigned long long *free_b, unsigned long long *total_b);

#ifdef _WIN32
#include "platform-win32.h"
#else
#include "platform-posix.h"
#endif

/* ---- the same everywhere: built on the calls above ---- */

/* pf_spawn, then waits for it: its exit code, or -1 */
PF_FN int pf_run(char *const argv[], int flags) {
    pf_pid pid = pf_spawn(argv, flags);
    return pid > 0 ? pf_wait(pid) : -1;
}

/* the folder and the folders above it */
PF_FN void pf_mkdirs(const char *dir) {
    char p[4096];
    snprintf(p, sizeof p, "%s", dir);
    for (char *c = p + 1; *c; c++) {
#ifdef _WIN32
        int sep = (*c == '/' || *c == '\\') && c[-1] != ':';   /* "C:/" is a drive */
#else
        int sep = *c == '/';
#endif
        if (sep) { char k = *c; *c = 0; pf_mkdir(p); *c = k; }
    }
    pf_mkdir(p);
}

#endif
