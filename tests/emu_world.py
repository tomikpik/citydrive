#!/usr/bin/env python3
"""The compiled 68000 code of the map of CityDrive (world.c, second part of the program) against the pictures of
"test_world views", and how long it takes. Arguments: build/host/drv build/host/world.bin; run by "make emu-test-drive"."""
import sys

prefix, shots = sys.argv[1], open(sys.argv[2], 'rb').read()
sys.argv = ['x', prefix, '/dev/null']
head, _, _ = open('tests/emu_drive.py').read().partition('REC = 2 * HEAD + SIZE')
exec(compile(head, 'emu_drive.py', 'exec'))
clock, wait = 15.08, 53                  # ns: a clock, and on top each bus access (docs/notes/PROFILE.md)
STATE, STATE1 = 0x71400, 0x71500
inside, first = {}, TEXT
for n in ('WorldStart', 'WorldDraw', 'WorldPress', 'WorldDrag', 'WorldMove', 'FlightDraw'):
    inside[n] = sym[n]
REC, words, slow = 24 + 12 + 24 + SIZE, [0], []
v0 = views and None


def bus(mode, width, addr, value=0):
    words[0] += 2 if width == 2 else 1
    return 0


mem.w_block(CAR, b'\0' * HEAD)
import struct
place = struct.pack('>ii', (26 * 128 + 64) * 256, 12 * 128 * 256)
mem.w_block(CAR, place)
call('WorldStart', (4, STATE))
number, FLY = 64, HEAD + 24 + 2 + SIZE
assert len(shots) == number * REC + 24 * FLY
for n in range(number):
    r = shots[n * REC:(n + 1) * REC]
    what, dx, dy, keys, lean, ticks = struct.unpack('>6H', r[24:36])
    mem.w_block(STATE1, r[:24])
    call('WorldPress', (4, STATE1), (2, what), (4, CAR))
    call('WorldDrag', (4, STATE1), (2, dx), (2, dy))
    call('WorldMove', (4, STATE1), (2, keys), (2, lean), (2, ticks))
    if mem.r_block(STATE1, 24) != r[36:60]:
        raise SystemExit('map %d: another state: %s %s' % (n, mem.r_block(STATE1, 24).hex(), r[36:60].hex()))
    page[:] = b'\xee' * SIZE
    mem.w16(GE + 0x0A, NONE)
    call('MQBegin', (4, 0))
    cpu.set_instr_hook_callback(watch)
    call('WorldDraw', (4, STATE1), (4, PAL))
    call('MQEnd')
    watch()
    cpu.set_instr_hook_callback(None)
    if bytes(page) != r[60:]:
        bad = [k for k in range(SIZE) if page[k] != r[60 + k]]
        raise SystemExit('map %d: %d pixels differ, first %d,%d' % (n, len(bad), bad[0] % 160, bad[0] // 160))
    words[0] = 0
    call('MQBegin', (4, 0))
    mem.set_trace_mode(True)
    mem.set_trace_func(bus)
    c = call('WorldDraw', (4, STATE1), (4, PAL))
    mem.set_trace_mode(False)
    tilt, zoom = struct.unpack('>hB', r[36 + 18:36 + 21])
    slow.append(((c * clock + words[0] * wait) / 1e6, zoom, tilt))
print('CityDrive map: %d pictures, compiled 68000 code matches the C code; %d GPU fills; stack %d bytes; %.0f ms a picture, flat %.0f, slowest %.0f (zoom %d, tilt %d)' % (
    number, fills, deepest, sum(s[0] for s in slow) / number, sum(s[0] for s in slow if s[2] < 12) / max(1, sum(s[2] < 12 for s in slow)), *max(slow)))
if len(sys.argv) > 3 or __import__('os').environ.get('TIMES'):
    print(sorted((s[1], s[2], round(s[0])) for s in slow))

# The flight between the street and the map.
slow = []
for n in range(24):
    r = shots[number * REC + n * FLY:][:FLY]
    ticks = struct.unpack('>H', r[HEAD + 24:HEAD + 26])[0]
    for timed in (False, True):
        mem.w_block(CAR, r[:HEAD])
        mem.w_block(STATE1, r[HEAD:HEAD + 24])
        page[:] = b'\xee' * SIZE
        mem.w16(GE + 0x0A, NONE)
        words[0] = 0
        call('MQBegin', (4, 0))
        if timed:
            mem.set_trace_mode(True)
            mem.set_trace_func(bus)
            c = call('FlightDraw', (4, CAR), (4, STATE1), (2, ticks), (4, PAL))
            mem.set_trace_mode(False)
            slow.append(((c * clock + words[0] * wait) / 1e6, ticks))
        else:
            cpu.set_instr_hook_callback(watch)
            call('FlightDraw', (4, CAR), (4, STATE1), (2, ticks), (4, PAL))
            call('MQEnd')
            watch()
            cpu.set_instr_hook_callback(None)
            if bytes(page) != r[HEAD + 26:]:
                bad = [k for k in range(SIZE) if page[k] != r[HEAD + 26 + k]]
                raise SystemExit('flight %d, tick %d: %d pixels differ, first %d,%d' % (n, ticks, len(bad), bad[0] % 160, bad[0] // 160))
            if mem.r_block(CAR, HEAD) != r[:HEAD]:
                raise SystemExit('flight %d changes the car' % n)
print('CityDrive flight: 24 pictures, compiled 68000 code matches the C code; stack %d bytes; %.0f ms a picture, slowest %.0f (tick %d)' % (
    deepest, sum(s[0] for s in slow) / 24, *max(slow)))
if __import__('os').environ.get('TIMES'):
    print(sorted((s[1], round(s[0])) for s in slow))
