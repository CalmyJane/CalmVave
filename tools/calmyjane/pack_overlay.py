#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception
"""Pack the linked CalmVave overlay into the blob written to user Flash.

    python pack_overlay.py image.bin load_hex hello.inc out.blob

Layout: [overlay image (header first)] [pad to 4] [greeting mu-law bytes].
The header's CRC covers the image with the CRC field zero; sample_offset and
sample_bytes locate the greeting relative to the blob start."""
import re
import struct
import sys
import zlib

MAGIC, ABI = 0x314A4D43, 1
FLASH_BYTES, RAM_BYTES = 65536, 112 * 1024
# struct cj_overlay_header: magic, abi, load, image_end, bss_end, crc, sample_offset, sample_bytes, ...
CRC_AT, SAMPLE_AT = 20, 24


def main():
    image_path, load_hex, hello_path, out_path = sys.argv[1:5]
    image = bytearray(open(image_path, "rb").read())
    load = int(load_hex, 16)
    magic, abi, hload, image_end, bss_end = struct.unpack_from("<5I", image, 0)
    if magic != MAGIC or abi != ABI or hload != load:
        sys.exit("overlay header mismatch: magic=%08x abi=%d load=%08x expected %08x" % (magic, abi, hload, load))
    if image_end - load != len(image):
        sys.exit("image size %d disagrees with __cj_image_end (%d)" % (len(image), image_end - load))
    total = bss_end - load
    if total > RAM_BYTES:
        sys.exit("overlay needs %d bytes of RAM, buffer has %d" % (total, RAM_BYTES))
    text = open(hello_path, encoding="ascii").read()
    body = text[text.index("{") + 1:text.rindex("}")]
    sample = bytes(int(v) for v in re.findall(r"\d+", body))
    offset = (len(image) + 3) & ~3
    blob_size = offset + len(sample)
    if blob_size > FLASH_BYTES:
        sys.exit("blob is %d bytes, Flash strip has %d" % (blob_size, FLASH_BYTES))
    struct.pack_into("<I", image, CRC_AT, 0)
    struct.pack_into("<II", image, SAMPLE_AT, offset, len(sample))
    crc = zlib.crc32(bytes(image)) & 0xFFFFFFFF
    struct.pack_into("<I", image, CRC_AT, crc)
    blob = bytes(image) + bytes(offset - len(image)) + sample
    open(out_path, "wb").write(blob)
    print("overlay: image %d B, RAM %d/%d B, greeting %d B, blob %d/%d B, crc %08x"
          % (len(image), total, RAM_BYTES, len(sample), len(blob), FLASH_BYTES, crc))


if __name__ == "__main__":
    main()
