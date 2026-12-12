# Ember Flasher

Writes Ember OS to a microSD card or USB drive, without third-party imaging
tools. Linux for now; Windows and macOS are planned (see "Other systems").

    make -C flasher                       # needs a C compiler, liblzma and zlib headers
    ./flasher/ember-flasher flash --model rg34xx

That downloads the newest `rg34xx` card image from GitHub Releases, checks it
against the release's `SHA256SUMS`, asks which card to use, asks for your
password, writes it, and reads the whole card back to make sure it matches.

    ember-flasher list [--all]                 drives it can write (--all: every disk, and why it isn't offered)
    ember-flasher models [--release TAG]       devices with images in the newest release
    ember-flasher flash IMAGE [DRIVE]          write an image file: .img, .img.xz or .img.gz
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

The program runs as you; only the writing step runs again with admin rights
(`ember-flasher flash --elevated IMAGE DRIVE`), and it checks the drive again
itself.

## Tests

    sudo make -C flasher test

Checks SHA-256 against the standard test vectors, then uses loop devices
(files standing in for cards) to write raw, xz and gzip images and compare
them byte for byte; refuse a card that's too small, a damaged download, a
corrupt xz, a loop device without `--allow-loop` and the system disk; unmount
a mounted card first; and write with `--no-verify`.

## Other systems

The plan for each, behind `platform.h`:

- **Windows**: drives from `SetupDiGetClassDevs` / `IOCTL_STORAGE_QUERY_PROPERTY`
  (bus type USB or SD), `FSCTL_LOCK_VOLUME` and `FSCTL_DISMOUNT_VOLUME` on each
  volume, `\\.\PhysicalDriveN` opened with `FILE_FLAG_NO_BUFFERING` (sector-
  aligned writes), and a manifest asking for administrator rights.
- **macOS**: drives from DiskArbitration (external, removable), `diskutil
  unmountDisk`, `/dev/rdiskN` opened through `authopen` for admin rights.
