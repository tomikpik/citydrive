#!/usr/bin/env python3
"""Run the compiled 68000 drawing code of CityDrive and compare its pictures.

Needs "pip install machine68k". Usage: emu_drive.py PREFIX VIEWS [profile]
PREFIX: files .text .data .nm .bss as made by "make emu-test"; VIEWS: output of
"test_city_drive views". With "profile" the time of every function is printed.
"""
import bisect
import collections
import os
import sys
import machine68k as mk
from machine68k import Register as R
from tones import many, tone

TEXT, A5, SP, CAR, PAL, STOP, REGS = 0x10000, 0x68000, 0x70000, 0x71000, 0x73000, 0x2000, 0x40000
SIZE, HEAD, NONE = 25600, 336, 0xFFFF       # HEAD: sizeof(Car)
pre = sys.argv[1]
text, data = (open(pre + s, 'rb').read() for s in ('.text', '.data'))
names = [l.split() for l in open(pre + '.nm')]
sym = {f[2]: int(f[0], 16) for f in names if len(f) == 3}
bss = open(pre + '.bss').read().split()
base = A5 - ((int(bss[2], 16) + int(bss[3], 16) + 3) & ~3)
assert len(text) < 0x30000 and base > 0x48000
views = open(sys.argv[2], 'rb').read()
m = mk.Machine(mk.CPUType.M68000, 2048)
cpu, mem = m.cpu, m.mem
wild = []
mem.set_invalid_func(lambda mode, width, addr: wild.append((mode, hex(addr), hex(cpu.r_pc() - TEXT))))
mem.w_block(TEXT, text)
mem.w_block(base, data)
far = sym['streetFar']                   # StreetFar, addresses of functions: the start code of Palm OS corrects them
for k in range(24):
    if not any(far < int(f[0], 16) <= far + 4 * k for f in names if len(f) == 3 and f[1] in 'dDbB'):       # one less until 2.2.1
        mem.w32(base + far + 4 * k, mem.r32(base + far + 4 * k) + TEXT)
TOWN = 0x74000                           # a resource
mem.w_block(TOWN, open('res/town.bin', 'rb').read())
mem.w32(base + sym['cityTown'], TOWN)
at = 0x90000                             # pictures of the cars, people, crowns: resources too
for name, k, where in ([('cars%d' % k, k, 'streetPhoto') for k in range(7)] + [('cars%d' % (10 + k), 7 + k, 'streetPhoto') for k in range(7)] + [('folk%d' % k, k, 'streetFolk') for k in range(6)]
                       + [('player', 6, 'streetFolk'), ('shade', 7, 'streetFolk'), ('lying', 8, 'streetFolk'), ('crowns', 0, 'artCrowns'), ('ground', 0, 'artGround')]):
    data = open('res/%s.bin' % name, 'rb').read()
    mem.w_block(at, data)
    mem.w32(base + sym[where] + 4 * k, at)
    at += len(data) + 3 & ~3
FRONT = 0x1D0000                         # the second part of the program, which draws the small things
assert at <= FRONT
mem.w_block(FRONT, open(pre + '.front', 'rb').read())
mem.w32(base + sym['__text__'], TEXT)
mem.w32(base + sym['__text__front'], FRONT)
for a in [STOP] + [0x3000 + v * 16 for v in range(2, 48)]:
    mem.w16(a, 0x60FE)
for v in range(2, 48):
    mem.w32(v * 4, 0x3000 + v * 16)
functions = sorted((int(f[0], 16), f[2]) for f in names if len(f) == 3 and f[1] in 'tT' and f[2][0] != '.'
                   and not f[2].startswith(('gcc2', '__gnu_compiled')) and not (f[2][0] == 'L' and f[2][1:2].isdigit()))
if os.path.exists(pre + '.fun'):         # without the second part, whose addresses begin at 0 as well, and without labels
    functions = []
    for l in open(pre + '.fun'):
        g = l.replace('(', ' ').replace(')', ' ').split()     # [1] sec 2 fl 0x00 ty 2f scl 2 nx 1 0x000000f4 PilotMain
        if (int(g[g.index('ty') + 1], 16) & 0x30 == 0x20 or g[g.index('scl') + 1] == '2') and g[-1].isidentifier():
            functions.append((int(g[-2], 16), g[-1]))
    functions = sorted(f for f in set(functions) if f[0] < len(text))
starts = [a for a, _ in functions]
part_one = {f for _, f in functions}       # of the first part
prof, deepest = collections.Counter(), 0


def call(name, *args, step=5000):
    global deepest
    sp = SP
    mem.w_block(SP - 3000, b'\xa5' * 3000)
    for size, value in reversed(args):
        sp -= size
        (mem.w32 if size == 4 else mem.w16)(sp, value)
    sp -= 4
    mem.w32(sp, STOP)
    cpu.w_sr(0x2700)
    cpu.w_sp(sp)
    cpu.w_reg(R.A5, A5)
    cpu.w_pc((TEXT if name in part_one else FRONT) + sym[name])
    total = 0
    for _ in range(3000000):
        used = cpu.execute(step).cycles
        pc = cpu.r_pc()
        if pc == STOP:
            break
        total += used
        if step < 100:
            prof[functions[bisect.bisect_right(starts, pc - TEXT) - 1][1]] += used
        if 0x3000 <= pc < 0x3400:
            at = mem.r32(cpu.r_sp() + 2)
            raise SystemExit('%s: exception %d at %x, %x' % (name, (pc - 0x3000) // 16, at - TEXT, mem.r16(at)))
    else:
        raise SystemExit('%s does not return' % name)
    if wild:
        raise SystemExit('%s: access outside memory %s' % (name, wild[0]))
    stack = mem.r_block(SP - 3000, 3000)
    deepest = max(deepest, 3000 - (len(stack) - len(stack.lstrip(b'\xa5'))))
    return total


GE, page, fills = REGS + 0x200, bytearray(SIZE), 0
ART, KEEP = 131200, 31680                # three hidden pages and the stored cars; also in test_city_drive.c


def swapped(addr):
    v = mem.r16(addr)
    return (v >> 8 | v << 8) & 0xFFFF


def reg(o):
    return swapped(GE + o + 2) << 16 | swapped(GE + o)


def dot(base, x, y, c):
    """Page 0 lies beside the memory of the program, the others where the chip has them."""
    a = base + y * 160 + x
    if a < SIZE:
        page[a] = c
    else:
        if not 0 <= x < 160 or not ART <= a < ART + 3 * SIZE + KEEP:
            raise SystemExit('GPU writes to %x' % a)
        mem.w8(a, c)


def slant():                            # as Bresenham in tests/mq_model.h
    a, b, c, first, last = reg(4), reg(8), reg(0xC), reg(0x14), reg(0x18)
    steep, dx, dy = ((0, 1, 1), (1, 1, 1), (1, -1, 1), (0, -1, 1), (0, -1, -1), (1, -1, -1), (1, 1, -1), (0, 1, -1))[b >> 29]
    x, y, major, minor, e = b & 0xFFF, c & 0xFFF, b >> 12 & 0x1FFFF, c >> 12 & 0x1FFFF, (a & 0x1FFFF) - 0x20000
    for _ in range(a >> 17 & 0xFFF):
        if first & 0x7FF <= x <= last & 0x7FF and first >> 16 & 0x3FF <= y <= last >> 16 & 0x3FF:
            dot(reg(0x2C), x, y, swapped(GE + 0x48) & 255)
        e += minor
        x, y = (x, y + dy) if steep else (x + dx, y)
        if e >= 0:
            e -= major
            x, y = (x + dx, y) if steep else (x, y + dy)


def watch(*_):                           # as tests/mq_model.h, patterns start at the rectangle
    global fills
    if mem.r16(GE + 0x0A) == NONE:
        return
    cmd, base, xy, size = reg(0), reg(0x2C), reg(8), reg(4)
    x, y, w, h = xy & 0xFFF, xy >> 16 & 0xFFF, size & 0xFFF, size >> 16 & 0xFFF
    fg, bg = swapped(GE + 0x48) & 255, swapped(GE + 0x4C) & 255
    if cmd == 0x4C0084F0:
        fills += 1
        slant()
    elif cmd:
        if not w or not h or x + w > 160 or (y + h > 160 and cmd not in (0x080182CC, 0x080082CC, 0x08008266)):
            raise SystemExit('GPU rectangle outside the page: %s' % ((x, y, w, h),))
        fills += 1
        if cmd == 0x480082F0 and not base:
            for row in range(y, y + h):
                page[row * 160 + x:row * 160 + x + w] = bytes([fg]) * w
        elif cmd == 0x080182CC:
            sx, sy, key = reg(0xC) & 0xFFF, reg(0xC) >> 16 & 0xFFF, swapped(GE + 0x10) & 255
            for j in range(h):
                for i, c in enumerate(mem.r_block(base + (sy + j) * 160 + sx, w)):
                    if c != key:
                        dot(base, x + i, y + j, c)
        elif cmd == 0x080082CC:          # runs on from one line into the next
            for j in range(h):
                for i, c in enumerate(mem.r_block(base + ((reg(0xC) >> 16 & 0xFFF) + j) * 160 + (reg(0xC) & 0xFFF), w)):
                    dot(base, x + i, y + j, c)
        elif cmd == 0x08008266:          # the same, exclusive or
            for j in range(h):
                to = base + (y + j) * 160 + x
                old = page[to:to + w] if to + w <= SIZE else mem.r_block(to, w)
                for i, c in enumerate(mem.r_block(base + ((reg(0xC) >> 16 & 0xFFF) + j) * 160 + (reg(0xC) & 0xFFF), w)):
                    if c:
                        dot(base, x + i, y + j, c ^ old[i])
        elif cmd == 0x480082FA:
            for j in range(h):
                to = base + (y + j) * 160 + x
                for i, c in enumerate(page[to:to + w] if to + w <= SIZE else mem.r_block(to, w)):
                    dot(base, x + i, y + j, c | fg)
        elif cmd in (0x080082F0, 0x080482F0, 0x080482FA):
            bits = reg(0x40) | reg(0x44) << 32
            ox, oy = xy >> 13 & 7, xy >> 29
            if fg == bg and cmd == 0x080082F0 and not base:
                for row in range(y, y + h):
                    page[row * 160 + x:row * 160 + x + w] = bytes([fg]) * w
            else:
                for j in range(h):
                    line = bits >> (j + oy & 7) * 8 & 255
                    for i in range(w):
                        if line >> (7 - (i + ox & 7)) & 1:
                            to = base + (y + j) * 160 + x + i
                            dot(base, x + i, y + j, fg if cmd != 0x080482FA else fg | (page[to] if to < SIZE else mem.r8(to)))
                        elif cmd == 0x080082F0:
                            dot(base, x + i, y + j, bg)
        else:
            raise SystemExit('unknown GPU command %x' % cmd)
    mem.w16(GE + 0x0A, NONE)


mem.w16(REGS + 0x04, 0x1000)             # 16 free FIFO entries, idle
FEW = bool(os.environ.get('CITY_FEW'))
call('StreetMany', (2, not FEW), (4, PAL))
if mem.r_block(PAL, 64) != bytes(tone(i & 15) if FEW else many(i) for i in range(64)):
    raise SystemExit('wrong palette')
call('StreetInit')
mem.w16(GE + 0x0A, NONE)
cpu.set_instr_hook_callback(watch)
call('ArtTest', (4, 0x1F000000 + ART), (4, ART))
flags = cpu.r_reg(R.D0) & 0xFFFF
cpu.set_instr_hook_callback(None)
if flags != 0x1FF:
    raise SystemExit('ArtTest: %x' % flags)
cost = [call('ArtPage', (4, 0x1F000000 + ART + k * SIZE), (2, k), (4, PAL)) // 1000 for k in (0, 1)]
if len(sys.argv) > 4:
    flags = int(sys.argv[4], 0) & flags
cost.append(call('ArtRoad', (4, 0x1F000000 + ART + 2 * SIZE), (4, PAL), (2, flags & 64)) // 1000)
call('StreetRoad', (4, ART + 2 * SIZE))
call('StreetSoft', (2, flags), (4, ART), (4, ART + SIZE))
call('StreetKeep', (4, ART + 3 * SIZE + 160), (4, 0x1F000000))
mem.w16(GE + 0x0A, NONE)
REC = 2 * HEAD + SIZE                    # car, picture, car after a move
count, times, moves = len(views) // REC, [], []
part, parts = (int(k) for k in os.environ.get('EMU_PART', '0/1').split('/'))      # several at the same time
profile = len(sys.argv) > 3
for n in range(part, count, parts):
    v = views[n * REC:(n + 1) * REC]
    mem.w_block(CAR, v[:HEAD])
    page[:] = b'\xee' * SIZE
    mem.w16(GE + 0x0A, NONE)
    call('StreetMood', (2, n >> 1 & 1))
    call('StreetCamera', (2, n & 1))
    call('MQBegin', (4, 0))
    if not profile:
        cpu.set_instr_hook_callback(watch)
    times.append(call('StreetDraw', (4, CAR), (2, 1), (4, PAL), step=60 if profile else 5000) // 1000)
    call('MQEnd')
    if not profile:
        watch()
        cpu.set_instr_hook_callback(None)
    moves.append(call('CarMove', (4, CAR), (2, 5 if n < 64 else (17, 9, 16, 6)[n & 3]), (2, 3)) // 1000)
    if mem.r_block(CAR, HEAD) != v[HEAD + SIZE:]:
        raise SystemExit('view %d: CarMove differs' % n)
    if profile:
        continue
    if bytes(page) != v[HEAD:HEAD + SIZE]:
        bad = [k for k in range(SIZE) if page[k] != v[HEAD + k]]
        raise SystemExit('view %d: %d pixels differ, first %d,%d' % (n, len(bad), bad[0] % 160, bad[0] // 160))

# All angles of the own car one after the other, three times: from the kept picture or made again, the same.
if not profile:
    v, kept = bytearray(views[:HEAD]), {}
    view = int.from_bytes(v[12:16], 'big')
    for turn in range(3):
        for yaw in range(-60 + 4 * part, 61, 4 * parts):
            for brakes in (0, 1):
                v[8:12] = (view + yaw * 256 & 0x3FFFF).to_bytes(4, 'big')
                v[20] = brakes
                mem.w_block(CAR, bytes(v))
                page[:] = b'\xee' * SIZE
                mem.w16(GE + 0x0A, NONE)
                call('MQBegin', (4, 0))
                cpu.set_instr_hook_callback(watch)
                call('StreetDraw', (4, CAR), (2, 1), (4, PAL))
                call('MQEnd')
                watch()
                cpu.set_instr_hook_callback(None)
                if kept.setdefault((yaw, brakes), bytes(page)) != bytes(page):
                    raise SystemExit('own car at %d: another picture the next time' % yaw)
    made = mem.r16(base + sym['streetMade'])
if profile:
    print('kcycles: average %d, most %d, least %d' % (sum(times) / count, max(times), min(times)), '; CarMove %d; trees %s; engine %x' % (sum(moves) / count, cost, flags))
    print({f: round(c / count / 1000, 1) for f, c in prof.most_common(28)})
else:
    print('CityDrive, %d colours: part %d of %d: %d views, compiled 68000 code matches the C code; %d GPU fills; stack %d bytes; %d pictures of cars made' % (16 if FEW else 32, part + 1, parts, len(times), fills, deepest, made))
