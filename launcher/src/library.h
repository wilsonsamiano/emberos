/* ---------- Library: sort orders, folders, a random theme at start-up ----------
 *
 * - X on a game > Sort: A to Z (favourites first, as before), Last played,
 *   Most played (Ember's play time), Newest first and Highest rated (from the
 *   game info: gamelist.xml or ScreenScraper), Most players. One choice for
 *   every console (pref ember/sort); games with nothing to sort by go last,
 *   A to Z.
 * - X on a game > Folders: a console's subfolders (RPGs/, Hacks/, a
 *   collection someone copied in) show as folders to open, like muOS and
 *   Knulli; or every game in one list, as before (pref ember/folders).
 * - Settings > Display > Theme at start-up: always the chosen one, or a
 *   random one each time Ember starts (pref ember/theme_random).
 * Included by main.c before the game lists.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

static const char *SORT_NAMES[] = {"A to Z", "Last played", "Most played", "Newest first", "Highest rated", "Most players"};
#define NSORT 6
static int sort_mode(void) { return (pref_int("ember/sort", 0) % NSORT + NSORT) % NSORT; }
static int folders_on(void) { return pref_int("ember/folders", 0) == 1; }

/* ---- sorting ---- */
typedef struct { long long k; int i; } SortK;
static Rom *sort_base;
static int cmp_sortk(const void *a, const void *b) {
    const SortK *x = a, *y = b;
    if (x->k != y->k) return x->k < y->k ? 1 : -1;              /* biggest first */
    return strcasecmp(sort_base[x->i].label, sort_base[y->i].label);
}
static int cmp_idx_path(const void *a, const void *b) {
    return strcmp(sort_base[*(const int *)a].path, sort_base[*(const int *)b].path);
}

/* "1991-08-23", "19910823T000000" or "1991": the year, month and day as one number */
static long long year_key(const char *v) {
    if (!v) return 0;
    char d[9] = "";
    int k = 0;
    for (const char *c = v; *c && k < 8; c++) if (isdigit((unsigned char)*c)) d[k++] = *c;
    while (k < 8) d[k++] = '0';
    return atoll(d);
}

static void sort_roms(Rom *r, int n) {
    int m = sort_mode();
    if (m == 0 || n < 2) { qsort(r, (size_t)n, sizeof *r, cmp_rom_fav); return; }
    SortK *k = calloc((size_t)n, sizeof *k);
    int *byp = calloc((size_t)n, sizeof *byp);
    if (!k || !byp) { free(k); free(byp); qsort(r, (size_t)n, sizeof *r, cmp_rom_fav); return; }
    sort_base = r;
    for (int i = 0; i < n; i++) { k[i].i = i; byp[i] = i; }
    if (m == 1 || m == 2) {
        /* play time and last played are per game in games.txt: one pass over it */
        qsort(byp, (size_t)n, sizeof *byp, cmp_idx_path);
        const char *want = m == 1 ? "plast" : "ptime";
        for (int g = 0; g < G.ngopts; g++) {
            if (strcmp(G.gopts[g].key, want)) continue;
            int lo = 0, hi = n - 1;
            while (lo <= hi) {
                int mid = (lo + hi) / 2, c = strcmp(G.gopts[g].path, r[byp[mid]].path);
                if (!c) { k[byp[mid]].k = atoll(G.gopts[g].val); break; }
                if (c < 0) hi = mid - 1; else lo = mid + 1;
            }
        }
    } else {
        for (int i = 0; i < n; i++) {
            if (m == 5) { k[i].k = r[i].players > 0 ? r[i].players : 0; continue; }
            MEnt *me = media_get(r[i].sys, r[i].path);
            if (!me) continue;
            if (m == 3) k[i].k = year_key(me->f[MF_YEAR]);
            else if (me->f[MF_RATING]) k[i].k = (long long)(atof(me->f[MF_RATING]) * 1000);
        }
    }
    qsort(k, (size_t)n, sizeof *k, cmp_sortk);
    /* put the games in that order: follow each cycle with one spare game */
    int *to = byp;                                  /* to[i]: where game i goes */
    for (int j = 0; j < n; j++) to[k[j].i] = j;
    Rom tmp;
    for (int i = 0; i < n; i++) {
        while (to[i] != i) {
            int j = to[i];
            tmp = r[j]; r[j] = r[i]; r[i] = tmp;
            int t = to[j]; to[j] = to[i]; to[i] = t;
        }
    }
    free(k);
    free(byp);
}

/* ---- folders ---- */
static Rom *lib_all;                 /* every game of the console, sorted */
static int lib_nall;
static char lib_dir[PATH_LEN];       /* the folder open, below the console's folder ("" = top) */
#define LIB_FOLDER "\001folder:"     /* path of a folder entry in G.roms */

static int lib_is_folder(const Rom *r) { return !strncmp(r->path, LIB_FOLDER, strlen(LIB_FOLDER)); }

/* the game's path below its console's folder */
static const char *lib_rel(const Rom *r) {
    size_t b = (size_t)r->base;
    return b && b < strlen(r->path) ? r->path + b + 1 : NULL;
}

/* G.roms from lib_all: the open folder's subfolders, then its games */
static void lib_build(void) {
    G.nroms = 0;
    size_t dl = strlen(lib_dir);
    if (!folders_on() || G.list_kind != T_SYS) {
        if (lib_all && lib_all != G.roms) memcpy(G.roms, lib_all, sizeof(Rom) * (size_t)lib_nall);
        G.nroms = lib_nall;
        return;
    }
    /* folders first (A to Z), each once */
    int nf = 0;
    for (int i = 0; i < lib_nall && G.nroms < MAX_ROMS; i++) {
        const char *rel = lib_rel(&lib_all[i]);
        if (!rel || strncmp(rel, lib_dir, dl)) continue;
        const char *rest = rel + dl, *sl = strchr(rest, '/');
        if (!sl) continue;
        char name[256];
        snprintf(name, sizeof name, "%.*s", (int)(sl - rest), rest);
        int dup = 0;
        for (int f = 0; f < nf && !dup; f++) dup = !strcmp(G.roms[f].path + strlen(LIB_FOLDER), name);
        if (dup) continue;
        Rom *e = &G.roms[G.nroms++];
        memset(e, 0, sizeof *e);
        snprintf(e->path, sizeof e->path, LIB_FOLDER "%s", name);
        snprintf(e->label, sizeof e->label, "\xE2\x96\xB8 %s", name);       /* ▸ name */
        e->sys = lib_all[i].sys;
        e->players = -1;
        nf++;
    }
    for (int a = 0; a < nf; a++)                       /* (few folders: a simple sort) */
        for (int b = a + 1; b < nf; b++)
            if (strcasecmp(G.roms[a].label, G.roms[b].label) > 0) { Rom t = G.roms[a]; G.roms[a] = G.roms[b]; G.roms[b] = t; }
    for (int i = 0; i < lib_nall && G.nroms < MAX_ROMS; i++) {
        const char *rel = lib_rel(&lib_all[i]);
        if (rel && (strncmp(rel, lib_dir, dl) || strchr(rel + dl, '/'))) continue;
        if (!rel && dl) continue;                      /* (built-in games: at the top level) */
        G.roms[G.nroms++] = lib_all[i];
    }
}

/* after scan_system filled G.roms: keep the whole list in the chosen order,
   show the top folder (or, keep_dir, the one open: the games changed) */
static void lib_take(int keep_dir) {
    if (!lib_all) lib_all = calloc(MAX_ROMS, sizeof(Rom));
    if (!lib_all) { lib_nall = 0; sort_roms(G.roms, G.nroms); return; }
    memcpy(lib_all, G.roms, sizeof(Rom) * (size_t)G.nroms);
    lib_nall = G.nroms;
    sort_roms(lib_all, lib_nall);
    if (!keep_dir) lib_dir[0] = 0;
    lib_build();
}

/* Y on a game: the whole list knows too */
static void lib_fav(const char *path, int fav) {
    for (int i = 0; i < lib_nall; i++)
        if (!strcmp(lib_all[i].path, path)) { lib_all[i].fav = (signed char)fav; break; }
}

/* A on a folder */
static void lib_enter(const Rom *f) {
    size_t l = strlen(lib_dir);
    snprintf(lib_dir + l, sizeof lib_dir - l, "%s/", f->path + strlen(LIB_FOLDER));
    lib_build();
    G.game_sel = G.game_top = 0;
}

/* B in a folder: up one, with the cursor on the folder we were in; 0 at the top */
static int lib_up(void) {
    if (!lib_dir[0] || G.list_kind != T_SYS || !folders_on()) return 0;
    char was[256];
    lib_dir[strlen(lib_dir) - 1] = 0;
    char *sl = strrchr(lib_dir, '/');
    snprintf(was, sizeof was, "%s", sl ? sl + 1 : lib_dir);
    if (sl) sl[1] = 0; else lib_dir[0] = 0;
    lib_build();
    G.game_sel = G.game_top = 0;
    for (int i = 0; i < G.nroms; i++)
        if (lib_is_folder(&G.roms[i]) && !strcmp(G.roms[i].path + strlen(LIB_FOLDER), was)) G.game_sel = i;
    return 1;
}

/* the list's title: "Game Boy Advance / RPGs" */
static const char *lib_title(const char *console) {
    static char t[300];
    if (!lib_dir[0] || G.list_kind != T_SYS || !folders_on()) return console;
    snprintf(t, sizeof t, "%s / %.*s", console, (int)strlen(lib_dir) - 1, lib_dir);
    return t;
}

/* sort or folders changed (X menu): the same game stays selected */
static void lib_resort(void) {
    if (G.list_kind != T_SYS || !G.nroms) return;
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s", G.roms[G.game_sel].path);
    if (lib_all && lib_nall) {
        sort_roms(lib_all, lib_nall);
        if (!folders_on()) lib_dir[0] = 0;
        lib_build();
    } else sort_roms(G.roms, G.nroms);
    G.game_sel = 0;
    for (int i = 0; i < G.nroms; i++) if (!strcmp(G.roms[i].path, path)) G.game_sel = i;
}

/* ---- a random theme at start-up ---- */
static void theme_random_start(void) {
    if (!pref_int("ember/theme_random", 0) || NTHEMES < 2) return;
    srand((unsigned)time(NULL) ^ (unsigned)SDL_GetTicks());
    int i = rand() % (NTHEMES - 1);
    if (i >= theme_sel) i++;                        /* a different one from last time */
    theme_apply(i);
}
