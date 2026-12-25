import math
from PIL import Image, ImageDraw

SZ = 28
SS = 4
W = SZ * SS


def new_canvas():
    return Image.new("L", (W, W), 0)


def finish(img):
    return img.resize((SZ, SZ), Image.Resampling.LANCZOS)


def draw_chatgpt():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    cx, cy = W / 2.0, W / 2.0
    r_outer = W * 0.25
    ring_r = W * 0.205
    lw = int(W * 0.068)
    for k in range(6):
        ang = math.radians(k * 60 - 30)
        px = cx + math.cos(ang) * ring_r
        py = cy + math.sin(ang) * ring_r
        box = [px - r_outer, py - r_outer, px + r_outer, py + r_outer]
        d.ellipse(box, outline=255, width=lw)
    inner = W * 0.135
    d.ellipse([cx - inner, cy - inner, cx + inner, cy + inner], fill=0)
    d.ellipse([cx - inner, cy - inner, cx + inner, cy + inner], outline=255, width=max(4, lw - 2))
    return finish(img)


def draw_video():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    lw = 8
    d.rounded_rectangle([10, 18, W - 10, W - 18], radius=14, outline=255, width=lw)
    d.polygon([(46, 36), (46, W - 36), (78, W // 2)], fill=255)
    return finish(img)


def draw_music():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    d.polygon([(38, 22), (W - 18, 12), (W - 18, 28), (38, 38)], fill=255)
    d.rectangle([38, 24, 48, 84], fill=255)
    d.rectangle([W - 28, 14, W - 18, 74], fill=255)
    d.ellipse([18, 72, 48, 96], fill=255)
    d.ellipse([W - 48, 62, W - 18, 86], fill=255)
    return finish(img)


def draw_email():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    lw = 8
    d.rounded_rectangle([10, 22, W - 10, W - 22], radius=10, outline=255, width=lw)
    d.line([(14, 28), (W // 2, W // 2 + 4), (W - 14, 28)], fill=255, width=lw, joint="curve")
    return finish(img)


def draw_bible():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    lw = 8
    d.rounded_rectangle([20, 10, W - 20, W - 10], radius=10, outline=255, width=lw)
    d.line([(32, 14), (32, W - 14)], fill=255, width=6)
    d.line([(W // 2 + 6, 30), (W // 2 + 6, 74)], fill=255, width=8)
    d.line([(W // 2 - 12, 46), (W // 2 + 24, 46)], fill=255, width=8)
    return finish(img)


def draw_weather():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    cx, cy = W // 2, W // 2
    r = 20
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=255, width=8)
    for k in range(8):
        a = math.radians(k * 45)
        x1 = cx + math.cos(a) * 30
        y1 = cy + math.sin(a) * 30
        x2 = cx + math.cos(a) * 44
        y2 = cy + math.sin(a) * 44
        d.line([(x1, y1), (x2, y2)], fill=255, width=8)
    return finish(img)


def draw_clock():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    cx, cy = W // 2, W // 2
    r = 42
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=255, width=8)
    d.line([(cx, cy - 26), (cx, cy), (cx + 20, cy + 12)], fill=255, width=8)
    return finish(img)


def draw_metronome():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    lw = 8
    d.polygon([(22, W - 14), (W - 22, W - 14), (W - 36, 16), (36, 16)], outline=255, width=lw)
    d.line([(W // 2, W - 24), (W // 2 + 24, 28)], fill=255, width=8)
    d.ellipse([W // 2 + 15, 20, W // 2 + 31, 36], fill=255)
    return finish(img)


def draw_photos():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    lw = 8
    d.rounded_rectangle([12, 16, W - 12, W - 16], radius=12, outline=255, width=lw)
    d.ellipse([28, 32, 46, 50], fill=255)
    d.polygon([(18, W - 22), (48, 58), (68, 76), (82, 62), (W - 18, W - 22)], fill=255)
    return finish(img)


def draw_artwall():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    lw = 8
    d.rectangle([12, 12, W - 12, W - 12], outline=255, width=lw)
    d.rectangle([28, 28, W - 28, W - 28], outline=255, width=6)
    d.line([(32, 72), (50, 50), (66, 66), (82, 42)], fill=255, width=7)
    return finish(img)


def draw_terminal():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    lw = 8
    d.rounded_rectangle([10, 14, W - 10, W - 14], radius=12, outline=255, width=lw)
    d.line([(28, 38), (50, 56), (28, 74)], fill=255, width=9, joint="curve")
    d.line([(58, 74), (84, 74)], fill=255, width=9)
    return finish(img)


def draw_radio():
    img = new_canvas()
    d = ImageDraw.Draw(img)
    lw = 8
    d.line([(24, 34), (84, 12)], fill=255, width=7)
    d.ellipse([80, 6, 94, 20], fill=255)
    d.rounded_rectangle([10, 34, W - 10, W - 12], radius=14, outline=255, width=lw)
    d.ellipse([24, 52, 58, 86], outline=255, width=7)
    d.ellipse([36, 64, 46, 74], fill=255)
    d.rounded_rectangle([66, 50, W - 22, 68], radius=4, fill=255)
    d.line([(68, 80), (W - 22, 80)], fill=255, width=6)
    return finish(img)


def emit_mask(f, name, img):
    data = list(img.getdata())
    f.write(f"static const uint8_t {name}[{len(data)}] = {{\n")
    for i in range(0, len(data), 16):
        chunk = ",".join(str(v) for v in data[i : i + 16])
        f.write(f"  {chunk},\n")
    f.write("};\n\n")


def main():
    icons = [
        ("ICON_METRO_CHATGPT", draw_chatgpt()),
        ("ICON_METRO_VIDEO", draw_video()),
        ("ICON_METRO_MUSIC", draw_music()),
        ("ICON_METRO_EMAIL", draw_email()),
        ("ICON_METRO_BIBLE", draw_bible()),
        ("ICON_METRO_WEATHER", draw_weather()),
        ("ICON_METRO_CLOCK", draw_clock()),
        ("ICON_METRO_METRONOME", draw_metronome()),
        ("ICON_METRO_PHOTOS", draw_photos()),
        ("ICON_METRO_ARTWALL", draw_artwall()),
        ("ICON_METRO_TERMINAL", draw_terminal()),
        ("ICON_METRO_RADIO", draw_radio()),
    ]
    with open("ui/app_icons.h", "w") as f:
        f.write("#ifndef APP_ICONS_H\n#define APP_ICONS_H\n#include <stdint.h>\n\n")
        f.write(f"#define APP_ICON_SZ {SZ}\n\n")
        for name, img in icons:
            emit_mask(f, name, img)
        f.write("#endif\n")


if __name__ == "__main__":
    main()
