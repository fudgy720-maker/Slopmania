#!/usr/bin/env python3
import struct
import sys
import zlib


def chunk(kind, data):
    return (struct.pack(">I", len(data)) + kind + data +
            struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF))


def write_icon(path):
    width = height = 512
    rows = bytearray()
    for y in range(height):
        rows.append(0)
        for x in range(width):
            lane = x // 128
            edge = (x % 128 < 9 or y < 9 or y >= height - 9)
            pulse = ((x + y) // 24) % 2 == 0
            if edge:
                rgb = (245, 76, 158)
            elif lane == 1 or lane == 2:
                rgb = (31, 35, 57) if not pulse else (42, 48, 77)
            else:
                rgb = (19, 22, 38) if not pulse else (28, 32, 54)
            rows.extend(rgb)
    png = (b"\x89PNG\r\n\x1a\n" +
           chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
           chunk(b"IDAT", zlib.compress(bytes(rows), 9)) +
           chunk(b"IEND", b""))
    with open(path, "wb") as icon:
        icon.write(png)


if __name__ == "__main__":
    write_icon(sys.argv[1] if len(sys.argv) > 1 else "sce_sys/icon0.png")
