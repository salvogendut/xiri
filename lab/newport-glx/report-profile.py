#!/usr/bin/env python3
"""Attribute NetBSD/sgimips Xorg CPU samples from one full-size Maze drag."""
import argparse
from bisect import bisect_right
from collections import Counter
from pathlib import Path
import re
import struct
import subprocess


class Symbols:
    def __init__(self, path):
        # Mapping offsets are file offsets. The executable's virtual address
        # can differ, in particular for the non-PIE Xorg executable.
        headers = subprocess.check_output(['readelf', '-Wl', path], text=True)
        self.segments = []
        for line in headers.splitlines():
            fields = line.split()
            if fields[:1] == ['LOAD'] and 'E' in fields[6:-1]:
                offset, vaddr, _, size = (int(value, 16) for value in fields[1:5])
                self.segments.append((offset, offset + size, vaddr))
        table = subprocess.check_output(['nm', '-nS', '--defined-only', path], text=True)
        self.functions = []
        self.starts = []
        for line in table.splitlines():
            fields = line.split(maxsplit=3)
            if len(fields) == 4 and fields[2] in ('T', 't', 'W', 'w'):
                start, size = (int(value, 16) for value in fields[:2])
                if size:
                    self.functions.append((start + size, fields[3]))
                    self.starts.append(start)

    def lookup(self, offset):
        for start, end, vaddr in self.segments:
            if start <= offset < end:
                pc = vaddr + offset - start
                index = bisect_right(self.starts, pc) - 1
                if index >= 0 and pc < self.functions[index][0]:
                    return self.functions[index][1]
        return '(unresolved)'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('samples', type=Path, help='big-endian 32-bit PCs')
    parser.add_argument('maps', type=Path, help='pmap -l output from the same Xorg PID')
    parser.add_argument('drag', type=Path, help='glx-timing output using the PC file as its trace')
    parser.add_argument('--object', metavar='GUEST_BASENAME=UNSTRIPPED_ELF', action='append', default=[])
    args = parser.parse_args()
    symbols = {}
    for arg in args.object:
        name, sep, path = arg.partition('=')
        if not name or not sep or not path:
            parser.error('--object needs GUEST_BASENAME=UNSTRIPPED_ELF')
        symbols[name] = Symbols(path)
    mappings = []
    for line in args.maps.read_text().splitlines():
        match = re.fullmatch(r'\s*([0-9a-fA-F]+)-([0-9a-fA-F]+) ..x. ([0-9a-fA-F]+) \S+ \d+\s*(.*)', line)
        if match:
            start, end, offset = (int(value, 16) for value in match.groups()[:3])
            mappings.append((start, end, offset, Path(match[4]).name or '(anonymous)'))
    if not mappings:
        parser.error('no executable mappings in pmap output')
    marks = args.drag.read_text()
    begin = re.search(r'^drag_begin (\d+)$', marks, re.M)
    end = re.search(r'^drag_end (\d+)$', marks, re.M)
    data = args.samples.read_bytes()
    if not begin or not end:
        parser.error('missing drag offsets')
    lo, hi = int(begin[1]), int(end[1])
    if not (0 <= lo < hi <= len(data)) or lo % 4 or hi % 4:
        parser.error('invalid PC sample interval')
    counts = Counter(pc for (pc,) in struct.iter_unpack('>I', data[lo:hi]))
    modules, functions = Counter(), Counter()
    for pc, n in counts.items():
        for start, end, offset, name in mappings:
            if start <= pc < end:
                modules[name] += n
                if name in symbols:
                    functions[name, symbols[name].lookup(pc - start + offset)] += n
                break
        else:
            modules['(unmapped)'] += n
    total = sum(modules.values())
    print(f'{total} Xorg CPU samples within the drag')
    for name, n in modules.most_common():
        print(f'{n:5} {100*n/total:5.1f}%  {name}')
    for (name, function), n in functions.most_common(30):
        print(f'{n:5} {100*n/total:5.1f}%  {name}  {function}')


if __name__ == '__main__':
    main()
