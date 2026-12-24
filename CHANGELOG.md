# Changelog

All notable changes to PocketOS for the Retroid Pocket 2 (2020) are documented in this file.

## v0.5 (2026-12-23)

### Added
- **Native Bluetooth stack (`rp2-bt`):** Built a 189 KB static ARMv7 BTstack daemon ([os/src/rp2_bt/rp2_bt.c](os/src/rp2_bt/rp2_bt.c), [scripts/build_bt.sh](scripts/build_bt.sh)) running directly on `/dev/stpbt` with `0%` idle CPU.
- **Bluetooth System UI:** Added **System -> Bluetooth** in [ui/pocket_ui.c](ui/pocket_ui.c) to scan (`Y`), connect (`A`), and disconnect (`X`) nearby controllers and audio devices.
- **Bluetooth controllers and audio:** Added Classic HID Host forwarding through `/dev/uhid` (with gamepad mapping in [engine/rp2_retro.c](engine/rp2_retro.c)) and A2DP Source + SBC stereo audio routing via `/tmp/rp2_bt_audio` for games and YouTube.
- **NetSurf 3.11 visual browser engine:** Built ARMv7 `netsurf-fb` ([scripts/build_netsurf.sh](scripts/build_netsurf.sh)) with a custom Retroid Pocket 2 framebuffer and input driver ([os/src/rp2_nsfb_linux.c](os/src/rp2_nsfb_linux.c)) supporting `y_off=160`, `XBGR8888`, analog-stick mouse pointer, `A` click, D-Pad scroll, `L1`/`R1` page scroll, `L2`/`R2` zoom, and `HOME` exit, launched directly from the **Google** app.
- **Native Google app:** Replaced Web Browser with a mobile-style **Google** app ([scripts/gen_google_logo.py](scripts/gen_google_logo.py), [ui/google_logo.h](ui/google_logo.h), [ui/pocket_ui.c](ui/pocket_ui.c)) featuring a pill search bar, live Google News Discover topic feeds (`Discover`, `Tech`, `Science`, `Sports`, `Business`), Search Results (`All`, `News`, `Wiki`), Knowledge Panels, and full webpage rendering via NetSurf.
- **Built-in NES games:** Bundled four classic NES ROMs (Tetris, Contra, The Legend of Kage, Circus Charlie) directly into `rootfs.ext4` at `/usr/share/roms/nes/` with real captured preview screenshots.
- **Documentation:** Updated [README.md](README.md) with an open-source overview, controls reference, and build/deploy guide.

### Changed
- **Apps order:** Reordered **Apps** so **Google** and **YouTube** appear at the top of the list.

### Fixed
- **Game audio:** Replaced the `aplay` pipe in [engine/rp2_retro.c](engine/rp2_retro.c) with direct `libasound.so.2` blocking ALSA output at native MT6580 `48000 Hz` with linear resampling for both NES and GBA cores.
- **YouTube audio:** Built [os/src/rp2_pcm_play.c](os/src/rp2_pcm_play.c) (`rp2-pcm-play`) with direct `libasound.so.2` playback, live volume scaling, `-8.5 dB` headroom, and native MT6580 `48000 Hz` output in [os/usr/bin/rp2-yt-play](os/usr/bin/rp2-yt-play).
- **HOME menu navigation:** Added analog stick polling in the `HOME` pause menu of [engine/rp2_retro.c](engine/rp2_retro.c).
- **Wake recovery:** Re-initialized Wi-Fi (`rp2-wifi init`) and audio (`rp2-audio init`) after waking from deep `mem` suspend in [ui/pocket_ui.c](ui/pocket_ui.c).

## v0.4 (2026-12-23)

### Added
- **Universal native libretro runner (`rp2-retro`):** Built [engine/rp2_retro.c](engine/rp2_retro.c) with 64K color-LUT blitting, exact 2x NES row doubling, low-latency ALSA audio, software volume scaling with on-screen bar, auto battery RAM saves (`/mnt/internal/roms/saves/`), and zero emulator menus on launch.
- **NES and GBA cores:** Added repeatable ARMv7 build scripts for FCEUmm ([scripts/build_nes_core.sh](scripts/build_nes_core.sh)) and gpSP with ARM dynarec ([scripts/build_gba_core.sh](scripts/build_gba_core.sh)).
- **Fast-forward and universal HOME pause menu:** Added `R2` (`1x -> 2x -> 4x -> 8x`) and `L2` (step down) frame-skip speed controls, plus an IDE-styled `HOME` pause overlay (Resume, Save State, Load State, Exit Game) saved under `/mnt/internal/roms/states/`.
- **Real ROM preview screenshots:** Added [scripts/gen_game_screens.py](scripts/gen_game_screens.py) and embedded real captured frames for Tengen NES Tetris, Contra (NES), and Pokemon Emerald (GBA) in the **Games** browser.
- **Battery footer and health diagnostic:** Replaced the footer RAM readout with a live battery icon and percentage from `/sys/class/power_supply/battery/batt_vol`, and added [scripts/check_battery.sh](scripts/check_battery.sh) for live voltage sag testing.

### Fixed
- **Charging speed (`1100 mA`):** Enabled `cmd_current_unlimited=1` (`charging_set_current: 0x5`) and the `interactive` CPU governor at boot in [os/sbin/rp2-init](os/sbin/rp2-init), lifting the `450 mA` USB charger cap.
- **Sleep-mode charging:** Fixed `enter_sleep_mode()` in [ui/pocket_ui.c](ui/pocket_ui.c) so charging stays in screen-off `powersave` idle (`bat_thread_kthr` keeps feeding the 32-second MT6350 charger watchdog), while unplugged sleep enters deep `mem` suspend and ignores 30-second charger watchdog wakeups.
- **First-sleep PWM backlight:** Synced `/sys/class/leds/lcd-backlight/brightness` at boot so the first Power press shuts off the PWM backlight completely.
- **Idle UI CPU and USB wake:** Switched [ui/pocket_ui.c](ui/pocket_ui.c) to event-driven redraws (dropping idle CPU from `18%` to `0%`) and added automatic USB ADB gadget re-enable on wake from `mem` suspend.
- **Emulator input baseline:** Saved clean boot-time `/dev/retroid_input` resting values to `/tmp/rp2_base` so holding `A` on game launch no longer inverts `A` in NES or GBA games.
- **Hardware speaker mute:** Updated [os/usr/bin/rp2-audio](os/usr/bin/rp2-audio) to disable speaker amps at volume `0`.

### Removed
- Removed the temporary homemade Tetris implementation in favor of real Tengen NES Tetris via `fceumm_libretro.so`.

## v0.3 (2026-12-22)

### Added
- **Native MT6580 Wi-Fi (`wlan0`):** Built [os/src/rp2_wmt_init.c](os/src/rp2_wmt_init.c) and [os/usr/bin/rp2-wifi](os/usr/bin/rp2-wifi) with persistent `/mnt/internal/wpa.conf`, live connecting modal, and footer Wi-Fi status icon.
- **Native ALSA speaker and headset audio:** Bundled `aplay`, `amixer`, and [os/usr/bin/rp2-audio](os/usr/bin/rp2-audio) with global `VOL+`/`VOL-` controls and footer volume indicator.
- **YouTube app:** Added InnerTube US JSON search, in-process JPEG cover decoding (`stb_image.h`), 24 fps Cortex-A7 NEON `ffmpeg` playback ([scripts/build_ffmpeg.sh](scripts/build_ffmpeg.sh)), stereo audio, seek (`L1`/`R1`), and prev/next video (`L2`/`R2`).
- **UI navigation:** Added the **Games** tab, folded **Files** into **System**, and standardized `HOME` as the universal exit/menu button.
