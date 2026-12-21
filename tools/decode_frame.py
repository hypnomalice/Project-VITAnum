#!/usr/bin/env python3
"""Encode an exact 960x544 OpenGL RGBA boot capture as a viewable PNG."""

import argparse
from pathlib import Path
import struct
import zlib


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("frame", type=Path)
    parser.add_argument("--width", type=int, default=960)
    parser.add_argument("--height", type=int, default=544)
    args = parser.parse_args()
    width, height = args.width, args.height
    if not (0 < width <= 4096 and 0 < height <= 4096):
        raise ValueError("Invalid capture dimensions")
    pixels = args.frame.read_bytes()
    if len(pixels) != width * height * 4:
        raise ValueError("The guest frame is incomplete or uses unexpected dimensions")
    stride = width * 4
    rows = b"".join(b"\0" + pixels[row * stride:(row + 1) * stride] for row in range(height - 1, -1, -1))
    def chunk(name, data):
        return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b"")
    output = args.frame.with_suffix(".png")
    output.write_bytes(png)
    print(output)


if __name__ == "__main__":
    main()
