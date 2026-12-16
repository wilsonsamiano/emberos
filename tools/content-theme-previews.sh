#!/bin/sh
# Pictures of the launcher in each downloadable theme (content/themes/<name>/preview.png),
# shown in Get themes & games. Needs the handheld launcher built (make -C launcher ember),
# xvfb-run and python3-pil. Then run tools/gen-content-themes.py again so content.cfg
# points at the pictures.  Usage: tools/content-theme-previews.sh
set -e
top=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/roms/themes" "$tmp/data/ember"
for s in gb gba snes md psx nes; do
    mkdir -p "$tmp/roms/$s"
    for g in "Star Runner" "Moon Patrol Kid" "Puzzle Tower"; do head -c 4096 /dev/zero > "$tmp/roms/$s/$g.zip"; done
done
for d in "$top"/content/themes/*/; do
    name=$(basename "$d")
    rm -rf "$tmp/roms/themes"/* "$tmp/data/ember"/*
    cp -r "$d" "$tmp/roms/themes/$name"
    rm -f "$tmp/roms/themes/$name/preview.png"
    echo "$name" > "$tmp/data/ember/theme_name"
    style=$(sed -n 's/^style *= *//p' "$d/theme.ini")
    case "$style" in Glass) echo 1 ;; Gloss) echo 2 ;; *) echo 0 ;; esac > "$tmp/data/ember/style"
    EMBER_WINDOWED=1 EMBER_ROMS="$tmp/roms" EMBER_DATA="$tmp/data" SDL_AUDIODRIVER=dummy \
    EMBER_SYSTEMS="$top/external/board/rg34xx/rootfs-overlay/etc/ember/systems.cfg" \
    EMBER_THEMES="$top/launcher/themes" EMBER_ICONS="$top/launcher/icons/png" \
    EMBER_SOUNDS="$top/launcher/sounds" EMBER_LANG_DIR="$top/launcher/lang" \
    EMBER_KEYS="RRR" EMBER_SHOT="$tmp/shot.bmp" EMBER_SHOT_DELAY=1200 \
        timeout 30 xvfb-run -a -s "-screen 0 1280x720x24" "$top/launcher/ember" >/dev/null 2>&1 || true
    python3 -c "from PIL import Image; Image.open('$tmp/shot.bmp').convert('RGB').resize((480, 320), Image.LANCZOS).save('$d/preview.png', optimize=True)"
    echo "$name"
done
