#!/usr/bin/env python3
"""Corrects the assembly of a file that lies in a second code resource (section "front").

For several uses of the first part, this compiler loads the address of that part once and adds each symbol as a 16-bit
displacement, "jsr MQBegin(%a2)". Beyond 32 KB that wraps around without a word from the linker, and the call goes to a
wrong place. Here it becomes a 32-bit sum. %a0 is free at a call: arguments are on the stack.
Usage: far_calls.py < in.s > out.s;  far_calls.py --check file.o ...  fails if such a reference is left."""
import re
import subprocess
import sys

USE = re.compile(r'^(\s*)(jsr|lea|pea)\s+([A-Za-z_.$][\w.$]*(?:[+-]\d+)?)\((%a[0-6])\)(?:,(%a[0-6]))?\s*(/\*.*\*/)?\s*$')
ANY = re.compile(r'(?<![\w@%#.])[A-Za-z_.$][\w.$]*(?:[+-]\d+)?\(%a[0-7]')


def main():
    if sys.argv[1:2] == ['--check']:
        for f in sys.argv[2:]:
            part = ''
            for line in subprocess.run(['m68k-palmos-objdump', '-r', f], check=True, capture_output=True, text=True).stdout.splitlines():
                if line.startswith('RELOCATION'):
                    part = line
                w = line.split()
                if '[front]' in part and len(w) == 3 and w[1] == '16':
                    sys.exit('%s: 16-bit reference from the second part: %s' % (f, line))
        return
    for line in sys.stdin:
        found = USE.match(line)
        if not found:
            if ANY.search(line) and not line.lstrip().startswith(('.', '|', '#')):
                sys.exit('far_calls.py: unknown form: ' + line)
            sys.stdout.write(line)
            continue
        tab, what, symbol, by, to = found.group(1, 2, 3, 4, 5)
        if what == 'jsr':
            sys.stdout.write((tab + 'move.l %s,%%a0\n' % by if by != '%a0' else '') + tab + 'add.l #%s,%%a0\n' % symbol + tab + 'jsr (%a0)\n')
        elif what == 'lea':
            sys.stdout.write((tab + 'move.l %s,%s\n' % (by, to) if by != to else '') + tab + 'add.l #%s,%s\n' % (symbol, to))
        else:
            sys.exit('far_calls.py: pea would change the flags: ' + line)


main()
