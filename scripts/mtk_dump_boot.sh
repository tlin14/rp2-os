#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
MTK_PY="$ROOT_DIR/tools/mtk-venv/bin/python"
MTK_SCRIPT="$ROOT_DIR/tools/mtkclient/mtk.py"

mkdir -p "$ROOT_DIR/dumps"

echo "Waiting for Retroid Pocket 2 in MediaTek BROM/Preloader mode..."
echo "Power off the handheld completely, then plug in the USB cable (hold Volume - if needed)."
"$MTK_PY" "$MTK_SCRIPT" printgpt
echo ""
echo "Dumping boot partition to $ROOT_DIR/dumps/boot.img ..."
"$MTK_PY" "$MTK_SCRIPT" r boot "$ROOT_DIR/dumps/boot.img"
ls -lh "$ROOT_DIR/dumps/boot.img"
