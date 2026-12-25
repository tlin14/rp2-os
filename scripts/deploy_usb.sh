#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

adb devices -l
if ! adb get-state >/dev/null 2>&1; then
  echo "ERROR: No PocketOS device on ADB. Connect the C->A->C cable."
  exit 1
fi

"$ROOT_DIR/scripts/push_sd.sh" "$ROOT_DIR/build/rootfs.ext4" "rp2os/rootfs.ext4.new"

if [ "${1:-}" != "" ] && [ -f "$1" ]; then
  "$ROOT_DIR/scripts/push_sd.sh" "$1" "Models/$(basename "$1")"
fi

adb exec-out "/usr/bin/rp2-su sh -c 'sync && sleep 2 && sync && touch /tmp/.rp2_reboot'"
echo "Deploy complete. PocketOS will reboot and apply the update."
