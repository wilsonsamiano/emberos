/* What each operating system has to provide: finding drives that are safe
 * to write, unmounting them, opening them, and getting admin rights.
 * linux/platform-linux.c implements it; Windows and macOS get their own file.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_PLATFORM_H
#define EF_PLATFORM_H
#include <stddef.h>
#include <stdint.h>

/* also offer loop devices (for testing with a file instead of a card) */
#define EF_ALLOW_LOOP 1u
/* ef_list_drives: list internal and other never-offered disks too */
#define EF_LIST_ALL 2u

typedef struct {
    char path[64];       /* what to open: /dev/sdb */
    char name[32];       /* short name: sdb */
    char model[128];     /* "Generic SD/MMC Reader" */
    char bus[16];        /* usb, sd, loop, ... */
    uint64_t size;       /* bytes; 0 = reader with no card in it */
    int readonly;        /* write-protect switch on, or the reader says so */
    char mounts[256];    /* mounted partitions, which flashing unmounts */
    char refused[160];   /* non-empty: never written, and why (system disk...) */
} ef_drive;

/* Every disk, the ones that can't be written too (with refused set), so a
 * list can explain why a disk isn't offered. Returns how many. */
int ef_list_drives(ef_drive *out, int max, unsigned flags);
/* Looks one disk up by path or name and checks it again, right before
 * writing: 0 found (check refused), -1 no such disk. */
int ef_find_drive(const char *path, ef_drive *d, unsigned flags);
/* unmounts every partition of the disk: 0 ok, -1 failed (reason in err) */
int ef_unmount_drive(const ef_drive *d, char *err, size_t errn);
/* exclusive write access to the whole disk: fd or -1 */
int ef_open_drive_write(const ef_drive *d, char *err, size_t errn);
/* reads that bypass the cache, so a verify reads what is really on the
 * card: fd or -1; *direct says whether reads must be block-aligned */
int ef_open_drive_read(const ef_drive *d, int *direct, char *err, size_t errn);
/* drop cached data for the disk (before reading it back) */
void ef_drop_cache(int fd);
/* after writing: waits until everything is really on the card. 0 ok. */
int ef_finish_drive(int fd, char *err, size_t errn);
/* after the write handle is closed: has the system read the new partition
 * table, so the card's partitions show up. 0 ok. */
int ef_reread_partitions(const char *path);

/* I/O on an open disk (Windows needs its own, sector-aligned versions):
 * bytes done, or -1 with errno set */
long ef_dev_write(int fd, const void *buf, size_t n);
long ef_dev_read(int fd, void *buf, size_t n, uint64_t offset);
void ef_dev_close(int fd);

int ef_is_admin(void);
/* runs argv again with admin rights (asking for the password); returns the
 * exit status, or -1 when there is no way to ask (reason in err) */
int ef_run_as_admin(char **argv, char *err, size_t errn);
/* ---------- running programs ---------- */
typedef struct ef_proc ef_proc;
/* runs argv (argv[0] looked up in PATH); pipes: connect its stdin and
 * stdout to us (ef_proc_line, ef_proc_send). NULL when it can't start. */
ef_proc *ef_proc_start(char **argv, int pipes, char *err, size_t errn);
/* 1 once it has ended, 0 while it runs */
int ef_proc_poll(ef_proc *p);
void ef_proc_kill(ef_proc *p);
/* The window app's writer: argv run with admin rights where writing a disk
 * needs them (Linux: pkexec, the desktop's own password dialog; Windows:
 * the app itself already runs as administrator; macOS: not needed, the
 * writer asks through authopen), its stdin and stdout connected to the app.
 * NULL when it can't (reason in err). */
ef_proc *ef_admin_start(char **argv, char *err, size_t errn);
/* 0 where the writer gets the disk without being admin (macOS) */
int ef_write_needs_admin(void);
/* the child's next line of output, without the newline: 1 got one, 0 it
 * closed its output (ended) */
int ef_proc_line(ef_proc *p, char *buf, size_t n);
/* writes to the child's stdin; closing it (ef_proc_close_input) also asks
 * the writer to stop */
void ef_proc_send(ef_proc *p, const char *s);
void ef_proc_close_input(ef_proc *p);
/* waits for the child to end and frees p: its exit status (127: it
 * couldn't be started), or -1 when admin rights were refused or it crashed
 * (reason in err) */
int ef_proc_finish(ef_proc *p, char *err, size_t errn);

/* ---------- small things every system does its own way ---------- */
/* what the app sent on our stdin, without waiting: >0 bytes (in buf, ended
 * with a 0), 0 nothing yet, -1 it was closed */
int ef_stdin_read(char *buf, size_t n);
void *ef_alloc_aligned(size_t align, size_t n);
void ef_free_aligned(void *p);
/* creates one folder; 0 also when it exists */
int ef_mkdir(const char *path);
void ef_sleep_ms(int ms);
/* absolute path of an existing file, with / between folders on every system */
int ef_fullpath(const char *in, char *out, size_t n);
/* the person's home folder, or NULL */
const char *ef_home(void);
/* where folders start: "/" (one), or Windows' drives ("C:/", "D:/"...) */
int ef_roots(char out[][8], int max);

/* absolute path of this program (with / between folders) */
int ef_self_path(char *out, size_t n);
/* where downloads are kept; created if needed */
int ef_cache_dir(char *out, size_t n);

#endif
