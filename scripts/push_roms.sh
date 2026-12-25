#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
SD_ROMS="$ROOT_DIR/build/sd_roms"

adb devices | grep -q 'device$' || {
  echo "No RP2 connected via ADB."
  exit 1
}

push_if_needed() {
  local src="$1"
  local rel="$2"
  local local_sz remote_sz
  local_sz="$(stat -f%z "$src")"
  remote_sz="$(adb shell "stat -c %s '/mnt/sd/$rel' 2>/dev/null || echo 0" | tr -d '\r\n')"
  if [ "$remote_sz" = "$local_sz" ]; then
    echo "Already synced: /mnt/sd/$rel ($local_sz bytes)"
    return 0
  fi
  "$ROOT_DIR/scripts/push_sd.sh" "$src" "$rel"
}

for f in "$SD_ROMS"/gba/*.gba; do
  [ -f "$f" ] && push_if_needed "$f" "roms/gba/$(basename "$f")"
done

for f in "$SD_ROMS"/ps1/*.bin "$SD_ROMS"/ps1/*.cue "$SD_ROMS"/ps1/*.m3u; do
  [ -f "$f" ] && push_if_needed "$f" "roms/ps1/$(basename "$f")"
done

echo "All microSD ROMs synced."
