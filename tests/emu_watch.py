#!/usr/bin/env python3
"""Drives through the town in the emulator with the compiled code of CityDrive: the pictures stored of the own car
against drawing it every time, and what watch.c writes down, as a log for tests/drive_report.py.
Arguments: PREFIX LOG.pdb [pictures]"""
import random
import struct
import sys

log, number = sys.argv[2], int(sys.argv[3]) if len(sys.argv) > 3 else 700
sys.argv = ['x', sys.argv[1], '/dev/null']
head, _, _ = open('tests/emu_drive.py').read().partition('REC = 2 * HEAD + SIZE')
exec(compile(head, 'emu_drive.py', 'exec'))
NS, PERIOD, WATCH, PH, PHASES = 23.7, 55269, 0x80000, 0x72000, 16       # ns a clock with all waiting; timer of the Palm
PROBE = 0x2100
mem.w16(PROBE, 0x4E75)


def result():
    return cpu.r_reg(R.D0)


def scene():
    mem.w16(GE + 0x0A, NONE)
    call('MQBegin', (4, 0))
    c = call('StreetDraw', (4, CAR), (2, 1), (4, PAL))
    call('MQEnd')
    return c


made = [int(l[0], 16) for l in names if l[-1] == 'streetMade'][0]
made += base if made + base < A5 else 0
call('CarStart', (4, CAR))
call('WatchStart', (4, WATCH), (2, PERIOD))
size = struct.unpack('>HHHHHH', mem.r_block(WATCH + 4, 12))
length = 28 + 6 * PHASES + (size[3] + size[4]) * size[0]
random.seed(5)


def drive():
    """The keys of a random drive, as KEY_... in car.h; out of a wall backwards."""
    key, left = 1, 40
    while True:
        if left == 0 or mem.r8(CAR + 21) and key & 1 and random.random() < .1:
            back = mem.r8(CAR + 21) != 0
            key = (2 if back or random.random() < .12 else 1) | random.choice((0, 0, 0, 4, 8) if not back else (4, 8))
            left = random.randint(15, 25 if key & 14 else 60)
        left -= 1
        yield key


keys, plain, stored, painted, driver = [], [], [], [], drive()
for n in range(number):
    keys.append(next(driver))
    call('CarMove', (4, CAR), (2, keys[n]), (2, 3))
    before = mem.r16(made)
    c = scene()
    painted.append(mem.r16(made) != before)
    stored.append(c)
    t = int(c * NS / 1e7 * PERIOD)
    if n % size[5] == size[5] // 2:
        for i in range(PHASES):
            mem.w16(PH + 2 * i, t // 4 // PHASES)
        call('WatchSample', (4, WATCH), (4, CAR), (4, n), (4, t), (4, PH))
    call('WatchSlow', (4, WATCH), (4, CAR), (4, n), (4, t))
mem.w32(WATCH + 16, number)
record = mem.r_block(WATCH, length)
# the same drive without stored pictures
call('StreetKeep', (4, 0xFFFFFFFF), (4, 0))
call('CarStart', (4, CAR))
for n in range(number):
    call('CarMove', (4, CAR), (2, keys[n]), (2, 3))
    plain.append(scene())
text_ = b'emulated drive\0'
start = 78 + 16 + 2
open(log, 'wb').write(b'CityDrive Log'.ljust(32, b'\0') + bytes(28) + b'DATAM1Cv' + bytes(8) + struct.pack('>H', 2)
                      + struct.pack('>IIII', start, 0, start + len(text_), 1) + bytes(2) + text_ + record)
ms = lambda v: sum(v) / len(v) * NS / 1e6
turn = [i for i in range(number) if keys[i] & 12]
print('CityDrive, a drive of %d pictures: the car as stored pictures saves %.2f ms of %.1f, in curves %.2f; slowest picture %.1f -> %.1f ms; painted in %.1f %% of the pictures'
      % (number, ms(plain) - ms(stored), ms(plain), ms([plain[i] - stored[i] for i in turn]), max(plain) * NS / 1e6, max(stored) * NS / 1e6,
         100 * sum(painted) / number))
