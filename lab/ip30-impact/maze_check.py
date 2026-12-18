"""Exercise Inventor in a normal Octane 4Dwm session, observing host pixels."""
import importlib.util
from pathlib import Path
import re
import statistics
import subprocess
import time

CHECK = Path(__file__).resolve().parents[1] / 'newport-glx/check-scanout.py'


def board_position(image):
    """Estimate the stationary 900x700 demo's origin, ignoring decorations."""
    small = image.resize((320, 256), resample=0)
    gold = [(x, y) for y in range(256) for x in range(320)
            for r, g, b in [small.getpixel((x, y))]
            if r > 100 and 10*r > 13*b and g > b]
    if len(gold) < 14000:
        return None
    cols, rows = zip(*gold)
    # The static board's gold pixels have medians at (455,381).
    return (min(380, max(0, int(statistics.median(cols)*4) - 453)),
            min(324, max(0, int(statistics.median(rows)*4) - 379)))


def exercise(lab, out, observer, key, frame, save, report):
    key(f'/usr/local/lib/xiri-impact-glx/maze-check.sh > "$HOME/{report}" 2>&1')
    deadline = time.monotonic() + 80
    while time.monotonic() < deadline:
        pos = board_position(frame())
        if pos is not None:
            break
        time.sleep(.5)
    else:
        raise TimeoutError('no gold Inventor Maze board in 4Dwm')
    save('maze')
    pid = (out / 'emulator.pid').read_text().strip()
    path = out / 'observed'
    with path.open('w') as stream:
        process = subprocess.Popen([observer, pid, *map(str, pos), '42'], stdout=stream)
        try:
            time.sleep(15)
            save('maze-drag')
            if process.wait(timeout=45):
                raise ValueError('host observer failed')
        finally:
            if process.poll() is None:
                process.kill()
                process.wait()

    deadline = time.monotonic() + 45
    while board_position(frame()) is not None:
        if time.monotonic() > deadline:
            raise TimeoutError('Maze did not close')
        time.sleep(1)
    spec = importlib.util.spec_from_file_location('observer', CHECK)
    check = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(check)
    return dict(origin=pos, **check.verify_observer(path))


def use_stock_xdm(lab):
    """Select the documented software fallback on the disposable CHD overlay."""
    from xiri_lab import Guest
    lab.wait(r'login: ', 300)
    lab.send('root')
    lab.wait(r'xiri-indy# ', 25)
    lab.logged_in = True
    guest = Guest(lab)
    guest.command('test "$(sysctl -n hw.model)" = IP30 && '
                  'test -x /usr/local/libexec/xiri/xorg-impact && '
                  'test ! -e /etc/xiri/disable-impact-glx && /etc/rc.d/xdm stop')
    guest.wait_for("! pgrep '(^|/)(Xorg|X|xdm)$'", 60)
    # Check what actually loaded. The X server's process name can vary.
    log = '/var/log/Xorg.0.log'
    guest.command(f'grep -q /usr/local/lib/xiri-impact-glx/modules {log}')
    guest.command('touch /etc/xiri/disable-impact-glx && /etc/rc.d/xdm start')
    try:
        guest.wait_for(f'grep -q "/usr/X11R7/lib/modules/drivers/wsfb_drv" {log} && '
                       f'grep -q "/usr/X11R7/lib/modules/extensions/libglx" {log}', 60)
        guest.command(f'! grep -q /usr/local/lib/xiri-impact-glx/modules {log}')
    except RuntimeError:
        guest.command(f'ps -axww -o comm= | grep -Ei "xdm|Xorg"; tail -100 {log}')
        raise
    lab.send('exit')
    lab.wait(r'login: ', 60)
    lab.logged_in = False


def verify(lab, key, report, *, software=False):
    key(f'(echo MAZE_TEST_START; cat /usr/people/xiritest/{report}; '
        'vmstat -ev | grep "^hq4fb0 GE"; echo MAZE_TEST_END) >/dev/ttyC0')
    info = lab.wait(r'(?s)MAZE_TEST_START\n(.*?)\nMAZE_TEST_END\n', 45)[1]
    frames = re.search(r'hq4fb0 GE frames\s+(\d+)', info)
    triangles = re.search(r'hq4fb0 GE triangles\s+(\d+)', info)
    if ('IMPACT_MAZE_PASS' not in info or 'Maze 900x700:' not in info
            or not frames or not triangles):
        raise ValueError('missing Maze or driver evidence: ' + info)
    frames, triangles = int(frames[1]), int(triangles[1])
    if software:
        if frames or triangles:
            raise ValueError('stock Mesa control used the geometry engine')
    elif frames < 2 or triangles < 2:
        raise ValueError('no sustained hardware rendering: ' + info)
    return dict(renderer='stock' if software else 'impact', frames=frames,
                triangles=triangles, report=info.splitlines())
