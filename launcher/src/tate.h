/* Tate mode: arcade games with an upright screen (vertical shooters, Pac-Man,
 * Galaga...) played with the handheld held sideways, so the picture fills the
 * long side of the screen instead of a narrow strip in the middle (on the
 * RG34XX's 720x480 a 3:4 game grows from 360x480 to 640x480).
 *
 * Like Knulli's Tate mode for the RG34XX. Handheld only.
 *
 * How it is done, for one game:
 *  - the arcade core shows the game as its cabinet's monitor did, on its side:
 *    FinalBurn Neo's "Vertical mode" = "TATE" (only upright games turn),
 *    MAME 2003-Plus / MAME 2003's "TATE Mode" = "enabled". The game's top
 *    is then at the device's right edge: held with the D-pad at the bottom.
 *  - D-pad at the top: RetroArch also turns the picture half way round
 *    (video_rotation = 2, added to the core's own turn).
 *  - ember-padd turns the built-in D-pad with it (/run/ember-tate: 1 = D-pad
 *    at the bottom, 2 = at the top), so up on the D-pad is up in the game.
 *    Other controllers are left alone.
 *
 * Which games: /etc/ember/vertical-arcade.txt (tools/gen-vertical.py, from
 * MAME 2003-Plus's game list), by the file's short name. Any arcade game can
 * also be set by hand: X on the game > Hold it.
 *
 * Settings > Display > Upright arcade games: pref ember/tate 0 upright (as
 * before), 1 sideways with the D-pad at the bottom, 2 at the top. Per game:
 * games.txt key "tate" 0/1/2, none = the setting.
 *
 * GUESS (untested on a device): the direction the cores turn the picture
 * (worked out from FBNeo's SetRotation(); MAME 2003's assumed the same), and
 * MAME 2003's option name. */

/* TATE_NAMES: in main.c, beside the other Settings names */

static int tate_core(const char *core) {
    return !strcmp(core, "fbneo") || !strcmp(core, "mame2003_plus") || !strcmp(core, "mame2003");
}

/* the game's short name ("galaga" for .../galaga.zip) is in the list */
static int tate_listed(const char *rom) {
    static char *list;                    /* "\ngalaga\npacman\n..." */
    static int loaded;
    if (!loaded) {
        loaded = 1;
        FILE *f = fopen(env_or("EMBER_VERTICAL", "/etc/ember/vertical-arcade.txt"), "r");
        if (f) {
            size_t len = 1, cap = 16384;
            list = malloc(cap);
            if (list) {
                list[0] = '\n';
                char line[128];
                while (fgets(line, sizeof line, f)) {
                    if (line[0] == '#' || line[0] == '\n') continue;
                    size_t l = strcspn(line, "\r\n");
                    if (len + l + 2 > cap) { cap *= 2; char *nl = realloc(list, cap); if (!nl) break; list = nl; }
                    memcpy(list + len, line, l);
                    len += l;
                    list[len++] = '\n';
                }
                list[len] = 0;
            }
            fclose(f);
        }
    }
    if (!list) return 0;
    const char *b = strrchr(rom, '/');
    char key[160];
    snprintf(key, sizeof key, "\n%s", b ? b + 1 : rom);
    char *dot = strrchr(key, '.');
    if (dot) *dot = 0;
    size_t kl = strlen(key);
    if (kl < 2 || kl + 2 > sizeof key) return 0;
    for (char *c = key; *c; c++) *c = (char)tolower((unsigned char)*c);
    key[kl] = '\n';
    key[kl + 1] = 0;
    return strstr(list, key) != NULL;
}

/* how this game is held: 0 upright, 1 D-pad at the bottom, 2 at the top */
static int tate_mode_for(int sys, const char *rom) {
    if (DESKTOP || sys < 0 || sys >= G.nsys || !tate_core(G.systems[sys].core)) return 0;
    int m = gopt_int(rom, "tate", -1);
    if (m >= 0 && m <= 2) return m;
    return tate_listed(rom) ? pref_int("ember/tate", 0) % 3 : 0;
}

/* before the game starts: the core's option, the D-pad, and a word on how to
   hold it. cfg: the launch's --appendconfig file */
static void tate_game_start(int sys, const char *rom, const char *cfg) {
    const char *run = env_or("EMBER_TATE_RUN", RP("/run/ember-tate"));
    if (DESKTOP) return;
    const char *core = G.systems[sys].core;
    int m = tate_mode_for(sys, rom);
    static const struct { const char *core, *dir, *key, *on; } OPT[3] = {
        {"fbneo", "FinalBurn Neo", "fbneo-vertical-mode", "TATE"},
        {"mame2003_plus", "MAME 2003-Plus", "mame2003-plus_tate_mode", "enabled"},
        {"mame2003", "MAME 2003", "mame2003_tate_mode", "enabled"},
    };
    for (int i = 0; i < 3; i++) {
        if (strcmp(core, OPT[i].core)) continue;
        char dir[PATH_LEN + 64], opt[PATH_LEN * 2 + 64];
        snprintf(dir, sizeof dir, "%s/%s", G.ra_config_dir, OPT[i].dir);
        snprintf(opt, sizeof opt, "%s/%s.opt", dir, OPT[i].dir);
        opt_file_set(opt, OPT[i].key, m ? OPT[i].on : "disabled", m != 0);
    }
    /* always written: RetroArch keeps it in retroarch.cfg when it closes */
    FILE *f = cfg ? fopen(cfg, "a") : NULL;
    if (f) { fprintf(f, "video_rotation = \"%d\"\n", m == 2 ? 2 : 0); fclose(f); }
    if (m) write_int_file(run, m); else unlink(run);
    if (m) splash(tr("Turn it sideways"), tr(m == 1 ? "Hold it with the D-pad at the bottom" : "Hold it with the D-pad at the top"),
                  tr("Change it with X on the game > Hold it"), 1500);
}

/* the game menu's "Hold it" row */
static int tate_gm_show(int sys, const char *rom) {
    (void)rom;
    return !DESKTOP && sys >= 0 && sys < G.nsys && tate_core(G.systems[sys].core);
}
static void tate_gm_value(int sys, const char *rom, char *out, size_t n) {
    int m = gopt_int(rom, "tate", -1);
    if (m >= 0 && m <= 2) snprintf(out, n, "< %s >", tr(TATE_SHORT[m]));
    else if (!tate_listed(rom)) snprintf(out, n, "< %s: %s >", tr("Auto"), tr("a wide game"));
    else snprintf(out, n, "< %s: %s >", tr("Default"), tr(TATE_SHORT[tate_mode_for(sys, rom)]));
}
static void tate_gm_change(const char *rom, int d) {
    int m = gopt_int(rom, "tate", -1) + d;     /* -1 = default */
    if (m < -1) m = 2;
    if (m > 2) m = -1;
    char v[8];
    snprintf(v, sizeof v, "%d", m);
    gopt_set(rom, "tate", m >= 0 ? v : NULL);
}
