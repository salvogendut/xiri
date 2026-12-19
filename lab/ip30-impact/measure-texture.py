#!/usr/bin/env python3
"""Measure the original Inventor texture scene on an isolated IRIS display."""
import argparse
import json
import os
from pathlib import Path
import signal
import socket
import subprocess
import time
from types import SimpleNamespace

from check_io import copy_bundle, verified_profile
from demo_check import catalog, counters
from desktop_check import click, login, move, saver
from glx_check import visible_rgb
from maze_check import use_stock_xdm
from xiri_lab import Guest, sha256


BOARDS = {'solidimpact': 'solid', 'highimpact': 'high'}


def drag(lab, rate=60, seconds=13):
    # A synchronous monitor round trip can take 40 ms on loopback. Keep
    # the PS/2 input cadence independent of the prompt and check every
    # acknowledgement before issuing another command.
    sock = lab.monitor
    previous = sock.getsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY)
    sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    try:
        start = time.monotonic()
        for i in range(rate*seconds):
            time.sleep(max(0, start+i/rate-time.monotonic()))
            dx = 4 if i % 24 < 12 else -4
            sock.sendall(f'ps2 mouse {dx} 0 1\n'.encode('ascii'))
        elapsed = time.monotonic()-start
        replies = 0
        while replies < rate*seconds:
            response = lab.monitor_reply()
            count = response.count('buttons 1 (1 packets)')
            if not count:
                raise ValueError(f'PS/2 motion failed: {response[-160:]}')
            replies += count
        if replies != rate*seconds or abs(elapsed-seconds) > .25:
            raise ValueError(f'unexpected PS/2 timing: {replies} replies in {elapsed}s')
        return replies
    finally:
        sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, previous)


def rotate(guest, out, observer, left, top):
    # Keep the pointer to the right of the observed 300x300 interior.
    # The --gears mode records colour counts and hashes for that size.
    pid = (out/'emulator.pid').read_text().strip()
    trace = out/'observed'
    move(guest, left+380, top+224)
    guest.monitor('ps2 mouse 0 0 1')
    try:
        with trace.open('w') as stream:
            process = subprocess.Popen([observer, pid, str(left+60), str(top+86),
                                        '14', '--gears'], stdout=stream)
            try:
                events = drag(guest.lab)
                if process.wait(timeout=10):
                    raise ValueError('host observer failed')
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()
    finally:
        guest.monitor('ps2 mouse 0 0 0')
    return dict(events=events, **visible_rgb(trace, seconds=12, minimum=100))


def exercise(lab, out, record, observer, stock):
    lab.start(boot=False)
    lab.wait('Starting xdm.', 360)
    if stock:
        use_stock_xdm(lab)
    else:
        lab.wait('login: ', 300)
    lab.send('root')
    lab.wait('xiri-indy# ', 45)
    lab.logged_in = True
    guest = Guest(lab)
    saver.login_catalog(guest, saver.desktop.greeter, login)
    guest.command('xset m 1/1 0 && xset s off')
    x, y = saver.position(guest, 'Icon Catalog:')
    click(guest, x+760, y-14)
    click(guest, x+420, y+461)
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: Demos"', 60)
    time.sleep(3)
    dx, dy = catalog(record['components'])['texture']
    click(guest, x+dx, y+dy, 2)
    guest.wait_for("""xwininfo -root -tree | grep -q 'SceneViewer (Examiner)'""", 90)
    left, top = saver.position(guest, r'"SceneViewer \(Examiner\)')
    time.sleep(6)
    guest.monitor('screen shot ' + str(out/'before.png'))
    before = counters(guest)
    result = rotate(guest, out, observer, left, top)
    guest.monitor('screen shot ' + str(out/'after.png'))
    after = counters(guest)
    delta = {key: value-before[key] for key, value in after.items()}
    if stock or record['board'] == 'solidimpact':
        if any(delta.values()):
            raise ValueError(f'unexpected GE usage: {delta}')
    elif delta['textured'] < 2 or delta['frames'] < 2:
        raise ValueError(f'no sustained texture submissions: {delta}')
    lab.send('halt')
    lab.logged_in = False
    lab.wait('unmounting done', 150)
    lab.wait(r'Option\?', 120)
    lab.clean_shutdown = True
    return dict(irix=record['irix'], board=record['board'], stock=stock,
                chd_sha256=record['chd_sha256'], origin=[left, top], **delta, **result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator', 'bundle', 'observer', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--stock', action='store_true', help='restart xdm with stock Mesa')
    parser.add_argument('--board', choices=BOARDS,
                        help='override the IMPACT board for this boot only')
    args = parser.parse_args()
    out, bundle = args.output.resolve(), args.bundle.resolve()
    probe, record, inputs = verified_profile(bundle, args.emulator)
    if 'texture' not in catalog(record['components']):
        parser.error('use an Octane bundle built with --demos')
    extra = []
    if args.board:
        extra = ['--device', 'impact@slot_a,model=' + BOARDS[args.board]]
    out.mkdir(parents=True, exist_ok=False)
    os.environ.pop('IRIS_CHD_DIFF_DIR', None)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    config = copy_bundle(bundle, out).replace('ci = true', 'ci = true\nci_display = true')
    lab = probe.Lab(SimpleNamespace(mode='ci', debugger=False), out, config_text=config,
                    extra_iris_args=extra, working_directory=out, scsi1_from_config=True)
    try:
        active = dict(record, board=args.board or record['board'])
        result = exercise(lab, out, active, args.observer, args.stock)
        result['default_board'] = record['board']
    finally:
        lab.close()
    if lab.process.poll() is None or any(sha256(bundle/p) != h for p, h in inputs.items()):
        raise RuntimeError('IRIS still active or original inputs changed')
    (out/'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
