#!/usr/bin/env python3
"""ember-push: send the freshly built EmberOS to an RG34XX over Wi-Fi.

On the device open Settings > Update first; it then accepts an update.
Usage:  make push            (finds the device on your network)
        make push IP=192.168.1.50
Only outgoing connections are made, so the PC firewall needs no changes.
"""
import concurrent.futures, gzip, hashlib, http.client, ipaddress, os, shutil, socket, subprocess, sys, time

IMAGES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "output", "images")
CACHE = os.path.join(IMAGES, "update")
PORT = int(os.environ.get("EMBER_PORT", "80"))


def version_of(host, timeout=1.5):
    try:
        c = http.client.HTTPConnection(host, PORT, timeout=timeout)
        c.request("GET", "/api/version")
        r = c.getresponse()
        body = r.read(200).decode(errors="replace").strip()
        return body if r.status == 200 and body.startswith("EmberOS") else None
    except OSError:
        return None


def local_networks():
    nets = []
    try:
        out = subprocess.run(["ip", "-4", "-o", "addr", "show", "scope", "global"], capture_output=True, text=True).stdout
    except OSError:
        return nets
    for line in out.splitlines():
        parts = line.split()
        if "inet" not in parts or parts[1].startswith(("docker", "br-", "veth", "virbr", "tailscale")):
            continue
        iface = ipaddress.ip_interface(parts[parts.index("inet") + 1])
        net = iface.network if iface.network.prefixlen >= 24 else ipaddress.ip_network(f"{iface.ip}/24", strict=False)
        nets.append((net, iface.ip))
    return nets


def find_device():
    hosts = [str(h) for net, me in local_networks() for h in net.hosts() if h != me]
    print(f"Looking for EmberOS on your network ({len(hosts)} addresses)...")
    with concurrent.futures.ThreadPoolExecutor(64) as ex:
        for host, ver in zip(hosts, ex.map(version_of, hosts)):
            if ver:
                return host, ver
    return None, None


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def build_bundle():
    boot, root = os.path.join(IMAGES, "boot.vfat"), os.path.realpath(os.path.join(IMAGES, "rootfs.ext4"))
    for p in (boot, root):
        if not os.path.exists(p):
            sys.exit("No build found - run `make` first.")
    os.makedirs(CACHE, exist_ok=True)
    manifest = os.path.join(CACHE, "manifest")
    newest = max(os.path.getmtime(boot), os.path.getmtime(root))
    if os.path.exists(manifest) and os.path.getmtime(manifest) > newest:
        return
    print("Packing the update (one time per build)...")
    for src, name in ((boot, "boot.vfat.gz"), (root, "rootfs.ext4.gz")):
        with open(src, "rb") as fi, gzip.open(os.path.join(CACHE, name), "wb", compresslevel=3) as fo:
            shutil.copyfileobj(fi, fo, 1 << 20)
    tree = os.path.join(IMAGES, "..", "target", "etc", "emberos-version")
    version = open(tree).read().strip() if os.path.exists(tree) else time.strftime("%Y.%m.%d-%H%M")
    with open(manifest + ".tmp", "w") as m:
        m.write(f"version={version}\ndevice=rg34xx\n")
        m.write(f"boot_size={os.path.getsize(boot)}\nboot_sha256={sha256(boot)}\n")
        m.write(f"rootfs_size={os.path.getsize(root)}\nrootfs_sha256={sha256(root)}\n")
    os.replace(manifest + ".tmp", manifest)


def put(host, name):
    path = os.path.join(CACHE, name)
    size = os.path.getsize(path)
    c = http.client.HTTPConnection(host, PORT, timeout=60)
    c.putrequest("PUT", f"/api/update?name={name}")
    c.putheader("Content-Length", str(size))
    c.endheaders()
    sent, t0, shown = 0, time.time(), -1
    with open(path, "rb") as f:
        for b in iter(lambda: f.read(1 << 16), b""):
            c.send(b)
            sent += len(b)
            if size > 1 << 20 and 100 * sent // size != shown:
                shown = 100 * sent // size
                rate = sent / max(time.time() - t0, 0.1) / 1e6
                print(f"\r  {name}: {100 * sent // size:3d}%  ({sent / 1e6:.0f}/{size / 1e6:.0f} MB, {rate:.1f} MB/s)", end="", flush=True)
    r = c.getresponse()
    body = r.read().decode(errors="replace").strip()
    if size > 1 << 20:
        print()
    if r.status != 200:
        sys.exit(f"Device refused {name}: {body}")


def main():
    host = os.environ.get("IP") or (sys.argv[1] if len(sys.argv) > 1 else "")
    if host:
        ver = version_of(host, 3)
        if not ver:
            sys.exit(f"No EmberOS device answering at {host}. Is it on Wi-Fi with Settings > Update open?")
    else:
        host, ver = find_device()
        if not host:
            sys.exit("Couldn't find the device. Open Settings > Update on it (it shows its address), then: make push IP=<address>")
    print(f"Found {ver} at {host}")
    dev = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".dev")
    if os.path.isdir(dev):
        with open(os.path.join(dev, "last_ip"), "w") as f:
            f.write(host + "\n")
    build_bundle()
    new = open(os.path.join(CACHE, "manifest")).read().split("\n")[0].split("=", 1)[1]
    print(f"Sending EmberOS {new}...")
    put(host, "manifest")
    put(host, "boot.vfat.gz")
    put(host, "rootfs.ext4.gz")
    c = http.client.HTTPConnection(host, PORT, timeout=10)
    c.request("POST", "/api/update-done")
    r = c.getresponse()
    if r.status != 200:
        sys.exit("Device refused the update: " + r.read().decode(errors="replace"))
    print("Sent. Now press A on the device to install (your games and saves are kept).")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        sys.exit(1)
