#!/usr/bin/env python3
"""The sky: python3 models/sky.py makes src/sky.h. Eight stripes of 8 rows, each of two colours in a pattern of 8 x 8 pixels.
A pattern has eight rows, and the chip lays it from the corner of the screen, so every row of the sky gets its own
share of the two: 64 steps for the price of 8 rectangles."""
import pathlib

HERE = pathlib.Path(__file__).resolve().parent
SKY, HAZE, ROAD, PAVE, GRASS, LIGHT, BRICK, GLASS2 = range(8)
NAMES = 'SKY HAZE ROAD PAVE GRASS LIGHT BRICK GLASS2'.split()
#         stripes from one colour to the next: colour, first row (a multiple of 8) of the way to the next one
MOODS = [('the golden hour', [(SKY, 0), (BRICK, 32), (HAZE, 48), (LIGHT, 72)]),
         ('neon after dark', [(SKY, 0), (BRICK, 40), (HAZE, 64)])]


def bayer(n):
    if n == 1:
        return [[0]]
    m = bayer(n // 2)
    return [[4 * m[y % (n // 2)][x % (n // 2)] + [[0, 2], [3, 1]][y // (n // 2)][x // (n // 2)] for x in range(n)] for y in range(n)]


def main():
    b = bayer(8)
    out = ['/* Made by models/sky.py: for every light eight stripes of 8 rows, their two colours and the rows of the pattern', ' * (1 = the first colour), as the chip takes them. */',
           'static const struct { CityU8 from,to; CityU16 row[4]; } heaven[STREET_MOODS][8]={']
    for name, stops in MOODS:
        rows = []
        for s in range(8):
            k = max(i for i, (_, r) in enumerate(stops) if r <= s * 8)
            a, r0 = stops[k]
            c, r1 = stops[k + 1] if k + 1 < len(stops) else (a, r0 + 8)
            lines = []
            for y in range(8):
                t = (s * 8 + y + .5 - r0) / (r1 - r0)
                if k == 0:
                    t = t ** 1.25                        # the zenith stays dark a little longer
                v = 0
                for x in range(8):
                    v = v << 1 | (0 if (b[y][x] + .5) / 64 < t else 1)
                lines.append(v)
            rows.append('{%s,%s,{%s}}' % (NAMES[a], NAMES[c], ','.join('0x%02X%02X' % (lines[y], lines[y + 1]) for y in range(0, 8, 2))))
        out.append('    { ' + ',\n      '.join(rows) + ' },      /* %s */' % name)
    out[-1] = out[-1].replace(' },      /*', ' } };      /*')
    (HERE.parent / 'src' / 'sky.h').write_text('\n'.join(out) + '\n')


main()
