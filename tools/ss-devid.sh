#!/bin/sh
# tools/ss-devid.sh DEST - writes Ember's ScreenScraper developer ID to DEST
# (devid=... and devpassword=... lines, read by ember-ss).
#
# The ID never goes into the repository. It comes from, in this order:
#   SCREENSCRAPER_DEVID and SCREENSCRAPER_DEVPASSWORD in the environment
#     (GitHub Actions: secrets of the same names, passed as env)
#   the file screenscraper-dev at the top of the checkout (git-ignored)
# With neither, nothing is written and the build says so: ember-ss then tells
# the user this build can't use ScreenScraper (free box art still works).
DEST=$1
TOP="$(cd "$(dirname "$0")/.." && pwd)"
[ -n "$DEST" ] || { echo "usage: $0 DEST" >&2; exit 2; }
if [ -n "$SCREENSCRAPER_DEVID" ] && [ -n "$SCREENSCRAPER_DEVPASSWORD" ]; then
    mkdir -p "$(dirname "$DEST")"
    umask 077
    printf 'devid=%s\ndevpassword=%s\n' "$SCREENSCRAPER_DEVID" "$SCREENSCRAPER_DEVPASSWORD" > "$DEST"
    chmod 644 "$DEST"
    echo "ScreenScraper developer ID: from the environment"
elif [ -f "$TOP/screenscraper-dev" ]; then
    mkdir -p "$(dirname "$DEST")"
    grep -E '^(devid|devpassword|softname)=' "$TOP/screenscraper-dev" > "$DEST"
    chmod 644 "$DEST"
    echo "ScreenScraper developer ID: from screenscraper-dev"
else
    rm -f "$DEST"
    echo "ScreenScraper developer ID: not set (full game info off in this build)"
fi
exit 0
