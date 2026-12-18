#!/usr/bin/env python3
"""Check IRIS monitor PNGs against the GL card, in physical screen coordinates."""
import argparse
from pathlib import Path
import re
from statistics import median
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


def verify(directory, stock, perspective=False, zpattern=False):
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
    if zpattern:
        masks = (0, 0x80000000, 1, 0x43869bc2, 0xaaaaaaaa, 0xffffffff, 0x81cc783f)
        for row, mask in enumerate(masks):
            for dx in range(27 if row == len(masks) - 1 else 65):
                if mask & (0x80000000 >> (dx % 32)):
                    rgb = (16 + 3 * dx, 224 - 3 * dx, 240)
                    expected_b.putpixel((7 + dx, 3 + row), tuple((v >> 4) * 17 for v in rgb))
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
    text = log.read_text()
    boxes = re.findall(r'Newport board box: (\d+) (\d+) (\d+) (\d+) ([0-9a-f]{8})', text)
    pixels = verify_boxes(a, b, boxes, check_red=True)
    print(f'{directory}: {pixels} displayed board pixels checked in {len(boxes)} clip boxes')
    if 'Newport board replay:' not in text:
        return
    verify_replay(text, pixels)


def verify_replay(text, pixels):
    audit = re.findall(r'Newport board audit: valid=1 differing_pixels=0 total=(\d+)', text)
    if audit != [str(pixels)]:
        raise ValueError('timed board must display the entire audited frame')
    samples = re.findall(r'Newport board replay: (idle|fifo) (\d+) (\d+) (\d+) us', text)
    if text.count('Newport board replay:') != 10 or [int(s[1]) for s in samples] != list(range(1, 11)):
        raise ValueError('expected ten consecutive board replay samples')
    mode, _, count, _ = samples[0]
    submitted = re.findall(r'Newport post-depth: submitted (\d+) Mesa spans to REX3', text)
    if submitted != [count] or any(s[0] != mode or s[2] != count for s in samples):
        raise ValueError('inconsistent board replay mode or command count')
    durations = [int(s[3]) / 1000 for s in samples]
    if not int(count) or not min(durations):
        raise ValueError('board replays must have spans and positive elapsed time')
    print(f'{mode}, {count} spans, replay only: median {median(durations):.3f} ms '
          f'(range {min(durations):.3f} to {max(durations):.3f} ms)')


def verify_boxes(background, displayed, boxes, check_red=False):
    if not boxes:
        raise ValueError('missing reference checksums from the swap')
    expected = background.copy()
    pixels = 0
    for *bounds, checksum in boxes:
        box = tuple(map(int, bounds))
        left, top, right, bottom = box
        if not (0 <= left < right <= background.width and 0 <= top < bottom <= background.height):
            raise ValueError(f'invalid visible box {box}')
        if check_red:
            same(background.crop(box), Image.new('RGB', (right-left, bottom-top), 'red'), 'buffer A')
        region = displayed.crop(box)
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
    same(displayed, expected, 'screen outside the visible drawable')
    return pixels


def verify_gears(directory, log):
    text = log.read_text()
    background = read(directory, 'gear-1')
    distinct = set()
    for n in range(1, 9):
        boxes = re.findall(rf'Newport gears box {n}: (\d+) (\d+) (\d+) (\d+) ([0-9a-f]{{8}})', text)
        if verify_boxes(background, read(directory, f'gear-{n}'), boxes) != 300 * 300:
            raise ValueError('expected the entire glxgears window to be visible')
        distinct.add(tuple(box[-1] for box in boxes))
    if len(distinct) < 2:
        raise ValueError('all glxgears frames were identical')
    print(f'{directory}: 8 physical scanouts matched, {len(distinct)} distinct frames')


def verify_window(directory, stock, native=False):
    for phase in ('after-read', 'covered', 'moved-before-redraw', 'closed'):
        same(read(directory, phase), read(stock, phase), phase)
    for phase, x, y, color in [('second-flip', 80, 64, (98, 33, 178)),
                               ('third-flip', 80, 64, (209, 82, 37)),
                               ('patch-flip', 80, 64, (98, 33, 178)),
                               ('moved-flip', 480, 364, (49, 156, 98))]:
        expected = read(stock, phase)
        expected.paste(tuple((c >> 4) * 17 for c in color), (x, y, x+301, y+300))
        if phase == 'patch-flip':
            expected.paste((17, 238, 51), (x+72,y+212,x+85,y+219))
        same(read(directory, phase), expected, phase)
    if native:
        # Check the displayed RGB888 channels independently of the X server.
        # A stock control with the same swapped channels would otherwise pass.
        for phase, box, color in [
                ('after-read', (80, 64, 381, 364), (209, 82, 37)),
                ('covered', (195, 115, 380, 360), (49, 156, 98)),
                ('moved-before-redraw', (480, 364, 781, 664), (209, 82, 37))]:
            shown = read(directory, phase).crop(box)
            same(shown, Image.new('RGB', shown.size, color), phase+' RGB888')
    print(f'{directory}: eight window lifecycle scanouts matched')


def verify_live(directory):
    times = [float(t) for t in (directory/'seconds.txt').read_text().splitlines()]
    if len(times) != 24 or any(b <= a for a, b in zip(times, times[1:])):
        raise ValueError('invalid capture times')
    frames = []
    for n in range(len(times)):
        frame = read(directory, f'gear-{n:02}').crop((80, 64, 380, 364))
        colors = frame.getcolors(4096)
        if not colors or len(colors) < 8 or any(c % 17 for _, rgb in colors for c in rgb):
            raise ValueError(f'frame {n} is missing the RGB444 gears')
        frames.append(frame)
    changed = sum(ImageChops.difference(a, b).getbbox() is not None
                  for a, b in zip(frames, frames[1:]))
    if changed < 2:
        raise ValueError('no sustained movement')
    durations = [round(1000*(b-a)) for a, b in zip(times,times[1:])]
    frames[0].save(directory/'gears.gif', save_all=True, append_images=frames[1:],
                   duration=durations + [durations[-1]], loop=0, disposal=2)
    print(f'{changed} changing positions in {times[-1]-times[0]:.2f}s of RGB444 scanout')


def board_share(region, label, minimum):
    area = region.width * region.height
    colors = region.getcolors(area)
    gold = sum(n for n, (r, g, b) in colors if r > 100 and r > 1.3*b and g > b)
    blue = sum(n for n, (r, g, b) in colors if b > 100 and b > 1.3*r and g > r)
    if gold < area * minimum or blue > area / 20:
        raise ValueError(f'{label}: {gold}/{area} gold pixels, {blue}/{area} blue')
    return gold / area


def verify_board_frame(frame, origin, n):
    # Keep the original central sample for comparisons. Check the top and
    # bottom as well. A partial redraw can leave the entire center gold.
    x, y = origin
    if x < 0 or y < 0 or x + 900 > frame.width or y + 700 > frame.height:
        raise ValueError(f'frame {n}: Maze window outside scanout')
    center = frame.crop((x+228, y+208, x+608, y+408))
    share = board_share(center, f'frame {n}', .5)
    # The moving board is trapezoidal. Allow for the margins at the ends,
    # the holes, shadows, ball, and pointer during the standard drag.
    for top in range(88, 632, 100):
        bottom = min(top + 100, 632)
        band = frame.crop((x+205, y+top, x+690, y+bottom))
        board_share(band, f'frame {n}, rows {top}..{bottom-1}', .4)
    return center, share


def verify_maze_drag(directory, origin):
    previous = None
    changed = 0
    shares = []
    files = sorted(directory.glob('board-*.png'))
    if len(files) not in (12, 72) or any(
            path.name != f'board-{n:02}.png' for n, path in enumerate(files)):
        raise ValueError('expected 12 or 72 consecutive board captures starting at 00')
    for n in range(len(files)):
        region, share = verify_board_frame(read(directory, f'board-{n:02}'), origin, n)
        shares.append(share)
        if previous is not None and ImageChops.difference(region, previous).getbbox():
            changed += 1
        previous = region
    if changed < 2:
        raise ValueError('the gold board did not move')
    print(f'{len(files)} gold board captures, {changed} changing transitions, '
          f'{min(shares):.0%} to {max(shares):.0%} gold in the sampled region')


def verify_maze_restore(directory, coords):
    """Compare one stationary board during an X11 read, overlap and move."""
    origin, moved = coords[:2], coords[2:]
    if origin == moved:
        raise ValueError('the window must move')

    def board(name, position):
        frame = read(directory, 'maze-' + name)
        if name != 'covered':
            verify_board_frame(frame, position, name)
        x, y = position
        # Exclude the two-pixel border and compare at scanout precision.
        return frame.crop((x+2, y+2, x+898, y+698)).point(lambda c: c >> 4)

    before = board('readback', origin)
    covered = board('covered', origin)
    cover = ImageChops.difference(before, covered).getbbox()
    if not cover or min(cover[2]-cover[0], cover[3]-cover[1]) <= 16:
        raise ValueError('the cover did not overlap the board')
    same(before, board('uncovered', origin), 'after exposure')
    after = board('moved', moved)
    # Moving by the title bar takes the red and white pointer off the
    # drawable. Accept only pixels of the old pointer, in a single box.
    changed = ImageChops.difference(before, after).getbbox()
    if changed:
        x0, y0, x1, y1 = changed
        if x1-x0 > 16 or y1-y0 > 16 or any(
                before.getpixel((x, y)) not in ((15, 0, 0), (15, 15, 15))
                for y in range(y0, y1) for x in range(x0, x1)
                if before.getpixel((x, y)) != after.getpixel((x, y))):
            raise ValueError(f'board changed after move in {changed}')
    print('896x696 gold board restored at RGB444 precision after overlap and move')


def verify_observer(path):
    """Count stable changes in a 30-second window starting at the first movement."""
    lines = path.read_text().splitlines()
    if not lines or lines[0] != 'us hash gold0 gold1 gold2 gold3 gold4 gold5 blue':
        raise ValueError('expected observe-window output')
    # One sample every two pixels, six bands with 50..22 sampled rows.
    areas = (3600,) * 5 + (1584,)
    times, changes = [], []
    previous = confirmed = None
    for line in lines[1:]:
        stamp, digest, *values = line.split()
        t = int(stamp)
        if t < 0 or (times and t <= times[-1]):
            raise ValueError('non-monotonic observer timestamps')
        if len(values) != 7 or not re.fullmatch('[0-9a-f]{16}', digest):
            raise ValueError('invalid observer sample')
        *gold, blue = map(int, values)
        if any(not .4 * area <= n <= area for n, area in zip(gold, areas)):
            raise ValueError(f'partial or off-color board at {t} us')
        if not 0 <= blue <= sum(areas) / 20 or blue + sum(gold) > sum(areas):
            raise ValueError(f'invalid or blue board at {t} us')
        # A transient image, visible for a single poll, is not a new frame.
        if previous == digest and confirmed != digest:
            if confirmed is not None:
                changes.append(times[-1])
            confirmed = digest
        times.append(t)
        previous = digest
    if not changes or changes[0] < 1_000_000:
        raise ValueError('need a stationary second followed by visible motion')
    stop = changes[0] + 30_000_000
    if times[-1] < stop:
        raise ValueError('need a complete 30 seconds from first motion')
    changes = [t for t in changes if t < stop]
    gaps = [b-a for a, b in zip(times, times[1:])]
    print(f'{len(changes)} confirmed changes in 30 s, {len(changes)/30:.2f} visible FPS, '
          f'{len(times)} samples, median gap {median(gaps)/1000:.2f} ms, '
          f'maximum gap {max(gaps)/1000:.2f} ms')
    return dict(changes=len(changes), seconds=30, visible_fps=len(changes)/30,
                samples=len(times), median_us=median(gaps), maximum_us=max(gaps))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('stock', type=Path, nargs='?')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--observer', action='store_true', help='check a host observe-window log')
    mode.add_argument('--maze-restore', nargs=4, type=int, metavar=('X', 'Y', 'NEW_X', 'NEW_Y'),
                      help='check the same Maze board after overlap and movement')
    mode.add_argument('--gears-live', action='store_true')
    mode.add_argument('--native-window', action='store_true')
    mode.add_argument('--maze-drag', type=int, nargs=2, metavar=('WINDOW_X','WINDOW_Y'))
    mode.add_argument('--window', action='store_true')
    mode.add_argument('--perspective', action='store_true')
    mode.add_argument('--zpattern', action='store_true', help='check the masked gradient rows')
    mode.add_argument('--board-log', type=Path, help='Xorg log from one full-size Maze probe')
    mode.add_argument('--gears-log', type=Path, help='Xorg log from the glxgears capture')
    args = parser.parse_args()
    if args.observer:
        if args.stock:
            parser.error('--observer takes only one log')
        verify_observer(args.probe)
    elif args.maze_restore:
        if args.stock:
            parser.error('--maze-restore takes only one capture directory')
        verify_maze_restore(args.probe, args.maze_restore)
    elif args.maze_drag and not args.stock:
        verify_maze_drag(args.probe, args.maze_drag)
    elif args.gears_live and not args.stock:
        verify_live(args.probe)
    elif (args.window or args.native_window) and args.stock:
        verify_window(args.probe, args.stock, args.native_window)
    elif args.gears_log and not args.stock:
        verify_gears(args.probe, args.gears_log)
    elif args.board_log and not args.stock:
        verify_board(args.probe, args.board_log)
    elif args.stock and not (args.board_log or args.gears_log or args.gears_live):
        verify(args.probe, args.stock, args.perspective, args.zpattern)
    else:
        parser.error('supply a stock capture directory or a capture log')
