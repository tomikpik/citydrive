#!/usr/bin/env python3
"""Paint the people, sunshades and crowns of trees of CityDrive and pack them: python3 models/people.py [names of resources, or all]
Makes res/player.bin, res/folk0.bin ..., res/shade.bin, res/lying.bin and res/crowns.bin (resources 'folk' 1000 to 1009, see main.rcp); src/photo.c and src/art.c read them.
The models are in people.c and props.c, which run on this computer. A picture is packed as in cars.py. They are
never made smaller in the program: there is one for every distance, a sixth farther each time.

A resource: places of the pictures (4 bytes each), then the pictures. player: 7 angles (steps of 16) of 9 poses, the last one
stands. The others: distances x 9 angles (steps of 64) x 8 poses; far away some poses and angles share a picture. shade: distances x 9 angles.
lying: the three kinds after a car hit them, x distances x 5 angles (steps of 128).
The left half of all angles is the mirror image, for people half a step later. crowns: tree and palm, 18 sizes of each, one after the other.
"""
import concurrent.futures
import os
import pathlib
import struct
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
RES = HERE.parent / 'res'
FAR = [24, 29, 35, 42, 50, 60, 72, 86, 103, 124, 149]
NEAR = 3                        # so many distances are in a resource of their own, 64 KB are the limit
PLAYER = 26
EYE, FOCAL = 17, 125


def runs(w, h, dots, bits=5):                       # of a byte for the colour, the others for the length
    data = b''
    for y in range(h):
        row = []
        for c in dots[y * w:y * w + w]:
            c = ord(c) - 97
            if row and row[-1][1] == c and row[-1][0] < 256 >> bits:
                row[-1][0] += 1
            else:
                row.append([1, c])
        while row and not row[-1][1]:
            row.pop()
        data += bytes([len(row)] + [(n - 1) << bits | c for n, c in row])
    return data


def main():
    with tempfile.TemporaryDirectory() as d:
        for name in ('people', 'props'):
            subprocess.run(['cc', '-O3', '-ffast-math', '-mcpu=native' if os.uname().machine == 'arm64' else '-march=native', '-o', os.path.join(d, name), str(HERE / (name + '.c')), '-lm'], check=True)
        pictures = {}

        def paint(job):
            kind, shots = job
            tool = [os.path.join(d, 'props')] if kind == 'shade' else [os.path.join(d, 'people'), str(kind)]
            text = subprocess.run(tool, input='\n'.join('%d %d %d' % s for s in shots), capture_output=True, text=True, check=True).stdout
            for line in text.splitlines():
                z, a, p, x, y, w, h, dots = line.split()
                z, x, y, w, h = int(z), int(x), int(y), int(w), int(h)
                y -= round(EYE * FOCAL / z)             # from the ground below the middle
                assert -128 <= x < 128 and -128 <= y < 128 and w < 160 and h < 256
                data = struct.pack('>bbBB', x, y, w, h) + runs(w, h, dots)
                pictures[kind, z, int(a), int(p)] = data + b'\0' * (len(data) & 1)

        def pose(z, a, p):                      # what is seen of it far away
            return (z, a, p) if z < 70 else (z, (a + 64) // 128 * 128, p & ~1)

        resources = {'player': [(0, PLAYER, a, p) for a in range(0, 97, 16) for p in range(9)]}
        for kind in (1, 2, 3):
            for part, places in enumerate((FAR[:NEAR], FAR[NEAR:])):
                resources['folk%d' % (kind * 2 - 2 + part)] = [(kind,) + pose(z, a, p) for z in places for a in range(0, 513, 64) for p in range(8)]
        resources['lying'] = [(kind, z, a, 9) for kind in (1, 2, 3) for z in FAR for a in range(0, 513, 128)]
        resources['shade'] = [('shade', z, a, 0) for z in FAR for a in range(0, 513, 64)]
        if sys.argv[1:]:                        # only these
            resources = {k: v for k, v in resources.items() if k in sys.argv[1:]}
        todo = {}
        for shots in resources.values():
            for s in shots:
                todo.setdefault(s[0], set()).add(s[1:])
        jobs = [(k, sorted(v)[i::(len(v) + 7) // 8]) for k, v in todo.items() for i in range((len(v) + 7) // 8)]
        with concurrent.futures.ThreadPoolExecutor(max(2, (os.cpu_count() or 4) - 2)) as pool:
            list(pool.map(paint, jobs))
            crowns = list(pool.map(lambda k: subprocess.run([os.path.join(d, 'props'), 'crown', str(k)], capture_output=True, text=True, check=True).stdout, (0, 1)))
        total = 0
        for name, shots in resources.items():
            index, data, where = [], b'', {}
            for s in shots:
                if s not in where:
                    where[s] = 4 * len(shots) + len(data)
                    data += pictures[s]
                index.append(where[s])
            whole = struct.pack('>%dL' % len(index), *index) + data
            assert len(whole) < 65000, (name, len(whole))
            total += len(whole)
            print('%-7s %3d places, %3d pictures, %6d bytes' % (name, len(index), len(where), len(whole)))
            (RES / (name + '.bin')).write_bytes(whole)
        if sys.argv[1:]:
            return
        data = b''
        for text in crowns:
            for line in text.splitlines():
                s = int(line.split()[0])
                data += runs(s, s, line.split()[7], 4)       # src/art.c
        (RES / 'crowns.bin').write_bytes(data + b'\0' * (len(data) & 1))
        print('crowns  %d bytes; together %d' % (len(data), total + len(data)))


if __name__ == '__main__':
    main()
