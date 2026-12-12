#!/bin/sh
# Writes test images to loop devices (files standing in for cards) and checks
# the results byte for byte. Needs root (losetup), xz, gzip and mkfs.ext4.
#   sh tests/loop-test.sh ./ember-flasher
set -u
F=$(realpath "${1:-./ember-flasher}")
[ "$(id -u)" = 0 ] || { echo "needs root (for loop devices)"; exit 1; }
T=$(mktemp -d)
cleanup() {
    umount "$T/mnt" 2>/dev/null
    for f in "$T"/card*; do
        for l in $(losetup -nO NAME -j "$f" 2>/dev/null); do losetup -d "$l"; done
    done
    rm -rf "$T"
}
trap cleanup EXIT
fails=0
ok()   { echo "ok   $1"; }
bad()  { echo "FAIL $1"; fails=$((fails + 1)); }
card() {  # card SIZE_MB -> loop device
    truncate -s "${1}M" "$T/card$2"
    losetup -f --show "$T/card$2" || exit 1
}

# a 40 MB image of random data (not a multiple of 1 MB, to test the tail)
dd if=/dev/urandom of="$T/ember.img" bs=512 count=81921 status=none
size=$(stat -c %s "$T/ember.img")
xz -T0 -6 -k "$T/ember.img"
gzip -k "$T/ember.img"
(cd "$T" && sha256sum ember.img.xz ember.img.gz > SHA256SUMS)

# 1-3: each format writes and reads back identical
n=0
for f in ember.img ember.img.xz ember.img.gz; do
    n=$((n + 1))
    dev=$(card 64 "$n")
    dd if=/dev/urandom of="$dev" bs=1M count=64 status=none   # old junk on the card
    if "$F" flash "$T/$f" "$dev" --yes --allow-loop >"$T/log$n" 2>&1 &&
       cmp -n "$size" "$T/ember.img" "$dev" >/dev/null && grep -q "checked every byte" "$T/log$n"; then
        ok "writes $f"
    else bad "writes $f"; cat "$T/log$n"; fi
done

# 4: the xz index gives the real size up front
"$F" flash "$T/ember.img.xz" /dev/null --yes 2>&1 | grep -q "xz, 42 MB" && ok "reads xz size" || bad "reads xz size"

# 5: a card that's too small is refused before anything is written
dev=$(card 32 5)
"$F" flash "$T/ember.img.xz" "$dev" --yes --allow-loop >"$T/log5" 2>&1
[ $? -ne 0 ] && grep -q "bigger card" "$T/log5" && ok "refuses a small card" || { bad "refuses a small card"; cat "$T/log5"; }

# 6: a damaged download fails the SHA256SUMS check
mkdir "$T/bad"; cp "$T/ember.img.xz" "$T/SHA256SUMS" "$T/bad/"
printf 'X' | dd of="$T/bad/ember.img.xz" bs=1 seek=5000 conv=notrunc status=none
dev=$(card 64 6)
"$F" flash "$T/bad/ember.img.xz" "$dev" --yes --allow-loop >"$T/log6" 2>&1
[ $? -ne 0 ] && grep -q "doesn't match SHA256SUMS" "$T/log6" && ok "refuses a damaged image" || { bad "refuses a damaged image"; cat "$T/log6"; }

# 7: corrupt xz without a sums file: the decoder catches it, flash fails
rm "$T/bad/SHA256SUMS"
"$F" flash "$T/bad/ember.img.xz" "$dev" --yes --allow-loop >"$T/log7" 2>&1
[ $? -ne 0 ] && grep -qi "corrupt" "$T/log7" && ok "catches corrupt xz" || { bad "catches corrupt xz"; cat "$T/log7"; }

# 8: a mounted card is unmounted first
dev=$(card 64 8)
mkfs.ext4 -q "$dev" 2>/dev/null
mkdir -p "$T/mnt"
if mount "$dev" "$T/mnt" 2>/dev/null; then
    "$F" flash "$T/ember.img.xz" "$dev" --yes --allow-loop >"$T/log8" 2>&1 &&
        ! grep -q " $T/mnt " /proc/mounts && ok "unmounts a mounted card" || { bad "unmounts a mounted card"; cat "$T/log8"; }
else echo "skip unmounts a mounted card (can't mount here)"; fi

# 9: loop devices are refused without --allow-loop; the root disk always is
"$F" flash "$T/ember.img" "$dev" --yes >"$T/log9" 2>&1
[ $? -ne 0 ] && grep -q "Won't write" "$T/log9" && ok "refuses loop by default" || { bad "refuses loop by default"; cat "$T/log9"; }
root=$(findmnt -no SOURCE / | sed 's/\[.*//')
# the whole disk under / (through partitions, LVM or device-mapper layers)
rdisk=$(lsblk -nso NAME,TYPE "$root" 2>/dev/null | awk '$2 == "disk" { sub(/^[^[:alnum:]]+/, "", $1); print $1 }' | tail -1)
# some CI runners run from an overlay or ram disk with no real disk under it
if [ -n "$rdisk" ] && [ -e "/sys/block/$rdisk" ]; then
    "$F" flash "$T/ember.img" "/dev/$rdisk" --yes --allow-loop >"$T/log10" 2>&1
    [ $? -ne 0 ] && grep -q "Won't write" "$T/log10" && ok "refuses the system disk /dev/$rdisk" || { bad "refuses the system disk"; cat "$T/log10"; }
else echo "skip refuses the system disk (root isn't on a plain disk here)"; fi

# 10: --no-verify still writes correctly
dev=$(card 64 11)
"$F" flash "$T/ember.img.gz" "$dev" --yes --allow-loop --no-verify >"$T/log11" 2>&1 &&
    cmp -n "$size" "$T/ember.img" "$dev" >/dev/null && grep -q "not checked" "$T/log11" && ok "no-verify" || { bad "no-verify"; cat "$T/log11"; }

# 11-13: the window app's writer (--elevated --machine): progress lines, and
# it stops when the app says "cancel" or goes away (its stdin closes)
dev=$(card 64 12)
sleep 30 | "$F" flash --elevated --machine --allow-loop "$T/ember.img.xz" "$dev" >"$T/log12" 2>&1
grep -q "^START" "$T/log12" && grep -q "^P write " "$T/log12" && grep -q "^P verify " "$T/log12" &&
    grep -q "^OK $size [0-9a-f]\{64\} 1" "$T/log12" && cmp -n "$size" "$T/ember.img" "$dev" >/dev/null &&
    ok "app writer: progress and result" || { bad "app writer: progress and result"; cat "$T/log12"; }
dev=$(card 64 13)
dd if=/dev/zero of="$dev" bs=1M count=64 status=none
"$F" flash --elevated --machine --allow-loop "$T/ember.img" "$dev" </dev/null >"$T/log13" 2>&1
[ $? -ne 0 ] && grep -q "^ERR stopped before" "$T/log13" && cmp -n 1048576 /dev/zero "$dev" >/dev/null &&
    ok "app writer: stops untouched when the app is gone" || { bad "app writer: stops when the app is gone"; cat "$T/log13"; }
{ sleep 0.3; echo cancel; sleep 5; } | "$F" flash --elevated --machine --allow-loop "$T/ember.img" "$dev" >"$T/log14" 2>&1
[ $? -ne 0 ] && grep -q "^ERR " "$T/log14" && ! grep -q "^OK" "$T/log14" &&
    ok "app writer: cancel" || { bad "app writer: cancel"; cat "$T/log14"; }

[ $fails = 0 ] && echo "all passed" || echo "$fails failed"
exit $fails
