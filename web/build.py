#!/usr/bin/env python3
"""The browser version: web/build.py OUT.html. One file with everything in it: the game as WebAssembly, its pictures and its music.
Needs Docker with the image of web/Dockerfile ("docker build -t citydrive-web web")."""
import base64
import gzip
import json
import os
import pathlib
import re
import struct
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent.parent                # src, res, web
ROOT = HERE if (HERE / 'tests').is_dir() else HERE.parents[1]        # tests
SRC = 'car crash town street ground paint auto near photo props colors inverse trap art mq title world'.split()
# In the order of Give() in demo.c.
RES = ['menu', 'menu32'] + ['cars%d' % k for k in (*range(7), *range(10, 17))] + ['folk%d' % k for k in range(6)] + 'player shade lying crowns ground'.split()


def compile_(out):
    game = HERE.relative_to(ROOT).as_posix()
    files = ['%s/src/%s.c' % (game, s) for s in SRC] + [game + '/web/demo.c']
    subprocess.run(['docker', 'run', '--rm', '--network', 'none', '-u', '%d:%d' % (os.getuid(), os.getgid()), '-v', '%s:/work' % ROOT, '-w', '/work', os.environ.get('WEB_IMAGE', 'citydrive-web'),
                    'clang', '--target=wasm32', '-std=c99', '-O2', '-ffreestanding', '-nostdlib', '-fvisibility=hidden', '-I%s/web/shim' % game, '-I%s/src' % game, '-Itests', *files,
                    '-Wl,--no-entry', '-Wl,--export-dynamic', '-Wl,--strip-all', '-Wl,-z,stack-size=65536', '-o', out.relative_to(ROOT).as_posix()], check=True)
    return out.read_bytes()


def main():
    out = pathlib.Path(sys.argv[1])
    work = ROOT / 'build'
    work.mkdir(exist_ok=True)
    read = lambda name: (HERE / 'res' / (name + '.bin')).read_bytes()
    parts = [('demo.wasm', compile_(work / 'demo.wasm'))] + [(n + '.bin', read(n)) for n in RES]
    order = read('order')
    parts += [('order', order), ('effects', read('effects'))] + [('wave%d' % k, read('wave%d' % k)) for k in sorted(set(order))]
    head = json.dumps([(n, len(d)) for n, d in parts]).encode()
    pack = gzip.compress(struct.pack('>I', len(head)) + head + b''.join(d for _, d in parts), 9, mtime=0)
    song = (HERE / 'src/song.h').read_text()
    # as the bits of Heard() in demo.c
    effects = [list(map(int, re.search(r'#define %s (\d+),(\d+)' % n, song).groups())) for n in ('CLICK', 'BUMP', 'CRASH', 'THUD')]
    version = re.search(r'#define VERSION "([\d.]+)"', (HERE / 'src/main.c').read_text())[1]
    page = (HERE / 'web/page.html').read_text()
    for name, text in (('PRC', 'https://github.com/tomikpik/citydrive/raw/main/packages/CityDrive-%s.prc' % version), ('EFFECTS', json.dumps(effects)), ('PACK', base64.b64encode(pack).decode())):
        assert page.count('{{%s}}' % name) == 1, name
        page = page.replace('{{%s}}' % name, text)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(page)
    print('%s: %d bytes, the game %d, CityDrive %s' % (out, len(page), len(parts[0][1]), version))


if __name__ == '__main__':
    main()
