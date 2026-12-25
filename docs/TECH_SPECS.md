# PocketOS Technical Specifications

This document specifies the hardware interfaces, boot chain, local LLM engines, controls, and software architecture of PocketOS v0.9 for the Retroid Pocket 2 (2020).

## System Overview

PocketOS replaces the Android 6 runtime on the Retroid Pocket 2 (`real6580_weg_m`) with a minimal ARMv7 Linux userspace. The system keeps the stock Linux `3.18.19` kernel and renders directly to `/dev/fb0` without X11 or Wayland for the core shell.

```mermaid
flowchart TD
    BROM["MediaTek MT6580 BootROM + Preloader (Untouched)"] --> LK["Stock LK Bootloader"]
    LK -->|"para = boot-recovery"| REC["recovery: rp2os-boot.img (Linux 3.18.19 + initramfs.cpio.gz)"]
    REC -->|"mdev + mknod + atomic swap"| SD["FAT32 microSD (/mnt/sd/rp2os/rootfs.ext4)"]
    SD -->|"losetup /dev/loop0 + switch_root"| INIT["/sbin/rp2-init"]
    INIT --> WMT["Wi-Fi + BT Bring-Up (rp2-wmt-init, rp2-wifi, rp2-bt)"]
    INIT --> AUD["Audio + Power Setup (rp2-audio, 1100 mA charge, interactive governor)"]
    INIT --> ADB["USB ADB Gadget (adbd, FunctionFS, POCKETOS01)"]
    INIT --> UI["/usr/bin/pocket-ui (Static ARMv7 /dev/fb0 UI)"]
    UI --> LLM["Local LLM Engines (rp2-llm NEON + llama-cli GGUF)"]
    UI --> RETRO["Universal Libretro Runner (rp2-retro + 5 cores)"]
    UI --> MEDIA["Media + Web (ffmpeg NEON, rp2-pcm-play FFT, WebKit 2.46, NetSurf)"]
```

## Hardware Architecture

### Target Device and SoC

| Subsystem | Specification | PocketOS Interface |
| :--- | :--- | :--- |
| SoC | MediaTek MT6580 (`0x6580`, unprotected BROM) | ARMv7-A hard-float (`-mcpu=cortex-a7 -mfpu=neon-vfpv4`) |
| CPU | Quad-core ARM Cortex-A7 | `interactive` governor on wake, `powersave` on sleep |
| Memory | 1 GB LPDDR3 RAM | Static `musl` binaries and `mmap` model weights |
| Internal Storage | 8 GB eMMC (`/dev/mmcblk0p24`) | Optional `/mnt/internal` (`ext4` without 64-bit metadata) |
| External Storage | FAT32 microSD (`/dev/mmcblk1p1`) | Mounted at `/mnt/sd`, hosts `rootfs.ext4` and user folders |
| Display | 640x480 LCD inside 640x800 32bpp `mtkfb` | `/dev/fb0`, `y_off=160`, pixel format `R=0 G=8 B=16 A=24` |
| Video Output | Micro-HDMI port | Kernel `HDMI_Driver` (`/sys/hdmi/hpd`, `lcd`, `voice`) |
| Controls | Custom GPIO + dual ADC controller | `/dev/retroid_input` (`c 241 0`) + `/dev/input/event1` (`mtk-kpd`) |
| Wireless | MT6625L combo chip (Wi-Fi + Bluetooth + FM) | `/dev/wmtdetect`, `/dev/stpwmt`, `/dev/wmtWifi`, `/dev/stpbt` |
| Audio | MT6580 ALSA codec (speaker + 3.5 mm jack) | Direct `libasound.so.2` on `hw:0,0` at `48000 Hz` |
| Power and Charging | MT6350 PMIC | `/proc/mtk_battery_cmd/current_cmd`, `batt_vol` ADC telemetry |
| USB | USB-C without `5.1 kOhm` CC resistors | FunctionFS ADB gadget (`0E8D:201C`, `POCKETOS01`) via `C -> A -> C` |

### Display Pipeline

The MT6580 `mtkfb` driver exposes a 640x800 32-bit virtual framebuffer (`XBGR8888`, 4 bytes per pixel). The physical 640x480 LCD panel displays rows `160` through `639` (`y_off=160`).

PocketOS renders anti-aliased graphics and fonts to a RAM shadow buffer. It copies the visible 640x480 slice into `/dev/fb0` at `y_off=160` and calls `FBIOPAN_DISPLAY`.

In the QEMU ARMv7 simulator (`virtio-gpu-pci`), `y_off` detects `0` automatically when `phys_height == 480`.

### Input Subsystem

The Retroid Pocket 2 exposes two separate hardware input paths:

- **Gamepad controls (`/dev/retroid_input`, `c 241 0`):** A MediaTek kernel driver that returns a raw byte array containing GPIO button states and dual analog stick ADC axes. PocketOS captures clean resting baseline values at boot and saves them to `/tmp/rp2_base` so child processes share calibrated centers.
- **System keys (`/dev/input/event1`):** The `mtk-kpd` `evdev` interface reports `KEY_VOLUMEUP`, `KEY_VOLUMEDOWN`, and `KEY_POWER`.

`/dev/retroid_input` allows only one open descriptor at a time. PocketOS opens it with `O_CLOEXEC`, closes it before launching child engines (`rp2-retro`, `rp2-browser`, `netsurf-fb`), and retries on `EBUSY` when resuming.

Bluetooth gamepads connect through `rp2-bt` and inject standard Linux `evdev` events through `/dev/uhid`.

### Wireless and Bluetooth Stack

PocketOS brings up the MT6625L wireless chip without Android HAL services:

- **WMT initialization (`os/src/rp2_wmt_init.c`):** Opens `/dev/wmtdetect` and `/dev/stpwmt`, powers on the combo chip, loads firmware from `/etc/firmware/`, and enables `/dev/wmtWifi` to expose `wlan0`.
- **Wi-Fi (`os/usr/bin/rp2-wifi`):** Manages network scanning (`iw`), WPA authentication (`wpa_supplicant`), DHCP leases (`udhcpc` with `/etc/udhcpc/default.script`), and persistent credentials in `/mnt/internal/wpa.conf`.
- **Bluetooth (`os/src/rp2_bt/rp2_bt.c`):** A 189 KB static ARMv7 BTstack daemon talking directly to `/dev/stpbt` with `0%` idle CPU usage. It supports Classic HID Host for wireless controllers and A2DP Source with SBC encoding via `/tmp/rp2_bt_audio` for Bluetooth headphones.
- **Native FM and Web Radio (`ui/pocket_radio.h`, `os/src/rp2_fm_audio.c`):** Controls the MT6580 hardware FM tuner (`87.5` to `108.0 MHz`) via `MTK_FM_IOCTL_*` and `os/etc/fmr/mt6580_fm_cust.cfg`. Routes hardware FM I2S audio through ALSA `hw:0,21`, decodes RDS station text, stores 12 presets, and streams worldwide Wi-Fi radio.

### Audio Architecture

The MT6580 hardware codec operates natively at `48000 Hz` stereo S16LE on ALSA `hw:0,0`.

- **`os/usr/bin/rp2-audio`:** Configures MT6580 ALSA mixer paths for internal speakers and 3.5 mm headsets. Scales volume across 16 steps (`0` to `15`) and mutes speaker amps at `0`.
- **`os/src/rp2_pcm_play.c` (`rp2-pcm-play`):** Loads `libasound.so.2` via `dlopen` and applies `-8.5 dB` headroom to prevent speaker clipping. Computes a 256-point FFT into `/tmp/rp2_audio_viz` shared memory and locks `--metronome` beats to `snd_pcm_delay()`. In environments without `hw:0,0` (such as QEMU), `rp2-pcm-play` paces PCM frames in real time so the FFT visualizer still runs live.

### Power Management and Sleep

PocketOS manages MT6350 charging and suspend paths directly from userspace:

- **Fast charging (`1100 mA`):** Writes `1 0` to `/proc/mtk_battery_cmd/current_cmd` during boot in `os/sbin/rp2-init`, lifting the stock `450 mA` USB current limit.
- **Battery telemetry:** Reads hardware ADC millivolts from `/sys/class/power_supply/battery/batt_vol` and maps them through a 9-point Li-ion discharge curve (`3300 mV` to `4180 mV`).
- **Sleep mode (`enter_sleep_mode` in `ui/pocket_ui.c`):** Turns off indicator LEDs, sets `/sys/class/leds/lcd-backlight/brightness` to `0`, blanks `/dev/fb0`, and switches CPUs to `powersave`. When plugged into power, PocketOS stays in screen-off idle so `bat_thread_kthr` continues feeding the 32-second MT6350 charger watchdog. On battery, PocketOS enters deep `mem` suspend and wakes on `Power`, then restores `interactive` scaling, USB ADB, Wi-Fi, and ALSA audio.

## Boot Chain and Linux 3.18 Constraints

MediaTek MT6580 runs an older Linux `3.18.19` Android kernel with two important constraints:

- The kernel does not enable `CONFIG_DEVTMPFS`, so `initramfs/init` populates `/dev` manually with BusyBox `mdev -s` and explicit `mknod` calls.
- The `ext4` driver predates modern filesystem features, so every `ext4` image (`rootfs.ext4`, `browser.ext4`, and internal eMMC) must format with `-O ^metadata_csum,^64bit,^orphan_file`.

### Boot Sequence

1. The stock MediaTek `preloader` and `lk` bootloader read the `para` partition (`build/para-pocketos.bin`), which contains `boot-recovery\0`.
2. `lk` loads `build/rp2os-boot.img` from the `recovery` partition, leaving Android `boot` intact.
3. `scripts/pack_bootimg.py` preserves the stock kernel and legacy 512-byte MediaTek ramdisk header (`0x58881688`) while replacing the ramdisk with `build/initramfs.cpio.gz`.
4. `initramfs/init` mounts `/dev/mmcblk1p1` (FAT32 microSD) at `/mnt/sd`.
5. If `/mnt/sd/rp2os/rootfs.ext4.new` exists, `initramfs/init` atomically moves it over `rootfs.ext4` before mounting.
6. `initramfs/init` attaches `rootfs.ext4` to `/dev/loop0`, mounts it at `/newroot`, moves `/mnt/sd`, `/proc`, `/sys`, and `/dev`, and executes `switch_root /newroot /sbin/rp2-init`.
7. `os/sbin/rp2-init` mounts `/tmp` and `/run` and creates the microSD user folders.
8. `os/sbin/rp2-init` mounts optional `browser.ext4`, starts ADB, Wi-Fi, Bluetooth, and audio, and launches `/usr/bin/pocket-ui`.

## Software Architecture

### Local LLM Inference Stack

PocketOS delivers offline AI inference within 1 GB RAM through two complementary engines:

#### 1. Bare-Metal NEON Engine (`engine/rp2_llm.c`)

`rp2-llm` is a standalone C transformer engine tuned specifically for quad-core ARM Cortex-A7 (`armv7-a`, `neon-vfpv4`, `-O3 -ffast-math -funroll-loops`):

- **`.rp2m` binary format (`scripts/convert_rp2_model.py`):** Converts GGUF weights (F32, F16, Q4_0, Q4_1, Q6_K) into 64-byte-aligned Q4_0-64 blocks (34 bytes per 64 weights). Packs vocabulary tables and norm weights for Llama and Qwen3 models.
- **Zero-copy weight loading:** Maps the `.rp2m` file directly with `mmap`, keeping peak RAM well below 850 MB even for 0.6B and 1B models.
- **NEON integer matvec kernel:** Quantizes activations dynamically to Q8_0 (`BlockQ8`) and unrolls two rows per loop with `__builtin_prefetch`. Decodes FP16 scales via `FP16_LUT` and accumulates dot products with `vmull_s8`, `vmlal_s8`, `vpaddlq_s16`, and `vpadalq_s16`.
- **Spin-barrier thread pool:** Runs a 4-thread `SpinPool` to avoid futex wakeup latency on every layer projection.
- **Persistent daemon and OSK prediction:** `pocket-ui` keeps `rp2-llm --interactive` resident across chat turns (`EOT` byte `0x04`). It also calls `rp2-llm --predict-next` for gamepad keyboard word prediction.

#### 2. Static `llama.cpp` Engine (`llama-cli`)

`scripts/build_os.sh` compiles `llama.cpp` (`llama-completion`) as a static Cortex-A7 NEON binary so users can drop standard `.gguf` files directly into `Models/` without conversion.

Convert supported `.gguf` models to `.rp2m` for lower RAM usage and faster loading:

```bash
python3 ./scripts/convert_rp2_model.py path/to/model.gguf models/model.rp2m
```

| Model | Format | Size | Notes |
| :--- | :--- | :--- | :--- |
| Nejtron-1 50M Instruct | `.rp2m` / `.gguf` | 26 MB | Fast offline responses and emulator testing |
| SmolLM2 135M Instruct | `.gguf` | 101 MB | Lightweight general offline chat |
| Qwen3 0.6B | `.rp2m` / `.gguf` | 304 MB | Recommended balance of speed and quality |
| Llama 3.2 1B Instruct | `.rp2m` / `.gguf` | 628 MB | Larger 1B model fitting inside 1 GB RAM |

#### 3. Optional Wi-Fi Web Grounding

When Wi-Fi is online, `fetch_llm_web_context()` in `ui/pocket_ui.c` queries DuckDuckGo and Google News RSS with a 3-second timeout. It prepends concise real-time facts to the local prompt.

### Universal Native Libretro Runner (`engine/rp2_retro.c`)

`rp2-retro` loads ARMv7 `*_libretro.so` shared libraries dynamically via `dlopen`:

- **Bundled cores:** `fceumm_libretro.so` (NES), `snes9x2005_libretro.so` (SNES), `gambatte_libretro.so` (GB/GBC), `gpsp_libretro.so` (GBA with ARM dynarec), and `pcsx_rearmed_libretro.so` (PS1 with `ari64` ARM dynarec and NEON GPU).
- **Fast blitting:** Precomputes 64K RGB565 and 32K RGB1555 lookup tables for the exact framebuffer layout. Uses exact 2x row doubling when geometry matches and enforces 4:3 aspect scaling.
- **Audio resampling:** Linearly resamples any core sample rate to native MT6580 `48000 Hz` and writes directly to ALSA `hw:0,0` (or `44100 Hz` to `/tmp/rp2_bt_audio` for Bluetooth A2DP).
- **Speed and disk control:** Supports `1x` to `8x` frame-skip fast-forward (`R2`/`L2`) and a universal `HOME` menu (Resume, Save/Load State, Switch Disc, Exit). Persists `.m3u` active disc state and flushes SRAM periodically to `/mnt/sd/Games/Saves/`.

### Native Framebuffer Shell (`ui/pocket_ui.c`, `ui/pocket_views.h`, `ui/pocket_apps.h`)

The entire PocketOS shell compiles into a single static ARMv7 C binary (`/usr/bin/pocket-ui`) with zero runtime GUI framework dependencies:

- **Event-driven loop:** Redraws only on hardware input, active animations, or a 5-second status tick, keeping idle CPU usage at `0%`.
- **Typography and graphics:** Uses pre-baked anti-aliased fonts (`ui/hd_font.h` monospace and `ui/bible_serif_font.h` Charter serif at 14pt, 16pt, and 19pt). Draws alpha-blended shapes and decodes JPEG and PNG images via `stb_image.h`.
- **Dynamic microSD discovery:** Scans `Models/`, `Games/`, `Videos/`, `Music/`, and `Photos/` on boot and on rescan (`Y`). Deduplicates `.m3u` disc sets and loads user covers or renders console-styled fallback cards.
- **Dual-tier web engine:** Runs WebKitGTK 2.46 inside an Alpine ARMv7 chroot (`build/browser.ext4` with `Xvfb`, `XTest`, and `os/src/rp2_browser.c`). Falls back automatically to `netsurf-fb` (NetSurf 3.11) and a native HTML reader.
- **Media and web apps:** Includes Google, YouTube (`ffmpeg` pipe), Video (covers), Music (6 FFT visualizers), Radio (MT6580 FM and Wi-Fi), and Email (IMAPS).
- **Reading and utility apps:** Includes Bible (`RP2B` 66-book binary, 71 engravings, 3D page flip) and Art Wall (100 works). Also includes Weather, World Clock, Metronome, Photos, Files, Game of Life, and Terminal.

## Build System and QEMU Simulator

- **Cross-build container (`docker/Dockerfile.builder`):** Runs Alpine Linux `3.21` (`--platform=linux/arm/v7`) with `gcc`, `cmake`, `ninja`, `busybox-static`, and `e2fsprogs`.
- **Single-command build (`scripts/build_all.sh`):** Builds all five libretro cores, `rp2-bt`, `ffmpeg`, `bible.bin`, `llama-cli`, `rp2-llm`, `rp2-retro`, `rp2-pcm-play`, `rp2-wmt-init`, `pocket-ui`, `initramfs.cpio.gz`, and `rootfs.ext4`.
- **macOS QEMU simulator (`scripts/build_sim.sh`, `scripts/run_simulator.sh`):** Boots ARMv7 `rootfs.ext4` on an emulated 4-core Cortex-A7 (`qemu-system-arm -M virt`) with 1 GB RAM. Provides a 640x480 `virtio-gpu-pci` display, keyboard-to-gamepad input, networking, and a virtual microSD card.

## Storage Paths and Legacy Compatibility

| Content Type | Primary microSD Folder | Legacy Compatibility Paths |
| :--- | :--- | :--- |
| Local LLMs | `/mnt/sd/Models/` | `/mnt/sd/rp2os/models/`, `/mnt/internal/models/` |
| Game ROMs | `/mnt/sd/Games/{NES,SNES,GBC,GBA,PS1}/`, `/mnt/sd/Games/` | `/mnt/sd/roms/`, `/mnt/internal/roms/`, `/usr/share/roms/` |
| Console BIOS | `/mnt/sd/Games/BIOS/` | `/mnt/sd/roms/`, `/mnt/internal/roms/` |
| Game Covers | `/mnt/sd/Games/Covers/`, ROM sidecar | `/mnt/sd/roms/covers/`, `/mnt/internal/roms/covers/` |
| Game Backdrops | `/mnt/sd/Games/Screens/` | `/mnt/sd/roms/screens/`, `/mnt/internal/roms/screens/` |
| Saves and States | `/mnt/sd/Games/Saves/`, `/mnt/sd/Games/States/` | `/mnt/internal/roms/saves/`, `/mnt/internal/roms/states/` |
| Videos | `/mnt/sd/Videos/` | `/mnt/sd/Movies/`, `/mnt/sd/media/`, `/mnt/internal/media/` |
| Music | `/mnt/sd/Music/` | `/mnt/sd/media/`, `/mnt/internal/media/` |
| Photos | `/mnt/sd/Photos/` | `/mnt/sd/Wallpapers/`, `/mnt/sd/DCIM/`, `/mnt/internal/photos/` |

## Controls Reference

| Action | Retroid Pocket 2 | QEMU Simulator (Keyboard) |
| :--- | :--- | :--- |
| Switch top tabs (`AI AGENTS`, `GAMES`, `APPS`, `SYSTEM`) | `L1` / `R1` | `Q` / `W` |
| Move cursor / D-Pad | `D-Pad` / `Left Stick` | `Arrow Keys` |
| Confirm / Play / Open | `A` | `Z` |
| Back / Cancel / Stop | `B` | `X` |
| Type prompt / Secondary action | `X` | `A` |
| Switch model / Rescan / Theme | `Y` | `S` |
| Universal search / App controls overlay | `SELECT` | `Shift` |
| Fast-forward speed in games (`1x` to `8x`) | `L2` / `R2` | `1` / `2` |
| Exit app / In-game Save & Load menu | `HOME` | `H` |
| Volume down / up | `VOL-` / `VOL+` | `-` / `=` |
| Sleep / Wake (hold 8s for power off) | `Power` | - |
