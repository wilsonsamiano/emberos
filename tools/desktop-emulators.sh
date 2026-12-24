#!/bin/bash
# desktop-emulators.sh DEST [core...] - builds the emulators the desktop launcher
# brings along, from the same sources as the console's:
#   DEST/lib/ember/retroarch           RetroArch with only the parts Ember uses
#   DEST/lib/ember/cores/*_libretro.so
#   DEST/lib/ember/{assets,shaders,autoconfig,ppsspp,licenses}
# With core names: only those ("retroarch", "data" and "sdl2_image" are names too). What is
# already built for the same source version is kept; a core that fails to build
# is reported and left out.
set -u
DEST=${1:?usage: desktop-emulators.sh DEST [core...]}; shift
TOP=$(cd "$(dirname "$0")/.." && pwd)
DL=$TOP/third_party/buildroot/dl
WORK=${EMBER_DESKTOP_WORK:-$TOP/output/desktop-build}
LIB=$DEST/lib/ember
JOBS=$(nproc)
mkdir -p "$WORK" "$LIB/cores" "$LIB/licenses"
unset CC CXX LD AR CFLAGS CXXFLAGS LDFLAGS 2>/dev/null

CORES="gambatte mgba fceumm snes9x2010 genesis_plus_gx pcsx_rearmed picodrive mupen64plus_next desmume2015
mednafen_vb ppsspp flycast fbneo mame2003_plus mednafen_pce_fast mednafen_ngp mednafen_wswan stella2014 prosystem handy bluemsx"
# better ones for a computer, which the console doesn't have; their sources are
# downloaded here (core, GitHub project, version, checksum)
BETTER="mednafen_psx_hw snes9x melonds"
EXTRA="
mednafen_psx_hw libretro/beetle-psx-libretro b76bfc5f3ea1e4894aa4dda5682cb3326d977921 be39a7631dd96045cb4effcf8a75882e52e52530f6f50bcfe7e30f46bd4ac082
snes9x libretro/snes9x 204ea1c0b851f960cbf223075eb1c25641cb483c 506b07a775401f9357258fdae0fb0638a6e0f82093657d294aa51c046dcee67c
melonds libretro/melonDS 4081e8358e66f1ea11879560be6b813dfeaab75a 99950fba5385d03581f4416320ff1ba11f9f5675a1bfbca6605ff0e695b6c60a
"
fetch_extra() {         # core: gets its source when it isn't there; checks it
	local repo ver sum f
	read -r repo ver sum < <(echo "$EXTRA" | sed -n "s/^$1 //p")
	[ -n "$repo" ] || return 0
	f=$DL/$(pkg_of "$1")/$(pkg_of "$1")-$ver.tar.gz
	if [ ! -f "$f" ]; then
		mkdir -p "$(dirname "$f")"
		curl -fsSL --retry 3 -o "$f.part" "https://codeload.github.com/$repo/tar.gz/$ver" && mv "$f.part" "$f" || return 1
	fi
	echo "$sum  $f" | sha256sum -c --quiet || { echo "$f is not the expected file"; return 1; }
}
pkg_of() {
	case $1 in
	mednafen_psx_hw) echo libretro-mednafen-psx-hw ;;
	mednafen_*) echo "libretro-beetle-${1#mednafen_}" | tr _ - ;;
	retroarch|sdl2_image) echo "$1" ;;
	*) echo "libretro-$1" | tr _ - ;;
	esac
}
tarball() { ls -t "$DL/$1"/*.tar.gz 2>/dev/null | head -1; }
# unpack the source afresh; prints nothing, sets SRC
unpack() {
	local t; t=$(tarball "$1")
	[ -n "$t" ] || { make -s -C "$TOP" "$1-source" >/dev/null 2>&1; t=$(tarball "$1"); }
	[ -n "$t" ] || { echo "no source for $1" >&2; return 1; }
	SRC=$WORK/$1; STAMP=$(basename "$t")
	rm -rf "$SRC"; mkdir -p "$SRC"
	tar xzf "$t" -C "$SRC" --strip-components=1
}
# what a build was made from: the source tarball, and for RetroArch Ember's
# patches too (a changed patch builds it again)
stamp() {
	local t; t=$(tarball "$(pkg_of "$1")")
	basename "${t:-none}"
	[ "$1" != retroarch ] || cat "$TOP"/external/package/retroarch/*.patch 2>/dev/null | md5sum | cut -c1-12
}
fresh() { [ -f "$WORK/$1.done" ] && [ "$(cat "$WORK/$1.done")" = "$(stamp "$1")" ]; }
lic() {
	find "$SRC" -maxdepth 2 -type f \( -iname 'license*' -o -iname 'copying*' -o -iname 'copyright*' \) | head -4 |
		while read -r f; do cp "$f" "$LIB/licenses/$1-$(basename "$f")"; done; return 0
}

build_retroarch() {
	unpack retroarch || return 1
	cd "$SRC" || return 1
	# Ember's own changes, the same as the handheld's
	for p in "$TOP"/external/package/retroarch/*.patch; do [ -f "$p" ] && { patch -p1 -s < "$p" || return 1; }; done
	# kept: windows (Wayland, X11), OpenGL, sound (PulseAudio/PipeWire, ALSA),
	# controllers (udev), the two menus Ember offers, achievements and netplay
	./configure --prefix=/usr --enable-wayland --enable-x11 --enable-egl --enable-opengl --enable-opengl_core --enable-alsa --enable-pulse \
		--enable-udev --enable-threads --enable-freetype --enable-rgui --enable-ozone \
		--disable-materialui --disable-xmb --disable-qt --disable-ffmpeg --disable-discord --disable-v4l2 --disable-vulkan --disable-kms \
		--disable-sdl --disable-sdl2 --disable-jack --disable-oss --disable-roar --disable-al --disable-ssa --disable-sixel --disable-caca \
		--disable-pipewire --disable-systemd --disable-libusb --disable-hid --disable-cdrom --disable-bluetooth \
		--disable-update_cores --disable-update_core_info --disable-online_updater --disable-update_assets --disable-steam --disable-microphone --disable-translate --disable-vg --disable-cg --disable-imageviewer --disable-videoprocessor --disable-rpiled --disable-tinyalsa --disable-audioio --disable-rsound --disable-networkgamepad --disable-libdecor &&
	make -j"$JOBS" && strip -o "$LIB/retroarch" retroarch && chmod 755 "$LIB/retroarch" && lic retroarch &&
	# tells Ember this is its own RetroArch (desktop.h dk_ff_steps_ok)
	printf 'Ember'"'"'s RetroArch: RetroArch %s with the patches in external/package/retroarch\nof https://github.com/wilsonsamiano/emberos (GPL-3.0, licenses/retroarch-*).\n' \
		"$(sed -n 's/^RETROARCH_VERSION *= *//p' "$TOP/external/package/retroarch/retroarch.mk")" > "$LIB/retroarch-ember.txt"
}

# SDL_image as a static library (PNG and JPEG only) for the launcher and games,
# on computers without it
build_sdl2_image() {
	unpack sdl2_image || return 1
	local P=$WORK/sdl o=$WORK/sdl2_image-o f
	rm -rf "$P" "$o"; mkdir -p "$P/include/SDL2" "$P/lib/pkgconfig" "$o"
	cp "$SRC/include/SDL_image.h" "$P/include/SDL2/"
	for f in "$SRC"/src/IMG*.c; do
		gcc -O2 -fPIC -w -I"$SRC/include" -I"$SRC/src" $(pkg-config --cflags sdl2) -DUSE_STBIMAGE -DLOAD_PNG -DLOAD_JPG -DLOAD_BMP \
			-DSDL_IMAGE_SAVE_PNG=1 -DSDL_IMAGE_SAVE_JPG=0 -c "$f" -o "$o/$(basename "$f" .c).o" || return 1
	done
	ar rcs "$P/lib/libSDL2_image.a" "$o"/*.o && rm -rf "$o" && lic sdl2_image
	printf 'prefix=%s\nName: SDL2_image\nDescription: SDL_image (static)\nVersion: 2.8.12\nRequires: sdl2\nCflags: -I${prefix}/include/SDL2\nLibs: -L${prefix}/lib -lSDL2_image -lm\n' "$P" > "$P/lib/pkgconfig/SDL2_image.pc"
}

# the Makefile cores: folder in the source, makefile, options
mk() {
	local core=$1 dir=$2 file=$3; shift 3
	cd "$SRC/$dir" || return 1
	make -j"$JOBS" ${file:+-f "$file"} platform=unix "$@" || return 1
	strip --strip-unneeded -o "$LIB/cores/${core}_libretro.so" "${core}_libretro.so"
}
cm() {          # core, built file, cmake options
	local core=$1 so=$2; shift 2
	cmake -S "$SRC" -B "$SRC/b" -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 "$@" && cmake --build "$SRC/b" -j"$JOBS" || return 1
	strip --strip-unneeded -o "$LIB/cores/${core}_libretro.so" "$(find "$SRC/b" -name "$so" | head -1)"
}
build_core() {
	local c=$1 A; A=$(uname -m)
	fetch_extra "$c" || return 1
	unpack "$(pkg_of "$c")" || return 1
	case $c in
	mednafen_psx_hw) mk "$c" . "" HAVE_HW=1 HAVE_LIGHTREC=1 ;;
	snes9x) mk "$c" libretro "" ;;
	melonds) mk "$c" . "" ;;
	gambatte|fceumm|snes9x2010|genesis_plus_gx|bluemsx|picodrive) mk "$c" . Makefile.libretro ;;
	pcsx_rearmed) case $A in x86_64) mk "$c" . Makefile.libretro DYNAREC=lightrec HAVE_PHYSICAL_CDROM=0 ;; *) mk "$c" . Makefile.libretro HAVE_PHYSICAL_CDROM=0 ;; esac ;;
	# the recompiler is written for nasm; without it N64 games run slowly
	mupen64plus_next)
		if [ "$A" = x86_64 ] && command -v nasm >/dev/null; then mk "$c" . "" WITH_DYNAREC=x86_64 HAVE_PARALLEL_RSP=0 HAVE_PARALLEL_RDP=0
		else echo "nasm is not installed: N64 without its recompiler"; mk "$c" . "" CC="gcc -DNO_ASM" CXX="g++ -DNO_ASM" WITH_DYNAREC= HAVE_PARALLEL_RSP=0 HAVE_PARALLEL_RDP=0; fi ;;
	desmume2015) mk "$c" desmume Makefile.libretro DESMUME_JIT=0 DESMUME_JIT_ARM=0 ;;
	fbneo) mk "$c" src/burner/libretro "" ;;
	mgba) cm "$c" mgba_libretro.so -DBUILD_LIBRETRO=ON -DSKIP_LIBRARY=ON -DBUILD_SDL=OFF -DBUILD_QT=OFF -DBUILD_GL=OFF -DBUILD_GLES2=OFF -DBUILD_GLES3=OFF \
		-DUSE_FFMPEG=OFF -DUSE_ZLIB=OFF -DUSE_PNG=OFF -DUSE_LIBZIP=OFF -DUSE_SQLITE3=OFF -DUSE_ELF=OFF -DUSE_LUA=OFF -DUSE_EDITLINE=OFF -DUSE_DISCORD_RPC=OFF ;;
	flycast) cm "$c" flycast_libretro.so -DLIBRETRO=ON -DUSE_GLES=OFF -DUSE_VULKAN=OFF -DUSE_OPENMP=OFF -DBUILD_SHARED_LIBS=OFF ;;
	ppsspp) cm "$c" ppsspp_libretro.so -DLIBRETRO=ON -DUSING_GLES2=OFF -DUSING_X11_VULKAN=OFF -DUSE_WAYLAND_WSI=OFF -DUSE_DISCORD=OFF -DUSE_MINIUPNPC=OFF \
		-DUSE_FFMPEG=ON -DUSE_SYSTEM_FFMPEG=OFF -DHEADLESS=OFF -DUNITTEST=OFF -DSIMULATOR=OFF -DVULKAN=OFF -DBUILD_SHARED_LIBS=OFF -DCMAKE_DISABLE_FIND_PACKAGE_GLEW=ON &&
		rm -rf "$LIB/ppsspp" && cp -r "$SRC/assets" "$LIB/ppsspp" ;;
	*) mk "$c" . "" ;;
	esac && lic "$c"
}
build_data() {
	local p d
	p=retroarch-assets; unpack $p || return 1; rm -rf "$LIB/assets"; mkdir -p "$LIB/assets/ozone"; cp -r "$SRC"/. "$LIB/assets/ozone/"
	p=retroarch-joypad-autoconfig; unpack $p || return 1; rm -rf "$LIB/autoconfig"; mkdir -p "$LIB/autoconfig"; cp -r "$SRC/udev" "$LIB/autoconfig/"
	p=retroarch-shaders; unpack $p || return 1; rm -rf "$LIB/shaders"; mkdir -p "$LIB/shaders"
	for d in $(sed -n 's/^RETROARCH_SHADERS_DIRS *= *//p' "$TOP/external/package/retroarch-shaders/retroarch-shaders.mk"); do cp -r "$SRC/$d" "$LIB/shaders/" || return 1; done
}

bad=
for c in ${@:-retroarch data $CORES $BETTER}; do
	case $c in
	data) f=$LIB/shaders; [ -d "$f" ] && [ $# = 0 ] && continue ;;
	retroarch) f=$LIB/retroarch; [ -f "$LIB/retroarch-ember.txt" ] || f=$LIB/retroarch-ember.txt ;;   # (built before the note was)
	sdl2_image) f=$WORK/sdl/lib/libSDL2_image.a ;;
	*) f=$LIB/cores/${c}_libretro.so ;;
	esac
	if [ "$c" != data ] && [ -f "$f" ] && fresh "$c"; then continue; fi
	printf '%-18s ' "$c"; s=$SECONDS
	case $c in retroarch) fn=build_retroarch ;; data) fn=build_data ;; sdl2_image) fn=build_sdl2_image ;; *) fn="build_core $c" ;; esac
	if ( set +u; $fn ) > "$WORK/$c.log" 2>&1; then
		stamp "$c" > "$WORK/$c.done"
		echo "ok ($((SECONDS - s)) s)"
	else echo "FAILED, see $WORK/$c.log"; rm -f "$WORK/$c.done"; bad="$bad $c"; fi
	rm -rf "$WORK/$(pkg_of "$c")"
done
[ -z "$bad" ] || { echo "Not built:$bad"; exit 1; }
