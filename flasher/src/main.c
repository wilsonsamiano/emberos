/*
 * ember-flasher - writes Ember OS card images to microSD cards and USB drives.
 *
 *   ember-flasher list                       drives it can write (--all: every disk, and why not)
 *   ember-flasher models                     devices the newest release has images for
 *   ember-flasher flash IMAGE [DRIVE]        write an image file (.img, .img.xz, .img.gz, .iso)
 *   ember-flasher flash --model rg34xx [DRIVE]   download the newest image and write it
 *   ember-flasher download --model rg34xx    only download and check it
 *
 * Only removable drives are offered; disks the computer runs from never are.
 * Every write is read back and compared, and downloads are checked against
 * the release's SHA256SUMS.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include "fetch.h"
#include "flash.h"
#include "image.h"
#include "platform.h"
#include "version.h"
#include "sums.h"
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifndef EF_VERSION
#define EF_VERSION "development"
#endif

static volatile int stop;
static void on_signal(int s) { (void)s; stop = 1; }

static void usage(FILE *f) {
    fprintf(f,
        "Ember Flasher %s: writes Ember OS to a microSD card or USB drive.\n\n"
        "  ember-flasher list [--all]               drives that can be written\n"
        "  ember-flasher models [--release TAG]     devices with images in the newest release\n"
        "  ember-flasher flash IMAGE [DRIVE]        write an image file (.img, .img.xz, .img.gz, .iso)\n"
        "  ember-flasher flash --model NAME [DRIVE] download the newest image for a device and write it\n"
        "  ember-flasher download --model NAME      download and check an image only\n\n"
        "Options:\n"
        "  --release TAG   use this release instead of the newest (for example v0.2.2-beta)\n"
        "  --sums FILE     SHA256SUMS to check a local image against (default: the one next to it)\n"
        "  --no-verify     don't read the card back after writing\n"
        "  --yes           don't ask before erasing the drive\n"
        "  --allow-loop    offer loop devices too (for testing with a file)\n",
        EF_VERSION);
}

static const char *human(uint64_t b, char *out, size_t n) {
    if (b >= 1000000000ull) snprintf(out, n, "%.1f GB", b / 1e9);
    else snprintf(out, n, "%.0f MB", b / 1e6);
    return out;
}

static void print_drive(int num, const ef_drive *d) {
    char sz[32];
    if (num) printf("  %d) ", num); else printf("     ");
    printf("%-10s %9s  %-6s %s\n", d->path, d->size ? human(d->size, sz, sizeof sz) : "-", d->bus,
           *d->model ? d->model : "(unknown)");
    if (*d->refused) printf("         not offered: %s\n", d->refused);
    else if (*d->mounts) printf("         mounted: %s (will be unmounted)\n", d->mounts);
    if (!*d->refused && d->size > 300000000000ull)
        printf("         large drive: make sure this is the card you mean\n");
}

static int list_drives(unsigned flags, int all) {
    static ef_drive d[64];
    int n = ef_list_drives(d, 64, flags), shown = 0;
    for (int i = 0; i < n; i++)
        if (all || !*d[i].refused) { print_drive(0, &d[i]); shown++; }
    if (!shown) printf("No removable drives found. Put a card in a reader or plug in a USB drive.\n");
    return 0;
}

/* lets the person pick a drive; waits for one to be plugged in */
static int pick_drive(unsigned flags, ef_drive *out) {
    static ef_drive d[64], ok[64];
    int waited = 0;
    for (;;) {
        int n = ef_list_drives(d, 64, flags), k = 0;
        for (int i = 0; i < n; i++) if (!*d[i].refused) ok[k++] = d[i];
        if (k == 0) {
            if (!waited++) printf("Waiting for a card or USB drive... (Ctrl+C to quit)\n");
            if (stop) return -1;
            ef_sleep_ms(1000);
            continue;
        }
        if (k == 1 && waited) printf("Found:\n");
        else printf("Drives:\n");
        for (int i = 0; i < k; i++) print_drive(i + 1, &ok[i]);
        char line[64];
        printf("Write to which drive? [1-%d, Enter to look again] ", k);
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) return -1;
        int c = atoi(line);
        if (c >= 1 && c <= k) { *out = ok[c - 1]; return 0; }
        waited = 0;
    }
}

static int confirm(const ef_drive *d) {
    char sz[32], line[64];
    printf("\nThis erases EVERYTHING on %s (%s, %s).\n", d->path, *d->model ? d->model : "unknown drive",
           human(d->size, sz, sizeof sz));
    printf("Type %s to go ahead: ", d->name);
    fflush(stdout);
    if (!fgets(line, sizeof line, stdin)) return 0;
    line[strcspn(line, "\r\n")] = 0;
    return !strcmp(line, d->name) || !strcmp(line, d->path);
}

typedef struct { struct timespec start; ef_stage stage; uint64_t base; int tty, last_pct; } ui;

static double now(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

static void on_progress(const ef_progress *p, void *ud) {
    ui *u = ud;
    static double t0, last;
    double t = now();
    if (p->stage != u->stage || t0 == 0) {
        if (u->tty && t0 != 0) printf("\n");
        u->stage = p->stage;
        u->last_pct = -1;
        t0 = t;
        last = 0;
    }
    const char *what = p->stage == EF_WRITING ? "Writing " : p->stage == EF_SYNCING ? "Finishing" : "Checking";
    int pct = p->total ? (int)(p->done * 100 / p->total) : 0;
    if (p->stage == EF_SYNCING) {
        printf(u->tty ? "\r%s  (making sure everything is on the card)\x1b[K" : "%s\n", what);
        fflush(stdout);
        return;
    }
    if (!u->tty) {
        if (pct / 10 != u->last_pct / 10 || u->last_pct < 0) { printf("%s %d%%\n", what, pct); fflush(stdout); }
        u->last_pct = pct;
        return;
    }
    if (t - last < 0.25 && p->done != p->total) return;
    last = t;
    char bar[31], a[32];
    int fill = pct * 30 / 100;
    for (int i = 0; i < 30; i++) bar[i] = i < fill ? '#' : '-';
    bar[30] = 0;
    double el = t - t0, rate = el > 0.5 ? (p->stage == EF_WRITING ? p->written : p->done) / el : 0;
    printf("\r%s [%s] %3d%%  %s", what, bar, pct, human(p->stage == EF_WRITING ? p->written : p->done, a, sizeof a));
    if (rate > 0) {
        printf("  %.1f MB/s", rate / 1e6);
        if (pct > 0 && pct < 100) {
            int eta = (int)(el * (100 - pct) / pct);
            printf("  %d:%02d left", eta / 60, eta % 60);
        }
    }
    printf("\x1b[K");
    fflush(stdout);
}

/* --machine: for the window app, which starts this writer with admin rights
 * and reads its progress from stdout, one line each:
 *   P write|sync|verify DONE TOTAL WRITTEN
 *   OK WRITTEN SHA256 VERIFIED
 *   ERR message
 * It stops the writer by sending "cancel" or closing stdin (also when the
 * app is closed or crashes). */
static void machine_poll(void) {
    char b[64];
    int k = ef_stdin_read(b, sizeof b);
    if (k < 0) stop = 1;                          /* the app went away */
    else if (k > 0 && strstr(b, "cancel")) stop = 1;
}

static void machine_progress(const ef_progress *p, void *ud) {
    (void)ud;
    static const char *names[] = {"write", "sync", "verify"};
    printf("P %s %llu %llu %llu\n", names[p->stage], (unsigned long long)p->done, (unsigned long long)p->total,
           (unsigned long long)p->written);
    fflush(stdout);
    machine_poll();
}

/* The privileged half: the drive was picked and confirmed by the person;
 * check it again (it may have changed) and write. */
static int do_write(const char *image, const char *drive, unsigned flags, int verify_after, int machine) {
    if (machine) {
        ef_drive d;
        char err[512];
        ef_flash_result r;
#ifdef SIGPIPE
        signal(SIGPIPE, SIG_IGN);
#endif
        if (ef_find_drive(drive, &d, flags)) { printf("ERR there's no drive %s any more\n", drive); return 1; }
        if (*d.refused) { printf("ERR won't write %s: %s\n", d.path, d.refused); return 1; }
        ef_flash_opts o = {machine_progress, NULL, &stop, verify_after};
        printf("START\n");     /* admin rights granted: the app stops showing "waiting for password" */
        fflush(stdout);
        machine_poll();
        if (stop) { printf("ERR stopped before anything was written\n"); return 1; }
        if (ef_flash(image, &d, &o, &r, err, sizeof err)) {
            for (char *c = err; *c; c++) if (*c == '\n') *c = ' ';
            printf("ERR %s\n", err);
            return 1;
        }
        printf("OK %llu %s %d\n", (unsigned long long)r.written, r.sha256, r.verified);
        return 0;
    }
    ef_drive d;
    char err[512];
    if (ef_find_drive(drive, &d, flags)) { fprintf(stderr, "No drive %s.\n", drive); return 1; }
    if (*d.refused) { fprintf(stderr, "Won't write %s: %s.\n", d.path, d.refused); return 1; }
    ui u = {.tty = isatty(1), .stage = -1};
    ef_flash_opts o = {on_progress, &u, &stop, verify_after};
    ef_flash_result r;
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
#ifdef SIGHUP
    signal(SIGHUP, on_signal);
#endif
    double t0 = now();
    int rc = ef_flash(image, &d, &o, &r, err, sizeof err);
    if (u.tty) printf("\n");
    if (rc) { fprintf(stderr, "Failed: %s.\n", err); return 1; }
    char sz[32];
    printf("Done in %d:%02d: wrote %s to %s%s.\n", (int)(now() - t0) / 60, (int)(now() - t0) % 60,
           human(r.written, sz, sizeof sz), d.path, r.verified ? " and checked every byte" : " (not checked)");
    printf("Image SHA-256: %s\n", r.sha256);
    printf("You can remove the card now.\n");
    return 0;
}

/* a local image: check it against a SHA256SUMS if there is one */
static int check_local(const char *image, const char *sums) {
    char used[PATH_MAX], err[512];
    int c = sums_check_local(image, sums, used, sizeof used, NULL, NULL, err, sizeof err);
    if (c < 0) { fprintf(stderr, "%s.\n", err); return -1; }
    if (c == 0) printf("No SHA256SUMS next to the image, so the file itself isn't checked (the card still is).\n");
    else printf("The image matches %s.\n", used);
    return 0;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char *cmd = argc > 1 ? argv[1] : NULL;
    const char *pos[4] = {0}, *model = NULL, *tag = NULL, *sums = NULL;
    int npos = 0, yes = 0, verify_after = 1, all = 0, elevated = 0, machine = 0;
    unsigned flags = 0;
    if (!cmd || !strcmp(cmd, "-h") || !strcmp(cmd, "--help") || !strcmp(cmd, "help")) { usage(stdout); return 0; }
    if (!strcmp(cmd, "--version")) { printf("ember-flasher %s (version %d)\n", EF_VERSION, EF_BUILD); return 0; }
    for (int i = 2; i < argc; i++) {
        const char *a = argv[i];
        if (!strcmp(a, "--yes") || !strcmp(a, "-y")) yes = 1;
        else if (!strcmp(a, "--no-verify")) verify_after = 0;
        else if (!strcmp(a, "--all")) all = 1;
        else if (!strcmp(a, "--allow-loop")) flags |= EF_ALLOW_LOOP;
        else if (!strcmp(a, "--elevated")) elevated = 1;
        else if (!strcmp(a, "--machine")) machine = 1;
        else if (!strcmp(a, "--model") && i + 1 < argc) model = argv[++i];
        else if (!strcmp(a, "--release") && i + 1 < argc) tag = argv[++i];
        else if (!strcmp(a, "--sums") && i + 1 < argc) sums = argv[++i];
        else if (a[0] == '-' && a[1]) { fprintf(stderr, "Unknown option %s\n\n", a); usage(stderr); return 2; }
        else if (npos < 4) pos[npos++] = a;
    }
    char err[512];

    if (!strcmp(cmd, "list")) return list_drives(flags | (all ? EF_LIST_ALL : 0), all);
    if (!strcmp(cmd, "models")) {
        if (fetch_list_models(tag, err, sizeof err)) { fprintf(stderr, "%s.\n", err); return 1; }
        return 0;
    }
    if (!strcmp(cmd, "download")) {
        char path[PATH_MAX];
        if (!model) { fprintf(stderr, "Which device? Add --model NAME (see: ember-flasher models).\n"); return 2; }
        if (fetch_image(model, tag, path, sizeof path, err, sizeof err)) { fprintf(stderr, "%s.\n", err); return 1; }
        printf("%s\n", path);
        return 0;
    }
    if (strcmp(cmd, "flash")) { fprintf(stderr, "Unknown command %s\n\n", cmd); usage(stderr); return 2; }

    /* the second run, with admin rights: everything was already decided */
    if (elevated) {
        if (npos != 2) return 2;
        return do_write(pos[0], pos[1], flags, verify_after, machine);
    }

    signal(SIGINT, on_signal);

    char image[PATH_MAX];
    const char *drive_arg = NULL;
    if (model) {
        if (npos > 1) { usage(stderr); return 2; }
        drive_arg = npos ? pos[0] : NULL;
        if (fetch_image(model, tag, image, sizeof image, err, sizeof err)) { fprintf(stderr, "%s.\n", err); return 1; }
    } else {
        if (npos < 1 || npos > 2) { usage(stderr); return 2; }
        if (ef_fullpath(pos[0], image, sizeof image)) { fprintf(stderr, "%s: %s\n", pos[0], strerror(errno)); return 1; }
        drive_arg = npos == 2 ? pos[1] : NULL;
        if (check_local(image, sums)) return 1;
    }

    img *m = img_open(image, err, sizeof err);
    if (!m) { fprintf(stderr, "%s.\n", err); return 1; }
    uint64_t isize = img_size(m);
    char sz[32];
    printf("Image: %s (%s%s%s)\n", image, img_kind_name(m), isize ? ", " : "", isize ? human(isize, sz, sizeof sz) : "");
    img_close(m);

    ef_drive d;
    if (drive_arg) {
        if (ef_find_drive(drive_arg, &d, flags)) { fprintf(stderr, "No drive %s (see: ember-flasher list).\n", drive_arg); return 1; }
        if (*d.refused) { fprintf(stderr, "Won't write %s: %s.\n", d.path, d.refused); return 1; }
    } else {
        if (!isatty(0)) { fprintf(stderr, "Name the drive to write (see: ember-flasher list).\n"); return 2; }
        if (pick_drive(flags, &d)) return 1;
    }
    if (isize && isize > d.size) {
        fprintf(stderr, "The image needs %s but %s holds %s: use a bigger card.\n", human(isize, sz, sizeof sz),
                d.path, human(d.size, err, sizeof err));
        return 1;
    }
    if (!yes) {
        if (!isatty(0)) { fprintf(stderr, "Add --yes to write without asking.\n"); return 2; }
        if (!confirm(&d)) { printf("Nothing was written.\n"); return 1; }
    }

    /* macOS: the writing asks for the password itself (authopen) */
    if (ef_is_admin() || !ef_write_needs_admin()) return do_write(image, d.path, flags, verify_after, 0);

    /* not admin: unmount as the user (the desktop's own way), then run the
     * writing half again with admin rights */
    ef_unmount_drive(&d, err, sizeof err);
    char self[PATH_MAX];
    if (ef_self_path(self, sizeof self)) { fprintf(stderr, "Can't find this program's own path.\n"); return 1; }
    char *av[10];
    int k = 0;
    av[k++] = self;
    av[k++] = "flash";
    av[k++] = "--elevated";
    if (!verify_after) av[k++] = "--no-verify";
    if (flags & EF_ALLOW_LOOP) av[k++] = "--allow-loop";
    av[k++] = image;
    av[k++] = d.path;
    av[k] = NULL;
    printf("Asking for admin rights to write the drive...\n");
    signal(SIGINT, SIG_IGN);   /* the writer handles Ctrl+C itself */
    int rc = ef_run_as_admin(av, err, sizeof err);
    if (rc < 0) { fprintf(stderr, "%s.\n", err); return 1; }
    return rc;
}
