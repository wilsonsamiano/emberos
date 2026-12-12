/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include "flash.h"
#include "image.h"
#include "sha256.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHUNK (4u << 20)
#define ALIGN 4096u
/* flush to the card every so often, so progress shows what is really
 * written rather than racing ahead into memory and then waiting at 100% */
#define SYNC_EVERY (64u << 20)

static void report(const ef_flash_opts *o, ef_stage s, uint64_t done, uint64_t total, uint64_t written) {
    if (!o->progress) return;
    ef_progress p = {s, done, total, written};
    o->progress(&p, o->ud);
}

static int cancelled(const ef_flash_opts *o) { return o->cancel && *o->cancel; }

static int verify(const ef_drive *d, uint64_t len, const char *want, const ef_flash_opts *o,
                  char *err, size_t errn) {
    int direct;
    int fd = ef_open_drive_read(d, &direct, err, errn);
    if (fd < 0) return -1;
    unsigned char *buf = ef_alloc_aligned(ALIGN, CHUNK);
    if (!buf) { ef_dev_close(fd); snprintf(err, errn, "out of memory"); return -1; }
    sha256_ctx c;
    sha256_init(&c);
    uint64_t off = 0;
    int rc = 0;
    while (off < len) {
        if (cancelled(o)) { snprintf(err, errn, "stopped while checking (the card was fully written)"); rc = -1; break; }
        uint64_t need = len - off < CHUNK ? len - off : CHUNK;
        size_t ask = (size_t)need;
        /* direct reads must be whole blocks: read a little past the image end */
        if (direct) {
            ask = (size_t)((need + ALIGN - 1) / ALIGN * ALIGN);
            if (off + ask > d->size) ask = (size_t)need;
        }
        long k = ef_dev_read(fd, buf, ask, off);
        if (k < 0 && direct && errno == EINVAL) {
            /* this disk won't do uncached reads of that size: read normally */
            ef_dev_close(fd);
            fd = ef_open_drive_read(d, &direct, err, errn);
            direct = 0;
            if (fd < 0) { rc = -1; break; }
            continue;
        }
        if (k < (long)need) {
            snprintf(err, errn, "reading the card back failed at %.1f MB: %s", off / 1e6,
                     k < 0 ? strerror(errno) : "the card is smaller than it claims");
            rc = -1;
            break;
        }
        sha256_update(&c, buf, (size_t)need);
        off += need;
        report(o, EF_VERIFYING, off, len, len);
    }
    if (fd >= 0) ef_dev_close(fd);
    ef_free_aligned(buf);
    if (rc) return rc;
    uint8_t dg[32];
    char hex[65];
    sha256_final(&c, dg);
    sha256_hex(dg, hex);
    if (strcmp(hex, want)) {
        snprintf(err, errn, "the card doesn't hold what was written: it may be failing or fake "
                 "(a card that reports more space than it has). Try another card");
        return -1;
    }
    return 0;
}

int ef_flash(const char *image, const ef_drive *d, const ef_flash_opts *o, ef_flash_result *r,
             char *err, size_t errn) {
    memset(r, 0, sizeof *r);
    if (*d->refused) { snprintf(err, errn, "%s can't be written: %s", d->path, d->refused); return -1; }
    img *m = img_open(image, err, errn);
    if (!m) return -1;
    uint64_t isize = img_size(m);
    if (isize > d->size) {
        snprintf(err, errn, "the image needs %.2f GB but %s holds %.2f GB: use a bigger card",
                 isize / 1e9, d->path, d->size / 1e9);
        img_close(m);
        return -1;
    }
    if (ef_unmount_drive(d, err, errn)) { img_close(m); return -1; }
    int fd = ef_open_drive_write(d, err, errn);
    if (fd < 0) { img_close(m); return -1; }

    unsigned char *buf = ef_alloc_aligned(ALIGN, CHUNK);
    if (!buf) {
        snprintf(err, errn, "out of memory");
        ef_dev_close(fd); img_close(m);
        return -1;
    }
    sha256_ctx c;
    sha256_init(&c);
    uint64_t written = 0, since_sync = 0;
    int rc = 0;
    for (;;) {
        if (cancelled(o)) { snprintf(err, errn, "stopped: the card is only partly written and won't start"); rc = -1; break; }
        long k = img_read(m, buf, CHUNK, err, errn);
        if (k < 0) { rc = -1; break; }
        if (k == 0) break;
        if (written + (uint64_t)k > d->size) {
            snprintf(err, errn, "the image is bigger than %s (%.2f GB): use a bigger card", d->path, d->size / 1e9);
            rc = -1;
            break;
        }
        if (ef_dev_write(fd, buf, (size_t)k) != k) {
            snprintf(err, errn, "writing to %s failed at %.1f MB: %s", d->path, written / 1e6,
                     errno == ENOSPC ? "the card is full (image too big)" :
                     errno == EIO ? "I/O error (the card or reader may be failing, or it was removed)" :
                     strerror(errno));
            rc = -1;
            break;
        }
        sha256_update(&c, buf, (size_t)k);
        written += (uint64_t)k;
        since_sync += (uint64_t)k;
        if (since_sync >= SYNC_EVERY) {
            if (ef_finish_drive(fd, err, errn)) { rc = -1; break; }
            since_sync = 0;
        }
        if (isize) report(o, EF_WRITING, written, isize, written);
        else report(o, EF_WRITING, img_file_pos(m), img_file_size(m), written);
    }
    img_close(m);
    ef_free_aligned(buf);
    if (rc == 0) {
        report(o, EF_SYNCING, written, written, written);
        rc = ef_finish_drive(fd, err, errn);
    }
    ef_dev_close(fd);
    if (rc) return rc;
    if (written == 0) { snprintf(err, errn, "the image is empty"); return -1; }
    if (isize && written != isize) {
        snprintf(err, errn, "the image held %llu bytes, %llu expected", (unsigned long long)written,
                 (unsigned long long)isize);
        return -1;
    }
    uint8_t dg[32];
    sha256_final(&c, dg);
    sha256_hex(dg, r->sha256);
    r->written = written;
    if (o->verify) {
        if (verify(d, written, r->sha256, o, err, errn)) return -1;
        r->verified = 1;
    }
    ef_reread_partitions(d->path);
    return 0;
}
