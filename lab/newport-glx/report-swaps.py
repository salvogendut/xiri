#!/usr/bin/env python3
"""Measure delivered GLX frame rate for one window size during a recorded drag."""
import argparse
from pathlib import Path
import re
from statistics import median


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path, help='Xorg log or the extracted timing lines')
    parser.add_argument('--drag-log', type=Path, help='glx-timing output with Xorg log byte offsets')
    parser.add_argument('--size', nargs=2, type=int, default=(896, 696), metavar=('WIDTH', 'HEIGHT'))
    args = parser.parse_args()
    data = args.log.read_bytes()
    if args.drag_log:
        drag = args.drag_log.read_text()
        start = re.search(r'^drag_begin (\d+)$', drag, re.M)
        end = re.search(r'^drag_end (\d+)$', drag, re.M)
        if not start or not end or not (0 <= int(start[1]) < int(end[1]) <= len(data)):
            parser.error('the drag offsets must refer to the supplied Xorg log')
        data = data[int(start[1]):int(end[1])]
    text = data.decode(errors='replace')
    width, height = args.size
    swaps = [(int(ms), int(hw)) for ms, hw in re.findall(
        rf'Newport swap complete: (\d+) {width} {height} ([01])\b', text)]
    durations = [int(ms) for ms in re.findall(
        rf'Newport presentation ms: {width} {height} (\d+)\b', text)]
    intervals = [(b[0] - a[0]) % (1 << 32) for a, b in zip(swaps, swaps[1:])]
    if not intervals or not sum(intervals):
        parser.error('need at least two completed swaps with elapsed time')
    fps = 1000 * len(intervals) / sum(intervals)
    print(f'{len(intervals)} intervals, {sum(hw for _, hw in swaps)} Newport flips '
          f'of {len(swaps)} swaps, {fps:.2f} FPS, median {median(intervals):g} ms')
    if durations:
        print(f'Median GLX presentation time including device completion: {median(durations):g} ms')
    print(f'{sum(dt < 50 for dt in intervals)} of {len(intervals)} intervals under 50 ms')


if __name__ == '__main__':
    main()
