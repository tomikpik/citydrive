#!/usr/bin/env python3
"""Finds an order of the object files in which every short call (16 bits, +-32 KB) reaches its target.

  m68k-palmos-objdump -h/-t/-r of all files, see DUMP below, > dump.txt;  link_order.py dump.txt FILE ...
FILE: names without .c.o, as in LINK_FIRST and LINK_LAST of app.mk. Prints the best order, LIB = where the libraries go,
with the number of bytes that are too far (0 = good) and the longest call."""
import random
import re
import sys

DUMP = ("cd build/citydrive/obj; for f in *.c.o; do echo FILE $f; m68k-palmos-objdump -h $f | grep ' .text'; "
        "m68k-palmos-objdump -t $f | grep 'sec  1'; m68k-palmos-objdump -r $f; done")
LIBRARIES, START, REACH = 0x500, 0x400, 32300


def main():
    if len(sys.argv) < 4:
        sys.exit(__doc__ + '\n' + DUMP)
    size, where, calls, file, part = {}, {}, {}, None, None
    for line in open(sys.argv[1]):
        w = line.split()
        if line.startswith('FILE'):
            file = w[1][:-4]
            size[file] = 0
        elif re.match(r'\s*\d+ \.text\s', line):
            size[file] = int(w[2], 16)
        elif line.startswith('RELOCATION RECORDS'):
            part = re.search(r'\[(.*)\]', line).group(1)
        elif re.match(r'\[\s*\d+\]\(sec\s+1\).*\(scl\s+2\)', line):
            where[w[-1]] = file, int(w[-2], 16)
        elif len(w) == 3 and w[1] == 'DISP16' and part == '.text':
            calls.setdefault((file, re.sub(r'[+-]0x.*', '', w[2])), []).append(int(w[0], 16))
    files = [f for f in sys.argv[2:] if size.get(f, 0) > 8]
    calls = {k: (min(v), max(v)) for k, v in calls.items() if k[0] in files}

    def cost(order):
        at, place, far, longest = START, {}, 0, 0
        for f in order:
            place[f] = at
            at += LIBRARIES if f == 'LIB' else size[f]
        for (f, name), ends in calls.items():
            if name in where:
                if where[name][0] not in place:
                    continue
                targets = place[where[name][0]] + where[name][1],
            else:
                targets = place['LIB'], place['LIB'] + LIBRARIES
            for a in ends:
                for b in targets:
                    d = abs(b - place[f] - a)
                    longest, far = max(longest, d), far + max(0, d - REACH)
        return far, longest

    r, best = random.Random(1), None
    for _ in range(40):
        order = files + ['LIB']
        r.shuffle(order)
        now = cost(order)
        for _ in range(2500):
            new = order[:]
            f = new.pop(r.randrange(len(new)))
            new.insert(r.randrange(len(new) + 1), f)
            c = cost(new)
            if c <= now:
                order, now = new, c
        if best is None or now < best[0]:
            best = now, order
            print(*now, *order, flush=True)
        if now[0] == 0 and now[1] < 31000:
            break


main()
