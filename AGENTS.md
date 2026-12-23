# AGENTS.md: PocketOS on Retroid Pocket 2

## Goal
Build and run PocketOS, a minimal ARMv7 Linux OS for the Retroid Pocket 2 (2020), with zero Android runtime dependency.

## Engineering Rules
- Put repeatable procedures in scripts, not prose.
- Do not write comments in code. Keep code clean and self-documenting.
- Keep `dumps/boot.img`, `dumps/recovery.img`, and `dumps/lk.img` intact.
- Never overwrite `preloader`.

## Hardware Facts
- **Device:** Retroid Pocket 2 (2020), `real6580_weg_m`, MediaTek MT6580 (`0x6580`, unprotected), quad-core Cortex-A7 ARMv7 (`neon`, `vfpv4`), 1 GB RAM, 8 GB eMMC, FAT32 microSD (`/dev/mmcblk1p1`).
- **Display:** 640x480 LCD centered at `y_off=160` inside a 640x800 32bpp `mtkfb` framebuffer (`R=0 G=8 B=16`).
- **Boot chain:** `para` holds `boot-recovery\0` (`build/para-pocketos.bin`). `recovery` holds `build/rp2os-boot.img` (Linux `3.18.19` + `build/initramfs.cpio.gz`). Every power-on boots directly into PocketOS.
- **Input:** Native `/dev/retroid_input` (`c 241 0`, GPIO + ADC map in `ui/pocket_ui.c`). Volume and Power use `/dev/input/event1`.
- **Linux 3.18 constraints:** No `devtmpfs`; format `rootfs.ext4` with `-O ^metadata_csum,^64bit,^orphan_file`.
- **USB cable:** Direct USB-C to USB-C fails. Use a `C -> A -> C` bridge for both ADB (`POCKETOS01`, `0E8D:201C`) and BROM (`0e8d:0003`).

## Release and Deploy Process
1. Test in QEMU on macOS: `./scripts/run_simulator.sh`
2. Connect the RP2 with the `C -> A -> C` cable while PocketOS runs.
3. Build and deploy over USB: `./scripts/release.sh` (or `./scripts/release.sh /path/to/model.gguf`).
4. Copy any file to the microSD card over USB: `./scripts/push_sd.sh <local-file> <sd-relative-path>`.
5. Rebuild only: `./scripts/build_os.sh`.
6. Repack boot image only (when `initramfs/init` changes): `python3 ./scripts/pack_bootimg.py dumps/recovery.img build/initramfs.cpio.gz build/rp2os-boot.img`.

## BROM Recovery (Only If Boot Image Changes)
1. Remove the microSD card and power off the RP2.
2. Export `DYLD_LIBRARY_PATH=/opt/homebrew/lib`.
3. Pass `--preloader tools/mtkclient/mtkclient/Loader/Preloader/preloader_esky6580_we_n.bin` after the `mtk.py` subcommand (`r`, `w`, `reset`).
4. Hold **Volume Down** (or **Power + Volume Down** for 15s if stuck) and plug in the `C -> A -> C` cable.
5. Run `mtk.py reset --preloader ...` after flashing.
