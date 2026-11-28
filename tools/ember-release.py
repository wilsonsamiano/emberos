#!/usr/bin/env python3
"""ember-release: pack a release build for GitHub.

Build it first with `make release` (or EMBER_RELEASE=1 make), which leaves the
developer SSH key out. Writes output/release/:
  emberos-rg34xx-<version>.img.xz   full card image, for flashing a new card
  rg34xx.manifest, rg34xx.boot.vfat.gz, rg34xx.rootfs.ext4.gz
                                    what Settings > Update downloads
  SHA256SUMS
Usage:  tools/ember-release.py            pack only
        tools/ember-release.py --publish TAG "Title" [--prerelease]
                                    also create the GitHub release (gh CLI)
"""
import hashlib, os, shutil, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import importlib.util
spec = importlib.util.spec_from_file_location("ember_push", os.path.join(HERE, "ember-push.py"))
push = importlib.util.module_from_spec(spec)
spec.loader.exec_module(push)

IMAGES = push.IMAGES
OUT = os.path.join(IMAGES, "..", "release")
TARGET = os.path.join(IMAGES, "..", "target")
DEVICE = "rg34xx"


def sha256(p):
    return push.sha256(p)


def main():
    if os.path.exists(os.path.join(TARGET, "root", ".ssh", "authorized_keys")):
        sys.exit("This build has the developer SSH key in it. Build with `make release` first.")
    version = open(os.path.join(TARGET, "etc", "emberos-version")).read().strip()
    push.build_bundle()
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    for name in ("manifest", "boot.vfat.gz", "rootfs.ext4.gz"):
        shutil.copy(os.path.join(push.CACHE, name), os.path.join(OUT, f"{DEVICE}.{name}"))
    short = version.split(" ")[0]
    img = os.path.join(OUT, f"emberos-{DEVICE}-{short}.img.xz")
    print("Compressing the card image...")
    with open(img, "wb") as fo:
        subprocess.run(["xz", "-T0", "-6", "-c", os.path.join(IMAGES, "emberos-rg34xx.img")], stdout=fo, check=True)
    files = sorted(os.listdir(OUT))
    with open(os.path.join(OUT, "SHA256SUMS"), "w") as f:
        for n in files:
            f.write(f"{sha256(os.path.join(OUT, n))}  {n}\n")
    print(f"EmberOS {version} packed in {os.path.realpath(OUT)}")
    for n in sorted(os.listdir(OUT)):
        print(f"  {n}  {os.path.getsize(os.path.join(OUT, n)) // 1024} KB")

    if len(sys.argv) >= 4 and sys.argv[1] == "--publish":
        tag, title = sys.argv[2], sys.argv[3]
        notes = os.path.join(HERE, "..", "RELEASE_NOTES.md")
        cmd = ["gh", "release", "create", tag, "--title", title]
        cmd += ["--notes-file", notes] if os.path.exists(notes) else ["--notes", title]
        if "--prerelease" in sys.argv:
            cmd.append("--prerelease")
        cmd += [os.path.join(OUT, n) for n in sorted(os.listdir(OUT))]
        subprocess.run(cmd, check=True)


if __name__ == "__main__":
    main()
