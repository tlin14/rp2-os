import struct
import sys
from PIL import Image


def load_raw(path):
    with open(path, "rb") as f:
        w, h = struct.unpack("<II", f.read(8))
        data = f.read(w * h * 4)
    return Image.frombytes("RGBA", (w, h), data)


def emit_array(f, name, img):
    raw = img.tobytes()
    f.write(f"static const uint8_t {name}[{len(raw)}] = {{\n")
    for i in range(0, len(raw), 16):
        chunk = ",".join(str(b) for b in raw[i : i + 16])
        f.write(f"    {chunk},\n")
    f.write("};\n\n")


def main():
    if len(sys.argv) < 5:
        sys.exit(1)
    prefix = sys.argv[1]
    img1 = load_raw(sys.argv[2]).resize((146, 120), Image.Resampling.LANCZOS)
    img2 = load_raw(sys.argv[3]).resize((146, 120), Image.Resampling.LANCZOS)
    img1.save(sys.argv[2] + ".png")
    img2.save(sys.argv[3] + ".png")
    guard = f"{prefix}_SCREENS_H"
    with open(sys.argv[4], "w") as f:
        f.write(f"#ifndef {guard}\n#define {guard}\n\n")
        f.write("#include <stdint.h>\n\n")
        f.write(f"#define {prefix}_SHOT_W 146\n")
        f.write(f"#define {prefix}_SHOT_H 120\n\n")
        emit_array(f, f"{prefix}_SHOT_1_RGBA", img1)
        emit_array(f, f"{prefix}_SHOT_2_RGBA", img2)
        f.write("#endif\n")


if __name__ == "__main__":
    main()
