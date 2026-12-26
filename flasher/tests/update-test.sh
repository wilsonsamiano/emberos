#!/bin/sh
# Goes through the window app's updates: a good one, the same version, a
# damaged download, a new version that doesn't start, and one that needs a
# password to put in place. Needs Xvfb, xdotool, and SDL2 (or deps/linux);
# run it as an ordinary user. It fetches from a folder, not from GitHub.
#   sh tests/update-test.sh
# SPDX-License-Identifier: GPL-2.0-or-later
set -eu
cd "$(dirname "$0")/.."
[ "$(id -u)" != 0 ] || { echo "run this as an ordinary user, not root"; exit 1; }
T=$(mktemp -d)
trap 'stop; chmod -R u+w "$T"; rm -rf "$T"; kill $X 2>/dev/null || true' EXIT
num=${DISPLAY_NUMBER:-77}
Xvfb :$num -screen 0 1280x800x24 -noreset >/dev/null 2>&1 & X=$!
unset WAYLAND_DISPLAY
export DISPLAY=:$num SDL_VIDEODRIVER=x11 HOME="$T/home" XDG_CACHE_HOME="$T/cache"
export EMBER_FLASHER_UPDATE_URL="file://$T/site"
mkdir -p "$HOME" "$T/site" "$T/bin"

build() {   # build N: programs that say they are version N, in $T/vN/ember-flasher
    mkdir -p "$T/w$1" "$T/v$1/ember-flasher"
    cp -r Makefile src "$T/w$1/"
    [ ! -d deps/linux ] || { mkdir "$T/w$1/deps"; ln -s "$PWD/deps/linux" "$T/w$1/deps/linux"; }
    make -C "$T/w$1" gui VERSION=test CFLAGS="-O1 -DEF_BUILD=$1" >"$T/build$1.log" 2>&1 || { cat "$T/build$1.log"; exit 1; }
    cp "$T/w$1/ember-flasher" "$T/w$1/ember-flasher-gui" data/ember-mark.bmp ../launcher/fonts/DejaVuSans-Bold.ttf "$T/v$1/ember-flasher/"
}
publish() {   # publish N: puts $T/vN on the "site"
    f=ember-flasher-$1-linux-x86_64.tar.gz
    tar -C "$T/v$1" -czf "$T/site/$f" ember-flasher
    printf 'build %s\nnews Something new\nfile linux-x86_64 %s %s %s\n' "$1" "$(stat -c %s "$T/site/$f")" \
        "$(sha256sum "$T/site/$f" | cut -d' ' -f1)" "$f" > "$T/site/flasher.manifest"
}
fresh() { chmod -R u+w "$T/app" 2>/dev/null || true; rm -rf "$T/app" "$T/cache"; cp -r "$T/v2/ember-flasher" "$T/app"; }
now() { "$T/app/ember-flasher-gui" --version | sed 's/.*(version \(.*\))/\1/'; }
update() {   # starts the app, takes the update if there is one, and leaves $running = what still runs
    "$T/app/ember-flasher-gui" >/dev/null 2>&1 & P=$!
    sleep 4
    for i in 1 2 3 4 5; do     # the button is in the top right corner
        kill -0 $P 2>/dev/null || break
        xdotool mousemove 960 140 click 1 mousemove 300 700
        sleep 1.5
    done
    old=no; kill -0 $P 2>/dev/null && old=yes
    running=$(pgrep -u "$(id -u)" -f -- "$T/app/ember-flasher-gui" | wc -l)
}
stop() { pkill -u "$(id -u)" -f -- "$T/app/ember-flasher-gui" || true; sleep 1; }
check() { if [ "$2" = "$3" ]; then echo "ok: $1"; else echo "FAILED: $1 (is $2, should be $3)"; bad=1; fi; }
bad=0
build 2 & b2=$!
build 3 & b3=$!
wait $b2; wait $b3

fresh; publish 3; update
check "a good update is put in place" "$(now)" 3
check "the command line came with it" "$("$T/app/ember-flasher" --version)" "ember-flasher test (version 3)"
check "the old version ended" "$old" no
check "the new version is running" "$running" 1
sleep 3
check "nothing is left behind" "$(ls "$T/app" | grep -c '\.old$\|\.new$' || true)" 0
stop
check "the new version stops when asked" "$(pgrep -u "$(id -u)" -f -- "$T/app/ember-flasher-gui" | wc -l)" 0

fresh; publish 2; update
check "the same version isn't offered" "$old$(now)" yes2
stop

fresh; publish 3; printf x >> "$T/site/ember-flasher-3-linux-x86_64.tar.gz"; update
check "a damaged download isn't used" "$old$(now)" yes2
stop

mkdir -p "$T/v4"; cp -r "$T/v2/ember-flasher" "$T/v4/"
for p in ember-flasher ember-flasher-gui; do
    printf '#!/bin/sh\n[ "$1" != --version ] || { echo "%s test (version 4)"; exit 0; }\nexit 1\n' $p > "$T/v4/ember-flasher/$p"
done
fresh; publish 4; update
check "a version that doesn't start is taken back" "$old$(now)" yes2
check "nothing half-done is left" "$(ls "$T/app" | grep -c '\.old$\|\.new$' || true)" 0
stop

# a folder only an administrator can change: a stand-in for pkexec opens it
printf '#!/bin/sh\nchmod u+w "%s"\n"$@"; r=$?\nchmod u-w "%s"\nexit $r\n' "$T/app" "$T/app" > "$T/bin/pkexec"
chmod +x "$T/bin/pkexec"
PATH="$T/bin:$PATH"
fresh; publish 3; chmod u-w "$T/app"; update
check "an update that needs the password" "$old$(now)" no3
stop
printf '#!/bin/sh\nexit 126\n' > "$T/bin/pkexec"
fresh; publish 3; chmod u-w "$T/app"; update
check "saying no to the password keeps the old one" "$old$(now)" yes2
stop
[ $bad = 0 ] && echo "All good"
exit $bad
