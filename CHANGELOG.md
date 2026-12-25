# Changelog

All notable changes to PocketOS for the Retroid Pocket 2 (2020) appear in this file.

## v0.9 (2026-12-25)

### Added
- **Clean drag-and-drop microSD card layout:** PocketOS creates top-level `Models/`, `Games/`, `Videos/`, `Music/`, `Photos/`, and `rp2os/` folders automatically on boot in [os/sbin/rp2-init](os/sbin/rp2-init). Users drop files into these folders and start using them immediately.
- **Dynamic ROM library scanner:** Replaced the hardcoded 17-game list in [ui/pocket_views.h](ui/pocket_views.h) and [ui/pocket_ui.c](ui/pocket_ui.c) with a dynamic scanner for `NES`, `SNES`, `GBC`, `GBA`, and `PS1` ROMs. Added `.m3u` multi-disc deduplication, cover lookup from `Games/Covers/` or sidecar files, gameplay backdrops from `Games/Screens/`, fallback cards, and live rescan (`Y`).
- **Portable microSD saves and BIOS lookup:** Updated [engine/rp2_retro.c](engine/rp2_retro.c) to load BIOS files from `Games/BIOS/`. PocketOS now saves battery RAM and states to `Games/Saves/` and `Games/States/` while keeping legacy eMMC compatibility.
- **Guided install and SD preparation scripts:** Added [scripts/prepare_sd.sh](scripts/prepare_sd.sh), [scripts/install_pocketos.sh](scripts/install_pocketos.sh) (with stock Android 6 `--restore`), [scripts/build_all.sh](scripts/build_all.sh), and [scripts/capture_demo_media.py](scripts/capture_demo_media.py).
- **Open-source documentation and media:** Added [LICENSE](LICENSE) (MIT), [CONTRIBUTING.md](CONTRIBUTING.md), [docs/INSTALLATION_GUIDE.md](docs/INSTALLATION_GUIDE.md), [docs/TECH_SPECS.md](docs/TECH_SPECS.md), and QEMU emulator screenshots and GIFs. Rewrote [README.md](README.md) and [CHANGELOG.md](CHANGELOG.md) in ASD-STE100 style.
- **Native FM and Web Radio app:** Added [ui/pocket_radio.h](ui/pocket_radio.h), [os/src/rp2_fm_audio.c](os/src/rp2_fm_audio.c), and `os/etc/fmr/mt6580_fm_cust.cfg` (replacing the cloud ChatGPT tile in the 5x3 grid). Supports MT6580 hardware FM tuning (`87.5` to `108 MHz`), RDS decoding, 12 presets, ALSA FM I2S audio, and worldwide Wi-Fi radio.

### Changed
- **Expanded audio and video codec support:** Updated [scripts/build_ffmpeg.sh](scripts/build_ffmpeg.sh) to enable MP3, FLAC, OGG, WAV, AVI, MPEG4, and HEVC decoding. Dropped music and video files now play immediately.
- **Model and media discovery:** Updated model, video, music, photo, and file scanners to check top-level `Models/`, `Videos/`, `Music/`, and `Photos/` folders first. Legacy paths remain supported.
- **Portable build scripts:** Removed personal host paths from [scripts/verify_os_on_mac.sh](scripts/verify_os_on_mac.sh) and [scripts/gen_ui_assets.py](scripts/gen_ui_assets.py), and generalized [scripts/fetch_game_covers.py](scripts/fetch_game_covers.py).
- **Verified USB microSD transfers:** Updated [scripts/push_sd.sh](scripts/push_sd.sh) and [scripts/deploy_usb.sh](scripts/deploy_usb.sh) to copy safely onto FAT32, verify remote byte counts, and flush writes before reboot.

### Removed
- Removed 17 hardcoded commercial game screenshot headers (`ui/*_screens.h`) to keep the open-source repository free of proprietary game assets and reduce `pocket-ui` binary size.

## v0.7 (2026-12-24)

### Added
- **WebKit 2.46 JavaScript browser:** Added [os/src/rp2_browser.c](os/src/rp2_browser.c), [os/usr/bin/rp2-browser-run](os/usr/bin/rp2-browser-run), and [scripts/build_browser.sh](scripts/build_browser.sh) to render modern JavaScript web pages inside an optional `browser.ext4` runtime.
- **Game Boy Color core:** Added the Gambatte libretro core via [scripts/build_gbc_core.sh](scripts/build_gbc_core.sh).
- **Multi-disc PlayStation 1 support:** Added `.m3u` playlist parsing, active disc persistence, and live disc switching inside the `HOME` menu of [engine/rp2_retro.c](engine/rp2_retro.c).
- **Chunked large-file USB transfer:** Updated [scripts/push_sd.sh](scripts/push_sd.sh) to stream files larger than 200 MB in chunks over ADB without exhausting `/tmp` RAM.

### Changed
- **ROM-free git repository:** Added ROM and media patterns to [.gitignore](.gitignore) and added [scripts/push_roms.sh](scripts/push_roms.sh) for syncing user ROMs to the microSD card.

## v0.6 (2026-12-24)

### Added
- **Heirloom Illustrated Bible:** Added a paginated 66-book offline Berean Standard Bible reader in [ui/pocket_apps.h](ui/pocket_apps.h) and [ui/pocket_views.h](ui/pocket_views.h). Added [scripts/build_bible.py](scripts/build_bible.py), Charter serif fonts (`14pt`, `16pt`, `19pt`), 71 public-domain wood engravings, three paper themes, ribbon bookmarks, and a 3D page-flip animation.
- **Music app with 6 live FFT visualizers:** Split media playback into dedicated **Video** and **Music** apps. Added a 256-point real-time FFT analyzer to [os/src/rp2_pcm_play.c](os/src/rp2_pcm_play.c) driving six selectable visual effects (`Neon Spectrum`, `Aurora Ribbon`, `Celestial Halo`, `Piano Starlight`, `Cosmic Warp`, `Ghibli Pond`).
- **Terminal app:** Added a root `/bin/sh` terminal with persistent working directory, streaming output, command history, 12 quick commands, and `^C` interrupt.
- **Real IMAPS Email client:** Added TLS port 993 sign-in, 3-layer gamepad OSK, persistent `0600` credentials, RFC 2047 decoding, and a full-screen reader.
- **Art Wall (100 Masterpieces):** Added [scripts/fetch_art_collection.py](scripts/fetch_art_collection.py) and [ui/art_catalog.h](ui/art_catalog.h) with 100 curated public-domain paintings, fit/fill framing, clock overlay, and slideshow.
- **World Clock and Live Weather:** Redesigned World Clock with an analog dial, 24-hour solar bar, six city cards, custom city search, and chronograph. Added Wi-Fi IP geolocation, 24-hour hourly forecast, and 5-day forecast in Weather.
- **SNES and PS1 cores plus local LLM upgrades:** Added `snes9x2005` and `pcsx_rearmed` cores with 4:3 aspect scaling. Added Qwen3 next-word OSK prediction and optional Wi-Fi web grounding.

### Changed
- **Full-screen app layout:** Removed persistent top and bottom bars inside apps. Pressing `SELECT` opens a frosted-glass controls overlay, and `HOME` exits every app.
- **Boot animation:** Updated the boot spark in [ui/pocket_boot.h](ui/pocket_boot.h) to a rainbow gradient.

### Fixed
- **NetSurf framebuffer and input crash:** Fixed `/dev/retroid_input` `ioctl` argument passing and 60 Hz `FBIOPAN_DISPLAY` flushing in [os/src/rp2_nsfb_linux.c](os/src/rp2_nsfb_linux.c).
- **Metronome beat sync:** Added direct ALSA `--metronome` mode in [os/src/rp2_pcm_play.c](os/src/rp2_pcm_play.c) locked to hardware playback frames.
- **Emulator input handoff:** Added `O_CLOEXEC`, `EBUSY` retries, and baseline persistence for `/dev/retroid_input` across [ui/pocket_ui.c](ui/pocket_ui.c) and [engine/rp2_retro.c](engine/rp2_retro.c).

## v0.5 (2026-12-23)

### Added
- **Native Bluetooth stack (`rp2-bt`):** Built a 189 KB static ARMv7 BTstack daemon ([os/src/rp2_bt/rp2_bt.c](os/src/rp2_bt/rp2_bt.c)) on `/dev/stpbt`. Added HID controller support (`/dev/uhid`) and A2DP audio routing.
- **Google app and NetSurf 3.11 engine:** Added a native Google app with Discover feeds, search results, Knowledge Panels, and visual webpage rendering via ARMv7 `netsurf-fb`.

### Fixed
- **48000 Hz native ALSA audio:** Switched [engine/rp2_retro.c](engine/rp2_retro.c) and [os/src/rp2_pcm_play.c](os/src/rp2_pcm_play.c) to direct `libasound.so.2` playback at native MT6580 `48000 Hz`.
- **Sleep wake recovery:** Re-initialized Wi-Fi and audio after waking from deep `mem` suspend.

## v0.4 (2026-12-23)

### Added
- **Universal libretro runner (`rp2-retro`):** Added [engine/rp2_retro.c](engine/rp2_retro.c) with 64K color-LUT blitting, FCEUmm (NES), and gpSP (GBA). Added `1x` to `8x` fast-forward, auto saves, and a `HOME` menu.
- **Battery telemetry:** Added voltage-based battery percentage in the footer and [scripts/check_battery.sh](scripts/check_battery.sh).

### Fixed
- **1100 mA fast charging and sleep power:** Enabled MT6350 `1100 mA` charging and `interactive` CPU scaling. Added clean PWM backlight shutoff, `0%` idle UI CPU, and ADB wake recovery.

## v0.3 (2026-12-22)

### Added
- **Native Wi-Fi and ALSA audio:** Added MT6580 WMT Wi-Fi bring-up ([os/src/rp2_wmt_init.c](os/src/rp2_wmt_init.c)), `rp2-wifi`, and `rp2-audio`.
- **YouTube app:** Added US InnerTube search, JPEG thumbnail decoding, and 24 fps NEON `ffmpeg` video playback.
