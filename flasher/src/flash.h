/* Writes an image to a drive and reads it back to check it.
 * The same on every operating system; the drive access is in platform.h.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_FLASH_H
#define EF_FLASH_H
#include "platform.h"
#include <stdint.h>

typedef enum { EF_WRITING, EF_SYNCING, EF_VERIFYING } ef_stage;

typedef struct {
    ef_stage stage;
    uint64_t done, total;  /* bytes (while writing an image of unknown size:
                              compressed bytes read of the file's size) */
    uint64_t written;      /* bytes on the card so far */
} ef_progress;

typedef struct {
    void (*progress)(const ef_progress *p, void *ud);
    void *ud;
    volatile int *cancel;  /* set to stop early */
    int verify;            /* read the card back after writing */
} ef_flash_opts;

typedef struct {
    uint64_t written;
    char sha256[65];       /* of the uncompressed image as written */
    int verified;          /* 1 the card matched it */
} ef_flash_result;

/* 0 done; -1 failed or cancelled (reason in err). The drive must have been
 * checked (refused empty) by the caller. */
int ef_flash(const char *image, const ef_drive *d, const ef_flash_opts *o, ef_flash_result *r,
             char *err, size_t errn);

#endif
