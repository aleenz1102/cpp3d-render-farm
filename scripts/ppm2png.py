#!/usr/bin/env python3
"""Convert a binary P6 PPM to PNG using only the standard library.

Usage: ppm2png.py input.ppm output.png
Exists because GitHub's ubuntu-latest runners no longer ship ffmpeg.
"""
import struct, sys, zlib


def read_ppm(path):
    with open(path, "rb") as fh:
        data = fh.read()
    tokens, i = [], 0
    while len(tokens) < 4:
        # skip whitespace and comments
        while i < len(data) and data[i:i + 1].isspace():
            i += 1
        if data[i:i + 1] == b"#":
            while i < len(data) and data[i:i + 1] not in (b"\n", b"\r"):
                i += 1
            continue
        j = i
        while j < len(data) and not data[j:j + 1].isspace():
            j += 1
        tokens.append(data[i:j])
        i = j
    i += 1  # single whitespace byte after maxval
    if tokens[0] != b"P6":
        raise ValueError(f"not a P6 PPM: {path}")
    w, h, maxval = int(tokens[1]), int(tokens[2]), int(tokens[3])
    if maxval != 255:
        raise ValueError(f"unsupported maxval {maxval} (only 255)")
    raw = data[i:i + w * h * 3]
    if len(raw) < w * h * 3:
        raise ValueError("truncated PPM pixel data")
    return w, h, raw


def write_png(path, w, h, raw):
    def chunk(tag, payload):
        c = struct.pack(">I", len(payload)) + tag + payload
        return c + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)

    stride = w * 3
    scanlines = b"".join(b"\x00" + raw[y * stride:(y + 1) * stride] for y in range(h))
    png = (b"\x89PNG\r\n\x1a\n"
           + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
           + chunk(b"IDAT", zlib.compress(scanlines, 6))
           + chunk(b"IEND", b""))
    with open(path, "wb") as fh:
        fh.write(png)


if __name__ == "__main__":
    w, h, raw = read_ppm(sys.argv[1])
    write_png(sys.argv[2], w, h, raw)
