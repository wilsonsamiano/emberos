/* SHA256SUMS files, as published with every Ember OS release.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_SUMS_H
#define EF_SUMS_H
#include <stddef.h>
#include <stdint.h>

/* Looks up the file's name (without folders) in a SHA256SUMS file.
 * 1 found (hex in out), 0 not listed, -1 the sums file can't be read. */
int sums_lookup(const char *sums_path, const char *file, char out[65]);
/* SHA-256 of a whole file; progress (may be NULL) gets bytes done and total */
int sha256_file(const char *path, char out[65], void (*progress)(uint64_t, uint64_t, void *), void *ud,
                char *err, size_t errn);

/* Checks a local image against a SHA256SUMS: sums_path, or else the one in
 * the image's folder. 1 it matches, 0 there's no SHA256SUMS next to the
 * image (nothing to check against), -1 it doesn't match or can't be checked
 * (reason in err). The path checked against goes in used (may be NULL). */
int sums_check_local(const char *image, const char *sums_path, char *used, size_t usedn,
                     void (*progress)(uint64_t, uint64_t, void *), void *ud, char *err, size_t errn);

#endif
