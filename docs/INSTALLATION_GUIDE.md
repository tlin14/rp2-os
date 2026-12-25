# Install PocketOS on Retroid Pocket 2 (2020)

This guide shows how to replace stock Android 6 on a Retroid Pocket 2 (2020) with PocketOS v0.9. The installation backs up your stock partitions and lets you restore Android 6 at any time.

> [!CAUTION]
> Never write to the `preloader` partition. Keep the backup files in `dumps/` safe after installation.

## Hardware and Cable Requirements

You need these items before you start:

- A Retroid Pocket 2 (2020) with a MediaTek MT6580 SoC (`real6580_weg_m`).
- A **USB-A to USB-C cable** or a **`USB-C -> USB-A -> USB-C` adapter bridge**.
- A FAT32-formatted microSD card (16 GB or larger recommended).
- A macOS or Linux computer with Docker, Python 3, `adb`, and a microSD card reader.

> [!IMPORTANT]
> Direct USB-C to USB-C cables do not work on the Retroid Pocket 2 (2020). Its USB-C port lacks `5.1 kOhm` CC resistors, so direct C-to-C cables supply no power and no data.

On macOS, install `libusb` and `android-platform-tools` with Homebrew:

```bash
brew install libusb android-platform-tools
```

## Step 1: Build PocketOS Images

Clone the repository and build the ARMv7 OS images inside Docker:

```bash
git clone https://github.com/tlin14/rp2-os.git
cd rp2-os
./scripts/build_all.sh
```

This command creates `build/initramfs.cpio.gz` and `build/rootfs.ext4`.

To also build the optional WebKit 2.46 JavaScript browser runtime (`build/browser.ext4`), run:

```bash
WITH_BROWSER=1 ./scripts/build_all.sh
```

## Step 2: Prepare the FAT32 microSD Card

1. Format your microSD card as FAT32 (MBR partition table).
2. Insert the microSD card into your computer and find its mount path (for example `/Volumes/RP2SD` on macOS).
3. Run the preparation script to copy PocketOS and create the drag-and-drop folders.

```bash
./scripts/prepare_sd.sh /Volumes/RP2SD
```

To also copy a local LLM model in the same command, pass the model path:

```bash
./scripts/prepare_sd.sh /Volumes/RP2SD models/qwen3-0.6b.rp2m
```

4. Drag and drop your local LLMs, ROMs, videos, music, and photos into the top-level folders on the microSD card.
5. Eject the microSD card safely from your computer. Do not insert it into the handheld yet.

## Step 3: Flash PocketOS Over MediaTek BROM

PocketOS leaves the Android `boot` and `preloader` partitions untouched. The installer backs up your stock partitions to `dumps/` and repacks the Linux `3.18.19` kernel with PocketOS `initramfs.cpio.gz`. It then writes the image to `recovery` and sets `para` to boot directly into `recovery`.

1. Remove the microSD card from the Retroid Pocket 2.
2. Power off the Retroid Pocket 2 completely.
3. Start the automated installer script on your computer:

```bash
./scripts/install_pocketos.sh
```

4. Hold **Volume Down** on the Retroid Pocket 2 and connect the USB-A to USB-C cable.
5. Keep holding **Volume Down** until `mtkclient` detects the device, then release the button.
6. Wait while the script backs up `boot.img`, `recovery.img`, `lk.img`, and `para.img` into `dumps/`.
7. Wait while the script builds `build/rp2os-boot.img` and `build/para-pocketos.bin`, flashes `recovery` and `para`, and resets the device.

> [!TIP]
> If the handheld does not enter BROM mode, hold **Power + Volume Down** for 15 seconds while connected.

## Step 4: First Boot Into PocketOS

1. Unplug the USB cable from the Retroid Pocket 2.
2. Insert your prepared microSD card into the handheld.
3. Hold the **Power** button to turn on the device.

The Retroid Pocket 2 now boots directly into PocketOS with zero Android runtime. Every future power-on boots directly into PocketOS.

## Step 5: Optional Internal eMMC Cleanup

By default, your original Android 6 `system` and `userdata` partitions remain untouched on the internal 8 GB eMMC. If you want to erase Android 6 and mount the internal storage as `/mnt/internal`:

1. Boot into PocketOS and connect the `USB-A to USB-C` cable.
2. Run the eMMC wipe script:

```bash
./scripts/wipe_android_emmc.sh
```

This script wipes Android partitions and formats `/dev/mmcblk0p24` as a Linux `3.18`-compatible `ext4` volume.

## Update PocketOS Over USB (No BROM Required)

After the first installation, you do not need BROM mode for normal OS updates.

1. Power on the Retroid Pocket 2 into PocketOS.
2. Connect the `USB-A to USB-C` cable to your computer.
3. Build and push the updated `rootfs.ext4`:

```bash
./scripts/release.sh
```

PocketOS automatically stages `rp2os/rootfs.ext4.new`, reboots, and swaps the root filesystem cleanly on the next boot.

## Add Files Over USB

You can copy files to the microSD card while PocketOS runs without removing the card:

```bash
./scripts/push_sd.sh /path/to/model.rp2m Models/model.rp2m
./scripts/push_sd.sh /path/to/game.gba Games/GBA/game.gba
./scripts/push_sd.sh /path/to/video.mp4 Videos/video.mp4
./scripts/push_sd.sh /path/to/song.mp3 Music/song.mp3
```

## Restore Stock Android 6

You can return to stock Android 6 at any time if you kept `dumps/recovery.img` and `dumps/para.img` (and did not wipe internal eMMC):

1. Remove the microSD card and power off the Retroid Pocket 2.
2. Run the restore command:

```bash
./scripts/install_pocketos.sh --restore
```

3. Hold **Volume Down** and plug in the `USB-A to USB-C` cable.
4. Wait for the script to restore `recovery` and `para` and reset the device.

## Troubleshooting

- **Device is not detected on USB:** Verify that you use a USB-A to USB-C cable or a `C -> A -> C` bridge. Direct USB-C to USB-C cables fail on this hardware.
- **Screen turns dark red at boot:** The kernel booted PocketOS `initramfs`, but it did not find `/rp2os/rootfs.ext4` on the microSD card. Re-run `./scripts/prepare_sd.sh` on a FAT32 card.
- **Check boot logs:** Insert the microSD card into your computer and read `rp2os/boot.log`.
