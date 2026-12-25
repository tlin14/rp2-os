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

for f in "$SD_ROMS"/nes/*.nes; do
  [ -f "$f" ] && push_if_needed "$f" "Games/NES/$(basename "$f")"
done

for f in "$SD_ROMS"/snes/*.sfc "$SD_ROMS"/snes/*.smc; do
  [ -f "$f" ] && push_if_needed "$f" "Games/SNES/$(basename "$f")"
done

for f in "$SD_ROMS"/gbc/*.gb "$SD_ROMS"/gbc/*.gbc; do
  [ -f "$f" ] && push_if_needed "$f" "Games/GBC/$(basename "$f")"
done

for f in "$SD_ROMS"/gba/*.gba; do
  [ -f "$f" ] && push_if_needed "$f" "Games/GBA/$(basename "$f")"
done

for f in "$SD_ROMS"/ps1/*.bin "$SD_ROMS"/ps1/*.cue "$SD_ROMS"/ps1/*.m3u "$SD_ROMS"/ps1/*.chd "$SD_ROMS"/ps1/*.pbp "$SD_ROMS"/ps1/*.iso; do
  [ -f "$f" ] && push_if_needed "$f" "Games/PS1/$(basename "$f")"
done

for f in "$SD_ROMS"/covers/*.jpg "$SD_ROMS"/covers/*.png; do
  [ -f "$f" ] && push_if_needed "$f" "Games/Covers/$(basename "$f")"
done

if [ -f "$SD_ROMS/scph5501.bin" ]; then
  push_if_needed "$SD_ROMS/scph5501.bin" "Games/BIOS/scph5501.bin"
fi

echo "All microSD ROMs, BIOS, and covers synced."
