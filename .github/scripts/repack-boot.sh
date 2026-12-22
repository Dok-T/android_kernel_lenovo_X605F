#!/usr/bin/env bash
# Put the 4.19 kernel of the TB-X605F in a boot.img of the same tablet (Lenovo Android 9 or LineageOS 16.0).
#   repack-boot.sh <Image.gz-dtb> <base boot.img> <output boot.img>
# The ramdisk is kept as it is. The command line gets androidboot.usbconfigfs=true, which this kernel needs for
# USB and ADB. The result has an AVB 1.0 signature with the public AOSP key: the bootloader has to be unlocked.
set -euo pipefail
kernel=$(realpath "$1") base=$(realpath "$2") out=$(realpath -m "$3")
magisk=v31.1
apk_sha=89cefac0a318afa39fb3880c45c87b036c05bc1ebf02a7a715b7f8d7c26ac6e7
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
curl -fsSL --retry 4 --retry-all-errors -o magisk.apk \
  "https://github.com/topjohnwu/Magisk/releases/download/$magisk/Magisk-$magisk.apk"
echo "$apk_sha  magisk.apk" | sha256sum -c --quiet
unzip -p magisk.apk lib/x86_64/libmagiskboot.so > magiskboot
chmod +x magiskboot
mkdir work check
(
  cd work
  ../magiskboot unpack -n -h "$base" 2>/dev/null
  # Image.gz-dtb has its own device tree: those of the 3.18 kernel have to go
  rm -f kernel_dtb
  cp "$kernel" kernel
  sed -i -E '/^cmdline=/{s/ ?androidboot\.usbconfigfs=[a-z]+//g;s/ *$/ androidboot.usbconfigfs=true/}' header
  ../magiskboot repack -n "$base" ../new.img 2>/dev/null
)
# LineageOS images are not signed with AVB 1.0, Lenovo images are signed again by repack
./magiskboot verify new.img 2>/dev/null || ./magiskboot sign-avb1 new.img 2>/dev/null
./magiskboot verify new.img 2>/dev/null
# Read the result with another parser: exact kernel, same ramdisk and addresses, size of the partition
python3 -I - "$kernel" "$base" new.img <<'PY'
import struct, sys

def load(path):
    d = open(path, "rb").read()
    assert d[:8] == b"ANDROID!", path
    ks, ka, rs, ra, ss, sa, ta, ps = struct.unpack_from("<8I", d, 8)
    pad = lambda n: (n + ps - 1) // ps * ps
    cmd = d[64:576].split(b"\0")[0] + d[608:1632].split(b"\0")[0]
    r = ps + pad(ks)
    return {"kernel": d[ps:ps + ks], "ramdisk": d[r:r + rs], "addr": (ka, ra, ta, ps), "second": ss,
            "cmdline": cmd.decode().split(), "size": len(d)}

image = open(sys.argv[1], "rb").read()
base, new = load(sys.argv[2]), load(sys.argv[3])
assert new["kernel"] == image, "kernel differs"
assert new["ramdisk"] == base["ramdisk"] and new["ramdisk"], "ramdisk differs"
assert new["addr"] == base["addr"] and new["second"] == base["second"] == 0, "header differs"
usb = "androidboot.usbconfigfs="
assert new["cmdline"] == [a for a in base["cmdline"] if not a.startswith(usb)] + [usb + "true"], new["cmdline"]
assert new["size"] <= 0x4000000, "larger than the boot partition"
print("kernel %d bytes, ramdisk %d bytes, image %d bytes" % (len(image), len(new["ramdisk"]), new["size"]))
print("cmdline:", " ".join(new["cmdline"]))
PY
mv new.img "$out"
