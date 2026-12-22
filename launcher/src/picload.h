/* ---------- pictures loaded beside the drawing ----------
 *
 * Finding a game's picture (many small lookups on the card), reading it,
 * shrinking it and keeping the small copy takes from 20 ms to most of a second
 * on the H700. Done while drawing, it froze the lists: Ports most of all, its
 * boxes being the biggest pictures (600 x 840), and more on a TV, where the
 * copies are larger. One low-priority thread does it here. The screens
 * ask (pic_ask), go on drawing, and collect the picture when it is ready
 * (pic_take); only making the texture is left to the drawing.
 *
 * What is wanted most goes first: a picture on screen before one fetched
 * ahead, then the ones of the newest frame. When the queue is full, the one nobody
 * has asked about for longest makes room.
 *
 * The small copies are written to the card only when no picture is waiting.
 *
 * Included by main.c after art_find.
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */
#ifndef EMBER_PICLOAD_H
#define EMBER_PICLOAD_H

#define PIC_JOBS 32
#define PIC_SAVES 16
enum { PJ_FREE, PJ_WAIT, PJ_WORK, PJ_DONE, PJ_DROP };   /* DROP: cancelled while the thread was on it */
typedef struct {
    int state, id, max, ahead;
    Uint32 asked;                        /* the frame a screen last asked in (pic_now) */
    char sys[32], rom[PATH_LEN], pic[PATH_LEN];   /* rom "": pic is the picture itself */
    SDL_Surface *sf;
} PicJob;
static PicJob pj[PIC_JOBS];
static struct { SDL_Surface *sf; char path[PATH_LEN + 64]; } pj_save[PIC_SAVES];
static int pj_nsave, pj_last_id;
static Uint32 pic_now;                   /* counts the frames (render) */
static int pj_quit;
static SDL_Thread *pj_thread;
static SDL_mutex *pj_mu;
static SDL_cond *pj_cv;

static int pic_thread(void *arg) {
    (void)arg;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    static PicJob w;                     /* (one thread: its own copy of the job) */
    SDL_LockMutex(pj_mu);
    while (!pj_quit) {
        PicJob *j = NULL;
        for (int i = 0; i < PIC_JOBS; i++) {
            if (pj[i].state != PJ_WAIT) continue;
            if (!j || pj[i].ahead < j->ahead ||
                (pj[i].ahead == j->ahead && (pj[i].asked > j->asked || (pj[i].asked == j->asked && pj[i].id < j->id)))) j = &pj[i];
        }
        if (j) {
            j->state = PJ_WORK;
            w = *j;
            SDL_UnlockMutex(pj_mu);
            char p[PATH_LEN + 600], keep[PATH_LEN + 64] = "";
            int have = 1;
            if (w.rom[0]) have = art_find_files(w.sys, w.rom, w.pic, p, sizeof p);
            else snprintf(p, sizeof p, "%s", w.pic);
            SDL_Surface *sf = have ? art_load(p, w.max, keep, sizeof keep) : NULL;
            if (sf && sf->format->format != SDL_PIXELFORMAT_ARGB8888) {     /* ready to be a texture */
                SDL_Surface *c = SDL_ConvertSurfaceFormat(sf, SDL_PIXELFORMAT_ARGB8888, 0);
                if (c) { SDL_FreeSurface(sf); sf = c; }
            }
            SDL_Surface *copy = sf && keep[0] ? SDL_DuplicateSurface(sf) : NULL;
            SDL_LockMutex(pj_mu);
            if (copy && pj_nsave < PIC_SAVES) {
                pj_save[pj_nsave].sf = copy;
                snprintf(pj_save[pj_nsave++].path, sizeof pj_save[0].path, "%s", keep);
                copy = NULL;
            }
            if (j->state == PJ_DROP) j->state = PJ_FREE;
            else { j->sf = sf; j->state = PJ_DONE; sf = NULL; }
            if (sf || copy) {
                SDL_UnlockMutex(pj_mu);
                SDL_FreeSurface(sf);
                SDL_FreeSurface(copy);   /* too many to keep now: made again the next time */
                SDL_LockMutex(pj_mu);
            }
        } else if (pj_nsave) {
            SDL_Surface *sf = pj_save[--pj_nsave].sf;
            char path[PATH_LEN + 64];
            snprintf(path, sizeof path, "%s", pj_save[pj_nsave].path);
            SDL_UnlockMutex(pj_mu);
            art_keep(sf, path);
            SDL_FreeSurface(sf);
            SDL_LockMutex(pj_mu);
        } else SDL_CondWait(pj_cv, pj_mu);
    }
    SDL_UnlockMutex(pj_mu);
    return 0;
}

/* 0 when there is no thread (then pic_ask loads at once, as it always did) */
static int pic_start(void) {
    static int tried;
    if (tried) return pj_thread != NULL;
    tried = 1;
    art_dirs();                          /* looked up here: the environment isn't safe to read from a thread */
    IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
    pj_mu = SDL_CreateMutex();
    pj_cv = SDL_CreateCond();
    if (pj_mu && pj_cv) pj_thread = SDL_CreateThread(pic_thread, "pictures", NULL);
    if (!pj_thread) fprintf(stderr, "ember: pictures load while drawing: %s\n", SDL_GetError());
    return pj_thread != NULL;
}

static void pj_free(PicJob *j) {         /* (locked) */
    if (j->sf) SDL_FreeSurface(j->sf);
    j->sf = NULL;
    j->state = j->state == PJ_WORK || j->state == PJ_DROP ? PJ_DROP : PJ_FREE;
}

/* ask for a game's picture, or with rom NULL for the picture file pic. ahead:
   not on screen yet. Returns the job, 0 when it can't be taken now. */
static int pic_ask(const char *sys, const char *rom, const char *pic, int ahead) {
    if (!pic_start()) return 0;
    int id = 0;
    SDL_LockMutex(pj_mu);
    PicJob *j = NULL;
    for (int i = 0; i < PIC_JOBS && !j; i++) if (pj[i].state == PJ_FREE) j = &pj[i];
    if (!j && !ahead) {
        for (int i = 0; i < PIC_JOBS; i++)
            if ((pj[i].state == PJ_WAIT || pj[i].state == PJ_DONE) && pic_now - pj[i].asked > 1 &&     /* (not one on screen) */
                (!j || pj[i].asked < j->asked)) j = &pj[i];
        if (j) pj_free(j);
    }
    if (j) {
        if (++pj_last_id <= 0) pj_last_id = 1;
        id = j->id = pj_last_id;
        j->max = ART_MAX;
        j->ahead = ahead;
        j->asked = pic_now;
        snprintf(j->sys, sizeof j->sys, "%s", sys ? sys : "");
        snprintf(j->rom, sizeof j->rom, "%s", rom ? rom : "");
        snprintf(j->pic, sizeof j->pic, "%s", pic ? pic : "");
        j->state = PJ_WAIT;
        SDL_CondSignal(pj_cv);
    }
    SDL_UnlockMutex(pj_mu);
    return id;
}

/* 1: finished, *sf is the picture (the caller's now) or NULL when there is
   none; 0: not yet; -1: it had to make room for others, ask again.
   may_take 0 only says it is still wanted. */
static int pic_take(int id, int ahead, int may_take, SDL_Surface **sf) {
    int r = -1;
    *sf = NULL;
    if (!pj_mu || id <= 0) return -1;
    SDL_LockMutex(pj_mu);
    for (int i = 0; i < PIC_JOBS; i++) {
        PicJob *j = &pj[i];
        if (j->id != id || j->state == PJ_FREE || j->state == PJ_DROP) continue;
        j->asked = pic_now;
        j->ahead = ahead;
        r = 0;
        if (j->state == PJ_DONE && may_take) { *sf = j->sf; j->sf = NULL; j->state = PJ_FREE; r = 1; }
        break;
    }
    SDL_UnlockMutex(pj_mu);
    return r;
}

static void pic_cancel(int id) {
    if (!pj_mu || id <= 0) return;
    SDL_LockMutex(pj_mu);
    for (int i = 0; i < PIC_JOBS; i++) if (pj[i].id == id && pj[i].state != PJ_FREE) pj_free(&pj[i]);
    SDL_UnlockMutex(pj_mu);
}

/* a game starts: nothing more is wanted, and the processor is the game's */
static void pic_drop_all(void) {
    if (!pj_mu) return;
    SDL_LockMutex(pj_mu);
    for (int i = 0; i < PIC_JOBS; i++) if (pj[i].state != PJ_FREE) pj_free(&pj[i]);
    while (pj_nsave) SDL_FreeSurface(pj_save[--pj_nsave].sf);
    SDL_UnlockMutex(pj_mu);
}

/* the launcher ends: the thread finishes the picture it is on */
static void pic_stop(void) {
    if (!pj_thread) return;
    pic_drop_all();
    SDL_LockMutex(pj_mu);
    pj_quit = 1;
    SDL_CondSignal(pj_cv);
    SDL_UnlockMutex(pj_mu);
    SDL_WaitThread(pj_thread, NULL);
    pj_thread = NULL;
}

/* a picture the screen is waiting for is on its way: it keeps its full rate
   until it is there (ones scrolled past, which nobody collects, don't count) */
static int pic_busy(void) {
    if (!pj_mu) return 0;
    int n = 0;
    SDL_LockMutex(pj_mu);
    for (int i = 0; i < PIC_JOBS; i++)
        n += (pj[i].state == PJ_WAIT || pj[i].state == PJ_WORK || pj[i].state == PJ_DONE) && pic_now - pj[i].asked <= 1;
    SDL_UnlockMutex(pj_mu);
    return n > 0;
}

#endif
