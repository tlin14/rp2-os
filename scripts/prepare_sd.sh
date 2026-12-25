#!/usr/bin/env bash
set -euo pipefail

if [ $# -lt 1 ]; then
  echo "Usage: $0 <microsd-mount-path> [model-file]"
  echo "Example: $0 /Volumes/RP2SD models/qwen3-0.6b.rp2m"
  exit 1
fi

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
SD_MNT="${1%/}"
MODEL_FILE="${2:-}"

if [ ! -d "$SD_MNT" ]; then
  echo "ERROR: Directory does not exist: $SD_MNT"
  exit 1
fi

if [ ! -f "$ROOT_DIR/build/rootfs.ext4" ]; then
  echo "ERROR: build/rootfs.ext4 not found. Run ./scripts/build_all.sh first."
  exit 1
fi

mkdir -p \
  "$SD_MNT/Models" \
  "$SD_MNT/Games/NES" \
  "$SD_MNT/Games/SNES" \
  "$SD_MNT/Games/GBC" \
  "$SD_MNT/Games/GBA" \
  "$SD_MNT/Games/PS1" \
  "$SD_MNT/Games/BIOS" \
  "$SD_MNT/Games/Covers" \
  "$SD_MNT/Games/Screens" \
  "$SD_MNT/Games/Saves" \
  "$SD_MNT/Games/States" \
  "$SD_MNT/Videos" \
  "$SD_MNT/Music" \
  "$SD_MNT/Photos" \
  "$SD_MNT/rp2os"

cp -f "$ROOT_DIR/build/rootfs.ext4" "$SD_MNT/rp2os/rootfs.ext4"

if [ -f "$ROOT_DIR/build/browser.ext4" ]; then
  cp -f "$ROOT_DIR/build/browser.ext4" "$SD_MNT/rp2os/browser.ext4"
fi

if [ -n "$MODEL_FILE" ] && [ -f "$MODEL_FILE" ]; then
  cp -f "$MODEL_FILE" "$SD_MNT/Models/$(basename "$MODEL_FILE")"
fi

cat > "$SD_MNT/README.txt" <<'EOF'
PocketOS microSD Card Folders

Copy your files into the folders below. Insert the card into the Retroid Pocket 2 and power it on.

- Models/       Local LLM files (.rp2m or .gguf)
- Games/NES/    Nintendo Entertainment System ROMs (.nes)
- Games/SNES/   Super Nintendo ROMs (.sfc, .smc)
- Games/GBC/    Game Boy and Game Boy Color ROMs (.gb, .gbc)
- Games/GBA/    Game Boy Advance ROMs (.gba)
- Games/PS1/    PlayStation 1 images (.cue + .bin, .m3u, .chd, .pbp, .iso)
- Games/BIOS/   Optional console BIOS files (for example scph5501.bin)
- Games/Covers/  Optional game box art matching the ROM filename (.jpg or .png)
- Games/Screens/ Optional gameplay backdrop art matching the ROM filename (.jpg or .png)
- Games/Saves/  Automatic in-game battery saves (.srm)
- Games/States/ Automatic save states (.state)
- Videos/       Video files (.mp4, .mkv, .avi, .mov)
- Music/        Audio tracks (.mp3, .flac, .wav, .ogg, .m4a, .aac)
- Photos/       Images for Photos app (.jpg, .jpeg, .png)
- rp2os/        PocketOS system images (do not delete)
EOF

sync
echo "Prepared PocketOS microSD card at $SD_MNT"
ls -la "$SD_MNT"
