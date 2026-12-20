/*
 * ember-scrape: downloads box art from libretro-thumbnails.
 * ember-scrape bezels: downloads bezels (the picture round the game) from
 * The Bezel Project, for the consoles and games on the card.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <time.h>
#include <stdarg.h>

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define mkdir(p, m) _mkdir(p)
#else
#include <sys/wait.h>
#endif

#define PATH_LEN 2048
#define MAX_SYSTEMS 128
#define MAX_NAMES 16
#define MAX_EXTS 32
#define MAX_GAMES 32768

static void safe_mkdir(const char *dir) {
    char p[PATH_LEN];
    snprintf(p, sizeof(p), "%s", dir);
    for (char *c = p + 1; *c; c++) {
        if (*c == '/' || *c == '\\') {
            char s = *c;
            *c = 0;
            mkdir(p, 0755);
            *c = s;
        }
    }
    mkdir(p, 0755);
}

static char g_status_path[PATH_LEN];
static void update_status(const char *fmt, ...) {
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    char tmp[PATH_LEN + 16];
    snprintf(tmp, sizeof(tmp), "%s.tmp", g_status_path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%s\n", buf);
    fclose(f);
#ifdef _WIN32
    unlink(g_status_path);
#endif
    rename(tmp, g_status_path);
}

static int is_png_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    unsigned char sig[4];
    size_t n = fread(sig, 1, 4, f);
    fclose(f);
    return n == 4 && sig[0] == 0x89 && sig[1] == 'P' && sig[2] == 'N' && sig[3] == 'G';
}

static void thumbname(const char *in, char *out, size_t n) {
    size_t j = 0;
    for (size_t i = 0; in[i] && j + 1 < n; i++) {
        char c = in[i];
        if (strchr("&*/:`<>?\\|\"", c)) c = '_';
        out[j++] = c;
    }
    out[j] = 0;
}

static void urlencode(const char *in, char *out, size_t n) {
    static const char hex[] = "0123456789ABCDEF";
    size_t j = 0;
    for (size_t i = 0; in[i] && j + 4 < n; i++) {
        unsigned char c = (unsigned char)in[i];
        if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            out[j++] = (char)c;
        } else {
            out[j++] = '%';
            out[j++] = hex[(c >> 4) & 0xF];
            out[j++] = hex[c & 0xF];
        }
    }
    out[j] = 0;
}

static void norm_title(const char *in, char *out, size_t n) {
    size_t len = 0;
    char tmp[256];
    for (size_t i = 0; in[i] && len + 1 < sizeof(tmp); i++) {
        if (in[i] == '(' || in[i] == '[') break;
        tmp[len++] = (char)tolower((unsigned char)in[i]);
    }
    tmp[len] = 0;
    char *s = tmp;
    while (*s == ' ' || *s == '\t') s++;
    if (!strncmp(s, "the ", 4)) s += 4;
    char *end = s + strlen(s);
    while (end > s && isspace((unsigned char)*(end - 1))) end--;
    *end = 0;
    if (end - s >= 5 && !strcmp(end - 5, ", the")) *(end - 5) = 0;

    size_t j = 0;
    for (size_t i = 0; s[i] && j + 1 < n; i++) {
        if (isalnum((unsigned char)s[i])) out[j++] = s[i];
    }
    out[j] = 0;
}

static int rank_title(const char *s) {
    if (strstr(s, "(USA")) return 1;
    if (strstr(s, "(World")) return 2;
    if (strstr(s, "(Europe")) return 3;
    if (strstr(s, "(Japan")) return 5;
    return 4;
}

typedef struct {
    char id[32];
    char names[MAX_NAMES][32];
    int num_names;
    char exts[MAX_EXTS][16];
    int num_exts;
    char repo[128];
} SystemDef;

static int load_systems(const char *path, SystemDef *sys, int max_sys) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[512];
    int nsys = 0;
    while (fgets(line, sizeof(line), f) && nsys < max_sys) {
        if (line[0] == '#' || line[0] == '\r' || line[0] == '\n') continue;
        char *pipe = strchr(line, '|');
        if (!pipe) continue;
        *pipe = 0;

        SystemDef *s = &sys[nsys];
        s->num_names = 0;
        s->num_exts = 0;
        s->repo[0] = 0;

        char *tok = strtok(line, " \t\r\n");
        while (tok && s->num_names < MAX_NAMES) {
            if (s->num_names == 0) snprintf(s->id, sizeof(s->id), "%s", tok);
            snprintf(s->names[s->num_names++], sizeof(s->names[0]), "%s", tok);
            tok = strtok(NULL, " \t\r\n");
        }
        if (s->num_names == 0) continue;

        char *name_col = pipe + 1;
        pipe = strchr(name_col, '|');
        if (!pipe) continue;
        *pipe = 0;

        char *exts_col = pipe + 1;
        pipe = strchr(exts_col, '|');
        if (!pipe) continue;
        *pipe = 0;

        tok = strtok(exts_col, " \t\r\n");
        while (tok && s->num_exts < MAX_EXTS) {
            snprintf(s->exts[s->num_exts++], sizeof(s->exts[0]), "%s", tok);
            tok = strtok(NULL, " \t\r\n");
        }

        char *core_col = pipe + 1;
        pipe = strchr(core_col, '|');
        char *repo_col = pipe ? pipe + 1 : NULL;
        if (repo_col) {
            while (*repo_col == ' ' || *repo_col == '\t') repo_col++;
            char *end = repo_col + strlen(repo_col);
            while (end > repo_col && isspace((unsigned char)*(end - 1))) end--;
            *end = 0;
            snprintf(s->repo, sizeof(s->repo), "%s", repo_col);
        }
        nsys++;
    }
    fclose(f);
    return nsys;
}

static void find_ci_dir(const char *base, const char *name, char *out, size_t out_len) {
    out[0] = 0;
    DIR *d = opendir(base);
    if (!d) return;
    struct dirent *de;
    while ((de = readdir(d)) != NULL) {
        if (strcasecmp(de->d_name, name) == 0) {
            snprintf(out, out_len, "%s/%s", base, de->d_name);
            break;
        }
    }
    closedir(d);
}

static int has_ext(const SystemDef *s, const char *file) {
    const char *dot = strrchr(file, '.');
    if (!dot || !dot[1]) return 0;
    const char *ext = dot + 1;
    for (int i = 0; i < s->num_exts; i++) {
        if (strcasecmp(ext, s->exts[i]) == 0) return 1;
    }
    return 0;
}

typedef struct {
    char sys_id[32];
    char repo[128];
    char label[128];
} GameJob;

static GameJob *g_jobs = NULL;
static int g_num_jobs = 0;
static int g_job_cap = 0;

static void add_job(const char *sys_id, const char *repo, const char *label) {
    for (int i = 0; i < g_num_jobs; i++) {
        if (!strcmp(g_jobs[i].sys_id, sys_id) && !strcmp(g_jobs[i].label, label)) return;
    }
    if (g_num_jobs >= g_job_cap) {
        g_job_cap = g_job_cap ? g_job_cap * 2 : 1024;
        g_jobs = realloc(g_jobs, sizeof(GameJob) * g_job_cap);
    }
    snprintf(g_jobs[g_num_jobs].sys_id, sizeof(g_jobs[0].sys_id), "%s", sys_id);
    snprintf(g_jobs[g_num_jobs].repo, sizeof(g_jobs[0].repo), "%s", repo);
    snprintf(g_jobs[g_num_jobs].label, sizeof(g_jobs[0].label), "%s", label);
    g_num_jobs++;
}

static int fetch_box(const char *repo_path, const char *name, const char *dest_part) {
    char url_name[PATH_LEN], cmd[PATH_LEN * 2];
    char cur_name[256];
    snprintf(cur_name, sizeof(cur_name), "%s", name);

    for (int hop = 0; hop < 3; hop++) {
        urlencode(cur_name, url_name, sizeof(url_name));
        snprintf(cmd, sizeof(cmd), "curl -fsL --connect-timeout 8 --max-time 60 -o \"%s\" "
                 "\"https://raw.githubusercontent.com/libretro-thumbnails/%s/master/Named_Boxarts/%s.png\"",
                 dest_part, repo_path, url_name);
        if (system(cmd) != 0) return 0;
        if (is_png_file(dest_part)) return 1;

        /* If not PNG, see if it is a short symlink pointing to another image */
        struct stat st;
        if (stat(dest_part, &st) != 0 || st.st_size >= 300 || st.st_size <= 4) return 0;
        FILE *f = fopen(dest_part, "r");
        if (!f) return 0;
        char link[300] = "";
        if (!fgets(link, sizeof(link), f)) { fclose(f); return 0; }
        fclose(f);
        char *slash = strrchr(link, '/');
        char *target = slash ? slash + 1 : link;
        char *dot = strstr(target, ".png");
        if (!dot) return 0;
        *dot = 0;
        snprintf(cur_name, sizeof(cur_name), "%s", target);
    }
    return 0;
}

static void build_index(const char *art_dir, const char *sys_id, const char *repo_path, char *index_path, size_t index_path_len) {
    snprintf(index_path, index_path_len, "%s/%s/.index", art_dir, sys_id);
    struct stat st;
    time_t now = time(NULL);
    if (stat(index_path, &st) == 0 && (now - st.st_mtime) < 7 * 86400 && st.st_size > 0) return;

    /* Fetch master tree */
    char tmp[PATH_LEN], cmd[PATH_LEN * 2];
    snprintf(tmp, sizeof(tmp), "%s.json", index_path);
    snprintf(cmd, sizeof(cmd), "curl -fsL --connect-timeout 8 --max-time 60 -o \"%s\" "
             "\"https://api.github.com/repos/libretro-thumbnails/%s/git/trees/master\"",
             tmp, repo_path);
    if (system(cmd) != 0) { unlink(tmp); return; }

    FILE *f = fopen(tmp, "r");
    if (!f) return;
    char line[512], sha[64] = "";
    int saw_named = 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, "\"Named_Boxarts\"")) saw_named = 1;
        if (saw_named && strstr(line, "\"sha\"")) {
            char *s = strchr(line, ':');
            if (s) {
                char *q1 = strchr(s, '"');
                if (q1) {
                    char *q2 = strchr(q1 + 1, '"');
                    if (q2) {
                        *q2 = 0;
                        snprintf(sha, sizeof(sha), "%s", q1 + 1);
                        break;
                    }
                }
            }
        }
    }
    fclose(f);
    unlink(tmp);
    if (!sha[0]) return;

    /* Fetch boxarts tree */
    snprintf(cmd, sizeof(cmd), "curl -fsL --connect-timeout 8 --max-time 90 -o \"%s\" "
             "\"https://api.github.com/repos/libretro-thumbnails/%s/git/trees/%s\"",
             tmp, repo_path, sha);
    if (system(cmd) != 0) { unlink(tmp); return; }

    f = fopen(tmp, "r");
    if (!f) return;
    FILE *out = fopen(index_path, "w");
    if (out) {
        while (fgets(line, sizeof(line), f)) {
            char *p = strstr(line, "\"path\": \"");
            if (p) {
                p += 9;
                char *q = strstr(p, ".png\"");
                if (q) {
                    *q = 0;
                    fprintf(out, "%s\n", p);
                }
            }
        }
        fclose(out);
    }
    fclose(f);
    unlink(tmp);
}

static int fuzzy_match(const char *index_path, const char *label, char *best_out, size_t best_len) {
    FILE *f = fopen(index_path, "r");
    if (!f) return 0;
    char norm_want[128];
    norm_title(label, norm_want, sizeof(norm_want));
    size_t wlen = strlen(norm_want);

    char line[256];
    int best_rank = 999;
    best_out[0] = 0;

    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0]) continue;
        char norm_line[128];
        norm_title(line, norm_line, sizeof(norm_line));
        int r = -1;
        if (!strcmp(norm_line, norm_want)) {
            r = rank_title(line);
        } else if (wlen >= 6 && !strncmp(norm_line, norm_want, wlen)) {
            r = 20 + (int)(strlen(norm_line) - wlen) * 2 + rank_title(line);
        }
        if (r >= 0) {
            if (strstr(line, "(Beta") || strstr(line, "(Proto") || strstr(line, "(Demo")) r += 10;
            if (r < best_rank) {
                best_rank = r;
                snprintf(best_out, best_len, "%s", line);
            }
        }
    }
    fclose(f);
    return best_out[0] != 0;
}

/* ---------- bezels from The Bezel Project (github.com/thebezelproject) ----------
   One repository per console, bezelproject-<repo>: the console's own picture
   at retroarch/overlay/<art>.png and one per game at
   retroarch/overlay/GameBezels/<dir>/<No-Intro name>.png (arcade games:
   ArcadeBezels/<rom name>.png). They go to DATA/bezels/<console>.png and
   DATA/bezels/<console>/<game file name>.png, where Ember looks for them (and
   where people can put pictures of their own). 1920x1080 with a see-through
   hole for the game. */
static void scan_games(SystemDef *sys, int nsys, const char *roots_str, int bezels);
struct BzSys { const char *id, *repo, *art, *dir; };
static const struct BzSys BZ[] = {
    {"gb", "GB", "Nintendo-Game-Boy", "GB"}, {"gbc", "GBC", "Nintendo-Game-Boy-Color", "GBC"},
    {"gba", "GBA", "Nintendo-Game-Boy-Advance", "GBA"}, {"nes", "NES", "Nintendo-Entertainment-System", "NES"},
    {"snes", "SNES", "Super-Nintendo-Entertainment-System", "SNES"}, {"md", "MegaDrive", "Sega-Mega-Drive", "MegaDrive"},
    {"sms", "MasterSystem", "Sega-Master-System", "MasterSystem"}, {"gg", "GameGear", "Sega-Game-Gear", "GameGear"},
    {"psx", "PSX", "Sony-PlayStation", "PSX"}, {"sg1000", "SG-1000", "Sega-SG-1000", "SG-1000"},
    {"segacd", "SegaCD", "Sega-CD", "SegaCD"}, {"sega32x", "Sega32X", "Sega-32X", "Sega32X"},
    {"n64", "N64", "Nintendo-64", "N64"}, {"nds", "NDS", "Nintendo-DS", "NDS"},
    {"virtualboy", "Virtualboy", "Nintendo-Virtual-Boy", "Virtualboy"}, {"dreamcast", "Dreamcast", "Dreamcast", "Dreamcast"},
    {"naomi", "Naomi", "Naomi", "Naomi"}, {"pcengine", "PCEngine", "NEC-PC-Engine", "PCEngine"},
    {"pcenginecd", "PCE-CD", "NEC-PC-Engine-CD", "PCE-CD"}, {"ngp", "NGP", "SNK-Neo-Geo-Pocket", "NGP"},
    {"ngpc", "NGPC", "SNK-Neo-Geo-Pocket-Color", "NGP"}, {"wswan", "WonderSwan", "Bandai-WonderSwan-Horizontal", "WonderSwan"},
    {"wswanc", "WonderSwanColor", "Bandai-WonderSwan\xE2\x80\x94" "Color-Horizontal", "WonderSwanColor"},
    {"atari2600", "Atari2600", "Atari-2600", "Atari2600"}, {"atari7800", "Atari7800", "Atari-7800", "Atari7800"},
    {"lynx", "AtariLynx", "Atari-Lynx-Horizontal", "AtariLynx"}, {"msx", "MSX", "Microsoft-MSX", "MSX"},
    /* arcade: games by their rom set name */
    {"fbneo", "MAME", "MAME-Horizontal", NULL}, {"mame", "MAME", "MAME-Horizontal", NULL}, {"neogeo", "MAME", "MAME-Horizontal", NULL},
};
static const struct BzSys *bz_find(const char *id) {
    for (size_t i = 0; i < sizeof BZ / sizeof *BZ; i++) if (!strcmp(BZ[i].id, id)) return &BZ[i];
    return NULL;
}

/* one file from a Bezel Project repository (path inside it, not yet encoded) */
static int bz_fetch(const char *repo, const char *path, const char *dest) {
    char enc[PATH_LEN], cmd[PATH_LEN * 2];
    size_t j = 0;
    for (const char *p = path; *p && j + 4 < sizeof enc; p++) {      /* each part encoded, slashes kept */
        char one[2] = {*p, 0}, e[8];
        if (*p == '/') { enc[j++] = '/'; continue; }
        urlencode(one, e, sizeof e);
        for (char *q = e; *q; q++) enc[j++] = *q;
    }
    enc[j] = 0;
    snprintf(cmd, sizeof cmd, "curl -fsL --connect-timeout 8 --max-time 90 -o \"%s\" "
             "\"https://raw.githubusercontent.com/thebezelproject/bezelproject-%s/master/%s\"", dest, repo, enc);
    if (system(cmd) != 0) { unlink(dest); return 0; }
    if (!is_png_file(dest)) { unlink(dest); return 0; }
    return 1;
}

static char *read_all(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *b = n >= 0 ? malloc((size_t)n + 1) : NULL;
    if (b) { size_t got = fread(b, 1, (size_t)n, f); b[got] = 0; }
    fclose(f);
    return b;
}

/* GitHub API tree listing -> the sha of the entry called name ("" if none) */
static void tree_child(const char *json, const char *name, char *sha, size_t n) {
    char want[160];
    sha[0] = 0;
    snprintf(want, sizeof want, "\"path\":\"%s\"", name);
    const char *p = json ? strstr(json, want) : NULL;
    if (!p) {                                           /* (pretty-printed) */
        snprintf(want, sizeof want, "\"path\": \"%s\"", name);
        p = json ? strstr(json, want) : NULL;
    }
    if (!p) return;
    const char *s = strstr(p, "\"sha\"");
    if (!s) return;
    s = strchr(s + 5, '"');
    if (!s) return;
    s++;
    size_t i = 0;
    while (s[i] && s[i] != '"' && i + 1 < n) { sha[i] = s[i]; i++; }
    sha[i] = 0;
}

static char *api_tree(const char *repo, const char *ref, const char *tmp) {
    char cmd[PATH_LEN * 2];
    snprintf(cmd, sizeof cmd, "curl -fsL --connect-timeout 8 --max-time 120 -o \"%s\" "
             "\"https://api.github.com/repos/thebezelproject/bezelproject-%s/git/trees/%s\"", tmp, repo, ref);
    if (system(cmd) != 0) { unlink(tmp); return NULL; }
    char *b = read_all(tmp);
    unlink(tmp);
    return b;
}

/* the names of a console's game pictures (for names that differ a little
   from the game's file), kept a week: DATA/bezels/<id>/.index */
static void bz_index(const char *dir, const struct BzSys *b, char *index_path, size_t n) {
    snprintf(index_path, n, "%s/.index", dir);
    struct stat st;
    if (stat(index_path, &st) == 0 && time(NULL) - st.st_mtime < 7 * 86400 && st.st_size > 0) return;
    if (!b->dir) return;                       /* arcade: rom names are exact */
    char tmp[PATH_LEN], sha[64] = "master", ref[256];
    snprintf(tmp, sizeof tmp, "%s.json", index_path);
    /* down the folders, one listing at a time: retroarch/overlay/GameBezels/<dir> */
    const char *steps[4] = {"retroarch", "overlay", "GameBezels", b->dir};
    for (int i = 0; i < 4; i++) {
        snprintf(ref, sizeof ref, "%s", sha);
        char *js = api_tree(b->repo, ref, tmp);
        tree_child(js, steps[i], sha, sizeof sha);
        free(js);
        if (!sha[0]) return;
    }
    char *js = api_tree(b->repo, sha, tmp);
    if (!js) return;
    FILE *out = fopen(index_path, "w");
    for (char *p = js; out && (p = strstr(p, "\"path\"")); ) {
        p = strchr(p + 6, '"');
        if (!p) break;
        char *e = strchr(++p, '"');
        if (!e) break;
        if (e - p > 4 && !strncmp(e - 4, ".png", 4)) fprintf(out, "%.*s\n", (int)(e - p - 4), p);
        p = e + 1;
    }
    if (out) fclose(out);
    free(js);
}

static int run_bezels(SystemDef *sys, int nsys, const char *roots_str) {
    char dir[PATH_LEN];
    const char *env_data = getenv("EMBER_DATA"), *env_bz = getenv("EMBER_BEZELS");
    if (env_bz && env_bz[0]) snprintf(dir, sizeof dir, "%s", env_bz);
    else snprintf(dir, sizeof dir, "%s/bezels", env_data && env_data[0] ? env_data : "/roms/.ember");
    safe_mkdir(dir);
    update_status("listing 0");
    scan_games(sys, nsys, roots_str, 1);
    int total = g_num_jobs, found = 0, new_n = 0;
    update_status("running 0/%d 0 0", total);
    char done_sys[MAX_SYSTEMS][32];
    int ndone = 0;
    for (int i = 0; i < total; i++) {
        GameJob *job = &g_jobs[i];
        const struct BzSys *b = bz_find(job->sys_id);
        if (!b) continue;
        char sdir[PATH_LEN], png[PATH_LEN], part[PATH_LEN], miss[PATH_LEN], path[PATH_LEN];
        /* the console's own picture, once */
        int seen = 0;
        for (int k = 0; k < ndone; k++) if (!strcmp(done_sys[k], b->id)) seen = 1;
        if (!seen && ndone < MAX_SYSTEMS) {
            snprintf(done_sys[ndone++], 32, "%s", b->id);
            snprintf(png, sizeof png, "%s/%s.png", dir, b->id);
            snprintf(part, sizeof part, "%s.part", png);
            snprintf(path, sizeof path, "retroarch/overlay/%s.png", b->art);
            if (!is_png_file(png) && bz_fetch(b->repo, path, part)) {
#ifdef _WIN32
                unlink(png);
#endif
                rename(part, png);
            }
        }
        snprintf(sdir, sizeof sdir, "%s/%s", dir, b->id);
        safe_mkdir(sdir);
        snprintf(png, sizeof png, "%s/%s.png", sdir, job->label);
        snprintf(part, sizeof part, "%s.part", png);
        snprintf(miss, sizeof miss, "%s/.miss-%s", sdir, job->label);
        if (is_png_file(png)) found++;
        else if (access(miss, F_OK) != 0) {
            if (b->dir) snprintf(path, sizeof path, "retroarch/overlay/GameBezels/%s/%s.png", b->dir, job->label);
            else snprintf(path, sizeof path, "retroarch/overlay/ArcadeBezels/%s.png", job->label);
            int ok = bz_fetch(b->repo, path, part);
            if (!ok && b->dir) {
                char index_path[PATH_LEN], alt[256];
                bz_index(sdir, b, index_path, sizeof index_path);
                if (fuzzy_match(index_path, job->label, alt, sizeof alt)) {
                    snprintf(path, sizeof path, "retroarch/overlay/GameBezels/%s/%s.png", b->dir, alt);
                    ok = bz_fetch(b->repo, path, part);
                }
            }
            if (ok) {
#ifdef _WIN32
                unlink(png);
#endif
                rename(part, png);
                found++;
                new_n++;
            } else {
                FILE *mf = fopen(miss, "w");
                if (mf) fclose(mf);
            }
        }
        update_status("running %d/%d %d %d %s", i + 1, total, found, new_n, job->label);
    }
    update_status("done %d/%d %d %d", total, total, found, new_n);
    free(g_jobs);
    return 0;
}

/* every game on the card, as a job per console (bezels: only the consoles
   The Bezel Project has pictures for) */
static void scan_games(SystemDef *sys, int nsys, const char *roots_str, int bezels) {
    for (int i = 0; i < nsys; i++) {
        SystemDef *s = &sys[i];
        if (!s->id[0] || (bezels ? !bz_find(s->id) : !s->repo[0])) continue;

        char roots_copy[PATH_LEN * 2];
        snprintf(roots_copy, sizeof(roots_copy), "%s", roots_str);
        char *saveptr = NULL;
        for (char *root = strtok_r(roots_copy, " \t\r\n", &saveptr); root; root = strtok_r(NULL, " \t\r\n", &saveptr)) {
            char bases[2][PATH_LEN];
            int nbases = 0;
            snprintf(bases[nbases++], PATH_LEN, "%s", root);
            char roms_ci[PATH_LEN];
            find_ci_dir(root, "roms", roms_ci, sizeof(roms_ci));
            if (roms_ci[0]) snprintf(bases[nbases++], PATH_LEN, "%s", roms_ci);

            for (int b = 0; b < nbases; b++) {
                for (int ni = 0; ni < s->num_names; ni++) {
                    char folder[PATH_LEN];
                    find_ci_dir(bases[b], s->names[ni], folder, sizeof(folder));
                    if (!folder[0]) continue;

                    DIR *d = opendir(folder);
                    if (!d) continue;
                    struct dirent *de;
                    while ((de = readdir(d)) != NULL) {
                        if (de->d_name[0] == '.') continue;
                        char fpath[PATH_LEN];
                        snprintf(fpath, sizeof(fpath), "%s/%s", folder, de->d_name);
                        struct stat st;
                        if (stat(fpath, &st) != 0) continue;

                        if (S_ISDIR(st.st_mode)) {
                            if (!strcasecmp(de->d_name, "images") || !strcasecmp(de->d_name, "videos") ||
                                !strcasecmp(de->d_name, "media") || !strcasecmp(de->d_name, "manuals")) continue;
                            /* Scan 1 folder deep */
                            DIR *sub = opendir(fpath);
                            if (sub) {
                                struct dirent *sde;
                                while ((sde = readdir(sub)) != NULL) {
                                    if (sde->d_name[0] == '.') continue;
                                    if (has_ext(s, sde->d_name)) {
                                        char label[128];
                                        snprintf(label, sizeof(label), "%s", sde->d_name);
                                        char *dot = strrchr(label, '.');
                                        if (dot) *dot = 0;
                                        add_job(s->id, s->repo, label);
                                    }
                                }
                                closedir(sub);
                            }
                        } else if (has_ext(s, de->d_name)) {
                            char label[128];
                            snprintf(label, sizeof(label), "%s", de->d_name);
                            char *dot = strrchr(label, '.');
                            if (dot) *dot = 0;
                            add_job(s->id, s->repo, label);
                        }
                    }
                    closedir(d);
                }
            }
        }
        if (g_num_jobs % 50 == 0) update_status("listing %d", g_num_jobs);
    }

}

int main(int argc, char **argv) {
    const char *cfg_path = getenv("EMBER_SYSTEMS");
    if (!cfg_path || !cfg_path[0]) {
        if (access("/etc/ember/systems.cfg", R_OK) == 0) cfg_path = "/etc/ember/systems.cfg";
        else cfg_path = "systems.cfg";
    }

    char art_dir[PATH_LEN];
    const char *env_art = getenv("EMBER_ART");
    const char *env_data = getenv("EMBER_DATA");
    if (env_art && env_art[0]) snprintf(art_dir, sizeof(art_dir), "%s", env_art);
    else if (env_data && env_data[0]) snprintf(art_dir, sizeof(art_dir), "%s/boxart", env_data);
    else snprintf(art_dir, sizeof(art_dir), "/roms/.ember/boxart");
    safe_mkdir(art_dir);

    const char *env_status = getenv("EMBER_SCRAPE_STATUS");
    if (env_status && env_status[0]) snprintf(g_status_path, sizeof(g_status_path), "%s", env_status);
    else snprintf(g_status_path, sizeof(g_status_path), "/tmp/ember-scrape.status");
    if (argc > 1 && !strcmp(argv[1], "bezels")) {
        const char *bs = getenv("EMBER_BEZELS_STATUS");
        snprintf(g_status_path, sizeof(g_status_path), "%s", bs && bs[0] ? bs : "/tmp/ember-bezels.status");
    }

    char roots_str[PATH_LEN * 2];
    const char *env_roots = getenv("EMBER_ROOTS");
    const char *env_roms = getenv("EMBER_ROMS");
    if (env_roots && env_roots[0]) snprintf(roots_str, sizeof(roots_str), "%s", env_roots);
    else if (env_roms && env_roms[0]) snprintf(roots_str, sizeof(roots_str), "%s", env_roms);
    else snprintf(roots_str, sizeof(roots_str), "/roms /sd2");

    SystemDef sys[MAX_SYSTEMS];
    int nsys = load_systems(cfg_path, sys, MAX_SYSTEMS);
    if (nsys == 0) return 1;
    if (argc > 1 && !strcmp(argv[1], "bezels")) return run_bezels(sys, nsys, roots_str);

    update_status("listing 0");

    scan_games(sys, nsys, roots_str, 0);

    int total = g_num_jobs;
    int found = 0, new_n = 0;
    update_status("running 0/%d 0 0", total);

    for (int i = 0; i < total; i++) {
        GameJob *job = &g_jobs[i];
        char sys_art_dir[PATH_LEN], final_png[PATH_LEN], part_png[PATH_LEN], miss_file[PATH_LEN];
        snprintf(sys_art_dir, sizeof(sys_art_dir), "%s/%s", art_dir, job->sys_id);
        safe_mkdir(sys_art_dir);
        snprintf(final_png, sizeof(final_png), "%s/%s.png", sys_art_dir, job->label);
        snprintf(part_png, sizeof(part_png), "%s/%s.png.part", sys_art_dir, job->label);
        snprintf(miss_file, sizeof(miss_file), "%s/.miss-%s", sys_art_dir, job->label);

        if (is_png_file(final_png)) {
            found++;
        } else if (access(miss_file, F_OK) != 0) {
            char repo_path[128];
            size_t rplen = 0;
            for (const char *r = job->repo; *r && rplen + 1 < sizeof(repo_path); r++) {
                repo_path[rplen++] = (*r == ' ') ? '_' : *r;
            }
            repo_path[rplen] = 0;

            char name[256];
            thumbname(job->label, name, sizeof(name));

            int ok = fetch_box(repo_path, name, part_png);
            if (!ok) {
                unlink(part_png);
                char index_path[PATH_LEN], alt[256];
                build_index(art_dir, job->sys_id, repo_path, index_path, sizeof(index_path));
                if (fuzzy_match(index_path, job->label, alt, sizeof(alt))) {
                    ok = fetch_box(repo_path, alt, part_png);
                }
            }

            if (ok) {
#ifdef _WIN32
                unlink(final_png);
#endif
                rename(part_png, final_png);
                found++;
                new_n++;
            } else {
                unlink(part_png);
                FILE *mf = fopen(miss_file, "w");
                if (mf) fclose(mf);
            }
        }
        update_status("running %d/%d %d %d %s", i + 1, total, found, new_n, job->label);
    }

    update_status("players %d/%d %d %d", total, total, found, new_n);
    system("ember-players --online");
#ifndef _WIN32
    system("ember-ports art --quiet >/dev/null 2>&1");
#endif
    update_status("done %d/%d %d %d", total, total, found, new_n);

    free(g_jobs);
    return 0;
}
