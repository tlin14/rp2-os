# PocketOS for Retroid Pocket 2 (2020)

PocketOS is a standalone ARMv7 Linux operating system for the **Retroid Pocket 2 (2020)** (`real6580_weg_m`, MediaTek MT6580). It removes the Android 6 runtime completely and boots directly into a native `/dev/fb0` handheld OS with offline AI inference, retro game emulation, Wi-Fi, Bluetooth, YouTube, and web browsing.

## Target Hardware

- **SoC:** MediaTek MT6580 quad-core ARM Cortex-A7 (ARMv7, NEON, VFPv4)
- **Memory and storage:** 1 GB RAM, 8 GB internal eMMC (`/mnt/internal`), FAT32 microSD (`/mnt/sd`)
- **Display:** 640x480 LCD centered at `y_off=160` inside a 640x800 32bpp `mtkfb` framebuffer, plus micro-HDMI output (`/sys/hdmi/`)
- **Input:** Native `/dev/retroid_input` (GPIO + dual analog ADC) and `/dev/input/event1` (Volume and Power)
- **Kernel:** Stock Linux `3.18.19` with custom BusyBox initramfs and a 96 MB `ext4` root filesystem

## Key Features

### 1. Offline-First AI Agent UI
- Flat IDE-style native framebuffer UI ([ui/pocket_ui.c](ui/pocket_ui.c)) with Light and Dark themes, crisp anti-aliased fonts, and `0%` idle CPU usage (event-driven redraws).
- Runs local GGUF models via static Cortex-A7 NEON `llama-cli` and bare-metal quantized `.rp2m` models via [engine/rp2_llm.c](engine/rp2_llm.c).
- Persistent chat sessions with streaming output, live `tok/s` speed readout, 5 dynamic home prompts, 3 suggested follow-ups, and an on-screen keyboard with word suggestions.

### 2. Native Retro Gaming (NES + GBA)
- Console-like universal libretro runner ([engine/rp2_retro.c](engine/rp2_retro.c), `/usr/bin/rp2-retro`) with 64K color-LUT blitting, exact 2x NES row doubling, low-latency ALSA stereo audio, and zero emulator menus on launch.
- Bundled ARMv7 cores: **FCEUmm** (`fceumm_libretro.so`, NES) and **gpSP** (`gpsp_libretro.so`, GBA with ARM dynarec and built-in HLE BIOS).
- Frame-skip fast-forward (`R2` steps `1x -> 2x -> 4x -> 8x`, `L2` steps down).
- Automatic battery RAM persistence (`/mnt/internal/roms/saves/`) and a universal `HOME` pause menu (Resume, Save State, Load State, Exit Game).
- Real ROM-captured preview screenshots in the **Games** browser with four built-in NES classics (Tetris, Contra, The Legend of Kage, Circus Charlie) bundled in `/usr/share/roms/nes/` plus Pokemon Emerald (GBA).

### 3. Native Apps
- **Google + NetSurf Engine:** Mobile-style native Google app with pill search bar, live Google News Discover topic feeds (`Discover`, `Tech`, `Science`, `Sports`, `Business`), Search Results (`All`, `News`, `Wiki`), Knowledge Panels, and full visual webpage rendering (HTML, CSS, PNG/JPEG/GIF/SVG images) via a custom ARMv7 **NetSurf 3.11** framebuffer engine with analog-stick mouse cursor.
- **YouTube:** Live US search via InnerTube API, JPEG cover thumbnails, smooth 24 fps hardware-scaled video via minimal Cortex-A7 NEON `ffmpeg`, stereo audio, seek (`L1`/`R1`), and prev/next video (`L2`/`R2`).
- **Input Tester:** Verifies every button, analog stick, volume key, and power key.
- **Game of Life:** Native cellular automaton demo on `/dev/fb0`.

### 4. Native Hardware Drivers and Power Management
- **Wi-Fi (`wlan0`):** Bare-metal MT6580 WMT bring-up ([os/src/rp2_wmt_init.c](os/src/rp2_wmt_init.c)) with `wpa_supplicant`, DHCP, auto-reconnect on boot, and live footer icon.
- **Bluetooth (`rp2-bt`):** 189 KB static **BTstack** daemon ([os/src/rp2_bt/rp2_bt.c](os/src/rp2_bt/rp2_bt.c)) running directly on `/dev/stpbt` with HID Host (`/dev/uhid`) for controllers and A2DP Source + SBC audio routing (`/tmp/rp2_bt_audio`) for AirPods and Bluetooth headphones.
- **Audio:** Native MT6580 ALSA speaker and headset setup ([os/usr/bin/rp2-audio](os/usr/bin/rp2-audio)) with software volume scaling, full mute at `0`, and live footer volume readout.
- **Charging and Sleep:** Unlocks MT6350 `1100 mA` charging (`0x5`) via `/proc/mtk_battery_cmd/current_cmd`, boots with the `interactive` CPU governor, turns off the PWM backlight cleanly on sleep, keeps `bat_thread_kthr` alive during screen-off charging, and enters deep `mem` suspend on battery.
- **Battery Health:** Live footer battery percentage from hardware ADC voltage (`batt_vol`) and a 4-core load sag diagnostic script ([scripts/check_battery.sh](scripts/check_battery.sh)).

## Controls

- **Global:** `L1` / `R1` switch left rail tabs (`AI`, `Models`, `Games`, `Apps`, `System`); `VOL+` / `VOL-` change volume; `Power` enters or exits sleep; `HOME` exits apps or opens the in-game Save/Load State menu.
- **Emulators:** `D-Pad` / `Left Stick` move, `A`/`B`/`X`/`Y`/`L1`/`R1`/`START`/`SELECT` map to console buttons, `R2` increases speed (`1x` to `8x`), `L2` decreases speed, `HOME` opens the Save/Load/Exit menu.

## Repository Layout

```text
engine/       Native C engines (rp2_llm.c, rp2_retro.c)
ui/           Framebuffer IDE UI (pocket_ui.c, HD fonts, icons, game screenshots)
os/           Rootfs userspace (rp2-init, rp2-wmt-init, rp2-bt, rp2-wifi, rp2-audio, rp2-yt-play)
initramfs/    Early boot init script mounting microSD rootfs.ext4
scripts/      Reproducible Docker build, emulator core, asset, deploy, and battery scripts
docker/       ARMv7 Alpine cross-build container definition (rp2os-builder)
```

## Build and Deploy

All ARMv7 binaries build inside the `rp2os-builder` Docker image (`--platform=linux/arm/v7`).

```bash
# Build optional cores and daemons (cached in build/)
./scripts/build_nes_core.sh
./scripts/build_gba_core.sh
./scripts/build_bt.sh
./scripts/build_ffmpeg.sh

# Build PocketOS (initramfs.cpio.gz + rootfs.ext4)
./scripts/build_os.sh

# Test locally on macOS in QEMU
./scripts/run_simulator.sh

# Build and deploy over USB ADB (connect RP2 with a C -> A -> C cable)
./scripts/release.sh

# Push a file to microSD over USB
./scripts/push_sd.sh <local-file> <sd-relative-path>

# Run live battery health and voltage sag test over USB
./scripts/check_battery.sh
```

## Hardware Notes

- **USB cable requirement:** The Retroid Pocket 2 (2020) lacks `5.1 kOhm` CC resistors on its USB-C port. Direct USB-C to USB-C cables do not supply power or data. Use a **USB-A to USB-C** cable for charging and a **`C -> A -> C`** bridge for macOS ADB or BROM flashing.
- **TV output:** The top micro-HDMI port is supported natively by the kernel `HDMI_Driver` (`/sys/hdmi/hpd`, `/sys/hdmi/lcd`, `/sys/hdmi/voice`).
- **Backups:** Keep `dumps/boot.img`, `dumps/recovery.img`, and `dumps/lk.img` intact, and never overwrite `preloader`.
