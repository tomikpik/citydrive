#!/usr/bin/env python3
"""Starts a finished .prc as Palm OS does: with globals (the icon was tapped) and without (after a HotSync, a reset, a
change of the clock, for Find). Without globals any use of A5 is a crash on the device. CityDrive 2.1 had that error.
Arguments: X.prc [address of AppMain in part 2, hex]; run by "make emu-test-drive"."""
import struct
import sys

import machine68k as mk
from machine68k import Register as R

CODE, PART, RLOC, BLOCK, GLOBALS, SP, STOP, TRAP = 0x10000, 0x30000, 0x3C000, 0x3E000, 0x60000, 0x80000, 0x2000, 0x3000 + 47 * 16
prc = open(sys.argv[1], 'rb').read()
count = struct.unpack_from('>H', prc, 76)[0]
table = [struct.unpack_from('>4sHI', prc, 78 + 10 * k) for k in range(count)]
ends = [t[2] for t in table[1:]] + [len(prc)]
part = {(t[0].decode(), t[1]): prc[t[2]:e] for t, e in zip(table, ends)}
above, below = struct.unpack_from('>II', part['code', 0])


def unpack():
    """data 0, as the Palm fills the globals before the start"""
    d, world, p = part['data', 0], bytearray(below + above), 4
    for _ in range(3):
        at = struct.unpack_from('>i', d, p)[0] + below
        p += 4
        while d[p]:
            c = d[p]
            p += 1
            if c >= 0x80:
                piece = d[p:p + c - 0x7F]
                p += len(piece)
            elif c >= 0x40:
                piece = bytes(c - 0x3F)
            elif c >= 0x20:
                piece = d[p:p + 1] * (c - 0x1E)
                p += 1
            elif c >= 0x10:
                piece = b'\xff' * (c - 0x0F)
            else:
                raise SystemExit('data 0: code %d is not known here' % c)
            world[at:at + len(piece)] = piece
            at += len(piece)
        p += 1
    return world


def start(cmd, flags):
    """Runs from the first instruction to the end or to the first call out of the program itself; returns what was called."""
    m = mk.Machine(mk.CPUType.M68000, 1024)
    cpu, mem, wild, calls = m.cpu, m.mem, [], []
    mem.set_invalid_func(lambda mode, width, addr: wild.append('address %x at %x' % (addr, cpu.r_pc())))

    def trace(mode, width, addr, value=0):
        if width and addr & 1:
            wild.append('odd address %x at %x' % (addr, cpu.r_pc()))
        return 0
    for v in range(2, 48):
        mem.w32(v * 4, 0x3000 + v * 16)
        mem.w16(0x3000 + v * 16, 0x60FE)
    mem.w16(STOP, 0x60FE)
    where = {('code', 1): CODE, ('code', 2): PART, ('rloc', 0): RLOC}
    for key, at in where.items():
        mem.w_block(at, part.get(key, b''))
    world = flags & 4
    if world:
        mem.w_block(GLOBALS, bytes(unpack()))
    mem.w_block(BLOCK, struct.pack('>HIH', cmd, BLOCK + 64, flags) + bytes(120))
    mem.w32(SP, STOP)
    for r in (R.D3, R.D4, R.D5, R.D6, R.D7, R.A2, R.A3, R.A4):
        cpu.w_reg(r, 0x00E00000)
    cpu.w_sr(0x2700)
    cpu.w_reg(R.A5, GLOBALS + below if world else 0x00F00000)
    cpu.w_reg(R.A7, SP)
    cpu.w_pc(CODE)
    mem.set_trace_mode(True)
    mem.set_trace_func(trace)
    for _ in range(20000):
        cpu.execute(100)
        pc = cpu.r_pc()
        if wild:
            return calls, 'crash: ' + wild[0], mem
        if pc == STOP:
            return calls, 'end', mem
        if pc == TRAP:
            sp = cpu.r_reg(R.A7)
            sr, back = mem.r16(sp), mem.r32(sp + 2)
            call, a = mem.r16(back), sp + 6
            calls.append(call)
            if call == 0xA08F:                       # SysAppStartup
                mem.w32(mem.r32(a), BLOCK)
                cpu.w_reg(R.D0, 0)
            elif call == 0xA060:                     # DmGet1Resource; the address serves as the handle
                key = (mem.r_block(a, 4).decode('latin1'), mem.r16(a + 4))
                cpu.w_reg(R.A0, where[key] if key in part and key in where else 0)
            elif call == 0xA021:                     # MemHandleLock
                cpu.w_reg(R.A0, mem.r32(a))
            elif call == 0xA27B:                     # FtrGet, asked by the start code for a debugger: there is none
                cpu.w_reg(R.D0, 1)
            elif call not in (0xA022, 0xA061, 0xA090):
                return calls, 'part %d, %x' % ((2, back - 2 - PART) if back >= PART else (1, back - 2 - CODE)), mem
            cpu.w_reg(R.A7, a)
            cpu.w_sr(sr)
            cpu.w_pc(back + 2)
        elif 0x3000 <= pc < 0x3300:
            return calls, 'crash: exception %d' % ((pc - 0x3000) // 16), mem
    return calls, 'no end', mem


bad = 0
for cmd in list(range(0 if len(sys.argv) > 2 else 1, 10)) + [0x8000]:
    calls, how, _ = start(cmd, 0)
    if how != 'end' or calls != [0xA08F, 0xA090]:
        bad += 1
        print('launch code %d without globals: %s, calls %s' % (cmd, how, ' '.join('%x' % c for c in calls)))
if bad:
    raise SystemExit('%s: %d launch codes without globals are wrong' % (sys.argv[1], bad))
calls, how, mem = start(0, 0x8E)
if len(sys.argv) > 2:
    first = int(sys.argv[2], 16)
    if not how.startswith('part 2, ') or not first <= int(how[8:], 16) < first + 64:
        raise SystemExit('%s: normal start: %s, AppMain is at %x' % (sys.argv[1], how, first))
    # The words of the globals that hold addresses: "rloc" has a chain for the globals and one for each part of the program.
    raw, chains, p = unpack(), 0, 0
    after, want, table = mem.r_block(GLOBALS, len(raw)), bytearray(raw), part['rloc', 0]
    for to in (GLOBALS, CODE, PART):
        at = struct.unpack_from('>h', table, p)[0]
        p += 2
        while at >= 0:
            after_, low = struct.unpack_from('>hH', raw, at)
            struct.pack_into('>I', want, at, to + low)
            at, chains = after_, chains + 1
    if not chains:
        raise SystemExit('no addresses to correct?')
    parts = after.find(struct.pack('>II', CODE, PART))       # where the program keeps the addresses of its parts
    if parts < 0 or any(want[parts:parts + 8]):
        raise SystemExit('%s: addresses of the parts are wrong' % sys.argv[1])
    want[parts:parts + 8] = after[parts:parts + 8]
    differ = [k for k in range(len(want)) if want[k] != after[k]]
    if differ:
        raise SystemExit('%s: %d wrong bytes in the globals, first at %x' % (sys.argv[1], len(differ), differ[0]))
    how += ', %d addresses right' % chains
elif how.startswith('crash') or how == 'no end':
    raise SystemExit('%s: normal start: %s' % (sys.argv[1], how))
print('%s: launch codes 1 to 9 without globals end at once; normal start reaches %s' % (sys.argv[1].split('/')[-1], how))
