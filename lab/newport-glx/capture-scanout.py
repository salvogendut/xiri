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


parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('mode', choices=['stock', 'probe', 'postdepth', 'perspective', 'perspective-stock', 'board', 'gears-capture'])
parser.add_argument('serial_log', type=Path)
parser.add_argument('monitor_port', type=int)
parser.add_argument('output', type=Path)
args = parser.parse_args()
args.output.mkdir(mode=0o700)
if args.mode == 'gears-capture':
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
    print('Ready for run-probe.sh ' + args.mode, flush=True)
    for marker, filename in phases:
        wait_marker(log, marker)
        path = (args.output / (filename + '.png')).resolve()
        stream.sendall(('screen shot ' + str(path) + '\n').encode())
        reply = monitor_reply(stream)
        if not path.is_file() or path.read_bytes()[:8] != b'\x89PNG\r\n\x1a\n':
            raise RuntimeError(reply.decode(errors='replace'))
        print(filename, flush=True)
