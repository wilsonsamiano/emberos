# Ember Flasher

Writes Ember OS to a microSD card or USB drive, without third-party imaging
tools. Linux, Windows and macOS.

## Downloads

Each release of Ember OS carries ready-to-run copies (nothing else to install):

| System | File | Start it |
|--------|------|----------|
| Linux (x86_64) | `ember-flasher-linux-x86_64.tar.gz` | unpack, run `ember-flasher-gui`; writing asks for your password (pkexec) |
| Windows 10/11 | `ember-flasher-windows-x86_64.zip` | unzip, run `Ember Flasher.exe`, answer Yes to the administrator prompt |
| macOS 11+ (Apple silicon and Intel) | `ember-flasher-macos.dmg` | drag to Applications; writing asks for an administrator password |

They aren't signed by a paid certificate yet, so the first start warns:
on Windows SmartScreen says "Windows protected your PC" (More info, Run
anyway); on macOS right-click the app and choose Open. Downloading Ember OS
uses the `curl` program, which Windows 10 and newer, macOS and nearly every
Linux have.

Building it yourself:

    make -C flasher                       # needs a C compiler, liblzma and zlib headers
    ./flasher/ember-flasher flash --model rg34xx

That downloads the newest `rg34xx` card image from GitHub Releases, checks it
against the release's `SHA256SUMS`, asks which card to use, asks for your
password, writes it, and reads the whole card back to make sure it matches.

## The window app

    make -C flasher gui                   # also needs SDL2 and SDL2_ttf
    ./flasher/ember-flasher-gui

Three steps, like Etcher: **Ember OS for** (a device from the newest release,
or an image file on this computer), **Card** (removable drives only; when
just one is plugged in it's picked for you), **Flash!**. Then it shows the
download, the write and the read-back check, and says when the card can be
taken out. It looks like the Ember launcher and works with a finger (swipe
to scroll), a mouse, a keyboard (arrows, Enter, Esc) or a game controller (D-pad, A, B). You can
also drop an image file on the window, or start it with one:
`ember-flasher-gui IMAGE`, `--model rg34xx`, `--no-verify`, `--allow-loop`.

The app runs as you. It downloads and checks the image itself, then starts
`ember-flasher flash --elevated --machine` with admin rights (polkit's own
password dialog), reads its progress, and tells it to stop if you press Stop
or close the app. The writer checks the drive again on its own, so the app
can't make it write a disk the command line wouldn't. `ember-flasher` has to
be next to `ember-flasher-gui` (both are installed by `make install-gui`,
with the font, icon and a menu entry).

On a high-resolution screen the window follows the display's scale and is drawn
with all of the screen's pixels. On Wayland it opens as a Wayland window for
that (X11 when Wayland can't be used; `SDL_VIDEODRIVER=x11` forces it). On X11
the scale is the desktop's own setting (`Xft.dpi`), or else worked out from the
screen's size.

## Updates

The window app updates itself, apart from Ember OS. When it starts it looks at
this repository's release `flasher`; a newer version is downloaded in the
background and *Update and restart* appears at the top, with a line about what
is new. Nothing changes until you press it, and it isn't there while a card is
being written.

- A download counts only when its size and SHA-256 match the published list and
  both of its programs have run on this computer.
- The old version steps aside only when the new one has its window open. If it
  doesn't start, the old one is put back.
- Installed where only an administrator can write (`make install-gui`), it asks
  for your password. A copy in `/usr/bin` is left to the system's packages, and
  on a Mac the app has to be out of the disk image first.

**To release a version**, raise `EF_BUILD` and write the news line in
`src/version.h`. Once that is on `main` and all three systems have built,
`.github/workflows/flasher-release.yml` publishes it, the list
(`flasher.manifest`) last. Version 2 is the first that can update itself.
`tests/update-test.sh` goes through good, damaged and crashing updates; on Linux
and macOS `EMBER_FLASHER_UPDATE_URL` points a test elsewhere.

## The command line

    ember-flasher list [--all]                 drives it can write (--all: every disk, and why it isn't offered)
    ember-flasher models [--release TAG]       devices with images in the newest release
    ember-flasher flash IMAGE [DRIVE]          write an image file: .img, .img.xz, .img.gz or .iso
    ember-flasher flash --model NAME [DRIVE]   download the newest image for a device and write it
    ember-flasher download --model NAME        only download and check it

Options: `--release TAG` (an older release), `--sums FILE` (check a local image
against this SHA256SUMS; by default one next to the image is used),
`--no-verify`, `--yes` (don't ask before erasing), `--allow-loop` (testing).

## Safety

- Only removable drives are offered: USB drives and card readers, and SD cards
  in a built-in slot. Internal disks, NVMe, built-in eMMC, and any disk the
  computer is running from (`/`, `/boot`, `/home`, swap, LVM/LUKS/RAID members,
  live-USB media) are never offered and are refused even if named directly.
- Before erasing, you type the drive's name (`sdb`) to confirm.
- The drive is checked again with admin rights right before writing, opened
  exclusively (so nothing mounted can be written over), and its partitions
  are unmounted first.
- The image's size is checked against the card before anything is written.
- After writing, the card is read back without the cache and its SHA-256 is
  compared with the image's. A mismatch usually means a failing or fake card.

## How it's built

| File | What |
|------|------|
| `src/main.c` | command line: picking the drive, confirming, progress |
| `src/flash.c` | writing and reading back; the same on every system |
| `src/image.c` | streams the image: raw, xz (liblzma) or gzip (zlib), told apart by their first bytes; reads the uncompressed size from the xz index |
| `src/sha256.c` | SHA-256, no crypto library needed |
| `src/sums.c` | `SHA256SUMS` files |
| `src/fetch.c` | GitHub Releases, through the `curl` program |
| `src/platform.h` | what each system provides: drives, unmounting, opening, admin rights |
| `src/linux/platform-linux.c` | Linux: `/sys/block`, `/proc/self/mountinfo`, udisks for unmounting as you, pkexec (polkit) for admin rights, sudo when polkit is missing |
| `data/*.policy.in` | polkit action, so the password prompt names Ember Flasher (`make install`) |
| `src/gui/app.c` | the window app: the three steps, lists, progress, mouse/keyboard/controller |
| `src/gui/draw.c` | drawing with SDL: Ember's colours, rounded panels, text; scales to the window |
| `src/gui/update.c` | the app updating itself: see Updates |
| `src/version.h` | the version number that releases an update |
| `src/gui/job.c` | the app's background work: download/check, then running the writer with admin rights |
| `data/ember-flasher.desktop.in` | menu entry (`make install-gui`) |
| `src/posix/proc-posix.c` | Linux and macOS: running programs (curl, the writer), small helpers |
| `src/windows/platform-win32.c` | Windows: `\\.\PhysicalDriveN`, bus type from `IOCTL_STORAGE_QUERY_PROPERTY` (USB or SD only), volumes locked and dismounted, sector-aligned writes, the disk Windows runs from refused |
| `src/windows/*.manifest`, `*.rc` | the window app asks for administrator rights when it starts (UAC); the command line asks only for `flash` |
| `src/macos/platform-macos.c` | macOS: Disk Arbitration (USB and SD card readers only; the startup disk refused), `diskutil unmountDisk`, `/dev/rdiskN` opened through `authopen`, which asks for the password |
| `tools/get-deps.sh` | builds SDL2, SDL2_ttf, xz and zlib as static libraries (pinned versions, SHA-256 checked) |
| `tools/package.sh` | packs the downloads (`make package TARGET=linux\|windows\|macos`) |

The program runs as you; only the writing step runs again with admin rights
(`ember-flasher flash --elevated IMAGE DRIVE`), and it checks the drive again
itself.

## Tests

    sudo make -C flasher test

Checks SHA-256 against the standard test vectors, then uses loop devices
(files standing in for cards) to write raw, xz and gzip images and compare
them byte for byte; refuse a card that's too small, a damaged download, a
corrupt xz, a loop device without `--allow-loop` and the system disk; unmount
a mounted card first; write with `--no-verify`; and check the window app's writer mode: its progress
lines, stopping when told to, and stopping before writing anything when the
app has gone away.

## Other systems

All three share everything but the platform file. The downloads are built by
`.github/workflows/flasher-release.yml` (Linux on Ubuntu 22.04, Windows
cross-compiled with MinGW, macOS on GitHub's macOS runner) and attached to a
release when it's published; it can also be run by hand for an existing tag.

    sh flasher/tools/get-deps.sh windows      # once; needs cmake and MinGW
    make -C flasher package TARGET=windows    # flasher/dist/ember-flasher-windows-x86_64.zip

What's been tried: Linux writes real cards (RG34XX boots). The Windows build
has only run under Wine (drive list, refusing the system disk, the window
app, checking images); it has not written a real card on Windows yet. The
macOS build has never run on a Mac: CI compiles and packs it, and the first
real test is a Mac with a card reader.
