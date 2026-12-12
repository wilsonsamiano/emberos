/*
 * GOG, Epic and Amazon games on a computer: the ones installed through the
 * Heroic Games Launcher, and GOG's own Linux installers (~/GOG Games). Like
 * steam.h, each installed game becomes a small file in the games folder:
 *   heroic/<Title>.heroic   "<runner>/<appName>", started as heroic://launch/...
 *   gog/<Title>.gog         the path of the game's start.sh
 * Box art: Heroic's cover picture, fetched once in the background (curl).
 *
 * Heroic's files (read only), in ~/.config/heroic or the Flatpak's config:
 *   gog_store/installed.json              {"installed":[{"appName","install_path","platform"}]}
 *   legendaryConfig/legendary/installed.json  {"<appName>":{"app_name","title","install_path"}}
 *   nile_config/nile/installed.json       [{"id","path"}]
 *   sideload_apps/library.json            {"games":[{"app_name","title","is_installed"}]}
 *   store_cache/{gog,legendary,nile}_library.json, gog_store/library.json
 *                                          titles and art: {"app_name","title","art_square"}
 * These formats are Heroic's own and not documented; checked against Heroic
 * 2.x and ludusavi's reader (Dec 2026).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_HEROIC_H
#define EMBER_HEROIC_H

#include <sys/wait.h>

/* ---------- a small JSON reader: each object's own text and true/false/number fields ---------- */
#define HJ_MAXF 24
typedef struct { const char *k[HJ_MAXF]; char *v[HJ_MAXF]; int n; } HjObj;
typedef void (*hj_cb)(const HjObj *o, void *ctx);
typedef struct { const char *p, *end; hj_cb cb; void *ctx; int depth; } Hj;

static void hj_ws(Hj *j) { while (j->p < j->end && strchr(" \t\r\n", *j->p)) j->p++; }

/* a string at j->p (after the quote): unescaped into a new buffer, or NULL */
static char *hj_str(Hj *j) {
    size_t cap = 64, n = 0;
    char *s = malloc(cap);
    if (!s) return NULL;
    while (j->p < j->end && *j->p != '"') {
        char c = *j->p++;
        if (c == '\\' && j->p < j->end) {
            c = *j->p++;
            switch (c) {
            case 'n': c = '\n'; break;
            case 't': c = '\t'; break;
            case 'r': case 'b': case 'f': c = ' '; break;
            case 'u': {             /* \uXXXX: as UTF-8 (pairs of surrogates are rare in titles: '?') */
                unsigned u = 0;
                for (int i = 0; i < 4 && j->p < j->end; i++) {
                    char h = *j->p++;
                    u = u * 16 + (unsigned)(isdigit((unsigned char)h) ? h - '0' : (tolower((unsigned char)h) - 'a' + 10) & 15);
                }
                char b[4];
                int k = 0;
                if (u >= 0xd800 && u < 0xe000) b[k++] = '?';
                else if (u < 0x80) b[k++] = (char)u;
                else if (u < 0x800) { b[k++] = (char)(0xc0 | u >> 6); b[k++] = (char)(0x80 | (u & 63)); }
                else { b[k++] = (char)(0xe0 | u >> 12); b[k++] = (char)(0x80 | ((u >> 6) & 63)); b[k++] = (char)(0x80 | (u & 63)); }
                for (int i = 0; i < k; i++) {
                    if (n + 2 > cap) { char *t = realloc(s, cap *= 2); if (!t) { free(s); return NULL; } s = t; }
                    s[n++] = b[i];
                }
                continue;
            }
            default: break;          /* \" \\ \/ */
            }
        }
        if (n + 2 > cap) { char *t = realloc(s, cap *= 2); if (!t) { free(s); return NULL; } s = t; }
        s[n++] = c;
    }
    if (j->p < j->end) j->p++;
    s[n] = 0;
    return s;
}

static int hj_value(Hj *j, char **scalar);
static void hj_object(Hj *j) {
    HjObj o = {.n = 0};
    char *keys[HJ_MAXF];
    int nk = 0;
    j->depth++;
    for (;;) {
        hj_ws(j);
        if (j->p >= j->end) break;
        if (*j->p == '}') { j->p++; break; }
        if (*j->p == ',') { j->p++; continue; }
        if (*j->p != '"') { j->p = j->end; break; }   /* not JSON: stop */
        j->p++;
        char *k = hj_str(j), *v = NULL;
        hj_ws(j);
        if (j->p < j->end && *j->p == ':') j->p++;
        if (!hj_value(j, &v) || !k) { free(k); free(v); continue; }
        if (v && o.n < HJ_MAXF) { keys[nk++] = k; o.k[o.n] = k; o.v[o.n++] = v; }
        else { free(k); free(v); }
    }
    if (j->cb) j->cb(&o, j->ctx);
    for (int i = 0; i < o.n; i++) free(o.v[i]);
    for (int i = 0; i < nk; i++) free(keys[i]);
    j->depth--;
}
/* one value; text, numbers and true/false come back in *scalar */
static int hj_value(Hj *j, char **scalar) {
    *scalar = NULL;
    hj_ws(j);
    if (j->p >= j->end || j->depth > 64) return 0;
    char c = *j->p;
    if (c == '{') { j->p++; hj_object(j); return 1; }
    if (c == '[') {
        j->p++;
        for (;;) {
            hj_ws(j);
            if (j->p >= j->end) return 0;
            if (*j->p == ']') { j->p++; return 1; }
            if (*j->p == ',') { j->p++; continue; }
            char *v;
            j->depth++;
            int ok = hj_value(j, &v);
            j->depth--;
            free(v);
            if (!ok) return 0;
        }
    }
    if (c == '"') { j->p++; *scalar = hj_str(j); return *scalar != NULL; }
    const char *b = j->p;
    while (j->p < j->end && !strchr(",}] \t\r\n", *j->p)) j->p++;
    if (j->p == b) { j->p++; return 0; }
    *scalar = strndup(b, (size_t)(j->p - b));
    return 1;
}
/* every object in the file, innermost first */
static int hj_file(const char *path, hj_cb cb, void *ctx) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len <= 0 || len > 64L << 20) { fclose(f); return 0; }
    char *buf = malloc((size_t)len);
    if (!buf) { fclose(f); return 0; }
    size_t got = fread(buf, 1, (size_t)len, f);
    fclose(f);
    Hj j = {buf, buf + got, cb, ctx, 0};
    char *v;
    while (j.p < j.end) { if (!hj_value(&j, &v)) j.p = j.end; free(v); }
    free(buf);
    return 1;
}
static const char *hj_get(const HjObj *o, const char *k) {
    for (int i = 0; i < o->n; i++) if (!strcmp(o->k[i], k)) return o->v[i];
    return NULL;
}

/* ---------- Heroic ---------- */
#define HR_MAX 512
typedef struct { char runner[12], app[96], title[128], art[256]; } HrGame;
typedef struct { HrGame *g; int n; const char *runner; } HrList;

static HrGame *hr_find(HrList *l, const char *runner, const char *app) {
    for (int i = 0; i < l->n; i++)
        if (!strcmp(l->g[i].app, app) && (!runner || !strcmp(l->g[i].runner, runner))) return &l->g[i];
    return NULL;
}
static HrGame *hr_add(HrList *l, const char *runner, const char *app) {
    HrGame *g = hr_find(l, runner, app);
    if (g || l->n == HR_MAX || !app[0] || strpbrk(app, "/ \n")) return g;
    g = &l->g[l->n++];
    memset(g, 0, sizeof *g);
    snprintf(g->runner, sizeof g->runner, "%s", runner);
    snprintf(g->app, sizeof g->app, "%s", app);
    return g;
}
/* the installed lists */
static void hr_gog_installed(const HjObj *o, void *ctx) {
    const char *a = hj_get(o, "appName"), *p = hj_get(o, "install_path");
    if (a && p) hr_add(ctx, "gog", a);
}
static void hr_legendary_installed(const HjObj *o, void *ctx) {
    const char *a = hj_get(o, "app_name"), *p = hj_get(o, "install_path"), *t = hj_get(o, "title");
    const char *dlc = hj_get(o, "is_dlc");
    if (!a || !p || (dlc && !strcmp(dlc, "true"))) return;
    HrGame *g = hr_add(ctx, "legendary", a);
    if (g && t && !g->title[0]) snprintf(g->title, sizeof g->title, "%s", t);
}
static void hr_nile_installed(const HjObj *o, void *ctx) {
    const char *a = hj_get(o, "id"), *p = hj_get(o, "path");
    if (a && p) hr_add(ctx, "nile", a);
}
static void hr_sideload(const HjObj *o, void *ctx) {
    const char *a = hj_get(o, "app_name"), *t = hj_get(o, "title"), *i = hj_get(o, "is_installed");
    const char *art = hj_get(o, "art_square");
    if (!a || !t || (i && strcmp(i, "true"))) return;
    HrGame *g = hr_add(ctx, "sideload", a);
    if (!g) return;
    snprintf(g->title, sizeof g->title, "%s", t);
    if (art && !strncmp(art, "http", 4)) snprintf(g->art, sizeof g->art, "%s", art);
}
/* titles and covers from Heroic's library caches, for the installed ones */
static void hr_library(const HjObj *o, void *ctx) {
    HrList *l = ctx;
    const char *a = hj_get(o, "app_name"), *t = hj_get(o, "title");
    const char *art = hj_get(o, "art_square");
    if (!art) art = hj_get(o, "art_cover");
    HrGame *g = a ? hr_find(l, l->runner, a) : NULL;
    if (!g) return;
    if (t && !g->title[0]) snprintf(g->title, sizeof g->title, "%s", t);
    if (art && !g->art[0] && !strncmp(art, "http", 4)) snprintf(g->art, sizeof g->art, "%s", art);
}

static int hr_root(char *out, size_t n) {
    const char *home = env_or("HOME", "/tmp"), *x = getenv("XDG_CONFIG_HOME");
    char c[3][PATH_LEN];
    if (x && *x) snprintf(c[0], sizeof c[0], "%s/heroic", x);
    else snprintf(c[0], sizeof c[0], "%s/.config/heroic", home);
    snprintf(c[1], sizeof c[1], "%s/.config/heroic", home);
    snprintf(c[2], sizeof c[2], "%s/.var/app/com.heroicgameslauncher.hgl/config/heroic", home);
    for (int i = 0; i < 3; i++) {
        char t[PATH_LEN + 32];
        snprintf(t, sizeof t, "%s/store_cache", c[i]);
        if (file_exists(t) || (snprintf(t, sizeof t, "%s/gog_store", c[i]), file_exists(t))) { snprintf(out, n, "%s", c[i]); return 1; }
    }
    return 0;
}

/* covers not there yet: fetched one after another by a child of its own, so
   the launcher doesn't wait (and doesn't care if there is no network) */
typedef struct { char url[256], dest[PATH_LEN + 160]; } HrArt;
static void hr_fetch_art(HrArt *a, int n) {
    char curl[PATH_LEN];
    if (n == 0 || !dk_in_path("curl", curl, sizeof curl)) return;
    pid_t pid = fork();
    if (pid != 0) { if (pid > 0) waitpid(pid, NULL, 0); return; }
    if (fork() != 0) _exit(0);      /* the grandchild does it; nobody waits for it */
    setsid();
    int nul = open("/dev/null", O_RDWR);
    if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); }
    for (int i = 0; i < n; i++) {
        char part[PATH_LEN + 170];
        snprintf(part, sizeof part, "%s.part", a[i].dest);
        pid_t c = fork();
        if (c == 0) {
            char *argv[] = {curl, "-sfL", "--max-time", "30", "-o", part, a[i].url, NULL};
            execv(curl, argv);
            _exit(127);
        }
        int st = 1;
        if (c > 0) waitpid(c, &st, 0);
        if (WIFEXITED(st) && WEXITSTATUS(st) == 0) rename(part, a[i].dest);
        else unlink(part);
    }
    _exit(0);
}

/* a game file for each installed game, once (renamed or deleted ones stay as
   the user left them) */
static void dk_heroic_scan(void) {
    char root[PATH_LEN], p[PATH_LEN + 96];
    if (!hr_root(root, sizeof root)) return;
    HrList l = {calloc(HR_MAX, sizeof(HrGame)), 0, NULL};
    if (!l.g) return;
    snprintf(p, sizeof p, "%s/gog_store/installed.json", root);
    hj_file(p, hr_gog_installed, &l);
    snprintf(p, sizeof p, "%s/legendaryConfig/legendary/installed.json", root);
    hj_file(p, hr_legendary_installed, &l);
    snprintf(p, sizeof p, "%s/nile_config/nile/installed.json", root);
    hj_file(p, hr_nile_installed, &l);
    snprintf(p, sizeof p, "%s/sideload_apps/library.json", root);
    hj_file(p, hr_sideload, &l);
    static const char *LIB[][2] = {
        {"gog", "store_cache/gog_library.json"}, {"gog", "gog_store/library.json"},
        {"legendary", "store_cache/legendary_library.json"}, {"nile", "store_cache/nile_library.json"},
    };
    for (size_t i = 0; i < sizeof LIB / sizeof *LIB; i++) {
        l.runner = LIB[i][0];
        snprintf(p, sizeof p, "%s/%s", root, LIB[i][1]);
        hj_file(p, hr_library, &l);
    }
    if (l.n == 0) { free(l.g); return; }

    char dir[PATH_LEN + 16], art[PATH_LEN + 32];
    snprintf(dir, sizeof dir, "%s/heroic", dk_roms_dir);
    snprintf(art, sizeof art, "%s/boxart/heroic", dk_data_dir);
    dk_mkdirs(dir);
    dk_mkdirs(art);
    HrArt *fetch = calloc((size_t)l.n, sizeof *fetch);
    int nf = 0;
    for (int i = 0; i < l.n; i++) {
        HrGame *g = &l.g[i];
        char clean[128], file[PATH_LEN + 160];
        steam_clean_name(g->title[0] ? g->title : g->app, clean, sizeof clean);
        snprintf(file, sizeof file, "%s/%s.heroic", dir, clean);
        if (access(file, F_OK) != 0) {
            FILE *f = fopen(file, "w");
            if (f) { fprintf(f, "%s/%s\n", g->runner, g->app); fclose(f); }
        }
        if (fetch && g->art[0]) {
            snprintf(fetch[nf].dest, sizeof fetch[nf].dest, "%s/%s.jpg", art, clean);
            if (access(fetch[nf].dest, F_OK) != 0) { snprintf(fetch[nf].url, sizeof fetch[nf].url, "%s", g->art); nf++; }
        }
    }
    if (fetch) { hr_fetch_art(fetch, nf); free(fetch); }
    free(l.g);
}

/* ---------- GOG's own Linux installers: ~/GOG Games/<game>/start.sh ---------- */
static void dk_gog_scan(void) {
    char base[PATH_LEN], dir[PATH_LEN + 16];
    snprintf(base, sizeof base, "%s/GOG Games", env_or("HOME", "/tmp"));
    DIR *d = opendir(base);
    if (!d) return;
    snprintf(dir, sizeof dir, "%s/gog", dk_roms_dir);
    struct dirent *e;
    int made = 0;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char start[PATH_LEN * 2], info[PATH_LEN * 2], name[128] = "", clean[128], file[PATH_LEN + 160];
        snprintf(start, sizeof start, "%s/%s/start.sh", base, e->d_name);
        if (access(start, R_OK) != 0) continue;
        /* the installer's gameinfo: the game's name on its first line */
        snprintf(info, sizeof info, "%s/%s/gameinfo", base, e->d_name);
        read_line(info, name, sizeof name);
        trim(name);
        steam_clean_name(name[0] ? name : e->d_name, clean, sizeof clean);
        if (!made) { dk_mkdirs(dir); made = 1; }
        snprintf(file, sizeof file, "%s/%s.gog", dir, clean);
        if (access(file, F_OK) == 0) continue;
        FILE *f = fopen(file, "w");
        if (f) { fprintf(f, "%s\n", start); fclose(f); }
    }
    closedir(d);
}

#endif /* EMBER_HEROIC_H */
