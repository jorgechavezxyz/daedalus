#!/usr/bin/env python3
# Copyright (C) 2026 jorgechavezxyz
"""Compare two PNG screenshots without external libraries.
Usage: png_diff.py a.png b.png  -> prints mean abs difference (0-255) and % of pixels differing by > 24."""
import sys, zlib, struct


def read_png(path):
    data = open(path, 'rb').read()
    assert data[:8] == b'\x89PNG\r\n\x1a\n', path
    pos, idat, w = 8, b'', 0
    while pos < len(data):
        n, typ = struct.unpack('>I4s', data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if typ == b'IHDR':
            w, h, depth, ctype = struct.unpack('>IIBB', body[:10])
            assert depth == 8 and ctype in (2, 6), (depth, ctype)
            bpp = 3 if ctype == 2 else 4
        elif typ == b'IDAT':
            idat += body
        pos += 12 + n
    raw = zlib.decompress(idat)
    stride = w * bpp
    rows, prev = [], bytearray(stride)
    for y in range(h):
        f = raw[y * (stride + 1)]
        line = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(bytes(line)); prev = line
    return w, h, bpp, rows


def main():
    w1, h1, b1, r1 = read_png(sys.argv[1])
    w2, h2, b2, r2 = read_png(sys.argv[2])
    assert (w1, h1) == (w2, h2)
    total = diff = 0
    for y in range(h1):
        for x in range(w1):
            d = sum(abs(r1[y][x * b1 + k] - r2[y][x * b2 + k]) for k in range(3)) / 3
            total += d; diff += d > 24
    n = w1 * h1
    print(f'mean_abs={total / n:.2f} changed={100 * diff / n:.1f}%')


main()
