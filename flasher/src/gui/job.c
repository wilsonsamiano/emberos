/* SPDX-License-Identifier: GPL-2.0-or-later */
#define _GNU_SOURCE
#include "job.h"
#include "../image.h"
#include "../sums.h"
#include <SDL.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static SDL_mutex *mu;
static job_status st;
static job_req req;
static SDL_Thread *th;
static volatile int cancel_flag;
static ef_proc *writer;
static int busy;

double job_now(void) { return SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency(); }

static void lock(void) { if (!mu) mu = SDL_CreateMutex(); SDL_LockMutex(mu); }
static void unlock(void) { SDL_UnlockMutex(mu); }

static void set_stage(job_stage s, uint64_t total) {
    lock();
    if (st.stage != s) { st.stage = s; st.stage_start = job_now(); }
    st.done = 0;
    st.total = total;
    unlock();
}

static void set_progress(uint64_t done, uint64_t total) {
    lock();
    st.done = done;
    if (total) st.total = total;
    unlock();
}

static int fail(const char *msg) {
    lock();
    st.stage = cancel_flag ? JOB_CANCELLED : JOB_FAILED;
    snprintf(st.err, sizeof st.err, "%s", msg);
    if (st.err[0]) st.err[0] = (char)toupper((unsigned char)st.err[0]);
    st.end = job_now();
    unlock();
    return -1;
}

static void on_fetch(fetch_stage s, uint64_t done, uint64_t total, void *ud) {
    (void)ud;
    job_stage js = s == FETCH_DOWNLOADING ? JOB_DOWNLOAD : JOB_CHECK;
    lock();
    if (st.stage != js) { st.stage = js; st.stage_start = job_now(); }
    st.done = done;
    st.total = total;
    unlock();
}

static void on_hash(uint64_t done, uint64_t total, void *ud) { (void)ud; set_progress(done, total); }

/* where the command-line writer is: next to this program */
static int writer_path(char *out, size_t n) {
    char self[PATH_MAX];
    if (ef_self_path(self, sizeof self)) return -1;
    char *s = strrchr(self, '/');
    if (!s) return -1;
    *s = 0;
#ifdef _WIN32
    snprintf(out, n, "%s/ember-flasher.exe", self);
#else
    snprintf(out, n, "%s/ember-flasher", self);
#endif
    return access(out, R_OK);
}

static int run(void *ud) {
    (void)ud;
    char err[512], image[PATH_MAX];

    /* 1: the image */
    if (req.model[0]) {
        set_stage(JOB_DOWNLOAD, 0);
        fetch_opts fo = {on_fetch, NULL, &cancel_flag, 1};
        if (fetch_image_opts(req.model, req.tag[0] ? req.tag : NULL, &fo, image, sizeof image, err, sizeof err))
            return fail(err);
        lock(); st.checked_image = 1; unlock();
    } else {
        snprintf(image, sizeof image, "%s", req.image);
        set_stage(JOB_CHECK, 0);
        int c = sums_check_local(image, NULL, NULL, 0, on_hash, NULL, err, sizeof err);
        if (c < 0) return fail(err);
        lock(); st.checked_image = c; unlock();
    }
    if (cancel_flag) return fail("stopped before anything was written");

    img *m = img_open(image, err, sizeof err);
    if (!m) return fail(err);
    uint64_t isize = img_size(m);
    img_close(m);
    if (isize && isize > req.drive.size) {
        snprintf(err, sizeof err, "the image needs %.1f GB but this card holds %.1f GB: use a bigger card",
                 isize / 1e9, req.drive.size / 1e9);
        return fail(err);
    }

    /* 2: write, with admin rights */
    char wpath[PATH_MAX];
    if (writer_path(wpath, sizeof wpath))
        return fail("can't find the ember-flasher program, which does the writing; it should be next to this app");
    set_stage(JOB_AUTH, 0);
#ifdef __linux__
    ef_unmount_drive(&req.drive, err, sizeof err);   /* as you, the desktop's way; the writer tries again */
#endif
    char *av[10];
    int k = 0;
    av[k++] = wpath;
    av[k++] = "flash";
    av[k++] = "--elevated";
    av[k++] = "--machine";
    if (!req.verify) av[k++] = "--no-verify";
    if (req.flags & EF_ALLOW_LOOP) av[k++] = "--allow-loop";
    av[k++] = image;
    av[k++] = req.drive.path;
    av[k] = NULL;
    ef_proc *p = ef_admin_start(av, err, sizeof err);
    if (!p) return fail(err);
    lock(); writer = p; unlock();
    if (cancel_flag) ef_proc_close_input(p);

    char line[1024], werr[512] = "", sha[65] = "";
    int ok = 0, verified = 0;
    unsigned long long written = 0;
    while (ef_proc_line(p, line, sizeof line)) {
        char what[16];
        unsigned long long d, t, w;
        if (!strcmp(line, "START")) set_stage(JOB_WRITE, isize);
        else if (sscanf(line, "P %15s %llu %llu %llu", what, &d, &t, &w) == 4) {
            job_stage s = !strcmp(what, "write") ? JOB_WRITE : !strcmp(what, "sync") ? JOB_SYNC : JOB_VERIFY;
            lock();
            if (st.stage != s) { st.stage = s; st.stage_start = job_now(); }
            st.done = d;
            st.total = t;
            st.written = w;
            unlock();
        } else if (!strncmp(line, "ERR ", 4)) snprintf(werr, sizeof werr, "%s", line + 4);
        else if (sscanf(line, "OK %llu %64s %d", &written, sha, &verified) == 3) ok = 1;
    }
    lock(); writer = NULL; unlock();
    int rc = ef_proc_finish(p, err, sizeof err);
    if (rc < 0 && !werr[0]) return fail(err);
    if (!ok || rc != 0) return fail(werr[0] ? werr : "the writer stopped without finishing");
    lock();
    st.stage = JOB_DONE;
    st.written = written;
    st.verified = verified;
    snprintf(st.sha256, sizeof st.sha256, "%s", sha);
    st.end = job_now();
    unlock();
    return 0;
}

static int run_wrap(void *ud) {
    run(ud);
    lock(); busy = 0; unlock();
    return 0;
}

void job_start(const job_req *r) {
    if (job_busy()) return;
    if (th) { SDL_WaitThread(th, NULL); th = NULL; }
    lock();
    req = *r;
    memset(&st, 0, sizeof st);
    st.start = st.stage_start = job_now();
    cancel_flag = 0;
    busy = 1;
    unlock();
    th = SDL_CreateThread(run_wrap, "job", NULL);
    if (!th) { busy = 0; fail("can't start a thread"); }
}

void job_get(job_status *s) { lock(); *s = st; unlock(); }

void job_cancel(void) {
    lock();
    cancel_flag = 1;
    if (writer) { ef_proc_send(writer, "cancel\n"); ef_proc_close_input(writer); }
    unlock();
}

int job_busy(void) { lock(); int b = busy; unlock(); return b; }

void job_reset(void) {
    if (job_busy()) return;
    if (th) { SDL_WaitThread(th, NULL); th = NULL; }
    lock();
    memset(&st, 0, sizeof st);
    unlock();
}

/* ---------- the device list ---------- */

static job_models models;
static SDL_Thread *mth;

static int models_run(void *ud) {
    (void)ud;
    static fetch_model m[64];
    char err[256];
    int n = fetch_models(NULL, m, 64, err, sizeof err);
    lock();
    if (n < 0) {
        models.state = -1;
        snprintf(models.err, sizeof models.err, "%s", err);
        if (models.err[0]) models.err[0] = (char)toupper((unsigned char)models.err[0]);
    } else {
        /* the tested device first, then the rest in the release's order */
        int k = 0;
        for (int i = 0; i < n; i++) if (!strcmp(m[i].model, "rg34xx")) models.m[k++] = m[i];
        for (int i = 0; i < n; i++) if (strcmp(m[i].model, "rg34xx")) models.m[k++] = m[i];
        models.n = n;
        models.state = 1;
    }
    unlock();
    return 0;
}

void job_models_fetch(void) {
    lock();
    int loading = models.state == 0 && mth;
    if (!loading) models.state = 0;
    unlock();
    if (loading) return;
    if (mth) SDL_WaitThread(mth, NULL);
    mth = SDL_CreateThread(models_run, "models", NULL);
}

void job_models_get(job_models *out) { lock(); *out = models; unlock(); }
