/*
 * ember-flash - writes a downloaded EmberOS update over the running system.
 * Statically linked and started from /tmp (RAM) by ember-update, so nothing
 * it needs lives on the partitions it overwrites.
 *
 *   ember-flash BOOT_IMG BOOT_DEV ROOT_IMG ROOT_DEV
 *
 * 1. freezes every other process (SIGSTOP, so init does not respawn anything)
 * 2. syncs and forces all filesystems read-only (sysrq "u")
 * 3. copies both images to their partitions and fsyncs
 * 4. reboots
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/fs.h>
#include <linux/reboot.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <unistd.h>

static void say(const char *fmt, const char *a) {
    char msg[512];
    int n = snprintf(msg, sizeof msg, "<1>ember-flash: ");
    n += snprintf(msg + n, sizeof msg - (size_t)n, fmt, a);
    int k = open("/dev/kmsg", O_WRONLY);
    if (k >= 0) { if (write(k, msg, (size_t)n) < 0) {} close(k); }
    fprintf(stderr, "%s\n", msg + 3);
}

static void wr(const char *path, const char *s) {
    int fd = open(path, O_WRONLY);
    if (fd >= 0) { if (write(fd, s, strlen(s)) < 0) {} close(fd); }
}

static void freeze_others(void) {
    pid_t me = getpid();
    DIR *d = opendir("/proc");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        pid_t p = (pid_t)atoi(e->d_name);
        if (p <= 1 || p == me) continue;
        char path[64], c;
        snprintf(path, sizeof path, "/proc/%d/cmdline", p);
        int fd = open(path, O_RDONLY);
        if (fd < 0) continue;
        ssize_t r = read(fd, &c, 1);       /* kernel threads have an empty cmdline */
        close(fd);
        if (r == 1) kill(p, SIGSTOP);
    }
    closedir(d);
}

static int copy(const char *src, const char *dst) {
    int in = open(src, O_RDONLY);
    if (in < 0) { say("cannot open %s\n", src); return -1; }
    int out = open(dst, O_WRONLY);
    if (out < 0) { say("cannot open %s\n", dst); close(in); return -1; }
    struct stat s;
    unsigned long long devsize = 0;
    fstat(in, &s);
    if (ioctl(out, BLKGETSIZE64, &devsize) == 0 && (unsigned long long)s.st_size > devsize) {
        say("%s is larger than its partition\n", src);
        return -1;
    }
    static char buf[1 << 20];
    ssize_t r;
    while ((r = read(in, buf, sizeof buf)) > 0) {
        char *p = buf;
        while (r > 0) {
            ssize_t w = write(out, p, (size_t)r);
            if (w <= 0) { say("write error on %s\n", dst); return -1; }
            p += w;
            r -= w;
        }
    }
    fsync(out);
    close(out);
    close(in);
    return r < 0 ? -1 : 0;
}

int main(int argc, char **argv) {
    if (argc != 5) { fprintf(stderr, "usage: ember-flash BOOT_IMG BOOT_DEV ROOT_IMG ROOT_DEV\n"); return 2; }
    /* both images must be readable before anything is touched */
    for (int i = 1; i < 5; i++)
        if (access(argv[i], R_OK) != 0) { say("missing %s\n", argv[i]); return 1; }

    signal(SIGHUP, SIG_IGN);
    signal(SIGTERM, SIG_IGN);
    freeze_others();
    sync();
    wr("/proc/sys/kernel/sysrq", "1");
    wr("/proc/sysrq-trigger", "u");         /* remount everything read-only */
    sleep(2);

    say("writing %s\n", argv[2]);
    int bad = copy(argv[1], argv[2]);
    say("writing %s\n", argv[4]);
    bad |= copy(argv[3], argv[4]);
    sync();
    say("%s, rebooting\n", bad ? "FAILED - reflash the card from a PC" : "done");
    sleep(1);
    reboot(LINUX_REBOOT_CMD_RESTART);
    return bad ? 1 : 0;
}
