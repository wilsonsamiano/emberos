/*
 * platform.h for Windows. FIRST VERSION, NOT RUN ON WINDOWS YET: it compiles
 * with MinGW (x86_64-w64-mingw32-gcc), and the rest of main.c doesn't build
 * for Windows yet (see the list in platform.h). Each GUESS below is a
 * choice to check once the Windows app starts.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <windows.h>

/* GUESS: _spawnvp() for a first version. It doesn't quote arguments, so one
   with a space in it (a game in "My Games") arrives split in two, and it can't
   send output away (PF_QUIET) or end with the launcher (PF_WITH_PARENT).
   The real version: CreateProcessW() with a quoted, UTF-16 command line,
   STARTUPINFO handles for PF_QUIET/PF_NO_INPUT, CREATE_NO_WINDOW so helper
   programs don't flash a console, and a job object with
   JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE for PF_WITH_PARENT. */
PF_FN pf_pid pf_spawn(char *const argv[], int flags) {
    intptr_t h = _spawnvp(_P_NOWAIT, argv[0], (const char *const *)argv);
    if (h == -1) return -1;
    if (flags & PF_LOW_PRIORITY) SetPriorityClass((HANDLE)h, BELOW_NORMAL_PRIORITY_CLASS);
    if (flags & PF_DETACH) { CloseHandle((HANDLE)h); return 1; }
    return h;
}

/* GUESS: not done yet. Its users (command output, the video previews) say
   "not available" when it fails. CreatePipe() plus PeekNamedPipe() for nowait. */
PF_FN pf_pid pf_spawn_reader(char *const argv[], int flags, int *fd, size_t pipe_size, int nowait) {
    (void)argv; (void)flags; (void)pipe_size; (void)nowait;
    *fd = -1;
    return -1;
}

PF_FN int pf_done(pf_pid pid, int *code) {
    if (pid <= 0 || WaitForSingleObject((HANDLE)pid, 0) != WAIT_OBJECT_0) return 0;
    DWORD c = 0;
    GetExitCodeProcess((HANDLE)pid, &c);
    CloseHandle((HANDLE)pid);
    if (code) *code = (int)c;
    return 1;
}

PF_FN int pf_wait(pf_pid pid) {
    if (pid <= 0 || WaitForSingleObject((HANDLE)pid, INFINITE) != WAIT_OBJECT_0) return -1;
    DWORD c = 0;
    GetExitCodeProcess((HANDLE)pid, &c);
    CloseHandle((HANDLE)pid);
    return (int)c;
}

/* GUESS: Windows has no pausing a program from outside (the music's pause);
   NtSuspendProcess would, but isn't a documented call. */
PF_FN int pf_signal(pf_pid pid, enum PfSignal sig) {
    if (pid <= 0 || sig != PF_KILL) return -1;
    return TerminateProcess((HANDLE)pid, 1) ? 0 : -1;
}

/* GUESS: a thread instead of a process. Unlike the Linux version it shares
   the launcher's memory, so fn must touch nothing but its arg. */
typedef struct { void (*fn)(void *); size_t size; } PfCall;
static unsigned __stdcall pf_call_thread(void *p) {
    PfCall *c = p;
    c->fn(c + 1);
    free(c);
    return 0;
}
PF_FN int pf_detach_call(void (*fn)(void *), const void *arg, size_t size) {
    PfCall *c = malloc(sizeof *c + size);
    if (!c) return -1;
    c->fn = fn; c->size = size;
    memcpy(c + 1, arg, size);
    uintptr_t t = _beginthreadex(NULL, 0, pf_call_thread, c, 0, NULL);
    if (!t) { free(c); return -1; }
    CloseHandle((HANDLE)t);
    return 0;
}

PF_FN long pf_read(int fd, void *buf, size_t n) { return (long)_read(fd, buf, (unsigned)n); }
PF_FN void pf_close(int fd) { if (fd >= 0) _close(fd); }

/* GUESS: paths are the ANSI code page here; names with letters outside it
   need the wide (UTF-16) calls */
PF_FN int pf_exists(const char *path) { struct _stat st; return _stat(path, &st) == 0; }
PF_FN int pf_mkdir(const char *dir) { return _mkdir(dir); }

PF_FN char *pf_realpath(const char *path, char *out, size_t n) {
    if (!pf_exists(path) || !_fullpath(out, path, n)) return NULL;
    return out;
}

PF_FN int pf_disk_space(const char *path, unsigned long long *free_b, unsigned long long *total_b) {
    ULARGE_INTEGER avail, total;
    if (!GetDiskFreeSpaceExA(path, &avail, &total, NULL) || total.QuadPart == 0) return 0;
    *free_b = avail.QuadPart;
    *total_b = total.QuadPart;
    return 1;
}

PF_FN int pf_find_program(const char *name) {
    char full[MAX_PATH];
    return SearchPathA(NULL, name, ".exe", sizeof full, full, NULL) > 0;
}
