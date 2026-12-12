/* Linux: disks from /sys/block, mounts from /proc/self/mountinfo, admin
 * rights through polkit (pkexec), with sudo as the fallback.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include "../platform.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/fs.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static int read_line(const char *path, char *out, size_t n) {
    FILE *f = fopen(path, "r");
    if (!f) { if (n) *out = 0; return -1; }
    if (!fgets(out, (int)n, f)) *out = 0;
    fclose(f);
    size_t l = strlen(out);
    while (l && isspace((unsigned char)out[l - 1])) out[--l] = 0;
    char *p = out;
    while (isspace((unsigned char)*p)) p++;
    if (p != out) memmove(out, p, strlen(p) + 1);
    return 0;
}

static uint64_t read_u64(const char *path) {
    char b[64];
    if (read_line(path, b, sizeof b)) return 0;
    return strtoull(b, NULL, 10);
}

static dev_t read_dev(const char *path) {
    char b[32];
    unsigned ma, mi;
    if (read_line(path, b, sizeof b) || sscanf(b, "%u:%u", &ma, &mi) != 2) return 0;
    return makedev(ma, mi);
}

/* the device numbers of a disk and all its partitions */
typedef struct { dev_t d[129]; char name[129][40]; int n; } devset;

static void disk_devs(const char *name, devset *s) {
    char p[PATH_MAX];
    s->n = 0;
    snprintf(p, sizeof p, "/sys/block/%s/dev", name);
    s->d[s->n] = read_dev(p);
    snprintf(s->name[s->n++], sizeof s->name[0], "%s", name);
    snprintf(p, sizeof p, "/sys/block/%s", name);
    DIR *dir = opendir(p);
    if (!dir) return;
    struct dirent *e;
    size_t nl = strlen(name);
    while ((e = readdir(dir)) && s->n < 129) {
        if (strncmp(e->d_name, name, nl)) continue;
        char q[PATH_MAX];
        snprintf(q, sizeof q, "/sys/block/%s/%s/dev", name, e->d_name);
        dev_t d = read_dev(q);
        if (!d) continue;
        s->d[s->n] = d;
        snprintf(s->name[s->n++], sizeof s->name[0], "%s", e->d_name);
    }
    closedir(dir);
}

static int devset_has(const devset *s, dev_t d) {
    for (int i = 0; i < s->n; i++) if (s->d[i] == d) return i;
    return -1;
}

/* mountinfo escapes spaces and the like as \040 */
static void unescape(char *s) {
    char *o = s;
    for (; *s; s++) {
        if (s[0] == '\\' && s[1] >= '0' && s[1] <= '7' && s[2] && s[3]) {
            *o++ = (char)((s[1] - '0') * 64 + (s[2] - '0') * 8 + (s[3] - '0'));
            s += 3;
        } else *o++ = *s;
    }
    *o = 0;
}

static int is_system_mount(const char *mp) {
    static const char *exact[] = {"/", "/boot", "/boot/efi", "/efi", "/usr", "/var", "/home",
                                  "/opt", "/srv", "/nix", "/etc", "/root", "/gnu", NULL};
    static const char *prefix[] = {"/cdrom", "/run/live", "/run/initramfs", "/run/archiso",
                                   "/lib/live", "/run/rootfsbase", "/sysroot", "/boot/", "/usr/", "/var/", NULL};
    for (int i = 0; exact[i]; i++) if (!strcmp(mp, exact[i])) return 1;
    for (int i = 0; prefix[i]; i++) if (!strncmp(mp, prefix[i], strlen(prefix[i]))) return 1;
    return 0;
}

/* the partition a mountinfo line is about: by its major:minor, or (btrfs and
 * others report a made-up one) by the device file it was mounted from */
static int mount_matches(const devset *s, dev_t md, const char *src) {
    int i = devset_has(s, md);
    if (i >= 0) return i;
    struct stat st;
    if (src[0] == '/' && stat(src, &st) == 0 && S_ISBLK(st.st_mode)) return devset_has(s, st.st_rdev);
    return -1;
}

typedef void (*mount_cb)(const char *mountpoint, const char *part, void *ud);

/* calls cb for every mount on the disk; returns how many */
static int each_mount(const devset *s, mount_cb cb, void *ud) {
    FILE *f = fopen("/proc/self/mountinfo", "r");
    if (!f) return 0;
    char line[4096];
    int n = 0;
    while (fgets(line, sizeof line, f)) {
        unsigned ma, mi;
        char mp[PATH_MAX], src[PATH_MAX];
        if (sscanf(line, "%*s %*s %u:%u %*s %4095s", &ma, &mi, mp) != 3) continue;
        char *dash = strstr(line, " - ");
        if (!dash || sscanf(dash + 3, "%*s %4095s", src) != 1) continue;
        unescape(mp);
        unescape(src);
        int i = mount_matches(s, makedev(ma, mi), src);
        if (i < 0) continue;
        n++;
        if (cb) cb(mp, s->name[i], ud);
    }
    fclose(f);
    return n;
}

typedef struct { ef_drive *d; int system; } describe_ud;

static void describe_mount(const char *mp, const char *part, void *ud) {
    describe_ud *u = ud;
    if (is_system_mount(mp)) u->system = 1;
    size_t l = strlen(u->d->mounts);
    snprintf(u->d->mounts + l, sizeof u->d->mounts - l, "%s%s on %s", l ? ", " : "", part, mp);
}

static int used_as_swap(const devset *s) {
    FILE *f = fopen("/proc/swaps", "r");
    if (!f) return 0;
    char line[1024], src[PATH_MAX];
    int hit = 0;
    if (fgets(line, sizeof line, f))
        while (!hit && fgets(line, sizeof line, f)) {
            struct stat st;
            if (sscanf(line, "%4095s", src) == 1 && stat(src, &st) == 0 && S_ISBLK(st.st_mode) &&
                devset_has(s, st.st_rdev) >= 0)
                hit = 1;
        }
    fclose(f);
    return hit;
}

/* something (LVM, LUKS, RAID) is built on top of the disk or a partition */
static int has_holders(const devset *s, const char *disk) {
    for (int i = 0; i < s->n; i++) {
        char p[PATH_MAX];
        if (i == 0) snprintf(p, sizeof p, "/sys/block/%s/holders", disk);
        else snprintf(p, sizeof p, "/sys/block/%s/%s/holders", disk, s->name[i]);
        DIR *d = opendir(p);
        if (!d) continue;
        struct dirent *e;
        int any = 0;
        while ((e = readdir(d))) if (e->d_name[0] != '.') any = 1;
        closedir(d);
        if (any) return 1;
    }
    return 0;
}

static int skip_name(const char *n, unsigned flags) {
    static const char *never[] = {"ram", "zram", "dm-", "md", "sr", "nbd", "fd", "mtdblock",
                                  "nvme", "pmem", "rbd", "vd", "xvd", "ubiblock", NULL};
    if (!strncmp(n, "loop", 4)) return !(flags & EF_ALLOW_LOOP);
    for (int i = 0; never[i]; i++) if (!strncmp(n, never[i], strlen(never[i]))) return 1;
    if (!strncmp(n, "mmcblk", 6) && (strstr(n, "boot") || strstr(n, "rpmb"))) return 1;
    return 0;
}

static void fill_drive(const char *name, ef_drive *d) {
    char p[PATH_MAX], real[PATH_MAX], v[128] = "", m[128] = "";
    memset(d, 0, sizeof *d);
    snprintf(d->name, sizeof d->name, "%s", name);
    snprintf(d->path, sizeof d->path, "/dev/%s", name);
    snprintf(p, sizeof p, "/sys/block/%s/size", name);
    d->size = read_u64(p) * 512;
    snprintf(p, sizeof p, "/sys/block/%s/ro", name);
    d->readonly = read_u64(p) != 0;
    snprintf(p, sizeof p, "/sys/block/%s/removable", name);
    int removable = read_u64(p) != 0;
    snprintf(p, sizeof p, "/sys/block/%s", name);
    if (!realpath(p, real)) *real = 0;

    if (!strncmp(name, "loop", 4)) {
        snprintf(d->bus, sizeof d->bus, "loop");
        snprintf(p, sizeof p, "/sys/block/%s/loop/backing_file", name);
        read_line(p, d->model, sizeof d->model);
        if (!*d->model) snprintf(d->refused, sizeof d->refused, "loop device with nothing attached");
    } else if (!strncmp(name, "mmcblk", 6)) {
        snprintf(p, sizeof p, "/sys/block/%s/device/type", name);
        read_line(p, v, sizeof v);
        snprintf(p, sizeof p, "/sys/block/%s/device/name", name);
        read_line(p, m, sizeof m);
        if (!strcmp(v, "SD")) {
            snprintf(d->bus, sizeof d->bus, "sd");
            snprintf(d->model, sizeof d->model, "SD card %s", m);
            } else {
            snprintf(d->bus, sizeof d->bus, "%s", *v ? v : "mmc");
            snprintf(d->model, sizeof d->model, "%s", m);
            snprintf(d->refused, sizeof d->refused, "built-in %s storage, not a card", *v ? v : "eMMC");
        }
    } else {
        snprintf(p, sizeof p, "/sys/block/%s/device/vendor", name);
        read_line(p, v, sizeof v);
        snprintf(p, sizeof p, "/sys/block/%s/device/model", name);
        read_line(p, m, sizeof m);
        snprintf(d->model, sizeof d->model, "%s%s%s", v, *v && *m ? " " : "", m);
        int usb = strstr(real, "/usb") != NULL;
        snprintf(d->bus, sizeof d->bus, "%s", usb ? "usb" : removable ? "removable" : "internal");
        if (!usb && !removable) snprintf(d->refused, sizeof d->refused, "internal disk");
    }

    devset s;
    disk_devs(name, &s);
    describe_ud u = {d, 0};
    each_mount(&s, describe_mount, &u);
    if (*d->refused) return;
    if (u.system) snprintf(d->refused, sizeof d->refused, "this computer is running from it (%s)", d->mounts);
    else if (used_as_swap(&s)) snprintf(d->refused, sizeof d->refused, "in use as swap");
    else if (has_holders(&s, name)) snprintf(d->refused, sizeof d->refused, "in use by LVM, encryption or RAID");
    else if (d->size == 0) snprintf(d->refused, sizeof d->refused, "no card in the reader");
    else if (d->readonly) snprintf(d->refused, sizeof d->refused, "read-only (check the card's lock switch)");
}

static void refuse_skipped(ef_drive *d) {
    snprintf(d->refused, sizeof d->refused, "%s", !strncmp(d->name, "loop", 4)
             ? "loop device (add --allow-loop to test with one)" : "not a removable drive");
}

static int by_name(const void *a, const void *b) {
    return strcmp(((const ef_drive *)a)->name, ((const ef_drive *)b)->name);
}

int ef_list_drives(ef_drive *out, int max, unsigned flags) {
    DIR *dir = opendir("/sys/block");
    if (!dir) return 0;
    struct dirent *e;
    int n = 0;
    while ((e = readdir(dir)) && n < max) {
        if (e->d_name[0] == '.') continue;
        int skip = skip_name(e->d_name, flags);
        if (skip && (!(flags & EF_LIST_ALL) || !strncmp(e->d_name, "ram", 3) || !strncmp(e->d_name, "zram", 4)))
            continue;
        fill_drive(e->d_name, &out[n]);
        if (skip && !*out[n].refused) refuse_skipped(&out[n]);
        /* unattached loop devices are noise */
        if (!strcmp(out[n].bus, "loop") && !*out[n].model) continue;
        n++;
    }
    closedir(dir);
    qsort(out, (size_t)n, sizeof *out, by_name);
    return n;
}

int ef_find_drive(const char *path, ef_drive *d, unsigned flags) {
    char real[PATH_MAX];
    const char *name = path;
    /* /dev/disk/by-id/... and the like are links to the real node */
    if (path[0] == '/' && realpath(path, real)) name = real;
    if (!strncmp(name, "/dev/", 5)) name += 5;
    if (!*name || strchr(name, '/')) return -1;
    char p[PATH_MAX];
    snprintf(p, sizeof p, "/sys/block/%s", name);
    if (access(p, F_OK)) return -1;
    if (skip_name(name, flags)) {
        fill_drive(name, d);
        if (!*d->refused) refuse_skipped(d);
        return 0;
    }
    fill_drive(name, d);
    return 0;
}

typedef struct { char mp[64][PATH_MAX]; int n; } mplist;

static void collect(const char *mp, const char *part, void *ud) {
    (void)part;
    mplist *l = ud;
    if (l->n < 64) snprintf(l->mp[l->n++], PATH_MAX, "%s", mp);
}

int ef_unmount_drive(const ef_drive *d, char *err, size_t errn) {
    devset s;
    disk_devs(d->name, &s);
    if (!each_mount(&s, NULL, NULL)) return 0;
    if (geteuid() != 0) {
        /* as the user, the desktop's own way: udisks */
        for (int i = 0; i < s.n; i++) {
            char dev[64];
            snprintf(dev, sizeof dev, "/dev/%s", s.name[i]);
            pid_t pid = fork();
            if (pid == 0) {
                int nul = open("/dev/null", O_WRONLY);
                if (nul >= 0) { dup2(nul, 1); dup2(nul, 2); }
                execlp("udisksctl", "udisksctl", "unmount", "--no-user-interaction", "-b", dev, (char *)NULL);
                _exit(127);
            }
            if (pid > 0) waitpid(pid, NULL, 0);
        }
    } else {
        /* newest mount first, so nested ones come off before their parent */
        static mplist l;
        l.n = 0;
        each_mount(&s, collect, &l);
        for (int i = l.n - 1; i >= 0; i--)
            if (umount2(l.mp[i], 0) && errno != EINVAL && errno != ENOENT) {
                snprintf(err, errn, "can't unmount %s: %s%s", l.mp[i], strerror(errno),
                         errno == EBUSY ? " (close any window or program using the card)" : "");
                return -1;
            }
    }
    if (each_mount(&s, NULL, NULL)) {
        mplist *l = calloc(1, sizeof *l);
        if (l) { each_mount(&s, collect, l); snprintf(err, errn, "%s is still mounted on %s", d->path, l->mp[0]); free(l); }
        return -1;
    }
    return 0;
}

int ef_open_drive_write(const ef_drive *d, char *err, size_t errn) {
    /* O_EXCL on a block device: fails if anything (a mount, LVM...) has it */
    int fd = open(d->path, O_WRONLY | O_EXCL | O_CLOEXEC);
    if (fd < 0) {
        snprintf(err, errn, "can't open %s for writing: %s%s", d->path, strerror(errno),
                 errno == EBUSY ? " (something is still using it)" :
                 errno == EACCES || errno == EPERM ? " (needs admin rights)" :
                 errno == EROFS ? " (check the card's lock switch)" : "");
        return -1;
    }
    struct stat st;
    if (fstat(fd, &st) || !S_ISBLK(st.st_mode)) {
        snprintf(err, errn, "%s is not a disk", d->path);
        close(fd);
        return -1;
    }
    return fd;
}

int ef_open_drive_read(const ef_drive *d, int *direct, char *err, size_t errn) {
    int fd = open(d->path, O_RDONLY | O_DIRECT | O_CLOEXEC);
    *direct = fd >= 0;
    if (fd < 0) fd = open(d->path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) snprintf(err, errn, "can't read %s back: %s", d->path, strerror(errno));
    else ef_drop_cache(fd);
    return fd;
}

void ef_drop_cache(int fd) {
    if (ioctl(fd, BLKFLSBUF, 0)) {}
    posix_fadvise(fd, 0, 0, POSIX_FADV_DONTNEED);
}

int ef_finish_drive(int fd, char *err, size_t errn) {
    if (fsync(fd)) { snprintf(err, errn, "writing to the card failed: %s", strerror(errno)); return -1; }
    ef_drop_cache(fd);
    return 0;
}

int ef_reread_partitions(const char *path) {
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return -1;
    int r = 0;
    for (int i = 0; i < 5; i++) {
        r = ioctl(fd, BLKRRPART, 0);
        if (r == 0 || errno != EBUSY) break;
        usleep(200000);
    }
    close(fd);
    return r;
}

long ef_dev_write(int fd, const void *buf, size_t n) {
    const char *p = buf;
    size_t done = 0;
    while (done < n) {
        ssize_t k = write(fd, p + done, n - done);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) return -1;
        if (k == 0) { errno = ENOSPC; return -1; }
        done += (size_t)k;
    }
    return (long)done;
}

long ef_dev_read(int fd, void *buf, size_t n, uint64_t offset) {
    size_t done = 0;
    while (done < n) {
        ssize_t k = pread(fd, (char *)buf + done, n - done, (off_t)(offset + done));
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) return done ? (long)done : -1;
        if (k == 0) break;
        done += (size_t)k;
    }
    return (long)done;
}

void ef_dev_close(int fd) { close(fd); }

int ef_is_admin(void) { return geteuid() == 0; }

int ef_self_path(char *out, size_t n) {
    ssize_t k = readlink("/proc/self/exe", out, n - 1);
    if (k <= 0) return -1;
    out[k] = 0;
    return 0;
}

static int in_path(const char *prog) {
    const char *path = getenv("PATH");
    if (!path) path = "/usr/bin:/bin";
    char *dup = strdup(path), *save = NULL;
    int hit = 0;
    for (char *dir = strtok_r(dup, ":", &save); dir && !hit; dir = strtok_r(NULL, ":", &save)) {
        char p[PATH_MAX];
        snprintf(p, sizeof p, "%s/%s", dir, prog);
        hit = access(p, X_OK) == 0;
    }
    free(dup);
    return hit;
}

int ef_run_as_admin(char **argv, char *err, size_t errn) {
    /* pkexec (polkit) asks with the desktop's own password dialog, or in the
     * terminal; sudo when polkit isn't installed */
    const char *how = in_path("pkexec") ? "pkexec" : in_path("sudo") ? "sudo" : NULL;
    if (!how) {
        snprintf(err, errn, "writing a card needs admin rights: install polkit (pkexec) or run this as root");
        return -1;
    }
    int argc = 0;
    while (argv[argc]) argc++;
    char **av = calloc((size_t)argc + 3, sizeof *av);
    if (!av) { snprintf(err, errn, "out of memory"); return -1; }
    int k = 0;
    av[k++] = (char *)how;
    if (!strcmp(how, "sudo")) av[k++] = "--";
    for (int i = 0; i < argc; i++) av[k++] = argv[i];
    av[k] = NULL;
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) { execvp(how, av); _exit(127); }
    free(av);
    if (pid < 0) { snprintf(err, errn, "fork: %s", strerror(errno)); return -1; }
    int st;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    if (WIFEXITED(st)) {
        int c = WEXITSTATUS(st);
        /* pkexec: 126 = the password dialog was dismissed, 127 = not authorized */
        if (!strcmp(how, "pkexec") && (c == 126 || c == 127)) {
            snprintf(err, errn, "admin rights were not granted, nothing was written");
            return -1;
        }
        return c;
    }
    snprintf(err, errn, "the writer stopped unexpectedly");
    return -1;
}

struct ef_proc { pid_t pid; int in, out; FILE *rd; int pkexec; };

ef_proc *ef_admin_start(char **argv, char *err, size_t errn) {
    int admin = ef_is_admin();
    if (!admin && !in_path("pkexec")) {
        snprintf(err, errn, "writing a card needs admin rights, and asking for them needs polkit (pkexec): "
                 "install polkit, or start this app as root");
        return NULL;
    }
    int argc = 0;
    while (argv[argc]) argc++;
    char **av = calloc((size_t)argc + 2, sizeof *av);
    ef_proc *p = calloc(1, sizeof *p);
    int to[2] = {-1, -1}, from[2] = {-1, -1};
    if (!av || !p || pipe2(to, O_CLOEXEC) || pipe2(from, O_CLOEXEC)) {
        snprintf(err, errn, "can't start the writer: %s", strerror(errno));
        goto fail;
    }
    int k = 0;
    if (!admin) av[k++] = "pkexec";
    for (int i = 0; i < argc; i++) av[k++] = argv[i];
    av[k] = NULL;
    fflush(NULL);
    p->pid = fork();
    if (p->pid == 0) {
        dup2(to[0], 0);
        dup2(from[1], 1);
        execvp(av[0], av);
        _exit(127);
    }
    if (p->pid < 0) { snprintf(err, errn, "fork: %s", strerror(errno)); goto fail; }
    close(to[0]);
    close(from[1]);
    p->in = to[1];
    p->out = from[0];
    p->rd = fdopen(p->out, "r");
    p->pkexec = !admin;
    free(av);
    return p;
fail:
    for (int i = 0; i < 2; i++) { if (to[i] >= 0) close(to[i]); if (from[i] >= 0) close(from[i]); }
    free(av);
    free(p);
    return NULL;
}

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
    int st, rc = -1;
    while (waitpid(p->pid, &st, 0) < 0 && errno == EINTR) {}
    if (WIFEXITED(st)) {
        rc = WEXITSTATUS(st);
        /* pkexec: 126 = the password dialog was dismissed, 127 = not authorized
         * (or the writer program is missing) */
        if (p->pkexec && (rc == 126 || rc == 127)) {
            snprintf(err, errn, "admin rights were not granted, so nothing was written");
            rc = -1;
        } else if (rc == 127) {
            snprintf(err, errn, "can't start the writer (ember-flasher)");
            rc = -1;
        }
    } else snprintf(err, errn, "the writer stopped unexpectedly");
    free(p);
    return rc;
}

int ef_cache_dir(char *out, size_t n) {
    const char *x = getenv("XDG_CACHE_HOME"), *h = getenv("HOME");
    if (x && *x) snprintf(out, n, "%s/ember-flasher", x);
    else if (h && *h) snprintf(out, n, "%s/.cache/ember-flasher", h);
    else return -1;
    char tmp[PATH_MAX];
    snprintf(tmp, sizeof tmp, "%s", out);
    for (char *p = tmp + 1; *p; p++)
        if (*p == '/') { *p = 0; mkdir(tmp, 0755); *p = '/'; }
    if (mkdir(tmp, 0755) && errno != EEXIST) return -1;
    return 0;
}
