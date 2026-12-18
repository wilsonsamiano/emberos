/* Windows: disks are \\.\PhysicalDriveN; which ones are cards comes from
 * the storage bus (USB, SD, MMC). Volumes on the disk are locked and
 * dismounted before writing; writes go straight to the disk, sector-aligned.
 * The window app runs as administrator (its manifest asks for it when it
 * starts), so its writer needs no second prompt.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00
#include "../platform.h"
#include <windows.h>
#include <winioctl.h>
#include <shellapi.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <malloc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAXDISKS 64

/* ---------- text: UTF-8 here, UTF-16 for Windows ---------- */

static wchar_t *wide(const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    wchar_t *w = malloc(sizeof *w * (size_t)(n > 0 ? n : 1));
    if (!w) return NULL;
    if (n <= 0) w[0] = 0;
    else MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

static void utf8(const wchar_t *w, char *out, size_t n) {
    if (!WideCharToMultiByte(CP_UTF8, 0, w, -1, out, (int)n, NULL, NULL) && n) out[0] = 0;
}

static void slashes(char *s) { for (; *s; s++) if (*s == '\\') *s = '/'; }

static void win_error(char *err, size_t errn, const char *what) {
    DWORD e = GetLastError();
    wchar_t msg[256];
    char m[512];
    if (!FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, e, 0, msg, 256, NULL))
        swprintf(msg, 256, L"error %lu", (unsigned long)e);
    utf8(msg, m, sizeof m);
    size_t l = strlen(m);
    while (l && (m[l - 1] == '\n' || m[l - 1] == '\r' || m[l - 1] == '.')) m[--l] = 0;
    snprintf(err, errn, "%s: %s", what, m);
}

static void set_errno(void) {
    switch (GetLastError()) {
    case ERROR_WRITE_PROTECT: errno = EROFS; break;
    case ERROR_DISK_FULL: case ERROR_SECTOR_NOT_FOUND: case ERROR_HANDLE_EOF: errno = ENOSPC; break;
    case ERROR_ACCESS_DENIED: errno = EACCES; break;
    case ERROR_NOT_READY: case ERROR_DEVICE_NOT_CONNECTED: case ERROR_NO_SUCH_DEVICE: errno = ENODEV; break;
    default: errno = EIO;
    }
}

/* ---------- disks ---------- */

static HANDLE open_disk(int num, DWORD access) {
    wchar_t p[64];
    swprintf(p, 64, L"\\\\.\\PhysicalDrive%d", num);
    return CreateFileW(p, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

/* which disk numbers a volume lives on; how many */
static int volume_disks(const wchar_t *volume, int *disks, int max) {
    wchar_t v[MAX_PATH];
    wcsncpy(v, volume, MAX_PATH - 1);
    v[MAX_PATH - 1] = 0;
    size_t l = wcslen(v);
    if (l && v[l - 1] == L'\\') v[l - 1] = 0;   /* the volume, not its root folder */
    HANDLE h = CreateFileW(v, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    union { VOLUME_DISK_EXTENTS e; char buf[sizeof(VOLUME_DISK_EXTENTS) + 16 * sizeof(DISK_EXTENT)]; } u;
    DWORD got;
    int n = 0;
    if (DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0, &u, sizeof u, &got, NULL))
        for (DWORD i = 0; i < u.e.NumberOfDiskExtents && n < max; i++) disks[n++] = (int)u.e.Extents[i].DiskNumber;
    CloseHandle(h);
    return n;
}

/* every volume: its name (\\?\Volume{...}\) and its disks */
typedef struct { wchar_t name[64]; int disks[8], ndisks; char paths[128]; } volinfo;

static int list_volumes(volinfo *out, int max) {
    wchar_t name[64];
    HANDLE f = FindFirstVolumeW(name, 64);
    if (f == INVALID_HANDLE_VALUE) return 0;
    int n = 0;
    do {
        volinfo *v = &out[n];
        memset(v, 0, sizeof *v);
        wcscpy(v->name, name);
        v->ndisks = volume_disks(name, v->disks, 8);
        wchar_t paths[512];
        DWORD len = 0;
        if (GetVolumePathNamesForVolumeNameW(name, paths, 512, &len))
            for (wchar_t *p = paths; *p; p += wcslen(p) + 1) {
                char u8[MAX_PATH];
                utf8(p, u8, sizeof u8);
                size_t l = strlen(v->paths);
                snprintf(v->paths + l, sizeof v->paths - l, "%s%s", l ? " " : "", u8);
            }
        if (v->ndisks) n++;
    } while (n < max && FindNextVolumeW(f, name, 64));
    FindVolumeClose(f);
    return n;
}

/* the disk Windows itself is on */
static int system_disk(void) {
    wchar_t win[MAX_PATH], mount[MAX_PATH], vol[64];
    int disks[8];
    if (!GetWindowsDirectoryW(win, MAX_PATH) || !GetVolumePathNameW(win, mount, MAX_PATH) ||
        !GetVolumeNameForVolumeMountPointW(mount, vol, 64))
        return 0;   /* can't tell: assume disk 0 */
    return volume_disks(vol, disks, 8) ? disks[0] : 0;
}

static void trim(char *s) {
    size_t l = strlen(s);
    while (l && s[l - 1] == ' ') s[--l] = 0;
    char *p = s;
    while (*p == ' ') p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
}

/* 0 when the disk exists */
static int fill_drive(int num, ef_drive *d, unsigned flags, const volinfo *vols, int nvols, int sysdisk) {
    memset(d, 0, sizeof *d);
    HANDLE h = open_disk(num, 0);
    if (h == INVALID_HANDLE_VALUE) return -1;
    snprintf(d->path, sizeof d->path, "\\\\.\\PhysicalDrive%d", num);
    snprintf(d->name, sizeof d->name, "disk%d", num);

    STORAGE_PROPERTY_QUERY q = {StorageDeviceProperty, PropertyStandardQuery, {0}};
    union { STORAGE_DEVICE_DESCRIPTOR s; char buf[1024]; } u;
    DWORD got;
    int bus = -1, removable = 0;
    memset(&u, 0, sizeof u);
    if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof q, &u, sizeof u, &got, NULL)) {
        bus = u.s.BusType;
        removable = u.s.RemovableMedia;
        char v[128] = "", m[128] = "";
        if (u.s.VendorIdOffset && u.s.VendorIdOffset < sizeof u) snprintf(v, sizeof v, "%s", u.buf + u.s.VendorIdOffset);
        if (u.s.ProductIdOffset && u.s.ProductIdOffset < sizeof u) snprintf(m, sizeof m, "%s", u.buf + u.s.ProductIdOffset);
        trim(v);
        trim(m);
        snprintf(d->model, sizeof d->model, "%s%s%s", v, *v && *m ? " " : "", m);
    }
    DISK_GEOMETRY_EX g;
    if (DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, NULL, 0, &g, sizeof g, &got, NULL))
        d->size = (uint64_t)g.DiskSize.QuadPart;
    if (d->size && !DeviceIoControl(h, IOCTL_DISK_IS_WRITABLE, NULL, 0, NULL, 0, &got, NULL) &&
        GetLastError() == ERROR_WRITE_PROTECT)
        d->readonly = 1;
    CloseHandle(h);

    snprintf(d->bus, sizeof d->bus, "%s", bus == BusTypeUsb ? "usb" : bus == BusTypeSd ? "sd" : bus == BusTypeMmc ? "mmc"
             : bus == BusTypeVirtual || bus == BusTypeFileBackedVirtual ? "virtual"
             : bus == BusTypeNvme ? "nvme" : bus == BusTypeSata ? "sata" : bus == BusTypeScsi ? "scsi" : "internal");

    int system = num == sysdisk;
    for (int i = 0; i < nvols; i++)
        for (int k = 0; k < vols[i].ndisks; k++)
            if (vols[i].disks[k] == num && vols[i].paths[0]) {
                size_t l = strlen(d->mounts);
                snprintf(d->mounts + l, sizeof d->mounts - l, "%s%s", l ? " " : "", vols[i].paths);
            }

    if (system) snprintf(d->refused, sizeof d->refused, "Windows is running from it");
    else if (!strcmp(d->bus, "virtual") && !(flags & EF_ALLOW_LOOP))
        snprintf(d->refused, sizeof d->refused, "virtual disk (add --allow-loop to test with one)");
    else if (strcmp(d->bus, "usb") && strcmp(d->bus, "sd") && strcmp(d->bus, "mmc") && strcmp(d->bus, "virtual") &&
             !removable)
        snprintf(d->refused, sizeof d->refused, "internal disk");
    else if (d->size == 0) snprintf(d->refused, sizeof d->refused, "no card in the reader");
    else if (d->readonly) snprintf(d->refused, sizeof d->refused, "read-only (check the card's lock switch)");
    return 0;
}

int ef_list_drives(ef_drive *out, int max, unsigned flags) {
    static volinfo vols[128];
    int nvols = list_volumes(vols, 128), sys = system_disk(), n = 0;
    for (int i = 0; i < MAXDISKS && n < max; i++) {
        if (fill_drive(i, &out[n], flags, vols, nvols, sys)) continue;
        n++;
    }
    return n;
}

static int disk_number(const char *path) {
    const char *p = path;
    if (!strncmp(p, "disk", 4)) p += 4;
    else if (!_strnicmp(p, "\\\\.\\PhysicalDrive", 17)) p += 17;
    else if (!_strnicmp(p, "//./PhysicalDrive", 17)) p += 17;
    else if (!_strnicmp(p, "PhysicalDrive", 13)) p += 13;
    char *end;
    long n = strtol(p, &end, 10);
    return *p && !*end && n >= 0 && n < MAXDISKS ? (int)n : -1;
}

int ef_find_drive(const char *path, ef_drive *d, unsigned flags) {
    int num = disk_number(path);
    if (num < 0) return -1;
    static volinfo vols[128];
    int nvols = list_volumes(vols, 128);
    return fill_drive(num, d, flags, vols, nvols, system_disk());
}

/* volumes locked for writing, released when the write is done */
static HANDLE locked[32];
static int nlocked;

static void unlock_all(void) {
    for (int i = 0; i < nlocked; i++) {
        DWORD got;
        DeviceIoControl(locked[i], FSCTL_UNLOCK_VOLUME, NULL, 0, NULL, 0, &got, NULL);
        CloseHandle(locked[i]);
    }
    nlocked = 0;
}

int ef_unmount_drive(const ef_drive *d, char *err, size_t errn) {
    int num = disk_number(d->path);
    if (num < 0) { snprintf(err, errn, "%s isn't a disk", d->path); return -1; }
    static volinfo vols[128];
    int nvols = list_volumes(vols, 128);
    for (int i = 0; i < nvols; i++) {
        int on = 0;
        for (int k = 0; k < vols[i].ndisks; k++) on |= vols[i].disks[k] == num;
        if (!on || nlocked >= 32) continue;
        wchar_t v[64];
        wcscpy(v, vols[i].name);
        size_t l = wcslen(v);
        if (l && v[l - 1] == L'\\') v[l - 1] = 0;
        HANDLE h = CreateFileW(v, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                               OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE) continue;   /* no file system on it */
        DWORD got;
        int ok = 0;
        for (int t = 0; t < 20 && !ok; t++) {
            ok = DeviceIoControl(h, FSCTL_LOCK_VOLUME, NULL, 0, NULL, 0, &got, NULL);
            if (!ok) Sleep(250);
        }
        if (!ok) {
            CloseHandle(h);
            snprintf(err, errn, "%s is in use: close any windows or programs using it, then try again",
                     vols[i].paths[0] ? vols[i].paths : "a partition on the card");
            unlock_all();
            return -1;
        }
        DeviceIoControl(h, FSCTL_DISMOUNT_VOLUME, NULL, 0, NULL, 0, &got, NULL);
        locked[nlocked++] = h;
    }
    return 0;
}

int ef_open_drive_write(const ef_drive *d, char *err, size_t errn) {
    wchar_t *p = wide(d->path);
    HANDLE h = CreateFileW(p, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_FLAG_NO_BUFFERING | FILE_FLAG_WRITE_THROUGH, NULL);
    free(p);
    if (h == INVALID_HANDLE_VALUE) {
        win_error(err, errn, "can't open the card for writing");
        if (GetLastError() == ERROR_ACCESS_DENIED) snprintf(err + strlen(err), errn - strlen(err), " (run as administrator)");
        return -1;
    }
    int fd = _open_osfhandle((intptr_t)h, 0);
    if (fd < 0) { CloseHandle(h); snprintf(err, errn, "out of file handles"); }
    return fd;
}

int ef_open_drive_read(const ef_drive *d, int *direct, char *err, size_t errn) {
    wchar_t *p = wide(d->path);
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING,
                           FILE_FLAG_NO_BUFFERING, NULL);
    free(p);
    if (h == INVALID_HANDLE_VALUE) { win_error(err, errn, "can't read the card back"); return -1; }
    *direct = 1;   /* whole sectors only */
    int fd = _open_osfhandle((intptr_t)h, 0);
    if (fd < 0) { CloseHandle(h); snprintf(err, errn, "out of file handles"); }
    return fd;
}

void ef_drop_cache(int fd) { (void)fd; }   /* the disk is opened without the cache */

int ef_finish_drive(int fd, char *err, size_t errn) {
    if (!FlushFileBuffers((HANDLE)_get_osfhandle(fd))) { win_error(err, errn, "writing to the card failed"); return -1; }
    return 0;
}

int ef_reread_partitions(const char *path) {
    unlock_all();
    int num = disk_number(path);
    if (num < 0) return -1;
    HANDLE h = open_disk(num, GENERIC_READ | GENERIC_WRITE);
    if (h == INVALID_HANDLE_VALUE) return -1;
    DWORD got;
    BOOL ok = DeviceIoControl(h, IOCTL_DISK_UPDATE_PROPERTIES, NULL, 0, NULL, 0, &got, NULL);
    CloseHandle(h);
    return ok ? 0 : -1;
}

#define SECTOR 4096u   /* a multiple of every sector size */

long ef_dev_write(int fd, const void *buf, size_t n) {
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    size_t whole = n / SECTOR * SECTOR;
    DWORD got;
    size_t done = 0;
    while (done < whole) {
        DWORD ask = (DWORD)(whole - done > (64u << 20) ? (64u << 20) : whole - done);
        if (!WriteFile(h, (const char *)buf + done, ask, &got, NULL) || got == 0) { set_errno(); return -1; }
        done += got;
    }
    if (whole < n) {   /* the image's last part: padded with zeros to a whole sector */
        unsigned char *pad = _aligned_malloc(SECTOR, SECTOR);
        if (!pad) { errno = ENOMEM; return -1; }
        memset(pad, 0, SECTOR);
        memcpy(pad, (const char *)buf + whole, n - whole);
        BOOL ok = WriteFile(h, pad, SECTOR, &got, NULL);
        _aligned_free(pad);
        if (!ok || got != SECTOR) { set_errno(); return -1; }
    }
    return (long)n;
}

long ef_dev_read(int fd, void *buf, size_t n, uint64_t offset) {
    HANDLE h = (HANDLE)_get_osfhandle(fd);
    size_t done = 0;
    while (done < n) {
        OVERLAPPED o;
        memset(&o, 0, sizeof o);
        o.Offset = (DWORD)(offset + done);
        o.OffsetHigh = (DWORD)((offset + done) >> 32);
        DWORD got, ask = (DWORD)(n - done > (64u << 20) ? (64u << 20) : n - done);
        if (!ReadFile(h, (char *)buf + done, ask, &got, &o)) {
            if (done) break;
            DWORD e = GetLastError();
            errno = e == ERROR_INVALID_PARAMETER ? EINVAL : EIO;
            return -1;
        }
        if (got == 0) break;
        done += got;
    }
    return (long)done;
}

void ef_dev_close(int fd) { _close(fd); }

/* ---------- admin rights ---------- */

int ef_is_admin(void) {
    HANDLE t;
    TOKEN_ELEVATION e;
    DWORD got;
    int admin = 0;
    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &t)) {
        if (GetTokenInformation(t, TokenElevation, &e, sizeof e, &got)) admin = e.TokenIsElevated != 0;
        CloseHandle(t);
    }
    return admin;
}

int ef_write_needs_admin(void) { return 1; }

/* one argument, quoted the way Windows programs read their command line */
static void quote_arg(const char *a, char *out, size_t n) {
    size_t k = 0;
    int needs = !*a || strpbrk(a, " \t\"") != NULL;
    if (needs && k + 1 < n) out[k++] = '"';
    for (const char *p = a; *p && k + 4 < n; p++) {
        size_t bs = 0;
        while (*p == '\\') { bs++; p++; }
        if (!*p) { for (size_t i = 0; i < (needs ? bs * 2 : bs) && k + 2 < n; i++) out[k++] = '\\'; break; }
        if (*p == '"') { for (size_t i = 0; i < bs * 2 + 1 && k + 2 < n; i++) out[k++] = '\\'; }
        else for (size_t i = 0; i < bs && k + 2 < n; i++) out[k++] = '\\';
        out[k++] = *p;
    }
    if (needs && k + 1 < n) out[k++] = '"';
    out[k] = 0;
}

static char *command_line(char **argv, int from) {
    size_t cap = 64;
    for (int i = from; argv[i]; i++) cap += strlen(argv[i]) * 2 + 4;
    char *s = malloc(cap), *q = malloc(cap);
    if (!s || !q) { free(s); free(q); return NULL; }
    s[0] = 0;
    for (int i = from; argv[i]; i++) {
        quote_arg(argv[i], q, cap);
        if (i > from) strcat(s, " ");
        strcat(s, q);
    }
    free(q);
    return s;
}

int ef_run_as_admin(char **argv, char *err, size_t errn) {
    char *params = command_line(argv, 1);
    wchar_t *file = wide(argv[0]), *wp = params ? wide(params) : NULL;
    free(params);
    SHELLEXECUTEINFOW si;
    memset(&si, 0, sizeof si);
    si.cbSize = sizeof si;
    si.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NO_CONSOLE;
    si.lpVerb = L"runas";
    si.lpFile = file;
    si.lpParameters = wp;
    si.nShow = SW_SHOWNORMAL;
    BOOL ok = ShellExecuteExW(&si);
    free(file);
    free(wp);
    if (!ok) {
        if (GetLastError() == ERROR_CANCELLED) snprintf(err, errn, "administrator rights were not granted, nothing was written");
        else win_error(err, errn, "can't ask for administrator rights");
        return -1;
    }
    WaitForSingleObject(si.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(si.hProcess, &code);
    CloseHandle(si.hProcess);
    return (int)code;
}

/* ---------- programs ---------- */

struct ef_proc {
    HANDLE proc, in, out;
    char buf[4096];
    size_t have;
    int done;
};

ef_proc *ef_proc_start(char **argv, int pipes, char *err, size_t errn) {
    ef_proc *p = calloc(1, sizeof *p);
    char *cmd = command_line(argv, 0);
    wchar_t *wcmd = cmd ? wide(cmd) : NULL;
    free(cmd);
    if (!p || !wcmd) { free(p); free(wcmd); snprintf(err, errn, "out of memory"); return NULL; }
    SECURITY_ATTRIBUTES sa = {sizeof sa, NULL, TRUE};
    HANDLE child_in = NULL, child_out = NULL;
    STARTUPINFOW si;
    memset(&si, 0, sizeof si);
    si.cb = sizeof si;
    if (pipes) {
        if (!CreatePipe(&child_in, &p->in, &sa, 0) || !CreatePipe(&p->out, &child_out, &sa, 0)) {
            win_error(err, errn, "can't start the writer");
            free(p); free(wcmd);
            return NULL;
        }
        /* our ends stay ours */
        SetHandleInformation(p->in, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(p->out, HANDLE_FLAG_INHERIT, 0);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdInput = child_in;
        si.hStdOutput = child_out;
        si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    }
    PROCESS_INFORMATION pi;
    /* no console window of its own when we have none (the window app) */
    DWORD fl = GetConsoleWindow() ? 0 : CREATE_NO_WINDOW;
    BOOL ok = CreateProcessW(NULL, wcmd, NULL, NULL, pipes ? TRUE : FALSE, fl, NULL, NULL, &si, &pi);
    free(wcmd);
    if (child_in) CloseHandle(child_in);
    if (child_out) CloseHandle(child_out);
    if (!ok) {
        win_error(err, errn, "can't start the program");
        if (p->in) CloseHandle(p->in);
        if (p->out) CloseHandle(p->out);
        free(p);
        return NULL;
    }
    CloseHandle(pi.hThread);
    p->proc = pi.hProcess;
    return p;
}

ef_proc *ef_admin_start(char **argv, char *err, size_t errn) {
    if (!ef_is_admin()) {
        snprintf(err, errn, "writing a card needs administrator rights: start Ember Flasher again and say yes "
                 "when Windows asks");
        return NULL;
    }
    return ef_proc_start(argv, 1, err, errn);
}

int ef_proc_poll(ef_proc *p) {
    if (!p->done && WaitForSingleObject(p->proc, 0) == WAIT_OBJECT_0) p->done = 1;
    return p->done;
}

void ef_proc_kill(ef_proc *p) { if (!ef_proc_poll(p)) TerminateProcess(p->proc, 1); }

int ef_proc_line(ef_proc *p, char *buf, size_t n) {
    if (!p->out) return 0;
    for (;;) {
        char *nl = memchr(p->buf, '\n', p->have);
        if (nl || p->have == sizeof p->buf) {
            size_t l = nl ? (size_t)(nl - p->buf) : p->have;
            size_t c = l < n - 1 ? l : n - 1;
            memcpy(buf, p->buf, c);
            buf[c] = 0;
            buf[strcspn(buf, "\r")] = 0;
            size_t used = nl ? l + 1 : l;
            memmove(p->buf, p->buf + used, p->have - used);
            p->have -= used;
            return 1;
        }
        DWORD got;
        if (!ReadFile(p->out, p->buf + p->have, (DWORD)(sizeof p->buf - p->have), &got, NULL) || got == 0) {
            if (!p->have) return 0;
            p->buf[p->have] = '\n';   /* the last line without its newline */
            p->have++;
            continue;
        }
        p->have += got;
    }
}

void ef_proc_send(ef_proc *p, const char *s) {
    DWORD got;
    if (p->in) WriteFile(p->in, s, (DWORD)strlen(s), &got, NULL);
}

void ef_proc_close_input(ef_proc *p) {
    if (p->in) CloseHandle(p->in);
    p->in = NULL;
}

int ef_proc_finish(ef_proc *p, char *err, size_t errn) {
    (void)err; (void)errn;
    ef_proc_close_input(p);
    if (p->out) CloseHandle(p->out);
    WaitForSingleObject(p->proc, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(p->proc, &code);
    CloseHandle(p->proc);
    free(p);
    return (int)code;
}

/* ---------- small things ---------- */

int ef_stdin_read(char *buf, size_t n) {
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    if (!h || h == INVALID_HANDLE_VALUE) return -1;
    if (GetFileType(h) != FILE_TYPE_PIPE) return 0;
    DWORD avail = 0, got = 0;
    if (!PeekNamedPipe(h, NULL, 0, NULL, &avail, NULL)) return -1;   /* the app closed it */
    if (!avail) return 0;
    if (!ReadFile(h, buf, (DWORD)(avail < n - 1 ? avail : n - 1), &got, NULL) || !got) return -1;
    buf[got] = 0;
    return (int)got;
}

void *ef_alloc_aligned(size_t align, size_t n) { return _aligned_malloc(n, align); }
void ef_free_aligned(void *p) { _aligned_free(p); }

int ef_mkdir(const char *path) {
    wchar_t *w = wide(path);
    BOOL ok = w && (CreateDirectoryW(w, NULL) || GetLastError() == ERROR_ALREADY_EXISTS);
    free(w);
    return ok ? 0 : -1;
}

void ef_sleep_ms(int ms) { Sleep((DWORD)ms); }

int ef_fullpath(const char *in, char *out, size_t n) {
    wchar_t *w = wide(in), full[MAX_PATH * 4];
    if (!w) return -1;
    DWORD l = GetFullPathNameW(w, MAX_PATH * 4, full, NULL);
    free(w);
    if (!l || l >= MAX_PATH * 4 || GetFileAttributesW(full) == INVALID_FILE_ATTRIBUTES) { errno = ENOENT; return -1; }
    utf8(full, out, n);
    slashes(out);
    return 0;
}

const char *ef_home(void) {
    static char home[MAX_PATH * 3];
    wchar_t w[MAX_PATH];
    DWORD l = GetEnvironmentVariableW(L"USERPROFILE", w, MAX_PATH);
    if (!l || l >= MAX_PATH) return NULL;
    utf8(w, home, sizeof home);
    slashes(home);
    return home;
}

int ef_roots(char out[][8], int max) {
    DWORD mask = GetLogicalDrives();
    int n = 0;
    for (int i = 0; i < 26 && n < max; i++)
        if (mask & (1u << i)) {
            wchar_t r[4] = {(wchar_t)(L'A' + i), L':', L'\\', 0};
            UINT t = GetDriveTypeW(r);
            if (t == DRIVE_NO_ROOT_DIR || t == DRIVE_UNKNOWN) continue;
            snprintf(out[n++], 8, "%c:/", 'A' + i);
        }
    if (!n && max) { snprintf(out[0], 8, "C:/"); n = 1; }
    return n;
}

int ef_self_path(char *out, size_t n) {
    wchar_t w[MAX_PATH * 4];
    DWORD l = GetModuleFileNameW(NULL, w, MAX_PATH * 4);
    if (!l || l >= MAX_PATH * 4) return -1;
    utf8(w, out, n);
    slashes(out);
    return 0;
}

int ef_cache_dir(char *out, size_t n) {
    wchar_t w[MAX_PATH];
    DWORD l = GetEnvironmentVariableW(L"LOCALAPPDATA", w, MAX_PATH);
    if (!l || l >= MAX_PATH) return -1;
    char base[MAX_PATH * 3];
    utf8(w, base, sizeof base);
    slashes(base);
    snprintf(out, n, "%s/ember-flasher", base);
    return ef_mkdir(out);
}
