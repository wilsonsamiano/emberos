/*
 * ember-cheevos: one game's RetroAchievements, for the launcher's
 * Achievements page (cheevos.h). Started in the background when the page
 * opens; the page shows the last copy meanwhile.
 *
 *   ember-cheevos RETROARCH_CFG CONSOLE_ID GAME OUT STATUS BADGE_DIR
 *
 * RETROARCH_CFG  where the RetroAchievements login is (cheevos_username,
 *                cheevos_token, or cheevos_password when there is no token yet)
 * CONSOLE_ID     RetroAchievements' number for the console (rc_consoles.h)
 * GAME           the game file. It is identified the way RetroArch does it
 *                (rcheevos' rc_hash, the same MD5), so the list is the one
 *                RetroArch will use. Zipped cartridge games are unzipped to
 *                a temporary folder first; arcade sets go by their name.
 * OUT            written when it worked (tab separated, UTF-8):
 *                  ember-cheevos 1
 *                  game <id> <unix time fetched> <title>
 *                  a <id> <points> <0 locked, 1 unlocked, 2 unlocked in hardcore>
 *                    <type: 0 -, 1 missable, 2 progression, 3 win>
 *                    <rarity, hundredths of a percent> <badge> <title> <description>
 * STATUS         progress, one line: "hash", "login", "list", "badges a/b",
 *                "done unlocked/total", or "error <why>" (nouser, login,
 *                network, nohash, unknown, none, server)
 * BADGE_DIR      the badges, <badge>.png and <badge>_lock.png (64x64), each
 *                fetched once
 *
 * The questions it asks RetroAchievements (dorequest.php: login2, gameid,
 * achievementsets, unlocks) only read; nothing is posted to the player's
 * profile. EMBER_RA_HOST points it at another server (tests).
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <dirent.h>
#include <stdarg.h>
#include <time.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>

#include "rc_hash.h"
#include "rc_consoles.h"
#include "rc_api_user.h"
#include "rc_api_runtime.h"

#define PATH_LEN 2048
#define CLIENT_WARNING_ID 101000001u   /* RetroAchievements' "unknown emulator" stand-in */
#define USER_AGENT "Ember/1.0 rcheevos/12.5"

static char status_path[PATH_LEN], tmp_dir[PATH_LEN];
static const char *host;

static void status(const char *fmt, ...) {
    char buf[256], tmp[PATH_LEN + 8];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    snprintf(tmp, sizeof tmp, "%s.tmp", status_path);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%s\n", buf);
    fclose(f);
    rename(tmp, status_path);
}

static int fail(const char *why) {
    status("error %s", why);
    return 1;
}

/* the value of  key = "value"  in retroarch.cfg (the last one wins, as in RetroArch) */
static void cfg_get(const char *cfg, const char *key, char *out, size_t n) {
    out[0] = 0;
    FILE *f = fopen(cfg, "r");
    if (!f) return;
    char line[1024];
    size_t kl = strlen(key);
    while (fgets(line, sizeof line, f)) {
        char *l = line;
        while (isspace((unsigned char)*l)) l++;
        if (strncmp(l, key, kl) || (l[kl] != ' ' && l[kl] != '=')) continue;
        char *q = strchr(l, '"'), *e = q ? strrchr(q + 1, '"') : NULL;
        if (q && e) snprintf(out, n, "%.*s", (int)(e - q - 1), q + 1);
    }
    fclose(f);
}

/* runs argv, stdout to out_path (or nowhere); the exit code, -1 when it can't */
static int run(char *const argv[], const char *out_path) {
    pid_t pid = fork();
    if (pid < 0) return -1;
    if (pid == 0) {
        int fd = open(out_path ? out_path : "/dev/null", O_WRONLY | O_CREAT | O_TRUNC, 0600);
        if (fd >= 0) { dup2(fd, 1); close(fd); }
        int nul = open("/dev/null", O_RDWR);
        if (nul >= 0) { dup2(nul, 0); dup2(nul, 2); close(nul); }
        execvp(argv[0], argv);
        _exit(127);
    }
    int st = 0;
    while (waitpid(pid, &st, 0) < 0) {}
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

static char *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    size_t cap = 65536, n = 0;
    char *b = malloc(cap + 1);
    size_t r;
    while (b && (r = fread(b + n, 1, cap - n, f)) > 0) {
        n += r;
        if (n == cap) { char *nb = realloc(b, cap * 2 + 1); if (!nb) { free(b); b = NULL; break; } b = nb; cap *= 2; }
    }
    fclose(f);
    if (!b) return NULL;
    b[n] = 0;
    if (len) *len = n;
    return b;
}

/* POSTs the request (the token goes in a file, not on curl's command line,
   where other programs could read it) and hands back the body; NULL when the
   server can't be reached. *code: the HTTP status. */
static char *post(const rc_api_request_t *req, int *code) {
    char body_p[PATH_LEN + 16], data_p[PATH_LEN + 16], code_p[PATH_LEN + 16], url[512];
    snprintf(body_p, sizeof body_p, "%s/body", tmp_dir);
    snprintf(data_p, sizeof data_p, "%s/post", tmp_dir);
    snprintf(code_p, sizeof code_p, "%s/code", tmp_dir);
    const char *u = req->url;
    if (host && *host && !strncmp(u, "https://retroachievements.org", 29)) {
        snprintf(url, sizeof url, "%s%s", host, u + 29);
        u = url;
    }
    FILE *f = fopen(data_p, "w");
    if (!f) return NULL;
    fchmod(fileno(f), 0600);
    fputs(req->post_data ? req->post_data : "", f);
    fclose(f);
    char data_arg[PATH_LEN + 20], out_arg[PATH_LEN + 16];
    snprintf(data_arg, sizeof data_arg, "@%s", data_p);
    snprintf(out_arg, sizeof out_arg, "%s", body_p);
    char *argv[] = {"curl", "-sS", "-L", "--connect-timeout", "8", "--max-time", "40", "-A", USER_AGENT,
                    "-H", "Content-Type: application/x-www-form-urlencoded", "--data-binary", data_arg,
                    "-o", out_arg, "-w", "%{http_code}", (char *)u, NULL};
    unlink(body_p);
    int rc = run(argv, code_p);
    unlink(data_p);
    char *c = read_all(code_p, NULL);
    *code = c ? atoi(c) : 0;
    free(c);
    if (rc != 0 || *code == 0) return NULL;
    return read_all(body_p, NULL);
}

static rc_api_server_response_t as_server(const char *body, int code) {
    rc_api_server_response_t s;
    memset(&s, 0, sizeof s);
    s.body = body;
    s.body_length = body ? strlen(body) : 0;
    s.http_status_code = code;
    return s;
}

static int is_login_error(const rc_api_response_t *r) {
    const char *c = r->error_code ? r->error_code : "";
    return !strcmp(c, "invalid_credentials") || !strcmp(c, "expired_token") || !strcmp(c, "access_denied")
        || !strcmp(c, "invalid_token") || (r->error_message && strcasestr(r->error_message, "token"));
}

/* ---------- identifying the game ---------- */
static int has_ext(const char *p, const char *ext) {
    const char *d = strrchr(p, '.');
    return d && !strcasecmp(d + 1, ext);
}

/* the biggest file of an unzipped folder (the game; the others are readmes) */
static int biggest_file(const char *dir, char *out, size_t n) {
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    off_t best = -1;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_LEN * 2];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (stat(p, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > best) {
            best = st.st_size;
            snprintf(out, n, "%s", p);
        }
    }
    closedir(d);
    return best >= 0;
}

static void rm_tree(const char *dir) {
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char p[PATH_LEN * 2];
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        struct stat st;
        if (lstat(p, &st) == 0 && S_ISDIR(st.st_mode)) rm_tree(p);
        else unlink(p);
    }
    closedir(d);
    rmdir(dir);
}

static int hash_game(uint32_t console, const char *game, char hash[33]) {
    if (console != RC_CONSOLE_ARCADE && has_ext(game, "zip")) {
        char unz[PATH_LEN + 8], inner[PATH_LEN * 2];
        snprintf(unz, sizeof unz, "%s/unz", tmp_dir);
        rm_tree(unz);
        mkdir(unz, 0700);
        char *argv[] = {"unzip", "-qq", "-o", "-j", (char *)game, "-d", unz, NULL};
        int ok = run(argv, NULL) == 0 && biggest_file(unz, inner, sizeof inner) && rc_hash_generate_from_file(hash, console, inner);
        rm_tree(unz);
        return ok;
    }
    if (has_ext(game, "7z") || has_ext(game, "chd") || has_ext(game, "rvz") || has_ext(game, "cso")) return 0;  /* see the page's note */
    return rc_hash_generate_from_file(hash, console, game);
}

/* ---------- badges ---------- */
typedef struct { char file[96], url[300]; } Badge;

static int is_png(const char *p) {
    FILE *f = fopen(p, "rb");
    unsigned char s[4] = {0};
    if (!f) return 0;
    size_t n = fread(s, 1, 4, f);
    fclose(f);
    return n == 4 && s[0] == 0x89 && s[1] == 'P' && s[2] == 'N' && s[3] == 'G';
}

static void clean_name(const char *in, char *out, size_t n) {
    size_t j = 0;
    for (; in && *in && j + 1 < n; in++)
        if (isalnum((unsigned char)*in) || *in == '_' || *in == '-') out[j++] = *in;
    out[j] = 0;
}

/* fetches the missing ones, 16 per curl (one connection for them all) */
static void get_badges(Badge *b, int nb, const char *dir) {
    int need[4096], nn = 0;
    for (int i = 0; i < nb && nn < 4096; i++) {
        char p[PATH_LEN + 128];
        snprintf(p, sizeof p, "%s/%s", dir, b[i].file);
        if (!is_png(p)) need[nn++] = i;
    }
    for (int s = 0; s < nn; s += 16) {
        status("badges %d/%d", s, nn);
        char *argv[8 + 16 * 3 + 1];
        static char outs[16][PATH_LEN + 140];
        int k = 0;
        argv[k++] = "curl"; argv[k++] = "-sfL"; argv[k++] = "--connect-timeout"; argv[k++] = "8";
        argv[k++] = "--max-time"; argv[k++] = "60"; argv[k++] = "-A"; argv[k++] = USER_AGENT;
        for (int j = s; j < nn && j < s + 16; j++) {
            snprintf(outs[j - s], sizeof outs[0], "%s/%s.part", dir, b[need[j]].file);
            argv[k++] = "-o"; argv[k++] = outs[j - s]; argv[k++] = b[need[j]].url;
        }
        argv[k] = NULL;
        run(argv, NULL);
        for (int j = s; j < nn && j < s + 16; j++) {
            char fin[PATH_LEN + 140];
            snprintf(fin, sizeof fin, "%s/%s", dir, b[need[j]].file);
            if (is_png(outs[j - s])) rename(outs[j - s], fin);
            else unlink(outs[j - s]);
        }
    }
}

static void one_line(const char *in, char *out, size_t n) {
    size_t j = 0;
    for (; in && *in && j + 1 < n; in++) out[j++] = (*in == '\t' || *in == '\n' || *in == '\r') ? ' ' : *in;
    out[j] = 0;
}

static int has_id(const uint32_t *ids, uint32_t n, uint32_t id) {
    for (uint32_t i = 0; i < n; i++) if (ids[i] == id) return 1;
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 7) {
        fprintf(stderr, "usage: ember-cheevos RETROARCH_CFG CONSOLE_ID GAME OUT STATUS BADGE_DIR\n");
        return 2;
    }
    const char *cfg = argv[1], *game = argv[3], *out = argv[4], *bdir = argv[6];
    uint32_t console = (uint32_t)strtoul(argv[2], NULL, 10);
    snprintf(status_path, sizeof status_path, "%s", argv[5]);
    host = getenv("EMBER_RA_HOST");
    const char *t = getenv("TMPDIR");
    snprintf(tmp_dir, sizeof tmp_dir, "%s/ember-cheevos.%d", t && *t ? t : "/tmp", (int)getpid());
    if (mkdir(tmp_dir, 0700) != 0) return fail("server");

    char user[128], token[128], pass[128];
    cfg_get(cfg, "cheevos_username", user, sizeof user);
    cfg_get(cfg, "cheevos_token", token, sizeof token);
    cfg_get(cfg, "cheevos_password", pass, sizeof pass);
    int ret = 1;
    if (!user[0] || (!token[0] && !pass[0])) { ret = fail("nouser"); goto end; }

    status("hash");
    char hash[33] = "";
    if (!hash_game(console, game, hash)) { ret = fail("nohash"); goto end; }

    int code = 0, relogged = 0;
    char *body;
    rc_api_request_t req;
    if (!token[0]) {
login:
        status("login");
        rc_api_login_request_t lp;
        memset(&lp, 0, sizeof lp);
        lp.username = user;
        lp.password = pass;
        if (rc_api_init_login_request(&req, &lp) != RC_OK) { ret = fail("login"); goto end; }
        body = post(&req, &code);
        rc_api_destroy_request(&req);
        if (!body) { ret = fail("network"); goto end; }
        rc_api_login_response_t lr;
        rc_api_server_response_t s = as_server(body, code);
        int r = rc_api_process_login_server_response(&lr, &s);
        if (r == RC_OK && lr.response.succeeded && lr.api_token && *lr.api_token) {
            snprintf(token, sizeof token, "%s", lr.api_token);
            if (lr.username && *lr.username) snprintf(user, sizeof user, "%s", lr.username);
        } else {
            rc_api_destroy_login_response(&lr);
            free(body);
            ret = fail("login");
            goto end;
        }
        rc_api_destroy_login_response(&lr);
        free(body);
        relogged = 1;
    }

    /* which game it is */
    status("list");
    rc_api_resolve_hash_request_t hp;
    memset(&hp, 0, sizeof hp);
    hp.username = user;
    hp.api_token = token;
    hp.game_hash = hash;
    if (rc_api_init_resolve_hash_request(&req, &hp) != RC_OK) { ret = fail("server"); goto end; }
    body = post(&req, &code);
    rc_api_destroy_request(&req);
    if (!body) { ret = fail("network"); goto end; }
    rc_api_resolve_hash_response_t hr;
    rc_api_server_response_t s = as_server(body, code);
    int r = rc_api_process_resolve_hash_server_response(&hr, &s);
    uint32_t game_id = hr.game_id;
    int login_err = !hr.response.succeeded && is_login_error(&hr.response);
    rc_api_destroy_resolve_hash_response(&hr);
    free(body);
    if (login_err && !relogged && pass[0]) goto login;
    if (login_err) { ret = fail("login"); goto end; }
    if (r != RC_OK && r != RC_NO_RESPONSE) { ret = fail("server"); goto end; }
    if (game_id == 0) { ret = fail("unknown"); goto end; }

    /* its achievements */
    rc_api_fetch_game_sets_request_t gp;
    memset(&gp, 0, sizeof gp);
    gp.username = user;
    gp.api_token = token;
    gp.game_hash = hash;              /* by hash: the sets this version of the game has */
    if (rc_api_init_fetch_game_sets_request(&req, &gp) != RC_OK) { ret = fail("server"); goto end; }
    body = post(&req, &code);
    rc_api_destroy_request(&req);
    if (!body) { ret = fail("network"); goto end; }
    rc_api_fetch_game_sets_response_t gr;
    s = as_server(body, code);
    r = rc_api_process_fetch_game_sets_server_response(&gr, &s);
    if (r != RC_OK || !gr.response.succeeded) {
        int le = is_login_error(&gr.response);
        rc_api_destroy_fetch_game_sets_response(&gr);
        free(body);
        if (le && !relogged && pass[0]) goto login;
        ret = fail(le ? "login" : "server");
        goto end;
    }

    /* what this player has unlocked: everything (h=0), then hardcore (h=1) */
    uint32_t *ids[2] = {NULL, NULL}, nids[2] = {0, 0};
    for (int h = 0; h < 2; h++) {
        rc_api_fetch_user_unlocks_request_t up;
        memset(&up, 0, sizeof up);
        up.username = user;
        up.api_token = token;
        up.game_id = gr.id ? gr.id : game_id;
        up.hardcore = h;
        if (rc_api_init_fetch_user_unlocks_request(&req, &up) != RC_OK) continue;
        char *ub = post(&req, &code);
        rc_api_destroy_request(&req);
        if (!ub) { rc_api_destroy_fetch_game_sets_response(&gr); free(body); free(ids[0]); ret = fail("network"); goto end; }
        rc_api_fetch_user_unlocks_response_t ur;
        rc_api_server_response_t us = as_server(ub, code);
        if (rc_api_process_fetch_user_unlocks_server_response(&ur, &us) == RC_OK && ur.response.succeeded && ur.num_achievement_ids) {
            ids[h] = malloc(ur.num_achievement_ids * sizeof(uint32_t));
            if (ids[h]) { memcpy(ids[h], ur.achievement_ids, ur.num_achievement_ids * sizeof(uint32_t)); nids[h] = ur.num_achievement_ids; }
        }
        rc_api_destroy_fetch_user_unlocks_response(&ur);
        free(ub);
    }

    /* the list, and the badges it needs */
    char tmp_out[PATH_LEN + 8];
    snprintf(tmp_out, sizeof tmp_out, "%s.tmp", out);
    FILE *f = fopen(tmp_out, "w");
    int total = 0, got = 0;
    Badge *badges = calloc(4096, sizeof *badges);
    int nb = 0;
    if (f) {
        char title[512], desc[1024], bname[80];
        one_line(gr.title, title, sizeof title);
        fprintf(f, "ember-cheevos 1\ngame\t%u\t%lld\t%s\n", gr.id ? gr.id : game_id, (long long)time(NULL), title);
        for (uint32_t si = 0; si < gr.num_sets; si++) {
            const rc_api_achievement_set_definition_t *set = &gr.sets[si];
            for (uint32_t ai = 0; ai < set->num_achievements; ai++) {
                const rc_api_achievement_definition_t *a = &set->achievements[ai];
                if (a->id == CLIENT_WARNING_ID || a->category != RC_ACHIEVEMENT_CATEGORY_PROMOTED) continue;
                int state = has_id(ids[1], nids[1], a->id) ? 2 : has_id(ids[0], nids[0], a->id) ? 1 : 0;
                clean_name(a->badge_name, bname, sizeof bname);
                one_line(a->title, title, sizeof title);
                one_line(a->description, desc, sizeof desc);
                fprintf(f, "a\t%u\t%u\t%d\t%u\t%d\t%s\t%s\t%s\n", a->id, a->points, state, a->type,
                        (int)(a->rarity * 100 + 0.5f), bname, title, desc);
                total++;
                if (state) got++;
                if (bname[0] && badges && nb < 4096) {
                    Badge *b = &badges[nb++];
                    snprintf(b->file, sizeof b->file, "%s%s.png", bname, state ? "" : "_lock");
                    const char *u = state ? a->badge_url : a->badge_locked_url;
                    if (u && !strncmp(u, "http", 4)) snprintf(b->url, sizeof b->url, "%s", u);
                    else snprintf(b->url, sizeof b->url, "https://media.retroachievements.org/Badge/%s", b->file);
                }
            }
        }
        if (fclose(f) == 0) rename(tmp_out, out);
        else unlink(tmp_out);
    }
    rc_api_destroy_fetch_game_sets_response(&gr);
    free(body);
    free(ids[0]);
    free(ids[1]);
    if (!f) { free(badges); ret = fail("server"); goto end; }

    if (badges && nb) {
        mkdir(bdir, 0755);
        get_badges(badges, nb, bdir);
    }
    free(badges);
    if (total == 0) status("error none");
    else status("done %d/%d", got, total);
    ret = 0;
end:
    rm_tree(tmp_dir);
    return ret;
}
