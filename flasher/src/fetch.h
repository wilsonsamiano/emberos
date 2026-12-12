/* Ember OS images from the project's GitHub Releases, checked against the
 * release's SHA256SUMS. Downloads go through the curl program.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_FETCH_H
#define EF_FETCH_H
#include <stddef.h>

#define EF_REPO "wilsonsamiano/emberos"

/* Prints the devices the newest image release (or tag) has images for. */
int fetch_list_models(const char *tag, char *err, size_t errn);
/* Downloads (or finds already downloaded) the card image for model from the
 * newest release that has one, or from tag; checks it against SHA256SUMS.
 * The local path goes in out. 0 ok. */
int fetch_image(const char *model, const char *tag, char *out, size_t outn, char *err, size_t errn);

#endif
