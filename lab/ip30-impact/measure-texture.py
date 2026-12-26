#!/usr/bin/env python3
"""Measure visible motion in original SGI demos on an isolated IRIS display."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import signal
import socket
import subprocess
import time
from types import SimpleNamespace

from PIL import Image, ImageChops

from check_io import copy_bundle, verified_profile
from demo_check import SCENES, catalog, counters, demo_window, rendered
from desktop_check import click, login, move, saver
from glx_check import visible_rgb
from maze_check import use_stock_xdm
from xiri_lab import Guest, sha256


BOARDS = {'solidimpact': 'solid', 'highimpact': 'high'}
# Interior offset and mouse motion rate. OctaneIntro animates itself.
OCTANE_SCENES = {'Shuttle': (75, 42, 24), 'OctaneIntro': (352, 226, 0)}
WARMUP = 4
DEFAULT_SAMPLE = 20


def shuttle_step(path, i):
    """At 24 Hz, reverse every half second, every second or circle continuously."""
    if path == 'sweep':
        return (4 if i % 24 < 12 else -4), 0
    if path == 'slow':
        return (2 if i % 48 < 24 else -2), 0
    if path == 'orbit':
        # The pointer starts 20 pixels right of the observed area. Keep
        # its hotspot outside that area, with nearly four pixels per step.
        def point(j):
            angle = math.pi * (j % 24) / 12
            return round(15 * math.sin(angle)), round(15 * (1 - math.cos(angle)))

        x, y = point(i)
        u, v = point(i + 1)
        return u-x, v-y
    raise ValueError(f'unknown Shuttle path {path}')


def drag(lab, rate=60, seconds=13, path='sweep'):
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
            dx, dy = shuttle_step(path, i)
            sock.sendall(f'ps2 mouse {dx} {dy} 1\n'.encode('ascii'))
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


def board_sample(guest, trace, mark):
    """Keep screenshots and their readbacks outside this interval."""
    raster = getattr(guest.lab.args, 'raster', None)
    if raster not in ('cpu', 'wgpu'):
        return
    stats = guest.monitor('mgras stats')
    if 'DMA:' not in stats or ('GPU unit:' in stats) != (raster == 'wgpu'):
        raise ValueError(f'IMPACT counters did not confirm the requested {raster} rasterizer')
    trace.with_name(f'{trace.stem}-{mark}-stats').write_text(stats)


def observe(guest, out, observer, trace, x, y, duration, rate, *, during=None):
    """Observe the interior during a drag, a separate probe or a free animation."""
    if rate and during is not None:
        raise ValueError('only one source of mouse events is allowed')
    pid = (out/'emulator.pid').read_text().strip()
    events = 0
    board_sample(guest, trace, 'begin')
    if rate:
        guest.monitor('ps2 mouse 0 0 1')
    try:
        with trace.open('w') as stream:
            process = subprocess.Popen([observer, pid, str(x), str(y), str(duration+1),
                                        '--gears'], stdout=stream)
            try:
                if rate:
                    events = drag(guest.lab, rate=rate, seconds=duration,
                                  path=guest.lab.args.shuttle_path)
                else:
                    if during is None:
                        time.sleep(duration)
                    else:
                        during()
                if process.wait(timeout=10):
                    raise ValueError('host observer failed')
            finally:
                if process.poll() is None:
                    process.kill()
                    process.wait()
    finally:
        if rate:
            guest.monitor('ps2 mouse 0 0 0')
    board_sample(guest, trace, 'end')
    return events


def outside_drag(guest, out, observer, left, top):
    """Keep Shuttle drawing while the cursor travels over the desktop."""
    import vc3_motion

    trace = out/'outside.trace'
    result = {}

    def sample():
        result['cursor'] = vc3_motion.track(guest, out, 'outside', 1, held=True)

    move(guest, left+363, top+160)
    try:
        guest.monitor('ps2 mouse 0 0 1')
        time.sleep(.25)
        for _ in range(10):
            guest.monitor('ps2 mouse 28 34 1')
            time.sleep(.06)
        time.sleep(.42)
        guest.monitor('screen shot ' + str(out/'outside.png'))
        dx, dy, _ = OCTANE_SCENES['Shuttle']
        observe(guest, out, observer, trace, left+dx, top+dy,
                vc3_motion.SECONDS+1, 0, during=sample)
    finally:
        guest.monitor('ps2 mouse 0 0 0')

    # Check every position, including the cursor hotspot offset. No pointer
    # pixels should enter the observer's crop or even touch the 515x426 view.
    path = json.loads((out/'outside-cursor.json').read_text())
    if any(x <= left+515 or y <= top+426 for t, x, y in path['samples']):
        raise ValueError('the drag did not stay beyond the lower right of Shuttle')
    result['origin'] = path['origin']
    result['scene'] = visible_rgb(trace, seconds=vc3_motion.SECONDS-1, minimum=0,
                                  warmup=1, report_span=True)
    result['scene'].update(warmup_seconds=1, trace_sha256=sha256(trace))
    (out/'outside.json').write_text(json.dumps(result, indent=2) + '\n')
    return result


def rotate(guest, out, observer, left, top):
    trace = out/'observed'
    move(guest, left+380, top+224)
    events = observe(guest, out, observer, trace, left+60, top+86, 13, 60)
    return dict(events=events, **visible_rgb(trace, seconds=12, minimum=100))


def scene_pixels(name, frame, left, top):
    x0, y0, x1, y1 = SCENES[name][1]
    return rendered(name, frame.crop((left+x0, top+y0, left+x1, top+y1)))


def check_motion(name, start, end, left, top, channel_span=0):
    """These models can be nearly monochrome. Check their actual content."""
    if not all(scene_pixels(name, frame, left, top) for frame in (start, end)):
        raise ValueError(f'{name} model missing before or after motion')
    dx, dy, _ = OCTANE_SCENES[name]
    x, y = left+dx, top+dy
    region = (x, y, x+300, y+300)
    difference = ImageChops.difference(start.crop(region), end.crop(region))
    changed = sum(difference.convert('L').histogram()[12:])
    # A complete drag cycle can return to the initial pose. A large
    # change between confirmed intermediate images also proves motion.
    if max(changed, channel_span) < 1000:
        raise ValueError(f'{name} did not visibly move')
    return changed


def shuttle_poses(guest, snapshot, ox, oy):
    """Compare successive builds at fixed orientations, outside the speed test."""
    steps = ((0, 0), (8, 0), (16, 0), (4, -12), (-20, 5), (-15, 30),
             (-31, 5), (-18, -5), (30, 14), (0, -26), (8, 12), (18, -23))

    def digest(label):
        body = snapshot(label).crop((ox, oy, ox+300, oy+300))
        return hashlib.sha256(body.tobytes()).hexdigest()

    images = [digest('rest')]
    guest.monitor('ps2 mouse 0 0 1')
    try:
        for i, (dx, dy) in enumerate(steps):
            if dx or dy:
                guest.monitor(f'ps2 mouse {dx} {dy} 1')
            time.sleep(1.7)
            # The first drag can still be building the display list.
            # Require a change after each move and confirm it with a
            # second capture. The initial button press need not move.
            previous = None
            for attempt in range(26):
                if attempt:
                    time.sleep(.2)
                current = digest(f'pose-{i:02}')
                if current == previous and (not (dx or dy) or current != images[-1]):
                    break
                previous = current
            else:
                raise ValueError(f'no distinct stable Shuttle pose at step {i}')
            images.append(current)
    finally:
        guest.monitor('ps2 mouse 0 0 0')
    if len(set(images)) < 10:
        raise ValueError('too few distinct Shuttle poses for a comparison')
    return dict(pose_rgb_sha256=images, steps=steps)


def demo_display(guest, name):
    """Check the launched demo after timing. Return only the display type."""
    program = {'OctaneIntro': 'octane_intro', 'Shuttle': 'shuttle'}[name]
    value = guest.read_text(
        "ps axeww -o pid,ucomm,command | awk "
        f"""'$2 == "{program}" {{ for (i=3; i<=NF; i++) {{
            if ($i == "DISPLAY=unix:0") print "unix"
            if ($i == "DISPLAY=127.0.0.1:0" || $i == "DISPLAY=127.0.0.1:0.0") print "loopback"
        }} }}'""").strip()
    return value if value in ('unix', 'loopback') else 'unknown'


def xorg_memory(guest):
    line = guest.read_text(
        """ps -axww -o pid,ucomm,vsz,rss | awk '$2 == "Xorg" {print $1, $3, $4}'""")
    pid, size, rss = map(int, line.split())
    return dict(pid=pid, virtual_kib=size, resident_kib=rss)


def check_closed_rss(result, max_growth_mib):
    """A later reclamation must not hide an earlier post-exit high point."""
    start = result['initial']['resident_kib']
    for name, run in result['scenes'].items():
        growth = run['closed']['resident_kib'] - start
        if growth > max_growth_mib * 1024:
            raise ValueError(f'Xorg RSS grew by {growth} KiB after closing {name}')


def disconnect_motion(name, initial, snapshot, left, top, stock):
    """Allow a queued software frame to finish before killing its client."""
    deadline = time.monotonic() + 45
    while True:
        current = snapshot('after')
        try:
            return check_motion(name, initial, current, left, top)
        except ValueError:
            if not stock or time.monotonic() >= deadline:
                raise
            time.sleep(.5)


def shuttle_drag(guest):
    """Use the same 32-step drag for every disconnect, independent of frame rate."""
    try:
        guest.monitor('ps2 mouse 0 0 1')
        time.sleep(.65)
        for step in range(32):
            dx, dy = shuttle_step('orbit', step)
            guest.monitor(f'ps2 mouse {dx} {dy} 1')
            time.sleep(.13)
        time.sleep(.85)
    finally:
        guest.monitor('ps2 mouse 0 0 0')


def reopen_demo(guest, out, x, y, position, stock, count, name):
    """Model loss of a GLX client while its context is still current."""
    process = {'OctaneIntro': 'octane_intro', 'Shuttle': 'shuttle'}[name]
    initial = xorg_memory(guest)
    runs = {}
    for trial in range(1, count + 1):
        key = f'{name}-{trial:02d}'
        folder = out/key
        folder.mkdir()
        run = measure_scene(guest, folder, None, name, x, y, position,
                            stock, disconnect=True)
        guest.wait_for(f"! pgrep -u xiritest '^{process}$'", 30)
        run['closed'] = xorg_memory(guest)
        if any(run[state]['pid'] != initial['pid'] for state in ('open', 'closed')):
            raise ValueError(f'Xorg restarted during {key}')
        runs[key] = run
        print(key, run['display'], run['closed'], flush=True)
    return dict(initial=initial, scenes=runs)


def measure_scene(guest, out, observer, name, x, y, position, stock, poses=False, *,
                  disconnect=False):
    click(guest, x+742, y-13)
    dx, dy = position
    click(guest, x+dx, y+dy, 2)
    client, left, top = demo_window(guest, name, timeout=140)

    def snapshot(label):
        path = out / f'{name}-{label}.png'
        guest.monitor('screen shot ' + str(path))
        with Image.open(path) as raw:
            return raw.convert('RGB')

    # Xorg can take a couple of seconds to service a pointer move during
    # the first draw. Park it outside the region and skip the early polls.
    dx, dy, rate = OCTANE_SCENES[name]
    ox, oy = left+dx, top+dy
    if rate:
        move(guest, left+395, top+192)
    else:
        move(guest, 1200, 820)
    deadline = time.monotonic() + 120
    while True:
        initial = snapshot('before')
        if scene_pixels(name, initial, left, top):
            break
        if time.monotonic() >= deadline:
            raise TimeoutError(f'{name} never displayed its model')
        time.sleep(.5)
    before = counters(guest)
    if disconnect:
        if name == 'Shuttle':
            shuttle_drag(guest)
        else:
            time.sleep(2)
        motion = {'open': xorg_memory(guest)}
        motion['changed_pixels'] = disconnect_motion(name, initial, snapshot, left, top, stock)
    elif poses:
        motion = shuttle_poses(guest, snapshot, ox, oy)
    else:
        trace = out / f'{name}.trace'
        SAMPLE = guest.lab.scene_seconds
        events = observe(guest, out, observer, trace, ox, oy, WARMUP+SAMPLE, rate)
        final = snapshot('after')
    after = counters(guest)
    delta = {key: value-before[key] for key, value in after.items()}
    cursors = getattr(guest.lab, 'cursor_results', None)
    if isinstance(cursors, dict):
        from vc3_motion import measure
        if name == 'Shuttle':
            cursors['drag'] = measure(guest, out, 'drag', move, left+363, top+160, 1)
        cursors[name] = measure(guest, out, name, move)
        if name == 'Shuttle' and guest.lab.drag_outside:
            guest.lab.outside = outside_drag(guest, out, observer, left, top)
    if stock and any(delta.values()):
        raise ValueError(f'unexpected GE usage with stock Mesa: {delta}')
    if not poses and not disconnect:
        motion = visible_rgb(trace, seconds=SAMPLE, minimum=0, warmup=WARMUP, report_span=True)
        if name == 'Shuttle':
            motion['path'] = guest.lab.args.shuttle_path
        changed = check_motion(name, initial, final, left, top, motion['channel_span'])
        motion.update(events=events, warmup_seconds=WARMUP, changed_pixels=changed)
    motion['display'] = demo_display(guest, name)
    guest.command(f'xkill -id {client} && xdpyinfo >/dev/null')
    guest.wait_for(f'! xwininfo -id {client} >/dev/null 2>&1', 35)
    time.sleep(2)
    return dict(origin=[left, top], region=[ox, oy], ge=delta, **motion)


def exercise(lab, out, record, observer, stock, scenes=(), poses=False, reopens=None):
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
    if isinstance(getattr(lab, 'cursor_results', None), dict):
        from vc3_motion import measure
        lab.cursor_results['idle'] = measure(guest, out, 'idle', move)
    x, y = saver.position(guest, 'Icon Catalog:')
    click(guest, x+760, y-14)
    click(guest, x+420, y+461)
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: Demos"', 60)
    time.sleep(3)
    if reopens:
        name, = scenes
        position = catalog(record['components'])[name]
        result = reopen_demo(guest, out, x, y, position, stock, reopens, name)
    elif scenes:
        positions = catalog(record['components'])
        result = {'scenes': {name: measure_scene(guest, out, observer, name, x, y,
                                                  positions[name], stock, poses)
                             for name in scenes}}
    else:
        result = measure_texture(guest, out, record, observer, stock, x, y)
    lab.send('halt')
    lab.logged_in = False
    lab.wait('unmounting done', 150)
    lab.wait(r'Option\?', 120)
    if 'HQ4 page flip timeout' in lab.serial_text():
        raise RuntimeError('HQ4 page flip timeout during desktop measurement')
    lab.clean_shutdown = True
    return dict(irix=record['irix'], board=record['board'], stock=stock,
                chd_sha256=record['chd_sha256'], **result)


def measure_texture(guest, out, record, observer, stock, x, y):
    dx, dy = catalog(record['components'])['texture']
    click(guest, x+dx, y+dy, 2)
    _, left, top = demo_window(guest, 'texture', timeout=90)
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
    return dict(origin=[left, top], **delta, **result)


def check_scene_counters(result, require_ge, require_local=False, require_lists=False):
    """Keep earlier software-only demo disks usable as comparison runs."""
    for name, scene in result['scenes'].items():
        if require_local and scene.get('display') != 'unix':
            raise ValueError(f'{name} did not select the local display')
        delta = scene['ge']
        if result['board'] == 'solidimpact' and delta['textured']:
            raise ValueError(f'{name} submitted textures without TRAM: {delta}')
        if require_ge and any(delta[k] <= 0 for k in ('frames', 'triangles', 'blended', 'textured')):
            raise ValueError(f'{name} did not use the High IMPACT scene path: {delta}')
        if name.partition('-')[0] == 'Shuttle':
            if require_ge and 'lit' in delta and delta['lit'] <= 0:
                raise ValueError(f'{name} did not use GE lighting: {delta}')
            if require_lists:
                check_lists(delta)


def check_lists(shuttle):
    """Prove geometry reuse even when a prior draw primed the cache."""
    builds = shuttle.get('builds', -1)
    plays = shuttle.get('plays', 0)
    listed = shuttle.get('listed', 0)
    if (builds < 0 or plays <= builds or listed <= 0 or
            not listed <= shuttle.get('lit', 0) <= shuttle['triangles']):
        raise ValueError(f'Shuttle did not reuse compiled geometry: {shuttle}')


def check_strips(intro):
    """Distinguish GE-lit OctaneIntro strips from the earlier textured draws."""
    listed = intro.get('listed', 0)
    if (intro.get('builds', 0) <= 0 or listed <= 0 or
            not listed <= intro.get('lit', 0) <= intro.get('triangles', 0) or
            listed > intro.get('textured', 0)):
        raise ValueError(f'OctaneIntro did not submit lit strips: {intro}')


def check_resident(scenes):
    """Every demo must have replaced unread pixels during its own run."""
    for name, scene in scenes.items():
        delta = scene['ge']
        downloads = delta.get('downloads', -1)
        if (delta['frames'] <= 0 or delta.get('deferred') != delta['frames'] or
                downloads < 0 or delta.get('superseded', 0) <= downloads):
            raise ValueError(f'{name} did not keep most bands on IMPACT: {delta}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('emulator', 'bundle', 'observer', 'output'):
        parser.add_argument('--' + name, type=Path, required=True)
    parser.add_argument('--require-lists', action='store_true',
                        help='require more GE replays than uploads in Shuttle')
    parser.add_argument('--require-strips', action='store_true',
                        help='require GE lighting of the textured OctaneIntro strips')
    parser.add_argument('--seconds', type=int,
                        help='time each Octane demo for this many seconds after warmup (default 20)')
    parser.add_argument('--drag-outside', action='store_true',
                        help='also keep Shuttle spinning while measuring the cursor outside it')
    parser.add_argument('--cursor-motion', action='store_true',
                        help='measure VC3 cursor movement outside the timed intervals')
    parser.add_argument('--stock', action='store_true', help='restart xdm with stock Mesa')
    parser.add_argument('--require-ge', action='store_true',
                        help='require textured and blended hardware draws in each selected Octane demo')
    parser.add_argument('--require-local', action='store_true',
                        help='require each selected Octane demo to use DISPLAY=unix:0')
    selection = parser.add_mutually_exclusive_group()
    selection.add_argument('--octane-scenes', action='store_true',
                           help='time Shuttle and OctaneIntro in place of Inventor texture')
    selection.add_argument('--scene', choices=OCTANE_SCENES,
                           help='time one Octane demo on a fresh desktop')
    selection.add_argument('--reopen-intro', type=int, metavar='COUNT',
                           help='close and reopen OctaneIntro in one Xorg session')
    selection.add_argument('--reopen-shuttle', type=int, metavar='COUNT',
                           help='drag, close and reopen Shuttle in one Xorg session')
    selection.add_argument('--shuttle-poses', action='store_true',
                           help='record exact interior pixels at fixed Shuttle positions')
    parser.add_argument('--max-closed-growth-mib', type=int, metavar='MIB',
                        help='bound Xorg RSS after every exit relative to the pre-launch sample')
    parser.add_argument('--shuttle-path', choices=('sweep', 'slow', 'orbit'),
                        help='24 Hz horizontal sweep (default), half speed or continuous circle')
    parser.add_argument('--board', choices=BOARDS,
                        help='override the IMPACT board for this boot only')
    parser.add_argument('--raster', choices=('cpu', 'wgpu'),
                        help='use the wgpu presenter and sample the selected IMPACT rasterizer')
    parser.add_argument('--require-resident', action='store_true',
                        help='require GE draws and more replaced bands than downloads per demo')
    args = parser.parse_args()
    reopens = args.reopen_intro if args.reopen_intro is not None else args.reopen_shuttle
    if reopens is not None and reopens < 2:
        parser.error('the reopen test needs at least two launches')
    if args.max_closed_growth_mib is not None:
        if reopens is None or args.max_closed_growth_mib < 0:
            parser.error('--max-closed-growth-mib needs a reopen test and a nonnegative limit')
    if args.shuttle_path and not (args.octane_scenes or args.scene == 'Shuttle'):
        parser.error('--shuttle-path needs --scene Shuttle or --octane-scenes')
    if args.require_resident:
        args.require_ge = True
    if args.seconds is not None:
        # observe-window accepts at most 300 seconds including the tail.
        if not 1 <= args.seconds <= 300 - WARMUP - 1:
            parser.error(f'--seconds must be between 1 and {300 - WARMUP - 1}')
        if not (args.scene or args.octane_scenes):
            parser.error('--seconds needs --scene or --octane-scenes')
    if args.require_strips:
        if not (args.scene == 'OctaneIntro' or args.octane_scenes):
            parser.error('--require-strips needs a timed OctaneIntro run')
        args.require_ge = True
    if args.cursor_motion and not (args.scene or args.octane_scenes):
        parser.error('--cursor-motion needs --scene or --octane-scenes')
    if args.drag_outside and not (args.cursor_motion and
                                  (args.scene == 'Shuttle' or args.octane_scenes)):
        parser.error('--drag-outside needs --cursor-motion and a timed Shuttle run')
    out, bundle = args.output.resolve(), args.bundle.resolve()
    probe, record, inputs = verified_profile(bundle, args.emulator, raster=bool(args.raster))
    positions = catalog(record['components'])
    if args.require_lists:
        args.require_ge = True
    if 'texture' not in positions:
        parser.error('use an Octane bundle built with --demos')
    scenes = tuple(OCTANE_SCENES) if args.octane_scenes else ()
    if args.scene:
        scenes = (args.scene,)
    if args.shuttle_poses:
        scenes = ('Shuttle',)
    if reopens is not None:
        scenes = ('OctaneIntro',) if args.reopen_intro is not None else ('Shuttle',)
    if args.require_local and not scenes:
        parser.error('--require-local needs an Octane scene')
    if args.require_ge and (not scenes or args.stock or
                            (args.board or record['board']) != 'highimpact'):
        parser.error('--require-ge needs an Octane scene and accelerated High IMPACT')
    if args.require_lists and 'Shuttle' not in scenes:
        parser.error('--require-lists needs a Shuttle run')
    if not positions.keys() >= set(scenes):
        parser.error('use a demo profile with the optional Octane disc')
    extra = []
    if args.board:
        extra = ['--device', 'impact@slot_a,model=' + BOARDS[args.board]]
    if args.raster:
        extra += ['--renderer', 'wgpu', '--raster', args.raster]
        if args.raster == 'wgpu':
            extra += ['--gpu-present', 'direct']
    out.mkdir(parents=True, exist_ok=False)
    os.environ.pop('IRIS_CHD_DIFF_DIR', None)
    signal.signal(signal.SIGTERM, signal.default_int_handler)
    config = copy_bundle(bundle, out).replace('ci = true', 'ci = true\nci_display = true')
    options = SimpleNamespace(mode='ci', debugger=False, raster=args.raster,
                              shuttle_path=args.shuttle_path or 'sweep')
    lab = probe.Lab(options, out, config_text=config,
                    extra_iris_args=extra, working_directory=out, scsi1_from_config=True)
    lab.scene_seconds = args.seconds or DEFAULT_SAMPLE
    if args.cursor_motion:
        lab.cursor_results = {}
        lab.drag_outside = args.drag_outside
    try:
        active = dict(record, board=args.board or record['board'])
        result = exercise(lab, out, active, args.observer, args.stock, scenes,
                          args.shuttle_poses, reopens)
        result['default_board'] = record['board']
        if args.cursor_motion:
            result['cursor'] = lab.cursor_results
        if args.drag_outside:
            result['outside'] = lab.outside
    finally:
        lab.close()
    if lab.process.poll() is None or any(sha256(bundle/p) != h for p, h in inputs.items()):
        raise RuntimeError('IRIS still active or original inputs changed')
    if args.raster:
        result['raster'] = args.raster
        result['iris_sha256'] = sha256(probe.IRIS)
        result['iris_ci_sha256'] = sha256(probe.CI)
    if args.max_closed_growth_mib is not None:
        check_closed_rss(result, args.max_closed_growth_mib)
    if args.require_strips:
        check_strips(result['scenes']['OctaneIntro']['ge'])
    if args.require_resident:
        check_resident(result['scenes'])
    if scenes:
        check_scene_counters(result, args.require_ge, args.require_local, args.require_lists)
    (out/'result.json').write_text(json.dumps(result, indent=2) + '\n')
    print(result)


if __name__ == '__main__':
    main()
