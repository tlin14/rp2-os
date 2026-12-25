# PocketOS v0.9

**Turn your Retroid Pocket 2 (2020) into a pocket local AI handheld, retro console, and media companion.**

**The first standalone OS for the Retroid Pocket 2 built to run local LLMs offline.**

*Built exclusively with **Google Gemini Neon**.*

PocketOS replaces slow Android 6 completely. Your handheld boots straight into a fast, focused interface with offline AI, five retro consoles, and 16 native apps.

![PocketOS v0.9 Feature Tour](docs/media/pocketos-demo.gif)

---

## Pocket Local AI. Completely Offline.

Run real language models right in your pocket with zero cloud account and zero internet connection.

![Local LLM Streaming on PocketOS](docs/media/local-llm.gif)

- Chat offline on flights, trains, or anywhere with no Wi-Fi.
- Switch between local AI models anytime with one press of `Y`.
- Type faster on a gamepad with local next-word predictions.
- Pull live web facts automatically when Wi-Fi is connected.

| Local AI Chat | Instant Model Switcher |
| :---: | :---: |
| ![AI Agents](docs/media/ai-agents.png) | ![Local Models](docs/media/models-picker.png) |

---

## Five Classic Consoles. Zero Clutter.

Drop your games onto the microSD card and jump straight into gameplay with no confusing emulator menus.

![Retro Games Gallery Selection](docs/media/games-gallery.gif)

> [!NOTE]
> **PocketOS includes zero ROMs, BIOS files, or copyrighted game assets.** The titles shown in this emulator preview are empty placeholder demos. Supply your own legally obtained game backups on the microSD card.

- Play **NES, SNES, Game Boy Color, Game Boy Advance, and PlayStation 1** (including multi-disc games).
- Browse games in a smooth cover-art gallery with automatic console cards when box art is absent.
- Speed through slow sections with `1x` to `8x` fast-forward.
- Press `HOME` anytime to save state, load state, switch discs, or return to the gallery.

---

## 16 Native Apps Built for a Handheld

PocketOS ships with 16 purpose-built native apps designed for gamepad controls and a 4:3 pocket screen.

| 16 Native Apps | Music Player & 6 Live Visualizers |
| :---: | :---: |
| ![Apps Grid](docs/media/apps-grid.png) | ![Music Visualizer](docs/media/music-visualizer.png) |
| **Illustrated 66-Book Offline Bible** | **Art Wall (100 Masterpieces)** |
| ![Illustrated Bible](docs/media/bible-reader.png) | ![Art Wall](docs/media/art-wall.png) |
| **Root Linux Terminal** | **Instant Dark & Light Themes** |
| ![Root Terminal](docs/media/terminal.png) | ![Crisp Light Theme](docs/media/system-light.png) |

- **Google & Modern Web:** Search the web, read Discover news, view Knowledge Cards, and open live web pages.
- **YouTube & Local Video:** Search and watch YouTube or browse your own movies in a cover gallery.
- **Music & Live Visualizers:** Play MP3, FLAC, WAV, OGG, and M4A tracks with 6 full-screen music visualizers.
- **Native FM & Web Radio:** Tune over-the-air FM radio (87.5 to 108 MHz with station info) or stream worldwide internet stations.
- **Illustrated Bible & Art Wall:** Read all 66 books offline with 71 classic engravings and 3D page flips. Display 100 famous paintings with a desk clock.
- **Daily Tools:** Live Weather, World Clock, Metronome, Photos, Email, ChatGPT, Files, Game of Life, and Terminal.
- **Daily Carry Ready:** Instant Dark and Light themes, Wi-Fi, Bluetooth headphones and controllers, TV output, fast charging, and deep sleep.

---

## Drag and Drop on Your microSD Card

PocketOS creates a clean top-level folder structure on your microSD card automatically. Plug the card into any computer, drag your files in, and power on.

```text
<microSD card>/
├── Models/       Drop local AI models (.rp2m, .gguf)
├── Games/
│   ├── NES/      NES ROMs (.nes)
│   ├── SNES/     SNES ROMs (.sfc, .smc)
│   ├── GBC/      Game Boy & GBC ROMs (.gb, .gbc)
│   ├── GBA/      Game Boy Advance ROMs (.gba)
│   ├── PS1/      PlayStation 1 images (.cue + .bin, .m3u, .chd, .pbp, .iso)
│   ├── BIOS/     Optional console BIOS files
│   ├── Covers/   Optional box art matching the ROM name (.jpg, .png)
│   ├── Saves/    Automatic in-game saves
│   └── States/   Automatic save states
├── Videos/       Drop videos (.mp4, .mkv, .avi, .mov)
├── Music/        Drop music (.mp3, .flac, .wav, .ogg, .m4a, .aac)
├── Photos/       Drop photos (.jpg, .jpeg, .png)
└── rp2os/        PocketOS system files (do not delete)
```

---

## Getting Started

Replacing stock Android 6 takes only a few minutes, backs up your stock partitions first, and is completely reversible.

> [!IMPORTANT]
> Use a **USB-A to USB-C cable** (or a `C -> A -> C` adapter bridge). Direct USB-C to USB-C cables do not work on the Retroid Pocket 2 (2020).

1. Build PocketOS with Docker on macOS or Linux.
   ```bash
   ./scripts/build_all.sh
   ```
2. Optional: try PocketOS on macOS in the built-in emulator without a handheld.
   ```bash
   ./scripts/run_simulator.sh
   ```
3. Prepare a FAT32 microSD card and copy your models, games, videos, music, and photos.
   ```bash
   ./scripts/prepare_sd.sh /Volumes/RP2SD
   ```
4. Follow the step-by-step **[Installation Guide](docs/INSTALLATION_GUIDE.md)** to flash PocketOS safely (or restore stock Android 6 anytime).

### Documentation

- **[Installation Guide](docs/INSTALLATION_GUIDE.md):** Step-by-step guide to replace Android 6, update over USB, and restore stock Android.
- **[Technical Specs](docs/TECH_SPECS.md):** Hardware architecture, NEON LLM internals, boot chain, controls, and build pipeline.
- **[Changelog](CHANGELOG.md):** Full release history from v0.3 to v0.9.
- **[Contribute](CONTRIBUTING.md):** Development setup and contribution guide.

---

## Roadmap: v0.9 to v1.0

PocketOS is at **v0.9**. Two milestones remain before **v1.0**:

- [ ] **Cableless Wi-Fi Web UI:** Open a clean web page from any phone or computer on the same Wi-Fi network. Drag and drop models, games, covers, videos, music, and photos with zero USB cables.
- [ ] **LLM-Powered Self-Improvement:** Connect the on-device LLM to local logs, settings, and tools. The handheld can diagnose issues, write utilities, and improve PocketOS directly.

---

## Contribute

PocketOS is open source and welcomes contributors. Developers, designers, and Retroid Pocket 2 owners can all help build the v1.0 web UI, LLM self-improvement features, and hardware optimizations.

Read [CONTRIBUTING.md](CONTRIBUTING.md) and open an issue or pull request to join in.

## Credits

This entire repository was built exclusively with **Google Gemini Neon**.

## License

PocketOS uses the [MIT License](LICENSE).
