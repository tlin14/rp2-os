#!/usr/bin/env python3
"""
Unpack a stock Retroid Pocket 2 (MediaTek MT6580) Android boot.img,
replace its ramdisk with our custom Linux initramfs.cpio.gz,
and repack a bootable image.

Automatically detects and preserves the legacy 512-byte MediaTek header
(magic 0x58881688) if the stock ramdisk uses one.
"""

import hashlib
import os
import struct
import sys

ANDROID_MAGIC = b"ANDROID!"
MTK_MAGIC = 0x58881688


def align(val: int, page_size: int) -> int:
    return ((val + page_size - 1) // page_size) * page_size


def make_mtk_header(data_len: int, name: bytes) -> bytes:
    # 512-byte MediaTek header: magic (4), size (4), name (32), padded with 0xFF
    hdr = struct.pack("<II32s", MTK_MAGIC, data_len, name[:32].ljust(32, b"\x00"))
    return hdr + (b"\xff" * (512 - len(hdr)))


def repack_bootimg(stock_path: str, new_ramdisk_path: str, out_path: str) -> None:
    with open(stock_path, "rb") as f:
        raw = f.read()

    if raw[:8] != ANDROID_MAGIC:
        raise ValueError(f"{stock_path} does not start with ANDROID! magic")

    (
        kernel_size,
        kernel_addr,
        ramdisk_size,
        ramdisk_addr,
        second_size,
        second_addr,
        tags_addr,
        page_size,
        header_version,
        os_version,
    ) = struct.unpack("<10I", raw[8:48])

    name = raw[48:64]
    cmdline = raw[64:576]
    extra_cmdline = raw[608:1632]

    print(f"Stock boot.img info:")
    print(f"  page_size    = {page_size}")
    print(f"  kernel_size  = {kernel_size} @ 0x{kernel_addr:08x}")
    print(f"  ramdisk_size = {ramdisk_size} @ 0x{ramdisk_addr:08x}")
    print(f"  second_size  = {second_size}")
    print(f"  header_ver   = {header_version}")
    print(f"  cmdline      = {cmdline.split(b'\\x00', 1)[0].decode('ascii', 'ignore')}")

    kernel_off = page_size
    ramdisk_off = kernel_off + align(kernel_size, page_size)
    second_off = ramdisk_off + align(ramdisk_size, page_size)

    kernel_data = raw[kernel_off : kernel_off + kernel_size]
    old_ramdisk = raw[ramdisk_off : ramdisk_off + ramdisk_size]
    second_data = raw[second_off : second_off + second_size] if second_size else b""

    with open(new_ramdisk_path, "rb") as f:
        new_ramdisk = f.read()

    # Check if stock ramdisk has a 512-byte MTK header
    if len(old_ramdisk) >= 512 and struct.unpack("<I", old_ramdisk[:4])[0] == MTK_MAGIC:
        mtk_name = old_ramdisk[8:40].split(b"\x00", 1)[0]
        print(f"  Detected MediaTek 512-byte ramdisk header (name={mtk_name!r}); preserving it.")
        new_ramdisk = make_mtk_header(len(new_ramdisk), mtk_name) + new_ramdisk

    new_ramdisk_size = len(new_ramdisk)

    # Compute SHA1 id as standard mkbootimg does
    sha = hashlib.sha1()
    sha.update(kernel_data)
    sha.update(struct.pack("<I", kernel_size))
    sha.update(new_ramdisk)
    sha.update(struct.pack("<I", new_ramdisk_size))
    sha.update(second_data)
    sha.update(struct.pack("<I", second_size))
    img_id = sha.digest().ljust(32, b"\x00")

    header = bytearray(page_size)
    header[0:8] = ANDROID_MAGIC
    header[8:48] = struct.pack(
        "<10I",
        kernel_size,
        kernel_addr,
        new_ramdisk_size,
        ramdisk_addr,
        second_size,
        second_addr,
        tags_addr,
        page_size,
        header_version,
        os_version,
    )
    header[48:64] = name
    header[64:576] = cmdline
    header[576:608] = img_id
    header[608:1632] = extra_cmdline

    out = bytearray()
    out.extend(header)
    out.extend(kernel_data)
    out.extend(b"\x00" * (align(kernel_size, page_size) - kernel_size))
    out.extend(new_ramdisk)
    out.extend(b"\x00" * (align(new_ramdisk_size, page_size) - new_ramdisk_size))
    if second_size:
        out.extend(second_data)
        out.extend(b"\x00" * (align(second_size, page_size) - second_size))

    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(out)

    print(f"Wrote custom boot image: {out_path} ({len(out)} bytes)")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        print(f"Usage: {sys.argv[0]} <stock_boot.img> <initramfs.cpio.gz> <out_boot.img>")
        sys.exit(1)
    repack_bootimg(sys.argv[1], sys.argv[2], sys.argv[3])
