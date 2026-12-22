#!/usr/bin/env bash
# TWRP zip with the 4.19 kernel of the TB-X605F: make-zip.sh <Image.gz-dtb> <version> <output.zip>
set -euo pipefail
here=$(cd "$(dirname "$0")/.." && pwd)
kernel=$(realpath "$1") version=$2 out=$(realpath -m "$3")
magisk=v31.1
apk_sha=89cefac0a318afa39fb3880c45c87b036c05bc1ebf02a7a715b7f8d7c26ac6e7
[[ $version =~ ^[A-Za-z0-9._-]+$ ]]
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
cd "$tmp"
curl -fsSL --retry 4 --retry-all-errors -o magisk.apk \
  "https://github.com/topjohnwu/Magisk/releases/download/$magisk/Magisk-$magisk.apk"
echo "$apk_sha  magisk.apk" | sha256sum -c --quiet
g=z/META-INF/com/google/android
mkdir -p "$g"
unzip -p magisk.apk lib/arm64-v8a/libmagiskboot.so > z/magiskboot
cp "$kernel" z/Image.gz-dtb
sed "s/@VERSION@/$version/" "$here/zip/update-binary" > "$g/update-binary"
echo '# Dummy: update-binary is a shell script' > "$g/updater-script"
chmod 755 z/magiskboot "$g/update-binary"
(cd z && sha256sum Image.gz-dtb magiskboot > SHA256SUMS)
rm -f "$out"
(cd z && zip -q -9 -r "$out" META-INF Image.gz-dtb magiskboot SHA256SUMS)
