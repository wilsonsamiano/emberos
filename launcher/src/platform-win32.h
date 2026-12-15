/*
 * platform.h for Windows. It builds with MinGW (x86_64-w64-mingw32-gcc, see
 * "make ember-windows" in launcher/Makefile) but HAS NOT RUN ON WINDOWS YET.
 * Each GUESS below is a choice to check once it does.
 *
 *   Programs: CreateProcessW with a quoted UTF-16 command line, so a game in
 *   "C:/Users/Me/My Games" arrives as one argument. Each process gets a job
 *   object when it must end with the launcher (PF_WITH_PARENT) or be ended
 *   with all it started (PF_GROUP), and only the handles it is meant to
 *   have (PROC_THREAD_ATTRIBUTE_HANDLE_LIST).
 *
 *   Paths: the launcher works in UTF-8. The A calls and the C library read
 *   paths in the "ANSI" code page, which ember.manifest sets to UTF-8
 *   (activeCodePage, Windows 10 1903 and later). GUESS: older Windows gets
 *   the local code page, where names with other letters fail.
 *
 * Further down: the POSIX calls main.c uses that Windows doesn't have
 * (glob, fnmatch, getline, strverscmp, ...), as small stand-ins.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>           /* before windows.h */
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
#include <ctype.h>
#include <direct.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* ---------- text: UTF-8 (ours) and UTF-16 (Windows' W calls) ---------- */
/* malloc'd, NULL on failure */
PF_FN wchar_t *pf_wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = n > 0 ? malloc((size_t)n * sizeof *w) : NULL;
    if (w && MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n) <= 0) { free(w); w = NULL; }
    return w;
}

/* one argument, quoted the way programs read it back (CommandLineToArgvW and
   the C runtime): only when needed; backslashes doubled before a quote */
PF_FN size_t pf_quote(wchar_t *out, const wchar_t *a) {
    size_t o = 0;
    if (*a && !wcspbrk(a, L" \t\n\v\"")) {
        for (; *a; a++) { if (out) out[o] = *a; o++; }
        return o;
    }
    if (out) out[o] = L'"';
    o++;
    for (;; a++) {
        size_t bs = 0;
        while (*a == L'\\') { a++; bs++; }
        size_t times = !*a ? bs * 2 : *a == L'"' ? bs * 2 + 1 : bs;
        for (size_t i = 0; i < times; i++) { if (out) out[o] = L'\\'; o++; }
        if (!*a) break;
        if (out) out[o] = *a;
        o++;
    }
    if (out) out[o] = L'"';
    return o + 1;
}

/* argv as one command line (malloc'd), or NULL */
PF_FN wchar_t *pf_cmdline(char *const argv[]) {
    wchar_t *w[64];
    int n = 0;
    size_t len = 1;
    for (; argv[n] && n < 64; n++) {
        if (!(w[n] = pf_wide(argv[n]))) { while (n--) free(w[n]); return NULL; }
        len += pf_quote(NULL, w[n]) + 1;
    }
    wchar_t *cmd = len <= 32767 ? malloc(len * sizeof *cmd) : NULL;
    size_t o = 0;
    for (int i = 0; i < n; i++) {
        if (cmd) { if (i) cmd[o++] = L' '; o += pf_quote(cmd + o, w[i]); }
        free(w[i]);
    }
    if (cmd) cmd[o] = 0;
    return cmd;
}

/* ---------- the processes we started ---------- */
/* pf_pid is the process handle. Kept until the next start after it ended, so
   pf_stop still reaches what it left running (its job). */
typedef struct { HANDLE proc, job; int ended, code; } PfProc;
static PfProc pf_procs[64];

PF_FN PfProc *pf_proc(pf_pid pid) {
    for (int i = 0; i < 64; i++) if (pf_procs[i].proc && (intptr_t)pf_procs[i].proc == pid) return &pf_procs[i];
    return NULL;
}

PF_FN void pf_purge(void) {
    for (int i = 0; i < 64; i++) {
        if (!pf_procs[i].proc || !pf_procs[i].ended) continue;
        CloseHandle(pf_procs[i].proc);
        if (pf_procs[i].job) CloseHandle(pf_procs[i].job);   /* PF_WITH_PARENT: also ends what is left */
        memset(&pf_procs[i], 0, sizeof pf_procs[i]);
    }
}

PF_FN HANDLE pf_null(int write) {
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, FALSE};
    return CreateFileW(L"NUL", write ? GENERIC_WRITE : GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, NULL);
}
PF_FN int pf_handle_ok(HANDLE h) { return h && h != INVALID_HANDLE_VALUE; }

/* The one place a program is started. in/out/err: its standard handles (NULL:
   none); they are handed over as inheritable copies, and nothing else is.
   console: 0 starts console programs without a window (helpers). */
PF_FN pf_pid pf_create(const char *program, char *const argv[], HANDLE in, HANDLE out, HANDLE err, int flags, int console) {
    pf_purge();
    wchar_t *cmd = pf_cmdline(argv), *app = program ? pf_wide(program) : NULL;
    if (!cmd || (program && !app)) { free(cmd); free(app); return -1; }

    HANDLE std[3] = {in, out, err}, dup[3] = {NULL, NULL, NULL}, list[3];
    int nl = 0;
    HANDLE self = GetCurrentProcess();
    for (int i = 0; i < 3; i++) {
        if (!pf_handle_ok(std[i])) continue;
        int k = 0;
        while (k < i && std[k] != std[i]) k++;
        if (k < i) { dup[i] = dup[k]; continue; }            /* out and err the same file */
        if (DuplicateHandle(self, std[i], self, &dup[i], 0, TRUE, DUPLICATE_SAME_ACCESS)) list[nl++] = dup[i];
    }

    STARTUPINFOEXW si;
    memset(&si, 0, sizeof si);
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = dup[0];
    si.StartupInfo.hStdOutput = dup[1];
    si.StartupInfo.hStdError = dup[2];
    SIZE_T asz = 0;
    InitializeProcThreadAttributeList(NULL, 1, 0, &asz);
    si.lpAttributeList = malloc(asz);
    int attrs = si.lpAttributeList && InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &asz);
    if (attrs && nl) UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, list, nl * sizeof *list, NULL, NULL);

    int want_job = (flags & (PF_GROUP | PF_WITH_PARENT)) && !(flags & PF_DETACH);
    DWORD cf = CREATE_UNICODE_ENVIRONMENT | CREATE_SUSPENDED;
    if (attrs) cf |= EXTENDED_STARTUPINFO_PRESENT;
    if (!console) cf |= CREATE_NO_WINDOW;
    /* GUESS: below normal for the posix nice 10 */
    if (flags & PF_LOW_PRIORITY) cf |= BELOW_NORMAL_PRIORITY_CLASS;
    PROCESS_INFORMATION pi;
    /* (no list of handles: then none are inherited at all) */
    BOOL ok = CreateProcessW(app, cmd, NULL, NULL, nl > 0 && attrs, cf, NULL, NULL, &si.StartupInfo, &pi);
    if (attrs) DeleteProcThreadAttributeList(si.lpAttributeList);
    free(si.lpAttributeList);
    for (int i = 0; i < nl; i++) CloseHandle(list[i]);   /* the copies; the program has its own now */
    free(cmd);
    free(app);
    if (!ok) return -1;

    HANDLE job = NULL;
    if (want_job && (job = CreateJobObjectW(NULL, NULL))) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li;
        memset(&li, 0, sizeof li);
        if (flags & PF_WITH_PARENT) li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);
        if (!AssignProcessToJobObject(job, pi.hProcess)) { CloseHandle(job); job = NULL; }
    }
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    if (flags & PF_DETACH) { CloseHandle(pi.hProcess); return 1; }

    int i = 0;
    while (i < 64 && pf_procs[i].proc) i++;
    if (i == 64) {                       /* GUESS: never 64 at once; then it isn't watched */
        if (job) CloseHandle(job);
        CloseHandle(pi.hProcess);
        return 1;
    }
    pf_procs[i].proc = pi.hProcess;
    pf_procs[i].job = job;
    return (intptr_t)pi.hProcess;
}

PF_FN pf_pid pf_spawn(char *const argv[], int flags) {
    HANDLE in = (flags & PF_NO_INPUT) ? pf_null(0) : GetStdHandle(STD_INPUT_HANDLE);
    HANDLE out = (flags & PF_QUIET) ? pf_null(1) : GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE err = (flags & PF_QUIET) ? out : GetStdHandle(STD_ERROR_HANDLE);
    pf_pid pid = pf_create(NULL, argv, in, out, err, flags, 0);
    if (flags & PF_NO_INPUT) CloseHandle(in);
    if (flags & PF_QUIET) CloseHandle(out);
    return pid;
}

/* fds that pf_read must not wait on */
static int pf_nowait_fds[16];
PF_FN int pf_is_nowait(int fd) {
    for (int i = 0; i < 16; i++) if (pf_nowait_fds[i] == fd + 1) return 1;
    return 0;
}

PF_FN pf_pid pf_spawn_reader(char *const argv[], int flags, int *fd, size_t pipe_size, int nowait) {
    HANDLE r, w;
    *fd = -1;
    if (!CreatePipe(&r, &w, NULL, (DWORD)pipe_size)) return -1;
    HANDLE in = (flags & PF_NO_INPUT) ? pf_null(0) : GetStdHandle(STD_INPUT_HANDLE);
    HANDLE err = (flags & PF_QUIET) ? pf_null(1) : GetStdHandle(STD_ERROR_HANDLE);
    pf_pid pid = pf_create(NULL, argv, in, w, err, flags, 0);
    CloseHandle(w);                     /* the end comes when the program's copy closes */
    if (flags & PF_NO_INPUT) CloseHandle(in);
    if (flags & PF_QUIET) CloseHandle(err);
    if (pid < 0) { CloseHandle(r); return -1; }
    *fd = _open_osfhandle((intptr_t)r, _O_RDONLY | _O_BINARY);
    if (*fd < 0) { CloseHandle(r); return pid; }
    if (nowait) for (int i = 0; i < 16; i++) if (!pf_nowait_fds[i]) { pf_nowait_fds[i] = *fd + 1; break; }
    return pid;
}

PF_FN pf_pid pf_spawn_game(const PfGame *g) {
    HANDLE in = NULL, out = NULL, own_in = NULL;
    if (g->in_fd >= 0) in = (HANDLE)_get_osfhandle(g->in_fd);
    else if (g->flags & PF_NO_INPUT) in = own_in = pf_null(0);
    else in = GetStdHandle(STD_INPUT_HANDLE);
    if (g->log) {
        wchar_t *w = pf_wide(g->log);
        if (w) out = CreateFileW(w, GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        free(w);
        if (pf_handle_ok(out)) {
            DWORD wr;
            for (int i = 0; g->argv[i]; i++) {
                WriteFile(out, g->argv[i], (DWORD)strlen(g->argv[i]), &wr, NULL);
                WriteFile(out, g->argv[i + 1] ? " " : "\r\n", g->argv[i + 1] ? 1 : 2, &wr, NULL);
            }
        }
    } else out = GetStdHandle(STD_OUTPUT_HANDLE);
    pf_pid pid = pf_create(g->program, g->argv, in, out, out, g->flags, 1);
    if (pid < 0 && pf_handle_ok(out) && g->log) {
        char m[96];
        DWORD wr, e = GetLastError();
        int n = snprintf(m, sizeof m, "ember: could not start it (Windows error %lu)\r\n", (unsigned long)e);
        WriteFile(out, m, (DWORD)n, &wr, NULL);
    }
    if (g->log && pf_handle_ok(out)) CloseHandle(out);
    if (own_in) CloseHandle(own_in);
    return pid;
}

/* exit codes from 0xC0000000 are crashes (access violation...): -1, as a
   signal is on Linux */
PF_FN int pf_code(DWORD c) { return c >= 0xC0000000UL ? -1 : (int)c; }

PF_FN int pf_done(pf_pid pid, int *code) {
    PfProc *p = pid > 0 ? pf_proc(pid) : NULL;
    if (!p) return 0;
    if (!p->ended) {
        if (WaitForSingleObject(p->proc, 0) != WAIT_OBJECT_0) return 0;
        DWORD c = 0;
        GetExitCodeProcess(p->proc, &c);
        p->code = pf_code(c);
        p->ended = 1;
    }
    if (code) *code = p->code;
    return 1;
}

PF_FN int pf_wait(pf_pid pid) {
    PfProc *p = pid > 0 ? pf_proc(pid) : NULL;
    int code = -1;
    if (!p) return -1;
    if (!p->ended) WaitForSingleObject(p->proc, INFINITE);
    pf_done(pid, &code);
    return code;
}

/* pausing a program from outside (the music's pause): no documented call;
   NtSuspendProcess in ntdll is the one others use. GUESS: it is still there. */
typedef LONG (NTAPI *PfNtProc)(HANDLE);
PF_FN int pf_signal(pf_pid pid, enum PfSignal sig) {
    PfProc *p = pid > 0 ? pf_proc(pid) : NULL;
    if (!p || p->ended) return -1;
    if (sig == PF_KILL) return TerminateProcess(p->proc, 1) ? 0 : -1;
    HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    PfNtProc f = nt ? (PfNtProc)(void (*)(void))GetProcAddress(nt, sig == PF_PAUSE ? "NtSuspendProcess" : "NtResumeProcess") : NULL;
    return f && f(p->proc) >= 0 ? 0 : -1;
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

/* pf_stop: a polite close is WM_CLOSE to each of its windows (what the close
   button sends); emulators then save and end the way they do on their own */
typedef struct { DWORD ids[64]; int n; } PfIds;
PF_FN BOOL CALLBACK pf_close_win(HWND w, LPARAM l) {
    const PfIds *ids = (const PfIds *)l;
    DWORD id = 0;
    GetWindowThreadProcessId(w, &id);
    for (int i = 0; i < ids->n; i++) if (ids->ids[i] == id && IsWindowVisible(w)) { PostMessageW(w, WM_CLOSE, 0, 0); break; }
    return TRUE;
}

PF_FN int pf_stop(pf_pid pid, int force) {
    PfProc *p = pid > 0 ? pf_proc(pid) : NULL;
    if (!p) return -1;
    if (force) {
        if (p->job) return TerminateJobObject(p->job, 1) ? 0 : -1;
        return p->ended || TerminateProcess(p->proc, 1) ? 0 : -1;
    }
    PfIds ids;
    ids.n = 0;
    if (p->job) {
        struct { JOBOBJECT_BASIC_PROCESS_ID_LIST l; ULONG_PTR more[63]; } jl;
        memset(&jl, 0, sizeof jl);
        jl.l.NumberOfAssignedProcesses = 64;
        if (QueryInformationJobObject(p->job, JobObjectBasicProcessIdList, &jl, sizeof jl, NULL))
            for (DWORD i = 0; i < jl.l.NumberOfProcessIdsInList && ids.n < 64; i++) ids.ids[ids.n++] = (DWORD)jl.l.ProcessIdList[i];
    }
    if (!ids.n && !p->ended) ids.ids[ids.n++] = GetProcessId(p->proc);
    EnumWindows(pf_close_win, (LPARAM)&ids);
    return 0;
}

PF_FN long pf_read(int fd, void *buf, size_t n) {
    if (pf_is_nowait(fd)) {
        DWORD avail = 0;
        if (!PeekNamedPipe((HANDLE)_get_osfhandle(fd), NULL, 0, NULL, &avail, NULL)) return GetLastError() == ERROR_BROKEN_PIPE ? 0 : -1;
        if (!avail) return -1;
        if (n > avail) n = avail;
    }
    return (long)_read(fd, buf, (unsigned)n);
}
PF_FN void pf_close(int fd) {
    if (fd < 0) return;
    for (int i = 0; i < 16; i++) if (pf_nowait_fds[i] == fd + 1) pf_nowait_fds[i] = 0;
    _close(fd);
}

/* ---------- sockets: Winsock, which starts with WSAStartup ---------- */
PF_FN int pf_net_init(void) {
    static int done;
    WSADATA w;
    if (!done) done = WSAStartup(MAKEWORD(2, 2), &w) == 0 ? 1 : -1;
    return done > 0 ? 0 : -1;
}
/* (a SOCKET kept in an int: Windows' are small numbers, INVALID_SOCKET is -1) */
PF_FN void pf_sock_close(int fd) { if (fd >= 0) closesocket((SOCKET)fd); }
PF_FN int pf_sock_nonblock(int fd) {
    u_long on = 1;
    SetHandleInformation((HANDLE)(intptr_t)fd, HANDLE_FLAG_INHERIT, 0);
    return ioctlsocket((SOCKET)fd, FIONBIO, &on) == 0 ? 0 : -1;
}

/* ---------- files and folders ---------- */
PF_FN int pf_exists(const char *path) { return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES; }
PF_FN int pf_mkdir(const char *dir) { return CreateDirectoryA(dir, NULL) ? 0 : -1; }

/* (forward slashes kept: everything in the launcher builds paths with '/') */
PF_FN char *pf_realpath(const char *path, char *out, size_t n) {
    if (!pf_exists(path) || !GetFullPathNameA(path, (DWORD)n, out, NULL)) return NULL;
    for (char *c = out; *c; c++) if (*c == '\\') *c = '/';
    size_t l = strlen(out);
    if (l > 3 && out[l - 1] == '/') out[l - 1] = 0;
    return out;
}

PF_FN int pf_disk_space(const char *path, unsigned long long *free_b, unsigned long long *total_b) {
    ULARGE_INTEGER avail, total;
    if (!GetDiskFreeSpaceExA(path, &avail, &total, NULL) || total.QuadPart == 0) return 0;
    *free_b = avail.QuadPart;
    *total_b = total.QuadPart;
    return 1;
}

/* a file whose name ends in .exe, .com, .bat or .cmd */
PF_FN int pf_is_program(const char *path) {
    DWORD a = GetFileAttributesA(path);
    const char *dot = strrchr(path, '.');
    if (a == INVALID_FILE_ATTRIBUTES || (a & FILE_ATTRIBUTE_DIRECTORY) || !dot) return 0;
    return !_stricmp(dot, ".exe") || !_stricmp(dot, ".com") || !_stricmp(dot, ".bat") || !_stricmp(dot, ".cmd");
}

PF_FN int pf_which(const char *name, char *out, size_t n) {
    const char *dot = strrchr(name, '.');
    int has_ext = dot && !strpbrk(dot, "/\\");
    if (strpbrk(name, "/\\:")) {
        snprintf(out, n, "%s%s", name, has_ext ? "" : ".exe");
        if (pf_is_program(out)) return 1;
        snprintf(out, n, "%s", name);
        return pf_is_program(out);
    }
    const char *path = getenv("PATH");
    for (const char *d = path ? path : ""; *d; ) {
        size_t len = strcspn(d, ";");
        if (len) {
            for (int k = has_ext; k < 2; k++)
                if ((size_t)snprintf(out, n, "%.*s/%s%s", (int)len, d, name, k ? "" : ".exe") < n && pf_is_program(out)) return 1;
        }
        if (!d[len]) break;
        d += len + 1;
    }
    if (n) out[0] = 0;
    return 0;
}

PF_FN int pf_find_program(const char *name) {
    char p[MAX_PATH * 4];
    return pf_which(name, p, sizeof p);
}

/* the user's Documents folder (it may be moved, to OneDrive or another
   drive), '/' between folders; "" when unknown */
/* (from shlobj.h, which can't be included: its VIEW_ names clash with ours) */
#ifndef CSIDL_PERSONAL
#define CSIDL_PERSONAL 0x0005
#endif
DECLSPEC_IMPORT HRESULT WINAPI SHGetFolderPathW(HWND, int, HANDLE, DWORD, LPWSTR);
PF_FN const char *pf_documents_dir(void) {
    static char d[MAX_PATH * 3];
    wchar_t w[MAX_PATH];
    if (!d[0] && SHGetFolderPathW(NULL, CSIDL_PERSONAL, NULL, 0, w) == S_OK && WideCharToMultiByte(CP_UTF8, 0, w, -1, d, sizeof d, NULL, NULL) > 0)
        for (char *c = d; *c; c++) if (*c == '\\') *c = '/';
    return d;
}

/* a web page in the browser, a folder in Explorer */
PF_FN void pf_open_url(const char *url) {
    wchar_t *w = pf_wide(url);
    if (w) ShellExecuteW(NULL, L"open", w, NULL, NULL, SW_SHOWNORMAL);
    free(w);
}

/* ======================================================================
 * POSIX calls main.c uses that Windows doesn't have
 * ====================================================================== */
#define FNM_NOMATCH 1
#define FNM_CASEFOLD (1 << 4)
/* *, ? and [...] ([!...] too); FNM_CASEFOLD: any letter case */
PF_FN int fnmatch(const char *pat, const char *s, int flags) {
    int fold = flags & FNM_CASEFOLD;
#define PF_LC(c) (fold ? tolower((unsigned char)(c)) : (unsigned char)(c))
    for (; *pat; pat++, s++) {
        if (*pat == '*') {
            while (*pat == '*') pat++;
            if (!*pat) return 0;
            for (; *s; s++) if (!fnmatch(pat, s, flags)) return 0;
            return FNM_NOMATCH;
        }
        if (!*s) return FNM_NOMATCH;
        if (*pat == '?') continue;
        if (*pat == '[') {
            const char *p = pat + 1;
            int neg = *p == '!' || *p == '^', hit = 0;
            if (neg) p++;
            for (int first = 1; *p && (first || *p != ']'); p++, first = 0) {
                if (p[1] == '-' && p[2] && p[2] != ']') {
                    if (PF_LC(*s) >= PF_LC(*p) && PF_LC(*s) <= PF_LC(p[2])) hit = 1;
                    p += 2;
                } else if (PF_LC(*s) == PF_LC(*p)) hit = 1;
            }
            if (*p != ']') { if (*s != '[') return FNM_NOMATCH; continue; }   /* no closing ]: a plain [ */
            if (hit == neg) return FNM_NOMATCH;
            pat = p;
            continue;
        }
        if (PF_LC(*pat) != PF_LC(*s)) return FNM_NOMATCH;
    }
#undef PF_LC
    return *s ? FNM_NOMATCH : 0;
}

/* glob(): wildcards in any part of the path, results sorted; '/' or '\\' */
typedef struct { size_t gl_pathc; char **gl_pathv; size_t cap; } glob_t;
#define GLOB_NOMATCH 3
PF_FN void pf_glob_add(glob_t *g, const char *p) {
    if (g->gl_pathc + 2 > g->cap) {
        size_t c = g->cap ? g->cap * 2 : 16;
        char **v = realloc(g->gl_pathv, c * sizeof *v);
        if (!v) return;
        g->gl_pathv = v;
        g->cap = c;
    }
    g->gl_pathv[g->gl_pathc++] = _strdup(p);
    g->gl_pathv[g->gl_pathc] = NULL;
}
/* dir: what is matched so far (ends in a separator, or ""); rest: the pattern left */
PF_FN void pf_glob_walk(glob_t *g, const char *dir, const char *rest) {
    size_t seg = strcspn(rest, "/\\");
    char part[MAX_PATH], next[MAX_PATH * 2];
    snprintf(part, sizeof part, "%.*s", (int)seg, rest);
    const char *after = rest[seg] ? rest + seg + 1 : NULL;
    if (!strpbrk(part, "*?[")) {
        snprintf(next, sizeof next, "%s%s", dir, part);
        if (!after) { if (pf_exists(next)) pf_glob_add(g, next); return; }
        strncat(next, "/", sizeof next - strlen(next) - 1);
        pf_glob_walk(g, next, after);
        return;
    }
    DIR *d = opendir(*dir ? dir : ".");
    struct dirent *e;
    if (!d) return;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' && part[0] != '.') continue;
        if (fnmatch(part, e->d_name, FNM_CASEFOLD)) continue;    /* Windows names: any case */
        snprintf(next, sizeof next, "%s%s", dir, e->d_name);
        if (!after) pf_glob_add(g, next);
        else { strncat(next, "/", sizeof next - strlen(next) - 1); pf_glob_walk(g, next, after); }
    }
    closedir(d);
}
PF_FN int pf_glob_cmp(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }
PF_FN int glob(const char *pat, int flags, int (*errf)(const char *, int), glob_t *g) {
    (void)flags; (void)errf;
    memset(g, 0, sizeof *g);
    char root[8] = "";
    if (isalpha((unsigned char)pat[0]) && pat[1] == ':' && (pat[2] == '/' || pat[2] == '\\')) { snprintf(root, sizeof root, "%.2s/", pat); pat += 3; }
    else if (pat[0] == '/' || pat[0] == '\\') { snprintf(root, sizeof root, "/"); pat++; }
    pf_glob_walk(g, root, pat);
    if (!g->gl_pathc) return GLOB_NOMATCH;
    qsort(g->gl_pathv, g->gl_pathc, sizeof *g->gl_pathv, pf_glob_cmp);
    return 0;
}
PF_FN void globfree(glob_t *g) {
    for (size_t i = 0; i < g->gl_pathc; i++) free(g->gl_pathv[i]);
    free(g->gl_pathv);
    memset(g, 0, sizeof *g);
}

/* glibc's: "a9" before "a10" */
PF_FN int strverscmp(const char *a, const char *b) {
    while (*a && *b) {
        if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
            const char *x = a, *y = b;
            while (*x == '0') x++;
            while (*y == '0') y++;
            size_t lx = 0, ly = 0;
            while (isdigit((unsigned char)x[lx])) lx++;
            while (isdigit((unsigned char)y[ly])) ly++;
            if (lx != ly) return lx < ly ? -1 : 1;
            int c = strncmp(x, y, lx);
            if (c) return c;
            a = x + lx;
            b = y + ly;
            continue;
        }
        if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

PF_FN char *strndup(const char *s, size_t n) {
    size_t l = strnlen(s, n);
    char *d = malloc(l + 1);
    if (d) { memcpy(d, s, l); d[l] = 0; }
    return d;
}

PF_FN char *strcasestr(const char *h, const char *n) {
    size_t l = strlen(n);
    for (; *h; h++) if (!_strnicmp(h, n, l)) return (char *)h;
    return l ? NULL : (char *)h;
}

PF_FN ssize_t getline(char **line, size_t *cap, FILE *f) {
    size_t len = 0;
    int c;
    if (!*line || !*cap) { *cap = 256; if (!(*line = malloc(*cap))) return -1; }
    while ((c = fgetc(f)) != EOF) {
        if (len + 2 > *cap) {
            char *b = realloc(*line, *cap * 2);
            if (!b) return -1;
            *line = b;
            *cap *= 2;
        }
        (*line)[len++] = (char)c;
        if (c == '\n') break;
    }
    (*line)[len] = 0;
    return len ? (ssize_t)len : -1;
}

/* time */
PF_FN struct tm *localtime_r(const time_t *t, struct tm *tm) { return localtime_s(tm, t) == 0 ? tm : NULL; }
PF_FN struct tm *gmtime_r(const time_t *t, struct tm *tm) { return gmtime_s(tm, t) == 0 ? tm : NULL; }
#define timegm _mkgmtime
/* glibc's "%-d" (no leading zero) is "%#d" here; an unknown one ends the program */
PF_FN size_t pf_strftime(char *s, size_t n, const char *fmt, const struct tm *tm) {
    char f[256];
    size_t o = 0;
    for (; *fmt && o + 3 < sizeof f; fmt++) {
        if (fmt[0] == '%' && fmt[1] == '-') { f[o++] = '%'; f[o++] = '#'; fmt++; }
        else f[o++] = *fmt;
    }
    f[o] = 0;
    return strftime(s, n, f, tm);
}
#define strftime pf_strftime
#ifndef CLOCK_BOOTTIME
#define CLOCK_BOOTTIME CLOCK_MONOTONIC     /* (counts sleep too on Windows) */
#endif

#define _SC_NPROCESSORS_ONLN 84
PF_FN long sysconf(int what) {
    SYSTEM_INFO si;
    if (what != _SC_NPROCESSORS_ONLN) return -1;
    GetSystemInfo(&si);
    return (long)si.dwNumberOfProcessors;
}

/* no links to tell apart, no non-blocking files: the handheld's named pipes
   and status files aren't used on Windows */
#define lstat stat
#define mkfifo(path, mode) (-1)
#ifndef O_NONBLOCK
#define O_NONBLOCK 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC _O_NOINHERIT
#endif

/* (the launcher's setenv(name, "", 1) means "off": Windows removes the name) */
PF_FN int setenv(const char *name, const char *val, int overwrite) {
    if (!overwrite && getenv(name)) return 0;
    return _putenv_s(name, val);
}
PF_FN int unsetenv(const char *name) { return _putenv_s(name, ""); }
