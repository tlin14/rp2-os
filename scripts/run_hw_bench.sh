#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

docker run --rm --platform linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder \
  gcc -O3 -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
  -static -pthread /work/scripts/bench_hw_ceiling.c -o /work/build/hw_bench

adb wait-for-device
adb push "$ROOT_DIR/build/hw_bench" /tmp/hw_bench >/dev/null
adb exec-out "chmod 755 /tmp/hw_bench && /usr/bin/rp2-su /tmp/hw_bench && rm -f /tmp/hw_bench"
