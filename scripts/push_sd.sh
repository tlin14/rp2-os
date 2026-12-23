#!/usr/bin/env bash
set -euo pipefail

if [ $# -lt 2 ]; then
  echo "Usage: $0 <local-file> <sd-relative-path>"
  exit 1
fi

LOCAL_FILE="$1"
SD_DEST="/mnt/sd/${2#/}"
SD_DIR="$(dirname "$SD_DEST")"
TMP_PATH="/tmp/$(basename "$LOCAL_FILE")"

adb get-state >/dev/null
adb push "$LOCAL_FILE" "$TMP_PATH"
adb exec-out "/usr/bin/rp2-su mkdir -p '$SD_DIR' && /usr/bin/rp2-su mv -f '$TMP_PATH' '$SD_DEST' && /usr/bin/rp2-su sync"
echo "Copied $LOCAL_FILE -> $SD_DEST"
