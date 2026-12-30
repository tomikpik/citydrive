#!/usr/bin/env python3
"""Which kind of colour (2 bits) every state of a pixel is, for the overdrive with many colours: python3 models/kinds.py GOLDEN NIGHT
reads pictures of recorded drives (160 x 160 bytes, 20 successive ones of each drive) and writes models/kinds.json for
colors.py. A new picture goes to the display with the kind its pixels had three pictures ago. The better the mean of a
kind tells the old colour, the less is left of the old picture."""
import collections
import json
import pathlib
import random
import sys

import colors as c

HERE = pathlib.Path(__file__).resolve().parent
STEPS, RUN, SIZE = 3, 20, 25600
GROUND = (2, 3, 4, 5, 7)                                      # with the grain 13 apart: the grains are made with exclusive or


def changes(name, mask):
    """How often a state became another one."""
    raw, n = open(name, 'rb').read(), collections.Counter()
    for i in range(len(raw) // SIZE):
        if i % RUN >= STEPS:
            n.update(zip(raw[(i - STEPS) * SIZE:(i - STEPS + 1) * SIZE], raw[i * SIZE:(i + 1) * SIZE]))
    out = collections.Counter()
    for (a, b), k in n.items():
        if a & mask != b & mask:
            out[a & mask, b & mask] += k
    return out, sum(n.values())


def own(s):
    return s & 15 if s >= 32 else s


def level(s):
    return 0 if s < 32 else (s >> 4) - 1


def main():
    data = [changes(f, 63) for f in sys.argv[1:3]]
    # by old state, own new colour and level of the new one
    flow = []
    for m, (n, total) in enumerate(data):
        for (a, b), k in n.items():
            flow.append((own(a), own(b), m * 3 + level(b), k / total, c.RGB[m][a], c.RGB[m][b]))
    print('%d kinds of changes, %.1f %% of the pixels change' % (len(flow), 100 * sum(f[3] for f in flow) / 2))
    by = [[] for _ in range(32)]
    for f in flow:
        by[f[0]].append(f)

    def measure(kind, means=False):
        total, out = 0, {}
        for k in range(4):
            same, need = 0, collections.defaultdict(list)
            for a in range(32):
                if kind[a] == k:
                    for f in by[a]:
                        if kind[f[1]] == k:
                            same += f[3] * c.far(f[4], f[5])
                        else:
                            need[f[2]].append(f)
            total += same
            for g, fs in need.items():
                w = sum(f[3] for f in fs)
                mean = [sum(f[3] * f[4][i] for f in fs) / w for i in range(3)]
                total += sum(f[3] * c.far(f[4], mean) for f in fs)
                out[g, k] = mean
        return (total, out) if means else total
    # A new colour in the shade or light becomes that of the colour below it, but keeps its kind: both must have the same.
    units = []
    for s in range(32):
        if s in GROUND or s < 16 and s ^ 13 not in GROUND:
            u = [s] + ([s ^ 13] if s in GROUND else [])
            units.append(tuple(u + [16 + x for x in u if x in c.NEW]))
        elif s >= 16 and s - 16 in c.FREE:
            units.append((s,))
    assert sorted(sum(units, ())) == list(range(32))
    best = None
    light = sorted(range(32), key=lambda s: sum(sum(c.RGB[m][s]) for m in range(2)))
    for seed in range(4):
        r = random.Random(seed)
        kind = [0] * 32
        for i, s in enumerate(light):
            kind[s] = i // 8 if seed == 0 else r.randrange(4)
        for u in units:
            for s in u:
                kind[s] = kind[u[0]]
        if kind[1] == 0:
            kind[1] = kind[17] = 1
        cost, better = measure(kind), True
        while better:
            better = False
            r.shuffle(units)
            for u in units:
                for k in range(4):
                    if k == kind[u[0]] or (k == 0 and 1 in u):         # the byte 1 is the transparent colour
                        continue
                    was = [kind[s] for s in u]
                    for s in u:
                        kind[s] = k
                    now = measure(kind)
                    if now < cost - 1e-9:
                        cost, better = now, True
                    else:
                        for s, w in zip(u, was):
                            kind[s] = w
        print('start %d: left of the old picture %.3f' % (seed, cost))
        if best is None or cost < best[0]:
            best = cost, list(kind)
    cost, means = measure(best[1], True)
    plain = sum(f[3] * c.far(f[4], f[5]) for f in flow)
    mean = [[[c.whole(means.get((m * 3 + v, k)) or means.get((m * 3, k)) or (128, 128, 128)) for k in range(4)] for v in range(3)] for m in range(2)]
    (HERE / 'kinds.json').write_text(json.dumps({'kind': best[1], 'mean': mean}) + '\n')
    print('without overdrive %.3f, with it %.3f' % (plain, cost))
    print([[c.N[s] if s < 16 else s for s in range(32) if best[1][s] == k] for k in range(4)])


if __name__ == '__main__':
    main()
