/* Ember OS images from the project's GitHub Releases, checked against the
 * release's SHA256SUMS. Downloads go through the curl program.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_FETCH_H
#define EF_FETCH_H
#include <stddef.h>
#include <stdint.h>

#define EF_REPO "wilsonsamiano/emberos"

/* A device the release has a card image for */
typedef struct {
    char model[64];        /* rg34xx */
    char file[160];        /* emberos-rg34xx-2026.12.11-0822.img.xz */
    char tag[128];         /* the release: v0.2.2-beta */
    uint64_t size;         /* of the download, 0 unknown */
} fetch_model;

typedef enum { FETCH_DOWNLOADING, FETCH_CHECKING } fetch_stage;

/* for programs that show their own progress (the window app); NULL for the
 * command line's own */
typedef struct {
    void (*progress)(fetch_stage s, uint64_t done, uint64_t total, void *ud);
    void *ud;
    volatile int *cancel;  /* set to stop a download */
    int quiet;             /* print nothing */
} fetch_opts;

/* The devices the newest release with images (or tag) has images for.
 * Returns how many, or -1 (reason in err). */
int fetch_models(const char *tag, fetch_model *out, int max, char *err, size_t errn);
/* Prints the devices the newest image release (or tag) has images for. */
int fetch_list_models(const char *tag, char *err, size_t errn);
/* Downloads (or finds already downloaded) the card image for model from the
 * newest release that has one, or from tag; checks it against SHA256SUMS.
 * The local path goes in out. 0 ok. */
int fetch_image(const char *model, const char *tag, char *out, size_t outn, char *err, size_t errn);
int fetch_image_opts(const char *model, const char *tag, const fetch_opts *o, char *out, size_t outn,
                     char *err, size_t errn);
/* Downloads one address to dest, quietly. 0 ok. */
int fetch_url(const char *url, const char *dest);

#endif
