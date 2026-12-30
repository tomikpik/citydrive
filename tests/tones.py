"""The values of the pixels of CityDrive, as TONE in city.h, Colors in main.c and colors.c make them."""
import functools
import pathlib
import re

HERE = pathlib.Path(__file__).resolve().parent.parent


def tone(c):
    return c | ((c >> 1 & 1) | ((c ^ c >> 2) & 1) << 1 | ((c >> 2 ^ c >> 3) & 1) << 2) << 5


def moods(root=HERE):
    """For every mood 256 colours: what a pixel of this value looks like, whatever it was before."""
    t = (pathlib.Path(root) / 'src/street.c').read_text()
    c = [tuple(map(int, m)) for m in re.findall(r'\{(\d+),(\d+),(\d+)\}', t[t.index('rgb[STREET_MOODS]'):])][:32]
    out = []
    for m in range(2):
        plain = c[m * 16:m * 16 + 16]
        if m < 1:
            lit = [tuple(a + b >> 1 for a, b in zip(p, plain[12])) for p in plain]
        else:
            lit = [tuple(min(255, a * 5 + b * w >> 3) for a, b, w in zip(p, c[i], (6, 5, 3))) for i, p in enumerate(plain)]
        out.append([bytes((lit if k & 16 else plain)[k & 15]) for k in range(256)])
    return out


def many_moods(root=HERE):
    """The same for many colours: a pixel is a state of 6 bits, above it its kind."""
    t = (pathlib.Path(root) / 'src/colors.h').read_text()
    c = [tuple(map(int, m)) for m in re.findall(r'\{(\d+),(\d+),(\d+)\}', t[t.index('manyColor'):])][:64]
    old, out = moods(root), []
    for m in range(2):
        v = c[m * 32:m * 32 + 32]
        full = [tuple(old[m][16 + i]) for i in range(16)]
        half = [tuple(a + b >> 1 for a, b in zip(v[i], full[i])) for i in range(16)]
        out.append([bytes((v + half + full)[k & 63]) for k in range(256)])
    return out


@functools.lru_cache
def kinds(root=HERE):
    t = (pathlib.Path(root) / 'src/colors.h').read_text()
    return [int(x) >> 6 for x in re.search(r'manyKind\[32\]=\{([\d,]+)\}', t).group(1).split(',')]


def many(s, root=HERE):
    return s | kinds(root)[s & 15 if s >= 32 else s] << 6
