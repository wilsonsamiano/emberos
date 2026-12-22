/* ---------- Kids' games: the games Kid mode shows, picked by hand ----------
 *
 * Kid mode (Settings > System > Kid mode, or picking a kid player) used to
 * show the player's Favorites and your collections. Now you can pick exactly
 * which games kids get: once a list has games, Kid mode's home screen is one
 * tile, "Games", with those and nothing else.
 *
 * There is a list for all kids, and one for each kid player (Who's playing):
 *   DATA/ember/kid-games.txt                     all kids
 *   DATA/ember/profiles/<folder>/kid-games.txt   only that player
 * each line "console<TAB>path". A kid player plays their own list when it
 * has games, otherwise the all-kids list. With both empty Kid mode works as
 * before (Favorites and collections), so nothing changes for anyone who
 * never picks.
 *
 * Picking: Settings > System > Kids' games (console by console, ticks), or
 * X on any game > For kids.
 *
 * My shelf uses the same lists and picker for your own hand-picked games
 * (who "@me"): <player's data folder>/my-games.txt, so each player (Who's
 * playing) has their own, in the order you arrange them (myshelf.h). Adding:
 * Settings > Library > My shelf, X on any game > On my shelf, or "Add games"
 * at the end of the shelf.
 */
#define KG_ME "@me"
static int sh_stale;                   /* (shelves.h) the bookcase is built again */

typedef struct { char who[24], sys[32]; char *path; } KgEnt;
static KgEnt *kg;
static int nkg, kg_cap, kg_batch, kg_ok;          /* kg_batch: kg_set doesn't save (Y: a whole console) */

static void kg_file(const char *who, char *p, size_t n) {
    if (!strcmp(who, KG_ME)) {
        char d[PATH_LEN];
        prof_data_dir(d, sizeof d);
        snprintf(p, n, "%s/my-games.txt", d);
    } else if (who[0]) snprintf(p, n, "%s/ember/profiles/%s/kid-games.txt", G.data_dir, who);
    else snprintf(p, n, "%s/ember/kid-games.txt", G.data_dir);
}

static void kg_add(const char *who, const char *sys, const char *path) {
    if (nkg == kg_cap) {
        kg_cap = kg_cap ? kg_cap * 2 : 64;
        kg = realloc(kg, (size_t)kg_cap * sizeof *kg);
    }
    KgEnt *e = &kg[nkg++];
    snprintf(e->who, sizeof e->who, "%s", who);
    snprintf(e->sys, sizeof e->sys, "%s", sys);
    e->path = strdup(path);
}

static void kg_read(const char *who) {
    char p[PATH_LEN], line[PATH_LEN + 64];
    kg_file(who, p, sizeof p);
    FILE *f = fopen(p, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *tab = strchr(line, '\t');
        if (!tab || !tab[1]) continue;
        *tab = 0;
        kg_add(who, line, tab + 1);
    }
    fclose(f);
}

/* every list: all kids, then each kid player's */
static void kg_load(void) {
    for (int i = 0; i < nkg; i++) free(kg[i].path);
    nkg = 0;
    kg_ok = 1;
    kg_read("");
    kg_read(KG_ME);
    for (int i = 1; i < nprof; i++)
        if (profs[i].kid && profs[i].dir[0]) kg_read(profs[i].dir);
}

static void kg_ensure(void) { if (!kg_ok) kg_load(); }

static void kg_save(const char *who) {
    char p[PATH_LEN], tmp[PATH_LEN + 8], d[PATH_LEN];
    kg_file(who, p, sizeof p);
    snprintf(d, sizeof d, "%s", p);
    char *sl = strrchr(d, '/');
    if (sl) { *sl = 0; pf_mkdirs(d); }
    snprintf(tmp, sizeof tmp, "%s.tmp", p);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    for (int i = 0; i < nkg; i++)
        if (!strcmp(kg[i].who, who)) fprintf(f, "%s\t%s\n", kg[i].sys, kg[i].path);
    if (fclose(f) == 0) rename(tmp, p);
}

static int kg_has(const char *who, const char *path) {
    for (int i = 0; i < nkg; i++)
        if (!strcmp(kg[i].who, who) && !strcmp(kg[i].path, path)) return 1;
    return 0;
}

static int kg_count(const char *who, const char *sys) {
    int n = 0;
    for (int i = 0; i < nkg; i++)
        if (!strcmp(kg[i].who, who) && (!sys || !strcmp(kg[i].sys, sys))) n++;
    return n;
}

/* on: 1 in, 0 out, -1 the other way round. The new state. */
static int kg_set(const char *who, const char *sys, const char *path, int on) {
    int had = -1;
    for (int i = 0; i < nkg; i++)
        if (!strcmp(kg[i].who, who) && !strcmp(kg[i].path, path)) { had = i; break; }
    if (on < 0) on = had < 0;
    if (on && had < 0) kg_add(who, sys, path);
    else if (!on && had >= 0) { free(kg[had].path); memmove(&kg[had], &kg[had + 1], (size_t)(nkg - had - 1) * sizeof *kg); nkg--; }
    else return on;
    if (!kg_batch) kg_save(who);
    return on;
}

/* whose list Kid mode shows now: the kid player's own if it has games */
static const char *kg_active(void) {
    if (nprof && profs[prof_cur].kid && profs[prof_cur].dir[0] && kg_count(profs[prof_cur].dir, NULL) > 0) return profs[prof_cur].dir;
    return "";
}
static int kg_active_count(void) { return kg_count(kg_active(), NULL); }

/* the lists to pick for: 0 all kids, then the kid players */
static int kg_owners(int *idx) {
    int n = 0;
    idx[n++] = -1;
    for (int i = 1; i < nprof; i++) if (profs[i].kid && profs[i].dir[0]) idx[n++] = i;
    return n;
}
static const char *kg_owner_dir(int pi) { return pi == -2 ? KG_ME : pi < 0 ? "" : profs[pi].dir; }
static void kg_owner_name(int pi, int many, char *b, size_t n) {
    if (pi == -2) snprintf(b, n, "%s", tr("My shelf"));
    else if (pi < 0) snprintf(b, n, "%s", tr(many ? "All kids" : "Kid mode"));
    else snprintf(b, n, "%s %s", tr("Only"), profs[pi].name);
}

/* Kid mode's "Games" list (coll_build T_KIDS), or My shelf (T_MINE) */
static int kg_build_who(const char *who, Rom *out, int max) {
    int n = 0;
    for (int i = 0; i < nkg && n < max; i++) {
        if (strcmp(kg[i].who, who)) continue;
        int sys = find_system(kg[i].sys);
        if (sys < 0 || !file_exists(kg[i].path)) continue;
        if (out) {
            Rom *r = &out[n];
            snprintf(r->path, sizeof r->path, "%s", kg[i].path);
            const char *b = strrchr(r->path, '/');
            make_label(b ? b + 1 : r->path, r->label, sizeof r->label);
            r->sys = (short)sys;
            r->fav = 0;
            r->players = 0;
        }
        n++;
    }
    return n;
}
static int kg_build(Rom *out, int max) { return kg_build_who(kg_active(), out, max); }
static int mine_count(void) { kg_ensure(); return kg_count(KG_ME, NULL); }

/* X on a game > On my shelf */
static void mine_gm_value(char *out, size_t n) { snprintf(out, n, "%s", tr(kg_has(KG_ME, G.gm_path) ? "Yes" : "No")); }
static void mine_gm_select(void) {
    int on = kg_set(KG_ME, G.systems[G.gm_sys].id, G.gm_path, -1);
    toast(on ? "Put on My shelf" : "Taken off My shelf");
    sh_stale = 1;
    build_tiles();
}

/* ---------- X on a game > For kids ---------- */
static int kf_sel, kf_top, kf_n, kf_own[PROF_MAX + 1];

static void kg_gm_value(char *out, size_t n) {
    int own[PROF_MAX + 1], no = kg_owners(own), k = 0, last = -1;
    for (int i = 0; i < no; i++) if (kg_has(kg_owner_dir(own[i]), G.gm_path)) { k++; last = own[i]; }
    if (no == 1) snprintf(out, n, "%s", tr(k ? "Yes" : "No"));
    else if (!k) snprintf(out, n, "%s", tr("No"));
    else if (k == 1) kg_owner_name(last, 1, out, n);
    else snprintf(out, n, "%d %s", k, tr("lists"));
}

static void kg_gm_select(void) {
    int own[PROF_MAX + 1], no = kg_owners(own);
    if (no == 1) {                            /* no kid players: one list, A ticks it */
        int on = kg_set("", G.systems[G.gm_sys].id, G.gm_path, -1);
        toast(on ? "Kids can play this in Kid mode" : "Taken out of the kids' games");
        return;
    }
    kf_n = no;
    memcpy(kf_own, own, sizeof own);
    kf_sel = kf_top = 0;
    G.screen = SCR_KIDFOR;
}

static const char *kf_label(int i, char *b, size_t n) {
    char nm[64];
    kg_owner_name(kf_own[i], 1, nm, sizeof nm);
    snprintf(b, n, "%c%s  \xC2\xB7  %d game%s", kg_has(kg_owner_dir(kf_own[i]), G.gm_path) ? '\x03' : '\x04',
             nm, kg_count(kg_owner_dir(kf_own[i]), NULL), kg_count(kg_owner_dir(kf_own[i]), NULL) == 1 ? "" : "s");
    return b;
}

static void draw_kidfor(void) {
    char t[320];
    snprintf(t, sizeof t, "%s  \xC2\xB7  %s", tr("For kids"), G.gm_label);
    draw_list(t, kf_n, kf_sel, &kf_top, kf_label);
    draw_text(G.f_small, tr("A kid player plays their own list when it has games, otherwise All kids"), SCREEN_W / 2, SCREEN_H - 34 - 30, C_DIM, 1, SCREEN_W - 40);
    draw_footer("A  add / take out     B  back");
}

static void kidfor_input(enum Action a) {
    if (a == A_UP && kf_sel > 0) kf_sel--;
    if (a == A_DOWN && kf_sel < kf_n - 1) kf_sel++;
    if (a == A_BACK) { G.screen = SCR_GMENU; return; }
    if (a == A_OK) kg_set(kg_owner_dir(kf_own[kf_sel]), G.systems[G.gm_sys].id, G.gm_path, -1);
}

/* ---------- Settings > System > Kids' games: pick console by console ----------
   level 0: "Picked so far", then each console with how many are picked;
   level 1: that console's games (or the picked ones) with ticks. LEFT/RIGHT
   on level 0 changes whose list it is. */
static struct { int own[PROF_MAX + 1], nown, o, level, sel0, top0, sel, top, sys, n, mine; enum Screen ret; Rom *roms; } kp;

static const char *kp_who(void) { return kg_owner_dir(kp.own[kp.o]); }

static void kp_fill(void) {
    if (!kp.roms) kp.roms = calloc(MAX_ROMS, sizeof(Rom));
    if (!kp.roms) { kp.n = 0; return; }
    if (kp.sys >= 0) { kp.n = scan_system(&G.systems[kp.sys], kp.roms, MAX_ROMS); return; }
    kp.n = 0;                                 /* the picked ones, all consoles */
    for (int i = 0; i < nkg && kp.n < MAX_ROMS; i++) {
        if (strcmp(kg[i].who, kp_who())) continue;
        int sys = find_system(kg[i].sys);
        if (sys < 0) continue;
        Rom *r = &kp.roms[kp.n++];
        snprintf(r->path, sizeof r->path, "%s", kg[i].path);
        const char *b = strrchr(r->path, '/');
        make_label(b ? b + 1 : r->path, r->label, sizeof r->label);
        r->sys = (short)sys;
        r->fav = 0; r->players = 0;
    }
    qsort(kp.roms, (size_t)kp.n, sizeof *kp.roms, cmp_rom);
}

static void kidpick_open(void) {
    kg_load();
    if (kp.mine) kp.o = 0;
    kp.mine = 0;
    kp.ret = SCR_SETTINGS;
    kp.nown = kg_owners(kp.own);
    if (kp.o >= kp.nown) kp.o = 0;
    kp.level = 0;
    kp.sel0 = kp.top0 = 0;
    G.screen = SCR_KIDPICK;
}

/* Settings > Library > My shelf: the same picker, for your own list */
static void minepick_open_from(enum Screen ret) {
    kg_load();
    kp.ret = ret;
    kp.mine = 1;
    kp.own[0] = -2;
    kp.nown = 1;
    kp.o = 0;
    kp.level = 0;
    kp.sel0 = kp.top0 = 0;
    G.screen = SCR_KIDPICK;
}
static void minepick_open(void) { minepick_open_from(SCR_SETTINGS); }

/* My shelf in your order: the game at position from (counted among yours) to position to */
static void mine_move(int from, int to) {
    int idx[2] = {-1, -1}, k = 0;
    for (int i = 0; i < nkg; i++) {
        if (strcmp(kg[i].who, KG_ME)) continue;
        if (k == from) idx[0] = i;
        if (k == to) idx[1] = i;
        k++;
    }
    if (idx[0] < 0 || idx[1] < 0 || idx[0] == idx[1]) return;
    KgEnt e = kg[idx[0]];
    if (idx[0] < idx[1]) {                   /* those between slide down one, and the same up */
        for (int i = idx[0], j; i < idx[1]; i = j) {
            for (j = i + 1; j <= idx[1] && strcmp(kg[j].who, KG_ME); j++) ;
            kg[i] = kg[j];
        }
    } else {
        for (int i = idx[0], j; i > idx[1]; i = j) {
            for (j = i - 1; j >= idx[1] && strcmp(kg[j].who, KG_ME); j--) ;
            kg[i] = kg[j];
        }
    }
    kg[idx[1]] = e;
}

static const char *kp_label0(int i, char *b, size_t n) {
    if (i == 0) {
        int k = kg_count(kp_who(), NULL);
        snprintf(b, n, "%s  \xC2\xB7  %d game%s", tr("Picked so far"), k, k == 1 ? "" : "s");
        return b;
    }
    const System *s = &G.systems[G.vis[i - 1]];
    int k = kg_count(kp_who(), s->id);
    if (k) snprintf(b, n, "%s  \xC2\xB7  %d of %d", s->name, k, s->rom_count);
    else snprintf(b, n, "%s  \xC2\xB7  %d game%s", s->name, s->rom_count, s->rom_count == 1 ? "" : "s");
    return b;
}

static const char *kp_label1(int i, char *b, size_t n) {
    Rom *r = &kp.roms[i];
    if (kp.sys < 0) snprintf(b, n, "%c%s  \xC2\xB7  %s", kg_has(kp_who(), r->path) ? '\x03' : '\x04', r->label, sys_name(r->sys));
    else snprintf(b, n, "%c%s", kg_has(kp_who(), r->path) ? '\x03' : '\x04', r->label);
    return b;
}

static void draw_kidpick(void) {
    char nm[64], t[200];
    kg_owner_name(kp.own[kp.o], kp.nown > 1, nm, sizeof nm);
    const char *title = kp.mine ? tr("My shelf") : tr("Kids' games");
    if (kp.level == 0) {
        if (kp.mine) snprintf(t, sizeof t, "%s", title);
        else if (kp.nown > 1) snprintf(t, sizeof t, "%s  \xC2\xB7  < %s >", tr("Kids' games"), nm);
        else snprintf(t, sizeof t, "%s", tr("Kids' games"));
        draw_list(t, G.nvis + 1, kp.sel0, &kp.top0, kp_label0);
        if (kp.mine && kp.sel0 == 0) draw_text(G.f_small, "Tick the games you want on your shelf. New ones go at the end.", SCREEN_W / 2, SCREEN_H - 34 - 30, C_DIM, 1, SCREEN_W - 40);
        draw_footer(kp.nown > 1 ? "A  open     LEFT/RIGHT  whose list     B  back" : "A  open     B  back");
        return;
    }
    if (kp.mine) snprintf(t, sizeof t, "%s  \xC2\xB7  %s", nm, kp.sys >= 0 ? G.systems[kp.sys].name : tr("Picked so far"));
    else snprintf(t, sizeof t, "%s  \xC2\xB7  %s", kp.sys >= 0 ? G.systems[kp.sys].name : tr("Picked so far"), nm);
    draw_list(t, kp.n, kp.sel, &kp.top, kp_label1);
    if (!kp.n && kp.sys < 0) draw_text(G.f_small, "Open a console below and tick games with A", SCREEN_W / 2, 240, C_DIM, 1, SCREEN_W - 40);
    draw_footer(kp.sys >= 0 ? "A  tick / untick     Y  tick all / none     L/R  page     B  back" : "A  tick / untick     L/R  page     B  back");
}

static void kp_changed(void) {
    if (kid_on() || kp.mine) build_tiles();
    if (kp.mine) sh_stale = 1;
}

static void kidpick_input(enum Action a) {
    if (kp.level == 0) {
        int n = G.nvis + 1;
        if (a == A_UP && kp.sel0 > 0) kp.sel0--;
        if (a == A_DOWN && kp.sel0 < n - 1) kp.sel0++;
        if (a == A_PGUP) kp.sel0 = kp.sel0 > 8 ? kp.sel0 - 8 : 0;
        if (a == A_PGDN) kp.sel0 = kp.sel0 + 8 < n ? kp.sel0 + 8 : n - 1;
        if ((a == A_LEFT || a == A_RIGHT) && kp.nown > 1) kp.o = (kp.o + (a == A_RIGHT ? 1 : kp.nown - 1)) % kp.nown;
        if (a == A_BACK) { G.screen = kp.ret; return; }
        if (a == A_OK) {
            kp.sys = kp.sel0 == 0 ? -1 : G.vis[kp.sel0 - 1];
            kp_fill();
            kp.sel = kp.top = 0;
            kp.level = 1;
        }
        return;
    }
    if (a == A_UP && kp.sel > 0) kp.sel--;
    if (a == A_DOWN && kp.sel < kp.n - 1) kp.sel++;
    if (a == A_PGUP || a == A_LEFT) kp.sel = kp.sel > 8 ? kp.sel - 8 : 0;
    if (a == A_PGDN || a == A_RIGHT) kp.sel = kp.sel + 8 < kp.n ? kp.sel + 8 : (kp.n ? kp.n - 1 : 0);
    if (a == A_BACK) { kp.level = 0; return; }
    if (a == A_OK && kp.n) {
        Rom *r = &kp.roms[kp.sel];
        kg_set(kp_who(), G.systems[r->sys].id, r->path, -1);
        kp_changed();
    }
    if (a == A_Y && kp.sys >= 0 && kp.n) {       /* all of this console's, or none */
        int all = 1;
        for (int i = 0; i < kp.n && all; i++) all = kg_has(kp_who(), kp.roms[i].path);
        kg_batch = 1;
        for (int i = 0; i < kp.n; i++)
            if (kg_has(kp_who(), kp.roms[i].path) == all) kg_set(kp_who(), G.systems[kp.sys].id, kp.roms[i].path, !all);
        kg_batch = 0;
        kg_save(kp_who());
        toast(all ? "None of these" : "All of these");
        kp_changed();
    }
}
