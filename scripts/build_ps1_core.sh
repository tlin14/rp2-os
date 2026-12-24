#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build/cores"

if [ ! -d "$ROOT_DIR/build/cores/pcsx_rearmed/.git" ]; then
    git clone --depth 1 https://github.com/libretro/pcsx_rearmed.git "$ROOT_DIR/build/cores/pcsx_rearmed"
fi

docker run --rm --platform linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder sh -euc '
cd /work/build/cores/pcsx_rearmed
rm -rf obj pcsx_rearmed_libretro.so
make -f Makefile.libretro -j"$(nproc)" \
  ARCH=arm \
  DYNAREC=ari64 \
  BUILTIN_GPU=neon \
  HAVE_NEON=1 \
  HAVE_NEON_ASM=1 \
  THREAD_RENDERING=0 \
  USE_LIBRETRO_VFS=0 \
  CC="gcc -marm -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard" \
  AS="gcc -marm -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard"
cp pcsx_rearmed_libretro.so /work/build/pcsx_rearmed_libretro.so
strip /work/build/pcsx_rearmed_libretro.so
ldd /work/build/pcsx_rearmed_libretro.so
ls -lh /work/build/pcsx_rearmed_libretro.so
'
