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


def devices():
    """(id, name, status) from external/board/rg34xx/devices.txt"""
    out = []
    with open(os.path.join(HERE, "..", "external", "board", "rg34xx", "devices.txt")) as f:
        for line in f:
            if line.startswith("#") or "|" not in line:
                continue
            out.append(tuple(x.strip() for x in line.split("|")))
    return out


def gz(src, dst):
    import gzip
    with open(src, "rb") as fi, gzip.open(dst, "wb", compresslevel=6) as fo:
        shutil.copyfileobj(fi, fo, 1 << 20)


def main():
    if os.path.exists(os.path.join(TARGET, "root", ".ssh", "authorized_keys")):
        sys.exit("This build has the developer SSH key in it. Build with `make release` first.")
    version = open(os.path.join(TARGET, "etc", "emberos-version")).read().strip()
    push.build_bundle()
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT)
    short = version.split(" ")[0]
    root = os.path.realpath(os.path.join(IMAGES, "rootfs.ext4"))
    root_size, root_sha = os.path.getsize(root), sha256(root)
    # the system image is the same for every device: published once
    shutil.copy(os.path.join(push.CACHE, "rootfs.ext4.gz"), os.path.join(OUT, f"{DEVICE}.rootfs.ext4.gz"))
    packed = []
    for dev, name, status in devices():
        boot = os.path.join(IMAGES, "boot.vfat" if dev == DEVICE else f"boot-{dev}.vfat")
        img_src = os.path.join(IMAGES, f"emberos-{dev}.img")
        if not (os.path.exists(boot) and os.path.exists(img_src)):
            print(f"  (no build for {dev}, skipped)")
            continue
        print(f"Packing {name} ({status})...")
        packed.append((dev, name, status))
        gz(boot, os.path.join(OUT, f"{dev}.boot.vfat.gz"))
        with open(os.path.join(OUT, f"{dev}.manifest"), "w") as m:
            m.write(f"version={version}\ndevice={dev}\n")
            m.write(f"boot_size={os.path.getsize(boot)}\nboot_sha256={sha256(boot)}\n")
            m.write(f"rootfs_size={root_size}\nrootfs_sha256={root_sha}\nrootfs_file={DEVICE}.rootfs.ext4.gz\n")
        with open(os.path.join(OUT, f"emberos-{dev}-{short}.img.xz"), "wb") as fo:
            subprocess.run(["xz", "-T0", "-6", "-c", img_src], stdout=fo, check=True)
    files = sorted(os.listdir(OUT))
    with open(os.path.join(OUT, "SHA256SUMS"), "w") as f:
        for n in files:
            f.write(f"{sha256(os.path.join(OUT, n))}  {n}\n")
    print(f"Ember OS {version} packed in {os.path.realpath(OUT)}")
    for n in sorted(os.listdir(OUT)):
        print(f"  {n}  {os.path.getsize(os.path.join(OUT, n)) // 1024} KB")

    exp = [name for dev, name, status in packed if status != "supported"]
    if exp:
        print("Experimental (not yet run on the device): " + ", ".join(exp))
    if len(sys.argv) >= 4 and sys.argv[1] == "--publish":
        tag, title = sys.argv[2], sys.argv[3]
        notes = os.path.join(HERE, "..", "RELEASE_NOTES.md")
        # every image in the release should be in the notes' device table, with its status
        text = open(notes).read() if os.path.exists(notes) else ""
        missing = [f"{name} (emberos-{dev}-)" for dev, name, status in packed if f"emberos-{dev}-" not in text]
        if missing:
            print("Warning: RELEASE_NOTES.md doesn't name these images: " + ", ".join(missing))
        cmd = ["gh", "release", "create", tag, "--title", title]
        cmd += ["--notes-file", notes] if os.path.exists(notes) else ["--notes", title]
        if "--prerelease" in sys.argv:
            cmd.append("--prerelease")
        cmd += [os.path.join(OUT, n) for n in sorted(os.listdir(OUT))]
        subprocess.run(cmd, check=True)


if __name__ == "__main__":
    main()
