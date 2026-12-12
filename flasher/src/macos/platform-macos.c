/* macOS: disks come from Disk Arbitration (what Disk Utility shows). Only
 * USB drives and SD cards are offered. The writer runs as you: macOS's own
 * authopen asks for an administrator password and hands over the raw disk
 * (/dev/rdiskN), the way Apple means programs to do it.
 * Shared Unix parts (running programs...) are in posix/proc-posix.c.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#include "../platform.h"
#include "../posix/proc.h"
#include <CoreFoundation/CoreFoundation.h>
#include <DiskArbitration/DiskArbitration.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/storage/IOMedia.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/disk.h>
#include <sys/ioctl.h>
#include <sys/mount.h>
#include <sys/param.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <unistd.h>

#define MAXDISKS 64

/* "disk4s2" -> 4; -1 when it isn't /dev/diskN... */
static int disk_num(const char *name) {
    if (!strncmp(name, "/dev/", 5)) name += 5;
    if (*name == 'r') name++;
    if (strncmp(name, "disk", 4) || !isdigit((unsigned char)name[4])) return -1;
    return atoi(name + 4);
}

static int whole_name(const char *name) {   /* diskN, not diskNsM */
    if (!strncmp(name, "/dev/", 5)) name += 5;
    if (strncmp(name, "disk", 4) || !name[4]) return 0;
    for (const char *p = name + 4; *p; p++) if (!isdigit((unsigned char)*p)) return 0;
    return 1;
}

static void cfstr(CFDictionaryRef d, CFStringRef key, char *out, size_t n) {
    *out = 0;
    CFTypeRef v = d ? CFDictionaryGetValue(d, key) : NULL;
    if (v && CFGetTypeID(v) == CFStringGetTypeID()) CFStringGetCString(v, out, (CFIndex)n, kCFStringEncodingUTF8);
}

static int cfbool(CFDictionaryRef d, CFStringRef key) {
    CFTypeRef v = d ? CFDictionaryGetValue(d, key) : NULL;
    return v && CFGetTypeID(v) == CFBooleanGetTypeID() && CFBooleanGetValue(v);
}

static uint64_t cfnum(CFDictionaryRef d, CFStringRef key) {
    CFTypeRef v = d ? CFDictionaryGetValue(d, key) : NULL;
    long long x = 0;
    if (v && CFGetTypeID(v) == CFNumberGetTypeID()) CFNumberGetValue(v, kCFNumberLongLongType, &x);
    return (uint64_t)x;
}

/* every whole disk a BSD device sits on, walking up the I/O registry: an
 * APFS volume (disk3s1) is on its container (disk3), which is on a
 * partition of the physical disk (disk2s2 -> disk2) */
static void ancestors(DASessionRef s, const char *bsd, int *disks, int *n, int max) {
    DADiskRef dk = DADiskCreateFromBSDName(kCFAllocatorDefault, s, bsd);
    if (!dk) return;
    io_service_t m = DADiskCopyIOMedia(dk);
    CFRelease(dk);
    io_registry_entry_t e = m;
    while (e) {
        if (IOObjectConformsTo(e, kIOMediaClass)) {
            CFTypeRef name = IORegistryEntryCreateCFProperty(e, CFSTR(kIOBSDNameKey), kCFAllocatorDefault, 0);
            if (name && CFGetTypeID(name) == CFStringGetTypeID()) {
                char b[64];
                if (CFStringGetCString(name, b, sizeof b, kCFStringEncodingUTF8)) {
                    int k = disk_num(b), seen = 0;
                    for (int i = 0; i < *n; i++) seen |= disks[i] == k;
                    if (k >= 0 && !seen && *n < max) disks[(*n)++] = k;
                }
            }
            if (name) CFRelease(name);
        }
        io_registry_entry_t parent = 0;
        if (IORegistryEntryGetParentEntry(e, kIOServicePlane, &parent) != KERN_SUCCESS) parent = 0;
        if (e != m) IOObjectRelease(e);
        e = parent;
    }
    if (m) IOObjectRelease(m);
}

typedef struct { char from[MNAMELEN], on[MNAMELEN]; int disks[8], ndisks; } mountinfo;

static int list_mounts(DASessionRef s, mountinfo *out, int max) {
    struct statfs *mt;
    int k = getmntinfo(&mt, MNT_NOWAIT), n = 0;
    for (int i = 0; i < k && n < max; i++) {
        if (strncmp(mt[i].f_mntfromname, "/dev/disk", 9)) continue;
        mountinfo *m = &out[n];
        snprintf(m->from, sizeof m->from, "%s", mt[i].f_mntfromname + 5);
        snprintf(m->on, sizeof m->on, "%s", mt[i].f_mntonname);
        m->ndisks = 0;
        ancestors(s, m->from, m->disks, &m->ndisks, 8);
        n++;
    }
    return n;
}

static int is_system_mount(const char *on) {
    return !strcmp(on, "/") || !strncmp(on, "/System/Volumes", 15) || !strcmp(on, "/private/var/vm");
}

static int fill_drive(DASessionRef s, int num, ef_drive *d, unsigned flags, const mountinfo *mt, int nmt) {
    memset(d, 0, sizeof *d);
    snprintf(d->name, sizeof d->name, "disk%d", num);
    snprintf(d->path, sizeof d->path, "/dev/disk%d", num);
    DADiskRef dk = DADiskCreateFromBSDName(kCFAllocatorDefault, s, d->name);
    if (!dk) return -1;
    CFDictionaryRef desc = DADiskCopyDescription(dk);
    CFRelease(dk);
    if (!desc) return -1;
    char proto[64], vendor[64], model[96], mpath[512];
    cfstr(desc, kDADiskDescriptionDeviceProtocolKey, proto, sizeof proto);
    cfstr(desc, kDADiskDescriptionDeviceVendorKey, vendor, sizeof vendor);
    cfstr(desc, kDADiskDescriptionDeviceModelKey, model, sizeof model);
    cfstr(desc, kDADiskDescriptionMediaPathKey, mpath, sizeof mpath);
    int internal = cfbool(desc, kDADiskDescriptionDeviceInternalKey);
    int writable = cfbool(desc, kDADiskDescriptionMediaWritableKey);
    d->size = cfnum(desc, kDADiskDescriptionMediaSizeKey);
    CFRelease(desc);
    for (char *p = vendor + strlen(vendor); p > vendor && p[-1] == ' '; ) *--p = 0;
    for (char *p = model + strlen(model); p > model && p[-1] == ' '; ) *--p = 0;
    snprintf(d->model, sizeof d->model, "%s%s%s", vendor, *vendor && *model ? " " : "", model);
    d->readonly = d->size && !writable;

    int usb = !strcmp(proto, "USB"), sd = !strcmp(proto, "Secure Digital"), image = !strcmp(proto, "Disk Image");
    snprintf(d->bus, sizeof d->bus, "%s", usb ? "usb" : sd ? "sd" : image ? "image" : internal ? "internal" : "external");

    int system = 0;
    for (int i = 0; i < nmt; i++)
        for (int k = 0; k < mt[i].ndisks; k++)
            if (mt[i].disks[k] == num) {
                if (is_system_mount(mt[i].on)) system = 1;
                else {
                    size_t l = strlen(d->mounts);
                    snprintf(d->mounts + l, sizeof d->mounts - l, "%s%s", l ? " " : "", mt[i].on);
                }
            }

    if (system) snprintf(d->refused, sizeof d->refused, "this Mac is running from it");
    else if (strstr(mpath, "AppleAPFSContainer"))
        snprintf(d->refused, sizeof d->refused, "an APFS container, not a physical disk");
    else if (image && !(flags & EF_ALLOW_LOOP))
        snprintf(d->refused, sizeof d->refused, "disk image (add --allow-loop to test with one)");
    else if (!usb && !sd && !image)
        snprintf(d->refused, sizeof d->refused, internal ? "internal disk" : "not a USB drive or SD card");
    else if (d->size == 0) snprintf(d->refused, sizeof d->refused, "no card in the reader");
    else if (d->readonly) snprintf(d->refused, sizeof d->refused, "read-only (check the card's lock switch)");
    return 0;
}

int ef_list_drives(ef_drive *out, int max, unsigned flags) {
    DASessionRef s = DASessionCreate(kCFAllocatorDefault);
    if (!s) return 0;
    static mountinfo mt[128];
    int nmt = list_mounts(s, mt, 128), nums[MAXDISKS], k = 0, n = 0;
    DIR *dir = opendir("/dev");
    struct dirent *e;
    while (dir && (e = readdir(dir)) && k < MAXDISKS)
        if (whole_name(e->d_name)) nums[k++] = disk_num(e->d_name);
    if (dir) closedir(dir);
    for (int i = 1; i < k; i++)   /* in order: disk0, disk1... */
        for (int j = i; j > 0 && nums[j - 1] > nums[j]; j--) { int t = nums[j]; nums[j] = nums[j - 1]; nums[j - 1] = t; }
    for (int i = 0; i < k && n < max; i++)
        if (!fill_drive(s, nums[i], &out[n], flags, mt, nmt)) n++;
    CFRelease(s);
    return n;
}

int ef_find_drive(const char *path, ef_drive *d, unsigned flags) {
    int num = disk_num(path);
    const char *p = path;
    if (!strncmp(p, "/dev/", 5)) p += 5;
    if (*p == 'r') p++;
    if (num < 0 || !whole_name(p)) return -1;
    DASessionRef s = DASessionCreate(kCFAllocatorDefault);
    if (!s) return -1;
    static mountinfo mt[128];
    int nmt = list_mounts(s, mt, 128);
    int r = fill_drive(s, num, d, flags, mt, nmt);
    CFRelease(s);
    return r;
}

static int run(char **argv, char *err, size_t errn) {
    ef_proc *p = ef_proc_start(argv, 0, err, errn);
    if (!p) return -1;
    return ef_proc_finish(p, err, errn);
}

int ef_unmount_drive(const ef_drive *d, char *err, size_t errn) {
    char *av[] = {"/usr/sbin/diskutil", "quiet", "unmountDisk", "force", (char *)d->path, NULL};
    if (!*d->mounts) return 0;
    if (run(av, err, errn) != 0) {
        snprintf(err, errn, "%s couldn't be unmounted: close any windows or programs using it (%s)", d->path, d->mounts);
        return -1;
    }
    return 0;
}

/* The raw disk, opened by authopen (which asks for an administrator's
 * password) and passed back to us over a socket. Kept open for reading
 * the card back afterwards, so the password is asked once. */
static int rw_fd = -1;
static char rw_path[64];

static int authopen(const char *raw, int mode, char *err, size_t errn) {
    if (geteuid() == 0) {
        int fd = open(raw, mode);
        if (fd < 0) snprintf(err, errn, "can't open %s: %s", raw, strerror(errno));
        return fd;
    }
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_STREAM, 0, sv)) { snprintf(err, errn, "socketpair: %s", strerror(errno)); return -1; }
    char flags[16];
    snprintf(flags, sizeof flags, "%d", mode);
    pid_t pid = fork();
    if (pid == 0) {
        close(sv[0]);
        dup2(sv[1], 1);
        execl("/usr/libexec/authopen", "authopen", "-stdoutpipe", "-o", flags, raw, (char *)NULL);
        _exit(127);
    }
    close(sv[1]);
    int fd = -1;
    char data[64];
    union { struct cmsghdr h; char buf[CMSG_SPACE(sizeof(int))]; } ctl;
    struct iovec io = {data, sizeof data};
    struct msghdr msg;
    memset(&msg, 0, sizeof msg);
    msg.msg_iov = &io;
    msg.msg_iovlen = 1;
    msg.msg_control = ctl.buf;
    msg.msg_controllen = sizeof ctl.buf;
    ssize_t k;
    while ((k = recvmsg(sv[0], &msg, 0)) < 0 && errno == EINTR) {}
    if (k > 0)
        for (struct cmsghdr *c = CMSG_FIRSTHDR(&msg); c; c = CMSG_NXTHDR(&msg, c))
            if (c->cmsg_level == SOL_SOCKET && c->cmsg_type == SCM_RIGHTS) memcpy(&fd, CMSG_DATA(c), sizeof fd);
    close(sv[0]);
    int st = 0;
    while (pid > 0 && waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    if (fd < 0)
        snprintf(err, errn, "%s", pid > 0 && WIFEXITED(st) && WEXITSTATUS(st) != 127
                 ? "the administrator password wasn't given, so nothing was written"
                 : "can't ask for the administrator password (authopen is missing)");
    return fd;
}

int ef_open_drive_write(const ef_drive *d, char *err, size_t errn) {
    char raw[80];
    snprintf(raw, sizeof raw, "/dev/r%s", d->name);
    if (rw_fd >= 0) { close(rw_fd); rw_fd = -1; }
    int fd = authopen(raw, O_RDWR, err, errn);
    if (fd < 0) return -1;
    rw_fd = dup(fd);
    snprintf(rw_path, sizeof rw_path, "%s", d->path);
    return fd;
}

int ef_open_drive_read(const ef_drive *d, int *direct, char *err, size_t errn) {
    int fd;
    if (rw_fd >= 0 && !strcmp(rw_path, d->path)) fd = dup(rw_fd);
    else {
        char raw[80];
        snprintf(raw, sizeof raw, "/dev/r%s", d->name);
        fd = authopen(raw, O_RDONLY, err, errn);
    }
    if (fd < 0) return -1;
    *direct = 1;   /* the raw disk reads whole blocks only */
    ef_drop_cache(fd);
    return fd;
}

void ef_drop_cache(int fd) { fcntl(fd, F_NOCACHE, 1); }

int ef_finish_drive(int fd, char *err, size_t errn) {
    if (fsync(fd) && errno != ENOTSUP && errno != EINVAL) {
        snprintf(err, errn, "writing to the card failed: %s", strerror(errno));
        return -1;
    }
    ioctl(fd, DKIOCSYNCHRONIZECACHE);
    return 0;
}

int ef_reread_partitions(const char *path) {
    if (rw_fd >= 0) { close(rw_fd); rw_fd = -1; }
    /* macOS mounts what it can of the new card; eject it so it can be
     * taken out without a warning */
    char err[128];
    char *av[] = {"/usr/sbin/diskutil", "quiet", "eject", (char *)path, NULL};
    return run(av, err, sizeof err) == 0 ? 0 : -1;
}

#define BLOCK 4096u   /* a multiple of every block size */

long ef_dev_write(int fd, const void *buf, size_t n) {
    size_t whole = n / BLOCK * BLOCK, done = 0;
    while (done < whole) {
        ssize_t k = write(fd, (const char *)buf + done, whole - done);
        if (k < 0 && errno == EINTR) continue;
        if (k < 0) return -1;
        if (k == 0) { errno = ENOSPC; return -1; }
        done += (size_t)k;
    }
    if (whole < n) {   /* the last part: padded with zeros to a whole block */
        unsigned char *pad = NULL;
        if (posix_memalign((void **)&pad, BLOCK, BLOCK)) { errno = ENOMEM; return -1; }
        memset(pad, 0, BLOCK);
        memcpy(pad, (const char *)buf + whole, n - whole);
        ssize_t k = write(fd, pad, BLOCK);
        free(pad);
        if (k != (ssize_t)BLOCK) { if (k >= 0) errno = ENOSPC; return -1; }
    }
    return (long)n;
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
int ef_write_needs_admin(void) { return 0; }

/* the writer needs no admin rights here: authopen asks when it opens the disk */
ef_proc *ef_admin_start(char **argv, char *err, size_t errn) { return ef_proc_start(argv, 1, err, errn); }

int ef_run_as_admin(char **argv, char *err, size_t errn) {
    ef_proc *p = ef_proc_start(argv, 0, err, errn);
    if (!p) return -1;
    return ef_proc_finish(p, err, errn);
}

int ef_self_path(char *out, size_t n) {
    char buf[PATH_MAX], real[PATH_MAX];
    uint32_t size = sizeof buf;
    if (_NSGetExecutablePath(buf, &size) || !realpath(buf, real)) return -1;
    snprintf(out, n, "%s", real);
    return 0;
}

int ef_cache_dir(char *out, size_t n) {
    const char *h = getenv("HOME");
    if (!h || !*h) return -1;
    char lib[PATH_MAX];
    snprintf(lib, sizeof lib, "%s/Library/Caches", h);
    ef_mkdir(lib);
    snprintf(out, n, "%s/ember-flasher", lib);
    return ef_mkdir(out);
}
