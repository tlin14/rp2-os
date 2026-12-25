#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build"

echo "=== Building WebKit 2.46 ARMv7 Browser Runtime (build/browser.ext4) ==="
docker run --rm --platform=linux/arm/v7 \
  -v "$ROOT_DIR:/work" \
  rp2os-builder \
  sh -euc '
    apk update >/dev/null 2>&1
    apk add --no-cache webkit2gtk-4.1-dev libxtst-dev gcc pkgconf >/dev/null 2>&1

    echo "--- [1/3] Compiling rp2-browser (WebKitGTK 2.46 + XTest + /dev/fb0 + /dev/retroid_input) ---"
    gcc -O3 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -Wall -Wextra -Werror -I/work/ui \
      /work/os/src/rp2_browser.c \
      -o /work/build/rp2-browser \
      $(pkg-config --cflags --libs webkit2gtk-4.1 gtk+-3.0 x11 xtst) -lm
    strip /work/build/rp2-browser
    ls -lh /work/build/rp2-browser

    echo "--- [2/3] Assembling clean Alpine ARMv7 WebKit runtime ---"
    BROOT=/tmp/browser_root
    rm -rf "$BROOT"
    mkdir -p "$BROOT/etc/apk" "$BROOT/dev" "$BROOT/proc" "$BROOT/sys" "$BROOT/tmp"
    cp /etc/apk/repositories "$BROOT/etc/apk/"
    cp -a /etc/apk/keys "$BROOT/etc/apk/"
    apk --root "$BROOT" --initdb --no-cache add \
      alpine-baselayout busybox musl ca-certificates \
      webkit2gtk-4.1 xvfb libxtst font-dejavu font-noto >/dev/null 2>&1

    rm -rf "$BROOT/usr/share/doc" "$BROOT/usr/share/man" "$BROOT/usr/share/locale" \
           "$BROOT/usr/lib/girepository-1.0" "$BROOT/usr/lib/gallium-pipe" \
           "$BROOT/var/cache/apk" "$BROOT/etc/resolv.conf"
    ln -sf /tmp/br_etc/resolv.conf "$BROOT/etc/resolv.conf"

    cp /work/build/rp2-browser "$BROOT/usr/bin/rp2-browser"
    chmod 755 "$BROOT/usr/bin/rp2-browser"

    USED_MB=$(du -sm "$BROOT" | awk "{print \$1}")
    IMG_MB=$((USED_MB + 40))
    echo "--- [3/3] Packing browser.ext4 (${USED_MB}M data -> ${IMG_MB}M ext4 for Linux 3.18) ---"
    rm -f /work/build/browser.ext4
    mke2fs -t ext4 -O ^metadata_csum,^64bit,^orphan_file -d "$BROOT" -L RP2BROWSER -m 0 /work/build/browser.ext4 "${IMG_MB}M"
    e2fsck -fn /work/build/browser.ext4
    ls -lh /work/build/browser.ext4
  '
