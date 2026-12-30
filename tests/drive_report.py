#!/usr/bin/env python3
"""Where the time of a real drive went. Reads what CityDrive measured on the way (watch.h),
draws the same pictures again with the compiled code in the emulator and names the phases, functions
and places that cost the most. Run "make emu-test-drive" of the same version before.
Arguments: "CityDrive Log.pdb" build/host/drv [slowest.png]"""
import collections
import glob
import os
import re
import struct
import sys
import zlib

from tones import many_moods, moods

CLOCK, WAIT = 15.08, 53                  # ns: a clock, and on top each bus access (docs/notes/PROFILE.md)
PHASE = ['setup', 'sky', 'find blocks', 'what is seen', 'ground', 'slabs', 'shadows', 'road, grains', 'marks', 'sort cars',
         'other cars', 'trees, people', 'houses', 'windows', 'curtains, roofs', 'own car']


def records(path):
    d = open(path, 'rb').read()
    n = struct.unpack('>H', d[76:78])[0]
    at = [struct.unpack('>I', d[78 + 8 * i:82 + 8 * i])[0] for i in range(n)] + [len(d)]
    return [d[at[i]:at[i + 1]] for i in range(n)]


def shots(d, at, n):
    """state, picture, scene in ms, detail, cars painted, stops, phases in ms"""
    for i in range(n):
        s = d[at + i * SHOT:at + (i + 1) * SHOT]
        number, scene, detail, made, stops = struct.unpack('>IIHHH', s[STATE:STATE + 14])
        if number != 0xFFFFFFFF:
            yield s[:STATE], number, scene * UNIT, detail, made, stops, [v * 4 * UNIT for v in struct.unpack('>%dH' % PHASES, s[STATE + 14:STATE + 14 + 2 * PHASES])]


found = [(i, r) for i, r in enumerate(records(sys.argv[1])) if r[:4] == b'CDW1']
if not found:
    raise SystemExit('no drive of CityDrive 1.9 or later in the log')
for i, r in found[:-1]:
    print('earlier drive: ' + ' | '.join(records(sys.argv[1])[i - 1].rstrip(b'\0').decode('latin1').split('\n')[k] for k in (0, 2)))
where, d = found[-1]
engine = re.search(rb'engine ([0-9A-F]+)', records(sys.argv[1])[where - 1]) if where else None
good = re.search(rb'lines ([0-9A-F]+)', records(sys.argv[1])[where - 1]) if where else None
os.environ['CITY_FEW'] = '' if where and b'colours 32' in records(sys.argv[1])[where - 1] else '1'      # read by emu_drive.py
SHOT, STATE, PHASES, SAMPLES, SLOW, EVERY, PICTURES, PROBED = struct.unpack('>HHHHHHII', d[4:24])
total = struct.unpack('>%dI' % PHASES, d[24:24 + 4 * PHASES])
worst = struct.unpack('>%dH' % PHASES, d[24 + 4 * PHASES:24 + 6 * PHASES])
UNIT = 10 / struct.unpack('>H', d[24 + 6 * PHASES:26 + 6 * PHASES])[0]
first = 28 + 6 * PHASES
sample, slow = list(shots(d, first, SAMPLES)), sorted(shots(d, first + SAMPLES * SHOT, SLOW), key=lambda s: -s[2])
print(records(sys.argv[1])[where - 1].rstrip(b'\0').decode('latin1') if where else '')

out, sys.argv = sys.argv[3] if len(sys.argv) > 3 else '', ['x', sys.argv[2], '/dev/null']
head, _, _ = open('tests/emu_drive.py').read().partition('REC = 2 * HEAD + SIZE')
exec(compile(head, 'emu_drive.py', 'exec'))
if STATE != HEAD or PHASES != len(PHASE):
    raise SystemExit('the log is from another version')
if engine:                               # what the chip of this Palm can do
    if 'StreetLines' in sym:
        call('StreetLines', (2, int(good.group(1), 16) if good else 0x3FF))
    call('StreetSoft', (2, int(engine.group(1), 16)), (4, ART), (4, ART + SIZE))
assembly = set()
for f in glob.glob('src/*.c'):
    for block in re.findall(r'__asm__\("(.*?)"\);', open(f).read(), re.S):
        assembly |= set(re.findall(r'^\s*([A-Za-z_]\w*):', block, re.M))
PROBE, seen, here = 0x2100, [0, 0], [0]
mem.w16(PROBE, 0x4E75)
by = collections.Counter()


def bus(mode, width, addr, value=0):
    n = 2 if width == 2 else 1
    seen[0] += n
    by[here[0]] += n
    return 0


def step(pc, *_):
    here[0] = pc
    if pc == PROBE:
        part[mem.r16(cpu.r_sp() + 4)] += seen[0] - seen[1]
        seen[1] = seen[0]


def scene():
    mem.w16(GE + 0x0A, NONE)
    call('MQBegin', (4, 0))
    c = call('StreetDraw', (4, CAR), (2, 1), (4, PAL))
    call('MQEnd')
    return c


def again(shot):
    """ms of the model, and ms of its phases"""
    global part
    part = [0] * PHASES
    mem.w_block(CAR, shot[0])
    if 'StreetDetail' in sym:
        call('StreetDetail', (2, shot[3]))
    call('StreetProbe', (4, 0))
    if shot[4]:
        call('StreetKeep', (4, ART + 3 * SIZE + 160), (4, 0x1F000000))         # painted the car anew
    else:
        scene()                                         # the car is there already
    call('StreetProbe', (4, PROBE))
    seen[:] = 0, 0
    cpu.set_instr_hook_callback(step)
    mem.set_trace_mode(True)
    mem.set_trace_func(bus)
    c = scene()
    cpu.set_instr_hook_callback(None)
    mem.set_trace_mode(False)
    ms = (c * CLOCK + seen[0] * WAIT) / 1e6
    return ms, [p / max(1, sum(part)) * ms for p in part]


def paint(shot):
    call('StreetProbe', (4, 0))
    page[:] = b'\xee' * SIZE
    mem.w_block(CAR, shot[0])
    if 'StreetDetail' in sym:
        call('StreetDetail', (2, shot[3]))
    call('StreetKeep', (4, ART + 3 * SIZE + 160), (4, 0x1F000000))
    mem.w16(GE + 0x0A, NONE)
    call('MQBegin', (4, 0))
    cpu.set_instr_hook_callback(watch)
    call('StreetDraw', (4, CAR), (2, 1), (4, PAL))
    call('MQEnd')
    watch()
    cpu.set_instr_hook_callback(None)
    return bytes(page)


pictures = [paint(s) for s in slow] if out else []
by.clear()
model = [again(s) for s in sample]
count, ms = len(sample), sum(m for m, _ in model) / max(1, len(sample))
cost = collections.Counter()
for pc, n in by.items():
    k = bisect.bisect_right(starts, pc - TEXT) - 1
    cost[functions[k][1]] += n
# local labels of an assembly function count for it
groups, name = collections.Counter(), ''
for a, f in functions:
    if f not in assembly or f in sym and re.search(r'\bT\b', f) is None and not re.match(r'^[A-Z][a-z]{2}_|^T[a-z]{2}(_|$)', f):
        name = f
    groups[name if f in assembly else f] += cost[f]
whole = sum(groups.values()) or 1

measured = sum(s[2] for s in sample) / max(1, count)
print('%d pictures, %d with the stopwatch, %d drawn again: scene measured %.1f ms, model %.1f ms\n' % (PICTURES, PROBED, count, measured, ms))
print('%-18s %8s %8s %8s' % ('phase, ms', 'mean', 'worst', 'model'))
rows = [(total[i] * 4 * UNIT / max(1, PROBED), worst[i] * 4 * UNIT, sum(p[i] for _, p in model) / max(1, count), PHASE[i]) for i in range(PHASES)]
for a, w, m, n in sorted(rows, reverse=True):
    print('%-18s %8.2f %8.2f %8.2f' % (n, a, w, m))
print('\n%-22s %8s %6s   (model, ms a picture)' % ('function', 'ms', ''))
for n, v in groups.most_common(24):
    print('%-22s %8.2f %5.1f%%   %s' % (n, v / whole * ms, 100 * v / whole, 'assembly' if n in assembly else 'C'))
print('\nThe slowest places. "interrupted": far slower than the model, so not the scene is to blame.')
for s in slow:
    m, p = again(s)
    x, z = struct.unpack('>ii', s[0][:8])
    top = sorted(range(PHASES), key=lambda i: -p[i])[:3]
    print('picture %6d  %5.1f ms, model %5.1f  %-11s x %4d z %4d, %s%s: %s' % (s[1], s[2], m, 'interrupted' if s[2] > m * 1.25 + 2 else 'heavy', x // 256, z // 256,
          'on foot' if s[0][104] else 'car', ' painted' if s[4] else '', ', '.join('%s %.1f' % (PHASE[i], p[i]) for i in top)))
if out:
    color = (moods if FEW else many_moods)()[0]
    W, Z = 4, 2
    lines = [bytearray(3 * W * (160 * Z + 4)) for _ in range((len(slow) + W - 1) // W * (160 * Z + 4))]
    for n, pic in enumerate(pictures):
        ox, oy = n % W * (160 * Z + 4) * 3, n // W * (160 * Z + 4)
        for y in range(160 * Z):
            lines[oy + y][ox:ox + 480 * Z] = b''.join(color[c] * Z for c in pic[y // Z * 160:y // Z * 160 + 160])
    chunk = lambda t, b: struct.pack('>I', len(b)) + t + b + struct.pack('>I', zlib.crc32(t + b))
    open(out, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', W * (160 * Z + 4), len(lines), 8, 2, 0, 0, 0))
                          + chunk(b'IDAT', zlib.compress(b''.join(b'\0' + bytes(r) for r in lines))) + chunk(b'IEND', b''))
    print('\npictures of them, slowest first: ' + out)
