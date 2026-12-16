/* Text size and font (Settings > Display), like NextUI's and muOS's font
 * pickers.
 *
 * Text size: pref ember/text_size 0 small, 1 normal (default), 2 large,
 * 3 extra large: the menu and small text a step (2 points) smaller or larger.
 * The large letters on the home tiles stay as they are.
 *
 * Font: pref ember/font, a file name. Empty = the theme's font (or Ember's
 * own, DejaVu Sans Bold). Ember brings three more (SIL Open Font License, in
 * /usr/share/ember/fonts with their licences): Atkinson Hyperlegible, made by
 * the Braille Institute to be easy to read; Comic Neue, friendly; VT323, an
 * old computer terminal. Any .ttf or .otf put in the games card's "fonts"
 * folder is offered too. A font picked here is used whatever the theme.
 */

static void pref_str(const char *name, char *out, size_t n);
static void pref_set_str(const char *name, const char *v);
static void pref_set_int(const char *name, int v);
static int pref_int(const char *name, int def);

typedef struct { char file[96], name[64]; float scale; int user; } TsFont;
#define TS_MAX 24
static TsFont ts_fonts[TS_MAX];
static int ts_n, ts_gen = 1;          /* ts_gen: bumped to make fonts_open open again */
static char ts_theme_font[PATH_LEN];  /* the theme's font, before a picked one */

static const char *TS_SIZES[4] = {"Small", "Normal", "Large", "Extra large"};
static int ts_size(void) { int s = pref_int("ember/text_size", 1); return s < 0 || s > 3 ? 1 : s; }
static int ts_size_add(void) { return (ts_size() - 1) * 2; }

/* where a font file is: Ember's, or the card's fonts folder */
static void ts_path(const TsFont *f, char *out, size_t n) {
    if (f->user) snprintf(out, n, "%s/fonts/%s", G.roms_dir, f->file);
    else snprintf(out, n, "%s/%s", SHARE("fonts"), f->file);
}

static void ts_load(void) {
    static const struct { const char *file, *name; float scale; } OWN[] = {
        {"AtkinsonHyperlegible-Bold.ttf", "Easy to read", 1.0f},
        {"ComicNeue-Bold.ttf", "Friendly", 1.05f},
        {"VT323-Regular.ttf", "Terminal", 1.35f},   /* small letters for its size */
    };
    ts_n = 0;
    memset(&ts_fonts[0], 0, sizeof ts_fonts[0]);
    snprintf(ts_fonts[0].name, sizeof ts_fonts[0].name, "%s", "Theme's font");
    ts_fonts[0].scale = 1.0f;
    ts_n = 1;
    for (size_t i = 0; i < sizeof OWN / sizeof *OWN && ts_n < TS_MAX; i++) {
        TsFont *f = &ts_fonts[ts_n];
        memset(f, 0, sizeof *f);
        snprintf(f->file, sizeof f->file, "%s", OWN[i].file);
        snprintf(f->name, sizeof f->name, "%s", OWN[i].name);
        f->scale = OWN[i].scale;
        char p[PATH_LEN];
        ts_path(f, p, sizeof p);
        if (file_exists(p)) ts_n++;
    }
    char d[PATH_LEN];
    snprintf(d, sizeof d, "%s/fonts", G.roms_dir);
    DIR *dir = opendir(d);
    if (!dir) return;
    struct dirent *e;
    while ((e = readdir(dir)) && ts_n < TS_MAX) {
        const char *dot = strrchr(e->d_name, '.');
        if (e->d_name[0] == '.' || !dot || (strcasecmp(dot, ".ttf") && strcasecmp(dot, ".otf"))) continue;
        if (strlen(e->d_name) >= sizeof ts_fonts[0].file) continue;
        TsFont *f = &ts_fonts[ts_n++];
        memset(f, 0, sizeof *f);
        snprintf(f->file, sizeof f->file, "%s", e->d_name);
        snprintf(f->name, sizeof f->name, "%.*s", (int)(dot - e->d_name), e->d_name);
        f->scale = 1.0f;
        f->user = 1;
    }
    closedir(dir);
}

/* the picked font, 0 = the theme's */
static int ts_current(void) {
    if (!ts_n) ts_load();
    char v[96] = "";
    pref_str("ember/font", v, sizeof v);
    if (!v[0]) return 0;
    for (int i = 1; i < ts_n; i++) if (!strcmp(ts_fonts[i].file, v)) return i;
    return 0;                         /* gone from the card: the theme's */
}

/* fonts_open: the font to use instead of the theme's (1), and its size scale */
static int ts_font(char *out, size_t n, float *scale) {
    int i = ts_current();
    *scale = ts_fonts[i].scale;
    if (i == 0) return 0;
    ts_path(&ts_fonts[i], out, n);
    return 1;
}

static void fonts_open(const char *path);
static void ts_apply(void) {
    ts_gen++;
    tcache_clear();
    fonts_open(ts_theme_font[0] ? ts_theme_font : G.base_font);
}

/* Settings rows */
static void ts_font_value(char *out, size_t n) {
    snprintf(out, n, "< %s >", tr(ts_fonts[ts_current()].name));
}
static void ts_font_step(int d) {
    ts_load();                        /* fonts put on the card since */
    int i = ((ts_current() + d) % ts_n + ts_n) % ts_n;
    pref_set_str("ember/font", i ? ts_fonts[i].file : "");
    ts_apply();
}
static void ts_size_step(int d) {
    pref_set_int("ember/text_size", (ts_size() + d + 4) % 4);
    ts_apply();
}
