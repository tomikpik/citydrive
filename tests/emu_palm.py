#!/usr/bin/env python3
"""Runs a finished CityDrive.prc from the tap on its icon to the end on a pretended Palm m130: the compiled code of both
parts, the calls of Palm OS answered here, the drawing engine of the display chip, the timer. The player goes through the
menu, drives, walks, looks at the hidden options, drives again and leaves. The sound unit of the processor takes samples
and interrupts the program for new ones, as does the tick; with SOUND=edge it asks only once. Fails for a jump outside the program, an access
outside the memory of the program, an odd address, a write into the storage memory, a call of Palm OS not known here, or
memory that is not given back. Arguments: X.prc [picture.png folder]; run by "make emu-test-drive"."""
import os
import re
import struct
import sys
import time

import machine68k as mk
from machine68k import Register as R
from tones import many, tone

VRAM, REGS, SCREEN, PAGE = 0, 0x40000, 0xC800, 25600           # the chip lies at 0x1F000000; 24 address lines
VECTORS, TRAP, STOP, STACK, SP = 0x50000, 0x51000, 0x52000, 0x5E000, 0x60000      # 8 KB; the program asks for 4
HEAP, HEAP_END, STORE, STORE_END, WORLD = 0x100000, 0x140000, 0x200000, 0x800000, 0x80000
prc = open(sys.argv[1], 'rb').read()
count = struct.unpack_from('>H', prc, 76)[0]
entry = [struct.unpack_from('>4sHI', prc, 78 + 10 * k) for k in range(count)]
part = {(t[0].decode(), t[1]): prc[t[2]:e] for t, e in zip(entry, [t[2] for t in entry[1:]] + [len(prc)])}
above, below = struct.unpack_from('>II', part['code', 0])
m = mk.Machine(mk.CPUType.M68010, 16384)
cpu, mem = m.cpu, m.mem
start = time.time()


class Wrong(Exception):
    pass


def fail(text):
    raise Wrong(text)


# ---- memory: resources in the storage, everything at an address that is only even ----
at, where, store = STORE + 2, {}, {}                            # store: start -> size
for key, data in part.items():
    mem.w_block(at, data)
    where[key], store[at] = at, len(data)
    at += (len(data) + 63 & ~63)
heap, free_heap, locks, taken = {}, HEAP, {}, {}


def new(size, storage=False):
    global at, free_heap
    if storage:
        a, at = at, at + (size + 63 & ~63)
        store[a] = size
        if at > STORE_END:
            fail('storage of the test is full')
        return a
    a, free_heap = free_heap, free_heap + (size + 31 & ~15)
    if free_heap > HEAP_END:
        fail('dynamic heap is full')
    mem.w_block(a, b'\xa5' * size)
    heap[a] = size
    return a


def unpack():
    d, world, p = part['data', 0], bytearray(below + above), 4
    for _ in range(3):
        to = struct.unpack_from('>i', d, p)[0] + below
        p += 4
        while d[p]:
            c = d[p]
            p += 1
            n = c - 0x7F if c >= 0x80 else c - 0x3F if c >= 0x40 else c - 0x1E if c >= 0x20 else c - 0x0F
            piece = d[p:p + n] if c >= 0x80 else bytes(n) if c >= 0x40 else d[p:p + 1] * n if c >= 0x20 else b'\xff' * n
            p += n if c >= 0x80 else 1 if 0x20 <= c < 0x40 else 0
            if c < 0x10:
                fail('data 0: unknown code')
            world[to:to + n] = piece
            to += n
        p += 1
    return bytes(world)


mem.w_block(WORLD, unpack())
CODE = [(where['code', n], where['code', n] + len(part['code', n])) for n in (1, 2) if ('code', n) in part]
REG = {0xFFF200: 0x0C00, 0xFFF600: 0x0033, 0xFFF604: 0xD7E4, 0xFFF608: 0}
for a, v in REG.items():
    mem.w16(a, v)
# ---- the sound unit 1 with its five samples, the interrupts of level 6, the ports ----
IVR, IMR, ISR, PORTS, PWMC, PWMS, PWMP, TICK, VECTOR = 0xFFF300, 0xFFF304, 0xFFF30F, 0xFFF400, 0xFFF500, 0xFFF502, 0xFFF504, 0x53020, 0x46 * 4
INSIDE = [(IVR, IVR + 1), (IMR, IMR + 4), (ISR, ISR + 1), (PORTS, PORTS + 0x50), (PWMC, PWMC + 6), (0xFFF510, 0xFFF514), (0xFFF003, 0xFFF004)]
AMPLIFIER = [(PORTS + 0x0B, 0x80), (PORTS + 0x41, 0x08)]            # what a tone changes here: function of B7, data of K3
EDGE = os.environ.get('SOUND') == 'edge'
mem.w8(IVR, 0x40)
mem.w32(IMR, 0x00FFFFFD)
for k in range(0, 0x50, 8):
    mem.w_block(PORTS + k, bytes((0x3C, 0x55, 0xFF, 0x9F)))
mem.w16(TICK, 0x4E73)                                             # the tick of Palm OS: rte
song = b''.join(part['wave', 1000 + k] for k in part['song', 1001])
effects = part['song', 1002]
BAR, starts = len(part['wave', 1000]), []
for name in ('BUMP', 'CRASH', 'THUD', 'CLICK'):
    starts.append(tuple(map(int, re.search(r'#define %s (\d+),(\d+)' % name, open('src/song.h').read()).groups())))
hooked, armed, back_there, tick_now, ticks_seen, tone_end = TICK, False, None, False, 0, 0
fifo, asks, next_sample, place_in_song, can_be, bangs, streamed, late, tones, starts_of_sound = [], False, 0, 0, {None}, 0, 0, 0, 0, 0
LONG = 2400                                                       # instructions the tick of Palm OS lasts: 0.4 ms


def period():
    c = mem.r16(PWMC)
    clock = 66.32e6 / (1 if not mem.r16(0xFFF200) & 0xA0 else 2)
    return 6e6 * ((c >> 8 & 127) + 1) * (2 << (c & 3)) * 256 * (1 << (c >> 2 & 3)) / clock


def amplifier(on):
    for a, b in AMPLIFIER:
        v = mem.r8(a)
        mem.w8(a, v & ~b if on == (a & 3 == 3) else v | b)


def sound(s):
    """SndDoCmd: a tone switches the amplifier on until it ends"""
    global tone_end, tones
    s.l()
    c = s.l()
    if mem.r16(PWMC) & 0x40:
        fail('Palm OS is asked for a tone while the samples play')
    if mem.r8(c) == 3:
        if not 20 < mem.r32(c + 2) < 4000 or mem.r16(c + 8) > 64:
            fail('SndDoCmd: %d hertz, loudness %d' % (mem.r32(c + 2), mem.r16(c + 8)))
        amplifier(True)
        mem.w16(PWMC, 0x0011)
        tone_end, tones = steps + mem.r16(c + 6) * 6000, tones + 1
    elif mem.r8(c) == 4:
        tone_end = 1
    else:
        fail('SndDoCmd: unknown command')
    if tone_end == 1:
        silent()
    return 0


def silent():
    global tone_end
    tone_end = 0
    amplifier(False)
    mem.w16(PWMC, 0x0020)


def unit(mode, width, a, value):
    """the program reads or writes a register of the sound"""
    global asks, next_sample, armed, back_there, can_be, place_in_song, bangs, streamed, late, fifo, starts_of_sound
    if a == IVR:                                                  # what follows is the address of the interrupt, until it is written
        armed, back_there = True, mem.r32(VECTOR)
        mem.w32(VECTOR, hooked)
    elif a in (PWMC, PWMC + 1) and mode == 'R':                   # this function comes after the read
        asks = not EDGE and bool(mem.r16(PWMC) & 0x10) and len(fifo) <= 1
    elif a == PWMC:
        fifo, asks, next_sample = [], bool(value & 0x10), 0
        if value & 0x40:
            place_in_song, can_be, starts_of_sound = 0, {None}, starts_of_sound + 1
    elif a == PWMS + 1 and mode == 'W' and mem.r16(PWMC) & 0x50 == 0x50:
        if len(fifo) > 4:
            fail('no room for this sample')
        fifo.append(value & 255)
        music = song[place_in_song]
        after = set()
        for x in can_be:                                          # what can play now: only music, or an effect from here on
            if x is None and value & 255 == music:
                after.add(None)
            for at_, n in starts + ([x] if x else []):            # an effect can begin at any time
                if value & 255 == max(0, min(255, music + (effects[at_] ^ 128) - 128)):
                    after.add((at_ + 1, n - 1) if n > 1 else None)
        if not after:
            fail('wrong sample at %d of the song' % place_in_song)
        bangs += None in can_be and None not in after
        can_be, place_in_song, streamed = after, (place_in_song + 1) % len(song), streamed + 1
        next_sample = next_sample or steps + period()
    elif PWMS <= a < PWMP and mode == 'W' and mem.r16(PWMC) & 0x50 == 0x50:
        fail('samples come one by one')
    if PWMC <= a < PWMP:
        room()


def room():
    v = mem.r8(PWMC + 1)
    mem.w8(PWMC + 1, v | 0x20 if len(fifo) < 5 else v & ~0x20)


def sample():
    global next_sample, asks, late
    next_sample += period()
    if fifo:
        fifo.pop(0)
        room()
    else:
        late += 1
    if len(fifo) <= 1:
        asks = True
    if any(bool(mem.r8(a) & b) != (a & 3 != 3) for a, b in AMPLIFIER):
        fail('the amplifier is off while samples play')


def palm_os_tick():
    """Nothing else runs meanwhile, but the samples go on."""
    global tick_now, ticks_seen, steps
    tick_now, ticks_seen, steps = False, ticks_seen + 1, steps + LONG
    while next_sample and next_sample <= steps and mem.r16(PWMC) & 0x50 == 0x50:
        sample()


swap = lambda v: (v >> 8 | v << 8) & 0xFFFF
for o, v in ((0x38C, 0x40), (0x388, 1), (0x394, 1), (0x180, 0x38), (0x1B0, SCREEN), (0x1B8, 160), (4, 16), (0x228, 160)):
    mem.w16(REGS + o, swap(v))
for k in range(256):                                              # colours of Palm OS
    mem.w16(REGS + 0x800 + 4 * k, swap(k * 0x0404 & 0xFCFC))
mem.w_block(SCREEN, bytes(range(256)) * 100)
hidden = bytes((k * 7 + (k >> 8)) & 255 for k in range(0x40000 - 0))
mem.w_block(0, hidden[:SCREEN])
mem.w_block(SCREEN + PAGE, hidden[SCREEN + PAGE:])
before = mem.r_block(0, 0x40000)

# ---- the drawing engine ----
rects = 0
GRAINS = {0} | {f(2) ^ f(k) for f in (tone, many) for k in (14, 15)}              # see ArtRoad
JOIN, XOR, AND = 0x480082CA, 0x08008266, 0x480082C0
DIR = ((0, 1, 1), (1, 1, 1), (1, -1, 1), (0, -1, 1), (0, -1, -1), (1, -1, -1), (1, 1, -1), (0, 1, -1))


def reg(o):
    return swap(mem.r16(REGS + o + 2)) << 16 | swap(mem.r16(REGS + o))


def engine(place_):
    """Started by the write of the upper half of GE02."""
    global rects
    cmd, base, xy, size, src = reg(0x200), reg(0x22C) & 0xFFFFF, swap(place_ & 0xFFFF) << 16 | swap(place_ >> 16), reg(0x204), reg(0x20C)
    if not cmd:
        return
    rects += 1
    fg, bg = mem.r16(REGS + 0x248) >> 8, mem.r16(REGS + 0x24C) >> 8
    if cmd == 0x4C0084F0:
        first, end = reg(0x214), reg(0x218)
        steep, dx, dy = DIR[xy >> 29]
        x, y, major, minor, e = xy & 0xFFF, src & 0xFFF, xy >> 12 & 0x1FFFF, src >> 12 & 0x1FFFF, (size & 0x1FFFF) - 0x20000
        for _ in range(size >> 17 & 0xFFF):
            if first & 0x7FF <= x <= end & 0x7FF and first >> 16 & 0x3FF <= y <= end >> 16 & 0x3FF:
                mem.w8(base + y * 160 + x, fg)
            e += minor
            x, y = (x, y + dy) if steep else (x + dx, y)
            if e >= 0:
                e -= major
                x, y = (x + dx, y) if steep else (x, y + dy)
        return
    x, y, w, h = xy & 0xFFF, xy >> 16 & 0xFFF, size & 0xFFF, size >> 16 & 0xFFF
    to = base + y * 160 + x
    if not w or not h or x + w > 160 or to + (h - 1) * 160 + w > 0x40000:
        fail('rectangle outside the video memory: %x at %d,%d size %d,%d base %x' % (cmd, x, y, w, h, base))
    if cmd == 0x480082F0:
        line = bytes([fg]) * w
        for j in range(h):
            mem.w_block(to + j * 160, line)
    elif cmd == 0x480082FA:
        for j in range(h):
            mem.w_block(to + j * 160, bytes(c | fg for c in mem.r_block(to + j * 160, w)))
    elif cmd in (0x080082F0, 0x080482F0, 0x080482FA):
        bits, ox, oy = reg(0x240) | reg(0x244) << 32, xy >> 13 & 7, xy >> 29
        for j in range(h):
            row = bits >> (j + oy & 7) * 8 & 255
            old = mem.r_block(to + j * 160, w) if cmd != 0x080082F0 else bytes([bg]) * w
            mem.w_block(to + j * 160, bytes((fg | old[i] if cmd == 0x080482FA else fg) if row >> (7 - (i + ox & 7)) & 1 else old[i] for i in range(w)))
    elif cmd in (0x080182CC, 0x080082CC, XOR, JOIN, AND):
        of, key = base + (src >> 16 & 0xFFF) * 160 + (src & 0xFFF), mem.r16(REGS + 0x210) >> 8
        for j in range(h):
            new_, old = mem.r_block(of + j * 160, w), mem.r_block(to + j * 160, w)
            n, o = int.from_bytes(new_, 'big'), int.from_bytes(old, 'big')
            if cmd == XOR and w == 160:       # a line of the ground, and the row behind the last one: lines run on into it
                last = mem.r_block((of // 160 // 160 + 1) * 25600, 160)
                if (set(new_) | set(last)) - GRAINS:
                    fail('not a grain of the ground: %s, %s' % (bytes(new_[:16]).hex(), bytes(last[:16]).hex()))
            if cmd == 0x080082CC:
                line = bytes(new_)
            elif cmd == XOR:
                line = (n ^ o).to_bytes(w, 'big')
            elif cmd == 0x080182CC:
                line = bytes(b if a == key else a for a, b in zip(new_, old))
            else:
                mask = int.from_bytes(bytes([fg]) * w, 'big')
                line = (n & mask | (o & ~mask if cmd == JOIN else 0)).to_bytes(w, 'big')
            mem.w_block(to + j * 160, line)
    else:
        fail('unknown command of the engine: %x' % cmd)


# ---- the watch over every access and every instruction ----
problem = None
steps, flips, shown = 0, 0, SCREEN
LAST = [0, 0]


def allowed(a, write):
    if a < 0x40000 or 0x40000 <= a < 0x40C00:
        return True
    if STACK <= a < SP + 64 or WORLD <= a < WORLD + below + above:
        return True
    if HEAP <= a < HEAP_END:
        return any(s <= a < s + n for s, n in heap.items())
    if STORE <= a < STORE_END:
        return not write
    if any(s <= a < e for s, e in INSIDE):
        return True
    return a in REG and not write or a >= 0xFFF200 and a & ~1 in REG and not write or VECTORS <= a < VECTORS + 0x400 or a in (STOP, STOP + 2, TICK, TICK + 2)


def trace(mode, width, a, value=0):
    global problem, flips, armed, hooked, back_there
    a &= 0xFFFFFF
    if armed and a == VECTOR and width == 2:                       # low memory, not the video memory at the same address
        if mode == 'W':
            hooked, armed = value & 0xFFFFFF, False
        return 0
    if a >= 0xFFF300 and a < 0xFFF520:
        try:
            unit(mode, width, a, value)
        except Wrong as e:
            problem = problem or str(e)
    if a < 0x40000:
        if width and a & 1 and not problem:
            problem = 'odd address %x' % a
        return 0
    if 0x40000 <= a < 0x41000:
        if mode == 'W' and (a == REGS + 0x20A and width == 1 or a == REGS + 0x208 and width == 2):
            try:
                engine(value & 0xFFFFFFFF if width == 2 else mem.r16(REGS + 0x208) << 16 | value & 0xFFFF)
            except Wrong as e:
                problem = problem or str(e)
        elif a == REGS + 0x1B0 and mode == 'W':
            flips += 1
        elif a == REGS + 0x1F4 and mode == 'R':
            mem.w16(a, swap(steps % 50000 * 330 // 50000))
        return 0
    if a == 0xFFF608:
        mem.w16(a, steps % 60000 * 55269 // 60000)
        return 0
    if (width and a & 1 or not allowed(a, mode == 'W')) and not problem:
        problem = '%s of %d bytes at %x' % ('write' if mode == 'W' else 'read', 1 << width, a)
    return 0


def place(a):
    for k, (s, e) in enumerate(CODE):
        if s <= a < e:
            return 'part %d, %x' % (k + 1, a - s)
    return '%x, not in the program' % a


# ---- Palm OS ----
class Stack:
    """arguments of a call: words and long words as this compiler pushes them"""
    def __init__(self, a):
        self.a = a

    def w(self):
        self.a += 2
        return mem.r16(self.a - 2)

    def l(self):
        self.a += 4
        return mem.r32(self.a - 4)

    def s(self):
        return text(self.l())


def text(a):
    out = bytearray()
    while mem.r8(a):
        out.append(mem.r8(a))
        a += 1
        if len(out) > 20000:
            fail('text without an end')
    return out.decode('latin1')


def put(a, size, v):
    if a:
        if not allowed(a & 0xFFFFFF, True):
            fail('Palm OS is asked to write to %x' % a)
        (mem.w16 if size == 2 else mem.w32)(a & 0xFFFFFF, v)


features, prefs, forms = {}, {}, {}
databases, records, names = {}, {}, {}                            # id -> [name, creator, attributes, records]; handle -> size
bitmaps, windows = {}, {}
DISPLAY, FORM = new(64), new(64)
bitmaps[DISPLAY] = (160, 160, 0x1F000000 + SCREEN)
draw, handler, controls, said, calls, unused = DISPLAY, 0, {}, [], {}, set()
again = None


def printf(s):
    to, form, out, k = s.l(), s.s(), '', 0
    while k < len(form):
        if form[k] != '%':
            out += form[k]
            k += 1
            continue
        k += 1
        if form[k] == '%':
            out += '%'
            k += 1
            continue
        zero, width, long_ = form[k] == '0', 0, False
        while form[k].isdigit():
            width, k = width * 10 + int(form[k]), k + 1
        if form[k] == 'l':
            long_, k = True, k + 1
        c, k = form[k], k + 1
        if c == 's':
            v = s.s()
        else:
            v = s.l() if long_ else s.w()
            if c == 'd' and v >> (31 if long_ else 15):
                v -= 1 << (32 if long_ else 16)
            v = ('%0*X' % (8 if long_ else 4, v)) if c == 'x' else str(v) if c in 'du' else fail('format ' + form)
        out += v.rjust(width, '0' if zero else ' ')
    data = out.encode('latin1') + b'\0'
    check(to, len(data))
    mem.w_block(to, data)
    said.append(out)
    return len(out)


def check(a, n, write=True):
    a &= 0xFFFFFF
    if n and not (allowed(a, write) and allowed(a + n - 1, write)):
        fail('Palm OS is given a wrong address: %x, %d bytes' % (a, n))


def feature(s):
    creator, n, to = s.l(), s.w(), s.l()
    v = {(0x7073_7973, 2): 0x00030001, (0x7073_7973, 20): 0x70616C6D, (0x7073_7973, 21): 0x68626273}.get((creator, n), features.get((creator, n)))
    if v is None:
        return 1
    put(to, 4, v)
    return 0


def feature_new(s):
    creator, n, size, to = s.l(), s.w(), s.l(), s.l()
    a = new(size, True)
    features[creator, n] = a
    put(to, 4, a)
    return 0


def feature_free(s):
    a = features.pop((s.l(), s.w()), None)
    if a is None:
        fail('FtrPtrFree of nothing')
    del store[a]
    return 0


def give(s):
    a = s.l()
    if a not in heap:
        fail('memory freed twice or never taken: %x' % a)
    del heap[a]
    return 0


def lock(s):
    h = s.l()
    if h not in store:
        fail('MemHandleLock of %x' % h)
    locks[h] = locks.get(h, 0) + 1
    return h


def unlock(s):
    h = s.l()
    locks[h] = locks.get(h, 0) - 1
    if locks[h] < 0:
        fail('unlocked more often than locked')
    return 0


def resource(s):
    k, n = struct.pack('>I', s.l()).decode('latin1'), s.w()
    a = where.get((k, n), 0)
    if a:
        taken[a] = 1                                                # a mark, not a count
    return a


def release(s):
    a = s.l()
    if not taken.get(a):
        fail('resource given back twice')
    taken[a] = 0
    return 0


def write(s):
    to, offset, of, n = s.l(), s.l(), s.l(), s.l()
    if to not in store or offset + n > store[to]:
        fail('DmWrite of %d bytes at %d outside its record' % (n, offset))
    check(of, n, False)
    mem.w_block(to + offset, bytes(mem.r_block(of & 0xFFFFFF, n)))
    return 0


def move(s):
    to, of, n = s.l(), s.l(), s.l()
    check(to, n)
    mem.w_block(to & 0xFFFFFF, bytes(mem.r_block(of & 0xFFFFFF, n)))
    return 0


def set_(s):
    to, n, v = s.l(), s.l(), s.w()
    check(to, n)
    mem.w_block(to & 0xFFFFFF, bytes([v >> 8]) * n)                # a byte lies in the upper half of its word
    return 0


def ints_off(s):
    old = cpu.r_sr()
    cpu.w_sr(old | 0x700)
    return old


def ints_back(s):
    cpu.w_sr(s.w())
    return 0


def fill(s):
    to, offset, n, v = s.l(), s.l(), s.l(), s.w()
    if to not in store or offset + n > store[to]:
        fail('DmSet outside its record')
    mem.w_block(to + offset, bytes([v >> 8 or v & 255]) * n)
    return 0


def create(s):
    s.w()
    databases[len(databases) + 0x1001] = [s.s(), s.l(), 0, []]
    return 0


def info(s):
    s.w()
    d, name, attributes = databases[s.l()], s.l(), s.l()
    put(attributes, 2, d[2])
    for _ in range(8):                                              # version, dates, blocks, type
        s.l()
    put(s.l(), 4, d[1])
    return 0


def set_info(s):
    s.w()
    d, _, attributes = databases[s.l()], s.l(), s.l()
    if attributes:
        d[2] = mem.r16(attributes)
    return 0


def record_new(s):
    db, to, size = s.l(), s.l(), s.l()
    a = new(size, True)
    databases[db][3].append(a)
    put(to, 2, len(databases[db][3]) - 1)
    return a


def record_size(s):
    db, n, size = s.l(), s.w(), s.l()
    old = databases[db][3][n]
    a = new(size, True)
    mem.w_block(a, bytes(mem.r_block(old, min(size, store.pop(old)))))
    databases[db][3][n] = a
    return a


def record(s):
    db, n = s.l(), s.w()
    return databases[db][3][n]


def bitmap(s):
    w, h, depth, _, error = s.w(), s.w(), s.w(), s.l(), s.l()
    a = new(16 + w * h)
    bitmaps[a] = (w, h, a + 16)
    put(error, 2, 0)
    return a


def sizes(s):
    b, w, h, row = bitmaps[s.l()], s.l(), s.l(), s.l()
    put(w, 2, b[0]), put(h, 2, b[1]), put(row, 2, b[0])
    return 0


def window(s):
    b, error = s.l(), s.l()
    a = new(40)
    windows[a] = b
    put(error, 2, 0)
    return a


def draw_into(s):
    global draw
    old, draw = draw, s.l()
    if draw != DISPLAY and draw not in windows:
        fail('WinSetDrawWindow(%x)' % draw)
    return old


def erase(s):
    check(s.l(), 8, False)
    if draw in windows:
        b = bitmaps[windows[draw]]
        mem.w_block(b[2], bytes(b[0] * b[1]))
    return 0


def letters(s):
    global words
    a, n, x, y = s.l(), s.w(), s.w(), s.w()
    said.append(bytes(mem.r_block(a, n)).decode('latin1'))
    if draw in windows:
        b = bitmaps[windows[draw]]
        for k in range(n):                                          # a small box for each letter
            for j in range(2, 9):
                for i in range(4):
                    if 0 <= x + 5 * k + i < b[0]:
                        mem.w8(b[2] + (y + j) * b[0] + x + 5 * k + i, 255)
    return 0


def rectangle(s):
    to, v = s.l(), [s.w() for _ in range(4)]
    check(to, 8)
    mem.w_block(to, struct.pack('>4H', *v))
    return 0


def copy(s):
    to, data = s.l(), s.s().encode('latin1') + b'\0'
    check(to, len(data))
    mem.w_block(to, data)
    return to


def preferences(s):
    creator, n, to, size = s.l(), s.w(), s.l(), s.l()
    if (creator, n) not in prefs:
        return 0xFFFF
    version, data = prefs[creator, n]
    mem.w_block(to, data[:mem.r16(size)])
    put(size, 2, len(data))
    return version


def keep(s):
    creator, n, version, of, size = s.l(), s.w(), s.w(), s.l(), s.w()
    prefs[creator, n] = (version, bytes(mem.r_block(of, size)))
    return 0


def date(s):
    s.l()
    mem.w_block(s.l(), struct.pack('>7H', 30, 45, 20, 29, 12, 2026, 2))
    return 0


# What the player does: at the n-th question for an event: pen or key or button, and the keys held from then on.
GAS, PHONE, LEFT, RIGHT, UP, DOWN, FINAL = 8, 16, 32, 64, 2, 4, 100
PEN_MOVE, PEN, PEN_UP, CONTROL, UPDATE, LEAVE, KEY = 3, 1, 2, 9, 26, 22, 4
script = [(None, 0)] * 2 + [((PEN, 151, 100), 0), ((PEN_UP, 151, 100), 0)] + [(None, 0)] * 2 + [((PEN, 30, 148), 0), ((PEN_UP, 30, 148), 0), ((PEN, 56, 148), 0), ((PEN_UP, 56, 148), 0)] + [(None, 0)] * 4 + [((PEN, 56, 148), 0), ((PEN_UP, 56, 148), 0), ((PEN, 145, 148), 0), ((PEN, 145, 148), 0), (None, LEFT), (None, 0)]
# the map: tilt it, pull it, come closer, move and tilt it with the buttons, back
script += [((PEN, 145, 125), 0), ((PEN_UP, 145, 125), 0), (None, 0), ((PEN, 150, 148), 0), ((PEN_UP, 150, 148), 0), (None, 0), (None, 0), ((PEN, 80, 60), 0), ((PEN_MOVE, 70, 66), 0), ((PEN_MOVE, 40, 90), 0), (None, 0)]
script += [((PEN_UP, 40, 90), 0), ((PEN, 125, 148), 0), ((PEN_UP, 125, 148), 0), (None, 0), (None, RIGHT), (None, GAS), (None, DOWN), (None, 0), ((PEN, 12, 148), 0), ((PEN_UP, 12, 148), 0)]
# from the street up to the map, a look around, and down again
FLY = [((PEN, 150, 150), 0), ((PEN_UP, 150, 150), 0), (None, RIGHT), (None, 0), ((PEN, 12, 148), 0), ((PEN_UP, 12, 148), 0)]
script += [((PEN, 95, 148), 0), ((PEN_UP, 95, 148), 0)] + [(None, GAS)] * 4 + [(None, GAS | RIGHT)] * 2 + [(None, PHONE)] * 5 + FLY + [(None, 0), (None, UP), (None, 0), (None, GAS), (None, GAS | LEFT), (None, 0), (None, UP), (None, 0), (None, GAS)]
script += [((PEN, 80, 60), 0), (None, 0), ((PEN, 150, 6), 0)]
script += [((UPDATE,), 0), ((CONTROL, 1002), 0), ((CONTROL, 1001), 0)]
script += [(None, 0), (None, GAS), (None, GAS), (None, GAS), ((LEAVE,), 0)]
asked, held, shots = 0, 0, []


def event(s):
    global asked, held
    to, wait = s.l(), s.l()
    if asked >= len(script):
        fail('the program does not end')
    what, held = script[asked]
    if len(sys.argv) > 2:
        picture(asked)
    asked += 1
    e = struct.pack('>HBBhh', what[0] if what else 0, 0, 0, *(what[1:] if what and what[0] in (PEN, PEN_UP, PEN_MOVE) else (0, 0)))
    e += struct.pack('>H', what[1] if what and what[0] == CONTROL else 0) + bytes(14)
    check(to, 24)
    mem.w_block(to, e)
    return 0


def set_handler(s):
    global handler
    s.l()
    handler = s.l()
    return 0


def dispatch(s):
    global again
    again = (handler, s.l())
    return 0


def control(s):
    f, n, v = s.l(), s.w(), s.w()
    controls[n] = v
    return 0


POINTER = {0xA013, 0xA021, 0xA049, 0xA055, 0xA05B, 0xA05C, 0xA05D, 0xA05F, 0xA060, 0xA0C5, 0xA16F, 0xA173, 0xA1FD, 0xA200, 0xA376, 0xA3A2, 0xA3DD, 0xA3E4}
BLOCK = new(32)
mem.w_block(BLOCK, struct.pack('>HIH', 0, 0, 0x8E))


def startup(s):
    put(s.l(), 4, BLOCK)
    return 0


CALLS = {
    0xA08F: startup, 0xA090: lambda s: 0, 0xA27B: feature, 0xA35A: feature_new, 0xA35B: feature_free,
    0xA012: give, 0xA013: lambda s: new(s.l()), 0xA021: lock, 0xA022: unlock, 0xA02D: lambda s: store[s.l()],
    0xA05F: resource, 0xA060: resource, 0xA061: release, 0xA076: write, 0xA07E: fill,
    0xA041: create, 0xA045: lambda s: (s.w(), next((k for n in [s.s()] for k, d in databases.items() if d[0] == n), 0))[1], 0xA046: info, 0xA047: set_info,
    0xA049: lambda s: (s.w(), s.l())[1], 0xA04A: lambda s: 0, 0xA04F: lambda s: len(databases[s.l()][3]), 0xA055: record_new, 0xA05D: record_size,
    0xA05B: record, 0xA05C: record, 0xA05E: lambda s: 0, 0xA0A9: lambda s: 0, 0xA1BF: lambda s: 0,
    0xA0C5: copy, 0xA0C7: lambda s: len(s.s()), 0xA0F5: lambda s: 0xE1000000, 0xA0F7: lambda s: 5000 + steps // 60000, 0xA0FC: date,
    0xA11D: event, 0xA12C: lambda s: 0, 0xA125: lambda s: 0, 0xA130: lambda s: 0, 0xA164: lambda s: 0, 0xA16B: lambda s: 5 * (s.l(), s.w())[1],
    0xA16F: lambda s: FORM, 0xA171: lambda s: 0, 0xA173: lambda s: FORM, 0xA174: lambda s: 0, 0xA180: lambda s: (s.l(), s.w())[1] - 1000,
    0xA188: lambda s: controls.get((s.l(), s.w())[1], 0), 0xA189: control, 0xA19F: set_handler, 0xA1A0: dispatch, 0xA1A1: lambda s: 0,
    0xA1C4: rectangle, 0xA1F8: lambda s: (windows.pop(s.l()), 0)[1] if s.a and mem.r32(s.a) in windows and heap.pop(mem.r32(s.a)) else fail('WinDeleteWindow'),
    0xA1FD: draw_into, 0xA200: lambda s: DISPLAY, 0xA219: erase, 0xA220: letters, 0xA233: sound, 0xA0A5: ints_off, 0xA0A6: ints_back, 0xA026: move, 0xA027: set_, 0xA234: lambda s: 0,
    0xA2A2: lambda s: held, 0xA2CF: lambda s: 0xFFFFFFFF, 0xA2D1: lambda s: 40, 0xA2D3: preferences, 0xA2D4: keep, 0xA2DE: printf, 0xA2E9: lambda s: 100,
    0xA376: lambda s: bitmaps[s.l()][2], 0xA3A2: lambda s: (lambda w: DISPLAY if w == DISPLAY else windows[w])(s.l()),
    0xA3DD: bitmap, 0xA3DE: give, 0xA3E4: window, 0xA44E: sizes, 0xA39E: lambda s: 0,
}


def picture(n):
    """What the display shows, as a small ppm picture."""
    a = reg(0x1B0) & 0x3FFFF
    pal = [reg(0x800 + 4 * k) for k in range(256)]
    data = b''.join(bytes((pal[c] & 255, pal[c] >> 8 & 255, pal[c] >> 16 & 255)) for c in mem.r_block(a, PAGE))
    open('%s/%02d.ppm' % (sys.argv[2], n), 'wb').write(b'P6 160 160 255\n' + data)


lowest, trail, next_tick = SP, [], [60000]


def hook(*_):
    global steps, lowest, problem, again, back_there, tick_now, ticks_seen
    steps += 1
    if problem:
        m.abort_execute()
        return
    if back_there is not None and not armed:
        mem.w32(VECTOR, back_there)
        back_there = None
    pc = cpu.r_pc()
    if steps >= next_tick[0]:
        next_tick[0], tick_now = (steps // 60000 + 1) * 60000, True
        if tone_end and steps > tone_end:
            silent()
    if next_sample and steps >= next_sample and mem.r16(PWMC) & 0x50 == 0x50:
        try:
            sample()
        except Wrong as e:
            problem = problem or str(e)
    mem.w8(ISR, (0x80 if asks and not mem.r8(IMR + 3) & 0x80 else 0) | (2 if tick_now else 0))
    if (tick_now or asks and mem.r16(PWMC) & 0x40 and not mem.r8(IMR + 3) & 0x80) and pc not in (TRAP, STOP, RETURN, TICK) and (cpu.r_sr() >> 8 & 7) < 6:
        sp = cpu.r_reg(R.A7) - 8                                      # an interrupt of level 6
        mem.w16(sp, cpu.r_sr())
        mem.w32(sp + 2, pc)
        mem.w16(sp + 6, VECTOR)
        cpu.w_reg(R.A7, sp)
        cpu.w_sr(cpu.r_sr() & 0xF8FF | 0x600)
        cpu.w_pc(hooked)
        lowest = min(lowest, sp)
        if hooked == TICK:                                            # its first instruction runs without this function
            palm_os_tick()
        return
    if pc == TICK:
        palm_os_tick()
        return
    if HEAP <= pc < HEAP_END and hooked != TICK and hooked <= pc < hooked + heap.get(hooked, 0):
        return
    if CODE[0][0] <= pc < CODE[0][1] or CODE[-1][0] <= pc < CODE[-1][1]:
        LAST[0] = pc
        return
    if pc == TRAP:
        sp = cpu.r_reg(R.A7)
        back = mem.r32(sp + 2)
        number = mem.r16(back)
        lowest = min(lowest, sp)
        calls[number] = calls.get(number, 0) + 1
        try:
            if number not in CALLS:
                fail('call %x of Palm OS is not known here' % number)
            v = CALLS[number](Stack(sp + 8))
        except Exception as e:
            problem = 'call %x at %s: %s %s' % (number, place(back - 2), type(e).__name__, e)
            return
        for r in (R.D1, R.D2, R.A0, R.A1):                             # Palm OS keeps none of them
            cpu.w_reg(r, 0xDEAD0001)
        cpu.w_reg(R.D0, 0xDEAD0001 if number in POINTER else v & 0xFFFFFFFF)
        if number in POINTER:
            cpu.w_reg(R.A0, v)
        cpu.w_reg(R.A7, sp + 8)
        cpu.w_pc(back + 2)
        if again:                                                    # the program's own function handles the event
            (to, e), again = again, None
            mem.w32(sp + 4, e)
            mem.w32(sp, back + 2)
            cpu.w_reg(R.A7, sp)
            back_to[0] = (back + 2, sp + 8)
            mem.w32(sp, RETURN)
            cpu.w_pc(to)
    elif pc == RETURN:
        to, sp = back_to[0]
        cpu.w_reg(R.A7, sp)
        cpu.w_pc(to)
    elif pc != STOP:
        problem = 'jump to %s' % (place(pc) if not VECTORS <= pc < STOP else 'exception %d' % ((pc - VECTORS - 0x400) // 16))


RETURN, back_to = 0x53000, [None]
for a in (TRAP, STOP, RETURN):
    mem.w16(a, 0x60FE)
for v in range(2, 64):
    mem.w32(VECTORS + 4 * v, VECTORS + 0x400 + 16 * v)
    mem.w16(VECTORS + 0x400 + 16 * v, 0x60FE)
mem.w32(VECTORS + 4 * 47, TRAP)
mem.w_block(STACK, b'\xa5' * (SP - STACK))
mem.w32(SP, STOP)
cpu.w_reg(R.VBR, VECTORS)
cpu.w_sr(0x2000)
cpu.w_reg(R.A5, WORLD + below)
cpu.w_reg(R.A7, SP)
cpu.w_pc(where['code', 1])
owned = set(heap)
mem.set_trace_mode(True)
mem.set_trace_func(trace)
cpu.set_instr_hook_callback(hook)
while not problem and cpu.r_pc() != STOP:
    cpu.execute(20000)
    if time.time() - start > 100:
        problem = 'takes too long'
name = sys.argv[1].split('/')[-1]
log = '\n'.join(text(a) for d in databases.values() for a in d[3] if mem.r8(a) in b'12' and store[a] < 9000)
if problem:
    print('last texts: %s' % said[-4:])
    raise SystemExit('%s: %s; last instruction %s; after %d questions for events, %d flips' % (name, problem, place(LAST[0]), asked, flips))
deep = SP - STACK - next(k for k, b in enumerate(mem.r_block(STACK, SP - STACK)) if b != 0xA5)
wrong = []
if hooked != TICK or not mem.r8(IMR + 3) & 0x80 or mem.r16(PWMC) & 0x50:
    wrong.append('the sound still runs')
if starts_of_sound < 3 or not bangs or not tones or late or streamed < BAR:
    wrong.append('sound: %d starts, %d effects, %d tones, %d samples late, %d samples' % (starts_of_sound, bangs, tones, late, streamed))
if set(heap) != owned:
    wrong.append('%d pieces of memory not given back' % len(set(heap) - owned))
if any(locks.values()) or any(taken.values()):
    wrong.append('resources still locked: %s' % [k for k, a in where.items() if locks.get(a) or taken.get(a)])
if features or windows:
    wrong.append('features %s, windows %s left' % (features, windows))
if reg(0x1B0) & 0x3FFFF != SCREEN:
    wrong.append('the display does not show the page of Palm OS')
after = mem.r_block(0, 0x40000)
changed = [k for k in range(0, 0x40000, 160) if after[k:k + 160] != before[k:k + 160] and not SCREEN <= k < SCREEN + PAGE]
if changed:
    wrong.append('video memory not as before: %d lines, first at %x' % (len(changed), changed[0]))
if asked != len(script):
    wrong.append('ended after %d of %d events' % (asked, len(script)))
if deep > 3000:
    wrong.append('stack %d bytes' % deep)
if '--log' in sys.argv:
    print(log)
if log.count('CityDrive ') != 2 or 'out 1, in 1' not in log or 'engine 01FF' not in log or 'colours 32' not in log or 'map: 1' not in log:
    wrong.append('unexpected log:\n' + log)
if any(int(v) > 999999 for v in re.findall(r'slowest (\d+) us', log)):
    wrong.append('impossible times in the log:\n' + log)
rates = [tuple(map(int, x)) for x in re.findall(r'sound (\d+) a second, lowest \d+, stopped (\d+)', log)]
if len(rates) != 2 or any(not 7900 < a < 8300 or b for a, b in rates) or 'ports 0B80 4108 0000 0000' not in log:
    wrong.append('unexpected sound %s in the log:\n%s' % (rates, log))
if wrong:
    raise SystemExit('%s: %s' % (name, '; '.join(wrong)))
print('%s from the icon to the end on a pretended Palm: %d pictures, %d drawings, %d calls of Palm OS of %d kinds, stack %d bytes, all given back; %d samples of sound, %d effects; %d s'
      % (name, flips, rects, sum(calls.values()), len(calls), deep, streamed, bangs, time.time() - start))
