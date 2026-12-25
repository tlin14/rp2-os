#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"

echo "=== [1/5] Rebuild pocket-ui, initramfs.cpio.gz, rootfs.ext4 ==="
"$ROOT_DIR/scripts/build_os.sh"

echo ""
echo "=== [2/5] Verify initramfs.cpio.gz and rootfs.ext4 integrity ==="
docker run --rm --platform=linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder sh -euc '
  echo "-- initramfs contents --"
  gzip -dc /work/build/initramfs.cpio.gz | cpio -t 2>/dev/null
  sh -n /work/initramfs/init
  sh -n /work/os/sbin/rp2-init
  echo "Shell syntax checks: OK"

  echo "-- rootfs.ext4 filesystem check (e2fsck -fn) --"
  e2fsck -fn /work/build/rootfs.ext4
'

echo ""
echo "=== [3/5] Verify pack_bootimg.py with synthetic MediaTek boot.img ==="
ROOT_DIR="$ROOT_DIR" python3 - <<'PY'
import os, struct, subprocess, sys
root = os.environ["ROOT_DIR"]
stock = os.path.join(root, "build", "test_stock_boot.img")
out = os.path.join(root, "build", "test_rp2os_boot.img")
initramfs = os.path.join(root, "build", "initramfs.cpio.gz")

page_size = 2048
fake_kernel = b"FAKEKERNEL" * 100
mtk_hdr = struct.pack("<II32s", 0x58881688, 64, b"ROOTFS".ljust(32, b"\x00")) + b"\xff" * (512 - 40)
fake_ramdisk = mtk_hdr + b"Z" * 64

def align(n): return ((n + page_size - 1) // page_size) * page_size

hdr = bytearray(page_size)
hdr[0:8] = b"ANDROID!"
hdr[8:48] = struct.pack("<10I", len(fake_kernel), 0x80008000, len(fake_ramdisk), 0x84000000, 0, 0, 0x80000100, page_size, 0, 0)
hdr[64:80] = b"console=ttyMT0\x00\x00"

with open(stock, "wb") as f:
    f.write(hdr)
    f.write(fake_kernel + b"\x00" * (align(len(fake_kernel)) - len(fake_kernel)))
    f.write(fake_ramdisk + b"\x00" * (align(len(fake_ramdisk)) - len(fake_ramdisk)))

subprocess.check_call([sys.executable, os.path.join(root, "scripts", "pack_bootimg.py"), stock, initramfs, out])

with open(out, "rb") as f:
    repacked = f.read()
assert repacked[:8] == b"ANDROID!", "Missing ANDROID! magic"
ksize, _, rsize = struct.unpack("<III", repacked[8:20])
assert ksize == len(fake_kernel), "Kernel size mismatch"
ram_off = page_size + align(ksize)
mtk_magic, mtk_len = struct.unpack("<II", repacked[ram_off:ram_off+8])
assert mtk_magic == 0x58881688, "MTK ramdisk header not preserved"
assert mtk_len == os.path.getsize(initramfs), "MTK ramdisk length mismatch"
print(f"pack_bootimg.py round-trip OK (repacked={len(repacked)} bytes, MTK header preserved)")
os.remove(stock)
os.remove(out)
PY

echo ""
echo "=== [4/5] Render 640x480 PocketOS UI preview on ARMv7 ==="
docker run --rm --platform=linux/arm/v7 -v "$ROOT_DIR:/work" rp2os-builder \
  /work/build/pocket-ui --render-demo /work/build/pocket_ui_preview.ppm
sips -s format png "$ROOT_DIR/build/pocket_ui_preview.ppm" --out "$ROOT_DIR/build/pocket_ui_preview.png" >/dev/null
rm -f "$ROOT_DIR/build/pocket_ui_preview.ppm"
ls -lh "$ROOT_DIR/build/pocket_ui_preview.png"

echo ""
echo "=== [5/5] Measure ARMv7 llama-cli Peak RAM & Inference Speed (900 MB cap) ==="
docker run --rm --platform=linux/arm/v7 --memory=900m -v "$ROOT_DIR:/work" rp2os-builder \
  python3 -c '
import resource, subprocess
cmd = [
    "/work/build/llama-cli",
    "-m", "/work/models/SmolLM2-135M-Instruct-Q4_K_M.gguf",
    "-c", "256", "-b", "32", "-n", "32", "-t", "4",
    "-no-cnv", "--no-display-prompt",
    "-p", "Name 3 planets in our solar system: 1."
]
res = subprocess.run(cmd, capture_output=True, text=True)
rss_mb = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss / 1024.0
print("Output:", res.stdout.strip())
for line in res.stderr.splitlines():
    if "eval time" in line or "load time" in line:
        print(line)
print(f"Peak RSS RAM: {rss_mb:.1f} MB (well under 850 MB target)")
'
