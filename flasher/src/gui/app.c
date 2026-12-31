/*
 * Ember Flasher, the window app: pick a device (or an image file), pick a
 * card, Flash. Works with a finger, a mouse, a keyboard or a game controller.
 *
 *   ember-flasher-gui [IMAGE] [--model NAME] [--no-verify] [--allow-loop]
 *
 * The app runs as you. Downloading and checking happen here; the writing is
 * done by the command-line ember-flasher, started with admin rights (the
 * desktop's own password dialog), which checks the drive again itself.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#define _GNU_SOURCE
#include "../image.h"
#include "../platform.h"
#include "../version.h"
#include "draw.h"
#include "job.h"
#include "update.h"
#include <SDL.h>
#include <ctype.h>
#include <dirent.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef EF_VERSION
#define EF_VERSION "development"
#endif

enum { SCR_MAIN, SCR_OS, SCR_FILES, SCR_DRIVE, SCR_CONFIRM, SCR_WORK, SCR_RESULT };
enum { A_NONE, A_UP, A_DOWN, A_LEFT, A_RIGHT, A_OK, A_BACK };
enum { SRC_NONE, SRC_MODEL, SRC_FILE };

#define MAXFILES 512
typedef struct { char name[256]; int dir; uint64_t size; } fentry;

static struct {
    int scr, focus, quit;
    /* what to write */
    int src;
    fetch_model model;
    char file[PATH_MAX];
    uint64_t file_isize;   /* uncompressed, 0 unknown */
    char file_kind[16];
    /* where */
    ef_drive drive;
    int have_drive, drive_auto;
    ef_drive drives[64];
    int ndrives;
    double drives_at;
    /* list screens */
    int sel;
    float pos, vel;        /* how far the list is scrolled, and its glide after a swipe (a second) */
    int reveal;            /* bring the selected row into view */
    double glide_at;
    float lx, ly, lw, lh;  /* where the list was drawn last; lw 0 when there is none */
    char dir[PATH_MAX];
    fentry files[MAXFILES];
    int nfiles;
    /* dialogs */
    int cfocus;
    double cancel_armed, quit_armed;
    int rfocus;
    /* mouse */
    float mx, my;
    int click, mouse_moved;
    int behind;            /* drawing the page under a list or dialog: it takes no mouse input */
    float click_x, click_y;
    float wheel;
    /* a finger: it taps when it is lifted without having moved */
    struct {
        int down, moved, scrolls, caught;   /* caught: it stopped a gliding list */
        SDL_TouchID dev;
        SDL_FingerID id;
        float x0, y0, y, v;
        Uint32 at;
        double since;
    } fin;
    /* options */
    unsigned flags;
    int verify;
    char toast[160];
    double toast_until;
    double t;
    update_info up;        /* a newer Ember Flasher, if there is one */
} A = {.verify = 1};

/* ---------- small helpers ---------- */

static void human(uint64_t b, char *out, size_t n) {
    if (b >= 1000000000ull) snprintf(out, n, "%.1f GB", b / 1e9);
    else if (b >= 1000000ull) snprintf(out, n, "%.0f MB", b / 1e6);
    else snprintf(out, n, "%.0f KB", b / 1e3);
}

static void toast(const char *s) {
    snprintf(A.toast, sizeof A.toast, "%s", s);
    A.toast_until = A.t + 4;
}

/* "rg34xx-sp-v2-panel" -> "Anbernic RG34XX-SP (v2 panel)" */
static void pretty_model(const char *id, char *out, size_t n) {
    static const struct { const char *id, *name; } known[] = {
        {"rg34xx", "Anbernic RG34XX"},
        {"rg34xx-sp", "Anbernic RG34XX-SP"},
        {"rg34xx-sp-v2-panel", "Anbernic RG34XX-SP (v2 screen)"},
        {"rg35xx-2024", "Anbernic RG35XX 2024"},
        {"rg35xx-h", "Anbernic RG35XX H"},
        {"rg35xx-plus", "Anbernic RG35XX Plus"},
        {"rg35xx-sp", "Anbernic RG35XX SP"},
        {"rg28xx", "Anbernic RG28XX"},
        {"rg40xx-h", "Anbernic RG40XX H"},
        {"rg40xx-h-v2-panel", "Anbernic RG40XX H (v2 screen)"},
        {"rg40xx-v", "Anbernic RG40XX V"},
        {"rg40xx-v-v2-panel", "Anbernic RG40XX V (v2 screen)"},
        {"rgcubexx", "Anbernic RG CubeXX"},
    };
    for (size_t i = 0; i < sizeof known / sizeof known[0]; i++)
        if (!strcmp(id, known[i].id)) { snprintf(out, n, "%s", known[i].name); return; }
    size_t k = 0;
    for (; id[k] && k + 1 < n; k++) out[k] = (char)toupper((unsigned char)id[k]);
    out[k] = 0;
}

/* devices Ember OS is tested on; the rest are marked experimental */
static int model_tested(const char *id) { return !strcmp(id, "rg34xx"); }

static const char *base(const char *p) {
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

/* ---------- immediate-mode mouse ---------- */

static int hover(float x, float y, float w, float h) {
    if (A.behind) return 0;
    return A.mx >= x && A.mx < x + w && A.my >= y && A.my < y + h;
}

static int clicked(float x, float y, float w, float h) {
    if (A.behind) return 0;
    if (A.click && A.click_x >= x && A.click_x < x + w && A.click_y >= y && A.click_y < y + h) {
        A.click = 0;
        return 1;
    }
    return 0;
}

/* a button; style 0 plain, 1 accent, 2 danger. Returns 1 when clicked. */
static int button(const char *label, float x, float y, float w, float h, int focused, int style, int enabled) {
    Col bg = style == 1 ? C_ACCENT : style == 2 ? C_BAD : C_PANEL2, fg = style ? C_ON_ACCENT : C_TEXT;
    if (style == 2) fg = C_TEXT;
    if (!enabled) { bg = d_mix(C_PANEL2, C_PANEL, 0.4f); fg = C_FAINT; }
    int hov = enabled && hover(x, y, w, h);
    if (focused && enabled) d_glow(x, y, w, h, h / 2, 14, d_alpha(style ? bg : C_ACCENT, 110));
    if (hov && !focused) bg = d_mix(bg, C_TEXT, 0.08f);
    d_round(x, y, w, h, h / 2, bg);
    if (focused && enabled && !style) d_round_border(x, y, w, h, h / 2, 2, C_ACCENT);
    d_text(label, x + w / 2, y + h / 2 - 11, 17, fg, AL_CENTER);
    return enabled && clicked(x, y, w, h);
}

static void hint_btn(float *x, float y, const char *glyph, const char *label) {
    d_circle(*x + 11, y + 10, 11, C_PANEL2);
    d_text(glyph, *x + 11, y + 1, 12, C_TEXT, AL_CENTER);
    *x += 28;
    *x += d_text(label, *x, y + 1, 13, C_DIM, AL_LEFT) + 22;
}

static void spinner(float cx, float cy, float r, float thick, Col c) {
    float a = (float)fmod(A.t * 4.2, 2 * M_PI);
    float len = 1.2f + 0.8f * sinf((float)A.t * 2.1f);
    d_arc(cx, cy, r, thick, 0, 2 * (float)M_PI, d_alpha(C_PANEL2, 255));
    d_arc(cx, cy, r, thick, a, a + len, c);
}

static void check_mark(float cx, float cy, float s, float thick, Col c) {
    d_line(cx - s * 0.45f, cy + s * 0.02f, cx - s * 0.12f, cy + s * 0.33f, thick, c);
    d_line(cx - s * 0.12f, cy + s * 0.33f, cx + s * 0.48f, cy - s * 0.3f, thick, c);
    d_circle(cx - s * 0.12f, cy + s * 0.33f, thick / 2, c);
}

/* ---------- drives ---------- */

static void refresh_drives(int force) {
    if (!force && A.t - A.drives_at < 1.5) return;
    A.drives_at = A.t;
    static ef_drive all[64];
    int n = ef_list_drives(all, 64, A.flags), k = 0, still = 0;
    for (int i = 0; i < n; i++) {
        if (*all[i].refused) continue;
        A.drives[k++] = all[i];
        if (A.have_drive && !strcmp(all[i].path, A.drive.path)) { A.drive = all[i]; still = 1; }
    }
    A.ndrives = k;
    if (A.have_drive && !still && A.scr != SCR_WORK && A.scr != SCR_RESULT) {
        A.have_drive = 0;
        if (A.scr == SCR_CONFIRM) A.scr = SCR_MAIN;
        toast("The card was removed");
    }
    /* one card plugged in and nothing chosen: choose it, as a suggestion */
    if (!A.have_drive && k == 1 && A.drives[0].size && (A.scr == SCR_MAIN || A.scr == SCR_DRIVE)) {
        A.drive = A.drives[0];
        A.have_drive = 1;
        A.drive_auto = 1;
    }
    if (A.sel >= A.ndrives && A.scr == SCR_DRIVE) A.sel = A.ndrives ? A.ndrives - 1 : 0;
}

/* uncompressed size of what will be written, 0 unknown */
static uint64_t image_size(void) { return A.src == SRC_FILE ? A.file_isize : 0; }

static int drive_too_small(const ef_drive *d) {
    uint64_t s = image_size();
    return d->size == 0 || (s && s > d->size);
}

/* ---------- choosing a file ---------- */

/* a list that was just opened: at the top, or wherever the selected row is */
static void list_top(void) {
    A.sel = 0;
    A.pos = A.vel = 0;
    A.reveal = 1;
}

static int img_name(const char *n) {
    size_t l = strlen(n);
    const char *ext[] = {".img", ".img.xz", ".img.gz", ".iso", ".raw"};
    for (size_t i = 0; i < sizeof ext / sizeof ext[0]; i++) {
        size_t e = strlen(ext[i]);
        if (l > e && !strcasecmp(n + l - e, ext[i])) return 1;
    }
    return 0;
}

static int fcmp(const void *a, const void *b) {
    const fentry *x = a, *y = b;
    if (!strcmp(x->name, "..")) return -1;
    if (!strcmp(y->name, "..")) return 1;
    if (x->dir != y->dir) return y->dir - x->dir;
    return strcasecmp(x->name, y->name);
}

/* "/" or, on Windows, "C:/" */
static int is_root(const char *d) {
    return !strcmp(d, "/") || (d[0] && d[1] == ':' && d[2] == '/' && !d[3]);
}

/* a folder inside dir ("" is the list of drives) */
static void join(char *out, size_t n, const char *dir, const char *name) {
    size_t l = strlen(dir);
    if (!l) snprintf(out, n, "%s", name);
    else snprintf(out, n, "%s%s%s", dir, dir[l - 1] == '/' ? "" : "/", name);
}

static void load_dir(const char *dir) {
    static char roots[26][8];
    int nroots = ef_roots(roots, 26);
    A.nfiles = 0;
    list_top();
    if (!*dir && nroots > 1) {   /* Windows: the drives */
        A.dir[0] = 0;
        for (int i = 0; i < nroots; i++) {
            snprintf(A.files[A.nfiles].name, sizeof A.files[0].name, "%s", roots[i]);
            A.files[A.nfiles].dir = 1;
            A.files[A.nfiles++].size = 0;
        }
        return;
    }
    char real[PATH_MAX];
    if (ef_fullpath(*dir ? dir : roots[0], real, sizeof real)) snprintf(real, sizeof real, "%s", roots[0]);
    snprintf(A.dir, sizeof A.dir, "%s", real);
    DIR *d = opendir(A.dir);
    if (!is_root(A.dir) || nroots > 1) {
        snprintf(A.files[0].name, sizeof A.files[0].name, "..");
        A.files[0].dir = 1;
        A.nfiles = 1;
    }
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && A.nfiles < MAXFILES) {
        if (e->d_name[0] == '.') continue;
        char p[PATH_MAX + 260];
        struct stat sb;
        join(p, sizeof p, A.dir, e->d_name);
        if (stat(p, &sb)) continue;
        int isdir = S_ISDIR(sb.st_mode);
        if (!isdir && !(S_ISREG(sb.st_mode) && img_name(e->d_name))) continue;
        fentry *f = &A.files[A.nfiles++];
        snprintf(f->name, sizeof f->name, "%s", e->d_name);
        f->dir = isdir;
        f->size = (uint64_t)sb.st_size;
    }
    closedir(d);
    qsort(A.files, (size_t)A.nfiles, sizeof A.files[0], fcmp);
    for (int i = 0; i < A.nfiles; i++)   /* start on the first image */
        if (!A.files[i].dir) { A.sel = i; break; }
}

static int use_file(const char *path) {
    char real[PATH_MAX], err[512];
    if (ef_fullpath(path, real, sizeof real)) { toast("Can't open that file"); return -1; }
    img *m = img_open(real, err, sizeof err);
    if (!m) { toast(err); return -1; }
    A.file_isize = img_size(m);
    snprintf(A.file_kind, sizeof A.file_kind, "%s", img_kind_name(m));
    img_close(m);
    snprintf(A.file, sizeof A.file, "%s", real);
    A.src = SRC_FILE;
    if (A.have_drive && drive_too_small(&A.drive)) { A.have_drive = 0; toast("That card is too small for this image"); }
    return 0;
}

static void open_files(void) {
    const char *h = ef_home();
    char d[PATH_MAX];
    if (A.src == SRC_FILE) {
        snprintf(d, sizeof d, "%s", A.file);
        char *s = strrchr(d, '/');
        if (s) *s = 0;
    } else if (h) {
        snprintf(d, sizeof d, "%s/Downloads", h);
        struct stat sb;
        if (stat(d, &sb) || !S_ISDIR(sb.st_mode)) snprintf(d, sizeof d, "%s", h);
    } else snprintf(d, sizeof d, "/");
    load_dir(d);
    A.scr = SCR_FILES;
}

/* ---------- starting ---------- */

static void start_flash(void) {
    job_req r;
    memset(&r, 0, sizeof r);
    if (A.src == SRC_MODEL) {
        snprintf(r.model, sizeof r.model, "%s", A.model.model);
        snprintf(r.tag, sizeof r.tag, "%s", A.model.tag);
    } else snprintf(r.image, sizeof r.image, "%s", A.file);
    r.drive = A.drive;
    r.flags = A.flags;
    r.verify = A.verify;
    job_start(&r);
    A.scr = SCR_WORK;
    A.cancel_armed = 0;
}

static void source_name(char *out, size_t n) {
    if (A.src == SRC_MODEL) pretty_model(A.model.model, out, n);
    else if (A.src == SRC_FILE) snprintf(out, n, "%s", base(A.file));
    else snprintf(out, n, "Ember OS");
}

/* ---------- screens: input ---------- */

static int list_count(void) {
    if (A.scr == SCR_DRIVE) return A.ndrives;
    if (A.scr == SCR_FILES) return A.nfiles;
    job_models m;
    job_models_get(&m);
    return (m.state == 1 ? m.n : m.state == -1 ? 1 : 0) + 1;   /* + "image file", (+ "try again") */
}

static void list_ok(int i) {
    if (A.scr == SCR_OS) {
        job_models m;
        job_models_get(&m);
        int nm = m.state == 1 ? m.n : 0;
        if (m.state == 1 && i < nm) {
            A.model = m.m[i];
            A.src = SRC_MODEL;
            A.scr = SCR_MAIN;
            A.focus = A.have_drive ? 2 : 1;
        } else if (m.state == -1 && i == 0) job_models_fetch();
        else open_files();
    } else if (A.scr == SCR_FILES) {
        if (i < 0 || i >= A.nfiles) return;
        char p[PATH_MAX + 260];
        if (!strcmp(A.files[i].name, "..")) {
            snprintf(p, sizeof p, "%s", A.dir);
            if (is_root(p)) p[0] = 0;          /* up from C:/ is the list of drives */
            else {
                char *s = strrchr(p, '/');
                if (s) s[s == p || s[-1] == ':' ? 1 : 0] = 0;   /* keep the / of "/" and "C:/" */
            }
            load_dir(p);
        } else if (A.files[i].dir) {
            join(p, sizeof p, A.dir, A.files[i].name);
            load_dir(p);
        } else {
            join(p, sizeof p, A.dir, A.files[i].name);
            if (!use_file(p)) { A.scr = SCR_MAIN; A.focus = A.have_drive ? 2 : 1; }
        }
    } else if (A.scr == SCR_DRIVE) {
        if (i < 0 || i >= A.ndrives) return;
        if (drive_too_small(&A.drives[i])) {
            toast(A.drives[i].size ? "That card is too small for this image" : "There's no card in that reader");
            return;
        }
        A.drive = A.drives[i];
        A.have_drive = 1;
        A.drive_auto = 0;
        A.scr = SCR_MAIN;
        A.focus = A.src == SRC_NONE ? 0 : 2;
    }
}

/* the button for a new version is on the main page: focus 3, above the steps */
static int update_offered(void) { return A.up.state == UP_READY || A.up.state == UP_INSTALLING; }

static void open_step(int step) {
    if (A.up.state == UP_INSTALLING) return;
    if (step == 3) { update_install(); return; }
    if (step == 0) {
        job_models m;
        job_models_get(&m);
        if (m.state == -1) job_models_fetch();
        A.scr = SCR_OS;
        list_top();
        if (A.src == SRC_MODEL && m.state == 1)
            for (int i = 0; i < m.n; i++) if (!strcmp(m.m[i].model, A.model.model)) A.sel = i;
    } else if (step == 1) {
        refresh_drives(1);
        A.scr = SCR_DRIVE;
        list_top();
        if (A.have_drive)
            for (int i = 0; i < A.ndrives; i++) if (!strcmp(A.drives[i].path, A.drive.path)) A.sel = i;
    } else if (step == 2) {
        if (A.src == SRC_NONE) { toast("First choose what to write"); A.focus = 0; return; }
        if (!A.have_drive) { toast("Choose a card first"); A.focus = 1; return; }
        A.scr = SCR_CONFIRM;
        A.cfocus = 0;
    }
}

static void action(int a) {
    if (A.up.state == UP_INSTALLING) return;
    switch (A.scr) {
    case SCR_MAIN:
        if (a == A_UP && update_offered()) A.focus = 3;
        else if (A.focus == 3 && a != A_OK) { if (a == A_DOWN || a == A_LEFT) A.focus = 2; }
        else if (a == A_LEFT && A.focus > 0) A.focus--;
        else if (a == A_RIGHT && A.focus < 2) A.focus++;
        else if (a == A_OK) open_step(A.focus);
        break;
    case SCR_OS: case SCR_FILES: case SCR_DRIVE: {
        int n = list_count();
        A.reveal = 1;
        A.vel = 0;
        if (a == A_UP && A.sel > 0) A.sel--;
        else if (a == A_DOWN && A.sel < n - 1) A.sel++;
        else if (a == A_LEFT) A.sel = A.sel > 5 ? A.sel - 5 : 0;
        else if (a == A_RIGHT) A.sel = A.sel + 5 < n ? A.sel + 5 : (n ? n - 1 : 0);
        else if (a == A_OK) list_ok(A.sel);
        else if (a == A_BACK) {
            A.scr = A.scr == SCR_FILES ? SCR_OS : SCR_MAIN;
        }
        break;
    }
    case SCR_CONFIRM:
        if (a == A_LEFT) A.cfocus = 0;
        else if (a == A_RIGHT) A.cfocus = 1;
        else if (a == A_BACK) A.scr = SCR_MAIN;
        else if (a == A_OK) { if (A.cfocus) start_flash(); else A.scr = SCR_MAIN; }
        break;
    case SCR_WORK:
        if (a == A_OK || a == A_BACK) {
            if (A.t < A.cancel_armed) { job_cancel(); A.cancel_armed = 0; }
            else A.cancel_armed = A.t + 3;
        }
        break;
    case SCR_RESULT:
        if (a == A_LEFT) A.rfocus = 0;
        else if (a == A_RIGHT) A.rfocus = 1;
        else if (a == A_BACK) { job_reset(); A.scr = SCR_MAIN; }
        else if (a == A_OK) {
            job_status s;
            job_get(&s);
            if (s.stage == JOB_DONE && A.rfocus == 1) A.quit = 1;
            else if (s.stage == JOB_FAILED && A.rfocus == 1) { job_reset(); start_flash(); }
            else {
                job_reset();
                A.scr = SCR_MAIN;
                if (s.stage == JOB_DONE) { A.have_drive = 0; A.focus = 1; }
            }
        }
        break;
    }
}

/* ---------- screens: drawing ---------- */

static void draw_header(void) {
    d_logo(36, 22, 44);
    d_text("Ember Flasher", 78, 26, 24, C_TEXT, AL_LEFT);
    d_text("Put Ember OS on a microSD card", 79, 55, 13, C_DIM, AL_LEFT);
    if (A.scr == SCR_WORK || A.scr == SCR_RESULT || !update_offered()) {
        char v[32];
        snprintf(v, sizeof v, "Version %d", EF_BUILD);
        d_text(v, PAGE_W - 36, 34, 12, C_FAINT, AL_RIGHT);
        return;
    }
    int now = A.up.state == UP_INSTALLING;
    float w = 230, x = PAGE_W - 40 - w;
    char line[256], fit[256];
    if (A.scr == SCR_MAIN && A.mouse_moved && hover(x, 20, w, 42)) A.focus = 3;
    if (button(now ? "Updating..." : "Update and restart", x, 20, w, 42, A.scr == SCR_MAIN && A.focus == 3, 0, !now)) {
        A.focus = 3;
        open_step(3);
    }
    snprintf(line, sizeof line, "New: %s", A.up.news);
    d_fit(line, 12, 560, fit, sizeof fit);
    d_text(fit, PAGE_W - 40, 74, 12, C_DIM, AL_RIGHT);
}

static void draw_footer(int scr) {
    float x = 40, y = PAGE_H - 46;
    if (scr == SCR_MAIN) {
        hint_btn(&x, y, "A", "Choose");
        hint_btn(&x, y, "<>", "Move");
        d_text("Or drop an image file on this window", PAGE_W - 40, y + 1, 13, C_FAINT, AL_RIGHT);
    } else if (scr == SCR_WORK) {
        hint_btn(&x, y, "B", "Stop");
    } else if (scr == SCR_RESULT || scr == SCR_CONFIRM) {
        hint_btn(&x, y, "A", "Choose");
        hint_btn(&x, y, "B", "Back");
    } else {
        hint_btn(&x, y, "A", "Choose");
        hint_btn(&x, y, "B", "Back");
    }
}

static void step_card(int i, float x, float y, float w, float h, const char *title, const char *l1, const char *l2,
                      const char *l3, Col l3c, int done, const char *btn, int btn_style, int enabled) {
    int focused = A.scr == SCR_MAIN && A.focus == i;
    if (A.scr == SCR_MAIN && A.mouse_moved && hover(x, y, w, h) && A.focus != i) { A.focus = i; focused = 1; }
    if (focused) d_glow(x, y, w, h, 22, 22, d_alpha(C_ACCENT, 60));
    d_round(x, y, w, h, 22, C_PANEL);
    d_round_border(x, y, w, h, 22, focused ? 2 : 1, focused ? C_ACCENT : C_PANEL2);
    float cx = x + w / 2, cy = y + 52;
    if (done) {
        d_circle(cx, cy, 28, C_ACCENT);
        check_mark(cx, cy, 26, 4.5f, C_ON_ACCENT);
    } else {
        d_circle(cx, cy, 28, C_PANEL2);
        char num[4];
        snprintf(num, sizeof num, "%d", i + 1);
        d_text(num, cx, cy - 15, 22, enabled ? C_TEXT : C_FAINT, AL_CENTER);
    }
    d_text(title, cx, y + 96, 14, C_DIM, AL_CENTER);
    char fit[256];
    d_fit(l1, 19, w - 28, fit, sizeof fit);
    d_text(fit, cx, y + 120, 19, enabled ? C_TEXT : C_FAINT, AL_CENTER);
    d_fit(l2, 13, w - 28, fit, sizeof fit);
    d_text(fit, cx, y + 150, 13, C_DIM, AL_CENTER);
    d_fit(l3, 13, w - 28, fit, sizeof fit);
    d_text(fit, cx, y + 170, 13, l3c, AL_CENTER);
    if (button(btn, x + 30, y + h - 74, w - 60, 48, focused, btn_style, enabled) || (clicked(x, y, w, h) && enabled)) {
        A.focus = i;
        open_step(i);
    }
}

static void draw_main(void) {
    draw_header();
    float w = 256, h = 310, gap = 36, x0 = (PAGE_W - 3 * w - 2 * gap) / 2, y = 128;
    char l1[256], l2[160], l3[160], sz[32];
    Col l3c = C_DIM;

    /* 1: what */
    if (A.src == SRC_MODEL) {
        pretty_model(A.model.model, l1, sizeof l1);
        snprintf(l2, sizeof l2, "Ember OS %s", A.model.tag);
        if (A.model.size) { human(A.model.size, sz, sizeof sz); snprintf(l3, sizeof l3, "%s download", sz); }
        else l3[0] = 0;
        if (!model_tested(A.model.model)) { snprintf(l3, sizeof l3, "Experimental"); l3c = C_ACCENT2; }
    } else if (A.src == SRC_FILE) {
        snprintf(l1, sizeof l1, "%s", base(A.file));
        if (A.file_isize) { human(A.file_isize, sz, sizeof sz); snprintf(l2, sizeof l2, "%s image, %s", A.file_kind, sz); }
        else snprintf(l2, sizeof l2, "%s image", A.file_kind);
        snprintf(l3, sizeof l3, "File on this computer");
    } else {
        snprintf(l1, sizeof l1, "Your device");
        snprintf(l2, sizeof l2, "The newest Ember OS for it,");
        snprintf(l3, sizeof l3, "or an image file you have");
    }
    step_card(0, x0, y, w, h, "EMBER OS FOR", l1, l2, l3, l3c, A.src != SRC_NONE, A.src ? "Change" : "Choose", 0, 1);

    /* 2: where */
    l3c = C_DIM;
    if (A.have_drive) {
        human(A.drive.size, sz, sizeof sz);
        snprintf(l1, sizeof l1, "%s  %s", sz, A.drive.name);
        snprintf(l2, sizeof l2, "%s", *A.drive.model ? A.drive.model : "Removable drive");
        if (A.drive.size > 300000000000ull) { snprintf(l3, sizeof l3, "Large drive: is this the card?"); l3c = C_ACCENT2; }
        else if (*A.drive.mounts) snprintf(l3, sizeof l3, "Open now; will be closed first");
        else snprintf(l3, sizeof l3, "%s", A.drive_auto ? "The only card plugged in" : "");
    } else {
        snprintf(l1, sizeof l1, A.ndrives ? "Choose a card" : "Put in a card");
        snprintf(l2, sizeof l2, A.ndrives ? "%d removable drive%s found" : "Use a card reader or USB stick",
                 A.ndrives, A.ndrives == 1 ? "" : "s");
        snprintf(l3, sizeof l3, "Only removable drives");
    }
    step_card(1, x0 + w + gap, y, w, h, "CARD", l1, l2, l3, l3c, A.have_drive, A.have_drive ? "Change" : "Choose", 0, 1);

    /* 3: go */
    int ready = A.src != SRC_NONE && A.have_drive;
    snprintf(l1, sizeof l1, ready ? "Ready" : "Flash");
    snprintf(l2, sizeof l2, A.src == SRC_MODEL ? "Downloads, writes, then" : "Writes the card, then");
    snprintf(l3, sizeof l3, A.verify ? "checks every byte" : "(checking is off)");
    step_card(2, x0 + 2 * (w + gap), y, w, h, "WRITE IT", l1, l2, l3, C_DIM, 0, "Flash!", 1, ready);

    /* the path between the steps */
    for (int i = 0; i < 2; i++) {
        float lx = x0 + (i + 1) * w + i * gap + 6, ly = y + 52;
        int lit = i == 0 ? A.src != SRC_NONE : A.have_drive;
        d_line(lx, ly, lx + gap - 12, ly, 3, lit ? C_ACCENT : C_PANEL2);
    }
    if (A.scr == SCR_MAIN) draw_footer(SCR_MAIN);
}

static void list_frame(const char *title, const char *sub, float *x, float *y, float *w, float *h) {
    d_rect(0, 0, PAGE_W, PAGE_H, (Col){8, 6, 10, 200});
    *x = 130; *y = 46; *w = PAGE_W - 260; *h = PAGE_H - 120;
    d_glow(*x, *y, *w, *h, 24, 30, (Col){0, 0, 0, 160});
    d_round(*x, *y, *w, *h, 24, C_PANEL);
    d_round_border(*x, *y, *w, *h, 24, 1, C_PANEL2);
    d_text(title, *x + 30, *y + 24, 22, C_TEXT, AL_LEFT);
    char fit[PATH_MAX];
    d_fit(sub, 13, *w - 60, fit, sizeof fit);
    d_text(fit, *x + 31, *y + 56, 13, C_DIM, AL_LEFT);
    if (button("Back", *x + *w - 110, *y + 22, 84, 36, 0, 0, 1)) action(A_BACK);
}

/* draws a scrolling list; row(i, x, y, w, h, selected) draws one row */
static void list_rows(float x, float y, float w, float h, int n, void (*row)(int, float, float, float, float, int)) {
    const float rh = 58;
    float end = fmaxf(n * rh - 6 - h, 0), dt = (float)fmin(A.t - A.glide_at, 0.05);
    A.glide_at = A.t;
    A.lx = x; A.ly = y; A.lw = w; A.lh = h;
    if (A.wheel != 0 && hover(x, y, w, h)) {
        A.pos -= A.wheel * rh;
        A.wheel = 0;
        A.vel = 0;
    }
    A.pos += A.vel * dt;
    A.vel *= expf(-3.5f * dt);
    if (fabsf(A.vel) < 20) A.vel = 0;
    if (A.reveal) {
        A.reveal = 0;
        A.pos = fminf(A.pos, A.sel * rh);
        A.pos = fmaxf(A.pos, A.sel * rh + rh - 6 - h);
    }
    if (A.pos > end) { A.pos = end; A.vel = 0; }
    if (A.pos < 0) { A.pos = 0; A.vel = 0; }
    int pressed = A.fin.down && !A.fin.moved && !A.fin.caught && A.t - A.fin.since > 0.06;
    int tapped = A.click && A.click_y >= y && A.click_y < y + h, chosen = -1;
    d_clip(x - 2, y - 1, w + 4, h + 1);
    for (int i = (int)(A.pos / rh); i < n && i * rh - A.pos < h; i++) {
        float ry = y + i * rh - A.pos;
        if (A.mouse_moved && hover(x, y, w, h) && hover(x, ry, w, rh - 4)) A.sel = i;
        if (pressed && A.fin.x0 >= x && A.fin.x0 < x + w && A.fin.y0 >= fmaxf(y, ry) &&
            A.fin.y0 < fminf(y + h, ry + rh - 6)) A.sel = i;
        int sel = i == A.sel;
        if (sel) {
            d_round(x, ry, w, rh - 6, 14, d_mix(C_PANEL2, C_ACCENT, 0.12f));
            d_round_border(x, ry, w, rh - 6, 14, 2, C_ACCENT);
        }
        row(i, x + 16, ry, w - 32, rh - 6, sel);
        if (tapped && clicked(x, ry, w, rh - 6)) chosen = i;
    }
    d_clip_off();
    if (end > 0) {   /* scroll bar */
        float bh = h * h / (end + h), by = y + (h - bh) * A.pos / end;
        d_round(x + w + 5, by, 5, bh, 2.5f, A.vel != 0 || A.fin.scrolls ? C_DIM : C_PANEL2);
    }
    if (chosen >= 0) { A.sel = chosen; list_ok(chosen); }
}

static job_models M;

static void os_row(int i, float x, float y, float w, float h, int sel) {
    (void)h;
    char name[128], sz[32];
    int nm = M.state == 1 ? M.n : 0;
    if (M.state == 1 && i < nm) {
        pretty_model(M.m[i].model, name, sizeof name);
        d_text(name, x, y + 8, 17, C_TEXT, AL_LEFT);
        d_text(M.m[i].file, x, y + 30, 12, C_DIM, AL_LEFT);
        if (M.m[i].size) { human(M.m[i].size, sz, sizeof sz); d_text(sz, x + w, y + 10, 13, C_DIM, AL_RIGHT); }
        if (!model_tested(M.m[i].model)) d_text("Experimental", x + w, y + 30, 12, C_ACCENT2, AL_RIGHT);
        else d_text("Tested", x + w, y + 30, 12, C_GOOD, AL_RIGHT);
    } else if (M.state == -1 && i == 0) {
        d_text("Try again", x, y + 8, 17, C_TEXT, AL_LEFT);
        d_text("Look for the newest release on GitHub again", x, y + 30, 12, C_DIM, AL_LEFT);
    } else {
        d_text("Image file on this computer...", x, y + 8, 17, sel ? C_TEXT : C_ACCENT2, AL_LEFT);
        d_text(".img, .img.xz, .img.gz or .iso, for example one you downloaded", x, y + 30, 12, C_DIM, AL_LEFT);
    }
}

static void draw_os(void) {
    float x, y, w, h;
    job_models_get(&M);
    const char *sub = M.state == 1 ? "The newest Ember OS release, downloaded from GitHub and checked"
                      : M.state == 0 ? "Looking for the newest release on GitHub..." : M.err;
    char subb[300];
    if (M.state == 1) snprintf(subb, sizeof subb, "Ember OS %s, downloaded from GitHub and checked before writing", M.m[0].tag);
    else snprintf(subb, sizeof subb, "%s", sub);
    list_frame("Which device is it for?", subb, &x, &y, &w, &h);
    float ly = y + 92;
    if (M.state == 0) {
        spinner(x + 46, ly + 26, 13, 4, C_ACCENT);
        d_text("Getting the list of devices...", x + 74, ly + 16, 15, C_DIM, AL_LEFT);
        ly += 60;
        /* only the file row while loading */
        int n = 1;
        if (A.sel > 0) A.sel = 0;
        list_rows(x + 14, ly, w - 28, h - (ly - y) - 20, n, os_row);
        return;
    }
    list_rows(x + 14, ly, w - 28, h - (ly - y) - 20, list_count(), os_row);
}

static void file_row(int i, float x, float y, float w, float h, int sel) {
    (void)h; (void)sel;
    fentry *f = &A.files[i];
    char fit[300], sz[32];
    if (!strcmp(f->name, "..")) {
        d_text(is_root(A.dir) ? "Other drives" : "Up one folder", x, y + 16, 16, C_DIM, AL_LEFT);
        return;
    }
    d_fit(f->name, 16, w - 140, fit, sizeof fit);
    if (f->dir) {
        d_round(x, y + 16, 22, 16, 3, C_DIM);
        d_round(x, y + 12, 10, 6, 2, C_DIM);
        d_text(fit, x + 34, y + 15, 16, C_TEXT, AL_LEFT);
    } else {
        d_round(x + 3, y + 10, 16, 22, 3, C_ACCENT);
        d_text(fit, x + 34, y + 15, 16, C_TEXT, AL_LEFT);
        human(f->size, sz, sizeof sz);
        d_text(sz, x + w, y + 17, 13, C_DIM, AL_RIGHT);
    }
}

static void draw_files(void) {
    float x, y, w, h;
    list_frame("Choose an image file", *A.dir ? A.dir : "This PC", &x, &y, &w, &h);
    float ly = y + 92;
    if (A.nfiles == 0 || (A.nfiles == 1 && !strcmp(A.files[0].name, "..")))
        d_text("No .img, .img.xz, .img.gz or .iso files in this folder", x + w / 2, ly + 160, 15, C_DIM, AL_CENTER);
    list_rows(x + 14, ly, w - 28, h - (ly - y) - 20, A.nfiles, file_row);
}

static void drive_row(int i, float x, float y, float w, float h, int sel) {
    (void)h; (void)sel;
    ef_drive *d = &A.drives[i];
    char t[300], sz[32];
    int small = drive_too_small(d);
    Col c = small ? C_FAINT : C_TEXT;
    /* a little card */
    d_round(x, y + 9, 26, 32, 4, small ? C_PANEL2 : C_ACCENT2);
    d_rect(x + 4, y + 9, 4, 8, C_PANEL);
    d_rect(x + 11, y + 9, 4, 8, C_PANEL);
    d_rect(x + 18, y + 9, 4, 8, C_PANEL);
    if (d->size) human(d->size, sz, sizeof sz); else snprintf(sz, sizeof sz, "Empty");
    snprintf(t, sizeof t, "%s  %s", sz, *d->model ? d->model : "Removable drive");
    char fit[300];
    d_fit(t, 17, w - 200, fit, sizeof fit);
    d_text(fit, x + 42, y + 7, 17, c, AL_LEFT);
    snprintf(t, sizeof t, "%s  (%s)%s%s", d->path, d->bus, *d->mounts ? "   open: " : "", d->mounts);
    d_fit(t, 12, w - 200, fit, sizeof fit);
    d_text(fit, x + 42, y + 30, 12, C_DIM, AL_LEFT);
    const char *tag = !d->size ? "No card in it" : small ? "Too small" : d->readonly ? "Write-protected?"
                      : d->size > 300000000000ull ? "Large: is it a card?" : "";
    d_text(tag, x + w, y + 18, 13, small || !d->size ? C_FAINT : C_ACCENT2, AL_RIGHT);
}

static void draw_drive(void) {
    float x, y, w, h;
    refresh_drives(0);
    list_frame("Which card?", "Removable drives only: the disks your computer runs from never show up here",
               &x, &y, &w, &h);
    float ly = y + 92;
    if (!A.ndrives) {
        spinner(x + w / 2, ly + 120, 22, 5, C_ACCENT);
        d_text("Put a microSD card in a card reader, or plug in a USB drive", x + w / 2, ly + 170, 16, C_TEXT, AL_CENTER);
        d_text("It shows up here by itself", x + w / 2, ly + 196, 13, C_DIM, AL_CENTER);
        return;
    }
    list_rows(x + 14, ly, w - 28, h - (ly - y) - 20, A.ndrives, drive_row);
}

static void draw_confirm(void) {
    d_rect(0, 0, PAGE_W, PAGE_H, (Col){8, 6, 10, 210});
    float w = 560, h = 270, x = (PAGE_W - w) / 2, y = (PAGE_H - h) / 2 - 10;
    d_glow(x, y, w, h, 24, 30, (Col){0, 0, 0, 160});
    d_round(x, y, w, h, 24, C_PANEL);
    d_round_border(x, y, w, h, 24, 1, C_PANEL2);
    char sz[32], name[128], t[600];
    human(A.drive.size, sz, sizeof sz);
    source_name(name, sizeof name);
    snprintf(t, sizeof t, "Erase %s?", A.drive.name);
    d_text(t, x + 32, y + 28, 24, C_TEXT, AL_LEFT);
    snprintf(t, sizeof t, "Everything on %s (%s, %s) will be erased and replaced with %s%s.",
             A.drive.path, *A.drive.model ? A.drive.model : "removable drive", sz,
             A.src == SRC_MODEL ? "Ember OS for " : "", name);
    float th = d_text_wrap(t, x + 32, y + 74, w - 64, 15, C_TEXT, AL_LEFT);
    float ny = y + 80 + th;
    if (A.drive.size > 300000000000ull) {
        d_text_wrap("This drive is bigger than most cards. Make sure it's the card and not a backup disk.",
                    x + 32, ny, w - 64, 13, C_ACCENT2, AL_LEFT);
    } else if (*A.drive.mounts) {
        snprintf(t, sizeof t, "It's open right now (%s). It will be closed first.", A.drive.mounts);
        d_text_wrap(t, x + 32, ny, w - 64, 13, C_DIM, AL_LEFT);
    } else if (!ef_is_admin()) d_text("Your computer will ask for your password to write it.", x + 32, ny, 13, C_DIM, AL_LEFT);
    float bw = 200, by = y + h - 74;
    if (A.mouse_moved) {
        if (hover(x + 32, by, bw, 48)) A.cfocus = 0;
        if (hover(x + w - 32 - bw, by, bw, 48)) A.cfocus = 1;
    }
    if (button("Cancel", x + 32, by, bw, 48, A.cfocus == 0, 0, 1)) A.scr = SCR_MAIN;
    if (button("Erase and flash", x + w - 32 - bw, by, bw, 48, A.cfocus == 1, 1, 1)) start_flash();
}

static const char *stage_name(job_stage s) {
    switch (s) {
    case JOB_DOWNLOAD: return "Downloading";
    case JOB_CHECK: return A.src == SRC_MODEL ? "Checking the download" : "Checking the image";
    case JOB_AUTH: return "Waiting for your password";
    case JOB_WRITE: return "Writing";
    case JOB_SYNC: return "Finishing";
    case JOB_VERIFY: return "Checking the card";
    default: return "";
    }
}

static void draw_work(void) {
    job_status s;
    job_get(&s);
    if (s.stage == JOB_DONE || s.stage == JOB_FAILED || s.stage == JOB_CANCELLED) {
        if (!job_busy()) { A.scr = SCR_RESULT; A.rfocus = s.stage == JOB_FAILED ? 1 : 0; return; }
    }
    draw_header();
    float cx = PAGE_W / 2, cy = 246, r = 104;
    int known = s.total > 0 && (s.stage == JOB_DOWNLOAD || s.stage == JOB_CHECK || s.stage == JOB_WRITE ||
                                s.stage == JOB_VERIFY);
    float frac = known ? (float)((double)s.done / (double)s.total) : 0;
    if (frac > 1) frac = 1;
    Col ring = s.stage == JOB_VERIFY ? C_GOOD : s.stage == JOB_DOWNLOAD || s.stage == JOB_CHECK ? C_ACCENT2 : C_ACCENT;
    if (known) {
        d_glow(cx - r, cy - r, 2 * r, 2 * r, r, 26, d_alpha(ring, 40));
        d_arc(cx, cy, r, 12, 0, 2 * (float)M_PI, C_PANEL2);
        if (frac > 0.002f) d_arc(cx, cy, r, 12, 0, frac * 2 * (float)M_PI, ring);
        char pct[16];
        snprintf(pct, sizeof pct, "%d%%", (int)(frac * 100));
        d_text(pct, cx, cy - 30, 44, C_TEXT, AL_CENTER);
    } else {
        spinner(cx, cy, r, 12, ring);
        if (s.stage == JOB_AUTH) {
            /* a padlock */
            d_arc(cx, cy - 16, 16, 6, -1.57f, 1.57f, C_DIM);
            d_line(cx - 16, cy - 16, cx - 16, cy - 4, 6, C_DIM);
            d_line(cx + 16, cy - 16, cx + 16, cy - 4, 6, C_DIM);
            d_round(cx - 26, cy - 6, 52, 40, 8, C_DIM);
        }
    }
    char t[300], a[32], b[32];
    snprintf(t, sizeof t, "%s", stage_name(s.stage));
    if (s.stage == JOB_WRITE) snprintf(t, sizeof t, "Writing to %s", A.drive.name);
    d_text(t, cx, cy + r + 30, 22, C_TEXT, AL_CENTER);

    /* the line under it */
    double el = job_now() - s.stage_start;
    t[0] = 0;
    if (s.stage == JOB_AUTH) snprintf(t, sizeof t, "Your computer is asking for permission to write to the card");
    else if (s.stage == JOB_SYNC) snprintf(t, sizeof t, "Making sure everything is really on the card");
    else if (s.stage == JOB_DOWNLOAD || s.stage == JOB_WRITE || s.stage == JOB_VERIFY || s.stage == JOB_CHECK) {
        uint64_t amount = s.stage == JOB_WRITE ? s.written : s.done;
        human(amount, a, sizeof a);
        int n = 0;
        /* while writing, done/total is the image when its size is known (then done is what was written) */
        if (s.total && (s.stage != JOB_WRITE || s.done == s.written)) {
            human(s.total, b, sizeof b);
            n = snprintf(t, sizeof t, "%s of %s", a, b);
        }
        else n = snprintf(t, sizeof t, "%s", a);
        if (el > 1 && amount) {
            n += snprintf(t + n, sizeof t - (size_t)n, "   %.1f MB/s", amount / el / 1e6);
            if (frac > 0.01f && frac < 1) {
                int left = (int)(el * (1 - frac) / frac);
                snprintf(t + n, sizeof t - (size_t)n, "   %d:%02d left", left / 60, left % 60);
            }
        }
    }
    d_text(t, cx, cy + r + 62, 14, C_DIM, AL_CENTER);

    /* the steps */
    const char *steps[4];
    job_stage at[4];
    int ns = 0;
    if (A.src == SRC_MODEL) { steps[ns] = "Download"; at[ns++] = JOB_DOWNLOAD; }
    else { steps[ns] = "Check image"; at[ns++] = JOB_CHECK; }
    steps[ns] = "Write"; at[ns++] = JOB_WRITE;
    if (A.verify) { steps[ns] = "Check card"; at[ns++] = JOB_VERIFY; }
    float sw = 150, sx = cx - (ns * sw) / 2, sy = cy + r + 100;
    for (int i = 0; i < ns; i++) {
        job_stage cur = s.stage == JOB_AUTH || s.stage == JOB_SYNC ? JOB_WRITE : s.stage;
        if (A.src == SRC_MODEL && cur == JOB_CHECK) cur = JOB_DOWNLOAD;
        int state = cur > at[i] ? 2 : cur == at[i] ? 1 : 0;   /* 2 done, 1 now, 0 later */
        if (s.stage == JOB_SYNC && at[i] == JOB_WRITE) state = 1;
        float px = sx + i * sw + sw / 2;
        Col c = state == 2 ? C_ACCENT : state == 1 ? C_TEXT : C_FAINT;
        if (state == 2) { d_circle(px - d_text_w(steps[i], 13) / 2 - 14, sy + 9, 8, C_ACCENT);
                          check_mark(px - d_text_w(steps[i], 13) / 2 - 14, sy + 9, 9, 2.2f, C_ON_ACCENT); }
        else d_circle(px - d_text_w(steps[i], 13) / 2 - 14, sy + 9, 5, state ? C_ACCENT : C_PANEL2);
        d_text(steps[i], px, sy, 13, c, AL_CENTER);
    }

    int armed = A.t < A.cancel_armed;
    if (button(armed ? "Press again to stop" : "Stop", cx - 110, PAGE_H - 108, 220, 46, armed, armed ? 2 : 0,
               s.stage != JOB_SYNC))
        action(A_BACK);
    if (armed && (s.stage == JOB_WRITE || s.stage == JOB_AUTH))
        d_text("The card won't start if writing is stopped", cx, PAGE_H - 52, 12, C_ACCENT2, AL_CENTER);
}

static void draw_result(void) {
    job_status s;
    job_get(&s);
    draw_header();
    float cx = PAGE_W / 2, cy = 210;
    char t[700], a[32], name[128];
    source_name(name, sizeof name);
    if (s.stage == JOB_DONE) {
        d_glow(cx - 64, cy - 64, 128, 128, 64, 30, d_alpha(C_GOOD, 70));
        d_circle(cx, cy, 64, C_GOOD);
        check_mark(cx, cy, 60, 9, (Col){16, 40, 20, 255});
        d_text("Done!", cx, cy + 88, 30, C_TEXT, AL_CENTER);
        if (A.src == SRC_MODEL)
            snprintf(t, sizeof t, "Ember OS for %s is on the card. You can take it out and put it in your device.", name);
        else snprintf(t, sizeof t, "%s is on the card. You can take it out now.", name);
        d_text_wrap(t, cx - 300, cy + 132, 600, 15, C_TEXT, AL_CENTER);
        human(s.written, a, sizeof a);
        int secs = (int)(s.end - s.start);
        snprintf(t, sizeof t, "Wrote %s in %d:%02d%s", a, secs / 60, secs % 60,
                 s.verified ? " and checked every byte" : " (not checked afterwards)");
        d_text(t, cx, cy + 186, 13, C_DIM, AL_CENTER);
        if (A.mouse_moved) {
            if (hover(cx - 230, PAGE_H - 130, 220, 50)) A.rfocus = 0;
            if (hover(cx + 10, PAGE_H - 130, 220, 50)) A.rfocus = 1;
        }
        if (button("Flash another card", cx - 230, PAGE_H - 130, 220, 50, A.rfocus == 0, 0, 1)) { A.rfocus = 0; action(A_OK); }
        if (button("Quit", cx + 10, PAGE_H - 130, 220, 50, A.rfocus == 1, 1, 1)) { A.rfocus = 1; action(A_OK); }
    } else {
        int failed = s.stage == JOB_FAILED;
        Col c = failed ? C_BAD : C_ACCENT2;
        d_glow(cx - 64, cy - 64, 128, 128, 64, 30, d_alpha(c, 60));
        d_circle(cx, cy, 64, c);
        d_line(cx, cy - 32, cx, cy + 10, 11, C_BG);
        d_circle(cx, cy + 30, 7, C_BG);
        d_text(failed ? "That didn't work" : "Stopped", cx, cy + 88, 30, C_TEXT, AL_CENTER);
        const char *msg = s.err[0] ? s.err : "Something went wrong";
        if (!failed && !strncasecmp(msg, "stopped: ", 9)) {   /* the title already says so */
            snprintf(t, sizeof t, "%c%s. Flash it again to use it.", toupper((unsigned char)msg[9]), msg + 10);
        } else snprintf(t, sizeof t, "%s.", msg);
        d_text_wrap(t, cx - 320, cy + 132, 640, 15, C_TEXT, AL_CENTER);
        if (A.mouse_moved) {
            if (hover(cx - 230, PAGE_H - 130, 220, 50)) A.rfocus = 0;
            if (failed && hover(cx + 10, PAGE_H - 130, 220, 50)) A.rfocus = 1;
        }
        if (failed) {
            if (button("Back", cx - 230, PAGE_H - 130, 220, 50, A.rfocus == 0, 0, 1)) { A.rfocus = 0; action(A_OK); }
            if (button("Try again", cx + 10, PAGE_H - 130, 220, 50, A.rfocus == 1, 1, 1)) { A.rfocus = 1; action(A_OK); }
        } else if (button("Back", cx - 110, PAGE_H - 130, 220, 50, 1, 0, 1)) { A.rfocus = 0; action(A_OK); }
    }
    draw_footer(SCR_RESULT);
}

/* the main page, under a list or dialog: shown, but the mouse goes to what's on top */
static void draw_behind(void) {
    A.behind = 1;
    draw_main();
    A.behind = 0;
}

static void draw(void) {
    A.lw = 0;
    switch (A.scr) {
    case SCR_MAIN: refresh_drives(0); draw_main(); break;
    case SCR_OS: draw_behind(); draw_os(); draw_footer(SCR_OS); break;
    case SCR_FILES: draw_behind(); draw_files(); draw_footer(SCR_FILES); break;
    case SCR_DRIVE: draw_behind(); draw_drive(); draw_footer(SCR_DRIVE); break;
    case SCR_CONFIRM: draw_behind(); draw_confirm(); draw_footer(SCR_CONFIRM); break;
    case SCR_WORK: draw_work(); draw_footer(SCR_WORK); break;
    case SCR_RESULT: draw_result(); break;
    }
    if (A.t < A.toast_until) {
        float w = d_text_w(A.toast, 14) + 48;
        float x = (PAGE_W - w) / 2, y = PAGE_H - 100;
        d_round(x, y, w, 40, 20, C_PANEL2);
        d_text(A.toast, PAGE_W / 2, y + 11, 14, C_TEXT, AL_CENTER);
    }
    if (A.t < A.quit_armed) {
        const char *q = "Writing isn't finished. Close again to stop it and quit (the card won't start).";
        float w = d_text_w(q, 14) + 48, x = (PAGE_W - w) / 2;
        d_round(x, 16, w, 40, 20, C_BAD);
        d_text(q, PAGE_W / 2, 27, 14, C_TEXT, AL_CENTER);
    }
}

/* ---------- finding our files ---------- */

static int exists(const char *p) { return access(p, R_OK) == 0; }

static int find_data(const char *const *rel, char *out, size_t n) {
    char self[PATH_MAX];
    if (ef_self_path(self, sizeof self) == 0) {
        char *s = strrchr(self, '/');
        if (s) *s = 0;
        for (int i = 0; rel[i]; i++) {
            if (rel[i][0] == '/') snprintf(out, n, "%s", rel[i]);
            else snprintf(out, n, "%s/%s", self, rel[i]);
            if (exists(out)) return 0;
        }
    }
    return -1;
}

/* ---------- input ---------- */

/* Fingers are read here, not as the mouse SDL can make of them: a mouse clicks
 * when it is pressed, so a swipe would choose the row it started on. */
static void finger(const SDL_TouchFingerEvent *f, SDL_Window *win) {
    /* a laptop's touchpad reports fingers too (macOS); there they move the pointer */
    if (f->touchId == SDL_MOUSE_TOUCHID || SDL_GetTouchDeviceType(f->touchId) != SDL_TOUCH_DEVICE_DIRECT) return;
    int ww, wh;
    float x, y;
    SDL_GetWindowSize(win, &ww, &wh);
    d_to_page((int)(f->x * ww), (int)(f->y * wh), &x, &y);
    if (f->type == SDL_FINGERDOWN) {
        if (A.fin.down) return;                 /* one finger at a time */
        memset(&A.fin, 0, sizeof A.fin);
        A.fin.down = 1;
        A.fin.dev = f->touchId;
        A.fin.id = f->fingerId;
        A.fin.x0 = x;
        A.fin.y0 = A.fin.y = y;
        A.fin.at = f->timestamp;
        A.fin.since = A.t;
        A.fin.caught = A.vel != 0;
        A.vel = 0;
        A.mouse_moved = 0;
        A.mx = A.my = -1;                       /* the pointer is not on anything */
        return;
    }
    if (!A.fin.down || f->touchId != A.fin.dev || f->fingerId != A.fin.id) return;
    if (f->type == SDL_FINGERMOTION) {
        if (!A.fin.moved) {
            if (hypotf(x - A.fin.x0, y - A.fin.y0) < 9) return;
            A.fin.moved = 1;
            A.fin.scrolls = A.lw > 0 && A.fin.x0 >= A.lx && A.fin.x0 < A.lx + A.lw + 16 &&
                            A.fin.y0 >= A.ly && A.fin.y0 < A.ly + A.lh;
        }
        float dy = A.fin.y - y, ms = (float)(f->timestamp - A.fin.at);
        A.fin.y = y;
        if (ms > 0) {
            A.fin.v = 0.4f * A.fin.v + 0.6f * dy * 1000 / ms;
            A.fin.at = f->timestamp;
        }
        if (A.fin.scrolls) A.pos += dy;
        return;
    }
    /* lifted */
    if (A.fin.scrolls && f->timestamp - A.fin.at < 80) A.vel = fmaxf(-3500, fminf(3500, A.fin.v));
    if (!A.fin.moved && !A.fin.caught) { A.click = 1; A.click_x = A.fin.x0; A.click_y = A.fin.y0; }
    A.fin.down = A.fin.scrolls = 0;
}

typedef struct { int dir; double next; } repeat;

static int stick_dir(SDL_GameController *c) {
    int x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
    int y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
    const int dz = 16000;
    if (abs(x) > abs(y)) return x < -dz ? A_LEFT : x > dz ? A_RIGHT : A_NONE;
    return y < -dz ? A_UP : y > dz ? A_DOWN : A_NONE;
}

/* ---------- the size of the window on high-resolution screens ---------- */

/* before SDL starts: have the window measured in the desktop's own units,
 * and drawn with all of the screen's pixels */
static void scale_hints(void) {
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_SCALING, "1");
#ifdef __linux__
    /* the menu entry's name, so the desktop shows our icon */
    setenv("SDL_VIDEO_WAYLAND_WMCLASS", "ember-flasher", 0);
    setenv("SDL_VIDEO_X11_WMCLASS", "ember-flasher", 0);
    /* SDL would pick X11, which Wayland desktops enlarge into a blur or leave
     * tiny. GNOME draws no title bar for Wayland windows: that takes libdecor. */
    const char *desk = getenv("XDG_CURRENT_DESKTOP");
    if (desk && strstr(desk, "GNOME")) {
        void *so = SDL_LoadObject("libdecor-0.so.0");
        if (!so) return;
        SDL_UnloadObject(so);
    }
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "wayland,x11");
#endif
}

#ifdef __linux__
/* the scale set in the desktop's settings, which X11 programs find in the
 * Xft.dpi resource (96 is 100%); 0 when it isn't set */
static float x11_setting(void) {
    void *so = SDL_LoadObject("libX11.so.6");
    if (!so) return 0;
    void *(*open_display)(const char *) = (void *(*)(const char *))SDL_LoadFunction(so, "XOpenDisplay");
    char *(*get_default)(void *, const char *, const char *) =
        (char *(*)(void *, const char *, const char *))SDL_LoadFunction(so, "XGetDefault");
    int (*close_display)(void *) = (int (*)(void *))SDL_LoadFunction(so, "XCloseDisplay");
    float dpi = 0;
    void *d = open_display && get_default && close_display ? open_display(NULL) : NULL;
    if (d) {
        const char *v = get_default(d, "Xft", "dpi");
        if (v) dpi = (float)SDL_atof(v);
        close_display(d);
    }
    SDL_UnloadObject(so);
    return dpi / 96;
}
#endif

/* how much bigger than 960x600 to open the window. Only X11 leaves this to
 * us: the others already count in units that follow the display's scale. */
static float window_scale(void) {
    float s = 0;
#ifdef __linux__
    const char *drv = SDL_GetCurrentVideoDriver();
    if (!drv || strcmp(drv, "x11")) return 1;
    s = x11_setting();
    /* else by the screen's size; laptops of ordinary sharpness have about 140 dots an inch */
    float dpi;
    if (s <= 0 && SDL_GetDisplayDPI(0, &dpi, NULL, NULL) == 0) s = dpi / 140;
#endif
    if (!(s > 1)) s = 1;
    if (s > 4) s = 4;
    SDL_Rect r;
    if (SDL_GetDisplayUsableBounds(0, &r) == 0 && r.w > 0 && r.h > 0) {
        float most = fminf(r.w * 0.9f / PAGE_W, r.h * 0.9f / PAGE_H);
        if (s > most) s = fmaxf(most, 1);
    }
    return s;
}

int main(int argc, char **argv) {
    const char *start_file = NULL, *start_model = NULL;
    int updated = 0;       /* started by the version before this one */
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--allow-loop")) A.flags |= EF_ALLOW_LOOP;
        else if (!strcmp(argv[i], "--no-verify")) A.verify = 0;
        else if (!strcmp(argv[i], "--updated")) updated = 1;
        else if (!strcmp(argv[i], "--model") && i + 1 < argc) start_model = argv[++i];
        else if (!strcmp(argv[i], "--version")) { printf("ember-flasher-gui %s (version %d)\n", EF_VERSION, EF_BUILD); return 0; }
        else if (!strcmp(argv[i], "-h") || !strcmp(argv[i], "--help")) {
            printf("ember-flasher-gui [IMAGE] [--model NAME] [--no-verify] [--allow-loop]\n");
            return 0;
        } else start_file = argv[i];
    }
    SDL_SetHint(SDL_HINT_APP_NAME, "Ember Flasher");
    SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");   /* see finger() */
    scale_hints();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS)) {
        fprintf(stderr, "Can't open a window: %s\n", SDL_GetError());
        return 1;
    }
    float scale = window_scale();
    int winw = (int)(PAGE_W * scale), winh = (int)(PAGE_H * scale);
    SDL_Window *win = SDL_CreateWindow("Ember Flasher", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, winw, winh,
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!win) { fprintf(stderr, "Can't open a window: %s\n", SDL_GetError()); return 1; }
    SDL_SetWindowMinimumSize(win, winw * 3 / 4, winh * 3 / 4);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "Can't draw: %s\n", SDL_GetError()); return 1; }

    /* next to the program (Linux and Windows downloads), in the Mac app's
     * Resources, installed (make install-gui), or in the source tree */
    static const char *const fonts[] = {
        "DejaVuSans-Bold.ttf", "../Resources/DejaVuSans-Bold.ttf",
        "../share/ember-flasher/DejaVuSans-Bold.ttf", "../launcher/fonts/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
        "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf", "/usr/share/fonts/noto/NotoSans-Bold.ttf", NULL};
    static const char *const logos[] = {
        "ember-mark.bmp", "../Resources/ember-mark.bmp", "../share/ember-flasher/ember-mark.bmp",
        "data/ember-mark.bmp", NULL};
    char font[PATH_MAX], logo[PATH_MAX];
    if (find_data(fonts, font, sizeof font)) { fprintf(stderr, "Can't find the DejaVu Sans Bold font\n"); return 1; }
    int have_logo = find_data(logos, logo, sizeof logo) == 0;
    if (d_init(ren, font, have_logo ? logo : NULL)) { fprintf(stderr, "Can't load %s\n", font); return 1; }
    if (have_logo) {
        SDL_Surface *ic = SDL_LoadBMP(logo);
        if (ic) { SDL_SetWindowIcon(win, ic); SDL_FreeSurface(ic); }
    }
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);

    job_models_fetch();
    update_start();
    if (start_file) use_file(start_file);
    if (start_model) {
        snprintf(A.model.model, sizeof A.model.model, "%s", start_model);
        A.src = SRC_MODEL;
    }
    A.t = job_now();
    refresh_drives(1);
    A.focus = A.src ? 1 : 0;

    repeat rp = {0, 0};
    SDL_GameController *pad = NULL;
    while (!A.quit) {
        A.t = job_now();
        int was = A.up.state;
        update_get(&A.up);
        if (A.up.state == UP_STARTED) break;
        if (A.up.state == UP_FAILED && was != UP_FAILED) {
            A.focus = 0;
            toast(A.up.err);
        }
        SDL_Event e;
        int act;
        while (SDL_PollEvent(&e)) {
            act = A_NONE;
            switch (e.type) {
            case SDL_QUIT:
                if (job_busy()) {
                    if (A.t < A.quit_armed) { job_cancel(); A.quit = 2; }
                    else A.quit_armed = A.t + 5;
                } else A.quit = 1;
                break;
            case SDL_KEYDOWN:
                switch (e.key.keysym.sym) {
                case SDLK_UP: act = A_UP; break;
                case SDLK_DOWN: act = A_DOWN; break;
                case SDLK_LEFT: act = A_LEFT; break;
                case SDLK_RIGHT: act = A_RIGHT; break;
                case SDLK_TAB: act = (e.key.keysym.mod & KMOD_SHIFT) ? A_LEFT : A_RIGHT; break;
                case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: act = A_OK; break;
                case SDLK_ESCAPE: case SDLK_BACKSPACE: act = A_BACK; break;
                case SDLK_PAGEUP: act = A_LEFT; break;
                case SDLK_PAGEDOWN: act = A_RIGHT; break;
                }
                if (act) A.mouse_moved = 0;
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (!pad) pad = SDL_GameControllerOpen(e.cdevice.which);
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (pad && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad))) {
                    SDL_GameControllerClose(pad);
                    pad = NULL;
                }
                break;
            case SDL_CONTROLLERBUTTONDOWN:
                switch (e.cbutton.button) {
                case SDL_CONTROLLER_BUTTON_A: act = A_OK; break;
                case SDL_CONTROLLER_BUTTON_B: act = A_BACK; break;
                case SDL_CONTROLLER_BUTTON_DPAD_UP: act = A_UP; break;
                case SDL_CONTROLLER_BUTTON_DPAD_DOWN: act = A_DOWN; break;
                case SDL_CONTROLLER_BUTTON_DPAD_LEFT: act = A_LEFT; break;
                case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: act = A_RIGHT; break;
                case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: act = A_LEFT; break;
                case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: act = A_RIGHT; break;
                }
                if (act >= A_UP && act <= A_RIGHT) { rp.dir = act; rp.next = A.t + 0.42; }
                if (act) A.mouse_moved = 0;
                break;
            case SDL_CONTROLLERBUTTONUP:
                rp.dir = 0;
                break;
            case SDL_MOUSEMOTION:
                d_to_page(e.motion.x, e.motion.y, &A.mx, &A.my);
                A.mouse_moved = 1;
                break;
            case SDL_MOUSEBUTTONDOWN:
                d_to_page(e.button.x, e.button.y, &A.mx, &A.my);
                A.mouse_moved = 1;
                if (e.button.button == SDL_BUTTON_LEFT) { A.click = 1; A.click_x = A.mx; A.click_y = A.my; }
                else if (e.button.button == SDL_BUTTON_X1 || e.button.button == SDL_BUTTON_RIGHT) act = A_BACK;
                break;
            case SDL_MOUSEWHEEL:
                d_pointer(&A.mx, &A.my);        /* it may not have moved since a tap */
#if SDL_VERSION_ATLEAST(2, 0, 18)
                A.wheel += e.wheel.preciseY;    /* touchpads scroll in small steps */
#else
                A.wheel += (float)e.wheel.y;
#endif
                break;
            case SDL_FINGERDOWN: case SDL_FINGERMOTION: case SDL_FINGERUP:
                finger(&e.tfinger, win);
                break;
            case SDL_DROPFILE:
                if (A.scr != SCR_WORK && A.scr != SCR_RESULT && !job_busy()) {
                    if (!use_file(e.drop.file)) { A.scr = SCR_MAIN; A.focus = A.have_drive ? 2 : 1; }
                } else toast("Wait until this card is finished");
                SDL_free(e.drop.file);
                break;
            }
            if (act) action(act);
        }
        /* held d-pad and the stick repeat */
        int sd = pad ? stick_dir(pad) : A_NONE;
        if (sd && sd != rp.dir && !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP) &&
            !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN) &&
            !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) &&
            !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) {
            rp.dir = sd; rp.next = A.t + 0.42; A.mouse_moved = 0;
            action(sd);
        } else if (pad && !sd && rp.dir && !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP) &&
                   !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN) &&
                   !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) &&
                   !SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) rp.dir = 0;
        else if (rp.dir && A.t >= rp.next) { rp.next = A.t + 0.11; action(rp.dir); }

        d_frame();
        SDL_SetRenderDrawColor(ren, C_BG.r, C_BG.g, C_BG.b, 255);
        SDL_RenderClear(ren);
        draw();
        A.click = 0;
        A.wheel = 0;
        SDL_RenderPresent(ren);
        if (updated) { update_say_ready(); updated = 0; }
        /* idle gently when nothing moves on screen */
        if (A.scr == SCR_MAIN && !job_busy() && A.t >= A.toast_until) SDL_WaitEventTimeout(NULL, 250);
    }
    if (A.quit == 2) while (job_busy()) SDL_Delay(50);   /* let the writer stop cleanly */
    if (pad) SDL_GameControllerClose(pad);
    d_quit();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
