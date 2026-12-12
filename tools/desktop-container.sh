#!/bin/bash
# tools/desktop-container.sh - build the Linux desktop app and package it inside
# an older distribution (Debian 12, glibc 2.36), so the package runs on any
# distribution from about 2022 on, not only ones as new as this computer.
#   tools/desktop-container.sh          build + package (output/release)
#   tools/desktop-container.sh shell    a shell in the build container
# Builds into output/desktop-portable, beside the native output/desktop.
# Needs podman or docker; the first run builds RetroArch and every core.
set -e

TOP=$(cd "$(dirname "$0")/.." && pwd)
IMAGE=ember-desktop-build:bookworm
ENGINE=${EMBER_CONTAINER:-$(command -v podman || command -v docker || true)}
[ -n "$ENGINE" ] || { echo "Install podman or docker first"; exit 1; }

# the build image: compilers and the -dev packages of everything the app,
# RetroArch and the cores link to (their libraries are then bundled)
if ! "$ENGINE" image inspect "$IMAGE" >/dev/null 2>&1; then
	echo "==> Making the build image $IMAGE..."
	"$ENGINE" build -t "$IMAGE" -f - "$TOP/tools" <<'EOF'
FROM docker.io/library/debian:12
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
    build-essential pkg-config cmake nasm git curl ca-certificates patch file xz-utils bzip2 unzip python3 patchelf \
    libsdl2-dev libsdl2-ttf-dev libqrencode-dev \
    libasound2-dev libpulse-dev libfreetype-dev libfontconfig-dev libudev-dev libgl-dev libegl-dev \
    libwayland-dev wayland-protocols libxkbcommon-dev libx11-dev libx11-xcb-dev libxcb1-dev libxext-dev \
    libxxf86vm-dev libxinerama-dev libxrandr-dev libxi-dev libxss-dev liblzma-dev zlib1g-dev \
 && rm -rf /var/lib/apt/lists/*
EOF
fi

# the repository at the same path inside, files owned by the user outside
case $(basename "$ENGINE") in
podman) USERARGS=(--userns=keep-id) ;;
*) USERARGS=(--user "$(id -u):$(id -g)") ;;
esac
RUN=("$ENGINE" run --rm -i "${USERARGS[@]}" -v "$TOP:$TOP:z" -w "$TOP" -e HOME=/tmp -e TOP="$TOP" -e APPIMAGE -e APPIMAGETOOL)
[ -t 0 ] && RUN+=(-t)

if [ "${1:-}" = shell ]; then exec "${RUN[@]}" "$IMAGE" bash; fi

VERSION=$(git -C "$TOP" describe --always --dirty 2>/dev/null || echo development)
"${RUN[@]}" -e VERSION="$VERSION" "$IMAGE" bash -euc '
	git config --global --add safe.directory "$TOP"
	D=$TOP/output/desktop-portable
	export EMBER_DESKTOP_WORK=$TOP/output/desktop-portable-build
	export PKG_CONFIG_PATH=$EMBER_DESKTOP_WORK/sdl/lib/pkgconfig
	mkdir -p "$D"
	pkg-config --exists SDL2_image || tools/desktop-emulators.sh "$D" sdl2_image
	tools/desktop-emulators.sh "$D"
	make -C launcher -B install-desktop PREFIX="$D" VERSION="$VERSION"
	make -C games install-desktop PREFIX="$D" BUILD="$D/build"
	# the binaries in launcher/ are this build'"'"'s: the next native build makes its own
	make -C launcher clean >/dev/null
	EMBER_DESKTOP_DIR=$D EMBER_PACKAGE_VERSION=$VERSION tools/desktop-package.sh
'
