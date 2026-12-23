#!/usr/bin/env python3
import sys
from PIL import Image, ImageDraw, ImageFont

LOGO_PATH = sys.argv[1]
OUT_PNG = sys.argv[2]
FONT_PATH = "/Users/tiwen/Library/Fonts/JetBrainsMono-SemiBold.ttf"

W, H = 640, 480
canvas = Image.new("RGBA", (W, H), (13, 15, 21, 255))
logo = Image.open(LOGO_PATH).convert("RGBA").resize((156, 156), Image.Resampling.LANCZOS)
canvas.paste(logo, ((W - 156) // 2, 118), logo)

draw = ImageDraw.Draw(canvas)
font = ImageFont.truetype(FONT_PATH, 30)
text = "Antigravity"
tw = int(round(font.getlength(text)))
draw.text(((W - tw) // 2, 294), text, fill=(235, 240, 250, 255), font=font)

canvas.convert("RGB").save(OUT_PNG)
print(f"Created {OUT_PNG}")
