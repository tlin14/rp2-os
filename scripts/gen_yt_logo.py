#!/usr/bin/env python3
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "ui" / "yt_logo.h"


def make_yt_rgba(w: int, h: int) -> bytes:
    scale = 4
    sw, sh = w * scale, h * scale
    img = Image.new("RGBA", (sw, sh), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)

    rad = int(sh * 0.24)
    draw.rounded_rectangle([0, 0, sw - 1, sh - 1], radius=rad, fill=(255, 0, 0, 255))

    cx = sw * 0.52
    cy = sh * 0.50
    tw = sw * 0.26
    th = sh * 0.42
    tri = [
        (cx - tw * 0.48, cy - th * 0.5),
        (cx - tw * 0.48, cy + th * 0.5),
        (cx + tw * 0.58, cy),
    ]
    draw.polygon(tri, fill=(255, 255, 255, 255))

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
    sm = make_yt_rgba(28, 20)
    lg = make_yt_rgba(64, 46)
    content = "\n".join([
        "#ifndef YT_LOGO_H",
        "#define YT_LOGO_H",
        "#include <stdint.h>",
        "",
        fmt_array("YT_LOGO_28", 28, 20, sm),
        "",
        fmt_array("YT_LOGO_64", 64, 46, lg),
        "",
        "#endif",
        "",
    ])
    OUT.write_text(content)
    print(f"Wrote {OUT} ({len(content)} bytes)")


if __name__ == "__main__":
    main()
