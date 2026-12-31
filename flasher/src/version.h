/* The number of this version of Ember Flasher. Raising it releases it: once
 * it is on main and the downloads are built, .github/workflows/flasher-release.yml
 * publishes them, and every Ember Flasher offers the update (gui/update.c).
 * NEWS is the one line people see about it.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_VERSION_H
#define EF_VERSION_H
#ifndef EF_BUILD        /* tests build others */
#define EF_BUILD 3
#endif
#define EF_NEWS "Scroll lists with a finger, and choose .iso files too"
#endif
