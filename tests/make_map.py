#!/usr/bin/env python3
"""The town of CityDrive: writes src/map.h and, for the Palm, res/town.bin. "show" prints it, nothing is written.

Two islands with a bay between them, north is up. One letter is a block of 128 units (27 m):
~ sea, b beach, H hotels, A flats, O offices, T towers, V villas, S sheds of the port,
P park with a pond, G green. Streets run between blocks, see street().
"""
import collections
import sys

TOWN = '''
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
~~~~~VVVVV~~~~~~~~~~~~~~~~~~~~~~
~~~~VVVVVVVV~~~~~~~~~~VVVHb~~~~~
~~~VVVVVVVVVVV~~~~~~VVVVAHb~~~~~
~~~VVVPPVVVVAAAA~~~~VVVAAHHb~~~~
~~~VVVPPVVVAAAAAA~~~VAAAAHHb~~~~
~~~VVVVVVVAAAAAAA~~~VAAPAHHbb~~~
~~AAVVVVAAAAAAAA~~~~~GAAAHHbb~~~
~~AAAAAAOOOOOOA~~~~~~GGAAHHbb~~~
~~AAAAOOOTTTOOG~~GG~GGGGAHHbb~~~
~~AAAOOTTTTTOOG~~GP~GGPGAHHbb~~~
~~AAOOTTTTTTTOO~~GG~GGGGAHHbb~~~
~~AAOTTTPPTTTOO~~~~~GGGAAHHbb~~~
~~AAOTTTPPTTTOG~~~~~AAGAAHHbb~~~
~~AAOOTTTTTTOOG~~V~~AAAAAHHbb~~~
~~AAOOOTTTTOOA~~VVV~AAAAHHHbb~~~
~~AAAOOOOOOOAA~~VPV~~AAAHHHbb~~~
~~AAAAAOOAAAAA~~VVV~~AAAHHHbb~~~
~~AAAPAAAAAPAA~~~V~~~AAAAHHbb~~~
~~AAAAAAAAAAA~~~~~~~~AAAPHHbb~~~
~~GGAAAAAAASS~~~~~~~~~AAAHHbb~~~
~~GGAAAAASSSSS~~~~~~~~AAAHHbb~~~
~~~AAAASSSSSSSSS~~~~AAAAAHHb~~~~
~~~AAASSSSSSSSSSS~~~AAOOAHHb~~~~
~~~SSSSSSSSSSSSS~~~~~ATOAHHb~~~~
~~~SSSGGSSSSSSS~~~~~~~TTOHHb~~~~
~~~SSSSSSSSSSS~~~~~~~~TTPHb~~~~~
~~~~SSSSSSSSS~~~~~~~~~~TGGb~~~~~
~~~~~SSSSSS~~~~~~~~~~~~~bbb~~~~~
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
'''.split()
N = 32
assert len(TOWN) == N and all(len(r) == N for r in TOWN)
at = lambda c, r: TOWN[N - 1 - (r % N)][c % N]
# Bridges lie on the north side of a row: (row, first column, last column, heights of its crossings over the water).
# The second one goes on as a road through the golf course on the island and on the other shore.
BRIDGES = [(25, 17, 19, {17: 4, 18: 4}), (20, 14, 23, {15: 3}), (14, 14, 15, {14: 4}), (14, 19, 19, {}), (7, 17, 19, {17: 4, 18: 4})]
# Between blocks of the same kind only these streets are built, so there are long avenues and few crossings; offices and
# towers have every avenue. The rest of a block of blocks is a yard.
AVENUES = {4, 6, 8, 10, 12, 15, 17, 21, 23, 25}
ROADS = {1, 3, 5, 7, 10, 12, 14, 16, 18, 20, 22, 25, 27}
# The numbers of car.c: plan[].
LOTS = {'~': [0], 'b': [1], 'P': [2], 'G': [3], 'V': [4, 5, 6, 7], 'H': [8, 9, 10, 11, 12, 13, 14, 15],
        'A': [16, 17, 18, 19, 20, 21], 'O': [22, 23, 24, 25], 'T': [26, 27, 28, 29], 'S': [30, 31, 32]}


def street(c, r, way):
    """Is there a street on the east (0) or north (1) side of a block?"""
    a, b = at(c, r), at(c + 1, r) if not way else at(c, r + 1)
    if way and any(r == q and f <= c <= t for q, f, t, _ in BRIDGES):
        return True
    pair = {a, b}
    if pair <= set('OT') and not way:
        return True
    if (a == b or pair <= set('OT') or pair <= set('AO')) and not (r in ROADS if way else c in AVENUES):
        return False
    return not (pair <= set('b~') or pair <= set('GP') or pair <= set('G~') or pair <= set('Gb') or pair == set('S~'))


streets = {(c, r, w): street(c, r, w) for c in range(N) for r in range(N) for w in (0, 1)}


def ends(c, r):
    """The streets that meet at the crossing north-east of a block: up, right, down, left."""
    return [(c, r + 1, 0), (c + 1, r, 1), (c, r, 0), (c, r, 1)]


def on(k):
    return streets[(k[0] % N, k[1] % N, k[2])]


while True:                       # no dead ends
    cut = [k for c in range(N) for r in range(N) for n in [[(q[0] % N, q[1] % N, q[2]) for q in ends(c, r) if on(q)]] if len(n) == 1 for k in n]
    if not cut:
        break
    for k in cut:
        streets[k] = False

# ---- heights of the crossings, steps of 3 units ----
level = {}
for c in range(N):
    for r in range(N):
        near = [at(c, r), at(c + 1, r), at(c, r + 1), at(c + 1, r + 1)]
        v = 0
        if any(x not in '~b' for x in near):
            v = 1
            if c < 15 and r > 21:         # the hill of the villas
                v = max(v, round(11 - 1.8 * (((c - 7) * .75) ** 2 + (r - 26.5) ** 2) ** .5))
            if c < 16 and 12 < r < 24:    # downtown stands on a level plateau: streets on a slope cost time
                v = max(v, min(3, round(8.6 - (((c - 8) * .8) ** 2 + (r - 18) ** 2) ** .5)))
            if 19 < c < 25 and 12 < r < 26:
                v = max(v, min(4, round(5 - 1.1 * ((c - 21.5) ** 2 + (r - 19) ** 2) ** .5)))
            if '~' in near or 'b' in near:
                v = min(v, 2 if 'V' in near else 1)
        level[c, r] = v
for row, first, last, up in BRIDGES:
    for c, v in up.items():
        level[c, row] = v
for _ in range(20):               # no street climbs more than 3 steps a block
    for c in range(1, N - 1):
        for r in range(1, N - 1):
            for k, (a, b) in ((((c, r, 0)), ((c, r), (c, r - 1))), (((c, r, 1)), ((c, r), (c - 1, r)))):
                d = level[a] - level[b]
                if streets[k] and abs(d) > 3 and not any(q == (a if d > 0 else b)[1] and (a if d > 0 else b)[0] in up for q, _, _, up in BRIDGES):
                    level[a if d > 0 else b] -= 1
steep = max(abs(level[c, r] - level[c, r - 1]) for c in range(N) for r in range(1, N) if streets[c, r, 0])
steep = max(steep, max(abs(level[c, r] - level[c - 1, r]) for c in range(1, N) for r in range(N) if streets[c, r, 1]))
assert steep <= 3 and max(level.values()) < 16

# ---- one net of streets, no dead ends ----
nodes = [(c, r) for c in range(N) for r in range(N) if any(on(k) for k in ends(c, r))]
seen, todo = {nodes[0]}, [nodes[0]]
while todo:
    c, r = todo.pop()
    for k, n in zip(ends(c, r), ((c, r + 1), (c + 1, r), (c, r - 1), (c - 1, r))):
        n = (n[0] % N, n[1] % N)
        if on(k) and n not in seen:
            seen.add(n)
            todo.append(n)
assert len(seen) == len(nodes), 'streets that nobody reaches: %s' % sorted(set(nodes) - seen)[:9]
assert all(sum(on(k) for k in ends(c, r)) >= 2 for c, r in nodes)

cells = []
for r in range(N):
    for c in range(N):
        h = (c * 25173 + r * 13849 + 77) & 65535
        h = ((h ^ (h >> 7)) * 9301) & 65535
        lots = LOTS[at(c, r)]
        lot = lots[(h >> 9) % len(lots)]
        if len(lots) > 2 and c and lot == cells[-1][0] & 63:         # not the same house twice in a row
            lot = lots[(lots.index(lot) + 1) % len(lots)]
        cells.append((lot | streets[c, r, 0] << 6 | streets[c, r, 1] << 7, level[c, r] | (h >> 4 & 15) << 4))
# What one sees from afar and knows the way by: blocks without a house, and one tower that is higher than all others.
LANDMARKS = {'b': 33, 'S': 34, 'V': 35, 'G': 36, 'T': 37}
centre = {'b': (25, 2), 'S': (7, 6), 'V': (6, 25), 'G': (21, 19), 'T': (8, 19)}       # the block of this kind nearest to it
where = {}
for x, number in LANDMARKS.items():
    c, r = min(((c, r) for c in range(N) for r in range(N) if at(c, r) == x), key=lambda p: (p[0] - centre[x][0]) ** 2 + (p[1] - centre[x][1]) ** 2)
    where[number] = (c, r)
    cells[r * N + c] = (number | cells[r * N + c][0] & 192, cells[r * N + c][1])
shapes = []                       # streets around each block: 1 east, 2 north, 4 west, 8 south; corners cut off << 4, see car.h
for r in range(N):
    for c in range(N):
        s = on((c, r, 0)) | on((c, r, 1)) << 1 | on((c - 1, r, 0)) << 2 | on((c, r - 1, 1)) << 3
        busy = lambda c, r: any(on(k) for k in ends(c, r))
        cut = (not s & 12 and busy(c - 1, r - 1)) | (not s & 9 and busy(c, r - 1)) << 1 | (not s & 3 and busy(c, r)) << 2 | (not s & 6 and busy(c - 1, r)) << 3
        shapes.append(s | cut << 4)
if 'show' in sys.argv:
    for r in range(N - 1, -1, -1):
        print(' '.join('.' if at(c, r) == '~' else at(c, r) for c in range(N)), '  ', ''.join('%x' % level[c, r] if any(on(k) for k in ends(c, r)) else '.' for c in range(N)))
    print('landmarks', where)
    print(collections.Counter(''.join(TOWN)), len(nodes), 'crossings', sum(streets.values()), 'streets, steepest', steep)
else:
    with open('src/map.h', 'w') as f:
        f.write('/* Made by tests/make_map.py: 32 x 32 blocks from the south-west. First byte: number in plan[], 64 = street on\n'
                ' * the east side, 128 = on the north side. Second: height of the crossing north-east of it, any number << 4.\n'
                ' * Then for every block the streets around it and its corners that are cut off. */\n')
        f.write('static const CityU8 town[3072]={\n')
        for r in range(N):
            f.write(''.join('%d,%d,' % v for v in cells[r * N:r * N + N]) + '\n')
        for r in range(N):
            f.write(''.join('%d,' % v for v in shapes[r * N:r * N + N]) + '\n')
        f.write('};\n')
    with open('res/town.bin', 'wb') as f:
        f.write(bytes(v for cell in cells for v in cell) + bytes(shapes))
