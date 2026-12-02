#!/usr/bin/env python3
"""Compare the digital IndyCam test pattern in two pairs of Video In desktop PNGs."""
import argparse
from pathlib import Path

from PIL import Image, ImageChops


def read_window(path, origin):
    x, y = origin
    with Image.open(path) as image:
        if image.format != 'PNG' or x < 0 or y < 0 or x + 640 > image.width or y + 476 > image.height:
            raise ValueError(f'{path}: expected a PNG containing the 640×476 window')
        return image.crop((x, y, x + 640, y + 476)).convert('RGB')


def measure(paths, origin):
    first, second = [read_window(path, origin) for path in paths]
    difference = ImageChops.difference(first, second)
    bounds = difference.getbbox()
    if not bounds or bounds[1] != 316 or bounds[3] != 474:
        raise ValueError(f'{paths}: expected motion in rows 316 through 473, found {bounds}')
    if first.crop((0, 474, 640, 476)).getbbox():
        raise ValueError(f'{paths[0]}: expected two black bottom rows')
    channels = difference.split()
    mask = ImageChops.lighter(ImageChops.lighter(*channels[:2]), channels[2])
    return ([first.getpixel((40 + 80 * i, 50)) for i in range(8)],
            640 * 476 - mask.histogram()[0])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--irix-origin', type=int, nargs=2, required=True, metavar=('X', 'Y'))
    parser.add_argument('--xiri-origin', type=int, nargs=2, required=True, metavar=('X', 'Y'))
    parser.add_argument('images', type=Path, nargs=4, help='IRIX pair followed by XiriBSD pair')
    args = parser.parse_args()
    ref, ref_motion = measure(args.images[:2], args.irix_origin)
    actual, motion = measure(args.images[2:], args.xiri_origin)
    for i, (a, b) in enumerate(zip(ref, actual)):
        # SGI and the native BT.601 converter round some channel values differently.
        if max(abs(x - y) for x, y in zip(a, b)) > 12:
            raise SystemExit(f'Bar {i + 1} differs: original IRIX {a}, XiriBSD {b}')
    print(f'Eight bars in reference order. Changed ramp pixels: IRIX {ref_motion}, XiriBSD {motion}.')
