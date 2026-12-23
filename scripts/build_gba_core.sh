#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build/cores"

if [ ! -d "$ROOT_DIR/build/cores/gpsp/.git" ]; then
    git clone --depth 1 https://github.com/libretro/gpsp.git "$ROOT_DIR/build/cores/gpsp"
fi

docker run --rm --platform linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder sh -euc '
cd /work/build/cores/gpsp
make clean
make -j"$(nproc)" platform=armv-neon-hardfloat HAVE_DYNAREC=1 CC="gcc -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard"
cp gpsp_libretro.so /work/build/gpsp_libretro.so
strip /work/build/gpsp_libretro.so
ldd /work/build/gpsp_libretro.so
ls -lh /work/build/gpsp_libretro.so
'
