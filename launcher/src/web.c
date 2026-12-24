/*
 * ember-web - the EmberOS companion web app server (Settings > File transfer).
 *
 * A small HTTP server on port 80. It serves the companion app (static files
 * from the web root) and a JSON API the app uses:
 *
 *   GET  /api/info                     systems, folders, storage
 *   POST /api/remote?k=up|t=text       a button or text for the launcher (Remote page)
 *   GET  /api/status                   device health (ember-status)
 *   GET  /api/battery-history          time,percent,plugged,charging lines (ember-status history)
 *   GET  /api/settings                 settings (ember-settings get)
 *   POST /api/settings?key=&value=     change one setting
 *   GET  /api/files?st=&dir=           files in a folder
 *   POST /api/bios/free                free BIOS files into bios/ (ember-biosfree)
 *   GET  /api/download?st=&dir=&name=  one file
 *   PUT  /api/upload?st=&dir=&name=    raw file body (no multipart parsing);
 *                                      name may hold folders: Artist/Album/01.mp3
 *   POST /api/delete?st=&dir=&name=
 *   GET  /api/update                   update state (ember-update status)
 *   POST /api/update/check             look for a newer release online
 *   POST /api/update/fetch             download it (then it is verified)
 *   PUT  /api/update?name=             update files from a PC (`make push` or the app)
 *   POST /api/update-done              all files sent: verify them
 *   GET  /api/boxart, POST /api/boxart box art download status / start
 *   GET  /api/version, GET /diag       version line, troubleshooting report
 *   GET  /diag/share                   the same for sharing: logs, no names or addresses
 *
 * Installing an update always needs a button press on the device itself.
 * Helper programs are run with fork/exec (never a shell), so names and values
 * from the network are passed as plain arguments.
 *
 * Usage: ember-web [-p port] [-s systems.cfg] [-w webroot] [-u update_dir] name=/path...
 *        e.g. ember-web internal=/roms sd2=/sd2
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#define MAXST 4
static struct { char name[32], path[512]; } st[MAXST];
static int nst;
static const char *systems_cfg = "/etc/ember/systems.cfg";
static const char *update_dir = "/roms/.ember/update";
static const char *webroot = "/usr/share/ember/web";
#define UPDATE_DONE "/tmp/ember-update.received"
#define UPLOAD_BEAT "/tmp/ember-upload"         /* touched while a file comes in: the launcher stays awake */

/* folders that are not systems: on the main card, except the players' own
   (Ember reads music/ and videos/ at the top of the second card too) */
static const char *SPECIAL[] = {"bios", "saves", "states", "screenshots", "themes", "music", "videos", "photos", "calendar"};
#define NSPECIAL 9
static int on_any_card(const char *dir) { return !strcmp(dir, "music") || !strcmp(dir, "videos"); }

/* ---------- HTTP helpers ---------- */
static void sendall(int fd, const void *buf, size_t n) {
    const char *p = buf;
    while (n) {
        ssize_t w = write(fd, p, n);
        if (w <= 0) { if (w < 0 && errno == EINTR) continue; return; }
        p += w; n -= (size_t)w;
    }
}

static const char *status_msg(int code) {
    switch (code) {
    case 200: return "OK";
    case 400: return "Bad Request";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 409: return "Conflict";
    case 507: return "Insufficient Storage";
    default: return "Error";
    }
}

static void reply_hdr(int fd, int code, const char *type, long long len, const char *extra) {
    char h[768];
    int n = snprintf(h, sizeof h, "HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %lld\r\n"
                     "Cache-Control: no-store\r\nConnection: close\r\n%s\r\n",
                     code, status_msg(code), type, len, extra ? extra : "");
    sendall(fd, h, (size_t)n);
}

static void reply(int fd, int code, const char *type, const char *body, size_t len) {
    reply_hdr(fd, code, type, (long long)len, NULL);
    sendall(fd, body, len);
}

static void reply_text(int fd, int code, const char *s) { reply(fd, code, "text/plain; charset=utf-8", s, strlen(s)); }

static int hexv(int c) { return isdigit(c) ? c - '0' : (tolower(c) - 'a' + 10); }

static void urldecode(char *s) {
    char *o = s;
    for (; *s; s++) {
        if (*s == '%' && isxdigit((unsigned char)s[1]) && isxdigit((unsigned char)s[2])) {
            *o++ = (char)(hexv(s[1]) * 16 + hexv(s[2]));
            s += 2;
        } else if (*s == '+') *o++ = ' ';
        else *o++ = *s;
    }
    *o = 0;
}

static void qparam(const char *query, const char *key, char *out, size_t n) {
    out[0] = 0;
    size_t kl = strlen(key);
    for (const char *p = query; p && *p;) {
        const char *amp = strchr(p, '&');
        size_t len = amp ? (size_t)(amp - p) : strlen(p);
        if (len > kl && !strncmp(p, key, kl) && p[kl] == '=') {
            size_t vl = len - kl - 1;
            if (vl >= n) vl = n - 1;
            memcpy(out, p + kl + 1, vl);
            out[vl] = 0;
            urldecode(out);
            return;
        }
        p = amp ? amp + 1 : NULL;
    }
}

/* a single path component: no slashes, no leading dot, printable */
static int safe_name(const char *s) {
    if (!*s || *s == '.' || strlen(s) > 250) return 0;
    for (; *s; s++) if (*s == '/' || *s == '\\' || (unsigned char)*s < 32) return 0;
    return 1;
}

/* folders a file may sit in below a system or special folder
   (music/Artist/Album/01.mp3, psx/My games/FF7/disc1.cue, saves/<core>/x.srm,
   a port's own data folders) */
#define MAXDEPTH 8

/* split "a/b/c" in place into safe parts; -1 for "..", "", "a//b", too deep */
static int split_rel(char *name, char **parts, int max) {
    int n = 0;
    for (char *p = name;;) {
        char *s = strchr(p, '/');
        if (s) *s = 0;
        if (n >= max || !safe_name(p)) return -1;
        parts[n++] = p;
        if (!s) return n;
        p = s + 1;
    }
}

/* dir/parts[0]/.../parts[n-1] into out. The parts come from split_rel, so
   the path cannot leave dir; every folder on the way must be a folder (not a
   file of that name), and create=1 makes missing ones. */
static int join_rel(const char *dir, char **parts, int n, int create, char *out, size_t outn) {
    size_t l = (size_t)snprintf(out, outn, "%s", dir);
    for (int i = 0; i < n; i++) {
        l += (size_t)snprintf(out + l, l < outn ? outn - l : 0, "/%s", parts[i]);
        if (l >= outn) return -1;
        if (i == n - 1) break;
        if (create && mkdir(out, 0755) != 0 && errno != EEXIST) return -1;
        struct stat s;
        if (stat(out, &s) != 0) return create ? -1 : 0;   /* not there: open() fails later */
        if (!S_ISDIR(s.st_mode)) return -1;
    }
    return 0;
}

static const char *storage(const char *name) {
    for (int i = 0; i < nst; i++) if (!strcmp(st[i].name, name)) return st[i].path;
    return NULL;
}

/* is path a mounted card (not just an empty mount point)? */
static int mounted(const char *path, int first) {
    struct stat a, b;
    char parent[600];
    if (first) return stat(path, &a) == 0;
    snprintf(parent, sizeof parent, "%s/..", path);
    return stat(path, &a) == 0 && stat(parent, &b) == 0 && a.st_dev != b.st_dev;
}

static void json_str(FILE *f, const char *s) {
    fputc('"', f);
    for (; *s; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') fprintf(f, "\\%c", c);
        else if (c < 32) fprintf(f, "\\u%04x", c);
        else fputc(c, f);
    }
    fputc('"', f);
}

static void touch(const char *path) {
    FILE *f = fopen(path, "w");
    if (f) { fprintf(f, "%ld\n", (long)time(NULL)); fclose(f); }
}

/* ---------- running helpers ---------- */
/* run argv, collect stdout (up to 1 MB); returns exit status or -1 */
static int run_capture(char *const argv[], char **out, size_t *outlen) {
    int p[2];
    *out = NULL;
    *outlen = 0;
    if (pipe(p) != 0) return -1;
    pid_t pid = fork();
    if (pid == 0) {
        dup2(p[1], 1);
        close(p[0]);
        close(p[1]);
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 0); dup2(nul, 2); }
        execvp(argv[0], argv);
        _exit(127);
    }
    close(p[1]);
    size_t cap = 0;
    char tmp[4096];
    ssize_t r;
    while ((r = read(p[0], tmp, sizeof tmp)) > 0) {
        if (*outlen + (size_t)r > (1 << 20)) continue;
        if (*outlen + (size_t)r + 1 > cap) {
            cap = (*outlen + (size_t)r + 1) * 2;
            char *nb = realloc(*out, cap);
            if (!nb) break;
            *out = nb;
        }
        memcpy(*out + *outlen, tmp, (size_t)r);
        *outlen += (size_t)r;
    }
    close(p[0]);
    if (*out) (*out)[*outlen] = 0;
    int stv = 0;
    if (pid < 0 || waitpid(pid, &stv, 0) < 0) return -1;
    return WIFEXITED(stv) ? WEXITSTATUS(stv) : -1;
}

/* start argv detached (it keeps running after this connection ends) */
static void run_background(char *const argv[]) {
    pid_t pid = fork();
    if (pid == 0) {
        setsid();
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 0); dup2(nul, 1); dup2(nul, 2); }
        if (fork() == 0) { execvp(argv[0], argv); _exit(127); }
        _exit(0);
    }
    if (pid > 0) waitpid(pid, NULL, 0);
}

static void reply_cmd(int fd, char *const argv[], const char *type) {
    char *out;
    size_t len;
    int rc = run_capture(argv, &out, &len);
    if (rc != 0 && !len) reply_text(fd, 500, "helper failed");
    else reply(fd, rc == 0 ? 200 : 500, type, out ? out : "", len);
    free(out);
}

/* ---------- systems and folders ---------- */
typedef struct { char id[32], names[96], name[64], exts[128]; } Sys;

static int load_systems(Sys *out, int max) {
    FILE *c = fopen(systems_cfg, "r");
    if (!c) return 0;
    char line[512];
    int n = 0;
    while (n < max && fgets(line, sizeof line, c)) {
        if (line[0] == '#' || !strchr(line, '|')) continue;
        char *parts[3] = {0}, *save = NULL;
        int np = 0;
        for (char *t = strtok_r(line, "|", &save); t && np < 3; t = strtok_r(NULL, "|", &save)) {
            while (isspace((unsigned char)*t)) t++;
            char *e = t + strlen(t);
            while (e > t && isspace((unsigned char)e[-1])) *--e = 0;
            parts[np++] = t;
        }
        if (np < 3 || !*parts[0]) continue;
        snprintf(out[n].names, sizeof out[n].names, " %s ", parts[0]);
        snprintf(out[n].id, sizeof out[n].id, "%.*s", (int)strcspn(parts[0], " \t"), parts[0]);
        snprintf(out[n].name, sizeof out[n].name, "%s", parts[1]);
        snprintf(out[n].exts, sizeof out[n].exts, "%s", parts[2]);
        n++;
    }
    fclose(c);
    return n;
}

/* the folder for (storage, dir): a system under any of its names and letter
   cases, also inside roms/ (Knulli/Batocera cards); or bios/saves/... on the
   main card, music and videos on any. create=1 makes it when missing. */
static int resolve_dir(const char *stname, const char *dir, int create, char *out, size_t n) {
    const char *root = storage(stname);
    if (!root || !safe_name(dir)) return -1;
    int special = 0;
    for (int i = 0; i < NSPECIAL; i++) if (!strcmp(dir, SPECIAL[i])) special = 1;
    if (special) {
        if (strcmp(stname, st[0].name) && !on_any_card(dir)) return -1;
        snprintf(out, n, "%s/%s", root, dir);
        return create && mkdir(out, 0755) != 0 && errno != EEXIST ? -1 : 0;
    }
    Sys sys[64];
    int ns = load_systems(sys, 64), si = -1;
    for (int i = 0; i < ns; i++) if (!strcmp(sys[i].id, dir)) si = i;
    if (si < 0) return -1;

    char bases[2][600];
    int nb = 0;
    snprintf(bases[nb++], sizeof bases[0], "%s", root);
    DIR *d = opendir(root);
    struct dirent *e;
    if (d) {
        while ((e = readdir(d)))
            if (!strcasecmp(e->d_name, "roms")) { snprintf(bases[nb++], sizeof bases[0], "%s/%s", root, e->d_name); break; }
        closedir(d);
    }
    for (int b = nb - 1; b >= 0; b--) {
        if (!(d = opendir(bases[b]))) continue;
        while ((e = readdir(d))) {
            char key[80];
            snprintf(key, sizeof key, " %s ", e->d_name);
            for (char *k = key; *k; k++) *k = (char)tolower((unsigned char)*k);
            if (e->d_name[0] != '.' && strstr(sys[si].names, key)) {
                snprintf(out, n, "%s/%s", bases[b], e->d_name);
                closedir(d);
                return 0;
            }
        }
        closedir(d);
    }
    /* new folder: next to the others (roms/ if the card has one) */
    snprintf(out, n, "%s/%s", bases[nb - 1], sys[si].id);
    if (!create) return 0;
    return mkdir(out, 0755) == 0 || errno == EEXIST ? 0 : -1;
}

/* ---------- API ---------- */
static void api_info(int fd) {
    char *buf = NULL;
    size_t len = 0;
    FILE *f = open_memstream(&buf, &len);
    char ver[128] = "unknown";
    FILE *vf = fopen("/etc/emberos-version", "r");
    if (vf) { if (fgets(ver, sizeof ver, vf)) ver[strcspn(ver, "\n")] = 0; fclose(vf); }
    fprintf(f, "{\"version\":");
    json_str(f, ver);
    fprintf(f, ",\"storage\":[");
    int first = 1;
    for (int i = 0; i < nst; i++) {
        struct statvfs v;
        if (!mounted(st[i].path, i == 0) || statvfs(st[i].path, &v) != 0) continue;
        fprintf(f, "%s{\"id\":", first ? "" : ",");
        json_str(f, st[i].name);
        fprintf(f, ",\"free\":%llu,\"total\":%llu}", (unsigned long long)v.f_bavail * v.f_frsize,
                (unsigned long long)v.f_blocks * v.f_frsize);
        first = 0;
    }
    fprintf(f, "],\"systems\":[");
    Sys sys[64];
    int ns = load_systems(sys, 64);
    for (int i = 0; i < ns; i++) {
        fprintf(f, "%s{\"id\":", i ? "," : "");
        json_str(f, sys[i].id);
        fprintf(f, ",\"name\":");
        json_str(f, sys[i].name);
        fprintf(f, ",\"exts\":");
        json_str(f, sys[i].exts);
        fprintf(f, "}");
    }
    fprintf(f, "],\"folders\":[{\"id\":\"bios\",\"name\":\"BIOS files\"},{\"id\":\"saves\",\"name\":\"Game saves\"},"
               "{\"id\":\"states\",\"name\":\"Save states\"},{\"id\":\"screenshots\",\"name\":\"Screenshots\"},"
               "{\"id\":\"themes\",\"name\":\"Themes\"},{\"id\":\"music\",\"name\":\"Music\"},{\"id\":\"videos\",\"name\":\"Videos\"},"
               "{\"id\":\"photos\",\"name\":\"Photos\"},{\"id\":\"calendar\",\"name\":\"Calendar\"}]}");
    fclose(f);
    reply(fd, 200, "application/json", buf, len);
    free(buf);
}

/* files in a folder and its folders (saves per core, music per album) */
static void list_into(FILE *f, const char *dir, const char *prefix, int depth, int *first) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.' || !strcmp(e->d_name, "images") || !strcmp(e->d_name, "videos") ||
            !strcmp(e->d_name, "manuals"))
            continue;
        char p[2600];
        struct stat s;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        if (stat(p, &s) != 0) continue;
        if (S_ISDIR(s.st_mode)) {
            if (depth < MAXDEPTH) {
                char pre[1100];
                if ((size_t)snprintf(pre, sizeof pre, "%s%s/", prefix, e->d_name) < sizeof pre)
                    list_into(f, p, pre, depth + 1, first);
            }
            continue;
        }
        if (!S_ISREG(s.st_mode) || !strcmp(e->d_name, "gamelist.xml")) continue;
        fprintf(f, "%s{\"name\":", *first ? "" : ",");
        char full[1400];
        snprintf(full, sizeof full, "%s%s", prefix, e->d_name);
        json_str(f, full);
        fprintf(f, ",\"size\":%llu,\"mtime\":%lld}", (unsigned long long)s.st_size, (long long)s.st_mtime);
        *first = 0;
    }
    closedir(d);
}

static void api_files(int fd, const char *q) {
    char sn[32], dn[64], dir[1024];
    qparam(q, "st", sn, sizeof sn);
    qparam(q, "dir", dn, sizeof dn);
    if (resolve_dir(sn, dn, 0, dir, sizeof dir) != 0) { reply_text(fd, 400, "bad folder"); return; }
    char *buf = NULL;
    size_t len = 0;
    FILE *f = open_memstream(&buf, &len);
    int first = 1;
    fprintf(f, "[");
    list_into(f, dir, "", 0, &first);
    fprintf(f, "]");
    fclose(f);
    reply(fd, 200, "application/json", buf, len);
    free(buf);
}

/* name may hold folders: "sub/file" (saves/<core>/x.srm, Album/01.mp3).
   *dirlen gets the length of the system/special folder part of path. */
static int resolve_file(const char *q, char *path, size_t n, size_t *dirlen) {
    char sn[32], dn[64], name[1024], dir[1024], *parts[MAXDEPTH + 1];
    qparam(q, "st", sn, sizeof sn);
    qparam(q, "dir", dn, sizeof dn);
    qparam(q, "name", name, sizeof name);
    if (strlen(name) >= sizeof name - 1 || resolve_dir(sn, dn, 0, dir, sizeof dir) != 0) return -1;
    int np = split_rel(name, parts, MAXDEPTH + 1);
    if (np < 1 || join_rel(dir, parts, np, 0, path, n) != 0) return -1;
    if (dirlen) *dirlen = strlen(dir);
    return 0;
}

static void api_download(int fd, const char *q) {
    char path[2200];
    if (resolve_file(q, path, sizeof path, NULL) != 0) { reply_text(fd, 400, "bad request"); return; }
    int in = open(path, O_RDONLY | O_CLOEXEC);
    struct stat s;
    if (in < 0 || fstat(in, &s) != 0 || !S_ISREG(s.st_mode)) { if (in >= 0) close(in); reply_text(fd, 404, "not found"); return; }
    const char *base = strrchr(path, '/') + 1;
    char extra[600], safe[300];
    size_t k = 0;
    for (const char *c = base; *c && k < sizeof safe - 1; c++) safe[k++] = (*c == '"' || *c == '\\') ? '_' : *c;
    safe[k] = 0;
    snprintf(extra, sizeof extra, "Content-Disposition: attachment; filename=\"%s\"\r\n", safe);
    reply_hdr(fd, 200, "application/octet-stream", (long long)s.st_size, extra);
    static char buf[1 << 16];
    ssize_t r;
    while ((r = read(in, buf, sizeof buf)) > 0) sendall(fd, buf, (size_t)r);
    close(in);
}

static void receive_file(int fd, const char *dir, const char *name, long long clen, const char *pre, size_t prelen) {
    char path[2200], tmp[2200];
    struct statvfs v;
    if (statvfs(dir, &v) == 0 && (unsigned long long)v.f_bavail * v.f_frsize < (unsigned long long)clen + (1 << 20)) {
        reply_text(fd, 507, "not enough free space");
        return;
    }
    snprintf(path, sizeof path, "%s/%s", dir, name);
    snprintf(tmp, sizeof tmp, "%s/.upload-%d", dir, getpid());
    int out = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (out < 0) { reply_text(fd, 500, "cannot write"); return; }
    long long got = 0;
    int ok = 1;
    if (prelen) {
        size_t n = (long long)prelen > clen ? (size_t)clen : prelen;
        if (write(out, pre, n) != (ssize_t)n) ok = 0;
        got += (long long)n;
    }
    static char buf[1 << 16];
    time_t beat = 0, now;
    while (ok && got < clen) {
        if ((now = time(NULL)) - beat >= 5 || now < beat) { touch(UPLOAD_BEAT); beat = now; }
        size_t want = clen - got < (long long)sizeof buf ? (size_t)(clen - got) : sizeof buf;
        ssize_t r = read(fd, buf, want);
        if (r <= 0) { if (r < 0 && errno == EINTR) continue; ok = 0; break; }
        if (write(out, buf, (size_t)r) != r) ok = 0;
        got += r;
    }
    if (fsync(out) != 0) ok = 0;
    close(out);
    if (!ok || rename(tmp, path) != 0) { unlink(tmp); reply_text(fd, 500, "upload failed"); return; }
    touch("/tmp/ember-media");
    reply_text(fd, 200, "ok");
}

static void api_upload(int fd, const char *q, long long clen, const char *pre, size_t prelen) {
    char sn[32], dn[64], name[1024], dir[1024], path[2200], *parts[MAXDEPTH + 1];
    qparam(q, "st", sn, sizeof sn);
    qparam(q, "dir", dn, sizeof dn);
    qparam(q, "name", name, sizeof name);
    /* a second card taken out meanwhile: not into its empty mount point */
    if (storage(sn) && !mounted(storage(sn), !strcmp(sn, st[0].name))) { reply_text(fd, 404, "that card isn't in the device"); return; }
    if (clen < 0 || strlen(name) >= sizeof name - 1 || resolve_dir(sn, dn, 1, dir, sizeof dir) != 0) { reply_text(fd, 400, "bad request"); return; }
    /* "Artist/Album/01.mp3": its folders are made when needed (a dropped
       folder, a theme's folder) */
    int np = split_rel(name, parts, MAXDEPTH + 1);
    if (np < 1) { reply_text(fd, 400, "bad name (folders nested too deep, or a name starting with a dot)"); return; }
    if (join_rel(dir, parts, np, 1, path, sizeof path) != 0) { reply_text(fd, 500, "cannot make folder"); return; }
    *strrchr(path, '/') = 0;
    receive_file(fd, path, parts[np - 1], clen, pre, prelen);
    /* a BIOS file dropped loose that its core only finds in a subfolder
       (Dreamcast: bios/dc) is moved there */
    if (!strcmp(dn, "bios") && np == 1) {
        char *argv[] = {"ember-biosfix", dir, NULL}, *out;
        size_t ol;
        run_capture(argv, &out, &ol);
        free(out);
    }
}

/* "Get my BIOS": the free BIOS files Ember ships go into the BIOS folder
   (ember-biosfree), then loose files get their right names (ember-biosfix).
   Replies with ember-biosfree's lines ("msx 12"), empty when all were there. */
static void api_bios_free(int fd) {
    char dir[1024];
    if (!nst || resolve_dir(st[0].name, "bios", 1, dir, sizeof dir) != 0) { reply_text(fd, 500, "no BIOS folder"); return; }
    char *fix[] = {"ember-biosfix", dir, NULL}, *out;
    size_t ol;
    run_capture(fix, &out, &ol);
    free(out);
    char *argv[] = {"ember-biosfree", dir, NULL};
    reply_cmd(fd, argv, "text/plain; charset=utf-8");
}

static void api_delete(int fd, const char *q) {
    char path[2200];
    size_t dirlen;
    if (resolve_file(q, path, sizeof path, &dirlen) != 0) { reply_text(fd, 400, "bad request"); return; }
    struct stat s;
    if (lstat(path, &s) != 0 || S_ISDIR(s.st_mode) || unlink(path) != 0) { reply_text(fd, 404, "not found"); return; }
    /* the last file of a folder (a theme's, an album's): empty folders go too */
    for (char *sl; (sl = strrchr(path, '/')) && (size_t)(sl - path) > dirlen;) {
        *sl = 0;
        if (rmdir(path) != 0) break;
    }
    touch("/tmp/ember-media");
    reply_text(fd, 200, "ok");
}

/* the Remote page: a button or typed text for the launcher (/run/ember-remote,
   a pipe the launcher reads) */
static void api_remote(int fd, const char *q) {
    char k[16], t[200];
    qparam(q, "k", k, sizeof k);
    qparam(q, "t", t, sizeof t);
    char line[240];
    if (k[0]) {
        for (char *c = k; *c; c++) if (!isalnum((unsigned char)*c)) { reply_text(fd, 400, "bad key"); return; }
        snprintf(line, sizeof line, "k %s\n", k);
    } else if (t[0]) {
        for (char *c = t; *c; c++) if ((unsigned char)*c < 32) *c = ' ';
        snprintf(line, sizeof line, "t %s\n", t);
    } else { reply_text(fd, 400, "nothing to send"); return; }
    int p = open("/run/ember-remote", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (p < 0) { reply_text(fd, 503, "the launcher isn't listening (a game may be running)"); return; }
    ssize_t w = write(p, line, strlen(line));
    close(p);
    if (w < 0) { reply_text(fd, 503, "busy"); return; }
    reply_text(fd, 200, "ok");
}

static void api_version(int fd) {
    char v[128] = "unknown";
    FILE *f = fopen("/etc/emberos-version", "r");
    if (f) { if (!fgets(v, sizeof v, f)) snprintf(v, sizeof v, "unknown"); fclose(f); }
    v[strcspn(v, "\n")] = 0;
    char body[160];
    snprintf(body, sizeof body, "EmberOS %s\n", v);
    reply_text(fd, 200, body);
}

static void api_settings_set(int fd, const char *q) {
    char key[32], val[128];
    qparam(q, "key", key, sizeof key);
    qparam(q, "value", val, sizeof val);
    char *argv[] = {"ember-settings", "set", key, val, NULL};
    char *out;
    size_t len;
    int rc = run_capture(argv, &out, &len);
    free(out);
    reply_text(fd, rc == 0 ? 200 : 400, rc == 0 ? "ok" : "not allowed");
}

static void api_update_put(int fd, const char *q, long long clen, const char *pre, size_t prelen) {
    char name[64];
    qparam(q, "name", name, sizeof name);
    if (clen < 0 || (strcmp(name, "manifest") && strcmp(name, "boot.vfat.gz") && strcmp(name, "rootfs.ext4.gz"))) {
        reply_text(fd, 400, "bad request");
        return;
    }
    mkdir(update_dir, 0755);
    if (!strcmp(name, "manifest")) { unlink(UPDATE_DONE); unlink("/tmp/ember-update.status"); }
    receive_file(fd, update_dir, name, clen, pre, prelen);
}

static void api_update_done(int fd) {
    touch(UPDATE_DONE);
    char *argv[] = {"ember-update", "prepare", NULL};
    run_background(argv);
    reply_text(fd, 200, "ok - it is being checked; then confirm the install on the device");
}

static void api_boxart_status(int fd) {
    char line[128] = "";
    FILE *f = fopen("/tmp/ember-scrape.status", "r");
    if (f) { if (!fgets(line, sizeof line, f)) line[0] = 0; fclose(f); }
    line[strcspn(line, "\n")] = 0;
    reply_text(fd, 200, line[0] ? line : "idle");
}

/* ---------- static files (the app) ---------- */
static void serve_static(int fd, const char *target) {
    const char *name = target[1] ? target + 1 : "index.html";
    if (!safe_name(name)) { reply_text(fd, 404, "not found"); return; }
    char path[700];
    snprintf(path, sizeof path, "%s/%s", webroot, name);
    int in = open(path, O_RDONLY | O_CLOEXEC);
    struct stat s;
    if (in < 0 || fstat(in, &s) != 0 || !S_ISREG(s.st_mode)) { if (in >= 0) close(in); reply_text(fd, 404, "not found"); return; }
    const char *ext = strrchr(name, '.');
    const char *type = !ext ? "application/octet-stream" : !strcmp(ext, ".html") ? "text/html; charset=utf-8" :
                       !strcmp(ext, ".js") ? "text/javascript; charset=utf-8" : !strcmp(ext, ".css") ? "text/css; charset=utf-8" :
                       !strcmp(ext, ".svg") ? "image/svg+xml" : !strcmp(ext, ".png") ? "image/png" :
                       !strcmp(ext, ".json") ? "application/json" : "application/octet-stream";
    reply_hdr(fd, 200, type, (long long)s.st_size, NULL);
    static char buf[1 << 16];
    ssize_t r;
    while ((r = read(in, buf, sizeof buf)) > 0) sendall(fd, buf, (size_t)r);
    close(in);
}

/* ---------- one connection ---------- */
static void serve(int fd) {
    struct timeval tv = {30, 0};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    char req[8192];
    size_t len = 0;
    char *end = NULL;
    while (len < sizeof req - 1) {
        ssize_t r = read(fd, req + len, sizeof req - 1 - len);
        if (r <= 0) return;
        len += (size_t)r;
        req[len] = 0;
        if ((end = strstr(req, "\r\n\r\n"))) break;
    }
    if (!end) { reply_text(fd, 400, "bad request"); return; }
    *end = 0;
    const char *body = end + 4;
    size_t bodylen = len - (size_t)(body - req);

    char method[8] = "", target[2048] = "";
    if (sscanf(req, "%7s %2047s", method, target) != 2) { reply_text(fd, 400, "bad request"); return; }
    long long clen = -1;
    int expect = 0;
    for (char *l = strstr(req, "\r\n"); l; l = strstr(l + 2, "\r\n")) {
        if (!strncasecmp(l + 2, "Content-Length:", 15)) clen = atoll(l + 17);
        if (!strncasecmp(l + 2, "Expect: 100-continue", 20)) expect = 1;
    }
    if (expect && !bodylen) sendall(fd, "HTTP/1.1 100 Continue\r\n\r\n", 25);

    char *query = strchr(target, '?');
    if (query) *query++ = 0;
    else query = "";
    int get = !strcmp(method, "GET"), post = !strcmp(method, "POST"), put = !strcmp(method, "PUT");

    if (get && !strcmp(target, "/api/info")) api_info(fd);
    else if (get && !strcmp(target, "/api/status")) { char *a[] = {"ember-status", NULL}; reply_cmd(fd, a, "application/json"); }
    else if (get && !strcmp(target, "/api/battery-history")) { char *a[] = {"ember-status", "history", NULL}; reply_cmd(fd, a, "text/csv"); }
    else if (get && !strcmp(target, "/api/settings")) { char *a[] = {"ember-settings", "get", NULL}; reply_cmd(fd, a, "application/json"); }
    else if (post && !strcmp(target, "/api/settings")) api_settings_set(fd, query);
    else if (get && !strcmp(target, "/api/files")) api_files(fd, query);
    else if (get && !strcmp(target, "/api/download")) api_download(fd, query);
    else if (put && !strcmp(target, "/api/upload")) api_upload(fd, query, clen, body, bodylen);
    else if (post && !strcmp(target, "/api/delete")) api_delete(fd, query);
    else if (post && !strcmp(target, "/api/bios/free")) api_bios_free(fd);
    else if (get && !strcmp(target, "/api/version")) api_version(fd);
    else if (post && !strcmp(target, "/api/remote")) api_remote(fd, query);
    else if (get && !strcmp(target, "/api/update")) { char *a[] = {"ember-update", "status", NULL}; reply_cmd(fd, a, "application/json"); }
    else if (post && !strcmp(target, "/api/update/check")) { char *a[] = {"ember-update", "check", NULL}; reply_cmd(fd, a, "application/json"); }
    else if (post && !strcmp(target, "/api/update/fetch")) { char *a[] = {"ember-update", "fetch", NULL}; run_background(a); reply_text(fd, 200, "ok"); }
    else if (put && !strcmp(target, "/api/update")) api_update_put(fd, query, clen, body, bodylen);
    else if (post && !strcmp(target, "/api/update-done")) api_update_done(fd);
    else if (get && !strcmp(target, "/api/boxart")) api_boxart_status(fd);
    else if (post && !strcmp(target, "/api/boxart")) { char *a[] = {"ember-scrape", NULL}; run_background(a); reply_text(fd, 200, "ok"); }
    else if (get && !strcmp(target, "/diag/share")) { char *a[] = {"ember-diag", "share", NULL}; reply_cmd(fd, a, "text/plain; charset=utf-8"); }
    else if (get && !strcmp(target, "/diag")) { char *a[] = {"ember-diag", NULL}; reply_cmd(fd, a, "text/plain; charset=utf-8"); }
    else if (get && strncmp(target, "/api/", 5)) serve_static(fd, target);
    else reply_text(fd, 404, "not found");
}

int main(int argc, char **argv) {
    int port = 80;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-p") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "-s") && i + 1 < argc) systems_cfg = argv[++i];
        else if (!strcmp(argv[i], "-u") && i + 1 < argc) update_dir = argv[++i];
        else if (!strcmp(argv[i], "-w") && i + 1 < argc) webroot = argv[++i];
        else {
            char *eq = strchr(argv[i], '=');
            if (!eq || nst >= MAXST) continue;
            snprintf(st[nst].name, sizeof st[nst].name, "%.*s", (int)(eq - argv[i]), argv[i]);
            snprintf(st[nst].path, sizeof st[nst].path, "%s", eq + 1);
            nst++;
        }
    }
    if (!nst) { fprintf(stderr, "usage: ember-web [-p port] [-s systems.cfg] [-w webroot] [-u update_dir] name=/path...\n"); return 2; }
    signal(SIGCHLD, SIG_IGN);
    signal(SIGPIPE, SIG_IGN);
    int s = socket(AF_INET6, SOCK_STREAM | SOCK_CLOEXEC, 0);
    int v4 = 0;
    if (s < 0) { s = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0); v4 = 1; }
    int one = 1, zero = 0;
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    int rc;
    if (!v4) {
        setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY, &zero, sizeof zero);
        struct sockaddr_in6 a = {.sin6_family = AF_INET6, .sin6_port = htons((uint16_t)port), .sin6_addr = in6addr_any};
        rc = bind(s, (struct sockaddr *)&a, sizeof a);
    } else {
        struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons((uint16_t)port), .sin_addr.s_addr = htonl(INADDR_ANY)};
        rc = bind(s, (struct sockaddr *)&a, sizeof a);
    }
    if (rc != 0 || listen(s, 16) != 0) { perror("ember-web: bind"); return 1; }
    fprintf(stderr, "ember-web: listening on port %d\n", port);
    for (;;) {
        int c = accept4(s, NULL, NULL, SOCK_CLOEXEC);
        if (c < 0) continue;
        pid_t p = fork();
        if (p == 0) {
            close(s);
            signal(SIGCHLD, SIG_DFL);       /* helpers are waited for */
            serve(c);
            shutdown(c, SHUT_WR);
            close(c);
            _exit(0);
        }
        close(c);
    }
}
