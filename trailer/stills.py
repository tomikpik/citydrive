#!/usr/bin/env python3
"""Pictures for the pages of the repository, from the scenes of the trailer: trailer/stills.py BUILD OUT, called by make.sh.
"trailer/stills.py BUILD SCENE NUMBER... OUT.png" shows some pictures of one scene instead."""
import pathlib
import re
import struct
import sys
import zlib

HERE = pathlib.Path(__file__).resolve().parent.parent
SIZE, N, GAP = 4 + 25600, 160, 4
BACK = (13, 17, 23)
build = pathlib.Path(sys.argv[1])
raw = (build / 'palette').read_bytes()
RGB = [[tuple(raw[(m * 64 + k) * 3:][:3]) for k in range(64)] for m in (0, 1)]


def frame(scene, n):
    with open(build / scene, 'rb') as f:
        f.seek(n * SIZE)
        d = f.read(SIZE)
    return d[0], d[4:]


def paint(scene, n, show=lambda s, rgb: rgb[s]):
    mood, d = frame(scene, n)
    look = [show(s, RGB[mood]) for s in range(64)]
    return [[look[b & 63] for b in d[y * N:(y + 1) * N]] for y in range(N)]


def grid(cells, columns, gap=GAP):
    w, h = len(cells[0][0]), len(cells[0])
    out = []
    for i in range(0, len(cells), columns):
        if i:
            out += [[BACK] * len(out[0])] * gap
        row = cells[i:i + columns]
        for y in range(h):
            line = []
            for k in range(columns):
                line += ([BACK] * gap if k else []) + (row[k][y] if k < len(row) else [BACK] * w)
            out.append(line)
    return out


def png(path, rows, zoom):
    data = b''.join((b'\0' + b''.join(bytes(p) * zoom for p in r)) * zoom for r in rows)
    chunk = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    head = struct.pack('>IIBBBBB', len(rows[0]) * zoom, len(rows) * zoom, 8, 2, 0, 0, 0)
    pathlib.Path(path).write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', head) + chunk(b'IDAT', zlib.compress(data, 9)) + chunk(b'IEND', b''))


# What the bits of a pixel say: states from 32 on are one of the first 16 colours with half and full shade (at night: light).
def colour(s, rgb):
    return rgb[s & 15 if s >= 32 else s]


def light(s, rgb):
    return ((24, 24, 32), (140, 130, 120), (255, 240, 200))[0 if s < 32 else (s >> 4) - 1]


def shade(s, rgb):
    return ((235, 235, 240), (150, 150, 165), (60, 60, 80))[0 if s < 32 else (s >> 4) - 1]


def cars(mood=0, back=2, width=96, height=56):
    """Every type from four sides, as models/cars.py packed them."""
    text = (HERE / 'src/colors.h').read_text()
    table = lambda name: list(map(int, re.findall(r'\d+', re.search(name + r'[^=]*=(.*?);', text, re.S)[1])))
    coat, rest, cells = table('manyCoat'), table('manyRest'), []
    for kind, paint_ in ((0, 0), (1, 5), (2, 2), (3, 5), (4, 3), (5, 1), (6, 4)):
        d = (HERE / ('res/cars%d.bin' % kind)).read_bytes()
        c = [0, 12] + coat[(mood * 8 + paint_) * 11:][:11] + rest[mood * 13:][:13]
        for a in (0, 12, 16 + 8, 16 + 18) if kind < 5 else (0, 12, 49 + 8, 49 + 18):
            cell = [[RGB[mood][back]] * width for _ in range(height)]
            cells.append(cell)
            at = struct.unpack('>l', d[a * 4:a * 4 + 4])[0]
            assert at, (kind, a)
            w, h = d[at + 2], d[at + 3]
            p, x0, y0 = at + 4, (width - w) // 2, height - 1 - h
            for y in range(h):
                x = x0
                for b in d[p + 1:p + 1 + d[p]]:
                    for _ in range((b >> 5) + 1):
                        if b & 31 and 0 <= x < width and 0 <= y + y0 < height:
                            cell[y + y0][x] = RGB[mood][c[b & 31]]
                        x += 1
                p += 1 + d[p]
    return cells


def main():
    if len(sys.argv) > 3:
        png(sys.argv[-1], grid([paint(sys.argv[2], int(n)) for n in sys.argv[3:-1]], 6), 2)
        return
    out = pathlib.Path(sys.argv[2])
    for name, scene, n in STILLS:
        png(out / (name + '.png'), paint(scene, n), 3)
    png(out / 'light.png', grid([paint(*LIGHT, colour), paint(*LIGHT, light), paint(*LIGHT),
                                 paint(*SHADOW, colour), paint(*SHADOW, shade), paint(*SHADOW)], 3), 2)
    png(out / 'flight.png', grid([paint('flight', n) for n in FLIGHT], 3), 2)
    png(out / 'cars.png', grid(cars(), 4, 0), 2)


STILLS = [('menu', 'menu', 20), ('golden', 'beach', 4), ('night', 'turn', 85), ('map', 'map', 60)]
FLIGHT = 148, 178, 181, 190, 206, 262                               # from the street to the map
LIGHT, SHADOW = ('turn', 85), ('downtown', 65)
if __name__ == '__main__':
    main()
