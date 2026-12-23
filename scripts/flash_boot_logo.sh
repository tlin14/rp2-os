#!/usr/bin/env bash
set -euo pipefail

if [ $# -lt 1 ]; then
  echo "Usage: $0 <image1> [image2]"
  exit 1
fi

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
OUT_LOGO="$ROOT_DIR/build/custom_logo.img"

python3 "$ROOT_DIR/scripts/build_boot_logo.py" "$ROOT_DIR/dumps/logo.img" "$OUT_LOGO" "$@"

adb get-state >/dev/null
adb push "$OUT_LOGO" /tmp/custom_logo.img
adb exec-out "/usr/bin/rp2-su /bin/busybox dd if=/tmp/custom_logo.img of=/dev/mmcblk0p12 bs=65536 && /usr/bin/rp2-su rm -f /tmp/custom_logo.img && /usr/bin/rp2-su sync && touch /tmp/.rp2_reboot"
echo "Flashed custom boot logo. Rebooting RP2 now."
