#!/usr/bin/env python3
"""palette.py GAME WIDE OUT.png: 255 colours for the GIF. GAME: those of the game, three bytes each, all kept as they are;
WIDE: a picture with the Palm and what is behind it, from which the others are taken (median cut)."""
import collections
import struct
import subprocess
import sys
import zlib

g = open(sys.argv[1], 'rb').read()
WORDS = ((24, 14, 44), (255, 238, 204), (255, 186, 138), (255, 60, 120), (98, 214, 226), (255, 255, 255), (0, 0, 0))      # film.c
game = list(dict.fromkeys([tuple(g[i:i + 3]) for i in range(0, len(g), 3)] + list(WORDS)))
raw = subprocess.run(['magick', sys.argv[2], '-depth', '8', 'rgb:-'], capture_output=True, check=True).stdout
count = collections.Counter(raw[i:i + 3] for i in range(0, len(raw), 3))
rest = [(tuple(c), k) for c, k in count.items() if min(sum((x - y) ** 2 for x, y in zip(c, q)) for q in game) > 90]


def longest(box):
    return max(range(3), key=lambda i: max(c[i] for c, _ in box) - min(c[i] for c, _ in box))


def spread(box):
    i = longest(box)
    return (max(c[i] for c, _ in box) - min(c[i] for c, _ in box)) * sum(k for _, k in box) ** .35


boxes = [rest] if rest else []
while boxes and len(boxes) < 255 - len(game):
    b = max(boxes, key=spread)
    if not spread(b):
        break
    boxes.remove(b)
    i = longest(b)
    b.sort(key=lambda t: t[0][i])
    half, s, cut = sum(k for _, k in b) / 2, 0, 1
    for cut, (_, k) in enumerate(b, 1):
        s += k
        if s >= half:
            break
    cut = min(cut, len(b) - 1)
    boxes += [b[:cut], b[cut:]]
extra = [tuple(round(sum(c[i] * k for c, k in b) / sum(k for _, k in b)) for i in range(3)) for b in boxes]
colours = (game + extra)[:255]
print('%d colours of the game, %d more' % (len(game), len(colours) - len(game)))
colours += [colours[0]] * (256 - len(colours))
rows = [b'\0' + b''.join(bytes(c) + b'\xff' for c in colours[y * 16:y * 16 + 16]) for y in range(16)]
rows[15] = rows[15][:-4] + bytes(4)                                 # the last one is "as before"


def chunk(name, data):
    return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))


open(sys.argv[3], 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 16, 16, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(b''.join(rows))) + chunk(b'IEND', b''))
