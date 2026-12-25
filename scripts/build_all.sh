#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

if ! docker image inspect rp2os-builder >/dev/null 2>&1; then
  docker build --platform=linux/arm/v7 -t rp2os-builder -f "$ROOT_DIR/docker/Dockerfile.builder" "$ROOT_DIR"
fi

[ -f "$ROOT_DIR/build/fceumm_libretro.so" ]      || "$ROOT_DIR/scripts/build_nes_core.sh"
[ -f "$ROOT_DIR/build/snes9x2005_libretro.so" ]  || "$ROOT_DIR/scripts/build_snes_core.sh"
[ -f "$ROOT_DIR/build/gambatte_libretro.so" ]    || "$ROOT_DIR/scripts/build_gbc_core.sh"
[ -f "$ROOT_DIR/build/gpsp_libretro.so" ]        || "$ROOT_DIR/scripts/build_gba_core.sh"
[ -f "$ROOT_DIR/build/pcsx_rearmed_libretro.so" ] || "$ROOT_DIR/scripts/build_ps1_core.sh"
[ -x "$ROOT_DIR/build/rp2-bt" ]                  || "$ROOT_DIR/scripts/build_bt.sh"
[ -x "$ROOT_DIR/build/ffmpeg" ]                  || "$ROOT_DIR/scripts/build_ffmpeg.sh"
[ -f "$ROOT_DIR/os/usr/share/bible/bible.bin" ]  || python3 "$ROOT_DIR/scripts/build_bible.py"

"$ROOT_DIR/scripts/build_os.sh"

if [ "${WITH_BROWSER:-0}" = "1" ] && [ ! -f "$ROOT_DIR/build/browser.ext4" ]; then
  "$ROOT_DIR/scripts/build_browser.sh"
fi

echo "PocketOS v0.9 build finished."
