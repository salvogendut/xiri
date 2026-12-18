"""Use the Octane's PS/2 pointer to exercise the actual SGI desktop actions."""
import runpy
import subprocess
import time

from PIL import ImageChops

from xiri_lab import ROOT, sha256
from xiri_lab.clock_fonts import FONT_DIR, FONT_HASHES, INDEX, INDEX_SHA
from xdm_login import type_line


# The Indy and Octane tests share the same IRIX panel and CD-ROM checks.
cd = runpy.run_path(str(ROOT/'lab/native-iso/check-cdrom.py'))
saver = cd['desktop'].saver


def move(guest, x, y):
    # IMPACT uses an Xorg software cursor. Anchor at the top left with
    # acceleration disabled for this session, then send relative motion.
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


def check_desktop(guest, out, components):
    lab = guest.lab
    if 'cd0 at scsibus1 target 6 lun 0' not in lab.serial_text():
        raise ValueError('Missing external SCSI CD-ROM')
    for name, path in (('Xorg', '/usr/X11R7/bin/Xorg'),
                       ('libglx.so.0', '/usr/X11R7/lib/modules/extensions/libglx.so.0'),
                       ('cdromd', '/usr/local/libexec/xiri/cdromd')):
        guest.command(f'test "$(sha256 -q {path})" = {components[name]}')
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
    click(guest, x+435, y+461)
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: DesktopTools"', 60)
    time.sleep(3)
    click(guest, x+370, y+73, 2)
    clock = saver.desktop.check_clock_window(guest, out, capture)
    click(guest, x+65, y+461)
    guest.wait_for('xwininfo -root -tree | grep -q "Icon Catalog: Applications"', 60)

    fixture = out/'README.txt'
    fixture.write_text('Octane CD-ROM test\n')
    disc = out/'data.iso'
    subprocess.run(['genisoimage', '-quiet', '-R', '-o', disc, fixture], check=True)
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
    return dict(clock=clock, drive='scsi1/t6', icon_click=[x, y], read_only=True, busy_refused=True,
                ejected=True, opened=True, screenshots={p.name: sha256(p) for p in sorted(out.glob('*.png'))})
