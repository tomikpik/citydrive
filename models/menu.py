#!/usr/bin/env python3
"""Paint what lies over the picture in the menu of CityDrive: python3 models/menu.py [picture.png]. Makes
res/menu.bin (resource 'menu' 1000), the same with 32 colours in res/menu32.bin (1001), and src/stickers.h. Needs macOS for the letters of the logo (letters.c); the big
pictures of the cars come from the models in cars.c.

The resource: the place of every sticker (2 bytes each, in units of 2 bytes), then the stickers: x, y, width,
height (bytes), then the rows: number of pieces, and for each piece how many pixels to leave out, how many follow, and
these, as TONE in city.h or, with 32 colours, ManyByte in colors.c makes them.
"""
import concurrent.futures
import os
import pathlib
import struct
import subprocess
import sys
import tempfile
import zlib

HERE = pathlib.Path(__file__).resolve().parent
sys.path.append(str(HERE.parent / 'tests'))
from tones import many, tone  # noqa: E402
SKY, BRICK2, ROAD, PAVE, GRASS, LIGHT, BRICK, GLASS2, STONE, LEAF, GLASS, RED, DARK, HAZE, STONE2, SHADE = range(16)
WINE, SAGE, CREAM, ROSE, BUFF, FERN, POND, CORAL = 17, 19, 21, 22, 24, 25, 26, 27      # see colors.py; only 32 colours have them
MANY = False
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def dither(x, y):
    return (BAYER[y & 3][x & 3] + .5) / 16


def ramp(at, colours, v, x, y, soft=.75):
    """The colour for brightness v; between two of them a pattern of both."""
    for i in range(len(at) - 1):
        if v < at[i + 1]:
            part = (v - at[i]) / (at[i + 1] - at[i])
            return colours[i + ((part - .5) / soft + .5 > dither(x, y))]
    return colours[-1]


# ---- the cars ---- type: paint from dark to bright, distance, size, height of the eye, angle
RED_ = [DARK, BRICK2, RED, BRICK, HAZE, LIGHT]
PAINTS = [RED_, [DARK, GLASS2, GLASS2, GLASS, STONE, LIGHT], [DARK, STONE2, PAVE, STONE, LIGHT, LIGHT], [DARK, BRICK2, PAVE, HAZE, STONE, LIGHT],
          [DARK, GLASS2, GLASS2, GLASS, STONE, LIGHT], RED_, [DARK, LEAF, GRASS, GRASS, STONE, LIGHT]]
SHOT = [(70, 330, 11, 398), (70, 330, 11, 398), (74, 300, 12, 398), (72, 312, 11, 398), (74, 300, 12, 398), (100, 268, 15, 402), (100, 268, 15, 402)]
AT = [.02, .24, .46, .70, .92, 1.08]
AT32 = [.02, .16, .30, .46, .64, .80, .94, 1.08]
RED32 = [DARK, WINE, BRICK2, RED, RED, BRICK, HAZE, LIGHT]
PAINTS32 = [RED32, [DARK, SHADE, GLASS2, POND, GLASS, SAGE, CREAM, LIGHT], [DARK, SHADE, STONE2, PAVE, BUFF, STONE, CREAM, LIGHT], [DARK, WINE, BRICK2, ROSE, BRICK, HAZE, CREAM, LIGHT],
            [DARK, SHADE, GLASS2, POND, GLASS, SAGE, CREAM, LIGHT], RED32, [DARK, SHADE, LEAF, FERN, GRASS, SAGE, CREAM, LIGHT]]


def car(tool, kind):
    far, focal, eye, turn = SHOT[kind]
    text = subprocess.run([tool, str(kind), str(focal), str(eye)], input='%d %d' % (far, turn), capture_output=True, text=True, check=True).stdout.split()
    w, h, dots = int(text[4]), int(text[5]), text[6]
    out = []
    for y in range(h):
        row = []
        for x in range(w):
            what, v = ord(dots[2 * (y * w + x)]) - 97, (ord(dots[2 * (y * w + x) + 1]) - 48) / 64
            c = None
            if what == 1:
                c = ramp(AT32, PAINTS32[kind], v, x, y) if MANY else ramp(AT, PAINTS[kind], v, x, y)
            elif what == 2:
                c = ramp([.02, .2, .36, .52, .7, .95], [DARK, SHADE, GLASS2, POND, GLASS, LIGHT], v, x, y) if MANY else ramp([.02, .3, .62, .95], [DARK, GLASS2, GLASS, LIGHT], v, x, y)
            elif what == 3:
                c = ramp([.04, .22, .42, .6, .7, .8, .92], [DARK, SHADE, STONE2, PAVE, BUFF, CREAM, LIGHT], v, x, y) if MANY else ramp([.04, .22, .42, .66, .92], [DARK, SHADE, STONE2, PAVE, LIGHT], v, x, y)
            elif what == 4:
                c = RED if v > .45 else BRICK2
            elif what == 5:
                c = HAZE
            elif what == 6:
                c = LIGHT
            elif what == 7:
                c = DARK if v > .75 or (x + y) & 1 else None
            row.append(c)
        out.append(row)
    while not any(c is not None for c in out[-1]):
        out.pop()
    return out


# ---- the logo ----
def mask(tool, font, size, text, lean=0.0, zoom=8):
    raw = subprocess.run([tool, font, str(size * zoom), text], capture_output=True, check=True).stdout
    head, _, bits = raw.partition(b'\n')
    w, h = map(int, head.split())
    wide, high = (w + int(abs(lean) * h)) // zoom + 2, h // zoom + 2
    out = []
    for y in range(high):
        row = []
        for x in range(wide):
            s = 0
            for v in range(0, zoom, 2):
                r = y * zoom + v
                if r >= h:
                    continue
                shift = int(lean * (h - r))
                for u in range(0, zoom, 2):
                    q = x * zoom + u - shift
                    if 0 <= q < w:
                        s += bits[r * w + q]
            row.append(s / (255 * (zoom // 2) ** 2))
        out.append(row)
    return out


def logo(tool):
    w, h = 134, 50
    pic = [[None] * w for _ in range(h)]

    def put(m, x0, y0, colour, rim, shadow=None):
        inside = {(x + x0, y + y0) for y, r in enumerate(m) for x, v in enumerate(r) if v > .46}
        edge = {(x + i, y + j) for x, y in inside for i in (-1, 0, 1) for j in (-1, 0, 1)}
        if shadow is not None:
            for d in (1, 2):
                for x, y in edge:
                    if 0 <= x + d < w and 0 <= y + d < h:
                        pic[y + d][x + d] = shadow
        for x, y in edge:
            if 0 <= x < w and 0 <= y < h:
                pic[y][x] = rim
        top, bottom = min(y for _, y in inside), max(y for _, y in inside)
        for x, y in inside:
            if 0 <= x < w and 0 <= y < h:
                pic[y][x] = colour(x, y, (y - top) / (bottom - top), inside)

    def chrome(x, y, v, inside):
        if (x, y - 1) not in inside:
            return LIGHT
        if v < .5:
            return ramp([0, .12, .25, .38, .5], [GLASS2, POND, GLASS, SAGE, LIGHT], v, x, y) if MANY else ramp([0, .25, .5], [GLASS2, GLASS, LIGHT], v, x, y)
        if v < .57:
            return DARK
        return ramp([.57, .65, .73, .81, .9, 1], [BRICK2, ROSE, BRICK, HAZE, CREAM, LIGHT], v, x, y) if MANY else ramp([.57, .75, 1], [BRICK2, HAZE, LIGHT], v, x, y)

    def neon(x, y, v, inside):
        if (x - 1, y - 1) not in inside and (x, y - 1) not in inside:
            return LIGHT
        return ramp([0, .25, .5, .75, 1], [HAZE, BRICK, CORAL, RED, RED], v, x, y) if MANY else ramp([0, .3, .75, 1], [HAZE, BRICK, RED, RED], v, x, y)

    put(mask(tool, 'AvenirNextCondensed-HeavyItalic', 40, 'CITY'), 1, 1, chrome, DARK, SHADE)
    put(mask(tool, 'SignPainter-HouseScript', 44, 'Drive', .06), 52, 14, neon, DARK, SHADE)
    return pic


# ---- small letters ----
FONT = {
    'A': '.##.,#..#,#..#,####,#..#,#..#,#..#', 'B': '###.,#..#,#..#,###.,#..#,#..#,###.', 'C': '.##.,#..#,#...,#...,#...,#..#,.##.',
    'D': '###.,#..#,#..#,#..#,#..#,#..#,###.', 'E': '####,#...,#...,###.,#...,#...,####', 'F': '####,#...,#...,###.,#...,#...,#...',
    'G': '.##.,#..#,#...,#.##,#..#,#..#,.##.', 'H': '#..#,#..#,#..#,####,#..#,#..#,#..#', 'I': '#,#,#,#,#,#,#', 'L': '#...,#...,#...,#...,#...,#...,####',
    'M': '#...#,##.##,#.#.#,#.#.#,#...#,#...#,#...#', 'N': '#..#,##.#,##.#,#.##,#.##,#..#,#..#', 'O': '.##.,#..#,#..#,#..#,#..#,#..#,.##.',
    'P': '###.,#..#,#..#,###.,#...,#...,#...', 'R': '###.,#..#,#..#,###.,#.#.,#..#,#..#', 'S': '.###,#...,#...,.##.,...#,...#,###.',
    'K': '#..#,#..#,#.#.,##..,#.#.,#..#,#..#', 'W': '#...#,#...#,#...#,#.#.#,#.#.#,##.##,#...#', '3': '###.,...#,...#,.##.,...#,...#,###.',
    'T': '#####,..#..,..#..,..#..,..#..,..#..,..#..', 'U': '#..#,#..#,#..#,#..#,#..#,#..#,.##.', 'V': '#...#,#...#,#...#,.#.#.,.#.#.,..#..,..#..',
    'Y': '#...#,#...#,.#.#.,..#..,..#..,..#..,..#..', '.': '.,.,.,.,.,.,#', ' ': '..,..,..,..,..,..,..',
    '1': '.#,##,.#,.#,.#,.#,.#', '2': '.##.,#..#,...#,..#.,.#..,#...,####',
    '4': '..#.,.##.,#.#.,#.#.,####,..#.,..#.', '5': '####,#...,###.,...#,...#,#..#,.##.', '6': '.##.,#...,#...,###.,#..#,#..#,.##.', '7': '####,...#,..#.,..#.,.#..,.#..,.#..'}


def words(text, colour, rim=DARK, gap=1):
    rows = [''] * 7
    for k, ch in enumerate(text):
        for i, r in enumerate(FONT[ch].split(',')):
            rows[i] += ('.' * gap if k else '') + r
    w = len(rows[0]) + 2
    ink = {(x + 1, y + 1) for y, r in enumerate(rows) for x, c in enumerate(r) if c == '#'}
    if rim is None:
        return [[colour if (x + 1, y + 1) in ink else None for x in range(w - 2)] for y in range(7)]
    edge = {(x + i, y + j) for x, y in ink for i in (-1, 0, 1) for j in (-1, 0, 1)}
    return [[colour if (x, y) in ink else rim if (x, y) in edge else None for x in range(w)] for y in range(9)]


# ---- signs ----
def box(w, h, fill, rim, cut=2):
    out = [[None] * w for _ in range(h)]
    for y in range(h):
        for x in range(w):
            d = min(x, w - 1 - x) + min(y, h - 1 - y)
            if d >= cut:
                out[y][x] = rim if min(x, w - 1 - x, y, h - 1 - y) == 0 or d == cut else fill(x, y)
    return out


def on(pic, top, x0, y0):
    for y, r in enumerate(top):
        for x, c in enumerate(r):
            if c is not None:
                pic[y + y0][x + x0] = c
    return pic


def light(k, chosen):
    w = 19
    ground = {0: lambda x, y: BRICK if y > 9 else HAZE, 1: lambda x, y: GLASS, 2: lambda x, y: DARK}[k]
    pic = box(w, 17, ground, LIGHT if chosen else SHADE)
    for y in range(1, 16):
        for x in range(1, 18):
            if pic[y][x] is None:
                continue
            u, v = x - 9, y - 8
            if k == 0:                                         # the sun in the sea
                if u * u + (v - 1) ** 2 < 31:
                    pic[y][x] = LIGHT if y < 10 else (STONE if y & 1 else BRICK)
                elif y >= 10:
                    pic[y][x] = RED if y & 1 else BRICK
            elif k == 1:                                       # high above
                r = u * u + v * v
                if r < 14 or (r < 50 and r > 22 and (u == 0 or v == 0 or abs(u) == abs(v))):
                    pic[y][x] = LIGHT
            else:                                              # the moon and stars
                if u * u + v * v < 28 and (u - 3) ** 2 + (v + 2) ** 2 > 20:
                    pic[y][x] = LIGHT
                elif (x, y) in ((13, 5), (15, 9), (11, 7)):
                    pic[y][x] = RED
    if not chosen:
        for y in range(1, 16):
            for x in range(1, 18):
                if pic[y][x] is not None and (x + y) & 1 and pic[y][x] not in (SHADE,):
                    pic[y][x] = SHADE
    return pic


def speaker(loud):
    pic = box(19, 17, lambda x, y: GLASS2 if loud else SHADE, LIGHT if loud else SHADE)
    shape = ['....#......', '...##...#..', '..###.#..#.', '#####..#.#.', '#####..#.#.', '#####..#.#.', '..###.#..#.', '...##...#..', '....#......']
    for y, r in enumerate(shape):
        for x, c in enumerate(r):
            if c == '#' and (loud or x < 5):
                pic[y + 4][x + 4] = LIGHT if loud else STONE2
    if not loud:
        for i in range(5):
            pic[6 + i][10 + i] = pic[10 - i][10 + i] = STONE2
    return pic


def colours():
    """The switch: how many colours, over a piece of the evening sky."""
    sky = [SKY, 18, 20, 23, BRICK, 28, HAZE, 30, 31] if MANY else [SKY, BRICK, HAZE, LIGHT]
    pic = box(19, 17, lambda x, y: ramp([1 + i * 14 / (len(sky) - 1) for i in range(len(sky))], sky, y, x, y, 1), LIGHT)
    w = words('32' if MANY else '16', LIGHT)
    return on(pic, w, (20 - len(w[0])) // 2, 4)


def go():
    pic = box(55, 17, lambda x, y: ramp([0, 4, 7, 12, 16], [BRICK, CORAL, RED, ROSE, BRICK2], y, x, y) if MANY else ramp([0, 5, 16], [BRICK, RED, BRICK2], y, x, y), LIGHT)
    return on(pic, words('DRIVE', LIGHT, DARK, 2), 10, 4)


def button(shape=None, text=None):
    pic = box(19, 17, lambda x, y: ramp([0, 5, 10, 16], [GLASS, POND, GLASS2, GLASS2], y, x, y) if MANY else ramp([0, 5, 16], [GLASS, GLASS2, GLASS2], y, x, y), LIGHT)
    if text:
        w = words(text, LIGHT)
        return on(pic, w, (20 - len(w[0])) // 2, 4)
    return on(pic, [[{'#': LIGHT, 'o': DARK, 'r': RED, 'g': GRASS, 'h': HAZE, 's': STONE}.get(c) for c in r] for r in shape], (19 - len(shape[0])) // 2, (17 - len(shape)) // 2)


CHART = ['##...##...##', '#gg##ss##gg#', '#ggsossohgg#', '#gosossohhs#', '#ssos##oohs#', '#ssos#roohh#', '#ggs.ss..hh#', '#ggo.ss.ogg#', '##.##..##.##', '....##......']
HOME = ['....#.....', '...##.....', '..####### ', '.#########', '..#######.', '...##...##', '....#...##', '.......###', '..######..']
MINUS = ['#########', '#########']
PLUS = ['...###...', '...###...', '...###...', '#########', '#########', '#########', '...###...', '...###...', '...###...']


def pointer(k):
    """The arrow of the player on the map, k eighths of a turn from north to the right."""
    import math
    s, c = math.sin(k * math.pi / 4), math.cos(k * math.pi / 4)

    def inside(x, y):
        u, v = x * c + y * s, -x * s + y * c                    # u to the right of the arrow, v back
        return -5.2 <= v <= 4 and abs(u) <= (v + 5.2) * .48 and v <= 4 - max(0, 2.2 - abs(u))
    ink = {(x, y) for x in range(-6, 7) for y in range(-6, 7) if sum(inside(x + i / 3, y + j / 3) for i in (-1, 0, 1) for j in (-1, 0, 1)) >= 4}
    rim = {(x + i, y + j) for x, y in ink for i in (-1, 0, 1) for j in (-1, 0, 1)}
    return [[(RED if (x, y) in ink else LIGHT if (x, y) in rim else None) for x in range(-7, 8)] for y in range(-7, 8)]


def arrow(way):
    out = [[None] * 11 for _ in range(17)]
    for y in range(17):
        d = abs(y - 8)
        for x in range(11):
            u = x if way < 0 else 10 - x
            if d <= u + 1 and u < 10:
                out[y][x] = DARK
            if d <= u - 1 and u < 9 and d < 7:
                out[y][x] = LIGHT if u - d < 3 else HAZE
    return out


def pack(x, y, pic):
    h, w = len(pic), max(len(r) for r in pic)
    data = struct.pack('>BBBB', x, y, w, h)
    for r in pic:
        pieces, gap, run = [], 0, None
        for c in r:
            if c is None:
                gap, run = gap + 1, None
            elif run is None:
                run = [many(c) if MANY else tone(c)]
                pieces.append((gap, run))
                gap = 0
            else:
                run.append(many(c) if MANY else tone(c))
        data += bytes([len(pieces)]) + b''.join(bytes([g, len(p)] + p) for g, p in pieces)
    return data + b'\0' * (len(data) & 1)


# Names on the map; their places are in world.c.
PLACES = ['DOWNTOWN', 'THE HILLS', 'HARBOR', 'BEACHSIDE', 'LINKS KEY', 'HERON KEY']
NAMES = ['PALMETTO', 'FLAMINGO', 'PELICAN', 'SUNNY CAB', 'GATOR', 'HURRICANE', 'RACCOON']
VERSION = 'V2.7.1'


def paint():
    with tempfile.TemporaryDirectory() as d:
        cars, letters = os.path.join(d, 'cars'), os.path.join(d, 'letters')
        subprocess.run(['cc', '-O3', '-ffast-math', '-o', cars, str(HERE / 'cars.c'), '-lm'], check=True)
        subprocess.run(['cc', '-O2', '-w', '-o', letters, str(HERE / 'letters.c')] + sum((['-framework', f] for f in ('CoreText', 'CoreGraphics', 'CoreFoundation')), []), check=True)
        with concurrent.futures.ThreadPoolExecutor(4) as pool:
            shots = list(pool.map(lambda k: car(cars, k), range(7)))
        title = logo(letters)
    return shots, title


def make(file, shots, title):
    mid = lambda p, y: (80 - max(map(len, p)) // 2, y, p)
    stickers = [('CAR', [(80 - len(p[0]) // 2, 122 - len(p), p) for p in shots]),
                ('NAME', [mid(words(n, LIGHT), 124) for n in NAMES]),
                ('LOGO', [(13, 1, title)]), ('LIGHT', [(4 + 21 * k, 139, light(2 * k, on_)) for on_ in (0, 1) for k in range(2)]), ('COLORS', [(46, 139, colours())]),
                ('SOUND', [(137, 139, speaker(k)) for k in (0, 1)]), ('GO', [(74, 139, go())]), ('PREVIOUS', [(3, 92, arrow(-1))]), ('NEXT', [(146, 92, arrow(1))]),
                ('CHART', [(137, 118, button(CHART))]), ('BACK', [(4, 139, button(HOME))]), ('LESS', [(95, 139, button(MINUS))]), ('MORE', [(116, 139, button(PLUS))]),
                ('LEAN', [(137, 139, button(text=t)) for t in ('3D', '2D')]), ('POINTER', [(0, 0, pointer(k)) for k in range(8)]), ('PLACE', [(0, 0, words(n, LIGHT)) for n in PLACES]),
                ('VERSION', [(159 - len(words(VERSION, LIGHT, None)[0]), 2, words(VERSION, HAZE, None))])]
    data, index, head = b'', [], []
    count = sum(len(s) for _, s in stickers)
    for name, s in stickers:
        head.append('#define MENU_%s %d' % (name, len(index)))
        for x, y, p in s:
            index.append((2 * count + len(data)) // 2)
            data += pack(x, y, p)
    whole = struct.pack('>%dH' % count, *index) + data
    (HERE.parent / 'res' / file).write_bytes(whole)
    (HERE.parent / 'src' / 'stickers.h').write_text('/* Made by models/menu.py: numbers of the stickers in res/menu.bin. */\n#ifndef CITYDRIVE_STICKERS_H\n#define CITYDRIVE_STICKERS_H\n'
                                                + '\n'.join(head) + '\n#define MENU_STICKERS %d\n#endif\n' % count)
    print('%d stickers, %d bytes; cars %s' % (count, len(whole), ' '.join('%dx%d' % (len(p[0]), len(p)) for p in shots)))


def main():
    global MANY
    for MANY, file in ((False, 'menu.bin'), (True, 'menu32.bin')):
        make(file, *paint())


if __name__ == '__main__':
    main()
