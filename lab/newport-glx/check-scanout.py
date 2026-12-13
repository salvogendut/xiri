#!/usr/bin/env python3
"""Check IRIS monitor PNGs against the GL card, in physical screen coordinates."""
import argparse
from pathlib import Path
from PIL import Image, ImageChops

CARD = (100, 120, 356, 216)
COVER = (80, 20, 152, 68)  # Relative to the GL window


def read(directory, phase):
    with Image.open(directory / (phase + '.png')) as frame:
        return frame.convert('RGB')


def same(a, b, label):
    if a.size != b.size:
        raise ValueError(f'{label}: screen dimensions differ')
    difference = ImageChops.difference(a, b).getbbox()
    if difference:
        raise ValueError(f'{label}: changed pixels in {difference}')


def verify(directory, stock):
    before = read(directory, 'before-swap')
    reference = before.crop(CARD).crop(COVER)
    colors = reference.getcolors()
    if not colors or len(colors) != 1 or colors[0][1][2] < 240 or max(colors[0][1][:2]) > 5:
        raise ValueError('the second X client must cover the center in blue')
    expected_a = Image.new('RGB', (256, 96), (255, 0, 0))
    expected_b = Image.new('RGB', expected_a.size)
    for y in range(96):
        for x in range(256):
            rgb = ((x >> 4) * 17, ((255-x) >> 4) * 17, 51)
            if 32 <= x < 56 and 48 <= y < 80:
                rgb = (255, 0, 255)  # Software depth test kept the nearer fragment.
            expected_b.putpixel((x, y), rgb)
    for card in (expected_a, expected_b):
        card.paste(reference, COVER)
    for phase, card in [('A-visible', expected_a), ('B-drawn-behind-A', expected_a),
                        ('B-visible', expected_b), ('A-visible-again', expected_a)]:
        expected = before.copy()
        expected.paste(card, CARD)
        same(read(directory, phase), expected, phase)
    same(read(directory, 'after-swap'), read(stock, 'after-swap'), 'ordinary RGB888 presentation')
    print(f'{directory}: four scanouts match, including the rest of the screen; stock presentation restored')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('stock', type=Path)
    args = parser.parse_args()
    verify(args.probe, args.stock)
