#!/usr/bin/env python3
"""Compare two fixed Shuttle drags from measure-texture.py --shuttle-poses."""
import argparse
import hashlib
import json
from pathlib import Path

from PIL import Image, ImageChops


def captures(folder, scene):
    """Verify the original 300x300 model hashes before comparing a larger area."""
    x, y = scene['origin']
    ox, oy = scene['region']
    labels = ['rest', *(f'pose-{i:02}' for i in range(len(scene['steps'])))]
    hashes = scene['pose_rgb_sha256']
    if len(labels) != 13 or len(hashes) != len(labels) or len(set(hashes)) < 10:
        raise ValueError(f'{folder}: incomplete Shuttle drag')
    if (ox, oy) != (x+75, y+42) or x < 0 or y < 0:
        raise ValueError(f'{folder}: unexpected Shuttle sample region')
    for label, digest in zip(labels, hashes):
        path = folder / f'Shuttle-{label}.png'
        with Image.open(path) as raw:
            if x+515 > raw.width or y+426 > raw.height:
                raise ValueError(f'{path}: incomplete comparison area')
            rgb = raw.convert('RGB')
        model = rgb.crop((ox, oy, ox+300, oy+300))
        if hashlib.sha256(model.tobytes()).hexdigest() != digest:
            raise ValueError(f'{path}: model differs from saved digest')
        yield rgb.crop((x, y, x+515, y+426))


def compare(control, candidate):
    old, new = [json.loads((d/'result.json').read_text()) for d in (control, candidate)]
    if (old['irix'], old['board']) != (new['irix'], new['board']):
        raise ValueError('use the same IRIX release and board')
    left, right = old['scenes']['Shuttle'], new['scenes']['Shuttle']
    if left['steps'] != right['steps']:
        raise ValueError('different Shuttle mouse steps')
    different, larger, maxima = [], [], []
    for first, second in zip(captures(control, left), captures(candidate, right)):
        r, g, b = ImageChops.difference(first, second).split()
        # Count a changed pixel once even if multiple channels differ.
        delta = ImageChops.lighter(r, ImageChops.lighter(g, b))
        hist = delta.histogram()
        different.append(sum(hist[1:]))
        larger.append(sum(hist[2:]))
        maxima.append(delta.getextrema()[1])
    return dict(compared_pixels=515*426*len(maxima), different_pixels=different,
                larger_than_one=larger, maximum_channel_differences=maxima)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('control', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('--allow-rounding', action='store_true',
                        help='allow one RGB level when comparing lighting implementations')
    args = parser.parse_args()
    result = compare(args.control, args.candidate)
    print(json.dumps(result, indent=2))
    if max(result['maximum_channel_differences']) > int(args.allow_rounding):
        raise SystemExit('Shuttle pixels differ beyond the requested tolerance')


if __name__ == '__main__':
    main()
