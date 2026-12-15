#!/bin/sh
# tools/pin-cores.sh - pin every libretro core package still following a
# branch (VERSION = master/main) to that branch's current commit, so a build
# is reproducible. Run on the build machine (it needs github.com), then commit.
#   tools/pin-cores.sh            pin them all
#   tools/pin-cores.sh -n         only show what it would pin
set -e
cd "$(dirname "$0")/../external/package"
dry=; [ "$1" = -n ] && dry=1
for mk in libretro-*/libretro-*.mk; do
	var=$(sed -n 's/^\([A-Z0-9_]*\)_VERSION = \(master\|main\)$/\1/p' "$mk")
	[ -n "$var" ] || continue
	br=$(sed -n "s/^${var}_VERSION = //p" "$mk")
	repo=$(sed -n "s/^${var}_SITE = \$(call github,\([^,]*\),\([^,]*\),.*/\1\/\2/p" "$mk")
	sha=$(git ls-remote "https://github.com/$repo" "refs/heads/$br" | cut -f1)
	[ -n "$sha" ] || { echo "$mk: no $br branch on $repo" >&2; continue; }
	echo "$mk: $repo $br -> $sha"
	[ -n "$dry" ] || sed -i "s/^${var}_VERSION = $br\$/${var}_VERSION = $sha/" "$mk"
done
