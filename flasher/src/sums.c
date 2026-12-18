/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _FILE_OFFSET_BITS 64
#include "sums.h"
#include "sha256.h"
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *base(const char *p) {
    const char *b = p;
    for (; *p; p++) if (*p == '/' || *p == '\\') b = p + 1;
    return b;
}

int sums_lookup(const char *sums_path, const char *file, char out[65]) {
    FILE *f = fopen(sums_path, "r");
    if (!f) return -1;
    const char *want = base(file);
    char line[1024];
    int found = 0;
    while (!found && fgets(line, sizeof line, f)) {
        /* "<64 hex>  name" or "<64 hex> *name" (binary mode) */
        char *p = line;
        int i = 0;
        for (; i < 64 && isxdigit((unsigned char)p[i]); i++) {}
        if (i != 64 || (p[64] != ' ' && p[64] != '\t')) continue;
        char *name = p + 64;
        while (*name == ' ' || *name == '\t') name++;
        if (*name == '*') name++;
        name[strcspn(name, "\r\n")] = 0;
        if (strcmp(base(name), want)) continue;
        for (i = 0; i < 64; i++) out[i] = (char)tolower((unsigned char)p[i]);
        out[64] = 0;
        found = 1;
    }
    fclose(f);
    return found;
}

int sha256_file(const char *path, char out[65], void (*progress)(uint64_t, uint64_t, void *), void *ud,
                char *err, size_t errn) {
    FILE *f = fopen(path, "rb");
    if (!f) { snprintf(err, errn, "%s: %s", path, strerror(errno)); return -1; }
    struct stat st;
    uint64_t total = fstat(fileno(f), &st) == 0 ? (uint64_t)st.st_size : 0, done = 0;
    size_t bs = 4 << 20;
    unsigned char *buf = malloc(bs);
    if (!buf) { fclose(f); snprintf(err, errn, "out of memory"); return -1; }
    sha256_ctx c;
    sha256_init(&c);
    size_t k;
    while ((k = fread(buf, 1, bs, f)) > 0) {
        sha256_update(&c, buf, k);
        done += k;
        if (progress) progress(done, total, ud);
    }
    int bad = ferror(f);
    free(buf);
    fclose(f);
    if (bad) { snprintf(err, errn, "%s: read error", path); return -1; }
    uint8_t d[32];
    sha256_final(&c, d);
    sha256_hex(d, out);
    return 0;
}

int sums_check_local(const char *image, const char *sums_path, char *used, size_t usedn,
                     void (*progress)(uint64_t, uint64_t, void *), void *ud, char *err, size_t errn) {
    char spath[4096], want[65], got[65];
    if (sums_path) snprintf(spath, sizeof spath, "%s", sums_path);
    else {
        snprintf(spath, sizeof spath, "%s", image);
        char *s = strrchr(spath, '/');
        if (s) snprintf(s + 1, sizeof spath - (size_t)(s + 1 - spath), "SHA256SUMS");
        else snprintf(spath, sizeof spath, "SHA256SUMS");
    }
    if (used) snprintf(used, usedn, "%s", spath);
    int f = sums_lookup(spath, image, want);
    if (f < 0 && sums_path) { snprintf(err, errn, "can't read %s", spath); return -1; }
    if (f <= 0) {
        if (sums_path) { snprintf(err, errn, "%s isn't listed in %s", base(image), spath); return -1; }
        return 0;
    }
    if (sha256_file(image, got, progress, ud, err, errn)) return -1;
    if (strcmp(got, want)) {
        snprintf(err, errn, "the image doesn't match SHA256SUMS: %s is damaged or not the released one", base(image));
        return -1;
    }
    return 1;
}
