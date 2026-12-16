/*
 * ember-romcheck: checks your games. Started by the launcher (Settings >
 * Library > BIOS & game check > Check games), in the background.
 *
 *   ember-romcheck LIST STATUS RESULTS DATDIR
 *
 * LIST (written by the launcher, tab separated, one per line):
 *   S <system id> <DAT name> <extensions> <display name>
 *   D <system id> <a folder of that system's games>
 *   G <system id> <a game Ember lists>
 *
 * Cartridge games are hashed (CRC32; a zip's own CRC of the game inside) and
 * looked up in the No-Intro list libretro keeps (libretro-database,
 * metadat/no-intro/<DAT name>.dat), downloaded once into DATDIR. Copier and
 * emulator headers (iNES, Lynx, 7800, FDS, SNES 512-byte) are tried with and
 * without; N64 byte orders are put right first. Disc images are not hashed
 * (minutes per game on a handheld): their files are checked instead (every
 * track a .cue/.gdi/.m3u names is there, CHD/PBP/CSO/ISO headers, tracks not
 * cut short). Files in the games folders that Ember can't open are listed too.
 *
 * RESULTS: "<system id> TAB <path> TAB <state> TAB <detail> TAB <size> TAB <mtime>"
 *   good       in the No-Intro list (detail: its name there)
 *   unknown    not in it: a hack, translation, homebrew, prototype or bad dump
 *   bad        broken: empty, cut short, wrong header, missing tracks (detail: what)
 *   intact     disc image whose files are all there (not hashed)
 *   unchecked  arcade sets and 7z: nothing to check them against here
 *   nodat      the list couldn't be downloaded (no Wi-Fi)
 *   unsupported  a file in a games folder Ember doesn't open (detail: why)
 * Unchanged files (same size and time) keep the last run's answer.
 *
 * STATUS: "dats a/b", "running a/b name", "done n good unknown bad unsupported"
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <stdint.h>
#include <time.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#ifdef _WIN32
#include <direct.h>
#define mkdir(p, m) _mkdir(p)
#else
#include <sys/resource.h>
#endif
#ifdef __linux__
#include <sys/syscall.h>
#endif
#include "hashes.h"

#define PATH_LEN 2048
#define MAX_SYS 128

typedef struct { char id[32], dat[128], exts[160], name[64]; int ngames, done; } Sys;
static Sys sys[MAX_SYS];
static int nsys;

typedef struct { int sys; char *path; } Game;
static Game *games;
static int ngames, cap_games;

typedef struct { int sys; char *dir; } Dir;
static Dir *dirs;
static int ndirs, cap_dirs;

/* the last run, to skip files that haven't changed */
typedef struct { char *path, *state, *detail; long long size, mtime; } Old;
static Old *olds;
static int nolds;

static char status_path[PATH_LEN];

static void status(const char *fmt, ...) {
    char buf[1024], tmp[PATH_LEN + 8];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    snprintf(tmp, sizeof tmp, "%s.tmp", status_path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%s\n", buf);
    fclose(f);
#ifdef _WIN32
    remove(status_path);
#endif
    rename(tmp, status_path);
}

static int find_sys(const char *id) {
    for (int i = 0; i < nsys; i++) if (!strcmp(sys[i].id, id)) return i;
    return -1;
}

static const char *ext_of(const char *p) {
    const char *sl = strrchr(p, '/'), *dot = strrchr(p, '.');
    return dot && (!sl || dot > sl) ? dot + 1 : "";
}

static int ext_in(const char *list, const char *ext) {
    char k[40];
    snprintf(k, sizeof k, " %s ", ext);
    for (char *c = k; *c; c++) *c = (char)tolower((unsigned char)*c);
    return ext[0] && strstr(list, k) != NULL;
}

static int is_arcade(const Sys *s) {
    return !strcmp(s->id, "fbneo") || !strcmp(s->id, "mame") || !strcmp(s->id, "neogeo") || !strcmp(s->id, "naomi") ||
           !strcmp(s->id, "ports") || !strcmp(s->id, "pcports");
}

static int disc_ext(const char *e) {
    static const char *d[] = {"cue", "chd", "gdi", "cdi", "iso", "cso", "zso", "pbp", "m3u", "rvz", "gcz", "wbfs", "wia", "ciso", "gcm", NULL};
    for (int i = 0; d[i]; i++) if (!strcasecmp(e, d[i])) return 1;
    return 0;
}

static void read_list(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[PATH_LEN * 2];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *t[6] = {0};
        int n = 0;
        for (char *p = line; p && n < 6; n++) {
            t[n] = p;
            p = strchr(p, '\t');
            if (p) *p++ = 0;
        }
        if (n >= 4 && t[0][0] == 'S' && nsys < MAX_SYS) {
            Sys *s = &sys[nsys++];
            memset(s, 0, sizeof *s);
            snprintf(s->id, sizeof s->id, "%s", t[1]);
            snprintf(s->dat, sizeof s->dat, "%s", t[2]);
            snprintf(s->exts, sizeof s->exts, " %s ", t[3]);
            snprintf(s->name, sizeof s->name, "%s", n > 4 ? t[4] : t[1]);
        } else if (n >= 3 && (t[0][0] == 'G' || t[0][0] == 'D')) {
            int k = find_sys(t[1]);
            if (k < 0) continue;
            if (t[0][0] == 'G') {
                if (ngames == cap_games) { cap_games = cap_games ? cap_games * 2 : 1024; games = realloc(games, (size_t)cap_games * sizeof *games); }
                games[ngames].sys = k;
                games[ngames++].path = strdup(t[2]);
                sys[k].ngames++;
            } else {
                if (ndirs == cap_dirs) { cap_dirs = cap_dirs ? cap_dirs * 2 : 64; dirs = realloc(dirs, (size_t)cap_dirs * sizeof *dirs); }
                dirs[ndirs].sys = k;
                dirs[ndirs++].dir = strdup(t[2]);
            }
        }
    }
    fclose(f);
}

static int cmp_old(const void *a, const void *b) { return strcmp(((const Old *)a)->path, ((const Old *)b)->path); }

static void read_old(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[PATH_LEN * 2];
    int cap = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *t[6] = {0};
        int n = 0;
        for (char *p = line; p && n < 6; n++) { t[n] = p; p = strchr(p, '\t'); if (p) *p++ = 0; }
        if (n < 6 || !strcmp(t[2], "nodat") || !strcmp(t[2], "unsupported")) continue;
        if (nolds == cap) { cap = cap ? cap * 2 : 1024; olds = realloc(olds, (size_t)cap * sizeof *olds); }
        olds[nolds].path = strdup(t[1]);
        olds[nolds].state = strdup(t[2]);
        olds[nolds].detail = strdup(t[3]);
        olds[nolds].size = atoll(t[4]);
        olds[nolds++].mtime = atoll(t[5]);
    }
    fclose(f);
    if (nolds) qsort(olds, (size_t)nolds, sizeof *olds, cmp_old);
}

/* ---------- the No-Intro list ---------- */
typedef struct { uint32_t crc; long long size; char *name; } DatRom;
static DatRom *dat;
static int ndat;

static int cmp_dat(const void *a, const void *b) {
    uint32_t x = ((const DatRom *)a)->crc, y = ((const DatRom *)b)->crc;
    return x < y ? -1 : x > y;
}

static void dat_free(void) {
    for (int i = 0; i < ndat; i++) free(dat[i].name);
    free(dat);
    dat = NULL;
    ndat = 0;
}

/* clrmamepro format: game ( name "X" ... rom ( name "X.ext" size N crc HEX ... ) ) */
static int dat_load(const char *path) {
    dat_free();
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[4096], game[512] = "";
    int cap = 0, in_game = 0;
    while (fgets(line, sizeof line, f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (!strncmp(p, "game (", 6)) { in_game = 1; game[0] = 0; continue; }
        if (in_game && !strncmp(p, "name \"", 6) && !game[0]) {
            char *e = strchr(p + 6, '"');
            if (e) snprintf(game, sizeof game, "%.*s", (int)(e - p - 6), p + 6);
            continue;
        }
        if (!in_game || strncmp(p, "rom (", 5)) continue;
        char *sz = strstr(p, " size "), *crc = strstr(p, " crc ");
        if (!sz || !crc) continue;
        if (ndat == cap) { cap = cap ? cap * 2 : 4096; dat = realloc(dat, (size_t)cap * sizeof *dat); }
        dat[ndat].size = atoll(sz + 6);
        dat[ndat].crc = (uint32_t)strtoul(crc + 5, NULL, 16);
        dat[ndat++].name = strdup(game);
    }
    fclose(f);
    if (ndat) qsort(dat, (size_t)ndat, sizeof *dat, cmp_dat);
    return ndat > 0;
}

static const DatRom *dat_find(uint32_t crc, long long size) {
    int lo = 0, hi = ndat - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (dat[mid].crc < crc) lo = mid + 1;
        else if (dat[mid].crc > crc) hi = mid - 1;
        else {
            while (mid > 0 && dat[mid - 1].crc == crc) mid--;
            for (; mid < ndat && dat[mid].crc == crc; mid++)
                if (size < 0 || dat[mid].size == size) return &dat[mid];
            return NULL;
        }
    }
    return NULL;
}

static void urlenc(const char *in, char *out, size_t n) {
    size_t o = 0;
    for (const unsigned char *p = (const unsigned char *)in; *p && o + 4 < n; p++) {
        if (isalnum(*p) || strchr("-._~", *p)) out[o++] = (char)*p;
        else o += (size_t)snprintf(out + o, n - o, "%%%02X", *p);
    }
    out[o] = 0;
}

/* DATDIR/<name>.dat, downloaded when missing or older than 120 days */
static int dat_get(const char *datdir, const char *name, char *path, size_t n) {
    snprintf(path, n, "%s/%s.dat", datdir, name);
    struct stat st;
    int have = stat(path, &st) == 0 && st.st_size > 1000;
    if (have && time(NULL) - st.st_mtime < 120L * 24 * 3600) return 1;
    if (getenv("EMBER_ROMCHECK_OFFLINE")) return have;
    char enc[512], cmd[PATH_LEN * 3], tmp[PATH_LEN + 8];
    urlenc(name, enc, sizeof enc);
    snprintf(tmp, sizeof tmp, "%s.part", path);
    const char *base = getenv("EMBER_DAT_URL");
    snprintf(cmd, sizeof cmd, "curl -fsL --connect-timeout 8 --max-time 180 -o \"%s\" \"%s/%s.dat\"", tmp,
             base ? base : "https://raw.githubusercontent.com/libretro/libretro-database/master/metadat/no-intro", enc);
    if (system(cmd) == 0 && stat(tmp, &st) == 0 && st.st_size > 1000) {
#ifdef _WIN32
        remove(path);
#endif
        rename(tmp, path);
        return 1;
    }
    remove(tmp);
    return have;
}

/* ---------- one cartridge game ---------- */
static int read_at(FILE *f, long off, unsigned char *b, size_t n) {
    return fseek(f, off, SEEK_SET) == 0 && fread(b, 1, n, f) == n;
}

/* a zip's games: the CRC and size of each file inside with one of exts
   (from its central directory, no unpacking). Returns how many, -1 damaged */
static int zip_entries(const char *path, const char *exts, uint32_t *crcs, long long *sizes, char names[][256], int max) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return -1; }
    long len = ftell(f);
    long back = len < 65557 ? len : 65557;
    unsigned char *tail = malloc((size_t)back);
    if (!tail || !read_at(f, len - back, tail, (size_t)back)) { free(tail); fclose(f); return -1; }
    long eocd = -1;
    for (long i = back - 22; i >= 0; i--)
        if (tail[i] == 'P' && tail[i + 1] == 'K' && tail[i + 2] == 5 && tail[i + 3] == 6) { eocd = i; break; }
    if (eocd < 0) { free(tail); fclose(f); return -1; }
    unsigned char *e = tail + eocd;
    unsigned entries = e[10] | e[11] << 8;
    unsigned long cd_size = (unsigned long)e[12] | (unsigned long)e[13] << 8 | (unsigned long)e[14] << 16 | (unsigned long)e[15] << 24;
    unsigned long cd_off = (unsigned long)e[16] | (unsigned long)e[17] << 8 | (unsigned long)e[18] << 16 | (unsigned long)e[19] << 24;
    free(tail);
    if (cd_off + cd_size > (unsigned long)len || cd_size > 64UL * 1024 * 1024) { fclose(f); return -1; }
    unsigned char *cd = malloc(cd_size ? cd_size : 1);
    if (!cd || (cd_size && !read_at(f, (long)cd_off, cd, cd_size))) { free(cd); fclose(f); return -1; }
    fclose(f);
    int n = 0, any = 0;
    unsigned long o = 0;
    for (unsigned i = 0; i < entries && o + 46 <= cd_size; i++) {
        unsigned char *h = cd + o;
        if (h[0] != 'P' || h[1] != 'K' || h[2] != 1 || h[3] != 2) { free(cd); return -1; }
        uint32_t crc = (uint32_t)h[16] | (uint32_t)h[17] << 8 | (uint32_t)h[18] << 16 | (uint32_t)h[19] << 24;
        long long usize = (long long)((uint32_t)h[24] | (uint32_t)h[25] << 8 | (uint32_t)h[26] << 16 | (uint32_t)h[27] << 24);
        unsigned nl = h[28] | h[29] << 8, xl = h[30] | h[31] << 8, cl = h[32] | h[33] << 8;
        char name[256];
        snprintf(name, sizeof name, "%.*s", (int)(nl < 255 ? nl : 255), (const char *)h + 46);
        o += 46 + nl + xl + cl;
        if (!usize) continue;              /* folders */
        any++;
        if (!ext_in(exts, ext_of(name)) || n >= max) continue;
        crcs[n] = crc;
        sizes[n] = usize;
        snprintf(names[n], 256, "%s", name);
        n++;
    }
    free(cd);
    return any ? n : -2;                   /* -2: an empty zip */
}

/* header a copier or emulator put before the game (the No-Intro list may
   have the game without it) */
static long header_len(const Sys *s, const unsigned char *h, size_t hn, long long size, const char *ext) {
    if (hn >= 4 && !memcmp(h, "NES\x1a", 4)) return 16;
    if (hn >= 4 && !memcmp(h, "FDS\x1a", 4)) return 16;
    if (hn >= 4 && !memcmp(h, "LYNX", 4)) return 64;
    if (hn >= 10 && !memcmp(h + 1, "ATARI7800", 9)) return 128;
    if ((!strcmp(s->id, "snes") || !strcasecmp(ext, "smc")) && size % 1024 == 512) return 512;
    return 0;
}

/* the ways a game can look broken, from its first bytes (NULL: looks right) */
static const char *header_problem(const Sys *s, const char *ext, const unsigned char *h, size_t hn, long long size) {
    if (!strcmp(s->id, "nes") && !strcasecmp(ext, "nes") && (hn < 16 || memcmp(h, "NES\x1a", 4)))
        return "Not an NES game: its iNES header is missing";
    if ((!strcmp(s->id, "gb") || !strcmp(s->id, "gbc")) && (!strcasecmp(ext, "gb") || !strcasecmp(ext, "gbc"))) {
        if (size < 0x8000 || hn < 0x150) return "Too small to be a Game Boy game: cut short";
        unsigned char x = 0;
        for (int i = 0x134; i <= 0x14C; i++) x = (unsigned char)(x - h[i] - 1);
        if (x != h[0x14D]) return "Its header checksum is wrong: damaged, or a hack";
    }
    if (!strcmp(s->id, "gba") && !strcasecmp(ext, "gba")) {
        if (hn < 0xC0) return "Too small to be a GBA game: cut short";
        unsigned char c = 0;
        for (int i = 0xA0; i <= 0xBC; i++) c = (unsigned char)(c - h[i]);
        c = (unsigned char)(c - 0x19);
        if (c != h[0xBD]) return "Its header checksum is wrong: damaged, or a hack";
    }
    if (!strcmp(s->id, "n64") && strcasecmp(ext, "zip") && strcasecmp(ext, "7z")) {
        static const unsigned char z[4] = {0x80, 0x37, 0x12, 0x40}, v[4] = {0x37, 0x80, 0x40, 0x12}, n[4] = {0x40, 0x12, 0x37, 0x80};
        if (hn < 4 || (memcmp(h, z, 4) && memcmp(h, v, 4) && memcmp(h, n, 4))) return "Not an N64 game: its header is wrong";
        if (size % (1024 * 1024) && size % (512 * 1024)) return "Odd size for an N64 game: likely cut short";
    }
    return NULL;
}

/* N64: .v64 swaps each 2 bytes, .n64 reverses each 4: back to the .z64 order the list uses */
static void n64_fix(unsigned char *b, size_t n, int order) {
    if (order == 1) for (size_t i = 0; i + 1 < n; i += 2) { unsigned char t = b[i]; b[i] = b[i + 1]; b[i + 1] = t; }
    if (order == 2) for (size_t i = 0; i + 3 < n; i += 4) {
        unsigned char t = b[i]; b[i] = b[i + 3]; b[i + 3] = t;
        t = b[i + 1]; b[i + 1] = b[i + 2]; b[i + 2] = t;
    }
}

static void check_cart(const Sys *s, const char *path, long long size, int have_dat, char *state, char *detail, size_t dn) {
    const char *ext = ext_of(path);
    if (!strcasecmp(ext, "7z")) {
        FILE *f = fopen(path, "rb");
        unsigned char m[6] = {0};
        int ok = f && fread(m, 1, 6, f) == 6 && !memcmp(m, "7z\xBC\xAF\x27\x1C", 6);
        if (f) fclose(f);
        if (!ok) { strcpy(state, "bad"); snprintf(detail, dn, "Not a 7z archive: damaged or misnamed"); }
        else { strcpy(state, "unchecked"); snprintf(detail, dn, "7z files can't be checked here: zip them, or unpack them, to check"); }
        return;
    }
    if (!strcasecmp(ext, "zip")) {
        uint32_t crcs[16];
        long long sizes[16];
        char names[16][256];
        int n = zip_entries(path, s->exts, crcs, sizes, names, 16);
        if (n == -1) { strcpy(state, "bad"); snprintf(detail, dn, "The zip is damaged or cut short"); return; }
        if (n == -2) { strcpy(state, "bad"); snprintf(detail, dn, "The zip is empty"); return; }
        if (n == 0) { strcpy(state, "bad"); snprintf(detail, dn, "No %s game inside the zip", s->name); return; }
        if (!have_dat) { strcpy(state, "nodat"); detail[0] = 0; return; }
        for (int i = 0; i < n; i++) {
            const DatRom *d = dat_find(crcs[i], sizes[i]);
            if (d) { strcpy(state, "good"); snprintf(detail, dn, "%s", d->name); return; }
        }
        strcpy(state, "unknown");
        snprintf(detail, dn, "%s", "Not in the No-Intro list: a hack, translation, homebrew or bad dump");
        return;
    }
    FILE *f = fopen(path, "rb");
    if (!f) { strcpy(state, "bad"); snprintf(detail, dn, "Can't be read"); return; }
    static unsigned char buf[1 << 20];
    size_t hn = fread(buf, 1, sizeof buf, f);
    const char *prob = header_problem(s, ext, buf, hn, size);
    long hdr = header_len(s, buf, hn, size, ext);
    int order = 0;
    if (!strcmp(s->id, "n64") && hn >= 4) order = buf[0] == 0x37 ? 1 : buf[0] == 0x40 ? 2 : 0;
    if (!have_dat) {
        fclose(f);
        if (prob) { strcpy(state, "bad"); snprintf(detail, dn, "%s", prob); }
        else { strcpy(state, "nodat"); detail[0] = 0; }
        return;
    }
    uint32_t full = 0, skip = 0;
    long long off = 0;
    while (hn > 0) {
        n64_fix(buf, hn, order);
        full = eh_crc32(full, buf, hn);
        if (hdr && off + (long long)hn > hdr) {
            long from = off >= hdr ? 0 : (long)(hdr - off);
            skip = eh_crc32(skip, buf + from, hn - (size_t)from);
        }
        off += (long long)hn;
        hn = fread(buf, 1, sizeof buf, f);
    }
    fclose(f);
    const DatRom *d = dat_find(full, size);
    if (!d && hdr) d = dat_find(skip, size - hdr);
    if (d && prob && !strcmp(s->id, "nes")) {     /* the right game, but emulators need the header */
        strcpy(state, "bad");
        snprintf(detail, dn, "%s (it is %s)", prob, d->name);
        return;
    }
    if (d) { strcpy(state, "good"); snprintf(detail, dn, "%s", d->name); return; }
    if (prob) { strcpy(state, "bad"); snprintf(detail, dn, "%s", prob); return; }
    strcpy(state, "unknown");
    snprintf(detail, dn, "%s", "Not in the No-Intro list: a hack, translation, homebrew or bad dump");
}

/* ---------- one disc game: are all its files there? ---------- */
static void dir_of(const char *p, char *out, size_t n) {
    snprintf(out, n, "%s", p);
    char *sl = strrchr(out, '/');
    if (sl) *sl = 0; else snprintf(out, n, ".");
}

/* "name" from a cue/gdi/m3u line, relative to dir; 0 if missing (miss: the name) */
static int file_there(const char *dir, const char *name, long long *size, char *other, size_t on) {
    char p[PATH_LEN * 2];
    if (name[0] == '/') snprintf(p, sizeof p, "%s", name); else snprintf(p, sizeof p, "%s/%s", dir, name);
    struct stat st;
    if (stat(p, &st) == 0) { if (size) *size = (long long)st.st_size; return 1; }
    /* another letter case: works on Windows, not on the handheld */
    if (other) {
        other[0] = 0;
        char d2[PATH_LEN * 2];
        dir_of(p, d2, sizeof d2);
        const char *b = strrchr(p, '/');
        b = b ? b + 1 : p;
        DIR *dd = opendir(d2);
        struct dirent *e;
        while (dd && (e = readdir(dd))) if (!strcasecmp(e->d_name, b)) { snprintf(other, on, "%s", e->d_name); break; }
        if (dd) closedir(dd);
    }
    return 0;
}

static int check_cue(const char *path, char *detail, size_t dn) {
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(detail, dn, "Can't be read"); return 0; }
    char dir[PATH_LEN], line[PATH_LEN];
    dir_of(path, dir, sizeof dir);
    int files = 0, ok = 1, binary = 0;
    while (ok && fgets(line, sizeof line, f)) {
        char *p = line;
        while (isspace((unsigned char)*p)) p++;
        if (strncasecmp(p, "FILE", 4)) continue;
        files++;
        char name[PATH_LEN] = "";
        char *q = strchr(p, '"');
        if (q) { char *e = strchr(q + 1, '"'); if (e) snprintf(name, sizeof name, "%.*s", (int)(e - q - 1), q + 1); }
        else sscanf(p + 4, " %2047s", name);
        binary = strstr(p, "BINARY") != NULL;
        long long sz = 0;
        char other[256];
        if (!file_there(dir, name, &sz, other, sizeof other)) {
            if (other[0]) snprintf(detail, dn, "Wants \"%s\", the file is \"%s\": rename it", name, other);
            else snprintf(detail, dn, "Missing track: %s", name);
            ok = 0;
        } else if (binary && sz % 2352 && sz % 2048) { snprintf(detail, dn, "Track cut short: %s", name); ok = 0; }
    }
    fclose(f);
    if (ok && !files) { snprintf(detail, dn, "The .cue lists no tracks"); ok = 0; }
    return ok;
}

static int check_gdi(const char *path, char *detail, size_t dn) {
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(detail, dn, "Can't be read"); return 0; }
    char dir[PATH_LEN], line[PATH_LEN];
    dir_of(path, dir, sizeof dir);
    int tracks = 0, ok = 1, first = 1;
    while (ok && fgets(line, sizeof line, f)) {
        if (first) { first = 0; continue; }   /* the track count */
        int no, lba, type, ssize;
        char name[PATH_LEN] = "";
        char *q = strchr(line, '"');
        if (q) { char *e = strchr(q + 1, '"'); if (e) snprintf(name, sizeof name, "%.*s", (int)(e - q - 1), q + 1); }
        else if (sscanf(line, "%d %d %d %d %2047s", &no, &lba, &type, &ssize, name) < 5) continue;
        if (!name[0]) continue;
        tracks++;
        char other[256];
        if (!file_there(dir, name, NULL, other, sizeof other)) {
            if (other[0]) snprintf(detail, dn, "Wants \"%s\", the file is \"%s\": rename it", name, other);
            else snprintf(detail, dn, "Missing track: %s", name);
            ok = 0;
        }
    }
    fclose(f);
    if (ok && !tracks) { snprintf(detail, dn, "The .gdi lists no tracks"); ok = 0; }
    return ok;
}

static int check_m3u(const char *path, char *detail, size_t dn) {
    FILE *f = fopen(path, "r");
    if (!f) { snprintf(detail, dn, "Can't be read"); return 0; }
    char dir[PATH_LEN], line[PATH_LEN];
    dir_of(path, dir, sizeof dir);
    int discs = 0, ok = 1;
    while (ok && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *p = line;
        while (isspace((unsigned char)*p)) p++;
        if (!*p || *p == '#') continue;
        discs++;
        char other[256];
        if (!file_there(dir, p, NULL, other, sizeof other)) {
            if (other[0]) snprintf(detail, dn, "Wants \"%s\", the file is \"%s\": rename it", p, other);
            else snprintf(detail, dn, "Missing disc: %s", p);
            ok = 0;
        }
    }
    fclose(f);
    if (ok && !discs) { snprintf(detail, dn, "The .m3u lists no discs"); ok = 0; }
    return ok;
}

static void check_disc(const Sys *s, const char *path, long long size, char *state, char *detail, size_t dn) {
    const char *ext = ext_of(path);
    int ok = 1;
    detail[0] = 0;
    if (!strcasecmp(ext, "cue")) ok = check_cue(path, detail, dn);
    else if (!strcasecmp(ext, "gdi")) ok = check_gdi(path, detail, dn);
    else if (!strcasecmp(ext, "m3u")) ok = check_m3u(path, detail, dn);
    else {
        FILE *f = fopen(path, "rb");
        unsigned char h[0x8010];
        size_t hn = f ? fread(h, 1, sizeof h, f) : 0;
        if (f) fclose(f);
        if (!f) { ok = 0; snprintf(detail, dn, "Can't be read"); }
        else if (!strcasecmp(ext, "chd") && (hn < 16 || memcmp(h, "MComprHD", 8))) { ok = 0; snprintf(detail, dn, "Not a CHD file: damaged or misnamed"); }
        else if (!strcasecmp(ext, "chd")) {
            unsigned hl = (unsigned)h[8] << 24 | (unsigned)h[9] << 16 | (unsigned)h[10] << 8 | h[11];
            if (size < (long long)hl + 4096) { ok = 0; snprintf(detail, dn, "The CHD is cut short"); }
        }
        else if (!strcasecmp(ext, "pbp") && (hn < 4 || memcmp(h, "\0PBP", 4))) { ok = 0; snprintf(detail, dn, "Not a PBP file: damaged or misnamed"); }
        else if (!strcasecmp(ext, "cso") && (hn < 4 || memcmp(h, "CISO", 4))) { ok = 0; snprintf(detail, dn, "Not a CSO file: damaged or misnamed"); }
        else if (!strcasecmp(ext, "iso") && (!strcmp(s->id, "psp") || !strcmp(s->id, "ps2"))) {
            if (hn < 0x8006 || memcmp(h + 0x8001, "CD001", 5)) { ok = 0; snprintf(detail, dn, "Not a disc image: damaged or misnamed"); }
            else if (size % 2048) { ok = 0; snprintf(detail, dn, "The ISO is cut short"); }
        }
    }
    if (ok) { strcpy(state, "intact"); snprintf(detail, dn, "All its files are there (disc images aren't hashed)"); }
    else strcpy(state, "bad");
}

/* ---------- files in games folders Ember doesn't open ---------- */
static int harmless(const char *ext) {
    static const char *h[] = {"txt", "nfo", "xml", "png", "jpg", "jpeg", "gif", "bmp", "webp", "mp4", "mkv", "avi", "pdf", "srm", "sav", "state",
                              "auto", "cfg", "opt", "rtc", "ini", "md", "db", "json", "sub", "sbi", "dat", "ccd", "html", "htm", "url", "ips",
                              "bps", "ups", "xdelta", "lnk", "ds_store", "rmp", "mcr", "mcd", "nv", "eep", "fla", "sh", "log", "sfv", "md5",
                              "sha1", "crc", "eport", "keep", "dsv", "bak", "orig", "lst", NULL};
    for (int i = 0; h[i]; i++) if (!strcasecmp(ext, h[i])) return 1;
    return 0;
}

static int media_dir(const char *n) {
    static const char *skip[] = {"images", "videos", "manuals", "media", "downloaded_images", "boxart", "snap", "titles", "covers",
                                 "marquees", "wheel", "screenshots", "PortMaster", "saves", "states", NULL};
    for (int i = 0; skip[i]; i++) if (!strcasecmp(n, skip[i])) return 1;
    return 0;
}

static char **refs;
static int nrefs, cap_refs;

/* every file a .cue/.gdi/.m3u/.ccd in dir names (the tracks beside it are fine) */
static void collect_refs(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        const char *x = ext_of(e->d_name);
        if (strcasecmp(x, "cue") && strcasecmp(x, "gdi") && strcasecmp(x, "m3u") && strcasecmp(x, "ccd")) continue;
        char p[PATH_LEN * 2], line[PATH_LEN];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (!strcasecmp(x, "ccd")) {          /* CloneCD: name.img, name.sub beside it */
            char b[PATH_LEN * 2];
            snprintf(b, sizeof b, "%s/%.*s.img", dir, (int)(strlen(e->d_name) - 4), e->d_name);
            if (nrefs == cap_refs) { cap_refs = cap_refs ? cap_refs * 2 : 256; refs = realloc(refs, (size_t)cap_refs * sizeof *refs); }
            for (char *c = b; *c; c++) *c = (char)tolower((unsigned char)*c);
            refs[nrefs++] = strdup(b);
            continue;
        }
        FILE *f = fopen(p, "r");
        if (!f) continue;
        while (fgets(line, sizeof line, f)) {
            char name[PATH_LEN] = "";
            char *q = strchr(line, '"');
            if (q) { char *en = strchr(q + 1, '"'); if (en) snprintf(name, sizeof name, "%.*s", (int)(en - q - 1), q + 1); }
            else {
                line[strcspn(line, "\r\n")] = 0;
                char *t = line;
                while (isspace((unsigned char)*t)) t++;
                if (!strcasecmp(x, "m3u")) snprintf(name, sizeof name, "%s", t);
                else {
                    int a, b2, c, dd;
                    if (!strcasecmp(x, "gdi") && sscanf(t, "%d %d %d %d %2047s", &a, &b2, &c, &dd, name) < 5) name[0] = 0;
                    if (!strcasecmp(x, "cue") && !strncasecmp(t, "FILE", 4)) sscanf(t + 4, " %2047s", name);
                }
            }
            if (!name[0] || name[0] == '#') continue;
            char full[PATH_LEN * 3];
            snprintf(full, sizeof full, "%s/%s", dir, name);
            for (char *c = full; *c; c++) *c = (char)tolower((unsigned char)*c);
            if (nrefs == cap_refs) { cap_refs = cap_refs ? cap_refs * 2 : 256; refs = realloc(refs, (size_t)cap_refs * sizeof *refs); }
            refs[nrefs++] = strdup(full);
        }
        fclose(f);
    }
    closedir(d);
}

static int referenced(const char *p) {
    char k[PATH_LEN * 2];
    snprintf(k, sizeof k, "%s", p);
    for (char *c = k; *c; c++) *c = (char)tolower((unsigned char)*c);
    for (int i = 0; i < nrefs; i++) if (!strcmp(refs[i], k)) return 1;
    return 0;
}

static int nunsup;
static void unsupported_in(FILE *out, const Sys *s, const char *dir, int depth) {
    collect_refs(dir);
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    int disc_sys = strstr(s->exts, " cue ") || strstr(s->exts, " chd ") || strstr(s->exts, " iso ");
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_LEN * 2];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) {
            if (depth < 2 && !media_dir(e->d_name) && !strstr(s->exts, " sh ")) unsupported_in(out, s, p, depth + 1);
            continue;
        }
        const char *x = ext_of(e->d_name);
        if (ext_in(s->exts, x) || harmless(x) || referenced(p)) continue;
        if (!strcasecmp(e->d_name, "neogeo.zip") || !strcasecmp(e->d_name, "gamelist.xml")) continue;
        char why[300];
        if (disc_sys && (!strcasecmp(x, "bin") || !strcasecmp(x, "img")))
            snprintf(why, sizeof why, "A disc track with no .cue file: add one, or convert the game to .chd");
        else if (disc_sys && !strcasecmp(x, "iso"))
            snprintf(why, sizeof why, "%s games can't be .iso here: convert to .chd, or add a .cue", s->name);
        else if (disc_sys && (!strcasecmp(x, "zip") || !strcasecmp(x, "7z")))
            snprintf(why, sizeof why, "Zipped disc images can't be played: unzip it");
        else if (!strcasecmp(x, "rar")) snprintf(why, sizeof why, "RAR archives can't be played: unpack it, or make it a zip");
        else if (!x[0]) snprintf(why, sizeof why, "A file with no extension: Ember can't tell what it is");
        else snprintf(why, sizeof why, "Ember doesn't open .%s files for %s", x, s->name);
        fprintf(out, "%s\t%s\tunsupported\t%s\t%lld\t%lld\n", s->id, p, why, (long long)st.st_size, (long long)st.st_mtime);
        nunsup++;
    }
    closedir(d);
}

int main(int argc, char **argv) {
    if (argc < 5) {
        fprintf(stderr, "usage: ember-romcheck LIST STATUS RESULTS DATDIR\n");
        return 2;
    }
    snprintf(status_path, sizeof status_path, "%s", argv[2]);
    const char *results = argv[3], *datdir = argv[4];
    /* the menus and games come first: this runs only on what's left of the
       CPU and the card (6,000 games read in full take a while) */
#ifndef _WIN32
    if (setpriority(PRIO_PROCESS, 0, 19) != 0) { /* still works, just not as gently */ }
#endif
#if defined(__linux__) && defined(SYS_ioprio_set)
    syscall(SYS_ioprio_set, 1 /* IOPRIO_WHO_PROCESS */, 0, 3 << 13 /* IOPRIO_CLASS_IDLE */);
#endif
    status("starting");
    read_list(argv[1]);
    read_old(results);
    mkdir(datdir, 0755);
    char tmp[PATH_LEN + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", results);
    read_old(tmp);                   /* a run that was stopped part way: carry on where it was */
    FILE *out = fopen(tmp, "w");
    if (!out) { status("error write"); return 1; }

    /* which lists are needed, and get them first (needs Wi-Fi once) */
    int want[MAX_SYS] = {0}, nwant = 0, got = 0;
    for (int i = 0; i < nsys; i++) {
        want[i] = sys[i].dat[0] && strcmp(sys[i].dat, "-") && !is_arcade(&sys[i]);
        if (want[i]) {
            int carts = 0;
            for (int g = 0; g < ngames && !carts; g++) carts = games[g].sys == i && !disc_ext(ext_of(games[g].path));
            want[i] = carts;
        }
        nwant += want[i];
    }
    int have_dat[MAX_SYS] = {0};
    for (int i = 0; i < nsys; i++) {
        if (!want[i]) continue;
        status("dats %d/%d %s", got, nwant, sys[i].name);
        char p[PATH_LEN];
        have_dat[i] = dat_get(datdir, sys[i].dat, p, sizeof p);
        got++;
    }

    int total = ngames, done = 0, good = 0, unknown = 0, bad = 0;
    for (int i = 0; i < nsys; i++) {
        char dp[PATH_LEN];
        int loaded = 0;
        for (int g = 0; g < ngames; g++) {
            if (games[g].sys != i) continue;
            const char *path = games[g].path;
            const char *b = strrchr(path, '/');
            if (done % 10 == 0) status("running %d/%d %s", done, total, b ? b + 1 : path);   /* (a file write per game adds up) */
            done++;
            struct stat st;
            char state[16] = "", detail[600] = "";
            if (stat(path, &st) != 0) continue;
            if (S_ISDIR(st.st_mode)) continue;               /* a folder that is the game (PC) */
            long long size = (long long)st.st_size, mt = (long long)st.st_mtime;
            Old key = {(char *)path, NULL, NULL, 0, 0};
            Old *o = nolds ? bsearch(&key, olds, (size_t)nolds, sizeof *olds, cmp_old) : NULL;
            if (o && o->size == size && o->mtime == mt) {
                snprintf(state, sizeof state, "%s", o->state);
                snprintf(detail, sizeof detail, "%s", o->detail);
            } else if (size == 0) {
                strcpy(state, "bad");
                snprintf(detail, sizeof detail, "The file is empty (0 bytes)");
            } else if (disc_ext(ext_of(path))) {
                check_disc(&sys[i], path, size, state, detail, sizeof detail);
            } else if (is_arcade(&sys[i])) {
                if (!strcasecmp(ext_of(path), "zip")) {
                    uint32_t c[1]; long long s1[1]; char nm[1][256];
                    int n = zip_entries(path, " ", c, s1, nm, 1);
                    if (n == -1) { strcpy(state, "bad"); snprintf(detail, sizeof detail, "The zip is damaged or cut short"); }
                    else if (n == -2) { strcpy(state, "bad"); snprintf(detail, sizeof detail, "The zip is empty"); }
                }
                if (!state[0]) { strcpy(state, "unchecked"); snprintf(detail, sizeof detail, "Arcade sets depend on the emulator's version: not checked"); }
            } else {
                if (want[i] && have_dat[i] && !loaded) {
                    snprintf(dp, sizeof dp, "%s/%s.dat", datdir, sys[i].dat);
                    loaded = dat_load(dp) ? 1 : -1;
                }
                check_cart(&sys[i], path, size, loaded == 1, state, detail, sizeof detail);
            }
            if (!state[0]) continue;
            good += !strcmp(state, "good");
            unknown += !strcmp(state, "unknown");
            bad += !strcmp(state, "bad");
            fprintf(out, "%s\t%s\t%s\t%s\t%lld\t%lld\n", sys[i].id, path, state, detail, size, mt);
            if (done % 50 == 0) fflush(out);     /* stopped now, the next run starts from here */
        }
        if (loaded) dat_free();
    }
    for (int k = 0; k < ndirs; k++) unsupported_in(out, &sys[dirs[k].sys], dirs[k].dir, 0);
    fclose(out);
#ifdef _WIN32
    remove(results);
#endif
    rename(tmp, results);
    int missing = 0;
    for (int i = 0; i < nsys; i++) missing += want[i] && !have_dat[i];
    status("done %d %d %d %d %d %d", total, good, unknown, bad, nunsup, missing);
    return 0;
}
