#!/usr/bin/env python3
"""Check IRIS monitor PNGs against the GL card, in physical screen coordinates."""
import argparse
from pathlib import Path
import re
import struct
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


def verify(directory, stock, perspective=False):
    before = read(directory, 'before-swap')
    reference = before.crop(CARD).crop(COVER)
    colors = reference.getcolors()
    if not colors or len(colors) != 1 or colors[0][1][2] < 240 or max(colors[0][1][:2]) > 5:
        raise ValueError('the second X client must cover the center in blue')
    expected_a = Image.new('RGB', (256, 96), (255, 0, 0))
    expected_b = Image.new('RGB', expected_a.size)
    for y in range(96):
        for x in range(256):
            t = (x + .5) / 256
            red = round(255 * t / (4 - 3 * t)) if perspective else x
            rgb = ((red >> 4) * 17, ((255-red) >> 4) * 17, 51)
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


def verify_board(directory, log):
    a = read(directory, 'A-visible')
    same(a, read(directory, 'B-drawn-behind-A'), 'draw to hidden B')
    same(a, read(directory, 'A-visible-again'), 'flip back to A')
    b = read(directory, 'B-visible')
    expected = a.copy()
    boxes = re.findall(r'Newport board box: (\d+) (\d+) (\d+) (\d+) ([0-9a-f]{8})', log.read_text())
    if not boxes:
        raise ValueError('missing reference checksums from the board swap')
    pixels = 0
    for *bounds, checksum in boxes:
        box = tuple(map(int, bounds))
        left, top, right, bottom = box
        if not (0 <= left < right <= a.width and 0 <= top < bottom <= a.height):
            raise ValueError(f'invalid visible box {box}')
        same(a.crop(box), Image.new('RGB', (right-left, bottom-top), 'red'), 'buffer A')
        region = b.crop(box)
        digest = 2166136261
        for red, green, blue in struct.iter_unpack('BBB', region.tobytes()):
            if red % 17 or green % 17 or blue % 17:
                raise ValueError(f'non-RGB444 pixel in {box}')
            word = (red >> 4) << 8 | (green >> 4) << 4 | (blue >> 4)
            digest = ((digest ^ word) * 16777619) & 0xffffffff
        if digest != int(checksum, 16):
            raise ValueError(f'physical buffer B differs from the Mesa reference in {box}')
        expected.paste(region, box)
        pixels += region.width * region.height
    same(b, expected, 'screen outside the visible board')
    print(f'{directory}: {pixels} displayed board pixels checked in {len(boxes)} clip boxes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('stock', type=Path, nargs='?')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--perspective', action='store_true')
    mode.add_argument('--board-log', type=Path, help='Xorg log from one full-size Maze probe')
    args = parser.parse_args()
    if args.board_log and not args.stock:
        verify_board(args.probe, args.board_log)
    elif args.stock and not args.board_log:
        verify(args.probe, args.stock, args.perspective)
    else:
        parser.error('specify a stock capture directory or --board-log')
