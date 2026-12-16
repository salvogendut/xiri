#!/usr/bin/env python3
"""Watch a disposable Indy's serial log and capture the stable GLX test phases."""
import argparse
from pathlib import Path
import socket
import time


def monitor_reply(stream):
    result = bytearray()
    while not result.endswith(b'> '):
        chunk = stream.recv(4096)
        if not chunk:
            raise ConnectionError('IRIS closed the monitor')
        result.extend(chunk)
    return bytes(result)


def wait_marker(log, marker):
    deadline = time.monotonic() + 180
    pending = b''
    while time.monotonic() < deadline:
        pending += log.readline()
        if pending.endswith(b'\n'):
            if pending.rstrip().endswith(marker.encode()):
                return
            pending = b''
        else:
            time.sleep(.05)
    raise TimeoutError(marker)


def screenshot(stream, path):
    stream.sendall(('screen shot ' + str(path.resolve()) + '\n').encode())
    reply = monitor_reply(stream)
    with path.open('rb') as frame:
        if frame.read(8) != b'\x89PNG\r\n\x1a\n':
            raise RuntimeError(reply.decode(errors='replace'))


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('mode', choices=['stock', 'probe', 'postdepth', 'perspective', 'perspective-stock', 'board', 'gears-capture', 'window', 'gears-live', 'maze-live'])
parser.add_argument('serial_log', type=Path)
parser.add_argument('monitor_port', type=int)
parser.add_argument('output', type=Path)
parser.add_argument('--extended', action='store_true',
                    help='sample 72 frames during a 30-second maze-live drag')
args = parser.parse_args()
if args.extended and args.mode != 'maze-live':
    parser.error('--extended requires maze-live')
args.output.mkdir(mode=0o700)
if args.mode == 'window':
    phases = [('Newport window test: '+name, name.replace(' ', '-')) for name in
              ('second flip', 'third flip', 'patch flip', 'after read', 'covered', 'moved before redraw', 'moved flip', 'closed')]
elif args.mode in ('gears-live', 'maze-live'):
    phases = []
elif args.mode == 'gears-capture':
    phases = [(f'Newport gears: frame {n} visible', f'gear-{n}') for n in range(1, 9)]
else:
    phases = [] if args.mode == 'board' else [('GLX card: before swap', 'before-swap')]
    if args.mode not in ('stock', 'perspective-stock'):
        phases += [('Newport swap probe: '+phase, phase.replace(' ', '-')) for phase in
                   ['A visible', 'B drawn behind A', 'B visible', 'A visible again']]
    if args.mode != 'board':
        phases.append(('GLX card: after swap', 'after-swap'))
with args.serial_log.open('rb') as log, socket.create_connection(('127.0.0.1', args.monitor_port), 10) as stream:
    log.seek(0, 2)
    monitor_reply(stream)
    print('Ready for ' + args.mode, flush=True)
    if args.mode == 'maze-live':
        wait_marker(log, 'Newport desktop drag: timing started')
        time.sleep(7)
        for n in range(72 if args.extended else 12):
            screenshot(stream, args.output / f'board-{n:02}.png')
            time.sleep(.205 if args.extended else .65)
    elif args.mode == 'gears-live':
        wait_marker(log, 'Newport glxgears: timing started')
        start = time.monotonic()
        times = []
        for n in range(24):
            time.sleep(max(0, start + n * .2 - time.monotonic()))
            times.append(time.monotonic() - start)
            screenshot(stream, args.output / f'gear-{n:02}.png')
        (args.output / 'seconds.txt').write_text(''.join(f'{t:.4f}\n' for t in times))
    else:
        for marker, filename in phases:
            wait_marker(log, marker)
            screenshot(stream, args.output / (filename + '.png'))
            print(filename, flush=True)
