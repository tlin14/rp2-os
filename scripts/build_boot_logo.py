#!/usr/bin/env python3
import struct
import sys
import zlib
from PIL import Image

FB_W = 640
FB_H = 800
LCD_H = 480
Y_OFF = (FB_H - LCD_H) // 2
MTK_HDR_SIZE = 512
LOGO_PART_MAX = 8 * 1024 * 1024


def render_canvas(image_paths):
    canvas = Image.new("RGBA", (FB_W, FB_H), (12, 16, 20, 255))
    if len(image_paths) == 1:
        img = Image.open(image_paths[0]).convert("RGBA")
        img.thumbnail((FB_W, LCD_H), Image.Resampling.LANCZOS)
        x = (FB_W - img.width) // 2
        y = Y_OFF + (LCD_H - img.height) // 2
        canvas.paste(img, (x, y), img)
    else:
        slot_w = FB_W // 2
        for i, path in enumerate(image_paths[:2]):
            img = Image.open(path).convert("RGBA")
            img.thumbnail((slot_w, LCD_H), Image.Resampling.LANCZOS)
            x = i * slot_w + (slot_w - img.width) // 2
            y = Y_OFF + (LCD_H - img.height) // 2
            canvas.paste(img, (x, y), img)
    r, g, b, a = canvas.split()
    return Image.merge("RGBA", (b, g, r, a)).tobytes()


def repack_logo(base_path, out_path, image_paths):
    data = open(base_path, "rb").read()
    if data[:4] != b"\x88\x16\x88\x58":
        raise ValueError("Invalid MTK logo header")

    orig_size = struct.unpack_from("<I", data, 4)[0]
    payload = data[MTK_HDR_SIZE:MTK_HDR_SIZE + orig_size]
    count, total = struct.unpack_from("<2I", payload, 0)
    offsets = list(struct.unpack_from(f"<{count}I", payload, 8))

    chunks = []
    for i in range(count):
        end = offsets[i + 1] if i + 1 < count else total
        chunks.append(payload[offsets[i]:end])

    custom_raw = render_canvas(image_paths)
    custom_zlib = zlib.compress(custom_raw, level=9)
    chunks[0] = custom_zlib
    if count > 1:
        chunks[-1] = custom_zlib

    header_len = 8 + count * 4
    new_offsets = []
    cur = header_len
    for ch in chunks:
        new_offsets.append(cur)
        cur += len(ch)

    new_payload = struct.pack(f"<2I{count}I", count, cur, *new_offsets) + b"".join(chunks)
    if MTK_HDR_SIZE + len(new_payload) > LOGO_PART_MAX:
        raise ValueError("Repacked logo exceeds 8 MB partition size")

    hdr = bytearray(data[:MTK_HDR_SIZE])
    struct.pack_into("<I", hdr, 4, len(new_payload))
    out_bytes = bytes(hdr) + new_payload
    open(out_path, "wb").write(out_bytes)
    print(f"Built {out_path} ({len(out_bytes)} bytes, {count} slots)")


if __name__ == "__main__":
    if len(sys.argv) < 4:
        print(f"Usage: {sys.argv[0]} <base_logo.img> <out_logo.img> <img1> [img2]")
        sys.exit(1)
    repack_logo(sys.argv[1], sys.argv[2], sys.argv[3:])
