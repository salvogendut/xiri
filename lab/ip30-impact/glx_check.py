"""Verify IMPACT swaps on scanout independently of Mesa and XGetImage."""
import json
import re
import subprocess
import time
from statistics import median

from PIL import Image, ImageChops

STAGES = ('second flip', 'third flip', 'patch flip', 'after read', 'covered',
          'moved before redraw', 'moved flip', 'closed')


def expected(stage):
    purple, orange, green = (98, 33, 178), (209, 82, 37), (49, 156, 98)
    image = Image.new('RGB', (1280, 1024))
    if stage == 'closed':
        return image
    box = (480, 364, 781, 664) if stage.startswith('moved') else (80, 64, 381, 364)
    colour = (purple if stage in ('second flip', 'patch flip') else
              green if stage in ('covered', 'moved flip') else orange)
    image.paste(colour, box)
    if stage == 'patch flip':
        image.paste((19, 229, 52), (152, 276, 165, 283))
    if stage == 'covered':
        # The calibrated Xorg screen's white scanout value is 254.
        image.paste((254, 254, 254), (120, 100, 180, 140))
    return image


def gears_visible(image):
    bounds = image.getbbox()
    if not bounds or bounds[0] < 80 or bounds[1] < 64 or bounds[2] > 380 or bounds[3] > 364:
        return False
    colours = image.crop(bounds).getcolors(300*300)
    return all(sum(n for n, rgb in colours if rgb[i] > 80 and
                   rgb[i] > max(rgb[(i+1) % 3], rgb[(i+2) % 3])) > 1500 for i in range(3))


def visible_gears(path):
    return visible_rgb(path, seconds=8, minimum=250)


def visible_rgb(path, *, seconds, minimum, warmup=0, report_span=False):
    """Count RGB images that survive two host polls after the warmup.

    For the Octane scenes, also report colour span and time between changes.
    """
    lines = path.read_text().splitlines()
    if not lines or lines[0] != 'us hash red green blue':
        raise ValueError('expected an observe-window --gears trace')
    start = warmup * 1_000_000
    stop = start + seconds * 1_000_000
    last_time, previous, stable = -1, None, None
    samples = changes = 0
    times = []
    low, high = [150**2]*3, [0]*3
    for line in lines[1:]:
        stamp, digest, *channels = line.split()
        t = int(stamp)
        if t < 0 or t <= last_time or not re.fullmatch('[a-f0-9]{16}', digest):
            raise ValueError('invalid scanout sample')
        last_time = t
        if t < start:
            continue
        if t >= stop:
            break
        # The observer samples every second pixel along each axis.
        counts = list(map(int, channels))
        if len(counts) != 3 or min(counts) < minimum or sum(counts) > 150**2:
            raise ValueError(f'partial or missing RGB model at {t} us')
        if digest == previous and stable != digest:
            changes += stable is not None
            if report_span:
                if stable is not None:
                    times.append(t - start)
                # The change in any one colour count is a lower bound on
                # the number of sampled pixels that changed classification.
                for i, count in enumerate(counts):
                    low[i] = min(low[i], count)
                    high[i] = max(high[i], count)
            stable = digest
        samples += 1
        previous = digest
    if not changes or last_time < stop:
        raise ValueError(f'need {seconds} seconds of visible motion')
    result = dict(changes=changes, seconds=seconds, samples=samples, visible_fps=changes/seconds)
    # Only use gaps between two confirmed changes. The first and last
    # partial intervals cannot be timed from this observation.
    if report_span and len(times) > 1:
        intervals = [(b-a, b) for a, b in zip(times, times[1:])]
        ordered = sorted(elapsed for elapsed, _ in intervals)
        result['gaps'] = dict(count=len(ordered), median_ms=median(ordered)/1000,
                              p95_ms=ordered[(95*len(ordered)-1)//100]/1000,
                              longest_ms=ordered[-1]/1000,
                              over_250ms_end_us=[end for dt, end in intervals if dt > 250000])
    if report_span:
        result['channel_span'] = max(b-a for a, b in zip(low, high))
    return result


def gamma_matches(image, powers):
    """Sample all DAC entries on scanout, independently of XGetImage."""
    for i in range(256):
        source = (i, 255-i, (73*i + 17) & 255)
        expected = tuple(int(255 * (v/255)**(1/g) + 0.5)
                         for v, g in zip(source, powers))
        if image.getpixel((5*i + 2, 512)) != expected:
            return False
    return True


def cursor_reference(x, y):
    """The cursor is composited at scanout with a hotspot at (3,1)."""
    ref = Image.new('RGB', (1280, 1024))
    for row in range(y-1, y+3):
        for i in range(16):
            col = x-3+i
            if row >= 0 and col >= 0 and (0xc67f >> i) & 1:
                rgb = (225, 35, 73) if (0x8431 >> i) & 1 else (22, 167, 203)
                ref.putpixel((col, row), rgb)
    return ref


def check(lab, ci, out, observer=None, board=None):
    start = lab.offset

    def wait(pattern):
        match = lab.wait(r'(?m)^(?:' + pattern + r'|OCTANE_X_RC=\d+|panic:.*)\n', 240)
        if not re.fullmatch(pattern, match[0].strip()):
            raise ValueError(f'IMPACT GLX check failed: {match[0]}')
        return match

    def capture(name, valid, timeout):
        path = out / (name + '.png')
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            reply = subprocess.run([ci, '--json', '--socket', lab.socket_path,
                                    'screenshot', path], check=True, timeout=10,
                                   capture_output=True, text=True)
            if json.loads(reply.stdout).get('fresh') is True:
                with Image.open(path) as raw:
                    image = raw.convert('RGB')
                if image.size == (1280, 1024) and valid(image):
                    return image
            time.sleep(.10)
        raise ValueError(f'unexpected IMPACT display at {name}')

    motion = {}
    if wait('IMPACT_CURSOR_(READY|UNAVAILABLE)')[1] == 'READY':
        for move, name, x, y in [('-1900 -1900', 'edge', 0, 0), ('83 79', 'inside', 83, 79)]:
            lab.monitor_command('ps2 mouse ' + move + ' 0')
            reference = cursor_reference(x, y)
            capture('cursor-' + name,
                    lambda im: not ImageChops.difference(im, reference).getbbox(), 6)
        lab.send('continue')
        motion['cursor_moves'] = int(wait(r'IMPACT_CURSOR_PASS (\d+)')[1])
    wait('IMPACT_LIGHTING_PASS')
    wait('IMPACT_MOTION_PASS')
    wait('IMPACT_POLYGON_PASS')
    wait('IMPACT_SPLIT_PASS')
    materials = wait(r'IMPACT_MATERIALS (\d+) (\d+)')
    blended, textured = map(int, materials.groups())
    # Two tests combine textures and blending. Solid IMPACT
    # declines both frames and only blends in the first window.
    expected_counts = (6, 18) if board == 'highimpact' else (2, 0)
    if (blended, textured) != expected_counts:
        raise ValueError(f'{board} drew {blended} blended and {textured} textured triangles')
    packed = wait(r'IMPACT_PACKED (\d+) (\d+)')
    if packed.groups() != ('3', '3'):
        raise ValueError(f'wrong packed depth paths: {packed.groups()}')
    strips = wait(r'IMPACT_STRIPS (\d+) (\d+) (\d+)')
    expected_strips = (384, 2, 0) if board == 'highimpact' else (0, 0, 0)
    if tuple(map(int, strips.groups())) != expected_strips:
        raise ValueError(f'{board} did not process lit strips: {strips[0]}')
    mapped = wait(r'IMPACT_MAPPED (\d+) (\d+) (\d+)')
    expected_mapped = (20, 2, 2) if board == 'highimpact' else (0, 0, 0)
    if tuple(map(int, mapped.groups())) != expected_mapped:
        raise ValueError(f'{board} did not replace a mapped list: {mapped[0]}')
    lists = wait(r'IMPACT_LISTS (\d+) (\d+) (\d+) (\d+) (\d+) (\d+)')
    actual, reused, listed, builds, plays, centres = map(int, lists.groups())
    meshes, expected_reuse = (8, 1) if board == 'highimpact' else (2, 0)
    if (centres <= 64 or actual != meshes * 216 + 2 * centres or
            reused != expected_reuse or listed != actual or not builds or
            not plays or builds + plays != meshes + 2):
        raise ValueError(f'{board} did not compile and replay GE lists: {lists[0]}')
    motion['lists'] = dict(triangles=listed, builds=builds, plays=plays,
                           sample_triangles=centres, mapped_triangles=int(mapped[1]),
                           strip_triangles=int(strips[1]))
    lit, retained = map(int, wait(r'IMPACT_OBJECTS (\d+) (\d+)').groups())
    # Two untextured meshes and 64 of the 160 subpixel triangles run
    # everywhere. High adds six textured meshes with one complete reuse.
    expected_objects = (8 * 216 + 64, 1) if board == 'highimpact' else (2 * 216 + 64, 0)
    if (lit, retained) != expected_objects:
        raise ValueError(f'{board} drew {lit} lit triangles, retained {retained} sets')
    wait('IMPACT_DISCONNECT_PASS')
    wait('IMPACT_READBACK_PASS')
    digests = dict(re.findall(r'SHA256 \(([^)]+)\) = ([a-f0-9]{64})',
                              lab.serial_text()[start:lab.offset]))
    if set(digests) != {'back.rgba', 'back.z', 'screen.rgb', 'z32-scenes.bin',
                        'color-scenes.bin', 'rows.bin', 'materials.bin', 'packed.bin',
                        'motion.bin', 'objects.bin', 'mapped.bin', 'strips.bin'}:
        raise ValueError('missing GLX readback checksums')
    for label, powers in [('DEFAULT', (1, 1, 1)), ('CUSTOM', (1.7, 1.2, 2)), ('RESET', (1, 1, 1))]:
        wait('IMPACT_GAMMA_' + label)
        capture('gamma-' + label.lower(), lambda image: gamma_matches(image, powers), 2.8)
    for stage in STAGES:
        wait('Newport window test: ' + stage)
        reference = expected(stage)
        capture(stage.replace(' ', '-'),
                lambda image: not ImageChops.difference(image, reference).getbbox(), 1.8)
    wait('IMPACT_GEARS_START')
    first = capture('gears', gears_visible, 8)
    capture('gears-moved', lambda im: gears_visible(im) and
            ImageChops.difference(im, first).getbbox(), 3)
    if observer:
        pid = (out/'emulator.pid').read_text().strip()
        trace = out/'gears-observed'
        with trace.open('w') as stream:
            subprocess.run([observer, pid, '80', '64', '9', '--gears'], stdout=stream,
                           check=True, timeout=15)
        motion['visible_gears'] = visible_gears(trace)
    counts = wait(r'IMPACT_GLX_PASS (\d+) (\d+) (\d+) (\d+)')
    transfers = re.search(r'(?m)^IMPACT_TRANSFERS (\d+) (\d+) (\d+) (\d+) (\d+)$',
                          lab.serial_text()[start:])
    if transfers:
        frames, deferred, superseded, downloads, faults = map(int, transfers.groups())
        if not (frames == deferred > 0 and superseded > 0 and 0 < faults <= downloads):
            raise ValueError(f'IMPACT readback regression: {transfers[0]}')
        motion['transfers'] = dict(frames=frames, deferred=deferred,
                                   superseded=superseded, downloads=downloads, faults=faults)
    return dict(readbacks=digests, stages=STAGES, blended=blended, textured=textured,
                lit_triangles=lit, retained_sets=retained, disconnected_clients=10,
                gamma_entries=256, lighting_programs=6,
                packed_swaps=int(packed[1]), packed_software=int(packed[2]),
                gears_swaps=int(counts[1]),
                gears_triangles=int(counts[2]), window_swaps=int(counts[3]),
                software_swaps=int(counts[4]), **motion)
