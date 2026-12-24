#!/bin/sh
# Updates from start to end, with made-up releases in a folder (update.h):
#   games/brightguard/update-test.sh        needs a C compiler and nothing else
# The game itself takes long to build and to run, so a small program with the
# same update.h stands in for it: it starts, looks for updates, runs a while.
set -eu
cd "$(dirname "$0")"
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
export BRIGHTGUARD_UPDATES="$T/kept" BRIGHTGUARD_UPDATE_URL="file://$T/out"
mkdir -p "$T/kept" "$T/out"
plat=linux-$(uname -m)

cat > "$T/toy.c" <<'C'
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
typedef unsigned char u8;
typedef unsigned int u32;
/* the little of SDL and eg.h that update.h uses */
typedef struct { volatile int v; } SDL_atomic_t;
typedef struct { pthread_t t; int (*f)(void *); } SDL_Thread;
#define SDL_AtomicGet(a) __atomic_load_n(&(a)->v, __ATOMIC_SEQ_CST)
#define SDL_AtomicSet(a, x) __atomic_store_n(&(a)->v, x, __ATOMIC_SEQ_CST)
#define SDL_Delay(ms) usleep((ms) * 1000)
#define SDL_getenv getenv
#define SDL_setenv setenv
#define SDL_Quit()
static void *go(void *p) { ((SDL_Thread *)p)->f(NULL); return NULL; }
static SDL_Thread *SDL_CreateThread(int (*f)(void *), const char *n, void *u) { (void)n; (void)u; SDL_Thread *t = malloc(sizeof *t); t->f = f; pthread_create(&t->t, NULL, go, t); return t; }
static void SDL_WaitThread(SDL_Thread *t, int *r) { (void)r; pthread_join(t->t, NULL); free(t); }
static int eg_replace(const char *a, const char *b) { return rename(a, b); }
#include "update.h"
int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "--check")) return CHECK;
    upd_hand_over(argv);
    if (CRASH) abort();
    printf("plays %d\n", THIS); fflush(stdout);
    upd_start();
    while (upd_busy()) SDL_Delay(10);
    if (argc > 1 && !strcmp(argv[1], "--now") && SDL_AtomicGet(&upd.state) == UP_READY) upd_restart(argv);
    upd_end(); upd_tick(9);
    return 0;
}
C
toy() {     # number, exit code of --check, crashes?
    sed "s/^#define VW_BUILD .*/#define VW_BUILD $1/" version.h > "$T/version.h"; cp update.h "$T/"
    ${CC:-cc} -w -DTHIS="$1" -DCHECK="$2" -DCRASH="$3" -o "$T/v$1" "$T/toy.c" -lpthread
}
release() {
    f=brightguard-$1-$plat; cp "$T/v$1" "$T/out/$f"
    printf 'build %s\nnews News of %s\nfile %s %s %s %s\n' "$1" "$1" "$plat" "$(stat -c %s "$T/out/$f")" "$(sha256sum "$T/out/$f" | cut -d' ' -f1)" "$f" > "$T/out/brightguard.manifest"
}
expect() {  # what, wanted versions, program and arguments
    what=$1 want=$2; shift 2
    got=$({ "$@" 2>>"$T/log" || true; } | sed -n 's/^plays //p' | tr '\n' ' ')
    if [ "$got" = "$want " ] || { [ -z "$got" ] && [ -z "$want" ]; }; then echo "ok   $what"; else echo "FAIL $what: played '$got', not '$want'"; cat "$T/log"; exit 1; fi
}
toy 100 0 0; toy 101 0 0; toy 102 0 1; toy 103 3 0; toy 104 0 0; toy 106 0 0
old=$T/v100
expect "nothing published" 100 "$old"
release 100; expect "the same version" 100 "$old"; expect "still the same" 100 "$old"
release 101; expect "101 comes out" 100 "$old"; expect "and plays the next time" 101 "$old"
[ ! -e "$T/kept/trying" ]
printf x >> "$T/kept/brightguard-101-$plat"; expect "101 damaged on the card" 100 "$old"; expect "fetched again" 101 "$old"
release 104; truncate -s 9000 "$T/out/brightguard-104-$plat"; expect "104 cut short" 101 "$old"; expect "101 stays" 101 "$old"
release 104; printf x | dd of="$T/out/brightguard-104-$plat" bs=1 seek=5000 conv=notrunc 2>/dev/null; expect "104 with a wrong byte" 101 "$old"; expect "101 stays" 101 "$old"
release 103; expect "103 can't run here" 101 "$old"; expect "101 stays" 101 "$old"
release 102; expect "102 comes out" 101 "$old"; expect "crashes" "" "$old"; expect "crashes again" "" "$old"; expect "the first one is back" 100 "$old"; expect "and stays" 100 "$old"
release 104; expect "104 mends it, started at once" "100 104" "$old" --now; expect "104" 104 "$old"
[ ! -e "$T/kept/brightguard-102-$plat" ]
expect "Ember brings a newer one itself" 106 "$T/v106"; expect "the old one is gone" "106" "$T/v106"
[ ! -e "$T/kept/current" ]
export BRIGHTGUARD_UPDATE_URL="http://127.0.0.1:9"; expect "no network" 100 "$old"
sed 's/file .*/file '"$plat"' 10 '"$(printf %064d 0)"' ..\/evil/; s/build .*/build 200/' "$T/out/brightguard.manifest" > "$T/m"; mv "$T/m" "$T/out/brightguard.manifest"
export BRIGHTGUARD_UPDATE_URL="file://$T/out"; expect "a name that points elsewhere" 100 "$old"; [ ! -e "$T/evil" ]
echo "All good."
