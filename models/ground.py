#!/usr/bin/env python3
"""The surface of the ground: python3 models/ground.py [picture.png] makes res/ground.bin (resource 'grnd' 1000).

160 pixels a row, 2 bits each: 0 nothing, 1 the darker colour of the ground, 2 its odd one. Five times 32 rows, the
nearest first, and one more, into which the last one runs on. A row is a strip of the ground across the view: 1/2, 1,
2, 4 and 8 units deep (21 cm the unit). A real surface (coarse and fine noise) is averaged over the piece of ground
that a pixel shows: far away that is much deeper than wide, so what is round close by becomes a flat dash there, and
what is too small to be seen melts into the mean and leaves only a few dots.
"""
import math
import pathlib
import random
import sys

HERE = pathlib.Path(__file__).resolve().parent
FOCAL, WIDTH, ROWS = 125, 160, 32
#        depth of a row, distance, share of dark, contrast, odd dots of 1000
ZONES = [(.5, 23, .115, .95, 5), (1, 33, .115, .90, 5), (2, 48, .110, .85, 4), (4, 72, .100, .75, 2), (8, 110, .080, .60, 0)]
#          size in units, weight
OCTAVES = [(.45, .45), (1.3, .50), (4.0, .42), (11.0, .25)]


def lattice(seed, x, z, period):
    r = random.Random((seed * 7919 + x) * 104729 + z % period)
    return r.random()


def noise(cache, seed, x, z, period):
    """Smooth noise, -1 to 1, that repeats after "period" steps of z."""
    i, k = math.floor(x), math.floor(z)
    u, v = x - i, z - k
    u, v = u * u * (3 - 2 * u), v * v * (3 - 2 * v)
    p = []
    for a, b in ((i, k), (i + 1, k), (i, k + 1), (i + 1, k + 1)):
        key = (seed, a, b % period)
        if key not in cache:
            cache[key] = lattice(seed, a, b, period)
        p.append(cache[key])
    return 2 * ((p[0] * (1 - u) + p[1] * u) * (1 - v) + (p[2] * (1 - u) + p[3] * u) * v) - 1


def spread(width, rows, seed):
    """Thresholds of which any share looks even: every next one goes where the fewest are (width x rows, both closed)."""
    r = random.Random(seed)
    n = width * rows
    force = [r.random() * 1e-3 for _ in range(n)]
    near = [(dx, dy, math.exp(-(dx * dx + dy * dy) / 3.4)) for dx in range(-5, 6) for dy in range(-5, 6)]
    left, rank = set(range(n)), [0] * n
    import heapq
    heap = [(f, i) for i, f in enumerate(force)]
    heapq.heapify(heap)
    done = 0
    while left:
        f, i = heapq.heappop(heap)
        if i not in left or f != force[i]:
            continue
        left.discard(i)
        rank[i] = (done + .5) / n
        done += 1
        y, x = divmod(i, width)
        for dx, dy, w in near:
            j = (y + dy) % rows * width + (x + dx) % width
            force[j] += w
            if j in left:
                heapq.heappush(heap, (force[j], j))
    return rank


def make():
    cache, rows = {}, []
    for n, (deep, far, share, contrast, odd) in enumerate(ZONES):
        wide = far / FOCAL
        r = random.Random(100 + n)
        # Grains two pixels wide (close by a row of the ground covers two of the picture, far away it is flat), every
        # row beginning anywhere, and some of one pixel.
        half = spread(WIDTH // 2, ROWS, 5 + n)
        rank = []
        for y in range(ROWS):
            start, line = r.randrange(WIDTH), []
            for x in range(WIDTH):
                q = (x + start) % WIDTH
                line.append(half[y * (WIDTH // 2) + q // 2] + (q & 1) * r.random() * .10 + r.random() * .03)
            rank += line
        for y in range(ROWS + (n == len(ZONES) - 1)):
            row = []
            for x in range(WIDTH):
                v = 0
                for o, (size, weight) in enumerate(OCTAVES):
                    period = max(2, round(ROWS * deep / size))
                    step = ROWS * deep / period
                    if step > ROWS * deep / 2.5:
                        continue
                    many = min(6, max(1, math.ceil(deep / step * 1.5)))
                    across = min(4, max(1, math.ceil(wide / size * 1.5)))
                    s = sum(noise(cache, n * 10 + o, (x + (a + .5) / across) * wide / size, (y + (b + .5) / many) * deep / step, period)
                            for a in range(across) for b in range(many)) / (across * many)
                    v += s * weight
                level = share * max(0, 1 + 2.6 * contrast * v) ** 1.5
                level = min(level, .62)
                c = 1 if level > rank[(y % ROWS) * WIDTH + x] else 0
                if r.random() * 1000 < odd and not c:
                    c = 2
                row.append(c)
            rows.append(row)
    return rows


def main():
    rows = make()
    out = bytearray()
    for row in rows:
        for x in range(0, WIDTH, 4):
            out.append(row[x] << 6 | row[x + 1] << 4 | row[x + 2] << 2 | row[x + 3])
    (HERE.parent / 'res' / 'ground.bin').write_bytes(out)
    shares = [sum(c == 1 for row in rows[k * ROWS:(k + 1) * ROWS] for c in row) / (WIDTH * ROWS) for k in range(len(ZONES))]
    print(len(out), 'bytes; dark:', ' '.join('%.3f' % s for s in shares))


if __name__ == '__main__':
    main()
