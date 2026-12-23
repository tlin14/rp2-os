#!/usr/bin/env bash
set -euo pipefail

if [ $# -lt 1 ]; then
  echo "Usage: $0 <local-model.gguf>"
  exit 1
fi

MODEL="$1"
BASE="$(basename "$MODEL")"
REMOTE="/mnt/internal/models/$BASE"

adb wait-for-device
adb exec-out "/usr/bin/rp2-su mkdir -p /mnt/internal/models && /usr/bin/rp2-su chmod 777 /mnt/internal/models"

if ! adb exec-out "[ -f '$REMOTE' ] && echo EXISTS" | grep -q EXISTS; then
  adb push "$MODEL" "$REMOTE"
fi

adb exec-out "/usr/bin/rp2-su sh -c 'echo 3 > /proc/sys/vm/drop_caches'"
adb exec-out "/usr/bin/llama-cli -m '$REMOTE' -t 4 -c 512 -n 64 --temp 0.6 --no-display-prompt --single-turn -p 'Explain in 3 concise bullet points how an ARM CPU executes instructions.'"
