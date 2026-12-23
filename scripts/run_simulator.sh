#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
SIM_DIR="$ROOT_DIR/build/sim"

if [ ! -f "$SIM_DIR/vmlinuz-virt" ] || [ ! -f "$SIM_DIR/sim-initramfs.cpio.gz" ] || [ ! -f "$SIM_DIR/sdcard.ext4" ]; then
  "$ROOT_DIR/scripts/build_sim.sh"
fi

echo "Launching PocketOS ARMv7 Simulator (Cortex-A7 x4, 1 GB RAM, 640x480 at 2x Retina scale)..."
echo "Controls: Arrows = D-Pad | Z = A | X = B | A = X | S = Y | Enter = Start | Shift = Select"
echo "          Q = L1 | W = R1 | 1 = L2 | 2 = R2 | H = Home | -/= = Vol-/Vol+"
echo "Close the QEMU window or press Ctrl+C here to exit."

(
  sleep 2
  while pgrep -f "qemu-system-arm.*rootfs.ext4" >/dev/null 2>&1; do
    osascript -e '
      tell application "System Events"
        set procs to (every process whose name contains "qemu")
        if (count of procs) > 0 then
          set p to item 1 of procs
          if (count of windows of p) > 0 then
            set curSize to size of window 1 of p
            if (item 1 of curSize is not 960) or (item 2 of curSize is not 748) then
              set size of window 1 of p to {960, 748}
            end if
          end if
        end if
      end tell
    ' >/dev/null 2>&1 || true
    sleep 2
  done
) &

exec qemu-system-arm \
  -M virt \
  -cpu cortex-a7 \
  -smp 4 \
  -m 1024 \
  -kernel "$SIM_DIR/vmlinuz-virt" \
  -initrd "$SIM_DIR/sim-initramfs.cpio.gz" \
  -append "console=ttyAMA0 quiet loglevel=3" \
  -drive file="$ROOT_DIR/build/rootfs.ext4",format=raw,if=none,id=hd0 \
  -device virtio-blk-pci,drive=hd0 \
  -drive file="$SIM_DIR/sdcard.ext4",format=raw,if=none,id=hd1 \
  -device virtio-blk-pci,drive=hd1 \
  -device virtio-gpu-pci,xres=640,yres=480 \
  -device virtio-keyboard-pci \
  -netdev user,id=net0 \
  -device virtio-net-pci,netdev=net0 \
  -display cocoa,zoom-to-fit=on \
  -serial stdio
