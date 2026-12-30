#!/usr/bin/env python3
"""Paint the cars of CityDrive and pack them: python3 models/cars.py [preview]. Makes res/cars0.bin ...
(resources 'cars' 1000 + type; what goes beyond 60 KB, 1010 + type: Palm OS takes 64 KB in one); src/photo.c reads them. The models are in cars.c, which runs on this computer.

A resource: for every size and angle the place of a picture (4 bytes, 0 = none), then the pictures:
left, top (signed bytes, seen from the middle of the car on the ground), width, height (bytes), then the rows:
number of bytes, and a byte for every run of one colour: (length - 1) * 32 + colour. A run of
the colour 0 at the end is left out. Colours: 0 nothing, 1 black, 2 to 12 the paint from dark to bright,
13 to 25 as in cars.c. The right half of all angles; the left one is its mirror image.
"""
import concurrent.futures
import os
import pathlib
import struct
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
NAMES = ['saloon', 'sports', 'van', 'taxi', 'pickup', 'truck', 'garbage']
# The own car: its distance, angles from 0 to 60 in steps of 4 (1024 a turn).
BACK = [42, 42, 44, 42, 44, 62, 62]
# The others: distances, and steps from one angle to the next.
SIZES = [(40, 16), (52, 16), (68, 32), (88, 32), (115, 32), (150, 32)]
EYE, FOCAL = 17, 125


def shots(kind):
    own = [(BACK[kind], a) for a in range(0, 61, 4)]
    rest = [[(z, a) for a in range(0, 513, step)] if not (z == 40 and kind >= 5) else [] for z, step in SIZES]
    return own, rest


def paint(job):
    tool, kind, list_ = job
    text = subprocess.run([tool, str(kind)], input='\n'.join('%g %g' % s for s in list_), capture_output=True, text=True, check=True).stdout
    out = {}
    for line in text.splitlines():
        z, a, x, y, w, h, dots = line.split()
        w, h = int(w), int(h)
        out[float(z), float(a)] = int(x), int(y), w, h, [[ord(c) - 97 for c in dots[k * w:k * w + w]] for k in range(h)]
    return kind, out


def pack(x, y, w, h, rows, z):
    top = y - round(EYE * FOCAL / z)                    # from the ground below the middle
    assert -128 <= x < 128 and -128 <= top < 128 and w <= 160 and h < 256, (x, top, w, h, z)
    data = struct.pack('>bbBB', x, top, w, h)
    for row in rows:
        runs = []
        for c in row:
            if runs and runs[-1][1] == c and runs[-1][0] < 8:
                runs[-1][0] += 1
            else:
                runs.append([1, c])
        while runs and runs[-1][1] == 0:
            runs.pop()
        assert len(runs) < 256
        data += bytes([len(runs)] + [(n - 1) << 5 | c for n, c in runs])
    return data + b'\0' * (len(data) & 1)


def main():
    with tempfile.TemporaryDirectory() as d:
        tool = os.path.join(d, 'cars')
        subprocess.run(['cc', '-O3', '-ffast-math', '-o', tool, str(HERE / 'cars.c'), '-lm'], check=True)
        jobs = []
        for kind in range(len(NAMES)):
            own, rest = shots(kind)
            for part in [own] + rest:
                jobs += [(tool, kind, part[k:k + 6]) for k in range(0, len(part), 6)]
        pictures = [{} for _ in NAMES]
        with concurrent.futures.ThreadPoolExecutor(max(2, (os.cpu_count() or 4) - 2)) as pool:
            for kind, out in pool.map(paint, jobs):
                pictures[kind].update(out)
    total = 0
    for kind, name in enumerate(NAMES):
        own, rest = shots(kind)
        index, data, more = [], b'', b'\0' * 4
        places = own + [(z, a) for (z, step), part in zip(SIZES, rest) for a in range(0, 513, step)]
        count = len(places)
        for z, a in places:
            if (z, a) not in own and (z, a) not in sum(rest, []):
                index.append(0)
                continue
            shot = pack(*pictures[kind][z, a], z)
            if 4 * count + len(data) + len(shot) <= 60000:
                index.append(4 * count + len(data))
                data += shot
            else:                                            # in the second resource: its place + 65536
                index.append(0x10000 + len(more))
                more += shot
        whole = struct.pack('>%dL' % count, *index) + data
        total += len(whole)
        print('%-8s %3d pictures, %6d bytes' % (name, count, len(whole)))
        (HERE.parent / 'res' / ('cars%d.bin' % kind)).write_bytes(whole)
        assert len(more) <= 60000
        (HERE.parent / 'res' / ('cars%d.bin' % (10 + kind))).write_bytes(more)
        total += len(more)
    print('together %d bytes' % total)


if __name__ == '__main__':
    main()
