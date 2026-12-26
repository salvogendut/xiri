#!/usr/bin/env python3
"""Compare two original IRIX and two XiriBSD vidtomem stills of the IRIS NTSC pattern."""
import argparse
import json

from PIL import Image, ImageChops


def changed(a, b):
    red, green, blue = ImageChops.difference(a, b).split()
    mask = ImageChops.lighter(ImageChops.lighter(red, green), blue)
    return a.width * a.height - mask.histogram()[0]


def check(paths, evo=False):
    sizes = ((640, 486), (720, 486)) if evo else ((640, 480),)
    images = []
    for path in paths:
        with Image.open(path) as source:
            if (source.format != 'SGI' or source.size not in sizes or source.mode != 'RGB'
                    or (images and source.size != images[0].size)):
                raise ValueError(f'{path} is {source.format} {source.size} {source.mode}')
            images.append(source.copy())
    width, height = images[0].size
    bar_rows, end = (324, height) if evo else (320, height - 2)
    bars = (0, 0, width, bar_rows)
    ramp = (0, bar_rows, width, end)
    black = (0, end, width, height)
    for path, image in zip(paths, images):
        if changed(images[0].crop(bars), image.crop(bars)):
            raise ValueError(f'{path} differs from original IRIX in the colour bars')
        if not evo and image.crop(black).getbbox():
            raise ValueError(f'{path} has non-black bottom border pixels')
    result = {}
    for name, first, second in [('irix', *images[:2]), ('xiribsd', *images[2:])]:
        motion = changed(first.crop(ramp), second.crop(ramp))
        if not motion:
            raise ValueError(f'{name} has two identical ramp samples')
        result[name] = {'width': first.width, 'height': first.height,
                        'changed_ramp_pixels': motion, 'colour_bar_pixels': width * bar_rows}
    return result


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--evo', action='store_true', help='check 640 or 720 × 486 Octane captures')
    parser.add_argument('images', metavar='SGI_IMAGE', nargs=4,
                        help='original IRIX pair followed by XiriBSD pair')
    args = parser.parse_args()
    print(json.dumps(check(args.images, args.evo), indent=2))
