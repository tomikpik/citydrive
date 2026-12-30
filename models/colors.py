#!/usr/bin/env python3
"""The many colours of CityDrive: python3 models/colors.py makes src/colors.h.

A pixel is a state of 6 bits and, above them, two bits that say what kind of colour it is, for the overdrive:
    c        the 16 colours of city.h
    16 + c   16 more, chosen here; in a shadow they become the shadow of c, so each stands near a colour like it
    32 + c   c in half shade, after dark in half light
    48 + c   c in the shade, after dark in the light: whatever was there | 48
"Set 32" makes the soft edge of a shadow, "set 48" the shadow itself."""
import json
import math
import pathlib
import re

HERE = pathlib.Path(__file__).resolve().parent
N = 'SKY BRICK2 ROAD PAVE GRASS LIGHT BRICK GLASS2 STONE LEAF GLASS RED DARK HAZE STONE2 SHADE'.split()
C = {n: i for i, n in enumerate(N)}
STREET = (HERE.parent / 'src' / 'street.c').read_text()
BASE = [tuple(map(int, m)) for m in re.findall(r'\{(\d+),(\d+),(\d+)\}', STREET.split('rgb[STREET_MOODS]')[1])][:32]
BASE = [BASE[:16], BASE[16:]]                                 # golden hour, night
MOODS = 2


def mix(a, b, t=.5):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def whole(c):
    return tuple(int(min(255, max(0, v)) + .5) for v in c)


# ---- the sky ---- colour and first row of the way to the next one; nine shades, one for every 8 rows
SKY = [[('SKY', 0), ('BRICK', 32), ('HAZE', 48), ('LIGHT', 72)], [('SKY', 0), ('BRICK', 40), ('HAZE', 64)]]
FREE = [2, 4, 7, 12, 14, 15]                                  # their places among the new colours


def shades(mood):
    """States and colours of the nine; those that are one of the 16 already need no new one."""
    out, free, own = [], list(FREE), {}
    for s in range(9):
        k = max(i for i, (_, r) in enumerate(SKY[mood]) if r <= s * 8)
        a, r0 = SKY[mood][k]
        if r0 == s * 8:
            out.append(C[a])
            continue
        b, r1 = SKY[mood][k + 1]
        t = (s * 8 - r0) / (r1 - r0)
        state = 16 + free.pop(0)
        own[state] = whole(mix(BASE[mood][C[a]], BASE[mood][C[b]], t ** 1.25 if k == 0 else t))
        out.append(state)
    return out, own


# ---- the other new colours ---- number: name, by day and after dark what they are mixed from, or the colour itself
NEW = {0: ('POOL', ('SKY', 'LIGHT', .5), ('SKY', 'STONE', .5)), 1: ('WINE', ('BRICK2', 'SHADE', .5), ('BRICK2', 'SHADE', .5)),
       3: ('SAGE', (170, 194, 176), ('STONE2', 'GLASS', .5)), 5: ('CREAM', ('LIGHT', 'STONE', .5), ('LIGHT', 'STONE', .5)),
       6: ('ROSE', ('BRICK', 'BRICK2', .5), ('BRICK', 'BRICK2', .5)), 8: ('BUFF', ('STONE', 'PAVE', .5), ('STONE', 'PAVE', .5)),
       9: ('FERN', ('GRASS', 'LEAF', .5), ('GRASS', 'LEAF', .5)), 10: ('POND', ('GLASS', 'GLASS2', .5), ('GLASS', 'GLASS2', .5)),
       11: ('CORAL', ('RED', 'BRICK', .5), ('RED', 'BRICK2', .5)), 13: ('FAR', (192, 152, 166), (112, 88, 142))}
STATE = dict(C, **{v[0]: 16 + k for k, v in NEW.items()})
WARM = (6, 6, 4)                                              # as StreetColor in props.c


def palette(mood):
    b, out = BASE[mood], [None] * 64
    out[:16] = b
    for k, v in NEW.items():
        w = v[1 + mood]
        out[16 + k] = w if isinstance(w[0], int) else whole(mix(b[C[w[0]]], b[C[w[1]]], w[2]))
    for k, c in shades(mood)[1].items():
        out[k] = c
    for i in range(16):
        if mood == 0:
            full = tuple(v + d >> 1 for v, d in zip(b[i], b[C['DARK']]))
        else:
            full = tuple(min(255, v * 5 + g * w >> 3) for v, g, w in zip(b[i], BASE[0][i], WARM))
        out[48 + i], out[32 + i] = full, tuple(v + f >> 1 for v, f in zip(b[i], full))
    return out


RGB = [palette(m) for m in range(MOODS)]


def far(a, b):
    """How unlike two colours are; the eye sees green best and blue least."""
    return math.sqrt(sum(w * (x - y) ** 2 for w, x, y in zip((.35, .5, .15), a, b)))


def near(mood, want, states):
    return min(states, key=lambda s: far(RGB[mood][s], want))


# ---- mixed colours ---- one state, or two that are so alike that their pattern is hardly seen
def pair(mood, want):
    states = [s for s in range(48)]
    best = None
    for a in states:
        for b in states[states.index(a):]:
            c = far(mix(RGB[mood][a], RGB[mood][b]), want) + .6 * far(RGB[mood][a], RGB[mood][b])
            if best is None or c < best[0]:
                best = c, a, b
    return best[1:]


MIXES = re.findall(r'MIX_\w+', (HERE.parent / 'src' / 'scene.h').read_text().split('enum { MIX_BRICK=16')[1].split('COLORS };')[0])
MIXES = ['MIX_BRICK'] + MIXES
PAIRS = re.findall(r'\{(\w+),(\w+),(\w+)\}', STREET.split('mix[COLORS-16][3]=')[1].split('};')[0])
assert len(MIXES) == len(PAIRS), (len(MIXES), len(PAIRS))


AIR = {'FAR': None, 'AIR': None, 'BRICKAIR': 'BRICK', 'STONEAIR': 'STONE', 'BRICKDIM': 'BRICK2', 'STONEDIM': 'STONE2', 'DUSK': 'SKY'}      # far away: half way to the haze


def wanted(mood, k):
    a, b = PAIRS[k][:2]
    if MIXES[k][4:] in AIR:
        own = AIR[MIXES[k][4:]]
        return RGB[mood][STATE['FAR']] if own is None else mix(RGB[mood][C[own]], RGB[mood][STATE['FAR']])
    if mood:                                                  # as StreetBegin: no walls like lamps after dark
        a = 'STONE' if a == 'LIGHT' else a
        b = 'STONE2' if b == 'LIGHT' and MIXES[k] != 'MIX_PEACH' else b
    return mix(BASE[mood][C[a]], BASE[mood][C[b]])


TINT = [[pair(m, wanted(m, k)) for k in range(len(MIXES))] for m in range(MOODS)]


# ---- grains of plaster ---- a little darker than the wall
def grain(mood, rgb, own):
    want = whole(v * .86 + d * .02 for v, d in zip(rgb, RGB[mood][C['DARK']]))
    return near(mood, want, [s for s in range(48) if s not in own])


GRAIN = [[grain(m, RGB[m][k], (k,)) if k < 16 else grain(m, mix(RGB[m][TINT[m][k - 16][0]], RGB[m][TINT[m][k - 16][1]]), TINT[m][k - 16]) for k in range(16 + len(MIXES))] for m in range(MOODS)]


# ---- paint, clothes, skin ---- from the shadows to a gleam. H half shade, F shade (by day; after dark: light)
def ramps(rows):
    out = []
    for r in rows:
        line = []
        for w in r.split():
            level = {'H': 32, 'F': 48}.get(w[-2:-1] == '/' and w[-1], 0)
            line.append(STATE[w.split('/')[0]] + level)
        out.append(line)
    return out


SHINE = {'S18': 18, 'S20': 20, 'S23': 23, 'S28': 28, 'S30': 30, 'S31': 31}          # shades of the sky, only for the golden hour
STATE.update(SHINE)
# Eleven steps; most of a car lies in the 6th to the 9th.
COAT = [ramps(['WINE RED/F RED/H RED/H RED RED CORAL BRICK S28 HAZE LIGHT',
               'STONE2/H STONE2 FAR FAR PAVE PAVE BUFF STONE CREAM LIGHT LIGHT',
               'STONE2 PAVE/H PAVE PAVE BUFF BUFF STONE CREAM LIGHT LIGHT LIGHT',
               'GLASS2/F GLASS2/H GLASS2 GLASS2 GLASS2 POND POND GLASS SAGE CREAM LIGHT',
               'LEAF/F LEAF/H LEAF LEAF FERN FERN GRASS/H GRASS GRASS STONE CREAM',
               'BRICK2 ROSE ROSE BRICK BRICK S28 HAZE S30 S31 CREAM LIGHT',
               'SHADE SKY/F SKY/F SKY/H SKY/H SKY S18 POOL POOL CREAM LIGHT',
               'DARK DARK SHADE SHADE ROAD ROAD STONE2/F STONE2/H STONE2 PAVE LIGHT']),
        ramps(['DARK WINE WINE BRICK2 BRICK2 ROSE CORAL CORAL RED BRICK STONE',
               'DARK SHADE STONE2 STONE2 STONE2 PAVE PAVE BUFF STONE STONE CREAM',
               'SHADE STONE2 STONE2 PAVE PAVE BUFF STONE STONE CREAM CREAM CREAM',
               'DARK SHADE GLASS2 GLASS2 GLASS2 POND POND GLASS GLASS STONE CREAM',
               'DARK DARK LEAF LEAF FERN FERN GRASS GRASS GRASS STONE CREAM',
               'DARK WINE BRICK2 BRICK2 ROSE ROSE BRICK HAZE HAZE STONE CREAM',
               'DARK SHADE SHADE SKY SKY SKY STONE2 POOL POOL STONE CREAM',
               'DARK DARK DARK SHADE SHADE SHADE ROAD STONE2 STONE2 PAVE STONE'])]
SHIRT = [ramps(['GLASS2 POND GLASS POOL', 'RED/H RED CORAL BRICK', 'STONE2 PAVE STONE LIGHT', 'ROSE BRICK HAZE LIGHT', 'SKY/F SKY/H SKY POOL', 'LEAF FERN GRASS STONE', 'PAVE STONE CREAM LIGHT', 'DARK SHADE GLASS2 SKY']),
         ramps(['DARK GLASS2 POND GLASS', 'WINE BRICK2 CORAL RED', 'SHADE STONE2 PAVE STONE', 'WINE BRICK2 BRICK HAZE', 'DARK SHADE SKY STONE2', 'DARK LEAF FERN GRASS', 'STONE2 PAVE STONE CREAM', 'DARK DARK SHADE GLASS2'])]
TROUSERS = [ramps(['STONE2 PAVE STONE', 'SHADE GLASS2 POND', 'DARK SHADE STONE2', 'RED/F RED/H RED']), ramps(['SHADE STONE2 PAVE', 'DARK SHADE GLASS2', 'DARK DARK SHADE', 'DARK WINE CORAL'])]
SKIN = [ramps(['STONE2 PAVE STONE', 'SHADE BRICK2 STONE2', 'PAVE HAZE CREAM']), ramps(['SHADE STONE2 PAVE', 'DARK SHADE BRICK2', 'STONE2 PAVE STONE'])]
HAIR = [ramps(['SHADE WINE', 'BRICK2 PAVE', 'STONE2 STONE']), ramps(['DARK SHADE', 'SHADE BRICK2', 'SHADE STONE2'])]
CLOTH = [ramps(['RED/H RED CORAL HAZE', 'GLASS2 POND GLASS GLASS', 'RED CORAL BRICK HAZE', 'SKY/F SKY/H SKY POOL']), ramps(['WINE BRICK2 CORAL RED', 'DARK GLASS2 POND GLASS', 'BRICK2 CORAL RED BRICK', 'DARK SHADE SKY STONE2'])]
WHITE = [ramps(['STONE2 PAVE STONE LIGHT']), ramps(['SHADE STONE2 PAVE STONE'])]
# shade, two greys, two pale ones, white, four steps of glass, orange, tail lights, headlights
REST = [ramps(['SHADE STONE2/H STONE2 PAVE BUFF LIGHT GLASS2/H GLASS2 POND GLASS HAZE RED LIGHT']), ramps(['SHADE STONE2 PAVE PAVE BUFF BUFF GLASS2 GLASS2 POND GLASS HAZE RED LIGHT'])]


# ---- overdrive ---- what kind of colour each of the first 32 states is, and what a pixel of this kind mostly was; both
# from pictures of drives, by tests/kinds.py
def kinds():
    f = HERE / 'kinds.json'
    if f.exists():
        d = json.loads(f.read_text())
        return d['kind'], d['mean']
    order = sorted(range(32), key=lambda s: sum(sum(RGB[m][s]) for m in range(MOODS)))
    kind = [0] * 32
    for i, s in enumerate(order):
        kind[s] = i // 8
    for a in (2, 3, 4, 5, 7):
        kind[a ^ 13] = kind[a]
    kind[1] = max(1, kind[1])                                 # the byte 1 is the transparent colour
    for a in NEW:
        kind[16 + a] = kind[a]
    mean = [[[whole(sum(RGB[m][s if v == 0 else v * 16 + 16 + (s & 15)][i] for s in range(32) if kind[s] == k) / sum(kind[s] == k for s in range(32)) for i in range(3)) for k in range(4)] for v in range(3)] for m in range(MOODS)]
    return kind, mean


KIND, MEAN = kinds()
assert KIND[1] and all(KIND[a] == KIND[16 + a] for a in NEW) and all(KIND[a] == KIND[a ^ 13] for a in (2, 3, 4, 5, 7))


def byte(s):
    return s | KIND[s & 15 if s >= 32 else s] << 6


def bayer(n):
    if n == 1:
        return [[0]]
    m = bayer(n // 2)
    return [[4 * m[y % (n // 2)][x % (n // 2)] + [[0, 2], [3, 1]][y // (n // 2)][x // (n // 2)] for x in range(n)] for y in range(n)]


def heaven():
    b, out = bayer(8), []
    rows = [sum((0 if (b[y][x] + .5) / 64 < (y + .5) / 8 else 1) << 7 - x for x in range(8)) for y in range(8)]
    lines = '{%s}' % ','.join('0x%02X%02X' % (rows[y], rows[y + 1]) for y in range(0, 8, 2))
    return [shades(m)[0] for m in range(MOODS)], lines


def table(v):
    return '{%s}' % ','.join(table(x) if isinstance(x, (list, tuple)) else str(x) for x in v)


def main():
    out = ['/* Made by models/colors.py. For the golden hour and after dark. States of a pixel: see there and StreetMany in colors.c. */']

    def put(kind, name, size, v, note):
        out.append('/* %s */\nstatic const %s %s%s=%s;' % (note, kind, name, size, table(v)))
    sky, lines = heaven()
    put('CityU8', 'manyColor', '[STREET_MOODS][32][3]', [[list(c) for c in RGB[m][:32]] for m in range(MOODS)], 'red, green, blue of the first 32 states')
    put('CityU8', 'manyKind', '[32]', [k << 6 for k in KIND], 'their kinds, in bits 6 and 7')
    put('CityU8', 'manyMean', '[STREET_MOODS][3][4][3]', MEAN, 'what a pixel of a kind mostly was: plain, half and full shade')
    put('CityU8', 'manyTint', '[STREET_MOODS][%d][2]' % len(MIXES), [[list(p) for p in t] for t in TINT], 'the mixed colours of scene.h')
    put('CityU8', 'manyGrain', '[STREET_MOODS][%d]' % (16 + len(MIXES)), GRAIN, 'grains in the plaster of a wall, for every colour')
    put('CityU8', 'manySky', '[STREET_MOODS][9]', sky, 'the sky, from the top')
    out.append('/* and between two of them, row by row */\nstatic const CityU16 manyRows[4]=%s;' % lines)
    for name, size, v, note in (('manyCoat', '[8][11]', COAT, 'as coat in photo.c'), ('manyShirt', '[8][4]', SHIRT, 'shirt'), ('manyTrousers', '[4][3]', TROUSERS, 'trousers'), ('manySkin', '[3][3]', SKIN, 'skin'),
                                ('manyHair', '[3][2]', HAIR, 'hair'), ('manyCloth', '[4][4]', CLOTH, 'cloth'), ('manyWhite', '[1][4]', WHITE, 'white'), ('manyRest', '[1][13]', REST, 'rest')):
        put('CityU8', name, '[STREET_MOODS]' + size, v, note)
    (HERE.parent / 'src' / 'colors.h').write_text('\n'.join(out) + '\n')
    for m in range(MOODS):
        print('mood %d: contrast in mixed colours, before and now: %s' % (m, ' '.join('%s %d>%d' % (MIXES[k][4:], far(*(BASE[m][C[c]] for c in PAIRS[k][:2])), far(*(RGB[m][s] for s in TINT[m][k]))) for k in range(len(MIXES)))))
        s = sky[m]
        print('   steps of the sky %s' % ' '.join('%d' % far(RGB[m][a], RGB[m][b]) for a, b in zip(s, s[1:])))
    print('kinds', KIND, 'as numbers', sorted(byte(s) for s in range(32))[:4])


if __name__ == '__main__':
    main()
