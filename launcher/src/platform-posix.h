/*
 * platform.h for Linux, and for now macOS and Android: fork() and exec().
 *
 * Android (GUESS): the app can start programs this way, but games there go to
 * RetroArch for Android as an Android "intent" (ROADMAP "Android app"), which
 * will need its own call next to pf_spawn rather than this.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <dirent.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
#ifdef __APPLE__
#include <ctype.h>
#include <spawn.h>
extern char **environ;
#endif

/* in the child, between fork and exec; parent: the launcher's pid */
PF_FN void pf_child_setup(int flags, pid_t parent) {
    if (flags & (PF_QUIET | PF_NO_INPUT)) {
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) {
            if (flags & PF_NO_INPUT) dup2(nul, 0);
            if (flags & PF_QUIET) { dup2(nul, 1); dup2(nul, 2); }
            if (nul > 2) close(nul);
        }
    }
#ifdef __linux__
    if (flags & PF_WITH_PARENT) {
        prctl(PR_SET_PDEATHSIG, SIGTERM);
        if (getppid() != parent) _exit(0);      /* the launcher ended before that */
    }
#else
    (void)parent;
#endif
    /* GUESS for macOS: no PR_SET_PDEATHSIG there, so these can outlive a
       launcher that crashes; a kqueue NOTE_EXIT watcher would be the fix */
    if (flags & PF_LOW_PRIORITY) { if (setpriority(PRIO_PROCESS, 0, 10) != 0) { /* still runs */ } }
}

PF_FN pf_pid pf_spawn(char *const argv[], int flags) {
    pid_t self = getpid(), pid = fork();
    if (pid != 0) {
        if (pid > 0 && (flags & PF_DETACH)) { waitpid(pid, NULL, 0); return 1; }
        return pid > 0 ? pid : -1;
    }
    /* PF_DETACH: a grandchild runs it, so nothing is left to wait for */
    /* (PF_WITH_PARENT means nothing then: its parent is gone on purpose) */
    if ((flags & PF_DETACH) && fork() != 0) _exit(0);
    pf_child_setup(flags & PF_DETACH ? flags & ~PF_WITH_PARENT : flags, self);
    execvp(argv[0], argv);
    _exit(127);
}

PF_FN pf_pid pf_spawn_reader(char *const argv[], int flags, int *fd, size_t pipe_size, int nowait) {
    int p[2];
    *fd = -1;
    if (pipe(p) != 0) return -1;
#ifdef F_SETPIPE_SZ
    if (pipe_size > 65536 && fcntl(p[1], F_SETPIPE_SZ, (int)pipe_size) < 0) fcntl(p[1], F_SETPIPE_SZ, 1 << 20);
#else
    (void)pipe_size;    /* macOS: pipes grow to 64 KB by themselves */
#endif
    pid_t self = getpid(), pid = fork();
    if (pid == 0) {
        pf_child_setup(flags, self);
        dup2(p[1], 1);              /* after setup: the output goes to us, not away */
        close(p[0]);
        close(p[1]);
        execvp(argv[0], argv);
        _exit(127);
    }
    close(p[1]);
    if (pid < 0) { close(p[0]); return -1; }
    if (nowait) fcntl(p[0], F_SETFL, O_NONBLOCK);
    *fd = p[0];
    return pid;
}

#ifdef __APPLE__
/* macOS: posix_spawn rather than fork. Ember is a Cocoa app with threads of
   its own there, and Apple only promises that a forked child can call exec
   right away; posix_spawn also reports a program that can't start (-1) */
PF_FN pf_pid pf_spawn_game(const PfGame *g) {
    posix_spawn_file_actions_t fa;
    posix_spawnattr_t at;
    sigset_t none, dfl;
    short fl = POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF;
    int log = -1, nul = -1, err;
    pid_t pid = -1;
    if (g->log) {
        log = open(g->log, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
        if (log >= 0) {
            /* the command line first, as on Linux */
            FILE *f = fdopen(dup(log), "w");
            if (f) { for (int i = 0; g->argv[i]; i++) fprintf(f, "%s%s", g->argv[i], g->argv[i + 1] ? " " : "\n"); fclose(f); }
        }
    }
    if (g->in_fd < 0 && (g->flags & PF_NO_INPUT)) nul = open("/dev/null", O_RDONLY | O_CLOEXEC);
    posix_spawn_file_actions_init(&fa);
    posix_spawnattr_init(&at);
    if (g->flags & PF_GROUP) { fl |= POSIX_SPAWN_SETPGROUP; posix_spawnattr_setpgroup(&at, 0); }
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
    fl |= POSIX_SPAWN_CLOEXEC_DEFAULT;     /* none of Ember's files and sockets go along */
#endif
    posix_spawnattr_setflags(&at, fl);
    sigemptyset(&none);
    posix_spawnattr_setsigmask(&at, &none);
    sigemptyset(&dfl);
    sigaddset(&dfl, SIGPIPE);
    sigaddset(&dfl, SIGCHLD);
    posix_spawnattr_setsigdefault(&at, &dfl);
    /* (dup2 to the same number would leave close-on-exec on, hence inherit) */
    int in = g->in_fd >= 0 ? g->in_fd : nul;
    if (in >= 0) posix_spawn_file_actions_adddup2(&fa, in, 0);
    if (log >= 0) { posix_spawn_file_actions_adddup2(&fa, log, 1); posix_spawn_file_actions_adddup2(&fa, log, 2); }
#ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
    for (int fd = 0; fd < 3; fd++)
        if ((fd == 0 && in < 0) || (fd > 0 && log < 0)) posix_spawn_file_actions_addinherit_np(&fa, fd);
#endif
    if (g->program) err = posix_spawn(&pid, g->program, &fa, &at, g->argv, environ);
    else err = posix_spawnp(&pid, g->argv[0], &fa, &at, g->argv, environ);
    posix_spawn_file_actions_destroy(&fa);
    posix_spawnattr_destroy(&at);
    if (log >= 0) {
        if (err) dprintf(log, "ember: start %s: %s\n", g->program ? g->program : g->argv[0], strerror(err));
        close(log);
    }
    if (nul >= 0) close(nul);
    return err ? -1 : pid;
}
#else
PF_FN pf_pid pf_spawn_game(const PfGame *g) {
    pid_t pid = fork();
    if (pid != 0) return pid > 0 ? pid : -1;
    if (g->flags & PF_GROUP) setpgid(0, 0);
    if (g->log) {
        int fd = open(g->log, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd >= 0) { dup2(fd, 1); dup2(fd, 2); if (fd > 2) close(fd); }
        for (int i = 0; g->argv[i]; i++) fprintf(stderr, "%s%s", g->argv[i], g->argv[i + 1] ? " " : "\n");
    }
    if (g->in_fd >= 0) dup2(g->in_fd, 0);           /* (dup2 clears close-on-exec) */
    else if (g->flags & PF_NO_INPUT) {
        int nul = open("/dev/null", O_RDONLY);
        if (nul >= 0) { dup2(nul, 0); if (nul > 0) close(nul); }
    }
    if (g->program) execv(g->program, g->argv);
    else execvp(g->argv[0], g->argv);
    fprintf(stderr, "ember: exec %s: %s\n", g->program ? g->program : g->argv[0], strerror(errno));
    _exit(127);
}
#endif

/* the group first (PF_GROUP), else the process alone */
PF_FN int pf_stop(pf_pid pid, int force) {
    if (pid <= 0) return -1;
    int sig = force ? SIGKILL : SIGTERM;
    return kill(-pid, sig) == 0 || kill(pid, sig) == 0 ? 0 : -1;
}

PF_FN int pf_exit_code(int st) { return WIFEXITED(st) ? WEXITSTATUS(st) : -1; }

/* (a process that can't be waited for any more, ECHILD, has ended too) */
PF_FN int pf_done(pf_pid pid, int *code) {
    int st = 0;
    if (pid <= 0) return 0;
    pid_t r = waitpid(pid, &st, WNOHANG);
    if (r == 0 || (r < 0 && errno == EINTR)) return 0;
    if (code) *code = r == pid ? pf_exit_code(st) : -1;
    return 1;
}

PF_FN int pf_wait(pf_pid pid) {
    int st = 0;
    if (pid <= 0 || waitpid(pid, &st, 0) != pid) return -1;
    return pf_exit_code(st);
}

PF_FN int pf_signal(pf_pid pid, enum PfSignal sig) {
    if (pid <= 0) return -1;
    return kill(pid, sig == PF_KILL ? SIGKILL : sig == PF_PAUSE ? SIGSTOP : SIGCONT);
}

/* a process of its own (the child's memory is already a copy of ours) */
PF_FN int pf_detach_call(void (*fn)(void *), const void *arg, size_t size) {
    (void)size;
    pid_t pid = fork();
    if (pid != 0) { if (pid > 0) waitpid(pid, NULL, 0); return pid > 0 ? 0 : -1; }
    if (fork() != 0) _exit(0);      /* the grandchild does it; nobody waits for it */
    setsid();
    pf_child_setup(PF_QUIET | PF_NO_INPUT, 0);
    fn((void *)arg);
    _exit(0);
}

PF_FN int pf_net_init(void) { return 0; }
PF_FN void pf_sock_close(int fd) { if (fd >= 0) close(fd); }
PF_FN int pf_sock_nonblock(int fd) {
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
}

PF_FN long pf_read(int fd, void *buf, size_t n) { return (long)read(fd, buf, n); }
PF_FN void pf_close(int fd) { if (fd >= 0) close(fd); }

PF_FN int pf_exists(const char *path) { struct stat st; return stat(path, &st) == 0; }
PF_FN int pf_mkdir(const char *dir) { return mkdir(dir, 0755); }

PF_FN char *pf_realpath(const char *path, char *out, size_t n) {
    char full[PATH_MAX];
    if (!realpath(path, full)) return NULL;
    if ((size_t)snprintf(out, n, "%s", full) >= n) return NULL;
    return out;
}

PF_FN int pf_disk_space(const char *path, unsigned long long *free_b, unsigned long long *total_b) {
    struct statvfs v;
    if (statvfs(path, &v) != 0 || v.f_blocks == 0) return 0;
    *free_b = (unsigned long long)v.f_bavail * v.f_frsize;
    *total_b = (unsigned long long)v.f_blocks * v.f_frsize;
    return 1;
}

PF_FN int pf_is_program(const char *path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode) && access(path, X_OK) == 0;
}

PF_FN int pf_which(const char *name, char *out, size_t n) {
    if (strchr(name, '/')) { snprintf(out, n, "%s", name); return access(name, X_OK) == 0; }
    const char *path = getenv("PATH");
    if (!path) path = "/usr/bin:/bin";
    for (const char *d = path; ; ) {
        size_t len = strcspn(d, ":");
        if ((size_t)snprintf(out, n, "%.*s/%s", (int)(len ? len : 1), len ? d : ".", name) < n && access(out, X_OK) == 0) return 1;
        if (!d[len]) { if (n) out[0] = 0; return 0; }
        d += len + 1;
    }
}

PF_FN int pf_find_program(const char *name) {
    char p[PATH_MAX];
    return pf_which(name, p, sizeof p);
}

PF_FN void pf_open_url(const char *url) {
#ifdef __APPLE__
    char *argv[] = {"open", (char *)url, NULL};
#else
    char *argv[] = {"xdg-open", (char *)url, NULL};
#endif
    pf_spawn(argv, PF_DETACH | PF_QUIET | PF_NO_INPUT);
}

#ifdef __APPLE__
/* glibc's: "a9" before "a10" (the newest of several emulator versions) */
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

/* CFBundleExecutable from the bundle's Info.plist, read as text: most apps
   ship it as XML. A binary one (it starts "bplist"), or none, falls back to
   Contents/MacOS/<name of the app>, then to the only program in there */
PF_FN int pf_app_program(const char *app, char *out, size_t n) {
    char p[PATH_MAX], exe[256] = "", buf[16384];
    size_t len = strlen(app);
    while (len > 1 && app[len - 1] == '/') len--;
    if (len < 5 || strncasecmp(app + len - 4, ".app", 4)) return 0;
    snprintf(p, sizeof p, "%.*s/Contents/Info.plist", (int)len, app);
    FILE *f = fopen(p, "r");
    if (f) {
        size_t r = fread(buf, 1, sizeof buf - 1, f);
        fclose(f);
        buf[r] = 0;
        char *k = strstr(buf, "<key>CFBundleExecutable</key>");
        char *v = k ? strstr(k, "<string>") : NULL;
        char *e = v ? strstr(v, "</string>") : NULL;
        if (e && e - v - 8 > 0 && e - v - 8 < (long)sizeof exe && !memchr(v + 8, '/', (size_t)(e - v - 8)))
            snprintf(exe, sizeof exe, "%.*s", (int)(e - v - 8), v + 8);
    }
    for (int k = 0; k < 2; k++) {
        if (k == 1) {               /* the app's own name */
            const char *b = app + len;
            while (b > app && b[-1] != '/') b--;
            snprintf(exe, sizeof exe, "%.*s", (int)(app + len - b - 4), b);
        }
        if (!exe[0]) continue;
        if ((size_t)snprintf(out, n, "%.*s/Contents/MacOS/%s", (int)len, app, exe) < n && pf_is_program(out)) return 1;
    }
    snprintf(p, sizeof p, "%.*s/Contents/MacOS", (int)len, app);
    DIR *d = opendir(p);
    struct dirent *de;
    int found = 0;
    while (d && (de = readdir(d))) {
        char c[PATH_MAX + 256];
        if (de->d_name[0] == '.') continue;
        snprintf(c, sizeof c, "%s/%s", p, de->d_name);
        if (!pf_is_program(c)) continue;
        if (found++) break;         /* several: we can't tell which */
        snprintf(out, n, "%s", c);
    }
    if (d) closedir(d);
    return found == 1;
}
#endif
