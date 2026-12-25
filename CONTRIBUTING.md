# Contribute to PocketOS

We welcome contributors to help build PocketOS for the Retroid Pocket 2 (2020). You can contribute code, hardware fixes, emulator improvements, UI design, and documentation.

## Priorities for v1.0

PocketOS v0.9 runs local LLMs, five retro consoles, and 15 native apps including hardware FM and Web Radio. Two core milestones remain before the v1.0 release.

### 1. Web-Based Wi-Fi File Manager

We need a lightweight HTTP server that runs on the Retroid Pocket 2 on the same Wi-Fi network. Users should open a clean web page on a phone or computer and drag and drop files directly onto the microSD card.

The v1.0 web UI should meet these goals:

- Serve a single-page HTML interface from the handheld with low RAM usage under 15 MB.
- Show the local IP address and a QR code inside PocketOS under System settings.
- Allow users to drag and drop files into `Models/`, `Games/`, `Videos/`, `Music/`, and `Photos/`.
- Show live upload progress and available microSD card space.
- Avoid heavy runtime dependencies such as Node.js or Python on the handheld.

A small static C HTTP server (or BusyBox `httpd` with CGI) fits the 1 GB RAM target best.

### 2. LLM-Powered Self-Improvement

We want the on-device LLM to help the Retroid Pocket 2 improve itself safely:

- Read local system telemetry and logs (`/mnt/sd/rp2os/boot.log`, battery voltage, Wi-Fi state) to diagnose problems.
- Generate and validate shell scripts, app presets, and tuning configs with explicit user confirmation.
- Propose and test safe system improvements directly from the handheld.

## Other Areas for Contributions

You can also help with these tasks:

- Improve ARMv7 NEON inference speed in `engine/rp2_llm.c` and add new model architectures in `scripts/convert_rp2_model.py`.
- Test and tune additional libretro cores in `engine/rp2_retro.c`.
- Improve Bluetooth controller mapping and A2DP audio stability in `os/src/rp2_bt/rp2_bt.c`.
- Expand micro-HDMI TV output settings and audio routing.
- Report bugs with logs from `/mnt/sd/rp2os/boot.log`.

## Set Up a Development Environment

1. Install Docker Desktop (with `linux/arm/v7` emulation), Python 3, Pillow, and `qemu-system-arm`.
2. Clone the repository and build the OS images.
   ```bash
   ./scripts/build_all.sh
   ```
3. Launch PocketOS locally in the QEMU ARMv7 simulator.
   ```bash
   ./scripts/run_simulator.sh
   ```

You do not need a physical Retroid Pocket 2 to develop UI features, test apps, or build the v1.0 web file manager.

## Coding Standards

Follow these repository rules before you open a pull request:

- Put repeatable procedures in scripts under `scripts/`.
- Write clean, self-documenting code without inline comments.
- Keep all ARMv7 binaries compatible with Linux `3.18.19` and `musl`.
- Format `ext4` images with `-O ^metadata_csum,^64bit,^orphan_file`.
- Never commit copyrighted ROMs, BIOS files, model weights, or stock partition dumps.
- Write all new documentation in Simplified Technical English (ASD-STE100 style).

## Submit a Pull Request

1. Fork the repository and create a topic branch from `main`.
2. Make focused changes and test them with `./scripts/build_os.sh` and `./scripts/run_simulator.sh`.
3. Verify that `pocket-ui` and native engines compile cleanly with zero warnings.
4. Open a pull request that states the problem, the change, and how you tested it.
5. Attach a simulator screenshot or GIF when your change updates the UI.
