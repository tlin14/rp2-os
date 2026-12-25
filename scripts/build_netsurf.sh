#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build/netsurf"

if [ ! -d "$ROOT_DIR/build/netsurf/netsurf-all-3.11" ]; then
  curl -fsSL "https://download.netsurf-browser.org/netsurf/releases/source-full/netsurf-all-3.11.tar.gz" \
    -o "$ROOT_DIR/build/netsurf/netsurf-all-3.11.tar.gz"
  tar -xzf "$ROOT_DIR/build/netsurf/netsurf-all-3.11.tar.gz" -C "$ROOT_DIR/build/netsurf"
fi

echo "=== Building NetSurf 3.11 (ARMv7 Linux Framebuffer) inside Docker ==="
docker run --rm --platform=linux/arm/v7 \
  -v "$ROOT_DIR:/work" \
  rp2os-builder \
  sh -euc '
    apk add --no-cache \
      coreutils make gcc g++ perl perl-html-parser flex bison gperf pkgconf \
      curl-dev openssl-dev expat-dev libjpeg-turbo-dev libpng-dev \
      zlib-dev freetype-dev xxd >/dev/null 2>&1

    SRC=/work/build/netsurf/netsurf-all-3.11
    cp /work/os/src/rp2_nsfb_linux.c "$SRC/libnsfb/src/surface/linux.c"

    if ! grep -q "linux.c" "$SRC/libnsfb/src/surface/Makefile"; then
      sed -i "s/SURFACE_HANDLER_yes := surface.c ram.c/SURFACE_HANDLER_yes := surface.c ram.c linux.c/" \
        "$SRC/libnsfb/src/surface/Makefile"
    fi

    cat > "$SRC/netsurf/Makefile.config" << "EOF"
override NETSURF_FB_FRONTEND := linux
override NETSURF_FB_FONTLIB := internal
override NETSURF_USE_JS := NO
override NETSURF_USE_DUKTAPE := NO
override NETSURF_USE_LIBICONV_PLUG := YES
override NETSURF_USE_VIDEO := NO
override NETSURF_USE_WEBP := NO
override NETSURF_USE_JPEG := YES
override NETSURF_USE_PNG := YES
override NETSURF_USE_BMP := YES
override NETSURF_USE_GIF := YES
override NETSURF_USE_NSSVG := YES
override NETSURF_USE_ROSPRITE := NO
override NETSURF_USE_HARU_PDF := NO
override NETSURF_STRIP_BINARY := YES
CFLAGS += -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -O2 -Wno-error
EOF

    if [ -f "$SRC/inst-framebuffer/build-stamp" ]; then
      make -C "$SRC/libnsfb" clean NSSHARED="$SRC/buildsystem" || true
      make -C "$SRC/libnsfb" PREFIX="$SRC/inst-framebuffer" NSSHARED="$SRC/buildsystem" WARNFLAGS="-Wall -W -Wno-error" DESTDIR= install -j"$(nproc)"
      rm -f "$SRC/netsurf/nsfb"
    else
      make -C "$SRC" TARGET=framebuffer PREFIX=/usr -j"$(nproc)"
    fi
    rm -rf /work/build/netsurf-install
    make -C "$SRC" TARGET=framebuffer PREFIX=/usr DESTDIR=/work/build/netsurf-install install

    mkdir -p /work/build/netsurf-libs
    rm -rf /work/build/netsurf-libs/*
    for lib in $(ldd /work/build/netsurf-install/usr/bin/netsurf-fb 2>/dev/null | grep -o "/[^ ]*"); do
      [ -f "$lib" ] && cp -L "$lib" /work/build/netsurf-libs/ 2>/dev/null || true
    done
    ls -lh /work/build/netsurf-install/usr/bin/netsurf-fb
    ls -lh /work/build/netsurf-libs/
  '
