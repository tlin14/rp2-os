#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
MTK_PY="$ROOT_DIR/tools/mtk-venv/bin/python"
MTK_SCRIPT="$ROOT_DIR/tools/mtkclient/mtk.py"
PRELOADER="$ROOT_DIR/tools/mtkclient/mtkclient/Loader/Preloader/preloader_esky6580_we_n.bin"
DUMPS_DIR="$ROOT_DIR/dumps"
BUILD_DIR="$ROOT_DIR/build"

if [ "$(uname -s)" = "Darwin" ] && [ -d /opt/homebrew/lib ]; then
  export DYLD_LIBRARY_PATH="/opt/homebrew/lib${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}"
fi

setup_mtkclient() {
  mkdir -p "$ROOT_DIR/tools"
  if [ ! -d "$ROOT_DIR/tools/mtkclient/.git" ]; then
    git clone --depth 1 https://github.com/bkerler/mtkclient.git "$ROOT_DIR/tools/mtkclient"
  fi
  if [ ! -x "$MTK_PY" ]; then
    python3 -m venv "$ROOT_DIR/tools/mtk-venv"
    "$ROOT_DIR/tools/mtk-venv/bin/pip" install --upgrade pip
    "$ROOT_DIR/tools/mtk-venv/bin/pip" install -r "$ROOT_DIR/tools/mtkclient/requirements.txt"
  fi
}

run_mtk() {
  local sub="$1"
  shift
  "$MTK_PY" "$MTK_SCRIPT" "$sub" "$@" --preloader "$PRELOADER"
}

make_para_bin() {
  python3 - "$BUILD_DIR/para-pocketos.bin" <<'PY'
import sys
buf = bytearray(512 * 1024)
msg = b"boot-recovery\x00"
buf[:len(msg)] = msg
with open(sys.argv[1], "wb") as f:
    f.write(buf)
PY
}

setup_mtkclient
mkdir -p "$DUMPS_DIR" "$BUILD_DIR"

if [ "${1:-}" = "--restore" ]; then
  if [ ! -f "$DUMPS_DIR/recovery.img" ] || [ ! -f "$DUMPS_DIR/para.img" ]; then
    echo "ERROR: Stock backups dumps/recovery.img and dumps/para.img are required."
    exit 1
  fi
  echo "Remove the microSD card and power off the Retroid Pocket 2."
  echo "Hold Volume Down and connect the USB-A to USB-C (or C -> A -> C) cable."
  run_mtk w recovery "$DUMPS_DIR/recovery.img"
  run_mtk w para "$DUMPS_DIR/para.img"
  run_mtk reset
  echo "Stock Android 6 partitions restored."
  exit 0
fi

if [ ! -f "$BUILD_DIR/initramfs.cpio.gz" ] || [ ! -f "$BUILD_DIR/rootfs.ext4" ]; then
  echo "ERROR: Build artifacts missing. Run ./scripts/build_all.sh first."
  exit 1
fi

echo "Step 1: Remove the microSD card and power off the Retroid Pocket 2."
echo "Step 2: Hold Volume Down and plug in the USB-A to USB-C (or C -> A -> C) cable."
echo "Note: This script never writes to preloader."

if [ ! -f "$DUMPS_DIR/boot.img" ]; then
  run_mtk r boot "$DUMPS_DIR/boot.img"
fi
if [ ! -f "$DUMPS_DIR/recovery.img" ]; then
  run_mtk r recovery "$DUMPS_DIR/recovery.img"
fi
if [ ! -f "$DUMPS_DIR/lk.img" ]; then
  run_mtk r lk "$DUMPS_DIR/lk.img"
fi
if [ ! -f "$DUMPS_DIR/para.img" ]; then
  run_mtk r para "$DUMPS_DIR/para.img"
fi

python3 "$ROOT_DIR/scripts/pack_bootimg.py" \
  "$DUMPS_DIR/recovery.img" \
  "$BUILD_DIR/initramfs.cpio.gz" \
  "$BUILD_DIR/rp2os-boot.img"

make_para_bin

run_mtk w recovery "$BUILD_DIR/rp2os-boot.img"
run_mtk w para "$BUILD_DIR/para-pocketos.bin"
run_mtk reset

echo "PocketOS boot image installed. Insert your prepared microSD card and power on."
