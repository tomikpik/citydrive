#!/usr/bin/env python3
"""Writes the icons of CityDrive as BMP files into res/: Miami in the 1980s, a striped sun
going down behind the sea, a palm and the red car. "icon.py FILE" also paints a large picture of both."""
import os, struct, sys, zlib
# Only colours of the palette of Palm OS.
C = {'.': (255, 0, 255), 'k': (0, 0, 0), 'P': (51, 0, 102), 'V': (102, 0, 153), 'M': (204, 51, 153), 'K': (255, 102, 153),
     'O': (255, 153, 102), 'Y': (255, 255, 102), 'A': (255, 204, 51), 'T': (0, 153, 204), 'U': (0, 204, 204), 'W': (255, 255, 255),
     'g': (51, 51, 102), 'b': (102, 204, 255), 'r': (255, 0, 51), 'd': (153, 0, 51)}
PALM = """
..kkk...kk..
.k..kk.kkkk.
kkkk.kkk...k
k..kkkkkkk..
..kk.kk..kk.
.kk..kkk..k.
.k..kk.k..k.
....kk......
....kk......
....kk......
....kk......
....kk......
...kk.......
...kk.......
...kk.......
...kk.......
...kk.......
...kk.......
...kk.......
"""
CAR = """
...kkkkkkkk...
..krrrrrrrrk..
..krbgggggrk..
.krrbggggggrk.
krrrrrrrrrrrrk
kYYrrWWWWrrYYk
kddddddddddddk
kkkkkkkkkkkkkk
.kk........kk.
"""
SMALL_PALM = """
.kk.kk.
kkkkkkk
k.kkk.k
k..k..k
...k...
..kk...
..k....
..k....
..k....
"""
SMALL_CAR = """
..kkkkk..
.krrrrrk.
.kbggggk.
krrrrrrrk
kYrrWrrYk
kkkkkkkkk
"""


def paint(w, h, sky, sun, slits, sea, palm, car):
    """sky: colours from the top on; sun: middle and radius; sea: first row of the water."""
    a = [['.'] * w for _ in range(h)]
    corner = 2 if h > 12 else 1
    for y in range(h):
        for x in range(w):
            if min(x, w - 1 - x) + min(y, h - 1 - y) < corner:
                continue
            a[y][x] = sky[min(y * len(sky) // sea, len(sky) - 1)] if y < sea else ('U' if (x + y * 2) % 5 == 0 else 'T')
            if y < sea and (2 * (x - sun[0])) ** 2 + (2 * (y - sun[1])) ** 2 <= (2 * sun[2] + 1) ** 2 and y not in slits:
                a[y][x] = 'Y' if y < sun[1] - sun[2] // 3 else 'A' if y < sun[1] + sun[2] // 3 else 'O'
    for art, x0, y0 in (palm, car):
        for y, row in enumerate(art.split()):
            for x, c in enumerate(row):
                if c != '.' and 0 <= y0 + y < h and 0 <= x0 + x < w and a[y0 + y][x0 + x] != '.':
                    a[y0 + y][x0 + x] = c
    return [''.join(r) for r in a]


LARGE = paint(22, 22, 'PPVVMMKK', (14, 8, 6), (8, 10, 12), 14, (PALM, 0, 2), (CAR, 7, 13))
SMALL = paint(15, 9, 'PVMK', (9, 3, 3), (4,), 6, (SMALL_PALM, 0, 0), (SMALL_CAR, 6, 3))


def bmp(path, rows, bits):
    w, h = len(rows[0]), len(rows)
    if bits == 8:
        keys = list(C)
        table = [C[k] for k in keys] + [(0, 0, 0)] * (256 - len(keys))
        lines = [bytes(keys.index(c) for c in r) for r in rows]
    else:                                 # palm, outlines, the sky in dots around a white sun
        table = [(255, 255, 255), (0, 0, 0)]
        lines = []
        for y, r in enumerate(rows):
            v = 0
            for x, c in enumerate(r):
                v = v << 1 | (c in 'kgd' or (c in 'PVMKTr' and (x + y) % 2 == 0))
            lines.append((v << (-w % 8)).to_bytes((w + 7) // 8, 'big'))
    lines = [l + bytes(-len(l) % 4) for l in reversed(lines)]
    data = b''.join(lines)
    colors = b''.join(struct.pack('BBBB', b, g, r, 0) for r, g, b in table)
    offset = 54 + len(colors)
    with open(path, 'wb') as f:
        f.write(struct.pack('<2sIHHI', b'BM', offset + len(data), 0, 0, offset))
        f.write(struct.pack('<IiiHHIIiiII', 40, w, h, 1, bits, 0, len(data), 2835, 2835, len(table), 0))
        f.write(colors + data)


def picture(path, zoom=12):
    rows = [r + '.' * 2 + (SMALL[y - 6] if 6 <= y < 15 else '.' * 15) for y, r in enumerate(LARGE)]
    raw = b''.join((b'\0' + b''.join(bytes(C[c] if c != '.' else (255, 255, 255)) * zoom for c in r)) * zoom for r in rows)
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', len(rows[0]) * zoom, len(rows) * zoom, 8, 2, 0, 0, 0)) +
                chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


res = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'res')
for name, art in (('icon', LARGE), ('small', SMALL)):
    for bits in (1, 8):
        bmp(os.path.join(res, '%s%d.bmp' % (name, bits)), art, bits)
if len(sys.argv) > 1:
    picture(sys.argv[1])
