#!/usr/bin/env python3
"""Extract the 32-bit layers of a multi-size .ico into freedesktop hicolor PNGs.

Shared by build-package.sh (payload assembly) and tests/app-icon.py (the
reference artwork the Qt window icon is compared against), so both always
mean exactly the same pixels. Usage: ico-extract.py <input.ico> <out_root>;
writes <out_root>/<size>x<size>/apps/notepad-plus-plus.png for each of
16/32/48/64/128/256 and fails if any layer is missing."""
import os
import struct
import sys
import zlib


def png_chunk(tag, payload):
    return struct.pack('>I', len(payload)) + tag + payload + struct.pack('>I', zlib.crc32(tag + payload) & 0xffffffff)


def dib32_to_png(chunk, width, height):
    hdr_size = struct.unpack_from('<I', chunk, 0)[0]
    bpp, compression = struct.unpack_from('<HI', chunk, 14)
    if hdr_size < 40 or bpp != 32 or compression != 0:
        return None
    row_bytes = width * 4
    px_offset = hdr_size
    if len(chunk) < px_offset + row_bytes * height:
        return None
    raw = bytearray()
    for y in range(height - 1, -1, -1):
        raw.append(0)
        start = px_offset + y * row_bytes
        row = chunk[start:start + row_bytes]
        for x in range(0, row_bytes, 4):
            b, g, r, a = row[x], row[x + 1], row[x + 2], row[x + 3]
            raw.extend((r, g, b, a))
    ihdr = struct.pack('>IIBBBBB', width, height, 8, 6, 0, 0, 0)
    return b'\x89PNG\r\n\x1a\n' + png_chunk(b'IHDR', ihdr) + png_chunk(b'IDAT', zlib.compress(bytes(raw), 9)) + png_chunk(b'IEND', b'')


def extract(ico_path, out_root):
    data = open(ico_path, 'rb').read()
    count = struct.unpack_from('<H', data, 4)[0]
    extracted = {}
    for i in range(count):
        w, h, _colors, _res, _planes, bpp, size, offset = struct.unpack_from('<BBBBHHII', data, 6 + i * 16)
        w = 256 if w == 0 else w
        h = 256 if h == 0 else h
        if w != h or bpp < 32:
            continue
        chunk = data[offset:offset + size]
        if chunk[:8] == b'\x89PNG\r\n\x1a\n':
            png = chunk
        else:
            png = dib32_to_png(chunk, w, h)
        if png is not None:
            extracted[w] = png

    for expected in (16, 32, 48, 64, 128, 256):
        if expected not in extracted:
            raise SystemExit(f'missing {expected}x{expected} 32-bit layer in {os.path.basename(ico_path)}')
        dst_dir = os.path.join(out_root, f'{expected}x{expected}', 'apps')
        os.makedirs(dst_dir, exist_ok=True)
        with open(os.path.join(dst_dir, 'notepad-plus-plus.png'), 'wb') as out:
            out.write(extracted[expected])
    return sorted(extracted)


if __name__ == '__main__':
    extract(sys.argv[1], sys.argv[2])
