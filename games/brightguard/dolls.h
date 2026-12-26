/* The turnaround sheets (dolls/, cut by dolls/cut.py), built into the program */
#ifndef VW_DOLLS_H
#define VW_DOLLS_H
#include "faces.h"

/* job, man, file. A new sheet gets a line here and its three in dolls/all.h */
#define DOLL_SHEETS(X) \
    X(J_RED, 1, "hero-red-mage-man") \
    X(J_RED, 0, "hero-red-mage-woman") \
    X(J_VANGUARD, 1, "hero-vanguard-man") \
    X(J_VANGUARD, 0, "hero-vanguard-woman") \
    X(J_DUELIST, 1, "hero-duelist-man") \
    X(J_DUELIST, 0, "hero-duelist-woman") \
    X(J_MENDER, 1, "hero-mender-man") \
    X(J_MENDER, 0, "hero-mender-woman") \
    X(J_KINDLER, 1, "hero-kindler-man") \
    X(J_KINDLER, 0, "hero-kindler-woman") \
    X(J_STRIDER, 1, "hero-strider-man") \
    X(J_STRIDER, 0, "hero-strider-woman")
#define X(job, man, file) FACE(doll_##job##_##man, "dolls/" file ".png") FACE(dlook_##job##_##man, "dolls/" file "-look.png")
DOLL_SHEETS(X)
#undef X

static const u32 *doll_png(const unsigned char *a, const unsigned char *b, int w, int h) {
    SDL_Surface *s = face_png(a, b);
    u32 *px = s && s->w == w && s->h == h ? malloc(sizeof(u32) * (size_t)w * (size_t)h) : NULL;
    if (px) for (int y = 0; y < h; y++) memcpy(px + (size_t)y * (size_t)w, (u8 *)s->pixels + y * s->pitch, sizeof(u32) * (size_t)w);
    SDL_FreeSurface(s);
    return px;
}
static void doll_load(Doll *d, int job, int man, const unsigned char *a, const unsigned char *b, const unsigned char *c, const unsigned char *e) {
    if (d->px || !(d->px = doll_png(a, b, d->w, d->h))) return;
    d->look = doll_png(c, e, d->w, d->h);
    DOLLS[job][man] = d;
}
#define DOLL_LOAD(job, man, d) doll_load(&d, job, man, doll_##job##_##man, doll_##job##_##man##_end, dlook_##job##_##man, dlook_##job##_##man##_end)
/* who, file (folk/): the people who only stand about, see stand.h. A new one also gets its lines in folk/all.h */
#define STAND_SHEETS(X) \
    X(N_WREN, "wren") \
    X(N_CAPTAIN, "captain-ysolde") \
    X(N_SMITH, "bram") \
    X(N_PEDLAR, "pell") \
    X(N_INN, "orla") \
    X(N_TAM, "old-tam") \
    X(N_STABLE, "hollis") \
    X(N_MAUD, "maud") \
    X(N_INNIS, "innis") \
    X(N_ALDITH, "aldith") \
    X(N_JOSS, "joss")
#define X(who, file) FACE(stand_##who, "folk/" file ".png")
STAND_SHEETS(X)
#undef X
static void stand_load(int who, Stand *s, int man, const unsigned char *a, const unsigned char *b) {
    if (s->px) return;
    SDL_Surface *p = face_png(a, b);
    if (!p) return;
    int w = p->w, h = p->h;
    SDL_FreeSurface(p);
    if (!(s->px = doll_png(a, b, w, h))) return;
    s->w = w; s->h = h; s->man = man; STANDS[who] = s;
}
#define STAND_LOAD(who, man) stand_load(who, &s_##who, man, stand_##who, stand_##who##_end)
/* heroes with moves of their own, see film.h */
FACE(film_red_man, "films/red-mage-man.png")
static void film_load(Film *f, int job, int man, const unsigned char *a, const unsigned char *b) {
    if (f->px) return;
    SDL_Surface *p = face_png(a, b);                    /* each pixel's place in the palette, as a grey */
    if (!p) return;
    u8 *px = p->w == f->w && p->h == f->h ? malloc((size_t)f->w * (size_t)f->h) : NULL;
    if (px) for (int y = 0; y < f->h; y++) for (int x = 0; x < f->w; x++) px[(size_t)y * (size_t)f->w + (size_t)x] = (u8)(((u32 *)((u8 *)p->pixels + y * p->pitch))[x] & 255);
    SDL_FreeSurface(p);
    if ((f->px = px) != NULL) FILMS[job][man] = f;
}
/* before the first figure is painted */
static void dolls_load(void) {
    static Film red_mage_man =
#include "films/red-mage-man.h"
    ;
    film_load(&red_mage_man, J_RED, 1, film_red_man, film_red_man_end);
#include "dolls/all.h"
#include "folk/all.h"
}
#endif
