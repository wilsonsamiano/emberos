/*
 * cuefix.h: disc images whose .cue names a .bin that is not there.
 *
 * Games renamed after they were dumped ("Final Fantasy VII (USA) (Disc 1).bin"
 * became "Final Fantasy VII (Disc 1).bin") keep the old names inside their
 * .cue. Some emulators guess the right file and play anyway, but
 * RetroAchievements (rcheevos' rc_hash) opens exactly the file the .cue names,
 * so the game is never identified ("hash generation failed").
 *
 * cue_fix(path) is called before a game starts and before its Achievements
 * page asks RetroAchievements. For a .cue, or each .cue an .m3u lists, every
 * FILE line whose file is missing gets the one file in the same folder that
 * matches it once region and revision tags are left out (Disc and Track
 * numbers count); for a .cue with a single FILE, else "<cue's name>.bin" as
 * the emulators guess. The .cue is changed only when every missing file is
 * found; the first time, the original is kept beside it as ".<name>.orig".
 */
#ifndef EMBER_CUEFIX_H
#define EMBER_CUEFIX_H

/* a file name without the tags that renaming drops: "(USA)", "(Rev 1)",
   "(En,Fr,De)", "[!]"; "(Disc 2)" and "(Track 03)" stay (as "(disc 2)",
   "(track 3)"); lower case, single spaces */
static void cf_key(const char *name, char *out, size_t n) {
    size_t o = 0;
    const char *s = name;
    while (*s && o + 1 < n) {
        if (*s == '(' || *s == '[') {
            char close = *s == '(' ? ')' : ']';
            const char *e = strchr(s, close);
            if (!e) e = s + strlen(s) - 1;
            int keep = 0;
            const char *in = s + 1;
            const char *num = NULL;
            if (*s == '(' && !strncasecmp(in, "disc ", 5)) num = in + 5;
            else if (*s == '(' && !strncasecmp(in, "track ", 6)) num = in + 6;
            if (num) {
                const char *d = num;
                while (d < e && isdigit((unsigned char)*d)) d++;
                keep = d > num && d == e;
            }
            if (keep) {
                const char *w = !strncasecmp(in, "disc ", 5) ? "(disc " : "(track ";
                while (*num == '0' && num + 1 < e) num++;
                for (; *w && o + 1 < n; w++) out[o++] = *w;
                for (; num < e && o + 1 < n; num++) out[o++] = *num;
                if (o + 1 < n) out[o++] = ')';
            }
            s = *e ? e + 1 : e;
            continue;
        }
        char c = (char)tolower((unsigned char)*s++);
        if (c == ' ' && (o == 0 || out[o - 1] == ' ')) continue;
        out[o++] = c;
    }
    out[o] = 0;
    /* no space left before the extension or at the end */
    char *dot = strrchr(out, '.');
    if (dot) {
        char *p = dot;
        while (p > out && p[-1] == ' ') p--;
        if (p != dot) memmove(p, dot, strlen(dot) + 1);
    }
    o = strlen(out);
    while (o && out[o - 1] == ' ') out[--o] = 0;
}

/* the one file in dir that matches missing (see cf_key); 0 when none or several */
static int cf_find(const char *dir, const char *missing, char *out, size_t n) {
    char want[512], key[512];
    cf_key(missing, want, sizeof want);
    const char *ext = strrchr(missing, '.');
    DIR *d = opendir(dir);
    if (!d) return 0;
    int found = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        const char *x = strrchr(e->d_name, '.');
        if (!ext || !x || strcasecmp(x, ext)) continue;
        cf_key(e->d_name, key, sizeof key);
        if (strcmp(key, want)) continue;
        if (found++) break;
        snprintf(out, n, "%s", e->d_name);
    }
    closedir(d);
    return found == 1;
}

static void cf_fix_cue(const char *cue) {
    FILE *f = fopen(cue, "rb");
    if (!f) return;
    static char buf[65536];
    size_t len = fread(buf, 1, sizeof buf - 1, f);
    int whole = feof(f);
    fclose(f);
    if (!whole) return;                                 /* not a cue sheet this size */
    buf[len] = 0;

    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s", cue);
    char *slash = strrchr(dir, '/');
    if (!slash) return;
    *slash = 0;
    const char *cuename = cue + (slash - dir) + 1;

    int nfile = 0;
    for (char *p = buf; *p; ) {                        /* FILE lines */
        while (*p == ' ' || *p == '\t') p++;
        if (!strncmp(p, "FILE ", 5)) nfile++;
        p += strcspn(p, "\n");
        if (*p) p++;
    }

    static char outb[65536 + 8192];
    size_t o = 0;
    int changed = 0;
    char *line = buf;
    while (*line) {
        char *eol = line + strcspn(line, "\n");
        char *next = *eol ? eol + 1 : eol;
        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        char *q1, *q2;
        if (!strncmp(s, "FILE ", 5) && (q1 = strchr(s, '"')) && q1 < eol &&
            (q2 = strchr(q1 + 1, '"')) && q2 < eol && q2 - q1 - 1 < 512) {
            char name[512], path[PATH_LEN * 2], fix[512];
            snprintf(name, sizeof name, "%.*s", (int)(q2 - q1 - 1), q1 + 1);
            snprintf(path, sizeof path, "%s/%s", dir, name);
            if (!strchr(name, '/') && !file_exists(path)) {
                int ok = cf_find(dir, name, fix, sizeof fix);
                if (!ok && nfile == 1) {
                    /* the emulators' guess: the .cue's own name */
                    const char *ext = strrchr(name, '.');
                    const char *cdot = strrchr(cuename, '.');
                    if (ext && cdot) {
                        snprintf(fix, sizeof fix, "%.*s%s", (int)(cdot - cuename), cuename, ext);
                        snprintf(path, sizeof path, "%s/%s", dir, fix);
                        ok = file_exists(path);
                    }
                }
                if (!ok) {
                    fprintf(stderr, "ember: %s names %s, which is not there\n", cue, name);
                    return;                             /* only a sheet that works is written */
                }
                size_t a = (size_t)(q1 + 1 - line), fl = strlen(fix), b = (size_t)(next - q2);
                if (o + a + fl + b >= sizeof outb) return;
                memcpy(outb + o, line, a); o += a;
                memcpy(outb + o, fix, fl); o += fl;
                memcpy(outb + o, q2, b); o += b;
                changed = 1;
                line = next;
                continue;
            }
        }
        size_t l = (size_t)(next - line);
        if (o + l >= sizeof outb) return;
        memcpy(outb + o, line, l);
        o += l;
        line = next;
    }
    if (!changed) return;

    char orig[PATH_LEN * 2], tmp[PATH_LEN * 2];
    snprintf(orig, sizeof orig, "%s/.%s.orig", dir, cuename);
    if (!file_exists(orig) && (f = fopen(orig, "wb"))) { fwrite(buf, 1, len, f); fclose(f); }
    snprintf(tmp, sizeof tmp, "%s/.%s.tmp", dir, cuename);
    if (!(f = fopen(tmp, "wb"))) return;
    int bad = fwrite(outb, 1, o, f) != o;
    bad |= fclose(f) != 0;
    if (bad || rename(tmp, cue) != 0) { remove(tmp); return; }
    fprintf(stderr, "ember: fixed the file names in %s (the original is .%s.orig)\n", cue, cuename);
}

static void cue_fix(const char *rom) {
    const char *ext = strrchr(rom, '.');
    if (!ext) return;
    if (!strcasecmp(ext, ".cue")) { cf_fix_cue(rom); return; }
    if (strcasecmp(ext, ".m3u")) return;
    FILE *f = fopen(rom, "r");
    if (!f) return;
    char dir[PATH_LEN], line[PATH_LEN], disc[PATH_LEN * 2];
    snprintf(dir, sizeof dir, "%s", rom);
    char *slash = strrchr(dir, '/');
    if (slash) *slash = 0; else snprintf(dir, sizeof dir, ".");
    for (int i = 0; i < 16 && fgets(line, sizeof line, f); ) {
        line[strcspn(line, "\r\n")] = 0;
        char *s = line;
        while (*s == ' ' || *s == '\t') s++;
        if (!*s || *s == '#') continue;
        i++;
        const char *x = strrchr(s, '.');
        if (!x || strcasecmp(x, ".cue")) continue;
        if (*s == '/') snprintf(disc, sizeof disc, "%s", s);
        else snprintf(disc, sizeof disc, "%s/%s", dir, s);
        cf_fix_cue(disc);
    }
    fclose(f);
}

#endif
