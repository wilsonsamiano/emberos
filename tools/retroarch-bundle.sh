#!/bin/bash
# tools/retroarch-bundle.sh windows|macos DEST - Ember's own RetroArch for the
# Windows zip and the Mac app, the way tools/desktop-emulators.sh makes it for
# the Linux tarball: the same RetroArch version as the handhelds' with Ember's
# patches (external/package/retroarch/*.patch; 0002 SET_FASTFORWARD_RATIO is
# what lets SELECT + R2 step through the speeds during a game). DEST is the
# lib/ember folder Ember looks in:
#   DEST/retroarch.exe (Windows) or DEST/RetroArch.app (macOS)
#   DEST/{assets,autoconfig,shaders}     menu icons, controller setups, filters
#   DEST/cores/*_libretro.{dll,dylib}    from buildbot.libretro.com (see below)
#   DEST/ppsspp, DEST/licenses, DEST/retroarch-ember.txt
#
# windows: cross-built with MinGW-w64 on Linux (x86_64-w64-mingw32-gcc).
# macos:   on a Mac with Xcode, with RetroArch's own Xcode project (as its
#          macOS CI does); one app for Apple and Intel chips, signed ad hoc.
#
# The cores are RetroArch's official nightly builds for that system (as the
# Android app downloads them), not built here: EMBER_RA_CORES=0 leaves them
# out, EMBER_RA_CORES="snes9x mgba" fetches only those. A core that can't be
# downloaded is reported and left out. Built files are kept in
# EMBER_RA_WORK (default output/retroarch-<system>) for the next run.
#
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail

SYS=${1:?usage: retroarch-bundle.sh windows|macos DEST}
DEST=${2:?usage: retroarch-bundle.sh windows|macos DEST}
TOP=$(cd "$(dirname "$0")/.." && pwd)
PKG=$TOP/external/package
WORK=${EMBER_RA_WORK:-$TOP/output/retroarch-$SYS}
JOBS=$( (nproc || sysctl -n hw.ncpu) 2>/dev/null || echo 4)
case $SYS in windows|macos) ;; *) echo "retroarch-bundle.sh: windows or macos, not $SYS" >&2; exit 2 ;; esac
mkdir -p "$WORK" "$DEST"
DEST=$(cd "$DEST" && pwd)

mkv() { sed -n "s/^$2 *= *//p" "$PKG/$1/$1.mk" | head -1; }
RA_VERSION=$(mkv retroarch RETROARCH_VERSION)
# the commit of RetroArch's tag v$RA_VERSION (checked after cloning; update
# with RETROARCH_VERSION in external/package/retroarch/retroarch.mk)
RA_COMMIT=69a4f0ea1e8aaf442ae4858f2e7f2b31a1776576
ASSETS_VERSION=$(mkv retroarch-assets RETROARCH_ASSETS_VERSION)
AUTOCONF_VERSION=$(mkv retroarch-joypad-autoconfig RETROARCH_JOYPAD_AUTOCONFIG_VERSION)
SHADERS_VERSION=$(mkv retroarch-shaders RETROARCH_SHADERS_VERSION)
SHADER_DIRS=$(mkv retroarch-shaders RETROARCH_SHADERS_DIRS)

# what the Linux build brings (tools/desktop-emulators.sh CORES and BETTER)
CORES=${EMBER_RA_CORES-"gambatte mgba fceumm snes9x2010 genesis_plus_gx pcsx_rearmed picodrive mupen64plus_next desmume2015
mednafen_vb ppsspp flycast fbneo mame2003_plus mednafen_pce_fast mednafen_ngp mednafen_wswan stella2014 prosystem handy bluemsx
mednafen_psx_hw snes9x melonds"}
[ "$CORES" = 0 ] && CORES=

# a git checkout of repo at commit in $WORK/name, made once
checkout() {        # name repo commit [sparse dirs...]
	local name=$1 repo=$2 commit=$3 d=$WORK/$1; shift 3
	if [ "$(git -C "$d" rev-parse HEAD 2>/dev/null)" != "$commit" ]; then
		rm -rf "$d"
		git init -q "$d"
		git -C "$d" remote add origin "https://github.com/$repo.git"
		if [ $# -gt 0 ]; then git -C "$d" sparse-checkout set "$@"; fi
		git -C "$d" fetch -q --depth 1 --filter=blob:none origin "$commit"
		git -C "$d" checkout -q FETCH_HEAD
	fi
	[ "$(git -C "$d" rev-parse HEAD)" = "$commit" ] || { echo "$repo: not commit $commit" >&2; exit 1; }
}

# ---------- RetroArch ----------
stamp="$RA_COMMIT $(cat "$PKG"/retroarch/*.patch "$0" | cksum)"
if [ "$(cat "$WORK/retroarch.done" 2>/dev/null)" != "$stamp" ]; then
	echo "==> RetroArch $RA_VERSION with Ember's patches, for $SYS"
	SRC=$WORK/retroarch
	rm -rf "$SRC"
	git -c advice.detachedHead=false clone -q --depth 1 -b "v$RA_VERSION" https://github.com/libretro/RetroArch.git "$SRC"
	[ "$(git -C "$SRC" rev-parse HEAD)" = "$RA_COMMIT" ] || { echo "RetroArch v$RA_VERSION is not commit $RA_COMMIT" >&2; exit 1; }
	for p in "$PKG"/retroarch/*.patch; do echo "    $(basename "$p")"; patch -d "$SRC" -p1 -s < "$p"; done
	rm -rf "$WORK/out"; mkdir -p "$WORK/out"
	case $SYS in
	windows)
		# kept: OpenGL (Ember's screen filters are GLSL) and Direct3D 11,
		# XInput and DirectInput pads, WASAPI and DirectSound, the two menus
		# Ember offers, achievements and netplay. -static: no MinGW DLLs.
		(cd "$SRC" && LDFLAGS=-static ./configure --host="${MINGW:-x86_64-w64-mingw32}" \
			--enable-opengl --enable-opengl_core --enable-builtinzlib --enable-threads --enable-dinput --enable-wasapi --enable-dsound \
			--enable-rgui --enable-ozone --disable-materialui --disable-xmb --disable-qt --disable-ffmpeg --disable-discord \
			--disable-vulkan --disable-sdl --disable-sdl2 --disable-cg --disable-freetype --disable-xaudio \
			--disable-d3d8 --disable-d3d9 --disable-d3d10 --disable-d3d12 --disable-d3dx --disable-cdrom --disable-networkgamepad \
			--disable-update_cores --disable-update_core_info --disable-online_updater --disable-update_assets \
			--disable-steam --disable-microphone --disable-translate --disable-videoprocessor > "$WORK/configure.log" 2>&1) ||
			{ tail -30 "$WORK/configure.log"; exit 1; }
		grep -q '^HAVE_STDIN_CMD = 1' "$SRC/config.mk" || { echo "stdin commands are off (patch 0003?)" >&2; exit 1; }
		make -C "$SRC" -j"$JOBS" > "$WORK/make.log" 2>&1 || { tail -30 "$WORK/make.log"; exit 1; }
		"${MINGW:-x86_64-w64-mingw32}-strip" -o "$WORK/out/retroarch.exe" "$SRC/retroarch.exe"
		;;
	macos)
		# RetroArch's own Xcode project and CI settings (unsigned), as its
		# macOS CI builds it: both chips, Metal and OpenGL, stdin commands on
		xcodebuild -quiet -workspace "$SRC/pkg/apple/RetroArch.xcworkspace" -scheme RetroArch -configuration Release \
			-xcconfig "$SRC/pkg/apple/GitHubCI.xcconfig" -derivedDataPath "$WORK/xcode" \
			ARCHS="arm64 x86_64" ONLY_ACTIVE_ARCH=NO CODE_SIGNING_ALLOWED=NO > "$WORK/make.log" 2>&1 ||
			{ tail -40 "$WORK/make.log"; exit 1; }
		app=$(find "$WORK/xcode/Build/Products" -maxdepth 2 -name 'RetroArch.app' -type d | head -1)
		[ -n "$app" ] || { echo "xcodebuild made no RetroArch.app" >&2; exit 1; }
		ditto "$app" "$WORK/out/RetroArch.app"
		;;
	esac
	cp "$SRC/COPYING" "$WORK/out/retroarch-COPYING"
	echo "$stamp" > "$WORK/retroarch.done"
fi
mkdir -p "$DEST/licenses"
cp "$WORK/out/retroarch-COPYING" "$DEST/licenses/"
case $SYS in
windows) cp "$WORK/out/retroarch.exe" "$DEST/" ;;
macos)
	rm -rf "$DEST/RetroArch.app"
	ditto "$WORK/out/RetroArch.app" "$DEST/RetroArch.app"
	# ad hoc, as Ember.app (Apple chips run nothing unsigned)
	codesign --force --deep --sign - "$DEST/RetroArch.app"
	lipo -archs "$DEST/RetroArch.app/Contents/MacOS/RetroArch"
	;;
esac

# ---------- menu icons, controller setups, screen filters ----------
echo "==> RetroArch's menu icons, controller setups and filters"
checkout assets libretro/retroarch-assets "$ASSETS_VERSION" ozone
rm -rf "$DEST/assets"; mkdir -p "$DEST/assets"; cp -R "$WORK/assets/ozone" "$DEST/assets/"
cp "$WORK/assets/COPYING" "$DEST/licenses/assets-COPYING"
checkout autoconfig libretro/retroarch-joypad-autoconfig "$AUTOCONF_VERSION"
rm -rf "$DEST/autoconfig"; mkdir -p "$DEST/autoconfig"
case $SYS in windows) pads="xinput dinput" ;; macos) pads="mfi hid" ;; esac
for d in $pads; do if [ -d "$WORK/autoconfig/$d" ]; then cp -R "$WORK/autoconfig/$d" "$DEST/autoconfig/"; fi; done
cp "$WORK/autoconfig/COPYING" "$DEST/licenses/autoconfig-COPYING"
checkout shaders libretro/glsl-shaders "$SHADERS_VERSION" $SHADER_DIRS
rm -rf "$DEST/shaders"; mkdir -p "$DEST/shaders"
for d in $SHADER_DIRS; do cp -R "$WORK/shaders/$d" "$DEST/shaders/"; done

# ---------- cores ----------
BB=https://buildbot.libretro.com/nightly
fetch() {           # url file
	curl -fsSL --retry 3 --connect-timeout 20 -o "$2" "$1"
}
got= missing=
if [ -n "$CORES" ]; then
	echo "==> Cores from buildbot.libretro.com"
	mkdir -p "$DEST/cores"
	T=$WORK/dl; rm -rf "$T"; mkdir -p "$T"
	for c in $CORES; do
		case $SYS in
		windows)
			f=${c}_libretro.dll
			if fetch "$BB/windows/x86_64/latest/$f.zip" "$T/$f.zip" && unzip -qo "$T/$f.zip" -d "$T" && [ -f "$T/$f" ]; then
				mv "$T/$f" "$DEST/cores/"; got="$got $c"
			else missing="$missing $c"; fi ;;
		macos)
			# one file for both chips, as RetroArch's update-cores.sh makes them
			f=${c}_libretro.dylib; parts=()
			for a in arm64 x86_64; do
				mkdir -p "$T/$a"
				if fetch "$BB/apple/osx/$a/latest/$f.zip" "$T/$a/$f.zip" && unzip -qo "$T/$a/$f.zip" -d "$T/$a" && [ -f "$T/$a/$f" ]; then
					parts+=("$T/$a/$f")
				fi
			done
			if [ ${#parts[@]} -gt 0 ] && lipo -create "${parts[@]}" -output "$DEST/cores/$f"; then
				codesign --force --sign - "$DEST/cores/$f" >/dev/null 2>&1 || true
				got="$got $c"; [ ${#parts[@]} = 2 ] || echo "    $c: one chip only"
			else missing="$missing $c"; fi ;;
		esac
	done
	# PPSSPP's fonts and shaders (Ember copies them into the BIOS folder)
	case " $got " in *" ppsspp "*)
		if fetch https://buildbot.libretro.com/assets/system/PPSSPP.zip "$T/PPSSPP.zip" && unzip -qo "$T/PPSSPP.zip" -d "$T/ppsspp-sys"; then
			rm -rf "$DEST/ppsspp"; cp -R "$T/ppsspp-sys/PPSSPP" "$DEST/ppsspp"
		else echo "    PPSSPP's system files didn't download"; fi ;;
	esac
	rm -rf "$T"
	echo "    got:$got"
	[ -z "$missing" ] || echo "    NOT downloaded (left out):$missing"
fi

# ---------- what this is ----------
cat > "$DEST/retroarch-ember.txt" << EOF
Ember's RetroArch

This is RetroArch $RA_VERSION (https://www.retroarch.com, GPL-3.0, see
licenses/retroarch-COPYING) with Ember's changes, built for Ember. Its source
is RetroArch's tag v$RA_VERSION (commit $RA_COMMIT) and the patches in
external/package/retroarch of https://github.com/wilsonsamiano/emberos.
Ember reads this file to know that its own RetroArch is here (SELECT + R2
then steps through fast-forward speeds), so keep it beside the program.

The cores in "cores" are libretro's nightly builds from buildbot.libretro.com
(each under its own license; see https://docs.libretro.com/development/licenses/).
EOF
echo "==> $DEST"
