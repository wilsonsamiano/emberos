/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include "fetch.h"
#include "platform.h"
#include "sums.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static int curl(const char *url, const char *dest, int show_progress) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        if (show_progress)
            execlp("curl", "curl", "-fL", "--retry", "3", "--progress-bar", "-H", "User-Agent: ember-flasher",
                   "-o", dest, url, (char *)NULL);
        else
            execlp("curl", "curl", "-fsSL", "--retry", "3", "-H", "User-Agent: ember-flasher",
                   "-H", "Accept: application/vnd.github+json", "-o", dest, url, (char *)NULL);
        _exit(127);
    }
    if (pid < 0) return -1;
    int st;
    while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* a download the caller shows progress for, by watching the file grow;
 * -2 when cancelled */
static int curl_watched(const char *url, const char *dest, uint64_t total, const fetch_opts *o) {
    fflush(NULL);
    pid_t pid = fork();
    if (pid == 0) {
        execlp("curl", "curl", "-fsSL", "--retry", "3", "-H", "User-Agent: ember-flasher", "-o", dest, url,
               (char *)NULL);
        _exit(127);
    }
    if (pid < 0) return -1;
    int st;
    for (;;) {
        pid_t w = waitpid(pid, &st, WNOHANG);
        if (w == pid) break;
        if (w < 0 && errno != EINTR) return -1;
        if (o->cancel && *o->cancel) {
            kill(pid, SIGTERM);
            while (waitpid(pid, &st, 0) < 0 && errno == EINTR) {}
            return -2;
        }
        struct stat sb;
        if (o->progress && stat(dest, &sb) == 0) o->progress(FETCH_DOWNLOADING, (uint64_t)sb.st_size, total, o->ud);
        struct timespec t = {0, 100 * 1000 * 1000};
        nanosleep(&t, NULL);
    }
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static char *slurp(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    rewind(f);
    char *s = n >= 0 ? malloc((size_t)n + 1) : NULL;
    if (s) { s[fread(s, 1, (size_t)n, f)] = 0; }
    fclose(f);
    return s;
}

/* A release as far as we care: its tag and its download links, in the order
 * GitHub lists them. Found by walking the JSON's strings and keeping the
 * values of "tag_name" and "browser_download_url" keys. */
typedef struct { char tag[128]; char *urls[256]; uint64_t sizes[256]; int n; } release;

static char *json_string(const char **pp) {
    const char *p = *pp + 1;
    size_t cap = 64, n = 0;
    char *o = malloc(cap);
    if (!o) return NULL;
    for (; *p && *p != '"'; p++) {
        char ch = *p;
        if (ch == '\\' && p[1]) {
            p++;
            ch = *p == 'n' ? '\n' : *p == 't' ? '\t' : *p == 'u' ? '?' : *p;
            if (*p == 'u') for (int i = 0; i < 4 && isxdigit((unsigned char)p[1]); i++) p++;
        }
        if (n + 2 > cap) { char *t = realloc(o, cap *= 2); if (!t) { free(o); return NULL; } o = t; }
        o[n++] = ch;
    }
    o[n] = 0;
    *pp = *p ? p + 1 : p;
    return o;
}

static int parse_releases(const char *json, release *out, int max) {
    int n = -1;
    uint64_t size = 0;     /* an asset's "size" comes before its download link */
    const char *p = json;
    while (*p) {
        if (*p != '"') { p++; continue; }
        char *key = json_string(&p);
        if (!key) break;
        const char *q = p;
        while (isspace((unsigned char)*q)) q++;
        if (*q != ':') { free(key); continue; }   /* a value, not a key */
        q++;
        while (isspace((unsigned char)*q)) q++;
        if (*q != '"') {
            if (!strcmp(key, "size") && isdigit((unsigned char)*q)) size = strtoull(q, NULL, 10);
            free(key);
            p = q;
            continue;
        }
        p = q;
        char *val = json_string(&p);
        if (!val) { free(key); break; }
        if (!strcmp(key, "tag_name")) {
            if (n + 1 >= max) { free(key); free(val); break; }
            n++;
            memset(&out[n], 0, sizeof out[n]);
            snprintf(out[n].tag, sizeof out[n].tag, "%s", val);
            free(val);
        } else if (!strcmp(key, "browser_download_url") && n >= 0 && out[n].n < 256) {
            out[n].sizes[out[n].n] = size;
            out[n].urls[out[n].n++] = val;
            size = 0;
        } else free(val);
        free(key);
    }
    return n + 1;
}

static void free_releases(release *r, int n) {
    for (int i = 0; i < n; i++) for (int j = 0; j < r[i].n; j++) free(r[i].urls[j]);
}

static const char *base(const char *u) {
    const char *s = strrchr(u, '/');
    return s ? s + 1 : u;
}

/* "emberos-rg34xx-2026.12.11-0822.img.xz" -> model "rg34xx": the model is
 * everything before the dash that starts the date */
static int image_model(const char *name, char *model, size_t n) {
    size_t l = strlen(name);
    if (strncmp(name, "emberos-", 8) || l < 16 || strcmp(name + l - 7, ".img.xz")) return 0;
    const char *s = name + 8;
    for (const char *d = s; *d; d++)
        if (*d == '-' && isdigit((unsigned char)d[1]) && isdigit((unsigned char)d[2]) &&
            isdigit((unsigned char)d[3]) && isdigit((unsigned char)d[4]) && d[5] == '.') {
            snprintf(model, n, "%.*s", (int)(d - s), s);
            return 1;
        }
    return 0;
}

static int get_releases(const char *tag, release *r, int max, char *err, size_t errn) {
    char dir[PATH_MAX], path[PATH_MAX + 32], url[512];
    if (ef_cache_dir(dir, sizeof dir)) { snprintf(err, errn, "no cache folder (HOME isn't set)"); return -1; }
    snprintf(path, sizeof path, "%s/releases.json", dir);
    if (tag) snprintf(url, sizeof url, "https://api.github.com/repos/" EF_REPO "/releases/tags/%s", tag);
    else snprintf(url, sizeof url, "https://api.github.com/repos/" EF_REPO "/releases?per_page=30");
    int c = curl(url, path, 0);
    if (c) {
        snprintf(err, errn, c == 127 ? "downloading needs the curl program: install it"
                 : tag ? "can't get release %s from GitHub (check the name and your connection)"
                 : "can't reach GitHub (check your connection)", tag);
        return -1;
    }
    char *json = slurp(path);
    if (!json) { snprintf(err, errn, "can't read %s", path); return -1; }
    int n = parse_releases(json, r, max);
    free(json);
    return n;
}

int fetch_models(const char *tag, fetch_model *out, int max, char *err, size_t errn) {
    static release r[32];
    int n = get_releases(tag, r, 32, err, errn);
    if (n < 0) return -1;
    int k = 0;
    for (int i = 0; i < n && !k; i++)      /* the newest release that has images */
        for (int j = 0; j < r[i].n && k < max; j++) {
            fetch_model *m = &out[k];
            if (!image_model(base(r[i].urls[j]), m->model, sizeof m->model)) continue;
            snprintf(m->file, sizeof m->file, "%s", base(r[i].urls[j]));
            snprintf(m->tag, sizeof m->tag, "%s", r[i].tag);
            m->size = r[i].sizes[j];
            k++;
        }
    free_releases(r, n);
    if (!k) { snprintf(err, errn, "no card images found in %s", tag ? tag : "the releases"); return -1; }
    return k;
}

int fetch_list_models(const char *tag, char *err, size_t errn) {
    static fetch_model m[64];
    int n = fetch_models(tag, m, 64, err, errn);
    if (n < 0) return -1;
    printf("Images in %s:\n", m[0].tag);
    for (int i = 0; i < n; i++) printf("  %-24s %s\n", m[i].model, m[i].file);
    return 0;
}

typedef struct { const fetch_opts *o; } hash_ud;

static void hash_progress(uint64_t done, uint64_t total, void *ud) {
    const fetch_opts *o = ((hash_ud *)ud)->o;
    if (o && o->progress) o->progress(FETCH_CHECKING, done, total, o->ud);
    else if (total && isatty(2)) fprintf(stderr, "\rChecking download  %3d%%", (int)(done * 100 / total));
}

static int check_file(const char *path, const char *want, const fetch_opts *o, char *err, size_t errn) {
    char got[65];
    hash_ud h = {o};
    if (sha256_file(path, got, hash_progress, &h, err, errn)) return -1;
    if ((!o || !o->progress) && isatty(2)) fprintf(stderr, "\r%30s\r", "");
    return strcmp(got, want) ? 1 : 0;
}

int fetch_image(const char *model, const char *tag, char *out, size_t outn, char *err, size_t errn) {
    return fetch_image_opts(model, tag, NULL, out, outn, err, errn);
}

int fetch_image_opts(const char *model, const char *tag, const fetch_opts *o, char *out, size_t outn,
                     char *err, size_t errn) {
    static release r[32];
    int quiet = o && o->quiet;
    uint64_t isize = 0;
    int n = get_releases(tag, r, 32, err, errn);
    if (n < 0) return -1;
    const char *img = NULL, *sums = NULL, *rtag = NULL;
    for (int i = 0; i < n && !img; i++) {
        const char *s = NULL, *m = NULL;
        for (int j = 0; j < r[i].n; j++) {
            char mm[64];
            if (!strcmp(base(r[i].urls[j]), "SHA256SUMS")) s = r[i].urls[j];
            else if (image_model(base(r[i].urls[j]), mm, sizeof mm) && !strcmp(mm, model)) m = r[i].urls[j];
        }
        if (m) {
            img = m; sums = s; rtag = r[i].tag;
            for (int j = 0; j < r[i].n; j++) if (r[i].urls[j] == m) isize = r[i].sizes[j];
        }
    }
    int rc = -1;
    if (!img) {
        snprintf(err, errn, "no %s image in %s (see: ember-flasher models)", model, tag ? tag : "the recent releases");
        goto out;
    }
    if (!sums) { snprintf(err, errn, "release %s has no SHA256SUMS, so its image can't be checked", rtag); goto out; }

    char dir[PATH_MAX], rdir[PATH_MAX + 130], spath[PATH_MAX + 160], part[PATH_MAX + 300], want[65];
    ef_cache_dir(dir, sizeof dir);
    snprintf(rdir, sizeof rdir, "%s/%s", dir, rtag);
    for (char *c = rdir + strlen(dir) + 1; *c; c++) if (*c == '/') *c = '_';
    mkdir(rdir, 0755);
    snprintf(spath, sizeof spath, "%s/SHA256SUMS", rdir);
    if (curl(sums, spath, 0)) { snprintf(err, errn, "can't download SHA256SUMS of %s", rtag); goto out; }
    if (sums_lookup(spath, base(img), want) != 1) {
        snprintf(err, errn, "%s isn't listed in the release's SHA256SUMS", base(img));
        goto out;
    }
    snprintf(out, outn, "%s/%s", rdir, base(img));
    if (!quiet) printf("Ember OS %s for %s: %s\n", rtag, model, base(img));
    if (access(out, R_OK) == 0) {
        int c = check_file(out, want, o, err, errn);
        if (c < 0) goto out;
        if (c == 0) { if (!quiet) printf("Already downloaded and checked.\n"); rc = 0; goto out; }
        unlink(out);
    }
    snprintf(part, sizeof part, "%s.part", out);
    int dl = o && o->progress ? curl_watched(img, part, isize, o) : curl(img, part, 1);
    if (dl) {
        snprintf(err, errn, dl == -2 ? "the download was stopped" : dl == 127 ? "downloading needs the curl program: install it"
                 : "the download failed (check your connection)");
        unlink(part);
        goto out;
    }
    int c = check_file(part, want, o, err, errn);
    if (c < 0) goto out;
    if (c) {
        unlink(part);
        snprintf(err, errn, "the download doesn't match the release's SHA256SUMS: it was damaged, try again");
        goto out;
    }
    if (rename(part, out)) { snprintf(err, errn, "%s: %s", out, strerror(errno)); goto out; }
    if (!quiet) printf("Downloaded and checked against SHA256SUMS.\n");
    rc = 0;
out:
    free_releases(r, n);
    return rc;
}
