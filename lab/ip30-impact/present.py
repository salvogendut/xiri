"""Compare every displayed RGB byte with genfb after each GE11 swap."""
import hashlib
import json
import re
import subprocess
import time

from PIL import Image


def check_present(lab, ci, out, board):
    start = lab.offset

    def wait(pattern):
        match = lab.wait(r'(?m)^(?:' + pattern + r'|OCTANE_X_RC=\d+|panic:.*|'
                         r'.*HQ4 (?:presentation|readback|page flip) timeout.*)\n', 150)
        if not re.fullmatch(pattern, match[0].strip()):
            raise ValueError(f'presentation failed: {match[0]}')
        return match

    def scanout(path, sample, expected):
        deadline = time.monotonic() + 5
        observed = None
        while time.monotonic() < deadline:
            reply = subprocess.run([ci, '--json', '--socket', lab.socket_path,
                                    'screenshot', path], check=True, timeout=10,
                                   capture_output=True, text=True)
            if json.loads(reply.stdout).get('fresh') is True:
                with Image.open(path) as raw:
                    rgb = raw.convert('RGB')
                observed = sample(rgb)
                if observed == expected:
                    return rgb
            time.sleep(.10)
        raise ValueError(f'{path.name} display {observed} != expected {expected}')

    def digest(rgb):
        data = bytearray(rgb.tobytes('raw', 'XRGB'))
        data[::4] = bytes(len(data)//4)
        return hashlib.sha256(data).hexdigest()

    def store_pixels(rgb):
        return rgb.getpixel((1279, 1023)), rgb.getpixel((323, 322))

    wait('IP30_FP_DELAY_PASS')
    wait('HQ4_REJECT_PASS')
    cases = []
    tram = board == 'highimpact'
    windows = [(117, 203, 413, 239)] * 2 + [(867, 785, 413, 239)] + [(0, 0, 896, 696)] * 4
    windows += [(867, 785, 413, 239)] * 9
    windows.extend([windows[0], windows[0], windows[2]])
    order = [16, *range(9), 14, 15]
    if tram:
        order.extend(range(9, 14))
    order.extend([17, 18])
    colours = ((24, 64, 98), (72, 96, 114), (120, 128, 130))
    for i in order:
        x, y, w, h = windows[i]
        if i == 5:
            wait(f'HQ4_TRAM {int(tram)}')
            if not tram:
                continue
        if i == 17:
            # Observe the two aliases before the guest hashes the framebuffer.
            for j, colour in enumerate(colours):
                wait(f'HQ4_STORE {j}')
                scanout(out / f'store-{j}.png', store_pixels, (colour, (255, 255, 255)))
                lab.send('continue')
        match = wait(fr'FRAME {i} ([0-9a-f]{{8}}) ([0-9a-f]{{8}}) ([0-9a-f]{{8}}) ([0-9a-f]{{64}})')
        path = out / f'present-{i}.png'
        observed = match[4]
        rgb = scanout(path, digest, observed)
        near = (0, 255 if i in (1, 2) else 0, 255)
        samples = {(x, y): (0, 255, 0), (x+w//2, y+h//2): near,
                   (x+w//2, y+h-1): (255, 0, 0), (925, 222): (33, 53, 75)}
        if i in (1, 2):
            samples[0, 0] = (241, 173, 72)
        if i == 2:
            samples[323, 322] = near
        if 4 <= i <= 6:
            centre, bottom = {
                4: ((127, 0, 127), (127, 127, 0)),
                5: ((128, 64, 165), (255, 128, 64)),
                6: ((255, 255, 255), (255, 255, 255)),
            }[i]
            samples[x+w//2, y+h//2] = centre
            samples[x+w//2, y+h-1] = bottom
        if i == 0 and observed != cases[0]:
            raise ValueError('GE lighting changed the reference triangle or its depth')
        if 7 <= i <= 15:
            black, white = (0, 0, 0), (255, 255, 255)
            samples[x, y] = samples[x+w-1, y+h-1] = black
            samples[x+w//2, y+h-1] = black
            if i in (14, 15) and observed != cases[-1]:
                raise ValueError(f'frame {i} left stale pixels on a reused page')
            if 10 <= i <= 13:
                samples.pop((x+w//2, y+h//2))
                last = (193, 62, 135) if i == 10 else (26, 243, 71)
                for j in range(32):
                    color = (17*(j % 16), 17*(j // 16), 17*(15 - j % 16))
                    samples[x+w*(2*j+1)//64, y+h//2] = color if j < 31 else last
            elif i == 9:
                # Check both sides of the texture seam, away from edges.
                samples.pop((x+w//2, y+h//2))
                for dx in (15, 98, 186, 218, 278, 395):
                    samples[x+dx, y+h//2] = (255, 0, 0) if dx < w//2 else (0, 0, 255)
            else:
                samples[x+w//2, y+h//2] = white if i == 7 else black
                samples[x+3*w//4, y+h//2] = black if i == 7 else white
        if i in (17, 18):
            # materials() left the first triangle white.
            samples = {(116, 203): (18, 87, 155), (x+w//2, y+h//2): (255, 255, 255)}
            if i == 17:
                samples.update({(117, 203): (0, 255, 0), (118, 203): (255, 187, 51)})
            else:
                samples.update({(117, 203): (255, 255, 0), (x, y): (255, 0, 0)})
        for position, expected in samples.items():
            if rgb.getpixel(position) != expected:
                raise ValueError(f'frame {i} at {position}: {rgb.getpixel(position)} != {expected}')
        cases.append(observed)
        lab.send('continue')
    wait('HQ4_PRESENT_PASS')
    # 2 small images, 2 seam formats and the initial 32 slots. Then
    # all 32 repeat, 31 survive a single edit and 1 survives each move.
    loads = 36 + 1 + 31 * 2 if tram else 0
    reused = 32 + 31 + 1 * 2 if tram else 0
    wait(r'hq4fb0 GE lit +1 +.*')
    wait(fr'hq4fb0 GE loads +{loads} +.*')
    wait(fr'hq4fb0 GE reused +{reused} +.*')
    transfers = {k: int(wait(fr'hq4fb0 GE {k} +(\d+) +.*')[1])
                 for k in ('deferred', 'superseded', 'downloads', 'faults')}
    # 30 replacements of a 696-row window, each spanning 44 bands.
    if (transfers['deferred'] != 37 or transfers['superseded'] < 30 * 44 or
            not 0 < transfers['faults'] <= transfers['downloads']):
        raise ValueError(f'unexpected deferred readback counters {transfers}')
    log = lab.serial_text()[start:]
    # Older kernels perform a full comparison on every worker pass.
    skipped = re.search(r'(?m)^hq4fb0 GE skipped +(\d+) ', log)
    if skipped:
        transfers['skipped'] = int(skipped[1])
        if not transfers['skipped']:
            raise ValueError('no clean bands skipped during deferred presentation')
    elapsed = int(re.search(r'PRESENT_MS (\d+)', log)[1])
    return dict(mapped_xrgb_sha256=cases, repeated_frames=30, milliseconds=elapsed, **transfers,
                alias_stores=len(colours),
                lit_triangles=1, source_alpha=True, tram=tram, loaded_images=loads, reused_images=reused)
