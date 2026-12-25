/* Running programs and other small system things, the same on Linux and
 * macOS. SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include "proc.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

struct ef_proc { pid_t pid; int in, out; FILE *rd; int pkexec, done, status; };

static int cloexec_pipe(int fd[2]) {
    if (pipe(fd)) return -1;
    fcntl(fd[0], F_SETFD, FD_CLOEXEC);
    fcntl(fd[1], F_SETFD, FD_CLOEXEC);
    return 0;
}

ef_proc *ef_proc_start(char **argv, int pipes, char *err, size_t errn) {
    ef_proc *p = calloc(1, sizeof *p);
    int to[2] = {-1, -1}, from[2] = {-1, -1};
    if (!p || (pipes && (cloexec_pipe(to) || cloexec_pipe(from)))) {
        snprintf(err, errn, "can't start %s: %s", argv[0], strerror(errno));
        goto fail;
    }
    p->in = p->out = -1;
    fflush(NULL);
    p->pid = fork();
    if (p->pid == 0) {
        if (pipes) { dup2(to[0], 0); dup2(from[1], 1); }
        /* SDL's threads block signals, and a program started from one would
         * never notice being asked to stop */
        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, NULL);
        execvp(argv[0], argv);
        _exit(127);
    }
    if (p->pid < 0) { snprintf(err, errn, "fork: %s", strerror(errno)); goto fail; }
    if (pipes) {
        close(to[0]);
        close(from[1]);
        p->in = to[1];
        p->out = from[0];
        p->rd = fdopen(p->out, "r");
    }
    return p;
fail:
    for (int i = 0; i < 2; i++) { if (to[i] >= 0) close(to[i]); if (from[i] >= 0) close(from[i]); }
    free(p);
    return NULL;
}

void ef_proc_set_pkexec(ef_proc *p, int on) { p->pkexec = on; }

int ef_proc_poll(ef_proc *p) {
    if (p->done) return 1;
    pid_t w = waitpid(p->pid, &p->status, WNOHANG);
    if (w == p->pid) p->done = 1;
    return p->done;
}

void ef_proc_kill(ef_proc *p) { if (!p->done) kill(p->pid, SIGTERM); }

int ef_proc_line(ef_proc *p, char *buf, size_t n) {
    if (!p->rd || !fgets(buf, (int)n, p->rd)) return 0;
    buf[strcspn(buf, "\r\n")] = 0;
    return 1;
}

void ef_proc_send(ef_proc *p, const char *s) {
    if (p->in < 0) return;
    void (*old)(int) = signal(SIGPIPE, SIG_IGN);
    if (write(p->in, s, strlen(s)) < 0) {}
    signal(SIGPIPE, old);
}

void ef_proc_close_input(ef_proc *p) {
    if (p->in >= 0) close(p->in);
    p->in = -1;
}

int ef_proc_finish(ef_proc *p, char *err, size_t errn) {
    ef_proc_close_input(p);
    if (p->rd) fclose(p->rd);
    else if (p->out >= 0) close(p->out);
    while (!p->done) {
        if (waitpid(p->pid, &p->status, 0) == p->pid) p->done = 1;
        else if (errno != EINTR) break;
    }
    int st = p->status, rc = -1;
    if (WIFEXITED(st)) {
        rc = WEXITSTATUS(st);
        /* pkexec: 126 = the password dialog was dismissed, 127 = not authorized
         * (or the program is missing) */
        if (p->pkexec && (rc == 126 || rc == 127)) {
            snprintf(err, errn, "admin rights were not granted, so nothing was written");
            rc = -1;
        } else if (rc == 127) {
            snprintf(err, errn, "can't start the program");
            rc = 127;
        }
    } else snprintf(err, errn, "it stopped unexpectedly");
    free(p);
    return rc;
}

int ef_stdin_read(char *buf, size_t n) {
    struct pollfd pf = {0, POLLIN, 0};
    if (poll(&pf, 1, 0) <= 0) return 0;
    ssize_t k = read(0, buf, n - 1);
    if (k <= 0) return -1;
    buf[k] = 0;
    return (int)k;
}

void *ef_alloc_aligned(size_t align, size_t n) {
    void *p;
    return posix_memalign(&p, align, n) ? NULL : p;
}

void ef_free_aligned(void *p) { free(p); }

int ef_mkdir(const char *path) { return mkdir(path, 0755) && errno != EEXIST ? -1 : 0; }

void ef_sleep_ms(int ms) {
    struct timespec t = {ms / 1000, (long)(ms % 1000) * 1000000L};
    while (nanosleep(&t, &t) && errno == EINTR) {}
}

int ef_fullpath(const char *in, char *out, size_t n) {
    char tmp[PATH_MAX];
    if (!realpath(in, tmp)) return -1;
    snprintf(out, n, "%s", tmp);
    return 0;
}

const char *ef_home(void) {
    const char *h = getenv("HOME");
    return h && *h ? h : NULL;
}

int ef_roots(char out[][8], int max) {
    if (max < 1) return 0;
    snprintf(out[0], 8, "/");
    return 1;
}
