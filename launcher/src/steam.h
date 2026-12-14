/*
 * Steam integration for x86 devices (Steam Deck, ROG Ally, Legion Go, PC).
 * Auto-discovers installed Steam games, parses libraryfolders.vdf and appmanifests,
 * generates launchable .steam shortcuts, and imports box art into Ember.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_STEAM_H
#define EMBER_STEAM_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>

#define MAX_LIBS 16

static void steam_clean_name(const char *in, char *out, size_t n) {
    size_t j = 0;
    for (size_t i = 0; in[i] && j + 1 < n; i++) {
        char c = in[i];
        if (strchr("/\\:*?\"<>|", c)) c = '_';
        out[j++] = c;
    }
    out[j] = 0;
}

static void steam_copy_file(const char *src, const char *dst) {
    FILE *in = fopen(src, "rb");
    if (!in) return;
    FILE *out = fopen(dst, "wb");
    if (!out) { fclose(in); return; }
    char buf[8192];
    size_t r;
    while ((r = fread(buf, 1, sizeof buf, in)) > 0) {
        fwrite(buf, 1, r, out);
    }
    fclose(in);
    fclose(out);
}

/* Parse a Valve KeyValue string value: "key" "value" */
static int steam_parse_kv(const char *line, const char *key, char *out, size_t out_len) {
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(line, pat);
    if (!p) return 0;
    p += strlen(pat);
    while (*p == ' ' || *p == '\t') p++;
    if (*p != '"') return 0;
    p++;
    const char *end = strchr(p, '"');
    if (!end) return 0;
    size_t len = (size_t)(end - p);
    if (len >= out_len) len = out_len - 1;
    memcpy(out, p, len);
    out[len] = 0;
    return 1;
}

/* Discover installed Steam games and link into Ember */
static void dk_steam_scan(void) {
    const char *home = env_or("HOME", env_or("USERPROFILE", "/tmp"));
    char steam_dirs[4][PATH_LEN];
    int num_dirs = 0;

#ifdef _WIN32
    (void)home;
    snprintf(steam_dirs[num_dirs++], PATH_LEN, "C:/Program Files (x86)/Steam");
    snprintf(steam_dirs[num_dirs++], PATH_LEN, "C:/Program Files/Steam");
#elif defined(__APPLE__)
    snprintf(steam_dirs[num_dirs++], PATH_LEN, "%s/Library/Application Support/Steam", home);
#else
    snprintf(steam_dirs[num_dirs++], PATH_LEN, "%s/.local/share/Steam", home);
    snprintf(steam_dirs[num_dirs++], PATH_LEN, "%s/.steam/steam", home);
    snprintf(steam_dirs[num_dirs++], PATH_LEN, "%s/.var/app/com.valvesoftware.Steam/.local/share/Steam", home);
#endif

    char valid_root[PATH_LEN] = "";
    for (int i = 0; i < num_dirs; i++) {
        char check[PATH_LEN];
        snprintf(check, sizeof check, "%s/steamapps", steam_dirs[i]);
        if (access(check, F_OK) == 0) {
            snprintf(valid_root, sizeof valid_root, "%s", steam_dirs[i]);
            break;
        }
    }
    if (!valid_root[0]) return; /* Steam not installed */

    /* Target ROMs folder for steam */
    char steam_roms[PATH_LEN];
    snprintf(steam_roms, sizeof steam_roms, "%s/steam", dk_roms_dir);
    dk_mkdirs(steam_roms);

    /* Target boxart folder */
    char steam_art[PATH_LEN];
    snprintf(steam_art, sizeof steam_art, "%s/boxart/steam", dk_data_dir);
    dk_mkdirs(steam_art);

    /* Shortcut for Steam Big Picture / Game Mode */
    char bp_file[PATH_LEN];
    snprintf(bp_file, sizeof bp_file, "%s/Steam Big Picture.steam", steam_roms);
    if (access(bp_file, F_OK) != 0 && !dk_game_mode()) {      /* (in Game Mode it is already there) */
        FILE *f = fopen(bp_file, "w");
        if (f) { fprintf(f, "-gamepadui\n"); fclose(f); }
    }

    /* Find all library folders from libraryfolders.vdf */
    char lib_folders[MAX_LIBS][PATH_LEN];
    int num_libs = 0;
    snprintf(lib_folders[num_libs++], PATH_LEN, "%s", valid_root);

    char vdf_path[PATH_LEN];
    snprintf(vdf_path, sizeof vdf_path, "%s/steamapps/libraryfolders.vdf", valid_root);
    FILE *vf = fopen(vdf_path, "r");
    if (vf) {
        char line[512], path_val[PATH_LEN];
        while (fgets(line, sizeof line, vf) && num_libs < MAX_LIBS) {
            if (steam_parse_kv(line, "path", path_val, sizeof path_val)) {
                if (access(path_val, F_OK) == 0) {
                    int dup = 0;
                    for (int j = 0; j < num_libs; j++) {
                        if (!strcmp(lib_folders[j], path_val)) { dup = 1; break; }
                    }
                    if (!dup) snprintf(lib_folders[num_libs++], PATH_LEN, "%s", path_val);
                }
            }
        }
        fclose(vf);
    }

    /* Scan each library for appmanifest_*.acf */
    for (int l = 0; l < num_libs; l++) {
        char apps_dir[PATH_LEN];
        snprintf(apps_dir, sizeof apps_dir, "%s/steamapps", lib_folders[l]);
        DIR *d = opendir(apps_dir);
        if (!d) continue;
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (strncmp(de->d_name, "appmanifest_", 12) != 0 || !strstr(de->d_name, ".acf")) continue;
            char acf_path[PATH_LEN];
            snprintf(acf_path, sizeof acf_path, "%s/%s", apps_dir, de->d_name);
            FILE *af = fopen(acf_path, "r");
            if (!af) continue;

            char line[512], appid[64] = "", name[128] = "", state[32] = "";
            while (fgets(line, sizeof line, af)) {
                if (!appid[0]) steam_parse_kv(line, "appid", appid, sizeof appid);
                if (!name[0]) steam_parse_kv(line, "name", name, sizeof name);
                if (!state[0]) steam_parse_kv(line, "StateFlags", state, sizeof state);
            }
            fclose(af);

            /* Skip non-games (Proton runtimes, Steam Linux Runtime, Common Redistributables) */
            if (!appid[0] || !name[0]) continue;
            if (strstr(name, "Proton") || strstr(name, "Steam Linux Runtime") ||
                strstr(name, "Steamworks") || strstr(name, "Soundtrack") || strstr(name, "Dedicated Server")) continue;

            char clean[128];
            steam_clean_name(name, clean, sizeof clean);

            /* Write .steam file */
            char game_file[PATH_LEN];
            snprintf(game_file, sizeof game_file, "%s/%s.steam", steam_roms, clean);
            if (access(game_file, F_OK) != 0) {
                FILE *gf = fopen(game_file, "w");
                if (gf) { fprintf(gf, "%s\n", appid); fclose(gf); }
            }

            /* Look for artwork in Steam's local cache */
            char art_dest[PATH_LEN];
            snprintf(art_dest, sizeof art_dest, "%s/%s.jpg", steam_art, clean);
            if (access(art_dest, F_OK) != 0) {
                char cache_art[PATH_LEN];
                /* 600x900 vertical poster is ideal for Ember grid */
                snprintf(cache_art, sizeof cache_art, "%s/appcache/librarycache/%s/library_600x900.jpg", valid_root, appid);
                if (access(cache_art, R_OK) == 0) {
                    steam_copy_file(cache_art, art_dest);
                } else {
                    snprintf(cache_art, sizeof cache_art, "%s/appcache/librarycache/%s/header.jpg", valid_root, appid);
                    if (access(cache_art, R_OK) == 0) {
                        steam_copy_file(cache_art, art_dest);
                    }
                }
            }
        }
        closedir(d);
    }
}

#endif /* EMBER_STEAM_H */
