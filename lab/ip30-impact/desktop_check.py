"""Use the Octane's PS/2 pointer to exercise the actual SGI desktop actions."""
import runpy
import subprocess
import time

from PIL import ImageChops

from xiri_lab import ROOT, sha256
from xiri_lab.clock_fonts import FONT_DIR, FONT_HASHES, INDEX, INDEX_SHA
from xdm_login import type_line
from demo_check import catalog, check_demos


# The Indy and Octane tests share the same IRIX panel and CD-ROM checks.
cd = runpy.run_path(str(ROOT/'lab/native-iso/check-cdrom.py'))
saver = cd['desktop'].saver


def move(guest, x, y):
    # Anchor at the top left with pointer acceleration disabled for
    # this session. The same relative motion works with either cursor.
    guest.monitor('ps2 mouse -1900 -1900 0')
    time.sleep(.7)
    guest.monitor(f'ps2 mouse {x} {y} 0')
    time.sleep(.5)


def click(guest, x, y, count=1):
    move(guest, x, y)
    for _ in range(count):
        guest.monitor('ps2 mouse 0 0 1')
        time.sleep(.04)
        guest.monitor('ps2 mouse 0 0 0')
        time.sleep(.04)


def login(guest, user):
    type_line(guest.lab, user)
    type_line(guest.lab, user)


def check_catalog_maze(guest, out, capture, x, y, components):
    """Double-click Maze on the Demos page and verify actual hardware work."""
    from PIL import Image
    from maze_check import board_position

    def triangles():
        return int(guest.read_text("vmstat -ev | awk '/^hq4fb0 GE triangles / {print $4}'"))

    click(guest, x+420, y+461)
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: Demos"', 60)
    time.sleep(3)
    capture(out/'demos.png')
    before = triangles()
    dx, dy = catalog(components)['maze']
    click(guest, x+dx, y+dy, 2)
    window = """xwininfo -root -tree | awk '/"Inventor Maze"/ && / 900x700/ {print $1; exit}'"""
    guest.wait_for('test -n "$(' + window + ')"', 90)
    guest.command('maze_id=$(' + window + '); test -n "$maze_id"')
    deadline = time.monotonic() + 40
    while time.monotonic() < deadline:
        capture(out/'catalog-maze.png')
        with Image.open(out/'catalog-maze.png') as image:
            if board_position(image.convert('RGB')) is not None:
                break
        time.sleep(1)
    else:
        raise ValueError('Inventor window opened without a gold Maze board')
    # The first exposure can go through ordinary Xorg while the window
    # maps. Exercise interactive redraws through the emulated mouse too.
    left, top = saver.position(guest, '"Inventor Maze".*900x700')
    move(guest, left+450, top+350)
    still = triangles()
    guest.monitor('ps2 mouse 0 0 1')
    try:
        time.sleep(.2)
        for _ in range(10):
            guest.monitor('ps2 mouse 5 2 1')
            time.sleep(.1)
        time.sleep(.5)
        capture(out/'catalog-drag.png')
    finally:
        guest.monitor('ps2 mouse 0 0 0')
    dragged = triangles() - still
    if dragged <= 0:
        raise ValueError('dragging Maze from Demos did not present GE triangles')
    # Ignore the cursor, animated clock and decorations.
    strip = (left+160, top+80, left+340, top+620)
    with Image.open(out/'catalog-maze.png') as a, Image.open(out/'catalog-drag.png') as b:
        diff = ImageChops.difference(a.convert('RGB').crop(strip), b.convert('RGB').crop(strip))
        if not diff.getbbox() or board_position(b.convert('RGB')) is None:
            raise ValueError('Maze did not visibly respond to the mouse drag')
    guest.command('xkill -id "$maze_id" && xdpyinfo >/dev/null')
    return dict(click=[x+dx, y+dy], origin=[left, top], initial_triangles=still-before,
                drag_triangles=dragged, visible=True)


def check_desktop(guest, out, components, board):
    lab = guest.lab
    if 'cd0 at scsibus1 target 6 lun 0' not in lab.serial_text():
        raise ValueError('Missing external SCSI CD-ROM')
    for name, path in (('Xorg', '/usr/X11R7/bin/Xorg'),
                       ('libglx.so.0', '/usr/X11R7/lib/modules/extensions/libglx.so.0'),
                       ('cdromd', '/usr/local/libexec/xiri/cdromd')):
        guest.command(f'test "$(sha256 -q {path})" = {components[name]}')
    if 'famd' in components:
        guest.command(f"""test "$(sha256 -q /usr/local/sbin/famd)" = {components['famd']} """
                      '&& kill -0 "$(cat /var/run/xiri_famd.pid)"')
    for name, digest in {**FONT_HASHES, INDEX: INDEX_SHA}.items():
        guest.command(f'test "$(sha256 -q /emul/irix/{FONT_DIR}{name})" = {digest}')

    def capture(path):
        guest.monitor('screen shot ' + str(path))

    def tray(state, shot):
        cd['tray'](guest, state)
        time.sleep(5)
        capture(out/shot)

    saver.login_catalog(guest, saver.desktop.greeter, login)
    guest.command('xset m 1/1 0 && test "$(readlink /usr/people/xiritest/.desktophost/$(hostname)/Icons/CDROM)" '
                  '= /var/run/xiri-cdrom/CDROM')
    # Exercise the third icon in DesktopTools. xclock already runs at login.
    x, y = saver.position(guest, 'Icon Catalog:')
    click(guest, x+760, y-14)
    inventor = 'inventor/usr/demos/Inventor/maze' in components
    click(guest, x+(530 if inventor else 435), y+461)
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: DesktopTools"', 60)
    time.sleep(3)
    click(guest, x+370, y+73, 2)
    clock = saver.desktop.check_clock_window(guest, out, capture)
    maze = check_catalog_maze(guest, out, capture, x, y, components) if inventor else None
    demos = check_demos(guest, out, capture, components, board, x, y)
    click(guest, x+65, y+461)
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: Applications"', 60)

    fixture = out/'README.txt'
    fixture.write_text('Octane CD-ROM test\n')
    disc = out/'data.iso'
    # Give the synthetic CD a readable Rock Ridge file even when the
    # workstation created the fixture under a private umask.
    subprocess.run(['genisoimage', '-quiet', '-r', '-o', disc, fixture], check=True)
    tray('empty', 'empty.png')
    lab.ci('cdrom-load', 'scsi1/t6', str(disc))
    tray('data', 'loaded.png')
    guest.command('mount | grep "^/dev/cd0a on /CDROM type cd9660 " | grep -q read-only && '
                  f"""test "$(su -f xiritest -c 'sha256 -q /CDROM/README.txt')" = {sha256(fixture)}""")
    x, y = cd['changed_icon'](out/'empty.png', out/'loaded.png')
    eject = "su -f xiritest -c '/usr/local/libexec/xiri/cdromd --eject'"
    guest.command(f'cd /CDROM && ! {eject} && test -f README.txt && cd /')
    guest.command(eject)
    tray('empty', 'ejected.png')
    guest.command('! mount | grep -q " on /CDROM "')
    if ImageChops.difference(cd['icon'](out/'ejected.png'), cd['icon'](out/'empty.png')).getbbox():
        raise ValueError('Empty-drive artwork did not return after eject')
    lab.ci('cdrom-load', 'scsi1/t6', str(disc))
    tray('data', 'reloaded.png')
    click(guest, x, y, 2)
    guest.wait_for("""xwininfo -root -tree | grep -F ':/CDROM": ("FileManager" "FileManager")'""", 45)
    time.sleep(3)
    capture(out/'opened.png')
    saver.logout(guest)
    saver.desktop.greeter(guest)
    guest.command(eject)
    cd['tray'](guest, 'empty')
    return dict(clock=clock, maze=maze, demos=demos, drive='scsi1/t6', icon_click=[x, y],
                read_only=True, busy_refused=True,
                ejected=True, opened=True, screenshots={p.name: sha256(p) for p in sorted(out.glob('*.png'))})
