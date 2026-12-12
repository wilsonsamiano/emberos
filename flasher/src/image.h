/* Reads a disk image as a stream of its uncompressed bytes, whatever it is
 * packed in: raw (.img), xz (.img.xz, what Ember OS releases use) or gzip.
 * The format comes from the file's first bytes, not its name.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_IMAGE_H
#define EF_IMAGE_H
#include <stddef.h>
#include <stdint.h>

typedef enum { IMG_RAW, IMG_XZ, IMG_GZIP } img_format;

typedef struct img img;

/* NULL on failure, with the reason in err */
img *img_open(const char *path, char *err, size_t errn);
img_format img_kind(const img *m);
const char *img_kind_name(const img *m);
/* uncompressed size in bytes, 0 when the format doesn't record it (gzip) */
uint64_t img_size(const img *m);
/* size of the file on disk and how much of it has been read (for progress
 * when the uncompressed size isn't known) */
uint64_t img_file_size(const img *m);
uint64_t img_file_pos(const img *m);
/* fills buf with up to n uncompressed bytes: >0 bytes read, 0 at the end,
 * -1 on a read or decompression error (reason in err) */
long img_read(img *m, void *buf, size_t n, char *err, size_t errn);
void img_close(img *m);

#endif
