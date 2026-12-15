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
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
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

PF_FN int pf_net_init(void) { return 0; }
PF_FN void pf_sock_close(int fd) { if (fd >= 0) close(fd); }
PF_FN int pf_sock_nonblock(int fd) {
    fcntl(fd, F_SETFD, FD_CLOEXEC);
    return fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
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
