#!/usr/bin/env python3
"""Measure visible XScreenSaver motion and GE11 work on one disposable Octane."""

import argparse
import json
import os
from pathlib import Path
import re
import signal
import subprocess
import sys
import time
from types import SimpleNamespace

from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'lab/ip30-impact'), str(ROOT / 'scripts')]
from check_io import copy_bundle, verified_profile
from desktop_check import login, move, saver
from maze_check import use_stock_xdm
from xiri_lab import Guest, sha256


DEMOS = 'gears pipes morph3d superquadrics rubik cage stairs moebius hypertorus glmatrix'.split()
ACCELERATED = frozenset(('gears', 'pipes', 'morph3d', 'superquadrics', 'rubik'))


def fixed_scenes(media):
    """Only label the comparison disc repeatable if it seeds both initialisers."""
    patch = media / 'disc/source/fixed-scenes.patch'
    if not patch.is_file():
        return False
    expected = Path(__file__).with_name('fixed-scenes.patch')
    if patch.read_bytes() != expected.read_bytes():
        raise ValueError('rebuild the comparison disc with the current fixed-scenes.patch')
    return True


def check_acceleration(board, name, ge, *, stock=False):
    """Require known working paths while allowing more clients to gain them."""
    if stock:
        return f'{name} submitted geometry with stock Mesa' if any(ge.values()) else None
    textured = name == 'stairs' and board in ('high', 'highimpact')
    if name in ACCELERATED or textured:
        if not (ge['frames'] and ge['triangles']):
            return f'{name} submitted no geometry on {board}'
        if textured and not ge.get('textured'):
            return f'{name} submitted no textured triangles on {board}'
    return None


def changes(trace, seconds):
    """Count a new image only after two consecutive samples agree."""
    previous = confirmed = None
    samples = updates = 0
    with trace.open() as stream:
        if next(stream, '').split() != ['us', 'hash', 'red', 'green', 'blue']:
            raise ValueError('unexpected observe-window output')
        last = -1
        for line in stream:
            stamp, digest, _, _, _ = line.split()
            stamp = int(stamp)
            if stamp <= last:
                raise ValueError('timestamps must increase')
            last = stamp
            if stamp > seconds * 1_000_000:
                break
            samples += 1
            if previous == digest and digest != confirmed:
                if confirmed is not None:
                    updates += 1
                confirmed = digest
            previous = digest
    if last < seconds * 1_000_000:
        raise ValueError('incomplete scanout trace')
    return samples, updates


def counters(guest):
    text = guest.read_text('vmstat -ev | grep "^hq4fb0 GE "')
    values = {k: int(v) for k, v in re.findall(r'^hq4fb0 GE (.*?)\s+(\d+)\s', text, re.M)}
    if not {'frames', 'triangles'} <= values.keys():
        raise ValueError('missing GE counters')
    return values


def locate(guest, name):
    deadline = time.monotonic() + 60
    while time.monotonic() < deadline:
        tree = guest.read_text('xwininfo -root -tree | grep XScreenSaver || true')
        for line in tree.splitlines():
            if f'("{name}"' not in line:
                continue
            match = re.search(r'(0x[0-9a-f]+).*320x320[+].*?\+(\d+)\+(\d+)\s*$', line)
            if match:
                return match[1], int(match[2]) + 10, int(match[3]) + 10
        time.sleep(1)
    raise RuntimeError(f'{name} did not map a 320x320 window')


def measure(guest, args, name):
    out = args.output
    delay = " -delay 0" if args.no_delay else ""
    # The disposable disk supplies the authenticated unprivileged user.
    # Run the same launcher and disc contents used in a manual test.
    guest.command(f'test "$(sha256 -q /CDROM/{name})" = {sha256(args.media/"disc"/name)}')
    guest.command(f'su xiritest -c "exec env DISPLAY=$DISPLAY XAUTHORITY=$XAUTHORITY '
                  f'sh /CDROM/run {name} -geometry 320x320+452+312{delay}" '
                  f'</dev/null >"$xslogs/{name}.log" 2>&1 & xsrunner=$!')
    window, x, y = locate(guest, name)

    def capture(phase):
        path = out / f'{name}-{phase}.png'
        guest.monitor('screen shot ' + str(path))
        with Image.open(path) as image:
            return image.convert('RGB').crop((x, y, x + 300, y + 300))

    try:
        # Pipes can build hundreds of display lists before drawing anything.
        time.sleep(2)
        deadline = time.monotonic() + 75
        while True:
            first = capture('start')
            if first.getcolors(5) is None:
                break
            if time.monotonic() > deadline:
                raise RuntimeError(f'{name} window remained blank')
            time.sleep(2)
        start = counters(guest)
        trace = out / f'{name}.trace'
        pid = (out / 'emulator.pid').read_text().strip()
        with trace.open('w') as stream:
            subprocess.run([args.observer, pid, str(x), str(y), str(args.seconds + 1), '--gears'],
                           check=True, stdout=stream, timeout=args.seconds + 20)
        last = capture('end')
        end = counters(guest)
        samples, updates = changes(trace, args.seconds)
        delta = {key: end[key] - start[key] for key in start}
        if min(delta.values()) < 0:
            raise RuntimeError('board counters decreased during measurement')
        diff = ImageChops.difference(first, last)
        different = 300 * 300 - sum(n for n, rgb in diff.getcolors(300 * 300) if rgb == (0, 0, 0))
        return dict(samples=samples, changes=updates, seconds=args.seconds, origin=[x, y],
                    different=different, ge=delta, moving=bool(updates and different))
    finally:
        (out / f'{name}.log').write_bytes(guest.read(f'cat "$xslogs/{name}.log"'))
        guest.command(f'xwininfo -id {window} | grep -q XScreenSaver && xkill -id {window}')
        guest.command('wait "$xsrunner" || :', 45)
        guest.wait_for(f'! xwininfo -id {window} >/dev/null 2>&1', 45)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ('emulator', 'bundle', 'media', 'observer', 'output'):
        parser.add_argument('--' + flag, type=Path, required=True)
    parser.add_argument('--board', choices=('high', 'solid'))
    renderer = parser.add_mutually_exclusive_group()
    renderer.add_argument('--require-ge', action='store_true',
                          help='also require the known GE11 paths on the selected board')
    renderer.add_argument('--stock', action='store_true',
                          help='select stock Mesa on the guest overlay and require zero GE draws')
    parser.add_argument('--no-delay', action='store_true',
                        help='pass -delay 0 to each windowed client')
    parser.add_argument('--seconds', default=12, type=int)
    parser.add_argument('--demos', nargs='+', choices=DEMOS, default=DEMOS)
    args = parser.parse_args()
    if not 2 <= args.seconds < 300 or len(set(args.demos)) != len(args.demos):
        parser.error('use 2 to 299 seconds and list each demo at most once')
    args.output = args.output.resolve()
    probe, record, inputs = verified_profile(args.bundle, args.emulator)
    image = (args.media / 'xscreensaver-6.17-sgimips.iso').resolve(strict=True)
    if '"' in str(image) or '\n' in str(image):
        parser.error('invalid ISO path')
    args.output.mkdir()
    config = copy_bundle(args.bundle, args.output).replace('ci = true', 'ci = true\nci_display = true')
    slot = 'at = "scsi1/t6"'
    if config.count(slot) != 1:
        raise ValueError('expected one empty Octane CD drive on scsi1/t6')
    config = config.replace(slot, slot + '\npath = ' + json.dumps(str(image)))
    os.environ.pop('IRIS_CHD_DIFF_DIR', None)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    extra = ['--device', 'impact@slot_a,model=' + args.board] if args.board else []
    lab = probe.Lab(SimpleNamespace(mode='ci', debugger=False), args.output,
                    config_text=config, extra_iris_args=extra, working_directory=args.output,
                    scsi1_from_config=True)
    result = dict(release=record['irix'], board=args.board or record['board'],
                  inputs=inputs, iso=sha256(image), tests={}, failures=[])
    result.update(stock=args.stock, no_delay=args.no_delay, fixed_scenes=fixed_scenes(args.media))
    try:
        lab.start(boot=False)
        lab.wait('Starting xdm.', 360)
        if args.stock:
            use_stock_xdm(lab)
        else:
            lab.wait('login: ', 300)
        lab.send('root')
        lab.wait('xiri-indy# ', 45)
        lab.logged_in = True
        guest = Guest(lab)
        saver.login_catalog(guest, saver.desktop.greeter, login)
        guest.command('xslogs=$(mktemp -d /var/tmp/xscreensaver.XXXXXXXX)')
        guest.command('xset m 1/1 0 && xset s off')
        move(guest, 1200, 900)
        guest.command(f'test "$(sha256 -q /CDROM/run)" = {sha256(args.media/"disc/run")}')
        if result['fixed_scenes']:
            patch = args.media/'disc/source/fixed-scenes.patch'
            guest.command(f'test "$(sha256 -q /CDROM/source/fixed-scenes.patch)" = {sha256(patch)}')
        for name in args.demos:
            row = measure(guest, args, name)
            result['tests'][name] = row
            if not row['moving']:
                result['failures'].append(f'{name} showed no confirmed motion')
            if args.stock or args.require_ge:
                reason = check_acceleration(result['board'], name, row['ge'], stock=args.stock)
                if reason:
                    result['failures'].append(reason)
            print(name, row['changes'], 'visible changes,', row['ge']['frames'], 'GE frames', flush=True)
        lab.send('halt')
        lab.logged_in = False
        lab.wait('unmounting done', 150)
        lab.wait(r'Option\?', 120)
        lab.clean_shutdown = True
    finally:
        lab.close()
        result.update(clean=lab.clean_shutdown, stopped=lab.process is None or lab.process.poll() is not None,
                      originals_unchanged=all(sha256(args.bundle / p) == h for p, h in inputs.items()))
        (args.output / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
    if not (result['clean'] and result['stopped'] and result['originals_unchanged'] and
            not result['failures'] and len(result['tests']) == len(args.demos)):
        raise SystemExit('incomplete check, inspect result.json and the saved samples')


if __name__ == '__main__':
    main()
