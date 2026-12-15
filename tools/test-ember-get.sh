#!/bin/sh
# Checks ember-get (Get themes & games) without the internet: the catalog's
# themes from this checkout and a made-up Homebrew Hub, both as file:// URLs.
#   tools/test-ember-get.sh
set -e
top=$(cd "$(dirname "$0")/.." && pwd)
t=$(mktemp -d)
trap 'rm -rf "$t"' EXIT
G="$top/launcher/ember-get"
mkdir -p "$t/hh/entry/tetra" "$t/roms/gb" "$t/data"
head -c 32768 /dev/urandom > "$t/hh/entry/tetra/tetra.gb"
cp "$top/content/themes/Nord/wallpaper.jpg" "$t/hh/entry/tetra/shot.png"
cat > "$t/hh/all" <<'J'
[{"slug":"tetra","title":"Tetra Blocks","typetag":"game","platform":"GB","license":"MIT","developer":[{"name":"A. Maker"}],
  "files":[{"filename":"tetra.gb","playable":true,"default":true}],"screenshots":["shot.png"],"description":"Falling blocks"},
 {"slug":"a-demo","title":"A demo","typetag":"demo","platform":"GB","files":[{"filename":"d.gb","playable":true}]},
 {"slug":"n64thing","title":"Not ours","typetag":"game","platform":"N64","files":[{"filename":"x.z64","playable":true}]}]
J
sed -e "s#https://raw.githubusercontent.com/wilsonsamiano/emberos/main/content/#file://$top/content/#" \
    -e "s#https://hh3.gbdev.io/api#file://$t/hh#" "$top/content/content.cfg" > "$t/content.cfg"
export EMBER_GET_CFG="$t/content.cfg" EMBER_GET_CATALOG=none EMBER_ROMS="$t/roms" EMBER_DATA="$t/data" \
       EMBER_GET_STATUS="$t/status" EMBER_GET_LIST="$t/list.tsv"
fail() { echo "FAIL: $*"; cat "$t/status" 2>/dev/null; exit 1; }

"$G" list >/dev/null || fail list
grep -q "^theme:Nord	themes	Nord	" "$t/list.tsv" || fail "Nord theme not listed"
grep -q "^hh:tetra	gb	Tetra Blocks	A. Maker	MIT	" "$t/list.tsv" || fail "Homebrew Hub game not listed"
grep -q "a-demo\|n64thing" "$t/list.tsv" && fail "a demo or another console's game was listed"

"$G" install "theme:Pocket Green" >/dev/null || fail "theme install"
[ -f "$t/roms/themes/Pocket Green/theme.ini" ] && [ -f "$t/roms/themes/Pocket Green/wallpaper.jpg" ] || fail "theme files"
"$G" install hh:tetra >/dev/null || fail "game install"
cmp -s "$t/hh/entry/tetra/tetra.gb" "$t/roms/gb/Tetra Blocks.gb" || fail "game file"
"$G" list >/dev/null
grep "^hh:tetra" "$t/list.tsv" | cut -f7 | grep -qx 1 || fail "game not shown as installed"
p=$("$G" preview hh:tetra) && [ -s "$p" ] || fail preview

"$G" remove hh:tetra >/dev/null || fail "game remove"
[ ! -e "$t/roms/gb/Tetra Blocks.gb" ] || fail "game still there"
"$G" remove "theme:Pocket Green" >/dev/null || fail "theme remove"
[ ! -e "$t/roms/themes/Pocket Green" ] || fail "theme still there"
if "$G" install hh:nothing >/dev/null; then fail "an unknown id installed"; fi
grep -q "^failed" "$t/status" || fail "no failed status"
# the theme files the catalog names are all there
for d in "$top"/content/themes/*/; do
    n=$(basename "$d")
    grep -q "^\[theme:$n\]" "$top/content/content.cfg" || fail "$n missing from content.cfg"
    [ -f "$d/theme.ini" ] && [ -f "$d/wallpaper.jpg" ] || fail "$n files"
done
echo "ember-get: all good"
