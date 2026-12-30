#!/usr/bin/env bash
# Run the installer of the zip on a copy of a boot.img, with qemu-user for magiskboot: test-zip.sh <zip> [boot.img]
# Without boot.img, one is made with the header of the TB-X605F.
set -euo pipefail
zip=$(realpath "$1")
top=$(mktemp -d)
trap 'rm -rf -- "$top"' EXIT
if [ -n "${2:-}" ]; then
  cp "$2" "$top/before"
else
  python3 -I - "$top/before" <<'PY'
import gzip, os, struct, sys
page = lambda b: b + bytes(-len(b) % 2048)
kernel, ramdisk = gzip.compress(os.urandom(9 << 20)), gzip.compress(b"070701" + os.urandom(1 << 20))
cmd = b"console=ttyHSL0,115200,n8 androidboot.hardware=qcom loop.max_part=7 androidboot.usbconfigfs=false buildvariant=user"
head = b"ANDROID!" + struct.pack("<10I", len(kernel), 0x80008000, len(ramdisk), 0x81000000, 0, 0x80f00000, 0x80000100, 2048, 0, 0x12000139)
open(sys.argv[1], "wb").write(page(head + bytes(16) + cmd.ljust(512, b"\0") + bytes(32 + 1024)) + page(kernel) + page(ramdisk))
PY
fi
truncate -s 67108864 "$top/before"
unzip -q -p "$zip" META-INF/com/google/android/update-binary > "$top/ub"
unzip -q -p "$zip" Image.gz-dtb > "$top/kernel"

# The dd of TWRP is the one of toolbox, built without conv=
mkdir "$top/bin"
cat > "$top/bin/dd" <<'SH'
#!/bin/sh
for a; do case $a in conv=*) echo "dd: conv option disabled" >&2; exit 1 ;; esac; done
exec /usr/bin/dd "$@"
SH
chmod 755 "$top/bin/dd"
export PATH=$top/bin:$PATH

# prepare <case>: own directory for each case, they run at the same time
prepare() {
  t=$top/$1
  mkdir -p "$t/tmp" "$t/sdcard"
  cp "$top/before" "$t/boot"
  export X605F_TEST_DIR=$t X605F_TEST_BOOT=$t/boot X605F_TEST_RUN=qemu-aarch64-static X605F_TEST_MOUNTS=/dev/null
}
install_zip() { $1 "$top/ub" 3 9 "$2" 9>> "$t/log"; }

# installed <shell> <USB option>: only the kernel and the USB option of the boot image change
installed() {
  cp "$t/boot" "$t/old"
  install_zip "$1" "$zip"
  grep -q 'Done and checked' "$t/log"
  cmp "$t/old" "$t"/sdcard/X605F-boot/boot-*.img
  python3 -I - "$top/kernel" "$t/old" "$t/boot" "$2" <<'PY'
import struct, sys

def load(path):
    d = open(path, "rb").read()
    assert d[:8] == b"ANDROID!", path
    ks, ka, rs, ra, ss, sa, ta, ps = struct.unpack_from("<8I", d, 8)
    r = ps + (ks + ps - 1) // ps * ps
    cmd = d[64:576].split(b"\0")[0] + d[608:1632].split(b"\0")[0]
    return d[ps:ps + ks], d[r:r + rs], (ka, ra, ta, ps, ss), cmd.decode().split(), len(d)

image = open(sys.argv[1], "rb").read()
old, new = load(sys.argv[2]), load(sys.argv[3])
usb = "androidboot.usbconfigfs="
assert new[0] == image and new[1] == old[1] != b"" and new[2] == old[2] and new[4] == 0x4000000
assert new[3] == [a for a in old[3] if not a.startswith(usb)] + sys.argv[4].split(), new[3]
PY
}
good() {
  prepare "$1"
  installed "$2" androidboot.usbconfigfs=true
}
# Android 15 with the option that the zips up to r60 added: it goes away
android15() {
  prepare android15
  python3 -I - "$t/boot" <<'PY'
import struct, sys
with open(sys.argv[1], "r+b") as f:
    head = bytearray(f.read(2048))
    struct.pack_into("<I", head, 44, 15 << 25 | 26 << 4 | 12)
    cmd = head[64:576].split(b"\0")[0].split(b" ")
    cmd = [a for a in cmd if not a.startswith(b"androidboot.usbconfigfs=")] + [b"androidboot.usbconfigfs=true"]
    head[64:576] = b" ".join(cmd).ljust(512, b"\0")
    f.seek(0)
    f.write(head)
PY
  installed dash ""
}
# A second installation gives the same image
again() {
  good again dash
  cp "$t/boot" "$t/first"
  install_zip dash "$zip"
  cmp "$t/boot" "$t/first"
}
# Failures leave the boot partition as it was
damaged() {
  prepare damaged
  cp "$zip" "$t/bad.zip"
  printf 'x' > "$t/Image.gz-dtb"
  (cd "$t" && zip -q bad.zip Image.gz-dtb)
  if install_zip dash "$t/bad.zip"; then return 1; fi
  grep -q 'the zip is damaged' "$t/log" && cmp "$t/boot" "$top/before"
}
empty() {
  prepare empty
  head -c 67108864 /dev/zero > "$t/boot"
  if install_zip dash "$zip"; then return 1; fi
  grep -q 'no valid boot image' "$t/log" && cmp -n 67108864 "$t/boot" /dev/zero
}

# set -e does not apply in a function called from a condition: each case is its own process
declare -A pid
for c in "good busybox 'busybox sh'" android15 again damaged empty; do
  (set -e; eval "$c") & pid[$c]=$!
done
fail=0
for c in "${!pid[@]}"; do
  wait "${pid[$c]}" && echo "ok: $c" || { echo "FAILED: $c"; fail=1; }
done
cat "$top/again/log"
exit $fail
