#!/usr/bin/env python3
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "ui" / "google_logo.h"

BLUE = (66, 133, 244, 255)
RED = (234, 67, 53, 255)
YELLOW = (251, 188, 5, 255)
GREEN = (52, 168, 83, 255)
WHITE = (255, 255, 255, 255)


def load_font(size: int) -> ImageFont.FreeTypeFont:
    candidates = [
        "/System/Library/Fonts/Supplemental/Arial Bold.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
        "/Library/Fonts/Arial Bold.ttf",
    ]
    for path in candidates:
        if Path(path).exists():
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def make_g_icon(size: int, bg_radius_ratio: float) -> bytes:
    scale = 4
    s = size * scale
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    rad = int(s * bg_radius_ratio)
    draw.rounded_rectangle([0, 0, s - 1, s - 1], radius=rad, fill=WHITE)

    pad = int(s * 0.17)
    box = [pad, pad, s - 1 - pad, s - 1 - pad]
    stroke = max(4, int(s * 0.145))

    draw.arc(box, start=312, end=360, fill=BLUE, width=stroke)
    draw.arc(box, start=0, end=45, fill=BLUE, width=stroke)
    draw.arc(box, start=45, end=142, fill=GREEN, width=stroke)
    draw.arc(box, start=142, end=218, fill=YELLOW, width=stroke)
    draw.arc(box, start=218, end=316, fill=RED, width=stroke)

    cx = s // 2
    cy = s // 2
    bar_h = stroke
    draw.rectangle([cx - stroke // 6, cy - bar_h // 2, s - pad - 1, cy + bar_h // 2], fill=BLUE)
    draw.pieslice(box, start=316, end=354, fill=WHITE)

    inner = pad + stroke
    draw.ellipse([inner, inner, s - 1 - inner, s - 1 - inner], fill=WHITE)
    draw.rectangle([cx - stroke // 8, cy - bar_h // 2, s - pad - 1, cy + bar_h // 2], fill=BLUE)

    img = img.resize((size, size), Image.Resampling.LANCZOS)
    return img.tobytes()


def make_wordmark(w: int, h: int) -> bytes:
    scale = 4
    sw, sh = w * scale, h * scale
    img = Image.new("RGBA", (sw, sh), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    font = load_font(int(sh * 0.72))

    letters = [
        ("G", BLUE),
        ("o", RED),
        ("o", YELLOW),
        ("g", BLUE),
        ("l", GREEN),
        ("e", RED),
    ]
    widths = [draw.textbbox((0, 0), ch, font=font)[2] for ch, _ in letters]
    total_w = sum(widths) + (len(letters) - 1) * (scale * 1)
    x = (sw - total_w) // 2
    y = int(sh * 0.08)
    for (ch, color), cw in zip(letters, widths):
        draw.text((x, y), ch, font=font, fill=color)
        x += cw + scale * 1

    img = img.resize((w, h), Image.Resampling.LANCZOS)
    return img.tobytes()


def fmt_array(name: str, w: int, h: int, data: bytes) -> str:
    lines = [
        f"#define {name}_W {w}",
        f"#define {name}_H {h}",
        f"static const uint8_t {name}_RGBA[{len(data)}] = {{",
    ]
    for i in range(0, len(data), 16):
        chunk = ", ".join(str(b) for b in data[i : i + 16])
        lines.append(f"    {chunk},")
    lines.append("};")
    return "\n".join(lines)


def main() -> None:
    g28 = make_g_icon(28, 0.25)
    g58 = make_g_icon(58, 0.24)
    wm = make_wordmark(164, 48)
    content = "\n".join([
        "#ifndef GOOGLE_LOGO_H",
        "#define GOOGLE_LOGO_H",
        "#include <stdint.h>",
        "",
        fmt_array("GOOGLE_LOGO_28", 28, 28, g28),
        "",
        fmt_array("GOOGLE_LOGO_58", 58, 58, g58),
        "",
        fmt_array("GOOGLE_WORDMARK", 164, 48, wm),
        "",
        "#endif",
        "",
    ])
    OUT.write_text(content)
    print(f"Wrote {OUT} ({len(content)} bytes)")


if __name__ == "__main__":
    main()
