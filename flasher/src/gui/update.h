/* Ember Flasher updating itself, apart from Ember OS releases. A newer
 * version is looked for and downloaded in the background; it is only put in
 * place when the person asks for it. See "Updates" in the README.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_UPDATE_H
#define EF_UPDATE_H

typedef enum {
    UP_NONE,        /* nothing newer (or still looking) */
    UP_READY,       /* downloaded and checked: update_install() */
    UP_INSTALLING,
    UP_STARTED,     /* the new version is on screen: this one can end */
    UP_FAILED       /* it wasn't installed (reason in err); this version is still in place */
} update_state;

typedef struct { update_state state; int build; char news[200]; char err[256]; } update_info;

/* call once at the start: looks for a newer version, in the background */
void update_start(void);
void update_get(update_info *out);
/* replaces this version and starts the new one, in the background */
void update_install(void);
/* after the first frame, when started by the version before this one:
 * tells it that this one works */
void update_say_ready(void);

#endif
