"""Compare visible HQ4 updates with independent RGB images and vmstat counters."""
import hashlib
import json
import re
import statistics
import subprocess
import time

from PIL import Image, ImageChops

DISPLAY = (1280, 1024)
COUNTERS = ('changed spans', 'PIO spans', 'fills', 'DMA uploads', 'DMA bytes',
            'FIFO stalls', 'DMA stalls')


def pixels(pattern, size):
    if pattern < 2:
        return Image.new('RGB', size, ('#21354b', '#f4a139')[pattern])
    if pattern == 4:
        line = pixels(0, size)
        for x in (0, 426, 853, 1279):
            line.putpixel((x, 0), (244, 161, 57))
        return line
    image = Image.new('RGB', size)
    image.putdata([((17 + x + 3*y) & 255, (43 + 5*x + y) & 255, (155 ^ x ^ y) & 255)
                   for y in range(size[1]) for x in range(size[0])])
    return image if pattern == 2 else ImageChops.invert(image)


def counters(text):
    result = {}
    for key in COUNTERS:
        matches = re.findall(r'^hq4fb0 ' + key + r'\s+(\d+)\s', text, re.M)
        if len(matches) != 1:
            raise ValueError(f'expected one hq4fb0 {key} counter, got {matches}')
        result[key] = int(matches[0])
    return result


def validate(mode, cases):
    if mode == 'legacy':
        return
    for name, result in cases.items():
        stats = result['events']
        if min(stats.values()) < 0 or not stats['changed spans']:
            raise ValueError(f'{name} has invalid counters: {stats}')
        if mode == 'pio' and (stats['DMA uploads'] or stats['DMA bytes']):
            raise ValueError(f'unexpected DMA during {name}')
    for name in ('first', 'tiny', 'last'):
        stats = cases[name]['events']
        if not stats['PIO spans'] or stats['DMA uploads'] or stats['DMA bytes']:
            raise ValueError(f'{name} did not use only PIO for mixed pixels')
    sparse = cases['sparse']['events']
    if (sparse['changed spans'] != 4 or sparse['PIO spans'] != 4 or
            sparse['fills'] or sparse['DMA uploads'] or sparse['DMA bytes']):
        raise ValueError(f'expected four separate sparse PIO spans: {sparse}')
    if not cases['solid']['events']['fills']:
        raise ValueError('missing solid fill')
    for name in ('odd', 'edge', 'mixed'):
        stats = cases[name]['events']
        if mode == 'dma' and not (stats['DMA uploads'] and stats['DMA bytes']):
            raise ValueError(f'{name} did not use DMA')
        if mode == 'pio' and not stats['PIO spans']:
            raise ValueError(f'{name} did not use PIO')
    mixed = cases['mixed']['events']
    # Each of eight fully different frames accounts for every 32-pixel span.
    # A worker interleaved with a row copy may split the damage further.
    payload = 8 * 640 * 384 * 4
    if (mixed['changed spans'] * 128 < payload or
            mixed['DMA bytes'] + mixed['PIO spans'] * 128 < payload):
        raise ValueError(f'incomplete mixed frame accounting: {mixed}')


def check_uploads(lab, ci, out, mode):
    def wait(marker, timeout=30):
        match = lab.wait(r'\n(' + marker + r'|OCTANE_X_RC=\d+|panic:|.*HQ4 upload timeout.*)\n',
                         timeout)
        if match[1] != marker:
            raise RuntimeError(f'{marker} failed: {match[1]}')

    def read_stats():
        if mode == 'legacy':
            return {}
        start = lab.offset
        lab.send('stats')
        wait('HQ4_STATS')
        return counters(lab.serial_text()[start:lab.offset])

    def verify(path):
        # Wait for the whole display, including previously painted regions.
        deadline = time.monotonic() + 15
        difference = None
        while time.monotonic() < deadline:
            reply = subprocess.run([ci, '--json', '--socket', lab.socket_path,
                                    'screenshot', path], check=True, timeout=10,
                                   capture_output=True, text=True)
            if json.loads(reply.stdout).get('fresh') is True:
                with Image.open(path) as frame:
                    if frame.size != DISPLAY:
                        raise ValueError(f'unexpected display size {frame.size}')
                    rgb = frame.convert('RGB')
                difference = ImageChops.difference(expected, rgb).getbbox()
                if difference is None:
                    return hashlib.sha256(rgb.tobytes()).hexdigest()
            time.sleep(.05)
        raise ValueError(f'{path.name} did not match, differing bounds {difference}')

    def draw(pattern, x, y, image, timed=False):
        w, h = image.size
        expected.paste(image, (x, y))
        lab.send(f'{pattern} {x} {y} {w} {h}')
        wait('HQ4_ARMED')
        start = time.monotonic()
        lab.send('go')
        if timed:
            path = out/'upload-sample.png'
            target = image.tobytes()
            while time.monotonic() - start < 15:
                reply = lab.monitor_command(f'screen shot {path} {x} {y} {w} {h}')
                if 'saved ' not in reply:
                    raise RuntimeError(reply)
                with Image.open(path) as frame:
                    if frame.size == image.size and frame.convert('RGB').tobytes() == target:
                        elapsed = round(1000 * (time.monotonic() - start), 2)
                        break
                time.sleep(.01)
            else:
                raise TimeoutError('mixed upload did not reach scanout')
        wait('HQ4_DRAWN')
        if timed:
            return elapsed

    def record(name):
        nonlocal before
        digest = verify(out/f'upload-{name}.png')
        after = read_stats()
        cases[name] = dict(rgb_sha256=digest, events={k: after[k] - before[k] for k in after})
        before = after

    wait('HQ4_READY', 240)
    expected = Image.new('RGB', DISPLAY)
    draw(0, 0, 0, pixels(0, DISPLAY))
    verify(out/'upload-clear.png')
    before = read_stats()
    cases = {}
    for name, pattern, x, y, w, h in (
            ('odd', 2, 117, 203, 413, 239), ('first', 1, 0, 0, 1, 1),
            ('tiny', 3, 5, 15, 13, 1), ('last', 1, 1279, 1023, 1, 1),
            ('edge', 3, 1103, 991, 177, 33), ('solid', 1, 96, 16, 640, 64)):
        draw(pattern, x, y, pixels(pattern, (w, h)))
        record(name)

    # Every byte changes between successive samples. Check the entire
    # rectangle for each sample and the entire frame immediately afterwards.
    images = [pixels(p, (640, 384)) for p in (2, 3)]
    elapsed = []
    for i in range(8):
        elapsed.append(draw(2 + i % 2, 320, 288, images[i % 2], timed=True))
    record('mixed')
    # Four changes meet the count threshold but leave a wide clean gap.
    draw(4, 0, 128, pixels(4, (DISPLAY[0], 1)))
    record('sparse')
    lab.send('done')
    validate(mode, cases)
    return dict(mode=mode, cases=cases, warmup_ms=elapsed[0], samples_ms=elapsed[1:],
                median_ms=statistics.median(elapsed[1:]))
