#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

docker run --rm --platform linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder sh -c '
  gcc -O3 -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
    -ffast-math -funroll-loops -Wall -Wextra -static -pthread \
    /work/engine/rp2_llm.c -lm -o /work/build/rp2-llm
  strip /work/build/rp2-llm
  ls -lh /work/build/rp2-llm
'

adb wait-for-device
adb exec-out "/usr/bin/rp2-su mkdir -p /mnt/internal/models && /usr/bin/rp2-su chmod 777 /mnt/internal/models"
adb push "$ROOT_DIR/build/rp2-llm" /tmp/rp2-llm >/dev/null
adb exec-out "chmod 755 /tmp/rp2-llm"

for m in qwen3-0.6b.rp2m llama32-1b.rp2m; do
  if ! adb exec-out "[ -f '/mnt/internal/models/$m' ] && echo EXISTS" | grep -q EXISTS; then
    echo "=== Pushing $m to /mnt/internal/models/ ==="
    adb push "$ROOT_DIR/models/$m" "/mnt/internal/models/$m"
  fi
  echo "=== Bare-metal RP2-LLM Benchmark: $m ==="
  adb exec-out "/usr/bin/rp2-su sh -c 'echo 3 > /proc/sys/vm/drop_caches'"
  adb exec-out "/tmp/rp2-llm -m /mnt/internal/models/$m -t 4 -n 64 --bench -p 'Explain how an ARM CPU executes instructions in 3 concise bullet points.'"
done
