#!/usr/bin/env python3
"""Compare the synthetic IndyCam or Octane Personal Video bars and motion on IRIX and XiriBSD."""
import argparse
from pathlib import Path

from PIL import Image, ImageChops


def read_window(path, origin, width, height):
    x, y = origin
    with Image.open(path) as image:
        if image.format != 'PNG' or x < 0 or y < 0 or x + width > image.width or y + height > image.height:
            raise ValueError(f'{path}: expected a PNG containing the {width}×{height} preview')
        return image.crop((x, y, x + width, y + height)).convert('RGB')


def measure(paths, origin, recorder=False, evo_width=None):
    width, height = (320, 240) if recorder else (evo_width or 640, 486 if evo_width else 476)
    first, second = [read_window(path, origin, width, height) for path in paths]
    difference = ImageChops.difference(first, second)
    bounds = difference.getbbox()
    if evo_width:
        if not bounds or bounds[1] != 324 or bounds[3] != height:
            raise ValueError(f'{paths}: expected EVO motion in rows 324 through 485, found {bounds}')
    elif recorder:
        # The fitted widget can clip the last two rows. The moving ramp
        # starts two thirds of the way down on both desktops.
        if not bounds or bounds[1] != 160 or bounds[3] < 238:
            raise ValueError(f'{paths}: expected motion in the lower third, found {bounds}')
    elif not bounds or bounds[1] != 316 or bounds[3] != 474:
        raise ValueError(f'{paths}: expected motion in rows 316 through 473, found {bounds}')
    if not recorder and not evo_width and first.crop((0, 474, 640, 476)).getbbox():
        raise ValueError(f'{paths[0]}: expected two black bottom rows')
    channels = difference.split()
    mask = ImageChops.lighter(ImageChops.lighter(*channels[:2]), channels[2])
    motion = width * height - mask.histogram()[0]
    if evo_width and motion < width * (height - 324) // 2:
        raise ValueError(f'{paths}: insufficient EVO ramp motion ({motion} pixels)')
    return ([first.getpixel(((2 * i + 1) * width // 16, 50)) for i in range(8)],
            motion)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument('--evo', dest='evo_width', action='store_const', const=640,
                       help='check the 640×486 Octane camera preview')
    modes.add_argument('--evo-wide', dest='evo_width', action='store_const', const=720,
                       help='check a 720×486 Octane live input')
    modes.add_argument('--recorder', action='store_true', help='check the 320×240 Media Recorder raster')
    parser.add_argument('--irix-origin', type=int, nargs=2, required=True, metavar=('X', 'Y'))
    parser.add_argument('--xiri-origin', type=int, nargs=2, required=True, metavar=('X', 'Y'))
    parser.add_argument('images', type=Path, nargs=4, help='IRIX pair followed by XiriBSD pair')
    args = parser.parse_args()
    ref, ref_motion = measure(args.images[:2], args.irix_origin, args.recorder, args.evo_width)
    actual, motion = measure(args.images[2:], args.xiri_origin, args.recorder, args.evo_width)
    for i, (a, b) in enumerate(zip(ref, actual)):
        # SGI and the native BT.601 converter round some channel values differently.
        if max(abs(x - y) for x, y in zip(a, b)) > 12:
            raise SystemExit(f'Bar {i + 1} differs: original IRIX {a}, XiriBSD {b}')
    print(f'Eight bars in reference order. Changed ramp pixels: IRIX {ref_motion}, XiriBSD {motion}.')
