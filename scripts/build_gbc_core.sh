#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build/cores"

if [ ! -d "$ROOT_DIR/build/cores/gambatte/.git" ]; then
    git clone --depth 1 https://github.com/libretro/gambatte-libretro.git "$ROOT_DIR/build/cores/gambatte"
fi

docker run --rm --platform linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder sh -euc '
cd /work/build/cores/gambatte
rm -f gambatte_libretro.so
make -f Makefile.libretro -j"$(nproc)" \
  CC="gcc -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard" \
  CXX="g++ -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard" \
  LDFLAGS="-static-libstdc++ -static-libgcc"
cp gambatte_libretro.so /work/build/gambatte_libretro.so
strip /work/build/gambatte_libretro.so
ldd /work/build/gambatte_libretro.so
ls -lh /work/build/gambatte_libretro.so
'
