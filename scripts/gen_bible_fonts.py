#!/usr/bin/env python3
import os
import sys
from PIL import ImageFont

ROOT_DIR = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT_PATH = os.path.join(ROOT_DIR, "ui", "bible_serif_font.h")
TTC_PATH = "/System/Library/Fonts/Supplemental/Charter.ttc"

FONT_SPECS = [
    ("BIBLE_FONT_14", 0, 19, 27, 32, 126),
    ("BIBLE_FONT_16", 0, 22, 30, 32, 126),
    ("BIBLE_FONT_19", 0, 25, 34, 32, 126),
    ("BIBLE_FONT_ITAL", 1, 17, 23, 32, 126),
    ("BIBLE_FONT_META", 0, 14, 19, 32, 126),
    ("BIBLE_FONT_TITLE", 3, 28, 34, 32, 126),
    ("BIBLE_FONT_DROP", 3, 52, 54, 65, 90),
    ("BIBLE_FONT_VNUM", 3, 13, 16, 48, 57),
]


def bake_font(name, face_idx, px_size, line_h, ch_first, ch_last):
    font = ImageFont.truetype(TTC_PATH, px_size, index=face_idx)
    ascent, _ = font.getmetrics()
    base_y = ascent + 1
    glyphs = []
    bitmap = bytearray()
    for code in range(ch_first, ch_last + 1):
        ch = chr(code)
        adv = max(1, int(round(font.getlength(ch))))
        mask, (ox, oy) = font.getmask2(ch, mode="L", anchor="ls")
        w, h = mask.size
        off = len(bitmap)
        if w > 0 and h > 0:
            raw = bytes(mask)
            bitmap.extend(raw)
        xoff = max(-127, min(127, int(ox)))
        yoff = max(-127, min(127, int(base_y + oy)))
        glyphs.append((w, h, xoff, yoff, adv, off))
    return glyphs, bytes(bitmap), line_h, ch_first, ch_last


def main():
    lines = [
        "#ifndef BIBLE_SERIF_FONT_H",
        "#define BIBLE_SERIF_FONT_H",
        "#include <stdint.h>",
        "",
        "typedef struct {",
        "    uint8_t w, h;",
        "    int8_t xoff, yoff;",
        "    uint8_t adv;",
        "    uint32_t off;",
        "} BibleGlyph;",
        "",
        "typedef struct {",
        "    int line_h;",
        "    int first_ch;",
        "    int last_ch;",
        "    const BibleGlyph *glyphs;",
        "    const uint8_t *bitmap;",
        "} BibleFont;",
        "",
    ]

    total_bytes = 0
    for name, fidx, px, lh, c0, c1 in FONT_SPECS:
        glyphs, bm, line_h, first_ch, last_ch = bake_font(name, fidx, px, lh, c0, c1)
        total_bytes += len(bm)
        lines.append(f"static const BibleGlyph {name}_GLYPHS[{len(glyphs)}] = {{")
        for g in glyphs:
            lines.append(f"    {{{g[0]}, {g[1]}, {g[2]}, {g[3]}, {g[4]}, {g[5]}}},")
        lines.append("};")
        lines.append(f"static const uint8_t {name}_BITMAP[{max(1, len(bm))}] = {{")
        if not bm:
            lines.append("    0")
        else:
            for i in range(0, len(bm), 24):
                row = ",".join(str(b) for b in bm[i:i + 24])
                lines.append(f"    {row},")
        lines.append("};")
        lines.append(
            f"static const BibleFont {name} = {{ {line_h}, {first_ch}, {last_ch}, {name}_GLYPHS, {name}_BITMAP }};"
        )
        lines.append("")

    lines.append("#endif")
    lines.append("")
    with open(OUT_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    print(f"Generated {OUT_PATH} ({total_bytes / 1024.0:.1f} KB bitmap data across {len(FONT_SPECS)} serif fonts)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
