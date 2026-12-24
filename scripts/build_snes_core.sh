#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build/cores"

if [ ! -d "$ROOT_DIR/build/cores/snes9x2005/.git" ]; then
    git clone --depth 1 https://github.com/libretro/snes9x2005.git "$ROOT_DIR/build/cores/snes9x2005"
fi

docker run --rm --platform linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder sh -euc '
cd /work/build/cores/snes9x2005
make clean
make -j"$(nproc)" CC="gcc -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard"
cp snes9x2005_libretro.so /work/build/snes9x2005_libretro.so
strip /work/build/snes9x2005_libretro.so
ldd /work/build/snes9x2005_libretro.so
ls -lh /work/build/snes9x2005_libretro.so
'
