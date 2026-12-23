#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
SIM_DIR="$ROOT_DIR/build/sim"

if [ ! -f "$SIM_DIR/vmlinuz-virt" ] || [ ! -f "$SIM_DIR/sim-initramfs.cpio.gz" ] || [ ! -f "$SIM_DIR/sdcard.ext4" ]; then
  "$ROOT_DIR/scripts/build_sim.sh"
fi

echo "Launching PocketOS ARMv7 Simulator (Cortex-A7 x4, 1 GB RAM, 640x480 at crisp 2x Retina scale)..."
echo "Controls: Arrows = D-Pad | Z = A | X = B | A = X | S = Y | Enter = Start | Shift = Select"
echo "          Q = L1 | W = R1 | 1 = L2 | 2 = R2 | H = Home | -/= = Vol-/Vol+"
echo "Close the QEMU window or press Ctrl+C here to exit."

# Wait for virtio-gpu to switch to 640x480, then resize to exact 4:3 (640x480 content + 28px titlebar)
(
  sleep 5
  for _ in 1 2 3 4 5; do
    if osascript -e '
      tell application "System Events"
        set procs to (every process whose name contains "qemu")
        if (count of procs) > 0 then
          set p to item 1 of procs
          if (count of windows of p) > 0 then
            set position of window 1 of p to {535, 280}
            set size of window 1 of p to {640, 508}
            set frontmost of p to true
            return "ok"
          end if
        end if
      end tell
    ' 2>/dev/null | grep -q "ok"; then
      break
    fi
    sleep 0.5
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
  -display cocoa,zoom-to-fit=on \
  -serial stdio
