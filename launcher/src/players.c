/*
 * ember-players: determine player counts for retro games.
 * Writes <system>.gl.tsv (from gamelist.xml) and <system>.db.tsv (from libretro-database).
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

/* Key normalization identical to launcher/src/main.c */
static void players_key(const char *file, char *out, size_t n) {
    const char *base = strrchr(file, '/');
#ifdef _WIN32
    const char *bs = strrchr(file, '\\');
    if (bs && (!base || bs > base)) base = bs;
#endif
    base = base ? base + 1 : file;
    const char *q = base;
    while (isdigit((unsigned char)*q)) q++;
    if (q - base == 4 && !strncmp(q, " - ", 3)) base = q + 3;
    const char *dot = strrchr(base, '.');
    size_t len = dot && dot > base ? (size_t)(dot - base) : strlen(base);
    size_t j = 0;
    for (size_t i = 0; i < len && j + 1 < n; i++) {
        unsigned char c = (unsigned char)base[i];
        if (c == '(' || c == '[') break;
        if (isalnum(c)) out[j++] = (char)tolower(c);
    }
    out[j] = 0;
}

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

static int run_cmd(const char *cmd) {
    return system(cmd);
}

typedef struct {
    char key[64];
    int players;
} Entry;

typedef struct {
    Entry *entries;
    int count;
    int capacity;
} Table;

static void table_init(Table *t) {
    t->entries = NULL;
    t->count = 0;
    t->capacity = 0;
}

static void table_free(Table *t) {
    free(t->entries);
    t->entries = NULL;
    t->count = t->capacity = 0;
}

static void table_set(Table *t, const char *key, int players) {
    if (!key || !key[0] || players <= 0) return;
    for (int i = 0; i < t->count; i++) {
        if (!strcmp(t->entries[i].key, key)) {
            if (players > t->entries[i].players) t->entries[i].players = players;
            return;
        }
    }
    if (t->count >= t->capacity) {
        t->capacity = t->capacity ? t->capacity * 2 : 256;
        t->entries = realloc(t->entries, sizeof(Entry) * t->capacity);
    }
    snprintf(t->entries[t->count].key, sizeof(t->entries[t->count].key), "%s", key);
    t->entries[t->count].players = players;
    t->count++;
}

static int entry_cmp(const void *a, const void *b) {
    return strcmp(((const Entry *)a)->key, ((const Entry *)b)->key);
}

static void table_save(Table *t, const char *path) {
    char tmp[PATH_LEN + 16];
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    if (t->count == 0) {
        unlink(path);
        unlink(tmp);
        return;
    }
    qsort(t->entries, t->count, sizeof(Entry), entry_cmp);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    for (int i = 0; i < t->count; i++) {
        fprintf(f, "%s\t%d\n", t->entries[i].key, t->entries[i].players);
    }
    fclose(f);
#ifdef _WIN32
    unlink(path);
#endif
    rename(tmp, path);
}

/* Parse gamelist.xml and collect players */
static void parse_gamelist(const char *filepath, Table *t) {
    FILE *f = fopen(filepath, "rb");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 50 * 1024 * 1024) { fclose(f); return; }
    char *buf = malloc(sz + 1);
    if (!buf) { fclose(f); return; }
    if (fread(buf, 1, sz, f) != (size_t)sz) { free(buf); fclose(f); return; }
    buf[sz] = 0;
    fclose(f);

    char *p = buf;
    while ((p = strstr(p, "<game>"))) {
        char *end = strstr(p, "</game>");
        if (!end) break;
        *end = 0;

        char *path_tag = strstr(p, "<path>");
        char *players_tag = strstr(p, "<players>");
        if (path_tag && players_tag) {
            path_tag += 6;
            char *path_end = strstr(path_tag, "</path>");
            players_tag += 9;
            char *players_end = strstr(players_tag, "</players>");
            if (path_end && players_end) {
                *path_end = 0;
                *players_end = 0;

                /* parse max players from string */
                int max_p = 0;
                char *s = players_tag;
                while (*s) {
                    if (isdigit((unsigned char)*s)) {
                        int v = strtol(s, &s, 10);
                        if (v > max_p) max_p = v;
                    } else s++;
                }

                if (max_p > 0) {
                    char key[64];
                    players_key(path_tag, key, sizeof(key));
                    table_set(t, key, max_p);
                }
            }
        }
        p = end + 7;
    }
    free(buf);
}

/* Parse libretro-database maxusers .dat */
static void parse_dat(const char *filepath, Table *t) {
    FILE *f = fopen(filepath, "r");
    if (!f) return;
    char line[512];
    char cur_key[64] = "";
    while (fgets(line, sizeof(line), f)) {
        char *comment = strstr(line, "comment \"");
        if (comment) {
            comment += 9;
            char *quote = strrchr(comment, '"');
            if (quote) {
                *quote = 0;
                players_key(comment, cur_key, sizeof(cur_key));
            }
        }
        char *users = strstr(line, "users ");
        if (users && cur_key[0]) {
            users += 6;
            int n = atoi(users);
            if (n > 0) {
                table_set(t, cur_key, n);
            }
            cur_key[0] = 0;
        }
    }
    fclose(f);
}

typedef struct {
    char id[32];
    char names[MAX_NAMES][32];
    int num_names;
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
        s->repo[0] = 0;

        char *tok = strtok(line, " \t\r\n");
        while (tok && s->num_names < MAX_NAMES) {
            if (s->num_names == 0) snprintf(s->id, sizeof(s->id), "%s", tok);
            snprintf(s->names[s->num_names++], sizeof(s->names[0]), "%s", tok);
            tok = strtok(NULL, " \t\r\n");
        }
        if (s->num_names == 0) continue;

        /* read remaining pipes: names | name | exts | core | repo */
        char *rest = pipe + 1;
        int col = 1;
        while ((pipe = strchr(rest, '|')) != NULL) {
            *pipe = 0;
            rest = pipe + 1;
            col++;
        }
        if (col >= 4 && rest) {
            while (*rest == ' ' || *rest == '\t') rest++;
            char *end = rest + strlen(rest);
            while (end > rest && isspace((unsigned char)*(end - 1))) end--;
            *end = 0;
            snprintf(s->repo, sizeof(s->repo), "%s", rest);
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

int main(int argc, char **argv) {
    int online = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--online")) online = 1;
    }

    const char *cfg_path = getenv("EMBER_SYSTEMS");
    if (!cfg_path || !cfg_path[0]) {
        if (access("/etc/ember/systems.cfg", R_OK) == 0) cfg_path = "/etc/ember/systems.cfg";
        else cfg_path = "systems.cfg";
    }

    char out_dir[PATH_LEN];
    const char *env_players = getenv("EMBER_PLAYERS");
    const char *env_data = getenv("EMBER_DATA");
    if (env_players && env_players[0]) snprintf(out_dir, sizeof(out_dir), "%s", env_players);
    else if (env_data && env_data[0]) snprintf(out_dir, sizeof(out_dir), "%s/players", env_data);
    else snprintf(out_dir, sizeof(out_dir), "/roms/.ember/players");
    safe_mkdir(out_dir);

    char roots_str[PATH_LEN * 2];
    const char *env_roots = getenv("EMBER_ROOTS");
    const char *env_roms = getenv("EMBER_ROMS");
    if (env_roots && env_roots[0]) snprintf(roots_str, sizeof(roots_str), "%s", env_roots);
    else if (env_roms && env_roms[0]) snprintf(roots_str, sizeof(roots_str), "%s", env_roms);
    else snprintf(roots_str, sizeof(roots_str), "/roms /sd2");

    SystemDef sys[MAX_SYSTEMS];
    int nsys = load_systems(cfg_path, sys, MAX_SYSTEMS);
    if (nsys == 0) return 1;

    for (int i = 0; i < nsys; i++) {
        SystemDef *s = &sys[i];
        if (!s->id[0]) continue;

        /* 1. Online libretro-database maxusers */
        if (online && s->repo[0]) {
            char repo_enc[256] = "";
            size_t elen = 0;
            for (const char *r = s->repo; *r && elen + 4 < sizeof(repo_enc); r++) {
                if (*r == ' ') { memcpy(repo_enc + elen, "%20", 3); elen += 3; }
                else repo_enc[elen++] = *r;
            }
            repo_enc[elen] = 0;

            char dat_path[PATH_LEN], tsv_path[PATH_LEN], cmd[PATH_LEN * 2];
            snprintf(dat_path, sizeof(dat_path), "%s/%s.dat.part", out_dir, s->id);
            snprintf(tsv_path, sizeof(tsv_path), "%s/%s.db.tsv", out_dir, s->id);
            snprintf(cmd, sizeof(cmd), "curl -fsL --connect-timeout 8 --max-time 90 -o \"%s\" "
                     "\"https://raw.githubusercontent.com/libretro/libretro-database/master/metadat/maxusers/%s.dat\"",
                     dat_path, repo_enc);
            if (run_cmd(cmd) == 0) {
                Table db_table;
                table_init(&db_table);
                parse_dat(dat_path, &db_table);
                table_save(&db_table, tsv_path);
                table_free(&db_table);
            }
            unlink(dat_path);
        }

        /* 2. gamelist.xml scanning */
        Table gl_table;
        table_init(&gl_table);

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
                    char gl_path[PATH_LEN];
                    snprintf(gl_path, sizeof(gl_path), "%s/gamelist.xml", folder);
                    if (access(gl_path, R_OK) == 0) {
                        parse_gamelist(gl_path, &gl_table);
                    }
                }
            }
        }

        char gl_tsv[PATH_LEN];
        snprintf(gl_tsv, sizeof(gl_tsv), "%s/%s.gl.tsv", out_dir, s->id);
        table_save(&gl_table, gl_tsv);
        table_free(&gl_table);
    }

    char updated[PATH_LEN];
    snprintf(updated, sizeof(updated), "%s/.updated", out_dir);
    FILE *f = fopen(updated, "w");
    if (f) fclose(f);

    return 0;
}
