#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
mkdir -p "$ROOT_DIR/build"

echo "=== Running ARMv7 OS build inside Docker (rp2os-builder) ==="
docker run --rm --platform=linux/arm/v7 \
  -e SKIP_BUNDLED_ROMS="${SKIP_BUNDLED_ROMS:-0}" \
  -v "$ROOT_DIR:/work" \
  rp2os-builder \
  sh -euc '
    mkdir -p /work/build/staging /work/build/initramfs_root

    echo "--- [1/4] Cloning & compiling llama.cpp (static ARMv7 Cortex-A7 NEON) ---"
    if [ ! -d /work/build/llama.cpp ]; then
      git clone --depth 1 https://github.com/ggml-org/llama.cpp.git /work/build/llama.cpp
    fi

    cmake -S /work/build/llama.cpp -B /work/build/llama-build -G Ninja \
      -DCMAKE_BUILD_TYPE=Release \
      -DBUILD_SHARED_LIBS=OFF \
      -DLLAMA_BUILD_TESTS=OFF \
      -DLLAMA_BUILD_EXAMPLES=OFF \
      -DLLAMA_BUILD_SERVER=OFF \
      -DLLAMA_CURL=OFF \
      -DGGML_NATIVE=OFF \
      -DGGML_OPENMP=OFF \
      -DGGML_VULKAN=OFF \
      -DCMAKE_C_FLAGS="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -O3" \
      -DCMAKE_CXX_FLAGS="-mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard -O3" \
      -DCMAKE_EXE_LINKER_FLAGS="-static"

    cmake --build /work/build/llama-build --target llama-completion -j"$(nproc)"
    cp /work/build/llama-build/bin/llama-completion /work/build/llama-cli
    strip /work/build/llama-cli

    echo "--- [2/4] Compiling pocket-ui (static ARMv7 framebuffer UI) ---"
    gcc -static -O2 -Wall -Wextra \
      -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
      /work/ui/pocket_ui.c -lm -o /work/build/pocket-ui
    strip /work/build/pocket-ui

    gcc -O3 -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
      -ffast-math -funroll-loops -static -pthread \
      /work/engine/rp2_llm.c -lm -o /work/build/rp2-llm
    strip /work/build/rp2-llm

    gcc -O2 -static /work/os/src/rp2_wmt_init.c -o /work/build/rp2-wmt-init
    strip /work/build/rp2-wmt-init

    gcc -O3 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
      /work/engine/rp2_retro.c -ldl -lm -o /work/build/rp2-retro
    strip /work/build/rp2-retro

    gcc -O2 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
      /work/os/src/rp2_pcm_play.c -ldl -lm -o /work/build/rp2-pcm-play
    strip /work/build/rp2-pcm-play

    gcc -O2 -mcpu=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
      /work/os/src/rp2_fm_audio.c -ldl -o /work/build/rp2-fm-audio
    strip /work/build/rp2-fm-audio

    echo "--- [3/4] Building initramfs.cpio.gz ---"
    rm -rf /work/build/initramfs_root/*
    mkdir -p /work/build/initramfs_root/bin /work/build/initramfs_root/proc \
             /work/build/initramfs_root/sys /work/build/initramfs_root/dev \
             /work/build/initramfs_root/mnt/sd /work/build/initramfs_root/newroot
    cp /bin/busybox.static /work/build/initramfs_root/bin/busybox
    chmod 755 /work/build/initramfs_root/bin/busybox
    cp /work/initramfs/init /work/build/initramfs_root/init
    chmod 755 /work/build/initramfs_root/init

    (cd /work/build/initramfs_root && find . | cpio -H newc -o | gzip -9 > /work/build/initramfs.cpio.gz)

    echo "--- [4/4] Building rootfs.ext4 (64 MB minimal Linux OS image) ---"
    rm -rf /work/build/staging/*
    apk add --no-cache wpa_supplicant curl ca-certificates-bundle iw alsa-utils >/dev/null 2>&1 || true

    mkdir -p /work/build/staging/bin /work/build/staging/sbin \
             /work/build/staging/usr/bin /work/build/staging/usr/lib \
             /work/build/staging/usr/lib/libretro \
             /work/build/staging/usr/share/alsa \
             /work/build/staging/usr/share/art \
             /work/build/staging/usr/share/bible \
             /work/build/staging/usr/share/roms/nes \
             /work/build/staging/usr/share/roms/snes \
             /work/build/staging/usr/share/roms/gbc \
             /work/build/staging/lib /work/build/staging/system/bin \
             /work/build/staging/system/etc /work/build/staging/etc/firmware \
             /work/build/staging/etc/udhcpc /work/build/staging/etc/ssl/certs \
             /work/build/staging/proc /work/build/staging/sys \
             /work/build/staging/dev /work/build/staging/tmp \
             /work/build/staging/run /work/build/staging/root \
             /work/build/staging/mnt/sd /work/build/staging/mnt/internal

    cp /bin/busybox.static /work/build/staging/bin/busybox
    chmod 755 /work/build/staging/bin/busybox
    for cmd in sh ash ls cat cp mv rm mkdir rmdir touch head tail wc uname id whoami hostname uptime date env printenv pwd printf echo sleep usleep grep egrep fgrep sed awk cut sort uniq tr paste rev tac fold nl ps pgrep pkill pidof kill killall free top df du find xargs basename dirname readlink realpath stat dd tee expr seq md5sum sha256sum base64 diff tar gzip gunzip zcat unzip vi sync reboot poweroff dmesg chmod chown ln ip ifconfig route netstat arp udhcpc ping wget nslookup nc nproc lsof lsmod lsusb tree strings hexdump xxd clear time timeout watch true false test [ mknod mount umount mountpoint losetup chroot mktemp which; do
      ln -sf busybox "/work/build/staging/bin/$cmd"
    done
    printf "#!/bin/sh\nexec /bin/sh \"\$@\"\n" > /work/build/staging/bin/bash
    chmod 755 /work/build/staging/bin/bash
    ln -sf /bin/busybox /work/build/staging/sbin/switch_root
    ln -sf /bin/sh /work/build/staging/sbin/sh
    ln -sf /bin/sh /work/build/staging/system/bin/sh

    cp /lib/ld-musl-armhf.so.1 /work/build/staging/lib/
    for bin in /usr/bin/curl /sbin/wpa_supplicant /usr/sbin/iw /usr/bin/aplay /usr/bin/amixer; do
      if [ -x "$bin" ]; then
        cp "$bin" /work/build/staging/usr/bin/
        for lib in $(ldd "$bin" 2>/dev/null | grep -o "/[^ ]*"); do
          [ -f "$lib" ] && cp -L "$lib" /work/build/staging/usr/lib/ 2>/dev/null || true
        done
      fi
    done
    cp /usr/share/alsa/alsa.conf /work/build/staging/usr/share/alsa/alsa.conf 2>/dev/null || true
    cp /etc/ssl/certs/ca-certificates.crt /work/build/staging/etc/ssl/certs/ 2>/dev/null || true
    ln -sf certs/ca-certificates.crt /work/build/staging/etc/ssl/cert.pem
    cp -r /work/os/etc/firmware/* /work/build/staging/etc/firmware/ 2>/dev/null || true
    ln -sf /etc/firmware /work/build/staging/system/etc/firmware
    ln -sf /etc/firmware /work/build/staging/lib/firmware
    mkdir -p /work/build/staging/etc/fmr
    cp -r /work/os/etc/fmr/* /work/build/staging/etc/fmr/ 2>/dev/null || true
    ln -sf /etc/fmr /work/build/staging/system/etc/fmr
    cp /work/os/etc/udhcpc/default.script /work/build/staging/etc/udhcpc/default.script
    chmod 755 /work/build/staging/etc/udhcpc/default.script
    cp /work/os/usr/bin/rp2-wifi /work/build/staging/usr/bin/rp2-wifi
    chmod 755 /work/build/staging/usr/bin/rp2-wifi
    cp /work/os/usr/bin/rp2-yt-play /work/build/staging/usr/bin/rp2-yt-play
    chmod 755 /work/build/staging/usr/bin/rp2-yt-play
    cp /work/os/usr/bin/rp2-audio /work/build/staging/usr/bin/rp2-audio
    chmod 755 /work/build/staging/usr/bin/rp2-audio
    cp /work/os/usr/bin/rp2-browser-run /work/build/staging/usr/bin/rp2-browser-run
    chmod 755 /work/build/staging/usr/bin/rp2-browser-run
    if [ -x /work/build/rp2-browser ]; then
      cp -p /work/build/rp2-browser /work/build/staging/usr/bin/rp2-browser
      chmod 755 /work/build/staging/usr/bin/rp2-browser
    fi

    # Build tiny setuid-root helper so adb shell (uid 2000) can write to /mnt/sd and reboot
    cat <<'EOF' > /tmp/rp2_su.c
#include <unistd.h>
int main(int argc, char **argv) {
    if (argc < 2) return 1;
    setgid(0); setuid(0);
    execvp(argv[1], argv + 1);
    return 127;
}
EOF
    gcc -O2 -static /tmp/rp2_su.c -o /work/build/staging/usr/bin/rp2-su
    chmod 4755 /work/build/staging/usr/bin/rp2-su

    cp /work/os/sbin/rp2-init /work/build/staging/sbin/rp2-init
    chmod 755 /work/build/staging/sbin/rp2-init
    if [ -f /work/os/usr/bin/adbd ]; then
      cp /work/os/usr/bin/adbd /work/build/staging/usr/bin/adbd
      chmod 755 /work/build/staging/usr/bin/adbd
    fi
    cp /work/build/pocket-ui /work/build/staging/usr/bin/pocket-ui
    cp /work/build/rp2-llm /work/build/staging/usr/bin/rp2-llm
    cp /work/build/rp2-wmt-init /work/build/staging/usr/bin/rp2-wmt-init
    if [ -x /work/build/rp2-bt ]; then
      cp /work/build/rp2-bt /work/build/staging/usr/bin/rp2-bt
      chmod 755 /work/build/staging/usr/bin/rp2-bt
    fi
    cp /work/build/rp2-retro /work/build/staging/usr/bin/rp2-retro
    chmod 755 /work/build/staging/usr/bin/rp2-retro
    cp /work/build/rp2-pcm-play /work/build/staging/usr/bin/rp2-pcm-play
    chmod 755 /work/build/staging/usr/bin/rp2-pcm-play
    cp /work/build/rp2-fm-audio /work/build/staging/usr/bin/rp2-fm-audio
    chmod 755 /work/build/staging/usr/bin/rp2-fm-audio
    if [ -f /work/build/fceumm_libretro.so ]; then
      cp /work/build/fceumm_libretro.so /work/build/staging/usr/lib/libretro/fceumm_libretro.so
    fi
    if [ -f /work/build/gpsp_libretro.so ]; then
      cp /work/build/gpsp_libretro.so /work/build/staging/usr/lib/libretro/gpsp_libretro.so
    fi
    if [ -f /work/build/snes9x2005_libretro.so ]; then
      cp /work/build/snes9x2005_libretro.so /work/build/staging/usr/lib/libretro/snes9x2005_libretro.so
    fi
    if [ -f /work/build/pcsx_rearmed_libretro.so ]; then
      cp /work/build/pcsx_rearmed_libretro.so /work/build/staging/usr/lib/libretro/pcsx_rearmed_libretro.so
    fi
    if [ -f /work/build/gambatte_libretro.so ]; then
      cp /work/build/gambatte_libretro.so /work/build/staging/usr/lib/libretro/gambatte_libretro.so
    fi
    if [ "${SKIP_BUNDLED_ROMS:-0}" != "1" ]; then
      cp /work/os/usr/share/roms/nes/*.nes /work/build/staging/usr/share/roms/nes/ 2>/dev/null || true
      cp /work/os/usr/share/roms/snes/*.smc /work/os/usr/share/roms/snes/*.sfc /work/build/staging/usr/share/roms/snes/ 2>/dev/null || true
      cp /work/os/usr/share/roms/gbc/*.gbc /work/build/staging/usr/share/roms/gbc/ 2>/dev/null || true
    fi
    cp /work/os/usr/share/art/*.jpg /work/build/staging/usr/share/art/ 2>/dev/null || true
    cp /work/os/usr/share/bible/bible.bin /work/build/staging/usr/share/bible/ 2>/dev/null || true
    mkdir -p /work/build/staging/usr/share/bible/illus
    cp /work/os/usr/share/bible/illus/*.jpg /work/build/staging/usr/share/bible/illus/ 2>/dev/null || true
    cp /work/build/llama-cli /work/build/staging/usr/bin/llama-cli
    if [ -x /work/build/ffmpeg ]; then
      cp /work/build/ffmpeg /work/build/staging/usr/bin/ffmpeg
      chmod 755 /work/build/staging/usr/bin/ffmpeg
    fi
    if [ -x /work/build/netsurf-install/usr/bin/netsurf-fb ]; then
      cp /work/build/netsurf-install/usr/bin/netsurf-fb /work/build/staging/usr/bin/netsurf-fb
      chmod 755 /work/build/staging/usr/bin/netsurf-fb
      mkdir -p /work/build/staging/usr/share/netsurf
      cp -r /work/build/netsurf-install/usr/share/netsurf/* /work/build/staging/usr/share/netsurf/
      for nlib in /work/build/netsurf-libs/*.so*; do
        [ -f "$nlib" ] && cp -L "$nlib" /work/build/staging/usr/lib/ 2>/dev/null || true
      done
    fi
    echo "rp2os" > /work/build/staging/etc/hostname

    rm -f /work/build/rootfs.ext4
    mke2fs -t ext4 -O ^metadata_csum,^64bit,^orphan_file -d /work/build/staging -L RP2OS -m 0 /work/build/rootfs.ext4 96M

    echo "=== Build Complete ==="
    ls -lh /work/build/llama-cli /work/build/pocket-ui /work/build/initramfs.cpio.gz /work/build/rootfs.ext4
  '
