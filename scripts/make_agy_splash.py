#!/usr/bin/env python3
import sys
from PIL import Image

LOGO_PATH = sys.argv[1]
OUT_PNG = sys.argv[2]

W, H = 640, 480
canvas = Image.new("RGBA", (W, H), (13, 15, 21, 255))
logo = Image.open(LOGO_PATH).convert("RGBA").resize((176, 176), Image.Resampling.LANCZOS)
canvas.paste(logo, ((W - 176) // 2, (H - 176) // 2), logo)

canvas.convert("RGB").save(OUT_PNG)
print(f"Created {OUT_PNG}")
