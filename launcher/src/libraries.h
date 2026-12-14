/*
 * Games another emulation setup already has on this computer: EmuDeck's
 * Emulation/roms and RetroDECK's retrodeck/roms (Steam Deck, Bazzite and other
 * Linux PCs). Their console folders use ES-DE's names, which systems.cfg
 * knows, so the games show in Ember with no setup. Saves stay in Ember's own
 * folder, so the two never write the same file. Their BIOS folder is used
 * when Ember's own is empty (and gets PPSSPP's font files, when missing, like
 * Ember's own would).
 *
 * Where they keep their folders (read only):
 *   EmuDeck    ~/.config/EmuDeck/settings.sh     romsPath=..., biosPath=..., emulationPath=...
 *              else ~/Emulation, or Emulation on a card in /run/media
 *   RetroDECK  ~/.var/app/net.retrodeck.retrodeck/config/retrodeck/retrodeck.json
 *              (retrodeck.cfg in older versions)  "roms_folder", "bios_folder", "rdhome"
 *              else ~/retrodeck
 * Included by desktop.h only.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_LIBRARIES_H
#define EMBER_LIBRARIES_H

#define DK_MAX_LIBS 3
static struct { char name[16], roms[PATH_LEN], bios[PATH_LEN]; } dk_libs[DK_MAX_LIBS];
static int dk_nlibs;

/* a folder with at least one file or folder in it (but: other than the
   PPSSPP files Ember puts in its BIOS folder itself) */
static int dk_dir_used(const char *dir) {
    DIR *d = opendir(dir);
    struct dirent *e;
    int used = 0;
    while (d && !used && (e = readdir(d))) used = e->d_name[0] != '.' && strcmp(e->d_name, "PPSSPP");
    if (d) closedir(d);
    return used;
}

#ifdef __linux__
#include <glob.h>

/* the folder's real path, in a buffer of n */
static int dk_lib_real(const char *in, char *out, size_t n) {
    char *r = realpath(in, NULL);
    int ok = r && strlen(r) < n;
    if (ok) memcpy(out, r, strlen(r) + 1);
    free(r);
    return ok;
}

/* the value of key in a shell (key=value), INI (key = value) or JSON ("key": "value")
   file, quotes taken off, a leading ~ or $HOME made the home folder */
static int dk_conf_value(const char *file, const char *key, char *out, size_t n) {
    FILE *f = fopen(file, "r");
    char line[PATH_LEN + 128];
    size_t kl = strlen(key);
    int got = 0;
    out[0] = 0;
    if (!f) return 0;
    while (!got && fgets(line, sizeof line, f)) {
        char *p = line;
        while (*p == ' ' || *p == '\t') p++;
        if (!strncmp(p, "export ", 7)) p += 7;
        if (*p == '"') p++;
        if (strncmp(p, key, kl)) continue;
        p += kl;
        if (*p == '"') p++;
        while (*p == ' ' || *p == '\t') p++;
        if (*p != '=' && *p != ':') continue;
        p++;
        while (*p == ' ' || *p == '\t' || *p == '"' || *p == '\'') p++;
        char *e = p + strcspn(p, "\"'\r\n");
        while (e > p && (e[-1] == ',' || e[-1] == ' ' || e[-1] == '/')) e--;
        *e = 0;
        if (!*p) continue;
        const char *home = env_or("HOME", "");
        if (*p == '~') snprintf(out, n, "%s%s", home, p + 1);
        else if (!strncmp(p, "$HOME", 5)) snprintf(out, n, "%s%s", home, p + 5);
        else snprintf(out, n, "%s", p);
        got = out[0] == '/';
    }
    fclose(f);
    return got;
}

static void dk_lib_add(const char *name, const char *roms, const char *bios) {
    char real[PATH_LEN], mine[PATH_LEN];
    if (dk_nlibs == DK_MAX_LIBS || !dk_lib_real(roms, real, sizeof real) || !dk_dir_used(real)) return;
    /* Ember's own games folder already is it */
    if (dk_lib_real(dk_roms_dir, mine, sizeof mine)) {
        size_t l = strlen(mine);
        if (!strncmp(real, mine, l) && (real[l] == 0 || real[l] == '/')) return;
    }
    for (int i = 0; i < dk_nlibs; i++) if (!strcmp(dk_libs[i].roms, real)) return;
    snprintf(dk_libs[dk_nlibs].name, sizeof dk_libs[0].name, "%s", name);
    snprintf(dk_libs[dk_nlibs].roms, PATH_LEN, "%s", real);
    snprintf(dk_libs[dk_nlibs].bios, PATH_LEN, "%s", bios);
    dk_nlibs++;
}

#ifndef GLOB_ONLYDIR                    /* Android (bionic) and macOS: only a hint anyway */
#define GLOB_ONLYDIR 0
#endif
/* the first of pattern's matches that is a folder */
static int dk_glob_dir(const char *pattern, char *out, size_t n) {
    glob_t g;
    int got = 0;
    if (glob(pattern, GLOB_ONLYDIR, NULL, &g) != 0) return 0;
    for (size_t i = 0; i < g.gl_pathc && !got; i++)
        if (dk_dir_used(g.gl_pathv[i])) { snprintf(out, n, "%s", g.gl_pathv[i]); got = 1; }
    globfree(&g);
    return got;
}

static void dk_find_emudeck(void) {
    const char *home = env_or("HOME", "");
    char conf[PATH_LEN], roms[PATH_LEN] = "", bios[PATH_LEN] = "", base[PATH_LEN] = "";
    snprintf(conf, sizeof conf, "%s/.config/EmuDeck/settings.sh", home);
    if (!dk_conf_value(conf, "romsPath", roms, sizeof roms) && dk_conf_value(conf, "emulationPath", base, sizeof base))
        snprintf(roms, sizeof roms, "%s/roms", base);
    if (!dk_conf_value(conf, "biosPath", bios, sizeof bios) && base[0]) snprintf(bios, sizeof bios, "%s/bios", base);
    if (!roms[0]) {
        /* no settings file (or another version's): the usual places, the internal drive first */
        char pat[PATH_LEN];
        snprintf(pat, sizeof pat, "%s/Emulation/roms", home);
        if (!dk_dir_used(pat) && !dk_glob_dir("/run/media/*/Emulation/roms", pat, sizeof pat) &&
            !dk_glob_dir("/run/media/*/*/Emulation/roms", pat, sizeof pat)) return;
        snprintf(roms, sizeof roms, "%s", pat);
    }
    if (!bios[0]) {
        snprintf(bios, sizeof bios, "%s", roms);
        char *sl = strrchr(bios, '/');
        if (sl) snprintf(sl, sizeof bios - (size_t)(sl - bios), "/bios");
    }
    dk_lib_add("EmuDeck", roms, bios);
}

static void dk_find_retrodeck(void) {
    const char *home = env_or("HOME", "");
    char conf[PATH_LEN], roms[PATH_LEN] = "", bios[PATH_LEN] = "", base[PATH_LEN] = "";
    static const char *files[] = {"retrodeck.json", "retrodeck.cfg"};
    for (int i = 0; i < 2 && !roms[0]; i++) {
        snprintf(conf, sizeof conf, "%s/.var/app/net.retrodeck.retrodeck/config/retrodeck/%s", home, files[i]);
        dk_conf_value(conf, "roms_folder", roms, sizeof roms);
        dk_conf_value(conf, "bios_folder", bios, sizeof bios);
        dk_conf_value(conf, "rdhome", base, sizeof base);
    }
    if (!base[0]) snprintf(base, sizeof base, "%s/retrodeck", home);
    if (!roms[0]) snprintf(roms, sizeof roms, "%s/roms", base);
    if (!bios[0]) snprintf(bios, sizeof bios, "%s/bios", base);
    dk_lib_add("RetroDECK", roms, bios);
}

/* called once at the start; fills dk_libs */
static void dk_find_libraries(void) {
    if (getenv("EMBER_NO_LIBRARIES")) return;
    dk_find_emudeck();
    dk_find_retrodeck();
    /* the box art and player-count helpers look there too (their list is split
       at spaces, so a folder with one in its name is left to Ember alone) */
    char roots[PATH_LEN * (DK_MAX_LIBS + 1) + 8];
    snprintf(roots, sizeof roots, "%s", env_or("EMBER_ROOTS", dk_roms_dir));
    for (int i = 0; i < dk_nlibs; i++) {
        size_t l = strlen(roots);
        if (!strchr(dk_libs[i].roms, ' ')) snprintf(roots + l, sizeof roots - l, " %s", dk_libs[i].roms);
    }
    setenv("EMBER_ROOTS", roots, 1);
}
#else
static void dk_find_libraries(void) {}     /* EmuDeck and RetroDECK: Linux only */
#endif

/* the BIOS folder to give the emulators: Ember's own, unless it is empty and
   EmuDeck's or RetroDECK's isn't */
static const char *dk_bios_dir(void) {
    static char out[PATH_LEN + 8];
    snprintf(out, sizeof out, "%s/bios", dk_roms_dir);
    if (dk_dir_used(out)) return out;
    for (int i = 0; i < dk_nlibs; i++)
        if (dk_dir_used(dk_libs[i].bios)) { snprintf(out, sizeof out, "%s", dk_libs[i].bios); return out; }
    return out;
}

#endif /* EMBER_LIBRARIES_H */
