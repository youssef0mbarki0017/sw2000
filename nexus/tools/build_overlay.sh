#!/bin/sh
# Build an isolated overlay for an existing, working Cortex-A7 Buildroot toolchain.
# Does not modify the source Buildroot output or install on a physical device.
set -eu
[ "$#" -eq 2 ] || { echo "Usage: $0 BUILDROOT_DIRECTORY NEW_OUTPUT_DIRECTORY"; exit 2; }
base=$(cd "$1" && pwd -P)
grep -qx 'BR2_arm=y' "$base/.config"
grep -qx 'BR2_cortex_a7=y' "$base/.config"
grep -qx 'BR2_TOOLCHAIN_HEADERS_AT_LEAST="3.10"' "$base/.config"
[ ! -e "$2" ] || { echo "Output already exists; choose a new directory"; exit 2; }
out=$(realpath -m -- "$2")
case "$out" in "$base"|"$base"/*) echo "Choose an output outside Buildroot"; exit 2;; esac
cc=
for p in "$base"/output/host/bin/arm*-gcc; do
    [ -x "$p" ] || continue
    cc=$p;break
done
[ -n "$cc" ] || { echo "Cortex-A7 compiler not found";exit 2; }
case "$("$cc" -dumpmachine)" in arm*linux*) ;; *) echo "Wrong compiler";exit 2;; esac
mkdir -p -- "$(dirname "$out")"
mkdir -- "$out"
src=$(cd "$(dirname "$0")/.." && pwd)
make -C "$src" CC="$cc" BUILD_DIR="$out/build" DESTDIR="$out/rootfs-overlay" overlay
file "$out/build/nexus"
readelf -h "$out/build/nexus"
readelf -n "$out/build/nexus"
if command -v qemu-arm >/dev/null 2>&1; then
    qemu-arm -cpu cortex-a7 -L "$base/output/staging" "$out/build/nexus" test
else
    echo "ARM execution: NOT TESTED (qemu-arm missing)"
fi
(cd "$out"; sha256sum build/nexus rootfs-overlay/usr/bin/nexus rootfs-overlay/usr/sbin/nexus-devices rootfs-overlay/etc/init.d/S98nexus > SHA256SUMS)
echo "OVERLAY ONLY - no boot image, no flash. Review before integration."
