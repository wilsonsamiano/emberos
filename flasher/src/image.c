/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _FILE_OFFSET_BITS 64
#include "image.h"
#include <errno.h>
#include <lzma.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#define INBUF (1 << 20)

struct img {
    FILE *f;
    img_format kind;
    uint64_t size, fsize, fpos;
    int done;
    uint8_t *in;
    lzma_stream xz;
    z_stream gz;
    int gz_live;
};

/* An xz file ends with its index, which records the uncompressed size: read
 * it so progress and the "does it fit on the card" check know it up front.
 * Handles files made of one or more concatenated streams. */
static uint64_t xz_uncompressed_size(FILE *f, uint64_t fsize) {
    uint64_t total = 0, end = fsize;
    while (end >= 2 * LZMA_STREAM_HEADER_SIZE) {
        uint8_t foot[LZMA_STREAM_HEADER_SIZE];
        lzma_stream_flags flags;
        /* streams may be followed by zero padding in multiples of 4 */
        for (;;) {
            if (end < 2 * LZMA_STREAM_HEADER_SIZE) return 0;
            if (fseeko(f, (off_t)(end - 4), SEEK_SET) || fread(foot, 1, 4, f) != 4) return 0;
            if (foot[0] | foot[1] | foot[2] | foot[3]) break;
            end -= 4;
        }
        if (fseeko(f, (off_t)(end - LZMA_STREAM_HEADER_SIZE), SEEK_SET) ||
            fread(foot, 1, sizeof foot, f) != sizeof foot ||
            lzma_stream_footer_decode(&flags, foot) != LZMA_OK)
            return 0;
        uint64_t isize = flags.backward_size;
        if (isize + 2 * LZMA_STREAM_HEADER_SIZE > end || isize > (64u << 20)) return 0;
        uint8_t *ib = malloc(isize);
        if (!ib) return 0;
        lzma_index *idx = NULL;
        uint64_t memlimit = UINT64_MAX;
        size_t pos = 0;
        int ok = !fseeko(f, (off_t)(end - LZMA_STREAM_HEADER_SIZE - isize), SEEK_SET) &&
                 fread(ib, 1, isize, f) == isize &&
                 lzma_index_buffer_decode(&idx, &memlimit, NULL, ib, &pos, isize) == LZMA_OK;
        free(ib);
        if (!ok) return 0;
        total += lzma_index_uncompressed_size(idx);
        uint64_t stream_len = lzma_index_total_size(idx) + isize + 2 * LZMA_STREAM_HEADER_SIZE;
        lzma_index_end(idx, NULL);
        if (stream_len > end) return 0;
        end -= stream_len;
        if (end == 0) return total;
    }
    return end == 0 ? total : 0;
}

img *img_open(const char *path, char *err, size_t errn) {
    img *m = calloc(1, sizeof *m);
    if (!m) { snprintf(err, errn, "out of memory"); return NULL; }
    m->f = fopen(path, "rb");
    if (!m->f) { snprintf(err, errn, "%s: %s", path, strerror(errno)); free(m); return NULL; }
    if (fseeko(m->f, 0, SEEK_END) == 0) m->fsize = (uint64_t)ftello(m->f);
    uint8_t mg[6] = {0};
    rewind(m->f);
    size_t got = fread(mg, 1, sizeof mg, m->f);
    if (got >= 6 && !memcmp(mg, "\xFD" "7zXZ\0", 6)) m->kind = IMG_XZ;
    else if (got >= 2 && mg[0] == 0x1f && mg[1] == 0x8b) m->kind = IMG_GZIP;
    else if (got >= 4 && !memcmp(mg, "\x28\xb5\x2f\xfd", 4)) {
        snprintf(err, errn, "%s is zstd-compressed, which isn't supported yet: unpack it with unzstd first", path);
        img_close(m); return NULL;
    } else if (got >= 4 && !memcmp(mg, "PK\3\4", 4)) {
        snprintf(err, errn, "%s is a zip archive: unzip it and pick the .img inside", path);
        img_close(m); return NULL;
    } else m->kind = IMG_RAW;

    if (m->kind == IMG_XZ) {
        m->size = xz_uncompressed_size(m->f, m->fsize);
        m->xz = (lzma_stream)LZMA_STREAM_INIT;
        if (lzma_stream_decoder(&m->xz, UINT64_MAX, LZMA_CONCATENATED) != LZMA_OK) {
            snprintf(err, errn, "can't start the xz decoder"); img_close(m); return NULL;
        }
    } else if (m->kind == IMG_GZIP) {
        if (inflateInit2(&m->gz, 15 + 32) != Z_OK) {
            snprintf(err, errn, "can't start the gzip decoder"); img_close(m); return NULL;
        }
        m->gz_live = 1;
    } else {
        m->size = m->fsize;
    }
    rewind(m->f);
    if (m->kind != IMG_RAW && !(m->in = malloc(INBUF))) {
        snprintf(err, errn, "out of memory"); img_close(m); return NULL;
    }
    return m;
}

img_format img_kind(const img *m) { return m->kind; }
const char *img_kind_name(const img *m) {
    return m->kind == IMG_XZ ? "xz" : m->kind == IMG_GZIP ? "gzip" : "raw";
}
uint64_t img_size(const img *m) { return m->size; }
uint64_t img_file_size(const img *m) { return m->fsize; }
uint64_t img_file_pos(const img *m) { return m->fpos; }

static long read_xz(img *m, uint8_t *buf, size_t n, char *err, size_t errn) {
    m->xz.next_out = buf;
    m->xz.avail_out = n;
    while (m->xz.avail_out) {
        lzma_action act = LZMA_RUN;
        if (m->xz.avail_in == 0) {
            size_t k = fread(m->in, 1, INBUF, m->f);
            if (ferror(m->f)) { snprintf(err, errn, "read error: %s", strerror(errno)); return -1; }
            m->fpos += k;
            m->xz.next_in = m->in;
            m->xz.avail_in = k;
            if (k == 0) act = LZMA_FINISH;
        }
        lzma_ret r = lzma_code(&m->xz, act);
        if (r == LZMA_STREAM_END) { m->done = 1; break; }
        if (r != LZMA_OK) {
            snprintf(err, errn, "%s", r == LZMA_DATA_ERROR || r == LZMA_FORMAT_ERROR
                     ? "the xz file is corrupt (download it again)"
                     : r == LZMA_BUF_ERROR ? "the xz file is cut short (download it again)"
                     : "xz decompression failed");
            return -1;
        }
    }
    return (long)(n - m->xz.avail_out);
}

static long read_gz(img *m, uint8_t *buf, size_t n, char *err, size_t errn) {
    m->gz.next_out = buf;
    m->gz.avail_out = (uInt)n;
    while (m->gz.avail_out) {
        if (m->gz.avail_in == 0) {
            size_t k = fread(m->in, 1, INBUF, m->f);
            if (ferror(m->f)) { snprintf(err, errn, "read error: %s", strerror(errno)); return -1; }
            m->fpos += k;
            if (k == 0) {
                snprintf(err, errn, "the gzip file is cut short (download it again)");
                return -1;
            }
            m->gz.next_in = m->in;
            m->gz.avail_in = (uInt)k;
        }
        int r = inflate(&m->gz, Z_NO_FLUSH);
        if (r == Z_STREAM_END) {
            /* another gzip member may follow (like "cat a.gz b.gz") */
            if (m->gz.avail_in == 0) {
                int c = fgetc(m->f);
                if (c == EOF) { m->done = 1; break; }
                ungetc(c, m->f);
            }
            inflateReset(&m->gz);
            continue;
        }
        if (r != Z_OK) {
            snprintf(err, errn, "the gzip file is corrupt (download it again)");
            return -1;
        }
    }
    return (long)(n - m->gz.avail_out);
}

long img_read(img *m, void *buf, size_t n, char *err, size_t errn) {
    if (m->done) return 0;
    if (m->kind == IMG_XZ) return read_xz(m, buf, n, err, errn);
    if (m->kind == IMG_GZIP) return read_gz(m, buf, n, err, errn);
    size_t k = fread(buf, 1, n, m->f);
    if (ferror(m->f)) { snprintf(err, errn, "read error: %s", strerror(errno)); return -1; }
    m->fpos += k;
    if (k == 0) m->done = 1;
    return (long)k;
}

void img_close(img *m) {
    if (!m) return;
    if (m->kind == IMG_XZ) lzma_end(&m->xz);
    if (m->gz_live) inflateEnd(&m->gz);
    if (m->f) fclose(m->f);
    free(m->in);
    free(m);
}
