#!/usr/bin/env python3
"""The compiled 68000 code that paints the menu of CityDrive (title.c, in the second part of the program)
against the same in Python. Arguments: build/host/drv; run by "make emu-test-drive"."""
import struct
import sys

prefix = sys.argv[1]
sys.argv = ['x', prefix, '/dev/null']
head, _, _ = open('tests/emu_drive.py').read().partition('REC = 2 * HEAD + SIZE')
exec(compile(head, 'emu_drive.py', 'exec'))
MENU, STATE = 0x1E0000, 0x71400
menu = open('res/menu32.bin', 'rb').read()
assert len(menu) <= 0x10000
mem.w_block(MENU, menu)
mem.w32(base + sym['titleMenu'], MENU)
number = {w[1]: int(w[2]) for w in (l.split() for l in open('src/stickers.h')) if len(w) == 3 and w[0] == '#define'}


def paint(page, n, move=0):
    p = 2 * struct.unpack_from('>H', menu, 2 * n)[0]
    left, top, w, h = menu[p:p + 4]
    p += 4
    for y in range(top, top + h):
        x, pieces = left + move, menu[p]
        p += 1
        for _ in range(pieces):
            gap, count = menu[p], menu[p + 1]
            x += gap
            for c in menu[p + 2:p + 2 + count]:
                if 0 <= x < 160:
                    page[160 * y + x] = c
                x += 1
            p += 2 + count


worst, tried = 0, 0
TEXT_, TEXT = TEXT, FRONT                # call() adds TEXT to the symbol
PAGE = 0x72000
for kind in range(7):
    for slide in (0, 1, 47, 120, 160, -1, -60, -120, -160):
        mood, sound, pressed = (kind + slide) % 2, kind & 1, (0, 2, 3)[kind % 3]
        want = bytearray(b'\x11' * 25600)
        paint(want, number['MENU_LOGO'])
        paint(want, number['MENU_CAR'] + kind, slide)
        if not slide:
            paint(want, number['MENU_NAME'] + kind)
        paint(want, number['MENU_PREVIOUS'], -2 if pressed == 3 else 0)
        paint(want, number['MENU_NEXT'], 2 if pressed == 2 else 0)
        for i in range(2):
            paint(want, number['MENU_LIGHT'] + (2 if i == mood else 0) + i)
        paint(want, number['MENU_COLORS'])
        paint(want, number['MENU_SOUND'] + sound)
        paint(want, number['MENU_GO'])
        paint(want, number['MENU_CHART'])
        paint(want, number['MENU_VERSION'])
        mem.w_block(PAGE - 320, b'\x11' * (25600 + 640))
        mem.w_block(STATE, struct.pack('>HHHhH', kind, mood, sound, slide, pressed))
        worst = max(worst, call('TitlePaint', (4, PAGE), (4, STATE)))
        got = mem.r_block(PAGE - 320, 25600 + 640)
        assert got[320:320 + 25600] == want and set(got[:320] + got[320 + 25600:]) == {0x11}, (kind, slide)
        tried += 1
for x, y, what in ((10, 145, 8), (30, 145, 9), (60, 145, 7), (145, 120, 6), (100, 145, 1), (145, 145, 4), (155, 4, 5), (5, 100, 3), (155, 100, 2), (80, 100, 1), (80, 30, 0)):
    call('TitleHit', (2, x), (2, y))
    assert cpu.r_reg(R.D0) & 0xFFFF == what, (x, y)
print('CityDrive: menu: %d pictures of the compiled code are right; %.1f ms without waiting for the memory' % (tried, worst * 15.08e-6))
