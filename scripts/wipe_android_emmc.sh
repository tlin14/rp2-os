#!/usr/bin/env bash
set -euo pipefail

BUNDLE_DIR="/tmp/rp2_mke2fs_bundle"
rm -rf "$BUNDLE_DIR"
mkdir -p "$BUNDLE_DIR"

docker run --rm --platform linux/arm/v7 -v "$BUNDLE_DIR:/out" rp2os-builder sh -c '
  cp /sbin/mke2fs /out/
  cp /lib/ld-musl-armhf.so.1 /out/
  cp /usr/lib/libext2fs.so.2 /usr/lib/libcom_err.so.2 /usr/lib/libblkid.so.1 \
     /usr/lib/libuuid.so.1 /usr/lib/libe2p.so.2 /usr/lib/libeconf.so.0 \
     /usr/lib/libgcc_s.so.1 /out/
'

adb get-state >/dev/null
adb exec-out "rm -rf /tmp/mke2fs_bundle && mkdir -p /tmp/mke2fs_bundle"
for f in "$BUNDLE_DIR"/*; do
  adb push "$f" "/tmp/mke2fs_bundle/$(basename "$f")" >/dev/null
done

adb exec-out "/usr/bin/rp2-su sh -c '
  for dev in /dev/mmcblk0p20 /dev/mmcblk0p21 /dev/mmcblk0p22 /dev/mmcblk0p23; do
    /bin/busybox dd if=/dev/zero of=\$dev bs=1048576 count=4 2>/dev/null || true
  done
  /tmp/mke2fs_bundle/ld-musl-armhf.so.1 --library-path /tmp/mke2fs_bundle \
    /tmp/mke2fs_bundle/mke2fs -t ext4 -O ^metadata_csum,^64bit,^orphan_file -L INTERNAL -m 0 -F /dev/mmcblk0p24
  mkdir -p /mnt/internal
  mount -t ext4 -o rw /dev/mmcblk0p24 /mnt/internal
  chmod 777 /mnt/internal
  df -h /mnt/internal /mnt/sd
  rm -rf /tmp/mke2fs_bundle
'"
rm -rf "$BUNDLE_DIR"
