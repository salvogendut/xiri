"""Measure IMPACT cursor register changes separately from demo frame rates."""
import json
import math
import re
import select
import socket
import time

# At 80 Hz all points on the integer circle are distinct. A small motion
# stays on the same window and sends one PS/2 packet per step.
RATE = 80
POLL = 200
SECONDS = 10
REGISTERS = re.compile(rb'0x00: [0-9a-f]{4} [0-9a-f]{4} ([0-9a-f]{4}) ([0-9a-f]{4})')


def point(i):
    angle = 2 * math.pi * (i % RATE) / RATE
    return round(15 * math.sin(angle)), round(15 * (1 - math.cos(angle)))


def registers(text):
    """VC3 X and Y are offset by 31, even at the left and top edges."""
    match = REGISTERS.search(text)
    if not match:
        raise ValueError(f'no VC3 registers in {text[:128]!r}')
    return int(match[1], 16) - 31, int(match[2], 16) - 31


def sample(sock, button):
    """Schedule motion independently of monitor replies on this one socket."""
    events, samples = [], []
    moves = SECONDS * RATE
    polls = SECONDS * POLL + 120  # allow the cursor to settle
    sent = acks = 0
    data = b''
    start = time.monotonic()
    while sent < polls or len(samples) < polls or acks < moves:
        elapsed = time.monotonic() - start
        if elapsed > SECONDS + 5:
            raise TimeoutError(f'got {len(samples)}/{polls} polls and {acks}/{moves} moves')
        packet = b''
        i = len(events)
        if i < moves and elapsed >= i / RATE:
            x, y = point(i)
            u, v = point(i + 1)
            packet += f'ps2 mouse {u-x} {v-y} {button}\n'.encode()
            events.append(elapsed)
        if sent < polls and elapsed >= sent / POLL:
            packet += b'mgras vc3\n'
            sent += 1
        if packet:
            sock.sendall(packet)
        due = min(len(events) / RATE if len(events) < moves else math.inf,
                  sent / POLL if sent < polls else math.inf)
        timeout = min(.2, max(0, start + due - time.monotonic()))
        if not select.select([sock], [], [], timeout)[0]:
            continue
        chunk = sock.recv(65536)
        now = time.monotonic() - start
        if not chunk:
            raise ConnectionError('IRIS monitor closed during pointer test')
        if hasattr(socket, 'TCP_QUICKACK'):
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_QUICKACK, 1)
        data += chunk
        while b'\n> ' in data:
            reply, data = data.split(b'\n> ', 1)
            if f'buttons {button} (1 packets)'.encode() in reply:
                acks += 1
            else:
                samples.append((now, *registers(reply)))
    if data or len(samples) != polls or acks != moves:
        raise ValueError('incomplete or unexpected IRIS monitor reply')
    return events, samples


def summarize(origin, events, samples):
    """Count distinct path positions. X and Y are written separately."""
    if len(events) != SECONDS * RATE or len(samples) != SECONDS * POLL + 120:
        raise ValueError('incomplete cursor interval')
    if max(abs(t - i / RATE) for i, t in enumerate(events)) > .025:
        raise ValueError('mouse input fell behind')
    gap = [b[0] - a[0] for a, b in zip(samples, samples[1:])]
    if min(gap) < 0 or max(gap) > .025:
        raise ValueError('monitor polling fell behind')
    path = {point(i) for i in range(RATE)}
    prev = (0, 0)
    changes = []
    off_path = 0
    for t, x, y in samples:
        relative = x - origin[0], y - origin[1]
        if relative not in path:
            off_path += 1
            continue
        if relative != prev and .2 < t < SECONDS:
            changes.append(t)
        prev = relative
    if tuple(samples[-1][1:]) != tuple(origin) or len(changes) < 2:
        raise ValueError('cursor did not move and return to origin')
    intervals = sorted(b-a for a, b in zip(changes, changes[1:]))
    return dict(moves=len(events), samples=len(samples), off_path=off_path,
                changes=len(changes), changes_per_second=round(len(changes)/(SECONDS-.2), 2),
                p95_gap_ms=round(1000*intervals[math.ceil(.95*len(intervals))-1], 2),
                max_gap_ms=round(1000*max(intervals), 2),
                max_poll_gap_ms=round(1000*max(gap), 2))


def measure(guest, out, label, move, x=1160, y=810, button=0):
    move(guest, x, y)
    return track(guest, out, label, button)


def track(guest, out, label, button, *, held=False):
    """Continue an existing grab when the caller owns the button."""
    reply = guest.monitor('mgras vc3')
    if 'cursor: Some(' not in reply:
        raise ValueError('the VC3 cursor must be visible')
    origin = registers(reply.encode())
    sock = guest.lab.monitor
    previous = sock.getsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY)
    sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
    try:
        if button and not held:
            guest.monitor(f'ps2 mouse 0 0 {button}')
        time.sleep(.28)
        events, samples = sample(sock, button)
    finally:
        sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, previous)
        if button and not held:
            guest.monitor('ps2 mouse 0 0 0')
    record = dict(origin=origin, events=events, samples=samples)
    (out / f'{label}-cursor.json').write_text(json.dumps(record) + '\n')
    return summarize(**record)
