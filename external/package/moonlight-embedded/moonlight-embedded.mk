# Moonlight: stream games from a PC running Sunshine or NVIDIA GameStream
# the release tarball is flattened (every folder merged into one), so use git
MOONLIGHT_EMBEDDED_VERSION = v2.7.1
MOONLIGHT_EMBEDDED_SITE = https://github.com/moonlight-stream/moonlight-embedded.git
MOONLIGHT_EMBEDDED_SITE_METHOD = git
MOONLIGHT_EMBEDDED_GIT_SUBMODULES = YES
MOONLIGHT_EMBEDDED_LICENSE = GPL-3.0+
MOONLIGHT_EMBEDDED_LICENSE_FILES = LICENSE
MOONLIGHT_EMBEDDED_DEPENDENCIES = sdl2 ffmpeg opus libevdev udev avahi expat libcurl openssl util-linux alsa-lib
MOONLIGHT_EMBEDDED_CONF_OPTS = -DENABLE_X11=OFF -DENABLE_CEC=OFF -DENABLE_PULSE=OFF -DENABLE_SDL=ON -DENABLE_FFMPEG=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5

$(eval $(cmake-package))
