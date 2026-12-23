#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build/cores"

if [ ! -d "$ROOT_DIR/build/cores/libretro-fceumm/.git" ]; then
    git clone --depth 1 https://github.com/libretro/libretro-fceumm.git "$ROOT_DIR/build/cores/libretro-fceumm"
fi

docker run --rm --platform linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder sh -euc '
cd /work/build/cores/libretro-fceumm
make -f Makefile.libretro clean
make -f Makefile.libretro -j"$(nproc)" CC="gcc -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard"
cp fceumm_libretro.so /work/build/fceumm_libretro.so
strip /work/build/fceumm_libretro.so
gcc -O3 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard /work/engine/rp2_retro.c -ldl -lm -o /work/build/rp2-retro
strip /work/build/rp2-retro
ldd /work/build/rp2-retro
ldd /work/build/fceumm_libretro.so
ls -lh /work/build/fceumm_libretro.so /work/build/rp2-retro
'
