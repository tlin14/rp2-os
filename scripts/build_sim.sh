#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build/sim"

echo "=== Building QEMU ARMv7 simulator kernel, initramfs, and virtual SD card ==="
docker run --rm --platform=linux/arm/v7 \
  -v "$ROOT_DIR:/work" \
  alpine:3.21 sh -euc '
    apk add --no-cache linux-virt busybox-static kmod cpio gzip e2fsprogs >/dev/null
    KVER=$(ls /lib/modules | head -n 1)
    cp /boot/vmlinuz-virt /work/build/sim/vmlinuz-virt

    # Build simulator initramfs with virtio + ext4 modules
    rm -rf /tmp/sim_init
    mkdir -p /tmp/sim_init/bin /tmp/sim_init/sbin /tmp/sim_init/proc \
             /tmp/sim_init/sys /tmp/sim_init/dev /tmp/sim_init/newroot \
             /tmp/sim_init/mnt/sd /tmp/sim_init/lib/modules
    cp /bin/busybox.static /tmp/sim_init/bin/busybox
    chmod 755 /tmp/sim_init/bin/busybox
    cp -a "/lib/modules/$KVER" /tmp/sim_init/lib/modules/
    # Decompress .ko.gz modules so BusyBox modprobe loads them cleanly
    find "/tmp/sim_init/lib/modules/$KVER" -name "*.ko.gz" -exec gunzip -f {} +
    depmod -b /tmp/sim_init "$KVER"

    cat > /tmp/sim_init/init << "EOF"
#!/bin/busybox sh
export PATH=/bin:/sbin:/usr/bin:/usr/sbin
/bin/busybox --install -s /bin
mkdir -p /proc /sys /dev /newroot /mnt/sd
mount -t proc proc /proc
mount -t sysfs sysfs /sys
mount -t devtmpfs devtmpfs /dev

echo "[rp2os-sim] Loading QEMU virtio GPU, input, and storage drivers..."
for mod in virtio_pci virtio_mmio virtio_blk virtio_net virtio-gpu virtio_input evdev crc32c_generic libcrc32c ext4 loop; do
  modprobe "$mod" 2>/dev/null || true
done

echo "[rp2os-sim] Waiting for virtual disks (/dev/vda rootfs, /dev/vdb sdcard)..."
for i in 1 2 3 4 5 6 7 8 9 10; do
  [ -b /dev/vda ] && break
  sleep 0.5
done

mount -t ext4 /dev/vda /newroot
mkdir -p /newroot/mnt/sd /newroot/proc /newroot/sys /newroot/dev
if [ -b /dev/vdb ]; then
  mount -t ext4 /dev/vdb /newroot/mnt/sd
fi

mount --move /proc /newroot/proc
mount --move /sys /newroot/sys
mount --move /dev /newroot/dev

echo "[rp2os-sim] Booting PocketOS (/sbin/rp2-init)..."
exec switch_root /newroot /sbin/rp2-init
EOF
    chmod 755 /tmp/sim_init/init

    (cd /tmp/sim_init && find . | cpio -H newc -o 2>/dev/null | gzip -1 > /work/build/sim/sim-initramfs.cpio.gz)

    rm -rf /tmp/sd_stage
    mkdir -p /tmp/sd_stage/Models \
             /tmp/sd_stage/Games/NES /tmp/sd_stage/Games/SNES /tmp/sd_stage/Games/GBC \
             /tmp/sd_stage/Games/GBA /tmp/sd_stage/Games/PS1 /tmp/sd_stage/Games/BIOS \
             /tmp/sd_stage/Games/Covers /tmp/sd_stage/Games/Saves /tmp/sd_stage/Games/States \
             /tmp/sd_stage/Videos /tmp/sd_stage/Music /tmp/sd_stage/Photos \
             /tmp/sd_stage/rp2os
    cp /work/models/*.rp2m /tmp/sd_stage/Models/ 2>/dev/null || true
    cp /work/models/SmolLM2-135M-Instruct-Q4_K_M.gguf /tmp/sd_stage/Models/ 2>/dev/null || true
    rm -f /work/build/sim/sdcard.ext4
    mke2fs -t ext4 -d /tmp/sd_stage -L RP2SD -m 0 /work/build/sim/sdcard.ext4 1200M >/dev/null

    ls -lh /work/build/sim/vmlinuz-virt /work/build/sim/sim-initramfs.cpio.gz /work/build/sim/sdcard.ext4
  '
