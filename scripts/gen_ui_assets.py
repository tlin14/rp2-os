#!/usr/bin/env python3
import math
import os
import sys
from PIL import Image, ImageDraw, ImageFont

def find_font(candidates):
    for p in candidates:
        ep = os.path.expanduser(p)
        if os.path.exists(ep):
            return ep
    raise FileNotFoundError(f"Font not found in: {candidates}")

FONT_MED = find_font([
    os.environ.get("POCKETOS_FONT_MED", ""),
    "~/Library/Fonts/JetBrainsMono-Medium.ttf",
    "/Library/Fonts/JetBrainsMono-Medium.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
    "/System/Library/Fonts/Menlo.ttc",
])
FONT_BOLD = find_font([
    os.environ.get("POCKETOS_FONT_BOLD", ""),
    "~/Library/Fonts/JetBrainsMono-SemiBold.ttf",
    "/Library/Fonts/JetBrainsMono-SemiBold.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf",
    "/System/Library/Fonts/Menlo.ttc",
])
LOGO_PATH = sys.argv[1]
OUT_LOGO_H = sys.argv[2]
OUT_FONT_H = sys.argv[3]
OUT_ICONS_H = sys.argv[4]


def emit_logo(img_path, out_h):
    src = Image.open(img_path).convert("RGBA")
    lines = ["#ifndef AGY_LOGO_H", "#define AGY_LOGO_H", "#include <stdint.h>"]
    for sz in (24, 44):
        im = src.resize((sz, sz), Image.Resampling.LANCZOS)
        raw = im.tobytes()
        lines.append(f"static const int AGY_LOGO_{sz}_W = {sz};")
        lines.append(f"static const int AGY_LOGO_{sz}_H = {sz};")
        lines.append(f"static const uint8_t AGY_LOGO_{sz}_RGBA[{len(raw)}] = {{")
        for i in range(0, len(raw), 16):
            chunk = ",".join(str(b) for b in raw[i:i + 16])
            lines.append(f"  {chunk},")
        lines.append("};")
    lines.append("#endif")
    open(out_h, "w").write("\n".join(lines) + "\n")


def bake_font_size(font_path, px, prefix):
    font = ImageFont.truetype(font_path, px)
    ascent, descent = font.getmetrics()
    line_h = ascent + descent + 3
    glyphs = []
    bitmap = bytearray()
    for code in range(32, 127):
        ch = chr(code)
        adv = int(round(font.getlength(ch)))
        bbox = font.getbbox(ch)
        if not bbox or bbox[2] <= bbox[0] or bbox[3] <= bbox[1]:
            glyphs.append((0, 0, 0, 0, adv, 0))
            continue
        x0, y0, x1, y1 = bbox
        gw, gh = x1 - x0, y1 - y0
        im = Image.new("L", (gw, gh), 0)
        draw = ImageDraw.Draw(im)
        draw.text((-x0, -y0), ch, fill=255, font=font)
        off = len(bitmap)
        raw = bytes(int(round(pow(b / 255.0, 0.75) * 255.0)) if b > 0 else 0 for b in im.tobytes())
        bitmap.extend(raw)
        glyphs.append((gw, gh, x0, y0, adv, off))

    lines = [
        f"static const int {prefix}_LINE_H = {line_h};",
        f"static const HdGlyph {prefix}_GLYPHS[95] = {{",
    ]
    for g in glyphs:
        lines.append(f"  {{{g[0]}, {g[1]}, {g[2]}, {g[3]}, {g[4]}, {g[5]}}},")
    lines.append("};")
    lines.append(f"static const uint8_t {prefix}_BITMAP[{len(bitmap)}] = {{")
    for i in range(0, len(bitmap), 24):
        chunk = ",".join(str(b) for b in bitmap[i:i + 24])
        lines.append(f"  {chunk},")
    lines.append("};")
    lines.append(f"static const HdFont {prefix} = {{ {prefix}_LINE_H, {prefix}_GLYPHS, {prefix}_BITMAP }};")
    return lines


def emit_fonts(out_h):
    lines = [
        "#ifndef HD_FONT_H",
        "#define HD_FONT_H",
        "#include <stdint.h>",
        "typedef struct { uint8_t w, h; int8_t xoff, yoff; uint8_t adv; uint32_t off; } HdGlyph;",
        "typedef struct { int line_h; const HdGlyph *glyphs; const uint8_t *bitmap; } HdFont;",
    ]
    for path, px, name in ((FONT_MED, 10, "FONT_XS"), (FONT_MED, 12, "FONT_SM"), (FONT_MED, 15, "FONT_MD"), (FONT_BOLD, 20, "FONT_LG")):
        lines.extend(bake_font_size(path, px, name))
    lines.append("#endif")
    open(out_h, "w").write("\n".join(lines) + "\n")


def render_icon(draw_fn, out_sz=22):
    ss = 4
    s = out_sz * ss
    im = Image.new("L", (s, s), 0)
    d = ImageDraw.Draw(im)
    draw_fn(d, s)
    return im.resize((out_sz, out_sz), Image.Resampling.LANCZOS).tobytes()


def icon_home(d, s):
    w = 7
    d.line([(12, 42), (44, 14), (76, 42)], fill=255, width=w, joint="curve")
    d.line([(20, 36), (20, 74), (68, 74), (68, 36)], fill=255, width=w, joint="curve")
    d.rounded_rectangle([36, 50, 52, 74], radius=3, outline=255, width=6)


def icon_model(d, s):
    w = 6
    pts_top = [(44, 12), (74, 28), (44, 44), (14, 28)]
    d.polygon(pts_top, outline=255, width=w)
    d.line([(14, 28), (14, 60), (44, 76), (74, 60), (74, 28)], fill=255, width=w, joint="curve")
    d.line([(44, 44), (44, 76)], fill=255, width=w)


def icon_files(d, s):
    w = 6
    d.rounded_rectangle([12, 22, 76, 72], radius=8, outline=255, width=w)
    d.polygon([(12, 24), (12, 16), (38, 16), (46, 24)], fill=255)
    d.line([(14, 34), (74, 34)], fill=255, width=5)


def icon_apps(d, s):
    w = 6
    d.rounded_rectangle([14, 14, 40, 40], radius=7, outline=255, width=w)
    d.rounded_rectangle([48, 14, 74, 40], radius=7, outline=255, width=w)
    d.rounded_rectangle([14, 48, 40, 74], radius=7, outline=255, width=w)
    d.rounded_rectangle([48, 48, 74, 74], radius=7, outline=255, width=w)


def icon_sys(d, s):
    cx, cy = s // 2, s // 2
    for i in range(8):
        ang = i * math.pi / 4.0
        x0 = cx + int(math.cos(ang) * 20)
        y0 = cy + int(math.sin(ang) * 20)
        x1 = cx + int(math.cos(ang) * 32)
        y1 = cy + int(math.sin(ang) * 32)
        d.line([(x0, y0), (x1, y1)], fill=255, width=9)
    d.ellipse([cx - 23, cy - 23, cx + 23, cy + 23], outline=255, width=9)
    d.ellipse([cx - 10, cy - 10, cx + 10, cy + 10], fill=0)


def icon_life(d, s):
    cells = [(1,0), (2,1), (0,2), (1,2), (2,2)]
    for cx, cy in cells:
        x0 = 14 + cx * 22
        y0 = 14 + cy * 22
        d.rounded_rectangle([x0, y0, x0 + 16, y0 + 16], radius=4, fill=255)


def icon_gamepad(d, s):
    d.rounded_rectangle([10, 24, 78, 66], radius=18, outline=255, width=6)
    d.line([(28, 38), (28, 52)], fill=255, width=5)
    d.line([(21, 45), (35, 45)], fill=255, width=5)
    d.ellipse([54, 35, 62, 43], fill=255)
    d.ellipse([62, 45, 70, 53], fill=255)


def icon_theme(d, s):
    d.ellipse([16, 16, 72, 72], outline=255, width=6)
    d.pieslice([16, 16, 72, 72], 270, 90, fill=255)


def icon_reboot(d, s):
    d.arc([16, 16, 72, 72], 45, 325, fill=255, width=7)
    d.polygon([(64, 14), (74, 30), (54, 28)], fill=255)


def icon_power(d, s):
    d.arc([16, 18, 72, 74], 305, 235, fill=255, width=7)
    d.line([(44, 10), (44, 42)], fill=255, width=7)


def icon_wifi(d, s):
    d.arc([10, 20, 78, 88], 225, 315, fill=255, width=6)
    d.arc([22, 34, 66, 78], 225, 315, fill=255, width=6)
    d.arc([34, 48, 54, 68], 225, 315, fill=255, width=6)
    d.ellipse([39, 64, 49, 74], fill=255)


def icon_youtube(d, s):
    d.rounded_rectangle([10, 20, 78, 68], radius=14, outline=255, width=6)
    d.polygon([(36, 33), (36, 55), (57, 44)], fill=255)


def emit_icons(out_h):
    icons = [
        ("ICON_HOME", icon_home),
        ("ICON_MODEL", icon_model),
        ("ICON_FILES", icon_files),
        ("ICON_APPS", icon_apps),
        ("ICON_SYS", icon_sys),
        ("ICON_LIFE", icon_life),
        ("ICON_GAMEPAD", icon_gamepad),
        ("ICON_THEME", icon_theme),
        ("ICON_REBOOT", icon_reboot),
        ("ICON_POWER", icon_power),
        ("ICON_WIFI", icon_wifi),
        ("ICON_YOUTUBE", icon_youtube),
    ]
    lines = ["#ifndef HD_ICONS_H", "#define HD_ICONS_H", "#include <stdint.h>", "#define HD_ICON_SZ 22"]
    for name, fn in icons:
        raw = render_icon(fn, 22)
        lines.append(f"static const uint8_t {name}[{len(raw)}] = {{")
        for i in range(0, len(raw), 22):
            chunk = ",".join(str(b) for b in raw[i:i + 22])
            lines.append(f"  {chunk},")
        lines.append("};")
    lines.append("static const uint8_t *HD_RAIL_ICONS[5] = { ICON_HOME, ICON_MODEL, ICON_FILES, ICON_APPS, ICON_SYS };")
    lines.append("static const uint8_t *HD_APP_ICONS[3] = { ICON_LIFE, ICON_GAMEPAD, ICON_YOUTUBE };")
    lines.append("static const uint8_t *HD_SYS_ICONS[4] = { ICON_WIFI, ICON_THEME, ICON_REBOOT, ICON_POWER };")
    lines.append("#endif")
    open(out_h, "w").write("\n".join(lines) + "\n")


emit_logo(LOGO_PATH, OUT_LOGO_H)
emit_fonts(OUT_FONT_H)
emit_icons(OUT_ICONS_H)
print("Generated", OUT_LOGO_H, OUT_FONT_H, OUT_ICONS_H)
