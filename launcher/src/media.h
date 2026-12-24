/* ---------- Music and Videos: Ember's own players ----------
 *
 * Included into main.c. Both screens use SCR_MUSIC (md_videos says which).
 *
 * Music: ROMS/music (and music/ on the second card), in any folders
 * (Artist/Album/01 Song.mp3). The top is a menu: Playlists, Artists, Albums,
 * Album covers (a grid), Songs, Genres, Composers (by the songs' tags, below),
 * Shuffle songs, Folders and Internet radio. A on a song plays its list from there (an album, an
 * artist's songs, a folder, a playlist), X plays it shuffled, Y adds it to
 * the quick list (playlists, below). START on Now playing: sleep timer,
 * rating (0-5), shuffle (off, songs, albums) and repeat; Playlists also has
 * Most played, Recently added and Top rated. Gapless: an album's next songs
 * (same folder and file type) play in the same ffmpeg stream; volume
 * leveling uses the songs' ReplayGain tags. A USB DAC takes the sound while
 * it is plugged in (ember-volume) and a song goes on there at its own rate;
 * Bluetooth headphones get a codec choice (ember-bt codec). Now playing shows the
 * cover (cover.jpg/folder.jpg beside the songs, or the one inside the file),
 * the song's title, artist and album (ffprobe, else the folder names), time
 * and progress, shuffle and repeat. ffmpeg plays to the sound card, so it
 * goes on while you browse. In games: Settings > Sound > Music in games
 * (ember/music_games: 0 off, 1 quieter, 2 same volume). On the handheld that
 * needs ALSA's dmix in front of the sound card (ember-volume mix), and it is
 * only kept on when /etc/asound.conf has it (not on Bluetooth): the game must
 * never lose its sound to the music. Off: the music waits and goes on after.
 * While music plays and nobody touches the device, the screen goes off
 * instead of the device going to sleep; any button turns it back on.
 * Hold: while music plays in the launcher, a short power press turns the
 * screen off instead of sleeping (ember-hwd asks, by /run/ember-music-on and
 * SIGUSR2), and then the buttons do nothing (in a pocket) until the power
 * button turns the screen on again. In a game the power button sleeps.
 * Sound quality: with Music in games off, on the speaker and headphone jack,
 * a song goes out at its own rate (24-bit files as 32-bit samples) instead
 * of 48 kHz 16-bit (mu_direct_why); Now playing says what the file is and
 * what is really done with it ("FLAC 24-bit/96 kHz - played at 96 kHz").
 *
 * Internet radio (like muOS's Wasabi): a station is a small text file,
 * <Station name>.radio, with its stream address on the first line (more lines:
 * other addresses to try; "# ..." lines are notes, "genre: ..." is shown).
 * Ember brings a few under "Internet radio" (/usr/share/ember/radio, game
 * music first); your own go anywhere in music/, e.g. music/Radio/. They play
 * like songs (L/R: the next station), in games too, need Wi-Fi, and a dropped
 * stream reconnects by itself. A picture <Station name>.png/.jpg beside the
 * file is its cover.
 *
 * Videos: ROMS/videos (and videos/ on the second card), MP4/MKV/AVI/WEBM...
 * played full screen through the video preview pipe (pv, main.c) with sound.
 * Pause, seek, next; each video picks up where you stopped it
 * (DATA/video-resume).
 * Chapters come from "<video>.chapters.txt" beside it, or from inside the file.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

static int md_videos;                       /* SCR_MUSIC shows: 0 Music, 1 Videos */
static enum Screen md_ret = SCR_HOME;

/* whether this build can play (ffmpeg is there) */
static int md_available(void) {
#if defined(__ANDROID__) || defined(_WIN32)
    return 0;                               /* no ffmpeg sound output there yet */
#else
    static int have = -1;
    if (have < 0) have = pf_find_program("ffmpeg");
    return have;
#endif
}

static int md_ext(const char *n, const char *const *ok) {
    const char *d = strrchr(n, '.');
    if (!d) return 0;
    for (int i = 0; ok[i]; i++) if (!strcasecmp(d, ok[i])) return 1;
    return 0;
}
static const char *const MU_EXT[] = {".mp3", ".ogg", ".flac", ".m4a", ".opus", ".wav", ".aac", ".wma", ".radio", NULL};
static int mu_is_radio(const char *path) { const char *d = strrchr(path, '.'); return d && !strcasecmp(d, ".radio"); }
/* a station's n-th stream address (0 first); 0 when it has no more */
static int radio_url(const char *path, int n, char *out, size_t sz, char *genre, size_t gsz) {
    FILE *f = fopen(path, "r");
    if (genre && gsz) genre[0] = 0;
    if (!f) return 0;
    char line[1024];
    int k = 0, found = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *l = line;
        while (*l == ' ' || *l == '\t') l++;
        if (!strncasecmp(l, "genre:", 6) && genre) { l += 6; while (*l == ' ') l++; snprintf(genre, gsz, "%s", l); continue; }
        if (strncmp(l, "http://", 7) && strncmp(l, "https://", 8)) continue;
        if (k++ == n && !found) { snprintf(out, sz, "%s", l); found = 1; }
    }
    fclose(f);
    return found;
}
static const char *const VD_EXT[] = {".mp4", ".mkv", ".avi", ".webm", ".mov", ".m4v", ".mpg", ".mpeg", ".wmv", ".flv", ".3gp", ".ts", NULL};

/* "1:05:09" or "4:07" */
static void md_time(double s, char *out, size_t n) {
    long t = s > 0 ? (long)s : 0;
    if (t >= 3600) snprintf(out, n, "%ld:%02ld:%02ld", t / 3600, t / 60 % 60, t % 60);
    else snprintf(out, n, "%ld:%02ld", t / 60, t % 60);
}

/* the file's name without its folder and type */
static void md_base(const char *path, char *out, size_t n) {
    const char *b = strrchr(path, '/');
    snprintf(out, n, "%s", b ? b + 1 : path);
    char *dot = strrchr(out, '.');
    if (dot && dot != out) *dot = 0;
}

/* what a song is made of: its sound's codec, rate and bits (lossless files),
   and the bit rate (lossy ones); 0/"" when not known */
typedef struct { char codec[24]; int rate, bits, kbps; } MdFmt;
static MdFmt md_fmt;                        /* filled by the last md_probe */

/* ffprobe: length in seconds, and the title/artist/album tags (any may stay
   empty), and md_fmt. 0 when ffprobe isn't there or knows nothing. */
static double md_probe(const char *path, char *title, char *artist, char *album, size_t n) {
    if (title) title[0] = 0;
    if (artist) artist[0] = 0;
    if (album) album[0] = 0;
    memset(&md_fmt, 0, sizeof md_fmt);
    char *argv[] = {"ffprobe", "-v", "quiet", "-select_streams", "a:0", "-show_entries",
                    "format=duration,bit_rate:format_tags=title,artist,album:stream=codec_name,sample_rate,bits_per_raw_sample,bits_per_sample",
                    "-of", "default=nw=1", (char *)path, NULL};
    int fd;
    pf_pid pid = pf_spawn_reader(argv, PF_NO_INPUT | PF_WITH_PARENT, &fd, 0, 0);
    if (pid < 0) return 0;
    char buf[4096];
    size_t have = 0;
    long r;
    while (have < sizeof buf - 1 && (r = pf_read(fd, buf + have, sizeof buf - 1 - have)) > 0) have += (size_t)r;
    buf[have] = 0;
    pf_close(fd);
    pf_wait(pid);
    double dur = 0;
    for (char *line = strtok(buf, "\r\n"); line; line = strtok(NULL, "\r\n")) {
        if (!strncmp(line, "duration=", 9)) dur = atof(line + 9);
        else if (!strncmp(line, "codec_name=", 11)) snprintf(md_fmt.codec, sizeof md_fmt.codec, "%s", line + 11);
        else if (!strncmp(line, "sample_rate=", 12)) md_fmt.rate = atoi(line + 12);
        else if (!strncmp(line, "bits_per_raw_sample=", 20) && atoi(line + 20) > 0) md_fmt.bits = atoi(line + 20);
        else if (!strncmp(line, "bits_per_sample=", 16) && atoi(line + 16) > 0 && !md_fmt.bits) md_fmt.bits = atoi(line + 16);
        else if (!strncmp(line, "bit_rate=", 9)) md_fmt.kbps = atoi(line + 9) / 1000;
        else if (title && !strncasecmp(line, "TAG:title=", 10)) snprintf(title, n, "%s", line + 10);
        else if (artist && !strncasecmp(line, "TAG:artist=", 11)) snprintf(artist, n, "%s", line + 11);
        else if (album && !strncasecmp(line, "TAG:album=", 10)) snprintf(album, n, "%s", line + 10);
    }
    return dur;
}

/* ================= library: the files under the music or videos folders ================= */

#define MD_MAX 4000
typedef struct {
    char (*files)[PATH_LEN];
    int n;
    char roots[4][PATH_LEN];
    int nroots;
} MdLib;
static MdLib mu_lib, vd_lib;

static void md_scan_dir(MdLib *L, const char *dir, int depth, const char *const *ext) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && L->n < MD_MAX) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_LEN];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode) && depth < 5) md_scan_dir(L, p, depth + 1, ext);
        else if (S_ISREG(st.st_mode) && md_ext(e->d_name, ext)) snprintf(L->files[L->n++], PATH_LEN, "%s", p);
    }
    closedir(d);
}

/* by folder, then name: an album's tracks stay together and in order */
static int md_cmp(const void *a, const void *b) { return strcasecmp((const char *)a, (const char *)b); }

static void md_scan(MdLib *L, const char *folder, const char *const *ext) {
    if (!L->files) L->files = calloc(MD_MAX, PATH_LEN);
    if (!L->files) return;
    L->n = 0;
    L->nroots = 0;
    snprintf(L->roots[L->nroots++], PATH_LEN, "%s/%s", G.roms_dir, folder);
    for (int r = 0; r < G.nroots && L->nroots < 4; r++)
        snprintf(L->roots[L->nroots++], PATH_LEN, "%s/%s", G.roots[r], folder);
    /* Ember's own radio stations, as a folder of the music */
    if (ext == MU_EXT && L->nroots < 4) snprintf(L->roots[L->nroots++], PATH_LEN, "%s", env_or("EMBER_RADIO", SHARE("radio")));
    for (int r = 0; r < L->nroots; r++) md_scan_dir(L, L->roots[r], 0, ext);
    qsort(L->files, (size_t)L->n, PATH_LEN, md_cmp);
}

/* one line of the library: a folder, a file, or (at the top) a shortcut */
enum { ME_FILE, ME_DIR, ME_SHUFFLE, ME_ALL, ME_SAVE, ME_CLEAR };   /* ME_SAVE, ME_CLEAR: under the quick list */
typedef struct { char name[256]; char path[PATH_LEN]; int kind, idx, count; } MdEnt;
static MdEnt *md_ents;
static int md_nents, md_sel, md_top;
static char md_dir[PATH_LEN];               /* the folder shown; "" = the top */
static char md_back_to[PATH_LEN];           /* after B: stand on the folder we came from */

static int md_ent_cmp(const void *a, const void *b) {
    const MdEnt *x = a, *y = b;
    if (x->kind != y->kind) return y->kind - x->kind;          /* folders first */
    return x->kind == ME_DIR ? strcasecmp(x->name, y->name) : x->idx - y->idx;   /* files: as sorted */
}

static void md_children(MdLib *L, const char *dir) {
    size_t len = strlen(dir);
    int first = md_nents;
    for (int i = 0; i < L->n && md_nents < MD_MAX; i++) {
        const char *f = L->files[i];
        if (strncmp(f, dir, len) || f[len] != '/') continue;
        const char *rest = f + len + 1, *slash = strchr(rest, '/');
        if (slash) {
            char path[PATH_LEN];
            snprintf(path, sizeof path, "%.*s", (int)(slash - f), f);
            int k;
            for (k = first; k < md_nents; k++) if (md_ents[k].kind == ME_DIR && !strcmp(md_ents[k].path, path)) break;
            if (k < md_nents) { md_ents[k].count++; continue; }
            MdEnt *e = &md_ents[md_nents++];
            snprintf(e->path, sizeof e->path, "%s", path);
            snprintf(e->name, sizeof e->name, "%.*s", (int)(slash - rest), rest);
            e->kind = ME_DIR; e->idx = i; e->count = 1;
        } else {
            MdEnt *e = &md_ents[md_nents++];
            snprintf(e->path, sizeof e->path, "%s", f);
            md_base(f, e->name, sizeof e->name);
            e->kind = ME_FILE; e->idx = i; e->count = 1;
        }
    }
    qsort(md_ents + first, (size_t)(md_nents - first), sizeof *md_ents, md_ent_cmp);
}

static MdLib *md_lib(void) { return md_videos ? &vd_lib : &mu_lib; }

/* the music's top and its lists by tag (below): 1 when it filled md_ents */
#define MD_V '\x01'                        /* md_dir: a list by tag, not a folder */
#define MD_SEP '\x1f'
static int mu_tag_list(const char *dir);

static void md_list(void) {
    MdLib *L = md_lib();
    if (!md_ents) md_ents = calloc(MD_MAX + 2, sizeof *md_ents);
    if (!md_ents) return;
    md_nents = 0;
    if (!md_videos && (!md_dir[0] || md_dir[0] == MD_V)) mu_tag_list(md_dir);
    else if (!md_dir[0]) {
        int songs = 0;                      /* (not counting radio stations) */
        for (int i = 0; i < L->n; i++) songs += !mu_is_radio(L->files[i]);
        if (!md_videos && songs > 1) {
            md_ents[md_nents++] = (MdEnt){"Shuffle all songs", "", ME_SHUFFLE, -1, songs};
            md_ents[md_nents++] = (MdEnt){"All songs", "", ME_ALL, -1, songs};
        }
        for (int r = 0; r < L->nroots; r++) md_children(L, L->roots[r]);
    } else md_children(L, md_dir);
    md_sel = md_top = 0;
    for (int i = 0; md_back_to[0] && i < md_nents; i++)
        if (!strcmp(md_ents[i].path, md_back_to)) md_sel = i;
    md_back_to[0] = 0;
}

/* the files in a folder and its folders ("" = all): first index, count (sorted, so they're together) */
static int md_range(MdLib *L, const char *dir, int *first) {
    size_t len = strlen(dir);
    int a = -1, n = 0;
    for (int i = 0; i < L->n; i++)
        if (!len || (!strncmp(L->files[i], dir, len) && L->files[i][len] == '/')) { if (a < 0) a = i; n++; }
    *first = a < 0 ? 0 : a;
    return n;
}

/* ================= music by its tags: Artists, Albums, Songs, Genres, Composers =================
 * The top of Music is a menu, like a classic music player's: Artists, Albums,
 * Songs, Genres, Composers, Shuffle songs, Folders, Internet radio. Tags come
 * from ember-music-tags (DATA/music-tags.tsv, read in the background, only
 * new and changed songs each time); until a song's are read, its folders
 * stand in (music/Artist/Album/01 Song.mp3). A list by tag has md_dir =
 * MD_V, a letter (A artists, L albums, S songs, G genres, C composers,
 * F folders) and each name chosen after an MD_SEP, so the queue, resume and
 * B work as for folders. Artists group by album artist (compilations stay
 * one album); an album's songs go by disc and track. */
typedef struct { char title[128], artist[96], aartist[96], album[96], genre[48], composer[96]; short track, disc; long mtime; } MuTag;
static MuTag *mu_tags;                      /* one per mu_lib file */
static time_t mu_tags_mtime;
static pf_pid mu_tags_pid;
static Uint32 mu_tags_next;

static const char *mu_tags_file(void) {
    static char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/music-tags.tsv", G.data_dir);
    return p;
}
static const char *mu_radio_root(void) { return env_or("EMBER_RADIO", SHARE("radio")); }

/* what the folders and the file name say: Artist/Album/01 Song.mp3 */
static void mu_tag_guess(int i) {
    MuTag *t = &mu_tags[i];
    memset(t, 0, sizeof *t);
    const char *f = mu_lib.files[i];
    md_base(f, t->title, sizeof t->title);
    char *p = t->title;
    if (isdigit((unsigned char)p[0]) && isdigit((unsigned char)p[1])) {
        char *e;
        long n = strtol(p, &e, 10);
        if (n > 0 && n < 1000 && (*e == ' ' || *e == '.' || *e == '-' || *e == '_')) {
            while (*e == ' ' || *e == '.' || *e == '-' || *e == '_') e++;
            if (*e) { t->track = (short)n; memmove(p, e, strlen(e) + 1); }
        }
    }
    const char *rel = NULL;
    for (int r = 0; r < mu_lib.nroots && !rel; r++) {
        size_t n = strlen(mu_lib.roots[r]);
        if (!strncmp(f, mu_lib.roots[r], n) && f[n] == '/') rel = f + n + 1;
    }
    if (!rel) return;
    const char *c[8];
    int nc = 0;
    c[nc++] = rel;
    for (const char *q = rel; *q && nc < 8; q++) if (*q == '/') c[nc++] = q + 1;
    /* c[nc-1] is the file; the folder before it the album, the one before that the artist */
    if (nc >= 2) snprintf(t->album, sizeof t->album, "%.*s", (int)(c[nc - 1] - c[nc - 2] - 1), c[nc - 2]);
    if (nc >= 3) snprintf(t->artist, sizeof t->artist, "%.*s", (int)(c[nc - 2] - c[nc - 3] - 1), c[nc - 3]);
    snprintf(t->aartist, sizeof t->aartist, "%s", t->artist);
}

static int mu_find(const char *path) {
    int lo = 0, hi = mu_lib.n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcasecmp(mu_lib.files[mid], path);
        if (!c) return strcmp(mu_lib.files[mid], path) ? -1 : mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

/* mu_tags from music-tags.tsv, and the folders where it has nothing */
static void mu_tags_load(void) {
    if (!mu_lib.n || !mu_lib.files) return;
    if (!mu_tags) mu_tags = calloc(MD_MAX, sizeof *mu_tags);
    if (!mu_tags) return;
    for (int i = 0; i < mu_lib.n; i++) mu_tag_guess(i);
    struct stat st;
    mu_tags_mtime = stat(mu_tags_file(), &st) == 0 ? st.st_mtime : 0;
    FILE *f = fopen(mu_tags_file(), "r");
    if (!f) return;
    static char line[PATH_LEN + 1200];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *fld[13];
        int n = 0;
        for (char *q = line; n < 13;) {
            fld[n++] = q;
            char *tab = strchr(q, '\t');
            if (!tab) break;
            *tab = 0;
            q = tab + 1;
        }
        if (n < 13) continue;
        int i = mu_find(fld[0]);
        if (i < 0) continue;
        MuTag *t = &mu_tags[i];
        /* path mtime size title artist album_artist album track disc genre year composer seconds */
        if (fld[3][0]) snprintf(t->title, sizeof t->title, "%s", fld[3]);
        if (fld[4][0]) snprintf(t->artist, sizeof t->artist, "%s", fld[4]);
        if (fld[5][0] || fld[4][0]) snprintf(t->aartist, sizeof t->aartist, "%s", fld[5][0] ? fld[5] : fld[4]);
        if (fld[6][0]) snprintf(t->album, sizeof t->album, "%s", fld[6]);
        if (fld[7][0]) t->track = (short)atoi(fld[7]);
        if (fld[8][0]) t->disc = (short)atoi(fld[8]);
        t->mtime = atol(fld[1]);
        snprintf(t->genre, sizeof t->genre, "%s", fld[9]);
        snprintf(t->composer, sizeof t->composer, "%s", fld[11]);
    }
    fclose(f);
}

/* ember-music-tags in the background, for the songs it hasn't read yet */
static void mu_tags_scan(void) {
    if (mu_tags_pid > 0 || !mu_lib.n) return;
    char *argv[8];
    int n = 0;
    argv[n++] = "ember-music-tags";
    argv[n++] = (char *)mu_tags_file();
    for (int r = 0; r < mu_lib.nroots && n < 7; r++)
        if (strcmp(mu_lib.roots[r], mu_radio_root())) argv[n++] = mu_lib.roots[r];
    argv[n] = NULL;
    mu_tags_pid = pf_spawn(argv, PF_QUIET);
}

/* fields: a album artist, l album, g genre, c composer, t title; n disc and track */
static const char *mu_fval(int i, char k) {
    MuTag *t = &mu_tags[i];
    switch (k) {
    case 'a': return t->aartist;
    case 'l': return t->album;
    case 'g': return t->genre;
    case 'c': return t->composer;
    default: return t->title;
    }
}
static const char *mu_sort_by;
static int mu_sort_cmp(const void *x, const void *y) {
    int a = *(const int *)x, b = *(const int *)y;
    for (const char *k = mu_sort_by; *k; k++) {
        int c;
        if (*k == 'n') c = mu_tags[a].disc != mu_tags[b].disc ? mu_tags[a].disc - mu_tags[b].disc : mu_tags[a].track - mu_tags[b].track;
        else c = strcasecmp(mu_fval(a, *k), mu_fval(b, *k));
        if (c) return c;
    }
    return a - b;                           /* then by path */
}
/* whether songs a and b have the same fields ks */
static int mu_same(int a, int b, const char *ks) {
    for (; *ks; ks++) if (strcasecmp(mu_fval(a, *ks), mu_fval(b, *ks))) return 0;
    return 1;
}
/* what each name chosen in a kind of list is: A artist, album; G genre, artist, album ... */
static const char *mu_kind_fields(char k) {
    return k == 'A' || k == 'L' ? "al" : k == 'G' ? "gal" : k == 'C' ? "c" : "";
}
static const char *mu_kind_name(char k) {
    return k == 'A' ? "Artists" : k == 'L' ? "Albums" : k == 'S' ? "Songs" : k == 'G' ? "Genres" : k == 'C' ? "Composers" : k == 'P' ? "Playlists" : k == 'V' ? "Album covers" : "Folders";
}
static const char *mu_unknown(char k) {
    return k == 'a' ? "Unknown artist" : k == 'l' ? "Unknown album" : k == 'g' ? "Unknown genre" : "Unknown";
}

/* the names chosen in a list by tag; their number */
static int mu_vparse(const char *dir, const char *comp[4], int len[4]) {
    int n = 0;
    for (const char *p = strchr(dir, MD_SEP); p && n < 4; p = strchr(p + 1, MD_SEP)) {
        comp[n] = p + 1;
        const char *e = strchr(p + 1, MD_SEP);
        len[n] = e ? (int)(e - p - 1) : (int)strlen(p + 1);
        n++;
    }
    return n;
}

/* ---------- ratings and play counts (DATA/music-stats.tsv) ----------
 * One line per song: path, rating (0-5), times played, last played. A song
 * counts as played after 30 s (or its end, when shorter). Lines for songs
 * not here now (the other card out) are kept as they are. */
static unsigned char *mu_rating;
static int *mu_plays;
static long *mu_lastp;
static char **mu_stats_other;               /* lines of songs not in the library now */
static int mu_nother;

static const char *mu_stats_file(void) {
    static char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/music-stats.tsv", G.data_dir);
    return p;
}
static int mu_find(const char *path);
static void mu_stats_load(void) {
    if (!mu_rating) { mu_rating = calloc(MD_MAX, 1); mu_plays = calloc(MD_MAX, sizeof *mu_plays); mu_lastp = calloc(MD_MAX, sizeof *mu_lastp); }
    if (!mu_rating || !mu_plays || !mu_lastp) return;
    memset(mu_rating, 0, MD_MAX);
    memset(mu_plays, 0, MD_MAX * sizeof *mu_plays);
    memset(mu_lastp, 0, MD_MAX * sizeof *mu_lastp);
    for (int i = 0; i < mu_nother; i++) free(mu_stats_other[i]);
    mu_nother = 0;
    FILE *f = fopen(mu_stats_file(), "r");
    if (!f) return;
    char line[PATH_LEN + 64];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *t1 = strchr(line, '\t');
        if (!t1) continue;
        *t1 = 0;
        int i = mu_find(line);
        if (i < 0) {
            *t1 = '\t';
            if (mu_nother % 64 == 0) mu_stats_other = realloc(mu_stats_other, (size_t)(mu_nother + 64) * sizeof *mu_stats_other);
            if (mu_stats_other) mu_stats_other[mu_nother++] = strdup(line);
            continue;
        }
        int r = 0, n = 0;
        long last = 0;
        sscanf(t1 + 1, "%d\t%d\t%ld", &r, &n, &last);
        mu_rating[i] = (unsigned char)(r < 0 ? 0 : r > 5 ? 5 : r);
        mu_plays[i] = n;
        mu_lastp[i] = last;
    }
    fclose(f);
}
static void mu_stats_save(void) {
    if (!mu_rating) return;
    char tmp[PATH_LEN + 8];
    snprintf(tmp, sizeof tmp, "%s.tmp", mu_stats_file());
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    for (int i = 0; i < mu_lib.n; i++)
        if (mu_rating[i] || mu_plays[i]) fprintf(f, "%s\t%d\t%d\t%ld\n", mu_lib.files[i], mu_rating[i], mu_plays[i], mu_lastp[i]);
    for (int i = 0; i < mu_nother; i++) fprintf(f, "%s\n", mu_stats_other[i]);
    fclose(f);
    rename(tmp, mu_stats_file());
}

/* ---------- playlists: .m3u and .m3u8 files in the music folders, and the quick list ----------
 * Any .m3u/.m3u8 under music/ (Playlists/ is the usual place) is a playlist:
 * one song per line, relative to the playlist or absolute ("#" lines are
 * notes). A song another handheld wrote as /mnt/SDCARD/Music/... is found
 * by the part after "music/". The quick list (DATA/quick-list.m3u8) is the
 * songs added with Y in the lists, kept until cleared; "Save as a playlist"
 * writes it to music/Playlists/. */
#define MU_PL_MAX 300
static char (*mu_pls)[PATH_LEN];
static int mu_npls;
static const char *const PL_EXT[] = {".m3u", ".m3u8", NULL};

static const char *mu_quick_file(void) {
    static char p[PATH_LEN];
    snprintf(p, sizeof p, "%s/quick-list.m3u8", G.data_dir);
    return p;
}

/* the list shown is the quick list */
static int mu_in_quick(void) {
    const char *sep = md_dir[0] == MD_V && md_dir[1] == 'P' ? strchr(md_dir, MD_SEP) : NULL;
    return sep && !strcmp(sep + 1, mu_quick_file());
}

static void mu_pls_scan_dir(const char *dir, int depth) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && mu_npls < MU_PL_MAX) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_LEN];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) != 0) continue;
        if (S_ISDIR(st.st_mode) && depth < 5) mu_pls_scan_dir(p, depth + 1);
        else if (S_ISREG(st.st_mode) && md_ext(e->d_name, PL_EXT)) snprintf(mu_pls[mu_npls++], PATH_LEN, "%s", p);
    }
    closedir(d);
}
static int mu_pl_cmp(const void *a, const void *b) {
    const char *x = strrchr((const char *)a, '/'), *y = strrchr((const char *)b, '/');
    return strcasecmp(x ? x + 1 : a, y ? y + 1 : b);
}
static void mu_pls_scan(void) {
    if (!mu_pls) mu_pls = calloc(MU_PL_MAX, PATH_LEN);
    if (!mu_pls) return;
    mu_npls = 0;
    for (int r = 0; r < mu_lib.nroots; r++)
        if (strcmp(mu_lib.roots[r], mu_radio_root())) mu_pls_scan_dir(mu_lib.roots[r], 0);
    qsort(mu_pls, (size_t)mu_npls, PATH_LEN, mu_pl_cmp);
}

/* "a/b/../c/./d" -> "a/c/d", in place */
static void mu_path_tidy(char *p) {
    char out[PATH_LEN] = "";
    char *save = NULL, *tok, tmp[PATH_LEN];
    snprintf(tmp, sizeof tmp, "%s", p);
    int abs = p[0] == '/';
    for (tok = strtok_r(tmp, "/", &save); tok; tok = strtok_r(NULL, "/", &save)) {
        if (!strcmp(tok, ".")) continue;
        if (!strcmp(tok, "..")) { char *sl = strrchr(out, '/'); if (sl) *sl = 0; else out[0] = 0; continue; }
        size_t l = strlen(out);
        snprintf(out + l, sizeof out - l, "%s%s", l || abs ? "/" : "", tok);
    }
    snprintf(p, PATH_LEN, "%s", out[0] ? out : "/");
}

static int mu_find_ci(const char *p) {
    int lo = 0, hi = mu_lib.n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcasecmp(mu_lib.files[mid], p);
        if (!c) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

/* a playlist line's song in mu_lib, -1 not there (letter case doesn't
   matter: the cards are FAT/exFAT) */
static int mu_pl_song(const char *m3u, const char *line) {
    char p[PATH_LEN], q[PATH_LEN];
    snprintf(q, sizeof q, "%s", line);
    for (char *c = q; *c; c++) if (*c == '\\') *c = '/';
    if (q[0] == '/') snprintf(p, sizeof p, "%s", q);
    else {
        const char *sl = strrchr(m3u, '/');
        snprintf(p, sizeof p, "%.*s/%s", sl ? (int)(sl - m3u) : 0, m3u, q);
    }
    mu_path_tidy(p);
    int i = mu_find_ci(p);
    /* another device's path: the part after "music/", in each music folder */
    for (const char *m = p; i < 0 && (m = strcasestr(m, "/music/")); m++)
        for (int r = 0; r < mu_lib.nroots && i < 0; r++) {
            char t[PATH_LEN];
            snprintf(t, sizeof t, "%s/%s", mu_lib.roots[r], m + 7);
            i = mu_find_ci(t);
        }
    return i;
}

static int mu_pl_songs(const char *m3u, int *out, int max) {
    FILE *f = fopen(m3u, "r");
    if (!f) return 0;
    char line[PATH_LEN];
    int n = 0;
    while (n < max && fgets(line, sizeof line, f)) {
        char *l = line;
        if (!strncmp(l, "\xEF\xBB\xBF", 3)) l += 3;      /* (a BOM) */
        l[strcspn(l, "\r\n")] = 0;
        while (*l == ' ' || *l == '\t') l++;
        if (!*l || *l == '#') continue;
        int i = mu_pl_song(m3u, l);
        if (i >= 0 && !mu_is_radio(mu_lib.files[i])) out[n++] = i;
    }
    fclose(f);
    return n;
}

/* the lists Ember makes: m most played, r recently added, t top rated (50 each) */
static int mu_smart_key;
static int mu_smart_cmp(const void *x, const void *y) {
    int a = *(const int *)x, b = *(const int *)y;
    long d = mu_smart_key == 'm' ? (mu_plays[b] != mu_plays[a] ? mu_plays[b] - mu_plays[a] : mu_lastp[b] - mu_lastp[a])
           : mu_smart_key == 'r' ? mu_tags[b].mtime - mu_tags[a].mtime
           : (mu_rating[b] != mu_rating[a] ? mu_rating[b] - mu_rating[a] : mu_plays[b] - mu_plays[a]);
    return d > 0 ? 1 : d < 0 ? -1 : a - b;
}
static int mu_smart_songs(char k, int *out, int max) {
    int n = 0;
    if (!mu_rating || !mu_tags) return 0;
    for (int i = 0; i < mu_lib.n && n < max; i++) {
        if (mu_is_radio(mu_lib.files[i])) continue;
        if ((k == 'm' && mu_plays[i] > 0) || (k == 't' && mu_rating[i] >= 4) || (k == 'r' && mu_tags[i].mtime > 0)) out[n++] = i;
    }
    mu_smart_key = k;
    qsort(out, (size_t)n, sizeof *out, mu_smart_cmp);
    return n < 50 ? n : 50;
}

/* the songs a list plays, in its order (mu_lib indexes); their number.
   dir: "" all songs, a folder, or a list by tag */
static int md_songs(const char *dir, int *out, int max) {
    int n = 0;
    if (dir[0] != MD_V || !mu_tags) {
        if (dir[0] == MD_V) dir = "";
        int first, cnt = md_range(&mu_lib, dir, &first);
        for (int i = 0; i < cnt && n < max; i++)
            if (dir[0] || !mu_is_radio(mu_lib.files[first + i])) out[n++] = first + i;
        return n;
    }
    char k = dir[1];
    if (k == 'P') {
        const char *sep = strchr(dir, MD_SEP);
        if (sep && sep[1] == '?') return mu_smart_songs(sep[2], out, max);
        return sep ? mu_pl_songs(sep + 1, out, max) : 0;
    }
    const char *comp[4], *fields = mu_kind_fields(k);
    int len[4], nc = mu_vparse(dir, comp, len);
    for (int i = 0; i < mu_lib.n && n < max; i++) {
        if (mu_is_radio(mu_lib.files[i])) continue;
        int ok = 1;
        for (int j = 0; j < nc && fields[j] && ok; j++) {
            const char *v = mu_fval(i, fields[j]);
            ok = (int)strlen(v) == len[j] && !strncasecmp(v, comp[j], (size_t)len[j]);
        }
        if (ok && (k == 'G' || k == 'C') && !mu_fval(i, fields[0])[0]) ok = 0;   /* (none: not in these lists) */
        if (ok) out[n++] = i;
    }
    mu_sort_by = k == 'S' || k == 'C' ? "t" : "aln";
    qsort(out, (size_t)n, sizeof *out, mu_sort_cmp);
    return n;
}

/* how many different values of field k the songs have (0 none set) */
static int mu_distinct(char k, int *tmp) {
    int n = 0, d = 0;
    for (int i = 0; i < mu_lib.n; i++) if (!mu_is_radio(mu_lib.files[i]) && mu_fval(i, k)[0]) tmp[n++] = i;
    char by[2] = {k, 0};
    mu_sort_by = by;
    qsort(tmp, (size_t)n, sizeof *tmp, mu_sort_cmp);
    for (int i = 0; i < n; i++) if (!i || strcasecmp(mu_fval(tmp[i], k), mu_fval(tmp[i - 1], k))) d++;
    return d;
}

static void md_add(const char *name, const char *path, int kind, int idx, int count) {
    if (md_nents >= MD_MAX + 2) return;
    MdEnt *e = &md_ents[md_nents++];
    snprintf(e->name, sizeof e->name, "%s", name);
    snprintf(e->path, sizeof e->path, "%s", path);
    e->kind = kind; e->idx = idx; e->count = count;
}

static int mu_tag_list(const char *dir) {
    static int *ids;
    if (!ids) ids = malloc(MD_MAX * sizeof *ids);
    if (!ids || !mu_tags) return 0;
    char p[PATH_LEN];
    if (!dir[0]) {
        /* the top: the menu */
        int songs = 0, radio = 0;
        for (int i = 0; i < mu_lib.n; i++) songs += !mu_is_radio(mu_lib.files[i]);
        for (int i = 0; i < mu_lib.n; i++) radio += mu_is_radio(mu_lib.files[i]) && !strncmp(mu_lib.files[i], mu_radio_root(), strlen(mu_radio_root()));
        int quick = mu_pl_songs(mu_quick_file(), ids, MD_MAX);
        snprintf(p, sizeof p, "%c%c", MD_V, 'P');
        md_add("Playlists", p, ME_DIR, -1, mu_npls + (quick > 0));
        static const char kinds[] = "ALSGC";
        for (int j = 0; kinds[j]; j++) {
            char k = kinds[j];
            int c = 0;
            if (k == 'S') c = songs;
            else if (k == 'L') {                    /* albums: by album artist and album */
                int n = md_songs((char[]){MD_V, 'A', 0}, ids, MD_MAX);
                for (int i = 0; i < n; i++) if (!i || !mu_same(ids[i], ids[i - 1], "al")) c++;
            } else c = mu_distinct(mu_kind_fields(k)[0], ids);
            if (c <= 0 && (k == 'G' || k == 'C')) continue;   /* no genres or composers in the tags */
            snprintf(p, sizeof p, "%c%c", MD_V, k);
            md_add(mu_kind_name(k), p, ME_DIR, -1, c);
            if (k == 'L' && c > 0) {            /* the albums again, as their covers */
                snprintf(p, sizeof p, "%c%c", MD_V, 'V');
                md_add("Album covers", p, ME_DIR, -1, c);
            }
        }
        if (songs > 1) md_add("Shuffle songs", "", ME_SHUFFLE, -1, songs);
        snprintf(p, sizeof p, "%c%c", MD_V, 'F');
        md_add("Folders", p, ME_DIR, -1, songs);
        if (radio) {
            /* Ember's stations are all in one folder ("Internet radio"): straight into it */
            const char *rr = mu_radio_root();
            size_t rl = strlen(rr);
            char one[PATH_LEN] = "";
            for (int i = 0; i < mu_lib.n; i++) {
                const char *f = mu_lib.files[i];
                if (strncmp(f, rr, rl) || f[rl] != '/') continue;
                const char *sl = strchr(f + rl + 1, '/');
                char d[PATH_LEN];
                snprintf(d, sizeof d, "%.*s", sl ? (int)(sl - f) : 0, f);
                if (!sl || (one[0] && strcmp(one, d))) { snprintf(one, sizeof one, "%s", rr); break; }
                snprintf(one, sizeof one, "%s", d);
            }
            md_add("Internet radio", one[0] ? one : rr, ME_DIR, -1, radio);
        }
        return 1;
    }
    char k = dir[1];
    if (k == 'V') return mu_tag_list((char[]){MD_V, 'L', 0});   /* Album covers: the albums */
    if (k == 'P' && !strchr(dir, MD_SEP)) { /* the quick list, then the playlists */
        int q = mu_pl_songs(mu_quick_file(), ids, MD_MAX);
        snprintf(p, sizeof p, "%c%c%c%s", MD_V, 'P', MD_SEP, mu_quick_file());
        md_add("Quick list", p, ME_DIR, -1, q);
        static const struct { char k; const char *name; } smart[] = {{'m', "Most played"}, {'r', "Recently added"}, {'t', "Top rated"}};
        for (int i = 0; i < 3; i++) {
            int c = mu_smart_songs(smart[i].k, ids, MD_MAX);
            if (c <= 0) continue;
            snprintf(p, sizeof p, "%c%c%c?%c", MD_V, 'P', MD_SEP, smart[i].k);
            md_add(smart[i].name, p, ME_DIR, -1, c);
        }
        for (int i = 0; i < mu_npls; i++) {
            char nm[256];
            md_base(mu_pls[i], nm, sizeof nm);
            snprintf(p, sizeof p, "%c%c%c%s", MD_V, 'P', MD_SEP, mu_pls[i]);
            md_add(nm, p, ME_DIR, -1, mu_pl_songs(mu_pls[i], ids, MD_MAX));
        }
        return 1;
    }
    if (k == 'P') {                         /* a playlist's songs, as listed */
        int n = md_songs(dir, ids, MD_MAX);
        for (int i = 0; i < n; i++) md_add(mu_tags[ids[i]].title, mu_lib.files[ids[i]], ME_FILE, ids[i], 1);
        if (mu_in_quick() && n > 0) {
            md_add("Save as a playlist", "", ME_SAVE, -1, n);
            md_add("Clear the quick list", "", ME_CLEAR, -1, n);
        }
        return 1;
    }
    if (k == 'F') {                         /* the folders of the music cards */
        for (int r = 0; r < mu_lib.nroots; r++)
            if (strcmp(mu_lib.roots[r], mu_radio_root())) md_children(&mu_lib, mu_lib.roots[r]);
        return 1;
    }
    const char *comp[4], *fields = mu_kind_fields(k);
    int len[4], nc = mu_vparse(dir, comp, len), n = md_songs(dir, ids, MD_MAX);
    int full = k == 'L' ? (nc >= 2) : nc >= (int)strlen(fields);
    if (full) {                             /* the songs */
        for (int i = 0; i < n; i++) md_add(mu_tags[ids[i]].title, mu_lib.files[ids[i]], ME_FILE, ids[i], 1);
        return 1;
    }
    /* the next names to choose: artists, albums, genres, composers */
    char f = k == 'L' ? 'l' : fields[nc];
    char by[3] = {f, k == 'L' ? 'a' : 0, 0};
    mu_sort_by = by;
    qsort(ids, (size_t)n, sizeof *ids, mu_sort_cmp);
    if (nc > 0 && n > 1) md_add("All songs", dir, ME_ALL, -1, n);
    for (int i = 0; i < n; i++) {
        int same = i && mu_same(ids[i], ids[i - 1], by);
        if (same) { md_ents[md_nents - 1].count++; continue; }
        const char *v = mu_fval(ids[i], f);
        char name[256];
        if (k == 'L') {
            snprintf(p, sizeof p, "%c%c%c%s%c%s", MD_V, k, MD_SEP, mu_tags[ids[i]].aartist, MD_SEP, v);
            if (mu_tags[ids[i]].aartist[0]) snprintf(name, sizeof name, "%s  \xC2\xB7  %s", v[0] ? v : tr(mu_unknown('l')), mu_tags[ids[i]].aartist);
            else snprintf(name, sizeof name, "%s", v[0] ? v : tr(mu_unknown('l')));
        } else {
            snprintf(p, sizeof p, "%s%c%s", dir, MD_SEP, v);
            snprintf(name, sizeof name, "%s", v[0] ? v : tr(mu_unknown(f)));
        }
        md_add(name, p, ME_DIR, ids[i], 1);     /* idx: its first song (its cover) */
    }
    return 1;
}

/* the tags file changed (ember-music-tags wrote more): read it again, and the list shown */
static void mu_tags_poll(void) {
    if (mu_tags_pid > 0 && pf_done(mu_tags_pid, NULL)) { mu_tags_pid = 0; mu_tags_next = 0; }
    if (!SDL_TICKS_PASSED(SDL_GetTicks(), mu_tags_next)) return;
    mu_tags_next = SDL_GetTicks() + 2000;
    struct stat st;
    if (!mu_tags || stat(mu_tags_file(), &st) != 0 || st.st_mtime == mu_tags_mtime) return;
    mu_tags_load();
    if (G.screen == SCR_MUSIC && !md_videos && (!md_dir[0] || md_dir[0] == MD_V)) {
        int top = md_top;
        if (md_sel >= 0 && md_sel < md_nents) snprintf(md_back_to, sizeof md_back_to, "%s", md_ents[md_sel].path);
        md_list();
        md_top = top;
    }
}

/* the music screens' footer: each button in a small box beside what it does,
   so the buttons read at a glance. Hints as for draw_footer ("A  pause   L/R
   song ..."), the most useful first: when they don't all fit, the ones before
   the last go from the end (the last, usually back, stays); START > Buttons
   on Now playing lists them all */
static void mu_footer(const char *hints) {
    fill(0, SCREEN_H - 34, SCREEN_W, 34, C_PANEL);
    char items[10][64];
    int n = 0;
    const char *p = tr(hints);
    while (*p == ' ') p++;
    while (*p && n < 10) {
        const char *e = strstr(p, "   ");
        size_t l = e ? (size_t)(e - p) : strlen(p);
        if (l >= sizeof items[0]) l = sizeof items[0] - 1;
        memcpy(items[n], p, l);
        items[n++][l] = 0;
        p += l;
        while (*p == ' ') p++;
    }
    int w[10], gap = 18, maxw = SCREEN_W - 36, keep[10], total = 0;
    for (int i = 0; i < n; i++) { w[i] = key_hint(0, 0, items[i], 0, C_DIM); keep[i] = 1; total += w[i] + (i ? gap : 0); }
    for (int i = n - 2; i >= 1 && total > maxw; i--) { keep[i] = 0; total -= w[i] + gap; }
    if (total > maxw) gap = 10;
    int x = 18;
    for (int i = 0; i < n; i++) if (keep[i]) x += key_hint(x, SCREEN_H - 28, items[i], 1, C_DIM) + gap;
}

/* ================= music: the queue and the player ================= */

static int *mu_q, mu_nq, mu_qpos = -1;      /* play order: indexes into mu_lib */
static int song_cur = -1;                   /* the song (mu_lib index), playing, paused or stopped */
static pf_pid song_pid;
static int song_paused;
static double mu_pos0, mu_dur, mu_stop_pos;
static Uint32 mu_t0, mu_pause_t, mu_paused_ms;
static int mu_fails, mu_quiet, mu_wait_game;
static int mu_radio_try;                    /* a station: which of its addresses */
static char mu_title[256], mu_artist[256], mu_album[256];
static int mu_view;                         /* 0 Now playing, 1 Library */
static SDL_Texture *mu_cover;
static unsigned mu_cover_gen;
static char mu_cover_file[PATH_LEN];        /* picture to load, "" none */
static pf_pid mu_cover_pid;
static int mu_screen_off;                   /* the backlight is off for the music: 1 idle, 2 held (power button) */
static int mu_in_game;                      /* a game is running (music_game_begin/end) */
static int mu_counted;                      /* this song's play is counted (30 s in, or its end) */
static Uint32 mu_sleep_at;                  /* sleep timer: pause then (ticks), 0 off */
static int mu_sleep_eos;                    /* sleep timer: at the end of this song */
static int mu_sleep_choice;                 /* sleep timer: which of MU_SLEEP */
static int mu_opts, mu_opt_sel;             /* the START panel on Now playing */
static int mu_chain_n;                      /* gapless: songs after this one already in ffmpeg's stream */
static int mu_hw_rate, mu_hw_bits;          /* what the sound card really opened at (hw_params), 0 not read */
static int mu_hw_tries;
static int mu_rg(void) { return pref_int("ember/music_rg", 0) % 3; }   /* volume leveling: 0 off, 1 songs, 2 albums */
static volatile sig_atomic_t mu_power_req;  /* ember-hwd: the power button, while music plays */
static char mu_qdir[PATH_LEN];              /* the folder the queue plays ("" all songs) */
static MdFmt mu_fmt;                        /* the song's sound (md_probe) */
static int mu_out_rate, mu_out_bits;        /* what goes to the sound card: direct (rate, bits) or 0 (48 kHz, 16-bit) */
enum { MU_DIRECT, MU_VIA_BT, MU_VIA_TV, MU_VIA_MIX, MU_VIA_APP };
static int mu_out_why;                      /* direct, or why not */
static double mu_saved_at = -100;           /* the place last written to music-resume */

static int mu_shuffle(void) { return pref_int("ember/music_shuffle", 0) % 3; }   /* 0 off, 1 songs, 2 albums */
static int mu_repeat(void) { return pref_int("ember/music_repeat", 0) % 3; }  /* 0 all, 1 one, 2 off */

static int music_playing(void) { return song_pid > 0 && !song_paused; }

static double mu_elapsed(void) {
    if (song_cur < 0) return 0;
    if (song_pid <= 0) return mu_stop_pos;
    Uint32 now = song_paused ? mu_pause_t : SDL_GetTicks();
    double e = mu_pos0 + (double)(now - mu_t0 - mu_paused_ms) / 1000.0;
    return mu_dur > 0 && e > mu_dur ? mu_dur : e;
}

/* where the music was, for after a restart: DATA/music-resume holds the song,
   the folder it played from ("" all songs) and the place in seconds */
static const char *mu_resume_file(void) {
    static char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/music-resume", G.data_dir);
    return p;
}
static void mu_resume_save(void) {
    if (song_cur < 0 || song_cur >= mu_lib.n || mu_is_radio(mu_lib.files[song_cur])) return;
    double at = mu_elapsed();
    char tmp[PATH_LEN + 40];
    snprintf(tmp, sizeof tmp, "%s.tmp", mu_resume_file());
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%s\n%s\n%.1f\n", mu_lib.files[song_cur], mu_qdir, at);
    if (fclose(f) == 0) rename(tmp, mu_resume_file());
    mu_saved_at = at;
}

/* /run/ember-music-on (holding this launcher's pid) while music plays here and
   no game runs: ember-hwd then sends the power button to us (SIGUSR2) */
#ifndef EMBER_DESKTOP
static void mu_on_usr2(int sig) { (void)sig; mu_power_req = 1; }
#endif
static void mu_flag_sync(void) {
#ifndef EMBER_DESKTOP
    static int had = -1;
    int want = song_pid > 0 && !song_paused && !mu_in_game;
    if (want == had) return;
    had = want;
    const char *flag = env_or("EMBER_MUSIC_FLAG", "/run/ember-music-on");
    if (want) {
        FILE *f = fopen(flag, "w");
        if (f) { fprintf(f, "%d\n", (int)getpid()); fclose(f); }
    } else unlink(flag);
#endif
}

static void mu_kill(void) {
    if (song_pid > 0) {
        if (song_paused) pf_signal(song_pid, PF_RESUME);
        pf_signal(song_pid, PF_KILL);       /* never wait on a stuck player */
        pf_wait(song_pid);
    }
    song_pid = 0;
    song_paused = 0;
    mu_flag_sync();
}

static int mu_can_mix(void);
/* Direct output: on the built-in speaker and headphone jack, with nothing to
   mix with (Music in games off), the song goes to the sound card at its own
   rate, and 24-bit files as 32-bit samples, instead of 48 kHz 16-bit. It still
   goes through ALSA's "default", which holds the volume control. The H700's
   codec takes 44.1, 48, 96 and 192 kHz; 88.2 and 176.4 kHz go to 96 and 192.
   Bluetooth, the TV and music in games keep 48 kHz 16-bit. */
static int mu_direct_why(void) {
#ifdef EMBER_DESKTOP
    return MU_VIA_APP;                      /* the computer's own sound system */
#else
    if (file_exists("/run/ember-audio-bt")) return MU_VIA_BT;
    char r[16] = "";
    FILE *f = fopen("/run/ember-audio-out", "r");
    if (f) { if (!fgets(r, sizeof r, f)) r[0] = 0; fclose(f); }
    if (!strncmp(r, "tv", 2)) return MU_VIA_TV;
    return mu_can_mix() ? MU_VIA_MIX : MU_DIRECT;
#endif
}
/* a USB sound card is plugged in (ember-volume: /run/ember-audio-usb, card number then name) */
static int mu_usb_card(char *name, size_t n) {
    if (name && n) name[0] = 0;
#ifdef EMBER_DESKTOP
    return -1;
#else
    FILE *f = fopen("/run/ember-audio-usb", "r");
    if (!f) return -1;
    char l[128];
    int c = fgets(l, sizeof l, f) ? atoi(l) : -1;
    if (name && fgets(l, sizeof l, f)) { l[strcspn(l, "\r\n")] = 0; snprintf(name, n, "%s", l); }
    fclose(f);
    return c;
#endif
}
static int mu_direct_rate(int r) {
    if (mu_usb_card(NULL, 0) >= 0 && r >= 8000) return r;   /* a USB DAC: its own rate (ALSA converts if it can't) */
    if (r == 44100 || r == 48000 || r == 96000 || r == 192000) return r;
    return r > 96000 ? 192000 : r > 48000 ? 96000 : 48000;
}

/* the sound for the song from 'at' seconds */
static void mu_spawn(double at) {
    navsnd_close();                       /* ffmpeg needs the sound card (uisound.h) */
    mu_kill();
    if (song_cur < 0 || song_cur >= mu_lib.n) return;
    char ss[32], vol[96], rate[16] = "48000";
    snprintf(ss, sizeof ss, "%.2f", at > 0 ? at : 0);
    snprintf(vol, sizeof vol, "volume=%s", mu_quiet ? "0.35" : "1.0");
    mu_out_rate = mu_out_bits = 0;
    mu_hw_rate = mu_hw_bits = mu_hw_tries = 0;
    mu_out_why = mu_direct_why();
    if (mu_quiet && mu_out_why == MU_DIRECT) mu_out_why = MU_VIA_MIX;
    if (mu_out_why == MU_DIRECT && mu_fmt.rate > 0 && !mu_is_radio(mu_lib.files[song_cur])) {
        mu_out_rate = mu_direct_rate(mu_fmt.rate);
        mu_out_bits = mu_fmt.bits > 16 ? 32 : 16;
        snprintf(rate, sizeof rate, "%d", mu_out_rate);
    }
    int b32 = mu_out_bits == 32;
    /* volume leveling: the songs' own ReplayGain tags (none: as it is) */
    if (mu_rg()) snprintf(vol + strlen(vol), sizeof vol - strlen(vol), ":replaygain=%s:replaygain_noclip=1", mu_rg() == 2 ? "album" : "track");
    /* gapless: the next songs of the same album (its folder, the same file
       type) go in the same stream (ffmpeg's concat), so nothing is lost
       between them; music_tick moves Now playing on when a song's time is up */
    mu_chain_n = 0;
    char list[PATH_LEN] = "";
    const char *cur = mu_lib.files[song_cur], *slash = strrchr(cur, '/'), *dot = strrchr(cur, '.');
    if (!mu_is_radio(cur) && mu_repeat() != 1 && !mu_sleep_eos && slash && dot) {
        size_t dl = (size_t)(slash - cur);
        while (mu_qpos + mu_chain_n + 1 < mu_nq && mu_chain_n < 30) {
            const char *nx = mu_lib.files[mu_q[mu_qpos + mu_chain_n + 1]], *nd = strrchr(nx, '.');
            if (strncmp(nx, cur, dl + 1) || strchr(nx + dl + 1, '/') || !nd || strcasecmp(nd, dot)) break;
            mu_chain_n++;
        }
    }
    if (mu_chain_n > 0) {
        snprintf(list, sizeof list, "%s", RP("/tmp/ember-gapless.ffconcat"));
        FILE *f = fopen(list, "w");
        if (f) {
            fprintf(f, "ffconcat version 1.0\n");
            for (int i = 0; i <= mu_chain_n; i++) {
                fprintf(f, "file '");
                for (const char *c = mu_lib.files[mu_q[mu_qpos + i]]; *c; c++)
                    if (*c == '\'') fputs("'\\''", f); else fputc(*c, f);
                fprintf(f, "'\n");
            }
            fclose(f);
        } else { mu_chain_n = 0; list[0] = 0; }
    }
    char *argv[] = {"ffmpeg", "-nostdin", "-loglevel", "quiet", "-ss", ss, "-i", mu_lib.files[song_cur], "-vn",
                    "-af", vol, "-ar", rate, "-ac", "2", "-sample_fmt", b32 ? "s32" : "s16",
                    "-c:a", b32 ? "pcm_s32le" : "pcm_s16le", "-f", (char *)FF_AUDIO, "default", NULL};
    char *cargv[] = {"ffmpeg", "-nostdin", "-loglevel", "quiet", "-f", "concat", "-safe", "0", "-ss", ss, "-i", list, "-vn",
                     "-af", vol, "-ar", rate, "-ac", "2", "-sample_fmt", b32 ? "s32" : "s16",
                     "-c:a", b32 ? "pcm_s32le" : "pcm_s16le", "-f", (char *)FF_AUDIO, "default", NULL};
    char url[1024];
    /* a radio station: its stream, reconnecting by itself when it drops for a moment */
    char *rargv[] = {"ffmpeg", "-nostdin", "-loglevel", "quiet", "-reconnect", "1", "-reconnect_streamed", "1",
                     "-reconnect_delay_max", "10", "-rw_timeout", "15000000", "-i", url, "-vn",
                     "-af", vol, "-ar", "48000", "-ac", "2", "-sample_fmt", "s16", "-f", (char *)FF_AUDIO, "default", NULL};
    int radio = mu_is_radio(mu_lib.files[song_cur]);
    if (radio && !radio_url(mu_lib.files[song_cur], mu_radio_try, url, sizeof url, NULL, 0)) return;
    pf_pid pid = pf_spawn(radio ? rargv : mu_chain_n > 0 ? cargv : argv, PF_QUIET | PF_NO_INPUT | PF_WITH_PARENT);
    if (radio) at = 0;
    song_pid = pid > 0 ? pid : 0;
    mu_pos0 = at > 0 ? at : 0;
    mu_t0 = SDL_GetTicks();
    mu_paused_ms = 0;
    mu_flag_sync();
}

/* a picture beside the song, by its usual names */
static int mu_cover_beside(const char *song, char *out, size_t n) {
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s", song);
    char *sl = strrchr(dir, '/');
    if (!sl) return 0;
    *sl = 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    static const char *names[] = {"cover", "folder", "front", "album", "albumart", NULL};
    static const char *const exts[] = {".jpg", ".jpeg", ".png", ".webp", NULL};
    struct dirent *e;
    int found = 0;
    while (!found && (e = readdir(d))) {
        if (!md_ext(e->d_name, exts)) continue;
        char b[256];
        md_base(e->d_name, b, sizeof b);
        for (int i = 0; names[i]; i++) if (!strcasecmp(b, names[i])) { snprintf(out, n, "%s/%s", dir, e->d_name); found = 1; break; }
    }
    closedir(d);
    return found;
}

static void mu_cover_drop(void) {
    if (mu_cover && mu_cover_gen == ren_gen) SDL_DestroyTexture(mu_cover);
    mu_cover = NULL;
}

/* a new song: its title, artist, album, length and cover */
static void mu_song_info(void) {
    const char *f = mu_lib.files[song_cur];
    mu_radio_try = 0;
    memset(&mu_fmt, 0, sizeof mu_fmt);
    if (mu_is_radio(f)) {
        /* a station: its name, "Internet radio", its genre; a picture beside it */
        char url[1024];
        mu_dur = 0;
        md_base(f, mu_title, sizeof mu_title);
        snprintf(mu_artist, sizeof mu_artist, "%s", tr("Internet radio"));
        radio_url(f, 0, url, sizeof url, mu_album, sizeof mu_album);
        mu_cover_drop();
        mu_cover_file[0] = 0;
        static const char *const ex[] = {".png", ".jpg", ".jpeg", NULL};
        char base[PATH_LEN];
        snprintf(base, sizeof base, "%s", f);
        char *dot = strrchr(base, '.');
        if (dot) *dot = 0;
        for (int i = 0; ex[i]; i++) {
            char p[PATH_LEN + 8];
            snprintf(p, sizeof p, "%s%s", base, ex[i]);
            if (file_exists(p)) { snprintf(mu_cover_file, sizeof mu_cover_file, "%s", p); break; }
        }
        if (!mu_cover_file[0]) mu_cover_beside(f, mu_cover_file, sizeof mu_cover_file);
        return;
    }
    mu_dur = md_probe(f, mu_title, mu_artist, mu_album, sizeof mu_title);
    mu_fmt = md_fmt;
    if (!mu_title[0]) md_base(f, mu_title, sizeof mu_title);
    /* no tags: the folders say it (Artist/Album/song) */
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s", f);
    char *sl = strrchr(dir, '/');
    int is_root = 0;
    if (sl) *sl = 0;
    for (int r = 0; r < mu_lib.nroots; r++) if (!strcmp(dir, mu_lib.roots[r])) is_root = 1;
    if (!is_root && sl) {
        char *b = strrchr(dir, '/');
        if (!mu_album[0]) snprintf(mu_album, sizeof mu_album, "%s", b ? b + 1 : dir);
        if (b) {
            *b = 0;
            int up_root = 0;
            for (int r = 0; r < mu_lib.nroots; r++) if (!strcmp(dir, mu_lib.roots[r])) up_root = 1;
            char *b2 = strrchr(dir, '/');
            if (!up_root && !mu_artist[0]) snprintf(mu_artist, sizeof mu_artist, "%s", b2 ? b2 + 1 : dir);
        }
    }
    mu_cover_drop();
    mu_cover_file[0] = 0;
    if (mu_cover_pid > 0) { pf_signal(mu_cover_pid, PF_KILL); pf_wait(mu_cover_pid); mu_cover_pid = 0; }
    if (!mu_cover_beside(f, mu_cover_file, sizeof mu_cover_file)) {
        /* the picture inside the file (MP3/FLAC/M4A), copied out in the background */
        const char *out = RP("/tmp/ember-cover.img");
        unlink(out);
        char *argv[] = {"ffmpeg", "-nostdin", "-loglevel", "quiet", "-y", "-i", (char *)f, "-an", "-map", "0:v:0?",
                        "-c:v", "copy", "-frames:v", "1", "-f", "image2", (char *)out, NULL};
        pf_pid pid = pf_spawn(argv, PF_QUIET | PF_NO_INPUT | PF_WITH_PARENT | PF_LOW_PRIORITY);
        mu_cover_pid = pid > 0 ? pid : 0;
    }
}

static double mu_seek_to = -1;             /* scrubbing: the place LEFT/RIGHT went to, -1 none (mu_seek) */
static void mu_start(int qpos, double at) {
    if (qpos < 0 || qpos >= mu_nq) return;
    mu_seek_to = -1;
    mu_qpos = qpos;
    int changed = song_cur != mu_q[qpos];
    song_cur = mu_q[qpos];
    if (changed || at == 0) mu_counted = 0;
    if (changed || !mu_title[0]) mu_song_info();
    mu_spawn(at);
    if (changed) mu_resume_save();
}

static void mu_shuffle_queue(int keep_first) {
    if (mu_shuffle() == 2 && mu_tags && mu_nq > 1) {
        /* albums: the albums in a random order, each album's songs in order;
           keep_first's album first */
        static int tmp[MD_MAX], start[MD_MAX];
        mu_sort_by = "aln";
        qsort(mu_q, (size_t)mu_nq, sizeof *mu_q, mu_sort_cmp);
        int ng = 0;
        for (int i = 0; i < mu_nq; i++) if (!i || !mu_same(mu_q[i], mu_q[i - 1], "al")) start[ng++] = i;
        for (int i = ng - 1; i > 0; i--) { int j = rand() % (i + 1), t = start[i]; start[i] = start[j]; start[j] = t; }
        for (int g = 0; keep_first >= 0 && g < ng; g++)
            if (mu_same(mu_q[start[g]], keep_first, "al")) { int t = start[g]; start[g] = start[0]; start[0] = t; break; }
        int n = 0;
        for (int g = 0; g < ng; g++) {
            int i = start[g];
            do tmp[n++] = mu_q[i++]; while (i < mu_nq && mu_same(mu_q[i], mu_q[i - 1], "al"));
        }
        memcpy(mu_q, tmp, (size_t)n * sizeof *mu_q);
        return;
    }
    for (int i = mu_nq - 1; i > 0; i--) {
        int j = rand() % (i + 1), t = mu_q[i];
        mu_q[i] = mu_q[j]; mu_q[j] = t;
    }
    if (keep_first >= 0)
        for (int i = 0; i < mu_nq; i++) if (mu_q[i] == keep_first) { mu_q[i] = mu_q[0]; mu_q[0] = keep_first; break; }
}

/* the queue: the songs in dir ("" all) from song 'from' (-1: the first, or
   a random one shuffled); its place in the queue, -1 none */
static int mu_queue_folder(const char *dir, int from, int shuffle) {
    if (!mu_q) mu_q = malloc(MD_MAX * sizeof *mu_q);
    if (!mu_q) return -1;
    int n = md_songs(dir, mu_q, MD_MAX);    /* ("" all songs: not the radio stations) */
    if (n <= 0) return -1;
    if (dir != mu_qdir) snprintf(mu_qdir, sizeof mu_qdir, "%s", dir);
    mu_nq = n;
    int pos = 0;
    for (int i = 0; i < n; i++) if (mu_q[i] == from) pos = i;
    if (shuffle) {
        mu_shuffle_queue(from >= 0 ? from : -1);
        pos = 0;
        for (int i = 0; i < mu_nq; i++) if (mu_q[i] == from) pos = i;   /* (albums: its place in its album) */
    }
    return pos;
}

/* plays the songs in dir ("" all) from song 'from' (-1: the first, or a random one shuffled) */
static void mu_play_folder(const char *dir, int from, int shuffle) {
    int pos = mu_queue_folder(dir, from, shuffle);
    if (pos < 0) return;
    mu_fails = 0;
    mu_wait_game = 0;
    mu_start(pos, 0);
}

/* after a restart: the song and place from music-resume, stopped there (A goes on) */
static void mu_resume_load(void) {
    if (song_cur >= 0 || !mu_lib.n) return;
    FILE *f = fopen(mu_resume_file(), "r");
    if (!f) return;
    char song[PATH_LEN] = "", dir[PATH_LEN] = "", at[32] = "";
    if (!fgets(song, sizeof song, f) || !fgets(dir, sizeof dir, f) || !fgets(at, sizeof at, f)) { fclose(f); return; }
    fclose(f);
    song[strcspn(song, "\r\n")] = 0;
    dir[strcspn(dir, "\r\n")] = 0;
    int idx = -1;
    for (int i = 0; i < mu_lib.n; i++) if (!strcmp(mu_lib.files[i], song)) { idx = i; break; }
    if (idx < 0) return;                    /* not there any more */
    int pos = mu_queue_folder(dir, idx, mu_shuffle());
    if (pos < 0) pos = mu_queue_folder("", idx, mu_shuffle());
    if (pos < 0) return;
    mu_qpos = pos;
    song_cur = mu_q[pos];
    mu_song_info();
    mu_stop_pos = atof(at);
    if (mu_stop_pos < 0 || (mu_dur > 0 && mu_stop_pos > mu_dur - 1)) mu_stop_pos = 0;
    mu_saved_at = mu_stop_pos;
}

static void music_stop(void) {
    if (song_pid > 0) mu_stop_pos = mu_elapsed();
    mu_kill();
    mu_resume_save();
}

/* next (+1) or previous (-1); by_itself: the song ended */
static void mu_step(int d, int by_itself) {
    if (mu_nq <= 0) return;
    if (by_itself && mu_repeat() == 1) { mu_start(mu_qpos, 0); return; }
    if (d < 0 && mu_elapsed() > 4) { mu_start(mu_qpos, 0); return; }   /* the start of this one first */
    int p = mu_qpos + d;
    if (p >= mu_nq) {
        if (by_itself && mu_repeat() == 2) { mu_kill(); mu_stop_pos = 0; mu_qpos = 0; song_cur = mu_q[0]; mu_song_info(); return; }
        if (mu_shuffle()) mu_shuffle_queue(-1);         /* a new order each time round */
        p = 0;
    }
    if (p < 0) p = mu_nq - 1;
    mu_start(p, 0);
}

/* Pausing ends the player (song_pid 0, song_paused 1, the place in
   mu_stop_pos) instead of stopping it with a signal: a stopped ffmpeg leaves
   its sound in ALSA's buffer, which goes on playing for up to a second or so
   at the song's own rate (Direct output), so the music didn't stop when A was
   pressed. Ending it drops that sound at once. Play starts it again from the
   place, a quarter second back for what was still in the buffer. */
static int mu_alive(void) { return song_pid > 0 || song_paused; }   /* playing or paused */
static void mu_toggle_pause(void) {
    if (song_cur < 0) return;
    if (song_pid <= 0) { mu_spawn(mu_stop_pos); return; }   /* stopped or paused: on from there */
    double at = mu_elapsed() - (mu_is_radio(mu_lib.files[song_cur]) ? 0 : 0.25);
    mu_kill();
    mu_stop_pos = at > 0 ? at : 0;
    song_paused = 1;
    mu_resume_save();
    mu_flag_sync();
}

/* scrubbing: LEFT/RIGHT presses (and holding them) add up to a place, shown
   on the bar; the song goes there 0.4 s after the last one (mu_seek_poll),
   instead of starting the sound again at each step */
static Uint32 mu_seek_t;
static void mu_seek(double by) {
    if (song_cur < 0) return;
    if (mu_is_radio(mu_lib.files[song_cur])) return;     /* live: nothing to seek */
    double at = (mu_seek_to >= 0 ? mu_seek_to : mu_elapsed()) + by;
    if (at < 0) at = 0;
    if (mu_dur > 0 && at > mu_dur - 1) { mu_seek_to = -1; mu_step(1, 0); return; }
    mu_seek_to = at;
    mu_seek_t = SDL_GetTicks() + 400;
}
static void mu_seek_poll(void) {
    if (mu_seek_to < 0 || !SDL_TICKS_PASSED(SDL_GetTicks(), mu_seek_t)) return;
    double at = mu_seek_to;
    mu_seek_to = -1;
    if (song_cur < 0) return;
    if (song_pid <= 0 || song_paused) { int p = song_paused; mu_kill(); song_paused = p; mu_stop_pos = at; return; }   /* stays paused, at the new place */
    mu_spawn(at);
}

static int mu_int_cmp(const void *a, const void *b) { return *(const int *)a - *(const int *)b; }
static void mu_set_shuffle(int on) {           /* 0 off, 1 songs, 2 albums */
    pref_set_int("ember/music_shuffle", on);
    if (mu_nq <= 1 || song_cur < 0) return;
    if (on) mu_shuffle_queue(song_cur);
    else {
        /* back in the list's own order (an album by track, a playlist as written) */
        int n = md_songs(mu_qdir, mu_q, MD_MAX);
        if (n > 0) mu_nq = n;
        else qsort(mu_q, (size_t)mu_nq, sizeof *mu_q, mu_int_cmp);
    }
    for (int i = 0; i < mu_nq; i++) if (mu_q[i] == song_cur) mu_qpos = i;
    if (mu_chain_n > 0 && music_playing()) mu_spawn(mu_elapsed());   /* (gapless: the stream had the old order) */
}

/* the backlight off (1) or on (0) while the music plays (handheld) */
static void mu_backlight(int off) {
#ifndef EMBER_DESKTOP
    char p[PATH_LEN];
    if (!first_glob("/sys/class/backlight/*/bl_power", p, sizeof p)) return;
    write_int_file(p, off ? 4 : 0);
#endif
    mu_screen_off = off;
}

/* the next song when one ends (every second, and in games every 250 ms) */
static void music_tick(void) {
    mu_tags_poll();
    if (mu_cover_pid > 0 && pf_done(mu_cover_pid, NULL)) {
        mu_cover_pid = 0;
        const char *out = RP("/tmp/ember-cover.img");
        if (file_exists(out)) snprintf(mu_cover_file, sizeof mu_cover_file, "%s", out);
        mu_cover_drop();
    }
    /* where the sound goes changed (USB DAC in or out, Bluetooth, the TV):
       the song goes on there, from the same place */
#ifndef EMBER_DESKTOP
    {
        static char last[256];
        static int first = 1;
        char sig[256] = "", l[96];
        const char *files[] = {"/run/ember-audio-bt", "/run/ember-audio-out", "/run/ember-audio-usb"};
        for (int i = 0; i < 3; i++) {
            FILE *f = fopen(files[i], "r");
            l[0] = 0;
            if (f) { if (!fgets(l, sizeof l, f)) l[0] = 0; fclose(f); }
            l[strcspn(l, "\r\n")] = 0;
            snprintf(sig + strlen(sig), sizeof sig - strlen(sig), "%s|", l);
        }
        if (strcmp(sig, last)) {
            char was_usb = 0;
            const char *p2 = strchr(last, '|');
            if (p2 && (p2 = strchr(p2 + 1, '|'))) was_usb = p2[1] != 0 && p2[1] != '|';
            snprintf(last, sizeof last, "%s", sig);
            char name[96];
            int usb = mu_usb_card(name, sizeof name);
            if (!first && (usb >= 0) != (was_usb != 0) && G.ren && !file_exists("/run/ember-audio-bt")) {
                char m[160];
                if (usb >= 0) snprintf(m, sizeof m, "%s: %s", tr("Sound plays on"), name);
                else snprintf(m, sizeof m, "%s", tr("Sound is back on the speaker"));
                toast(m);
            }
            if (!first && music_playing()) mu_spawn(mu_elapsed());
            first = 0;
        }
    }
    /* direct: what the sound card really opened at, for the quality line */
    if (mu_out_why == MU_DIRECT && song_pid > 0 && !song_paused && !mu_hw_rate && mu_hw_tries < 5 && SDL_GetTicks() - mu_t0 > 1200) {
        mu_hw_tries++;
        int card = mu_usb_card(NULL, 0);
        if (card < 0) {                     /* the built-in codec */
            FILE *f = fopen("/proc/asound/cards", "r");
            char l[256];
            while (f && fgets(l, sizeof l, f))
                if (!strstr(l, ": USB-Audio") && strcasestr(l, "codec") && sscanf(l, "%d", &card) == 1) break;
            if (f) fclose(f);
        }
        char hp[96], l[128];
        snprintf(hp, sizeof hp, "/proc/asound/card%d/pcm0p/sub0/hw_params", card < 0 ? 0 : card);
        FILE *f = fopen(hp, "r");
        while (f && fgets(l, sizeof l, f)) {
            if (!strncmp(l, "rate: ", 6)) mu_hw_rate = atoi(l + 6);
            else if (!strncmp(l, "format: ", 8)) mu_hw_bits = strstr(l, "S16") ? 16 : strstr(l, "S24") ? 24 : strstr(l, "S32") ? 32 : 0;
        }
        if (f) fclose(f);
    }
#endif
    /* gapless: this song's time is up and the next is already playing in the stream */
    if (mu_chain_n > 0 && song_pid > 0 && !song_paused && mu_dur > 0) {
        double e = mu_pos0 + (double)(SDL_GetTicks() - mu_t0 - mu_paused_ms) / 1000.0;
        if (e >= mu_dur) {
            mu_pos0 -= mu_dur;              /* the place in the next song */
            mu_chain_n--;
            mu_qpos++;
            song_cur = mu_q[mu_qpos];
            mu_counted = 0;
            mu_song_info();
            mu_resume_save();
        }
    }
    /* a play counts after 30 s (Most played) */
    if (!mu_counted && song_cur >= 0 && song_pid > 0 && !song_paused && mu_plays && !mu_is_radio(mu_lib.files[song_cur])
        && (mu_elapsed() >= 30 || (mu_dur > 0 && mu_elapsed() >= mu_dur - 2))) {
        mu_counted = 1;
        mu_plays[song_cur]++;
        mu_lastp[song_cur] = (long)time(NULL);
        mu_stats_save();
    }
    /* the sleep timer */
    if (mu_sleep_at && SDL_TICKS_PASSED(SDL_GetTicks(), mu_sleep_at)) {
        mu_sleep_at = 0;
        mu_sleep_choice = 0;
        if (music_playing()) mu_toggle_pause();
    }
    /* every 15 s of playing: the place, for after a restart */
    if (song_pid > 0 && !song_paused && (mu_elapsed() - mu_saved_at >= 15 || mu_elapsed() < mu_saved_at)) mu_resume_save();
    mu_flag_sync();
    /* the music stopped (the end of the list, a song that won't play) with the
       screen off for it: on again, buttons and all; idle sleep goes on as usual */
    if (mu_screen_off && (song_pid <= 0 || song_paused)) mu_backlight(0);
    if (song_pid <= 0 || song_paused || !pf_done(song_pid, NULL)) return;
    song_pid = 0;
    if (song_cur >= 0 && mu_is_radio(mu_lib.files[song_cur])) {
        /* a station stopped: played a good while, so on again; else its next
           address, and when none answers, stop there (not on to the next) */
        char url[1024];
        if (SDL_GetTicks() - mu_t0 >= 20000) mu_radio_try = 0;
        else if (radio_url(mu_lib.files[song_cur], mu_radio_try + 1, url, sizeof url, NULL, 0)) mu_radio_try++;
        else {
            mu_radio_try = 0;
            mu_stop_pos = 0;
            if (G.ren) toast(G.wip[0] ? "This station isn't answering. Try another one" : "Internet radio needs Wi-Fi");
            return;
        }
        mu_spawn(0);
        return;
    }
    /* ends at once: a file ffmpeg can't play. Skip it, but not round and round */
    if (SDL_GetTicks() - mu_t0 < 1500) mu_fails++;
    else mu_fails = 0;
    if (mu_fails >= (mu_nq < 8 ? mu_nq : 8)) {
        mu_fails = 0;
        mu_stop_pos = 0;
        if (G.ren) toast("Couldn't play these songs");
        return;
    }
    if (mu_sleep_eos) {                     /* sleep timer: this song was the last */
        mu_sleep_eos = 0;
        mu_sleep_choice = 0;
        mu_kill();
        mu_stop_pos = 0;
        mu_qpos = mu_qpos + 1 < mu_nq ? mu_qpos + 1 : 0;   /* stopped on the next one */
        song_cur = mu_q[mu_qpos];
        mu_counted = 0;
        mu_song_info();
        mu_resume_save();
        return;
    }
    mu_step(1, 1);
}

/* the sound card can take the game and the music together */
static int mu_can_mix(void) {
#ifdef EMBER_DESKTOP
    return 1;                               /* PulseAudio/PipeWire mix by themselves */
#else
    FILE *f = fopen(env_or("EMBER_ASOUND", "/etc/asound.conf"), "r");
    if (!f) return 0;
    char line[512];
    int dmix = 0;
    while (fgets(line, sizeof line, f)) if (strstr(line, "type dmix")) dmix = 1;
    fclose(f);
    return dmix;
#endif
}

/* a game starts: the music goes on (quieter or not), or waits for it */
static void music_game_begin(void) {
    mu_in_game = 1;
    mu_flag_sync();
    if (song_pid <= 0) return;
    int mode = pref_int("ember/music_games", 0) % 3;
    if (mode && mu_can_mix()) {
        if (mode == 1 && !song_paused) { mu_quiet = 1; mu_spawn(mu_elapsed()); }
        return;
    }
    mu_wait_game = !song_paused;
    music_stop();
}

static void music_game_end(void) {
    mu_in_game = 0;
    if (mu_quiet) {
        mu_quiet = 0;
        if (song_pid > 0 && !song_paused) mu_spawn(mu_elapsed());
    }
    if (mu_wait_game) { mu_wait_game = 0; if (song_cur >= 0 && song_pid <= 0) mu_spawn(mu_stop_pos); }
}

/* Settings > Sound > Music in games */
static const char *MU_GAME_NAMES[3] = {"Off", "On, quieter", "On"};
static void music_games_val(char *val, size_t n) { snprintf(val, n, "< %s >", tr(MU_GAME_NAMES[pref_int("ember/music_games", 0) % 3])); }
static void music_games_change(int d) {
    int m = (pref_int("ember/music_games", 0) % 3 + 3 + d) % 3;
    pref_set_int("ember/music_games", m);
#ifndef EMBER_DESKTOP
    /* the sound setup with (or without) the mixer; the music opens it again */
    int was = song_pid > 0 && !song_paused;
    music_stop();
    char *argv[] = {"ember-volume", "mix", NULL};
    run_quiet(argv);
    if (was) mu_spawn(mu_stop_pos);
    if (m && !mu_can_mix()) { toast("Not with Bluetooth headphones: the music waits for the game there"); return; }
#endif
    toast(m ? "Your music keeps playing in games" : "Your music waits while you play, then goes on");
}

/* ================= videos ================= */

static int vd_cur = -1;                     /* vd_lib index playing, or -1 */
static int vd_paused, vd_osd_until;
static double vd_pos0, vd_dur, vd_pause_pos;
static Uint32 vd_t0;
static int vd_was_music;

static const char *vd_resume_file(void) {
    static char p[PATH_LEN + 32];
    snprintf(p, sizeof p, "%s/video-resume", G.data_dir);
    return p;
}

/* where this video was stopped (0: from the start) */
static double vd_resume_get(const char *path) {
    FILE *f = fopen(vd_resume_file(), "r");
    if (!f) return 0;
    char line[PATH_LEN + 32];
    double at = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        char *tab = strchr(line, '\t');
        if (tab && !strcmp(tab + 1, path)) at = atof(line);
    }
    fclose(f);
    return at;
}

/* keeps the last 100 videos' places; at 0 forgets this one */
static void vd_resume_set(const char *path, double at) {
    char (*keep)[PATH_LEN + 32] = calloc(100, PATH_LEN + 32);
    if (!keep) return;
    int n = 0;
    FILE *f = fopen(vd_resume_file(), "r");
    if (f) {
        char line[PATH_LEN + 32];
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            char *tab = strchr(line, '\t');
            if (!tab || !strcmp(tab + 1, path)) continue;
            if (n == 99) { memmove(keep[0], keep[1], (size_t)98 * sizeof *keep); n = 98; }
            snprintf(keep[n++], sizeof *keep, "%s", line);
        }
        fclose(f);
    }
    if (at > 0) snprintf(keep[n++], sizeof *keep, "%.0f\t%s", at, path);
    char tmp[PATH_LEN + 40];
    snprintf(tmp, sizeof tmp, "%s.tmp", vd_resume_file());
    if ((f = fopen(tmp, "w"))) {
        for (int i = 0; i < n; i++) fprintf(f, "%s\n", keep[i]);
        fclose(f);
        rename(tmp, vd_resume_file());
    }
    free(keep);
}

/* chapters: "<video>.chapters.txt" beside it, a line each ("1:45 Part 1" or
   "1:02:30 Part 5"; lines without a time are left out), else the ones inside
   the file. START lists them, SELECT goes to the next. */
#define VD_CHAPS 99
static struct { double at; char name[96]; } vd_chap[VD_CHAPS];
static int vd_nchap, vd_chap_open, vd_chap_sel;

static void vd_chap_add(double at, const char *name) {
    if (vd_nchap >= VD_CHAPS || at < 0 || (vd_dur > 0 && at >= vd_dur - 2)) return;
    int i = vd_nchap++;
    for (; i > 0 && vd_chap[i - 1].at > at; i--) vd_chap[i] = vd_chap[i - 1];   /* in order */
    vd_chap[i].at = at;
    if (name && *name) snprintf(vd_chap[i].name, sizeof vd_chap[i].name, "%s", name);
    else vd_chap[i].name[0] = 0;
}

static void vd_chap_load(const char *path) {
    vd_nchap = vd_chap_open = 0;
    char p[PATH_LEN + 32], line[256];
    snprintf(p, sizeof p, "%s", path);
    char *dot = strrchr(p, '.'), *sl = strrchr(p, '/');
    if (dot && dot > sl) *dot = 0;
    snprintf(p + strlen(p), sizeof p - strlen(p), ".chapters.txt");
    FILE *f = fopen(p, "r");
    if (f) {
        while (fgets(line, sizeof line, f)) {
            line[strcspn(line, "\r\n")] = 0;
            const char *c = line;
            if (!strncmp(c, "\xef\xbb\xbf", 3)) c += 3;      /* a text editor's mark */
            while (*c == ' ' || *c == '\t') c++;
            double at = 0;
            int parts = 0;
            for (char *e; isdigit((unsigned char)*c); c = e + 1) {
                double v = strtod(c, &e);
                at = at * 60 + v;
                parts++;
                if (*e != ':') { c = e; break; }
            }
            if (parts < 2 || parts > 3 || (*c && *c != ' ' && *c != '\t')) continue;
            while (*c == ' ' || *c == '\t') c++;
            vd_chap_add(at, c);
        }
        fclose(f);
        if (vd_nchap) return;
    }
    char *argv[] = {"ffprobe", "-v", "quiet", "-show_entries", "chapter=start_time:chapter_tags=title", "-of", "default", (char *)path, NULL};
    int fd;
    pf_pid pid = pf_spawn_reader(argv, PF_NO_INPUT | PF_WITH_PARENT, &fd, 0, 0);
    if (pid < 0) return;
    static char buf[16384];
    size_t have = 0;
    long n;
    while (have < sizeof buf - 1 && (n = pf_read(fd, buf + have, sizeof buf - 1 - have)) > 0) have += (size_t)n;
    buf[have] = 0;
    pf_close(fd);                         /* before the wait: a longer list can't hold it up */
    pf_wait(pid);
    double at = -1;
    char name[96] = "";
    for (char *l = strtok(buf, "\r\n"); l; l = strtok(NULL, "\r\n")) {
        if (!strncmp(l, "start_time=", 11)) at = atof(l + 11);
        else if (!strncasecmp(l, "TAG:title=", 10)) snprintf(name, sizeof name, "%s", l + 10);
        else if (!strcmp(l, "[/CHAPTER]")) { vd_chap_add(at, name); at = -1; name[0] = 0; }
    }
}

/* the chapter playing at a time, -1 before the first */
static int vd_chap_at(double at) {
    int i = vd_nchap - 1;
    while (i >= 0 && vd_chap[i].at > at + 0.5) i--;
    return i;
}

static void vd_chap_name(int i, char *out, size_t n) {
    if (vd_chap[i].name[0]) snprintf(out, n, "%s", vd_chap[i].name);
    else snprintf(out, n, "%s %d", tr("Chapter"), i + 1);
}

static double vd_elapsed(void) {
    if (vd_paused) return vd_pause_pos;
    double e = vd_pos0 + (SDL_GetTicks() - vd_t0) / 1000.0;
    return vd_dur > 0 && e > vd_dur ? vd_dur : e;
}

/* the frames at screen size (twice that on a computer: big windows) */
static void vd_spawn(double at) {
    preview_stop();
    navsnd_close();                       /* the video's sound needs the sound card (uisound.h) */
    int k = DESKTOP ? 2 : 1;
    preview_start_at(vd_lib.files[vd_cur], SCREEN_W * k & ~1, SCREEN_H * k & ~1, at, 1);
    vd_pos0 = at;
    vd_t0 = SDL_GetTicks();
    vd_paused = 0;
}

static void vd_osd(void) { vd_osd_until = (int)(SDL_GetTicks() + 3000); }

static void vd_play(int idx, int resume) {
    if (idx < 0 || idx >= vd_lib.n) return;
    if (song_pid > 0 && !song_paused) { vd_was_music = 1; music_stop(); }   /* one sound at a time */
    vd_cur = idx;
    vd_dur = md_probe(vd_lib.files[idx], NULL, NULL, NULL, 0);
    vd_chap_load(vd_lib.files[idx]);
    double at = resume ? vd_resume_get(vd_lib.files[idx]) : 0;
    if (vd_dur > 0 && at > vd_dur - 10) at = 0;
    vd_spawn(at);
    vd_osd();
    if (at > 0) {
        char t[32], m[96];
        md_time(at, t, sizeof t);
        snprintf(m, sizeof m, tr("Picking up at %s (Y: from the start)"), t);
        toast(m);
    }
}

/* back to the list; remembers the place (not near either end) */
static void vd_close(void) {
    if (vd_cur < 0) return;
    double at = vd_elapsed();
    vd_resume_set(vd_lib.files[vd_cur], at > 20 && (vd_dur <= 0 || at < vd_dur - 20) ? at : 0);
    preview_stop();
    vd_cur = -1;
    vd_paused = 0;
    if (vd_was_music) { vd_was_music = 0; if (song_cur >= 0 && song_pid <= 0) mu_spawn(mu_stop_pos); }
}

static void vd_toggle_pause(void) {
    if (vd_paused) { vd_spawn(vd_pause_pos); return; }
    vd_pause_pos = vd_elapsed();
    preview_stop();                          /* the last frame stays in pv.tex */
    vd_paused = 1;
}

static void vd_seek(double by) {
    double at = vd_elapsed() + by;
    if (at < 0) at = 0;
    if (vd_dur > 0 && at > vd_dur - 2) at = vd_dur - 2 > 0 ? vd_dur - 2 : 0;
    if (vd_paused) { vd_pause_pos = at; return; }
    vd_spawn(at);
}

/* to a chapter (keeps playing or paused) */
static void vd_chap_go(int i) {
    if (i < 0 || i >= vd_nchap) return;
    vd_seek(vd_chap[i].at - vd_elapsed());   /* (the bar shows its name) */
}

/* ================= the screens ================= */

static void md_scan_now(void) {
    if (md_videos) md_scan(&vd_lib, "videos", VD_EXT);
    else { md_scan(&mu_lib, "music", MU_EXT); mu_tags_load(); mu_tags_scan(); mu_pls_scan(); mu_stats_load(); }
}

static void music_open_from(enum Screen ret) {
    md_videos = 0;
    md_ret = ret;
    /* a rescan would move the indexes under the song playing: only when idle */
    if (song_cur < 0 || !mu_lib.files) md_scan_now();
    mu_resume_load();
    md_dir[0] = 0;
    md_list();
    mu_view = song_cur >= 0 ? 0 : 1;
    G.screen = SCR_MUSIC;
}

static void videos_open_from(enum Screen ret) {
    md_videos = 1;
    md_ret = ret;
    md_scan_now();
    md_dir[0] = 0;
    md_list();
    vd_cur = -1;
    G.screen = SCR_MUSIC;
}

static void draw_md_list_w(int y0, int rows, int w) {
    int rh = 40;
    if (md_sel < md_top) md_top = md_sel;
    if (md_sel >= md_top + rows) md_top = md_sel - rows + 1;
    for (int r = 0; r < rows && md_top + r < md_nents; r++) {
        int i = md_top + r, y = y0 + r * rh, sel = i == md_sel;
        MdEnt *e = &md_ents[i];
        if (sel) fill_round(16, y, w - 32, rh - 4, 10, C_ACCENT);
        Col c = sel ? C_DARK : C_TEXT;
        char right[48] = "";
        if (e->kind == ME_DIR) snprintf(right, sizeof right, "%d  >", e->count);
        else if (e->kind == ME_ALL || e->kind == ME_SHUFFLE) snprintf(right, sizeof right, "%d", e->count);
        else if (!md_videos && e->idx == song_cur) snprintf(right, sizeof right, "%s", music_playing() ? tr("playing") : tr("paused"));
        else if (md_videos && vd_resume_get(e->path) > 0) {
            char t[32];
            md_time(vd_resume_get(e->path), t, sizeof t);
            snprintf(right, sizeof right, "%s %s", tr("at"), t);
        }
        int rw = right[0] ? (w < SCREEN_W ? 76 : 110) : 0;
        char name[300];
        int folder = e->kind == ME_DIR && (md_videos || (md_dir[0] && md_dir[0] != MD_V) || (md_dir[0] == MD_V && md_dir[1] == 'F'));
        snprintf(name, sizeof name, "%s%s", folder ? "/ " : e->kind == ME_SHUFFLE ? "~ " : "", e->kind == ME_FILE || !md_dir[0] || e->kind == ME_ALL ? tr(e->name) : e->name);
        draw_text(G.f_med, name, 32, y + 6, !sel && e->kind == ME_FILE && !md_videos && e->idx == song_cur ? C_ACCENT2 : c, 0, w - 72 - rw);
        if (right[0]) draw_text(G.f_small, right, w - 32, y + 10, sel ? C_DARK : C_DIM, 2, rw);
    }
}

static void draw_md_list(int y0, int rows) { draw_md_list_w(y0, rows, SCREEN_W); }

static void draw_md_title(const char *what) {
    char t[PATH_LEN + 64];
    if (md_dir[0] == MD_V) {
        const char *b = strrchr(md_dir, MD_SEP);
        if (md_dir[1] == 'P' && b) {                /* a playlist: its name */
            char nm[256];
            if (mu_in_quick()) snprintf(nm, sizeof nm, "%s", tr("Quick list"));
            else if (b[1] == '?') snprintf(nm, sizeof nm, "%s", tr(b[2] == 'm' ? "Most played" : b[2] == 'r' ? "Recently added" : "Top rated"));
            else md_base(b + 1, nm, sizeof nm);
            snprintf(t, sizeof t, "%s / %s", tr(mu_kind_name('P')), nm);
        } else if (md_dir[1] == 'L' && b) {         /* an album: its name */
            snprintf(t, sizeof t, "%s / %s", tr(mu_kind_name('L')), b + 1);
        } else if (b) {
            const char *comp[4];
            int len[4], nc = mu_vparse(md_dir, comp, len);
            snprintf(t, sizeof t, "%s / %s", tr(mu_kind_name(md_dir[1])), b[1] ? b + 1 : tr(mu_unknown(mu_kind_fields(md_dir[1])[nc - 1])));
        }
        else snprintf(t, sizeof t, "%s / %s", tr(what), tr(mu_kind_name(md_dir[1])));
    } else if (md_dir[0]) {
        const char *b = strrchr(md_dir, '/');
        snprintf(t, sizeof t, "%s / %s", tr(what), b ? b + 1 : md_dir);
    } else snprintf(t, sizeof t, "%s  (%d)", tr(what), md_lib()->n);
    draw_header(t);
}

/* ---------- Album covers: the albums as a grid of their covers ----------
 * Each album's cover is the picture beside its songs (cover.jpg ...), else
 * the one inside its first song, taken out in the background one album at a
 * time into DATA/cache/covers. Small copies (load_art_cached) keep it quick. */
#define MU_GRID_COLS 4
#define MU_GRID_ROWS 2
static int mu_from_covers;                  /* an album opened from Album covers: B goes back there */
static int mu_grid_top;                     /* first row shown */
typedef struct { int song; SDL_Texture *t; unsigned gen; Uint32 used; int none; } MuCov;
static MuCov mu_covs[24];
static pf_pid mu_cov_pid;
static int mu_cov_song = -1;                /* the song whose cover mu_cov_pid takes out */

static int mu_in_covers(void) { return !md_videos && md_dir[0] == MD_V && md_dir[1] == 'V'; }

static void mu_cov_cache_path(int song, char *out, size_t n) {
    unsigned long h = 2166136261u;
    for (const char *c = mu_lib.files[song]; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
    snprintf(out, n, "%s/cache/covers/%08lx.img", G.data_dir, h & 0xffffffffu);
}

/* the cover of the album that song starts; NULL not (yet) there. At most
   *budget pictures are loaded per frame, so moving stays smooth. */
static SDL_Texture *mu_cov_get(int song, int *budget) {
    MuCov *c = NULL, *old = &mu_covs[0];
    for (int i = 0; i < 24; i++) {
        if (mu_covs[i].song == song + 1) { c = &mu_covs[i]; break; }
        if (mu_covs[i].used < old->used) old = &mu_covs[i];
    }
    if (c && (c->t || c->none) && c->gen == ren_gen) { c->used = SDL_GetTicks(); return c->t; }
    if (*budget <= 0) return NULL;
    char path[PATH_LEN] = "";
    if (!mu_cover_beside(mu_lib.files[song], path, sizeof path)) {
        mu_cov_cache_path(song, path, sizeof path);
        if (!file_exists(path)) {
            /* not taken out yet: one at a time, in the background */
            if (mu_cov_pid > 0) return NULL;
            if (mu_cov_song == song) {          /* tried: the song has no picture */
                if (!c) { c = old; if (c->t) SDL_DestroyTexture(c->t); }
                *c = (MuCov){song + 1, NULL, ren_gen, SDL_GetTicks(), 1};
                return NULL;
            }
            char dir[PATH_LEN];
            snprintf(dir, sizeof dir, "%s/cache", G.data_dir);
            pf_mkdir(dir);
            snprintf(dir, sizeof dir, "%s/cache/covers", G.data_dir);
            pf_mkdir(dir);
            char *argv[] = {"ffmpeg", "-nostdin", "-loglevel", "quiet", "-y", "-i", mu_lib.files[song], "-an", "-map", "0:v:0?",
                            "-c:v", "copy", "-frames:v", "1", "-f", "image2", path, NULL};
            mu_cov_pid = pf_spawn(argv, PF_QUIET | PF_NO_INPUT);
            mu_cov_song = song;
            return NULL;
        }
    }
    (*budget)--;
    if (!c) { c = old; if (c->t) SDL_DestroyTexture(c->t); }
    *c = (MuCov){song + 1, NULL, ren_gen, SDL_GetTicks(), 1};
    SDL_Surface *sf = load_art_cached(path);
    if (sf) { c->t = SDL_CreateTextureFromSurface(G.ren, sf); SDL_FreeSurface(sf); }
    c->none = !c->t;
    return c->t;
}

static void draw_mu_covers(void) {
    if (mu_cov_pid > 0 && pf_done(mu_cov_pid, NULL)) mu_cov_pid = 0;
    int cw = 150, gap = (SCREEN_W - MU_GRID_COLS * cw) / (MU_GRID_COLS + 1), ch = cw + 34, y0 = 58;
    int row = md_sel / MU_GRID_COLS;
    if (row < mu_grid_top) mu_grid_top = row;
    if (row >= mu_grid_top + MU_GRID_ROWS) mu_grid_top = row - MU_GRID_ROWS + 1;
    int budget = 2;
    for (int r = 0; r < MU_GRID_ROWS; r++)
        for (int k = 0; k < MU_GRID_COLS; k++) {
            int i = (mu_grid_top + r) * MU_GRID_COLS + k;
            if (i >= md_nents) break;
            MdEnt *e = &md_ents[i];
            int x = gap + k * (cw + gap), y = y0 + r * ch, sel = i == md_sel;
            fill_round(x - 5, y - 5, cw + 10, cw + 10, 12, sel ? C_ACCENT : C_PANEL);
            SDL_Texture *t = e->idx >= 0 ? mu_cov_get(e->idx, &budget) : NULL;
            if (t) draw_art(t, x, y, cw, cw);
            else {
                int custom = 0;
                SDL_Texture *ic = tile_icon(MAX_SYSTEMS + T_MUSIC, "music", &custom);
                if (ic) {
                    Col m = sel ? C_DARK : C_DIM;
                    if (!custom) SDL_SetTextureColorMod(ic, m.r, m.g, m.b);
                    draw_art(ic, x + cw / 4, y + cw / 4, cw / 2, cw / 2);
                    SDL_SetTextureColorMod(ic, 255, 255, 255);
                }
            }
            const char *nm = e->idx >= 0 && mu_tags ? mu_tags[e->idx].album : e->name;
            draw_text(G.f_small, nm[0] ? nm : tr(mu_unknown('l')), x + cw / 2, y + cw + 8, sel ? C_ACCENT2 : C_TEXT, 1, cw + 2 * gap - 8);
        }
    /* the album chosen, in full */
    if (md_sel >= 0 && md_sel < md_nents && md_ents[md_sel].idx >= 0 && mu_tags) {
        MuTag *t = &mu_tags[md_ents[md_sel].idx];
        char line[300];
        snprintf(line, sizeof line, "%s  \xC2\xB7  %d %s", t->aartist[0] ? t->aartist : tr(mu_unknown('a')),
                 md_ents[md_sel].count, tr(md_ents[md_sel].count == 1 ? "song" : "songs"));
        draw_text(G.f_small, line, SCREEN_W / 2, y0 + MU_GRID_ROWS * ch + 2, C_DIM, 1, SCREEN_W - 40);
    }
    if (md_nents > MU_GRID_COLS * MU_GRID_ROWS) {   /* where in the albums */
        char pg[32];
        snprintf(pg, sizeof pg, "%d / %d", md_sel + 1, md_nents);
        draw_text(G.f_small, pg, SCREEN_W - 20, 16, C_DIM, 2, 0);
    }
    mu_footer("A  open     X  play shuffled     Y  add to list     L/R  letter     B  back");
}

static void draw_mu_library(void) {
    draw_md_title("Music");
    if (!mu_lib.n) {
        draw_text(G.f_med, "No music yet", SCREEN_W / 2, 150, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, DESKTOP ? "Put MP3, OGG, FLAC or M4A files in the music folder of your games folder"
                                     : "Put MP3, OGG, FLAC or M4A files in the music folder of your games card", SCREEN_W / 2, 200, C_DIM, 1, SCREEN_W - 40);
        draw_text(G.f_small, "Folders are fine: music/Artist/Album/01 Song.mp3", SCREEN_W / 2, 228, C_DIM, 1, SCREEN_W - 40);
        if (!DESKTOP) draw_text(G.f_small, "The companion app's Music page uploads them over Wi-Fi.", SCREEN_W / 2, 256, C_DIM, 1, SCREEN_W - 40);
        draw_footer("B  back");
        return;
    }
    if (mu_in_covers()) { draw_mu_covers(); return; }
    int rows = (SCREEN_H - 34 - 56 - (song_cur >= 0 ? 30 : 0)) / 40;
    draw_md_list(56, rows);
    if (song_cur >= 0) {
        char now[600];
        snprintf(now, sizeof now, "%s %s%s%s", tr(music_playing() ? "Playing:" : "Paused:"), mu_title, mu_artist[0] ? "  -  " : "", mu_artist);
        draw_text(G.f_small, now, SCREEN_W / 2, SCREEN_H - 34 - 26, C_ACCENT2, 1, SCREEN_W - 40);
    }
    if (mu_in_quick())
        mu_footer(song_cur >= 0 ? "A  play     X  shuffle     Y  take off     SELECT  now playing     B  back"
                                  : "A  play     X  play shuffled     Y  take off     B  back");
    else if (md_dir[0])
        mu_footer(song_cur >= 0 ? "A  play    X  shuffle    Y  add to list    L/R  letter    SELECT  now playing    B  back"
                                  : "A  play     X  play shuffled     Y  add to list     L/R  letter     B  back");
    else mu_footer(song_cur >= 0 ? "A  open     SELECT  now playing     B  back" : "A  open     B  back");
}

/* "aptX-HD" -> "aptX HD" */
static void mu_btc_name(const char *c, char *out, size_t n) {
    snprintf(out, n, "%s", c);
    for (char *p = out; *p; p++) if (*p == '-') *p = ' ';
}

/* "FLAC 24-bit/96 kHz" or "MP3 320 kbps/44.1 kHz" ("" when not known) */
static void mu_fmt_text(const MdFmt *f, char *out, size_t n) {
    out[0] = 0;
    if (!f->codec[0] || f->rate <= 0) return;
    static const char *lossless[] = {"flac", "alac", "wavpack", "ape", "tta", "pcm_", "dsd", NULL};
    int ll = 0;
    for (int i = 0; lossless[i]; i++) if (!strncmp(f->codec, lossless[i], strlen(lossless[i]))) ll = 1;
    char name[24], q[32] = "", r[24];
    if (!strncmp(f->codec, "pcm_", 4)) snprintf(name, sizeof name, "WAV");
    else if (!strcmp(f->codec, "vorbis")) snprintf(name, sizeof name, "OGG");
    else { snprintf(name, sizeof name, "%s", f->codec); for (char *c = name; *c; c++) *c = (char)toupper((unsigned char)*c); }
    if (ll && f->bits > 0) snprintf(q, sizeof q, "%d-bit/", f->bits);
    else if (!ll && f->kbps > 0) snprintf(q, sizeof q, "%d kbps/", f->kbps);
    if (f->rate % 1000) snprintf(r, sizeof r, "%.1f kHz", f->rate / 1000.0);
    else snprintf(r, sizeof r, "%d kHz", f->rate / 1000);
    snprintf(out, n, "%s %s%s", name, q, r);
}

/* the song's quality and what is really done with it, for Now playing */
static void mu_quality_line(char *out, size_t n) {
    char src[80], how[96] = "";
    mu_fmt_text(&mu_fmt, src, sizeof src);
    if (!src[0]) { out[0] = 0; return; }
    if (song_pid > 0 || song_cur >= 0) {
        if (mu_out_why == MU_DIRECT && mu_out_rate > 0) {
            /* what the sound card opened at when known (hw_params), else what was asked */
            int rate = mu_hw_rate > 0 ? mu_hw_rate : mu_out_rate;
            char r[24];
            if (rate % 1000) snprintf(r, sizeof r, "%.1f kHz", rate / 1000.0);
            else snprintf(r, sizeof r, "%d kHz", rate / 1000);
            int bits = mu_hw_bits > 0 ? (mu_hw_bits == 32 && mu_fmt.bits <= 24 ? 24 : mu_hw_bits)
                                      : mu_out_bits == 32 ? (mu_fmt.bits > 24 ? 32 : 24) : 16;
            snprintf(how, sizeof how, tr(mu_usb_card(NULL, 0) >= 0 ? "played at %s, %d-bit on USB audio" : "played at %s, %d-bit"), r, bits);
        }
        else if (mu_out_why == MU_VIA_BT) {
            char c[24] = "", cn[24];
#ifndef EMBER_DESKTOP
            FILE *f = fopen("/run/ember-bt-codec", "r");
            if (f) { if (!fgets(c, sizeof c, f)) c[0] = 0; fclose(f); }
            c[strcspn(c, "\r\n")] = 0;
#endif
            mu_btc_name(c, cn, sizeof cn);
            if (c[0]) snprintf(how, sizeof how, "%s, %s", tr("over Bluetooth"), cn);
            else snprintf(how, sizeof how, "%s", tr("over Bluetooth"));
        }
        else if (mu_out_why == MU_VIA_TV) snprintf(how, sizeof how, "%s", tr("on the TV at 48 kHz"));
        else if (mu_out_why == MU_VIA_MIX) snprintf(how, sizeof how, "%s", tr("at 48 kHz, mixed for games"));
    }
    if (mu_rg() && song_pid > 0) snprintf(how + strlen(how), sizeof how - strlen(how), "%s%s", how[0] ? ", " : "", tr("leveled"));
    if (how[0]) snprintf(out, n, "%s  -  %s", src, how);
    else snprintf(out, n, "%s", src);
}

/* a bar with a filled part */
static void md_bar(int x, int y, int w, int h, double frac) {
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    fill_round(x, y, w, h, h / 2, C_PANEL);
    if (frac > 0) fill_round(x, y, (int)(w * frac) > h ? (int)(w * frac) : h, h, h / 2, C_ACCENT);
}

/* a rating as five dots, filled up to r */
static void mu_draw_dots(int x, int y, int r, int sel) {
    for (int i = 0; i < 5; i++)
        fill_round(x + i * 22, y, 16, 16, 8, i < r ? (sel ? C_DARK : C_ACCENT) : (sel ? C_ACCENT2 : C_DIM));
}

/* the sleep timer's choices (minutes; -1 the end of this song) */
static const int MU_SLEEP[] = {0, 15, 30, 45, 60, 90, -1};
#define MU_NSLEEP ((int)(sizeof MU_SLEEP / sizeof *MU_SLEEP))
static void mu_sleep_text(char *out, size_t n) {
    if (mu_sleep_eos) snprintf(out, n, "%s", tr("After this song"));
    else if (mu_sleep_at) {
        int m = (int)((mu_sleep_at - SDL_GetTicks()) / 60000) + 1;
        snprintf(out, n, tr("Pause in %d min"), m);
    } else snprintf(out, n, "%s", tr("Off"));
}

/* START on Now playing: sleep timer, rating, shuffle, repeat */
static const char *MU_OPT_NAMES[] = {"Sleep timer", "Rating", "Shuffle", "Repeat", "Volume leveling", "Bluetooth codec"};
/* Bluetooth headphones: the codecs both sides have (ember-bt codecs), read when the panel opens */
static char mu_btc[8][16];
static int mu_nbtc, mu_btc_cur;
#define MU_NOPTS (6 + (mu_nbtc > 1))   /* the last: Buttons */
static void mu_btc_read(void) {
    mu_nbtc = mu_btc_cur = 0;
#ifndef EMBER_DESKTOP
    if (!file_exists("/run/ember-audio-bt")) return;
    char out[512] = "", *argv[] = {"ember-bt", "codecs", NULL};
    if (cmd_capture(argv, out, sizeof out) != 0) return;
    char sel[16] = "", *av = strstr(out, "available ");
    if (!strncmp(out, "selected ", 9)) sscanf(out + 9, "%15s", sel);
    for (char *t = av ? strtok(av + 10, " \r\n") : NULL; t && mu_nbtc < 8; t = strtok(NULL, " \r\n")) {
        if (!strcmp(t, sel)) mu_btc_cur = mu_nbtc;
        snprintf(mu_btc[mu_nbtc++], sizeof mu_btc[0], "%s", t);
    }
#endif
}

static void draw_mu_opts(void) {
    int w = 540, rh = 46, h = MU_NOPTS * rh + 62, x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2 - 10;
    fill_round(x, y, w, h, 16, C_PANEL);
    draw_text(G.f_med, mu_title, SCREEN_W / 2, y + 12, C_ACCENT2, 1, w - 40);
    static const char *shuf[3] = {"Off", "Songs", "Albums"}, *rep[3] = {"All", "This song", "Off"};
    static const char *lev[3] = {"Off", "Songs", "Albums"};
    for (int i = 0; i < MU_NOPTS; i++) {
        int ry = y + 52 + i * rh, sel = i == mu_opt_sel;
        if (sel) fill_round(x + 12, ry, w - 24, rh - 6, 10, C_ACCENT);
        Col c = sel ? C_DARK : C_TEXT;
        if (i == MU_NOPTS - 1) {            /* Buttons: the card of what each one does */
            draw_text(G.f_med, "Buttons", x + 28, ry + 6, c, 0, 260);
            draw_text(G.f_small, "A  show", x + w - 28, ry + 10, c, 2, 240);
            continue;
        }
        draw_text(G.f_med, MU_OPT_NAMES[i], x + 28, ry + 6, c, 0, 260);
        char v[96] = "";
        if (i == 0) mu_sleep_text(v, sizeof v);
        else if (i == 2) snprintf(v, sizeof v, "%s", tr(shuf[mu_shuffle()]));
        else if (i == 3) snprintf(v, sizeof v, "%s", tr(rep[mu_repeat()]));
        else if (i == 4) snprintf(v, sizeof v, "%s", tr(lev[mu_rg()]));
        else if (i == 5) mu_btc_name(mu_btc[mu_btc_cur], v, sizeof v);
        if (i == 1) {
            if (mu_rating && song_cur >= 0 && !mu_is_radio(mu_lib.files[song_cur])) mu_draw_dots(x + w - 160, ry + 15, mu_rating[song_cur], sel);
        } else {
            char t[128];
            snprintf(t, sizeof t, "<  %s  >", v);
            draw_text(G.f_small, t, x + w - 28, ry + 10, c, 2, 240);
        }
    }
    mu_footer(mu_opt_sel == MU_NOPTS - 1 ? "A  show the buttons     UP/DOWN  choose     B  close" : "UP/DOWN  choose     LEFT/RIGHT  change     B  close");
}

static void mu_opts_input(enum Action a) {
    if (a == A_OK && mu_opt_sel == MU_NOPTS - 1) {   /* Buttons */
        mu_opts = 0;
        tip_on = TIP_MUSNOW;
        tip_since = SDL_GetTicks();
        return;
    }
    if (a == A_BACK || a == A_MENU || a == A_OK) { mu_opts = 0; return; }
    if (mu_opt_sel == MU_NOPTS - 1) return;
    if (a == A_UP) mu_opt_sel = (mu_opt_sel + MU_NOPTS - 1) % MU_NOPTS;
    if (a == A_DOWN) mu_opt_sel = (mu_opt_sel + 1) % MU_NOPTS;
    if (a != A_LEFT && a != A_RIGHT) return;
    int d = a == A_RIGHT ? 1 : -1;
    switch (mu_opt_sel) {
    case 0:
        mu_sleep_choice = (mu_sleep_choice + d + MU_NSLEEP) % MU_NSLEEP;
        mu_sleep_eos = MU_SLEEP[mu_sleep_choice] < 0;
        mu_sleep_at = MU_SLEEP[mu_sleep_choice] > 0 ? SDL_GetTicks() + (Uint32)MU_SLEEP[mu_sleep_choice] * 60000u : 0;
        if (mu_sleep_eos && mu_chain_n > 0 && music_playing()) mu_spawn(mu_elapsed());   /* (stop at this song's end) */
        break;
    case 1:
        if (!mu_rating || song_cur < 0 || mu_is_radio(mu_lib.files[song_cur])) break;
        if ((d > 0 && mu_rating[song_cur] < 5) || (d < 0 && mu_rating[song_cur] > 0)) {
            mu_rating[song_cur] = (unsigned char)(mu_rating[song_cur] + d);
            mu_stats_save();
        }
        break;
    case 2: mu_set_shuffle((mu_shuffle() + d + 3) % 3); break;
    case 3:
        pref_set_int("ember/music_repeat", (mu_repeat() + d + 3) % 3);
        if (mu_chain_n > 0 && music_playing()) mu_spawn(mu_elapsed());   /* (gapless stream: this song on its own) */
        break;
    case 4:
        pref_set_int("ember/music_rg", (mu_rg() + d + 3) % 3);
        if (music_playing()) mu_spawn(mu_elapsed());   /* heard at once */
        break;
    case 5: {                               /* the headphones change codec; the song goes on in it */
        int to = (mu_btc_cur + d + mu_nbtc) % mu_nbtc;
        char out[256], *argv[] = {"ember-bt", "codec", mu_btc[to], NULL};
        int playing = music_playing();
        double at = mu_elapsed();
        if (playing) mu_kill();
        if (cmd_capture(argv, out, sizeof out) == 0) mu_btc_cur = to;
        else toast("The headphones didn't take that codec");
        if (playing) mu_spawn(at);
        break;
    }
    }
}

static void draw_mu_now(void) {
    draw_header("Now playing");
    int cs = SCREEN_H >= 480 ? 220 : 180, cx = 30, cy = 66;
    fill_round(cx - 4, cy - 4, cs + 8, cs + 8, 14, C_PANEL);
    if (mu_cover_file[0] && (!mu_cover || mu_cover_gen != ren_gen)) {
        mu_cover = NULL;
        mu_cover_gen = ren_gen;
        SDL_Surface *sf = IMG_Load(mu_cover_file);
        if (sf) { mu_cover = SDL_CreateTextureFromSurface(G.ren, sf); SDL_FreeSurface(sf); }
        if (!mu_cover) mu_cover_file[0] = 0;   /* not a picture after all */
    }
    if (mu_cover) draw_art(mu_cover, cx, cy, cs, cs);
    else {
        int custom = 0;
        SDL_Texture *ic = tile_icon(MAX_SYSTEMS + T_MUSIC, "music", &custom);
        if (ic) {
            if (!custom) SDL_SetTextureColorMod(ic, C_ACCENT.r, C_ACCENT.g, C_ACCENT.b);
            draw_art(ic, cx + cs / 4, cy + cs / 4, cs / 2, cs / 2);
            SDL_SetTextureColorMod(ic, 255, 255, 255);
        }
    }
    int tx = cx + cs + 26, tw = SCREEN_W - tx - 24;
    draw_text(G.f_med, mu_title, tx, cy + 6, C_TEXT, 0, tw);
    if (mu_artist[0]) draw_text(G.f_small, mu_artist, tx, cy + 44, C_ACCENT2, 0, tw);
    if (mu_album[0]) draw_text(G.f_small, mu_album, tx, cy + 70, C_DIM, 0, tw);
    char st[96];
    snprintf(st, sizeof st, "%s %d / %d", tr(mu_is_radio(mu_lib.files[song_cur]) ? "Station" : "Song"), mu_qpos + 1, mu_nq);
    draw_text(G.f_small, st, tx, cy + 110, C_DIM, 0, tw);
    static const char *rep[3] = {"Repeat: all", "Repeat: this song", "Repeat: off"};
    static const char *shuf[3] = {"Shuffle: off", "Shuffle: on", "Shuffle: albums"};
    snprintf(st, sizeof st, "%s     %s", tr(shuf[mu_shuffle()]), tr(rep[mu_repeat()]));
    if (!mu_is_radio(mu_lib.files[song_cur])) {
        draw_text(G.f_small, st, tx, cy + 136, C_DIM, 0, tw);
        if (mu_rating && mu_rating[song_cur]) mu_draw_dots(tx, cy + 166, mu_rating[song_cur], 0);
    }
    if (mu_sleep_at || mu_sleep_eos) {
        mu_sleep_text(st, sizeof st);
        draw_text(G.f_small, st, SCREEN_W - 24, cy + cs - 28, C_ACCENT2, 2, 220);
    }
    const char *state = song_paused ? "Paused" : song_pid <= 0 ? "Stopped" : "Playing";
    draw_text(G.f_med, state, tx, cy + cs - 34, song_pid > 0 && !song_paused ? C_ACCENT : C_DIM, 0, tw);

    /* time and progress */
    int by = cy + cs + 28;
    double e = mu_seek_to >= 0 ? mu_seek_to : mu_elapsed();
    int live = mu_is_radio(mu_lib.files[song_cur]);
    md_bar(30, by, SCREEN_W - 60, 10, live ? (song_pid > 0 && !song_paused ? 1 : 0) : mu_dur > 0 ? e / mu_dur : 0);
    char a[32], b[32];
    md_time(e, a, sizeof a);
    draw_text(G.f_small, a, 30, by + 18, C_DIM, 0, 0);
    if (mu_dur > 0) { md_time(mu_dur, b, sizeof b); draw_text(G.f_small, b, SCREEN_W - 30, by + 18, C_DIM, 2, 0); }
    if (live) draw_text(G.f_small, "LIVE", SCREEN_W - 30, by + 18, C_ACCENT, 2, 0);
    else {
        char q[200];
        mu_quality_line(q, sizeof q);
        if (q[0]) draw_text(G.f_small, q, SCREEN_W / 2, by + 18, C_DIM, 1, SCREEN_W - 220);
    }
    if (mu_nq > 1) {
        int nx = mu_qpos + 1 < mu_nq ? mu_qpos + 1 : 0;
        char nm[256], up[320];
        if (mu_tags) snprintf(nm, sizeof nm, "%s", mu_tags[mu_q[nx]].title);
        else md_base(mu_lib.files[mu_q[nx]], nm, sizeof nm);
        snprintf(up, sizeof up, "%s %s", tr("Next:"), nm);
        draw_text(G.f_small, up, SCREEN_W / 2, by + 48, C_DIM, 1, SCREEN_W - 80);
    }
    int on = music_playing();
    if (live) mu_footer(on ? "A  pause   L/R  station   START  options   SELECT  library" : "A  play   L/R  station   START  options   SELECT  library");
    else mu_footer(on ? "A  pause   L/R  song   START  options   LEFT/RIGHT  10 s   X  shuffle   Y  repeat   SELECT  library"
                      : "A  play   L/R  song   START  options   LEFT/RIGHT  10 s   X  shuffle   Y  repeat   SELECT  library");
    if (mu_opts) draw_mu_opts();
}

#define VD_CHAP_ROWS 7
static void draw_vd_chapters(void) {
    int w = 540, rh = 44, rows = vd_nchap < VD_CHAP_ROWS ? vd_nchap : VD_CHAP_ROWS;
    int h = rows * rh + 68, x = (SCREEN_W - w) / 2, y = (SCREEN_H - h) / 2 - 10;
    int top = vd_chap_sel - rows / 2, now = vd_chap_at(vd_elapsed());
    if (top > vd_nchap - rows) top = vd_nchap - rows;
    if (top < 0) top = 0;
    fill_round(x, y, w, h, 16, C_PANEL);
    draw_text(G.f_med, "Chapters", SCREEN_W / 2, y + 12, C_ACCENT2, 1, w - 40);
    for (int r = 0; r < rows; r++) {
        int i = top + r, ry = y + 56 + r * rh, sel = i == vd_chap_sel;
        char nm[96], t[32];
        if (sel) fill_round(x + 12, ry, w - 24, rh - 4, 10, C_ACCENT);
        vd_chap_name(i, nm, sizeof nm);
        md_time(vd_chap[i].at, t, sizeof t);
        draw_text(G.f_med, nm, x + 28, ry + 6, sel ? C_DARK : i == now ? C_ACCENT2 : C_TEXT, 0, w - 160);
        draw_text(G.f_small, t, x + w - 28, ry + 10, sel ? C_DARK : C_DIM, 2, 110);
    }
    mu_footer("UP/DOWN  choose     A  play from here     B  close");
}

static void draw_vd_player(void) {
    fill(0, 0, SCREEN_W, SCREEN_H, (Col){0, 0, 0, 255});
    SDL_Texture *t = vd_paused ? pv.tex : preview_pump();
    if (t && pv.gen == ren_gen) { SDL_Rect r = {0, 0, SCREEN_W, SCREEN_H}; preview_draw(t, &r); }
    else if (!vd_paused) draw_text(G.f_small, "Starting...", SCREEN_W / 2, SCREEN_H / 2 - 10, C_DIM, 1, 0);
    if (!vd_paused && pv.eof && pv.pid > 0) {
        /* the end: the next one in the folder, else back to the list */
        int nx = vd_cur + 1;
        double at = vd_dur;
        (void)at;
        vd_resume_set(vd_lib.files[vd_cur], 0);
        preview_stop();
        int first, n = md_range(&vd_lib, md_dir, &first);
        if (nx < first + n && nx < vd_lib.n) { vd_play(nx, 1); return; }
        vd_cur = -1;
        if (vd_was_music) { vd_was_music = 0; if (song_cur >= 0 && song_pid <= 0) mu_spawn(mu_stop_pos); }
        return;
    }
    if (vd_chap_open) { draw_vd_chapters(); return; }
    if (!vd_paused && (int)SDL_GetTicks() > vd_osd_until) return;
    /* the bar at the bottom: name, time, progress */
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_BLEND);
    fill(0, SCREEN_H - 96, SCREEN_W, 96, (Col){0, 0, 0, 170});
    SDL_SetRenderDrawBlendMode(G.ren, SDL_BLENDMODE_NONE);
    char nm[256], a[32], b[32], line[96];
    md_base(vd_lib.files[vd_cur], nm, sizeof nm);
    draw_text(G.f_med, nm, 24, SCREEN_H - 90, C_TEXT, 0, SCREEN_W - (vd_nchap && !vd_paused ? 260 : 150));
    if (vd_paused) draw_text(G.f_med, "Paused", SCREEN_W - 24, SCREEN_H - 90, C_ACCENT, 2, 0);
    double e = vd_elapsed();
    md_bar(24, SCREEN_H - 52, SCREEN_W - 48, 8, vd_dur > 0 ? e / vd_dur : 0);
    for (int i = 0; vd_dur > 0 && i < vd_nchap; i++)       /* where the chapters start */
        if (vd_chap[i].at > 1) fill(24 + (int)((SCREEN_W - 48) * vd_chap[i].at / vd_dur) - 1, SCREEN_H - 55, 3, 14, C_TEXT);
    int ch = vd_chap_at(e);
    if (ch >= 0) {
        char cn[96];
        vd_chap_name(ch, cn, sizeof cn);
        if (!vd_paused) draw_text(G.f_small, cn, SCREEN_W - 24, SCREEN_H - 84, C_ACCENT2, 2, 200);
    }
    md_time(e, a, sizeof a);
    if (vd_dur > 0) { md_time(vd_dur, b, sizeof b); snprintf(line, sizeof line, "%s / %s", a, b); }
    else snprintf(line, sizeof line, "%s", a);
    draw_text(G.f_small, line, 24, SCREEN_H - 36, C_DIM, 0, 0);
    draw_text(G.f_small, vd_nchap ? "A  pause    SELECT  next chapter    START  chapters    B  stop"
                                  : "A  pause    LEFT/RIGHT  seek    L/R  video    B  stop", SCREEN_W - 24, SCREEN_H - 36, C_DIM, 2, SCREEN_W - 160);
}

/* ---------- Video cover art & thumbnails (side panel, like Games list) ---------- */
static SDL_Texture *vd_art_tex;
static unsigned vd_art_gen;
static char vd_art_key[PATH_LEN];
static pf_pid vd_thumb_pid;
static char vd_thumb_for[PATH_LEN];
static char vd_thumb_out[PATH_LEN + 64];
static int vd_thumb_early;              /* looking at the first frame now: shorter than 10 s */

static void vd_art_drop(void) {
    if (vd_art_tex && vd_art_gen == ren_gen) SDL_DestroyTexture(vd_art_tex);
    vd_art_tex = NULL;
    vd_art_key[0] = 0;
}

static int vd_cover_in_dir(const char *dir, char *out, size_t n) {
    static const char *const names[] = {"cover", "folder", "poster", "front", NULL};
    static const char *const exts[] = {".jpg", ".jpeg", ".png", ".webp", NULL};
    for (int i = 0; names[i]; i++)
        for (int j = 0; exts[j]; j++) {
            snprintf(out, n, "%s/%s%s", dir, names[i], exts[j]);
            if (file_exists(out)) return 1;
        }
    return 0;
}

static void vd_thumb_cache_path(const char *video, char *out, size_t n) {
    unsigned long h = 2166136261u;
    for (const char *c = video; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
    snprintf(out, n, "%s/cache/vthumbs/%08lx.jpg", G.data_dir, h & 0xffffffffu);
}

/* a frame from 10 s in, or the first one of a shorter video. Behind the menus
   and the player, and under another name until it is whole. */
static void vd_thumb_start(const char *video, int early) {
    char part[PATH_LEN + 80];
    snprintf(part, sizeof part, "%s.part", vd_thumb_out);
    char *argv[] = {"ffmpeg", "-nostdin", "-loglevel", "quiet", "-y", "-ss", early ? "0" : "10", "-i", (char *)video,
                    "-frames:v", "1", "-vf", "scale=360:-2", "-q:v", "4", "-f", "mjpeg", part, NULL};
    vd_thumb_early = early;
    vd_thumb_pid = pf_spawn(argv, PF_QUIET | PF_NO_INPUT | PF_LOW_PRIORITY);
}

/* 1 when the one that was being made is finished, with or without a picture */
static int vd_thumb_done(void) {
    if (vd_thumb_pid <= 0 || !pf_done(vd_thumb_pid, NULL)) return 0;
    vd_thumb_pid = 0;
    char part[PATH_LEN + 80];
    struct stat st;
    snprintf(part, sizeof part, "%s.part", vd_thumb_out);
    if (stat(part, &st) == 0 && st.st_size > 0) { if (rename(part, vd_thumb_out) != 0) remove(part); return 1; }
    remove(part);
    if (vd_thumb_early) return 1;
    vd_thumb_start(vd_thumb_for, 1);
    return 0;
}

/* finds a sidecar picture (<video>.jpg/.png), folder cover (cover/folder/poster),
   or cached frame thumbnail for a video entry */
static int vd_art_find(const MdEnt *e, char *out, size_t n) {
    static const char *const exts[] = {".jpg", ".jpeg", ".png", ".webp", NULL};
    if (e->kind == ME_DIR) {
        if (vd_cover_in_dir(e->path, out, n)) return 1;
        for (int j = 0; exts[j]; j++) {
            snprintf(out, n, "%s%s", e->path, exts[j]);
            if (file_exists(out)) return 1;
        }
        return 0;
    }
    if (e->kind != ME_FILE) return 0;
    char base[PATH_LEN];
    snprintf(base, sizeof base, "%s", e->path);
    char *dot = strrchr(base, '.'), *sl = strrchr(base, '/');
    if (dot && (!sl || dot > sl)) *dot = 0;
    for (int j = 0; exts[j]; j++) {
        snprintf(out, n, "%s%s", base, exts[j]);
        if (file_exists(out)) return 1;
    }
    /* cached video frame thumbnail (or kick off extraction in background) */
    char th[PATH_LEN + 64];
    vd_thumb_cache_path(e->path, th, sizeof th);
    if (file_exists(th)) { snprintf(out, n, "%s", th); return 1; }
    if (md_available() && vd_thumb_pid <= 0 && strcmp(vd_thumb_for, e->path)) {
        char dir[PATH_LEN + 32];
        snprintf(dir, sizeof dir, "%s/cache", G.data_dir);
        pf_mkdir(dir);
        snprintf(dir, sizeof dir, "%s/cache/vthumbs", G.data_dir);
        pf_mkdir(dir);
        snprintf(vd_thumb_for, sizeof vd_thumb_for, "%s", e->path);
        snprintf(vd_thumb_out, sizeof vd_thumb_out, "%s", th);
        vd_thumb_start(e->path, 0);
    }
    /* fallback while thumbnail extracts or if extraction fails: folder cover */
    if (sl) {
        char dir[PATH_LEN];
        snprintf(dir, sizeof dir, "%.*s", (int)(sl - base), base);
        if (vd_cover_in_dir(dir, out, n)) return 1;
    }
    return 0;
}

static SDL_Texture *vd_art_for(const MdEnt *e) {
    if (vd_thumb_done()) vd_art_drop();    /* look again: its picture is there, or it's the next one's turn */
    if (vd_art_gen != ren_gen) vd_art_drop();
    if (!strcmp(vd_art_key, e->path)) return vd_art_tex;
    /* debounce fast scrolling just like art_for() in main.c */
    static char want[PATH_LEN];
    static Uint32 want_at;
    if (G.held && is_dir(G.held)) {
        if (strcmp(want, e->path)) { snprintf(want, sizeof want, "%s", e->path); want_at = SDL_GetTicks(); }
        if (SDL_GetTicks() - want_at < 150) return vd_art_tex;
    }
    vd_art_drop();
    snprintf(vd_art_key, sizeof vd_art_key, "%s", e->path);
    char p[PATH_LEN + 64];
    if (!vd_art_find(e, p, sizeof p)) return NULL;
    SDL_Surface *sf = load_art_cached(p);
    if (!sf) return NULL;
    vd_art_tex = SDL_CreateTextureFromSurface(G.ren, sf);
    vd_art_gen = ren_gen;
    SDL_FreeSurface(sf);
    return vd_art_tex;
}

static void draw_vd_library(void) {
    draw_md_title("Videos");
    if (!vd_lib.n) {
        draw_text(G.f_med, "No videos yet", SCREEN_W / 2, 150, C_TEXT, 1, SCREEN_W - 40);
        draw_text(G.f_small, DESKTOP ? "Put MP4, MKV, AVI or WEBM files in the videos folder of your games folder"
                                     : "Put MP4, MKV, AVI or WEBM files in the videos folder of your games card", SCREEN_W / 2, 200, C_DIM, 1, SCREEN_W - 40);
        if (!DESKTOP) draw_text(G.f_small, "720p or smaller plays smoothly on this device.", SCREEN_W / 2, 228, C_DIM, 1, SCREEN_W - 40);
        draw_footer("B  back");
        return;
    }
    SDL_Texture *art = (md_sel >= 0 && md_sel < md_nents) ? vd_art_for(&md_ents[md_sel]) : NULL;
    int lw = art ? SCREEN_W - 290 : SCREEN_W;
    draw_md_list_w(56, (SCREEN_H - 34 - 56) / 40, lw);
    if (art) {
        int px = SCREEN_W - 284;            /* box art panel on the right, matching Games list */
        fill_round(px, 56, 272, 380, 14, C_PANEL);
        draw_art(art, px + 10, 66, 252, 360);
    }
    draw_footer("A  play     Y  from the start     B  back");
}

static void draw_music(void) {
    if (md_videos) { if (vd_cur >= 0) draw_vd_player(); else draw_vd_library(); return; }
    if (mu_view == 0 && song_cur >= 0) draw_mu_now();
    else draw_mu_library();
}

/* Y in the lists: the line's songs onto the quick list (in the quick list:
   that song off it) */
static void mu_quick_y(void) {
    if (md_sel < 0 || md_sel >= md_nents) return;
    MdEnt *e = &md_ents[md_sel];
    static int ids[MD_MAX];
    if (mu_in_quick()) {
        if (e->kind != ME_FILE) return;
        int n = mu_pl_songs(mu_quick_file(), ids, MD_MAX);
        FILE *f = fopen(mu_quick_file(), "w");
        if (!f) return;
        fprintf(f, "#EXTM3U\n");
        for (int i = 0; i < n; i++) if (i != md_sel) fprintf(f, "%s\n", mu_lib.files[ids[i]]);
        fclose(f);
        toast("Taken off the quick list");
        int sel = md_sel;
        md_list();
        md_sel = sel < md_nents ? sel : md_nents - 1;
        return;
    }
    int n = 0;
    if (e->kind == ME_FILE) ids[n++] = e->idx;
    else if (e->kind == ME_DIR || e->kind == ME_ALL || e->kind == ME_SHUFFLE) {
        if (e->path[0] == MD_V && e->path[1] == 'F') return;
        n = md_songs(e->path, ids, MD_MAX);
    }
    if (n <= 0) return;
    int have = file_exists(mu_quick_file());
    FILE *f = fopen(mu_quick_file(), "a");
    if (!f) { toast("Could not write the quick list"); return; }
    if (!have) fprintf(f, "#EXTM3U\n");
    for (int i = 0; i < n; i++) if (!mu_is_radio(mu_lib.files[ids[i]])) fprintf(f, "%s\n", mu_lib.files[ids[i]]);
    fclose(f);
    char m[160];
    if (n == 1) snprintf(m, sizeof m, "%s", tr("Added to the quick list"));
    else snprintf(m, sizeof m, tr("%d songs added to the quick list"), n);
    toast(m);
}

/* the quick list as music/Playlists/List <date>.m3u8, the songs relative to it
   (so another device, or a computer, finds them) */
static void mu_quick_save(void) {
    static int ids[MD_MAX];
    int n = mu_pl_songs(mu_quick_file(), ids, MD_MAX);
    if (n <= 0 || !mu_lib.nroots) return;
    const char *root = mu_lib.roots[0];
    char dir[PATH_LEN], path[PATH_LEN], stamp[32];
    snprintf(dir, sizeof dir, "%s/Playlists", root);
    pf_mkdir(dir);
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H.%M", &tm);
    snprintf(path, sizeof path, "%s/List %s.m3u8", dir, stamp);
    FILE *f = fopen(path, "w");
    if (!f) { toast("Could not save the playlist"); return; }
    fprintf(f, "#EXTM3U\n");
    size_t rl = strlen(root);
    for (int i = 0; i < n; i++) {
        const char *s = mu_lib.files[ids[i]];
        if (!strncmp(s, root, rl) && s[rl] == '/') fprintf(f, "../%s\n", s + rl + 1);
        else fprintf(f, "%s\n", s);
    }
    fclose(f);
    mu_pls_scan();
    char m[PATH_LEN + 64];
    snprintf(m, sizeof m, "%s Playlists/List %s", tr("Saved as"), stamp);
    toast(m);
}

/* A or X on a library line */
static void md_choose(int shuffle, int from_start) {
    if (md_sel < 0 || md_sel >= md_nents) return;
    MdEnt *e = &md_ents[md_sel];
    if (e->kind == ME_DIR && !shuffle) {
        snprintf(md_dir, sizeof md_dir, "%s", e->path);
        md_list();
        return;
    }
    if (md_videos) {
        if (e->kind == ME_FILE) vd_play(e->idx, !from_start);
        return;
    }
    if (e->kind == ME_SAVE) { mu_quick_save(); return; }
    if (e->kind == ME_CLEAR) {
        unlink(mu_quick_file());
        toast("The quick list is empty");
        md_list();
        return;
    }
    if (e->kind == ME_SHUFFLE || e->kind == ME_ALL) {
        int sh = e->kind == ME_SHUFFLE || shuffle;
        mu_set_shuffle(sh);
        mu_play_folder(e->path, -1, sh);
    }
    else if (e->kind == ME_DIR) { mu_set_shuffle(1); mu_play_folder(e->path, -1, 1); }
    else {
        if (shuffle) mu_set_shuffle(1);
        /* the song's folder from this song (the top: every song there is) */
        mu_play_folder(md_dir, e->idx, mu_shuffle());
    }
    mu_view = 0;
}

/* letters in a list, like the click wheel's fast scroll: an entry's first
   letter ('#' digits and the rest, '~' the shortcuts at the top); L/R go to
   the previous/next letter, and so does holding UP/DOWN for 2 s (main.c) */
static char md_letter(int i) {
    if (md_ents[i].kind == ME_SHUFFLE || md_ents[i].kind == ME_ALL) return '~';
    for (const char *p = md_ents[i].name; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (isalpha(c)) return (char)toupper(c);
        if (isdigit(c)) return '#';
    }
    return '#';
}
static int md_in_list(void) {
    return md_videos ? vd_cur < 0 : (mu_view == 1 || song_cur < 0);
}
static int md_letter_step(enum Action a) {
    if (!md_in_list() || md_nents < 2) return 0;
    int fwd = a == A_DOWN || a == A_PGDN, s = md_sel;
    char cur = md_letter(s);
    if (fwd) {
        while (s < md_nents - 1 && md_letter(s) == cur) s++;
        if (md_letter(s) == cur) return 0;              /* already the last letter */
    } else {
        if (s > 0 && md_letter(s - 1) == cur) { while (s > 0 && md_letter(s - 1) == cur) s--; }
        else if (s > 0) { s--; char p = md_letter(s); while (s > 0 && md_letter(s - 1) == p) s--; }
        else return 0;
    }
    md_sel = s;
    if (md_letter(s) != '~') { letter_shown = md_letter(s); letter_until = SDL_GetTicks() + 700; }
    return 1;
}

static void md_list_input(enum Action a) {
    if (mu_in_covers() && md_nents) {        /* the grid: LEFT/RIGHT one, UP/DOWN a row */
        if (a == A_LEFT && md_sel > 0) md_sel--;
        if (a == A_RIGHT && md_sel < md_nents - 1) md_sel++;
        if (a == A_UP) md_sel = md_sel >= MU_GRID_COLS ? md_sel - MU_GRID_COLS : md_sel;
        if (a == A_DOWN) md_sel = md_sel + MU_GRID_COLS < md_nents ? md_sel + MU_GRID_COLS : (md_sel / MU_GRID_COLS < (md_nents - 1) / MU_GRID_COLS ? md_nents - 1 : md_sel);
        if (a == A_UP || a == A_DOWN || a == A_LEFT || a == A_RIGHT) return;
        if (a == A_OK) mu_from_covers = 1;
    }
    if (a == A_UP && md_nents) md_sel = (md_sel + md_nents - 1) % md_nents;
    if (a == A_DOWN && md_nents) md_sel = (md_sel + 1) % md_nents;
    if ((a == A_PGUP || a == A_PGDN) && md_nents && !md_letter_step(a))
        md_sel = a == A_PGUP ? 0 : md_nents - 1;          /* no letter further: the end */
    if (a == A_BACK && !md_videos && md_dir[0]) {
        /* music: a list by tag goes back a name (an album, two: artist and
           album); a top folder of a card goes back to Folders, Internet radio
           to the top */
        snprintf(md_back_to, sizeof md_back_to, "%s", md_dir);
        int root = 0;
        for (int r = 0; r < mu_lib.nroots; r++) if (!strcmp(md_dir, mu_lib.roots[r])) root = 1;
        if (md_dir[0] == MD_V) {
            char *sl = strrchr(md_dir, MD_SEP);
            if (!sl) md_dir[0] = 0;
            else {
                *sl = 0;
                if (md_dir[1] == 'L' && (sl = strrchr(md_dir, MD_SEP))) *sl = 0;
                if (md_dir[1] == 'L' && mu_from_covers) md_dir[1] = 'V';   /* back to Album covers */
            }
            if (!md_dir[0] || md_dir[1] != 'L') mu_from_covers = 0;
        } else if (root) md_dir[0] = 0;
        else {
            char *sl = strrchr(md_dir, '/');
            if (sl) *sl = 0;
            for (int r = 0; r < mu_lib.nroots; r++)
                if (!strcmp(md_dir, mu_lib.roots[r])) snprintf(md_dir, sizeof md_dir, "%s", strcmp(md_dir, mu_radio_root()) ? (char[]){MD_V, 'F', 0} : "");
        }
        md_list();
        return;
    }
    if (a == A_BACK) {
        if (md_dir[0]) {
            /* up a folder; the top of each music folder is the top */
            snprintf(md_back_to, sizeof md_back_to, "%s", md_dir);
            char *sl = strrchr(md_dir, '/');
            if (sl) *sl = 0;
            for (int r = 0; r < md_lib()->nroots; r++) if (!strcmp(md_dir, md_lib()->roots[r])) md_dir[0] = 0;
            if (!sl) md_dir[0] = 0;
            md_list();
        } else G.screen = md_ret;
        return;
    }
    if (a == A_OK) md_choose(0, 0);
    if (a == A_X) md_choose(1, 0);
    if (a == A_Y && md_videos) md_choose(0, 1);
    if (a == A_Y && !md_videos && md_dir[0]) mu_quick_y();
}

static void music_input(enum Action a) {
    if (md_videos) {
        if (vd_cur < 0) { md_list_input(a); return; }
        vd_osd();
        if (vd_chap_open) {
            if (a == A_UP) vd_chap_sel = (vd_chap_sel + vd_nchap - 1) % vd_nchap;
            if (a == A_DOWN) vd_chap_sel = (vd_chap_sel + 1) % vd_nchap;
            if (a == A_OK) { vd_chap_open = 0; vd_chap_go(vd_chap_sel); }
            if (a == A_BACK || a == A_MENU) vd_chap_open = 0;
            return;
        }
        if (a == A_MENU) {
            if (!vd_nchap) { toast("This video has no chapters"); return; }
            vd_chap_sel = vd_chap_at(vd_elapsed());
            if (vd_chap_sel < 0) vd_chap_sel = 0;
            vd_chap_open = 1;
            return;
        }
        if (a == A_CANCEL && vd_nchap) {
            int nx = vd_chap_at(vd_elapsed()) + 1;
            if (nx < vd_nchap) vd_chap_go(nx);
            else toast("This is the last chapter");
            return;
        }
        if (a == A_BACK) { vd_close(); return; }
        if (a == A_OK || a == A_X) vd_toggle_pause();
        if (a == A_LEFT) vd_seek(-10);
        if (a == A_RIGHT) vd_seek(10);
        if (a == A_DOWN) vd_seek(-60);
        if (a == A_UP) vd_seek(60);
        if (a == A_Y) { vd_resume_set(vd_lib.files[vd_cur], 0); vd_spawn(0); }
        if (a == A_PGUP || a == A_PGDN) {
            int first, n = md_range(&vd_lib, md_dir, &first), nx = vd_cur + (a == A_PGDN ? 1 : -1);
            if (nx >= first && nx < first + n) { vd_close(); vd_play(nx, 1); }
        }
        return;
    }
    if (mu_view == 1 || song_cur < 0) {
        if (a == A_CANCEL && song_cur >= 0) { mu_view = 0; return; }
        md_list_input(a);
        return;
    }
    /* Now playing */
    if (mu_opts) { mu_opts_input(a); return; }
    if (a == A_MENU) { mu_opts = 1; mu_opt_sel = 0; mu_btc_read(); return; }
    if (a == A_BACK) { G.screen = md_ret; return; }
    if (a == A_CANCEL) { mu_view = 1; return; }
    if (a == A_OK) mu_toggle_pause();
    if (a == A_PGUP) mu_step(-1, 0);
    if (a == A_PGDN) mu_step(1, 0);
    if (a == A_LEFT) mu_seek(-10);
    if (a == A_RIGHT) mu_seek(10);
    if (a == A_X) { mu_set_shuffle(!mu_shuffle()); toast(mu_shuffle() ? "Shuffle on" : "Shuffle off"); }   /* (albums: START) */
    if (a == A_Y) {
        int r = (mu_repeat() + 1) % 3;
        pref_set_int("ember/music_repeat", r);
        static const char *what[3] = {"Repeat all", "Repeat this song", "Repeat off"};
        toast(what[r]);
    }
    if (a == A_UP || a == A_DOWN) { mu_view = 1; }
}

/* a button with the screen off for the music: the screen comes back, and
   that press does nothing else */
static int music_wake(void) {
    if (!mu_screen_off) return 0;
    if (mu_screen_off == 2) return 1;       /* held: only the power button */
    mu_backlight(0);
    return 1;
}

static void power_action(int which);
/* the power button while music plays (ember-hwd's SIGUSR2): the screen off
   and the buttons held, or on again; if the music stopped just then, sleep
   as the button would have */
static void music_power_poll(void) {
    mu_seek_poll();
    if (!mu_power_req) return;
    mu_power_req = 0;
    if (mu_screen_off) { mu_backlight(0); G.last_input = SDL_GetTicks(); return; }
    if (music_playing() && !mu_in_game) { mu_backlight(2); return; }
    power_action(1);
}

#ifndef EMBER_DESKTOP
/* instead of sleeping while music plays: the screen off (1 = done so) */
static int music_idle(void) {
    if (G.screen == SCR_MUSIC && md_videos && vd_cur >= 0 && !vd_paused) return 1;   /* watching: stay awake */
    if (!music_playing()) { if (mu_screen_off) mu_backlight(0); return 0; }
    if (!mu_screen_off) mu_backlight(1);
    return 1;
}
#endif

/* a line about the music on the home screen and the in-game menu */
static int song_on(void) { return song_cur >= 0 && mu_alive(); }
static void music_now_line(int y) {
    if (!song_on()) return;
    char now[600];
    snprintf(now, sizeof now, "%s %s%s%s", tr(song_paused ? "Paused:" : "Playing:"), mu_title, mu_artist[0] ? "  -  " : "", mu_artist);
    draw_text(G.f_small, now, SCREEN_W / 2, y, C_DIM, 1, SCREEN_W - 60);
}

/* the in-game menu (M): X pauses the music, L/R change the song */
static int music_qm_input(enum Action a) {
    if (!song_on()) return 0;
    if (a == A_X) { mu_toggle_pause(); return 1; }
    if (a == A_PGUP) { mu_step(-1, 0); return 1; }
    if (a == A_PGDN) { mu_step(1, 0); return 1; }
    return 0;
}
static void music_qm_draw(void) {
    if (!song_on()) return;
    char now[600];
    snprintf(now, sizeof now, "%s %s     %s", tr(song_paused ? "Paused:" : "Playing:"), mu_title, tr("X  pause/play   L/R  song"));
    draw_text(G.f_small, now, SCREEN_W / 2, SCREEN_H - 34 - 24, C_DIM, 1, SCREEN_W - 40);
}

/* the Music tile's second line */
static void music_tile_sub(char *sub, size_t n) {
    if (song_on()) snprintf(sub, n, "%s%s", song_paused ? "|| " : "> ", mu_title);
    else snprintf(sub, n, "%s", tr("your songs, while you play"));
}
