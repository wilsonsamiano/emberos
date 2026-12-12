/* Shared by the Unix-like systems (Linux, macOS): running programs.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_POSIX_PROC_H
#define EF_POSIX_PROC_H
#include "../platform.h"
/* pkexec's exit codes 126/127 mean "not authorized" */
void ef_proc_set_pkexec(ef_proc *p, int on);
#endif
