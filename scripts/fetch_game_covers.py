#!/usr/bin/env python3
import os
import sys
import urllib.parse
import urllib.request
from PIL import Image

SYSTEM_URLS = {
    "nes": "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Nintendo_Entertainment_System/master/Named_Boxarts/",
    "snes": "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Super_Nintendo_Entertainment_System/master/Named_Boxarts/",
    "gbc": "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Game_Boy_Color/master/Named_Boxarts/",
    "gba": "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Game_Boy_Advance/master/Named_Boxarts/",
    "ps1": "https://raw.githubusercontent.com/libretro-thumbnails/Sony_-_PlayStation/master/Named_Boxarts/",
}


def fetch_cover(system, title_name, out_path):
    base = SYSTEM_URLS.get(system.lower())
    if not base:
        raise ValueError(f"Unsupported system: {system}")
    url = base + urllib.parse.quote(f"{title_name}.png")
    req = urllib.request.Request(url, headers={"User-Agent": "PocketOS/0.9"})
    with urllib.request.urlopen(req, timeout=15) as resp:
        raw = resp.read()
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    tmp_path = out_path + ".tmp.png"
    with open(tmp_path, "wb") as f:
        f.write(raw)
    im = Image.open(tmp_path).convert("RGB")
    im.thumbnail((240, 240), Image.Resampling.LANCZOS)
    im.save(out_path, "JPEG", quality=92, optimize=True)
    os.remove(tmp_path)
    print(f"Saved {out_path} ({im.size[0]}x{im.size[1]})")


def main():
    if len(sys.argv) < 4:
        print(f"Usage: {sys.argv[0]} <nes|snes|gbc|gba|ps1> <libretro-title> <output.jpg>")
        sys.exit(1)
    fetch_cover(sys.argv[1], sys.argv[2], sys.argv[3])


if __name__ == "__main__":
    main()
