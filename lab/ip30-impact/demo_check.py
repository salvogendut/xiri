"""Verify SGI demo launches and actual rendering on the private IP30 desktops."""
import re
import time

from PIL import Image, ImageChops


def catalog(components):
    # The fresh C locale profile sorts the uppercase labels first.
    names = ['maze']
    if 'impact/launch-demo' in components:
        names += ['noodle', 'SceneViewer', 'perfly', 'texture']
    if 'demos/usr/demos/OCTANE2/Sphere/sphere_demo' in components:
        names += ['OctaneIntro', 'Shuttle', 'Sphere', 'VKI']
    return {name: (96+120*i, 82) if i < 7 else (156+120*(i-7), 160)
            for i, name in enumerate(sorted(names))}


# Match the content window, then look for the actual model inside it.
# Rectangles are relative to the application, independent of where 4Dwm
# placed the frame. Exclude decorations, toolbars and the pointer.
SCENES = {
    'noodle': ('noodle - V', (698, 108, 912, 271), 13000,
               lambda r, g, b: 120 < r < 240 and r == g == b),
    'SceneViewer': ('SceneViewer (Examiner)', (34, 58, 414, 148), 2500,
                    lambda r, g, b: min(r, g, b) > 235),
    'texture': ('SceneViewer (Examiner)', (32, 65, 450, 405), 2000,
                lambda r, g, b: r > 50 and r > 2*g and r > 2*b),
    'perfly': ('OpenGL Performer', (69, 178, 555, 356), 5000,
               lambda r, g, b: r > 50 and r > 2*g and r > 2*b),
    'Sphere': ('Gouraud, Amb', (24, 22, 486, 488), 90000,
               lambda r, g, b: b > 110 and b > 1.3*r and b > 1.3*g),
    # One pixel of the teal case reads (8, 74, 82) on a linear display
    # and (33, 123, 131) through the IRIX 6.5.30f Xsgi gamma ramp.
    'Shuttle': ('./shuttle', (94, 54, 432, 352), 18000,
                lambda r, g, b: (g > 42 and b > 42 and r < 20) or
                (r < 55 and g > 100 and b > 112 and b > g > 2*r)),
    'VKI': ('Pthreads Viewer', (45, 204, 573, 347), 8000,
            lambda r, g, b: r > 175 and g > 175 and b > 235),
    'OctaneIntro': ('Octane"', (160, 136, 786, 588), 12000,
                    lambda r, g, b: r > 35 and r > 1.1*g and r > 1.06*b),
}


def counters(guest):
    text = guest.read_text('vmstat -ev | grep "^hq4fb0 GE "')
    values = {name: int(re.search(r'GE ' + name + r'\s+(\d+)', text)[1])
              for name in ('frames', 'triangles', 'blended', 'textured')}
    # Older kernels predate lighting, deferred readback or page tracking.
    for name in ('lit', 'retained', 'deferred', 'superseded', 'skipped', 'downloads', 'faults'):
        match = re.search(r'GE ' + name + r'\s+(\d+)', text)
        if match:
            values[name] = int(match[1])
    # A missing optional counter distinguishes earlier drivers from
    # a compiled-list driver that handled no geometry in this scene.
    for name, count in re.findall(r'GE (listed|builds|plays|waits)\s+(\d+)', text):
        values[name] = int(count)
    return values


def demo_window(guest, name, timeout=100):
    """Wait for a mapped client and use its own ID and absolute coordinates."""
    title = SCENES[name][0]
    title_re = re.escape(title).replace(r'\ ', ' ').replace('/', r'\/')
    pattern = f'"{title_re}.*[0-9]x[0-9][0-9][0-9][+]0[+]0'
    # xwininfo -tree can fail partway through if a transient window goes
    # away. Retry the whole lookup, including the query of the chosen ID.
    command = (f"""id=$(xwininfo -root -tree | awk '/{pattern}/ {{print $1; exit}}'); """
               'test -n "$id" && xwininfo -id "$id"')
    deadline = time.monotonic() + timeout
    while (remaining := deadline - time.monotonic()) > 0:
        info = guest.read_text(command, timeout=remaining)
        client = re.search(r'^xwininfo: Window id: (0x[0-9a-fA-F]+) "(.*)$', info, re.M)
        origin = dict(re.findall(r'Absolute upper-left ([XY]):\s*(-?\d+)', info))
        if (client and client[2].startswith(title) and len(origin) == 2
                and 'Map State: IsViewable' in info):
            return client[1], int(origin['X']), int(origin['Y'])
        time.sleep(1)
    raise TimeoutError(f'{name} did not map a visible window')


def rendered(name, model):
    """Count matching model pixels only when the expected scene is ready."""
    _, _, threshold, matches = SCENES[name]
    palette = model.getcolors(model.width * model.height)
    colors = [n for n, rgb in palette if matches(*rgb)]
    # Before Circle takes effect Noodle draws a solid grey square in
    # exactly this position. The cylinder has shaded sides.
    if name == 'noodle' and len(colors) < 12:
        return 0
    pixels = sum(colors)
    return pixels if pixels >= threshold else 0


def check_intro(board, delta, initial, current):
    """Distinguish a rotating logo from a stationary first frame."""
    if not rendered('OctaneIntro', current):
        raise ValueError('OctaneIntro lost the logo')
    diff = ImageChops.difference(initial, current).convert('L')
    changed = sum(diff.histogram()[12:])
    if changed < 1000:
        raise ValueError('OctaneIntro did not rotate')
    if board == 'highimpact':
        if min(delta[key] for key in ('frames', 'blended', 'textured')) <= 0:
            raise ValueError(f'OctaneIntro did not use High IMPACT: {delta}')
    elif delta['textured']:
        raise ValueError(f'unexpected textured triangles on {board}: {delta}')
    return changed


def check_demos(guest, out, capture, components, board, x, y):
    from desktop_check import click, move

    positions = catalog(components)
    results = {}
    for name, (_, crop, _, _) in SCENES.items():
        if name not in positions:
            continue
        dx, dy = positions[name]
        before = counters(guest)
        click(guest, x+742, y-13)
        click(guest, x+dx, y+dy, 2)
        demo_id, left, top = demo_window(guest, name)
        path = out / ('demo-' + name + '.png')

        def image():
            capture(path)
            with Image.open(path) as raw:
                return raw.convert('RGB').crop((left+crop[0], top+crop[1],
                                                left+crop[2], top+crop[3]))

        if name == 'noodle':
            time.sleep(3)
            click(guest, left+262, top+776)  # Circle
        if name == 'OctaneIntro':
            move(guest, 1200, 820)
        deadline = time.monotonic() + 60
        while True:
            model = image()
            pixels = rendered(name, model)
            if pixels:
                break
            if time.monotonic() >= deadline:
                raise ValueError(f'{name} opened but its model did not appear')
            time.sleep(1)
        if name == 'OctaneIntro':
            before = counters(guest)
            time.sleep(2)
            path = out / 'demo-OctaneIntro-rotated.png'
            moved = image()
        elif name in ('texture', 'Sphere'):
            move(guest, left+200, top+242)
            guest.monitor('ps2 mouse 0 0 1')
            try:
                for _ in range(10):
                    guest.monitor('ps2 mouse 7 0 1')
                    time.sleep(.15)
            finally:
                guest.monitor('ps2 mouse 0 0 0')
            time.sleep(2)
            path = out / ('demo-' + name + '-drag.png')
            moved = image()
            if name == 'texture':
                diff = ImageChops.difference(model, moved).convert('L')
                if sum(diff.histogram()[25:]) < 1000:
                    raise ValueError('texture did not respond to rotation')
        after = counters(guest)
        delta = {key: after[key]-value for key, value in before.items()}
        if name == 'texture' and (delta['textured'] > 0) != (board == 'highimpact'):
            raise ValueError(f'{board} texture counters: {delta}')
        if name == 'Sphere' and delta['triangles'] < 1984:
            raise ValueError(f'Sphere did not use the geometry engine: {delta}')
        results[name] = dict(origin=[left, top], pixels=pixels, **delta)
        if name == 'OctaneIntro':
            results[name]['changed_pixels'] = check_intro(board, delta, model, moved)
        guest.command(f'xkill -id {demo_id} && xdpyinfo >/dev/null')
        guest.wait_for(f'! xwininfo -id {demo_id} >/dev/null 2>&1', 30)
    return results
