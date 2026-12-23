# PocketOS for Retroid Pocket 2 (MT6580A)

Minimal ARMv7 Linux OS designed for the original Retroid Pocket 2 (2020).
It reuses the stock Android Linux kernel (for display, gamepad, and microSD drivers) and replaces the Android userspace with a tiny static `musl` Linux root filesystem.

Removing Android frees roughly 850 MB to 900 MB of RAM out of 1 GB for local LLM inference.

## Architecture

- **Initramfs (`build/initramfs.cpio.gz`):** BusyBox `/init` mounts the microSD card and runs `switch_root` into `rp2os/rootfs.ext4`.
- **Rootfs (`build/rootfs.ext4`):** 64 MB ext4 image containing BusyBox, `/sbin/rp2-init`, `/usr/bin/pocket-ui`, and `/usr/bin/llama-cli`.
- **UI (`ui/pocket_ui.c`):** Zero-dependency Linux framebuffer UI (`/dev/fb0`) controlled by gamepad D-pad and buttons (`/dev/input/event*`).
- **AI Runtime:** Static ARMv7 Cortex-A7 NEON build of `llama.cpp` (`llama-cli`).

## Build

Requires Docker Desktop with ARMv7 emulation:

```bash
docker build --platform=linux/arm/v7 -t rp2os-builder -f docker/Dockerfile.builder .
./scripts/build_os.sh
```

Outputs in `build/`:
- `build/llama-cli` (static ARMv7 binary)
- `build/pocket-ui` (static ARMv7 framebuffer UI)
- `build/initramfs.cpio.gz` (ramdisk for `boot.img`)
- `build/rootfs.ext4` (Linux OS root filesystem for the microSD card)

## Prepare the microSD Card

1. Format the microSD card as FAT32.
2. Create `rp2os/` and `rp2os/models/` on the microSD card.
3. Copy `build/rootfs.ext4` to `rp2os/rootfs.ext4`.
4. Copy one or more small GGUF models to `rp2os/models/` (for example `SmolLM2-135M-Instruct-Q4_K_M.gguf`, `SmolLM2-360M-Instruct-Q4_K_M.gguf`, or `Qwen2.5-0.5B-Instruct-Q4_K_M.gguf`).

## Pack and Flash `boot.img` (Requires USB-A to USB-C Data Cable)

1. Dump your stock `boot.img` using `mtkclient` (or SP Flash Tool):
   ```bash
   ./scripts/mtk_dump_boot.sh
   ```
2. Repack with our custom initramfs:
   ```bash
   python3 ./scripts/pack_bootimg.py dumps/boot.img build/initramfs.cpio.gz build/rp2os-boot.img
   ```
3. Flash `build/rp2os-boot.img` to `recovery` first (safer dual-boot test) or `boot` via `mtkclient`:
   ```bash
   # Dual-boot test on recovery partition (keeps Android intact)
   mtk w recovery build/rp2os-boot.img
   ```
